#pragma once

#include <JuceHeader.h>
#include "../Core/Theme.h"

namespace ms
{

/**
 * 从背景图片中提取主导色，一键应用到 Theme。
 * 采样图片中最亮和最饱和的两组颜色作为 accent / accent2。
 */
class ColorExtractor
{
public:
    struct Result
    {
        juce::Colour accent;
        juce::Colour accent2;
    };

    /** 从图片采样主色。图片无效时返回默认值。 */
    static Result extract (const juce::Image& image)
    {
        Result result;
        result.accent   = juce::Colour (0xff4dd0e1);
        result.accent2  = juce::Colour (0xffff6ec7);

        if (! image.isValid())
            return result;

        const auto w = image.getWidth();
        const auto h = image.getHeight();

        if (w <= 0 || h <= 0)
            return result;

        // 均匀采样若干点，按亮度和饱和度分级
        juce::Array<juce::Colour> brightColours;
        juce::Array<juce::Colour> saturatedColours;

        const auto stepX = juce::jmax (1, w / 16);
        const auto stepY = juce::jmax (1, h / 16);

        for (int y = 0; y < h; y += stepY)
        {
            for (int x = 0; x < w; x += stepX)
            {
                const auto c = image.getPixelAt (x, y);

                if (c.getFloatAlpha() < 0.3f)
                    continue;

                if (c.getBrightness() > 0.55f)
                    brightColours.add (c);

                if (c.getSaturation() > 0.5f && c.getBrightness() > 0.35f)
                    saturatedColours.add (c);
            }
        }

        if (brightColours.isEmpty())
            brightColours.add (juce::Colour (0xff4dd0e1));

        if (saturatedColours.isEmpty())
            saturatedColours.add (juce::Colour (0xffff6ec7));

        // 亮色调平均作为 accent
        result.accent = averageColour (brightColours);

        // 饱和度高的颜色取平均作为 accent2
        result.accent2 = averageColour (saturatedColours);

        return result;
    }

private:
    static juce::Colour averageColour (const juce::Array<juce::Colour>& colours)
    {
        if (colours.isEmpty())
            return juce::Colours::white;

        float r = 0, g = 0, b = 0;

        for (const auto& c : colours)
        {
            r += c.getFloatRed();
            g += c.getFloatGreen();
            b += c.getFloatBlue();
        }

        const auto n = (float) colours.size();
        return juce::Colour::fromFloatRGBA (r / n, g / n, b / n, 1.0f);
    }
};

} // namespace ms
