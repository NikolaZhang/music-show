#include "MainComponent.h"
#include "AppLookAndFeel.h"
#include "AppearanceDialog.h"
#include "ExportDialog.h"
#include "../Core/DanmakuStore.h"
#include <cmath>

namespace ms
{

//==============================================================================
/** 背景模式分段选择器：无背景 / 自定义颜色 / 背景图 / 视频背景。 */
class BackgroundModeSelector final : public juce::Component
{
public:
    BackgroundModeSelector()
    {
        struct Entry
        {
            Theme::BackgroundMode mode;
            IconGlyph glyph;
            const char* label;
            const char* tooltip;
        };

        const Entry entries[] =
        {
            { Theme::BackgroundMode::none,     IconGlyph::bgNone,   "无背景",     "无背景：透明画布（预览以棋盘格示意），可导出透明视频" },
            { Theme::BackgroundMode::gradient, IconGlyph::bgColour, "自定义颜色", "自定义颜色：使用主题的顶部 / 底部颜色渐变作为背景" },
            { Theme::BackgroundMode::image,    IconGlyph::bgImage,  "背景图",     "背景图：使用所选图片作为背景，可调节明暗" },
            { Theme::BackgroundMode::video,    IconGlyph::bgVideo,  "视频背景",   "视频背景：循环播放所选视频作为背景，可调节明暗（实时预览需要 ffmpeg）" }
        };

        for (const auto& entry : entries)
        {
            auto button = std::make_unique<IconButton> (entry.label, entry.glyph, IconButton::Style::ghost);
            button->setClickingTogglesState (false);
            button->setIconSize (15.0f);
            button->setLabelFontHeight (12.0f);
            button->setLabelText (entry.label);
            button->setTooltip (entry.tooltip);

            const auto mode = entry.mode;
            button->onClick = [this, mode]
            {
                if (onModeSelected != nullptr)
                    onModeSelected (mode);
            };

            const auto textWidth = juce::GlyphArrangement::getStringWidth (uiFont (12.0f), juce::String (entry.label));
            // 左侧 12 + 图标 15 + 间距 6 + 文字 + 右侧 12 + 少量余量（按钮绘制时另有 0.5px 内缩）
            const auto width = juce::roundToInt (textWidth) + 50;

            addAndMakeVisible (*button);
            buttons.push_back (std::move (button));
            modes.push_back (mode);
            widths.push_back (width);
        }
    }

    void setSelectedMode (Theme::BackgroundMode mode)
    {
        for (size_t i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (modes[i] == mode, juce::dontSendNotification);
    }

    int getPreferredWidth() const
    {
        int total = 4 * 2;

        for (size_t i = 0; i < widths.size(); ++i)
        {
            total += widths[i];

            if (i + 1 < widths.size())
                total += buttonGap;
        }

        return total;
    }

    std::function<void (Theme::BackgroundMode)> onModeSelected;

    void paint (juce::Graphics& g) override
    {
        ui::drawInset (g, getLocalBounds().toFloat().reduced (0.5f), 10.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);

        for (size_t i = 0; i < buttons.size(); ++i)
        {
            buttons[i]->setBounds (area.removeFromLeft (widths[i]));

            if (i + 1 < buttons.size())
                area.removeFromLeft (buttonGap);
        }
    }

private:
    static constexpr int buttonGap = 2;

    std::vector<std::unique_ptr<IconButton>> buttons;
    std::vector<Theme::BackgroundMode> modes;
    std::vector<int> widths;
};

//==============================================================================
/** 全屏演示时右上角的退出提示，几秒后自动淡出。 */
class FullscreenHint final : public juce::Component
{
public:
    FullscreenHint()
    {
        setInterceptsMouseClicks (false, false);
    }

    void setHintAlpha (float newAlpha)
    {
        newAlpha = juce::jlimit (0.0f, 1.0f, newAlpha);

        if (std::abs (newAlpha - alpha) < 0.002f)
            return;

        alpha = newAlpha;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (alpha <= 0.002f)
            return;

        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        g.setOpacity (alpha);
        ui::drawPill (g, bounds, juce::Colour (0xcc0c1424), juce::Colours::white.withAlpha (0.20f));

        g.setColour (ui::textPrimary());
        g.setFont (uiFont (12.0f));
        g.drawText ("按 Esc 或 F11 退出全屏", bounds, juce::Justification::centred, false);
    }

private:
    float alpha = 1.0f;
};

//==============================================================================
MainComponent::MainComponent()
    : canvas (audio, analyzer, renderer, theme),
      playlistPanel(),
      layerPanel (renderer, theme, [this] { canvas.repaint(); })
{
    setOpaque (true);

    // 不再自动添加默认图层，用户需手动从菜单选择效果层

    titleLabel.setText ("音乐可视化播放器", juce::dontSendNotification);
    titleLabel.setFont (uiFont (16.0f, true));
    titleLabel.setColour (juce::Label::textColourId, ui::textPrimary());

    subtitleLabel.setText ("实时音频 · 可视化工作台", juce::dontSendNotification);
    subtitleLabel.setFont (uiFont (10.0f));
    subtitleLabel.setColour (juce::Label::textColourId, ui::textSecondary());

    timeLabel.setFont (uiFont (12.0f));
    timeLabel.setColour (juce::Label::textColourId, ui::textSecondary());
    timeLabel.setJustificationType (juce::Justification::centred);
    timeLabel.setText ("00:00 / 00:00", juce::dontSendNotification);

    statusLabel.setFont (uiFont (11.0f));
    statusLabel.setColour (juce::Label::textColourId, ui::textMuted());
    statusLabel.setText ("拖拽音频文件或文件夹到左侧播放列表，或点击「添加音乐」/「添加文件夹」。", juce::dontSendNotification);

    positionSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    positionSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    positionSlider.setRange (0.0, 1.0, 0.01);
    positionSlider.setValue (0.0, juce::dontSendNotification);
    positionSlider.onDragStart = [this] { userSeeking = true; };
    positionSlider.onDragEnd = [this]
    {
        userSeeking = false;
        applySeek();
    };

    volumeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    volumeSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volumeSlider.setRange (0.0, 1.2, 0.01);
    volumeSlider.setValue (0.9, juce::dontSendNotification);
    volumeSlider.setTooltip ("音量");
    volumeSlider.onValueChange = [this] { audio.setGain ((float) volumeSlider.getValue()); };

    presetGalleryButton.setLabelText ("风格与预设");
    presetGalleryButton.setIconSize (16.0f);
    presetGalleryButton.setLabelFontHeight (12.5f);
    presetGalleryButton.setTooltip ("打开风格与预设画廊（一键风格 / 已保存预设 / 保存当前为预设）");
    presetGalleryButton.onClick = [this] { openPresetGallery(); };

    bpmLabel.setFont (uiFont (11.5f, true));
    bpmLabel.setColour (juce::Label::textColourId, juce::Colour (0xffffd319));
    bpmLabel.setJustificationType (juce::Justification::centred);
    bpmLabel.setText ("BPM --", juce::dontSendNotification);

    playButton.onClick = [this] { togglePlayback(); };
    nextButton.onClick = [this] { playNextTrack(); };
    stopButton.onClick = [this] { stopPlayback(); };
    playbackModeButton.onClick = [this] { cyclePlaybackMode(); };
    appearanceButton.onClick = [this] { openAppearanceDialog(); };
    exportButton.onClick = [this] { openExportDialog(); };

    fullscreenButton.onClick = [this]
    {
        setPresentationMode (! presentationMode);
    };

    playButton.setTooltip ("播放 / 暂停");
    nextButton.setTooltip ("下一曲（按当前播放模式选择下一首并开始播放）");
    stopButton.setTooltip ("停止播放");
    appearanceButton.setTooltip ("外观与背景设置（背景模式 / 主题色彩 / HUD）");
    exportButton.setTooltip ("导出视频");
    fullscreenButton.setTooltip ("全屏演示（Esc 或 F11 退出，也可双击画布切换）");
    exportButton.setLabelText ("导出视频");
    exportButton.setIconSize (16.0f);
    exportButton.setLabelFontHeight (12.5f);
    volumeIcon.setIconColour (ui::textSecondary());

    backgroundModeSelector = std::make_unique<BackgroundModeSelector>();
    backgroundModeSelector->onModeSelected = [this] (Theme::BackgroundMode mode)
    {
        setBackgroundMode (mode, true);
    };

    fullscreenHint = std::make_unique<FullscreenHint>();

    playlistPanel.onFileChosen = [this] (const juce::File& file)
    {
        if (file.existsAsFile())
            loadAndPlay (file);
        else
            unloadTrack();
    };

    playlistPanel.onStatusMessage = [this] (const juce::String& message)
    {
        setStatus (message);
    };

    for (auto* component : { static_cast<juce::Component*> (&canvas),
                             static_cast<juce::Component*> (&playlistPanel),
                             static_cast<juce::Component*> (&layerPanel),
                             static_cast<juce::Component*> (&brandMark),
                             static_cast<juce::Component*> (&titleLabel),
                             static_cast<juce::Component*> (&subtitleLabel),
                             static_cast<juce::Component*> (&playButton),
                             static_cast<juce::Component*> (&nextButton),
                             static_cast<juce::Component*> (&stopButton),
                             static_cast<juce::Component*> (&playbackModeButton),
                             static_cast<juce::Component*> (&positionSlider),
                             static_cast<juce::Component*> (&timeLabel),
                             static_cast<juce::Component*> (&volumeIcon),
                             static_cast<juce::Component*> (&volumeSlider),
                             static_cast<juce::Component*> (&appearanceButton),
                             static_cast<juce::Component*> (&exportButton),
                             static_cast<juce::Component*> (&fullscreenButton),
                             static_cast<juce::Component*> (&presetGalleryButton),
                             static_cast<juce::Component*> (&bpmLabel),
                             static_cast<juce::Component*> (&statusLabel) })
        addAndMakeVisible (*component);

    addAndMakeVisible (*backgroundModeSelector);
    addChildComponent (*fullscreenHint);   // 仅全屏演示时显示

    canvas.onDoubleClick = [this] { setPresentationMode (! presentationMode); };

    // 尝试恢复上次会话（图层 + 主题）
    // 先加载并注册自定义弹幕图层，再恢复上次会话（会话里可能包含保存的弹幕层）
    DanmakuStore::getInstance();

    const auto appearanceRestored = presetStore.loadLastSession (theme, renderer);

    if (appearanceRestored)
        renderer.invalidateBackgroundCache();

    // 恢复上次的播放列表与上次选中的曲目（只加载不自动播放，等待用户按播放键）
    const auto restoredTrack = playlistPanel.restoreLastState();

    if (restoredTrack.existsAsFile())
        loadTrack (restoredTrack, false);

    if (appearanceRestored)
        setStatus ("已恢复上次的外观配置。");

    if (restoredTrack.existsAsFile() && audio.hasFile())
        setStatus ("已加载上次的音乐：" + audio.getTrackTitle() + "（按播放键继续）。");
    else if (playlistPanel.getNumFiles() > 0)
        setStatus ("已恢复上次的播放列表（" + juce::String (playlistPanel.getNumFiles()) + " 首），双击曲目开始播放。");

    syncBackgroundModeUi();
    syncPlaybackModeUi();
    layerPanel.refresh();

    audio.setGain ((float) volumeSlider.getValue());

    setSize (1360, 860);

    startTimerHz (10);
}

MainComponent::~MainComponent()
{
    stopTimer();

    if (presentationMode)
        juce::Desktop::getInstance().setKioskModeComponent (nullptr, false);

    presetStore.saveLastSession (theme, renderer);

    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->removeKeyListener (this);
}

void MainComponent::paint (juce::Graphics& g)
{
    // 演示模式：画布铺满窗口，不绘制任何界面装饰
    if (presentationMode)
    {
        g.fillAll (juce::Colours::black);
        return;
    }

    // 页面底色：深蓝垂直渐变 + 两处径向柔光
    ui::drawPageBackground (g, (float) getWidth(), (float) getHeight());

    // 顶部工具栏卡片
    if (! headerBounds.isEmpty())
    {
        ui::drawCard (g, headerBounds.toFloat(), 16.0f);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (headerBounds.getY() + 65,
                              (float) headerBounds.getX() + 16.0f,
                              (float) headerBounds.getRight() - 16.0f);
    }

    // BPM 徽标胶囊
    const auto bpmBounds = bpmLabel.getBounds().toFloat();

    if (bpmBounds.getWidth() > 1.0f)
        ui::drawPill (g, bpmBounds, juce::Colour (0x1fffd319), juce::Colour (0x4dffd319));

    // 状态栏小圆点
    const auto statusBounds = statusLabel.getBounds();

    if (statusBounds.getWidth() > 8)
    {
        g.setColour (ui::accent().withAlpha (0.85f));
        g.fillEllipse ((float) statusBounds.getX() - 11.0f, (float) statusBounds.getCentreY() - 2.5f, 5.0f, 5.0f);
    }
}

void MainComponent::setBackgroundMode (Theme::BackgroundMode mode, bool announce)
{
    if (theme.backgroundMode == mode)
    {
        syncBackgroundModeUi();
        return;
    }

    theme.backgroundMode = mode;
    canvas.refreshBackground();
    canvas.repaint();
    syncBackgroundModeUi();

    if (announce)
    {
        switch (mode)
        {
            case Theme::BackgroundMode::none:
                setStatus ("背景模式：无背景（透明画布）。");
                break;

            case Theme::BackgroundMode::image:
                setStatus (theme.backgroundImage.existsAsFile()
                             ? "背景模式：背景图 · " + theme.backgroundImage.getFileName()
                             : "背景模式：背景图（尚未选择图片，请在「外观」中选择，未选择时回退为渐变）。");
                break;

            case Theme::BackgroundMode::video:
                setStatus (theme.backgroundVideo.existsAsFile()
                             ? "背景模式：视频背景 · " + theme.backgroundVideo.getFileName()
                             : "背景模式：视频背景（尚未选择视频，请在「外观」中选择，未选择时回退为渐变）。");
                break;

            case Theme::BackgroundMode::gradient:
            default:
                setStatus ("背景模式：自定义颜色（顶部 / 底部渐变）。");
                break;
        }
    }
}

void MainComponent::syncBackgroundModeUi()
{
    if (backgroundModeSelector != nullptr)
        backgroundModeSelector->setSelectedMode (theme.backgroundMode);
}

void MainComponent::showFullscreenHint()
{
    hintTicksRemaining = 40;   // 10Hz 定时器：约 4 秒后自动淡出

    if (fullscreenHint != nullptr)
    {
        fullscreenHint->setHintAlpha (1.0f);
        fullscreenHint->setVisible (true);
        fullscreenHint->toFront (false);
    }
}

void MainComponent::setPresentationMode (bool shouldBePresented)
{
    if (presentationMode == shouldBePresented)
        return;

    presentationMode = shouldBePresented;

    // 只保留可视化画布，隐藏工具栏、侧栏、状态栏等所有其它界面
    for (auto* child : getChildren())
        if (child != nullptr)
            child->setVisible (! presentationMode || child == &canvas || child == fullscreenHint.get());

    canvas.setPresentationMode (presentationMode);

    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
    {
        // Windows 下 setFullScreen 只会最大化并保留窗口边框；
        // kiosk 模式使用无标题栏的弹出窗口覆盖整块显示器，退出时自动恢复原窗口位置与样式。
        juce::Desktop::getInstance().setKioskModeComponent (presentationMode ? window : nullptr, false);

        if (presentationMode)
            window->grabKeyboardFocus();
    }

    if (presentationMode)
    {
        showFullscreenHint();
    }
    else
    {
        hintTicksRemaining = 0;

        if (fullscreenHint != nullptr)
        {
            fullscreenHint->setVisible (false);
            fullscreenHint->setHintAlpha (0.0f);
        }
    }

    resized();
    repaint();

    if (! presentationMode)
        setStatus ("已退出全屏演示。");
}

void MainComponent::resized()
{
    // 演示模式：画布铺满整个窗口，实现"只有可视化区域全屏"
    if (presentationMode)
    {
        canvas.setBounds (getLocalBounds());

        if (fullscreenHint != nullptr)
            fullscreenHint->setBounds (getWidth() - 16 - 188, 16, 188, 32);

        return;
    }

    auto outer = getLocalBounds().reduced (16, 14);

    // ===== 顶部工具栏卡片（两行） =====
    headerBounds = outer.removeFromTop (118);
    auto header = headerBounds.reduced (16, 0);

    // --- 第一行：品牌 + 标题 | 播放控制 | 进度条 | 时间 / BPM / 音量 ---
    {
        auto row1 = header.removeFromTop (64);

        brandMark.setBounds (row1.removeFromLeft (36).withSizeKeepingCentre (36, 36));
        row1.removeFromLeft (10);

        auto titleArea = row1.removeFromLeft (188);
        auto titleBlock = juce::Rectangle<int> (titleArea.getX(), titleArea.getCentreY() - 19, titleArea.getWidth(), 38);
        titleLabel.setBounds (titleBlock.removeFromTop (22));
        subtitleLabel.setBounds (titleBlock);

        row1.removeFromLeft (18);
        playButton.setBounds (row1.removeFromLeft (42).withSizeKeepingCentre (42, 42));
        row1.removeFromLeft (8);
        nextButton.setBounds (row1.removeFromLeft (38).withSizeKeepingCentre (38, 38));
        row1.removeFromLeft (8);
        stopButton.setBounds (row1.removeFromLeft (38).withSizeKeepingCentre (38, 38));
        row1.removeFromLeft (10);
        playbackModeButton.setBounds (row1.removeFromLeft (34).withSizeKeepingCentre (34, 34));
        row1.removeFromLeft (12);

        // 右侧：时间 / BPM / 音量
        timeLabel.setBounds (row1.removeFromRight (106));
        row1.removeFromRight (10);
        bpmLabel.setBounds (row1.removeFromRight (74).withSizeKeepingCentre (74, 26));
        row1.removeFromRight (14);
        volumeSlider.setBounds (row1.removeFromRight (88).withSizeKeepingCentre (88, 24));
        row1.removeFromRight (4);
        volumeIcon.setBounds (row1.removeFromRight (18).withSizeKeepingCentre (18, 18));
        row1.removeFromRight (14);

        if (row1.getWidth() > 20)
            positionSlider.setBounds (row1.withSizeKeepingCentre (row1.getWidth(), 26));
    }

    header.removeFromTop (2);   // 分隔线由 paint() 绘制在 65px 处

    // --- 第二行：风格 / 预设 | 背景模式 | 外观 / 全屏 / 导出 ---
    {
        auto row2 = header.removeFromTop (52);

        exportButton.setBounds (row2.removeFromRight (122).withSizeKeepingCentre (122, 34));
        row2.removeFromRight (10);
        fullscreenButton.setBounds (row2.removeFromRight (34).withSizeKeepingCentre (34, 34));
        row2.removeFromRight (6);
        appearanceButton.setBounds (row2.removeFromRight (34).withSizeKeepingCentre (34, 34));
        row2.removeFromRight (10);

        presetGalleryButton.setBounds (row2.removeFromLeft (170).withSizeKeepingCentre (170, 34));
        row2.removeFromLeft (16);

        const auto selectorWidth = backgroundModeSelector != nullptr ? backgroundModeSelector->getPreferredWidth() : 280;

        if (backgroundModeSelector != nullptr)
            backgroundModeSelector->setBounds (row2.removeFromLeft (selectorWidth).withSizeKeepingCentre (selectorWidth, 34));
    }

    outer.removeFromTop (12);

    // ===== 底部状态栏 =====
    auto statusRow = outer.removeFromBottom (22);
    statusLabel.setBounds (statusRow.withTrimmedLeft (14));
    outer.removeFromBottom (6);

    // ===== 左侧：播放列表 + 效果层 =====
    auto leftColumn = outer.removeFromLeft (306);
    outer.removeFromLeft (12);
    canvas.setBounds (outer);

    playlistPanel.setBounds (leftColumn.removeFromTop (236));
    leftColumn.removeFromTop (12);
    layerPanel.setBounds (leftColumn);
}

void MainComponent::timerCallback()
{
    // 全屏演示可能被系统或其它方式退出（如 Alt+Tab 失焦），保持界面状态同步
    if (presentationMode)
    {
        auto* window = findParentComponentOfClass<juce::DocumentWindow>();

        if (window != nullptr && ! window->isKioskMode())
        {
            setPresentationMode (false);
        }
        else if (fullscreenHint != nullptr && hintTicksRemaining > 0)
        {
            --hintTicksRemaining;

            if (hintTicksRemaining <= 0)
            {
                fullscreenHint->setVisible (false);
                fullscreenHint->setHintAlpha (0.0f);
            }
            else if (hintTicksRemaining < 12)
            {
                fullscreenHint->setHintAlpha ((float) hintTicksRemaining / 12.0f);
            }
        }
    }

    if (! audio.hasFile())
    {
        playButton.setGlyph (IconGlyph::play);
        bpmLabel.setText ("BPM --", juce::dontSendNotification);
        return;
    }

    const auto length = audio.getLength();
    const auto position = audio.getPosition();

    if (std::abs (length - lastKnownLength) > 0.001)
    {
        positionSlider.setRange (0.0, juce::jmax (0.1, length), 0.01);
        lastKnownLength = length;
    }

    if (! userSeeking)
        positionSlider.setValue (position, juce::dontSendNotification);

    timeLabel.setText (formatTime (position) + " / " + formatTime (length),
                       juce::dontSendNotification);

    const auto playing = audio.isPlaying();

    if (wasPlaying && ! playing && length > 0.0 && audio.hasStreamFinished())
    {
        handleTrackEnded();
        return;   // 下一轮定时器刷新进度与播放按钮
    }

    playButton.setGlyph (playing ? IconGlyph::pause : IconGlyph::play);
    wasPlaying = playing;

    // BPM 估算
    if (playing)
    {
        const auto& frame = canvas.getCurrentFrame();
        bpmEstimator.feed (frame.bass, position);

        const auto bpm = bpmEstimator.getEstimatedBpm();

        if (bpm > 0.0f)
            bpmLabel.setText ("BPM " + juce::String (juce::roundToInt (bpm)), juce::dontSendNotification);
    }
}

void MainComponent::openFile (const juce::File& file)
{
    if (file.existsAsFile() || file.isDirectory())
        playlistPanel.addFiles (juce::StringArray (file.getFullPathName()), true);
}

void MainComponent::loadTrack (const juce::File& file, bool playAfterLoad)
{
    juce::String error;

    if (! audio.loadFile (file, error))
    {
        wasPlaying = false;
        playButton.setGlyph (IconGlyph::play);
        setStatus (error);
        return;
    }

    analyzer.prepare (audio.getSampleRate(), 96);
    playlistPanel.setCurrentFile (file);
    positionSlider.setValue (0.0, juce::dontSendNotification);
    wasPlaying = false;

    if (playAfterLoad)
    {
        audio.play();
        wasPlaying = true;
        playButton.setGlyph (IconGlyph::pause);
        setStatus ("正在播放：" + audio.getTrackTitle());
    }
    else
    {
        playButton.setGlyph (IconGlyph::play);
        setStatus ("已加载：" + audio.getTrackTitle() + "（按播放键继续）");
    }

    updateTransportDisplay();
}

void MainComponent::loadAndPlay (const juce::File& file)
{
    loadTrack (file, true);
}

void MainComponent::unloadTrack()
{
    audio.unload();
    analyzer.reset();
    playlistPanel.setCurrentFile (juce::File());
    positionSlider.setValue (0.0, juce::dontSendNotification);
    lastKnownLength = 0.0;
    timeLabel.setText ("00:00 / 00:00", juce::dontSendNotification);
    playButton.setGlyph (IconGlyph::play);
    wasPlaying = false;
    setStatus ("已移除当前音乐。");
}

void MainComponent::togglePlayback()
{
    if (! audio.hasFile())
    {
        playlistPanel.openAddDialog();
        return;
    }

    audio.togglePlay();

    const auto playing = audio.isPlaying();
    playButton.setGlyph (playing ? IconGlyph::pause : IconGlyph::play);
    wasPlaying = playing;
    setStatus ((playing ? "正在播放：" : "已暂停：") + audio.getTrackTitle());
}

void MainComponent::stopPlayback()
{
    if (! audio.hasFile())
        return;

    audio.stop();
    analyzer.reset();
    positionSlider.setValue (0.0, juce::dontSendNotification);
    playButton.setGlyph (IconGlyph::play);
    wasPlaying = false;
    setStatus ("已停止播放。");
}

void MainComponent::applySeek()
{
    if (! audio.hasFile())
        return;

    audio.setPosition (positionSlider.getValue());
    analyzer.reset();
}

void MainComponent::cyclePlaybackMode()
{
    using PlaybackMode = PlaylistStore::PlaybackMode;
    const auto next = static_cast<PlaybackMode> ((static_cast<int> (playlistPanel.getPlaybackMode()) + 1) % 4);
    playlistPanel.setPlaybackMode (next);
    syncPlaybackModeUi();

    switch (next)
    {
        case PlaybackMode::repeatOne:
            setStatus ("播放模式：单曲循环（播完当前曲目后重新播放）。");
            break;

        case PlaybackMode::repeatAll:
            setStatus ("播放模式：列表循环（播完最后一首后回到第一首）。");
            break;

        case PlaybackMode::shuffle:
            setStatus ("播放模式：列表随机（播放结束后随机选择下一首）。");
            break;

        case PlaybackMode::sequential:
        default:
            setStatus ("播放模式：列表顺序播放（播完最后一首后停止）。");
            break;
    }
}

void MainComponent::syncPlaybackModeUi()
{
    using PlaybackMode = PlaylistStore::PlaybackMode;
    const auto mode = playlistPanel.getPlaybackMode();

    IconGlyph glyph = IconGlyph::sequential;
    juce::String tooltip;

    switch (mode)
    {
        case PlaybackMode::repeatOne:
            glyph = IconGlyph::repeatOne;
            tooltip = "播放模式：单曲循环（点击切换为列表循环）";
            break;

        case PlaybackMode::repeatAll:
            glyph = IconGlyph::repeat;
            tooltip = "播放模式：列表循环（点击切换为列表随机）";
            break;

        case PlaybackMode::shuffle:
            glyph = IconGlyph::shuffle;
            tooltip = "播放模式：列表随机（点击切换为列表顺序）";
            break;

        case PlaybackMode::sequential:
        default:
            glyph = IconGlyph::sequential;
            tooltip = "播放模式：列表顺序播放，播完停止（点击切换为单曲循环）";
            break;
    }

    playbackModeButton.setGlyph (glyph);
    playbackModeButton.setToggleState (mode != PlaybackMode::sequential, juce::dontSendNotification);
    playbackModeButton.setTooltip (tooltip);
}

void MainComponent::handleTrackEnded()
{
    using PlaybackMode = PlaylistStore::PlaybackMode;
    const auto mode = playlistPanel.getPlaybackMode();

    if (mode == PlaybackMode::repeatOne)
    {
        audio.setPosition (0.0);
        analyzer.reset();
        audio.play();
        wasPlaying = audio.isPlaying();
        playButton.setGlyph (IconGlyph::pause);
        setStatus ("单曲循环：" + audio.getTrackTitle());
        return;
    }

    const auto count = playlistPanel.getNumFiles();

    if (count <= 0)
    {
        wasPlaying = false;
        setStatus ("播放结束");
        return;
    }

    const auto currentIndex = playlistPanel.getCurrentIndex();
    int nextIndex = -1;

    if (mode == PlaybackMode::shuffle)
    {
        if (count == 1)
        {
            nextIndex = 0;
        }
        else
        {
            nextIndex = juce::Random::getSystemRandom().nextInt (count);

            if (nextIndex == currentIndex)
                nextIndex = (nextIndex + 1) % count;
        }
    }
    else
    {
        nextIndex = currentIndex + 1;

        if (nextIndex >= count)
        {
            if (mode != PlaybackMode::repeatAll)
            {
                wasPlaying = false;
                setStatus ("播放结束");
                return;
            }

            nextIndex = 0;
        }
    }

    wasPlaying = false;
    playlistPanel.playIndex (nextIndex);   // 触发 onFileChosen -> loadAndPlay
}

void MainComponent::playNextTrack()
{
    const auto count = playlistPanel.getNumFiles();

    if (count <= 0)
    {
        setStatus ("播放列表为空，请先添加音乐。");
        return;
    }

    const auto mode = playlistPanel.getPlaybackMode();
    const auto currentIndex = playlistPanel.getCurrentIndex();
    int nextIndex = 0;

    if (mode == PlaylistStore::PlaybackMode::shuffle && count > 1)
    {
        nextIndex = juce::Random::getSystemRandom().nextInt (count);

        if (nextIndex == currentIndex)
            nextIndex = (nextIndex + 1) % count;
    }
    else if (currentIndex >= 0)
    {
        // 单曲循环 / 列表循环 / 列表顺序下手动切歌都前进到下一首，最后一首后回到第一首
        nextIndex = (currentIndex + 1) % count;
    }

    wasPlaying = false;
    playlistPanel.playIndex (nextIndex);   // 触发 onFileChosen -> loadAndPlay
}

void MainComponent::updateTransportDisplay()
{
    if (! audio.hasFile())
    {
        timeLabel.setText ("00:00 / 00:00", juce::dontSendNotification);
        return;
    }

    const auto length = audio.getLength();
    const auto position = audio.getPosition();
    positionSlider.setRange (0.0, juce::jmax (0.1, length), 0.01);
    lastKnownLength = length;
    positionSlider.setValue (position, juce::dontSendNotification);
    timeLabel.setText (formatTime (position) + " / " + formatTime (length),
                       juce::dontSendNotification);
}

void MainComponent::openAppearanceDialog()
{
    auto safeThis = juce::Component::SafePointer<MainComponent> (this);

    auto* content = new AppearanceDialog (theme, [safeThis]
    {
        if (safeThis == nullptr)
            return;

        safeThis->canvas.refreshBackground();
        safeThis->canvas.repaint();
        safeThis->syncBackgroundModeUi();
        safeThis->layerPanel.refreshThemeDisplay();
        safeThis->repaint();
    });

    content->setSize (620, 620);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (content);
    options.dialogTitle = "外观与背景";
    options.componentToCentreAround = this;
    options.dialogBackgroundColour = juce::Colour (0xff070b13);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

void MainComponent::openExportDialog()
{
    if (! audio.hasFile())
    {
        setStatus ("请先添加音乐，再导出视频。");
        return;
    }

    auto lastDirectory = audio.getCurrentFile().getParentDirectory();

    if (! lastDirectory.isDirectory())
        lastDirectory = juce::File::getSpecialLocation (juce::File::userMoviesDirectory);

    auto* content = new ExportDialog (audio.getCurrentFile(), renderer, theme, lastDirectory);
    content->setSize (660, 520);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (content);
    options.dialogTitle = "导出视频";
    options.componentToCentreAround = this;
    options.dialogBackgroundColour = juce::Colour (0xff070b13);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();

    setStatus ("已打开导出窗口：" + audio.getCurrentFile().getFileName());
}

void MainComponent::setStatus (const juce::String& message)
{
    statusLabel.setText (message, juce::dontSendNotification);
}

void MainComponent::openPresetGallery()
{
    auto safeThis = juce::Component::SafePointer<MainComponent> (this);
    auto content = createPresetGallery (
        presetStore, theme, renderer,
        [safeThis] (const juce::String& message)
        {
            if (safeThis == nullptr)
                return;

            safeThis->rebuildRendererFromPreset();
            safeThis->setStatus (message);
        },
        [safeThis] (const juce::String& message)
        {
            if (safeThis != nullptr)
                safeThis->setStatus (message);
        });

    if (content == nullptr)
        return;

    constexpr int maxVisibleHeight = 680;
    const int galleryWidth = content->getWidth();
    const int galleryHeight = content->getHeight();

    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "风格与预设";
    options.componentToCentreAround = this;
    options.dialogBackgroundColour = juce::Colour (0xff070b13);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;

    if (galleryHeight > maxVisibleHeight)
    {
        auto* viewport = new juce::Viewport();
        viewport->setScrollBarsShown (true, false);
        viewport->setScrollBarThickness (8);
        viewport->setWantsKeyboardFocus (false);
        viewport->setViewedComponent (content.release(), true);
        viewport->setSize (galleryWidth, maxVisibleHeight);
        options.content.setOwned (viewport);
    }
    else
    {
        options.content.setOwned (content.release());
    }

    options.launchAsync();
}

void MainComponent::rebuildRendererFromPreset()
{
    renderer.invalidateBackgroundCache();
    canvas.refreshBackground();
    syncBackgroundModeUi();
    layerPanel.refresh();
    repaint();
    canvas.repaint();
}

juce::String MainComponent::formatTime (double seconds)
{
    const auto totalSeconds = juce::jmax (0, (int) std::floor (seconds));
    const auto minutes = totalSeconds / 60;
    const auto secs = totalSeconds % 60;

    return juce::String (minutes).paddedLeft ('0', 2)
         + ":" + juce::String (secs).paddedLeft ('0', 2);
}

void MainComponent::parentHierarchyChanged()
{
    // 组件被加入窗口后注册按键监听，使 Esc / F11 能全局切换全屏
    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->addKeyListener (this);
}

bool MainComponent::keyPressed (const juce::KeyPress& key, juce::Component* /*originatingComponent*/)
{
    auto* window = findParentComponentOfClass<juce::DocumentWindow>();

    if (window == nullptr)
        return false;

    // Esc 退出演示/全屏
    if (key == juce::KeyPress::escapeKey && presentationMode)
    {
        setPresentationMode (false);
        return true;
    }

    // F11 切换演示/全屏
    if (key.getKeyCode() == juce::KeyPress::F11Key)
    {
        setPresentationMode (! presentationMode);
        return true;
    }

    return false;
}

} // namespace ms
