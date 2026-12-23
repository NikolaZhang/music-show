#pragma once

#include <JuceHeader.h>
#include "../Core/Theme.h"
#include "AppIcons.h"
#include <functional>
#include <memory>

namespace ms
{

class ThemeColourButton;
class ModeCardButton;

class AppearanceDialog final : public juce::Component
{
public:
    AppearanceDialog (Theme& themeToEdit, std::function<void()> onChangedCallback);
    ~AppearanceDialog() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void setMode (Theme::BackgroundMode mode);
    void updateModeUi();
    void refreshBackgroundSummary();
    void chooseBackgroundMedia();
    void clearBackgroundMedia();
    void notifyChanged();

    Theme& theme;
    std::function<void()> onChanged;

    juce::Label titleLabel;
    juce::Label subtitleLabel;

    juce::Label modeSectionLabel;
    std::unique_ptr<ModeCardButton> noneModeButton;
    std::unique_ptr<ModeCardButton> gradientModeButton;
    std::unique_ptr<ModeCardButton> imageModeButton;
    std::unique_ptr<ModeCardButton> videoModeButton;

    juce::Label backgroundSectionLabel;
    std::unique_ptr<ThemeColourButton> topColourButton;
    std::unique_ptr<ThemeColourButton> bottomColourButton;
    juce::Label imageFileLabel;
    IconButton chooseBackgroundButton { "选择图片", IconGlyph::bgImage, IconButton::Style::standard };
    IconButton clearBackgroundButton { "清除背景图", IconGlyph::trash, IconButton::Style::ghost };
    juce::Label opacityLabel;
    juce::Slider opacitySlider;
    juce::ToggleButton videoAudioToggle { "播放视频音频" };

    juce::Label coloursSectionLabel;
    std::unique_ptr<ThemeColourButton> accentButton;
    std::unique_ptr<ThemeColourButton> accent2Button;

    juce::ToggleButton hudToggle { "显示角落信息（HUD）" };
    juce::TextButton closeButton { "完成" };
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Rectangle<int> backgroundPanelBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppearanceDialog)
};

} // namespace ms
