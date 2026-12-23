#pragma once

#include <JuceHeader.h>
#include "Core/AnalysisFrame.h"
#include "Core/Theme.h"
#include <map>
#include <vector>

namespace ms
{

enum class BlendMode
{
    normal = 0,
    additive,
    screen,
    multiply
};

enum class ParameterKind
{
    number = 0,
    range, // 双浮点参数：id 存下限，id + "#max" 存上限
    choice // 枚举选择：参数值存选项下标（0 起始），choices 提供选项名称
};

struct LayerParameter
{
    juce::String id;
    juce::String name;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    bool isBoolean = false;
    juce::String suffix;
    ParameterKind kind = ParameterKind::number;
    float defaultMaxValue = 1.0f; // kind == range 时的默认上限
    juce::StringArray choices;    // kind == choice 时的选项名称
};

struct VisualContext
{
    int width = 0;
    int height = 0;
    double timeSeconds = 0.0;
    float deltaSeconds = 1.0f / 60.0f;
    float progress = 0.0f;
    const AnalysisFrame* frame = nullptr;
    const Theme* theme = nullptr;
    bool offline = false; // 离线 / 导出渲染（导出用的渲染器克隆）：图层应关闭交互与 HUD
};

/** 可插拔的可视化渲染层。新增效果只需继承本类并在 LayerRegistry 注册。 */
class VisualizerLayer
{
public:
    virtual ~VisualizerLayer() = default;

    virtual juce::String getTypeId() const = 0;
    virtual juce::String getDisplayName() const = 0;
    virtual juce::Colour getDefaultColour() const { return juce::Colour (0xff4dd0e1); }
    virtual std::vector<LayerParameter> getParameters() const = 0;
    virtual void render (juce::Graphics& g, const VisualContext& context) = 0;

    virtual void initialiseDefaults();
    virtual void copySettingsFrom (const VisualizerLayer& other);

    /** 克隆一个独立的同类型图层（用于导出时渲染线程的副本）。默认基于参数重建设置。 */
    virtual std::unique_ptr<VisualizerLayer> cloneLayer() const;

    float getParam (const juce::String& id) const;
    void setParam (const juce::String& id, float value);

    static juce::String maxParamId (const juce::String& id) { return id + "#max"; }

    // 渲染期间由 VisualizerRenderer 绑定当前主题：跟随主题时用主题主色 / 副色替代自定义颜色
    void setActiveRenderTheme (const Theme* theme) noexcept { activeRenderTheme = theme; }

    juce::Colour getColour() const noexcept { return resolveColour (false); }
    void setColour (juce::Colour newColour) { colour = newColour; }

    // 次色（双色渐变用）
    juce::Colour getColour2() const noexcept { return resolveColour (true); }
    void setColour2 (juce::Colour newColour2) { colour2 = newColour2; }

    // 是否启用双色渐变
    bool isGradientEnabled() const noexcept { return gradientEnabled; }
    void setGradientEnabled (bool enabled) { gradientEnabled = enabled; }

    // 是否跟随主题色彩（默认开启；手动选取自定义颜色时关闭）
    bool isFollowingThemeColour() const noexcept { return followThemeColour; }
    void setFollowThemeColour (bool shouldFollow) noexcept { followThemeColour = shouldFollow; }

    // 界面显示用：按主题解析出的实际生效颜色
    juce::Colour getEffectiveColour (const Theme& theme, bool secondary = false) const noexcept
    {
        if (followThemeColour)
            return secondary ? theme.accent2 : theme.accent;

        return secondary ? colour2 : colour;
    }

    // 根据位置（0~1）返回当前颜色：渐变开启时在主色与次色之间插值
    juce::Colour colourAt (float position01) const
    {
        if (! gradientEnabled)
            return getColour();

        return getColour().interpolatedWith (getColour2(), juce::jlimit (0.0f, 1.0f, position01));
    }

    float getOpacity() const noexcept { return opacity; }
    void setOpacity (float newOpacity) { opacity = juce::jlimit (0.0f, 1.0f, newOpacity); }

    BlendMode getBlendMode() const noexcept { return blendMode; }
    void setBlendMode (BlendMode mode) noexcept { blendMode = mode; }

    bool isVisible() const noexcept { return visible; }
    void setVisible (bool shouldBeVisible) noexcept { visible = shouldBeVisible; }

    juce::String getCustomName() const { return customName; }
    void setCustomName (const juce::String& newName) { customName = newName; }

    juce::String getEffectiveName() const
    {
        return customName.isNotEmpty() ? customName : getDisplayName();
    }

protected:
    float param (const juce::String& id, float fallback) const;

    // 读取区间参数（下限 id / 上限 id#max），保证 low <= high
    std::pair<float, float> paramRange (const juce::String& id,
                                        float fallbackMin, float fallbackMax) const;

    static const Theme& fallbackTheme();
    static float sampleSpectrum (const std::vector<float>& spectrum, float position01);
    static juce::Colour mix (juce::Colour a, juce::Colour b, float amount)
    {
        return a.interpolatedWith (b, juce::jlimit (0.0f, 1.0f, amount));
    }

private:
    juce::Colour resolveColour (bool secondary) const noexcept
    {
        if (followThemeColour && activeRenderTheme != nullptr)
            return secondary ? activeRenderTheme->accent2 : activeRenderTheme->accent;

        return secondary ? colour2 : colour;
    }

    std::map<juce::String, float> parameters;
    juce::Colour colour { 0xff4dd0e1 };
    juce::Colour colour2 { 0xffff7043 }; // 次色默认取主色的互补色（橙红）
    bool gradientEnabled = false;       // 默认不启用渐变
    bool followThemeColour = true;      // 默认跟随主题主色 / 副色
    const Theme* activeRenderTheme = nullptr;
    float opacity = 1.0f;
    BlendMode blendMode = BlendMode::normal;
    bool visible = true;
    juce::String customName;
};

} // namespace ms
