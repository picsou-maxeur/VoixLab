// Sauvegardes et restauration : deux « ordinateurs » imaginaires, chacun dans son dossier temporaire.
#include "TestKit.h"
#include "Backup.h"
#include "Presets.h"

using namespace testkit;

namespace
{
/** Un PC : ses réglages, sa bibliothèque et ses appareils. */
struct Desk
{
    explicit Desk (const char* name) : home (Settings::folderForTests().getSiblingFile (juce::String ("pc-") + name)), before (Settings::folderForTests())
    {
        home.deleteRecursively();
        home.createDirectory();
        use();
    }
    ~Desk() { Settings::folderForTests() = before; }
    void use() const { Settings::folderForTests() = home; }
    juce::File sounds() const { return home.getChildFile ("Sons"); }
    void write (const juce::String& key, const juce::String& content) const { const auto f = sounds().getChildFile (key); f.getParentDirectory().createDirectory(); f.replaceWithText (content); }
    juce::String read (const juce::String& key) const { return sounds().getChildFile (key).loadFileAsString(); }
    backup::Sounds library() const
    {
        backup::Sounds s;
        for (auto& f : sounds().findChildFiles (juce::File::findFiles, true)) if (! f.getFileName().startsWith (".")) s.push_back ({ f.getRelativePathFrom (sounds()).replaceCharacter ('\\', '/'), f });
        std::sort (s.begin(), s.end());
        return s;
    }
    backup::Here here (const Settings& s) const { return { s.getAll(), library(), sounds(), { "Micro du bureau" }, { "Haut-parleurs", "Casque du bureau" }, }; }
    /** Tout ce qui existe, pour vérifier que rien n'a bougé. */
    juce::String fingerprint (const Settings& s) const
    {
        juce::String t;
        for (auto& [k, v] : s.getAll()) if (! backup::staysHere (k)) t << k << "=" << v << "\n";
        for (auto& [k, f] : library()) t << k << ":" << f.loadFileAsString() << "\n";
        for (auto& f : sounds().getParentDirectory().findChildFiles (juce::File::findDirectories, false, ".restauration*")) t << "RESTE " << f.getFileName();
        return t;
    }
    juce::File home, before;
};

const auto kVoice = u8 (R"([{"uid":"v1","name":"Grosse voix","effect":"demon","params":{"depth":0.6,"rage":0.4},"dosage":1.0,"volume":0.5},{"uid":"v2","name":"Radio","effect":"walkie","params":{"noise":0.3},"dosage":1.0,"volume":0.5}])");
const auto kLists = u8 (R"([{"uid":"l1","name":"Soirée","tracks":["Bruits/Porte.wav","Été à l'eau.wav"]}])");
const auto kProfiles = R"([{"uid":"defaut","name":"x","icon":0,"parts":63,"apps":[],"saved":[]},{"uid":"p1","name":"Jeu","icon":0,"auto":true,"parts":15,"apps":["jeu.exe"],"saved":[[2,"[]"]]}])";

bool same (const juce::String& a, const juce::String& b) { return juce::JSON::toString (juce::JSON::parse (a)) == juce::JSON::toString (juce::JSON::parse (b)); }

void fill (Desk& d, Settings& s)
{
    d.write ("Bruits/Porte.wav", "RIFF porte");
    d.write (u8 ("Été à l'eau.wav"), "RIFF ete " + juce::String::repeatedString ("0123456789", 30000));
    d.write (backup::recordingsFolder() + "/Moi 1.wav", "RIFF ma voix");
    d.home.getChildFile ("Images").createDirectory();
    juce::Image img (juce::Image::ARGB, 20, 20, true);
    img.clear (img.getBounds(), juce::Colours::orange);
    juce::FileOutputStream out (d.home.getChildFile ("Images").getChildFile ("abc.png"));
    juce::PNGImageFormat().writeImageToStream (img, out);
    s.set ("presets.list", kVoice);
    s.set ("presets.active", "v1");
    s.set ("sb.lists", kLists);
    s.set ("prof.list", kProfiles);
    s.set ("prof.active", "defaut");
    s.set ("hk.sb.play.Bruits/Porte.wav", "116:000");
    s.set ("hk.mic.toggleMute", "119:000");
    s.set (u8 ("sound.Été à l'eau.wav.vol"), 1.5);
    s.set (u8 ("sound.Été à l'eau.wav.start"), 0.25);
    s.set ("sound.Bruits/Porte.wav.img", "abc.png");
    s.set ("sound.Bruits/Porte.wav.fav", true);
    s.set ("sb.master", 0.7);
    s.set ("ui.accent", "violet");
    s.set ("audio.in", "Micro du salon");
    s.set ("audio.out", "CABLE Input");
    s.set ("monitor.device", "Casque du bureau");
    s.set ("call.micMuted", true);
    s.set ("win.state", "10 20 1280 800");
    s.set ("update.last", "123");
    s.set ("sb.importDir", d.home.getFullPathName());
    s.saveNow();
}
} // namespace

void backupTests (Report& r)
{
    backup::Work work;
    Desk a ("a");
    Settings sa;
    fill (a, sa);
    const auto file = a.home.getSiblingFile ("complete.voixsave"), light = a.home.getSiblingFile ("legere.voixsave");

    r.title (u8 ("Sauvegarde : aller-retour (T25)").toRawUTF8());
    {
        const auto plan = backup::prepare (sa, a.library(), true, true, "2.8.0");
        r.check (plan.count.sounds == 3 && plan.count.recordings == 1 && plan.count.voices == 2 && plan.count.lists == 1 && plan.count.profiles == 1 && plan.count.hotkeys == 2, u8 ("ce qui sera inclus est annoncé juste"));
        const auto done = backup::write (plan, file, work);
        const auto back = backup::open (file, work);
        r.check (done.wasOk() && back.error.isEmpty() && back.full && back.app == "2.8.0" && back.settings == plan.settings && back.count.sounds == 3 && back.images.size() == 1, u8 ("complète : relue à l'identique, sons et image compris"));
        bool leak = false;
        juce::ZipFile z (file);
        for (int i = 0; i < z.getNumEntries(); ++i) { std::unique_ptr<juce::InputStream> in (z.createStreamForEntry (i)); leak = leak || in->readEntireStreamAsString().contains (a.home.getFullPathName()) || z.getEntry (i)->filename.contains (a.home.getFileName()); }
        r.check (! leak, u8 ("aucun chemin de l'ordinateur dedans"));
        r.check (! back.settings.count ("call.micMuted") && ! back.settings.count ("win.state") && ! back.settings.count ("update.last"), u8 ("ni coupure en cours, ni place des fenêtres, ni mises à jour"));
        const auto plan2 = backup::prepare (sa, a.library(), false, false, "2.8.0");
        const auto ok2 = backup::write (plan2, light, work);
        const auto back2 = backup::open (light, work);
        r.check (ok2.wasOk() && ! back2.full && back2.settings == back.settings && back2.count.sounds == 3 && light.getSize() < 6000, u8 ("réglages seuls : aucun fichier audio, ") + juce::String (light.getSize()) + " octets");
        const auto plan3 = backup::prepare (sa, a.library(), true, false, "2.8.0");
        const auto file3 = a.home.getSiblingFile ("sans.voixsave");
        backup::write (plan3, file3, work);
        juce::ZipFile z3 (file3);
        int audio = 0;
        for (int i = 0; i < z3.getNumEntries(); ++i) audio += z3.getEntry (i)->filename.startsWith ("sounds/") ? 1 : 0;
        r.check (audio == 2 && plan3.count.sounds == 2, u8 ("sans mes enregistrements : ils restent chez moi"));
        backup::Work stop;
        stop.cancelled = true;
        const auto gone = a.home.getSiblingFile ("annulee.voixsave");
        r.check (backup::write (plan, gone, stop).failed() && ! gone.exists() && a.home.getParentDirectory().findChildFiles (juce::File::findFiles, false, "annulee*").isEmpty(), u8 ("annulée : aucun fichier à moitié écrit"));
    }

    r.title (u8 ("Sauvegarde : fichiers abîmés ou piégés").toRawUTF8());
    {
        juce::MemoryBlock good;
        file.loadFileAsData (good);
        const auto bad = a.home.getSiblingFile ("mauvaise.voixsave");
        const auto refused = [&] (const juce::String& what) { const auto e = backup::open (bad, work).error; r.check (e.isNotEmpty(), what + " : " + e); };
        auto broken = good;
        broken[broken.getSize() / 2] = (char) (broken[broken.getSize() / 2] ^ 0x55);
        bad.replaceWithData (broken.getData(), broken.getSize());
        refused (u8 ("un octet changé"));
        bad.replaceWithData (good.getData(), good.getSize() / 2);
        refused (u8 ("fichier coupé en deux"));
        bad.replaceWithText ("bonjour");
        refused (u8 ("autre chose"));
        const auto make = [&] (const juce::String& manifest, const juce::String& settings)
        {
            juce::ZipFile::Builder z;
            z.addEntry (new juce::MemoryInputStream (manifest.toRawUTF8(), manifest.getNumBytesAsUTF8(), true), 5, "manifest.json", {});
            z.addEntry (new juce::MemoryInputStream (settings.toRawUTF8(), settings.getNumBytesAsUTF8(), true), 5, "settings.json", {});
            z.addEntry (new juce::MemoryInputStream ("RIFF", 4, true), 0, "sounds/0001.wav", {});
            bad.deleteFile();
            juce::FileOutputStream o (bad);
            z.writeToStream (o, nullptr);
        };
        juce::MemoryInputStream one ("{\"a\":1}", 7, false), riff ("RIFF", 4, false);
        const auto sum = juce::String::toHexString ((juce::int64) packs::hashOf (one)), audio = juce::String::toHexString ((juce::int64) packs::hashOf (riff));
        const auto manifest = [&] (const juce::String& key, const juce::String& extra = {}) { return "{\"format\":\"voixlab-backup\",\"version\":1," + extra + "\"schema\":2,\"full\":true,\"settings\":\"" + sum + "\",\"sounds\":[{\"key\":\"" + key + "\",\"file\":\"sounds/0001.wav\",\"size\":4,\"hash\":\"" + audio + "\"}]}"; };
        make (manifest ("Bon.wav"), "{\"a\":1}");
        r.check (backup::open (bad, work).error.isEmpty(), u8 ("(le même, sans piège, est accepté)"));
        for (auto* key : { "../../evil.wav", "C:/evil.wav", "a/../../evil.wav", "CON.wav", "evil.exe", "a\\\\b.wav" }) { make (manifest (key), "{\"a\":1}"); refused (u8 ("chemin interdit ") + key); }
        make (manifest ("Bon.wav"), "{\"a\":2}");
        refused (u8 ("réglages modifiés à la main"));
        make (manifest ("Bon.wav").replace ("\"schema\":2", "\"schema\":3"), "{\"a\":1}");
        refused (u8 ("version plus récente"));
    }

    r.title (u8 ("Restauration : sur un autre PC, vide (T25)").toRawUTF8());
    {
        Desk b ("b");
        Settings sb;
        sb.set ("call.micMuted", true);
        sb.set ("call.silence", true);
        auto m = backup::compare (backup::open (file, work), b.here (sb), work);
        r.check (m.added.sounds == 3 && m.added.voices == 2 && m.added.profiles == 1 && m.added.lists == 1 && m.added.hotkeys == 2, u8 ("aperçu : 3 sons, 2 voix, 1 profil, 1 playlist, 2 raccourcis"));
        r.check (m.absent.size() == 2 && m.conflicts.size() == 2 && m.conflicts[0].kind == backup::Conflict::device && m.conflicts[0].choice == 0, u8 ("micro et sortie absents ici : signalés, rien n'est choisi à ta place"));
        auto ready = backup::stage (m, b.home, "2.8.0", work);
        r.check (ready.error.isEmpty() && b.library().empty() && ! sb.has ("presets.list") && ready.journal.safety.existsAsFile(), u8 ("tout est prêt, copie de sécurité faite, rien n'a encore changé"));
        r.check (backup::commit (ready, sb), u8 ("restauration faite"));
        r.check (b.read ("Bruits/Porte.wav") == "RIFF porte" && b.read (u8 ("Été à l'eau.wav")).length() == 300009 && b.library().size() == 3, u8 ("les sons sont là, accents compris"));
        r.check (same (sb.getString ("presets.list"), sa.getString ("presets.list")) && sb.getString ("sb.master") == sa.getString ("sb.master") && sb.getString (u8 ("sound.Été à l'eau.wav.vol")) == "1.5" && sb.getString ("hk.sb.play.Bruits/Porte.wav") == "116:000", u8 ("voix, volumes, découpes et touches aussi"));
        const auto image = b.home.getChildFile ("Images").getChildFile (sb.getString ("sound.Bruits/Porte.wav.img"));
        r.check (juce::ImageFileFormat::loadFrom (image).getWidth() == 20, u8 ("et l'image du son"));
        r.check (sb.getBool ("call.micMuted", false) && sb.getBool ("call.silence", false), u8 ("micro coupé et silence général : toujours en place"));
        r.check (! sb.has ("audio.out") && ! sb.has ("audio.in"), u8 ("aucun appareil absent n'est imposé"));
        const auto j = backup::readJournal (b.home);
        r.check (j.valid && j.finished && ! j.seen && j.added.size() == 4 && j.lines.size() >= 4 && b.home.findChildFiles (juce::File::findDirectories, false, ".restauration*").isEmpty(), u8 ("résumé gardé, dossier de travail nettoyé"));

        m = backup::compare (backup::open (file, work), b.here (sb), work);
        int real = 0;
        for (auto& c : m.conflicts) real += c.kind != backup::Conflict::device ? 1 : 0;
        r.check (real == 0 && m.added.sounds + m.added.voices + m.added.lists + m.added.hotkeys + m.added.profiles == 0 && m.same == 3, u8 ("restaurer une deuxième fois : rien à faire, aucune copie en double"));

        auto undo = backup::stageUndo (backup::readJournal (b.home), sb.getAll(), b.sounds(), b.home, work);
        r.check (undo.error.isEmpty() && backup::commit (undo, sb) && b.library().empty() && ! sb.has ("presets.list") && ! sb.has ("hk.mic.toggleMute") && sb.getBool ("call.micMuted", false), u8 ("retour en arrière : tout est redevenu comme avant"));
        a.use();
    }

    r.title (u8 ("Restauration : sur un PC déjà réglé, avec des désaccords").toRawUTF8());
    for (int pick = 0; pick < 3; ++pick)
    {
        Desk c ("c");
        Settings sc;
        fill (c, sc);
        c.write ("Bruits/Porte.wav", "RIFF une autre porte");
        c.write ("Ici seulement.wav", "RIFF ici");
        c.sounds().getChildFile (u8 ("Été à l'eau.wav")).deleteFile();
        sc.set ("presets.list", kVoice.replace ("0.6", "0.9"));
        sc.set ("sb.lists", kLists.replace ("]}", ",\"Ici seulement.wav\"]}"));
        sc.set ("prof.list", juce::String (kProfiles).replace ("jeu.exe", "autre.exe"));
        sc.set ("hk.sb.play.Bruits/Porte.wav", "117:000");
        sc.set ("hk.fx.toggle", "116:000");
        sc.set ("sb.master", 0.2);
        sc.set ("audio.out", "Haut-parleurs");
        sc.saveNow();
        const auto before = c.fingerprint (sc);
        auto m = backup::compare (backup::open (file, work), c.here (sc), work);
        std::map<int, int> kinds;
        for (auto& x : m.conflicts) { ++kinds[x.kind]; if (x.kind != backup::Conflict::device) x.choice = pick == 2 && ! x.mayKeepBoth ? 1 : pick; }
        using K = backup::Conflict;
        if (pick == 0) r.check (kinds[K::group] == 1 && kinds[K::voice] == 1 && kinds[K::profile] == 1 && kinds[K::list] == 1 && kinds[K::hotkey] == 1 && kinds[K::sound] == 1 && kinds[K::device] == 1 && m.added.sounds == 1, u8 ("chaque désaccord est trouvé, une fois"));
        auto ready = backup::stage (m, c.home, "2.8.0", work);
        const bool ok = ready.error.isEmpty() && backup::commit (ready, sc);
        const auto& voices = sc.getString ("presets.list");
        const auto lists = juce::JSON::parse (sc.getString ("sb.lists"));
        if (pick == 0)
            r.check (ok && c.read ("Bruits/Porte.wav") == "RIFF une autre porte" && voices.contains ("0.9") && ! voices.contains ("0.6") && sc.getString ("hk.fx.toggle") == "116:000" && sc.getString ("sb.master") == "0.2" && c.read (u8 ("Été à l'eau.wav")).isNotEmpty(), u8 ("garder les miens : seuls les manques sont comblés"));
        if (pick == 1)
            r.check (ok && c.read ("Bruits/Porte.wav") == "RIFF porte" && voices.contains ("0.6") && ! voices.contains ("0.9") && ! sc.has ("hk.fx.toggle") && sc.getString ("hk.sb.play.Bruits/Porte.wav") == "116:000" && sc.getString ("sb.master") == "0.7", u8 ("prendre la sauvegarde : elle gagne, la touche change de main"));
        if (pick == 2)
            r.check (ok && c.read ("Bruits/Porte.wav") == "RIFF une autre porte" && c.read ("Bruits/Porte (2).wav") == "RIFF porte" && voices.contains ("0.9") && voices.contains ("0.6") && voices.contains ("Grosse voix (2)")
                      && lists.size() == 2 && lists[1]["tracks"][0].toString() == "Bruits/Porte (2).wav" && lists[1]["name"].toString() == u8 ("Soirée (2)"), u8 ("garder les deux : la copie est numérotée, sa playlist la suit"));
        r.check (c.read ("Ici seulement.wav") == "RIFF ici" && sc.getString ("audio.out") == "Haut-parleurs", u8 ("ce qui n'existe qu'ici est toujours là, les appareils aussi"));
        auto undo = backup::stageUndo (backup::readJournal (c.home), sc.getAll(), c.sounds(), c.home, work);
        const bool undone = undo.error.isEmpty() && backup::commit (undo, sc);
        r.check (undone && c.fingerprint (sc) == before, u8 ("retour en arrière : exactement l'état d'avant"));
        a.use();
    }

    r.title (u8 ("Restauration : quand ça rate").toRawUTF8());
    {
        Desk d ("d");
        Settings sd;
        d.write ("Bruits/Porte.wav", "RIFF ancienne");
        sd.set ("sb.master", 0.4);
        sd.saveNow();
        const auto before = d.fingerprint (sd);
        auto m = backup::compare (backup::open (file, work), d.here (sd), work);
        for (auto& c : m.conflicts) if (c.kind != backup::Conflict::device) c.choice = 1;
        auto ready = backup::stage (m, d.home, "2.8.0", work);
        d.write (u8 ("Été à l'eau.wav/x"), "x");                                                 // la place est prise au dernier moment
        r.check (ready.error.isEmpty() && ! backup::commit (ready, sd), u8 ("un fichier ne peut pas être posé : échec annoncé"));
        d.sounds().getChildFile (u8 ("Été à l'eau.wav")).deleteRecursively();
        r.check (d.fingerprint (sd) == before && backup::readJournal (d.home).error.isNotEmpty(), u8 ("et tout est remis comme avant"));

        ready = backup::stage (m, d.home, "2.8.0", work);
        auto j = ready.journal;                                                                  // coupure de courant : le journal est écrit, une partie des fichiers est posée
        backup::writeJournal (d.home, j);
        ready.moves[0].to.deleteFile();
        ready.moves[0].to.getParentDirectory().createDirectory();
        ready.moves[0].from.moveFileTo (ready.moves[0].to);
        sd.set ("sb.master", 0.7);
        const auto found = backup::readJournal (d.home);
        r.check (found.valid && ! found.finished, u8 ("arrêt au milieu : c'est vu au démarrage suivant"));
        auto undo = backup::stageUndo (found, sd.getAll(), d.sounds(), d.home, work);
        const bool undone = undo.error.isEmpty() && backup::commit (undo, sd);
        ready.work.deleteRecursively();
        r.check (undone && d.fingerprint (sd) == before, u8 ("et on revient à l'état d'avant"));

        backup::Work stop;
        m = backup::compare (backup::open (file, work), d.here (sd), work);
        stop.cancelled = true;
        r.check (backup::stage (m, d.home, "2.8.0", stop).error.isNotEmpty() && d.fingerprint (sd) == before, u8 ("annulée pendant la préparation : rien n'a changé"));
        a.use();
    }

    r.title (u8 ("Avant une mise à jour (T02)").toRawUTF8());
    {
        Desk e ("e");
        {
            Settings se;
            fill (e, se);
        }
        const auto original = e.home.getChildFile ("VoixLab.settings").loadFileAsString();
        for (int launch = 0; launch < 3; ++launch)
        {
            Settings se;
            backup::copyBeforeUpdate (se, "2.8.0");
        }
        const auto copies = backup::folder().findChildFiles (juce::File::findFiles, false, "*.settings");
        r.check (copies.size() == 1 && copies[0].loadFileAsString() == original, u8 ("une seule copie datée, identique au fichier d'avant, même après trois lancements"));
        {
            Settings se;
            backup::copyBeforeUpdate (se, "2.8.1");
            se.set ("sb.master", 0.1);
            r.check (backup::folder().findChildFiles (juce::File::findFiles, false, "*.settings").size() == 2, u8 ("la version suivante en fait une autre"));
            const auto old = backup::open (copies[0], work);
            auto m = backup::compare (old, e.here (se), work);
            for (auto& c : m.conflicts) c.choice = c.kind == backup::Conflict::group ? 1 : 0;
            auto ready = backup::stage (m, e.home, "2.8.1", work);
            r.check (old.error.isEmpty() && old.count.voices == 2 && ready.error.isEmpty() && backup::commit (ready, se) && se.getString ("sb.master") == "0.7" && se.getString ("app.version") == "2.8.1", u8 ("et l'ancien fichier se restaure comme une sauvegarde"));
        }
        const auto all = backup::list();
        r.check (all.size() == 3 && all[0].automatic, u8 ("la liste les montre toutes"));
        a.use();
    }
}
