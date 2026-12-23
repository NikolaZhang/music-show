#include "AppearanceDialog.h"
#include "AppLookAndFeel.h"

namespace ms
{

namespace
{

class ColourSelectorContent final : public juce::Component,
                                    private juce::ChangeListener
{
public:
    explicit ColourSelectorContent (juce::Colour initialColour)
        : selector (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders)
    {
        selector.setCurrentColour (initialColour, juce::dontSendNotification);
        selector.addChangeListener (this);
        addAndMakeVisible (selector);
        setSize (280, 340);
    }

    ~ColourSelectorContent() override
    {
        selector.removeChangeListener (this);
    }

    void resized() override
    {
        selector.setBounds (getLocalBounds().reduced (4));
    }

    std::function<void (juce::Colour)> onChange;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (onChange != nullptr)
            onChange (selector.getCurrentColour());
    }

    juce::ColourSelector selector;
};

constexpr int modeCardHeight = 82;
constexpr int backgroundPanelHeight = 148;
constexpr int colourCardHeight = 62;

} // namespace

//==============================================================================
/** 颜色卡片：色块 + 名称 + 十六进制值，点击弹出取色器。 */
class ThemeColourButton final : public juce::Button
{
public:
    ThemeColourButton (const juce::String& caption, juce::Colour initialColour)
        : juce::Button (caption), label (caption), currentColour (initialColour)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = [this] { openSelector(); };
    }

    void setCurrentColour (juce::Colour newColour)
    {
        currentColour = newColour;
        repaint();
    }

    juce::Colour getCurrentColour() const noexcept { return currentColour; }

    std::function<void (juce::Colour)> onColourChanged;

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const auto radius = juce::jmin (11.0f, bounds.getHeight() * 0.28f);

        g.setColour (down ? juce::Colour (0xff0b1424)
                          : (highlighted ? juce::Colour (0xff132139) : juce::Colour (0xff0d1628)));
        g.fillRoundedRectangle (bounds, radius);

        g.setColour (highlighted ? juce::Colour (0xff3d6d8f) : juce::Colour (0xff23324c));
        g.drawRoundedRectangle (bounds, radius, 1.0f);

        const auto swatchSize = juce::jmin (30.0f, bounds.getHeight() - 16.0f);
        const auto swatch = juce::Rectangle<float> (swatchSize, swatchSize)
                                .withCentre ({ bounds.getX() + 10.0f + swatchSize * 0.5f, bounds.getCentreY() });

        g.setColour (currentColour);
        g.fillRoundedRectangle (swatch, 8.0f);

        // 色块顶部柔和高光 + 细描边，深色下也有立体感
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip;
            clip.addRoundedRectangle (swatch, 8.0f);
            g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f),
                                                     swatch.getCentreX(), swatch.getY(),
                                                     juce::Colours::white.withAlpha (0.0f),
                                                     swatch.getCentreX(), swatch.getCentreY() + 2.0f, false));
            g.fillRect (swatch.withHeight (swatch.getHeight() * 0.55f));
        }

        g.setColour (juce::Colours::white.withAlpha (0.24f));
        g.drawRoundedRectangle (swatch.reduced (0.5f), 8.0f, 1.0f);

        const auto textX = swatch.getRight() + 10.0f;
        const auto textRight = bounds.getRight() - 26.0f;

        g.setColour (ui::textMuted());
        g.setFont (uiFont (10.5f));
        g.drawText (label,
                    juce::Rectangle<float> (textX, bounds.getY() + 8.0f, juce::jmax (0.0f, textRight - textX), 15.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (ui::textPrimary());
        g.setFont (uiFont (12.5f, true));
        g.drawText ("#" + currentColour.toDisplayString (false).toUpperCase(),
                    juce::Rectangle<float> (textX, bounds.getCentreY() - 1.0f, juce::jmax (0.0f, textRight - textX), 20.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (highlighted ? ui::textSecondary() : ui::textMuted());
        g.fillPath (createIconPath (IconGlyph::palette,
                                    juce::Rectangle<float> (13.0f, 13.0f).withCentre ({ bounds.getRight() - 17.0f, bounds.getCentreY() })));
    }

private:
    void openSelector()
    {
        auto content = std::make_unique<ColourSelectorContent> (currentColour);
        auto safeThis = juce::Component::SafePointer<ThemeColourButton> (this);

        content->onChange = [safeThis] (juce::Colour colour)
        {
            if (safeThis == nullptr)
                return;

            safeThis->currentColour = colour;
            safeThis->repaint();

            if (safeThis->onColourChanged != nullptr)
                safeThis->onColourChanged (colour);
        };

        juce::CallOutBox::launchAsynchronously (std::move (content), getScreenBounds(), nullptr);
    }

    juce::String label;
    juce::Colour currentColour;
};

//==============================================================================
/** 背景模式卡片：图标 + 名称 + 一行说明，选中后描边与底色高亮并显示对勾。 */
class ModeCardButton final : public juce::Button
{
public:
    ModeCardButton (const juce::String& name, const juce::String& titleText,
                    const juce::String& descriptionText, IconGlyph glyphToShow)
        : juce::Button (name), title (titleText), description (descriptionText), glyph (glyphToShow)
    {
        setClickingTogglesState (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        const auto radius = 12.0f;
        const auto selected = getToggleState();
        const auto enabled = isEnabled();
        const auto hovered = highlighted && enabled && ! down;

        if (! enabled)
            g.setOpacity (0.5f);

        const auto fill = selected ? juce::Colour (0xff12283d)
                          : down   ? juce::Colour (0xff0c1525)
                          : hovered ? juce::Colour (0xff111d32)
                                    : juce::Colour (0xff0d1626);
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, radius);

        g.setColour (selected ? ui::accent().withAlpha (0.78f)
                              : (hovered ? juce::Colour (0xff3d6d8f) : juce::Colour (0xff23324c)));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, selected ? 1.4f : 1.0f);

        // 图标胶囊
        const auto chip = juce::Rectangle<float> (28.0f, 28.0f).withPosition (bounds.getX() + 9.0f, bounds.getY() + 16.0f);
        g.setColour (selected ? ui::accent().withAlpha (0.20f) : juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (chip, 8.5f);
        g.setColour (selected ? ui::accentBright() : ui::textSecondary());
        g.fillPath (createIconPath (glyph, chip.reduced (6.5f)));

        const auto textX = chip.getRight() + 8.0f;
        const auto textWidth = juce::jmax (0.0f, bounds.getRight() - textX - 18.0f);

        g.setColour (ui::textPrimary());
        g.setFont (uiFont (12.5f, true));
        g.drawFittedText (title,
                          juce::Rectangle<float> (textX, bounds.getY() + 13.0f, textWidth, 18.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.8f);

        g.setColour (selected ? juce::Colour (0xffb9cde4) : ui::textMuted());
        g.setFont (uiFont (10.5f));
        g.drawFittedText (description,
                          juce::Rectangle<float> (textX, bounds.getY() + 32.0f, textWidth, 44.0f).toNearestInt(),
                          juce::Justification::topLeft, 3, 0.85f);

        if (selected)
        {
            const auto dot = juce::Rectangle<float> (15.0f, 15.0f)
                                 .withCentre ({ bounds.getRight() - 11.5f, bounds.getY() + 11.5f });
            g.setColour (ui::accent());
            g.fillEllipse (dot);

            juce::Path check;
            check.startNewSubPath (dot.getX() + 3.9f, dot.getCentreY() + 0.2f);
            check.lineTo (dot.getCentreX() - 0.6f, dot.getBottom() - 4.1f);
            check.lineTo (dot.getRight() - 3.7f, dot.getY() + 4.3f);
            g.setColour (juce::Colour (0xff04272f));
            g.strokePath (check, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

private:
    juce::String title;
    juce::String description;
    IconGlyph glyph;
};

//==============================================================================
AppearanceDialog::AppearanceDialog (Theme& themeToEdit, std::function<void()> onChangedCallback)
    : theme (themeToEdit), onChanged (std::move (onChangedCallback))
{
    setOpaque (true);

    titleLabel.setText ("外观与背景", juce::dontSendNotification);
    titleLabel.setFont (uiFont (19.0f, true));
    titleLabel.setColour (juce::Label::textColourId, ui::textPrimary());

    subtitleLabel.setText ("调整背景模式、主题色彩与 HUD；主题主色 / 副色会应用到跟随主题的效果层。", juce::dontSendNotification);
    subtitleLabel.setFont (uiFont (11.5f));
    subtitleLabel.setColour (juce::Label::textColourId, ui::textMuted());

    for (auto* section : { &modeSectionLabel, &backgroundSectionLabel, &coloursSectionLabel })
    {
        section->setFont (uiFont (12.5f, true));
        section->setColour (juce::Label::textColourId, ui::textSecondary());
    }

    modeSectionLabel.setText ("背景模式", juce::dontSendNotification);
    backgroundSectionLabel.setText ("背景设置", juce::dontSendNotification);
    coloursSectionLabel.setText ("主题色彩", juce::dontSendNotification);

    noneModeButton = std::make_unique<ModeCardButton> ("无背景", "无背景", "透明画布\n可导出透明视频", IconGlyph::bgNone);
    gradientModeButton = std::make_unique<ModeCardButton> ("自定义颜色", "自定义颜色", "顶部与底部\n双色渐变", IconGlyph::bgColour);
    imageModeButton = std::make_unique<ModeCardButton> ("背景图", "背景图", "图片背景\n与明暗遮罩", IconGlyph::bgImage);
    videoModeButton = std::make_unique<ModeCardButton> ("视频背景", "视频背景", "循环播放视频\n作为背景", IconGlyph::bgVideo);

    noneModeButton->onClick = [this] { setMode (Theme::BackgroundMode::none); };
    gradientModeButton->onClick = [this] { setMode (Theme::BackgroundMode::gradient); };
    imageModeButton->onClick = [this] { setMode (Theme::BackgroundMode::image); };
    videoModeButton->onClick = [this] { setMode (Theme::BackgroundMode::video); };

    topColourButton = std::make_unique<ThemeColourButton> ("顶部颜色", theme.backgroundTop);
    bottomColourButton = std::make_unique<ThemeColourButton> ("底部颜色", theme.backgroundBottom);
    accentButton = std::make_unique<ThemeColourButton> ("主色", theme.accent);
    accent2Button = std::make_unique<ThemeColourButton> ("副色", theme.accent2);
    accentButton->setTooltip ("主题主色：应用到所有开启「跟随主题色彩」的效果层（在层设置中可关闭或改用自定义颜色）");
    accent2Button->setTooltip ("主题副色：跟随主题的效果层在双色渐变、辅助装饰中使用的第二颜色");

    topColourButton->onColourChanged = [this] (juce::Colour c) { theme.backgroundTop = c; notifyChanged(); };
    bottomColourButton->onColourChanged = [this] (juce::Colour c) { theme.backgroundBottom = c; notifyChanged(); };
    accentButton->onColourChanged = [this] (juce::Colour c) { theme.accent = c; notifyChanged(); };
    accent2Button->onColourChanged = [this] (juce::Colour c) { theme.accent2 = c; notifyChanged(); };

    imageFileLabel.setFont (uiFont (12.0f));
    imageFileLabel.setColour (juce::Label::textColourId, ui::textSecondary());
    imageFileLabel.setJustificationType (juce::Justification::centredLeft);

    chooseBackgroundButton.setLabelText ("选择图片");
    chooseBackgroundButton.setIconSize (15.0f);
    chooseBackgroundButton.setLabelFontHeight (11.5f);
    chooseBackgroundButton.setTooltip ("选择背景图片（支持 PNG / JPG / BMP / WebP）");
    chooseBackgroundButton.onClick = [this] { chooseBackgroundMedia(); };

    clearBackgroundButton.setIconSize (16.0f);
    clearBackgroundButton.setTooltip ("清除背景图片（不改变当前背景模式）");
    clearBackgroundButton.onClick = [this] { clearBackgroundMedia(); };

    opacityLabel.setText ("背景图明暗", juce::dontSendNotification);
    opacityLabel.setFont (uiFont (12.0f));
    opacityLabel.setColour (juce::Label::textColourId, ui::textSecondary());

    opacitySlider.setSliderStyle (juce::Slider::LinearHorizontal);
    opacitySlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
    opacitySlider.setRange (0.0, 1.0, 0.01);
    opacitySlider.setValue (theme.backgroundImageOpacity, juce::dontSendNotification);
    opacitySlider.setTooltip ("调节背景图的整体明暗：数值越大画面越暗，0 为图片原始亮度。仅影响显示效果，不改变图片文件本身。");
    opacitySlider.onValueChange = [this]
    {
        // 图片与视频共用同一组明暗控件，按当前模式写回对应参数
        if (theme.backgroundMode == Theme::BackgroundMode::video)
            theme.backgroundVideoOpacity = (float) opacitySlider.getValue();
        else
            theme.backgroundImageOpacity = (float) opacitySlider.getValue();

        notifyChanged();
    };

    videoAudioToggle.setToggleState (theme.backgroundVideoAudio, juce::dontSendNotification);
    videoAudioToggle.setColour (juce::ToggleButton::textColourId, ui::textPrimary());
    videoAudioToggle.setTooltip ("开启后循环播放背景视频自带的声音（与音乐混合输出）；关闭则背景视频静音。仅影响实时预览，不改变导出的音频。");
    videoAudioToggle.onClick = [this]
    {
        theme.backgroundVideoAudio = videoAudioToggle.getToggleState();
        notifyChanged();
    };

    hudToggle.setToggleState (theme.showHud, juce::dontSendNotification);
    hudToggle.setColour (juce::ToggleButton::textColourId, ui::textPrimary());
    hudToggle.setTooltip ("在画面四角叠加曲目名、时间与进度等信息");
    hudToggle.onClick = [this]
    {
        theme.showHud = hudToggle.getToggleState();
        notifyChanged();
    };

    closeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2bbbd4));
    closeButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2bbbd4));
    closeButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff03252c));
    closeButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff03252c));
    closeButton.onClick = [this]
    {
        if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>())
            dialog->exitModalState (0);
    };

    for (auto* component : { static_cast<juce::Component*> (&titleLabel),
                             static_cast<juce::Component*> (&subtitleLabel),
                             static_cast<juce::Component*> (&modeSectionLabel),
                             static_cast<juce::Component*> (noneModeButton.get()),
                             static_cast<juce::Component*> (gradientModeButton.get()),
                             static_cast<juce::Component*> (imageModeButton.get()),
                             static_cast<juce::Component*> (videoModeButton.get()),
                             static_cast<juce::Component*> (&backgroundSectionLabel),
                             static_cast<juce::Component*> (topColourButton.get()),
                             static_cast<juce::Component*> (bottomColourButton.get()),
                             static_cast<juce::Component*> (&imageFileLabel),
                             static_cast<juce::Component*> (&chooseBackgroundButton),
                             static_cast<juce::Component*> (&clearBackgroundButton),
                             static_cast<juce::Component*> (&opacityLabel),
                             static_cast<juce::Component*> (&opacitySlider),
                             static_cast<juce::Component*> (&videoAudioToggle),
                             static_cast<juce::Component*> (&coloursSectionLabel),
                             static_cast<juce::Component*> (accentButton.get()),
                             static_cast<juce::Component*> (accent2Button.get()),
                             static_cast<juce::Component*> (&hudToggle),
                             static_cast<juce::Component*> (&closeButton) })
        addAndMakeVisible (*component);

    updateModeUi();
}

AppearanceDialog::~AppearanceDialog() = default;

void AppearanceDialog::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff070b13));

    // 左上柔光
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x224dd0e1), 60.0f, 0.0f,
                                             juce::Colour (0x004dd0e1), 480.0f, 0.0f, true));
    g.fillRect (0, 0, getWidth(), 150);

    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawHorizontalLine (62, 20.0f, (float) getWidth() - 20.0f);
    g.drawHorizontalLine (getHeight() - 56, 20.0f, (float) getWidth() - 20.0f);

    // 背景设置面板
    ui::drawInset (g, backgroundPanelBounds.toFloat(), 12.0f);

    if (theme.backgroundMode == Theme::BackgroundMode::none)
    {
        const auto panel = backgroundPanelBounds.toFloat().reduced (14.0f, 0.0f);
        const auto chip = juce::Rectangle<float> (34.0f, 34.0f)
                              .withCentre ({ panel.getX() + 17.0f, panel.getCentreY() });

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (chip, 10.0f);
        g.setColour (ui::textSecondary());
        g.fillPath (createIconPath (IconGlyph::bgNone, chip.reduced (8.0f)));

        const auto textX = chip.getRight() + 12.0f;
        const auto textWidth = panel.getRight() - textX - 10.0f;

        g.setColour (ui::textPrimary());
        g.setFont (uiFont (13.0f, true));
        g.drawText ("透明画布",
                    juce::Rectangle<float> (textX, panel.getCentreY() - 31.0f, textWidth, 20.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.5f));
        g.drawFittedText ("可视化区域只显示效果层，预览以棋盘格示意透明范围。导出 MOV / WebM 时保留 Alpha 透明通道；"
                          "MP4 不支持透明，会自动以自定义颜色渐变铺底。",
                          juce::Rectangle<float> (textX, panel.getCentreY() - 8.0f, textWidth, 42.0f).toNearestInt(),
                          juce::Justification::topLeft, 2);
    }
}

void AppearanceDialog::resized()
{
    auto area = getLocalBounds().reduced (20, 16);

    titleLabel.setBounds (area.removeFromTop (28));
    area.removeFromTop (2);
    subtitleLabel.setBounds (area.removeFromTop (18));
    area.removeFromTop (22);

    modeSectionLabel.setBounds (area.removeFromTop (18));
    area.removeFromTop (8);

    auto modeRow = area.removeFromTop (modeCardHeight);
    const auto cardGap = 10;
    const auto cardWidth = (modeRow.getWidth() - cardGap * 3) / 4;

    noneModeButton->setBounds (modeRow.removeFromLeft (cardWidth));
    modeRow.removeFromLeft (cardGap);
    gradientModeButton->setBounds (modeRow.removeFromLeft (cardWidth));
    modeRow.removeFromLeft (cardGap);
    imageModeButton->setBounds (modeRow.removeFromLeft (cardWidth));
    modeRow.removeFromLeft (cardGap);
    videoModeButton->setBounds (modeRow.removeFromLeft (cardWidth));

    area.removeFromTop (20);

    backgroundSectionLabel.setBounds (area.removeFromTop (18));
    area.removeFromTop (8);
    backgroundPanelBounds = area.removeFromTop (backgroundPanelHeight);
    area.removeFromTop (20);

    // 渐变颜色卡（仅「自定义颜色」模式显示）
    {
        auto panel = backgroundPanelBounds.reduced (12, 0);
        const auto gap = 12;
        const auto cardW = (panel.getWidth() - gap) / 2;
        const auto y = backgroundPanelBounds.getY() + (backgroundPanelBounds.getHeight() - colourCardHeight) / 2;

        topColourButton->setBounds (panel.getX(), y, cardW, colourCardHeight);
        bottomColourButton->setBounds (panel.getX() + cardW + gap, y, cardW, colourCardHeight);
    }

    // 背景图 / 视频背景控件（两种模式共用同一布局）
    {
        auto imageArea = backgroundPanelBounds.reduced (12, 16);
        auto imageRow = imageArea.removeFromTop (28);

        clearBackgroundButton.setBounds (imageRow.removeFromRight (30));
        imageRow.removeFromRight (6);
        chooseBackgroundButton.setBounds (imageRow.removeFromRight (98));
        imageRow.removeFromRight (8);
        imageFileLabel.setBounds (imageRow);

        imageArea.removeFromTop (10);

        auto opacityRow = imageArea.removeFromTop (30);
        opacityLabel.setBounds (opacityRow.removeFromLeft (82));
        opacitySlider.setBounds (opacityRow);

        imageArea.removeFromTop (4);
        videoAudioToggle.setBounds (imageArea.removeFromTop (26).withTrimmedLeft (76));
    }

    coloursSectionLabel.setBounds (area.removeFromTop (18));
    area.removeFromTop (8);

    auto colourRow = area.removeFromTop (colourCardHeight);
    const auto colourGap = 12;
    const auto colourWidth = (colourRow.getWidth() - colourGap) / 2;

    accentButton->setBounds (colourRow.removeFromLeft (colourWidth));
    colourRow.removeFromLeft (colourGap);
    accent2Button->setBounds (colourRow.removeFromLeft (colourWidth));

    area.removeFromTop (18);
    hudToggle.setBounds (area.removeFromTop (26));

    auto buttonRow = getLocalBounds().reduced (20, 16).removeFromBottom (36);
    closeButton.setBounds (buttonRow.removeFromRight (108));
}

void AppearanceDialog::setMode (Theme::BackgroundMode mode)
{
    if (theme.backgroundMode == mode)
        return;

    theme.backgroundMode = mode;
    updateModeUi();
    notifyChanged();
}

void AppearanceDialog::updateModeUi()
{
    const auto mode = theme.backgroundMode;

    noneModeButton->setToggleState (mode == Theme::BackgroundMode::none, juce::dontSendNotification);
    gradientModeButton->setToggleState (mode == Theme::BackgroundMode::gradient, juce::dontSendNotification);
    imageModeButton->setToggleState (mode == Theme::BackgroundMode::image, juce::dontSendNotification);
    videoModeButton->setToggleState (mode == Theme::BackgroundMode::video, juce::dontSendNotification);

    const auto isGradient = mode == Theme::BackgroundMode::gradient;
    const auto isImage = mode == Theme::BackgroundMode::image;
    const auto isVideo = mode == Theme::BackgroundMode::video;
    const auto showMediaControls = isImage || isVideo;

    topColourButton->setVisible (isGradient);
    bottomColourButton->setVisible (isGradient);

    imageFileLabel.setVisible (showMediaControls);
    chooseBackgroundButton.setVisible (showMediaControls);
    clearBackgroundButton.setVisible (showMediaControls);
    opacityLabel.setVisible (showMediaControls);
    opacitySlider.setVisible (showMediaControls);
    videoAudioToggle.setVisible (isVideo);
    videoAudioToggle.setToggleState (theme.backgroundVideoAudio, juce::dontSendNotification);

    if (isVideo)
    {
        chooseBackgroundButton.setLabelText ("选择视频");
        chooseBackgroundButton.setTooltip ("选择背景视频（支持 ffmpeg 可解码的 MP4 / MOV / WebM / MKV / AVI 等格式）");
        clearBackgroundButton.setTooltip ("清除背景视频（不改变当前背景模式）");
        opacityLabel.setText ("视频明暗", juce::dontSendNotification);
        opacitySlider.setTooltip ("调节背景视频的整体明暗：数值越大画面越暗，0 为视频原始亮度。仅影响显示效果，不改变视频文件本身。");
        opacitySlider.setValue (theme.backgroundVideoOpacity, juce::dontSendNotification);
    }
    else if (isImage)
    {
        chooseBackgroundButton.setLabelText ("选择图片");
        chooseBackgroundButton.setTooltip ("选择背景图片（支持 PNG / JPG / BMP / WebP）");
        clearBackgroundButton.setTooltip ("清除背景图片（不改变当前背景模式）");
        opacityLabel.setText ("背景图明暗", juce::dontSendNotification);
        opacitySlider.setTooltip ("调节背景图的整体明暗：数值越大画面越暗，0 为图片原始亮度。仅影响显示效果，不改变图片文件本身。");
        opacitySlider.setValue (theme.backgroundImageOpacity, juce::dontSendNotification);
    }

    refreshBackgroundSummary();
    repaint();
}

void AppearanceDialog::refreshBackgroundSummary()
{
    if (theme.backgroundMode == Theme::BackgroundMode::video)
    {
        const auto hasVideo = theme.backgroundVideo.existsAsFile();

        imageFileLabel.setText (hasVideo ? theme.backgroundVideo.getFileName()
                                         : juce::String ("尚未选择视频（预览将回退为自定义颜色渐变）"),
                                juce::dontSendNotification);
        imageFileLabel.setColour (juce::Label::textColourId, hasVideo ? ui::textPrimary() : ui::textMuted());
        clearBackgroundButton.setEnabled (hasVideo);
        return;
    }

    const auto hasImage = theme.backgroundImage.existsAsFile();

    if (hasImage)
        imageFileLabel.setText (theme.backgroundImage.getFileName(), juce::dontSendNotification);
    else
        imageFileLabel.setText ("尚未选择图片（预览将回退为自定义颜色渐变）", juce::dontSendNotification);

    imageFileLabel.setColour (juce::Label::textColourId, hasImage ? ui::textPrimary() : ui::textMuted());
    clearBackgroundButton.setEnabled (hasImage);
}

void AppearanceDialog::chooseBackgroundMedia()
{
    const bool forVideo = theme.backgroundMode == Theme::BackgroundMode::video;

    fileChooser = std::make_unique<juce::FileChooser> (
        forVideo ? "选择背景视频" : "选择背景图片",
        juce::File::getSpecialLocation (forVideo ? juce::File::userMoviesDirectory
                                                 : juce::File::userPicturesDirectory),
        forVideo ? "*.mp4;*.mov;*.m4v;*.webm;*.mkv;*.avi;*.wmv;*.flv;*.mpg;*.mpeg;*.ts"
                 : "*.png;*.jpg;*.jpeg;*.bmp;*.webp");

    auto safeThis = juce::Component::SafePointer<AppearanceDialog> (this);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis, forVideo] (const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;

        const auto file = chooser.getResult();

        if (file.existsAsFile())
        {
            if (forVideo)
                safeThis->theme.backgroundVideo = file;
            else
                safeThis->theme.backgroundImage = file;

            safeThis->refreshBackgroundSummary();
            safeThis->notifyChanged();
        }
    });
}

void AppearanceDialog::clearBackgroundMedia()
{
    if (theme.backgroundMode == Theme::BackgroundMode::video)
        theme.backgroundVideo = juce::File();
    else
        theme.backgroundImage = juce::File();

    refreshBackgroundSummary();
    notifyChanged();
}

void AppearanceDialog::notifyChanged()
{
    repaint();

    if (onChanged != nullptr)
        onChanged();
}

} // namespace ms
