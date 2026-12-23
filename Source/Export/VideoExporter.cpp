#include "VideoExporter.h"
#include "../Core/SpectrumAnalyzer.h"
#include "../Core/VideoBackground.h"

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

juce::String tailOfLog (const juce::String& log)
{
    constexpr int maxCharacters = 2400;
    return log.length() > maxCharacters ? log.substring (log.length() - maxCharacters) : log;
}

/** JUCE 的 ARGB 像素是预乘 Alpha 的（RGB 已乘以 Alpha），而 ffmpeg 的 raw bgra 输入按直通（straight）Alpha 解释。
    若不还原，半透明区域写出后颜色会变暗、发灰（例如发光、粒子、频谱的半透明部分）。
    此函数把一行预乘 BGRA 还原为直通 BGRA。
*/
void unpremultiplyBgraRow (const uint8_t* source, uint8_t* destination, int width)
{
    for (int x = 0; x < width; ++x)
    {
        const int b = source[0];
        const int g = source[1];
        const int r = source[2];
        const int a = source[3];

        if (a == 0)
        {
            destination[0] = 0;
            destination[1] = 0;
            destination[2] = 0;
        }
        else if (a == 255)
        {
            destination[0] = (uint8_t) b;
            destination[1] = (uint8_t) g;
            destination[2] = (uint8_t) r;
        }
        else
        {
            // 四舍五入，并限制在 255 以内（混合时颜色分量可能略大于 Alpha）
            destination[0] = (uint8_t) juce::jmin (255, (b * 255 + a / 2) / a);
            destination[1] = (uint8_t) juce::jmin (255, (g * 255 + a / 2) / a);
            destination[2] = (uint8_t) juce::jmin (255, (r * 255 + a / 2) / a);
        }

        destination[3] = (uint8_t) a;
        source += 4;
        destination += 4;
    }
}

#if JUCE_WINDOWS

/** 使用 Win32 管道启动 ffmpeg，并允许从父进程持续写入原始视频帧。 */
class FfmpegProcess
{
public:
    FfmpegProcess() = default;

    ~FfmpegProcess()
    {
        closeHandles();
    }

    bool start (const juce::StringArray& arguments, const juce::File& logFile, juce::String& errorMessage)
    {
        this->logFile = logFile;

        SECURITY_ATTRIBUTES securityAttributes {};
        securityAttributes.nLength = sizeof (securityAttributes);
        securityAttributes.bInheritHandle = TRUE;

        HANDLE readPipe = nullptr;
        HANDLE writePipe = nullptr;

        if (! CreatePipe (&readPipe, &writePipe, &securityAttributes, 0))
        {
            errorMessage = "无法创建 ffmpeg 输入管道（错误码 " + juce::String ((int) GetLastError()) + "）";
            return false;
        }

        SetHandleInformation (writePipe, HANDLE_FLAG_INHERIT, 0);

        HANDLE nullOutput = CreateFileW (L"NUL", GENERIC_WRITE,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE,
                                         &securityAttributes, OPEN_EXISTING, 0, nullptr);

        HANDLE logHandle = CreateFileW (logFile.getFullPathName().toWideCharPointer(),
                                        GENERIC_WRITE,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE,
                                        &securityAttributes, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL, nullptr);

        if (logHandle == INVALID_HANDLE_VALUE)
        {
            CloseHandle (readPipe);
            CloseHandle (writePipe);

            if (nullOutput != INVALID_HANDLE_VALUE)
                CloseHandle (nullOutput);

            errorMessage = "无法创建 ffmpeg 日志文件";
            return false;
        }

        STARTUPINFOW startupInfo {};
        startupInfo.cb = sizeof (startupInfo);
        startupInfo.dwFlags = STARTF_USESTDHANDLES;
        startupInfo.hStdInput = readPipe;
        startupInfo.hStdOutput = nullOutput;
        startupInfo.hStdError = logHandle;

        PROCESS_INFORMATION processInfo {};
        juce::StringArray quotedArguments;

        for (const auto& argument : arguments)
            quotedArguments.add (quoteArgument (argument));

        const auto commandLine = quotedArguments.joinIntoString (" ");
        std::wstring commandLineWide (commandLine.toWideCharPointer());

        const auto workingDirectory = logFile.getParentDirectory().getFullPathName();
        std::wstring workingDirectoryWide (workingDirectory.toWideCharPointer());

        const auto created = CreateProcessW (nullptr,
                                             commandLineWide.data(),
                                             nullptr, nullptr, TRUE,
                                             CREATE_NO_WINDOW,
                                             nullptr,
                                             workingDirectoryWide.c_str(),
                                             &startupInfo, &processInfo);

        CloseHandle (readPipe);

        if (nullOutput != INVALID_HANDLE_VALUE)
            CloseHandle (nullOutput);

        CloseHandle (logHandle);

        if (! created)
        {
            CloseHandle (writePipe);
            errorMessage = "无法启动 ffmpeg（错误码 " + juce::String ((int) GetLastError())
                         + "）。请确认已安装 ffmpeg 并加入 PATH，或填写完整路径。";
            return false;
        }

        stdIn = writePipe;
        processHandle = processInfo.hProcess;
        threadHandle = processInfo.hThread;
        return true;
    }

    bool write (const void* data, size_t size)
    {
        if (stdIn == nullptr)
            return false;

        auto* bytes = static_cast<const uint8_t*> (data);

        while (size > 0)
        {
            const auto chunk = (DWORD) juce::jmin ((size_t) 1 << 20, size);
            DWORD written = 0;

            if (! WriteFile (stdIn, bytes, chunk, &written, nullptr) || written == 0)
                return false;

            bytes += written;
            size -= written;
        }

        return true;
    }

    void finish (const std::atomic<bool>& cancelFlag, int& exitCode, juce::String& logText)
    {
        if (stdIn != nullptr)
        {
            CloseHandle (stdIn);
            stdIn = nullptr;
        }

        exitCode = -1;

        if (processHandle != nullptr)
        {
            for (;;)
            {
                const auto waitResult = WaitForSingleObject (processHandle, 100);

                if (waitResult == WAIT_OBJECT_0)
                    break;

                if (cancelFlag.load() || juce::Thread::currentThreadShouldExit())
                {
                    TerminateProcess (processHandle, 1);
                    WaitForSingleObject (processHandle, 3000);
                    break;
                }
            }

            DWORD code = 1;
            GetExitCodeProcess (processHandle, &code);
            exitCode = (int) code;
        }

        closeHandles();

        if (logFile.existsAsFile())
        {
            logText = logFile.loadFileAsString();
            logFile.deleteFile();
        }
    }

private:
    void closeHandles()
    {
        if (stdIn != nullptr)       { CloseHandle (stdIn); stdIn = nullptr; }
        if (processHandle != nullptr){ CloseHandle (processHandle); processHandle = nullptr; }
        if (threadHandle != nullptr) { CloseHandle (threadHandle); threadHandle = nullptr; }
    }

    HANDLE stdIn = nullptr;
    HANDLE processHandle = nullptr;
    HANDLE threadHandle = nullptr;
    juce::File logFile;
};

#endif

} // namespace

VideoExporter::VideoExporter()
    : juce::Thread ("Video Exporter")
{
}

VideoExporter::~VideoExporter()
{
    cancelRequested = true;
    stopThread (15000);
}

bool VideoExporter::begin (ExportSettings&& newSettings)
{
    if (isThreadRunning())
        return false;

    settings = std::move (newSettings);
    progress = 0.0f;
    cancelRequested = false;
    finished = false;

    {
        const juce::ScopedLock lock (resultLock);
        succeeded = false;
        errorText.clear();
        renderedFile = settings.outputFile;
    }

    startThread();
    return true;
}

void VideoExporter::run()
{
    juce::String errorMessage;
    bool ok = false;

   #if JUCE_WINDOWS
    ok = renderExport (errorMessage);
   #else
    errorMessage = "当前构建仅支持 Windows 视频导出。";
   #endif

    {
        const juce::ScopedLock lock (resultLock);
        succeeded = ok;
        errorText = errorMessage;
        renderedFile = settings.outputFile;
    }

    progress = ok ? 1.0f : 0.0f;
    finished = true;
}

bool VideoExporter::exportSynchronously (ExportSettings&& newSettings, juce::String& errorMessage)
{
    settings = std::move (newSettings);
    cancelRequested = false;
    finished = false;
    progress = 0.0f;

    bool ok = false;

   #if JUCE_WINDOWS
    ok = renderExport (errorMessage);
   #else
    errorMessage = "当前构建仅支持 Windows 视频导出。";
   #endif

    {
        const juce::ScopedLock lock (resultLock);
        succeeded = ok;
        errorText = errorMessage;
        renderedFile = settings.outputFile;
    }

    progress = ok ? 1.0f : 0.0f;
    finished = true;
    return ok;
}

void VideoExporter::cancel()
{
    cancelRequested = true;
}

bool VideoExporter::wasSuccessful() const
{
    const juce::ScopedLock lock (resultLock);
    return succeeded;
}

juce::String VideoExporter::getErrorMessage() const
{
    const juce::ScopedLock lock (resultLock);
    return errorText;
}

juce::File VideoExporter::getOutputFile() const
{
    const juce::ScopedLock lock (resultLock);
    return renderedFile;
}

bool VideoExporter::renderExport (juce::String& errorMessage)
{
    if (settings.audioFile == juce::File() || ! settings.audioFile.existsAsFile())
    {
        errorMessage = "请先选择有效的音频文件。";
        return false;
    }

    if (settings.outputFile == juce::File())
    {
        errorMessage = "请选择视频输出路径。";
        return false;
    }

    if (settings.renderer == nullptr)
    {
        errorMessage = "没有可用的可视化层。";
        return false;
    }

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (settings.audioFile));

    if (reader == nullptr)
    {
        errorMessage = "无法读取音频文件：" + settings.audioFile.getFileName();
        return false;
    }

    const auto sampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
    const auto totalSamples = reader->lengthInSamples;

    if (totalSamples <= 0)
    {
        errorMessage = "音频文件为空。";
        return false;
    }

    auto duration = (double) totalSamples / sampleRate;

    if (settings.durationSeconds > 0.0)
        duration = juce::jmin (duration, settings.durationSeconds);

    if (duration <= 0.0)
    {
        errorMessage = "导出时长无效。";
        return false;
    }

    const auto width = juce::jmax (2, settings.width);
    const auto height = juce::jmax (2, settings.height);
    const auto fps = juce::jlimit (10, 120, settings.fps);
    const auto totalFrames = juce::jmax (1, (int) std::ceil (duration * (double) fps));
    const auto exportSamples = juce::jmin (totalSamples, (juce::int64) std::ceil (duration * sampleRate));

    const auto outputDirectory = settings.outputFile.getParentDirectory();

    if (! outputDirectory.createDirectory().wasOk())
    {
        errorMessage = "无法创建输出目录：" + outputDirectory.getFullPathName();
        return false;
    }

    auto temporaryOutput = settings.outputFile.getSiblingFile (
        settings.outputFile.getFileNameWithoutExtension() + "_exporting"
        + settings.outputFile.getFileExtension());

    if (temporaryOutput.existsAsFile())
        temporaryOutput.deleteFile();

    juce::Image backgroundImage;

    // 背景图来源：优先使用导出设置里的图片；若未指定且主题处于背景图模式，则沿用主题配置的背景图
    auto backgroundFile = settings.backgroundImage;

    if (! backgroundFile.existsAsFile() && settings.theme.backgroundMode == Theme::BackgroundMode::image)
        backgroundFile = settings.theme.backgroundImage;

    if (backgroundFile.existsAsFile())
        backgroundImage = juce::ImageFileFormat::loadFrom (backgroundFile);

    // 透明导出模式（MOV / WebM）：通知 renderer 跳过背景、光晕、暗角、颗粒等后处理
    const bool transparentExport = settings.format != ExportSettings::OutputFormat::mp4H264;

    // 背景视频：仅在不透明导出（MP4）且主题处于视频背景模式时，按导出帧率顺序解码视频作为背景。
    // 透明导出忽略背景；未选择视频时回退为颜色渐变。
    std::unique_ptr<VideoBackgroundReader> backgroundVideoReader;
    juce::Image videoBackgroundFrame;

    if (! transparentExport && settings.theme.backgroundMode == Theme::BackgroundMode::video)
    {
        if (settings.theme.backgroundVideo.existsAsFile())
        {
            // 解码尺寸限制在长边 1920 以内并保持偶数，避免高分辨率导出时在管道中搬运过大的原始帧
            auto decodeWidth = width;
            auto decodeHeight = height;
            const auto longEdge = juce::jmax (decodeWidth, decodeHeight);

            if (longEdge > 1920)
            {
                const auto scale = 1920.0 / (double) longEdge;
                decodeWidth = juce::jmax (2, juce::roundToInt ((double) decodeWidth * scale));
                decodeHeight = juce::jmax (2, juce::roundToInt ((double) decodeHeight * scale));
            }

            decodeWidth &= ~1;
            decodeHeight &= ~1;

            backgroundVideoReader = std::make_unique<VideoBackgroundReader>();
            juce::String videoError;

            if (! backgroundVideoReader->open (settings.theme.backgroundVideo, settings.ffmpegPath,
                                               decodeWidth, decodeHeight, fps, videoError))
            {
                errorMessage = videoError;
                return false;
            }
        }
        else
        {
            // 与预览一致：未选择视频或文件缺失时回退为颜色渐变
            settings.theme.backgroundMode = Theme::BackgroundMode::gradient;
        }
    }

    settings.renderer->setTransparentBackground (transparentExport);

    // 无论成功、失败还是取消，退出本函数时都要恢复 renderer 的透明导出状态
    const juce::ScopeGuard restoreTransparentFlag { [this] { settings.renderer->setTransparentBackground (false); } };

    auto logFile = juce::File::createTempFile (".ffmpeg.log");

    if (logFile.getFullPathName().isEmpty())
    {
        errorMessage = "无法创建临时日志文件。";
        return false;
    }

    juce::StringArray arguments;
    arguments.add (settings.ffmpegPath);
    arguments.add ("-hide_banner");
    arguments.add ("-loglevel");
    arguments.add ("error");
    arguments.add ("-y");
    arguments.add ("-f");
    arguments.add ("rawvideo");
    arguments.add ("-pix_fmt");
    arguments.add ("bgra");
    arguments.add ("-video_size");
    arguments.add (juce::String (width) + "x" + juce::String (height));
    arguments.add ("-framerate");
    arguments.add (juce::String (fps));
    arguments.add ("-i");
    arguments.add ("pipe:0");

    // 混流音频轨（透明与非透明导出相同）：0 号输入为原始视频帧，1 号输入为音频
    arguments.add ("-i");
    arguments.add (settings.audioFile.getFullPathName());
    arguments.add ("-map");
    arguments.add ("0:v:0");
    arguments.add ("-map");
    arguments.add ("1:a:0");

    // 根据输出格式选择编码
    if (settings.format == ExportSettings::OutputFormat::movProRes4444)
    {
        // ProRes 4444 with Alpha — 剪辑软件通用
        arguments.add ("-c:v");
        arguments.add ("prores_ks");
        arguments.add ("-profile:v");
        arguments.add ("4444");
        arguments.add ("-pix_fmt");
        arguments.add ("yuva444p10le");
        // 标记为 Apple ProRes 4444（apl0），便于 Final Cut / 剪映 / Premiere 等正确识别 Alpha 通道
        arguments.add ("-vendor");
        arguments.add ("apl0");
        arguments.add ("-c:a");
        arguments.add ("aac");
        arguments.add ("-b:a");
        arguments.add ("192k");
    }
    else if (settings.format == ExportSettings::OutputFormat::webmVp9Alpha)
    {
        // VP9 with Alpha — 浏览器兼容
        arguments.add ("-c:v");
        arguments.add ("libvpx-vp9");
        arguments.add ("-pix_fmt");
        arguments.add ("yuva420p");
        arguments.add ("-auto-alt-ref");
        arguments.add ("0");  // 必须关闭，否则 Alpha 通道会丢失
        arguments.add ("-crf");
        arguments.add ("30");
        arguments.add ("-b:v");
        arguments.add ("0");
        arguments.add ("-deadline");
        arguments.add ("realtime");
        arguments.add ("-cpu-used");
        arguments.add ("4");
        arguments.add ("-metadata:s:v:0");
        arguments.add ("alpha_mode=1");
    }
    else
    {
        // 默认 H.264 MP4（不支持透明通道）
        arguments.add ("-c:v");
        arguments.add ("libx264");
        arguments.add ("-preset");
        arguments.add ("veryfast");
        arguments.add ("-crf");
        arguments.add ("20");
        arguments.add ("-pix_fmt");
        arguments.add ("yuv420p");
        arguments.add ("-c:a");
        arguments.add ("aac");
        arguments.add ("-b:a");
        arguments.add ("192k");
    }

    arguments.add ("-t");
    arguments.add (juce::String (duration, 3));
    arguments.add ("-shortest");

    // MP4 / MOV 均支持 faststart，WebM 不支持该选项
    if (settings.format != ExportSettings::OutputFormat::webmVp9Alpha)
    {
        arguments.add ("-movflags");
        arguments.add ("+faststart");
    }

    arguments.add (temporaryOutput.getFullPathName());

    FfmpegProcess ffmpeg;

    if (! ffmpeg.start (arguments, logFile, errorMessage))
    {
        logFile.deleteFile();
        return false;
    }

    SpectrumAnalyzer analyzer;
    analyzer.prepare (sampleRate, 96);

    juce::AudioBuffer<float> readBuffer (reader->numChannels >= 2 ? 2 : 1, 8192);

    const auto feedSamples = [&] (juce::int64 start, juce::int64 end)
    {
        while (start < end)
        {
            const auto count = (int) juce::jmin ((juce::int64) readBuffer.getNumSamples(), end - start);
            readBuffer.clear();
            reader->read (&readBuffer, 0, count, start, true, readBuffer.getNumChannels() > 1);
            analyzer.pushSamples (readBuffer, 0, count);
            start += count;
        }
    };

    const auto prefeed = juce::jmin (exportSamples, (juce::int64) 4096);
    feedSamples (0, prefeed);

    auto nextSample = prefeed;
    juce::Image frameImage (juce::Image::ARGB, width, height, true);
    bool writeFailed = false;
    bool cancelled = false;

    // 透明导出时，每帧在写入 ffmpeg 前由预乘 Alpha 还原为直通 Alpha（复用同一缓冲区，避免逐帧分配）
    std::vector<uint8_t> straightFrameBuffer;

    if (transparentExport)
        straightFrameBuffer.resize ((size_t) width * (size_t) height * 4);

    for (int frameIndex = 0; frameIndex < totalFrames; ++frameIndex)
    {
        if (cancelRequested.load() || threadShouldExit())
        {
            cancelled = true;
            break;
        }

        const auto timeSeconds = (double) frameIndex / (double) fps;
        const auto targetSample = juce::jmin (exportSamples,
                                              (juce::int64) std::llround (timeSeconds * sampleRate));

        if (targetSample > nextSample)
        {
            feedSamples (nextSample, targetSample);
            nextSample = targetSample;
        }

        // 严格按当前帧时间点取样：分析窗口只包含该时刻之前的音频。
        auto frame = analyzer.update (timeSeconds, 1.0f / (float) fps);

        // 背景视频按导出帧序号逐帧解码（fps 滤镜 + 循环播放，保证与导出时间一一对应）
        if (backgroundVideoReader != nullptr)
        {
            if (! backgroundVideoReader->readNextFrame (videoBackgroundFrame))
            {
                // 中途解码失败：停止使用背景视频，后续帧自动回退为主题渐变
                backgroundVideoReader.reset();
                videoBackgroundFrame = juce::Image();
            }
        }

        {
            // 透明导出时先清空为透明（renderer 不会画背景）
            // 注意：必须直接清空图像像素，不能只 g.setColour(transparentBlack)+fillAll，
            // 否则会把 Graphics 的画刷置为透明，导致随后 renderer 的图像 blit 被跳过。
            if (transparentExport)
                frameImage.clear (frameImage.getBounds(), juce::Colours::transparentBlack);

            juce::Graphics g (frameImage);

            settings.renderer->render (g, width, height, frame, timeSeconds,
                                       1.0f / (float) fps,
                                       (float) frameIndex / (float) totalFrames,
                                       settings.theme,
                                       backgroundImage.isValid() ? &backgroundImage : nullptr,
                                       videoBackgroundFrame.isValid() ? &videoBackgroundFrame : nullptr);
        }

        juce::Image::BitmapData pixels (frameImage, juce::Image::BitmapData::readOnly);

        if (transparentExport)
        {
            const size_t rowBytes = (size_t) width * 4;

            for (int y = 0; y < height; ++y)
                unpremultiplyBgraRow (pixels.getLinePointer (y),
                                      straightFrameBuffer.data() + (size_t) y * rowBytes,
                                      width);

            writeFailed = ! ffmpeg.write (straightFrameBuffer.data(), straightFrameBuffer.size());
        }
        else
        {
            for (int y = 0; y < height; ++y)
            {
                if (! ffmpeg.write (pixels.getLinePointer (y), (size_t) width * 4))
                {
                    writeFailed = true;
                    break;
                }
            }
        }

        if (writeFailed)
            break;

        progress = (float) (frameIndex + 1) / (float) totalFrames;
    }

    int exitCode = -1;
    juce::String ffmpegLog;
    ffmpeg.finish (cancelRequested, exitCode, ffmpegLog);

    if (cancelled || cancelRequested.load())
    {
        temporaryOutput.deleteFile();
        errorMessage = "已取消导出。";
        return false;
    }

    if (writeFailed || exitCode != 0)
    {
        temporaryOutput.deleteFile();
        errorMessage = "视频编码失败（ffmpeg 退出码 " + juce::String (exitCode) + "）。";

        if (ffmpegLog.isNotEmpty())
            errorMessage += "\n" + tailOfLog (ffmpegLog);

        return false;
    }

    if (! temporaryOutput.existsAsFile() || temporaryOutput.getSize() <= 0)
    {
        temporaryOutput.deleteFile();
        errorMessage = "ffmpeg 未生成有效的视频文件。";
        return false;
    }

    // 目标文件已由 ffmpeg 编码完成（透明格式已包含 Alpha 通道），移动到最终路径。
    if (! temporaryOutput.moveFileTo (settings.outputFile))
    {
        errorMessage = "无法写入输出文件：" + settings.outputFile.getFullPathName();
        temporaryOutput.deleteFile();
        return false;
    }

    return true;
}

} // namespace ms
