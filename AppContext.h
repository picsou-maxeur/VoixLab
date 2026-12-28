#pragma once

#include "audio/AudioEngine.h"
#include "Hotkeys.h"
#include "Settings.h"
#include "Presets.h"
#include "SystemIntegration.h"
#include "Updates.h"
#include "Deck.h"
#include "AudioSetup.h"
#include "Profiles.h"

/** Références partagées entre les pages de l'interface. */
struct AppContext
{
    AudioEngine& engine;
    Settings& settings;
    HotkeyManager& hotkeys;
    SoundLibrary& library;
    PresetManager& presets;
    UpdateChecker& updates;
    Deck& deck;
    AudioSetup& audio;
    Profiles& profiles;

    /** Sauvegarde tous les raccourcis dans les réglages. */
    std::function<void()> saveHotkeys;
    /** Applique l'état « m'écouter » (ouvre / ferme le casque). */
    std::function<void()> applyMonitor;
    /** Ouvre l'assistant de configuration / les nouveautés. */
    std::function<void()> openAssistant, openWhatsNew;
    /** Un réglage de fenêtre a changé (taille de l'interface, zone de notification). */
    std::function<void()> applyWindowSettings;

    /** Exécute une commande (« mic.toggleMute », « fx.select.demon »…) : le même chemin pour un clic, un raccourci,
        le menu près de l'horloge ou la mini-fenêtre. */
    std::function<void (const juce::String& action)> run;
    /** Petit message en bas de la fenêtre, avec ou sans bouton (« Annuler »). */
    std::function<void (const juce::String& text, bool warning)> notify;
    std::function<void (const juce::String& text, const juce::String& button, std::function<void()> action)> offer;
    /** Ouvre une page (0 à 3) et, dans Réglages, une rubrique. */
    std::function<void (int page, const juce::String& section)> goTo;
    /** Ferme tout (audio compris), fait ce travail pendant que plus rien n'utilise les sons ni les réglages, puis rouvre
        VoixLab. Les coupures en cours restent en place et aucun son ne repart. */
    std::function<void (std::function<void()> between)> rebuild;
    /** L'apparence a changé (couleur, taille des cartes, animations). keep = relire les réglages enregistrés. */
    std::function<void (bool keep)> applyLook;
    /** Un réglage de la mini-fenêtre a changé. */
    std::function<void()> applyMini;
    /** « Couper en maintenant » : la touche a peut-être été relâchée sans qu'on le voie. Le micro reste coupé
        jusqu'à une reprise volontaire. */
    bool holdUnsure = false;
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
