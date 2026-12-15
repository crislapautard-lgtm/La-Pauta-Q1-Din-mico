#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>

namespace eq
{
constexpr double kPi = 3.14159265358979323846;
enum Type { Bell, LowShelf, HighShelf, LowCut, HighCut, Notch };
enum Channel { Stereo, Left, Right, Mid, Side };

// Filtro de estado variable TPT: estable aunque se modulen sus parametros.
struct Coeffs { double a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0; };

inline Coeffs makeCoeffs (int type, double sr, double f, double q, double dB)
{
    f = std::clamp (f, 10.0, sr * 0.49);
    q = std::clamp (q, 0.05, 40.0);
    const double A = std::pow (10.0, dB / 40.0);
    double g = std::tan (kPi * f / sr), k = 1.0 / q;
    Coeffs c;
    switch (type)
    {
        case Bell:      k = 1.0 / (q * A); c.m1 = k * (A * A - 1.0); break;
        case LowShelf:  g /= std::sqrt (A); c.m1 = k * (A - 1.0); c.m2 = A * A - 1.0; break;
        case HighShelf: g *= std::sqrt (A); c.m0 = A * A; c.m1 = k * (1.0 - A) * A; c.m2 = 1.0 - A * A; break;
        case LowCut:    c.m1 = -k; c.m2 = -1.0; break;
        case HighCut:   c.m0 = 0; c.m2 = 1.0; break;
        case Notch:     c.m1 = -k; break;
        default: break;
    }
    c.a1 = 1.0 / (1.0 + g * (g + k));
    c.a2 = g * c.a1;
    c.a3 = g * c.a2;
    return c;
}

// Respuesta en frecuencia de una banda, precalculada para dibujar la curva sin
// repetir tan/pow en cada pixel. w = tan(pi * hz / sr).
struct Response
{
    struct Stage { double g, k, m0, m1, m2; };
    Stage s[4] {};
    int stages = 0;

    double db (double w) const
    {
        double total = 0;
        for (int i = 0; i < stages; ++i)
        {
            const auto& c = s[i];
            const double x = w / c.g;
            const double dr = 1.0 - x * x, di = c.k * x;
            const double nr = c.m0 * dr + c.m2, ni = c.m0 * di + c.m1 * x;
            total += 10.0 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di) + 1.0e-12);
        }
        return total;
    }
};

struct Svf
{
    double s1 = 0, s2 = 0;
    double tick (double x, const Coeffs& c, double* band = nullptr)
    {
        const double v3 = x - s2;
        const double v1 = c.a1 * s1 + c.a2 * v3;
        const double v2 = s2 + c.a2 * s1 + c.a3 * v3;
        s1 = 2.0 * v1 - s1;
        s2 = 2.0 * v2 - s2;
        if (band != nullptr) *band = v1;
        return c.m0 * x + c.m1 * v1 + c.m2 * v2;
    }
    void reset() { s1 = s2 = 0; }
};

// Numero de etapas y Q de cada una (Butterworth en cortes de 12/24/48 dB/oct).
inline int numStages (int type, int slope) { return (type == LowCut || type == HighCut) ? (slope == 0 ? 1 : slope == 1 ? 2 : 4) : 1; }
inline double stageQ (int type, int stages, int i, double q)
{
    if (type != LowCut && type != HighCut) return q;
    const double bw = 1.0 / (2.0 * std::cos (kPi * (2 * i + 1) / (4.0 * stages)));
    return i == stages - 1 ? bw * q / 0.7071 : bw;
}

struct Band
{
    // Parametros (los escribe la interfaz, los lee el audio)
    std::atomic<float> freq { 1000.0f }, gain { 0.0f }, q { 1.0f };
    std::atomic<int> type { Bell }, channel { Stereo }, slope { 0 };
    std::atomic<bool> enabled { true }, dynamic { false }, sidechain { false };
    std::atomic<float> threshold { -30.0f }, range { -6.0f }, attack { 10.0f }, release { 120.0f };
    std::atomic<float> liveGain { 0.0f };
    std::atomic<float> level { -100.0f };   // nivel del detector en dB (solo para medidores)
    std::atomic<int> colour { 0 };          // color en la interfaz

    // Estado interno del hilo de audio
    Svf filt[2][4], det[2];
    Coeffs coeffs[4];
    double env = 0;
    int lastType = -1, lastChannel = -1, lastSlope = -1;
    double cachedKey[5] { -1, -1, -1, -1, -1 };

    void reset()
    {
        for (auto& ch : filt) for (auto& s : ch) s.reset();
        det[0].reset(); det[1].reset();
        env = 0;
    }

    // Detector de la dinamica (lo comparten fase minima y fase lineal).
    Coeffs detectorCoeffs (double sr) const
    {
        const int t = type.load();
        const double f = freq.load(), Q = q.load();
        Coeffs dc = makeCoeffs (HighCut, sr, f, t == Bell ? Q : 0.7071, 0);
        if (t == Bell) { dc.m0 = 0; dc.m2 = 0; dc.m1 = 1.0 / std::clamp (Q, 0.05, 40.0); } // pasa-banda a 0 dB
        if (t == HighShelf) dc = makeCoeffs (LowCut, sr, f, 0.7071, 0);
        return dc;
    }

    void detect (double a, double b, int ch, const Coeffs& dc, double aA, double aR)
    {
        double x0 = a, x1 = b;
        if (ch == Left) x1 = a;
        else if (ch == Right) x0 = b;
        else if (ch == Mid) x0 = x1 = 0.5 * (a + b);
        else if (ch == Side) x0 = x1 = 0.5 * (a - b);
        const double peak = std::max (std::abs (det[0].tick (x0, dc)), std::abs (det[1].tick (x1, dc)));
        const double coef = peak > env ? aA : aR;
        env = coef * env + (1.0 - coef) * peak;
    }

    double dynamicOffset() const
    {
        const double level = 20.0 * std::log10 (env + 1.0e-9);
        return range.load() * std::clamp ((level - threshold.load()) / 12.0, 0.0, 1.0);
    }

    double attackCoef (double sr) const  { return std::exp (-1.0 / (0.001 * std::max (0.1f, attack.load()) * sr)); }
    double releaseCoef (double sr) const { return std::exp (-1.0 / (0.001 * std::max (1.0f, release.load()) * sr)); }

    // l/r: audio a procesar (r puede ser nullptr). kl/kr: senal que dispara la dinamica.
    void process (float* l, float* r, const float* kl, const float* kr, int n, double sr)
    {
        if (! enabled.load()) { clearMeters(); return; }
        const int t = type.load(), sl = slope.load();
        const int ch = r != nullptr ? channel.load() : (int) Stereo;
        if (t != lastType || ch != lastChannel || sl != lastSlope) { reset(); lastType = t; lastChannel = ch; lastSlope = sl; }

        const double f = freq.load(), Q = q.load(), g = gain.load();
        const bool dyn = dynamic.load() && t <= HighShelf;
        const double aA = dyn ? attackCoef (sr) : 0.0, aR = dyn ? releaseCoef (sr) : 0.0;
        const int stages = numStages (t, sl);

        const Coeffs dc = dyn ? detectorCoeffs (sr) : Coeffs();

        double dB = g;
        for (int start = 0; start < n; start += 16)
        {
            const int end = std::min (n, start + 16);
            if (dyn) // la dinamica llega al rango completo 12 dB por encima del umbral
                dB = g + dynamicOffset();
            updateCoeffs (t, stages, sr, f, Q, dB);

            for (int i = start; i < end; ++i)
            {
                if (dyn)
                    detect (kl[i], kr != nullptr ? kr[i] : kl[i], ch, dc, aA, aR);

                auto run = [&] (int c, double x) { for (int s = 0; s < stages; ++s) x = filt[c][s].tick (x, coeffs[s]); return x; };

                if (r == nullptr)      l[i] = (float) run (0, l[i]);
                else if (ch == Stereo) { l[i] = (float) run (0, l[i]); r[i] = (float) run (1, r[i]); }
                else if (ch == Left)   l[i] = (float) run (0, l[i]);
                else if (ch == Right)  r[i] = (float) run (1, r[i]);
                else
                {
                    double m = 0.5 * (l[i] + r[i]), sd = 0.5 * (l[i] - r[i]);
                    if (ch == Mid) m = run (0, m); else sd = run (0, sd);
                    l[i] = (float) (m + sd); r[i] = (float) (m - sd);
                }
            }
        }
        liveGain = (float) (dB - g);
        level = dyn ? (float) (20.0 * std::log10 (env + 1.0e-5)) : -100.0f;
    }

    void clearMeters() { liveGain = 0.0f; level = -100.0f; }

    // Solo recalcula (tan/pow) cuando algo cambia: ahorra CPU con bandas quietas.
    void updateCoeffs (int t, int stages, double sr, double f, double Q, double dB)
    {
        const double key[5] = { t + 8.0 * stages, sr, f, Q, dB };
        if (std::equal (key, key + 5, cachedKey)) return;
        std::copy (key, key + 5, cachedKey);
        for (int s = 0; s < stages; ++s)
            coeffs[s] = makeCoeffs (t, sr, f, stageQ (t, stages, s, Q), dB);
    }

    // Respuesta en dB para dibujar la curva.
    Response response (double sr, double extra) const
    {
        const int t = type.load();
        Response r;
        r.stages = numStages (t, slope.load());
        for (int i = 0; i < r.stages; ++i)
        {
            const auto c = makeCoeffs (t, sr, freq.load(), stageQ (t, r.stages, i, q.load()), gain.load() + extra);
            const double g = c.a2 / c.a1;
            r.s[i] = { g, (1.0 / c.a1 - 1.0) / g - g, c.m0, c.m1, c.m2 };
        }
        return r;
    }

    double responseDb (double hz, double sr, double extra) const
    {
        return response (sr, extra).db (std::tan (kPi * std::min (hz, sr * 0.499) / sr));
    }
};
}
