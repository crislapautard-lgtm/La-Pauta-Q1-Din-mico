#include "BandPanel.h"

using namespace ui;

namespace
{
constexpr int leftW = 250, eqW = 330, meterW = 96;
juce::String utf (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
}

void DynamicsMeter::set (bool active, float levelDb, float thresholdDb, float changeDb)
{
    levelDb = std::round (juce::jlimit (-80.0f, 0.0f, levelDb) * 2.0f) / 2.0f;
    changeDb = std::round (changeDb * 10.0f) / 10.0f;
    if (active == on && levelDb == level && thresholdDb == threshold && changeDb == change) return;
    on = active; level = levelDb; threshold = thresholdDb; change = changeDb;
    repaint();
}

void DynamicsMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    const auto value = area.removeFromBottom (20);
    const auto names = area.removeFromTop (18);
    area.reduce (0, 3);
    const float half = area.getWidth() * 0.5f;
    const auto levelBar = juce::Rectangle<float> (half * 0.5f - 7.0f, area.getY(), 14.0f, area.getHeight());
    const auto grBar = levelBar.translated (half, 0);
    const float alpha = on ? 1.0f : 0.35f;

    g.setFont (font (12.0f));
    g.setColour (textDim.withAlpha (alpha));
    g.drawText ("Nivel", names.withWidth (half), juce::Justification::centred);
    g.drawText ("GR", names.withTrimmedLeft (half), juce::Justification::centred);
    g.setColour (background);
    g.fillRoundedRectangle (levelBar, 3.0f);
    g.fillRoundedRectangle (grBar, 3.0f);

    if (on)
    {
        const float h = juce::jmap (level, -80.0f, 0.0f, 0.0f, levelBar.getHeight());
        g.setColour (level > threshold ? accent : teal);
        g.fillRoundedRectangle (levelBar.withTop (levelBar.getBottom() - h), 3.0f);
        g.setColour (juce::Colours::white);
        g.fillRect (levelBar.getX() - 4.0f, juce::jmap (threshold, -80.0f, 0.0f, levelBar.getBottom(), levelBar.getY()) - 1.0f,
                    levelBar.getWidth() + 8.0f, 2.0f);

        // La reduccion baja desde arriba; el realce sube desde abajo (escala 18 dB).
        const float size = juce::jmin (1.0f, std::abs (change) / 18.0f) * grBar.getHeight();
        g.setColour (change < 0 ? cut : boost);
        if (size > 0.5f)
            g.fillRoundedRectangle (change < 0 ? grBar.withHeight (size) : grBar.withTop (grBar.getBottom() - size), 3.0f);
    }

    g.setFont (font (13.0f, true));
    g.setColour (! on || std::abs (change) < 0.1f ? textDim.withAlpha (alpha) : change < 0 ? cut : boost);
    g.drawText (on ? formatDb (change) : juce::String ("--"), value, juce::Justification::centred);
}

BandPanel::BandPanel (EqProcessor& p, Selection& s) : proc (p), selection (s)
{
    setupKnob (freq, "Frecuencia", 20, 20000, 1000, 1000);
    setupKnob (gain, "Ganancia", -30, 30, 0, 0);
    setupKnob (q, "Q", 0.1, 30, 1, 1);
    setupKnob (threshold, "Umbral", -80, 0, -30, -30);
    setupKnob (rangeKnob, utf ("Rango din\xc3\xa1m."), -30, 30, 0, -6);
    setupKnob (attack, "Ataque", 0.1, 300, 20, 10);
    setupKnob (release, "Release", 5, 2000, 150, 120);

    type.addItemList ({ "Campana", "Shelf graves", "Shelf agudos", "Corte graves", "Corte agudos", "Notch" }, 1);
    channel.addItemList ({ utf ("Est\xc3\xa9reo"), "Solo L", "Solo R", "Mid", "Side" }, 1);
    slope.addItemList ({ "12 dB/oct", "24 dB/oct", "48 dB/oct" }, 1);

    auto edit = [this] (auto&& change)
    {
        if (selection.band == nullptr) return;
        change (*selection.band);
        proc.changed();
        refresh();
    };
    type.onChange     = [this, edit] { edit ([this] (eq::Band& b) { b.type = type.getSelectedItemIndex(); }); };
    channel.onChange  = [this, edit] { edit ([this] (eq::Band& b) { b.channel = channel.getSelectedItemIndex(); }); };
    slope.onChange    = [this, edit] { edit ([this] (eq::Band& b) { b.slope = slope.getSelectedItemIndex(); }); };
    enabled.onClick   = [this, edit] { edit ([this] (eq::Band& b) { b.enabled = enabled.getToggleState(); }); };
    dynamic.onClick   = [this, edit] { edit ([this] (eq::Band& b) { b.dynamic = dynamic.getToggleState(); }); };
    sidechain.onClick = [this, edit] { edit ([this] (eq::Band& b) { b.sidechain = sidechain.getToggleState(); }); };
    previous.onClick  = [this] { step (-1); };
    next.onClick      = [this] { step (1); };
    remove.onClick    = [this]
    {
        if (selection.band == nullptr) return;
        proc.removeBand (selection.band);
        selection.select (nullptr);
    };
    sidechain.setColour (juce::ToggleButton::tickColourId, sideChain);
    sidechain.setTooltip ("La banda reacciona a la entrada side chain");
    dynamic.setTooltip (utf ("La ganancia se mueve seg\xc3\xban el nivel de la se\xc3\xb1" "al"));

    for (auto* c : std::initializer_list<juce::Component*> { &type, &channel, &slope, &enabled, &dynamic,
                                                            &sidechain, &previous, &next, &remove, &meter })
        addAndMakeVisible (c);
    refresh();
}

void BandPanel::setupKnob (Knob i, const juce::String& name, double lo, double hi, double mid, double reset)
{
    auto& k = knobs[i];
    juce::NormalisableRange<double> range (lo, hi);
    if (lo > 0 || i == threshold) range.setSkewForCentre (mid);
    k.setNormalisableRange (range);
    k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 20);
    k.setDoubleClickReturnValue (true, reset);
    k.setVelocityModeParameters (1.0, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    k.textFromValueFunction = [i] (double v)
    {
        if (i == freq) return formatHz (v);
        if (i == gain || i == rangeKnob) return formatDb (v);
        if (i == threshold) return juce::String (v, 1) + " dB";
        if (i == q) return juce::String (v, 2);
        return juce::String (v, v < 10 ? 1 : 0) + " ms";
    };
    k.valueFromTextFunction = [i] (const juce::String& text)
    {
        const auto t = text.trim().replaceCharacter (',', '.').toLowerCase();
        const double v = t.getDoubleValue();
        return i == freq && t.containsChar ('k') ? v * 1000.0 : v; // admite "2.5k"
    };
    k.onValueChange = [this, i]
    {
        if (selection.band == nullptr) return;
        target (i) = (float) knobs[i].getValue();
        proc.changed();
    };
    k.updateText();
    labels[i].setText (name, juce::dontSendNotification);
    labels[i].setFont (font (13.0f));
    labels[i].setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k);
    addAndMakeVisible (labels[i]);
}

std::atomic<float>& BandPanel::target (Knob i) const
{
    auto& b = *selection.band;
    std::atomic<float>* all[] = { &b.freq, &b.gain, &b.q, &b.threshold, &b.range, &b.attack, &b.release };
    return *all[i];
}

void BandPanel::step (int direction)
{
    const auto list = proc.getBands();
    const int n = (int) list->size();
    if (n == 0) return;
    const auto it = std::find (list->begin(), list->end(), selection.band);
    const int i = it == list->end() ? (direction > 0 ? 0 : n - 1) : ((int) (it - list->begin()) + direction + n) % n;
    selection.select ((*list)[(size_t) i]);
}

void BandPanel::refresh()
{
    const auto list = proc.getBands();
    const auto& b = selection.band;
    const bool has = b != nullptr;
    const int t = has ? b->type.load() : 0;
    const bool dynOk = has && hasGain (t);
    const bool dynOn = dynOk && b->dynamic.load();

    colour = has ? bandColour (b->colour) : textDim;
    const auto it = std::find (list->begin(), list->end(), b);
    title = has && it != list->end() ? "Banda " + juce::String ((int) (it - list->begin()) + 1) + " de " + juce::String ((int) list->size())
                                     : juce::String ("Sin banda");

    for (int i = 0; i < numKnobs; ++i)
    {
        const bool on = i < threshold ? has && (i != gain || hasGain (t)) : dynOn;
        knobs[i].setEnabled (on);
        labels[i].setEnabled (on);
        knobs[i].setColour (juce::Slider::rotarySliderFillColourId, colour);
        if (has) knobs[i].setValue (target ((Knob) i).load(), juce::dontSendNotification);
        knobs[i].repaint();
    }
    type.setEnabled (has); channel.setEnabled (has); enabled.setEnabled (has); remove.setEnabled (has);
    remove.setColour (juce::TextButton::textColourOffId, has ? textMain : textDim.withAlpha (0.4f));
    slope.setEnabled (has && (t == eq::LowCut || t == eq::HighCut));
    dynamic.setEnabled (dynOk); sidechain.setEnabled (dynOn);
    previous.setEnabled (! list->empty()); next.setEnabled (! list->empty());
    enabled.setColour (juce::ToggleButton::tickColourId, colour);
    dynamic.setColour (juce::ToggleButton::tickColourId, colour);
    type.setSelectedItemIndex (has ? t : -1, juce::dontSendNotification);
    channel.setSelectedItemIndex (has ? b->channel.load() : -1, juce::dontSendNotification);
    slope.setSelectedItemIndex (has ? b->slope.load() : -1, juce::dontSendNotification);
    enabled.setToggleState (has && b->enabled, juce::dontSendNotification);
    dynamic.setToggleState (dynOn, juce::dontSendNotification);
    sidechain.setToggleState (has && b->sidechain, juce::dontSendNotification);
    tick();
    repaint();
}

void BandPanel::tick()
{
    const auto& b = selection.band;
    const bool on = b != nullptr && b->enabled && b->dynamic && hasGain (b->type) && ! proc.bypass.load();
    // La caida se suaviza para poder leer la cifra.
    const float live = on ? b->liveGain.load() : 0.0f;
    shownChange = ! on || std::abs (live) >= std::abs (shownChange) ? live : shownChange * 0.75f + live * 0.25f;
    meter.set (on, on ? b->level.load() : -100.0f, on ? b->threshold.load() : -30.0f, shownChange);
}

void BandPanel::paint (juce::Graphics& g)
{
    g.fillAll (ui::panel);
    g.setColour (line);
    g.fillRect (0, 0, getWidth(), 1);
    g.fillRect (leftW, 14, 1, getHeight() - 28);
    g.fillRect (leftW + eqW, 14, 1, getHeight() - 28);
    g.setColour (colour);
    g.fillRect (0, 0, getWidth(), 2);
    g.fillEllipse (52.0f, 17.0f, 11.0f, 11.0f);
    g.setColour (textMain);
    g.setFont (font (14.0f, true));
    g.drawText (title, 70, 10, leftW - 120, 25, juce::Justification::centredLeft);

    g.setColour (textDim);
    g.setFont (font (12.5f, true));
    g.drawText ("ECUALIZADOR", leftW + 14, 12, 160, 22, juce::Justification::centredLeft);

    const bool unavailable = selection.band != nullptr && ! hasGain (selection.band->type);
    if (unavailable)
    {
        g.setFont (font (12.5f));
        g.drawText (utf ("Din\xc3\xa1mica solo en campana y shelves"), leftW + eqW + 250, 12, 260, 24, juce::Justification::centredLeft);
    }
}

void BandPanel::resized()
{
    previous.setBounds (12, 10, 28, 25);
    next.setBounds (leftW - 40, 10, 28, 25);

    auto left = juce::Rectangle<int> (12, 46, leftW - 24, getHeight() - 56);
    type.setBounds (left.removeFromTop (30));
    left.removeFromTop (8);
    auto row = left.removeFromTop (30);
    channel.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
    row.removeFromLeft (8);
    slope.setBounds (row);
    left.removeFromTop (8);
    row = left.removeFromTop (30);
    enabled.setBounds (row.removeFromLeft (row.getWidth() / 2 - 4));
    row.removeFromLeft (8);
    remove.setBounds (row);

    auto place = [this] (juce::Rectangle<int> cell, int i)
    {
        labels[i].setBounds (cell.removeFromTop (18));
        knobs[i].setBounds (cell);
    };
    auto eqArea = juce::Rectangle<int> (leftW + 8, 46, eqW - 16, getHeight() - 54);
    for (int i = freq; i <= q; ++i) place (eqArea.removeFromLeft ((eqW - 16) / 3), i);

    const int x = leftW + eqW;
    dynamic.setBounds (x + 14, 10, 110, 26);
    sidechain.setBounds (x + 132, 10, 104, 26);
    meter.setBounds (getWidth() - meterW - 8, 12, meterW, getHeight() - 22);
    auto dyn = juce::Rectangle<int> (x + 8, 46, getWidth() - x - meterW - 24, getHeight() - 54);
    const int w = dyn.getWidth() / 4;
    for (int i = threshold; i <= release; ++i) place (dyn.removeFromLeft (w), i);
}
