// Effets ajoutés en v1.1.

#include "EffectHelpers.h"
#include "DSPAdvanced.h"
#include "VoiceResynth.h"
#include "CustomChain.h"

using namespace vdsp;
using namespace fxhelp;

namespace
{
//==============================================================================
/** Coupures courtes réutilisables (micro-coupures réseau, pertes de bande…). */
struct Dropouts
{
    Random rng { 0x51ED5u };
    int remain = 0, timer = 0;
    float gain = 1.0f, floor = 0.0f, coef = 0.01f;

    void prepare (double fs) { coef = 1.0f - std::exp (-1.0f / (float) (fs * 0.002)); reset(); }
    void reset() { remain = 0; timer = 0; gain = 1.0f; }

    /** probability : chance de coupure toutes les 20 ms. */
    float next (double fs, float probability, float minSec, float maxSec, float depthFloor = 0.0f) noexcept
    {
        if (probability > 0.0f && --timer <= 0)
        {
            timer = (int) (fs * 0.02);
            if (remain <= 0 && rng.uni() < probability)
            {
                remain = (int) (fs * (minSec + rng.uni() * (maxSec - minSec)));
                floor = depthFloor;
            }
        }
        const float target = remain > 0 ? floor : 1.0f;
        if (remain > 0) --remain;
        gain += (target - gain) * coef;
        return gain;
    }
};

juce::String noteName (int midi)
{
    static const char* names[] = { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    return utf8 (names[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1);
}

//==============================================================================
class Telephone final : public Effect
{
public:
    Telephone()
        : Effect ("phone", utf8 ("Téléphone"),
                  utf8 ("Du vieux combiné au portable qui capte mal."),
                  juce::Colour (0xff5ad1c8),
                  { param ("epoch",   "Époque", "Années 50", "Portable pourri", 0.5f),
                    param ("network", "Réseau", "Parfait",   "Catastrophique", 0.35f) })
    {}

protected:
    void prepareEffect() override
    {
        cuts.prepare (fs);
        popDecay = std::exp (-1.0f / (float) (fs * 0.00006));
        noiseComp = std::sqrt ((float) fs / 48000.0f);       // même niveau de souffle à toutes les fréquences
        noiseLp.setLowPass (fs, 3400.0, 0.707);             // souffle dans la bande du téléphone
    }
    void resetEffect() override
    { os.reset();
        hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); peak.reset(); noiseLp.reset();
        holdPos = 0; held = 0; pop = 0; humPhase = 0; cuts.reset();
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float E = sp (0), R = sp (1);
        hp1.setHighPass (fs, lerp (450.0f, 300.0f, E), 0.707); hp2.setHighPass (fs, lerp (450.0f, 300.0f, E), 0.707);
        lp1.setLowPass  (fs, lerp (2600.0f, 3400.0f, E), 0.707); lp2.setLowPass (fs, lerp (2600.0f, 3400.0f, E), 0.707);
        peak.setPeak (fs, 1200.0, 2.0, lerp (7.0f, 0.0f, E));

        const float drive  = lerp (4.0f, 1.6f, E);
        const float makeup = lerp (0.55f, 0.85f, E);
        const int holdN    = std::max (1, juce::roundToInt (lerp (1.0f, (float) fs / 8000.0f, E)));
        const float levels = std::exp2 (lerp (15.0f, 6.0f, E) - 1.0f);
        const float analog = (1.0f - E) * R;
        const float digital = E * R;

        for (int s = 0; s < n; ++s)
        {
            float y = peak.process (hp2.process (hp1.process (in[s])));
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });

            if (++holdPos >= holdN) { holdPos = 0; held = y; }
            y = y * (1.0f - E) + held * E;
            y = std::round (y * levels) / levels;
            y = lp2.process (lp1.process (y));

            // Parasites analogiques : ronflette, craquements, souffle
            humPhase += 50.0f / (float) fs; if (humPhase >= 1) humPhase -= 1;
            y += analog * 0.012f * std::sin (kTwoPi * humPhase);
            // ~96 craquements par seconde au maximum, quelle que soit la fréquence d'échantillonnage
            if (rng.uni() < analog * 96.0f / (float) fs) pop = rng.bi() * analog * 0.4f;
            y += pop; pop *= popDecay;
            y += noiseLp.process (rng.bi()) * analog * 0.006f * noiseComp;

            // Parasites numériques : micro-coupures
            out[s] = y * cuts.next (fs, digital * digital * 0.15f, 0.02f, 0.12f);
        }
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    Biquad hp1, hp2, lp1, lp2, peak, noiseLp;
    float popDecay = 0.7f, noiseComp = 1.0f;
    Random rng { 0x7E1E7u };
    Dropouts cuts;
    int holdPos = 0; float held = 0, pop = 0, humPhase = 0;
};

//==============================================================================
class Cassette final : public Effect
{
public:
    Cassette()
        : Effect ("cassette", utf8 ("Cassette usée"),
                  utf8 ("Vieille bande : ça flotte, sature et souffle."),
                  juce::Colour (0xffd9a066),
                  { param ("wear", "Usure",   "Neuve", "Morte", 0.5f),
                    param ("hiss", "Souffle", "Aucun", "Fort",  0.4f) })
    {}

protected:
    void prepareEffect() override { line.prepare ((int) (fs * 0.03)); drops.prepare (fs); }
    void resetEffect() override
    { os.reset();
        line.reset(); lp.reset(); hp.reset(); hissHp.reset(); drops.reset();
        wow = 0; flutter = 0.3f; drift = 0; driftTarget = 0; driftTimer = 0;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float U = sp (0), H = sp (1);
        lp.setLowPass (fs, lerp (12000.0f, 3800.0f, U), 0.707);
        hp.setHighPass (fs, lerp (50.0f, 140.0f, U), 0.707);
        hissHp.setHighPass (fs, 2500.0, 0.707);

        const float base = (float) fs * 0.006f;
        const float wowDepth = (float) fs * 0.0018f * U;
        const float flutDepth = (float) fs * 0.00025f * U;
        const float drive = 1.0f + 3.0f * U;
        const float makeup = lerp (1.0f, 0.7f, U);
        const float driftCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.3));

        for (int s = 0; s < n; ++s)
        {
            wow += 0.55f / (float) fs;     if (wow >= 1) wow -= 1;
            flutter += 7.3f / (float) fs;  if (flutter >= 1) flutter -= 1;
            if (--driftTimer <= 0) { driftTarget = rng.bi(); driftTimer = (int) (fs * (0.3 + rng.uni())); }
            drift += (driftTarget - drift) * driftCoef;

            const float d = base + wowDepth * (0.5f + 0.5f * std::sin (kTwoPi * wow))
                                 + flutDepth * std::sin (kTwoPi * flutter)
                                 + drift * U * (float) fs * 0.0008f;
            line.push (in[s]);
            float y = line.read (d);
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });
            y = lp.process (hp.process (y));

            const float g = drops.next (fs, U > 0.3f ? (U - 0.3f) * (U - 0.3f) * 0.1f : 0.0f, 0.04f, 0.12f, 0.25f);
            out[s] = y * g + hissHp.process (rng.bi() * noiseScale()) * H * 0.02f;
        }
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    DelayLine line;
    Biquad lp, hp, hissHp;
    Random rng { 0xCA55E7u };
    Dropouts drops;
    float wow = 0, flutter = 0.3f, drift = 0, driftTarget = 0;
    int driftTimer = 0;
};

//==============================================================================
class Room final : public Effect
{
public:
    Room()
        : Effect ("room", utf8 ("Écho & réverb"),
                  utf8 ("De la salle de bain à la cathédrale, avec échos."),
                  juce::Colour (0xff8fa8ff),
                  { param ("size",   "Lieu",  "Salle de bain", utf8 ("Cathédrale").toRawUTF8(), 0.5f),
                    param ("echoes", "Échos", "Aucun",         "Montagne",   0.3f) })
    {}

protected:
    void prepareEffect() override
    {
        early.prepare (fs, 14.0f);
        echo.prepare ((int) (fs * 0.7));
        echoTap.prepare (fs, 0.06);
        reverb.setSampleRate (fs);
    }

    void resetEffect() override
    {
        early.reset(); echo.reset(); echoLp.reset(); reverb.reset();
        echoTap.reset ((float) fs * lerp (0.32f, 0.55f, sp (0)));
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float S = sp (0), E = sp (1);
        // petite pièce (salle de bain) : réflexions denses et brillantes, qui s'effacent quand le lieu grandit
        // (v1.11 : avant, un filtre en peigne à 4,5 ms qui sonnait « tuyau »)
        early.setShape (lerp (7.0f, 13.0f, S), lerp (0.45f, 0.25f, S), lerp (9000.0f, 5000.0f, S));
        const float earlyLevel = 0.7f * (1.0f - S) * (1.0f - S);
        const float echoTime = (float) fs * lerp (0.32f, 0.55f, S);
        const float echoFb = E * 0.55f, echoLevel = E * 0.8f;
        echoLp.setLowPass (fs, 3500.0, 0.707);

        for (int s = 0; s < n; ++s)
        {
            const float x = in[s];
            const float y = x + early.process (x) * earlyLevel;

            const float e = echoTap.read (echo, echoTime);
            echo.push (y + echoLp.process (e) * echoFb);
            out[s] = y + e * echoLevel;
        }

        juce::Reverb::Parameters rp;
        rp.roomSize = lerp (0.3f, 0.97f, S);
        rp.damping  = lerp (0.15f, 0.55f, S);
        rp.wetLevel = lerp (0.35f, 0.55f, S);
        rp.dryLevel = 0.75f;
        rp.width = 0.0f; rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processMono (out, n);
    }

private:
    SmallSpace early;
    DelayLine echo;
    CrossfadeTap echoTap;
    Biquad echoLp;
    StudioReverb reverb;     // réverbe FDN (plus dense, sans son métallique)
};

//==============================================================================
class Alien final : public Effect
{
public:
    Alien()
        : Effect ("alien", "Alien",
                  utf8 ("Elle ondule, métallique et un peu plus aiguë."),
                  juce::Colour (0xff7dff6a),
                  { param ("weird", "Étrangeté", "Léger", "Total",  0.6f),
                    param ("speed", "Vitesse",   "Lente", "Rapide", 0.5f) })
    {}

protected:
    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setDryUnvoiced (0.3f);
        setWetLatency (vr.getLatency());
        flanger.prepare ((int) (fs * 0.02));
    }
    void resetEffect() override   { vr.reset(); flanger.reset(); hp.reset(); lfo = 0; ring = 0; }

    void processWet (const float* in, float* out, int n) override
    {
        const float X = sp (0), V = sp (1);
        VoiceResynth::Voice v;
        v.pitchRatio = std::exp2 (lerp (0.0f, 5.0f, X) / 12.0f);
        v.formantRatio = std::exp2 (lerp (0.0f, 0.25f, X));        // petite tête d'extraterrestre
        vr.setVoices (&v, 1);
        vr.process (in, out, n);

        hp.setHighPass (fs, 150.0, 0.707);
        const float lfoInc = lerp (0.3f, 7.0f, V) / (float) fs;
        const float ringBase = lerp (80.0f, 420.0f, X);
        const float fb = 0.65f * X;

        for (int s = 0; s < n; ++s)
        {
            lfo += lfoInc; if (lfo >= 1) lfo -= 1;
            const float l = std::sin (kTwoPi * lfo);
            ring += ringBase * (1.0f + 0.5f * l) / (float) fs; if (ring >= 1) ring -= 1;

            const float p = out[s];
            const float y = p * (1.0f - X * 0.7f) + p * std::sin (kTwoPi * ring) * X * 1.2f;
            const float d = (float) fs * (0.002f + 0.004f * (0.5f + 0.5f * l));
            const float f = y + fb * flanger.read (d);
            flanger.push (f);
            out[s] = hp.process (f * 0.7f);
        }
    }

private:
    VoiceResynth vr;
    DelayLine flanger;
    Biquad hp;
    float lfo = 0, ring = 0;
};

//==============================================================================
class Angel final : public Effect
{
public:
    Angel()
        : Effect ("angel", "Ange",
                  utf8 ("Doublée une octave au-dessus, réverb lumineuse."),
                  juce::Colour (0xfffff3a8),
                  { param ("light", "Lumière", "Douce",  "Éclatante", 0.5f),
                    param ("space", "Espace",  "Proche", "Céleste",   0.5f) })
    {}

protected:
    void prepareEffect() override
    {
        vr.prepare (fs, 2);
        vr.setNoiseGain (0.0f);             // les voix doublées sont « pures » (le souffle reste dans ta voix)
        setWetLatency (vr.getLatency());
        dry.prepare (vr.getLatency() + 8);
        reverb.setSampleRate (fs);
    }
    void resetEffect() override { vr.reset(); dry.reset(); shelf.reset(); hp.reset(); reverb.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float L = sp (0), S = sp (1);
        VoiceResynth::Voice v[2];
        v[0].pitchRatio = 2.0f;                       // octave
        v[0].formantRatio = 1.12f;                    // un peu plus « petite », angélique (pas d'écureuil)
        v[0].gain = L * 0.6f;
        v[1] = v[0];
        v[1].pitchRatio = std::exp2 (19.0f / 12.0f);  // quinte au-dessus de l'octave
        v[1].gain = L * 0.25f;
        vr.setVoices (v, 2);
        vr.process (in, out, n);

        shelf.target.setHighShelf (fs, 3500.0, lerp (2.0f, 9.0f, L)); shelf.commit (n);
        hp.setHighPass (fs, 180.0, 0.707);
        const float lat = (float) vr.getLatency() + 1.0f;     // read (1) = dernier échantillon écrit
        for (int s = 0; s < n; ++s)
        {
            dry.push (in[s]);
            const float y = dry.read (lat) + out[s];          // ta voix (alignée) + les voix célestes
            out[s] = shelf.process (hp.process (y)) * 0.8f;
        }

        juce::Reverb::Parameters rp;
        rp.roomSize = 0.92f; rp.damping = 0.15f;
        rp.wetLevel = S * 0.6f; rp.dryLevel = 1.0f - S * 0.25f;
        rp.width = 0.0f; rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processMono (out, n);
    }

private:
    VoiceResynth vr;
    DelayLine dry;
    RampBiquad shelf;
    Biquad hp;
    StudioReverb reverb;     // réverbe FDN (plus dense, sans son métallique)
};

//==============================================================================
class InABox final : public Effect
{
public:
    InABox()
        : Effect ("box", utf8 ("Dans une boîte"),
                  utf8 ("Enfermée dans un carton, un casque, un placard."),
                  juce::Colour (0xffc49a6c),
                  { param ("size",   "Taille",      "Minuscule", "Grande",  0.4f),
                    param ("muffle", "Étouffement", "Clair",     "Étouffé", 0.5f) })
    {}

protected:
    // v1.11 : un vrai petit espace (réflexions denses + « son de carton » dans les médiums) au lieu
    // de trois filtres en peigne réinjectés, qui donnaient un son de tuyau métallique.
    void prepareEffect() override { space.prepare (fs, 12.0f); }
    void resetEffect() override   { space.reset(); lp.reset(); hp.reset(); boxy.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float T = sp (0), M = sp (1);
        space.setShape (lerp (2.2f, 9.0f, T), lerp (0.06f, 0.2f, T), lerp (5500.0f, 1800.0f, M));
        lp.target.setLowPass (fs, lerp (7000.0f, 1100.0f, M), 0.707); lp.commit (n);
        boxy.target.setPeak (fs, lerp (950.0f, 380.0f, T), 1.3, lerp (6.0f, 3.0f, M)); boxy.commit (n);
        hp.setHighPass (fs, 150.0, 0.707);
        const float direct = lerp (0.6f, 0.3f, M), wet = lerp (0.9f, 1.2f, T);

        for (int s = 0; s < n; ++s)
        {
            const float x = in[s];
            const float y = x * direct + space.process (x) * wet;
            out[s] = lp.process (boxy.process (hp.process (y)));
        }
    }

private:
    SmallSpace space;
    RampBiquad lp, boxy;
    Biquad hp;
};

//==============================================================================
class Station final : public Effect
{
public:
    Station()
        : Effect ("station", "Annonce de gare",
                  utf8 ("Haut-parleur de hall, avec « ding-dong »."),
                  juce::Colour (0xff6ec3ff),
                  { param ("hall",    "Hall",      "Petit",       "Immense", 0.6f),
                    param ("quality", "Qualité",   "Grésillante", "Claire",  0.5f),
                    param ("chime",   "Carillon",  "Aucun",       "Fort",    0.5f) })
    {}

protected:
    void prepareEffect() override { env.prepare (fs, 5.0f, 150.0f); reverb.setSampleRate (fs); }
    void resetEffect() override
    { os.reset();
        hp.reset(); lp.reset(); peak.reset(); env.reset(); reverb.reset();
        silent = (int) (fs * 10.0); secondNote = -1; tone1 = {}; tone2 = {};
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float H = sp (0), Q = sp (1), C = sp (2);
        hp.setHighPass (fs, lerp (650.0f, 280.0f, Q), 0.707);
        lp.setLowPass (fs, lerp (3000.0f, 6500.0f, Q), 0.707);
        peak.setPeak (fs, 2000.0, 1.5, lerp (8.0f, 3.0f, Q));
        const float drive = lerp (4.0f, 1.3f, Q);
        const float makeup = lerp (0.5f, 0.9f, Q);

        for (int s = 0; s < n; ++s)
        {
            const float e = env.process (in[s]);
            if (e < 0.01f) { if (silent < (1 << 30)) ++silent; }
            else
            {
                if (silent > (int) (fs * 1.5) && C > 0.02f)
                {
                    tone1.trigger (fs, 784.0f, 0.9f, 0.3f * C, true);   // sol
                    secondNote = (int) (fs * 0.35);                       // puis mi
                }
                silent = 0;
            }
            if (secondNote >= 0 && --secondNote < 0)
                tone2.trigger (fs, 659.0f, 1.1f, 0.3f * C, true);

            float y = lp.process (peak.process (hp.process (in[s])));
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });
            out[s] = y + tone1.next() + tone2.next();
        }

        juce::Reverb::Parameters rp;
        rp.roomSize = lerp (0.7f, 0.97f, H); rp.damping = 0.35f;
        rp.wetLevel = H * 0.6f; rp.dryLevel = 1.0f - H * 0.3f;
        rp.width = 0.0f; rp.freezeMode = 0.0f;
        reverb.setParameters (rp);
        reverb.processMono (out, n);
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    Biquad hp, lp, peak;
    EnvelopeFollower env;
    StudioReverb reverb;     // réverbe FDN (plus dense, sans son métallique)
    ToneBurst tone1, tone2;
    int silent = 0, secondNote = -1;
};

//==============================================================================
class SpaceRadio final : public Effect
{
public:
    SpaceRadio()
        : Effect ("space", "Radio de cosmonaute",
                  utf8 ("Un bip au début et à la fin de chaque phrase."),
                  juce::Colour (0xffb0b8ff),
                  { param ("quality", "Qualité",      "Lointaine", "Proche", 0.5f),
                    param ("beeps",   "Bips",         "Aucun",     "Forts",  0.6f),
                    param ("static",  "Grésillement", "Aucun",     "Fort",   0.4f) })
    {}

protected:
    void prepareEffect() override { env.prepare (fs, 5.0f, 120.0f); }
    void resetEffect() override
    { os.reset();
        hp1.reset(); hp2.reset(); lp1.reset(); lp2.reset(); noiseBp.reset(); env.reset();
        talking = false; offSamples = (int) (fs * 10.0); beep = {};
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float Q = sp (0), B = sp (1), G = sp (2);
        const double fl = lerp (500.0f, 300.0f, Q), fh = lerp (2400.0f, 3400.0f, Q);
        hp1.setHighPass (fs, fl, 0.707); hp2.setHighPass (fs, fl, 0.707);
        lp1.setLowPass (fs, fh, 0.707);  lp2.setLowPass (fs, fh, 0.707);
        noiseBp.setBandPass (fs, 1800.0, 0.7);
        const float drive = lerp (5.0f, 1.5f, Q);
        const float makeup = lerp (0.45f, 0.9f, Q);

        for (int s = 0; s < n; ++s)
        {
            const float e = env.process (in[s]);
            const bool was = talking;
            if (! talking && e > 0.02f) talking = true;
            else if (talking && e < 0.008f) talking = false;

            if (! talking && offSamples < (1 << 30)) ++offSamples;
            if (! was && talking)
            {
                if (offSamples > (int) (fs * 0.5) && B > 0.02f)
                    beep.trigger (fs, 2525.0f, 0.25f, B * 0.22f);
                offSamples = 0;
            }
            if (was && ! talking && B > 0.02f)
                beep.trigger (fs, 2475.0f, 0.25f, B * 0.22f);

            float y = hp2.process (hp1.process (in[s]));
            y = os.process (y, [drive, makeup] (float v) { return std::tanh (v * drive) * makeup; });
            y = lp2.process (lp1.process (y));
            const float hiss = noiseBp.process (rng.bi() * noiseScale()) * G * 0.3f * std::min (1.0f, e * 20.0f);
            out[s] = y + hiss + beep.next();
        }
    }

private:
    Oversampler4x os;     // saturation sans repliement de spectre
    Biquad hp1, hp2, lp1, lp2, noiseBp;
    EnvelopeFollower env;
    Random rng { 0x5BACEu };
    ToneBurst beep;
    bool talking = false;
    int offSamples = 0;
};

//==============================================================================
/** Retard d'une connexion : 0 à 2 s, éventuellement différent à chaque phrase. Le retard ne change
    que pendant un silence : plus de retard = le silence dure un peu plus, moins de retard = on saute
    du silence. Jamais de saut ni d'accélération au milieu d'un mot. */
class ConnectionDelay
{
public:
    void prepare (double rate)
    {
        fs = rate;
        size = 1; while (size < (int) (fs * 4.0)) size <<= 1;
        ring.assign ((size_t) size, 0.0f);
        blockLen = std::max (1, (int) (fs * 0.01));
        peaks.assign ((size_t) (size / blockLen + 2), 0.0f);
        envAtt = 1.0f - std::exp (-1.0f / (float) (fs * 0.005));
        envRel = 1.0f - std::exp (-1.0f / (float) (fs * 0.08));
        floorUp = 1.0f - std::exp (-1.0f / (float) (fs * 5.0));
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        std::fill (peaks.begin(), peaks.end(), 0.0f);
        wpos = 0; rpos = 0.0; want = 0.0; env = 0; outEnv = 0; floor = 0.001f; quietIn = 0; quietOut = 0; xfade = 0; jumpFrom = 0.0;
    }

    void process (float* io, int n, double baseDelay, float J) noexcept
    {
        if (J < 0.02f) want = baseDelay;
        for (int s = 0; s < n; ++s)
        {
            const float x = io[s];
            ring[(size_t) (wpos & (size - 1))] = x;
            const float a = std::abs (x);
            auto& pk = peaks[(size_t) ((wpos / blockLen) % (int64_t) peaks.size())];
            pk = (wpos % blockLen == 0) ? a : std::max (pk, a);
            ++wpos;

            env += (a - env) * (a > env ? envAtt : envRel);
            floor = env < floor ? env : floor + (env - floor) * floorUp;
            if (env < thr()) ++quietIn;
            else
            {
                if (quietIn > (int) (fs * 0.2) && J >= 0.02f)        // nouvelle phrase : nouveau retard
                    want = std::max (0.0, baseDelay * (1.0 + (double) J * 0.8 * (2.0 * rng.uni() - 1.0)));
                quietIn = 0;
            }

            const double actual = (double) wpos - 1.0 - rpos;
            if (want < 0.5 && actual < 0.5 && xfade <= 0)
            {
                rpos = (double) wpos;                // direct : la sortie = l'entrée, au bit près (prochain échantillon)
                outEnv += (a - outEnv) * (a > outEnv ? envAtt : envRel);
                quietOut = outEnv < thr() ? quietOut + 1 : 0;
                continue;
            }

            bool hold = false;
            if (xfade <= 0 && quietOut > (int) (fs * 0.05))
            {
                if (want > actual + 1.0) hold = true;              // le silence dure un peu plus
                else if (want < actual - 1.0)
                {
                    const double limit = (double) wpos - 1.0 - want;
                    double to = rpos;
                    while (to + blockLen <= limit && silent (to, to + blockLen)) to += blockLen;
                    if (to >= limit - 1.0) to = limit;
                    if (to > rpos + 0.5) { jumpFrom = rpos; rpos = to; xfade = (int) (fs * 0.01); }
                }
            }

            float y = readAt (rpos);
            if (xfade > 0)
            {
                const float t = (float) xfade / (float) (fs * 0.01);
                y = y * (1.0f - t) + readAt (jumpFrom) * t;
                jumpFrom += 1.0; --xfade;
            }
            if (! hold) rpos += 1.0;
            rpos = std::min (rpos, (double) wpos - 1.0);
            if ((double) wpos - rpos > (double) size - fs) rpos = (double) wpos - 1.0 - want;   // garde-fou

            const float ao = std::abs (y);
            outEnv += (ao - outEnv) * (ao > outEnv ? envAtt : envRel);
            quietOut = outEnv < thr() ? quietOut + 1 : 0;
            io[s] = y;
        }
    }

private:
    float thr() const noexcept { return std::max (0.0008f, floor * 3.0f); }
    float readAt (double pos) const noexcept
    {
        if (pos < 0.0) return 0.0f;
        const int64_t i = (int64_t) pos;
        const float f = (float) (pos - (double) i);
        const float a = ring[(size_t) (i & (size - 1))], b = ring[(size_t) ((i + 1) & (size - 1))];
        return a + (b - a) * f;
    }
    bool silent (double from, double to) const noexcept
    {
        const int64_t b0 = std::max<int64_t> (0, (int64_t) from / blockLen), b1 = (int64_t) to / blockLen;
        for (int64_t b = b0; b <= b1; ++b)
            if (b < wpos / blockLen && peaks[(size_t) (b % (int64_t) peaks.size())] > thr() * 1.5f) return false;
        return true;
    }

    double fs = 48000.0;
    std::vector<float> ring, peaks;
    int size = 1, blockLen = 480, quietIn = 0, quietOut = 0, xfade = 0;
    int64_t wpos = 0;
    double rpos = 0.0, want = 0.0, jumpFrom = 0.0;
    float env = 0, outEnv = 0, floor = 0.001f, envAtt = 0.01f, envRel = 0.001f, floorUp = 1.0e-5f;
    Random rng { 0xDE1A7u };
};

//==============================================================================
/** Connexion qui lag : imite les paquets perdus de Discord / Zoom (répétitions, robot, trous).
    v1.12.2 : le son est EXACTEMENT celui de la v1.11.1 (mêmes 3 curseurs, vérifié au bit près quand
    le retard est à « Direct »). En plus : Retard (0 à 2 s) et Retard variable (le retard change au
    hasard entre deux phrases, pendant un silence, jamais au milieu d'un mot). */
class Lag final : public Effect
{
public:
    Lag()
        : Effect ("lag", "Connexion qui lag",
                  utf8 ("Ta voix se hache, se répète et devient robotique."),
                  juce::Colour (0xffff4fd8),
                  { param ("conn",   "Connexion",      "Bonne",       "Catastrophique", 0.5f),
                    param ("length", "Durée des bugs", "Courts",      "Longs",          0.4f),
                    param ("style",  "Style",          utf8 ("Répétitions").toRawUTF8(), "Robot", 0.4f),
                    param ("delay",  "Retard",         "Direct", "2 s", 0.0f, [] (float v) { return fmtTime (delayMs (v)); }),
                    param ("jitter", "Retard variable", "Fixe", utf8 ("Très variable").toRawUTF8(), 0.0f,
                           [] (float v) { return v < 0.02f ? utf8 ("Fixe") : utf8 ("± ") + juce::String (juce::roundToInt (v * 80.0f)) + " %"; }) })
    {}

    static float delayMs (float v) { return 2000.0f * v * std::sqrt (v); }        // précis vers 0
    float getTailSeconds() const override { return delayMs (getParam (3)) * 0.001f * (1.0f + 0.8f * getParam (4)); }
    static juce::String fmtTime (float ms)
    {
        if (ms < 1.0f) return utf8 ("Direct");
        if (ms < 1000.0f) return juce::String (juce::roundToInt (ms)) + " ms";
        return juce::String (ms / 1000.0f, 1).replace (".", ",") + " s";
    }

protected:
    void prepareEffect() override
    {
        histSize = 1;
        while (histSize < (int) (fs * 0.2)) histSize <<= 1;
        hist.assign ((size_t) histSize, 0.0f);
        grain.assign ((size_t) (fs * 0.1) + 8, 0.0f);
        mixCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.002));
        delay.prepare (fs);
    }

    void resetEffect() override
    {
        std::fill (hist.begin(), hist.end(), 0.0f);
        lp.reset(); w = 0; holdPos = 0; held = 0;
        glitchRemain = 0; checkTimer = 0; mix = 0; grainLen = 0; grainPos = 0;
        delay.reset();
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float C = sp (0), L = sp (1), S = sp (2);
        lp.setLowPass (fs, lerp (7500.0f, 3000.0f, C), 0.707);
        const int holdN = 1 + (int) (C * C * 3.0f);
        const float levels = std::exp2 (lerp (15.0f, 7.0f, C) - 1.0f);
        const float prob = 0.003f + 0.22f * std::pow (C, 1.6f);
        const float repeatDecay = std::exp (-1.0f / (float) (fs * 0.15));

        for (int s = 0; s < n; ++s)
        {
            // Codec dégradé (toujours présent)
            if (++holdPos >= holdN) { holdPos = 0; held = in[s]; }
            float y = std::round (held * levels) / levels;
            y = lp.process (y);
            hist[(size_t) w] = y;
            w = (w + 1) & (histSize - 1);

            // Déclenchement d'un bug
            if (glitchRemain <= 0 && --checkTimer <= 0)
            {
                checkTimer = (int) (fs * 0.02);
                if (rng.uni() < prob) startGlitch (L, S);
            }

            float g = 0.0f;
            if (glitchRemain > 0)
            {
                --glitchRemain;
                if (type != silence)
                {
                    g = readGrain() * glitchGain;
                    if (type == repeat) glitchGain *= repeatDecay;
                }
                mix += (1.0f - mix) * mixCoef;
            }
            else
                mix += (0.0f - mix) * mixCoef;

            out[s] = y * (1.0f - mix) + g * mix;
        }

        // Retard (v1.12.2) : à « Direct » et « Fixe », la sortie n'est pas touchée (son v1.11.1 exact)
        delay.process (out, n, (double) delayMs (getParam (3)) * 0.001 * fs, getParam (4));
    }

private:
    enum Type { repeat, robot, silence };

    void startGlitch (float L, float S)
    {
        const float wRepeat = 0.2f + 0.8f * (1.0f - S);
        const float wRobot  = 0.8f * S;
        const float wSilent = 0.2f;
        const float r = rng.uni() * (wRepeat + wRobot + wSilent);
        type = r < wRepeat ? repeat : (r < wRepeat + wRobot ? robot : silence);

        const float sec = (type == robot) ? lerp (0.004f, 0.012f, rng.uni()) : lerp (0.02f, 0.06f, rng.uni());
        grainLen = std::min ((int) grain.size() - 2, std::max (32, (int) (fs * sec)));
        for (int i = 0; i < grainLen; ++i)
            grain[(size_t) i] = hist[(size_t) ((w - grainLen + i + histSize) & (histSize - 1))];

        grainPos = 0;
        glitchGain = type == robot ? 0.8f : 1.0f;
        glitchRemain = (int) (fs * lerp (0.04f, 0.4f, L) * (0.5f + rng.uni()));
    }

    float readGrain() noexcept
    {
        const int xf = std::max (4, std::min (grainLen / 4, (int) (fs * 0.002)));
        float v = grain[(size_t) grainPos];
        if (grainPos >= grainLen - xf)
        {
            const float t = (float) (grainPos - (grainLen - xf)) / (float) xf;
            v = v * (1.0f - t) + grain[(size_t) (grainPos - (grainLen - xf))] * t;
        }
        if (++grainPos >= grainLen) grainPos = xf;
        return v;
    }

    std::vector<float> hist, grain;
    int histSize = 8192, w = 0, holdPos = 0;
    float held = 0;
    Biquad lp;
    Random rng { 0x1A6u };
    Type type = repeat;
    int glitchRemain = 0, checkTimer = 0, grainLen = 0, grainPos = 0;
    float mix = 0, mixCoef = 0.01f, glitchGain = 1.0f;
    ConnectionDelay delay;
};


//==============================================================================
class Clones final : public Effect
{
public:
    Clones()
        : Effect ("clones", utf8 ("Armée de clones"),
                  utf8 ("Plusieurs copies de toi parlent en même temps."),
                  juce::Colour (0xff4fe0ff),
                  { choice ("count", "Nombre de clones", { "2", "3", "4", "5", "6", "7", "8" }, 2),
                    param  ("spread", "Écart", "Synchro", "Chaos", 0.5f) })
    {}

protected:
    // v1.9 : chaque clone est une voix resynthétisée (hauteur légèrement différente, son propre retard),
    // au lieu d'une copie passée dans un décaleur de hauteur : plus de son « dédoublé / métallique ».
    void prepareEffect() override
    {
        Random r (0xC10E5u);
        for (int i = 0; i < kMax; ++i)
        {
            detune[i] = r.bi();
            delayAmt[i] = r.uni();
            lfo[i] = r.uni();
            lfoRate[i] = 0.2f + r.uni() * 0.5f;
        }
        vr.prepare (fs, kMax, 80.0f);
        vr.setNoiseGain (0.35f);        // les consonnes sont déjà dans ta voix : un peu de souffle suffit
        setWetLatency (vr.getLatency());
        dry.prepare (vr.getLatency() + 8);
        fadeStep = 0.0f;
    }

    void resetEffect() override
    {
        vr.reset(); dry.reset();
        const int N = 2 + getSpec (0).toIndex (getParam (0));
        for (int i = 0; i < kMax; ++i) gain[i] = i < N ? 1.0f : 0.0f;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const int N = 2 + getSpec (0).toIndex (getParam (0));
        const float Sp = sp (1);
        // apparition / disparition en fondu (~40 ms) quand on change le nombre de clones
        const float step = (float) n / (float) (fs * 0.04);

        VoiceResynth::Voice v[kMax];
        float total = 1.0f;
        for (int i = 0; i < kMax; ++i)
        {
            lfo[i] += lfoRate[i] * (float) n / (float) fs;
            if (lfo[i] >= 1) lfo[i] -= 1;
            gain[i] += juce::jlimit (-step, step, (i < N ? 1.0f : 0.0f) - gain[i]);
            const float st = detune[i] * (0.15f + Sp * 1.6f) + 0.15f * Sp * std::sin (kTwoPi * lfo[i]);
            v[i].pitchRatio = std::exp2 (st / 12.0f);
            v[i].delayMs = 12.0f + delayAmt[i] * 60.0f * Sp;
            v[i].gain = gain[i];
            total += gain[i];
        }
        vr.setVoices (v, kMax);
        vr.process (in, out, n);

        const float norm = 1.0f / std::sqrt (total);
        const float lat = (float) vr.getLatency() + 1.0f;
        for (int s = 0; s < n; ++s)
        {
            dry.push (in[s]);
            out[s] = (dry.read (lat) + out[s]) * norm;      // toi (aligné) + tes clones
        }
    }

private:
    static constexpr int kMax = 8;
    VoiceResynth vr;
    DelayLine dry;
    float detune[kMax] {}, delayAmt[kMax] {}, lfo[kMax] {}, lfoRate[kMax] {}, gain[kMax] {};
    float fadeStep = 0.0f;
};

//==============================================================================
class Whisper final : public Effect
{
public:
    Whisper()
        : Effect ("whisper", "Chuchotement",
                  utf8 ("Sans cordes vocales : il ne reste que le souffle."),
                  juce::Colour (0xffc7d3e0),
                  { param ("breath",  "Souffle", "Doux", "Rauque", 0.5f),
                    param ("clarity", "Clarté",  "Flou", "Net",    0.6f) })
    {}

protected:
    // v1.9 : on garde exactement la forme de ta voix (le timbre, analysé toutes les 5 ms) mais on
    // remplace la vibration des cordes vocales par du souffle. Un vrai chuchotement, au lieu d'un
    // bruit filtré par bandes (qui grésillait et sonnait « robot »).
    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setDryUnvoiced (0.6f);         // « s », « ch », « t » : déjà chuchotés, on garde l'original (plus net)
        setWetLatency (vr.getLatency());
    }
    void resetEffect() override { vr.reset(); body.reset(); presence.reset(); top.reset(); hp.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float B = sp (0), Cl = sp (1);
        VoiceResynth::Voice v;
        v.formantRatio = 1.04f;          // en chuchotant, la bouche s'ouvre un peu plus
        vr.setVoices (&v, 1);
        vr.setBreath (1.0f - 0.12f * B); // « Rauque » : un soupçon de voix reste dans le souffle
        vr.process (in, out, n);

        body.target.setPeak (fs, 700.0, 0.7, lerp (-2.0f, 5.0f, B));           body.commit (n);
        presence.target.setPeak (fs, 3500.0, 0.8, lerp (-3.0f, 5.0f, Cl));     presence.commit (n);
        top.target.setHighShelf (fs, 8000.0, lerp (-12.0f, 0.0f, Cl));         top.commit (n);
        hp.setHighPass (fs, 160.0, 0.707);
        for (int s = 0; s < n; ++s)
            out[s] = top.process (presence.process (body.process (hp.process (out[s]))));
    }

private:
    VoiceResynth vr;
    RampBiquad body, presence, top;
    Biquad hp;
};

//==============================================================================
class ElectroVocoder final : public Effect
{
public:
    ElectroVocoder()
        : Effect ("vocoder", utf8 ("Vocodeur électro"),
                  utf8 ("Ta voix jouée par un synthé, façon french touch."),
                  juce::Colour (0xffff9b3d),
                  { makeNoteSpec(),
                    choice ("chord", "Accord", { "Note seule", "Octaves", "Quinte", "Majeur", "Mineur", "Sus4" }, 3),
                    param  ("bright", "Brillance", "Sombre", "Brillant", 0.6f) })
    {}

protected:
    void prepareEffect() override { voc.prepare (fs, 18, 120.0f, 8000.0f, 6.0f); lastNote = lastChord = -1; }
    void resetEffect() override
    {
        voc.reset(); shelf.reset(); sib.reset();
        for (int i = 0; i < 4; ++i) oscs[i].reset ((float) i * 0.27f);
        lastNote = lastChord = -1;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const int note  = 36 + getSpec (0).toIndex (getParam (0));
        const int chord = getSpec (1).toIndex (getParam (1));
        const float Br  = sp (2);

        if (note != lastNote || chord != lastChord)
        {
            static const int intervals[6][4] = { { 0, 0, 0, 0 }, { 0, 12, -12, 0 }, { 0, 7, 12, 0 },
                                                 { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 5, 7, 12 } };
            static const int counts[6] = { 1, 3, 3, 4, 4, 4 };
            numOsc = counts[chord];
            for (int i = 0; i < numOsc; ++i)
            {
                const float f = 440.0f * std::pow (2.0f, ((float) (note + intervals[chord][i]) - 69.0f) / 12.0f);
                oscs[i].setFrequency (fs, f * (1.0f + 0.002f * (float) i));
            }
            lastNote = note; lastChord = chord;
        }

        shelf.setHighShelf (fs, 3000.0, lerp (-6.0f, 8.0f, Br));
        voc.setRelease (lerp (40.0f, 15.0f, Br));
        sib.setHighPass (fs, 5000.0, 0.707);
        const float norm = 1.0f / std::sqrt ((float) numOsc);

        for (int s = 0; s < n; ++s)
        {
            float c = 0;
            for (int i = 0; i < numOsc; ++i) c += oscs[i].next();
            c = shelf.process (c * norm);
            out[s] = voc.process (in[s], c) * 5.0f + sib.process (in[s]) * 0.3f;
        }
    }

private:
    static ParamSpec makeNoteSpec()
    {
        ParamSpec p;
        p.id = "note"; p.name = "Note";
        p.steps = 25;                         // Do2 … Do4
        p.lowLabel = utf8 ("Grave (Do2)"); p.highLabel = utf8 ("Aigu (Do4)");
        p.defaultValue = 9.0f / 24.0f;        // La2
        p.format = [] (float v) { return noteName (36 + juce::roundToInt (v * 24.0f)); };
        return p;
    }

    Vocoder voc;
    SawOsc oscs[4];
    Biquad shelf, sib;
    int numOsc = 1, lastNote = -1, lastChord = -1;
};

//==============================================================================
class OldVoice final : public Effect
{
public:
    OldVoice()
        : Effect ("old", "Voix tremblante",
                  utf8 ("Papy ou mamie : tremblante, voilée, plus grave."),
                  juce::Colour (0xffd8b4fe),
                  { param ("age",    "Âge",         "Mûr",   "Centenaire", 0.6f),
                    param ("tremor", "Tremblement", "Léger", "Fort",       0.5f) })
    {}

protected:
    // v1.9 : le tremblement est appliqué à la HAUTEUR de la voix (comme un vrai tremblement des cordes
    // vocales), et le côté « voilé » vient d'un vrai souffle dans la voix. Avant : un bruit blanc ajouté
    // par-dessus (le grésillement de fond) et un décaleur de hauteur qui sonnait métallique.
    struct Tremor : VoiceResynth::PitchMapper
    {
        float age = 0.6f, tremor = 0.5f;
        Random rng { 0x01DFu };
        double phase = 0.0, lastT = -1.0;
        float rate = 5.5f, rateTarget = 5.5f, depth = 1.0f, depthTarget = 1.0f, jit = 0.0f;
        float map (float f0, float, double t) noexcept override
        {
            const double dt = lastT < 0 ? 0.005 : std::max (0.0, std::min (0.05, t - lastT));
            lastT = t;
            // le tremblement d'une voix âgée n'est pas régulier : vitesse et ampleur dérivent
            if (rng.uni() < (float) dt * 3.0f) { rateTarget = 4.5f + 2.5f * rng.uni(); depthTarget = 0.6f + 0.8f * rng.uni(); }
            rate  += (rateTarget  - rate)  * 0.02f;
            depth += (depthTarget - depth) * 0.02f;
            phase += dt * rate;
            phase -= std::floor (phase);
            jit = 0.85f * jit + 0.15f * rng.bi();                                       // petite irrégularité (jitter)
            const float cents = tremor * depth * 70.0f * (float) std::sin (2.0 * M_PI * phase)
                              + jit * age * 18.0f
                              - age * 150.0f;                                           // un peu plus grave
            return f0 * std::exp2 (cents / 1200.0f);
        }
        float amp() const noexcept { return (float) std::sin (2.0 * M_PI * phase) * depth; }
    };

    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setPitchMapper (&tremorMap);
        vr.setDryUnvoiced (0.6f);
        setWetLatency (vr.getLatency());
    }
    void resetEffect() override { vr.reset(); lp.reset(); hp.reset(); tremorMap.lastT = -1.0; ampSm = 0.0f; }

    void processWet (const float* in, float* out, int n) override
    {
        const float A = sp (0), Tr = sp (1);
        tremorMap.age = A;
        tremorMap.tremor = Tr;
        VoiceResynth::Voice v;
        v.formantRatio = lerp (1.0f, 0.96f, A);
        vr.setVoices (&v, 1);
        vr.setBreath (0.04f + 0.14f * A);     // un peu voilée (vrai souffle, mêlé à la voix — pas un bruit par-dessus)
        vr.setRoughness (0.25f + 0.6f * A);   // voix « cassée » : irrégularités d'une période à l'autre
        vr.process (in, out, n);

        lp.setLowPass (fs, lerp (7000.0f, 3800.0f, A), 0.707);
        hp.setHighPass (fs, 140.0, 0.707);
        // le volume tremble avec la hauteur (lissé : aucun craquement)
        const float target = 1.0f - Tr * 0.3f * (0.5f + 0.5f * tremorMap.amp());
        const float c = 1.0f - std::exp (-(float) n / (float) (fs * 0.01));
        for (int s = 0; s < n; ++s)
        {
            ampSm += (target - ampSm) * c / (float) n;
            out[s] = lp.process (hp.process (out[s])) * ampSm;
        }
    }

private:
    VoiceResynth vr;
    Tremor tremorMap;
    Biquad lp, hp;
    float ampSm = 0.0f;
};

//==============================================================================
/**
    Autotune (v1.9 : moteur d'analyse / resynthèse).
    - La hauteur est corrigée SEULE : le timbre de ta voix ne bouge pas, même pour une grosse correction.
    - La note visée est choisie avec une petite hystérésis (pas de va-et-vient entre deux notes).
    - À fond (« Robot »), chaque note est parfaitement plate, comme le hard-tune des rappeurs.
    - Les consonnes (s, ch, t…) repassent par la voix d'origine, sans traitement.
    - « Son studio » : compresseur + présence + air, pour un rendu « voix produite ».
*/
class AutoTune final : public Effect
{
public:
    AutoTune()
        : Effect ("autotune", "Autotune",
                  utf8 ("Cale ta voix sur les notes. À fond : effet robot."),
                  juce::Colour (0xff00e5a0),
                  { param  ("speed", "Correction", "Naturelle", "Robot", 0.9f, [] (float v)
                            { return v >= 0.995f ? utf8 ("Robot à fond") : percent (v); }),
                    choice ("key",   "Tonalité", { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" }, 0),
                    choice ("scale", "Gamme",    { "Chromatique", "Majeure", "Mineure" }, 0),
                    param  ("studio", "Son studio", "Brut", "Voix produite", 0.5f) })
    {}

protected:
    struct Tuner : VoiceResynth::PitchMapper
    {
        float C = 0.9f;
        int key = 0, scale = 0;
        bool voicedBefore = false;
        double lastT = -1.0;
        float note = 60.0f, corr = 0.0f;

        float map (float f0, float, double t) noexcept override
        {
            const double dt = lastT < 0 ? 0.005 : t - lastT;
            lastT = t;
            if (dt > 0.03) voicedBefore = false;               // nouvelle phrase / nouvelle syllabe
            const float midi = 69.0f + 12.0f * std::log2 (f0 / 440.0f);
            const float cand = nearestNote (midi, key, scale);
            // Temps de correction : ~400 ms (naturel) … 0 (robot : la note est imposée directement)
            const float retune = 0.4f * (1.0f - C) * (1.0f - C);
            const float coef = retune < 2.0e-4f ? 1.0f : 1.0f - std::exp (-(float) std::max (0.0, dt) / retune);
            if (! voicedBefore)
            {
                note = cand;
                corr = coef >= 1.0f ? note - midi : 0.0f;
            }
            else if (cand != note && std::abs (midi - note) - std::abs (midi - cand) > 0.15f)
                note = cand;
            voicedBefore = true;
            corr += ((note - midi) - corr) * coef;
            return f0 * std::exp2 (corr / 12.0f);
        }
    };

    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setPitchMapper (&tuner);
        vr.setDryUnvoiced (1.0f);
        setWetLatency (vr.getLatency());
        comp.prepare (fs);
        gate.prepare (fs);
        hp.setHighPass (fs, 80.0, 0.707);
        gated.assign ((size_t) 4096, 0.0f);
    }

    void resetEffect() override
    {
        vr.reset(); comp.reset(); gate.reset();
        hp.reset(); presence.reset(); air.reset();
        tuner.voicedBefore = false; tuner.lastT = -1.0;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const int key = getSpec (1).toIndex (getParam (1));
        const int scale = getSpec (2).toIndex (getParam (2));
        const float S = sp (3);
        tuner.C = sp (0);
        if (key != tuner.key || scale != tuner.scale)
        {
            tuner.key = key; tuner.scale = scale;
            tuner.voicedBefore = false;              // re-choisit la note dans la nouvelle gamme
        }

        // le compresseur « Son studio » remonterait le souffle : on le coupe d'autant avant l'analyse
        const float gateRange = 20.0f * S;
        for (int s = 0; s < n; ++s) gated[(size_t) s] = gate.process (in[s], gateRange);
        vr.process (gated.data(), out, n);

        // Son studio (toujours calculé : à 0 c'est transparent, et on évite un saut quand on monte le curseur)
        presence.target.setPeak (fs, 3800.0, 0.9, 4.5 * S);  presence.commit (n);
        air.target.setHighShelf (fs, 10000.0, 4.0 * S);      air.commit (n);
        const float thr = -24.0f - 6.0f * S, ratio = 1.0f + 3.0f * S;
        for (int s = 0; s < n; ++s)
        {
            float y = hp.process (out[s]);
            y = comp.process (y, thr, ratio);
            out[s] = air.process (presence.process (y));
        }
    }

private:
    static float nearestNote (float midi, int key, int scale)
    {
        static const bool major[12] = { 1,0,1,0,1,1,0,1,0,1,0,1 };
        static const bool minor[12] = { 1,0,1,1,0,1,0,1,1,0,1,0 };
        const int centre = (int) std::round (midi);
        float best = (float) centre, bestDist = 100.0f;
        for (int cand = centre - 6; cand <= centre + 6; ++cand)
        {
            const int degree = ((cand - key) % 12 + 12) % 12;
            const bool ok = scale == 0 || (scale == 1 ? major[degree] : minor[degree]);
            if (ok && std::abs ((float) cand - midi) < bestDist)
            {
                bestDist = std::abs ((float) cand - midi);
                best = (float) cand;
            }
        }
        return best;
    }

    VoiceResynth vr;
    Tuner tuner;
    Compressor comp;
    AutoGate gate;
    Biquad hp;
    RampBiquad presence, air;
    std::vector<float> gated;
};

//==============================================================================
class Gender final : public Effect
{
public:
    Gender()
        : Effect ("gender", utf8 ("Homme ↔ Femme"),
                  utf8 ("Hauteur et timbre : un changement plus crédible."),
                  juce::Colour (0xffff7eb6),
                  { param ("voice", "Voix",   "Plus masculine", "Plus féminine", 0.75f,
                           [] (float v) { const int st = juce::roundToInt (lerp (-7.0f, 7.0f, v));
                                          return st == 0 ? utf8 ("Neutre") : (st > 0 ? "+" : "") + juce::String (st) + utf8 (" demi-tons"); }),
                    param ("timbre", "Timbre", "Plus grave", "Plus aigu", 0.5f),
                    consonants() })
    {}

protected:
    // v1.9 : hauteur et timbre réglés séparément par le moteur d'analyse / resynthèse.
    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setDryUnvoiced (0.35f);
        setWetLatency (vr.getLatency());
    }
    void resetEffect() override { vr.reset(); }

    void processWet (const float* in, float* out, int n) override
    {
        const float G = sp (0), Tm = sp (1);
        VoiceResynth::Voice v;
        v.pitchRatio = std::pow (2.0f, lerp (-7.0f, 7.0f, G) / 12.0f);
        v.formantRatio = std::pow (2.0f, lerp (-0.25f, 0.25f, G) + lerp (-0.15f, 0.15f, Tm));
        vr.setVoices (&v, 1);
        vr.setCrispConsonants (sp (2));
        vr.process (in, out, n);
    }

private:
    VoiceResynth vr;
};

//==============================================================================
/**
    Naturel : ta voix telle quelle. Tout est neutre par défaut (le son sort exactement comme
    il entre), et chaque réglage ne s'active que si tu le bouges.
*/
class Natural final : public Effect
{
public:
    Natural()
        : Effect ("natural", "Naturel",
                  utf8 ("Ta voix telle quelle. Ajuste juste ce que tu veux."),
                  juce::Colour (0xff7cc4ff),
                  makeSpecs())
    {
        disableAutoLevel();
        setVolumeRange (-12.0f, 24.0f, true);     // c'est LE réglage de Naturel : jusqu'à +24 dB (le limiteur évite la saturation)
    }

    std::vector<Start> getStarts() const override
    {
        // Réglages sobres, au même niveau que ta voix (± 1 dB mesuré sur huit voix) ; le Volume n'est pas touché
        return { { utf8 ("Grave naturel"),     utf8 ("un peu plus basse, un peu plus ample"),
                   { { "pitch", 10.0f / 24.0f }, { "timbre", 0.35f }, { "bass", 0.583f }, { "mid", 0.458f }, { "comp", 0.2f } } },
                 { utf8 ("Voix plus claire"),  utf8 ("moins sourde, sans changer la hauteur"),
                   { { "bass", 0.375f }, { "mid", 0.5625f }, { "treble", 0.625f }, { "comp", 0.3f } } },
                 { utf8 ("Radio posée"),       utf8 ("ronde, régulière, souffle coupé"),
                   { { "pitch", 11.0f / 24.0f }, { "timbre", 0.45f }, { "bass", 0.625f }, { "mid", 0.542f }, { "treble", 0.5625f }, { "gate", 0.2f }, { "comp", 0.6f } } } };
    }

private:
    static std::vector<ParamSpec> makeSpecs()
    {
        auto withMarker = [] (ParamSpec p, const char* label) { p.markerPos = 0.5f; p.markerLabel = utf8 (label); return p; };

        auto pitch = param ("pitch", "Hauteur", "Plus grave", "Plus aigu", 0.5f, [] (float v)
        {
            const int st = juce::roundToInt (v * 24.0f) - 12;
            if (st == 0) return utf8 ("Normale");
            return (st > 0 ? "+" : "") + juce::String (st) + (std::abs (st) == 1 ? utf8 (" demi-ton") : utf8 (" demi-tons"));
        });
        pitch.steps = 25;

        auto timbre = param ("timbre", "Timbre", "Plus grosse", "Plus fine", 0.5f, [] (float v)
        {
            const int pc = juce::roundToInt ((v - 0.5f) * 200.0f);
            return pc == 0 ? utf8 ("Normal") : (pc > 0 ? "+" : "") + juce::String (pc) + " %";
        });

        auto db = [] (float v)
        {
            const int d = juce::roundToInt (lerp (-12.0f, 12.0f, v));
            return d == 0 ? utf8 ("0 dB") : (d > 0 ? "+" : "") + juce::String (d) + " dB";
        };
        auto offOr = [] (float v) { return v < 0.005f ? utf8 ("Désactivée") : percent (v); };

        return { withMarker (pitch, "0"),
                 withMarker (timbre, "Normal"),
                 withMarker (param ("bass",   "Graves",  "-12 dB", "+12 dB", 0.5f, db), "0"),
                 withMarker (param ("mid",    "Médiums", "-12 dB", "+12 dB", 0.5f, db), "0"),
                 withMarker (param ("treble", "Aigus",   "-12 dB", "+12 dB", 0.5f, db), "0"),
                 param ("gate", "Coupure du bruit", "Désactivée", "Forte", 0.0f, offOr),
                 param ("comp", "Voix égalisée",    "Désactivée", "Forte", 0.0f, offOr),
                 consonants() };
    }

protected:
    void prepareEffect() override
    {
        vr.prepare (fs);
        gate.prepare (fs);
        comp.prepare (fs);
        vCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.005));
        ratioCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.03));
        mixStep = (float) (1.0 / (fs * 0.03));
        secStep = (float) (1.0 / (fs * 0.02));
    }

    void resetEffect() override
    {
        vr.reset(); gate.reset(); comp.reset();
        low.reset(); mid.reset(); high.reset();
        eqMix   = eqActive()  ? 1.0f : 0.0f;
        gateMix = getParam (5) > 0.003f ? 1.0f : 0.0f;
        compMix = getParam (6) > 0.003f ? 1.0f : 0.0f;
        shiftMix = wantsShift() ? 1.0f : 0.0f;
        showLatency (wantsShift() ? vr.getLatency() : 0);
        ratio = targetRatio();
        vAmt = 0.0f;
        shiftIdle = shiftMix <= 0.0f;
        warm = 0;
    }

    void processWet (const float* in, float* out, int n) override
    {
        // --- Hauteur / timbre (PSOLA), seulement si l'un des deux n'est pas neutre ---
        const bool shiftOn = wantsShift();
        showLatency (shiftOn ? vr.getLatency() : 0);
        if (shiftOn || shiftMix > 0.0f)
        {
            if (shiftIdle)
            {
                vr.reset();
                shiftIdle = false;
                // le moteur repart de zéro : on attend qu'il soit rempli avant de fondre vers lui
                warm = vr.getLatency() + 16;
            }

            // v1.9 : hauteur / timbre par le moteur d'analyse / resynthèse (plus de PSOLA)
            const float formant = std::exp2 (lerp (-0.3f, 0.3f, sp (1)));
            // 1 quand le timbre est neutre, 0 dès qu'il est nettement décalé (continu : pas de saut)
            const float plain = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (std::log2 (formant)) / 0.03f);
            VoiceResynth::Voice v;
            v.pitchRatio = targetRatio();
            v.formantRatio = formant;
            vr.setVoices (&v, 1);
            // consonnes : voix d'origine (rien à décaler dans un « s » ou un « ch ») quand le timbre est neutre
            vr.setDryUnvoiced (plain);
            vr.setCrispConsonants (sp (7) * (1.0f - plain));
            vr.process (in, shifted.data(), n);

            for (int s = 0; s < n; ++s)
            {
                if (warm > 0) --warm;
                else shiftMix = shiftOn ? std::min (1.0f, shiftMix + mixStep) : std::max (0.0f, shiftMix - mixStep);
                out[s] = in[s] + (shifted[(size_t) s] - in[s]) * shiftMix;
            }

            if (! shiftOn && shiftMix <= 0.0f)
                shiftIdle = true;
        }
        else
        {
            std::copy (in, in + n, out);
        }

        // Chaque section s'allume / s'éteint en fondu (20 ms) : aucun clic quand un curseur
        // passe par sa position neutre, et sortie bit-exacte quand tout est au neutre.

        // --- Égaliseur (graves / médiums / aigus) ---
        bool eqWant = false;
        for (int p = 2; p <= 4; ++p)
            if (std::abs (getParam (p) - 0.5f) > 0.002f || std::abs (sp (p) - 0.5f) > 0.002f)
                eqWant = true;

        if (eqWant || eqMix > 0.0f)
        {
            low.target.setLowShelf   (fs, 180.0,  lerp (-12.0f, 12.0f, sp (2)));  low.commit (n);
            mid.target.setPeak       (fs, 1200.0, 0.8, lerp (-12.0f, 12.0f, sp (3)));  mid.commit (n);
            high.target.setHighShelf (fs, 5000.0, lerp (-12.0f, 12.0f, sp (4)));  high.commit (n);
            for (int s = 0; s < n; ++s)
            {
                const float wet = high.process (mid.process (low.process (out[s])));
                eqMix = eqWant ? std::min (1.0f, eqMix + secStep) : std::max (0.0f, eqMix - secStep);
                out[s] += (wet - out[s]) * eqMix;
            }
        }
        if (! eqWant && eqMix <= 0.0f) { low.reset(); mid.reset(); high.reset(); }

        // --- Coupure du bruit ---
        const float G = sp (5);
        const bool gateWant = getParam (5) > 0.003f || G > 0.003f;
        if (gateWant || gateMix > 0.0f)
        {
            const float threshold = dbToGain (lerp (-62.0f, -32.0f, G));
            const float floorGain = dbToGain (-12.0f - 30.0f * G);
            for (int s = 0; s < n; ++s)
            {
                const float wet = gate.process (out[s], threshold, floorGain);
                gateMix = gateWant ? std::min (1.0f, gateMix + secStep) : std::max (0.0f, gateMix - secStep);
                out[s] += (wet - out[s]) * gateMix;
            }
        }
        if (! gateWant && gateMix <= 0.0f) gate.reset();

        // --- Voix égalisée (compresseur + compensation) ---
        const float Cm = sp (6);
        const bool compWant = getParam (6) > 0.003f || Cm > 0.003f;
        if (compWant || compMix > 0.0f)
        {
            const float thr = lerp (-20.0f, -40.0f, Cm), r = 1.0f + 5.0f * Cm;
            for (int s = 0; s < n; ++s)
            {
                const float wet = comp.process (out[s], thr, r) * comp.getAutoMakeup();
                compMix = compWant ? std::min (1.0f, compMix + secStep) : std::max (0.0f, compMix - secStep);
                out[s] += (wet - out[s]) * compMix;
            }
        }
        if (! compWant && compMix <= 0.0f) comp.reset();
    }

private:
    bool eqActive() const noexcept
    {
        for (int p = 2; p <= 4; ++p)
            if (std::abs (getParam (p) - 0.5f) > 0.002f) return true;
        return false;
    }

    bool wantsShift() const noexcept
    {
        return getSpec (0).toIndex (getParam (0)) != 12 || std::abs (getParam (1) - 0.5f) > 0.004f;
    }

    float targetRatio() const noexcept
    {
        return std::exp2 ((float) (getSpec (0).toIndex (getParam (0)) - 12) / 12.0f);
    }

    VoiceResynth vr;
    std::vector<float> shifted = std::vector<float> (64, 0.0f);
    NoiseGate gate;
    Compressor comp;
    RampBiquad low, mid, high;
    float eqMix = 0.0f, gateMix = 0.0f, compMix = 0.0f, secStep = 0.001f;
    bool shiftIdle = true;
    int warm = 0;
    float shiftMix = 0.0f, mixStep = 0.001f, ratio = 1.0f, ratioCoef = 0.001f, vAmt = 0.0f, vCoef = 0.004f;
};
//==============================================================================
/**
    Écureuil (v1.11) : voix de dessin animé, aiguë ET expressive.
    - hauteur montée de 5 à 12 demi-tons, « petite tête » (timbre monté presque autant) ;
    - l'intonation est exagérée autour de ta hauteur moyenne : tes montées et descentes deviennent
      des montagnes russes (c'est ce qui fait « cartoon », plus que la hauteur seule).
*/
class Chipmunk final : public Effect
{
public:
    Chipmunk()
        : Effect ("chipmunk", utf8 ("Écureuil"),
                  utf8 ("Petit rongeur de dessin animé : aigu et expressif."),
                  juce::Colour (0xffffa94d),
                  { param ("size",   "Taille",  "Petit",  "Minuscule", 0.6f,
                           [] (float v) { return "+" + juce::String (juce::roundToInt (lerp (5.0f, 12.0f, v))) + juce::String::fromUTF8 (" demi-tons"); }),
                    param ("energy", "Énergie", "Calme",  "Surexcité", 0.5f) })
    {}

protected:
    struct Cartoon : VoiceResynth::PitchMapper
    {
        float energy = 0.5f, centre = 0.0f;       // hauteur moyenne (log2 Hz), suivie lentement
        double lastT = -1.0;
        float map (float f0, float voicing, double t) noexcept override
        {
            const float l = std::log2 (std::max (40.0f, f0));
            const double dt = lastT < 0 ? 1.0 : std::max (0.0, t - lastT);
            lastT = t;
            if (centre == 0.0f || dt > 2.0) centre = l;
            else if (voicing > 0.4f) centre += (l - centre) * 0.01f;          // ~0,5 s de mémoire
            const float k = 1.0f + 0.9f * energy;                              // ×1 … ×1,9 l'intonation
            return std::exp2 (centre + (l - centre) * k);
        }
    };

    void prepareEffect() override
    {
        vr.prepare (fs);
        vr.setPitchMapper (&cartoon);
        vr.setDryUnvoiced (0.15f);
        setWetLatency (vr.getLatency());
        shelf.setHighShelf (fs, 3500.0, 3.0);
        hp.setHighPass (fs, 180.0, 0.707);
    }
    void resetEffect() override { vr.reset(); shelf.reset(); hp.reset(); cartoon.centre = 0.0f; cartoon.lastT = -1.0; }

    void processWet (const float* in, float* out, int n) override
    {
        const float S = sp (0), E = sp (1);
        cartoon.energy = E;
        const float st = lerp (5.0f, 12.0f, S);
        VoiceResynth::Voice v;
        v.pitchRatio = std::exp2 (st / 12.0f);
        v.formantRatio = std::exp2 (st * 0.8f / 12.0f);         // petite tête, mais pas « hélium » pur
        vr.setVoices (&v, 1);
        vr.process (in, out, n);
        for (int s = 0; s < n; ++s)
            out[s] = shelf.process (hp.process (out[s]));
    }

private:
    VoiceResynth vr;
    Cartoon cartoon;
    Biquad shelf, hp;
};

//==============================================================================
/**
    Voix 8-bit (v1.11) : ta voix jouée par une console de jeu rétro.
    - le moteur d'analyse suit la note de ta voix, calée sur les demi-tons (curseur « Notes ») ;
    - un oscillateur carré (rapport cyclique 25 %, comme les consoles 8 bits) joue cette note, et un
      générateur de bruit « LFSR » remplace les consonnes ;
    - un vocodeur donne à ce son la forme de ta voix (on comprend ce que tu dis) ;
    - « Rétro » réduit la résolution (bits) et la fréquence d'échantillonnage, sans filtrer :
      les « escaliers » font partie du charme ;
    - « Arpège » : la note tourne en accord majeur très vite, le son typique des musiques de jeux.
*/
class Retro8 final : public Effect
{
public:
    Retro8()
        : Effect ("retro8", "Voix 8-bit",
                  utf8 ("Console de jeu rétro : son carré et arpèges."),
                  juce::Colour (0xff56e39f),
                  { param ("retro", "Rétro",  "Console", "Game Boy", 0.5f),
                    param ("notes", "Notes",         "Libres",  "Calées", 0.8f),
                    param ("arp",   "Arpège", "Aucun",   "Rapide",  0.0f) })
    {}

protected:
    void prepareEffect() override
    {
        vr.prepare (fs);
        setWetLatency (vr.getLatency());
        lag = vr.getLatency();
        int sz = 1; while (sz < lag + 4096) sz <<= 1;
        dry.assign ((size_t) sz, 0.0f); dryMask = sz - 1;
        // la note d'une image analysée correspond à l'entrée d'il y a (latence - « look ») : on garde
        // un petit historique des notes pour les caler sur la voix retardée
        hist.assign ((size_t) 512, Hist());
        voc.prepare (fs, 16, 150.0f, 7000.0f, 6.0f);
        voc.setRelease (12.0f);
        sib.setHighPass (fs, 4500.0, 0.707);
        dcBlock.setHighPass (fs, 30.0, 0.707);
        scratch.assign ((size_t) 4096, 0.0f);
        lvlAtt = 1.0f - std::exp (-1.0f / (float) (fs * 0.003));
        lvlRel = 1.0f - std::exp (-1.0f / (float) (fs * 0.12));
    }
    void resetEffect() override
    {
        vr.reset(); voc.reset(); sib.reset(); dcBlock.reset();
        std::fill (dry.begin(), dry.end(), 0.0f);
        for (auto& h : hist) h = Hist();
        pos = 0; histPos = 0; phase = 0; voicedSm = 0; noteSm = 0; holdPos = 0; held = 0; lfsr = 1; noiseVal = 1; noiseCount = 0;
        arpStep = 0; arpTimer = 0; lvl = 0; heldNorm = 1.0e-4f;
    }

    void processWet (const float* in, float* out, int n) override
    {
        const float R = sp (0), N = sp (1), A = sp (2);

        // 1) analyse (la resynthèse du moteur n'est pas utilisée : seulement sa détection de note)
        float* tmp = scratch.data();
        for (int off = 0; off < n; off += 4096)
        {
            const int m = std::min (4096, n - off);
            vr.process (in + off, tmp, m);
        }
        Hist h; h.f0 = vr.getLastF0(); h.v = vr.getLastVoicing(); h.at = pos + n;
        hist[(size_t) (histPos++ & 511)] = h;

        // note correspondant à la voix retardée de « lag » : image analysée (lag - look) plus tôt
        const int64_t want = pos + n - (lag - vr.getLookahead());
        Hist cur;
        for (int k = 1; k <= 511; ++k)
        {
            const auto& c = hist[(size_t) ((histPos - k) & 511)];
            if (c.at <= want) { cur = c; break; }
        }

        const int bits = juce::roundToInt (lerp (8.0f, 3.0f, R));
        const float levels = std::exp2 ((float) bits - 1.0f);
        const int holdN = std::max (1, juce::roundToInt ((float) fs / lerp (16000.0f, 6000.0f, R)));
        const float noiseRate = lerp (12000.0f, 5000.0f, R);
        const float smooth = 1.0f - std::exp (-1.0f / (float) (fs * lerp (0.03f, 0.002f, N)));
        const float vCoef = 1.0f - std::exp (-1.0f / (float) (fs * 0.01));
        const float arpRate = lerp (12.0f, 30.0f, A);
        static const int arpNotes[4] = { 0, 4, 7, 12 };

        // note visée (en demi-tons MIDI), calée selon « Notes »
        float target = noteSm;
        const bool voiced = cur.f0 > 0.0f && cur.v > 0.2f;
        if (voiced)
        {
            const float midi = 69.0f + 12.0f * std::log2 (cur.f0 / 440.0f);
            target = midi + (std::round (midi) - midi) * N;
            if (noteSm == 0.0f) noteSm = target;
        }

        for (int s = 0; s < n; ++s)
        {
            dry[(size_t) (pos & dryMask)] = in[s];
            const float x = dry[(size_t) ((pos - lag) & dryMask)];
            ++pos;

            voicedSm += ((voiced ? 1.0f : 0.0f) - voicedSm) * vCoef;
            noteSm += (target - noteSm) * (N >= 0.99f ? 1.0f : smooth);

            float note = noteSm;
            if (A > 0.01f)
            {
                if (--arpTimer <= 0) { arpStep = (arpStep + 1) & 3; arpTimer = (int) ((float) fs / arpRate); }
                note += (float) arpNotes[A > 0.5f ? arpStep : arpStep % 3];
            }
            const float f = 440.0f * std::exp2 ((note - 69.0f) / 12.0f);
            phase += f / (float) fs; if (phase >= 1) phase -= 1;
            const float pulse = phase < 0.25f ? 1.0f : -1.0f;              // carré 25 %

            // bruit des consoles : registre à décalage (LFSR 15 bits), cadencé à basse fréquence
            noiseCount += noiseRate / (float) fs;
            if (noiseCount >= 1.0f)
            {
                noiseCount -= 1.0f;
                const unsigned bit = ((lfsr >> 0) ^ (lfsr >> 1)) & 1u;
                lfsr = (lfsr >> 1) | (bit << 14);
                noiseVal = (lfsr & 1u) ? 1.0f : -1.0f;
            }
            const float carrier = pulse * voicedSm + noiseVal * (1.0f - voicedSm) * 0.7f;
            float y = voc.process (x, carrier) * 4.0f + sib.process (x) * 0.25f * (1.0f - voicedSm);

            // résolution et fréquence d'échantillonnage de console. Les « marches » sont calées sur le
            // niveau du moment (v1.11.1) : sinon, avec un micro normal (bien plus bas que 0 dBFS),
            // tout ce qui est plus faible qu'une marche tombait à zéro et la voix se coupait.
            const float a = std::abs (y);
            lvl += (a - lvl) * (a > lvl ? lvlAtt : lvlRel);
            const float norm = std::max (lvl * 1.4f, 1.0e-4f);
            if (++holdPos >= holdN) { holdPos = 0; held = y / norm; heldNorm = norm; }
            y = std::round (juce::jlimit (-1.0f, 1.0f, held) * levels) / levels * heldNorm;
            out[s] = dcBlock.process (y);
        }
    }

private:
    struct Hist { float f0 = 0, v = 0; int64_t at = -1; };
    VoiceResynth vr;
    Vocoder voc;
    Biquad sib, dcBlock;
    std::vector<float> dry, scratch;
    std::vector<Hist> hist;
    int64_t pos = 0, dryMask = 0;
    int histPos = 0, lag = 0, holdPos = 0, arpStep = 0, arpTimer = 0;
    float phase = 0, voicedSm = 0, noteSm = 0, held = 0, noiseVal = 1, noiseCount = 0;
    float lvl = 0, heldNorm = 1.0e-4f, lvlAtt = 0.01f, lvlRel = 0.001f;
    unsigned lfsr = 1;
};

} // namespace

//==============================================================================
std::vector<std::unique_ptr<Effect>> createExtraEffects()
{
    std::vector<std::unique_ptr<Effect>> fx;
    fx.push_back (std::make_unique<Lag>());
    fx.push_back (std::make_unique<Cassette>());
    fx.push_back (std::make_unique<Telephone>());
    fx.push_back (std::make_unique<SpaceRadio>());
    fx.push_back (std::make_unique<Station>());
    fx.push_back (std::make_unique<Room>());
    fx.push_back (std::make_unique<InABox>());
    fx.push_back (std::make_unique<Alien>());
    fx.push_back (std::make_unique<Angel>());
    fx.push_back (std::make_unique<Clones>());
    fx.push_back (std::make_unique<OldVoice>());
    fx.push_back (std::make_unique<Whisper>());
    fx.push_back (std::make_unique<Gender>());
    fx.push_back (std::make_unique<AutoTune>());
    fx.push_back (std::make_unique<Natural>());
    fx.push_back (std::make_unique<ElectroVocoder>());
    fx.push_back (std::make_unique<Chipmunk>());
    fx.push_back (std::make_unique<Retro8>());
    fx.push_back (createCustomEffect());
    return fx;
}
