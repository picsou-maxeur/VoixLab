#pragma once

#include "NoiseNet.h"
#include "Resampler.h"
#include <atomic>
#include <vector>

/**
    Réduction de bruit du micro, AVANT les effets (ventilateur, clavier, rue, souffle…).

    Pourquoi dans VoixLab : la suppression de bruit de Discord (Krisp) prend les voix transformées
    pour du bruit et les abîme, il faut donc la couper. Ici le bruit est retiré de ta vraie voix,
    puis l'effet s'applique sur une voix propre.

    Moteur : NoiseNet (réseau de neurones DPDFNet-2). Il travaille à 48 kHz par trames de 10 ms ; un
    micro dans une autre fréquence est converti à l'aller et au retour. Environ 10 % d'un cœur.
    Coupée, elle ne coûte rien et ne touche pas au son (copie bit à bit, aucun retard).
*/
class NoiseReducer
{
public:
    void prepare (double sampleRate, int blockSize, int maxBlock);
    /** En place. */
    void process (float* x, int n) noexcept;
    /** Coupure du micro : oublie tout ce qui a été entendu, comme si le micro avait toujours été silencieux. */
    void forget() noexcept;

    std::atomic<bool>  enabled  { false };
    /** 0 = douce (le bruit baisse de 12 dB) … 1 = totale. */
    std::atomic<float> strength { 1.0f };

    /** Retard ajouté quand elle est active, en ms. */
    double latencyMs() const noexcept;

private:
    void restart() noexcept;
    void runFrame() noexcept;

    static constexpr int kFrame = NoiseNet::kHop;          // 10 ms à 48 kHz
    static constexpr int kModelDelay = NoiseNet::kDelay;   // 30 ms

    NoiseNet net;
    double rate = 48000.0;
    bool convert = false;                       // micro pas à 48 kHz

    vdsp::StreamResampler up, down;
    std::vector<float> at48, back;              // tampons de conversion
    std::vector<float> frameIn, frameOut;       // trame en cours
    int frameFill = 0;

    // Voix d'origine retardée comme la sortie du modèle, pour laisser un peu de bruit si « douce »
    std::vector<float> dryDelay;
    int dryPos = 0;

    std::vector<float> fifo;                    // sortie prête (fréquence du micro)
    int fifoRead = 0, fifoCount = 0, prime = 0;
    void push (const float* x, int n) noexcept;

    std::vector<float> wet;
    float mix = 0.0f, mixStep = 0.001f;         // 0 = direct, 1 = traité
    int warmup = 0;                             // échantillons à produire avant de commencer le fondu
    bool running = false;
    float keep = 0.0f;                          // part de bruit laissée (lissée)
};
