#include "MiniViews.h"
#include "SoundboardPage.h"
#include "../Actions.h"

using Look = FlatButton::Look;

juce::StringArray quickSounds (AppContext& ctx, int n)
{
    juce::StringArray out;
    std::map<juce::String, int> rank;
    const auto order = ctx.deck.getManualOrder();
    for (int i = 0; i < order.size(); ++i) rank[order[i]] = i;
    std::vector<std::pair<int, juce::String>> favourites;
    for (auto& e : ctx.library.getEntries()) if (e.favourite && ! e.failed) favourites.push_back ({ rank.count (e.key) ? rank[e.key] : 1 << 20, e.key });
    std::stable_sort (favourites.begin(), favourites.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    for (auto& f : favourites) if (out.size() < n) out.add (f.second);
    for (auto& k : ctx.deck.getRecent()) if (out.size() < n && ctx.library.find (k) != nullptr) out.addIfNotAlreadyThere (k);
    for (auto& e : ctx.library.getEntries()) if (out.size() < n && ! e.failed) out.addIfNotAlreadyThere (e.key);
    return out;
}

//==============================================================================
LineSlider::LineSlider (juce::String n, int w, juce::Colour c, std::function<juce::String (float)> f, std::function<void (float)> fn)
    : name (std::move (n)), nameW (w), colour (c), format (std::move (f))
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (0.0, 1.0, 0.0);
    slider.setColour (juce::Slider::trackColourId, c);
    slider.setTitle (name);
    slider.setMouseClickGrabsKeyboardFocus (false);
    slider.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    slider.onValueChange = [this, fn] { repaint(); fn ((float) slider.getValue()); };
    addAndMakeVisible (slider);
}

void LineSlider::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    Theme::label (g, name, r.withWidth ((float) nameW - 8.0f), Theme::type (14.0f, 600), px > 13.5f ? Theme::sub : Theme::text);
    Theme::label (g, format ((float) slider.getValue()), r.withTrimmedLeft (r.getWidth() - (float) valueW), Theme::type (px, 600), colour, juce::Justification::centredRight);
}

//==============================================================================
CompactView::Quick::Quick() : juce::Button ("son")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    getProperties().set ("noClickSound", true);
}

void CompactView::Quick::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", isEnabled() && (over || down) ? 1.0f : 0.0f, 90.0f);
    const auto r = getLocalBounds().toFloat();
    Theme::card (g, r, 9.0f, Theme::panel2, Theme::border.interpolatedWith (juce::Colour (0xff6a7288), hov));
    const auto ink = isEnabled() ? colour : Theme::disabledText;
    icons::draw (g, waiting ? icons::Ui::clock : where >= 0.0f ? icons::Ui::stop : icons::Ui::play, { 13.0f, 14.0f, 13.0f, 13.0f }, ink);
    Theme::label (g, name, { 35.0f, 9.0f, r.getWidth() - 43.0f, 22.0f }, Theme::type (13.0f, 600), isEnabled() ? Theme::text : Theme::disabledText);
    drawBars (g, wave, { 15.0f, 36.0f, r.getWidth() - 30.0f, 16.0f }, ink, where);
}

CompactView::CompactView (AppContext& c) : ctx (c), voice (c),
    volume (T ("Volume des sons"), 132, Theme::aqua, volume300::format, [this] (float v)
    {
        ctx.engine.sounds.masterGain = volume300::toGain (v);
        ctx.engine.uiSounds.preview.masterGain = volume300::toGain (v);
        ctx.settings.set ("sb.master", volume300::toGain (v));
    })
{
    setTitle (T ("Mode compact"));
    voice.getProperties().set ("px", 18.0);
    voice.getProperties().set ("weight", 700);
    fx.setFontSize (13.0f);
    fx.onClick = [this] { ctx.run (actions::fxToggle); };
    pin.setIcon (icons::Ui::pin);
    pin.setLook (Look::ghost);
    pin.onClick = [this] { if (onPin) onPin (pin.getLook() == Look::ghost); };
    expand.setIcon (icons::Ui::expand);
    expand.setLook (Look::ghost);
    expand.setHelp (T ("Revenir à la fenêtre complète"));
    expand.onClick = [this] { if (onExpand) onExpand(); };
    mic.onClick = [this] { ctx.run (actions::micMute); };
    stop.setIcon (icons::Ui::stop);
    stop.setIconSize (15.0f);
    stop.onClick = [this] { ctx.run (actions::stopAll); };
    silence.setText (T ("Silence"));
    silence.setIcon (icons::Ui::mute);
    silence.onClick = [this] { ctx.run (actions::silence); };
    for (auto* w : std::initializer_list<juce::Component*> { &voice, &fx, &micMeter, &outMeter, &pin, &expand, &mic, &stop, &silence, &volume }) addAndMakeVisible (w);
    for (int i = 0; i < 3; ++i)
    {
        auto* q = quick.add (new Quick());
        q->onClick = [this, q] { if (q->key.isNotEmpty()) ctx.deck.toggle (q->key); };
        addAndMakeVisible (q);
    }
    setPinned (false);
}

void CompactView::setPinned (bool on)
{
    pin.setLook (on ? Look::chosen : Look::ghost);
    pin.setHelp (on ? T ("Ne plus garder au premier plan") : T ("Garder au premier plan"));
}

void CompactView::sync (const CallStatus& s)
{
    if (s != status)
    {
        status = s;
        voice.setText (s.voice, juce::dontSendNotification);
        voice.setTooltip (s.voiceHelp);
        fx.setText (s.fxOn ? T ("Effet actif") : T ("Sans effet"));
        fx.setIcon (icons::Ui::wand);
        fx.setLook (s.fxOn ? Look::chosen : Look::normal);
        fx.setHelp (s.fxHelp);
        mic.setText (s.mic);
        mic.setIcon (s.voiceOpen ? icons::Ui::mic : icons::Ui::micOff);
        mic.setLook (s.micLook);
        mic.setHelp (s.micHelp);
        stop.setText (s.stop);
        stop.setLook (s.canStop ? Look::hot : Look::normal);
        stop.setHelp (s.stopHelp);
        silence.setLook (s.silent ? Look::off : Look::normal);
        silence.setHelp (s.silenceHelp);
        repaint();
    }
    if (++tick % 30 == 1)
    {
        const auto keys = quickSounds (ctx, 3);
        for (int i = 0; i < quick.size(); ++i)
        {
            auto& q = *quick[i];
            const auto k = i < keys.size() ? keys[i] : juce::String();
            const auto* e = ctx.library.find (k);
            if (k == q.key && (e == nullptr || e->displayName == q.name) && (! q.wave.empty() || e == nullptr || e->data == nullptr)) continue;
            q.key = k;
            q.name = e != nullptr ? e->displayName : juce::String();
            q.colour = soundColour (k);
            q.wave.clear();
            if (e != nullptr && e->data != nullptr) { q.wave.assign (60, 0.0f); for (size_t n = 0; n < e->data->wave.size(); ++n) { auto& b = q.wave[n * 60 / e->data->wave.size()]; b = juce::jmax (b, e->data->wave[n]); } }
            else if (e != nullptr) ctx.deck.loadSoon (k);
            q.setVisible (e != nullptr);
            q.setTitle (q.name + T (", jouer dans l'appel"));
            q.setTooltip (T ("Jouer dans l'appel. Un second clic l'arrête."));
            q.repaint();
        }
        repaint();
    }
    std::map<juce::String, float> on;
    for (auto& p : ctx.engine.sounds.getPlayingSnapshot()) on[p.key] = p.position;
    for (auto* q : quick)
    {
        const auto it = on.find (q->key);
        const float w = it != on.end() ? it->second : -1.0f;
        const bool waiting = ctx.deck.isPreparing (q->key, Deck::Where::call);
        q->setEnabled (! s.silent);
        if (w != q->where || waiting != q->waiting) { q->where = w; q->waiting = waiting; q->repaint(); }
    }
    volume.set (volume300::toSlider (ctx.engine.sounds.masterGain.load()));
}

void CompactView::resized()
{
    const int w = getWidth(), m = 16;
    auto top = getLocalBounds().reduced (m, 0).withTop (12).withHeight (36);
    top.removeFromLeft (40);
    expand.setBounds (top.removeFromRight (34).translated (3, 0));
    top.removeFromRight (5);
    pin.setBounds (top.removeFromRight (34).translated (3, 0));
    top.removeFromRight (12);
    auto meters = top.removeFromRight (102);
    micMeter.setBounds (meters.getRight() - 84, 16, 84, 12);
    outMeter.setBounds (meters.getRight() - 84, 33, 84, 12);
    top.removeFromRight (22);
    fx.setBounds (top.removeFromRight (120));
    top.removeFromRight (6);
    voice.setBounds (top);

    auto row = getLocalBounds().reduced (m, 0).withTop (64).withHeight (43);
    const int free = row.getWidth() - 16;
    mic.setBounds (row.removeFromLeft (free * 158 / 472));
    row.removeFromLeft (8);
    stop.setBounds (row.removeFromLeft (free * 176 / 472));
    row.removeFromLeft (8);
    silence.setBounds (row);

    auto cards = getLocalBounds().reduced (m, 0).withTop (158).withHeight (60);
    const int cw = (cards.getWidth() - 16) / 3;
    for (auto* q : quick) { q->setBounds (cards.removeFromLeft (cw)); cards.removeFromLeft (8); }
    volume.setBounds (m, 242, w - 2 * m, 36);
}

void CompactView::paint (juce::Graphics& g)
{
    g.fillAll (Theme::top);
    drawLogo (g, { 16.0f, 14.0f, 32.0f, 32.0f });
    icons::draw (g, icons::Ui::mic, { (float) micMeter.getX() - 19.0f, 15.0f, 13.0f, 13.0f }, Theme::sub);
    icons::draw (g, icons::Ui::speaker, { (float) micMeter.getX() - 19.0f, 32.0f, 13.0f, 13.0f }, Theme::sub);
    Theme::label (g, T ("Favoris"), { 16.0f, 126.0f, 200.0f, 22.0f }, Theme::type (14.0f, 600), Theme::text);
    Theme::label (g, status.silent ? T ("Silence général : rien ne part") : ! status.routeOk ? status.line : T ("Jouer dans l'appel"), { 120.0f, 126.0f, (float) getWidth() - 136.0f, 22.0f }, Theme::type (13.0f), status.silent ? Theme::rose : ! status.routeOk ? Theme::orange : Theme::sub, juce::Justification::centredRight);
    if (ctx.library.getEntries().empty()) Theme::label (g, T ("Ajoute des sons dans la fenêtre complète."), { 16.0f, 158.0f, (float) getWidth() - 32.0f, 60.0f }, Theme::type (13.0f), Theme::dim, juce::Justification::centred);
}

//==============================================================================
MiniWindow::MiniWindow (AppContext& c) : ctx (c),
    sounds (T ("Sons"), 82, Theme::aqua, volume300::format, [this] (float v)
    {
        ctx.engine.sounds.masterGain = volume300::toGain (v);
        ctx.engine.uiSounds.preview.masterGain = volume300::toGain (v);
        ctx.settings.set ("sb.master", volume300::toGain (v));
    }),
    phones (T ("Casque"), 82, Theme::accentText, [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }, [this] (float v) { ctx.engine.monitorVolume = v; ctx.settings.set ("monitor.volume", v); })
{
    setTitle (T ("Mini-fenêtre VoixLab"));
    setMouseClickGrabsKeyboardFocus (false);              // un clic ne prend jamais le clavier au jeu
    setWantsKeyboardFocus (false);
    setAlwaysOnTop (true);
    setOpaque (false);
    lock.setLook (Look::ghost);
    lock.setIcon (icons::Ui::lock);
    lock.onClick = [this] { ctx.settings.set ("mini.lock", ! ctx.settings.getBool ("mini.lock", false)); applySettings(); };
    unfold.setLook (Look::ghost);
    unfold.onClick = [this] { ctx.settings.set ("mini.view", face == open ? 0 : 1); applySettings(); };
    close.setLook (Look::ghost);
    close.setIcon (icons::Ui::close);
    close.setHelp (T ("Fermer la mini-fenêtre (la rouvrir : Réglages, menu près de l'horloge, ou ta touche)"));
    close.onClick = [this] { ctx.run (actions::mini); };
    mic.onClick = [this] { ctx.run (actions::micMute); };
    stop.setIcon (icons::Ui::stop);
    stop.setIconSize (14.0f);
    stop.onClick = [this] { ctx.run (actions::stopAll); };
    silence.setIcon (icons::Ui::mute);
    silence.onClick = [this] { ctx.run (actions::silence); };
    for (auto* b : { &lock, &unfold, &close, &mic, &stop, &silence }) { b->setFontSize (13.0f); content.addAndMakeVisible (*b); }
    for (auto* b : { &lock, &unfold, &close }) b->setIconSize (16.0f);
    for (int i = 0; i < 3; ++i)
    {
        auto* b = quick.add (new FlatButton ({}, icons::Ui::play));
        b->setFontSize (13.0f);
        b->setIconSize (14.0f);
        b->getProperties().set ("noClickSound", true);
        b->onClick = [this, i] { if (i < quickKeys.size()) ctx.deck.toggle (quickKeys[i]); };
        content.addAndMakeVisible (b);
    }
    sounds.setPx (13.0f);
    phones.setPx (13.0f);
    content.addAndMakeVisible (sounds);
    content.addAndMakeVisible (phones);
    addAndMakeVisible (content);

    // Un clic ici ne prend jamais le clavier au jeu
    std::function<void (juce::Component&)> keepOut = [&keepOut] (juce::Component& c)
    {
        c.setMouseClickGrabsKeyboardFocus (false);
        c.setWantsKeyboardFocus (false);
        for (auto* child : c.getChildren()) keepOut (*child);
    };
    keepOut (*this);
    applySettings();
}

MiniWindow::~MiniWindow() { stopTimer(); removeFromDesktop(); }

void MiniWindow::applySettings()
{
    auto& s = ctx.settings;
    const bool want = s.getBool ("mini.on", false), pass = s.getBool ("mini.through", false);
    scale = juce::jlimit (0.75f, 1.75f, s.getFloat ("mini.scale", 1.0f));
    if (! want) { stopTimer(); setVisible (false); if (isOnDesktop()) removeFromDesktop(); onScreen = false; return; }
    if (! isOnDesktop() || pass != through)
    {
        through = pass;
        using P = juce::ComponentPeer;
        addToDesktop (P::windowIsSemiTransparent | P::windowIgnoresKeyPresses | (through ? P::windowIgnoresMouseClicks : 0));
        sysint::neverActivate (getWindowHandle());
    }
    const bool locked = s.getBool ("mini.lock", false);
    lock.setIconColour (locked ? Theme::accentText : juce::Colour());
    lock.setHelp (locked ? T ("Déverrouiller la position") : T ("Verrouiller la position"));
    setAlpha (juce::jlimit (0.55f, 1.0f, s.getFloat ("mini.alpha", 1.0f)));
    pokedAt = juce::Time::getMillisecondCounterHiRes();
    setFace (s.getInt ("mini.view", 0) == 1 ? open : discreet);
    timerCallback();
    startTimerHz (12);
}

void MiniWindow::poke()
{
    if (! isTimerRunning()) return;
    pokedAt = juce::Time::getMillisecondCounterHiRes();
    timerCallback();
}

void MiniWindow::tell (const juce::String& words)
{
    note = words;
    noteUntil = juce::Time::getMillisecondCounterHiRes() + 2600.0;
    poke();
    content.repaint();
}

void MiniWindow::setFace (Face f)
{
    const bool same = f == face && getWidth() > 0;
    face = f;
    const auto s = sizeOf (f);
    unfold.setIcon (f == open ? icons::Ui::compact : icons::Ui::expand);
    unfold.setHelp (f == open ? T ("Réduire") : T ("Déplier : favoris et volumes"));
    if (! same || content.getWidth() != s.x) { content.setBounds (0, 0, s.x, s.y); content.setTransform (juce::AffineTransform::scale (scale)); }
    content.setTransform (juce::AffineTransform::scale (scale));
    place();
    layoutFace();
    repaint();
}

const juce::Displays::Display* MiniWindow::screenOf (const Settings& s)
{
    auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto at = s.getString ("mini.screen");
    for (auto& d : displays.displays) if (d.totalArea.getPosition().toString() == at) return &d;
    return displays.getPrimaryDisplay();
}

juce::String MiniWindow::screensNow()
{
    juce::String t;
    for (auto& d : juce::Desktop::getInstance().getDisplays().displays) t << d.userArea.toString() << "|";
    return t;
}

/** Met la fenêtre à sa place : dans son coin, ou là où on l'a laissée ; toujours sur un écran qui existe. */
void MiniWindow::place()
{
    const auto s = sizeOf (face);
    const int w = juce::roundToInt ((float) s.x * scale), h = juce::roundToInt ((float) s.y * scale);
    const auto pos = juce::StringArray::fromTokens (ctx.settings.getString ("mini.pos"), " ", {});
    const auto corner = pos.size() < 2 && ctx.settings.getInt ("mini.corner", (int) topRight) == freePlace ? topRight : (Corner) juce::jlimit (0, 4, ctx.settings.getInt ("mini.corner", (int) topRight));
    const juce::Point<int> anchor (pos[0].getIntValue(), pos[1].getIntValue());
    const auto* d = corner == freePlace ? juce::Desktop::getInstance().getDisplays().getDisplayForPoint (anchor) : screenOf (ctx.settings);
    screens = screensNow();
    if (d == nullptr) return;
    const auto area = d->userArea.reduced (14);
    juce::Rectangle<int> r (w, h);
    switch (corner)
    {
        case topLeft:     r.setPosition (area.getX(), area.getY()); break;
        case topRight:    r.setPosition (area.getRight() - w, area.getY()); break;
        case bottomLeft:  r.setPosition (area.getX(), area.getBottom() - h); break;
        case bottomRight: r.setPosition (area.getRight() - w, area.getBottom() - h); break;
        case freePlace:   r.setPosition (anchor); r = r.constrainedWithin (d->userArea); break;
    }
    setBounds (r);
}

void MiniWindow::timerCallback()
{
    const auto s = CallStatus::read (ctx);
    const bool closed = ! s.voiceOpen, brief = ctx.settings.getInt ("mini.show", 0) == 1;
    const bool recent = juce::Time::getMillisecondCounterHiRes() - pokedAt < 1000.0 * ctx.settings.getInt ("mini.delay", 4) || isMouseOverOrDragging (true);
    // Affichage temporaire : elle s'efface, mais « Micro coupé » reste visible tant que c'est le cas
    const auto wantedFace = ctx.settings.getInt ("mini.view", 0) == 1 ? open : discreet;
    const auto f = brief && ! recent ? chip : wantedFace;
    const bool visible = ! brief || recent || closed || ! s.routeOk;
    if (f != face && visible) setFace (f);
    if (visible != onScreen) { onScreen = visible; setVisible (visible); }
    if (++tick % 24 == 0 && ! isMouseButtonDown (true) && screens != screensNow()) place();         // écran débranché, ajouté ou redimensionné
    if (! visible) { status = s; return; }

    const bool noteOver = note.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() > noteUntil;
    if (noteOver) note.clear();
    if (s != status || tick % 24 == 1 || noteOver)
    {
        status = s;
        mic.setText (s.mic);
        mic.setIcon (s.voiceOpen ? icons::Ui::mic : icons::Ui::micOff);
        mic.setLook (s.micLook);
        mic.setHelp (s.micHelp);
        stop.setText (T ("Arrêter"));
        stop.setLook (s.canStop ? Look::hot : Look::normal);
        stop.setHelp (s.stopHelp);
        silence.setText (face == open ? T ("Silence") : juce::String());
        silence.setLook (s.silent ? Look::off : Look::normal);
        silence.setHelp (s.silenceHelp, T ("Silence général"));
        quickKeys = quickSounds (ctx, 3);
        repaint();
        content.repaint();
    }
    if (face == open)
    {
        for (int i = 0; i < quick.size(); ++i)
        {
            const auto k = quickKeys[i];
            const auto* e = ctx.library.find (k);
            quick[i]->setVisible (e != nullptr);
            if (e == nullptr) continue;
            const bool on = ctx.engine.sounds.isPlaying (k);
            quick[i]->setText (e->displayName);
            quick[i]->setIcon (ctx.deck.isPreparing (k, Deck::Where::call) ? icons::Ui::clock : on ? icons::Ui::stop : icons::Ui::play);
            quick[i]->setEnabled (! s.silent);
            quick[i]->setHelp (T ("Jouer dans l'appel"), e->displayName);
        }
        sounds.set (volume300::toSlider (ctx.engine.sounds.masterGain.load()));
        phones.set (ctx.engine.monitorVolume.load());
    }
}

void MiniWindow::layoutFace()
{
    for (auto* b : { &lock, &unfold, &close, &mic, &stop, &silence }) b->setVisible (face != chip && (b != &close || face == open));
    for (auto* q : quick) if (face != open) q->setVisible (false);
    sounds.setVisible (face == open);
    phones.setVisible (face == open);
    if (face == discreet)
    {
        unfold.setBounds (285, 10, 34, 34);
        lock.setBounds (249, 10, 34, 34);
        mic.setBounds (12, 55, 143, 44);
        stop.setBounds (162, 55, 94, 44);
        silence.setBounds (263, 55, 53, 44);
        silence.setText ({});
    }
    else if (face == open)
    {
        close.setBounds (350, 8, 34, 34);
        unfold.setBounds (311, 8, 34, 34);
        lock.setBounds (271, 8, 34, 34);
        mic.setBounds (12, 52, 119, 38);
        stop.setBounds (136, 52, 119, 38);
        silence.setBounds (260, 52, 119, 38);
        silence.setText (T ("Silence"));
        for (int i = 0; i < quick.size(); ++i) quick[i]->setBounds (12 + i * 124, 137, 119, 38);
        sounds.setBounds (16, 190, 358, 36);
        phones.setBounds (16, 234, 358, 36);
    }
}

void MiniWindow::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float rad = (face == chip ? 11.0f : 13.0f) * scale;
    Theme::card (g, r, rad, status.silent || (face == chip && ! status.voiceOpen) ? juce::Colour (0xff2a1720) : Theme::top, status.silent || (face == chip && ! status.voiceOpen) ? Theme::off.edge : Theme::line, juce::jmax (1.0f, scale));
    if (face != chip && ! ctx.settings.getBool ("mini.lock", false))
    {
        g.setColour (Theme::dim.withAlpha (0.6f));                                        // coin pour changer la taille
        for (int i = 0; i < 2; ++i) { const float k = (5.0f + 4.0f * (float) i) * scale; g.drawLine (r.getRight() - k, r.getBottom() - 4.0f * scale, r.getRight() - 4.0f * scale, r.getBottom() - k, scale); }
    }
}

void MiniWindow::resized() {}

void MiniWindow::paintFace (juce::Graphics& g)
{
    if (face == chip)
    {
        const auto ink = ! status.voiceOpen ? Theme::off.text : status.routeOk ? Theme::on.text : Theme::orange;
        icons::draw (g, status.silent ? icons::Ui::mute : ! status.voiceOpen ? icons::Ui::micOff : icons::Ui::warning, { 14.0f, 13.0f, 18.0f, 18.0f }, ink);
        Theme::label (g, status.silent ? T ("Silence général") : ! status.voiceOpen ? T ("Micro coupé") : status.line, { 40.0f, 0.0f, 130.0f, 44.0f }, Theme::type (13.0f, 600), ink);
        return;
    }
    const float cy = face == discreet ? 27.0f : 25.0f, x = face == discreet ? 35.0f : 39.0f;
    icons::draw (g, icons::Ui::drag, { x - 27.0f, cy - 9.0f, 18.0f, 18.0f }, Theme::sub);
    const auto f = Theme::type (16.0f, 600);
    const int n = status.playing;
    const auto count = status.silent ? T ("Silence général") : juce::String (n) + (n > 1 ? " sons" : " son");
    const auto cf = Theme::type (12.0f, 600);
    const bool pill = n > 0 || status.silent;
    const float pw = pill ? Theme::widthOf (cf, count) + 21.0f : 0.0f;
    const float room = (face == discreet ? 245.0f : 265.0f) - x - (pill ? pw + 14.0f : 0.0f);
    const auto name = note.isNotEmpty() ? note : status.voice;
    const float nw = juce::jmin (room, Theme::widthOf (f, name) + 2.0f);
    Theme::label (g, name, { x, cy - 12.0f, nw, 24.0f }, f, note.isNotEmpty() ? Theme::accentText : status.fxOn ? juce::Colours::white : Theme::sub);
    if (pill)
    {
        const auto r = juce::Rectangle<float> (juce::jmin (x + nw + 38.0f, x + room + 8.0f), cy - 12.0f, pw, 24.0f);
        g.setColour (status.silent ? Theme::off.fill : Theme::hot.fill);
        g.fillRoundedRectangle (r, 12.0f);
        Theme::label (g, count, r, cf, status.silent ? Theme::off.text : Theme::orange, juce::Justification::centred);
    }
    if (face == open)
    {
        int i = 0;
        for (auto* a : { actions::micMute, actions::stopAll, actions::silence })
        {
            const auto key = ctx.hotkeys.getBinding (a).toDisplayString();
            const auto r = juce::Rectangle<float> (12.0f + 124.0f * (float) i++, 97.0f, 119.0f, 24.0f);
            if (key.isNotEmpty()) drawKeyPill (g, key, r, juce::Justification::centred);
            else Theme::label (g, T ("aucune touche"), r, Theme::type (11.0f), Theme::dim, juce::Justification::centred);
        }
    }
}

//==============================================================================
bool MiniWindow::gripAt (juce::Point<int> p) const { const int k = juce::roundToInt (16.0f * scale); return face != chip && p.x > getWidth() - k && p.y > getHeight() - k; }

void MiniWindow::mouseMove (const juce::MouseEvent& e)
{
    const bool locked = ctx.settings.getBool ("mini.lock", false);
    setMouseCursor (locked ? juce::MouseCursor::NormalCursor : gripAt (e.getPosition()) ? juce::MouseCursor::BottomRightCornerResizeCursor : juce::MouseCursor::DraggingHandCursor);
}

void MiniWindow::mouseDown (const juce::MouseEvent& e)
{
    moved = false;
    resizing = gripAt (e.getPosition());
    grabbed = e.getScreenPosition() - getPosition();
    scaleAtGrab = scale;
}

void MiniWindow::mouseDrag (const juce::MouseEvent& e)
{
    if (ctx.settings.getBool ("mini.lock", false) || e.getDistanceFromDragStart() < 4) return;
    moved = true;
    if (resizing)
    {
        const float w = (float) sizeOf (face).x;
        scale = juce::jlimit (0.75f, 1.75f, scaleAtGrab + (float) e.getDistanceFromDragStartX() / w);
        content.setTransform (juce::AffineTransform::scale (scale));
        setSize (juce::roundToInt (w * scale), juce::roundToInt ((float) sizeOf (face).y * scale));
        return;
    }
    setTopLeftPosition (e.getScreenPosition() - grabbed);
}

void MiniWindow::mouseUp (const juce::MouseEvent&)
{
    if (! moved) return;
    if (resizing) ctx.settings.set ("mini.scale", scale);
    snap();
    resizing = moved = false;
}

/** Lâchée près d'un coin : elle s'y range, et y restera même si l'écran change de taille. */
void MiniWindow::snap()
{
    const auto b = getBounds();
    const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (b);
    if (d == nullptr) return;
    const auto a = d->userArea;
    const int near = 48;
    const bool l = b.getX() - a.getX() < near, r = a.getRight() - b.getRight() < near, t = b.getY() - a.getY() < near, bo = a.getBottom() - b.getBottom() < near;
    const auto corner = t && l ? topLeft : t && r ? topRight : bo && l ? bottomLeft : bo && r ? bottomRight : freePlace;
    ctx.settings.set ("mini.corner", (int) corner);
    ctx.settings.set ("mini.pos", juce::String (b.getX()) + " " + juce::String (b.getY()));
    ctx.settings.set ("mini.screen", d->totalArea.getPosition().toString());
    place();
}
