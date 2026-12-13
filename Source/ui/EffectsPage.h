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

/** Bouton « Tester ma voix » : enregistre 3 s de ce que les autres entendent, puis le rejoue dans ton casque. */
class VoiceTestButton : public juce::Button
{
public:
    enum class State { idle, recording, playing, unavailable };
    VoiceTestButton();
    void setState (State s, float progress);
    State getState() const { return state; }
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    State state = State::idle;
    float progress = 0.0f;
};

/**
    Page « Effets » :
      - en haut : recherche, filtres (dont les favoris et Mes voix) ;
      - à gauche : les effets en cartes compactes (icône, étoile, raccourci) ;
      - à droite : réglages de l'effet choisi, test de voix, combinaison, raccourci.
*/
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

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return std::make_unique<NoAutoFocusTraverser>(); }
    void visibilityChanged() override;

private:
    void showDetail (int index, bool force = false);
    void layoutCards();
    void applyFilter (bool animate);
    void refreshCombineBox();
    void toggleFavourite (int index);
    void saveFavourites();
    void startVoiceTest();

    void handleAsyncUpdate() override;

    AppContext& ctx;

    // Barre du haut
    SearchField search { T ("Chercher un effet…") };
    ChipBar chips;
    juce::StringArray categories;          // index 0 = Tous, 1 = Favoris, puis catégories
    juce::StringArray favourites;

    // Filtres : 0 = Tous, 1 = Favoris, 2 = Mes voix, puis les catégories d'effets
    static constexpr int kChipAll = 0, kChipFav = 1, kChipVoices = 2, kChipFirstCategory = 3;

    juce::Viewport cardsViewport;
    juce::Component cardsHolder;
    juce::OwnedArray<EffectCard> cards;

    // « Mes voix » (réglages enregistrés sous un nom)
    juce::OwnedArray<EffectCard> presetCards;      // même ordre que ctx.presets
    juce::StringArray presetUids;
    void rebuildPresetCards();
    void updatePresetBar();
    void layoutPresetBar();
    void refreshDetailValues();
    void showPresetMenu (const juce::String& uid, juce::Component& target, bool withImport);
    void promptSaveNew (juce::Component& near);
    void promptRename (const juce::String& uid, juce::Component& near);
    void deletePreset (const juce::String& uid);
    void exportPreset (const juce::String& uid);
    void sharePreset (const juce::String& uid);
    void showAppearance (const juce::String& uid, juce::Component& near);
    void importPreset();
    void layoutToast();
    juce::String shownPresetUid;
    bool shownModified = false;
    juce::Rectangle<int> presetBarArea;
    ActionButton saveButton   { icons::Ui::save, T ("Enregistrer comme voix"), Theme::accent, true };
    ActionButton importButton { icons::Ui::download, T ("Importer") };
    ActionButton updateButton { icons::Ui::save, T ("Mettre à jour"), Theme::accent, true };
    ActionButton saveAsButton { icons::Ui::plus, T ("Nouvelle voix") };
    ActionButton revertButton { icons::Ui::reset, T ("Annuler") };
    ActionButton menuButton   { icons::Ui::more, {} };
    ActionButton importCard   { icons::Ui::download, T ("Importer une voix (fichier .voixlab)") };
    std::unique_ptr<ChainEditor> chainEditor;       // « Mon effet » : la chaîne de briques
    Toast toast;
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::String emptyMessage;
    juce::Rectangle<int> emptyArea;

    // Panneau de droite (les réglages défilent si la fenêtre est trop petite)
    struct DetailContent : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };
    void layoutDetail (juce::Rectangle<int> area);
    juce::Viewport detailViewport;
    DetailContent detailContent;
    juce::Rectangle<int> detailArea, detailHeader, detailBottom;
    int shownIndex = -1;
    juce::OwnedArray<ParamSlider> sliders;
    std::unique_ptr<ParamSlider> dosageSlider, volumeSlider;
    std::unique_ptr<HotkeyButton> hotkeyButton;
    IconButton resetButton { icons::Ui::reset, T ("Remettre les curseurs de cet effet par défaut") };
    VoiceTestButton testButton;
    juce::String testMessage;
    bool testWasPlaying = false;
    ListComboBox combineBox;
    juce::Rectangle<int> combineCaption;
    int lastSecond = -2;

    // Effets dont le Volume est LE réglage (Naturel) : grand curseur en haut + niveau envoyé + réglage auto
    bool volumeFirst = false;
    std::unique_ptr<SendMeter> sendMeter;
    std::unique_ptr<IconButton> autoLevelButton;
    juce::Rectangle<int> verdictArea, volumeBlockArea;
    juce::String verdictText;
    juce::Colour verdictColour;
    bool autoMeasuring = false;
    double autoStartMs = 0, autoMessageAt = 0;
    std::vector<float> autoPeaks;
    juce::String autoMessage;
    void startAutoLevel();
    void updateAutoLevel (float peak);
    void updateVerdict();
};
