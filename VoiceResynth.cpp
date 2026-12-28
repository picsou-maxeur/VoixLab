#include "VoiceResynth.h"
#include <algorithm>
#include <cstring>

namespace vdsp
{
namespace
{
    int nextPow2 (int x) { int p = 1; while (p < x) p <<= 1; return p; }
    constexpr float kQ1 = -0.15f;          // compensation du liftrage (CheapTrick)
    constexpr float kTiny = 1.0e-14f;
}

//==============================================================================
void VoiceResynth::prepare (double sampleRate, int maxVoices, float maxDelayMs)
{
    fs = sampleRate;
    maxVoicesPrepared = std::max (1, std::min (kMaxVoices, maxVoices));
    hop = std::max (8, (int) std::lround (fs * 0.005));
    N = nextPow2 ((int) std::ceil (3.0 * fs / f0Floor) + 4);
    half = N / 2 + 1;
    look = (int) std::ceil (1.5 * fs / f0Floor) + 2;
    preRing = std::max (16, (int) std::lround (fs * 0.0007));
    delay = look + 2 * hop + preRing + 2;      // + 1 image : médiane de la hauteur sur 3 images

    const int inSize = nextPow2 (4 * (N + look + hop) + 8192);
    inRing.assign ((size_t) inSize, 0.0f);
    inMask = inSize - 1;

    // hauteur : signal décimé vers ~12 kHz
    dec = std::max (1, (int) std::lround (fs / 12000.0));
    fsd = fs / dec;
    const double fc = std::min (fsd * 0.42, 1500.0);        // la hauteur se lit mieux sans les aigus (formants)
    decA.setLowPass (fs, fc, 0.5412);
    decB.setLowPass (fs, fc, 1.3066);
    tauMin = std::max (2, (int) std::floor (fsd / f0Ceil));
    tauMax = (int) std::ceil (fsd / f0Floor) + 1;
    yinW = tauMax;
    yinN = nextPow2 (2 * yinW + tauMax + 2);
    yinFft.setSize (yinN);
    yinBuf.assign ((size_t) yinN, 0.0f);
    yinBuf2.assign ((size_t) yinN, 0.0f);
    yinD.assign ((size_t) tauMax + 2, 0.0f);
    yinCum.assign ((size_t) (yinW + tauMax + 2), 0.0f);
    yinSpecA.assign ((size_t) yinN / 2 + 1, cf());
    yinSpecB.assign ((size_t) yinN / 2 + 1, cf());
    const int decSize = nextPow2 (4 * (yinW + tauMax) + 4096);
    decRing.assign ((size_t) decSize, 0.0f);
    decMask = decSize - 1;

    // analyse
    fft.setSize (N);
    win.assign ((size_t) N, 0.0f);
    tmp.assign ((size_t) N, 0.0f);
    tmp2.assign ((size_t) N, 0.0f);
    cum.assign ((size_t) (half + 2 * N + 8), 0.0f);
    spec.assign ((size_t) half, cf());
    spec2.assign ((size_t) half, cf());

    const float nyq = (float) (fs * 0.5);
    const float edges[kBands + 1] = { 0.0f, 800.0f, 1600.0f, 2800.0f, 4200.0f, 6000.0f, 8500.0f, 12000.0f, 1.0e9f };
    for (int b = 0; b <= kBands; ++b) bandEdges[b] = std::min (edges[b], nyq);

    // bruit
    Nn = nextPow2 (4 * hop);
    halfN = Nn / 2 + 1;
    noiseFft.setSize (Nn);
    noiseSpec.assign ((size_t) halfN, cf());
    noiseBuf.assign ((size_t) Nn, 0.0f);
    crispSpec.assign ((size_t) halfN, cf());
    crispBuf.assign ((size_t) Nn, 0.0f);
    crispCross.assign ((size_t) halfN, 0.0f);
    for (int k = 0; k < halfN; ++k)
    {
        const float x = clamp01 (((float) k * (float) fs / (float) Nn - 800.0f) / 800.0f);
        crispCross[(size_t) k] = std::sin (0.5f * (float) M_PI * x);
    }
    noiseWin.assign ((size_t) (2 * hop), 0.0f);
    for (int i = 0; i < 2 * hop; ++i)
        noiseWin[(size_t) i] = (float) std::sin (M_PI * (i + 0.5) / (2.0 * hop));   // fenêtres à puissance complémentaire

    const int needFrames = (int) std::ceil (maxDelayMs * 0.001 * fs / hop) + 8;
    int nf = 8; while (nf < needFrames) nf <<= 1;
    frames.assign ((size_t) nf, Frame());
    frameMask = nf - 1;
    for (auto& fr : frames)
    {
        fr.logEnv.assign ((size_t) half, -30.0f);
        fr.periodic.assign ((size_t) maxVoicesPrepared, std::vector<cf> ((size_t) half, cf()));
        fr.noiseMag.assign ((size_t) halfN, 0.0f);
    }

    const int olaSize = nextPow2 (4 * N + 8192);
    perOla.assign ((size_t) olaSize, 0.0f);
    noiseOla.assign ((size_t) olaSize, 0.0f);
    olaMask = olaSize - 1;
    pulseSpec.assign ((size_t) half, cf());
    grain.assign ((size_t) N, 0.0f);
    warpTmp.assign ((size_t) half, 0.0f);
    warpTmp2.assign ((size_t) half, 0.0f);
    warpSpec.assign ((size_t) half, cf());

    reset();
}

void VoiceResynth::reset()
{
    std::fill (inRing.begin(), inRing.end(), 0.0f);
    std::fill (decRing.begin(), decRing.end(), 0.0f);
    std::fill (perOla.begin(), perOla.end(), 0.0f);
    std::fill (noiseOla.begin(), noiseOla.end(), 0.0f);
    decA.reset(); decB.reset();
    inCount = 0; decCount = 0; decPhase = 0;
    outCount = 0; nextNoiseHop = 0;
    analysed = -1;
    for (auto& fr : frames) { fr.index = -1; fr.synthReady = false; fr.f0 = 0; fr.voicing = 0; fr.mappedF0 = 0; }
    for (auto& p : nextPulse) p = 0.0;
    pulseWrite = pulseRead = 0;
    for (auto& a : prevAp) a = 1.0f;
    prevF0 = 0.0f; unvoicedRun = 0;
    lastF0 = 0.0f; lastVoicing = 0.0f;
}

void VoiceResynth::setVoices (const Voice* v, int n) noexcept
{
    numVoices = std::max (1, std::min (maxVoicesPrepared, n));
    for (int i = 0; i < numVoices; ++i) voices[i] = v[i];
}

//==============================================================================
// Hauteur : YIN sur le signal décimé, fenêtre centrée sur l'image

float VoiceResynth::estimateF0 (int64_t centre, float& voicing) noexcept
{
    const int Ls = yinW + tauMax;
    const int64_t cd = centre / dec;
    // YIN compare s[j] et s[j+τ] pour j < W : la zone analysée est centrée sur start + (W+τ)/2.
    // On la centre sur l'image pour la période attendue (sinon la hauteur arrive ~5 ms en retard
    // par rapport au timbre et aux consonnes), sans dépasser ce qui est déjà arrivé.
    const double tg = prevF0 > 0.0f ? fsd / prevF0 : fsd / 160.0;
    int64_t start = cd - (int64_t) std::lround (0.5 * (yinW + tg));
    start = std::min<int64_t> (start, cd + (look - 2 * dec) / dec - Ls);

    // segment + énergie
    double e = 0;
    for (int i = 0; i < Ls; ++i)
    {
        const float v = decRing[(size_t) ((start + i) & decMask)];
        yinBuf2[(size_t) i] = v;
        e += (double) v * v;
    }
    std::fill (yinBuf2.begin() + Ls, yinBuf2.end(), 0.0f);
    const double rms = std::sqrt (e / Ls);
    if (rms < 3.0e-4)            // < -70 dBFS : silence
    {
        voicing = 0.0f;
        return 0.0f;
    }

    // r(τ) = Σ_{j<W} s[j] s[j+τ] par FFT
    std::fill (yinBuf.begin(), yinBuf.end(), 0.0f);
    std::copy (yinBuf2.begin(), yinBuf2.begin() + yinW, yinBuf.begin());
    yinFft.forward (yinBuf.data(), yinSpecA.data());
    yinFft.forward (yinBuf2.data(), yinSpecB.data());
    for (size_t k = 0; k < yinSpecA.size(); ++k)
    {
        const cf a = yinSpecA[k], b = yinSpecB[k];
        yinSpecA[k] = cf (a.real() * b.real() + a.imag() * b.imag(), a.real() * b.imag() - a.imag() * b.real());   // conj(a) * b
    }
    yinFft.inverse (yinSpecA.data(), yinBuf.data());

    // énergies glissantes
    yinCum[0] = 0.0f;
    for (int i = 0; i < Ls; ++i) yinCum[(size_t) i + 1] = yinCum[(size_t) i] + yinBuf2[(size_t) i] * yinBuf2[(size_t) i];
    const float A = yinCum[(size_t) yinW];

    // différence normalisée cumulée (CMNDF)
    yinD[0] = 1.0f;
    double run = 0;
    for (int t = 1; t <= tauMax; ++t)
    {
        const float B = yinCum[(size_t) (t + yinW)] - yinCum[(size_t) t];
        const float d = std::max (0.0f, A + B - 2.0f * yinBuf[(size_t) t]);
        run += d;
        yinD[(size_t) t] = run > 0 ? (float) (d * t / run) : 1.0f;
    }

    // Choix de la période : le plus petit creux presque aussi profond que le meilleur.
    // (Un seuil fixe se fait piéger par les résonances de la bouche, qui créent des creux à
    //  1/2, 1/3, 1/5 de la vraie période : on trouvait 3× ou 5× la bonne hauteur.)
    int gBest = tauMin;
    for (int t = tauMin; t < tauMax; ++t) if (yinD[(size_t) t] < yinD[(size_t) gBest]) gBest = t;
    const float gmin = yinD[(size_t) gBest];
    const float tol = gmin + 0.04f + 0.3f * gmin;
    // Une vraie période se répète : la CMNDF doit aussi être basse à 2×, 3×… cette période.
    // Une « fausse » période (résonance de la bouche) ne l'est pas à ses multiples.
    auto dipNear = [this] (double t) -> float
    {
        const int lo = std::max (tauMin, (int) std::floor (t * 0.97) - 1);
        const int hi = std::min (tauMax, (int) std::ceil (t * 1.03) + 1);
        float m = 1e9f;
        for (int i = lo; i <= hi; ++i) m = std::min (m, yinD[(size_t) i]);
        return m;
    };
    int best = gBest;
    for (int t = tauMin + 1; t < gBest; ++t)
    {
        const float d = yinD[(size_t) t];
        if (! (d <= tol && d <= yinD[(size_t) t - 1] && d <= yinD[(size_t) t + 1])) continue;
        bool consistent = true;
        for (int m = 2; m * t <= tauMax - 2 && m <= 4; ++m)
            if (dipNear ((double) m * t) > std::max (tol, d) + 0.12f) { consistent = false; break; }
        if (consistent) { best = t; break; }
    }

    // Continuité : un saut de plus d'une demi-octave en 5 ms avec une périodicité moyenne, c'est
    // presque toujours une erreur (consonne, fin de mot, résonance). On garde la hauteur récente si
    // un creux correct existe autour, sinon on considère l'image comme non voisée.
    if (prevF0 > 0.0f)
    {
        const float f = (float) (fsd / best);
        const float jump = std::abs (std::log2 (f / prevF0));
        if (jump > 0.5f && yinD[(size_t) best] > 0.2f)
        {
            const double tp = fsd / prevF0;
            const int lo = std::max (tauMin, (int) std::floor (tp * 0.87));
            const int hi = std::min (tauMax - 1, (int) std::ceil (tp * 1.15));
            int ci = -1;
            for (int t = lo; t <= hi; ++t) if (ci < 0 || yinD[(size_t) t] < yinD[(size_t) ci]) ci = t;
            if (ci > tauMin && ci < tauMax - 1 && yinD[(size_t) ci] < yinD[(size_t) best] + 0.2f) best = ci;
            else { voicing = 0.0f; return 0.0f; }
        }
    }

    // correction d'octave par continuité
    if (prevF0 > 0.0f)
    {
        const float f = (float) (fsd / best);
        const float r = f / prevF0;
        if (r > 1.7f && r < 2.3f && 2 * best < tauMax)
        {
            int t2 = 2 * best;
            if (yinD[(size_t) t2 - 1] < yinD[(size_t) t2]) --t2;
            if (yinD[(size_t) t2 + 1] < yinD[(size_t) t2]) ++t2;
            if (yinD[(size_t) t2] < yinD[(size_t) best] + 0.1f) best = t2;
        }
        else if (r > 0.4f && r < 0.6f && best / 2 > tauMin)
        {
            int t2 = best / 2;
            if (yinD[(size_t) t2 - 1] < yinD[(size_t) t2]) --t2;
            if (yinD[(size_t) t2 + 1] < yinD[(size_t) t2]) ++t2;
            if (yinD[(size_t) t2] < yinD[(size_t) best] + 0.15f) best = t2;
        }
    }

    // interpolation parabolique
    double tau = best;
    if (best > 1 && best < tauMax)
    {
        const double a = yinD[(size_t) best - 1], b = yinD[(size_t) best], c = yinD[(size_t) best + 1];
        const double den = a - 2 * b + c;
        if (den > 1e-12) tau += 0.5 * (a - c) / den;
    }
    const float aper = yinD[(size_t) best];
    lastFade = rms < 1.5e-3 ? (float) ((rms - 3.0e-4) / 1.2e-3) : 1.0f;   // fondu près du silence
    voicing = clamp01 ((0.47f - aper) / 0.2f) * lastFade;
    return (float) (fsd / tau);
}

//==============================================================================
// Timbre : CheapTrick (fenêtre de 3 périodes, correction DC, lissage, liftrage)

void VoiceResynth::computeEnvelope (int64_t centre, float f0, std::vector<float>& logEnv) noexcept
{
    const double hl = 1.5 * fs / f0;
    const int L = std::min ((int) std::floor (hl), N / 2 - 1);
    double sw = 0, sxw = 0, sw2 = 0;
    for (int n = -L; n <= L; ++n)
    {
        const float w = (float) (0.5 + 0.5 * std::cos (M_PI * n / hl));
        win[(size_t) (n + L)] = w;
        const float x = inputAt (centre + n);
        sw += w; sxw += (double) x * w; sw2 += (double) w * w;
    }
    const float mean = (float) (sxw / sw);           // retrait de la composante continue
    const float norm = (float) (1.0 / std::sqrt (sw2));
    std::fill (tmp.begin(), tmp.end(), 0.0f);
    for (int n = -L; n <= L; ++n)
    {
        const float w = win[(size_t) (n + L)];
        tmp[(size_t) (n + L)] = (inputAt (centre + n) - mean) * w * norm;
    }
    fft.forward (tmp.data(), spec.data());

    // puissance
    float* P = tmp2.data();
    for (int k = 0; k < half; ++k) P[k] = std::norm (spec[(size_t) k]);

    // correction DC : on replie le bas du spectre (sous F0) sur lui-même
    const float b0 = f0 * (float) N / (float) fs;
    const int up = std::min (half - 1, (int) b0);
    for (int k = 0; k <= up; ++k)
    {
        const float pos = b0 - (float) k;
        const int i = (int) pos; const float fr = pos - (float) i;
        const float v = P[std::min (i, half - 1)] * (1.0f - fr) + P[std::min (i + 1, half - 1)] * fr;
        tmp[(size_t) k] = v;              // on stocke à part (tmp est libre maintenant)
    }
    for (int k = 0; k <= up; ++k) P[k] += tmp[(size_t) k];

    // lissage linéaire de largeur 2/3 F0 (somme cumulée avec bords en miroir)
    const float wb = b0 * (2.0f / 3.0f);
    const int M = (int) std::ceil (wb) + 2;
    const int ext = half + 2 * M;
    auto mirror = [this, P] (int i) -> float
    {
        if (i < 0) i = -i;
        if (i > half - 1) i = 2 * (half - 1) - i;
        return P[std::max (0, std::min (half - 1, i))];
    };
    cum[0] = 0.0f;
    for (int j = 0; j < ext; ++j) cum[(size_t) j + 1] = cum[(size_t) j] + mirror (j - M);
    auto C = [this, M] (float x) -> float      // intégrale de -M-0,5 à x
    {
        const float p = x + (float) M + 0.5f;
        const int i = (int) std::floor (p);
        const float fr = p - (float) i;
        return cum[(size_t) i] + (cum[(size_t) i + 1] - cum[(size_t) i]) * fr;
    };
    float* S = tmp.data();
    for (int k = 0; k < half; ++k)
        S[k] = (C ((float) k + 0.5f * wb) - C ((float) k - 0.5f * wb)) / wb + kTiny;

    // liftrage cepstral
    for (int k = 0; k < half; ++k) spec[(size_t) k] = cf (std::log (S[k]), 0.0f);
    fft.inverse (spec.data(), tmp2.data());           // cepstre réel (symétrique)
    const float a = (float) (M_PI * f0 / fs);
    for (int q = 1; q <= N / 2; ++q)
    {
        const float x = a * (float) q;
        const float l = (std::sin (x) / x) * ((1.0f - 2.0f * kQ1) + 2.0f * kQ1 * std::cos (2.0f * x));
        tmp2[(size_t) q] *= l;
        if (q < N / 2) tmp2[(size_t) (N - q)] *= l;
    }
    fft.forward (tmp2.data(), spec.data());
    for (int k = 0; k < half; ++k) logEnv[(size_t) k] = spec[(size_t) k].real();
}

//==============================================================================
// Souffle : cohérence entre deux tranches espacées d'une période, bande par bande

void VoiceResynth::computeAperiodicity (int64_t centre, float& f0, float* ap) noexcept
{
    const double T0 = fs / f0;
    const int L = std::min ((int) std::floor (T0), N / 2 - 1);
    const int64_t i1 = (int64_t) std::llround ((double) centre - T0 * 0.5);
    const int64_t i2 = i1 + (int64_t) std::floor (T0);
    const double base = std::floor (T0);

    std::fill (tmp.begin(), tmp.end(), 0.0f);
    std::fill (tmp2.begin(), tmp2.end(), 0.0f);
    for (int n = -L; n <= L; ++n)
    {
        const float w = (float) (0.5 + 0.5 * std::cos (M_PI * n / T0));
        tmp[(size_t) (n + L)]  = inputAt (i1 + n) * w;
        tmp2[(size_t) (n + L)] = inputAt (i2 + n) * w;
    }
    fft.forward (tmp.data(), spec.data());
    fft.forward (tmp2.data(), spec2.data());

    // produit croisé X1 · conj(X2) (le décalage d'une période se lit dans sa phase)
    for (int k = 0; k < half; ++k)
    {
        const cf a = spec[(size_t) k], b = spec2[(size_t) k];
        warpSpec[(size_t) k] = cf (a.real() * b.real() + a.imag() * b.imag(), a.imag() * b.real() - a.real() * b.imag());
    }

    // 1) période exacte : on cherche le décalage (±3 %) qui aligne le mieux les deux tranches (< 3 kHz).
    //    Sans ça, 1 échantillon d'erreur suffit à faire passer les aigus pour du bruit.
    const float binHz = (float) fs / (float) N;
    const int kMaxRef = std::min (half - 1, (int) (3000.0f / binHz));
    auto corrAt = [&] (double lag, int k0, int k1) -> double
    {
        const double d = lag - base;               // décalage fractionnaire à ajouter à la 2e tranche
        const double w = 2.0 * M_PI * d / N;
        double num = 0;
        double c = std::cos (w * k0), s = std::sin (w * k0);
        const double cw = std::cos (w), sw = std::sin (w);
        for (int k = k0; k <= k1; ++k)
        {
            const cf z = warpSpec[(size_t) k];      // Re (z · e^{-i w k})
            num += z.real() * c + z.imag() * s;
            const double c2 = c * cw - s * sw; s = s * cw + c * sw; c = c2;
        }
        return num;
    };
    double bestLag = T0, bestC = -1e30;
    for (int i = -24; i <= 24; ++i)
    {
        const double lag = T0 * (1.0 + 0.03 * i / 24.0);
        const double c = corrAt (lag, 1, kMaxRef);
        if (c > bestC) { bestC = c; bestLag = lag; }
    }
    for (double stepL : { T0 * 0.03 / 48.0, T0 * 0.03 / 192.0 })       // affinage
    {
        const double l0 = bestLag;
        for (double dl : { -stepL, stepL })
        {
            const double c = corrAt (l0 + dl, 1, kMaxRef);
            if (c > bestC) { bestC = c; bestLag = l0 + dl; }
        }
    }
    f0 = (float) (fs / bestLag);

    // 2) cohérence bande par bande à ce décalage (petite marge ±0,3 échantillon : la voix n'est jamais
    //    parfaitement périodique, on ne veut pas compter ce micro-flottement comme du souffle)
    for (int b = 0; b < kBands; ++b)
    {
        const int k0 = std::max (1, (int) std::ceil (bandEdges[b] / binHz));
        const int k1 = std::min (half - 1, (int) std::floor (bandEdges[b + 1] / binHz));
        double d1 = 0, d2 = 0;
        for (int k = k0; k <= k1; ++k) { d1 += std::norm (spec[(size_t) k]); d2 += std::norm (spec2[(size_t) k]); }
        // la voix a toujours un petit « flottement » d'une période à l'autre (jitter, ~1 %) : sans
        // tolérance, les aigus passeraient pour du souffle. On cherche le meilleur alignement ±1 %.
        const double J = std::max (0.5, 0.01 * T0);
        double best = -1.0;
        for (int i = -4; i <= 4; ++i)
            best = std::max (best, corrAt (bestLag + J * i / 4.0, k0, k1));
        const double rho = (d1 > 0 && d2 > 0) ? best / std::sqrt (d1 * d2) : 0.0;
        ap[b] = std::min (1.0f, std::max (0.001f, (float) (1.0 - rho)));
    }
}

float VoiceResynth::apAtBin (const float* ap, float hz) const noexcept
{
    // interpolation linéaire entre les centres de bandes
    float prevC = 0.5f * (bandEdges[0] + bandEdges[1]);
    if (hz <= prevC) return ap[0];
    for (int b = 1; b < kBands; ++b)
    {
        const float c = 0.5f * (bandEdges[b] + std::min (bandEdges[b + 1], (float) (fs * 0.5)));
        if (hz <= c)
        {
            const float t = (hz - prevC) / std::max (1.0f, c - prevC);
            return ap[b - 1] + (ap[b] - ap[b - 1]) * t;
        }
        prevC = c;
    }
    return ap[kBands - 1];
}

//==============================================================================
void VoiceResynth::analyseFrame (Frame& fr, int64_t index) noexcept
{
    fr.index = index;
    fr.synthReady = false;
    const int64_t c = index * hop;

    float v = 0.0f;
    lastFade = 0.0f;
    float f0 = estimateF0 (c, v);
    float ap[kBands];
    for (float& a : ap) a = 1.0f;
    const bool inRange = std::isfinite (f0) && f0 >= f0Floor && f0 <= f0Ceil && lastFade > 0.0f;
    if (! inRange) v = 0.0f;                    // hauteur hors plage : jamais de voisement (et ap non calculé)
    else
    {
        // Voisement : YIN, ou la ressemblance d'une période à la suivante dans les graves (plus fiable
        // sur les voyelles faibles et les transitions, que YIN déclarait à tort « sans voix » → souffle).
        float f0r = f0;
        computeAperiodicity (c, f0r, ap);
        const float rhoLow = 1.0f - 0.5f * (ap[0] + ap[1]);
        v = std::max (v, clamp01 ((rhoLow - 0.45f) / 0.3f) * lastFade);
        if (v > 0.05f && std::isfinite (f0r) && std::abs (f0r / f0 - 1.0f) < 0.03f) f0 = f0r;     // période affinée à pleine résolution
        for (float& a : ap) if (! std::isfinite (a)) a = 1.0f;
    }
    if (v <= 0.05f) { v = 0.0f; f0 = 0.0f; }

    if (v > 0.3f) { prevF0 = f0; unvoicedRun = 0; }
    else if (++unvoicedRun > 20) prevF0 = 0.0f;          // 100 ms sans voix : on oublie

    fr.f0 = f0;
    fr.voicing = v;

    if (f0 > 0)
    {
        for (int b = 0; b < kBands; ++b)
        {
            float a = 0.6f * ap[b] + 0.4f * prevAp[b];                // un peu de lissage dans le temps
            a = std::pow (a, apGamma);                                // (réglage : voir apGamma)
            prevAp[b] = ap[b];
            fr.ap[b] = 1.0f - v * (1.0f - a);                        // voisement partiel = plus de souffle
        }
    }
    else
    {
        for (int b = 0; b < kBands; ++b) { fr.ap[b] = 1.0f; prevAp[b] = 1.0f; }
    }
    computeEnvelope (c, f0 > 0 ? f0 : 500.0f, fr.logEnv);

    lastF0 = f0;
    lastVoicing = v;
    for (int b = 0; b < kBands; ++b) lastAp[b] = fr.ap[b];
}

//==============================================================================
// Synthèse

void VoiceResynth::minimumPhase (const float* logAmp, cf* out) noexcept
{
    for (int k = 0; k < half; ++k) warpSpec[(size_t) k] = cf (logAmp[k], 0.0f);
    fft.inverse (warpSpec.data(), tmp.data());          // cepstre
    for (int q = 1; q < N / 2; ++q) { tmp[(size_t) q] *= 2.0f; tmp[(size_t) (N - q)] = 0.0f; }
    fft.forward (tmp.data(), out);
    for (int k = 0; k < half; ++k)
    {
        const float m = std::exp (std::min (out[k].real(), 30.0f));
        const float ph = out[k].imag();
        out[k] = cf (m * std::cos (ph), m * std::sin (ph));
    }
}

void VoiceResynth::prepareSynth (Frame& fr) noexcept
{
    float f = fr.f0;
    {
        // médiane sur 3 images : supprime les erreurs isolées (petits « cris » à la resynthèse)
        const Frame& a = frameAt (fr.index - 1);
        const Frame& b = frameAt (fr.index + 1);
        if (f > 0 && a.index == fr.index - 1 && b.index == fr.index + 1 && a.f0 > 0 && b.f0 > 0)
            f = std::max (std::min (a.f0, f), std::min (std::max (a.f0, f), b.f0));
    }
    if (f > 0 && fixedPitch > 0) f = fixedPitch;
    if (f > 0 && mapper != nullptr) f = mapper->map (f, fr.voicing, (double) (fr.index * hop) / fs);
    fr.mappedF0 = f > 0 ? std::max (30.0f, std::min (f, (float) (fs * 0.45))) : 0.0f;

    const float binHz = (float) fs / (float) N;
    // sous la hauteur synthétisée il n'y a rien d'utile : on coupe en douceur (sinon chaque impulsion
    // ajoute une composante continue, et les variations de volume font un grondement très grave)
    float minRatio = voices[0].pitchRatio;
    for (int v = 1; v < numVoices; ++v) minRatio = std::min (minRatio, voices[v].pitchRatio);
    const float fLow = (fr.mappedF0 > 0 ? fr.mappedF0 * minRatio : 120.0f) * 0.5f;
    auto lowCut = [fLow] (float hz) { const float r = hz / fLow, r4 = r * r * r * r; return std::max (1.0e-5f, 1.0f - std::exp (-r4)); };

    for (int v = 0; v < numVoices; ++v)
    {
        // même timbre qu'une voix déjà calculée : on recopie
        int same = -1;
        for (int u = 0; u < v; ++u) if (voices[u].formantRatio == voices[v].formantRatio) { same = u; break; }
        if (same >= 0) { fr.periodic[v] = fr.periodic[same]; continue; }

        const float alpha = std::max (0.25f, std::min (4.0f, voices[v].formantRatio));
        for (int k = 0; k < half; ++k)
        {
            const float src = (float) k / alpha;
            float le;
            if (src >= (float) (half - 1)) le = fr.logEnv[(size_t) half - 1] - 2.0f * (src - (float) (half - 1)) / (float) half;
            else { const int i = (int) src; const float t = src - (float) i; le = fr.logEnv[(size_t) i] * (1 - t) + fr.logEnv[(size_t) i + 1] * t; }
            float apv = apAtBin (fr.ap, (float) k * binHz / alpha);
            apv = apv + breath * (1.0f - apv);
            const float hp = lowCut ((float) k * binHz);
            warpTmp[(size_t) k] = 0.5f * (le + std::log (std::max (1.0e-6f, 1.0f - apv))) + std::log (hp);
            if (v == 0)                                                       // bruit (timbre de la voix 0)
            {
                // le souffle n'a jamais d'énergie utile tout en bas (< 100 Hz) : on coupe, et sous la hauteur en voix timbrée
                const float r = (float) k * binHz / 100.0f, hpN = 1.0f - std::exp (-r * r * r * r);
                warpTmp2[(size_t) k] = std::exp (0.5f * le) * std::sqrt (apv) * (1.0f - fr.voicing * (1.0f - hp)) * hpN;
            }
        }
        minimumPhase (warpTmp.data(), fr.periodic[v].data());

        if (v == 0)
        {
            // amplitude du bruit, rééchantillonnée sur les bins de la FFT du bruit
            const float r = (float) (half - 1) / (float) (halfN - 1);
            for (int k = 0; k < halfN; ++k)
            {
                const float p = (float) k * r;
                const int i = std::min ((int) p, half - 2);
                const float t = p - (float) i;
                fr.noiseMag[(size_t) k] = warpTmp2[(size_t) i] * (1 - t) + warpTmp2[(size_t) i + 1] * t;
            }
        }
    }
    fr.synthReady = true;
}

void VoiceResynth::emitPulse (double t, double ta, int v, float amp) noexcept
{
    const int64_t k = (int64_t) std::floor (ta / hop);
    const float a = (float) (ta / hop - (double) k);
    Frame& f1 = frameAt (k);
    Frame& f2 = frameAt (k + 1);
    if (! f1.synthReady) prepareSynth (f1);
    if (! f2.synthReady) prepareSynth (f2);

    const int64_t ti = (int64_t) std::floor (t);
    const float d = (float) (t - (double) ti) + (float) preRing;
    const double w = 2.0 * M_PI / N * d;
    const cf* p1 = f1.periodic[v].data();
    const cf* p2 = f2.periodic[v].data();
    // rampe de phase (retard fractionnaire) par rotation récursive, recalée tous les 64 bins
    double cr = amp, ci = 0.0;
    const double rr = std::cos (w), ri = -std::sin (w);
    for (int i = 0; i < half; ++i)
    {
        if ((i & 63) == 0) { cr = amp * std::cos (w * i); ci = -amp * std::sin (w * i); }
        const float sr = p1[i].real() * (1.0f - a) + p2[i].real() * a;
        const float si = p1[i].imag() * (1.0f - a) + p2[i].imag() * a;
        pulseSpec[(size_t) i] = cf ((float) (sr * cr - si * ci), (float) (sr * ci + si * cr));
        const double nr = cr * rr - ci * ri; ci = cr * ri + ci * rr; cr = nr;
    }
    fft.inverse (pulseSpec.data(), grain.data());
    const int64_t base = ti - preRing;
    const int m0 = (int) std::max<int64_t> (0, synthStart - base);
    for (int m = m0; m < N; ++m)
        perOla[(size_t) ((base + m) & olaMask)] += grain[(size_t) m];
}

/** Remplace le bruit d'une consonne par la vraie consonne : la tranche d'origine (même instant), dont on ne change
    que l'enveloppe quand le timbre est déplacé. L'attaque et le grain restent. */
void VoiceResynth::addCrispConsonants (const Frame& fr, int64_t j) noexcept
{
    const float v = clamp01 ((fr.voicing - 0.35f) / 0.6f), u = crisp * (1.0f - v * v * (3.0f - 2.0f * v));      // jamais dans une voyelle franche
    if (u <= 0.0f) return;
    const int64_t base = j * hop - hop;
    std::fill (crispBuf.begin(), crispBuf.end(), 0.0f);
    for (int i = 0; i < 2 * hop; ++i) crispBuf[(size_t) i] = inputAt (base + i) * noiseWin[(size_t) i];
    noiseFft.forward (crispBuf.data(), crispSpec.data());
    const float alpha = std::max (0.25f, std::min (4.0f, voices[0].formantRatio));
    const float perBin = (float) (half - 1) / (float) (halfN - 1);
    const auto envAt = [&fr, this] (float p) -> float
    {
        if (p >= (float) (half - 1)) return fr.logEnv[(size_t) half - 1] - 2.0f * (p - (float) (half - 1)) / (float) half;
        const int i = (int) p;
        const float t = p - (float) i;
        return fr.logEnv[(size_t) i] * (1 - t) + fr.logEnv[(size_t) i + 1] * t;
    };
    for (int k = 0; k < halfN; ++k)
    {
        const float x = crispCross[(size_t) k] * u;
        if (x <= 0.0f) continue;
        const float p = (float) k * perBin;
        // au-delà de +24 dB on remonterait surtout le souffle du micro : le bruit du moteur complète ce qui manque
        const float want = alpha == 1.0f ? 0.0f : envAt (p / alpha) - envAt (p), tilt = std::min (5.5f, want);
        noiseSpec[(size_t) k] = noiseSpec[(size_t) k] * std::sqrt (std::max (0.0f, 1.0f - x * x * std::exp (tilt - want)))
                              + crispSpec[(size_t) k] * (x * std::exp (0.5f * tilt));
    }
}

void VoiceResynth::emitNoise (int64_t j) noexcept
{
    Frame& fr = frameAt (j);
    if (fr.index != j) return;
    if (! fr.synthReady) prepareSynth (fr);
    for (int i = 0; i < Nn; ++i) noiseBuf[(size_t) i] = rng.bi() * 1.7320508f;     // variance 1
    noiseFft.forward (noiseBuf.data(), noiseSpec.data());
    const float g = noiseGain;
    for (int k = 0; k < halfN; ++k) noiseSpec[(size_t) k] *= fr.noiseMag[(size_t) k] * g;
    if (crisp > 0.0f) addCrispConsonants (fr, j);
    noiseFft.inverse (noiseSpec.data(), noiseBuf.data());
    const int64_t base = j * hop - hop;
    const int i0 = (int) std::max<int64_t> (0, synthStart - base);
    for (int i = i0; i < 2 * hop; ++i)
        noiseOla[(size_t) ((base + i) & olaMask)] += noiseBuf[(size_t) i] * noiseWin[(size_t) i];
}

//==============================================================================
void VoiceResynth::process (const float* in, float* out, int n) noexcept
{
    // Par petits morceaux : l'anneau des images analysées est court (quelques dizaines de ms). Un gros
    // bloc (certains pilotes envoient 2048 ou 4096 échantillons) l'écraserait avant la synthèse.
    while (n > 0)
    {
        const int m = std::min (n, kMaxChunk);
        processChunk (in, out, m);
        in += m; out += m; n -= m;
    }
}

void VoiceResynth::processChunk (const float* in, float* out, int n) noexcept
{
    // 1) entrée (+ signal décimé pour la hauteur)
    for (int i = 0; i < n; ++i)
    {
        const float x = in[i];
        inRing[(size_t) (inCount & inMask)] = x;
        ++inCount;
        const float y = decB.process (decA.process (x));
        if (++decPhase >= dec)
        {
            decPhase = 0;
            decRing[(size_t) (decCount & decMask)] = y;
            ++decCount;
        }
    }

    // 2) analyse de toutes les images dont on a la fenêtre complète
    while ((analysed + 1) * hop + look <= inCount - 1)
    {
        ++analysed;
        analyseFrame (frameAt (analysed), analysed);
    }

    // 3) synthèse du bloc
    const int64_t s0 = outCount - delay, s1 = s0 + n;
    synthStart = s0;

    while (nextNoiseHop * hop - hop < s1)
    {
        if (nextNoiseHop >= 0 && nextNoiseHop + 1 <= analysed) emitNoise (nextNoiseHop);
        ++nextNoiseHop;
    }

    for (int v = 0; v < numVoices; ++v)
    {
        const float gv = voices[v].gain;
        const double dv = std::max (0.0, (double) voices[v].delayMs * 0.001 * fs);
        while (nextPulse[v] < (double) (s1 + preRing))
        {
            const double t = std::max (0.0, nextPulse[v]);
            const double ta = t - dv;                       // instant d'analyse (voix retardée)
            if (ta < 0) { nextPulse[v] = t + hop * 0.5; continue; }
            const int64_t k = (int64_t) std::floor (ta / hop);
            if (k + 2 > analysed) break;                    // (ne devrait pas arriver : retard suffisant)
            if (analysed - k >= (int64_t) frames.size() - 2) { nextPulse[v] = t + hop * 0.5; continue; }   // trop ancien
            Frame& f1 = frameAt (k);
            Frame& f2 = frameAt (k + 1);
            if (f1.index != k || f2.index != k + 1) { nextPulse[v] = t + hop * 0.5; continue; }
            if (! f1.synthReady) prepareSynth (f1);
            if (! f2.synthReady) prepareSynth (f2);
            const float a = (float) (ta / hop - (double) k);
            float f0 = 0.0f;
            if (f1.mappedF0 > 0 && f2.mappedF0 > 0) f0 = f1.mappedF0 * (1 - a) + f2.mappedF0 * a;
            else f0 = std::max (f1.mappedF0, f2.mappedF0);
            const float vo = f1.voicing * (1 - a) + f2.voicing * a;
            if (f0 <= 0.0f || vo < 0.02f)
            {
                nextPulse[v] = t + hop * 0.5;               // pas de voix : on attend
                continue;
            }
            f0 *= voices[v].pitchRatio;
            f0 = std::max (30.0f, std::min (f0, (float) (fs * 0.45)));
            float T0 = (float) fs / f0;
            {
                // La période qui commence ici doit suivre la hauteur du MILIEU de la période, pas de son
                // début (sinon la mélodie arrive une demi-période en retard : 2 à 6 ms selon la voix).
                // (si le milieu n'est pas encore analysé, on prend la hauteur la plus récente disponible :
                //  le passage est continu, pas de saut entre « corrigé » et « pas corrigé »)
                const double tm = std::min (ta + 0.5 * T0, (double) ((analysed - 1) * hop) - 1.0e-3);
                const int64_t km = (int64_t) std::floor (tm / hop);
                if (km + 2 <= analysed)        // (km+2 : la médiane de km+1 doit être disponible)
                {
                    Frame& g1 = frameAt (km);
                    Frame& g2 = frameAt (km + 1);
                    if (g1.index == km && ! g1.synthReady) prepareSynth (g1);
                    if (g2.index == km + 1 && ! g2.synthReady) prepareSynth (g2);
                    if (g1.index == km && g2.index == km + 1 && g1.mappedF0 > 0 && g2.mappedF0 > 0)
                    {
                        const float am = (float) (tm / hop - (double) km);
                        const float fm = (g1.mappedF0 * (1 - am) + g2.mappedF0 * am) * voices[v].pitchRatio;
                        if (fm > 0.5f * f0 && fm < 2.0f * f0) T0 = (float) fs / std::max (30.0f, std::min (fm, (float) (fs * 0.45)));
                    }
                }
            }
            float amp = std::sqrt (T0) * gv * 0.89f;              // -1 dB : biais connu de l'enveloppe (CheapTrick)
            if (rough > 0.0f)
            {
                T0  *= 1.0f + rough * 0.02f * rng.bi();             // jitter : jusqu'à ±2 % par période
                amp *= 1.0f + rough * 0.35f * rng.bi();             // shimmer : jusqu'à ±35 % de force
            }
            emitPulse (t, ta, v, amp);
            if (v == 0) pulseHist[(size_t) (pulseWrite++ % kPulseHist)] = t;
            nextPulse[v] = t + T0;
        }
    }

    // 4) sortie. Le souffle des voyelles est modulé au rythme des impulsions (comme le vrai souffle,
    //    qui passe surtout quand les cordes vocales s'ouvrent) : il se fond dans la voix au lieu de
    //    faire un « chhh » séparé.
    for (int i = 0; i < n; ++i)
    {
        const int64_t s = s0 + i;
        const size_t idx = (size_t) (s & olaMask);
        float g = 1.0f;
        while (pulseRead + 1 < pulseWrite && pulseHist[(size_t) ((pulseRead + 1) % kPulseHist)] <= (double) s) ++pulseRead;
        if (pulseRead + 1 < pulseWrite && pulseWrite - pulseRead < kPulseHist)
        {
            const double p0 = pulseHist[(size_t) (pulseRead % kPulseHist)], p1 = pulseHist[(size_t) ((pulseRead + 1) % kPulseHist)];
            const double T = p1 - p0;
            if (p0 <= (double) s && T > 0 && T < fs / 50.0)
            {
                const Frame& fr = frameAt (std::max<int64_t> (0, s / hop));
                const float m = 0.8f * (fr.index == s / hop ? fr.voicing : 0.0f) * (1.0f - breath);
                const float ph = (float) (((double) s - p0) / T);
                g = (1.0f + m * std::cos (2.0f * (float) M_PI * ph)) / std::sqrt (1.0f + 0.5f * m * m);
            }
        }
        float y = s < 0 ? 0.0f : perOla[idx] + noiseOla[idx] * g;
        if (dryUnvoiced > 0.0f && s >= 0)
        {
            // consonnes : on peut repasser la voix d'origine (même instant), en fondu selon le voisement
            const int64_t k = s / hop;
            const Frame& f1 = frameAt (k);
            const Frame& f2 = frameAt (k + 1);
            if (f1.index == k && f2.index == k + 1)
            {
                const float a = (float) (s - k * hop) / (float) hop;
                const float vo = clamp01 ((f1.voicing * (1 - a) + f2.voicing * a) * 1.5f);
                const float u = dryUnvoiced * (1.0f - crisp) * (1.0f - vo * vo * (3.0f - 2.0f * vo));
                y += (inputAt (s) - y) * u;
            }
        }
        out[i] = y;
        perOla[idx] = 0.0f;
        noiseOla[idx] = 0.0f;
    }
    outCount += n;
}
} // namespace vdsp
