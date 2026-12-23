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

    /** 辅助音频源（例如视频背景音轨）：不参与播放控制，只把采样叠加到主音轨输出中。 */
    class AuxiliarySource
    {
    public:
        virtual ~AuxiliarySource() = default;

        /** 在音频线程调用：把辅助音频以加法方式叠加写入 buffer（不能覆盖已有内容）。 */
        virtual void addToBuffer (juce::AudioBuffer<float>& buffer, int startSample,
                                  int numSamples, double sampleRate) = 0;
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
    bool hasStreamFinished() const;
    double getPosition() const;
    double getLength() const;
    juce::String getTrackTitle() const { return trackTitle; }
    juce::File getCurrentFile() const { return currentFile; }
    double getSampleRate() const { return sourceSampleRate; }

    void setPosition (double seconds);
    void setGain (float gain);

    /** 注册或注销辅助音频源（可传 nullptr）。
        返回后音频回调保证不再访问旧源，因此调用方可在返回后安全销毁它。 */
    void setAuxiliarySource (AuxiliarySource* source);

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

    juce::CriticalSection auxiliaryLock;
    AuxiliarySource* auxiliarySource = nullptr;
    double deviceSampleRate = 48000.0;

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
