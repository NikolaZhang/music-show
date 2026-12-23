#pragma once

#include <JuceHeader.h>
#include "Theme.h"
#include "../Visual/VisualizerRenderer.h"
#include "../Visual/LayerRegistry.h"
#include <utility>
#include <vector>

namespace ms
{

/** 内置一键风格预设：每套预设包含主题配色、后期参数与调校好的多层效果组合。 */
class StylePresets
{
public:
    enum Preset
    {
        auroraSphere = 0,       // 星穹极光：声波星球 + 星尘 + 地底频谱
        neonSunset,             // 霓虹落日：落日射线 + 霓虹山脉 + 复古网格
        violetFireworks,        // 紫电花火：烟花 + 花瓣曼陀罗
        oceanFlow,              // 深海流波：双层音频丝带 + 浮光
        crystalKaleidoscope,    // 琉璃万花：水晶万花筒 + 对称频谱
        midnightMinimal,        // 夜色留白：波形 + 频谱曲线
        presetCount
    };

    struct ParamSetting
    {
        const char* id;
        float value;
    };

    struct LayerSpec
    {
        const char* typeId;
        const char* name;
        float opacity = 1.0f;
        bool followTheme = true;
        bool gradient = false;
        juce::Colour colour { 0xff4dd0e1 };
        juce::Colour colour2 { 0xffff7043 };
        std::vector<ParamSetting> params;
    };

    /** 风格预设的配色 / 后期参数 / 图层组合：应用预设与预设画廊展示共用。 */
    struct Info
    {
        const char* name;
        const char* description;
        juce::Colour backgroundTop;
        juce::Colour backgroundBottom;
        juce::Colour accent;
        juce::Colour accent2;
        float bloomAmount;
        float vignetteStrength;
        float pulseStrength;
        float grainAmount;
        std::vector<LayerSpec> layers;
    };

    static Info getInfo (Preset preset)
    {
        switch (preset)
        {
            case auroraSphere:
                return {
                    "星穹极光", "青紫星云 · 4 层",
                    juce::Colour (0xff07172e), juce::Colour (0xff02040b),
                    juce::Colour (0xff43f0ff), juce::Colour (0xff8f6bff),
                    0.72f, 0.56f, 0.26f, 0.05f,
                    {
                        layer ("bass_pulse_ripple", "低音涟漪", 0.28f, true,
                               { { "threshold", 0.24f }, { "speed", 1.1f }, { "life", 2.0f },
                                 { "interval", 0.32f }, { "maxRadius", 0.46f }, { "thickness", 1.5f },
                                 { "posX", 0.5f }, { "posY", 0.46f } }),
                        layer ("particles", "星尘粒子", 0.55f, true,
                               { { "count", 130.0f }, { "size", 1.7f }, { "speed", 0.5f },
                                 { "react", 0.8f }, { "colourRand", 0.5f }, { "wobble", 0.5f },
                                 { "link", 1.0f }, { "linkDist", 0.11f } }),
                        layer ("sound_sphere", "声波星球", 0.92f, false,
                               { { "rings", 10.0f }, { "points", 64.0f }, { "radius", 0.32f },
                                 { "spin", 0.10f }, { "react", 0.72f }, { "tilt", 0.42f },
                                 { "meridians", 10.0f }, { "dots", 1.0f }, { "atmo", 1.0f },
                                 { "posX", 0.5f }, { "posY", 0.44f } }),
                        layer ("spectrum_bars", "地平线频谱", 0.55f, true,
                               { { "bars", 80.0f }, { "gap", 0.32f }, { "height", 0.28f },
                                 { "round", 0.9f }, { "sens", 1.1f }, { "glow", 0.85f },
                                 { "peakFall", 0.4f }, { "mirror", 0.0f },
                                 { "posX", 0.5f }, { "posY", 0.94f } })
                    }
                };

            case neonSunset:
                return {
                    "霓虹落日", "粉金落日 · 4 层",
                    juce::Colour (0xff1a0736), juce::Colour (0xff3c0c34),
                    juce::Colour (0xffff3d9a), juce::Colour (0xffffb347),
                    0.66f, 0.52f, 0.30f, 0.07f,
                    {
                        layer ("particles", "远处星火", 0.28f, false,
                               { { "count", 60.0f }, { "size", 1.4f }, { "speed", 0.3f },
                                 { "react", 0.4f }, { "colourRand", 0.2f }, { "wobble", 0.3f },
                                 { "link", 0.0f }, { "linkDist", 0.08f } },
                               false, juce::Colour (0xffffcf70), juce::Colour (0xffffe3a3)),
                        layer ("mesh_grid", "复古网格", 0.16f, false,
                               { { "cols", 24.0f }, { "rows", 12.0f }, { "amplitude", 0.14f },
                                 { "thickness", 0.9f }, { "sens", 0.9f }, { "warp", 0.2f },
                                 { "dots", 0.0f } }),
                        layer ("spectrum_mountains", "霓虹声浪", 0.52f, true,
                               { { "rows", 6.0f }, { "height", 0.3f }, { "roll", 0.26f },
                                 { "width", 0.98f }, { "persp", 0.15f }, { "sens", 0.85f },
                                 { "fill", 0.0f }, { "posX", 0.5f }, { "posY", 0.88f } }),
                        layer ("radial_spectrum", "落日射线", 0.95f, false,
                               { { "segments", 48.0f }, { "radius", 0.09f }, { "length", 0.24f },
                                 { "spin", 0.04f }, { "thickness", 2.0f }, { "sens", 1.1f },
                                 { "dots", 0.0f }, { "ring", 1.0f },
                                 { "posX", 0.5f }, { "posY", 0.38f } })
                    }
                };

            case violetFireworks:
                return {
                    "紫电花火", "紫金花火 · 4 层",
                    juce::Colour (0xff160625), juce::Colour (0xff05020a),
                    juce::Colour (0xffffd166), juce::Colour (0xffff4d8d),
                    0.75f, 0.50f, 0.38f, 0.08f,
                    {
                        layer ("bass_pulse_ripple", "余韵涟漪", 0.28f, true,
                               { { "threshold", 0.26f }, { "speed", 1.0f }, { "life", 2.2f },
                                 { "interval", 0.38f }, { "maxRadius", 0.45f }, { "thickness", 1.4f },
                                 { "posX", 0.5f }, { "posY", 0.46f } }),
                        layer ("kaleidoscope", "花瓣曼陀罗", 0.52f, true,
                               { { "style", 0.0f }, { "segments", 12.0f }, { "radius", 0.13f },
                                 { "length", 0.19f }, { "detail", 110.0f }, { "spin", 0.08f },
                                 { "thickness", 1.1f }, { "bass", 0.08f }, { "wave", 0.3f },
                                 { "inner", 1.0f }, { "core", 1.0f }, { "ripple", 0.0f },
                                 { "spark", 1.0f }, { "rings", 0.0f }, { "multi", 0.0f },
                                 { "count", 2.0f }, { "posX", 0.5f }, { "posY", 0.46f } }),
                        layer ("particles", "金粉", 0.34f, false,
                               { { "count", 80.0f }, { "size", 1.3f }, { "speed", 0.35f },
                                 { "react", 0.5f }, { "colourRand", 0.35f }, { "wobble", 0.5f },
                                 { "link", 0.0f }, { "linkDist", 0.08f } },
                               false, juce::Colour (0xffffd98a), juce::Colour (0xffff9a5c)),
                        layer ("fireworks", "焰火", 0.95f, false,
                               { { "rate", 1.8f }, { "count", 72.0f }, { "trail", 0.72f },
                                 { "gravity", 0.7f }, { "colourRand", 0.45f }, { "auto", 1.0f } })
                    }
                };

            case oceanFlow:
                return {
                    "深海流波", "青蓝绸带 · 5 层",
                    juce::Colour (0xff031e2a), juce::Colour (0xff01050c),
                    juce::Colour (0xff2fe6c4), juce::Colour (0xff3f8cff),
                    0.68f, 0.55f, 0.22f, 0.05f,
                    {
                        layer ("mesh_grid", "暗流网格", 0.07f, false,
                               { { "cols", 24.0f }, { "rows", 13.0f }, { "amplitude", 0.17f },
                                 { "thickness", 0.7f }, { "sens", 0.95f }, { "warp", 0.38f },
                                 { "dots", 0.0f } }),
                        layer ("particles", "深海浮光", 0.38f, true,
                               { { "count", 85.0f }, { "size", 1.5f }, { "speed", 0.3f },
                                 { "react", 0.5f }, { "colourRand", 0.2f }, { "wobble", 0.6f },
                                 { "link", 0.0f }, { "linkDist", 0.08f } }),
                        layer ("bass_pulse_ripple", "深水涟漪", 0.32f, true,
                               { { "threshold", 0.24f }, { "speed", 1.0f }, { "life", 2.4f },
                                 { "interval", 0.38f }, { "maxRadius", 0.5f }, { "thickness", 1.4f },
                                 { "posX", 0.5f }, { "posY", 0.5f } }),
                        layer ("audio_ribbon", "主绸带", 0.92f, true,
                               { { "width", 0.13f }, { "wave", 0.65f }, { "speed", 0.7f },
                                 { "detail", 180.0f }, { "sens", 1.08f }, { "taper", 1.0f },
                                 { "strands", 1.0f }, { "head", 1.0f }, { "posY", 0.45f } }),
                        layer ("audio_ribbon", "副绸带", 0.42f, true,
                               { { "width", 0.07f }, { "wave", 0.5f }, { "speed", 0.45f },
                                 { "detail", 140.0f }, { "sens", 0.85f }, { "taper", 1.0f },
                                 { "strands", 0.0f }, { "head", 0.0f }, { "posY", 0.64f } })
                    }
                };

            case crystalKaleidoscope:
                return {
                    "琉璃万花", "冰晶万花 · 4 层",
                    juce::Colour (0xff0a0f2e), juce::Colour (0xff03040d),
                    juce::Colour (0xff70f3ff), juce::Colour (0xffff78e2),
                    0.75f, 0.48f, 0.22f, 0.04f,
                    {
                        layer ("bass_pulse_ripple", "晶环涟漪", 0.3f, true,
                               { { "threshold", 0.25f }, { "speed", 1.05f }, { "life", 2.0f },
                                 { "interval", 0.34f }, { "maxRadius", 0.42f }, { "thickness", 1.3f },
                                 { "posX", 0.5f }, { "posY", 0.45f } }),
                        layer ("particles", "晶尘", 0.34f, true,
                               { { "count", 65.0f }, { "size", 1.4f }, { "speed", 0.35f },
                                 { "react", 0.5f }, { "colourRand", 0.25f }, { "wobble", 0.35f },
                                 { "link", 0.0f }, { "linkDist", 0.08f } }),
                        layer ("kaleidoscope", "水晶万花筒", 0.9f, true,
                               { { "style", 4.0f }, { "segments", 12.0f }, { "radius", 0.18f },
                                 { "length", 0.23f }, { "detail", 140.0f }, { "spin", 0.11f },
                                 { "thickness", 1.3f }, { "bass", 0.10f }, { "wave", 0.32f },
                                 { "inner", 1.0f }, { "core", 1.0f }, { "ripple", 1.0f },
                                 { "spark", 1.0f }, { "rings", 1.0f }, { "multi", 0.0f },
                                 { "count", 2.0f }, { "posX", 0.5f }, { "posY", 0.45f } }),
                        layer ("mirror_spectrum", "对称频谱", 0.5f, true,
                               { { "bars", 60.0f }, { "gap", 0.32f }, { "height", 0.2f },
                                 { "sens", 1.0f }, { "round", 0.9f }, { "peak", 1.0f },
                                 { "below", 0.0f }, { "posX", 0.5f }, { "posY", 0.9f } })
                    }
                };

            case midnightMinimal:
                return {
                    "夜色留白", "冷白极简 · 3 层",
                    juce::Colour (0xff14181f), juce::Colour (0xff05070a),
                    juce::Colour (0xfff2f6fb), juce::Colour (0xff88b8ff),
                    0.32f, 0.50f, 0.10f, 0.10f,
                    {
                        layer ("bass_pulse_ripple", "低音光环", 0.16f, false,
                               { { "threshold", 0.3f }, { "speed", 0.85f }, { "life", 2.4f },
                                 { "interval", 0.5f }, { "maxRadius", 0.42f }, { "thickness", 1.2f },
                                 { "posX", 0.5f }, { "posY", 0.5f } }),
                        layer ("waveform", "主波形", 0.92f, true,
                               { { "thickness", 2.6f }, { "amplitude", 0.45f }, { "gain", 1.1f },
                                 { "smooth", 0.3f }, { "glow", 0.85f }, { "fill", 0.0f },
                                 { "mirror", 1.0f }, { "posX", 0.5f }, { "posY", 0.5f },
                                 { "span", 0.86f } }),
                        layer ("spectrum_curve", "频谱曲线", 0.72f, true,
                               { { "points", 96.0f }, { "height", 0.45f }, { "thickness", 2.0f },
                                 { "sens", 1.15f }, { "smooth", 0.55f }, { "glow", 0.8f },
                                 { "fill", 0.0f }, { "posY", 0.9f } })
                    }
                };

            case presetCount:
            default:
                return getInfo (auroraSphere);
        }
    }

    static juce::StringArray getNames()
    {
        juce::StringArray names;

        for (int i = 0; i < (int) presetCount; ++i)
            names.add (getInfo ((Preset) i).name);

        return names;
    }

    /** 应用预设：调整主题与后期参数，并按调制好的参数重建图层。 */
    static void apply (Preset preset, Theme& theme, VisualizerRenderer& renderer)
    {
        const auto info = getInfo (preset);

        theme.backgroundTop = info.backgroundTop;
        theme.backgroundBottom = info.backgroundBottom;
        theme.accent = info.accent;
        theme.accent2 = info.accent2;
        theme.bloomAmount = info.bloomAmount;
        theme.vignetteStrength = info.vignetteStrength;
        theme.pulseStrength = info.pulseStrength;
        theme.grainAmount = info.grainAmount;
        theme.colorMappingMode = 0;

        // 风格预设自带渐变配色，应用后回到“自定义颜色”背景模式
        theme.backgroundMode = Theme::BackgroundMode::gradient;

        renderer.clearLayers();

        for (const auto& spec : info.layers)
        {
            auto layer = LayerRegistry::getInstance().create (spec.typeId);

            if (layer == nullptr)
                continue;

            layer->setCustomName (spec.name);
            layer->setOpacity (spec.opacity);
            layer->setFollowThemeColour (spec.followTheme);
            layer->setColour (spec.colour);
            layer->setColour2 (spec.colour2);
            layer->setGradientEnabled (spec.gradient);

            for (const auto& setting : spec.params)
                layer->setParam (setting.id, setting.value);

            renderer.addLayer (std::move (layer));
        }

        renderer.invalidateBackgroundCache();
    }

private:
    static LayerSpec layer (const char* typeId, const char* name, float opacity, bool gradient,
                            std::vector<ParamSetting> params, bool followTheme = true,
                            juce::Colour colour = juce::Colour (0xff4dd0e1),
                            juce::Colour colour2 = juce::Colour (0xffff7043))
    {
        LayerSpec spec;
        spec.typeId = typeId;
        spec.name = name;
        spec.opacity = opacity;
        spec.followTheme = followTheme;
        spec.gradient = gradient;
        spec.colour = colour;
        spec.colour2 = colour2;
        spec.params = std::move (params);
        return spec;
    }
};

} // namespace ms
