#pragma once
#include "PluginProcessor.h"

struct Spectrum
{
    static constexpr int size = 4096;
    std::array<float, size> ring {};
    std::array<float, size * 2> work {};
    std::array<float, size / 2> db;
    int pos = 0;
    Spectrum() { db.fill (-100.0f); }
    void update (ScopeFifo&, juce::dsp::FFT&, juce::dsp::WindowingFunction<float>&);
};

// Estilo propio de los controles.
struct PautaLook : juce::LookAndFeel_V4
{
    PautaLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

class EqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EqEditor (EqProcessor&);
    ~EqEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> graph() const;
    float xFor (double hz) const;
    float yFor (double db) const;
    double hzFor (float x) const;
    double dbFor (float y) const;
    BandPtr hit (juce::Point<float>) const;
    void select (BandPtr);
    void refresh();
    void setupKnob (int, const juce::String&, double lo, double hi, double mid, const juce::String&);

    EqProcessor& proc;
    PautaLook look;
    BandPtr selected;
    bool dragging = false;

    juce::Slider knobs[7], output;
    juce::Label labels[7], outputLabel;
    juce::ComboBox type, channel, slope;
    juce::ToggleButton enabled { "Activa" }, dynamic { "Dinamica" }, sidechain { "Side chain" }, bypass { "Bypass" }, linearPhase { "Fase lineal" };
    juce::TextButton remove { "Borrar banda" };

    juce::dsp::FFT fft { 12 };
    juce::dsp::WindowingFunction<float> window { Spectrum::size, juce::dsp::WindowingFunction<float>::hann };
    Spectrum pre, post, side;
};
