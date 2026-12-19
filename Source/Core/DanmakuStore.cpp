#include "DanmakuStore.h"
#include "../Visual/LayerRegistry.h"
#include "../Visual/Layers/DanmakuLayer.h"
#include <algorithm>
#include <limits>

namespace ms
{

juce::File DanmakuStore::storageOverride;

DanmakuStore& DanmakuStore::getInstance()
{
    static DanmakuStore store;
    return store;
}

DanmakuStore::DanmakuStore()
{
    reload();
}

juce::File DanmakuStore::getDefaultDirectory()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("MusicShow")
                 .getChildFile ("danmaku");
    dir.createDirectory();
    return dir;
}

juce::File DanmakuStore::getDirectory() const
{
    if (storageOverride != juce::File())
    {
        storageOverride.createDirectory();
        return storageOverride;
    }

    return getDefaultDirectory();
}

juce::String DanmakuStore::sanitizeId (const juce::String& displayName)
{
    const auto trimmed = displayName.trim();
    const auto hash = juce::DefaultHashFunctions::generateHash (trimmed, std::numeric_limits<int>::max());
    return "dm_" + juce::String::toHexString ((juce::int64) hash);
}

void DanmakuStore::setStorageDirectoryOverride (const juce::File& directory)
{
    storageOverride = directory;
    getInstance().reload();
}

const DanmakuPattern* DanmakuStore::find (const juce::String& patternId) const
{
    for (const auto& pattern : patterns)
        if (pattern.id == patternId)
            return &pattern;

    return nullptr;
}

void DanmakuStore::sortPatterns()
{
    std::sort (patterns.begin(), patterns.end(),
               [] (const DanmakuPattern& a, const DanmakuPattern& b)
               {
                   const auto byName = a.name.compareIgnoreCase (b.name);

                   if (byName != 0)
                       return byName < 0;

                   return a.id < b.id;
               });
}

void DanmakuStore::registerInRegistry (const DanmakuPattern& pattern)
{
    const auto patternCopy = pattern;
    auto typeId = danmakuTypeIdFor (pattern.id);

    LayerRegistry::getInstance().registerCustomLayer (
        typeId, pattern.name,
        [patternCopy]
        {
            return std::make_unique<DanmakuLayer> (patternCopy);
        });
}

void DanmakuStore::reload()
{
    auto& registry = LayerRegistry::getInstance();

    for (const auto& pattern : patterns)
        registry.unregisterCustomLayer (danmakuTypeIdFor (pattern.id));

    patterns.clear();

    const auto dir = getDirectory();

    for (juce::RangedDirectoryIterator it (dir, false, "*.json"); it != juce::RangedDirectoryIterator(); ++it)
    {
        const auto file = it->getFile();
        const auto parsed = juce::JSON::parse (file);

        DanmakuPattern pattern;

        if (! pattern.fromJson (parsed))
            continue;

        pattern.id = file.getFileNameWithoutExtension();

        if (pattern.id.isEmpty())
            continue;

        if (pattern.name.trim().isEmpty())
            pattern.name = pattern.id;

        pattern.ensureDefaults();
        patterns.push_back (std::move (pattern));
    }

    sortPatterns();

    for (const auto& pattern : patterns)
        registerInRegistry (pattern);
}

bool DanmakuStore::savePattern (DanmakuPattern pattern)
{
    pattern.name = pattern.name.trim();

    if (pattern.name.isEmpty())
        return false;

    pattern.id = sanitizeId (pattern.name);
    pattern.ensureDefaults();

    const auto dir = getDirectory();
    const auto file = dir.getChildFile (pattern.id + ".json");

    if (! file.replaceWithText (juce::JSON::toString (pattern.toJson(), false)))
        return false;

    bool replaced = false;

    for (auto& existing : patterns)
    {
        if (existing.id == pattern.id)
        {
            existing = pattern;
            replaced = true;
            break;
        }
    }

    if (! replaced)
        patterns.push_back (pattern);

    sortPatterns();
    registerInRegistry (pattern);
    return true;
}

bool DanmakuStore::deletePattern (const juce::String& patternId)
{
    if (patternId.isEmpty())
        return false;

    const auto file = getDirectory().getChildFile (patternId + ".json");
    bool removed = false;

    if (file.existsAsFile())
        removed = file.deleteFile();

    const auto before = patterns.size();
    patterns.erase (std::remove_if (patterns.begin(), patterns.end(),
                                    [&patternId] (const DanmakuPattern& p) { return p.id == patternId; }),
                    patterns.end());

    if (patterns.size() != before)
        removed = true;

    LayerRegistry::getInstance().unregisterCustomLayer (danmakuTypeIdFor (patternId));
    return removed;
}

} // namespace ms
