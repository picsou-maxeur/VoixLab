#pragma once

#include "../JuceIncludes.h"
#include <functional>

/**
    Lit le son des fichiers que JUCE ne connaît pas (m4a, mp4, webm, wma, opus…), avec les décodeurs
    de Windows (Media Foundation). Pratique pour la soundboard : une vidéo de meme se dépose telle
    quelle, VoixLab n'en garde que le son.

    Sans Media Foundation (Windows « N », autre système) : simplement non disponible, les formats
    habituels (mp3, wav, ogg, flac) marchent toujours.
*/
namespace mediadecoder
{
/** Extensions en plus, ex. ";*.m4a;*.mp4" (vide si rien de plus n'est lisible ici). */
juce::String extraWildcard();

/** Décode tout le son (1 ou 2 canaux). false + message si c'est impossible. */
bool decode (const juce::File&, juce::AudioBuffer<float>& audio, double& sampleRate, double maxSeconds,
             const std::function<bool()>& shouldStop, juce::String& error);
}
