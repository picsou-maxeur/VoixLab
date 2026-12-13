#pragma once

// Briques DSP plus avancées : détection de hauteur (YIN), pitch shift qui garde
// le timbre (PSOLA, avec décalage des formants), vocodeur à bandes, oscillateurs.

#include "DSP.h"

namespace vdsp
{
//==============================================================================
/**
    Détecteur de hauteur temps réel (algorithme YIN) sur un signal sous-échantillonné (~16 kHz).
    - analyse toutes les ~3 ms sur les échantillons les plus récents ;
    - préfère la continuité avec la mesure précédente (évite les sauts d'octave) ;
    - médiane des 3 dernières mesures (supprime les valeurs aberrantes isolées) ;
    - hystérésis voisé / non voisé : pas de clignotement sur les fins de mots.
*/
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dec = std::max (1, (int) std::lround (sampleRate / 16000.0));
        fsd = sampleRate / dec;
        W = (int) (fsd * 0.018);
        tauMin = std::max (2, (int) (fsd / 1000.0));
        tauMax = (int) (fsd / 65.0);
        frameSize = W + tauMax + 2;
        ringSize = 1;
        while (ringSize < frameSize * 2) ringSize <<= 1;
        ring.assign ((size_t) ringSize, 0.0f);
        frame.assign ((size_t) frameSize, 0.0f);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        hop = std::max (8, (int) (fsd * 0.003));
        const double aa = std::min (fsd * 0.4, sampleRate * 0.45);
        antiAlias1.setLowPass (fs, aa, 0.54);
        antiAlias2.setLowPass (fs, aa, 1.31);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        antiAlias1.reset(); antiAlias2.reset();
        writePos = 0; filled = 0; decCount = 0; hopCount = 0;
        voiced = false; voicedRun = 0; unvoicedRun = 0; disagree = 0;
        period = (float) (fs / 150.0); lastTau = 0.0f; histCount = 0; conf = 0.0f;
    }

    void push (float x) noexcept
    {
        const float y = antiAlias2.process (antiAlias1.process (x));
        if (++decCount < dec) return;
        decCount = 0;

        ring[(size_t) writePos] = y;
        writePos = (writePos + 1) & (ringSize - 1);
        if (filled < frameSize) ++filled;

        if (++hopCount >= hop)
        {
            hopCount = 0;
            if (filled >= frameSize)
                analyse();
        }
    }

    bool isVoiced() const noexcept        { return voiced; }
    /** Période en échantillons (à la fréquence d'origine). */
    float getPeriod() const noexcept      { return period; }
    float getFrequency() const noexcept   { return (float) fs / period; }
    /** 0 … 1 : netteté de la périodicité de la dernière analyse. */
    float getConfidence() const noexcept  { return conf; }

private:
    void analyse() noexcept
    {
        for (int j = 0; j < frameSize; ++j)
            frame[(size_t) j] = ring[(size_t) ((writePos - frameSize + j + ringSize) & (ringSize - 1))];

        // Fenêtre la plus récente : a[0 … W), comparée à a[-tau …]
        const float* a = frame.data() + (frameSize - W);

        double energy = 0;
        for (int j = 0; j < W; ++j) energy += a[j] * a[j];

        bool frameVoiced = false;
        float tauEst = 0.0f, value = 1.0f;

        if (energy / W >= 1.0e-6)
        {
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                float s = 0;
                const float* b = a - tau;
                for (int j = 0; j < W; ++j)
                {
                    const float d = a[j] - b[j];
                    s += d * d;
                }
                diff[(size_t) tau] = s;
            }

            // Normalisation cumulative (YIN)
            diff[0] = 1.0f;
            float running = 0;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                running += diff[(size_t) tau];
                diff[(size_t) tau] = running > 0 ? diff[(size_t) tau] * (float) tau / running : 1.0f;
            }

            // 1) premier creux sous le seuil
            int best = -1;
            for (int tau = tauMin; tau < tauMax; ++tau)
            {
                if (diff[(size_t) tau] < 0.12f)
                {
                    while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                    best = tau;
                    break;
                }
            }

            // 2) sinon, minimum global (voix rauque ou un peu bruitée)
            if (best < 0)
            {
                float mn = 1.0f; int mi = -1;
                for (int tau = tauMin; tau < tauMax; ++tau)
                    if (diff[(size_t) tau] < mn) { mn = diff[(size_t) tau]; mi = tau; }
                if (mi >= 0 && mn < 0.3f) best = mi;
            }

            // 3) continuité : si la mesure saute loin de la précédente alors qu'un creux
            //    presque aussi bon existe près de l'ancienne période, on garde l'ancienne
            //    (sauf si le saut se confirme sur plusieurs analyses : vrai changement de note).
            if (best >= 0 && voiced && lastTau > 0.0f)
            {
                const int lo = std::max (tauMin, (int) (lastTau * 0.88f));
                const int hi = std::min (tauMax - 1, (int) (lastTau * 1.12f) + 1);
                if (best < lo || best > hi)
                {
                    int ci = -1; float cv = 1.0f;
                    for (int tau = lo; tau <= hi; ++tau)
                        if (diff[(size_t) tau] < cv) { cv = diff[(size_t) tau]; ci = tau; }
                    if (ci >= 0 && cv < 0.3f && cv <= diff[(size_t) best] + 0.1f && disagree < 4)
                    {
                        best = ci;
                        ++disagree;
                    }
                    else disagree = 0;
                }
                else disagree = 0;
            }

            if (best >= 0)
            {
                float t = (float) best;
                if (best > 1 && best < tauMax)
                {
                    const float s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
                    const float den = s0 - 2.0f * s1 + s2;
                    if (std::abs (den) > 1.0e-9f)
                        t += std::min (0.5f, std::max (-0.5f, 0.5f * (s0 - s2) / den));
                }
                tauEst = t;
                value = diff[(size_t) best];
                frameVoiced = true;
            }
        }

        if (frameVoiced)
        {
            const float p = tauEst * (float) dec;
            if (histCount > 0 && std::abs (p / hist[(histCount - 1) % 3] - 1.0f) > 0.25f)
                histCount = 0;                       // vrai saut : on repart de zéro
            hist[histCount % 3] = p;
            ++histCount;

            float med = p;
            if (histCount >= 3)
            {
                const float h0 = hist[0], h1 = hist[1], h2 = hist[2];
                med = std::max (std::min (h0, h1), std::min (std::max (h0, h1), h2));
            }

            ++voicedRun;
            unvoicedRun = 0;
            if (voiced || voicedRun >= 2)
            {
                voiced = true;
                period = med;
                lastTau = med / (float) dec;
            }
            conf = 1.0f - value;
        }
        else
        {
            ++unvoicedRun;
            voicedRun = 0;
            if (unvoicedRun >= 4)
            {
                voiced = false;
                histCount = 0;
                lastTau = 0.0f;
                disagree = 0;
            }
            conf = 0.0f;
        }
    }

    double fs = 48000, fsd = 16000;
    int dec = 3, W = 288, tauMin = 16, tauMax = 246, frameSize = 536, ringSize = 2048, hop = 48;
    std::vector<float> ring, frame, diff;
    Biquad antiAlias1, antiAlias2;
    int writePos = 0, filled = 0, decCount = 0, hopCount = 0;
    bool voiced = false;
    int voicedRun = 0, unvoicedRun = 0, disagree = 0, histCount = 0;
    float period = 320.0f, lastTau = 0.0f, conf = 0.0f;
    float hist[3] {};
};

//==============================================================================
/** Lisse la période détectée échantillon par échantillon (saute directement si le changement est net). */
struct PeriodSmoother
{
    float value = 320.0f, coef = 0.005f;
    bool active = false;

    void prepare (double fs)
    {
        coef = 1.0f - std::exp (-1.0f / (float) (fs * 0.004));
        value = (float) (fs / 150.0);
        active = false;
    }

    void reset() noexcept { active = false; }

    float process (float p, bool voiced) noexcept
    {
        if (! voiced) { active = false; return value; }
        if (! active || p > value * 1.057f || p < value * 0.946f) value = p;   // > 1 demi-ton : saut direct
        else value += (p - value) * coef;
        active = true;
        return value;
    }
};

//==============================================================================
/**
    Pitch shift « PSOLA » : découpe la voix en grains d'une période et les recolle plus
    serrés (aigu) ou plus espacés (grave). Le timbre (formants) est conservé, et peut être
    décalé indépendamment en rééchantillonnant les grains (formant > 1 = voix plus « fine »).

    Les grains sont centrés sur les impulsions de la voix (pics d'énergie de chaque période),
    ce qui évite le son « dédoublé / phasé » d'un découpage au hasard.
    Latence : ~29 ms (formants fixes) à ~34 ms (formants jusqu'à 0,75).
*/
class PsolaShifter
{
public:
    void prepare (double sampleRate, float minFormant = 1.0f)
    {
        fs = sampleRate;
        maxT = (float) (sampleRate / 70.0);
        minF = std::min (1.0f, std::max (0.5f, minFormant));
        envCoef = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.0003));
        gd = (int) std::lround (2.0 * sampleRate * 0.0003);     // retard du suivi d'énergie (2 pôles)
        G = (int) std::ceil (maxT / minF) + 4;
        D = maxT + (float) (2 * gd) + 16.0f;
        latency = (int) D + G + 2;
        dryDelay = latency + (int) (sampleRate / 300.0);       // + une demi-période typique

        inSize = 1;
        while (inSize < (dryDelay + (int) (4.0f * maxT) + 64) * 2) inSize <<= 1;
        olaSize = 1;
        while (olaSize < G * 4 + 16) olaSize <<= 1;
        input.assign ((size_t) inSize, 0.0f);
        energy.assign ((size_t) inSize, 0.0f);
        ola.assign ((size_t) olaSize, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (input.begin(), input.end(), 0.0f);
        std::fill (energy.begin(), energy.end(), 0.0f);
        std::fill (ola.begin(), ola.end(), 0.0f);
        n = 0; nextSynth = 0.0; mark = 0.0;
        markValid = false; markVoiced = false;
        env1 = env2 = 0.0f;
    }

    /** Latence en échantillons. */
    int getLatency() const noexcept { return latency; }
    /** Nombre d'échantillons à fournir après un reset avant que la sortie (et la voix sèche retardée) soit pleine. */
    int getWarmup() const noexcept { return dryDelay + G; }

    /**
        inPeriod  : période détectée de la voix (échantillons) ;
        outPeriod : période voulue en sortie (= inPeriod / rapport de hauteur) ;
        formant   : facteur de formants (1 = timbre inchangé) ;
        voiced    : la voix est-elle voisée (sinon grains réguliers, sans recalage).
    */
    float process (float x, float inPeriod, float outPeriod, float formant, bool voiced) noexcept
    {
        const size_t wi = (size_t) (n & (inSize - 1));
        input[wi] = x;
        env1 += (x * x - env1) * envCoef;
        env2 += (env1 - env2) * envCoef;
        energy[wi] = env2;

        const float T  = std::min (std::max (inPeriod, 32.0f), maxT);
        const float To = std::min (std::max (std::max (outPeriod, T * 0.5f), 16.0f), T * 2.0f);
        formant = std::min (std::max (formant, minF), 2.0f);

        while (nextSynth <= (double) n)
        {
            const int64_t ts = (int64_t) std::floor (nextSynth);
            updateMark ((double) ts - (double) D, T, voiced);
            addGrain (ts, mark, T, formant, T / To);
            nextSynth += (double) To;
        }

        const size_t outIdx = (size_t) ((n - G - 2) & (olaSize - 1));
        const float y = ola[outIdx];
        ola[outIdx] = 0.0f;
        ++n;
        return y;
    }

    /** Entrée brute retardée pour être alignée sur la sortie (à appeler après process()). */
    float getDryDelayed() const noexcept { return input[(size_t) ((n - 1 - dryDelay) & (inSize - 1))]; }

private:
    void updateMark (double target, float T, bool voiced) noexcept
    {
        if (! markValid || voiced != markVoiced || mark > target || target - mark > 2.5 * T)
        {
            mark = voiced ? findPeak (target - T, target, false, 0.0) : std::floor (target);
            markValid = true;
            markVoiced = voiced;
            return;
        }

        const double win = voiced ? 0.25 * T : 0.0;
        for (int guard = 0; guard < 16; ++guard)
        {
            const double pred = mark + T;
            if (pred - win > target) break;
            double next = voiced ? findPeak (pred - win, pred + win, true, pred) : pred;
            if (next > target) break;
            if (next < mark + 0.5 * T) next = pred;      // sécurité : toujours avancer
            mark = next;
        }
    }

    /** Position du maximum d'énergie entre a et b (léger bonus de proximité autour de centre). */
    double findPeak (double a, double b, bool useCentre, double centre) const noexcept
    {
        const int64_t i0 = (int64_t) std::ceil (a), i1 = (int64_t) std::floor (b);
        const float halfW = (float) std::max (1.0, (b - a) * 0.5);
        double best = a;
        float bv = -1.0f;
        for (int64_t i = i0; i <= i1; ++i)
        {
            float v = energy[(size_t) ((i + gd) & (inSize - 1))];
            if (useCentre)
            {
                const float d = (float) ((double) i - centre) / halfW;
                v *= 1.0f - 0.3f * d * d;
            }
            if (v > bv) { bv = v; best = (double) i; }
        }
        return best;
    }

    void addGrain (int64_t ts, double am, float T, float formant, float ratio) noexcept
    {
        const float half = std::min (T / formant, (float) G - 2.0f);
        const int h = (int) half;
        const float invHalf = 1.0f / half;
        const float gain = std::min (std::max (formant / ratio, 0.25f), 4.0f);

        for (int k = -h; k <= h; ++k)
        {
            const float w = 0.5f * (1.0f + std::cos (kPi * (float) k * invHalf));
            const double src = am + (double) k * formant;
            const int64_t i0 = (int64_t) std::floor (src);
            const float frac = (float) (src - (double) i0);
            const float a = input[(size_t) (i0 & (inSize - 1))];
            const float b = input[(size_t) ((i0 + 1) & (inSize - 1))];
            ola[(size_t) ((ts + k) & (olaSize - 1))] += (a + (b - a) * frac) * w * gain;
        }
    }

    double fs = 48000;
    float maxT = 686, D = 720, minF = 1.0f, envCoef = 0.07f, env1 = 0, env2 = 0;
    int G = 690, gd = 29, latency = 1412, dryDelay = 1572, inSize = 8192, olaSize = 4096;
    std::vector<float> input, energy, ola;
    int64_t n = 0;
    double nextSynth = 0, mark = 0;
    bool markValid = false, markVoiced = false;
};

//==============================================================================
/**
    Sur-échantillonnage ×4 pour les saturations : la distorsion crée des harmoniques au-delà de
    la fréquence de Nyquist qui, sans précaution, se « replient » en sifflements parasites dans
    l'aigu. On sature à 4× la fréquence puis on refiltre (FIR polyphase 96 points, fenêtre de
    Kaiser, ~60 dB de réjection). Latence : ~12 échantillons (0,25 ms à 48 kHz).
*/
class Oversampler4x
{
public:
    Oversampler4x() { design(); reset(); }

    void reset() noexcept
    {
        std::fill (std::begin (upHist), std::end (upHist), 0.0f);
        std::fill (std::begin (downHist), std::end (downHist), 0.0f);
        upPos = downPos = 0;
    }

    template <typename Shaper>
    float process (float x, Shaper&& shaper) noexcept
    {
        // historique au taux de base (doublé pour lire sans modulo)
        upPos = (upPos == 0 ? kPhaseTaps : upPos) - 1;
        upHist[upPos] = upHist[upPos + kPhaseTaps] = x;

        for (int phase = 0; phase < kFactor; ++phase)
        {
            // interpolation polyphase : sous-filtre « phase » sur les échantillons récents
            float u = 0.0f;
            const float* hp = poly[phase];
            const float* xp = upHist + upPos;
            for (int k = 0; k < kPhaseTaps; ++k) u += hp[k] * xp[k];

            const float v = shaper (u * (float) kFactor);

            downPos = (downPos == 0 ? kTaps : downPos) - 1;
            downHist[downPos] = downHist[downPos + kTaps] = v;
        }

        // décimation : filtre passe-bas puis on garde 1 échantillon sur 4
        float y = 0.0f;
        const float* dp = downHist + downPos;
        for (int k = 0; k < kTaps; ++k) y += taps[k] * dp[k];
        return y;
    }

private:
    static constexpr int kFactor = 4, kTaps = 96, kPhaseTaps = kTaps / kFactor;

    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 30; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
        return sum;
    }

    void design()
    {
        const double fc = 0.5 / kFactor;                 // coupure à la moitié du taux de base
        const double beta = 5.65;                        // ~60 dB
        const double M = kTaps - 1;
        double sum = 0;
        for (int n = 0; n < kTaps; ++n)
        {
            const double t = n - M / 2.0;
            const double sinc = t == 0.0 ? 2.0 * fc : std::sin (2.0 * kPi * fc * t) / (kPi * t);
            const double r = 2.0 * n / M - 1.0;
            const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            taps[n] = (float) (sinc * w);
            sum += taps[n];
        }
        for (auto& t : taps) t = (float) (t / sum);
        for (int phase = 0; phase < kFactor; ++phase)
            for (int k = 0; k < kPhaseTaps; ++k)
                poly[phase][k] = taps[k * kFactor + phase];
    }

    float taps[kTaps] {};
    float poly[kFactor][kPhaseTaps] {};
    float upHist[2 * kPhaseTaps] {};
    float downHist[2 * kTaps] {};
    int upPos = 0, downPos = 0;
};

//==============================================================================
/** Compresseur simple (détection RMS courte), avec compensation automatique optionnelle. */
struct Compressor
{
    float env = 0, gainDb = 0, pIn = 0, pOut = 0, envCoef = 0.004f, attCoef = 0.005f, relCoef = 0.0002f, avgCoef = 0.00002f;

    void prepare (double fs)
    {
        envCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.005));
        attCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.004));
        relCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.12));
        avgCoef = 1.0f - std::exp (-1.0f / (float) (fs * 1.5));
        reset();
    }

    void reset() noexcept { env = 0; gainDb = 0; pIn = pOut = 0; }

    float process (float x, float thresholdDb, float ratio) noexcept
    {
        env += (x * x - env) * envCoef;
        const float level = 10.0f * std::log10 (env + 1.0e-12f);
        const float over = level - thresholdDb;
        const float want = over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f;
        gainDb += (want - gainDb) * (want < gainDb ? attCoef : relCoef);
        const float y = x * dbToGain (gainDb);
        if (level > -50.0f)                       // énergie moyenne avant / après, seulement quand tu parles
        {
            pIn  += (x * x - pIn)  * avgCoef;
            pOut += (y * y - pOut) * avgCoef;
        }
        return y;
    }

    /** Gain qui compense la compression : le volume global reste celui de ta voix. */
    float getAutoMakeup() const noexcept
    {
        return pOut > 1.0e-9f ? std::min (8.0f, std::max (1.0f, std::sqrt (pIn / pOut))) : 1.0f;
    }
};

//==============================================================================
/**
    Coupure du souffle AUTOMATIQUE : mesure le bruit de fond de la pièce (niveau le plus bas
    entendu ces dernières secondes) et baisse le son quand on reste à ce niveau, c'est-à-dire
    quand tu ne parles pas. Marche quel que soit le réglage de ton micro.
*/
struct AutoGate
{
    float env = 0, noiseFloor = 1.0e-3f, gain = 1.0f;
    float envCoef = 0.1f, floorDown = 0.001f, floorUp = 0.00001f, openCoef = 0.01f, closeCoef = 0.001f;
    int hold = 0, holdLen = 4000;

    void prepare (double fs)
    {
        envCoef   = 1.0f - std::exp (-1.0f / (float) (fs * 0.005));
        floorDown = 1.0f - std::exp (-1.0f / (float) (fs * 0.3));    // le bruit de fond baisse vite…
        floorUp   = 1.0f - std::exp (-1.0f / (float) (fs * 6.0));    // …et remonte lentement (pas pendant la parole)
        openCoef  = 1.0f - std::exp (-1.0f / (float) (fs * 0.002));
        closeCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.12));
        holdLen   = (int) (fs * 0.12);
        reset();
    }

    void reset() noexcept { env = 0; noiseFloor = 1.0e-3f; gain = 1.0f; hold = 0; }

    /** rangeDb : atténuation maximale quand tu ne parles pas (0 = coupure désactivée). */
    float process (float x, float rangeDb) noexcept
    {
        env += (std::abs (x) - env) * envCoef;
        noiseFloor += (env - noiseFloor) * (env < noiseFloor ? floorDown : floorUp);
        noiseFloor = std::max (noiseFloor, 1.0e-6f);

        const bool voice = env > noiseFloor * 3.2f + 2.0e-5f;     // ~10 dB au-dessus du bruit de fond
        if (voice) hold = holdLen; else if (hold > 0) --hold;
        const float target = (voice || hold > 0) ? 1.0f : dbToGain (-rangeDb);
        gain += (target - gain) * (target > gain ? openCoef : closeCoef);
        return x * gain;
    }
};

//==============================================================================
/** Coupure du bruit (expandeur) : baisse le son quand tu ne parles pas. */
struct NoiseGate
{
    EnvelopeFollower env;
    float gain = 1.0f, openCoef = 0.01f, closeCoef = 0.001f;
    bool open = false;

    void prepare (double fs)
    {
        env.prepare (fs, 1.0f, 120.0f);
        openCoef  = 1.0f - std::exp (-1.0f / (float) (fs * 0.003));
        closeCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.08));
        reset();
    }

    void reset() noexcept { env.reset(); gain = 1.0f; open = false; }

    /** threshold : seuil d'ouverture (linéaire) ; floorGain : gain quand c'est fermé. */
    float process (float x, float threshold, float floorGain) noexcept
    {
        const float e = env.process (x);
        if (open) { if (e < threshold * 0.6f) open = false; }
        else if (e > threshold) open = true;
        gain += ((open ? 1.0f : floorGain) - gain) * (open ? openCoef : closeCoef);
        return x * gain;
    }
};

//==============================================================================
/** Oscillateur dent de scie anti-repliement (PolyBLEP). */
struct SawOsc
{
    float phase = 0, inc = 0;
    void setFrequency (double fs, float f) noexcept { inc = (float) (f / fs); }
    void reset (float p = 0) noexcept               { phase = p; }

    float next() noexcept
    {
        const float t = phase;
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        return 2.0f * t - 1.0f - polyBlep (t, inc);
    }

    static float polyBlep (float t, float dt) noexcept
    {
        if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
};

//==============================================================================
/** Vocodeur à bandes : l'enveloppe spectrale de la voix « sculpte » un autre son (porteuse). */
class Vocoder
{
public:
    static constexpr int maxBands = 24;

    void prepare (double sampleRate, int bands, float fLow, float fHigh, float q)
    {
        fs = sampleRate;
        configure (bands, fLow, fHigh, q);
        setRelease (30.0f);
        reset();
    }

    /** Change les filtres sans remettre l'état à zéro (utilisable pendant le traitement). */
    void configure (int bands, float fLow, float fHigh, float q)
    {
        numBands = std::min (bands, maxBands);
        // à basse fréquence d'échantillonnage (casque Bluetooth à 16 kHz…), les bandes restent sous Nyquist
        // au lieu de s'empiler toutes à la même fréquence (ce qui faisait exploser le niveau)
        fHigh = std::min (fHigh, (float) (fs * 0.42));
        fLow  = std::min (fLow, fHigh * 0.25f);
        for (int b = 0; b < numBands; ++b)
        {
            const float fc = fLow * std::pow (fHigh / fLow, (float) b / (float) (numBands - 1));
            // même largeur de bande en Hz quelle que soit la fréquence d'échantillonnage
            // (compense le resserrement des filtres numériques près de Nyquist)
            const double w0 = 2.0 * 3.14159265358979323846 * std::min ((double) fc, fs * 0.45) / fs;
            const double bwOct = 2.0 / std::log (2.0) * std::asinh (1.0 / (2.0 * q));
            const double alpha = std::sin (w0) * std::sinh (std::log (2.0) / 2.0 * bwOct * w0 / std::sin (w0));
            const double qEff = std::sin (w0) / (2.0 * alpha);
            for (int s = 0; s < 2; ++s)
            {
                ana[b][s].setBandPass (fs, fc, qEff);
                car[b][s].setBandPass (fs, fc, qEff);
            }
            gains[b] = std::sqrt (fc / 500.0f);   // compense les bandes aiguës plus étroites en énergie
        }
    }

    void setRelease (float ms)
    {
        for (int b = 0; b < numBands; ++b)
            env[b].setTimes (fs, 3.0f, ms);
    }

    void reset()
    {
        for (int b = 0; b < maxBands; ++b)
        {
            ana[b][0].reset(); ana[b][1].reset();
            car[b][0].reset(); car[b][1].reset();
            env[b].reset();
        }
    }

    float process (float voice, float carrier) noexcept
    {
        float out = 0;
        for (int b = 0; b < numBands; ++b)
        {
            const float a = ana[b][1].process (ana[b][0].process (voice));
            const float e = env[b].process (a);
            const float c = car[b][1].process (car[b][0].process (carrier));
            out += c * e * gains[b];
        }
        return out;
    }

private:
    double fs = 48000;
    int numBands = 16;
    Biquad ana[maxBands][2], car[maxBands][2];
    EnvelopeFollower env[maxBands];
    float gains[maxBands] {};
};

//==============================================================================
/** Petit synthé de bips / carillon (sinus avec décroissance). */
struct ToneBurst
{
    float phase = 0, inc = 0, amp = 0, decay = 0.9999f;
    int remaining = 0;

    void trigger (double fs, float freq, float seconds, float level, bool exponential = false)
    {
        inc = (float) (freq / fs);
        remaining = (int) (fs * seconds);
        amp = level;
        decay = exponential ? std::exp (-4.0f / (float) (fs * seconds)) : 1.0f;
        phase = 0;
    }

    float next() noexcept
    {
        if (remaining <= 0) return 0.0f;
        --remaining;
        phase += inc; if (phase >= 1.0f) phase -= 1.0f;
        const float y = std::sin (kTwoPi * phase) * amp;
        amp *= decay;
        // petit fondu de fin pour éviter le clic
        return remaining < 64 ? y * (float) remaining / 64.0f : y;
    }

    bool isActive() const noexcept { return remaining > 0; }
};

//==============================================================================
/**
    Petit espace (boîte, placard, salle de bain carrelée) : 8 lignes à retard très courtes, de
    longueurs sans rapport simple entre elles, mélangées par une matrice de Householder, avec
    amortissement des aigus dans la boucle et deux diffuseurs passe-tout à l'entrée.
    v1.11 : remplace les filtres en peigne (2 ou 3 lignes réinjectées) qui « sonnaient » comme un
    tuyau métallique : une seule série d'harmoniques qui résonne longtemps.
*/
class SmallSpace
{
public:
    void prepare (double sampleRate, float maxSizeMs)
    {
        fs = sampleRate;
        for (auto& l : lines) l.prepare ((int) (maxSizeMs * 0.001 * fs) + 8);
        static const float apMs[2] = { 0.61f, 1.37f };
        for (int i = 0; i < 2; ++i)
        {
            apLen[i] = std::max (2.0f, (float) (apMs[i] * 0.001 * fs));
            ap[i].prepare ((int) apLen[i] + 4);
        }
        glide = 1.0f - std::exp (-1.0f / (float) (fs * 0.02));
        dcCoef = 1.0f - std::exp (-2.0f * 3.14159265f * 60.0f / (float) fs);     // coupe-bas à 60 Hz dans la boucle
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : lines) l.reset();
        for (auto& a : ap) a.reset();
        for (auto& z : lp) z = 0.0f;
        for (auto& z : dc) z = 0.0f;
        first = true;
    }

    /** sizeMs : longueur de la plus longue ligne (≈ dimension du lieu), rt60 en secondes,
        dampHz : au-dessus, les réflexions perdent vite leurs aigus (carton, tissu…). */
    void setShape (float sizeMs, float rt60, float dampHz) noexcept
    {
        static const float ratio[kLines] = { 0.307f, 0.373f, 0.437f, 0.521f, 0.613f, 0.709f, 0.839f, 1.0f };
        for (int i = 0; i < kLines; ++i)
        {
            target[i] = std::max (2.0f, sizeMs * 0.001f * (float) fs * ratio[i]);
            if (first) len[i] = target[i];
            // gain de boucle pour une décroissance de 60 dB en rt60 secondes
            gain[i] = std::pow (10.0f, -3.0f * target[i] / ((float) fs * std::max (0.01f, rt60)));
        }
        first = false;
        damp = 1.0f - std::exp (-2.0f * 3.14159265f * std::min (dampHz, (float) fs * 0.45f) / (float) fs);
    }

    /** Renvoie seulement la partie réverbérée (à mélanger avec le son direct). */
    float process (float x) noexcept
    {
        // diffusion d'entrée : l'impulsion devient un petit « paquet » au lieu d'un clic
        for (int i = 0; i < 2; ++i)
        {
            const float d = ap[i].read (apLen[i]);
            const float v = x + 0.6f * d;
            ap[i].push (v);
            x = d - 0.6f * v;
        }
        float o[kLines], sum = 0.0f;
        for (int i = 0; i < kLines; ++i)
        {
            len[i] += (target[i] - len[i]) * glide;                  // changement de taille sans saut
            float v = lines[i].read (len[i]);
            lp[i] += (v - lp[i]) * damp;
            dc[i] += (lp[i] - dc[i]) * dcCoef;           // le grave ne s'accumule pas (sinon : grondement, continu)
            o[i] = (lp[i] - dc[i]) * gain[i];
            sum += o[i];
        }
        const float h = sum * (2.0f / (float) kLines);
        float out = 0.0f;
        for (int i = 0; i < kLines; ++i)
        {
            const float sign = (i & 1) ? -1.0f : 1.0f;
            lines[i].push (o[i] - h + x * sign * 0.35f);
            out += sign * o[i];
        }
        return out * 0.5f;
    }

private:
    static constexpr int kLines = 8;
    double fs = 48000.0;
    DelayLine lines[kLines], ap[2];
    float len[kLines] {}, target[kLines] {}, lp[kLines] {}, dc[kLines] {}, gain[kLines] {}, apLen[2] { 30.0f, 60.0f };
    float damp = 0.5f, glide = 0.001f, dcCoef = 0.01f;
    bool first = true;
};

//==============================================================================
/**
    Réverbe « studio » : réseau de retards rebouclés (FDN) à 16 lignes, matrice de Hadamard,
    décroissance dépendante de la fréquence, légère modulation des retards (supprime le son
    métallique des réverbes classiques type Freeverb) et diffuseurs en entrée (attaque dense).

    Même interface que juce::Reverb (setSampleRate / reset / setParameters / processMono),
    avec les mêmes réglages et le même équilibre de niveau, pour remplacer l'ancienne sans retoucher les effets.
*/
class StudioReverb
{
public:
    struct Parameters { float roomSize = 0.5f, damping = 0.5f, wetLevel = 0.33f, dryLevel = 0.4f, width = 1.0f, freezeMode = 0.0f; };

    void setSampleRate (double sampleRate)
    {
        fs = sampleRate;
        const double k = fs / 48000.0;
        static const double lineMs[kLines] = { 23.1, 25.9, 28.7, 31.3, 34.1, 36.7, 39.7, 42.3,
                                               44.9, 47.9, 50.3, 53.9, 56.3, 59.3, 62.9, 66.1 };
        for (int i = 0; i < kLines; ++i)
        {
            len[i] = (float) (lineMs[i] * 0.001 * fs);
            lines[i].prepare ((int) (len[i] + 0.002 * fs) + 8);
            modDepth[i] = (float) ((0.0004 + 0.0003 * ((i * 7) % 5) / 4.0) * fs);   // ± 0,4 à 0,7 ms
            const double w = 2.0 * 3.14159265358979323846 * (0.23 + 0.071 * i) / fs;
            rotC[i] = (float) std::cos (w); rotS[i] = (float) std::sin (w);
        }
        static const int apLen[kDiff] = { 211, 157, 509, 373 };           // à 48 kHz
        for (int i = 0; i < kDiff; ++i) diff[i].prepare (std::max (4, (int) std::lround (apLen[i] * k)));
        rampLen = std::max (1, (int) (fs * 0.01));
        reset();
        targetsFromParams();
        snap();
    }

    void reset() noexcept
    {
        for (auto& l : lines) l.reset();
        for (auto& d : diff) d.reset();
        for (int i = 0; i < kLines; ++i)
        {
            lp[i] = 0;
            const double ph = 2.0 * 3.14159265358979323846 * i / kLines;
            oscC[i] = (float) std::cos (ph); oscS[i] = (float) std::sin (ph);
        }
        renorm = 0;
    }

    /** Accepte aussi un juce::Reverb::Parameters (mêmes champs). */
    template <typename P>
    void setParameters (const P& p) noexcept
    {
        params.roomSize = p.roomSize; params.damping = p.damping;
        params.wetLevel = p.wetLevel; params.dryLevel = p.dryLevel; params.width = p.width;
        targetsFromParams();
    }

    void processMono (float* samples, int n) noexcept
    {
        float x[kLines];
        for (int s = 0; s < n; ++s)
        {
            // glissement des réglages (pas de clic quand on bouge un curseur)
            if (rampLeft > 0)
            {
                --rampLeft;
                for (int i = 0; i < kLines; ++i) { gDc[i] += dDc[i]; gNy[i] += dNy[i]; }
                dry += dDry; wet += dWet;
                if (rampLeft == 0) snap();
            }

            const float in = samples[s];

            // diffuseurs en série : une impulsion devient tout de suite un nuage dense
            float d = in * inputGain;
            for (auto& ap : diff) d = ap.process (d, 0.62f);

            // lecture des 8 lignes (retards légèrement modulés) + filtre d'absorption
            float outSum = 0.0f;
            for (int i = 0; i < kLines; ++i)
            {
                // oscillateur sinus par rotation (lisse, pas cher)
                const float c = oscC[i] * rotC[i] - oscS[i] * rotS[i];
                oscS[i] = oscS[i] * rotC[i] + oscC[i] * rotS[i]; oscC[i] = c;
                const float v = lines[i].readHermite (len[i] + modDepth[i] * oscS[i]);
                // un pôle : gain gDc aux graves, gNy à Nyquist (graves qui durent, aigus qui s'éteignent)
                const float a = (gDc[i] - gNy[i]) / (gDc[i] + gNy[i] + 1.0e-9f);
                lp[i] = v * gDc[i] * (1.0f - a) + lp[i] * a;
                x[i] = lp[i];
                outSum += (i & 1) ? -x[i] : x[i];
            }

            // matrice de Hadamard 16x16 (rapide, sans perte d'énergie)
            hadamard (x);
            for (int i = 0; i < kLines; ++i)
                lines[i].push (x[i] + d);

            samples[s] = in * dry + outSum * outGain * wet;

            if (++renorm >= 4096)       // garde les oscillateurs sur le cercle unité
            {
                renorm = 0;
                for (int i = 0; i < kLines; ++i)
                {
                    const float m = 1.0f / std::sqrt (oscC[i] * oscC[i] + oscS[i] * oscS[i]);
                    oscC[i] *= m; oscS[i] *= m;
                }
            }
        }
    }

private:
    static constexpr int kLines = 16, kDiff = 4;

    struct Allpass
    {
        std::vector<float> buf; int pos = 0;
        void prepare (int n) { buf.assign ((size_t) n, 0.0f); pos = 0; }
        void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
        float process (float x, float g) noexcept
        {
            const float b = buf[(size_t) pos];
            const float v = x + g * b;
            buf[(size_t) pos] = v;
            if (++pos >= (int) buf.size()) pos = 0;
            return b - g * v;
        }
    };

    static void hadamard (float* x) noexcept
    {
        for (int h = 1; h < kLines; h <<= 1)
            for (int i = 0; i < kLines; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b; x[j + h] = a - b;
                }
        constexpr float norm = 0.25f;            // 1 / sqrt (16)
        for (int i = 0; i < kLines; ++i) x[i] *= norm;
    }

    void targetsFromParams() noexcept
    {
        // mêmes réglages que juce::Reverb (Freeverb) : rétroaction 0,7…0,98, amortissement 0…0,4
        const double fb   = std::clamp ((double) params.roomSize * 0.28 + 0.7, 0.5, 0.995);
        const double damp = std::clamp ((double) params.damping * 0.4, 0.0, 0.9);
        const double avg  = 0.0311;                                  // longueur moyenne des peignes Freeverb (s)
        const double rtDc = -3.0 * avg / std::log10 (fb);
        const double rtNy = -3.0 * avg / std::log10 (fb * (1.0 - damp) / (1.0 + damp));
        for (int i = 0; i < kLines; ++i)
        {
            const double L = len[i] / fs;
            tDc[i] = (float) std::pow (10.0, -3.0 * L / rtDc);
            tNy[i] = (float) std::pow (10.0, -3.0 * L / rtNy);
        }
        tDry = params.dryLevel * 2.0f;
        tWet = params.wetLevel * 1.5f * (1.0f + params.width);
        rampLeft = rampLen;
        const float inv = 1.0f / (float) rampLen;
        for (int i = 0; i < kLines; ++i) { dDc[i] = (tDc[i] - gDc[i]) * inv; dNy[i] = (tNy[i] - gNy[i]) * inv; }
        dDry = (tDry - dry) * inv; dWet = (tWet - wet) * inv;
    }

    void snap() noexcept
    {
        for (int i = 0; i < kLines; ++i) { gDc[i] = tDc[i]; gNy[i] = tNy[i]; }
        dry = tDry; wet = tWet; rampLeft = 0;
    }

    double fs = 48000.0;
    Parameters params;
    DelayLine lines[kLines];
    Allpass diff[kDiff];
    float len[kLines] {}, modDepth[kLines] {}, rotC[kLines] {}, rotS[kLines] {}, oscC[kLines] {}, oscS[kLines] {}, lp[kLines] {};
    int renorm = 0;
    float gDc[kLines] {}, gNy[kLines] {}, tDc[kLines] {}, tNy[kLines] {}, dDc[kLines] {}, dNy[kLines] {};
    float dry = 1, wet = 0, tDry = 1, tWet = 0, dDry = 0, dWet = 0;
    int rampLen = 480, rampLeft = 0;
    static constexpr float inputGain = 0.25f;
    float outGain = 0.34f;    // calé pour retrouver le niveau de l'ancienne réverbe (±1 dB)
};
} // namespace vdsp
