#pragma once

#include <JuceHeader.h>
#include "../Audio/AudioEngine.h"
#include "../Core/SpectrumAnalyzer.h"
#include "../Core/PresetStore.h"
#include "../Core/BpmEstimator.h"
#include "../Visual/VisualizerRenderer.h"
#include "../Core/Theme.h"
#include "VisualizerCanvas.h"
#include "SidePanels.h"
#include "AppIcons.h"
#include <memory>

namespace ms
{

class BackgroundModeSelector;
class FullscreenHint;

class MainComponent final : public juce::Component,
                            private juce::Timer,
                            private juce::KeyListener
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    void openFile (const juce::File& file);

    bool keyPressed (const juce::KeyPress& key, juce::Component* originatingComponent) override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;

    void loadTrack (const juce::File& file, bool playAfterLoad);
    void loadAndPlay (const juce::File& file);
    void unloadTrack();
    void togglePlayback();
    void stopPlayback();
    void applySeek();
    void updateTransportDisplay();
    void cyclePlaybackMode();
    void syncPlaybackModeUi();
    void handleTrackEnded();
    void playNextTrack();
    void openAppearanceDialog();
    void openExportDialog();
    void setStatus (const juce::String& message);

    // 背景模式（无背景 / 自定义颜色 / 背景图）
    void setBackgroundMode (Theme::BackgroundMode mode, bool announce);
    void syncBackgroundModeUi();

    // 演示模式：只让可视化画布全屏显示，隐藏工具栏与侧栏
    void setPresentationMode (bool shouldBePresented);
    void showFullscreenHint();

    void openPresetGallery();
    void rebuildRendererFromPreset();

    static juce::String formatTime (double seconds);

    AudioEngine audio;
    SpectrumAnalyzer analyzer;
    BpmEstimator bpmEstimator;
    VisualizerRenderer renderer;
    Theme theme;
    PresetStore presetStore;

    VisualizerCanvas canvas;
    PlaylistPanel playlistPanel;
    LayerPanel layerPanel;

    BrandMark brandMark;
    juce::Label titleLabel;
    juce::Label subtitleLabel;
    IconButton playButton { "播放", IconGlyph::play, IconButton::Style::primary };
    IconButton nextButton { "下一曲", IconGlyph::next };
    IconButton stopButton { "停止", IconGlyph::stop };
    IconButton playbackModeButton { "播放模式", IconGlyph::sequential, IconButton::Style::ghost };
    juce::Slider positionSlider;
    juce::Label timeLabel;
    IconComponent volumeIcon { IconGlyph::speaker };
    juce::Slider volumeSlider;
    IconButton appearanceButton { "外观", IconGlyph::palette, IconButton::Style::ghost };
    IconButton exportButton { "导出视频", IconGlyph::video, IconButton::Style::primary };
    IconButton fullscreenButton { "全屏", IconGlyph::expand, IconButton::Style::ghost };
    IconButton presetGalleryButton { "风格与预设", IconGlyph::sparkle, IconButton::Style::standard };
    juce::Label bpmLabel;
    juce::Label statusLabel;

    std::unique_ptr<BackgroundModeSelector> backgroundModeSelector;
    std::unique_ptr<FullscreenHint> fullscreenHint;

    juce::TooltipWindow tooltipWindow { this, 700 };

    juce::Rectangle<int> headerBounds;

    bool userSeeking = false;
    bool wasPlaying = false;
    bool presentationMode = false;
    double lastKnownLength = 0.0;
    int hintTicksRemaining = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

} // namespace ms
