#pragma once

#include <JuceHeader.h>
#include <functional>

namespace ms
{

/** 颜色选择浮层内容（配合 CallOutBox::launchAsynchronously 使用）。 */
class ColourSelectorBox final : public juce::Component,
                                private juce::ChangeListener
{
public:
    explicit ColourSelectorBox (juce::Colour initialColour);
    ~ColourSelectorBox() override;

    void resized() override;

    std::function<void (juce::Colour)> onChange;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    juce::ColourSelector selector;
};

/** 色块 + 标题的颜色按钮，点击触发 onRequestColour。 */
class ColourSwatchButton final : public juce::Button
{
public:
    ColourSwatchButton();

    void setSwatchColour (juce::Colour newColour);
    juce::Colour getSwatchColour() const noexcept { return swatch; }

    void setCaption (const juce::String& newCaption);

    std::function<void()> onRequestColour;

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;

private:
    juce::Colour swatch { 0xff4dd0e1 };
    juce::String caption { "选择颜色" };
};

/** 区间参数控件：双滑块选择上下限，右侧显示 "下限 ~ 上限" */
class RangeSliderControl final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    RangeSliderControl();

    void configure (double minValue, double maxValue, double valueMin, double valueMax,
                    const juce::String& suffixText, double step = 0.01, int labelWidth = 72);

    std::function<void()> onValueChanged;
    juce::Slider& getSlider() noexcept { return slider; }

    void resized() override;

private:
    void updateLabel();

    juce::Slider slider;
    juce::Label valueLabel;
    juce::String suffix;
    int valueLabelWidth = 72;
};

} // namespace ms
