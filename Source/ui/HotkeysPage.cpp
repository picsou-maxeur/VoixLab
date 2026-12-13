#include "HotkeysPage.h"

namespace
{
struct KeyDef
{
    const char* label;
    int vk;
    float x, y, w = 1.0f, h = 1.0f;
};

/** Clavier AZERTY français (positions en « unités de touche »). */
const std::vector<KeyDef>& azertyLayout()
{
    static const std::vector<KeyDef> keys = []
    {
        std::vector<KeyDef> k;
        // Rangée des F
        k.push_back ({ "Échap", 0x1B, 0, 0 });
        for (int i = 0; i < 12; ++i)
        {
            static const char* f[] = { "F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12" };
            const float x = 2.0f + (float) i + (float) (i / 4) * 0.5f;
            k.push_back ({ f[i], 0x70 + i, x, 0 });
        }
        k.push_back ({ "Impr", 0x2C, 15.5f, 0 }); k.push_back ({ "Défil", 0x91, 16.5f, 0 }); k.push_back ({ "Pause", 0x13, 17.5f, 0 });

        // Rangée des chiffres
        const float r1 = 1.25f;
        k.push_back ({ "²", 0xDE, 0, r1 });
        static const char* nums[] = { "& 1", "é 2", "\" 3", "' 4", "( 5", "- 6", "è 7", "_ 8", "ç 9", "à 0" };
        static const int numVk[] = { 0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x30 };
        for (int i = 0; i < 10; ++i) k.push_back ({ nums[i], numVk[i], 1.0f + (float) i, r1 });
        k.push_back ({ ")", 0xDB, 11, r1 }); k.push_back ({ "=", 0xBB, 12, r1 }); k.push_back ({ "Retour", 0x08, 13, r1, 2.0f });
        k.push_back ({ "Inser", 0x2D, 15.5f, r1 }); k.push_back ({ "Début", 0x24, 16.5f, r1 }); k.push_back ({ "PgPréc", 0x21, 17.5f, r1 });
        k.push_back ({ "VerrN", 0x90, 19, r1 }); k.push_back ({ "/", 0x6F, 20, r1 }); k.push_back ({ "*", 0x6A, 21, r1 }); k.push_back ({ "-", 0x6D, 22, r1 });

        // AZERTY
        const float r2 = 2.25f;
        k.push_back ({ "Tab", 0x09, 0, r2, 1.5f });
        const char* row2 = "AZERTYUIOP";
        static const char* row2l[] = { "A","Z","E","R","T","Y","U","I","O","P" };
        for (int i = 0; i < 10; ++i) k.push_back ({ row2l[i], (int) row2[i], 1.5f + (float) i, r2 });
        k.push_back ({ "^", 0xDD, 11.5f, r2 }); k.push_back ({ "$", 0xBA, 12.5f, r2 }); k.push_back ({ "Entrée", 0x0D, 13.5f, r2, 1.5f, 2.0f });
        k.push_back ({ "Suppr", 0x2E, 15.5f, r2 }); k.push_back ({ "Fin", 0x23, 16.5f, r2 }); k.push_back ({ "PgSuiv", 0x22, 17.5f, r2 });
        k.push_back ({ "7", 0x67, 19, r2 }); k.push_back ({ "8", 0x68, 20, r2 }); k.push_back ({ "9", 0x69, 21, r2 }); k.push_back ({ "+", 0x6B, 22, r2, 1.0f, 2.0f });

        // QSDF
        const float r3 = 3.25f;
        k.push_back ({ "Verr.Maj", 0x14, 0, r3, 1.75f });
        const char* row3 = "QSDFGHJKLM";
        static const char* row3l[] = { "Q","S","D","F","G","H","J","K","L","M" };
        for (int i = 0; i < 10; ++i) k.push_back ({ row3l[i], (int) row3[i], 1.75f + (float) i, r3 });
        k.push_back ({ "ù", 0xC0, 11.75f, r3 }); k.push_back ({ "*", 0xDC, 12.75f, r3 });
        k.push_back ({ "4", 0x64, 19, r3 }); k.push_back ({ "5", 0x65, 20, r3 }); k.push_back ({ "6", 0x66, 21, r3 });

        // WXCV
        const float r4 = 4.25f;
        k.push_back ({ "Maj", 0xA0, 0, r4, 1.25f }); k.push_back ({ "<", 0xE2, 1.25f, r4 });
        static const char* row4l[] = { "W","X","C","V","B","N",",",";",":","!" };
        static const int row4vk[] = { 'W','X','C','V','B','N',0xBC,0xBE,0xBF,0xDF };
        for (int i = 0; i < 10; ++i) k.push_back ({ row4l[i], row4vk[i], 2.25f + (float) i, r4 });
        k.push_back ({ "Maj", 0xA1, 12.25f, r4, 2.75f });
        k.push_back ({ "↑", 0x26, 16.5f, r4 });
        k.push_back ({ "1", 0x61, 19, r4 }); k.push_back ({ "2", 0x62, 20, r4 }); k.push_back ({ "3", 0x63, 21, r4 });
        k.push_back ({ "Entrée", 0x0D, 22, r4, 1.0f, 2.0f });

        // Dernière rangée
        const float r5 = 5.25f;
        k.push_back ({ "Ctrl", 0xA2, 0, r5, 1.25f }); k.push_back ({ "Win", 0x5B, 1.25f, r5, 1.25f }); k.push_back ({ "Alt", 0xA4, 2.5f, r5, 1.25f });
        k.push_back ({ "Espace", 0x20, 3.75f, r5, 6.25f });
        k.push_back ({ "AltGr", 0xA5, 10, r5, 1.25f }); k.push_back ({ "Win", 0x5C, 11.25f, r5, 1.25f });
        k.push_back ({ "Menu", 0x5D, 12.5f, r5, 1.25f }); k.push_back ({ "Ctrl", 0xA3, 13.75f, r5, 1.25f });
        k.push_back ({ "←", 0x25, 15.5f, r5 }); k.push_back ({ "↓", 0x28, 16.5f, r5 }); k.push_back ({ "→", 0x27, 17.5f, r5 });
        k.push_back ({ "0", 0x60, 19, r5, 2.0f }); k.push_back ({ ".", 0x6E, 21, r5 });
        return k;
    }();
    return keys;
}

constexpr float kUnitsWide = 23.0f, kUnitsHigh = 6.25f;

juce::String groupOf (const juce::String& action)
{
    if (action.startsWith ("fx.select.")) return T ("EFFET");
    if (PresetManager::isPresetAction (action)) return T ("MA VOIX");
    if (action.startsWith ("sb.play."))   return T ("SON");
    return T ("GÉNÉRAL");
}
} // namespace

juce::Colour HotkeysPage::colourFor (AppContext& ctx, const juce::String& action)
{
    if (action.startsWith ("fx.select."))
    {
        const int i = ctx.engine.voice.indexOf (action.fromFirstOccurrenceOf ("fx.select.", false, false));
        if (i >= 0) return ctx.engine.voice.getEffect (i).getColour();
    }
    if (PresetManager::isPresetAction (action))
    {
        if (auto* p = ctx.presets.find (PresetManager::uidFromAction (action)))
            return ctx.presets.colourOf (*p);
        return Theme::accent2;
    }
    if (action.startsWith ("sb.play."))  return Theme::accent;
    if (action == "hold.fx") return Theme::orange;
    return Theme::green;
}

//==============================================================================
/** Clavier dessiné. Survol = liste des raccourcis de la touche, clic = filtre la liste. */
class HotkeysPage::KeyboardView : public juce::Component
{
public:
    explicit KeyboardView (AppContext& c) : ctx (c) {}

    std::function<void (int vk)> onKeyClicked;
    int selectedVk = 0;

    void refresh()
    {
        usage.clear();
        for (auto& [action, key] : ctx.hotkeys.getAll())
            for (int k : key.keys)
                usage[k].add (action);
        repaint();
    }

    float unit() const { return (float) getWidth() / kUnitsWide; }

    juce::Rectangle<float> boundsOf (const KeyDef& k) const
    {
        const float u = unit();
        return juce::Rectangle<float> (k.x * u, k.y * u, k.w * u, k.h * u).reduced (u * 0.06f);
    }

    void paint (juce::Graphics& g) override
    {
        const float u = unit();
        for (auto& k : azertyLayout())
        {
            auto r = boundsOf (k);
            const bool modifier = Hotkey::isModifierKey (k.vk);
            auto it = usage.find (k.vk);
            const bool used = it != usage.end() && ! it->second.isEmpty();
            const bool hover = hoverVk == k.vk, sel = selectedVk == k.vk;

            const float hov = anim::follow (*this, juce::Identifier ("k" + juce::String (k.vk)), hover ? 1.0f : 0.0f, 140.0f);
            r = r.translated (0.0f, -1.5f * hov);
            const float rad = u * 0.14f;

            juce::Colour fill = modifier ? Theme::panel.brighter (0.02f) : Theme::panel3.darker (0.15f);
            const auto keyColour = used ? colourFor (ctx, it->second[0]) : Theme::accent;
            if (used) fill = keyColour.withMultipliedSaturation (0.9f).withMultipliedBrightness (0.85f);
            fill = fill.brighter (0.18f * hov);

            if (used) Theme::drawGlow (g, r, rad, keyColour, 0.45f + 0.4f * hov, u * 0.18f);
            // touche en relief : bord bas sombre, dégradé, reflet
            g.setColour (juce::Colour (0xff07080b).withAlpha (0.8f));
            g.fillRoundedRectangle (r.translated (0, 2.5f + 1.0f * hov), rad);
            g.setGradientFill (juce::ColourGradient (fill.brighter (0.12f), r.getX(), r.getY(), fill.darker (0.12f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f + 0.06f * hov), r.getX(), r.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
            g.fillRoundedRectangle (r.reduced (1.0f), rad);
            g.setColour (sel ? juce::Colours::white : (used ? keyColour.brighter (0.5f) : Theme::border.brighter (0.25f * hov)));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, sel ? 2.0f : 1.0f);

            // Libellé
            g.setColour (used ? juce::Colours::white : (modifier ? Theme::textFaint : Theme::textDim));
            const auto label = juce::String::fromUTF8 (k.label);
            g.setFont (Theme::font (juce::jlimit (9.0f, 14.0f, u * (label.length() > 3 ? 0.24f : 0.32f)), used));
            g.drawFittedText (label, r.reduced (u * 0.08f).toNearestInt(), juce::Justification::centred, 1, 0.7f);

            // Nombre d'actions sur cette touche
            if (used && it->second.size() > 1)
            {
                auto badge = juce::Rectangle<float> (r.getRight() - u * 0.36f, r.getY() + u * 0.06f, u * 0.3f, u * 0.3f);
                g.setColour (juce::Colours::white);
                g.fillEllipse (badge);
                g.setColour (Theme::bg);
                g.setFont (Theme::font (u * 0.2f, true));
                g.drawText (juce::String (it->second.size()), badge, juce::Justification::centred);
            }
        }

        // Bulle d'info au survol
        if (hoverVk != 0)
            paintTooltip (g);
    }

    void paintTooltip (juce::Graphics& g)
    {
        const KeyDef* def = nullptr;
        for (auto& k : azertyLayout()) if (k.vk == hoverVk) { def = &k; break; }
        if (def == nullptr) return;

        juce::StringArray lines;
        auto it = usage.find (hoverVk);
        if (it == usage.end() || it->second.isEmpty())
            lines.add (Hotkey::isModifierKey (hoverVk) ? T ("Touche de modification (Ctrl, Maj, Alt) : à combiner avec une autre touche")
                                                       : T ("Touche libre"));
        else
            for (auto& a : it->second)
                lines.add (ctx.hotkeys.getBinding (a).toDisplayString() + T ("   →   ") + ctx.hotkeys.describe (a));

        const auto font = Theme::font (13.0f);
        float w = 0;
        for (auto& l : lines) w = std::max (w, (float) font.getStringWidth (l));
        const float h = 22.0f * (float) lines.size() + 12.0f;
        w += 24.0f;

        auto key = boundsOf (*def);
        float x = juce::jlimit (0.0f, (float) getWidth() - w, key.getCentreX() - w * 0.5f);
        float y = key.getBottom() + 6.0f;
        if (y + h > (float) getHeight()) y = key.getY() - h - 6.0f;
        juce::Rectangle<float> box (x, y, w, h);

        g.setColour (Theme::bg.withAlpha (0.95f));
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (Theme::accent.withAlpha (0.7f));
        g.drawRoundedRectangle (box, 8.0f, 1.2f);
        g.setFont (font);
        for (int i = 0; i < lines.size(); ++i)
        {
            const bool free = it == usage.end() || it->second.isEmpty();
            g.setColour (free ? Theme::textDim : colourFor (ctx, it->second[i]).brighter (0.5f));
            g.drawText (lines[i], box.reduced (12.0f, 6.0f).removeFromTop (22.0f).translated (0, 22.0f * (float) i),
                        juce::Justification::centredLeft);
        }
    }

    int vkAt (juce::Point<float> p) const
    {
        for (auto& k : azertyLayout())
            if (boundsOf (k).contains (p)) return k.vk;
        return 0;
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (vkAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override   { setHover (0); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int k = vkAt (e.position);
        if (k != 0) uisound::play (UiSound::click, 0.8f);
        if (k != 0 && onKeyClicked) onKeyClicked (k);
    }

private:
    void setHover (int k)
    {
        if (k != hoverVk) { hoverVk = k; if (k != 0) uisound::play (UiSound::hover); repaint(); }
        setMouseCursor (k != 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    AppContext& ctx;
    std::map<int, juce::StringArray> usage;
    int hoverVk = 0;
};

//==============================================================================
/** Une ligne de la liste : pastille, action, bouton de raccourci (modifier / ✕). */
class HotkeysPage::BindingRow : public juce::Component
{
public:
    BindingRow (AppContext& c, const juce::String& a) : ctx (c), action (a),
        button (c.hotkeys, a)
    {
        button.onChanged = [this] { ctx.saveHotkeys(); };
        addAndMakeVisible (button);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setColour (Theme::panel2.withAlpha (0.5f));
        g.fillRoundedRectangle (r.toFloat(), 8.0f);

        r.removeFromLeft (14);
        g.setColour (colourFor (ctx, action));
        g.fillEllipse (r.removeFromLeft (10).withSizeKeepingCentre (10, 10).toFloat());
        r.removeFromLeft (10);

        auto groupArea = r.removeFromLeft (70);
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (12.0f, true));
        g.drawText (groupOf (action), groupArea, juce::Justification::centredLeft);

        g.setColour (Theme::text);
        g.setFont (Theme::font (14.5f));
        g.drawText (ctx.hotkeys.describe (action), r.withRight (button.getX() - 10), juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        button.setBounds (getLocalBounds().removeFromRight (juce::jmin (380, getWidth() / 2)).reduced (4));
    }

private:
    AppContext& ctx;
    juce::String action;
    HotkeyButton button;
};

//==============================================================================
HotkeysPage::HotkeysPage (AppContext& c) : ctx (c)
{
    keyboard = std::make_unique<KeyboardView> (ctx);
    keyboard->onKeyClicked = [this] (int k) { setKeyFilter (k == keyFilter ? 0 : k); };
    addAndMakeVisible (*keyboard);

    showAllButton.setButtonText (T ("Tout afficher"));
    showAllButton.setWantsKeyboardFocus (false);
    showAllButton.onClick = [this] { setKeyFilter (0); };
    addChildComponent (showAllButton);

    addBox.setTextWhenNothingSelected (T ("Ajouter un raccourci pour…"));
    addBox.onChange = [this]
    {
        const int i = addBox.getSelectedId() - 1;
        if (i >= 0 && i < addActions.size())
        {
            addHotkey->setAction (addActions[i]);
            addHotkey->setVisible (true);
        }
    };
    addAndMakeVisible (addBox);

    addHotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, juce::String());
    addHotkey->onChanged = [this] { ctx.saveHotkeys(); };
    addChildComponent (*addHotkey);

    listViewport.setViewedComponent (&listHolder, false);
    listViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (listViewport);

    triggerAsyncUpdate();
}

HotkeysPage::~HotkeysPage() { cancelPendingUpdate(); }

void HotkeysPage::handleAsyncUpdate()
{
    keyboard->selectedVk = keyFilter;
    keyboard->refresh();
    rebuildAddBox();
    rebuildList();
    repaint();
}

void HotkeysPage::setKeyFilter (int vk)
{
    keyFilter = vk;
    showAllButton.setVisible (vk != 0);
    handleAsyncUpdate();
}

void HotkeysPage::rebuildAddBox()
{
    const auto previous = addBox.getSelectedId() > 0 ? addActions[addBox.getSelectedId() - 1] : juce::String();
    addBox.clear (juce::dontSendNotification);
    addActions.clear();

    auto add = [this] (const juce::String& action)
    {
        addActions.add (action);
        const auto key = ctx.hotkeys.getBinding (action);
        addBox.addItem (ctx.hotkeys.describe (action) + (key.isValid() ? T ("   (") + key.toDisplayString() + ")" : juce::String()),
                        addActions.size());
    };

    addBox.addSectionHeading (T ("Général"));
    for (auto* a : { "fx.toggle", "hold.fx", "monitor.toggle", "sb.stopall" })
        add (a);

    if (ctx.presets.size() > 0)
    {
        addBox.addSectionHeading (T ("Mes voix"));
        for (int k = 0; k < ctx.presets.size(); ++k)
            add (PresetManager::actionFor (ctx.presets.get (k).uid));
    }

    addBox.addSectionHeading (T ("Effets"));
    for (int i = 0; i < ctx.engine.voice.getNumEffects(); ++i)
        add ("fx.select." + ctx.engine.voice.getEffect (i).getId());

    if (! ctx.library.getEntries().empty())
    {
        addBox.addSectionHeading (T ("Sons"));
        for (auto& e : ctx.library.getEntries())
            add ("sb.play." + e.key);
    }

    const int idx = addActions.indexOf (previous);
    if (idx >= 0) addBox.setSelectedId (idx + 1, juce::dontSendNotification);
}

void HotkeysPage::rebuildList()
{
    rows.clear();

    // Tri : Général, Effets, Sons, puis par nom
    std::vector<juce::String> actions;
    for (auto& [action, key] : ctx.hotkeys.getAll())
        if (keyFilter == 0 || key.contains (keyFilter))
            actions.push_back (action);

    auto rank = [] (const juce::String& a)
    {
        return PresetManager::isPresetAction (a) ? 1 : a.startsWith ("fx.select.") ? 2 : (a.startsWith ("sb.play.") ? 3 : 0);
    };
    std::sort (actions.begin(), actions.end(), [&] (const juce::String& a, const juce::String& b)
    {
        if (rank (a) != rank (b)) return rank (a) < rank (b);
        return ctx.hotkeys.describe (a).compareNatural (ctx.hotkeys.describe (b)) < 0;
    });

    for (auto& a : actions)
        listHolder.addAndMakeVisible (rows.add (new BindingRow (ctx, a)));

    const int rowH = 46, gap = 6;
    const int w = listViewport.getWidth() - 12;
    listHolder.setSize (w, juce::jmax (0, (int) actions.size() * (rowH + gap)));
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, i * (rowH + gap), w, rowH);
}

//==============================================================================
void HotkeysPage::paint (juce::Graphics& g)
{
    auto panel = [&g] (juce::Rectangle<int> r) { Theme::drawPanel (g, r.toFloat(), 16.0f); };
    panel (keyboardPanel);
    panel (listPanel);

    // Légende
    auto l = legendArea;
    auto legend = [&] (juce::Colour c, const juce::String& text)
    {
        g.setColour (c);
        g.fillRoundedRectangle (l.removeFromLeft (14).withSizeKeepingCentre (14, 14).toFloat(), 3.0f);
        l.removeFromLeft (8);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        const int w = Theme::font (13.0f).getStringWidth (text) + 22;
        g.drawText (text, l.removeFromLeft (w), juce::Justification::centredLeft);
    };
    legend (Theme::accent, T ("Sons"));
    legend (Theme::green, T ("Général"));
    legend (Theme::orange, T ("Maintenir"));
    legend (Theme::red, T ("Effets et Mes voix (couleur de l'effet)"));
    g.setColour (Theme::textFaint);
    g.drawText (T ("Survole une touche pour voir ce qu'elle fait, clique pour filtrer la liste."), l, juce::Justification::centredRight);

    // En-tête de la liste
    const int count = rows.size();
    juce::String title;
    if (keyFilter != 0)
        title = (count == 0 ? T ("Aucun raccourci sur la touche « ") : juce::String (count) + T (" raccourci(s) avec la touche « "))
              + Hotkey::keyName (keyFilter) + T (" »");
    else
        title = count == 0 ? T ("Aucun raccourci pour l'instant") : juce::String (count) + T (" raccourci(s)");
    g.setColour (Theme::text);
    g.setFont (Theme::font (17.0f, true));
    g.drawText (title, listHeaderArea, juce::Justification::centredLeft);

    if (count == 0)
        drawWrappedText (g, T ("Choisis une action dans « Ajouter un raccourci pour… », puis clique sur le bouton à côté et appuie sur "
                               "une touche ou plusieurs touches ensemble (ex. A + Z). Tu peux aussi définir les raccourcis "
                               "directement depuis les onglets Effets, Soundboard et Réglages."),
                         listViewport.getBounds().reduced (4, 10), Theme::font (13.5f), Theme::textDim);
}

void HotkeysPage::resized()
{
    auto r = getLocalBounds().reduced (20);

    // Clavier : on garde ses proportions
    const int maxKbW = r.getWidth() - 40;
    const float unitByH = (float) (r.getHeight() * 0.46f) / kUnitsHigh;
    const float u = juce::jmin ((float) maxKbW / kUnitsWide, unitByH, 48.0f);
    const int kbW = (int) (u * kUnitsWide), kbH = (int) (u * kUnitsHigh);

    keyboardPanel = r.removeFromTop (kbH + 40 + 30);
    auto kp = keyboardPanel.reduced (20, 18);
    keyboard->setBounds (kp.removeFromTop (kbH + 4).withSizeKeepingCentre (kbW, kbH + 4));
    kp.removeFromTop (10);
    legendArea = kp.removeFromTop (22);

    r.removeFromTop (14);
    listPanel = r;
    auto lp = listPanel.reduced (20, 14);
    auto header = lp.removeFromTop (36);
    addHotkey->setBounds (header.removeFromRight (juce::jmin (330, header.getWidth() / 3)));
    header.removeFromRight (8);
    addBox.setBounds (header.removeFromRight (juce::jmin (330, header.getWidth() / 2)));
    header.removeFromRight (12);
    showAllButton.setBounds (header.removeFromRight (120).reduced (0, 2));
    listHeaderArea = header;
    lp.removeFromTop (10);
    listViewport.setBounds (lp);
    rebuildList();
}
