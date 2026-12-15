#pragma once
#include "../PluginProcessor.h"

// Analizador ligero: una FFT de 4096 por cuadro y solo cuando hay senal.
class Spectrum
{
public:
    static constexpr int order = 12, size = 1 << order, bins = size / 2;
    static constexpr float floorDb = -100.0f;

    Spectrum() { db.fill (floorDb); }

    // Devuelve true si cambio lo que se ve.
    bool update (ScopeFifo& f, juce::dsp::FFT& fft, juce::dsp::WindowingFunction<float>& w, float decayDb)
    {
        int received = 0;
        f.pull ([this, &received] (float s)
        {
            ring[(size_t) pos] = s;
            pos = (pos + 1) % size;
            quiet = std::abs (s) > 1.0e-5f ? 0 : juce::jmin (quiet + 1, size);
            ++received;
        });

        if (received == 0 || quiet >= size) // sin senal: solo cae, sin FFT
        {
            if (! visible) return false;
            visible = false;
            for (auto& v : db) { v = juce::jmax (floorDb, v - decayDb); visible = visible || v > floorDb; }
            return true;
        }

        for (int i = 0; i < size; ++i) work[(size_t) i] = ring[(size_t) ((pos + i) % size)];
        std::fill (work.begin() + size, work.end(), 0.0f);
        w.multiplyWithWindowingTable (work.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        for (size_t i = 0; i < db.size(); ++i)
            db[i] = juce::jmax (juce::Decibels::gainToDecibels (work[i] * 4.0f / size, floorDb), db[i] - decayDb);
        visible = true;
        return true;
    }

    void clear() { db.fill (floorDb); visible = false; }
    bool isVisible() const { return visible; }

    // Nivel entre dos posiciones (en bins): interpola en graves, toma el pico en agudos.
    float level (double from, double to) const
    {
        from = juce::jlimit (0.0, bins - 2.0, from);
        to = juce::jlimit (0.0, bins - 2.0, to);
        if (to - from < 1.0)
        {
            const double mid = 0.5 * (from + to);
            const auto i = (size_t) mid;
            return db[i] + (float) (mid - (double) i) * (db[i + 1] - db[i]);
        }
        float peak = floorDb;
        for (auto i = (size_t) from; i <= (size_t) to; ++i) peak = juce::jmax (peak, db[i]);
        return peak;
    }

private:
    std::array<float, size> ring {};
    std::array<float, size * 2> work {};
    std::array<float, bins> db {};
    int pos = 0, quiet = size;
    bool visible = false;
};
