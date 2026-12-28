#pragma once

#include "Widgets.h"
#include "../AppContext.h"
#include "../Packs.h"

/** Textes courts de la soundboard : « 3,2 s », « 0:14 », « 3 sons ». */
namespace soundtext
{
juce::String seconds (double s, int decimals = 1);
juce::String clock (double s);
juce::String count (int n, const char* one, const char* many);
juce::String size (juce::int64 bytes);
/** Nom de dossier lisible : « Memes › FR », « Sans dossier » à la racine. */
juce::String folder (const juce::String& path);
}
/** Teinte stable d'un son (la même partout). */
juce::Colour soundColour (const juce::String& key);
/** Barres de la forme d'onde. done : part déjà jouée (0 … 1), -1 = tout en couleur. */
void drawBars (juce::Graphics&, const std::vector<float>& wave, juce::Rectangle<float> area, juce::Colour colour, float done = -1.0f, float from = 0.0f, float to = 1.0f,
               juce::Colour rest = juce::Colour (0xff4a5064), float step = 4.2f);

//==============================================================================
/** Forme d'onde du son choisi : deux poignées pour ne garder qu'une partie, les fondus et la position de lecture.
    Le fichier n'est jamais modifié. */
class WaveEditor : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveEditor (bool withFades = false);
    void setSound (const SoundPtr&, const SoundOptions&, juce::Colour, bool failed);
    void setPosition (float p, bool isPrivate);        // 0 … 1 dans le fichier, -1 = à l'arrêt
    std::function<void (const SoundOptions&, bool finished)> onChange;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum Handle { none = 0, startHandle, endHandle, fadeInHandle, fadeOutHandle };
    juce::Rectangle<float> waveArea() const { return getLocalBounds().toFloat().reduced (8.0f, 0.0f); }
    float toX (float where) const { const auto r = waveArea(); return r.getX() + r.getWidth() * where; }
    float fadeX (bool out) const;
    Handle at (juce::Point<float>) const;
    void change (bool finished);
    SoundPtr sound;
    SoundOptions o;
    const bool fades;
    float position = -1.0f;
    bool privately = false, unreadable = false;
    Handle dragging = none, hovered = none, focused = startHandle;
    juce::Colour colour;
};

//==============================================================================
/** Carte d'un son. Un clic la choisit, sans rien lancer ; le triangle, l'étoile et le casque sont des boutons à part. */
class SoundCard : public juce::Button
{
public:
    SoundCard();

    struct State
    {
        juce::String key, name, hotkey;
        juce::Colour colour;
        juce::Image image;
        bool favourite = false, loop = false, selected = false, missing = false, failed = false, blocked = false;
        bool loading = false, loadingPrivately = false;
        float call = -1.0f, headphones = -1.0f, where = 0.0f;      // progression, -1 = à l'arrêt
    };
    void show (const State&);
    void setWave (std::vector<float> w) { wave = std::move (w); repaint(); }
    bool hasWave() const { return ! wave.empty(); }
    const juce::String& getKey() const { return s.key; }
    bool isMissing() const { return s.missing; }

    FlatButton play, star, listen, locate;
    std::function<void()> onMenu, onDrag;

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    State s;
    std::vector<float> wave;
};

//==============================================================================
/** Réglages secondaires d'un son : hauteur, vitesse, découpe, raccourci, et le volume général. Dans le panneau de
    droite, ou dans un petit panneau quand la fenêtre est trop petite. */
class TuningPanel : public juce::Component
{
public:
    explicit TuningPanel (AppContext&);
    void show (const juce::String& key);
    void refresh();
    std::function<void()> onTrim;
    std::function<void()> onChanged;
    bool inPopover = false;
    static constexpr int preferredHeight = 254;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void change (const std::function<void (SoundOptions&)>&);
    AppContext& ctx;
    juce::String key;
    Switch link { T ("Lier hauteur et vitesse") };
    ParamSlider both, pitch, speed, master;
    FlatButton trim { T ("Découpe et fondus"), icons::Ui::sliders };
    std::unique_ptr<HotkeyButton> hotkey;
};

//==============================================================================
/**
    Page « Soundboard » : la bibliothèque (vues, dossiers, listes), les sons, et les réglages du son choisi.
    Quand une liste est ouverte, ses pistes et la lecture en cours prennent la place.
*/
class SoundboardPage : public juce::Component, public juce::DragAndDropContainer
{
public:
    explicit SoundboardPage (AppContext&);
    ~SoundboardPage() override;

    /** Reparcourt le dossier de sons. */
    void reload();
    /** Rafraîchit les états de lecture (appelé ~30 fois par seconde). */
    void sync();

    /** Ajoute des fichiers (glisser-déposer, bouton) dans un dossier de la bibliothèque. */
    void importFiles (const juce::StringArray& paths, const juce::String& targetFolder);
    /** Ouvre l'aperçu d'un pack reçu. */
    void openPack (const juce::File&);
    /** Dossier visé quand on lâche des fichiers à cet endroit de la page (position écran). */
    juce::String dropFolderAt (juce::Point<int> screenPos) const;
    /** Encadre dans la liste le dossier visé (active = on est en train de glisser des fichiers). */
    void showDropTarget (const juce::String& folderPath, bool active);
    void focusSearch() { search.grabKeyboardFocus(); }
    /** Sons du dossier ouvert (pour « un son au hasard »). */
    juce::StringArray getSoundsHere() const;
    /** Petit panneau : les sons en cours, chacun avec son arrêt. */
    void showActive (juce::Rectangle<int> anchor);
    /** Ouvre cette vue et relit les favoris (changement de profil). */
    void show (const juce::String& place);

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return std::make_unique<NoAutoFocusTraverser>(); }
    void visibilityChanged() override;

    /** Fichiers acceptés par la soundboard (sons, vidéos, dossiers, packs). */
    static bool isSoundFile (const juce::String& path);

private:
    class Library;
    class Grid;
    class PlaylistView;
    enum Sort { byName = 0, newest, manual };

    void applyFilter();
    void scheduleFilter();
    void refreshAfterRescan();
    void open (const juce::String& place);           // dossier, vue spéciale ou liste
    void select (const juce::String& key);
    void refreshInspector();
    SoundCard::State stateOf (const juce::String& key) const;
    bool isListOpen() const;

    // Actions
    void chooseFiles();
    void choosePack();
    void exportPack (packs::Export);
    void toggleRecording();
    void finishRecording();
    void showSoundMenu (const juce::String& key, juce::Component& target);
    void showFolderMenu (const juce::String& folderPath, juce::Component& target);
    void showListMenu (const juce::String& uid, juce::Component& target);
    void askRename (const juce::String& key);
    void askNewFolder (std::function<void (juce::String)> then = {});
    void askNewList (const juce::StringArray& withKeys = {});
    void moveSound (const juce::String& key, const juce::String& folderPath);
    void deleteSound (const juce::String& key);
    void locateSound (const juce::String& key);
    void relink (const juce::String& key, const juce::File&);
    void chooseImage (const juce::String& key);
    void renameFolder (const juce::String& folderPath, const juce::String& newName);
    void addFiles (const juce::StringArray& paths, const juce::String& target, bool keepTwins);
    bool canReorder() const;
    void setFavourite (const juce::String& key, bool);
    void dropInGrid (const juce::String& key, int index);
    void openTrim();
    void openOptions();

    AppContext& ctx;
    juce::String place, selectedKey, title;
    juce::StringArray keys;                          // sons affichés, dans l'ordre
    int shownCount = 0, filterToken = 0, rescanCountdown = 90, hotkeyVersion = -1, tick = 0;
    bool recording = false, wasBusy = false, shortPanel = false;
    struct Live { float call = -1.0f, headphones = -1.0f, where = 0.0f; };
    std::map<juce::String, Live> playing;            // sons en cours, relevés à chaque image

    std::unique_ptr<Library> library;
    juce::Viewport libraryViewport;
    FlatButton packButton { T ("Importer un pack"), icons::Ui::download };

    SearchField search { T ("Rechercher un son") };
    FlatButton add { T ("Ajouter un son"), icons::Ui::plus, FlatButton::Look::primary }, record { {}, icons::Ui::record }, options { {}, icons::Ui::sliders }, more { {}, icons::Ui::more };
    FlatButton shuffle { {}, icons::Ui::shuffle, FlatButton::Look::ghost };
    ListComboBox sort;
    std::unique_ptr<Grid> grid;
    struct ScrollView : juce::Viewport
    {
        std::function<void()> onScroll;
        void visibleAreaChanged (const juce::Rectangle<int>&) override { if (onScroll) onScroll(); }
    } gridViewport;
    FlatButton stopAll { T ("Arrêter les sons"), icons::Ui::stop };
    /** « Arrêter les sons [F7] », ou « 2 sons en cours [F7] ». */
    struct KeyedButton : FlatButton
    {
        KeyedButton() : FlatButton ({}, icons::Ui::keyboard, Look::ghost) { setFontSize (13.0f, 600); }
        int idealWidth() const { return getIdealWidth (12) + (pill.isEmpty() ? 0 : juce::roundToInt (juce::jmax (30.0f, Theme::widthOf (Theme::type (12.0f, 600), pill) + 18.0f)) + 12); }
        void paintButton (juce::Graphics&, bool over, bool down) override;
        juce::String pill;
    } active;
    juce::Rectangle<int> titleArea, footArea, emptyArea, libraryPanel, panel;
    FlatButton emptyButton { {}, icons::Ui::none };
    juce::String emptyTitle, emptyText, dragHint;

    // Son choisi
    FlatButton star { {}, icons::Ui::star, FlatButton::Look::ghost }, dots { {}, icons::Ui::more, FlatButton::Look::ghost };
    WaveEditor wave;
    FlatButton play { T ("Jouer"), icons::Ui::play, FlatButton::Look::primary }, listen { T ("Écouter"), icons::Ui::headphones }, loop { {}, icons::Ui::loop };
    ParamSlider volume;
    TuningPanel tuning;
    FlatButton montage { T ("Montage et raccourci"), icons::Ui::sliders };
    std::unique_ptr<PlaylistView> list;

    std::unique_ptr<juce::FileChooser> chooser;
};
