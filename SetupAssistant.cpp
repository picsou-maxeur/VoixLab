#include "SetupAssistant.h"
#include "SettingsPage.h"
#include "../Cables.h"
#include "Shell.h"
#include "../SystemIntegration.h"
#include <BinaryData.h>

using Look = FlatButton::Look;

namespace
{
struct StepText { const char* name; const char* title; const char* text; };
const StepText kSteps[] = {
    { "Ton micro",            "Choisir ton micro",    "Prends ton vrai micro, pas le câble. Parle : la barre doit bouger." },
    { "La sortie de l'appel", "Configurer la sortie", "Le câble virtuel transporte ta voix et tes sons vers ton appel." },
    { "Ton casque",           "Choisir ton casque",   "Tu y entendras tes essais et tes pré-écoutes. Les autres, jamais." },
    { "Essai privé",          "T'écouter en privé",   "Dis une phrase avec la voix choisie. Rien ne part dans l'appel." },
};
}

/** Étape dans la colonne de gauche. */
struct SetupAssistant::StepButton : juce::Button
{
    explicit StepButton (int i) : juce::Button (T (kSteps[i].name)), index (i) { setTitle (T (kSteps[i].name)); setMouseCursor (juce::MouseCursor::PointingHandCursor); setMouseClickGrabsKeyboardFocus (false); setHasFocusOutline (true); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto dot = juce::Rectangle<float> (32.0f, 32.0f).withCentre ({ 18.0f, r.getCentreY() });
        g.setColour (current ? Theme::accent : done ? Theme::panel.interpolatedWith (Theme::green, 0.36f) : juce::Colour (0xff302b49));
        g.fillEllipse (dot);
        if (done && ! current) icons::draw (g, icons::Ui::check, dot.reduced (8.5f), Theme::on.text);
        else Theme::label (g, juce::String (index + 1), dot, Theme::type (14.0f, 600), current ? juce::Colours::white : Theme::sub, juce::Justification::centred);
        Theme::label (g, T (kSteps[index].name), r.withTrimmedLeft (53.0f), Theme::type (16.0f, current ? 600 : 400), current ? juce::Colours::white : over ? Theme::text : Theme::sub);
    }
    int index;
    bool current = false, done = false;
};

SetupAssistant::SetupAssistant (AppContext& c) : ctx (c)
{
    setTitle (T ("Assistant de configuration"));
    setWantsKeyboardFocus (true);
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    for (int i = 0; i < numSteps; ++i)
    {
        auto* b = steps.add (new StepButton (i));
        b->onClick = [this, i] { show (i); };
        addAndMakeVisible (b);
    }
    micBox.getProperties().set ("glyph", (int) voixlab_art::Id::iMic);
    outBox.getProperties().set ("glyph", (int) voixlab_art::Id::iVol);
    phonesBox.getProperties().set ("glyph", (int) voixlab_art::Id::iListen);
    micBox.setTitle (T ("Micro"));
    outBox.setTitle (T ("Sortie vers l'appel"));
    phonesBox.setTitle (T ("Casque"));
    micBox.onChange = [this] { heard = 0; ctx.audio.setInput (micBox.getText()); };
    outBox.onChange = [this]
    {
        juce::Component::SafePointer<SetupAssistant> safe (this);
        askCable (ctx, outBox.getText(), [safe] { if (safe != nullptr) { safe->fill(); safe->show (safe->step); } });
    };
    phonesBox.onChange = [this] { ctx.audio.setHeadset (phonesBox.getText()); };
    autoGain.onClick = [this] { if (! ctx.engine.isInputRunning()) { say (T ("Le micro n'est pas ouvert."), Theme::orange); return; } finder.start(); };
    guide.onClick = [] { juce::URL ("https://vb-audio.com/Cable/").launchInDefaultBrowser(); };
    rescan.onClick = [this] { ctx.engine.checkDevices(); ctx.audio.useCable(); fill(); show (step); };
    beep.getProperties().set ("noClickSound", true);
    beep.onClick = [this]
    {
        auto& ui = ctx.engine.uiSounds;
        const bool was = ui.enabled.exchange (true);         // même si les sons de confirmation sont coupés
        ui.update();
        const bool ok = ui.getOutputName().isNotEmpty();
        if (ok) ui.play (UiSound::hotkeyOn, 1.6f);
        ui.enabled = was;
        say (ok ? T ("Tu as entendu deux petites notes ? C'est bon.") : T ("Impossible : ") + ui.getProblem() + ".", ok ? Theme::on.text : Theme::orange);
    };
    record.onClick = [this]
    {
        if (trial == nullptr) trial = std::make_unique<Trial> (ctx.engine);
        if (trial->getState() == Trial::State::recording) { trial->finish(); return; }
        played = false;
        trial->setLoop (false);
        trial->setVoice (Trial::a, ctx.presets.capture ({}));
        if (const auto why = trial->record (5.0); why.isNotEmpty()) say (why, Theme::orange);
    };
    replay.getProperties().set ("noClickSound", true);
    replay.onClick = [this] { if (trial == nullptr) return; if (trial->isPlaying()) trial->stop(); else if (const auto why = trial->play (ctx.engine.voice.enabled.load() ? Trial::a : Trial::original); why.isNotEmpty()) say (why, Theme::orange); };
    updates.onClick = [this] { ctx.settings.set ("update.check", updates.getToggleState()); };
    startup.onClick = [this] { if (! sysint::setStartsWithWindows (startup.getToggleState())) startup.setToggleState (sysint::startsWithWindows(), juce::dontSendNotification); };
    back.onClick = [this] { show (step - 1); };
    next.onClick = [this] { if (step + 1 >= numSteps) close(); else show (step + 1); };
    skip.onClick = [this] { if (step == cable && ! cableReady()) show (step + 1); else close(); };
    for (auto* b : { &guide, &rescan, &beep, &autoGain }) b->setFontSize (13.0f);
    for (auto* w : std::initializer_list<juce::Component*> { &micBox, &outBox, &phonesBox, &meter, &autoGain, &guide, &rescan, &beep, &record, &replay, &updates, &startup }) addChildComponent (w);
    for (auto* b : { &back, &skip, &next }) addAndMakeVisible (b);
}

SetupAssistant::~SetupAssistant() { stopTimer(); }
bool SetupAssistant::cableReady() const { return ctx.engine.isOutputRunning() && cables::isCable (ctx.engine.getCurrentOutputName()); }
void SetupAssistant::say (const juce::String& m, juce::Colour c) { if (m == message && c == ink) return; message = m; ink = c; repaint(); }

void SetupAssistant::open (int s)
{
    ctx.audio.useCable();
    sawLast = false;
    updates.setToggleState (ctx.settings.getBool ("update.check", true), juce::dontSendNotification);
    startup.setToggleState (sysint::startsWithWindows(), juce::dontSendNotification);
    startup.setEnabled (sysint::canStartWithWindows());
    setVisible (true);
    toFront (true);
    step = -1;
    show (s);
    anim::fadeIn (*this, 220.0f, 0.0f);
    startTimerHz (30);
}

void SetupAssistant::close()
{
    stopTimer();
    trial = nullptr;                                     // ta voix revient dans l'appel (si rien d'autre ne la coupe)
    ctx.settings.set ("setup.done", true);
    if (sawLast) ctx.settings.set ("update.check", updates.getToggleState());        // proposé coché, mais seulement si tu l'as vu
    setVisible (false);
    if (onClosed) onClosed();
}

bool SetupAssistant::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (k == juce::KeyPress::returnKey && next.isEnabled()) { next.triggerClick(); return true; }
    return false;
}

void SetupAssistant::fill()
{
    // Les appareils attendus d'abord ; les autres dessous, sous leur titre (rest vide : ils ne sont pas proposés)
    auto put = [] (juce::ComboBox& box, const juce::StringArray& names, const juce::String& current, bool wantCables, const juce::String& rest, const std::function<bool (const juce::String&)>& never = {})
    {
        box.clear (juce::dontSendNotification);
        int id = 1;
        for (const bool second : { false, true })
        {
            if (second && rest.isEmpty()) break;
            bool headed = false;
            for (auto& n : names)
            {
                if (cables::isCable (n) != (wantCables != second) || (never && never (n))) continue;
                if (second && ! headed) { box.addSectionHeading (rest); headed = true; }
                box.addItem (n, id);
                if (n == current) box.setSelectedId (id, juce::dontSendNotification);
                ++id;
            }
        }
    };
    // Le micro du câble choisi ne doit jamais servir de micro à VoixLab : le son tournerait en rond
    put (micBox, ctx.engine.getInputNames(), ctx.engine.getWantedInput(), false, T ("Micros virtuels"),
         [this] (const juce::String& n) { return cables::isOtherEnd (n, ctx.engine.getWantedOutput(), ctx.engine.getInputNames()); });
    put (outBox, ctx.engine.getOutputNames(), ctx.engine.getWantedOutput(), true, T ("Autres sorties"));
    put (phonesBox, ctx.engine.getOutputNames(), ctx.settings.getString ("monitor.device"), false, {});
    outBox.setTextWhenNothingSelected (T ("Choisir ton câble virtuel"));
    outBox.setTextWhenNoChoicesAvailable (T ("Aucune sortie"));
}

void SetupAssistant::show (int s)
{
    s = juce::jlimit (0, (int) numSteps - 1, s);
    const bool changed = s != step;
    if (changed && step == essay) trial = nullptr;
    step = s;
    sawLast = sawLast || step == essay;
    if (changed) { message = {}; heard = 0; fill(); }
    for (int i = 0; i < steps.size(); ++i) { steps[i]->current = i == step; steps[i]->done = i < step && (i == mic ? ctx.engine.isInputRunning() : i == cable ? cableReady() : ctx.settings.getString ("monitor.device").isNotEmpty()); steps[i]->repaint(); }
    for (auto* w : std::initializer_list<juce::Component*> { &micBox, &meter, &autoGain }) w->setVisible (step == mic);
    for (auto* w : std::initializer_list<juce::Component*> { &outBox, &guide, &rescan }) w->setVisible (step == cable);
    for (auto* w : std::initializer_list<juce::Component*> { &phonesBox, &beep }) w->setVisible (step == phones);
    for (auto* w : std::initializer_list<juce::Component*> { &record, &replay, &updates, &startup }) w->setVisible (step == essay);
    back.setVisible (step > 0);
    next.setText (step + 1 >= numSteps ? T ("Terminer") : T ("Suivant"));
    next.setIcon (step + 1 >= numSteps ? icons::Ui::check : icons::Ui::chevronRight);
    next.setEnabled (step != cable || cableReady());
    next.setLook (next.isEnabled() ? Look::primary : Look::normal);
    skip.setText (step == cable && ! cableReady() ? T ("Continuer sans diffuser") : T ("Fermer l'assistant"));
    skip.setVisible (step + 1 < numSteps);
    resized();
    repaint();
    if (isShowing() && ! hasKeyboardFocus (true)) grabKeyboardFocus();
}

void SetupAssistant::timerCallback()
{
    ++tick;
    if (step == mic)
    {
        const float pk = ctx.engine.takeMicPeakForSetup();
        meter.push (pk, 1.0f);
        if (pk > 0.02f) ++heard;
        if (finder.isRunning())
        {
            autoGain.setText (T ("Parle…  ") + juce::String (finder.secondsLeft()));
            if (finder.feed (pk, ctx.engine.micGain.load()))
            {
                autoGain.setText (T ("Régler mon niveau"));
                if (finder.found()) { ctx.engine.micGain = juce::Decibels::decibelsToGain (finder.getDb()); ctx.settings.set ("mic.gain", finder.getDb()); say (T ("Niveau réglé. Tu peux continuer."), Theme::on.text); }
                else say (T ("Je ne t'ai pas entendu. Recommence en parlant."), Theme::orange);
            }
            else say (T ("Parle normalement, comme avec tes amis…"), Theme::sub);
        }
        else if (! ctx.engine.isInputRunning()) say (T ("Micro fermé : choisis-en un dans la liste."), Theme::orange);
        else if (heard > 8 && message.isEmpty()) say (T ("Je t'entends !"), Theme::on.text);
        else if (heard == 0 && tick % 150 == 149) say (T ("Rien pour l'instant. Parle, ou essaie un autre micro."), Theme::orange);
    }
    if (step == cable && tick % 45 == 0)
    {
        const bool was = next.isEnabled();
        const auto before = ctx.engine.getWantedOutput();
        if (! cableReady()) ctx.audio.useCable();                      // il vient d'être installé
        if (ctx.engine.getWantedOutput() != before) fill();
        if (was != cableReady()) show (step);
    }
    if (step == essay)
    {
        using S = Trial::State;
        const auto s = trial != nullptr ? trial->getState() : S::idle;
        const bool fx = ctx.engine.voice.enabled.load();
        const auto t = fx ? Trial::a : Trial::original;
        record.setText (s == S::recording ? T ("Terminer") : s == S::waiting ? T ("Un instant…") : s == S::ready ? T ("Refaire la phrase") : T ("Enregistrer une phrase"));
        record.setIcon (s == S::recording ? icons::Ui::stop : icons::Ui::mic);
        record.setLook (s == S::recording ? Look::off : s == S::ready ? Look::normal : Look::primary);
        record.setEnabled (s != S::waiting);
        replay.setEnabled (s == S::ready && trial->isReady (t));
        replay.setText (s == S::ready && trial->isPlaying() ? T ("Arrêter") : T ("Réécouter"));
        replay.setLook (s == S::ready ? Look::own : Look::normal);
        if (s == S::recording) say (T ("Je t'écoute…  ") + juce::String (juce::roundToInt (trial->getProgress() * 5.0f)) + " / 5 s", Theme::rose);
        else if (s == S::failed) say (trial->getError(), Theme::orange);
        else if (s == S::ready && ! trial->isReady (t)) say (T ("Je prépare ta voix…"), Theme::sub);
        else if (s == S::ready && ! played) { played = true; const auto why = trial->play (t); say (why.isEmpty() ? T ("Voilà ta voix, dans ton casque.") : why, why.isEmpty() ? Theme::own.text : Theme::orange); }
        else if (s == S::idle) say (T ("Voix choisie : ") + CallStatus::read (ctx).voice + ".", Theme::sub);
    }
}

void SetupAssistant::resized()
{
    auto r = getLocalBounds();
    side = r.removeFromLeft (r.getWidth() < 860 ? 250 : 304);
    const int pitch = juce::jmin (59, (getHeight() - 210) / juce::jmax (1, steps.size() + 2));
    for (int i = 0; i < steps.size(); ++i) steps[i]->setBounds (28, 199 - 20 + i * pitch, side.getWidth() - 36, 40);
    body = r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 78, 820), r.getHeight()).withY (0);
    if (r.getWidth() - 78 <= 820) body.setX (r.getX() + 39);
    const int x = body.getX(), w = body.getWidth(), top = juce::jmax (0, (getHeight() - 620) / 3), y = top;
    cardA = { x, y + 154, w, 164 };
    cardB = { x, y + 332, w, 101 };
    const auto field = juce::Rectangle<int> (x + 21, y + 216, w - 43, 42);
    for (auto* b : { &micBox, &outBox, &phonesBox }) b->setBounds (field);
    if (step == mic)
    {
        cardA.setHeight (190);
        cardB = {};
        meter.setBounds (x + 21, y + 276, w - 43, 32);
        autoGain.setBounds (x, y + 360, 220, 40);
    }
    if (step == phones) { beep.setBounds (x + 21, y + 270, 260, 38); cardA.setHeight (172); cardB.translate (0, 8); }
    if (step == essay)
    {
        cardA = { x, y + 154, w, 176 };
        cardB = { x, y + 344, w, 110 };
        auto row = juce::Rectangle<int> (x + 21, y + 218, w - 43, 44);
        record.setBounds (row.removeFromLeft (juce::jmin (260, row.getWidth() * 3 / 5)));
        row.removeFromLeft (10);
        replay.setBounds (row.removeFromLeft (juce::jmin (180, row.getWidth())));
        updates.setBounds (x + 21, y + 360, w - 43, 36);
        startup.setBounds (x + 21, y + 402, w - 43, 36);
    }
    guide.setBounds (x, y + 454, (w - 14) * 273 / 561, 40);
    rescan.setBounds (guide.getRight() + 14, y + 454, w - 14 - guide.getWidth(), 40);
    const int fy = juce::jmin (getHeight() - 69, y + 551);
    back.setBounds (x, fy, 112, 43);
    next.setBounds (x + w - 146, fy, 146, 43);
    skip.setBounds (x + w / 2 - 121, fy, 242, 43);
}

void SetupAssistant::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    juce::ColourGradient grad (juce::Colour (0xff161b2e), 0.0f, 0.0f, juce::Colour (0xff191833), (float) side.getRight(), (float) side.getBottom(), false);
    grad.addColour (0.6, juce::Colour (0xff221d39));
    g.setGradientFill (grad);
    g.fillRect (side);
    static const auto ribbon = juce::ImageCache::getFromMemory (BinaryData::ruban_assistant_png, BinaryData::ruban_assistant_pngSize);
    if (side.getHeight() > 460) g.drawImage (ribbon, juce::Rectangle<float> (0.0f, (float) side.getBottom() - 210.0f, (float) side.getWidth(), (float) side.getWidth() * 186.0f / 304.0f), juce::RectanglePlacement::centred);
    drawLogo (g, { 28.0f, 30.0f, 40.0f, 40.0f });
    Theme::label (g, "VoixLab", { 80.0f, 34.0f, 160.0f, 34.0f }, Theme::type (23.0f, 700), juce::Colours::white);
    Theme::label (g, T ("PREMIÈRE CONFIGURATION"), { 28.0f, 123.0f, (float) side.getWidth() - 30.0f, 20.0f }, Theme::caps(), Theme::accentText);
    g.setColour (juce::Colour (0xff3a3454));
    for (int i = 0; i + 1 < steps.size(); ++i) { const float a = (float) steps[i]->getBounds().getCentreY() + 18.0f, b = (float) steps[i + 1]->getBounds().getCentreY() - 18.0f; if (b > a) g.fillRect (45.5f, a, 1.0f, b - a); }
    if (step < 0) return;

    const auto& s = kSteps[step];
    const float x = (float) body.getX(), w = (float) body.getWidth(), y = (float) juce::jmax (0, (getHeight() - 620) / 3);
    Theme::label (g, T (s.title), { x, y + 46.0f, w - 110.0f, 38.0f }, Theme::type (26.0f, 700), juce::Colours::white);
    Theme::label (g, T ("Étape ") + juce::String (step + 1) + " sur " + juce::String ((int) numSteps), { x, y + 52.0f, w - 4.0f, 22.0f }, Theme::type (14.0f, 500), Theme::dim, juce::Justification::centredRight);
    Theme::label (g, T (s.text), { x, y + 99.0f, w, 24.0f }, Theme::type (15.0f), Theme::sub);
    auto card = [&] (juce::Rectangle<int> r, icons::Ui icon, const juce::String& t)
    {
        drawPanel (g, r);
        icons::draw (g, icon, { (float) r.getX() + 21.0f, (float) r.getY() + 27.0f, 18.0f, 18.0f }, Theme::accentText);
        Theme::label (g, t, { (float) r.getX() + 53.0f, (float) r.getY() + 23.0f, (float) r.getWidth() - 70.0f, 26.0f }, Theme::type (16.0f, 600), juce::Colours::white);
    };
    auto note = [&] (float ny, const juce::String& t, juce::Colour c, icons::Ui icon)
    {
        icons::draw (g, icon, { x + 23.0f, ny - 8.0f, 17.0f, 17.0f }, c);
        Theme::label (g, t, { x + 53.0f, ny - 12.0f, w - 66.0f, 24.0f }, Theme::type (14.0f), c);
    };
    if (step == mic)
    {
        card (cardA, icons::Ui::mic, T ("Ton micro"));
        if (message.isNotEmpty()) Theme::label (g, message, { x + 236.0f, y + 368.0f, w - 236.0f, 24.0f }, Theme::type (14.0f, 600), ink);
    }
    if (step == cable)
    {
        card (cardA, icons::Ui::speaker, T ("Dans VoixLab"));
        const auto out = ctx.engine.getWantedOutput(), extra = cables::extraStep (out);
        if (cableReady()) note (y + 287.0f, cables::friendly (out) + T (" est prêt. Ta voix part vers l'appel."), Theme::on.text, icons::Ui::check);
        else note (y + 287.0f, cables::isCable (out) ? T ("Le câble ne s'ouvre pas. Redémarre ton PC après l'installation.") : T ("Pas de câble virtuel ? VB-CABLE est gratuit. Sans câble, rien ne part."), Theme::orange, icons::Ui::warning);
        card (cardB, icons::Ui::screen, T ("Dans Discord ou ton appli d'appel"));
        const auto text = T ("Choisis ") + ctx.audio.callMic() + T (", et coupe la suppression du bruit.") + (extra.isEmpty() ? juce::String() : " " + extra);
        Theme::paragraph (g, text, { x + 22.0f, (float) cardB.getY() + 52.0f, w - 40.0f, 38.0f }, Theme::type (14.0f), Theme::sub);
    }
    if (step == phones)
    {
        card (cardA, icons::Ui::headphones, T ("Écoute privée"));
        if (message.isNotEmpty()) Theme::label (g, message, { x + 296.0f, (float) beep.getY(), w - 310.0f, 38.0f }, Theme::type (13.5f, 600), ink);
        card (cardB, icons::Ui::info, T ("Un vrai casque, de préférence"));
        Theme::label (g, T ("Avec des enceintes, ton micro reprendrait le son et ça sifflerait."), { x + 22.0f, (float) cardB.getY() + 57.0f, w - 40.0f, 24.0f }, Theme::type (14.0f), Theme::sub);
    }
    if (step == essay)
    {
        card (cardA, icons::Ui::lock, T ("Ta voix reste ici"));
        if (message.isNotEmpty()) Theme::label (g, message, { x + 22.0f, y + 280.0f, w - 40.0f, 24.0f }, Theme::type (14.0f, 600), ink);
        drawPanel (g, cardB);
    }
    Theme::rule (g, x, x + w, (float) back.getY() - 24.0f);
}

//==============================================================================
namespace
{
struct News { icons::Ui icon; juce::uint32 colour; const char* title; const char* text; };
const News kNews[] = {
    { icons::Ui::mute,    0xffff8796, "Coupe tout d'une touche",            "Micro, sons, silence général, ou micro coupé tant que tu tiens la touche. Raccourcis > Proposer F7 à F10." },
    { icons::Ui::sliders, 0xff7c5cff, "Une soundboard qui va plus loin",    "Découpe, fondus, hauteur et vitesse séparées, playlists, images, et des packs à envoyer à tes potes." },
    { icons::Ui::compare, 0xff54e4c6, "Compare deux voix en privé",         "Une phrase, deux voix, et l'appel n'entend rien : bouton Comparer. Et des consonnes plus nettes." },
    { icons::Ui::pop,     0xff3db4ff, "Joue sans revenir sur le bureau",    "Une mini-fenêtre par-dessus ton jeu, et des profils qui changent tout seuls selon l'appli." },
    { icons::Ui::noise,   0xff2fd27a, "Ton câble à toi, et un diagnostic",  "VB-CABLE, Voicemeeter ou un autre : VoixLab te dit quel micro choisir, et Réglages > Diagnostic où ça coince." },
    { icons::Ui::archive, 0xffffb547, "Tes réglages et tes sons à l'abri",  "Réglages > Sauvegardes : une copie vérifiée, à restaurer ici ou sur un autre PC, avec retour en arrière." },
};

class WhatsNewDialog : public Dialog
{
public:
    WhatsNewDialog() : Dialog (T ("Quoi de neuf dans VoixLab ") + shortVersion(), 720, 82 + 82 + (int) std::size (kNews) * 64 + 20, icons::Ui::sparkle)
    {
        setSubtitle (T ("Tes voix, tes sons et tes réglages n'ont pas changé."));
        addFooterButton (T ("C'est parti"), Look::primary, [this] { close(); }, icons::Ui::check);
    }
protected:
    void layout (juce::Rectangle<int> r) override { area = r.reduced (0, 10); }
    void paintContent (juce::Graphics& g) override
    {
        const float h = (float) area.getHeight() / (float) std::size (kNews);
        float y = (float) area.getY();
        for (auto& n : kNews)
        {
            const auto c = juce::Colour (n.colour);
            const auto tile = juce::Rectangle<float> ((float) area.getX(), y + h * 0.5f - 20.0f, 40.0f, 40.0f);
            g.setColour (Theme::panel.interpolatedWith (c, 0.18f));
            g.fillRoundedRectangle (tile, 11.0f);
            icons::draw (g, n.icon, tile.reduced (10.5f), c);
            const auto t = juce::Rectangle<float> (tile.getRight() + 16.0f, y + h * 0.5f - 24.0f, (float) area.getWidth() - 58.0f, 22.0f);
            Theme::label (g, T (n.title), t, Theme::type (15.0f, 600), Theme::text);
            Theme::paragraph (g, T (n.text), t.withY (t.getBottom() + 1.0f).withHeight (32.0f), Theme::type (13.0f), Theme::sub, juce::Justification::topLeft, 2, 1.0f);
            y += h;
        }
    }
private:
    static juce::String shortVersion() { return juce::JUCEApplication::getInstance() != nullptr ? juce::JUCEApplication::getInstance()->getApplicationVersion().upToLastOccurrenceOf (".", false, false) : juce::String(); }
    juce::Rectangle<int> area;
};
}

void showWhatsNew() { Dialog::show (std::make_unique<WhatsNewDialog>()); }
