#include "EffectsPage.h"
#include "CompareDialog.h"
#include "../Actions.h"
#include "BinaryData.h"

namespace
{
constexpr double kTestSeconds = 3.0;

/** Minuscules sans accents (pour la recherche). */
juce::String simplify (const juce::String& s)
{
    static const juce::String from = juce::String::fromUTF8 ("àâäáãåçéèêëíìîïñóòôöõúùûüýÿœæ");
    static const juce::String to   = "aaaaaaceeeeiiiinooooouuuuyyoa";
    auto out = s.toLowerCase();
    for (int i = 0; i < from.length(); ++i)
        out = out.replaceCharacter (from[i], to[i]);
    return out;
}

/** Le ruban lumineux, dans la teinte de la voix. */
juce::Image tintedRibbon (juce::Colour voice)
{
    auto img = juce::ImageFileFormat::loadFrom (BinaryData::ruban_effet_png, (size_t) BinaryData::ruban_effet_pngSize)
                   .convertedToFormat (juce::Image::ARGB);
    const float shift = voice.getHue() - 0.7633f;                  // (l'image d'origine est violette)
    const float sat = juce::jmin (1.0f, voice.getSaturation() / 0.698f);
    if (std::abs (shift) < 0.01f && sat > 0.95f) return img;
    juce::Image::BitmapData px (img, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < px.height; ++y)
        for (int x = 0; x < px.width; ++x)
        {
            const auto c = px.getPixelColour (x, y);
            if (c.getAlpha() == 0) continue;
            float h = c.getHue() + shift;
            h -= std::floor (h);
            px.setPixelColour (x, y, juce::Colour::fromHSV (h, c.getSaturation() * sat, c.getBrightness(), c.getFloatAlpha()));
        }
    return img;
}
} // namespace

juce::Colour softColour (juce::Colour c)
{
    auto s = c.interpolatedWith (juce::Colours::white, 0.38f);
    for (int i = 0; i < 8 && Theme::contrast (s, Theme::panel) < 6.0f; ++i) s = s.interpolatedWith (juce::Colours::white, 0.15f);
    return s;
}

//==============================================================================
void ProgressButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    FlatButton::paintButton (g, over, down);
    if (progress <= 0.0f) return;
    const auto r = getLocalBounds().toFloat();
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, radius);
    g.reduceClipRegion (clip);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.fillRect (r.withWidth (r.getWidth() * juce::jmin (1.0f, progress)));
}

//==============================================================================
EffectCard::EffectCard (juce::String i, juce::String n, juce::String c, juce::Colour col, bool savedVoice)
    : juce::Button (n), id (std::move (i)), category (std::move (c)), voiceName (std::move (n)), colour (col), saved (savedVoice)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    getProperties().set ("noClickSound", true);
    setTitle (voiceName);
    corner.setLook (FlatButton::Look::ghost);
    corner.setIcon (saved ? icons::Ui::more : icons::Ui::star);
    corner.setHelp (saved ? T ("Renommer, partager, supprimer…") : T ("Ajouter aux favoris"));
    corner.getProperties().set ("noClickSound", true);
    addAndMakeVisible (corner);
}

void EffectCard::setFavourite (bool f)
{
    if (saved || (f == favourite && ! corner.getTooltip().isEmpty() && corner.getProperties().contains ("set"))) return;
    favourite = f;
    corner.getProperties().set ("set", true);
    corner.setIcon (f ? icons::Ui::starFilled : icons::Ui::star);
    corner.setIconColour (f ? Theme::orange : juce::Colour());
    corner.setHelp (f ? T ("Retirer des favoris") : T ("Ajouter aux favoris"));
}

void EffectCard::setTexts (const juce::String& n, const juce::String& c)
{
    if (n == voiceName && c == category) return;
    voiceName = n;
    category = c;
    setTitle (n);
    repaint();
}

void EffectCard::resized() { corner.setBounds (getWidth() - (getHeight() < 130 ? 41 : 45), getHeight() < 130 ? 9 : 4, 40, 40); }

void EffectCard::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; }
    juce::Button::mouseDown (e);
}
void EffectCard::mouseUp (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) juce::Button::mouseUp (e); }

void EffectCard::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 90.0f);
    const bool chosen = live == Live::active || live == Live::selected;
    const float sel = anim::follow (*this, "sel", chosen ? 1.0f : 0.0f, 120.0f);
    const auto r = getLocalBounds().toFloat();
    const bool small = getWidth() < 190 || getHeight() < 130;
    const float pad = small ? 12.0f : 16.0f, ts = small ? 36.0f : 44.0f;

    // Fond
    const auto top = juce::Colour (0xff1c202a).interpolatedWith (Theme::panel2, hov * 0.6f), bottom = juce::Colour (0xff171a23).interpolatedWith (Theme::panel2, hov * 0.6f);
    g.setGradientFill (juce::ColourGradient (top, 0, 0, bottom, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 12.0f);
    if (sel > 0.0f) { g.setColour (Theme::panel.interpolatedWith (Theme::accent, 0.185f).withAlpha (sel)); g.fillRoundedRectangle (r, 12.0f); }
    const float bw = 1.0f + 0.5f * sel;
    g.setColour (Theme::border.interpolatedWith (Theme::line, hov).interpolatedWith (Theme::accentText.interpolatedWith (Theme::accent, 0.25f), sel));
    g.drawRoundedRectangle (r.reduced (bw * 0.5f), 12.0f, bw);

    // Pictogramme
    const juce::Rectangle<float> tile (pad, pad, ts, ts);
    if (image.isValid()) icons::drawImageTile (g, image, tile, colour);
    else icons::drawEffectTile (g, tileId.isNotEmpty() ? tileId : id, tile, colour);
    if (saved && ! image.isValid())
    {
        const auto b = juce::Rectangle<float> (tile.getRight() - 11.0f, tile.getBottom() - 11.0f, 17.0f, 17.0f);
        g.setColour (Theme::panel);
        g.fillEllipse (b);
        icons::draw (g, icons::Ui::save, b.reduced (3.0f), softColour (colour));
    }

    // Touche : en haut sur une petite carte, en bas sur une grande
    const auto kf = Theme::type (11.0f, 600);
    const float kw = hotkey.isEmpty() ? 0.0f : juce::jmin (Theme::widthOf (kf, hotkey) + 16.0f, r.getWidth() * 0.5f);
    float room = (float) corner.getX() + 8.0f;                                                      // jusqu'où l'état peut aller
    if (kw > 0.0f && small)
    {
        const auto area = juce::Rectangle<float> (tile.getRight() + 8.0f, tile.getCentreY() - 10.0f, room - tile.getRight() - 10.0f, 20.0f);
        if (area.getWidth() >= kw) { drawKeyPill (g, hotkey, area, juce::Justification::centredRight, 11.0f, 20.0f); room -= kw + 6.0f; }
    }

    // État : la voix vraiment entendue est « Active »
    if (const float x = tile.getRight() + (small ? 8.0f : 12.0f); live != Live::no && x + 16.0f <= room)
    {
        const float cy = tile.getCentreY();
        const auto c = live == Live::active || live == Live::second ? Theme::accentText : Theme::sub;
        icons::draw (g, live == Live::second ? icons::Ui::plus : icons::Ui::level, { x, cy - 8.0f, 16.0f, 16.0f }, c);
        const auto text = live == Live::active ? T ("Active") : live == Live::second ? T ("2e effet") : T ("Sélectionnée");
        const auto f = Theme::type (12.0f, 600);
        const float w = room - x - 22.0f;
        if (Theme::widthOf (f, text) <= w) Theme::label (g, text, { x + 22.0f, cy - 10.0f, w, 20.0f }, f, c);
    }

    // Nom (sur deux lignes s'il le faut), catégorie
    if (small)
    {
        Theme::title (g, voiceName, { pad, tile.getBottom() + 3.0f, r.getWidth() - pad * 2.0f + 4.0f, r.getBottom() - 25.0f - tile.getBottom() - 3.0f }, 14.5f, juce::Colours::white);
        Theme::label (g, category, { pad, r.getBottom() - 27.0f, r.getWidth() - pad * 2.0f, 18.0f }, Theme::type (12.0f), Theme::sub);
        return;
    }
    const float nameY = r.getBottom() - 44.0f, catY = r.getBottom() - 20.0f;
    Theme::label (g, voiceName, { pad, nameY - 12.0f, r.getWidth() - pad * 2.0f - kw * 0.3f, 24.0f }, Theme::type (16.0f, 600), juce::Colours::white);
    Theme::label (g, category, { pad, catY - 10.0f, r.getWidth() - pad * 2.0f - (kw > 0.0f ? kw + 8.0f : 0.0f), 20.0f }, Theme::type (13.0f), Theme::sub);
    if (kw > 0.0f)
        drawKeyPill (g, hotkey, { r.getRight() - 16.0f - kw, r.getBottom() - 35.0f, kw, 22.0f }, juce::Justification::centredRight);
}

//==============================================================================
EffectsPage::EffectsPage (AppContext& c) : ctx (c)
{
    auto& voice = ctx.engine.voice;
    favourites.addTokens (ctx.settings.getString ("fx.favourites"), ",", {});
    favourites.removeEmptyStrings();

    //--- Catalogue
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { if (auto* p = getParentComponent()) p->grabKeyboardFocus(); };
    addAndMakeVisible (search);
    view.setItems ({ T ("Tous"), T ("Favoris"), T ("Mes voix") });
    view.onChange = [this] (int) { applyFilter(); };
    addAndMakeVisible (view);
    categories = getEffectCategories();
    category.addItem (T ("Toutes les catégories"), 1);
    for (int i = 0; i < categories.size(); ++i) category.addItem (categories[i], i + 2);
    category.setSelectedId (1, juce::dontSendNotification);
    category.setTitle (T ("Catégorie"));
    category.onChange = [this] { applyFilter(); };
    addAndMakeVisible (category);

    for (int i = 0; i < voice.getNumEffects(); ++i)
    {
        auto& fx = voice.getEffect (i);
        const auto id = fx.getId();
        auto* card = cards.add (new EffectCard (id, fx.getName(), fx.getCategory(), fx.getColour(), false));
        card->setTooltip (fx.getDescription());
        card->setFavourite (favourites.contains (id));
        card->onClick = [this, i]
        {
            auto& v = ctx.engine.voice;
            // Cliquer sur la voix déjà choisie alors que l'effet est coupé le réactive
            if (v.selected.load() == i && ! v.enabled.load() && ! ctx.presets.hasActive()) ctx.run (actions::fxToggle);
            else
            {
                uisound::play (UiSound::select, 1.0f, effectNote (i));
                selectEffect (i);
            }
        };
        card->corner.onClick = [this, id] { toggleFavourite (id); };
        cardsHolder.addAndMakeVisible (card);
    }
    importCard.onClick = [this] { importVoice(); };
    importCard.setHelp (T ("Ajoute une voix reçue d'un pote. Tu peux aussi glisser le fichier .voixlab sur la fenêtre."));
    cardsHolder.addChildComponent (importCard);
    cardsViewport.setViewedComponent (&cardsHolder, false);
    cardsViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (cardsViewport);
    addChildComponent (emptyButton);

    //--- Inspecteur
    star.onClick = [this] { if (shownIndex >= 0) toggleFavourite (ctx.engine.voice.getEffect (shownIndex).getId()); };
    star.getProperties().set ("noClickSound", true);
    keyButton.setFontSize (13.0f);
    keyButton.onClick = [this] { KeyDialog::open (ctx.hotkeys, shownHotkeyAction(), [this] { ctx.saveHotkeys(); refreshActions(); }); };
    keyButton.setTooltip (T ("Touche qui active cette voix. Clique pour la changer."));
    starts.setFontSize (13.0f);
    starts.setChevron (true);
    starts.setHelp (T ("Des réglages tout prêts et sobres : prends-en un, puis ajuste"));
    starts.onClick = [this]
    {
        uisound::play (UiSound::popup);
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        addStarts (m);
        juce::Component::SafePointer<EffectsPage> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&starts), [safe] (int r) { if (safe != nullptr && r >= kStartIds) safe->applyStart (r - kStartIds); });
    };
    body.painter = [this] (juce::Graphics& g)
    {
        const float x0 = shortPanel ? 18.0f : 24.0f, x1 = (float) panel.getWidth() - x0;
        if (volumeFirst)
        {
            Theme::card (g, volumeBlock.toFloat(), 10.0f, Theme::panel2, Theme::border);
            Theme::label (g, verdictText, verdictArea.toFloat(), Theme::type (12.5f, 500), verdictColour);
        }
        Theme::rule (g, x0, x1, (float) secondY);
        Theme::label (g, T ("Deuxième effet"), { x0, (float) secondY + 14.0f, 200.0f, 40.0f }, Theme::type (14.0f, 600), Theme::text);
        if (dosage != nullptr) Theme::rule (g, x0, x1, (float) dosageY);
    };
    bodyViewport.setViewedComponent (&body, false);
    bodyViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (bodyViewport);
    secondBox.getProperties().set ("glyph", (int) voixlab_art::Id::iPlus);
    secondBox.setTitle (T ("Deuxième effet"));
    secondBox.onChange = [this]
    {
        const int id = secondBox.getSelectedId();
        auto& v = ctx.engine.voice;
        const int idx = id >= 2 ? id - 2 : -1;
        v.secondary = idx;
        if (! ctx.presets.noteLiveEdit())       // (voix enregistrée active : c'est un changement de la voix)
            ctx.settings.set ("fx.second", idx >= 0 ? v.getEffect (idx).getId() : juce::String());
        sync();
        refreshActions();
    };
    body.addAndMakeVisible (secondBox);
    autoLevel.setFontSize (13.0f);
    autoLevel.setHelp (T ("Parle normalement 4 secondes : VoixLab règle le volume pour toi"));
    autoLevel.onClick = [this] { startAutoLevel(); };
    body.addChildComponent (autoLevel);

    keep.onClick = [this] { saveNewVoice(); };
    update.setHelp (T ("Enregistre tes changements dans cette voix"));
    update.onClick = [this]
    {
        ctx.presets.updateActive();
        uisound::play (UiSound::select);
        if (auto* p = ctx.presets.find (ctx.presets.getActiveUid())) ctx.notify (T ("« ") + p->name + T (" » mise à jour"), false);
    };
    import.setHelp (T ("Ajoute une voix reçue d'un pote (fichier .voixlab)"));
    import.onClick = [this] { importVoice(); };
    reset.onClick = [this] { resetVoice(); };
    more.setHelp (T ("Plus d'options"));
    more.onClick = [this] { showVoiceMenu (shownUid, more); };
    test.setHelp (T ("Parle 3 secondes, puis réécoute-toi dans ton casque avec l'effet (exactement ce que les autres entendent)"));
    test.getProperties().set ("noClickSound", true);
    test.onClick = [this] { startVoiceTest(); };
    compare.setHelp (T ("Une phrase, deux voix au choix : écoute-les au casque avant de choisir. Rien ne part dans l'appel."));
    compare.onClick = [this] { CompareDialog::open (ctx); };
    for (auto* b : std::initializer_list<juce::Component*> { &star, &keyButton, &starts, &keep, &update, &import, &reset, &more, &test, &compare }) addAndMakeVisible (b);

    rebuildVoiceCards();
    applyFilter();
    showDetail (juce::jlimit (0, voice.getNumEffects() - 1, voice.selected.load()));
}

EffectsPage::~EffectsPage()
{
    cancelPendingUpdate();
    ctx.engine.uiSounds.keepOpen = false;
}

//==============================================================================
void EffectsPage::applyFilter()
{
    const int which = view.getSelected();
    const int cat = category.getSelectedId() - 2;
    const auto q = simplify (search.getText().trim());
    auto& voice = ctx.engine.voice;
    auto matches = [&q] (const juce::String& text)
    {
        if (q.isEmpty()) return true;
        const auto hay = simplify (text);
        for (auto& word : juce::StringArray::fromTokens (q, " ", {}))
            if (word.isNotEmpty() && ! hay.contains (word)) return false;
        return true;
    };

    shownCount = 0;
    for (int k = 0; k < voiceCards.size(); ++k)               // Mes voix d'abord
    {
        auto* p = ctx.presets.find (voiceUids[k]);
        const bool ok = p != nullptr && (which == myVoices || (which == all && cat < 0))
                        && matches (p->name + " " + ctx.presets.describe (*p) + T (" ma voix mes voix"));
        voiceCards[k]->setVisible (ok);
        shownCount += ok ? 1 : 0;
    }
    for (int i = 0; i < cards.size(); ++i)
    {
        auto& fx = voice.getEffect (i);
        const bool ok = which != myVoices && (which != favouritesOnly || favourites.contains (fx.getId()))
                        && (cat < 0 || fx.getCategory() == categories[cat])
                        && matches (fx.getName() + " " + fx.getDescription() + " " + fx.getCategory());
        cards[i]->setVisible (ok);
        shownCount += ok ? 1 : 0;
    }
    category.setVisible (which != myVoices);
    importCard.setVisible (which == myVoices && q.isEmpty() && shownCount > 0);

    emptyTitle = emptyText = {};
    emptyButton.setVisible (false);
    if (shownCount == 0)
    {
        if (q.isNotEmpty())
        {
            emptyTitle = T ("Aucune voix pour « ") + search.getText().trim() + T (" »");
            emptyButton.setText (T ("Effacer la recherche"));
            emptyButton.onClick = [this] { search.clear(); applyFilter(); };
        }
        else if (which == favouritesOnly)
        {
            emptyTitle = T ("Pas encore de favori");
            emptyText = T ("Clique sur l'étoile d'une voix pour la retrouver ici.");
            emptyButton.setText (T ("Voir toutes les voix"));
            emptyButton.onClick = [this] { view.setSelected (all); applyFilter(); };
        }
        else if (which == myVoices)
        {
            emptyTitle = T ("Pas encore de voix à toi");
            emptyText = T ("Règle un effet comme tu l'aimes, puis « Garder cette voix ». Tu pourras lui donner une touche et l'envoyer à tes potes.");
            emptyButton.setText (T ("Importer une voix"));
            emptyButton.onClick = [this] { importVoice(); };
        }
        emptyButton.setVisible (emptyButton.getText().isNotEmpty());
        emptyButton.setBounds (emptyButton.getBounds().withSizeKeepingCentre (emptyButton.getIdealWidth (36), 40));
    }
    layoutCards();
    cardsViewport.setViewPosition (0, 0);
    repaint();
}

void EffectsPage::toggleFavourite (const juce::String& id)
{
    const bool on = ! favourites.contains (id);
    if (on) favourites.add (id); else favourites.removeString (id);
    ctx.settings.set ("fx.favourites", favourites.joinIntoString (","));
    uisound::play (on ? UiSound::toggleOn : UiSound::toggleOff, 0.7f);
    for (auto* c : cards) if (c->getId() == id) c->setFavourite (on);
    refreshActions();
    if (view.getSelected() == favouritesOnly)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<EffectsPage> (this)] { if (safe != nullptr) safe->applyFilter(); });
}

void EffectsPage::selectEffect (int index)
{
    ctx.presets.selectEffect (index);    // (quitte la voix enregistrée active s'il y en a une)
    sync();
}

void EffectsPage::sync()
{
    auto& voice = ctx.engine.voice;
    const int sel = voice.selected.load(), second = voice.secondary.load();
    const bool on = voice.enabled.load();
    const auto activeUid = ctx.presets.getActiveUid();
    const bool newKeys = ctx.hotkeys.getVersion() != hotkeyVersion;
    hotkeyVersion = ctx.hotkeys.getVersion();
    using Live = EffectCard::Live;
    for (int i = 0; i < cards.size(); ++i)
    {
        cards[i]->setLive (i == sel && activeUid.isEmpty() ? (on ? Live::active : Live::selected) : i == second && i != sel && on ? Live::second : Live::no);
        if (newKeys) cards[i]->setHotkey (keyText (ctx.hotkeys.getBinding ("fx.select." + voice.getEffect (i).getId()).displayParts()));
    }
    for (int k = 0; k < voiceCards.size(); ++k)
    {
        voiceCards[k]->setLive (voiceUids[k] == activeUid ? (on ? Live::active : Live::selected) : Live::no);
        if (newKeys) voiceCards[k]->setHotkey (keyText (ctx.hotkeys.getBinding (PresetManager::actionFor (voiceUids[k])).displayParts()));
    }

    if (sel != shownIndex || activeUid != shownUid) showDetail (sel, true);
    else if (second != lastSecond) { refreshSecondBox(); refreshActions(); }
    if (newKeys || (ctx.presets.hasActive() && ctx.presets.isModified() != shownModified)) refreshActions();

    // « Mon effet » : libère les anciennes chaînes que le fil audio n'utilise plus
    for (int i = 0; i < voice.getNumEffects(); ++i)
        if (auto* api = CustomEffectApi::of (voice.getEffect (i))) api->collectGarbage();

    if (sendMeter != nullptr)                       // niveau envoyé (Naturel)
    {
        const float pk = ctx.engine.takeVoiceSendPeak();
        sendMeter->push (pk, ctx.engine.takeLimiterGain());
        updateAutoLevel (pk);
        updateVerdict();
    }
    syncVoiceTest();
}

//==============================================================================
void EffectsPage::syncVoiceTest()
{
    // (l'enregistrement peut aussi venir de la soundboard : il ne nous concerne pas)
    auto& eng = ctx.engine;
    const int ts = eng.getRecorder() == AudioEngine::Recorder::voiceTest ? eng.getVoiceTestState() : (int) AudioEngine::testIdle;
    if (ts == AudioEngine::testRecording)
    {
        const float p = eng.getVoiceTestProgress();
        test.setLook (FlatButton::Look::off);
        test.setIcon (icons::Ui::record);
        test.setText (T ("Parle… ") + juce::String (juce::jmax (1, (int) std::ceil (kTestSeconds * (1.0 - p)))) + " s");
        test.setProgress (p);
    }
    else if (ts == AudioEngine::testReady)
    {
        if (eng.wasRecordingCut()) ctx.notify (T ("Essai arrêté : ton micro a été coupé. Rien n'a été enregistré après la coupure."), true);
        if (eng.playVoiceTest()) testWasPlaying = true;
        else
        {
            eng.uiSounds.keepOpen = false;
            uisound::play (UiSound::error);
            ctx.notify (T ("Impossible de te faire réécouter : ") + (eng.uiSounds.getProblem().isNotEmpty() ? eng.uiSounds.getProblem() : T ("choisis ton casque dans Réglages.")), true);
        }
    }
    else if (eng.uiSounds.isPlayingRecording())
    {
        test.setLook (FlatButton::Look::own);
        test.setIcon (icons::Ui::headphones);
        test.setText (T ("Arrêter l'écoute"));
        test.setProgress (juce::jmax (0.01f, eng.uiSounds.getRecordingProgress()));
    }
    else
    {
        if (testWasPlaying) { testWasPlaying = false; eng.uiSounds.keepOpen = false; }
        test.setLook (FlatButton::Look::primary);
        test.setIcon (icons::Ui::mic);
        test.setText (T ("Tester ma voix"));
        test.setProgress (0.0f);
    }
}

void EffectsPage::startVoiceTest()
{
    auto& eng = ctx.engine;
    if (eng.getVoiceTestState() == AudioEngine::testRecording)
    {
        eng.cancelVoiceTest();
        eng.uiSounds.keepOpen = false;
        uisound::play (UiSound::toggleOff, 0.8f);
        return;
    }
    if (eng.uiSounds.isPlayingRecording()) { eng.uiSounds.stopRecording(); return; }
    if (! eng.isMainRunning() || ! eng.gate.read().voiceOpen())
    {
        uisound::play (UiSound::error);
        ctx.notify (! eng.isMainRunning() ? T ("Le micro n'est pas ouvert. Choisis-le dans Réglages.")
                                          : T ("Ton micro est coupé : rétablis-le pour tester ta voix."), true);
        return;
    }
    eng.uiSounds.keepOpen = true;
    eng.uiSounds.update();                       // ouvre la sortie pendant que tu parles
    uisound::play (UiSound::toggleOn, 0.8f);
    eng.startVoiceTest (kTestSeconds);
}

//==============================================================================
juce::String EffectsPage::shownHotkeyAction() const
{
    return shownUid.isNotEmpty() ? PresetManager::actionFor (shownUid) : "fx.select." + ctx.engine.voice.getEffect (juce::jmax (0, shownIndex)).getId();
}

juce::Colour EffectsPage::shownColour() const
{
    if (const auto* p = ctx.presets.find (shownUid)) return ctx.presets.colourOf (*p);
    return shownIndex >= 0 ? ctx.engine.voice.getEffect (shownIndex).getColour() : Theme::accent;
}

void EffectsPage::refreshSecondBox()
{
    auto& v = ctx.engine.voice;
    lastSecond = v.secondary.load();
    secondBox.clear (juce::dontSendNotification);
    secondBox.addItem (T ("Aucun"), 1);
    juce::String cat;
    for (int i = 0; i < v.getNumEffects(); ++i)
    {
        if (i == shownIndex) continue;
        auto& fx = v.getEffect (i);
        if (fx.getCategory() != cat) { cat = fx.getCategory(); secondBox.addSectionHeading (cat); }
        secondBox.addItem (fx.getName(), i + 2);
    }
    const bool has = lastSecond >= 0 && lastSecond != shownIndex;
    secondBox.setSelectedId (has ? lastSecond + 2 : 1, juce::dontSendNotification);
    secondBox.setTooltip (has ? v.getEffect (shownIndex).getName() + T (", puis ") + v.getEffect (lastSecond).getName()
                              : T ("Ajoute un effet après celui-ci (ex. Démon, puis Talkie-walkie)"));
}

void EffectsPage::showDetail (int index, bool force)
{
    if (index == shownIndex && ! force) return;
    shownIndex = index;
    shownUid = ctx.presets.getActiveUid();
    auto& fx = ctx.engine.voice.getEffect (index);
    const auto accent = softColour (shownColour());

    sliders.clear();
    for (int p = 0; p < fx.getNumParams(); ++p)
    {
        const auto& spec = fx.getSpec (p);
        auto* s = sliders.add (new ParamSlider (spec.name, spec.lowLabel, spec.highLabel, spec.format, accent, spec.defaultValue, spec.steps));
        s->setValue (fx.getParam (p));
        if (spec.markerPos >= 0.0f) s->setMarker (spec.markerPos, spec.markerLabel);
        s->onChange = [this, index, p] (float v)
        {
            auto& e = ctx.engine.voice.getEffect (index);
            e.setParam (p, v);
            if (! ctx.presets.noteLiveEdit())         // voix enregistrée active : brouillon, pas les réglages de base
                ctx.settings.set (fxKey (e.getId(), e.getSpec (p).id), v);
        };
        body.addAndMakeVisible (s);
    }

    chainEditor.reset();
    if (CustomEffectApi::of (fx) != nullptr)
    {
        chainEditor = std::make_unique<ChainEditor> (fx, accent);
        chainEditor->onEdited = [this, index]
        {
            auto& e = ctx.engine.voice.getEffect (index);
            if (! ctx.presets.noteLiveEdit()) saveEffectExtraState (ctx.settings, e);
        };
        chainEditor->onLayoutChanged = [this] { layoutBody(); };
        chainEditor->onMessage = [this] (const juce::String& m, bool warning) { ctx.notify (m, warning); };
        body.addAndMakeVisible (*chainEditor);
    }

    const auto dbFormat = [this, index] (float v)
    {
        const int db = juce::roundToInt (ctx.engine.voice.getEffect (index).volumeToDb (v));
        return (db > 0 ? "+" : "") + juce::String (db) + " dB";
    };
    volumeFirst = fx.isVolumeFirst();
    volume = std::make_unique<ParamSlider> (volumeFirst ? T ("Volume de ta voix") : T ("Volume"), T ("Moins"),
                                            volumeFirst ? T ("Plus fort (+") + juce::String (juce::roundToInt (fx.getVolumeMaxDb())) + " dB)" : T ("Plus"),
                                            dbFormat, volumeFirst ? accent : Theme::accentText, 0.5f);
    volume->setOrigin (0.5f);
    volume->setValue (fx.volume.load());
    volume->onChange = [this, index] (float v)
    {
        auto& e = ctx.engine.voice.getEffect (index);
        e.volume = v;
        if (! ctx.presets.noteLiveEdit()) ctx.settings.set (fxKey (e.getId(), "volume"), v);
    };
    body.addAndMakeVisible (*volume);

    dosage.reset();
    if (fx.hasDosage())
    {
        dosage = std::make_unique<ParamSlider> (T ("Dosage de l'effet"), T ("Voix normale"), T ("Effet à fond"), nullptr, accent, 1.0f);
        dosage->setValue (fx.dosage.load());
        dosage->onChange = [this, index] (float v)
        {
            auto& e = ctx.engine.voice.getEffect (index);
            e.dosage = v;
            if (! ctx.presets.noteLiveEdit()) ctx.settings.set (fxKey (e.getId(), "dosage"), v);
        };
        body.addAndMakeVisible (*dosage);
    }

    sendMeter.reset();
    autoMeasuring = false;
    autoMessage.clear();
    verdictText.clear();
    autoLevel.setVisible (volumeFirst);
    if (volumeFirst)
    {
        sendMeter = std::make_unique<SendMeter>();
        body.addAndMakeVisible (*sendMeter);
    }
    refreshSecondBox();
    refreshActions();
    resized();
    bodyViewport.setViewPosition (0, 0);
    repaint();
}

void EffectsPage::refreshDetailValues()
{
    if (shownIndex < 0) return;
    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    for (int p = 0; p < sliders.size() && p < fx.getNumParams(); ++p) sliders[p]->setValue (fx.getParam (p));
    if (dosage) dosage->setValue (fx.dosage.load());
    if (volume) volume->setValue (fx.volume.load());
    if (chainEditor != nullptr) chainEditor->refresh();
    refreshSecondBox();
}

void EffectsPage::refreshActions()
{
    if (shownIndex < 0) return;
    const bool savedVoice = shownUid.isNotEmpty() && ctx.presets.find (shownUid) != nullptr;
    shownModified = savedVoice && ctx.presets.isModified();
    keep.setText (savedVoice ? T ("Nouvelle voix") : T ("Garder cette voix"));
    keep.setHelp (savedVoice ? T ("Garde ces réglages comme une nouvelle voix (celle-ci ne change pas)")
                             : T ("Garde ces réglages sous un nom, pour les retrouver dans Mes voix et leur donner une touche"));
    update.setVisible (shownModified);
    import.setVisible (! shownModified);
    reset.setHelp (savedVoice ? T ("Annuler les changements : revenir aux réglages enregistrés") : T ("Remettre les réglages de cette voix par défaut"));
    reset.setEnabled (! savedVoice || shownModified);

    const bool fav = favourites.contains (ctx.engine.voice.getEffect (shownIndex).getId());
    star.setVisible (! savedVoice && ! shortPanel);
    star.setIcon (fav ? icons::Ui::starFilled : icons::Ui::star);
    star.setIconColour (fav ? Theme::orange : juce::Colour());
    star.setHelp (fav ? T ("Retirer des favoris") : T ("Ajouter aux favoris"));
    const auto key = ctx.hotkeys.getBinding (shownHotkeyAction());
    keyButton.setText (key.isValid() ? key.toDisplayString() : T ("Attribuer une touche"));
    resized();
    repaint (panel);
}

void EffectsPage::resetVoice()
{
    if (shownIndex < 0) return;
    if (ctx.presets.hasActive()) { ctx.presets.revertActive(); uisound::play (UiSound::toggleOff, 0.8f); return; }
    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    std::map<juce::String, float> extra;
    if (auto* api = CustomEffectApi::of (fx))     // « Mon effet » : chaîne de départ
    {
        fx.saveExtraState (extra);
        api->setDesc ({ chain::makeBrick (chain::Type::eq3) });
        if (chainEditor != nullptr) chainEditor->refresh();
    }
    glideTo ([&fx] (int p) { return fx.getSpec (p).defaultValue; }, 1.0f, 0.5f, fx.getName() + T (" : réglages par défaut"), extra);
    for (int p = 0; p < fx.getNumParams(); ++p) ctx.settings.remove (fxKey (fx.getId(), fx.getSpec (p).id));
    for (auto* k : { "dosage", "volume", "~state" }) ctx.settings.remove (fxKey (fx.getId(), k));
}

/** Les curseurs glissent jusqu'à leurs nouvelles valeurs (et l'effet suit en douceur) ; « Annuler » les ramène. */
void EffectsPage::glideTo (const std::function<float (int)>& valueOf, float dosageTo, float volumeTo, const juce::String& message, std::map<juce::String, float> extra)
{
    std::vector<float> before;
    for (auto* s : sliders) before.push_back (s->getValue());
    const float d0 = dosage ? dosage->getValue() : 1.0f, v0 = volume ? volume->getValue() : 0.5f;
    for (int p = 0; p < sliders.size(); ++p) sliders[p]->animateTo (valueOf (p));
    if (dosage) dosage->animateTo (dosageTo);
    if (volume) volume->animateTo (volumeTo);
    juce::Component::SafePointer<EffectsPage> safe (this);
    const int index = shownIndex;
    const auto uid = ctx.presets.getActiveUid();
    ctx.offer (message, T ("Annuler"), [safe, index, uid, before, d0, v0, extra]
    {
        if (safe == nullptr || safe->shownIndex != index || safe->ctx.presets.getActiveUid() != uid) return;
        for (int i = 0; i < safe->sliders.size() && i < (int) before.size(); ++i) safe->sliders[i]->animateTo (before[(size_t) i]);
        if (safe->dosage) safe->dosage->animateTo (d0);
        if (safe->volume) safe->volume->animateTo (v0);
        auto& e = safe->ctx.engine.voice.getEffect (index);
        if (! extra.empty())
        {
            e.loadExtraState (extra);
            saveEffectExtraState (safe->ctx.settings, e);
            if (safe->chainEditor != nullptr) safe->chainEditor->refresh();
        }
    });
}

void EffectsPage::addStarts (juce::PopupMenu& m) const
{
    int id = kStartIds;
    for (auto& s : ctx.engine.voice.getEffect (shownIndex).getStarts()) m.addItem (id++, s.name + T (" : ") + s.hint);
}

void EffectsPage::applyStart (int which)
{
    if (shownIndex < 0) return;
    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    const auto all = fx.getStarts();
    if (! juce::isPositiveAndBelow (which, (int) all.size())) return;
    const auto& s = all[(size_t) which];
    uisound::play (UiSound::select);
    glideTo ([&] (int p) { const auto it = s.values.find (fx.getSpec (p).id); return it != s.values.end() ? it->second : fx.getSpec (p).defaultValue; },
             1.0f, volume ? volume->getValue() : 0.5f, s.name + T (" : à toi d'ajuster les curseurs"));
}

//==============================================================================
void EffectsPage::paintHeader (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = shownColour();
    const auto* preset = ctx.presets.find (shownUid);
    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 13.0f, 13.0f, true, true, false, false);
        g.reduceClipRegion (clip);
        juce::ColourGradient grad (Theme::panel.interpolatedWith (c, 0.13f), r.getX(), r.getY(), Theme::panel.interpolatedWith (c, 0.22f), r.getRight(), r.getY(), false);
        grad.addColour (0.45, Theme::panel.interpolatedWith (c, 0.135f));
        g.setGradientFill (grad);
        g.fillRect (r);
        if (ribbon.isNull() || ribbonColour != c) { ribbon = tintedRibbon (c); ribbonColour = c; }
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (ribbon, { r.getX() + r.getWidth() * 0.36f, r.getY() - 20.0f, r.getWidth() * 0.65f, r.getHeight() + 22.0f }, juce::RectanglePlacement::stretchToFit);
    }
    g.setColour (Theme::panel.interpolatedWith (c, 0.18f));
    g.fillRect (r.getX(), r.getBottom(), r.getWidth(), 1.0f);

    const float x = r.getX() + (shortPanel ? 18.0f : 24.0f), w = r.getRight() - x - 24.0f;
    const auto soft = softColour (c), pale = Theme::text.interpolatedWith (c, 0.2f);
    const auto cap = preset != nullptr ? T ("MA VOIX") : fx.getCategory().toUpperCase();
    const float capY = r.getY() + (shortPanel || lowPanel ? 12.0f : 20.0f);
    Theme::label (g, cap, { x, capY, w - 60.0f, 20.0f }, Theme::caps(), soft);
    if (shownModified)
    {
        const float cx = x + Theme::widthOf (Theme::caps(), cap) + 12.0f;
        const auto f = Theme::type (11.0f, 600);
        const auto pill = juce::Rectangle<float> (cx, capY, Theme::widthOf (f, T ("Modifiée")) + 18.0f, 20.0f);
        Theme::card (g, pill, 10.0f, Theme::hot.fill, Theme::hot.edge);
        Theme::label (g, T ("Modifiée"), pill, f, Theme::hot.text, juce::Justification::centred);
    }
    const auto title = preset != nullptr ? preset->name : fx.getName();
    Theme::label (g, title, { x, r.getY() + (shortPanel ? 34.0f : lowPanel ? 33.0f : 44.0f), w, shortPanel ? 34.0f : 42.0f }, Theme::type (shortPanel ? 25.0f : lowPanel ? 28.0f : 31.0f, 700), juce::Colours::white);
    const auto desc = preset != nullptr ? T ("Basée sur ") + ctx.presets.describe (*preset) + "." : fx.getDescription();
    if (shortPanel) Theme::label (g, desc, { x, r.getY() + 69.0f, w, 20.0f }, Theme::type (13.0f), pale);
    else
    {
        const auto f = Theme::type (14.0f);
        const bool two = Theme::widthOf (f, desc) > w;
        Theme::paragraph (g, desc, juce::Rectangle<float> (x, r.getY() + (two ? 84.0f : 88.0f) - (lowPanel ? 13.0f : 0.0f), w, two ? 36.0f : 20.0f), two ? Theme::type (13.0f) : f, pale, juce::Justification::centredLeft, two ? 2 : 1, 1.0f);
    }
}

void EffectsPage::paint (juce::Graphics& g)
{
    // Catalogue
    const auto name = view.getSelected() == myVoices ? T ("Mes voix") : view.getSelected() == favouritesOnly ? T ("Favoris")
                    : category.getSelectedId() > 1 ? category.getText() : T ("Effets vocaux");
    const auto tf = Theme::type (shortPanel || getWidth() < 1100 ? 18.0f : 21.0f, 700);
    Theme::label (g, name, titleArea.toFloat(), tf, Theme::text);
    if (getWidth() >= 1100)
        Theme::label (g, juce::String (shownCount), titleArea.toFloat().withTrimmedLeft (Theme::widthOf (tf, name) + 12.0f).translated (0.0f, 2.0f), Theme::type (14.0f, 600), Theme::dim);
    if (shownCount == 0)
    {
        const auto r = emptyArea.toFloat();
        icons::draw (g, view.getSelected() == favouritesOnly ? icons::Ui::star : icons::Ui::empty, r.withHeight (60.0f).withSizeKeepingCentre (40.0f, 40.0f), Theme::dim);
        Theme::label (g, emptyTitle, r.withTrimmedTop (66.0f).withHeight (24.0f), Theme::type (16.0f, 600), Theme::text, juce::Justification::centred);
        Theme::paragraph (g, emptyText, r.withTrimmedTop (92.0f).withHeight (44.0f).withSizeKeepingCentre (juce::jmin (400.0f, r.getWidth() - 20.0f), 44.0f), Theme::type (13.5f), Theme::sub, juce::Justification::centredTop, 3, 1.0f);
    }

    if (shownIndex < 0) return;
    drawPanel (g, panel);
    paintHeader (g, header.toFloat());
    Theme::rule (g, (float) panel.getX() + 1.0f, (float) panel.getRight() - 1.0f, (float) test.getY() - (shortPanel ? 12.0f : lowPanel ? 13.0f : 22.0f));
}

void EffectsPage::paintOverChildren (juce::Graphics& g)
{
    // Fondu en bas d'une liste qui défile : on devine qu'il y a la suite
    auto fade = [&g] (juce::Viewport& vp, juce::Colour c)
    {
        auto* content = vp.getViewedComponent();
        if (content == nullptr || content->getHeight() - vp.getViewPositionY() <= vp.getHeight() + 2) return;
        const auto r = vp.getBounds().toFloat().removeFromBottom (22.0f).withTrimmedRight (10.0f);
        g.setGradientFill (juce::ColourGradient (c.withAlpha (0.0f), 0, r.getY(), c, 0, r.getBottom(), false));
        g.fillRect (r);
    };
    fade (cardsViewport, Theme::bg);
    fade (bodyViewport, Theme::panel);
}

//==============================================================================
void EffectsPage::layoutCards()
{
    const bool tight = getWidth() < 1100, big = Theme::bigCards;
    const int gapX = big ? (tight ? 8 : 13) : (tight ? 8 : 10), gapY = big ? 12 : 10;
    const int cardH = big ? (tight ? 141 : 146) : 118;
    const int least = big ? (tight ? 155 : 205) : juce::jlimit (146, 172, 146 + (getWidth() - 1280) / 25);    // largeur minimale d'une carte
    const int w = cardsHolder.getParentComponent() != nullptr ? cardsViewport.getWidth() - 13 : 600;       // la barre de défilement est à côté
    int cols = juce::jmax (1, (w + gapX) / (least + gapX));
    if (big && (w - gapX * (cols - 1)) / cols > 240) ++cols;
    const float cardW = (float) (w - gapX * (cols - 1)) / (float) cols;
    int n = 0;
    auto place = [&] (juce::Component* c)
    {
        if (! c->isVisible()) return;
        const int col = n % cols, x = juce::roundToInt ((float) col * (cardW + (float) gapX));
        c->setBounds (x, (n / cols) * (cardH + gapY), juce::roundToInt ((float) col * (cardW + (float) gapX) + cardW) - x, cardH);
        ++n;
    };
    for (auto* c : voiceCards) place (c);
    place (&importCard);
    for (auto* c : cards) place (c);
    const int rows = (n + cols - 1) / cols;
    cardsHolder.setSize (w, juce::jmax (0, rows * (cardH + gapY) - gapY));
}

void EffectsPage::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0 || H <= 0) return;
    const bool tight = W < 1100;
    shortPanel = tight || H < 540;
    lowPanel = ! shortPanel && H < 620;
    const int margin = tight ? 16 : 24, gap = tight ? 16 : 20;
    auto r = getLocalBounds().reduced (margin, 0).withTrimmedTop (tight ? 16 : 24).withTrimmedBottom (tight ? 16 : 20);
    // Petites cartes : sous 1280 de large, c'est l'inspecteur qui cède la place, pour garder quatre voix par ligne
    const float t = juce::jlimit (0.0f, 1.0f, Theme::bigCards ? (float) (W - 960) / 320.0f : (float) (W - 1150) / 130.0f);
    const int panelW = W >= 1280 ? juce::jlimit (480, 560, juce::roundToInt ((float) r.getWidth() * 0.4221f)) : juce::roundToInt (431.0f + 89.0f * t);
    panel = r.removeFromRight (panelW);
    r.removeFromRight (gap);

    // Catalogue
    auto top = r.removeFromTop (42);
    view.setBounds (top.removeFromRight (tight ? 226 : juce::jmin (334, top.getWidth() / 2)));
    top.removeFromRight (tight ? 8 : 12);
    search.setBounds (top);
    r.removeFromTop (tight ? 11 : 18);
    auto line = r.removeFromTop (tight ? 34 : 36);
    category.setBounds (line.withTrimmedLeft (line.getWidth() - (tight ? 197 : 209)));
    titleArea = line.withTrimmedRight (tight ? 205 : 217);
    r.removeFromTop (tight ? 11 : 18);
    cardsViewport.setBounds (r.withWidth (r.getWidth() + 13));
    emptyArea = r.withTrimmedTop (juce::jmin (60, r.getHeight() / 6)).withHeight (210);
    emptyButton.setBounds (emptyArea.withTrimmedTop (150).withHeight (40).withSizeKeepingCentre (emptyButton.getIdealWidth (36), 40));
    layoutCards();

    // Inspecteur : en-tête | réglages (défilent) | actions | essai
    const int pad = shortPanel ? 18 : 24, g2 = shortPanel ? 8 : 10;
    auto in = panel.reduced (1);
    header = in.removeFromTop (shortPanel ? 99 : lowPanel ? 138 : 155);
    const int keyY = panel.getY() + (lowPanel ? 99 : 114);
    star.setVisible (! shortPanel && shownUid.isEmpty());
    star.setBounds (panel.getRight() - 52, panel.getY() + 10, 40, 40);
    keyButton.setVisible (! shortPanel);
    keyButton.setBounds (panel.getX() + pad - 6, keyY, keyButton.getIdealWidth (12), 32);
    starts.setVisible (! shortPanel && shownIndex >= 0 && ! ctx.engine.voice.getEffect (shownIndex).getStarts().empty());
    starts.setBounds (panel.getRight() - pad + 6 - starts.getIdealWidth (12), keyY, starts.getIdealWidth (12), 32);
    auto foot = in.removeFromBottom ((shortPanel ? 38 : 44) + (shortPanel ? 9 : lowPanel ? 15 : 21)).withHeight (shortPanel ? 38 : 44).reduced (pad - 1, 0);
    compare.setBounds (foot.removeFromRight ((foot.getWidth() - 10) / 2));
    foot.removeFromRight (10);
    test.setBounds (foot);
    in.removeFromBottom (shortPanel ? 24 : lowPanel ? 27 : 50);
    auto row = in.removeFromBottom (shortPanel ? 36 : 40).reduced (pad - 1, 0);
    more.setBounds (row.removeFromRight (shortPanel ? 40 : 50));
    row.removeFromRight (g2);
    reset.setBounds (row.removeFromRight (shortPanel ? 40 : 48));
    row.removeFromRight (g2);
    auto& second = update.isVisible() ? keep : import;
    auto& first = update.isVisible() ? update : keep;
    first.setBounds (row.removeFromLeft (juce::roundToInt ((float) (row.getWidth() - g2) * (update.isVisible() ? 0.5f : shortPanel ? 0.581f : 0.602f))));
    row.removeFromLeft (g2);
    second.setBounds (row);
    for (auto* b : { &keep, &update, &import }) b->setFontSize (shortPanel ? 13.0f : 14.0f);
    in.removeFromBottom (shortPanel || lowPanel ? 8 : 12);
    bodyViewport.setBounds (in.withTrimmedRight (3));
    layoutBody();
}

void EffectsPage::layoutBody()
{
    const int pad = (shortPanel ? 18 : 24) - 1, w = panel.getWidth() - 2 * pad - 2;
    const int sh = shortPanel ? ParamSlider::shortHeight : ParamSlider::preferredHeight, pitch = sh + (shortPanel ? 16 : 18), colGap = 26;
    int y = shortPanel ? 15 : lowPanel ? 18 : 26;

    if (volumeFirst)
    {
        const int edge = lowPanel ? 10 : 14, gap = lowPanel ? 4 : 10;
        volumeBlock = { pad, y - 6, w, edge + sh + gap + 34 + (lowPanel ? 4 : 8) + 20 + (lowPanel ? 6 : 10) };
        auto b = volumeBlock.reduced (14, edge);
        volume->setBounds (b.removeFromTop (sh));
        b.removeFromTop (gap);
        auto line = b.removeFromTop (34);
        autoLevel.setBounds (line.removeFromRight (autoLevel.getIdealWidth (28)));
        line.removeFromRight (16);
        sendMeter->setBounds (line.withTrimmedTop (4));
        verdictArea = b.withTrimmedTop (lowPanel ? 2 : 6).withHeight (20);
        y = volumeBlock.getBottom() + (shortPanel || lowPanel ? 12 : 18);
    }

    std::vector<ParamSlider*> grid (sliders.begin(), sliders.end());
    if (volume != nullptr && ! volumeFirst) grid.push_back (volume.get());
    const float cw = (float) (w - colGap) * 0.5f;
    for (size_t i = 0; i < grid.size(); ++i)
        grid[i]->setBounds (juce::Rectangle<float> ((float) pad + (float) (i % 2) * (cw + (float) colGap), (float) (y + (int) (i / 2) * pitch), cw, (float) sh).toNearestInt());
    y += (int) ((grid.size() + 1) / 2) * pitch - (pitch - sh);
    if (chainEditor != nullptr)
    {
        y += 14;
        const int h = chainEditor->getIdealHeight (w);
        chainEditor->setBounds (pad, y, w, h);
        y += h;
    }
    secondY = y + (shortPanel ? 12 : 5);
    const int bw = juce::jmin (w - 130, shortPanel ? 192 : 230);
    secondBox.setBounds (pad + w - bw, secondY + 14, bw, 40);
    y = secondY + 54;
    if (dosage != nullptr)
    {
        dosageY = y + 18;
        dosage->setBounds (pad, dosageY + 16, w, sh);
        y = dosageY + 16 + sh;
    }
    y += shortPanel ? 3 : 12;
    body.setSize (bodyViewport.getWidth(), juce::jmax (y, bodyViewport.getHeight()));

    // Si ça défile, la molette fait défiler le panneau (au lieu de bouger les curseurs)
    const bool scrolls = y > bodyViewport.getHeight();
    for (auto* s : sliders) s->setScrollWheelEnabled (! scrolls);
    if (dosage) dosage->setScrollWheelEnabled (! scrolls);
    if (volume) volume->setScrollWheelEnabled (! scrolls);
    body.repaint();
}

//==============================================================================
// Naturel : réglage automatique du volume
// On écoute 4 s, on garde les crêtes des moments où tu parles, et on règle le volume pour que tes
// crêtes « habituelles » (90e centile) arrivent vers -6 dBFS : fort et clair, sans saturer.

void EffectsPage::startAutoLevel()
{
    if (! ctx.engine.isMainRunning())
    {
        autoMessage = T ("Le micro n'est pas ouvert (choisis-le dans Réglages).");
        autoMessageAt = juce::Time::getMillisecondCounterHiRes();
        uisound::play (UiSound::error);
        updateVerdict();
        return;
    }
    autoMeasuring = true;
    autoStart = juce::Time::getMillisecondCounterHiRes();
    autoPeaks.clear();
    autoMessage.clear();
    autoLevel.setLook (FlatButton::Look::chosen);
    uisound::play (UiSound::toggleOn, 0.8f);
    updateVerdict();
}

void EffectsPage::updateAutoLevel (float peak)
{
    if (! autoMeasuring) return;
    autoPeaks.push_back (peak);
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - autoStart;
    if (elapsed < 4000.0) return;

    autoMeasuring = false;
    autoLevel.setLook (FlatButton::Look::normal);

    std::vector<float> speech;
    for (float p : autoPeaks)
        if (p > 0.0032f) speech.push_back (juce::Decibels::gainToDecibels (p));     // > -50 dBFS : tu parles
    if (speech.size() < 20)
    {
        autoMessage = T ("Je ne t'ai pas entendu : clique et parle normalement pendant 4 secondes.");
        autoMessageAt = juce::Time::getMillisecondCounterHiRes();
        uisound::play (UiSound::error);
        return;
    }
    std::sort (speech.begin(), speech.end());
    const float p90 = speech[(size_t) ((float) (speech.size() - 1) * 0.9f)];

    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    const float curDb = fx.volumeToDb (fx.volume.load());
    const float wantDb = juce::jlimit (fx.getVolumeMinDb(), fx.getVolumeMaxDb(), curDb + (-6.0f - p90));
    // valeur du curseur pour ce gain (inverse de volumeToDb : deux moitiés linéaires en dB)
    const float v = wantDb < 0 ? 0.5f * (1.0f - wantDb / fx.getVolumeMinDb()) : 0.5f + 0.5f * wantDb / fx.getVolumeMaxDb();
    if (volume) volume->animateTo (juce::jlimit (0.0f, 1.0f, v), 600.0f);

    const int d = juce::roundToInt (wantDb);
    autoMessageAt = juce::Time::getMillisecondCounterHiRes();
    autoMessage = T ("Réglé sur ") + (d > 0 ? "+" : "") + juce::String (d) + T (" dB")
                + (wantDb >= fx.getVolumeMaxDb() - 0.5f ? T (" (le maximum : ton micro est très faible, monte aussi son niveau dans Windows)") : juce::String());
    uisound::play (UiSound::select);
}

void EffectsPage::updateVerdict()
{
    if (! volumeFirst || sendMeter == nullptr) return;
    juce::String t;
    juce::Colour c = Theme::sub;
    if (autoMessage.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() - autoMessageAt > 7000.0)
        autoMessage.clear();
    if (autoMeasuring)
    {
        const int left = juce::jmax (1, 4 - (int) ((juce::Time::getMillisecondCounterHiRes() - autoStart) / 1000.0));
        t = T ("Parle normalement… ") + juce::String (left) + " s";
        c = Theme::cyan;
    }
    else if (autoMessage.isNotEmpty()) { t = autoMessage; c = autoMessage.startsWith (T ("Réglé")) ? Theme::green : Theme::orange; }
    else switch (sendMeter->getVerdict())
    {
        case SendMeter::Verdict::silent: t = T ("Parle pour voir ton niveau."); break;
        case SendMeter::Verdict::low:    t = T ("Un peu faible : monte le volume (ou « Régler tout seul »)."); c = Theme::cyan; break;
        case SendMeter::Verdict::good:   t = T ("Bon niveau."); c = Theme::green; break;
        case SendMeter::Verdict::loud:   t = T ("Très fort : le limiteur évite la saturation, tu peux baisser un peu."); c = Theme::orange; break;
    }
    if (t != verdictText || c != verdictColour)
    {
        verdictText = t; verdictColour = c;
        body.repaint (verdictArea);
    }
}

//==============================================================================
// « Mes voix »

namespace
{
/** Choisir l'icône, la couleur ou l'image d'une voix enregistrée. */
class AppearanceDialog : public Dialog
{
public:
    AppearanceDialog (AppContext& c, const juce::String& u, std::unique_ptr<juce::FileChooser>& fc)
        : Dialog (T ("Apparence"), 560, 0, icons::Ui::palette), ctx (c), uid (u), chooser (fc)
    {
        auto& v = ctx.engine.voice;
        for (int i = 0; i < v.getNumEffects(); ++i) iconIds.add (v.getEffect (i).getId());
        if (auto* p = preset()) setSubtitle (T ("« ") + p->name + T (" »"));
        imageButton.onClick = [this] { chooseImage(); };
        clearImage.onClick = [this] { if (auto* p = preset()) ctx.presets.setAppearance (uid, p->iconId, p->colour, {}); repaint(); };
        addAndMakeVisible (imageButton);
        addAndMakeVisible (clearImage);
        addFooterButton (T ("Terminé"), FlatButton::Look::primary, [this] { close(); });
        setIdealSize (560, headerHeight + footerHeight + 44 + rows() * 50 + 24 + 34 + 2 * 38 + 24 + 42 + 24);
    }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        area = r;
        const int y = r.getY() + 44 + rows() * 50 + 24 + 34 + 2 * 38 + 12;
        imageButton.setBounds (r.getX(), y, imageButton.getIdealWidth (28), 40);
        clearImage.setBounds (imageButton.getRight() + 10, y, clearImage.getIdealWidth (28), 40);
    }

    void paintContent (juce::Graphics& g) override
    {
        auto* p = preset();
        if (p == nullptr) return;
        clearImage.setEnabled (p->image.isValid());
        const auto col = ctx.presets.colourOf (*p);
        const auto cur = ctx.presets.iconOf (*p);
        const auto mouse = getMouseXYRelative();
        Theme::label (g, T ("Icône"), { (float) area.getX(), (float) area.getY() + 12.0f, 200.0f, 24.0f }, Theme::type (14.0f, 600), Theme::sub);
        for (int i = 0; i < iconIds.size(); ++i)
        {
            const auto r = iconCell (i).toFloat();
            const bool on = ! p->image.isValid() && iconIds[i] == cur;
            if (on || iconCell (i).contains (mouse)) Theme::card (g, r, 11.0f, on ? Theme::selected : Theme::panel2, on ? Theme::accentText : Theme::line, on ? 1.5f : 1.0f);
            icons::drawEffectTile (g, iconIds[i], r.reduced (5.0f), col);
        }
        const auto s0 = swatchCell (0);
        Theme::label (g, T ("Couleur"), { (float) area.getX(), (float) s0.getY() - 32.0f, 200.0f, 24.0f }, Theme::type (14.0f, 600), Theme::sub);
        for (int i = 0; i < (int) swatches().size(); ++i)
        {
            const auto r = swatchCell (i).toFloat();
            const auto sw = swatches()[(size_t) i];
            auto plain = *p;
            plain.colour = 0;
            g.setColour (sw == 0 ? ctx.presets.colourOf (plain) : juce::Colour (sw));
            g.fillRoundedRectangle (r.reduced (3.0f), 7.0f);
            if (sw == 0) Theme::label (g, T ("Effet"), r, Theme::type (11.0f, 600), juce::Colours::white, juce::Justification::centred);
            if (p->colour == sw) { g.setColour (Theme::focus); g.drawRoundedRectangle (r.reduced (1.0f), 9.0f, 2.0f); }
        }
    }

    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        auto* p = preset();
        if (p == nullptr) return;
        for (int i = 0; i < iconIds.size(); ++i)
            if (iconCell (i).contains (e.getPosition()))
            {
                uisound::play (UiSound::select, 0.7f);
                ctx.presets.setAppearance (uid, iconIds[i] == p->main.effectId ? juce::String() : iconIds[i], p->colour, {});
                repaint();
                return;
            }
        for (int i = 0; i < (int) swatches().size(); ++i)
            if (swatchCell (i).contains (e.getPosition()))
            {
                uisound::play (UiSound::select, 0.7f);
                ctx.presets.setAppearance (uid, p->iconId, swatches()[(size_t) i], p->imageData);
                repaint();
                return;
            }
    }

private:
    static const std::vector<juce::uint32>& swatches()
    {
        static const std::vector<juce::uint32> s = { 0, 0xffff5c7a, 0xffff8a3d, 0xffffc53d, 0xff56e39f, 0xff2ec4b6, 0xff4fa3ff,
                                                     0xff7c5cff, 0xffc86bff, 0xffff4fd8, 0xff9aa7b8, 0xff8d6e63, 0xfff5f5f5, 0xff2b2f3a };
        return s;
    }
    const PresetManager::Preset* preset() const { return ctx.presets.find (uid); }
    int rows() const { return (iconIds.size() + 9) / 10; }
    juce::Rectangle<int> iconCell (int i) const { return { area.getX() + (i % 10) * 50, area.getY() + 44 + (i / 10) * 50, 46, 46 }; }
    juce::Rectangle<int> swatchCell (int i) const { return { area.getX() + (i % 7) * 58, area.getY() + 44 + rows() * 50 + 24 + 34 + (i / 7) * 38, 54, 34 }; }

    void chooseImage()
    {
        chooser = std::make_unique<juce::FileChooser> (T ("Choisis une image pour ta voix"),
                                                       juce::File::getSpecialLocation (juce::File::userPicturesDirectory), "*.png;*.jpg;*.jpeg;*.gif;*.bmp");
        juce::Component::SafePointer<AppearanceDialog> safe (this);
        auto& presets = ctx.presets;
        const auto id = uid;
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, &presets, id] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File()) return;
            const auto data = PresetManager::encodeImage (file);
            if (data.isEmpty()) { uisound::play (UiSound::error); return; }
            if (auto* p = presets.find (id)) presets.setAppearance (id, p->iconId, p->colour, data);
            uisound::play (UiSound::toggleOn);
            if (safe != nullptr) safe->repaint();
        });
    }

    AppContext& ctx;
    juce::String uid;
    juce::StringArray iconIds;
    juce::Rectangle<int> area;
    FlatButton imageButton { T ("Choisir une image…"), icons::Ui::download }, clearImage { T ("Retirer l'image"), icons::Ui::close, FlatButton::Look::ghost };
    std::unique_ptr<juce::FileChooser>& chooser;      // appartient à la page : la boîte de Windows survit au dialogue
};

/** « Garder cette voix » : un nom, un rappel de ce qui est gardé, et l'image ensuite si tu veux. */
class KeepDialog : public Dialog
{
public:
    KeepDialog (AppContext& c, std::function<void (const juce::String& uid, bool appearance)> fn)
        : Dialog (T ("Garder cette voix"), 520, 322, icons::Ui::addVoice), ctx (c), done (std::move (fn))
    {
        auto& v = ctx.engine.voice;
        first = v.selected.load();
        second = v.secondary.load();
        name.setFont (Theme::type (15.0f));
        name.setIndents (12, 0);
        name.setJustification (juce::Justification::centredLeft);
        name.setInputRestrictions (40);
        name.setText (ctx.presets.uniqueName (T ("Ma voix")), false);
        name.setTitle (T ("Nom de la voix"));
        name.setSelectAllWhenFocused (true);
        name.onReturnKey = [this] { commit (false); };
        name.onEscapeKey = [this] { close(); };
        name.onTextChange = [this] { ok->setEnabled (name.getText().trim().isNotEmpty()); };
        addAndMakeVisible (name);
        ok = &addFooterButton (T ("Garder"), FlatButton::Look::primary, [this] { commit (false); });
        addFooterButton (T ("Garder et choisir l'image"), FlatButton::Look::normal, [this] { commit (true); });
        addFooterButton (T ("Annuler"), FlatButton::Look::ghost, [this] { close(); });
    }
    void focusName() { if (name.isShowing()) { name.grabKeyboardFocus(); name.selectAll(); } }

protected:
    void layout (juce::Rectangle<int> r) override
    {
        area = r;
        name.setBounds (r.withTrimmedTop (22).withHeight (42));
    }
    void paintContent (juce::Graphics& g) override
    {
        auto& v = ctx.engine.voice;
        const auto r = area.toFloat().withTrimmedTop (80.0f).withHeight (44.0f);
        icons::drawEffectTile (g, v.getEffect (first).getId(), r.withWidth (44.0f), v.getEffect (first).getColour());
        float x = r.getX() + 58.0f;
        if (second >= 0)
        {
            icons::draw (g, icons::Ui::arrowRight, { r.getX() + 53.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }, Theme::dim);
            icons::drawEffectTile (g, v.getEffect (second).getId(), { r.getX() + 78.0f, r.getY(), 44.0f, 44.0f }, v.getEffect (second).getColour());
            x = r.getX() + 136.0f;
        }
        const auto what = v.getEffect (first).getName() + (second >= 0 ? T (", puis ") + v.getEffect (second).getName() : juce::String());
        Theme::label (g, what, { x, r.getY() + 2.0f, r.getRight() - x, 20.0f }, Theme::type (14.0f, 600), Theme::text);
        Theme::label (g, T ("Tous les réglages actuels sont gardés."), { x, r.getY() + 23.0f, r.getRight() - x, 20.0f }, Theme::type (13.0f), Theme::sub);
    }

private:
    void commit (bool appearance)
    {
        const auto n = name.getText().trim();
        if (n.isEmpty()) { uisound::play (UiSound::error); return; }
        const auto uid = ctx.presets.saveNew (n);
        uisound::play (UiSound::toggleOn);
        const auto fn = done;
        close();
        if (fn) fn (uid, appearance);
    }
    AppContext& ctx;
    std::function<void (const juce::String&, bool)> done;
    int first = 0, second = -1;
    juce::TextEditor name;
    FlatButton* ok = nullptr;
    juce::Rectangle<int> area;
};
} // namespace

void EffectsPage::rebuildVoiceCards()
{
    auto& voice = ctx.engine.voice;
    voiceCards.clear();
    voiceUids.clear();
    hotkeyVersion = -1;
    for (int k = 0; k < ctx.presets.size(); ++k)
    {
        const auto& p = ctx.presets.get (k);
        const int base = voice.indexOf (p.main.effectId);
        auto* card = voiceCards.add (new EffectCard (p.main.effectId, p.name, ctx.presets.describe (p), ctx.presets.colourOf (p), true));
        card->setLook (ctx.presets.iconOf (p), ctx.presets.colourOf (p), p.image);
        const auto uid = p.uid;
        voiceUids.add (uid);
        card->onClick = [this, uid, base]
        {
            auto& v = ctx.engine.voice;
            if (ctx.presets.getActiveUid() == uid && ! v.enabled.load()) { ctx.run (actions::fxToggle); return; }
            uisound::play (UiSound::select, 1.0f, effectNote (juce::jmax (0, base)));
            if (ctx.presets.getActiveUid() != uid) ctx.presets.apply (uid, false);
            sync();
        };
        juce::Component::SafePointer<EffectCard> safe (card);
        card->onMenu = [this, uid, safe] { if (safe != nullptr) showVoiceMenu (uid, safe->corner); };
        card->corner.onClick = card->onMenu;
        cardsHolder.addAndMakeVisible (card);
    }
}

void EffectsPage::handleAsyncUpdate()
{
    // Même liste (voix appliquée, renommée, mise à jour…) : on met juste les cartes à jour.
    juce::StringArray uids;
    for (int k = 0; k < ctx.presets.size(); ++k) uids.add (ctx.presets.get (k).uid);
    if (uids == voiceUids)
    {
        for (int k = 0; k < voiceCards.size(); ++k)
            if (auto* p = ctx.presets.find (voiceUids[k]))
            {
                voiceCards[k]->setTexts (p->name, ctx.presets.describe (*p));
                voiceCards[k]->setLook (ctx.presets.iconOf (*p), ctx.presets.colourOf (*p), p->image);
            }
    }
    else
    {
        rebuildVoiceCards();
        const auto pos = cardsViewport.getViewPosition();
        applyFilter();
        cardsViewport.setViewPosition (pos);
    }
    sync();
    if (shownIndex >= 0 && ctx.presets.getActiveUid() == shownUid)
        refreshDetailValues();              // même voix (annulée, mise à jour, renommée…) : les curseurs suivent
    refreshActions();
    repaint (panel);
}

void EffectsPage::showVoiceMenu (const juce::String& uid, juce::Component& target)
{
    auto* p = ctx.presets.find (uid);
    uisound::play (UiSound::popup);
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    const auto action = p != nullptr ? PresetManager::actionFor (uid) : shownHotkeyAction();
    m.addItem (9, ctx.hotkeys.getBinding (action).isValid() ? T ("Changer la touche…") : T ("Attribuer une touche…"));
    if (p != nullptr)
    {
        if (ctx.presets.getActiveUid() != uid) m.addItem (1, T ("Utiliser cette voix"));
        m.addSeparator();
        m.addItem (2, T ("Renommer…"));
        m.addItem (8, T ("Icône, couleur, image…"));
        m.addItem (3, T ("Dupliquer"));
        m.addSeparator();
        m.addItem (7, T ("Partager (crée le fichier à envoyer)"));
        m.addItem (4, T ("Exporter sous…"));
    }
    m.addItem (5, T ("Importer une voix…"));
    if (&target == &more && shortPanel && ! ctx.engine.voice.getEffect (shownIndex).getStarts().empty())
    {
        juce::PopupMenu sub;
        addStarts (sub);
        m.addSubMenu (T ("Points de départ"), sub);
    }
    if (p != nullptr)
    {
        m.addSeparator();
        m.addItem (6, T ("Supprimer"));
    }
    juce::Component::SafePointer<EffectsPage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [safe, uid, action] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& self = *safe;
        switch (result)
        {
            case 1: self.ctx.presets.apply (uid, false); self.sync(); break;
            case 2: self.renameVoice (uid); break;
            case 3: if (auto* c = self.ctx.presets.find (self.ctx.presets.duplicate (uid))) self.ctx.notify (T ("Copie créée : « ") + c->name + T (" »"), false); break;
            case 4: self.exportVoice (uid); break;
            case 5: self.importVoice(); break;
            case 6: self.deleteVoice (uid); break;
            case 7: self.shareVoice (uid); break;
            case 8: self.editAppearance (uid); break;
            case 9: KeyDialog::open (self.ctx.hotkeys, action, [safe] { if (safe != nullptr) { safe->ctx.saveHotkeys(); safe->refreshActions(); } }); break;
            default: if (result >= kStartIds) self.applyStart (result - kStartIds); break;
        }
    });
}

void EffectsPage::saveNewVoice()
{
    juce::Component::SafePointer<EffectsPage> safe (this);
    auto d = std::make_unique<KeepDialog> (ctx, [safe] (const juce::String& uid, bool appearance)
    {
        if (safe == nullptr) return;
        if (appearance) { safe->editAppearance (uid); return; }
        if (auto* p = safe->ctx.presets.find (uid))
            safe->ctx.offer (T ("« ") + p->name + T (" » est dans Mes voix"), T ("Attribuer une touche"), [safe, uid]
            {
                if (safe != nullptr) KeyDialog::open (safe->ctx.hotkeys, PresetManager::actionFor (uid), [safe] { if (safe != nullptr) { safe->ctx.saveHotkeys(); safe->refreshActions(); } });
            });
    });
    auto* raw = d.get();
    Dialog::show (std::move (d));
    raw->focusName();
}

void EffectsPage::renameVoice (const juce::String& uid)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    juce::Component::SafePointer<EffectsPage> safe (this);
    NamePrompt::show (*this, T ("Renommer la voix"), p->name, T ("Renommer"), [safe, uid] (juce::String name)
    {
        if (safe == nullptr) return;
        safe->ctx.presets.rename (uid, name);
        uisound::play (UiSound::select);
    });
}

void EffectsPage::deleteVoice (const juce::String& uid)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    const auto name = p->name;
    ctx.presets.remove (uid);
    uisound::play (UiSound::toggleOff);
    juce::Component::SafePointer<EffectsPage> safe (this);
    ctx.offer (T ("« ") + name + T (" » supprimée"), T ("Annuler"), [safe]
    {
        if (safe != nullptr && safe->ctx.presets.undoRemove()) uisound::play (UiSound::toggleOn);
    });
}

void EffectsPage::editAppearance (const juce::String& uid)
{
    if (ctx.presets.find (uid) != nullptr) Dialog::show (std::make_unique<AppearanceDialog> (ctx, uid, chooser));
}

void EffectsPage::importVoice()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VoixLab").getChildFile ("Voix");
    if (! dir.isDirectory()) dir = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
    chooser = std::make_unique<juce::FileChooser> (T ("Importer une voix VoixLab"), dir, juce::String ("*") + PresetManager::fileExtension + ";*.json");
    juce::Component::SafePointer<EffectsPage> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto file = fc.getResult();
        if (file != juce::File()) safe->importFiles ({ file.getFullPathName() });
    });
}

void EffectsPage::importFiles (const juce::StringArray& paths)
{
    juce::StringArray added, errors;
    juce::String lastUid;
    for (auto& path : paths)
    {
        juce::String error;
        const auto uid = ctx.presets.importFrom (juce::File (path), error);
        if (uid.isEmpty()) errors.add (juce::File (path).getFileName() + " : " + error);
        else if (auto* p = ctx.presets.find (uid)) { added.add (p->name); lastUid = uid; }
    }
    if (added.isEmpty())
    {
        uisound::play (UiSound::error);
        ctx.notify (errors.joinIntoString (" / "), true);
        return;
    }
    uisound::play (UiSound::toggleOn);
    view.setSelected (myVoices);
    applyFilter();
    juce::Component::SafePointer<EffectsPage> safe (this);
    const auto msg = added.size() == 1 ? T ("« ") + added[0] + T (" » importée dans Mes voix") : juce::String (added.size()) + T (" voix importées dans Mes voix");
    ctx.offer (msg + (errors.isEmpty() ? juce::String() : T (" (") + juce::String (errors.size()) + (errors.size() > 1 ? T (" fichiers ignorés)") : T (" fichier ignoré)"))), T ("L'utiliser"), [safe, lastUid]
    {
        if (safe != nullptr) { safe->ctx.presets.apply (lastUid, false); safe->sync(); }
    });
}

void EffectsPage::exportVoice (const juce::String& uid)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VoixLab").getChildFile ("Voix");
    dir.createDirectory();
    const auto safeName = juce::File::createLegalFileName (p->name).trim();
    chooser = std::make_unique<juce::FileChooser> (T ("Exporter la voix « ") + p->name + T (" »"),
                                                       dir.getChildFile ((safeName.isNotEmpty() ? safeName : "voix") + PresetManager::fileExtension),
                                                       juce::String ("*") + PresetManager::fileExtension);
    juce::Component::SafePointer<EffectsPage> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe, uid] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto file = fc.getResult();
        if (file == juce::File()) return;
        if (! file.hasFileExtension (PresetManager::fileExtension))
            file = file.withFileExtension (PresetManager::fileExtension);
        if (safe->ctx.presets.exportTo (uid, file))
            safe->ctx.notify (T ("Voix exportée : ") + file.getFullPathName() + T (". Envoie ce fichier à ton pote, il l'importe dans Mes voix."), false);
        else
        {
            uisound::play (UiSound::error);
            safe->ctx.notify (T ("Impossible d'écrire ") + file.getFullPathName(), true);
        }
    });
}

void EffectsPage::shareVoice (const juce::String& uid)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VoixLab").getChildFile ("Voix");
    dir.createDirectory();
    auto safeName = juce::File::createLegalFileName (p->name).trim();
    if (safeName.isEmpty()) safeName = "voix";
    const auto file = dir.getChildFile (safeName + PresetManager::fileExtension);
    if (! ctx.presets.exportTo (uid, file))
    {
        uisound::play (UiSound::error);
        ctx.notify (T ("Impossible d'écrire ") + file.getFullPathName(), true);
        return;
    }
    file.revealToUser();          // ouvre l'explorateur avec le fichier sélectionné
    uisound::play (UiSound::select);
    ctx.notify (T ("Fichier prêt : ") + file.getFileName() + T (". Glisse-le dans Discord ; ton pote le glisse sur sa fenêtre VoixLab."), false);
}

