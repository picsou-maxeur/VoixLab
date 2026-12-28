#pragma once

#include "../JuceIncludes.h"
#include "Soundboard.h"
#include <array>
#include <atomic>
#include <vector>

/** Petits sons de l'interface (tous synthétisés, aucun fichier). */
enum class UiSound
{
    hover,        // survol d'un élément cliquable
    click,        // clic sur un bouton
    toggleOn,     // interrupteur activé
    toggleOff,    // interrupteur coupé
    tab,          // changement d'onglet
    select,       // effet choisi (hauteur = note propre à chaque effet)
    error,        // action impossible
    popup,        // ouverture d'une liste / d'un panneau
    tick,         // cran d'un curseur
    hotkeyOn,     // raccourci : effet activé (confirmation en jeu)
    hotkeyOff,    // raccourci : effet coupé
    micOff,       // micro coupé / silence général (deux notes qui descendent)
    micOn,        // micro rétabli (deux notes qui montent)
    count
};

/**
    Joue les sons de l'interface sur un périphérique à part : le casque choisi pour
    « M'écouter », sinon la sortie par défaut de Windows. JAMAIS dans CABLE / Voicemeeter /
    la sortie vers Discord : tes amis n'entendent pas tes clics.

    Sert aussi à réécouter le test de voix (« Tester ma voix »).
*/
class UiSoundPlayer : private juce::AudioIODeviceCallback,
                      private juce::Timer
{
public:
    UiSoundPlayer();
    ~UiSoundPlayer() override;

    /** Fournis par le moteur audio : type de périphérique à utiliser, sortie vers Discord (interdite). */
    std::function<juce::AudioIODeviceType*()> getDeviceType;
    std::function<juce::String()> getMainOutputName;

    /** Casque choisi dans Réglages (vide = sortie par défaut de Windows). evenCable : l'utilisateur a confirmé que cette
        sortie virtuelle mène à son casque (Voicemeeter). Thread interface. */
    void setPreferredOutput (const juce::String& name, bool evenCable = false);
    /** Revoit le périphérique (appelé toutes les 2 s, et quand un réglage change). Thread interface. */
    void update();
    /** Ferme tout pour de bon (à appeler avant de détruire le moteur audio qui fournit le type). */
    void shutdown() { stopTimer(); close(); getDeviceType = nullptr; getMainOutputName = nullptr; }

    /** semitones : hauteur (ex. note propre à chaque effet). Thread interface. */
    void play (UiSound, float gain = 1.0f, float semitones = 0.0f);

    /** Réécoute d'un enregistrement mono. Renvoie false si aucune sortie n'est disponible. */
    bool playRecording (const float* data, int numSamples, double sampleRate);
    bool isPlayingRecording() const { return recPlaying.load(); }
    float getRecordingProgress() const;
    void stopRecording() { recStop = true; }

    // --- Pré-écoute de la soundboard : seulement dans le casque (ou la sortie par défaut), JAMAIS vers CABLE ---
    /** Lance le son en pré-écoute, ou l'arrête s'il joue déjà. Renvoie false si aucune sortie n'est disponible. Thread interface. */
    bool togglePreview (const SoundPtr& sound, const SoundOptions& options, float masterGain, bool normalise);
    SoundPlayer preview;

    std::atomic<bool>  enabled       { true };
    std::atomic<bool>  hoverEnabled  { true };
    std::atomic<bool>  hotkeyEnabled { true };
    std::atomic<float> volume        { 0.6f };    // 0 … 1
    /** Garde la sortie ouverte même si les sons d'interface sont coupés (test de voix en cours). */
    std::atomic<bool>  keepOpen      { false };

    /** Où sortent les sons (pour l'affichage dans Réglages), et pourquoi ils sont coupés le cas échéant. */
    juce::String getOutputName() const { return openName; }
    juce::String getProblem() const    { return problem; }

private:
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputs, int numOutputs,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}
    void timerCallback() override { update(); }

    void close();
    bool openDevice (juce::AudioIODeviceType&, const juce::String& name);
    void buildBank (double fs);
    juce::String wantedName (juce::AudioIODeviceType&, juce::String& whyNot);

    std::unique_ptr<juce::AudioIODevice> device;
    juce::String preferred, openName, problem;
    juce::uint32 lastAttempt = 0, retryMs = 2000;
    bool lastFailed = false, cableAllowed = false;
    double rate = 48000.0;

    // Banque de sons (construite avant de démarrer le périphérique, jamais modifiée pendant qu'il tourne)
    std::array<std::vector<float>, (size_t) UiSound::count> bank;

    // Déclenchements (interface -> audio) sans verrou
    struct Trigger { int sound; float gain, rate; };
    juce::AbstractFifo fifo { 64 };
    std::array<Trigger, 64> triggers {};

    struct Voice { int sound = -1; double pos = 0; float rate = 1, gain = 0; juce::uint32 order = 0; };
    std::array<Voice, 12> voices {};
    juce::uint32 voiceCounter = 0;
    juce::uint32 lastHoverMs = 0, lastTickMs = 0;

    // Réécoute du test de voix
    std::vector<float> recBuf;
    std::atomic<int> recLen { 0 }, recPos { 0 };
    std::atomic<bool> recPlaying { false }, recStop { false };

    std::vector<float> mix, prevL, prevR;
    bool previewWanted = false;      // garde la sortie ouverte pendant une pré-écoute
    juce::uint32 previewSinceMs = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UiSoundPlayer)
};

/** Accès global depuis l'interface (réglé par la fenêtre principale). */
namespace uisound
{
void setPlayer (UiSoundPlayer*);
void play (UiSound, float gain = 1.0f, float semitones = 0.0f);
}
