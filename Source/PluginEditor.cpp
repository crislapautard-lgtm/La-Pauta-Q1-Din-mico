#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff0f1218), card (0xff191e28), line (0xff2c3444), textDim (0xff8b95a9),
                   textMain (0xffe8ecf4), accent (0xffffd166), teal (0xff4fd1c5);
constexpr double minHz = 20.0, maxHz = 20000.0, maxDb = 30.0;
constexpr int headerH = 56, panelH = 196;

juce::Colour channelColour (int c)
{
    const juce::uint32 cols[] = { 0xffffd166, 0xff5ab8ff, 0xffff6b7a, 0xff6ee7a8, 0xffc99bff };
    return juce::Colour (cols[juce::jlimit (0, 4, c)]);
}

juce::Colour bandColour (int i)
{
    const juce::uint32 cols[] = { 0xff4fd1c5, 0xffff8fa3, 0xff8ea2ff, 0xffffa65c, 0xff9be36d, 0xffd58cff, 0xff62c6ff, 0xffffd166 };
    return juce::Colour (cols[i % 8]);
}

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}
}

PautaLook::PautaLook()
{
    setColour (juce::Slider::textBoxTextColourId, textMain);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, teal);
    setColour (juce::Slider::backgroundColourId, line);
    setColour (juce::Slider::thumbColourId, textMain);
    setColour (juce::Label::textColourId, textDim);
    setColour (juce::ComboBox::textColourId, textMain);
    setColour (juce::PopupMenu::backgroundColourId, card);
    setColour (juce::PopupMenu::textColourId, textMain);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, line);
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff8f9a));
}

void PautaLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto centre = area.getCentre();
    const float angle = start + pos * (end - start), alpha = s.isEnabled() ? 1.0f : 0.3f;

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, radius - 2, radius - 2, 0, start, end, true);
    value.addCentredArc (centre.x, centre.y, radius - 2, radius - 2, 0, start, angle, true);
    const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (line.withAlpha (alpha));
    g.strokePath (track, stroke);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withAlpha (alpha));
    g.strokePath (value, stroke);

    const auto body = juce::Rectangle<float> (2 * radius - 14, 2 * radius - 14).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a4356).withAlpha (alpha), centre.x, body.getY(),
                                             juce::Colour (0xff202633).withAlpha (alpha), centre.x, body.getBottom(), false));
    g.fillEllipse (body);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -body.getHeight() * 0.5f + 3.0f, 3.0f, body.getHeight() * 0.28f, 1.5f);
    g.setColour (textMain.withAlpha (alpha));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void PautaLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.35f;
    g.setColour ((on ? teal.withAlpha (0.22f) : juce::Colour (0xff222835)).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour ((on ? teal : over ? textDim : line).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    g.setColour ((on ? textMain : textDim).withMultipliedAlpha (alpha));
    g.setFont (font (13.0f, on));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void PautaLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (1.0f);
    const float alpha = c.isEnabled() ? 1.0f : 0.35f;
    g.setColour (juce::Colour (0xff222835).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (line.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 8.0f, 1.2f);
    juce::Path arrow;
    arrow.addTriangle ((float) w - 18, h * 0.42f, (float) w - 8, h * 0.42f, (float) w - 13, h * 0.62f);
    g.setColour (textDim.withMultipliedAlpha (alpha));
    g.fillPath (arrow);
}

void PautaLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (down ? 0xff4a2630 : over ? 0xff3a222c : 0xff2a1f29));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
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
    setResizeLimits (900, 560, 1920, 1200);
    setSize (1040, 640);
    sendLookAndFeelChange(); // aplica el estilo tambien a las cajas de texto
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
    k.setColour (juce::Slider::rotarySliderFillColourId, i < 3 ? accent : teal);
    k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.textFromValueFunction = [suffix] (double v) { return (std::abs (v) >= 100 ? juce::String (juce::roundToInt (v)) : juce::String (v, 2)) + suffix; };
    k.updateText();
    k.onValueChange = [this, i]
    {
        if (! selected) return;
        std::atomic<float>* targets[] = { &selected->freq, &selected->gain, &selected->q, &selected->threshold,
                                          &selected->range, &selected->attack, &selected->release };
        *targets[i] = (float) knobs[i].getValue();
        proc.changed();
    };
    labels[i].setText (name, juce::dontSendNotification);
    labels[i].setFont (font (12.0f));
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

juce::Rectangle<float> EqEditor::graph() const { return getLocalBounds().toFloat().withTrimmedTop (headerH).withTrimmedBottom (panelH).reduced (12.0f, 0.0f); }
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
    repaint();
}

void EqEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // Cabecera
    g.setColour (accent);
    g.fillRoundedRectangle (16.0f, 18.0f, 5.0f, 22.0f, 2.5f);
    g.setFont (font (20.0f, true));
    g.setColour (textMain);
    g.drawText ("LA PAUTA", 30, 0, 110, headerH, juce::Justification::centredLeft);
    g.setColour (accent);
    g.drawText (juce::String (juce::CharPointer_UTF8 ("Q1 DIN\xc3\x81MICO")), 140, 0, 200, headerH, juce::Justification::centredLeft);

    // Tarjeta inferior de controles
    auto panel = getLocalBounds().toFloat().removeFromBottom ((float) panelH).reduced (12.0f, 10.0f);
    g.setColour (card);
    g.fillRoundedRectangle (panel, 12.0f);
    const float cell = (panel.getWidth() - 16.0f) / 7.0f;
    g.setColour (line);
    g.drawVerticalLine ((int) (panel.getX() + 8.0f + cell * 3.0f), panel.getY() + 56.0f, panel.getBottom() - 12.0f);

    const auto area = graph();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b2130), 0, area.getY(), juce::Colour (0xff12161f), 0, area.getBottom(), false));
    g.fillRoundedRectangle (area, 12.0f);

    g.saveState();
    juce::Path clip;
    clip.addRoundedRectangle (area, 12.0f);
    g.reduceClipRegion (clip);

    g.setFont (font (11.0f));
    for (double hz : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawVerticalLine ((int) xFor (hz), area.getY(), area.getBottom());
        g.setColour (textDim);
        g.drawText (hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz),
                    (int) xFor (hz) + 5, (int) area.getBottom() - 18, 40, 14, juce::Justification::left);
    }
    for (int db = -24; db <= 24; db += 6)
    {
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.16f : 0.04f));
        g.drawHorizontalLine ((int) yFor (db), area.getX(), area.getRight());
        g.setColour (textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), (int) area.getRight() - 36, (int) yFor (db) - 7, 28, 14, juce::Justification::right);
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
        if (fill)
        {
            g.setGradientFill (juce::ColourGradient (c, 0, area.getY(), c.withMultipliedAlpha (0.15f), 0, area.getBottom(), false));
            g.fillPath (path);
        }
        else
        {
            g.setColour (c);
            g.strokePath (path, juce::PathStrokeType (1.0f));
        }
    };
    drawSpectrum (pre, juce::Colour (0x30aab6cf), true);
    drawSpectrum (post, teal.withAlpha (0.42f), true);
    drawSpectrum (side, juce::Colour (0x99c99bff), false);

    const auto list = proc.getBands();
    auto curve = [&] (auto&& fn)
    {
        juce::Path path;
        bool first = true; // Path::isEmpty() no sirve aqui: ignora los puntos de inicio
        for (float x = area.getX(); x <= area.getRight() + 1.0f; x += 2.0f)
        {
            const float y = yFor (juce::jlimit (-60.0, 60.0, (double) fn (hzFor (x))));
            if (first) path.startNewSubPath (x, y); else path.lineTo (x, y);
            first = false;
        }
        return path;
    };

    // Area de color de cada banda
    int index = 0;
    for (auto& b : *list)
    {
        const auto c = bandColour (index++);
        if (! b->enabled) continue;
        auto shape = curve ([&] (double hz) { return b->responseDb (hz, sr, b->liveGain); });
        g.setColour (c.withAlpha (b == selected ? 0.85f : 0.35f));
        g.strokePath (shape, juce::PathStrokeType (1.2f));
        shape.lineTo (area.getRight() + 2.0f, yFor (0));
        shape.lineTo (area.getX(), yFor (0));
        shape.closeSubPath();
        g.setColour (c.withAlpha (b == selected ? 0.22f : 0.09f));
        g.fillPath (shape);
    }

    // Curva guia amarilla (suma de las bandas) y curvas L/R si hay bandas separadas
    auto total = [&] (double hz, int only)
    {
        double sum = 0;
        for (auto& b : *list)
        {
            const int ch = b->channel;
            if (b->enabled && (only < 0 || ch == eq::Stereo || ch == only))
                sum += b->responseDb (hz, sr, b->liveGain);
        }
        return sum;
    };
    bool separateSides = false;
    for (auto& b : *list)
        if (b->enabled && (b->channel == eq::Left || b->channel == eq::Right))
            separateSides = true;
    if (separateSides)
        for (int only : { (int) eq::Left, (int) eq::Right })
        {
            g.setColour (channelColour (only).withAlpha (0.85f));
            g.strokePath (curve ([&] (double hz) { return total (hz, only); }), juce::PathStrokeType (1.4f));
        }
    const auto guide = curve ([&] (double hz) { return total (hz, -1); });
    g.setColour (accent.withAlpha (0.18f));
    g.strokePath (guide, juce::PathStrokeType (8.0f));
    g.setColour (accent);
    g.strokePath (guide, juce::PathStrokeType (2.4f));

    // Puntos
    index = 0;
    for (auto& b : *list)
    {
        const juce::Point<float> p (xFor (b->freq), yFor (b->gain));
        const auto c = bandColour (index).withAlpha (b->enabled ? 1.0f : 0.35f);
        if (b->dynamic && b->type <= eq::HighShelf)
        {
            g.setColour (c.withAlpha (0.8f));
            g.drawLine (p.x, p.y, p.x, yFor (b->gain + b->range), 2.0f);
        }
        if (b == selected)
        {
            g.setColour (c.withAlpha (0.28f));
            g.fillEllipse (juce::Rectangle<float> (34, 34).withCentre (p));
        }
        g.setColour (c);
        g.fillEllipse (juce::Rectangle<float> (20, 20).withCentre (p));
        g.setColour (b == selected ? juce::Colours::white : bg);
        g.drawEllipse (juce::Rectangle<float> (20, 20).withCentre (p), 2.0f);
        g.setColour (bg);
        g.setFont (font (11.0f, true));
        g.drawText (juce::String (++index), juce::Rectangle<float> (24, 20).withCentre (p), juce::Justification::centred);
    }

    if (selected)
    {
        const float hz = selected->freq;
        juce::String info = hz >= 1000 ? juce::String (hz / 1000, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
        if (selected->type <= eq::HighShelf) info << "   " << juce::String (selected->gain.load(), 1) << " dB";
        const float x = juce::jlimit (area.getX() + 70, area.getRight() - 70, xFor (hz));
        float y = yFor (selected->gain) - 32;
        if (y < area.getY() + 14) y += 64;
        const auto tag = juce::Rectangle<float> (130, 22).withCentre ({ x, y });
        g.setColour (juce::Colour (0xee0f1218));
        g.fillRoundedRectangle (tag, 11);
        g.setColour (accent);
        g.drawRoundedRectangle (tag, 11, 1.0f);
        g.setColour (textMain);
        g.setFont (font (12.0f));
        g.drawText (info, tag, juce::Justification::centred);
    }

    if (list->empty())
    {
        g.setColour (textDim);
        g.setFont (font (14.0f));
        g.drawText ("Doble clic para crear una banda   |   Rueda = Q   |   Clic derecho = borrar",
                    area.withTrimmedTop (30).withHeight (24), juce::Justification::centred);
    }
    g.restoreState();
    g.setColour (line);
    g.drawRoundedRectangle (area, 12.0f, 1.0f);
}

void EqEditor::resized()
{
    auto top = getLocalBounds().removeFromTop (headerH).reduced (14, 13);
    bypass.setBounds (top.removeFromRight (86));
    top.removeFromRight (14);
    output.setBounds (top.removeFromRight (220));
    outputLabel.setBounds (top.removeFromRight (54));
    top.removeFromRight (10);
    linearPhase.setBounds (top.removeFromRight (110));

    auto panel = getLocalBounds().removeFromBottom (panelH).reduced (20, 18);
    auto row = panel.removeFromTop (30);
    const int w = row.getWidth() / 7;
    for (auto* c : std::initializer_list<juce::Component*> { &type, &channel, &slope, &enabled, &dynamic, &sidechain, &remove })
        c->setBounds (row.removeFromLeft (w).reduced (6, 1));
    panel.removeFromTop (10);
    const int kw = panel.getWidth() / 7;
    for (int i = 0; i < 7; ++i)
    {
        auto cell = panel.removeFromLeft (kw);
        labels[i].setBounds (cell.removeFromTop (16));
        knobs[i].setBounds (cell);
    }
}
