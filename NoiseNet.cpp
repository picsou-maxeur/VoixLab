#include "NoiseNet.h"
#include "BinaryData.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include <immintrin.h>
#if defined(_MSC_VER)
 #include <intrin.h>
#endif

namespace
{
constexpr int kHop = NoiseNet::kHop, kWin = 2 * kHop, kBins = kHop + 1;
constexpr int kCh = 64;                       // canaux du réseau
constexpr int kLow = 96;                      // fréquences passées au filtre profond (0 à 4,8 kHz)
constexpr int kTaps = 5;                      // longueur de ce filtre, en trames
constexpr int kBandsE = 40, kBandsD = 48;     // bandes vues par les GRU : branches « niveau » et « phase »

//==============================================================================
// Les poids. Toutes les matrices sont rangées par panneaux de 16 sorties (voir ThirdParty/dpdfnet/convert.py).

struct Dense    { const float* w = nullptr; const float* b = nullptr; int in = 0, out = 0; };      // out : multiple de 16
struct Grouped  { const float* w = nullptr; int groups = 0, in = 0, out = 0, wide = 0; };          // wide : out arrondi à 16
struct Gru      { Dense x, h; };                                                                   // entrée et passé -> portes r, z, n
struct Norm     { const float* w = nullptr; const float* b = nullptr; };
struct Conv     { const float* w = nullptr; Dense mix; };
struct Up       { Norm skip; const float* w[3] = {}; Dense mix; };
struct DualPath { Gru up, down; Dense mixBands; Norm normBands; Gru time; Dense mixTime; Norm normTime; };

struct Model
{
    const float *erbMean, *specMean;
    Dense erb0, spec0;
    Conv erb1, erb2, erb3, spec1;
    DualPath pathE[2], pathD[2];
    Grouped sumE, sumD, embIn, embOut;
    Gru emb;
    Grouped maskIn, maskOut, maskBands;
    Gru mask1, mask2;
    Up up3, up2, up1;
    Norm last;
    const float *maskW, *maskB;
    Grouped dfIn, dfSkip, dfOut;
    Gru df1, df2;
    Dense dfSpec;

    /** Même ordre que convert.py. Renvoie le nombre de valeurs lues. */
    size_t read (const float* start) noexcept
    {
        const float* p = start;
        auto take    = [&p] (int n)           { const float* r = p; p += (n + 15) / 16 * 16; return r; };
        auto dense   = [&take] (int in, int out) { Dense d; d.in = in; d.out = (out + 15) / 16 * 16; d.w = take (in * d.out); d.b = take (d.out); return d; };
        auto grouped = [&take] (int groups, int in, int out)
        {
            Grouped g; g.groups = groups; g.in = in; g.out = out; g.wide = (out + 15) / 16 * 16;
            g.w = take (groups * (in + 1) * g.wide);
            return g;
        };
        auto gru  = [&dense] (int in, int units) { Gru g; g.x = dense (in, 3 * units); g.h = dense (units, 3 * units); return g; };
        auto norm = [&take]                      { Norm n; n.w = take (kCh); n.b = take (kCh); return n; };
        auto conv = [&take, &dense]              { Conv c; c.w = take (3 * kCh); c.mix = dense (kCh, kCh); return c; };
        auto path = [&dense, &gru, &norm]
        {
            DualPath d;
            d.up = gru (kCh, kCh); d.down = gru (kCh, kCh); d.mixBands = dense (2 * kCh, kCh); d.normBands = norm();
            d.time = gru (kCh, kCh); d.mixTime = dense (kCh, kCh); d.normTime = norm();
            return d;
        };
        auto up = [&norm, &take, &dense] (int times)
        {
            Up u; u.skip = norm();
            for (int k = 0; k < times; ++k) u.w[k] = take (3 * kCh);
            u.mix = dense (kCh, kCh);
            return u;
        };

        erbMean = take (kBins); specMean = take (kLow);
        erb0 = dense (9, kCh); erb1 = conv(); erb2 = conv(); erb3 = conv();
        pathE[0] = path(); pathE[1] = path();
        spec0 = dense (18, kCh); spec1 = conv();
        pathD[0] = path(); pathD[1] = path();
        sumD = grouped (32, 96, 16); sumE = grouped (32, 80, 16);
        embIn = grouped (16, 64, 16); emb = gru (256, 256); embOut = grouped (16, 16, 32);
        maskIn = grouped (16, 32, 16); mask1 = gru (256, 256); mask2 = gru (256, 256);
        maskOut = grouped (16, 16, 32); maskBands = grouped (32, 16, 80);
        up3 = up (2); up2 = up (2); up1 = up (3);
        last = norm(); maskW = take (3 * kCh); maskB = take (1);
        dfIn = grouped (8, 64, 32); df1 = gru (256, 256); df2 = gru (256, 256);
        dfSkip = grouped (16, 32, 16); dfSpec = dense (kTaps * kCh, 10); dfOut = grouped (16, 16, 60);
        return (size_t) (p - start);
    }
};

/** Ce que le réseau retient d'une trame à l'autre. */
struct alignas (64) State
{
    float erbMean[kBins + 15], specMean[kLow];
    float erb[3][kHop + 2], specRe[3][kLow + 2], specIm[3][kLow + 2];              // 3 dernières trames d'entrée, bordées de zéros
    float c0[kLow * 2 * kTaps * kCh];
    float pathE[2][kBandsE * kCh], pathD[2][kBandsD * kCh];
    float emb[256], mask1[256], mask2[256], df1[256], df2[256];
    float re[kTaps][kBins], im[kTaps][kBins], mask[kTaps][kBins];                  // 5 derniers spectres et masques
    float input[kWin], tail[kHop];
    int slot, turn;                                                                // position dans les mémoires de 5 et de 3 trames
};

/** Tampons de travail (rien à retenir). */
struct alignas (64) Scratch
{
    float erb[kHop * 9 + 16], spec[kLow * 18 + 16];
    float e0[480 * kCh], e1[160 * kCh], e2[80 * kCh], e3[40 * kCh];
    float d0[482 * kCh], d1[160 * kCh], d2[80 * kCh], d3[40 * kCh];
    float pathE[kBandsE * kCh], pathD[kBandsD * kCh];
    float wide[480 * kCh], both[kBandsD * 2 * kCh], mixed[kBandsD * kCh];
    float gx[kBandsD * 3 * kCh], gh[kBandsD * 3 * kCh];                            // (sert aussi aux GRU de 256 : 768 valeurs)
    float h[kCh], group[96];
    float a[1024], b[256], summary[512];
    float mask[kBins + 15], coefs[kLow * 2 * kTaps], direct[kLow * 16];
    float re[kBins], im[kBins], frame[kWin];
};

//==============================================================================
// Les calculs, en deux versions.

namespace base
{
 #define NOISENET_AVX2 0
 #include "NoiseNetMaths.inl"
 #undef NOISENET_AVX2
}

#if defined(__clang__)
 #pragma clang attribute push (__attribute__ ((target ("avx2,fma"))), apply_to = function)
#elif defined(__GNUC__)
 #pragma GCC push_options
 #pragma GCC target ("avx2,fma")
#endif
namespace fast
{
 #define NOISENET_AVX2 1
 #include "NoiseNetMaths.inl"
 #undef NOISENET_AVX2
}
#if defined(__clang__)
 #pragma clang attribute pop
#elif defined(__GNUC__)
 #pragma GCC pop_options
#endif

/** AVX2 et FMA présents, et gérés par Windows ? */
bool cpuHasAvx2() noexcept
{
   #if defined(_MSC_VER) && ! defined(__clang__)
    int r[4];
    __cpuid (r, 0);
    if (r[0] < 7) return false;
    __cpuid (r, 1);
    const bool fma = (r[2] & (1 << 12)) != 0, saves = (r[2] & (1 << 27)) != 0;
    if (! fma || ! saves || (_xgetbv (0) & 6) != 6) return false;
    __cpuidex (r, 7, 0);
    return (r[1] & (1 << 5)) != 0;
   #else
    return __builtin_cpu_supports ("avx2") && __builtin_cpu_supports ("fma");
   #endif
}

//==============================================================================
/** FFT réelle de 960 points (VoixLab n'avait que des puissances de 2). */
class Fft960
{
public:
    Fft960()
    {
        // FFT complexe de 480 = 4·4·2·3·5, méthode de Stockham : les étages se lisent et s'écrivent dans l'ordre
        const double turn = -2.0 * 3.14159265358979323846;
        int n = kHop, stride = 1;
        for (int radix : { 4, 4, 2, 3, 5 })
        {
            Stage s;
            s.radix = radix; s.stride = stride; s.m = n / radix;
            for (int p = 0; p < s.m; ++p)
                for (int k = 0; k < radix; ++k)
                    for (int r = 0; r < radix; ++r)
                    {
                        const double a = turn * (double) ((k * (p + s.m * r)) % n) / n;
                        s.c.push_back ((float) std::cos (a));
                        s.s.push_back ((float) std::sin (a));
                    }
            stages.push_back (std::move (s));
            n /= radix;
            stride *= radix;
        }
        for (int k = 0; k <= kHop; ++k)
        {
            wr[k] = (float) std::cos (turn * k / kWin);
            wi[k] = (float) std::sin (turn * k / kWin);
        }
    }

    /** 960 réels -> 481 complexes, sans mise à l'échelle. */
    void forward (const float* x, float* re, float* im) noexcept
    {
        for (int i = 0; i < kHop; ++i) { ar[i] = x[2 * i]; ai[i] = x[2 * i + 1]; }
        transform (ar, ai, br, bi);
        re[0] = ar[0] + ai[0]; im[0] = 0.0f;
        re[kHop] = ar[0] - ai[0]; im[kHop] = 0.0f;
        for (int k = 1; k < kHop; ++k)
        {
            const float er = 0.5f * (ar[k] + ar[kHop - k]), ei = 0.5f * (ai[k] - ai[kHop - k]);
            const float dr = 0.5f * (ai[k] + ai[kHop - k]), di = -0.5f * (ar[k] - ar[kHop - k]);
            re[k] = er + wr[k] * dr - wi[k] * di;
            im[k] = ei + wr[k] * di + wi[k] * dr;
        }
    }

    /** 481 complexes -> 960 réels ; forward puis inverse = identité. */
    void inverse (const float* re, const float* im, float* x) noexcept
    {
        for (int k = 0; k < kHop; ++k)
        {
            const float ar2 = re[k], ai2 = k == 0 ? 0.0f : im[k];
            const float br2 = re[kHop - k], bi2 = k == 0 ? 0.0f : -im[kHop - k];
            const float er = 0.5f * (ar2 + br2), ei = 0.5f * (ai2 + bi2);
            const float dr = 0.5f * (ar2 - br2), di = 0.5f * (ai2 - bi2);
            const float orr = dr * wr[k] + di * wi[k], oi = di * wr[k] - dr * wi[k];
            ar[k] = er - oi;
            ai[k] = ei + orr;
        }
        transform (ai, ar, bi, br);                         // sens inverse : partie réelle et imaginaire échangées
        const float g = 1.0f / (float) kHop;
        for (int i = 0; i < kHop; ++i) { x[2 * i] = ar[i] * g; x[2 * i + 1] = ai[i] * g; }
    }

private:
    struct Stage { int radix = 0, stride = 0, m = 0; std::vector<float> c, s; };

    /** Résultat dans re, im ; tr, ti servent de brouillon. */
    void transform (float* re, float* im, float* tr, float* ti) noexcept
    {
        float *xr = re, *xi = im, *yr = tr, *yi = ti;
        for (const auto& st : stages)
        {
            const float* c = st.c.data();
            const float* s = st.s.data();
            const int n = st.stride;
            for (int p = 0; p < st.m; ++p)
                for (int k = 0; k < st.radix; ++k)
                {
                    float* or_ = yr + n * (st.radix * p + k);
                    float* oi_ = yi + n * (st.radix * p + k);
                    for (int q = 0; q < n; ++q) { or_[q] = 0.0f; oi_[q] = 0.0f; }
                    for (int r = 0; r < st.radix; ++r, ++c, ++s)
                    {
                        const float* ir = xr + n * (p + st.m * r);
                        const float* ii = xi + n * (p + st.m * r);
                        const float cc = *c, ss = *s;
                        for (int q = 0; q < n; ++q)
                        {
                            or_[q] += ir[q] * cc - ii[q] * ss;
                            oi_[q] += ir[q] * ss + ii[q] * cc;
                        }
                    }
                }
            std::swap (xr, yr);
            std::swap (xi, yi);
        }
        if (xr != re)
        {
            std::memcpy (re, xr, sizeof (float) * (size_t) kHop);
            std::memcpy (im, xi, sizeof (float) * (size_t) kHop);
        }
    }

    std::vector<Stage> stages;
    float wr[kHop + 1], wi[kHop + 1];
    float ar[kHop], ai[kHop], br[kHop], bi[kHop];
};

/** float16 -> float32 (les poids sont rangés en 16 bits dans l'exe). */
float fromHalf (uint16_t h) noexcept
{
    const uint32_t sign = (uint32_t) (h & 0x8000u) << 16;
    const uint32_t mag = h & 0x7fffu;
    float f;
    if (mag >= 0x0400u) { const uint32_t bits = (mag << 13) + 0x38000000u; std::memcpy (&f, &bits, 4); }
    else                f = (float) mag * 5.9604644775390625e-8f;                  // nombres tout petits
    uint32_t bits;
    std::memcpy (&bits, &f, 4);
    bits |= sign;
    std::memcpy (&f, &bits, 4);
    return f;
}
} // namespace

//==============================================================================
struct NoiseNet::Impl
{
    std::vector<float> storage;                 // tous les poids, en 32 bits
    Model model;
    bool ready = false, avx2 = false;
    std::unique_ptr<State> state { new State };
    std::unique_ptr<Scratch> work { new Scratch };
    Fft960 fft;
    float window[kWin];
};

NoiseNet::NoiseNet (bool allowAvx2) : impl (new Impl)
{
    auto& n = *impl;
    n.avx2 = allowAvx2 && cpuHasAvx2();

    const auto* bytes = reinterpret_cast<const unsigned char*> (BinaryData::dpdfnet2_48k_bin);
    const size_t count = (size_t) BinaryData::dpdfnet2_48k_binSize / 2;
    n.storage.resize (count + 16);
    const size_t shift = (16 - (reinterpret_cast<uintptr_t> (n.storage.data()) / 4) % 16) % 16;        // aligné sur 64 octets
    float* w = n.storage.data() + shift;
    for (size_t i = 0; i < count; ++i) w[i] = fromHalf ((uint16_t) (bytes[2 * i] | (bytes[2 * i + 1] << 8)));
    n.ready = n.model.read (w) == count;

    for (int i = 0; i < kWin; ++i)              // fenêtre de Vorbis
    {
        const double s = std::sin (3.14159265358979323846 * (i + 0.5) / kWin);
        n.window[i] = (float) std::sin (0.5 * 3.14159265358979323846 * s * s);
    }
    std::memset (static_cast<void*> (n.work.get()), 0, sizeof (Scratch));
    reset();
}

NoiseNet::~NoiseNet() = default;

bool NoiseNet::isReady() const noexcept  { return impl->ready; }
bool NoiseNet::usesAvx2() const noexcept { return impl->avx2; }

void NoiseNet::reset() noexcept
{
    auto& s = *impl->state;
    std::memset (static_cast<void*> (&s), 0, sizeof (State));
    if (! impl->ready) return;
    std::memcpy (s.erbMean, impl->model.erbMean, sizeof (s.erbMean));
    std::memcpy (s.specMean, impl->model.specMean, sizeof (s.specMean));
}

void NoiseNet::process (const float* in, float* out) noexcept
{
    auto& n = *impl;
    auto& s = *n.state;
    auto& t = *n.work;

    // --- Spectre des 20 dernières ms
    std::memmove (s.input, s.input + kHop, sizeof (float) * (size_t) kHop);
    std::memcpy (s.input + kHop, in, sizeof (float) * (size_t) kHop);
    for (int i = 0; i < kWin; ++i) t.frame[i] = s.input[i] * n.window[i];
    s.slot = (s.slot + 1) % kTaps;
    s.turn = (s.turn + 1) % 3;
    float* re = s.re[s.slot];
    float* im = s.im[s.slot];
    n.fft.forward (t.frame, re, im);

    if (n.ready)
    {
        // --- Entrées du réseau : niveau (dB) et phase, chacun ramené à sa moyenne récente (~0,5 s)
        constexpr float scale = 1.0f / (float) kWin;
        for (int f = 0; f < kBins; ++f)
        {
            const float mag = std::sqrt (re[f] * re[f] + im[f] * im[f]) * scale;
            const float db = 10.0f * std::log10 (mag + 1.0e-10f);
            s.erbMean[f] = 0.98f * s.erbMean[f] + 0.02f * db;
            if (f < kHop) s.erb[s.turn][f + 1] = (db - s.erbMean[f]) * (1.0f / 40.0f);
            if (f < kLow)
            {
                s.specMean[f] = 0.98f * s.specMean[f] + 0.02f * mag;
                const float g = scale / std::sqrt (s.specMean[f] + 1.0e-12f);
                s.specRe[s.turn][f + 1] = re[f] * g;
                s.specIm[s.turn][f + 1] = im[f] * g;
            }
        }
        for (int k = 0; k < 3; ++k)                                     // 3 trames × 3 bandes voisines par bande
        {
            const int r = (s.turn + 1 + k) % 3;                         // la plus ancienne d'abord
            for (int f = 0; f < kHop; ++f)
                for (int j = 0; j < 3; ++j) t.erb[f * 9 + 3 * k + j] = s.erb[r][f + j];
            for (int f = 0; f < kLow; ++f)
                for (int j = 0; j < 3; ++j)
                {
                    t.spec[f * 18 + 3 * k + j]     = s.specRe[r][f + j];
                    t.spec[f * 18 + 9 + 3 * k + j] = s.specIm[r][f + j];
                }
        }

        if (n.avx2) fast::think (n.model, s, t);
        else        base::think (n.model, s, t);
    }
    else
    {
        std::fill (t.mask, t.mask + kBins, 1.0f);
        std::fill (t.coefs, t.coefs + kLow * 2 * kTaps, 0.0f);
        for (int f = 0; f < kLow; ++f) t.coefs[f * 2 * kTaps + 4] = 1.0f;
    }

    // --- La trame d'il y a 20 ms : masque, puis filtre profond sous 4,8 kHz
    std::memcpy (s.mask[s.slot], t.mask, sizeof (s.mask[0]));
    const int mid = (s.slot + 3) % kTaps;
    for (int f = 0; f < kBins; ++f) { t.re[f] = s.re[mid][f] * t.mask[f]; t.im[f] = s.im[mid][f] * t.mask[f]; }
    for (int k = 0; k < kTaps; ++k)
    {
        const int frame = (s.slot + 1 + k) % kTaps;                                    // de la plus ancienne à la plus récente
        const float* xr = s.re[frame];
        const float* xi = s.im[frame];
        const float* mask = s.mask[k < 2 ? (frame + 2) % kTaps : s.slot];              // le masque d'une trame arrive 2 trames après elle
        for (int f = 0; f < kLow; ++f)
        {
            const float cr = t.coefs[f * 2 * kTaps + 2 * k] * mask[f], ci = t.coefs[f * 2 * kTaps + 2 * k + 1] * mask[f];
            const float yr = xr[f] * cr - xi[f] * ci, yi = xr[f] * ci + xi[f] * cr;
            t.re[f] = k == 0 ? yr : t.re[f] + yr;
            t.im[f] = k == 0 ? yi : t.im[f] + yi;
        }
    }

    // --- Retour au son
    n.fft.inverse (t.re, t.im, t.frame);
    for (int i = 0; i < kHop; ++i)
    {
        out[i] = s.tail[i] + t.frame[i] * n.window[i];
        s.tail[i] = t.frame[kHop + i] * n.window[kHop + i];
    }
}
