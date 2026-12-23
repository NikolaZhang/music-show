#pragma once

#include <JuceHeader.h>
#include "VisualizerLayer.h"
#include "Core/AnalysisFrame.h"
#include "Core/Theme.h"
#include <memory>
#include <vector>

namespace ms
{

/** 负责背景绘制、层叠加与最终合成。 */
class VisualizerRenderer
{
public:
    VisualizerRenderer();

    void render (juce::Graphics& g,
                 int width, int height,
                 const AnalysisFrame& frame,
                 double timeSeconds,
                 float deltaSeconds,
                 float progress,
                 const Theme& theme,
                 const juce::Image* backgroundImage,
                 const juce::Image* backgroundVideoFrame = nullptr);

    std::vector<std::unique_ptr<VisualizerLayer>>& getLayers() noexcept { return layers; }
    const std::vector<std::unique_ptr<VisualizerLayer>>& getLayers() const noexcept { return layers; }

    void addLayer (std::unique_ptr<VisualizerLayer> layer);
    void removeLayer (int index);
    void moveLayer (int fromIndex, int toIndex);
    void clearLayers();

    std::unique_ptr<VisualizerRenderer> createClone() const;

    /** 主题或背景图变化后调用，使缓存的背景重新生成。 */
    void invalidateBackgroundCache();

    /** 导出透明视频时开启：跳过背景绘制，输出帧保持透明。 */
    void setTransparentBackground (bool enabled) noexcept { transparentBackground = enabled; }
    bool isTransparentBackground() const noexcept { return transparentBackground; }

    /**
        离线渲染模式：由 createClone() 创建的导出副本默认开启。
        开启后 VisualContext::offline 为 true，交互类图层（如弹幕躲避玩法）会关闭按键输入与 HUD。
    */
    void setOfflineMode (bool enabled) noexcept { offlineMode = enabled; }
    bool isOfflineMode() const noexcept { return offlineMode; }

private:
    void paintBackground (juce::Graphics& g, int width, int height,
                          const Theme& theme, const juce::Image* backgroundImage,
                          const juce::Image* backgroundVideoFrame);

    std::vector<std::unique_ptr<VisualizerLayer>> layers;
    juce::Image composite;
    juce::Image scratch;
    juce::Image backgroundCache;
    juce::Image bloomBuffer;
    bool transparentBackground = false;
    bool offlineMode = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualizerRenderer)
};

} // namespace ms
