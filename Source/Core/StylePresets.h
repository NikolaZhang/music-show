#pragma once

#include <JuceHeader.h>
#include "../Core/Theme.h"
#include "../Visual/VisualizerRenderer.h"
#include "../Visual/LayerRegistry.h"

namespace ms
{

/** 内置一键风格预设：一键应用整套外观。 */
class StylePresets
{
public:
    enum Preset
    {
        cyberpunk = 0,   // 赛博朋克：紫粉青
        minimalist,      // 极简：单色高对比
        vaporwave,      // 蒸汽波：粉紫橙
        ocean,          // 海洋：深蓝青
        festival        // 节日：红金绿
    };

    static juce::StringArray getNames()
    {
        return { "赛博朋克", "极简", "蒸汽波", "海洋", "节日" };
    }

    /** 应用预设：调整 theme 并重建 layers。 */
    static void apply (Preset preset, Theme& theme, VisualizerRenderer& renderer)
    {
        // 切换颜色
        switch (preset)
        {
            case cyberpunk:
                theme.backgroundTop    = juce::Colour (0xff1a0a2e);
                theme.backgroundBottom = juce::Colour (0xff0d0221);
                theme.accent           = juce::Colour (0xffff00ff);
                theme.accent2          = juce::Colour (0xff00ffff);
                theme.bloomAmount      = 0.55f;
                theme.vignetteStrength = 0.5f;
                theme.pulseStrength    = 0.4f;
                theme.colorMappingMode = 4; // neon
                break;

            case minimalist:
                theme.backgroundTop    = juce::Colour (0xff101010);
                theme.backgroundBottom = juce::Colour (0xff000000);
                theme.accent           = juce::Colour (0xffffffff);
                theme.accent2          = juce::Colour (0xffcccccc);
                theme.bloomAmount      = 0.25f;
                theme.vignetteStrength = 0.7f;
                theme.pulseStrength    = 0.15f;
                theme.colorMappingMode = 0;
                break;

            case vaporwave:
                theme.backgroundTop    = juce::Colour (0xff2d1b4e);
                theme.backgroundBottom = juce::Colour (0xffff719d);
                theme.accent           = juce::Colour (0xffffd319);
                theme.accent2          = juce::Colour (0xffff71ce);
                theme.bloomAmount      = 0.5f;
                theme.vignetteStrength = 0.4f;
                theme.pulseStrength    = 0.35f;
                theme.colorMappingMode = 2; // warm
                break;

            case ocean:
                theme.backgroundTop    = juce::Colour (0xff012a4a);
                theme.backgroundBottom = juce::Colour (0xff013a63);
                theme.accent           = juce::Colour (0xff89c2d9);
                theme.accent2          = juce::Colour (0xff468faf);
                theme.bloomAmount      = 0.45f;
                theme.vignetteStrength = 0.55f;
                theme.pulseStrength    = 0.3f;
                theme.colorMappingMode = 5; // ocean
                break;

            case festival:
                theme.backgroundTop    = juce::Colour (0xff2d0000);
                theme.backgroundBottom = juce::Colour (0xff0d0000);
                theme.accent           = juce::Colour (0xffffd700);
                theme.accent2          = juce::Colour (0xffff4757);
                theme.bloomAmount      = 0.55f;
                theme.vignetteStrength = 0.45f;
                theme.pulseStrength    = 0.5f;
                theme.colorMappingMode = 2; // warm
                break;
        }

        // 风格预设自带渐变配色，应用后回到“自定义颜色”背景模式
        theme.backgroundMode = Theme::BackgroundMode::gradient;

        // 重建图层
        renderer.clearLayers();

        auto addLayer = [&] (const juce::String& type, const juce::String& name)
        {
            auto layer = LayerRegistry::getInstance().create (type);

            if (layer != nullptr)
            {
                layer->setCustomName (name);
                renderer.addLayer (std::move (layer));
            }
        };

        switch (preset)
        {
            case cyberpunk:
                addLayer ("radial_spectrum", "圆形频谱");
                addLayer ("particle_cloud_spectrum", "粒子云");
                addLayer ("bass_pulse_ripple", "低音波纹");
                break;

            case minimalist:
                addLayer ("spectrum_bars", "频谱");
                addLayer ("waveform", "波形");
                break;

            case vaporwave:
                addLayer ("spectrogram_waterfall", "瀑布");
                addLayer ("spectrum_wall_3d", "3D频谱");
                addLayer ("fireworks", "烟花");
                break;

            case ocean:
                addLayer ("mesh_grid", "网格");
                addLayer ("mirror_spectrum", "对称频谱");
                break;

            case festival:
                addLayer ("spectrum_bars", "频谱");
                addLayer ("fireworks", "烟花");
                addLayer ("bass_pulse_ripple", "低音波纹");
                break;
        }

        renderer.invalidateBackgroundCache();
    }
};

} // namespace ms
