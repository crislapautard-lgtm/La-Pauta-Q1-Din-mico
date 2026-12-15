#pragma once
#include "Theme.h"

// Estilo propio de los controles.
struct PautaLook : juce::LookAndFeel_V4
{
    PautaLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override    { return ui::font (14.0f); }
    juce::Font getPopupMenuFont() override                   { return ui::font (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return ui::font (13.5f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};
