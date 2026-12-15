#pragma once
#include "GraphView.h"

// Nivel del detector (frente al umbral) y reduccion / realce de ganancia.
class DynamicsMeter : public juce::Component
{
public:
    void set (bool active, float levelDb, float thresholdDb, float changeDb);
    void paint (juce::Graphics&) override;

private:
    bool on = false;
    float level = -100.0f, threshold = -30.0f, change = 0.0f;
};

// Controles de la banda seleccionada.
class BandPanel : public juce::Component
{
public:
    BandPanel (EqProcessor&, Selection&);
    void refresh();   // cambia la seleccion o sus valores
    void tick();      // medidores
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum Knob { freq, gain, q, threshold, rangeKnob, attack, release, numKnobs };
    void setupKnob (Knob, const juce::String& name, double lo, double hi, double mid, double reset);
    void step (int direction);
    std::atomic<float>& target (Knob) const;

    EqProcessor& proc;
    Selection& selection;
    juce::Slider knobs[numKnobs];
    juce::Label labels[numKnobs];
    juce::ComboBox type, channel, slope;
    juce::ToggleButton enabled { "Activa" }, dynamic { juce::String (juce::CharPointer_UTF8 ("Din\xc3\xa1mica")) },
                       sidechain { "Side chain" };
    juce::TextButton previous { "<" }, next { ">" }, remove { "Borrar" };
    DynamicsMeter meter;
    juce::String title;
    juce::Colour colour = ui::accent;
    float shownChange = 0.0f;
};
