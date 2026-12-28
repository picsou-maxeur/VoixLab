#pragma once

// Briques de traitement du signal utilisées par les effets.
// Tout est sans allocation dans process() : utilisable sur le thread audio.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vdsp
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float lerp (float a, float b, float t) noexcept   { return a + (b - a) * t; }
inline float clamp01 (float x) noexcept                  { return std::min (1.0f, std::max (0.0f, x)); }
inline float dbToGain (float db) noexcept                { return std::pow (10.0f, db / 20.0f); }

/** Remplace NaN / infini (fichier corrompu, bug) par du silence. */
inline float sanitize (float x) noexcept
{
    return std::abs (x) <= 1.0e6f ? x : 0.0f;      // faux pour NaN et ±inf
}

/** Saturation douce qui reste bornée dans [-1, 1]. ATTENTION : elle colore le son à TOUS
    les niveaux (≈ 4 % d'harmonique 3 à mi-volume) : à réserver aux effets qui veulent saturer.
    Pour protéger une sortie, utiliser kneeClip(). */
inline float softClip (float x) noexcept
{
    if (x > 1.5f)  return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - (x * x * x) * (4.0f / 27.0f);
}

/** Protection de sortie transparente : ne touche à RIEN sous 0,9 (-0,9 dBFS), puis arrondit
    en douceur vers 1,0 (pente continue, jamais au-delà de ±1). */
inline float kneeClip (float x) noexcept
{
    constexpr float T = 0.9f, R = 1.0f - T;
    const float a = std::abs (x);
    if (a <= T) return x;
    const float y = T + R * std::tanh ((a - T) * (1.0f / R));
    return x < 0 ? -y : y;
}

inline float hardClip (float x) noexcept
{
    return x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
}

//==============================================================================
/** Générateur pseudo-aléatoire rapide (xorshift32). */
struct Random
{
    uint32_t state = 0x12345678u;

    explicit Random (uint32_t seed = 0x12345678u) : state (seed ? seed : 1u) {}

    uint32_t next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    /** [0, 1) */
    float uni() noexcept      { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
    /** [-1, 1) */
    float bi() noexcept       { return uni() * 2.0f - 1.0f; }
};

//==============================================================================
/** Filtre biquad (formules du "Audio EQ Cookbook" de R. Bristow-Johnson). */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() noexcept { z1 = z2 = 0; }

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setLowPass (double fs, double f, double q) noexcept
    {
        double w, cs, alpha; prepareW (fs, f, q, w, cs, alpha);
        setNormalised ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + alpha, -2 * cs, 1 - alpha);
    }

    void setHighPass (double fs, double f, double q) noexcept
    {
        double w, cs, alpha; prepareW (fs, f, q, w, cs, alpha);
        setNormalised ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + alpha, -2 * cs, 1 - alpha);
    }

    void setBandPass (double fs, double f, double q) noexcept
    {
        double w, cs, alpha; prepareW (fs, f, q, w, cs, alpha);
        setNormalised (alpha, 0, -alpha, 1 + alpha, -2 * cs, 1 - alpha);
    }

    void setPeak (double fs, double f, double q, double gainDb) noexcept
    {
        double w, cs, alpha; prepareW (fs, f, q, w, cs, alpha);
        const double A = std::pow (10.0, gainDb / 40.0);
        setNormalised (1 + alpha * A, -2 * cs, 1 - alpha * A, 1 + alpha / A, -2 * cs, 1 - alpha / A);
    }

    void setHighShelf (double fs, double f, double gainDb) noexcept
    {
        double w, cs, alpha; prepareW (fs, f, 0.707, w, cs, alpha);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double sA = 2.0 * std::sqrt (A) * alpha;
        setNormalised (A * ((A + 1) + (A - 1) * cs + sA),
                       -2 * A * ((A - 1) + (A + 1) * cs),
                       A * ((A + 1) + (A - 1) * cs - sA),
                       (A + 1) - (A - 1) * cs + sA,
                       2 * ((A - 1) - (A + 1) * cs),
                       (A + 1) - (A - 1) * cs - sA);
    }

    void setLowShelf (double fs, double f, double gainDb) noexcept
    {
        double w, cs, alpha; prepareW (fs, f, 0.707, w, cs, alpha);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double sA = 2.0 * std::sqrt (A) * alpha;
        setNormalised (A * ((A + 1) - (A - 1) * cs + sA),
                       2 * A * ((A - 1) - (A + 1) * cs),
                       A * ((A + 1) - (A - 1) * cs - sA),
                       (A + 1) + (A - 1) * cs + sA,
                       -2 * ((A - 1) + (A + 1) * cs),
                       (A + 1) + (A - 1) * cs - sA);
    }

private:
    static void prepareW (double fs, double f, double q, double& w, double& cs, double& alpha) noexcept
    {
        f = std::min (std::max (f, 10.0), fs * 0.45);
        w = 2.0 * 3.14159265358979323846 * f / fs;
        cs = std::cos (w);
        alpha = std::sin (w) / (2.0 * std::max (q, 0.05));
    }

    void setNormalised (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        const double inv = 1.0 / na0;
        b0 = (float) (nb0 * inv); b1 = (float) (nb1 * inv); b2 = (float) (nb2 * inv);
        a1 = (float) (na1 * inv); a2 = (float) (na2 * inv);
    }
};

//==============================================================================
/** Biquad dont les coefficients glissent échantillon par échantillon vers la nouvelle
    valeur (au lieu de sauter tous les 32 échantillons) : aucun « zip » quand on bouge un curseur.
    Usage : régler `target` avec ses fonctions set…(), puis commit (n) une fois par bloc de n échantillons.
    (L'interpolation linéaire des coefficients reste stable : la zone de stabilité d'un biquad est convexe.) */
struct RampBiquad
{
    Biquad f, target;
    float d[5] {};
    int left = 0;
    bool primed = false;

    void reset() noexcept { f.reset(); primed = false; left = 0; }

    void commit (int n) noexcept
    {
        if (! primed || n <= 0)
        {
            f.b0 = target.b0; f.b1 = target.b1; f.b2 = target.b2; f.a1 = target.a1; f.a2 = target.a2;
            primed = true; left = 0;
            return;
        }
        const float inv = 1.0f / (float) n;
        d[0] = (target.b0 - f.b0) * inv; d[1] = (target.b1 - f.b1) * inv; d[2] = (target.b2 - f.b2) * inv;
        d[3] = (target.a1 - f.a1) * inv; d[4] = (target.a2 - f.a2) * inv;
        left = n;
    }

    float process (float x) noexcept
    {
        if (left > 0)
        {
            if (--left == 0) { f.b0 = target.b0; f.b1 = target.b1; f.b2 = target.b2; f.a1 = target.a1; f.a2 = target.a2; }
            else { f.b0 += d[0]; f.b1 += d[1]; f.b2 += d[2]; f.a1 += d[3]; f.a2 += d[4]; }
        }
        return f.process (x);
    }
};

//==============================================================================
/** Ligne à retard circulaire avec lecture interpolée. */
struct DelayLine
{
    std::vector<float> buffer;
    int writePos = 0;

    void prepare (int maxDelaySamples)
    {
        buffer.assign ((size_t) std::max (8, maxDelaySamples + 4), 0.0f);
        writePos = 0;
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    void push (float x) noexcept
    {
        buffer[(size_t) writePos] = x;
        if (++writePos >= (int) buffer.size())
            writePos = 0;
    }

    /** delay >= 1 : 1 = dernier échantillon écrit. */
    float read (float delay) const noexcept
    {
        const int size = (int) buffer.size();
        delay = std::min (std::max (delay, 1.0f), (float) (size - 2));
        float rp = (float) writePos - delay;
        if (rp < 0) rp += (float) size;
        int i0 = (int) rp;
        const float frac = rp - (float) i0;
        if (i0 >= size) i0 -= size;
        int i1 = i0 + 1;
        if (i1 >= size) i1 = 0;
        return buffer[(size_t) i0] + (buffer[(size_t) i1] - buffer[(size_t) i0]) * frac;
    }

    /** Lecture interpolée cubique (Hermite) : plus propre dans les aigus quand le retard est modulé. delay >= 2. */
    float readHermite (float delay) const noexcept
    {
        const int size = (int) buffer.size();
        delay = std::min (std::max (delay, 2.0f), (float) (size - 3));
        float rp = (float) writePos - delay;
        if (rp < 0) rp += (float) size;
        int i1 = (int) rp;
        const float t = rp - (float) i1;
        if (i1 >= size) i1 -= size;
        const int i0 = i1 == 0 ? size - 1 : i1 - 1;
        const int i2 = i1 + 1 >= size ? i1 + 1 - size : i1 + 1;
        const int i3 = i2 + 1 >= size ? i2 + 1 - size : i2 + 1;
        const float y0 = buffer[(size_t) i0], y1 = buffer[(size_t) i1], y2 = buffer[(size_t) i2], y3 = buffer[(size_t) i3];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
};

//==============================================================================
/** Pitch shifter temps réel à deux têtes de lecture croisées (faible latence). */
struct PitchShifter
{
    DelayLine line;
    float window = 2000.0f;
    float phase  = 0.0f;
    float ratio  = 1.0f;

    void prepare (double fs)
    {
        window = (float) (0.045 * fs);   // fenêtre de 45 ms
        line.prepare ((int) window + 8);
        phase = 0.0f;
    }

    void reset() noexcept               { line.reset(); phase = 0.0f; }
    void setSemitones (float st) noexcept { ratio = std::pow (2.0f, st / 12.0f); }

    float process (float x) noexcept
    {
        line.push (x);

        phase += (1.0f - ratio) / window;
        if (phase >= 1.0f) phase -= 1.0f;
        if (phase <  0.0f) phase += 1.0f;

        float phase2 = phase + 0.5f;
        if (phase2 >= 1.0f) phase2 -= 1.0f;

        float g1 = std::sin (kPi * phase);  g1 *= g1;
        float g2 = std::sin (kPi * phase2); g2 *= g2;

        return line.read (1.0f + phase * window) * g1
             + line.read (1.0f + phase2 * window) * g2;
    }
};

//==============================================================================
/** Lecture d'une ligne à retard dont on peut changer le temps sans clic ni « warble » :
    au lieu de faire glisser la tête de lecture (effet bande magnétique), on fond
    enchaîné de l'ancienne position vers la nouvelle (comme les delays de studio). */
struct CrossfadeTap
{
    float cur = 1.0f, next = 1.0f, x = 1.0f, step = 0.001f;

    void prepare (double fs, double fadeSeconds = 0.05) { step = (float) (1.0 / (fs * fadeSeconds)); }
    void reset (float delay) noexcept { cur = next = delay; x = 1.0f; }

    float read (const DelayLine& line, float target) noexcept
    {
        if (x >= 1.0f)
        {
            if (std::abs (target - cur) < 0.5f) return line.read (cur);
            next = target; x = 0.0f;
        }
        x = std::min (1.0f, x + step);
        const float g = 0.5f - 0.5f * std::cos (kPi * x);
        const float y = line.read (cur) * (1.0f - g) + line.read (next) * g;
        if (x >= 1.0f) cur = next;
        return y;
    }
};

//==============================================================================
/** Suiveur d'enveloppe (niveau de la voix). */
struct EnvelopeFollower
{
    float env = 0, attackCoef = 0, releaseCoef = 0;

    void prepare (double fs, float attackMs, float releaseMs)
    {
        setTimes (fs, attackMs, releaseMs);
        env = 0;
    }

    void setTimes (double fs, float attackMs, float releaseMs) noexcept
    {
        attackCoef  = std::exp (-1.0f / (float) (fs * attackMs  * 0.001));
        releaseCoef = std::exp (-1.0f / (float) (fs * releaseMs * 0.001));
    }

    void reset() noexcept { env = 0; }

    float process (float x) noexcept
    {
        const float a = std::abs (x);
        const float c = a > env ? attackCoef : releaseCoef;
        env = a + c * (env - a);
        return env;
    }
};
//==============================================================================
/**
    Protection des oreilles pour le retour casque :
      1) niveleur : baisse doucement ce qui est trop fort pour rendre le volume homogène
         (ne monte jamais le son, jusqu'à -18 dB de réduction) ;
      2) limiteur : rien ne dépasse le plafond, même un pic soudain.
*/
struct EarProtector
{
    float rms = 0, levGain = 1, limGain = 1;
    float rmsCoef = 0.001f, levDown = 0.01f, levUp = 0.001f, limRelease = 0.001f;

    void prepare (double fs)
    {
        rmsCoef    = 1.0f - std::exp (-1.0f / (float) (fs * 0.05));
        levDown    = 1.0f - std::exp (-1.0f / (float) (fs * 0.02));
        levUp      = 1.0f - std::exp (-1.0f / (float) (fs * 0.40));
        limRelease = 1.0f - std::exp (-1.0f / (float) (fs * 0.15));
        reset();
    }

    void reset() noexcept { rms = 0; levGain = 1; limGain = 1; }

    /** ceiling : niveau maximum (gain linéaire, ex. 0.5 = -6 dB). */
    void process (float* L, float* R, int n, float ceiling) noexcept
    {
        const float target = ceiling * 0.3f;     // niveau moyen visé : ~10 dB sous le plafond
        for (int s = 0; s < n; ++s)
        {
            const float m = 0.5f * (L[s] * L[s] + R[s] * R[s]);
            rms += (m - rms) * rmsCoef;
            const float r = std::sqrt (rms);
            const float want = r > target ? std::max (0.125f, target / r) : 1.0f;
            levGain += (want - levGain) * (want < levGain ? levDown : levUp);

            const float l = L[s] * levGain, rr = R[s] * levGain;
            const float pk = std::max (std::abs (l), std::abs (rr));
            const float need = pk > ceiling ? ceiling / pk : 1.0f;
            limGain = std::min (need, limGain + (1.0f - limGain) * limRelease);

            L[s] = l * limGain;
            R[s] = rr * limGain;
        }
    }
};

//==============================================================================
/**
    Limiteur « transparent » à anticipation pour la sortie vers les appels.

    - Sous le plafond, il ne fait RIEN : le son ressort identique, au bit près (juste retardé
      de ~1,5 ms, retard constant).
    - Au-dessus, il baisse le gain AVANT le pic (il voit 1,5 ms à l'avance), en douceur :
      jamais de grésillement, jamais de dépassement du plafond.

    Gain = minimum glissant du gain nécessaire sur la fenêtre d'anticipation, relâché doucement,
    puis lissé par une moyenne glissante de la même longueur : la rampe atteint toujours le gain
    voulu au moment exact où le pic sort.
*/
struct LookaheadLimiter
{
    static constexpr int kMax = 256;

    void prepare (double fs, float ceilingGain = 0.8913f /* -1 dBFS */, double releaseMs = 80.0)
    {
        gain.prepare (fs, ceilingGain, releaseMs);
        reset();
    }

    void reset() noexcept
    {
        std::fill (std::begin (delay), std::end (delay), 0.0f);
        dPos = 0;
        gain.reset();
    }

    int getLatency() const noexcept { return gain.L - 1; }
    /** Plus forte réduction depuis le dernier appel (gain linéaire, 1 = rien). */
    float takeMinGain() noexcept { const float g = gain.minGain; gain.minGain = 1.0f; return g; }

    /** En place. bypass = true : le gain reste à 1 (le retard, lui, est conservé). */
    void process (float* x, int n, bool bypass) noexcept
    {
        const int L = gain.L;
        for (int s = 0; s < n; ++s)
        {
            const float in = x[s];
            const float g = gain.next (std::abs (in), bypass);

            // signal retardé de L-1 échantillons
            delay[dPos] = in;
            const int rd = dPos - (L - 1) < 0 ? dPos - (L - 1) + L : dPos - (L - 1);
            const float d = delay[rd];
            dPos = dPos + 1 == L ? 0 : dPos + 1;
            x[s] = g == 1.0f ? d : d * g;
        }
    }

    /** Calcul du gain (partagé par les versions mono et stéréo). */
    struct Gain
    {
        void prepare (double fs, float ceilingGain, double releaseMs)
        {
            L = std::max (8, std::min (kMax, (int) std::lround (fs * 0.0015)));
            ceiling = ceilingGain;
            relCoef = 1.0f - std::exp (-1.0f / (float) (fs * releaseMs * 0.001));
        }
        void reset() noexcept
        {
            std::fill (std::begin (box), std::end (box), 1.0f);
            t = 0; qHead = qTail = 0;
            rel = 1.0f; sum = (double) L; below = 0;
            minGain = 1.0f;
        }
        float next (float a, bool bypass) noexcept
        {
            const float need = (bypass || a <= ceiling) ? 1.0f : ceiling / a;

            // minimum glissant sur L échantillons (file monotone)
            while (qTail != qHead && qVal[(qTail - 1) & (kMax - 1)] >= need) --qTail;
            qVal[qTail & (kMax - 1)] = need;
            qIdx[qTail & (kMax - 1)] = t;
            ++qTail;
            while (qIdx[qHead & (kMax - 1)] <= t - L) ++qHead;
            const float m = qVal[qHead & (kMax - 1)];

            // attaque immédiate, relâchement doux (et retour EXACT à 1)
            rel = m < rel ? m : rel + (m - rel) * relCoef;
            if (rel > 0.99999f) rel = 1.0f;

            // moyenne glissante de longueur L (exacte quand tout vaut 1)
            const int bi = (int) (t % L);
            const float old = box[bi];
            if (old < 1.0f) --below;
            if (rel < 1.0f) ++below;
            box[bi] = rel;
            float g;
            if (below == 0) { sum = (double) L; g = 1.0f; }
            else { sum += (double) rel - (double) old; g = (float) (sum / (double) L); }
            ++t;
            if (g < minGain) minGain = g;
            return g;
        }

        int L = 72;
        float ceiling = 0.8913f, relCoef = 0.0003f, rel = 1.0f, minGain = 1.0f;
        float box[kMax] {}, qVal[kMax] {};
        int64_t qIdx[kMax] {};
        int64_t t = 0, qHead = 0, qTail = 0;
        double sum = 72.0;
        int below = 0;
    };

private:
    Gain gain;
    float delay[kMax] {};
    int dPos = 0;
};

/** « Est-ce que quelqu'un parle ? » D'après la crête de chaque bloc, comparée au bruit de fond appris.
    À utiliser sur le micro AVANT l'effet : certains effets (Zbeul, cassette…) sortent du bruit en permanence. */
struct TalkDetector
{
    void prepare (double fs) noexcept { rate = fs; env = 0.0f; floor = 0.1f; hold = 0; }      // (part de haut : le vrai bruit est appris en 0,3 s)

    bool process (float peak, int n) noexcept
    {
        const float dt = (float) (n / rate);
        env = std::max (peak, env * std::exp (-dt / 0.05f));
        // Bruit de fond : baisse vite dans les pauses, remonte lentement (1,5 dB par seconde) quand ça dure
        if (env < floor) floor += (env - floor) * (1.0f - std::exp (-dt / 0.10f));
        else             floor = std::min (env, floor * std::pow (10.0f, 1.5f * dt / 20.0f));
        floor = std::min (0.1f, std::max (0.0008f, floor));
        hold = env > std::max (0.006f, floor * 4.0f) ? (int) (rate * 0.35) : std::max (0, hold - n);
        return hold > 0;
    }

    /** Micro coupé : plus personne ne parle (le bruit de fond appris est gardé). */
    void quiet() noexcept { env = 0.0f; hold = 0; }

private:
    double rate = 48000.0;
    float env = 0.0f, floor = 0.1f;
    int hold = 0;
};

/** Le même limiteur en stéréo (un seul gain pour les deux côtés : l'image ne bouge pas).
    Pour les sons de la soundboard : un son poussé très fort est contenu au lieu de saturer. */
struct StereoLimiter
{
    void prepare (double fs) { gain.prepare (fs, 0.8913f, 120.0); reset(); }
    void reset() noexcept
    {
        std::fill (std::begin (l), std::end (l), 0.0f);
        std::fill (std::begin (r), std::end (r), 0.0f);
        pos = 0;
        gain.reset();
    }
    int getLatency() const noexcept { return gain.L - 1; }
    void process (float* x, float* y, int n) noexcept
    {
        const int L = gain.L;
        for (int s = 0; s < n; ++s)
        {
            const float g = gain.next (std::max (std::abs (x[s]), std::abs (y[s])), false);
            l[pos] = x[s];
            r[pos] = y[s];
            const int rd = pos - (L - 1) < 0 ? pos - (L - 1) + L : pos - (L - 1);
            x[s] = l[rd] * g;
            y[s] = r[rd] * g;
            pos = pos + 1 == L ? 0 : pos + 1;
        }
    }

private:
    LookaheadLimiter::Gain gain;
    float l[LookaheadLimiter::kMax] {}, r[LookaheadLimiter::kMax] {};
    int pos = 0;
};

//==============================================================================
/**
    Choix du canal du micro.

    Beaucoup de micros arrivent en « stéréo » sous Windows :
      - deux canaux identiques (micro USB classique)      -> on les mélange (aucune différence) ;
      - un seul canal utile (carte son type Scarlett : micro sur l'entrée 1, l'entrée 2 vide)
        -> mélanger divisait le volume par 2 (-6 dB) et ajoutait le souffle de l'entrée vide ;
      - deux capsules écartées (micro « réseau » de PC portable)
        -> mélanger crée un effet de filtre en peigne (voix creuse, un peu « robot »).
    En automatique on mesure les deux canaux pendant que tu parles et on garde le bon.
*/
struct MicChannelPicker
{
    enum Mode { autoMode = 0, leftOnly = 1, rightOnly = 2, mixBoth = 3 };
    enum Choice { choiceMix = 0, choiceLeft = 1, choiceRight = 2 };

    void prepare (double fs)
    {
        powCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.15));
        evalEvery = std::max (1, (int) (fs * 0.05));
        fadeStep = (float) (1.0 / (fs * 0.03));
        reset();
    }

    void reset() noexcept
    {
        pL = pR = pLR = 0;
        counter = 0; pending = -1; pendingCount = 0; decided = false;
        choice = choiceMix; wL = wR = 0.5f; tL = tR = 0.5f;
    }

    int getChoice() const noexcept { return choice; }

    void process (const float* L, const float* R, float* out, int n, int mode) noexcept
    {
        if (L == nullptr && R == nullptr) { std::fill (out, out + n, 0.0f); return; }
        if (L == nullptr || R == nullptr) { const float* c = L != nullptr ? L : R; std::copy (c, c + n, out); return; }

        if (mode == leftOnly)       setTarget (choiceLeft);
        else if (mode == rightOnly) setTarget (choiceRight);
        else if (mode == mixBoth)   setTarget (choiceMix);

        for (int s = 0; s < n; ++s)
        {
            const float l = L[s], r = R[s];
            pL  += (l * l - pL)  * powCoef;
            pR  += (r * r - pR)  * powCoef;
            pLR += (l * r - pLR) * powCoef;

            if (mode == autoMode && ++counter >= evalEvery)
            {
                counter = 0;
                evaluate();
            }

            if (wL != tL || wR != tR)
            {
                wL = stepTo (wL, tL);
                wR = stepTo (wR, tR);
            }
            out[s] = wL * l + wR * r;
        }
    }

private:
    void setTarget (int c) noexcept
    {
        choice = c;
        tL = c == choiceRight ? 0.0f : (c == choiceLeft ? 1.0f : 0.5f);
        tR = c == choiceLeft  ? 0.0f : (c == choiceRight ? 1.0f : 0.5f);
    }

    float stepTo (float w, float target) const noexcept
    {
        return w < target ? std::min (target, w + fadeStep) : std::max (target, w - fadeStep);
    }

    void evaluate() noexcept
    {
        const float pmax = std::max (pL, pR);
        if (pmax < 1.0e-6f) return;                      // personne ne parle (< -60 dBFS) : on ne décide rien

        const float corr = pLR / std::sqrt (pL * pR + 1.0e-20f);
        const float diffDb = 10.0f * std::log10 ((pL + 1.0e-20f) / (pR + 1.0e-20f));

        int want;
        if (corr > 0.97f && std::abs (diffDb) < 3.0f) want = choiceMix;
        else want = diffDb >= 0 ? choiceLeft : choiceRight;

        // pas de va-et-vient entre gauche et droite pour des canaux presque aussi forts
        if (choice != choiceMix && want != choiceMix && want != choice && std::abs (diffDb) < 3.0f)
            want = choice;

        if (want == pending) ++pendingCount;
        else { pending = want; pendingCount = 1; }

        if (! decided || (pendingCount >= 6 && want != choice))   // 1re décision tout de suite, ensuite ~0,3 s stable
        {
            decided = true;
            setTarget (want);
        }
    }

    float pL = 0, pR = 0, pLR = 0, powCoef = 0.0001f, fadeStep = 0.001f;
    float wL = 0.5f, wR = 0.5f, tL = 0.5f, tR = 0.5f;
    int counter = 0, evalEvery = 2400, pending = -1, pendingCount = 0, choice = choiceMix;
    bool decided = false;
};
} // namespace vdsp
