#include "CharacterSprite.h"
#include <cmath>

namespace ms
{

namespace
{

constexpr float lw = CharacterSprite::logicalWidth;
constexpr float lh = CharacterSprite::logicalHeight;
constexpr float bakeScale = 2.0f;
constexpr float pi = juce::MathConstants<float>::pi;

juce::PathStrokeType rounded (float thickness)
{
    return juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
}

/** 在 160 × 208 的逻辑坐标里绘制「红白巫女 · 背影」立绘。 */
void paintShrineMaiden (juce::Graphics& g)
{
    const juce::Colour hairDark   (0xff231b32);
    const juce::Colour hairMid    (0xff3a2d54);
    const juce::Colour hairHi     (0xff8572b4);
    const juce::Colour skin       (0xfff9dfcb);
    const juce::Colour skinShade  (0xffd9ae97);
    const juce::Colour redBright  (0xfff4546a);
    const juce::Colour redMid     (0xffd2344f);
    const juce::Colour redDark    (0xff9a1e38);
    const juce::Colour cloth      (0xfffdfbff);
    const juce::Colour clothShade (0xffd5cde8);
    const juce::Colour outline    (0x5520162e);

    const auto verticalFill = [&g] (const juce::Path& path, juce::Colour top, juce::Colour bottom,
                                    float y0, float y1)
    {
        g.setGradientFill (juce::ColourGradient (top, 0.0f, y0, bottom, 0.0f, y1, false));
        g.fillPath (path);
    };

    // 裙摆下缘的二次贝塞尔弧线：s ∈ [0, 1] 从左到右
    const auto hemX = [] (float s)
    {
        const float u = 1.0f - s;
        return u * u * 40.5f + 2.0f * u * s * 80.0f + s * s * 119.5f;
    };
    const auto hemY = [] (float s)
    {
        const float u = 1.0f - s;
        return u * u * 178.0f + 2.0f * u * s * 201.5f + s * s * 178.0f;
    };

    // ------------------------------------------------------------ 1. 白色荷叶边（在裙摆之下）
    {
        constexpr int scallopCount = 9;

        for (int pass = 0; pass < 2; ++pass)
        {
            for (int i = 0; i < scallopCount; ++i)
            {
                const float s = 0.03f + 0.94f * (float) i / (float) (scallopCount - 1);
                const float cx = hemX (s);
                const float cy = hemY (s) + 2.6f;
                const float r = 7.1f + 1.1f * std::sin (s * pi) + (pass == 0 ? 1.1f : 0.0f);

                g.setColour (pass == 0 ? clothShade : cloth);
                g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
            }
        }
    }

    // ------------------------------------------------------------ 2. 宽大的巫女袖 + 手 + 袖口饰带
    for (int side : { -1, 1 })
    {
        const auto X = [side] (float x) { return side < 0 ? x : lw - x; };

        // 从袖口探出的手
        g.setColour (skin);
        g.fillEllipse (X (36.5f) - 5.2f, 152.5f, 10.4f, 9.2f);
        g.setColour (skinShade.withAlpha (0.8f));
        g.drawEllipse (X (36.5f) - 5.2f, 152.5f, 10.4f, 9.2f, 1.0f);

        juce::Path sleeve;
        sleeve.startNewSubPath (X (70.0f), 94.0f);
        sleeve.quadraticTo (X (54.0f), 96.0f, X (42.0f), 110.0f);
        sleeve.quadraticTo (X (32.0f), 121.0f, X (25.0f), 140.0f);
        sleeve.quadraticTo (X (21.5f), 150.0f, X (28.0f), 156.0f);
        sleeve.quadraticTo (X (37.0f), 160.0f, X (47.0f), 153.0f);
        sleeve.quadraticTo (X (53.0f), 136.0f, X (61.0f), 118.0f);
        sleeve.quadraticTo (X (68.0f), 106.0f, X (74.0f), 97.0f);
        sleeve.closeSubPath();
        verticalFill (sleeve, cloth, clothShade, 94.0f, 158.0f);
        g.setColour (outline);
        g.strokePath (sleeve, rounded (1.6f));

        // 袖口的红色饰带
        juce::Path cuff;
        cuff.startNewSubPath (X (25.0f), 148.0f);
        cuff.quadraticTo (X (35.0f), 158.5f, X (46.5f), 150.8f);
        g.setColour (redMid);
        g.strokePath (cuff, rounded (4.4f));
        g.setColour (redBright.withAlpha (0.9f));
        g.strokePath (cuff, rounded (1.5f));
    }

    // ------------------------------------------------------------ 3. 白色上衣
    juce::Path torso;
    torso.startNewSubPath (61.0f, 98.0f);
    torso.quadraticTo (80.0f, 85.0f, 99.0f, 98.0f);
    torso.lineTo (101.0f, 120.0f);
    torso.quadraticTo (80.0f, 127.0f, 59.0f, 120.0f);
    torso.closeSubPath();
    verticalFill (torso, cloth, clothShade, 88.0f, 126.0f);
    g.setColour (outline);
    g.strokePath (torso, rounded (1.6f));

    // 腰部红色束带
    {
        juce::Path sash;
        sash.addRoundedRectangle (58.5f, 116.0f, 43.0f, 9.0f, 3.5f);
        verticalFill (sash, redBright, redMid, 116.0f, 125.0f);
        g.setColour (outline.withAlpha (0.38f));
        g.strokePath (sash, rounded (1.1f));
    }

    // ------------------------------------------------------------ 4. 红色裙摆（含扇形褶皱）
    {
        juce::Path skirt;
        skirt.startNewSubPath (60.5f, 122.5f);
        skirt.lineTo (99.5f, 122.5f);
        skirt.quadraticTo (107.5f, 148.0f, 119.5f, 178.0f);
        skirt.quadraticTo (80.0f, 201.5f, 40.5f, 178.0f);
        skirt.quadraticTo (52.5f, 148.0f, 60.5f, 122.5f);
        skirt.closeSubPath();

        juce::ColourGradient grad (redBright, 0.0f, 122.0f, redDark, 0.0f, 198.0f, false);
        grad.addColour (0.52, redMid);
        g.setGradientFill (grad);
        g.fillPath (skirt);

        // 褶皱：从腰部向裙摆扇形散开
        g.setColour (redDark.withAlpha (0.50f));

        for (int i = 0; i < 6; ++i)
        {
            const float s = 0.10f + 0.80f * (float) i / 5.0f;
            const float waistX = 62.5f + 35.0f * s;
            const float endX = hemX (s);
            const float endY = hemY (s) - 2.0f;
            const float midX = (waistX + endX) * 0.5f + (s - 0.5f) * 5.0f;

            juce::Path pleat;
            pleat.startNewSubPath (waistX, 125.0f);
            pleat.quadraticTo (midX, 158.0f, endX, endY);
            g.strokePath (pleat, rounded (1.6f));
        }

        // 左侧柔光
        juce::Path shine;
        shine.startNewSubPath (64.0f, 128.0f);
        shine.quadraticTo (56.5f, 152.0f, 48.5f, 176.0f);
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.strokePath (shine, rounded (3.0f));

        g.setColour (outline);
        g.strokePath (skirt, rounded (1.6f));
    }

    // ------------------------------------------------------------ 5. 脑后长发
    for (int side : { -1, 1 })
    {
        const auto X = [side] (float x) { return side < 0 ? x : lw - x; };

        // 两侧外翘的发梢（在主发束之后露出）
        juce::Path wisp;
        wisp.startNewSubPath (X (39.5f), 130.0f);
        wisp.quadraticTo (X (34.0f), 148.0f, X (20.5f), 164.0f);
        wisp.quadraticTo (X (31.0f), 160.0f, X (42.5f), 169.0f);
        wisp.closeSubPath();
        g.setColour (hairDark);
        g.fillPath (wisp);
        g.setColour (outline);
        g.strokePath (wisp, rounded (1.4f));
    }

    {
        juce::Path hair;
        hair.startNewSubPath (80.0f, 16.0f);
        hair.cubicTo (58.0f, 16.0f, 43.0f, 33.0f, 43.0f, 56.0f);
        hair.cubicTo (38.0f, 76.0f, 34.0f, 98.0f, 36.5f, 120.0f);
        hair.cubicTo (38.5f, 134.0f, 45.0f, 146.0f, 54.0f, 152.0f);
        hair.cubicTo (66.0f, 158.5f, 94.0f, 158.5f, 106.0f, 152.0f);
        hair.cubicTo (115.0f, 146.0f, 121.5f, 134.0f, 123.5f, 120.0f);
        hair.cubicTo (126.0f, 98.0f, 122.0f, 76.0f, 117.0f, 56.0f);
        hair.cubicTo (117.0f, 33.0f, 102.0f, 16.0f, 80.0f, 16.0f);
        hair.closeSubPath();

        juce::ColourGradient grad (hairMid, 0.0f, 18.0f, hairDark, 0.0f, 158.0f, false);
        grad.addColour (0.42, juce::Colour (0xff2c2342));
        g.setGradientFill (grad);
        g.fillPath (hair);
        g.setColour (outline);
        g.strokePath (hair, rounded (1.6f));

        // 头顶高光弧
        juce::Path halo;
        halo.addCentredArc (80.0f, 57.0f, 29.0f, 26.0f, 0.10f, -1.18f, 0.98f, true);
        g.setColour (hairHi.withAlpha (0.50f));
        g.strokePath (halo, rounded (3.4f));

        // 背面的发丝高光
        const auto strand = [&g, &hairHi] (float x0, float y0, float cx, float cy, float x1, float y1)
        {
            juce::Path p;
            p.startNewSubPath (x0, y0);
            p.quadraticTo (cx, cy, x1, y1);
            g.setColour (hairHi.withAlpha (0.26f));
            g.strokePath (p, rounded (2.3f));
        };

        strand (64.0f, 74.0f, 52.5f, 98.0f, 50.0f, 128.0f);
        strand (80.0f, 78.0f, 82.5f, 108.0f, 80.0f, 142.0f);
        strand (96.0f, 74.0f, 107.5f, 98.0f, 110.0f, 128.0f);
    }

    // ------------------------------------------------------------ 6. 两侧的白色发管
    for (int side : { -1, 1 })
    {
        const auto X = [side] (float x) { return side < 0 ? x : lw - x; };

        juce::Path tube;
        tube.addRoundedRectangle (X (47.5f) - 6.8f, 105.0f, 13.6f, 34.0f, 6.4f);
        verticalFill (tube, cloth, clothShade, 105.0f, 139.0f);
        g.setColour (outline);
        g.strokePath (tube, rounded (1.4f));

        // 红色束带
        juce::Path band;
        band.addRoundedRectangle (X (47.5f) - 7.6f, 110.0f, 15.2f, 6.0f, 2.6f);
        g.setColour (redMid);
        g.fillPath (band);
        g.setColour (redBright.withAlpha (0.85f));
        g.fillRoundedRectangle (X (47.5f) - 6.2f, 110.9f, 12.4f, 1.8f, 0.9f);
    }

    // ------------------------------------------------------------ 7. 头顶的大红蝴蝶结
    for (int side : { -1, 1 })
    {
        const auto X = [side] (float x) { return side < 0 ? x : lw - x; };

        // 垂落的飘带
        juce::Path tail;
        tail.startNewSubPath (X (77.0f), 33.0f);
        tail.quadraticTo (X (71.0f), 52.0f, X (55.0f), 74.0f);
        tail.lineTo (X (62.0f), 77.0f);
        tail.lineTo (X (66.0f), 70.5f);
        tail.lineTo (X (71.0f), 80.5f);
        tail.quadraticTo (X (79.0f), 58.0f, X (85.0f), 36.0f);
        tail.closeSubPath();
        verticalFill (tail, redMid, redDark, 33.0f, 82.0f);
        g.setColour (outline);
        g.strokePath (tail, rounded (1.4f));

        juce::Path tailHi;
        tailHi.startNewSubPath (X (76.0f), 38.0f);
        tailHi.quadraticTo (X (70.0f), 54.0f, X (60.5f), 68.5f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.strokePath (tailHi, rounded (1.6f));

        // 蝴蝶结翼
        juce::Path loop;
        loop.startNewSubPath (X (76.0f), 27.0f);
        loop.cubicTo (X (66.0f), 13.0f, X (48.0f), 4.0f, X (36.0f), 10.0f);
        loop.cubicTo (X (27.0f), 16.0f, X (27.0f), 34.0f, X (37.0f), 43.0f);
        loop.cubicTo (X (50.0f), 47.0f, X (66.0f), 41.0f, X (76.0f), 35.0f);
        loop.closeSubPath();
        {
            juce::ColourGradient grad (redBright, X (36.0f), 14.0f, redMid, X (74.0f), 32.0f, false);
            g.setGradientFill (grad);
            g.fillPath (loop);
        }
        g.setColour (outline);
        g.strokePath (loop, rounded (1.5f));

        // 内折阴影
        juce::Path fold;
        fold.startNewSubPath (X (72.0f), 29.0f);
        fold.quadraticTo (X (58.0f), 21.0f, X (46.0f), 19.0f);
        fold.quadraticTo (X (44.0f), 27.0f, X (50.0f), 34.0f);
        fold.quadraticTo (X (62.0f), 36.0f, X (72.0f), 34.0f);
        fold.closeSubPath();
        g.setColour (redDark.withAlpha (0.42f));
        g.fillPath (fold);

        // 上缘高光
        juce::Path highlight;
        highlight.startNewSubPath (X (70.0f), 20.0f);
        highlight.quadraticTo (X (54.0f), 9.0f, X (40.0f), 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.34f));
        g.strokePath (highlight, rounded (2.0f));
    }

    // 中央的结
    {
        juce::Path knot;
        knot.addRoundedRectangle (73.5f, 24.0f, 13.0f, 15.0f, 5.0f);
        verticalFill (knot, redBright, redDark, 24.0f, 39.0f);
        g.setColour (outline);
        g.strokePath (knot, rounded (1.4f));

        juce::Path knotHi;
        knotHi.startNewSubPath (76.5f, 28.0f);
        knotHi.quadraticTo (80.0f, 26.0f, 83.5f, 28.0f);
        g.setColour (juce::Colours::white.withAlpha (0.36f));
        g.strokePath (knotHi, rounded (1.6f));
    }

    juce::ignoreUnused (lh);
}

} // namespace

//==============================================================================
const juce::Image& CharacterSprite::getTexture()
{
    static const juce::Image texture = []
    {
        const int w = (int) (logicalWidth * bakeScale);
        const int h = (int) (logicalHeight * bakeScale);
        // 默认原生图像类型（Windows 下为 Direct2D），避免在与 GPU 合成时产生软件回读/转换开销
        juce::Image image (juce::Image::ARGB, w, h, true);
        juce::Graphics g (image);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.addTransform (juce::AffineTransform::scale (bakeScale));
        paintShrineMaiden (g);
        return image;
    }();

    return texture;
}

void CharacterSprite::draw (juce::Graphics& g, juce::Rectangle<float> dest, float alpha)
{
    const auto& texture = getTexture();

    if (! texture.isValid() || alpha <= 0.002f)
        return;

    juce::Graphics::ScopedSaveState state (g);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    const auto clamped = juce::jlimit (0.0f, 1.0f, alpha);

    // 直接用带透明度的画刷绘制：图像会乘以画刷 alpha，
    // 无需 beginTransparencyLayer（后者会分配离屏图层，代价很高）。
    g.setColour (juce::Colours::white.withAlpha (clamped));
    g.drawImage (texture, dest);
}

} // namespace ms
