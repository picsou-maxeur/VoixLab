#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/**
    Page « Soundboard » :
      - à gauche : les sous-dossiers du dossier Sons (= catégories) ;
      - au centre : recherche floue + tuiles des sons ;
      - à droite : réglages du son sélectionné (volume, boucle, raccourci).
*/
class SoundboardPage : public juce::Component
{
public:
    explicit SoundboardPage (AppContext&);
    ~SoundboardPage() override;

    /** Reparcourt le dossier de sons. */
    void reload();
    /** Lance / arrête un son (utilisé aussi par les raccourcis). */
    void toggleSound (const juce::String& key);
    void stopAll();
    /** Rafraîchit les états de lecture (appelé ~30 fois par seconde). */
    void sync();

    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return std::make_unique<NoAutoFocusTraverser>(); }
    void visibilityChanged() override;

private:
    class FolderList;

    void applyFilter();
    void scheduleFilter();
    void refreshAfterRescan();
    void setFolder (const juce::String& folderPath);
    void select (const juce::String& key);
    void layoutTiles();
    void updateDetail();

    AppContext& ctx;
    juce::String selectedKey, currentFolder, statusMessage, resultText;
    int filterToken = 0, appliedToken = 0;
    juce::Rectangle<int> statusArea;
    int rescanCountdown = 90;
    bool searchWasFocused = false;

    // Barre d'outils
    juce::TextButton openFolderButton, refreshButton, stopAllButton;
    PillButton hearButton { T ("Sons dans mon casque"), T ("Sons dans mon casque"), Theme::accent };
    std::unique_ptr<ParamSlider> masterSlider;
    PillButton normaliseButton { T ("Volume égalisé"), T ("Volume égalisé"), Theme::green };
    std::unique_ptr<HotkeyButton> stopAllHotkey;

    // Dossiers
    std::unique_ptr<FolderList> folderList;
    juce::Viewport folderViewport;
    juce::Rectangle<int> folderArea;

    // Recherche + grille
    SearchField searchBox { T ("Rechercher un son…  (même approximatif, fautes acceptées)") };
    juce::Rectangle<int> resultArea;
    juce::Viewport tilesViewport;
    juce::Component tilesHolder;
    juce::OwnedArray<SoundTile> tiles;
    std::map<juce::String, std::vector<float>> waveCache;   // mini formes d'onde (calculées une fois par son)

    // Détail du son sélectionné
    juce::Rectangle<int> detailArea, toolbarArea;
    std::unique_ptr<ParamSlider> volumeSlider;
    PillButton loopButton { T ("Lecture en boucle"), T ("Lecture en boucle"), Theme::accent };
    std::unique_ptr<HotkeyButton> soundHotkey;
    juce::TextButton playButton;
};
