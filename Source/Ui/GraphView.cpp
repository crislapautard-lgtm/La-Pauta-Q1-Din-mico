#include "GraphView.h"

using namespace ui;

namespace
{
constexpr double minHz = 20.0, maxHz = 20000.0;
constexpr float step = 2.0f, nodeSize = 22.0f;

bool isDynamic (const eq::Band& b) { return b.dynamic.load() && hasGain (b.type.load()); }
}

GraphView::GraphView (EqProcessor& p, Selection& s) : proc (p), selection (s)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
}

// ---- Coordenadas -----------------------------------------------------------
float GraphView::xFor (double hz) const { return (float) (getWidth() * std::log (hz / minHz) / std::log (maxHz / minHz)); }
double GraphView::hzFor (float x) const { return juce::jlimit (minHz, maxHz, minHz * std::pow (maxHz / minHz, (double) x / getWidth())); }
float GraphView::yFor (double db) const { return (float) (getHeight() * (0.5 - 0.44 * db / range())); }
double GraphView::dbPerPixel() const { return range() / (0.44 * getHeight()); }

juce::Point<float> GraphView::nodeFor (const eq::Band& b) const
{
    const double gain = hasGain (b.type.load()) ? (double) b.gain.load() : 0.0;
    return { juce::jlimit (13.0f, getWidth() - 13.0f, xFor (b.freq.load())),
             juce::jlimit (13.0f, getHeight() - 13.0f, yFor (gain)) };
}

juce::Point<float> GraphView::rangeHandleFor (const eq::Band& b) const
{
    return { nodeFor (b).x, juce::jlimit (8.0f, getHeight() - 8.0f, yFor (b.gain.load() + b.range.load())) };
}

BandPtr GraphView::hit (juce::Point<float> p) const
{
    BandPtr best;
    float bestDistance = 16.0f;
    for (auto& b : *proc.getBands())
    {
        float d = p.getDistanceFrom (nodeFor (*b));
        if (b == selection.band) d -= 2.0f; // la seleccionada gana si se solapan
        if (d < bestDistance) { best = b; bestDistance = d; }
    }
    return best;
}

bool GraphView::onRangeHandle (juce::Point<float> p) const
{
    const auto& b = selection.band;
    if (b == nullptr || ! isDynamic (*b)) return false;
    const float d = p.getDistanceFrom (rangeHandleFor (*b));
    return d < 11.0f && d < p.getDistanceFrom (nodeFor (*b));
}

void GraphView::resized()
{
    gridCache = {};
    columns.clear();
    for (float x = 0.0f; x < (float) getWidth(); x += step) columns.push_back (x);
    columns.push_back ((float) getWidth());
    warpRate = 0;
}

void GraphView::updateColumns()
{
    const double sr = proc.rate.load();
    if (sr == warpRate) return;
    warpRate = sr;
    warp.resize (columns.size());
    for (size_t i = 0; i < columns.size(); ++i)
        warp[i] = std::tan (eq::kPi * std::min (hzFor (columns[i]), sr * 0.499) / sr);
}

void GraphView::rangeChanged()
{
    repaint();
}

// ---- Actualizacion: solo se repinta si algo cambio -------------------------
juce::uint64 GraphView::signature() const
{
    juce::uint64 h = 1469598103934665603ULL;
    auto mix = [&h] (double v) { h = (h ^ (juce::uint64) (juce::int64) std::llround (v * 100.0)) * 1099511628211ULL; };
    for (auto& b : *proc.getBands())
    {
        mix (b->freq); mix (b->gain); mix (b->q); mix (b->type); mix (b->channel); mix (b->slope);
        mix (b->enabled); mix (b->dynamic); mix (b->range); mix (b->colour);
        mix (std::round (b->liveGain.load() * 10.0f) / 10.0);
    }
    mix (proc.bypass.load()); mix (proc.rate.load()); mix (proc.analyzerMode.load());
    mix ((double) reinterpret_cast<std::uintptr_t> (selection.band.get()) / 100.0);
    mix ((double) reinterpret_cast<std::uintptr_t> (hovered.get()) / 100.0);
    return h;
}

void GraphView::tick()
{
    const auto list = proc.getBands();
    if (hovered && std::find (list->begin(), list->end(), hovered) == list->end()) hovered = nullptr;

    const int mode = proc.analyzerMode.load(); // 0 pre+post, 1 post, 2 apagado
    bool moved = false;
    auto feed = [&] (Spectrum& s, ScopeFifo& f, bool active)
    {
        if (active) { moved = s.update (f, fft, window, 1.6f) || moved; return; }
        f.pull ([] (float) {});
        s.clear();
    };
    feed (pre, proc.preScope, mode == 0);
    feed (post, proc.postScope, mode != 2);
    feed (side, proc.scScope, mode != 2);

    const auto now = signature();
    if (moved || now != lastSignature)
    {
        lastSignature = now;
        repaint();
    }
}

// ---- Dibujo ----------------------------------------------------------------
// La rejilla se dibuja una sola vez por tamano/escala y luego solo se copia.
const juce::Image& GraphView::gridImage (juce::Graphics& g)
{
    const float scale = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (gridCache.isNull() || std::abs (scale - gridScale) > 0.001f || gridRange != proc.dbRange.load())
    {
        gridScale = scale;
        gridRange = proc.dbRange.load();
        gridCache = juce::Image (juce::Image::RGB, juce::roundToInt (getWidth() * scale),
                                 juce::roundToInt (getHeight() * scale), false);
        juce::Graphics cache (gridCache);
        cache.addTransform (juce::AffineTransform::scale (scale));
        drawGrid (cache);
    }
    return gridCache;
}

void GraphView::drawGrid (juce::Graphics& g) const
{
    const auto area = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff171c27), 0, 0, juce::Colour (0xff0a0c11), 0, area.getBottom(), false));
    g.fillRect (area);

    for (int decade = 10; decade <= 10000; decade *= 10)
        for (int m = 1; m < 10; ++m)
        {
            const double hz = (double) decade * m;
            if (hz < minHz || hz > maxHz) continue;
            g.setColour (juce::Colours::white.withAlpha (m == 1 ? 0.10f : 0.035f));
            g.fillRect (xFor (hz), 0.0f, 1.0f, area.getHeight());
        }

    g.setFont (font (12.5f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (textDim);
        g.drawText (hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz),
                    juce::Rectangle<float> (48, 16).withCentre ({ xFor (hz), area.getBottom() - 11.0f }),
                    juce::Justification::centred);
    }

    const int range = proc.dbRange.load();
    const int gap = range <= 12 ? 3 : 6;
    for (int db = -range; db <= range; db += gap)
    {
        const float y = yFor (db);
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.20f : 0.055f));
        g.fillRect (0.0f, y, area.getWidth(), 1.0f);
        g.setColour (db == 0 ? accent : textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (area.getRight() - 40.0f, y - 8.0f, 34.0f, 16.0f),
                    juce::Justification::right);
    }
}

void GraphView::drawSpectrum (juce::Graphics& g, const Spectrum& s, juce::Colour c, bool fill, bool stroke)
{
    if (! s.isVisible()) return;
    const double binsPerHz = Spectrum::size / proc.rate.load();
    const float bottom = (float) getHeight();
    juce::Path path;
    path.preallocateSpace ((int) columns.size() * 3 + 16);
    const double ratio = std::pow (maxHz / minHz, (double) step / getWidth());
    double hz = minHz;
    for (size_t i = 0; i < columns.size(); ++i, hz *= ratio)
    {
        // Inclinacion de 4.5 dB/oct: el espectro de la musica se ve equilibrado.
        const float tilt = 4.5f * (float) std::log2 (hz / 1000.0);
        const float v = s.level (hz * binsPerHz / std::sqrt (ratio), hz * binsPerHz * std::sqrt (ratio));
        const float y = juce::jlimit (0.0f, bottom, juce::jmap (v + tilt, -90.0f, 6.0f, bottom, 0.0f));
        if (i == 0) path.startNewSubPath (columns[i], y); else path.lineTo (columns[i], y);
    }
    if (stroke)
    {
        g.setColour (c.withAlpha (0.75f));
        g.strokePath (path, juce::PathStrokeType (1.0f));
    }
    if (fill)
    {
        path.lineTo ((float) getWidth(), bottom);
        path.lineTo (0.0f, bottom);
        path.closeSubPath();
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.34f), 0, bottom * 0.25f, c.withAlpha (0.04f), 0, bottom, false));
        g.fillPath (path);
    }
}

void GraphView::drawBands (juce::Graphics& g, const BandList& list)
{
    const double sr = proc.rate.load();
    const size_t n = columns.size();
    const float zero = yFor (0);
    std::vector<double> total (n, 0.0), left (n, 0.0), right (n, 0.0), now (n), still (n);
    bool sides = false;

    auto yClamped = [this] (double db) { return juce::jlimit (-20.0f, getHeight() + 20.0f, yFor (db)); };
    auto trace = [&] (juce::Path& p, const std::vector<double>& v)
    {
        for (size_t i = 0; i < n; ++i)
            if (i == 0) p.startNewSubPath (columns[i], yClamped (v[i]));
            else        p.lineTo (columns[i], yClamped (v[i]));
    };
    auto closeTo = [&] (juce::Path& p, const std::vector<double>& v) // recorre v al reves y cierra
    {
        for (size_t i = n; i-- > 0;) p.lineTo (columns[i], yClamped (v[i]));
        p.closeSubPath();
    };

    for (auto& b : list)
    {
        if (! b->enabled) continue;
        const bool focus = b == selection.band || b == hovered;
        const bool dyn = isDynamic (*b);
        const double live = proc.bypass.load() ? 0.0 : (double) b->liveGain.load();
        const auto colour = bandColour (b->colour);

        const auto response = b->response (sr, live);
        for (size_t i = 0; i < n; ++i) now[i] = response.db (warp[i]);

        const int ch = b->channel;
        for (size_t i = 0; i < n; ++i)
        {
            total[i] += now[i];
            if (ch == eq::Stereo || ch == eq::Left)  left[i] += now[i];
            if (ch == eq::Stereo || ch == eq::Right) right[i] += now[i];
        }
        sides = sides || ch == eq::Left || ch == eq::Right;

        juce::Path curve;
        trace (curve, now);
        juce::Path area (curve);
        area.lineTo ((float) getWidth(), zero);
        area.lineTo (0.0f, zero);
        area.closeSubPath();
        g.setColour (colour.withAlpha (focus ? 0.20f : 0.08f));
        g.fillPath (area);
        g.setColour (colour.withAlpha (focus ? 0.95f : 0.45f));
        g.strokePath (curve, juce::PathStrokeType (focus ? 1.6f : 1.1f));

        if (! dyn) continue;

        // Recorrido posible de la banda: de la curva fija a la del rango completo.
        const auto full = b->response (sr, b->range.load());
        const auto rest = b->response (sr, 0.0);
        for (size_t i = 0; i < n; ++i) { now[i] = full.db (warp[i]); still[i] = rest.db (warp[i]); }
        juce::Path reach;
        trace (reach, still);
        closeTo (reach, now);
        g.setColour (colour.withAlpha (focus ? 0.13f : 0.06f));
        g.fillPath (reach);
        juce::Path limit, dashed;
        trace (limit, now);
        const float dashes[] = { 5.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, limit, dashes, 2);
        g.setColour (colour.withAlpha (focus ? 0.8f : 0.35f));
        g.fillPath (dashed);

        // Lo que esta haciendo ahora mismo, relleno entre la curva fija y la real.
        if (std::abs (live) >= 0.1)
        {
            const auto moved = b->response (sr, live);
            for (size_t i = 0; i < n; ++i) now[i] = moved.db (warp[i]);
            juce::Path working;
            trace (working, still);
            closeTo (working, now);
            g.setColour (colour.withAlpha (0.45f));
            g.fillPath (working);
        }
    }

    if (sides)
    {
        for (auto [channel, values] : { std::pair<int, const std::vector<double>*> { eq::Left, &left },
                                        std::pair<int, const std::vector<double>*> { eq::Right, &right } })
        {
            juce::Path p;
            trace (p, *values);
            g.setColour (channelColour (channel).withAlpha (0.85f));
            g.strokePath (p, juce::PathStrokeType (1.4f));
        }
    }

    // Curva principal (suma de las bandas).
    juce::Path guide;
    trace (guide, total);
    const float alpha = proc.bypass.load() ? 0.35f : 1.0f;
    g.setColour (accent.withAlpha (0.16f * alpha));
    g.strokePath (guide, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved));
    g.setColour (accent.withAlpha (alpha));
    g.strokePath (guide, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved));
}

void GraphView::drawNodes (juce::Graphics& g, const BandList& list)
{
    int number = 0;
    for (auto& b : list)
    {
        ++number;
        const auto p = nodeFor (*b);
        const bool on = b->enabled, chosen = b == selection.band, over = b == hovered;
        const auto colour = bandColour (b->colour).withAlpha (on ? 1.0f : 0.35f);
        const bool dyn = isDynamic (*b);
        const float live = on && ! proc.bypass.load() ? b->liveGain.load() : 0.0f;

        if (dyn)
        {
            const auto handle = rangeHandleFor (*b);
            g.setColour (colour.withMultipliedAlpha (0.8f));
            g.drawLine (p.x, p.y, handle.x, handle.y, 1.5f);
            juce::Path diamond;
            diamond.addQuadrilateral (handle.x, handle.y - 6, handle.x + 6, handle.y, handle.x, handle.y + 6, handle.x - 6, handle.y);
            g.setColour (chosen ? colour : background);
            g.fillPath (diamond);
            g.setColour (colour);
            g.strokePath (diamond, juce::PathStrokeType (1.5f));

            // Aro que crece segun cuanto esta trabajando la dinamica.
            const float amount = juce::jlimit (0.0f, 1.0f, std::abs (live) / juce::jmax (1.0f, std::abs (b->range.load())));
            g.setColour (colour.withMultipliedAlpha (0.35f));
            g.drawEllipse (juce::Rectangle<float> (nodeSize + 8, nodeSize + 8).withCentre (p), 1.0f);
            if (amount > 0.01f)
            {
                juce::Path arc;
                arc.addCentredArc (p.x, p.y, nodeSize * 0.5f + 4, nodeSize * 0.5f + 4, 0, 0, juce::MathConstants<float>::twoPi * amount, true);
                g.setColour (juce::Colours::white);
                g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        if (chosen || over)
        {
            g.setColour (colour.withMultipliedAlpha (chosen ? 0.30f : 0.18f));
            g.fillEllipse (juce::Rectangle<float> (40, 40).withCentre (p));
        }
        const float size = chosen || over ? nodeSize + 2 : nodeSize;
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (p));
        g.setColour (chosen ? juce::Colours::white : background);
        g.drawEllipse (juce::Rectangle<float> (size, size).withCentre (p), 2.0f);
        g.setColour (background);
        g.setFont (font (12.5f, true));
        g.drawText (juce::String (number), juce::Rectangle<float> (28, 20).withCentre (p), juce::Justification::centred);

        // Cifra de reduccion / realce en vivo.
        if (dyn && std::abs (live) >= 0.1f)
        {
            const auto badge = juce::Rectangle<float> (66, 18).withCentre ({ juce::jlimit (35.0f, getWidth() - 35.0f, p.x + 52.0f), p.y });
            g.setColour (background.withAlpha (0.9f));
            g.fillRoundedRectangle (badge, 5.0f);
            g.setColour (live < 0 ? cut : boost);
            g.setFont (font (12.5f, true));
            g.drawText (formatDb (live), badge, juce::Justification::centred);
        }
    }
}

void GraphView::drawTag (juce::Graphics& g, const eq::Band& b)
{
    static const char* names[] = { "Campana", "Shelf graves", "Shelf agudos", "Corte graves", "Corte agudos", "Notch" };
    const int t = b.type;
    juce::String first = formatHz (b.freq.load());
    if (hasGain (t)) first << "   " << formatDb (b.gain.load());
    const juce::String second = juce::String (names[juce::jlimit (0, 5, t)]) + "   Q " + juce::String (b.q.load(), 2);

    const auto node = nodeFor (b);
    float y = node.y - 46.0f;
    if (y < 26.0f) y = node.y + 46.0f;
    const auto tag = juce::Rectangle<float> (176, 42).withCentre ({ juce::jlimit (92.0f, getWidth() - 92.0f, node.x), y });
    g.setColour (juce::Colour (0xf20b0d12));
    g.fillRoundedRectangle (tag, 8.0f);
    g.setColour (bandColour (b.colour));
    g.drawRoundedRectangle (tag, 8.0f, 1.2f);
    g.setColour (textMain);
    g.setFont (font (13.5f, true));
    g.drawText (first, tag.withHeight (24).translated (0, 1), juce::Justification::centred);
    g.setColour (textDim);
    g.setFont (font (12.5f));
    g.drawText (second, tag.withTrimmedTop (21).withTrimmedBottom (2), juce::Justification::centred);
}

void GraphView::paint (juce::Graphics& g)
{
    g.drawImage (gridImage (g), getLocalBounds().toFloat());
    updateColumns();

    drawSpectrum (g, pre, juce::Colour (0xff8793ad), true, false);
    drawSpectrum (g, post, teal, true, true);
    drawSpectrum (g, side, sideChain, false, true);

    const auto list = proc.getBands();
    drawBands (g, *list);
    drawNodes (g, *list);

    const auto& focus = hovered != nullptr ? hovered : selection.band;
    if (focus != nullptr && (hovered != nullptr || drag != Drag::none)) drawTag (g, *focus);

    if (list->empty())
    {
        g.setColour (textMain);
        g.setFont (font (18.0f, true));
        g.drawText ("Doble clic para crear una banda", getLocalBounds().withHeight (getHeight() / 2).withTrimmedTop (60), juce::Justification::centred);
        g.setColour (textDim);
        g.setFont (font (13.5f));
        g.drawText ("Arrastra: frecuencia y ganancia  |  Rueda: Q  |  Shift: ajuste fino  |  Clic derecho: borrar",
                    getLocalBounds().withTrimmedTop (getHeight() / 2 + 14).withHeight (20), juce::Justification::centred);
    }

    g.setFont (font (12.5f));
    float x = 12.0f;
    auto legend = [&] (const juce::String& text, juce::Colour c, bool show)
    {
        if (! show) return;
        g.setColour (c);
        g.fillRoundedRectangle (x, 13.0f, 12.0f, 3.0f, 1.5f);
        g.drawText (text, juce::Rectangle<float> (x + 17.0f, 6.0f, 90.0f, 17.0f), juce::Justification::centredLeft);
        x += 96.0f;
    };
    legend ("Entrada", juce::Colour (0xff8793ad), proc.analyzerMode.load() == 0);
    legend ("Salida", teal, proc.analyzerMode.load() != 2);
    legend ("Side chain", sideChain, side.isVisible());
}

// ---- Raton y teclado -------------------------------------------------------
void GraphView::mouseMove (const juce::MouseEvent& e)
{
    auto b = hit (e.position);
    const bool handle = onRangeHandle (e.position);
    setMouseCursor (handle ? juce::MouseCursor::UpDownResizeCursor
                           : b ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    if (b != hovered) { hovered = b; repaint(); }
}

void GraphView::mouseExit (const juce::MouseEvent&)
{
    if (drag == Drag::none && hovered) { hovered = nullptr; repaint(); }
}

void GraphView::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (onRangeHandle (e.position) && ! e.mods.isPopupMenu())
    {
        drag = Drag::range;
    }
    else
    {
        auto b = hit (e.position);
        selection.select (b);
        if (b == nullptr) { repaint(); return; }
        if (e.mods.isPopupMenu())
        {
            proc.removeBand (b);
            hovered = nullptr;
            selection.select (nullptr);
            repaint();
            return;
        }
        if (e.mods.isAltDown()) { b->enabled = ! b->enabled.load(); proc.changed(); selection.edited(); repaint(); return; }
        drag = Drag::band;
        hovered = b;
    }
    lastDrag = e.position;
    dragNode = drag == Drag::band ? nodeFor (*selection.band) : rangeHandleFor (*selection.band);
    repaint();
}

void GraphView::mouseDrag (const juce::MouseEvent& e)
{
    const auto& b = selection.band;
    if (drag == Drag::none || b == nullptr) return;
    const auto delta = (e.position - lastDrag) * (e.mods.isShiftDown() ? 0.15f : 1.0f);
    lastDrag = e.position;
    if (delta.isOrigin()) return;

    if (drag == Drag::range)
    {
        b->range = juce::jlimit (-30.0f, 30.0f, b->range.load() - (float) (delta.y * dbPerPixel()));
    }
    else if (e.mods.isCommandDown())
    {
        b->q = juce::jlimit (0.1f, 30.0f, b->q.load() * std::pow (2.0f, -delta.y / 40.0f));
    }
    else
    {
        // Movimiento relativo: el punto no salta al tocarlo cerca del borde.
        dragNode += delta;
        if (delta.x != 0.0f) b->freq = (float) hzFor (xFor (b->freq.load()) + delta.x);
        if (hasGain (b->type) && delta.y != 0.0f)
            b->gain = juce::jlimit (-30.0f, 30.0f, b->gain.load() - (float) (delta.y * dbPerPixel()));
    }
    proc.changed();
    selection.edited();
    repaint();
}

void GraphView::mouseUp (const juce::MouseEvent&)
{
    if (drag != Drag::none) { drag = Drag::none; repaint(); }
}

void GraphView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || onRangeHandle (e.position)) return;
    if (auto b = hit (e.position)) // sobre un punto: ganancia a 0 dB
    {
        if (e.mods.isAltDown() || ! hasGain (b->type)) return;
        b->gain = 0.0f;
        proc.changed();
        selection.edited();
    }
    else
    {
        const double hz = hzFor (e.position.x);
        const int t = hz < 35 ? eq::LowCut : hz > 14000 ? eq::HighCut : eq::Bell;
        const double db = juce::jlimit (-30.0, 30.0, (getHeight() * 0.5 - e.position.y) * dbPerPixel());
        selection.select (proc.addBand ((float) hz, t == eq::Bell ? (float) db : 0.0f, t));
    }
    repaint();
}

void GraphView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (auto b = hit (e.position)) if (b != selection.band) selection.select (b);
    const auto& b = selection.band;
    if (b == nullptr) return;
    const float amount = w.deltaY * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    b->q = juce::jlimit (0.1f, 30.0f, b->q.load() * std::pow (2.0f, amount));
    proc.changed();
    selection.edited();
    repaint();
}

bool GraphView::keyPressed (const juce::KeyPress& k)
{
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selection.band != nullptr)
    {
        proc.removeBand (selection.band);
        hovered = nullptr;
        selection.select (nullptr);
        repaint();
        return true;
    }
    return false;
}
