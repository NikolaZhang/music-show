#pragma once

#include <JuceHeader.h>
#include "../Core/AnalysisFrame.h"
#include "../Core/Theme.h"

namespace ms
{

/** 角落 HUD：曲名、时间码、BPM、音量指示。渲染到画布最顶层。 */
class HudOverlay
{
public:
    struct Context
    {
        int width = 1920;
        int height = 1080;
        const AnalysisFrame* frame = nullptr;
        const Theme* theme = nullptr;
        juce::String trackName;
        double positionSeconds = 0.0;
        double durationSeconds = 0.0;
    };

    static void render (juce::Graphics& g, const Context& ctx)
    {
        if (ctx.frame == nullptr || ctx.theme == nullptr)
            return;

        const auto w = (float) ctx.width;
        const auto h = (float) ctx.height;
        const auto margin = 24.0f;

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (juce::Font (juce::Font::getDefaultSansSerifFontName(), 14.0f, juce::Font::bold));

        // 左上：曲名
        if (ctx.trackName.isNotEmpty())
            g.drawText (ctx.trackName,
                        juce::Rectangle<float> (margin, margin, w * 0.4f, 22.0f),
                        juce::Justification::topLeft, false);

        // 右上：时间码
        const auto timeText = formatTime (ctx.positionSeconds) + " / " + formatTime (ctx.durationSeconds);
        g.drawText (timeText,
                    juce::Rectangle<float> (w - margin - 200.0f, margin, 200.0f, 22.0f),
                    juce::Justification::topRight, false);

        // 左下：频率能量条
        const auto barW = w * 0.25f;
        const auto barH = 4.0f;
        const auto barY = h - margin - 20.0f;

        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.fillRoundedRectangle (margin, barY, barW, barH, 2.0f);

        // bass / mid / treble 三段彩色条
        g.setColour (juce::Colour (0xffff6b6b).withAlpha (0.85f));
        g.fillRoundedRectangle (margin, barY, barW * juce::jlimit (0.0f, 1.0f, ctx.frame->bass), barH, 2.0f);

        g.setColour (juce::Colour (0xffffd166).withAlpha (0.75f));
        g.fillRoundedRectangle (margin + barW * 0.33f, barY,
                                barW * 0.33f * juce::jlimit (0.0f, 1.0f, ctx.frame->mid), barH, 2.0f);

        g.setColour (juce::Colour (0xff6bddff).withAlpha (0.65f));
        g.fillRoundedRectangle (margin + barW * 0.66f, barY,
                                barW * 0.34f * juce::jlimit (0.0f, 1.0f, ctx.frame->treble), barH, 2.0f);

        // 右下：整体 level
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.setFont (juce::Font (juce::Font::getDefaultSansSerifFontName(), 12.0f, juce::Font::plain));
        g.drawText ("LEVEL " + juce::String (juce::roundToInt (ctx.frame->level * 100)) + "%",
                    juce::Rectangle<float> (w - margin - 120.0f, barY - 4.0f, 120.0f, 20.0f),
                    juce::Justification::bottomRight, false);
    }

private:
    static juce::String formatTime (double seconds)
    {
        if (seconds <= 0.0)
            return "00:00";

        const auto total = (int) std::floor (seconds);
        const auto m = total / 60;
        const auto s = total % 60;
        return juce::String (m).paddedLeft ('0', 2) + ":" + juce::String (s).paddedLeft ('0', 2);
    }
};

} // namespace ms
