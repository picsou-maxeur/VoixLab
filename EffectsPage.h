#pragma once

#include "Widgets.h"
#include "ChainEditor.h"
#include "../AppContext.h"

/** Note propre à chaque effet (gamme pentatonique) : chaque effet a « son » petit son quand on le choisit. */
inline float effectNote (int index)
{
    static const int scale[] = { 0, 2, 4, 7, 9, 12, 14, 16, 19, 21 };
    return (float) scale[index % 10] - 5.0f;
}

/** Couleur d'une voix pour du texte ou une piste : assez claire pour rester lisible sur le panneau. */
juce::Colour softColour (juce::Colour voiceColour);

//==============================================================================
/** Bouton qui montre une progression (« Tester ma voix », enregistrement…). */
class ProgressButton : public FlatButton
{
public:
    using FlatButton::FlatButton;
    void setProgress (float p) { if (std::abs (p - progress) > 0.003f || (p <= 0.0f) != (progress <= 0.0f)) { progress = p; repaint(); } }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    float progress = 0.0f;
};

/** Carte d'un effet ou d'une voix enregistrée. Un clic choisit la voix ; l'étoile (ou ⋯) est un bouton à part. */
class EffectCard : public juce::Button
{
public:
    EffectCard (juce::String id, juce::String name, juce::String category, juce::Colour colour, bool savedVoice);

    enum class Live { no, selected, active, second };
    void setLive (Live l)                         { if (live != l) { live = l; setToggleState (l == Live::active || l == Live::selected, juce::dontSendNotification); repaint(); } }
    void setHotkey (const juce::String& k)        { if (hotkey != k) { hotkey = k; repaint(); } }
    void setFavourite (bool f);
    void setTexts (const juce::String& n, const juce::String& c);
    /** Apparence d'une voix : icône (identifiant d'effet), couleur, image perso (prioritaire). */
    void setLook (const juce::String& iconId, juce::Colour c, const juce::Image& img) { tileId = iconId; colour = c; image = img; repaint(); }
    const juce::String& getId() const { return id; }

    FlatButton corner;                            // étoile, ou ⋯ pour une voix enregistrée
    std::function<void()> onMenu;                 // clic droit

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::String id, tileId, category, hotkey, voiceName;
    juce::Colour colour;
    juce::Image image;
    const bool saved;
    bool favourite = false;
    Live live = Live::no;
};

//==============================================================================
/** Page « Effets » : à gauche les voix (recherche, favoris, mes voix, catégories), à droite les réglages de la voix choisie. */
class EffectsPage : public juce::Component, private juce::AsyncUpdater
{
public:
    explicit EffectsPage (AppContext&);
    ~EffectsPage() override;

    void selectEffect (int index);
    /** Synchronise l'affichage avec le moteur (un raccourci a pu changer l'effet). Appelé ~30 fois / s. */
    void sync();
    /** La liste « Mes voix » ou la voix active a changé (enregistrée, renommée, supprimée…).
        Mise à jour différée : on peut être appelé depuis le clic d'une carte qui va être remplacée. */
    void presetsChanged() { triggerAsyncUpdate(); }
    /** Importe des fichiers .voixlab (glisser-déposer, « Ouvrir avec VoixLab »…) et montre « Mes voix ». */
    void importFiles (const juce::StringArray& paths);
    void focusSearch() { search.grabKeyboardFocus(); }

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return std::make_unique<NoAutoFocusTraverser>(); }

private:
    enum View { all = 0, favouritesOnly, myVoices };

    void handleAsyncUpdate() override;
    void rebuildVoiceCards();
    void applyFilter();
    void layoutCards();
    void toggleFavourite (const juce::String& effectId);
    void showDetail (int index, bool force = false);
    void refreshDetailValues();
    void refreshSecondBox();
    void refreshActions();
    void layoutBody();
    void resetVoice();
    void glideTo (const std::function<float (int)>& valueOf, float dosageTo, float volumeTo, const juce::String& message, std::map<juce::String, float> extra = {});
    void addStarts (juce::PopupMenu&) const;
    void applyStart (int index);
    static constexpr int kStartIds = 100;
    void paintHeader (juce::Graphics&, juce::Rectangle<float>);
    juce::Colour shownColour() const;
    juce::String shownHotkeyAction() const;

    // Voix enregistrées
    void showVoiceMenu (const juce::String& uid, juce::Component& target);
    void saveNewVoice();
    void renameVoice (const juce::String& uid);
    void deleteVoice (const juce::String& uid);
    void exportVoice (const juce::String& uid);
    void shareVoice (const juce::String& uid);
    void importVoice();
    void editAppearance (const juce::String& uid);

    // Essai de voix, réglage automatique du volume (Naturel)
    void startVoiceTest();
    void syncVoiceTest();
    void startAutoLevel();
    void updateAutoLevel (float peak);
    void updateVerdict();

    AppContext& ctx;

    // Catalogue
    SearchField search { T ("Rechercher un effet") };
    Segments view;
    ListComboBox category { T ("catégories") };
    juce::StringArray categories, favourites, voiceUids;
    juce::Viewport cardsViewport;
    juce::Component cardsHolder;
    juce::OwnedArray<EffectCard> cards, voiceCards;
    FlatButton importCard { T ("Importer une voix"), icons::Ui::download };
    juce::Rectangle<int> titleArea, emptyArea;
    int shownCount = 0;
    juce::String emptyTitle, emptyText;
    FlatButton emptyButton { {}, icons::Ui::none };
    int hotkeyVersion = -1;

    // Inspecteur
    struct Body : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };
    juce::Rectangle<int> panel, header;
    bool shortPanel = false, lowPanel = false;   // inspecteur en petit ; en hauteur normale mais resserré (fenêtre de moins de 800)
    juce::Image ribbon;
    juce::Colour ribbonColour;
    FlatButton star { {}, icons::Ui::star, FlatButton::Look::ghost };
    FlatButton keyButton { {}, icons::Ui::keyboard, FlatButton::Look::ghost };
    FlatButton starts { T ("Points de départ"), icons::Ui::wand, FlatButton::Look::ghost };
    juce::Viewport bodyViewport;
    Body body;
    int shownIndex = -1, lastSecond = -2;
    juce::String shownUid;
    bool shownModified = false;
    juce::OwnedArray<ParamSlider> sliders;
    std::unique_ptr<ParamSlider> dosage, volume;
    std::unique_ptr<ChainEditor> chainEditor;                // « Mon effet » : la chaîne de briques
    ListComboBox secondBox { T ("effets") };
    int secondY = 0, dosageY = 0;

    FlatButton keep { T ("Garder cette voix"), icons::Ui::addVoice }, update { T ("Mettre à jour"), icons::Ui::save, FlatButton::Look::chosen };
    FlatButton import { T ("Importer"), icons::Ui::download }, reset { {}, icons::Ui::reset }, more { {}, icons::Ui::more };
    FlatButton compare { T ("Comparer"), icons::Ui::level };
    ProgressButton test { T ("Tester ma voix"), icons::Ui::mic, FlatButton::Look::primary };
    bool testWasPlaying = false;

    // Naturel : le volume est LE réglage (grand curseur, niveau envoyé, réglage automatique)
    bool volumeFirst = false;
    std::unique_ptr<SendMeter> sendMeter;
    FlatButton autoLevel { T ("Régler tout seul"), icons::Ui::wand };
    juce::Rectangle<int> volumeBlock, verdictArea;
    juce::String verdictText, autoMessage;
    juce::Colour verdictColour;
    bool autoMeasuring = false;
    double autoStart = 0, autoMessageAt = 0;
    std::vector<float> autoPeaks;

    std::unique_ptr<juce::FileChooser> chooser;
};
