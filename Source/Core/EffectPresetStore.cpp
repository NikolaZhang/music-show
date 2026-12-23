#include "EffectPresetStore.h"
#include <algorithm>
#include <vector>

namespace ms
{

namespace
{

juce::File storageDirOverride;

struct ConfigEntry
{
    juce::String name;
    juce::var settings;
};

juce::String safeFileComponent (const juce::String& raw)
{
    // Windows 不允许的字符统一替换为下划线，避免 typeId 中的异常字符导致路径失效
    auto safe = raw.trim().replaceCharacter (juce::File::getSeparatorChar(), '_')
                           .replaceCharacters ("\\/:*?\"<>|", "__________");

    if (safe.isEmpty())
        safe = "default";

    return safe;
}

juce::File fileForType (const juce::String& typeId)
{
    return EffectPresetStore::getDirectory().getChildFile (safeFileComponent (typeId) + ".json");
}

std::vector<ConfigEntry> readConfigs (const juce::File& file)
{
    std::vector<ConfigEntry> entries;

    if (! file.existsAsFile())
        return entries;

    const auto parsed = juce::JSON::parse (file.loadFileAsString());

    if (! parsed.isObject() || ! parsed.hasProperty ("configs"))
        return entries;

    const auto& configs = parsed["configs"];

    if (! configs.isArray())
        return entries;

    for (const auto& item : *configs.getArray())
    {
        if (! item.isObject())
            continue;

        ConfigEntry entry;
        entry.name = item["name"].toString().trim();

        if (entry.name.isEmpty())
            continue;

        entry.settings = item["settings"];
        entries.push_back (std::move (entry));
    }

    return entries;
}

bool writeConfigs (const juce::File& file, const juce::String& typeId, const std::vector<ConfigEntry>& entries)
{
    file.getParentDirectory().createDirectory();

    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    root->setProperty ("typeId", typeId);

    juce::Array<juce::var> configs;

    for (const auto& entry : entries)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty ("name", entry.name);
        obj->setProperty ("settings", entry.settings);
        configs.add (juce::var (obj));
    }

    root->setProperty ("configs", configs);
    return file.replaceWithText (juce::JSON::toString (juce::var (root)));
}

} // namespace

void EffectPresetStore::setStorageDirectoryOverride (const juce::File& directory)
{
    storageDirOverride = directory;

    if (storageDirOverride != juce::File())
        storageDirOverride.createDirectory();
}

juce::File EffectPresetStore::getDirectory()
{
    if (storageDirOverride != juce::File())
        return storageDirOverride;

    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("MusicShow")
                 .getChildFile ("effect_presets");
    dir.createDirectory();
    return dir;
}

juce::StringArray EffectPresetStore::listConfigs (const juce::String& typeId)
{
    juce::StringArray names;

    if (typeId.isEmpty())
        return names;

    for (const auto& entry : readConfigs (fileForType (typeId)))
        names.add (entry.name);

    names.sort (true);
    return names;
}

bool EffectPresetStore::saveConfig (const juce::String& typeId, const juce::String& name, const VisualizerLayer& layer)
{
    const auto trimmedName = name.trim();

    if (typeId.isEmpty() || trimmedName.isEmpty())
        return false;

    const auto file = fileForType (typeId);
    auto entries = readConfigs (file);
    const auto settings = settingsToJson (layer);
    bool replaced = false;

    for (auto& entry : entries)
    {
        if (entry.name == trimmedName)
        {
            entry.settings = settings;
            replaced = true;
            break;
        }
    }

    if (! replaced)
        entries.push_back (ConfigEntry { trimmedName, settings });

    return writeConfigs (file, typeId, entries);
}

bool EffectPresetStore::applyConfig (const juce::String& typeId, const juce::String& name, VisualizerLayer& layer)
{
    const auto trimmedName = name.trim();

    if (typeId.isEmpty() || trimmedName.isEmpty())
        return false;

    for (const auto& entry : readConfigs (fileForType (typeId)))
    {
        if (entry.name == trimmedName)
        {
            applySettingsFromJson (entry.settings, layer);
            return true;
        }
    }

    return false;
}

bool EffectPresetStore::deleteConfig (const juce::String& typeId, const juce::String& name)
{
    const auto trimmedName = name.trim();

    if (typeId.isEmpty() || trimmedName.isEmpty())
        return false;

    const auto file = fileForType (typeId);
    auto entries = readConfigs (file);
    const auto before = entries.size();

    entries.erase (std::remove_if (entries.begin(), entries.end(),
                                   [&trimmedName] (const ConfigEntry& entry) { return entry.name == trimmedName; }),
                   entries.end());

    if (entries.size() == before)
        return false;

    if (entries.empty())
        return file.existsAsFile() && file.deleteFile();

    return writeConfigs (file, typeId, entries);
}

juce::var EffectPresetStore::settingsToJson (const VisualizerLayer& layer)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("colour",   (juce::int64) layer.getColour().getARGB());
    obj->setProperty ("colour2",  (juce::int64) layer.getColour2().getARGB());
    obj->setProperty ("followThemeColour", layer.isFollowingThemeColour());
    obj->setProperty ("gradient", layer.isGradientEnabled());
    obj->setProperty ("opacity",  layer.getOpacity());
    obj->setProperty ("blend",    (int) layer.getBlendMode());

    auto* params = new juce::DynamicObject();

    for (const auto& p : layer.getParameters())
    {
        params->setProperty (p.id, layer.getParam (p.id));

        if (p.kind == ParameterKind::range)
            params->setProperty (VisualizerLayer::maxParamId (p.id),
                                 layer.getParam (VisualizerLayer::maxParamId (p.id)));
    }

    obj->setProperty ("params", juce::var (params));
    return juce::var (obj);
}

void EffectPresetStore::applySettingsFromJson (const juce::var& settings, VisualizerLayer& layer)
{
    if (! settings.isObject())
        return;

    if (settings.hasProperty ("colour"))
        layer.setColour (juce::Colour ((juce::uint32) (juce::int64) settings["colour"]));

    if (settings.hasProperty ("colour2"))
        layer.setColour2 (juce::Colour ((juce::uint32) (juce::int64) settings["colour2"]));

    if (settings.hasProperty ("followThemeColour"))
        layer.setFollowThemeColour ((bool) settings["followThemeColour"]);
    else if (settings.hasProperty ("colour") || settings.hasProperty ("colour2"))
        layer.setFollowThemeColour (false); // 旧版配置保存的是显式自定义颜色

    if (settings.hasProperty ("gradient"))
        layer.setGradientEnabled ((bool) settings["gradient"]);

    if (settings.hasProperty ("opacity"))
        layer.setOpacity ((float) settings["opacity"]);

    if (settings.hasProperty ("blend"))
        layer.setBlendMode ((BlendMode) juce::jlimit (0, 3, (int) settings["blend"]));

    if (settings.hasProperty ("params") && settings["params"].isObject())
    {
        const auto& pobj = *settings["params"].getDynamicObject();

        for (const auto& p : layer.getParameters())
        {
            if (pobj.hasProperty (p.id))
                layer.setParam (p.id, (float) pobj.getProperty (p.id));

            if (p.kind == ParameterKind::range && pobj.hasProperty (VisualizerLayer::maxParamId (p.id)))
                layer.setParam (VisualizerLayer::maxParamId (p.id),
                                (float) pobj.getProperty (VisualizerLayer::maxParamId (p.id)));
        }
    }
}

} // namespace ms
