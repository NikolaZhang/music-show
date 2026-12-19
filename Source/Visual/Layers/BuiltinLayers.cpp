#include "BuiltinLayers.h"
#include <array>
#include <cmath>

namespace ms
{

namespace
{

juce::PathStrokeType roundedStroke (float thickness, float scale = 1.0f)
{
    return juce::PathStrokeType (thickness * scale,
                                 juce::PathStrokeType::JointStyle::curved,
                                 juce::PathStrokeType::EndCapStyle::rounded);
}

void strokeGlow (juce::Graphics& g, const juce::Path& path, juce::Colour colour, float thickness,
                 float intensity = 1.0f)
{
    g.setColour (colour.withAlpha (0.07f * intensity));
    g.strokePath (path, roundedStroke (thickness, 5.0f));

    g.setColour (colour.withAlpha (0.16f * intensity));
    g.strokePath (path, roundedStroke (thickness, 2.4f));

    g.setColour (colour);
    g.strokePath (path, roundedStroke (thickness));
}

LayerParameter makeParam (const juce::String& id, const juce::String& name,
                          float minValue, float maxValue, float defaultValue,
                          bool isBoolean = false, const juce::String& suffix = {})
{
    return { id, name, minValue, maxValue, defaultValue, isBoolean, suffix };
}

LayerParameter makeRange (const juce::String& id, const juce::String& name,
                          float minValue, float maxValue,
                          float defaultLow, float defaultHigh,
                          const juce::String& suffix = {})
{
    LayerParameter p;
    p.id = id;
    p.name = name;
    p.minValue = minValue;
    p.maxValue = maxValue;
    p.defaultValue = defaultLow;
    p.defaultMaxValue = defaultHigh;
    p.kind = ParameterKind::range;
    p.suffix = suffix;
    return p;
}

// 把 0~1 的颜色位置量化到 8 个桶，便于把粒子批量合成少量 Path 后一次填充
constexpr int colourBucketCount = 8;

int colourBucketFor (float t)
{
    return juce::jlimit (0, colourBucketCount - 1,
                         (int) (juce::jlimit (0.0f, 1.0f, t) * (float) colourBucketCount));
}

} // namespace

//==============================================================================
std::vector<LayerParameter> SpectrumBarsLayer::getParameters() const
{
    return {
        makeParam ("bars", "柱数量", 16.0f, 160.0f, 96.0f),
        makeParam ("gap", "间隙", 0.0f, 0.8f, 0.22f),
        makeParam ("height", "高度", 0.1f, 1.0f, 0.72f),
        makeParam ("round", "圆角", 0.0f, 1.0f, 0.5f),
        makeParam ("sens", "灵敏度", 0.2f, 3.0f, 1.0f),
        makeParam ("glow", "辉光强度", 0.0f, 1.0f, 1.0f),
        makeParam ("peakFall", "峰值回落", 0.05f, 1.5f, 0.4f),
        makeParam ("mirror", "倒影", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.8f)
    };
}

void SpectrumBarsLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto bars = juce::jlimit (16, 160, (int) std::round (param ("bars", 96.0f)));
    const auto gap = juce::jlimit (0.0f, 0.8f, param ("gap", 0.22f));
    const auto heightScale = juce::jlimit (0.1f, 1.0f, param ("height", 0.72f));
    const auto roundAmount = juce::jlimit (0.0f, 1.0f, param ("round", 0.5f));
    const auto sens = juce::jlimit (0.2f, 3.0f, param ("sens", 1.0f));
    const auto glow = juce::jlimit (0.0f, 1.0f, param ("glow", 1.0f));
    const auto peakFall = juce::jlimit (0.05f, 1.5f, param ("peakFall", 0.4f));
    const auto mirror = param ("mirror", 1.0f) > 0.5f;
    const auto posX = juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f));
    const auto posY = juce::jlimit (0.0f, 1.0f, param ("posY", 0.8f));

    if ((int) peaks.size() != bars)
        peaks.assign ((size_t) bars, 0.0f);

    const auto areaWidth = w * 0.92f;
    const auto centreX = w * posX;
    const auto left = centreX - areaWidth * 0.5f;
    const auto baseY = h * posY;
    const auto maxHeight = h * 0.64f * heightScale;
    const auto slotWidth = areaWidth / (float) bars;
    const auto barWidth = juce::jmax (1.0f, slotWidth * (1.0f - gap));

    juce::ColourGradient baseGlow (colour.withAlpha (0.10f * glow), centreX, baseY,
                                   colour.withAlpha (0.0f), centreX, baseY - maxHeight, true);
    g.setGradientFill (baseGlow);
    g.fillEllipse (left - w * 0.04f, baseY - maxHeight * 0.9f, areaWidth + w * 0.08f, maxHeight * 1.8f);

    juce::Path outerGlowPath;
    juce::Path innerGlowPath;
    juce::Path barsPath;
    juce::Path peaksPath;
    juce::Path reflectionPath;

    for (int i = 0; i < bars; ++i)
    {
        const auto raw = sampleSpectrum (frame->spectrum, ((float) i + 0.5f) / (float) bars);
        const auto value = std::pow (juce::jlimit (0.0f, 1.0f, raw * sens), 1.1f);
        const auto barHeight = juce::jmax (1.0f, value * maxHeight);
        const auto x = left + slotWidth * (float) i + (slotWidth - barWidth) * 0.5f;
        const auto corner = juce::jmin (barWidth * 0.5f, 8.0f) * roundAmount;

        const juce::Rectangle<float> bar (x, baseY - barHeight, barWidth, barHeight);

        outerGlowPath.addRoundedRectangle (bar.expanded (6.0f, 4.0f), corner + 3.0f);
        innerGlowPath.addRoundedRectangle (bar.expanded (2.5f, 2.0f), corner + 1.5f);
        barsPath.addRoundedRectangle (bar, corner);

        peaks[(size_t) i] = juce::jmax (value, peaks[(size_t) i] - context.deltaSeconds * peakFall);
        const auto peakY = baseY - peaks[(size_t) i] * maxHeight;

        peaksPath.addRoundedRectangle (x, peakY - 1.0f, barWidth, 2.0f, 1.0f);

        if (mirror)
        {
            const auto reflectHeight = juce::jmin (barHeight * 0.42f, h - baseY - 4.0f);

            if (reflectHeight > 1.0f)
                reflectionPath.addRoundedRectangle (x, baseY, barWidth, reflectHeight, corner);
        }
    }

    g.setColour (colour.withAlpha (0.05f * glow));
    g.fillPath (outerGlowPath);
    g.setColour (colour.withAlpha (0.11f * glow));
    g.fillPath (innerGlowPath);

    // 主柱体：开启渐变时沿水平方向（左→右）在两色之间插值
    if (isGradientEnabled())
    {
        juce::ColourGradient barGradient (colourAt (0.0f).brighter (0.12f).withAlpha (0.92f), left, baseY,
                                          colourAt (1.0f).brighter (0.12f).withAlpha (0.92f), left + areaWidth, baseY, false);
        g.setGradientFill (barGradient);
    }
    else
    {
        g.setColour (colour.brighter (0.12f).withAlpha (0.92f));
    }
    g.fillPath (barsPath);

    if (mirror)
    {
        juce::ColourGradient reflectionGradient (colour.withAlpha (0.22f), centreX, baseY,
                                                 colour.withAlpha (0.0f), centreX, baseY + h * 0.2f, false);
        g.setGradientFill (reflectionGradient);
        g.fillPath (reflectionPath);
    }

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.fillPath (peaksPath);

    juce::ignoreUnused (theme);
}

//==============================================================================
std::vector<LayerParameter> WaveformLayer::getParameters() const
{
    return {
        makeParam ("thickness", "线宽", 1.0f, 8.0f, 2.8f),
        makeParam ("amplitude", "振幅", 0.1f, 1.0f, 0.62f),
        makeParam ("gain", "增益", 0.2f, 3.0f, 1.0f),
        makeParam ("smooth", "平滑", 0.0f, 1.0f, 0.0f),
        makeParam ("glow", "辉光强度", 0.0f, 1.0f, 1.0f),
        makeParam ("fill", "填充", 0.0f, 1.0f, 1.0f, true),
        makeParam ("mirror", "镜像", 0.0f, 1.0f, 0.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.5f),
        makeParam ("span", "水平跨度", 0.2f, 1.0f, 1.0f)
    };
}

void WaveformLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || frame->waveform.empty() || context.width <= 0)
        return;

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto centreX = w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f));
    const auto centreY = h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.5f));
    const auto spanW = w * juce::jlimit (0.2f, 1.0f, param ("span", 1.0f));
    const auto leftX = centreX - spanW * 0.5f;
    const auto amplitude = h * 0.42f * juce::jlimit (0.1f, 1.0f, param ("amplitude", 0.62f));
    const auto thickness = juce::jlimit (1.0f, 8.0f, param ("thickness", 2.8f));
    const auto gain = juce::jlimit (0.2f, 3.0f, param ("gain", 1.0f));
    const auto smooth = juce::jlimit (0.0f, 1.0f, param ("smooth", 0.0f));
    const auto glow = juce::jlimit (0.0f, 1.0f, param ("glow", 1.0f));
    const auto doFill = param ("fill", 1.0f) > 0.5f;
    const auto doMirror = param ("mirror", 0.0f) > 0.5f;

    const auto& samples = frame->waveform;
    const auto count = (int) samples.size();
    const auto smoothRadius = (int) std::round (smooth * 12.0f);

    const auto sampleAt = [&] (int index) -> float
    {
        if (smoothRadius <= 0)
            return juce::jlimit (-1.0f, 1.0f, samples[(size_t) index] * gain);

        float sum = 0.0f;
        int used = 0;

        for (int k = -smoothRadius; k <= smoothRadius; ++k)
        {
            sum += samples[(size_t) juce::jlimit (0, count - 1, index + k)];
            ++used;
        }

        return juce::jlimit (-1.0f, 1.0f, sum / (float) used * gain);
    };

    juce::Path path;

    for (int i = 0; i < count; ++i)
    {
        const auto x = leftX + spanW * (float) i / (float) juce::jmax (1, count - 1);
        const auto y = centreY - sampleAt (i) * amplitude;

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    if (doFill)
    {
        auto filled = path;
        filled.lineTo (leftX + spanW, centreY);
        filled.lineTo (leftX, centreY);
        filled.closeSubPath();

        // 填充渐变：垂直方向用主色渐变（保持原样），水平方向叠加双色渐变
        if (isGradientEnabled())
        {
            juce::ColourGradient fillGradient (colourAt (0.0f).withAlpha (0.30f), leftX, centreY - amplitude,
                                               colourAt (1.0f).withAlpha (0.015f), leftX + spanW, centreY + amplitude, false);
            g.setGradientFill (fillGradient);
        }
        else
        {
            juce::ColourGradient fillGradient (colour.withAlpha (0.30f), leftX, centreY - amplitude,
                                               colour.withAlpha (0.015f), leftX, centreY + amplitude, false);
            g.setGradientFill (fillGradient);
        }
        g.fillPath (filled);
    }

    juce::Path mirrorPath;

    if (doMirror)
    {
        for (int i = 0; i < count; ++i)
        {
            const auto x = leftX + spanW * (float) i / (float) juce::jmax (1, count - 1);
            const auto y = centreY + sampleAt (i) * amplitude * 0.7f;

            if (i == 0)
                mirrorPath.startNewSubPath (x, y);
            else
                mirrorPath.lineTo (x, y);
        }

        g.setColour (colour.withAlpha (0.22f));
        g.strokePath (mirrorPath, roundedStroke (thickness * 0.7f));
    }

    // 描边：开启渐变时沿水平方向在两色之间插值
    if (isGradientEnabled())
    {
        juce::ColourGradient strokeGradient (colourAt (0.0f), leftX, centreY,
                                             colourAt (1.0f), leftX + spanW, centreY, false);
        g.setGradientFill (strokeGradient);
        g.strokePath (path, roundedStroke (thickness));

        // 辉光层用同一渐变但低透明度
        juce::ColourGradient glowOuter (colourAt (0.0f).withAlpha (0.07f * glow), leftX, centreY,
                                        colourAt (1.0f).withAlpha (0.07f * glow), leftX + spanW, centreY, false);
        g.setGradientFill (glowOuter);
        g.strokePath (path, roundedStroke (thickness, 5.0f));

        juce::ColourGradient glowInner (colourAt (0.0f).withAlpha (0.16f * glow), leftX, centreY,
                                        colourAt (1.0f).withAlpha (0.16f * glow), leftX + spanW, centreY, false);
        g.setGradientFill (glowInner);
        g.strokePath (path, roundedStroke (thickness, 2.4f));
    }
    else
    {
        strokeGlow (g, path, colour, thickness, glow);
    }

    g.setColour (theme.accent.withAlpha (0.18f));
    g.drawHorizontalLine ((int) centreY, leftX, leftX + spanW);
}

//==============================================================================
std::vector<LayerParameter> RadialSpectrumLayer::getParameters() const
{
    return {
        makeParam ("segments", "分段数", 24.0f, 180.0f, 96.0f),
        makeParam ("radius", "内半径", 0.08f, 0.45f, 0.22f),
        makeParam ("length", "射线长度", 0.1f, 0.7f, 0.32f),
        makeParam ("spin", "旋转速度", -1.0f, 1.0f, 0.18f),
        makeParam ("thickness", "线宽", 1.0f, 8.0f, 2.6f),
        makeParam ("sens", "灵敏度", 0.2f, 3.0f, 1.0f),
        makeParam ("dots", "端点光点", 0.0f, 1.0f, 1.0f, true),
        makeParam ("ring", "中心脉冲环", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.5f)
    };
}

void RadialSpectrumLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto centre = juce::Point<float> (w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f)),
                                            h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.5f)));
    const auto minDimension = juce::jmin (w, h);

    const auto segments = juce::jlimit (24, 180, (int) std::round (param ("segments", 96.0f)));
    const auto innerRadius = minDimension * juce::jlimit (0.08f, 0.45f, param ("radius", 0.22f));
    const auto maxLength = minDimension * juce::jlimit (0.1f, 0.7f, param ("length", 0.32f));
    const auto thickness = juce::jlimit (1.0f, 8.0f, param ("thickness", 2.6f));
    const auto spin = juce::jlimit (-1.0f, 1.0f, param ("spin", 0.18f));
    const auto sens = juce::jlimit (0.2f, 3.0f, param ("sens", 1.0f));
    const auto showDots = param ("dots", 1.0f) > 0.5f;
    const auto showRing = param ("ring", 1.0f) > 0.5f;

    rotation += spin * context.deltaSeconds * 0.35f;

    const auto pulseRadius = innerRadius * (0.82f + frame->bass * 0.22f);

    if (showRing)
    {
        g.setColour (colour.withAlpha (0.16f));
        g.drawEllipse (centre.x - pulseRadius, centre.y - pulseRadius,
                       pulseRadius * 2.0f, pulseRadius * 2.0f, 1.4f);
        g.setColour (theme.accent2.withAlpha (0.10f));
        g.drawEllipse (centre.x - pulseRadius * 0.72f, centre.y - pulseRadius * 0.72f,
                       pulseRadius * 1.44f, pulseRadius * 1.44f, 1.0f);
    }

    juce::Path glowPath;
    juce::Path rayPath;
    juce::Path dotPath;

    for (int i = 0; i < segments; ++i)
    {
        const auto position = ((float) i + 0.5f) / (float) segments;
        const auto value = juce::jlimit (0.0f, 1.0f, sampleSpectrum (frame->spectrum, position) * sens);
        const auto angle = rotation + position * juce::MathConstants<float>::twoPi
                                     - juce::MathConstants<float>::halfPi;
        const auto direction = juce::Point<float> (std::cos (angle), std::sin (angle));
        const auto outer = pulseRadius + 2.0f + value * maxLength;
        const auto start = centre + direction * (pulseRadius + 1.0f);
        const auto end = centre + direction * outer;

        glowPath.startNewSubPath (start);
        glowPath.lineTo (centre + direction * (outer + 5.0f));

        rayPath.startNewSubPath (start);
        rayPath.lineTo (end);

        if (showDots)
            dotPath.addEllipse (end.x - thickness * 0.55f, end.y - thickness * 0.55f,
                                thickness * 1.1f, thickness * 1.1f);
    }

    // 辉光路径：开启渐变时按角度拆分，否则单色
    if (isGradientEnabled())
    {
        // 简化：用水平线性渐变覆盖圆环范围（中心到外圈取中点色）
        const auto gradR = minDimension * 0.5f;
        juce::ColourGradient ringGradient (colourAt (0.0f), centre.x - gradR, centre.y,
                                            colourAt (1.0f), centre.x + gradR, centre.y, false);
        g.setGradientFill (ringGradient);
        g.strokePath (glowPath, roundedStroke (thickness * 4.2f));

        juce::ColourGradient rayGradient (colourAt (0.0f).withAlpha (0.55f), centre.x - gradR, centre.y,
                                          colourAt (1.0f).withAlpha (0.55f), centre.x + gradR, centre.y, false);
        g.setGradientFill (rayGradient);
        g.strokePath (rayPath, roundedStroke (thickness));

        if (showDots)
        {
            juce::ColourGradient dotGradient (colourAt (0.0f).withAlpha (0.85f), centre.x - gradR, centre.y,
                                              colourAt (1.0f).withAlpha (0.85f), centre.x + gradR, centre.y, false);
            g.setGradientFill (dotGradient);
            g.fillPath (dotPath);
        }
    }
    else
    {
        g.setColour (colour.withAlpha (0.08f));
        g.strokePath (glowPath, roundedStroke (thickness * 4.2f));

        g.setColour (colour.withAlpha (0.55f));
        g.strokePath (rayPath, roundedStroke (thickness));

        if (showDots)
        {
            g.setColour (mix (colour, theme.accent2, 0.45f).withAlpha (0.85f));
            g.fillPath (dotPath);
        }
    }
}

//==============================================================================
std::vector<LayerParameter> ParticleLayer::getParameters() const
{
    return {
        makeParam ("count", "粒子数量", 30.0f, 260.0f, 110.0f),
        makeParam ("size", "基础大小", 1.0f, 8.0f, 2.4f),
        makeParam ("speed", "整体速度", 0.1f, 3.0f, 1.0f),
        makeParam ("react", "音频反应", 0.1f, 2.0f, 1.0f),
        makeRange ("speedRange", "个体速度", 0.2f, 3.0f, 0.4f, 1.6f),
        makeRange ("sizeRange", "个体大小", 0.2f, 2.5f, 0.5f, 1.5f),
        makeParam ("colourRand", "颜色随机", 0.0f, 1.0f, 0.4f),
        makeParam ("wobble", "摆动幅度", 0.0f, 1.0f, 0.4f),
        makeParam ("link", "粒子连线", 0.0f, 1.0f, 1.0f, true),
        makeParam ("linkDist", "连线距离", 0.02f, 0.3f, 0.14f)
    };
}

void ParticleLayer::resetParticles (int count)
{
    particles.clear();
    particles.reserve ((size_t) count);

    juce::Random random (20240517);

    for (int i = 0; i < count; ++i)
    {
        Particle p;
        p.x = random.nextFloat();
        p.y = random.nextFloat();
        p.vx = (random.nextFloat() - 0.5f) * 0.06f;
        p.vy = -0.01f - random.nextFloat() * 0.045f;
        p.jitterSpeed = random.nextFloat();
        p.jitterSize = random.nextFloat();
        p.jitterColour = random.nextFloat();
        p.phase = random.nextFloat() * juce::MathConstants<float>::twoPi;
        particles.push_back (p);
    }
}

void ParticleLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = getColour();
    const auto colour2 = getColour2();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto minDimension = juce::jmin (w, h);

    const auto count = juce::jlimit (30, 260, (int) std::round (param ("count", 110.0f)));
    const auto baseSize = juce::jlimit (1.0f, 8.0f, param ("size", 2.4f));
    const auto speed = juce::jlimit (0.1f, 3.0f, param ("speed", 1.0f));
    const auto react = juce::jlimit (0.1f, 2.0f, param ("react", 1.0f));
    const auto speedRange = paramRange ("speedRange", 0.4f, 1.6f);
    const auto sizeRange = paramRange ("sizeRange", 0.5f, 1.5f);
    const auto colourRand = juce::jlimit (0.0f, 1.0f, param ("colourRand", 0.4f));
    const auto wobble = juce::jlimit (0.0f, 1.0f, param ("wobble", 0.4f));
    const auto linkOn = param ("link", 1.0f) > 0.5f;
    const auto linkDistance = minDimension * juce::jlimit (0.02f, 0.3f, param ("linkDist", 0.14f));

    if ((int) particles.size() != count)
        resetParticles (count);

    for (auto& p : particles)
    {
        const auto speedFactor = speedRange.first + (speedRange.second - speedRange.first) * p.jitterSpeed;
        const auto wobbleAmt = std::sin ((float) context.timeSeconds * 0.8f + p.phase) * 0.012f * wobble;

        p.x += (p.vx * speedFactor + wobbleAmt) * context.deltaSeconds * speed * 6.0f;
        p.y += p.vy * speedFactor * context.deltaSeconds * speed * 6.0f;

        if (p.y < -0.05f) p.y += 1.1f;
        if (p.x < -0.05f) p.x += 1.1f;
        if (p.x > 1.05f) p.x -= 1.1f;
    }

    if (linkOn && particles.size() > 1)
    {
        juce::Path linkPath;

        for (size_t i = 0; i < particles.size(); ++i)
        {
            const auto a = juce::Point<float> (particles[i].x * w, particles[i].y * h);

            for (size_t j = i + 1; j < particles.size(); ++j)
            {
                const auto b = juce::Point<float> (particles[j].x * w, particles[j].y * h);

                if (a.getDistanceFrom (b) < linkDistance)
                {
                    linkPath.startNewSubPath (a);
                    linkPath.lineTo (b);
                }
            }
        }

        g.setColour (mix (colour, theme.accent2, 0.35f).withAlpha (0.10f));
        g.strokePath (linkPath, roundedStroke (0.8f));
    }

    // 每个粒子按自己的颜色随机位置归入 8 个颜色桶，批量填充
    std::array<juce::Path, colourBucketCount> glowBuckets;
    std::array<juce::Path, colourBucketCount> dotBuckets;
    std::array<float, colourBucketCount> bucketT {};
    std::array<bool, colourBucketCount> bucketUsed {};

    for (const auto& p : particles)
    {
        const auto sizeFactor = sizeRange.first + (sizeRange.second - sizeRange.first) * p.jitterSize;
        const auto radius = baseSize * sizeFactor * (minDimension / 720.0f)
                              * (1.0f + frame->bass * react * 1.8f);
        const auto position = juce::Point<float> (p.x * w, p.y * h);
        const auto t = isGradientEnabled() ? p.x : juce::jlimit (0.0f, 1.0f, p.jitterColour * colourRand);
        const auto bucket = colourBucketFor (t);

        glowBuckets[(size_t) bucket].addEllipse (position.x - radius * 2.4f, position.y - radius * 2.4f,
                                                 radius * 4.8f, radius * 4.8f);
        dotBuckets[(size_t) bucket].addEllipse (position.x - radius, position.y - radius,
                                                radius * 2.0f, radius * 2.0f);

        if (! bucketUsed[(size_t) bucket])
        {
            bucketUsed[(size_t) bucket] = true;
            bucketT[(size_t) bucket] = t;
        }
    }

    for (int b = 0; b < colourBucketCount; ++b)
    {
        if (! bucketUsed[(size_t) b])
            continue;

        const auto bucketColour = isGradientEnabled() ? colourAt (bucketT[(size_t) b])
                                                      : mix (colour, colour2, bucketT[(size_t) b]);

        g.setColour (bucketColour.withAlpha (0.10f));
        g.fillPath (glowBuckets[(size_t) b]);
        g.setColour (bucketColour.withAlpha (0.9f));
        g.fillPath (dotBuckets[(size_t) b]);
    }
}

//==============================================================================
std::vector<LayerParameter> SpectrumCurveLayer::getParameters() const
{
    return {
        makeParam ("points", "采样点", 16.0f, 160.0f, 64.0f),
        makeParam ("height", "高度", 0.1f, 1.0f, 0.55f),
        makeParam ("thickness", "线宽", 1.0f, 8.0f, 3.0f),
        makeParam ("sens", "灵敏度", 0.2f, 3.0f, 1.0f),
        makeParam ("smooth", "平滑", 0.0f, 1.0f, 0.0f),
        makeParam ("glow", "辉光强度", 0.0f, 1.0f, 1.0f),
        makeParam ("fill", "面积填充", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posY", "基线位置", 0.1f, 1.0f, 0.88f)
    };
}

void SpectrumCurveLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto points = juce::jlimit (16, 160, (int) std::round (param ("points", 64.0f)));
    const auto heightScale = juce::jlimit (0.1f, 1.0f, param ("height", 0.55f));
    const auto thickness = juce::jlimit (1.0f, 8.0f, param ("thickness", 3.0f));
    const auto sens = juce::jlimit (0.2f, 3.0f, param ("sens", 1.0f));
    const auto smooth = juce::jlimit (0.0f, 1.0f, param ("smooth", 0.0f));
    const auto glow = juce::jlimit (0.0f, 1.0f, param ("glow", 1.0f));
    const auto doFill = param ("fill", 1.0f) > 0.5f;
    const auto baseline = h * juce::jlimit (0.1f, 1.0f, param ("posY", 0.88f));
    const auto smoothRadius = (int) std::round (smooth * 6.0f);

    const auto valueAt = [&] (int index) -> float
    {
        if (smoothRadius <= 0)
            return juce::jlimit (0.0f, 1.0f, sampleSpectrum (frame->spectrum,
                                                             (float) index / (float) (points - 1)) * sens);

        float sum = 0.0f;
        int used = 0;

        for (int k = -smoothRadius; k <= smoothRadius; ++k)
        {
            const auto position = (float) juce::jlimit (0, points - 1, index + k) / (float) (points - 1);
            sum += sampleSpectrum (frame->spectrum, position);
            ++used;
        }

        return juce::jlimit (0.0f, 1.0f, sum / (float) used * sens);
    };

    juce::Path path;

    for (int i = 0; i < points; ++i)
    {
        const auto value = valueAt (i);
        const auto x = w * (float) i / (float) (points - 1);
        const auto y = baseline - value * h * 0.68f * heightScale;

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    if (doFill)
    {
        auto filled = path;
        filled.lineTo (w, h);
        filled.lineTo (0.0f, h);
        filled.closeSubPath();

        // 填充：开启渐变时水平方向在两色之间插值
        if (isGradientEnabled())
        {
            juce::ColourGradient fillGradient (colourAt (0.0f).withAlpha (0.32f), 0.0f, baseline - h * 0.4f,
                                               colourAt (1.0f).withAlpha (0.0f), w, h, false);
            g.setGradientFill (fillGradient);
        }
        else
        {
            juce::ColourGradient fillGradient (colour.withAlpha (0.32f), 0.0f, baseline - h * 0.4f,
                                               colour.withAlpha (0.0f), 0.0f, h, false);
            g.setGradientFill (fillGradient);
        }
        g.fillPath (filled);
    }

    // 描边：开启渐变时水平方向在两色之间插值
    if (isGradientEnabled())
    {
        juce::ColourGradient strokeGradient (colourAt (0.0f), 0.0f, baseline,
                                             colourAt (1.0f), w, baseline, false);
        g.setGradientFill (strokeGradient);
        g.strokePath (path, roundedStroke (thickness));

        juce::ColourGradient glowOuter (colourAt (0.0f).withAlpha (0.07f * glow), 0.0f, baseline,
                                        colourAt (1.0f).withAlpha (0.07f * glow), w, baseline, false);
        g.setGradientFill (glowOuter);
        g.strokePath (path, roundedStroke (thickness, 5.0f));

        juce::ColourGradient glowInner (colourAt (0.0f).withAlpha (0.16f * glow), 0.0f, baseline,
                                        colourAt (1.0f).withAlpha (0.16f * glow), w, baseline, false);
        g.setGradientFill (glowInner);
        g.strokePath (path, roundedStroke (thickness, 2.4f));
    }
    else
    {
        strokeGlow (g, path, colour, thickness, glow);
    }

    g.setColour (theme.accent2.withAlpha (0.12f));
    g.drawHorizontalLine ((int) baseline, 0.0f, w);
}

//==============================================================================
std::vector<LayerParameter> FireworksLayer::getParameters() const
{
    return {
        makeParam ("rate", "绽放频率", 0.2f, 6.0f, 1.6f, false, "/秒"),
        makeParam ("count", "粒子数量", 24.0f, 160.0f, 64.0f),
        makeParam ("trail", "拖尾长度", 0.0f, 1.0f, 0.6f),
        makeParam ("gravity", "重力", 0.0f, 2.0f, 1.0f),
        makeRange ("speedRange", "爆发速度", 0.1f, 1.2f, 0.25f, 0.7f),
        makeRange ("lifeRange", "寿命区间", 0.3f, 3.0f, 1.15f, 2.0f),
        makeRange ("sizeRange", "粒子大小", 0.3f, 3.0f, 0.7f, 1.7f),
        makeParam ("colourRand", "颜色随机", 0.0f, 1.0f, 0.5f),
        makeParam ("auto", "低音触发", 0.0f, 1.0f, 1.0f, true)
    };
}

void FireworksLayer::ensurePool()
{
    if ((int) pool.size() < poolCapacity)
        pool.resize ((size_t) poolCapacity);
}

void FireworksLayer::launch (const VisualContext& context, int particleCount)
{
    ensurePool();

    if (pool.empty() || particleCount <= 0)
        return;

    const auto w = (float) juce::jmax (1, context.width);
    const auto h = (float) juce::jmax (1, context.height);
    const auto minDimension = juce::jmin (w, h);
    const auto aspectX = minDimension / w;
    const auto aspectY = minDimension / h;

    const auto speedRange = paramRange ("speedRange", 0.25f, 0.7f);
    const auto lifeRange = paramRange ("lifeRange", 1.15f, 2.0f);
    const auto sizeRange = paramRange ("sizeRange", 0.7f, 1.7f);

    const auto centreX = 0.15f + random.nextFloat() * 0.7f;
    const auto centreY = 0.12f + random.nextFloat() * 0.3f;
    const auto startAngle = random.nextFloat() * juce::MathConstants<float>::twoPi;

    int writeIndex = 0;

    for (int i = 0; i < particleCount; ++i)
    {
        Particle* target = nullptr;
        Particle* oldest = nullptr;
        float oldestLife = 2.0f;

        for (int attempt = 0; attempt < (int) pool.size(); ++attempt)
        {
            auto& candidate = pool[(size_t) ((writeIndex + attempt) % (int) pool.size())];

            if (! candidate.active)
            {
                target = &candidate;
                writeIndex = (writeIndex + attempt + 1) % (int) pool.size();
                break;
            }

            if (candidate.life < oldestLife)
            {
                oldestLife = candidate.life;
                oldest = &candidate;
            }
        }

        if (target == nullptr)
        {
            target = oldest;

            if (target == nullptr)
                return;
        }

        const auto angle = startAngle + juce::MathConstants<float>::twoPi * (float) i / (float) particleCount
                             + (random.nextFloat() - 0.5f) * 0.16f;
        const auto particleSpeed = speedRange.first
                                     + (speedRange.second - speedRange.first) * random.nextFloat();

        target->x = centreX;
        target->y = centreY;
        target->vx = std::cos (angle) * particleSpeed * aspectX;
        target->vy = std::sin (angle) * particleSpeed * aspectY;
        target->maxLife = lifeRange.first + (lifeRange.second - lifeRange.first) * random.nextFloat();
        target->life = target->maxLife;
        target->flash = 1.0f;
        target->sizeFactor = sizeRange.first + (sizeRange.second - sizeRange.first) * random.nextFloat();
        target->colourJitter = random.nextFloat();
        target->trailHead = 0;
        target->trailCount = 1;

        for (auto& point : target->trail)
            point = { centreX, centreY };

        target->active = true;
    }
}

void FireworksLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    ensurePool();

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = mix (getColour(), juce::Colours::white, 0.12f);
    const auto colour2 = getColour2();
    const auto accentColour = mix (colour, theme.accent2, 0.35f);
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto minDimension = juce::jmin (w, h);
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);

    const auto rate = juce::jlimit (0.2f, 6.0f, param ("rate", 1.6f));
    const auto particleCount = juce::jlimit (24, 160, (int) std::round (param ("count", 64.0f)));
    const auto trailAmount = juce::jlimit (0.0f, 1.0f, param ("trail", 0.6f));
    const auto gravity = juce::jlimit (0.0f, 2.0f, param ("gravity", 1.0f));
    const auto colourRand = juce::jlimit (0.0f, 1.0f, param ("colourRand", 0.5f));
    const auto bassTriggered = param ("auto", 1.0f) > 0.5f;

    const auto trailPoints = juce::jlimit (2, trailCapacity,
                                           (int) std::round (2.0f + trailAmount * (float) (trailCapacity - 2)));

    // 低频突增检测：相对平滑包络的上升沿触发绽放；关闭后按频率定时绽放
    smoothedBass += (frame->bass - smoothedBass) * juce::jmin (1.0f, dt * 5.0f);
    cooldown -= dt;

    const auto transient = frame->bass - smoothedBass;

    if (bassTriggered)
    {
        if (cooldown <= 0.0f && frame->bass > 0.12f && transient > 0.045f)
        {
            launch (context, particleCount);
            cooldown = (1.0f / rate) * (0.75f + random.nextFloat() * 0.5f);
        }
    }
    else if (cooldown <= 0.0f)
    {
        launch (context, particleCount);
        cooldown = 1.0f / rate;
    }

    const auto drag = std::pow (0.22f, dt);
    const auto gravityAccel = gravity * 0.42f * (minDimension / h) * 1.6f;

    juce::Path trailPath;
    juce::Path trailFadePath;

    std::array<juce::Path, colourBucketCount> glowBuckets;
    std::array<juce::Path, colourBucketCount> dotBuckets;
    std::array<float, colourBucketCount> bucketT {};
    std::array<bool, colourBucketCount> bucketUsed {};

    for (auto& p : pool)
    {
        if (! p.active)
            continue;

        p.life -= dt;

        if (p.life <= 0.0f)
        {
            p.active = false;
            continue;
        }

        p.vx *= drag;
        p.vy = p.vy * drag + gravityAccel * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.flash = juce::jmax (0.0f, p.flash - dt * 6.0f);

        p.trailHead = (p.trailHead + 1) % trailCapacity;
        p.trail[p.trailHead] = { p.x, p.y };

        if (p.trailCount < trailCapacity)
            ++p.trailCount;

        const auto lifeRatio = juce::jlimit (0.0f, 1.0f, p.life / p.maxLife);
        const auto brightness = juce::jmin (1.25f, std::pow (lifeRatio, 0.55f) + p.flash * 0.6f);

        const auto position = juce::Point<float> (p.x * w, p.y * h);
        const auto radius = (0.8f + brightness) * (minDimension / 720.0f)
                              * (1.4f + p.flash * 0.9f) * p.sizeFactor;

        const auto usedTrail = juce::jmin (trailPoints, p.trailCount);

        for (int step = 0; step < usedTrail - 1; ++step)
        {
            const auto newerIndex = (p.trailHead - step + trailCapacity) % trailCapacity;
            const auto olderIndex = (p.trailHead - step - 1 + trailCapacity) % trailCapacity;
            const auto& newer = p.trail[newerIndex];
            const auto& older = p.trail[olderIndex];
            const auto newerPoint = juce::Point<float> (newer.x * w, newer.y * h);
            const auto olderPoint = juce::Point<float> (older.x * w, older.y * h);

            if (step * 2 < usedTrail)
            {
                trailPath.startNewSubPath (olderPoint);
                trailPath.lineTo (newerPoint);
            }
            else
            {
                trailFadePath.startNewSubPath (olderPoint);
                trailFadePath.lineTo (newerPoint);
            }
        }

        const auto t = juce::jlimit (0.0f, 1.0f, p.colourJitter * colourRand);
        const auto bucket = colourBucketFor (t);

        glowBuckets[(size_t) bucket].addEllipse (position.x - radius * 2.6f, position.y - radius * 2.6f,
                                                 radius * 5.2f, radius * 5.2f);
        dotBuckets[(size_t) bucket].addEllipse (position.x - radius, position.y - radius,
                                                radius * 2.0f, radius * 2.0f);

        if (! bucketUsed[(size_t) bucket])
        {
            bucketUsed[(size_t) bucket] = true;
            bucketT[(size_t) bucket] = t;
        }
    }

    g.setColour (accentColour.withAlpha (0.30f));
    g.strokePath (trailFadePath, roundedStroke (0.9f));

    g.setColour (accentColour.withAlpha (0.62f));
    g.strokePath (trailPath, roundedStroke (1.3f));

    for (int b = 0; b < colourBucketCount; ++b)
    {
        if (! bucketUsed[(size_t) b])
            continue;

        const auto bucketColour = mix (colour, colour2, bucketT[(size_t) b]);

        g.setColour (bucketColour.withAlpha (0.10f));
        g.fillPath (glowBuckets[(size_t) b]);
        g.setColour (bucketColour.withAlpha (0.95f));
        g.fillPath (dotBuckets[(size_t) b]);
    }
}

//==============================================================================
std::vector<LayerParameter> MirrorSpectrumLayer::getParameters() const
{
    return {
        makeParam ("bars", "柱数量", 16.0f, 120.0f, 48.0f),
        makeParam ("gap", "间隙", 0.0f, 0.8f, 0.25f),
        makeParam ("height", "高度", 0.1f, 1.0f, 0.7f),
        makeParam ("sens", "灵敏度", 0.2f, 3.0f, 1.0f),
        makeParam ("round", "圆角", 0.0f, 1.0f, 0.5f),
        makeParam ("peak", "峰值帽", 0.0f, 1.0f, 1.0f, true),
        makeParam ("below", "向下镜像", 0.0f, 1.0f, 0.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.55f)
    };
}

void MirrorSpectrumLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto barsPerSide = juce::jlimit (16, 120, (int) std::round (param ("bars", 48.0f)));
    const auto gap = juce::jlimit (0.0f, 0.8f, param ("gap", 0.25f));
    const auto heightScale = juce::jlimit (0.1f, 1.0f, param ("height", 0.7f));
    const auto sens = juce::jlimit (0.2f, 3.0f, param ("sens", 1.0f));
    const auto roundAmount = juce::jlimit (0.0f, 1.0f, param ("round", 0.5f));
    const auto showPeak = param ("peak", 1.0f) > 0.5f;
    const auto showBelow = param ("below", 0.0f) > 0.5f;
    const auto centreX = w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f));
    const auto centreY = h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.55f));

    if ((int) peaks.size() != barsPerSide)
        peaks.assign ((size_t) barsPerSide, 0.0f);

    const auto sideWidth = w * 0.42f;
    const auto slotWidth = sideWidth / (float) barsPerSide;
    const auto barWidth = juce::jmax (1.0f, slotWidth * (1.0f - gap));
    const auto maxHeight = h * 0.4f * heightScale;
    const auto corner = juce::jmin (barWidth * 0.5f, 8.0f) * roundAmount;

    juce::Path barsPath;
    juce::Path peaksPath;

    for (int i = 0; i < barsPerSide; ++i)
    {
        // 只取频谱左半段，然后镜像到右半，保证严格对称
        const auto position = ((float) i + 0.5f) / (float) barsPerSide * 0.5f;
        const auto raw = sampleSpectrum (frame->spectrum, position);
        const auto value = std::pow (juce::jlimit (0.0f, 1.0f, raw * sens), 1.1f);
        const auto barHeight = juce::jmax (1.0f, value * maxHeight);

        // 从中心向外辐射
        const auto offset = slotWidth * (float) i + slotWidth * 0.5f;
        const auto leftBarX = centreX - offset - barWidth * 0.5f;
        const auto rightBarX = centreX + offset - barWidth * 0.5f;
        const auto topY = centreY - barHeight;

        barsPath.addRoundedRectangle (leftBarX, topY, barWidth, barHeight, corner);
        barsPath.addRoundedRectangle (rightBarX, topY, barWidth, barHeight, corner);

        if (showBelow)
        {
            barsPath.addRoundedRectangle (leftBarX, centreY, barWidth, barHeight, corner);
            barsPath.addRoundedRectangle (rightBarX, centreY, barWidth, barHeight, corner);
        }

        peaks[(size_t) i] = juce::jmax (value, peaks[(size_t) i] - context.deltaSeconds * 0.4f);
        const auto peakY = centreY - peaks[(size_t) i] * maxHeight - 1.5f;

        if (showPeak)
        {
            peaksPath.addRoundedRectangle (leftBarX, peakY, barWidth, 2.0f, 1.0f);
            peaksPath.addRoundedRectangle (rightBarX, peakY, barWidth, 2.0f, 1.0f);

            if (showBelow)
            {
                const auto belowPeakY = centreY + peaks[(size_t) i] * maxHeight + 1.5f - 2.0f;
                peaksPath.addRoundedRectangle (leftBarX, belowPeakY, barWidth, 2.0f, 1.0f);
                peaksPath.addRoundedRectangle (rightBarX, belowPeakY, barWidth, 2.0f, 1.0f);
            }
        }
    }

    // 中心装饰环
    const auto pulse = 1.0f + frame->bass * 0.35f;
    const auto ringRadius = juce::jmin (w, h) * 0.035f * pulse;
    g.setColour (colour.withAlpha (0.18f));
    g.drawEllipse (centreX - ringRadius, centreY - ringRadius,
                   ringRadius * 2.0f, ringRadius * 2.0f, 1.2f);

    // 柱体：开启渐变时从中心向两侧（内→外）在两色之间插值
    if (isGradientEnabled())
    {
        const auto halfWidth = sideWidth;
        juce::ColourGradient leftGradient (colourAt (0.0f).withAlpha (0.7f), centreX, centreY,
                                           colourAt (1.0f).withAlpha (0.7f), centreX - halfWidth, centreY, false);
        g.setGradientFill (leftGradient);
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<int> (0, 0, (int) centreX, (int) h));
        g.fillPath (barsPath);
        g.restoreState();

        juce::ColourGradient rightGradient (colourAt (1.0f).withAlpha (0.7f), centreX, centreY,
                                            colourAt (0.0f).withAlpha (0.7f), centreX + halfWidth, centreY, false);
        g.setGradientFill (rightGradient);
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<int> ((int) centreX, 0, (int) (w - centreX), (int) h));
        g.fillPath (barsPath);
        g.restoreState();
    }
    else
    {
        g.setColour (colour.withAlpha (0.7f));
        g.fillPath (barsPath);
    }

    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.fillPath (peaksPath);
}

//==============================================================================
// #1 频谱瀑布：把 spectrum 滚动堆叠为 spectrogram
//==============================================================================
std::vector<LayerParameter> SpectrogramWaterfallLayer::getParameters() const
{
    return {
        makeParam ("gain", "增益", 0.5f, 3.0f, 1.2f),
        makeParam ("fade", "拖尾衰减", 0.8f, 0.995f, 0.96f),
        makeParam ("width", "区域宽度", 0.3f, 1.0f, 0.92f),
        makeParam ("height", "区域高度", 0.15f, 0.8f, 0.42f),
        makeParam ("scroll", "滚动速度", 0.2f, 3.0f, 1.0f),
        makeParam ("bright", "高光混合", 0.0f, 1.0f, 0.7f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.72f)
    };
}

void SpectrogramWaterfallLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto gain = param ("gain", 1.2f);
    const auto fade = param ("fade", 0.96f);
    const auto widthAmount = juce::jlimit (0.3f, 1.0f, param ("width", 0.92f));
    const auto heightAmount = juce::jlimit (0.15f, 0.8f, param ("height", 0.42f));
    const auto scroll = juce::jlimit (0.2f, 3.0f, param ("scroll", 1.0f));
    const auto bright = juce::jlimit (0.0f, 1.0f, param ("bright", 0.7f));
    const auto posY = juce::jlimit (0.0f, 1.0f, param ("posY", 0.72f));

    if (history.empty())
        history.assign ((size_t) historyRows * historyCols, 0.0f);

    // 以 dt 节流插入新行（基准 30fps，可被滚动速度倍数调制）
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);
    lastInserted += dt;

    if (lastInserted >= 1.0f / (30.0f * scroll))
    {
        lastInserted = 0.0f;
        historyPos = (historyPos + 1) % historyRows;

        auto* row = history.data() + (size_t) historyPos * historyCols;

        for (int c = 0; c < historyCols; ++c)
        {
            const auto t = (float) c / (float) (historyCols - 1);
            row[c] = juce::jlimit (0.0f, 1.0f, sampleSpectrum (frame->spectrum, t) * gain);
        }
    }

    // 衰减整屏历史（视觉拖尾）
    for (auto& v : history)
        v *= fade;

    // 瀑布区：宽度/高度/垂直位置均可调
    const auto areaW = w * widthAmount;
    const auto areaH = h * heightAmount;
    const auto left = (w - areaW) * 0.5f;
    const auto bottomY = h * posY;
    const auto topY = bottomY - areaH;

    const auto cellW = areaW / (float) historyCols;
    const auto cellH = areaH / (float) historyRows;

    juce::Image buffer (juce::Image::ARGB, juce::jmax (2, (int) areaW), juce::jmax (2, (int) areaH), true);
    juce::Graphics bg (buffer);
    bg.fillAll (juce::Colours::transparentBlack);

    for (int row = 0; row < historyRows; ++row)
    {
        // 从最新一行开始向上堆叠
        const auto logicalRow = (historyPos - row + historyRows) % historyRows;
        const auto* src = history.data() + (size_t) logicalRow * historyCols;
        const auto y = (float) row * cellH;

        for (int c = 0; c < historyCols; ++c)
        {
            const auto v = src[c];

            if (v < 0.02f)
                continue;

            // 水平基底色：开启渐变时沿左→右在两色之间插值
            const auto base = isGradientEnabled()
                                  ? colourAt ((float) c / (float) juce::jmax (1, historyCols - 1))
                                  : colour;
            // 颜色从暗蓝到亮色渐变
            const auto cellColour = base.interpolatedWith (juce::Colours::white, v * bright)
                                          .withAlpha (v * 0.85f);
            bg.setColour (cellColour);
            bg.fillRect ((float) c * cellW, y, cellW + 0.5f, cellH + 0.5f);
        }
    }

    g.drawImage (buffer, juce::Rectangle<float> (left, topY, areaW, areaH));
}

//==============================================================================
// #2 3D 频谱墙：柱状图加水平旋转与透视
//==============================================================================
std::vector<LayerParameter> SpectrumWall3DLayer::getParameters() const
{
    return {
        makeParam ("bars", "柱数量", 16.0f, 96.0f, 48.0f),
        makeParam ("rotSpeed", "旋转速度", -1.0f, 1.0f, 0.15f),
        makeParam ("tilt", "倾斜度", 0.0f, 1.0f, 0.45f),
        makeParam ("depth", "深度", 0.0f, 0.5f, 0.18f),
        makeParam ("height", "高度比例", 0.2f, 1.0f, 0.55f),
        makeParam ("width", "墙体宽度", 0.3f, 1.0f, 0.7f),
        makeParam ("barW", "柱宽比例", 0.2f, 1.0f, 0.75f),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.75f)
    };
}

void SpectrumWall3DLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto bars = juce::jlimit (16, 96, (int) std::round (param ("bars", 48.0f)));
    const auto rotSpeed = param ("rotSpeed", 0.15f);
    const auto tilt = juce::jlimit (0.0f, 1.0f, param ("tilt", 0.45f));
    const auto depth = juce::jlimit (0.0f, 0.5f, param ("depth", 0.18f));
    const auto heightAmount = juce::jlimit (0.2f, 1.0f, param ("height", 0.55f));
    const auto widthAmount = juce::jlimit (0.3f, 1.0f, param ("width", 0.7f));
    const auto barWAmount = juce::jlimit (0.2f, 1.0f, param ("barW", 0.75f));
    const auto posX = juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f));
    const auto posY = juce::jlimit (0.0f, 1.0f, param ("posY", 0.75f));

    if ((int) peaks.size() != bars)
        peaks.assign ((size_t) bars, 0.0f);

    rotation += rotSpeed * context.deltaSeconds * 0.6f;

    const auto areaW = w * widthAmount;
    const auto centreX = w * posX;
    const auto baseY = h * posY;
    const auto maxHeight = h * heightAmount;

    const auto cosTilt = std::cos (tilt * juce::MathConstants<float>::halfPi);
    const auto barW = areaW / (float) bars;

    juce::Path barsPath;
    juce::Path glowPath;

    for (int i = 0; i < bars; ++i)
    {
        const auto phase = (float) i / (float) bars * juce::MathConstants<float>::twoPi + rotation;
        // 用 cos(phase) 模拟绕 Y 轴旋转后柱的水平投影宽度
        const auto proj = std::cos (phase);
        const auto depthOffset = std::sin (phase) * depth * areaW;

        const auto raw = sampleSpectrum (frame->spectrum, ((float) i + 0.5f) / (float) bars);
        const auto value = std::pow (juce::jlimit (0.0f, 1.0f, raw), 1.1f);

        peaks[(size_t) i] = juce::jmax (value, peaks[(size_t) i] - context.deltaSeconds * 0.5f);
        const auto v = peaks[(size_t) i];

        const auto barHeight = juce::jmax (2.0f, v * maxHeight);
        const auto x = centreX - areaW * 0.5f + barW * (float) i + depthOffset;
        const auto yScale = 1.0f - (1.0f - cosTilt) * 0.5f;
        const auto barWidth = juce::jmax (1.0f, barW * barWAmount * (0.4f + 0.6f * std::abs (proj)));

        juce::Rectangle<float> bar (x, baseY - barHeight * yScale, barWidth, barHeight * yScale);
        barsPath.addRoundedRectangle (bar, 2.0f);
        glowPath.addRoundedRectangle (bar.expanded (3.0f, 2.0f), 4.0f);
    }

    g.setColour (colour.withAlpha (0.10f));
    g.fillPath (glowPath);

    // 远侧偏暗、近侧偏亮，营造深度感；开启渐变时沿水平左→右插值
    if (isGradientEnabled())
    {
        juce::ColourGradient barGradient (colourAt (0.0f).brighter (0.15f).withAlpha (0.85f),
                                          centreX - areaW * 0.5f, baseY,
                                          colourAt (1.0f).brighter (0.15f).withAlpha (0.85f),
                                          centreX + areaW * 0.5f, baseY, false);
        g.setGradientFill (barGradient);
    }
    else
    {
        g.setColour (colour.brighter (0.15f).withAlpha (0.85f));
    }
    g.fillPath (barsPath);
}

//==============================================================================
// #3 低音脉冲波纹：bass 越过阈值触发一圈同心水波
//==============================================================================
std::vector<LayerParameter> BassPulseRippleLayer::getParameters() const
{
    return {
        makeParam ("threshold", "触发阈值", 0.1f, 0.6f, 0.28f),
        makeParam ("speed", "扩散速度", 0.5f, 3.0f, 1.4f),
        makeParam ("life", "存活时间", 0.5f, 3.0f, 1.6f),
        makeParam ("interval", "触发间隔", 0.05f, 1.0f, 0.25f),
        makeParam ("maxRadius", "最大半径", 0.2f, 0.9f, 0.55f),
        makeParam ("thickness", "线宽", 1.0f, 6.0f, 2.0f),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.5f)
    };
}

void BassPulseRippleLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto centre = juce::Point<float> (w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f)),
                                            h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.5f)));
    const auto threshold = juce::jlimit (0.1f, 0.6f, param ("threshold", 0.28f));
    const auto speed = param ("speed", 1.4f);
    const auto life = param ("life", 1.6f);
    const auto interval = juce::jlimit (0.05f, 1.0f, param ("interval", 0.25f));
    const auto maxRadiusAmount = juce::jlimit (0.2f, 0.9f, param ("maxRadius", 0.55f));
    const auto thickness = juce::jlimit (1.0f, 6.0f, param ("thickness", 2.0f));

    const auto now = (float) context.timeSeconds;
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);

    // 平滑 bass 用于判断突增
    smoothedBass += (frame->bass - smoothedBass) * juce::jmin (1.0f, dt * 6.0f);
    const auto transient = frame->bass - smoothedBass;

    if (transient > 0.05f && frame->bass > threshold && (now - lastTrigger) > interval)
    {
        Ripple r;
        r.born = now;
        r.strength = juce::jlimit (0.3f, 1.0f, frame->bass);
        ripples.push_back (r);
        lastTrigger = now;
    }

    // 清理过期
    for (auto it = ripples.begin(); it != ripples.end(); )
    {
        if (now - it->born > life)
            it = ripples.erase (it);
        else
            ++it;
    }

    const auto maxRadius = juce::jmin (w, h) * maxRadiusAmount;

    for (const auto& r : ripples)
    {
        const auto age = now - r.born;
        const auto t = age / life;
        const auto radius = age * speed * maxRadius;
        const auto alpha = (1.0f - t) * r.strength * 0.6f;

        g.setColour (colour.withAlpha (alpha));
        g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, thickness);

        g.setColour (colour.withAlpha (alpha * 0.5f));
        g.drawEllipse (centre.x - radius * 0.85f, centre.y - radius * 0.85f,
                       radius * 1.7f, radius * 1.7f, juce::jmax (0.8f, thickness * 0.6f));
    }

    // 中心常驻脉冲环
    const auto pulse = 1.0f + frame->bass * 0.4f;
    const auto baseRadius = juce::jmin (w, h) * 0.04f * pulse;
    g.setColour (colour.withAlpha (0.3f));
    g.drawEllipse (centre.x - baseRadius, centre.y - baseRadius,
                   baseRadius * 2.0f, baseRadius * 2.0f, juce::jmax (1.0f, thickness * 0.75f));
}

//==============================================================================
// #4 几何网格形变：全屏网格顶点由频谱驱动
//==============================================================================
std::vector<LayerParameter> MeshGridLayer::getParameters() const
{
    return {
        makeParam ("cols", "横向格数", 8.0f, 40.0f, 22.0f),
        makeParam ("rows", "纵向格数", 6.0f, 24.0f, 12.0f),
        makeParam ("amplitude", "起伏幅度", 0.05f, 0.4f, 0.18f),
        makeParam ("thickness", "线宽", 0.5f, 3.0f, 1.2f),
        makeParam ("sens", "灵敏度", 0.2f, 3.0f, 1.0f),
        makeParam ("warp", "横向扭曲", 0.0f, 1.0f, 0.0f),
        makeParam ("dots", "节点光点", 0.0f, 1.0f, 1.0f, true)
    };
}

void MeshGridLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto cols = juce::jlimit (8, 40, (int) std::round (param ("cols", 22.0f)));
    const auto rows = juce::jlimit (6, 24, (int) std::round (param ("rows", 12.0f)));
    const auto amplitude = juce::jlimit (0.05f, 0.4f, param ("amplitude", 0.18f));
    const auto thickness = juce::jlimit (0.5f, 3.0f, param ("thickness", 1.2f));
    const auto sens = juce::jlimit (0.2f, 3.0f, param ("sens", 1.0f));
    const auto warp = juce::jlimit (0.0f, 1.0f, param ("warp", 0.0f));
    const auto showDots = param ("dots", 1.0f) > 0.5f;

    // 计算每个网格点的起伏值（双线性插值 spectrum）
    std::vector<float> offsets ((size_t) (cols + 1) * (rows + 1), 0.0f);

    for (int r = 0; r <= rows; ++r)
    {
        for (int c = 0; c <= cols; ++c)
        {
            const auto t = (float) c / (float) cols;
            const auto spec = juce::jlimit (0.0f, 1.0f, sampleSpectrum (frame->spectrum, t) * sens);
            // 垂直越靠中间起伏越大
            const auto verticalFactor = 1.0f - std::abs ((float) r / (float) rows - 0.5f) * 1.2f;
            offsets[(size_t) (r * (cols + 1) + c)] = spec * verticalFactor;
        }
    }

    juce::Path gridPath;

    const auto cellW = w / (float) cols;
    const auto cellH = h / (float) rows;
    const auto time = (float) context.timeSeconds;

    auto pointAt = [&] (int c, int r) -> juce::Point<float>
    {
        const auto offset = offsets[(size_t) (r * (cols + 1) + c)];
        const auto sway = warp > 0.0f
            ? std::sin ((float) r * 1.1f + (float) c * 0.45f + time * 0.9f) * warp * cellW * 0.6f
            : 0.0f;
        return juce::Point<float> (cellW * (float) c + sway,
                                   cellH * (float) r - offset * amplitude * h);
    };

    for (int r = 0; r < rows; ++r)
    {
        for (int c = 0; c < cols; ++c)
        {
            const auto p0 = pointAt (c, r);
            const auto p1 = pointAt (c + 1, r);
            const auto p2 = pointAt (c, r + 1);
            const auto p3 = pointAt (c + 1, r + 1);

            gridPath.startNewSubPath (p0);
            gridPath.lineTo (p1);
            gridPath.lineTo (p3);
            gridPath.lineTo (p2);
            gridPath.closeSubPath();
        }
    }

    // 线条颜色随频谱起伏：高振幅处偏亮
    const auto alphaBase = 0.25f + frame->level * 0.4f;
    g.setColour (colour.withAlpha (alphaBase));
    g.strokePath (gridPath, juce::PathStrokeType (thickness));

    if (! showDots)
        return;

    // 节点光点
    juce::Path dots;

    for (int r = 0; r <= rows; ++r)
    {
        for (int c = 0; c <= cols; ++c)
        {
            const auto pt = pointAt (c, r);
            const auto spec = offsets[(size_t) (r * (cols + 1) + c)];
            const auto radius = 1.0f + spec * 3.0f;
            dots.addEllipse (pt.x - radius, pt.y - radius, radius * 2.0f, radius * 2.0f);
        }
    }

    g.setColour (juce::Colours::white.withAlpha (0.35f + frame->level * 0.3f));
    g.fillPath (dots);
}

//==============================================================================
// #5 粒子云频谱：粒子汇聚成频谱外形，鼓点时散开
//==============================================================================
std::vector<LayerParameter> ParticleCloudSpectrumLayer::getParameters() const
{
    return {
        makeParam ("count", "粒子数量", 50.0f, 400.0f, 180.0f),
        makeParam ("size", "基础大小", 1.0f, 6.0f, 2.6f),
        makeParam ("spring", "回弹力度", 0.01f, 0.3f, 0.08f),
        makeParam ("explode", "爆炸强度", 0.0f, 2.0f, 0.9f),
        makeRange ("speedRange", "速度区间", 0.2f, 3.0f, 0.5f, 1.5f),
        makeRange ("sizeRange", "大小区间", 0.2f, 2.5f, 0.6f, 1.4f),
        makeParam ("colourRand", "颜色随机", 0.0f, 1.0f, 0.4f),
        makeParam ("damp", "阻尼", 0.6f, 0.99f, 0.86f),
        makeParam ("spread", "散布高度", 0.0f, 0.25f, 0.06f),
        makeParam ("posY", "基线位置", 0.3f, 0.95f, 0.85f)
    };
}

void ParticleCloudSpectrumLayer::ensureParticles (int count)
{
    if ((int) particles.size() == count)
        return;

    particles.clear();
    particles.reserve ((size_t) count);

    for (int i = 0; i < count; ++i)
    {
        CloudParticle p;
        p.homeX = (float) i / (float) count;
        p.homeY = 0.8f;
        p.x = p.homeX;
        p.y = p.homeY;
        p.jitterSize = random.nextFloat();
        p.jitterSpeed = random.nextFloat();
        p.jitterColour = random.nextFloat();
        p.jitterSpread = random.nextFloat();
        particles.push_back (p);
    }

    lastCount = count;
}

void ParticleCloudSpectrumLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto colour2 = getColour2();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto count = juce::jlimit (50, 400, (int) std::round (param ("count", 180.0f)));
    const auto baseSize = juce::jlimit (1.0f, 6.0f, param ("size", 2.6f));
    const auto spring = juce::jlimit (0.01f, 0.3f, param ("spring", 0.08f));
    const auto explodeAmount = juce::jlimit (0.0f, 2.0f, param ("explode", 0.9f));
    const auto speedRange = paramRange ("speedRange", 0.5f, 1.5f);
    const auto sizeRange = paramRange ("sizeRange", 0.6f, 1.4f);
    const auto colourRand = juce::jlimit (0.0f, 1.0f, param ("colourRand", 0.4f));
    const auto damp = juce::jlimit (0.6f, 0.99f, param ("damp", 0.86f));
    const auto spread = juce::jlimit (0.0f, 0.25f, param ("spread", 0.06f));
    const auto baseY = juce::jlimit (0.3f, 0.95f, param ("posY", 0.85f));

    ensureParticles (count);

    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);

    // 鼓点检测 → 触发爆炸
    smoothedBass += (frame->bass - smoothedBass) * juce::jmin (1.0f, dt * 5.0f);
    const auto transient = frame->bass - smoothedBass;

    if (transient > 0.06f && frame->bass > 0.25f)
    {
        explosion = juce::jlimit (0.0f, 1.5f, explosion + explodeAmount * 0.5f);

        for (auto& p : particles)
        {
            const auto angle = random.nextFloat() * juce::MathConstants<float>::twoPi;
            const auto speed = 0.5f * explodeAmount;
            p.vx += std::cos (angle) * speed;
            p.vy += std::sin (angle) * speed - 0.2f;
        }
    }

    explosion *= std::pow (0.05f, dt); // 快速衰减

    std::array<juce::Path, colourBucketCount> dotBuckets;
    std::array<juce::Path, colourBucketCount> glowBuckets;
    std::array<float, colourBucketCount> bucketT {};
    std::array<bool, colourBucketCount> bucketUsed {};

    for (auto& p : particles)
    {
        // 目标位置：homeX 对应的频谱高度，叠加个体散布
        const auto spec = sampleSpectrum (frame->spectrum, p.homeX);
        const auto targetY = baseY - spec * 0.5f + (p.jitterSpread * 2.0f - 1.0f) * spread;

        // 弹簧力拉向目标
        p.vx += (p.homeX - p.x) * spring;
        p.vy += (targetY - p.y) * spring;

        // 阻尼
        p.vx *= damp;
        p.vy *= damp;

        const auto speedFactor = speedRange.first + (speedRange.second - speedRange.first) * p.jitterSpeed;
        p.x += p.vx * dt * 3.0f * speedFactor;
        p.y += p.vy * dt * 3.0f * speedFactor;

        // 限制在画布内
        p.x = juce::jlimit (0.0f, 1.0f, p.x);
        p.y = juce::jlimit (0.0f, 1.0f, p.y);

        const auto sizeFactor = sizeRange.first + (sizeRange.second - sizeRange.first) * p.jitterSize;
        const auto radius = baseSize * sizeFactor * (1.0f + spec * 0.5f);
        const auto t = isGradientEnabled() ? p.x : juce::jlimit (0.0f, 1.0f, p.jitterColour * colourRand);
        const auto bucket = colourBucketFor (t);

        dotBuckets[(size_t) bucket].addEllipse (p.x * w - radius, p.y * h - radius,
                                                radius * 2.0f, radius * 2.0f);
        glowBuckets[(size_t) bucket].addEllipse (p.x * w - radius * 2.2f, p.y * h - radius * 2.2f,
                                                 radius * 4.4f, radius * 4.4f);

        if (! bucketUsed[(size_t) bucket])
        {
            bucketUsed[(size_t) bucket] = true;
            bucketT[(size_t) bucket] = t;
        }
    }

    for (int b = 0; b < colourBucketCount; ++b)
    {
        if (! bucketUsed[(size_t) b])
            continue;

        const auto bucketColour = isGradientEnabled() ? colourAt (bucketT[(size_t) b])
                                                      : mix (colour, colour2, bucketT[(size_t) b]);

        g.setColour (bucketColour.withAlpha (0.85f));
        g.fillPath (dotBuckets[(size_t) b]);
        g.setColour (bucketColour.withAlpha (0.12f));
        g.fillPath (glowBuckets[(size_t) b]);
    }
}

//==============================================================================
// 示波器利萨茹：波形采样两两配对 (x = w[i], y = w[i+phase]) 组成 XY 轨迹
//==============================================================================
std::vector<LayerParameter> LissajousScopeLayer::getParameters() const
{
    return {
        makeParam ("length", "轨迹长度", 128.0f, 1024.0f, 512.0f),
        makeParam ("phase", "相位偏移", 1.0f, 256.0f, 24.0f),
        makeParam ("zoom", "缩放", 0.2f, 1.0f, 0.72f),
        makeParam ("thickness", "线宽", 1.0f, 6.0f, 2.2f),
        makeParam ("spin", "旋转速度", -1.0f, 1.0f, 0.08f),
        makeParam ("autoGain", "自动增益", 0.0f, 1.0f, 1.0f, true),
        makeParam ("amp", "手动幅度", 0.2f, 3.0f, 1.0f),
        makeParam ("grid", "显示网格", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.5f)
    };
}

void LissajousScopeLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || frame->waveform.size() < 32
        || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto centre = juce::Point<float> (w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f)),
                                            h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.5f)));

    const auto& samples = frame->waveform;
    const auto n = (int) samples.size();
    const auto count = juce::jlimit (64, juce::jmin (1024, n), (int) std::round (param ("length", 512.0f)));
    const auto phase = juce::jlimit (1, n - 1, (int) std::round (param ("phase", 24.0f)));
    const auto zoom = juce::jlimit (0.2f, 1.0f, param ("zoom", 0.72f));
    const auto thickness = juce::jlimit (1.0f, 6.0f, param ("thickness", 2.2f));
    const auto spin = juce::jlimit (-1.0f, 1.0f, param ("spin", 0.08f));
    const auto autoGainOn = param ("autoGain", 1.0f) > 0.5f;
    const auto manualAmp = juce::jlimit (0.2f, 3.0f, param ("amp", 1.0f));
    const auto showGrid = param ("grid", 1.0f) > 0.5f;
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);

    rotation += spin * dt * 0.4f;

    // 自动增益：让轨迹始终充满画幅，弱信号也能撑开
    float maxAbs = 0.05f;

    for (int i = 0; i < n; ++i)
        maxAbs = juce::jmax (maxAbs, std::abs (samples[(size_t) i]));

    const auto targetGain = 0.9f / maxAbs;
    smoothedGain += (targetGain - smoothedGain) * juce::jmin (1.0f, dt * 4.0f);

    const auto gainAmount = autoGainOn ? juce::jlimit (0.5f, 4.0f, smoothedGain) : manualAmp;
    const auto scale = juce::jmin (w, h) * 0.46f * zoom * gainAmount
                         * (1.0f + frame->bass * 0.05f);

    // 暗淡的示波器网格
    if (showGrid)
    {
        g.setColour (colour.withAlpha (0.07f));
        g.drawLine (centre.x - scale, centre.y, centre.x + scale, centre.y);
        g.drawLine (centre.x, centre.y - scale, centre.x, centre.y + scale);
        g.drawEllipse (centre.x - scale * 0.72f, centre.y - scale * 0.72f,
                       scale * 1.44f, scale * 1.44f, 1.0f);
    }

    // 采样配对成 XY 轨迹
    const auto step = juce::jmax (1, n / count);
    const auto cosR = std::cos (rotation);
    const auto sinR = std::sin (rotation);

    std::vector<juce::Point<float>> points;
    points.reserve ((size_t) count);

    for (int i = 0; i < count; ++i)
    {
        const auto index = (i * step) % n;
        const auto xRaw = samples[(size_t) index];
        const auto yRaw = samples[(size_t) ((index + phase) % n)];

        points.push_back ({ centre.x + (xRaw * cosR - yRaw * sinR) * scale,
                            centre.y + (xRaw * sinR + yRaw * cosR) * scale });
    }

    juce::Path fullPath;
    fullPath.startNewSubPath (points.front());

    for (size_t i = 1; i < points.size(); ++i)
        fullPath.lineTo (points[i]);

    if (isGradientEnabled())
    {
        const auto left = centre.x - scale;
        const auto gradRight = centre.x + scale;

        juce::ColourGradient glowOuter (colourAt (0.0f).withAlpha (0.07f), left, centre.y,
                                        colourAt (1.0f).withAlpha (0.07f), gradRight, centre.y, false);
        g.setGradientFill (glowOuter);
        g.strokePath (fullPath, roundedStroke (thickness, 5.0f));

        juce::ColourGradient glowInner (colourAt (0.0f).withAlpha (0.16f), left, centre.y,
                                        colourAt (1.0f).withAlpha (0.16f), gradRight, centre.y, false);
        g.setGradientFill (glowInner);
        g.strokePath (fullPath, roundedStroke (thickness, 2.4f));

        juce::ColourGradient core (colourAt (0.0f), left, centre.y,
                                   colourAt (1.0f), gradRight, centre.y, false);
        g.setGradientFill (core);
        g.strokePath (fullPath, roundedStroke (thickness));
    }
    else
    {
        g.setColour (colour.withAlpha (0.09f));
        g.strokePath (fullPath, roundedStroke (thickness, 5.0f));
        g.setColour (colour.withAlpha (0.20f));
        g.strokePath (fullPath, roundedStroke (thickness, 2.4f));

        // 分段褪色：尾段像荧光屏余晖一样渐隐
        constexpr int chunks = 8;
        const auto perChunk = juce::jmax (2, (int) points.size() / chunks);

        for (int c = 0; c < chunks; ++c)
        {
            const auto begin = juce::jmin ((int) points.size() - 1, c * perChunk);
            const auto end = juce::jmin ((int) points.size() - 1, (c + 1) * perChunk);

            if (end - begin < 1)
                continue;

            const auto alpha = 0.16f + 0.84f * std::pow ((float) c / (float) (chunks - 1), 1.4f);

            juce::Path chunkPath;
            chunkPath.startNewSubPath (points[(size_t) begin]);

            for (int i = begin + 1; i <= end; ++i)
                chunkPath.lineTo (points[(size_t) i]);

            g.setColour (colour.withAlpha (alpha));
            g.strokePath (chunkPath, roundedStroke (thickness));
        }
    }
}

//==============================================================================
// 频谱山脉：历史频谱轮廓层叠成山脉，向观众方向滚动
//==============================================================================
std::vector<LayerParameter> SpectrumMountainsLayer::getParameters() const
{
    return {
        makeParam ("rows", "山脉层数", 6.0f, 28.0f, 16.0f),
        makeParam ("height", "起伏幅度", 0.1f, 1.0f, 0.5f),
        makeParam ("roll", "滚动速度", 0.1f, 3.0f, 0.9f),
        makeParam ("width", "山体宽度", 0.4f, 1.0f, 0.94f),
        makeParam ("persp", "透视收窄", 0.0f, 1.0f, 0.28f),
        makeParam ("sens", "灵敏度", 0.3f, 2.0f, 1.0f),
        makeParam ("fill", "山体填充", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "基线位置", 0.3f, 1.0f, 0.88f)
    };
}

void SpectrumMountainsLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || frame->spectrum.empty() || context.width <= 0 || context.height <= 0)
        return;

    const auto& theme = context.theme != nullptr ? *context.theme : fallbackTheme();
    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto rows = juce::jlimit (6, 28, (int) std::round (param ("rows", 16.0f)));
    const auto heightScale = juce::jlimit (0.1f, 1.0f, param ("height", 0.5f));
    const auto roll = juce::jlimit (0.1f, 3.0f, param ("roll", 0.9f));
    const auto widthAmount = juce::jlimit (0.4f, 1.0f, param ("width", 0.94f));
    const auto persp = juce::jlimit (0.0f, 1.0f, param ("persp", 0.28f));
    const auto sens = juce::jlimit (0.3f, 2.0f, param ("sens", 1.0f));
    const auto doFill = param ("fill", 1.0f) > 0.5f;
    const auto posX = juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f));
    const auto posY = juce::jlimit (0.0f, 1.0f, param ("posY", 0.88f));

    if (history.empty())
        history.assign ((size_t) historyRows * historyCols, 0.0f);

    // 按滚动速度节流写入历史频谱
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);
    const auto interval = 1.0f / (14.0f * roll);
    insertTimer += dt;

    while (insertTimer >= interval)
    {
        insertTimer -= interval;
        historyPos = (historyPos + 1) % historyRows;

        auto* row = history.data() + (size_t) historyPos * historyCols;

        for (int c = 0; c < historyCols; ++c)
        {
            const auto raw = sampleSpectrum (frame->spectrum, (float) c / (float) (historyCols - 1));
            row[c] = std::pow (juce::jlimit (0.0f, 1.0f, raw * sens), 1.5f);
        }
    }

    const auto baseY = h * posY;
    const auto areaW = w * widthAmount;
    const auto areaH = juce::jmax (h * 0.2f, baseY - h * 0.06f);
    const auto dy = areaH / (float) rows;
    const auto amp = dy * 4.4f * heightScale;
    const auto fillColour = theme.backgroundBottom.interpolatedWith (juce::Colours::black, 0.55f).withAlpha (0.92f);

    for (int r = 0; r < rows; ++r)
    {
        const auto recency = (float) r / (float) juce::jmax (1, rows - 1);
        const auto logicalRow = (historyPos - (rows - 1 - r) + historyRows) % historyRows;
        const auto* src = history.data() + (size_t) logicalRow * historyCols;

        const auto rowWidth = areaW * ((1.0f - persp) + persp * recency);
        const auto rowLeft = w * posX - rowWidth * 0.5f;
        const auto baselineY = baseY - (float) (rows - 1 - r) * dy;

        juce::Path ridge;
        juce::Path fill;

        for (int c = 0; c < historyCols; ++c)
        {
            const auto x = rowLeft + rowWidth * (float) c / (float) (historyCols - 1);
            const auto y = baselineY - src[c] * amp;

            if (c == 0)
            {
                ridge.startNewSubPath (x, y);
                fill.startNewSubPath (x, y);
            }
            else
            {
                ridge.lineTo (x, y);
                fill.lineTo (x, y);
            }
        }

        fill.lineTo (rowLeft + rowWidth, baselineY + dy);
        fill.lineTo (rowLeft, baselineY + dy);
        fill.closeSubPath();

        // 近处山脉的填充遮挡远处，形成层叠深度
        if (doFill)
        {
            g.setColour (fillColour);
            g.fillPath (fill);
        }

        const auto alpha = 0.22f + 0.7f * recency;

        if (isGradientEnabled())
        {
            juce::ColourGradient ridgeGradient (colourAt (0.0f).withAlpha (alpha), rowLeft, 0.0f,
                                                colourAt (1.0f).withAlpha (alpha), rowLeft + rowWidth, 0.0f, false);
            g.setGradientFill (ridgeGradient);
        }
        else
        {
            g.setColour (mix (colour, juce::Colours::white, recency * 0.3f).withAlpha (alpha));
        }

        g.strokePath (ridge, roundedStroke (0.9f + recency * 0.9f));
    }
}

//==============================================================================
// 万花筒：频谱花瓣按 N 向镜像旋转，形成曼陀罗
//==============================================================================
std::vector<LayerParameter> KaleidoscopeLayer::getParameters() const
{
    return {
        makeParam ("segments", "对称面数", 3.0f, 16.0f, 8.0f),
        makeParam ("radius", "基础半径", 0.1f, 0.55f, 0.34f),
        makeParam ("length", "花瓣长度", 0.05f, 0.4f, 0.2f),
        makeParam ("detail", "采样点数", 24.0f, 200.0f, 96.0f),
        makeParam ("spin", "旋转速度", -1.0f, 1.0f, 0.06f),
        makeParam ("thickness", "线宽", 0.5f, 4.0f, 1.4f),
        makeParam ("bass", "低音脉冲", 0.0f, 0.3f, 0.06f),
        makeParam ("wave", "边缘波动", 0.0f, 1.0f, 0.22f),
        makeParam ("inner", "内圈花瓣", 0.0f, 1.0f, 1.0f, true),
        makeParam ("core", "中心光核", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.5f)
    };
}

void KaleidoscopeLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || frame->spectrum.empty() || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto centre = juce::Point<float> (w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f)),
                                            h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.5f)));
    const auto minDimension = juce::jmin (w, h);

    const auto segments = juce::jlimit (3, 16, (int) std::round (param ("segments", 8.0f)));
    const auto detail = juce::jlimit (24, 200, (int) std::round (param ("detail", 96.0f)));
    const auto baseRadius = minDimension * juce::jlimit (0.1f, 0.55f, param ("radius", 0.34f));
    const auto petalLength = minDimension * juce::jlimit (0.05f, 0.4f, param ("length", 0.2f));
    const auto spin = juce::jlimit (-1.0f, 1.0f, param ("spin", 0.06f));
    const auto thickness = juce::jlimit (0.5f, 4.0f, param ("thickness", 1.4f));
    const auto bassPulse = juce::jlimit (0.0f, 0.3f, param ("bass", 0.06f));
    const auto waveAmount = juce::jlimit (0.0f, 1.0f, param ("wave", 0.22f));
    const auto innerOn = param ("inner", 1.0f) > 0.5f;
    const auto coreOn = param ("core", 1.0f) > 0.5f;
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);

    rotation += spin * dt * 0.5f;

    const auto pulse = 1.0f + frame->bass * bassPulse;
    const auto maxReach = (baseRadius + petalLength) * pulse * 0.88f;
    const auto aperture = juce::MathConstants<float>::pi / (float) segments * 0.92f;
    const auto t = (float) context.timeSeconds;

    // 单个花瓣：从中枢向外伸展，边缘随频谱起伏，形似火焰舌
    const auto edgeRadius = [&] (float u)
    {
        const auto spec = sampleSpectrum (frame->spectrum, 0.12f + 0.8f * u);
        return maxReach * (0.16f + 0.84f * u) * (0.68f + 0.42f * std::pow (spec, 0.85f));
    };

    const auto edgeHalfWidth = [&] (float u)
    {
        return aperture * std::pow (1.0f - u, 0.8f)
                 * (1.0f - waveAmount
                    + waveAmount * std::sin (u * 6.5f + t * 2.0f + 0.9f * std::sin (t * 0.7f)));
    };

    juce::Path petal;

    for (int j = 0; j <= detail; ++j)
    {
        const auto u = (float) j / (float) detail;
        const auto angle = -edgeHalfWidth (u);
        const auto radius = edgeRadius (u);
        const auto point = juce::Point<float> (centre.x + std::cos (angle) * radius,
                                               centre.y + std::sin (angle) * radius);

        if (j == 0)
            petal.startNewSubPath (point);
        else
            petal.lineTo (point);
    }

    for (int j = detail; j >= 0; --j)
    {
        const auto u = (float) j / (float) detail;
        const auto angle = edgeHalfWidth (u);
        const auto radius = edgeRadius (u);
        petal.lineTo (centre.x + std::cos (angle) * radius,
                      centre.y + std::sin (angle) * radius);
    }

    petal.closeSubPath();

    for (int k = 0; k < segments; ++k)
    {
        const auto angleBase = rotation + juce::MathConstants<float>::twoPi * (float) k / (float) segments;
        const auto col = isGradientEnabled() ? colourAt ((float) k / (float) segments) : colour;
        const auto outer = juce::AffineTransform::rotation (angleBase, centre.x, centre.y);

        g.setColour (col.withAlpha (0.07f));
        g.fillPath (petal, outer);

        g.setColour (col.withAlpha (0.08f));
        g.strokePath (petal, roundedStroke (thickness, 4.0f), outer);
        g.setColour (col.withAlpha (0.18f));
        g.strokePath (petal, roundedStroke (thickness, 2.2f), outer);
        g.setColour (col.withAlpha (0.85f));
        g.strokePath (petal, roundedStroke (thickness), outer);

        // 内圈小花瓣：缩小并错开半个扇区，补出层次
        if (innerOn)
        {
            const auto innerColour = mix (col, juce::Colours::white, 0.3f);
            const auto inner = juce::AffineTransform::scale (0.55f, 0.55f, centre.x, centre.y)
                                   .followedBy (juce::AffineTransform::rotation (angleBase + aperture,
                                                                                 centre.x, centre.y));

            g.setColour (innerColour.withAlpha (0.05f));
            g.fillPath (petal, inner);
            g.setColour (innerColour.withAlpha (0.30f));
            g.strokePath (petal, roundedStroke (thickness * 0.7f), inner);
        }
    }

    // 中心光核
    if (coreOn)
    {
        const auto coreRadius = minDimension * 0.014f * pulse;
        g.setColour (colour.withAlpha (0.12f));
        g.fillEllipse (centre.x - coreRadius * 2.6f, centre.y - coreRadius * 2.6f,
                       coreRadius * 5.2f, coreRadius * 5.2f);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillEllipse (centre.x - coreRadius, centre.y - coreRadius,
                       coreRadius * 2.0f, coreRadius * 2.0f);
    }
}

//==============================================================================
// 音频丝带：横贯屏幕的飘带，宽度随频谱包络起伏
//==============================================================================
std::vector<LayerParameter> AudioRibbonLayer::getParameters() const
{
    return {
        makeParam ("width", "丝带宽度", 0.02f, 0.3f, 0.1f),
        makeParam ("wave", "波浪幅度", 0.0f, 1.0f, 0.5f),
        makeParam ("speed", "流动速度", 0.0f, 3.0f, 1.0f),
        makeParam ("detail", "采样点数", 32.0f, 256.0f, 160.0f),
        makeParam ("sens", "灵敏度", 0.3f, 2.0f, 1.0f),
        makeParam ("taper", "两端收尖", 0.0f, 1.0f, 1.0f),
        makeParam ("strands", "内部丝线", 0.0f, 1.0f, 1.0f, true),
        makeParam ("head", "巡游光点", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posY", "垂直位置", 0.1f, 0.9f, 0.5f)
    };
}

void AudioRibbonLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || frame->spectrum.empty() || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;

    const auto detail = juce::jlimit (32, 256, (int) std::round (param ("detail", 160.0f)));
    const auto maxHalfWidth = h * juce::jlimit (0.02f, 0.3f, param ("width", 0.1f));
    const auto waveAmount = juce::jlimit (0.0f, 1.0f, param ("wave", 0.5f));
    const auto speed = juce::jlimit (0.0f, 3.0f, param ("speed", 1.0f));
    const auto sens = juce::jlimit (0.3f, 2.0f, param ("sens", 1.0f));
    const auto taperAmount = juce::jlimit (0.0f, 1.0f, param ("taper", 1.0f));
    const auto strandsOn = param ("strands", 1.0f) > 0.5f;
    const auto headOn = param ("head", 1.0f) > 0.5f;
    const auto centreY = h * juce::jlimit (0.1f, 0.9f, param ("posY", 0.5f));

    const auto t = (float) context.timeSeconds * speed;
    const auto margin = w * 0.03f;
    const auto span = w - margin * 2.0f;

    // 返回中点位置与该点的半宽（频谱包络 + 两端收尖）
    const auto edgeAt = [&] (float x01)
    {
        const auto sway = std::sin (x01 * 9.0f + t * 1.4f)
                            + 0.5f * std::sin (x01 * 17.0f - t * 0.9f + 1.7f);
        const auto y = centreY + sway * waveAmount * h * 0.05f;
        const auto spec = juce::jlimit (0.0f, 1.0f,
                                        sampleSpectrum (frame->spectrum, x01 * 0.85f) * sens);
        // sin(pi) 在 float 下可能是微小负数，pow 负数底数会得到 NaN，
        // NaN 顶点会污染 JUCE 填充边表，画出横贯全屏的杂线。
        const auto taperShape = std::pow (juce::jmax (0.0f, std::sin (juce::MathConstants<float>::pi * x01)), 0.65f);
        const auto taper = (1.0f - taperAmount) + taperAmount * taperShape;
        const auto halfWidth = maxHalfWidth * (0.28f + 0.72f * std::pow (spec, 0.9f))
                                 * taper * (0.85f + frame->level * 0.3f);
        return std::pair<juce::Point<float>, float> ({ margin + span * x01, y }, halfWidth);
    };

    std::vector<juce::Point<float>> topEdge, bottomEdge;
    topEdge.reserve ((size_t) detail + 1);
    bottomEdge.reserve ((size_t) detail + 1);

    for (int i = 0; i <= detail; ++i)
    {
        const auto [mid, halfWidth] = edgeAt ((float) i / (float) detail);
        topEdge.push_back ({ mid.x, mid.y - halfWidth });
        bottomEdge.push_back ({ mid.x, mid.y + halfWidth });
    }

    juce::Path body;
    body.startNewSubPath (topEdge.front());

    for (size_t i = 1; i < topEdge.size(); ++i)
        body.lineTo (topEdge[i]);

    for (size_t i = bottomEdge.size(); --i > 0; )
        body.lineTo (bottomEdge[i]);

    body.closeSubPath();

    if (isGradientEnabled())
    {
        juce::ColourGradient bodyGradient (colourAt (0.0f).withAlpha (0.42f), margin, centreY,
                                           colourAt (1.0f).withAlpha (0.34f), margin + span, centreY, false);
        g.setGradientFill (bodyGradient);
    }
    else
    {
        juce::ColourGradient bodyGradient (colour.withAlpha (0.45f), 0.0f, centreY - maxHalfWidth,
                                           colour.withAlpha (0.06f), 0.0f, centreY + maxHalfWidth, false);
        g.setGradientFill (bodyGradient);
    }

    g.fillPath (body);

    // 内部丝线，制造绸带褶皱感
    if (strandsOn)
    {
        for (const auto offset : { -0.34f, 0.30f })
        {
            juce::Path strand;

            for (int i = 0; i <= detail; ++i)
            {
                const auto& a = topEdge[(size_t) i];
                const auto& b = bottomEdge[(size_t) i];
                const auto y = a.y + (b.y - a.y) * (0.5f + offset * 0.5f);

                if (i == 0)
                    strand.startNewSubPath (a.x, y);
                else
                    strand.lineTo (a.x, y);
            }

            g.setColour (colour.withAlpha (0.22f));
            g.strokePath (strand, roundedStroke (0.9f));
        }
    }

    juce::Path topPath;
    topPath.startNewSubPath (topEdge.front());

    for (size_t i = 1; i < topEdge.size(); ++i)
        topPath.lineTo (topEdge[i]);

    juce::Path bottomPath;
    bottomPath.startNewSubPath (bottomEdge.front());

    for (size_t i = 1; i < bottomEdge.size(); ++i)
        bottomPath.lineTo (bottomEdge[i]);

    g.setColour (colour.withAlpha (0.25f));
    g.strokePath (bottomPath, roundedStroke (1.1f));

    if (isGradientEnabled())
    {
        juce::ColourGradient glowOuter (colourAt (0.0f).withAlpha (0.08f), margin, centreY,
                                        colourAt (1.0f).withAlpha (0.08f), margin + span, centreY, false);
        g.setGradientFill (glowOuter);
        g.strokePath (topPath, roundedStroke (1.7f, 5.0f));

        juce::ColourGradient glowInner (colourAt (0.0f).withAlpha (0.18f), margin, centreY,
                                        colourAt (1.0f).withAlpha (0.18f), margin + span, centreY, false);
        g.setGradientFill (glowInner);
        g.strokePath (topPath, roundedStroke (1.7f, 2.4f));

        juce::ColourGradient core (colourAt (0.0f), margin, centreY,
                                   colourAt (1.0f), margin + span, centreY, false);
        g.setGradientFill (core);
        g.strokePath (topPath, roundedStroke (1.7f));
    }
    else
    {
        strokeGlow (g, topPath, colour, 1.7f);
    }

    // 巡游光点：沿丝带流动的高光
    if (headOn)
    {
        const auto travel = juce::jlimit (0.03f, 0.97f, std::fmod (t * 0.18f, 1.0f));
        const auto [head, headHalf] = edgeAt (travel);
        const auto headRadius = juce::jmax (2.0f, headHalf * 0.6f);

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillEllipse (head.x - headRadius * 3.0f, head.y - headRadius * 3.0f,
                       headRadius * 6.0f, headRadius * 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.72f));
        g.fillEllipse (head.x - headRadius * 0.5f, head.y - headRadius * 0.5f,
                       headRadius, headRadius);
    }
}

//==============================================================================
// 声波星球：3D 线框球，表面被频谱顶起、随低音膨胀
//==============================================================================
std::vector<LayerParameter> SoundSphereLayer::getParameters() const
{
    return {
        makeParam ("rings", "纬线数量", 4.0f, 16.0f, 9.0f),
        makeParam ("points", "每圈点数", 24.0f, 96.0f, 56.0f),
        makeParam ("radius", "星球半径", 0.1f, 0.45f, 0.28f),
        makeParam ("spin", "旋转速度", -1.0f, 1.0f, 0.25f),
        makeParam ("react", "音频起伏", 0.0f, 1.0f, 0.55f),
        makeParam ("tilt", "倾斜角度", 0.0f, 1.0f, 0.27f),
        makeParam ("meridians", "经线数量", 0.0f, 24.0f, 8.0f),
        makeParam ("dots", "顶点圆点", 0.0f, 1.0f, 1.0f, true),
        makeParam ("atmo", "大气辉光", 0.0f, 1.0f, 1.0f, true),
        makeParam ("posX", "水平位置", 0.0f, 1.0f, 0.5f),
        makeParam ("posY", "垂直位置", 0.0f, 1.0f, 0.5f)
    };
}

void SoundSphereLayer::render (juce::Graphics& g, const VisualContext& context)
{
    const auto* frame = context.frame;

    if (frame == nullptr || frame->spectrum.empty() || context.width <= 0 || context.height <= 0)
        return;

    const auto colour = getColour();
    const auto w = (float) context.width;
    const auto h = (float) context.height;
    const auto centre = juce::Point<float> (w * juce::jlimit (0.0f, 1.0f, param ("posX", 0.5f)),
                                            h * juce::jlimit (0.0f, 1.0f, param ("posY", 0.5f)));
    const auto minDimension = juce::jmin (w, h);

    const auto rings = juce::jlimit (4, 16, (int) std::round (param ("rings", 9.0f)));
    const auto points = juce::jlimit (24, 96, (int) std::round (param ("points", 56.0f)));
    const auto radius = minDimension * juce::jlimit (0.1f, 0.45f, param ("radius", 0.28f));
    const auto spin = juce::jlimit (-1.0f, 1.0f, param ("spin", 0.25f));
    const auto react = juce::jlimit (0.0f, 1.0f, param ("react", 0.55f));
    const auto tiltAmount = juce::jlimit (0.0f, 1.0f, param ("tilt", 0.27f));
    const auto meridiansParam = (int) std::round (param ("meridians", 8.0f));
    const auto dotsOn = param ("dots", 1.0f) > 0.5f;
    const auto atmoOn = param ("atmo", 1.0f) > 0.5f;
    const auto dt = juce::jlimit (0.001f, 0.1f, context.deltaSeconds);

    rotation += spin * dt * 0.6f;

    const auto cosA = std::cos (rotation);
    const auto sinA = std::sin (rotation);
    const auto tilt = tiltAmount * juce::MathConstants<float>::halfPi;
    const auto cosTilt = std::cos (tilt);
    const auto sinTilt = std::sin (tilt);
    const auto dotScale = juce::jlimit (0.7f, 2.5f, minDimension / 720.0f);

    const auto sphereRadius = radius * (1.0f + frame->bass * 0.07f);

    // 大气辉光
    if (atmoOn)
    {
        const juce::ColourGradient atmosphere (colour.withAlpha (0.10f), centre.x, centre.y,
                                               colour.withAlpha (0.0f), centre.x + sphereRadius * 1.6f,
                                               centre.y, true);
        g.setGradientFill (atmosphere);
        g.fillEllipse (centre.x - sphereRadius * 1.6f, centre.y - sphereRadius * 1.6f,
                       sphereRadius * 3.2f, sphereRadius * 3.2f);
    }

    struct Projected
    {
        juce::Point<float> screen;
        float depth = 0.0f;
        float pulse = 0.0f;
    };

    const auto project = [&] (float theta, float phi)
    {
        const auto cosPhi = std::cos (phi);
        const auto ux = cosPhi * std::cos (theta);
        const auto uy = std::sin (phi);
        const auto uz = cosPhi * std::sin (theta);

        // 用 (theta, phi) 的平滑函数取频段，保证纬线/经线共享同一形变
        const auto band = juce::jlimit (0.0f, 1.0f,
                                        0.1f + 0.8f * (0.5f + 0.5f * std::sin (theta) * std::cos (phi * 1.9f)));
        const auto pulse = sampleSpectrum (frame->spectrum, band);
        // 极点附近收缩位移，避免极点处相邻点大幅错位形成乱线
        const auto poleFade = std::cos (phi);
        const auto displaced = sphereRadius * (1.0f + pulse * react * 0.35f * poleFade);

        const auto x1 = ux * cosA + uz * sinA;
        const auto z1 = -ux * sinA + uz * cosA;
        const auto y2 = uy * cosTilt - z1 * sinTilt;
        const auto z2 = uy * sinTilt + z1 * cosTilt;

        const auto perspective = displaced / (1.0f - 0.28f * z2);

        Projected result;
        result.screen = { centre.x + x1 * perspective, centre.y + y2 * perspective };
        result.depth = z2;
        result.pulse = pulse;
        return result;
    };

    // 按深度分三档（后/中/前），每档合成一个 Path 批量描边
    juce::Path ringPaths[3];
    juce::Path meridianPaths[3];
    juce::Path dotPaths[3];

    const auto bucketFor = [] (float depth)
    {
        return depth > 0.25f ? 2 : (depth < -0.25f ? 0 : 1);
    };

    std::vector<Projected> projected;
    projected.reserve ((size_t) juce::jmax (points, rings) + 2);

    for (int r = 0; r < rings; ++r)
    {
        const auto phi = -juce::MathConstants<float>::halfPi
                           + juce::MathConstants<float>::pi * ((float) r + 0.5f) / (float) rings;
        projected.clear();

        for (int j = 0; j < points; ++j)
            projected.push_back (project (juce::MathConstants<float>::twoPi * (float) j / (float) points, phi));

        for (int j = 0; j < points; ++j)
        {
            const auto& a = projected[(size_t) j];
            const auto& b = projected[(size_t) ((j + 1) % points)];
            auto& path = ringPaths[bucketFor ((a.depth + b.depth) * 0.5f)];
            path.startNewSubPath (a.screen);
            path.lineTo (b.screen);
        }

        if (dotsOn)
        {
            for (const auto& p : projected)
            {
                const auto dotRadius = (0.8f + p.pulse * 1.6f) * dotScale;
                dotPaths[bucketFor (p.depth)].addEllipse (p.screen.x - dotRadius, p.screen.y - dotRadius,
                                                          dotRadius * 2.0f, dotRadius * 2.0f);
            }
        }
    }

    // 经线弧（南北极半圈），0 表示自动取纬线数量的一半
    const auto meridians = meridiansParam <= 0 ? juce::jmax (4, rings / 2)
                                               : juce::jlimit (1, 24, meridiansParam);
    const auto meridianPoints = juce::jmax (24, points / 2);

    for (int m = 0; m < meridians; ++m)
    {
        const auto theta = juce::MathConstants<float>::pi * (float) m / (float) meridians;
        projected.clear();

        for (int j = 0; j <= meridianPoints; ++j)
        {
            const auto phi = -juce::MathConstants<float>::halfPi
                               + juce::MathConstants<float>::pi * ((float) j + 0.5f) / (float) (meridianPoints + 1);
            projected.push_back (project (theta, phi));
        }

        for (size_t j = 0; j + 1 < projected.size(); ++j)
        {
            const auto& a = projected[j];
            const auto& b = projected[j + 1];
            auto& path = meridianPaths[bucketFor ((a.depth + b.depth) * 0.5f)];
            path.startNewSubPath (a.screen);
            path.lineTo (b.screen);
        }
    }

    const auto bucketColour = [&] (int bucket)
    {
        return isGradientEnabled() ? colourAt (0.08f + 0.85f * (float) bucket / 2.0f) : colour;
    };

    const float ringAlphas[3] = { 0.14f, 0.36f, 0.8f };
    const float dotAlphas[3] = { 0.20f, 0.45f, 0.85f };
    const float lineWidths[3] = { 0.9f, 1.2f, 1.6f };

    for (int b = 0; b < 3; ++b)
    {
        const auto base = bucketColour (b);

        g.setColour (base.withAlpha (ringAlphas[b]));
        g.strokePath (ringPaths[b], roundedStroke (lineWidths[b]));

        g.setColour (base.withAlpha (ringAlphas[b] * 0.6f));
        g.strokePath (meridianPaths[b], roundedStroke (lineWidths[b] * 0.8f));

        g.setColour (mix (base, juce::Colours::white, b == 2 ? 0.45f : 0.15f).withAlpha (dotAlphas[b]));
        g.fillPath (dotPaths[b]);
    }
}

} // namespace ms
