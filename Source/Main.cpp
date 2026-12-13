#include "MainComponent.h"
#include "ui/Splash.h"

class VoixLabApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "VoixLab"; }
    const juce::String getApplicationVersion() override { return "1.12.2"; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String& commandLine) override
    {
        pendingImports = MainComponent::presetFilesIn (commandLine);      // « Ouvrir avec VoixLab » sur un .voixlab
        // 1) L'écran de chargement d'abord : il s'affiche tout de suite
        splash = std::make_unique<SplashWindow> (getApplicationVersion());
        startup::begin ([this] (const juce::String& s, float f) { if (splash != nullptr) splash->setStage (s, f, true); });
        startup::report (T ("Démarrage…"), 0.05f);
        // 2) on laisse Windows l'afficher, puis on construit le reste étape par étape
        juce::Timer::callAfterDelay (60, [this] { buildInterface(); });
    }

    void buildInterface()
    {
        startup::report (T ("Recherche des cartes son…"), 0.15f);
        mainWindow = std::make_unique<MainWindow> (getApplicationName());     // pas encore visible
        juce::MessageManager::callAsync ([this] { openAudio(); });
    }

    void openAudio()
    {
        if (mainWindow == nullptr) return;
        if (auto* mc = mainWindow->getMain())
            mc->startAudio();                                                   // micro + CABLE (étapes affichées)
        startup::report (T ("Prêt !"), 1.0f);
        juce::Timer::callAfterDelay (150, [this]
        {
            if (mainWindow == nullptr) return;
            mainWindow->setVisible (true);
            mainWindow->toFront (true);
            startup::finish();
            if (auto* mc = mainWindow->getMain())
                mc->importPresetFiles (pendingImports);
            pendingImports.clear();
            if (splash != nullptr)
                splash->dismiss ([this] { juce::MessageManager::callAsync ([this] { splash = nullptr; }); });
        });
    }

    void shutdown() override
    {
        startup::finish();
        splash = nullptr;
        mainWindow = nullptr;
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        const auto files = MainComponent::presetFilesIn (commandLine);
        if (! files.isEmpty())
        {
            if (mainWindow != nullptr && mainWindow->isVisible())
            {
                if (auto* mc = mainWindow->getMain()) mc->importPresetFiles (files);
            }
            else
                pendingImports.addArray (files);
        }
        if (mainWindow != nullptr && ! mainWindow->isVisible() && splash != nullptr)
        {
            splash->toFront (true);          // encore en chargement : on remontre l'écran de chargement
            return;
        }
        if (mainWindow != nullptr)
        {
            mainWindow->setMinimised (false);
            mainWindow->toFront (true);
        }
    }

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, juce::Colour (0xff0e1014), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (1020, 700, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            // affichée seulement quand tout est prêt (voir VoixLabApplication::openAudio)
        }

        MainComponent* getMain() { return dynamic_cast<MainComponent*> (getContentComponent()); }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<SplashWindow> splash;
    std::unique_ptr<MainWindow> mainWindow;
    juce::StringArray pendingImports;      // voix à importer dès que la fenêtre est prête
};

START_JUCE_APPLICATION (VoixLabApplication)
