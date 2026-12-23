#include "VisualizerLayer.h"
#include "LayerRegistry.h"

namespace ms
{

void VisualizerLayer::initialiseDefaults()
{
    for (const auto& p : getParameters())
    {
        if (parameters.find (p.id) == parameters.end())
            parameters[p.id] = p.defaultValue;

        if (p.kind == ParameterKind::range)
        {
            const auto upperId = maxParamId (p.id);

            if (parameters.find (upperId) == parameters.end())
                parameters[upperId] = p.defaultMaxValue;
        }
    }

    colour = getDefaultColour();
    // 次色默认取主色的互补色，方便用户启用渐变时即有对比效果
    colour2 = juce::Colour (0xffff7043);
    gradientEnabled = false;
    followThemeColour = true;
}

void VisualizerLayer::copySettingsFrom (const VisualizerLayer& other)
{
    parameters = other.parameters;
    colour = other.colour;
    colour2 = other.colour2;
    gradientEnabled = other.gradientEnabled;
    followThemeColour = other.followThemeColour;
    opacity = other.opacity;
    blendMode = other.blendMode;
    visible = other.visible;
    customName = other.customName;
}

std::unique_ptr<VisualizerLayer> VisualizerLayer::cloneLayer() const
{
    auto copy = LayerRegistry::getInstance().create (getTypeId());

    if (copy != nullptr)
        copy->copySettingsFrom (*this);

    return copy;
}

float VisualizerLayer::getParam (const juce::String& id) const
{
    const auto it = parameters.find (id);
    return it != parameters.end() ? it->second : 0.0f;
}

void VisualizerLayer::setParam (const juce::String& id, float value)
{
    parameters[id] = value;
}

float VisualizerLayer::param (const juce::String& id, float fallback) const
{
    const auto it = parameters.find (id);
    return it != parameters.end() ? it->second : fallback;
}

std::pair<float, float> VisualizerLayer::paramRange (const juce::String& id,
                                                     float fallbackMin, float fallbackMax) const
{
    const auto low = param (id, fallbackMin);
    const auto high = param (maxParamId (id), fallbackMax);
    return { juce::jmin (low, high), juce::jmax (low, high) };
}

const Theme& VisualizerLayer::fallbackTheme()
{
    static const Theme theme;
    return theme;
}

float VisualizerLayer::sampleSpectrum (const std::vector<float>& spectrum, float position01)
{
    if (spectrum.empty())
        return 0.0f;

    const auto x = juce::jlimit (0.0f, 1.0f, position01) * (float) (spectrum.size() - 1);
    const auto i0 = (int) std::floor (x);
    const auto i1 = juce::jmin (i0 + 1, (int) spectrum.size() - 1);
    const auto t = x - (float) i0;

    return spectrum[(size_t) i0] * (1.0f - t) + spectrum[(size_t) i1] * t;
}

} // namespace ms
