#pragma once

#include "audio/AudioEngine.h"
#include "Hotkeys.h"
#include "Settings.h"
#include "Presets.h"

/** Références partagées entre les pages de l'interface. */
struct AppContext
{
    AudioEngine& engine;
    Settings& settings;
    HotkeyManager& hotkeys;
    SoundLibrary& library;
    PresetManager& presets;

    /** Sauvegarde tous les raccourcis dans les réglages. */
    std::function<void()> saveHotkeys;
    /** Applique l'état « m'écouter » (ouvre / ferme le casque). */
    std::function<void()> applyMonitor;
};

/** Clés de réglages des effets. */
inline juce::String fxKey (const juce::String& effectId, const juce::String& paramId)
{
    return "fx." + effectId + "." + paramId;
}

/** Réglages « en plus » d'un effet (ex. la chaîne de « Mon effet »), rangés en JSON dans une clé. */
inline void saveEffectExtraState (Settings& settings, const Effect& fx)
{
    if (! fx.hasExtraState()) return;
    std::map<juce::String, float> m;
    fx.saveExtraState (m);
    auto o = new juce::DynamicObject();
    for (auto& [k, v] : m) o->setProperty (k, v);
    settings.set (fxKey (fx.getId(), "~state"), juce::JSON::toString (juce::var (o), true));
}

inline void loadEffectExtraState (Settings& settings, Effect& fx)
{
    if (! fx.hasExtraState()) return;
    std::map<juce::String, float> m;
    const auto parsed = juce::JSON::parse (settings.getString (fxKey (fx.getId(), "~state")));   // (garder le var vivant)
    if (auto* o = parsed.getDynamicObject())
        for (auto& nv : o->getProperties())
            if (nv.value.isDouble() || nv.value.isInt()) m[nv.name.toString()] = juce::jlimit (0.0f, 1.0f, (float) (double) nv.value);
    fx.loadExtraState (m);
}
