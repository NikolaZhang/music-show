#include "VideoBackground.h"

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
                                   int frameWidth, int frameHeight, juce::String& errorMessage)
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
    return true;
}

void VideoBackgroundPlayer::stop()
{
    if (reader != nullptr)
    {
        reader->shutdown();
        reader.reset();
    }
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
