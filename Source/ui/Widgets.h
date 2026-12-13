#pragma once

#include "Theme.h"
#include "Icons.h"
#include "../Hotkeys.h"
#include "../audio/UiSounds.h"

//==============================================================================
/** Cliquer dans le vide d'une page ne doit pas envoyer le clavier dans un champ de recherche
    (sinon les raccourcis tapés ensuite finiraient dans la recherche). */
struct NoAutoFocusTraverser : juce::KeyboardFocusTraverser
{
    juce::Component* getDefaultComponent (juce::Component*) override { return nullptr; }
};

//==============================================================================
/** Curseur « simple » : nom, valeur lisible, et libellés aux deux extrémités (ex. Léger … Hard). */
class ParamSlider : public juce::Component
{
public:
    ParamSlider (juce::String name, juce::String lowLabel, juce::String highLabel,
                 std::function<juce::String (float)> format, juce::Colour accent, float defaultValue,
                 int steps = 0);

    void setValue (float v);
    /** Glisse en douceur vers la valeur (et prévient onChange à chaque étape). */
    void animateTo (float v, float durationMs = 260.0f);
    float getValue() const { return (float) slider.getValue(); }
    float getDefault() const { return defaultValue; }
    std::function<void (float)> onChange;

    /** Petit repère sur la piste (ex. 100 % au milieu d'un curseur 0–300 %). */
    void setMarker (float position, const juce::String& label) { markerPos = position; markerLabel = label; repaint(); }
    /** Dans un panneau qui défile, la molette fait défiler au lieu de bouger le curseur. */
    void setScrollWheelEnabled (bool b) { slider.setScrollWheelEnabled (b); }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 70;

private:
    struct Inner : juce::Slider
    {
        std::function<void()> onDoubleClick;
        void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
    };

    juce::String name, low, high, markerLabel;
    std::function<juce::String (float)> format;
    Inner slider;
    float markerPos = -1.0f, defaultValue = 0.0f;
    int steps = 0, lastStep = -1;
    juce::Colour accent;
    juce::uint32 animToken = 0;
};

/** Curseur de volume 0–300 % : la 1re moitié va de 0 à 100 %, la 2e de 100 à 300 %. */
namespace volume300
{
inline float toGain (float slider)  { return slider <= 0.5f ? slider * 2.0f : 1.0f + (slider - 0.5f) * 4.0f; }
inline float toSlider (float gain)  { return gain <= 1.0f ? gain * 0.5f : 0.5f + (gain - 1.0f) * 0.25f; }
inline juce::String format (float slider) { return juce::String (juce::roundToInt (toGain (slider) * 100.0f)) + " %"; }
}

//==============================================================================
/** Gros bouton on/off en forme de pilule, avec un petit interrupteur animé. */
class PillButton : public juce::Button
{
public:
    PillButton (juce::String onText, juce::String offText, juce::Colour onColour);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void setTexts (juce::String on, juce::String off) { onText = std::move (on); offText = std::move (off); repaint(); }
    void setOnColour (juce::Colour c) { onColour = c; repaint(); }
    void clicked() override;

private:
    juce::String onText, offText;
    juce::Colour onColour;
};

//==============================================================================
/** Bouton rond (ou arrondi) avec une icône. */
class IconButton : public juce::Button
{
public:
    explicit IconButton (icons::Ui icon, juce::String tooltip = {}, bool round = true);
    void setIcon (icons::Ui i) { icon = i; repaint(); }
    /** Couleur quand le bouton est « actif » (état basculé). */
    void setActiveColour (juce::Colour c) { activeColour = c; repaint(); }
    /** Petit texte à droite de l'icône (bouton large). */
    void setLabel (const juce::String& l) { label = l; repaint(); }
    /** Fait tourner doucement l'icône. */
    void setSpinning (bool s) { spinning = s; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    icons::Ui icon;
    juce::String label;
    juce::Colour activeColour { Theme::accent };
    bool round, spinning = false;
};

//==============================================================================
/** Champ de recherche : loupe, texte indicatif, croix pour effacer. */
class SearchField : public juce::TextEditor
{
public:
    explicit SearchField (juce::String placeholder);
    void setPlaceholder (const juce::String& p) { placeholder = p; repaint(); }
    void paintOverChildren (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onEscapeKey;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<float> clearArea() const;
    juce::String placeholder;
};

//==============================================================================
/** Onglets « segmentés » avec icônes ; la sélection glisse d'un onglet à l'autre. */
class SegmentedTabs : public juce::Component
{
public:
    void addTab (const juce::String& name, icons::Ui icon);
    void setSelected (int index, bool notify = false);
    int getSelected() const { return selected; }
    std::function<void (int)> onChange;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> tabBounds (int i) const;
    int indexAt (juce::Point<int>) const;
    struct Tab { juce::String name; icons::Ui icon; };
    std::vector<Tab> tabs;
    int selected = 0, hovered = -1;
};

//==============================================================================
/** Rangée de filtres (pastilles) sur une seule ligne ; défile horizontalement si elle déborde. */
class ChipBar : public juce::Component
{
public:
    struct Chip { juce::String text; int count = -1; bool star = false; };
    void setChips (std::vector<Chip>);
    void setCount (int index, int count);
    void setSelected (int index);
    int getSelected() const { return selected; }
    std::function<void (int)> onChange;

    void paint (juce::Graphics&) override;
    void resized() override { layout(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void layout();
    int indexAt (juce::Point<int>) const;
    std::vector<Chip> chips;
    std::vector<juce::Rectangle<float>> rects;
    float scroll = 0.0f, contentW = 0.0f;
    int selected = 0, hovered = -1;
};

//==============================================================================
/** Petit bouton « croix ». */
class CrossButton : public juce::Button
{
public:
    CrossButton() : juce::Button ("x") { setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (false); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 120.0f);
        auto r = getLocalBounds().toFloat();
        if (hov > 0.01f)
        {
            g.setColour (Theme::red.withAlpha ((down ? 0.35f : 0.2f) * hov));
            g.fillRoundedRectangle (r, 6.0f);
        }
        icons::draw (g, icons::get (icons::Ui::close), r.withSizeKeepingCentre (14.0f, 14.0f),
                     Theme::textDim.interpolatedWith (Theme::red, hov), 2.2f);
    }
};

/** Bouton pour définir un raccourci clavier global. */
class HotkeyButton : public juce::Component, private juce::Timer
{
public:
    HotkeyButton (HotkeyManager&, juce::String action);
    ~HotkeyButton() override;

    void setAction (const juce::String& action);
    void setPlaceholder (const juce::String& p) { placeholder = p; repaint(); }
    std::function<void()> onChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    /** Rafraîchit le texte de tous les boutons (une combinaison peut avoir été réattribuée). */
    static void refreshAll();

private:
    void timerCallback() override;
    void startCapture();
    void proposeBinding (const Hotkey&);
    void finishChange();

    HotkeyManager& manager;
    juce::String action, placeholder;
    bool capturing = false;
    CrossButton clearButton;
    static juce::Array<HotkeyButton*> instances;
};

/** Dessine une combinaison de touches comme des touches de clavier (« Ctrl » « A »). Renvoie la largeur utilisée. */
float drawKeycaps (juce::Graphics&, const juce::StringArray& keys, juce::Rectangle<float> area, float height,
                   juce::Justification just = juce::Justification::centredLeft, float alpha = 1.0f);
float keycapsWidth (const juce::StringArray& keys, float height);

//==============================================================================
/**
    Liste déroulante qui s'ouvre en vraie liste défilante : barre de défilement visible,
    nombre d'éléments affiché, et recherche quand la liste est longue. Remplace le menu
    standard qui se coupait en bas de l'écran quand il y avait beaucoup d'éléments.
*/
class ListComboBox : public juce::ComboBox
{
public:
    /** countLabel : ex. « sorties » → « 12 sorties » en haut de la liste (vide = pas de compteur). */
    explicit ListComboBox (juce::String countLabel = {}) : countLabel (std::move (countLabel)) {}
    void setCountLabel (const juce::String& s) { countLabel = s; }
    void showPopup() override;

private:
    juce::String countLabel;
};

//==============================================================================
/** Vu-mètre horizontal (échelle en dB). */
class LevelMeter : public juce::Component
{
public:
    void pushPeak (float peak);
    void paint (juce::Graphics&) override;
    float getLevel() const { return display; }

private:
    float display = 0.0f, hold = 0.0f;
    int holdFrames = 0;
};

//==============================================================================
/** Niveau de ta voix telle qu'elle part vers Discord (dBFS, avant le limiteur : ça peut dépasser 0),
    avec des zones (faible / bon / fort) et un témoin quand le limiteur travaille. */
class SendMeter : public juce::Component
{
public:
    /** À appeler à chaque image : crête depuis la dernière fois (linéaire) et gain du limiteur (1 = rien). */
    void push (float peak, float limiterGain);
    void paint (juce::Graphics&) override;

    enum class Verdict { silent, low, good, loud };
    Verdict getVerdict() const { return verdict; }
    static constexpr float minDb = -48.0f, maxDb = 12.0f;

private:
    float levelDb = -90.0f, holdDb = -90.0f, speechDb = -90.0f, limDb = 0.0f;
    int holdFrames = 0, silentFrames = 1000;
    Verdict verdict = Verdict::silent;
};

//==============================================================================
/** Carte cliquable (effet ou son). */
class Card : public juce::Component
{
public:
    std::function<void()> onClick;

    void setSelected (bool s)  { if (selected != s) { selected = s; repaint(); } }
    bool isSelected() const    { return selected; }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { pressed = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        pressed = false; repaint();
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

    /** Lance l'animation d'apparition (avec un délai pour un effet « en cascade »). */
    void appear (float delayMs) { anim::trigger (*this, "appear", delayMs); repaint(); }

    void paint (juce::Graphics&) final;

protected:
    /** Couleur de la carte et si elle est mise en avant (sélectionnée / en lecture). */
    virtual juce::Colour cardAccent() const = 0;
    virtual bool cardHighlighted() const { return selected; }
    /** Contenu de la carte, dans `area` (déjà décalée quand la carte se soulève au survol). */
    virtual void paintContent (juce::Graphics&, juce::Rectangle<float> area) = 0;
    bool selected = false, hover = false, pressed = false;
};

/** Carte d'un effet. */
class EffectCard : public Card
{
public:
    EffectCard (juce::String id, juce::String name, juce::String description, juce::Colour colour);
    void setHotkey (const juce::StringArray& k) { if (hotkey != k) { hotkey = k; repaint(); } }
    void setActive (bool a)                    { if (active != a) { active = a; repaint(); } }
    void setCombined (bool c)                  { if (combined != c) { combined = c; repaint(); } }
    void setFavourite (bool f)                 { if (favourite != f) { favourite = f; repaint(); } }
    bool isFavourite() const                   { return favourite; }
    /** Carte d'une voix enregistrée (« Mes voix ») : bouton ⋯ à la place de l'étoile, petit marque-page
        sur l'icône. Clic droit = même menu que ⋯. */
    void setPresetStyle (bool p)               { presetStyle = p; repaint(); }
    bool isPresetStyle() const                 { return presetStyle; }
    void setTexts (const juce::String& n, const juce::String& d) { if (n != name || d != description) { name = n; description = d; repaint(); } }
    /** Apparence d'une voix : icône (identifiant d'effet), couleur, image perso (prioritaire). */
    void setLook (const juce::String& iconId, juce::Colour c, const juce::Image& img) { tileId = iconId; colour = c; image = img; repaint(); }
    std::function<void()> onMenu;
    void mouseDown (const juce::MouseEvent&) override;
    /** Niveau de sortie (pour les petites barres animées de l'effet actif). */
    void setLevel (float l);
    std::function<void()> onFavourite;

    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }

    const juce::String& getName() const { return name; }
    const juce::String& getId() const { return id; }

protected:
    juce::Colour cardAccent() const override { return colour; }
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;
    const juce::String& getDescription() const { return description; }

private:
    juce::Rectangle<float> starArea() const;
    juce::String id, name, description, tileId;
    juce::Image image;
    juce::StringArray hotkey;
    juce::Colour colour;
    bool active = true, combined = false, favourite = false, presetStyle = false, menuDown = false;
    float level = 0.0f, phase = 0.0f;
};

/** Tuile d'un son de la soundboard. */
class SoundTile : public Card
{
public:
    explicit SoundTile (juce::String key, juce::String name);
    const juce::String& getKey() const { return key; }
    void setSubtitle (const juce::String& s) { subtitle = s; repaint(); }
    void setState (float progress, bool loop, const juce::StringArray& hotkeyKeys);
    void setWaveform (std::vector<float> peaks) { wave = std::move (peaks); repaint(); }
    bool hasWaveform() const { return ! wave.empty(); }
    void setAccent (juce::Colour c) { accentColour = c; repaint(); }

protected:
    juce::Colour cardAccent() const override { return accentColour; }
    bool cardHighlighted() const override { return selected || progress >= 0.0f; }
    void paintContent (juce::Graphics&, juce::Rectangle<float>) override;

private:
    juce::String key, name, subtitle;
    juce::StringArray hotkey;
    std::vector<float> wave;
    juce::Colour accentColour { Theme::accent };
    float progress = -1.0f;
    bool loop = false;
};

//==============================================================================
/** Bouton d'action arrondi : icône + texte, teinté de la couleur donnée (principal) ou neutre. */
class ActionButton : public juce::Button
{
public:
    ActionButton (icons::Ui icon, juce::String text, juce::Colour colour = Theme::accent, bool primary = false);
    void setText (const juce::String& t) { text = t; repaint(); }
    void setColour (juce::Colour c) { colour = c; repaint(); }
    void setPrimary (bool p) { primary = p; repaint(); }
    void setIcon (icons::Ui i) { icon = i; repaint(); }
    /** Largeur idéale pour la hauteur donnée (icône + texte + marges). */
    int getIdealWidth (int height) const;
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    icons::Ui icon;
    juce::String text;
    juce::Colour colour;
    bool primary;
};

//==============================================================================
/** Petite fenêtre (bulle) pour taper un nom : titre, champ pré-rempli et sélectionné, Valider / Annuler.
    Entrée valide, Échap annule. Ouvrir avec NamePrompt::show(). */
class NamePrompt : public juce::Component
{
public:
    NamePrompt (juce::String title, juce::String initial, juce::String okText, std::function<void (juce::String)> onOk);
    static void show (juce::Component& near, juce::String title, juce::String initial, juce::String okText,
                      std::function<void (juce::String)> onOk);

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void confirm();
    void close();
    juce::String title;
    std::function<void (juce::String)> onOk;
    juce::TextEditor editor;
    ActionButton okButton, cancelButton;
};

//==============================================================================
/** Message en bas de l'écran (« Voix supprimée  [Annuler] ») qui disparaît tout seul. */
class Toast : public juce::Component, private juce::Timer
{
public:
    Toast();
    /** actionText vide = pas de bouton. warning = couleur orange (erreur). */
    void show (const juce::String& message, const juce::String& actionText = {}, std::function<void()> action = nullptr,
               bool warning = false, int durationMs = 6000);
    void hide();
    /** Largeur idéale (le parent centre le message en bas). */
    int getIdealWidth() const;
    std::function<void()> onLayoutNeeded;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::String message;
    std::function<void()> action;
    ActionButton actionButton { icons::Ui::reset, {}, Theme::accent, true };
    CrossButton closeButton;
    bool warning = false;
    double hideAt = 0;
};

//==============================================================================
/** Texte multi-ligne avec retour à la ligne automatique. Renvoie la hauteur utilisée. */
float drawWrappedText (juce::Graphics&, const juce::String& text, juce::Rectangle<int> area,
                       const juce::Font& font, juce::Colour colour,
                       juce::Justification just = juce::Justification::topLeft);

/** Petit en-tête de section. */
void drawSectionTitle (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title,
                       const juce::String& subtitle = {});

/** Couleur stable dérivée d'un texte (ex. couleur d'un dossier de sons). */
juce::Colour colourForName (const juce::String&);
