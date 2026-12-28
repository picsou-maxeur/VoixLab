#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/** Ce que l'interface doit dire de l'appel : calculé à un seul endroit pour le bandeau, la barre d'état, le mode
    compact, la mini-fenêtre et le menu près de l'horloge. Une panne et une coupure volontaire restent distinctes. */
struct CallStatus
{
    juce::String voice, voiceHelp;               // « Démon », « Voix naturelle », « Démon + Robot »
    bool fxOn = false;

    juce::String mic, micHelp;                   // « Micro ouvert », « Coupé · F10 »…
    FlatButton::Look micLook = FlatButton::Look::on;
    bool voiceOpen = true, silent = false, trial = false, unsure = false;

    juce::String stop, stopShort, stopHelp;      // « Arrêter · 2 »
    int playing = 0, waiting = 0;
    bool canStop = false;

    juce::String silenceHelp, listenHelp, fxHelp;
    bool listening = false;

    juce::String line;                           // barre d'état : « Sortie vers CABLE Input »
    juce::Colour dot, ink;
    bool routeOk = true;

    static CallStatus read (AppContext&);
    bool operator== (const CallStatus&) const;
    bool operator!= (const CallStatus& o) const { return ! (*this == o); }
};

/** « Couper mon micro · F8 » : libellé suivi de la touche réellement configurée. */
juce::String withKey (AppContext&, const juce::String& label, const juce::String& action);
/** Logo (carré arrondi, barres blanches). */
void drawLogo (juce::Graphics&, juce::Rectangle<float>);

/** Nom de la voix : la liste des voix s'ouvre d'un clic. */
struct VoicePicker : ListComboBox
{
    explicit VoicePicker (AppContext&);
    void showPopup() override;
    void apply (int id);
    AppContext& ctx;
};

//==============================================================================
/** Bandeau : marque, voix active, micro, effet, écoute, arrêt, silence et niveaux. Toujours visible. */
class CallBar : public juce::Component
{
public:
    static constexpr int height = 80;
    explicit CallBar (AppContext&);

    void sync (const CallStatus&);
    /** Niveaux depuis la dernière image : voix autorisée, puis signal réellement envoyé. */
    void pushLevels (float mic, float sent) { micMeter.push (mic); outMeter.push (sent); }

    /** Clic droit sur « Arrêter les sons » : la liste de ce qui joue. */
    std::function<void (juce::Rectangle<int> anchor)> onShowActive;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AppContext& ctx;
    CallStatus status;
    VoicePicker voice;
    FlatButton mic, fx, listen, stop, silence;
    SegmentMeter micMeter, outMeter;
    int brandX = 24, separatorX = 180, voiceX = 204, midSeparator = 0;
};

//==============================================================================
/** Pictogramme d'un profil. */
voixlab_art::Id profileGlyph (const Profile&);

/** Onglets, profil actif, mode compact et mini-fenêtre. */
class NavBar : public juce::Component
{
public:
    static constexpr int height = 56;
    explicit NavBar (AppContext&);
    /** Le profil actif a changé, ou il a des retouches. */
    void syncProfile();

    void addTab (const juce::String& name, icons::Ui icon);
    void setSelected (int index);
    std::function<void (int)> onChange;

    FlatButton compact { {}, icons::Ui::compact, FlatButton::Look::ghost }, mini { {}, icons::Ui::pop, FlatButton::Look::ghost };
    void setMiniOn (bool);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Tab : juce::Button
    {
        Tab (const juce::String& n, icons::Ui i);
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String text;
        icons::Ui icon;
    };
    /** Profil actif ; un clic ouvre la liste et les options (verrouiller, changer tout seul…). */
    struct ProfileBox : juce::ComboBox { std::function<void()> open; void showPopup() override { hidePopup(); if (open) open(); } } profile;
    void showProfiles();
    AppContext& ctx;
    juce::OwnedArray<Tab> tabs;
    int selected = 0, separatorX = 0;
};

//==============================================================================
/** Barre d'état : trajet réel de la voix à gauche, réglages rapides à droite. */
class StatusBar : public juce::Component
{
public:
    static constexpr int height = 44;
    explicit StatusBar (AppContext&);

    void sync (const CallStatus&);
    std::function<void (juce::Rectangle<int> screenArea)> onMixer;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    /** Texte cliquable de la barre. */
    struct Item : juce::Button
    {
        Item (const juce::String& n, icons::Ui i);
        void paintButton (juce::Graphics&, bool over, bool down) override;
        int idealWidth() const;
        juce::String text;
        icons::Ui icon;
        juce::Colour iconColour { Theme::dim };
    };
    AppContext& ctx;
    CallStatus status;
    Item noise, delay, mixer;
    FlatButton resume;                           // « Rétablir » : relâchement d'une touche non confirmé
    juce::Rectangle<int> lineArea;
    std::vector<int> separators;
    int tick = 0;
};

//==============================================================================
/** Petit panneau ancré à un bouton, dans la fenêtre. Échap ou un clic à côté le ferme. */
class Popover : public juce::Component
{
public:
    /** anchor en coordonnées de l'écran. Le panneau s'ouvre au-dessus s'il y a la place, sinon en dessous. */
    static void show (juce::Component& host, std::unique_ptr<juce::Component> content, juce::Rectangle<int> anchor);
    static void dismiss();
    static bool isOpen();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    Popover() = default;
    std::unique_ptr<juce::Component> content;
    juce::Rectangle<int> anchor;
    juce::Component::SafePointer<juce::Component> before;
};

//==============================================================================
/** Curseur de volume 0–200 % : la 1re moitié va de 0 à 100 %, la 2e de 100 à 200 %. */
namespace volume200
{
inline float toGain (float slider)  { return slider <= 0.5f ? slider * 2.0f : 1.0f + (slider - 0.5f) * 2.0f; }
inline float toSlider (float gain)  { return gain <= 1.0f ? gain * 0.5f : 0.5f + (gain - 1.0f) * 0.5f; }
inline juce::String format (float slider) { return juce::String (juce::roundToInt (toGain (slider) * 100.0f)) + " %"; }
}

/** Mixeur casque (barre d'état) : trois volumes qui ne concernent que ton casque. */
class MixerPanel : public juce::Component, private juce::Timer
{
public:
    explicit MixerPanel (AppContext&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    AppContext& ctx;
    Switch listen { T ("M'écouter") };
    FlatButton closeButton { {}, icons::Ui::close, FlatButton::Look::ghost };
    ParamSlider voice, sounds, master;
    juce::String device;
    bool deviceOk = true;
};
