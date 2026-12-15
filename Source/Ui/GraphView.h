#pragma once
#include "Spectrum.h"
#include "Theme.h"
#include <functional>

// Banda seleccionada, compartida entre la grafica y el panel.
struct Selection
{
    BandPtr band;
    std::function<void()> onSelect, onEdit;
    void select (BandPtr b) { band = std::move (b); if (onSelect) onSelect(); }
    void edited() { if (onEdit) onEdit(); }
};

// Grafica: rejilla (cacheada), analizador, curvas y puntos de control.
class GraphView : public juce::Component
{
public:
    GraphView (EqProcessor&, Selection&);
    void tick();                 // 30 veces por segundo
    void rangeChanged();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    float xFor (double hz) const;
    float yFor (double db) const;
    double hzFor (float x) const;

private:
    enum class Drag { none, band, range };

    double range() const { return (double) proc.dbRange.load(); }
    double dbPerPixel() const;
    juce::Point<float> nodeFor (const eq::Band&) const;
    juce::Point<float> rangeHandleFor (const eq::Band&) const;
    BandPtr hit (juce::Point<float>) const;
    bool onRangeHandle (juce::Point<float>) const;
    juce::uint64 signature() const;
    const juce::Image& gridImage (juce::Graphics&);
    void drawGrid (juce::Graphics&) const;
    void drawSpectrum (juce::Graphics&, const Spectrum&, juce::Colour, bool fill, bool stroke);
    void drawBands (juce::Graphics&, const BandList&);
    void drawNodes (juce::Graphics&, const BandList&);
    void drawTag (juce::Graphics&, const eq::Band&);

    EqProcessor& proc;
    Selection& selection;
    juce::Image gridCache;
    float gridScale = 1.0f;
    int gridRange = 0;
    BandPtr hovered;
    Drag drag = Drag::none;
    juce::Point<float> lastDrag, dragNode;
    juce::uint64 lastSignature = 0;

    juce::dsp::FFT fft { Spectrum::order };
    juce::dsp::WindowingFunction<float> window { (size_t) Spectrum::size, juce::dsp::WindowingFunction<float>::hann, false };
    Spectrum pre, post, side;

    std::vector<float> columns;  // posicion x de cada punto de curva
    std::vector<double> warp;    // tan(pi f / sr) de cada columna
    double warpRate = 0;
    void updateColumns();
};
