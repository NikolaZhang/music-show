#include "VideoBackground.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace ms
{

namespace
{

juce::String quoteArgument (const juce::String& argument)
{
    if (! argument.containsAnyOf (" \t\""))
        return argument;

    return "\"" + argument.replace ("\"", "\\\"") + "\"";
}

/** ffmpeg 滤镜：等比放大到铺满目标尺寸（保持偶数），再居中裁切。 */
juce::String makeCoverFilter (int width, int height)
{
    const auto w = juce::String (width);
    const auto h = juce::String (height);

    return "scale=" + w + ":" + h
         + ":force_original_aspect_ratio=increase:force_divisible_by=2"
         + ",crop=" + w + ":" + h;
}

/** 把 BGRA 原始帧写入不透明 ARGB 图像（与 JUCE 小端内存布局一致）。 */
void bgraToImage (const uint8_t* source, int width, int height, juce::Image& destination)
{
    if (! destination.isValid()
        || destination.getWidth() != width
        || destination.getHeight() != height)
    {
        destination = juce::Image (juce::Image::ARGB, width, height, true);
    }

    const auto* src = source;
    juce::Image::BitmapData data (destination, juce::Image::BitmapData::writeOnly);
    const auto srcRowBytes = (size_t) width * 4;

    for (int y = 0; y < height; ++y)
    {
        auto* dest = data.getLinePointer (y);
        std::memcpy (dest, src, srcRowBytes);

        // 忽略源视频可能携带的 Alpha 通道，背景帧始终按不透明处理
        for (int x = 0; x < width; ++x)
            dest[x * 4 + 3] = 255;

        src += srcRowBytes;
    }
}

#if JUCE_WINDOWS

/** 通过匿名管道读取子进程 stdout 的极简进程封装。 */
class PipeProcess
{
public:
    PipeProcess() = default;
    ~PipeProcess() { close(); }

    bool start (const juce::StringArray& arguments, juce::String& errorMessage)
    {
        close();

        SECURITY_ATTRIBUTES securityAttributes {};
        securityAttributes.nLength = sizeof (securityAttributes);
        securityAttributes.bInheritHandle = TRUE;

        HANDLE readPipe = nullptr;
        HANDLE writePipe = nullptr;

        if (! CreatePipe (&readPipe, &writePipe, &securityAttributes, 0))
        {
            errorMessage = "无法创建视频解码管道（错误码 " + juce::String ((int) GetLastError()) + "）";
            return false;
        }

        // 只让子进程继承管道的写入端
        SetHandleInformation (readPipe, HANDLE_FLAG_INHERIT, 0);

        HANDLE nullInput = CreateFileW (L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                        &securityAttributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        HANDLE nullError = CreateFileW (L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                        &securityAttributes, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

        STARTUPINFOW startupInfo {};
        startupInfo.cb = sizeof (startupInfo);
        startupInfo.dwFlags = STARTF_USESTDHANDLES;
        startupInfo.hStdInput = nullInput;
        startupInfo.hStdOutput = writePipe;
        startupInfo.hStdError = nullError;

        juce::StringArray quoted;

        for (const auto& argument : arguments)
            quoted.add (quoteArgument (argument));

        auto commandLine = quoted.joinIntoString (" ");
        std::wstring commandLineWide (commandLine.toWideCharPointer());
        commandLine.clear();

        PROCESS_INFORMATION processInfo {};

        const auto created = CreateProcessW (nullptr, commandLineWide.data(),
                                             nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                             nullptr, nullptr, &startupInfo, &processInfo);

        CloseHandle (writePipe);

        if (nullInput != INVALID_HANDLE_VALUE && nullInput != nullptr)
            CloseHandle (nullInput);

        if (nullError != INVALID_HANDLE_VALUE && nullError != nullptr)
            CloseHandle (nullError);

        if (! created)
        {
            const auto errorCode = (int) GetLastError();
            CloseHandle (readPipe);

            errorMessage = "无法启动 ffmpeg（错误码 " + juce::String (errorCode)
                         + "）。请确认已安装 ffmpeg 并加入 PATH。";
            return false;
        }

        outputHandle = readPipe;
        processHandle = processInfo.hProcess;
        threadHandle = processInfo.hThread;
        return true;
    }

    /** 从 stdout 精确读取 bytes 字节；管道关闭或进程退出时返回 false。 */
    bool readExact (void* destination, size_t bytes)
    {
        if (outputHandle == nullptr)
            return false;

        auto* dest = static_cast<uint8_t*> (destination);

        while (bytes > 0)
        {
            const auto chunk = (DWORD) juce::jmin ((size_t) (1 << 20), bytes);
            DWORD received = 0;

            if (! ReadFile (outputHandle, dest, chunk, &received, nullptr) || received == 0)
                return false;

            dest += received;
            bytes -= received;
        }

        return true;
    }

    bool isProcessRunning() const
    {
        return processHandle != nullptr && WaitForSingleObject (processHandle, 0) == WAIT_TIMEOUT;
    }

    /** 结束子进程（可让阻塞中的 ReadFile 立即返回）。 */
    void terminateProcess()
    {
        if (processHandle != nullptr && WaitForSingleObject (processHandle, 0) == WAIT_TIMEOUT)
        {
            TerminateProcess (processHandle, 1);
            WaitForSingleObject (processHandle, 3000);
        }
    }

    void close()
    {
        terminateProcess();

        if (outputHandle != nullptr)  { CloseHandle (outputHandle);  outputHandle = nullptr; }
        if (processHandle != nullptr) { CloseHandle (processHandle); processHandle = nullptr; }
        if (threadHandle != nullptr)  { CloseHandle (threadHandle);  threadHandle = nullptr; }
    }

private:
    HANDLE outputHandle = nullptr;
    HANDLE processHandle = nullptr;
    HANDLE threadHandle = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PipeProcess)
};

#else

class PipeProcess
{
public:
    bool start (const juce::StringArray&, juce::String& errorMessage)
    {
        errorMessage = "当前平台不支持视频背景解码。";
        return false;
    }

    bool readExact (void*, size_t) { return false; }
    bool isProcessRunning() const { return false; }
    void terminateProcess() {}
    void close() {}
};

#endif

} // namespace

//==============================================================================
class VideoAudioPlayer::ReaderThread final : public juce::Thread
{
public:
    static constexpr double sourceSampleRate = 48000.0;
    static constexpr int numChannels = 2;
    static constexpr int chunkFrames = 2048;
    static constexpr int ringCapacityFrames = 1 << 17;   // 131072 帧 ≈ 2.7 秒
    static constexpr int prebufferFrames = 4800;         // 100ms 预缓冲
    static constexpr uint64_t ringMask = (uint64_t) ringCapacityFrames - 1;

    ReaderThread (juce::File sourceFile, juce::String ffmpeg)
        : juce::Thread ("Video Background Audio Reader"),
          videoFile (std::move (sourceFile)),
          ffmpegPath (std::move (ffmpeg)),
          ring ((size_t) ringCapacityFrames * numChannels, 0.0f)
    {
    }

    ~ReaderThread() override
    {
        shutdown();
    }

    bool startReader (juce::String& errorMessage)
    {
        juce::StringArray arguments;
        arguments.add (ffmpegPath);
        arguments.add ("-hide_banner");
        arguments.add ("-loglevel");
        arguments.add ("error");
        arguments.add ("-nostdin");
        arguments.add ("-re");              // 按原始速率实时输出
        arguments.add ("-stream_loop");
        arguments.add ("-1");               // 循环播放
        arguments.add ("-i");
        arguments.add (videoFile.getFullPathName());
        arguments.add ("-vn");
        arguments.add ("-sn");
        arguments.add ("-f");
        arguments.add ("f32le");
        arguments.add ("-ac");
        arguments.add ("2");
        arguments.add ("-ar");
        arguments.add ("48000");
        arguments.add ("pipe:1");

        if (! process.start (arguments, errorMessage))
            return false;

        startThread (juce::Thread::Priority::high);
        return true;
    }

    void shutdown()
    {
        signalThreadShouldExit();
        process.terminateProcess();   // 结束 ffmpeg，让阻塞中的读管道操作立即返回
        stopThread (3000);
        process.close();
    }

    bool isReaderRunning() const
    {
        return isThreadRunning() && ! threadShouldExit();
    }

    void run() override
    {
        std::vector<float> chunk ((size_t) chunkFrames * numChannels);
        const auto chunkBytes = chunk.size() * sizeof (float);

        while (! threadShouldExit())
        {
            if (! process.readExact (chunk.data(), chunkBytes))
                break;

            const auto written = writeFrame.load (std::memory_order_relaxed);
            const auto consumed = readFrame.load (std::memory_order_acquire);
            const auto used = written - consumed;
            const auto space = used >= (uint64_t) ringCapacityFrames
                                 ? (uint64_t) 0
                                 : (uint64_t) ringCapacityFrames - used;
            const auto framesToWrite = (int) juce::jmin<uint64_t> ((uint64_t) chunkFrames, space);

            if (framesToWrite <= 0)
                continue;

            const auto startIndex = (size_t) (written & ringMask);
            const auto firstPart = juce::jmin (framesToWrite, ringCapacityFrames - (int) startIndex);

            std::memcpy (ring.data() + startIndex * numChannels,
                         chunk.data(),
                         (size_t) firstPart * numChannels * sizeof (float));

            if (framesToWrite > firstPart)
                std::memcpy (ring.data(),
                             chunk.data() + (size_t) firstPart * numChannels,
                             (size_t) (framesToWrite - firstPart) * numChannels * sizeof (float));

            writeFrame.store (written + (uint64_t) framesToWrite, std::memory_order_release);
        }
    }

    /** 音频线程调用：从环形缓冲区取出采样并叠加到输出缓冲。 */
    void addToBuffer (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, double sampleRate)
    {
        if (numSamples <= 0 || buffer.getNumChannels() <= 0 || sampleRate <= 0.0)
            return;

        const auto written = writeFrame.load (std::memory_order_acquire);

        if (! started)
        {
            if (written < readFrame.load (std::memory_order_relaxed) + (uint64_t) prebufferFrames)
                return;

            started = true;
        }

        const auto step = sourceSampleRate / sampleRate;
        auto* outL = buffer.getWritePointer (0, startSample);
        auto* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, startSample) : nullptr;
        int rendered = 0;

        for (; rendered < numSamples; ++rendered)
        {
            const auto index = (uint64_t) consumerPos;
            const auto frac = (float) (consumerPos - (double) index);

            // 线性插值需要下一帧，数据不足时留待下次回调继续输出
            if (index + 1 >= written)
                break;

            const auto i0 = (size_t) (index & ringMask) * numChannels;
            const auto i1 = (size_t) ((index + 1) & ringMask) * numChannels;
            const float left  = ring[i0]     + (ring[i1]     - ring[i0])     * frac;
            const float right = ring[i0 + 1] + (ring[i1 + 1] - ring[i0 + 1]) * frac;

            if (outR != nullptr)
            {
                outL[rendered] += left;
                outR[rendered] += right;
            }
            else
            {
                outL[rendered] += (left + right) * 0.5f;
            }

            consumerPos += step;
        }

        // 记录已消费位置，供解码线程回收环形缓冲区空间
        readFrame.store ((uint64_t) consumerPos, std::memory_order_release);

        if (rendered < numSamples)
            started = false;   // 欠载后等重新攒够预缓冲再继续，避免断断续续的杂音
    }

private:
    juce::File videoFile;
    juce::String ffmpegPath;
    PipeProcess process;

    std::vector<float> ring;
    std::atomic<uint64_t> writeFrame { 0 };
    std::atomic<uint64_t> readFrame { 0 };

    // 仅音频线程访问
    double consumerPos = 0.0;
    bool started = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReaderThread)
};

//==============================================================================
VideoAudioPlayer::VideoAudioPlayer() = default;
VideoAudioPlayer::~VideoAudioPlayer()
{
    stop();
}

bool VideoAudioPlayer::start (const juce::File& videoFile, const juce::String& ffmpegPath,
                              juce::String& errorMessage)
{
    stop();

    if (! videoFile.existsAsFile())
    {
        errorMessage = "背景视频文件不存在：" + videoFile.getFullPathName();
        return false;
    }

    auto thread = std::make_unique<ReaderThread> (videoFile, ffmpegPath);

    if (! thread->startReader (errorMessage))
        return false;

    reader = std::move (thread);
    return true;
}

void VideoAudioPlayer::stop()
{
    if (reader != nullptr)
    {
        reader->shutdown();
        reader.reset();
    }
}

bool VideoAudioPlayer::isRunning() const
{
    return reader != nullptr && reader->isReaderRunning();
}

void VideoAudioPlayer::addToBuffer (juce::AudioBuffer<float>& buffer, int startSample,
                                    int numSamples, double sampleRate)
{
    if (reader != nullptr)
        reader->addToBuffer (buffer, startSample, numSamples, sampleRate);
}

//==============================================================================
class VideoBackgroundPlayer::ReaderThread final : public juce::Thread
{
public:
    ReaderThread (juce::File sourceFile, juce::String ffmpeg, int frameWidth, int frameHeight)
        : juce::Thread ("Video Background Reader"),
          videoFile (std::move (sourceFile)),
          ffmpegPath (std::move (ffmpeg)),
          width (frameWidth),
          height (frameHeight),
          frameBytes ((size_t) frameWidth * (size_t) frameHeight * 4)
    {
    }

    ~ReaderThread() override
    {
        shutdown();
    }

    bool startReader (juce::String& errorMessage)
    {
        juce::StringArray arguments;
        arguments.add (ffmpegPath);
        arguments.add ("-hide_banner");
        arguments.add ("-loglevel");
        arguments.add ("error");
        arguments.add ("-nostdin");
        arguments.add ("-re");              // 按原始帧率实时输出
        arguments.add ("-stream_loop");
        arguments.add ("-1");               // 循环播放
        arguments.add ("-i");
        arguments.add (videoFile.getFullPathName());
        arguments.add ("-an");
        arguments.add ("-sn");
        arguments.add ("-vf");
        arguments.add (makeCoverFilter (width, height));
        arguments.add ("-f");
        arguments.add ("rawvideo");
        arguments.add ("-pix_fmt");
        arguments.add ("bgra");
        arguments.add ("pipe:1");

        if (! process.start (arguments, errorMessage))
            return false;

        startThread (juce::Thread::Priority::normal);
        return true;
    }

    void shutdown()
    {
        signalThreadShouldExit();
        process.terminateProcess();   // 结束 ffmpeg，让阻塞中的读管道操作立即返回
        stopThread (3000);
        process.close();
    }

    bool isReaderRunning() const
    {
        return isThreadRunning() && ! threadShouldExit();
    }

    bool hasAnyFrame() const
    {
        const juce::ScopedLock lock (frameLock);
        return frameCounter > 0;
    }

    bool copyLatestFrame (juce::Image& destination)
    {
        const juce::ScopedLock lock (frameLock);

        if (frameCounter == consumedCounter || latestFrame.size() != frameBytes)
            return false;

        consumedCounter = frameCounter;
        bgraToImage (latestFrame.data(), width, height, destination);
        return true;
    }

    void run() override
    {
        std::vector<uint8_t> buffer (frameBytes);

        while (! threadShouldExit())
        {
            if (! process.readExact (buffer.data(), frameBytes))
                break;

            {
                const juce::ScopedLock lock (frameLock);
                latestFrame.swap (buffer);
                ++frameCounter;
            }

            // 交换后本地缓冲变为旧帧：恢复为帧大小供下一次读取复用（仅首次会重新分配）
            if (buffer.size() != frameBytes)
                buffer.resize (frameBytes);
        }
    }

private:
    juce::File videoFile;
    juce::String ffmpegPath;
    int width = 0;
    int height = 0;
    size_t frameBytes = 0;
    PipeProcess process;

    juce::CriticalSection frameLock;
    std::vector<uint8_t> latestFrame;
    uint64_t frameCounter = 0;
    uint64_t consumedCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReaderThread)
};

//==============================================================================
VideoBackgroundPlayer::VideoBackgroundPlayer() = default;
VideoBackgroundPlayer::~VideoBackgroundPlayer()
{
    stop();
}

bool VideoBackgroundPlayer::start (const juce::File& videoFile, const juce::String& ffmpegPath,
                                   int frameWidth, int frameHeight, juce::String& errorMessage,
                                   bool playAudio)
{
    stop();

    if (! videoFile.existsAsFile())
    {
        errorMessage = "背景视频文件不存在：" + videoFile.getFullPathName();
        return false;
    }

    auto thread = std::make_unique<ReaderThread> (videoFile, ffmpegPath,
                                                  juce::jmax (2, frameWidth),
                                                  juce::jmax (2, frameHeight));

    if (! thread->startReader (errorMessage))
        return false;

    reader = std::move (thread);

    if (playAudio)
    {
        auto audio = std::make_unique<VideoAudioPlayer>();
        juce::String audioError;

        // 音轨启动失败（例如 ffmpeg 无法输出音频）不影响画面，只是静音
        if (audio->start (videoFile, ffmpegPath, audioError))
            audioPlayer = std::move (audio);
    }

    return true;
}

void VideoBackgroundPlayer::stop()
{
    if (audioPlayer != nullptr)
    {
        audioPlayer->stop();
        audioPlayer.reset();
    }

    if (reader != nullptr)
    {
        reader->shutdown();
        reader.reset();
    }
}

AudioEngine::AuxiliarySource* VideoBackgroundPlayer::getAudioSource() const noexcept
{
    return audioPlayer.get();
}

bool VideoBackgroundPlayer::isRunning() const
{
    return reader != nullptr && reader->isReaderRunning();
}

bool VideoBackgroundPlayer::hasFrame() const
{
    return reader != nullptr && reader->hasAnyFrame();
}

bool VideoBackgroundPlayer::copyLatestFrame (juce::Image& destination)
{
    return reader != nullptr && reader->copyLatestFrame (destination);
}

//==============================================================================
struct VideoBackgroundReader::Impl
{
    PipeProcess process;
    int width = 0;
    int height = 0;
    size_t frameBytes = 0;
    std::vector<uint8_t> readBuffer;
    std::vector<uint8_t> firstFrame;
    bool firstFramePending = false;
};

VideoBackgroundReader::VideoBackgroundReader()
    : impl (std::make_unique<Impl>())
{
}

VideoBackgroundReader::~VideoBackgroundReader()
{
    close();
}

bool VideoBackgroundReader::open (const juce::File& videoFile, const juce::String& ffmpegPath,
                                  int frameWidth, int frameHeight, int fps, juce::String& errorMessage)
{
    close();

    if (! videoFile.existsAsFile())
    {
        errorMessage = "背景视频文件不存在：" + videoFile.getFullPathName();
        return false;
    }

    impl->width = juce::jmax (2, frameWidth);
    impl->height = juce::jmax (2, frameHeight);
    impl->frameBytes = (size_t) impl->width * (size_t) impl->height * 4;
    impl->readBuffer.resize (impl->frameBytes);
    impl->firstFrame.resize (impl->frameBytes);
    impl->firstFramePending = false;

    juce::StringArray arguments;
    arguments.add (ffmpegPath);
    arguments.add ("-hide_banner");
    arguments.add ("-loglevel");
    arguments.add ("error");
    arguments.add ("-nostdin");
    arguments.add ("-stream_loop");
    arguments.add ("-1");
    arguments.add ("-i");
    arguments.add (videoFile.getFullPathName());
    arguments.add ("-an");
    arguments.add ("-sn");
    arguments.add ("-vf");
    arguments.add ("fps=" + juce::String (juce::jmax (1, fps)) + "," + makeCoverFilter (impl->width, impl->height));
    arguments.add ("-f");
    arguments.add ("rawvideo");
    arguments.add ("-pix_fmt");
    arguments.add ("bgra");
    arguments.add ("pipe:1");

    if (! impl->process.start (arguments, errorMessage))
        return false;

    // 预读第一帧，尽早发现无法解码的文件
    if (! impl->process.readExact (impl->firstFrame.data(), impl->frameBytes))
    {
        impl->process.close();
        errorMessage = "无法解码背景视频：" + videoFile.getFileName()
                     + "（请确认已安装 ffmpeg 且文件为受支持的视频格式）";
        return false;
    }

    impl->firstFramePending = true;
    return true;
}

bool VideoBackgroundReader::readNextFrame (juce::Image& destination)
{
    if (impl == nullptr || impl->width <= 0)
        return false;

    const uint8_t* source = nullptr;

    if (impl->firstFramePending)
    {
        source = impl->firstFrame.data();
        impl->firstFramePending = false;
    }
    else
    {
        if (! impl->process.readExact (impl->readBuffer.data(), impl->frameBytes))
            return false;

        source = impl->readBuffer.data();
    }

    bgraToImage (source, impl->width, impl->height, destination);
    return true;
}

void VideoBackgroundReader::close()
{
    if (impl != nullptr)
        impl->process.close();
}

} // namespace ms
