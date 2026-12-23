#pragma once

#include <JuceHeader.h>
#include "../Audio/AudioEngine.h"
#include "../Core/SpectrumAnalyzer.h"
#include "../Visual/VisualizerRenderer.h"
#include <functional>

namespace ms
{

class VideoBackgroundPlayer;

class VisualizerCanvas final : public juce::Component,
                               private juce::Timer
{
public:
    VisualizerCanvas (AudioEngine& audioEngine,
                      SpectrumAnalyzer& spectrumAnalyzer,
                      VisualizerRenderer& visualizerRenderer,
                      Theme& themeSettings);
    ~VisualizerCanvas() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    void refreshBackground();

    /** 双击画布时触发（用于切换全屏演示）。 */
    std::function<void()> onDoubleClick;

    /** 演示模式下铺黑背景，并隐藏画布角标。 */
    void setPresentationMode (bool enabled) noexcept { presentation = enabled; }

    /** 调试用：设置后按秒追加 FPS / 渲染耗时日志。 */
    static void setFrameLogFile (const juce::File& file);

    /** 供外部读取当前分析帧（用于 BPM 估算等）。 */
    const AnalysisFrame& getCurrentFrame() const noexcept { return currentFrame; }

private:
    void timerCallback() override;
    void onVBlank (double timestampSec);
    void stepFrame (double nowMs);
    void finishFrameLog (double nowMs);
    void loadBackgroundIfNeeded();
    void stopVideoPlayer();
    void drainAudioFifo();
    void logFrameStats (double nowMs);
    void ensureCheckerImage (int width, int height);
    void paintChips (juce::Graphics& g, bool transparentPreview);
    void paintEmptyHint (juce::Graphics& g);
    void paintVideoFrameDecorations (juce::Graphics& g);

    static juce::File frameLogFile;

    AudioEngine& audio;
    SpectrumAnalyzer& analyzer;
    VisualizerRenderer& renderer;
    Theme& theme;

    std::vector<float> drainBuffer { 16384 };
    juce::Image checkerImage;
    std::unique_ptr<juce::VBlankAttachment> vblankAttachment;
    double lastVBlankMs = 0.0;
    double smoothedFrameMs = 16.7;
    double lastPaintMs = 0.0;
    int framesSinceLog = 0;
    int ticksSinceLog = 0;
    int lastTotalAudioBlocks = 0;
    int lastLateAudioBlocks = 0;
    double paintMsAccum = 0.0;
    double paintAllMsAccum = 0.0;
    double tickIntervalAccum = 0.0;
    double lastTickEntryMs = 0.0;
    double minTickGapMs = 1.0e9;
    double maxTickGapMs = 0.0;
    int fastFrames = 0;
    int slowFrames = 0;
    double minFrameGapMs = 1.0e9;
    double maxFrameGapMs = 0.0;
    double lastLogMs = 0.0;

    AnalysisFrame currentFrame;
    juce::Image backgroundImage;
    juce::File loadedBackgroundFile;

    // 视频背景（实时预览）：由 ffmpeg 子进程解码到固定尺寸，仅取最新一帧参与渲染
    static constexpr int videoPreviewWidth = 960;
    static constexpr int videoPreviewHeight = 540;
    std::unique_ptr<VideoBackgroundPlayer> videoPlayer;
    juce::Image videoBackgroundFrame;
    juce::File loadedVideoFile;
    bool loadedVideoAudio = false;
    juce::String videoBackgroundError;

    juce::Rectangle<int> videoBounds;
    double previousTickMs = 0.0;
    float currentDelta = 1.0f / 60.0f;
    bool presentation = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualizerCanvas)
};

} // namespace ms
