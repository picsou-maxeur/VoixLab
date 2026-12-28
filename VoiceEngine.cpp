#include "VoiceEngine.h"

VoiceEngine::VoiceEngine() : effects (createAllEffects())
{
    for (auto& e : effects)
        obsFlag.push_back (e->isObsFaithful() ? 1 : 0);
}

int VoiceEngine::indexOf (const juce::String& effectId) const
{
    for (size_t i = 0; i < effects.size(); ++i)
        if (effects[i]->getId() == effectId)
            return (int) i;
    return -1;
}

float VoiceEngine::getTailSeconds() const
{
    if (! enabled.load (std::memory_order_relaxed)) return 0.0f;
    const int count = (int) effects.size(), a = selected.load (std::memory_order_relaxed), b = secondary.load (std::memory_order_relaxed);
    return (a >= 0 && a < count ? effects[(size_t) a]->getTailSeconds() : 0.0f)
         + (b >= 0 && b < count && b != a ? effects[(size_t) b]->getTailSeconds() : 0.0f);
}

void VoiceEngine::prepare (double sampleRate, int)
{
    bufA.assign (kChunk, 0.0f);
    bufB.assign (kChunk, 0.0f);
    bufC.assign (kChunk, 0.0f);
    secCurrent = -1;
    secMix = 0.0f;
    secStep = (float) (1.0 / (sampleRate * 0.03));
    for (auto& fx : effects)
        fx->prepare (sampleRate, kChunk);

    current  = juce::jlimit (0, (int) effects.size() - 1, selected.load());
    previous = -1;
    fadeLen  = (int) (sampleRate * 0.04);   // 40 ms de fondu entre deux effets
    preRollLen = (int) (sampleRate * 0.045); // > latence du plus lent des effets (~36 ms)
    preRoll = 0; secWarm = 0;
    enableGain.reset (sampleRate, 0.03);
    enableGain.setCurrentAndTargetValue (enabled.load() ? 1.0f : 0.0f);
    asleep = ! enabled.load();
    waking = 0;
}

void VoiceEngine::forget() noexcept
{
    const int count = (int) effects.size();
    current = juce::jlimit (0, count - 1, selected.load (std::memory_order_relaxed));
    previous = -1;
    preRoll = fadePos = secWarm = waking = 0;
    secCurrent = secondary.load (std::memory_order_relaxed);
    if (secCurrent >= count || secCurrent == current) secCurrent = -1;
    secMix = secCurrent >= 0 ? 1.0f : 0.0f;
    effects[(size_t) current]->forget();
    if (secCurrent >= 0) effects[(size_t) secCurrent]->forget();
    asleep = ! enabled.load (std::memory_order_relaxed);
    enableGain.setCurrentAndTargetValue (asleep ? 0.0f : 1.0f);
}

void VoiceEngine::process (const float* in, float* out, int n)
{
    int done = 0;
    while (done < n)
    {
        const int chunk = std::min (kChunk, n - done);
        processChunk (in + done, out + done, chunk);

        // Auto-guérison : si un effet sortait un jour du NaN / de l'infini, on coupe ce bloc
        // et on remet les effets à zéro au lieu de rester bloqué (un NaN se propage à l'infini).
        bool bad = false;
        for (int s = 0; s < chunk; ++s)
            if (! (std::abs (out[done + s]) <= 1.0e6f)) { bad = true; break; }
        if (bad)
        {
            std::fill (out + done, out + done + chunk, 0.0f);
            for (auto& e : effects) e->reset();
        }
        done += chunk;
    }
}

void VoiceEngine::processChunk (const float* in, float* out, int n)
{
    // Effet coupé : la voix passe telle quelle, sans aucun calcul d'effet
    const bool on = enabled.load (std::memory_order_relaxed);
    if (asleep)
    {
        if (! on) { std::copy (in, in + n, out); return; }
        forget();                                  // réveil : bon effet, mémoires vides
        enableGain.setCurrentAndTargetValue (0.0f);
        waking = preRollLen;
    }

    const int sel = juce::jlimit (0, (int) effects.size() - 1, selected.load (std::memory_order_relaxed));

    if (sel != current && previous < 0)
    {
        previous = current;
        current  = sel;
        fadePos  = 0;
        preRoll  = preRollLen;     // le nouvel effet tourne d'abord « en coulisse » (remplissage de ses tampons)
        effects[(size_t) current]->reset();
    }

    effects[(size_t) current]->process (in, bufA.data(), n);

    if (previous >= 0)
    {
        effects[(size_t) previous]->process (in, bufB.data(), n);
        for (int s = 0; s < n; ++s)
        {
            float t = 0.0f;
            if (preRoll > 0) --preRoll;                      // on entend encore l'ancien effet
            else t = std::min (1.0f, (float) (fadePos++) / (float) fadeLen);
            // fondu à puissance constante (pas de creux au milieu)
            const float a = std::sin (t * 1.5707963f), b = std::cos (t * 1.5707963f);
            bufA[(size_t) s] = bufA[(size_t) s] * a + bufB[(size_t) s] * b;
        }
        if (preRoll <= 0 && fadePos >= fadeLen)
            previous = -1;
    }

    // Effet combiné (en série après le premier), avec fondu quand on le change.
    int secReq = secondary.load (std::memory_order_relaxed);
    if (secReq >= (int) effects.size() || secReq == current || secReq == previous)
        secReq = -1;
    if (secCurrent >= 0 && (secCurrent == current || secCurrent == previous))
    {
        secCurrent = -1;          // ne jamais traiter deux fois la même instance
        secMix = 0.0f;
    }

    if (secCurrent >= 0 || secMix > 0.0f)
    {
        // l'effet combiné « chauffe » aussi avant d'être mélangé
        const float target = (secReq == secCurrent && secCurrent >= 0 && secWarm <= 0) ? 1.0f : 0.0f;
        secWarm = std::max (0, secWarm - n);
        if (secCurrent >= 0)
            effects[(size_t) secCurrent]->process (bufA.data(), bufC.data(), n);
        else
            std::copy (bufA.begin(), bufA.begin() + n, bufC.begin());

        for (int s = 0; s < n; ++s)
        {
            secMix = target > secMix ? std::min (target, secMix + secStep) : std::max (target, secMix - secStep);
            bufA[(size_t) s] = bufA[(size_t) s] * (1.0f - secMix) + bufC[(size_t) s] * secMix;
        }
    }

    if (secReq != secCurrent && secMix <= 0.0f)
    {
        secCurrent = secReq;
        if (secCurrent >= 0)
        {
            effects[(size_t) secCurrent]->reset();
            secWarm = preRollLen;
        }
    }

    enableGain.setTargetValue (on && waking <= 0 ? 1.0f : 0.0f);
    waking = std::max (0, waking - n);
    for (int s = 0; s < n; ++s)
    {
        const float g = enableGain.getNextValue();
        out[s] = in[s] * (1.0f - g) + bufA[(size_t) s] * g;
    }
    asleep = ! on && ! enableGain.isSmoothing();
}
