#pragma once

#include <JuceHeader.h>
#include <memory>

namespace ms
{

/**
    视频背景实时解码器（预览用）。

    通过 ffmpeg 子进程把视频按固定尺寸（铺满裁切）解码为 BGRA 原始帧，
    后台线程按视频原始帧率循环读取（-re -stream_loop -1），界面线程只取最新一帧，
    来不及显示的帧会被直接丢弃。视频不输出声音。
*/
class VideoBackgroundPlayer final
{
public:
    VideoBackgroundPlayer();
    ~VideoBackgroundPlayer();

    /** 启动解码线程。frameWidth / frameHeight 为输出帧尺寸（内部按铺满裁切）。
        失败时返回 false 并在 errorMessage 中给出原因。 */
    bool start (const juce::File& videoFile, const juce::String& ffmpegPath,
                int frameWidth, int frameHeight, juce::String& errorMessage);

    void stop();

    /** 解码线程是否仍在运行（ffmpeg 进程退出或调用 stop 后为 false）。 */
    bool isRunning() const;

    /** 是否已经产出过至少一帧。 */
    bool hasFrame() const;

    /** 若有新帧，把最新一帧写入 destination（不透明 ARGB）并返回 true；否则返回 false。 */
    bool copyLatestFrame (juce::Image& destination);

private:
    class ReaderThread;
    std::unique_ptr<ReaderThread> reader;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VideoBackgroundPlayer)
};

/**
    视频背景顺序读取器（离线导出用）。

    不按实时速率回放，而是用 fps 滤镜把视频重采样到导出帧率并循环（-stream_loop -1），
    因此第 k 次 readNextFrame 取到的就是导出时间 k / fps 对应的画面。
*/
class VideoBackgroundReader final
{
public:
    VideoBackgroundReader();
    ~VideoBackgroundReader();

    /** 打开视频并预读第一帧，以尽早发现 ffmpeg 不可用或文件无法解码。 */
    bool open (const juce::File& videoFile, const juce::String& ffmpegPath,
               int frameWidth, int frameHeight, int fps, juce::String& errorMessage);

    /** 读取下一帧到 destination；到达末尾或解码失败时返回 false。 */
    bool readNextFrame (juce::Image& destination);

    void close();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VideoBackgroundReader)
};

} // namespace ms
