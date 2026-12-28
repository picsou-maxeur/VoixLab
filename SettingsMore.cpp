// Rubriques des Réglages : Diagnostic, Mises à jour, Mini-fenêtre, Profils, Sauvegardes.
#include "SettingsPage.h"
#include "../Cables.h"
#include "MiniViews.h"
#include "SoundboardPage.h"
#include "Shell.h"
#include "../Actions.h"
#include "../SystemIntegration.h"

using Look = FlatButton::Look;
using namespace settingsui;

namespace
{
juce::String fr (double v, int decimals) { return decimals > 0 ? juce::String (v, decimals).replaceCharacter ('.', ',') : juce::String (juce::roundToInt (v)); }
juce::String kHz (double rate) { return rate <= 0 ? T ("—") : fr (rate / 1000.0, std::abs (rate - 1000.0 * std::round (rate / 1000.0)) > 1.0 ? 1 : 0) + " kHz"; }
juce::String appVersion() { return juce::JUCEApplication::getInstance() != nullptr ? juce::JUCEApplication::getInstance()->getApplicationVersion() : juce::String(); }

/** Texte qui défile dans un dialogue (journal, notes de version, mesures). */
class TextDialog : public Dialog
{
public:
    TextDialog (const juce::String& title, const juce::String& text, icons::Ui icon, int w = 660, int h = 540) : Dialog (title, w, h, icon)
    {
        view.setMultiLine (true);
        view.setReadOnly (true);
        view.setCaretVisible (false);
        view.setScrollbarsShown (true);
        view.setFont (Theme::type (13.5f));
        view.setIndents (14, 12);
        view.setText (text, false);
        view.setTitle (title);
        view.onEscapeKey = [this] { close(); };
        addAndMakeVisible (view);
        addFooterButton (T ("Fermer"), Look::primary, [this] { close(); });
    }
protected:
    void layout (juce::Rectangle<int> r) override { view.setBounds (r.reduced (0, 16)); }
private:
    juce::TextEditor view;
};

//==============================================================================
/** Réglages > Diagnostic. */
class DiagnosticSection : public SettingsSection
{
public:
    explicit DiagnosticSection (AppContext& c) : SettingsSection (c, T ("Diagnostic"))
    {
        copy.onClick = [this] { copyReport(); };
        again.onClick = [this] { ctx.engine.checkDevices(); restart(); ctx.notify (T ("Diagnostic relancé."), false); };
        test.setHelp (T ("Tester en privé : joue un son dans ton casque, rien ne part dans l'appel"), T ("Tester le casque"));
        test.getProperties().set ("noClickSound", true);
        test.onClick = [this] { testPhones(); };
        more.setHelp (T ("Plus d'options"));
        more.onClick = [this] { menu(); };
        for (auto* b : { &copy, &again }) b->setFontSize (13.0f);
        tools = { &copy, &again, &test, &more };
        fix.setFontSize (13.0f);
        fix.setLook (Look::hot);
        addChildComponent (fix);
        all.setFontSize (13.0f);
        all.onClick = [this] { Dialog::show (std::make_unique<TextDialog> (T ("Toutes les mesures"), report (false, false), icons::Ui::timer)); };
        addAndMakeVisible (all);
        for (int i = 0; i < kSteps; ++i)
        {
            auto* s = steps.add (new Step());
            s->onClick = [this, i] { openStep (i); };
            addAndMakeVisible (s);
        }
        restart();
    }

    void refresh() override { read(); }

    void sync() override
    {
        const float p = ctx.engine.takeMicPeakForSetup();
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (p > 0.0032f) heardAt = now;                          // > -50 dB
        if (p >= 0.985f) ++clipped;
        loudest = juce::jmax (loudest * 0.9995f, p);
        if (! ctx.engine.gate.read().voiceOpen()) heardAt = now;      // coupé exprès : pas un problème
        if (++tick % 15 == 0) read();
    }

    int idealHeight (int w) const override { return w < 760 ? 96 + 18 + 400 + 18 + 400 : 514; }

    void resized() override
    {
        auto r = getLocalBounds();
        banner = r.removeFromTop (96);
        r.removeFromTop (18);
        if (getWidth() < 760) { path = r.removeFromTop (400); r.removeFromTop (18); measures = r.removeFromTop (400); }
        else { path = r.removeFromLeft (juce::roundToInt ((float) getWidth() * 0.4837f)).withHeight (400); r.removeFromLeft (20); measures = r.withHeight (400); }
        fix.setBounds (banner.getRight() - 24 - fix.getIdealWidth (52), banner.getCentreY() - 20, fix.getIdealWidth (52), 40);
        for (int i = 0; i < kSteps; ++i) steps[i]->setBounds (path.getX() + 12, path.getY() + 55 + i * 66, path.getWidth() - 24, 66);
        all.setBounds (measures.getRight() - 20 - all.getIdealWidth (24), measures.getY() + 14, all.getIdealWidth (24), 34);
    }

    void paint (juce::Graphics& g) override
    {
        const bool bad = trouble.isNotEmpty();
        Theme::card (g, banner.toFloat(), 14.0f, bad ? juce::Colour (0xff2a2019) : juce::Colour (0xff142620), bad ? juce::Colour (0xff654a28) : Theme::on.edge);
        icons::draw (g, bad ? icons::Ui::warning : icons::Ui::check, { (float) banner.getX() + 24.0f, (float) banner.getCentreY() - 13.0f, 26.0f, 26.0f }, bad ? Theme::orange : Theme::on.text);
        const auto t = banner.toFloat().withTrimmedLeft (68.0f).withTrimmedRight (fix.isVisible() ? (float) fix.getWidth() + 40.0f : 20.0f);
        Theme::label (g, bad ? trouble : T ("Tout est prêt"), t.withHeight (28.0f).withY (t.getY() + 19.0f), Theme::type (18.0f, 600), bad ? Theme::hot.text : Theme::on.text);
        Theme::paragraph (g, bad ? advice : T ("Ta voix arrive jusqu'au câble. Il reste à choisir ") + ctx.audio.callMic() + T (" dans ton appli d'appel."), t.withTop (t.getY() + 50.0f).withHeight (36.0f), Theme::type (14.0f), bad ? juce::Colour (0xffe1c5aa) : Theme::sub, juce::Justification::topLeft, 2, 1.0f);

        card (g, path, icons::Ui::chain, T ("Trajet du son"));
        g.setColour (Theme::line);
        for (int i = 0; i + 1 < kSteps; ++i) g.fillRect ((float) path.getX() + 39.5f, (float) path.getY() + 110.0f + (float) i * 66.0f, 1.0f, 20.0f);

        card (g, measures, icons::Ui::timer, T ("Mesures locales"));
        const float x = (float) measures.getX() + 24.0f, w = (float) measures.getWidth() - 48.0f;
        float y = (float) measures.getY() + 71.0f;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            Theme::label (g, lines[i].first, { x, y, w, 22.0f }, Theme::type (14.0f), Theme::sub);
            Theme::label (g, lines[i].second, { x, y, w, 22.0f }, Theme::type (14.0f, 600), Theme::text, juce::Justification::centredRight);
            if (i + 1 < lines.size()) Theme::rule (g, x, x + w, y + 30.0f);
            y += 40.0f;
        }
        const auto note = juce::Rectangle<float> (x - 2.0f, (float) measures.getY() + 327.0f, w + 4.0f, 53.0f);
        g.setColour (Theme::panel2);
        g.fillRoundedRectangle (note, 9.0f);
        icons::draw (g, icons::Ui::lock, { note.getX() + 15.0f, note.getCentreY() - 9.0f, 18.0f, 18.0f }, Theme::accentText);
        Theme::label (g, T ("Copie anonymisée, sans audio ni chemins locaux."), note.withTrimmedLeft (44.0f).withTrimmedRight (8.0f), Theme::type (13.0f), Theme::sub);
    }

private:
    static constexpr int kSteps = 5;
    enum State { ok, check, broken };
    /** Une étape du trajet : clic pour aller la régler. */
    struct Step : juce::Button
    {
        Step() : juce::Button ("etape") { setMouseCursor (juce::MouseCursor::PointingHandCursor); setMouseClickGrabsKeyboardFocus (false); setHasFocusOutline (true); }
        void set (icons::Ui i, const juce::String& n, const juce::String& d, State s, const juce::String& word)
        {
            if (icon == i && name == n && detail == d && state == s && label == word) return;
            icon = i; name = n; detail = d; state = s; label = word;
            setTitle (n + ", " + word + ". " + d);
            repaint();
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 90.0f);
            const auto r = getLocalBounds().toFloat();
            if (hov > 0.0f) { g.setColour (Theme::panel2.withAlpha (hov)); g.fillRoundedRectangle (r.reduced (0.0f, 3.0f), 10.0f); }
            const auto c = state == ok ? Theme::green : Theme::orange;
            const auto dot = juce::Rectangle<float> (40.0f, 40.0f).withCentre ({ 28.0f, r.getCentreY() });
            g.setColour (Theme::panel.interpolatedWith (c, 0.13f));
            g.fillEllipse (dot);
            g.setColour (Theme::panel.interpolatedWith (c, 0.45f));
            g.drawEllipse (dot.reduced (0.5f), 1.0f);
            icons::draw (g, icon, dot.reduced (12.0f), c);
            const float right = r.getRight() - 40.0f, px = juce::jmax (180.0f, r.getWidth() - 141.0f);
            const float pw = pill (g, label, { px, r.getCentreY() - 12.0f, right - px, 24.0f }, c);
            juce::ignoreUnused (pw);
            Theme::label (g, name, { 64.0f, r.getCentreY() - 23.0f, px - 74.0f, 22.0f }, Theme::type (15.0f, 600), Theme::text);
            Theme::label (g, detail, { 64.0f, r.getCentreY() + 2.0f, px - 74.0f, 20.0f }, Theme::type (13.0f), Theme::sub);
            icons::draw (g, icons::Ui::chevronRight, { r.getRight() - 20.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }, hov > 0.0f ? Theme::text : Theme::sub);
        }
        icons::Ui icon = icons::Ui::none;
        juce::String name, detail, label;
        State state = ok;
    };

    void restart()
    {
        base = ctx.engine.getHealth();
        since = heardAt = juce::Time::getMillisecondCounterHiRes();
        clipped = 0;
        loudest = 0.0f;
        read();
    }

    void problem (const juce::String& t, const juce::String& a, const juce::String& button, icons::Ui icon, std::function<void()> fn)
    {
        if (trouble.isNotEmpty()) return;                        // le plus important d'abord
        trouble = t;
        advice = a;
        fix.setText (button);
        fix.setIcon (icon);
        fix.onClick = std::move (fn);
    }

    void read()
    {
        auto& e = ctx.engine;
        const auto h = e.getHealth();
        const double now = juce::Time::getMillisecondCounterHiRes();
        const auto gate = e.gate.read();
        const auto before = trouble;
        trouble = advice = {};
        const auto toAudio = [this] { ctx.goTo (3, "audio"); };

        // 1. Micro
        const auto micName = e.getWantedInput().isNotEmpty() ? e.getWantedInput() : T ("Aucun micro");
        const int ch = e.getMicChannelInUse();
        const auto micDetail = e.isInputRunning() ? kHz (h.inRate) + T (" · ") + (ch < 0 ? T ("mono") : ch == 1 ? T ("canal gauche") : ch == 2 ? T ("canal droit") : T ("les deux canaux")) : e.isInputMissing() ? T ("Débranché, repris dès qu'il revient") : T ("Fermé");
        const bool silent = e.isInputRunning() && now - heardAt > 12000.0, sat = clipped > 20;
        const bool loop = cables::isOtherEnd (e.getWantedInput(), e.getWantedOutput(), e.getInputNames());
        State micState = e.isInputRunning() ? (silent || sat || loop ? check : ok) : broken;

        // 3. Sortie (vérifiée avant le micro : sans elle, rien ne part)
        const bool out = e.isOutputRunning(), cable = cables::isCable (e.getWantedOutput());
        const bool installed = cables::isCable (e.getWantedOutput()) || ctx.audio.findCable().isNotEmpty();
        if (! installed && ! out) problem (T ("Aucun câble virtuel trouvé"), T ("C'est lui qui porte ta voix jusqu'à ton appel. L'assistant t'aide à installer VB-CABLE, gratuit."), T ("Ouvrir l'assistant"), icons::Ui::wand, [this] { if (ctx.openAssistant) ctx.openAssistant(); });
        else if (! out)          problem (T ("Câble virtuel indisponible"), T ("La diffusion est suspendue. Vérifie le câble, puis sélectionne à nouveau la sortie."), T ("Choisir la sortie"), icons::Ui::speaker, toAudio);
        else if (! cable)        problem (T ("Je ne connais pas cette sortie"), T ("Si c'est ton câble virtuel, dis-le-moi. Sinon, ta voix sort dans cet appareil et ton appel ne reçoit rien."), T ("Vérifier la sortie"), icons::Ui::speaker,
                                          [this] { juce::Component::SafePointer<DiagnosticSection> safe (this); askCable (ctx, ctx.engine.getWantedOutput(), [safe] { if (safe != nullptr) safe->read(); }); });
        if (loop)                        problem (T ("VoixLab s'écoute lui-même"), T ("Tu as choisi l'autre bout du câble comme micro. Prends ton vrai micro : celui du câble, c'est pour ton appli d'appel."), T ("Choisir le micro"), icons::Ui::mic, toAudio);
        else if (e.isInputMissing())     problem (T ("Micro débranché"), T ("VoixLab le reprendra tout seul dès qu'il revient. Tu peux aussi en choisir un autre."), T ("Choisir le micro"), icons::Ui::mic, toAudio);
        else if (! e.isInputRunning())   problem (T ("Micro fermé"), T ("Windows refuse de l'ouvrir. Vérifie l'accès au micro dans les paramètres de confidentialité, ou choisis-en un autre."), T ("Choisir le micro"), icons::Ui::mic, toAudio);
        else if (silent)                 problem (T ("Ton micro est silencieux"), T ("Rien reçu depuis plusieurs secondes. Parle un peu, et vérifie qu'il n'est pas coupé sur le casque ou dans Windows."), T ("Choisir le micro"), icons::Ui::mic, toAudio);
        const int cuts = h.callCuts - base.callCuts;
        if (cuts > 5) problem (T ("Coupures dans ta voix"), T ("Ton PC n'arrive pas toujours à suivre : ") + juce::String (cuts) + T (" trous depuis le début de l'observation. Le mode Studio prend plus de marge."), T ("Passer en Studio"), icons::Ui::timer, [this] { ctx.audio.setMode (AudioSetup::studio); restart(); });
        if (sat) problem (T ("Ton micro sature"), T ("Le son arrive déjà trop fort. Baisse le gain du micro, ou son volume dans Windows."), T ("Régler le gain"), icons::Ui::sliders, toAudio);

        steps[0]->set (icons::Ui::mic, micName, micDetail, micState, micState == ok ? "OK" : micState == check ? T ("À vérifier") : T ("Indisponible"));

        // 2. Traitement
        const auto st = CallStatus::read (ctx);
        auto detail = st.voice + (e.noise.enabled.load() ? T (" · nettoyage") : juce::String());
        detail << (gate.silent() ? T (" · silence général") : ! gate.voiceOpen() ? T (" · micro coupé") : juce::String());
        const bool heavy = h.micLoad > 0.7;
        steps[1]->set (icons::Ui::wand, T ("Traitement de la voix"), detail, heavy ? check : ok, heavy ? T ("Chargé") : "OK");
        steps[2]->set (icons::Ui::speaker, e.getWantedOutput().isEmpty() ? T ("Câble virtuel") : cables::friendly (e.getWantedOutput()), out ? kHz (h.outRate) + T (" · ") + juce::String (h.outBlock) + T (" échantillons") : T ("Aucune autre sortie sélectionnée"),
                       ! out ? broken : cable ? ok : check, ! out ? T ("Indisponible") : cable ? "OK" : T ("À vérifier"));

        // 4. Casque : ouvert, ou présent et prêt à l'emploi
        const auto phones = ctx.settings.getString ("monitor.device");
        const bool listening = e.monitorEnabled.load(), present = e.getOutputNames().contains (phones), same = phones == e.getWantedOutput();
        const bool phonesOk = present && ! same && (! listening || e.isMonitorRunning());
        if (! phonesOk) problem (T ("Écoute privée impossible"), same ? T ("Ton casque et la sortie de l'appel sont le même appareil. Choisis un vrai casque.") : T ("Ton casque est absent. Rebranche-le ou choisis une autre sortie privée."), T ("Choisir le casque"), icons::Ui::headphones, toAudio);
        steps[3]->set (icons::Ui::headphones, phones.isNotEmpty() ? phones : T ("Aucun casque"), ! present ? T ("Absent") : same ? T ("Même appareil que l'appel") : listening ? T ("Tu t'entends en ce moment") : T ("Écoute locale disponible"), phonesOk ? ok : check, phonesOk ? "OK" : T ("À vérifier"));
        steps[4]->set (icons::Ui::screen, T ("Appli d'appel"), T ("Choisis ") + ctx.audio.callMic(), check, T ("À vérifier"));

        const auto d = e.getDelay();
        const int secs = (int) ((now - since) / 1000.0);
        lines = { { T ("Délai vers la sortie"), d.known ? juce::String (juce::roundToInt (d.total())) + " ms" : T ("Indisponible") },
                  { T ("Tampon demandé"), e.getWantedBuffer() > 0 ? juce::String (e.getWantedBuffer()) + T (" échantillons") : T ("Celui du pilote") },
                  { T ("Tampon effectif en sortie"), h.outBlock > 0 ? juce::String (h.outBlock) + T (" échantillons") : T ("—") },
                  { T ("Coupures du casque"), listening ? juce::String (h.phoneCuts - base.phoneCuts) : T ("Écoute coupée") },
                  { T ("Recalages du casque"), listening ? juce::String (h.phoneResyncs - base.phoneResyncs) : T ("Écoute coupée") },
                  { T ("Durée d'observation"), (secs >= 60 ? juce::String (secs / 60) + " min " : juce::String()) + juce::String (secs % 60) + " s" } };
        fix.setVisible (trouble.isNotEmpty());
        if (trouble != before) resized();
        repaint();
    }

    void openStep (int i)
    {
        if (i == 1) ctx.goTo (0, {});
        else if (i == 4) AskDialog::ask (T ("Dans ton appli d'appel"), T ("Comme micro (ou périphérique d'entrée), choisis ") + ctx.audio.callMic() + "." + (cables::extraStep (ctx.engine.getWantedOutput()).isEmpty() ? juce::String() : "\n" + cables::extraStep (ctx.engine.getWantedOutput())) + T ("\nDans Discord, mets la suppression du bruit sur « Aucune » : sinon l'effet peut être pris pour du bruit.\n\nVoixLab ne peut pas vérifier ce réglage à ta place."), { { T ("Compris"), Look::primary, nullptr } }, icons::Ui::screen);
        else ctx.goTo (3, "audio");
    }

    void testPhones()
    {
        auto& ui = ctx.engine.uiSounds;
        const bool was = ui.enabled.exchange (true);
        ui.update();
        const bool ok2 = ui.getOutputName().isNotEmpty();
        if (ok2) ui.play (UiSound::hotkeyOn, 1.6f);
        ui.enabled = was;
        ctx.notify (ok2 ? T ("Son joué dans ton casque. Rien n'est parti dans l'appel.") : T ("Écoute privée impossible : ") + ui.getProblem() + ".", ! ok2);
    }

    void menu()
    {
        juce::PopupMenu m;
        m.addItem (1, T ("Rétablir les derniers réglages audio stables"), ctx.audio.hasStable());
        m.addItem (2, T ("Voir le journal technique"));
        m.addItem (3, T ("Copier aussi le nom des appareils"), true, withNames);
        juce::Component::SafePointer<DiagnosticSection> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (more), [safe] (int r)
        {
            if (safe == nullptr) return;
            auto& c = safe->ctx;
            if (r == 1) { const bool good = c.audio.restoreStable(); safe->restart(); c.notify (good ? T ("Derniers réglages stables rétablis.") : T ("Impossible de rouvrir ces appareils."), ! good); }
            if (r == 2) Dialog::show (std::make_unique<TextDialog> (T ("Journal technique"), c.audio.journal.getLines().isEmpty() ? T ("Rien à signaler.") : c.audio.journal.getLines().joinIntoString ("\n"), icons::Ui::history));
            if (r == 3) safe->withNames = ! safe->withNames;
        });
    }

    void copyReport()
    {
        const auto text = report (true, withNames);
        juce::SystemClipboard::copyTextToClipboard (text);
        const bool good = juce::SystemClipboard::getTextFromClipboard().contains ("VoixLab");
        ctx.notify (good ? T ("Diagnostic copié : colle-le où tu veux.") : T ("Windows a refusé la copie. Réessaie."), ! good);
    }

    /** Relevé complet. Sans les noms d'appareils (ils peuvent contenir un prénom), sauf demande. */
    juce::String report (bool withJournal, bool names) const
    {
        auto& e = ctx.engine;
        const auto h = e.getHealth();
        const auto d = e.getDelay();
        const auto g = e.gate.read();
        juce::StringArray t;
        t.add ("VoixLab " + appVersion() + T (" · diagnostic du ") + juce::Time::getCurrentTime().formatted ("%d/%m/%Y %H:%M"));
        t.add (juce::SystemStats::getOperatingSystemName() + (juce::SystemStats::isOperatingSystem64Bit() ? ", 64 bits" : ", 32 bits") + ", " + juce::String (juce::SystemStats::getNumCpus()) + T (" cœurs"));
        t.add (T ("Mode audio : ") + AudioSetup::nameOf (ctx.audio.getMode()) + T (" · pilote : ") + e.getDeviceType());
        t.add ({});
        auto dev = [names] (const juce::String& n) { return cables::isKnown (n) ? n : names ? n : cables::isCable (n) ? T ("(câble de l'utilisateur, nom masqué)") : T ("(nom masqué)"); };
        t.add (T ("Micro : ") + (e.isInputRunning() ? dev (e.getWantedInput()) + ", " + juce::String (juce::roundToInt (h.inRate)) + T (" Hz, bloc de ") + juce::String (h.inBlock) : e.isInputMissing() ? T ("débranché") : T ("fermé")));
        t.add (T ("Niveau le plus haut entendu : ") + (loudest > 0 ? fr (juce::Decibels::gainToDecibels (loudest), 1) + " dBFS" : T ("aucun")) + T (" · gain ") + fr (juce::Decibels::gainToDecibels (e.micGain.load()), 0) + " dB");
        t.add (T ("Sortie : ") + (e.isOutputRunning() ? dev (e.getWantedOutput()) + ", " + juce::String (juce::roundToInt (h.outRate)) + T (" Hz, tampon ") + juce::String (h.outBlock) + T (" (demandé : ") + (e.getWantedBuffer() > 0 ? juce::String (e.getWantedBuffer()) : T ("celui du pilote")) + ")" : e.isOutputMissing() ? T ("absente") : T ("fermée")));
        t.add (T ("Conversion de fréquence : ") + (h.inRate > 0 && h.outRate > 0 && std::abs (h.inRate - h.outRate) > 1.0 ? kHz (h.inRate) + T (" vers ") + kHz (h.outRate) : T ("aucune")));
        t.add (T ("Casque : ") + (e.isMonitorRunning() ? dev (e.getCurrentMonitorName()) + ", " + juce::String (juce::roundToInt (h.phoneRate)) + T (" Hz, tampon ") + juce::String (h.phoneBlock) : T ("écoute coupée")));
        t.add ({});
        t.add (T ("Coupures en cours : ") + (g.silent() ? T ("silence général") : ! g.voiceOpen() ? T ("micro coupé") : T ("aucune")));
        const auto st = CallStatus::read (ctx);
        const auto* mine = ctx.presets.find (ctx.presets.getActiveUid());               // le nom que tu as donné à une voix reste chez toi
        t.add (T ("Voix : ") + (mine != nullptr && ! names ? T ("une de mes voix (") + ctx.engine.voice.getEffect (juce::jmax (0, ctx.engine.voice.selected.load())).getName() + ")" : st.voice) + T (" · nettoyage : ") + (e.noise.enabled.load() ? T ("actif, ") + juce::String (juce::roundToInt (e.noise.latencyMs())) + " ms" : T ("coupé")));
        if (d.known)
        {
            t.add (T ("Délai estimé vers la sortie : ") + fr (d.total(), 1) + T (" ms  (micro ") + fr (d.capture, 1) + T (", nettoyage ") + fr (d.noise, 1) + T (", effet ") + fr (d.effect, 1) + T (", réserve ") + fr (d.safety, 1) + T (", sortie ") + fr (d.output, 1) + ")");
            if (d.wanted > 0) t.add (T ("Retard voulu par l'effet, en plus : ") + fr (d.wanted, 0) + " ms");
            t.add (T ("(Estimation d'après les appareils ouverts. Le délai de Discord ou d'Internet n'est pas compté.)"));
        }
        else t.add (T ("Délai : indisponible, un appareil est fermé."));
        t.add (T ("Calcul de la voix : ") + fr (h.micLoad * 100.0, 1) + T (" % du temps disponible · sons et mélange : ") + fr (h.outLoad * 100.0, 1) + T (" % · blocs en retard : ") + juce::String (h.late));
        t.add (T ("Pendant l'observation (") + juce::String ((int) ((juce::Time::getMillisecondCounterHiRes() - since) / 1000.0)) + T (" s) : ") + juce::String (h.callCuts - base.callCuts) + T (" coupures de la voix, ") + juce::String (h.phoneCuts - base.phoneCuts) + T (" coupures et ") + juce::String (h.phoneResyncs - base.phoneResyncs) + T (" recalages du casque"));
        t.add (T ("Sons en cours : ") + juce::String (e.sounds.countPlaying()));
        if (withJournal)
        {
            t.add ({});
            t.add (T ("Derniers événements"));
            const auto& j = ctx.audio.journal.getLines();
            for (int i = juce::jmax (0, j.size() - 15); i < j.size(); ++i)
            {
                auto l = j[i];
                if (! names)
                {
                    // Un appareil porte souvent le prénom de quelqu'un (« AirPods de… ») : aucun nom ne sort, même celui d'un appareil d'avant
                    juce::StringArray known { e.getWantedInput(), e.getWantedOutput(), ctx.settings.getString ("monitor.device") };
                    known.addArray (e.getInputNames());
                    known.addArray (e.getOutputNames());
                    for (auto& n : known) if (n.isNotEmpty() && ! cables::isKnown (n)) l = l.replace (n, T ("(nom masqué)"));
                    juce::String safe;
                    for (auto rest = l; rest.isNotEmpty();)
                    {
                        const int a = rest.indexOf (T ("« ")), b = a >= 0 ? rest.indexOf (a, T (" »")) : -1;
                        if (b < 0) { safe << rest; break; }
                        const auto inside = rest.substring (a + 2, b);
                        safe << rest.substring (0, a) << (cables::isKnown (inside) || inside == T ("(nom masqué)") ? rest.substring (a, b + 2) : T ("(nom masqué)"));
                        rest = rest.substring (b + 2);
                    }
                    l = safe;
                }
                t.add ("  " + l);
            }
        }
        return t.joinIntoString ("\n");
    }

    FlatButton copy { T ("Copier le diagnostic"), icons::Ui::copy, Look::primary }, again { T ("Actualiser"), icons::Ui::reset }, test { {}, icons::Ui::headphones }, more { {}, icons::Ui::more };
    FlatButton fix, all { T ("Tout voir"), icons::Ui::none, Look::link };
    juce::OwnedArray<Step> steps;
    juce::Rectangle<int> banner, path, measures;
    juce::String trouble, advice;
    std::vector<std::pair<juce::String, juce::String>> lines;
    AudioEngine::Health base;
    double since = 0, heardAt = 0;
    float loudest = 0.0f;
    int clipped = 0, tick = 0;
    bool withNames = false;
};

//==============================================================================
/** Réglages > Mises à jour. */
class UpdateSection : public SettingsSection
{
public:
    explicit UpdateSection (AppContext& c) : SettingsSection (c, T ("Mises à jour")),
        periodic (T ("Vérifier périodiquement"), T ("Signaler les nouvelles versions sans interrompre une session."), [this] (bool on) { ctx.settings.set ("update.check", on); }),
        automatic (T ("Installer automatiquement à la fermeture"), T ("Uniquement après vérification de la mise à jour et fermeture complète de VoixLab."), [this] (bool on) { ctx.settings.set ("update.auto", on); ctx.updates.automatic = on; ctx.updates.installOnExit = on && ctx.updates.isInstallable(); refresh(); })
    {
        verify.setFontSize (13.0f);
        verify.onClick = [this] { ctx.updates.check ({}); repaint(); };
        tools = { &verify };
        notes.onClick = [this] { Dialog::show (std::make_unique<TextDialog> (T ("Notes de version"), ctx.updates.getLast().notes.isNotEmpty() ? ctx.updates.getLast().notes : T ("Pas de notes pour cette version."), icons::Ui::info)); };
        later.onClick = [this] { ctx.settings.set ("update.skip", ctx.updates.getLast().version); ctx.notify (T ("D'accord. Je te préviendrai à la version suivante."), false); };
        page.onClick = [this] { const auto u = ctx.updates.getLast().url; juce::URL (u.isNotEmpty() ? u : juce::String (UpdateChecker::kProjectPage)).launchInDefaultBrowser(); };
        download.onClick = [this] { fetch(); };
        for (auto* b : { &notes, &later, &download, &page }) { b->setFontSize (13.0f); addChildComponent (*b); }
        addAndMakeVisible (periodic);
        addAndMakeVisible (automatic);
        refresh();
    }

    void refresh() override
    {
        periodic.set (ctx.settings.getBool ("update.check", false));
        const bool can = ctx.updates.canInstall();
        automatic.setEnabled (can);
        automatic.set (can && ctx.settings.getBool ("update.auto", false));
        automatic.setNote (can ? T ("Uniquement après vérification de la mise à jour et fermeture complète de VoixLab.") : T ("Bientôt : il faut d'abord que les versions publiées soient signées. Le téléchargement marche déjà."));
        version = -1;
        sync();
    }

    void sync() override
    {
        const int v = ctx.updates.getChangeCount();
        if (v == version && ! ctx.updates.isBusy()) return;
        version = v;
        const auto& r = ctx.updates.getLast();
        const auto s = ctx.updates.getState();
        const bool busy = ctx.updates.isBusy();
        verify.setEnabled (! busy);
        notes.setVisible (r.newer);
        later.setVisible (r.newer && s != UpdateChecker::State::downloading);
        page.setVisible (! r.newer);
        download.setVisible (r.newer);
        download.setEnabled (s != UpdateChecker::State::checking);
        const bool install = ctx.updates.isInstallable(), planned = install && ctx.updates.installOnExit;
        download.setText (s == UpdateChecker::State::downloading ? T ("Annuler") : planned ? T ("Ne plus installer") : install ? T ("Installer à la fermeture") : s == UpdateChecker::State::ready ? T ("Montrer le fichier") : T ("Télécharger"));
        download.setIcon (s == UpdateChecker::State::downloading || planned ? icons::Ui::close : install ? icons::Ui::check : s == UpdateChecker::State::ready ? icons::Ui::folder : icons::Ui::download);
        resized();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        cardA = r.removeFromTop (284);
        r.removeFromTop (18);
        cardB = r.removeFromTop (212);
        auto row = cardA.reduced (24, 0).withTop (cardA.getY() + 219).withHeight (40);
        notes.setBounds (row.withWidth (205));
        page.setBounds (row.withWidth (205));
        download.setBounds (row.removeFromRight (202));
        row.removeFromRight (13);
        later.setBounds (row.removeFromRight (147));
        periodic.setBounds (cardB.getX() + 24, cardB.getY() + 65, cardB.getWidth() - 48, OptionRow::height);
        automatic.setBounds (cardB.getX() + 24, cardB.getY() + 141, cardB.getWidth() - 48, OptionRow::height);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& r = ctx.updates.getLast();
        using S = UpdateChecker::State;
        const auto s = ctx.updates.getState();
        const auto title = s == S::checking ? T ("Vérification en cours…") : r.newer ? T ("Nouvelle version disponible") : r.ok && r.ahead ? T ("Ta version est en avance") : r.ok ? T ("VoixLab est à jour") : r.nothing ? T ("Aucune version publiée") : r.error.isNotEmpty() ? T ("Vérification impossible") : T ("Ta version");
        card (g, cardA, icons::Ui::cloud, title);
        card (g, cardB, icons::Ui::gear, T ("Préférences"));
        Theme::rule (g, (float) cardB.getX() + 24.0f, (float) cardB.getRight() - 24.0f, (float) cardB.getY() + 127.0f);
        const float x = (float) cardA.getX() + 24.0f, w = (float) cardA.getWidth() - 48.0f, y = (float) cardA.getY();
        const auto big = Theme::type (25.0f, 700);
        const auto name = "VoixLab " + (r.newer ? r.version : appVersion());
        Theme::label (g, name, { x, y + 75.0f, w, 34.0f }, big, juce::Colours::white);
        pill (g, T ("Canal stable"), { x + Theme::widthOf (big, name) + 38.0f, y + 81.0f, 120.0f, 24.0f }, Theme::accentText);
        const auto last = ctx.settings.getString ("update.last").getLargeIntValue();
        auto info = r.newer ? T ("Version installée  ") + appVersion() + (r.size > 0 ? T ("     /     Téléchargement  ") + soundtext::size (r.size) : juce::String())
                  : last > 0 ? T ("Dernière vérification le ") + juce::Time (last).formatted ("%d/%m/%Y") + T (" à ") + juce::Time (last).formatted ("%H:%M") : T ("Aucune vérification pour l'instant");
        Theme::label (g, info, { x, y + 119.0f, w, 22.0f }, Theme::type (14.0f), Theme::sub);
        const auto body = s == S::downloading ? T ("Téléchargement…  ") + juce::String (juce::roundToInt (ctx.updates.getProgress() * 100.0f)) + " %"
                        : ctx.updates.isInstallable() ? (ctx.updates.installOnExit ? T ("Prête : elle s'installera quand tu fermeras complètement VoixLab. L'ancienne version reste à côté.") : T ("Signée, vérifiée et essayée sur ce PC. Elle peut s'installer quand tu fermeras VoixLab."))
                        : s == S::ready ? T ("Fichier vérifié, rangé dans Téléchargements. Ferme VoixLab, puis remplace l'ancien VoixLab.exe par le nouveau.")
                        : ctx.updates.getDownloadError().isNotEmpty() ? ctx.updates.getDownloadError()
                        : r.newer ? firstLine (r.notes) : r.error.isNotEmpty() ? r.error : r.ahead ? T ("Elle est plus récente que la dernière version publiée (") + r.version + ")." : r.ok ? T ("Tu as la dernière version publiée.") : T ("VoixLab lit seulement la page publique du projet. Rien n'est envoyé.");
        Theme::paragraph (g, body, juce::Rectangle<float> (x, y + 154.0f, w, 44.0f), Theme::type (14.0f), ctx.updates.getDownloadError().isNotEmpty() || (r.error.isNotEmpty() && ! r.newer) ? Theme::orange : Theme::text, juce::Justification::topLeft, 2, 1.0f);
        if (s == S::downloading)
        {
            const auto bar = juce::Rectangle<float> (x, y + 186.0f, w, 5.0f);
            g.setColour (Theme::panel3);
            g.fillRoundedRectangle (bar, 2.5f);
            g.setColour (Theme::accent);
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (5.0f, bar.getWidth() * ctx.updates.getProgress())), 2.5f);
        }
    }

private:
    static juce::String firstLine (const juce::String& notes)
    {
        for (auto& l : juce::StringArray::fromLines (notes))
            if (const auto t = l.trimCharactersAtStart ("#*-> ").trim(); t.length() > 12) return t.length() > 180 ? t.substring (0, 178) + T ("…") : t;
        return T ("Lis les notes de version pour voir ce qui change.");
    }
    void fetch()
    {
        using S = UpdateChecker::State;
        if (ctx.updates.getState() == S::downloading) { ctx.updates.cancelDownload(); return; }
        if (ctx.updates.isInstallable()) { ctx.updates.installOnExit = ! ctx.updates.installOnExit; refresh(); return; }
        if (ctx.updates.getState() == S::ready) { ctx.updates.getDownloadedFile().revealToUser(); return; }
        if (! ctx.updates.canDownload()) { page.onClick(); return; }
        ctx.updates.download();
    }

    juce::Rectangle<int> cardA, cardB;
    FlatButton verify { T ("Vérifier maintenant"), icons::Ui::reset };
    FlatButton notes { T ("Notes de version"), icons::Ui::info }, later { T ("Plus tard") }, download { T ("Télécharger"), icons::Ui::download, Look::primary }, page { T ("Page du projet"), icons::Ui::external };
    OptionRow periodic, automatic;
    int version = -1;
};
} // namespace

std::unique_ptr<SettingsSection> makeDiagnosticSection (AppContext& c) { return std::make_unique<DiagnosticSection> (c); }
std::unique_ptr<SettingsSection> makeUpdateSection (AppContext& c)     { return std::make_unique<UpdateSection> (c); }

//==============================================================================
namespace
{
/** Réglages > Mini-fenêtre (et ce que VoixLab fait en arrière-plan). */
class MiniSection : public SettingsSection
{
public:
    explicit MiniSection (AppContext& c) : SettingsSection (c, T ("Mini-fenêtre")),
        show (T ("Afficher la mini-fenêtre"), T ("Par-dessus ton jeu, sans lui prendre le clavier."), [this] (bool on) { set ("mini.on", on); }),
        lock (T ("Verrouiller la position"), T ("Elle ne bouge plus quand tu la fais glisser."), [this] (bool on) { set ("mini.lock", on); }),
        through (T ("Laisser passer les clics"), T ("Tes clics la traversent. À couper ici ou avec sa touche."), [this] (bool on) { set ("mini.through", on); }),
        start (T ("Lancer avec Windows"), T ("Discrètement, prêt pour ton premier appel."), [this] (bool on) { if (! sysint::setStartsWithWindows (on)) { start.set (sysint::startsWithWindows()); ctx.notify (T ("Windows a refusé ce changement."), true); } }),
        tray (T ("Rester près de l'horloge"), T ("Fermer la fenêtre ne coupe pas ta voix."), [this] (bool on) { ctx.settings.set ("win.tray", on); if (ctx.applyWindowSettings) ctx.applyWindowSettings(); }),
        alpha (T ("Opacité"), {}, {}, [] (float v) { return juce::String (55 + juce::roundToInt (v * 45.0f)) + " %"; }, Theme::accentText, 1.0f, 46),
        keyShow (c.hotkeys, actions::mini, T ("L'afficher ou la cacher")), keyThrough (c.hotkeys, actions::miniClicks, T ("Laisser passer les clics"))
    {
        reset.setFontSize (13.0f);
        reset.onClick = [this] { for (auto* k : { "mini.pos", "mini.screen", "mini.corner", "mini.scale", "mini.alpha", "mini.lock", "mini.through" }) ctx.settings.remove (k); ctx.applyMini(); refresh(); ctx.notify (T ("Mini-fenêtre remise en haut à droite."), false); };
        tools = { &reset };
        view.setItems ({ T ("Discrète"), T ("Dépliée") });
        view.onChange = [this] (int i) { set ("mini.view", i); };
        when.setItems ({ T ("Toujours"), T ("Après une action") });
        when.onChange = [this] (int i) { set ("mini.show", i); };
        for (auto name : { "Là où je la pose", "En haut à gauche", "En haut à droite", "En bas à gauche", "En bas à droite" }) corner.addItem (T (name), corner.getNumItems() + 1);
        corner.setTitle (T ("Position de la mini-fenêtre"));
        for (int n : { 2, 4, 8, 15 }) delay.addItem (juce::String (n) + " s", n);
        delay.setTitle (T ("Durée d'affichage après une action"));
        delay.onChange = [this] { set ("mini.delay", delay.getSelectedId()); };
        screen.setTitle (T ("Écran de la mini-fenêtre"));
        screen.onChange = [this]
        {
            const auto& all = juce::Desktop::getInstance().getDisplays().displays;
            const int i = screen.getSelectedId() - 1;
            if (! juce::isPositiveAndBelow (i, all.size())) return;
            if (ctx.settings.getInt ("mini.corner", 2) == 0) ctx.settings.set ("mini.corner", 2);        // posée à la main sur l'ancien écran
            set ("mini.screen", all[i].totalArea.getPosition().toString());
            refresh();
        };
        corner.onChange = [this] { set ("mini.corner", corner.getSelectedId() - 1); };
        alpha.onChange = [this] (float v) { set ("mini.alpha", 0.55f + 0.45f * v); };
        for (auto* k : { &keyShow, &keyThrough }) k->onChanged = [this] { ctx.saveHotkeys(); };
        for (auto* w : std::initializer_list<juce::Component*> { &show, &view, &when, &delay, &screen, &corner, &alpha, &lock, &through, &keyShow, &keyThrough, &start, &tray }) addAndMakeVisible (w);
        refresh();
    }

    void refresh() override
    {
        auto& s = ctx.settings;
        show.set (s.getBool ("mini.on", false));
        view.setSelected (s.getInt ("mini.view", 0));
        when.setSelected (s.getInt ("mini.show", 0));
        corner.setSelectedId (juce::jlimit (0, 4, s.getInt ("mini.corner", 2)) + 1, juce::dontSendNotification);
        delay.setSelectedId (s.getInt ("mini.delay", 4), juce::dontSendNotification);
        delay.setVisible (s.getInt ("mini.show", 0) == 1);
        const auto& all = juce::Desktop::getInstance().getDisplays().displays;
        const auto* now = MiniWindow::screenOf (s);
        screen.clear (juce::dontSendNotification);
        for (int i = 0; i < all.size(); ++i) { screen.addItem (T ("Écran ") + juce::String (i + 1), i + 1); if (&all.getReference (i) == now) screen.setSelectedId (i + 1, juce::dontSendNotification); }
        screen.setVisible (all.size() > 1);
        alpha.setValue ((juce::jlimit (0.55f, 1.0f, s.getFloat ("mini.alpha", 1.0f)) - 0.55f) / 0.45f);
        lock.set (s.getBool ("mini.lock", false));
        through.set (s.getBool ("mini.through", false));
        start.setEnabled (sysint::canStartWithWindows());
        start.set (sysint::startsWithWindows());
        tray.set (s.getBool ("win.tray", false));
        seen = state();
    }
    void sync() override { if (state() != seen) refresh(); }                 // déplacée ou réglée depuis la mini-fenêtre elle-même

    int idealHeight (int w) const override { return w < 760 ? 514 + 16 + 200 + 16 + 298 : 514; }

    void resized() override
    {
        auto r = getLocalBounds();
        if (r.getWidth() < 760) { cardA = r.removeFromTop (514); r.removeFromTop (16); cardB = r.removeFromTop (200); r.removeFromTop (16); cardC = r.removeFromTop (298); }
        else { cardA = r.removeFromLeft (juce::roundToInt ((float) r.getWidth() * 0.5559f)).withHeight (514); r.removeFromLeft (18); cardB = r.removeFromTop (200); r.removeFromTop (16); cardC = r.removeFromTop (298); }
        const int x = cardA.getX() + 24, w = cardA.getWidth() - 48, y = cardA.getY(), field = juce::jmin (300, w * 3 / 5);
        show.setBounds (x, y + 56, w, OptionRow::height);
        view.setBounds (x + w - field, y + 130, field, 42);
        when.setBounds (x + w - field, y + 182, field, 42);
        const int side = juce::jlimit (76, 96, w - field - 88);
        delay.setBounds (x + w - field - side - 10, y + 183, side, 40);
        screen.setBounds (x + w - field - side - 10, y + 236, side, 40);
        corner.setBounds (x + w - field, y + 236, field, 40);
        alpha.setBounds (x, y + 292, w, 46);
        lock.setBounds (x, y + 356, w, OptionRow::height);
        through.setBounds (x, y + 428, w, OptionRow::height);
        keyShow.setBounds (cardB.getX() + 24, cardB.getY() + 70, cardB.getWidth() - 48, 40);
        keyThrough.setBounds (cardB.getX() + 24, cardB.getY() + 130, cardB.getWidth() - 48, 40);
        start.setBounds (cardC.getX() + 24, cardC.getY() + 56, cardC.getWidth() - 48, OptionRow::height);
        tray.setBounds (cardC.getX() + 24, cardC.getY() + 124, cardC.getWidth() - 48, OptionRow::height);
    }

    void paint (juce::Graphics& g) override
    {
        card (g, cardA, icons::Ui::pop, T ("Mini-fenêtre"));
        card (g, cardB, icons::Ui::keyboard, T ("Ses touches"));
        card (g, cardC, icons::Ui::power, T ("En arrière-plan"));
        const float x = (float) cardA.getX() + 24.0f, w = (float) cardA.getWidth() - 48.0f, y = (float) cardA.getY();
        const auto f = Theme::type (14.0f, 600);
        Theme::rule (g, x, x + w, y + 119.0f);
        Theme::label (g, T ("Vue"), { x, y + 140.0f, 150.0f, 22.0f }, f, Theme::text);
        Theme::label (g, T ("Affichage"), { x, y + 192.0f, 150.0f, 22.0f }, f, Theme::text);
        Theme::label (g, T ("Position"), { x, y + 245.0f, 150.0f, 22.0f }, f, Theme::text);
        Theme::rule (g, x, x + w, y + 350.0f);
        Theme::rule (g, x, x + w, y + 420.0f);
        Theme::rule (g, (float) cardB.getX() + 24.0f, (float) cardB.getRight() - 24.0f, (float) cardB.getY() + 120.0f);
        Theme::rule (g, (float) cardC.getX() + 24.0f, (float) cardC.getRight() - 24.0f, (float) cardC.getY() + 118.0f);
        const auto note = juce::Rectangle<float> ((float) cardC.getX() + 22.0f, (float) cardC.getBottom() - 100.0f, (float) cardC.getWidth() - 44.0f, 80.0f);
        g.setColour (Theme::panel2);
        g.fillRoundedRectangle (note, 9.0f);
        icons::draw (g, icons::Ui::info, { note.getX() + 15.0f, note.getY() + 15.0f, 17.0f, 17.0f }, Theme::accentText);
        Theme::paragraph (g, T ("Elle se voit en fenêtré ou en plein écran sans bordure. En plein écran exclusif, Windows la cache, mais tes sons et tes touches marchent toujours."), note.withTrimmedLeft (44.0f).withTrimmedRight (12.0f), Theme::type (13.0f), Theme::sub, juce::Justification::centredLeft, 4, 1.0f);
    }

private:
    void set (const char* key, const juce::var& v)
    {
        ctx.settings.set (key, v);
        ctx.applyMini();
        delay.setVisible (ctx.settings.getInt ("mini.show", 0) == 1);
        seen = state();
    }
    juce::String state() const
    {
        juce::String t;
        for (auto* k : { "mini.on", "mini.view", "mini.show", "mini.delay", "mini.screen", "mini.corner", "mini.alpha", "mini.lock", "mini.through", "win.tray" }) t << ctx.settings.getString (k) << "|";
        return t;
    }
    juce::Rectangle<int> cardA, cardB, cardC;
    FlatButton reset { T ("Position par défaut"), icons::Ui::reset };
    OptionRow show, lock, through, start, tray;
    Segments view, when;
    ListComboBox corner, delay, screen;
    ParamSlider alpha;
    HotkeyButton keyShow, keyThrough;
    juce::String seen;
};
} // namespace

std::unique_ptr<SettingsSection> makeMiniSection (AppContext& c) { return std::make_unique<MiniSection> (c); }
