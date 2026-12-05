#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff17151f), accent (0xffffc43d), purple (0xff8e5bd9);
constexpr double minHz = 20.0, maxHz = 20000.0, maxDb = 30.0;
juce::Colour channelColour (int c)
{
    const juce::uint32 cols[] = { 0xffffc43d, 0xff49c6ff, 0xffff6b6b, 0xff6ee7a0, 0xffe58cff };
    return juce::Colour (cols[juce::jlimit (0, 4, c)]);
}
}

void Spectrum::update (ScopeFifo& f, juce::dsp::FFT& fft, juce::dsp::WindowingFunction<float>& w)
{
    f.pull ([this] (float s) { ring[(size_t) pos] = s; pos = (pos + 1) % size; });
    work.fill (0.0f);
    for (int i = 0; i < size; ++i) work[(size_t) i] = ring[(size_t) ((pos + i) % size)];
    w.multiplyWithWindowingTable (work.data(), size);
    fft.performFrequencyOnlyForwardTransform (work.data());
    for (size_t i = 0; i < db.size(); ++i)
    {
        const float v = juce::Decibels::gainToDecibels (work[i] * 4.0f / size, -100.0f);
        db[i] = juce::jmax (v, db[i] - 2.0f);
    }
}

EqEditor::EqEditor (EqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    look.setColour (juce::Slider::rotarySliderFillColourId, accent);
    look.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    setLookAndFeel (&look);

    setupKnob (0, "Frecuencia", minHz, maxHz, 1000, " Hz");
    setupKnob (1, "Ganancia", -30, 30, 0, " dB");
    setupKnob (2, "Q", 0.1, 30, 1, "");
    setupKnob (3, "Umbral", -80, 0, -30, " dB");
    setupKnob (4, "Rango din.", -30, 30, 0, " dB");
    setupKnob (5, "Ataque", 0.1, 300, 20, " ms");
    setupKnob (6, "Release", 5, 2000, 150, " ms");

    type.addItemList ({ "Campana", "Shelf graves", "Shelf agudos", "Corte graves", "Corte agudos", "Notch" }, 1);
    channel.addItemList ({ "Estereo", "Solo L", "Solo R", "Mid", "Side" }, 1);
    slope.addItemList ({ "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1);
    type.onChange    = [this] { if (selected) { selected->type = type.getSelectedItemIndex(); proc.changed(); refresh(); } };
    channel.onChange = [this] { if (selected) { selected->channel = channel.getSelectedItemIndex(); proc.changed(); } };
    slope.onChange   = [this] { if (selected) { selected->slope = slope.getSelectedItemIndex(); proc.changed(); } };
    enabled.onClick   = [this] { if (selected) { selected->enabled = enabled.getToggleState(); proc.changed(); } };
    dynamic.onClick   = [this] { if (selected) { selected->dynamic = dynamic.getToggleState(); proc.changed(); refresh(); } };
    sidechain.onClick = [this] { if (selected) { selected->sidechain = sidechain.getToggleState(); proc.changed(); } };
    bypass.onClick    = [this] { proc.bypass = bypass.getToggleState(); proc.changed(); };
    linearPhase.onClick = [this] { proc.setLinear (linearPhase.getToggleState()); };
    remove.onClick    = [this] { if (selected) { proc.removeBand (selected); select (nullptr); } };

    for (auto* c : std::initializer_list<juce::Component*> { &type, &channel, &slope, &enabled, &dynamic,
                                                            &sidechain, &bypass, &linearPhase, &remove, &output, &outputLabel })
        addAndMakeVisible (c);

    output.setSliderStyle (juce::Slider::LinearHorizontal);
    output.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    output.setRange (-24, 24, 0.1);
    output.setTextValueSuffix (" dB");
    output.setValue (proc.outputGain.load(), juce::dontSendNotification);
    output.onValueChange = [this] { proc.outputGain = (float) output.getValue(); proc.changed(); };
    outputLabel.setText ("Salida", juce::dontSendNotification);

    setResizable (true, true);
    setResizeLimits (860, 520, 1920, 1200);
    setSize (980, 600);
    select (nullptr);
    startTimerHz (30);
}

EqEditor::~EqEditor() { stopTimer(); setLookAndFeel (nullptr); }

void EqEditor::setupKnob (int i, const juce::String& name, double lo, double hi, double mid, const juce::String& suffix)
{
    auto& k = knobs[i];
    juce::NormalisableRange<double> range (lo, hi);
    if (lo > 0 || i == 3) range.setSkewForCentre (mid);
    k.setNormalisableRange (range);
    k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.textFromValueFunction = [suffix] (double v) { return juce::String (v, std::abs (v) >= 100 ? 0 : 2) + suffix; };
    k.onValueChange = [this, i]
    {
        if (! selected) return;
        std::atomic<float>* targets[] = { &selected->freq, &selected->gain, &selected->q, &selected->threshold,
                                          &selected->range, &selected->attack, &selected->release };
        *targets[i] = (float) knobs[i].getValue();
        proc.changed();
    };
    labels[i].setText (name, juce::dontSendNotification);
    labels[i].setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k);
    addAndMakeVisible (labels[i]);
}

void EqEditor::select (BandPtr b) { selected = std::move (b); refresh(); }

void EqEditor::refresh()
{
    const bool has = selected != nullptr;
    const int t = has ? selected->type.load() : 0;
    const bool dynOk = has && t <= eq::HighShelf;
    for (int i = 0; i < 7; ++i)
        knobs[i].setEnabled (i < 3 ? has : dynOk && selected->dynamic.load());
    type.setEnabled (has); channel.setEnabled (has); enabled.setEnabled (has); remove.setEnabled (has);
    slope.setEnabled (has && (t == eq::LowCut || t == eq::HighCut));
    dynamic.setEnabled (dynOk); sidechain.setEnabled (dynOk);
    bypass.setToggleState (proc.bypass.load(), juce::dontSendNotification);
    linearPhase.setToggleState (proc.linear.load(), juce::dontSendNotification);
    if (! has) return;
    const float values[] = { selected->freq, selected->gain, selected->q, selected->threshold,
                             selected->range, selected->attack, selected->release };
    for (int i = 0; i < 7; ++i) knobs[i].setValue (values[i], juce::dontSendNotification);
    type.setSelectedItemIndex (t, juce::dontSendNotification);
    channel.setSelectedItemIndex (selected->channel, juce::dontSendNotification);
    slope.setSelectedItemIndex (selected->slope, juce::dontSendNotification);
    enabled.setToggleState (selected->enabled, juce::dontSendNotification);
    dynamic.setToggleState (selected->dynamic, juce::dontSendNotification);
    sidechain.setToggleState (selected->sidechain, juce::dontSendNotification);
}

juce::Rectangle<float> EqEditor::graph() const { return getLocalBounds().toFloat().withTrimmedTop (44).withTrimmedBottom (170); }
float EqEditor::xFor (double hz) const { return graph().getX() + graph().getWidth() * (float) (std::log (hz / minHz) / std::log (maxHz / minHz)); }
float EqEditor::yFor (double db) const { return graph().getCentreY() - (float) (db / maxDb) * graph().getHeight() * 0.47f; }
double EqEditor::hzFor (float x) const { return juce::jlimit (minHz, maxHz, minHz * std::pow (maxHz / minHz, (double) ((x - graph().getX()) / graph().getWidth()))); }
double EqEditor::dbFor (float y) const { return juce::jlimit (-maxDb, maxDb, (double) ((graph().getCentreY() - y) / (graph().getHeight() * 0.47f)) * maxDb); }

BandPtr EqEditor::hit (juce::Point<float> p) const
{
    const auto list = proc.getBands();
    for (auto it = list->rbegin(); it != list->rend(); ++it)
        if (p.getDistanceFrom ({ xFor ((*it)->freq), yFor ((*it)->gain) }) < 12.0f) return *it;
    return nullptr;
}

void EqEditor::mouseDown (const juce::MouseEvent& e)
{
    if (! graph().contains (e.position)) return;
    auto b = hit (e.position);
    select (b);
    if (b && e.mods.isPopupMenu()) { proc.removeBand (b); select (nullptr); return; }
    dragging = b != nullptr;
}

void EqEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! graph().contains (e.position) || e.mods.isPopupMenu() || hit (e.position)) return;
    const double hz = hzFor (e.position.x);
    const int t = hz < 35 ? eq::LowCut : hz > 14000 ? eq::HighCut : eq::Bell;
    select (proc.addBand ((float) hz, t == eq::Bell ? (float) dbFor (e.position.y) : 0.0f, t));
}

void EqEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || ! selected) return;
    selected->freq = (float) hzFor (e.position.x);
    const int t = selected->type;
    if (t <= eq::HighShelf) selected->gain = (float) dbFor (e.position.y);
    proc.changed();
    refresh();
}

void EqEditor::mouseUp (const juce::MouseEvent&) { dragging = false; }

void EqEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! selected || ! graph().contains (e.position)) return;
    selected->q = juce::jlimit (0.1f, 30.0f, selected->q.load() * std::pow (2.0f, w.deltaY));
    proc.changed();
    refresh();
}

void EqEditor::timerCallback()
{
    pre.update (proc.preScope, fft, window);
    post.update (proc.postScope, fft, window);
    side.update (proc.scScope, fft, window);
    const auto list = proc.getBands();
    if (selected && std::find (list->begin(), list->end(), selected) == list->end()) select (nullptr);
    output.setValue (proc.outputGain.load(), juce::dontSendNotification);
    bypass.setToggleState (proc.bypass.load(), juce::dontSendNotification);
    linearPhase.setToggleState (proc.linear.load(), juce::dontSendNotification);
    repaint (graph().toNearestInt());
}

void EqEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent);
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("LA PAUTA  Q1 DIN\xc3\x81MICO")), 16, 0, 340, 44, juce::Justification::centredLeft);

    const auto area = graph();
    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2438), 0, area.getY(), juce::Colour (0xff100e16), 0, area.getBottom(), false));
    g.fillRect (area);

    g.setFont (12.0f);
    for (double hz : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawVerticalLine ((int) xFor (hz), area.getY(), area.getBottom());
        g.setColour (juce::Colours::grey);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000) + "k" : juce::String (hz),
                    (int) xFor (hz) + 2, (int) area.getBottom() - 16, 40, 14, juce::Justification::left);
    }
    for (int db = -24; db <= 24; db += 6)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.25f : 0.07f));
        g.drawHorizontalLine ((int) yFor (db), area.getX(), area.getRight());
        g.setColour (accent.withAlpha (0.7f));
        g.drawText (juce::String (db), (int) area.getRight() - 30, (int) yFor (db) - 7, 26, 14, juce::Justification::right);
    }

    const double sr = proc.rate.load();
    auto drawSpectrum = [&] (const Spectrum& s, juce::Colour c, bool fill)
    {
        juce::Path path;
        path.startNewSubPath (area.getX(), area.getBottom());
        for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
        {
            const double bin = juce::jlimit (0.0, Spectrum::size / 2 - 2.0, hzFor (x) * Spectrum::size / sr);
            const int i = (int) bin;
            const float v = s.db[(size_t) i] + (float) (bin - i) * (s.db[(size_t) i + 1] - s.db[(size_t) i]);
            path.lineTo (x, juce::jmap (v, -100.0f, 0.0f, area.getBottom(), area.getY()));
        }
        path.lineTo (area.getRight(), area.getBottom());
        g.setColour (c);
        if (fill) g.fillPath (path); else g.strokePath (path, juce::PathStrokeType (1.2f));
    };
    drawSpectrum (pre, juce::Colours::white.withAlpha (0.10f), true);
    drawSpectrum (post, purple.withAlpha (0.45f), true);
    drawSpectrum (side, juce::Colour (0x8849c6ff), false);

    const auto list = proc.getBands();
    auto curve = [&] (auto&& fn)
    {
        juce::Path path;
        for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
        {
            const float y = yFor (juce::jlimit (-60.0, 60.0, (double) fn (hzFor (x))));
            if (path.isEmpty()) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        return path;
    };

    // Curva total por lado: L (azul) y R (rojo). Las bandas M/S se ven por separado.
    for (int side_ : { (int) eq::Left, (int) eq::Right })
    {
        g.setColour (channelColour (side_));
        g.strokePath (curve ([&] (double hz)
        {
            double sum = 0;
            for (auto& b : *list)
                if (b->enabled && (b->channel == eq::Stereo || b->channel == side_))
                    sum += b->responseDb (hz, sr, b->liveGain);
            return sum;
        }), juce::PathStrokeType (2.0f));
    }

    if (selected)
    {
        g.setColour (channelColour (selected->channel).withAlpha (0.8f));
        g.strokePath (curve ([&] (double hz) { return selected->responseDb (hz, sr, selected->liveGain); }),
                      juce::PathStrokeType (1.0f));
    }

    int number = 1;
    for (auto& b : *list)
    {
        const juce::Point<float> p (xFor (b->freq), yFor (b->gain));
        const auto c = channelColour (b->channel).withAlpha (b->enabled ? 1.0f : 0.35f);
        g.setColour (c);
        g.fillEllipse (juce::Rectangle<float> (18, 18).withCentre (p));
        if (b == selected) { g.setColour (juce::Colours::white); g.drawEllipse (juce::Rectangle<float> (24, 24).withCentre (p), 2.0f); }
        if (b->dynamic) { g.setColour (c); g.drawLine (p.x, p.y, p.x, yFor (b->gain + b->range), 1.5f); }
        g.setColour (juce::Colours::black);
        g.drawText (juce::String (number++), juce::Rectangle<float> (24, 18).withCentre (p), juce::Justification::centred);
    }

    if (selected)
    {
        const float hz = selected->freq;
        auto tag = juce::Rectangle<float> (72, 20).withCentre ({ xFor (hz), yFor (selected->gain) - 24 });
        g.setColour (accent);
        g.fillRoundedRectangle (tag, 4);
        g.setColour (juce::Colours::black);
        g.drawText (hz >= 1000 ? juce::String (hz / 1000, 2) + " kHz" : juce::String ((int) hz) + " Hz", tag, juce::Justification::centred);
    }

    if (list->empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText ("Doble clic para crear una banda  |  Rueda = Q  |  Clic derecho = borrar", area, juce::Justification::centred);
    }
    g.restoreState();
}

void EqEditor::resized()
{
    auto top = getLocalBounds().removeFromTop (44).reduced (10, 8);
    bypass.setBounds (top.removeFromRight (90));
    output.setBounds (top.removeFromRight (240));
    outputLabel.setBounds (top.removeFromRight (60));
    linearPhase.setBounds (top.removeFromRight (120));

    auto panel = getLocalBounds().removeFromBottom (170).reduced (10);
    auto row = panel.removeFromTop (30);
    const int w = row.getWidth() / 7;
    for (auto* c : std::initializer_list<juce::Component*> { &type, &channel, &slope, &enabled, &dynamic, &sidechain, &remove })
        c->setBounds (row.removeFromLeft (w).reduced (4, 2));
    panel.removeFromTop (6);
    const int kw = panel.getWidth() / 7;
    for (int i = 0; i < 7; ++i)
    {
        auto cell = panel.removeFromLeft (kw);
        labels[i].setBounds (cell.removeFromTop (18));
        knobs[i].setBounds (cell);
    }
}
