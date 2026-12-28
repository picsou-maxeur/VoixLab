#pragma once

#include "Shell.h"

/** Sons à portée de clic (mode compact, mini-fenêtre) : tes favoris, sinon les derniers joués, sinon les premiers. */
juce::StringArray quickSounds (AppContext&, int howMany);

/** Curseur sur une ligne : nom, piste, valeur. */
class LineSlider : public juce::Component
{
public:
    LineSlider (juce::String name, int nameWidth, juce::Colour colour, std::function<juce::String (float)> format, std::function<void (float)> onChange);
    void set (float v) { if (! slider.isMouseButtonDown() && std::abs ((float) slider.getValue() - v) > 0.0005f) { slider.setValue (v, juce::dontSendNotification); repaint(); } }
    void setPx (float p) { px = p; }
    void paint (juce::Graphics&) override;
    void resized() override { slider.setBounds (nameW - 6, 0, getWidth() - nameW - valueW + 6, getHeight()); }
private:
    juce::String name;
    int nameW, valueW = 62;
    float px = 14.0f;
    juce::Colour colour;
    std::function<juce::String (float)> format;
    juce::Slider slider;
};

//==============================================================================
/** Mode compact : la fenêtre principale réduite à l'essentiel. */
class CompactView : public juce::Component
{
public:
    static constexpr int idealW = 520, idealH = 300, minW = 460, maxW = 860;
    explicit CompactView (AppContext&);
    void sync (const CallStatus&);
    void pushLevels (float mic, float sent) { micMeter.push (mic); outMeter.push (sent); }
    std::function<void()> onExpand;
    std::function<void (bool)> onPin;
    void setPinned (bool);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    /** Son favori : un clic le joue dans l'appel, un autre l'arrête. */
    struct Quick : juce::Button
    {
        Quick();
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String key, name;
        std::vector<float> wave;
        juce::Colour colour;
        float where = -1.0f;
        bool waiting = false;
    };
    AppContext& ctx;
    CallStatus status;
    VoicePicker voice;
    FlatButton fx, pin, expand, mic, stop, silence;
    SegmentMeter micMeter, outMeter;
    juce::OwnedArray<Quick> quick;
    LineSlider volume;
    int tick = 0;
};

//==============================================================================
/**
    Mini-fenêtre : par-dessus les autres fenêtres, sans jamais leur prendre le clavier. Une fenêtre Windows ordinaire :
    elle ne touche à aucun jeu. Elle se voit en mode fenêtré ou plein écran sans bordure ; en plein écran exclusif,
    Windows ne la montre pas, mais les sons et les raccourcis continuent.
*/
class MiniWindow : public juce::Component, private juce::Timer
{
public:
    explicit MiniWindow (AppContext&);
    ~MiniWindow() override;

    /** Relit « mini.… » et se montre ou se cache. */
    void applySettings();
    /** Une commande vient d'être utilisée (affichage temporaire). */
    void poke();
    /** Quelques mots à la place du nom de la voix, un court instant (« Profil « Jeu » »). */
    void tell (const juce::String& words);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    enum Face { discreet = 0, open, chip };                       // chip : juste « Micro coupé », en affichage temporaire
    enum Corner { freePlace = 0, topLeft, topRight, bottomLeft, bottomRight };
    /** Écran choisi (« mini.screen » = son coin en haut à gauche), sinon l'écran principal. */
    static const juce::Displays::Display* screenOf (const Settings&);

private:
    /** Contenu, dessiné à la taille de la maquette puis agrandi ou réduit d'un bloc. */
    struct Content : juce::Component
    {
        explicit Content (MiniWindow& o) : owner (o) { setInterceptsMouseClicks (false, true); }
        void paint (juce::Graphics& g) override { owner.paintFace (g); }
        void resized() override { owner.layoutFace(); }
        MiniWindow& owner;
    };
    void timerCallback() override;
    void paintFace (juce::Graphics&);
    void layoutFace();
    void setFace (Face);
    void place();
    void snap();
    static juce::String screensNow();
    static juce::Point<int> sizeOf (Face f) { return f == discreet ? juce::Point<int> (328, 112) : f == open ? juce::Point<int> (392, 288) : juce::Point<int> (176, 44); }
    bool gripAt (juce::Point<int>) const;

    AppContext& ctx;
    Content content { *this };
    CallStatus status;
    Face face = discreet;
    bool through = false, onScreen = false;
    double pokedAt = 0, noteUntil = 0;
    juce::String note;
    juce::String screens;                                        // écrans branchés la dernière fois qu'on l'a placée
    float scale = 1.0f;
    juce::Point<int> grabbed;
    float scaleAtGrab = 1.0f;
    bool resizing = false, moved = false;
    FlatButton lock, unfold, close, mic, stop, silence;
    juce::OwnedArray<FlatButton> quick;
    juce::StringArray quickKeys;
    LineSlider sounds, phones;
    int tick = 0;
};
