#pragma once

#include <memory>

/**
    Le réseau de neurones de la réduction de bruit : DPDFNet-2, 48 kHz haute résolution (Ceva Inc.,
    licence Apache 2.0, poids dans ThirdParty/dpdfnet).

    Toutes les 10 ms il regarde le spectre du micro et rend :
    - un masque : la part à garder de chacune des 481 fréquences ;
    - sous 4,8 kHz, un petit filtre par fréquence étalé sur 5 trames (« deep filtering »), qui
      reconstruit les harmoniques de la voix au lieu de seulement les baisser.

    Les calculs sont écrits ici, sans bibliothèque externe : VoixLab reste un seul .exe. Ils existent en
    deux versions (SSE2 pour tous les PC, AVX2 pour les PC depuis 2013 environ), choisies au lancement.

    Retard : 30 ms. Le modèle d'origine en demande 50, car les deux dernières trames de son filtre
    attendent chacune leur propre masque. Ici elles prennent le masque le plus récent : mesuré sur
    252 extraits de voix dans le bruit, la qualité est la même (PESQ 3,02 au lieu de 3,03).
*/
class NoiseNet
{
public:
    /** allowAvx2 : à false, garde les calculs de base même si le PC sait faire mieux (tests). */
    explicit NoiseNet (bool allowAvx2 = true);
    ~NoiseNet();

    static constexpr int kHop   = 480;           // une trame : 10 ms à 48 kHz
    static constexpr int kDelay = 3 * kHop;      // la sortie est en retard de 30 ms sur l'entrée

    /** Les poids ont-ils été trouvés ? Sinon process() laisse passer le son (en retard). */
    bool isReady() const noexcept;
    bool usesAvx2() const noexcept;

    /** Oublie tout ce qui a été entendu. Aucune allocation. */
    void reset() noexcept;

    /** kHop échantillons à 48 kHz, entre -1 et 1. Aucune allocation. */
    void process (const float* in, float* out) noexcept;

    struct Impl;
private:
    std::unique_ptr<Impl> impl;
};
