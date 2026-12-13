#include "EffectHelpers.h"
#include "DSPAdvanced.h"
#include "VoiceResynth.h"
#include <map>

using namespace vdsp;
using namespace fxhelp;

//==============================================================================
Effect::Effect (juce::String i, juce::String n, juce::String d, juce::Colour c, std::vector<ParamSpec> s)
    : id (std::move (i)), name (std::move (n)), description (std::move (d)), colour (c), specs (std::move (s))
{
    for (auto& spec : specs)
    {
        values.push_back (std::make_unique<std::atomic<float>> (spec.defaultValue));
        smoothed.push_back (spec.defaultValue);
    }
}

void Effect::resetParamsToDefault()
{
    for (size_t i = 0; i < specs.size(); ++i)
        values[i]->store (specs[i].defaultValue);
    dosage = 1.0f;
    volume = 0.5f;
}

void Effect::prepare (double sampleRate, int)
{
    noiseK = std::sqrt ((float) sampleRate / 48000.0f);
    subCoef = 1.0f - std::exp (-(float) kSubBlock / (float) (sampleRate * 0.025));
    fs = sampleRate;
    smDosage.reset (sampleRate, 0.03);
    smGain.reset (sampleRate, 0.03);
    smDosage.setCurrentAndTargetValue (dosage.load());
    smGain.setCurrentAndTargetValue (dbToGain (volumeToDb (volume.load())));
    for (size_t i = 0; i < values.size(); ++i)
        smoothed[i] = values[i]->load();
    powCoef  = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.4));
    gainCoef = 1.0f - std::exp (-1.0f / (float) (sampleRate * 0.8));
    inPow = wetPow = 0; autoGain = 1;
    wetLatency = 0;
    prepareEffect();
    // ligne à retard de la voix d'origine (Dosage), seulement si l'effet a une latence
    if (wetLatency > 0)
    {
        int sz = 1; while (sz < wetLatency + 8192) sz <<= 1;
        dryRing.assign ((size_t) sz, 0.0f);
        dryMask = sz - 1;
    }
    else dryRing.clear();
    dryPos = 0;
    resetEffect();
}

void Effect::reset()
{
    for (size_t i = 0; i < values.size(); ++i)
        smoothed[i] = values[i]->load();
    inPow = wetPow = 0; autoGain = 1;
    std::fill (dryRing.begin(), dryRing.end(), 0.0f);
    resetEffect();
}

void Effect::process (const float* in, float* out, int n)
{
    // Lissage des curseurs par petits paquets de 32 échantillons (constante de temps 25 ms,
    // indépendante de la taille du tampon de la carte son) : les filtres et gains suivent le
    // curseur en douceur, sans « escalier » audible (zipper) quand tu le bouges.
    for (int off = 0; off < n; off += kSubBlock)
    {
        const int len = std::min (kSubBlock, n - off);
        const float c = len == kSubBlock ? subCoef : 1.0f - std::pow (1.0f - subCoef, (float) len / (float) kSubBlock);
        for (size_t i = 0; i < values.size(); ++i)
            smoothed[i] += (values[i]->load (std::memory_order_relaxed) - smoothed[i]) * c;
        processWet (in + off, out + off, len);
    }

    smDosage.setTargetValue (dosage.load (std::memory_order_relaxed));
    smGain.setTargetValue (dbToGain (volumeToDb (volume.load (std::memory_order_relaxed))));

    for (int s = 0; s < n; ++s)
    {
        // Volume automatique : on suit l'énergie de la voix et de l'effet,
        // et on ne corrige que quand tu parles (sinon on garde le gain actuel).
        inPow  += (in[s]  * in[s]  - inPow)  * powCoef;
        wetPow += (out[s] * out[s] - wetPow) * powCoef;
        if (autoLevel && inPow > 1.0e-5f)
        {
            const float target = juce::jlimit (0.2f, 3.0f, std::sqrt (inPow / (wetPow + 1.0e-9f)));
            autoGain += (target - autoGain) * gainCoef;
        }

        const float m = dosageEnabled ? smDosage.getNextValue() : 1.0f;
        const float g = smGain.getNextValue();
        float dry = in[s];
        if (! dryRing.empty())
        {
            dryRing[(size_t) (dryPos & dryMask)] = dry;
            dry = dryRing[(size_t) ((dryPos - wetLatency) & dryMask)];
            ++dryPos;
        }
        out[s] = (dry * (1.0f - m) + out[s] * autoGain * m) * g;
    }
}

//==============================================================================
namespace
{
//==============================================================================
/** Micro cassé : bitcrush + sous-échantillonnage + saturation + coupures aléatoires. */
class BrokenMic final : public Effect
{
public:
    BrokenMic()
        : Effect ("broken", utf8 ("Micro cassé"),
                  utf8 ("Voix numérique abîmée, grésillante, avec des coupures comme une connexion qui lâche."),
                  juce::Colour (0xffff5c7a),
                  { param ("intensity", "Intensité",   "Léger",  "Hard",      0.5f),
                    param ("cuts",      "Coupures",    "Jamais", "Souvent",   0.35f),
                    param ("chaos",     "Instabilité", "Stable", "Chaotique", 0.5f) })
    {}

protected:
    void prepareEffect() override {}

    void resetEffect() override
    { os.reset();
        hp.reset(); lp.reset();
        holdPos = 0; held = 0;
        wobble = 0.5f; wobbleTarget = 0.5f; wobbleTimer = 0;
        cutRemain = 0; cutGain = 1; checkTimer = 0;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float I = sp (0), C = sp (1), S = sp (2);
        lp.setLowPass (fs, lerp (7500.0f, 2200.0f, I), 0.8);
        hp.setHighPass (fs, lerp (150.0f, 450.0f, I), 0.7);

        const float drive    = 1.0f + I * 14.0f;
        const float makeup   = lerp (1.0f, 0.45f, I);
        const float cutCoef  = 1.0f - std::exp (-1.0f / (float) (fs * 0.002));
        const float wobCoef  = 1.0f - std::exp (-1.0f / (float) (fs * 0.04));

        for (int s = 0; s < n; ++s)
        {
            // Instabilité : la dégradation varie au hasard dans le temps.
            if (--wobbleTimer <= 0)
            {
                wobbleTarget = rng.uni();
                wobbleTimer  = (int) (fs * (0.05 + 0.25 * rng.uni()));
            }
            wobble += (wobbleTarget - wobble) * wobCoef;

            const float degr  = clamp01 (I * (1.0f - 0.6f * S + 1.2f * S * wobble));
            const float bits  = lerp (14.0f, 2.5f, std::pow (degr, 0.7f));
            const int   holdN = 1 + (int) (degr * degr * 14.0f);

            // Sous-échantillonnage (sample & hold)
            if (++holdPos >= holdN) { holdPos = 0; held = in[s]; }

            // Réduction de résolution
            const float levels = std::exp2 (bits - 1.0f);
            float y = std::round (held * levels) / levels;

            // Saturation + filtres « mauvais micro »
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });
            y = lp.process (hp.process (y));

            // Coupures aléatoires
            if (C > 0.01f && --checkTimer <= 0)
            {
                checkTimer = (int) (fs * 0.02);
                if (cutRemain <= 0 && rng.uni() < C * C * 0.12f)
                    cutRemain = (int) (fs * (0.03 + rng.uni() * (0.08 + 0.3 * C)));
            }
            const float target = cutRemain > 0 ? 0.0f : 1.0f;
            if (cutRemain > 0) --cutRemain;
            cutGain += (target - cutGain) * cutCoef;

            out[s] = y * cutGain;
        }
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    Biquad hp, lp;
    Random rng { 0xC0FFEEu };
    int holdPos = 0;  float held = 0;
    float wobble = 0.5f, wobbleTarget = 0.5f; int wobbleTimer = 0;
    int cutRemain = 0, checkTimer = 0; float cutGain = 1;
};

//==============================================================================
/** Talkie-walkie : bande étroite, saturation, souffle et « kshhh » en fin de phrase. */
class WalkieTalkie final : public Effect
{
public:
    WalkieTalkie()
        : Effect ("walkie", "Talkie-walkie",
                  utf8 ("Voix radio en bande étroite, saturée, avec souffle et « kshhh » à la fin des phrases."),
                  juce::Colour (0xffffb84d),
                  { param ("quality",    "Qualité",     "Pourrie", "Correcte", 0.35f),
                    param ("saturation", "Saturation",  "Propre",  "Saturée",  0.5f),
                    param ("static",     "Grésillement","Aucun",   "Fort",     0.5f) })
    {}

protected:
    void prepareEffect() override
    {
        env.prepare (fs, 5.0f, 120.0f);
        crackDecay = std::exp (-1.0f / (float) (fs * 0.00012));    // craquement très court (~0,1 ms)
    }

    void resetEffect() override
    { os.reset();
        hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); noiseBp.reset();
        env.reset(); talking = false; squelchRemain = 0; crack = 0.0f;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float Q = sp (0), D = sp (1), G = sp (2);
        const double fl = lerp (650.0f, 300.0f, Q), fh = lerp (1900.0f, 3400.0f, Q);
        hp1.setHighPass (fs, fl, 0.707); hp2.setHighPass (fs, fl, 0.707);
        lp1.setLowPass  (fs, fh, 0.707); lp2.setLowPass  (fs, fh, 0.707);
        noiseBp.setBandPass (fs, 2200.0, 0.8);

        const float drive  = 1.0f + D * 10.0f;
        const float makeup = lerp (1.0f, 0.5f, D);
        const int squelchLen = (int) (fs * 0.18);

        for (int s = 0; s < n; ++s)
        {
            const float x = in[s];
            const float e = env.process (x);

            // Détection de parole avec hystérésis
            const bool wasTalking = talking;
            if (! talking && e > 0.02f) talking = true;
            else if (talking && e < 0.008f) talking = false;
            if (wasTalking && ! talking && G > 0.05f)
                squelchRemain = squelchLen;

            float y = hp2.process (hp1.process (x));
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });
            y = lp2.process (lp1.process (y));

            const float noise = noiseBp.process (rng.bi() * noiseScale());
            float hiss = noise * G * 0.35f * std::min (1.0f, e * 20.0f);

            // Craquements : seulement quand la radio « émet » (tu parles, ou le kshhh de fin),
            // ~40 par seconde au maximum quelle que soit la fréquence d'échantillonnage.
            const bool transmitting = talking || squelchRemain > 0;
            if (transmitting && rng.uni() < G * 40.0f / (float) fs)
                crack = rng.bi() * G * 0.5f;
            hiss += crack;
            crack *= crackDecay;

            if (squelchRemain > 0)                      // « kshhh » de fin de transmission
            {
                hiss += noise * G * 0.9f * ((float) squelchRemain / (float) squelchLen);
                --squelchRemain;
            }

            out[s] = y + hiss;
        }
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    Biquad hp1, hp2, lp1, lp2, noiseBp;
    EnvelopeFollower env;
    Random rng { 0xBADA55u };
    bool talking = false;
    int squelchRemain = 0;
    float crack = 0.0f, crackDecay = 0.5f;
};

//==============================================================================
/** Sous l'eau : passe-bas fort, ondulation (vibrato) et réverbération. */
class Underwater final : public Effect
{
public:
    Underwater()
        : Effect ("underwater", "Sous l'eau",
                  utf8 ("Voix étouffée et ondulante, comme si tu parlais la tête dans une piscine."),
                  juce::Colour (0xff3db4ff),
                  { param ("depth", "Profondeur", "Surface", "Abysses", 0.6f),
                    param ("wave",  "Ondulation", "Calme",   "Agitée",  0.5f),
                    param ("echo",  "Écho",       "Sec",     "Caverne", 0.35f) })
    {}

protected:
    void prepareEffect() override
    {
        line.prepare ((int) (fs * 0.03));
        reverb.setSampleRate (fs);
        env.prepare (fs, 10.0f, 200.0f);
        fastRel = std::exp (-1.0f / (float) (fs * 0.012));
    }

    void resetEffect() override
    {
        lp1.reset(); lp2.reset(); line.reset(); reverb.reset(); env.reset();
        phase1 = 0; phase2 = 0.37f;
        for (auto& b : bubbles) b.amp = 0.0f;
        talkSamples = 0;
    }

    // v1.11 : des bulles quand tu parles (comme si tu soufflais sous l'eau). Une bulle = un petit
    // « bloup » : une note qui monte légèrement et s'éteint vite (fréquence de Minnaert).
    struct Bubble { float phase = 0, freq = 0, chirp = 0, amp = 0, decay = 0.99f; };
    float nextBubbles (float voiceEnv, float O) noexcept
    {
        // seulement quand tu parles vraiment (≥ 60 ms de voix d'affilée), pas sur un clic ou un bruit bref
        talkSamples = voiceEnv > 0.01f ? talkSamples + 1 : 0;
        const bool talking = talkSamples > (int) (fs * 0.15);
        const float rate = talking ? (2.0f + 25.0f * O) * std::min (1.0f, voiceEnv * 12.0f) : 0.0f;     // bulles par seconde
        if (rng.uni() < rate / (float) fs)
            for (auto& b : bubbles)
                if (b.amp < 1.0e-4f)
                {
                    const float r = rng.uni();
                    b.freq = lerp (350.0f, 1600.0f, r * r);
                    b.chirp = b.freq * (0.6f + 0.8f * rng.uni()) / (float) fs;         // monte de 60 à 140 % / s
                    b.amp = (0.01f + 0.03f * rng.uni()) * std::sqrt (500.0f / b.freq);
                    b.decay = std::exp (-1.0f / (float) (fs * lerp (0.012f, 0.035f, rng.uni())));
                    b.phase = 0;
                    break;
                }
        float y = 0.0f;
        for (auto& b : bubbles)
            if (b.amp >= 1.0e-4f)
            {
                b.phase += b.freq / (float) fs; if (b.phase >= 1) b.phase -= 1;
                b.freq += b.chirp;
                y += b.amp * std::sin (kTwoPi * b.phase);
                b.amp *= b.decay;
            }
        return y;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float P = sp (0), O = sp (1), E = sp (2);
        const double fc = lerp (1800.0f, 280.0f, P);
        const double q  = lerp (0.9f, 1.4f, P);
        lp1.setLowPass (fs, fc, q); lp2.setLowPass (fs, fc, 0.707);

        const float rate    = lerp (0.6f, 5.0f, O);
        const float depth   = (float) fs * lerp (0.0003f, 0.004f, O);
        const float base    = (float) fs * 0.010f;
        const float inc1    = rate / (float) fs;
        const float inc2    = rate * 0.61f / (float) fs;
        const float makeup  = lerp (1.3f, 2.2f, P);
        const float bubbleLevel = 0.4f + 0.6f * O;

        for (int s = 0; s < n; ++s)
        {
            phase1 += inc1; if (phase1 >= 1) phase1 -= 1;
            phase2 += inc2; if (phase2 >= 1) phase2 -= 1;

            line.push (in[s]);
            const float d = base + depth * 0.5f * (1.0f + std::sin (kTwoPi * phase1))
                                 + depth * 0.3f * std::sin (kTwoPi * phase2);
            const float e = env.process (in[s]);
            fastEnv = std::max (std::abs (in[s]), fastEnv * fastRel);
            out[s] = lp2.process (lp1.process (line.readHermite (d))) * makeup + nextBubbles (std::min (e, fastEnv), O) * bubbleLevel;
        }

        juce::Reverb::Parameters rp;
        rp.roomSize   = lerp (0.5f, 0.9f, P);
        rp.damping    = 0.9f;
        rp.wetLevel   = E * 0.55f;
        rp.dryLevel   = 1.0f - E * 0.35f;
        rp.width      = 0.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processMono (out, n);
    }

private:
    Biquad lp1, lp2;
    DelayLine line;
    StudioReverb reverb;     // réverbe FDN (plus dense, sans son métallique)
    EnvelopeFollower env;
    Random rng { 0xB0B1Eu };
    Bubble bubbles[6];
    int talkSamples = 0;
    float fastEnv = 0, fastRel = 0.999f;
    float phase1 = 0, phase2 = 0.37f;
};

//==============================================================================
/** Aigu / Grave : changement de hauteur + timbre (écureuil sous hélium … géant).
    v1.9 : moteur d'analyse / resynthèse (plus de son « dédoublé »). Hauteur et taille de la
    « tête » bougent ensemble, comme avant, mais proprement. */
class Pitch final : public Effect
{
public:
    Pitch()
        : Effect ("pitch", utf8 ("Aiguë / Grave"),
                  utf8 ("Change la hauteur de ta voix : de l'écureuil sous hélium au géant."),
                  juce::Colour (0xff4be3a1),
                  { param ("pitch",  "Hauteur", "Grave",  utf8 ("Aiguë").toRawUTF8(), (4.0f + 12.0f) / 24.0f,
                           [] (float v) { const int st = juce::roundToInt (lerp (-12.0f, 12.0f, v));
                                          return (st > 0 ? "+" : "") + juce::String (st) + juce::String::fromUTF8 (" demi-tons"); }),
                    param ("tone",   "Timbre",  "Sombre", "Brillant", 0.5f) })
    {}

protected:
    void prepareEffect() override { vr.prepare (fs); setWetLatency (vr.getLatency()); }
    void resetEffect() override   { vr.reset(); shelf.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float r = std::exp2 (lerp (-12.0f, 12.0f, sp (0)) / 12.0f);
        VoiceResynth::Voice v;
        v.pitchRatio = r;
        v.formantRatio = r;          // la « taille de la tête » suit la hauteur : c'est le caractère de l'effet
        vr.setVoices (&v, 1);
        vr.process (in, out, n);

        shelf.target.setHighShelf (fs, 2500.0, lerp (-10.0f, 10.0f, sp (1)));
        shelf.commit (n);
        for (int s = 0; s < n; ++s)
            out[s] = shelf.process (out[s]);
    }

private:
    VoiceResynth vr;
    RampBiquad shelf;
};

//==============================================================================
/** Robot.
    v1.11 : la voix est reconstruite sur UNE seule note (débit monocorde de robot de film), puis passe
    dans une résonance métallique accordée sur cette note (une boîte de conserve qui « chante » juste),
    avec un peu de modulation en anneau quand on pousse le métal. Avant : modulation en anneau seule,
    qui rendait la voix brouillée et peu compréhensible. */
class Robot final : public Effect
{
public:
    Robot()
        : Effect ("robot", "Robot",
                  utf8 ("Voix métallique et synthétique, façon robot de science-fiction : une seule note, plus aucune émotion."),
                  juce::Colour (0xff9aa7b8),
                  { param ("metal", "Métal",     "Léger", "Total", 0.6f),
                    param ("freq",  "Fréquence", "Grave", utf8 ("Aiguë").toRawUTF8(), 0.4f) })
    {}

protected:
    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setNoiseGain (0.6f);
        vr.setDryUnvoiced (0.5f);        // consonnes : un peu de vraie voix, sinon on ne comprend rien
        setWetLatency (vr.getLatency());
        comb.prepare ((int) (fs / 60.0) + 8);
        delCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.02));
    }
    void resetEffect() override { vr.reset(); comb.reset(); hp.reset(); phase = 0; curDelay = (float) fs / noteHz(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float M = sp (0);
        const float f0 = noteHz();
        vr.setFixedPitch (f0);
        vr.setBreath (0.0f);
        vr.process (in, out, n);

        const float feedback = lerp (0.25f, 0.78f, M);
        const float ring = 0.35f * M * M;
        const float ringInc = f0 * 0.5f / (float) fs;            // sous-harmonique : bourdonnement de moteur
        const float targetDelay = (float) fs / f0;
        hp.setHighPass (fs, 110.0, 0.707);
        for (int s = 0; s < n; ++s)
        {
            curDelay += (targetDelay - curDelay) * delCoef;
            phase += ringInc; if (phase >= 1) phase -= 1;
            const float x = out[s];
            const float v = x * (1.0f - ring) + x * std::sin (kTwoPi * phase) * ring * 1.6f;
            const float c = v + feedback * comb.readHermite (curDelay);
            comb.push (c);
            out[s] = hp.process (c * (1.0f - feedback * 0.55f));
        }
    }

private:
    float noteHz() const noexcept { return lerp (75.0f, 210.0f, sp (1)); }

    VoiceResynth vr;
    DelayLine comb;
    Biquad hp;
    float phase = 0, curDelay = 400.0f, delCoef = 0.001f;
};

//==============================================================================
/** Démon : voix très grave, distordue, dans une caverne.
    v1.9 : deux voix resynthétisées (la voix grave + une sous-octave), avec une « tête » plus grosse. */
class Demon final : public Effect
{
public:
    Demon()
        : Effect ("demon", utf8 ("Démon"),
                  utf8 ("Voix monstrueuse : très grave, rauque et caverneuse."),
                  juce::Colour (0xffb44dff),
                  { param ("depth", "Profondeur", "Grave",  "Abyssal",  0.6f),
                    param ("rage",  "Rage",       "Calme",  "Furieux",  0.4f),
                    param ("cave",  "Caverne",    "Sec",    utf8 ("Immense").toRawUTF8(), 0.45f) })
    {}

protected:
    void prepareEffect() override
    {
        vr.prepare (fs, 2);
        vr.setDryUnvoiced (0.25f);
        setWetLatency (vr.getLatency());
        reverb.setSampleRate (fs);
        dc.setHighPass (fs, 25.0, 0.707);     // retire la composante continue créée par la saturation
    }

    void resetEffect() override { os.reset(); vr.reset(); lp.reset(); dc.reset(); reverb.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float P = sp (0), R = sp (1), C = sp (2);
        const float st = lerp (-3.0f, -12.0f, P);
        VoiceResynth::Voice v[2];
        v[0].pitchRatio = std::exp2 (st / 12.0f);
        v[0].formantRatio = std::exp2 (st / 24.0f) * lerp (0.95f, 0.85f, P);     // gorge de monstre
        v[0].gain = 0.85f;
        v[1] = v[0];
        v[1].pitchRatio = std::exp2 ((st - 12.0f) / 12.0f);
        v[1].gain = 0.45f * P;
        vr.setVoices (v, 2);
        vr.setBreath (0.15f * R);             // un peu plus rauque quand il s'énerve
        vr.process (in, out, n);

        lp.setLowPass (fs, lerp (6000.0f, 3000.0f, R), 0.707);
        const float drive  = 1.0f + R * 12.0f;
        const float makeup = lerp (1.0f, 0.5f, R);
        for (int s = 0; s < n; ++s)
        {
            const float y = os.process (out[s], [drive, makeup] (float x) { return std::tanh (x * drive) * makeup; });
            out[s] = dc.process (lp.process (y));
        }

        juce::Reverb::Parameters rp;
        rp.roomSize   = 0.85f;
        rp.damping    = 0.5f;
        rp.wetLevel   = C * 0.6f;
        rp.dryLevel   = 1.0f - C * 0.3f;
        rp.width      = 0.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processMono (out, n);
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    VoiceResynth vr;
    Biquad lp, dc;
    StudioReverb reverb;     // réverbe FDN (plus dense, sans son métallique)
};

//==============================================================================
/** Mégaphone : bande médium, résonance nasillarde et grosse saturation. */
class Megaphone final : public Effect
{
public:
    Megaphone()
        : Effect ("megaphone", utf8 ("Mégaphone"),
                  utf8 ("Voix criarde et nasillarde de haut-parleur, comme dans un stade ou une manif."),
                  juce::Colour (0xffff7b3d),
                  { param ("power", "Puissance", "Doux", "Strident", 0.5f),
                    param ("nasal", "Nasillard", "Peu",  "Beaucoup", 0.5f) })
    {}

protected:
    void prepareEffect() override {}
    void resetEffect() override { os.reset(); hp.reset(); lp.reset(); peak.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float P = sp (0), N = sp (1);
        hp.target.setHighPass (fs, lerp (400.0f, 700.0f, P), 0.9); hp.commit (n);
        lp.target.setLowPass (fs, lerp (5000.0f, 3500.0f, P), 0.9); lp.commit (n);
        peak.target.setPeak (fs, 1600.0, 2.5, lerp (2.0f, 14.0f, N)); peak.commit (n);

        const float drive  = 1.5f + P * 14.0f;
        const float makeup = lerp (0.9f, 0.45f, P);

        for (int s = 0; s < n; ++s)
        {
            float y = peak.process (hp.process (in[s]));
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });
            out[s] = lp.process (y);
        }
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    RampBiquad hp, lp, peak;
};
} // namespace

//==============================================================================
juce::StringArray getEffectCategories()
{
    return { utf8 ("Mes effets"), utf8 ("Bugs"), utf8 ("Radio & appareils"), utf8 ("Lieux"), utf8 ("Personnages"), utf8 ("Hauteur & musique") };
}

std::vector<std::unique_ptr<Effect>> createAllEffects()
{
    std::vector<std::unique_ptr<Effect>> all;
    all.push_back (std::make_unique<BrokenMic>());
    all.push_back (std::make_unique<WalkieTalkie>());
    all.push_back (std::make_unique<Underwater>());
    all.push_back (std::make_unique<Pitch>());
    all.push_back (std::make_unique<Robot>());
    all.push_back (std::make_unique<Demon>());
    all.push_back (std::make_unique<Megaphone>());
    for (auto& e : createExtraEffects())
        all.push_back (std::move (e));
    for (auto& e : createObsEffects())
        all.push_back (std::move (e));

    // Effets qui changent la hauteur ou décalent la voix : pas de Dosage (sinon double voix)
    const juce::StringArray noDosage { "underwater", "pitch", "demon", "cassette", "alien", "lag",
                                       "whisper", "vocoder", "old", "autotune", "gender", "natural",
                                       "chipmunk", "retro8" };
    for (auto& fx : all)
        if (noDosage.contains (fx->getId()))
            fx->disableDosage();

    // Catégorie de chaque effet (par identifiant)
    const auto cats = getEffectCategories();
    const std::map<juce::String, int> categoryOf = {
        { "natural", 0 }, { "custom", 0 }, { "obs_zbeul", 0 }, { "obs_zbeul2", 0 }, { "obs_talki", 0 },
        { "broken", 1 }, { "lag", 1 }, { "cassette", 1 },
        { "walkie", 2 }, { "phone", 2 }, { "space", 2 }, { "megaphone", 2 }, { "station", 2 },
        { "underwater", 3 }, { "room", 3 }, { "box", 3 },
        { "robot", 4 }, { "demon", 4 }, { "alien", 4 }, { "angel", 4 }, { "clones", 4 }, { "old", 4 }, { "whisper", 4 },
        { "chipmunk", 4 },
        { "pitch", 5 }, { "gender", 5 }, { "autotune", 5 }, { "vocoder", 5 }, { "retro8", 5 }
    };

    // Ordre d'affichage voulu à l'intérieur de chaque catégorie
    const juce::StringArray order { "natural", "custom", "obs_zbeul", "obs_zbeul2", "obs_talki",
                                    "broken", "lag", "cassette",
                                    "walkie", "phone", "space", "megaphone", "station",
                                    "underwater", "room", "box",
                                    "robot", "demon", "alien", "angel", "clones", "old", "whisper", "chipmunk",
                                    "pitch", "gender", "autotune", "vocoder", "retro8" };

    for (auto& e : all)
    {
        auto it = categoryOf.find (e->getId());
        e->setCategory (cats[it != categoryOf.end() ? it->second : 4]);
    }

    std::stable_sort (all.begin(), all.end(), [&order] (const std::unique_ptr<Effect>& a, const std::unique_ptr<Effect>& b)
    {
        auto ia = order.indexOf (a->getId()), ib = order.indexOf (b->getId());
        if (ia < 0) ia = 1000;
        if (ib < 0) ib = 1000;
        return ia < ib;
    });
    return all;
}
