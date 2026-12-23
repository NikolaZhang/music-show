#include "AudioEngine.h"

namespace ms
{

namespace
{

/** 在读取音频数据的同时，把单声道混合信号写入无锁 FIFO。 */
class AnalysisTapSource final : public juce::PositionableAudioSource
{
public:
    AnalysisTapSource (juce::PositionableAudioSource& input, SampleFifo& targetFifo)
        : source (input), fifo (targetFifo)
    {
    }

    void prepareToPlay (int, double) override {}
    void releaseResources() override {}

    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
    {
        if (info.buffer == nullptr)
            return;

        source.getNextAudioBlock (info);

        if (info.numSamples > 0)
            fifo.pushPlanar (*info.buffer, info.startSample, info.numSamples);
    }

    void setNextReadPosition (juce::int64 newPosition) override
    {
        source.setNextReadPosition (newPosition);
    }

    juce::int64 getNextReadPosition() const override
    {
        return source.getNextReadPosition();
    }

    juce::int64 getTotalLength() const override
    {
        return source.getTotalLength();
    }

    bool isLooping() const override
    {
        return source.isLooping();
    }

private:
    juce::PositionableAudioSource& source;
    SampleFifo& fifo;
};

} // namespace

AudioEngine::AudioEngine()
{
    formatManager.registerBasicFormats();
    readAheadThread.startThread();

    deviceError = deviceManager.initialiseWithDefaultDevices (0, 2);

    sourcePlayer.setSource (&callbackMonitor);
    deviceManager.addAudioCallback (&sourcePlayer);
}

AudioEngine::~AudioEngine()
{
    deviceManager.removeAudioCallback (&sourcePlayer);

    {
        const juce::ScopedLock lock (auxiliaryLock);
        auxiliarySource = nullptr;
    }

    sourcePlayer.setSource (nullptr);
    transport.setSource (nullptr);
    tapSource.reset();
    readerSource.reset();
    readAheadThread.stopThread (2000);
}

void AudioEngine::CallbackMonitor::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    owner.deviceSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    owner.transport.prepareToPlay (samplesPerBlockExpected, sampleRate);
}

void AudioEngine::CallbackMonitor::releaseResources()
{
    owner.transport.releaseResources();
}

void AudioEngine::CallbackMonitor::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto gap = owner.lastCallbackMs > 0.0 ? now - owner.lastCallbackMs : 0.0;

    if (gap > 0.0)
    {
        if (owner.smoothedCallbackGapMs > 0.0 && gap > owner.smoothedCallbackGapMs * 2.0 + 5.0)
            ++owner.lateCallbackBlocks;

        owner.smoothedCallbackGapMs = owner.smoothedCallbackGapMs > 0.0
                                        ? owner.smoothedCallbackGapMs * 0.9 + gap * 0.1
                                        : gap;

        owner.maxCallbackGapMs.store (juce::jmax (owner.maxCallbackGapMs.load(), gap));
    }

    owner.lastCallbackMs = now;
    ++owner.totalCallbackBlocks;

    owner.transport.getNextAudioBlock (info);

    if (info.buffer != nullptr && info.numSamples > 0)
    {
        const juce::ScopedLock lock (owner.auxiliaryLock);

        if (owner.auxiliarySource != nullptr)
            owner.auxiliarySource->addToBuffer (*info.buffer, info.startSample,
                                               info.numSamples, owner.deviceSampleRate);
    }
}

AudioEngine::CallbackStats AudioEngine::getCallbackStats() const noexcept
{
    return { totalCallbackBlocks.load(),
             lateCallbackBlocks.load(),
             maxCallbackGapMs.load() };
}

bool AudioEngine::loadFile (const juce::File& file, juce::String& errorMessage)
{
    transport.stop();
    transport.setSource (nullptr);
    tapSource.reset();
    readerSource.reset();
    fifo.clear();

    if (! file.existsAsFile())
    {
        errorMessage = "文件不存在：" + file.getFullPathName();
        return false;
    }

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

    if (reader == nullptr)
    {
        errorMessage = "无法读取该音频格式，请尝试 WAV / MP3 / FLAC / OGG 等格式。";
        return false;
    }

    sourceSampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
    trackTitle = file.getFileNameWithoutExtension();

    readerSource = std::make_unique<juce::AudioFormatReaderSource> (reader.release(), true);
    auto tap = std::make_unique<AnalysisTapSource> (*readerSource, fifo);
    tapSource = std::move (tap);

    transport.setSource (tapSource.get(), 32768, &readAheadThread, sourceSampleRate);
    transport.setPosition (0.0);

    currentFile = file;
    errorMessage.clear();
    return true;
}

void AudioEngine::unload()
{
    transport.stop();
    transport.setSource (nullptr);
    tapSource.reset();
    readerSource.reset();
    fifo.clear();
    currentFile = juce::File();
    trackTitle.clear();
}

void AudioEngine::play()
{
    if (readerSource != nullptr)
    {
        if (transport.hasStreamFinished())
            transport.setPosition (0.0);

        transport.start();
    }
}

void AudioEngine::pause()
{
    transport.stop();
}

void AudioEngine::stop()
{
    transport.stop();
    transport.setPosition (0.0);
    fifo.clear();
}

void AudioEngine::togglePlay()
{
    if (isPlaying())
        pause();
    else
        play();
}

bool AudioEngine::isPlaying() const
{
    return transport.isPlaying();
}

bool AudioEngine::hasFile() const
{
    return readerSource != nullptr;
}

bool AudioEngine::hasStreamFinished() const
{
    return transport.hasStreamFinished();
}

double AudioEngine::getPosition() const
{
    return transport.getCurrentPosition();
}

double AudioEngine::getLength() const
{
    return transport.getLengthInSeconds();
}

void AudioEngine::setPosition (double seconds)
{
    if (readerSource != nullptr)
    {
        const auto length = juce::jmax (0.0, getLength());
        transport.setPosition (juce::jlimit (0.0, length, seconds));
        fifo.clear();
    }
}

void AudioEngine::setGain (float gain)
{
    // 在混音输出端统一施加音量，使音乐与辅助音源（视频背景原声）同时受音量滑块控制
    sourcePlayer.setGain (juce::jlimit (0.0f, 2.0f, gain));
}

void AudioEngine::setAuxiliarySource (AuxiliarySource* source)
{
    const juce::ScopedLock lock (auxiliaryLock);
    auxiliarySource = source;
}

} // namespace ms
