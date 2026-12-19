#pragma once

#include <JuceHeader.h>

namespace ms
{

/**
 * 全局色彩映射：把 spectrum 数值映射到不同色带。
 * 供 VisualizerRenderer 在最后叠加层前调用。
 */
class ColorMapping
{
public:
    enum Mode
    {
        original = 0,   // 不映射
        cool,          // 蓝→青
        warm,          // 红→橙→黄
        rainbow,       // 色相循环
        neon,          // 紫→粉→青
        ocean          // 深绿→青→蓝
    };

    /** 把颜色基于映射模式与频率位置 t (0~1) 与亮度 level (0~1) 调整。 */
    static juce::Colour map (const juce::Colour& original, int mode, float t, float level)
    {
        if (mode == original || level <= 0.01f)
            return original;

        const auto brightness = juce::jlimit (0.4f, 1.4f, 0.6f + level * 0.7f);
        juce::Colour mapped;

        switch (mode)
        {
            case cool:
                mapped = juce::Colour::fromHSL (juce::jmap (t, 0.55f, 0.52f),
                                                 0.85f,
                                                 juce::jmap (level, 0.25f, 0.65f));
                break;

            case warm:
                mapped = juce::Colour::fromHSL (juce::jmap (t, 0.02f, 0.13f),
                                                 0.9f,
                                                 juce::jmap (level, 0.35f, 0.6f));
                break;

            case rainbow:
                mapped = juce::Colour::fromHSL (t, 0.85f, juce::jmap (level, 0.4f, 0.6f));
                break;

            case neon:
                mapped = juce::Colour::fromHSL (juce::jmap (t, 0.78f, 0.5f),
                                                 0.95f,
                                                 juce::jmap (level, 0.45f, 0.65f));
                break;

            case ocean:
                mapped = juce::Colour::fromHSL (juce::jmap (t, 0.38f, 0.58f),
                                                 0.75f,
                                                 juce::jmap (level, 0.25f, 0.55f));
                break;

            default:
                mapped = original;
                break;
        }

        return mapped.withMultipliedBrightness (brightness);
    }
};

} // namespace ms
