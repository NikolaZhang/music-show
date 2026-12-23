#pragma once

#include <JuceHeader.h>

namespace ms
{

enum class IconGlyph
{
    play,
    pause,
    stop,
    plus,
    trash,
    chevronUp,
    chevronDown,
    eye,
    eyeOff,
    video,
    palette,
    save,
    load,
    expand,
    collapse,
    bgNone,
    bgColour,
    bgImage,
    bgVideo,
    musicNote,
    sparkle,
    speaker,
    danmaku,
    restart,
    folder,
    repeat,
    repeatOne,
    shuffle,
    sequential,
    next
};

/** 把图标绘制成可填充路径（24x24 设计网格，等比缩放进 area）。 */
juce::Path createIconPath (IconGlyph glyph, juce::Rectangle<float> area);

/** 纯展示用的小图标组件。 */
class IconComponent final : public juce::Component
{
public:
    explicit IconComponent (IconGlyph glyphToShow = IconGlyph::musicNote);

    void setGlyph (IconGlyph newGlyph);
    void setIconColour (juce::Colour newColour);

    void paint (juce::Graphics& g) override;

private:
    IconGlyph glyph;
    juce::Colour colour { 0xff8fa3c8 };
};

/** 应用图标：渐变圆角方块 + 白色频谱柱。界面品牌标志与 exe 图标共用这一套绘制。 */
void drawAppIcon (juce::Graphics& g, juce::Rectangle<float> area);

/** 生成透明底的应用图标位图（软件光栅，用于导出 PNG）。 */
juce::Image createAppIconImage (int size);

/** 应用品牌标志：应用图标的界面内展示。 */
class BrandMark final : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
};

/** 图标按钮：可只显示图标，也可图标+文字。 */
class IconButton final : public juce::Button
{
public:
    enum class Style
    {
        primary,   // 渐变主按钮（播放、导出）
        standard,  // 深色底板
        ghost      // 透明背景
    };

    IconButton (const juce::String& name, IconGlyph glyphToShow, Style styleToUse = Style::standard);

    void setGlyph (IconGlyph newGlyph);
    IconGlyph getGlyph() const noexcept { return glyph; }

    void setLabelText (const juce::String& text);
    void setStyle (Style newStyle);
    void setIconSize (float size);
    void setLabelFontHeight (float height);
    void setAccentTint (juce::Colour tint);   // primary 按钮的强调色渐变（空 = 默认青色）

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

private:
    IconGlyph glyph;
    Style style;
    juce::String labelText;
    float iconSize = 19.0f;
    float labelFontHeight = 13.5f;
    juce::Colour accentTint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IconButton)
};

} // namespace ms
