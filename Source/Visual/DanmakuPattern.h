#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

namespace ms
{

/** 弹幕图层在 LayerRegistry 中的 typeId 前缀与工具函数。 */
inline juce::String danmakuTypeIdFor (const juce::String& patternId) { return "danmaku_" + patternId; }
inline bool isDanmakuTypeId (const juce::String& typeId) { return typeId.startsWith ("danmaku_"); }
inline juce::String danmakuPatternIdFromTypeId (const juce::String& typeId)
{
    return isDanmakuTypeId (typeId) ? typeId.fromFirstOccurrenceOf ("danmaku_", false, false) : juce::String();
}

/** 发射源轨迹模式（对应参数 emitter）。 */
namespace DanmakuEmitter
{
    enum Mode { staticPoint = 0, circle, sweep, figure8, randomJump };
}

/** 阵型（对应参数 formation）。 */
namespace DanmakuFormation
{
    enum Type { fan = 0, ring, spiral, doubleSpiral, scatter };
}

/** 瞄准方式（对应参数 dirMode）。 */
namespace DanmakuAim
{
    enum Mode { fixedAngle = 0, towardTarget, awayFromTarget, randomDirection };
}

/** 弹道轨迹形态（对应参数 motion）。 */
namespace DanmakuMotion
{
    enum Kind { standard = 0, wave, orbit, bounce, boomerang };
}

/** 弹型（对应参数 bullet）。 */
namespace DanmakuBullet
{
    enum Kind { orb = 0, rice, star, kunai, bubble };
}

/** 单个弹幕规则参数的元数据（用于编辑器自动生成控件）。 */
struct DanmakuParameter
{
    enum class Kind { number, range, toggle, choice };

    juce::String id;
    juce::String name;
    juce::String tooltip;
    juce::String suffix;
    Kind kind = Kind::number;

    float minValue = 0.0f;
    float maxValue = 1.0f;
    float step = 0.01f;
    float defaultValue = 0.0f;
    float defaultMaxValue = 1.0f; // kind == range 时的默认上限

    juce::StringArray choices; // kind == choice 时的选项文字

    bool isRange() const noexcept { return kind == Kind::range; }
};

/** 参数分组（编辑器的分类页签）。 */
struct DanmakuParameterGroup
{
    juce::String id;
    juce::String title;
    juce::String subtitle;
    std::vector<DanmakuParameter> params;
};

/** 一份可保存的弹幕生成规则：名称 + 主/次色 + 参数集合。 */
class DanmakuPattern
{
public:
    juce::String id;   // 文件 / typeId 使用的标识（由名称净化而来，加载时取自文件名）
    juce::String name; // 用户可见名称
    juce::Colour colour  { 0xff5cf2e0 };
    juce::Colour colour2 { 0xff9d7bff };
    std::map<juce::String, float> params;

    //==============================================================================
    static const std::vector<DanmakuParameterGroup>& getSchema();
    static const DanmakuParameter* findParameter (const juce::String& paramId);
    static juce::String maxId (const juce::String& paramId) { return paramId + "#max"; }

    static DanmakuPattern makeDefault();

    /** 补齐缺失的参数（以 Schema 默认值填充）。 */
    void ensureDefaults();

    float get (const juce::String& paramId, float fallback = 0.0f) const;
    void set (const juce::String& paramId, float value);

    bool getBool (const juce::String& paramId) const { return get (paramId) > 0.5f; }
    int getChoice (const juce::String& paramId) const { return (int) std::round (get (paramId)); }

    std::pair<float, float> getRange (const juce::String& paramId) const;
    void setRange (const juce::String& paramId, float low, float high);

    //==============================================================================
    juce::var toJson() const;
    bool fromJson (const juce::var& state);

    /** 多行中文规则概要（编辑器右侧与提示用）。 */
    juce::String describe() const;

    friend bool operator== (const DanmakuPattern& a, const DanmakuPattern& b);
    friend bool operator!= (const DanmakuPattern& a, const DanmakuPattern& b) { return ! (a == b); }
};

} // namespace ms
