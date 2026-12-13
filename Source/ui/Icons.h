#pragma once

#include "../JuceIncludes.h"

/**
    Icônes vectorielles maison (aucun fichier, aucune police d'icônes) dessinées dans un carré
    de 24 × 24 : elles restent nettes à toutes les tailles et prennent la couleur voulue.
*/
namespace icons
{
enum class Ui
{
    search, star, starFilled, dice, play, stop, mic, headphones, gear, keyboard, grid, wand,
    reset, folder, refresh, loop, check, close, speaker, record, sparkle, chevronDown,
    save, plus, more, trash, edit, upload, download, chevronUp, power
};

/** Icône d'un effet de voix (selon son identifiant). */
const juce::Path& forEffect (const juce::String& effectId);
const juce::Path& get (Ui);

/** Dessine une icône « au trait » centrée dans `area` (épaisseur exprimée dans l'unité 24 px). */
void draw (juce::Graphics&, const juce::Path&, juce::Rectangle<float> area, juce::Colour, float stroke = 1.8f);
/** Variante pleine (pour étoile pleine, lecture, stop…). */
void fill (juce::Graphics&, const juce::Path&, juce::Rectangle<float> area, juce::Colour);

/** Tuile arrondie colorée (dégradé) avec l'icône blanche d'un effet. */
void drawEffectTile (juce::Graphics&, const juce::String& effectId, juce::Rectangle<float> area,
                     juce::Colour colour, float glow = 0.0f, bool dim = false);
/** Pareil avec une image perso (voix enregistrée) à la place de l'icône. */
void drawImageTile (juce::Graphics&, const juce::Image&, juce::Rectangle<float> area,
                    juce::Colour colour, float glow = 0.0f, bool dim = false);
}
