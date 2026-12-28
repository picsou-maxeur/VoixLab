#include "MainComponent.h"
#include "Actions.h"
#include "Backup.h"
#include "ui/Splash.h"
#include "ui/SoundDialogs.h"

MainComponent::MainComponent (const juce::String& appVersion)
    : updates (appVersion), version (appVersion), firstRun (! settings.has ("monitor.device") && ! settings.has ("setup.done"))
{
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    setLookAndFeel (&lookAndFeel);
    backup::copyBeforeUpdate (settings, version);          // avant que cette version n'enregistre quoi que ce soit

    uisound::setPlayer (&engine.uiSounds);
    ctx.saveHotkeys  = [this] { saveHotkeys(); };
    ctx.applyMonitor = [this] { applyMonitor(); };
    ctx.openAssistant = [this] { if (compact) setCompact (false); assistant->open(); };
    ctx.openWhatsNew = [] { showWhatsNew(); };
    ctx.applyWindowSettings = [this] { if (onWindowSettingsChanged) onWindowSettingsChanged(); };
    ctx.run = [this] (const juce::String& a) { handleAction (a); };
    ctx.notify = [this] (const juce::String& text, bool warning) { if (warning || settings.getBool ("ui.toasts", true)) toast.show (text, {}, nullptr, warning); };
    ctx.offer = [this] (const juce::String& text, const juce::String& button, std::function<void()> fn) { toast.show (text, button, std::move (fn)); };
    ctx.goTo = [this] (int page, const juce::String& section)
    {
        if (compact) setCompact (false);
        showPage (page);
        if (page == 3 && section.isNotEmpty()) settingsPage->open (section);
    };
    ctx.rebuild = [this] (std::function<void()> fn) { if (onRebuild) onRebuild (std::move (fn)); };
    ctx.applyLook = [this] (bool keep) { applyLook (keep); };
    ctx.applyMini = [this] { applyMini(); };
    applyLook (true);
    hotkeys.describeAction = [this] (const juce::String& a) { return describeAction (a); };

    startup::report (T ("Chargement des effets et de tes réglages…"), 0.4f);
    loadState();

    startup::report (T ("Préparation de l'interface…"), 0.55f);
    effectsPage    = std::make_unique<EffectsPage> (ctx);
    soundboardPage = std::make_unique<SoundboardPage> (ctx);
    settingsPage   = std::make_unique<SettingsPage> (ctx);
    hotkeysPage    = std::make_unique<HotkeysPage> (ctx);
    deck.say = ctx.notify;
    deck.onKeyChanged = [this] (const juce::String& from, const juce::String& to)       // la touche d'un son le suit (ou se libère)
    {
        profiles.soundMoved (from, to);
        const auto key = hotkeys.getBinding (Deck::playAction (from));
        if (! key.isValid()) return;
        hotkeys.clearBinding (Deck::playAction (from));
        if (to.isNotEmpty()) hotkeys.setBinding (Deck::playAction (to), key);
        saveHotkeys();
    };
    deck.onChange = [this] { soundboardPage->sync(); };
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

    // Bandeau, onglets, barre d'état
    addAndMakeVisible (bar);
    addAndMakeVisible (nav);
    addAndMakeVisible (status);
    nav.addTab (T ("Effets"), icons::Ui::wand);
    nav.addTab (T ("Soundboard"), icons::Ui::grid);
    nav.addTab (T ("Raccourcis"), icons::Ui::keyboard);
    nav.addTab (T ("Réglages"), icons::Ui::gear);
    nav.onChange = [this] (int i) { showPage (i); };
    bar.onShowActive = [this] (juce::Rectangle<int> a) { if (deck.getActivity().canStop()) ActiveSounds::open (*this, ctx, a); };
    nav.compact.onClick = [this] { setCompact (true); };
    nav.mini.onClick = [this] { handleAction (actions::mini); };
    status.onMixer = [this] (juce::Rectangle<int> area) { Popover::show (*this, std::make_unique<MixerPanel> (ctx), area); };
    deck.noHeadphones = [this] (const juce::String& text)
    {
        toast.show (text, T ("Choisir mon casque"), [this] { if (status.onMixer) status.onMixer (localAreaToGlobal (getLocalBounds().removeFromBottom (StatusBar::height).removeFromRight (120))); }, true);
    };

    hotkeys.onAction = [this] (const juce::String& a) { handleAction (a); };
    hotkeys.shouldIgnore = []
    {
        // Pas de raccourci pendant que tu écris dans un champ de texte de VoixLab
        return juce::Process::isForegroundProcess()
            && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr;
    };

    assistant = std::make_unique<SetupAssistant> (ctx);
    assistant->onClosed = [this] { grabKeyboardFocus(); settingsPage->refresh(); refreshStatus(); };
    addChildComponent (*assistant);
    compactView = std::make_unique<CompactView> (ctx);
    compactView->onExpand = [this] { setCompact (false); };
    compactView->onPin = [this] (bool on) { settings.set ("win.pin", on); compactView->setPinned (on); if (onCompactChanged) onCompactChanged(); };
    compactView->setPinned (settings.getBool ("win.pin", false));
    addChildComponent (*compactView);

    // Profils : ce que chacun peut régler, et comment le lire ou le remettre
    profiles.capture = [this] (int part) { return readPart (part); };
    profiles.apply = [this] (int part, const juce::String& v) { applyPart (part, v); };
    profiles.follow = [] (int part, juce::String& text, const juce::String& from, const juce::String& to)       // un son renommé, déplacé ou retiré
    {
        if (part != Profile::sounds && part != Profile::keys) return;
        const auto v = juce::JSON::parse (text);
        auto* list = part == Profile::sounds ? v["fav"].getArray() : v.getArray();
        if (list == nullptr) return;
        for (int i = list->size(); --i >= 0;)
        {
            auto& e = list->getReference (i);
            if (part == Profile::sounds) { if (e.toString() != from) continue; if (to.isEmpty()) list->remove (i); else e = to; }
            else { if (e[0].toString() != Deck::playAction (from)) continue; if (to.isEmpty()) list->remove (i); else if (auto* pair = e.getArray()) pair->set (0, Deck::playAction (to)); }
            text = juce::JSON::toString (v, true);
        }
    };
    profiles.onChanged = [this] { nav.syncProfile(); settingsPage->sync(); hotkeysPage->bindingsChanged(); };
    profiles.onAutomatic = [this] (const Profile& p)
    {
        const auto text = T ("Profil « ") + p.name + T (" »");
        ctx.notify (text, false);
        if (miniWindow != nullptr) miniWindow->tell (text);
    };
    nav.syncProfile();

    // Périphériques : tout changement passe par « audio », qui prévient l'interface
    audio.applyMonitor = [this] { applyMonitor(); };
    audio.onChanged = [this] { if (settingsPage != nullptr) settingsPage->refresh(); refreshStatus(); };
    audio.onUnstable = [this]
    {
        toast.show (T ("Ton PC coupe ta voix par moments. Le mode Studio prend plus de marge."), T ("Passer en Studio"), [this] { audio.setMode (AudioSetup::studio); }, true, 12000);
    };
    engine.onDevicesChanged = [this]
    {
        const auto p = engine.getDeviceProblem();
        audio.journal.add (p.isNotEmpty() ? p : T ("Appareils : tout est revenu."));
        settingsPage->refresh();
        refreshStatus();
    };
    updates.workFolder = settings.getFolder().getChildFile ("maj");
    updates.automatic = settings.getBool ("update.auto", false);
    updates.onResult = [this] (const UpdateChecker::Result& r)
    {
        if (r.ok) settings.set ("update.last", juce::String (juce::Time::currentTimeMillis()));
        settingsPage->sync();
    };
    addAndMakeVisible (dialogArea);
    Dialog::setHost (&dialogArea);
    toast.onLayoutNeeded = [this] { layoutToast(); };
    Dialog::onStackChanged = [this] { if (toast.isVisible()) layoutToast(); };
    addChildComponent (toast);

    // Un clic ne donne jamais le focus du clavier à un bouton (Espace relancerait le dernier) ; Tab, si.
    std::function<void (juce::Component&)> noFocus = [&noFocus] (juce::Component& c)
    {
        if (auto* btn = dynamic_cast<juce::Button*> (&c)) btn->setMouseClickGrabsKeyboardFocus (false);
        for (auto* child : c.getChildren()) noFocus (*child);
    };
    noFocus (*this);

    // Sons de l'interface (dans le casque / la sortie par défaut, jamais vers Discord)
    loadBeeps();
    engine.uiSounds.setPreferredOutput (settings.getString ("monitor.device"), settings.getString ("monitor.cable") == settings.getString ("monitor.device"));

    addMouseListener (this, true);   // pour les sons de survol / clic de tous les éléments
    juce::Desktop::getInstance().addFocusChangeListener (this);

    currentPage = -1;
    showPage (0);
    setSize (1280, 800);
    refreshStatus();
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
    audio.openSaved();
    engine.onOpening = nullptr;
}

void MainComponent::afterStartup()
{
    sysint::refreshStartupShortcut();
    // Assistant la première fois ; « Quoi de neuf » une fois après une mise à jour importante (1.x -> 2.x, 2.0 -> 2.1)
    const auto major = version.upToLastOccurrenceOf (".", false, false);
    const auto seen = settings.getString ("app.newsSeen");
    settings.set ("app.newsSeen", major);
    applyMini();
    profiles.start();
    if (! showRestoreReport (ctx))
    {
        if (firstRun) { assistant->open(); return; }
        if (seen != major) showWhatsNew();
    }
    checkForUpdate();
}

void MainComponent::checkForUpdate()
{
    // Au plus une fois par jour, et seulement si c'est demandé (assistant ou Réglages)
    const auto now = juce::Time::currentTimeMillis(), last = settings.getString ("update.last").getLargeIntValue();
    if (! settings.getBool ("update.check", false) || (now - last < 20 * 3600 * 1000 && now >= last)) return;
    juce::Component::SafePointer<MainComponent> safe (this);
    updates.check ([safe] (UpdateChecker::Result r)
    {
        if (safe == nullptr || ! r.ok || ! r.newer || r.version == safe->settings.getString ("update.skip")) return;
        safe->toast.show (T ("VoixLab ") + r.version + T (" est sorti."), T ("Voir"), [safe] { if (safe != nullptr) safe->ctx.goTo (3, "maj"); }, false, 12000);
        if (safe->updates.automatic && safe->updates.canInstall() && r.signature.isNotEmpty()) safe->updates.download();        // s'installera à la fermeture
    });
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    if (assistant != nullptr && assistant->isVisible()) return false;
    const auto mods = k.getModifiers();
    if (mods.isCtrlDown() && ! mods.isAltDown())
    {
        const int c = k.getKeyCode();
        if (c == 'F' || c == 'f')
        {
            if (currentPage != 1) { showPage (0); effectsPage->focusSearch(); }
            else soundboardPage->focusSearch();
            return true;
        }
    }
    return false;
}

MainComponent::~MainComponent()
{
    stopTimer();
    miniWindow = nullptr;
    profiles.onChanged = nullptr;
    profiles.onAutomatic = nullptr;
    engine.onDevicesChanged = nullptr;
    updates.onResult = nullptr;
    Popover::dismiss();
    Dialog::onStackChanged = nullptr;
    Dialog::setHost (nullptr);
    background::finish (8000);                  // import, pack ou sauvegarde en cours
    removeMouseListener (this);
    juce::Desktop::getInstance().removeFocusChangeListener (this);
    uisound::setPlayer (nullptr);
    hotkeys.onBindingsChanged = nullptr;
    hotkeys.describeAction = nullptr;
    presets.onChanged = nullptr;
    deck.say = nullptr;
    deck.onChange = nullptr;
    deck.onKeyChanged = nullptr;
    deck.noHeadphones = nullptr;
    settings.saveNow();
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

//==============================================================================
// Ce qu'un profil peut régler
namespace
{
const char* const kMixKeys[]  = { "sb.master", "sb.duck", "monitor.volume", "monitor.voiceVol", "monitor.soundsVol", "mic.noise", "mic.noiseAmount" };
const char* const kLookKeys[] = { "ui.accent", "ui.bigCards", "ui.calm", "ui.toasts", "ui.sounds", "ui.hover", "ui.hotkeySound", "ui.volume" };
const char* const kMiniKeys[] = { "mini.on", "mini.view", "mini.show", "mini.delay", "mini.alpha", "mini.lock", "mini.through" };
const char* const kMiniPlace[] = { "mini.pos", "mini.screen", "mini.corner", "mini.scale" };
const char* const kSoundsPlace[] = { "sb.folder", "sb.lastList" };
/** Communes à tous les profils : les commandes de coupure, et celles qui changent de profil. */
bool isCommonKey (const juce::String& action) { return HotkeyManager::isSafetyAction (action) || action.startsWith (actions::profile); }
}

juce::String MainComponent::readPart (int part)
{
    switch (part)
    {
        case Profile::voice:       return presets.toText();
        case Profile::mix:         return settings.pack (kMixKeys);
        case Profile::look:        return settings.pack (kLookKeys);
        case Profile::mini:        return settings.pack (kMiniKeys);
        case Profile::miniPlace:   return settings.pack (kMiniPlace);
        case Profile::soundsPlace: return settings.pack (kSoundsPlace);
        case Profile::sounds:
        {
            juce::Array<juce::var> fav;
            for (auto& k : deck.getFavourites()) fav.add (k);
            auto* o = new juce::DynamicObject();
            o->setProperty ("fav", fav);
            return juce::JSON::toString (juce::var (o), true);
        }
        case Profile::keys:
        {
            juce::Array<juce::var> a;
            for (auto& [action, key] : hotkeys.getAll()) if (! isCommonKey (action)) a.add (juce::var (juce::Array<juce::var> { action, key.serialise() }));
            return juce::JSON::toString (juce::var (a), true);
        }
        default: return {};
    }
}

/** Remet une partie des réglages. Aucun son ne part, aucun appareil ne change, aucune coupure n'est touchée. */
void MainComponent::applyPart (int part, const juce::String& text)
{
    switch (part)
    {
        case Profile::voice: presets.fromText (text); break;
        case Profile::mix:   settings.unpack (text, kMixKeys); loadMix(); break;
        case Profile::look:  settings.unpack (text, kLookKeys); loadBeeps(); applyLook (true); break;
        case Profile::mini:  settings.unpack (text, kMiniKeys); applyMini(); break;
        case Profile::miniPlace: settings.unpack (text, kMiniPlace); applyMini(); break;
        case Profile::soundsPlace:
            settings.unpack (text, kSoundsPlace);
            deck.setLastList (settings.getString ("sb.lastList"));
            soundboardPage->show (settings.getString ("sb.folder"));
            break;
        case Profile::sounds:
        {
            const auto v = juce::JSON::parse (text);
            juce::StringArray fav;
            if (auto* a = v["fav"].getArray()) for (auto& k : *a) fav.add (k.toString());
            deck.setFavourites (fav);
            soundboardPage->show (settings.getString ("sb.folder"));
            break;
        }
        case Profile::keys:
        {
            const auto v = juce::JSON::parse (text);
            auto* a = v.getArray();
            if (a == nullptr) break;
            juce::StringArray old;
            for (auto& [action, key] : hotkeys.getAll()) if (! isCommonKey (action)) old.add (action);
            for (auto& action : old) hotkeys.clearBinding (action);
            for (auto& e : *a)
            {
                const auto action = e[0].toString();
                const auto key = Hotkey::parse (e[1].toString());
                bool taken = isCommonKey (action);
                for (auto& other : hotkeys.findActions (key)) taken = taken || isCommonKey (other);      // F7 à F10 (ou tes choix) gardent la priorité
                if (key.isValid() && ! taken) hotkeys.setBinding (action, key);
            }
            saveHotkeys();
            break;
        }
        default: break;
    }
}

void MainComponent::loadMix()
{
    engine.monitorVolume       = juce::jlimit (0.0f, 1.0f, settings.getFloat ("monitor.volume", 0.8f));
    engine.monitorVoiceVolume  = juce::jlimit (0.0f, 2.0f, settings.getFloat ("monitor.voiceVol", 1.0f));
    engine.monitorSoundsVolume = juce::jlimit (0.0f, 2.0f, settings.getFloat ("monitor.soundsVol", 1.0f));
    engine.sounds.masterGain = juce::jlimit (0.0f, 3.0f, settings.getFloat ("sb.master", 0.8f));
    engine.uiSounds.preview.masterGain = engine.sounds.masterGain.load();
    engine.duckSounds     = settings.getBool ("sb.duck", false);
    engine.noise.enabled  = settings.getBool ("mic.noise", false);
    engine.noise.strength = juce::jlimit (0.0f, 1.0f, settings.getFloat ("mic.noiseAmount", 1.0f));
}

void MainComponent::loadBeeps()
{
    auto& u = engine.uiSounds;
    u.enabled       = settings.getBool ("ui.sounds", true);
    u.hoverEnabled  = settings.getBool ("ui.hover", true);
    u.hotkeyEnabled = settings.getBool ("ui.hotkeySound", true);
    u.volume        = juce::jlimit (0.0f, 1.0f, settings.getFloat ("ui.volume", 0.6f));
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

    // Coupures d'appel choisies avant de fermer : rétablies avant d'ouvrir la moindre sortie
    engine.setGate (CallGate::muted, settings.getBool ("call.micMuted", false));
    engine.setGate (CallGate::silence, settings.getBool ("call.silence", false));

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
    engine.monitorSounds    = settings.getBool ("monitor.sounds", true);
    engine.monitorProtect   = settings.getBool ("monitor.protect", true);
    engine.monitorCeilingDb = juce::jlimit (-30.0f, 0.0f, settings.getFloat ("monitor.ceiling", -6.0f));
    engine.sounds.normalise  = settings.getBool ("sb.normalise", true);
    engine.sounds.oneAtATime = settings.getBool ("sb.alone", false);
    engine.sounds.retrigger  = (SoundPlayer::Retrigger) juce::jlimit (0, 2, settings.getInt ("sb.again", 0));
    engine.micGain = juce::Decibels::decibelsToGain (juce::jlimit (-12.0f, 24.0f, settings.getFloat ("mic.gain", 0.0f)));
    loadMix();
    library.urgency = [this] (const juce::String& key) { return hotkeys.getBinding (Deck::playAction (key)).isValid() ? 0 : settings.getBool (Deck::settingKey (key, "fav"), false) ? 1 : 2; };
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
    if (action.startsWith (actions::playList))
    {
        const auto* l = deck.findList (action.fromFirstOccurrenceOf (actions::playList, false, false));
        return T ("Playlist : ") + (l != nullptr ? l->name : T ("supprimée"));
    }
    if (action.startsWith (actions::profile))
    {
        const auto* p = profiles.find (action.substring (actions::profile.length()));
        return T ("Profil : ") + (p != nullptr ? p->name : T ("supprimé"));
    }
    return actions::labelOf (action);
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
void MainComponent::toggleMic()
{
    const auto gate = engine.gate.read();
    if (gate.has (CallGate::silence))
    {
        uisound::play (UiSound::error);
        toast.show (T ("Quitte le silence général pour modifier le micro"), T ("Quitter le silence"), [this] { handleAction (actions::silence); }, true);
        return;
    }
    if (ctx.holdUnsure)                 // reprise volontaire après un relâchement qu'on n'a pas vu
    {
        ctx.holdUnsure = false;
        engine.setGate (CallGate::held, false);
        if (! gate.has (CallGate::muted)) { uisound::play (UiSound::micOn); return; }
    }
    const bool mute = ! gate.has (CallGate::muted);
    engine.setGate (CallGate::muted, mute);
    settings.set ("call.micMuted", mute);
    uisound::play (engine.gate.read().voiceOpen() ? UiSound::micOn : UiSound::micOff);
}

void MainComponent::toggleSilence()
{
    const bool on = ! engine.gate.has (CallGate::silence);
    engine.setGate (CallGate::silence, on);      // la sortie d'abord, le rangement ensuite
    if (on) deck.stopAll();
    else toast.hide();                           // (« Quitte le silence général… » n'a plus lieu d'être)
    settings.set ("call.silence", on);
    uisound::play (on ? UiSound::micOff : UiSound::micOn);
}

void MainComponent::holdMic (const juce::String& phase)
{
    if (phase == "down")
    {
        ctx.holdUnsure = false;
        if (engine.gate.has (CallGate::held)) return;
        const bool wasOpen = engine.gate.read().voiceOpen();
        engine.setGate (CallGate::held, true);
        if (wasOpen) uisound::play (UiSound::micOff, 0.7f);
    }
    else if (phase == "up")
    {
        if (ctx.holdUnsure || ! engine.gate.has (CallGate::held)) return;
        engine.setGate (CallGate::held, false);
        if (engine.gate.read().voiceOpen()) uisound::play (UiSound::micOn, 0.7f);
    }
    else if (phase == "lost" && engine.gate.has (CallGate::held))
        ctx.holdUnsure = true;          // dans le doute, le micro reste coupé
}

void MainComponent::refreshStatus()
{
    const auto s = CallStatus::read (ctx);
    if (compact) compactView->sync (s);
    else { bar.sync (s); status.sync (s); }
    if (s != lastStatus) { lastStatus = s; if (onStatusChanged) onStatusChanged (s); }
}

void MainComponent::handleAction (const juce::String& action)
{
    auto& voice = engine.voice;

    if (action == actions::micMute)              toggleMic();
    else if (action == actions::silence)         toggleSilence();
    else if (action.startsWith ("hold.micMute:")) holdMic (action.fromLastOccurrenceOf (":", false, false));
    else if (action == actions::stopAll)         deck.stopAll();
    else if (action == actions::fxToggle)
    {
        voice.enabled = ! voice.enabled.load();
        settings.set ("fx.enabled", voice.enabled.load());
        playHotkeySound (voice.enabled.load());
    }
    else if (action == actions::monitor)
    {
        engine.monitorEnabled = ! engine.monitorEnabled.load();
        applyMonitor();
        playHotkeySound (engine.monitorEnabled.load());
    }
    else if (action.startsWith (actions::profile))
    {
        const auto* p = profiles.find (action.substring (actions::profile.length()));
        if (p == nullptr) return;
        const auto text = T ("Profil « ") + p->name + T (" »");
        if (profiles.activate (p->uid)) { playHotkeySound (true); ctx.notify (text, false); }
        if (miniWindow != nullptr) miniWindow->tell (text);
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
    else if (action == "hold.fx:up" || action == "hold.fx:lost")
    {
        if (holdDepth > 0 && --holdDepth == 0)
            voice.enabled = enabledBeforeHold;
    }
    else if (action == actions::mini)
    {
        const bool on = ! settings.getBool ("mini.on", false);
        settings.set ("mini.on", on);
        applyMini();
        if (on && settings.getBool ("mini.through", false)) ctx.notify (T ("Mini-fenêtre affichée. Elle laisse passer les clics : règle-la dans Réglages."), false);
    }
    else if (action == actions::miniClicks)
    {
        settings.set ("mini.through", ! settings.getBool ("mini.through", false));
        applyMini();
    }
    else if (action.startsWith ("sb.play.")) deck.toggle (action.fromFirstOccurrenceOf ("sb.play.", false, false));
    else if (action == actions::listPause)   deck.togglePause();
    else if (action == actions::listNext)    deck.nextTrack();
    else if (action == actions::listPrev)    deck.previousTrack();
    else if (action == actions::random)      deck.playRandom (soundboardPage->getSoundsHere());
    else if (action.startsWith (actions::playList))
    {
        // la touche d'une playlist déjà en cours l'arrête, comme pour un son
        const auto uid = action.fromFirstOccurrenceOf (actions::playList, false, false);
        if (deck.getListState().uid == uid) deck.stopList(); else deck.playList (uid);
    }

    refreshStatus();
    if (miniWindow != nullptr) miniWindow->poke();
}

void MainComponent::applyMini()
{
    const bool on = settings.getBool ("mini.on", false);
    if (on && miniWindow == nullptr) miniWindow = std::make_unique<MiniWindow> (ctx);
    else if (on) miniWindow->applySettings();
    else miniWindow = nullptr;
    nav.setMiniOn (on);
}

/** Couleur d'accent, taille des cartes et animations. keep = false : simple aperçu, sans relire la couleur enregistrée. */
void MainComponent::applyLook (bool keep)
{
    if (keep) Theme::setAccent (juce::Colour::fromString (settings.getString ("ui.accent", juce::Colour (Theme::kDefaultAccent).toString())));
    const bool big = settings.getBool ("ui.bigCards", false);
    const bool relayout = big != Theme::bigCards;
    Theme::bigCards = big;
    anim::reduced = settings.getBool ("ui.calm", false);
    lookAndFeel.refreshColours();
    sendLookAndFeelChange();
    if (relayout) for (juce::Component* p : { (juce::Component*) effectsPage.get(), (juce::Component*) soundboardPage.get() }) if (p != nullptr) p->resized();
    std::function<void (juce::Component&)> all = [&all] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
    if (miniWindow != nullptr) { miniWindow->sendLookAndFeelChange(); miniWindow->repaint(); }
}

void MainComponent::setCompact (bool c)
{
    if (c == compact) return;
    compact = c;
    settings.set ("win.compact", c);
    Popover::dismiss();
    if (c) if (auto* d = Dialog::current()) d->close();
    for (auto* w : std::initializer_list<juce::Component*> { &bar, &nav, &status, &dialogArea }) w->setVisible (! c);
    juce::Component* pages[] = { effectsPage.get(), soundboardPage.get(), hotkeysPage.get(), settingsPage.get() };
    for (int i = 0; i < numPages; ++i) pages[i]->setVisible (! c && i == currentPage);            // même onglet, mêmes réglages au retour
    compactView->setVisible (c);
    if (onCompactChanged) onCompactChanged();
    resized();
    refreshStatus();
    if (c) compactView->sync (lastStatus);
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
    if (c == this) return;
    if (c == nullptr || ! c->getLocalBounds().contains (e.getPosition())) return;
    if (auto* b = dynamic_cast<juce::Button*> (c))
    {
        if (! b->isEnabled() || (bool) b->getProperties()["noClickSound"]) return;
        uisound::play (UiSound::click);
    }
}

/** Parcours au clavier : la liste défile pour montrer l'élément choisi. */
void MainComponent::globalFocusChanged (juce::Component* c)
{
    if (c == nullptr || ! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::tabKey)) return;
    auto* v = c->findParentComponentOfClass<juce::Viewport>();
    auto* inside = v != nullptr ? v->getViewedComponent() : nullptr;
    if (inside == nullptr || ! inside->isParentOf (c)) return;
    const auto r = inside->getLocalArea (c, c->getLocalBounds()).expanded (0, 14), seen = v->getViewArea();
    if (r.getY() < seen.getY()) v->setViewPosition (seen.getX(), juce::jmax (0, r.getY()));
    else if (r.getBottom() > seen.getBottom()) v->setViewPosition (seen.getX(), r.getBottom() - seen.getHeight());
}

void MainComponent::timerCallback()
{
    ++tick;
    hotkeys.updateBlockerState();
    if (tick % 30 == 0) audio.watch();
    if (tick % 15 == 0) engine.uiSounds.setPreferredOutput (settings.getString ("monitor.device"), settings.getString ("monitor.cable") == settings.getString ("monitor.device"));

    // Fenêtre réduite ou cachée : l'audio et les raccourcis continuent, l'affichage se repose
    const auto* peer = getPeer();
    const bool seen = isShowing() && peer != nullptr && ! peer->isMinimised();
    if (! seen)
    {
        if (tick % 6 == 0) refreshStatus();
        if (tick % 60 == 0) { effectsPage->sync(); soundboardPage->sync(); }        // fins d'enregistrement, nouveaux fichiers…
        return;
    }
    if (audio.getMode() == AudioSetup::performance && tick % 2 != 0) return;       // mode Performance : 15 images par seconde
    const float in = engine.takeInputPeak(), out = engine.takeOutputPeak();
    if (compact) compactView->pushLevels (in, out); else bar.pushLevels (in, out);
    if (tick % 3 == 0 || compact) refreshStatus();
    if (tick % 30 == 0) nav.syncProfile();
    if (compact) { if (tick % 30 == 0) soundboardPage->sync(); return; }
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
    nav.setSelected (index);
    if (index == 0) effectsPage->sync();
    if (index == 1) soundboardPage->sync();
    if (index == 3) settingsPage->sync();
    if (changed)
        anim::fadeIn (*pages[index], 160.0f, 6.0f);
    repaint();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g) { g.fillAll (Theme::bg); }

void MainComponent::resized()
{
    auto r = getLocalBounds();
    bar.setBounds (r.removeFromTop (CallBar::height));
    const auto below = r;
    nav.setBounds (r.removeFromTop (NavBar::height));
    status.setBounds (r.removeFromBottom (StatusBar::height));
    dialogArea.setBounds (r.getHeight() >= 590 ? r : below);       // petite fenêtre : le dialogue recouvre aussi les onglets, jamais le bandeau
    for (juce::Component* p : { (juce::Component*) effectsPage.get(), (juce::Component*) soundboardPage.get(), (juce::Component*) hotkeysPage.get(), (juce::Component*) settingsPage.get() })
        if (p != nullptr) p->setBounds (r);
    assistant->setBounds (getLocalBounds());
    compactView->setBounds (getLocalBounds());
    Dialog::hostResized();
    Popover::dismiss();
    layoutToast();
}

void MainComponent::layoutToast()
{
    // Jamais par-dessus les boutons d'un dialogue : la barre d'état lui laisse alors la place
    toast.slim = Dialog::current() != nullptr;
    const int w = juce::jmin (toast.getIdealWidth(), getWidth() - 40, 760);
    toast.setBounds (toast.slim ? juce::Rectangle<int> (0, 0, w, StatusBar::height).withCentre ({ getWidth() / 2, getHeight() - StatusBar::height / 2 })
                                : juce::Rectangle<int> (0, 0, w, 60).withCentre ({ getWidth() / 2, getHeight() - StatusBar::height - 38 }));
    if (assistant == nullptr || ! assistant->isVisible()) toast.toFront (false);
}

//==============================================================================
// Voix reçues : glisser-déposer d'un fichier .voixlab sur la fenêtre

juce::StringArray MainComponent::filesIn (const juce::String& commandLine)
{
    juce::StringArray out;
    for (auto& tok : juce::StringArray::fromTokens (commandLine, true))
    {
        const auto path = tok.unquoted().trim();
        if ((path.endsWithIgnoreCase (PresetManager::fileExtension) || path.endsWithIgnoreCase (packs::extension) || path.endsWithIgnoreCase (backup::extension)) && juce::File::isAbsolutePath (path))
            out.add (path);
    }
    return out;
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (PresetManager::fileExtension) || f.endsWithIgnoreCase (backup::extension) || SoundboardPage::isSoundFile (f)) return true;
    return false;
}

void MainComponent::setDropMessage (const juce::String& title, const juce::String& text)
{
    if (title.isEmpty()) soundboardPage->showDropTarget ({}, false);
    if (title == dropTitle && text == dropText) return;
    dropTitle = title;
    dropText = text;
    repaint();
}

void MainComponent::fileDragMove (const juce::StringArray& files, int x, int y)
{
    if (files != dragFiles)
    {
        dragFiles = files;
        dragVoices = dragSounds = dragPacks = 0;
        for (auto& f : files)
        {
            if (f.endsWithIgnoreCase (PresetManager::fileExtension)) ++dragVoices;
            else if (f.endsWithIgnoreCase (packs::extension)) ++dragPacks;
            else if (SoundboardPage::isSoundFile (f)) ++dragSounds;
        }
    }
    const int sounds = dragSounds;
    if (files.size() == 1 && files[0].endsWithIgnoreCase (backup::extension))
        setDropMessage (T ("Lâche pour ouvrir cette sauvegarde"), T ("Rien ne change avant que tu aies vu ce qu'elle contient"));
    else if (dragVoices > 0)
        setDropMessage (T ("Lâche pour ajouter la voix à « Mes voix »"), T ("Fichier .voixlab envoyé par un pote"));
    else if (dragPacks > 0 && sounds == 0)
        setDropMessage (T ("Lâche pour voir ce pack"), T ("Tu verras ce qu'il contient avant d'importer quoi que ce soit"));
    else if (sounds > 0)
    {
        const auto folder = currentPage == 1 ? soundboardPage->dropFolderAt (localPointToGlobal (juce::Point<int> (x, y))) : juce::String();
        soundboardPage->showDropTarget (folder, currentPage == 1);
        setDropMessage (sounds > 1 ? T ("Lâche pour ajouter ces ") + juce::String (sounds) + T (" éléments à la soundboard") : T ("Lâche pour l'ajouter à la soundboard"),
                        T ("Dossier : ") + soundtext::folder (folder) + (currentPage == 1 ? T ("   (vise un dossier à gauche pour le choisir)") : juce::String()));
    }
}

void MainComponent::filesDropped (const juce::StringArray& files, int x, int y)
{
    setDropMessage ({}, {});
    openFiles (files, currentPage == 1 ? soundboardPage->dropFolderAt (localPointToGlobal (juce::Point<int> (x, y))) : juce::String());
}

void MainComponent::openFiles (const juce::StringArray& paths, const juce::String& soundFolder)
{
    juce::StringArray voices, sounds;
    for (auto& p : paths) (p.endsWithIgnoreCase (PresetManager::fileExtension) ? voices : sounds).add (p);
    if (! voices.isEmpty()) { showPage (0); effectsPage->importFiles (voices); return; }
    if (sounds.size() == 1 && sounds[0].endsWithIgnoreCase (backup::extension)) { showPage (3); settingsPage->openBackup (juce::File (sounds[0])); return; }
    if (sounds.isEmpty()) return;
    showPage (1);
    soundboardPage->importFiles (sounds, soundFolder);
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    if (dropTitle.isEmpty()) return;
    auto r = getLocalBounds().toFloat().reduced (10.0f);
    // Sur la soundboard, la liste des dossiers reste visible : on peut viser celui qu'on veut
    const auto dim = currentPage == 1 ? getLocalBounds().toFloat().withTrimmedLeft (getWidth() < 1100 ? 196.0f : 242.0f).withTrimmedTop ((float) (CallBar::height + NavBar::height) + 12.0f).withTrimmedBottom ((float) StatusBar::height + 10.0f).withTrimmedRight (10.0f) : r;
    g.setColour (Theme::bg.withAlpha (0.72f));
    g.fillRoundedRectangle (dim, 18.0f);
    juce::Path border;
    border.addRoundedRectangle (r.reduced (2.0f), 16.0f);
    juce::Path dashed;
    const float dashes[] = { 10.0f, 7.0f };
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, border, dashes, 2);
    g.setColour (Theme::accent);
    g.fillPath (dashed);
    const auto c = dim.withSizeKeepingCentre (juce::jmin (560.0f, dim.getWidth() - 40.0f), 156.0f);
    Theme::card (g, c, 14.0f, Theme::panel, Theme::selectedEdge);
    icons::draw (g, icons::Ui::download, { c.getCentreX() - 17.0f, c.getY() + 25.0f, 34.0f, 34.0f }, Theme::accentText);
    Theme::label (g, dropTitle, { c.getX() + 20.0f, c.getY() + 70.0f, c.getWidth() - 40.0f, 28.0f }, Theme::type (18.0f, 700), juce::Colours::white, juce::Justification::centred);
    Theme::label (g, dropText, { c.getX() + 20.0f, c.getY() + 101.0f, c.getWidth() - 40.0f, 22.0f }, Theme::type (14.0f), Theme::sub, juce::Justification::centred);
}
