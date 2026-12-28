#pragma once

#include <map>

#include "../JuceIncludes.h"
#include "DSP.h"

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

/** Description d'un curseur « simple » affiché à l'utilisateur. Valeur toujours dans [0, 1]. */
struct ParamSpec
{
    juce::String id;
    juce::String name;
    juce::String lowLabel;
    juce::String highLabel;
    float defaultValue = 0.5f;
    std::function<juce::String (float)> format;   // texte affiché (optionnel)
    int steps = 0;                                // > 1 : curseur à crans (choix discrets)
    float markerPos = -1.0f;                      // >= 0 : petit repère sur la piste (ex. « 0 » au milieu)
    juce::String markerLabel;

    /** Pour un curseur à crans : index du choix (0 … steps-1). */
    int toIndex (float v) const { return steps > 1 ? juce::roundToInt (v * (float) (steps - 1)) : 0; }
};

//==============================================================================
/**
    Classe de base d'un effet de voix (mono).

    Chaque effet expose quelques curseurs compréhensibles (ParamSpec) ; derrière,
    un curseur pilote souvent plusieurs réglages techniques.
    Les curseurs communs « Dosage » et « Volume » sont gérés ici.
*/
class Effect
{
public:
    Effect (juce::String id, juce::String name, juce::String description,
            juce::Colour colour, std::vector<ParamSpec> specs);
    virtual ~Effect() = default;

    const juce::String& getId() const noexcept           { return id; }
    const juce::String& getName() const noexcept         { return name; }
    const juce::String& getDescription() const noexcept  { return description; }
    juce::Colour getColour() const noexcept              { return colour; }
    const juce::String& getCategory() const noexcept     { return category; }
    void setCategory (const juce::String& c)             { category = c; }

    int getNumParams() const noexcept                    { return (int) specs.size(); }
    const ParamSpec& getSpec (int i) const               { return specs[(size_t) i]; }

    float getParam (int i) const noexcept                { return values[(size_t) i]->load (std::memory_order_relaxed); }
    void  setParam (int i, float v) noexcept             { values[(size_t) i]->store (vdsp::clamp01 (v), std::memory_order_relaxed); }

    /** Pas de « Dosage » pour cet effet (hauteur changée ou voix décalée : mélanger avec la voix
        normale donnerait deux voix superposées). L'effet tourne toujours à 100 %. */
    void disableDosage() noexcept { dosageEnabled = false; }
    bool hasDosage() const noexcept { return dosageEnabled; }

    /** Curseurs communs : Dosage (voix normale -> effet) et Volume (-12 dB … +12 dB par défaut,
        0,5 = 0 dB). */
    std::atomic<float> dosage { 1.0f };
    std::atomic<float> volume { 0.5f };

    /** Plage du curseur Volume : moitié gauche = minDb … 0 dB, moitié droite = 0 dB … maxDb. */
    float getVolumeMinDb() const noexcept { return volMinDb; }
    float getVolumeMaxDb() const noexcept { return volMaxDb; }
    float volumeToDb (float v) const noexcept
    {
        if (volMinDb == -12.0f && volMaxDb == 12.0f) return vdsp::lerp (-12.0f, 12.0f, v);   // historique, au bit près
        return v < 0.5f ? vdsp::lerp (volMinDb, 0.0f, v * 2.0f) : vdsp::lerp (0.0f, volMaxDb, v * 2.0f - 1.0f);
    }
    /** Le Volume est le réglage principal de cet effet (affiché en premier, en grand). */
    bool isVolumeFirst() const noexcept { return volumeFirst; }
    /** Recréation fidèle d'un filtre OBS : la sortie est écrêtée comme dans OBS, sans limiteur. */
    bool isObsFaithful() const noexcept { return id.startsWith ("obs_"); }

    void resetParamsToDefault();

    /** Points de départ proposés (« Grave naturel »…) : valeurs des curseurs cités, les autres reviennent à leur défaut. */
    struct Start { juce::String name, hint; std::map<juce::String, float> values; };
    virtual std::vector<Start> getStarts() const { return {}; }

    /** Retard volontaire ajouté par l'effet, en secondes (« Connexion qui lag » : curseur Retard). Tous les fils. */
    virtual float getTailSeconds() const { return 0.0f; }

    /** Retard dû au calcul de l'effet lui-même, en secondes (délai affiché). Tous les fils. */
    double getProcessingSeconds() const noexcept { return shownLatency.load(); }

    /** Réglages en plus des curseurs fixes (ex. la chaîne de briques de « Mon effet »), sous forme
        de clés libres → valeurs dans [0, 1]. Utilisé par les voix enregistrées et la sauvegarde. */
    virtual bool hasExtraState() const { return false; }
    virtual void saveExtraState (std::map<juce::String, float>&) const {}
    virtual void loadExtraState (const std::map<juce::String, float>&) {}

    // --- thread audio ---
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    /** Vide les mémoires (échos, retards…) mais garde le réglage automatique du volume. */
    void forget();
    /** in et out doivent être deux buffers distincts. */
    void process (const float* in, float* out, int numSamples);

protected:
    virtual void prepareEffect() = 0;
    virtual void resetEffect() = 0;
    /** Écrit le signal 100 % traité dans out. */
    virtual void processWet (const float* in, float* out, int numSamples) = 0;

    /** Pour les effets qui doivent garder leur niveau exact (ex. recréations OBS). */
    void disableAutoLevel() noexcept { autoLevel = false; }
    void setVolumeRange (float minDb, float maxDb, bool showFirst) noexcept { volMinDb = minDb; volMaxDb = maxDb; volumeFirst = showFirst; }
    /** Retard (échantillons) du signal traité : la voix d'origine mélangée par « Dosage » est retardée
        d'autant (sinon, à mi-dosage, on entendrait un écho). À appeler dans prepareEffect(). */
    void setWetLatency (int samples) noexcept { wetLatency = std::max (0, samples); shownLatency = wetLatency / fs; }
    /** Même information, quand le retard dépend des réglages et que l'effet n'a pas de Dosage (Naturel, « Mon effet »). */
    void showLatency (int samples) noexcept { shownLatency = std::max (0, samples) / fs; }

    /** Valeur lissée d'un curseur (évite les clics quand on bouge un slider). */
    float sp (int i) const noexcept { return smoothed[(size_t) i]; }
    /** Facteur pour un bruit blanc : même densité (même souffle audible) à 44,1, 48 ou 96 kHz. */
    float noiseScale() const noexcept { return noiseK; }

    double fs = 48000.0;

private:
    juce::String id, name, description, category;
    juce::Colour colour;
    std::vector<ParamSpec> specs;
    std::vector<std::unique_ptr<std::atomic<float>>> values;
    std::vector<float> smoothed;
    juce::SmoothedValue<float> smDosage, smGain;

    // Égalisation automatique du volume : l'effet garde à peu près le volume de ta voix.
    float inPow = 0, wetPow = 0, autoGain = 1, powCoef = 0, gainCoef = 0;
    int wetLatency = 0;
    std::atomic<double> shownLatency { 0.0 };
    std::vector<float> dryRing;
    int64_t dryPos = 0, dryMask = 0;
    bool autoLevel = true;
    bool dosageEnabled = true;
    float volMinDb = -12.0f, volMaxDb = 12.0f;
    bool volumeFirst = false;
    static constexpr int kSubBlock = 32;
    float noiseK = 1.0f;
    float subCoef = 0.03f;
};

/** Crée la liste des effets disponibles (ordre d'affichage, groupés par catégorie). */
std::vector<std::unique_ptr<Effect>> createAllEffects();

/** Catégories dans l'ordre d'affichage. */
juce::StringArray getEffectCategories();

/** Effets ajoutés en v1.1 (EffectsExtra.cpp). */
std::vector<std::unique_ptr<Effect>> createExtraEffects();

/** « Mes effets » : chaînes de filtres OBS recréées (ObsEffects.cpp). */
std::vector<std::unique_ptr<Effect>> createObsEffects();
