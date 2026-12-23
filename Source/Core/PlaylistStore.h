#pragma once

#include <JuceHeader.h>

namespace ms
{

/**
    播放列表持久化与音频文件夹扫描。

    播放列表、当前曲目与最近一次添加的文件 / 文件夹路径保存为
    AppData/MusicShow/playlist.json，下次启动时由 PlaylistPanel 恢复并加载。
*/
class PlaylistStore
{
public:
    /** 播放模式（枚举顺序即播放模式按钮的点击切换顺序）。 */
    enum class PlaybackMode
    {
        repeatOne,    // 单曲循环
        repeatAll,    // 列表循环
        shuffle,      // 列表随机
        sequential    // 列表顺序（播完停止）
    };

    struct State
    {
        juce::StringArray files;      // 播放列表中的音频文件（完整路径，按列表顺序）
        juce::String currentFile;     // 上次选中的曲目路径（可能为空）
        juce::String lastAddedPath;   // 上次添加的文件或文件夹路径（用于下次打开对话框时定位）
        PlaybackMode playbackMode = PlaybackMode::sequential;
    };

    /** 默认存储文件（AppData/MusicShow/playlist.json）。 */
    static juce::File getDefaultFile();

    /** 测试 / 自检用：覆盖存储文件；传空 File 恢复默认位置。 */
    static void setStateFileOverride (const juce::File& file);

    /** 读取上次保存的播放列表状态；文件不存在或格式无效时返回 false。 */
    static bool load (State& state);

    /** 写入播放列表状态（自动创建父目录）。 */
    static bool save (const State& state);

    /** 是否支持的音频扩展名（wav / mp3 / flac / ogg / aiff / aif / m4a / wma / aac，忽略大小写）。 */
    static bool isSupportedAudioFile (const juce::File& file);

    /** 文件选择框使用的音频通配符，例如 "*.wav;*.mp3;..."。 */
    static juce::String getFileChooserWildcard();

    /** 递归扫描文件夹（含子文件夹）内全部支持的音频文件，跳过隐藏项，按路径排序。 */
    static juce::Array<juce::File> scanFolderForAudioFiles (const juce::File& folder);
};

} // namespace ms
