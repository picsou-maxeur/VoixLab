#include "SoundDialogs.h"
#include "Shell.h"
#include "../audio/SoundSearch.h"

using Look = FlatButton::Look;

//==============================================================================
TimeField::TimeField (const juce::String& name)
{
    setTitle (name);
    setFont (Theme::type (15.0f, 600));
    setIndents (14, 0);
    setJustification (juce::Justification::centredLeft);
    setInputRestrictions (12, "0123456789.,: s");
    setSelectAllWhenFocused (true);
    onReturnKey = [this] { commit(); selectAll(); };
    onEscapeKey = [this] { setSeconds (value); if (auto* d = findParentComponentOfClass<Dialog>()) d->grabKeyboardFocus(); };
}

double TimeField::parse (juce::String s)
{
    s = s.toLowerCase().removeCharacters (" s").replaceCharacter (',', '.');
    if (s.isEmpty() || ! s.containsOnly ("0123456789.:") || s.indexOfChar ('.') != s.lastIndexOfChar ('.')) return -1.0;
    if (! s.containsChar (':')) return s.getDoubleValue();
    if (s.indexOfChar (':') != s.lastIndexOfChar (':')) return -1.0;
    return s.upToFirstOccurrenceOf (":", false, false).getDoubleValue() * 60.0 + s.fromFirstOccurrenceOf (":", false, false).getDoubleValue();
}

void TimeField::setSeconds (double s)
{
    value = s;
    getProperties().remove ("wrong");
    if (hasKeyboardFocus (true) && isMouseButtonDown()) return;
    setText (soundtext::seconds (s, 2), false);
}

void TimeField::commit()
{
    const double v = parse (getText());
    if (v < 0.0) { getProperties().set ("wrong", true); repaint(); uisound::play (UiSound::error, 0.6f); return; }
    if (std::abs (v - value) > 0.0005 && onCommit) onCommit (v); else setSeconds (value);
}

void TimeField::focusLost (FocusChangeType t)
{
    juce::TextEditor::focusLost (t);
    if (parse (getText()) < 0.0) setSeconds (value); else commit();
}

bool TimeField::keyPressed (const juce::KeyPress& k)
{
    const bool up = k.isKeyCode (juce::KeyPress::upKey), down = k.isKeyCode (juce::KeyPress::downKey);
    if (! up && ! down) return juce::TextEditor::keyPressed (k);
    const double step = k.getModifiers().isShiftDown() ? 0.1 : 0.01;
    if (onCommit) onCommit (juce::jmax (0.0, value + (up ? step : -step)));
    selectAll();
    return true;
}

//==============================================================================
namespace
{
/** Les fondus ne dépassent jamais, à eux deux, la durée entendue. */
void fitFades (SoundOptions& o, double length)
{
    const double room = o.heardSeconds (length), sum = (double) o.fadeIn + (double) o.fadeOut;
    if (sum <= room || sum <= 0.0) return;
    o.fadeIn = (float) ((double) o.fadeIn * room / sum);
    o.fadeOut = (float) ((double) o.fadeOut * room / sum);
}
}

TrimDialog::TrimDialog (AppContext& c, juce::String k, std::function<void()> fn)
    : Dialog (T ("Découpe et fondus"), 834, 570, icons::Ui::sliders), ctx (c), key (std::move (k)), onApplied (std::move (fn))
{
    headerHeight = 82;
    footerHeight = 80;
    if (auto* e = ctx.library.find (key)) { o = e->options; length = e->data != nullptr ? e->data->lengthSeconds() : 0.0; }
    ctx.deck.loadSoon (key);
    wave.onChange = [this] (const SoundOptions& n, bool) { o = n; edited(); };
    addAndMakeVisible (wave);
    int i = 0;
    for (auto name : { "Début", "Fin", "Fondu d'entrée", "Fondu de sortie" })
    {
        auto* f = fields.add (new TimeField (T (name)));
        f->onCommit = [this, i] (double s) { fromField (i, s); };
        addAndMakeVisible (f);
        ++i;
    }
    hearOriginal.setText (T ("Écouter l'original"));
    hearOriginal.onClick = [this] { hear (hearing == original ? nothing : original); };
    hearSelection.setText (T ("Écouter la sélection"));
    hearSelection.setLook (Look::chosen);
    hearSelection.onClick = [this] { hear (hearing == selection ? nothing : selection); };
    for (auto* b : { &hearOriginal, &hearSelection })
    {
        b->setIcon (icons::Ui::headphones);
        b->setTooltip (T ("Dans ton casque seulement : les autres n'entendent rien"));
        b->getProperties().set ("noClickSound", true);
        addAndMakeVisible (*b);
    }
    addFooterButton (T ("Appliquer"), Look::primary, [this]
    {
        if (auto* e = ctx.library.find (key))
        {
            fitFades (o, length);
            e->options.start = o.start;
            e->options.end = o.end;
            e->options.fadeIn = o.fadeIn;
            e->options.fadeOut = o.fadeOut;
            ctx.deck.optionsChanged (key);
        }
        const auto done = onApplied;
        close();
        if (done) done();
    }, icons::Ui::check);
    addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
    reset = &addFooterButton (T ("Réinitialiser"), Look::normal, [this] { o.start = 0.0f; o.end = 1.0f; o.fadeIn = o.fadeOut = 0.0f; edited(); }, icons::Ui::reset, true);
    reset->setHelp (T ("Tout le son, sans fondu"));
    edited();
    startTimerHz (30);
}

TrimDialog::~TrimDialog() { if (hearing != nothing) ctx.engine.uiSounds.preview.stop (key); }
bool TrimDialog::mayClose() { hear (nothing); return true; }

void TrimDialog::hear (Hearing h)
{
    if (h == nothing) { if (hearing != nothing) ctx.engine.uiSounds.preview.stop (key); }
    else
    {
        SoundOptions plain;                     // l'original : ni découpe, ni hauteur, ni fondus ; le même volume, pour comparer
        plain.volume = o.volume;
        auto trial = o;
        fitFades (trial, length);
        trial.loop = false;
        ctx.deck.previewWith (key, h == original ? plain : trial);
    }
    hearing = h;
    timerCallback();
}

void TrimDialog::timerCallback()
{
    auto* e = ctx.library.find (key);
    if (e != nullptr && length <= 0.0 && e->data != nullptr) { length = e->data->lengthSeconds(); edited(); }
    float where = -1.0f;
    for (auto& p : ctx.engine.uiSounds.preview.getPlayingSnapshot()) if (p.key == key) where = p.position;
    if (where < 0.0f && ! ctx.deck.isPreparing (key, Deck::Where::headphones)) hearing = nothing;
    wave.setPosition (where, true);
    hearOriginal.setText (hearing == original ? T ("Arrêter l'écoute") : T ("Écouter l'original"));
    hearSelection.setText (hearing == selection ? T ("Arrêter l'écoute") : T ("Écouter la sélection"));
    hearOriginal.setLook (hearing == original ? Look::own : Look::normal);
    hearSelection.setLook (hearing == selection ? Look::own : Look::chosen);
    for (auto* b : { &hearOriginal, &hearSelection }) b->setIcon ((b == &hearOriginal ? hearing == original : hearing == selection) ? icons::Ui::stop : icons::Ui::headphones);
}

void TrimDialog::edited()
{
    auto shown = o;
    fitFades (shown, length);
    if (const auto* e = ctx.library.find (key)) wave.setSound (e->data, o, Theme::accentText, e->failed);
    if (fields.size() == 4)
    {
        fields[0]->setSeconds (o.start * length);
        fields[1]->setSeconds (o.end * length);
        fields[2]->setSeconds (shown.fadeIn);
        fields[3]->setSeconds (shown.fadeOut);
        for (auto* f : fields) f->setEnabled (length > 0.0);
    }
    if (reset != nullptr) reset->setEnabled (o.isTrimmed() || o.hasFades());
    if (hearing == selection) { shown.loop = false; ctx.engine.uiSounds.preview.update (key, shown); }       // on entend le changement tout de suite
    repaint();
}

void TrimDialog::fromField (int f, double s)
{
    if (length <= 0.0) return;
    const float least = (float) juce::jmin (0.5, 0.05 / length);
    if (f == 0) o.start = juce::jlimit (0.0f, juce::jmax (0.0f, o.end - least), (float) (s / length));
    if (f == 1) o.end = juce::jlimit (juce::jmin (1.0f, o.start + least), 1.0f, (float) (s / length));
    const float room = (float) o.heardSeconds (length);
    if (f == 2) o.fadeIn = juce::jlimit (0.0f, juce::jmax (0.0f, room - o.fadeOut), (float) s);
    if (f == 3) o.fadeOut = juce::jlimit (0.0f, juce::jmax (0.0f, room - o.fadeIn), (float) s);
    edited();
}

void TrimDialog::layout (juce::Rectangle<int> r)
{
    area = r;
    const bool tight = r.getHeight() < 380;
    r.removeFromTop (tight ? 48 : 59);
    r.removeFromBottom (tight ? 12 : 23);
    auto buttons = r.removeFromBottom (40);
    r.removeFromBottom (tight ? 12 : 19);
    auto boxes = r.removeFromBottom (40);
    labels = r.removeFromBottom (tight ? 26 : 36);
    axis = r.removeFromBottom (tight ? 24 : 43).withHeight (tight ? 22 : 36);
    wave.setBounds (r);
    const int w = (boxes.getWidth() - 3 * 14) / 4;
    for (auto* f : fields) { f->setBounds (boxes.removeFromLeft (w)); boxes.removeFromLeft (14); }
    const int bw = buttons.getWidth() >= 760 ? 260 : 200;
    hearSelection.setBounds (buttons.removeFromRight (bw));
    buttons.removeFromRight (11);
    hearOriginal.setBounds (buttons.removeFromRight (juce::jmin (194, bw)));
    summary = buttons;
}

void TrimDialog::paintContent (juce::Graphics& g)
{
    const auto r = area.toFloat();
    const auto* e = ctx.library.find (key);
    const auto pf = Theme::type (12.0f, 600);
    const float pw = Theme::widthOf (pf, T ("Aperçu privé")) + 21.0f;
    const auto pill = juce::Rectangle<float> ((float) getWidth() - 125.0f - pw, (float) headerHeight * 0.5f - 12.0f, pw, 24.0f);
    g.setColour (Theme::panel3);
    g.fillRoundedRectangle (pill, 12.0f);
    Theme::label (g, T ("Aperçu privé"), pill, pf, Theme::accentText, juce::Justification::centred);

    const auto head = r.withHeight ((float) wave.getY() - r.getY() - 27.0f + 24.0f).withTop (r.getY() + 14.0f).withHeight ((float) wave.getY() - r.getY() - 22.0f);
    const auto info = (length > 0.0 ? soundtext::seconds (length) + "  /  " : juce::String()) + T ("original conservé");
    const auto inf = Theme::type (14.0f, 500);
    Theme::label (g, info, head, inf, Theme::sub, juce::Justification::centredRight);
    Theme::label (g, e != nullptr ? e->displayName : juce::String(), head.withTrimmedRight (Theme::widthOf (inf, info) + 20.0f), Theme::type (17.0f, 600), juce::Colours::white);

    const auto a = axis.toFloat();
    for (int i = 0; i <= 4; ++i)
    {
        const auto t = soundtext::seconds (length * i / 4.0);
        const float x = a.getX() + a.getWidth() * (float) i / 4.0f;
        Theme::label (g, t, i == 0 ? a : i == 4 ? a : juce::Rectangle<float> (x - 40.0f, a.getY(), 80.0f, a.getHeight()), Theme::type (12.0f), Theme::dim,
                      i == 0 ? juce::Justification::centredLeft : i == 4 ? juce::Justification::centredRight : juce::Justification::centred);
    }
    for (auto* f : fields) Theme::label (g, f->getTitle(), labels.toFloat().withX ((float) f->getX()).withWidth ((float) f->getWidth()), Theme::type (14.0f, 500), Theme::sub);

    auto s = (o.isTrimmed() ? T ("Sélection de ") : T ("Son entier, ")) + soundtext::seconds ((o.end - o.start) * length, 2);
    if (const double heard = o.heardSeconds (length); std::abs (heard - (o.end - o.start) * length) > 0.005) s << T (", soit ") << soundtext::seconds (heard, 2) << T (" à la vitesse choisie");
    Theme::paragraph (g, s, summary.toFloat(), Theme::type (summary.getWidth() < 300 && s.length() > 30 ? 13.0f : 15.0f, 600), Theme::text, juce::Justification::centredLeft, 2, 1.0f);
}

//==============================================================================
struct PickSoundsDialog::Rows : public juce::Component
{
    explicit Rows (PickSoundsDialog& d) : owner (d) { setTitle (T ("Sons à choisir")); }
    static constexpr int rowH = 44;
    void paint (juce::Graphics& g) override
    {
        const auto clip = g.getClipBounds();
        const float w = (float) getWidth();
        for (int i = juce::jmax (0, clip.getY() / rowH); i < juce::jmin (owner.shown.size(), clip.getBottom() / rowH + 1); ++i)
        {
            const auto* e = owner.ctx.library.find (owner.shown[i]);
            if (e == nullptr) continue;
            const bool on = owner.ticked.contains (e->key);
            const auto r = juce::Rectangle<float> (0.0f, (float) (i * rowH), w, (float) rowH);
            if (on || i == hover) { g.setColour (on ? Theme::selected : Theme::panel2); g.fillRoundedRectangle (r.reduced (0.0f, 1.0f), 8.0f); }
            const auto box = juce::Rectangle<float> (14.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f);
            Theme::card (g, box, 5.0f, on ? Theme::accent : Theme::bg, on ? Theme::accent : Theme::line);
            if (on) icons::draw (g, icons::Ui::check, box.reduced (3.0f), juce::Colours::white);
            const auto f = Theme::type (12.5f);
            const auto folder = soundtext::folder (e->folder);
            const float fw = juce::jmin (w * 0.4f, Theme::widthOf (f, folder) + 4.0f);
            Theme::label (g, folder, { w - 14.0f - fw, r.getY(), fw, r.getHeight() }, f, Theme::dim, juce::Justification::centredRight);
            Theme::label (g, e->displayName, { 46.0f, r.getY(), w - 74.0f - fw, r.getHeight() }, Theme::type (14.0f, 600), on ? juce::Colours::white : Theme::text);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { const int i = e.y / rowH; if (i != hover) { hover = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mouseWasDraggedSinceMouseDown()) toggle (e.y / rowH); }
    void toggle (int i)
    {
        if (! juce::isPositiveAndBelow (i, owner.shown.size())) return;
        const auto k = owner.shown[i];
        if (owner.ticked.contains (k)) owner.ticked.removeString (k); else owner.ticked.add (k);
        uisound::play (UiSound::click, 0.7f);
        owner.ticksChanged();
    }
    PickSoundsDialog& owner;
    int hover = -1;
};

PickSoundsDialog::PickSoundsDialog (AppContext& c, const juce::String& t, const juce::StringArray& initial,
                                    std::function<juce::String (int)> text, std::function<void (juce::StringArray)> fn)
    : Dialog (t, 640, 570, icons::Ui::list), ctx (c), okText (std::move (text)), onOk (std::move (fn)), ticked (initial)
{
    ok = &addFooterButton (okText (ticked.size()), Look::primary, [this]
    {
        const auto fn2 = onOk;
        // dans l'ordre où on les a cochés
        const auto keys = ticked;
        close();
        if (fn2) fn2 (keys);
    });
    addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
    search.onTextChange = [this] { filter(); };
    search.onReturnKey = [this] { if (rows != nullptr && ! shown.isEmpty()) { rows->toggle (0); search.selectAll(); } };
    search.onEscapeKey = [this] { close(); };
    addAndMakeVisible (search);
    all.setFontSize (13.0f);
    all.onClick = [this]
    {
        bool every = true;
        for (auto& k : shown) every = every && ticked.contains (k);
        for (auto& k : shown) if (every) ticked.removeString (k); else ticked.addIfNotAlreadyThere (k);
        ticksChanged();
    };
    addAndMakeVisible (all);
    rows = std::make_unique<Rows> (*this);
    viewport.setViewedComponent (rows.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    filter();
}

PickSoundsDialog::~PickSoundsDialog() { viewport.setViewedComponent (nullptr, false); }

bool PickSoundsDialog::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('f', juce::ModifierKeys::ctrlModifier, 0)) { search.grabKeyboardFocus(); return true; }
    return Dialog::keyPressed (k);
}

void PickSoundsDialog::filter()
{
    const auto prepared = soundsearch::prepareQuery (soundsearch::normalise (search.getText()));
    const bool searching = soundsearch::normalise (search.getText()).isNotEmpty();
    std::vector<std::pair<float, juce::String>> found;
    for (auto& e : ctx.library.getEntries())
    {
        const float s = searching ? soundsearch::score (prepared, e.index) : 1.0f;
        if (! e.failed && s >= soundsearch::kMinScore) found.push_back ({ s, e.key });
    }
    if (searching) std::stable_sort (found.begin(), found.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    shown.clear();
    for (auto& f : found) shown.add (f.second);
    ticksChanged();
    resized();
    viewport.setViewPosition (0, 0);
}

void PickSoundsDialog::ticksChanged()
{
    bool every = ! shown.isEmpty();
    for (auto& k : shown) every = every && ticked.contains (k);
    all.setText (every ? T ("Tout décocher") : T ("Tout cocher"));
    all.setEnabled (! shown.isEmpty());
    if (ok != nullptr) { ok->setText (okText (ticked.size())); ok->setEnabled (! ticked.isEmpty()); }
    if (rows != nullptr) rows->repaint();
    if (isShowing()) resized();
    repaint();
}

void PickSoundsDialog::layout (juce::Rectangle<int> r)
{
    r.removeFromTop (18);
    auto top = r.removeFromTop (42);
    all.setBounds (top.removeFromRight (128));
    top.removeFromRight (10);
    search.setBounds (top);
    r.removeFromTop (10);
    r.removeFromBottom (10);
    viewport.setBounds (r);
    if (rows != nullptr) rows->setSize (r.getWidth() - (shown.size() * Rows::rowH > r.getHeight() ? 14 : 0), juce::jmax (r.getHeight(), shown.size() * Rows::rowH));
}

void PickSoundsDialog::paintContent (juce::Graphics& g)
{
    if (shown.isEmpty())
        Theme::label (g, ctx.library.getEntries().empty() ? T ("Ajoute d'abord des sons à la soundboard.") : T ("Aucun son ne ressemble à ça."), viewport.getBounds().toFloat(), Theme::type (14.0f), Theme::dim, juce::Justification::centred);
}

//==============================================================================
void ImportPackDialog::open (AppContext& ctx, const juce::File& file, std::function<void (juce::StringArray, juce::StringArray)> onDone)
{
    std::vector<std::pair<juce::String, juce::File>> known;
    for (auto& e : ctx.library.getEntries()) known.push_back ({ e.key, e.file });
    auto shared = std::make_shared<std::function<void (juce::StringArray, juce::StringArray)>> (std::move (onDone));
    juce::WeakReference<Deck> alive (&ctx.deck);
    auto* c = &ctx;
    auto hotkeys = &ctx.hotkeys;
    ctx.notify (T ("Lecture du pack…"), false);
    background::run ([alive, c, file, known, shared, hotkeys]
    {
        auto pack = std::make_shared<packs::Pack> (packs::inspect (file));
        if (pack->error.isEmpty()) packs::compareSounds (*pack, known);
        juce::MessageManager::callAsync ([alive, c, pack, shared, hotkeys]
        {
            if (alive == nullptr) return;
            packs::countFreeHotkeys (*pack, *hotkeys);
            if (pack->error.isNotEmpty())
                AskDialog::ask (T ("Pack refusé"), pack->error + T ("\nRien n'a été ajouté à ta soundboard."), { { T ("Fermer"), Look::primary, nullptr } }, icons::Ui::warning);
            else Dialog::show (std::make_unique<ImportPackDialog> (*c, *pack, *shared));
        });
    });
}

ImportPackDialog::ImportPackDialog (AppContext& c, packs::Pack p, std::function<void (juce::StringArray, juce::StringArray)> fn)
    : Dialog (T ("Importer un pack"), 692, 568, icons::Ui::archive), ctx (c), pack (std::move (p)), onDone (std::move (fn))
{
    footerHeight = 97;
    // Dossier cible : un nouveau au nom du pack (conseillé), la racine, ou un dossier existant
    const auto own = packs::safeName (pack.name);
    if (own.isNotEmpty()) folders.add (own);
    folders.addIfNotAlreadyThere ({});
    for (auto& f : ctx.library.getFolders()) folders.addIfNotAlreadyThere (f);
    for (int i = 0; i < folders.size(); ++i)
        folder.addItem (folders[i].isEmpty() ? T ("Sans dossier") : soundtext::folder (folders[i]) + (i == 0 && ! ctx.library.getFolders().contains (folders[i]) ? T ("  (nouveau)") : juce::String()), i + 1);
    folder.setSelectedId (1, juce::dontSendNotification);
    folder.getProperties().set ("glyph", (int) voixlab_art::Id::iFolder);
    folder.setTitle (T ("Dossier cible"));
    twins.addItem (T ("Garder les deux"), 1);
    twins.addItem (T ("Ne pas réimporter"), 2);
    twins.setSelectedId (1, juce::dontSendNotification);
    twins.setTitle (T ("Sons en double"));
    twins.onChange = [this] { if (ok != nullptr) { ok->setText (T ("Importer ") + soundtext::count (toImport(), "son", "sons")); ok->setEnabled (toImport() > 0 || ! pack.lists.empty()); resized(); } };
    hotkeys.setEnabled (pack.hotkeys > 0);
    addAndMakeVisible (folder);
    addChildComponent (twins);
    twins.setVisible (pack.twins > 0);
    addAndMakeVisible (hotkeys);
    ok = &addFooterButton (T ("Importer ") + soundtext::count (toImport(), "son", "sons"), Look::primary, [this] { start(); }, icons::Ui::download);
    addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
}

ImportPackDialog::~ImportPackDialog() { if (work != nullptr) work->cancelled = true; }
int ImportPackDialog::toImport() const { return (int) pack.items.size() - (twins.getSelectedId() == 2 ? pack.twins : 0); }
bool ImportPackDialog::mayClose() { if (work != nullptr) work->cancelled = true; return true; }

void ImportPackDialog::start()
{
    if (work != nullptr) return;
    work = std::make_shared<Work>();
    packs::Options o;
    o.folder = folders[juce::jmax (0, folder.getSelectedId() - 1)];
    o.skipTwins = twins.getSelectedId() == 2;
    for (auto* c : std::initializer_list<juce::Component*> { &folder, &twins, &hotkeys, ok }) c->setEnabled (false);
    startTimerHz (20);
    juce::Component::SafePointer<ImportPackDialog> safe (this);
    const auto root = ctx.library.getFolder();
    background::run ([safe, p = pack, o, root, w = work]
    {
        auto r = std::make_shared<packs::Result> (packs::extract (p, o, root, [w] (double d) { w->progress = d; return ! w->cancelled.load(); }));
        juce::MessageManager::callAsync ([safe, r, w]
        {
            if (safe != nullptr && ! w->cancelled.load()) safe->finished (*r);
            else if (r->error.isEmpty()) packs::undo (*r);                        // fermé entre-temps : on ne laisse rien derrière
        });
    });
}

void ImportPackDialog::finished (const packs::Result& r)
{
    stopTimer();
    if (r.error.isNotEmpty())
    {
        const auto why = r.error;
        work = nullptr;
        close();
        AskDialog::ask (T ("Import impossible"), why + T ("\nTa soundboard n'a pas changé."), { { T ("Fermer"), Look::primary, nullptr } }, icons::Ui::warning);
        return;
    }
    juce::StringArray lists, keys;
    ctx.library.rescan();
    packs::apply (pack, r, ctx.deck, ctx.library, ctx.settings, ctx.hotkeys, hotkeys.getToggleState(), &lists);
    if (hotkeys.getToggleState()) ctx.saveHotkeys();
    for (size_t i = 0; i < r.keys.size(); ++i) if (r.keys[i].isNotEmpty()) keys.addIfNotAlreadyThere (r.keys[i]);
    if (ctx.library.onFolderChanged) ctx.library.onFolderChanged();
    const auto done = onDone;
    work = nullptr;
    auto msg = soundtext::count (r.added, "son importé", "sons importés");
    if (r.skipped > 0) msg << ", " << soundtext::count (r.skipped, "déjà présent", "déjà présents");
    if (! lists.isEmpty()) msg << T (" et ") << soundtext::count (lists.size(), "playlist", "playlists");
    ctx.notify (msg + ".", false);
    close();
    if (done) done (keys, lists);
}

void ImportPackDialog::layout (juce::Rectangle<int> r)
{
    area = r;
    auto rows = r.withTrimmedTop (85);
    const int w = juce::jmin (407, r.getWidth() * 2 / 3);
    folder.setBounds (rows.removeFromTop (40).removeFromRight (w));
    if (twins.isVisible()) { rows.removeFromTop (21); twins.setBounds (rows.removeFromTop (40).removeFromRight (w)); }
    rows.removeFromTop (18);
    hotkeys.setBounds (rows.removeFromTop (48).removeFromRight (56).translated (10, 0));
}

void ImportPackDialog::paintContent (juce::Graphics& g)
{
    const auto r = area.toFloat();
    const auto head = r.withHeight (70.0f);
    juce::String info = soundtext::count ((int) pack.items.size(), "son", "sons") + "   /   " + soundtext::size (pack.bytes);
    if (! pack.lists.empty()) info << "   /   " << soundtext::count ((int) pack.lists.size(), "liste", "listes");
    const auto f = Theme::type (14.0f);
    Theme::label (g, info, head, f, Theme::sub, juce::Justification::centredRight);
    Theme::label (g, pack.name.isEmpty() ? T ("Pack sans nom") : pack.name, head.withTrimmedRight (Theme::widthOf (f, info) + 24.0f), Theme::type (18.0f, 600), juce::Colours::white);
    Theme::rule (g, r.getX(), r.getRight(), r.getY() + 64.0f);
    auto name = [&] (const juce::String& t, const juce::Component& c, bool on = true)
    {
        Theme::label (g, t, juce::Rectangle<float> (r.getX(), (float) c.getY(), (float) c.getX() - r.getX() - 8.0f, (float) c.getHeight()), Theme::type (14.0f, 600), on ? Theme::text : Theme::disabledText);
    };
    name (T ("Dossier cible"), folder);
    if (twins.isVisible()) name (soundtext::count (pack.twins, "doublon", "doublons"), twins);
    name (pack.hotkeys > 0 ? T ("Importer les raccourcis libres (") + juce::String (pack.hotkeys) + ")" : T ("Pas de raccourci libre dans ce pack"), hotkeys, pack.hotkeys > 0);

    const auto box = juce::Rectangle<float> (r.getX(), (float) hotkeys.getBottom() + 18.0f, r.getWidth(), juce::jmin (85.0f, r.getBottom() - (float) hotkeys.getBottom() - 26.0f));
    const bool lacks = ! pack.missing.isEmpty();
    Theme::card (g, box, 10.0f, lacks ? juce::Colour (0xff30251a) : juce::Colour (0xff1d2332), lacks ? juce::Colour (0xff664b28) : juce::Colour (0xff2f3a52));
    icons::draw (g, lacks ? icons::Ui::warning : icons::Ui::info, { box.getX() + 18.0f, box.getCentreY() - 10.0f, 20.0f, 20.0f }, lacks ? Theme::orange : Theme::accentText);
    const auto t1 = juce::Rectangle<float> (box.getX() + 57.0f, box.getCentreY() - 26.0f, box.getWidth() - 74.0f, 24.0f), t2 = t1.translated (0.0f, 25.0f);
    if (work != nullptr)
    {
        const double p = work->progress.load();
        Theme::label (g, T ("Import en cours…  ") + juce::String (juce::roundToInt (p * 100.0)) + " %", t1, Theme::type (15.0f, 600), Theme::text);
        const auto bar = t2.withSizeKeepingCentre (t2.getWidth(), 5.0f);
        g.setColour (Theme::panel3);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (Theme::accent);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (5.0f, bar.getWidth() * (float) p)), 2.5f);
        return;
    }
    Theme::label (g, ! lacks ? T ("Tous les fichiers audio sont présents.") : pack.missing.size() == 1 ? T ("Il manque un son annoncé : ") + pack.missing[0] : T ("Il manque ") + juce::String (pack.missing.size()) + T (" sons annoncés dans ce pack."),
                  t1, Theme::type (15.0f, 600), lacks ? juce::Colour (0xffffd08a) : Theme::text);
    Theme::label (g, T ("Tes raccourcis seront conservés. Aucun son ne sera lancé."), t2, f, Theme::sub);
}

//==============================================================================
ExportPackDialog::ExportPackDialog (AppContext& c, packs::Export e)
    : Dialog (T ("Créer un pack"), 620, 430, icons::Ui::archive), ctx (c), what (std::move (e))
{
    const auto plan = packs::prepare (what, ctx.deck, ctx.library, ctx.hotkeys);
    sounds = plan.sounds;
    bytes = plan.bytes;
    auto keys = what.keys;
    for (auto& uid : what.lists) if (auto* l = ctx.deck.findList (uid)) for (auto& t : l->tracks) keys.addIfNotAlreadyThere (t.key);
    for (auto& k : keys) bound += ctx.hotkeys.getBinding (Deck::playAction (k)).isValid() ? 1 : 0;
    name.setTitle (T ("Nom du pack"));
    name.setFont (Theme::type (15.0f));
    name.setIndents (12, 0);
    name.setJustification (juce::Justification::centredLeft);
    name.setInputRestrictions (60);
    name.setText (what.name, false);
    name.setSelectAllWhenFocused (true);
    name.onReturnKey = [this] { save(); };
    name.onEscapeKey = [this] { close(); };
    name.onTextChange = [this] { ok->setEnabled (sounds > 0 && packs::safeName (name.getText()).isNotEmpty()); };
    addAndMakeVisible (name);
    hotkeys.setEnabled (bound > 0);
    addAndMakeVisible (hotkeys);
    ok = &addFooterButton (T ("Enregistrer le pack…"), Look::primary, [this] { save(); }, icons::Ui::upload);
    addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
    ok->setEnabled (sounds > 0 && packs::safeName (name.getText()).isNotEmpty());
}

void ExportPackDialog::layout (juce::Rectangle<int> r)
{
    area = r;
    r.removeFromTop (48);
    name.setBounds (r.removeFromTop (42));
    r.removeFromTop (14);
    hotkeys.setBounds (r.removeFromTop (48).removeFromRight (56).translated (10, 0));
}

void ExportPackDialog::paintContent (juce::Graphics& g)
{
    const auto r = area.toFloat();
    Theme::label (g, T ("Nom du pack"), r.withTrimmedTop (18.0f).withHeight (24.0f), Theme::type (14.0f, 600), Theme::text);
    Theme::label (g, bound > 0 ? T ("Joindre mes raccourcis (") + juce::String (bound) + ")" : T ("Aucun raccourci sur ces sons"),
                  r.withTop ((float) hotkeys.getY()).withHeight (48.0f), Theme::type (14.0f, 600), bound > 0 ? Theme::text : Theme::disabledText);
    const auto box = r.withTop ((float) hotkeys.getBottom() + 10.0f).withHeight (76.0f);
    Theme::card (g, box, 10.0f, juce::Colour (0xff1d2332), juce::Colour (0xff2f3a52));
    icons::draw (g, icons::Ui::info, { box.getX() + 18.0f, box.getCentreY() - 10.0f, 20.0f, 20.0f }, Theme::accentText);
    const auto t1 = juce::Rectangle<float> (box.getX() + 57.0f, box.getCentreY() - 26.0f, box.getWidth() - 74.0f, 24.0f), t2 = t1.translated (0.0f, 25.0f);
    auto summary = soundtext::count (sounds, "son", "sons") + "  /  " + soundtext::size (bytes);
    if (! what.lists.isEmpty()) summary << "  /  " << soundtext::count (what.lists.size(), "playlist", "playlists");
    if (busy)
    {
        Theme::label (g, T ("Création du pack…  ") + juce::String (juce::roundToInt (*progress * 100.0)) + " %", t1, Theme::type (15.0f, 600), Theme::text);
        const auto bar = t2.withSizeKeepingCentre (t2.getWidth(), 5.0f);
        g.setColour (Theme::panel3);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (Theme::accent);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (5.0f, bar.getWidth() * (float) *progress)), 2.5f);
        return;
    }
    Theme::label (g, sounds == 0 ? T ("Aucun son disponible à mettre dans ce pack.") : summary, t1, Theme::type (15.0f, 600), Theme::text);
    Theme::label (g, T ("Avec leurs réglages et leurs images. Aucun chemin de ton PC n'est écrit."), t2, Theme::type (14.0f), Theme::sub);
}

void ExportPackDialog::save()
{
    const auto clean = packs::safeName (name.getText());
    if (busy || sounds == 0 || clean.isEmpty()) return;
    what.name = name.getText().trim();
    what.withHotkeys = hotkeys.getToggleState();
    chooser = std::make_unique<juce::FileChooser> (T ("Enregistrer le pack"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (clean + packs::extension), juce::String ("*") + packs::extension);
    juce::Component::SafePointer<ExportPackDialog> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        auto& self = *safe;
        const auto dest = fc.getResult().withFileExtension (packs::extension);
        auto plan = std::make_shared<packs::Plan> (packs::prepare (self.what, self.ctx.deck, self.ctx.library, self.ctx.hotkeys));
        self.busy = true;
        for (auto* c : std::initializer_list<juce::Component*> { &self.name, &self.hotkeys, self.ok }) c->setEnabled (false);
        self.startTimerHz (20);
        background::run ([safe, plan, dest, progress = self.progress]
        {
            const auto r = packs::write (*plan, dest, progress.get());
            juce::MessageManager::callAsync ([safe, r, dest]
            {
                if (safe == nullptr) return;
                auto& ctx2 = safe->ctx;
                safe->busy = false;
                safe->stopTimer();
                safe->close();
                if (r.failed()) ctx2.notify (r.getErrorMessage(), true);
                else ctx2.offer (T ("Pack « ") + dest.getFileNameWithoutExtension() + T (" » créé."), T ("Montrer"), [dest] { dest.revealToUser(); });
            });
        });
    });
}

//==============================================================================
void CropDialog::choose (juce::Component& owner, AppContext& ctx, std::function<void (juce::Image, juce::Rectangle<float>)> onDone)
{
    static std::unique_ptr<juce::FileChooser> chooser;
    chooser = std::make_unique<juce::FileChooser> (T ("Choisis une image"), juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg;*.gif");
    juce::Component::SafePointer<juce::Component> safe (&owner);
    auto* c = &ctx;
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, c, onDone] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (safe == nullptr || f == juce::File()) return;
        if (f.getSize() > (juce::int64) 60 << 20) { c->notify (T ("Cette image est trop lourde (60 Mo au plus)."), true); return; }
        background::run ([safe, c, f, onDone]
        {
            auto img = juce::ImageFileFormat::loadFrom (f);
            constexpr int most = 1600;                                    // largement assez pour une miniature
            if (img.isValid() && juce::jmax (img.getWidth(), img.getHeight()) > most)
            {
                const double k = (double) most / juce::jmax (img.getWidth(), img.getHeight());
                img = img.rescaled (juce::jmax (1, juce::roundToInt (img.getWidth() * k)), juce::jmax (1, juce::roundToInt (img.getHeight() * k)), juce::Graphics::mediumResamplingQuality);
            }
            juce::MessageManager::callAsync ([safe, c, img, onDone]
            {
                if (safe == nullptr) return;
                if (img.isNull() || juce::jmin (img.getWidth(), img.getHeight()) < 8) { c->notify (T ("Cette image est illisible."), true); return; }
                Dialog::show (std::make_unique<CropDialog> (img, onDone));
            });
        });
    });
}

CropDialog::CropDialog (juce::Image i, std::function<void (juce::Image, juce::Rectangle<float>)> fn)
    : Dialog (T ("Recadrer l'image"), 520, 600, icons::Ui::eye), image (std::move (i)), onDone (std::move (fn)),
      zoom (T ("Zoom"), {}, {}, [] (float v) { return juce::String (1.0f + v * 5.0f, 1).replaceCharacter ('.', ',') + T ("×"); }, Theme::accentText, 0.0f)
{
    centre = { (float) image.getWidth() * 0.5f, (float) image.getHeight() * 0.5f };
    zoom.onChange = [this] (float v) { scale = 1.0f + v * 5.0f; keepInside(); };
    addAndMakeVisible (zoom);
    addFooterButton (T ("Appliquer"), Look::primary, [this]
    {
        const float s = side();
        const juce::Rectangle<float> crop ((centre.x - s * 0.5f) / (float) image.getWidth(), (centre.y - s * 0.5f) / (float) image.getHeight(), s / (float) image.getWidth(), s / (float) image.getHeight());
        const auto done = onDone;
        const auto img = image;
        close();
        if (done) done (img, crop);
    }, icons::Ui::check);
    addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
}

void CropDialog::keepInside()
{
    const float h = side() * 0.5f;
    centre = { juce::jlimit (h, juce::jmax (h, (float) image.getWidth() - h), centre.x), juce::jlimit (h, juce::jmax (h, (float) image.getHeight() - h), centre.y) };
    repaint();
}

void CropDialog::layout (juce::Rectangle<int> r)
{
    r.removeFromTop (18);
    r.removeFromBottom (14);
    zoom.setBounds (r.removeFromBottom (46));
    r.removeFromBottom (14);
    frame = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
}

void CropDialog::paintContent (juce::Graphics& g)
{
    const auto f = frame.toFloat();
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip;
    clip.addRoundedRectangle (f, 14.0f);
    {
        juce::Graphics::ScopedSaveState inner (g);
        g.reduceClipRegion (clip);
        g.fillAll (Theme::bg);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        const float k = f.getWidth() / side();
        g.drawImageTransformed (image, juce::AffineTransform::translation (-centre.x, -centre.y).scaled (k).translated (f.getCentreX(), f.getCentreY()));
    }
    g.setColour (Theme::accentText);
    g.drawRoundedRectangle (f.reduced (0.75f), 14.0f, 1.5f);
}

void CropDialog::mouseDown (const juce::MouseEvent&) { grabbed = centre; }
void CropDialog::mouseDrag (const juce::MouseEvent& e)
{
    if (! frame.contains (e.getMouseDownPosition()) || frame.isEmpty()) return;
    const float k = side() / (float) frame.getWidth();
    centre = grabbed - e.getOffsetFromDragStart().toFloat() * k;
    keepInside();
}
void CropDialog::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float v = juce::jlimit (0.0f, 1.0f, zoom.getValue() + w.deltaY * 0.15f);
    zoom.setValue (v);
    scale = 1.0f + v * 5.0f;
    keepInside();
}
bool CropDialog::keyPressed (const juce::KeyPress& k)
{
    const float s = side() * 0.05f;
    if (k.isKeyCode (juce::KeyPress::leftKey)) centre.x -= s;
    else if (k.isKeyCode (juce::KeyPress::rightKey)) centre.x += s;
    else if (k.isKeyCode (juce::KeyPress::upKey)) centre.y -= s;
    else if (k.isKeyCode (juce::KeyPress::downKey)) centre.y += s;
    else return Dialog::keyPressed (k);
    keepInside();
    return true;
}

//==============================================================================
PlaybackDialog::PlaybackDialog (AppContext& c, std::function<void()> cleared)
    : Dialog (T ("Paramètres de lecture"), 640, 82 + 5 * 58 + 66 + 28, icons::Ui::sliders), ctx (c)
{
    auto& e = ctx.engine;
    auto add = [this] (const char* title, const char* note, bool state, std::function<void (bool)> apply)
    {
        auto* s = switches.add (new Switch (T (title)));
        s->setToggleState (state, juce::dontSendNotification);
        s->onClick = [s, apply] { apply (s->getToggleState()); };
        addAndMakeVisible (s);
        rows.push_back ({ T (title), T (note), s, {} });
    };
    add ("Volume égalisé", "Tous les sons au même niveau, sans régler chacun.", e.sounds.normalise.load(), [this] (bool on) { ctx.engine.sounds.normalise = on; ctx.engine.uiSounds.preview.normalise = on; ctx.settings.set ("sb.normalise", on); });
    add ("Un seul son à la fois", "Un nouveau son arrête le précédent et met la playlist en pause.", e.sounds.oneAtATime.load(), [this] (bool on) { ctx.engine.sounds.oneAtATime = on; ctx.settings.set ("sb.alone", on); });
    add ("Baisser les sons quand je parle", "Ils remontent dès que tu te tais.", e.duckSounds.load(), [this] (bool on) { ctx.engine.duckSounds = on; ctx.settings.set ("sb.duck", on); });
    add ("Sons dans mon casque", "Avec « M'écouter », tu entends aussi ce qui part dans l'appel.", e.monitorSounds.load(), [this] (bool on) { ctx.engine.monitorSounds = on; ctx.settings.set ("monitor.sounds", on); });
    add ("Garder l'historique", "Pour « Récents » et « Souvent joués ».", ctx.deck.keepsHistory(), [this] (bool on) { ctx.settings.set ("sb.history", on); });
    again.addItem (T ("L'arrêter"), 1);
    again.addItem (T ("Le reprendre au début"), 2);
    again.addItem (T ("Le superposer"), 3);
    again.setSelectedId ((int) e.sounds.retrigger.load() + 1, juce::dontSendNotification);
    again.setTitle (T ("Quand on relance un son"));
    again.onChange = [this]
    {
        const int v = juce::jlimit (0, 2, again.getSelectedId() - 1);
        ctx.engine.sounds.retrigger = (SoundPlayer::Retrigger) v;
        ctx.settings.set ("sb.again", v);
    };
    addAndMakeVisible (again);
    rows.push_back ({ T ("Quand on relance un son"), T ("Ne concerne pas les pistes d'une playlist."), &again, {} });
    clear.setText (T ("Vider"));
    clear.setFontSize (13.0f);
    clear.setHelp (T ("Oublie les sons joués : « Récents » et « Souvent joués » repartent de zéro"), T ("Vider l'historique"));
    clear.setEnabled (! ctx.deck.getRecent().isEmpty());
    clear.onClick = [this, cleared] { ctx.deck.clearHistory(); clear.setEnabled (false); ctx.notify (T ("Historique vidé."), false); if (cleared) cleared(); };
    addAndMakeVisible (clear);
}

void PlaybackDialog::layout (juce::Rectangle<int> r)
{
    r.removeFromTop (8);
    const int h = juce::jmin (58, (r.getHeight() - 8) / (int) rows.size());
    for (auto& row : rows)
    {
        row.area = r.removeFromTop (h);
        auto a = row.area;
        if (row.control == &again) { again.setBounds (a.removeFromRight (230).withSizeKeepingCentre (230, 40)); }
        else row.control->setBounds (a.removeFromRight (46).translated (8, 0).withSizeKeepingCentre (52, juce::jmin (h, 44)));
        if (row.control == switches.getLast()) { a.removeFromRight (10); clear.setBounds (a.removeFromRight (84).withSizeKeepingCentre (84, 34)); }
    }
}

void PlaybackDialog::paintContent (juce::Graphics& g)
{
    for (auto& row : rows)
    {
        const auto r = row.area.toFloat().withTrimmedRight (row.control == &again ? 246.0f : row.control == switches.getLast() ? 150.0f : 60.0f);
        Theme::label (g, row.title, r.withHeight (22.0f).withY (r.getCentreY() - 21.0f), Theme::type (14.0f, 600), Theme::text);
        Theme::label (g, row.note, r.withHeight (20.0f).withY (r.getCentreY() + 1.0f), Theme::type (13.0f), Theme::dim);
        if (&row != &rows.back()) Theme::rule (g, (float) row.area.getX(), (float) row.area.getRight(), (float) row.area.getBottom());
    }
}

//==============================================================================
void ImportReportDialog::List::paint (juce::Graphics& g)
{
    float y = 0.0f;
    for (auto& l : lines)
    {
        const float h = l.level == 0 ? 34.0f : 24.0f;
        Theme::label (g, l.text, { l.level == 0 ? 0.0f : 14.0f, y, (float) getWidth() - 14.0f, h }, Theme::type (l.level == 0 ? 14.0f : 13.0f, l.level == 0 ? 600 : 400), l.colour);
        y += h;
    }
}

ImportReportDialog::ImportReportDialog (const SoundLibrary::Import& r, std::function<void()> addTwins)
    : Dialog (T ("Ajout de sons"), 560, 470, icons::Ui::info)
{
    auto section = [this] (int n, const char* one, const char* many, const juce::StringArray& names, juce::Colour c)
    {
        if (n == 0) return;
        list.lines.push_back ({ soundtext::count (n, one, many), 0, c });
        for (auto& s : names) list.lines.push_back ({ s, 1, Theme::sub });
    };
    juce::StringArray added;
    for (auto& k : r.added) added.add (soundtext::folder (k.upToLastOccurrenceOf ("/", false, false)) + "  /  " + k.fromLastOccurrenceOf ("/", false, false));
    section (r.unreadable.size(), "fichier illisible", "fichiers illisibles", r.unreadable, Theme::orange);
    section (r.twins.size(), "son déjà dans la soundboard, pas recopié", "sons déjà dans la soundboard, pas recopiés", r.twins, Theme::text);
    section (r.ignored.size(), "fichier ignoré : ce n'est pas un son", "fichiers ignorés : ce ne sont pas des sons", r.ignored, Theme::text);
    section (r.added.size(), "son ajouté", "sons ajoutés", added, Theme::on.text);
    int h = 0;
    for (auto& l : list.lines) h += l.level == 0 ? 34 : 24;
    list.setSize (100, h);
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    addFooterButton (T ("Fermer"), Look::primary, [this] { close(); });
    if (! r.twins.isEmpty() && addTwins)
        addFooterButton (T ("Ajouter aussi les doublons"), Look::normal, [this, addTwins] { close(); addTwins(); });
}

void ImportReportDialog::layout (juce::Rectangle<int> r)
{
    viewport.setBounds (r.withTrimmedTop (10).withTrimmedBottom (10));
    list.setSize (r.getWidth() - 14, list.getHeight());
}

//==============================================================================
ActiveSounds::ActiveSounds (AppContext& c) : ctx (c)
{
    all.setFontSize (13.0f);
    all.onClick = [this] { ctx.deck.stopAll(); };
    addAndMakeVisible (all);
    timerCallback();
    startTimerHz (20);
}

void ActiveSounds::open (juce::Component& window, AppContext& ctx, juce::Rectangle<int> anchor) { Popover::show (window, std::make_unique<ActiveSounds> (ctx), anchor); }

std::vector<ActiveSounds::Row> ActiveSounds::read() const
{
    std::vector<Row> out;
    const auto name = [this] (const juce::String& k) { const auto* e = ctx.library.find (k); return e != nullptr ? e->displayName : k.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false); };
    for (auto& p : ctx.engine.sounds.getPlayingSnapshot())
        out.push_back ({ name (p.key), p.paused ? T ("En pause") : soundtext::clock (p.seconds) + " / " + soundtext::clock (p.total), false, false, p.ticket, p.progress });
    for (auto& w : ctx.deck.getWaiting()) out.push_back ({ name (w.first), T ("Préparation…"), w.second == Deck::Where::headphones, true, 0, 0.0f });
    for (auto& p : ctx.engine.uiSounds.preview.getPlayingSnapshot())
        out.push_back ({ name (p.key), soundtext::clock (p.seconds) + " / " + soundtext::clock (p.total), true, false, p.ticket, p.progress });
    return out;
}

void ActiveSounds::timerCallback()
{
    rows = read();
    const int shown = juce::jmin (kMaxRows, (int) rows.size());
    while (stops.size() < shown)
    {
        const int i = stops.size();
        auto* b = stops.add (new FlatButton ({}, icons::Ui::stop, Look::ghost));
        b->setIconSize (14.0f);
        b->onClick = [this, i]
        {
            const auto now = rows;                                   // (relevé au moment du clic)
            if (i >= (int) now.size()) return;
            const auto& r = now[(size_t) i];
            if (r.waiting) { const auto w = ctx.deck.getWaiting(); for (auto& s : w) if ((s.second == Deck::Where::headphones) == r.priv) { ctx.deck.cancelStart (s.first, s.second); break; } }
            else if (r.priv) ctx.engine.uiSounds.preview.stopTicket (r.ticket);
            else ctx.engine.sounds.stopTicket (r.ticket);
        };
        addAndMakeVisible (b);
    }
    for (int i = 0; i < stops.size(); ++i)
    {
        stops[i]->setVisible (i < shown);
        if (i < shown) stops[i]->setHelp (T ("Arrêter « ") + rows[(size_t) i].key + T (" »"));
    }
    all.setEnabled (ctx.deck.getActivity().canStop());
    const int h = 58 + juce::jmax (1, shown) * 52 + ((int) rows.size() > shown ? 24 : 0) + 60;
    if (getWidth() != 340 || getHeight() != h) { setSize (340, h); if (auto* p = getParentComponent()) p->resized(); }
    repaint();
}

void ActiveSounds::resized()
{
    for (int i = 0; i < stops.size(); ++i) stops[i]->setBounds (getWidth() - 50, 52 + i * 52 + 7, 36, 36);
    all.setBounds (16, getHeight() - 54, getWidth() - 32, 38);
}

void ActiveSounds::paint (juce::Graphics& g)
{
    Theme::card (g, getLocalBounds().toFloat(), 14.0f, Theme::panel, Theme::line);
    Theme::label (g, T ("Sons en cours"), { 18.0f, 12.0f, 240.0f, 32.0f }, Theme::type (16.0f, 600), juce::Colours::white);
    if (rows.empty()) Theme::label (g, T ("Rien ne joue."), { 18.0f, 52.0f, (float) getWidth() - 36.0f, 52.0f }, Theme::type (14.0f), Theme::dim);
    const int shown = juce::jmin (kMaxRows, (int) rows.size());
    for (int i = 0; i < shown; ++i)
    {
        const auto& r = rows[(size_t) i];
        const auto a = juce::Rectangle<float> (18.0f, 52.0f + (float) i * 52.0f, (float) getWidth() - 74.0f, 50.0f);
        const auto ink = r.priv ? Theme::aqua : Theme::accentText;
        icons::draw (g, r.waiting ? icons::Ui::clock : r.priv ? icons::Ui::headphones : icons::Ui::level, { a.getX(), a.getY() + 9.0f, 17.0f, 17.0f }, ink);
        const auto df = Theme::type (12.0f, 500);
        const auto detail = (r.priv ? T ("Casque  ") : juce::String()) + r.detail;
        const float dw = Theme::widthOf (df, detail) + 2.0f;
        Theme::label (g, detail, a.withHeight (34.0f).withTrimmedLeft (a.getWidth() - dw), df, Theme::sub, juce::Justification::centredRight);
        Theme::label (g, r.key, a.withHeight (34.0f).withTrimmedLeft (27.0f).withTrimmedRight (dw + 8.0f), Theme::type (14.0f, 600), Theme::text);
        const auto bar = juce::Rectangle<float> (a.getX() + 27.0f, a.getY() + 37.0f, a.getWidth() - 27.0f, 4.0f);
        g.setColour (Theme::panel3);
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (ink);
        if (r.progress > 0.0f) g.fillRoundedRectangle (bar.withWidth (juce::jmax (4.0f, bar.getWidth() * r.progress)), 2.0f);
    }
    if ((int) rows.size() > shown)
        Theme::label (g, T ("et ") + juce::String ((int) rows.size() - shown) + T (" de plus"), { 45.0f, 52.0f + (float) shown * 52.0f, 200.0f, 22.0f }, Theme::type (13.0f), Theme::dim);
}
