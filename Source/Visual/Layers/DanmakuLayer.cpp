#include "DanmakuLayer.h"
#include <cmath>

namespace ms
{

namespace
{

/** 弹幕图层的层参数（显示在「层设置 → 显示参数」中，随预设 / 会话一起保存）。
    水平 / 垂直位置覆盖规则的发射源基准位置（默认跟随规则自身设置），
    其余为躲避玩法 / 弹幕游戏参数。 */
std::vector<LayerParameter> makeDanmakuParameters (const DanmakuPattern& pattern)
{
    const auto baseX = juce::jlimit (0.0f, 1.0f, pattern.get ("posX"));
    const auto baseY = juce::jlimit (0.0f, 1.0f, pattern.get ("posY"));

    return {
        { "posX",      "水平位置", 0.0f,  1.0f,  baseX, false, {} },
        { "posY",      "垂直位置", 0.0f,  1.0f,  baseY, false, {} },
        { "dodge",     "弹幕游戏", 0.0f,  1.0f,  0.0f,  true,  {} },
        { "moveSpeed", "自机速度", 0.20f, 1.20f, 0.62f, false, {} },
        { "hitbox",    "判定大小", 0.50f, 2.00f, 1.00f, false, {} },
        { "lives",     "残机数",   1.0f,  9.0f,  3.0f,  false, {} },
        { "bombs",     "灵符数",   0.0f,  9.0f,  2.0f,  false, {} }
    };
}

} // namespace

DanmakuLayer::DanmakuLayer (DanmakuPattern patternToUse)
    : pattern (std::move (patternToUse))
{
    pattern.ensureDefaults();
    engine.setPattern (pattern);
}

juce::String DanmakuLayer::getTypeId() const
{
    return danmakuTypeIdFor (pattern.id);
}

std::vector<LayerParameter> DanmakuLayer::getParameters() const
{
    return makeDanmakuParameters (pattern);
}

void DanmakuLayer::initialiseDefaults()
{
    VisualizerLayer::initialiseDefaults();
    setColour (pattern.colour);
    setColour2 (pattern.colour2);
    setGradientEnabled (pattern.getBool ("gradient"));
    // 弹幕图层默认使用规则自身的配色，显式跟随主题时可被主题主色 / 副色覆盖
    setFollowThemeColour (false);
}

void DanmakuLayer::copySettingsFrom (const VisualizerLayer& other)
{
    VisualizerLayer::copySettingsFrom (other);

    if (const auto* otherDanmaku = dynamic_cast<const DanmakuLayer*> (&other))
    {
        pattern = otherDanmaku->pattern;
        engine.setPattern (pattern);
    }
}

std::unique_ptr<VisualizerLayer> DanmakuLayer::cloneLayer() const
{
    auto copy = std::make_unique<DanmakuLayer> (pattern);
    copy->initialiseDefaults();
    copy->copySettingsFrom (*this);
    return copy;
}

void DanmakuLayer::render (juce::Graphics& g, const VisualContext& context)
{
    if (context.width <= 0 || context.height <= 0)
        return;

    AnalysisFrame silentFrame;

    if (context.frame != nullptr)
        silentFrame = *context.frame;

    // 图层位置：覆盖规则中发射源的基准位置（缺少该参数时回退到规则自身位置）
    const float posX = juce::jlimit (0.0f, 1.0f, param ("posX", pattern.get ("posX")));
    const float posY = juce::jlimit (0.0f, 1.0f, param ("posY", pattern.get ("posY")));
    const auto& enginePattern = engine.getPattern();

    if (std::abs (enginePattern.get ("posX") - posX) > 1.0e-4f
        || std::abs (enginePattern.get ("posY") - posY) > 1.0e-4f)
    {
        auto adjusted = pattern;
        adjusted.set ("posX", posX);
        adjusted.set ("posY", posY);
        engine.setPattern (adjusted);
    }

    engine.update (context.deltaSeconds, silentFrame, context.width, context.height);

    DanmakuPalette palette;
    palette.primary = getColour();
    palette.secondary = getColour2();
    palette.gradient = isGradientEnabled();

    engine.render (g, context.width, context.height, palette);

    // 弹幕游戏默认关闭（缺少该参数时同样视为关闭）；关闭时只展示弹幕，不绘制人物 / HUD / 提示
    if (param ("dodge", 0.0f) <= 0.5f)
    {
        game.invalidate();
        return;
    }

    DanmakuDodgeSettings dodgeSettings;
    dodgeSettings.moveSpeed = juce::jlimit (0.20f, 1.20f, param ("moveSpeed", 0.62f));
    dodgeSettings.hitboxScale = juce::jlimit (0.50f, 2.00f, param ("hitbox", 1.0f));
    dodgeSettings.maxLives = juce::jlimit (1, 9, (int) std::round (param ("lives", 3.0f)));
    dodgeSettings.maxBombs = juce::jlimit (0, 9, (int) std::round (param ("bombs", 2.0f)));
    game.setSettings (dodgeSettings);

    // 离线 / 导出渲染时进入待机演出：不读取键盘、不显示 HUD 与结算界面
    const bool cinematic = context.offline;
    const float aspect = (float) context.width / (float) context.height;

    DanmakuDodgeInput input;

    if (! cinematic)
        input = keyboard.poll();

    game.update (context.deltaSeconds, engine, aspect, input, palette, cinematic);
    game.render (g, context.width, context.height, palette, cinematic);
}

} // namespace ms
