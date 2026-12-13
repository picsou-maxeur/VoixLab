#pragma once

#include "AppContext.h"
#include "ui/Widgets.h"
#include "ui/EffectsPage.h"
#include "ui/SoundboardPage.h"
#include "ui/SettingsPage.h"
#include "ui/HotkeysPage.h"
#include "ui/MonitorControls.h"

class MainComponent : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    /** Importe des voix (.voixlab) : glisser-déposer sur la fenêtre, « Ouvrir avec VoixLab »… */
    void importPresetFiles (const juce::StringArray& paths);
    static juce::StringArray presetFilesIn (const juce::String& commandLine);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override            { dropHover = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void paintOverChildren (juce::Graphics&) override;

    MainComponent();
    ~MainComponent() override;

    /** Ouvre le micro et la sortie enregistrés (appelé juste après la construction, pendant l'écran
        de chargement, pour pouvoir afficher chaque étape). */
    void startAudio();

    void paint (juce::Graphics&) override;
    void resized() override;

    // Sons de l'interface : un seul endroit décide quand jouer « survol » / « clic »
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    int holdDepth = 0;              // « maintenir pour activer » en cours
    bool enabledBeforeHold = false;
    void timerCallback() override;
    void handleAction (const juce::String& action);
    void loadState();
    void saveHotkeys();
    void applyMonitor();
    void showPage (int index);
    bool dropHover = false;
    void syncHeader();

    VoixLabLookAndFeel lookAndFeel;
    Settings settings;
    AudioEngine engine;
    SoundLibrary library;
    HotkeyManager hotkeys;
    PresetManager presets { engine.voice, settings, hotkeys };
    AppContext ctx { engine, settings, hotkeys, library, presets, {}, {} };

    // En-tête
    PillButton fxButton      { T ("Effet activé"), T ("Effet coupé"), Theme::accent };
    PillButton monitorButton { T ("M'écouter"),    T ("M'écouter"),   Theme::green };
    LevelMeter inMeter, outMeter;

    /** Petit bouton « réglages de l'écoute » à côté de M'écouter. */
    struct MixerButton : juce::Button
    {
        MixerButton() : juce::Button ("mixer") { setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (false); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const float hov = anim::follow (*this, "hov", over ? 1.0f : 0.0f, 150.0f);
            auto r = getLocalBounds().toFloat().reduced (2.0f + (down ? 1.0f : 0.0f));
            Theme::drawGlow (g, r, r.getHeight() * 0.5f, Theme::green, 0.35f * hov, 6.0f);
            g.setColour (Theme::panel2.interpolatedWith (Theme::panel3, hov));
            g.fillEllipse (r);
            g.setColour (Theme::border.brighter (0.3f * hov));
            g.drawEllipse (r, 1.0f);
            // trois curseurs de table de mixage (ils bougent un peu au survol)
            const float cx = r.getCentreX(), cy = r.getCentreY();
            const float knob[] = { -3.5f, 3.0f, -1.0f };
            const float knob2[] = { 2.5f, -3.0f, 3.5f };
            for (int i = 0; i < 3; ++i)
            {
                const float x = cx + (float) (i - 1) * 5.5f;
                const float k = knob[i] + (knob2[i] - knob[i]) * hov;
                g.setColour (Theme::textDim);
                g.drawLine (x, cy - 7.0f, x, cy + 7.0f, 1.4f);
                g.setColour (Theme::text.interpolatedWith (juce::Colours::white, hov));
                g.fillRoundedRectangle (x - 2.5f, cy + k - 1.5f, 5.0f, 3.0f, 1.0f);
            }
        }
    } mixerButton;
    juce::Rectangle<int> headerArea, metersArea, logoArea, statusArea;
    float logoLevel = 0.0f, logoPhase = 0.0f;
    juce::String statusText;
    bool statusOk = true;
    int tick = 0;

    // Onglets
    static constexpr int numPages = 4;
    SegmentedTabs tabs;
    int currentPage = 0;
    void playHotkeySound (bool on, int effectIndex = -1);

    std::unique_ptr<EffectsPage> effectsPage;
    std::unique_ptr<SoundboardPage> soundboardPage;
    std::unique_ptr<SettingsPage> settingsPage;
    std::unique_ptr<HotkeysPage> hotkeysPage;

    juce::String describeAction (const juce::String& action);

    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
