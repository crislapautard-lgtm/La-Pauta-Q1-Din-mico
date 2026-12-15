#pragma once
#include "PluginProcessor.h"
#include "Ui/BandPanel.h"
#include "Ui/Look.h"

class EqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EqEditor (EqProcessor&);
    ~EqEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    // Para las pruebas: selecciona una banda y avanza un cuadro.
    void selectBand (BandPtr b) { selection.select (std::move (b)); }
    void refreshNow() { timerCallback(); }

private:
    // Contenido a tamano fijo; el editor lo escala al redimensionar.
    struct Content : juce::Component
    {
        void paint (juce::Graphics&) override;
    };

    void timerCallback() override;

    EqProcessor& proc;
    PautaLook look;
    Selection selection;
    Content content;
    GraphView graph { proc, selection };
    BandPanel panel { proc, selection };
    juce::ComboBox analyzer, scale;
    juce::Slider output;
    juce::Label outputLabel;
    juce::ToggleButton bypass { "Bypass" }, linearPhase { "Fase lineal" };
    juce::TooltipWindow tooltips { this, 700 };
};
