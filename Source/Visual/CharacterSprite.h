#pragma once

#include <JuceHeader.h>

namespace ms
{

/**
    自机人物立绘贴图：东方 Project 风格的巫女背影（红白巫女服 + 大红蝴蝶结 + 白色发管）。

    立绘以矢量方式绘制一次并烘焙为高分辨率 ARGB 贴图缓存，之后每帧按目标尺寸高质量缩放绘制，
    因此在不同分辨率 / 导出尺寸下都能保持清晰。锚点（anchorX / anchorY）对应自机的判定点位置。
*/
class CharacterSprite
{
public:
    static constexpr float logicalWidth = 160.0f;
    static constexpr float logicalHeight = 208.0f;

    /** 判定点（躯干中心）在贴图中的归一化位置。 */
    static constexpr float anchorX = 0.5f;
    static constexpr float anchorY = 0.53f;

    /** 缓存的立绘贴图（首次调用时烘焙，内部按 2 倍逻辑分辨率预渲染）。 */
    static const juce::Image& getTexture();

    /** 把立绘绘制到 dest（逻辑尺寸），alpha 为整体透明度。 */
    static void draw (juce::Graphics& g, juce::Rectangle<float> dest, float alpha = 1.0f);
};

} // namespace ms
