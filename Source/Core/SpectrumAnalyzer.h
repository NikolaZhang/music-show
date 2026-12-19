#pragma once

#include <JuceHeader.h>
#include "AnalysisFrame.h"
#include "SampleFifo.h"

namespace ms
{

/** 把音频采样转换为频谱 / 波形分析帧。 */
class SpectrumAnalyzer
{
public:
    SpectrumAnalyzer();

    void prepare (double sampleRate, int numBands = 96);
    void reset();

    void pushInterleaved (const float* data, int numSamples, int numChannels);
    void pushSamples (const juce::AudioBuffer<float>& buffer, int startSample, int numSamples);

    AnalysisFrame update (double timeSeconds, float deltaSeconds = 1.0f / 60.0f);
    int getNumBands() const noexcept { return numBands; }
    static int getFftSize() noexcept { return fftSize; }

private:
    void updateBands (float deltaSeconds);

    static constexpr int fftOrder = 12;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int waveformPoints = 512;

    SampleFifo fifo { 192000 };
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize,
                                                 juce::dsp::WindowingFunction<float>::hann,
                                                 false };

    std::vector<float> fftData;
    std::vector<float> ring;
    std::vector<float> bandLevels;
    std::vector<float> bandTargets;
    std::vector<float> bandSmoothedTargets;
    std::vector<float> wave;
    std::vector<float> tempSamples;

    int ringPos = 0;
    int numBands = 96;
    double currentSampleRate = 48000.0;
    float smoothedLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumAnalyzer)
};

} // namespace ms
