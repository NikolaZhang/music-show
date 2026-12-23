#include "PlaylistStore.h"
#include <algorithm>

namespace ms
{

namespace
{

juce::File stateFileOverride;

constexpr const char* supportedAudioExtensions = "wav;mp3;flac;ogg;aiff;aif;m4a;wma;aac";

} // namespace

juce::File PlaylistStore::getDefaultFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("MusicShow")
             .getChildFile ("playlist.json");
}

void PlaylistStore::setStateFileOverride (const juce::File& file)
{
    stateFileOverride = file;
}

bool PlaylistStore::load (State& state)
{
    state = {};

    const auto file = stateFileOverride != juce::File() ? stateFileOverride : getDefaultFile();

    if (! file.existsAsFile())
        return false;

    const auto parsed = juce::JSON::parse (file.loadFileAsString());

    if (! parsed.isObject())
        return false;

    state.lastAddedPath = parsed["lastAddedPath"].toString();
    state.currentFile = parsed["currentFile"].toString();

    if (parsed.hasProperty ("playbackMode"))
    {
        state.playbackMode = static_cast<PlaybackMode> (juce::jlimit (0, 3, (int) parsed["playbackMode"]));
    }
    else
    {
        // 兼容旧版状态文件：repeatMode + shuffle
        const int legacyRepeat = juce::jlimit (0, 2, (int) parsed["repeatMode"]);
        const bool legacyShuffle = (bool) parsed["shuffle"];

        if (legacyRepeat == 2)
            state.playbackMode = PlaybackMode::repeatOne;
        else if (legacyShuffle)
            state.playbackMode = PlaybackMode::shuffle;
        else if (legacyRepeat == 1)
            state.playbackMode = PlaybackMode::repeatAll;
        else
            state.playbackMode = PlaybackMode::sequential;
    }

    if (const auto& filesVar = parsed["files"]; filesVar.isArray())
    {
        for (const auto& item : *filesVar.getArray())
        {
            const auto path = item.toString();

            if (path.isNotEmpty())
                state.files.add (path);
        }
    }

    return true;
}

bool PlaylistStore::save (const State& state)
{
    const auto file = stateFileOverride != juce::File() ? stateFileOverride : getDefaultFile();
    file.getParentDirectory().createDirectory();

    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);

    juce::Array<juce::var> files;

    for (const auto& path : state.files)
        files.add (path);

    root->setProperty ("files", files);
    root->setProperty ("currentFile", state.currentFile);
    root->setProperty ("lastAddedPath", state.lastAddedPath);
    root->setProperty ("playbackMode", static_cast<int> (state.playbackMode));
    return file.replaceWithText (juce::JSON::toString (juce::var (root)));
}

bool PlaylistStore::isSupportedAudioFile (const juce::File& file)
{
    return file.hasFileExtension (supportedAudioExtensions);
}

juce::String PlaylistStore::getFileChooserWildcard()
{
    juce::StringArray patterns;

    for (const auto& extension : juce::StringArray::fromTokens (supportedAudioExtensions, ";", ""))
        patterns.add ("*." + extension);

    return patterns.joinIntoString (";");
}

juce::Array<juce::File> PlaylistStore::scanFolderForAudioFiles (const juce::File& folder)
{
    juce::Array<juce::File> found;

    if (! folder.isDirectory())
        return found;

    for (const auto& entry : juce::RangedDirectoryIterator (folder, true, "*",
                                                            juce::File::findFiles | juce::File::ignoreHiddenFiles,
                                                            juce::File::FollowSymlinks::no))
    {
        const auto file = entry.getFile();

        if (! entry.isHidden() && isSupportedAudioFile (file) && file.existsAsFile())
            found.add (file);
    }

    // File::operator< 按路径比较（Windows 下忽略大小写），保证扫描结果顺序稳定
    std::sort (found.begin(), found.end());
    return found;
}

} // namespace ms
