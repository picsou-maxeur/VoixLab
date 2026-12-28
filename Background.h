#pragma once

#include "JuceIncludes.h"
#include <atomic>
#include <functional>

/**
    Petits travaux hors du fil de l'interface : import, pack, sauvegarde.

    À la fermeture, on les attend au lieu de les laisser finir dans une appli à moitié démontée. Les plus longs
    regardent « closing » pour s'arrêter proprement, sans laisser de fichier à moitié écrit.
*/
namespace background
{
inline std::atomic<int> running { 0 };
inline std::atomic<bool> closing { false };

inline void run (std::function<void()> work)
{
    ++running;
    if (! juce::Thread::launch ([work = std::move (work)]() mutable { work(); work = nullptr; --running; })) --running;
}

inline void finish (int milliseconds)
{
    closing = true;
    for (; running > 0 && milliseconds > 0; milliseconds -= 10) juce::Thread::sleep (10);
    closing = false;
}
}
