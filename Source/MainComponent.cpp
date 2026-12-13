#include "MainComponent.h"
#include "ui/Splash.h"

MainComponent::MainComponent()
{
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    setLookAndFeel (&lookAndFeel);

    uisound::setPlayer (&engine.uiSounds);
    ctx.saveHotkeys  = [this] { saveHotkeys(); };
    ctx.applyMonitor = [this] { applyMonitor(); };
    hotkeys.describeAction = [this] (const juce::String& a) { return describeAction (a); };

    startup::report (T ("Chargement des effets et de tes réglages…"), 0.4f);
    loadState();

    startup::report (T ("Préparation de l'interface…"), 0.55f);
    effectsPage    = std::make_unique<EffectsPage> (ctx);
    soundboardPage = std::make_unique<SoundboardPage> (ctx);
    settingsPage   = std::make_unique<SettingsPage> (ctx);
    hotkeysPage    = std::make_unique<HotkeysPage> (ctx);
    addChildComponent (*effectsPage);
    addChildComponent (*soundboardPage);
    addChildComponent (*hotkeysPage);
    addChildComponent (*settingsPage);
    hotkeys.onBindingsChanged = [this] { if (hotkeysPage) hotkeysPage->bindingsChanged(); };
    presets.onChanged = [this]
    {
        if (effectsPage) effectsPage->presetsChanged();
        if (hotkeysPage) hotkeysPage->bindingsChanged();     // noms des voix dans la liste des raccourcis
    };

    // En-tête
    fxButton.setToggleState (engine.voice.enabled.load(), juce::dontSendNotification);
    fxButton.setTooltip (T ("Active ou coupe l'effet de voix (ta voix reste transmise)"));
    fxButton.onClick = [this]
    {
        engine.voice.enabled = fxButton.getToggleState();
        settings.set ("fx.enabled", fxButton.getToggleState());
    };
    addAndMakeVisible (fxButton);

    monitorButton.setToggleState (engine.monitorEnabled.load(), juce::dontSendNotification);
    monitorButton.setTooltip (T ("T'entendre dans ton casque"));
    monitorButton.onClick = [this]
    {
        engine.monitorEnabled = monitorButton.getToggleState();
        applyMonitor();
    };
    addAndMakeVisible (monitorButton);

    mixerButton.setTooltip (T ("Réglages de l'écoute : volume de ta voix, des sons, protection des oreilles"));
    mixerButton.getProperties().set ("noClickSound", true);
    mixerButton.onClick = [this]
    {
        uisound::play (UiSound::popup);
        auto popup = std::make_unique<MonitorPopup> (ctx);
        juce::CallOutBox::launchAsynchronously (std::move (popup), mixerButton.getScreenBounds(), nullptr);
    };
    addAndMakeVisible (mixerButton);

    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    tabs.addTab (T ("Effets"), icons::Ui::wand);
    tabs.addTab (T ("Soundboard"), icons::Ui::grid);
    tabs.addTab (T ("Raccourcis"), icons::Ui::keyboard);
    tabs.addTab (T ("Réglages"), icons::Ui::gear);
    tabs.onChange = [this] (int i) { showPage (i); };
    addAndMakeVisible (tabs);

    hotkeys.onAction = [this] (const juce::String& a) { handleAction (a); };
    hotkeys.shouldIgnore = []
    {
        // Pas de raccourci pendant que tu écris dans un champ de texte de VoixLab
        return juce::Process::isForegroundProcess()
            && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr;
    };

    // Les boutons ne prennent pas le focus clavier : sinon, quand tu tapes un raccourci
    // (ex. Espace) avec la fenêtre au premier plan, le dernier bouton cliqué serait activé.
    std::function<void (juce::Component&)> noFocus = [&noFocus] (juce::Component& c)
    {
        if (auto* b = dynamic_cast<juce::Button*> (&c))
            b->setWantsKeyboardFocus (false);
        for (auto* child : c.getChildren())
            noFocus (*child);
    };
    noFocus (*this);

    // Sons de l'interface (dans le casque / la sortie par défaut, jamais vers Discord)
    engine.uiSounds.enabled       = settings.getBool ("ui.sounds", true);
    engine.uiSounds.hoverEnabled  = settings.getBool ("ui.hover", true);
    engine.uiSounds.hotkeyEnabled = settings.getBool ("ui.hotkeySound", true);
    engine.uiSounds.volume        = juce::jlimit (0.0f, 1.0f, settings.getFloat ("ui.volume", 0.6f));
    engine.uiSounds.setPreferredOutput (settings.getString ("monitor.device"));

    addMouseListener (this, true);   // pour les sons de survol / clic de tous les éléments

    currentPage = -1;
    showPage (0);
    setSize (1180, 760);
    startTimerHz (30);
}

void MainComponent::startAudio()
{
    // Ouverture des périphériques audio (micro -> CABLE Input par défaut), étape par étape à l'écran
    engine.onOpening = [] (int kind, const juce::String& name)
    {
        if (kind == 0) startup::report (T ("Ouverture de la sortie « ") + name + T (" »…"), 0.7f);
        else if (kind == 1) startup::report (T ("Ouverture du micro « ") + name + T (" »…"), 0.82f);
        else startup::report (T ("Ouverture du casque « ") + name + T (" »…"), 0.92f);
    };
    settingsPage->openSavedDevices();
    engine.onOpening = nullptr;
}

MainComponent::~MainComponent()
{
    stopTimer();
    removeMouseListener (this);
    uisound::setPlayer (nullptr);
    hotkeys.onBindingsChanged = nullptr;
    hotkeys.describeAction = nullptr;
    presets.onChanged = nullptr;
    settings.saveNow();
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

//==============================================================================
void MainComponent::loadState()
{
    // Connexion qui lag : retour aux curseurs de la v1.11.1 après le détour de la v1.12
    if (! settings.has (fxKey ("lag", "conn")))
    {
        std::map<juce::String, float> p;
        for (auto* id : { "drops", "droplen", "quality", "catchup", "style" })
            if (settings.has (fxKey ("lag", id))) p[id] = settings.getFloat (fxKey ("lag", id), 0.5f);
        if (! p.empty())
        {
            PresetManager::migrateParams ("lag", p);
            for (auto* id : { "drops", "droplen", "quality", "catchup", "style" }) settings.remove (fxKey ("lag", id));
            for (auto& [id, v] : p) settings.set (fxKey ("lag", id), v);
        }
    }

    // Curseurs de chaque effet
    auto& voice = engine.voice;
    for (int i = 0; i < voice.getNumEffects(); ++i)
    {
        auto& fx = voice.getEffect (i);
        for (int p = 0; p < fx.getNumParams(); ++p)
            fx.setParam (p, settings.getFloat (fxKey (fx.getId(), fx.getSpec (p).id), fx.getSpec (p).defaultValue));
        fx.dosage = juce::jlimit (0.0f, 1.0f, settings.getFloat (fxKey (fx.getId(), "dosage"), 1.0f));
        fx.volume = juce::jlimit (0.0f, 1.0f, settings.getFloat (fxKey (fx.getId(), "volume"), 0.5f));
        loadEffectExtraState (settings, fx);          // ex. la chaîne de « Mon effet »
    }

    const int sel = voice.indexOf (settings.getString ("fx.selected", "natural"));
    voice.selected = sel >= 0 ? sel : 0;
    voice.enabled  = settings.getBool ("fx.enabled", true);
    const int second = voice.indexOf (settings.getString ("fx.second"));
    voice.secondary = (second >= 0 && second != voice.selected.load()) ? second : -1;

    engine.micChannelMode = juce::jlimit (0, 3, settings.getInt ("audio.micChannel", 0));

    // Écoute (toujours coupée au démarrage pour éviter les surprises)
    engine.monitorEnabled = false;
    engine.monitorMode    = juce::jlimit (0, 1, settings.getInt ("monitor.mode", AudioEngine::withEffect));
    engine.monitorVolume  = juce::jlimit (0.0f, 1.0f, settings.getFloat ("monitor.volume", 0.8f));
    engine.monitorSounds  = settings.getBool ("monitor.sounds", true);
    engine.monitorVoiceVolume  = juce::jlimit (0.0f, 2.0f, settings.getFloat ("monitor.voiceVol", 1.0f));
    engine.monitorSoundsVolume = juce::jlimit (0.0f, 2.0f, settings.getFloat ("monitor.soundsVol", 1.0f));
    engine.monitorProtect      = settings.getBool ("monitor.protect", true);
    engine.monitorCeilingDb    = juce::jlimit (-30.0f, 0.0f, settings.getFloat ("monitor.ceiling", -6.0f));

    // Soundboard
    engine.sounds.masterGain = juce::jlimit (0.0f, 3.0f, settings.getFloat ("sb.master", 0.8f));
    engine.sounds.normalise  = settings.getBool ("sb.normalise", true);
    library.setFolder (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                           .getChildFile ("VoixLab").getChildFile ("Sons"));

    // Raccourcis (le mode troll a été retiré en v1.12 : son raccourci est oublié)
    settings.remove ("hk.troll.toggle");
    settings.remove ("troll.mode");
    settings.remove ("troll.interval");
    for (auto& key : settings.keysStartingWith ("hk."))
        hotkeys.setBinding (key.substring (3), Hotkey::parse (settings.getString (key)));
    hotkeys.setBlockKeys (settings.getBool ("hotkeys.block", false));

    // Mes voix (après les effets : la voix active reprend ses réglages)
    presets.load();
}

juce::String MainComponent::describeAction (const juce::String& action)
{
    if (action.startsWith ("fx.select."))
    {
        const int i = engine.voice.indexOf (action.fromFirstOccurrenceOf ("fx.select.", false, false));
        return T ("Effet : ") + (i >= 0 ? engine.voice.getEffect (i).getName() : action);
    }
    if (action.startsWith ("sb.play."))
    {
        const auto key = action.fromFirstOccurrenceOf ("sb.play.", false, false);
        if (auto* e = library.find (key))
            return T ("Son : ") + e->displayName + (e->folder.isNotEmpty() ? T ("  (") + e->folder.replace ("/", T (" › ")) + ")" : juce::String());
        return T ("Son : ") + key + T ("  (fichier introuvable)");
    }
    if (PresetManager::isPresetAction (action))
    {
        if (auto* p = presets.find (PresetManager::uidFromAction (action)))
            return T ("Ma voix : ") + p->name;
        return T ("Ma voix (supprimée)");
    }
    if (action == "fx.toggle")      return T ("Activer / couper l'effet");
    if (action == "hold.fx")        return T ("Maintenir pour activer l'effet");
    if (action == "monitor.toggle") return T ("M'écouter on / off");
    if (action == "sb.stopall")     return T ("Stop tous les sons");
    return action;
}

void MainComponent::saveHotkeys()
{
    for (auto& key : settings.keysStartingWith ("hk."))
        settings.remove (key);
    for (auto& [action, key] : hotkeys.getAll())
        settings.set ("hk." + action, key.serialise());
}

void MainComponent::applyMonitor()
{
    if (engine.monitorEnabled.load())
    {
        const auto err = engine.openMonitor (settings.getString ("monitor.device"));
        if (err.isNotEmpty())
            juce::Logger::writeToLog ("Monitor : " + err);
    }
    else
    {
        engine.openMonitor ({});
    }
}

//==============================================================================
void MainComponent::handleAction (const juce::String& action)
{
    auto& voice = engine.voice;

    if (action == "fx.toggle")
    {
        voice.enabled = ! voice.enabled.load();
        settings.set ("fx.enabled", voice.enabled.load());
        playHotkeySound (voice.enabled.load());
    }
    else if (action == "monitor.toggle")
    {
        engine.monitorEnabled = ! engine.monitorEnabled.load();
        applyMonitor();
        playHotkeySound (engine.monitorEnabled.load());
    }
    else if (action.startsWith ("fx.select."))
    {
        const int idx = voice.indexOf (action.fromFirstOccurrenceOf ("fx.select.", false, false));
        if (idx < 0) return;

        // Raccourci de l'effet déjà actif = retour à la voix normale. (Si une de tes voix basée sur
        // cet effet est active, le raccourci de l'effet ramène à l'effet « de base ».)
        if (voice.selected.load() == idx && voice.enabled.load() && ! presets.hasActive())
        {
            voice.enabled = false;
            playHotkeySound (false);
        }
        else
        {
            presets.selectEffect (idx);
            voice.enabled = true;
            playHotkeySound (true, idx);
        }
        settings.set ("fx.enabled", voice.enabled.load());
    }
    else if (PresetManager::isPresetAction (action))
    {
        const auto uid = PresetManager::uidFromAction (action);
        auto* p = presets.find (uid);
        if (p == nullptr) return;
        // Raccourci de la voix déjà active = retour à la voix normale.
        if (presets.getActiveUid() == uid && voice.enabled.load())
        {
            voice.enabled = false;
            settings.set ("fx.enabled", false);
            playHotkeySound (false);
        }
        else if (presets.apply (uid))
            playHotkeySound (true, voice.indexOf (p->main.effectId));
    }
    else if (action == "hold.fx:down")
    {
        // Effet actif tant que la touche est enfoncée ; au relâchement on revient à l'état d'avant
        // (si l'effet était déjà activé, il le reste).
        if (holdDepth++ == 0)
            enabledBeforeHold = voice.enabled.load();
        voice.enabled = true;
    }
    else if (action == "hold.fx:up")
    {
        if (holdDepth > 0 && --holdDepth == 0)
            voice.enabled = enabledBeforeHold;
    }
    else if (action == "sb.stopall")
    {
        soundboardPage->stopAll();
    }
    else if (action.startsWith ("sb.play."))
    {
        soundboardPage->toggleSound (action.fromFirstOccurrenceOf ("sb.play.", false, false));
    }

    syncHeader();
}

void MainComponent::playHotkeySound (bool on, int effectIndex)
{
    if (! engine.uiSounds.hotkeyEnabled.load()) return;
    if (on && effectIndex >= 0)
        uisound::play (UiSound::select, 1.25f, effectNote (effectIndex));   // la note de l'effet : tu sais lequel est passé
    else
        uisound::play (on ? UiSound::hotkeyOn : UiSound::hotkeyOff);
}

//==============================================================================
static bool isHoverable (juce::Component* c)
{
    if (c == nullptr || ! c->isEnabled()) return false;
    if (dynamic_cast<juce::Button*> (c) != nullptr) return true;
    if (dynamic_cast<juce::ComboBox*> (c) != nullptr) return true;
    if (dynamic_cast<Card*> (c) != nullptr) return true;
    if (dynamic_cast<HotkeyButton*> (c) != nullptr) return true;
    return false;
}

void MainComponent::mouseEnter (const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    if (c == nullptr || c == this) return;
    if (! isHoverable (c) && c->getParentComponent() != nullptr && dynamic_cast<juce::ComboBox*> (c->getParentComponent()) != nullptr)
        c = c->getParentComponent();
    if (isHoverable (c))
        uisound::play (UiSound::hover);
}

void MainComponent::mouseUp (const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    if (c == this)
    {
        // clic sur le statut des périphériques : direction Réglages
        if (statusArea.contains (e.getPosition()) && currentPage != 3)
        {
            uisound::play (UiSound::tab);
            showPage (3);
        }
        return;
    }
    if (c == nullptr || ! c->getLocalBounds().contains (e.getPosition())) return;
    if (auto* b = dynamic_cast<juce::Button*> (c))
    {
        if (! b->isEnabled() || dynamic_cast<PillButton*> (b) != nullptr || dynamic_cast<VoiceTestButton*> (b) != nullptr
            || dynamic_cast<CrossButton*> (b) != nullptr || (bool) b->getProperties()["noClickSound"])
            return;
        uisound::play (UiSound::click);
    }
}

void MainComponent::syncHeader()
{
    if (fxButton.getToggleState() != engine.voice.enabled.load())
        fxButton.setToggleState (engine.voice.enabled.load(), juce::dontSendNotification);
    if (monitorButton.getToggleState() != engine.monitorEnabled.load())
        monitorButton.setToggleState (engine.monitorEnabled.load(), juce::dontSendNotification);
}

void MainComponent::timerCallback()
{
    inMeter.pushPeak (engine.takeInputPeak());
    outMeter.pushPeak (engine.takeOutputPeak());

    // Logo : les barres suivent ta voix
    const float target = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (inMeter.getLevel(), -60.0f) + 60.0f) / 50.0f);
    if (std::abs (target - logoLevel) > 0.01f || target > 0.02f)
    {
        logoLevel += (target - logoLevel) * 0.45f;
        logoPhase += 0.32f;
        repaint (logoArea);
    }

    // Statut des périphériques (cliquable : emmène dans Réglages)
    if (++tick % 15 == 0)
    {
        const auto problem = engine.getDeviceProblem();
        const bool ok = engine.isMainRunning() && problem.isEmpty();
        const auto txt = ok ? engine.getCurrentInputName().upToFirstOccurrenceOf (" (", false, false) + T ("  →  ") + engine.getCurrentOutputName().upToFirstOccurrenceOf (" (", false, false)
                            : (problem.isNotEmpty() ? problem.upToFirstOccurrenceOf ("\n", false, false) : T ("Audio coupé : choisis ton micro et ta sortie dans Réglages"));
        if (txt != statusText || ok != statusOk) { statusText = txt; statusOk = ok; repaint (statusArea); repaint (headerArea); }
        engine.uiSounds.setPreferredOutput (settings.getString ("monitor.device"));
    }

    hotkeys.updateBlockerState();
    syncHeader();
    // seule la page affichée se met à jour à chaque image (les autres : 3 fois par seconde)
    const bool slow = tick % 10 == 0;
    if (currentPage == 0 || slow) effectsPage->sync();
    if (currentPage == 1 || slow) soundboardPage->sync();
    if (currentPage == 3 || slow) settingsPage->sync();
}

void MainComponent::showPage (int index)
{
    const bool changed = index != currentPage;
    currentPage = index;
    // Personne ne garde le focus clavier par défaut (sinon la recherche « avalerait » les raccourcis)
    setWantsKeyboardFocus (true);
    grabKeyboardFocus();
    juce::Component* pages[] = { effectsPage.get(), soundboardPage.get(), hotkeysPage.get(), settingsPage.get() };
    for (int i = 0; i < numPages; ++i)
        pages[i]->setVisible (i == index);
    tabs.setSelected (index);
    if (index == 0) effectsPage->sync();
    if (index == 1) soundboardPage->sync();
    if (index == 3) settingsPage->sync();
    if (changed)
        anim::fadeIn (*pages[index], 230.0f, 12.0f);   // la page arrive en fondu, en montant un peu
    repaint();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    // Fond : dégradé sombre + deux halos de couleur très doux
    const auto full = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Theme::bg2, 0.0f, 0.0f, Theme::bg, 0.0f, full.getBottom(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (Theme::accent.withAlpha (0.10f), full.getX() + 120.0f, -40.0f,
                                             Theme::accent.withAlpha (0.0f), full.getX() + 620.0f, 320.0f, true));
    g.fillRect (full.withHeight (420.0f));
    g.setGradientFill (juce::ColourGradient (Theme::accent2.withAlpha (0.07f), full.getRight() - 160.0f, full.getBottom() + 40.0f,
                                             Theme::accent2.withAlpha (0.0f), full.getRight() - 700.0f, full.getBottom() - 360.0f, true));
    g.fillRect (full.withTrimmedTop (full.getHeight() - 460.0f));

    // En-tête
    g.setColour (Theme::panel.withAlpha (0.55f));
    g.fillRect (headerArea);
    g.setColour (Theme::border.withAlpha (0.7f));
    g.drawHorizontalLine (headerArea.getBottom() - 1, 0.0f, (float) getWidth());

    // Logo : onde sonore stylisée, qui bouge avec ta voix
    {
        auto logo = logoArea.toFloat();
        Theme::drawGlow (g, logo, 11.0f, Theme::accent, 0.5f + 0.5f * logoLevel, 8.0f);
        g.setGradientFill (juce::ColourGradient (Theme::accent, logo.getX(), logo.getY(),
                                                 Theme::accent2, logo.getRight(), logo.getBottom(), false));
        g.fillRoundedRectangle (logo, 11.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.25f), logo.getX(), logo.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), logo.getX(), logo.getCentreY(), false));
        g.fillRoundedRectangle (logo.reduced (1.0f), 10.0f);
        const float bars[] = { 0.35f, 0.7f, 1.0f, 0.55f, 0.8f };
        const float bw = 3.0f, gap = 2.6f;
        float x = logo.getCentreX() - (5 * bw + 4 * gap) * 0.5f;
        g.setColour (juce::Colours::white);
        for (int i = 0; i < 5; ++i)
        {
            const float wob = 0.5f + 0.5f * std::sin (logoPhase * (1.0f + 0.27f * (float) i) + (float) i * 1.3f);
            const float k = bars[i] * (1.0f - 0.6f * logoLevel) + logoLevel * (0.45f + 0.55f * wob);
            const float bh = juce::jlimit (4.0f, 24.0f, 22.0f * k);
            g.fillRoundedRectangle (x, logo.getCentreY() - bh * 0.5f, bw, bh, 1.5f);
            x += bw + gap;
        }
    }
    auto titleArea = juce::Rectangle<int> (logoArea.getRight() + 12, headerArea.getY(), 220, headerArea.getHeight());
    g.setColour (Theme::text);
    g.setFont (Theme::font (21.0f, true));
    g.drawText ("VoixLab", titleArea.removeFromTop (titleArea.getHeight() / 2 + 3).withTrimmedTop (6),
                juce::Justification::bottomLeft);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.5f));
    g.drawText (T ("Modificateur de voix & soundboard"), titleArea.withTrimmedTop (1), juce::Justification::topLeft);

    // Libellés des vu-mètres
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.5f, true));
    icons::draw (g, icons::get (icons::Ui::mic), inMeter.getBounds().translated (-24, 0).withWidth (16).toFloat().withSizeKeepingCentre (14.0f, 14.0f), Theme::textDim, 2.0f);
    icons::draw (g, icons::get (icons::Ui::speaker), outMeter.getBounds().translated (-24, 0).withWidth (16).toFloat().withSizeKeepingCentre (14.0f, 14.0f), Theme::textDim, 2.0f);

    // Statut : micro -> sortie (point vert qui « respire »), ou le problème en rouge
    if (! statusArea.isEmpty())
    {
        auto st = statusArea.toFloat();
        const auto f = Theme::font (12.5f, true);
        const float tw = juce::jmin ((float) f.getStringWidth (statusText) + 38.0f, st.getWidth());
        auto pill = st.removeFromRight (tw).withSizeKeepingCentre (tw, 30.0f);
        const auto c = statusOk ? Theme::green : Theme::red;
        g.setColour (c.withAlpha (0.10f));
        g.fillRoundedRectangle (pill, 15.0f);
        g.setColour (c.withAlpha (0.35f));
        g.drawRoundedRectangle (pill.reduced (0.5f), 15.0f, 1.0f);
        const float pulse = statusOk ? 0.6f + 0.4f * std::sin ((float) tick * 0.12f) : 1.0f;
        auto dot = juce::Rectangle<float> (pill.getX() + 13.0f, pill.getCentreY() - 4.0f, 8.0f, 8.0f);
        Theme::drawGlow (g, dot, 4.0f, c, pulse, 4.0f);
        g.setColour (c);
        g.fillEllipse (dot);
        g.setColour (statusOk ? Theme::text.withAlpha (0.85f) : c.brighter (0.3f));
        g.setFont (f);
        g.drawText (statusText, pill.withTrimmedLeft (28.0f).withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
    }
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    headerArea = r.removeFromTop (72);

    auto h = headerArea.reduced (22, 0);
    logoArea = h.removeFromLeft (40).withSizeKeepingCentre (40, 40);
    h.removeFromLeft (12 + 220);

    // Vu-mètres à droite
    metersArea = h.removeFromRight (200);
    {
        auto m = metersArea.withSizeKeepingCentre (metersArea.getWidth(), 32);
        auto top = m.removeFromTop (11);
        auto bottom = m.removeFromBottom (11);
        inMeter.setBounds (top.withTrimmedLeft (26));
        outMeter.setBounds (bottom.withTrimmedLeft (26));
    }
    h.removeFromRight (22);

    // Boutons on/off
    auto pills = h.removeFromRight (414).withSizeKeepingCentre (414, 42);
    mixerButton.setBounds (pills.removeFromRight (40).withSizeKeepingCentre (40, 40));
    pills.removeFromRight (8);
    fxButton.setBounds (pills.removeFromLeft (196));
    pills.removeFromLeft (10);
    monitorButton.setBounds (pills);

    // Onglets + statut des périphériques
    auto tabRow = r.removeFromTop (60).reduced (20, 0).withTrimmedTop (12);
    tabs.setBounds (tabRow.removeFromLeft (juce::jmin (600, tabRow.getWidth() - 180)).withHeight (46));
    tabRow.removeFromLeft (16);
    statusArea = tabRow.withHeight (46);

    effectsPage->setBounds (r);
    soundboardPage->setBounds (r);
    hotkeysPage->setBounds (r);
    settingsPage->setBounds (r);
}

//==============================================================================
// Voix reçues : glisser-déposer d'un fichier .voixlab sur la fenêtre

juce::StringArray MainComponent::presetFilesIn (const juce::String& commandLine)
{
    juce::StringArray out;
    for (auto& tok : juce::StringArray::fromTokens (commandLine, true))
    {
        const auto path = tok.unquoted().trim();
        if (path.endsWithIgnoreCase (PresetManager::fileExtension) && juce::File::isAbsolutePath (path))
            out.add (path);
    }
    return out;
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (PresetManager::fileExtension)) return true;
    return false;
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    dropHover = false;
    repaint();
    juce::StringArray voices;
    for (auto& f : files)
        if (f.endsWithIgnoreCase (PresetManager::fileExtension)) voices.add (f);
    importPresetFiles (voices);
}

void MainComponent::importPresetFiles (const juce::StringArray& paths)
{
    if (paths.isEmpty() || effectsPage == nullptr) return;
    showPage (0);
    effectsPage->importFiles (paths);
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    if (! dropHover) return;
    auto r = getLocalBounds().toFloat().reduced (10.0f);
    g.setColour (Theme::bg.withAlpha (0.72f));
    g.fillRoundedRectangle (r, 18.0f);
    juce::Path border;
    border.addRoundedRectangle (r.reduced (2.0f), 16.0f);
    juce::Path dashed;
    const float dashes[] = { 10.0f, 7.0f };
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (Theme::accent);
    g.fillPath (dashed);
    auto c = r.withSizeKeepingCentre (520.0f, 120.0f);
    icons::draw (g, icons::get (icons::Ui::download), c.removeFromTop (48.0f).withSizeKeepingCentre (44.0f, 44.0f), Theme::accent.brighter (0.4f), 2.2f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (20.0f, true));
    g.drawText (T ("Lâche pour ajouter la voix à « Mes voix »"), c.removeFromTop (34.0f), juce::Justification::centred);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (14.0f));
    g.drawText (T ("Fichier .voixlab envoyé par un pote"), c, juce::Justification::centredTop);
}
