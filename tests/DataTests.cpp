// Profils, sauvegardes et mises à jour. Tout se passe dans le dossier temporaire des tests, sans réseau.
#include "TestKit.h"
#include "Profiles.h"
#include "Trial.h"
#include "audio/CustomChain.h"

using namespace testkit;

namespace
{
/** De faux réglages : un texte par partie, et le compte des changements appliqués. */
struct World
{
    std::map<int, juce::String> now;
    juce::StringArray applied;
    juce::String front;
    Settings settings;
    std::unique_ptr<Profiles> profiles;

    explicit World (bool fresh = true)
    {
        if (fresh) for (auto& k : settings.keysStartingWith ("prof.")) settings.remove (k);
        for (int p : { 1, 2, 4, 8, 16, 32, 64, 128 }) now[p] = "a" + juce::String (p);
        open();
    }
    void open()
    {
        profiles = std::make_unique<Profiles> (settings);
        profiles->capture = [this] (int p) { return now[p]; };
        profiles->apply = [this] (int p, const juce::String& v) { now[p] = v; applied.add (juce::String (p) + "=" + v); };
        profiles->frontApp = [this] { return front; };
    }
    /** Laisse passer du temps avec cette appli au premier plan. */
    void stay (const juce::String& app, double ms) { front = app; for (double t = 0; t < ms; t += 100) profiles->watch (clock += 100); }
    juce::String active() const { return profiles->getActive().name; }
    double clock = 0;
};
}

void profileTests (Report& r)
{
    r.title ("Profils");
    {
        World w;
        auto& p = *w.profiles;
        r.check (p.getAll().size() == 1 && p.getActive().name == u8 ("Par défaut") && ! p.isModified(), u8 ("au départ : « Par défaut » seul, actif"));
        const auto jeu = p.create ("Jeu", 0);
        r.check (w.active() == "Jeu" && w.applied.isEmpty(), u8 ("un nouveau profil prend les réglages en cours : rien ne change"));
        w.now[Profile::voice] = "robot";
        w.now[Profile::look] = "bleu";
        r.check (p.isModified(), u8 ("une retouche se voit"));
        p.activate ("defaut");
        r.check (w.now[Profile::voice] == "a1" && w.now[Profile::look] == "bleu", u8 ("retour à « Par défaut » : sa voix revient ; l'apparence, commune, garde le dernier choix"));
        r.check (p.find (jeu)->draft.count (Profile::voice) == 1, u8 ("la retouche reste en brouillon dans « Jeu »"));
        w.now[Profile::mix] = "fort";
        p.activate (jeu);
        r.check (w.now[Profile::voice] == "robot" && w.now[Profile::mix] == "a2" && p.isModified(), u8 ("« Jeu » : brouillon et volumes à lui"));
        p.revertChanges();
        r.check (w.now[Profile::voice] == "a1" && ! p.isModified(), u8 ("Annuler : retour aux réglages enregistrés"));
        w.now[Profile::voice] = u8 ("démon");
        p.saveChanges();
        r.check (! p.isModified(), "Enregistrer");
        w.now[Profile::soundsPlace] = "Bruitages";
        r.check (! p.isModified(), u8 ("changer de dossier n'est pas une retouche"));
        p.activate ("defaut");
        r.check (w.now[Profile::mix] == "fort" && w.now[Profile::soundsPlace] == "a64", u8 ("« Par défaut » a gardé son volume et son dossier"));

        // parties cochées et décochées
        p.activate (jeu);
        r.check (w.now[Profile::soundsPlace] == "Bruitages", u8 ("le dossier ouvert de « Jeu » revient"));
        p.setPart (jeu, Profile::mix, false);
        r.check (w.now[Profile::mix] == "fort", u8 ("volumes décochés : ceux de « Par défaut » reviennent tout de suite"));
        p.setPart (jeu, Profile::look, true);
        w.now[Profile::look] = "vert";
        p.activate ("defaut");
        r.check (w.now[Profile::look] == "bleu", u8 ("apparence cochée : elle ne déborde plus sur les autres"));

        // copie, suppression, relance
        const auto copy = p.duplicate (jeu);
        r.check (p.find (copy) != nullptr && p.find (copy)->name == "Jeu (copie)" && ! p.find (copy)->automatic && w.active() == u8 ("Par défaut"), u8 ("une copie, inactive et sans appli"));
        p.activate (jeu);
        const auto gone = p.remove (jeu);
        r.check (w.active() == u8 ("Par défaut") && w.now[Profile::voice] == "a1", u8 ("profil actif supprimé : « Par défaut » reprend"));
        p.restore (gone.first, gone.second);
        r.check (p.getAll()[1].uid == jeu, u8 ("suppression annulée : même place"));
        p.activate (jeu);
        w.open();
        r.check (w.active() == "Jeu" && w.profiles->getAll().size() == 3 && w.profiles->isModified(), u8 ("VoixLab relancé : même profil, et ses retouches toujours en brouillon"));
        const auto before = w.settings.getString ("prof.list");
        w.open(); w.profiles->setOnLeave (jeu, 0);
        r.check (w.settings.getString ("prof.list") == before, u8 ("relire et réécrire ne change rien"));
    }

    r.title (u8 ("Profils : changer tout seul (T27)").toRawUTF8());
    {
        World w;
        auto& p = *w.profiles;
        const auto jeu = p.create ("Jeu", 0);
        w.now[Profile::voice] = "robot"; p.saveChanges();
        p.addApp (jeu, "C:\\Jeux\\Truc\\Jeu.EXE"); p.setAutomatic (jeu, true);
        p.activate ("defaut");
        const auto autre = p.create ("Course", 0);
        w.now[Profile::voice] = "radio"; p.saveChanges();
        p.addApp (autre, "course.exe"); p.setAutomatic (autre, true);
        p.activate ("defaut");
        w.stay ("discord.exe", 1500);
        r.check (w.active() == u8 ("Par défaut"), u8 ("une appli sans profil ne change rien"));
        w.stay ("jeu.exe", 500);
        r.check (w.active() == u8 ("Par défaut"), u8 ("passage bref : on attend 0,7 s"));
        w.stay ("jeu.exe", 500);
        r.check (w.active() == "Jeu" && w.now[Profile::voice] == "robot", u8 ("le jeu devant : son profil"));
        w.stay ("*", 5000);
        r.check (w.active() == "Jeu", u8 ("VoixLab devant : rien ne bouge"));
        w.stay ("discord.exe", 1500);
        r.check (w.active() == u8 ("Par défaut") && w.now[Profile::voice] == "a1", u8 ("retour sur Discord : le profil d'avant"));
        w.stay ("*", 2000); w.stay ("jeu.exe", 1500);
        r.check (w.active() == "Jeu", u8 ("retour dans le jeu en passant par VoixLab"));
        w.stay ("course.exe", 1500);
        r.check (w.active() == "Course", u8 ("deux jeux ouverts : celui de devant"));
        w.stay ("explorer.exe", 1500);
        r.check (w.active() == u8 ("Par défaut"), u8 ("les deux fermés : le profil du départ, pas celui de l'autre jeu"));

        w.stay ("jeu.exe", 1500); w.stay ("*", 500);
        p.activate (autre);
        w.stay ("jeu.exe", 4000);
        r.check (w.active() == "Course", u8 ("choisi à la main : il tient tant que le même jeu reste devant"));
        w.stay ("discord.exe", 1500); w.stay ("jeu.exe", 1500);
        r.check (w.active() == "Jeu", u8 ("après être passé ailleurs, l'automatisme reprend"));
        p.setLocked (true);
        w.stay ("discord.exe", 3000);
        r.check (w.active() == "Jeu", u8 ("verrouillé : il reste"));
        p.setLocked (false);
        w.stay ("discord.exe", 1500);
        r.check (w.active() == "Course", u8 ("déverrouillé : il suit de nouveau, et rend le profil choisi avant"));
        p.setAutomaticOn (false);
        w.stay ("jeu.exe", 3000);
        r.check (w.active() == "Course", u8 ("automatisme suspendu"));
        p.setAutomaticOn (true);
        w.stay ("jeu.exe", 1500);
        r.check (w.active() == "Jeu", u8 ("automatisme remis"));
        w.open();
        w.stay ("discord.exe", 1500);
        r.check (w.active() == "Course", u8 ("fermé pendant une partie, relancé sans le jeu : retour au profil d'avant"));
        w.profiles->setOnLeave (jeu, Profile::keep);
        w.stay ("jeu.exe", 1500); w.stay ("discord.exe", 1500);
        r.check (w.active() == "Jeu", u8 ("« Garder ce profil »"));
        const auto had = w.profiles->addApp (autre, "jeu.exe");
        r.check (had == "Jeu" && w.profiles->find (jeu)->apps.isEmpty(), u8 ("une appli n'appartient qu'à un profil"));
        w.stay ("", 3000);
        r.check (w.active() == "Jeu", u8 ("Windows ne répond pas : rien ne bouge"));
    }
}

//==============================================================================
void trialTests (Report& r)
{
    const Speech voice (7);
    const auto mic = [&voice] (juce::int64 i) { return voice (i); };
    r.title (u8 ("Essai privé : enregistrer hors de l'appel (T18)").toRawUTF8());
    {
        Rig rig;
        Settings settings;
        HotkeyManager hotkeys;
        PresetManager presets (rig.engine.voice, settings, hotkeys);
        rig.engine.voice.selected = rig.engine.voice.indexOf ("demon");
        rig.engine.voice.enabled = true;
        const auto before = presets.toText();
        rig.run (1.0, mic);
        r.check (rmsDb (rig.call, rig.at (0.5), rig.at (1.0)) > -50.0, u8 ("avant : ta voix part dans l'appel"));
        auto trial = std::make_unique<Trial> (rig.engine);
        trial->setVoice (Trial::a, presets.presetOf (rig.engine.voice.indexOf ("natural")));
        trial->setVoice (Trial::b, presets.presetOf (rig.engine.voice.indexOf ("robot")));
        r.check (trial->record (1.5).isEmpty(), u8 ("l'enregistrement démarre"));
        const double t0 = rig.time;
        for (int i = 0; i < 40 && trial->getState() != Trial::State::ready; ++i) { rig.run (0.1, mic); pumpMessages (45); }
        r.check (trial->getState() == Trial::State::ready && std::abs (trial->getSeconds() - 1.5) < 0.05, u8 ("une phrase de 1,5 s"));
        r.check (peak (rig.call, rig.at (t0 + 0.15), rig.call.size()) == 0.0f, u8 ("pendant l'essai : rien, pas même un reste, dans l'appel"));
        pumpMessages (6000, [&] { return trial->isReady (Trial::a) && trial->isReady (Trial::b); });
        r.check (trial->isReady (Trial::a) && trial->isReady (Trial::b), u8 ("A et B calculées à part"));
        r.check (presets.toText() == before, u8 ("la voix en direct n'a pas changé"));
        const double t1 = rig.time;
        rig.run (0.5, mic);
        r.check (peak (rig.call, rig.at (t1), rig.call.size()) == 0.0f, u8 ("toujours rien dans l'appel tant que l'essai est ouvert"));
        trial = nullptr;
        const double t2 = rig.time;
        rig.run (1.5, mic);
        r.check (rmsDb (rig.call, rig.at (t2 + 0.5), rig.at (t2 + 1.5)) > -50.0, u8 ("essai fermé : ta voix repart"));
        rig.engine.setGate (CallGate::muted, true);
        { Trial again (rig.engine); r.check (again.record (1.0).isEmpty(), u8 ("un essai est possible micro coupé")); rig.run (0.3, mic); pumpMessages (60); }
        const double t3 = rig.time;
        rig.run (0.6, mic);
        r.check (rig.engine.gate.has (CallGate::muted) && peak (rig.call, rig.at (t3), rig.call.size()) == 0.0f, u8 ("et le micro reste coupé après"));
    }

    r.title (u8 ("Essai privé : coupé en cours de route (T19)").toRawUTF8());
    {
        Rig rig;
        rig.run (0.3, mic);
        Trial trial (rig.engine);
        trial.record (3.0);
        for (int i = 0; i < 6; ++i) { rig.run (0.1, mic); pumpMessages (45); }
        r.check (trial.getState() == Trial::State::recording, u8 ("enregistrement en cours"));
        rig.engine.setGate (CallGate::muted, true);
        for (int i = 0; i < 6; ++i) { rig.run (0.1, mic); pumpMessages (45); }
        r.check (trial.getState() == Trial::State::failed && ! trial.hasTake(), u8 ("tu coupes ton micro : l'essai s'arrête et ne garde rien"));
    }

    r.title (u8 ("Essai privé : le rendu").toRawUTF8());
    {
        std::vector<float> in (48000 * 3);
        for (size_t i = 0; i < in.size(); ++i) in[i] = 0.7f * voice ((juce::int64) i);
        VoiceEngine v;
        Settings settings;
        HotkeyManager hotkeys;
        PresetManager presets (v, settings, hotkeys);
        const auto same = Trial::render (in, 48000.0, presets.presetOf (v.indexOf ("natural")));
        r.check (distance (in, same, 0, in.size()) < 1.0e-6f, u8 ("Naturel, réglages neutres : exactement la même phrase, au même moment"));
        int bad = 0;
        juce::StringArray late;
        for (int i = 0; i < v.getNumEffects(); ++i)
        {
            const auto out = Trial::render (in, 48000.0, presets.presetOf (i));
            bool ok = out.size() == in.size();
            for (float x : out) ok = ok && std::isfinite (x) && std::abs (x) <= 1.0f;
            if (! ok) ++bad;
        }
        r.check (bad == 0, u8 ("tous les effets : bonne durée, rien d'infini, rien au-dessus du maximum"));
        for (auto* id : { "pitch", "gender", "phone", "robot" })
        {
            const auto out = Trial::render (in, 48000.0, presets.presetOf (v.indexOf (id)));
            // enveloppes (10 ms) : décalage qui les fait le mieux coïncider
            const int w = 480, n = (int) in.size() / w;
            std::vector<double> a ((size_t) n), b ((size_t) n);
            for (int k = 0; k < n; ++k) for (int j = 0; j < w; ++j) { a[(size_t) k] += std::abs (in[(size_t) (k * w + j)]); b[(size_t) k] += std::abs (out[(size_t) (k * w + j)]); }
            int best = 0; double top = -1;
            for (int lag = -12; lag <= 12; ++lag) { double s = 0; for (int k = 12; k < n - 12; ++k) s += a[(size_t) k] * b[(size_t) (k + lag)]; if (s > top) { top = s; best = lag; } }
            if (std::abs (best) > 1) late.add (juce::String (id) + " " + juce::String (best * 10) + " ms");
        }
        r.check (late.isEmpty(), u8 ("les versions sont calées entre elles") + (late.isEmpty() ? juce::String() : " (" + late.joinIntoString (", ") + ")"));
        std::vector<float> loud = in;
        for (float& x : loud) x *= 0.5f;
        const float d = Trial::loudness (in, 48000.0) - Trial::loudness (loud, 48000.0);
        r.check (std::abs (d - 6.02f) < 0.1f, u8 ("volume perçu : deux fois moins fort = 6 dB de moins"));
    }

    r.title (u8 ("Voix : consonnes nettes et voix déjà gardées").toRawUTF8());
    {
        VoiceEngine v;
        Settings settings;
        HotkeyManager hotkeys;
        PresetManager presets (v, settings, hotkeys);
        const auto fileOf = [] (const char* effect, const char* params)
        {
            const auto f = Settings::folderForTests().getChildFile ("ancienne.voixlab");
            f.replaceWithText (juce::String (R"({"version":1,"name":"Avant","effect":")") + effect + R"(","params":{)" + params + R"(},"dosage":1,"volume":0.5})");
            return f;
        };
        juce::String error;
        int kept = 0;
        for (auto* id : { "gender", "pitch", "natural" })
        {
            const auto* p = presets.find (presets.importFrom (fileOf (id, R"("timbre":0.4)"), error));
            if (p != nullptr && p->main.params.count ("crisp") && p->main.params.at ("crisp") == 0.0f) ++kept;
        }
        r.check (kept == 3, u8 ("une voix gardée avant le curseur « Consonnes » reste sur « Douces »"));
        const auto* other = presets.find (presets.importFrom (fileOf ("robot", R"("pitch":0.4)"), error));
        r.check (other != nullptr && ! other->main.params.count ("crisp"), u8 ("les autres effets ne reçoivent rien de nouveau"));
        const auto fresh = presets.presetOf (v.indexOf ("gender"));
        r.check (fresh.main.params.count ("crisp") && fresh.main.params.at ("crisp") == 1.0f, u8 ("une voix neuve part sur « Nettes »"));

        // Une voix tenue, un silence, puis un « t » : souffle aigu qui démarre d'un coup
        std::vector<float> in (48000);
        juce::Random rnd (3);
        for (int i = 0; i < 48000; ++i)
        {
            const double t = i / 48000.0;
            float x = 0;
            if (t < 0.45 || t > 0.60) for (int h = 1; h < 20; ++h) x += (float) (0.12 / h * std::sin (juce::MathConstants<double>::twoPi * 130.0 * h * t));
            in[(size_t) i] = x;
        }
        float z1 = 0;
        for (int i = (int) (0.52 * 48000); i < (int) (0.58 * 48000); ++i)
        {
            const float n = rnd.nextFloat() * 2.0f - 1.0f;
            in[(size_t) i] += 0.35f * (n - z1) * std::exp (-(float) (i - 0.52 * 48000) / 900.0f);
            z1 = n;
        }
        const auto before = [] (const std::vector<float>& y) { const int a = (int) (0.52 * 48000); return rmsDb (y, (size_t) (a - 330), (size_t) (a - 40)) - rmsDb (y, (size_t) a, (size_t) (a + 290)); };
        auto soft = fresh, crisp = fresh;
        soft.main.params["voice"] = crisp.main.params["voice"] = 0.8f;
        soft.main.params["crisp"] = 0.0f;
        const auto a = before (Trial::render (in, 48000.0, soft)), b = before (Trial::render (in, 48000.0, crisp));
        r.check (b < a - 4.0, u8 ("« t » : le souffle ne part plus avant l'attaque (") + juce::String (a, 1) + u8 (" dB avant, ") + juce::String (b, 1) + " dB maintenant)");
    }

    r.title (u8 ("Voix : le délai annoncé").toRawUTF8());
    {
        VoiceEngine v;
        v.prepare (48000.0, 480);
        auto& natural = v.getEffect (v.indexOf ("natural"));
        std::vector<float> x (480), y (480);
        const auto told = [&] (Effect& e) { for (int k = 0; k < 3; ++k) e.process (x.data(), y.data(), 480); return 1000.0 * e.getProcessingSeconds(); };
        r.check (told (natural) == 0.0, u8 ("Naturel sans rien toucher : aucun délai"));
        natural.setParam (0, 0.4f);
        const double shifted = told (natural);
        r.check (shifted > 20.0 && shifted < 60.0, u8 ("Naturel plus grave : le délai du calcul est compté (") + juce::String (shifted, 1) + " ms)");
        natural.setParam (0, 0.5f);
        r.check (told (natural) == 0.0, u8 ("retour à la normale : plus de délai"));
        auto& mine = v.getEffect (v.indexOf ("custom"));
        auto* chain = CustomEffectApi::of (mine);
        chain->setDesc ({ chain::makeBrick (chain::Type::pitch) });
        r.check (told (mine) > 20.0, u8 ("« Mon effet » avec une brique Hauteur : compté aussi"));
        chain->setBrickOn (0, false);
        r.check (told (mine) == 0.0, u8 ("brique éteinte : plus de délai"));
    }

    r.title (u8 ("Voix : les points de départ").toRawUTF8());
    {
        VoiceEngine v;
        int count = 0, bad = 0;
        for (int i = 0; i < v.getNumEffects(); ++i)
        {
            auto& fx = v.getEffect (i);
            for (auto& s : fx.getStarts())
            {
                ++count;
                for (auto& [id, value] : s.values)
                {
                    bool known = false;
                    for (int p = 0; p < fx.getNumParams(); ++p) known = known || fx.getSpec (p).id == id;
                    if (! known || value < 0.0f || value > 1.0f) ++bad;
                }
            }
        }
        r.check (count == 3 && bad == 0, u8 ("trois réglages sobres, tous sur de vrais curseurs"));
    }
}
