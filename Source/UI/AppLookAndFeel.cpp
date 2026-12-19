#include "AppLookAndFeel.h"
#include "AppIcons.h"

namespace ms
{

juce::Font uiFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions ("Microsoft YaHei UI", height, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
namespace ui
{

void drawCard (juce::Graphics& g, juce::Rectangle<float> bounds, float radius)
{
    if (bounds.isEmpty())
        return;

    juce::ColourGradient gradient (panelTop(), bounds.getCentreX(), bounds.getY(),
                                   panelBottom(), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, radius);

    // 顶部柔和高光
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (bounds, radius);
        g.reduceClipRegion (clip);

        const auto highlightHeight = juce::jmin (bounds.getHeight() * 0.45f, 46.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.055f),
                                                 bounds.getCentreX(), bounds.getY(),
                                                 juce::Colours::white.withAlpha (0.0f),
                                                 bounds.getCentreX(), bounds.getY() + highlightHeight, false));
        g.fillRect (bounds.withHeight (highlightHeight));
    }

    g.setColour (panelStroke());
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
}

void drawPageBackground (juce::Graphics& g, float width, float height)
{
    // 页面底色：深蓝垂直渐变 + 两处径向柔光
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0d1526), 0.0f, 0.0f,
                                             juce::Colour (0xff070b13), 0.0f, height, false));
    g.fillAll();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0x2a4dd0e1), width * 0.22f, 0.0f,
                                             juce::Colour (0x004dd0e1), width * 0.22f + 430.0f, 0.0f, true));
    g.fillAll();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0x1ea78bfa), width * 0.86f, height * 0.92f,
                                             juce::Colour (0x00a78bfa), width * 0.86f + 380.0f, height * 0.92f, true));
    g.fillAll();
}

void drawInset (juce::Graphics& g, juce::Rectangle<float> bounds, float radius)
{
    if (bounds.isEmpty())
        return;

    g.setColour (insetFill());
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (insetStroke());
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
}

void drawPill (juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour fill,
               juce::Colour stroke, float strokeWidth)
{
    if (bounds.isEmpty())
        return;

    const auto radius = bounds.getHeight() * 0.5f;

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, radius);

    if (! stroke.isTransparent())
    {
        g.setColour (stroke);
        g.drawRoundedRectangle (bounds.reduced (strokeWidth * 0.5f), radius, strokeWidth);
    }
}

} // namespace ui

//==============================================================================
AppLookAndFeel::AppLookAndFeel()
{
    setColourScheme (getDarkColourScheme());

    setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff070b13));
    setColour (juce::DocumentWindow::textColourId, juce::Colours::white);

    setColour (juce::Label::textColourId, juce::Colour (0xffe8eef9));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff172236));
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff1c3a56));
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffdfe7f5));
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    setColour (juce::Slider::thumbColourId, juce::Colour (0xfff2f7ff));
    setColour (juce::Slider::trackColourId, juce::Colour (0xff48cfe3));
    setColour (juce::Slider::backgroundColourId, juce::Colour (0xff24324a));
    setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffe6eefb));
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0d1626));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff263550));
    setColour (juce::Slider::textBoxHighlightColourId, juce::Colour (0x554dd0e1));

    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0e1728));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffe6eefb));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff263550));
    setColour (juce::ComboBox::arrowColourId, juce::Colour (0xff8fa3c8));
    setColour (juce::ComboBox::focusedOutlineColourId, juce::Colour (0xff4dd0e1));

    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff111a2b));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffe6eefb));
    setColour (juce::PopupMenu::headerTextColourId, juce::Colour (0xff8fa3c8));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff1d3550));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);

    setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0a111e));
    setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::textColourId, juce::Colour (0xffe6eefb));

    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d1626));
    setColour (juce::TextEditor::textColourId, juce::Colour (0xffe6eefb));
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff263550));
    setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff4dd0e1));
    setColour (juce::TextEditor::highlightColourId, juce::Colour (0x664dd0e1));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);

    setColour (juce::ToggleButton::textColourId, juce::Colour (0xffe6eefb));
    setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff4dd0e1));
    setColour (juce::ToggleButton::tickDisabledColourId, juce::Colour (0xff2a3954));

    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff131d30));
    setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffe2eaf7));
    setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff2c3e5c));

    setColour (juce::ScrollBar::thumbColourId, juce::Colours::white);
    setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
}

juce::Font AppLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return uiFont (juce::jlimit (12.0f, 15.0f, (float) buttonHeight * 0.44f));
}

void AppLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const auto radius = juce::jmin (9.0f, bounds.getHeight() * 0.30f);

    auto base = backgroundColour;
    auto border = juce::Colour (0xff2a3954);

    if (shouldDrawButtonAsDown)
    {
        base = base.darker (0.14f);
    }
    else if (shouldDrawButtonAsHighlighted)
    {
        base = base.brighter (0.08f);
        border = juce::Colour (0xff3f567a);
    }

    if (! button.isEnabled())
        g.setOpacity (0.45f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (button.getToggleState() ? ui::accent().withAlpha (0.65f) : border);
    g.drawRoundedRectangle (bounds, radius, 1.0f);
}

juce::Font AppLookAndFeel::getLabelFont (juce::Label& label)
{
    if (label.getFont().getHeight() > 0.0f)
        return label.getFont();

    return uiFont (14.0f);
}

//==============================================================================
juce::Font AppLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return uiFont (12.5f);
}

void AppLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                                   int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> ((float) width, (float) height).reduced (0.5f);
    const auto radius = juce::jmin (10.0f, (float) height * 0.30f);
    const auto enabled = box.isEnabled();
    const auto active = box.isPopupActive() || isButtonDown;
    const auto hovered = active || box.isMouseOver();

    if (! enabled)
        g.setOpacity (0.45f);

    g.setColour (box.findColour (juce::ComboBox::backgroundColourId)
                   .brighter (hovered ? 0.06f : 0.0f));
    g.fillRoundedRectangle (bounds, radius);

    const auto border = active ? ui::accent().withAlpha (0.70f)
                        : hovered ? juce::Colour (0xff3d6d8f)
                                  : box.findColour (juce::ComboBox::outlineColourId);
    g.setColour (border);
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    const auto arrowColour = box.findColour (juce::ComboBox::arrowColourId);
    g.setColour (active ? ui::accentBright() : (hovered ? juce::Colours::white : arrowColour));
    const auto chevron = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ (float) width - 18.0f, (float) height * 0.5f });
    g.fillPath (createIconPath (IconGlyph::chevronDown, chevron));
}

void AppLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (12, 0, juce::jmax (0, box.getWidth() - 38), box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font AppLookAndFeel::getPopupMenuFont()
{
    return uiFont (13.5f);
}

juce::Font AppLookAndFeel::getSliderPopupFont (juce::Slider&)
{
    return uiFont (13.0f);
}

int AppLookAndFeel::getSliderThumbRadius (juce::Slider&)
{
    return 6;
}

void AppLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float minSliderPos, float maxSliderPos,
                                       juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::TwoValueHorizontal)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const auto trackHeight = 4.0f;
    const auto centreY = (float) y + (float) height * 0.5f;
    const auto trackX = (float) x;
    const auto trackRight = (float) x + (float) width;
    const auto track = juce::Rectangle<float> (trackX, centreY - trackHeight * 0.5f,
                                               juce::jmax (0.0f, trackRight - trackX), trackHeight);

    if (! slider.isEnabled())
        g.setOpacity (0.45f);

    // 轨道底色
    g.setColour (slider.findColour (juce::Slider::backgroundColourId));
    g.fillRoundedRectangle (track, trackHeight * 0.5f);

    const auto trackColour = slider.findColour (juce::Slider::trackColourId);
    const auto thumbColour = slider.findColour (juce::Slider::thumbColourId);
    const auto hovered = slider.isMouseOverOrDragging();
    const auto thumbRadius = 6.0f;

    const auto drawThumb = [&] (float cx)
    {
        const auto clampedX = juce::jlimit (trackX, trackRight, cx);

        // 外晕
        g.setColour (trackColour.withAlpha (hovered ? 0.32f : 0.22f));
        g.fillEllipse (clampedX - thumbRadius - 3.0f, centreY - thumbRadius - 3.0f,
                       (thumbRadius + 3.0f) * 2.0f, (thumbRadius + 3.0f) * 2.0f);

        // 白色滑块
        g.setColour (thumbColour);
        g.fillEllipse (clampedX - thumbRadius, centreY - thumbRadius, thumbRadius * 2.0f, thumbRadius * 2.0f);
    };

    if (style == juce::Slider::TwoValueHorizontal)
    {
        // 两值滑块：minSliderPos..maxSliderPos 之间高亮
        const auto rangeLeft = juce::jlimit (trackX, trackRight, juce::jmin (minSliderPos, maxSliderPos));
        const auto rangeRight = juce::jlimit (trackX, trackRight, juce::jmax (minSliderPos, maxSliderPos));

        if (rangeRight - rangeLeft > 0.5f)
        {
            g.setColour (trackColour);
            g.fillRoundedRectangle (rangeLeft, centreY - trackHeight * 0.5f,
                                    rangeRight - rangeLeft, trackHeight, trackHeight * 0.5f);
        }

        drawThumb (minSliderPos);
        drawThumb (maxSliderPos);
    }
    else
    {
        const auto thumbX = juce::jlimit (trackX, trackRight, sliderPos);

        if (thumbX - trackX > 0.5f)
        {
            g.setColour (trackColour);
            g.fillRoundedRectangle (trackX, centreY - trackHeight * 0.5f,
                                    juce::jmax (trackHeight, thumbX - trackX), trackHeight, trackHeight * 0.5f);
        }

        drawThumb (thumbX);
    }
}

//==============================================================================
void AppLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                       bool shouldDrawButtonAsHighlighted,
                                       bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const auto boxSize = juce::jmin (18.0f, bounds.getHeight() - 2.0f);

    if (boxSize <= 4.0f)
        return;

    const auto box = juce::Rectangle<float> (boxSize, boxSize)
                        .withCentre ({ bounds.getX() + 1.0f + boxSize * 0.5f, bounds.getCentreY() });
    const auto radius = juce::jmin (5.0f, boxSize * 0.28f);
    const auto ticked = button.getToggleState();
    const auto enabled = button.isEnabled();
    const auto hovered = shouldDrawButtonAsHighlighted && enabled;

    if (! enabled)
        g.setOpacity (0.45f);

    if (ticked)
    {
        juce::ColourGradient gradient (juce::Colour (0xff5fe6d6), box.getX(), box.getY(),
                                       juce::Colour (0xff23a7c8), box.getRight(), box.getBottom(), false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (box, radius);

        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.drawRoundedRectangle (box.reduced (0.5f), radius, 1.0f);

        auto tick = getTickShape (0.62f);
        g.setColour (juce::Colour (0xff04272f));
        g.fillPath (tick, tick.getTransformToScaleToFit (box.reduced (boxSize * 0.22f), true));
    }
    else
    {
        g.setColour (hovered ? juce::Colour (0xff16233a) : juce::Colour (0xff101a2b));
        g.fillRoundedRectangle (box, radius);

        g.setColour (juce::Colours::white.withAlpha (hovered ? 0.34f : 0.18f));
        g.drawRoundedRectangle (box.reduced (0.5f), radius, 1.2f);
    }

    g.setColour (button.findColour (juce::ToggleButton::textColourId));
    g.setFont (uiFont (juce::jmin (13.0f, bounds.getHeight() * 0.72f)));

    const auto textX = box.getRight() + 8.0f;
    g.drawText (button.getButtonText(),
                juce::Rectangle<float> (textX, bounds.getY(), juce::jmax (0.0f, bounds.getRight() - textX), bounds.getHeight()),
                juce::Justification::centredLeft, true);
}

//==============================================================================
void AppLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                    bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                                    bool isMouseOver, bool isMouseDown)
{
    if (thumbSize <= 0)
        return;

    juce::Rectangle<float> thumb;

    if (isScrollbarVertical)
        thumb = juce::Rectangle<float> ((float) x + 2.0f, (float) thumbStartPosition + 1.0f,
                                        juce::jmax (0.0f, (float) width - 4.0f), (float) thumbSize - 2.0f);
    else
        thumb = juce::Rectangle<float> ((float) thumbStartPosition + 1.0f, (float) y + 2.0f,
                                        (float) thumbSize - 2.0f, juce::jmax (0.0f, (float) height - 4.0f));

    if (thumb.isEmpty())
        return;

    const auto alpha = isMouseDown ? 0.42f : (isMouseOver ? 0.30f : 0.16f);
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

//==============================================================================
void AppLookAndFeel::drawProgressBar (juce::Graphics& g, juce::ProgressBar& progressBar,
                                      int width, int height, double progress, const juce::String& textToShow)
{
    if (progressBar.getResolvedStyle() != juce::ProgressBar::Style::linear)
    {
        juce::LookAndFeel_V4::drawProgressBar (g, progressBar, width, height, progress, textToShow);
        return;
    }

    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.0f, 0.5f);

    if (bounds.isEmpty())
        return;

    const auto radius = bounds.getHeight() * 0.5f;

    g.setColour (juce::Colour (0xff15213a));
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);

    juce::Path clip;
    clip.addRoundedRectangle (bounds, radius);

    if (progress >= 0.0 && progress <= 1.0)
    {
        if (progress > 0.0)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (clip);

            const auto fill = bounds.withWidth (juce::jmax (bounds.getHeight(), bounds.getWidth() * (float) progress));
            g.setGradientFill (juce::ColourGradient (ui::accentBright(), bounds.getX(), 0.0f,
                                                     ui::accent(), bounds.getRight(), 0.0f, false));
            g.fillRect (fill);
        }
    }
    else
    {
        // 未知进度：来回滚动的光条
        const auto t = (float) (juce::Time::getMillisecondCounter() % 1600) / 1600.0f;
        const auto stripeWidth = bounds.getWidth() * 0.28f;
        const auto stripe = juce::Rectangle<float> (bounds.getX() - stripeWidth + (bounds.getWidth() + stripeWidth) * t,
                                                    bounds.getY(), stripeWidth, bounds.getHeight());

        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (ui::accent().withAlpha (0.0f), stripe.getX(), 0.0f,
                                                 ui::accent().withAlpha (0.85f), stripe.getCentreX(), 0.0f, false));
        g.fillRect (stripe);
    }

    if (textToShow.isNotEmpty())
    {
        g.setColour (ui::textPrimary());
        g.setFont (uiFont (juce::jmin (13.0f, (float) height * 0.62f), true));
        g.drawText (textToShow, bounds, juce::Justification::centred, false);
    }
}

} // namespace ms
