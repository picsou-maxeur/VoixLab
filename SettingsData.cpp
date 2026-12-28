// Réglages > Profils.
#include "SettingsPage.h"
#include "Shell.h"
#include "../Actions.h"
#include "../SystemIntegration.h"

using namespace settingsui;
using Look = FlatButton::Look;

namespace
{
/** Champ qui ouvre un menu au lieu d'une simple liste. */
struct MenuBox : juce::ComboBox
{
    MenuBox() { ListComboBox::reachWithKeyboard (*this); }
    std::function<void()> open;
    void showPopup() override { hidePopup(); if (open) open(); }
};

const char* const kIconNames[] = { "Jeu", "Appel", "Studio", "Musique", "Stream", "Favori" };

/** Nom et pictogramme d'un profil. */
class ProfileDialog : public Dialog
{
public:
    ProfileDialog (const juce::String& title, const juce::String& name, int icon, const juce::String& ok, std::function<void (juce::String, int)> done)
        : Dialog (title, 500, 330, icons::Ui::game), onDone (std::move (done)), chosen (icon)
    {
        editor.setTitle (T ("Nom du profil"));
        editor.setFont (Theme::type (15.0f));
        editor.setIndents (12, 0);
        editor.setJustification (juce::Justification::centredLeft);
        editor.setInputRestrictions (36);
        editor.setText (name, false);
        editor.setTextToShowWhenEmpty (T ("Nom du jeu, de l'appli…"), Theme::dim);
        editor.setSelectAllWhenFocused (true);
        editor.onReturnKey = [this] { confirm(); };
        editor.onEscapeKey = [this] { close(); };
        editor.onTextChange = [this] { okButton->setEnabled (editor.getText().trim().isNotEmpty()); };
        addAndMakeVisible (editor);
        for (int i = 0; i < (int) std::size (kIconNames); ++i)
        {
            auto* b = choices.add (new Choice (i));
            b->onClick = [this, i] { chosen = i; for (auto* c : choices) { c->on = c->index == chosen; c->repaint(); } };
            b->on = i == chosen;
            addAndMakeVisible (b);
        }
        okButton = &addFooterButton (ok, Look::primary, [this] { confirm(); }, icons::Ui::check);
        addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
        okButton->setEnabled (name.trim().isNotEmpty());
    }
    static void show (const juce::String& title, const juce::String& name, int icon, const juce::String& ok, std::function<void (juce::String, int)> done)
    {
        auto& d = static_cast<ProfileDialog&> (Dialog::show (std::make_unique<ProfileDialog> (title, name, icon, ok, std::move (done))));
        if (d.editor.isShowing()) d.editor.grabKeyboardFocus();
    }
protected:
    void layout (juce::Rectangle<int> r) override
    {
        r.removeFromTop (18);
        editor.setBounds (r.removeFromTop (42));
        r.removeFromTop (18);
        const int w = (r.getWidth() - 5 * 8) / 6;
        for (auto* b : choices) { b->setBounds (r.getX() + b->index * (w + 8), r.getY(), w, 66); }
    }
private:
    struct Choice : juce::Button
    {
        explicit Choice (int i) : juce::Button (T (kIconNames[i])), index (i) { setTitle (T (kIconNames[i])); setMouseCursor (juce::MouseCursor::PointingHandCursor); setMouseClickGrabsKeyboardFocus (false); setHasFocusOutline (true); }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat();
            Theme::card (g, r, 9.0f, on ? Theme::selected : over ? Theme::panel3 : Theme::panel2, on ? Theme::selectedEdge : Theme::border);
            Profile p;
            p.icon = index;
            Theme::glyph (g, profileGlyph (p), { r.getCentreX() - 11.0f, 13.0f, 22.0f, 22.0f }, on ? Theme::accentText : Theme::sub);
            Theme::label (g, T (kIconNames[index]), { 2.0f, 40.0f, r.getWidth() - 4.0f, 18.0f }, Theme::type (12.0f, on ? 600 : 400), on ? juce::Colours::white : Theme::sub, juce::Justification::centred);
        }
        const int index;
        bool on = false;
    };
    void confirm()
    {
        const auto name = editor.getText().trim();
        if (name.isEmpty()) return;
        const auto fn = onDone;
        const int icon = chosen;
        close();
        if (fn) fn (name, icon);
    }
    std::function<void (juce::String, int)> onDone;
    juce::TextEditor editor;
    juce::OwnedArray<Choice> choices;
    int chosen;
    FlatButton* okButton = nullptr;
};

//==============================================================================
/** Réglages > Profils. */
class ProfilesSection : public SettingsSection
{
public:
    explicit ProfilesSection (AppContext& c) : SettingsSection (c, T ("Profils")), profiles (c.profiles),
        automatic (T ("Changer de profil automatiquement"), T ("Déclencher au premier plan, sur cet ordinateur uniquement."), [this] (bool on) { profiles.setAutomatic (shown, on); })
    {
        shown = profiles.getActive().uid;
        create.setFontSize (13.0f);
        create.onClick = [this]
        {
            ProfileDialog::show (T ("Créer un profil"), {}, 0, T ("Créer"), [this, sp = juce::Component::SafePointer<ProfilesSection> (this)] (juce::String name, int icon)
            {
                if (sp == nullptr) return;
                shown = profiles.create (name, icon);
                refresh();
                ctx.notify (T ("Profil créé avec tes réglages en cours."), false);
            });
        };
        tools = { &create };
        rowsView.setViewedComponent (&rowsHolder, false);
        rowsView.setScrollBarsShown (true, false);
        addAndMakeVisible (rowsView);
        for (auto* b : { &duplicate, &activate, &keepChanges, &file }) b->setFontSize (13.0f);
        duplicate.onClick = [this] { shown = profiles.duplicate (shown); refresh(); };
        activate.onClick = [this] { ctx.run (actions::profile + shown); refresh(); };
        keepChanges.setHelp (T ("Enregistrer tes changements dans ce profil"));
        keepChanges.onClick = [this] { profiles.saveChanges(); refresh(); ctx.notify (T ("Profil mis à jour."), false); };
        dropChanges.setHelp (T ("Annuler les changements"));
        dropChanges.onClick = [this] { profiles.revertChanges(); refresh(); ctx.notify (T ("Changements annulés."), false); };
        apps.getProperties().set ("glyph", (int) voixlab_art::Id::iScreen);
        apps.setTitle (T ("Appli qui déclenche ce profil"));
        apps.open = [this] { showApps(); };
        file.onClick = [this] { chooseFile(); };
        leave.addItem (T ("Rétablir le profil précédent"), 1);
        leave.addItem (T ("Garder ce profil"), 2);
        leave.addItem (T ("Revenir à « Par défaut »"), 3);
        leave.setTitle (T ("Au retour sur le bureau"));
        leave.onChange = [this] { profiles.setOnLeave (shown, leave.getSelectedId() - 1); };
        static const std::pair<int, const char*> parts[] = { { Profile::voice, "Voix et effets" }, { Profile::mix, "Mixage audio" }, { Profile::sounds, "Favoris et listes" }, { Profile::mini, "Mini-fenêtre" }, { Profile::look, "Apparence" }, { Profile::keys, "Touches de jeu" } };
        static const char* const help[] = { "Voix choisie et ses curseurs, deuxième effet, effet actif ou non", "Volume des sons et du casque, atténuation, réduction de bruit", "Sons favoris, dossier ouvert et playlist choisie", "Affichée ou non, vue, place, opacité", "Couleur, densité, animations, sons de confirmation", "Tous tes raccourcis, sauf ceux qui coupent le micro ou les sons" };
        for (auto& [bit, name] : parts)
        {
            auto* t = ticks.add (new Tick (T (name)));
            t->setTooltip (T (help[ticks.size() - 1]));
            t->onClick = [this, t, bit = bit] { profiles.setPart (shown, bit, t->getToggleState()); };
            bits.push_back (bit);
            addAndMakeVisible (t);
        }
        for (auto* w : std::initializer_list<juce::Component*> { &duplicate, &activate, &keepChanges, &dropChanges, &automatic, &apps, &file, &leave }) addAndMakeVisible (w);
        refresh();
    }

    void refresh() override
    {
        if (profiles.find (shown) == nullptr) shown = profiles.getActive().uid;
        const auto& p = *profiles.find (shown);
        const bool common = Profiles::isCommon (p), active = shown == profiles.getActive().uid;
        const int n = (int) profiles.getAll().size();
        while (rows.size() < n) rowsHolder.addAndMakeVisible (rows.add (new Row (*this)));
        while (rows.size() > n) rows.removeLast();
        for (int i = 0; i < n; ++i) rows[i]->show (profiles.getAll()[(size_t) i]);
        modified = active && ! common && profiles.isModified();
        activate.setVisible (! active);
        keepChanges.setVisible (modified);
        dropChanges.setVisible (modified);
        for (auto* w : std::initializer_list<juce::Component*> { &automatic, &apps, &file, &leave }) w->setVisible (! common);
        automatic.set (p.automatic);
        automatic.setNote (p.automatic && p.apps.isEmpty() ? T ("Choisis l'appli qui le déclenche.") : ! profiles.isAutomaticOn() ? T ("En pause pour tous les profils : réactive-le dans le menu du profil, en haut.") : T ("Déclencher au premier plan, sur cet ordinateur uniquement."));
        apps.setText (p.apps.isEmpty() ? T ("Choisir une appli ouverte…") : p.apps.size() == 1 ? p.apps[0] : p.apps[0] + T (" et ") + juce::String (p.apps.size() - 1) + (p.apps.size() > 2 ? T (" autres") : T (" autre")), juce::dontSendNotification);
        apps.setTooltip (p.apps.joinIntoString (", "));
        leave.setSelectedId (p.onLeave + 1, juce::dontSendNotification);
        for (int i = 0; i < ticks.size(); ++i) { ticks[i]->setToggleState (p.has (bits[(size_t) i]), juce::dontSendNotification); ticks[i]->setVisible (! common); }
        seen = state();
        resized();
        repaint();
    }
    void sync() override { if (++tick % 15 == 0 && state() != seen) refresh(); }

    int idealHeight (int w) const override { return w < 760 ? 330 + 16 + 514 : 514; }

    void resized() override
    {
        auto r = getLocalBounds();
        const bool narrow = r.getWidth() < 760;
        cardA = narrow ? r.removeFromTop (330) : r.removeFromLeft (juce::roundToInt ((float) r.getWidth() * 0.315f)).withHeight (514);
        if (narrow) r.removeFromTop (16); else r.removeFromLeft (18);
        cardB = r.withHeight (514);
        duplicate.setBounds (cardA.getX() + 20, cardA.getBottom() - 62, cardA.getWidth() - 40, 39);
        rowsView.setBounds (cardA.getX() + 14, cardA.getY() + 63, cardA.getWidth() - 20, duplicate.getY() - 12 - cardA.getY() - 63);
        rowsHolder.setSize (cardA.getWidth() - 28, rows.size() * 78 - 8);
        for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * 78, rowsHolder.getWidth(), 70);

        const int x = cardB.getX() + 24, w = cardB.getWidth() - 48, y = cardB.getY();
        activate.setBounds (x + w - 110, y + 14, 110, 36);
        keepChanges.setBounds (x + w - 60 - 12 - 134, y + 14, 134, 36);
        dropChanges.setBounds (keepChanges.getX() - 44, y + 14, 38, 36);
        automatic.setBounds (x, y + 69, w, OptionRow::height);
        file.setBounds (x + w - 176, y + 142, 176, 40);
        apps.setBounds (x, y + 142, w - 176 - 12, 40);
        const int lw = juce::jmin (339, w - 190);
        leave.setBounds (x + w - lw, y + 204, lw, 40);
        for (int i = 0; i < ticks.size(); ++i) ticks[i]->setBounds (x + (i % 3) * (w / 3 + 2), y + 324 + (i / 3) * 40, w / 3 - 6, 32);
    }

    void paint (juce::Graphics& g) override
    {
        card (g, cardA, icons::Ui::game, T ("Mes profils"));
        const auto& p = profiles.find (shown) != nullptr ? *profiles.find (shown) : profiles.getActive();
        const bool common = Profiles::isCommon (p), active = p.uid == profiles.getActive().uid;
        card (g, cardB, icons::Ui::none, {});
        const float x = (float) cardB.getX() + 24.0f, w = (float) cardB.getWidth() - 48.0f, y = (float) cardB.getY();
        Theme::glyph (g, profileGlyph (p), { x - 1.0f, y + 22.0f, 18.0f, 18.0f }, Theme::accentText);
        const float room = (activate.isVisible() ? (float) activate.getX() : modified ? (float) dropChanges.getX() : x + w - 70.0f) - x - 40.0f;
        Theme::label (g, p.name, { x + 29.0f, y + 18.0f, room, 26.0f }, Theme::type (18.0f, 600), juce::Colours::white);
        if (active) pill (g, T ("Actif"), { x + w - 90.0f, y + 19.0f, 72.0f, 24.0f }, Theme::green, true);
        if (common)
        {
            const char* const lines[] = { "Tes choix habituels. Ils s'enregistrent tout seuls, comme avant.",
                                          "Un profil en plus sert à changer d'un coup : sa voix, ses volumes, ses sons favoris.",
                                          "Il peut s'activer tout seul quand un jeu ou une appli passe devant, puis te rendre tes réglages.",
                                          "Ce qu'un profil ne règle pas reste comme ici." };
            float ly = y + 74.0f;
            for (auto* l : lines)
            {
                g.setColour (Theme::accentText);
                g.fillEllipse (x + 3.0f, ly + 9.0f, 5.0f, 5.0f);
                Theme::paragraph (g, T (l), juce::Rectangle<float> (x + 22.0f, ly, w - 22.0f, 44.0f), Theme::type (14.0f), Theme::sub, juce::Justification::topLeft, 2, 1.0f);
                ly += Theme::widthOf (Theme::type (14.0f), T (l)) > w - 24.0f ? 52.0f : 34.0f;
            }
        }
        else
        {
            Theme::label (g, T ("Au retour sur le bureau"), { x, y + 213.0f, 190.0f, 22.0f }, Theme::type (14.0f, 600), Theme::text);
            Theme::rule (g, x, x + w, y + 267.0f);
            Theme::label (g, T ("Réglages associés"), { x, y + 289.0f, w, 24.0f }, Theme::type (16.0f, 600), Theme::text);
        }
        const auto note = juce::Rectangle<float> (x, y + 424.0f, w, 66.0f);
        g.setColour (juce::Colour (0xff1d2333));
        g.fillRoundedRectangle (note, 9.0f);
        icons::draw (g, icons::Ui::lock, { note.getX() + 16.0f, note.getY() + 23.0f, 19.0f, 19.0f }, Theme::accentText);
        Theme::label (g, T ("Un changement de profil ne réactive jamais ton micro."), { note.getX() + 51.0f, note.getY() + 13.0f, note.getWidth() - 60.0f, 22.0f }, Theme::type (14.0f, 600), Theme::text);
        Theme::label (g, T ("Les commandes de coupure restent communes à tous les profils."), { note.getX() + 51.0f, note.getY() + 35.0f, note.getWidth() - 60.0f, 22.0f }, Theme::type (13.0f), Theme::sub);
    }

private:
    struct Row : juce::Button
    {
        explicit Row (ProfilesSection& o) : juce::Button ("profil"), owner (o)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setMouseClickGrabsKeyboardFocus (false);
            setHasFocusOutline (true);
            onClick = [this] { owner.shown = uid; owner.refresh(); };
            dots.setHelp (T ("Actions du profil"));
            dots.onClick = [this] { owner.showMenu (uid, dots); };
            addAndMakeVisible (dots);
        }
        void show (const Profile& p)
        {
            uid = p.uid;
            name = p.name;
            glyph = profileGlyph (p);
            active = uid == owner.profiles.getActive().uid;
            chosen = uid == owner.shown;
            detail = active ? T ("Actif") : Profiles::isCommon (p) ? T ("Tes choix habituels") : p.automatic && ! p.apps.isEmpty() ? T ("Automatique · ") + p.apps[0] : T ("Manuel");
            setTitle (name + ", " + detail);
            repaint();
        }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (! active) owner.ctx.run (actions::profile + uid); }
        void resized() override { dots.setBounds (getWidth() - 46, 18, 34, 34); }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat();
            if (chosen) Theme::card (g, r, 9.0f, Theme::selected, Theme::selectedEdge);
            else if (over) { g.setColour (Theme::panel2); g.fillRoundedRectangle (r, 9.0f); }
            Theme::glyph (g, glyph, { 19.0f, 25.0f, 20.0f, 20.0f }, chosen ? Theme::accentText : Theme::sub);
            Theme::label (g, name, { 57.0f, 14.0f, r.getWidth() - 108.0f, 22.0f }, Theme::type (16.0f, 600), juce::Colours::white);
            Theme::label (g, detail, { 57.0f, 37.0f, r.getWidth() - 108.0f, 20.0f }, Theme::type (13.0f), active ? Theme::accentText : Theme::dim);
        }
        ProfilesSection& owner;
        juce::String uid, name, detail;
        voixlab_art::Id glyph = voixlab_art::Id::iGame;
        bool active = false, chosen = false;
        FlatButton dots { {}, icons::Ui::more, Look::ghost };
    };

    void showMenu (const juce::String& uid, juce::Component& near)
    {
        const auto* p = profiles.find (uid);
        if (p == nullptr) return;
        const bool common = Profiles::isCommon (*p), active = uid == profiles.getActive().uid;
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        m.addItem (1, T ("Activer"), ! active);
        m.addItem (2, T ("Renommer, changer d'icône…"), ! common);
        m.addItem (3, T ("Dupliquer"));
        m.addItem (4, T ("Attribuer une touche…"));
        m.addSeparator();
        m.addItem (5, T ("Supprimer"), ! common);
        uisound::play (UiSound::popup);
        juce::Component::SafePointer<ProfilesSection> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&near), [safe, uid] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& ps = safe->profiles;
            const auto* q = ps.find (uid);
            if (q == nullptr) return;
            if (r == 1) safe->ctx.run (actions::profile + uid);
            else if (r == 2) ProfileDialog::show (T ("Modifier le profil"), q->name, q->icon, T ("Enregistrer"), [safe, uid] (juce::String n, int icon) { if (safe != nullptr) { safe->profiles.rename (uid, n, icon); safe->refresh(); } });
            else if (r == 3) safe->shown = ps.duplicate (uid);
            else if (r == 4) KeyDialog::open (safe->ctx.hotkeys, actions::profile + uid, [safe] { if (safe != nullptr) safe->ctx.saveHotkeys(); });
            else if (r == 5)
            {
                const auto gone = ps.remove (uid);
                const auto key = safe->ctx.hotkeys.getBinding (actions::profile + uid);
                safe->ctx.hotkeys.clearBinding (actions::profile + uid);
                safe->ctx.saveHotkeys();
                safe->ctx.offer (T ("Profil « ") + gone.first.name + T (" » supprimé."), T ("Annuler"), [safe, gone, key]
                {
                    if (safe == nullptr) return;
                    safe->profiles.restore (gone.first, gone.second);
                    if (key.isValid()) { safe->ctx.hotkeys.setBinding (actions::profile + gone.first.uid, key); safe->ctx.saveHotkeys(); }
                    safe->shown = gone.first.uid;
                    safe->refresh();
                });
            }
            safe->refresh();
        });
    }

    void showApps()
    {
        const auto* p = profiles.find (shown);
        if (p == nullptr) return;
        const auto mine = p->apps;
        auto others = sysint::openApps();
        for (auto& a : mine) others.removeString (a);
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        if (! mine.isEmpty())
        {
            m.addSectionHeader (T ("Déclenchent ce profil (clique pour retirer)"));
            for (int i = 0; i < mine.size(); ++i) m.addItem (1 + i, mine[i], true, true);
        }
        m.addSectionHeader (T ("Ouvertes en ce moment"));
        for (int i = 0; i < others.size(); ++i) m.addItem (1000 + i, others[i]);
        if (others.isEmpty()) m.addItem (-1, T ("Lance ton jeu, puis reviens ici"), false);
        uisound::play (UiSound::popup);
        juce::Component::SafePointer<ProfilesSection> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&apps).withMinimumWidth (apps.getWidth()), [safe, mine, others] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r >= 1000) safe->add (others[r - 1000]);
            else { safe->profiles.removeApp (safe->shown, mine[r - 1]); safe->refresh(); }
        });
    }

    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> (T ("Choisis le programme du jeu"), juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory), "*.exe");
        juce::Component::SafePointer<ProfilesSection> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe != nullptr && fc.getResult() != juce::File()) safe->add (fc.getResult().getFileName());
        });
    }

    void add (const juce::String& program)
    {
        const auto* p = profiles.find (shown);
        const bool first = p != nullptr && p->apps.isEmpty();
        const auto had = profiles.addApp (shown, program);
        if (first) profiles.setAutomatic (shown, true);
        refresh();
        if (had.isNotEmpty()) ctx.notify (program + T (" ne déclenche plus « ") + had + T (" »."), false);
    }

    juce::String state() const
    {
        juce::String t = profiles.getActive().uid + shown + (profiles.isModified() ? "*" : "") + (profiles.isAutomaticOn() ? "a" : "") + (profiles.isLocked() ? "l" : "");
        for (auto& p : profiles.getAll()) t << "|" << p.uid << p.name << p.icon << (int) p.automatic << p.apps.joinIntoString (",") << p.onLeave << p.parts;
        return t;
    }

    Profiles& profiles;
    juce::String shown, seen;
    juce::Rectangle<int> cardA, cardB;
    FlatButton create { T ("Créer un profil"), icons::Ui::plus, Look::primary };
    juce::Component rowsHolder;
    juce::Viewport rowsView;
    juce::OwnedArray<Row> rows;
    FlatButton duplicate { T ("Dupliquer le profil"), icons::Ui::copy }, activate { T ("Activer"), icons::Ui::check, Look::chosen };
    FlatButton keepChanges { T ("Enregistrer"), icons::Ui::save, Look::chosen }, dropChanges { {}, icons::Ui::reset, Look::ghost };
    OptionRow automatic;
    MenuBox apps;
    FlatButton file { T ("Choisir un fichier"), icons::Ui::folder };
    ListComboBox leave;
    juce::OwnedArray<Tick> ticks;
    std::vector<int> bits;
    std::unique_ptr<juce::FileChooser> chooser;
    bool modified = false;
    int tick = 0;
};
} // namespace

std::unique_ptr<SettingsSection> makeProfilesSection (AppContext& c) { return std::make_unique<ProfilesSection> (c); }
