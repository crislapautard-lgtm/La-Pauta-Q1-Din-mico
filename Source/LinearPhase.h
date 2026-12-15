#pragma once
#include "Dsp.h"
#include <array>
#include <complex>
#include <vector>

namespace eq
{
// FIR de fase lineal (overlap-save) que se rediseña cuando cambian las bandas.
class LinearPhase
{
public:
    static constexpr int fftSize = 8192, half = 2047, taps = 2 * half + 1, hop = 512;
    static constexpr int latency = half + hop, tailSamples = taps + hop;
    using C = std::complex<float>;
    using Spec = std::vector<C>;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        twiddle.resize (fftSize / 2);
        for (int i = 0; i < fftSize / 2; ++i)
            twiddle[(size_t) i] = std::polar (1.0f, (float) (-2.0 * kPi * i / fftSize));
        warp.resize (fftSize / 2 + 1);
        for (int i = 0; i <= fftSize / 2; ++i)
            warp[(size_t) i] = std::tan (kPi * std::min ((double) i / fftSize, 0.4999));
        for (auto& v : mag) v.assign (fftSize / 2 + 1, 1.0);
        for (auto& v : filter) v.assign (fftSize, C());
        for (auto& v : previous) v.assign (fftSize, C());
        for (auto& v : inSpec) v.assign (fftSize, C());
        work.assign (fftSize, C());
        for (auto& v : history) v.assign (fftSize, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& v : history) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& v : fifoIn) v.fill (0.0f);
        for (auto& v : fifoOut) v.fill (0.0f);
        for (auto& v : keyDelay) v.fill (0.0f);
        pos = keyPos = 0;
        signature = 0;
        ready = false;
    }

    // in: entrada propia como disparador; sc: side chain. r puede ser nullptr (mono).
    template <typename List>
    void process (float* l, float* r, const float* inL, const float* inR,
                  const float* scL, const float* scR, int n, const List& bands, bool bypass)
    {
        for (int i = 0; i < n; ++i)
        {
            const float key[4] = { inL[i], inR[i], scL[i], scR[i] };
            for (int k = 0; k < 4; ++k)
            {
                // El disparador se retrasa igual que el filtro para que coincidan.
                fifoIn[(size_t) (k + 2)][(size_t) pos] = keyDelay[(size_t) k][(size_t) keyPos];
                keyDelay[(size_t) k][(size_t) keyPos] = key[k];
            }
            keyPos = (keyPos + 1) % half;

            fifoIn[0][(size_t) pos] = l[i];
            fifoIn[1][(size_t) pos] = r != nullptr ? r[i] : 0.0f;
            l[i] = fifoOut[0][(size_t) pos];
            if (r != nullptr) r[i] = fifoOut[1][(size_t) pos];

            if (++pos == hop) { runHop (bands, r != nullptr, bypass); pos = 0; }
        }
    }

private:
    void transform (Spec& a, bool inverse) const
    {
        for (int i = 1, j = 0; i < fftSize; ++i)
        {
            int bit = fftSize >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
        }
        for (int len = 2; len <= fftSize; len <<= 1)
        {
            const int step = fftSize / len;
            for (int i = 0; i < fftSize; i += len)
                for (int j = 0; j < len / 2; ++j)
                {
                    const C w = twiddle[(size_t) (j * step)];
                    const float wr = w.real(), wi = inverse ? -w.imag() : w.imag();
                    const C u = a[(size_t) (i + j)], x = a[(size_t) (i + j + len / 2)];
                    const C v (x.real() * wr - x.imag() * wi, x.real() * wi + x.imag() * wr);
                    a[(size_t) (i + j)] = u + v;
                    a[(size_t) (i + j + len / 2)] = u - v;
                }
        }
        if (inverse)
            for (auto& v : a) v *= 1.0f / fftSize;
    }

    // Respuesta deseada (solo magnitud) -> FIR simetrico con ventana -> espectro.
    void design (const std::vector<double>& m, Spec& out)
    {
        for (int i = 0; i <= fftSize / 2; ++i) work[(size_t) i] = C ((float) m[(size_t) i], 0.0f);
        for (int i = 1; i < fftSize / 2; ++i) work[(size_t) (fftSize - i)] = work[(size_t) i];
        transform (work, true);
        std::fill (out.begin(), out.end(), C());
        for (int i = -half; i <= half; ++i)
        {
            const double x = kPi * i / (half + 1);
            const double win = 0.42 + 0.5 * std::cos (x) + 0.08 * std::cos (2.0 * x);
            out[(size_t) (i + half)] = C ((float) (work[(size_t) ((i + fftSize) % fftSize)].real() * win), 0.0f);
        }
        transform (out, false);
    }

    template <typename List>
    void runHop (const List& bands, bool stereo, bool bypass)
    {
        // 1) dinamica y firma de los parametros
        double sig = 1.0 + (stereo ? 0.5 : 0.0) + (bypass ? 0.25 : 0.0);
        auto mix = [&sig] (double v) { sig = std::fmod (sig * 1.000713 + v * 0.7548776662 + 0.1, 1.0e6); };
        for (auto& b : bands)
        {
            double offset = 0.0;
            const bool on = b->enabled.load();
            if (on && b->dynamic.load() && b->type.load() <= HighShelf)
            {
                const auto dc = b->detectorCoeffs (sr);
                const double aA = b->attackCoef (sr), aR = b->releaseCoef (sr);
                const int ch = stereo ? b->channel.load() : (int) Stereo;
                const size_t first = b->sidechain.load() ? 4 : 2;
                for (int i = 0; i < hop; ++i)
                    b->detect (fifoIn[first][(size_t) i], fifoIn[first + 1][(size_t) i], ch, dc, aA, aR);
                offset = std::round (b->dynamicOffset() * 20.0) / 20.0; // pasos de 0.05 dB
            }
            b->liveGain = bypass ? 0.0f : (float) offset;
            b->level = (on && b->dynamic.load() && b->type.load() <= HighShelf)
                           ? (float) (20.0 * std::log10 (b->env + 1.0e-5)) : -100.0f;
            mix (on); mix (b->type.load()); mix (b->channel.load()); mix (b->slope.load());
            mix (b->freq.load()); mix (b->gain.load() + offset); mix (b->q.load());
        }

        // 2) nuevo diseno solo si algo cambio
        const bool changed = ! ready || sig != signature;
        if (changed)
        {
            for (int p = 0; p < 4; ++p) previous[(size_t) p].swap (filter[(size_t) p]);
            // mag: 0 = L, 1 = R, 2 = Mid, 3 = Side
            for (auto& v : mag) std::fill (v.begin(), v.end(), 1.0);
            if (! bypass)
                for (auto& b : bands)
                {
                    if (! b->enabled.load()) continue;
                    const int t = b->type.load(), stages = numStages (t, b->slope.load());
                    const int ch = stereo ? b->channel.load() : (int) Stereo;
                    for (int s = 0; s < stages; ++s)
                    {
                        const auto c = makeCoeffs (t, sr, b->freq.load(), stageQ (t, stages, s, b->q.load()),
                                                   b->gain.load() + b->liveGain.load());
                        const double g = c.a2 / c.a1, k = (1.0 / c.a1 - 1.0) / g - g;
                        for (int i = 0; i <= fftSize / 2; ++i)
                        {
                            const double x = warp[(size_t) i] / g;
                            const double dr = 1.0 - x * x, di = k * x;
                            const double nr = c.m0 * dr + c.m2, ni = c.m0 * di + c.m1 * x;
                            const double h = std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
                            if (ch == Stereo)     { mag[0][(size_t) i] *= h; mag[1][(size_t) i] *= h; }
                            else if (ch == Left)    mag[0][(size_t) i] *= h;
                            else if (ch == Right)   mag[1][(size_t) i] *= h;
                            else if (ch == Mid)     mag[2][(size_t) i] *= h;
                            else                    mag[3][(size_t) i] *= h;
                        }
                    }
                }
            // matriz 2x2: LL, RL (R hacia L), LR, RR
            for (int i = 0; i <= fftSize / 2; ++i)
            {
                const size_t k = (size_t) i;
                const double sum = 0.5 * (mag[2][k] + mag[3][k]), diff = 0.5 * (mag[2][k] - mag[3][k]);
                const double hl = mag[0][k], hr = mag[1][k];
                mag[0][k] = sum * hl; mag[1][k] = diff * hr; mag[2][k] = diff * hl; mag[3][k] = sum * hr;
            }
            // Sin bandas L/R/M/S los filtros cruzados son cero y los directos iguales:
            // se evita disenar tres de los cuatro.
            auto isZero = [] (const std::vector<double>& v) { for (double x : v) if (x != 0.0) return false; return true; };
            design (mag[0], filter[0]);
            for (size_t p = 1; p < 3; ++p)
                if (isZero (mag[p])) std::fill (filter[p].begin(), filter[p].end(), C());
                else design (mag[p], filter[p]);
            if (mag[3] == mag[0]) std::copy (filter[0].begin(), filter[0].end(), filter[3].begin());
            else design (mag[3], filter[3]);
            signature = sig;
        }

        // 3) convolucion, con fundido si el filtro cambio
        for (int c = 0; c < 2; ++c)
        {
            auto& h = history[(size_t) c];
            std::copy (h.begin() + hop, h.end(), h.begin());
            std::copy (fifoIn[(size_t) c].begin(), fifoIn[(size_t) c].end(), h.end() - hop);
            for (int i = 0; i < fftSize; ++i) inSpec[(size_t) c][(size_t) i] = C (h[(size_t) i], 0.0f);
            transform (inSpec[(size_t) c], false);
        }
        // L y R salen de una sola FFT inversa (parte real e imaginaria).
        render (filter);
        for (int i = 0; i < hop; ++i)
        {
            const C v = work[(size_t) (fftSize - hop + i)];
            fifoOut[0][(size_t) i] = v.real();
            fifoOut[1][(size_t) i] = v.imag();
        }
        if (changed && ready)
        {
            render (previous);
            for (int i = 0; i < hop; ++i)
            {
                const float a = (float) (i + 1) / hop;
                const C v = work[(size_t) (fftSize - hop + i)];
                fifoOut[0][(size_t) i] = a * fifoOut[0][(size_t) i] + (1.0f - a) * v.real();
                fifoOut[1][(size_t) i] = a * fifoOut[1][(size_t) i] + (1.0f - a) * v.imag();
            }
        }
        ready = true;
    }

    static C mul (C a, C b) // sin las comprobaciones lentas de std::complex
    {
        return { a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real() };
    }

    void render (const std::array<Spec, 4>& f)
    {
        for (size_t i = 0; i < (size_t) fftSize; ++i)
        {
            const C left  = mul (inSpec[0][i], f[0][i]) + mul (inSpec[1][i], f[1][i]);
            const C right = mul (inSpec[0][i], f[2][i]) + mul (inSpec[1][i], f[3][i]);
            work[i] = C (left.real() - right.imag(), left.imag() + right.real());
        }
        transform (work, true);
    }

    double sr = 48000.0, signature = 0;
    bool ready = false;
    int pos = 0, keyPos = 0;
    Spec twiddle, work;
    std::vector<double> warp;
    std::array<std::vector<double>, 4> mag;
    std::array<Spec, 4> filter, previous;
    std::array<Spec, 2> inSpec;
    std::array<std::vector<float>, 2> history;
    std::array<std::array<float, hop>, 6> fifoIn {};   // L, R, disparo interno L/R, side chain L/R
    std::array<std::array<float, hop>, 2> fifoOut {};
    std::array<std::array<float, half>, 4> keyDelay {};
};
}
