#include "LayerRegistry.h"
#include "Layers/BuiltinLayers.h"

namespace ms
{

LayerRegistry& LayerRegistry::getInstance()
{
    static LayerRegistry registry;
    return registry;
}

LayerRegistry::LayerRegistry()
{
    entries["spectrum_bars"] = { "频谱柱状图", [] { return std::make_unique<SpectrumBarsLayer>(); } };
    entries["waveform"]      = { "波形图",     [] { return std::make_unique<WaveformLayer>(); } };
    entries["radial_spectrum"] = { "圆形频谱", [] { return std::make_unique<RadialSpectrumLayer>(); } };
    entries["particles"]     = { "粒子星云",   [] { return std::make_unique<ParticleLayer>(); } };
    entries["spectrum_curve"] = { "频谱曲线",  [] { return std::make_unique<SpectrumCurveLayer>(); } };
    entries["fireworks"]     = { "烟花",      [] { return std::make_unique<FireworksLayer>(); } };
    entries["mirror_spectrum"] = { "对称频谱", [] { return std::make_unique<MirrorSpectrumLayer>(); } };
    entries["spectrogram_waterfall"] = { "频谱瀑布", [] { return std::make_unique<SpectrogramWaterfallLayer>(); } };
    entries["spectrum_wall_3d"] = { "3D 频谱墙", [] { return std::make_unique<SpectrumWall3DLayer>(); } };
    entries["bass_pulse_ripple"] = { "低音脉冲波纹", [] { return std::make_unique<BassPulseRippleLayer>(); } };
    entries["mesh_grid"]     = { "几何网格",   [] { return std::make_unique<MeshGridLayer>(); } };
    entries["particle_cloud_spectrum"] = { "粒子云频谱", [] { return std::make_unique<ParticleCloudSpectrumLayer>(); } };
    entries["lissajous_scope"] = { "示波器利萨茹", [] { return std::make_unique<LissajousScopeLayer>(); } };
    entries["spectrum_mountains"] = { "频谱山脉", [] { return std::make_unique<SpectrumMountainsLayer>(); } };
    entries["kaleidoscope"]  = { "万花筒",     [] { return std::make_unique<KaleidoscopeLayer>(); } };
    entries["audio_ribbon"]  = { "音频丝带",   [] { return std::make_unique<AudioRibbonLayer>(); } };
    entries["sound_sphere"]  = { "声波星球",   [] { return std::make_unique<SoundSphereLayer>(); } };
}

std::unique_ptr<VisualizerLayer> LayerRegistry::create (const juce::String& typeId) const
{
    const auto it = entries.find (typeId);

    if (it == entries.end())
        return nullptr;

    auto layer = it->second.factory();

    if (layer != nullptr)
        layer->initialiseDefaults();

    return layer;
}

juce::StringArray LayerRegistry::getTypeIds() const
{
    juce::StringArray ids;

    for (const auto& entry : entries)
        ids.add (entry.first);

    return ids;
}

juce::StringArray LayerRegistry::getBuiltinTypeIds() const
{
    juce::StringArray ids;

    for (const auto& entry : entries)
        if (! entry.second.custom)
            ids.add (entry.first);

    return ids;
}

juce::StringArray LayerRegistry::getCustomTypeIds() const
{
    juce::StringArray ids;

    for (const auto& entry : entries)
        if (entry.second.custom)
            ids.add (entry.first);

    return ids;
}

void LayerRegistry::registerCustomLayer (const juce::String& typeId, const juce::String& displayName, Factory factory)
{
    if (typeId.isEmpty() || factory == nullptr)
        return;

    entries[typeId] = { displayName, std::move (factory), true };
}

void LayerRegistry::unregisterCustomLayer (const juce::String& typeId)
{
    const auto it = entries.find (typeId);

    if (it != entries.end() && it->second.custom)
        entries.erase (it);
}

bool LayerRegistry::isCustomTypeId (const juce::String& typeId) const
{
    const auto it = entries.find (typeId);
    return it != entries.end() && it->second.custom;
}

juce::String LayerRegistry::getDisplayName (const juce::String& typeId) const
{
    const auto it = entries.find (typeId);
    return it != entries.end() ? it->second.displayName : typeId;
}

} // namespace ms
