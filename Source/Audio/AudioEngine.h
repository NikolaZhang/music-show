#pragma once

#include <JuceHeader.h>
#include <atomic>
#include "Core/SampleFifo.h"

namespace ms
{

/** 音频播放引擎：负责解码、播放控制，并在音频线程把采样送入分析 FIFO。 */
class AudioEngine
{
public:
    struct CallbackStats
    {
        int totalBlocks = 0;
        int lateBlocks = 0;
        double maxGapMs = 0.0;
    };

    AudioEngine();
    ~AudioEngine();

    bool loadFile (const juce::File& file, juce::String& errorMessage);
    void unload();
    void play();
    void pause();
    void stop();
    void togglePlay();

    bool isPlaying() const;
    bool hasFile() const;
    double getPosition() const;
    double getLength() const;
    juce::String getTrackTitle() const { return trackTitle; }
    juce::File getCurrentFile() const { return currentFile; }
    double getSampleRate() const { return sourceSampleRate; }

    void setPosition (double seconds);
    void setGain (float gain);

    SampleFifo& getFifo() noexcept { return fifo; }
    const juce::String& getDeviceError() const noexcept { return deviceError; }
    CallbackStats getCallbackStats() const noexcept;

private:
    /** 统计音频回调间隔，用于诊断卡顿；回调中无分配、无锁。 */
    class CallbackMonitor final : public juce::AudioSource
    {
    public:
        explicit CallbackMonitor (AudioEngine& engineToMonitor) : owner (engineToMonitor) {}

        void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
        void releaseResources() override;
        void getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill) override;

    private:
        AudioEngine& owner;
    };

    juce::AudioDeviceManager deviceManager;
    juce::AudioSourcePlayer sourcePlayer;
    juce::AudioTransportSource transport;
    juce::AudioFormatManager formatManager;
    juce::TimeSliceThread readAheadThread { "Audio Read Ahead" };
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    std::unique_ptr<juce::PositionableAudioSource> tapSource;
    SampleFifo fifo;
    CallbackMonitor callbackMonitor { *this };

    juce::File currentFile;
    juce::String trackTitle;
    juce::String deviceError;
    double sourceSampleRate = 44100.0;
    double smoothedCallbackGapMs = 0.0;
    double lastCallbackMs = 0.0;
    std::atomic<int> totalCallbackBlocks { 0 };
    std::atomic<int> lateCallbackBlocks { 0 };
    std::atomic<double> maxCallbackGapMs { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};

} // namespace ms
