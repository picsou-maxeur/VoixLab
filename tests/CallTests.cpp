// Lot 2.2 : ce qui part dans l'appel. Séparation des voies, coupures, phrases privées, arrêt des sons.
#include "TestKit.h"
#include "Deck.h"
#include "Hotkeys.h"

using namespace testkit;

namespace
{
/** Réglage d'un cas : effet, deuxième effet, réduction de bruit, écoute, fréquences. */
struct Case { const char* name; const char* fx; const char* second; bool noise, listen; double micRate = 48000, outRate = 48000; int micBlock = 480, outBlock = 480; };

void setUp (Rig& rig, const Case& c)
{
    auto& v = rig.engine.voice;
    v.selected = juce::jmax (0, v.indexOf (c.fx));
    v.enabled = c.fx[0] != 0;
    v.secondary = c.second[0] != 0 ? v.indexOf (c.second) : -1;
    rig.engine.noise.enabled = c.noise;
    rig.engine.noise.strength = 0.0f;                      // (« douce » : le réseau prendrait cette voix synthétique pour du bruit)
    if (juce::String (c.fx) == "lag") { auto& fx = v.getEffect (v.indexOf ("lag")); for (int i = 0; i < fx.getNumParams(); ++i) if (fx.getSpec (i).id == "delay" || fx.getSpec (i).name.contains ("Retard")) fx.setParam (i, 1.0f); }
}

/** Phrase publique (0 à 2 s), phrase privée (2 à 5 s), phrase publique (5 à 9 s). Renvoie le moteur après l'essai. */
std::unique_ptr<Rig> privatePhrase (const Case& c, int privateSeed, const std::function<void (Rig&, double)>& commands)
{
    auto rig = std::make_unique<Rig> (c.micRate, c.outRate, c.micBlock, c.outBlock);
    setUp (*rig, c);
    if (c.listen) rig->listen();
    const Speech pub (1, c.micRate), secret (privateSeed, c.micRate);
    const auto from = (juce::int64) (2.0 * c.micRate), to = (juce::int64) (5.0 * c.micRate);
    rig->run (9.0, [&] (juce::int64 i) { return i >= from && i < to ? secret (i) * 1.8f : pub (i); }, [&] (double t) { commands (*rig, t); });
    return rig;
}

/** Commande lancée une seule fois quand le temps est atteint. */
struct At
{
    double t; std::function<void()> f; bool done = false;
    void operator() (double now) { if (! done && now >= t - 1.0e-9) { done = true; f(); } }
};
} // namespace

void callTests (Report& r)
{
    //------------------------------------------------------------------
    r.title ("Phrase privée : rien n'en ressort, quel que soit le traitement (T12, 10.1)");
    {
        const Case cases[] = {
            { "voix naturelle",                        "",           "",      false, false },
            { "réduction de bruit",                    "",           "",      true,  true },
            { "Connexion qui lag, retard au maximum",  "lag",        "",      false, true },
            { "écho et réverbération",                 "room",       "space", false, false },
            { "lag + deuxième effet + bruit",          "lag",        "room",  true,  true },
            { "Homme / Femme + bruit",                 "gender",     "",      true,  false },
            { "OBS Zbeul",                             "obs_zbeul",  "",      false, false },
            { "micro 44,1 kHz, sortie 48 kHz, bruit",  "demon",      "room",  true,  false, 44100, 48000, 441, 480 },
            { "blocs de 128 et 1024",                  "lag",        "",      true,  false, 48000, 48000, 128, 1024 },
        };
        for (auto& c : cases)
        {
            auto commands = [] (Rig& rig, double t)
            {
                if (t >= 1.98 && t < 4.98) rig.engine.setGate (CallGate::muted, true); else rig.engine.setGate (CallGate::muted, false);
            };
            // Même essai avec deux phrases privées différentes : si la sortie est identique au bit près, elle n'en dépend pas du tout
            const auto a = privatePhrase (c, 100, commands), b = privatePhrase (c, 200, commands);
            const float d = distance (a->call, b->call, 0, a->call.size()), dp = distance (a->phones, b->phones, 0, a->phones.size());
            const double during = rmsDb (a->call, a->at (2.0), a->at (4.98)), before = rmsDb (a->call, a->at (1.0), a->at (1.95)), after = rmsDb (a->call, a->at (7.2), a->at (9.0));
            r.check (d == 0.0f && dp == 0.0f && during < -150.0 && before > -60.0 && after > -60.0,
                     u8 (c.name) + u8 (" : écart ") + juce::String (juce::jmax (d, dp), 6) + u8 (", pendant la coupure ") + juce::String (during, 0) + " dB, avant "
                       + juce::String (before, 1) + u8 (" dB, après ") + juce::String (after, 1) + " dB");
        }
    }

    //------------------------------------------------------------------
    r.title ("Appui bref entre deux blocs audio, tous les effets (T13)");
    {
        AudioEngine names; int bad = 0, tried = 0; juce::String which;
        for (int i = 0; i < names.voice.getNumEffects(); ++i)
        {
            const auto id = names.voice.getEffect (i).getId();
            const Case c { "", id.toRawUTF8(), "", false, false };
            std::vector<float> out[2];
            for (int k = 0; k < 2; ++k)
            {
                Rig rig; setUp (rig, c);
                const Speech pub (3), secret (300 + k);
                At tap { 1.0, [&] { rig.engine.setGate (CallGate::muted, true); rig.engine.setGate (CallGate::muted, false); } };
                const juce::int64 from = 48000, to = 48000 + 4 * 480;      // 40 ms de phrase privée, déjà dans le pilote du micro à la reprise
                rig.run (4.0, [&] (juce::int64 n) { return n >= from && n < to ? secret (n) * 2.0f : pub (n); }, [&] (double t) { tap (t); });
                out[k] = std::move (rig.call);
            }
            ++tried;
            if (distance (out[0], out[1], 0, out[0].size()) != 0.0f) { ++bad; which << id << " "; }
        }
        r.check (bad == 0, juce::String (tried) + u8 (" effets essayés, fuites : ") + juce::String (bad) + " " + which);
    }

    //------------------------------------------------------------------
    r.title ("Séparation des voies : micro coupé, les sons continuent sans changer (T04)");
    {
        const auto music = tone ("musique", 440, 12.0);
        auto trial = [&] (bool talk)
        {
            auto rig = std::make_unique<Rig>();
            rig->engine.sounds.masterGain = 1.0f; rig->engine.sounds.normalise = false; rig->engine.duckSounds = true;
            rig->engine.setGate (CallGate::muted, true);
            SoundOptions o; o.loop = true;
            At go { 0.2, [&] { rig->engine.sounds.toggle (music, o); } };
            const Speech s (5);
            rig->run (4.0, [&] (juce::int64 i) { return talk ? s (i) * (i > 96000 ? 2.4f : 0.3f) : 0.0f; }, [&] (double t) { go (t); });
            return rig;
        };
        const auto quiet = trial (false), talking = trial (true);
        r.check (distance (quiet->call, talking->call, 0, quiet->call.size()) == 0.0f && rmsDb (quiet->call, quiet->at (1.0), quiet->at (3.9)) > -15.0,
                 u8 ("la musique est identique au bit près, que je parle ou non (« Baisser les sons quand je parle » activé)"));

        // micro ouvert : la baisse automatique marche toujours
        Rig rig; rig.engine.sounds.masterGain = 1.0f; rig.engine.sounds.normalise = false; rig.engine.duckSounds = true; rig.engine.voice.enabled = false;
        SoundOptions o; o.loop = true; At go { 0.0, [&] { rig.engine.sounds.toggle (music, o); } }; At mute { 3.0, [&] { rig.engine.setGate (CallGate::muted, true); } };
        const Speech s (5); std::vector<float> voiceOnly;
        rig.run (6.0, [&] (juce::int64 i) { return i > 48000 ? s (i) : 0.0f; }, [&] (double t) { go (t); mute (t); });
        r.check (peak (rig.call, rig.at (0.3), rig.at (0.9)) > 0.29f && rmsDb (rig.call, rig.at (4.5), rig.at (5.9)) > -13.7, u8 ("coupure pendant que la musique est baissée : elle retrouve son niveau"));
    }

    //------------------------------------------------------------------
    r.title ("Combinaisons de coupures (T05, T06, T07)");
    {
        CallGate g;
        g.set (CallGate::muted, true); g.set (CallGate::held, true); g.set (CallGate::held, false);
        r.check (! g.read().voiceOpen(), u8 ("F8 puis F10 relâché : le micro reste coupé"));
        g.set (CallGate::muted, false); g.set (CallGate::held, true); g.set (CallGate::muted, true); g.set (CallGate::held, false);
        r.check (! g.read().voiceOpen(), u8 ("F8 pendant F10 : le dernier choix manuel est gardé"));
        g.set (CallGate::silence, true); g.set (CallGate::silence, false);
        r.check (! g.read().voiceOpen() && g.read().soundsOpen(), u8 ("silence général puis retrait : micro toujours coupé, sons autorisés"));
        const auto e = g.read().epoch; g.set (CallGate::muted, false); g.set (CallGate::muted, true);
        r.check (g.read().epoch == e + 1, u8 ("chaque nouvelle coupure est comptée"));
    }

    //------------------------------------------------------------------
    r.title ("Silence général (T07, T08)");
    {
        Rig rig; rig.listen(); rig.engine.monitorSounds = true;
        const auto a = tone ("a", 440, 20.0), b = tone ("b", 660, 0.5);
        SoundOptions loop; loop.loop = true; bool refused = false;
        At s1 { 0.2, [&] { rig.engine.sounds.toggle (a, loop); rig.engine.sounds.toggle (b, {}); } }, s2 { 1.0, [&] { rig.engine.setGate (CallGate::silence, true); } },
           s3 { 1.5, [&] { refused = ! rig.engine.sounds.toggle (b, {}); } }, s4 { 2.0, [&] { rig.engine.setGate (CallGate::silence, false); } };
        const Speech s (9);
        rig.run (3.0, [&] (juce::int64 i) { return s (i); }, [&] (double t) { s1 (t); s2 (t); s3 (t); s4 (t); });
        r.check (peak (rig.call, rig.at (1.0) + 240, rig.at (2.0)) == 0.0f, u8 ("sortie exactement nulle 5 ms après la commande, limiteur compris"));
        r.check (refused, u8 ("une lecture demandée pendant le silence est refusée"));
        r.check (rig.engine.sounds.countPlaying() == 0, u8 ("rien ne redémarre quand on le quitte"));
        r.check (rmsDb (rig.call, rig.at (2.2), rig.at (3.0)) > -50.0, u8 ("la voix, elle, revient"));
    }

    //------------------------------------------------------------------
    r.title ("Pas de claquement");
    {
        auto jump = [] (const std::vector<float>& x, size_t a, size_t b) { float m = 0; for (size_t i = a + 1; i < b; ++i) m = juce::jmax (m, std::abs (x[i] - x[i - 1])); return m; };
        Rig rig; rig.engine.voice.enabled = false;
        rig.run (3.0, [] (juce::int64 i) { return 0.5f * (float) std::sin (2 * juce::MathConstants<double>::pi * 200.0 * (double) i / 48000.0); },
                 [&] (double t) { rig.engine.setGate (CallGate::muted, t >= 1.0 && t < 1.5); rig.engine.setGate (CallGate::silence, t >= 2.0 && t < 2.5); });
        const float normal = jump (rig.call, rig.at (0.3), rig.at (0.9)), worst = jump (rig.call, rig.at (0.9), rig.at (2.9));
        r.check (worst < normal * 2.6f, u8 ("saut maximal ") + juce::String (worst, 4) + u8 (" (sinusoïde seule : ") + juce::String (normal, 4) + ")");
    }

    //------------------------------------------------------------------
    r.title ("Enregistrement arrêté par une coupure (T19)");
    {
        Rig rig; rig.engine.voice.enabled = false; bool started = false, whileMuted = true;
        At s1 { 0.5, [&] { started = rig.engine.startVoiceTest (3.0); } }, s2 { 1.5, [&] { rig.engine.setGate (CallGate::muted, true); } },
           s3 { 2.0, [&] { rig.engine.takeVoiceRecording(); whileMuted = rig.engine.startVoiceTest (3.0); } };
        rig.run (3.0, [] (juce::int64 i) { return i < 72000 ? 0.3f : 0.9f; }, [&] (double t) { s1 (t); s2 (t); s3 (t); });
        r.check (started && rig.engine.wasRecordingCut() && std::abs (rig.engine.getVoiceRecordingSeconds() - 1.0) < 0.03, u8 ("il s'arrête à la coupure et garde ") + juce::String (rig.engine.getVoiceRecordingSeconds(), 2) + " s");
        const auto f = juce::File::createTempFile (".wav"); rig.engine.saveVoiceRecording (f);
        juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> in (wav.createReaderFor (f.createInputStream().release(), true));
        juce::AudioBuffer<float> buf (1, in != nullptr ? (int) in->lengthInSamples : 0); if (in != nullptr) in->read (&buf, 0, buf.getNumSamples(), 0, true, false);
        r.check (in != nullptr && buf.getMagnitude (0, buf.getNumSamples()) < 0.31f, u8 ("rien de ce qui suit la coupure n'est dans le fichier"));
        r.check (! whileMuted, u8 ("impossible d'enregistrer micro coupé")); f.deleteFile();
    }

    //------------------------------------------------------------------
    r.title ("Micro débranché puis rebranché, micro coupé (T16)");
    {
        Rig rig; rig.engine.setGate (CallGate::muted, true); const Speech s (4);
        rig.run (0.5, s); FakeType::mics().clear(); rig.engine.checkDevices(); rig.run (0.5, s);
        const bool gone = ! rig.engine.isInputRunning(); FakeType::mics().add ("Micro test"); rig.engine.checkDevices();
        const auto from = rig.call.size(); rig.run (1.0, s);
        r.check (gone && rig.engine.isInputRunning() && peak (rig.call, from, rig.call.size()) == 0.0f, u8 ("il revient, toujours coupé"));
        rig.engine.setGate (CallGate::muted, false); const auto again = rig.call.size(); rig.run (1.0, s);
        r.check (rmsDb (rig.call, again + 9600, rig.call.size()) > -50.0, u8 ("et repart quand on le demande"));
    }

    //------------------------------------------------------------------
    r.title ("Arrêter les sons, même pas encore chargés (T09, T10, T11)");
    {
        const auto dir = juce::File::createTempFile (""); dir.createDirectory();
        auto write = [&] (const char* name, double seconds)
        {
            juce::AudioBuffer<float> b (1, (int) (seconds * 48000)); for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.3f * (float) std::sin (0.05 * i));
            juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (dir.getChildFile (u8 (name)).createOutputStream().release(), 48000, 1, 16, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        };
        write ("Réplique.wav", 1.0); write ("Longue musique.wav", 60.0);
        Rig rig; Settings settings; SoundLibrary lib; lib.setFolder (dir); Deck deck (rig.engine, lib, settings); int said = 0; deck.say = [&] (const juce::String&, bool) { ++said; };
        const auto a = u8 ("Réplique.wav"), b = u8 ("Longue musique.wav");
        auto loaded = [&] { return lib.getNumLoaded() == 2; };

        lib.rescan(); deck.toggle (a); deck.toggle (b); deck.togglePreview (a);                  // demandes pendant le chargement
        r.check (deck.getActivity().waiting == 3 && deck.getActivity().canStop(), u8 ("trois départs en attente, l'arrêt est disponible"));
        deck.stopAll(); const bool done = pumpMessages (8000, loaded);
        r.check (done && deck.getActivity().playing == 0 && ! rig.engine.uiSounds.preview.anyPlaying(), u8 ("arrêt puis fin de chargement : aucun départ tardif"));

        lib.setFolder (dir.getParentDirectory().getChildFile ("rien")); lib.rescan(); lib.setFolder (dir); lib.rescan();       // tout est à recharger
        deck.toggle (a); deck.stopAll(); deck.toggle (a); pumpMessages (8000, loaded);
        r.check (rig.engine.sounds.countPlaying() == 1, u8 ("redemandé après l'arrêt : une seule lecture"));
        deck.stopAll();

        lib.setFolder (dir.getParentDirectory().getChildFile ("rien")); lib.rescan(); lib.setFolder (dir); lib.rescan();
        deck.toggle (b); deck.stopAll(); lib.rescan(); pumpMessages (8000, loaded);
        r.check (rig.engine.sounds.countPlaying() == 0, u8 ("arrêt puis nouveau parcours du dossier : toujours rien"));

        deck.toggle (a); deck.toggle (b); auto& p = rig.engine.sounds; p.retrigger = SoundPlayer::Retrigger::overlap; deck.toggle (a);
        r.check (deck.getActivity().playing == 3, u8 ("trois lectures comptées, dont deux du même son"));
        deck.stopAll(); r.check (deck.getActivity().playing == 0 && rig.engine.gate.read().voiceOpen() && rig.engine.voice.enabled.load(), u8 ("arrêt : le micro et l'effet ne changent pas"));

        rig.engine.setGate (CallGate::silence, true); said = 0; deck.toggle (a);
        r.check (deck.getActivity().playing == 0 && said == 1, u8 ("silence général : lecture refusée, avec un message"));
        dir.deleteRecursively();
    }

    //------------------------------------------------------------------
    r.title ("Raccourcis : maintien, relâchement perdu, saisie de texte (T14, T15)");
    {
        HotkeyManager h; h.synchronousCallbacks = true; juce::StringArray got; h.onAction = [&] (const juce::String& a) { got.add (a); };
        std::set<int> physical; h.isKeyPhysicallyDown = [&] (int k) { return physical.count (k) > 0; };
        auto down = [&] (int k) { physical.insert (k); h.handleKeyEvent (k, true, false, false, false); };
        auto up = [&] (int k) { physical.erase (k); h.handleKeyEvent (k, false, false, false, false); };
        constexpr int F7 = 0x76, F8 = 0x77, F10 = 0x79, Z = 'Z', M = 'M';
        h.setBinding ("hold.micMute", Hotkey::single (F10)); h.setBinding ("mic.toggleMute", Hotkey::single (F8)); h.setBinding ("sb.stopall", Hotkey::single (F7)); h.setBinding ("sb.play.x", Hotkey::single (M));
        down (Z); down (F10); down (F10); down (F10); down (F8); up (F8); up (F10); up (Z);
        r.check (got.joinIntoString (" ") == "hold.micMute:down mic.toggleMute hold.micMute:up", u8 ("F10 maintenue avec Z, répétitions ignorées, F8 pendant l'appui"));
        got.clear(); down (F10); physical.erase (F10); for (int i = 0; i < 9; ++i) h.updateBlockerState();
        const bool notYet = got.size() == 1; h.updateBlockerState(); up (F10);
        r.check (notYet && got.joinIntoString (" ") == "hold.micMute:down hold.micMute:lost", u8 ("relâchement jamais vu : signalé à part, pas pris pour un relâchement"));
        got.clear(); h.shouldIgnore = [] { return true; }; down (M); up (M); down (F8); up (F8); down (F7); up (F7);
        r.check (got.joinIntoString (" ") == "mic.toggleMute sb.stopall", u8 ("pendant la saisie d'un texte : seules les commandes de sécurité passent"));
        h.shouldIgnore = nullptr; got.clear(); Hotkey seen; h.beginCapture ([&] (Hotkey k, bool) { seen = k; }); down (F8); up (F8);
        r.check (got.isEmpty() && seen == Hotkey::single (F8), u8 ("pendant l'attribution d'une touche : aucune action"));
    }
}
