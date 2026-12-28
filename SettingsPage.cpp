#include "SettingsPage.h"
#include "../Cables.h"
#include "SoundboardPage.h"
#include "Shell.h"
#include "../SystemIntegration.h"

using Look = FlatButton::Look;
using namespace settingsui;

namespace settingsui
{
void card (juce::Graphics& g, juce::Rectangle<int> r, icons::Ui icon, const juce::String& title)
{
    drawPanel (g, r);
    icons::draw (g, icon, { (float) r.getX() + 23.0f, (float) r.getY() + 22.0f, 18.0f, 18.0f }, Theme::accentText);
    Theme::label (g, title, { (float) r.getX() + 53.0f, (float) r.getY() + 16.0f, (float) r.getWidth() - 70.0f, 30.0f }, Theme::type (18.0f, 600), juce::Colours::white);
}

float pill (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour c, bool right)
{
    const auto f = Theme::type (12.0f, 600);
    const float w = Theme::widthOf (f, text) + 21.0f;
    const auto r = juce::Rectangle<float> (right ? area.getRight() - w : area.getX(), area.getCentreY() - 12.0f, w, 24.0f);
    g.setColour (Theme::panel.interpolatedWith (c, 0.17f));
    g.fillRoundedRectangle (r, 12.0f);
    Theme::label (g, text, r, f, c, juce::Justification::centred);
    return w;
}

OptionRow::OptionRow (juce::String t, juce::String n, std::function<void (bool)> fn) : title (std::move (t)), note (std::move (n)), sw (title)
{
    sw.onClick = [this, fn] { fn (sw.getToggleState()); };
    addAndMakeVisible (sw);
}

void OptionRow::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().withTrimmedRight (60.0f);
    const bool on = isEnabled();
    Theme::label (g, title, r.withHeight (22.0f).withY (r.getCentreY() - 23.0f), Theme::type (15.0f, 600), on ? Theme::text : Theme::disabledText);
    Theme::label (g, note, r.withHeight (20.0f).withY (r.getCentreY() + 3.0f), Theme::type (13.0f), on ? Theme::sub : Theme::disabledText);
}
}

namespace
{
void fill (juce::ComboBox& box, const juce::StringArray& items, const juce::String& selected)
{
    box.clear (juce::dontSendNotification);
    for (int i = 0; i < items.size(); ++i) box.addItem (items[i], i + 1);
    if (const int i = items.indexOf (selected); i >= 0) box.setSelectedId (i + 1, juce::dontSendNotification);
    else if (selected.isNotEmpty()) box.setText (selected + T ("  (absent)"), juce::dontSendNotification);
}

//==============================================================================
/** « Réglages audio avancés ». */
class AdvancedAudioDialog : public Dialog
{
public:
    explicit AdvancedAudioDialog (AppContext& c) : Dialog (T ("Réglages audio avancés"), 680, 560, icons::Ui::sliders), ctx (c),
        noise (T ("Force de la réduction de bruit"), T ("Douce"), T ("Totale"), {}, Theme::aqua, 1.0f),
        ceiling (T ("Volume maximum au casque"), T ("Discret"), T ("Libre"), [] (float v) { return juce::String (juce::roundToInt (v * 30.0f - 30.0f)) + " dB"; }, Theme::accentText, 0.8f, 31),
        protect (T ("Protéger mes oreilles"), T ("Adoucit d'un coup un son trop fort, au casque seulement."), [this] (bool on) { ctx.engine.monitorProtect = on; ctx.settings.set ("monitor.protect", on); ceiling.setEnabled (on); })
    {
        driver.setTitle (T ("Pilote audio"));
        driver.onChange = [this] { ctx.audio.setDriver (driver.getText()); refresh(); };
        buffer.setTitle (T ("Taille du tampon"));
        buffer.onChange = [this] { ctx.audio.setBuffer (buffer.getSelectedId() == 1 ? 0 : buffer.getSelectedId()); refresh(); };
        hear.addItem (T ("Ma voix avec l'effet"), 1);
        hear.addItem (T ("Ma voix sans l'effet"), 2);
        hear.setTitle (T ("Ce que j'entends avec M'écouter"));
        hear.setSelectedId (ctx.engine.monitorMode.load() == AudioEngine::rawVoice ? 2 : 1, juce::dontSendNotification);
        hear.onChange = [this] { const int m = hear.getSelectedId() == 2 ? AudioEngine::rawVoice : AudioEngine::withEffect; ctx.engine.monitorMode = m; ctx.settings.set ("monitor.mode", m); };
        noise.setValue (ctx.engine.noise.strength.load());
        noise.onChange = [this] (float v) { ctx.engine.noise.strength = v; ctx.settings.set ("mic.noiseAmount", v); };
        noise.setHelp (T ("Baisse la force si ta voix sonne étouffée. Elle agit avant l'effet."));
        ceiling.setValue ((ctx.engine.monitorCeilingDb.load() + 30.0f) / 30.0f);
        ceiling.onChange = [this] (float v) { ctx.engine.monitorCeilingDb = v * 30.0f - 30.0f; ctx.settings.set ("monitor.ceiling", ctx.engine.monitorCeilingDb.load()); };
        protect.set (ctx.engine.monitorProtect.load());
        ceiling.setEnabled (protect.get());
        for (auto* w : std::initializer_list<juce::Component*> { &driver, &buffer, &hear, &noise, &protect, &ceiling }) addAndMakeVisible (w);
        addFooterButton (T ("Fermer"), Look::primary, [this] { close(); });
        refresh();
    }

protected:
    void refresh()
    {
        fill (driver, ctx.engine.getDeviceTypeNames(), ctx.engine.getDeviceType());
        buffer.clear (juce::dontSendNotification);
        buffer.addItem (T ("Choisie par le mode audio"), 1);
        const double rate = ctx.engine.getSampleRate();
        for (int s : ctx.engine.getAvailableBufferSizes()) if (s > 1) buffer.addItem (juce::String (s) + T (" échantillons") + (rate > 0 ? "  (" + juce::String (1000.0 * s / rate, 1).replaceCharacter ('.', ',') + " ms)" : juce::String()), s);
        buffer.setSelectedId (ctx.audio.getMode() == AudioSetup::manual ? ctx.settings.getInt ("audio.buffer", 0) : 1, juce::dontSendNotification);
        repaint();
    }
    void layout (juce::Rectangle<int> r) override
    {
        r.removeFromTop (18);
        auto field = [&r] (juce::Component& c) { c.setBounds (r.removeFromTop (40).removeFromRight (juce::jmin (330, r.getWidth() * 3 / 5))); r.removeFromTop (12); };
        field (driver); field (buffer); field (hear);
        r.removeFromTop (4);
        rule1 = r.getY();
        r.removeFromTop (14);
        noise.setBounds (r.removeFromTop (68));
        r.removeFromTop (6);
        protect.setBounds (r.removeFromTop (OptionRow::height));
        r.removeFromTop (6);
        ceiling.setBounds (r.removeFromTop (68));
    }
    void paintContent (juce::Graphics& g) override
    {
        auto name = [&] (const char* t, const juce::Component& c) { Theme::label (g, T (t), { 28.0f, (float) c.getY(), (float) c.getX() - 36.0f, (float) c.getHeight() }, Theme::type (14.0f, 600), Theme::text); };
        name ("Pilote audio", driver);
        name ("Taille du tampon", buffer);
        name ("Avec M'écouter, j'entends", hear);
        Theme::rule (g, 28.0f, (float) getWidth() - 28.0f, (float) rule1);
    }
private:
    AppContext& ctx;
    ListComboBox driver, buffer, hear;
    ParamSlider noise, ceiling;
    OptionRow protect;
    int rule1 = 0;
};

//==============================================================================
/** Réglages > Audio. */
class AudioSection : public SettingsSection
{
public:
    explicit AudioSection (AppContext& c) : SettingsSection (c, T ("Audio")),
        gain (T ("Gain du micro"), T ("−12 dB"), T ("+24 dB"), [] (float v) { const int db = juce::roundToInt (v * 36.0f) - 12; return (db > 0 ? "+" : db < 0 ? T ("−") : juce::String()) + juce::String (std::abs (db)) + " dB"; }, Theme::accentText, 1.0f / 3.0f, 37),
        noise (T ("Réduction de bruit"), T ("DPDFNet-2 · traitement local"), [this] (bool on) { ctx.engine.noise.enabled = on; ctx.settings.set ("mic.noise", on); }),
        duck (T ("Atténuer les sons quand je parle"), T ("Le micro coupé ne déclenche rien."), [this] (bool on) { ctx.engine.duckSounds = on; ctx.settings.set ("sb.duck", on); })
    {
        diagnose.onClick = [this] { ctx.goTo (3, "diagnostic"); };
        diagnose.setFontSize (13.0f);
        tools = { &diagnose };
        auto glyph = [] (juce::ComboBox& b, voixlab_art::Id id) { b.getProperties().set ("glyph", (int) id); };
        glyph (input, voixlab_art::Id::iMic);
        glyph (output, voixlab_art::Id::iVol);
        glyph (phones, voixlab_art::Id::iListen);
        input.setTitle (T ("Entrée micro"));
        output.setTitle (T ("Sortie vers l'appel"));
        phones.setTitle (T ("Écoute privée"));
        input.onChange  = [this] { ctx.audio.setInput (input.getText()); };
        output.onChange = [this] { pickOutput (output.getText()); };
        phones.onChange = [this] { pickPhones (phones.getText()); };
        for (auto name : { "Canal automatique", "Canal gauche", "Canal droit", "Mélanger les deux" }) channel.addItem (T (name), channel.getNumItems() + 1);
        channel.setTitle (T ("Canal du micro"));
        channel.setTooltip (T ("Beaucoup de micros arrivent sur un seul des deux canaux : en automatique, VoixLab prend le bon."));
        channel.onChange = [this] { ctx.audio.setMicChannel (channel.getSelectedId() - 1); };
        gain.setOrigin (1.0f / 3.0f);
        gain.onChange = [this] (float v) { const float db = (float) (juce::roundToInt (v * 36.0f) - 12); ctx.engine.micGain = db == 0.0f ? 1.0f : juce::Decibels::decibelsToGain (db); ctx.settings.set ("mic.gain", db); };
        gain.setHelp (T ("Avant la réduction de bruit et l'effet. Double-clic : 0 dB"));
        autoGain.setHelp (T ("Régler le gain tout seul : parle normalement pendant 5 secondes"));
        autoGain.setIconSize (17.0f);
        autoGain.onClick = [this] { startAuto(); };
        test.onClick = [this] { testPhones(); };
        test.getProperties().set ("noClickSound", true);
        rescan.onClick = [this] { ctx.engine.checkDevices(); refresh(); ctx.notify (T ("Liste des appareils à jour."), false); };
        advanced.onClick = [this] { Dialog::show (std::make_unique<AdvancedAudioDialog> (ctx)).onClosed = [safe = juce::Component::SafePointer<AudioSection> (this)] { if (safe != nullptr) safe->refresh(); }; };
        for (auto* b : { &test, &rescan, &advanced }) b->setFontSize (13.0f);
        modes.setItems ({ AudioSetup::nameOf (AudioSetup::performance), AudioSetup::nameOf (AudioSetup::balanced), AudioSetup::nameOf (AudioSetup::studio) });
        modes.onChange = [this] (int i) { askMode ((AudioSetup::Mode) i); };
        for (auto* w : std::initializer_list<juce::Component*> { &meter, &input, &output, &phones, &gain, &autoGain, &channel, &test, &rescan, &modes, &noise, &duck, &advanced }) addAndMakeVisible (w);
        refresh();
    }

    void refresh() override
    {
        fill (input, ctx.engine.getInputNames(), ctx.engine.getWantedInput());
        fill (output, ctx.engine.getOutputNames(), ctx.engine.getWantedOutput());
        fill (phones, ctx.engine.getOutputNames(), ctx.settings.getString ("monitor.device"));
        channel.setSelectedId (ctx.engine.micChannelMode.load() + 1, juce::dontSendNotification);
        const float db = juce::Decibels::gainToDecibels (ctx.engine.micGain.load());
        gain.setValue (juce::jlimit (0.0f, 1.0f, (db + 12.0f) / 36.0f));
        noise.set (ctx.engine.noise.enabled.load());
        duck.set (ctx.engine.duckSounds.load());
        modes.setSelected (ctx.audio.getMode() == AudioSetup::manual ? -1 : (int) ctx.audio.getMode());
        repaint();
    }

    void sync() override
    {
        const float pk = ctx.engine.takeMicPeakForSetup();
        meter.push (pk);
        if (noise.get() != ctx.engine.noise.enabled.load()) noise.set (ctx.engine.noise.enabled.load());
        if (finder.isRunning()) listenForGain (pk);
        const auto h = ctx.engine.getHealth();
        const auto line = h.outRate > 0 ? juce::String (h.outRate / 1000.0, h.outRate == 44100.0 ? 1 : 0).replaceCharacter ('.', ',') + " kHz   /   " + juce::String (h.outBlock) + T (" échantillons") : T ("Sortie fermée");
        if (line != running || ctx.engine.isOutputRunning() != runs) { running = line; runs = ctx.engine.isOutputRunning(); repaint (cardB); }
    }

    int idealHeight (int w) const override { return w < 760 ? 514 + 16 + 254 + 16 + 244 : 514; }

    void resized() override
    {
        auto r = getLocalBounds();
        const bool stacked = r.getWidth() < 760;
        if (stacked) { cardA = r.removeFromTop (514); r.removeFromTop (16); cardB = r.removeFromTop (254); r.removeFromTop (16); cardC = r.removeFromTop (244); }
        else
        {
            cardA = r.removeFromLeft (juce::roundToInt ((float) r.getWidth() * 0.5559f)).withHeight (514);
            r.removeFromLeft (18);
            cardB = r.removeFromTop (254);
            r.removeFromTop (16);
            cardC = r.removeFromTop (244);
        }
        const int x = cardA.getX() + 24, w = cardA.getWidth() - 48, y = cardA.getY();
        meter.setBounds (x + w - 105, y + 73, 105, 14);
        input.setBounds (x, y + 96, w, 40);
        output.setBounds (x, y + 179, w, 40);
        phones.setBounds (x, y + 262, w, 40);
        const int half = juce::roundToInt ((float) w * 0.473f);
        gain.setBounds (x, y + 376, half, 68);
        autoGain.setBounds (x + 100, y + 372, 30, 30);
        channel.setBounds (x + half + 20, y + 383, w - half - 20, 40);
        test.setBounds (x, y + 454, half - 1, 38);
        rescan.setBounds (x + half + 9, y + 454, w - half - 9, 38);
        modes.setBounds (cardB.getX() + 22, cardB.getY() + 63, cardB.getWidth() - 44, 42);
        noise.setBounds (cardC.getX() + 22, cardC.getY() + 54, cardC.getWidth() - 44, OptionRow::height);
        duck.setBounds (cardC.getX() + 22, cardC.getY() + 123, cardC.getWidth() - 44, OptionRow::height);
        advanced.setBounds (cardC.getX() + 21, cardC.getY() + 192, cardC.getWidth() - 42, 36);
    }

    void paint (juce::Graphics& g) override
    {
        card (g, cardA, icons::Ui::mic, T ("Périphériques"));
        card (g, cardB, icons::Ui::timer, T ("Mode audio"));
        card (g, cardC, icons::Ui::noise, T ("Traitement"));
        const float x = (float) cardA.getX() + 24.0f, w = (float) cardA.getWidth() - 48.0f, y = (float) cardA.getY();
        auto name = [&] (const char* t, float cy, const juce::String& trouble)
        {
            const auto f = Theme::type (14.0f, 600);
            Theme::label (g, T (t), { x, y + cy - 11.0f, w, 22.0f }, f, Theme::text);
            if (trouble.isNotEmpty()) Theme::label (g, trouble, { x + Theme::widthOf (f, T (t)) + 14.0f, y + cy - 11.0f, w - 130.0f - Theme::widthOf (f, T (t)), 22.0f }, Theme::type (13.0f), Theme::orange);
        };
        auto& e = ctx.engine;
        name ("Entrée micro", 80.0f, e.isInputMissing() ? T ("Débranché, en attente") : ! e.isInputRunning() ? T ("Fermé")
                                          : cables::isOtherEnd (e.getWantedInput(), e.getWantedOutput(), e.getInputNames()) ? T ("Ce n'est pas ton vrai micro") : juce::String());
        name ("Sortie vers l'appel", 163.0f, e.isOutputMissing() ? T ("Absente, en attente") : ! e.isOutputRunning() ? T ("Fermée") : ! cables::isCable (e.getCurrentOutputName()) ? T ("Ce n'est pas un câble virtuel") : juce::String());
        name ("Écoute privée", 246.0f, e.isMonitorMissing() ? T ("Débranché, en attente") : juce::String());
        icons::draw (g, icons::Ui::info, { x + 1.0f, y + 323.0f, 14.0f, 14.0f }, Theme::accentText);
        const auto extra = cables::extraStep (e.getWantedOutput());
        Theme::paragraph (g, T ("Dans ton appli d'appel, choisis ") + ctx.audio.callMic() + "." + (extra.isEmpty() ? juce::String() : " " + extra), { x + 25.0f, y + (extra.isEmpty() ? 319.0f : 313.0f), w - 25.0f, extra.isEmpty() ? 22.0f : 38.0f }, Theme::type (13.0f), Theme::sub);
        Theme::rule (g, x, x + w, y + 358.0f);

        const auto m = ctx.audio.getMode();
        const float bx = (float) cardB.getX() + 22.0f, bw = (float) cardB.getWidth() - 44.0f, by = (float) cardB.getY();
        Theme::label (g, AudioSetup::nameOf (m), { bx, by + 127.0f, bw, 22.0f }, Theme::type (16.0f, 600), Theme::text);
        Theme::label (g, ctx.audio.describe (m), { bx, by + 153.0f, bw, 22.0f }, Theme::type (bw < 330.0f ? 13.0f : 14.0f), Theme::sub);
        Theme::rule (g, bx, bx + bw, by + 188.0f);
        Theme::label (g, running, { bx, by + 209.0f, bw - 90.0f, 22.0f }, Theme::type (14.0f, 600), Theme::text);
        pill (g, runs ? T ("En cours") : T ("Arrêté"), { bx, by + 208.0f, bw - 13.0f, 24.0f }, runs ? Theme::green : Theme::orange, true);
        Theme::rule (g, (float) cardC.getX() + 22.0f, (float) cardC.getRight() - 22.0f, (float) cardC.getY() + 116.0f);
    }

private:
    /** Dit ce qui va changer avant de rouvrir la sortie. */
    void askMode (AudioSetup::Mode m)
    {
        const int now = ctx.engine.getBufferSize(), want = ctx.audio.bufferFor (m);
        const double rate = juce::jmax (1.0, ctx.engine.getSampleRate());
        const bool reopens = want != now && ! (want == 0 && ctx.engine.getWantedBuffer() == 0);
        const auto before = ctx.audio.getMode();
        const int beforeBuffer = ctx.settings.getInt ("audio.buffer", 0);
        ctx.audio.setMode (m);
        refresh();
        const int got = ctx.engine.getBufferSize();
        juce::String t = AudioSetup::nameOf (m) + " : ";
        if (got == now) t << T ("même tampon (") << now << T (" échantillons), réserve ") << (m == AudioSetup::performance ? T ("plus courte") : m == AudioSetup::studio ? T ("plus large") : T ("normale")) << ".";
        else t << T ("tampon de ") << now << T (" à ") << got << T (" échantillons (") << juce::String (1000.0 * got / rate, 1).replaceCharacter ('.', ',') << " ms).";
        juce::ignoreUnused (reopens);
        juce::Component::SafePointer<AudioSection> safe (this);
        ctx.offer (t, T ("Annuler"), [safe, before, beforeBuffer]
        {
            if (safe == nullptr) return;
            if (before == AudioSetup::manual) safe->ctx.audio.setBuffer (beforeBuffer); else safe->ctx.audio.setMode (before);
            safe->refresh();
        });
    }

    void pickOutput (const juce::String& name)
    {
        juce::Component::SafePointer<AudioSection> safe (this);
        askCable (ctx, name, [safe] { if (safe != nullptr) safe->refresh(); });
    }

    /** Un câble virtuel comme casque : normal avec Voicemeeter, une fuite si l'appel l'écoute. On demande. */
    void pickPhones (const juce::String& name)
    {
        if (! cables::isCable (name) || ctx.settings.getString ("monitor.cable") == name) { ctx.audio.setHeadset (name); return; }
        juce::Component::SafePointer<AudioSection> safe (this);
        AskDialog::ask (T ("T'écouter dans un câble virtuel ?"), T ("« ") + name + T (" » n'est pas un casque. Si ton appel écoute ce câble, les autres entendront tes essais et tes écoutes privées.\n\nAvec une table de mixage comme Voicemeeter, c'est possible : prends une entrée qui part seulement dans ton casque."),
                        { { T ("Garder mon casque"), Look::primary, [safe] { if (safe != nullptr) safe->refresh(); } }, { T ("Utiliser quand même"), Look::normal, [safe, name] { if (safe != nullptr) { safe->ctx.audio.setHeadset (name, true); safe->refresh(); } } } }, icons::Ui::warning);
        Dialog::current()->onClosed = [safe] { if (safe != nullptr) safe->refresh(); };
    }

    void testPhones()
    {
        auto& ui = ctx.engine.uiSounds;
        const bool was = ui.enabled.exchange (true);         // même si les sons de confirmation sont coupés
        ui.update();
        const bool ok = ui.getOutputName().isNotEmpty();
        if (ok) ui.play (UiSound::hotkeyOn, 1.6f);
        ui.enabled = was;
        if (ok) ctx.notify (T ("Son joué dans « ") + ui.getOutputName() + T (" »."), false);
        else ctx.notify (T ("Écoute privée impossible : ") + ui.getProblem() + ".", true);
    }

    void startAuto()
    {
        if (finder.isRunning()) { finder.cancel(); autoGain.setLook (Look::ghost); ctx.notify (T ("Mesure arrêtée."), false); return; }
        if (! ctx.engine.isInputRunning()) { ctx.notify (T ("Ouvre ton micro pour régler le gain."), true); return; }
        finder.start();
        ctx.notify (T ("Parle normalement pendant 5 secondes…"), false);
        autoGain.setLook (Look::own);
    }
    void listenForGain (float pk)
    {
        if (! finder.feed (pk, ctx.engine.micGain.load())) return;
        autoGain.setLook (Look::ghost);
        if (! finder.found()) { ctx.notify (T ("Je ne t'ai pas entendu : recommence en parlant."), true); return; }
        const float db = finder.getDb();
        gain.animateTo ((db + 12.0f) / 36.0f);
        ctx.notify (T ("Gain réglé à ") + (db > 0 ? "+" : db < 0 ? T ("−") : juce::String()) + juce::String (juce::roundToInt (std::abs (db))) + " dB.", false);
        uisound::play (UiSound::toggleOn);
    }

    juce::Rectangle<int> cardA, cardB, cardC;
    FlatButton diagnose { T ("Lancer le diagnostic"), icons::Ui::noise };
    SegmentMeter meter;
    ListComboBox input { T ("micros") }, output { T ("sorties") }, phones { T ("sorties") }, channel;
    ParamSlider gain;
    FlatButton autoGain { {}, icons::Ui::wand, Look::ghost };
    FlatButton test { T ("Tester le casque"), icons::Ui::headphones }, rescan { T ("Actualiser les appareils"), icons::Ui::reset };
    Segments modes;
    OptionRow noise, duck;
    FlatButton advanced { T ("Réglages audio avancés"), icons::Ui::sliders };
    juce::String running;
    bool runs = false;
    GainFinder finder;
};

//==============================================================================
/** Couleur d'accent sur mesure. */
class ColourDialog : public Dialog, private juce::ChangeListener
{
public:
    ColourDialog (juce::Colour start, std::function<void (juce::Colour)> preview, std::function<void (juce::Colour)> done)
        : Dialog (T ("Couleur d'accent"), 460, 500, icons::Ui::palette), before (start), onPreview (std::move (preview)), onDone (std::move (done)),
          picker (juce::ColourSelector::showColourspace, 0, 0)
    {
        picker.setCurrentColour (start, juce::dontSendNotification);
        picker.setColour (juce::ColourSelector::backgroundColourId, Theme::panel);
        picker.addChangeListener (this);
        addAndMakeVisible (picker);
        hex.setTitle (T ("Code de la couleur"));
        hex.setFont (Theme::type (15.0f, 600));
        hex.setIndents (12, 0);
        hex.setJustification (juce::Justification::centredLeft);
        hex.setInputRestrictions (7, "#0123456789abcdefABCDEF");
        hex.setText (textOf (start), false);
        hex.onTextChange = [this]
        {
            const auto t = hex.getText().trimCharactersAtStart ("#");
            if (t.length() == 6) picker.setCurrentColour (juce::Colour::fromString ("ff" + t), juce::sendNotification);
        };
        hex.onEscapeKey = [this] { close(); };
        addAndMakeVisible (hex);
        addFooterButton (T ("Appliquer"), Look::primary, [this] { applied = true; const auto fn = onDone; const auto c = picker.getCurrentColour(); close(); if (fn) fn (c); }, icons::Ui::check);
        addFooterButton (T ("Annuler"), Look::normal, [this] { close(); });
    }
    ~ColourDialog() override { picker.removeChangeListener (this); }
    static juce::String textOf (juce::Colour c) { return "#" + c.toDisplayString (false).toUpperCase(); }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        r.removeFromTop (14);
        r.removeFromBottom (14);
        hex.setBounds (r.removeFromBottom (42).withSizeKeepingCentre (140, 42));
        r.removeFromBottom (12);
        picker.setBounds (r);
    }
    bool mayClose() override { if (! applied && onPreview) onPreview (before); return true; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto c = picker.getCurrentColour();
        if (! hex.hasKeyboardFocus (true)) hex.setText (textOf (c), false);
        if (onPreview) onPreview (c);
    }
    juce::Colour before;
    std::function<void (juce::Colour)> onPreview, onDone;
    juce::ColourSelector picker;
    juce::TextEditor hex;
    bool applied = false;
};

/** Pastille de couleur. */
struct Swatch : juce::Button
{
    explicit Swatch (juce::Colour c, const char* name) : juce::Button (T (name)), colour (c) { setTitle (T (name)); setTooltip (T (name)); setMouseCursor (juce::MouseCursor::PointingHandCursor); setHasFocusOutline (true); setMouseClickGrabsKeyboardFocus (false); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto c = r.getCentre();
        g.setColour (over ? colour.brighter (0.12f) : colour);
        g.fillEllipse (juce::Rectangle<float> (32.0f, 32.0f).withCentre (c));
        if (! getToggleState()) return;
        g.setColour (Theme::accentText);
        g.drawEllipse (juce::Rectangle<float> (39.0f, 39.0f).withCentre (c), 2.0f);
        icons::draw (g, icons::Ui::check, juce::Rectangle<float> (16.0f, 16.0f).withCentre (c), juce::Colours::white);
    }
    juce::Colour colour;
};

/** Réglages > Apparence. */
class LookSection : public SettingsSection
{
public:
    explicit LookSection (AppContext& c) : SettingsSection (c, T ("Apparence")),
        calm (T ("Réduire les animations"), T ("Garde les indicateurs et les changements d'état."), [this] (bool on) { set ("ui.calm", on); }),
        beeps (T ("Sons de confirmation"), T ("Au casque uniquement."), [this] (bool on) { ctx.engine.uiSounds.enabled = on; ctx.settings.set ("ui.sounds", on); ctx.engine.uiSounds.update(); tune.setVisible (on); }),
        toasts (T ("Notifications"), T ("Afficher une brève confirmation après une action."), [this] (bool on) { set ("ui.toasts", on); })
    {
        reset.setFontSize (13.0f);
        reset.onClick = [this] { restoreDefaults(); };
        tools = { &reset };
        const std::pair<juce::uint32, const char*> palette[] = { { 0xff7c5cff, "Violet VoixLab" }, { 0xff4a7ff0, "Bleu" }, { 0xff00b3b0, "Turquoise" }, { 0xffae62d8, "Orchidée" }, { 0xffd89a50, "Ambre" } };
        for (auto& [argb, name] : palette)
        {
            auto* s = swatches.add (new Swatch (juce::Colour (argb), name));
            const auto col = juce::Colour (argb);
            s->onClick = [this, col] { setAccent (col); };
            addAndMakeVisible (s);
        }
        custom.setFontSize (13.0f);
        custom.onClick = [this]
        {
            juce::Component::SafePointer<LookSection> safe (this);
            Dialog::show (std::make_unique<ColourDialog> (Theme::accent, [safe] (juce::Colour col) { if (safe != nullptr) { Theme::setAccent (col); safe->ctx.applyLook (false); } }, [safe] (juce::Colour col) { if (safe != nullptr) safe->setAccent (col); }));
        };
        cards.setItems ({ T ("Petites"), T ("Grandes") });
        cards.onChange = [this] (int i) { set ("ui.bigCards", i == 1); };
        scale.addItem (T ("Automatique"), 1);
        for (int pc : { 80, 90, 100, 110, 125, 150, 175 }) scale.addItem (juce::String (pc) + " %", pc);
        scale.setTitle (T ("Échelle de l'interface"));
        scale.onChange = [this]
        {
            const int id = scale.getSelectedId();
            ctx.settings.set ("ui.scale", id > 1 ? id : 0);
            auto apply = ctx.applyWindowSettings;                // après la fermeture de la liste : tout change de taille d'un coup
            juce::MessageManager::callAsync ([apply] { if (apply) apply(); });
        };
        tune.setFontSize (13.0f);
        tune.setHelp (T ("Volume, survol et raccourcis"), T ("Régler les sons de confirmation"));
        tune.onClick = [this] { tuneBeeps(); };
        for (auto* w : std::initializer_list<juce::Component*> { &custom, &cards, &scale, &calm, &beeps, &toasts, &tune }) addAndMakeVisible (w);
        refresh();
    }

    void refresh() override
    {
        bool known = false;
        for (auto* s : swatches) { const bool on = s->colour == wanted(); known = known || on; s->setToggleState (on, juce::dontSendNotification); }
        nameCustom();
        custom.setLook (known ? Look::normal : Look::chosen);
        cards.setSelected (ctx.settings.getBool ("ui.bigCards", false) ? 1 : 0);
        scale.setSelectedId (juce::jmax (1, ctx.settings.getInt ("ui.scale", 0)), juce::dontSendNotification);
        calm.set (ctx.settings.getBool ("ui.calm", false));
        beeps.set (ctx.engine.uiSounds.enabled.load());
        tune.setVisible (beeps.get());
        toasts.set (ctx.settings.getBool ("ui.toasts", true));
        repaint();
    }

    int idealHeight (int w) const override { return w < 700 ? 514 + 16 + 514 : 514; }

    void resized() override
    {
        auto r = getLocalBounds();
        if (r.getWidth() < 700) { cardA = r.removeFromTop (514); r.removeFromTop (16); cardB = r.removeFromTop (514); }
        else { cardA = r.removeFromLeft (juce::roundToInt ((float) r.getWidth() * 0.5864f)).withHeight (514); r.removeFromLeft (18); cardB = r.withHeight (514); }
        const int x = cardA.getX() + 24, w = cardA.getWidth() - 48, y = cardA.getY();
        int sx = x - 4;
        for (auto* s : swatches) { s->setBounds (sx, y + 90, 48, 48); sx += 51; }
        custom.setBounds (juce::jmax (sx + 6, x + w - 244), y + 95, juce::jmin (244, x + w - juce::jmax (sx + 6, x + w - 244)), 38);
        nameCustom();
        const int cw = juce::jmin (351, w - 130);
        cards.setBounds (x + w - cw, y + 168, cw, 42);
        scale.setBounds (x + w - 213, y + 226, 213, 40);
        calm.setBounds (x, y + 300, w, OptionRow::height);
        beeps.setBounds (x, y + 373, w, OptionRow::height);
        toasts.setBounds (x, y + 442, w, OptionRow::height);
        tune.setBounds (x + w - 140, y + 383, 78, 34);
        tune.toFront (false);
    }

    void paint (juce::Graphics& g) override
    {
        card (g, cardA, icons::Ui::palette, T ("Interface"));
        const float x = (float) cardA.getX() + 24.0f, w = (float) cardA.getWidth() - 48.0f, y = (float) cardA.getY();
        const auto f = Theme::type (14.0f, 600);
        Theme::label (g, T ("Couleur d'accent"), { x, y + 61.0f, w, 22.0f }, f, Theme::text);
        Theme::rule (g, x, x + w, y + 153.0f);
        Theme::label (g, T ("Taille des cartes"), { x, y + 178.0f, (float) cards.getX() - x - 8.0f, 22.0f }, f, Theme::text);
        Theme::label (g, T ("Échelle"), { x, y + 235.0f, 200.0f, 22.0f }, f, Theme::text);
        Theme::rule (g, x, x + w, y + 286.0f);

        // Aperçu : dessiné, rien à manipuler
        card (g, cardB, icons::Ui::eye, T ("Aperçu"));
        const auto box = juce::Rectangle<float> ((float) cardB.getX() + 24.0f, (float) cardB.getY() + 64.0f, (float) cardB.getWidth() - 48.0f, 228.0f);
        Theme::card (g, box, 12.0f, Theme::bg, Theme::border);
        const float bx = box.getX() + 24.0f, bw = box.getWidth() - 48.0f, by = box.getY() - 64.0f;
        icons::drawEffectTile (g, "demon", { bx - 1.0f, by + 86.0f, 46.0f, 46.0f }, juce::Colour (0xffb04cf0));
        Theme::label (g, T ("Démon"), { bx + 63.0f, by + 87.0f, bw - 90.0f, 24.0f }, Theme::type (17.0f, 600), juce::Colours::white);
        Theme::label (g, T ("Personnages"), { bx + 63.0f, by + 113.0f, bw - 90.0f, 20.0f }, Theme::type (13.0f), Theme::sub);
        icons::draw (g, icons::Ui::starFilled, { bx + bw - 14.0f, by + 99.0f, 16.0f, 16.0f }, Theme::orange);
        Theme::label (g, T ("Profondeur"), { bx, by + 155.0f, bw, 22.0f }, f, Theme::text);
        Theme::label (g, "60 %", { bx, by + 155.0f, bw, 22.0f }, f, Theme::accentText, juce::Justification::centredRight);
        const auto track = juce::Rectangle<float> (bx + 6.0f, by + 188.0f, bw - 12.0f, 5.0f);
        g.setColour (Theme::panel3.brighter (0.12f));
        g.fillRoundedRectangle (track, 2.5f);
        g.setColour (Theme::accent);
        g.fillRoundedRectangle (track.withWidth (track.getWidth() * 0.6f), 2.5f);
        g.setColour (Theme::accentText);
        g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ track.getX() + track.getWidth() * 0.6f, track.getCentreY() }));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ track.getX() + track.getWidth() * 0.6f, track.getCentreY() }));
        auto button = [&g, &f] (juce::Rectangle<float> r, icons::Ui icon, const juce::String& t, juce::Colour fillC, juce::Colour edge, juce::Colour ink)
        {
            Theme::card (g, r, 9.0f, fillC, edge);
            const float tw = Theme::widthOf (f, t), tx = r.getCentreX() - (tw + 26.0f) * 0.5f;
            icons::draw (g, icon, { tx, r.getCentreY() - 8.5f, 17.0f, 17.0f }, ink);
            Theme::label (g, t, { tx + 26.0f, r.getY(), tw + 4.0f, r.getHeight() }, f, ink);
        };
        button ({ bx, by + 225.0f, bw, 43.0f }, icons::Ui::mic, T ("Tester ma voix"), Theme::primary, Theme::primaryEdge, Theme::primaryText);

        const float cx = (float) cardB.getX() + 24.0f, cw = (float) cardB.getWidth() - 48.0f, cy = (float) cardB.getY();
        Theme::label (g, T ("États du micro"), { cx, cy + 325.0f, cw, 22.0f }, Theme::type (15.0f, 600), Theme::text);
        const float hw = (cw - 12.0f) * 0.5f;
        button ({ cx, cy + 359.0f, hw, 42.0f }, icons::Ui::mic, T ("Micro ouvert"), Theme::on.fill, Theme::on.edge, Theme::on.text);
        button ({ cx + hw + 12.0f, cy + 359.0f, hw, 42.0f }, icons::Ui::micOff, T ("Micro coupé"), Theme::off.fill, Theme::off.edge, Theme::off.text);
        Theme::label (g, T ("Les alertes conservent leurs couleurs,"), { cx, cy + 432.0f, cw, 22.0f }, Theme::type (14.0f), Theme::sub);
        Theme::label (g, T ("quelle que soit la palette choisie."), { cx, cy + 455.0f, cw, 22.0f }, Theme::type (14.0f), Theme::sub);
    }

private:
    juce::Colour wanted() const { return juce::Colour::fromString (ctx.settings.getString ("ui.accent", juce::Colour (Theme::kDefaultAccent).toString())); }
    void set (const juce::String& key, bool on) { ctx.settings.set (key, on); ctx.applyLook (true); }
    /** Avec le code de la couleur, si la place le permet. */
    void nameCustom()
    {
        custom.setText (T ("Personnaliser  ·  ") + ColourDialog::textOf (wanted()));
        if (custom.getWidth() > 0 && custom.getIdealWidth (0) > custom.getWidth()) custom.setText (T ("Personnaliser"));
    }
    void setAccent (juce::Colour c)
    {
        if (c.getARGB() == Theme::kDefaultAccent) ctx.settings.remove ("ui.accent"); else ctx.settings.set ("ui.accent", c.toString());
        ctx.applyLook (true);
        refresh();
    }

    void restoreDefaults()
    {
        std::map<juce::String, juce::String> before;
        for (auto* k : { "ui.accent", "ui.bigCards", "ui.scale", "ui.calm", "ui.sounds", "ui.hover", "ui.hotkeySound", "ui.volume", "ui.toasts" })
            if (ctx.settings.has (k)) { before[k] = ctx.settings.getString (k); ctx.settings.remove (k); }
        if (before.empty()) { ctx.notify (T ("L'apparence est déjà celle d'origine."), false); return; }
        apply();
        juce::Component::SafePointer<LookSection> safe (this);
        ctx.offer (T ("Apparence d'origine rétablie."), T ("Annuler"), [safe, before]
        {
            if (safe == nullptr) return;
            for (auto& [k, v] : before) safe->ctx.settings.set (k, v);
            safe->apply();
        });
    }
    void apply()
    {
        auto& u = ctx.engine.uiSounds;
        u.enabled = ctx.settings.getBool ("ui.sounds", true);
        u.hoverEnabled = ctx.settings.getBool ("ui.hover", true);
        u.hotkeyEnabled = ctx.settings.getBool ("ui.hotkeySound", true);
        u.volume = juce::jlimit (0.0f, 1.0f, ctx.settings.getFloat ("ui.volume", 0.6f));
        u.update();
        ctx.applyLook (true);
        if (ctx.applyWindowSettings) ctx.applyWindowSettings();
        refresh();
    }

    void tuneBeeps()
    {
        struct Box : juce::Component
        {
            explicit Box (AppContext& c) : ctx (c),
                volume (T ("Volume"), T ("Discret"), T ("Fort"), {}, Theme::accentText, 0.6f),
                hover (T ("Au survol"), T ("Un souffle léger sur les boutons."), [this] (bool on) { ctx.engine.uiSounds.hoverEnabled = on; ctx.settings.set ("ui.hover", on); }),
                keys (T ("Aux raccourcis"), T ("Pour savoir en jeu que la touche est passée."), [this] (bool on) { ctx.engine.uiSounds.hotkeyEnabled = on; ctx.settings.set ("ui.hotkeySound", on); })
            {
                volume.setValue (ctx.engine.uiSounds.volume.load());
                volume.onChange = [this] (float v) { ctx.engine.uiSounds.volume = v; ctx.settings.set ("ui.volume", v); };
                volume.onRelease = [] { uisound::play (UiSound::hotkeyOn); };
                hover.set (ctx.engine.uiSounds.hoverEnabled.load());
                keys.set (ctx.engine.uiSounds.hotkeyEnabled.load());
                for (auto* w : std::initializer_list<juce::Component*> { &volume, &hover, &keys }) addAndMakeVisible (w);
                setSize (360, 226);
            }
            void paint (juce::Graphics& g) override { Theme::card (g, getLocalBounds().toFloat(), 14.0f, Theme::panel, Theme::line); }
            void resized() override { auto r = getLocalBounds().reduced (20, 16); volume.setBounds (r.removeFromTop (68)); r.removeFromTop (6); hover.setBounds (r.removeFromTop (56)); r.removeFromTop (4); keys.setBounds (r.removeFromTop (56)); }
            AppContext& ctx;
            ParamSlider volume;
            OptionRow hover, keys;
        };
        Popover::show (*getTopLevelComponent()->getChildComponent (0), std::make_unique<Box> (ctx), tune.getScreenBounds());
    }

    juce::Rectangle<int> cardA, cardB;
    FlatButton reset { T ("Valeurs par défaut"), icons::Ui::reset };
    juce::OwnedArray<Swatch> swatches;
    FlatButton custom { {}, icons::Ui::palette };
    Segments cards;
    ListComboBox scale;
    OptionRow calm, beeps, toasts;
    FlatButton tune { T ("Régler"), icons::Ui::none, Look::link };
};

//==============================================================================
/** « À propos de VoixLab ». */
class AboutDialog : public Dialog
{
public:
    explicit AboutDialog (AppContext& c) : Dialog (T ("À propos de VoixLab"), 560, 430, icons::Ui::info), ctx (c)
    {
        addFooterButton (T ("Fermer"), Look::primary, [this] { close(); });
        news.onClick = [this] { auto open = ctx.openWhatsNew; close(); if (open) open(); };
        project.onClick = [] { juce::URL (UpdateChecker::kProjectPage).launchInDefaultBrowser(); };
        for (auto* b : { &news, &project }) { b->setFontSize (13.0f); addAndMakeVisible (*b); }
    }
protected:
    void layout (juce::Rectangle<int> r) override
    {
        area = r;
        auto row = r.withTop (r.getBottom() - 58).withHeight (40);
        news.setBounds (row.removeFromLeft ((row.getWidth() - 12) / 2));
        row.removeFromLeft (12);
        project.setBounds (row);
    }
    void paintContent (juce::Graphics& g) override
    {
        const auto r = area.toFloat();
        drawLogo (g, { r.getX(), r.getY() + 22.0f, 56.0f, 56.0f });
        const auto v = juce::JUCEApplication::getInstance() != nullptr ? juce::JUCEApplication::getInstance()->getApplicationVersion() : juce::String();
        Theme::label (g, "VoixLab " + v, { r.getX() + 74.0f, r.getY() + 24.0f, r.getWidth() - 80.0f, 28.0f }, Theme::type (21.0f, 700), juce::Colours::white);
        Theme::label (g, T ("Modificateur de voix et soundboard, créé par picsou-maxeur."), { r.getX() + 74.0f, r.getY() + 54.0f, r.getWidth() - 80.0f, 22.0f }, Theme::type (14.0f), Theme::sub);
        Theme::rule (g, r.getX(), r.getRight(), r.getY() + 98.0f);
        Theme::paragraph (g, T ("Tout est traité sur ton PC : ta voix, tes sons et tes réglages ne partent nulle part.\n\nFait avec JUCE. Réduction de bruit : DPDFNet, de Ceva (licence Apache 2.0). Le détail des licences est dans le fichier LICENCES livré avec VoixLab."), juce::Rectangle<float> (r.getX(), r.getY() + 112.0f, r.getWidth(), 100.0f), Theme::type (13.5f), Theme::sub, juce::Justification::topLeft, 6, 1.0f);
    }
private:
    AppContext& ctx;
    FlatButton news { T ("Nouveautés"), icons::Ui::sparkle }, project { T ("Page du projet"), icons::Ui::external };
    juce::Rectangle<int> area;
};
} // namespace

void askCable (AppContext& ctx, const juce::String& name, std::function<void()> done)
{
    if (name.isEmpty() || cables::isCable (name)) { ctx.audio.setOutput (name); if (done) done(); return; }
    auto* c = &ctx;
    const bool now = name == ctx.engine.getWantedOutput();
    AskDialog::ask (T ("C'est ton câble virtuel ?"), T ("Je ne reconnais pas « ") + name + T (" ».\n\nSi c'est ton câble, ta voix ira dans ton appel. Si c'est un casque ou des enceintes, elle sortira là, et ton appel ne recevra rien."),
                    { { now ? T ("Non, en choisir une autre") : T ("Non, garder ma sortie"), Look::primary, [c, now] { if (now) c->goTo (3, "audio"); } },
                      { T ("Oui, c'est mon câble"), Look::normal, [c, name, done] { cables::trust (c->settings, name); c->audio.setOutput (name); if (done) done(); } } }, icons::Ui::speaker);
    Dialog::current()->onClosed = std::move (done);
}

std::unique_ptr<SettingsSection> makeAudioSection (AppContext& c) { return std::make_unique<AudioSection> (c); }
std::unique_ptr<SettingsSection> makeLookSection (AppContext& c)  { return std::make_unique<LookSection> (c); }

//==============================================================================
const std::vector<SettingsPage::Entry>& SettingsPage::entries()
{
    static const std::vector<Entry> list {
        { "audio",       "Audio",        icons::Ui::mic,     makeAudioSection },
        { "apparence",   "Apparence",    icons::Ui::palette, makeLookSection },
        { "profils",     "Profils",      icons::Ui::game,    makeProfilesSection },
        { "mini",        "Mini-fenêtre", icons::Ui::pop,     makeMiniSection },
        { "diagnostic",  "Diagnostic",   icons::Ui::noise,   makeDiagnosticSection },
        { "sauvegardes", "Sauvegardes",  icons::Ui::archive, makeBackupSection },
        { "maj",         "Mises à jour", icons::Ui::cloud,   makeUpdateSection },
    };
    return list;
}

/** Liste des rubriques. */
class SettingsPage::Menu : public juce::Component
{
public:
    explicit Menu (SettingsPage& p) : page (p)
    {
        for (size_t i = 0; i < entries().size(); ++i)
        {
            auto* b = items.add (new Item (entries()[i]));
            const int n = (int) i;
            b->onClick = [this, n] { page.show (n); };
            addAndMakeVisible (b);
        }
    }
    void select (int i) { for (int k = 0; k < items.size(); ++k) items[k]->setToggleState (k == i, juce::dontSendNotification); }
    void resized() override
    {
        const int pitch = juce::jlimit (30, 48, getHeight() / juce::jmax (1, items.size())), h = juce::jmin (42, pitch - 2);
        for (int i = 0; i < items.size(); ++i) items[i]->setBounds (0, i * pitch, getWidth(), h);
    }
private:
    struct Item : juce::Button
    {
        explicit Item (const Entry& e) : juce::Button (T (e.name)), text (T (e.name)), icon (e.icon) { setTitle (text); setMouseCursor (juce::MouseCursor::PointingHandCursor); setMouseClickGrabsKeyboardFocus (false); setHasFocusOutline (true); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool on = getToggleState();
            const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 90.0f), sel = anim::follow (*this, "sel", on ? 1.0f : 0.0f, 120.0f);
            const auto r = getLocalBounds().toFloat();
            if (hov > 0.0f) { g.setColour (Theme::panel2.withAlpha (hov)); g.fillRoundedRectangle (r, 9.0f); }
            if (sel > 0.0f) { g.setColour (Theme::selected.withAlpha (sel)); g.fillRoundedRectangle (r, 9.0f); }
            icons::draw (g, icon, { 14.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f }, on ? Theme::accentText : Theme::sub);
            Theme::label (g, text, r.withTrimmedLeft (46.0f).withTrimmedRight (6.0f), Theme::type (14.0f, on ? 600 : 400), on ? juce::Colours::white : Theme::sub.interpolatedWith (Theme::text, hov));
        }
        juce::String text;
        icons::Ui icon;
    };
    SettingsPage& page;
    juce::OwnedArray<Item> items;
};

SettingsPage::SettingsPage (AppContext& c) : ctx (c)
{
    menu = std::make_unique<Menu> (*this);
    addAndMakeVisible (*menu);
    assistant.setFontSize (13.0f);
    assistant.onClick = [this] { if (ctx.openAssistant) ctx.openAssistant(); };
    about.setFontSize (13.0f);
    about.onClick = [this] { showAbout(); };
    addAndMakeVisible (assistant);
    addAndMakeVisible (about);
    for (size_t i = 0; i < entries().size(); ++i) sections.add (nullptr);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
    show (0);
}

SettingsPage::~SettingsPage() { viewport.setViewedComponent (nullptr, false); }
void SettingsPage::showAbout() { Dialog::show (std::make_unique<AboutDialog> (ctx)); }

void SettingsPage::open (const juce::String& id)
{
    for (size_t i = 0; i < entries().size(); ++i) if (id == entries()[i].id) { show ((int) i); return; }
}

void SettingsPage::show (int i)
{
    if (i == current) return;
    if (auto* old = sections[current]) { for (auto* b : old->tools) removeChildComponent (b); old->hidden(); }
    current = i;
    if (sections[i] == nullptr) sections.set (i, entries()[(size_t) i].make (ctx).release());
    auto* s = sections[i];
    for (auto* b : s->tools) { b->setMouseClickGrabsKeyboardFocus (false); addAndMakeVisible (b); }
    viewport.setViewedComponent (s, false);
    viewport.setViewPosition (0, 0);
    menu->select (i);
    s->refresh();
    resized();
    repaint();
}

void SettingsPage::sync()    { if (isShowing()) if (auto* s = sections[current]) s->sync(); }
void SettingsPage::refresh() { if (auto* s = sections[current]) s->refresh(); }

void SettingsPage::paint (juce::Graphics& g)
{
    drawPanel (g, side);
    Theme::label (g, T ("RÉGLAGES"), { (float) side.getX() + 22.0f, (float) side.getY() + 21.0f, 150.0f, 20.0f }, Theme::caps(), Theme::dim);
    Theme::rule (g, (float) side.getX() + 19.0f, (float) side.getRight() - 19.0f, (float) assistant.getY() - 18.0f);
    if (auto* s = sections[current]) Theme::label (g, s->title, titleArea.toFloat(), Theme::type (24.0f, 700), juce::Colours::white);
}

void SettingsPage::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0 || H <= 0) return;
    const bool tight = W < 1100;
    const int m = tight ? 16 : 24;
    auto r = getLocalBounds().reduced (m, 0).withTrimmedTop (m).withTrimmedBottom (tight ? 16 : 20);
    side = r.removeFromLeft (tight ? 182 : 222);
    r.removeFromLeft (tight ? 16 : 26);
    auto s = side.reduced (10, 0);
    about.setBounds (s.withTop (side.getBottom() - 58).withHeight (37).reduced (5, 0));
    about.setText (side.getWidth() < 200 ? T ("À propos") : T ("À propos de VoixLab"));
    assistant.setBounds (s.withTop (side.getBottom() - 103).withHeight (37).reduced (5, 0));
    menu->setBounds (s.withTop (side.getY() + 53).withBottom (assistant.getY() - 24));

    r.setWidth (juce::jmin (r.getWidth(), 1240));
    auto head = r.removeFromTop (tight ? 48 : 62).withHeight (40);
    if (auto* sec = sections[current])
        for (auto* b : sec->tools)
        {
            if (! b->isVisible()) continue;
            const int w = b->getText().isEmpty() ? 42 : juce::jmax (b->getLook() == Look::primary ? 170 : 140, b->getIdealWidth (52));
            b->setBounds (head.removeFromRight (juce::jmin (w, head.getWidth())));
            head.removeFromRight (12);
        }
    titleArea = head.withHeight (44);
    viewport.setBounds (r.withWidth (r.getWidth() + 14));
    if (auto* sec = sections[current])
    {
        const int h = juce::jmax (sec->idealHeight (r.getWidth()), 0);
        sec->setSize (r.getWidth(), h);
    }
}
