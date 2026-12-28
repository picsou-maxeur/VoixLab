#include "Presets.h"
#include "AppContext.h"

namespace
{
constexpr float kSameTol = 1.0e-3f;          // un curseur « au même endroit » (les valeurs sont dans [0, 1])
const char* kListKey   = "presets.list";
const char* kActiveKey = "presets.active";
const char* kDraftKey  = "presets.draft";
const char* kFormat    = "voixlab-voix";

float num (const juce::var& v, float def)
{
    if (v.isDouble() || v.isInt() || v.isInt64() || v.isBool())
    {
        const auto d = (double) v;
        if (std::isfinite (d)) return (float) d;
    }
    return def;
}
}

PresetManager::PresetManager (VoiceEngine& v, Settings& s, HotkeyManager& h)
    : voice (v), settings (s), hotkeys (h)
{
}

//==============================================================================
int PresetManager::indexOf (const juce::String& uid) const
{
    if (uid.isEmpty()) return -1;
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].uid == uid) return (int) i;
    return -1;
}

const PresetManager::Preset* PresetManager::find (const juce::String& uid) const
{
    const int i = indexOf (uid);
    return i >= 0 ? &presets[(size_t) i] : nullptr;
}

juce::String PresetManager::newUid()
{
    return juce::Uuid().toString().substring (0, 12);
}

juce::String PresetManager::cleanName (const juce::String& s)
{
    juce::String out;
    for (auto c : s)
        out << (c < 32 ? juce::juce_wchar (' ') : c);
    out = out.trim();
    while (out.contains ("  ")) out = out.replace ("  ", " ");
    return out.substring (0, 40).trim();
}

juce::String PresetManager::uniqueName (const juce::String& wanted, const juce::String& exceptUid) const
{
    const auto base = cleanName (wanted).isNotEmpty() ? cleanName (wanted) : juce::String::fromUTF8 ("Ma voix");
    auto taken = [this, &exceptUid] (const juce::String& n)
    {
        for (auto& p : presets)
            if (p.uid != exceptUid && p.name.equalsIgnoreCase (n)) return true;
        return false;
    };
    if (! taken (base)) return base;
    for (int k = 2; k < 1000; ++k)
    {
        const auto n = base + " " + juce::String (k);
        if (! taken (n)) return n;
    }
    return base + " " + newUid().substring (0, 4);
}

juce::String PresetManager::describe (const Preset& p) const
{
    auto nameOf = [this] (const juce::String& id)
    {
        const int i = voice.indexOf (id);
        return i >= 0 ? voice.getEffect (i).getName() : id;
    };
    auto d = nameOf (p.main.effectId);
    if (p.hasSecond) d << " + " << nameOf (p.second.effectId);
    return d;
}

//==============================================================================
PresetManager::Snapshot PresetManager::captureEffect (int index) const
{
    Snapshot s;
    auto& fx = voice.getEffect (index);
    s.effectId = fx.getId();
    for (int p = 0; p < fx.getNumParams(); ++p)
        s.params[fx.getSpec (p).id] = fx.getParam (p);
    s.dosage = fx.hasDosage() ? fx.dosage.load() : 1.0f;
    s.volume = fx.volume.load();
    fx.saveExtraState (s.params);         // « Mon effet » : sa chaîne de briques
    return s;
}

void PresetManager::applySnapshot (VoiceEngine& engine, int index, const Snapshot& s)
{
    auto& fx = engine.getEffect (index);
    for (int p = 0; p < fx.getNumParams(); ++p)
    {
        auto it = s.params.find (fx.getSpec (p).id);
        fx.setParam (p, it != s.params.end() ? it->second : fx.getSpec (p).defaultValue);
    }
    fx.dosage = fx.hasDosage() ? juce::jlimit (0.0f, 1.0f, s.dosage) : 1.0f;
    fx.volume = juce::jlimit (0.0f, 1.0f, s.volume);
    if (fx.hasExtraState()) fx.loadExtraState (s.params);
}

bool PresetManager::sameSnapshot (int index, const Snapshot& s) const
{
    auto& fx = voice.getEffect (index);
    for (int p = 0; p < fx.getNumParams(); ++p)
    {
        auto it = s.params.find (fx.getSpec (p).id);
        const float want = it != s.params.end() ? juce::jlimit (0.0f, 1.0f, it->second) : fx.getSpec (p).defaultValue;
        if (std::abs (fx.getParam (p) - want) > kSameTol) return false;
    }
    if (fx.hasDosage() && std::abs (fx.dosage.load() - s.dosage) > kSameTol) return false;
    if (fx.hasExtraState())
    {
        std::map<juce::String, float> now, want;
        fx.saveExtraState (now);
        for (auto& [k, v] : s.params) if (k == "n" || k.startsWithChar ('m')) want[k] = v;
        if (now.size() != want.size()) return false;
        for (auto& [k, v] : now)
        {
            auto it = want.find (k);
            if (it == want.end() || std::abs (it->second - v) > kSameTol) return false;
        }
    }
    return std::abs (fx.volume.load() - s.volume) <= kSameTol;
}

void PresetManager::restoreBase (int index)
{
    if (index < 0 || index >= voice.getNumEffects()) return;
    auto& fx = voice.getEffect (index);
    for (int p = 0; p < fx.getNumParams(); ++p)
        fx.setParam (p, settings.getFloat (fxKey (fx.getId(), fx.getSpec (p).id), fx.getSpec (p).defaultValue));
    fx.dosage = juce::jlimit (0.0f, 1.0f, settings.getFloat (fxKey (fx.getId(), "dosage"), 1.0f));
    fx.volume = juce::jlimit (0.0f, 1.0f, settings.getFloat (fxKey (fx.getId(), "volume"), 0.5f));
    loadEffectExtraState (settings, fx);
}

void PresetManager::restoreTouched()
{
    for (int i : touched) restoreBase (i);
    touched.clear();
}

PresetManager::Preset PresetManager::capture (const juce::String& name) const
{
    Preset p;
    p.uid = newUid();
    p.name = name;
    const int sel = juce::jlimit (0, voice.getNumEffects() - 1, voice.selected.load());
    p.main = captureEffect (sel);
    const int sec = voice.secondary.load();
    if (sec >= 0 && sec < voice.getNumEffects() && sec != sel)
    {
        p.hasSecond = true;
        p.second = captureEffect (sec);
    }
    return p;
}

bool PresetManager::sameState (const Preset& p) const
{
    const int sel = voice.selected.load();
    if (sel < 0 || sel >= voice.getNumEffects() || voice.getEffect (sel).getId() != p.main.effectId) return false;
    if (! sameSnapshot (sel, p.main)) return false;
    const int sec = voice.secondary.load();
    const bool hasSec = sec >= 0 && sec < voice.getNumEffects() && sec != sel;
    if (hasSec != p.hasSecond) return false;
    if (! hasSec) return true;
    if (voice.getEffect (sec).getId() != p.second.effectId) return false;
    return sameSnapshot (sec, p.second);
}

bool PresetManager::isModified() const
{
    if (auto* p = find (active)) return ! sameState (*p);
    return false;
}

//==============================================================================
void PresetManager::applyPresetValues (const Preset& p)
{
    const int idx = voice.indexOf (p.main.effectId);
    if (idx < 0) return;
    applySnapshot (idx, p.main);
    touched.push_back (idx);

    int idx2 = p.hasSecond ? voice.indexOf (p.second.effectId) : -1;
    if (idx2 == idx) idx2 = -1;
    if (idx2 >= 0)
    {
        applySnapshot (idx2, p.second);
        touched.push_back (idx2);
    }
    voice.secondary = idx2;
    voice.selected = idx;
    settings.set ("fx.selected", p.main.effectId);
}

bool PresetManager::configure (VoiceEngine& engine, const Preset& p)
{
    const int a = engine.indexOf (p.main.effectId), b = p.hasSecond ? engine.indexOf (p.second.effectId) : -1;
    if (a < 0) return false;
    applySnapshot (engine, a, p.main);
    if (b >= 0 && b != a) applySnapshot (engine, b, p.second);
    engine.selected = a;
    engine.secondary = b != a ? b : -1;
    engine.enabled = true;
    return true;
}

PresetManager::Preset PresetManager::presetOf (int i) const
{
    Preset p;
    if (juce::isPositiveAndBelow (i, voice.getNumEffects())) { p.main = captureEffect (i); p.name = voice.getEffect (i).getName(); }
    return p;
}

void PresetManager::applyLoose (const Preset& p)
{
    if (voice.indexOf (p.main.effectId) < 0) return;
    if (p.uid.isNotEmpty() && find (p.uid) != nullptr) apply (p.uid, true);          // une voix enregistrée : elle redevient active, avec les retouches en brouillon
    else selectEffect (voice.indexOf (p.main.effectId));
    const int a = voice.indexOf (p.main.effectId), b = p.hasSecond ? voice.indexOf (p.second.effectId) : -1;
    applySnapshot (a, p.main);
    if (b >= 0 && b != a) applySnapshot (b, p.second);
    voice.secondary = b != a ? b : -1;
    voice.enabled = true;
    settings.set ("fx.enabled", true);
    if (! noteLiveEdit())
    {
        // Effet sans voix enregistrée : ces réglages deviennent les siens
        settings.set ("fx.second", b >= 0 && b != a ? p.second.effectId : juce::String());
        for (const int i : { a, b != a ? b : -1 })
        {
            if (i < 0) continue;
            auto& fx = voice.getEffect (i);
            for (int k = 0; k < fx.getNumParams(); ++k) settings.set (fxKey (fx.getId(), fx.getSpec (k).id), fx.getParam (k));
            settings.set (fxKey (fx.getId(), "dosage"), fx.dosage.load());
            settings.set (fxKey (fx.getId(), "volume"), fx.volume.load());
            saveEffectExtraState (settings, fx);
        }
    }
    changed();
}

juce::String PresetManager::toText() const
{
    auto p = capture ("profil");
    p.uid = active;
    auto* o = new juce::DynamicObject();
    o->setProperty ("on", voice.enabled.load());
    o->setProperty ("voice", toVar (p, true));
    return juce::JSON::toString (juce::var (o), true);
}

void PresetManager::fromText (const juce::String& text)
{
    const auto v = juce::JSON::parse (text);
    Preset p;
    if (! v.isObject() || ! fromVar (v["voice"], p)) return;
    applyLoose (p);
    const bool on = v["on"];
    voice.enabled = on;
    settings.set ("fx.enabled", on);
    changed();
}

bool PresetManager::apply (const juce::String& uid, bool enable)
{
    auto* p = find (uid);
    if (p == nullptr || voice.indexOf (p->main.effectId) < 0) return false;
    restoreTouched();
    applyPresetValues (*p);
    active = uid;
    settings.set (kActiveKey, uid);
    settings.remove (kDraftKey);
    if (enable)
    {
        voice.enabled = true;
        settings.set ("fx.enabled", true);
    }
    changed();
    return true;
}

void PresetManager::selectEffect (int index)
{
    if (index < 0 || index >= voice.getNumEffects()) return;
    const bool leaving = hasActive();
    if (leaving)
    {
        restoreTouched();
        active.clear();
        settings.remove (kActiveKey);
        settings.remove (kDraftKey);
        // le 2e effet redevient celui de tes réglages de base
        const int second = voice.indexOf (settings.getString ("fx.second"));
        voice.secondary = second >= 0 && second != index ? second : -1;
    }
    voice.selected = index;
    if (voice.secondary.load() == index)     // un effet ne peut pas être combiné avec lui-même
    {
        voice.secondary = -1;
        settings.set ("fx.second", juce::String());
    }
    settings.set ("fx.selected", voice.getEffect (index).getId());
    if (leaving) changed();
}

juce::String PresetManager::saveNew (const juce::String& name)
{
    auto p = capture (uniqueName (name));
    // les effets de la nouvelle voix sont maintenant « pilotés » par elle
    for (int i : { voice.indexOf (p.main.effectId), p.hasSecond ? voice.indexOf (p.second.effectId) : -1 })
        if (i >= 0 && std::find (touched.begin(), touched.end(), i) == touched.end())
            touched.push_back (i);
    presets.push_back (p);
    active = p.uid;
    settings.set (kActiveKey, active);
    settings.remove (kDraftKey);
    save();
    changed();
    return p.uid;
}

juce::String PresetManager::add (Preset p, const juce::String& name)
{
    p.uid = newUid();
    p.name = uniqueName (name);
    presets.push_back (p);
    save();
    changed();
    return p.uid;
}

void PresetManager::updateActive()
{
    const int i = indexOf (active);
    if (i < 0) return;
    auto c = capture ({});
    auto& p = presets[(size_t) i];
    p.main = c.main;
    p.hasSecond = c.hasSecond;
    p.second = c.second;
    for (int k : { voice.indexOf (p.main.effectId), p.hasSecond ? voice.indexOf (p.second.effectId) : -1 })
        if (k >= 0 && std::find (touched.begin(), touched.end(), k) == touched.end())
            touched.push_back (k);
    settings.remove (kDraftKey);
    save();
    changed();
}

void PresetManager::revertActive()
{
    auto* p = find (active);
    if (p == nullptr) return;
    restoreTouched();
    applyPresetValues (*p);
    settings.remove (kDraftKey);
    changed();
}

void PresetManager::setAppearance (const juce::String& uid, const juce::String& iconId, juce::uint32 colour, const juce::String& imageData)
{
    const int i = indexOf (uid);
    if (i < 0) return;
    auto& p = presets[(size_t) i];
    p.iconId = voice.indexOf (iconId) >= 0 ? iconId : juce::String();
    p.colour = colour;
    p.imageData = imageData;
    p.image = decodeImage (imageData);
    if (! p.image.isValid()) p.imageData.clear();
    save();
    changed();
}

juce::Colour PresetManager::colourOf (const Preset& p) const
{
    if (p.colour != 0) return juce::Colour (p.colour).withAlpha (1.0f);
    const int i = voice.indexOf (p.main.effectId);
    return i >= 0 ? voice.getEffect (i).getColour() : juce::Colour (0xff7c5cff);
}

juce::String PresetManager::iconOf (const Preset& p) const
{
    return p.iconId.isNotEmpty() ? p.iconId : p.main.effectId;
}

juce::String PresetManager::encodeImage (const juce::File& file)
{
    if (! file.existsAsFile() || file.getSize() > 30 * 1024 * 1024) return {};
    auto img = juce::ImageFileFormat::loadFrom (file);
    if (! img.isValid()) return {};
    const int side = juce::jmin (img.getWidth(), img.getHeight());
    img = img.getClippedImage ({ (img.getWidth() - side) / 2, (img.getHeight() - side) / 2, side, side });
    juce::Image out (juce::Image::ARGB, 128, 128, true);
    {
        juce::Graphics g (out);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (img, 0, 0, 128, 128, 0, 0, side, side);
    }
    juce::MemoryOutputStream mo;
    juce::PNGImageFormat png;
    if (! png.writeImageToStream (out, mo)) return {};
    return juce::Base64::toBase64 (mo.getData(), mo.getDataSize());   // base64 standard (lisible ailleurs)
}

juce::Image PresetManager::decodeImage (const juce::String& base64)
{
    if (base64.isEmpty() || base64.length() > 400 * 1024) return {};
    juce::MemoryOutputStream mb;
    if (! juce::Base64::convertFromBase64 (mb, base64.removeCharacters (" \r\n\t"))) return {};
    auto img = juce::ImageFileFormat::loadFrom (mb.getData(), mb.getDataSize());
    if (! img.isValid() || img.getWidth() > 512 || img.getHeight() > 512) return {};
    return img;
}

void PresetManager::rename (const juce::String& uid, const juce::String& name)
{
    const int i = indexOf (uid);
    if (i < 0) return;
    presets[(size_t) i].name = uniqueName (name, uid);
    save();
    changed();
}

juce::String PresetManager::duplicate (const juce::String& uid)
{
    const int i = indexOf (uid);
    if (i < 0) return {};
    auto copy = presets[(size_t) i];
    copy.uid = newUid();
    copy.name = uniqueName (copy.name + juce::String::fromUTF8 (" (copie)"));
    presets.insert (presets.begin() + i + 1, copy);
    save();
    changed();
    return copy.uid;
}

void PresetManager::remove (const juce::String& uid)
{
    const int i = indexOf (uid);
    if (i < 0) return;
    const auto action = actionFor (uid);
    Removed r { presets[(size_t) i], i, hotkeys.getBinding (action), uid == active };
    if (r.wasActive)
    {
        // l'effet continue, avec tes réglages de base
        const int idx = voice.indexOf (r.preset.main.effectId);
        selectEffect (idx >= 0 ? idx : juce::jlimit (0, voice.getNumEffects() - 1, voice.selected.load()));
    }
    if (r.key.isValid())
    {
        hotkeys.clearBinding (action);
        settings.remove ("hk." + action);
        hotkeys.notifyChanged();
    }
    presets.erase (presets.begin() + i);
    lastRemoved = std::move (r);
    save();
    changed();
}

bool PresetManager::undoRemove()
{
    if (! lastRemoved) return false;
    auto r = std::move (*lastRemoved);
    lastRemoved.reset();
    if (indexOf (r.preset.uid) >= 0) return false;
    r.preset.name = uniqueName (r.preset.name, r.preset.uid);
    presets.insert (presets.begin() + juce::jlimit (0, (int) presets.size(), r.index), r.preset);
    const auto action = actionFor (r.preset.uid);
    if (r.key.isValid() && hotkeys.findActions (r.key).isEmpty())     // la touche n'a pas été reprise entre-temps
    {
        hotkeys.setBinding (action, r.key);
        settings.set ("hk." + action, r.key.serialise());
        hotkeys.notifyChanged();
    }
    save();
    if (r.wasActive) apply (r.preset.uid, false);
    else changed();
    return true;
}

bool PresetManager::noteLiveEdit()
{
    if (! hasActive()) return false;
    auto draft = capture ({});
    draft.uid = active;
    settings.set (kDraftKey, juce::JSON::toString (toVar (draft, true), true));
    return true;
}

//==============================================================================
void PresetManager::migrateParams (const juce::String& effectId, std::map<juce::String, float>& p)
{
    // Connexion qui lag : la v1.12 / 1.12.1 avait d'autres curseurs ; la v1.12.2 revient à ceux de la
    // v1.11.1 (Connexion / Durée des bugs / Style) + Retard + Retard variable.
    if (effectId == "lag" && ! p.count ("conn")
        && (p.count ("drops") || p.count ("quality") || p.count ("droplen") || p.count ("catchup")))
    {
        const float q = p.count ("quality") ? p["quality"] : 0.5f;
        const float dl = p.count ("droplen") ? p["droplen"] : 0.28f;
        const float st = p.count ("style") ? p["style"] : 0.5f;      // 0 Silence, 0,5 Répétitions, 1 Robot
        for (auto* k : { "drops", "droplen", "quality", "catchup", "style" }) p.erase (k);
        p["conn"]   = q;
        p["length"] = juce::jlimit (0.0f, 1.0f, (dl - 0.1f) / 0.45f);
        p["style"]  = st > 0.75f ? 1.0f : (st > 0.25f ? 0.0f : 0.4f);
    }

    // Une voix gardée ou reçue avant le curseur « Consonnes » (v2.7) doit sonner exactement pareil
    if ((effectId == "gender" || effectId == "pitch" || effectId == "natural") && ! p.count ("crisp")) p["crisp"] = 0.0f;
}

//==============================================================================
juce::var PresetManager::toVar (const Preset& p, bool withUid) const
{
    auto snap = [] (juce::DynamicObject& o, const Snapshot& s, const juce::String& suffix)
    {
        auto params = new juce::DynamicObject();
        for (auto& [id, v] : s.params) params->setProperty (id, v);
        o.setProperty ("params" + suffix, juce::var (params));
        o.setProperty ("dosage" + suffix, s.dosage);
        o.setProperty ("volume" + suffix, s.volume);
    };
    auto o = new juce::DynamicObject();
    if (withUid) o->setProperty ("uid", p.uid);
    o->setProperty ("name", p.name);
    o->setProperty ("effect", p.main.effectId);
    snap (*o, p.main, {});
    if (p.hasSecond)
    {
        o->setProperty ("effect2", p.second.effectId);
        snap (*o, p.second, "2");
    }
    if (p.iconId.isNotEmpty()) o->setProperty ("icon", p.iconId);
    if (p.colour != 0) o->setProperty ("colour", "#" + juce::String::toHexString ((int) (p.colour & 0xffffff)).paddedLeft ('0', 6));
    if (p.imageData.isNotEmpty()) o->setProperty ("image", p.imageData);
    return juce::var (o);
}

bool PresetManager::fromVar (const juce::var& v, Preset& out) const
{
    auto* o = v.getDynamicObject();
    if (o == nullptr) return false;
    auto readSnap = [o] (Snapshot& s, const juce::String& suffix) -> bool
    {
        s.effectId = o->getProperty ("effect" + suffix).toString().trim();
        if (s.effectId.isEmpty() || s.effectId.length() > 64) return false;
        s.params.clear();
        if (auto* params = o->getProperty ("params" + suffix).getDynamicObject())
            for (auto& nv : params->getProperties())
            {
                const float f = num (nv.value, -1.0f);
                if (f >= -0.5f && nv.name.toString().length() <= 64)
                    s.params[nv.name.toString()] = juce::jlimit (0.0f, 1.0f, f);
            }
        migrateParams (s.effectId, s.params);
        s.dosage = juce::jlimit (0.0f, 1.0f, num (o->getProperty ("dosage" + suffix), 1.0f));
        s.volume = juce::jlimit (0.0f, 1.0f, num (o->getProperty ("volume" + suffix), 0.5f));
        return true;
    };

    Preset p;
    p.uid = o->getProperty ("uid").toString().trim();
    p.name = cleanName (o->getProperty ("name").toString());
    if (! readSnap (p.main, {})) return false;
    p.hasSecond = o->getProperty ("effect2").toString().trim().isNotEmpty() && readSnap (p.second, "2");
    if (p.name.isEmpty()) p.name = juce::String::fromUTF8 ("Ma voix");
    const auto icon = o->getProperty ("icon").toString().trim();
    if (icon.length() <= 64 && voice.indexOf (icon) >= 0) p.iconId = icon;
    const auto col = o->getProperty ("colour").toString().trim();
    if (col.startsWithChar ('#') && col.length() == 7 && col.substring (1).containsOnly ("0123456789abcdefABCDEF"))
        p.colour = 0xff000000u | (juce::uint32) col.substring (1).getHexValue32();
    const auto img = o->getProperty ("image").toString();
    if (img.isNotEmpty())
    {
        p.image = decodeImage (img);
        if (p.image.isValid()) p.imageData = img;
    }
    out = std::move (p);
    return true;
}

void PresetManager::save()
{
    juce::Array<juce::var> arr;
    for (auto& p : presets) arr.add (toVar (p, true));
    settings.set (kListKey, juce::JSON::toString (juce::var (arr), true));
}

void PresetManager::load()
{
    presets.clear();
    touched.clear();
    active.clear();

    const auto parsed = juce::JSON::parse (settings.getString (kListKey));
    if (auto* arr = parsed.getArray())
        for (auto& v : *arr)
        {
            Preset p;
            if (! fromVar (v, p)) continue;
            if (p.uid.isEmpty() || indexOf (p.uid) >= 0) p.uid = newUid();
            p.name = uniqueName (p.name, p.uid);
            presets.push_back (std::move (p));
        }

    const auto wanted = settings.getString (kActiveKey);
    auto* p = find (wanted);
    if (p == nullptr || voice.indexOf (p->main.effectId) < 0)
    {
        settings.remove (kActiveKey);
        settings.remove (kDraftKey);
        return;
    }
    active = wanted;

    // brouillon (changements pas encore enregistrés quand tu as fermé l'appli)
    Preset draft;
    if (fromVar (juce::JSON::parse (settings.getString (kDraftKey)), draft)
        && draft.uid == active && voice.indexOf (draft.main.effectId) >= 0)
        applyPresetValues (draft);
    else
    {
        settings.remove (kDraftKey);
        applyPresetValues (*p);
    }
}

//==============================================================================
bool PresetManager::exportTo (const juce::String& uid, const juce::File& file) const
{
    auto* p = find (uid);
    if (p == nullptr) return false;
    auto v = toVar (*p, false);
    if (auto* o = v.getDynamicObject())
    {
        o->setProperty ("format", kFormat);
        o->setProperty ("version", 1);
        o->setProperty ("description", describe (*p));
    }
    return file.replaceWithText (juce::JSON::toString (v));
}

juce::String PresetManager::importFrom (const juce::File& file, juce::String& error)
{
    error.clear();
    if (! file.existsAsFile()) { error = juce::String::fromUTF8 ("Fichier introuvable."); return {}; }
    if (file.getSize() > 256 * 1024) { error = juce::String::fromUTF8 ("Ce fichier est trop gros pour être une voix VoixLab."); return {}; }

    const auto v = juce::JSON::parse (file.loadFileAsString());
    auto* o = v.getDynamicObject();
    Preset p;
    if (o == nullptr || (o->hasProperty ("format") && o->getProperty ("format").toString() != kFormat) || ! fromVar (v, p))
    {
        error = juce::String::fromUTF8 ("Ce fichier n'est pas une voix VoixLab.");
        return {};
    }
    if (voice.indexOf (p.main.effectId) < 0)
    {
        error = juce::String::fromUTF8 ("Cette voix utilise un effet que ta version de VoixLab n'a pas (« ")
              + p.main.effectId + juce::String::fromUTF8 (" »). Mets VoixLab à jour.");
        return {};
    }
    if (p.hasSecond && voice.indexOf (p.second.effectId) < 0)
        p.hasSecond = false;                          // 2e effet inconnu : on garde le principal
    if (o->getProperty ("name").toString().trim().isEmpty())
        p.name = file.getFileNameWithoutExtension();
    p.uid = newUid();
    p.name = uniqueName (p.name);
    presets.push_back (p);
    save();
    changed();
    return p.uid;
}
