#include "Backup.h"
#include "Hotkeys.h"
#include "Presets.h"

namespace backup
{
namespace
{
juce::String tr (const char* s) { return juce::String::fromUTF8 (s); }
juce::String plural (int n, const char* one, const char* many) { return juce::String (n) + " " + tr (n > 1 ? many : one); }

/** Une étape du travail, dans la barre d'avancement. */
struct Span
{
    Work& work;
    double from = 0.0, to = 1.0;
    bool at (double x) const { work.progress = from + (to - from) * juce::jlimit (0.0, 1.0, x); return ! work.cancelled.load() && ! background::closing.load(); }
    Span part (double a, double b) const { return { work, from + (to - from) * a, from + (to - from) * b }; }
};

constexpr const char* kRecordings = "Mes enregistrements";
bool isRecording (const juce::String& key) { return key.startsWith (juce::String (kRecordings) + "/"); }

//--- Ce qui se compare un par un (le reste forme quatre groupes de réglages)
constexpr const char* kVoices = "presets.list";
constexpr const char* kProfiles = "prof.list";
constexpr const char* kLists = "sb.lists";
constexpr const char* kCommonProfile = "defaut";
const char* const kDevices[] = { "audio.in", "audio.out", "monitor.device" };
struct Group { const char* name; std::vector<const char*> prefixes; };
const std::vector<Group>& groups()
{
    static const std::vector<Group> g {
        { "Voix choisie et curseurs des effets", { "fx.", "presets.active", "presets.draft", "compare." } },
        { "Volumes, micro et soundboard", { "mic.", "monitor.", "sb.", "hotkeys." } },
        { "Mode audio", { "audio." } },
        { "Apparence et mini-fenêtre", { "ui.", "mini.", "win.", "prof.auto" } } };
    return g;
}
bool isItemKey (const juce::String& k)
{
    for (auto* d : kDevices) if (k == d) return true;
    return k == kVoices || k == kProfiles || k == kLists || k == "prof.active" || k == "audio.type" || k.startsWith ("sound.") || k.startsWith ("hk.");
}
int groupOf (const juce::String& k)
{
    if (isItemKey (k)) return -1;
    for (size_t i = 0; i < groups().size(); ++i) for (auto* p : groups()[i].prefixes) if (k.startsWith (p)) return (int) i;
    return -1;
}
bool isKnown (const juce::String& k) { return ! staysHere (k) && k.length() < 600 && (isItemKey (k) || groupOf (k) >= 0); }

/** Identifiant d'un son : un chemin relatif, sans remontée, avec des noms que Windows accepte. */
bool safeKey (const juce::String& key)
{
    const auto parts = juce::StringArray::fromTokens (key, "/", {});
    if (key.isEmpty() || key.length() > 400 || parts.size() > 16) return false;
    for (auto& p : parts)
    {
        if (p.isEmpty() || p.containsAnyOf ("\\:*?\"<>|") || p.endsWithChar ('.') || p.endsWithChar (' ')) return false;
        for (auto c = p.getCharPointer(); ! c.isEmpty();) if (c.getAndAdvance() < 32) return false;
        if (packs::safeName (p.substring (0, 8)).startsWithChar ('_') && ! p.startsWithChar ('_')) return false;      // CON, NUL…
    }
    return packs::soundExtension (key.fromLastOccurrenceOf (".", true, false).toLowerCase());
}

/** « sound.<identifiant>.<réglage> » → identifiant et réglage. */
bool splitSoundKey (const juce::String& k, juce::String& sound, juce::String& field)
{
    if (! k.startsWith ("sound.")) return false;
    field = k.fromLastOccurrenceOf (".", false, false);
    sound = k.substring (6).upToLastOccurrenceOf (".", false, false);
    for (auto* f : Deck::kFields) if (field == f) return sound.isNotEmpty();
    return false;
}
using Fields = std::map<juce::String, juce::String>;
std::map<juce::String, Fields> soundFields (const Map& m)
{
    std::map<juce::String, Fields> out;
    juce::String sound, field;
    for (auto& [k, v] : m) if (splitSoundKey (k, sound, field)) out[sound][field] = v;
    return out;
}
/** Réglages d'un son qui s'entendent (sans l'étoile, l'image ni le nombre de lectures). */
Fields audible (const Fields& f) { auto r = f; for (auto* k : { "fav", "n", "img" }) r.erase (k); return r; }
juce::String describe (const Fields& f)
{
    juce::StringArray t;
    const auto has = [&f] (const char* k) { return f.count (k) != 0; };
    if (has ("vol")) t.add ("volume " + juce::String (juce::roundToInt (100.0 * f.at ("vol").getDoubleValue())) + " %");
    if (has ("loop")) t.add ("en boucle");
    if (has ("start") || has ("end")) t.add (tr ("découpé"));
    if (has ("pitch") || has ("tone")) t.add ("hauteur");
    if (has ("speed")) t.add ("vitesse");
    if (has ("fin") || has ("fout")) t.add ("fondus");
    return t.isEmpty() ? tr ("réglages d'origine") : t.joinIntoString (", ");
}

juce::Array<juce::var> readArray (const Map& m, const char* key)
{
    const auto it = m.find (key);
    if (it == m.end()) return {};
    const auto v = juce::JSON::parse (it->second);
    if (const auto* a = v.getArray()) return *a;
    return {};
}
void writeArray (Map& m, const char* key, const juce::Array<juce::var>& a)
{
    if (a.isEmpty()) m.erase (key);
    else m[key] = juce::JSON::toString (juce::var (a), true);
}
juce::String text (const juce::var& v) { return juce::JSON::toString (v, true); }
int findUid (const juce::Array<juce::var>& a, const juce::String& uid) { for (int i = 0; i < a.size(); ++i) if (a.getReference (i)["uid"].toString() == uid) return i; return -1; }

/** Voix au format du jour : les curseurs ajoutés depuis prennent la valeur qui garde le même son. */
void tidyVoices (juce::Array<juce::var>& voices)
{
    for (auto& v : voices)
        for (auto& [effectKey, paramsKey] : { std::pair ("effect", "params"), std::pair ("effect2", "params2") })
        {
            const auto effect = v[effectKey].toString();
            auto* params = v[paramsKey].getDynamicObject();
            if (effect.isEmpty() || params == nullptr) continue;
            std::map<juce::String, float> m;
            for (auto& p : params->getProperties()) m[p.name.toString()] = (float) (double) p.value;
            const auto before = m;
            PresetManager::migrateParams (effect, m);
            if (m == before) continue;
            auto* o = new juce::DynamicObject();
            for (auto& [k, x] : m) o->setProperty (k, x);
            v.getDynamicObject()->setProperty (paramsKey, juce::var (o));
        }
}

juce::String uniqueName (const juce::Array<juce::var>& in, const juce::String& wanted)
{
    const auto taken = [&in] (const juce::String& n) { for (auto& v : in) if (v["name"].toString().equalsIgnoreCase (n)) return true; return false; };
    auto name = wanted;
    for (int i = 2; taken (name); ++i) name = wanted + " (" + juce::String (i) + ")";
    return name;
}

juce::String voiceDifferences (const juce::var& a, const juce::var& b)
{
    juce::StringArray t;
    if (a["name"] != b["name"]) t.add ("nom");
    if (a["effect"] != b["effect"]) t.add ("effet");
    if (text (a["params"]) != text (b["params"]) || a["dosage"] != b["dosage"] || a["volume"] != b["volume"]) t.add ("curseurs");
    if (a["effect2"] != b["effect2"] || text (a["params2"]) != text (b["params2"]) || a["dosage2"] != b["dosage2"] || a["volume2"] != b["volume2"]) t.add (tr ("deuxième effet"));
    if (a["icon"] != b["icon"] || a["colour"] != b["colour"] || a["image"] != b["image"]) t.add ("apparence");
    return t.joinIntoString (", ");
}
juce::String profileDifferences (const juce::var& a, const juce::var& b)
{
    juce::StringArray t;
    if (a["name"] != b["name"]) t.add ("nom");
    if (text (a["apps"]) != text (b["apps"]) || a["auto"] != b["auto"] || a["leave"] != b["leave"]) t.add (tr ("déclenchement"));
    if (text (a["saved"]) != text (b["saved"]) || text (a["draft"]) != text (b["draft"]) || a["parts"] != b["parts"]) t.add (tr ("réglages"));
    if (a["icon"] != b["icon"]) t.add (tr ("icône"));
    return t.joinIntoString (", ");
}

juce::String readEntry (juce::ZipFile& zip, const char* name, juce::int64 most)
{
    const int i = zip.getIndexOfFileName (name);
    if (i < 0 || zip.getEntry (i)->uncompressedSize > most) return {};
    std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
    juce::MemoryBlock m;
    if (in == nullptr || in->readIntoMemoryBlock (m, (ssize_t) most) == 0) return {};
    return juce::String::fromUTF8 (static_cast<const char*> (m.getData()), (int) m.getSize());
}
juce::uint64 hashOfText (const juce::String& t) { juce::MemoryInputStream in (t.toRawUTF8(), t.getNumBytesAsUTF8(), false); return packs::hashOf (in); }
juce::String hex (juce::uint64 h) { return juce::String::toHexString ((juce::int64) h); }
}

//==============================================================================
juce::String recordingsFolder() { return tr (kRecordings); }

juce::File folder()
{
    const auto& test = Settings::folderForTests();
    return test != juce::File() ? test.getChildFile ("Sauvegardes") : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VoixLab").getChildFile ("Sauvegardes");
}

bool staysHere (const juce::String& k)
{
    for (auto* p : { "call.", "update.", "backup.", "app.", "setup.", "win.state", "win.compact", "win.trayTold", "sb.importDir", "prof.before" }) if (k.startsWith (p)) return true;
    return false;
}

Count count (const Map& m)
{
    Count c;
    c.voices = readArray (m, kVoices).size();
    c.lists = readArray (m, kLists).size();
    for (auto& p : readArray (m, kProfiles)) if (p["uid"].toString() != kCommonProfile) ++c.profiles;
    for (auto& [k, v] : m) if (k.startsWith ("hk.") && Hotkey::parse (v).isValid()) ++c.hotkeys;
    return c;
}

//==============================================================================
static Plan makePlan (const Map& all, const juce::File& settingsFolder, const Sounds& sounds, const std::function<bool (const juce::String&)>& copied, const juce::String& appVersion)
{
    Plan p;
    p.app = appVersion;
    for (auto& [k, v] : all) if (isKnown (k)) p.settings[k] = v;
    p.count = count (p.settings);
    int n = 0;
    for (auto& [key, file] : sounds)
    {
        const bool with = copied (key);
        Plan::Item it { file, key, {}, file.getSize(), false };
        if (with) { it.entry = "sounds/" + juce::String (++n).paddedLeft ('0', 4) + file.getFileExtension().toLowerCase(); p.bytes += it.size; p.full = true; }
        p.items.push_back (std::move (it));
        ++p.count.sounds;
        if (isRecording (key)) ++p.count.recordings;
    }
    n = 0;
    for (auto& [key, f] : soundFields (p.settings))
    {
        const auto it = f.find ("img");
        if (it == f.end() || it->second.isEmpty() || it->second.containsAnyOf ("/\\:")) continue;
        const auto image = settingsFolder.getChildFile ("Images").getChildFile (it->second);
        if (! image.existsAsFile() || image.getSize() > packs::kMaxImage) continue;
        p.items.push_back ({ image, key, "images/" + juce::String (++n).paddedLeft ('0', 4) + ".png", image.getSize(), true });
        p.bytes += image.getSize();
    }
    return p;
}

Plan prepare (const Settings& settings, const Sounds& sounds, bool withSounds, bool withRecordings, const juce::String& appVersion)
{
    auto p = makePlan (settings.getAll(), settings.getFolder(), sounds, [=] (const juce::String& key) { return withSounds && (withRecordings || ! isRecording (key)); }, appVersion);
    p.full = withSounds;
    if (withSounds && ! withRecordings) { p.count.sounds -= p.count.recordings; p.count.recordings = 0; }
    return p;
}

static Archive openWith (const juce::File&, Span);

static juce::Result writeWith (const Plan& plan, const juce::File& destination, Span span)
{
    const auto fail = [] (const char* why) { return juce::Result::fail (tr (why)); };
    if (plan.bytes > kMaxTotal) return fail ("Tes sons pèsent plus de 1,9 Go : fais une sauvegarde des réglages seuls, et copie le dossier des sons à part.");
    const auto dir = destination.getParentDirectory();
    if (dir.createDirectory().failed()) return fail ("Impossible d'écrire dans ce dossier.");
    if (const auto room = dir.getBytesFreeOnVolume(); room > 0 && room < plan.bytes + plan.bytes / 50 + (8 << 20)) return fail ("Il n'y a pas assez de place sur ce disque.");

    // 1) empreinte de chaque fichier
    const auto reading = span.part (0.0, 0.25), writing = span.part (0.25, 0.65);
    const double total = (double) juce::jmax ((juce::int64) 1, plan.bytes);
    juce::ZipFile::Builder zip;
    juce::Array<juce::var> sounds, images;
    juce::int64 done = 0;
    for (auto& it : plan.items)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("key", it.key);
        o->setProperty ("size", it.size);
        (it.image ? images : sounds).add (juce::var (o));
        if (it.entry.isEmpty()) continue;
        juce::FileInputStream in (it.file);
        if (! in.openedOk() || in.getTotalLength() != it.size) return juce::Result::fail (tr ("Impossible de lire « ") + it.file.getFileNameWithoutExtension() + tr (" »."));
        o->setProperty ("file", it.entry);
        o->setProperty ("hash", hex (packs::hashOf (in)));
        const auto ext = it.file.getFileExtension().toLowerCase();
        auto* source = new packs::FileSource (it.file);
        source->keepGoing = [source, writing, before = done, total] { return writing.at ((double) (before + source->getPosition()) / total); };
        zip.addEntry (source, ext == ".wav" || ext == ".aif" || ext == ".aiff" ? 3 : 0, it.entry, it.file.getLastModificationTime());
        done += it.size;
        if (! reading.at ((double) done / total)) return fail ("Sauvegarde annulée.");
    }
    auto* values = new juce::DynamicObject();
    const juce::var all (values);
    for (auto& [k, v] : plan.settings) values->setProperty (k, v);
    const auto settings = juce::JSON::toString (all);
    auto* m = new juce::DynamicObject();
    const juce::var manifest (m);
    m->setProperty ("format", "voixlab-backup");
    m->setProperty ("version", 1);
    m->setProperty ("schema", kSchema);
    m->setProperty ("app", plan.app);
    m->setProperty ("date", juce::Time::currentTimeMillis());
    m->setProperty ("full", plan.full);
    m->setProperty ("settings", hex (hashOfText (settings)));
    m->setProperty ("sounds", sounds);
    m->setProperty ("images", images);
    const auto described = juce::JSON::toString (manifest);
    zip.addEntry (new juce::MemoryInputStream (settings.toRawUTF8(), settings.getNumBytesAsUTF8(), true), 9, "settings.json", juce::Time::getCurrentTime());
    zip.addEntry (new juce::MemoryInputStream (described.toRawUTF8(), described.getNumBytesAsUTF8(), true), 9, "manifest.json", juce::Time::getCurrentTime());

    // 2) écriture à côté, 3) relecture complète, puis mise en place d'un coup
    juce::TemporaryFile temp (destination);
    {
        juce::FileOutputStream out (temp.getFile());
        if (! out.openedOk() || ! zip.writeToStream (out, nullptr)) return fail (span.work.cancelled ? "Sauvegarde annulée." : "Impossible d'écrire ce fichier.");
        out.flush();
        if (out.getStatus().failed()) return fail ("Impossible d'écrire ce fichier.");
    }
    const auto check = openWith (temp.getFile(), span.part (0.65, 1.0));
    if (span.work.cancelled) return fail ("Sauvegarde annulée.");
    if (check.error.isNotEmpty() || check.settings != plan.settings) return fail ("La sauvegarde relue n'est pas identique : elle a été supprimée. Réessaie, ou change de disque.");
    return temp.overwriteTargetFileWithTemporary() ? juce::Result::ok() : fail ("Impossible d'écrire ce fichier.");
}

juce::Result write (const Plan& plan, const juce::File& destination, Work& work) { return writeWith (plan, destination, { work }); }

//==============================================================================
/** Ancien fichier de réglages, tel que VoixLab l'écrit (XML). */
static Archive openSettingsFile (const juce::File& file)
{
    Archive a;
    a.file = file;
    a.date = file.getLastModificationTime();
    const auto xml = file.getSize() < (64 << 20) ? juce::parseXMLIfTagMatches (file, "PROPERTIES") : nullptr;
    if (xml == nullptr) { a.error = tr ("Ce fichier n'est pas une sauvegarde de VoixLab, ou il est abîmé."); return a; }
    for (auto* e : xml->getChildWithTagNameIterator ("VALUE"))
        if (const auto k = e->getStringAttribute ("name"); isKnown (k) && e->hasAttribute ("val")) a.settings[k] = e->getStringAttribute ("val");
    a.app = xml->getChildByAttribute ("name", "app.version") != nullptr ? xml->getChildByAttribute ("name", "app.version")->getStringAttribute ("val") : juce::String();
    for (auto& [key, f] : soundFields (a.settings)) if (safeKey (key)) a.sounds.push_back ({ key, {}, 0, 0 });
    a.count = count (a.settings);
    a.count.sounds = (int) a.sounds.size();
    if (a.settings.empty()) a.error = tr ("Ce fichier ne contient aucun réglage de VoixLab.");
    return a;
}

static Archive openWith (const juce::File& file, Span span)
{
    if (file.hasFileExtension (".settings")) return openSettingsFile (file);
    Archive a;
    a.file = file;
    const auto refuse = [&a] (const char* why) { auto f = a.file; a = {}; a.file = f; a.error = tr (why); return a; };
    const auto damaged = "Cette sauvegarde est abîmée : rien n'a été changé.";
    if (! file.existsAsFile()) return refuse ("Ce fichier n'existe plus.");
    juce::ZipFile zip (file);
    if (zip.getNumEntries() == 0) return refuse ("Ce fichier n'est pas une sauvegarde de VoixLab, ou il est abîmé.");
    if (zip.getNumEntries() > 40000) return refuse ("Cette sauvegarde contient beaucoup trop de fichiers.");
    const auto m = juce::JSON::parse (readEntry (zip, "manifest.json", 32 << 20));
    if (m["format"].toString() == "voixlab-pack") return refuse ("C'est un pack de sons, pas une sauvegarde. Ouvre-le depuis la Soundboard.");
    if (m["format"].toString() != "voixlab-backup") return refuse ("Ce fichier n'est pas une sauvegarde de VoixLab, ou il est abîmé.");
    if ((int) m["version"] > 1 || (int) m["schema"] > kSchema) return refuse ("Cette sauvegarde vient d'une version plus récente de VoixLab : mets VoixLab à jour pour l'ouvrir.");
    a.app = m["app"].toString().substring (0, 20);
    a.date = juce::Time ((juce::int64) m["date"]);
    a.full = m["full"];

    const auto settings = readEntry (zip, "settings.json", 64 << 20);
    if (settings.isEmpty() || hex (hashOfText (settings)) != m["settings"].toString()) return refuse (damaged);
    const auto values = juce::JSON::parse (settings);
    if (auto* o = values.getDynamicObject()) for (auto& v : o->getProperties()) if (isKnown (v.name.toString())) a.settings[v.name.toString()] = v.value.toString();

    juce::StringArray seen;
    const auto read = [&] (const juce::var& list, const char* top, juce::int64 most, std::vector<Archive::Item>& out) -> const char*
    {
        const auto* all = list.getArray();
        if (all == nullptr) return nullptr;
        for (auto& v : *all)
        {
            Archive::Item it { v["key"].toString(), v["file"].toString(), (juce::int64) v["size"], (juce::uint64) v["hash"].toString().getHexValue64() };
            if (! safeKey (it.key)) return "Cette sauvegarde contient un chemin de fichier interdit : elle est refusée.";
            if (it.entry.isNotEmpty())
            {
                if (! packs::safeEntry (it.entry, top) || seen.contains (it.entry, true)) return "Cette sauvegarde contient un chemin de fichier interdit : elle est refusée.";
                const auto* e = zip.getEntry (it.entry);
                if (e == nullptr || e->isSymbolicLink || e->uncompressedSize != it.size || it.size > most) return damaged;
                seen.add (it.entry);
                a.bytes += it.size;
            }
            out.push_back (std::move (it));
        }
        return nullptr;
    };
    if (const auto* why = read (m["sounds"], "sounds", kMaxTotal, a.sounds)) return refuse (why);
    if (const auto* why = read (m["images"], "images", packs::kMaxImage, a.images)) return refuse (why);
    if (a.bytes > kMaxTotal) return refuse ("Cette sauvegarde est beaucoup trop grosse.");

    // Relit tout : une sauvegarde abîmée se voit ici, pas au milieu d'une restauration
    juce::int64 done = 0;
    for (auto* items : { &a.sounds, &a.images })
        for (auto& it : *items)
        {
            if (it.entry.isEmpty()) continue;
            std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (zip.getIndexOfFileName (it.entry)));
            if (in == nullptr || packs::hashOf (*in) != it.hash) return refuse (damaged);
            done += it.size;
            if (! span.at ((double) done / (double) juce::jmax ((juce::int64) 1, a.bytes))) return refuse ("Vérification annulée.");
        }
    a.count = count (a.settings);
    for (auto& s : a.sounds) { if (a.full && s.entry.isEmpty()) continue; ++a.count.sounds; if (isRecording (s.key)) ++a.count.recordings; }
    return a;
}

Archive open (const juce::File& file, Work& work) { return openWith (file, { work }); }

std::vector<Brief> list (int most)
{
    std::vector<Brief> out;
    for (auto& f : folder().findChildFiles (juce::File::findFiles, false, "*.voixsave;*.settings"))
    {
        if (f.getFileName().contains ("_temp"))                                     // écriture interrompue (PC éteint au milieu)
        {
            if (f.getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::hours (1)) f.deleteFile();
            continue;
        }
        Brief b;
        b.file = f;
        b.size = f.getSize();
        b.date = f.getLastModificationTime();
        b.automatic = f.getFileName().startsWith ("Avant ");
        if (f.hasFileExtension (extension))
        {
            juce::ZipFile zip (f);
            const auto m = juce::JSON::parse (readEntry (zip, "manifest.json", 32 << 20));
            if (m["format"].toString() != "voixlab-backup") continue;
            b.date = juce::Time ((juce::int64) m["date"]);
            b.full = m["full"];
        }
        out.push_back (std::move (b));
    }
    std::sort (out.begin(), out.end(), [] (const Brief& a, const Brief& b) { return a.date > b.date; });
    if ((int) out.size() > most) out.resize ((size_t) most);
    return out;
}

//==============================================================================
Merge compare (Archive archive, Here here, Work& work)
{
    Merge m;
    const Span span { work };
    m.archive = std::move (archive);
    m.here = std::move (here);
    const auto& a = m.archive;
    const auto& mine = m.here.settings;
    if (a.error.isNotEmpty()) return m;
    const auto add = [&m] (Conflict::Kind kind, const juce::String& id, const juce::String& name, const juce::String& hereText, const juce::String& thereText, bool both = false) -> Conflict&
    {
        Conflict c;
        c.kind = kind; c.id = id; c.name = name; c.here = hereText; c.there = thereText; c.mayKeepBoth = both;
        m.conflicts.push_back (std::move (c));
        return m.conflicts.back();
    };

    //--- Groupes de réglages
    for (size_t g = 0; g < groups().size(); ++g)
    {
        int different = 0, only = 0;
        for (auto& [k, v] : a.settings)
            if (groupOf (k) == (int) g) { if (const auto it = mine.find (k); it == mine.end()) ++only; else if (it->second != v) ++different; }
        juce::ignoreUnused (only);
        if (different > 0) add (Conflict::group, juce::String ((int) g), tr (groups()[g].name), tr ("tes réglages actuels"), plural (different, "réglage différent", "réglages différents"));
    }

    //--- Appareils : jamais remplacés sans demander
    static const char* const deviceNames[] = { "Micro", "Sortie vers l'appel", "Casque" };
    for (int d = 0; d < 3; ++d)
    {
        const auto it = a.settings.find (kDevices[d]);
        if (it == a.settings.end() || it->second.isEmpty()) continue;
        const auto now = mine.count (kDevices[d]) ? mine.at (kDevices[d]) : juce::String();
        const auto& there = d == 0 ? m.here.inputs : m.here.outputs;
        const bool present = there.contains (it->second);
        if (! present) m.absent.add (tr (deviceNames[d]));
        if (now == it->second || (now.isEmpty() && present)) continue;
        auto& c = add (Conflict::device, kDevices[d], tr (deviceNames[d]), now, it->second);
        c.options.add (now);
        if (present) c.options.add (it->second);
        else for (auto& n : there) if (n != now) c.options.add (n);
    }

    //--- Voix, profils, playlists
    auto here1 = readArray (mine, kVoices), there1 = readArray (a.settings, kVoices);
    tidyVoices (here1);
    tidyVoices (there1);
    for (auto& v : there1)
    {
        const int i = findUid (here1, v["uid"].toString());
        if (i < 0) { ++m.added.voices; continue; }
        if (text (here1[i]) != text (v)) add (Conflict::voice, v["uid"].toString(), here1[i]["name"].toString(), {}, voiceDifferences (here1[i], v), true);
    }
    const auto here2 = readArray (mine, kProfiles);
    for (auto& v : readArray (a.settings, kProfiles))
    {
        const auto uid = v["uid"].toString();
        if (uid == kCommonProfile) continue;                                     // il suit les groupes de réglages
        const int i = findUid (here2, uid);
        if (i < 0) { ++m.added.profiles; continue; }
        if (text (here2[i]) != text (v)) add (Conflict::profile, uid, here2[i]["name"].toString(), {}, profileDifferences (here2[i], v), true);
    }
    const auto here3 = readArray (mine, kLists);
    for (auto& v : readArray (a.settings, kLists))
    {
        const int i = findUid (here3, v["uid"].toString());
        if (i < 0) { ++m.added.lists; continue; }
        if (text (here3[i]) != text (v)) add (Conflict::list, v["uid"].toString(), here3[i]["name"].toString(), plural (here3[i]["tracks"].size(), "son", "sons"), plural (v["tracks"].size(), "son", "sons"), true);
    }

    //--- Raccourcis
    std::map<juce::String, juce::String> holder;                                 // touche → action, ici
    for (auto& [k, v] : mine) if (k.startsWith ("hk.")) if (const auto h = Hotkey::parse (v); h.isValid()) holder[h.serialise()] = k;
    for (auto& [k, v] : a.settings)
    {
        if (! k.startsWith ("hk.")) continue;
        const auto h = Hotkey::parse (v);
        if (! h.isValid()) continue;
        const auto now = mine.count (k) ? Hotkey::parse (mine.at (k)) : Hotkey();
        if (now.isValid() && now.serialise() == h.serialise()) continue;
        const auto taken = holder.find (h.serialise());
        if (! now.isValid() && taken == holder.end()) { ++m.added.hotkeys; continue; }
        auto& c = add (Conflict::hotkey, k.substring (3), {}, now.isValid() ? now.toDisplayString() : juce::String(), h.toDisplayString());
        if (taken != holder.end()) c.options.add (taken->second.substring (3));       // qui a cette touche ici
    }

    //--- Sons : même contenu, ou pas
    std::map<juce::String, std::pair<juce::String, juce::File>> library;         // sans tenir compte des majuscules, comme Windows
    for (auto& s : m.here.sounds) library[s.first.toLowerCase()] = s;
    const auto theirs = soundFields (a.settings), ours = soundFields (mine);
    juce::int64 done = 0;
    for (auto& s : a.sounds)
    {
        const auto it = library.find (s.key.toLowerCase());
        const auto file = it != library.end() ? it->second.second : m.here.soundFolder.getChildFile (s.key);
        const auto name = s.key.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
        const auto key = it != library.end() ? it->second.first : s.key;
        const auto f1 = ours.count (key) ? audible (ours.at (key)) : Fields(), f2 = theirs.count (s.key) ? audible (theirs.at (s.key)) : Fields();
        const bool retuned = ours.count (key) != 0 && theirs.count (s.key) != 0 && f1 != f2;
        bool changed = false;
        if (! file.existsAsFile()) { if (s.entry.isNotEmpty()) ++m.added.sounds; else if (! a.full) ++m.missing; }
        else if (s.entry.isEmpty()) ++m.same;
        else
        {
            changed = file.getSize() != s.size;
            if (! changed) if (juce::FileInputStream in (file); ! in.openedOk() || packs::hashOf (in) != s.hash) changed = true;
            if (! changed) ++m.same;
        }
        if (changed || (retuned && file.existsAsFile()))
        {
            const auto size = [] (juce::int64 b) { return b < 1000000 ? juce::String (juce::jmax ((juce::int64) 1, b / 1000)) + " ko" : juce::String ((double) b / 1000000.0, 1).replaceCharacter ('.', ',') + " Mo"; };
            add (Conflict::sound, s.key, name, changed ? size (file.getSize()) + (retuned ? ", " + describe (f1) : juce::String()) : describe (f1),
                                               changed ? "autre fichier, " + size (s.size) + (retuned ? ", " + describe (f2) : juce::String()) : describe (f2), changed);
        }
        done += s.size;
        if (! span.at ((double) done / (double) juce::jmax ((juce::int64) 1, a.bytes))) break;
    }
    return m;
}

//==============================================================================
Journal readJournal (const juce::File& settingsFolder)
{
    Journal j;
    const auto v = juce::JSON::parse (settingsFolder.getChildFile ("restauration.json").loadFileAsString());
    if (v.getDynamicObject() == nullptr) return j;
    j.valid = true;
    j.finished = v["finished"];
    j.seen = v["seen"];
    j.undone = v["undone"];
    j.date = juce::Time ((juce::int64) v["date"]);
    j.name = v["name"].toString();
    j.error = v["error"].toString();
    if (const auto p = v["safety"].toString(); juce::File::isAbsolutePath (p)) j.safety = juce::File (p);
    if (auto* a = v["added"].getArray()) for (auto& e : *a) if (juce::File::isAbsolutePath (e.toString())) j.added.add (e.toString());
    if (auto* a = v["lines"].getArray()) for (auto& e : *a) j.lines.add (e.toString());
    return j;
}

void writeJournal (const juce::File& settingsFolder, const Journal& j)
{
    const auto strings = [] (const juce::StringArray& s) { juce::Array<juce::var> a; for (auto& e : s) a.add (e); return juce::var (a); };
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("finished", j.finished);
    o->setProperty ("seen", j.seen);
    o->setProperty ("undone", j.undone);
    o->setProperty ("date", j.date.toMilliseconds());
    o->setProperty ("name", j.name);
    o->setProperty ("error", j.error);
    o->setProperty ("safety", j.safety.getFullPathName());
    o->setProperty ("added", strings (j.added));
    o->setProperty ("lines", strings (j.lines));
    settingsFolder.getChildFile ("restauration.json").replaceWithText (juce::JSON::toString (v));
}

/** Copie de sécurité : tous les réglages, plus les sons qui vont être remplacés. */
static juce::File keepSafe (const Map& now, const juce::File& settingsFolder, const Sounds& replaced, const juce::String& appVersion, const char* what, Span span, juce::String& error)
{
    auto plan = makePlan (now, settingsFolder, replaced, [] (const juce::String&) { return true; }, appVersion);
    plan.full = false;
    const auto base = folder().getChildFile (tr (what) + " " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %Hh%M") + extension);
    auto dest = base;
    for (int i = 2; dest.exists(); ++i) dest = base.getSiblingFile (base.getFileNameWithoutExtension() + " (" + juce::String (i) + ")" + extension);
    const auto r = writeWith (plan, dest, span);
    if (r.failed()) error = tr ("La copie de sécurité n'a pas pu être faite, donc rien n'a été changé. ") + r.getErrorMessage();
    return dest;
}

Ready stage (const Merge& m, const juce::File& settingsFolder, const juce::String& appVersion, Work& work)
{
    Ready r;
    const Span span { work };
    const auto& a = m.archive;
    const auto& mine = m.here.settings;
    const auto fail = [&r] (const juce::String& why) { if (r.work != juce::File()) r.work.deleteRecursively(); r = {}; r.error = why; return r; };
    if (a.error.isNotEmpty()) return fail (a.error);
    const auto choice = [&m] (Conflict::Kind kind, const juce::String& id) { for (auto& c : m.conflicts) if (c.kind == kind && c.id == id) return c.choice; return -1; };
    auto& out = r.settings;
    for (auto& [k, v] : mine) if (isKnown (k)) out[k] = v;

    //--- Groupes : tout l'un ou tout l'autre ; sans désaccord, on complète
    bool allTheirs = true;
    for (size_t g = 0; g < groups().size(); ++g)
    {
        const int c = choice (Conflict::group, juce::String ((int) g));
        if (c == 0) { allTheirs = false; continue; }
        if (c > 0) for (auto it = out.begin(); it != out.end();) it = groupOf (it->first) == (int) g ? out.erase (it) : std::next (it);
        for (auto& [k, v] : a.settings) if (groupOf (k) == (int) g) out.insert ({ k, v });
    }
    if (const auto t = a.settings.find ("audio.type"); t != a.settings.end()) out.insert (*t);
    for (auto* d : kDevices)
    {
        const auto t = a.settings.find (d);
        if (t == a.settings.end() || t->second.isEmpty()) continue;
        for (auto& c : m.conflicts) if (c.kind == Conflict::device && c.id == d) { if (juce::isPositiveAndBelow (c.choice, c.options.size()) && c.options[c.choice].isNotEmpty()) out[d] = c.options[c.choice]; }
        if (choice (Conflict::device, d) < 0 && (! out.count (d) || out[d].isEmpty())) out[d] = t->second;
    }

    //--- Sons : ce qui vient de l'archive, et sous quel nom
    std::map<juce::String, std::pair<juce::String, juce::File>> library;
    for (auto& s : m.here.sounds) library[s.first.toLowerCase()] = s;
    std::map<juce::String, juce::String> alias;                              // identifiant dans la sauvegarde → ici
    std::vector<std::pair<const Archive::Item*, juce::File>> toExtract;
    Sounds replaced;
    int addedSounds = 0, replacedSounds = 0;
    juce::int64 bytes = 0;
    juce::StringArray used;
    for (auto& s : a.sounds)
    {
        const auto it = library.find (s.key.toLowerCase());
        const auto key = it != library.end() ? it->second.first : s.key;
        const auto file = it != library.end() ? it->second.second : m.here.soundFolder.getChildFile (s.key);
        alias[s.key] = key;
        if (s.entry.isEmpty()) continue;
        auto dest = file;
        if (file.existsAsFile())
        {
            bool canReplace = false;
            for (auto& c : m.conflicts) canReplace = canReplace || (c.kind == Conflict::sound && c.id == s.key && c.mayKeepBoth);
            const int c = canReplace ? choice (Conflict::sound, s.key) : 0;
            if (c <= 0) continue;
            if (c == 1) { replaced.push_back ({ key, file }); ++replacedSounds; }
            else
            {
                for (int i = 2; dest.exists() || used.contains (dest.getFullPathName(), true); ++i) dest = file.getSiblingFile (file.getFileNameWithoutExtension() + " (" + juce::String (i) + ")" + file.getFileExtension());
                alias[s.key] = dest.getRelativePathFrom (m.here.soundFolder).replaceCharacter ('\\', '/');
                ++addedSounds;
            }
        }
        else ++addedSounds;
        if (! dest.isAChildOf (m.here.soundFolder)) return fail (tr ("Cette sauvegarde contient un chemin de fichier interdit : elle est refusée."));
        used.add (dest.getFullPathName());
        toExtract.push_back ({ &s, dest });
        bytes += s.size;
    }

    //--- Réglages et image de chaque son
    const auto theirs = soundFields (a.settings), ours = soundFields (mine);
    std::map<juce::String, const Archive::Item*> images;
    for (auto& i : a.images) if (i.entry.isNotEmpty()) images[i.key] = &i;
    std::vector<std::pair<const Archive::Item*, juce::File>> pictures;
    const auto imageFolder = settingsFolder.getChildFile ("Images");
    for (auto& [theirKey, fields] : theirs)
    {
        const auto key = alias.count (theirKey) ? alias[theirKey] : theirKey;
        const int c = choice (Conflict::sound, theirKey);
        const auto set = [&out, key = key] (const char* f, const juce::String& v) { out[Deck::settingKey (key, f)] = v; };
        const auto drop = [&out, key = key] (const char* f) { out.erase (Deck::settingKey (key, f)); };
        const bool fresh = c == 2 || ours.count (key) == 0;
        if (fresh || c == 1)
        {
            for (auto* f : Deck::kFields) if (juce::String (f) != "n" && juce::String (f) != "img" && juce::String (f) != "fav") drop (f);
            for (auto& [f, v] : fields) if (f != "img" && (f != "n" || fresh)) set (f.toRawUTF8(), v);
        }
        else if (fields.count ("fav") && c < 0) set ("fav", fields.at ("fav"));
        if (fields.count ("img") && images.count (theirKey) && (fresh || c == 1 || ! ours.at (key).count ("img")))
        {
            const auto name = juce::Uuid().toDashedString() + ".png";
            pictures.push_back ({ images[theirKey], imageFolder.getChildFile (name) });
            set ("img", name);
            bytes += images[theirKey]->size;
        }
    }

    //--- Voix, profils, playlists
    const auto merged = [&] (const char* key, Conflict::Kind kind, const std::function<void (juce::var&, bool copy)>& adapt)
    {
        auto list = readArray (mine, key);
        bool touched = false;
        for (auto& v : readArray (a.settings, key))
        {
            const auto uid = v["uid"].toString();
            if (uid.isEmpty() || v.getDynamicObject() == nullptr) continue;
            const int i = findUid (list, uid), c = choice (kind, uid);
            juce::var copy = juce::JSON::parse (text (v));
            if (i >= 0 && c <= 0) continue;
            touched = true;
            adapt (copy, c == 2);
            if (i < 0 || c == 2)
            {
                if (c == 2) copy.getDynamicObject()->setProperty ("uid", juce::Uuid().toDashedString().substring (0, 13));
                copy.getDynamicObject()->setProperty ("name", uniqueName (list, copy["name"].toString()));
                list.add (copy);
            }
            else list.set (i, copy);
        }
        if (touched) writeArray (out, key, list);
        return list;
    };
    merged (kVoices, Conflict::voice, [] (juce::var&, bool) {});
    merged (kLists, Conflict::list, [&alias] (juce::var& v, bool)
    {
        if (auto* t = v["tracks"].getArray()) for (auto& k : *t) if (const auto it = alias.find (k.toString()); it != alias.end()) k = it->second;
    });
    juce::StringArray usedApps;
    for (auto& p : readArray (mine, kProfiles)) if (auto* apps = p["apps"].getArray()) for (auto& e : *apps) usedApps.add (e.toString());
    auto profiles = merged (kProfiles, Conflict::profile, [&] (juce::var& v, bool copy)
    {
        if (auto* apps = v["apps"].getArray(); apps != nullptr && (copy || findUid (readArray (mine, kProfiles), v["uid"].toString()) < 0))
            for (int i = apps->size(); --i >= 0;) if (usedApps.contains (apps->getReference (i).toString(), true)) apps->remove (i);      // une appli n'a qu'un profil
    });
    if (const int i = findUid (profiles, kCommonProfile), j = findUid (readArray (a.settings, kProfiles), kCommonProfile); i >= 0 && j >= 0 && allTheirs)
    {
        profiles.set (i, readArray (a.settings, kProfiles)[j]);
        writeArray (out, kProfiles, profiles);
    }
    if (const auto t = a.settings.find ("prof.active"); t != a.settings.end() && allTheirs && (t->second == kCommonProfile || findUid (profiles, t->second) >= 0)) out["prof.active"] = t->second;

    //--- Raccourcis
    int hotkeys = 0;
    for (auto& [k, v] : a.settings)
    {
        if (! k.startsWith ("hk.")) continue;
        const auto h = Hotkey::parse (v);
        const int c = choice (Conflict::hotkey, k.substring (3));
        const auto action = [&, k = k]
        {
            juce::String s = k;
            if (const auto sound = k.fromFirstOccurrenceOf ("hk.sb.play.", false, false); k.startsWith ("hk.sb.play.") && alias.count (sound)) s = "hk." + Deck::playAction (alias[sound]);
            return s;
        }();
        const auto holds = [&h] (const std::pair<const juce::String, juce::String>& e) { return e.first.startsWith ("hk.") && Hotkey::parse (e.second).serialise() == h.serialise(); };
        if (! h.isValid() || c == 0 || (c < 0 && (out.count (action) || std::any_of (out.begin(), out.end(), holds)))) continue;
        for (auto it = out.begin(); it != out.end();) it = holds (*it) ? out.erase (it) : std::next (it);
        out[action] = h.serialise();
        ++hotkeys;
    }

    //--- Fichiers : place libre, extraction dans un dossier de travail sur le même disque, contrôle
    const auto home = m.here.soundFolder.getParentDirectory();
    if (home.createDirectory().failed()) return fail (tr ("Impossible d'écrire dans le dossier des sons."));
    if (const auto room = home.getBytesFreeOnVolume(); room > 0 && room < bytes + bytes / 50 + (8 << 20)) return fail (tr ("Il n'y a pas assez de place sur ce disque : rien n'a été changé."));
    r.work = home.getChildFile (".restauration-" + juce::Uuid().toDashedString().substring (0, 8));
    if (r.work.createDirectory().failed()) return fail (tr ("Impossible d'écrire dans le dossier des sons."));
    std::unique_ptr<juce::ZipFile> zip;
    if (! toExtract.empty() || ! pictures.empty()) zip = std::make_unique<juce::ZipFile> (a.file);
    juce::int64 done = 0;
    int n = 0;
    const auto extracting = span.part (0.0, 0.6);
    for (auto* group : { &toExtract, &pictures })
        for (auto& [item, dest] : *group)
        {
            const auto to = r.work.getChildFile (juce::String (n++));
            juce::uint64 h = 0;
            if (! packs::unpack (*zip, item->entry, to, item->size, &h, false) || h != item->hash) return fail (tr ("Cette sauvegarde est abîmée : rien n'a été changé."));
            if (group == &pictures && ! juce::ImageFileFormat::loadFrom (to).isValid()) { to.deleteFile(); continue; }
            r.moves.push_back ({ to, dest });
            if (! dest.existsAsFile()) r.journal.added.add (dest.getFullPathName());
            done += item->size;
            if (! extracting.at ((double) done / (double) juce::jmax ((juce::int64) 1, bytes))) return fail (tr ("Restauration annulée : rien n'a été changé."));
        }

    juce::String error;
    auto& j = r.journal;
    j.safety = keepSafe (mine, settingsFolder, replaced, appVersion, "Avant restauration", span.part (0.6, 1.0), error);
    if (work.cancelled) { j.safety.deleteFile(); return fail (tr ("Restauration annulée : rien n'a été changé.")); }
    if (error.isNotEmpty()) return fail (error);

    //--- Résumé
    j.valid = true;
    j.date = juce::Time::getCurrentTime();
    j.name = a.file.getFileNameWithoutExtension();
    const auto now = count (mine), after = count (out);
    const auto line = [&j] (int k, const char* one, const char* many) { if (k > 0) j.lines.add (plural (k, one, many)); };
    line (addedSounds, "son ajouté", "sons ajoutés");
    line (replacedSounds, "son remplacé", "sons remplacés");
    line (after.voices - now.voices, "voix ajoutée", "voix ajoutées");
    line (after.profiles - now.profiles, "profil ajouté", "profils ajoutés");
    line (after.lists - now.lists, "playlist ajoutée", "playlists ajoutées");
    line (hotkeys, "raccourci repris", "raccourcis repris");
    int kept = 0, taken = 0;
    for (auto& c : m.conflicts) if (c.kind != Conflict::device) ++(c.choice > 0 ? taken : kept);
    line (taken, "conflit réglé avec la sauvegarde", "conflits réglés avec la sauvegarde");
    line (kept, "conflit réglé en gardant ce qui était ici", "conflits réglés en gardant ce qui était ici");
    line (m.missing, "son absent d'ici : ses réglages l'attendent", "sons absents d'ici : leurs réglages les attendent");
    for (auto& d : m.absent) j.lines.add (d + tr (" : l'appareil de la sauvegarde n'est pas branché ici, vérifie dans Réglages > Audio"));
    if (j.lines.isEmpty()) j.lines.add (tr ("Tout était déjà pareil."));
    return r;
}

Ready stageUndo (const Journal& last, const Map& now, const juce::File& soundFolder, const juce::File& settingsFolder, Work& work)
{
    Ready r;
    const Span span { work };
    const auto fail = [&r] (const juce::String& why) { if (r.work != juce::File()) r.work.deleteRecursively(); r = {}; r.error = why; return r; };
    const auto a = openWith (last.safety, span.part (0.0, 0.3));
    if (a.error.isNotEmpty()) return fail (tr ("La copie de sécurité n'est plus utilisable. ") + a.error);
    r.settings = a.settings;
    const auto images = settingsFolder.getChildFile ("Images"), home = soundFolder.getParentDirectory();
    r.work = home.getChildFile (".restauration-" + juce::Uuid().toDashedString().substring (0, 8));
    if (r.work.createDirectory().failed()) return fail (tr ("Impossible d'écrire dans le dossier des sons."));
    juce::ZipFile zip (a.file);
    int n = 0;
    juce::String error;
    const auto extract = [&] (const Archive::Item& it, const juce::File& dest)
    {
        const auto to = r.work.getChildFile (juce::String (n++));
        juce::uint64 h = 0;
        if (! packs::unpack (zip, it.entry, to, it.size, &h, false) || h != it.hash) return false;
        r.moves.push_back ({ to, dest });
        return true;
    };
    for (auto& s : a.sounds) if (s.entry.isNotEmpty() && ! extract (s, soundFolder.getChildFile (s.key))) return fail (tr ("La copie de sécurité est abîmée : rien n'a été changé."));
    for (auto& i : a.images)
    {
        const auto name = a.settings.count (Deck::settingKey (i.key, "img")) ? a.settings.at (Deck::settingKey (i.key, "img")) : juce::String();
        if (name.isEmpty() || name.containsAnyOf ("/\\:") || images.getChildFile (name).existsAsFile()) continue;
        if (! extract (i, images.getChildFile (name))) return fail (tr ("La copie de sécurité est abîmée : rien n'a été changé."));
    }
    for (auto& path : last.added)
        if (const juce::File f (path); f.existsAsFile() && (f.isAChildOf (soundFolder) || f.isAChildOf (images))) r.moves.push_back ({ {}, f });
    r.journal.safety = keepSafe (now, settingsFolder, {}, a.app, "Avant retour en arrière", span.part (0.5, 1.0), error);
    if (error.isNotEmpty()) return fail (error);
    r.journal.valid = r.journal.undone = true;
    r.journal.date = juce::Time::getCurrentTime();
    r.journal.name = last.name;
    r.journal.lines.add (tr ("Tes réglages et tes sons d'avant la restauration sont revenus."));
    return r;
}

void discard (const Ready& r)
{
    if (r.work != juce::File()) r.work.deleteRecursively();
    if (r.error.isEmpty()) r.journal.safety.deleteFile();
}

bool commit (Ready& r, Settings& settings)
{
    const auto home = settings.getFolder();
    auto& j = r.journal;
    j.finished = j.seen = false;
    writeJournal (home, j);                                    // si tout s'arrête au milieu, on saura quoi remettre
    const auto old = r.work.getChildFile ("avant");
    std::vector<std::pair<juce::File, juce::File>> done;       // de, vers
    bool ok = old.createDirectory().wasOk();
    const auto move = [&done] (const juce::File& from, const juce::File& to) { if (! from.moveFileTo (to)) return false; done.push_back ({ from, to }); return true; };
    int n = 0;
    for (auto& m : r.moves)
    {
        if (! ok) break;
        if (m.to.existsAsFile()) ok = move (m.to, old.getChildFile (juce::String (n++)));
        if (ok && m.from != juce::File()) ok = m.to.getParentDirectory().createDirectory().wasOk() && move (m.from, m.to);
    }
    const auto before = settings.getAll();
    const auto put = [&settings] (const Map& values)
    {
        for (auto& [k, v] : settings.getAll()) if (! staysHere (k) && values.count (k) == 0) settings.remove (k);
        for (auto& [k, v] : values) if (! staysHere (k)) settings.set (k, v);
        return settings.saveNow();
    };
    if (ok && ! put (r.settings)) { ok = false; put (before); }
    if (! ok)
    {
        for (auto it = done.rbegin(); it != done.rend(); ++it) it->second.moveFileTo (it->first);
        j.error = tr ("Un fichier n'a pas pu être écrit : tout a été remis comme avant.");
        j.added.clear();
    }
    r.work.deleteRecursively();
    j.finished = true;
    writeJournal (home, j);
    return ok;
}

//==============================================================================
void copyBeforeUpdate (Settings& settings, const juce::String& appVersion)
{
    const auto file = settings.getFile();
    if (settings.getString ("app.version") == appVersion) return;
    if (file.existsAsFile() && ! settings.getAll().empty())
    {
        const auto dest = folder().getChildFile ("Avant VoixLab " + appVersion + juce::Time::getCurrentTime().formatted (" (%d-%m-%Y)") + ".settings");
        if (! dest.exists() && (folder().createDirectory().failed() || ! file.copyFileTo (dest))) return;        // on réessaiera au prochain démarrage
    }
    settings.set ("app.version", appVersion);
    settings.set ("app.schema", kSchema);
}
}
