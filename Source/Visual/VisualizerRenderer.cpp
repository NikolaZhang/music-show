#include "VisualizerRenderer.h"
#include "LayerRegistry.h"

namespace ms
{

namespace
{

inline uint8_t clampByte (int value)
{
    return (uint8_t) juce::jlimit (0, 255, value);
}

void blendLayerImage (juce::Image& destination, const juce::Image& source,
                      float opacity, BlendMode mode)
{
    if (mode == BlendMode::normal || opacity <= 0.001f)
        return;

    juce::Image::BitmapData dst (destination, juce::Image::BitmapData::writeOnly);
    juce::Image::BitmapData src (source, juce::Image::BitmapData::readOnly);

    const auto width = juce::jmin (dst.width, src.width);
    const auto height = juce::jmin (dst.height, src.height);
    const auto opacityByte = (int) juce::jlimit (0.0f, 1.0f, opacity) * 256;
    const auto inverseOpacity = 1.0f - juce::jlimit (0.0f, 1.0f, opacity);

    for (int y = 0; y < height; ++y)
    {
        auto* d = dst.getLinePointer (y);
        const auto* s = src.getLinePointer (y);

        for (int x = 0; x < width; ++x)
        {
            const auto alpha = s[3];

            if (alpha == 0)
            {
                s += 4;
                d += 4;
                continue;
            }

            if (mode == BlendMode::additive)
            {
                d[0] = clampByte ((int) d[0] + ((int) s[0] * opacityByte >> 8));
                d[1] = clampByte ((int) d[1] + ((int) s[1] * opacityByte >> 8));
                d[2] = clampByte ((int) d[2] + ((int) s[2] * opacityByte >> 8));
            }
            else if (mode == BlendMode::screen)
            {
                for (int c = 0; c < 3; ++c)
                    d[c] = clampByte ((int) (255 - (255 - d[c]) * (255 - s[c]) / 255.0f * opacity
                                             + d[c] * inverseOpacity));
            }
            else if (mode == BlendMode::multiply)
            {
                const auto alphaF = (alpha / 255.0f) * opacity;

                for (int c = 0; c < 3; ++c)
                    d[c] = clampByte ((int) (d[c] * (1.0f - alphaF) + (d[c] * s[c] / 255.0f) * alphaF));
            }

            s += 4;
            d += 4;
        }
    }
}

} // namespace

VisualizerRenderer::VisualizerRenderer() = default;

void VisualizerRenderer::addLayer (std::unique_ptr<VisualizerLayer> layer)
{
    if (layer != nullptr)
        layers.push_back (std::move (layer));
}

void VisualizerRenderer::removeLayer (int index)
{
    if (juce::isPositiveAndBelow (index, (int) layers.size()))
        layers.erase (layers.begin() + index);
}

void VisualizerRenderer::moveLayer (int fromIndex, int toIndex)
{
    if (fromIndex == toIndex
        || ! juce::isPositiveAndBelow (fromIndex, (int) layers.size())
        || ! juce::isPositiveAndBelow (toIndex, (int) layers.size()))
        return;

    auto moved = std::move (layers[(size_t) fromIndex]);
    layers.erase (layers.begin() + fromIndex);
    layers.insert (layers.begin() + toIndex, std::move (moved));
}

void VisualizerRenderer::clearLayers()
{
    layers.clear();
}

std::unique_ptr<VisualizerRenderer> VisualizerRenderer::createClone() const
{
    auto clone = std::make_unique<VisualizerRenderer>();
    clone->setOfflineMode (true);

    for (const auto& layer : layers)
    {
        if (layer == nullptr)
            continue;

        auto copy = layer->cloneLayer();

        if (copy != nullptr)
            clone->addLayer (std::move (copy));
    }

    return clone;
}

void VisualizerRenderer::paintBackground (juce::Graphics& g, int width, int height,
                                          const Theme& theme, const juce::Image* backgroundImage,
                                          const juce::Image* backgroundVideoFrame)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);

    // 只有“视频背景 / 背景图”模式下才绘制媒体画面；其余模式（含媒体帧缺失时的回退）使用主题渐变。
    const bool useVideo = theme.backgroundMode == Theme::BackgroundMode::video
                            && backgroundVideoFrame != nullptr && backgroundVideoFrame->isValid();
    const bool useImage = theme.backgroundMode == Theme::BackgroundMode::image
                            && backgroundImage != nullptr && backgroundImage->isValid();
    const juce::Image* media = useVideo ? backgroundVideoFrame : (useImage ? backgroundImage : nullptr);

    if (media != nullptr)
    {
        const auto imageWidth = (float) media->getWidth();
        const auto imageHeight = (float) media->getHeight();
        const auto scale = juce::jmax (bounds.getWidth() / imageWidth, bounds.getHeight() / imageHeight);
        const auto drawWidth = imageWidth * scale;
        const auto drawHeight = imageHeight * scale;
        const juce::Rectangle<float> target ((bounds.getWidth() - drawWidth) * 0.5f,
                                             (bounds.getHeight() - drawHeight) * 0.5f,
                                             drawWidth, drawHeight);

        // 背景视频每帧都要放大，使用中等重采样质量平衡清晰度与帧率
        g.setImageResamplingQuality (useVideo ? juce::Graphics::mediumResamplingQuality
                                              : juce::Graphics::highResamplingQuality);
        g.drawImage (*media, target);

        // 背景明暗：0 时保留原始亮度，数值越大越暗
        const auto scrim = juce::jlimit (0.0f, 1.0f, useVideo ? theme.backgroundVideoOpacity
                                                              : theme.backgroundImageOpacity);

        g.setColour (juce::Colours::black.withAlpha (scrim * 0.7f));
        g.fillRect (bounds);

        juce::ColourGradient shade (juce::Colours::transparentBlack, 0.0f, 0.0f,
                                    theme.backgroundBottom.withAlpha (scrim * 0.85f), 0.0f, (float) height, false);
        g.setGradientFill (shade);
        g.fillRect (bounds);
    }
    else
    {
        juce::ColourGradient gradient (theme.backgroundTop, 0.0f, 0.0f,
                                       theme.backgroundBottom, 0.0f, (float) height, false);
        g.setGradientFill (gradient);
        g.fillRect (bounds);
    }
}

void VisualizerRenderer::invalidateBackgroundCache()
{
    backgroundCache = juce::Image();
}

void VisualizerRenderer::render (juce::Graphics& g,
                                 int width, int height,
                                 const AnalysisFrame& frame,
                                 double timeSeconds,
                                 float deltaSeconds,
                                 float progress,
                                 const Theme& theme,
                                 const juce::Image* backgroundImage,
                                 const juce::Image* backgroundVideoFrame)
{
    if (width <= 0 || height <= 0)
        return;

    // 使用默认（Windows 下为 Direct2D 硬件加速）图像类型，避免 CPU 软件光栅化带来的卡顿
    if (! composite.isValid() || composite.getWidth() != width || composite.getHeight() != height)
    {
        composite = juce::Image (juce::Image::ARGB, width, height, true);
        // 中间缓冲每帧都会被完整重绘，关闭自动软件备份，省去每帧结束时的整帧 GPU 回读
        composite.setBackupEnabled (false);
    }

    const bool videoFrameValid = backgroundVideoFrame != nullptr && backgroundVideoFrame->isValid();

    // 不透明背景会完整覆盖合成缓冲，无需额外清空；仅在透明模式或背景可能带透明度时才清空
    const auto backgroundIsOpaque = ! transparentBackground
        && (theme.backgroundMode == Theme::BackgroundMode::image
                ? (backgroundImage != nullptr && backgroundImage->isValid() && ! backgroundImage->hasAlphaChannel())
            : theme.backgroundMode == Theme::BackgroundMode::video
                ? videoFrameValid
                : (theme.backgroundTop.isOpaque() && theme.backgroundBottom.isOpaque()));

    if (! backgroundIsOpaque)
        composite.clear (composite.getBounds(), juce::Colours::transparentBlack);

    const auto hasContent = ! layers.empty()
                             || (theme.backgroundMode == Theme::BackgroundMode::image
                                 && backgroundImage != nullptr && backgroundImage->isValid())
                             || (theme.backgroundMode == Theme::BackgroundMode::video && videoFrameValid);

    // ============ 第一阶段：背景 + 图层 ============
    // Direct2D 的原生 Image 同一时刻只允许一个 Graphics 作为目标。
    // 必须在本作用域结束（Graphics 销毁 -> EndDraw 提交画面）之后，
    // 才能让别的 Graphics 读取 composite（Bloom 的缩小拷贝）。
    // 若像之前那样在 cg 仍存活时读取 composite，会破坏尚未提交的画面，
    // 导致背景与所有图层都消失，画面上只剩一团模糊的辉光。
    {
        juce::Graphics cg (composite);

        // 背景
        if (! transparentBackground)
        {
            if (theme.backgroundMode == Theme::BackgroundMode::video)
            {
                // 视频背景逐帧变化，不能复用静态背景缓存，直接绘制到合成缓冲
                paintBackground (cg, width, height, theme, backgroundImage, backgroundVideoFrame);
            }
            else
            {
                if (! backgroundCache.isValid()
                    || backgroundCache.getWidth() != width
                    || backgroundCache.getHeight() != height)
                {
                    backgroundCache = juce::Image (juce::Image::ARGB, width, height, true);
                    juce::Graphics bg (backgroundCache);
                    paintBackground (bg, width, height, theme, backgroundImage, nullptr);
                }

                cg.setColour (juce::Colours::white);
                cg.drawImageAt (backgroundCache, 0, 0);
            }
        }

        // 图层
        VisualContext context;
        context.width = width;
        context.height = height;
        context.timeSeconds = timeSeconds;
        context.deltaSeconds = deltaSeconds;
        context.progress = progress;
        context.frame = &frame;
        context.theme = &theme;
        context.offline = offlineMode;

        for (const auto& layer : layers)
        {
            if (! layer->isVisible() || layer->getOpacity() <= 0.001f)
                continue;

            cg.saveState();
            cg.setOpacity (layer->getOpacity());
            layer->setActiveRenderTheme (&theme);
            layer->render (cg, context);
            layer->setActiveRenderTheme (nullptr);
            cg.restoreState();
        }
    }

    // ============ 后处理管线 ============
    // 没有任何图层、也没有生效的背景图时，不应用任何后处理效果，
    // 保证"未添加效果"时画面是干净的纯背景。
    if (hasContent && ! transparentBackground)
    {
        const bool useBloom = theme.bloomAmount > 0.01f;

        // #1 Bloom 第一步：把已提交的 composite 缩小一半拷入 bloomBuffer
        if (useBloom)
        {
            const auto smallW = width / 2;
            const auto smallH = height / 2;

            if (! bloomBuffer.isValid() || bloomBuffer.getWidth() != smallW || bloomBuffer.getHeight() != smallH)
            {
                bloomBuffer = juce::Image (juce::Image::ARGB, smallW, smallH, true);
                bloomBuffer.setBackupEnabled (false);
            }

            if (! backgroundIsOpaque)
                bloomBuffer.clear (bloomBuffer.getBounds(), juce::Colours::transparentBlack);

            {
                juce::Graphics bg (bloomBuffer);
                bg.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
                bg.setColour (juce::Colours::white);
                bg.drawImage (composite, juce::Rectangle<float> (0.0f, 0.0f, (float) smallW, (float) smallH));
            }
        }

        // 重新对 composite 开启绘制，叠加辉光与其他后处理
        juce::Graphics cg (composite);

        if (useBloom)
        {
            // #1 Bloom 第二步：放大回原尺寸并叠加。辉光本身是柔和的模糊层，双线性插值即可。
            // 注意顺序：setColour 会把填充不透明度重置为 1，必须先设颜色再设不透明度。
            cg.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            cg.setColour (juce::Colours::white);
            cg.setOpacity (juce::jlimit (0.0f, 1.0f, theme.bloomAmount * 0.35f));
            cg.drawImage (bloomBuffer, juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height));
            cg.setOpacity (1.0f);
        }

        // #2 暗角 Vignette
        if (theme.vignetteStrength > 0.01f)
        {
            const auto strength = juce::jlimit (0.0f, 1.0f, theme.vignetteStrength);
            juce::ColourGradient vignette (juce::Colours::transparentBlack,
                                           (float) width * 0.5f, (float) height * 0.5f,
                                           juce::Colours::black.withAlpha (0.55f * strength),
                                           0.0f, 0.0f, true);
            cg.setGradientFill (vignette);
            cg.fillAll();
        }

        // #3 鼓点脉冲
        if (theme.pulseStrength > 0.01f)
        {
            // 简单：bass 值乘以脉冲强度作为半透明白色叠加
            const auto pulse = juce::jlimit (0.0f, 1.0f, frame.bass) * theme.pulseStrength;

            if (pulse > 0.01f)
            {
                cg.setColour (juce::Colours::white.withAlpha (pulse * 0.12f));
                cg.fillAll();
            }
        }

        // #4 颗粒噪点
        if (theme.grainAmount > 0.01f)
        {
            const auto grain = juce::jlimit (0.0f, 1.0f, theme.grainAmount) * (0.5f + frame.treble);
            juce::Random random;

            // 画稀疏随机点模拟颗粒
            const auto count = (int) (width * height * grain * 0.002f);

            for (int i = 0; i < count; ++i)
            {
                const auto x = random.nextFloat() * (float) width;
                const auto y = random.nextFloat() * (float) height;
                const auto alpha = random.nextFloat() * 0.06f;
                cg.setColour (juce::Colours::white.withAlpha (alpha));
                cg.fillRect (x, y, 1.5f, 1.5f);
            }
        }
    }

    // ============ 画到目标 ============
    // 显式使用不透明画刷：JUCE 绘制图像会乘以当前画刷 alpha，
    // 若调用方此前把画刷设成透明，blit 会被整段跳过。
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.setColour (juce::Colours::white);
        g.drawImageAt (composite, 0, 0);
    }
}

} // namespace ms
