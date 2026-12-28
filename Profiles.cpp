#include "Profiles.h"

namespace
{
constexpr const char* kList = "prof.list";
constexpr const char* kActive = "prof.active";
constexpr const char* kBefore = "prof.before";
constexpr const char* kAuto = "prof.auto";
constexpr int kParts[] = { Profile::voice, Profile::mix, Profile::sounds, Profile::soundsPlace, Profile::mini, Profile::miniPlace, Profile::look, Profile::keys };

juce::String programName (const juce::String& path)
{
    return path.replaceCharacter ('/', '\\').fromLastOccurrenceOf ("\\", false, false).trim().toLowerCase();
}
}

juce::String Profile::value (int part) const
{
    if (const auto d = draft.find (part); d != draft.end()) return d->second;
    const auto s = saved.find (part);
    return s != saved.end() ? s->second : juce::String();
}

//==============================================================================
Profiles::Profiles (Settings& s) : settings (s)
{
    const auto read = [] (const juce::var& v, std::map<int, juce::String>& out)
    {
        if (auto* a = v.getArray()) for (auto& e : *a) { const int p = e[0]; if (std::find (std::begin (kParts), std::end (kParts), p) != std::end (kParts)) out[p] = e[1].toString(); }
    };
    const auto list = juce::JSON::parse (s.getString (kList));
    if (auto* a = list.getArray())
        for (auto& v : *a)
        {
            Profile p;
            p.uid = v["uid"].toString();
            p.name = v["name"].toString().substring (0, 40);
            p.icon = v["icon"];
            p.automatic = v["auto"];
            p.onLeave = juce::jlimit (0, 2, (int) v["leave"]);
            p.parts = (int) v["parts"] & Profile::every;
            if (auto* l = v["apps"].getArray()) for (auto& e : *l) p.apps.addIfNotAlreadyThere (programName (e.toString()));
            p.apps.removeEmptyStrings();
            read (v["saved"], p.saved);
            read (v["draft"], p.draft);
            if (p.uid.isNotEmpty() && find (p.uid) == nullptr) all.push_back (std::move (p));
        }
    if (all.empty() || all.front().uid != kCommon)
    {
        Profile p;
        p.uid = kCommon;
        all.insert (all.begin(), std::move (p));
    }
    auto& c = all.front();
    c.name = juce::String::fromUTF8 ("Par défaut");
    c.parts = Profile::every;
    c.automatic = false;
    c.apps.clear();
    c.draft.clear();
    active = s.getString (kActive);
    if (find (active) == nullptr) active = kCommon;
    before = s.getString (kBefore);                       // fermé pendant une partie : on saura revenir
    byItself = before.isNotEmpty();
}

Profiles::~Profiles() { stopTimer(); }

void Profiles::start() { startTimer (250); }

const Profile* Profiles::find (const juce::String& uid) const { for (auto& p : all) if (p.uid == uid) return &p; return nullptr; }
Profile* Profiles::get (const juce::String& uid) { for (auto& p : all) if (p.uid == uid) return &p; return nullptr; }
const Profile& Profiles::getActive() const { const auto* p = find (active); return p != nullptr ? *p : all.front(); }

/** Qui règle cette partie quand ce profil est actif : lui, sinon « Par défaut ». */
Profile& Profiles::ownerOf (const juce::String& uid, int part)
{
    auto* p = get (uid);
    return p != nullptr && p->has (part) ? *p : all.front();
}

void Profiles::save()
{
    const auto write = [] (const std::map<int, juce::String>& m)
    {
        juce::Array<juce::var> a;
        for (auto& [k, v] : m) a.add (juce::var (juce::Array<juce::var> { k, v }));
        return juce::var (a);
    };
    juce::Array<juce::var> list;
    for (auto& p : all)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("uid", p.uid);
        o->setProperty ("name", p.name);
        o->setProperty ("icon", p.icon);
        o->setProperty ("auto", p.automatic);
        o->setProperty ("leave", p.onLeave);
        o->setProperty ("parts", p.parts);
        juce::Array<juce::var> apps;
        for (auto& e : p.apps) apps.add (e);
        o->setProperty ("apps", apps);
        o->setProperty ("saved", write (p.saved));
        if (! p.draft.empty()) o->setProperty ("draft", write (p.draft));
        list.add (juce::var (o));
    }
    if (all.size() > 1) settings.set (kList, juce::JSON::toString (juce::var (list), true));
    else settings.remove (kList);
    settings.set (kActive, active);
    if (byItself && before.isNotEmpty()) settings.set (kBefore, before);
    else settings.remove (kBefore);
}

void Profiles::changed() { save(); if (onChanged) onChanged(); }

/** Range les réglages en cours dans le profil qui les tient : « Par défaut » les garde, un autre les met en brouillon. */
void Profiles::keepCurrent()
{
    if (capture == nullptr) return;
    for (const int part : kParts)
    {
        auto& owner = ownerOf (active, part);
        const auto now = capture (part);
        if (isCommon (owner) || Profile::isSoft (part)) { owner.saved[part] = now; continue; }
        if (owner.saved.count (part) == 0) owner.saved[part] = now;
        if (now == owner.saved[part]) owner.draft.erase (part);
        else owner.draft[part] = now;
    }
}

bool Profiles::switchTo (const juce::String& uid)
{
    if (find (uid) == nullptr) return false;
    if (uid == active) return true;
    keepCurrent();
    const auto from = active;
    active = uid;
    for (const int part : kParts)
    {
        auto& was = ownerOf (from, part);
        auto& now = ownerOf (uid, part);
        if (&was == &now) continue;
        const auto v = now.value (part);
        if (v.isNotEmpty() && v != was.value (part) && apply != nullptr) apply (part, v);         // (vide : jamais réglé, on garde ce qui est là)
    }
    return true;
}

bool Profiles::activate (const juce::String& uid)
{
    if (find (uid) == nullptr) return false;
    byItself = false;
    before.clear();
    handFor = settled;
    const bool same = uid == active;
    switchTo (uid);
    changed();
    return ! same;
}

//==============================================================================
juce::String Profiles::uniqueName (const juce::String& wanted, const juce::String& except) const
{
    const auto base = wanted.trim().substring (0, 36);
    auto name = base;
    const auto taken = [&] { for (auto& p : all) if (p.uid != except && p.name.equalsIgnoreCase (name)) return true; return false; };
    for (int i = 2; taken(); ++i) name = base + " " + juce::String (i);
    return name;
}

juce::String Profiles::create (const juce::String& name, int icon)
{
    keepCurrent();
    Profile p;
    p.uid = juce::Uuid().toString().substring (0, 12);
    p.name = uniqueName (name);
    p.icon = icon;
    if (capture != nullptr) for (const int part : kParts) if (p.has (part)) p.saved[part] = capture (part);
    all.push_back (p);
    activate (p.uid);
    return p.uid;
}

juce::String Profiles::duplicate (const juce::String& uid)
{
    keepCurrent();
    const auto* from = find (uid);
    if (from == nullptr) return {};
    Profile p = *from;
    p.uid = juce::Uuid().toString().substring (0, 12);
    p.name = uniqueName (from->name + " (copie)");
    p.automatic = false;                                  // une appli n'appartient qu'à un profil
    p.apps.clear();
    for (auto& [part, v] : from->draft) p.saved[part] = v;
    p.draft.clear();
    if (isCommon (*from)) p.parts = Profile::voice | Profile::mix | Profile::sounds | Profile::mini;
    for (const int part : kParts) if (! p.has (part)) p.saved.erase (part);
    const auto made = p.uid;
    all.push_back (std::move (p));
    changed();
    return made;
}

void Profiles::rename (const juce::String& uid, const juce::String& name, int icon)
{
    auto* p = get (uid);
    if (p == nullptr || isCommon (*p) || name.trim().isEmpty()) return;
    p->name = uniqueName (name, uid);
    p->icon = icon;
    changed();
}

std::pair<Profile, int> Profiles::remove (const juce::String& uid)
{
    const auto* p = find (uid);
    if (p == nullptr || isCommon (*p)) return { {}, -1 };
    if (uid == active)
    {
        const auto back = byItself && find (before) != nullptr && before != uid ? before : juce::String (kCommon);
        switchTo (back);
        byItself = false;
        before.clear();
    }
    if (before == uid) before = kCommon;
    const int index = (int) (find (uid) - all.data());
    auto out = std::make_pair (all[(size_t) index], index);
    all.erase (all.begin() + index);
    changed();
    return out;
}

void Profiles::restore (const Profile& p, int index)
{
    if (p.uid.isEmpty() || find (p.uid) != nullptr) return;
    auto q = p;
    q.name = uniqueName (p.name);
    all.insert (all.begin() + juce::jlimit (1, (int) all.size(), index), std::move (q));
    changed();
}

//==============================================================================
bool Profiles::isModified() const
{
    const auto& p = getActive();
    if (isCommon (p) || capture == nullptr) return false;
    for (const int part : kParts)
        if (p.has (part) && ! Profile::isSoft (part)) if (const auto s = p.saved.find (part); s != p.saved.end() && s->second != capture (part)) return true;
    return false;
}

void Profiles::saveChanges()
{
    auto* p = get (active);
    if (p == nullptr || isCommon (*p)) return;
    for (const int part : kParts) if (p->has (part)) p->saved[part] = capture (part);
    p->draft.clear();
    changed();
}

void Profiles::revertChanges()
{
    auto* p = get (active);
    if (p == nullptr || isCommon (*p)) return;
    p->draft.clear();
    for (const int part : kParts) if (p->has (part) && ! Profile::isSoft (part) && p->saved.count (part) != 0 && p->saved[part] != capture (part)) apply (part, p->saved[part]);
    changed();
}

void Profiles::setPart (const juce::String& uid, int part, bool on)
{
    auto* p = get (uid);
    if (p == nullptr || isCommon (*p) || p->has (part) == on) return;
    keepCurrent();
    p->parts = on ? p->parts | part : p->parts & ~part;
    for (const int k : { part, part == Profile::sounds ? (int) Profile::soundsPlace : part == Profile::mini ? (int) Profile::miniPlace : 0 })
    {
        if (k == 0) continue;
        const auto common = all.front().value (k), now = uid == active ? capture (k) : common;       // il part des réglages habituels
        p->draft.erase (k);
        if (on) { p->saved[k] = now; continue; }
        p->saved.erase (k);
        if (uid == active && common.isNotEmpty() && common != now) apply (k, common);
    }
    changed();
}

//==============================================================================
void Profiles::setAutomatic (const juce::String& uid, bool on)
{
    auto* p = get (uid);
    if (p == nullptr || isCommon (*p)) return;
    p->automatic = on;
    settled.clear();
    changed();
}

juce::String Profiles::addApp (const juce::String& uid, const juce::String& program)
{
    auto* p = get (uid);
    const auto name = programName (program);
    if (p == nullptr || isCommon (*p) || name.isEmpty()) return {};
    juce::String had;
    for (auto& o : all) if (o.uid != uid && o.apps.contains (name)) { o.apps.removeString (name); had = o.name; }
    p->apps.addIfNotAlreadyThere (name);
    settled.clear();
    changed();
    return had;
}

void Profiles::removeApp (const juce::String& uid, const juce::String& program)
{
    if (auto* p = get (uid)) { p->apps.removeString (programName (program)); changed(); }
}

void Profiles::setOnLeave (const juce::String& uid, int leave)
{
    if (auto* p = get (uid)) { p->onLeave = juce::jlimit (0, 2, leave); changed(); }
}

void Profiles::setLocked (bool l)
{
    if (l == locked) return;
    locked = l;
    settled.clear();                                      // déverrouillé : on regarde de nouveau quelle appli est devant
    if (onChanged) onChanged();
}

bool Profiles::isAutomaticOn() const { return settings.getBool (kAuto, true); }
void Profiles::setAutomaticOn (bool on) { settings.set (kAuto, on); settled.clear(); if (onChanged) onChanged(); }
bool Profiles::hasAutomatic() const { for (auto& p : all) if (p.automatic && ! p.apps.isEmpty()) return true; return false; }

const Profile* Profiles::wantedFor (const juce::String& app) const
{
    for (auto& p : all) if (p.automatic && p.apps.contains (app)) return &p;
    return nullptr;
}

void Profiles::watch (double nowMs)
{
    if (! byItself && ! hasAutomatic()) return;
    const auto app = frontApp();
    if (app.isEmpty() || app == sysint::kOurselves) { candidate.clear(); return; }              // VoixLab devant : on ne change rien
    if (app != candidate) { candidate = app; since = nowMs; return; }
    if (nowMs - since < kDelayMs || app == settled) return;
    settled = app;
    if (locked || ! isAutomaticOn()) return;
    if (handFor == app) return;                                                                  // choisi à la main pour cette appli
    handFor.clear();

    const auto* wanted = wantedFor (app);
    const auto was = active;
    if (wanted != nullptr)
    {
        if (wanted->uid == active) return;
        if (! byItself) before = active;
        byItself = true;
        switchTo (wanted->uid);
    }
    else if (byItself)
    {
        const int leave = getActive().onLeave;
        const auto back = leave == Profile::common || find (before) == nullptr ? juce::String (kCommon) : before;
        byItself = false;
        before.clear();
        if (leave != Profile::keep) switchTo (back);
    }
    else return;
    changed();
    if (active != was && onAutomatic) onAutomatic (getActive());
}

void Profiles::soundMoved (const juce::String& from, const juce::String& to)
{
    if (follow == nullptr || all.size() < 2) return;
    for (auto& p : all)
        for (auto* m : { &p.saved, &p.draft })
            for (auto& [part, v] : *m) follow (part, v, from, to);
    save();
}
