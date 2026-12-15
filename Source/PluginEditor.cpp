#include "PluginEditor.h"

using namespace ui;

void EqEditor::Content::paint (juce::Graphics& g)
{
    g.setColour (ui::header);
    g.fillRect (0, 0, getWidth(), headerH);
    g.setColour (line);
    g.fillRect (0, headerH - 1, getWidth(), 1);

    g.setColour (accent);
    g.fillRoundedRectangle (16.0f, 15.0f, 5.0f, 22.0f, 2.5f);
    g.setFont (font (21.0f, true));
    g.setColour (textMain);
    g.drawText ("LA PAUTA", 30, 0, 112, headerH, juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText (juce::String (juce::CharPointer_UTF8 ("Q1 DIN\xc3\x81MICO")), 142, 0, 180, headerH, juce::Justification::centredLeft);
}

EqEditor::EqEditor (EqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.setSize (baseW, baseH);

    analyzer.addItemList ({ "Analizador: entrada+salida", "Analizador: salida", "Analizador: apagado" }, 1);
    analyzer.setSelectedItemIndex (proc.analyzerMode, juce::dontSendNotification);
    analyzer.onChange = [this] { proc.analyzerMode = analyzer.getSelectedItemIndex(); proc.changed(); };
    analyzer.setTooltip ("Apagarlo ahorra CPU");
    scale.addItem (juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + "12 dB", 12);
    scale.addItem (juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + "18 dB", 18);
    scale.addItem (juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + "30 dB", 30);
    scale.setSelectedId (proc.dbRange, juce::dontSendNotification);
    scale.onChange = [this] { proc.dbRange = scale.getSelectedId(); proc.changed(); graph.rangeChanged(); };
    scale.setTooltip (juce::String (juce::CharPointer_UTF8 ("Escala vertical de la gr\xc3\xa1" "fica")));

    bypass.setColour (juce::ToggleButton::tickColourId, cut);
    linearPhase.setColour (juce::ToggleButton::tickColourId, teal);
    bypass.onClick = [this] { proc.bypass = bypass.getToggleState(); proc.changed(); };
    linearPhase.onClick = [this] { proc.setLinear (linearPhase.getToggleState()); };

    output.setSliderStyle (juce::Slider::LinearHorizontal);
    output.setTextBoxStyle (juce::Slider::TextBoxRight, false, 68, 22);
    output.setRange (-24, 24, 0.1);
    output.textFromValueFunction = [] (double v) { return formatDb (v); };
    output.setDoubleClickReturnValue (true, 0.0);
    output.setValue (proc.outputGain.load(), juce::dontSendNotification);
    output.updateText();
    output.onValueChange = [this] { proc.outputGain = (float) output.getValue(); proc.changed(); };
    outputLabel.setText ("Salida", juce::dontSendNotification);
    outputLabel.setFont (font (13.0f));
    outputLabel.setJustificationType (juce::Justification::centredRight);

    for (auto* c : std::initializer_list<juce::Component*> { &graph, &panel, &analyzer, &scale, &linearPhase,
                                                            &outputLabel, &output, &bypass })
        content.addAndMakeVisible (c);

    graph.setBounds (0, headerH, baseW, baseH - headerH - panelH);
    panel.setBounds (0, baseH - panelH, baseW, panelH);
    analyzer.setBounds (322, 12, 212, 28);
    scale.setBounds (542, 12, 92, 28);
    linearPhase.setBounds (642, 12, 102, 28);
    outputLabel.setBounds (748, 12, 54, 28);
    output.setBounds (802, 12, 188, 28);
    bypass.setBounds (998, 12, 88, 28);

    selection.onSelect = [this] { panel.refresh(); graph.repaint(); };
    selection.onEdit = [this] { panel.refresh(); };
    const auto list = proc.getBands();
    selection.select (list->empty() ? nullptr : list->front());

    // Redimensionable manteniendo las proporciones; el tamano se guarda con el proyecto.
    const int width = juce::jlimit (880, 1980, proc.uiWidth.load());
    setResizable (true, true);
    setResizeLimits (880, 544, 1980, 1224);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (width, juce::roundToInt (width * (double) baseH / baseW));
    sendLookAndFeelChange(); // aplica el estilo tambien a las cajas de texto
    startTimerHz (30);
}

EqEditor::~EqEditor() { stopTimer(); setLookAndFeel (nullptr); }

void EqEditor::paint (juce::Graphics& g) { g.fillAll (ui::background); }

void EqEditor::resized()
{
    const float s = juce::jmin ((float) getWidth() / baseW, (float) getHeight() / baseH);
    content.setTransform (juce::AffineTransform::scale (s)
                              .translated ((getWidth() - baseW * s) * 0.5f, (getHeight() - baseH * s) * 0.5f));
    proc.uiWidth = getWidth();
}

void EqEditor::timerCallback()
{
    const auto list = proc.getBands();
    if (selection.band && std::find (list->begin(), list->end(), selection.band) == list->end())
        selection.select (list->empty() ? nullptr : list->front());
    if (! output.isMouseButtonDown()) output.setValue (proc.outputGain.load(), juce::dontSendNotification);
    bypass.setToggleState (proc.bypass.load(), juce::dontSendNotification);
    linearPhase.setToggleState (proc.linear.load(), juce::dontSendNotification);
    graph.tick();
    panel.tick();
}
