#pragma once

#include "../VisualizerLayer.h"
#include "../DanmakuPattern.h"
#include "../DanmakuEngine.h"
#include "../DanmakuGame.h"

namespace ms
{

/** 由用户保存的弹幕规则驱动的可视化图层（typeId = "danmaku_" + pattern.id），附带自机躲避玩法。 */
class DanmakuLayer final : public VisualizerLayer
{
public:
    explicit DanmakuLayer (DanmakuPattern patternToUse);

    juce::String getTypeId() const override;
    juce::String getDisplayName() const override { return pattern.name; }
    juce::Colour getDefaultColour() const override { return pattern.colour; }
    std::vector<LayerParameter> getParameters() const override;
    void render (juce::Graphics& g, const VisualContext& context) override;

    void initialiseDefaults() override;
    void copySettingsFrom (const VisualizerLayer& other) override;
    std::unique_ptr<VisualizerLayer> cloneLayer() const override;

    const DanmakuPattern& getPattern() const noexcept { return pattern; }
    const DanmakuGame& getGame() const noexcept { return game; }

private:
    DanmakuPattern pattern;
    DanmakuEngine engine;
    DanmakuGame game;
    DanmakuKeyboardInput keyboard;
};

} // namespace ms
