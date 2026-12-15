#include "Look.h"

using namespace ui;

PautaLook::PautaLook()
{
    setColour (juce::Slider::textBoxTextColourId, textMain);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, teal.withAlpha (0.4f));
    setColour (juce::Label::textColourId, textDim);
    setColour (juce::Label::textWhenEditingColourId, textMain);
    setColour (juce::TextEditor::textColourId, textMain);
    setColour (juce::ComboBox::textColourId, textMain);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, textMain);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, line);
    setColour (juce::TextButton::textColourOffId, textMain);
    setColour (juce::TooltipWindow::backgroundColourId, control);
    setColour (juce::TooltipWindow::textColourId, textMain);
}

void PautaLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const float angle = start + pos * (end - start), alpha = s.isEnabled() ? 1.0f : 0.3f;
    // Los controles bipolares (ganancia, rango) se llenan desde el centro.
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? (start + end) * 0.5f : start;

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius - 2, radius - 2, 0, start, end, true);
    value.addCentredArc (centre.x, centre.y, radius - 2, radius - 2, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (line.withAlpha (alpha));
    g.strokePath (track, stroke);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (alpha));
    g.strokePath (value, stroke);

    const auto body = juce::Rectangle<float> (2 * radius - 13, 2 * radius - 13).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b4458).withAlpha (alpha), centre.x, body.getY(),
                                             juce::Colour (0xff1c212d).withAlpha (alpha), centre.x, body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (juce::Colours::white.withAlpha (s.isMouseOverOrDragging() ? 0.3f : 0.08f));
    g.drawEllipse (body, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -body.getHeight() * 0.5f + 3.0f, 3.0f, body.getHeight() * 0.28f, 1.5f);
    g.setColour (textMain.withAlpha (alpha));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void PautaLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                  juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + h * 0.5f, centre = (float) x + w * 0.5f;
    g.setColour (line);
    g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);
    g.setColour (accent);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (centre, pos), cy - 2.0f, juce::jmax (centre, pos), cy + 2.0f));
    g.setColour (textMain);
    g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ pos, cy }));
}

void PautaLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.35f;
    const auto colour = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour ((on ? colour.withAlpha (0.2f) : control).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour ((on ? colour : over ? textDim : line).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 7.0f, 1.2f);
    g.setColour ((on ? textMain : textDim).withMultipliedAlpha (alpha));
    g.setFont (font (13.5f, on));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void PautaLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (1.0f);
    const float alpha = c.isEnabled() ? 1.0f : 0.35f;
    g.setColour (control.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour ((c.isMouseOver (true) ? textDim : line).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 7.0f, 1.2f);
    juce::Path arrow;
    arrow.addTriangle ((float) w - 17, h * 0.42f, (float) w - 8, h * 0.42f, (float) w - 12.5f, h * 0.62f);
    g.setColour (textDim.withMultipliedAlpha (alpha));
    g.fillPath (arrow);
}

void PautaLook::positionComboBoxText (juce::ComboBox& c, juce::Label& label)
{
    label.setBounds (3, 1, c.getWidth() - 21, c.getHeight() - 2);
    label.setFont (getComboBoxFont (c));
}

void PautaLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float alpha = b.isEnabled() ? 1.0f : 0.35f;
    g.setColour ((down ? line.brighter (0.2f) : over ? line : control).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (line.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 7.0f, 1.2f);
}
