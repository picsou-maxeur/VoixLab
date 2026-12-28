#include "HotkeysPage.h"
#include "../Actions.h"

namespace
{
struct KeyDef { const char* label; int vk; float x, y, w, h; };
constexpr float kBoardW = 1232.0f, kBoardH = 278.0f;

/** Clavier AZERTY français, pavé numérique et souris, dans un panneau de 1232 × 278. */
const std::vector<KeyDef>& layoutOfKeys()
{
    static const std::vector<KeyDef> keys = []
    {
        std::vector<KeyDef> k;
        const float h = 32.0f, w = 42.0f, y[] = { 26.0f, 68.0f, 105.0f, 142.0f, 179.0f, 216.0f };
        auto put = [&] (const char* label, int vk, float x, int row, float width = 42.0f, float height = 32.0f) { k.push_back ({ label, vk, x, y[row], width, height }); };
        auto run = [&] (std::initializer_list<const char*> labels, std::initializer_list<int> codes, float x, int row, float pitch = 47.0f, float width = 42.0f)
        {
            auto c = codes.begin();
            for (auto* l : labels) { k.push_back ({ l, *c++, x, y[row], width, h }); x += pitch; }
        };
        put ("Échap", 0x1B, 29, 0, 45);
        run ({ "F1", "F2", "F3", "F4" }, { 0x70, 0x71, 0x72, 0x73 }, 104, 0, 48);
        run ({ "F5", "F6", "F7", "F8" }, { 0x74, 0x75, 0x76, 0x77 }, 320, 0, 48);
        run ({ "F9", "F10", "F11", "F12" }, { 0x78, 0x79, 0x7A, 0x7B }, 536, 0, 48);

        run ({ "²", "&", "é", "\"", "'", "(", "-", "è", "_", "ç", "à", ")", "=" },
             { 0xDE, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x30, 0xDB, 0xBB }, 29, 1);
        put ("Retour", 0x08, 640, 1, 84.3f);
        put ("Tab", 0x09, 29, 2, 65.5f);
        run ({ "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "^", "$" }, { 'A', 'Z', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', 0xDD, 0xBA }, 99.5f, 2);
        put ("Entrée", 0x0D, 663.5f, 2, 60.8f);
        put ("Verr. Maj", 0x14, 29, 3, 84.3f);
        run ({ "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "ù" }, { 'Q', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', 'M', 0xC0 }, 118.3f, 3);
        put ("*", 0xDC, 635.3f, 3, 89);
        put ("Maj", 0xA0, 29, 4, 67.9f);
        run ({ "<", "W", "X", "C", "V", "B", "N", ",", ";", ":", "!" }, { 0xE2, 'W', 'X', 'C', 'V', 'B', 'N', 0xBC, 0xBE, 0xBF, 0xDF }, 101.8f, 4);
        put ("Maj", 0xA1, 618.8f, 4, 105.5f);
        put ("Ctrl", 0xA2, 29, 5, 60.8f);       put ("Win", 0x5B, 94.8f, 5, 51.4f);    put ("Alt", 0xA4, 151.2f, 5, 56.1f);
        put ("Espace", 0x20, 212.3f, 5, 262.9f); put ("Alt Gr", 0xA5, 480.2f, 5, 65.5f); put ("Win", 0x5C, 550.7f, 5, 51.4f);
        put ("Menu", 0x5D, 607.1f, 5, 51.4f);   put ("Ctrl", 0xA3, 663.5f, 5, 60.8f);

        run ({ "Impr", "Défil", "Pause" }, { 0x2C, 0x91, 0x13 }, 754, 0, 49, 44);
        run ({ "Inser", "Début", "PgPr" }, { 0x2D, 0x24, 0x21 }, 754, 1, 49, 44);
        run ({ "Suppr", "Fin", "PgSv" }, { 0x2E, 0x23, 0x22 }, 754, 2, 49, 44);
        put ("↑", 0x26, 803, 4, 44);
        run ({ "←", "↓", "→" }, { 0x25, 0x28, 0x27 }, 754, 5, 49, 44);

        run ({ "Verr", "/", "×", "−" }, { 0x90, 0x6F, 0x6A, 0x6D }, 922, 1);
        run ({ "7", "8", "9" }, { 0x67, 0x68, 0x69 }, 922, 2);
        run ({ "4", "5", "6" }, { 0x64, 0x65, 0x66 }, 922, 3);
        run ({ "1", "2", "3" }, { 0x61, 0x62, 0x63 }, 922, 4);
        put ("+", 0x6B, 1063, 2, w, 69);        put ("Entr.", 0x0D, 1063, 4, w, 69);
        put ("0", 0x60, 922, 5, 89);            put (",", 0x6E, 1016, 5);

        put ("Milieu", 0x04, 1124, 1, 80);      put ("Souris 4", 0x05, 1124, 2, 80);   put ("Souris 5", 0x06, 1124, 3, 80);
        return k;
    }();
    return keys;
}
} // namespace

juce::Colour HotkeysPage::colourFor (const juce::String& a)
{
    if (a.startsWith ("sb.play.") || a.startsWith ("list.") || a == actions::random) return Theme::accentText;
    if (a.startsWith ("fx.select.") || PresetManager::isPresetAction (a)) return Theme::aqua;
    if (a == actions::stopAll) return Theme::orange;
    if (HotkeyManager::isSafetyAction (a)) return Theme::rose;
    return Theme::cyan;
}

icons::Ui HotkeysPage::iconFor (const juce::String& a)
{
    using U = icons::Ui;
    if (a == actions::stopAll)  return U::stop;
    if (a == actions::micMute)  return U::micOff;
    if (a == actions::silence)  return U::mute;
    if (a == actions::holdMute) return U::mic;
    if (a == actions::monitor)  return U::headphones;
    if (a == actions::fxToggle || a == actions::fxHold) return U::wand;
    if (a.startsWith ("mini.")) return U::pop;
    if (a.startsWith (actions::profile)) return U::game;
    if (a.startsWith ("sb.play.")) return U::play;
    if (a == actions::listNext) return U::chevronRight;
    if (a == actions::listPrev) return U::chevronLeft;
    if (a == actions::random)   return U::shuffle;
    if (a.startsWith ("list.")) return U::list;
    return U::level;
}

//==============================================================================
/** Clavier dessiné. Survol : ce que fait la touche ; clic : filtre la liste. */
class HotkeysPage::KeyboardView : public juce::Component, public juce::TooltipClient
{
public:
    explicit KeyboardView (AppContext& c) : ctx (c) { setTitle (T ("Clavier")); }

    std::function<void (int vk)> onKey;
    int selected = 0;

    void refresh()
    {
        usage.clear();
        for (auto& [action, key] : ctx.hotkeys.getAll())
            for (int k : key.keys) usage[k].add (action);
        repaint();
    }

    float scale() const { return juce::jmin ((float) getWidth() / kBoardW, (float) getHeight() / kBoardH); }
    juce::Rectangle<float> boundsOf (const KeyDef& k) const
    {
        const float s = scale(), ox = ((float) getWidth() - kBoardW * s) * 0.5f;
        return { ox + k.x * s, k.y * s, k.w * s, k.h * s };
    }

    void paint (juce::Graphics& g) override
    {
        const float s = scale();
        const auto f = Theme::type (juce::jmax (9.5f, 12.0f * juce::jmin (1.15f, s)), 600);
        for (auto& k : layoutOfKeys())
        {
            const auto r = boundsOf (k);
            const auto it = usage.find (k.vk);
            const bool used = it != usage.end() && ! it->second.isEmpty();
            const float hov = anim::follow (*this, juce::Identifier ("k" + juce::String (k.vk)), hover == k.vk ? 1.0f : 0.0f, 90.0f);
            const juce::Colour base (0xff232834);
            const auto c = used ? colourFor (it->second[0]) : Theme::sub;
            auto fill = used ? base.interpolatedWith (c, 0.19f) : base;
            auto edge = used ? base.interpolatedWith (c, 0.78f) : juce::Colour (0xff343c4d);
            Theme::card (g, r, 5.0f * juce::jmax (0.8f, s), fill.interpolatedWith (juce::Colours::white, 0.07f * hov), edge.interpolatedWith (juce::Colours::white, 0.15f * hov));
            if (selected == k.vk)
            {
                g.setColour (Theme::focus);
                g.drawRoundedRectangle (r.expanded (1.0f), 6.0f * s, 2.0f);
            }
            Theme::paragraph (g, juce::String::fromUTF8 (k.label), r.reduced (2.0f, 0.0f), f, used ? c : juce::Colour (0xffb5bed4), juce::Justification::centred, 1, 0.75f);
            if (used && it->second.size() > 1)          // plusieurs actions sur la même touche
            {
                const auto b = juce::Rectangle<float> (r.getRight() - 9.0f, r.getY() - 5.0f, 14.0f, 14.0f);
                g.setColour (c);
                g.fillEllipse (b);
                Theme::label (g, juce::String (it->second.size()), b, Theme::type (9.5f, 700), Theme::bg, juce::Justification::centred);
            }
        }
    }

    juce::String getTooltip() override
    {
        if (hover == 0) return {};
        const auto it = usage.find (hover);
        if (it == usage.end() || it->second.isEmpty())
            return Hotkey::isModifierKey (hover) ? T ("À combiner avec une autre touche") : T ("Touche libre");
        juce::StringArray lines;
        for (auto& a : it->second) lines.add (ctx.hotkeys.getBinding (a).toDisplayString() + T (" : ") + ctx.hotkeys.describe (a));
        return lines.joinIntoString ("\n");
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (at (e.position)); }
    void mouseExit (const juce::MouseEvent&) override   { setHover (0); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (const int k = at (e.position); k != 0)
        {
            uisound::play (UiSound::click, 0.8f);
            if (onKey) onKey (k);
        }
    }

private:
    int at (juce::Point<float> p) const
    {
        for (auto& k : layoutOfKeys()) if (boundsOf (k).contains (p)) return k.vk;
        return 0;
    }
    void setHover (int k)
    {
        if (k == hover) return;
        hover = k;
        if (k != 0) uisound::play (UiSound::hover);
        setMouseCursor (k != 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    AppContext& ctx;
    std::map<int, juce::StringArray> usage;
    int hover = 0;
};

//==============================================================================
/** Une commande : pictogramme, nom, effet, touche, menu. */
class HotkeysPage::Row : public juce::Component
{
public:
    static constexpr int height = 42;
    Row (HotkeysPage& p, juce::String a) : page (p), action (std::move (a))
    {
        const auto key = page.ctx.hotkeys.getBinding (action);
        keyText = key.isValid() ? key.toDisplayString() : juce::String();
        pill.setTitle (page.ctx.hotkeys.describe (action) + (key.isValid() ? T (", touche ") + keyText : T (", attribuer une touche")));
        pill.setTooltip (key.isValid() ? T ("Changer la touche") : T ("Attribuer une touche"));
        pill.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        pill.setWantsKeyboardFocus (true);
        pill.setMouseClickGrabsKeyboardFocus (false);
        pill.setHasFocusOutline (true);
        pill.text = keyText;
        pill.onClick = [this] { page.edit (action); };
        addAndMakeVisible (pill);
        menu.setIconSize (16.0f);
        menu.setHelp (T ("Plus d'options"));
        menu.setMouseClickGrabsKeyboardFocus (false);
        menu.onClick = [this] { showMenu(); };
        addAndMakeVisible (menu);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void showMenu()
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        m.addItem (1, keyText.isEmpty() ? T ("Attribuer une touche…") : T ("Changer la touche…"));
        m.addItem (2, T ("Retirer la touche"), keyText.isNotEmpty());
        juce::Component::SafePointer<Row> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menu), [safe] (int r)
        {
            if (safe == nullptr) return;
            auto& p = safe->page;
            const auto a = safe->action;
            if (r == 1) p.edit (a);
            if (r == 2)
            {
                const auto old = p.ctx.hotkeys.getBinding (a);
                p.ctx.hotkeys.clearBinding (a);
                p.ctx.saveHotkeys();
                p.ctx.offer (T ("Touche retirée : ") + p.ctx.hotkeys.describe (a), T ("Annuler"), [&p, a, old] { p.ctx.hotkeys.setBinding (a, old); p.ctx.saveHotkeys(); });
            }
        });
    }

    void paint (juce::Graphics& g) override
    {
        const float hov = anim::follow (*this, "hov", isMouseOver (true) ? 1.0f : 0.0f, 90.0f);
        const auto r = getLocalBounds().toFloat();
        if (hov > 0.0f) { g.setColour (Theme::panel2.withAlpha (hov)); g.fillRoundedRectangle (r.reduced (6.0f, 2.0f), 8.0f); }
        icons::draw (g, iconFor (action), { 21.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }, colourFor (action));
        const auto* c = actions::find (action);
        const bool wide = getWidth() >= 860;
        const float nameW = c == nullptr ? r.getWidth() - 270.0f : wide ? 285.0f : r.getWidth() - 270.0f;
        Theme::label (g, page.ctx.hotkeys.describe (action), { 55.0f, 0.0f, nameW, r.getHeight() }, Theme::type (14.0f, 600), Theme::text);
        if (c != nullptr && wide) Theme::label (g, juce::String::fromUTF8 (c->help), { 350.0f, 0.0f, r.getWidth() - 350.0f - 190.0f, r.getHeight() }, Theme::type (14.0f), Theme::sub);
        if (getY() > 0) Theme::rule (g, 18.0f, r.getRight() - 20.0f, 0.0f);
    }

    void resized() override
    {
        menu.setBounds (getWidth() - 54, 3, 40, 36);
        pill.setBounds (getWidth() - 184, 3, 118, 36);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        if (e.mods.isPopupMenu()) showMenu();
        else if (! e.mouseWasDraggedSinceMouseDown()) page.edit (action);
    }

private:
    struct Pill : juce::Button
    {
        Pill() : juce::Button ("key") {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat();
            if (text.isNotEmpty()) drawKeyPill (g, text, r, juce::Justification::centred, 12.0f);
            else Theme::label (g, T ("Attribuer"), r, Theme::type (13.0f, 600), over ? juce::Colours::white : Theme::accentText, juce::Justification::centred);
        }
        juce::String text;
    } pill;
    HotkeysPage& page;
    juce::String action, keyText;
    FlatButton menu { {}, icons::Ui::more, FlatButton::Look::ghost };
};

//==============================================================================
/** Choisir une famille, puis l'action à associer à une touche. */
class AddActionDialog : public Dialog, private juce::ListBoxModel
{
public:
    AddActionDialog (HotkeysPage& p, int family) : Dialog (T ("Ajouter une action"), 620, 540, icons::Ui::plus), page (p)
    {
        tabs.setItems ({ T ("Général"), T ("Voix"), T ("Sons") });
        tabs.setSelected (family);
        tabs.onChange = [this] (int) { refresh(); };
        search.onTextChange = [this] { refresh(); };
        search.onReturnKey = [this] { pick (juce::jmax (0, list.getSelectedRow())); };
        list.setModel (this);
        list.setRowHeight (42);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setMouseMoveSelectsRows (true);
        list.setTitle (T ("Actions"));
        for (auto* c : std::initializer_list<juce::Component*> { &tabs, &search, &list }) addAndMakeVisible (c);
        refresh();
    }
    ~AddActionDialog() override { list.setModel (nullptr); }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        r.removeFromTop (18);
        auto top = r.removeFromTop (42);
        tabs.setBounds (top.removeFromLeft (252));
        top.removeFromLeft (12);
        search.setBounds (top);
        r.removeFromTop (12);
        list.setBounds (r.withTrimmedBottom (20).expanded (6, 0));
    }
    void paintContent (juce::Graphics& g) override
    {
        if (shown.isEmpty())
            Theme::label (g, search.isEmpty() ? T ("Rien à associer ici pour l'instant.") : T ("Aucune action ne correspond."), list.getBounds().toFloat(), Theme::type (14.0f), Theme::dim, juce::Justification::centred);
    }

private:
    void refresh()
    {
        shown.clear();
        for (auto& a : page.actionsOf ((HotkeysPage::Family) tabs.getSelected(), false))
            if (search.isEmpty() || page.ctx.hotkeys.describe (a).containsIgnoreCase (search.getText().trim())) shown.add (a);
        list.updateContent();
        list.selectRow (0);
        repaint();
    }
    int getNumRows() override { return shown.size(); }
    juce::String getNameForRow (int r) override { return page.ctx.hotkeys.describe (shown[r]); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (! juce::isPositiveAndBelow (row, shown.size())) return;
        const auto& a = shown[row];
        const auto r = juce::Rectangle<float> (0, 0, (float) w - 8.0f, (float) h);
        if (sel) Theme::card (g, r.reduced (1.0f, 2.0f), 8.0f, Theme::selected, Theme::selectedEdge);
        icons::draw (g, HotkeysPage::iconFor (a), { 14.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }, HotkeysPage::colourFor (a));
        const auto key = page.ctx.hotkeys.getBinding (a);
        const float kw = key.isValid() ? drawKeyPill (g, key.toDisplayString(), r.withTrimmedLeft (200.0f).withTrimmedRight (12.0f), juce::Justification::centredRight) : 0.0f;
        Theme::label (g, page.ctx.hotkeys.describe (a), r.withTrimmedLeft (44.0f).withTrimmedRight (kw + 24.0f), Theme::type (14.0f, 500), Theme::text);
    }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override { pick (row); }
    void returnKeyPressed (int row) override { pick (row); }
    void pick (int row) { if (juce::isPositiveAndBelow (row, shown.size())) page.edit (shown[row]); }     // remplace ce dialogue

    HotkeysPage& page;
    Segments tabs;
    SearchField search { T ("Chercher une action") };
    juce::ListBox list;
    juce::StringArray shown;
};

/** « Proposer F7 à F10 » : aperçu ligne par ligne. Rien ne change avant « Appliquer ». */
class SuggestDialog : public Dialog
{
public:
    explicit SuggestDialog (AppContext& c) : Dialog (T ("Proposer F7 à F10"), 660, 446, icons::Ui::keyboard), ctx (c)
    {
        setSubtitle (T ("Quatre touches faciles à atteindre pendant un appel. Coche celles que tu veux."));
        for (size_t i = 0; i < 4; ++i)
        {
            const auto& cmd = actions::all()[i];
            auto* l = lines.add (new Line());
            l->action = cmd.id;
            l->key = Hotkey::single (cmd.suggested);
            const auto now = ctx.hotkeys.getBinding (l->action);
            const auto taken = takenBy (*l);
            l->tick.setToggleState (! now.isValid() && taken.isEmpty(), juce::dontSendNotification);
            l->tick.setTitle (actions::labelOf (l->action) + ", " + l->key.toDisplayString());
            l->tick.onClick = [this] { refresh(); };
            addAndMakeVisible (l->tick);
        }
        apply = &addFooterButton (T ("Appliquer"), FlatButton::Look::primary, [this] { commit(); });
        addFooterButton (T ("Annuler"), FlatButton::Look::normal, [this] { close(); });
        refresh();
    }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        area = r;
        for (int i = 0; i < lines.size(); ++i) lines[i]->tick.setBounds (r.getX(), r.getY() + 10 + i * 66, 34, 66);
    }
    void paintContent (juce::Graphics& g) override
    {
        for (int i = 0; i < lines.size(); ++i)
        {
            auto& l = *lines[i];
            const auto r = juce::Rectangle<float> ((float) area.getX(), (float) area.getY() + 10.0f + (float) i * 66.0f, (float) area.getWidth(), 66.0f);
            const bool on = l.tick.getToggleState();
            Theme::label (g, actions::labelOf (l.action), r.withTrimmedLeft (38.0f).withTrimmedBottom (28.0f).translated (0.0f, 4.0f), Theme::type (15.0f, 600), on ? juce::Colours::white : Theme::sub);
            const auto now = ctx.hotkeys.getBinding (l.action);
            const auto taken = takenBy (l);
            juce::String text = T ("Touche libre.");
            auto c = Theme::dim;
            if (now == l.key)            text = T ("Déjà réglé.");
            else if (taken.isNotEmpty())
            {
                text = on ? l.key.toDisplayString() + T (" ne lancera plus « ") + taken + T (" ».") : l.key.toDisplayString() + T (" lance déjà « ") + taken + T (" ».");
                c = Theme::hot.text;
            }
            else if (now.isValid())      { text = on ? T ("Remplacera ta touche actuelle : ") + now.toDisplayString() + "." : T ("Tu gardes ta touche actuelle : ") + now.toDisplayString() + "."; }
            Theme::label (g, text, r.withTrimmedLeft (38.0f).withTrimmedRight (90.0f).withTrimmedTop (30.0f).translated (0.0f, -4.0f), Theme::type (13.0f), c);
            drawKeyPill (g, (on || ! now.isValid() ? l.key : now).toDisplayString(), r, juce::Justification::centredRight, 13.0f, 26.0f);
            if (i > 0) Theme::rule (g, r.getX(), r.getRight(), r.getY());
        }
    }

private:
    struct Line { juce::String action; Hotkey key; Tick tick { {} }; };

    juce::String takenBy (const Line& l) const
    {
        auto others = ctx.hotkeys.findActions (l.key);
        others.removeString (l.action);
        return others.isEmpty() ? juce::String() : ctx.hotkeys.describe (others[0]);
    }
    void refresh()
    {
        int n = 0;
        for (auto* l : lines) n += l->tick.getToggleState() ? 1 : 0;
        apply->setEnabled (n > 0);
        repaint();
    }
    void commit()
    {
        int n = 0;
        for (auto* l : lines)
            if (l->tick.getToggleState()) { ctx.hotkeys.replaceBinding (l->action, l->key); ++n; }
        ctx.saveHotkeys();
        HotkeyButton::refreshAll();
        uisound::play (UiSound::toggleOn);
        ctx.notify (juce::String (n) + (n > 1 ? T (" touches réglées") : T (" touche réglée")), false);
        close();
    }

    AppContext& ctx;
    juce::OwnedArray<Line> lines;
    FlatButton* apply = nullptr;
    juce::Rectangle<int> area;
};

//==============================================================================
HotkeysPage::HotkeysPage (AppContext& c) : ctx (c)
{
    keyboard = std::make_unique<KeyboardView> (ctx);
    keyboard->onKey = [this] (int k) { setKeyFilter (k == keyFilter ? 0 : k); };
    addAndMakeVisible (*keyboard);

    for (auto* b : { &suggest, &add, &clearFilter }) { b->setFontSize (13.0f); addAndMakeVisible (*b); }
    clearFilter.setVisible (false);
    suggest.setHelp (T ("Règle d'un coup : arrêter les sons, couper mon micro, silence général, couper en maintenant"));
    suggest.onClick = [this] { Dialog::show (std::make_unique<SuggestDialog> (ctx)); };
    add.onClick = [this] { Dialog::show (std::make_unique<AddActionDialog> (*this, family.getSelected())); };
    clearFilter.onClick = [this] { setKeyFilter (0); };
    more.setHelp (T ("Options des raccourcis"));
    more.onClick = [this]
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        const bool block = ctx.hotkeys.getBlockKeys();
        m.addItem (1, T ("Réserver mes touches à VoixLab (les autres applis ne les reçoivent plus)"), HotkeyManager::isSupported(), block);
        uisound::play (UiSound::popup);
        juce::Component::SafePointer<HotkeysPage> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [safe, block] (int r)
        {
            if (safe == nullptr || r != 1) return;
            safe->ctx.hotkeys.setBlockKeys (! block);
            safe->ctx.settings.set ("hotkeys.block", ! block);
            safe->ctx.notify (block ? T ("Tes touches vont aussi à tes autres applis.") : T ("Tes touches ne vont plus qu'à VoixLab."), false);
        });
    };
    addAndMakeVisible (more);

    family.setItems ({ T ("Général"), T ("Voix"), T ("Sons") });
    family.onChange = [this] (int) { keyFilter = 0; handleAsyncUpdate(); };
    addAndMakeVisible (family);

    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    triggerAsyncUpdate();
}

HotkeysPage::~HotkeysPage() { cancelPendingUpdate(); }

void HotkeysPage::handleAsyncUpdate()
{
    keyboard->selected = keyFilter;
    keyboard->refresh();
    clearFilter.setVisible (keyFilter != 0);
    family.setVisible (keyFilter == 0);
    rebuildList();
    repaint();
}

void HotkeysPage::setKeyFilter (int vk)
{
    keyFilter = vk;
    handleAsyncUpdate();
}

void HotkeysPage::edit (const juce::String& action)
{
    KeyDialog::open (ctx.hotkeys, action, [this] { ctx.saveHotkeys(); triggerAsyncUpdate(); });
}

juce::StringArray HotkeysPage::actionsOf (Family f, bool onlyBound) const
{
    juce::StringArray out;
    auto put = [&] (const juce::String& a) { if (! onlyBound || ctx.hotkeys.getBinding (a).isValid()) out.add (a); };
    if (f == general)
    {
        for (auto& c : actions::all()) if (! c.sound) out.add (c.id);                         // toujours toutes visibles
        for (auto& p : ctx.profiles.getAll()) put (actions::profile + p.uid);
    }
    if (f == voices)
    {
        for (int k = 0; k < ctx.presets.size(); ++k) put (PresetManager::actionFor (ctx.presets.get (k).uid));
        for (int i = 0; i < ctx.engine.voice.getNumEffects(); ++i) put ("fx.select." + ctx.engine.voice.getEffect (i).getId());
    }
    if (f == sounds)
    {
        for (auto& c : actions::all()) if (c.sound) put (c.id);
        for (auto& l : ctx.deck.getLists()) put (actions::playList + l.uid);
        for (auto& e : ctx.library.getEntries()) put ("sb.play." + e.key);
        if (onlyBound)                    // sons dont le fichier a disparu : la touche reste visible
            for (auto& [a, k] : ctx.hotkeys.getAll()) if (a.startsWith ("sb.play.")) out.addIfNotAlreadyThere (a);
    }
    return out;
}

void HotkeysPage::rebuildList()
{
    rows.clear();
    juce::StringArray list;
    if (keyFilter != 0)
    {
        for (auto& [a, k] : ctx.hotkeys.getAll()) if (k.contains (keyFilter)) list.add (a);
        listName = T ("Touche ") + Hotkey::keyName (keyFilter);
        note = list.isEmpty() ? T ("Touche libre. « Ajouter une action » pour l'utiliser.") : juce::String();
    }
    else
    {
        const auto f = (Family) family.getSelected();
        list = actionsOf (f, true);
        listName = f == general ? T ("Commandes globales") : f == voices ? T ("Voix et effets") : T ("Sons");
        note = f == general ? T ("Les affectations proposées restent modifiables.")
                            : list.isEmpty() ? T ("Aucune touche pour l'instant. « Ajouter une action » pour commencer.") : juce::String (list.size()) + (list.size() > 1 ? T (" raccourcis") : T (" raccourci"));
    }
    for (auto& a : list) holder.addAndMakeVisible (rows.add (new Row (*this, a)));
    resized();
}

//==============================================================================
void HotkeysPage::paint (juce::Graphics& g)
{
    Theme::label (g, T ("Raccourcis"), titleArea.toFloat(), Theme::type (24.0f, 700), juce::Colours::white);
    const float tw = Theme::widthOf (Theme::type (24.0f, 700), T ("Raccourcis"));
    Theme::label (g, T ("Sélectionne une touche pour voir ses actions."), titleArea.toFloat().withTrimmedLeft (tw + 40.0f).translated (0.0f, 3.0f), Theme::type (14.0f), Theme::sub);
    drawPanel (g, keyboard->getBounds());
    Theme::label (g, listName, listTitle.toFloat(), Theme::type (19.0f, 600), Theme::text);
    const float nw = Theme::widthOf (Theme::type (19.0f, 600), listName);
    Theme::label (g, note, listTitle.toFloat().withTrimmedLeft (nw + 20.0f).withTrimmedRight (family.isVisible() || clearFilter.isVisible() ? 266.0f : 0.0f), Theme::type (13.0f), Theme::dim, juce::Justification::centredRight);
    if (! rows.isEmpty()) drawPanel (g, listPanel);
}

void HotkeysPage::resized()
{
    const bool tight = getWidth() < 1100;
    auto r = getLocalBounds().reduced (tight ? 16 : 24, 0).withTrimmedTop (tight ? 16 : 24).withTrimmedBottom (tight ? 16 : 20);
    auto head = r.removeFromTop (42);
    add.setBounds (head.removeFromRight (172));
    head.removeFromRight (12);
    suggest.setBounds (head.removeFromRight (161));
    head.removeFromRight (12);
    more.setBounds (head.removeFromRight (42));
    head.removeFromRight (12);
    titleArea = head;
    r.removeFromTop (tight ? 14 : 24);

    // Le clavier garde ses proportions et laisse toujours voir au moins trois commandes
    const float s = juce::jmin ((float) r.getWidth() / kBoardW, 1.2f, (float) juce::jmax (120, r.getHeight() - 60 - 3 * Row::height) / kBoardH);
    keyboard->setBounds (r.removeFromTop (juce::roundToInt (kBoardH * s)));
    r.removeFromTop (tight ? 10 : 18);
    listTitle = r.removeFromTop (40);
    family.setBounds (listTitle.withTrimmedLeft (listTitle.getWidth() - 252).withSizeKeepingCentre (252, 40));
    clearFilter.setBounds (listTitle.withTrimmedLeft (listTitle.getWidth() - 140).withSizeKeepingCentre (140, 36));
    r.removeFromTop (6);
    listPanel = r.withHeight (juce::jmin (r.getHeight(), rows.size() * Row::height));
    viewport.setBounds (listPanel.reduced (0, 2).withTrimmedRight (4));
    const bool scrolls = rows.size() * Row::height > listPanel.getHeight();
    holder.setSize (listPanel.getWidth() - (scrolls ? 14 : 4), rows.size() * Row::height);
    for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * Row::height, holder.getWidth(), Row::height);
}
