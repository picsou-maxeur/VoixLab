#pragma once

#include "AppContext.h"
#include "ui/Widgets.h"
#include "ui/EffectsPage.h"
#include "ui/SoundboardPage.h"
#include "ui/SettingsPage.h"
#include "ui/HotkeysPage.h"
#include "ui/Shell.h"
#include "ui/SetupAssistant.h"
#include "ui/MiniViews.h"

class MainComponent : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer, private juce::FocusChangeListener
{
public:
    /** Voix (.voixlab), packs (.voixpack), sauvegardes (.voixsave) ou sons : par glisser-déposer ou « Ouvrir avec ». */
    void openFiles (const juce::StringArray& paths, const juce::String& soundFolder = {});
    static juce::StringArray filesIn (const juce::String& commandLine);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override { fileDragMove (files, x, y); }
    void fileDragMove (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override            { setDropMessage ({}, {}); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void paintOverChildren (juce::Graphics&) override;

    explicit MainComponent (const juce::String& version);
    ~MainComponent() override;

    /** Ouvre le micro et la sortie enregistrés (appelé juste après la construction, pendant l'écran
        de chargement, pour pouvoir afficher chaque étape). */
    void startAudio();
    /** La fenêtre vient d'apparaître : assistant (première fois), recherche d'une nouvelle version. */
    void afterStartup();

    Settings& getSettings() { return settings; }
    AudioEngine& getEngine() { return engine; }
    void runAction (const juce::String& action) { handleAction (action); }
    /** Nouvelle version prête : à exécuter quand tout est fermé (vide : rien à installer). */
    std::function<juce::Result()> getInstaller() const { return updates.getInstaller (juce::File::getSpecialLocation (juce::File::currentExecutableFile), settings.getFolder()); }
    /** Taille de l'interface, zone de notification : réglé par la fenêtre (Main.cpp). */
    std::function<void()> onWindowSettingsChanged;
    /** Mode compact : la fenêtre change de taille et de limites (Main.cpp). */
    std::function<void()> onCompactChanged;
    bool isCompact() const { return compact; }
    void setCompact (bool);
    /** Fermer, faire ce travail, rouvrir (Main.cpp) : voir AppContext::rebuild. */
    std::function<void (std::function<void()>)> onRebuild;
    /** L'état de l'appel a changé (icône près de l'horloge). */
    std::function<void (const CallStatus&)> onStatusChanged;
    CallStatus getStatus() { return CallStatus::read (ctx); }
    juce::String keyOf (const juce::String& action) const { return hotkeys.getBinding (action).toDisplayString(); }

    bool keyPressed (const juce::KeyPress&) override;
    void paint (juce::Graphics&) override;
    void resized() override;

    // Sons de l'interface : un seul endroit décide quand jouer « survol » / « clic »
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    int holdDepth = 0;              // « effet en maintenant » en cours
    bool enabledBeforeHold = false;
    void timerCallback() override;
    void handleAction (const juce::String& action);
    void toggleMic();
    void toggleSilence();
    void holdMic (const juce::String& phase);
    void loadState();
    void saveHotkeys();
    void applyMonitor();
    void showPage (int index);
    void setDropMessage (const juce::String& title, const juce::String& text);
    juce::String dropTitle, dropText;      // affichés pendant qu'on glisse des fichiers sur la fenêtre
    juce::StringArray dragFiles;           // fichiers en train d'être glissés, et ce qu'ils contiennent (compté une seule fois)
    int dragVoices = 0, dragSounds = 0, dragPacks = 0;
    /** Relit l'état de l'appel et met à jour le bandeau et la barre d'état (tout de suite après une action). */
    void refreshStatus();

    VoixLabLookAndFeel lookAndFeel;
    Settings settings;
    AudioEngine engine;
    SoundLibrary library;
    HotkeyManager hotkeys;
    PresetManager presets { engine.voice, settings, hotkeys };
    UpdateChecker updates;
    Deck deck { engine, library, settings };
    AudioSetup audio { engine, settings };
    Profiles profiles { settings };
    AppContext ctx { engine, settings, hotkeys, library, presets, updates, deck, audio, profiles };
    const juce::String version;
    const bool firstRun;            // aucun réglage sur ce PC : on propose l'assistant

    CallBar bar { ctx };
    NavBar nav { ctx };
    StatusBar status { ctx };
    /** Zone où s'ouvrent les dialogues : tout, sauf le bandeau. */
    struct DialogArea : juce::Component { DialogArea() { setInterceptsMouseClicks (false, true); } } dialogArea;
    int tick = 0;

    static constexpr int numPages = 4;
    int currentPage = 0;
    void playHotkeySound (bool on, int effectIndex = -1);

    std::unique_ptr<EffectsPage> effectsPage;
    std::unique_ptr<SoundboardPage> soundboardPage;
    std::unique_ptr<SettingsPage> settingsPage;
    std::unique_ptr<HotkeysPage> hotkeysPage;
    std::unique_ptr<SetupAssistant> assistant;
    std::unique_ptr<CompactView> compactView;
    std::unique_ptr<MiniWindow> miniWindow;
    Toast toast;
    void layoutToast();
    void checkForUpdate();
    void applyLook (bool keep);
    void globalFocusChanged (juce::Component*) override;
    void loadMix();
    void loadBeeps();
    juce::String readPart (int part);
    void applyPart (int part, const juce::String&);
    void applyMini();
    bool compact = false;
    CallStatus lastStatus;

    juce::String describeAction (const juce::String& action);

    FullTextTip tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
