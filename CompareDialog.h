#pragma once

#include "Shell.h"
#include "../Trial.h"

/**
    « Comparer des voix » : une seule phrase, enregistrée hors de l'appel, écoutée au casque avec deux voix au choix.
    Rien ne change en direct tant que tu n'as pas cliqué sur « Appliquer ».
*/
class CompareDialog : public Dialog, private juce::Timer
{
public:
    explicit CompareDialog (AppContext&);
    ~CompareDialog() override;
    static void open (AppContext&);
    bool keyPressed (const juce::KeyPress&) override;

protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    /** Un côté : la voix choisie, son premier curseur, et l'accès à tous les autres. */
    struct Side
    {
        ListComboBox box { T ("voix") };
        std::unique_ptr<ParamSlider> first;
        FlatButton all { {}, icons::Ui::none, FlatButton::Look::link };
        FlatButton apply;
        PresetManager::Preset voice;
        double changedAt = 0;
    };
    class AllSettings;
    static constexpr double kSeconds = 5.0;
    static Trial::Take takeOf (int side) { return side == 0 ? Trial::a : Trial::b; }

    void timerCallback() override;
    void fillBox (int side);
    void choose (int side, int id);
    void rebuildSlider (int side);
    void voiceEdited (int side);
    void listenTo (Trial::Take);
    void apply (int side);
    void startNaming (bool);
    void refresh();
    juce::Colour colourOf (int side) const;
    int effectOf (int side) const { return ctx.engine.voice.indexOf (sides[side].voice.main.effectId); }

    AppContext& ctx;
    Trial trial;
    Side sides[2];
    Trial::Take heard = Trial::a;
    juce::String problem;
    FlatButton play { {}, icons::Ui::play, FlatButton::Look::primary }, loop { {}, icons::Ui::loop, FlatButton::Look::chosen };
    FlatButton record { T ("Enregistrer 5 s"), icons::Ui::mic, FlatButton::Look::primary };
    FlatButton again { T ("Refaire la phrase"), icons::Ui::mic }, keep { T ("Enregistrer comme voix"), icons::Ui::addVoice };
    FlatButton nameOk { T ("Enregistrer"), icons::Ui::check, FlatButton::Look::primary }, nameCancel { T ("Annuler") };
    juce::TextEditor name;
    Segments versions;
    Tick matched { T ("Même volume") };
    juce::Rectangle<int> panel, waveArea;
    bool naming = false, playWhenReady = false;
    Trial::State seen = Trial::State::idle;
};
