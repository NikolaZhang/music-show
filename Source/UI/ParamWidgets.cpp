#include "ParamWidgets.h"
#include "AppLookAndFeel.h"

namespace ms
{

//==============================================================================
ColourSelectorBox::ColourSelectorBox (juce::Colour initialColour)
    : selector (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders)
{
    selector.setCurrentColour (initialColour, juce::dontSendNotification);
    selector.addChangeListener (this);
    addAndMakeVisible (selector);
    setSize (280, 340);
}

ColourSelectorBox::~ColourSelectorBox()
{
    selector.removeChangeListener (this);
}

void ColourSelectorBox::resized()
{
    selector.setBounds (getLocalBounds().reduced (4));
}

void ColourSelectorBox::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (onChange != nullptr)
        onChange (selector.getCurrentColour());
}

//==============================================================================
ColourSwatchButton::ColourSwatchButton()
    : juce::Button ("颜色")
{
    onClick = [this]
    {
        if (onRequestColour != nullptr)
            onRequestColour();
    };
}

void ColourSwatchButton::setSwatchColour (juce::Colour newColour)
{
    swatch = newColour;
    repaint();
}

void ColourSwatchButton::setCaption (const juce::String& newCaption)
{
    caption = newCaption;
    repaint();
}

void ColourSwatchButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const auto radius = juce::jmin (9.0f, bounds.getHeight() * 0.30f);

    g.setColour (down ? juce::Colour (0xff0c1424) : (highlighted ? juce::Colour (0xff142036) : juce::Colour (0xff0e1728)));
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (highlighted ? juce::Colour (0xff3d6d8f) : juce::Colour (0xff263550));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    const auto swatchArea = bounds.reduced (5.0f).removeFromLeft (22.0f);
    g.setColour (swatch);
    g.fillRoundedRectangle (swatchArea, 5.0f);
    g.setColour (juce::Colours::white.withAlpha (0.20f));
    g.drawRoundedRectangle (swatchArea.reduced (0.5f), 5.0f, 1.0f);

    g.setColour (ui::textPrimary());
    g.setFont (uiFont (12.5f));
    g.drawText (caption, bounds.withTrimmedLeft (34.0f),
                juce::Justification::centredLeft, true);
}

//==============================================================================
RangeSliderControl::RangeSliderControl()
{
    slider.setSliderStyle (juce::Slider::TwoValueHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.onValueChange = [this]
    {
        updateLabel();

        if (onValueChanged != nullptr)
            onValueChanged();
    };
    addAndMakeVisible (slider);

    valueLabel.setFont (uiFont (11.0f));
    valueLabel.setColour (juce::Label::textColourId, ui::textSecondary());
    valueLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (valueLabel);
}

void RangeSliderControl::configure (double minValue, double maxValue, double valueMin, double valueMax,
                                    const juce::String& suffixText, double step, int labelWidth)
{
    // 配置期间屏蔽回调，避免刷新控件时触发参数写回
    auto savedCallback = slider.onValueChange;
    slider.onValueChange = nullptr;

    suffix = suffixText;
    valueLabelWidth = labelWidth;
    slider.setRange (minValue, maxValue, step);
    slider.setMinValue (valueMin, juce::dontSendNotification);
    slider.setMaxValue (valueMax, juce::dontSendNotification);
    slider.onValueChange = savedCallback;

    updateLabel();
    resized();
}

void RangeSliderControl::resized()
{
    auto area = getLocalBounds();
    valueLabel.setBounds (area.removeFromRight (valueLabelWidth));
    slider.setBounds (area);
}

void RangeSliderControl::updateLabel()
{
    valueLabel.setText (juce::String (slider.getMinValue(), 2) + "~"
                            + juce::String (slider.getMaxValue(), 2) + suffix,
                        juce::dontSendNotification);
}

} // namespace ms
