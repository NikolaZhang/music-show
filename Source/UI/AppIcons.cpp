#include "AppIcons.h"
#include "AppLookAndFeel.h"

namespace ms
{

namespace
{

void strokeAsFilled (juce::Path& target, const juce::Path& line, float thicknessUnits, float scale)
{
    juce::PathStrokeType stroke (thicknessUnits * scale, juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded);
    // createStrokedPath 会清空目标路径，先描进临时路径再并入，避免擦掉已添加的图形
    juce::Path stroked;
    stroke.createStrokedPath (stroked, line);
    target.addPath (stroked);
}

} // namespace

juce::Path createIconPath (IconGlyph glyph, juce::Rectangle<float> area)
{
    const auto scale = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
    const auto originX = area.getCentreX() - 12.0f * scale;
    const auto originY = area.getCentreY() - 12.0f * scale;

    const auto X = [scale, originX] (float v) { return originX + v * scale; };
    const auto Y = [scale, originY] (float v) { return originY + v * scale; };
    const auto S = [scale] (float v) { return v * scale; };

    juce::Path path;
    path.setUsingNonZeroWinding (true);

    switch (glyph)
    {
        case IconGlyph::play:
            path.addTriangle (X (7.2f), Y (4.6f), X (7.2f), Y (19.4f), X (19.4f), Y (12.0f));
            break;

        case IconGlyph::pause:
            path.addRoundedRectangle (X (6.2f), Y (4.4f), S (4.0f), S (15.2f), S (1.6f));
            path.addRoundedRectangle (X (13.8f), Y (4.4f), S (4.0f), S (15.2f), S (1.6f));
            break;

        case IconGlyph::stop:
            path.addRoundedRectangle (X (5.8f), Y (5.8f), S (12.4f), S (12.4f), S (2.8f));
            break;

        case IconGlyph::plus:
            path.addRoundedRectangle (X (4.4f), Y (10.6f), S (15.2f), S (2.8f), S (1.4f));
            path.addRoundedRectangle (X (10.6f), Y (4.4f), S (2.8f), S (15.2f), S (1.4f));
            break;

        case IconGlyph::trash:
        {
            // 桶身描边 + 实心桶盖/提手
            juce::Path body;
            body.addRoundedRectangle (X (7.0f), Y (9.4f), S (10.0f), S (10.2f), S (1.8f));
            strokeAsFilled (path, body, 2.2f, scale);

            path.addRoundedRectangle (X (4.6f), Y (6.4f), S (14.8f), S (2.5f), S (1.2f));
            path.addRoundedRectangle (X (9.4f), Y (3.6f), S (5.2f), S (2.3f), S (1.1f));
            break;
        }

        case IconGlyph::chevronUp:
        case IconGlyph::chevronDown:
        {
            juce::Path line;
            const auto top = glyph == IconGlyph::chevronUp ? 14.8f : 9.2f;
            const auto bottom = glyph == IconGlyph::chevronUp ? 9.2f : 14.8f;
            line.startNewSubPath (X (6.4f), Y (top));
            line.lineTo (X (12.0f), Y (bottom));
            line.lineTo (X (17.6f), Y (top));
            strokeAsFilled (path, line, 2.7f, scale);
            break;
        }

        case IconGlyph::eye:
        case IconGlyph::eyeOff:
        {
            juce::Path almond;
            almond.startNewSubPath (X (2.8f), Y (12.0f));
            almond.cubicTo (X (7.0f), Y (6.6f), X (17.0f), Y (6.6f), X (21.2f), Y (12.0f));
            almond.cubicTo (X (17.0f), Y (17.4f), X (7.0f), Y (17.4f), X (2.8f), Y (12.0f));
            almond.closeSubPath();
            strokeAsFilled (path, almond, 2.1f, scale);

            path.addEllipse (X (9.6f), Y (9.6f), S (4.8f), S (4.8f));

            if (glyph == IconGlyph::eyeOff)
            {
                juce::Path slash;
                slash.startNewSubPath (X (4.6f), Y (4.6f));
                slash.lineTo (X (19.4f), Y (19.4f));
                strokeAsFilled (path, slash, 2.4f, scale);
            }
            break;
        }

        case IconGlyph::video:
        {
            juce::Path frame;
            frame.addRoundedRectangle (X (3.2f), Y (5.6f), S (17.6f), S (12.8f), S (2.6f));
            strokeAsFilled (path, frame, 2.2f, scale);
            path.addTriangle (X (10.2f), Y (9.2f), X (10.2f), Y (14.8f), X (15.4f), Y (12.0f));
            break;
        }

        case IconGlyph::palette:
        {
            juce::Path ring;
            ring.addEllipse (X (3.8f), Y (3.8f), S (16.4f), S (16.4f));
            strokeAsFilled (path, ring, 2.2f, scale);
            path.addEllipse (X (7.6f), Y (7.4f), S (3.0f), S (3.0f));
            path.addEllipse (X (13.4f), Y (8.2f), S (3.0f), S (3.0f));
            path.addEllipse (X (7.0f), Y (13.2f), S (3.0f), S (3.0f));
            break;
        }

        case IconGlyph::save:
        {
            juce::Path outline;
            outline.addRoundedRectangle (X (4.0f), Y (4.0f), S (16.0f), S (16.0f), S (2.2f));
            strokeAsFilled (path, outline, 2.1f, scale);

            path.addRoundedRectangle (X (8.6f), Y (4.4f), S (6.8f), S (5.6f), S (0.9f));

            juce::Path labelRect;
            labelRect.addRoundedRectangle (X (7.2f), Y (12.9f), S (9.6f), S (6.9f), S (1.1f));
            strokeAsFilled (path, labelRect, 1.9f, scale);
            break;
        }

        case IconGlyph::load:
        {
            juce::Path shaft;
            shaft.startNewSubPath (X (12.0f), Y (4.2f));
            shaft.lineTo (X (12.0f), Y (13.6f));
            strokeAsFilled (path, shaft, 2.4f, scale);

            path.addTriangle (X (7.8f), Y (10.4f), X (16.2f), Y (10.4f), X (12.0f), Y (15.4f));

            juce::Path tray;
            tray.startNewSubPath (X (4.6f), Y (15.6f));
            tray.lineTo (X (4.6f), Y (19.4f));
            tray.lineTo (X (19.4f), Y (19.4f));
            tray.lineTo (X (19.4f), Y (15.6f));
            strokeAsFilled (path, tray, 2.4f, scale);
            break;
        }

        case IconGlyph::expand:
        case IconGlyph::collapse:
        {
            const auto corner = [&] (float x1, float y1, float x2, float y2, float x3, float y3)
            {
                juce::Path line;
                line.startNewSubPath (X (x1), Y (y1));
                line.lineTo (X (x2), Y (y2));
                line.lineTo (X (x3), Y (y3));
                strokeAsFilled (path, line, 2.4f, scale);
            };

            if (glyph == IconGlyph::expand)
            {
                corner (4.4f, 9.4f, 4.4f, 4.4f, 9.4f, 4.4f);
                corner (14.6f, 4.4f, 19.6f, 4.4f, 19.6f, 9.4f);
                corner (19.6f, 14.6f, 19.6f, 19.6f, 14.6f, 19.6f);
                corner (9.4f, 19.6f, 4.4f, 19.6f, 4.4f, 14.6f);
            }
            else
            {
                corner (9.6f, 4.4f, 9.6f, 9.6f, 4.4f, 9.6f);
                corner (14.4f, 4.4f, 14.4f, 9.6f, 19.6f, 9.6f);
                corner (19.6f, 14.4f, 14.4f, 14.4f, 14.4f, 19.6f);
                corner (4.4f, 14.4f, 9.6f, 14.4f, 9.6f, 19.6f);
            }
            break;
        }

        case IconGlyph::bgNone:
        {
            // 棋盘格 + 边框，示意透明背景
            juce::Path frame;
            frame.addRoundedRectangle (X (3.4f), Y (3.4f), S (17.2f), S (17.2f), S (3.2f));
            strokeAsFilled (path, frame, 2.0f, scale);

            path.addRoundedRectangle (X (7.0f), Y (7.0f), S (4.4f), S (4.4f), S (0.9f));
            path.addRoundedRectangle (X (12.6f), Y (12.6f), S (4.4f), S (4.4f), S (0.9f));
            break;
        }

        case IconGlyph::bgColour:
        {
            // 水滴：填充的实心轮廓
            juce::Path drop;
            drop.startNewSubPath (X (12.0f), Y (3.4f));
            drop.cubicTo (X (12.0f), Y (3.4f), X (5.4f), Y (10.4f), X (5.4f), Y (14.6f));
            drop.cubicTo (X (5.4f), Y (18.4f), X (8.4f), Y (20.8f), X (12.0f), Y (20.8f));
            drop.cubicTo (X (15.6f), Y (20.8f), X (18.6f), Y (18.4f), X (18.6f), Y (14.6f));
            drop.cubicTo (X (18.6f), Y (10.4f), X (12.0f), Y (3.4f), X (12.0f), Y (3.4f));
            drop.closeSubPath();
            path.addPath (drop);
            break;
        }

        case IconGlyph::bgImage:
        {
            // 图片框 + 太阳 + 山丘
            juce::Path frame;
            frame.addRoundedRectangle (X (3.2f), Y (4.8f), S (17.6f), S (14.4f), S (2.8f));
            strokeAsFilled (path, frame, 2.0f, scale);

            path.addEllipse (X (14.4f), Y (7.8f), S (2.8f), S (2.8f));

            juce::Path hills;
            hills.startNewSubPath (X (6.2f), Y (16.4f));
            hills.lineTo (X (9.8f), Y (12.4f));
            hills.lineTo (X (12.4f), Y (14.9f));
            hills.lineTo (X (14.4f), Y (13.1f));
            hills.lineTo (X (17.4f), Y (16.4f));
            strokeAsFilled (path, hills, 2.0f, scale);
            break;
        }

        case IconGlyph::bgVideo:
        {
            // 显示器 + 播放三角 + 底座，示意“视频背景”
            juce::Path screen;
            screen.addRoundedRectangle (X (3.0f), Y (4.4f), S (18.0f), S (12.6f), S (2.6f));
            strokeAsFilled (path, screen, 2.0f, scale);

            path.addTriangle (X (10.3f), Y (8.0f), X (10.3f), Y (13.6f), X (15.2f), Y (10.8f));

            juce::Path stand;
            stand.startNewSubPath (X (12.0f), Y (17.2f));
            stand.lineTo (X (12.0f), Y (19.8f));
            stand.startNewSubPath (X (8.4f), Y (20.0f));
            stand.lineTo (X (15.6f), Y (20.0f));
            strokeAsFilled (path, stand, 2.0f, scale);
            break;
        }

        case IconGlyph::musicNote:
        {
            juce::Path stem;
            stem.startNewSubPath (X (13.7f), Y (4.8f));
            stem.lineTo (X (13.7f), Y (16.2f));
            strokeAsFilled (path, stem, 2.2f, scale);

            juce::Path flag;
            flag.startNewSubPath (X (13.7f), Y (4.4f));
            flag.cubicTo (X (17.2f), Y (4.0f), X (19.3f), Y (5.8f), X (19.3f), Y (8.9f));
            flag.lineTo (X (13.7f), Y (7.1f));
            flag.closeSubPath();
            path.addPath (flag);

            path.addEllipse (X (8.6f), Y (13.6f), S (5.8f), S (5.8f));
            break;
        }

        case IconGlyph::sparkle:
        {
            const auto star = [&] (float cx, float cy, float radius)
            {
                juce::Path diamond;
                diamond.startNewSubPath (X (cx), Y (cy - radius));
                diamond.lineTo (X (cx + radius), Y (cy));
                diamond.lineTo (X (cx), Y (cy + radius));
                diamond.lineTo (X (cx - radius), Y (cy));
                diamond.closeSubPath();
                path.addPath (diamond);
            };

            star (14.8f, 9.0f, 4.8f);
            star (7.6f, 5.8f, 2.5f);
            star (17.4f, 17.0f, 2.7f);
            break;
        }

        case IconGlyph::speaker:
        {
            juce::Path body;
            body.startNewSubPath (X (3.6f), Y (9.3f));
            body.lineTo (X (7.2f), Y (9.3f));
            body.lineTo (X (11.2f), Y (5.6f));
            body.lineTo (X (11.2f), Y (18.4f));
            body.lineTo (X (7.2f), Y (14.7f));
            body.lineTo (X (3.6f), Y (14.7f));
            body.closeSubPath();
            path.addPath (body);

            for (const auto radius : { 3.6f, 6.6f })
            {
                // JUCE 弧角从 12 点方向顺时针测量，取 right:+/-0.85 弧度使声波朝右
                juce::Path wave;
                wave.addCentredArc (X (12.4f), Y (12.0f), S (radius), S (radius), 0.0f,
                                    juce::MathConstants<float>::halfPi - 0.85f,
                                    juce::MathConstants<float>::halfPi + 0.85f, true);
                strokeAsFilled (path, wave, 2.0f, scale);
            }
            break;
        }

        case IconGlyph::danmaku:
        {
            // 中心光核 + 环绕弹幕点，象征弹幕爆发
            path.addEllipse (X (12.0f) - S (2.8f), Y (12.0f) - S (2.8f), S (5.6f), S (5.6f));

            for (int i = 0; i < 8; ++i)
            {
                const float angle = juce::MathConstants<float>::twoPi * (float) i / 8.0f
                                      - juce::MathConstants<float>::halfPi;
                const float orbit = 7.9f;
                const float dotRadius = (i % 2 == 0) ? 1.75f : 1.25f;
                const float cx = 12.0f + std::cos (angle) * orbit;
                const float cy = 12.0f + std::sin (angle) * orbit;
                path.addEllipse (X (cx - dotRadius), Y (cy - dotRadius), S (dotRadius * 2.0f), S (dotRadius * 2.0f));
            }
            break;
        }

        case IconGlyph::restart:
        {
            // 环形箭头：顺时针开口圆弧 + 箭头
            const float circleRadius = 7.0f;
            juce::Path arc;

            for (int i = 0; i <= 40; ++i)
            {
                const float t = (float) i / 40.0f;
                const float angle = juce::MathConstants<float>::pi * (0.18f + (1.85f - 0.18f) * t);
                const float px = 12.0f + circleRadius * std::sin (angle);
                const float py = 12.0f - circleRadius * std::cos (angle);

                if (i == 0)
                    arc.startNewSubPath (X (px), Y (py));
                else
                    arc.lineTo (X (px), Y (py));
            }

            strokeAsFilled (path, arc, 2.4f, scale);

            const float endAngle = juce::MathConstants<float>::pi * 1.85f;
            const float px = 12.0f + circleRadius * std::sin (endAngle);
            const float py = 12.0f - circleRadius * std::cos (endAngle);
            const float tx = std::cos (endAngle);
            const float ty = std::sin (endAngle);
            const float nx = -ty;
            const float ny = tx;

            path.addTriangle (X (px - tx * 1.3f + nx * 2.5f), Y (py - ty * 1.3f + ny * 2.5f),
                              X (px - tx * 1.3f - nx * 2.5f), Y (py - ty * 1.3f - ny * 2.5f),
                              X (px + tx * 2.9f), Y (py + ty * 2.9f));
            break;
        }

        case IconGlyph::folder:
        {
            // 实心文件夹：左上标签 + 圆角主体
            juce::Path folder;
            folder.startNewSubPath (X (3.2f), Y (7.2f));
            folder.lineTo (X (3.2f), Y (5.8f));
            folder.cubicTo (X (3.2f), Y (4.9f), X (3.9f), Y (4.2f), X (4.8f), Y (4.2f));
            folder.lineTo (X (8.8f), Y (4.2f));
            folder.lineTo (X (10.6f), Y (6.2f));
            folder.lineTo (X (19.2f), Y (6.2f));
            folder.cubicTo (X (20.1f), Y (6.2f), X (20.8f), Y (6.9f), X (20.8f), Y (7.8f));
            folder.lineTo (X (20.8f), Y (18.2f));
            folder.cubicTo (X (20.8f), Y (19.1f), X (20.1f), Y (19.8f), X (19.2f), Y (19.8f));
            folder.lineTo (X (4.8f), Y (19.8f));
            folder.cubicTo (X (3.9f), Y (19.8f), X (3.2f), Y (19.1f), X (3.2f), Y (18.2f));
            folder.closeSubPath();
            path.addPath (folder);
            break;
        }

        case IconGlyph::repeat:
        case IconGlyph::repeatOne:
        {
            // 上环：左侧竖线向上，圆角转入顶部横线，右端箭头指向右
            juce::Path upper;
            upper.startNewSubPath (X (4.8f), Y (14.6f));
            upper.lineTo (X (4.8f), Y (10.6f));
            upper.cubicTo (X (4.8f), Y (9.0f), X (6.0f), Y (7.8f), X (7.6f), Y (7.8f));
            upper.lineTo (X (15.8f), Y (7.8f));
            strokeAsFilled (path, upper, 2.2f, scale);
            path.addTriangle (X (19.6f), Y (7.8f), X (15.8f), Y (5.2f), X (15.8f), Y (10.4f));

            // 下环：右侧竖线向下，圆角转入底部横线，左端箭头指向左
            juce::Path lower;
            lower.startNewSubPath (X (19.2f), Y (9.4f));
            lower.lineTo (X (19.2f), Y (13.4f));
            lower.cubicTo (X (19.2f), Y (15.0f), X (18.0f), Y (16.2f), X (16.4f), Y (16.2f));
            lower.lineTo (X (8.2f), Y (16.2f));
            strokeAsFilled (path, lower, 2.2f, scale);
            path.addTriangle (X (4.4f), Y (16.2f), X (8.2f), Y (13.6f), X (8.2f), Y (18.8f));

            if (glyph == IconGlyph::repeatOne)
            {
                // 环中央的数字 "1"
                path.addRoundedRectangle (X (11.35f), Y (9.9f), S (1.8f), S (4.2f), S (0.9f));

                juce::Path flag;
                flag.startNewSubPath (X (11.4f), Y (11.3f));
                flag.lineTo (X (9.9f), Y (12.4f));
                strokeAsFilled (path, flag, 1.5f, scale);
            }
            break;
        }

        case IconGlyph::shuffle:
        {
            // 两条交叉路径：左下→右上、左上→右下，末端带箭头
            juce::Path up;
            up.startNewSubPath (X (4.2f), Y (16.4f));
            up.lineTo (X (7.0f), Y (16.4f));
            up.cubicTo (X (10.6f), Y (16.4f), X (13.4f), Y (7.6f), X (16.8f), Y (7.6f));
            strokeAsFilled (path, up, 2.2f, scale);
            path.addTriangle (X (20.4f), Y (7.6f), X (16.8f), Y (5.1f), X (16.8f), Y (10.1f));

            juce::Path down;
            down.startNewSubPath (X (4.2f), Y (7.6f));
            down.lineTo (X (7.0f), Y (7.6f));
            down.cubicTo (X (10.6f), Y (7.6f), X (13.4f), Y (16.4f), X (16.8f), Y (16.4f));
            strokeAsFilled (path, down, 2.2f, scale);
            path.addTriangle (X (20.4f), Y (16.4f), X (16.8f), Y (13.9f), X (16.8f), Y (18.9f));
            break;
        }

        case IconGlyph::sequential:
        {
            // 三行列表 + 右侧前进箭头，示意按列表顺序播放
            for (const float y : { 7.2f, 12.0f, 16.8f })
                path.addRoundedRectangle (X (4.2f), Y (y - 1.1f), S (8.8f), S (2.2f), S (1.1f));

            juce::Path shaft;
            shaft.startNewSubPath (X (14.6f), Y (12.0f));
            shaft.lineTo (X (18.2f), Y (12.0f));
            strokeAsFilled (path, shaft, 2.4f, scale);
            path.addTriangle (X (20.4f), Y (12.0f), X (17.0f), Y (9.4f), X (17.0f), Y (14.6f));
            break;
        }

        case IconGlyph::next:
        {
            // 下一曲：右向三角 + 右侧竖条
            path.addTriangle (X (4.8f), Y (5.4f), X (4.8f), Y (18.6f), X (15.4f), Y (12.0f));
            path.addRoundedRectangle (X (17.0f), Y (5.6f), S (2.8f), S (12.8f), S (1.4f));
            break;
        }
    }

    return path;
}

//==============================================================================
IconComponent::IconComponent (IconGlyph glyphToShow)
    : glyph (glyphToShow)
{
    setInterceptsMouseClicks (false, false);
}

void IconComponent::setGlyph (IconGlyph newGlyph)
{
    glyph = newGlyph;
    repaint();
}

void IconComponent::setIconColour (juce::Colour newColour)
{
    colour = newColour;
    repaint();
}

void IconComponent::paint (juce::Graphics& g)
{
    g.setColour (colour);
    g.fillPath (createIconPath (glyph, getLocalBounds().toFloat()));
}

//==============================================================================
void drawAppIcon (juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto side = juce::jmin (area.getWidth(), area.getHeight());

    if (side <= 0.0f)
        return;

    // 留一点外边距，避免图标在任务栏/资源管理器里贴边
    const auto body = juce::Rectangle<float> (side, side).withCentre (area.getCentre()).reduced (side * 0.025f);
    const auto radius = body.getWidth() * 0.235f;

    juce::Graphics::ScopedSaveState ss (g);

    // 主渐变：青绿 -> 天蓝 -> 紫，与界面强调色一致
    juce::ColourGradient base (juce::Colour (0xff63eedd), body.getX(), body.getY(),
                               juce::Colour (0xff7f6cf4), body.getRight(), body.getBottom(), false);
    base.addColour (0.46, juce::Colour (0xff4fb6ea));
    g.setGradientFill (base);
    g.fillRoundedRectangle (body, radius);

    // 内部光影都裁剪在圆角方块里
    {
        juce::Graphics::ScopedSaveState clipState (g);
        juce::Path clip;
        clip.addRoundedRectangle (body, radius);
        g.reduceClipRegion (clip);

        // 下半部轻微压暗，增加纵深
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x000b1970),
                                                 body.getCentreX(), body.getY() + body.getHeight() * 0.48f,
                                                 juce::Colour (0x3d0b1970),
                                                 body.getCentreX(), body.getBottom(), false));
        g.fillRect (body);

        // 中心舞台光：让频谱柱像从光里浮出来
        const auto glowX = body.getCentreX();
        const auto glowY = body.getY() + body.getHeight() * 0.60f;
        const auto glowRadius = body.getWidth() * 0.56f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), glowX, glowY,
                                                 juce::Colours::white.withAlpha (0.0f), glowX + glowRadius, glowY, true));
        g.fillRect (body);

        // 顶部柔和高光
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.26f),
                                                 body.getCentreX(), body.getY(),
                                                 juce::Colours::white.withAlpha (0.0f),
                                                 body.getCentreX(), body.getY() + body.getHeight() * 0.52f, false));
        g.fillRect (body.withHeight (body.getHeight() * 0.52f));
    }

    // 边缘内高光：顶部亮、底部弱
    {
        const auto rimInset = side * 0.007f;
        juce::Path rim;
        rim.addRoundedRectangle (body.reduced (rimInset), juce::jmax (0.0f, radius - rimInset));
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.50f), body.getCentreX(), body.getY(),
                                                 juce::Colours::white.withAlpha (0.05f), body.getCentreX(), body.getBottom(), false));
        g.strokePath (rim, juce::PathStrokeType (side * 0.009f));
    }

    // 白色频谱柱（高度比例与界面品牌标志一致）
    const float heights[] = { 0.38f, 0.66f, 0.50f, 0.84f };
    const auto inner = body.reduced (body.getWidth() * 0.155f, body.getHeight() * 0.20f);
    const auto gap = inner.getWidth() * 0.115f;
    const auto barWidth = (inner.getWidth() - gap * 3.0f) / 4.0f;

    juce::Path bars;

    for (int i = 0; i < 4; ++i)
    {
        const auto barHeight = inner.getHeight() * heights[i];
        bars.addRoundedRectangle (inner.getX() + (barWidth + gap) * (float) i,
                                  inner.getBottom() - barHeight,
                                  barWidth, barHeight, barWidth * 0.5f);
    }

    // 柱体投影（略向下偏移的深靛色剪影）
    {
        juce::Path shadow;
        shadow.addPath (bars);
        shadow.applyTransform (juce::AffineTransform::translation (0.0f, side * 0.014f));
        g.setColour (juce::Colour (0x3b141a78));
        g.fillPath (shadow);
    }

    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, inner.getY(),
                                             juce::Colour (0xffe8f5ff), 0.0f, inner.getBottom(), false));
    g.fillPath (bars);
}

juce::Image createAppIconImage (int size)
{
    if (size <= 0)
        return {};

    juce::Image image (juce::Image::ARGB, size, size, true, juce::SoftwareImageType());
    juce::Graphics g (image);
    drawAppIcon (g, image.getBounds().toFloat());
    return image;
}

//==============================================================================
void BrandMark::paint (juce::Graphics& g)
{
    drawAppIcon (g, getLocalBounds().toFloat());
}

//==============================================================================
IconButton::IconButton (const juce::String& name, IconGlyph glyphToShow, Style styleToUse)
    : juce::Button (name), glyph (glyphToShow), style (styleToUse)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::setGlyph (IconGlyph newGlyph)
{
    if (glyph == newGlyph)
        return;

    glyph = newGlyph;
    repaint();
}

void IconButton::setLabelText (const juce::String& text)
{
    labelText = text;
    repaint();
}

void IconButton::setStyle (Style newStyle)
{
    style = newStyle;
    repaint();
}

void IconButton::setIconSize (float size)
{
    iconSize = size;
    repaint();
}

void IconButton::setLabelFontHeight (float height)
{
    labelFontHeight = height;
    repaint();
}

void IconButton::setAccentTint (juce::Colour tint)
{
    accentTint = tint;
    repaint();
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    if (bounds.isEmpty())
        return;

    const auto enabled = isEnabled();
    const auto isSquare = bounds.getWidth() <= bounds.getHeight() + 2.0f;
    const auto radius = (isSquare && style == Style::primary)
                          ? bounds.getHeight() * 0.5f
                          : juce::jmin (10.0f, bounds.getHeight() * 0.30f);
    const auto toggled = getToggleState();
    const auto hovered = highlighted && enabled && ! down;

    if (! enabled)
        g.setOpacity (0.42f);

    juce::Colour iconColour;

    if (style == Style::primary)
    {
        auto top = accentTint.isTransparent() ? juce::Colour (0xff5fe8d7) : accentTint.brighter (0.35f);
        auto bottom = accentTint.isTransparent() ? juce::Colour (0xff1fa6c8) : accentTint;

        if (down)
        {
            top = top.darker (0.14f);
            bottom = bottom.darker (0.14f);
        }
        else if (hovered)
        {
            top = top.brighter (0.08f);
            bottom = bottom.brighter (0.04f);
        }

        juce::ColourGradient gradient (top, bounds.getCentreX(), bounds.getY(),
                                       bottom, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (bounds, radius);

        // 内描边高光
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);

        iconColour = juce::Colour (0xff032b33);
    }
    else
    {
        if (toggled)
        {
            g.setColour (style == Style::ghost ? juce::Colour (0xff193850) : juce::Colour (0xff1c3a56));
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (ui::accent().withAlpha (0.55f));
            g.drawRoundedRectangle (bounds, radius, 1.0f);
        }
        else if (style == Style::ghost)
        {
            if (hovered || down)
            {
                g.setColour (juce::Colours::white.withAlpha (down ? 0.04f : 0.07f));
                g.fillRoundedRectangle (bounds, radius);
            }
        }
        else
        {
            auto background = juce::Colour (0xff172236);
            auto border = juce::Colour (0xff2a3954);

            if (down)
            {
                background = juce::Colour (0xff111a2b);
            }
            else if (hovered)
            {
                background = juce::Colour (0xff1f2e49);
                border = juce::Colour (0xff3f567a);
            }

            g.setColour (background);
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (border);
            g.drawRoundedRectangle (bounds, radius, 1.0f);
        }

        iconColour = toggled ? juce::Colour (0xff8eeaf4)
                             : hovered ? juce::Colours::white
                                       : juce::Colour (0xffdbe6f7);
    }

    g.setColour (iconColour);

    if (labelText.isEmpty())
    {
        const auto size = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 15.0f;
        const auto iconArea = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());
        g.fillPath (createIconPath (glyph, iconArea));
    }
    else
    {
        auto content = bounds.reduced (12.0f, 0.0f);
        const auto glyphArea = content.removeFromLeft (iconSize).withSizeKeepingCentre (iconSize, iconSize);
        g.fillPath (createIconPath (glyph, glyphArea));

        content.removeFromLeft (iconSize >= 18.0f ? 8.0f : 6.0f);

        g.setFont (uiFont (labelFontHeight, style == Style::primary));
        g.drawText (labelText, content, juce::Justification::centredLeft, false);
    }

    if (hasKeyboardFocus (true))
    {
        g.setOpacity (1.0f);
        g.setColour (ui::accentBright().withAlpha (0.9f));
        g.drawRoundedRectangle (bounds.expanded (1.5f), radius + 1.5f, 1.5f);
    }
}

} // namespace ms
