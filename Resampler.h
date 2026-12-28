#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

/**
    Changement de fréquence de bonne qualité (sinus cardinal fenêtré).

    Avant la v2, les sons de la soundboard étaient lus par simple interpolation linéaire : un mp3 à
    44,1 kHz joué dans CABLE à 48 kHz perdait ses aigus (-3,5 dB à 15 kHz) et gagnait des
    fréquences parasites. Ici : réponse droite jusqu'à ~18 kHz, parasites sous -80 dB.
*/
namespace vdsp
{
/** Noyau d'interpolation : h(x), x = distance en échantillons de la source (support ± kHalf). */
class SincKernel
{
public:
    static constexpr int kHalf = 16;       // passages par zéro de chaque côté
    static constexpr int kRes  = 256;      // points de table par échantillon

    static const SincKernel& get()
    {
        static const SincKernel k;
        return k;
    }

    /** x >= 0. */
    float operator() (float x) const noexcept
    {
        const float p = x * (float) kRes;
        const int i = (int) p;
        if (i >= kHalf * kRes) return 0.0f;
        const float f = p - (float) i;
        return table[(size_t) i] + (table[(size_t) i + 1] - table[(size_t) i]) * f;
    }

private:
    SincKernel()
    {
        constexpr double pi = 3.14159265358979323846, beta = 8.6, cutoff = 0.965;
        auto bessel = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k) { term *= (x * 0.5 / k) * (x * 0.5 / k); sum += term; }
            return sum;
        };
        const double norm = 1.0 / bessel (beta);
        for (size_t i = 0; i < table.size(); ++i)
        {
            const double x = (double) i / kRes, r = x / kHalf;
            const double w = r >= 1.0 ? 0.0 : bessel (beta * std::sqrt (1.0 - r * r)) * norm;
            const double s = i == 0 ? cutoff : std::sin (pi * cutoff * x) / (pi * x);
            table[i] = (float) (s * w);
        }
    }
    std::array<float, (size_t) (kHalf * kRes + 2)> table {};
};

//==============================================================================
/** Convertisseur continu, mono : on lui donne des échantillons à srcRate, il rend ceux à dstRate. */
class StreamResampler
{
public:
    void prepare (double srcRate, double dstRate, int maxInput)
    {
        step = srcRate / dstRate;
        stretch = std::max (1.0, step);                       // on descend en fréquence : filtre plus large
        reach = (int) std::ceil (SincKernel::kHalf * stretch) + 1;
        buf.assign ((size_t) (2 * reach + maxInput + 8), 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        count = 2 * reach;                                    // passé silencieux
        pos = (double) reach;
    }

    /** Retard ajouté, en échantillons de la source. */
    double latency() const noexcept { return (double) reach; }

    /** Combien d'échantillons sortiraient au plus pour n en entrée. */
    int maxOutput (int n) const noexcept { return (int) std::ceil ((double) n / step) + 2; }

    int process (const float* in, int n, float* out, int maxOut) noexcept
    {
        const auto& h = SincKernel::get();
        const float inv = (float) (1.0 / stretch);
        int written = 0;

        while (n > 0)
        {
            const int take = std::min (n, (int) buf.size() - count);
            if (take <= 0) break;                             // (ne peut arriver que si on dépasse maxInput)
            std::copy (in, in + take, buf.begin() + count);
            in += take; n -= take; count += take;

            while (written < maxOut && pos + reach < (double) count)
            {
                const int i0 = (int) pos;
                const float frac = (float) (pos - i0);
                double acc = 0.0;
                for (int k = -reach + 1; k <= reach; ++k)
                    acc += (double) buf[(size_t) (i0 + k)] * h (std::abs ((float) k - frac) * inv);
                out[written++] = (float) acc * inv;
                pos += step;
            }

            const int drop = std::max (0, (int) pos - reach);  // ce qui ne servira plus
            if (drop > 0)
            {
                std::copy (buf.begin() + drop, buf.begin() + count, buf.begin());
                count -= drop;
                pos -= (double) drop;
            }
        }
        return written;
    }

private:
    std::vector<float> buf;
    double step = 1.0, stretch = 1.0, pos = 0.0;
    int reach = SincKernel::kHalf + 1, count = 0;
};
} // namespace vdsp
