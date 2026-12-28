#include "CompareDialog.h"
#include "SoundboardPage.h"

using Look = FlatButton::Look;

//==============================================================================
/** Tous les curseurs d'une voix (les deux effets, dosage et volume compris). */
class CompareDialog::AllSettings : public juce::Component
{
public:
    AllSettings (CompareDialog& o, int s) : owner (o), side (s)
    {
        auto& v = owner.ctx.engine.voice;
        auto add = [&] (PresetManager::Snapshot& snap, bool second)
        {
            const int i = v.indexOf (snap.effectId);
            if (i < 0) return;
            auto& fx = v.getEffect (i);
            const auto colour = fx.getColour();
            heads.add (fx.getName() + (second ? T ("  ·  deuxième effet") : juce::String()));
            starts.push_back (sliders.size());
            for (int p = 0; p < fx.getNumParams(); ++p)
            {
                const auto& spec = fx.getSpec (p);
                const auto it = snap.params.find (spec.id);
                make (spec.name, spec.lowLabel, spec.highLabel, spec.format, colour, spec.defaultValue, spec.steps, it != snap.params.end() ? it->second : spec.defaultValue,
                      [&snap, id = spec.id] (float x) { snap.params[id] = x; });
            }
            if (fx.hasDosage()) make (T ("Dosage"), T ("Ma voix"), T ("L'effet"), {}, colour, 1.0f, 0, snap.dosage, [&snap] (float x) { snap.dosage = x; });
            make (T ("Volume"), T ("Moins"), T ("Plus"), [&fx] (float x) { const int db = juce::roundToInt (fx.volumeToDb (x)); return (db > 0 ? "+" : "") + juce::String (db) + " dB"; }, colour, 0.5f, 0, snap.volume, [&snap] (float x) { snap.volume = x; });
        };
        add (owner.sides[side].voice.main, false);
        if (owner.sides[side].voice.hasSecond) add (owner.sides[side].voice.second, true);
        view.setViewedComponent (&holder, false);
        view.setScrollBarsShown (true, false);
        addAndMakeVisible (view);
        int h = 0;
        for (int k = 0; k < heads.size(); ++k) h += 34 + (((k + 1 < heads.size() ? starts[(size_t) k + 1] : sliders.size()) - starts[(size_t) k] + 1) / 2) * 76;
        full = h;
        setSize (480, juce::jmin (430, 66 + h));
    }
    void paint (juce::Graphics& g) override
    {
        Theme::card (g, getLocalBounds().toFloat(), 14.0f, Theme::panel, Theme::line);
        Theme::label (g, T (side == 0 ? "Réglages de A" : "Réglages de B"), { 22.0f, 14.0f, 300.0f, 28.0f }, Theme::type (17.0f, 700), juce::Colours::white);
        Theme::rule (g, 1.0f, (float) getWidth() - 1.0f, 54.0f);
    }
    void resized() override
    {
        view.setBounds (22, 58, getWidth() - 28, getHeight() - 66);
        holder.setSize (getWidth() - 44, full);
        const int w = (holder.getWidth() - 26) / 2;
        int y = 0;
        holder.titles.clear();
        for (int k = 0; k < heads.size(); ++k)
        {
            holder.titles.push_back ({ heads[k], y });
            y += 34;
            const int from = starts[(size_t) k], to = k + 1 < heads.size() ? starts[(size_t) k + 1] : sliders.size();
            for (int i = from; i < to; ++i) sliders[i]->setBounds (((i - from) % 2) * (w + 26), y + ((i - from) / 2) * 76, w, ParamSlider::preferredHeight);
            y += ((to - from + 1) / 2) * 76;
        }
    }

private:
    struct Holder : juce::Component
    {
        void paint (juce::Graphics& g) override { for (auto& t : titles) Theme::label (g, t.first, { 0.0f, (float) t.second + 6.0f, (float) getWidth(), 22.0f }, Theme::type (13.0f, 600), Theme::sub); }
        std::vector<std::pair<juce::String, int>> titles;
    };
    void make (const juce::String& n, const juce::String& lo, const juce::String& hi, std::function<juce::String (float)> f, juce::Colour c, float def, int steps, float value, std::function<void (float)> set)
    {
        auto* s = sliders.add (new ParamSlider (n, lo, hi, std::move (f), c, def, steps));
        s->setValue (value);
        s->setScrollWheelEnabled (false);
        s->onChange = [this, set] (float x) { set (x); owner.voiceEdited (side); owner.rebuildSlider (side); };
        holder.addAndMakeVisible (s);
    }
    CompareDialog& owner;
    const int side;
    juce::StringArray heads;
    std::vector<int> starts;
    juce::OwnedArray<ParamSlider> sliders;
    Holder holder;
    juce::Viewport view;
    int full = 0;
};

//==============================================================================
void CompareDialog::open (AppContext& ctx)
{
    if (ctx.engine.getVoiceTestState() != AudioEngine::testIdle) { ctx.notify (T ("Attends la fin du test en cours."), true); return; }
    Dialog::show (std::make_unique<CompareDialog> (ctx));
}

CompareDialog::CompareDialog (AppContext& c) : Dialog (T ("Comparer des voix"), 820, 573, icons::Ui::level), ctx (c), trial (c.engine)
{
    auto& v = ctx.engine.voice;
    // A : la voix en cours. B : la dernière comparée, sinon un effet bien différent
    sides[0].voice = ctx.presets.capture ({});
    sides[0].voice.uid = ctx.presets.getActiveUid();
    if (const auto* p = ctx.presets.find (sides[0].voice.uid)) sides[0].voice.name = p->name;
    else sides[0].voice.name = v.getEffect (juce::jmax (0, effectOf (0))).getName();
    const auto last = ctx.settings.getString ("compare.b");
    if (const auto* p = ctx.presets.find (last); p != nullptr && p->uid != sides[0].voice.uid) sides[1].voice = *p;
    else
    {
        int i = v.indexOf (last);
        if (i < 0 || v.getEffect (i).getId() == sides[0].voice.main.effectId) i = v.indexOf (sides[0].voice.main.effectId == "robot" ? "demon" : "robot");
        sides[1].voice = ctx.presets.presetOf (juce::jmax (0, i));
    }

    for (int s = 0; s < 2; ++s)
    {
        auto& d = sides[s];
        d.box.setTitle (s == 0 ? T ("Voix A") : T ("Voix B"));
        d.box.getProperties().set ("indent", true);
        d.box.onChange = [this, s] { choose (s, sides[s].box.getSelectedId()); };
        d.all.setText (s == 0 ? T ("Tous les réglages de A  ›") : T ("Tous les réglages de B  ›"));
        d.all.setFontSize (13.0f);
        d.all.onClick = [this, s] { if (auto* top = getTopLevelComponent()) Popover::show (*top->getChildComponent (0), std::make_unique<AllSettings> (*this, s), sides[s].all.getScreenBounds()); };
        d.apply.setText (s == 0 ? T ("Appliquer A") : T ("Appliquer B"));
        d.apply.setFontSize (13.0f);
        d.apply.onClick = [this, s] { apply (s); };
        for (auto* w : std::initializer_list<juce::Component*> { &d.box, &d.all, &d.apply }) addAndMakeVisible (w);
        fillBox (s);
        rebuildSlider (s);
        trial.setVoice (takeOf (s), d.voice);
    }
    play.getProperties().set ("noClickSound", true);
    play.onClick = [this] { if (trial.isPlaying()) trial.pause(); else listenTo (heard); refresh(); };
    loop.setHelp (T ("Rejouer en boucle"));
    loop.onClick = [this] { trial.setLoop (! trial.isLooping()); refresh(); };
    record.onClick = again.onClick = [this]
    {
        if (trial.getState() == Trial::State::recording) { trial.finish(); return; }
        problem = trial.record (kSeconds);
        refresh();
    };
    keep.onClick = [this] { startNaming (true); };
    nameCancel.onClick = [this] { startNaming (false); };
    nameOk.onClick = [this]
    {
        const int s = heard == Trial::b ? 1 : 0;
        const auto made = ctx.presets.add (sides[s].voice, name.getText());
        startNaming (false);
        fillBox (0);
        fillBox (1);
        if (const auto* p = ctx.presets.find (made)) ctx.notify (T ("« ") + p->name + T (" » est dans Mes voix."), false);
    };
    name.setTitle (T ("Nom de la voix"));
    name.setFont (Theme::type (15.0f));
    name.setIndents (12, 0);
    name.setJustification (juce::Justification::centredLeft);
    name.setInputRestrictions (40);
    name.setSelectAllWhenFocused (true);
    name.onReturnKey = [this] { nameOk.triggerClick(); };
    name.onEscapeKey = [this] { startNaming (false); };
    name.onTextChange = [this] { nameOk.setEnabled (name.getText().trim().isNotEmpty()); };
    versions.onChange = [this] (int i) { listenTo ((Trial::Take) i); };
    matched.setToggleState (true, juce::dontSendNotification);
    matched.setTooltip (T ("Compare au même volume : la plus forte ne gagne pas d'office. Le vrai volume de tes voix ne change pas."));
    matched.onClick = [this] { trial.setMatched (matched.getToggleState()); };
    for (auto* b : { &again, &keep, &nameOk, &nameCancel }) b->setFontSize (13.0f);
    for (auto* w : std::initializer_list<juce::Component*> { &play, &loop, &record, &again, &keep, &versions, &matched }) addAndMakeVisible (w);
    for (auto* w : std::initializer_list<juce::Component*> { &nameOk, &nameCancel, &name }) addChildComponent (w);
    trial.onChange = [this] { refresh(); };
    startTimerHz (30);
    refresh();
}

CompareDialog::~CompareDialog() { trial.onChange = nullptr; Popover::dismiss(); }

juce::Colour CompareDialog::colourOf (int s) const
{
    const auto& v = sides[s].voice;
    if (const auto* p = ctx.presets.find (v.uid)) return ctx.presets.colourOf (*p);
    const int i = effectOf (s);
    return i >= 0 ? ctx.engine.voice.getEffect (i).getColour() : Theme::accentText;
}

void CompareDialog::fillBox (int s)
{
    auto& box = sides[s].box;
    auto& v = ctx.engine.voice;
    box.clear (juce::dontSendNotification);
    if (ctx.presets.size() > 0)
    {
        box.addSectionHeading (T ("Mes voix"));
        for (int i = 0; i < ctx.presets.size(); ++i) box.addItem (ctx.presets.get (i).name, 1000 + i);
    }
    juce::String category;
    for (int i = 0; i < v.getNumEffects(); ++i)
    {
        auto& fx = v.getEffect (i);
        if (fx.getCategory() != category) { category = fx.getCategory(); box.addSectionHeading (category); }
        box.addItem (fx.getName(), 100 + i);
    }
    const int mine = ctx.presets.indexOf (sides[s].voice.uid);
    box.setSelectedId (mine >= 0 ? 1000 + mine : 100 + juce::jmax (0, effectOf (s)), juce::dontSendNotification);
}

void CompareDialog::choose (int s, int id)
{
    if (id >= 1000 && id - 1000 < ctx.presets.size()) sides[s].voice = ctx.presets.get (id - 1000);
    else if (id >= 100) sides[s].voice = ctx.presets.presetOf (id - 100);
    else return;
    if (s == 1) ctx.settings.set ("compare.b", id >= 1000 ? sides[s].voice.uid : sides[s].voice.main.effectId);
    rebuildSlider (s);
    trial.setVoice (takeOf (s), sides[s].voice);
    if (trial.hasTake()) { heard = takeOf (s); playWhenReady = true; }
    refresh();
}

/** Le premier curseur de l'effet, celui qui compte le plus. */
void CompareDialog::rebuildSlider (int s)
{
    auto& d = sides[s];
    const int i = effectOf (s);
    if (i < 0) return;
    auto& fx = ctx.engine.voice.getEffect (i);
    if (fx.getNumParams() == 0) { d.first.reset(); return; }
    const auto& spec = fx.getSpec (0);
    const auto it = d.voice.main.params.find (spec.id);
    const float now = it != d.voice.main.params.end() ? it->second : spec.defaultValue;
    if (d.first == nullptr || d.first->getName() != fx.getId())
    {
        d.first = std::make_unique<ParamSlider> (spec.name, juce::String(), juce::String(), spec.format, colourOf (s), spec.defaultValue, spec.steps);
        d.first->setName (fx.getId());
        d.first->onChange = [this, s, id = spec.id] (float x) { sides[s].voice.main.params[id] = x; voiceEdited (s); };
        addAndMakeVisible (*d.first);
        resized();
    }
    d.first->setAccent (colourOf (s));
    d.first->setValue (now);
}

void CompareDialog::voiceEdited (int s) { sides[s].changedAt = juce::Time::getMillisecondCounterHiRes(); }

void CompareDialog::listenTo (Trial::Take t)
{
    heard = t;
    problem = trial.hasTake() ? trial.play (t) : juce::String();
    refresh();
}

void CompareDialog::apply (int s)
{
    auto& c = ctx;
    const auto voice = sides[s].voice;
    trial.stop();
    c.presets.applyLoose (voice);
    close();                                              // (détruit l'essai : ta voix repart si rien d'autre ne la coupe)
    c.notify (T ("« ") + voice.name + T (" » appliquée."), false);
}

void CompareDialog::startNaming (bool on)
{
    naming = on;
    if (on)
    {
        const auto& v = sides[heard == Trial::b ? 1 : 0].voice;
        name.setText (ctx.presets.uniqueName (v.name), false);
        nameOk.setEnabled (true);
    }
    refresh();
    resized();
    if (on) { name.grabKeyboardFocus(); name.selectAll(); } else grabKeyboardFocus();
}

void CompareDialog::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (int s = 0; s < 2; ++s)
        if (sides[s].changedAt > 0 && now - sides[s].changedAt > 220.0)
        {
            sides[s].changedAt = 0;
            trial.setVoice (takeOf (s), sides[s].voice);
            refresh();
        }
    const auto state = trial.getState();
    if (state != seen)
    {
        const bool done = state == Trial::State::ready;
        seen = state;
        if (done && heard == Trial::original) heard = Trial::a;
        playWhenReady = done;
    }
    if (playWhenReady && trial.isReady (heard)) { playWhenReady = false; listenTo (heard); }       // on t'écoute dès que c'est calculé
    if (state != Trial::State::idle) repaint (panel);
}

//==============================================================================
void CompareDialog::refresh()
{
    using S = Trial::State;
    const auto st = trial.getState();
    const bool ready = trial.hasTake() && st == S::ready, taking = st == S::recording || st == S::waiting;
    const auto label = [this] (int s) { return juce::String (s == 0 ? "A" : "B") + T ("  ·  ") + sides[s].voice.name + (trial.isRendering (takeOf (s)) ? T ("…") : juce::String()); };
    versions.setItems ({ T ("Original"), label (0), label (1) });
    versions.setSelected ((int) heard);
    versions.setEnabled (ready);
    play.setVisible (ready);
    loop.setVisible (ready);
    record.setVisible (! ready);
    record.setText (st == S::recording ? T ("Terminer") : st == S::waiting ? T ("Un instant…") : st == S::failed ? T ("Recommencer") : T ("Enregistrer 5 s"));
    record.setIcon (st == S::recording ? icons::Ui::stop : icons::Ui::mic);
    record.setLook (st == S::recording ? Look::off : Look::primary);
    record.setEnabled (st != S::waiting);
    play.setIcon (trial.isPlaying() ? icons::Ui::pause : icons::Ui::play);
    play.setHelp (trial.isPlaying() ? T ("Pause (Espace)") : T ("Écouter au casque (Espace)"));
    play.setEnabled (trial.isReady (heard));
    loop.setLook (trial.isLooping() ? Look::chosen : Look::normal);
    matched.setEnabled (ready);
    for (int s = 0; s < 2; ++s)
    {
        sides[s].apply.setLook (heard == takeOf (s) ? Look::primary : Look::normal);          // le bouton principal suit la version écoutée
        sides[s].apply.setVisible (! naming);
        sides[s].apply.setEnabled (! taking);
    }
    again.setVisible (! naming);
    again.setEnabled (ready);
    keep.setVisible (! naming);
    keep.setEnabled (! taking && heard != Trial::original);
    keep.setHelp (heard == Trial::original ? T ("Choisis A ou B") : T ("Ajoute la version écoutée à Mes voix"));
    for (auto* w : std::initializer_list<juce::Component*> { &name, &nameOk, &nameCancel }) w->setVisible (naming);
    repaint();
}

void CompareDialog::layout (juce::Rectangle<int> r)
{
    const int x = r.getX(), w = r.getWidth(), y = headerHeight + 1 - 83 + 0;
    matched.setBounds (x + w - 150, y + 96, 150, 34);
    panel = { x, y + 141, w, 116 };
    play.setBounds (panel.getX() + 16, panel.getY() + 21, 44, 44);
    loop.setBounds (panel.getRight() - 60, panel.getY() + 21, 44, 44);
    waveArea = { play.getRight() + 27, panel.getY() + 9, loop.getX() - play.getRight() - 51, 68 };
    record.setBounds (panel.withSizeKeepingCentre (220, 46).translated (0, 14));
    versions.setBounds (x, y + 276, w, 44);
    const int half = (w - 14) / 2;
    for (int s = 0; s < 2; ++s)
    {
        const juce::Rectangle<int> col (x + s * (half + 14), y + 338, half, 40);
        sides[s].box.setBounds (col);
        if (sides[s].first != nullptr) sides[s].first->setBounds (col.translated (0, 59).withHeight (ParamSlider::shortHeight));
        sides[s].all.setBounds (col.getX() - 8, y + 451, sides[s].all.getIdealWidth (8), 32);
    }
    const int fy = getHeight() - 64;
    again.setBounds (x, fy, 172, 42);
    keep.setBounds (x + 183, fy, 214, 42);
    sides[1].apply.setBounds (x + w - 138, fy, 138, 42);
    sides[0].apply.setBounds (x + w - 138 - 12 - 137, fy, 137, 42);
    nameOk.setBounds (x + w - 150, fy, 150, 42);
    nameCancel.setBounds (x + w - 150 - 12 - 120, fy, 120, 42);
    name.setBounds (x, fy, nameCancel.getX() - 12 - x, 42);
}

void CompareDialog::paintContent (juce::Graphics& g)
{
    using S = Trial::State;
    const auto st = trial.getState();
    const float x = (float) panel.getX(), w = (float) panel.getWidth(), top = (float) panel.getY() - 40.0f;
    const auto badge = T ("Essai privé");
    const float bw = Theme::widthOf (Theme::type (12.0f, 600), badge) + 21.0f;
    const auto pill = juce::Rectangle<float> ((float) getWidth() - 138.0f - bw, (float) headerHeight * 0.5f - 12.0f, bw, 24.0f);
    g.setColour (Theme::selected);
    g.fillRoundedRectangle (pill, 12.0f);
    Theme::label (g, badge, pill, Theme::type (12.0f, 600), Theme::accentText, juce::Justification::centred);

    Theme::rule (g, (float) margin, (float) (getWidth() - margin), (float) getHeight() - 82.0f);
    const bool bad = problem.isNotEmpty() || st == S::failed;
    icons::draw (g, bad ? icons::Ui::warning : icons::Ui::headphones, { x + 1.0f, top + 2.0f, 18.0f, 18.0f }, bad ? Theme::orange : Theme::accentText);
    Theme::label (g, problem.isNotEmpty() ? problem : st == S::failed ? trial.getError() : T ("Ta voix ne part pas dans l'appel. L'écoute se fait au casque."), { x + 31.0f, top, w - 190.0f, 23.0f }, Theme::type (14.0f, 600), bad ? Theme::orange : Theme::segmentText);

    Theme::card (g, panel.toFloat(), 9.0f, Theme::bg, Theme::border);
    const float by = (float) panel.getBottom() - 34.0f;
    if (trial.hasTake() && st == S::ready)
    {
        const float pos = trial.getPosition();
        drawBars (g, trial.getWave(), waveArea.toFloat(), heard == Trial::b ? colourOf (1) : heard == Trial::a ? Theme::accentText : Theme::sub, juce::jmax (0.0f, pos), 0.0f, 1.0f, juce::Colour (0xff3a4152), 4.6f);
        if (pos >= 0.0f) { g.setColour (juce::Colours::white); g.fillRect ((float) waveArea.getX() + pos * (float) waveArea.getWidth(), (float) panel.getY() + 8.0f, 1.6f, 69.0f); }
        const auto source = ctx.engine.noise.enabled.load() ? T ("Original nettoyé") : T ("Original brut (réduction de bruit coupée)");
        const bool wait = ! trial.isReady (heard);
        Theme::label (g, wait ? T ("Je prépare cette version…") : source, { x + 16.0f, by, w * 0.6f, 22.0f }, Theme::type (13.0f), wait ? Theme::accentText : Theme::sub);
        const auto secs = [] (double s) { return juce::String (s, 1).replaceCharacter ('.', ',') + " s"; };
        Theme::label (g, secs (juce::jmax (0.0, (double) pos) * trial.getSeconds()) + "  /  " + secs (trial.getSeconds()), { x + w - 216.0f, by, 200.0f, 22.0f }, Theme::type (13.0f, 600), Theme::text, juce::Justification::centredRight);
        return;
    }
    const float p = st == S::recording ? trial.getProgress() : 0.0f;
    const auto hint = st == S::recording ? T ("Parle…  encore ") + juce::String (juce::jmax (1, (int) std::ceil ((1.0 - p) * kSeconds))) + " s" : st == S::waiting ? T ("Je coupe ta voix dans l'appel…") : T ("Dis une phrase. A et B recevront exactement la même.");
    Theme::label (g, hint, { x, (float) panel.getY() + 14.0f, w, 24.0f }, Theme::type (14.0f), st == S::recording ? Theme::rose : Theme::sub, juce::Justification::centred);
    if (st == S::recording)
    {
        const auto bar = juce::Rectangle<float> (x + 16.0f, (float) panel.getBottom() - 9.0f, w - 32.0f, 3.0f);
        g.setColour (Theme::panel3);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (Theme::rose);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * p), 1.5f);
    }
}

void CompareDialog::paintOverChildren (juce::Graphics& g)
{
    for (int s = 0; s < 2; ++s)                           // le dessin de l'effet dans chaque liste
        icons::draw (g, icons::forEffect (sides[s].voice.main.effectId), sides[s].box.getBounds().removeFromLeft (38).withSizeKeepingCentre (18, 18).translated (1, 0).toFloat(), Theme::dim);
}

void CompareDialog::mouseDown (const juce::MouseEvent& e) { mouseDrag (e); }
void CompareDialog::mouseDrag (const juce::MouseEvent& e)
{
    if (! trial.hasTake() || trial.getState() != Trial::State::ready || ! waveArea.contains (e.getMouseDownPosition())) return;
    trial.seek ((float) (e.x - waveArea.getX()) / (float) waveArea.getWidth());
}

bool CompareDialog::keyPressed (const juce::KeyPress& k)
{
    if (naming && k == juce::KeyPress::escapeKey) { startNaming (false); return true; }
    if (! naming && trial.hasTake())
    {
        if (k == juce::KeyPress::spaceKey) { play.triggerClick(); return true; }
        const int i = k.getTextCharacter() == 'o' ? 0 : k.getTextCharacter() == 'a' ? 1 : k.getTextCharacter() == 'b' ? 2 : -1;
        if (i >= 0) { listenTo ((Trial::Take) i); return true; }
    }
    return Dialog::keyPressed (k);
}
