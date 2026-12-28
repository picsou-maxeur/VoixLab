#pragma once

#include "audio/AudioEngine.h"
#include "Presets.h"

/**
    Essai privé : une seule phrase, enregistrée hors de l'appel, puis rejouée dans le casque avec différentes voix.

    Tant que l'essai est ouvert, la voix ne part pas dans l'appel (CallGate::trial). Cela ne lève et ne remplace
    aucune autre coupure. Les variantes sont calculées à part, par des moteurs séparés du direct ; elles reçoivent
    toutes exactement le même enregistrement. Rien n'est écrit sur le disque : tout disparaît à la fermeture.
*/
class Trial : private juce::Timer
{
public:
    explicit Trial (AudioEngine&);
    ~Trial() override;

    enum class State { idle, waiting, recording, ready, failed };
    /** Coupe la voix vers l'appel, puis enregistre. Renvoie la raison si c'est impossible. */
    juce::String record (double seconds);
    void finish() { engine.finishCapture(); }
    State getState() const { return state; }
    float getProgress() const { return engine.getCaptureProgress(); }
    juce::String getError() const { return error; }
    bool hasTake() const { return clean != nullptr; }
    double getSeconds() const;

    /** Versions à comparer. 0 = l'original (nettoyé), 1 = A, 2 = B. */
    enum Take { original = 0, a, b, numTakes };
    /** Change la voix d'une version : elle se recalcule en arrière-plan (la dernière demande gagne). */
    void setVoice (Take, const PresetManager::Preset&);
    bool isReady (Take t) const { return takes[t] != nullptr; }
    bool isRendering (Take t) const { return pending[t]; }
    /** Même niveau perçu pour les trois versions : la plus forte ne gagne pas d'office. */
    void setMatched (bool);
    bool isMatched() const { return matched; }

    //--- Écoute, dans le casque seulement
    /** Joue une version. En cours de lecture : change de version au même endroit de la phrase. */
    juce::String play (Take);
    void pause();
    void stop();
    bool isPlaying() const;
    Take getTake() const { return current; }
    void setLoop (bool);
    bool isLooping() const { return loop; }
    /** 0 … 1, ou -1 à l'arrêt. */
    float getPosition() const;
    void seek (float where);
    /** Forme d'onde de l'original. */
    std::vector<float> getWave() const { return takes[original] != nullptr ? takes[original]->wave : std::vector<float>(); }

    std::function<void()> onChange;

    /** Calcule une version (n'importe quel fil). Renvoie autant d'échantillons que l'entrée, alignés avec elle. */
    static std::vector<float> render (const std::vector<float>& in, double rate, const PresetManager::Preset&);
    /** Volume perçu d'une phrase (dB, silences écartés). */
    static float loudness (const std::vector<float>& x, double rate);

private:
    void timerCallback() override;
    void renderNext (Take);
    SoundPtr wrap (const std::vector<float>& x, float gain) const;
    void rebuild (Take);
    void changed() { if (onChange) onChange(); }

    AudioEngine& engine;
    State state = State::idle;
    juce::String error;
    std::shared_ptr<const std::vector<float>> clean;
    std::array<std::vector<float>, numTakes> audio;
    std::array<SoundPtr, numTakes> takes;
    std::array<PresetManager::Preset, numTakes> voices;
    std::array<int, numTakes> generation {};
    std::array<bool, numTakes> pending {};
    double rate = 48000.0;
    bool matched = true, loop = true;
    Take current = original;
    float startAt = 0.0f;
    SoundPlayer::Ticket ticket = 0;
    juce::ThreadPool pool { 1 };
    static constexpr const char* kKey = ":essai";
    JUCE_DECLARE_WEAK_REFERENCEABLE (Trial)
};
