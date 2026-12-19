#pragma once

#include <JuceHeader.h>
#include "AppIcons.h"
#include "ParamWidgets.h"
#include "../Visual/DanmakuPattern.h"
#include "../Visual/DanmakuEngine.h"
#include <functional>
#include <memory>
#include <vector>

namespace ms
{

/** 弹幕实时预览：以 120 BPM 合成节拍驱动 DanmakuEngine，60Hz 重绘。 */
class DanmakuPreviewComponent final : public juce::Component,
                                      private juce::Timer
{
public:
    DanmakuPreviewComponent();
    ~DanmakuPreviewComponent() override;

    void setPattern (const DanmakuPattern& pattern);
    void setSimulateBeat (bool shouldSimulate);
    bool isSimulatingBeat() const noexcept { return simulateBeat; }
    void setPlaying (bool shouldPlay);
    bool isPlaying() const noexcept { return playing; }
    /** 清空并预演 0.75 秒，让首帧就已有弹幕。 */
    void restart();

    double getPreviewTime() const noexcept { return previewTime; }

    void paint (juce::Graphics& g) override;

    static constexpr int preferredWidth = 528;
    static constexpr int preferredHeight = 297;

private:
    void timerCallback() override;
    void makeBeatFrame (double t, AnalysisFrame& frame) const;

    DanmakuEngine engine;
    DanmakuPalette palette;
    double previewTime = 0.0;
    double lastTickMs = 0.0;
    bool playing = true;
    bool simulateBeat = true;
};

//==============================================================================
/** 弹幕工坊：左侧已保存列表，中间实时预览，右侧命名 / 保存 / 概要，下方分类参数页签。 */
class DanmakuEditorComponent final : public juce::Component,
                                     private juce::Timer
{
public:
    DanmakuEditorComponent();
    ~DanmakuEditorComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    void loadPattern (const DanmakuPattern& pattern, bool isSaved);

    const juce::String& getEditingId() const noexcept { return editingId; }
    void onSavedRowSelected (int row);

    static constexpr int preferredWidth = 1240;
    static constexpr int preferredHeight = 716;

    /** 保存 / 删除后触发（供外层刷新画廊等）。 */
    std::function<void()> onPatternsChanged;

private:
    struct ParamRow
    {
        int groupIndex = 0;
        juce::String paramId;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Component> control;
        std::function<void()> refresh;
    };

    void timerCallback() override;

    void buildControls();
    void refreshControlsFromWorking();
    void layoutParamRows();
    void updateSummary();
    void updateSavedList();
    void updatePlayButton();
    void setActiveGroup (int index);
    void loadSaved (int row);
    void startNewBlank();
    void deleteCurrentSaved();
    void saveCurrent();
    void setStatus (const juce::String& text, bool error = false);
    void onWorkingChanged();
    void openColourSelector (bool secondary);

    DanmakuPattern working;
    juce::String editingId;
    bool updatingControls = false;
    bool suppressSelection = false;
    int activeGroup = 1; // 默认「阵型」
    int appearanceGroupIndex = 4;

    // 顶部与预览
    DanmakuPreviewComponent preview;
    IconButton playButton { "暂停", IconGlyph::pause };
    IconButton restartButton { "重播", IconGlyph::restart, IconButton::Style::ghost };
    juce::ToggleButton beatToggle;
    juce::Label timeLabel;

    // 左侧已保存列表
    juce::ListBox savedList;
    std::unique_ptr<juce::ListBoxModel> savedModel;
    IconButton newBlankButton { "新建空白", IconGlyph::plus };
    IconButton deleteButton { "删除", IconGlyph::trash, IconButton::Style::ghost };

    // 右侧命名与信息
    juce::TextEditor nameEditor;
    IconButton saveButton { "保存弹幕", IconGlyph::save, IconButton::Style::primary };
    IconButton resetButton { "恢复默认", IconGlyph::restart };
    juce::Label summaryLabel;
    juce::Label statusLabel;

    // 参数区
    std::vector<std::unique_ptr<juce::Button>> groupPills;
    ColourSwatchButton colourButton;
    ColourSwatchButton colour2Button;
    std::vector<ParamRow> rows;
    juce::TooltipWindow tooltipWindow { this, 650 };

    // 布局缓存（paint 与 resized 共用）
    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> leftCardBounds;
    juce::Rectangle<int> savedTitleRow;
    juce::Rectangle<int> savedListInsetBounds;
    juce::Rectangle<int> infoCardBounds;
    juce::Rectangle<int> nameHeaderBounds;
    juce::Rectangle<int> summaryHeaderBounds;
    juce::Rectangle<int> summaryDividerBounds;
    juce::Rectangle<int> pillsRowBounds;
    juce::Rectangle<int> paramCardBounds;
    juce::Rectangle<int> paramGridBounds;

    friend struct DanmakuSavedListModel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DanmakuEditorComponent)
};

} // namespace ms
