#pragma once

#include <cmath>
#include <complex>
#include <vector>
#include <cassert>

#ifndef M_PI                 // (absent avec MinGW en mode C++ strict)
 #define M_PI 3.14159265358979323846
#endif

namespace vdsp
{
/**
    FFT réelle (taille puissance de 2), sans allocation pendant le traitement.

    forward : N échantillons réels -> N/2 + 1 valeurs complexes (bins 0 … Nyquist), sans mise à l'échelle.
    inverse : N/2 + 1 valeurs complexes -> N échantillons réels, divisés par N (forward puis inverse = identité).

    Implémentation : FFT complexe radix-2 de taille N/2 sur les échantillons pairs/impairs, puis
    recombinaison (méthode classique « deux réels dans un complexe »).
*/
class RealFFT
{
public:
    using cf = std::complex<float>;

    RealFFT() = default;
    explicit RealFFT (int n) { setSize (n); }

    void setSize (int n)
    {
        assert (n >= 4 && (n & (n - 1)) == 0);
        N = n;
        M = n / 2;
        // tables de la FFT complexe de taille M
        rev.assign ((size_t) M, 0);
        int bits = 0; while ((1 << bits) < M) ++bits;
        for (int i = 0; i < M; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) M / 2 + 1);
        for (int i = 0; i <= M / 2; ++i)
            tw[(size_t) i] = cf ((float) std::cos (-2.0 * M_PI * i / M), (float) std::sin (-2.0 * M_PI * i / M));
        // tables de recombinaison réelle (taille N)
        twr.resize ((size_t) M + 1);
        for (int k = 0; k <= M; ++k)
            twr[(size_t) k] = cf ((float) std::cos (-2.0 * M_PI * k / N), (float) std::sin (-2.0 * M_PI * k / N));
        re.assign ((size_t) M, 0.0f);
        im.assign ((size_t) M, 0.0f);
        // twiddles rangés par étage (accès contigus)
        stageRe.clear(); stageIm.clear();
        for (int len = 2; len <= M; len <<= 1)
        {
            std::vector<float> a ((size_t) len / 2), b ((size_t) len / 2);
            for (int j = 0; j < len / 2; ++j)
            {
                a[(size_t) j] = (float) std::cos (-2.0 * M_PI * j / len);
                b[(size_t) j] = (float) std::sin (-2.0 * M_PI * j / len);
            }
            stageRe.push_back (std::move (a));
            stageIm.push_back (std::move (b));
        }
    }

    int getSize() const noexcept { return N; }

    void forward (const float* in, cf* out) noexcept
    {
        for (int i = 0; i < M; ++i)
        {
            const int r = rev[(size_t) i];
            re[(size_t) r] = in[2 * i];
            im[(size_t) r] = in[2 * i + 1];
        }
        transform (false);
        // X[k] = (Z[k] + conj Z[M-k]) / 2 - i/2 W^k (Z[k] - conj Z[M-k])
        out[0] = cf (re[0] + im[0], 0.0f);
        out[M] = cf (re[0] - im[0], 0.0f);
        for (int k = 1; k < M; ++k)
        {
            const float ar = re[(size_t) k], ai = im[(size_t) k];
            const float br = re[(size_t) (M - k)], bi = -im[(size_t) (M - k)];
            const float er = 0.5f * (ar + br), ei = 0.5f * (ai + bi);
            // o = (a - b) * (-i/2)
            const float orr = 0.5f * (ai - bi), oi = -0.5f * (ar - br);
            const float wr = twr[(size_t) k].real(), wi = twr[(size_t) k].imag();
            out[k] = cf (er + wr * orr - wi * oi, ei + wr * oi + wi * orr);
        }
    }

    void inverse (const cf* in, float* out) noexcept
    {
        // reconstruit Z[k] = E[k] + i O[k], avec E/O les spectres des échantillons pairs/impairs
        for (int k = 0; k < M; ++k)
        {
            const float ar = in[k].real(), ai = in[k].imag();
            const float br = in[M - k].real(), bi = -in[M - k].imag();
            const float er = 0.5f * (ar + br), ei = 0.5f * (ai + bi);
            const float dr = 0.5f * (ar - br), di = 0.5f * (ai - bi);
            const float wr = twr[(size_t) k].real(), wi = -twr[(size_t) k].imag();     // conj(W^k)
            const float orr = dr * wr - di * wi, oi = dr * wi + di * wr;
            const int r = rev[(size_t) k];
            re[(size_t) r] = er - oi;      // e + i o
            im[(size_t) r] = ei + orr;
        }
        transform (true);
        const float s = 1.0f / (float) M;
        for (int i = 0; i < M; ++i)
        {
            out[2 * i]     = re[(size_t) i] * s;
            out[2 * i + 1] = im[(size_t) i] * s;
        }
    }

private:
    void transform (bool inverseDir) noexcept
    {
        float* R = re.data();
        float* I = im.data();
        const float sgn = inverseDir ? -1.0f : 1.0f;
        for (int len = 2, stage = 0; len <= M; len <<= 1, ++stage)
        {
            const int half = len >> 1;
            const float* wr = stageRe[(size_t) stage].data();
            const float* wi = stageIm[(size_t) stage].data();
            for (int i = 0; i < M; i += len)
            {
                float* r0 = R + i; float* i0 = I + i;
                float* r1 = r0 + half; float* i1 = i0 + half;
                for (int j = 0; j < half; ++j)
                {
                    const float c = wr[j], d = sgn * wi[j];
                    const float vr = r1[j] * c - i1[j] * d;
                    const float vi = r1[j] * d + i1[j] * c;
                    const float ur = r0[j], ui = i0[j];
                    r0[j] = ur + vr; i0[j] = ui + vi;
                    r1[j] = ur - vr; i1[j] = ui - vi;
                }
            }
        }
    }

    int N = 0, M = 0;
    std::vector<int> rev;
    std::vector<cf> tw, twr;
    std::vector<float> re, im;
    std::vector<std::vector<float>> stageRe, stageIm;
};
} // namespace vdsp
