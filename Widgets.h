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
/** Bouton plat : pictogramme et texte centrés. Sans texte, c'est un bouton-pictogramme (donner un nom avec setHelp).
    On y accède aussi au clavier (Tab), mais un clic ne lui donne jamais le focus : une pression sur Espace
    après un clic ne relance donc rien. */
class FlatButton : public juce::Button
{
public:
    enum class Look { normal, primary, ghost, link, chosen, on, off, hot, own };

    explicit FlatButton (juce::String text = {}, icons::Ui icon = icons::Ui::none, Look look = Look::normal);

    void setText (const juce::String& t);
    void setIcon (icons::Ui i)              { if (icon != i) { icon = i; repaint(); } }
    void setLook (Look l)                   { if (look != l) { look = l; repaint(); } }
    Look getLook() const                    { return look; }
    void setFontSize (float size, int w = 600) { px = size; weight = w; repaint(); }
    void setIconSize (float s)              { iconSize = s; repaint(); }
    void setRadius (float r)                { radius = r; repaint(); }
    /** Couleur du pictogramme quand elle diffère de celle du texte. */
    void setIconColour (juce::Colour c)     { iconColour = c; repaint(); }
    void setChevron (bool c)                { chevron = c; repaint(); }
    /** Aide au survol ; sert aussi de nom pour les lecteurs d'écran quand il n'y a pas de texte. */
    void setHelp (const juce::String& help, const juce::String& accessibleName = {});
    int getIdealWidth (int padding = 24) const;
    const juce::String& getText() const     { return text; }
    /** Clic droit (sinon il se comporte comme un clic). */
    std::function<void()> onRightClick;

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent& e) override { if (onRightClick == nullptr || ! e.mods.isPopupMenu()) juce::Button::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onRightClick == nullptr || ! e.mods.isPopupMenu()) juce::Button::mouseUp (e);
        else if (isEnabled() && getLocalBounds().contains (e.getPosition())) onRightClick();
    }

protected:
    juce::String text;
    icons::Ui icon;
    Look look;
    float px = 14.0f, iconSize = 18.0f, radius = 9.0f;
    int weight = 600;
    bool chevron = false;
    juce::Colour iconColour;
};

//==============================================================================
/** Interrupteur (36 × 20) avec une zone cliquable plus large. */
class Switch : public juce::Button
{
public:
    explicit Switch (juce::String accessibleName);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
};

/** Case à cocher suivie de son texte. */
class Tick : public juce::Button
{
public:
    explicit Tick (juce::String text);
    void setText (const juce::String& t) { text = t; setTitle (t); repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String text;
};

//==============================================================================
/** Choix entre quelques options côte à côte (« Tous | Favoris | Mes voix »). */
class Segments : public juce::Component
{
public:
    void setItems (const juce::StringArray& names);
    void setSelected (int index);
    int getSelected() const { return selected; }
    int size() const { return (int) items.size(); }
    std::function<void (int)> onChange;
    void setBare (bool b) { bare = b; repaint(); }          // sans le cadre extérieur
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Item : juce::Button
    {
        explicit Item (const juce::String& n) : juce::Button (n) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String label;
    };
    std::vector<std::unique_ptr<Item>> items;
    int selected = 0;
    bool bare = false;
};

//==============================================================================
/** Petit vumètre à segments du bandeau (24 traits, échelle en dB). */
class SegmentMeter : public juce::Component
{
public:
    void push (float peak);
    void paint (juce::Graphics&) override;
private:
    int lit() const;
    float level = 0.0f;
    int shown = -1;
};

//==============================================================================
/** Panneau au-dessus de la page : voile, titre, croix. Le bandeau (micro, arrêt, silence) reste toujours accessible.
    Échap ferme, Tab reste à l'intérieur, et le focus revient ensuite là où il était. */
class Dialog : public juce::Component
{
public:
    Dialog (juce::String title, int width, int height, icons::Ui icon = icons::Ui::none);
    ~Dialog() override;

    /** Zone où s'ouvrent les dialogues (sous le bandeau). Réglée par la fenêtre principale. */
    static void setHost (juce::Component* host);
    static Dialog* current();
    static Dialog& show (std::unique_ptr<Dialog>);
    static void hostResized();
    /** Un dialogue vient de s'ouvrir ou de se fermer. */
    static std::function<void()> onStackChanged;

    void close();
    std::function<void()> onClosed;

    void setTitleText (const juce::String& t) { title = t; setTitle (t); repaint(); }
    void setSubtitle (const juce::String& s) { subtitle = s; repaint(); }
    void setIdealSize (int w, int h) { idealW = w; idealH = h; hostResized(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

protected:
    /** Contenu, sous le titre et au-dessus des boutons. */
    virtual void layout (juce::Rectangle<int> content) = 0;
    virtual void paintContent (juce::Graphics&) {}
    /** Appelé juste avant la fermeture (Échap, croix, bouton). Renvoyer false pour rester ouvert. */
    virtual bool mayClose() { return true; }
    /** Boutons du bas, de droite à gauche (ou de gauche à droite avec left = true). */
    FlatButton& addFooterButton (const juce::String& text, FlatButton::Look, std::function<void()> onClick, icons::Ui icon = icons::Ui::none, bool left = false);
    int headerHeight = 82, footerHeight = 82, margin = 28;
    juce::OwnedArray<FlatButton> footer;

private:
    friend struct DialogVeil;
    juce::String title, subtitle;
    icons::Ui icon;
    int idealW, idealH;
    FlatButton closeButton { {}, icons::Ui::close, FlatButton::Look::ghost };
    juce::Component::SafePointer<juce::Component> before;
};

/** Question simple : un texte et des boutons. Le premier bouton est l'action conseillée. */
class AskDialog : public Dialog
{
public:
    struct Choice { juce::String text; FlatButton::Look look; std::function<void()> action; };
    static void ask (const juce::String& title, const juce::String& message, std::vector<Choice> choices, icons::Ui icon = icons::Ui::none);
    AskDialog (const juce::String& title, const juce::String& message, std::vector<Choice> choices, icons::Ui icon);
    static int heightFor (const juce::String& message);
protected:
    void layout (juce::Rectangle<int> r) override { area = r; }
    void paintContent (juce::Graphics&) override;
private:
    juce::String message;
    juce::Rectangle<int> area;
};

/** Bulles d'aide. Si le texte sous la souris est coupé (« Zbeul light (varia… »), la bulle le montre en entier. Marche
    partout où le texte est dessiné par Theme::label, paragraph ou title : rien à déclarer dans les pages. */
class FullTextTip : public juce::TooltipWindow
{
public:
    using juce::TooltipWindow::TooltipWindow;
    juce::String getTipFor (juce::Component&) override;
private:
    juce::WeakReference<juce::Component> last;
    juce::Point<int> lastAt;
    juce::String whole;
};

//==============================================================================
/** Pastille d'une touche (« Num 2 », « Ctrl »). Renvoie la largeur. */
float drawKeyPill (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, juce::Justification just,
                   float px = 11.0f, float height = 22.0f);
/** Texte d'une combinaison pour une pastille : « Ctrl + A ». */
inline juce::String keyText (const juce::StringArray& parts) { return parts.joinIntoString (" + "); }
/** Panneau standard : fond, bord, coins de 14. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, float radius = 14.0f) { Theme::card (g, r.toFloat(), radius, Theme::panel, Theme::border); }

//==============================================================================
/** Curseur : nom à gauche, valeur à droite, piste, et libellés aux deux extrémités s'il y a la place. */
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
    void setDefault (float d) { defaultValue = d; }
    std::function<void (float)> onChange;
    /** Fin d'un geste (souris relâchée) : le bon moment pour un calcul long. */
    std::function<void()> onRelease;
    void setAccent (juce::Colour c);

    /** Petit repère sur la piste (ex. 100 % au milieu d'un curseur 0–300 %). */
    void setMarker (float position, const juce::String& label) { markerPos = position; markerLabel = label; repaint(); }
    /** La piste se remplit depuis cette position (0,5 = réglage « plus ou moins »). */
    void setOrigin (float position);
    /** Dans un panneau qui défile, la molette fait défiler au lieu de bouger le curseur. */
    void setScrollWheelEnabled (bool b) { slider.setScrollWheelEnabled (b); }
    void setHelp (const juce::String& t) { slider.setTooltip (t); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void enablementChanged() override { slider.setEnabled (isEnabled()); repaint(); }
    /** La couleur d'accent a changé (Réglages > Apparence). */
    void lookAndFeelChanged() override { if (followsAccent) setAccent (Theme::accentText); }

    static constexpr int preferredHeight = 68, shortHeight = 46;

private:
    struct Inner : juce::Slider
    {
        std::function<void()> onDoubleClick;
        void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
        void enablementChanged() override { repaint(); }
    };

    juce::String name, low, high, markerLabel;
    std::function<juce::String (float)> format;
    Inner slider;
    float markerPos = -1.0f, defaultValue = 0.0f;
    int steps = 0, lastStep = -1;
    juce::Colour accent;
    bool followsAccent = false;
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
/** Champ de recherche : loupe, texte indicatif, rappel « Ctrl F », croix pour effacer. */
class SearchField : public juce::TextEditor
{
public:
    explicit SearchField (juce::String placeholder);
    void setPlaceholder (const juce::String& p);
    void paintOverChildren (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> onEscapeKey;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<float> clearArea() const;
    juce::String placeholder;
};

//==============================================================================
/** « Attribuer un raccourci » : attend une touche, une combinaison ou un bouton de souris, et règle les conflits
    avant de changer quoi que ce soit. Tant que rien n'est validé, l'ancien raccourci reste en place. */
class KeyDialog : public Dialog, private juce::Timer
{
public:
    static void open (HotkeyManager&, const juce::String& action, std::function<void()> onChanged);
    KeyDialog (HotkeyManager&, juce::String action, std::function<void()> onChanged);
    ~KeyDialog() override;
    bool keyPressed (const juce::KeyPress&) override { return true; }      // les touches vont à la capture

protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;

private:
    void timerCallback() override;
    void listen();
    void received (const Hotkey&, bool cleared);
    void apply (bool replace);
    HotkeyManager& manager;
    juce::String action;
    std::function<void()> onChanged;
    Hotkey key;
    juce::StringArray same;                      // actions déjà sur cette combinaison
    juce::String warning, warningDetail;
    bool listening = false;
    juce::Rectangle<int> area;
    FlatButton again, replace, cancel, both, remove;
};

/** Ligne « Raccourci   [F1] » : un clic ouvre l'attribution. */
class HotkeyButton : public juce::Button
{
public:
    HotkeyButton (HotkeyManager&, juce::String action, juce::String label = T ("Raccourci"));
    ~HotkeyButton() override;

    void setAction (const juce::String& action);
    std::function<void()> onChanged;
    void paintButton (juce::Graphics&, bool over, bool down) override;

    /** Rafraîchit tous les boutons (une combinaison peut avoir été réattribuée). */
    static void refreshAll();

private:
    HotkeyManager& manager;
    juce::String action;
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
    explicit ListComboBox (juce::String label = {}) : countLabel (std::move (label)) { reachWithKeyboard (*this); }
    /** Accessible avec Tab (contour visible), sans prendre le clavier au clic. */
    static void reachWithKeyboard (juce::ComboBox& b) { b.setWantsKeyboardFocus (true); b.setMouseClickGrabsKeyboardFocus (false); b.setHasFocusOutline (true); }
    void setCountLabel (const juce::String& s) { countLabel = s; }
    void showPopup() override;

private:
    juce::String countLabel;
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
/** Dialogue pour taper un nom : champ pré-rempli et sélectionné. Entrée valide, Échap annule. */
class NamePrompt : public Dialog
{
public:
    NamePrompt (juce::String title, juce::String initial, juce::String okText, std::function<void (juce::String)> onOk);
    static void show (juce::Component& near, juce::String title, juce::String initial, juce::String okText,
                      std::function<void (juce::String)> onOk);
protected:
    void layout (juce::Rectangle<int>) override;
private:
    void confirm();
    std::function<void (juce::String)> onOk;
    juce::TextEditor editor;
    FlatButton* okButton = nullptr;
};

//==============================================================================
/** Message en bas de l'écran (« Voix supprimée  [Annuler] ») qui disparaît tout seul. */
class Toast : public juce::Component, private juce::Timer
{
public:
    Toast();
    /** actionText vide = pas de bouton. warning = couleur orange (erreur). */
    void show (const juce::String& message, const juce::String& actionText = {}, std::function<void()> action = nullptr,
               bool warning = false, int durationMs = 0);
    void hide();
    /** Largeur idéale (le parent centre le message en bas). */
    int getIdealWidth() const;
    /** Une ligne basse, par-dessus la barre d'état : quand un dialogue est ouvert, ses boutons restent visibles. */
    bool slim = false;
    std::function<void()> onLayoutNeeded;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::String message;
    std::function<void()> action;
    FlatButton actionButton { {}, icons::Ui::none, FlatButton::Look::link };
    FlatButton closeButton { {}, icons::Ui::close, FlatButton::Look::ghost };
    bool warning = false;
    double left = 0, last = 0;
};

//==============================================================================
/** Texte multi-ligne avec retour à la ligne automatique. Renvoie la hauteur utilisée. */
float drawWrappedText (juce::Graphics&, const juce::String& text, juce::Rectangle<int> area,
                       const juce::Font& font, juce::Colour colour,
                       juce::Justification just = juce::Justification::topLeft);
