#include "SettingsPage.h"
#include "MonitorControls.h"

namespace
{
void fillBox (juce::ComboBox& box, const juce::StringArray& items, const juce::String& selected)
{
    box.clear (juce::dontSendNotification);
    for (int i = 0; i < items.size(); ++i)
        box.addItem (items[i], i + 1);
    const int idx = items.indexOf (selected);
    if (idx >= 0) box.setSelectedId (idx + 1, juce::dontSendNotification);
}

juce::String findContaining (const juce::StringArray& items, const juce::String& part)
{
    for (auto& s : items)
        if (s.containsIgnoreCase (part))
            return s;
    return {};
}
} // namespace

//==============================================================================
class SettingsPage::Content : public juce::Component
{
public:
    explicit Content (AppContext& c) : ctx (c)
    {
        for (auto* b : std::initializer_list<juce::ComboBox*> { &driverBox, &inputBox, &micChannelBox, &outputBox, &bufferBox, &headsetBox, &modeBox })
            addAndMakeVisible (b);

        // Canal du micro : beaucoup de micros arrivent en « stéréo » sous Windows (voir MicChannelPicker)
        micChannelBox.addItem (T ("Automatique (recommandé)"), 1);
        micChannelBox.addItem (T ("Canal gauche seulement"), 2);
        micChannelBox.addItem (T ("Canal droit seulement"), 3);
        micChannelBox.addItem (T ("Mélanger les deux canaux"), 4);
        micChannelBox.setSelectedId (ctx.engine.micChannelMode.load() + 1, juce::dontSendNotification);
        micChannelBox.onChange = [this]
        {
            const int mode = juce::jlimit (0, 3, micChannelBox.getSelectedId() - 1);
            ctx.engine.micChannelMode = mode;
            ctx.settings.set ("audio.micChannel", mode);
            updateStatus();
        };

        driverBox.onChange = [this]
        {
            const auto type = driverBox.getText();
            if (type.isEmpty() || type == ctx.engine.getDeviceType()) return;
            ctx.settings.set ("audio.type", type);
            ctx.settings.remove ("audio.buffer");
            openSavedDevices();
        };

        inputBox.onChange  = [this] { applyMain(); };
        outputBox.onChange = [this] { applyMain(); };
        bufferBox.onChange = [this] { applyMain(); };

        headsetBox.onChange = [this]
        {
            ctx.settings.set ("monitor.device", headsetBox.getText());
            ctx.applyMonitor();
            updateStatus();
        };

        modeBox.addItem (T ("Ma voix avec l'effet (ce que les autres entendent)"), 1);
        modeBox.addItem (T ("Ma voix sans effet"), 2);
        modeBox.setSelectedId (ctx.engine.monitorMode.load() == AudioEngine::rawVoice ? 2 : 1, juce::dontSendNotification);
        modeBox.onChange = [this]
        {
            const int mode = modeBox.getSelectedId() == 2 ? AudioEngine::rawVoice : AudioEngine::withEffect;
            ctx.engine.monitorMode = mode;
            ctx.settings.set ("monitor.mode", mode);
        };

        monitorPill.setToggleState (ctx.engine.monitorEnabled.load(), juce::dontSendNotification);
        monitorPill.onClick = [this]
        {
            ctx.engine.monitorEnabled = monitorPill.getToggleState();
            ctx.applyMonitor();
            updateStatus();
        };
        addAndMakeVisible (monitorPill);

        monitorControls = std::make_unique<MonitorControls> (ctx, false);
        addAndMakeVisible (*monitorControls);

        monitorHotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, "monitor.toggle");
        monitorHotkey->onChanged = [this] { ctx.saveHotkeys(); };
        addAndMakeVisible (*monitorHotkey);

        fxHotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, "fx.toggle");
        fxHotkey->onChanged = [this] { ctx.saveHotkeys(); };
        addAndMakeVisible (*fxHotkey);

        holdHotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, "hold.fx");
        holdHotkey->onChanged = [this] { ctx.saveHotkeys(); };
        addAndMakeVisible (*holdHotkey);


        blockPill.setToggleState (ctx.hotkeys.getBlockKeys(), juce::dontSendNotification);
        blockPill.onClick = [this]
        {
            ctx.hotkeys.setBlockKeys (blockPill.getToggleState());
            ctx.settings.set ("hotkeys.block", blockPill.getToggleState());
        };
        addAndMakeVisible (blockPill);

        refreshButton.setButtonText (T ("Actualiser la liste"));
        refreshButton.onClick = [this] { refreshLists(); };
        addAndMakeVisible (refreshButton);

        // --- Sons de l'interface ---
        auto& ui = ctx.engine.uiSounds;
        uiPill.setToggleState (ui.enabled.load(), juce::dontSendNotification);
        uiPill.onClick = [this]
        {
            auto& u = ctx.engine.uiSounds;
            u.enabled = uiPill.getToggleState();
            ctx.settings.set ("ui.sounds", uiPill.getToggleState());
            u.update();
            updateUiControls();
        };
        addAndMakeVisible (uiPill);

        uiVolume = std::make_unique<ParamSlider> (T ("Volume des sons de l'interface"), T ("Discret"), T ("Fort"), nullptr, Theme::accent, 0.6f);
        uiVolume->setValue (ui.volume.load());
        uiVolume->onChange = [this] (float v)
        {
            ctx.engine.uiSounds.volume = v;
            ctx.settings.set ("ui.volume", v);
        };
        addAndMakeVisible (*uiVolume);

        hoverPill.setToggleState (ui.hoverEnabled.load(), juce::dontSendNotification);
        hoverPill.onClick = [this]
        {
            ctx.engine.uiSounds.hoverEnabled = hoverPill.getToggleState();
            ctx.settings.set ("ui.hover", hoverPill.getToggleState());
        };
        addAndMakeVisible (hoverPill);

        hotkeySoundPill.setToggleState (ui.hotkeyEnabled.load(), juce::dontSendNotification);
        hotkeySoundPill.onClick = [this]
        {
            ctx.engine.uiSounds.hotkeyEnabled = hotkeySoundPill.getToggleState();
            ctx.settings.set ("ui.hotkeySound", hotkeySoundPill.getToggleState());
        };
        addAndMakeVisible (hotkeySoundPill);

        tryButton.setLabel (T ("Essayer"));
        tryButton.getProperties().set ("noClickSound", true);
        tryButton.onClick = [] { uisound::play (UiSound::hotkeyOn); };
        addAndMakeVisible (tryButton);
        updateUiControls();
    }

    void updateUiControls()
    {
        const bool on = ctx.engine.uiSounds.enabled.load();
        uiVolume->setEnabled (on);
        hoverPill.setEnabled (on);
        hotkeySoundPill.setEnabled (on);
        tryButton.setEnabled (on);
        uiVolume->setAlpha (on ? 1.0f : 0.45f);
        repaint();
    }

    //==========================================================================
    void openSavedDevices()
    {
        auto type = ctx.settings.getString ("audio.type", ctx.engine.getPreferredDeviceType());
        if (! ctx.engine.getDeviceTypeNames().contains (type))
            type = ctx.engine.getPreferredDeviceType();
        ctx.engine.setDeviceType (type);

        const auto inputs  = ctx.engine.getInputNames();
        const auto outputs = ctx.engine.getOutputNames();

        auto in = ctx.settings.getString ("audio.in");
        if (! inputs.contains (in)) in = ctx.engine.getDefaultInputName();

        auto out = ctx.settings.getString ("audio.out");
        if (! outputs.contains (out)) out = findContaining (outputs, "CABLE Input");
        if (out.isEmpty())             out = ctx.engine.getDefaultOutputName();

        auto headset = ctx.settings.getString ("monitor.device");
        if (! outputs.contains (headset) || headset == out)
        {
            headset = ctx.engine.getDefaultOutputName();
            if (headset == out || headset.containsIgnoreCase ("CABLE"))
            {
                headset = {};
                for (auto& o : outputs)
                    if (! o.containsIgnoreCase ("CABLE")) { headset = o; break; }
            }
            ctx.settings.set ("monitor.device", headset);
        }

        fillBox (driverBox, ctx.engine.getDeviceTypeNames(), type);
        fillBox (inputBox, inputs, in);
        fillBox (outputBox, outputs, out);
        fillBox (headsetBox, outputs, headset);

        lastError = ctx.engine.openMain (in, out, ctx.settings.getInt ("audio.buffer", 0));
        afterMainOpened();
    }

    void refreshLists()
    {
        const auto inputs  = ctx.engine.getInputNames();
        const auto outputs = ctx.engine.getOutputNames();
        fillBox (inputBox, inputs, ctx.engine.getCurrentInputName());
        fillBox (outputBox, outputs, ctx.engine.getCurrentOutputName());
        fillBox (headsetBox, outputs, ctx.settings.getString ("monitor.device"));
        updateStatus();
    }

    void applyMain()
    {
        const auto in = inputBox.getText(), out = outputBox.getText();
        const int buf = bufferBox.getSelectedId() > 0 ? bufferBox.getSelectedId() : 0;

        ctx.settings.set ("audio.in", in);
        ctx.settings.set ("audio.out", out);
        ctx.settings.set ("audio.buffer", buf);

        lastError = ctx.engine.openMain (in, out, buf);
        afterMainOpened();
    }

    void afterMainOpened()
    {
        // Liste des tailles de tampon disponibles
        bufferBox.clear (juce::dontSendNotification);
        const double fs = ctx.engine.getSampleRate();
        for (int size : ctx.engine.getAvailableBufferSizes())
        {
            juce::String txt (size);
            txt << T (" échantillons");
            if (fs > 0) txt << "  (" << juce::String (1000.0 * size / fs, 1) << " ms)";
            bufferBox.addItem (txt, size);
        }
        bufferBox.setSelectedId (ctx.engine.getBufferSize(), juce::dontSendNotification);

        ctx.applyMonitor();
        updateStatus();
    }

    void updateStatus()
    {
        if (ctx.engine.isMainRunning())
        {
            statusOk = true;
            const int inHz = juce::roundToInt (ctx.engine.getInputSampleRate()), outHz = juce::roundToInt (ctx.engine.getSampleRate());
            statusText = T ("Actif  —  ") + ctx.engine.getCurrentInputName() + T ("  →  ") + ctx.engine.getCurrentOutputName()
                       + T ("  ·  ") + (inHz == outHz ? juce::String (outHz) + " Hz" : juce::String (inHz) + T (" → ") + juce::String (outHz) + T (" Hz (converti)"));
            const int ch = ctx.engine.getMicChannelInUse();
            if (ch >= 0 && ctx.engine.micChannelMode.load() == 0)
                statusText << T ("  ·  canal : ") << (ch == 1 ? T ("gauche") : ch == 2 ? T ("droit") : T ("les deux"));
        }
        else
        {
            statusOk = false;
            const auto problem = ctx.engine.getDeviceProblem();
            statusText = problem.isNotEmpty() ? problem
                       : lastError.isNotEmpty() ? lastError : T ("Audio arrêté : choisis un micro et une sortie.");
        }

        monitorText.clear();
        if (ctx.engine.monitorEnabled.load())
        {
            if (ctx.engine.isMonitorRunning())
                monitorText = T ("Écoute active dans : ") + ctx.engine.getCurrentMonitorName();
            else if (ctx.engine.getMonitorProblem().isNotEmpty())
                monitorText = ctx.engine.getMonitorProblem();
            else
                monitorText = T ("Impossible d'ouvrir le casque. Choisis un autre périphérique.");
        }
        repaint();
    }

    void sync()
    {
        if (isShowing()) monitorControls->refresh();
        // où sortent les sons de l'interface (le casque peut changer, la sortie par défaut aussi)
        auto& u = ctx.engine.uiSounds;
        const auto txt = ! u.enabled.load() ? juce::String()
                       : u.getOutputName().isNotEmpty() ? T ("Ils sortent dans : ") + u.getOutputName() + T ("  (jamais dans CABLE : tes amis ne les entendent pas)")
                       : (u.getProblem().isNotEmpty() ? T ("Coupés : ") + u.getProblem() : juce::String());
        if (txt != uiText) { uiText = txt; uiTextOk = u.getOutputName().isNotEmpty(); repaint (uiNoteArea); }
        if (monitorPill.getToggleState() != ctx.engine.monitorEnabled.load())
        {
            monitorPill.setToggleState (ctx.engine.monitorEnabled.load(), juce::dontSendNotification);
            updateStatus();
        }
        // le mode auto du canal peut changer d'avis quand tu commences à parler
        const int ch = ctx.engine.getMicChannelInUse();
        if (ch != shownMicChannel) { shownMicChannel = ch; updateStatus(); }
    }

    //==========================================================================
    int layout (int width)
    {
        const int pad = 20, gap = 20;
        const int colW = (width - pad * 2 - gap) / 2;
        const int leftX = pad, rightX = pad + colW + gap;

        auto row = [] (juce::Rectangle<int>& area, int h) { auto r = area.removeFromTop (h); area.removeFromTop (12); return r; };

        // --- Colonne gauche : Audio ---
        audioSection = { leftX, pad, colW, 0 };
        {
            auto a = audioSection.withHeight (1000).reduced (20, 18);
            a.removeFromTop (44);                                   // titre
            captions.clear();
            auto addCaptioned = [&] (juce::Component& comp, const juce::String& caption, int h)
            {
                captions.add ({ a.removeFromTop (20), caption });
                comp.setBounds (row (a, h));
            };
            addCaptioned (driverBox, T ("Pilote audio"), 34);
            addCaptioned (inputBox, T ("Micro"), 34);
            addCaptioned (micChannelBox, T ("Canal du micro"), 34);
            addCaptioned (outputBox, T ("Sortie vers Discord / Zoom / WhatsApp"), 34);
            hintArea = a.removeFromTop (34); a.removeFromTop (8);
            addCaptioned (bufferBox, T ("Latence de la sortie (taille du tampon)"), 34);
            statusArea = a.removeFromTop (72); a.removeFromTop (8);
            refreshButton.setBounds (row (a, 34).removeFromLeft (170));
            audioSection.setHeight (a.getY() - audioSection.getY() + 6);

            // --- Raccourcis généraux (sous Audio) ---
            hotkeySection = { leftX, audioSection.getBottom() + gap, colW, 0 };
            auto h = hotkeySection.withHeight (1000).reduced (20, 18);
            h.removeFromTop (44);
            captions.add ({ h.removeFromTop (20), T ("Activer / couper l'effet de voix") });
            fxHotkey->setBounds (row (h, 40));
            captions.add ({ h.removeFromTop (20), T ("Maintenir pour activer l'effet (relâcher = voix normale)") });
            holdHotkey->setBounds (row (h, 40));
            h.removeFromTop (6);
            blockPill.setBounds (row (h, 40));
            blockNoteArea = h.removeFromTop (50);
            hotkeyNoteArea = h.removeFromTop (54);
            hotkeySection.setHeight (hotkeyNoteArea.getBottom() - hotkeySection.getY() + 18);
        }

        // --- Colonne droite : M'écouter + Aide ---
        monitorSection = { rightX, pad, colW, 0 };
        {
            auto m = monitorSection.withHeight (1000).reduced (20, 18);
            m.removeFromTop (44);
            monitorPill.setBounds (row (m, 40).removeFromLeft (200));
            captions.add ({ m.removeFromTop (20), T ("Casque") });
            headsetBox.setBounds (row (m, 34));
            captions.add ({ m.removeFromTop (20), T ("Ce que j'entends") });
            modeBox.setBounds (row (m, 34));
            monitorControls->setBounds (row (m, MonitorControls::heightFor (false)));
            captions.add ({ m.removeFromTop (20), T ("Raccourci M'écouter on / off") });
            monitorHotkey->setBounds (row (m, 40));
            monitorNoteArea = m.removeFromTop (44);
            monitorSection.setHeight (monitorNoteArea.getBottom() - monitorSection.getY() + 18);

            // --- Sons de l'interface ---
            uiSection = { rightX, monitorSection.getBottom() + gap, colW, 0 };
            auto u = uiSection.withHeight (1000).reduced (20, 18);
            u.removeFromTop (44);
            {
                auto r0 = row (u, 40);
                tryButton.setBounds (r0.removeFromRight (120));
                r0.removeFromRight (10);
                uiPill.setBounds (r0);
            }
            uiVolume->setBounds (row (u, 62));
            hoverPill.setBounds (row (u, 40));
            hotkeySoundPill.setBounds (row (u, 40));
            uiNoteArea = u.removeFromTop (40);
            uiSection.setHeight (uiNoteArea.getBottom() - uiSection.getY() + 14);

            helpSection = { rightX, uiSection.getBottom() + gap, colW, colW < 480 ? 370 : 300 };
        }

        return juce::jmax (hotkeySection.getBottom(), helpSection.getBottom()) + pad;
    }

    void paint (juce::Graphics& g) override
    {
        auto section = [&g] (juce::Rectangle<int> r, icons::Ui icon, juce::Colour c, const juce::String& title, const juce::String& subtitle)
        {
            Theme::drawPanel (g, r.toFloat(), 16.0f);
            auto inner = r.reduced (20, 18);
            auto badge = inner.removeFromLeft (34).removeFromTop (34).toFloat();
            g.setColour (c.withAlpha (0.16f));
            g.fillRoundedRectangle (badge, 10.0f);
            icons::draw (g, icons::get (icon), badge.reduced (8.0f), c.brighter (0.4f), 1.9f);
            inner.removeFromLeft (12);
            drawSectionTitle (g, inner.withTrimmedTop (-2), title, subtitle);
        };

        section (audioSection,   icons::Ui::speaker,    Theme::accent2, T ("Audio"),           T ("Ton micro passe par VoixLab, puis part dans le câble virtuel."));
        section (hotkeySection,  icons::Ui::keyboard,   Theme::orange,  T ("Raccourcis généraux"), T ("Ils marchent même quand VoixLab est en arrière-plan."));
        section (monitorSection, icons::Ui::headphones, Theme::green,   T ("M'écouter"),       T ("Entends ta voix et tes sons dans ton casque (n'agit que sur toi)."));
        section (uiSection,      icons::Ui::sparkle,    Theme::accent,  T ("Sons de l'interface"), T ("Petits sons au survol, aux clics et aux raccourcis."));
        section (helpSection,    icons::Ui::check,      Theme::textDim, T ("Comment l'utiliser"), {});

        if (uiText.isNotEmpty())
            drawWrappedText (g, uiText, uiNoteArea.withTrimmedTop (2), Theme::font (12.5f), uiTextOk ? Theme::textDim : Theme::orange);

        g.setFont (Theme::font (13.0f, true));
        g.setColour (Theme::textDim);
        for (auto& c : captions)
            g.drawText (c.text, c.area, juce::Justification::bottomLeft);

        drawWrappedText (g, T ("Choisis « CABLE Input » ici, puis « CABLE Output » comme micro dans Discord / Zoom."),
                         hintArea, Theme::font (12.5f), Theme::textFaint);

        // Statut audio
        auto st = statusArea.toFloat();
        g.setColour ((statusOk ? Theme::green : Theme::red).withAlpha (0.12f));
        g.fillRoundedRectangle (st, 8.0f);
        g.setColour (statusOk ? Theme::green : Theme::red);
        g.fillEllipse (st.getX() + 12, st.getCentreY() - 4, 8, 8);
        drawWrappedText (g, statusText, statusArea.withTrimmedLeft (28).reduced (4, 6), Theme::font (12.5f, statusOk),
                         statusOk ? Theme::green : Theme::red, juce::Justification::centredLeft);

        drawWrappedText (g, T ("Activé : une touche utilisée par un raccourci (ex. K) n'arrive plus dans Discord ou ton jeu, "
                               "elle sert seulement à VoixLab. Utile pour les touches simples, mais tu ne pourras plus les taper ailleurs."),
                         blockNoteArea.withTrimmedTop (4), Theme::font (12.5f), Theme::textFaint);
        drawWrappedText (g, T ("Si un jeu lancé en administrateur ignore les raccourcis, lance aussi VoixLab en administrateur."),
                         hotkeyNoteArea.withTrimmedTop (6), Theme::font (12.5f), Theme::textFaint);

        auto note = monitorNoteArea;
        g.setFont (Theme::font (12.5f));
        if (monitorText.isNotEmpty())
        {
            g.setColour (ctx.engine.isMonitorRunning() ? Theme::green : Theme::red);
            g.drawFittedText (monitorText, note.removeFromTop (18), juce::Justification::topLeft, 1);
        }
        drawWrappedText (g, T ("Utilise un casque : avec des enceintes, le micro reprendrait le son (larsen)."),
                         note, Theme::font (12.5f), Theme::orange.withAlpha (0.8f));

        // Aide
        auto h = helpSection.reduced (20, 18);
        h.removeFromTop (36);
        const char* lines[] = {
            "1.  Ici : Micro = ton vrai micro, Sortie = CABLE Input.",
            "2.  Discord : Paramètres > Voix et vidéo > Micro = CABLE Output. Suppression du bruit : Aucune (profil Studio).",
            "3.  Zoom : utilise l'appli PC, micro = CABLE Output, active le « Son original ».",
            "4.  Laisse VoixLab ouvert pendant l'appel (tu peux le réduire).",
            "5.  Combine deux effets avec « Combiner avec un 2e effet » dans l'onglet Effets.",
            "6.  Soundboard : dépose tes sons dans le dossier, ils passent dans le micro sans l'effet de voix."
        };
        for (auto* l : lines)
        {
            const float used = drawWrappedText (g, T (l), h, Theme::font (13.5f), Theme::text.withAlpha (0.85f));
            h.removeFromTop ((int) used + 10);
        }
    }

    void resized() override { layout (getWidth()); }

    AppContext& ctx;
    ListComboBox driverBox, inputBox { T ("micros") }, micChannelBox, outputBox { T ("sorties") }, bufferBox, headsetBox { T ("sorties") };
    ListComboBox modeBox;
    int shownMicChannel = -2;
    PillButton monitorPill { T ("M'écouter : activé"), T ("M'écouter : coupé"), Theme::green };
    PillButton blockPill { T ("Bloquer les touches dans les autres applis : oui"), T ("Bloquer les touches dans les autres applis : non"), Theme::accent };
    juce::Rectangle<int> blockNoteArea;
    std::unique_ptr<MonitorControls> monitorControls;
    std::unique_ptr<HotkeyButton> monitorHotkey, fxHotkey, holdHotkey;
    juce::TextButton refreshButton;

    PillButton uiPill { T ("Sons de l'interface : activés"), T ("Sons de l'interface : coupés"), Theme::accent };
    PillButton hoverPill { T ("Son au survol : oui"), T ("Son au survol : non"), Theme::accent };
    PillButton hotkeySoundPill { T ("Son quand un raccourci est utilisé : oui"), T ("Son quand un raccourci est utilisé : non"), Theme::accent };
    std::unique_ptr<ParamSlider> uiVolume;
    IconButton tryButton { icons::Ui::play, T ("Écouter un exemple"), false };
    juce::Rectangle<int> uiSection, uiNoteArea;
    juce::String uiText;
    bool uiTextOk = false;

    struct Caption { juce::Rectangle<int> area; juce::String text; };
    juce::Array<Caption> captions;
    juce::Rectangle<int> audioSection, hotkeySection, monitorSection, helpSection;
    juce::Rectangle<int> hintArea, statusArea, hotkeyNoteArea, monitorNoteArea;

    juce::String lastError, statusText, monitorText;
    bool statusOk = false;
};

//==============================================================================
SettingsPage::SettingsPage (AppContext& ctx) : content (std::make_unique<Content> (ctx))
{
    // Périphérique débranché / rebranché / sortie de veille : on rafraîchit listes et statut
    juce::Component::SafePointer<SettingsPage> safe (this);
    ctx.engine.onDevicesChanged = [safe] { if (safe != nullptr) safe->content->refreshLists(); };
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

SettingsPage::~SettingsPage()
{
    content->ctx.engine.onDevicesChanged = nullptr;
}

void SettingsPage::openSavedDevices() { content->openSavedDevices(); }
void SettingsPage::sync()             { content->sync(); }

void SettingsPage::resized()
{
    viewport.setBounds (getLocalBounds());
    const int w = getWidth() - 12;
    const int h = content->layout (w);
    content->setSize (w, h);
}
