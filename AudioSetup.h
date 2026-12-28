#pragma once

#include "Settings.h"
#include "audio/AudioEngine.h"

/** Journal technique local : les derniers changements de périphériques et erreurs. Rien n'est envoyé. */
class Journal
{
public:
    explicit Journal (Settings&);
    void add (const juce::String& text);
    const juce::StringArray& getLines() const { return lines; }
    void clear();
    static constexpr int kMaxLines = 200;
private:
    juce::File file;
    juce::StringArray lines;
};

/** Mesure ta voix pendant 5 secondes et propose le gain du micro. */
class GainFinder
{
public:
    void start() { peaks.clear(); endMs = juce::Time::getMillisecondCounterHiRes() + 5000.0; running = true; ok = false; }
    void cancel() { running = false; }
    bool isRunning() const { return running; }
    int secondsLeft() const { return juce::jmax (1, (int) std::ceil ((endMs - juce::Time::getMillisecondCounterHiRes()) / 1000.0)); }
    /** À chaque image : crête du micro et gain en cours. Renvoie true quand la mesure est finie. */
    bool feed (float peak, float gain);
    bool found() const { return ok; }
    float getDb() const { return db; }
private:
    std::vector<float> peaks;
    double endMs = 0;
    bool running = false, ok = false;
    float db = 0.0f;
};

/**
    Choix des périphériques et du mode audio : ouvre, mémorise, revient au dernier réglage qui marchait.
    Les coupures (micro, silence général) ne sont jamais touchées ici : elles vivent dans le moteur.
*/
class AudioSetup
{
public:
    AudioSetup (AudioEngine&, Settings&);

    //--- Au lancement
    /** Ouvre les périphériques enregistrés. Un appareil absent reste choisi, et on l'attend ; ceux par défaut ne servent que si
        rien n'est enregistré, ou quand un autre pilote les nomme autrement. */
    void openSaved (bool otherDriver = false);

    //--- Périphériques
    void setDriver (const juce::String& type);
    void setInput (const juce::String& name);
    void setOutput (const juce::String& name);
    /** evenCable : cette sortie est virtuelle, mais l'utilisateur confirme qu'elle mène à son casque. */
    void setHeadset (const juce::String& name, bool evenCable = false);
    void setMicChannel (int mode);
    /** Le câble virtuel à prendre d'office (voir Cables.h), ou vide s'il n'y en a pas. mixersToo : Voicemeeter compris. */
    juce::String findCable (bool mixersToo = true);
    /** Prend ce câble si la sortie choisie n'en est pas un, ou si elle manque. Ne remplace jamais un câble choisi et présent. */
    void useCable();
    /** « le micro CABLE Output » : ce qu'il faut choisir dans l'appli d'appel. */
    juce::String callMic() const;
    /** Pourquoi ça ne marche pas (vide = tout va bien). */
    juce::String getProblem() const;

    //--- Modes
    enum Mode { performance = 0, balanced, studio, manual };
    Mode getMode() const { return mode; }
    void setMode (Mode);
    /** Taille de tampon choisie à la main (mode « manuel »). 0 = celle du pilote. */
    void setBuffer (int samples);
    /** Tampon que prendrait ce mode avec la sortie ouverte (0 = celui du pilote). */
    int bufferFor (Mode) const;
    static juce::String nameOf (Mode);
    /** Ce que fait le mode, avec les vraies valeurs de ce PC. */
    juce::String describe (Mode) const;

    //--- Stabilité
    /** À appeler de temps en temps : note le réglage qui tourne sans coupure, et prévient s'il y en a trop. */
    void watch();
    std::function<void()> onUnstable;                       // coupures répétées : proposer un mode plus stable
    bool hasStable() const;
    /** Remet le dernier réglage qui a tourné sans coupure. */
    bool restoreStable();

    /** Le périphérique ou le mode a changé. */
    std::function<void()> onChanged;
    /** Applique l'écoute au casque (réglée par la fenêtre principale). */
    std::function<void()> applyMonitor;

    Journal journal;

private:
    void open (const juce::String& in, const juce::String& out, int buffer);
    juce::String snapshot() const;
    AudioEngine& engine;
    Settings& settings;
    Mode mode = balanced;
    juce::String lastProblem, stableCandidate;
    juce::uint32 stableSince = 0, cutsSince = 0;
    int cutsSeen = 0, cutsAtStart = 0;
    bool told = false;
};
