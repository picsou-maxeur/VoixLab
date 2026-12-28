#include "MainComponent.h"
#include "Actions.h"
#include "ui/Splash.h"
#include <BinaryData.h>

class VoixLabApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "VoixLab"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return isSelfTest(); }

    void initialise (const juce::String& commandLine) override
    {
        if (isSelfTest()) { setApplicationReturnValue (selfTest() ? 0 : 3); quit(); return; }
        pendingImports = MainComponent::filesIn (commandLine);      // « Ouvrir avec VoixLab » sur une voix ou un pack
        startReduced = commandLine.contains (sysint::kTrayArgument);      // lancé par Windows au démarrage : discret
        // 1) L'écran de chargement d'abord : il s'affiche tout de suite
        openSplash (T ("Démarrage…"));
        // 2) on laisse Windows l'afficher, puis on construit le reste étape par étape
        juce::Timer::callAfterDelay (60, [this] { if (! offerPreviousVersion()) buildInterface(); });
    }

    static bool isSelfTest() { return juce::JUCEApplicationBase::getCommandLineParameters().trim() == update::kSelfTest; }

    /** Avant d'installer une mise à jour, le nouvel exe est lancé avec « --verifier » : le moteur, les données intégrées et
        les images marchent-ils sur ce PC ? Aucune fenêtre, aucun son, aucun réglage touché. */
    static bool selfTest()
    {
        std::vector<float> in (480), out (480);
        VoiceEngine v;
        v.selected = juce::jmax (0, v.indexOf ("gender"));
        v.prepare (48000.0, 480);
        float loudest = 0.0f;
        for (int block = 0; block < 100; ++block)
        {
            for (int i = 0; i < 480; ++i) in[(size_t) i] = 0.4f * (float) std::fmod ((block * 480 + i) * 150.0 / 48000.0, 1.0) - 0.2f;
            v.process (in.data(), out.data(), 480);
            for (float s : out) { if (! std::isfinite (s)) return false; loudest = juce::jmax (loudest, std::abs (s)); }
        }
        return loudest > 0.02f && loudest < 4.0f && juce::ImageFileFormat::loadFrom (BinaryData::ruban_assistant_png, (size_t) BinaryData::ruban_assistant_pngSize).isValid();
    }

    /** Une version fraîchement installée qui n'arrive pas au bout de son démarrage, deux fois de suite : on propose l'ancienne. */
    bool offerPreviousVersion()
    {
        juce::String from;
        const auto folder = Settings().getFolder();
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        if (update::countStart (folder, getApplicationVersion(), &from) < 3 || ! update::previousOf (exe).existsAsFile()) return false;
        juce::NativeMessageBox::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon).withTitle ("VoixLab")
            .withMessage (T ("VoixLab ") + getApplicationVersion() + T (" n'a pas réussi à démarrer deux fois de suite.\nRemettre la version ") + from + " ?")
            .withButton (T ("Oui, la remettre")).withButton (T ("Non, continuer")), [this, exe, folder] (int button)
        {
            update::confirmStart (folder);
            if (button != 0) { buildInterface(); return; }                 // 0 : Oui, le premier bouton
            const auto done = update::goBack (exe);
            juce::NativeMessageBox::showAsync (juce::MessageBoxOptions::makeOptionsOk (juce::MessageBoxIconType::InfoIcon, "VoixLab", done.wasOk() ? T ("C'est fait. Rouvre VoixLab.") : done.getErrorMessage()), [this] (int) { quit(); });
        });
        return true;
    }

    void openSplash (const juce::String& first)
    {
        if (! startReduced)
        {
            if (splashLook == nullptr) splashLook = std::make_unique<VoixLabLookAndFeel>();       // bonne police dès le premier dessin
            juce::LookAndFeel::setDefaultLookAndFeel (splashLook.get());
            splash = std::make_unique<SplashWindow> (getApplicationVersion());
        }
        startup::begin ([this] (const juce::String& s, float f) { if (splash != nullptr) splash->setStage (s, f, true); });
        startup::report (first, 0.05f);
    }

    /** Restauration d'une sauvegarde : tout est fermé (audio et fichiers), le travail se fait, puis VoixLab rouvre. */
    void rebuild (std::function<void()> between)
    {
        juce::MessageManager::callAsync ([this, between = std::move (between)]        // le clic en cours se termine d'abord
        {
            if (mainWindow == nullptr || ! mainWindow->isReady()) return;
            auto* mc = mainWindow->getMain();
            if (mc->getEngine().gate.has (CallGate::held)) mc->getSettings().set ("call.micMuted", true);     // touche tenue : le micro reste coupé
            tray = nullptr;
            mainWindow = nullptr;
            startReduced = false;
            openSplash (T ("Restauration…"));
            juce::Timer::callAfterDelay (60, [this, between] { if (between) between(); buildInterface(); });
        });
    }

    void buildInterface()
    {
        startup::report (T ("Recherche des cartes son…"), 0.15f);
        mainWindow = std::make_unique<MainWindow> (*this);                    // pas encore visible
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
            if (startReduced) mainWindow->startReduced();
            else              mainWindow->bringBack();
            startup::finish();
            if (auto* mc = mainWindow->getMain())
            {
                mc->openFiles (pendingImports);
                mc->afterStartup();
            }
            pendingImports.clear();
            juce::Timer::callAfterDelay (6000, [this] { if (mainWindow != nullptr) update::confirmStart (mainWindow->getMain()->getSettings().getFolder()); });
            if (splash != nullptr)
                splash->dismiss ([this] { juce::MessageManager::callAsync ([this] { splash = nullptr; }); });
        });
    }

    void shutdown() override
    {
        startup::finish();
        splash = nullptr;
        tray = nullptr;
        const auto install = mainWindow != nullptr ? mainWindow->getMain()->getInstaller() : nullptr;
        mainWindow = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        if (install) install();                 // plus rien ne tourne : le nouvel exe prend la place de celui-ci
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        const auto files = MainComponent::filesIn (commandLine);
        if (mainWindow == nullptr || ! mainWindow->isReady())        // encore en chargement
        {
            pendingImports.addArray (files);
            if (splash != nullptr) splash->toFront (true);
            startReduced = false;                                    // relancé à la main : on veut voir la fenêtre
            return;
        }
        mainWindow->bringBack();
        if (auto* mc = mainWindow->getMain()) mc->openFiles (files);
    }

    //==========================================================================
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (VoixLabApplication& a)
            : DocumentWindow (a.getApplicationName(), juce::Colour (0xff0e1014), DocumentWindow::allButtons), app (a)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (a.getApplicationVersion()), true);
            setResizable (true, true);
            getMain()->onWindowSettingsChanged = [this] { applySettings(); };
            getMain()->onCompactChanged = [this] { changeMode(); };
            getMain()->onRebuild = [this] (std::function<void()> fn) { app.rebuild (std::move (fn)); };
            getMain()->onStatusChanged = [this] (const CallStatus& s) { if (app.tray != nullptr) app.tray->show (s); };
            applySettings();

            // Dernière taille et position ; sinon au centre, sans dépasser de l'écran
            if (! restoreWindowStateFromString (getMain()->getSettings().getString ("win.state")))
                centreWithSize (getWidth(), getHeight());
            keepOnScreen();
            if (getMain()->getSettings().getBool ("win.compact", false)) getMain()->setCompact (true);
            // affichée seulement quand tout est prêt (voir VoixLabApplication::openAudio)
        }

        ~MainWindow() override { saveState(); }

        MainComponent* getMain() { return dynamic_cast<MainComponent*> (getContentComponent()); }
        bool isReady() const { return ready; }

        void bringBack()
        {
            const bool first = ! ready;
            ready = true;
            setVisible (true);
            if (isMinimised()) setMinimised (false);
            toFront (true);
            if (first) keepOnScreen();
        }

        /** Lancé par Windows : dans la zone de notification si l'option est active, sinon dans la barre des tâches. */
        void startReduced()
        {
            ready = true;
            if (app.tray != nullptr) return;
            setVisible (true);
            setMinimised (true);
        }

        void closeButtonPressed() override
        {
            saveState();
            if (app.tray == nullptr) { app.systemRequestedQuit(); return; }
            setVisible (false);
            auto& s = getMain()->getSettings();
            if (! s.getBool ("win.trayTold", false))
            {
                s.set ("win.trayTold", true);
                app.tray->showInfoBubble (T ("VoixLab reste actif"), T ("Ta voix passe toujours par VoixLab. Clic droit sur l'icône pour quitter."));
            }
        }

        /** Taille de l'interface et zone de notification (Réglages > Application). */
        void applySettings()
        {
            auto& s = getMain()->getSettings();
            auto& desktop = juce::Desktop::getInstance();
            const float now = desktop.getGlobalScaleFactor();
            const int percent = s.getInt ("ui.scale", 0);
            float scale = 1.0f;
            if (percent >= 70 && percent <= 200)
                scale = (float) percent / 100.0f;
            else if (auto* d = desktop.getDisplays().getPrimaryDisplay())
            {
                // Automatique : réduit un peu si l'écran est trop petit pour la fenêtre (portables)
                const auto area = d->userArea.toFloat() * now;
                scale = juce::jlimit (0.7f, 1.0f, juce::jmin (area.getWidth() / 1060.0f, area.getHeight() / 750.0f));
            }
            if (std::abs (scale - now) > 0.001f)
            {
                const int w = getWidth(), h = getHeight();
                desktop.setGlobalScaleFactor (scale);
                setSize (w, h);                 // même contenu visible, en plus grand ou plus petit
                keepOnScreen();
            }
            app.setTrayActive (s.getBool ("win.tray", false));
        }

    private:
        /** Vue complète ↔ mode compact : chacun garde sa taille et sa place. */
        void changeMode()
        {
            auto& s = getMain()->getSettings();
            const bool compact = getMain()->isCompact();
            setAlwaysOnTop (compact && s.getBool ("win.pin", false));
            if (compact == wasCompact) return;
            if (compact)
            {
                s.set ("win.state", getWindowStateAsString());
                wasCompact = true;
                if (isFullScreen()) setFullScreen (false);
                setLimits (CompactView::minW, CompactView::idealH, CompactView::maxW, CompactView::idealH);
                const auto p = juce::StringArray::fromTokens (s.getString ("win.compactPos"), " ", {});
                if (p.size() == 3) setBounds (p[0].getIntValue(), p[1].getIntValue(), p[2].getIntValue(), CompactView::idealH);
                else setBounds (getBounds().withSizeKeepingCentre (CompactView::idealW, CompactView::idealH));
            }
            else
            {
                saveCompact();
                wasCompact = false;
                setLimits (960, 620, 4000, 3000);
                if (! restoreWindowStateFromString (s.getString ("win.state"))) centreWithSize (1280, 800);
            }
            keepOnScreen();
        }
        /** Limites de la zone utile : le système, lui, compte aussi la barre de titre. */
        void setLimits (int minW, int minH, int maxW, int maxH)
        {
            juce::BorderSize<int> frame;
            if (const auto* p = getPeer()) if (const auto f = p->getFrameSizeIfPresent()) frame = *f;
            const int w = frame.getLeftAndRight(), h = frame.getTopAndBottom();
            setResizeLimits (minW + w, minH + h, maxW + w, maxH + h);
        }
        void saveCompact() { getMain()->getSettings().set ("win.compactPos", juce::String (getX()) + " " + juce::String (getY()) + " " + juce::String (getWidth())); }

        void keepOnScreen()
        {
            const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getBounds());
            if (d == nullptr) return;
            const auto area = d->userArea.withTrimmedTop (32).reduced (6, 6);         // barre de titre
            if (getMain()->isCompact())
            {
                setLimits (CompactView::minW, CompactView::idealH, CompactView::maxW, CompactView::idealH);
                setBounds (getBounds().withSize (juce::jlimit (CompactView::minW, CompactView::maxW, getWidth()), CompactView::idealH).constrainedWithin (area));
                return;
            }
            setLimits (juce::jmin (960, area.getWidth()), juce::jmin (620, area.getHeight()), 4000, 3000);
            if (isFullScreen()) return;
            setBounds (getBounds().withSize (juce::jmin (getWidth(), area.getWidth()), juce::jmin (getHeight(), area.getHeight()))
                                  .constrainedWithin (area));
        }

        void saveState()
        {
            if (! ready || getMain() == nullptr || isMinimised()) return;
            if (getMain()->isCompact()) saveCompact();
            else getMain()->getSettings().set ("win.state", getWindowStateAsString());
        }

        VoixLabApplication& app;
        bool ready = false, wasCompact = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

    //==========================================================================
    /** Icône à côté de l'horloge : VoixLab reste actif quand on ferme la fenêtre. */
    class Tray : public juce::SystemTrayIconComponent
    {
    public:
        explicit Tray (VoixLabApplication& a) : app (a)
        {
            show ({});
        }

        /** Un point rouge sur l'icône quand rien de ta voix ne part ; orange si quelque chose est débranché. */
        void show (const CallStatus& s)
        {
            const auto dot = ! s.voiceOpen || s.silent ? Theme::red : ! s.routeOk ? Theme::orange : juce::Colour();
            const auto text = "VoixLab" + (s.line.isNotEmpty() ? "  " + s.line : juce::String());
            if (dot != shownDot || ! drawn) { const auto icon = drawIcon (dot); setIconImage (icon, icon); shownDot = dot; drawn = true; }
            if (text != shownText) { setIconTooltip (text); shownText = text; }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            leftClick = ! e.mods.isPopupMenu();         // (au relâchement, Windows ne dit plus quel bouton c'était)
            if (! leftClick) showMenu();
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (std::exchange (leftClick, false) && app.mainWindow != nullptr) app.mainWindow->bringBack();
        }

    private:
        void showMenu()
        {
            auto* mc = app.mainWindow != nullptr ? app.mainWindow->getMain() : nullptr;
            if (mc == nullptr) return;
            const auto st = mc->getStatus();
            auto& prefs = mc->getSettings();
            const auto key = [mc] (const juce::String& label, const char* action) { const auto k = mc->keyOf (action); return k.isEmpty() ? label : label + "   (" + k + ")"; };
            juce::PopupMenu m;
            m.setLookAndFeel (&mc->getLookAndFeel());
            m.addSectionHeader (st.line);
            m.addItem (1, T ("Ouvrir VoixLab"));
            m.addSeparator();
            const bool muted = mc->getEngine().gate.has (CallGate::muted) || st.unsure, mini = prefs.getBool ("mini.on", false);
            m.addItem (2, key (T ("Couper mon micro"), actions::micMute), ! st.silent, muted);
            m.addItem (3, key (T ("Silence général"), actions::silence), true, st.silent);
            m.addItem (4, key (T ("Arrêter les sons"), actions::stopAll), st.canStop);
            m.addSeparator();
            m.addItem (5, T ("Effet de voix"), true, st.fxOn);
            m.addItem (6, T ("M'écouter"), true, st.listening);
            m.addItem (7, T ("Mini-fenêtre"), true, mini);
            m.addItem (8, T ("Laisser passer les clics"), mini, prefs.getBool ("mini.through", false));
            m.addSeparator();
            m.addItem (9, T ("Quitter"));
            juce::Process::makeForegroundProcess();
            auto& owner = app;
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [&owner] (int r)
            {
                auto* c = owner.mainWindow != nullptr ? owner.mainWindow->getMain() : nullptr;
                if (c == nullptr || r == 0) return;
                static const char* const run[] = { nullptr, nullptr, actions::micMute, actions::silence, actions::stopAll, actions::fxToggle, actions::monitor, actions::mini, actions::miniClicks };
                if (r == 1) owner.mainWindow->bringBack();
                else if (r == 9) owner.systemRequestedQuit();
                else c->runAction (run[r]);
            });
        }

        static juce::Image drawIcon (juce::Colour dot)
        {
            juce::Image img (juce::Image::ARGB, 32, 32, true);
            juce::Graphics g (img);
            const juce::Rectangle<float> r (0.5f, 0.5f, 31.0f, 31.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a66ff), 0, 0, juce::Colour (0xff3fa9ff), 32, 32, false));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (juce::Colours::white);
            const float h[] = { 8.0f, 15.0f, 21.0f, 12.0f, 17.0f };
            for (int i = 0; i < 5; ++i)
                g.fillRoundedRectangle (5.0f + (float) i * 4.8f, 16.0f - h[i] * 0.5f, 2.9f, h[i], 1.4f);
            if (! dot.isTransparent())
            {
                g.setColour (juce::Colour (0xff11141d));
                g.fillEllipse (18.0f, 18.0f, 14.0f, 14.0f);
                g.setColour (dot);
                g.fillEllipse (20.0f, 20.0f, 10.0f, 10.0f);
            }
            return img;
        }

        VoixLabApplication& app;
        bool leftClick = false, drawn = false;
        juce::Colour shownDot;
        juce::String shownText;
    };

    void setTrayActive (bool on)
    {
        if (on && tray == nullptr)
        {
            tray = std::make_unique<Tray> (*this);
            if (mainWindow != nullptr && mainWindow->getMain() != nullptr) tray->show (mainWindow->getMain()->getStatus());
        }
        if (! on) tray = nullptr;
    }

private:
    std::unique_ptr<VoixLabLookAndFeel> splashLook;
    std::unique_ptr<SplashWindow> splash;
    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<Tray> tray;
    bool startReduced = false;             // lancé par Windows à l'ouverture de session
    juce::StringArray pendingImports;      // voix à importer dès que la fenêtre est prête
};

START_JUCE_APPLICATION (VoixLabApplication)
