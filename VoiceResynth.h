#pragma once

#include "FFT.h"
#include "DSP.h"
#include <vector>
#include <complex>

namespace vdsp
{
/**
    Moteur « analyse / resynthèse » de la voix (v1.9).

    Au lieu de découper et recoller des morceaux de ta voix (ce qui donne ce son « dédoublé /
    robot » dès qu'on change la hauteur), on la DÉCOMPOSE toutes les 5 ms en trois choses :

      - la HAUTEUR   : la fréquence de vibration de tes cordes vocales (F0) ;
      - le TIMBRE    : l'enveloppe du spectre, la « forme » de ta voix (gorge, bouche, nez) ;
      - le SOUFFLE   : la part de bruit (air) dans chaque bande de fréquences.

    Puis on REFABRIQUE la voix : une impulsion par période (à la hauteur voulue), colorée par le
    timbre (voulu), plus du bruit coloré pour le souffle. Chaque partie se règle séparément :
    changer la hauteur ne déforme plus le timbre, élargir le timbre ne change pas la note,
    rendre la voix chuchotée = tout passer en souffle, autotune = corriger la hauteur seule…

    Méthode inspirée du vocodeur WORLD (Morise et al.) : enveloppe « CheapTrick » (fenêtre de
    3 périodes, lissage spectral + liftrage cepstral), hauteur par YIN (à ~12 kHz), souffle
    estimé par la cohérence du signal d'une période à la suivante (bande par bande),
    synthèse impulsion par impulsion en phase minimale + bruit filtré.

    Latence : ~27 ms à 48 kHz (il faut « voir » 1,5 période de la voix la plus grave).
    Temps réel, aucune allocation pendant process().
*/
class VoiceResynth
{
public:
    static constexpr int kMaxVoices = 8;
    static constexpr int kBands = 8;

    /** Une voix resynthétisée (plusieurs = chœur / clones). */
    struct Voice
    {
        float pitchRatio = 1.0f;     // hauteur × ratio
        float formantRatio = 1.0f;   // > 1 : timbre plus « petit » (aigu), < 1 : plus « gros »
        float gain = 1.0f;
        float delayMs = 0.0f;        // retard propre à cette voix (clones « décalés »), ≤ maxDelayMs
    };

    /** Transforme la hauteur détectée (Hz) image par image : autotune, robot, vibrato…
        Renvoie la nouvelle hauteur (Hz). voicing : 0 (bruit) … 1 (voix bien timbrée).
        timeSec : instant de l'image (secondes, croissant) — pour les oscillations (tremblement…). */
    struct PitchMapper
    {
        virtual ~PitchMapper() = default;
        virtual float map (float f0Hz, float voicing, double timeSec) noexcept = 0;
    };

    /** maxVoices : nombre de voix au plus ; maxDelayMs : retard max d'une voix (clones). */
    void prepare (double sampleRate, int maxVoices = 1, float maxDelayMs = 0.0f);
    void reset();
    /** Retard du moteur (échantillons) : la sortie correspond à l'entrée d'il y a getLatency(). */
    int getLatency() const noexcept { return delay; }
    /** Avance de l'analyse : la dernière image analysée est centrée getLookahead() échantillons avant l'entrée la plus récente. */
    int getLookahead() const noexcept { return look; }

    // --- réglages (à appeler depuis le fil audio, avant process) ---
    void setVoices (const Voice* v, int n) noexcept;
    void setPitchMapper (PitchMapper* m) noexcept { mapper = m; }
    /** 0 = souffle d'origine, 1 = tout en souffle (chuchotement), entre les deux : voix voilée. */
    void setBreath (float b) noexcept { breath = clamp01 (b); }
    /** Volume du bruit (souffle) à part : 1 = d'origine. */
    void setNoiseGain (float g) noexcept { noiseGain = g; }
    /** Voix « éraillée » : petites irrégularités d'une période à l'autre (durée et force des
        impulsions), comme une voix âgée ou enrouée. 0 = voix nette, 1 = très rauque. */
    void setRoughness (float r) noexcept { rough = clamp01 (r); }
    /** Hauteur fixe (Hz) pour la voix « robot » : > 0 remplace la hauteur détectée (voix monotone). */
    void setFixedPitch (float hz) noexcept { fixedPitch = hz; }
    /** Consonnes (s, ch, t…) : 0 = refaites par le moteur, 1 = voix d'origine (plus nettes), entre les deux : mélange. */
    void setDryUnvoiced (float amount) noexcept { dryUnvoiced = clamp01 (amount); }
    /** Consonnes nettes (v2.7) : au-dessus de 1 kHz, les s, ch, t, f… gardent leur vrai son et leur attaque, déplacés
        avec le timbre, au lieu d'être refaits avec du bruit. 0 = comme avant (au bit près), 1 = nettes. */
    void setCrispConsonants (float amount) noexcept { crisp = clamp01 (amount); }

    void process (const float* in, float* out, int n) noexcept;      // n quelconque (découpé en interne)

    // --- infos (tests / interface) ---
    float getLastF0() const noexcept { return lastF0; }
    float getLastVoicing() const noexcept { return lastVoicing; }
    /** Tests : refait l'estimation de hauteur d'une image et renvoie la courbe CMNDF. */
    float debugF0 (int64_t frameIndex, float& voicing, std::vector<float>& cmndf) noexcept
    {
        const float f = estimateF0 (frameIndex * hop, voicing);
        cmndf = yinD;
        return f;
    }
    /** Part de bruit par bande de la dernière image analysée (tests). */
    void getLastAp (float* out) const noexcept { for (int b = 0; b < kBands; ++b) out[b] = lastAp[b]; }

private:
    using cf = std::complex<float>;

    struct Frame
    {
        int64_t index = -1;          // n° de l'image (centre = index * hop)
        float f0 = 0.0f;             // Hz, 0 = non voisé
        float voicing = 0.0f;
        std::vector<float> logEnv;   // ln(puissance), bins 0 … N/2
        float ap[kBands] {};         // part de bruit par bande (0 = pur, 1 = bruit)
        // préparé pour la synthèse (une fois)
        bool synthReady = false;
        float mappedF0 = 0.0f;
        std::vector<std::vector<cf>> periodic;  // spectre de l'impulsion (phase minimale), par voix
        std::vector<float> noiseMag;            // amplitude du bruit (bins de la FFT du bruit)
    };

    static constexpr int kMaxChunk = 128;
    void processChunk (const float* in, float* out, int n) noexcept;
    void analyseFrame (Frame& fr, int64_t index) noexcept;
    float estimateF0 (int64_t centre, float& voicing) noexcept;
    void computeEnvelope (int64_t centre, float f0, std::vector<float>& logEnv) noexcept;
    void computeAperiodicity (int64_t centre, float& f0, float* ap) noexcept;
    void prepareSynth (Frame& fr) noexcept;
    void minimumPhase (const float* logAmp, cf* outSpec) noexcept;
    Frame& frameAt (int64_t index) noexcept { return frames[(size_t) (index & frameMask)]; }
    void emitPulse (double t, double ta, int voice, float gain) noexcept;
    void emitNoise (int64_t hopIndex) noexcept;
    void addCrispConsonants (const Frame&, int64_t hopIndex) noexcept;
    float inputAt (int64_t i) const noexcept { return inRing[(size_t) (i & inMask)]; }
    float apAtBin (const float* ap, float binHz) const noexcept;

    static float clamp01 (float x) noexcept { return x < 0 ? 0 : (x > 1 ? 1 : x); }

    // constantes (fixées par prepare)
    double fs = 48000.0;
    int hop = 240, N = 2048, half = 1025, look = 1000, delay = 1300, preRing = 32;
    float f0Floor = 72.0f, f0Ceil = 900.0f;
    float bandEdges[kBands + 1] {};

    // entrée
    std::vector<float> inRing;
    int64_t inMask = 0, inCount = 0;

    // hauteur (signal décimé)
    int dec = 4;
    double fsd = 12000.0;
    Biquad decA, decB;
    int decPhase = 0;
    std::vector<float> decRing;
    int64_t decMask = 0, decCount = 0;
    int tauMin = 13, tauMax = 167, yinW = 167, yinN = 1024;
    RealFFT yinFft;
    std::vector<float> yinBuf, yinBuf2, yinD, yinCum;
    std::vector<cf> yinSpecA, yinSpecB;
    float prevF0 = 0.0f, lastFade = 0.0f;

    // analyse spectrale
    RealFFT fft;
    std::vector<float> win, tmp, tmp2, cum;
    std::vector<cf> spec, spec2;

    // images (anneau ; plus grand si des voix sont retardées)
    std::vector<Frame> frames;
    int64_t frameMask = 7;
    int maxVoicesPrepared = 1;
    int64_t analysed = -1;     // dernière image analysée

    // synthèse
    Voice voices[kMaxVoices];
    int numVoices = 1;
    PitchMapper* mapper = nullptr;
    float breath = 0.0f, noiseGain = 1.0f, fixedPitch = 0.0f, dryUnvoiced = 0.0f, rough = 0.0f, crisp = 0.0f;
    double nextPulse[kMaxVoices] {};
    std::vector<float> perOla, noiseOla, grain;
    int64_t olaMask = 0;
    int64_t outCount = 0;        // échantillons rendus (temps de synthèse = outCount - delay)
    int64_t synthStart = 0;      // début du bloc en cours (on n'écrit jamais avant : déjà sorti)
    int64_t nextNoiseHop = 0;
    std::vector<cf> pulseSpec;
    std::vector<float> noiseWin;
    int Nn = 1024, halfN = 513;
    RealFFT noiseFft;
    std::vector<cf> noiseSpec, crispSpec;
    std::vector<float> crispCross;          // part du vrai son selon la fréquence (0 sous 800 Hz, 1 au-dessus de 1600 Hz)
    std::vector<float> noiseBuf, crispBuf;
    float prevAp[kBands] {};
public:
    float apGamma = 1.0f;     // > 1 : moins de souffle dans les voyelles
private:
    int unvoicedRun = 0;
    Random rng { 0x5EED1234u };
    std::vector<float> warpTmp, warpTmp2;
    std::vector<cf> warpSpec;
    float lastF0 = 0.0f, lastVoicing = 0.0f, lastAp[kBands] {};
    // instants des impulsions de la voix 0 (pour moduler le souffle au rythme de la voix, comme le vrai)
    static constexpr int kPulseHist = 64;
    double pulseHist[kPulseHist] {};
    int64_t pulseWrite = 0, pulseRead = 0;
};
} // namespace vdsp
