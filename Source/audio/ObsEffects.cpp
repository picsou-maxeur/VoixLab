// « Mes effets » : recréation native des chaînes de filtres OBS d'Henri
// (relevées dans %APPDATA%\obs-studio\basic\scenes\Sans_nom.json).
//
//   Micro Zbeul light   : Gain +30 dB -> EQ 3 bandes (+20/+20/+20) -> Krush -> Gain +30 dB
//   Micro Zbeul light ' : Krush (preset « Spike The Krush ») -> Gain +30 dB
//   Micro Talki         : Krush (preset « Walkie Talkie ») -> Gain +30 dB
//
// Comme dans OBS, rien n'est écrêté entre les filtres (calcul en flottant) : la saturation
// finale vient de la sortie vers le câble virtuel, qu'on reproduit par un écrêtage à ±1.

#include "EffectHelpers.h"
#include "DSPAdvanced.h"
#include <array>

using namespace vdsp;
using namespace fxhelp;

namespace
{
//==============================================================================
/** Réglages d'une instance de Krush (mêmes noms et unités que dans son état sauvegardé). */
struct KrushSettings
{
    float dryDb = 0, wetDb = 0;                  // -48 dB = coupé
    float drive = 0, driveMod = 0;               // %
    float crush = 0, crushMod = 0;               // %
    float downsamp = 0, downsampMod = 0;         // %
    int   filterType = 0;                        // 0 = passe-bas, 1 = passe-haut
    float lowpassFreq = 20000, lowpassRes = 0;
    float hipassFreq = 20, hipassRes = 0;
    float freqMod = 0;                           // %
    float lfoRate = 4.0f;                        // Hz
    int   waveform = 0;                          // 0 sinus, 1 carré, 2 triangle, 3 aléatoire
};

/** Moteur « façon Krush » : drive -> réduction de bits -> sous-échantillonnage -> filtre, avec LFO. */
class KrushLike
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        lfoSmooth = 1.0f - std::exp (-1.0f / (float) (fs * 0.0015));   // carré adouci sur 1,5 ms (sans clic)
        reset();
    }

    void reset()
    {
        filter.reset(); phase = 0; lfo = 0; randomValue = 0; held = 0; dsAcc = 1.0; counter = 0;
    }

    /** crushOffset : décalage de « crush » en % ; rateMul : multiplicateur de vitesse du LFO. */
    void process (float* buf, int n, const KrushSettings& k, float rateMul, float crushOffset)
    {
        const float dry = k.dryDb <= -47.9f ? 0.0f : dbToGain (k.dryDb);
        const float wet = k.wetDb <= -47.9f ? 0.0f : dbToGain (k.wetDb);
        const float inc = k.lfoRate * rateMul / (float) fs;

        for (int s = 0; s < n; ++s)
        {
            // --- LFO (0 … 1) ---
            phase += inc;
            if (phase >= 1.0f) { phase -= 1.0f; randomValue = rng.uni(); }
            float target;
            switch (k.waveform)
            {
                case 1:  target = phase < 0.5f ? 1.0f : 0.0f; break;                          // carré
                case 2:  target = phase < 0.5f ? phase * 2.0f : 2.0f - phase * 2.0f; break;   // triangle
                case 3:  target = randomValue; break;                                         // aléatoire
                default: target = 0.5f + 0.5f * std::sin (kTwoPi * phase); break;            // sinus
            }
            lfo += (target - lfo) * lfoSmooth;

            const float d  = clamp01 ((k.drive + k.driveMod * lfo) * 0.01f);
            const float c  = clamp01 ((k.crush + crushOffset + k.crushMod * lfo) * 0.01f);
            const float ds = clamp01 ((k.downsamp + k.downsampMod * lfo) * 0.01f);

            const float x = buf[s];

            // Drive : jusqu'à +30 dB dans une saturation douce
            float y = std::tanh (x * dbToGain (d * 30.0f));

            // Crush : 16 bits -> 1 bit
            const float levels = std::exp2 (std::max (0.0f, 15.0f - 15.0f * c));
            y = std::round (y * levels) / levels;

            // Sous-échantillonnage : jusqu'à 128 fois moins d'échantillons
            dsAcc += std::exp2 (-ds * 7.0f);
            if (dsAcc >= 1.0) { dsAcc -= 1.0; held = y; }
            y = held;

            // Filtre (coefficients recalculés toutes les 32 échantillons si la fréquence est modulée)
            if ((counter++ & 31) == 0)
            {
                const float mod = std::exp2 (k.freqMod * 0.01f * lfo * 4.0f);
                if (k.filterType == 1) filter.setHighPass (fs, k.hipassFreq * mod, 0.6 + k.hipassRes * 6.0);
                else                   filter.setLowPass  (fs, k.lowpassFreq * mod, 0.6 + k.lowpassRes * 6.0);
            }
            y = filter.process (y);

            buf[s] = x * dry + y * wet;
        }
    }

private:
    double fs = 48000;
    Biquad filter;
    Random rng { 0x7EA51u };
    float phase = 0, lfo = 0, lfoSmooth = 0.01f, randomValue = 0, held = 0;
    double dsAcc = 1.0;
    unsigned counter = 0;
};

/** Égaliseur 3 bandes d'OBS (algorithme « 3 band EQ » de musicdsp, coupures 800 Hz / 5 kHz). */
class ObsEq3
{
public:
    void prepare (double fs)
    {
        lf = 2.0f * std::sin (kPi * 800.0f / (float) fs);
        hf = 2.0f * std::sin (kPi * 5000.0f / (float) fs);
        reset();
    }
    void reset() { for (auto& v : st) v = 0.0f; }

    float process (float x, float lowGain, float midGain, float highGain) noexcept
    {
        float* f1 = st; float* f2 = st + 4; float* sdm = st + 8;
        f1[0] += lf * (x - f1[0]); f1[1] += lf * (f1[0] - f1[1]); f1[2] += lf * (f1[1] - f1[2]); f1[3] += lf * (f1[2] - f1[3]);
        const float l = f1[3];
        f2[0] += hf * (x - f2[0]); f2[1] += hf * (f2[0] - f2[1]); f2[2] += hf * (f2[1] - f2[2]); f2[3] += hf * (f2[2] - f2[3]);
        const float h = sdm[2] - f2[3];
        const float m = sdm[2] - (h + l);
        sdm[2] = sdm[1]; sdm[1] = sdm[0]; sdm[0] = x;
        return l * lowGain + m * midGain + h * highGain;
    }

private:
    float lf = 0.1f, hf = 0.5f;
    float st[11] {};
};

//==============================================================================
/** Une étape de la chaîne OBS. */
struct Stage
{
    enum Type { gain, eq3, krush } type = gain;
    float gainDb = 0;
    float lowDb = 0, midDb = 0, highDb = 0;
    KrushSettings k;

    static Stage makeGain (float db) { Stage s; s.type = gain; s.gainDb = db; return s; }
    static Stage makeEq (float l, float m, float h) { Stage s; s.type = eq3; s.lowDb = l; s.midDb = m; s.highDb = h; return s; }
    static Stage makeKrush (const KrushSettings& k) { Stage s; s.type = krush; s.k = k; return s; }
};

/**
    Effet qui rejoue une chaîne de filtres OBS.
    Curseurs : « Saturation » (± 20 dB avant la chaîne, milieu = exactement comme dans OBS),
    soit « Vitesse du hachage » (LFO), soit « Grain » (crush) selon l'effet, et « Coupure du
    souffle » (noise gate, désactivé par défaut pour rester identique à OBS).
*/
class ObsChain final : public Effect
{
public:
    ObsChain (const char* id, const char* name, const char* description, juce::Colour colour,
              std::vector<Stage> chain, bool rateParam)
        : Effect (id, utf8 (name), utf8 (description), colour, makeSpecs (rateParam, chain)),
          stages (std::move (chain)), hasRate (rateParam)
    {
        disableAutoLevel();   // on veut exactement le niveau d'OBS
    }

protected:
    void prepareEffect() override
    {
        for (auto& k : krushes) k.prepare (fs);
        for (auto& e : eqs)     e.prepare (fs);
        gateEnv.prepare (fs, 3.0f, 120.0f);
        gateCoefOpen  = 1.0f - std::exp (-1.0f / (float) (fs * 0.004));
        gateCoefClose = 1.0f - std::exp (-1.0f / (float) (fs * 0.06));
    }

    void resetEffect() override
    {
        for (auto& k : krushes) k.reset();
        for (auto& e : eqs)     e.reset();
        gateEnv.reset(); gateGain = 1.0f;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float boost = dbToGain (lerp (-20.0f, 20.0f, sp (0)));
        const float rateMul = hasRate ? std::exp2 (lerp (-2.0f, 2.0f, sp (1))) : 1.0f;      // ÷4 … ×4
        const float crushOffset = hasRate ? 0.0f : lerp (-35.0f, 35.0f, sp (1));            // Grain

        for (int s = 0; s < n; ++s)
            out[s] = in[s] * boost;

        int ki = 0, ei = 0;
        for (auto& st : stages)
        {
            switch (st.type)
            {
                case Stage::gain:
                {
                    const float g = dbToGain (st.gainDb);
                    for (int s = 0; s < n; ++s) out[s] *= g;
                    break;
                }
                case Stage::eq3:
                {
                    auto& eq = eqs[(size_t) ei++];
                    const float l = dbToGain (st.lowDb), m = dbToGain (st.midDb), h = dbToGain (st.highDb);
                    for (int s = 0; s < n; ++s) out[s] = eq.process (out[s], l, m, h);
                    break;
                }
                case Stage::krush:
                    krushes[(size_t) ki++].process (out, n, st.k, rateMul, crushOffset);
                    break;
            }
        }

        // Sortie d'OBS vers le câble : écrêtage net à ±1
        // + coupure du souffle entre les phrases (désactivée par défaut, comme dans OBS)
        const float G = sp (2);
        const float threshold = G > 0.01f ? dbToGain (lerp (-60.0f, -30.0f, G)) : 0.0f;
        for (int s = 0; s < n; ++s)
        {
            float y = juce::jlimit (-1.0f, 1.0f, out[s]);
            if (threshold > 0.0f)
            {
                const bool open = gateEnv.process (in[s]) > threshold;
                gateGain += ((open ? 1.0f : 0.0f) - gateGain) * (open ? gateCoefOpen : gateCoefClose);
                y *= gateGain;
            }
            out[s] = y;
        }
    }

private:
    static std::vector<ParamSpec> makeSpecs (bool rateParam, const std::vector<Stage>& chain)
    {
        std::vector<ParamSpec> specs;
        specs.push_back (param ("boost", "Saturation", "Moins", "Encore plus", 0.5f, [] (float v)
        {
            const int db = juce::roundToInt (lerp (-20.0f, 20.0f, v));
            return db == 0 ? utf8 ("Comme OBS") : (db > 0 ? "+" : "") + juce::String (db) + " dB";
        }));

        float baseRate = 4.0f;
        for (auto& s : chain) if (s.type == Stage::krush) baseRate = s.k.lfoRate;

        if (rateParam)
            specs.push_back (param ("rate", "Vitesse du hachage", "Lente", "Rapide", 0.5f, [baseRate] (float v)
            {
                const float hz = baseRate * std::exp2 (lerp (-2.0f, 2.0f, v));
                return juce::String (hz, 1) + " Hz" + (std::abs (v - 0.5f) < 0.01f ? utf8 (" (comme OBS)") : juce::String());
            }));
        else
            specs.push_back (param ("grain", "Grain", "Plus propre", "Plus abîmé", 0.5f, [] (float v)
            {
                const int d = juce::roundToInt (lerp (-35.0f, 35.0f, v));
                return d == 0 ? utf8 ("Comme OBS") : (d > 0 ? "+" : "") + juce::String (d) + " %";
            }));

        specs.push_back (param ("gate", "Coupure du souffle", "Aucune (OBS)", "Forte", 0.0f, [] (float v)
        {
            return v <= 0.01f ? utf8 ("Désactivée") : utf8 ("Seuil ") + juce::String (juce::roundToInt (lerp (-60.0f, -30.0f, v))) + " dB";
        }));
        return specs;
    }

    std::vector<Stage> stages;
    bool hasRate;
    std::array<KrushLike, 2> krushes;
    std::array<ObsEq3, 2> eqs;
    EnvelopeFollower gateEnv;
    float gateGain = 1.0f, gateCoefOpen = 0.1f, gateCoefClose = 0.01f;
};

//==============================================================================
KrushSettings zbeulKrush()
{
    // Micro Zbeul light — preset « Bit Crush » modifié
    KrushSettings k;
    k.dryDb = -15.2f; k.wetDb = 18.0f;
    k.drive = 32.8f;  k.driveMod = 0.0f;
    k.crush = 46.0f;  k.crushMod = 52.0f;
    k.downsamp = 76.0f; k.downsampMod = 100.0f;
    k.filterType = 1; k.lowpassFreq = 4518.0f; k.lowpassRes = 0.0f; k.hipassFreq = 2124.0f; k.hipassRes = 0.3f;
    k.freqMod = 0.0f;
    k.lfoRate = 4.54f; k.waveform = 1;
    return k;
}

KrushSettings zbeulSpikeKrush()
{
    // Micro Zbeul light (variante) — preset « Spike The Krush » (Ry Manning)
    KrushSettings k;
    k.dryDb = -30.0f; k.wetDb = -2.5f;
    k.drive = 37.3f;  k.driveMod = 94.1f;
    k.crush = 65.8f;  k.crushMod = 46.0f;
    k.downsamp = 100.0f; k.downsampMod = 71.9f;
    k.filterType = 1; k.lowpassFreq = 20.0f; k.lowpassRes = 0.17f; k.hipassFreq = 357.0f; k.hipassRes = 0.0f;
    k.freqMod = 11.7f;
    k.lfoRate = 6.2f; k.waveform = 1;   // LFO synchronisé au tempo dans Krush : OBS n'en fournit pas, on prend sa vitesse libre
    return k;
}

KrushSettings talkiKrush()
{
    // Micro Talki — preset « Walkie Talkie » d'usine
    KrushSettings k;
    k.dryDb = -48.0f; k.wetDb = 0.0f;
    k.drive = 40.0f;  k.crush = 70.0f; k.downsamp = 0.0f;
    k.filterType = 0; k.lowpassFreq = 2000.0f; k.lowpassRes = 0.3f; k.hipassFreq = 80.0f; k.hipassRes = 0.0f;
    k.lfoRate = 2.67f; k.waveform = 0;
    return k;
}
} // namespace

//==============================================================================
std::vector<std::unique_ptr<Effect>> createObsEffects()
{
    std::vector<std::unique_ptr<Effect>> fx;

    fx.push_back (std::make_unique<ObsChain> ("obs_zbeul", "Zbeul light",
        "Ton réglage OBS « Micro Zbeul light » : voix écrasée à fond et hachée.",
        juce::Colour (0xffff3b6b),
        std::vector<Stage> { Stage::makeGain (30.0f), Stage::makeEq (20.0f, 20.0f, 20.0f),
                             Stage::makeKrush (zbeulKrush()), Stage::makeGain (30.0f) },
        true));

    fx.push_back (std::make_unique<ObsChain> ("obs_zbeul2", "Zbeul light (variante)",
        "Ta 2e source OBS « Zbeul light » (preset Spike The Krush) : encore plus détruite.",
        juce::Colour (0xffd61f8c),
        std::vector<Stage> { Stage::makeKrush (zbeulSpikeKrush()), Stage::makeGain (30.0f) },
        true));

    fx.push_back (std::make_unique<ObsChain> ("obs_talki", "Talki (OBS)",
        "Ton réglage OBS « Micro Talki » : talkie-walkie Krush poussé à +30 dB.",
        juce::Colour (0xffffc23d),
        std::vector<Stage> { Stage::makeKrush (talkiKrush()), Stage::makeGain (30.0f) },
        false));

    return fx;
}
