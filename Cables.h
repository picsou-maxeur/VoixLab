#pragma once

#include "JuceIncludes.h"

class Settings;

/**
    Câbles virtuels : la sortie de VoixLab qui devient le micro de l'appel (VB-CABLE et ses variantes, Voicemeeter, Virtual
    Audio Cable, Voicemod…). Les plus répandus sont reconnus à leur nom. Pour les autres, l'utilisateur dit une fois « c'est
    mon câble », et c'est retenu.

    Tout se passe sur le fil de l'interface.
*/
namespace cables
{
/** Relit les câbles désignés par l'utilisateur (« audio.cables »). */
void load (const Settings&);
void trust (Settings&, const juce::String& output);
void distrust (Settings&, const juce::String& output);

/** Reconnu à son nom. */
bool isKnown (const juce::String& device);
/** Reconnu, ou désigné par l'utilisateur. */
bool isCable (const juce::String& device);
/** Une table de mixage virtuelle (Voicemeeter) : une de ses entrées peut aussi mener au casque. */
bool isMixer (const juce::String& device);

/** Celui à prendre quand rien n'est choisi, du plus simple au plus particulier. Vide s'il n'y en a pas, ou s'il appartient à
    une autre appli (Voicemod, Steam) : c'est alors à l'utilisateur de le prendre dans la liste. */
juce::String best (const juce::StringArray& outputs, bool mixersToo);

/** Le micro à choisir dans l'appli d'appel quand VoixLab sort dans `output` : « CABLE Output ». Nom court quand il suffit à
    le retrouver. Vide si on ne sait pas. */
juce::String micFor (const juce::String& output, const juce::StringArray& inputs);
/** Ce micro est l'autre bout du câble où sort VoixLab : il s'écouterait lui-même. */
bool isOtherEnd (const juce::String& mic, const juce::String& output, const juce::StringArray& inputs);
/** « le micro CABLE Output », ou « le micro qui va avec ton câble ». */
juce::String micText (const juce::String& output, const juce::StringArray& inputs);
/** Ce qu'il faut faire en plus dans l'autre logiciel (Voicemeeter : allumer B1), ou vide. */
juce::String extraStep (const juce::String& output);

/** Sans la parenthèse du pilote : « CABLE Input (VB-Audio Virtual Cable) » devient « CABLE Input ». */
juce::String shortName (const juce::String& device);
/** Nom court, sauf s'il ne dit rien (« Haut-parleurs », « Ligne ») : alors le nom entier. */
juce::String friendly (const juce::String& device);
}
