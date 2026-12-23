#include "VisualizerCanvas.h"
#include "AppLookAndFeel.h"
#include "AppIcons.h"
#include "../Core/VideoBackground.h"
#include "../Visual/HudOverlay.h"
#include <cmath>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace ms
{

juce::File VisualizerCanvas::frameLogFile;

VisualizerCanvas::VisualizerCanvas (AudioEngine& audioEngine,
                                    SpectrumAnalyzer& spectrumAnalyzer,
                                    VisualizerRenderer& visualizerRenderer,
                                    Theme& themeSettings)
    : audio (audioEngine), analyzer (spectrumAnalyzer), renderer (visualizerRenderer), theme (themeSettings)
{
    setOpaque (true);
    previousTickMs = juce::Time::getMillisecondCounterHiRes();

    // 跟随显示器垂直同步驱动逐帧推进（见 onVBlank）；定时器仅作兜底
    vblankAttachment = std::make_unique<juce::VBlankAttachment> (this, [this] (double timestampSec)
    {
        onVBlank (timestampSec);
    });

    startTimerHz (60);
}

VisualizerCanvas::~VisualizerCanvas()
{
    vblankAttachment.reset();
    stopTimer();
    stopVideoPlayer();
}

void VisualizerCanvas::resized()
{
    auto area = getLocalBounds().reduced (10);

    if (area.isEmpty())
    {
        videoBounds = {};
        return;
    }

    const auto aspect = 16.0f / 9.0f;
    auto width = area.getWidth();
    auto height = area.getHeight();

    if ((float) width / (float) height > aspect)
        width = juce::roundToInt ((float) height * aspect);
    else
        height = juce::roundToInt ((float) width / aspect);

    videoBounds = juce::Rectangle<int> (area.getCentreX() - width / 2,
                                        area.getCentreY() - height / 2,
                                        width, height);

    if (checkerImage.isValid()
        && (checkerImage.getWidth() != videoBounds.getWidth() || checkerImage.getHeight() != videoBounds.getHeight()))
        checkerImage = juce::Image();
}

void VisualizerCanvas::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onDoubleClick != nullptr)
        onDoubleClick();
}

void VisualizerCanvas::refreshBackground()
{
    // 主题颜色 / 背景模式 / 背景媒体变化后让渲染器重建背景缓存；
    // 图片与视频本身只在路径变化时由 loadBackgroundIfNeeded() 重新加载/启动。
    renderer.invalidateBackgroundCache();
    loadBackgroundIfNeeded();
    repaint();
}

void VisualizerCanvas::stopVideoPlayer()
{
    // 先注销辅助音源：返回后音频回调不会再访问 videoPlayer 内部的音轨播放器
    audio.setAuxiliarySource (nullptr);

    if (videoPlayer != nullptr)
    {
        videoPlayer->stop();
        videoPlayer.reset();
    }
}

void VisualizerCanvas::loadBackgroundIfNeeded()
{
    if (loadedBackgroundFile != theme.backgroundImage)
    {
        loadedBackgroundFile = theme.backgroundImage;
        backgroundImage = juce::Image();

        if (loadedBackgroundFile.existsAsFile())
            backgroundImage = juce::ImageFileFormat::loadFrom (loadedBackgroundFile);

        // 背景图变化后必须让渲染器重建背景缓存，
        // 否则渲染器会一直复用此前用渐变生成的旧缓存，导致背景图不显示。
        renderer.invalidateBackgroundCache();
    }

    // ===== 视频背景 =====
    const bool isVideoMode = theme.backgroundMode == Theme::BackgroundMode::video;
    const bool videoFileExists = theme.backgroundVideo.existsAsFile();
    const bool playVideoAudio = theme.backgroundVideoAudio;

    // 仅在视频背景模式下且文件存在时保持解码器运行；其他情况一律停止以释放 ffmpeg 进程
    if (! isVideoMode || ! videoFileExists)
    {
        if (videoPlayer != nullptr)
            stopVideoPlayer();

        // 清空已加载记录：再次进入视频背景模式（或文件重新出现）时需要重新启动解码器
        loadedVideoFile = juce::File();
        loadedVideoAudio = false;
        videoBackgroundFrame = juce::Image();
        videoBackgroundError.clear();
        return;
    }

    if (loadedVideoFile != theme.backgroundVideo || loadedVideoAudio != playVideoAudio)
    {
        loadedVideoFile = theme.backgroundVideo;
        loadedVideoAudio = playVideoAudio;

        stopVideoPlayer();

        videoBackgroundFrame = juce::Image();
        videoBackgroundError.clear();

        auto candidate = std::make_unique<VideoBackgroundPlayer>();
        juce::String errorMessage;

        if (candidate->start (loadedVideoFile, "ffmpeg", videoPreviewWidth, videoPreviewHeight,
                              errorMessage, playVideoAudio))
        {
            videoPlayer = std::move (candidate);
            audio.setAuxiliarySource (videoPlayer->getAudioSource());
        }
        else
        {
            // 启动失败（例如未安装 ffmpeg）：记录错误，渲染时回退为主题渐变
            videoBackgroundError = errorMessage.isNotEmpty() ? errorMessage
                                                             : juce::String ("无法启动视频背景解码");
        }
    }

    if (videoPlayer != nullptr)
    {
        videoPlayer->copyLatestFrame (videoBackgroundFrame);

        if (! videoPlayer->isRunning())
        {
            // 解码进程意外退出（例如 ffmpeg 无法解码该文件）：停止并回退为颜色渐变
            stopVideoPlayer();
            videoBackgroundFrame = juce::Image();
            videoBackgroundError = "无法解码背景视频（请确认已安装 ffmpeg 且文件有效）";
        }
    }
}

void VisualizerCanvas::setFrameLogFile (const juce::File& file)
{
    frameLogFile = file;
}

void VisualizerCanvas::stepFrame (double nowMs)
{
    if (lastTickEntryMs > 0.0)
    {
        const auto tickGap = nowMs - lastTickEntryMs;
        tickIntervalAccum += tickGap;
        minTickGapMs = juce::jmin (minTickGapMs, tickGap);
        maxTickGapMs = juce::jmax (maxTickGapMs, tickGap);
    }

    lastTickEntryMs = nowMs;

    const auto deltaMs = nowMs - previousTickMs;
    previousTickMs = nowMs;
    currentDelta = (float) juce::jlimit (0.001, 0.1, deltaMs * 0.001);

    drainAudioFifo();
    currentFrame = analyzer.update (audio.getPosition(), currentDelta);

    loadBackgroundIfNeeded();
}

void VisualizerCanvas::finishFrameLog (double nowMs)
{
    ++ticksSinceLog;
    logFrameStats (nowMs);
}

void VisualizerCanvas::onVBlank (double timestampSec)
{
    juce::ignoreUnused (timestampSec);

    const auto now = juce::Time::getMillisecondCounterHiRes();
    lastVBlankMs = now;

    stepFrame (now);
    repaint();

    // 关键：在 JUCE 的 renderContext->onVBlank() 绘制本次帧之前，同步派发 WM_PAINT
    // （UpdateWindow），让 Canvas 的无效区域立刻登记到 peer 的待绘制列表里。
    // 这样每一帧都在当前垂直同步周期内完成绘制与提交，不会因为 60Hz 定时器与
    // vblank 相位错位而隔帧掉帧（原来帧间隔在 16ms / 34ms 之间来回跳动，约 40fps）。
   #if JUCE_WINDOWS
    if (auto* peer = getPeer())
        if (auto hwnd = (HWND) peer->getNativeHandle())
            ::UpdateWindow (hwnd);
   #endif

    finishFrameLog (now);
}

void VisualizerCanvas::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();

    // VBlankAttachment 正常触发时由 onVBlank 驱动画面；只有超过 200ms 没有收到
    // vblank（如窗口不在可见显示器上、或平台不支持）时才由定时器兜底推进。
    if (now - lastVBlankMs < 200.0)
        return;

    stepFrame (now);
    repaint();
    finishFrameLog (now);
}

void VisualizerCanvas::logFrameStats (double nowMs)
{
    if (frameLogFile == juce::File())
        return;

    if (lastLogMs <= 0.0)
    {
        lastLogMs = nowMs;
        return;
    }

    const auto elapsed = nowMs - lastLogMs;

    if (elapsed < 1000.0)
        return;

    const auto fps = (double) framesSinceLog * 1000.0 / elapsed;
    const auto tickFps = (double) ticksSinceLog * 1000.0 / elapsed;
    const auto averagePaintMs = framesSinceLog > 0 ? paintMsAccum / (double) framesSinceLog : 0.0;
    const auto averagePaintAllMs = framesSinceLog > 0 ? paintAllMsAccum / (double) framesSinceLog : 0.0;
    const auto averageTickGapMs = ticksSinceLog > 1 ? tickIntervalAccum / (double) (ticksSinceLog - 1) : 0.0;
    const auto audioStats = audio.getCallbackStats();
    const auto audioBlocks = audioStats.totalBlocks - lastTotalAudioBlocks;
    const auto lateBlocks = audioStats.lateBlocks - lastLateAudioBlocks;

    lastTotalAudioBlocks = audioStats.totalBlocks;
    lastLateAudioBlocks = audioStats.lateBlocks;

    frameLogFile.appendText ("fps=" + juce::String (fps, 1)
                             + " tickFps=" + juce::String (tickFps, 1)
                             + " paintMs=" + juce::String (averagePaintMs, 2)
                             + " paintAllMs=" + juce::String (averagePaintAllMs, 2)
                             + " tickGapMs=" + juce::String (averageTickGapMs, 2)
                             + " tickGapMinMax=" + juce::String (minTickGapMs, 1) + "/" + juce::String (maxTickGapMs, 1)
                             + " frameMs=" + juce::String (smoothedFrameMs, 2)
                             + " frameGapMinMax=" + juce::String (minFrameGapMs, 1) + "/" + juce::String (maxFrameGapMs, 1)
                             + " fastSlow=" + juce::String (fastFrames) + "/" + juce::String (slowFrames)
                             + " scale=1.00"
                             + " audioBlocks=" + juce::String (audioBlocks)
                             + " audioLate=" + juce::String (lateBlocks)
                             + " audioMaxGapMs=" + juce::String (audioStats.maxGapMs, 1) + "\n");

    framesSinceLog = 0;
    ticksSinceLog = 0;
    paintMsAccum = 0.0;
    paintAllMsAccum = 0.0;
    tickIntervalAccum = 0.0;
    minTickGapMs = 1.0e9;
    maxTickGapMs = 0.0;
    fastFrames = 0;
    slowFrames = 0;
    minFrameGapMs = 1.0e9;
    maxFrameGapMs = 0.0;
    lastLogMs = nowMs;
}

void VisualizerCanvas::drainAudioFifo()
{
    auto& fifo = audio.getFifo();

    for (;;)
    {
        const auto got = fifo.pop (drainBuffer.data(), (int) drainBuffer.size());

        if (got <= 0)
            break;

        analyzer.pushInterleaved (drainBuffer.data(), got, 1);
    }
}

void VisualizerCanvas::ensureCheckerImage (int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    if (checkerImage.isValid() && checkerImage.getWidth() == width && checkerImage.getHeight() == height)
        return;

    checkerImage = juce::Image (juce::Image::ARGB, width, height, true);
    juce::Graphics g (checkerImage);
    g.fillAll (juce::Colour (0xff0d1420));

    const int cell = 14;
    g.setColour (juce::Colour (0xff17202f));

    for (int y = 0; y < height; y += cell)
        for (int x = 0; x < width; x += cell)
            if (((x / cell) + (y / cell)) % 2 == 0)
                g.fillRect (x, y, cell, cell);
}

void VisualizerCanvas::paintVideoFrameDecorations (juce::Graphics& g)
{
    const auto backdrop = presentation ? juce::Colours::black : juce::Colour (0xff0a111e);
    const auto vf = videoBounds.toFloat();
    const auto radius = juce::jlimit (0.0f, 16.0f, (float) videoBounds.getHeight() * 0.03f);

    // 用画布底色填掉四角，让视频区域呈现圆角效果（比逐帧裁剪更快）
    juce::Path corners;
    corners.setUsingNonZeroWinding (false);
    corners.addRoundedRectangle (vf, radius);
    corners.addRectangle (vf);
    g.setColour (backdrop);
    g.fillPath (corners);

    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (vf.reduced (0.5f), radius, 1.0f);
}

void VisualizerCanvas::paintChips (juce::Graphics& g, bool transparentPreview)
{
    juce::ignoreUnused (transparentPreview);

    const auto drawChip = [&g] (juce::Rectangle<int> area, const juce::String& text,
                                juce::Colour dotColour, bool withDot)
    {
        const auto bounds = area.toFloat();
        const auto radius = bounds.getHeight() * 0.5f;

        g.setColour (juce::Colour (0xb30d1524));
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);

        auto textX = bounds.getX() + 12.0f;

        if (withDot)
        {
            g.setColour (dotColour);
            g.fillEllipse (bounds.getX() + 11.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);
            textX = bounds.getX() + 23.0f;
        }

        g.setColour (ui::textSecondary());
        g.setFont (uiFont (11.0f));
        g.drawText (text,
                    juce::Rectangle<float> (textX, bounds.getY(), bounds.getRight() - textX - 12.0f, bounds.getHeight()),
                    juce::Justification::centredLeft, true);
    };

    // 左上角：实时预览状态
    auto dotColour = juce::Colour (0xff4b5a78);

    if (audio.hasFile())
        dotColour = audio.isPlaying() ? ui::accent() : juce::Colour (0xff93a3bf);

    drawChip (juce::Rectangle<int> (videoBounds.getX() + 14, videoBounds.getY() + 12, 98, 24),
              "实时预览", dotColour, true);

    // 右上角：当前背景模式
    juce::String modeText;

    switch (theme.backgroundMode)
    {
        case Theme::BackgroundMode::none:
            modeText = "无背景 · 透明画布";
            break;

        case Theme::BackgroundMode::image:
            modeText = theme.backgroundImage.existsAsFile()
                         ? "背景图 · " + theme.backgroundImage.getFileNameWithoutExtension()
                         : juce::String ("背景图 · 未选择图片");
            break;

        case Theme::BackgroundMode::video:
            if (! theme.backgroundVideo.existsAsFile())
                modeText = "视频背景 · 未选择视频";
            else if (videoBackgroundError.isNotEmpty())
                modeText = "视频背景 · 解码不可用";
            else
                modeText = "视频背景 · " + theme.backgroundVideo.getFileNameWithoutExtension();
            break;

        case Theme::BackgroundMode::gradient:
        default:
            modeText = "自定义颜色背景";
            break;
    }

    const auto textWidth = juce::GlyphArrangement::getStringWidth (uiFont (11.0f), modeText);
    const auto chipWidth = juce::jlimit (86, juce::jmax (86, videoBounds.getWidth() - 140), juce::roundToInt (textWidth) + 26);

    drawChip (juce::Rectangle<int> (videoBounds.getRight() - 14 - chipWidth, videoBounds.getY() + 12, chipWidth, 24),
              modeText, juce::Colours::transparentBlack, false);
}

void VisualizerCanvas::paintEmptyHint (juce::Graphics& g)
{
    const auto cardWidth = juce::jmin (videoBounds.getWidth() - 48, 452);
    const auto cardHeight = 108;

    if (cardWidth < 200)
        return;

    const auto card = juce::Rectangle<int> (0, 0, cardWidth, cardHeight)
                        .withCentre (videoBounds.getCentre()).toFloat();

    g.setColour (juce::Colour (0xd90c1424));
    g.fillRoundedRectangle (card, 18.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (card.reduced (0.5f), 18.0f, 1.0f);

    const auto chipCentre = juce::Point<float> (card.getX() + 44.0f, card.getCentreY());
    const auto iconChip = juce::Rectangle<float> (40.0f, 40.0f).withCentre (chipCentre);

    g.setColour (juce::Colour (0x2e4dd0e1));
    g.fillEllipse (iconChip);
    g.setColour (ui::accentBright());
    g.fillPath (createIconPath (IconGlyph::musicNote, iconChip.reduced (10.0f)));

    const auto textX = card.getX() + 78.0f;
    const auto textWidth = card.getRight() - textX - 18.0f;

    g.setColour (ui::textPrimary());
    g.setFont (uiFont (14.5f, true));
    g.drawText ("还没有音乐",
                juce::Rectangle<float> (textX, card.getCentreY() - 24.0f, textWidth, 22.0f),
                juce::Justification::centredLeft, false);

    g.setColour (ui::textSecondary());
    g.setFont (uiFont (11.5f));
    g.drawText ("添加音乐或拖拽文件到播放列表，画面将随节拍实时律动",
                juce::Rectangle<float> (textX, card.getCentreY() + 2.0f, textWidth, 34.0f),
                juce::Justification::centredLeft, true);
}

void VisualizerCanvas::paint (juce::Graphics& g)
{
    struct PaintWallTimer
    {
        double startMs;
        double& accum;

        ~PaintWallTimer()
        {
            accum += juce::Time::getMillisecondCounterHiRes() - startMs;
        }
    } paintWallTimer { juce::Time::getMillisecondCounterHiRes(), paintAllMsAccum };

    if (presentation)
    {
        // 全屏演示：画布铺满整个窗口，不绘制内嵌舞台边框
        g.fillAll (juce::Colours::black);
    }
    else
    {
        // 常规模式：画布是一块内嵌的舞台面板。
        // 画布是不透明组件且四角为圆角：圆角外的四个小角必须自己铺上与主界面完全一致的
        // 页面底色。否则这些像素永远没人绘制（父组件不会画不透明子组件覆盖的区域），
        // 会残留未初始化的窗口后缓冲内容，在窗口模式下表现为画布边框闪烁。
        if (auto* parent = getParentComponent())
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::translation ((float) -getX(), (float) -getY()));
            ui::drawPageBackground (g, (float) parent->getWidth(), (float) parent->getHeight());
        }
        else
        {
            g.fillAll (juce::Colour (0xff070b13));
        }

        ui::drawInset (g, getLocalBounds().toFloat().reduced (0.5f), 16.0f);
    }

    if (videoBounds.isEmpty())
        return;

    // 确保渲染前背景图已按当前主题加载（并已让渲染器缓存失效）
    loadBackgroundIfNeeded();

    const bool transparentPreview = theme.backgroundMode == Theme::BackgroundMode::none;

    if (transparentPreview)
    {
        // 无背景模式：以棋盘格示意透明区域
        ensureCheckerImage (videoBounds.getWidth(), videoBounds.getHeight());
        g.drawImageAt (checkerImage, videoBounds.getX(), videoBounds.getY());
    }
    else
    {
        g.setColour (juce::Colour (0xff020409));
        g.fillRect (videoBounds);
    }

    const auto progress = audio.getLength() > 0.0
                            ? (float) juce::jlimit (0.0, 1.0, audio.getPosition() / audio.getLength())
                            : 0.0f;

    const auto renderStart = juce::Time::getMillisecondCounterHiRes();
    const auto previousTransparent = renderer.isTransparentBackground();
    renderer.setTransparentBackground (transparentPreview);

    // 始终按画布全分辨率渲染，保证画面清晰锐利（渲染器已改用 GPU 加速的 Direct2D 路径）
    g.saveState();
    g.addTransform (juce::AffineTransform::translation ((float) videoBounds.getX(),
                                                        (float) videoBounds.getY()));

    renderer.render (g,
                     videoBounds.getWidth(),
                     videoBounds.getHeight(),
                     currentFrame,
                     audio.getPosition(),
                     currentDelta,
                     progress,
                     theme,
                     backgroundImage.isValid() ? &backgroundImage : nullptr,
                     videoBackgroundFrame.isValid() ? &videoBackgroundFrame : nullptr);

    g.restoreState();

    renderer.setTransparentBackground (previousTransparent);

    const auto renderMs = juce::Time::getMillisecondCounterHiRes() - renderStart;
    const auto paintEndMs = juce::Time::getMillisecondCounterHiRes();
    const auto frameGapMs = lastPaintMs > 0.0 ? paintEndMs - lastPaintMs : 0.0;

    if (frameGapMs > 0.0)
    {
        smoothedFrameMs += (frameGapMs - smoothedFrameMs) * 0.12;
        minFrameGapMs = juce::jmin (minFrameGapMs, frameGapMs);
        maxFrameGapMs = juce::jmax (maxFrameGapMs, frameGapMs);

        if (frameGapMs < 20.0)
            ++fastFrames;
        else
            ++slowFrames;
    }

    lastPaintMs = paintEndMs;

    ++framesSinceLog;
    paintMsAccum += renderMs;

    paintVideoFrameDecorations (g);

    // 顶部 HUD 覆盖
    if (theme.showHud)
    {
        HudOverlay::Context hudCtx;
        hudCtx.width = videoBounds.getWidth();
        hudCtx.height = videoBounds.getHeight();
        hudCtx.frame = &currentFrame;
        hudCtx.theme = &theme;
        hudCtx.trackName = audio.hasFile() ? audio.getCurrentFile().getFileNameWithoutExtension() : juce::String();
        hudCtx.positionSeconds = audio.getPosition();
        hudCtx.durationSeconds = audio.getLength();

        g.saveState();
        g.addTransform (juce::AffineTransform::translation ((float) videoBounds.getX(),
                                                            (float) videoBounds.getY()));
        HudOverlay::render (g, hudCtx);
        g.restoreState();
    }

    if (! audio.hasFile())
        paintEmptyHint (g);

    if (! presentation)
        paintChips (g, transparentPreview);
}

} // namespace ms
