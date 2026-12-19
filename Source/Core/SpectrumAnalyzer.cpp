#include "SpectrumAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace ms
{

SpectrumAnalyzer::SpectrumAnalyzer()
{
    prepare (48000.0, 96);
}

void SpectrumAnalyzer::prepare (double sampleRate, int bands)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    numBands = juce::jlimit (16, 256, bands);
    ring.assign ((size_t) fftSize, 0.0f);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    bandLevels.assign ((size_t) numBands, 0.0f);
    bandTargets.assign ((size_t) numBands, 0.0f);
    bandSmoothedTargets.assign ((size_t) numBands, 0.0f);
    wave.assign ((size_t) waveformPoints, 0.0f);
    tempSamples.assign (8192, 0.0f);
    ringPos = 0;
    smoothedLevel = 0.0f;
    fifo.clear();
}

void SpectrumAnalyzer::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::fill (bandLevels.begin(), bandLevels.end(), 0.0f);
    std::fill (bandTargets.begin(), bandTargets.end(), 0.0f);
    std::fill (bandSmoothedTargets.begin(), bandSmoothedTargets.end(), 0.0f);
    std::fill (wave.begin(), wave.end(), 0.0f);
    ringPos = 0;
    smoothedLevel = 0.0f;
    fifo.clear();
}

void SpectrumAnalyzer::pushInterleaved (const float* data, int numSamples, int numChannels)
{
    fifo.pushInterleaved (data, numSamples, numChannels);
}

void SpectrumAnalyzer::pushSamples (const juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    fifo.pushPlanar (buffer, startSample, numSamples);
}

AnalysisFrame SpectrumAnalyzer::update (double timeSeconds, float deltaSeconds)
{
    AnalysisFrame frame;
    frame.timeSeconds = timeSeconds;
    frame.deltaSeconds = juce::jlimit (0.001f, 0.1f, deltaSeconds);
    frame.spectrum.resize ((size_t) numBands, 0.0f);
    frame.waveform.resize ((size_t) waveformPoints, 0.0f);

    bool receivedSamples = false;
    std::fill (bandTargets.begin(), bandTargets.end(), 0.0f);

    for (;;)
    {
        const auto got = fifo.pop (tempSamples.data(), (int) tempSamples.size());

        if (got <= 0)
            break;

        receivedSamples = true;

        for (int i = 0; i < got; ++i)
        {
            ring[(size_t) ringPos] = tempSamples[(size_t) i];
            ringPos = (ringPos + 1) % fftSize;
        }
    }

    if (receivedSamples)
    {
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % fftSize)];

        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const auto nyquist = (float) (currentSampleRate * 0.5);
        const auto hiFreq = juce::jmin (18000.0f, nyquist * 0.95f);
        const auto binToHz = (float) currentSampleRate / (float) fftSize;

        for (int b = 0; b < numBands; ++b)
        {
            const auto t0 = (float) b / (float) numBands;
            const auto t1 = (float) (b + 1) / (float) numBands;
            const auto f0 = 30.0f * std::pow (hiFreq / 30.0f, t0);
            const auto f1 = 30.0f * std::pow (hiFreq / 30.0f, t1);

            int bin0 = juce::jlimit (1, fftSize / 2 - 1, (int) std::floor (f0 / binToHz));
            int bin1 = juce::jlimit (bin0, fftSize / 2 - 1, (int) std::ceil (f1 / binToHz));

            float sum = 0.0f;

            for (int bin = bin0; bin <= bin1; ++bin)
                sum += fftData[(size_t) bin];

            const auto average = sum / (float) juce::jmax (1, bin1 - bin0 + 1);
            const auto amplitude = juce::jlimit (0.0f, 1.0f, std::sqrt (average * 2.0f / (float) fftSize));
            const auto db = juce::Decibels::gainToDecibels (amplitude, -72.0f);
            const auto normalized = juce::jmap (db, -72.0f, 0.0f, 0.0f, 1.0f);

            bandTargets[(size_t) b] = std::pow (juce::jlimit (0.0f, 1.0f, normalized), 1.35f);
        }

        // 前置帧间平滑：先对原始 FFT 结果做低通，抑制频谱帧间抖动；
        // 上升快、下降慢，既能保留打击瞬态又能稳住低段噪声。
        for (size_t b = 0; b < bandTargets.size(); ++b)
        {
            const auto target = bandTargets[b];
            const auto prev = bandSmoothedTargets[b];
            const auto coeff = target > prev ? 0.55f : 0.35f;
            bandSmoothedTargets[b] = prev + (target - prev) * coeff;
        }
    }
    else
    {
        // 静音 / 无新采样时，让目标随时间自然衰减，避免柱高悬停
        for (size_t b = 0; b < bandSmoothedTargets.size(); ++b)
            bandSmoothedTargets[b] *= 0.92f;
    }

    // 用平滑后的目标作为二阶包络的输入
    for (size_t b = 0; b < bandTargets.size(); ++b)
        bandTargets[b] = bandSmoothedTargets[b];

    updateBands (frame.deltaSeconds);

    for (int b = 0; b < numBands; ++b)
        frame.spectrum[(size_t) b] = bandLevels[(size_t) b];

    const auto step = fftSize / waveformPoints;

    for (int i = 0; i < waveformPoints; ++i)
        frame.waveform[(size_t) i] = ring[(size_t) ((ringPos + i * step) % fftSize)];

    float rms = 0.0f;

    for (int i = 0; i < fftSize; ++i)
        rms += ring[(size_t) i] * ring[(size_t) i];

    rms = std::sqrt (rms / (float) fftSize);
    smoothedLevel += (juce::jlimit (0.0f, 1.0f, rms * 2.5f) - smoothedLevel) * 0.25f;
    frame.level = smoothedLevel;

    auto averageRange = [&] (float lowHz, float highHz)
    {
        const auto hiFreq = juce::jmin (18000.0f, (float) currentSampleRate * 0.475f);
        float sum = 0.0f;
        int count = 0;

        for (int b = 0; b < numBands; ++b)
        {
            const auto t = ((float) b + 0.5f) / (float) numBands;
            const auto f = 30.0f * std::pow (hiFreq / 30.0f, t);

            if (f >= lowHz && f < highHz)
            {
                sum += bandLevels[(size_t) b];
                ++count;
            }
        }

        return count > 0 ? sum / (float) count : 0.0f;
    };

    frame.bass = averageRange (20.0f, 180.0f);
    frame.mid = averageRange (180.0f, 2200.0f);
    frame.treble = averageRange (2200.0f, 18000.0f);

    return frame;
}

void SpectrumAnalyzer::updateBands (float deltaSeconds)
{
    // 用时间常数而非固定每帧系数，保证预览与离线导出在任何帧率下响应一致。
    // 相比原来更克制：attack ≈ 70ms、release ≈ 200ms，让柱高不再每帧跳变。
    const auto dt = juce::jlimit (0.001f, 0.1f, deltaSeconds);
    const auto attackCoeff = 1.0f - std::exp (-dt * 14.0f);
    const auto releaseCoeff = 1.0f - std::exp (-dt * 5.0f);

    for (size_t i = 0; i < bandLevels.size(); ++i)
    {
        const auto target = bandTargets[i];
        const auto coeff = target > bandLevels[i] ? attackCoeff : releaseCoeff;
        bandLevels[i] += (target - bandLevels[i]) * coeff;
    }
}

} // namespace ms
