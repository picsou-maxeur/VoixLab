// Soundboard : hauteur et vitesse, fondus, listes de lecture, historique, noms qui changent (lot 2.4).
#include "TestKit.h"
#include "Deck.h"
#include "audio/FFT.h"
using namespace testkit;

namespace
{
/** Bibliothèque de test : quelques sons très courts, chacun avec sa propre fréquence. */
struct Shelf
{
    Shelf()
    {
        dir = juce::File::createTempFile ("");
        dir.createDirectory();
        for (auto* k : { "sb.", "sound." }) for (auto& key : settings.keysStartingWith (k)) settings.remove (key);
    }
    ~Shelf() { dir.deleteRecursively(); }
    void write (const char* name, double hz, double seconds)
    {
        juce::AudioBuffer<float> b (1, (int) (seconds * 48000));
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0));
        const auto f = dir.getChildFile (u8 (name));
        f.getParentDirectory().createDirectory();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (f.createOutputStream().release(), 48000, 1, 16, {}, 0));
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    void open()
    {
        lib.setFolder (dir);
        lib.rescan();
        for (auto& e : lib.getEntries()) Deck::load (settings, e);
        pumpMessages (8000, [&] { return lib.getNumLoaded() == (int) lib.getEntries().size(); });
    }
    juce::File dir;
    Rig rig;
    Settings settings;
    SoundLibrary lib;
};

/** Fréquence dominante au milieu d'un signal. */
double pitchOf (const std::vector<float>& x, double fs)
{
    constexpr int N = 8192;
    if ((int) x.size() < N + 64) return 0;
    vdsp::RealFFT fft (N);
    std::vector<float> t (N);
    std::vector<std::complex<float>> a (N / 2 + 1), b (N / 2 + 1);
    const size_t s = x.size() / 2 - N / 2 - 32;
    auto go = [&] (size_t o, std::vector<std::complex<float>>& out)
    {
        for (int i = 0; i < N; ++i) t[(size_t) i] = x[s + o + (size_t) i] * (float) (0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / N));
        fft.forward (t.data(), out.data());
    };
    go (0, a);
    go (64, b);
    int k = 1;
    for (int i = 1; i < N / 2; ++i) if (std::abs (a[(size_t) i]) > std::abs (a[(size_t) k])) k = i;
    const double w = 2 * juce::MathConstants<double>::pi * k / N;
    double d = std::arg (b[(size_t) k]) - std::arg (a[(size_t) k]) - w * 64;
    d -= 2 * juce::MathConstants<double>::pi * std::round (d / (2 * juce::MathConstants<double>::pi));
    return (w + d / 64) * fs / (2 * juce::MathConstants<double>::pi);
}

/** Rend un son jusqu'au bout (ou `limit` secondes). */
std::vector<float> render (const SoundPtr& d, const SoundOptions& o, double limit = 20.0, double fs = 48000.0)
{
    SoundPlayer p;
    p.prepare (fs);
    p.masterGain = 1.0f;
    p.normalise = false;
    p.toggle (d, o);
    std::vector<float> out, l (512), r (512);
    while (p.anyPlaying() && out.size() < limit * fs)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        p.render (l.data(), r.data(), 512);
        out.insert (out.end(), l.begin(), l.end());
    }
    return out;
}

SoundPtr tuned (const SoundPtr& d, const SoundOptions& o)
{
    juce::AudioBuffer<float> b;
    if (! stretch::process (*d, 0, d->frames, stretch::factorFor (o), b)) return nullptr;
    auto n = std::make_shared<SoundData> (*d);
    n->setAudio (b, d->sampleRate);
    n->normGain = 1.0f;
    n->firstFrame = 0;
    n->lastFrame = n->frames;
    return n;
}

double lengthOf (const std::vector<float>& x, double fs = 48000.0)
{
    size_t n = x.size();
    while (n > 0 && std::abs (x[n - 1]) < 1.0e-4f) --n;
    return (double) n / fs;
}
} // namespace

void soundTests (Report& r)
{
    //------------------------------------------------------------------
    r.title ("Hauteur et vitesse séparées (T20)");
    {
        const auto la = tone ("la", 440.0, 4.0);
        auto check = [&] (float dt, float speed, double seconds, double hz)
        {
            SoundOptions o; o.linked = false; o.pitch = dt; o.speed = speed;
            const auto x = render (tuned (la, o), o);
            const double len = lengthOf (x), f = pitchOf (x, 48000.0);
            r.check (std::abs (len - seconds) < 0.02 && std::abs (f - hz) < 0.5,
                     (dt > 0 ? "+" : "") + juce::String (dt, 0) + u8 (" demi-tons, ") + juce::String (speed, 1) + u8 ("× : ") + juce::String (len, 3) + " s, " + juce::String (f, 2) + " Hz");
        };
        check (12, 1, 4, 880); check (0, 2, 2, 440); check (-12, 1, 4, 220); check (0, 0.5f, 8, 440); check (7, 1.5f, 4 / 1.5, 659.255);
        SoundOptions linked; linked.semitones = 12;
        const auto x = render (la, linked);
        r.check (std::abs (lengthOf (x) - 2.0) < 0.02 && std::abs (pitchOf (x, 48000.0) - 880.0) < 0.5, u8 ("mode lié : comme avant (deux fois plus aigu, deux fois plus court)"));
        SoundOptions same; same.linked = false; same.pitch = 12; same.speed = 2;
        r.check (stretch::factorFor (same) == 1.0, u8 ("+12 demi-tons et 2× : rien à calculer"));
    }

    //------------------------------------------------------------------
    r.title ("Fondus et découpe (T21)");
    {
        const auto d = tone ("f", 1000.0, 2.0, 48000.0, 0.5f);
        SoundOptions o; o.fadeIn = 0.5f; o.fadeOut = 0.5f;
        auto x = render (d, o);
        r.check (peak (x, 0, 480) < 0.01f && peak (x, 11000, 13000) > 0.2f && peak (x, 11000, 13000) < 0.35f && peak (x, 40000, 50000) > 0.49f, u8 ("fondu d'entrée : silence, moitié, plein"));
        r.check (peak (x, 95400, 95900) < 0.01f && peak (x, 83000, 85000) < 0.35f, u8 ("fondu de sortie"));
        o.start = 0.25f; o.end = 0.30f;                                  // extrait de 0,1 s, fondus bien trop longs pour lui
        x = render (d, o);
        r.check (std::abs (lengthOf (x) - 0.1) < 0.01 && peak (x, 0, x.size()) > 0.4f, u8 ("extrait très court : les fondus se partagent la place"));
        o = {}; o.loop = true; o.fadeIn = 0.5f; o.fadeOut = 0.5f;
        x = render (d, o, 5.0);
        r.check (peak (x, 0, 480) < 0.01f && rmsDb (x, 91000, 101000) > -9.6, u8 ("en boucle : le fondu d'entrée ne joue qu'une fois, le raccord reste plein"));
    }

    //------------------------------------------------------------------
    r.title ("Pause, reprise et numéros de lecture");
    {
        SoundPlayer p; p.prepare (48000.0); p.masterGain = 1.0f; p.normalise = false;
        const auto d = tone ("p", 500.0, 1.0);
        std::vector<float> out;
        auto run = [&] (int blocks) { std::vector<float> l (480), q (480); for (int i = 0; i < blocks; ++i) { std::fill (l.begin(), l.end(), 0.0f); std::fill (q.begin(), q.end(), 0.0f); p.render (l.data(), q.data(), 480); out.insert (out.end(), l.begin(), l.end()); } };
        const auto t = p.play (d, {});
        run (20); p.setPaused (t, true); run (50);
        r.check (p.getState (t) == SoundPlayer::State::paused && peak (out, 48000 * 3 / 10, out.size()) == 0.0f, u8 ("en pause : silence complet"));
        float jump = 0; for (size_t i = 1; i < out.size(); ++i) jump = juce::jmax (jump, std::abs (out[i] - out[i - 1]));
        r.check (jump < 0.03f, u8 ("sans clic"));
        p.setPaused (t, false); run (85);
        r.check (p.getState (t) == SoundPlayer::State::finished, u8 ("arrivée au bout : « terminée »"));
        const auto u = p.play (d, {}); run (5); p.stopTicket (u); run (10);
        r.check (p.getState (u) == SoundPlayer::State::gone, u8 ("arrêtée à la main : jamais prise pour une fin naturelle"));
    }

    //------------------------------------------------------------------
    r.title ("Préparation en arrière-plan (T10, T20)");
    {
        Shelf s;
        s.write ("Voix.wav", 440, 3.0);
        s.open();
        Deck deck (s.rig.engine, s.lib, s.settings);
        const auto k = u8 ("Voix.wav");
        auto* e = s.lib.find (k);
        e->options.linked = false; e->options.pitch = 5; deck.toggle (k);
        r.check (deck.getActivity().waiting == 1 && deck.getActivity().canStop(), u8 ("en préparation : l'arrêt est disponible"));
        deck.stopAll(); pumpMessages (1500);
        r.check (s.rig.engine.sounds.countPlaying() == 0, u8 ("arrêt pendant le calcul : rien ne part ensuite"));
        for (int i = 0; i < 12; ++i) { e->options.pitch = (float) (i - 6); deck.optionsChanged (k); pumpMessages (5); }      // on fait glisser le curseur
        e->options.pitch = 12; deck.optionsChanged (k); deck.toggle (k);
        pumpMessages (60000, [&] { return s.rig.engine.sounds.countPlaying() == 1; });   // (long seulement sous un contrôleur de mémoire)
        const auto from = s.rig.call.size(); s.rig.run (1.0, [] (juce::int64) { return 0.0f; });
        std::vector<float> heard (s.rig.call.begin() + (std::ptrdiff_t) from, s.rig.call.end());
        r.check (std::abs (pitchOf (heard, 48000.0) - 880.0) < 0.6, u8 ("après douze réglages : on entend le dernier, pas un ancien"));
        e->options.pitch = 0; e->options.speed = 1; deck.optionsChanged (k);
        const auto again = s.rig.call.size(); s.rig.run (1.0, [] (juce::int64) { return 0.0f; });
        heard.assign (s.rig.call.begin() + (std::ptrdiff_t) again, s.rig.call.end());
        r.check (std::abs (pitchOf (heard, 48000.0) - 440.0) < 0.6 && s.rig.engine.sounds.countPlaying() == 1, u8 ("réglage changé pendant la lecture : elle continue avec le nouveau"));
        deck.stopAll();
    }

    //------------------------------------------------------------------
    r.title ("Listes de lecture (T23)");
    {
        Shelf s;
        for (auto [n, f] : { std::pair<const char*, double> { "a.wav", 300 }, { "b.wav", 500 }, { "c.wav", 700 }, { "d.wav", 900 } }) s.write (n, f, 0.2);
        s.open();
        Deck deck (s.rig.engine, s.lib, s.settings);
        juce::StringArray said; deck.say = [&] (const juce::String& t, bool) { said.add (t); };
        juce::StringArray played;
        // joue `seconds` en notant les pistes qui passent
        auto go = [&] (double seconds)
        {
            int last = -2;
            for (double t = 0; t < seconds; t += 0.02)
            {
                const auto st = deck.getListState();
                if (st.index != last && st.index >= 0 && ! st.loading) { played.add (deck.findList (st.uid)->tracks[(size_t) st.index].key.upToFirstOccurrenceOf (".", false, false)); last = st.index; }
                if (st.uid.isEmpty()) break;
                s.rig.run (0.02, [] (juce::int64) { return 0.0f; });
                pumpMessages (36);
            }
        };
        const auto l = deck.createList (u8 ("Soirée"), { "a.wav", "b.wav", "a.wav", "c.wav" });
        deck.playList (l); go (3.0);
        r.check (played.joinIntoString ("") == "abac" && deck.getListState().uid.isEmpty(), u8 ("dans l'ordre, le même son deux fois, puis arrêt : ") + played.joinIntoString (" "));

        played.clear(); deck.playList (l, 1); deck.nextTrack(); deck.nextTrack(); r.check (deck.getListState().index == 3, u8 ("piste choisie, suivant, suivant"));
        deck.previousTrack(); r.check (deck.getListState().index == 2, u8 ("précédent"));
        deck.togglePause(); s.rig.run (0.1, [] (juce::int64) { return 0.0f; }); pumpMessages (120);
        r.check (deck.getListState().paused && deck.getActivity().playing == 0 && deck.getActivity().canStop(), u8 ("en pause : l'arrêt reste disponible"));
        deck.togglePause(); r.check (! deck.getListState().paused && deck.getActivity().playing == 1, u8 ("reprise"));
        deck.stopAll(); s.rig.run (0.2, [] (juce::int64) { return 0.0f; }); pumpMessages (150);
        r.check (deck.getListState().uid.isEmpty() && s.rig.engine.sounds.countPlaying() == 0, u8 ("arrêter les sons : la liste ne repart pas"));

        // piste arrêtée à la main (carte du son) : la liste attend, elle n'enchaîne pas
        deck.playList (l); deck.stop ("a.wav"); s.rig.run (0.1, [] (juce::int64) { return 0.0f; }); pumpMessages (120);
        r.check (deck.getListState().paused && deck.getListState().index == 0, u8 ("arrêt manuel d'une piste : pas pris pour une fin"));
        deck.stopAll();

        // au hasard : tout passe une fois avant de recommencer
        deck.setListMode (l, true, false); played.clear(); deck.playList (l); go (3.0); played.sort (false);
        r.check (played.joinIntoString ("") == "aabc", u8 ("mélange : chaque piste une seule fois"));
        const auto l2 = deck.createList ("tour", { "a.wav", "b.wav", "c.wav" }); deck.setListMode (l2, true, true); played.clear(); deck.playList (l2); go (4.4); deck.stopAll();
        bool twice = false, full = true;
        for (int i = 1; i < played.size(); ++i) twice = twice || played[i] == played[i - 1];
        for (int i = 0; i + 3 <= played.size(); i += 3) { juce::StringArray t { played[i], played[i + 1], played[i + 2] }; t.removeDuplicates (false); full = full && t.size() == 3; }
        r.check (played.size() >= 9 && ! twice && full, u8 ("mélange en boucle : pas de répétition immédiate (") + played.joinIntoString ("") + ")");

        // modifiée pendant qu'elle joue
        deck.setListMode (l, false, false); deck.playList (l, 1); deck.moveTrack (l, 1, 3);
        r.check (deck.getListState().index == 3 && deck.getListState().next == -1, u8 ("piste en cours déplacée : elle continue, la suite suit le nouvel ordre"));
        deck.moveTrack (l, 3, 0); deck.removeTrack (l, 0);
        r.check (deck.getListState().index == 0 && deck.getActivity().playing == 1, u8 ("piste en cours retirée : la suivante part"));
        deck.stopAll();

        // fichiers manquants
        s.dir.getChildFile ("a.wav").deleteFile(); s.lib.rescan(); for (auto& e : s.lib.getEntries()) Deck::load (s.settings, e);
        const auto l3 = deck.createList ("trous", { "a.wav", "d.wav", "x.wav" }); said.clear(); played.clear(); deck.playList (l3); go (1.0);
        r.check (played.joinIntoString ("") == "d" && said.size() == 2, u8 ("pistes introuvables : signalées et sautées"));
        const auto l4 = deck.createList ("vide", { "a.wav", "x.wav" }); deck.setListMode (l4, false, true); said.clear(); deck.playList (l4);
        r.check (deck.getListState().uid.isEmpty() && said.size() >= 1 && said[said.size() - 1].contains (u8 ("s'arrête")), u8 ("tout manque, même en répétition : arrêt et message"));

        s.rig.engine.setGate (CallGate::silence, true); said.clear(); deck.playList (l2);
        r.check (deck.getListState().uid.isEmpty() && said.size() == 1, u8 ("silence général : la liste ne démarre pas"));
        s.rig.engine.setGate (CallGate::silence, false);

        // un seul son à la fois : un son lancé à la main met la liste en pause
        s.rig.engine.sounds.oneAtATime = true; deck.playList (l2); deck.toggle ("d.wav");
        r.check (deck.getListState().paused && deck.getActivity().playing == 1, u8 ("« Un seul son à la fois » : la liste se met en pause"));
        s.rig.run (0.3, [] (juce::int64) { return 0.0f; }); pumpMessages (100); deck.togglePause();
        r.check (! deck.getListState().paused, u8 ("et se reprend ensuite")); deck.stopAll(); s.rig.engine.sounds.oneAtATime = false;

        // gardées après un redémarrage
        Deck next (s.rig.engine, s.lib, s.settings);
        r.check (next.getLists().size() == deck.getLists().size() && next.getLists()[1].name == "tour" && next.getLists()[1].shuffle && next.getLists()[1].repeat && next.getLists()[1].tracks.size() == 3, u8 ("listes gardées après un redémarrage"));
    }

    //------------------------------------------------------------------
    r.title ("Hasard, historique et noms qui changent (T22)");
    {
        Shelf s;
        for (auto* n : { "a.wav", "b.wav", "c.wav" }) s.write (n, 400, 0.05);
        s.open();
        Deck deck (s.rig.engine, s.lib, s.settings);
        juce::String last; bool twice = false; juce::StringArray seen;
        for (int i = 0; i < 40; ++i) { deck.playRandom ({ "a.wav", "b.wav", "c.wav" }); const auto k = deck.getRecent()[0]; twice = twice || k == last; last = k; seen.addIfNotAlreadyThere (k); deck.stopAll(); s.rig.run (0.03, [] (juce::int64) { return 0.0f; }); }
        r.check (! twice && seen.size() == 3, u8 ("au hasard : jamais deux fois de suite, tous passent"));

        deck.clearHistory(); deck.toggle ("a.wav"); deck.toggle ("a.wav"); deck.togglePreview ("b.wav"); s.rig.engine.setGate (CallGate::silence, true); deck.toggle ("c.wav"); s.rig.engine.setGate (CallGate::silence, false);
        r.check (deck.getRecent().joinIntoString (",") == "a.wav" && deck.getPlays ("a.wav") == 1 && deck.getPlays ("b.wav") == 0, u8 ("seuls les sons partis dans l'appel comptent (ni écoute, ni refus)"));

        auto* e = s.lib.find ("a.wav"); e->options.volume = 1.5f; e->options.fadeIn = 0.02f; e->options.linked = false; e->options.speed = 1.25f; e->favourite = true; deck.optionsChanged ("a.wav");
        juce::Image img (juce::Image::ARGB, 40, 20, true); deck.setImage ("a.wav", img, { 0.25f, 0.0f, 0.5f, 1.0f });
        deck.setManualOrder ({ "c.wav", "a.wav", "b.wav" }); const auto l = deck.createList ("l", { "a.wav", "b.wav" });
        juce::String moved; deck.onKeyChanged = [&] (const juce::String& a, const juce::String& b) { moved = a + ">" + b; };
        juce::String key; s.lib.moveTo ("a.wav", "Dossier", key); deck.keyChanged ("a.wav", key);
        for (auto& x : s.lib.getEntries()) Deck::load (s.settings, x);
        e = s.lib.find (key);
        r.check (key == "Dossier/a.wav" && e != nullptr && e->options.volume == 1.5f && e->options.fadeIn == 0.02f && ! e->options.linked && e->options.speed == 1.25f && e->favourite && deck.getImage (key).isValid(), u8 ("déplacé : réglages, favori et image suivent"));
        r.check (deck.getManualOrder().joinIntoString (",") == "c.wav,Dossier/a.wav,b.wav" && deck.findList (l)->tracks[0].key == key && deck.getRecent()[0] == key && moved == "a.wav>Dossier/a.wav", u8 ("ordre, liste, historique et raccourci aussi"));
        e->file.deleteFile(); s.lib.rescan(); r.check (deck.findMissing ({}).joinIntoString (",") == key, u8 ("fichier disparu : le son est signalé, pas oublié"));
        const auto f = deck.imageFile (key); deck.forget (key);
        r.check (deck.findMissing ({}).isEmpty() && ! f.existsAsFile() && s.settings.keysStartingWith ("sound." + key).isEmpty() && deck.findList (l)->tracks.size() == 1, u8 ("retiré : plus aucune trace"));
    }
}

static void importTests (Report& r)
{
    r.title ("Ajout de fichiers : ajoutés, doublons, ignorés, illisibles");
    Shelf s, away;
    s.write ("Memes/Klaxon.wav", 500, 0.4); s.open();
    away.write ("Lot/Neuf.wav", 900, 0.2); away.write (u8 ("Lot/Copie renommée.wav").toRawUTF8(), 500, 0.4); away.write ("Lot/sous/Autre.wav", 950, 0.2);
    away.dir.getChildFile ("Lot/lisez-moi.txt").replaceWithText ("bonjour");
    away.dir.getChildFile ("Lot/Faux.wav").replaceWithText (u8 ("pas du son"));
    away.dir.getChildFile ("Lot/Vide.wav").create();
    SoundLibrary::Import res; bool done = false;
    auto add = [&] (const juce::StringArray& paths, const juce::String& to, bool twins) { done = false; s.lib.importFilesAsync (paths, to, twins, [&] (SoundLibrary::Import x) { res = x; done = true; }); pumpMessages (8000, [&] { return done; }); };
    add ({ away.dir.getChildFile ("Lot").getFullPathName() }, {}, false);
    res.added.sort (true); res.unreadable.sort (true);
    r.check (res.added.joinIntoString (",") == "Lot/Neuf.wav,Lot/sous/Autre.wav", u8 ("un dossier devient une catégorie, sous-dossiers compris : ") + res.added.joinIntoString (", "));
    r.check (res.twins.size() == 1 && res.twins[0].startsWith ("Copie") && res.ignored.joinIntoString (",") == "lisez-moi.txt" && res.unreadable.size() == 2, u8 ("doublon reconnu à son contenu, texte ignoré, 2 fichiers illisibles signalés"));
    add (res.twinPaths, "Memes", true);
    r.check (res.added.size() == 1 && s.lib.find (res.added[0]) != nullptr, u8 ("le doublon s'ajoute quand même si on le demande"));
    away.write ("Neuf.wav", 333, 0.2);
    add ({ away.dir.getChildFile ("Neuf.wav").getFullPathName() }, "Lot", false);
    r.check (res.added.joinIntoString (",") == "Lot/Neuf (2).wav", u8 ("même nom, autre son : numéroté, rien d'écrasé"));
}

//==============================================================================
#include "Backup.h"
#include "Packs.h"

void packTests (Report& r)
{
    importTests (r);
    r.title ("Packs : aller-retour (T24)");
    Shelf a;
    a.write ("Tonnerre.wav", 300, 0.3); a.write ("Memes/Klaxon.wav", 500, 0.4); a.write ("Memes/Autre.wav", 700, 0.2);
    a.open();
    Deck da (a.rig.engine, a.lib, a.settings);
    HotkeyManager ha;
    auto* e = a.lib.find ("Tonnerre.wav"); e->options.volume = 2.0f; e->options.start = 0.1f; e->options.end = 0.8f; e->options.fadeOut = 0.05f; e->options.linked = false; e->options.pitch = 3; da.optionsChanged ("Tonnerre.wav");
    juce::Image img (juce::Image::ARGB, 64, 64, true); img.clear (img.getBounds(), juce::Colours::red); da.setImage ("Memes/Klaxon.wav", img, { 0, 0, 1, 1 });
    ha.setBinding ("sb.play.Tonnerre.wav", Hotkey::single (0x70)); ha.setBinding ("sb.play.Memes/Klaxon.wav", Hotkey::single (0x71));
    const auto l = da.createList (u8 ("Soirée"), { "Memes/Klaxon.wav", "Tonnerre.wav", "Memes/Klaxon.wav" });
    da.setListMode (l, true, false);
    packs::Export ex; ex.name = u8 ("Soirée entre amis"); ex.lists = { l }; ex.withHotkeys = true;
    auto plan = packs::prepare (ex, da, a.lib, ha);
    const auto file = a.dir.getSiblingFile ("test-pack.voixpack");
    r.check (packs::write (plan, file).wasOk() && plan.sounds == 2 && file.existsAsFile(), u8 ("export d'une liste : ses deux sons, une fois chacun"));
    { juce::ZipFile z (file); std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (z.getIndexOfFileName ("manifest.json"))); const auto t = in->readEntireStreamAsString(); r.check (! t.contains (a.dir.getFileName()) && ! t.contains (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName()), u8 ("aucun chemin de l'ordinateur dans le pack")); }

    for (const bool empty : { true, false })
    {
        Shelf b;
        if (! empty) { b.write ("Tonnerre.wav", 300, 0.3); b.write (u8 ("Soirée entre amis/Memes/Klaxon.wav").toRawUTF8(), 111, 0.1); }
        b.open();
        Deck db (b.rig.engine, b.lib, b.settings);
        HotkeyManager hb; hb.setBinding ("fx.toggle", Hotkey::single (0x71));          // F2 est déjà pris chez lui
        auto p = packs::inspect (file);
        std::vector<std::pair<juce::String, juce::File>> known; for (auto& x : b.lib.getEntries()) known.push_back ({ x.key, x.file });
        packs::compareSounds (p, known);
        packs::countFreeHotkeys (p, hb);
        r.check (p.error.isEmpty() && p.items.size() == 2 && p.lists.size() == 1 && p.missing.isEmpty() && p.twins == (empty ? 0 : 1) && p.hotkeys == 1, empty ? u8 ("aperçu : 2 sons, 1 liste, aucun doublon, 1 raccourci libre") : u8 ("aperçu dans une bibliothèque non vide : 1 doublon"));
        const auto res = packs::extract (p, { u8 ("Soirée entre amis"), ! empty }, b.dir);
        b.lib.rescan(); for (auto& x : b.lib.getEntries()) Deck::load (b.settings, x);
        juce::StringArray lists; packs::apply (p, res, db, b.lib, b.settings, hb, true, &lists);
        const auto k = res.keys.empty() ? juce::String() : res.keys[1]; auto* t = b.lib.find (k);
        if (empty) r.check (res.error.isEmpty() && res.added == 2 && t != nullptr && t->options.volume == 2.0f && t->options.fadeOut == 0.05f && ! t->options.linked && t->options.pitch == 3.0f && std::abs (t->options.start - 0.1f) < 1e-6f, u8 ("réglages retrouvés à l'identique"));
        else       r.check (res.added == 1 && res.skipped == 1 && k == "Tonnerre.wav" && t->options.volume == 1.0f && res.keys[0].endsWith ("Klaxon (2).wav"), u8 ("doublon ignoré (mes réglages restent), même nom : numéroté, rien d'écrasé"));
        const auto* nl = db.findList (lists[0]);
        r.check (nl != nullptr && nl->tracks.size() == 3 && nl->shuffle && nl->tracks[1].key == k && db.getImage (res.keys[0]).isValid(), u8 ("liste, ordre, mode et image retrouvés"));
        r.check (hb.getBinding ("fx.toggle") == Hotkey::single (0x71) && ! hb.getBinding ("sb.play." + res.keys[0]).isValid() && b.dir.findChildFiles (juce::File::findDirectories, false, ".import*").isEmpty() && db.getActivity().playing == 0, u8 ("raccourci déjà pris : gardé ; aucun son lancé, aucun reste"));
        for (auto* q : { "sb.", "sound." }) for (auto& key : b.settings.keysStartingWith (q)) b.settings.remove (key);
    }

    r.title ("Packs : fichiers piégés ou abîmés (T24)");
    {
        Shelf b; b.write ("Moi.wav", 200, 0.1); b.open();
        const auto before = b.dir.findChildFiles (juce::File::findFilesAndDirectories, true).size();
        const auto bad = a.dir.getSiblingFile ("mauvais.voixpack");
        auto make = [&] (const juce::String& sounds, std::initializer_list<std::pair<const char*, juce::String>> entries, const juce::String& format = "voixlab-pack")
        {
            juce::ZipFile::Builder z; const juce::String m = "{\"format\":\"" + format + "\",\"version\":1,\"name\":\"x\",\"sounds\":[" + sounds + "]}";
            z.addEntry (new juce::MemoryInputStream (m.toRawUTF8(), m.getNumBytesAsUTF8(), true), 5, "manifest.json", {});
            for (auto& [n, c] : entries) z.addEntry (new juce::MemoryInputStream (c.toRawUTF8(), c.getNumBytesAsUTF8(), true), 5, juce::String::fromUTF8 (n), {});
            bad.deleteFile(); juce::FileOutputStream o (bad); z.writeToStream (o, nullptr);
        };
        auto refused = [&] (const char* what)
        {
            auto p = packs::inspect (bad); juce::String err = p.error;
            if (err.isEmpty()) err = packs::extract (p, { "Pack", false }, b.dir).error;
            const bool same = b.dir.findChildFiles (juce::File::findFilesAndDirectories, true).size() == before && ! b.dir.getSiblingFile ("evil.wav").exists() && ! b.dir.getParentDirectory().getParentDirectory().getChildFile ("evil.wav").exists();
            r.check (err.isNotEmpty() && same, u8 (what) + " : " + err);
        };
        make ("{\"file\":\"sounds/../../evil.wav\",\"name\":\"a\"}", { { "sounds/../../evil.wav", "RIFFxxxx" } }); refused ("remontée de dossier");
        make ("{\"file\":\"C:/evil.wav\",\"name\":\"a\"}", { { "C:/evil.wav", "RIFFxxxx" } }); refused ("chemin absolu");
        make ("{\"file\":\"sounds/a.exe\",\"name\":\"a\"}", { { "sounds/a.exe", "MZ" } }); refused ("programme");
        make ("{\"file\":\"sounds/a.wav\",\"name\":\"a\"}", { { "sounds/a.wav", "MZ\x01\x02 pas un son" } }); refused ("programme déguisé en son");
        make ("{\"file\":\"sounds/a.wav\",\"name\":\"a\",\"hash\":\"1234\"}", { { "sounds/a.wav", "RIFFxxxxWAVE" } }); refused ("contenu modifié");
        make ("{\"file\":\"sounds/a.wav\",\"name\":\"a\"}", {}); refused ("son annoncé mais absent");
        make ("", {}); refused ("pack vide");
        make ("{\"file\":\"sounds/a.wav\",\"name\":\"a\"}", { { "sounds/a.wav", "RIFF" } }, "autre"); refused ("autre format");
        bad.replaceWithText ("PK pas une archive"); refused ("fichier abîmé");
        { juce::MemoryBlock mb; file.loadFileAsData (mb); const auto half = a.dir.getSiblingFile ("moitie.voixpack"); half.replaceWithData (mb.getData(), mb.getSize() / 2); const auto p = packs::inspect (half); r.check (p.error.isNotEmpty(), u8 ("archive coupée en deux : ") + p.error); half.deleteFile(); }
        r.check (packs::safeName ("CON") == "_CON" && packs::safeName ("nul.wav") == "_nul.wav" && packs::safeName ("a/b\\c:d*?.\n") == "abcd" && packs::safeName ("  ...  ").isEmpty(), u8 ("noms réservés et caractères interdits"));
        bad.deleteFile();
    }

    r.title ("Fermer VoixLab pendant un travail");
    {
        // cinq sons de trois minutes : chaque travail dure assez longtemps pour être coupé en route
        const auto heavy = a.dir.getSiblingFile ("voixlab-lourd");
        heavy.createDirectory();
        for (int i = 0; i < 5; ++i)
        {
            juce::AudioBuffer<float> b (1, 180 * 48000);
            juce::Random rnd (i);
            for (int n = 0; n < b.getNumSamples(); ++n) b.setSample (0, n, 0.2f * rnd.nextFloat() - 0.1f);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (heavy.getChildFile ("Long " + juce::String (i) + ".wav").createOutputStream().release(), 48000, 1, 16, {}, 0));
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        }
        const auto size = heavy.getChildFile ("Long 0.wav").getSize();
        const auto close = [] { const auto t = juce::Time::getMillisecondCounter(); juce::Thread::sleep (8); background::finish (20000); return (int) (juce::Time::getMillisecondCounter() - t); };
        const auto leftovers = [&] (const juce::File& f) { return a.dir.getParentDirectory().findChildFiles (juce::File::findFiles, false, f.getFileNameWithoutExtension() + "_temp*").size(); };

        backup::Sounds sounds;
        for (auto& f : heavy.findChildFiles (juce::File::findFiles, false)) sounds.push_back ({ f.getFileName(), f });
        const auto save = a.dir.getSiblingFile ("voixlab-coupee.voixsave");
        backup::Work work;
        const auto plan2 = backup::prepare (a.settings, sounds, true, true, "2.8.0");
        std::atomic<int> state { 0 };
        background::run ([&] { state = backup::write (plan2, save, work).wasOk() ? 1 : 2; });
        const int ms = close();
        r.check (background::running == 0 && state != 0 && leftovers (save) == 0 && (state == 2 ? ! save.exists() : backup::open (save, work).error.isEmpty()), u8 ("pendant une sauvegarde : arrêtée en ") + juce::String (ms) + " ms, aucun reste");
        save.deleteFile();

        Shelf b;
        b.open();
        std::atomic<bool> told { false };
        b.lib.importFilesAsync ({ heavy.getFullPathName() }, {}, false, [&] (SoundLibrary::Import) { told = true; });
        const int ms2 = close();
        bool whole = true;
        for (auto& f : b.dir.findChildFiles (juce::File::findFiles, true)) whole = whole && f.getSize() == size && f.hasFileExtension ("wav");
        r.check (background::running == 0 && whole, u8 ("pendant un ajout de sons : arrêté en ") + juce::String (ms2) + u8 (" ms, que des fichiers entiers"));
        pumpMessages (2000, [&] { return told.load(); });

        b.lib.importFilesAsync ({ heavy.getFullPathName() }, {}, true, [&] (SoundLibrary::Import) { told = true; });
        told = false; pumpMessages (60000, [&] { return told.load(); });
        Deck db (b.rig.engine, b.lib, b.settings);
        HotkeyManager hb;
        packs::Export big; big.name = "Gros";
        for (auto& e2 : b.lib.getEntries()) big.keys.add (e2.key);
        auto plan3 = packs::prepare (big, db, b.lib, hb);
        const auto pack = a.dir.getSiblingFile ("voixlab-coupe.voixpack");
        state = 0;
        background::run ([&] { state = packs::write (plan3, pack).wasOk() ? 1 : 2; });
        const int ms3 = close();
        r.check (background::running == 0 && plan3.sounds >= 5 && state != 0 && leftovers (pack) == 0 && (state == 2 ? ! pack.exists() : packs::inspect (pack).error.isEmpty()), u8 ("pendant la création d'un pack : arrêtée en ") + juce::String (ms3) + " ms, aucun reste");
        pack.deleteFile();
        heavy.deleteRecursively();
        for (auto* q : { "sb.", "sound." }) for (auto& key : b.settings.keysStartingWith (q)) b.settings.remove (key);
    }
    file.deleteFile();
    for (auto* q : { "sb.", "sound." }) for (auto& key : a.settings.keysStartingWith (q)) a.settings.remove (key);
}
