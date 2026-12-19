#include "PresetStore.h"
#include "../Visual/LayerRegistry.h"

namespace ms
{

namespace
{

juce::var colourToJson (juce::Colour c)
{
    return (juce::int64) c.getARGB();
}

juce::Colour colourFromJson (const juce::var& v, juce::Colour fallback)
{
    if (v.isInt64())
        return juce::Colour ((juce::uint32) (juce::int64) v);

    return fallback;
}

juce::var themeToJson (const Theme& theme)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("backgroundMode", (int) theme.backgroundMode);
    obj->setProperty ("backgroundTop",    colourToJson (theme.backgroundTop));
    obj->setProperty ("backgroundBottom", colourToJson (theme.backgroundBottom));
    obj->setProperty ("accent",            colourToJson (theme.accent));
    obj->setProperty ("accent2",          colourToJson (theme.accent2));
    obj->setProperty ("backgroundImageOpacity", theme.backgroundImageOpacity);
    obj->setProperty ("backgroundImage",  theme.backgroundImage.getFullPathName());
    obj->setProperty ("bloomAmount",       theme.bloomAmount);
    obj->setProperty ("vignetteStrength",  theme.vignetteStrength);
    obj->setProperty ("pulseStrength",     theme.pulseStrength);
    obj->setProperty ("grainAmount",       theme.grainAmount);
    obj->setProperty ("colorMappingMode",  theme.colorMappingMode);
    obj->setProperty ("showHud",           theme.showHud);
    return juce::var (obj);
}

void themeFromJson (const juce::var& state, Theme& theme)
{
    if (! state.isObject())
        return;

    if (state.hasProperty ("backgroundTop"))
        theme.backgroundTop = colourFromJson (state["backgroundTop"], theme.backgroundTop);
    if (state.hasProperty ("backgroundBottom"))
        theme.backgroundBottom = colourFromJson (state["backgroundBottom"], theme.backgroundBottom);
    if (state.hasProperty ("accent"))
        theme.accent = colourFromJson (state["accent"], theme.accent);
    if (state.hasProperty ("accent2"))
        theme.accent2 = colourFromJson (state["accent2"], theme.accent2);
    if (state.hasProperty ("backgroundImageOpacity"))
        theme.backgroundImageOpacity = (float) state["backgroundImageOpacity"];
    if (state.hasProperty ("bloomAmount"))
        theme.bloomAmount = (float) state["bloomAmount"];
    if (state.hasProperty ("vignetteStrength"))
        theme.vignetteStrength = (float) state["vignetteStrength"];
    if (state.hasProperty ("pulseStrength"))
        theme.pulseStrength = (float) state["pulseStrength"];
    if (state.hasProperty ("grainAmount"))
        theme.grainAmount = (float) state["grainAmount"];
    if (state.hasProperty ("colorMappingMode"))
        theme.colorMappingMode = (int) state["colorMappingMode"];
    if (state.hasProperty ("showHud"))
        theme.showHud = (bool) state["showHud"];

    if (state.hasProperty ("backgroundImage"))
    {
        juce::String path = state["backgroundImage"].toString();
        theme.backgroundImage = path.isNotEmpty() ? juce::File (path) : juce::File();
    }

    if (state.hasProperty ("backgroundMode"))
    {
        const auto mode = (int) state["backgroundMode"];
        theme.backgroundMode = (Theme::BackgroundMode) juce::jlimit (0, 2, mode);
    }
    else
    {
        // 兼容旧版本会话文件：没有 backgroundMode 字段时按是否设置了背景图推断
        theme.backgroundMode = theme.backgroundImage.existsAsFile()
                                 ? Theme::BackgroundMode::image
                                 : Theme::BackgroundMode::gradient;
    }
}

juce::var layersToJson (const VisualizerRenderer& renderer)
{
    juce::var arr;

    for (const auto& layer : renderer.getLayers())
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty ("typeId", layer->getTypeId());
        obj->setProperty ("customName", layer->getCustomName());
        obj->setProperty ("colour", (juce::int64) layer->getColour().getARGB());
        obj->setProperty ("colour2", (juce::int64) layer->getColour2().getARGB());
        obj->setProperty ("gradient", layer->isGradientEnabled());
        obj->setProperty ("opacity", layer->getOpacity());
        obj->setProperty ("blend", (int) layer->getBlendMode());
        obj->setProperty ("visible", layer->isVisible());

        auto* params = new juce::DynamicObject();

        for (const auto& p : layer->getParameters())
        {
            params->setProperty (p.id, layer->getParam (p.id));

            if (p.kind == ParameterKind::range)
                params->setProperty (VisualizerLayer::maxParamId (p.id), layer->getParam (VisualizerLayer::maxParamId (p.id)));
        }

        obj->setProperty ("params", juce::var (params));
        arr.append (juce::var (obj));
    }

    return arr;
}

void layersFromJson (const juce::var& state, VisualizerRenderer& renderer)
{
    if (! state.isArray())
        return;

    renderer.getLayers().clear();

    for (const auto& item : *state.getArray())
    {
        const juce::String typeId = item["typeId"].toString();
        auto layer = LayerRegistry::getInstance().create (typeId);

        if (layer == nullptr)
            continue;

        if (item.hasProperty ("customName"))
            layer->setCustomName (item["customName"].toString());

        if (item.hasProperty ("colour"))
            layer->setColour (juce::Colour ((juce::uint32) (juce::int64) item["colour"]));

        if (item.hasProperty ("colour2"))
            layer->setColour2 (juce::Colour ((juce::uint32) (juce::int64) item["colour2"]));

        if (item.hasProperty ("gradient"))
            layer->setGradientEnabled ((bool) item["gradient"]);

        if (item.hasProperty ("opacity"))
            layer->setOpacity ((float) item["opacity"]);

        if (item.hasProperty ("blend"))
            layer->setBlendMode ((BlendMode) (int) item["blend"]);

        if (item.hasProperty ("visible"))
            layer->setVisible ((bool) item["visible"]);

        if (item.hasProperty ("params") && item["params"].isObject())
        {
            const auto& pobj = *item["params"].getDynamicObject();

            for (const auto& p : layer->getParameters())
            {
                if (pobj.hasProperty (p.id))
                    layer->setParam (p.id, (float) pobj.getProperty (p.id));

                if (p.kind == ParameterKind::range && pobj.hasProperty (VisualizerLayer::maxParamId (p.id)))
                    layer->setParam (VisualizerLayer::maxParamId (p.id), (float) pobj.getProperty (VisualizerLayer::maxParamId (p.id)));
            }
        }

        renderer.addLayer (std::move (layer));
    }
}

} // namespace

PresetStore::PresetStore() = default;

juce::File PresetStore::getPresetsDirectory()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("MusicShow")
                 .getChildFile ("presets");
    dir.createDirectory();
    return dir;
}

juce::File PresetStore::getLastSessionFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("MusicShow")
             .getChildFile ("last_session.json");
}

juce::var PresetStore::toJson (const Theme& theme, const VisualizerRenderer& renderer)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("theme", themeToJson (theme));
    root->setProperty ("layers", layersToJson (renderer));
    root->setProperty ("version", 1);
    return juce::var (root);
}

bool PresetStore::fromJson (const juce::var& state, Theme& theme, VisualizerRenderer& renderer)
{
    if (! state.isObject())
        return false;

    if (state.hasProperty ("theme"))
        themeFromJson (state["theme"], theme);

    if (state.hasProperty ("layers"))
        layersFromJson (state["layers"], renderer);

    return true;
}

juce::File PresetStore::fileForPreset (const juce::String& name)
{
    // 用名字直接当文件名；Windows 不允许的字符统一替换为下划线
    auto safe = name.trim().replaceCharacter (juce::File::getSeparatorChar(), '_')
                           .replaceCharacters ("\\/:*?\"<>|", "__________");

    if (safe.isEmpty())
        safe = "preset";

    return getPresetsDirectory().getChildFile (safe + ".json");
}

bool PresetStore::savePreset (const juce::String& name, const Theme& theme, const VisualizerRenderer& renderer)
{
    auto file = fileForPreset (name);

    if (file == juce::File())
        return false;

    auto json = juce::JSON::toString (toJson (theme, renderer));
    return file.replaceWithText (json);
}

bool PresetStore::loadPreset (const juce::String& name, Theme& theme, VisualizerRenderer& renderer)
{
    auto file = fileForPreset (name);

    if (! file.existsAsFile())
        return false;

    auto parsed = juce::JSON::parse (file.loadFileAsString());
    return fromJson (parsed, theme, renderer);
}

bool PresetStore::deletePreset (const juce::String& name)
{
    auto file = fileForPreset (name);
    return file.existsAsFile() ? file.deleteFile() : false;
}

juce::StringArray PresetStore::listPresets() const
{
    juce::StringArray names;
    auto dir = getPresetsDirectory();

    for (const auto& child : juce::RangedDirectoryIterator (dir, false, "*.json"))
    {
        auto fileName = child.getFile().getFileNameWithoutExtension();
        names.add (fileName);
    }

    names.sort (true);
    return names;
}

bool PresetStore::saveLastSession (const Theme& theme, const VisualizerRenderer& renderer)
{
    auto file = getLastSessionFile();
    auto json = juce::JSON::toString (toJson (theme, renderer));
    return file.replaceWithText (json);
}

bool PresetStore::loadLastSession (Theme& theme, VisualizerRenderer& renderer)
{
    auto file = getLastSessionFile();

    if (! file.existsAsFile())
        return false;

    auto parsed = juce::JSON::parse (file.loadFileAsString());
    return fromJson (parsed, theme, renderer);
}

} // namespace ms
