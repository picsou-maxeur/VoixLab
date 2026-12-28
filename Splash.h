#pragma once

#include "../JuceIncludes.h"

/**
    Écran de chargement + journal du démarrage.

    Le démarrage (recherche des cartes son, ouverture du micro et de CABLE…) bloque le fil de
    l'interface : sans retour visuel, on ne savait pas si l'appli se lançait. La fenêtre de
    chargement s'affiche tout de suite, et chaque étape la redessine immédiatement avec son nom.
    Les durées de chaque étape sont écrites dans « demarrage.txt » (dossier des réglages) :
    si un jour ça rame, on sait quelle étape est en cause.
*/
namespace startup
{
    /** Démarre le chronométrage ; reporter (optionnel) reçoit chaque étape. */
    void begin (std::function<void (const juce::String& stage, float fraction)> reporter);
    /** Nouvelle étape (fraction 0…1 de la barre). Sans effet hors démarrage. */
    void report (const juce::String& stage, float fraction);
    bool isRunning();
    /** Fin : écrit le journal et oublie le reporter. */
    void finish();
}

class SplashWindow : public juce::Component, private juce::Timer
{
public:
    /** onDesktop = false : simple composant (aperçus / tests). */
    explicit SplashWindow (const juce::String& version, bool onDesktop = true);
    ~SplashWindow() override;

    /** Change le texte et la barre ; paintNow : redessine tout de suite (même si le fil est occupé). */
    void setStage (const juce::String& stage, float fraction, bool paintNow);
    /** Disparaît en fondu puis appelle whenGone (où l'on peut détruire la fenêtre). */
    void dismiss (std::function<void()> whenGone);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    juce::String version, stage;
    float target = 0.0f, shown = 0.0f, phase = 0.0f, alpha = 1.0f;
    double startMs = 0;
    bool fading = false;
    std::function<void()> onGone;
};
