#include "SidePanels.h"
#include "AppLookAndFeel.h"
#include "AppIcons.h"
#include "../Core/DanmakuStore.h"
#include "../Core/EffectPresetStore.h"
#include "../Visual/LayerRegistry.h"
#include "../Visual/DanmakuPattern.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <vector>

namespace ms
{

namespace
{

//==============================================================================
// 画廊尺寸常量
//==============================================================================
constexpr int galleryWidth        = 760;
constexpr int galleryPadX         = 24;
constexpr int galleryPadTop       = 20;
constexpr int galleryHeaderHeight = 40;
constexpr int galleryTabsGap      = 14;
constexpr int galleryTabHeight    = 28;
constexpr int galleryContentTop   = galleryPadTop + galleryHeaderHeight + galleryTabsGap + galleryTabHeight + 16;
constexpr int galleryBottomPad    = 24;
constexpr int sectionHeaderHeight = 24;
constexpr int sectionHeaderGap    = 10;
constexpr int sectionGap          = 24;
constexpr int emptyStateHeight    = 64;

constexpr int gridColumns       = 3;
constexpr int gridGap           = 12;
constexpr int gridCardWidth     = (galleryWidth - galleryPadX * 2 - gridGap * (gridColumns - 1)) / gridColumns;
constexpr int builtinCardHeight = 64;
constexpr int danmakuCardHeight = 46;
constexpr int sliderTrayGap     = 6;
constexpr int sliderTrayHeight  = 62;
constexpr int chipHeight        = 24;
constexpr int chipGap           = 6;
constexpr int trayPaddingX      = 8;
constexpr int trayPaddingY      = 8;

int measureTextWidth (const juce::Font& font, const juce::String& text)
{
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text));
}

//==============================================================================
// 内置效果配色与一句话说明
//==============================================================================
struct BuiltinEffectStyle
{
    const char* typeId;
    const char* description;
    juce::uint32 accent;
};

const BuiltinEffectStyle builtinEffectStyles[] =
{
    { "spectrum_bars",           "柱状频谱随节拍起伏", 0xff4dd0e1 },
    { "waveform",                "实时音频波形振荡",   0xff5eead4 },
    { "radial_spectrum",         "环形放射频谱柱",     0xffa78bfa },
    { "particles",               "漂浮微粒随乐律动",   0xffe879f9 },
    { "spectrum_curve",          "平滑曲线勾勒频谱",   0xff60a5fa },
    { "fireworks",               "鼓点绽放绚烂烟花",   0xfffb7185 },
    { "mirror_spectrum",         "左右镜像对称频谱",   0xff38bdf8 },
    { "spectrogram_waterfall",   "频谱随时间倾泻而下", 0xff34d399 },
    { "spectrum_wall_3d",        "透视立体频谱墙",     0xff818cf8 },
    { "bass_pulse_ripple",       "低音鼓点扩散波纹",   0xff2dd4bf },
    { "mesh_grid",               "律动网格起伏拉伸",   0xff7dd3fc },
    { "particle_cloud_spectrum", "粒子云团勾勒频谱",   0xfff472b6 },
    { "lissajous_scope",         "利萨茹图形描摹声波", 0xffa3e635 },
    { "spectrum_mountains",      "层叠山脉状频谱",     0xfffbbf24 },
    { "kaleidoscope",            "多面镜像万花筒",     0xffc084fc },
    { "audio_ribbon",            "流光丝带随频飘动",   0xfffb923c },
    { "sound_sphere",            "旋转星球声波环绕",   0xff93c5fd },
};

struct EffectMeta
{
    juce::String description;
    juce::Colour accent;
};

EffectMeta getBuiltinMeta (const juce::String& typeId)
{
    for (const auto& style : builtinEffectStyles)
        if (typeId == style.typeId)
            return { style.description, juce::Colour (style.accent) };

    return { "可视化效果", ui::accent() };
}

/** 弹幕自定义颜色可能偏暗，保证在深色底上足够醒目。 */
juce::Colour makeReadableAccent (juce::Colour colour)
{
    const auto saturation = juce::jmax (colour.getSaturation(), 0.55f);
    const auto brightness = juce::jlimit (0.72f, 0.95f, colour.getBrightness());
    return juce::Colour::fromHSV (colour.getHue(), saturation, brightness, 1.0f);
}

//==============================================================================
// 效果图标（24x24 设计网格，与 AppIcons 风格一致）
//==============================================================================
void appendStrokedLine (juce::Path& target, const juce::Path& line, float thicknessUnits, float scale)
{
    juce::Path stroked;
    juce::PathStrokeType stroke (thicknessUnits * scale, juce::PathStrokeType::curved,
                                 juce::PathStrokeType::rounded);
    stroke.createStrokedPath (stroked, line);
    target.addPath (stroked);
}

juce::Path createEffectGlyphPath (const juce::String& typeId, juce::Rectangle<float> area)
{
    const auto scale = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
    const auto originX = area.getCentreX() - 12.0f * scale;
    const auto originY = area.getCentreY() - 12.0f * scale;

    const auto X = [scale, originX] (float v) { return originX + v * scale; };
    const auto Y = [scale, originY] (float v) { return originY + v * scale; };
    const auto S = [scale] (float v) { return v * scale; };
    constexpr auto twoPi = juce::MathConstants<float>::twoPi;
    constexpr auto halfPi = juce::MathConstants<float>::halfPi;

    juce::Path path;
    path.setUsingNonZeroWinding (true);

    const auto addBar = [&] (float left, float bottomY, float width, float height)
    {
        path.addRoundedRectangle (X (left), Y (bottomY - height), S (width), S (height), S (width * 0.5f));
    };
    const auto addDot = [&] (float cx, float cy, float radius)
    {
        path.addEllipse (X (cx - radius), Y (cy - radius), S (radius * 2.0f), S (radius * 2.0f));
    };
    const auto strokePolyline = [&] (std::initializer_list<juce::Point<float>> points, float thickness,
                                     bool closed = false)
    {
        juce::Path line;
        bool first = true;

        for (const auto& p : points)
        {
            if (first)
            {
                line.startNewSubPath (X (p.x), Y (p.y));
                first = false;
            }
            else
            {
                line.lineTo (X (p.x), Y (p.y));
            }
        }

        if (closed)
            line.closeSubPath();

        appendStrokedLine (path, line, thickness, scale);
    };

    if (typeId == "spectrum_bars")
    {
        const float heights[] = { 8.0f, 15.0f, 11.0f, 19.0f, 13.0f };

        for (int i = 0; i < 5; ++i)
            addBar (3.2f + (float) i * 3.8f, 20.0f, 2.4f, heights[i]);
    }
    else if (typeId == "waveform")
    {
        strokePolyline ({ { 2.8f, 12.4f }, { 6.2f, 6.8f }, { 9.0f, 16.6f }, { 12.2f, 6.4f },
                          { 15.4f, 16.4f }, { 18.4f, 7.6f }, { 21.2f, 12.4f } }, 2.2f);
    }
    else if (typeId == "radial_spectrum")
    {
        juce::Path ring;
        ring.addEllipse (X (9.4f), Y (9.4f), S (5.2f), S (5.2f));
        appendStrokedLine (path, ring, 1.8f, scale);

        const float outerRadii[] = { 7.4f, 9.4f, 6.8f, 9.8f, 8.0f, 9.0f, 6.6f, 9.6f };

        for (int i = 0; i < 8; ++i)
        {
            const float angle = twoPi * (float) i / 8.0f - halfPi;
            juce::Path tick;
            tick.startNewSubPath (X (12.0f + std::cos (angle) * 5.2f), Y (12.0f + std::sin (angle) * 5.2f));
            tick.lineTo (X (12.0f + std::cos (angle) * outerRadii[i]), Y (12.0f + std::sin (angle) * outerRadii[i]));
            appendStrokedLine (path, tick, 2.0f, scale);
        }
    }
    else if (typeId == "particles")
    {
        const float dots[][3] = { { 5.2f, 7.0f, 1.7f }, { 11.0f, 5.2f, 1.1f }, { 17.6f, 7.6f, 1.9f },
                                  { 8.0f, 12.4f, 1.2f }, { 14.4f, 12.8f, 1.6f }, { 19.2f, 14.8f, 1.1f },
                                  { 5.6f, 17.8f, 1.4f }, { 11.4f, 18.8f, 1.0f }, { 16.4f, 19.2f, 1.3f } };

        for (const auto& dot : dots)
            addDot (dot[0], dot[1], dot[2]);
    }
    else if (typeId == "spectrum_curve")
    {
        juce::Path curve;
        curve.startNewSubPath (X (3.0f), Y (18.0f));
        curve.cubicTo (X (7.2f), Y (18.0f), X (7.4f), Y (5.6f), X (12.0f), Y (5.6f));
        curve.cubicTo (X (16.6f), Y (5.6f), X (16.8f), Y (18.0f), X (21.0f), Y (18.0f));
        appendStrokedLine (path, curve, 2.4f, scale);
    }
    else if (typeId == "fireworks")
    {
        addDot (12.0f, 12.2f, 1.6f);

        for (int i = 0; i < 8; ++i)
        {
            const float angle = twoPi * (float) i / 8.0f + 0.35f;
            const float inner = 2.6f;
            const float outer = 7.2f + (i % 2 == 0 ? 1.4f : 0.0f);
            juce::Path ray;
            ray.startNewSubPath (X (12.0f + std::cos (angle) * inner), Y (12.2f + std::sin (angle) * inner));
            ray.lineTo (X (12.0f + std::cos (angle) * outer), Y (12.2f + std::sin (angle) * outer));
            appendStrokedLine (path, ray, 1.8f, scale);
            addDot (12.0f + std::cos (angle) * (outer + 1.5f), 12.2f + std::sin (angle) * (outer + 1.5f), 0.95f);
        }
    }
    else if (typeId == "mirror_spectrum")
    {
        const float heights[] = { 4.6f, 8.2f, 13.4f, 13.4f, 8.2f, 4.6f };

        for (int i = 0; i < 6; ++i)
            addBar (2.2f + (float) i * 3.5f, 20.0f, 2.1f, heights[i]);
    }
    else if (typeId == "spectrogram_waterfall")
    {
        const auto segment = [&] (float x, float y, float width)
        {
            path.addRoundedRectangle (X (x), Y (y), S (width), S (2.3f), S (1.15f));
        };

        segment (3.0f, 6.0f, 7.0f);   segment (11.5f, 6.0f, 4.2f);   segment (17.0f, 6.0f, 4.0f);
        segment (5.4f, 11.2f, 8.2f);  segment (15.0f, 11.2f, 5.4f);
        segment (3.0f, 16.4f, 4.4f);  segment (8.8f, 16.4f, 7.6f);   segment (17.8f, 16.4f, 3.2f);
    }
    else if (typeId == "spectrum_wall_3d")
    {
        strokePolyline ({ { 4.0f, 19.6f }, { 7.4f, 5.6f }, { 16.6f, 5.6f }, { 20.0f, 19.6f } }, 2.0f, true);
        addBar (7.3f, 19.0f, 2.1f, 6.6f);
        addBar (10.3f, 19.0f, 2.1f, 10.8f);
        addBar (13.3f, 19.0f, 2.1f, 8.4f);
        addBar (16.1f, 19.0f, 2.1f, 5.2f);
    }
    else if (typeId == "bass_pulse_ripple")
    {
        addDot (12.0f, 12.0f, 1.7f);

        for (const float radius : { 4.6f, 7.2f, 9.6f })
        {
            juce::Path ring;
            ring.addEllipse (X (12.0f - radius), Y (12.0f - radius), S (radius * 2.0f), S (radius * 2.0f));
            appendStrokedLine (path, ring, 1.9f, scale);
        }
    }
    else if (typeId == "mesh_grid")
    {
        strokePolyline ({ { 5.0f, 4.8f }, { 5.0f, 19.2f } }, 1.7f);
        strokePolyline ({ { 19.0f, 4.8f }, { 19.0f, 19.2f } }, 1.7f);
        strokePolyline ({ { 4.8f, 5.0f }, { 19.2f, 5.0f } }, 1.7f);
        strokePolyline ({ { 4.8f, 19.0f }, { 19.2f, 19.0f } }, 1.7f);
        strokePolyline ({ { 4.8f, 12.0f }, { 19.2f, 12.0f } }, 1.7f);
        strokePolyline ({ { 12.0f, 4.8f }, { 12.0f, 19.2f } }, 1.7f);
        addDot (12.0f, 12.0f, 2.0f);
    }
    else if (typeId == "particle_cloud_spectrum")
    {
        const float dots[][3] = { { 4.2f, 18.4f, 1.2f }, { 6.0f, 15.4f, 1.5f }, { 8.4f, 12.6f, 1.1f },
                                  { 10.4f, 10.0f, 1.7f }, { 12.4f, 8.2f, 1.2f }, { 14.6f, 10.4f, 1.5f },
                                  { 16.6f, 13.0f, 1.1f }, { 18.6f, 15.8f, 1.6f }, { 20.4f, 18.4f, 1.2f },
                                  { 12.0f, 15.6f, 1.4f }, { 8.8f, 18.8f, 1.0f }, { 15.8f, 18.8f, 1.0f } };

        for (const auto& dot : dots)
            addDot (dot[0], dot[1], dot[2]);
    }
    else if (typeId == "lissajous_scope")
    {
        juce::Path loop;
        constexpr int steps = 40;

        for (int i = 0; i <= steps; ++i)
        {
            const float t = twoPi * (float) i / (float) steps;
            const float px = 12.0f + 8.2f * std::cos (t);
            const float py = 12.0f + 6.4f * std::sin (t) * std::cos (t);

            if (i == 0)
                loop.startNewSubPath (X (px), Y (py));
            else
                loop.lineTo (X (px), Y (py));
        }

        appendStrokedLine (path, loop, 2.2f, scale);
    }
    else if (typeId == "spectrum_mountains")
    {
        strokePolyline ({ { 3.0f, 19.4f }, { 8.8f, 7.8f }, { 14.2f, 19.4f } }, 2.1f);
        strokePolyline ({ { 12.6f, 19.4f }, { 17.2f, 11.4f }, { 21.6f, 19.4f } }, 2.1f);
        strokePolyline ({ { 3.0f, 19.4f }, { 21.6f, 19.4f } }, 1.8f);
    }
    else if (typeId == "kaleidoscope")
    {
        // 六瓣花：菱形花瓣绕中心旋转
        for (int i = 0; i < 6; ++i)
        {
            juce::Path petal;
            petal.startNewSubPath (X (12.0f), Y (2.0f));
            petal.lineTo (X (14.0f), Y (6.4f));
            petal.lineTo (X (12.0f), Y (10.8f));
            petal.lineTo (X (10.0f), Y (6.4f));
            petal.closeSubPath();

            const auto transform = juce::AffineTransform::rotation (twoPi * (float) i / 6.0f, X (12.0f), Y (12.0f));
            path.addPath (petal, transform);
        }

        addDot (12.0f, 12.0f, 1.6f);
    }
    else if (typeId == "audio_ribbon")
    {
        juce::Path upper;
        upper.startNewSubPath (X (3.0f), Y (8.4f));
        upper.cubicTo (X (8.0f), Y (3.6f), X (15.0f), Y (4.6f), X (21.0f), Y (9.4f));
        appendStrokedLine (path, upper, 2.1f, scale);

        juce::Path lower;
        lower.startNewSubPath (X (3.0f), Y (14.6f));
        lower.cubicTo (X (8.0f), Y (19.4f), X (15.0f), Y (18.4f), X (21.0f), Y (13.6f));
        appendStrokedLine (path, lower, 2.1f, scale);
    }
    else if (typeId == "sound_sphere")
    {
        juce::Path planet;
        planet.addEllipse (X (4.8f), Y (4.8f), S (14.4f), S (14.4f));
        appendStrokedLine (path, planet, 2.0f, scale);

        juce::Path orbit;
        orbit.addEllipse (X (1.6f), Y (9.0f), S (20.8f), S (6.0f));
        orbit.applyTransform (juce::AffineTransform::rotation (-0.42f, X (12.0f), Y (12.0f)));
        appendStrokedLine (path, orbit, 1.9f, scale);

        addDot (12.0f, 12.0f, 1.7f);
    }
    else
    {
        return createIconPath (IconGlyph::sparkle, area);
    }

    return path;
}

//==============================================================================
// 效果卡片按钮（图标磁贴 + 名称 + 说明 + 添加 / 已添加状态）
//==============================================================================
class EffectCard final : public juce::Button
{
public:
    EffectCard (juce::String typeIdIn, const juce::String& displayName,
                juce::String descriptionIn, juce::Colour accentColour, bool danmakuStyle)
        : juce::Button (displayName),
          typeId (std::move (typeIdIn)),
          baseTitle (displayName),
          description (std::move (descriptionIn)),
          accent (accentColour),
          danmaku (danmakuStyle)
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setClickingTogglesState (false);
    }

    void setInstalled (bool shouldBeInstalled)
    {
        if (installed == shouldBeInstalled)
            return;

        installed = shouldBeInstalled;
        setButtonText (installed ? ("已添加 · " + baseTitle) : baseTitle);
        repaint();
    }

    bool isInstalled() const noexcept { return installed; }
    const juce::String& getTypeIdRef() const noexcept { return typeId; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        if (bounds.isEmpty())
            return;

        const float radius = danmaku ? 10.0f : 12.0f;

        // 底色：深蓝渐变，已添加时向强调色偏移
        auto top = juce::Colour (0xff131f35);
        auto bottom = juce::Colour (0xff0e1729);

        if (installed)
        {
            top = top.interpolatedWith (accent, 0.16f);
            bottom = bottom.interpolatedWith (accent, 0.10f);
        }

        if (down)
        {
            top = top.darker (0.12f);
            bottom = bottom.darker (0.12f);
        }
        else if (highlighted)
        {
            top = top.brighter (0.07f);
            bottom = bottom.brighter (0.05f);
        }

        g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                 bottom, bounds.getCentreX(), bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, radius);

        // 顶部柔和高光
        {
            const juce::Graphics::ScopedSaveState saveState (g);
            juce::Path clip;
            clip.addRoundedRectangle (bounds, radius);
            g.reduceClipRegion (clip);

            const auto highlightHeight = bounds.getHeight() * 0.55f;
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (installed ? 0.07f : 0.05f),
                                                     bounds.getCentreX(), bounds.getY(),
                                                     juce::Colours::white.withAlpha (0.0f),
                                                     bounds.getCentreX(), bounds.getY() + highlightHeight, false));
            g.fillRect (bounds.withHeight (highlightHeight));
        }

        // 描边
        const auto border = installed ? accent.withAlpha (0.68f)
                            : highlighted ? accent.withAlpha (0.48f)
                                          : juce::Colour (0xff233350);
        g.setColour (border);
        g.drawRoundedRectangle (bounds, radius, installed ? 1.4f : 1.0f);

        if (installed)
        {
            g.setColour (accent.withAlpha (0.10f));
            g.drawRoundedRectangle (bounds.reduced (2.5f), radius - 2.5f, 1.5f);
        }

        // 图标磁贴
        const float tileSize = danmaku ? 30.0f : 36.0f;
        const auto tile = juce::Rectangle<float> (tileSize, tileSize)
                              .withX (bounds.getX() + (danmaku ? 10.0f : 11.0f))
                              .withY (bounds.getCentreY() - tileSize * 0.5f);

        g.setColour (accent.withAlpha (installed ? 0.24f : 0.13f));
        g.fillRoundedRectangle (tile, tileSize * 0.30f);
        g.setColour (accent.withAlpha (installed ? 0.52f : 0.26f));
        g.drawRoundedRectangle (tile.reduced (0.5f), tileSize * 0.30f, 1.0f);

        g.setColour (installed ? accent.brighter (0.22f) : accent);
        g.fillPath (danmaku ? createIconPath (IconGlyph::danmaku, tile.reduced (7.0f))
                            : createEffectGlyphPath (typeId, tile.reduced (7.5f)));

        // 名称与说明
        const float textX = tile.getRight() + (danmaku ? 9.0f : 11.0f);
        const float stateSize = danmaku ? 16.0f : 18.0f;
        const float textRight = bounds.getRight() - 12.0f - stateSize - 6.0f;
        const float textWidth = juce::jmax (0.0f, textRight - textX);

        if (danmaku)
        {
            g.setColour (installed ? juce::Colours::white : ui::textPrimary());
            g.setFont (uiFont (13.0f, true));
            g.drawText (baseTitle, juce::Rectangle<float> (textX, bounds.getY() + 6.0f, textWidth, 18.0f),
                        juce::Justification::centredLeft, true);

            g.setColour (ui::textMuted());
            g.setFont (uiFont (10.0f));
            g.drawText (description, juce::Rectangle<float> (textX, bounds.getY() + 23.0f, textWidth, 14.0f),
                        juce::Justification::centredLeft, false);
        }
        else
        {
            g.setColour (installed ? juce::Colours::white : ui::textPrimary());
            g.setFont (uiFont (13.5f, true));
            g.drawText (baseTitle, juce::Rectangle<float> (textX, bounds.getY() + 12.0f, textWidth, 20.0f),
                        juce::Justification::centredLeft, true);

            g.setColour (installed ? ui::textSecondary() : ui::textMuted());
            g.setFont (uiFont (10.5f));
            g.drawText (description, juce::Rectangle<float> (textX, bounds.getY() + 34.0f, textWidth, 16.0f),
                        juce::Justification::centredLeft, true);
        }

        // 右侧状态：已添加 → 实心对勾圆标；未添加 → 加号圆环（悬停时点亮）
        const auto badge = juce::Rectangle<float> (stateSize, stateSize)
                               .withCentre ({ bounds.getRight() - 12.0f - stateSize * 0.5f, bounds.getCentreY() });

        if (installed)
        {
            g.setColour (accent);
            g.fillEllipse (badge);

            const auto c = badge.getCentre();
            const auto r = stateSize * 0.5f;
            juce::Path tick;
            tick.startNewSubPath (c.x - r * 0.42f, c.y + r * 0.02f);
            tick.lineTo (c.x - r * 0.10f, c.y + r * 0.34f);
            tick.lineTo (c.x + r * 0.44f, c.y - r * 0.30f);
            g.setColour (juce::Colour (0xff06202b));
            g.strokePath (tick, juce::PathStrokeType (juce::jmax (1.8f, stateSize * 0.13f),
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }
        else
        {
            const auto ringColour = highlighted ? accent : ui::textMuted();
            g.setColour (ringColour.withAlpha (highlighted ? 0.95f : 0.55f));
            g.drawEllipse (badge.reduced (0.8f), 1.2f);

            const auto c = badge.getCentre();
            const auto arm = stateSize * 0.26f;
            const auto thick = juce::jmax (1.8f, stateSize * 0.12f);
            juce::Path plus;
            plus.addRoundedRectangle (c.x - arm, c.y - thick * 0.5f, arm * 2.0f, thick, thick * 0.5f);
            plus.addRoundedRectangle (c.x - thick * 0.5f, c.y - arm, thick, arm * 2.0f, thick * 0.5f);
            g.fillPath (plus);
        }
    }

private:
    juce::String typeId;
    juce::String baseTitle;
    juce::String description;
    juce::Colour accent;
    bool danmaku = false;
    bool installed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectCard)
};

//==============================================================================
// 配置胶囊按钮：代替下拉框，所有已保存配置平铺直选
//==============================================================================
class ConfigChip final : public juce::Button
{
public:
    ConfigChip (const juce::String& label, juce::Colour accentColour)
        : juce::Button (label), accent (accentColour)
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    static int getPreferredWidth (const juce::String& label)
    {
        return juce::jmax (40, measureTextWidth (uiFont (11.0f, true), label) + 22);
    }

    void setActive (bool shouldBeActive)
    {
        if (active == shouldBeActive)
            return;

        active = shouldBeActive;
        repaint();
    }

    bool isActive() const noexcept { return active; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        if (bounds.isEmpty())
            return;

        const float radius = bounds.getHeight() * 0.5f;
        const auto hovered = highlighted && ! down;

        if (active)
        {
            auto top = accent.brighter (0.16f);
            auto bottom = accent.darker (0.10f);

            if (down)
            {
                top = top.darker (0.10f);
                bottom = bottom.darker (0.10f);
            }

            g.setGradientFill (juce::ColourGradient (top, bounds.getCentreX(), bounds.getY(),
                                                     bottom, bounds.getCentreX(), bounds.getBottom(), false));
            g.fillRoundedRectangle (bounds, radius);

            g.setColour (juce::Colours::white.withAlpha (0.32f));
            g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.03f : hovered ? 0.10f : 0.05f));
            g.fillRoundedRectangle (bounds, radius);

            g.setColour (hovered ? accent.withAlpha (0.58f) : juce::Colours::white.withAlpha (0.11f));
            g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
        }

        g.setColour (active ? juce::Colour (0xff071722)
                            : (hovered ? juce::Colours::white : ui::textSecondary()));
        g.setFont (uiFont (11.0f, active));
        g.drawText (getButtonText(), bounds, juce::Justification::centred, true);
    }

private:
    juce::Colour accent;
    bool active = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConfigChip)
};

//==============================================================================
// 页签胶囊（全部 / 内置效果 / 自定义弹幕），与弹幕工坊的分类页签同款风格
//==============================================================================
class GalleryTabPill final : public juce::Button
{
public:
    GalleryTabPill (const juce::String& text, int count)
        : juce::Button (text + " " + juce::String (count)), title (text), countText (juce::String (count))
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    int getPreferredWidth() const
    {
        const auto titleWidth = measureTextWidth (uiFont (12.5f, true), title);
        const auto countWidth = measureTextWidth (uiFont (11.0f, true), countText);
        return titleWidth + countWidth + 34;
    }

    void setActive (bool shouldBeActive)
    {
        if (active == shouldBeActive)
            return;

        active = shouldBeActive;
        repaint();
    }

    bool isActive() const noexcept { return active; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        if (bounds.isEmpty())
            return;

        const float radius = bounds.getHeight() * 0.5f;

        if (active)
        {
            juce::ColourGradient fill (juce::Colour (0xff1e5673), bounds.getX(), bounds.getY(),
                                       juce::Colour (0xff153a54), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill (fill);
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (ui::accent().withAlpha (0.85f));
            g.drawRoundedRectangle (bounds, radius, 1.2f);
        }
        else
        {
            g.setColour (down ? juce::Colour (0xff101c30)
                              : (highlighted ? juce::Colour (0xff142036) : juce::Colour (0xff0d1626)));
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (highlighted ? juce::Colour (0xff3d6d8f) : juce::Colour (0xff263550));
            g.drawRoundedRectangle (bounds, radius, 1.0f);
        }

        const auto titleFont = uiFont (12.5f, active);
        const auto countFont = uiFont (11.0f, active);
        const float titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title);
        const float countWidth = juce::GlyphArrangement::getStringWidth (countFont, countText);
        const float textX = bounds.getX() + 13.0f;

        g.setFont (titleFont);
        g.setColour (active ? juce::Colour (0xffeffdff) : (highlighted ? juce::Colours::white : ui::textSecondary()));
        g.drawText (title, juce::Rectangle<float> (textX, bounds.getY(), titleWidth + 4.0f, bounds.getHeight()),
                    juce::Justification::centredLeft, false);

        g.setFont (countFont);
        g.setColour (active ? juce::Colour (0xccbde9f2) : ui::textMuted());
        g.drawText (countText, juce::Rectangle<float> (textX + titleWidth + 5.0f, bounds.getY(),
                                                       countWidth + 4.0f, bounds.getHeight()),
                    juce::Justification::centredLeft, false);
    }

private:
    juce::String title;
    juce::String countText;
    bool active = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GalleryTabPill)
};

//==============================================================================
// 添加效果画廊
//==============================================================================
class EffectGalleryComponent final : public juce::Component
{
public:
    EffectGalleryComponent (VisualizerRenderer& rendererToUse, std::function<void (int)> onLayersChangedCallback)
        : renderer (rendererToUse), onLayersChanged (std::move (onLayersChangedCallback))
    {
        builtinCount = LayerRegistry::getInstance().getBuiltinTypeIds().size();
        customCount = (int) DanmakuStore::getInstance().getPatterns().size();

        buildTabs();
        buildItems();
        switchTab (0);
    }

    void paint (juce::Graphics& g) override
    {
        ui::drawPageBackground (g, (float) getWidth(), (float) getHeight());

        // —— 头部：图标胶囊 + 标题 + 副标题 + 已添加层数 ——
        const auto iconTile = juce::Rectangle<float> (36.0f, 36.0f).withPosition ((float) galleryPadX, (float) galleryPadTop);
        g.setColour (ui::accentViolet().withAlpha (0.16f));
        g.fillRoundedRectangle (iconTile, 10.0f);
        g.setColour (ui::accentViolet().withAlpha (0.55f));
        g.drawRoundedRectangle (iconTile.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (ui::accentViolet());
        g.fillPath (createIconPath (IconGlyph::sparkle, iconTile.reduced (9.0f)));

        g.setColour (ui::textPrimary());
        g.setFont (uiFont (17.0f, true));
        g.drawText ("添加效果", galleryPadX + 48, galleryPadTop - 3, 260, 24, juce::Justification::centredLeft, false);

        g.setColour (ui::textMuted());
        g.setFont (uiFont (11.5f));
        g.drawText ("为画面叠加可视化效果 · 点击卡片添加，再点一次移除", galleryPadX + 48, galleryPadTop + 21,
                    430, 16, juce::Justification::centredLeft, false);

        {
            const auto layerCount = (int) renderer.getLayers().size();
            const auto countLabel = "已添加 " + juce::String (layerCount) + " 层";
            const auto countFont = uiFont (11.5f, true);
            const auto textWidth = juce::GlyphArrangement::getStringWidth (countFont, countLabel);
            const auto pill = juce::Rectangle<float> (textWidth + 42.0f, 26.0f)
                                  .withRightX ((float) galleryWidth - galleryPadX)
                                  .withY ((float) galleryPadTop + 5.0f);

            ui::drawPill (g, pill, juce::Colours::white.withAlpha (0.05f),
                          layerCount > 0 ? ui::accent().withAlpha (0.45f) : juce::Colours::white.withAlpha (0.09f));

            g.setColour (layerCount > 0 ? ui::accent() : ui::textMuted());
            g.fillEllipse (pill.getX() + 12.0f, pill.getCentreY() - 2.5f, 5.0f, 5.0f);

            g.setColour (layerCount > 0 ? ui::textPrimary() : ui::textSecondary());
            g.setFont (countFont);
            g.drawText (countLabel, pill.withTrimmedLeft (22.0f).withTrimmedRight (6.0f),
                        juce::Justification::centred, false);
        }

        // —— 分区标题 ——
        const auto paintSection = [&] (juce::Rectangle<int> rect, const juce::String& title, int count,
                                       const juce::String& hint)
        {
            if (rect.isEmpty())
                return;

            const auto titleFont = uiFont (12.5f, true);
            const auto titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title);

            g.setColour (ui::textPrimary());
            g.setFont (titleFont);
            g.drawText (title, rect.withWidth ((int) titleWidth + 8), juce::Justification::centredLeft, false);

            const auto badgeText = juce::String (count) + " 个";
            const auto badgeFont = uiFont (10.5f);
            const auto badgeWidth = juce::GlyphArrangement::getStringWidth (badgeFont, badgeText) + 16.0f;
            const auto badge = juce::Rectangle<float> (badgeWidth, 18.0f)
                                   .withX ((float) rect.getX() + titleWidth + 9.0f)
                                   .withY ((float) rect.getCentreY() - 9.0f);

            ui::drawPill (g, badge, juce::Colours::white.withAlpha (0.06f), juce::Colours::white.withAlpha (0.09f));
            g.setColour (ui::textSecondary());
            g.setFont (badgeFont);
            g.drawText (badgeText, badge, juce::Justification::centred, false);

            if (hint.isNotEmpty())
            {
                g.setColour (ui::textMuted());
                g.setFont (uiFont (11.0f));
                g.drawText (hint, rect, juce::Justification::centredRight, false);
            }
        };

        paintSection (builtinHeaderRect, "内置效果", builtinCount, "点击卡片添加 / 移除");
        paintSection (customHeaderRect, "自定义弹幕", customCount, "由「新建弹幕」创建 · 可预先设定水平 / 垂直位置");

        if (! emptyStateRect.isEmpty())
        {
            ui::drawInset (g, emptyStateRect.toFloat(), 10.0f);
            g.setColour (ui::textMuted());
            g.setFont (uiFont (12.0f));
            g.drawFittedText ("还没有自定义弹幕：点击效果层下方的「新建弹幕」设计并保存，保存后会出现在这里",
                              emptyStateRect, juce::Justification::centred, 2);
        }

        // —— 卡片下方的配置胶囊托盘 / 弹幕位置托盘 ——
        for (const auto& item : items)
        {
            if (! item.visible)
                continue;

            if (! item.sliderTray.isEmpty())
            {
                ui::drawInset (g, item.sliderTray.toFloat(), 10.0f);

                g.setColour (ui::textMuted());
                g.setFont (uiFont (10.5f));
                g.drawText ("水平", item.posXLabel, juce::Justification::centredLeft, false);
                g.drawText ("垂直", item.posYLabel, juce::Justification::centredLeft, false);
            }

            if (! item.chipTray.isEmpty())
                ui::drawInset (g, item.chipTray.toFloat(), 10.0f);
        }
    }

private:
    struct ChipEntry
    {
        std::unique_ptr<ConfigChip> chip;
        juce::String configName;   // 空 = 「默认」胶囊：恢复默认参数
    };

    struct Item
    {
        bool danmaku = false;
        bool visible = true;
        juce::String typeId;
        juce::String name;
        std::unique_ptr<EffectCard> card;
        std::vector<ChipEntry> chips;
        std::unique_ptr<juce::Slider> posX;
        std::unique_ptr<juce::Slider> posY;
        int activeChip = 0;

        // 布局缓存（paint 与命中 / 测试共用）
        juce::Rectangle<int> cell;
        juce::Rectangle<int> cardBounds;
        juce::Rectangle<int> sliderTray;
        juce::Rectangle<int> chipTray;
        juce::Rectangle<int> posXLabel;
        juce::Rectangle<int> posYLabel;
    };

    //==========================================================================
    void buildTabs()
    {
        tabPills.push_back (std::make_unique<GalleryTabPill> ("全部", builtinCount + customCount));
        tabPills.push_back (std::make_unique<GalleryTabPill> ("内置效果", builtinCount));
        tabPills.push_back (std::make_unique<GalleryTabPill> ("自定义弹幕", customCount));

        const auto safeThis = juce::Component::SafePointer<EffectGalleryComponent> (this);

        for (int i = 0; i < (int) tabPills.size(); ++i)
        {
            auto* pill = tabPills[(size_t) i].get();
            addAndMakeVisible (*pill);
            pill->onClick = [safeThis, i]
            {
                if (safeThis != nullptr)
                    safeThis->switchTab (i);
            };
        }
    }

    void buildItems()
    {
        auto& registry = LayerRegistry::getInstance();
        const auto builtinIds = registry.getBuiltinTypeIds();

        for (int i = 0; i < builtinIds.size(); ++i)
            addItem (builtinIds[i], registry.getDisplayName (builtinIds[i]), false, juce::Colour(), 0.5f, 0.5f);

        for (const auto& pattern : DanmakuStore::getInstance().getPatterns())
            addItem (danmakuTypeIdFor (pattern.id), pattern.name, true,
                     makeReadableAccent (pattern.colour),
                     juce::jlimit (0.0f, 1.0f, pattern.get ("posX")),
                     juce::jlimit (0.0f, 1.0f, pattern.get ("posY")));
    }

    void addItem (const juce::String& typeId, const juce::String& name, bool isDanmaku,
                  juce::Colour danmakuAccent, float defaultPosX, float defaultPosY)
    {
        const auto safeThis = juce::Component::SafePointer<EffectGalleryComponent> (this);
        const auto meta = isDanmaku ? EffectMeta { "自定义弹幕", danmakuAccent } : getBuiltinMeta (typeId);

        Item item;
        item.danmaku = isDanmaku;
        item.typeId = typeId;
        item.name = name;

        item.card = std::make_unique<EffectCard> (typeId, name, meta.description, meta.accent, isDanmaku);
        item.card->setTooltip ("点击添加「" + name + "」；再次点击移除");
        addAndMakeVisible (*item.card);

        // 已存在的同类图层：卡片直接进入「已添加」状态，弹幕滑块以已有图层的位置为准
        const auto existingIndex = findLayerIndexFor (typeId);
        const bool installed = existingIndex >= 0;

        if (isDanmaku)
        {
            float posXValue = defaultPosX;
            float posYValue = defaultPosY;

            if (installed)
            {
                const auto& existing = *renderer.getLayers()[(size_t) existingIndex];
                posXValue = existing.getParam ("posX");
                posYValue = existing.getParam ("posY");
            }

            const auto makeSlider = [this] (float value, const juce::String& tooltip)
            {
                auto slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
                slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 18);
                slider->setRange (0.0, 1.0, 0.01);
                slider->setValue ((double) value, juce::dontSendNotification);
                slider->setTooltip (tooltip);
                slider->setWantsKeyboardFocus (false);
                addAndMakeVisible (*slider);
                return slider;
            };

            item.posX = makeSlider (posXValue, "弹幕水平位置（0 = 最左，1 = 最右）；添加后也可在层设置中调整");
            item.posY = makeSlider (posYValue, "弹幕垂直位置（0 = 顶部，1 = 底部）；添加后也可在层设置中调整");

            // 位置滑块：图层已添加时实时更新该层的水平 / 垂直位置（拖动结束时通知一次重绘）
            auto* sliderX = item.posX.get();
            auto* sliderY = item.posY.get();

            const auto updatePosition = [safeThis, typeId, sliderX, sliderY] (bool notify)
            {
                if (safeThis == nullptr)
                    return;

                const auto layerIndex = safeThis->findLayerIndexFor (typeId);

                if (layerIndex < 0)
                    return;

                auto& layer = *safeThis->renderer.getLayers()[(size_t) layerIndex];
                layer.setParam ("posX", (float) sliderX->getValue());
                layer.setParam ("posY", (float) sliderY->getValue());

                if (notify && safeThis->onLayersChanged != nullptr)
                    safeThis->onLayersChanged (layerIndex);
            };

            for (auto* slider : { sliderX, sliderY })
            {
                slider->onValueChange = [slider, updatePosition] { updatePosition (! slider->isMouseButtonDown()); };
                slider->onDragEnd = [updatePosition] { updatePosition (true); };
            }
        }

        // 已保存的配置 → 直接平铺的胶囊按钮（「默认」+ 各配置名），无需展开下拉框
        const auto savedConfigs = EffectPresetStore::listConfigs (typeId);

        if (! savedConfigs.isEmpty())
        {
            const auto addChip = [&] (const juce::String& label, const juce::String& configName)
            {
                auto chip = std::make_unique<ConfigChip> (label, meta.accent);
                chip->setTooltip (configName.isEmpty()
                                      ? "恢复该效果的默认参数"
                                      : ("套用已保存的配置「" + configName + "」"));
                addAndMakeVisible (*chip);
                item.chips.push_back ({ std::move (chip), configName });
            };

            addChip ("默认", {});

            for (const auto& configName : savedConfigs)
                addChip (configName, configName);
        }

        item.card->setInstalled (installed);

        items.push_back (std::move (item));
        const auto itemIndex = (int) items.size() - 1;

        items[(size_t) itemIndex].card->onClick = [safeThis, itemIndex]
        {
            if (safeThis != nullptr)
                safeThis->onCardClicked ((size_t) itemIndex);
        };

        for (int c = 0; c < (int) items[(size_t) itemIndex].chips.size(); ++c)
        {
            items[(size_t) itemIndex].chips[(size_t) c].chip->onClick = [safeThis, itemIndex, c]
            {
                if (safeThis != nullptr)
                    safeThis->onChipClicked ((size_t) itemIndex, c);
            };
        }
    }

    //==========================================================================
    int findLayerIndexFor (const juce::String& typeId) const
    {
        const auto& layers = renderer.getLayers();

        for (int idx = 0; idx < (int) layers.size(); ++idx)
            if (layers[(size_t) idx] != nullptr && layers[(size_t) idx]->getTypeId() == typeId)
                return idx;

        return -1;
    }

    static int chipWidth (const juce::String& label, int maxWidth)
    {
        return juce::jmin (ConfigChip::getPreferredWidth (label), maxWidth);
    }

    int countChipRows (const Item& item) const
    {
        if (item.chips.empty())
            return 0;

        const int maxWidth = gridCardWidth - trayPaddingX * 2;
        int rows = 1;
        int x = 0;

        for (const auto& entry : item.chips)
        {
            const int width = chipWidth (entry.chip->getButtonText(), maxWidth);

            if (x > 0 && x + width > maxWidth)
            {
                ++rows;
                x = 0;
            }

            x += width + chipGap;
        }

        return rows;
    }

    int chipsTrayHeight (const Item& item) const
    {
        const int rows = countChipRows (item);

        return rows <= 0 ? 0 : trayPaddingY * 2 + rows * chipHeight + (rows - 1) * chipGap;
    }

    int itemHeight (const Item& item) const
    {
        int height = item.danmaku ? danmakuCardHeight : builtinCardHeight;

        if (item.posX != nullptr)
            height += sliderTrayGap + sliderTrayHeight;

        if (! item.chips.empty())
            height += (item.posX != nullptr ? 6 : 8) + chipsTrayHeight (item);

        return height;
    }

    void placeItem (Item& item, int cardX, int cardY)
    {
        const int cardHeight = item.danmaku ? danmakuCardHeight : builtinCardHeight;
        item.cardBounds = { cardX, cardY, gridCardWidth, cardHeight };
        item.card->setBounds (item.cardBounds);

        item.sliderTray = {};
        item.chipTray = {};
        item.posXLabel = {};
        item.posYLabel = {};

        int cursorY = cardY + cardHeight;

        if (item.posX != nullptr && item.posY != nullptr)
        {
            cursorY += sliderTrayGap;
            item.sliderTray = { cardX, cursorY, gridCardWidth, sliderTrayHeight };

            const int row1Y = cursorY + trayPaddingY;
            const int row2Y = row1Y + 24;
            const int labelX = cardX + 13;
            const int sliderX = cardX + 46;
            const int sliderWidth = gridCardWidth - (sliderX - cardX) - 12;

            item.posXLabel = { labelX, row1Y, 30, 22 };
            item.posYLabel = { labelX, row2Y, 30, 22 };
            item.posX->setBounds (sliderX, row1Y, sliderWidth, 22);
            item.posY->setBounds (sliderX, row2Y, sliderWidth, 22);

            cursorY += sliderTrayHeight;
        }

        if (! item.chips.empty())
        {
            cursorY += item.posX != nullptr ? 6 : 8;

            const int trayHeight = chipsTrayHeight (item);
            item.chipTray = { cardX, cursorY, gridCardWidth, trayHeight };

            const int startX = cardX + trayPaddingX;
            const int maxWidth = gridCardWidth - trayPaddingX * 2;
            int x = 0;
            int rowY = cursorY + trayPaddingY;

            for (auto& entry : item.chips)
            {
                const int width = chipWidth (entry.chip->getButtonText(), maxWidth);

                if (x > 0 && x + width > maxWidth)
                {
                    x = 0;
                    rowY += chipHeight + chipGap;
                }

                entry.chip->setBounds (startX + x, rowY, width, chipHeight);
                x += width + chipGap;
            }

            cursorY += trayHeight;
        }

        item.cell = { cardX, cardY, gridCardWidth, cursorY - cardY };
    }

    void layoutItems()
    {
        const bool showBuiltin = activeTab == 0 || activeTab == 1;
        const bool showCustom = activeTab == 0 || activeTab == 2;

        // 页签排布
        int tabX = galleryPadX;

        for (auto& pill : tabPills)
        {
            const int pillWidth = pill->getPreferredWidth();
            pill->setBounds (tabX, galleryTabTop, pillWidth, galleryTabHeight);
            tabX += pillWidth + 8;
        }

        // 可见性与条目分组
        std::vector<size_t> builtinIndices;
        std::vector<size_t> customIndices;
        builtinHeaderRect = {};
        customHeaderRect = {};
        emptyStateRect = {};

        for (size_t i = 0; i < items.size(); ++i)
        {
            auto& item = items[i];
            const bool visible = item.danmaku ? showCustom : showBuiltin;
            item.visible = visible;

            item.card->setVisible (visible);

            for (auto& entry : item.chips)
                entry.chip->setVisible (visible);

            if (item.posX != nullptr)
                item.posX->setVisible (visible);

            if (item.posY != nullptr)
                item.posY->setVisible (visible);

            if (visible)
                (item.danmaku ? customIndices : builtinIndices).push_back (i);
        }

        int y = galleryContentTop;
        bool hasSectionBefore = false;

        const auto layoutGrid = [&] (const std::vector<size_t>& indices)
        {
            for (size_t rowStart = 0; rowStart < indices.size(); rowStart += (size_t) gridColumns)
            {
                const auto rowEnd = juce::jmin (indices.size(), rowStart + (size_t) gridColumns);
                int rowHeight = 0;

                for (size_t k = rowStart; k < rowEnd; ++k)
                    rowHeight = juce::jmax (rowHeight, itemHeight (items[indices[k]]));

                for (size_t k = rowStart; k < rowEnd; ++k)
                {
                    const int col = (int) (k - rowStart);
                    placeItem (items[indices[k]], galleryPadX + col * (gridCardWidth + gridGap), y);
                }

                y += rowHeight + gridGap;
            }
        };

        if (showBuiltin && ! builtinIndices.empty())
        {
            builtinHeaderRect = { galleryPadX, y, galleryWidth - galleryPadX * 2, sectionHeaderHeight };
            y += sectionHeaderHeight + sectionHeaderGap;
            layoutGrid (builtinIndices);
            hasSectionBefore = true;
        }

        if (showCustom)
        {
            if (hasSectionBefore)
                y += sectionGap - gridGap;

            customHeaderRect = { galleryPadX, y, galleryWidth - galleryPadX * 2, sectionHeaderHeight };
            y += sectionHeaderHeight + sectionHeaderGap;

            if (customIndices.empty())
            {
                emptyStateRect = { galleryPadX, y, galleryWidth - galleryPadX * 2, emptyStateHeight };
                y += emptyStateHeight + gridGap;
            }
            else
            {
                layoutGrid (customIndices);
            }
        }

        setSize (galleryWidth, juce::jmax (y - gridGap + galleryBottomPad, 200));
        repaint();
    }

    void switchTab (int tab)
    {
        activeTab = juce::jlimit (0, 2, tab);

        for (int i = 0; i < (int) tabPills.size(); ++i)
            tabPills[(size_t) i]->setActive (i == activeTab);

        layoutItems();
    }

    //==========================================================================
    void setActiveChip (Item& item, int activeIndex)
    {
        item.activeChip = activeIndex;

        for (int i = 0; i < (int) item.chips.size(); ++i)
            item.chips[(size_t) i].chip->setActive (i == activeIndex);
    }

    void syncSliders (Item& item, const VisualizerLayer& layer)
    {
        if (item.posX != nullptr)
            item.posX->setValue ((double) layer.getParam ("posX"), juce::dontSendNotification);

        if (item.posY != nullptr)
            item.posY->setValue ((double) layer.getParam ("posY"), juce::dontSendNotification);
    }

    void onCardClicked (size_t itemIndex)
    {
        if (itemIndex >= items.size())
            return;

        auto& item = items[itemIndex];
        const int existingIndex = findLayerIndexFor (item.typeId);
        bool installed = false;
        int newSelection = -1;

        if (existingIndex >= 0)
        {
            // 第二次点击同一效果：取消（移除该效果）
            renderer.removeLayer (existingIndex);
            newSelection = juce::jmin (existingIndex, (int) renderer.getLayers().size() - 1);
            installed = false;
            setActiveChip (item, 0);
        }
        else
        {
            // 第一次点击：添加效果（已选配置胶囊时先套用该配置，再应用弹幕滑块的预设位置）
            if (auto layer = LayerRegistry::getInstance().create (item.typeId))
            {
                if (item.activeChip > 0 && item.activeChip < (int) item.chips.size())
                    EffectPresetStore::applyConfig (item.typeId, item.chips[(size_t) item.activeChip].configName, *layer);

                if (item.posX != nullptr && item.posY != nullptr)
                {
                    layer->setParam ("posX", (float) item.posX->getValue());
                    layer->setParam ("posY", (float) item.posY->getValue());
                }

                renderer.addLayer (std::move (layer));
            }

            newSelection = (int) renderer.getLayers().size() - 1;
            installed = true;
        }

        item.card->setInstalled (installed);
        repaint();

        if (onLayersChanged != nullptr)
            onLayersChanged (newSelection);
    }

    void onChipClicked (size_t itemIndex, int chipIndex)
    {
        if (itemIndex >= items.size())
            return;

        auto& item = items[itemIndex];

        if (chipIndex < 0 || chipIndex >= (int) item.chips.size())
            return;

        const auto configName = item.chips[(size_t) chipIndex].configName;
        const bool useConfig = configName.isNotEmpty();
        setActiveChip (item, chipIndex);

        const int existingIndex = findLayerIndexFor (item.typeId);
        int newSelection = existingIndex;

        if (existingIndex >= 0)
        {
            // 效果已添加：直接把所选配置套用到该层（「默认」恢复默认参数与配色，保留名称与显隐）
            auto& existing = *renderer.getLayers()[(size_t) existingIndex];

            if (useConfig)
            {
                EffectPresetStore::applyConfig (item.typeId, configName, existing);
            }
            else if (auto defaults = LayerRegistry::getInstance().create (item.typeId))
            {
                const auto keepName = existing.getCustomName();
                const auto keepVisible = existing.isVisible();
                existing.copySettingsFrom (*defaults);
                existing.setCustomName (keepName);
                existing.setVisible (keepVisible);
            }

            syncSliders (item, existing);
            newSelection = existingIndex;
        }
        else
        {
            // 还没添加：点「默认」只更新胶囊选中态；点配置胶囊则按配置直接添加该效果
            if (! useConfig)
                return;

            if (auto layer = LayerRegistry::getInstance().create (item.typeId))
            {
                EffectPresetStore::applyConfig (item.typeId, configName, *layer);
                syncSliders (item, *layer);
                renderer.addLayer (std::move (layer));
            }

            newSelection = (int) renderer.getLayers().size() - 1;
            item.card->setInstalled (true);
            repaint();
        }

        if (onLayersChanged != nullptr)
            onLayersChanged (newSelection);
    }

    //==========================================================================
    VisualizerRenderer& renderer;
    std::function<void (int)> onLayersChanged;

    std::vector<std::unique_ptr<GalleryTabPill>> tabPills;
    std::vector<Item> items;

    int builtinCount = 0;
    int customCount = 0;
    int activeTab = 0;

    static constexpr int galleryTabTop = galleryPadTop + galleryHeaderHeight + galleryTabsGap;

    juce::Rectangle<int> builtinHeaderRect;
    juce::Rectangle<int> customHeaderRect;
    juce::Rectangle<int> emptyStateRect;

    juce::TooltipWindow tooltipWindow { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectGalleryComponent)
};

} // namespace

std::unique_ptr<juce::Component> createEffectGallery (VisualizerRenderer& renderer,
                                                      std::function<void (int selectedIndex)> onLayersChanged)
{
    return std::make_unique<EffectGalleryComponent> (renderer, std::move (onLayersChanged));
}

} // namespace ms
