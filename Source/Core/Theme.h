#pragma once

#include <JuceHeader.h>

namespace ms
{

/** 全局外观设置，同时用于实时预览与视频导出。 */
struct Theme
{
    /** 可视化展示区域的背景模式。 */
    enum class BackgroundMode
    {
        gradient = 0,   // 自定义颜色：顶部色 → 底部色渐变
        image    = 1,   // 背景图：图片 + 明暗遮罩
        none     = 2,   // 无背景：透明画布（导出透明格式时输出 Alpha）
        video    = 3    // 视频背景：循环播放的视频 + 明暗遮罩（解码依赖 ffmpeg）
    };

    BackgroundMode backgroundMode = BackgroundMode::gradient;

    juce::Colour backgroundTop    { 0xff0b1026 };
    juce::Colour backgroundBottom { 0xff04050a };
    juce::Colour accent           { 0xff4dd0e1 };
    juce::Colour accent2          { 0xffff6ec7 };
    float backgroundImageOpacity = 0.35f;   // 背景图明暗：0 为原始亮度，越大越暗
    juce::File backgroundImage;
    float backgroundVideoOpacity = 0.35f;   // 视频背景明暗：0 为原始亮度，越大越暗
    juce::File backgroundVideo;
    bool backgroundVideoAudio = false;      // 是否播放背景视频自带的声音（与音乐混合输出）

    // ============= 后期 / 氛围 =============
    float bloomAmount     = 0.45f;   // 0 ~ 1  Bloom 辉光强度
    float vignetteStrength = 0.55f;   // 0 ~ 1  暗角强度
    float pulseStrength   = 0.35f;   // 0 ~ 1  鼓点整屏脉冲强度
    float grainAmount     = 0.08f;   // 0 ~ 1  胶片颗粒强度

    // ============= 色彩映射 =============
    // 0 = 默认（使用图层自己的颜色）
    // 1 = 冷色（蓝→青）
    // 2 = 暖色（红→橙→黄）
    // 3 = 彩虹（色相循环）
    // 4 = 霓虹（紫→粉→青）
    // 5 = 海洋（深绿→青→蓝）
    int colorMappingMode = 0;

    // ============= HUD =============
    bool showHud = false;             // 是否显示角落 HUD
};

} // namespace ms
