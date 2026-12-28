#pragma once

#include "Effects.h"

/**
    Gère la liste des effets, l'effet sélectionné (avec fondu enchaîné quand on change)
    et l'activation / désactivation globale (avec fondu, sans clic).
*/
class VoiceEngine
{
public:
    VoiceEngine();

    int getNumEffects() const noexcept                    { return (int) effects.size(); }
    Effect& getEffect (int i)                             { return *effects[(size_t) i]; }
    const Effect& getEffect (int i) const                 { return *effects[(size_t) i]; }
    int indexOf (const juce::String& effectId) const;

    std::atomic<int>  selected  { 0 };
    std::atomic<bool> enabled   { true };
    /** Deuxième effet appliqué après le premier (-1 = aucun). */
    std::atomic<int>  secondary { -1 };

    // --- thread audio ---
    void prepare (double sampleRate, int maxBlockSize);
    void process (const float* in, float* out, int numSamples);
    /** Coupure du micro : vide tout ce que les effets ont en mémoire et se place directement sur l'état
        demandé (aucun fondu en cours, donc jamais de voix brute à la reprise). */
    void forget() noexcept;
    /** L'effet entendu en ce moment est une recréation OBS : sortie écrêtée « comme OBS » (thread audio). */
    bool isObsOutput() const noexcept { return obsFlag[(size_t) current] != 0 && enabled.load (std::memory_order_relaxed); }

    /** Retard volontaire de l'effet en cours, en secondes (0 pour presque tous). Tous les fils. */
    float getTailSeconds() const;

private:
    void processChunk (const float* in, float* out, int n);

    std::vector<std::unique_ptr<Effect>> effects;
    std::vector<char> obsFlag;
    int current = 0, previous = -1;
    int fadePos = 0, fadeLen = 1024, preRoll = 0, preRollLen = 2160, secWarm = 0;
    std::vector<float> bufA, bufB, bufC;
    int secCurrent = -1;
    float secMix = 0.0f, secStep = 0.001f;
    juce::SmoothedValue<float> enableGain;
    bool asleep = false;       // effet coupé et fondu terminé : plus aucun calcul
    int waking = 0;            // l'effet qu'on réactive tourne d'abord « en coulisse »
    static constexpr int kChunk = 2048;
};
