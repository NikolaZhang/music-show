#pragma once

#include <JuceHeader.h>
#include "../Visual/VisualizerRenderer.h"
#include "../Core/Theme.h"
#include <atomic>
#include <memory>

namespace ms
{

struct ExportSettings
{
    enum class OutputFormat
    {
        mp4H264 = 0,    // 默认，无透明
        movProRes4444,  // 真 Alpha，用于剪辑软件
        webmVp9Alpha    // 真 Alpha，用于浏览器
    };

    juce::File audioFile;
    juce::File outputFile;
    juce::File backgroundImage;
    juce::String ffmpegPath { "ffmpeg" };
    int width = 1920;
    int height = 1080;
    int fps = 30;
    double durationSeconds = 0.0;   // 0 表示整首
    OutputFormat format = OutputFormat::mp4H264;
    Theme theme;
    std::unique_ptr<VisualizerRenderer> renderer;
};

/** 在后台线程中离线渲染音频对应的可视化帧，并通过管道交给 ffmpeg 编码为 MP4。 */
class VideoExporter final : private juce::Thread
{
public:
    VideoExporter();
    ~VideoExporter() override;

    bool begin (ExportSettings&& newSettings);
    bool exportSynchronously (ExportSettings&& newSettings, juce::String& errorMessage);
    void cancel();

    float getProgress() const noexcept { return progress.load(); }
    bool isExporting() const noexcept { return isThreadRunning() && ! finished.load(); }
    bool hasFinished() const noexcept { return finished.load(); }
    bool wasSuccessful() const;
    juce::String getErrorMessage() const;
    juce::File getOutputFile() const;

private:
    void run() override;
    bool renderExport (juce::String& errorMessage);

    ExportSettings settings;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> cancelRequested { false };
    std::atomic<bool> finished { false };

    mutable juce::CriticalSection resultLock;
    bool succeeded = false;
    juce::String errorText;
    juce::File renderedFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VideoExporter)
};

} // namespace ms
