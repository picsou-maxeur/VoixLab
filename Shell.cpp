#include "Shell.h"
#include "../Cables.h"
#include "../Actions.h"

using Look = FlatButton::Look;

juce::String withKey (AppContext& ctx, const juce::String& label, const juce::String& action)
{
    const auto k = ctx.hotkeys.getBinding (action);
    return k.isValid() ? label + T (" · ") + k.toDisplayString() : label + T (" · Attribue une touche dans Raccourcis");
}

void drawLogo (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float s = r.getWidth() / 40.0f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a66ff), r.getX(), r.getY(), juce::Colour (0xff3fa9ff), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f * s);
    const float h[] = { 9.4f, 17.4f, 24.2f, 14.0f, 19.0f };
    g.setColour (juce::Colours::white);
    for (int i = 0; i < 5; ++i)
        g.fillRoundedRectangle (r.getX() + (7.3f + 5.45f * (float) i) * s, r.getCentreY() - h[i] * 0.5f * s, 3.5f * s, h[i] * s, 1.75f * s);
}

//==============================================================================
CallStatus CallStatus::read (AppContext& ctx)
{
    CallStatus s;
    auto& e = ctx.engine;
    const auto gate = e.gate.read();
    const bool muted = gate.has (CallGate::muted), held = gate.has (CallGate::held);
    s.silent = gate.has (CallGate::silence);
    s.trial = gate.has (CallGate::trial);
    s.voiceOpen = gate.voiceOpen();
    s.unsure = held && ctx.holdUnsure;

    // Voix réellement utilisée
    s.fxOn = e.voice.enabled.load();
    if (! s.fxOn) { s.voice = T ("Voix naturelle"); s.voiceHelp = T ("Aucun effet : on entend ta vraie voix. Clique pour choisir une voix."); }
    else
    {
        const auto* preset = ctx.presets.hasActive() ? ctx.presets.find (ctx.presets.getActiveUid()) : nullptr;
        const int a = juce::jlimit (0, e.voice.getNumEffects() - 1, e.voice.selected.load()), b = e.voice.secondary.load();
        const auto first = e.voice.getEffect (a).getName(), second = b >= 0 ? e.voice.getEffect (b).getName() : juce::String();
        s.voice = preset != nullptr ? preset->name : second.isEmpty() ? first : first + " + " + second;
        s.voiceHelp = second.isEmpty() ? T ("Voix entendue dans l'appel. Clique pour en changer.")
                                       : first + T (", puis ") + second + T (". Clique pour changer de voix.");
    }
    s.fxHelp = withKey (ctx, s.fxOn ? T ("Couper l'effet : ta voix naturelle continue") : T ("Remettre l'effet"), actions::fxToggle);

    // Micro : le bouton dit l'état, l'aide dit l'action
    const auto holdKey = ctx.hotkeys.getBinding (actions::holdMute).toDisplayString();
    if (s.trial)        { s.mic = T ("Essai privé"); s.micLook = Look::chosen; s.micHelp = T ("Ta voix reste hors de l'appel pendant l'essai"); }
    else if (s.silent)  { s.mic = T ("Micro coupé"); s.micLook = Look::off; s.micHelp = T ("Quitte le silence général pour modifier le micro"); }
    else if (s.unsure)  { s.mic = T ("Micro coupé"); s.micLook = Look::off; s.micHelp = T ("Je n'ai pas vu la touche se relâcher. Clique pour rétablir ton micro."); }
    else if (held)
    {
        s.mic = holdKey.isNotEmpty() && holdKey.length() < 6 ? T ("Coupé · ") + holdKey : T ("Micro coupé");
        s.micLook = Look::off;
        s.micHelp = muted ? T ("Ton micro restera coupé : il l'est aussi à la main") : T ("Relâche la touche pour rétablir ton micro");
    }
    else if (muted)     { s.mic = T ("Micro coupé"); s.micLook = Look::off; s.micHelp = withKey (ctx, T ("Rétablir mon micro"), actions::micMute); }
    else                { s.mic = T ("Micro ouvert"); s.micLook = Look::on; s.micHelp = withKey (ctx, T ("Couper mon micro"), actions::micMute); }

    // Sons
    const auto act = ctx.deck.getActivity();
    s.playing = act.playing;
    s.waiting = act.waiting;
    s.canStop = act.canStop();
    s.stop = act.playing > 0 ? T ("Arrêter · ") + juce::String (act.playing) : T ("Arrêter les sons");
    s.stopShort = act.playing > 0 ? s.stop : T ("Arrêter");
    s.stopHelp = withKey (ctx, act.waiting > 0 && act.playing == 0 ? T ("Annuler le son en chargement") : T ("Arrêter tous les sons"), actions::stopAll);
    if (act.canStop()) s.stopHelp << T (" · Clic droit : ce qui joue");
    s.silenceHelp = withKey (ctx, s.silent ? T ("Quitter le silence général") : T ("Silence général : ni voix, ni sons dans l'appel"), actions::silence);
    s.listening = e.monitorEnabled.load();
    s.listenHelp = ! s.voiceOpen ? T ("Ta voix est coupée. Pour entendre seulement les sons, passe par le mixeur casque.")
                                 : withKey (ctx, s.listening ? T ("Arrêter de m'écouter") : T ("M'entendre dans mon casque"), actions::monitor);

    // Trajet réel
    juce::String fault;
    if (e.getWantedOutput().isEmpty())        fault = T ("Aucune sortie choisie");
    else if (e.isOutputMissing())             fault = cables::isCable (e.getWantedOutput()) ? T ("Câble absent") : T ("Sortie débranchée");
    else if (! e.isOutputRunning())           fault = T ("Sortie indisponible");
    else if (e.isInputMissing())              fault = T ("Micro débranché");
    else if (e.getWantedInput().isEmpty())    fault = T ("Aucun micro choisi");
    else if (! e.isInputRunning())            fault = T ("Micro indisponible");
    s.routeOk = fault.isEmpty();

    juce::String cut;
    if (s.silent)       cut = T ("Silence général · aucune diffusion");
    else if (s.trial)   cut = T ("Essai privé · voix hors de l'appel");
    else if (s.unsure)  cut = T ("Relâchement non confirmé · micro coupé");
    else if (held)      cut = muted ? T ("Micro coupé · le restera au relâchement") : T ("Micro coupé pendant le maintien");
    else if (muted)     cut = T ("Micro coupé · sons autorisés");

    s.ink = s.dot = cut.isNotEmpty() ? Theme::rose : Theme::green;
    if (! s.routeOk)
    {
        s.line = fault + (s.silent ? T (" · silence général") : ! s.voiceOpen ? T (" · micro coupé") : juce::String());
        s.ink = s.dot = Theme::orange;
    }
    else if (cut.isNotEmpty()) s.line = cut;
    else if (s.listening && (e.isMonitorMissing() || e.getMonitorProblem().isNotEmpty())) { s.line = T ("Casque débranché · l'appel continue"); s.ink = s.dot = Theme::orange; }
    else { s.line = T ("Sortie vers ") + cables::friendly (e.getCurrentOutputName()); s.ink = Theme::text; }
    return s;
}

bool CallStatus::operator== (const CallStatus& o) const
{
    return voice == o.voice && voiceHelp == o.voiceHelp && fxOn == o.fxOn && mic == o.mic && micHelp == o.micHelp && micLook == o.micLook
        && voiceOpen == o.voiceOpen && silent == o.silent && trial == o.trial && unsure == o.unsure && stop == o.stop && stopHelp == o.stopHelp
        && playing == o.playing && waiting == o.waiting && canStop == o.canStop && silenceHelp == o.silenceHelp && listenHelp == o.listenHelp
        && fxHelp == o.fxHelp && listening == o.listening && line == o.line && dot == o.dot && ink == o.ink && routeOk == o.routeOk;
}

//==============================================================================
VoicePicker::VoicePicker (AppContext& c) : ListComboBox (T ("voix")), ctx (c)
{
    getProperties().set ("bare", true);
    getProperties().set ("px", 16.0);
    getProperties().set ("weight", 600);
    setTitle (T ("Voix active"));
    onChange = [this] { apply (getSelectedId()); };
}

void VoicePicker::showPopup()
{
    const auto shown = getText();
    clear (juce::dontSendNotification);
    auto& v = ctx.engine.voice;
    addItem (T ("Voix naturelle (sans effet)"), 1);
    if (ctx.presets.size() > 0)
    {
        addSectionHeading (T ("Mes voix"));
        for (int i = 0; i < ctx.presets.size(); ++i) addItem (ctx.presets.get (i).name, 1000 + i);
    }
    juce::String category;
    for (int i = 0; i < v.getNumEffects(); ++i)
    {
        auto& fx = v.getEffect (i);
        if (fx.getCategory() != category) { category = fx.getCategory(); addSectionHeading (category); }
        addItem (fx.getName(), 100 + i);
    }
    int now = 1;
    if (v.enabled.load())
    {
        now = 100 + v.selected.load();
        for (int i = 0; i < ctx.presets.size(); ++i)
            if (ctx.presets.hasActive() && ctx.presets.get (i).uid == ctx.presets.getActiveUid()) now = 1000 + i;
    }
    setSelectedId (now, juce::dontSendNotification);
    setText (shown, juce::dontSendNotification);
    ListComboBox::showPopup();
}

void VoicePicker::apply (int id)
{
    auto& v = ctx.engine.voice;
    if (id == 1) { if (v.enabled.load()) ctx.run (actions::fxToggle); }
    else if (id >= 1000 && id - 1000 < ctx.presets.size())
    {
        if (ctx.presets.getActiveUid() != ctx.presets.get (id - 1000).uid || ! v.enabled.load()) ctx.run (PresetManager::actionFor (ctx.presets.get (id - 1000).uid));
    }
    else if (id >= 100 && id - 100 < v.getNumEffects())
    {
        if (v.selected.load() != id - 100 || ! v.enabled.load() || ctx.presets.hasActive()) ctx.run ("fx.select." + v.getEffect (id - 100).getId());
    }
}

CallBar::CallBar (AppContext& c) : ctx (c), voice (c)
{
    for (auto* b : { &mic, &fx, &listen, &stop, &silence })
    {
        b->setRadius (10.0f);
        addAndMakeVisible (*b);
    }
    for (auto* b : { &mic, &fx, &listen, &silence }) b->getProperties().set ("noClickSound", true);
    mic.onClick     = [this] { ctx.run (actions::micMute); };
    fx.onClick      = [this] { ctx.run (actions::fxToggle); };
    listen.onClick  = [this] { ctx.run (actions::monitor); };
    stop.onClick    = [this] { ctx.run (actions::stopAll); };
    stop.onRightClick = [this] { if (onShowActive) onShowActive (stop.getScreenBounds()); };
    silence.onClick = [this] { ctx.run (actions::silence); };
    fx.setIcon (icons::Ui::wand);
    listen.setIcon (icons::Ui::headphones);
    stop.setIcon (icons::Ui::stop);
    silence.setIcon (icons::Ui::mute);
    addAndMakeVisible (voice);
    addAndMakeVisible (micMeter);
    addAndMakeVisible (outMeter);
    setFocusContainerType (FocusContainerType::none);
}

void CallBar::sync (const CallStatus& s)
{
    if (s == status && ! mic.getText().isEmpty()) return;
    status = s;
    voice.setText (s.voice, juce::dontSendNotification);
    voice.setTooltip (s.voiceHelp);
    mic.setIcon (s.voiceOpen ? icons::Ui::mic : icons::Ui::micOff);
    mic.setLook (s.micLook);
    mic.setHelp (s.micHelp);
    fx.setLook (s.fxOn ? Look::chosen : Look::normal);
    fx.setHelp (s.fxHelp);
    listen.setEnabled (s.voiceOpen || s.listening);
    listen.setLook (s.listening && s.voiceOpen ? Look::own : Look::normal);
    listen.setHelp (s.listenHelp, T ("M'écouter"));
    stop.setLook (s.canStop ? Look::hot : Look::normal);
    stop.setHelp (s.stopHelp, T ("Arrêter les sons"));
    silence.setLook (s.silent ? Look::off : Look::normal);
    silence.setHelp (s.silenceHelp, T ("Silence général"));
    resized();
    repaint();
}

void CallBar::resized()
{
    // Deux repères : 960 (variante courte) et 1280 ; entre les deux on interpole, au-delà on s'ancre à droite
    const float w = (float) getWidth();
    const bool tight = w < 1100.0f;
    const float t = juce::jlimit (0.0f, 1.0f, (w - 960.0f) / 320.0f);
    const float shift = w > 1280.0f ? w - 1280.0f : tight ? w - 960.0f : 0.0f;
    auto at = [&] (float x0, float w0, float x1, float w1)
    {
        const float k = tight ? 0.0f : t;
        return juce::Rectangle<float> (x0 + (x1 - x0) * k + shift, 18.0f, w0 + (w1 - w0) * k, 44.0f).toNearestInt();
    };
    brandX = tight ? 16 : 24;
    separatorX = brandX + (tight ? 149 : 156);
    voiceX = separatorX + (tight ? 18 : 24);

    mic.setBounds (at (324, 137, 416, 153));
    fx.setBounds (at (469, 98, 577, 126));
    listen.setBounds (at (575, 42, 711, 127));
    stop.setBounds (at (637, 101, 870, 132));
    silence.setBounds (at (746, 46, 1010, 98));
    midSeparator = tight ? 0 : (listen.getRight() + stop.getX()) / 2;

    auto choose = [] (FlatButton& b, const juce::String& full, const juce::String& shorter, float big)
    {
        b.setFontSize (big);
        b.setText (full);
        if (b.getIdealWidth (12) > b.getWidth()) b.setFontSize (13.0f);
        if (b.getIdealWidth (6) > b.getWidth()) b.setText (shorter);
    };
    choose (mic, status.mic, status.mic, 14.0f);
    choose (fx, status.fxOn ? T ("Effet actif") : T ("Effet coupé"), status.fxOn ? T ("Effet") : T ("Coupé"), 14.0f);
    choose (listen, T ("M'écouter"), {}, 14.0f);
    choose (stop, status.stop, status.stopShort, 13.0f);
    choose (silence, T ("Silence"), {}, 13.0f);

    const int mx = getWidth() - (tight ? 113 : 113);
    micMeter.setBounds (mx, 25, 90, 8);
    outMeter.setBounds (mx, 47, 90, 8);
    const float px = juce::jlimit (14.0f, 16.0f, 14.0f + (w - 1100.0f) / 50.0f);
    voice.getProperties().set ("px", px);
    voice.setBounds (voiceX - 9, 38, juce::jmax (60, juce::jmin (mic.getX() + 1 - voiceX, (int) Theme::widthOf (Theme::type (px, 600), status.voice) + 52)), 26);
    voice.resized();                                                // reprend la taille du texte
}

void CallBar::paint (juce::Graphics& g)
{
    g.fillAll (Theme::top);
    g.setColour (Theme::border);
    g.fillRect (0, height - 1, getWidth(), 1);
    drawLogo (g, { (float) brandX, 20.0f, 40.0f, 40.0f });
    Theme::label (g, "VoixLab", { (float) brandX + 52.0f, 20.0f, 100.0f, 40.0f }, Theme::type (22.0f, 700), juce::Colours::white);
    g.setColour (Theme::border);
    g.fillRect (separatorX, 22, 1, 36);
    if (midSeparator > 0) { g.setColour (juce::Colour (0xff1e222d)); g.fillRect (midSeparator, 24, 1, 32); }
    Theme::label (g, T ("VOIX ACTIVE"), { (float) voiceX, 18.0f, (float) (mic.getX() - voiceX - 8), 20.0f }, Theme::caps(), Theme::dim);
    icons::draw (g, icons::Ui::mic, { (float) micMeter.getX() - 22.0f, 22.0f, 14.0f, 14.0f }, Theme::dim);
    icons::draw (g, icons::Ui::speaker, { (float) outMeter.getX() - 22.0f, 44.0f, 14.0f, 14.0f }, Theme::dim);
}

//==============================================================================
NavBar::Tab::Tab (const juce::String& n, icons::Ui i) : juce::Button (n), text (n), icon (i)
{
    setTitle (n);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    getProperties().set ("noClickSound", true);
}

void NavBar::Tab::paintButton (juce::Graphics& g, bool over, bool)
{
    const float on = anim::follow (*this, "on", getToggleState() ? 1.0f : 0.0f, 120.0f);
    const float hov = anim::follow (*this, "hov", over ? 1.0f : 0.0f, 90.0f);
    const auto ink = Theme::sub.interpolatedWith (Theme::text, hov).interpolatedWith (Theme::accentText, on);
    const float h = (float) getHeight();
    icons::draw (g, icon, { 6.0f, h * 0.5f - 9.0f, 18.0f, 18.0f }, ink);
    Theme::label (g, text, { 33.0f, 0.0f, (float) getWidth() - 34.0f, h }, Theme::type (15.0f, 600), ink);
    if (on > 0.0f)
    {
        g.setColour (Theme::accent.withAlpha (on));
        g.fillRoundedRectangle ((float) getWidth() * 0.5f * (1.0f - on), h - 3.0f, (float) getWidth() * on, 4.0f, 2.0f);
    }
}

NavBar::NavBar (AppContext& c) : ctx (c)
{
    profile.getProperties().set ("bare", true);
    profile.getProperties().set ("px", 14.0);
    profile.getProperties().set ("weight", 600);
    profile.getProperties().set ("glyph", (int) voixlab_art::Id::iSliders);
    ListComboBox::reachWithKeyboard (profile);
    profile.open = [this] { showProfiles(); };
    addAndMakeVisible (profile);
    compact.setHelp (T ("Mode compact : une petite fenêtre avec l'essentiel"), T ("Mode compact"));
    compact.setIconSize (19.0f);
    addAndMakeVisible (compact);
    mini.setIconSize (19.0f);
    addAndMakeVisible (mini);
    setMiniOn (false);
}

void NavBar::addTab (const juce::String& name, icons::Ui icon)
{
    const int i = tabs.size();
    auto* t = tabs.add (new Tab (name, icon));
    t->onClick = [this, i]
    {
        if (i == selected) return;
        uisound::play (UiSound::tab, 1.0f, (float) i * 2.0f);
        if (onChange) onChange (i);
    };
    addAndMakeVisible (t);
    setSelected (selected);
    resized();
}

void NavBar::setSelected (int index)
{
    selected = index;
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == index, juce::dontSendNotification);
}

void NavBar::resized()
{
    const int margin = getWidth() < 1100 ? 16 : 24;
    int x = margin;
    for (auto* t : tabs)
    {
        const int w = 51 + (int) std::ceil (Theme::widthOf (Theme::type (15.0f, 600), t->text));
        t->setBounds (x, 0, w, height);
        x += w + 12;
    }
    auto right = getLocalBounds().withTrimmedRight (margin);
    mini.setBounds (right.removeFromRight (40).withSizeKeepingCentre (40, 40));
    right.removeFromRight (11);
    compact.setBounds (right.removeFromRight (40).withSizeKeepingCentre (40, 40));
    right.removeFromRight (12);
    separatorX = right.getRight();
    right.removeFromRight (11);
    const int pw = juce::jlimit (130, 190, 70 + (int) std::ceil (Theme::widthOf (Theme::type (14.0f, 600), profile.getText())));
    const auto place = right.removeFromRight (pw).withSizeKeepingCentre (pw, 40);
    profile.setBounds (place);
    profile.setVisible (place.getX() > x - 4);
}

void NavBar::syncProfile()
{
    const auto& p = ctx.profiles.getActive();
    const bool modified = ctx.profiles.isModified(), locked = ctx.profiles.isLocked();
    const auto text = p.name + (modified ? T (" •") : juce::String());
    const int glyph = (int) (locked ? voixlab_art::Id::iLock : profileGlyph (p));
    if (text == profile.getText() && (int) profile.getProperties()["glyph"] == glyph) return;
    profile.getProperties().set ("glyph", glyph);
    profile.setText (text, juce::dontSendNotification);
    profile.setTitle (T ("Profil : ") + p.name);
    profile.setTooltip (locked ? T ("Profil verrouillé : il ne change plus tout seul") : modified ? T ("Profil « ") + p.name + T (" », avec des changements pas encore enregistrés") : T ("Profil actif"));
    resized();
    profile.repaint();
}

voixlab_art::Id profileGlyph (const Profile& p)
{
    using G = voixlab_art::Id;
    static const G list[] = { G::iGame, G::iMic, G::iLevel, G::iListen, G::iScreen, G::iStar };
    return Profiles::isCommon (p) ? G::iSliders : list[juce::jlimit (0, (int) std::size (list) - 1, p.icon)];
}

void NavBar::showProfiles()
{
    auto& all = ctx.profiles;
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addSectionHeader (T ("Profil"));
    int i = 0;
    for (auto& p : all.getAll())
    {
        const auto key = ctx.hotkeys.getBinding (actions::profile + p.uid);
        m.addItem (100 + i++, key.isValid() ? p.name + "   (" + key.toDisplayString() + ")" : p.name, true, p.uid == all.getActive().uid);
    }
    m.addSeparator();
    if (all.isModified())
    {
        m.addItem (1, T ("Enregistrer les changements dans « ") + all.getActive().name + T (" »"));
        m.addItem (2, T ("Annuler les changements"));
        m.addSeparator();
    }
    if (all.hasAutomatic())
    {
        m.addItem (3, T ("Changer tout seul selon l'appli"), true, all.isAutomaticOn());
        m.addItem (4, T ("Verrouiller ce profil"), all.isAutomaticOn(), all.isLocked());
    }
    m.addItem (5, all.getAll().size() > 1 ? T ("Gérer les profils…") : T ("Créer un profil…"));
    uisound::play (UiSound::popup);
    juce::Component::SafePointer<NavBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&profile).withMinimumWidth (240), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& c = safe->ctx;
        auto& ps = c.profiles;
        if (r >= 100 && r - 100 < (int) ps.getAll().size()) c.run (actions::profile + ps.getAll()[(size_t) (r - 100)].uid);
        else if (r == 1) { const auto n = ps.getActive().name; ps.saveChanges(); c.notify (T ("Profil « ") + n + T (" » mis à jour."), false); }
        else if (r == 2) { ps.revertChanges(); c.notify (T ("Changements annulés."), false); }
        else if (r == 3) ps.setAutomaticOn (! ps.isAutomaticOn());
        else if (r == 4) ps.setLocked (! ps.isLocked());
        else if (r == 5) c.goTo (3, "profils");
    });
}

void NavBar::setMiniOn (bool on)
{
    mini.setLook (on ? FlatButton::Look::chosen : FlatButton::Look::ghost);
    mini.setHelp (on ? T ("Cacher la mini-fenêtre") : T ("Mini-fenêtre par-dessus ton jeu"), T ("Mini-fenêtre"));
}

void NavBar::paint (juce::Graphics& g)
{
    g.fillAll (Theme::nav);
    g.setColour (Theme::border);
    g.fillRect (separatorX, 17, 1, 22);
    g.setColour (Theme::border);
    g.fillRect (0, height - 1, getWidth(), 1);
}

//==============================================================================
StatusBar::Item::Item (const juce::String& n, icons::Ui i) : juce::Button (n), text (n), icon (i)
{
    setTitle (n);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
}

int StatusBar::Item::idealWidth() const { return 26 + (int) std::ceil (Theme::widthOf (Theme::type (13.0f, 500), text)) + 9; }

void StatusBar::Item::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 90.0f);
    const float cy = (float) getHeight() * 0.5f;
    if (hov > 0.0f) { g.setColour (juce::Colours::white.withAlpha (0.05f * hov)); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.0f, 6.0f), 7.0f); }
    icons::draw (g, icon, { 0.0f, cy - 9.0f, 18.0f, 18.0f }, iconColour);
    Theme::label (g, text, { 26.0f, 0.0f, (float) getWidth() - 26.0f, (float) getHeight() }, Theme::type (13.0f, 500), Theme::sub.interpolatedWith (Theme::text, hov));
}

StatusBar::StatusBar (AppContext& c)
    : ctx (c), noise (T ("Réduction de bruit"), icons::Ui::noise), delay (T ("Délai indisponible"), icons::Ui::timer),
      mixer (T ("Mixeur casque"), icons::Ui::sliders)
{
    noise.getProperties().set ("noClickSound", true);
    noise.onClick = [this]
    {
        const bool on = ! ctx.engine.noise.enabled.load();
        ctx.engine.noise.enabled = on;
        ctx.settings.set ("mic.noise", on);
        uisound::play (on ? UiSound::toggleOn : UiSound::toggleOff);
        ctx.notify (on ? T ("Réduction de bruit activée") : T ("Réduction de bruit coupée"), false);
        tick = 0;
        sync (status);
    };
    delay.onClick = [this] { ctx.goTo (3, {}); };
    mixer.setTooltip (T ("Ce que tu entends dans ton casque : ta voix, les sons, le volume général"));
    mixer.getProperties().set ("noClickSound", true);
    mixer.onClick = [this] { if (onMixer) onMixer (mixer.getScreenBounds()); };
    for (auto* i : { &noise, &delay, &mixer }) addAndMakeVisible (*i);
    resume.setText (T ("Rétablir mon micro"));
    resume.setLook (Look::off);
    resume.setFontSize (12.0f);
    resume.setIcon (icons::Ui::mic);
    resume.setIconSize (15.0f);
    resume.getProperties().set ("noClickSound", true);
    resume.onClick = [this] { ctx.run (actions::micMute); };
    addChildComponent (resume);
}

void StatusBar::sync (const CallStatus& s)
{
    if (s != status)
    {
        status = s;
        resume.setVisible (s.unsure);
        resized();
        repaint();
    }
    if (tick++ % 10 != 0) return;
    const bool on = ctx.engine.noise.enabled.load();
    const auto colour = on ? Theme::aqua : Theme::disabledText.withAlpha (0.7f);
    if (noise.iconColour != colour || noise.getTooltip().isEmpty())
    {
        noise.iconColour = colour;
        noise.setTooltip (on ? T ("Réduction de bruit activée. Clique pour la couper.") : T ("Réduction de bruit coupée (ventilateur, clavier, rue…). Clique pour l'activer."));
        noise.setToggleState (on, juce::dontSendNotification);
        noise.repaint();
    }
    const auto d = ctx.engine.getDelay();
    const int ms = juce::roundToInt (d.total());
    // on ne change le chiffre que s'il bouge vraiment (la réserve du pont varie un peu en permanence)
    static constexpr int kStep = 3;
    const int shown = delay.getProperties().getWithDefault ("ms", -1);
    if (d.known != (shown >= 0) || (d.known && std::abs (ms - shown) >= kStep))
    {
        delay.getProperties().set ("ms", d.known ? ms : -1);
        delay.text = d.known ? T ("Délai estimé  ") + juce::String (ms) + " ms" : T ("Délai indisponible");
        delay.setTitle (delay.text);
        delay.setTooltip (d.known ? T ("Entre ta bouche et la sortie de VoixLab. L'appel ajoute son propre délai.") : T ("Le micro ou la sortie n'est pas ouvert"));
        resized();
        repaint();
    }
}

void StatusBar::resized()
{
    const int margin = getWidth() < 1100 ? 16 : 24;
    int x = getWidth() - margin;
    separators.clear();
    for (auto* i : { &mixer, &delay, &noise })
    {
        const int w = i->idealWidth();
        x -= w;
        i->setBounds (x, 0, w, getHeight());
        x -= 16;
        if (i != &noise) separators.push_back (x);
        x -= 17;
    }
    lineArea = getLocalBounds().withRight (noise.getX() - 12);
    if (resume.isVisible())
    {
        const int tw = (int) Theme::widthOf (Theme::type (13.0f, 600), status.line);
        resume.setBounds (margin + 20 + tw + 14, 7, resume.getIdealWidth (22), 30);
    }
}

void StatusBar::paint (juce::Graphics& g)
{
    g.fillAll (status.silent ? juce::Colour (0xff311a27) : Theme::top);
    g.setColour (status.silent ? juce::Colour (0xff82394b) : Theme::border);
    g.fillRect (0, 0, getWidth(), 1);
    const float x = getWidth() < 1100 ? 16.0f : 24.0f, cy = (float) height * 0.5f;
    g.setColour (status.dot);
    g.fillEllipse (x + 1.0f, cy - 4.0f, 8.0f, 8.0f);
    Theme::label (g, status.line, lineArea.toFloat().withLeft (x + 20.0f), Theme::type (13.0f, 600), status.ink);
    g.setColour (juce::Colour (0xff1e222d));
    for (int s : separators) g.fillRect (s, 14, 1, 16);
}

void StatusBar::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (! status.routeOk && lineArea.contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void StatusBar::mouseUp (const juce::MouseEvent& e)
{
    if (! status.routeOk && lineArea.contains (e.getPosition())) ctx.goTo (3, {});
}

//==============================================================================
namespace { std::unique_ptr<Popover> popover; }

void Popover::show (juce::Component& host, std::unique_ptr<juce::Component> c, juce::Rectangle<int> screenAnchor)
{
    dismiss();
    popover.reset (new Popover());
    popover->before = juce::Component::getCurrentlyFocusedComponent();
    popover->content = std::move (c);
    popover->anchor = host.getLocalArea (nullptr, screenAnchor);
    popover->setWantsKeyboardFocus (true);
    popover->setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    popover->addAndMakeVisible (*popover->content);
    host.addAndMakeVisible (*popover);
    popover->setBounds (host.getLocalBounds());
    popover->toFront (false);
    popover->grabKeyboardFocus();
    anim::fadeIn (*popover->content, 160.0f, 6.0f);
}

void Popover::dismiss()
{
    if (popover == nullptr) return;
    std::shared_ptr<Popover> old (popover.release());
    old->setVisible (false);
    if (auto* p = old->getParentComponent())
    {
        p->removeChildComponent (old.get());
        if (old->before != nullptr && old->before->isShowing()) old->before->grabKeyboardFocus();
        else p->grabKeyboardFocus();
    }
    juce::MessageManager::callAsync ([old] {});
}

bool Popover::isOpen() { return popover != nullptr; }

void Popover::resized()
{
    if (content == nullptr) return;
    const int w = juce::jmin (content->getWidth(), getWidth() - 16), h = juce::jmin (content->getHeight(), getHeight() - 16);
    const int x = juce::jlimit (8, juce::jmax (8, getWidth() - w - 24), anchor.getRight() - w + 9);
    const bool above = anchor.getY() - h - 12 >= 8;
    content->setBounds (x, above ? anchor.getY() - h - 12 : juce::jmin (anchor.getBottom() + 8, getHeight() - h - 8), w, h);
}

void Popover::paint (juce::Graphics& g)
{
    if (content != nullptr) Theme::drawShadow (g, content->getBounds().toFloat(), 14.0f, 1.3f, 8.0f);
}

void Popover::mouseDown (const juce::MouseEvent&) { dismiss(); }
bool Popover::keyPressed (const juce::KeyPress& k)
{
    if (k.isKeyCode (juce::KeyPress::escapeKey)) { dismiss(); return true; }
    return false;
}

//==============================================================================
MixerPanel::MixerPanel (AppContext& c)
    : ctx (c),
      voice  (T ("Ma voix"), {}, {}, volume200::format, Theme::accentText, 0.5f),
      sounds (T ("Sons de la soundboard"), {}, {}, volume200::format, Theme::aqua, 0.5f),
      master (T ("Volume général de l'écoute"), {}, {}, nullptr, Theme::cyan, 0.8f)
{
    auto& e = ctx.engine;
    listen.setToggleState (e.monitorEnabled.load(), juce::dontSendNotification);
    listen.onClick = [this]
    {
        ctx.engine.monitorEnabled = listen.getToggleState();
        ctx.applyMonitor();
    };
    closeButton.setHelp (T ("Fermer"));
    closeButton.onClick = [] { Popover::dismiss(); };
    voice.setValue (volume200::toSlider (e.monitorVoiceVolume.load()));
    sounds.setValue (volume200::toSlider (e.monitorSoundsVolume.load()));
    master.setValue (e.monitorVolume.load());
    voice.setMarker (0.5f, {});
    sounds.setMarker (0.5f, {});
    voice.onChange = [this] (float v)
    {
        ctx.engine.monitorVoiceVolume = volume200::toGain (v);
        ctx.settings.set ("monitor.voiceVol", volume200::toGain (v));
    };
    sounds.onChange = [this] (float v)
    {
        ctx.engine.monitorSoundsVolume = volume200::toGain (v);
        ctx.settings.set ("monitor.soundsVol", volume200::toGain (v));
    };
    master.onChange = [this] (float v)
    {
        ctx.engine.monitorVolume = v;
        ctx.settings.set ("monitor.volume", v);
    };
    for (auto* child : std::initializer_list<juce::Component*> { &listen, &closeButton, &voice, &sounds, &master }) addAndMakeVisible (child);
    timerCallback();
    startTimerHz (5);
    setSize (390, 396);
}

void MixerPanel::timerCallback()
{
    auto& e = ctx.engine;
    listen.setToggleState (e.monitorEnabled.load(), juce::dontSendNotification);
    const auto wanted = ctx.settings.getString ("monitor.device");
    const auto name = wanted.isNotEmpty() ? wanted : T ("Aucun casque choisi (Réglages > Audio)");
    const bool ok = wanted.isNotEmpty() && ! (e.monitorEnabled.load() && (e.isMonitorMissing() || e.getMonitorProblem().isNotEmpty()));
    if (name != device || ok != deviceOk) { device = name; deviceOk = ok; repaint(); }
}

void MixerPanel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    Theme::card (g, r, 14.0f, Theme::panel, Theme::line);
    icons::draw (g, icons::Ui::headphones, { 23.0f, 23.0f, 20.0f, 20.0f }, Theme::accentText);
    Theme::label (g, T ("Mixeur casque"), { 58.0f, 20.0f, 250.0f, 26.0f }, Theme::type (18.0f, 700), juce::Colours::white);
    Theme::label (g, T ("Ces niveaux concernent ton casque uniquement."), { 24.0f, 60.0f, 342.0f, 20.0f }, Theme::type (14.0f), Theme::sub);
    Theme::rule (g, 24.0f, 366.0f, 96.0f);
    Theme::label (g, T ("M'écouter"), { 24.0f, 114.0f, 250.0f, 24.0f }, Theme::type (15.0f, 600), Theme::text);
    icons::draw (g, deviceOk ? icons::Ui::lock : icons::Ui::warning, { 24.0f, 360.0f, 16.0f, 16.0f }, deviceOk ? Theme::dim : Theme::orange);
    Theme::label (g, device, { 50.0f, 358.0f, 316.0f, 20.0f }, Theme::type (13.0f, 500), deviceOk ? Theme::sub : Theme::orange);
}

void MixerPanel::resized()
{
    closeButton.setBounds (338, 13, 40, 40);
    listen.setBounds (323, 110, 48, 32);
    voice.setBounds (24, 162, 342, 46);
    sounds.setBounds (24, 230, 342, 46);
    master.setBounds (24, 298, 342, 46);
}
