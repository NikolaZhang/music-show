#include "PresetStore.h"
#include "EffectPresetStore.h"
#include "../Visual/LayerRegistry.h"

namespace ms
{

namespace
{

juce::File storageDirOverride;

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
    obj->setProperty ("backgroundVideoOpacity", theme.backgroundVideoOpacity);
    obj->setProperty ("backgroundVideo",  theme.backgroundVideo.getFullPathName());
    obj->setProperty ("backgroundVideoAudio", theme.backgroundVideoAudio);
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
    if (state.hasProperty ("backgroundVideoOpacity"))
        theme.backgroundVideoOpacity = (float) state["backgroundVideoOpacity"];
    if (state.hasProperty ("backgroundVideoAudio"))
        theme.backgroundVideoAudio = (bool) state["backgroundVideoAudio"];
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

    if (state.hasProperty ("backgroundVideo"))
    {
        juce::String path = state["backgroundVideo"].toString();
        theme.backgroundVideo = path.isNotEmpty() ? juce::File (path) : juce::File();
    }

    if (state.hasProperty ("backgroundMode"))
    {
        const auto mode = (int) state["backgroundMode"];
        theme.backgroundMode = (Theme::BackgroundMode) juce::jlimit (0, 3, mode);
    }
    else
    {
        // 兼容旧版本会话文件：没有 backgroundMode 字段时按是否设置了媒体背景推断
        if (theme.backgroundImage.existsAsFile())
            theme.backgroundMode = Theme::BackgroundMode::image;
        else
            theme.backgroundMode = Theme::BackgroundMode::gradient;
    }
}

juce::var layersToJson (const VisualizerRenderer& renderer)
{
    juce::var arr;

    for (const auto& layer : renderer.getLayers())
    {
        // 颜色 / 渐变 / 混合 / 参数等字段与单效果配置共用同一套序列化
        auto obj = EffectPresetStore::settingsToJson (*layer);

        if (auto* dyn = obj.getDynamicObject())
        {
            dyn->setProperty ("typeId", layer->getTypeId());
            dyn->setProperty ("customName", layer->getCustomName());
            dyn->setProperty ("visible", layer->isVisible());
        }

        arr.append (obj);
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

        if (item.hasProperty ("visible"))
            layer->setVisible ((bool) item["visible"]);

        const bool defaultFollowTheme = layer->isFollowingThemeColour();
        const auto defaultColour = layer->getColour();
        const auto defaultColour2 = layer->getColour2();
        const bool hasFollowFlag = item.hasProperty ("followThemeColour");
        const bool hasColourFields = item.hasProperty ("colour") || item.hasProperty ("colour2");

        EffectPresetStore::applySettingsFromJson (item, *layer);

        if (! hasFollowFlag && hasColourFields)
        {
            // 兼容旧版预设 / 会话：没有跟随主题标记时，只有仍是默认配色的图层才继续跟随主题，
            // 已单独调过颜色的图层按自定义颜色还原。
            layer->setFollowThemeColour (defaultFollowTheme
                                         && layer->getColour() == defaultColour
                                         && layer->getColour2() == defaultColour2);
        }

        renderer.addLayer (std::move (layer));
    }
}

} // namespace

PresetStore::PresetStore() = default;

juce::File PresetStore::getPresetsDirectory()
{
    if (storageDirOverride != juce::File())
    {
        storageDirOverride.createDirectory();
        return storageDirOverride;
    }

    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("MusicShow")
                 .getChildFile ("presets");
    dir.createDirectory();
    return dir;
}

void PresetStore::setStorageDirectoryOverride (const juce::File& directory)
{
    storageDirOverride = directory;

    if (storageDirOverride != juce::File())
        storageDirOverride.createDirectory();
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

bool PresetStore::loadPresetPreview (const juce::String& name, Theme& previewTheme, int& layerCount) const
{
    auto file = fileForPreset (name);

    if (! file.existsAsFile())
        return false;

    auto parsed = juce::JSON::parse (file.loadFileAsString());

    if (! parsed.isObject())
        return false;

    Theme preview;

    if (parsed.hasProperty ("theme"))
        themeFromJson (parsed["theme"], preview);

    previewTheme = preview;
    layerCount = 0;

    if (auto* arr = parsed["layers"].getArray())
        layerCount = arr->size();

    return true;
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
