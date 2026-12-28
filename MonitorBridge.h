#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include <algorithm>

/**
    Pont entre deux périphériques audio qui tournent chacun à leur rythme (deux horloges
    différentes : micro USB et câble virtuel, ou sortie câble et casque).

    Un thread écrit (push), un autre lit (pull). Tampon circulaire (un producteur, un
    consommateur) avec rééchantillonnage cubique et correction douce de la dérive d'horloge :
    pas de trou ni de paquet perdu, même si les deux cartes n'ont ni la même fréquence ni
    exactement la même vitesse.

    Utilisé deux fois :
      - VoiceBridge   (mono)   : micro -> moteur (sortie CABLE)
      - MonitorBridge (stéréo) : moteur -> casque (M'écouter)
*/
template <int NumCh>
class DriftBridge
{
public:
    DriftBridge() { for (auto& b : buf) b.assign ((size_t) kCapacity, 0.0f); }

    void setSourceRate (double r) noexcept   { sourceRate.store (r); }
    void setSourceBlock (int b) noexcept     { sourceBlock.store (b); }
    /** Réserve supplémentaire (ms) pour absorber un retard ponctuel du fil qui écrit. */
    void setExtraMarginMs (double ms) noexcept { extraMarginMs.store (ms); }
    /** Réserve de base = (bloc source + bloc destination) × factor + constant (échantillons). */
    void setTargetShape (double factor, double constant) noexcept { targetFactor.store (factor); targetConstant.store (constant); }
    /** Réserve qui s'adapte à la machine : elle démarre à minMs, grossit de stepMs à chaque coupure
        (PC qui a des « hoquets »), jusqu'à maxMs, puis redescend doucement (1 ms par minute sans coupure).
        minMs < 0 : désactivé. */
    void setAdaptiveMargin (double minMs, double stepMs, double maxMs) noexcept
    {
        adaptMin.store (minMs); adaptStep.store (stepMs); adaptMax.store (maxMs);
    }
    double getSourceRate() const noexcept    { return sourceRate.load(); }

    /** Thread qui écrit. */
    void pushChannels (const float* const* ch, int n) noexcept
    {
        int64_t w = writeCount.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i, ++w)
        {
            const size_t idx = (size_t) (w & kMask);
            for (int c = 0; c < NumCh; ++c)
                buf[(size_t) c][idx] = ch[c][i];
        }
        writeCount.store (w, std::memory_order_release);
    }

    /** Thread qui écrit : tout ce qui a été écrit jusqu'ici ne sera plus jamais lu (silence à la place). */
    void cut() noexcept { cutAt.store (writeCount.load (std::memory_order_relaxed), std::memory_order_release); }

    /** Thread qui lit. Remplit out avec du silence s'il n'y a pas assez de données.
        Renvoie false si ce bloc est du silence de remplissage (pas encore de données / coupure). */
    bool pullChannels (float* const* out, int n, double destRate, int destBlock) noexcept
    {
        const int64_t w = writeCount.load (std::memory_order_acquire);
        const double baseRatio = sourceRate.load() / std::max (1.0, destRate);
        // Réserve : de quoi absorber les deux rythmes de blocs (+25 %), réglée par balayage :
        // aucune coupure de 44,1 à 48 kHz, blocs de 64 à 2048, dérive d'horloge jusqu'à ±1 %.
        // réserve adaptative (en ms) : redescend de 1 ms par minute sans coupure
        const double aMin = adaptMin.load();
        if (aMin >= 0)
        {
            if (adaptMs < aMin) adaptMs = aMin;
            calmSamples += (double) n;
            if (calmSamples > 60.0 * std::max (1.0, destRate)) { calmSamples = 0; adaptMs = std::max (aMin, adaptMs - 1.0); }
        }
        else adaptMs = 0;

        const double target = ((double) sourceBlock.load() + (double) destBlock * baseRatio) * targetFactor.load() + targetConstant.load()
                            + (extraMarginMs.load() + adaptMs) * 0.001 * sourceRate.load();
        lastTarget.store (target / std::max (1.0e-6, baseRatio), std::memory_order_relaxed);

        double available = (double) w - readPos;

        // Trop de retard accumulé (ou premier démarrage) : on se recale.
        if (available > (double) kCapacity * 0.5 || available < 0)
        {
            readPos = (double) w - target;
            available = target;
            fill = target;
            primed = true;
            resyncs.store (resyncs.load (std::memory_order_relaxed) + 1, std::memory_order_relaxed);
        }

        if (! primed)
        {
            if (available >= target) { primed = true; if (fill <= 0) fill = available; }
            else { silence (out, n); return false; }
        }

        // Correction de dérive (régulateur PI sur le remplissage moyen du tampon) : rattrape aussi
        // une dérive permanente entre deux cartes son (jusqu'à ±1 %), sans variation audible.
        fill += (available - fill) * 0.02;
        const double err = (fill - target) / target;
        integ = std::clamp (integ + err * 0.00003, -0.01, 0.01);
        const double ratio = baseRatio * (1.0 + std::clamp (err * 0.03 + integ, -0.012, 0.012));

        if (available < (double) n * ratio + 4.0)
        {
            primed = false;                 // sous-alimentation : on attend de remplir
            underruns.store (underruns.load (std::memory_order_relaxed) + 1, std::memory_order_relaxed);
            if (aMin >= 0) { adaptMs = std::min (adaptMax.load(), adaptMs + adaptStep.load()); calmSamples = 0; }
            silence (out, n);
            return false;
        }

        // Interpolation cubique (Hermite 4 points) : plus propre que la linéaire quand les
        // deux cartes n'ont pas la même fréquence (44,1 / 48 kHz).
        const int64_t cut = cutAt.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
        {
            const int64_t i0 = (int64_t) std::floor (readPos);
            const float t = (float) (readPos - (double) i0);
            for (int c = 0; c < NumCh; ++c)
                // avant une coupure : le dernier échantillon déjà joué s'éteint en 2 ms (pas de clic), puis rien
                out[c][i] = last[(size_t) c] = i0 - 1 >= cut ? hermite (buf[(size_t) c].data(), i0, t) : last[(size_t) c] * 0.93f;
            readPos += ratio;
        }
        return true;
    }

    double getFillForTests() const noexcept { return fill; }
    double getAdaptiveMarginMsForTests() const noexcept { return adaptMs; }
    /** Retard moyen ajouté par le pont, en échantillons de la sortie (valeur visée). Tous les fils. */
    double getTargetLatency() const noexcept { return lastTarget.load (std::memory_order_relaxed); }
    /** Coupures (plus rien à lire) et recalages depuis le lancement. Tous les fils. */
    int getUnderruns() const noexcept { return underruns.load (std::memory_order_relaxed); }
    int getResyncs() const noexcept   { return resyncs.load (std::memory_order_relaxed); }
    void resetReader() noexcept { primed = false; readPos = (double) writeCount.load(); fill = 0; integ = 0; calmSamples = 0; }

private:
    static float hermite (const float* b, int64_t i0, float t) noexcept
    {
        const float xm1 = b[(size_t) ((i0 - 1) & kMask)], x0 = b[(size_t) (i0 & kMask)];
        const float x1 = b[(size_t) ((i0 + 1) & kMask)], x2 = b[(size_t) ((i0 + 2) & kMask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    void silence (float* const* out, int n) noexcept
    {
        for (int c = 0; c < NumCh; ++c)
        {
            std::fill (out[c], out[c] + n, 0.0f);
            last[(size_t) c] = 0.0f;
        }
    }

    static constexpr int64_t kCapacity = 1 << 15;
    static constexpr int64_t kMask = kCapacity - 1;

    std::array<std::vector<float>, (size_t) NumCh> buf;
    std::atomic<int64_t> writeCount { 0 }, cutAt { std::numeric_limits<int64_t>::min() };
    std::atomic<double> sourceRate { 48000.0 };
    std::atomic<int> sourceBlock { 512 };
    std::atomic<double> extraMarginMs { 0.0 }, targetFactor { 1.25 }, targetConstant { 64.0 };
    std::atomic<double> adaptMin { -1.0 }, adaptStep { 5.0 }, adaptMax { 25.0 };

    // État du lecteur (thread qui lit uniquement)
    double readPos = 0.0;
    bool primed = false;
    double fill = 0, integ = 0, adaptMs = 0, calmSamples = 0;
    std::atomic<double> lastTarget { 0.0 };                    // (lu par l'interface : délai estimé)
    std::atomic<int> underruns { 0 }, resyncs { 0 };           // (écrits par ce fil seulement)
    std::array<float, (size_t) NumCh> last {};
};

/** Moteur -> casque (stéréo). */
class MonitorBridge : public DriftBridge<2>
{
public:
    void push (const float* l, const float* r, int n) noexcept
    {
        const float* ch[2] = { l, r };
        pushChannels (ch, n);
    }
    void pull (float* outL, float* outR, int n, double destRate, int destBlock) noexcept
    {
        float* ch[2] = { outL, outR };
        pullChannels (ch, n, destRate, destBlock);
    }
};

/** Micro -> moteur (mono). */
class VoiceBridge : public DriftBridge<1>
{
public:
    void push (const float* x, int n) noexcept
    {
        const float* ch[1] = { x };
        pushChannels (ch, n);
    }
    bool pull (float* out, int n, double destRate, int destBlock) noexcept
    {
        float* ch[1] = { out };
        return pullChannels (ch, n, destRate, destBlock);
    }
};
