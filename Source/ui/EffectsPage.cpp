#include "EffectsPage.h"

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
}

//==============================================================================
VoiceTestButton::VoiceTestButton() : juce::Button ("test")
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (T ("Parle 3 secondes, puis réécoute-toi dans ton casque avec l'effet "
                   "(exactement ce que les autres entendent)."));
}

void VoiceTestButton::setState (State s, float p)
{
    if (s == state && std::abs (p - progress) < 0.003f) return;
    state = s; progress = p;
    repaint();
}

void VoiceTestButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", over ? 1.0f : 0.0f, 150.0f);
    const float dn  = anim::follow (*this, "dn", down ? 1.0f : 0.0f, 90.0f);
    const bool rec = state == State::recording, playing = state == State::playing;
    const auto c = rec ? Theme::red : (playing ? Theme::green : Theme::accent);

    auto r = getLocalBounds().toFloat().reduced (2.0f);
    r = r.withSizeKeepingCentre (r.getWidth() - 4.0f * dn, r.getHeight() - 2.0f * dn);
    const float radius = 10.0f;

    if (rec || playing)
    {
        const float pulse = 0.5f + 0.5f * (float) std::sin (anim::nowMs() * 0.007);
        Theme::drawGlow (g, r, radius, c, 0.5f + 0.5f * pulse, 9.0f);
        anim::requestFrame (*this);
    }
    else
        Theme::drawGlow (g, r, radius, c, 0.35f * hov, 8.0f);

    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.20f + 0.10f * hov), r.getX(), r.getY(),
                                             c.withAlpha (0.10f + 0.06f * hov), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    if ((rec || playing) && progress > 0.0f)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, radius);
        g.reduceClipRegion (clip);
        g.setColour (c.withAlpha (0.28f));
        g.fillRect (r.withWidth (r.getWidth() * juce::jlimit (0.0f, 1.0f, progress)));
    }
    g.setColour (c.withAlpha (0.65f + 0.35f * hov));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.2f);

    auto iconArea = juce::Rectangle<float> (r.getX() + 12.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f);
    if (rec)
    {
        const float pulse = 0.6f + 0.4f * (float) std::sin (anim::nowMs() * 0.012);
        g.setColour (Theme::red.withAlpha (pulse));
        g.fillEllipse (iconArea.reduced (3.0f));
    }
    else
        icons::draw (g, icons::get (playing ? icons::Ui::headphones : icons::Ui::mic), iconArea, c.brighter (0.6f), 1.9f);

    juce::String text;
    switch (state)
    {
        case State::recording:   text = T ("Parle… ") + juce::String (juce::jmax (1, (int) std::ceil (kTestSeconds * (1.0 - progress)))) + " s"; break;
        case State::playing:     text = T ("Réécoute…"); break;
        case State::unavailable: text = T ("Tester ma voix"); break;
        case State::idle:
        default:                 text = T ("Tester ma voix"); break;
    }
    g.setColour (Theme::text);
    g.setFont (Theme::font (14.0f, true));
    g.drawText (text, r.withTrimmedLeft (38.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);
}

//==============================================================================
EffectsPage::EffectsPage (AppContext& c) : ctx (c)
{
    auto& voice = ctx.engine.voice;

    favourites.addTokens (ctx.settings.getString ("fx.favourites"), ",", {});
    favourites.removeEmptyStrings();

    // --- Barre du haut ---
    search.onTextChange = [this] { applyFilter (true); };
    search.onEscapeKey = [this] { if (auto* p = getParentComponent()) p->grabKeyboardFocus(); };
    addAndMakeVisible (search);

    categories.add (T ("Tous"));
    categories.add (T ("Favoris"));
    categories.add (T ("Mes voix"));
    categories.addArray (getEffectCategories());
    std::vector<ChipBar::Chip> chipList;
    for (int i = 0; i < categories.size(); ++i)
        chipList.push_back ({ categories[i], -1, i == 1 });
    chips.setChips (chipList);
    chips.onChange = [this] (int) { applyFilter (true); };
    addAndMakeVisible (chips);


    // --- Cartes ---
    for (int i = 0; i < voice.getNumEffects(); ++i)
    {
        auto& fx = voice.getEffect (i);
        auto* card = cards.add (new EffectCard (fx.getId(), fx.getName(), fx.getDescription(), fx.getColour()));
        card->setFavourite (favourites.contains (fx.getId()));
        card->onClick = [this, i]
        {
            auto& v = ctx.engine.voice;
            // Cliquer sur l'effet déjà choisi alors qu'il est coupé le réactive.
            if (v.selected.load() == i && ! v.enabled.load() && ! ctx.presets.hasActive())
                v.enabled = true;
            uisound::play (UiSound::select, 1.0f, effectNote (i));
            selectEffect (i);
        };
        card->onFavourite = [this, i] { toggleFavourite (i); };
        cardsHolder.addAndMakeVisible (card);
    }

    rebuildPresetCards();

    cardsViewport.setViewedComponent (&cardsHolder, false);
    cardsViewport.setScrollBarsShown (true, false);
    cardsViewport.setScrollBarThickness (10);
    addAndMakeVisible (cardsViewport);

    // --- Panneau de droite ---
    resetButton.setClickingTogglesState (false);
    resetButton.onClick = [this]
    {
        if (shownIndex < 0) return;
        if (ctx.presets.hasActive())          // voix enregistrée : on annule les changements
        {
            ctx.presets.revertActive();
            return;
        }
        auto& fx = ctx.engine.voice.getEffect (shownIndex);
        for (int p = 0; p < fx.getNumParams(); ++p)
            ctx.settings.remove (fxKey (fx.getId(), fx.getSpec (p).id));
        ctx.settings.remove (fxKey (fx.getId(), "dosage"));
        ctx.settings.remove (fxKey (fx.getId(), "volume"));
        if (auto* api = CustomEffectApi::of (fx))     // « Mon effet » : chaîne de départ
        {
            ctx.settings.remove (fxKey (fx.getId(), "~state"));
            api->setDesc ({ chain::makeBrick (chain::Type::eq3) });
            if (chainEditor != nullptr) chainEditor->refresh();
        }
        // les curseurs glissent jusqu'à leur valeur par défaut (et l'effet suit en douceur)
        for (auto* s : sliders) s->animateTo (s->getDefault());
        if (dosageSlider) dosageSlider->animateTo (dosageSlider->getDefault());
        if (volumeSlider) volumeSlider->animateTo (volumeSlider->getDefault());
    };
    addAndMakeVisible (resetButton);

    testButton.onClick = [this] { startVoiceTest(); };
    addAndMakeVisible (testButton);

    combineBox.setTooltip (T ("Ajoute un 2e effet après celui-ci (ex. Démon + Talkie-walkie)"));
    combineBox.onChange = [this]
    {
        const int id = combineBox.getSelectedId();
        auto& v = ctx.engine.voice;
        const int idx = id >= 2 ? id - 2 : -1;
        v.secondary = idx;
        if (! ctx.presets.noteLiveEdit())       // (voix enregistrée active : c'est un changement de la voix)
            ctx.settings.set ("fx.second", idx >= 0 ? v.getEffect (idx).getId() : juce::String());
        sync();
    };
    detailContent.addAndMakeVisible (combineBox);

    // Barre « Mes voix » du panneau de droite
    saveButton.setTooltip (T ("Garde ces réglages sous un nom, pour les retrouver dans « Mes voix » (et leur donner un raccourci)"));
    saveButton.onClick = [this] { promptSaveNew (saveButton); };
    importButton.setTooltip (T ("Ajoute une voix reçue d'un pote (fichier .voixlab)"));
    importButton.onClick = [this] { importPreset(); };
    updateButton.setTooltip (T ("Enregistre tes changements dans cette voix"));
    updateButton.onClick = [this]
    {
        ctx.presets.updateActive();
        uisound::play (UiSound::select);
        if (auto* p = ctx.presets.find (ctx.presets.getActiveUid()))
            toast.show (T ("« ") + p->name + T (" » mise à jour."));
    };
    saveAsButton.setTooltip (T ("Garde ces réglages comme une nouvelle voix (celle-ci ne change pas)"));
    saveAsButton.onClick = [this] { promptSaveNew (saveAsButton); };
    revertButton.setTooltip (T ("Revient aux réglages enregistrés de cette voix"));
    revertButton.onClick = [this] { ctx.presets.revertActive(); uisound::play (UiSound::toggleOff, 0.8f); };
    menuButton.setTooltip (T ("Renommer, dupliquer, exporter, supprimer…"));
    menuButton.onClick = [this]
    {
        uisound::play (UiSound::popup);
        showPresetMenu (ctx.presets.getActiveUid(), menuButton, true);
    };
    for (auto* b : { &saveButton, &importButton, &updateButton, &saveAsButton, &revertButton, &menuButton })
        addChildComponent (b);

    importCard.setTooltip (T ("Ajoute une voix reçue d'un pote. Tu peux aussi glisser le fichier .voixlab sur la fenêtre."));
    importCard.onClick = [this] { importPreset(); };
    cardsHolder.addChildComponent (importCard);

    toast.onLayoutNeeded = [this] { layoutToast(); };
    addChildComponent (toast);

    detailViewport.setViewedComponent (&detailContent, false);
    detailViewport.setScrollBarsShown (true, false);
    detailViewport.setScrollBarThickness (10);
    addAndMakeVisible (detailViewport);
    detailContent.painter = [this] (juce::Graphics& g)
    {
        if (volumeFirst && ! volumeBlockArea.isEmpty())
        {
            // bloc « Volume » mis en avant
            auto b = volumeBlockArea.toFloat();
            g.setColour (Theme::panel2.withAlpha (0.55f));
            g.fillRoundedRectangle (b, 12.0f);
            g.setColour (Theme::border.withAlpha (0.8f));
            g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);
            if (verdictText.isNotEmpty())
            {
                g.setColour (verdictColour);
                g.setFont (Theme::font (12.5f, true));
                g.drawText (verdictText, verdictArea, juce::Justification::centredLeft, true);
            }
        }
        else if (volumeSlider != nullptr)
        {
            g.setColour (Theme::border);
            g.drawHorizontalLine (volumeSlider->getY() - 14, 0.0f, (float) detailContent.getWidth() - 12.0f);
        }
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f, true));
        g.drawText (T ("Combiner avec un 2e effet"), combineCaption, juce::Justification::bottomLeft);
    };

    applyFilter (false);
    showDetail (juce::jlimit (0, voice.getNumEffects() - 1, voice.selected.load()));
}

EffectsPage::~EffectsPage()
{
    cancelPendingUpdate();
    ctx.engine.uiSounds.keepOpen = false;
}

void EffectsPage::visibilityChanged()
{
    if (! isVisible()) return;
    int k = 0;
    for (auto* c : presetCards)
        if (c->isVisible()) c->appear ((float) juce::jmin (k++, 14) * 22.0f);
    for (int i = 0; i < cards.size(); ++i)
        if (cards[i]->isVisible())
            cards[i]->appear ((float) juce::jmin (k++, 14) * 22.0f);
}

//==============================================================================
void EffectsPage::applyFilter (bool animate)
{
    const int cat = chips.getSelected();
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

    int shown = 0;
    // Mes voix d'abord (dans « Tous » et « Mes voix »)
    for (int k = 0; k < presetCards.size(); ++k)
    {
        auto* p = ctx.presets.find (presetUids[k]);
        const bool ok = p != nullptr && (cat == kChipAll || cat == kChipVoices)
                        && matches (p->name + " " + ctx.presets.describe (*p) + T (" ma voix mes voix"));
        presetCards[k]->setVisible (ok);
        if (ok)
        {
            if (animate) presetCards[k]->appear ((float) juce::jmin (shown, 14) * 22.0f);
            ++shown;
        }
    }

    for (int i = 0; i < cards.size(); ++i)
    {
        auto& fx = voice.getEffect (i);
        bool ok = cat == kChipAll || (cat == kChipFav ? favourites.contains (fx.getId())
                                     : (cat >= kChipFirstCategory && fx.getCategory() == categories[cat]));
        ok = ok && matches (fx.getName() + " " + fx.getDescription() + " " + fx.getCategory());
        cards[i]->setVisible (ok);
        if (ok)
        {
            if (animate) cards[i]->appear ((float) juce::jmin (shown, 14) * 22.0f);
            ++shown;
        }
    }

    chips.setCount (kChipFav, favourites.size());
    chips.setCount (kChipVoices, ctx.presets.size());
    importCard.setVisible (cat == kChipVoices && q.isEmpty());
    if (shown == 0)
    {
        if (cat == kChipFav && q.isEmpty())
            emptyMessage = T ("Pas encore de favori : clique sur l'étoile d'un effet pour le retrouver ici.");
        else if (cat == kChipVoices && q.isEmpty())
            emptyMessage = T ("Pas encore de voix enregistrée : règle un effet comme tu l'aimes, puis clique sur "
                              "« Enregistrer comme voix » à droite. Tu pourras lui donner un raccourci clavier.");
        else
            emptyMessage = T ("Aucun effet ne correspond à « ") + search.getText().trim() + T (" ».");
    }
    else
        emptyMessage.clear();

    layoutCards();
    cardsViewport.setViewPosition (0, 0);
    repaint (emptyArea);
}

void EffectsPage::toggleFavourite (int index)
{
    const auto id = ctx.engine.voice.getEffect (index).getId();
    if (favourites.contains (id)) favourites.removeString (id);
    else favourites.add (id);
    saveFavourites();
    chips.setCount (kChipFav, favourites.size());
    if (chips.getSelected() == kChipFav) applyFilter (false);
}

void EffectsPage::saveFavourites()
{
    ctx.settings.set ("fx.favourites", favourites.joinIntoString (","));
}

void EffectsPage::selectEffect (int index)
{
    ctx.presets.selectEffect (index);    // (quitte la voix enregistrée active s'il y en a une)
    sync();
}

void EffectsPage::sync()
{
    auto& voice = ctx.engine.voice;
    const int sel = voice.selected.load();
    const int second = voice.secondary.load();
    const bool enabled = voice.enabled.load();
    const float level = ctx.engine.getVoiceLevelForUi();

    const auto activeUid = ctx.presets.getActiveUid();
    for (int i = 0; i < cards.size(); ++i)
    {
        cards[i]->setSelected (i == sel && activeUid.isEmpty());
        cards[i]->setActive (enabled);
        cards[i]->setCombined (i == second && i != sel);
        cards[i]->setHotkey (ctx.hotkeys.getBinding ("fx.select." + voice.getEffect (i).getId()).displayParts());
        if (i == sel) cards[i]->setLevel (level);
    }
    for (int k = 0; k < presetCards.size(); ++k)
    {
        const bool on = presetUids[k] == activeUid;
        presetCards[k]->setSelected (on);
        presetCards[k]->setActive (enabled);
        presetCards[k]->setHotkey (ctx.hotkeys.getBinding (PresetManager::actionFor (presetUids[k])).displayParts());
        if (on) presetCards[k]->setLevel (level);
    }

    if (sel != shownIndex || activeUid != shownPresetUid)
        showDetail (sel, true);
    else
    {
        const int wanted = second >= 0 ? second + 2 : 1;
        if (combineBox.getSelectedId() != wanted)
            combineBox.setSelectedId (wanted, juce::dontSendNotification);
    }

    if (ctx.presets.hasActive() && ctx.presets.isModified() != shownModified)
        updatePresetBar();

    // « Mon effet » : libère les anciennes chaînes que le fil audio n'utilise plus
    for (int i = 0; i < voice.getNumEffects(); ++i)
        if (auto* api = CustomEffectApi::of (voice.getEffect (i))) api->collectGarbage();


    // Niveau envoyé (Naturel)
    if (sendMeter != nullptr)
    {
        const float pk = ctx.engine.takeVoiceSendPeak();
        sendMeter->push (pk, ctx.engine.takeLimiterGain());
        updateAutoLevel (pk);
        updateVerdict();
    }

    // Test de voix
    auto& eng = ctx.engine;
    const int ts = eng.getVoiceTestState();
    if (ts == AudioEngine::testRecording)
        testButton.setState (VoiceTestButton::State::recording, eng.getVoiceTestProgress());
    else if (ts == AudioEngine::testReady)
    {
        if (eng.playVoiceTest())
        {
            testWasPlaying = true;
            if (testMessage.isNotEmpty()) { testMessage.clear(); resized(); }
        }
        else
        {
            eng.uiSounds.keepOpen = false;
            testMessage = T ("Impossible de te faire réécouter : ") + (eng.uiSounds.getProblem().isNotEmpty()
                              ? eng.uiSounds.getProblem() : T ("aucune sortie disponible."));
            uisound::play (UiSound::error);
            resized();
        }
    }
    else if (eng.uiSounds.isPlayingRecording())
        testButton.setState (VoiceTestButton::State::playing, eng.uiSounds.getRecordingProgress());
    else
    {
        if (testWasPlaying) { testWasPlaying = false; eng.uiSounds.keepOpen = false; }
        testButton.setState (VoiceTestButton::State::idle, 0.0f);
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

    if (! eng.isMainRunning())
    {
        testMessage = T ("Le micro n'est pas ouvert (onglet Réglages).");
        uisound::play (UiSound::error);
        resized();
        return;
    }
    eng.uiSounds.keepOpen = true;
    eng.uiSounds.update();                       // ouvre la sortie pendant que tu parles
    if (testMessage.isNotEmpty()) { testMessage.clear(); resized(); }
    uisound::play (UiSound::toggleOn, 0.8f);
    eng.startVoiceTest (kTestSeconds);
}

void EffectsPage::refreshCombineBox()
{
    auto& v = ctx.engine.voice;
    combineBox.clear (juce::dontSendNotification);
    combineBox.addItem (T ("Aucun"), 1);
    for (int i = 0; i < v.getNumEffects(); ++i)
        if (i != shownIndex)
            combineBox.addItem (v.getEffect (i).getName(), i + 2);
    const int second = v.secondary.load();
    combineBox.setSelectedId (second >= 0 && second != shownIndex ? second + 2 : 1, juce::dontSendNotification);
}

void EffectsPage::showDetail (int index, bool force)
{
    if (index == shownIndex && ! force) return;
    shownIndex = index;
    shownPresetUid = ctx.presets.getActiveUid();

    auto& fx = ctx.engine.voice.getEffect (index);
    const auto colour = fx.getColour();

    sliders.clear();
    for (int p = 0; p < fx.getNumParams(); ++p)
    {
        const auto& spec = fx.getSpec (p);
        auto* s = sliders.add (new ParamSlider (spec.name, spec.lowLabel, spec.highLabel, spec.format,
                                                colour, spec.defaultValue, spec.steps));
        s->setValue (fx.getParam (p));
        if (spec.markerPos >= 0.0f)
            s->setMarker (spec.markerPos, spec.markerLabel);
        s->onChange = [this, index, p] (float v)
        {
            auto& e = ctx.engine.voice.getEffect (index);
            e.setParam (p, v);
            if (! ctx.presets.noteLiveEdit())         // voix enregistrée active : brouillon, pas les réglages de base
                ctx.settings.set (fxKey (e.getId(), e.getSpec (p).id), v);
        };
        detailContent.addAndMakeVisible (s);
    }

    chainEditor.reset();
    if (CustomEffectApi::of (fx) != nullptr)
    {
        chainEditor = std::make_unique<ChainEditor> (fx, colour);
        chainEditor->onEdited = [this, index]
        {
            auto& e = ctx.engine.voice.getEffect (index);
            if (! ctx.presets.noteLiveEdit())          // voix enregistrée active : brouillon
                saveEffectExtraState (ctx.settings, e);
        };
        chainEditor->onLayoutChanged = [this] { resized(); };
        chainEditor->onMessage = [this] (const juce::String& m, bool warning) { toast.show (m, {}, nullptr, warning, 9000); };
        detailContent.addAndMakeVisible (*chainEditor);
    }

    auto dbFormat = [this, index] (float v)
    {
        const int db = juce::roundToInt (ctx.engine.voice.getEffect (index).volumeToDb (v));
        return (db > 0 ? "+" : "") + juce::String (db) + " dB";
    };

    dosageSlider.reset();
    if (fx.hasDosage())
    {
        dosageSlider = std::make_unique<ParamSlider> (T ("Dosage"), T ("Voix normale"), T ("Effet à fond"), nullptr, colour, 1.0f);
        dosageSlider->setValue (fx.dosage.load());
        dosageSlider->onChange = [this, index] (float v)
        {
            auto& e = ctx.engine.voice.getEffect (index);
            e.dosage = v;
            if (! ctx.presets.noteLiveEdit())
                ctx.settings.set (fxKey (e.getId(), "dosage"), v);
        };
        detailContent.addAndMakeVisible (*dosageSlider);
    }

    volumeFirst = fx.isVolumeFirst();
    if (volumeFirst)
    {
        const auto maxTxt = T ("Plus fort (+") + juce::String (juce::roundToInt (fx.getVolumeMaxDb())) + " dB)";
        volumeSlider = std::make_unique<ParamSlider> (T ("Volume de ta voix"), T ("Plus bas"), maxTxt, dbFormat, colour, 0.5f);
        volumeSlider->setMarker (0.5f, T ("0 dB"));
    }
    else
        volumeSlider = std::make_unique<ParamSlider> (T ("Volume"), T ("Plus bas"), T ("Plus fort"), dbFormat, colour, 0.5f);
    volumeSlider->setValue (fx.volume.load());
    volumeSlider->onChange = [this, index] (float v)
    {
        auto& e = ctx.engine.voice.getEffect (index);
        e.volume = v;
        if (! ctx.presets.noteLiveEdit())
            ctx.settings.set (fxKey (e.getId(), "volume"), v);
    };
    detailContent.addAndMakeVisible (*volumeSlider);

    sendMeter.reset();
    autoLevelButton.reset();
    autoMeasuring = false;
    autoMessage.clear();
    verdictText.clear();
    if (volumeFirst)
    {
        sendMeter = std::make_unique<SendMeter>();
        detailContent.addAndMakeVisible (*sendMeter);
        autoLevelButton = std::make_unique<IconButton> (icons::Ui::wand, T ("Parle normalement 4 secondes : VoixLab règle le volume pour toi"), false);
        autoLevelButton->setLabel (T ("Auto"));
        autoLevelButton->onClick = [this] { startAutoLevel(); };
        detailContent.addAndMakeVisible (*autoLevelButton);
    }

    hotkeyButton = std::make_unique<HotkeyButton> (ctx.hotkeys, shownPresetUid.isNotEmpty() ? PresetManager::actionFor (shownPresetUid)
                                                                                         : "fx.select." + fx.getId());
    hotkeyButton->onChanged = [this] { ctx.saveHotkeys(); sync(); };
    addAndMakeVisible (*hotkeyButton);
    resetButton.setTooltip (shownPresetUid.isNotEmpty() ? T ("Annuler les changements : revenir aux réglages enregistrés de cette voix")
                                                        : T ("Remettre les curseurs de cet effet par défaut"));

    refreshCombineBox();
    updatePresetBar();
    resized();
    repaint();
    anim::fadeIn (detailViewport, 220.0f, 10.0f);
}


//==============================================================================
void EffectsPage::paint (juce::Graphics& g)
{
    if (emptyMessage.isNotEmpty())
    {
        auto r = emptyArea.toFloat();
        icons::draw (g, icons::get (chips.getSelected() == kChipFav ? icons::Ui::star
                                    : (chips.getSelected() == kChipVoices ? icons::Ui::save : icons::Ui::search)),
                     r.withSizeKeepingCentre (40.0f, 40.0f).translated (0.0f, -36.0f), Theme::textFaint, 1.6f);
        g.setColour (Theme::textDim);
        drawWrappedText (g, emptyMessage, emptyArea.withSizeKeepingCentre (juce::jmin (380, emptyArea.getWidth() - 20), 60).translated (0, 10),
                         Theme::font (14.0f), Theme::textDim, juce::Justification::centredTop);
    }

    if (shownIndex < 0) return;
    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    const auto* preset = ctx.presets.find (shownPresetUid);
    const auto colour = preset != nullptr ? ctx.presets.colourOf (*preset) : fx.getColour();

    auto panel = detailArea.toFloat();
    Theme::drawPanel (g, panel, 16.0f);

    // Bandeau coloré en haut du panneau
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (panel, 16.0f);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.26f), panel.getX(), panel.getY(),
                                                 colour.withAlpha (0.0f), panel.getX(), panel.getY() + 130.0f, false));
        g.fillRect (panel.withHeight (130.0f));
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.18f), panel.getRight(), panel.getY(),
                                                 colour.withAlpha (0.0f), panel.getRight() - 220.0f, panel.getY() + 90.0f, true));
        g.fillRect (panel.withHeight (130.0f));
    }

    auto head = detailHeader.toFloat();
    auto tile = head.removeFromLeft (56.0f).withSizeKeepingCentre (56.0f, 56.0f).withY (head.getY());
    if (preset != nullptr && preset->image.isValid())
        icons::drawImageTile (g, preset->image, tile, colour, 0.8f);
    else
        icons::drawEffectTile (g, preset != nullptr ? ctx.presets.iconOf (*preset) : fx.getId(), tile, colour, 0.8f);
    head.removeFromLeft (14.0f);

    auto titleRow = head.removeFromTop (30.0f);
    // catégorie dans une petite pastille (« MA VOIX » pour une voix enregistrée)
    const auto cf = Theme::font (11.0f, true);
    const auto cat = preset != nullptr ? T ("MA VOIX") : fx.getCategory().toUpperCase();
    const float cw = (float) cf.getStringWidth (cat) + 16.0f;
    auto catPill = titleRow.removeFromRight (cw).withSizeKeepingCentre (cw, 20.0f);
    g.setColour (colour.withAlpha (0.18f));
    g.fillRoundedRectangle (catPill, 10.0f);
    g.setColour (colour.brighter (0.6f));
    g.setFont (cf);
    g.drawText (cat, catPill, juce::Justification::centred);

    const auto title = preset != nullptr ? preset->name : fx.getName();
    const auto tf = Theme::font (23.0f, true);
    g.setColour (Theme::text);
    g.setFont (tf);
    if (preset != nullptr && shownModified)
    {
        // pastille « modifiée » juste après le nom
        const auto mf = Theme::font (10.5f, true);
        const auto mt = T ("MODIFIÉE");
        const float mw = (float) mf.getStringWidth (mt) + 16.0f;
        const float nw = juce::jmin ((float) tf.getStringWidth (title), titleRow.getWidth() - mw - 16.0f);
        g.drawText (title, titleRow.withWidth (nw + 2.0f), juce::Justification::centredLeft, true);
        auto pill = juce::Rectangle<float> (titleRow.getX() + nw + 10.0f, titleRow.getCentreY() - 9.0f, mw, 18.0f);
        g.setColour (Theme::orange.withAlpha (0.18f));
        g.fillRoundedRectangle (pill, 9.0f);
        g.setColour (Theme::orange.brighter (0.3f));
        g.setFont (mf);
        g.drawText (mt, pill, juce::Justification::centred);
    }
    else
        g.drawText (title, titleRow.withTrimmedRight (8.0f), juce::Justification::centredLeft, true);

    const auto desc = preset != nullptr ? T ("Voix enregistrée, basée sur ") + ctx.presets.describe (*preset) + T (". ") + fx.getDescription()
                                        : fx.getDescription();
    drawWrappedText (g, desc, head.toNearestInt().withTrimmedTop (2), Theme::font (13.5f), Theme::textDim);

    // Barre « Mes voix » : état de la voix enregistrée
    if (preset != nullptr && ! shownModified && ! presetBarArea.isEmpty())
    {
        auto bar = presetBarArea.toFloat().withTrimmedRight ((float) menuButton.getWidth() + 10.0f);
        icons::draw (g, icons::get (icons::Ui::check), bar.removeFromLeft (20.0f).withSizeKeepingCentre (18.0f, 18.0f), Theme::green, 2.2f);
        bar.removeFromLeft (8.0f);
        g.setColour (Theme::green.brighter (0.2f));
        g.setFont (Theme::font (13.5f, true));
        g.drawText (T ("Enregistrée dans Mes voix"), bar, juce::Justification::centredLeft, true);
    }

    // Barre du bas (fixe) : test de voix, raccourci, réinitialiser
    g.setColour (Theme::border.withAlpha (0.8f));
    g.drawHorizontalLine (detailBottom.getY() - 10, (float) detailBottom.getX(), (float) detailBottom.getRight());
    if (testMessage.isNotEmpty())
        drawWrappedText (g, testMessage, detailBottom.withTrimmedTop (46), Theme::font (12.5f), Theme::orange);
}

void EffectsPage::paintOverChildren (juce::Graphics& g)
{
    // Fondu en bas des listes qui défilent : on devine qu'il y a la suite
    auto fade = [&g] (juce::Viewport& vp, juce::Colour c)
    {
        auto* content = vp.getViewedComponent();
        if (content == nullptr) return;
        const auto b = vp.getBounds().toFloat();
        if (content->getHeight() - vp.getViewPositionY() > vp.getHeight() + 2)
        {
            auto r = b.withTop (b.getBottom() - 28.0f).withTrimmedRight (14.0f);
            g.setGradientFill (juce::ColourGradient (c.withAlpha (0.0f), r.getX(), r.getY(), c, r.getX(), r.getBottom(), false));
            g.fillRect (r);
        }
    };
    fade (cardsViewport, Theme::bg);
    fade (detailViewport, Theme::panel.darker (0.06f));
}

void EffectsPage::layoutCards()
{
    const int gap = 4, cardH = 84;     // les cartes ont déjà une marge intérieure de 5 px (ombre / lueur)
    const int w = cardsViewport.getWidth() - 12;
    const int cols = juce::jmax (1, (w + gap) / (250 + gap));
    const int cardW = (w - gap * (cols - 1)) / cols;

    int visibleIndex = 0;
    auto place = [&] (EffectCard* card)
    {
        if (! card->isVisible()) return;
        card->setBounds ((visibleIndex % cols) * (cardW + gap), (visibleIndex / cols) * (cardH + gap), cardW, cardH);
        ++visibleIndex;
    };
    for (auto* card : presetCards) place (card);      // Mes voix en premier
    if (importCard.isVisible())                        // … puis « Importer une voix » (vue Mes voix)
    {
        importCard.setBounds ((visibleIndex % cols) * (cardW + gap), (visibleIndex / cols) * (cardH + gap), cardW, cardH);
        ++visibleIndex;
    }
    for (auto* card : cards) place (card);
    const int rows = (visibleIndex + cols - 1) / cols;
    cardsHolder.setSize (w, juce::jmax (0, rows * cardH + juce::jmax (0, rows - 1) * gap + 6));
}

void EffectsPage::resized()
{
    auto r = getLocalBounds().reduced (20, 14);

    // Barre du haut : recherche | filtres | dé
    auto top = r.removeFromTop (40);
    search.setBounds (top.removeFromLeft (juce::jlimit (200, 280, top.getWidth() / 4)));
    top.removeFromLeft (12);
    top.removeFromRight (10);
    chips.setBounds (top.withSizeKeepingCentre (top.getWidth(), 34));
    r.removeFromTop (14);

    auto left = r.removeFromLeft ((int) (r.getWidth() * 0.56f));
    r.removeFromLeft (16);
    detailArea = r;

    cardsViewport.setBounds (left.withTrimmedLeft (-5).withTrimmedTop (-5));
    emptyArea = left.withTrimmedTop (40).withHeight (juce::jmin (220, left.getHeight()));
    layoutCards();

    // Détail : en-tête | réglages (défilent si besoin) | barre du bas toujours visible
    auto inner = detailArea.reduced (22, 20);
    detailHeader = inner.removeFromTop (80);
    inner.removeFromTop (8);
    presetBarArea = inner.removeFromTop (36);
    inner.removeFromTop (14);
    layoutPresetBar();
    layoutToast();
    detailBottom = inner.removeFromBottom (testMessage.isNotEmpty() ? 42 + 40 : 42);
    {
        auto bottom = detailBottom.withHeight (42);
        resetButton.setBounds (bottom.removeFromRight (42));
        bottom.removeFromRight (8);
        testButton.setBounds (bottom.removeFromLeft (juce::jmin (176, bottom.getWidth() / 2)));
        bottom.removeFromLeft (8);
        if (hotkeyButton) hotkeyButton->setBounds (bottom);
    }
    inner.removeFromBottom (20);
    layoutDetail (inner);
}

void EffectsPage::layoutDetail (juce::Rectangle<int> area)
{
    detailViewport.setBounds (area.withTrimmedRight (-12));   // la barre de défilement déborde un peu dans la marge

    auto layout = [this] (int width, int availableH) -> int
    {
        const int sh = 64, gap = 16;
        const int volBlockH = volumeFirst ? 14 + sh + 6 + 30 + 22 + 14 + 18 : 0;   // bloc Volume (Naturel)
        const int restH = 20 + sh + 12 + 20 + 34 + 6 + volBlockH;   // réglages communs + combiner
        juce::Rectangle<int> inner (0, 0, width, 10000);

        if (volumeFirst)
        {
            auto blk = inner.removeFromTop (volBlockH - 18);
            volumeBlockArea = blk;
            blk = blk.reduced (14, 14);
            volumeSlider->setBounds (blk.removeFromTop (sh));
            blk.removeFromTop (6);
            auto row = blk.removeFromTop (30);
            autoLevelButton->setBounds (row.removeFromRight (92));
            row.removeFromRight (14);
            sendMeter->setBounds (row.withTrimmedTop (4));
            verdictArea = blk.removeFromTop (22);
            inner.removeFromTop (18);
        }
        else volumeBlockArea = {};

        if (sliders.size() > 4)
        {
            const int colGap = 22;
            const int colW = (width - colGap) / 2;
            const int rows = (sliders.size() + 1) / 2;
            const int rowH = juce::jlimit (sh + 6, sh + gap, (availableH - restH) / rows);
            auto block = inner.removeFromTop (rows * rowH);
            for (int i = 0; i < sliders.size(); ++i)
                sliders[i]->setBounds (block.getX() + (i % 2) * (colW + colGap), block.getY() + (i / 2) * rowH, colW, sh);
        }
        else if (! sliders.isEmpty())
        {
            const int rowH = juce::jlimit (sh + 6, sh + gap, (availableH - restH) / sliders.size());
            for (auto* s : sliders)
            {
                s->setBounds (inner.removeFromTop (sh));
                inner.removeFromTop (rowH - sh);
            }
        }

        if (chainEditor != nullptr)
            chainEditor->setBounds (inner.removeFromTop (chainEditor->getIdealHeight (width)));

        inner.removeFromTop (20);
        auto row = inner.removeFromTop (sh);
        if (dosageSlider)
        {
            dosageSlider->setBounds (row.removeFromLeft (row.getWidth() / 2 - 11));
            row.removeFromLeft (22);
        }
        if (volumeSlider && ! volumeFirst) volumeSlider->setBounds (row);
        else if (dosageSlider && volumeFirst) dosageSlider->setBounds (dosageSlider->getBounds().withWidth (width));
        inner.removeFromTop (12);

        combineCaption = inner.removeFromTop (20);
        combineBox.setBounds (inner.removeFromTop (34));
        return inner.getY() + 6;
    };

    const int h = area.getHeight();
    int contentH = layout (area.getWidth(), h);
    const bool scrolls = contentH > h;
    if (scrolls)                               // ça ne tient pas : on laisse la place de la barre de défilement
        contentH = layout (area.getWidth() - 4, h);
    detailContent.setSize (area.getWidth() + 12, contentH);

    // Si ça défile, la molette fait défiler le panneau (au lieu de bouger les curseurs)
    for (auto* s : sliders) s->setScrollWheelEnabled (! scrolls);
    if (dosageSlider) dosageSlider->setScrollWheelEnabled (! scrolls);
    if (volumeSlider) volumeSlider->setScrollWheelEnabled (! scrolls);
    detailContent.repaint();
}

//==============================================================================
// Naturel : réglage automatique du volume
// On écoute 4 s, on garde les crêtes des moments où tu parles, et on règle le volume pour que tes
// crêtes « habituelles » (90e centile) arrivent vers -6 dBFS : fort et clair, sans saturer.

void EffectsPage::startAutoLevel()
{
    if (! ctx.engine.isMainRunning())
    {
        autoMessage = T ("Le micro n'est pas ouvert (onglet Réglages).");
        autoMessageAt = juce::Time::getMillisecondCounterHiRes();
        uisound::play (UiSound::error);
        updateVerdict();
        return;
    }
    autoMeasuring = true;
    autoStartMs = juce::Time::getMillisecondCounterHiRes();
    autoPeaks.clear();
    autoMessage.clear();
    if (autoLevelButton) autoLevelButton->setToggleState (true, juce::dontSendNotification);
    uisound::play (UiSound::toggleOn, 0.8f);
    updateVerdict();
}

void EffectsPage::updateAutoLevel (float peak)
{
    if (! autoMeasuring) return;
    autoPeaks.push_back (peak);
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - autoStartMs;
    if (elapsed < 4000.0) return;

    autoMeasuring = false;
    if (autoLevelButton) autoLevelButton->setToggleState (false, juce::dontSendNotification);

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
    if (volumeSlider) volumeSlider->animateTo (juce::jlimit (0.0f, 1.0f, v), 600.0f);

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
    juce::Colour c = Theme::textDim;
    if (autoMessage.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() - autoMessageAt > 7000.0)
        autoMessage.clear();
    if (autoMeasuring)
    {
        const int left = juce::jmax (1, 4 - (int) ((juce::Time::getMillisecondCounterHiRes() - autoStartMs) / 1000.0));
        t = T ("Parle normalement… ") + juce::String (left) + " s";
        c = Theme::accent2;
    }
    else if (autoMessage.isNotEmpty()) { t = autoMessage; c = autoMessage.startsWith (T ("Réglé")) ? Theme::green : Theme::orange; }
    else switch (sendMeter->getVerdict())
    {
        case SendMeter::Verdict::silent: t = T ("Parle pour voir ton niveau."); break;
        case SendMeter::Verdict::low:    t = T ("Un peu faible : monte le volume (ou « Réglage auto »)."); c = Theme::accent2; break;
        case SendMeter::Verdict::good:   t = T ("Bon niveau."); c = Theme::green; break;
        case SendMeter::Verdict::loud:   t = T ("Très fort : le limiteur évite la saturation, tu peux baisser un peu."); c = Theme::orange; break;
    }
    if (t != verdictText || c != verdictColour)
    {
        verdictText = t; verdictColour = c;
        detailContent.repaint (verdictArea);
    }
}

//==============================================================================
// « Mes voix »

void EffectsPage::rebuildPresetCards()
{
    auto& voice = ctx.engine.voice;
    presetCards.clear();
    presetUids.clear();
    for (int k = 0; k < ctx.presets.size(); ++k)
    {
        const auto& p = ctx.presets.get (k);
        const int base = voice.indexOf (p.main.effectId);
        const auto colour = base >= 0 ? voice.getEffect (base).getColour() : Theme::accent;
        auto* card = presetCards.add (new EffectCard (p.main.effectId, p.name, ctx.presets.describe (p), colour));
        card->setPresetStyle (true);
        card->setLook (ctx.presets.iconOf (p), ctx.presets.colourOf (p), p.image);
        const auto uid = p.uid;
        presetUids.add (uid);
        card->onClick = [this, uid, base]
        {
            auto& v = ctx.engine.voice;
            // Cliquer sur la voix déjà choisie alors que l'effet est coupé la réactive.
            if (ctx.presets.getActiveUid() == uid && ! v.enabled.load())
                v.enabled = true;
            uisound::play (UiSound::select, 1.0f, effectNote (juce::jmax (0, base)));
            if (ctx.presets.getActiveUid() != uid)
                ctx.presets.apply (uid, false);
            sync();
        };
        juce::Component::SafePointer<EffectCard> safeCard (card);
        card->onMenu = [this, uid, safeCard] { if (safeCard != nullptr) showPresetMenu (uid, *safeCard, false); };
        cardsHolder.addAndMakeVisible (card);
    }
}

void EffectsPage::handleAsyncUpdate()
{
    // Même liste (voix appliquée, renommée, mise à jour…) : on met juste les cartes à jour.
    // Liste changée (ajout, suppression, import…) : on refait les cartes.
    juce::StringArray uids;
    for (int k = 0; k < ctx.presets.size(); ++k) uids.add (ctx.presets.get (k).uid);
    if (uids == presetUids)
    {
        for (int k = 0; k < presetCards.size(); ++k)
            if (auto* p = ctx.presets.find (presetUids[k]))
            {
                presetCards[k]->setTexts (p->name, ctx.presets.describe (*p));
                presetCards[k]->setLook (ctx.presets.iconOf (*p), ctx.presets.colourOf (*p), p->image);
            }
        chips.setCount (kChipVoices, ctx.presets.size());
    }
    else
    {
        rebuildPresetCards();
        applyFilter (false);
    }
    sync();
    if (shownIndex >= 0 && ctx.presets.getActiveUid() == shownPresetUid)
        refreshDetailValues();              // même voix (annulée, mise à jour, renommée…) : les curseurs suivent
    updatePresetBar();
    repaint (detailArea);
}

void EffectsPage::refreshDetailValues()
{
    if (shownIndex < 0) return;
    auto& fx = ctx.engine.voice.getEffect (shownIndex);
    for (int p = 0; p < sliders.size() && p < fx.getNumParams(); ++p)
        if (std::abs (sliders[p]->getValue() - fx.getParam (p)) > 1.0e-6f)
            sliders[p]->setValue (fx.getParam (p));
    if (dosageSlider && std::abs (dosageSlider->getValue() - fx.dosage.load()) > 1.0e-6f) dosageSlider->setValue (fx.dosage.load());
    if (volumeSlider && std::abs (volumeSlider->getValue() - fx.volume.load()) > 1.0e-6f) volumeSlider->setValue (fx.volume.load());
    if (chainEditor != nullptr) chainEditor->refresh();
    refreshCombineBox();
}

void EffectsPage::updatePresetBar()
{
    const bool active = ctx.presets.hasActive() && shownPresetUid == ctx.presets.getActiveUid();
    const bool modified = active && ctx.presets.isModified();
    const bool modChanged = modified != shownModified;
    shownModified = modified;

    saveButton.setVisible (! active);
    importButton.setVisible (! active);
    updateButton.setVisible (modified);
    saveAsButton.setVisible (modified);
    revertButton.setVisible (modified);
    menuButton.setVisible (active);
    layoutPresetBar();
    if (modChanged) repaint (detailArea);
}

void EffectsPage::layoutPresetBar()
{
    if (presetBarArea.isEmpty()) return;
    auto r = presetBarArea;
    const int h = r.getHeight();
    if (menuButton.isVisible())
    {
        menuButton.setBounds (r.removeFromRight (h));
        r.removeFromRight (8);
    }
    if (importButton.isVisible())
    {
        importButton.setBounds (r.removeFromRight (importButton.getIdealWidth (h)));
        r.removeFromRight (8);
    }
    if (saveButton.isVisible())
        saveButton.setBounds (r.removeFromLeft (juce::jmin (r.getWidth(), saveButton.getIdealWidth (h))));
    if (updateButton.isVisible())
    {
        // Mettre à jour | Nouvelle voix | Annuler (sans texte si la place manque)
        revertButton.setText (T ("Annuler"));
        const int need = updateButton.getIdealWidth (h) + saveAsButton.getIdealWidth (h) + revertButton.getIdealWidth (h) + 16;
        if (need > r.getWidth()) revertButton.setText ({});
        updateButton.setBounds (r.removeFromLeft (updateButton.getIdealWidth (h)));
        r.removeFromLeft (8);
        saveAsButton.setBounds (r.removeFromLeft (juce::jmin (r.getWidth(), saveAsButton.getIdealWidth (h))));
        r.removeFromLeft (8);
        revertButton.setBounds (r.removeFromLeft (juce::jmin (juce::jmax (0, r.getWidth()), revertButton.getIdealWidth (h))));
    }
}

void EffectsPage::showPresetMenu (const juce::String& uid, juce::Component& target, bool withImport)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    juce::PopupMenu m;
    m.addSectionHeader (p->name);
    if (ctx.presets.getActiveUid() != uid) m.addItem (1, T ("Utiliser cette voix"));
    m.addItem (2, T ("Renommer…"));
    m.addItem (8, T ("Icône, couleur, image…"));
    m.addItem (3, T ("Dupliquer"));
    m.addItem (7, T ("Partager (crée le fichier à envoyer)"));
    m.addItem (4, T ("Enregistrer le fichier sous…"));
    if (withImport) m.addItem (5, T ("Importer une voix…"));
    m.addSeparator();
    m.addItem (6, T ("Supprimer"));

    juce::Component::SafePointer<EffectsPage> safe (this);
    juce::Component::SafePointer<juce::Component> safeTarget (&target);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [safe, safeTarget, uid] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& self = *safe;
        switch (result)
        {
            case 1: self.ctx.presets.apply (uid, false); self.sync(); break;
            case 2: self.promptRename (uid, safeTarget != nullptr ? *safeTarget : (juce::Component&) self.menuButton); break;
            case 3:
            {
                const auto copy = self.ctx.presets.duplicate (uid);
                if (auto* c = self.ctx.presets.find (copy)) self.toast.show (T ("Copie créée : « ") + c->name + T (" ».")) ;
                break;
            }
            case 4: self.exportPreset (uid); break;
            case 7: self.sharePreset (uid); break;
            case 8: self.showAppearance (uid, safeTarget != nullptr ? *safeTarget : (juce::Component&) self.menuButton); break;
            case 5: self.importPreset(); break;
            case 6: self.deletePreset (uid); break;
            default: break;
        }
    });
}

void EffectsPage::promptSaveNew (juce::Component& near)
{
    const auto suggestion = ctx.presets.uniqueName (T ("Ma voix"));
    juce::Component::SafePointer<EffectsPage> safe (this);
    NamePrompt::show (near, T ("Enregistrer cette voix"), suggestion, T ("Enregistrer"), [safe] (juce::String name)
    {
        if (safe == nullptr) return;
        const auto uid = safe->ctx.presets.saveNew (name);
        uisound::play (UiSound::toggleOn);
        if (auto* p = safe->ctx.presets.find (uid))
            safe->toast.show (T ("« ") + p->name + T (" » ajoutée à Mes voix."), T ("Choisir son icône"), [safe, uid]
            {
                if (safe != nullptr) safe->showAppearance (uid, safe->menuButton);
            }, false, 9000);
    });
}

void EffectsPage::promptRename (const juce::String& uid, juce::Component& near)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    juce::Component::SafePointer<EffectsPage> safe (this);
    NamePrompt::show (near, T ("Renommer la voix"), p->name, T ("Renommer"), [safe, uid] (juce::String name)
    {
        if (safe == nullptr) return;
        safe->ctx.presets.rename (uid, name);
        uisound::play (UiSound::select);
    });
}

void EffectsPage::deletePreset (const juce::String& uid)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    const auto name = p->name;
    ctx.presets.remove (uid);
    uisound::play (UiSound::toggleOff);
    juce::Component::SafePointer<EffectsPage> safe (this);
    toast.show (T ("« ") + name + T (" » supprimée."), T ("Annuler"), [safe]
    {
        if (safe != nullptr && safe->ctx.presets.undoRemove())
            uisound::play (UiSound::toggleOn);
    }, false, 8000);
}

void EffectsPage::exportPreset (const juce::String& uid)
{
    auto* p = ctx.presets.find (uid);
    if (p == nullptr) return;
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VoixLab").getChildFile ("Voix");
    dir.createDirectory();
    const auto safeName = juce::File::createLegalFileName (p->name).trim();
    fileChooser = std::make_unique<juce::FileChooser> (T ("Exporter la voix « ") + p->name + T (" »"),
                                                       dir.getChildFile ((safeName.isNotEmpty() ? safeName : "voix") + PresetManager::fileExtension),
                                                       juce::String ("*") + PresetManager::fileExtension);
    juce::Component::SafePointer<EffectsPage> safe (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe, uid] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto file = fc.getResult();
        if (file == juce::File()) return;
        if (! file.hasFileExtension (PresetManager::fileExtension))
            file = file.withFileExtension (PresetManager::fileExtension);
        if (safe->ctx.presets.exportTo (uid, file))
            safe->toast.show (T ("Voix exportée : ") + file.getFullPathName() + T (". Envoie ce fichier à ton pote, il l'importe dans Mes voix."),
                              {}, nullptr, false, 9000);
        else
        {
            uisound::play (UiSound::error);
            safe->toast.show (T ("Impossible d'écrire ") + file.getFullPathName(), {}, nullptr, true);
        }
    });
}

void EffectsPage::importPreset()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VoixLab").getChildFile ("Voix");
    if (! dir.isDirectory()) dir = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
    fileChooser = std::make_unique<juce::FileChooser> (T ("Importer une voix VoixLab"), dir,
                                                       juce::String ("*") + PresetManager::fileExtension + ";*.json");
    juce::Component::SafePointer<EffectsPage> safe (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        safe->importFiles ({ file.getFullPathName() });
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
        toast.show (errors.joinIntoString (" / "), {}, nullptr, true, 9000);
        return;
    }
    uisound::play (UiSound::toggleOn);
    chips.setSelected (kChipVoices);
    applyFilter (true);
    juce::Component::SafePointer<EffectsPage> safe (this);
    const auto msg = added.size() == 1 ? T ("« ") + added[0] + T (" » importée dans Mes voix.")
                                       : juce::String (added.size()) + T (" voix importées dans Mes voix.");
    toast.show (msg + (errors.isEmpty() ? juce::String() : T (" (") + juce::String (errors.size()) + T (" fichier(s) ignoré(s))")),
                T ("L'utiliser"), [safe, lastUid]
    {
        if (safe != nullptr) { safe->ctx.presets.apply (lastUid, false); safe->sync(); }
    });
}

void EffectsPage::sharePreset (const juce::String& uid)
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
        toast.show (T ("Impossible d'écrire ") + file.getFullPathName(), {}, nullptr, true);
        return;
    }
    file.revealToUser();          // ouvre l'explorateur avec le fichier sélectionné
    uisound::play (UiSound::select);
    toast.show (T ("Fichier prêt : ") + file.getFileName() + T (". Glisse-le dans Discord ; ton pote le glisse sur sa fenêtre VoixLab."),
                {}, nullptr, false, 9000);
}

void EffectsPage::layoutToast()
{
    const auto area = cardsViewport.getBounds();
    if (area.isEmpty()) return;
    const int w = juce::jmin (area.getWidth() - 20, juce::jmax (300, toast.getIdealWidth()));
    const int h = toast.getIdealWidth() > area.getWidth() - 20 ? 64 : 50;
    toast.setBounds (area.getCentreX() - w / 2, area.getBottom() - h - 12, w, h);
}

//==============================================================================
// Apparence d'une voix : icône, couleur, image perso
namespace
{
class AppearancePicker : public juce::Component
{
public:
    AppearancePicker (AppContext& c, const juce::String& u) : ctx (c), uid (u)
    {
        auto& v = ctx.engine.voice;
        for (int i = 0; i < v.getNumEffects(); ++i)
            iconIds.add (v.getEffect (i).getId());
        imageButton.onClick = [this] { chooseImage(); };
        clearImage.onClick = [this] { if (auto* p = preset()) ctx.presets.setAppearance (uid, p->iconId, p->colour, {}); repaint(); };
        addAndMakeVisible (imageButton);
        addAndMakeVisible (clearImage);
        setSize (12 + 8 * 44, 0);
        setSize (getWidth(), layoutHeight());
    }

private:
    static const std::vector<juce::uint32>& swatches()
    {
        static const std::vector<juce::uint32> s = { 0, 0xffff5c7a, 0xffff8a3d, 0xffffc53d, 0xff56e39f, 0xff2ec4b6, 0xff4fa3ff,
                                                     0xff7c5cff, 0xffc86bff, 0xffff4fd8, 0xff9aa7b8, 0xff8d6e63, 0xfff5f5f5, 0xff2b2f3a };
        return s;
    }
    const PresetManager::Preset* preset() const { return ctx.presets.find (uid); }
    int cols() const { return 8; }
    int iconRows() const { return (iconIds.size() + cols() - 1) / cols(); }
    int layoutHeight() const { return 30 + 20 + iconRows() * 44 + 14 + 20 + 2 * 34 + 14 + 40; }
    juce::Rectangle<int> iconCell (int i) const { return { 6 + (i % cols()) * 44, 54 + (i / cols()) * 44, 40, 40 }; }
    juce::Rectangle<int> swatchCell (int i) const
    {
        const int y0 = 54 + iconRows() * 44 + 14 + 22;
        return { 6 + (i % 7) * 50, y0 + (i / 7) * 34, 44, 28 };
    }

    void paint (juce::Graphics& g) override
    {
        auto* p = preset();
        if (p == nullptr) return;
        g.setColour (Theme::text);
        g.setFont (Theme::font (16.5f, true));
        g.drawText (T ("Apparence de « ") + p->name + T (" »"), 6, 0, getWidth() - 12, 28, juce::Justification::centredLeft, true);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (12.5f, true));
        g.drawText (T ("ICÔNE"), 6, 32, 200, 18, juce::Justification::centredLeft);
        const auto col = ctx.presets.colourOf (*p);
        const auto cur = ctx.presets.iconOf (*p);
        for (int i = 0; i < iconIds.size(); ++i)
        {
            auto r = iconCell (i).toFloat();
            const bool on = ! p->image.isValid() && iconIds[i] == cur;
            const bool hov = r.contains (getMouseXYRelative().toFloat()) && isMouseOver();
            if (on || hov)
            {
                g.setColour ((on ? col : Theme::panel3).withAlpha (on ? 0.35f : 0.8f));
                g.fillRoundedRectangle (r.expanded (1.0f), 10.0f);
            }
            icons::drawEffectTile (g, iconIds[i], r.reduced (4.0f), col);
        }
        const int y0 = 54 + iconRows() * 44 + 14;
        g.setColour (Theme::textDim);
        g.drawText (T ("COULEUR"), 6, y0, 200, 18, juce::Justification::centredLeft);
        for (int i = 0; i < (int) swatches().size(); ++i)
        {
            auto r = swatchCell (i).toFloat();
            const auto sw = swatches()[(size_t) i];
            const auto c = sw == 0 ? juce::Colour (ctx.presets.colourOf ([&] { auto q = *p; q.colour = 0; return q; }())) : juce::Colour (sw);
            g.setColour (c);
            g.fillRoundedRectangle (r.reduced (2.0f), 8.0f);
            if (sw == 0)
            {
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.setFont (Theme::font (10.5f, true));
                g.drawText (T ("Effet"), r, juce::Justification::centred);
            }
            if (p->colour == sw)
            {
                g.setColour (Theme::text);
                g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 2.0f);
            }
        }
    }

    void resized() override
    {
        auto row = juce::Rectangle<int> (6, getHeight() - 40, getWidth() - 12, 36);
        imageButton.setBounds (row.removeFromLeft (imageButton.getIdealWidth (36)));
        row.removeFromLeft (8);
        clearImage.setBounds (row.removeFromLeft (clearImage.getIdealWidth (36)));
    }

    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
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

    void chooseImage()
    {
        chooser = std::make_unique<juce::FileChooser> (T ("Choisis une image pour ta voix"),
                                                       juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                       "*.png;*.jpg;*.jpeg;*.gif;*.bmp");
        juce::Component::SafePointer<AppearancePicker> safe (this);
        auto& presets = ctx.presets;
        const auto id = uid;
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe, &presets, id] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file == juce::File()) return;
            const auto data = PresetManager::encodeImage (file);
            if (data.isEmpty()) { uisound::play (UiSound::error); return; }
            if (auto* p = presets.find (id))
                presets.setAppearance (id, p->iconId, p->colour, data);
            uisound::play (UiSound::toggleOn);
            if (safe != nullptr) safe->repaint();
        });
    }

    AppContext& ctx;
    juce::String uid;
    juce::StringArray iconIds;
    ActionButton imageButton { icons::Ui::download, T ("Image perso…") };
    ActionButton clearImage { icons::Ui::close, T ("Retirer l'image") };
    std::unique_ptr<juce::FileChooser> chooser;
};
}

void EffectsPage::showAppearance (const juce::String& uid, juce::Component& near)
{
    if (ctx.presets.find (uid) == nullptr) return;
    uisound::play (UiSound::popup);
    juce::CallOutBox::launchAsynchronously (std::make_unique<AppearancePicker> (ctx, uid), near.getScreenBounds(), nullptr);
}
