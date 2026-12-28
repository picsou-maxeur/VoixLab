#include "Deck.h"

namespace
{
juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
constexpr const char* kSep = "|";                  // (interdit dans un nom de fichier Windows)
constexpr int kRecents = 60;
}

const char* const Deck::kFields[Deck::kNumFields] = { "vol", "loop", "pitch", "start", "end", "fav", "n", "free", "tone", "speed", "fin", "fout", "img" };

Deck::Deck (AudioEngine& e, SoundLibrary& l, Settings& s) : engine (e), library (l), settings (s)
{
    const auto saved = juce::JSON::parse (settings.getString ("sb.lists"));
    if (auto* all = saved.getArray())
        for (auto& v : *all)
        {
            Playlist p;
            p.uid = v["uid"].toString();
            p.name = v["name"].toString();
            p.shuffle = v["shuffle"];
            p.repeat = v["repeat"];
            if (auto* t = v["tracks"].getArray()) for (auto& k : *t) p.tracks.push_back ({ k.toString(), nextTrackId++ });
            if (p.uid.isNotEmpty() && p.name.isNotEmpty()) lists.push_back (std::move (p));
        }
    lastList = settings.getString ("sb.lastList");
}

Deck::~Deck()
{
    stopTimer();
    library.cancelAll();
    masterReference.clear();
}

//==============================================================================
void Deck::load (Settings& s, SoundEntry& e)
{
    auto& o = e.options;
    auto num = [&] (const char* f, float lo, float hi, float def) { return juce::jlimit (lo, hi, s.getFloat (settingKey (e.key, f), def)); };
    o.volume    = num ("vol", 0.0f, 3.0f, 1.0f);
    o.loop      = s.getBool (settingKey (e.key, "loop"), false);
    o.semitones = num ("pitch", -12.0f, 12.0f, 0.0f);
    o.start     = num ("start", 0.0f, 1.0f, 0.0f);
    o.end       = num ("end", 0.0f, 1.0f, 1.0f);
    if (o.end - o.start < 0.002f) { o.start = 0.0f; o.end = 1.0f; }
    o.linked    = ! s.getBool (settingKey (e.key, "free"), false);
    o.pitch     = num ("tone", -12.0f, 12.0f, 0.0f);
    o.speed     = num ("speed", 0.5f, 2.0f, 1.0f);
    o.fadeIn    = num ("fin", 0.0f, 30.0f, 0.0f);
    o.fadeOut   = num ("fout", 0.0f, 30.0f, 0.0f);
    e.favourite = s.getBool (settingKey (e.key, "fav"), false);
}

void Deck::save (Settings& s, const SoundEntry& e)
{
    auto put = [&s, &e] (const char* what, const juce::var& v, bool isDefault)
    {
        if (isDefault) s.remove (settingKey (e.key, what));
        else           s.set (settingKey (e.key, what), v);
    };
    const auto& o = e.options;
    put ("vol",   o.volume,    o.volume == 1.0f);
    put ("loop",  o.loop,      ! o.loop);
    put ("pitch", o.semitones, o.semitones == 0.0f);
    put ("start", o.start,     ! o.isTrimmed());
    put ("end",   o.end,       ! o.isTrimmed());
    put ("free",  ! o.linked,  o.linked);
    put ("tone",  o.pitch,     o.pitch == 0.0f);
    put ("speed", o.speed,     o.speed == 1.0f);
    put ("fin",   o.fadeIn,    o.fadeIn <= 0.0f);
    put ("fout",  o.fadeOut,   o.fadeOut <= 0.0f);
    put ("fav",   e.favourite, ! e.favourite);
}

//==============================================================================
bool Deck::mayPlay()
{
    if (engine.gate.has (CallGate::silence)) { tell (tr ("Silence général : aucun son ne part dans l'appel."), true); return false; }
    if (! engine.isOutputRunning()) { tell (tr ("Aucune sortie vers l'appel : choisis ton câble virtuel dans Réglages."), true); return false; }
    return true;
}

void Deck::toggle (const juce::String& key)
{
    if (starts.erase ({ key, (int) Where::call }) > 0) { changed(); return; }        // se préparait : on annule
    auto* e = library.find (key);
    if (e == nullptr) { tell (tr ("Le fichier de ce son est introuvable."), true); return; }

    // Déjà en train de jouer : on l'arrête (même si la carte son vient de s'arrêter)
    auto& player = engine.sounds;
    if (player.isPlaying (key) && player.retrigger.load() == SoundPlayer::Retrigger::stop) { player.stop (key); changed(); return; }
    if (mayPlay()) begin (key, Where::call, e->options);
}

void Deck::togglePreview (const juce::String& key)
{
    if (starts.erase ({ key, (int) Where::headphones }) > 0) { changed(); return; }
    auto* e = library.find (key);
    if (e == nullptr) { tell (tr ("Le fichier de ce son est introuvable."), true); return; }
    if (engine.uiSounds.preview.isPlaying (key)) { engine.uiSounds.preview.stop (key); changed(); return; }
    begin (key, Where::headphones, e->options);
}

void Deck::previewWith (const juce::String& key, const SoundOptions& o)
{
    if (library.find (key) == nullptr) return;
    engine.uiSounds.preview.stop (key);
    begin (key, Where::headphones, o);
}

void Deck::playRandom (const juce::StringArray& keys)
{
    juce::StringArray pool;
    for (auto& k : keys) if (auto* e = library.find (k)) if (! e->failed) pool.addIfNotAlreadyThere (k);
    if (pool.size() > 1) pool.removeString (lastRandom);
    if (pool.isEmpty()) { tell (tr ("Aucun son à jouer ici."), true); return; }
    if (! mayPlay()) return;
    lastRandom = pool[random.nextInt (pool.size())];
    begin (lastRandom, Where::call, library.find (lastRandom)->options);
}

void Deck::begin (const juce::String& key, Where w, const SoundOptions& o)
{
    starts[{ key, (int) w }] = o;
    need (key, w);
    serve (key);
    changed();
}

/** Demande le chargement du fichier (une seule attente par son et par usage). */
juce::StringArray Deck::getFavourites() const
{
    juce::StringArray out;
    for (auto& k : settings.keysStartingWith ("sound.")) if (k.endsWith (".fav") && settings.getBool (k, false)) out.add (k.substring (6, k.length() - 4));
    out.sort (false);
    return out;
}

void Deck::setFavourites (const juce::StringArray& keys)
{
    for (auto& k : getFavourites()) if (! keys.contains (k)) settings.remove (settingKey (k, "fav"));
    for (auto& k : keys) settings.set (settingKey (k, "fav"), true);
    for (auto& e : library.getEntries()) e.favourite = keys.contains (e.key);
    changed();
}

void Deck::need (const juce::String& key, Where w)
{
    const auto use = w == Where::call ? SoundLibrary::Use::call : SoundLibrary::Use::headphones;
    const auto* e = library.find (key);
    if (e == nullptr || e->data != nullptr || library.isWaiting (key, use)) return;
    juce::WeakReference<Deck> weak (this);
    library.request (key, use, [weak, key] (SoundPtr data)
    {
        auto* self = weak.get();
        if (self == nullptr) return;
        if (data != nullptr) { self->serve (key); return; }
        const bool wanted = self->isPreparing (key, Where::call) || self->isPreparing (key, Where::headphones);
        self->drop (key);
        if (wanted) self->tell (self->library.getLastError(), true);
        if (self->now.loading && self->currentKey() == key) self->startTrack();      // piste illisible : la suivante
    });
}

void Deck::drop (const juce::String& key)
{
    starts.erase ({ key, (int) Where::call });
    starts.erase ({ key, (int) Where::headphones });
    changed();
}

void Deck::serve (const juce::String& key)
{
    auto* e = library.find (key);
    if (e == nullptr) { drop (key); return; }
    const auto base = e->data;
    if (base == nullptr) return;                       // pas encore chargé : on sera rappelé

    std::unique_ptr<SoundOptions> want;
    for (const auto w : { Where::call, Where::headphones })
    {
        const auto it = starts.find ({ key, (int) w });
        if (it == starts.end()) continue;
        const auto o = it->second;
        if (auto ready = stretch.find (base, o)) { starts.erase (it); launch (key, w, ready, o); }
        else want = std::make_unique<SoundOptions> (o);
    }
    if (now.loading && currentKey() == key)
    {
        auto o = e->options;
        o.loop = false;
        if (auto ready = stretch.find (base, o)) trackReady (ready, o);
        else if (want == nullptr) want = std::make_unique<SoundOptions> (o);
    }
    if (const auto it = heard.find (key); it != heard.end() && (engine.sounds.isPlaying (key) || engine.uiSounds.preview.isPlaying (key)))
    {
        const auto& o = e->options;
        const bool same = stretch::factorFor (it->second) == stretch::factorFor (o) && it->second.playRate() == o.playRate();
        if (! same)
        {
            if (auto ready = stretch.find (base, o))
            {
                it->second = o;
                engine.sounds.update (key, o, ready);
                engine.uiSounds.preview.update (key, o, ready);
            }
            else if (want == nullptr) want = std::make_unique<SoundOptions> (o);
        }
    }
    else if (want == nullptr && stretch.find (base, e->options) == nullptr) want = std::make_unique<SoundOptions> (e->options);     // d'avance : prêt au prochain raccourci

    if (want != nullptr)
    {
        juce::WeakReference<Deck> weak (this);
        stretch.prepare (base, *want, [weak, key] (SoundPtr r) { if (auto* self = weak.get()) self->tuned (key, r); });
    }
}

void Deck::tuned (const juce::String& key, const SoundPtr& result)
{
    if (result != nullptr) { serve (key); changed(); return; }
    // trop long pour être préparé
    bool wanted = false;
    for (const auto w : { Where::call, Where::headphones })
        if (const auto it = starts.find ({ key, (int) w }); it != starts.end() && stretch::factorFor (it->second) != 1.0) { starts.erase (it); wanted = true; }
    const bool track = now.loading && currentKey() == key;
    if (wanted || track || engine.sounds.isPlaying (key) || engine.uiSounds.preview.isPlaying (key))
        tell (tr ("Extrait trop long pour changer la hauteur et la vitesse séparément (5 minutes au plus). Découpe-le, ou relie les deux."), true);
    if (track) advance (1);
    changed();
}

void Deck::launch (const juce::String& key, Where w, const SoundPtr& data, const SoundOptions& o)
{
    if (w == Where::call)
    {
        if (! mayPlay()) return;
        // Un seul son à la fois : la liste se met en pause, à sa place
        if (engine.sounds.oneAtATime.load() && now.ticket != 0 && ! now.paused)
        {
            now.paused = true;
            engine.sounds.setPaused (now.ticket, true);
        }
        if (engine.sounds.toggle (data, o) != 0) { heard[key] = o; noteStart (key); }
        return;
    }
    if (engine.uiSounds.togglePreview (data, o, engine.sounds.masterGain.load(), engine.sounds.normalise.load())) { if (! engine.sounds.isPlaying (key)) heard[key] = o; }
    else
    {
        const auto why = engine.uiSounds.getProblem();
        if (noHeadphones) noHeadphones (tr ("Écoute privée impossible") + (why.isNotEmpty() ? " : " + why : juce::String()) + ".");
    }
}

void Deck::optionsChanged (const juce::String& key)
{
    auto* e = library.find (key);
    if (e == nullptr) return;
    save (settings, *e);
    // Volume, découpe et fondus : tout de suite. Hauteur et vitesse : dès que la nouvelle version est prête.
    auto o = e->options;
    const auto it = heard.find (key);
    const bool ready = e->data != nullptr && stretch.find (e->data, o) != nullptr;
    if (! ready && it != heard.end())
    {
        o.linked = it->second.linked;
        o.semitones = it->second.semitones;
        o.pitch = it->second.pitch;
        o.speed = it->second.speed;
    }
    if (it == heard.end() || (stretch::factorFor (it->second) == stretch::factorFor (o)))
    {
        engine.sounds.update (key, o);
        engine.uiSounds.preview.update (key, o);
        if (it != heard.end()) it->second = o;
    }
    serve (key);
    changed();
}

bool Deck::isPreparing (const juce::String& key, Where w) const { return starts.count ({ key, (int) w }) != 0; }

std::vector<std::pair<juce::String, Deck::Where>> Deck::getWaiting() const
{
    std::vector<std::pair<juce::String, Where>> out;
    for (auto& [k, o] : starts) out.push_back ({ k.first, (Where) k.second });
    if (now.loading) out.push_back ({ currentKey(), Where::call });
    return out;
}

void Deck::cancelStart (const juce::String& key, Where w)
{
    if (starts.erase ({ key, (int) w }) == 0 && now.loading && w == Where::call && currentKey() == key) stopList();
    changed();
}

void Deck::stop (const juce::String& key)
{
    drop (key);
    library.cancel (key);
    stretch.cancel (key);
    engine.sounds.stop (key);
    engine.uiSounds.preview.stop (key);
    changed();
}

void Deck::stopAll()
{
    starts.clear();                   // d'abord les départs en attente : aucun ne doit partir après l'arrêt
    library.cancelAll();
    stretch.cancelAll();
    stopList();
    engine.sounds.stopAll();
    engine.uiSounds.preview.stopAll();
    changed();
}

Deck::Activity Deck::getActivity() const
{
    Activity a;
    a.playing = engine.sounds.countPlaying();
    a.waiting = (int) starts.size() + (now.loading ? 1 : 0);
    a.previews = engine.uiSounds.preview.countPlaying();
    a.listOn = now.uid.isNotEmpty();
    if (now.paused && now.ticket != 0 && engine.sounds.getState (now.ticket) == SoundPlayer::State::paused) --a.playing;       // en pause : on ne l'entend pas
    return a;
}

//==============================================================================
// Historique, ordre manuel

void Deck::noteStart (const juce::String& key)
{
    if (! keepsHistory()) return;
    settings.set (settingKey (key, "n"), getPlays (key) + 1);
    auto recent = juce::StringArray::fromTokens (settings.getString ("sb.recent"), kSep, {});
    recent.removeString (key);
    recent.insert (0, key);
    while (recent.size() > kRecents) recent.remove (recent.size() - 1);
    settings.set ("sb.recent", recent.joinIntoString (kSep));
}

juce::StringArray Deck::getRecent() const
{
    auto r = juce::StringArray::fromTokens (settings.getString ("sb.recent"), kSep, {});
    r.removeEmptyStrings();
    return r;
}

void Deck::clearHistory()
{
    settings.remove ("sb.recent");
    for (auto& k : settings.keysStartingWith ("sound.")) if (k.endsWith (".n")) settings.remove (k);
    changed();
}

juce::StringArray Deck::getManualOrder() const
{
    auto r = juce::StringArray::fromTokens (settings.getString ("sb.manual"), kSep, {});
    r.removeEmptyStrings();
    return r;
}

void Deck::setManualOrder (const juce::StringArray& keys) { settings.set ("sb.manual", keys.joinIntoString (kSep)); }

//==============================================================================
void Deck::keyChanged (const juce::String& from, const juce::String& to)
{
    if (from == to) return;
    for (auto* f : kFields)
        if (settings.has (settingKey (from, f)))
        {
            settings.set (settingKey (to, f), settings.getString (settingKey (from, f)));
            settings.remove (settingKey (from, f));
        }
    for (auto* list : { "sb.recent", "sb.manual" })
    {
        auto k = juce::StringArray::fromTokens (settings.getString (list), kSep, {});
        if (const int i = k.indexOf (from); i >= 0) { k.set (i, to); settings.set (list, k.joinIntoString (kSep)); }
    }
    bool inList = false;
    for (auto& l : lists) for (auto& t : l.tracks) if (t.key == from) { t.key = to; inList = true; }
    if (inList) saveLists();
    if (const auto it = images.find (from); it != images.end()) { images[to] = it->second; images.erase (from); }
    if (onKeyChanged) onKeyChanged (from, to);
}

void Deck::forget (const juce::String& key)
{
    if (const auto f = imageFile (key); f != juce::File()) f.deleteFile();
    images.erase (key);
    for (auto* f : kFields) settings.remove (settingKey (key, f));
    for (auto* list : { "sb.recent", "sb.manual" })
    {
        auto k = juce::StringArray::fromTokens (settings.getString (list), kSep, {});
        if (k.contains (key)) { k.removeString (key); settings.set (list, k.joinIntoString (kSep)); }
    }
    for (auto& l : lists)
        for (int i = (int) l.tracks.size(); --i >= 0;)
            if (l.tracks[(size_t) i].key == key) removeTrack (l.uid, i);
    if (onKeyChanged) onKeyChanged (key, {});
}

juce::StringArray Deck::findMissing (const juce::StringArray& withHotkey) const
{
    juce::StringArray keys = withHotkey;
    for (auto& k : settings.keysStartingWith ("sound."))
        for (auto* f : { ".fav", ".img" })
            if (k.endsWith (f)) keys.addIfNotAlreadyThere (k.substring (6).dropLastCharacters (4));
    for (auto& l : lists) for (auto& t : l.tracks) keys.addIfNotAlreadyThere (t.key);
    juce::StringArray out;
    for (auto& k : keys) if (k.isNotEmpty() && library.find (k) == nullptr) out.add (k);
    return out;
}

//==============================================================================
// Images

juce::File Deck::imageFile (const juce::String& key) const
{
    const auto name = settings.getString (settingKey (key, "img"));
    if (name.isEmpty() || name.containsAnyOf ("/\\:")) return {};
    return settings.getFolder().getChildFile ("Images").getChildFile (name);
}

juce::Image Deck::getImage (const juce::String& key)
{
    if (const auto it = images.find (key); it != images.end()) return it->second;
    const auto f = imageFile (key);
    return images[key] = f.existsAsFile() ? juce::ImageFileFormat::loadFrom (f) : juce::Image();
}

bool Deck::setImage (const juce::String& key, const juce::Image& source, juce::Rectangle<float> crop)
{
    const auto old = imageFile (key);
    if (source.isNull())
    {
        if (old != juce::File()) old.deleteFile();
        settings.remove (settingKey (key, "img"));
        images[key] = {};
        changed();
        return true;
    }
    juce::Image small (juce::Image::ARGB, kImageSize, kImageSize, true);
    {
        juce::Graphics g (small);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        const auto r = juce::Rectangle<float> (crop.getX() * (float) source.getWidth(), crop.getY() * (float) source.getHeight(),
                                               crop.getWidth() * (float) source.getWidth(), crop.getHeight() * (float) source.getHeight()).toNearestInt();
        g.drawImage (source.getClippedImage (r), small.getBounds().toFloat(), juce::RectanglePlacement::fillDestination);
    }
    const auto dir = settings.getFolder().getChildFile ("Images");
    if (dir.createDirectory().failed()) return false;
    const auto file = dir.getChildFile (juce::Uuid().toDashedString().substring (0, 13) + ".png");
    juce::FileOutputStream out (file);
    if (! out.openedOk() || ! juce::PNGImageFormat().writeImageToStream (small, out)) return false;
    out.flush();
    if (old != juce::File()) old.deleteFile();
    settings.set (settingKey (key, "img"), file.getFileName());
    images[key] = small;
    changed();
    return true;
}

//==============================================================================
// Listes de lecture

Playlist* Deck::findList (const juce::String& uid)
{
    for (auto& l : lists) if (l.uid == uid) return &l;
    return nullptr;
}

void Deck::saveLists()
{
    juce::Array<juce::var> all;
    for (auto& l : lists)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("uid", l.uid);
        o->setProperty ("name", l.name);
        if (l.shuffle) o->setProperty ("shuffle", true);
        if (l.repeat) o->setProperty ("repeat", true);
        juce::Array<juce::var> t;
        for (auto& k : l.tracks) t.add (k.key);
        o->setProperty ("tracks", t);
        all.add (juce::var (o));
    }
    if (all.isEmpty()) settings.remove ("sb.lists");
    else settings.set ("sb.lists", juce::JSON::toString (all, true));
}

juce::String Deck::createList (const juce::String& name, const juce::StringArray& keys)
{
    Playlist p;
    p.uid = juce::Uuid().toDashedString().substring (0, 13);
    p.name = name.trim().isEmpty() ? tr ("Nouvelle playlist") : name.trim();
    for (auto& k : keys) p.tracks.push_back ({ k, nextTrackId++ });
    lists.push_back (p);
    saveLists();
    changed();
    return p.uid;
}

juce::String Deck::duplicateList (const juce::String& uid)
{
    const auto* l = findList (uid);
    if (l == nullptr) return {};
    juce::StringArray keys;
    for (auto& t : l->tracks) keys.add (t.key);
    const bool shuffle = l->shuffle, repeat = l->repeat;
    const auto copy = createList (l->name + tr (" (copie)"), keys);
    setListMode (copy, shuffle, repeat);
    return copy;
}

void Deck::renameList (const juce::String& uid, const juce::String& name)
{
    if (auto* l = findList (uid)) if (name.trim().isNotEmpty()) { l->name = name.trim(); saveLists(); changed(); }
}

Playlist Deck::removeList (const juce::String& uid)
{
    Playlist gone;
    if (now.uid == uid) stopList();
    for (size_t i = 0; i < lists.size(); ++i)
        if (lists[i].uid == uid) { gone = lists[i]; lists.erase (lists.begin() + (std::ptrdiff_t) i); break; }
    saveLists();
    changed();
    return gone;
}

void Deck::restoreList (const Playlist& p, int position)
{
    if (p.uid.isEmpty() || findList (p.uid) != nullptr) return;
    lists.insert (lists.begin() + juce::jlimit (0, (int) lists.size(), position), p);
    saveLists();
    changed();
}

void Deck::addTracks (const juce::String& uid, const juce::StringArray& keys, int position)
{
    auto* l = findList (uid);
    if (l == nullptr) return;
    auto at = position < 0 || position > (int) l->tracks.size() ? l->tracks.end() : l->tracks.begin() + position;
    std::vector<Playlist::Track> added;
    for (auto& k : keys) added.push_back ({ k, nextTrackId++ });
    l->tracks.insert (at, added.begin(), added.end());
    syncOrder (*l);
    saveLists();
    changed();
}

juce::String Deck::removeTrack (const juce::String& uid, int index)
{
    auto* l = findList (uid);
    if (l == nullptr || ! juce::isPositiveAndBelow (index, (int) l->tracks.size())) return {};
    const auto gone = l->tracks[(size_t) index];
    const bool playingIt = now.uid == uid && now.pos < (int) now.order.size() && now.order[(size_t) now.pos] == gone.id;
    l->tracks.erase (l->tracks.begin() + index);
    if (playingIt)                                       // la piste en cours s'en va : on passe à la suivante
    {
        engine.sounds.stopTicket (now.ticket);
        now.ticket = 0;
        now.order.erase (now.order.begin() + now.pos);
        --now.pos;
        saveLists();
        if (now.paused) { now.pos = juce::jmax (0, now.pos); now.loading = false; }
        else advance (1);
        changed();
        return gone.key;
    }
    syncOrder (*l);
    saveLists();
    changed();
    return gone.key;
}

void Deck::moveTrack (const juce::String& uid, int from, int to)
{
    auto* l = findList (uid);
    if (l == nullptr || ! juce::isPositiveAndBelow (from, (int) l->tracks.size())) return;
    to = juce::jlimit (0, (int) l->tracks.size() - 1, to);
    if (from == to) return;
    const auto t = l->tracks[(size_t) from];
    l->tracks.erase (l->tracks.begin() + from);
    l->tracks.insert (l->tracks.begin() + to, t);
    syncOrder (*l);
    saveLists();
    changed();
}

void Deck::setListMode (const juce::String& uid, bool shuffle, bool repeat)
{
    auto* l = findList (uid);
    if (l == nullptr) return;
    const bool reorder = l->shuffle != shuffle;
    l->shuffle = shuffle;
    l->repeat = repeat;
    if (reorder && now.uid == uid && now.pos < (int) now.order.size()) buildOrder (*l, now.order[(size_t) now.pos]);
    saveLists();
    changed();
}

/** Ordre de passage. Au hasard : chaque piste une fois avant de recommencer. */
void Deck::buildOrder (const Playlist& l, int firstId)
{
    const int last = now.pos < (int) now.order.size() && now.pos >= 0 ? now.order[(size_t) now.pos] : 0;
    now.order.clear();
    for (auto& t : l.tracks) now.order.push_back (t.id);
    now.pos = 0;
    const auto first = std::find (now.order.begin(), now.order.end(), firstId);
    if (! l.shuffle) { if (first != now.order.end()) now.pos = (int) (first - now.order.begin()); return; }
    for (int i = (int) now.order.size(); --i > 0;) std::swap (now.order[(size_t) i], now.order[(size_t) random.nextInt (i + 1)]);
    const auto it = std::find (now.order.begin(), now.order.end(), firstId);
    if (it != now.order.end()) std::iter_swap (now.order.begin(), it);
    else if (now.order.size() > 1)                   // nouveau tour : ne pas rejouer tout de suite le même son
    {
        auto keyOf = [&l] (int id) { for (auto& t : l.tracks) if (t.id == id) return t.key; return juce::String(); };
        const auto lastKey = keyOf (last);
        if (keyOf (now.order[0]) == lastKey)
            for (size_t i = 1; i < now.order.size(); ++i) if (keyOf (now.order[i]) != lastKey) { std::swap (now.order[0], now.order[i]); break; }
    }
}

/** La liste a changé pendant qu'elle joue : la piste en cours continue, l'ordre suit. */
void Deck::syncOrder (const Playlist& l)
{
    if (now.uid != l.uid) return;
    const int current = juce::isPositiveAndBelow (now.pos, (int) now.order.size()) ? now.order[(size_t) now.pos] : 0;
    if (! l.shuffle) { buildOrder (l, current); return; }
    std::vector<int> ids;
    for (auto& t : l.tracks) ids.push_back (t.id);
    now.order.erase (std::remove_if (now.order.begin(), now.order.end(), [&] (int id) { return std::find (ids.begin(), ids.end(), id) == ids.end(); }), now.order.end());
    for (int id : ids)
        if (std::find (now.order.begin(), now.order.end(), id) == now.order.end())
        {
            const int from = juce::jmin ((int) now.order.size(), now.pos + 1);
            now.order.insert (now.order.begin() + from + random.nextInt ((int) now.order.size() - from + 1), id);
        }
    if (const auto it = std::find (now.order.begin(), now.order.end(), current); it != now.order.end()) now.pos = (int) (it - now.order.begin());
}

juce::String Deck::currentKey() const
{
    if (! juce::isPositiveAndBelow (now.pos, (int) now.order.size())) return {};
    for (auto& l : lists)
        if (l.uid == now.uid) for (auto& t : l.tracks) if (t.id == now.order[(size_t) now.pos]) return t.key;
    return {};
}

void Deck::playList (const juce::String& uid, int index)
{
    auto* l = findList (uid);
    if (l == nullptr) return;
    if (l->tracks.empty()) { tell (tr ("Cette playlist est vide : ajoute des sons."), true); return; }
    if (! mayPlay()) return;
    if (now.ticket != 0) engine.sounds.stopTicket (now.ticket);
    now = {};
    now.uid = lastList = uid;
    settings.set ("sb.lastList", uid);
    buildOrder (*l, juce::isPositiveAndBelow (index, (int) l->tracks.size()) ? l->tracks[(size_t) index].id : (l->shuffle ? 0 : l->tracks[0].id));
    startTrack();
}

void Deck::startTrack()
{
    now.ticket = 0;
    now.paused = false;
    now.loading = false;
    const auto* l = findList (now.uid);
    if (l == nullptr || now.order.empty()) { stopList(); return; }
    while (true)
    {
        const auto key = currentKey();
        const auto* e = library.find (key);
        if (e != nullptr && ! e->failed)
        {
            now.loading = true;
            startTimerHz (30);
            need (key, Where::call);
            serve (key);
            changed();
            return;
        }
        if (++now.missed >= (int) now.order.size())
        {
            const auto name = l->name;
            stopList();
            tell (tr ("Aucun son de « ") + name + tr (" » n'est disponible : la playlist s'arrête."), true);
            return;
        }
        tell (tr ("« ") + juce::File::createLegalPathName (key).fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false) + tr (" » est introuvable : piste suivante."), true);
        if (++now.pos >= (int) now.order.size())
        {
            if (! l->repeat) { stopList(); return; }
            buildOrder (*l, l->shuffle ? 0 : l->tracks[0].id);
        }
    }
}

void Deck::trackReady (const SoundPtr& data, const SoundOptions& o)
{
    now.loading = false;
    now.missed = 0;
    if (! mayPlay()) { stopList(); return; }
    const auto key = currentKey();
    now.ticket = engine.sounds.play (data, o);
    if (now.ticket == 0) { stopList(); return; }
    if (now.paused) engine.sounds.setPaused (now.ticket, true);
    heard[key] = o;
    noteStart (key);
    changed();
}

void Deck::advance (int direction)
{
    const auto* l = findList (now.uid);
    if (l == nullptr) { stopList(); return; }
    if (now.ticket != 0) engine.sounds.stopTicket (now.ticket);
    now.pos += direction;
    if (now.pos < 0) now.pos = l->repeat && ! l->shuffle ? juce::jmax (0, (int) now.order.size() - 1) : 0;
    if (now.pos >= (int) now.order.size())
    {
        if (! l->repeat || l->tracks.empty()) { stopList(); return; }
        --now.pos;
        buildOrder (*l, l->shuffle ? 0 : l->tracks[0].id);
    }
    startTrack();
}

void Deck::timerCallback()
{
    if (now.uid.isEmpty()) { stopTimer(); return; }
    if (now.loading || now.ticket == 0) return;
    const auto s = engine.sounds.getState (now.ticket);
    if (s == SoundPlayer::State::finished) { now.ticket = 0; advance (1); }          // arrivée au bout toute seule
    else if (s == SoundPlayer::State::gone) { now.ticket = 0; now.paused = true; changed(); }     // arrêtée à la main : la liste attend
}

void Deck::togglePause()
{
    if (now.uid.isEmpty())
    {
        if (findList (lastList) != nullptr) playList (lastList);
        else tell (tr ("Aucune playlist pour l'instant."), true);
        return;
    }
    if (now.loading) { now.paused = ! now.paused; changed(); return; }
    if (! now.paused)
    {
        now.paused = true;
        engine.sounds.setPaused (now.ticket, true);
    }
    else
    {
        if (! mayPlay()) return;
        if (engine.sounds.getState (now.ticket) == SoundPlayer::State::paused) { now.paused = false; engine.sounds.setPaused (now.ticket, false); }
        else startTrack();
    }
    changed();
}

void Deck::nextTrack()     { if (now.uid.isNotEmpty()) { now.missed = 0; advance (1); } }
void Deck::previousTrack()
{
    if (now.uid.isEmpty()) return;
    const auto s = getListState();
    now.missed = 0;
    advance (s.seconds > 3.0 ? 0 : -1);              // déjà bien entamée : on la reprend au début
}

void Deck::stopList()
{
    if (now.uid.isEmpty()) return;
    const auto t = now.ticket;
    now = {};
    stopTimer();
    if (t != 0) engine.sounds.stopTicket (t);
    changed();
}

Deck::ListState Deck::getListState() const
{
    ListState s;
    s.uid = now.uid;
    if (now.uid.isEmpty()) return s;
    s.paused = now.paused;
    s.loading = now.loading;
    for (auto& l : lists)
    {
        if (l.uid != now.uid) continue;
        auto place = [&l] (int id) { for (size_t i = 0; i < l.tracks.size(); ++i) if (l.tracks[i].id == id) return (int) i; return -1; };
        if (juce::isPositiveAndBelow (now.pos, (int) now.order.size())) s.index = place (now.order[(size_t) now.pos]);
        if (now.pos + 1 < (int) now.order.size()) s.next = place (now.order[(size_t) now.pos + 1]);
        else if (l.repeat && ! l.shuffle && ! now.order.empty()) s.next = place (now.order[0]);
    }
    if (now.ticket != 0)
        for (auto& p : engine.sounds.getPlayingSnapshot())
            if (p.ticket == now.ticket) { s.seconds = p.seconds; s.total = p.total; s.position = p.position; }
    return s;
}
