#include "CustomChain.h"
#include "EffectHelpers.h"
#include "DSPAdvanced.h"
#include "VoiceResynth.h"

using namespace vdsp;
using namespace fxhelp;

namespace chain
{
//==============================================================================
// Description des briques
namespace
{
juce::String db (float v)      { const auto d = juce::roundToInt (v); return (d > 0 ? "+" : "") + juce::String (d) + " dB"; }
juce::String hz (float f)      { return f >= 1000.0f ? juce::String (f / 1000.0f, 1).replace (".", ",") + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; }
juce::String ms (float m)      { return m >= 1000.0f ? juce::String (m / 1000.0f, 2).replace (".", ",") + " s" : juce::String (juce::roundToInt (m)) + " ms"; }
float logMap (float v, float lo, float hi) { return lo * std::pow (hi / lo, v); }

std::vector<TypeInfo> buildInfos()
{
    auto mid = [] (ParamSpec p) { p.markerPos = 0.5f; p.markerLabel = "0"; return p; };
    std::vector<TypeInfo> t;
    t.push_back ({ Type::pitch, utf8 ("Hauteur & timbre"), utf8 ("Plus aigu ou plus grave, et taille de la « tête » (gros / petit)."),
                   { mid (param ("pitch", "Hauteur", "Grave", "Aigu", 0.5f, [] (float v) { const int s = juce::roundToInt (lerp (-12.0f, 12.0f, v)); return s == 0 ? utf8 ("Normale") : (s > 0 ? "+" : "") + juce::String (s) + utf8 (" demi-tons"); })),
                     mid (param ("formant", "Timbre", "Plus gros", "Plus petit", 0.5f, [] (float v) { const int s = juce::roundToInt (lerp (-100.0f, 100.0f, v)); return s == 0 ? utf8 ("Normal") : (s > 0 ? "+" : "") + juce::String (s) + " %"; })) } });
    t.push_back ({ Type::eq3, utf8 ("Égaliseur 3 bandes"), utf8 ("Graves, médiums et aigus (comme l'égaliseur d'OBS)."),
                   { mid (param ("low", "Graves", "-15 dB", "+15 dB", 0.5f, [] (float v) { return db (lerp (-15.0f, 15.0f, v)); })),
                     mid (param ("mid", utf8 ("Médiums").toRawUTF8(), "-15 dB", "+15 dB", 0.5f, [] (float v) { return db (lerp (-15.0f, 15.0f, v)); })),
                     mid (param ("high", "Aigus", "-15 dB", "+15 dB", 0.5f, [] (float v) { return db (lerp (-15.0f, 15.0f, v)); })) } });
    t.push_back ({ Type::filter, utf8 ("Filtre"), utf8 ("Ne garde que les graves, que les aigus, ou une bande (son de radio…)."),
                   { choice ("kind", "Type", { "Garde les graves", "Garde les aigus", "Garde une bande" }, 0),
                     param ("freq", utf8 ("Fréquence").toRawUTF8(), "60 Hz", "16 kHz", 0.6f, [] (float v) { return hz (logMap (v, 60.0f, 16000.0f)); }),
                     param ("reso", utf8 ("Résonance").toRawUTF8(), "Douce", "Pointue", 0.2f) } });
    t.push_back ({ Type::gain, utf8 ("Volume"), utf8 ("Monte ou baisse le son à cet endroit de la chaîne."),
                   { mid (param ("db", "Gain", "-24 dB", "+24 dB", 0.5f, [] (float v) { return db (lerp (-24.0f, 24.0f, v)); })) } });
    t.push_back ({ Type::distortion, utf8 ("Distorsion"), utf8 ("Sature la voix : de chaud à complètement cramé."),
                   { param ("drive", "Saturation", utf8 ("Légère").toRawUTF8(), utf8 ("Cramée").toRawUTF8(), 0.4f),
                     param ("tone", "Ton", "Sombre", "Brillant", 0.6f),
                     param ("mix", utf8 ("Mélange").toRawUTF8(), "Voix seule", "Distorsion seule", 1.0f) } });
    t.push_back ({ Type::crush, utf8 ("Bit-crush"), utf8 ("Son numérique abîmé : moins de bits, moins d'échantillons."),
                   { param ("bits", "Bits", "16 bits", "2 bits", 0.5f, [] (float v) { return juce::String (juce::roundToInt (lerp (16.0f, 2.0f, v))) + " bits"; }),
                     param ("rate", utf8 ("Échantillonnage").toRawUTF8(), "48 kHz", "2 kHz", 0.4f, [] (float v) { return hz (logMap (1.0f - v, 2000.0f, 48000.0f)); }) } });
    t.push_back ({ Type::echo, utf8 ("Écho"), utf8 ("Répétitions de ta voix."),
                   { param ("time", "Temps", "20 ms", "1 s", 0.45f, [] (float v) { return ms (logMap (v, 20.0f, 1000.0f)); }),
                     param ("fb", utf8 ("Répétitions").toRawUTF8(), "Une", "Beaucoup", 0.4f),
                     param ("mix", "Volume de l'écho", "Discret", "Fort", 0.35f) } });
    t.push_back ({ Type::reverb, utf8 ("Réverb"), utf8 ("Le lieu : de la petite pièce à la cathédrale."),
                   { param ("size", "Taille", "Petite", "Immense", 0.5f),
                     param ("damp", "Couleur", "Brillante", "Sombre", 0.4f),
                     param ("mix", "Volume de la réverb", "Discret", "Fort", 0.3f) } });
    t.push_back ({ Type::tremolo, utf8 ("Trémolo"), utf8 ("Le volume tremble (voix qui vibre, effet hélicoptère)."),
                   { param ("rate", "Vitesse", "1 Hz", "20 Hz", 0.35f, [] (float v) { return juce::String (logMap (v, 1.0f, 20.0f), 1).replace (".", ",") + " Hz"; }),
                     param ("depth", "Profondeur", "Faible", "Totale", 0.6f) } });
    t.push_back ({ Type::ring, utf8 ("Modulation en anneau"), utf8 ("Son métallique de robot ou d'extraterrestre."),
                   { param ("freq", utf8 ("Fréquence").toRawUTF8(), "20 Hz", "2 kHz", 0.35f, [] (float v) { return hz (logMap (v, 20.0f, 2000.0f)); }),
                     param ("mix", utf8 ("Mélange").toRawUTF8(), "Voix seule", "Anneau seul", 0.7f) } });
    t.push_back ({ Type::chorus, utf8 ("Chorus / flanger"), utf8 ("Voix doublée qui ondule (chorus) ou son d'avion (flanger)."),
                   { param ("rate", "Vitesse", "Lente", "Rapide", 0.3f),
                     param ("depth", "Profondeur", "Faible", "Forte", 0.5f),
                     param ("fb", utf8 ("Métal (flanger)").toRawUTF8(), "Chorus", "Flanger", 0.2f) } });
    t.push_back ({ Type::compressor, utf8 ("Compresseur"), utf8 ("Égalise le volume : les passages forts sont baissés (comme dans OBS)."),
                   { param ("thr", "Seuil", "-60 dB", "0 dB", 0.7f, [] (float v) { return db (lerp (-60.0f, 0.0f, v)); }),
                     param ("ratio", "Force", "1:1", "20:1", 0.3f, [] (float v) { return juce::String (logMap (v, 1.0f, 20.0f), 1).replace (".", ",") + ":1"; }),
                     param ("gain", "Gain de sortie", "0 dB", "+24 dB", 0.0f, [] (float v) { return db (lerp (0.0f, 24.0f, v)); }) } });
    t.push_back ({ Type::gate, utf8 ("Porte de bruit"), utf8 ("Coupe le micro quand tu ne parles pas (bruit de fond)."),
                   { param ("thr", "Seuil", "-80 dB", "-10 dB", 0.45f, [] (float v) { return db (lerp (-80.0f, -10.0f, v)); }) } });
    t.push_back ({ Type::limiter, utf8 ("Limiteur"), utf8 ("Plafond : le son ne dépasse jamais ce niveau."),
                   { param ("ceil", "Plafond", "-20 dB", "0 dB", 0.95f, [] (float v) { return db (lerp (-20.0f, 0.0f, v)); }) } });
    return t;
}

const std::vector<TypeInfo>& infos()
{
    static const std::vector<TypeInfo> all = buildInfos();
    return all;
}
} // namespace

const TypeInfo& info (Type t)  { return infos()[(size_t) juce::jlimit (0, (int) Type::count - 1, (int) t)]; }
int numTypes()                 { return (int) Type::count; }

BrickDesc makeBrick (Type t)
{
    BrickDesc b;
    b.type = t;
    for (auto& p : info (t).params) b.values.push_back (p.defaultValue);
    return b;
}

//==============================================================================
// Sauvegarde : clés dans [0, 1]
Desc fromState (const std::map<juce::String, float>& s)
{
    Desc d;
    auto get = [&s] (const juce::String& k, float def) { auto it = s.find (k); return it != s.end() ? it->second : def; };
    const int n = juce::jlimit (0, kMaxBricks, juce::roundToInt (get ("n", 0.0f) * 16.0f));
    for (int i = 0; i < n; ++i)
    {
        const auto pre = "m" + juce::String (i) + ".";
        const int t = (int) std::floor (get (pre + "t", -1.0f) * 32.0f);
        if (t < 0 || t >= (int) Type::count) continue;
        auto b = makeBrick ((Type) t);
        b.on = get (pre + "on", 1.0f) > 0.5f;
        for (size_t k = 0; k < b.values.size(); ++k)
            b.values[k] = juce::jlimit (0.0f, 1.0f, get (pre + "p" + juce::String ((int) k), b.values[k]));
        d.push_back (b);
    }
    return d;
}

void toState (const Desc& d, std::map<juce::String, float>& s)
{
    for (auto it = s.begin(); it != s.end();)
        it = (it->first == "n" || it->first.startsWithChar ('m')) ? s.erase (it) : std::next (it);
    const int n = std::min ((int) d.size(), kMaxBricks);
    s["n"] = (float) n / 16.0f;
    for (int i = 0; i < n; ++i)
    {
        const auto pre = "m" + juce::String (i) + ".";
        s[pre + "t"] = ((float) d[(size_t) i].type + 0.5f) / 32.0f;
        s[pre + "on"] = d[(size_t) i].on ? 1.0f : 0.0f;
        for (size_t k = 0; k < d[(size_t) i].values.size(); ++k)
            s[pre + "p" + juce::String ((int) k)] = d[(size_t) i].values[k];
    }
}

//==============================================================================
// Import OBS
std::vector<ObsSource> readObsScenes (const juce::File& file, juce::String& error)
{
    std::vector<ObsSource> out;
    if (file.getSize() > 50 * 1024 * 1024) { error = utf8 ("Fichier trop gros."); return out; }
    const auto root = juce::JSON::parse (file.loadFileAsString());
    auto* sources = root.getProperty ("sources", {}).getArray();
    if (sources == nullptr) { error = utf8 ("Ce fichier n'est pas une collection de scènes OBS (dossier obs-studio\\basic\\scenes)."); return out; }

    auto num = [] (const juce::var& o, const char* k, double def) { auto v = o.getProperty (k, def); return v.isVoid() ? def : (double) v; };
    auto toV = [] (double x, double lo, double hi) { return (float) juce::jlimit (0.0, 1.0, (x - lo) / (hi - lo)); };

    for (auto& src : *sources)
    {
        auto* filters = src.getProperty ("filters", {}).getArray();
        if (filters == nullptr || filters->isEmpty()) continue;
        ObsSource os;
        os.name = src.getProperty ("name", "?").toString();
        for (auto& f : *filters)
        {
            const auto id = f.getProperty ("id", {}).toString();
            const auto settings = f.getProperty ("settings", {});
            const bool enabled = (bool) f.getProperty ("enabled", true);
            const auto fname = f.getProperty ("name", id).toString();
            BrickDesc b;
            if (id == "gain_filter")
            {
                b = makeBrick (Type::gain);
                b.values[0] = toV (num (settings, "db", 0.0), -24.0, 24.0);
            }
            else if (id == "basic_eq_filter")
            {
                b = makeBrick (Type::eq3);
                b.values[0] = toV (num (settings, "low", 0.0), -15.0, 15.0);
                b.values[1] = toV (num (settings, "mid", 0.0), -15.0, 15.0);
                b.values[2] = toV (num (settings, "high", 0.0), -15.0, 15.0);
            }
            else if (id == "compressor_filter")
            {
                b = makeBrick (Type::compressor);
                b.values[0] = toV (num (settings, "threshold", -18.0), -60.0, 0.0);
                b.values[1] = (float) juce::jlimit (0.0, 1.0, std::log (std::max (1.0, num (settings, "ratio", 10.0))) / std::log (20.0));
                b.values[2] = toV (num (settings, "output_gain", 0.0), 0.0, 24.0);
            }
            else if (id == "limiter_filter")
            {
                b = makeBrick (Type::limiter);
                b.values[0] = toV (num (settings, "threshold", -6.0), -20.0, 0.0);
            }
            else if (id == "noise_gate_filter" || id == "expander_filter")
            {
                b = makeBrick (Type::gate);
                b.values[0] = toV (num (settings, id == "noise_gate_filter" ? "open_threshold" : "threshold", id == "noise_gate_filter" ? -26.0 : -40.0), -80.0, -10.0);
            }
            else
            {
                // suppression de bruit, VST, synchro… : pas d'équivalent fidèle
                if (id != "noise_suppress_filter" && id != "noise_suppress_filter_v2" && id != "invert_polarity_filter")
                    os.skipped.add (fname);
                continue;
            }
            b.on = enabled;
            if ((int) os.chain.size() < kMaxBricks) os.chain.push_back (b);
        }
        if (! os.chain.empty() || ! os.skipped.isEmpty()) out.push_back (os);
    }
    if (out.empty()) error = utf8 ("Aucune source de ce fichier n'a de filtre audio.");
    return out;
}
} // namespace chain

//==============================================================================
// DSP des briques
namespace
{
using chain::Type;

struct Brick
{
    explicit Brick (Type t) : type (t)
    {
        const auto& in = chain::info (t);
        for (auto& p : in.params) values.push_back (std::make_unique<std::atomic<float>> (p.defaultValue));
    }
    virtual ~Brick() = default;
    virtual void prepare (double sampleRate) { fs = sampleRate; }
    virtual void reset() {}
    virtual void process (float* x, int n) noexcept = 0;
    /** Retard ajouté par la brique (échantillons). */
    virtual int latency() const { return 0; }

    float v (int i) const noexcept { return values[(size_t) i]->load (std::memory_order_relaxed); }
    /** Coefficient de lissage pour une constante de temps donnée (même son à 44,1, 48 ou 96 kHz). */
    float smooth (double seconds) const noexcept { return (float) (1.0 - std::exp (-1.0 / (fs * seconds))); }

    /** Traite le bloc en passant en fondu quand la brique est activée ou coupée (pas de claquement). */
    void run (float* x, float* tmp, int n) noexcept
    {
        const bool wanted = on.load (std::memory_order_relaxed);
        if (first) { first = false; wet = wanted ? 1.0f : 0.0f; }
        if (! wanted && wet <= 0.0f) return;
        if (wanted && wet >= 1.0f) { process (x, n); return; }
        if (wanted && wet <= 0.0f && wait < 0) { reset(); wait = latency(); }     // rallumée : on repart à neuf

        std::copy (x, x + n, tmp);
        process (tmp, n);
        const float step = (float) (1.0 / (fs * 0.02));
        for (int s = 0; s < n; ++s)
        {
            if (wait > 0) --wait;                                                  // le temps que la brique ait du son à donner
            else wet = juce::jlimit (0.0f, 1.0f, wet + (wanted ? step : -step));
            x[s] += (tmp[s] - x[s]) * wet;
        }
        if (wet >= 1.0f || wet <= 0.0f) wait = -1;
    }

    Type type;
    double fs = 48000.0;
    std::atomic<bool> on { true };
    bool first = true;
    float wet = 1.0f;
    int wait = -1;
    std::vector<std::unique_ptr<std::atomic<float>>> values;
};

struct PitchBrick : Brick
{
    PitchBrick() : Brick (Type::pitch) {}
    void prepare (double r) override { Brick::prepare (r); vr.prepare (r); vr.setDryUnvoiced (0.3f); tmp.assign (64, 0.0f); }
    void reset() override { vr.reset(); }
    int latency() const override { return vr.getLatency(); }
    void process (float* x, int n) noexcept override
    {
        VoiceResynth::Voice voice;
        voice.pitchRatio = std::exp2 (lerp (-12.0f, 12.0f, v (0)) / 12.0f);
        voice.formantRatio = std::exp2 (lerp (-1.0f, 1.0f, v (1)) * 0.5f);
        vr.setVoices (&voice, 1);
        for (int off = 0; off < n; off += 64)
        {
            const int m = std::min (64, n - off);
            vr.process (x + off, tmp.data(), m);
            std::copy (tmp.begin(), tmp.begin() + m, x + off);
        }
    }
    VoiceResynth vr;
    std::vector<float> tmp;
};

struct EqBrick : Brick
{
    EqBrick() : Brick (Type::eq3) {}
    void reset() override { lo.reset(); mi.reset(); hi.reset(); }
    void process (float* x, int n) noexcept override
    {
        lo.target.setLowShelf (fs, 250.0, lerp (-15.0f, 15.0f, v (0))); lo.commit (n);
        mi.target.setPeak (fs, 1200.0, 0.7, lerp (-15.0f, 15.0f, v (1))); mi.commit (n);
        hi.target.setHighShelf (fs, 4500.0, lerp (-15.0f, 15.0f, v (2))); hi.commit (n);
        for (int s = 0; s < n; ++s) x[s] = hi.process (mi.process (lo.process (x[s])));
    }
    RampBiquad lo, mi, hi;
};

struct FilterBrick : Brick
{
    FilterBrick() : Brick (Type::filter) {}
    void reset() override { f1.reset(); f2.reset(); }
    void process (float* x, int n) noexcept override
    {
        const int kind = juce::roundToInt (v (0) * 2.0f);
        const double f = std::min (60.0 * std::pow (16000.0 / 60.0, (double) v (1)), fs * 0.45);
        const double q = 0.6 + 7.0 * v (2) * v (2);
        for (auto* b : { &f1, &f2 })
        {
            if (kind == 0) b->target.setLowPass (fs, f, q);
            else if (kind == 1) b->target.setHighPass (fs, f, q);
            else b->target.setBandPass (fs, f, q);
            b->commit (n);
        }
        for (int s = 0; s < n; ++s) x[s] = f2.process (f1.process (x[s]));
    }
    RampBiquad f1, f2;
};

struct GainBrick : Brick
{
    GainBrick() : Brick (Type::gain) {}
    void process (float* x, int n) noexcept override
    {
        const float target = dbToGain (lerp (-24.0f, 24.0f, v (0))), k = smooth (0.0104);
        if (g < 0.0f) g = target;
        for (int s = 0; s < n; ++s) { g += (target - g) * k; x[s] *= g; }
    }
    void reset() override { g = -1.0f; }        // démarre directement au bon volume
    float g = -1.0f;
};

struct DistortionBrick : Brick
{
    DistortionBrick() : Brick (Type::distortion) {}
    void reset() override { tone.reset(); over.reset(); std::fill (std::begin (dry), std::end (dry), 0.0f); pos = 0; }
    void process (float* x, int n) noexcept override
    {
        const float drive = dbToGain (lerp (0.0f, 36.0f, v (0)));
        const float makeup = std::pow (drive, -0.85f);
        const float mix = v (2);
        tone.target.setLowPass (fs, std::min (fs * 0.45, 1000.0 * std::pow (16.0, (double) v (1))), 0.707); tone.commit (n);
        for (int s = 0; s < n; ++s)
        {
            // Saturation calculée à 4 fois la fréquence : pas de sifflements parasites (repliement)
            const float d = tone.process (over.process (x[s], [drive] (float u) { return std::tanh (u * drive); }) * makeup * 1.2f);
            dry[pos] = x[s];
            pos = (pos + 1) % kDelay;                       // la voix seule attend autant que la version saturée
            x[s] = dry[pos] * (1.0f - mix) + d * mix;
        }
    }
    int latency() const override { return kDelay - 1; }
    static constexpr int kDelay = 25;
    RampBiquad tone;
    Oversampler4x over;
    float dry[kDelay] {};
    int pos = 0;
};

struct CrushBrick : Brick
{
    CrushBrick() : Brick (Type::crush) {}
    void reset() override { held = 0; pos = 0; lvl = 0; }
    void process (float* x, int n) noexcept override
    {
        const float levels = std::exp2 (lerp (16.0f, 2.0f, v (0)) - 1.0f);
        const float rate = 2000.0f * std::pow (24.0f, 1.0f - v (1));
        const float step = rate / (float) fs, up = smooth (0.0004), down = smooth (0.0417);
        for (int s = 0; s < n; ++s)
        {
            const float a = std::abs (x[s]);
            lvl += (a - lvl) * (a > lvl ? up : down);
            pos += step;
            if (pos >= 1.0f) { pos -= 1.0f; held = x[s]; norm = std::max (lvl * 1.4f, 1.0e-4f); }
            x[s] = std::round (juce::jlimit (-1.0f, 1.0f, held / norm) * levels) / levels * norm;   // marches calées sur le niveau
        }
    }
    float held = 0, pos = 0, lvl = 0, norm = 1.0e-4f;
};

struct EchoBrick : Brick
{
    EchoBrick() : Brick (Type::echo) {}
    void prepare (double r) override { Brick::prepare (r); line.prepare ((int) (r * 1.1) + 8); }
    void reset() override { line.reset(); lp.reset(); d = -1.0f; }
    void process (float* x, int n) noexcept override
    {
        const float target = (float) fs * 0.02f * std::pow (50.0f, v (0));
        if (d < 0) d = target;
        const float fb = 0.85f * v (1), mix = v (2) * 1.2f;
        lp.setLowPass (fs, 6000.0, 0.707);
        const float glide = smooth (0.0417);
        for (int s = 0; s < n; ++s)
        {
            d += (target - d) * glide;
            const float e = line.readHermite (d);
            line.push (x[s] + lp.process (e) * fb);
            x[s] += e * mix;
        }
    }
    DelayLine line;
    Biquad lp;
    float d = -1.0f;
};

struct ReverbBrick : Brick
{
    ReverbBrick() : Brick (Type::reverb) {}
    void prepare (double r) override { Brick::prepare (r); rev.setSampleRate (r); wet.assign (64, 0.0f); }
    void reset() override { rev.reset(); }
    void process (float* x, int n) noexcept override
    {
        StudioReverb::Parameters p;
        p.roomSize = lerp (0.2f, 0.97f, v (0));
        p.damping = v (1);
        p.wetLevel = 1.0f; p.dryLevel = 0.0f;
        rev.setParameters (p);
        const float mix = v (2) * 1.3f;
        for (int off = 0; off < n; off += 64)
        {
            const int m = std::min (64, n - off);
            std::copy (x + off, x + off + m, wet.begin());
            rev.processMono (wet.data(), m);
            for (int s = 0; s < m; ++s) x[off + s] += wet[(size_t) s] * mix;
        }
    }
    StudioReverb rev;
    std::vector<float> wet;
};

struct TremoloBrick : Brick
{
    TremoloBrick() : Brick (Type::tremolo) {}
    void reset() override { ph = 0; }
    void process (float* x, int n) noexcept override
    {
        const float inc = std::pow (20.0f, v (0)) / (float) fs, depth = v (1);
        for (int s = 0; s < n; ++s)
        {
            ph += inc; if (ph >= 1) ph -= 1;
            x[s] *= 1.0f - depth * 0.5f * (1.0f - std::cos (kTwoPi * ph));
        }
    }
    float ph = 0;
};

struct RingBrick : Brick
{
    RingBrick() : Brick (Type::ring) {}
    void reset() override { ph = 0; }
    void process (float* x, int n) noexcept override
    {
        const float inc = 20.0f * std::pow (100.0f, v (0)) / (float) fs, mix = v (1);
        for (int s = 0; s < n; ++s)
        {
            ph += inc; if (ph >= 1) ph -= 1;
            x[s] = x[s] * (1.0f - mix) + x[s] * std::sin (kTwoPi * ph) * mix * 1.4f;
        }
    }
    float ph = 0;
};

struct ChorusBrick : Brick
{
    ChorusBrick() : Brick (Type::chorus) {}
    void prepare (double r) override { Brick::prepare (r); line.prepare ((int) (r * 0.04) + 8); }
    void reset() override { line.reset(); ph = 0; fbState = 0; }
    void process (float* x, int n) noexcept override
    {
        const float rate = 0.1f * std::pow (50.0f, v (0));
        const float flanger = v (2);
        const float base = (float) fs * lerp (0.012f, 0.002f, flanger);
        const float depth = (float) fs * lerp (0.0005f, 0.008f, v (1)) * lerp (1.0f, 0.4f, flanger);
        const float fb = 0.85f * flanger;
        for (int s = 0; s < n; ++s)
        {
            ph += rate / (float) fs; if (ph >= 1) ph -= 1;
            const float d = base + depth * 0.5f * (1.0f + std::sin (kTwoPi * ph));
            const float y = line.readHermite (d);
            line.push (x[s] + y * fb);
            x[s] = (x[s] + y) * 0.7f;
        }
    }
    DelayLine line;
    float ph = 0, fbState = 0;
};

struct CompressorBrick : Brick
{
    CompressorBrick() : Brick (Type::compressor) {}
    void prepare (double r) override { Brick::prepare (r); att = std::exp (-1.0f / (float) (r * 0.005)); rel = std::exp (-1.0f / (float) (r * 0.12)); }
    void reset() override { envDb = -120.0f; }
    void process (float* x, int n) noexcept override
    {
        const float thr = lerp (-60.0f, 0.0f, v (0)), ratio = std::pow (20.0f, v (1)), makeup = lerp (0.0f, 24.0f, v (2));
        for (int s = 0; s < n; ++s)
        {
            const float lev = 20.0f * std::log10 (std::abs (x[s]) + 1.0e-9f);
            envDb = lev > envDb ? att * envDb + (1 - att) * lev : rel * envDb + (1 - rel) * lev;
            const float over = envDb - thr;
            const float gr = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
            x[s] *= dbToGain (makeup - gr);
        }
    }
    float envDb = -120.0f, att = 0.99f, rel = 0.999f;
};

struct GateBrick : Brick
{
    GateBrick() : Brick (Type::gate) {}
    void prepare (double r) override { Brick::prepare (r); env.prepare (r, 2.0f, 60.0f); openC = 1.0f - std::exp (-1.0f / (float) (r * 0.002)); closeC = 1.0f - std::exp (-1.0f / (float) (r * 0.12)); }
    void reset() override { g = 0; env.env = 0; hold = 0; }
    void process (float* x, int n) noexcept override
    {
        const float thr = dbToGain (lerp (-80.0f, -10.0f, v (0)));
        for (int s = 0; s < n; ++s)
        {
            const float e = env.process (x[s]);
            if (e > thr) hold = (int) (fs * 0.15);
            const bool open = hold > 0 && hold--;
            g += ((open ? 1.0f : 0.0f) - g) * (open ? openC : closeC);
            x[s] *= g;
        }
    }
    EnvelopeFollower env;
    float g = 0, openC = 0.01f, closeC = 0.001f;
    int hold = 0;
};

struct LimiterBrick : Brick
{
    LimiterBrick() : Brick (Type::limiter) {}
    void prepare (double r) override { Brick::prepare (r); rel = std::exp (-1.0f / (float) (r * 0.08)); }
    void reset() override { g = 1.0f; }
    void process (float* x, int n) noexcept override
    {
        const float ceil = dbToGain (lerp (-20.0f, 0.0f, v (0)));
        for (int s = 0; s < n; ++s)
        {
            const float a = std::abs (x[s]);
            const float want = a * g > ceil ? ceil / std::max (a, 1.0e-9f) : 1.0f;
            g = want < g ? want : rel * g + (1.0f - rel) * want;
            x[s] = juce::jlimit (-ceil, ceil, x[s] * g);
        }
    }
    float g = 1.0f, rel = 0.999f;
};

std::unique_ptr<Brick> makeDsp (Type t)
{
    switch (t)
    {
        case Type::pitch:      return std::make_unique<PitchBrick>();
        case Type::eq3:        return std::make_unique<EqBrick>();
        case Type::filter:     return std::make_unique<FilterBrick>();
        case Type::gain:       return std::make_unique<GainBrick>();
        case Type::distortion: return std::make_unique<DistortionBrick>();
        case Type::crush:      return std::make_unique<CrushBrick>();
        case Type::echo:       return std::make_unique<EchoBrick>();
        case Type::reverb:     return std::make_unique<ReverbBrick>();
        case Type::tremolo:    return std::make_unique<TremoloBrick>();
        case Type::ring:       return std::make_unique<RingBrick>();
        case Type::chorus:     return std::make_unique<ChorusBrick>();
        case Type::compressor: return std::make_unique<CompressorBrick>();
        case Type::gate:       return std::make_unique<GateBrick>();
        case Type::limiter:    return std::make_unique<LimiterBrick>();
        case Type::count:      break;
    }
    return std::make_unique<GainBrick>();
}

struct Chain
{
    std::vector<std::unique_ptr<Brick>> bricks;
    double fs = 0.0;
};

//==============================================================================
class CustomEffect final : public Effect, public CustomEffectApi
{
public:
    CustomEffect()
        : Effect ("custom", utf8 ("Mon effet"),
                  utf8 ("Empile hauteur, écho, distorsion… dans ton ordre."),
                  juce::Colour (0xff4fd1c5), {})
    {
        disableDosage();
        disableAutoLevel();     // c'est toi qui règles le volume (brique Volume, compresseur…)
        desc = defaultDesc();
    }

    ~CustomEffect() override
    {
        delete active.exchange (nullptr);
        for (auto& g : garbage) delete g.chain;      // (le fil audio est arrêté : plus personne ne s'en sert)
    }

    static chain::Desc defaultDesc()
    {
        chain::Desc d;
        d.push_back (chain::makeBrick (Type::eq3));
        return d;
    }

    bool hasExtraState() const override { return true; }
    void saveExtraState (std::map<juce::String, float>& s) const override
    {
        const juce::SpinLock::ScopedLockType sl (descLock);
        chain::toState (desc, s);
    }
    void loadExtraState (const std::map<juce::String, float>& s) override
    {
        auto d = chain::fromState (s);
        if (s.find ("n") == s.end()) d = defaultDesc();
        setDesc (d);
    }

    chain::Desc getDesc() const override
    {
        const juce::SpinLock::ScopedLockType sl (descLock);
        return desc;
    }

    void setDesc (const chain::Desc& d) override
    {
        {
            const juce::SpinLock::ScopedLockType sl (descLock);
            desc = d;
            if ((int) desc.size() > chain::kMaxBricks) desc.resize ((size_t) chain::kMaxBricks);
        }
        rebuild();
    }

    void setBrickValue (int b, int p, float v) override
    {
        {
            const juce::SpinLock::ScopedLockType sl (descLock);
            if (b < 0 || b >= (int) desc.size() || p < 0 || p >= (int) desc[(size_t) b].values.size()) return;
            desc[(size_t) b].values[(size_t) p] = juce::jlimit (0.0f, 1.0f, v);
        }
        if (auto* c = active.load())
            if (b < (int) c->bricks.size() && p < (int) c->bricks[(size_t) b]->values.size())
                c->bricks[(size_t) b]->values[(size_t) p]->store (juce::jlimit (0.0f, 1.0f, v));
    }

    void setBrickOn (int b, bool on) override
    {
        {
            const juce::SpinLock::ScopedLockType sl (descLock);
            if (b < 0 || b >= (int) desc.size()) return;
            desc[(size_t) b].on = on;
        }
        if (auto* c = active.load())
            if (b < (int) c->bricks.size()) { c->bricks[(size_t) b]->on = on; tellLatency (*c); }
    }

    void collectGarbage() override
    {
        // Une chaîne retirée est libérable quand le fil audio a fini au moins un bloc depuis son retrait
        // (il ne peut plus la reprendre) et qu'elle n'est pas en train de s'effacer en fondu.
        const auto done = audioGen.load();
        for (auto it = garbage.begin(); it != garbage.end();)
        {
            const bool used = it->chain == inUse[0].load() || it->chain == inUse[1].load();
            if (! running.load() || (done > it->gen + 1 && ! used)) { delete it->chain; it = garbage.erase (it); }
            else ++it;
        }
    }

protected:
    void prepareEffect() override
    {
        preparedFs = fs;
        running = false;            // (préparation : le fil audio est arrêté)
        current = fading = nullptr;
        inUse[0] = inUse[1] = nullptr;
        rebuild();
    }

    void resetEffect() override
    {
        if (auto* c = current != nullptr ? current : active.load())
            for (auto& b : c->bricks) b->reset();
        fading = nullptr;
    }

    void processWet (const float* in, float* out, int n) override
    {
        running = true;
        for (int off = 0; off < n; off += kMax)
            processBlock (in + off, out + off, std::min (kMax, n - off));
        inUse[0].store (current);
        inUse[1].store (fading);
        audioGen.fetch_add (1);
    }

private:
    static void runChain (Chain& c, const float* in, float* out, float* tmp, int n) noexcept
    {
        std::copy (in, in + n, out);
        for (auto& b : c.bricks) b->run (out, tmp, n);
    }

    void processBlock (const float* in, float* out, int n) noexcept
    {
        // Brique ajoutée, retirée ou déplacée : l'ancienne chaîne s'efface pendant que la nouvelle arrive
        if (fading == nullptr)
        {
            auto* next = active.load (std::memory_order_acquire);
            if (next != nullptr && next->fs == fs && next != current)
            {
                fading = current;
                current = next;
                fadePos = 0;
                fadeWait = 0;
                for (auto& b : next->bricks)
                    if (b->on.load (std::memory_order_relaxed)) fadeWait += b->latency();
            }
        }
        if (current == nullptr) { std::copy (in, in + n, out); return; }

        runChain (*current, in, out, tmp, n);
        if (fading == nullptr) return;

        runChain (*fading, in, old, tmp, n);
        const int len = (int) (fs * 0.03);
        for (int s = 0; s < n; ++s)
        {
            const float a = juce::jlimit (0.0f, 1.0f, (float) (fadePos - fadeWait) / (float) len);
            out[s] = old[s] + (out[s] - old[s]) * a;
            ++fadePos;
        }
        if (fadePos >= fadeWait + len) fading = nullptr;
    }

    void tellLatency (const Chain& c) noexcept
    {
        int total = 0;
        for (auto& b : c.bricks) if (b->on.load()) total += b->latency();
        showLatency (total);
    }

    void rebuild()
    {
        const double rate = preparedFs.load();
        if (rate <= 0.0) return;
        auto* c = new Chain();
        c->fs = rate;
        {
            const juce::SpinLock::ScopedLockType sl (descLock);
            for (auto& d : desc)
            {
                auto b = makeDsp (d.type);
                for (size_t k = 0; k < b->values.size() && k < d.values.size(); ++k) b->values[k]->store (d.values[k]);
                b->on = d.on;
                c->bricks.push_back (std::move (b));
            }
        }
        for (auto& b : c->bricks) { b->prepare (rate); b->reset(); }
        tellLatency (*c);
        auto* old = active.exchange (c, std::memory_order_acq_rel);
        if (old != nullptr) garbage.push_back ({ old, audioGen.load() });
        collectGarbage();
    }

    // Fil audio : chaîne en cours, chaîne qui s'efface, et leur fondu
    static constexpr int kMax = 128;
    Chain* current = nullptr;
    Chain* fading = nullptr;
    int fadePos = 0, fadeWait = 0;
    float tmp[kMax] {}, old[kMax] {};
    std::atomic<Chain*> inUse[2] { nullptr, nullptr };

    struct Retired { Chain* chain; uint64_t gen; };
    std::atomic<Chain*> active { nullptr };
    std::vector<Retired> garbage;
    std::atomic<uint64_t> audioGen { 0 };
    std::atomic<bool> running { false };
    std::atomic<double> preparedFs { 0.0 };
    chain::Desc desc;
    mutable juce::SpinLock descLock;
};
} // namespace

std::unique_ptr<Effect> createCustomEffect() { return std::make_unique<CustomEffect>(); }
