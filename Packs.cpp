#include "Packs.h"

namespace packs
{
namespace
{
juce::String tr (const char* s) { return juce::String::fromUTF8 (s); }

/** Sous-dossier demandé par le pack : au plus trois niveaux, chacun avec un nom sûr. */
juce::String safeFolder (const juce::String& p)
{
    juce::StringArray out;
    for (auto& part : juce::StringArray::fromTokens (p.replaceCharacter ('\\', '/'), "/", {}))
        if (const auto s = safeName (part); s.isNotEmpty() && part.trim() != "." && part.trim() != ".." && out.size() < 3) out.add (s);
    return out.joinIntoString ("/");
}

/** Un programme déguisé en son se reconnaît à ses premiers octets. */
bool looksExecutable (const void* data, size_t n)
{
    const auto* b = static_cast<const unsigned char*> (data);
    auto starts = [&] (std::initializer_list<int> m) { size_t i = 0; for (int v : m) if (i >= n || b[i++] != v) return false; return true; };
    return starts ({ 'M', 'Z' }) || starts ({ 0x7f, 'E', 'L', 'F' }) || starts ({ '#', '!' }) || starts ({ 'P', 'K', 3, 4 }) || starts ({ 0xca, 0xfe, 0xba, 0xbe }) || starts ({ 0x4c, 0, 0, 0 });
}

const char* const kOptionFields[] = { "vol", "loop", "pitch", "start", "end", "free", "tone", "speed", "fin", "fout" };
}

juce::String safeName (const juce::String& n)
{
    auto s = juce::File::createLegalFileName (n).trim();
    juce::String clean;
    for (auto p = s.getCharPointer(); ! p.isEmpty();) { const auto c = p.getAndAdvance(); if (c >= 32 && c != 127) clean << juce::String::charToString (c); }
    s = clean.trim().trimCharactersAtEnd (". ").substring (0, 100).trim();
    const auto stem = s.upToFirstOccurrenceOf (".", false, false).toUpperCase().trim();
    static const juce::StringArray reserved { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
                                              "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
    return reserved.contains (stem) ? "_" + s : s;
}

bool soundExtension (const juce::String& ext) { return SoundLibrary::isSupportedFile (juce::File::getCurrentWorkingDirectory().getChildFile ("x" + ext)); }

bool safeEntry (const juce::String& p, const char* top)
{
    const auto rest = p.fromFirstOccurrenceOf ("/", false, false);
    return p.startsWith (juce::String (top) + "/") && rest.isNotEmpty() && ! rest.containsAnyOf ("/\\:*?\"<>|") && ! rest.contains ("..") && ! p.containsAnyOf ("\r\n\t");
}

int FileSource::read (void* data, int most)
{
    if (in == nullptr) in = std::make_unique<juce::FileInputStream> (file);
    if (! in->openedOk() || background::closing || (keepGoing != nullptr && ! keepGoing())) return -1;
    return in->read (data, most);
}

juce::uint64 hashOf (juce::InputStream& in)
{
    juce::uint64 h = 1469598103934665603ull;
    juce::HeapBlock<unsigned char> buf (1 << 16);
    for (;;)
    {
        const int n = in.read (buf, 1 << 16);
        if (n <= 0 || background::closing) return h;
        for (int i = 0; i < n; ++i) h = (h ^ buf[i]) * 1099511628211ull;
    }
}

bool unpack (juce::ZipFile& zip, const juce::String& entry, const juce::File& to, juce::int64 size, juce::uint64* hash, bool sound)
{
    std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (zip.getIndexOfFileName (entry)));
    juce::FileOutputStream out (to);
    if (in == nullptr || ! out.openedOk()) return false;
    juce::HeapBlock<char> buf (1 << 16);
    juce::int64 total = 0;
    juce::uint64 h = 1469598103934665603ull;
    for (;;)
    {
        const int n = in->read (buf, 1 << 16);
        if (n <= 0 || background::closing) break;
        if (total == 0 && sound && looksExecutable (buf, (size_t) n)) return false;
        total += n;
        if (total > size || ! out.write (buf, (size_t) n)) return false;
        for (int i = 0; i < n; ++i) h = (h ^ (unsigned char) buf[i]) * 1099511628211ull;
    }
    out.flush();
    if (hash != nullptr) *hash = h;
    return total == size && out.getStatus().wasOk();
}

//==============================================================================
Plan prepare (const Export& e, Deck& deck, SoundLibrary& lib, const HotkeyManager& hotkeys)
{
    auto keys = e.keys;
    for (auto& uid : e.lists) if (auto* l = deck.findList (uid)) for (auto& t : l->tracks) keys.addIfNotAlreadyThere (t.key);

    Plan plan;
    juce::Array<juce::var> sounds, lists;
    std::map<juce::String, int> index;
    for (auto& k : keys)
    {
        const auto* s = lib.find (k);
        if (s == nullptr || ! s->file.existsAsFile() || index.count (k) != 0) continue;
        const int n = (int) index.size();
        const auto num = juce::String (n + 1).paddedLeft ('0', 4), ext = s->file.getFileExtension().toLowerCase();
        const auto entry = "sounds/" + num + ext;
        auto* o = new juce::DynamicObject();
        const juce::var described (o);
        plan.files.push_back ({ s->file, entry, ext == ".wav" || ext == ".aiff" || ext == ".aif" ? 3 : 0, described });
        plan.bytes += s->file.getSize();
        o->setProperty ("file", entry);
        o->setProperty ("name", s->file.getFileNameWithoutExtension());
        o->setProperty ("folder", s->folder);
        o->setProperty ("size", s->file.getSize());
        auto* opts = new juce::DynamicObject();
        SoundEntry probe = *s;
        const auto& p = probe.options;
        if (p.volume != 1.0f)    opts->setProperty ("vol", p.volume);
        if (p.loop)              opts->setProperty ("loop", true);
        if (p.semitones != 0.0f) opts->setProperty ("pitch", p.semitones);
        if (p.isTrimmed())       { opts->setProperty ("start", p.start); opts->setProperty ("end", p.end); }
        if (! p.linked)          opts->setProperty ("free", true);
        if (p.pitch != 0.0f)     opts->setProperty ("tone", p.pitch);
        if (p.speed != 1.0f)     opts->setProperty ("speed", p.speed);
        if (p.fadeIn > 0.0f)     opts->setProperty ("fin", p.fadeIn);
        if (p.fadeOut > 0.0f)    opts->setProperty ("fout", p.fadeOut);
        o->setProperty ("options", juce::var (opts));
        if (const auto img = deck.imageFile (k); img.existsAsFile())
        {
            plan.files.push_back ({ img, "images/" + num + ".png", 0, {} });
            o->setProperty ("image", "images/" + num + ".png");
        }
        if (const auto key = hotkeys.getBinding (Deck::playAction (k)); e.withHotkeys && key.isValid()) o->setProperty ("hotkey", key.serialise());
        sounds.add (described);
        index[k] = n;
    }
    for (auto& uid : e.lists)
        if (auto* l = deck.findList (uid))
        {
            auto* o = new juce::DynamicObject();
            juce::Array<juce::var> t;
            for (auto& track : l->tracks) if (const auto it = index.find (track.key); it != index.end()) t.add (it->second);
            o->setProperty ("name", l->name);
            o->setProperty ("tracks", t);
            o->setProperty ("shuffle", l->shuffle);
            o->setProperty ("repeat", l->repeat);
            lists.add (juce::var (o));
        }
    auto* m = new juce::DynamicObject();
    m->setProperty ("format", "voixlab-pack");
    m->setProperty ("version", 1);
    m->setProperty ("name", e.name);
    m->setProperty ("sounds", sounds);
    m->setProperty ("lists", lists);
    plan.manifest = juce::var (m);
    plan.sounds = (int) index.size();
    return plan;
}

juce::Result write (Plan& plan, const juce::File& destination, double* progress)
{
    juce::ZipFile::Builder zip;
    for (auto& f : plan.files)
    {
        zip.addEntry (new FileSource (f.file), f.compression, f.entry, f.file.getLastModificationTime());
        if (auto* o = f.sound.getDynamicObject())                    // empreinte : reconnaître un son déjà présent chez celui qui importe
            if (juce::FileInputStream in (f.file); in.openedOk()) o->setProperty ("hash", juce::String::toHexString ((juce::int64) hashOf (in)));
    }
    const auto text = juce::JSON::toString (plan.manifest);
    zip.addEntry (new juce::MemoryInputStream (text.toRawUTF8(), text.getNumBytesAsUTF8(), true), 9, "manifest.json", juce::Time::getCurrentTime());

    // écrit à côté, puis remplacé d'un coup : un pack à moitié écrit ne traîne jamais
    juce::TemporaryFile temp (destination);
    {
        juce::FileOutputStream out (temp.getFile());
        if (! out.openedOk() || ! zip.writeToStream (out, progress)) return juce::Result::fail (tr ("Impossible d'écrire ce fichier."));
    }
    return temp.overwriteTargetFileWithTemporary() ? juce::Result::ok() : juce::Result::fail (tr ("Impossible d'écrire ce fichier."));
}

//==============================================================================
Pack inspect (const juce::File& file)
{
    Pack p;
    p.file = file;
    p.name = file.getFileNameWithoutExtension();
    auto refuse = [&p] (const char* why) { p.error = tr (why); p.items.clear(); p.lists.clear(); return p; };
    if (! file.existsAsFile()) return refuse ("Ce fichier n'existe plus.");
    juce::ZipFile zip (file);
    if (zip.getNumEntries() == 0) return refuse ("Ce fichier n'est pas un pack VoixLab, ou il est abîmé.");
    if (zip.getNumEntries() > 2 * kMaxSounds + 1) return refuse ("Ce pack contient beaucoup trop de fichiers.");
    for (int i = 0; i < zip.getNumEntries(); ++i)
        if (zip.getEntry (i)->isSymbolicLink) return refuse ("Ce pack contient des liens vers d'autres fichiers : il est refusé.");

    const int mi = zip.getIndexOfFileName ("manifest.json");
    if (mi < 0 || zip.getEntry (mi)->uncompressedSize > (4 << 20)) return refuse ("Ce fichier n'est pas un pack VoixLab, ou il est abîmé.");
    std::unique_ptr<juce::InputStream> ms (zip.createStreamForEntry (mi));
    juce::MemoryBlock text;
    if (ms == nullptr || ms->readIntoMemoryBlock (text, 4 << 20) == 0) return refuse ("Ce fichier n'est pas un pack VoixLab, ou il est abîmé.");
    const auto m = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (text.getData()), (int) text.getSize()));
    if (m["format"].toString() != "voixlab-pack") return refuse ("Ce fichier n'est pas un pack VoixLab, ou il est abîmé.");
    if ((int) m["version"] > 1) return refuse ("Ce pack vient d'une version plus récente de VoixLab : mets VoixLab à jour pour l'ouvrir.");
    if (const auto n = m["name"].toString().trim().substring (0, 80); n.isNotEmpty()) p.name = n;

    const auto* sounds = m["sounds"].getArray();
    if (sounds == nullptr || sounds->isEmpty()) return refuse ("Ce pack est vide.");
    if (sounds->size() > kMaxSounds) return refuse ("Ce pack contient beaucoup trop de sons.");
    std::map<int, int> place;                 // n° dans le manifeste → place dans items
    juce::StringArray seen;
    for (int i = 0; i < sounds->size(); ++i)
    {
        const auto& v = sounds->getReference (i);
        Item it;
        it.entry = v["file"].toString();
        it.name = v["name"].toString().trim().substring (0, 100);
        it.ext = it.entry.fromLastOccurrenceOf (".", true, false).toLowerCase();
        if (! safeEntry (it.entry, "sounds") || seen.contains (it.entry, true)) return refuse ("Ce pack contient un chemin de fichier interdit : il est refusé.");
        if (! soundExtension (it.ext)) return refuse ("Ce pack contient autre chose que des sons : il est refusé.");
        seen.add (it.entry);
        if (it.name.isEmpty()) it.name = it.entry.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
        const auto* e = zip.getEntry (it.entry);
        if (e == nullptr) { p.missing.add (it.name); continue; }
        it.size = e->uncompressedSize;
        if (it.size <= 0 || it.size > kMaxSound) return refuse ("Un son de ce pack est vide ou beaucoup trop gros.");
        p.bytes += it.size;
        if (p.bytes > kMaxTotal) return refuse ("Ce pack est beaucoup trop gros.");
        it.folder = safeFolder (v["folder"].toString());
        it.hash = (juce::uint64) v["hash"].toString().getHexValue64();
        it.options = v["options"];
        it.hotkey = Hotkey::parse (v["hotkey"].toString());
        if (const auto img = v["image"].toString(); safeEntry (img, "images") && img.endsWithIgnoreCase (".png"))
            if (const auto* ie = zip.getEntry (img); ie != nullptr && ie->uncompressedSize > 0 && ie->uncompressedSize <= kMaxImage) it.image = img;
        place[i] = (int) p.items.size();
        p.items.push_back (std::move (it));
    }
    if (p.items.empty()) return refuse ("Aucun son de ce pack n'est présent dans l'archive.");
    if (const auto* lists = m["lists"].getArray())
        for (auto& v : *lists)
        {
            List l;
            l.name = v["name"].toString().trim().substring (0, 80);
            l.shuffle = v["shuffle"];
            l.repeat = v["repeat"];
            if (const auto* t = v["tracks"].getArray()) for (auto& n : *t) if (const auto f = place.find ((int) n); f != place.end() && l.tracks.size() < 2000) l.tracks.push_back (f->second);
            if (l.name.isNotEmpty() && ! l.tracks.empty() && p.lists.size() < 100) p.lists.push_back (std::move (l));
        }
    return p;
}

void countFreeHotkeys (Pack& p, const HotkeyManager& hotkeys)
{
    p.hotkeys = 0;
    for (auto& it : p.items) if (it.hotkey.isValid() && hotkeys.findActions (it.hotkey).isEmpty()) ++p.hotkeys;
}

void compareSounds (Pack& p, const std::vector<std::pair<juce::String, juce::File>>& library)
{
    p.twins = 0;
    std::multimap<juce::int64, const std::pair<juce::String, juce::File>*> bySize;
    for (auto& l : library) bySize.insert ({ l.second.getSize(), &l });
    std::map<juce::String, juce::uint64> known;
    for (auto& it : p.items)
    {
        it.twin.clear();
        const auto range = bySize.equal_range (it.size);
        for (auto c = range.first; c != range.second && it.twin.isEmpty(); ++c)
        {
            const auto path = c->second->second.getFullPathName();
            if (known.count (path) == 0) { juce::FileInputStream in (c->second->second); known[path] = in.openedOk() ? hashOf (in) : 0; }
            if (it.hash != 0 && known[path] == it.hash) it.twin = c->second->first;
        }
        if (it.twin.isNotEmpty()) ++p.twins;
    }
}

//==============================================================================
Result extract (const Pack& p, const Options& o, const juce::File& soundFolder, const std::function<bool (double)>& progress)
{
    Result r;
    if (p.error.isNotEmpty()) { r.error = p.error; return r; }
    juce::ZipFile zip (p.file);
    // Dossier de travail caché, sur le même disque : le rangement final n'est qu'un changement de nom
    r.work = soundFolder.getChildFile (".import-" + juce::Uuid().toDashedString().substring (0, 8));
    std::vector<juce::File> placed, stage;
    juce::Array<juce::File> newFolders;
    auto fail = [&] (const char* why)
    {
        for (auto& f : placed) f.deleteFile();
        for (int i = newFolders.size(); --i >= 0;) newFolders.getReference (i).deleteFile();       // (seulement s'ils sont vides)
        r.work.deleteRecursively();
        r = {};
        r.error = tr (why);
        return r;
    };
    if (r.work.createDirectory().failed()) return fail ("Impossible d'écrire dans le dossier des sons.");

    juce::int64 done = 0;
    for (size_t i = 0; i < p.items.size(); ++i)
    {
        const auto& it = p.items[i];
        stage.push_back ({});
        r.images.push_back ({});
        if (progress && ! progress ((double) done / (double) juce::jmax ((juce::int64) 1, p.bytes))) return fail ("Import annulé.");
        done += it.size;
        if (o.skipTwins && it.twin.isNotEmpty()) continue;
        const auto f = r.work.getChildFile (juce::String ((int) i) + it.ext);
        juce::uint64 h = 0;
        if (! unpack (zip, it.entry, f, it.size, &h, true) || (it.hash != 0 && h != it.hash)) return fail ("Ce pack est abîmé : rien n'a été importé.");
        stage[i] = f;
        if (it.image.isNotEmpty())
        {
            const auto img = r.work.getChildFile (juce::String ((int) i) + ".image");
            if (unpack (zip, it.image, img, zip.getEntry (it.image)->uncompressedSize, nullptr, false) && juce::ImageFileFormat::loadFrom (img).isValid()) r.images[i] = img;
        }
    }

    // Tout est bon : on range
    const auto base = o.folder.isEmpty() ? soundFolder : soundFolder.getChildFile (o.folder);
    juce::StringArray folders;
    for (auto& it : p.items) folders.addIfNotAlreadyThere (it.folder.upToFirstOccurrenceOf ("/", false, false));
    const bool nested = folders.size() > 1;                          // plusieurs dossiers d'origine : on les garde
    for (size_t i = 0; i < p.items.size(); ++i)
    {
        const auto& it = p.items[i];
        if (stage[i] == juce::File()) { r.keys.push_back (it.twin); ++r.skipped; continue; }
        const auto dir = nested && it.folder.isNotEmpty() ? base.getChildFile (it.folder) : base;
        if (! dir.isDirectory())
        {
            for (auto d = dir; d != soundFolder && ! d.isDirectory() && d.isAChildOf (soundFolder); d = d.getParentDirectory()) newFolders.insert (0, d);
            if (dir.createDirectory().failed()) return fail ("Impossible de créer le dossier de ce pack.");
        }
        auto name = safeName (it.name);
        if (name.isEmpty()) name = "Son " + juce::String ((int) i + 1);
        auto dest = dir.getChildFile (name + it.ext);
        for (int n = 2; dest.exists(); ++n) dest = dir.getChildFile (name + " (" + juce::String (n) + ")" + it.ext);
        if (! dest.isAChildOf (soundFolder) || ! stage[i].moveFileTo (dest)) return fail ("Impossible d'écrire dans le dossier des sons.");
        placed.push_back (dest);
        r.keys.push_back (dest.getRelativePathFrom (soundFolder).replaceCharacter ('\\', '/'));
        ++r.added;
    }
    r.placed = placed;
    return r;
}

void undo (const Result& r)
{
    for (auto& f : r.placed) f.deleteFile();
    if (r.work != juce::File()) r.work.deleteRecursively();
}

void apply (const Pack& p, const Result& r, Deck& deck, SoundLibrary& lib, Settings& settings, HotkeyManager& hotkeys, bool withHotkeys, juce::StringArray* newLists)
{
    for (size_t i = 0; i < p.items.size() && i < r.keys.size(); ++i)
    {
        const auto& it = p.items[i];
        const auto& key = r.keys[i];
        if (key.isEmpty() || key == it.twin) continue;               // déjà là : tes réglages restent les tiens
        for (auto* f : kOptionFields)
            if (const auto v = it.options[f]; v.isDouble() || v.isInt() || v.isInt64() || v.isBool()) settings.set (Deck::settingKey (key, f), v);
        if (auto* e = lib.find (key)) { Deck::load (settings, *e); Deck::save (settings, *e); }        // (valeurs ramenées dans leurs limites)
        if (i < r.images.size() && r.images[i] != juce::File()) deck.setImage (key, juce::ImageFileFormat::loadFrom (r.images[i]), { 0.0f, 0.0f, 1.0f, 1.0f });
        if (withHotkeys && it.hotkey.isValid() && hotkeys.findActions (it.hotkey).isEmpty()) hotkeys.setBinding (Deck::playAction (key), it.hotkey);
    }
    for (auto& l : p.lists)
    {
        juce::StringArray keys;
        for (int t : l.tracks) if (juce::isPositiveAndBelow (t, (int) r.keys.size()) && r.keys[(size_t) t].isNotEmpty()) keys.add (r.keys[(size_t) t]);
        if (keys.isEmpty()) continue;
        const auto uid = deck.createList (l.name, keys);
        deck.setListMode (uid, l.shuffle, l.repeat);
        if (newLists != nullptr) newLists->add (uid);
    }
    r.work.deleteRecursively();
}
} // namespace packs
