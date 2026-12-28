// Réglages > Sauvegardes : créer, choisir, voir ce qui change, restaurer, revenir en arrière.
#include "SettingsPage.h"
#include "SoundboardPage.h"
#include "../Backup.h"

using namespace settingsui;
using Look = FlatButton::Look;

namespace
{
juce::String version() { return juce::JUCEApplication::getInstance() != nullptr ? juce::JUCEApplication::getInstance()->getApplicationVersion() : juce::String(); }

/** « 24 décembre 2026 », ou « Aujourd'hui à 15 h 42 ». */
juce::String day (juce::Time t)
{
    static const char* const months[] = { "janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre" };
    return juce::String (t.getDayOfMonth()) + (t.getDayOfMonth() == 1 ? "er " : " ") + T (months[t.getMonth()]) + " " + juce::String (t.getYear());
}
juce::String moment (juce::Time t)
{
    const auto now = juce::Time::getCurrentTime();
    const auto same = [] (juce::Time a, juce::Time b) { return a.getYear() == b.getYear() && a.getDayOfYear() == b.getDayOfYear(); };
    const auto hour = juce::String (t.getHours()) + " h " + juce::String (t.getMinutes()).paddedLeft ('0', 2);
    if (same (t, now)) return T ("Aujourd'hui à ") + hour;
    if (same (t, now - juce::RelativeTime::days (1))) return T ("Hier à ") + hour;
    return day (t) + T (" à ") + hour;
}

/** « 37 sons, 8 voix, 2 profils et 14 raccourcis » */
juce::String inventory (const backup::Count& c)
{
    juce::StringArray t;
    const auto add = [&t] (int n, const char* one, const char* many) { if (n > 0) t.add (soundtext::count (n, one, many)); };
    add (c.sounds, "son", "sons");
    add (c.voices, "voix", "voix");
    add (c.profiles, "profil", "profils");
    add (c.lists, "playlist", "playlists");
    add (c.hotkeys, "raccourci", "raccourcis");
    if (t.isEmpty()) return T ("rien de plus que les réglages");
    if (t.size() == 1) return t[0];
    const auto last = t[t.size() - 1];
    t.remove (t.size() - 1);
    return t.joinIntoString (", ") + " et " + last;
}

backup::Sounds librarySounds (AppContext& ctx)
{
    backup::Sounds s;
    for (auto& e : ctx.library.getEntries()) s.push_back ({ e.key, e.file });
    return s;
}

void progressBar (juce::Graphics& g, juce::Rectangle<float> r, double p)
{
    g.setColour (Theme::panel3);
    g.fillRoundedRectangle (r, 2.5f);
    g.setColour (Theme::accent);
    g.fillRoundedRectangle (r.withWidth (juce::jmax (5.0f, r.getWidth() * (float) juce::jlimit (0.0, 1.0, p))), 2.5f);
}

void note (juce::Graphics& g, juce::Rectangle<float> r, icons::Ui icon, const juce::String& text, juce::Colour colour = Theme::accentText)
{
    g.setColour (juce::Colour (0xff1d2333));
    g.fillRoundedRectangle (r, 9.0f);
    icons::draw (g, icon, { r.getX() + 16.0f, r.getCentreY() - 9.5f, 19.0f, 19.0f }, colour);
    Theme::paragraph (g, text, r.withTrimmedLeft (50.0f).withTrimmedRight (14.0f), Theme::type (13.0f), Theme::sub, juce::Justification::centredLeft, 3, 1.0f);
}

//==============================================================================
/** « Créer une sauvegarde » : complète ou réglages seuls, avec ce qu'elle contiendra et son poids. */
class BackupDialog : public Dialog, private juce::Timer
{
public:
    BackupDialog (AppContext& c, std::function<void()> fn)
        : Dialog (T ("Créer une sauvegarde"), 640, 500, icons::Ui::archive), ctx (c), onDone (std::move (fn)),
          full (T ("Complète, avec les sons")), light (T ("Réglages seuls")), voices ({})
    {
        full.onClick = [this] { choose (true); };
        light.onClick = [this] { choose (false); };
        voices.onClick = [this] { count(); };
        voices.setToggleState (true, juce::dontSendNotification);
        for (auto* b : std::initializer_list<juce::Component*> { &full, &light, &voices }) addAndMakeVisible (b);
        ok = &addFooterButton (T ("Créer"), Look::primary, [this] { start (nextFile()); }, icons::Ui::archive);
        elsewhere = &addFooterButton (T ("Enregistrer ailleurs…"), Look::normal, [this] { pick(); });
        addFooterButton (T ("Annuler"), Look::ghost, [this] { close(); });
        choose (true);
    }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        area = r;
        r.removeFromTop (22);
        auto row = r.removeFromTop (92);
        full.setBounds (row.removeFromLeft ((row.getWidth() - 12) / 2));
        row.removeFromLeft (12);
        light.setBounds (row);
        r.removeFromTop (72);
        voices.setBounds (r.removeFromTop (34));
    }

    void paintContent (juce::Graphics& g) override
    {
        const auto r = area.toFloat();
        const float y = (float) full.getBottom() + 20.0f;
        Theme::label (g, T ("Dedans"), { r.getX(), y, r.getWidth(), 22.0f }, Theme::type (14.0f, 600), Theme::text);
        auto all = plan.count;
        if (! plan.full) all.sounds = 0;
        Theme::label (g, (all.sounds + all.voices + all.profiles + all.lists + all.hotkeys > 0 ? inventory (all) + T (", ") : juce::String()) + T ("plus tous tes réglages"), { r.getX(), y + 22.0f, r.getWidth(), 22.0f }, Theme::type (14.0f), Theme::sub);
        const auto box = r.withTrimmedTop (r.getHeight() - 88.0f).withHeight (70.0f);
        if (work != nullptr)
        {
            Theme::label (g, work->progress < 0.65 ? T ("Copie en cours…") : T ("Relecture pour vérifier…"), box.withHeight (30.0f).translated (0.0f, 6.0f), Theme::type (14.0f, 600), Theme::text);
            progressBar (g, box.withTrimmedTop (44.0f).withHeight (5.0f), work->progress);
        }
        else if (error.isNotEmpty()) note (g, box, icons::Ui::warning, error, Theme::orange);
        else note (g, box, icons::Ui::lock, T ("Garde-la pour toi : elle contient les noms de tes sons, tes touches et tes appareils. Pour envoyer des sons à quelqu'un, crée plutôt un pack."));
    }

    bool mayClose() override
    {
        if (work != nullptr) work->cancelled = true;            // l'écriture s'arrête et ne laisse rien
        return true;
    }

private:
    /** Grande case à choix. */
    struct Choice : juce::Button
    {
        explicit Choice (const juce::String& n) : juce::Button (n), title (n) { setTitle (n); setMouseCursor (juce::MouseCursor::PointingHandCursor); setMouseClickGrabsKeyboardFocus (false); setHasFocusOutline (true); }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat();
            const bool on = getToggleState();
            Theme::card (g, r, 10.0f, on ? Theme::selected : over ? Theme::panel3 : Theme::panel2, on ? Theme::selectedEdge : Theme::border);
            const auto dot = juce::Rectangle<float> (18.0f, 24.0f, 18.0f, 18.0f);
            g.setColour (on ? Theme::accentText : Theme::dim);
            g.drawEllipse (dot.reduced (1.0f), 1.6f);
            if (on) g.fillEllipse (dot.reduced (5.0f));
            Theme::label (g, title, { 50.0f, 20.0f, r.getWidth() - 60.0f, 26.0f }, Theme::type (15.0f, 600), juce::Colours::white);
            Theme::label (g, detail, { 50.0f, 47.0f, r.getWidth() - 60.0f, 22.0f }, Theme::type (13.0f), Theme::sub);
        }
        juce::String title, detail;
    };

    void choose (bool withSounds)
    {
        full.setToggleState (withSounds, juce::dontSendNotification);
        light.setToggleState (! withSounds, juce::dontSendNotification);
        count();
    }

    void count()
    {
        const auto sounds = librarySounds (ctx);
        const bool mine = voices.getToggleState();
        const auto a = backup::prepare (ctx.settings, sounds, true, mine, version()), b = backup::prepare (ctx.settings, sounds, false, false, version());
        const int recordings = b.count.recordings;
        full.detail = soundtext::count (a.count.sounds, "son", "sons") + "  /  " + soundtext::size (a.bytes);
        light.detail = T ("Sans les fichiers audio  /  ") + soundtext::size (juce::jmax ((juce::int64) 1000, b.bytes + 4096));
        voices.setText (T ("Avec mes enregistrements (") + juce::String (recordings) + ")");
        voices.setVisible (full.getToggleState() && recordings > 0);
        plan = full.getToggleState() ? a : b;
        error = full.getToggleState() && a.bytes > backup::kMaxTotal ? T ("Tes sons pèsent plus de 1,9 Go. Fais une sauvegarde des réglages seuls, et copie le dossier des sons à part.") : juce::String();
        if (ok != nullptr) for (auto* b2 : { ok, elsewhere }) b2->setEnabled (error.isEmpty());
        full.repaint();
        light.repaint();
        repaint();
    }

    juce::File nextFile() const
    {
        const auto base = backup::folder().getChildFile ("VoixLab " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %Hh%M") + (plan.full ? juce::String() : T (" réglages")) + backup::extension);
        auto f = base;
        for (int i = 2; f.exists(); ++i) f = base.getSiblingFile (base.getFileNameWithoutExtension() + " (" + juce::String (i) + ")" + backup::extension);
        return f;
    }

    void pick()
    {
        chooser = std::make_unique<juce::FileChooser> (T ("Enregistrer la sauvegarde"), nextFile(), juce::String ("*") + backup::extension);
        juce::Component::SafePointer<BackupDialog> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
        {
            if (safe != nullptr && fc.getResult() != juce::File()) safe->start (fc.getResult().withFileExtension (backup::extension));
        });
    }

    void start (const juce::File& dest)
    {
        if (work != nullptr) return;
        count();                                                // l'état du moment
        if (error.isNotEmpty()) return;
        work = std::make_shared<backup::Work>();
        for (auto* c : std::initializer_list<juce::Component*> { &full, &light, &voices, ok, elsewhere }) c->setEnabled (false);
        startTimerHz (20);
        juce::Component::SafePointer<BackupDialog> safe (this);
        background::run ([safe, p = plan, w = work, dest]
        {
            const auto r = backup::write (p, dest, *w);
            juce::MessageManager::callAsync ([safe, r, dest, p] { if (safe != nullptr) safe->finished (r, dest, p); });
        });
    }

    void finished (const juce::Result& r, const juce::File& dest, const backup::Plan& p)
    {
        stopTimer();
        work = nullptr;
        for (auto* c : std::initializer_list<juce::Component*> { &full, &light, &voices, ok, elsewhere }) c->setEnabled (true);
        if (r.failed()) { error = r.getErrorMessage(); uisound::play (UiSound::error); repaint(); return; }
        auto* o = new juce::DynamicObject();
        const juce::var last (o);
        o->setProperty ("file", dest.getFullPathName());
        o->setProperty ("date", juce::Time::currentTimeMillis());
        o->setProperty ("bytes", dest.getSize());
        o->setProperty ("sounds", p.full ? p.count.sounds : 0);
        ctx.settings.set ("backup.last", juce::JSON::toString (last, true));
        auto& c = ctx;
        const auto fn = onDone;
        close();
        c.offer (T ("Sauvegarde créée et vérifiée."), T ("Montrer"), [dest] { dest.revealToUser(); });
        if (fn) fn();
    }

    void timerCallback() override { repaint(); }

    AppContext& ctx;
    std::function<void()> onDone;
    Choice full, light;
    Tick voices;
    FlatButton* ok = nullptr;
    FlatButton* elsewhere = nullptr;
    backup::Plan plan;
    juce::String error;
    std::shared_ptr<backup::Work> work;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> area;
};

//==============================================================================
/** Prépare une restauration (ou un retour en arrière) en montrant l'avancement, puis recharge VoixLab. */
void launchRestore (AppContext& ctx, std::shared_ptr<backup::Work> work, std::function<backup::Ready()> prepare, std::function<void (const juce::String& error)> failed)
{
    const auto restart = ctx.rebuild;
    background::run ([restart, work, prepare = std::move (prepare), failed = std::move (failed)]
    {
        auto ready = std::make_shared<backup::Ready> (prepare());
        juce::MessageManager::callAsync ([restart, work, ready, failed]
        {
            if (work->cancelled) { backup::discard (*ready); return; }
            if (ready->error.isNotEmpty()) { failed (ready->error); return; }
            restart ([ready] { Settings s; backup::commit (*ready, s); });
        });
    });
}

/** Ce qui diffère, ligne par ligne, puis la restauration. Rien ne change avant « Restaurer ». */
class RestoreDialog : public Dialog, private juce::Timer
{
public:
    RestoreDialog (AppContext& c, std::shared_ptr<backup::Merge> m)
        : Dialog (m->conflicts.empty() ? T ("Restaurer cette sauvegarde") : T ("Examiner les conflits"), 880, m->conflicts.empty() ? 430 : 640, icons::Ui::history), ctx (c), merge (std::move (m))
    {
        setSubtitle (T ("Sauvegarde du ") + day (merge->archive.date) + (merge->archive.app.isNotEmpty() ? T (", VoixLab ") + merge->archive.app : juce::String()));
        for (auto& x : merge->conflicts) holder.addAndMakeVisible (rows.add (new Row (ctx, *merge, x)));
        view.setViewedComponent (&holder, false);
        view.setScrollBarsShown (true, false);
        addAndMakeVisible (view);
        for (auto* b : { &mine, &theirs }) { b->setFontSize (13.0f); addAndMakeVisible (b); b->setVisible (! rows.isEmpty()); }
        mine.onClick = [this] { all (1); };
        theirs.onClick = [this] { all (2); };
        ok = &addFooterButton (T ("Restaurer"), Look::primary, [this] { start(); }, icons::Ui::history);
        addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
    }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        area = r;
        auto bottom = r.removeFromBottom (rows.isEmpty() ? 84 : 84);
        box = bottom.reduced (0, 8).withTrimmedBottom (6);
        if (rows.isEmpty()) { view.setBounds ({}); return; }
        auto top = r.removeFromTop (62).withSizeKeepingCentre (r.getWidth(), 36);
        theirs.setBounds (top.removeFromRight (theirs.getIdealWidth (30)));
        top.removeFromRight (10);
        mine.setBounds (top.removeFromRight (mine.getIdealWidth (30)));
        view.setBounds (r.withWidth (r.getWidth() + 14));
        const int w = r.getWidth();
        int y = 0;
        for (auto* row : rows) { row->setBounds (0, y, w, Row::height); y += Row::height; }
        holder.setSize (w, y);
    }

    void paintContent (juce::Graphics& g) override
    {
        const auto r = area.toFloat();
        if (! rows.isEmpty()) Theme::label (g, T ("Choisis pour chaque différence, ou d'un coup :"), r.withHeight (62.0f), Theme::type (14.0f), Theme::sub);
        else
        {
            float y = r.getY() + 20.0f;
            for (auto& l : whatComes())
            {
                icons::draw (g, icons::Ui::check, { r.getX(), y + 3.0f, 16.0f, 16.0f }, Theme::green);
                Theme::label (g, l, { r.getX() + 28.0f, y, r.getWidth() - 28.0f, 22.0f }, Theme::type (14.0f), Theme::text);
                y += 28.0f;
            }
        }
        const auto b = box.toFloat();
        if (work != nullptr)
        {
            Theme::label (g, work->progress < 0.6 ? T ("Vérification et préparation…") : T ("Copie de sécurité…"), b.withHeight (32.0f), Theme::type (14.0f, 600), Theme::text);
            progressBar (g, b.withTrimmedTop (42.0f).withHeight (5.0f), work->progress);
        }
        else if (error.isNotEmpty()) note (g, b, icons::Ui::warning, error, Theme::orange);
        else
        {
            const auto come = whatComes();
            note (g, b, icons::Ui::info, (rows.isEmpty() || come.isEmpty() ? juce::String() : T ("Dans tous les cas : ") + come.joinIntoString (", ").toLowerCase() + ".\n")
                                          + T ("Une copie de sécurité est faite avant. Ce qui n'existe qu'ici n'est jamais supprimé. Ta voix se coupe quelques secondes, le temps de recharger VoixLab."));
        }
    }

    bool mayClose() override { if (work != nullptr) work->cancelled = true; return true; }

private:
    struct Row : juce::Component
    {
        static constexpr int height = 66;
        Row (AppContext& c, const backup::Merge& m, backup::Conflict& x) : conflict (x)
        {
            using K = backup::Conflict;
            static const icons::Ui glyphs[] = { icons::Ui::gear, icons::Ui::mic, icons::Ui::wand, icons::Ui::game, icons::Ui::list, icons::Ui::keyboard, icons::Ui::speaker };
            icon = x.kind == K::device && x.id == "monitor.device" ? icons::Ui::headphones : x.kind == K::device && x.id == "audio.out" ? icons::Ui::speaker : glyphs[x.kind];
            name = x.kind == K::hotkey ? c.hotkeys.describeAction (x.id) : x.name;
            const auto here = T ("Ici : "), there = T ("Sauvegarde : ");
            if (x.kind == K::voice || x.kind == K::profile) detail = T ("Ce qui diffère : ") + x.there;
            else if (x.kind == K::hotkey) detail = here + (x.here.isNotEmpty() ? x.here : x.options.isEmpty() ? T ("aucune touche") : x.there + T (" sert à « ") + c.hotkeys.describeAction (x.options[0]) + T (" »")) + T ("     ") + there + x.there;
            else if (x.kind == K::device) detail = there + x.there + (m.absent.contains (x.name) ? T (" (pas branché ici)") : juce::String());
            else detail = here + x.here + "     " + there + x.there;
            if (x.kind == K::device) for (int i = 0; i < x.options.size(); ++i) box.addItem (i == 0 ? (x.options[0].isEmpty() ? T ("Choisir plus tard") : T ("Garder ") + x.options[0]) : x.options[i], i + 1);
            else
            {
                box.addItem (T ("Garder le mien"), 1);
                box.addItem (T ("Prendre la sauvegarde"), 2);
                if (x.mayKeepBoth) box.addItem (T ("Garder les deux"), 3);
            }
            box.setSelectedId (x.choice + 1, juce::dontSendNotification);
            box.setTitle (name);
            box.onChange = [this] { conflict.choice = box.getSelectedId() - 1; };
            addAndMakeVisible (box);
        }
        void resized() override { box.setBounds (getWidth() - 236, 13, 232, 40); }
        void paint (juce::Graphics& g) override
        {
            const float w = (float) getWidth() - 308.0f;
            icons::draw (g, icon, { 12.0f, 23.0f, 20.0f, 20.0f }, Theme::accentText);
            Theme::label (g, name, { 50.0f, 11.0f, w, 22.0f }, Theme::type (15.0f, 600), juce::Colours::white);
            Theme::label (g, detail, { 50.0f, 34.0f, w, 20.0f }, Theme::type (13.0f), Theme::sub);
            Theme::rule (g, 0.0f, (float) getWidth(), (float) height - 1.0f);
        }
        backup::Conflict& conflict;
        icons::Ui icon;
        juce::String name, detail;
        ListComboBox box;
    };

    juce::StringArray whatComes() const
    {
        juce::StringArray t;
        const auto& a = merge->added;
        const auto add = [&t] (int n, const char* one, const char* many) { if (n > 0) t.add (soundtext::count (n, one, many)); };
        add (a.sounds, "son ajouté", "sons ajoutés");
        add (a.voices, "voix ajoutée", "voix ajoutées");
        add (a.profiles, "profil ajouté", "profils ajoutés");
        add (a.lists, "playlist ajoutée", "playlists ajoutées");
        add (a.hotkeys, "raccourci ajouté", "raccourcis ajoutés");
        add (merge->missing, "son absent d'ici (seuls ses réglages reviennent)", "sons absents d'ici (seuls leurs réglages reviennent)");
        if (t.isEmpty() && rows.isEmpty()) t.add (T ("Tout ce qu'elle contient est déjà ici : rien ne changera."));
        return t;
    }

    void all (int id) { for (auto* r : rows) if (r->conflict.kind != backup::Conflict::device) r->box.setSelectedId (id, juce::sendNotificationSync); }

    void start()
    {
        if (work != nullptr) return;
        merge->here.settings = ctx.settings.getAll();           // les tout derniers changements comptent
        work = std::make_shared<backup::Work>();
        error = {};
        for (auto* r : rows) r->box.setEnabled (false);
        for (auto* b : { ok, &mine, &theirs }) b->setEnabled (false);
        startTimerHz (20);
        juce::Component::SafePointer<RestoreDialog> safe (this);
        launchRestore (ctx, work, [m = merge, w = work, home = ctx.settings.getFolder(), v = version()] { return backup::stage (*m, home, v, *w); }, [safe] (const juce::String& why)
        {
            if (safe == nullptr) return;
            safe->stopTimer();
            safe->work = nullptr;
            safe->error = why;
            for (auto* r : safe->rows) r->box.setEnabled (true);
            for (auto* b : { safe->ok, &safe->mine, &safe->theirs }) b->setEnabled (true);
            uisound::play (UiSound::error);
            safe->repaint();
        });
    }
    void timerCallback() override { repaint (box); }

    AppContext& ctx;
    std::shared_ptr<backup::Merge> merge;
    juce::OwnedArray<Row> rows;
    juce::Component holder;
    juce::Viewport view;
    FlatButton mine { T ("Garder les miens") }, theirs { T ("Prendre la sauvegarde") };
    FlatButton* ok = nullptr;
    std::shared_ptr<backup::Work> work;
    juce::String error;
    juce::Rectangle<int> area, box;
};

/** Attente pendant un retour en arrière. */
class UndoDialog : public Dialog, private juce::Timer
{
public:
    UndoDialog() : Dialog (T ("Retour en arrière…"), 500, 230, icons::Ui::history), work (std::make_shared<backup::Work>())
    {
        addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
        startTimerHz (20);
    }
    void fail (const juce::String& e) { error = e; stopTimer(); setTitleText (T ("Retour impossible")); repaint(); }
    std::shared_ptr<backup::Work> work;
protected:
    void layout (juce::Rectangle<int> r) override { area = r; }
    void paintContent (juce::Graphics& g) override
    {
        if (error.isNotEmpty()) { Theme::paragraph (g, error, area.toFloat(), Theme::type (14.0f), Theme::text, juce::Justification::centredLeft, 3, 1.0f); }
        else progressBar (g, area.toFloat().withSizeKeepingCentre ((float) area.getWidth(), 5.0f), work->progress);
    }
    bool mayClose() override { work->cancelled = true; return true; }
private:
    void timerCallback() override { repaint(); }
    juce::String error;
    juce::Rectangle<int> area;
};

void undoRestore (AppContext& ctx, const backup::Journal& j)
{
    auto d = std::make_unique<UndoDialog>();
    juce::Component::SafePointer<UndoDialog> safe (d.get());
    auto work = d->work;
    Dialog::show (std::move (d));
    launchRestore (ctx, work, [j, work, now = ctx.settings.getAll(), sounds = ctx.library.getFolder(), home = ctx.settings.getFolder()] { return backup::stageUndo (j, now, sounds, home, *work); },
                   [safe] (const juce::String& e) { if (safe != nullptr) safe->fail (e); });
}

void askUndo (AppContext& ctx, const backup::Journal& j)
{
    auto* c = &ctx;
    AskDialog::ask (T ("Revenir en arrière ?"), T ("Tes réglages et les sons remplacés redeviennent comme avant la restauration. Les sons ajoutés par la restauration sont retirés. Tes réglages d'aujourd'hui sont gardés dans une copie de sécurité. Ta voix se coupe quelques secondes."),
                    { { T ("Revenir en arrière"), Look::primary, [c, j] { undoRestore (*c, j); } }, { T ("Annuler"), Look::normal, {} } }, icons::Ui::history);
}

/** « Restauration terminée » : ce qui a été fait, et de quoi l'annuler. */
class ReportDialog : public Dialog
{
public:
    ReportDialog (AppContext& ctx, const backup::Journal& j)
        : Dialog (j.error.isNotEmpty() ? T ("Restauration annulée") : j.undone ? T ("Retour en arrière terminé") : T ("Restauration terminée"), 640, 0, j.error.isNotEmpty() ? icons::Ui::warning : icons::Ui::check), journal (j)
    {
        lines = j.error.isNotEmpty() ? juce::StringArray (j.error) : j.lines;
        setSubtitle (j.name);
        setIdealSize (640, headerHeight + footerHeight + 34 + 30 * lines.size() + (j.error.isEmpty() ? 34 : 0));
        auto* c = &ctx;
        addFooterButton (T ("Compris"), Look::primary, [this] { close(); });
        bool device = false;
        for (auto& l : lines) device = device || l.contains (T ("n'est pas branché"));
        if (device) addFooterButton (T ("Choisir mes appareils"), Look::normal, [this, c] { close(); c->goTo (3, "audio"); });
        if (j.error.isEmpty() && ! j.undone) addFooterButton (T ("Revenir en arrière"), Look::ghost, [this, c, j] { close(); askUndo (*c, j); }, icons::Ui::none, true);
    }
protected:
    void layout (juce::Rectangle<int> r) override { area = r; }
    void paintContent (juce::Graphics& g) override
    {
        const auto r = area.toFloat();
        float y = r.getY() + 16.0f;
        for (auto& l : lines)
        {
            const bool warn = journal.error.isNotEmpty() || l.contains (T ("n'est pas branché"));
            icons::draw (g, warn ? icons::Ui::warning : icons::Ui::check, { r.getX(), y + 4.0f, 16.0f, 16.0f }, warn ? Theme::orange : Theme::green);
            Theme::paragraph (g, l, juce::Rectangle<float> (r.getX() + 28.0f, y, r.getWidth() - 28.0f, 24.0f), Theme::type (14.0f), Theme::text, juce::Justification::centredLeft, 1, 0.8f);
            y += 30.0f;
        }
        if (journal.error.isEmpty()) Theme::label (g, T ("Copie de sécurité : ") + journal.safety.getFileNameWithoutExtension(), { r.getX(), y + 4.0f, r.getWidth(), 22.0f }, Theme::type (13.0f), Theme::dim);
    }
private:
    backup::Journal journal;
    juce::StringArray lines;
    juce::Rectangle<int> area;
};

//==============================================================================
/** Réglages > Sauvegardes. */
class BackupSection : public SettingsSection
{
public:
    explicit BackupSection (AppContext& c) : SettingsSection (c, T ("Sauvegardes"))
    {
        create.setFontSize (13.0f);
        juce::Component::SafePointer<BackupSection> safe (this);
        create.onClick = [this, safe] { Dialog::show (std::make_unique<BackupDialog> (ctx, [safe] { if (safe != nullptr) safe->refresh(); })); };
        tools = { &create };
        for (auto* b : { &restore, &folder, &cancel, &examine, &undo }) { b->setFontSize (13.0f); addChildComponent (b); }
        restore.setVisible (true);
        folder.setVisible (true);
        restore.onClick = [this] { pick(); };
        folder.onClick = [] { backup::folder().createDirectory(); backup::folder().startAsProcess(); };
        cancel.onClick = [this] { drop(); };
        examine.onClick = [this] { if (preview != nullptr && preview->archive.error.isEmpty()) Dialog::show (std::make_unique<RestoreDialog> (ctx, preview)); else drop(); };
        undo.onClick = [this] { askUndo (ctx, journal); };
        addAndMakeVisible (holder);
    }
    ~BackupSection() override { if (work != nullptr) work->cancelled = true; }

    int idealHeight (int) const override { return 202 + 18 + lowerHeight(); }

    void refresh() override
    {
        last = juce::JSON::parse (ctx.settings.getString ("backup.last"));
        journal = backup::readJournal (ctx.settings.getFolder());
        juce::Component::SafePointer<BackupSection> safe (this);
        background::run ([safe] { auto all = std::make_shared<std::vector<backup::Brief>> (backup::list()); juce::MessageManager::callAsync ([safe, all] { if (safe != nullptr) { safe->files = std::move (*all); safe->fill(); } }); });
        update();
    }

    void sync() override { if (work != nullptr) repaint (cardB); }

    /** Ouvre une sauvegarde (choisie, glissée sur la fenêtre ou ouverte depuis Windows). */
    void openFile (const juce::File& f) override
    {
        drop();
        work = std::make_shared<backup::Work>();
        opened = f;
        update();
        backup::Here here { ctx.settings.getAll(), librarySounds (ctx), ctx.library.getFolder(), ctx.engine.getInputNames(), ctx.engine.getOutputNames() };
        juce::Component::SafePointer<BackupSection> safe (this);
        background::run ([safe, f, w = work, here]
        {
            auto archive = backup::open (f, *w);
            auto m = std::make_shared<backup::Merge> (backup::compare (std::move (archive), here, *w));
            juce::MessageManager::callAsync ([safe, m, w]
            {
                if (safe == nullptr || w->cancelled) return;
                safe->work = nullptr;
                safe->preview = m;
                if (m->archive.error.isNotEmpty()) uisound::play (UiSound::error);
                safe->update();
            });
        });
    }

    void resized() override
    {
        auto r = getLocalBounds();
        cardA = r.removeFromTop (202);
        r.removeFromTop (18);
        cardB = r.withHeight (lowerHeight());
        const int x = cardA.getX() + 24, room = splitX() - x - 12 - 13, first = juce::jmin (236, room * 53 / 100);
        restore.setBounds (x, cardA.getY() + 137, first, 40);
        folder.setBounds (x + first + 13, cardA.getY() + 137, juce::jmin (207, room - first), 40);
        auto row = cardB.reduced (24, 0).withTop (cardB.getY() + 217).withHeight (42);
        examine.setBounds (row.removeFromRight (228));
        row.removeFromRight (12);
        cancel.setBounds (row.removeFromRight (142));
        undo.setBounds (cardB.getRight() - 24 - 200, cardB.getY() + 14, 200, 38);
        holder.setBounds (cardB.getX() + 10, cardB.getY() + kListTop, cardB.getWidth() - 20, (int) rows.size() * kRow);
        for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * kRow, holder.getWidth(), kRow - 2);
    }

    void paint (juce::Graphics& g) override
    {
        const float x = (float) cardA.getX() + 24.0f, y = (float) cardA.getY(), split = (float) splitX();
        card (g, cardA, icons::Ui::folder, T ("Données locales"));
        Theme::label (g, T ("Voix, sons, listes, profils, raccourcis et réglages"), { x, y + 63.0f, split - x - 12.0f, 24.0f }, Theme::type (16.0f, 600), Theme::text);
        Theme::paragraph (g, T ("Conserve une copie de tes données avant de changer de PC ou de version."), juce::Rectangle<float> (x, y + 91.0f, split - x - 12.0f, 40.0f), Theme::type (14.0f), Theme::sub, juce::Justification::topLeft, 2, 1.0f);
        g.setColour (Theme::border);
        g.fillRect (split, y + 26.0f, 1.0f, 148.0f);
        const float x2 = split + 28.0f, w2 = (float) cardA.getRight() - x2 - 14.0f;
        Theme::label (g, T ("DERNIÈRE SAUVEGARDE"), { x2, y + 37.0f, w2, 20.0f }, Theme::caps(), Theme::dim);
        if (const auto path = last["file"].toString(); juce::File::isAbsolutePath (path))
        {
            const bool there = juce::File (path).existsAsFile();
            Theme::label (g, moment (juce::Time ((juce::int64) last["date"])), { x2, y + 72.0f, w2, 28.0f }, Theme::type (20.0f, 600), Theme::text);
            const int n = last["sounds"];
            Theme::label (g, soundtext::size ((juce::int64) last["bytes"]) + "   /   " + (n > 0 ? soundtext::count (n, "son", "sons") : T ("réglages seuls")), { x2, y + 105.0f, w2, 22.0f }, Theme::type (14.0f), Theme::sub);
            pill (g, there ? T ("Archive vérifiée") : T ("Fichier déplacé ou supprimé"), { x2, y + 143.0f, w2, 24.0f }, there ? Theme::green : Theme::orange);
        }
        else
        {
            Theme::label (g, T ("Aucune pour l'instant"), { x2, y + 72.0f, w2, 28.0f }, Theme::type (20.0f, 600), Theme::sub);
            Theme::label (g, T ("Deux minutes suffisent."), { x2, y + 105.0f, w2, 22.0f }, Theme::type (14.0f), Theme::dim);
        }
        paintLower (g);
    }

private:
    void paintLower (juce::Graphics& g)
    {
        const auto b = cardB.toFloat();
        const float x = b.getX() + 24.0f, w = b.getWidth() - 48.0f, y = b.getY();
        if (work != nullptr)
        {
            card (g, cardB, icons::Ui::history, T ("Aperçu de la restauration"));
            Theme::label (g, opened.getFileNameWithoutExtension(), { x, y + 62.0f, w, 24.0f }, Theme::type (16.0f, 600), Theme::text);
            Theme::label (g, T ("Vérification de la sauvegarde…"), { x, y + 90.0f, w, 22.0f }, Theme::type (14.0f), Theme::sub);
            progressBar (g, { x, y + 128.0f, w, 5.0f }, work->progress);
            return;
        }
        if (preview != nullptr)
        {
            const auto& a = preview->archive;
            card (g, cardB, icons::Ui::history, T ("Aperçu de la restauration"));
            if (a.error.isNotEmpty())
            {
                Theme::label (g, opened.getFileName(), { x, y + 62.0f, w, 24.0f }, Theme::type (16.0f, 600), Theme::text);
                icons::draw (g, icons::Ui::warning, { x, y + 101.0f, 18.0f, 18.0f }, Theme::orange);
                Theme::paragraph (g, a.error, juce::Rectangle<float> (x + 30.0f, y + 90.0f, w - 30.0f, 40.0f), Theme::type (14.0f), Theme::text, juce::Justification::centredLeft, 2, 1.0f);
                return;
            }
            const int n = (int) preview->conflicts.size();
            pill (g, n == 0 ? T ("Aucun conflit") : soundtext::count (n, "conflit à résoudre", "conflits à résoudre"), { x, y + 69.0f, w - 30.0f, 24.0f }, n == 0 ? Theme::green : Theme::orange, true);
            Theme::label (g, T ("Sauvegarde du ") + day (a.date), { x, y + 62.0f, w - 200.0f, 24.0f }, Theme::type (16.0f, 600), Theme::text);
            Theme::label (g, inventory (a.count), { x, y + 90.0f, w - 200.0f, 22.0f }, Theme::type (14.0f), Theme::sub);
            Theme::rule (g, x, x + w, y + 128.0f);
            icons::draw (g, icons::Ui::info, { x + 3.0f, y + 157.0f - 9.0f, 18.0f, 18.0f }, Theme::accentText);
            Theme::label (g, T ("VoixLab créera une copie de sécurité avant toute modification."), { x + 34.0f, y + 146.0f, w - 34.0f, 22.0f }, Theme::type (14.0f), Theme::sub);
            juce::StringArray more;
            if (! a.full) more.add (T ("Réglages seuls : les fichiers des sons n'y sont pas."));
            if (! preview->absent.isEmpty()) more.add (preview->absent.joinIntoString (", ") + (preview->absent.size() > 1 ? T (" : appareils pas branchés ici.") : T (" : appareil pas branché ici.")));
            if (! more.isEmpty()) Theme::label (g, more.joinIntoString ("  "), { x + 34.0f, y + 171.0f, w - 34.0f, 22.0f }, Theme::type (14.0f), preview->absent.isEmpty() ? Theme::sub : Theme::orange);
            Theme::label (g, T ("Aucune donnée remplacée"), { x, y + 227.0f, 300.0f, 22.0f }, Theme::type (14.0f, 600), Theme::sub);
            return;
        }
        card (g, cardB, icons::Ui::history, T ("Tes sauvegardes"));
        if (files.empty())
        {
            Theme::label (g, T ("Le dossier est vide."), { x, y + 78.0f, w, 24.0f }, Theme::type (15.0f, 600), Theme::text);
            Theme::label (g, T ("Une sauvegarde reçue d'un autre PC ? Glisse-la sur la fenêtre, ou clique sur « Restaurer une sauvegarde »."), { x, y + 104.0f, w, 22.0f }, Theme::type (14.0f), Theme::sub);
        }
        if (undo.isVisible()) Theme::label (g, T ("Dernière restauration : ") + moment (journal.date), { x + 200.0f, y + 22.0f, w - 200.0f - 216.0f, 22.0f }, Theme::type (13.0f), Theme::sub, juce::Justification::centredRight);
    }

    struct Row : juce::Button
    {
        Row (BackupSection& s, const backup::Brief& b) : juce::Button (b.file.getFileNameWithoutExtension()), owner (s), brief (b)
        {
            setTitle (b.file.getFileNameWithoutExtension());
            setTooltip (b.file.getFileName());
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setMouseClickGrabsKeyboardFocus (false);
            setHasFocusOutline (true);
            onClick = [this] { owner.openFile (brief.file); };
        }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat();
            if (over) { g.setColour (Theme::panel2); g.fillRoundedRectangle (r, 9.0f); }
            icons::draw (g, brief.automatic ? icons::Ui::lock : icons::Ui::archive, { 14.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f }, over ? Theme::accentText : Theme::sub);
            const auto what = brief.automatic ? brief.file.getFileNameWithoutExtension().upToFirstOccurrenceOf (" 20", false, false).upToFirstOccurrenceOf (" (", false, false) + T (" (copie de sécurité)")
                                              : brief.full ? T ("Complète, avec les sons") : T ("Réglages seuls");
            Theme::label (g, moment (brief.date), { 48.0f, 0.0f, 230.0f, r.getHeight() }, Theme::type (14.0f, 600), Theme::text);
            Theme::label (g, what, { 288.0f, 0.0f, r.getWidth() - 288.0f - 120.0f, r.getHeight() }, Theme::type (13.0f), Theme::sub);
            Theme::label (g, soundtext::size (brief.size), { r.getWidth() - 150.0f, 0.0f, 100.0f, r.getHeight() }, Theme::type (13.0f), Theme::sub, juce::Justification::centredRight);
            icons::draw (g, icons::Ui::chevronRight, { r.getWidth() - 34.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }, Theme::dim);
        }
        BackupSection& owner;
        const backup::Brief brief;
    };

    void fill()
    {
        rows.clear();
        for (auto& f : files) holder.addAndMakeVisible (rows.add (new Row (*this, f)));
        fit();
    }

    static constexpr int kListTop = 66, kRow = 44;
    bool isOpen() const { return work != nullptr || preview != nullptr; }
    int lowerHeight() const { return juce::jmax (294, isOpen() ? 0 : kListTop + (int) rows.size() * kRow + 12); }
    int splitX() const { return cardA.getRight() - juce::jmin (336, cardA.getWidth() * 36 / 100); }
    /** La hauteur suit la liste : c'est la page entière qui défile. */
    void fit()
    {
        if (auto* page = findParentComponentOfClass<SettingsPage>()) page->resized();
        resized();
        repaint();
    }

    void drop()
    {
        if (work != nullptr) work->cancelled = true;
        work = nullptr;
        preview = nullptr;
        update();
    }

    void update()
    {
        const bool open = isOpen(), refused = preview != nullptr && preview->archive.error.isNotEmpty();
        holder.setVisible (! open);
        cancel.setVisible (open && ! refused);
        examine.setVisible (preview != nullptr);
        examine.setText (refused ? T ("Fermer") : preview != nullptr && preview->conflicts.empty() ? T ("Restaurer…") : T ("Examiner les conflits"));
        examine.setIcon (refused ? icons::Ui::none : icons::Ui::chevronRight);
        undo.setVisible (! open && journal.valid && journal.finished && ! journal.undone && journal.error.isEmpty() && journal.safety.existsAsFile());
        fit();
    }

    void pick()
    {
        chooser = std::make_unique<juce::FileChooser> (T ("Choisis une sauvegarde"), backup::folder(), juce::String ("*") + backup::extension + ";*.settings");
        juce::Component::SafePointer<BackupSection> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc) { if (safe != nullptr && fc.getResult() != juce::File()) safe->openFile (fc.getResult()); });
    }

    juce::Rectangle<int> cardA, cardB;
    FlatButton create { T ("Créer une sauvegarde"), icons::Ui::archive, Look::primary }, restore { T ("Restaurer une sauvegarde"), icons::Ui::download }, folder { T ("Ouvrir le dossier"), icons::Ui::folder };
    FlatButton cancel { T ("Annuler") }, examine { {}, icons::Ui::chevronRight, Look::primary }, undo { T ("Revenir en arrière"), icons::Ui::reset };
    juce::var last;
    backup::Journal journal;
    std::vector<backup::Brief> files;
    juce::OwnedArray<Row> rows;
    juce::Component holder;
    juce::File opened;
    std::shared_ptr<backup::Work> work;
    std::shared_ptr<backup::Merge> preview;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

std::unique_ptr<SettingsSection> makeBackupSection (AppContext& c) { return std::make_unique<BackupSection> (c); }

bool showRestoreReport (AppContext& ctx)
{
    const auto home = ctx.settings.getFolder();
    auto j = backup::readJournal (home);
    for (auto& d : ctx.library.getFolder().getParentDirectory().findChildFiles (juce::File::findDirectories, false, ".restauration-*")) if (! j.valid || j.finished) d.deleteRecursively();
    if (! j.valid || j.seen) return false;
    j.seen = true;
    if (! j.finished)                                           // coupure de courant ou plantage au milieu
    {
        auto* c = &ctx;
        const auto keep = [j, home]() mutable { j.finished = true; backup::writeJournal (home, j); };
        AskDialog::ask (T ("Restauration interrompue"), T ("VoixLab s'est arrêté pendant la restauration de « ") + j.name + T (" ». Une copie de sécurité de tout ce qui existait avant est prête."),
                        { { T ("Revenir à l'état d'avant"), Look::primary, [c, j] { undoRestore (*c, j); } }, { T ("Garder l'état actuel"), Look::normal, keep } }, icons::Ui::warning);
        return true;
    }
    backup::writeJournal (home, j);
    Dialog::show (std::make_unique<ReportDialog> (ctx, j));
    return true;
}
