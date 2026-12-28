#pragma once

#include "../JuceIncludes.h"

/**
    Icônes vectorielles maison (aucun fichier, aucune police d'icônes) dessinées dans un carré
    de 24 × 24 : elles restent nettes à toutes les tailles et prennent la couleur voulue.
*/
namespace icons
{
/** Commandes de l'interface. Chaque commande a un seul dessin, le même partout. */
enum class Ui
{
    none,
    search, star, starFilled, play, stop, pause, forward, back, mic, micOff, mute, headphones, speaker, gear, keyboard, grid, wand,
    reset, refresh, loop, shuffle, list, history, clock, timer, folder, folderPlus, check, close, record, sparkle,
    chevronDown, chevronUp, chevronRight, chevronLeft, save, addVoice, compare, plus, more, trash, edit, upload, download, copy, drag,
    power, noise, trend, sliders, level, arrowRight, arrowLeft, external, window, screen, pop, compact, expand, game, info, warning,
    lock, eye, archive, palette, chain, pin, cloud, light, empty, multi
};

/** Icône d'un effet de voix (selon son identifiant). */
const juce::Path& forEffect (const juce::String& effectId);
const juce::Path& get (Ui);

/** Dessine une icône « au trait » centrée dans `area` (épaisseur exprimée dans l'unité 24 px). */
void draw (juce::Graphics&, const juce::Path&, juce::Rectangle<float> area, juce::Colour, float stroke = 1.8f);
/** Variante pleine (pour étoile pleine, lecture, stop…). */
void fill (juce::Graphics&, const juce::Path&, juce::Rectangle<float> area, juce::Colour);
/** Dessine une commande dans `area` (au trait ou pleine, selon le pictogramme). */
void draw (juce::Graphics&, Ui, juce::Rectangle<float> area, juce::Colour);

/** Tuile arrondie colorée (dégradé) avec l'icône blanche d'un effet. */
void drawEffectTile (juce::Graphics&, const juce::String& effectId, juce::Rectangle<float> area,
                     juce::Colour colour, float glow = 0.0f, bool dim = false);
/** Pareil avec une image perso (voix enregistrée) à la place de l'icône. */
void drawImageTile (juce::Graphics&, const juce::Image&, juce::Rectangle<float> area,
                    juce::Colour colour, float glow = 0.0f, bool dim = false);
}
