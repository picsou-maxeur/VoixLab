#pragma once

#include "../JuceIncludes.h"

/**
    Animations légères, basées sur le temps (pas sur le nombre d'images) :

      const float h = anim::follow (*this, "hover", isMouseOver() ? 1.0f : 0.0f, 160);

    renvoie une valeur qui glisse vers la cible et redemande un rafraîchissement tant
    qu'elle bouge. Un seul minuteur pour toute l'appli, qui ne tourne que pendant
    qu'au moins une animation est en cours : au repos, zéro coût processeur.
*/
namespace anim
{
enum class Ease { outCubic, inOutCubic, outBack, linear };

/** « Animations réduites » (Réglages > Apparence) : tout arrive directement à sa valeur finale. */
inline bool reduced = false;

double nowMs();
float ease (float t, Ease e);

/** Valeur animée attachée au composant (sous la clé `key`). La 1re fois, elle vaut directement la cible. */
float follow (juce::Component& c, const juce::Identifier& key, float target, float durationMs = 160.0f,
              Ease e = Ease::outCubic);

/** Force la valeur (sans animation). */
void snap (juce::Component& c, const juce::Identifier& key, float value);

/** Progression 0 → 1 d'une apparition lancée par trigger() (avec un éventuel délai). 1 si jamais lancée. */
float progress (juce::Component& c, const juce::Identifier& key, float durationMs, Ease e = Ease::outCubic);
void trigger (juce::Component& c, const juce::Identifier& key, float delayMs = 0.0f);

/** Redessine ce composant à la prochaine image (~60 i/s). */
void requestFrame (juce::Component& c);

/** Appelle `fn` à chaque image tant qu'elle renvoie true (ex. animer la valeur d'un curseur). */
void every (juce::Component& owner, std::function<bool (float dtMs)> fn);

/** Fondu + petite montée à l'apparition d'une page / d'un panneau. */
void fadeIn (juce::Component& c, float durationMs = 200.0f, float riseDy = 8.0f);
} // namespace anim
