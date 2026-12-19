#pragma once

#include <JuceHeader.h>

namespace ms
{

juce::Font uiFont (float height, bool bold = false);

/** 界面配色与基础图形（暗色工作室风格）。 */
namespace ui
{
    inline juce::Colour textPrimary()    { return juce::Colour (0xffeef2fb); }
    inline juce::Colour textSecondary()  { return juce::Colour (0xff9fb0cb); }
    inline juce::Colour textMuted()      { return juce::Colour (0xff6b7e9e); }
    inline juce::Colour accent()         { return juce::Colour (0xff4dd0e1); }
    inline juce::Colour accentBright()   { return juce::Colour (0xff7fe7f2); }
    inline juce::Colour accentViolet()   { return juce::Colour (0xffa78bfa); }
    inline juce::Colour panelTop()       { return juce::Colour (0xff101a2d); }
    inline juce::Colour panelBottom()    { return juce::Colour (0xff0c1423); }
    inline juce::Colour panelStroke()    { return juce::Colour (0x16ffffff); }
    inline juce::Colour insetFill()      { return juce::Colour (0xff0a111e); }
    inline juce::Colour insetStroke()    { return juce::Colour (0x12ffffff); }
    inline juce::Colour selectionFill()  { return juce::Colour (0xff193650); }

    /** 面板卡片：上下渐变 + 细描边 + 顶部柔和高光。 */
    void drawCard (juce::Graphics& g, juce::Rectangle<float> bounds, float radius = 14.0f);

    /** 页面底色：深蓝垂直渐变 + 两处径向柔光（按给定尺寸铺满当前裁剪区）。 */
    void drawPageBackground (juce::Graphics& g, float width, float height);

    /** 内嵌容器（列表底、设置分组等）。 */
    void drawInset (juce::Graphics& g, juce::Rectangle<float> bounds, float radius = 10.0f);

    /** 胶囊/徽标底。 */
    void drawPill (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour fill,
                   juce::Colour stroke, float strokeWidth = 1.0f);
}

class AppLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    AppLookAndFeel();

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;
    juce::Font getLabelFont (juce::Label&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    juce::Font getPopupMenuFont() override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height,
                        bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                        bool isMouseOver, bool isMouseDown) override;

    void drawProgressBar (juce::Graphics&, juce::ProgressBar&, int width, int height,
                          double progress, const juce::String& textToShow) override;
};

} // namespace ms
