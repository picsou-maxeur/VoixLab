#pragma once

#include "JuceIncludes.h"

/** Ce qui touche à Windows : démarrage avec la session (raccourci dans le dossier « Démarrage »). */
namespace sysint
{
/** Argument du raccourci : VoixLab démarre réduit. */
constexpr const char* kTrayArgument = "--reduit";

bool canStartWithWindows();
bool startsWithWindows();
/** Crée ou retire le raccourci. Renvoie false si Windows a refusé. */
bool setStartsWithWindows (bool);
/** Si VoixLab a changé de dossier, remet le raccourci sur le bon fichier. */
void refreshStartupShortcut();

/** Programme de la fenêtre au premier plan, en minuscules (« jeu.exe ») ; vide si Windows ne le dit pas, kOurselves si
    c'est VoixLab. On ne demande que ce nom : rien n'est lu dans les autres programmes. */
juce::String frontApp();
constexpr const char* kOurselves = "*";
/** Cette fenêtre ne prend jamais la place de l'appli en cours, même quand on clique dedans (mini-fenêtre). */
void neverActivate (void* nativeWindow);
/** Programmes qui ont une fenêtre ouverte, sans VoixLab ni les morceaux de Windows. */
juce::StringArray openApps();
}
