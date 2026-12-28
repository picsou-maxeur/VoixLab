#pragma once

#include "Widgets.h"
#include "../AppContext.h"
#include "../Trial.h"

/**
    Assistant : ton micro, la sortie de l'appel, ton casque, puis un essai privé. S'ouvre tout seul la première
    fois (pratique pour les potes à qui on envoie VoixLab), et depuis Réglages ensuite. Recouvre toute la fenêtre.
*/
class SetupAssistant : public juce::Component, private juce::Timer
{
public:
    explicit SetupAssistant (AppContext&);
    ~SetupAssistant() override;

    void open (int step = 0);
    void close();
    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override {}        // les clics ne passent pas derrière
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum Step { mic = 0, cable, phones, essay, numSteps };
    struct StepButton;
    void timerCallback() override;
    void show (int);
    void fill();
    void say (const juce::String&, juce::Colour);
    bool cableReady() const;

    AppContext& ctx;
    int step = 0, tick = 0;
    bool sawLast = false;
    juce::OwnedArray<StepButton> steps;
    juce::Rectangle<int> side, body, cardA, cardB;

    ListComboBox micBox { T ("micros") }, outBox { T ("sorties") }, phonesBox { T ("sorties") };
    SendMeter meter;
    FlatButton autoGain { T ("Régler mon niveau"), icons::Ui::wand };
    FlatButton guide { T ("Ouvrir le guide VB-CABLE"), icons::Ui::info }, rescan { T ("Actualiser les appareils"), icons::Ui::reset };
    FlatButton beep { T ("Jouer un son dans mon casque"), icons::Ui::headphones };
    FlatButton record { T ("Enregistrer une phrase"), icons::Ui::mic, FlatButton::Look::primary }, replay { T ("Réécouter"), icons::Ui::headphones };
    Tick updates { T ("Me prévenir des nouvelles versions") }, startup { T ("Lancer VoixLab avec Windows") };
    FlatButton back { T ("Retour"), icons::Ui::chevronLeft }, skip { {}, icons::Ui::none, FlatButton::Look::ghost }, next { T ("Suivant"), icons::Ui::chevronRight, FlatButton::Look::primary };
    juce::String message;
    juce::Colour ink;
    GainFinder finder;
    int heard = 0;
    std::unique_ptr<Trial> trial;
    bool played = false;
};

/** « Quoi de neuf » : une fois après une mise à jour, et depuis « À propos ». */
void showWhatsNew();
