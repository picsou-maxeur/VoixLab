#include "SoundboardPage.h"

namespace
{
juce::String volKey (const juce::String& k)     { return "sound." + k + ".vol"; }
juce::String loopKey (const juce::String& k)    { return "sound." + k + ".loop"; }
juce::String playAction (const juce::String& k) { return "sb.play." + k; }

juce::String formatDuration (double s)
{
    const int total = juce::roundToInt (s);
    return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
}

/** "Memes/FR" -> "Memes › FR" */
juce::String prettyFolder (const juce::String& f)
{
    return f.replace ("/", T ("  ›  "));
}
} // namespace

//==============================================================================
/** Liste des dossiers (catégories) avec le nombre de sons. */
class SoundboardPage::FolderList : public juce::Component
{
public:
    std::function<void (const juce::String&)> onSelect;

    void setData (const juce::StringArray& folderPaths, std::vector<int> counts, int total, const juce::String& selected)
    {
        rows.clear();
        rows.push_back ({ {}, T ("Tous les sons"), 0, total });
        for (int i = 0; i < folderPaths.size(); ++i)
        {
            const auto& p = folderPaths[i];
            rows.push_back ({ p, p.fromLastOccurrenceOf ("/", false, false), p.retainCharacters ("/").length(), counts[(size_t) i] });
        }
        current = selected;
        setSize (getWidth(), (int) rows.size() * rowH + 8);
        repaint();
    }

    void setSelected (const juce::String& s) { current = s; repaint(); }

    void paint (juce::Graphics& g) override
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            auto r = juce::Rectangle<int> (0, (int) i * rowH, getWidth(), rowH - 2).toFloat();
            const bool sel = row.path == current;
            const float hov = anim::follow (*this, juce::Identifier ("h" + juce::String ((int) i)), hoverRow == (int) i ? 1.0f : 0.0f, 140.0f);
            const float sl  = anim::follow (*this, juce::Identifier ("s" + juce::String ((int) i)), sel ? 1.0f : 0.0f, 200.0f);
            const auto c = i == 0 ? Theme::accent : colourForName (row.path.upToFirstOccurrenceOf ("/", false, false));

            if (hov > 0.01f || sl > 0.01f)
            {
                g.setColour (Theme::panel2.withAlpha (hov * (1.0f - sl)));
                g.fillRoundedRectangle (r, 9.0f);
                if (sl > 0.01f)
                {
                    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.28f * sl), r.getX(), r.getY(),
                                                             c.withAlpha (0.10f * sl), r.getRight(), r.getY(), false));
                    g.fillRoundedRectangle (r, 9.0f);
                    g.setColour (c.withAlpha (sl));
                    g.fillRoundedRectangle (r.getX(), r.getY() + 8.0f, 3.0f, r.getHeight() - 16.0f, 1.5f);
                }
            }

            auto content = r.reduced (12.0f, 0.0f).withTrimmedLeft ((float) row.depth * 14.0f);
            auto icon = content.removeFromLeft (18.0f).withSizeKeepingCentre (18.0f, 18.0f);
            if (i == 0) icons::draw (g, icons::get (icons::Ui::grid), icon, sel ? Theme::accent.brighter (0.5f) : Theme::textDim, 1.9f);
            else        icons::draw (g, icons::get (icons::Ui::folder), icon, c.withAlpha (sel ? 1.0f : 0.8f), 1.9f);
            content.removeFromLeft (10.0f);

            auto countArea = content.removeFromRight (34.0f);
            const auto cf = Theme::font (11.5f, true);
            const auto ct = juce::String (row.count);
            auto badge = countArea.withSizeKeepingCentre ((float) cf.getStringWidth (ct) + 12.0f, 18.0f).withRightX (countArea.getRight());
            g.setColour ((sel ? c : Theme::panel3).withAlpha (sel ? 0.3f : 0.8f));
            g.fillRoundedRectangle (badge, 9.0f);
            g.setColour (sel ? Theme::text : Theme::textDim);
            g.setFont (cf);
            g.drawText (ct, badge, juce::Justification::centred);

            g.setColour (sel ? juce::Colours::white : Theme::text.interpolatedWith (juce::Colours::white, hov));
            g.setFont (Theme::font (14.0f, sel));
            g.drawText (row.name, content.withTrimmedRight (4.0f), juce::Justification::centredLeft, true);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override  { setHover (e.y / rowH); }
    void mouseExit (const juce::MouseEvent&) override    { setHover (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = e.y / rowH;
        if (i >= 0 && i < (int) rows.size() && onSelect)
        {
            uisound::play (UiSound::click, 0.8f);
            onSelect (rows[(size_t) i].path);
        }
    }

private:
    void setHover (int i)
    {
        if (i >= (int) rows.size()) i = -1;
        if (i == hoverRow) return;
        hoverRow = i;
        if (i >= 0) uisound::play (UiSound::hover);
        setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    struct Row { juce::String path, name; int depth = 0, count = 0; };
    std::vector<Row> rows;
    juce::String current;
    int hoverRow = -1;
    static constexpr int rowH = 34;
};

//==============================================================================
SoundboardPage::SoundboardPage (AppContext& c) : ctx (c)
{
    openFolderButton.setButtonText (T ("Ouvrir le dossier"));
    openFolderButton.setTooltip (T ("Dépose tes sons ici. Crée des sous-dossiers pour les ranger par catégorie."));
    openFolderButton.onClick = [this]
    {
        auto f = ctx.library.getFolder();
        if (currentFolder.isNotEmpty())
            f = f.getChildFile (currentFolder);
        f.createDirectory();
        f.startAsProcess();
    };
    addAndMakeVisible (openFolderButton);

    refreshButton.setButtonText (T ("Actualiser"));
    refreshButton.onClick = [this] { reload(); };
    addAndMakeVisible (refreshButton);

    stopAllButton.setButtonText (T ("Stop tout"));
    stopAllButton.setColour (juce::TextButton::buttonColourId, Theme::red.withAlpha (0.25f));
    stopAllButton.onClick = [this] { stopAll(); };
    addAndMakeVisible (stopAllButton);

    hearButton.setToggleState (ctx.engine.monitorSounds.load(), juce::dontSendNotification);
    hearButton.setTooltip (T ("Entendre aussi les sons dans ton casque (nécessite « M'écouter » activé)"));
    hearButton.onClick = [this]
    {
        ctx.engine.monitorSounds = hearButton.getToggleState();
        ctx.settings.set ("monitor.sounds", hearButton.getToggleState());
    };
    addAndMakeVisible (hearButton);

    masterSlider = std::make_unique<ParamSlider> (T ("Volume général des sons"), T ("Muet"), "300 %", volume300::format,
                                                  Theme::accent, volume300::toSlider (1.0f));
    masterSlider->setMarker (0.5f, "100 %");
    masterSlider->setValue (volume300::toSlider (ctx.engine.sounds.masterGain.load()));
    masterSlider->onChange = [this] (float v)
    {
        ctx.engine.sounds.masterGain = volume300::toGain (v);
        ctx.settings.set ("sb.master", volume300::toGain (v));
    };
    addAndMakeVisible (*masterSlider);

    normaliseButton.setToggleState (ctx.engine.sounds.normalise.load(), juce::dontSendNotification);
    normaliseButton.setTooltip (T ("Met tous les sons au même niveau : plus besoin de régler chaque son à la main"));
    normaliseButton.onClick = [this]
    {
        ctx.engine.sounds.normalise = normaliseButton.getToggleState();
        ctx.settings.set ("sb.normalise", normaliseButton.getToggleState());
    };
    addAndMakeVisible (normaliseButton);

    stopAllHotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, "sb.stopall");
    stopAllHotkey->setPlaceholder (T ("+  Raccourci pour « Stop tout »"));
    stopAllHotkey->onChanged = [this] { ctx.saveHotkeys(); };
    addAndMakeVisible (*stopAllHotkey);

    // Dossiers
    folderList = std::make_unique<FolderList>();
    folderList->onSelect = [this] (const juce::String& f) { setFolder (f); };
    folderViewport.setViewedComponent (folderList.get(), false);
    folderViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (folderViewport);

    // Recherche
    searchBox.onTextChange = [this] { scheduleFilter(); };
    searchBox.onReturnKey  = [this]
    {
        if (appliedToken != filterToken) applyFilter();     // frappe encore en attente
        if (! tiles.isEmpty())        // Entrée = joue le meilleur résultat
        {
            const auto key = tiles[0]->getKey();
            select (key);
            toggleSound (key);
        }
    };
    searchBox.onEscapeKey = [this] { applyFilter(); getParentComponent()->grabKeyboardFocus(); };
    addAndMakeVisible (searchBox);

    tilesViewport.setViewedComponent (&tilesHolder, false);
    tilesViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (tilesViewport);

    // Détail
    volumeSlider = std::make_unique<ParamSlider> (T ("Volume du son"), T ("Muet"), "300 %", volume300::format,
                                                  Theme::accent, volume300::toSlider (1.0f));
    volumeSlider->setMarker (0.5f, "100 %");
    volumeSlider->onChange = [this] (float v)
    {
        if (auto* e = ctx.library.find (selectedKey))
        {
            e->volume = volume300::toGain (v);
            ctx.engine.sounds.setGain (selectedKey, e->volume);
            ctx.settings.set (volKey (selectedKey), e->volume);
        }
    };
    addChildComponent (*volumeSlider);

    loopButton.onClick = [this]
    {
        if (auto* e = ctx.library.find (selectedKey))
        {
            e->loop = loopButton.getToggleState();
            ctx.engine.sounds.setLoop (selectedKey, e->loop);
            ctx.settings.set (loopKey (selectedKey), e->loop);
        }
    };
    addChildComponent (loopButton);

    soundHotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, juce::String());
    soundHotkey->onChanged = [this] { ctx.saveHotkeys(); };
    addChildComponent (*soundHotkey);

    playButton.setColour (juce::TextButton::buttonColourId, Theme::accent);
    playButton.onClick = [this] { toggleSound (selectedKey); };
    addChildComponent (playButton);

    ctx.library.onSoundLoaded = [this] { repaint (detailArea); };
    ctx.library.onFolderChanged = [this] { refreshAfterRescan(); };

    currentFolder = ctx.settings.getString ("sb.folder");
    reload();
}

SoundboardPage::~SoundboardPage()
{
    ctx.library.onSoundLoaded = nullptr;
    ctx.library.onFolderChanged = nullptr;
}

//==============================================================================
void SoundboardPage::reload()
{
    ctx.library.rescan();
    refreshAfterRescan();
}

void SoundboardPage::refreshAfterRescan()
{
    statusMessage.clear();

    for (auto& e : ctx.library.getEntries())
    {
        e.volume = ctx.settings.getFloat (volKey (e.key), 1.0f);
        e.loop   = ctx.settings.getBool (loopKey (e.key), false);
    }

    if (currentFolder.isNotEmpty() && ! ctx.library.getFolders().contains (currentFolder))
        currentFolder.clear();

    applyFilter();
}

void SoundboardPage::setFolder (const juce::String& folderPath)
{
    currentFolder = folderPath;
    ctx.settings.set ("sb.folder", folderPath);
    applyFilter();
    tilesViewport.setViewPosition (0, 0);
}

void SoundboardPage::scheduleFilter()
{
    // On attend une petite pause dans la frappe avant de chercher (grosse bibliothèque = plus d'attente)
    const int token = ++filterToken;
    const int delayMs = ctx.library.getEntries().size() > 300 ? 140 : 40;
    juce::Component::SafePointer<SoundboardPage> safe (this);
    juce::Timer::callAfterDelay (delayMs, [safe, token]
    {
        if (safe != nullptr && safe->filterToken == token)
            safe->applyFilter();
    });
}

void SoundboardPage::applyFilter()
{
    appliedToken = filterToken;
    auto& lib = ctx.library;
    auto& entries = lib.getEntries();

    // Liste des dossiers
    std::vector<int> counts;
    for (auto& f : lib.getFolders())
        counts.push_back (lib.countIn (f));
    folderList->setData (lib.getFolders(), counts, (int) entries.size(), currentFolder);

    // Sons à afficher
    const auto query = soundsearch::normalise (searchBox.getText());
    const auto prepared = soundsearch::prepareQuery (query);
    std::vector<std::pair<float, const SoundEntry*>> shown;

    for (auto& e : entries)
    {
        if (! SoundLibrary::isInFolder (e, currentFolder))
            continue;
        if (query.isEmpty())
            shown.push_back ({ 0.0f, &e });
        else
        {
            const float s = soundsearch::score (prepared, e.index);
            if (s >= soundsearch::kMinScore)
                shown.push_back ({ s, &e });
        }
    }

    if (query.isNotEmpty())
        std::stable_sort (shown.begin(), shown.end(), [] (auto& a, auto& b) { return a.first > b.first; });

    constexpr size_t maxTiles = 400;
    const bool truncated = shown.size() > maxTiles;
    if (truncated) shown.resize (maxTiles);

    // Texte de résultat
    const auto where = currentFolder.isEmpty() ? juce::String() : T (" dans « ") + prettyFolder (currentFolder) + T (" »");
    if (query.isEmpty())
        resultText = juce::String ((int) shown.size()) + ((int) shown.size() > 1 ? " sons" : " son") + where;
    else if (shown.empty())
        resultText = T ("Aucun son ne ressemble à « ") + searchBox.getText().trim() + T (" »") + where;
    else
        resultText = juce::String ((int) shown.size()) + ((int) shown.size() > 1 ? T (" résultats") : T (" résultat"))
                   + T (" pour « ") + searchBox.getText().trim() + T (" »") + where
                   + T ("   ·   Entrée = jouer le premier");
    if (truncated) resultText << T ("  (400 premiers)");

    // Tuiles
    tiles.clear();
    for (auto& [score, e] : shown)
    {
        auto* t = tiles.add (new SoundTile (e->key, e->displayName));
        // Sous-titre : le dossier du son, relatif au dossier affiché
        if (e->folder.isNotEmpty() && e->folder != currentFolder)
            t->setSubtitle (prettyFolder (currentFolder.isEmpty() ? e->folder
                                                                  : e->folder.fromFirstOccurrenceOf (currentFolder + "/", false, false)));
        const auto key = e->key;
        t->setAccent (colourForName (e->folder.upToFirstOccurrenceOf ("/", false, false)));
        auto w = waveCache.find (key);
        if (w != waveCache.end()) t->setWaveform (w->second);
        t->onClick = [this, key] { select (key); toggleSound (key); };
        tilesHolder.addAndMakeVisible (t);
        if (tiles.size() <= 24) t->appear ((float) (tiles.size() - 1) * 18.0f);
    }

    // Le son sélectionné doit faire partie de ce qui est affiché (sinon : le premier)
    const bool selectedShown = std::any_of (shown.begin(), shown.end(), [this] (auto& p) { return p.second->key == selectedKey; });
    if (! selectedShown || query.isNotEmpty())
        selectedKey = shown.empty() ? juce::String() : shown.front().second->key;

    layoutTiles();
    updateDetail();
    sync();
    repaint();
}

void SoundboardPage::select (const juce::String& key)
{
    if (selectedKey == key) return;
    selectedKey = key;
    updateDetail();
}

void SoundboardPage::toggleSound (const juce::String& key)
{
    auto* e = ctx.library.find (key);
    if (e == nullptr) return;

    // Déjà en train de jouer : on l'arrête (même si la carte son vient de s'arrêter)
    if (ctx.engine.sounds.isPlaying (key))
    {
        ctx.engine.sounds.stop (key);
        sync();
        return;
    }

    if (! ctx.engine.isMainRunning())
    {
        statusMessage = T ("Aucune sortie audio active : choisis ton micro et CABLE Input dans Réglages.");
        repaint (detailArea);
        return;
    }

    // Lecture dès que le son est prêt (chargement en arrière-plan si besoin : l'interface ne bloque jamais)
    juce::Component::SafePointer<SoundboardPage> safe (this);
    ctx.library.playWhenLoaded (key, [safe, key] (SoundPtr data)
    {
        if (safe == nullptr) return;
        if (data == nullptr)
            safe->statusMessage = safe->ctx.library.getLastError();
        else if (auto* entry = safe->ctx.library.find (key))
            safe->ctx.engine.sounds.toggle (data, entry->volume, entry->loop);
        safe->sync();
        safe->repaint (safe->detailArea);
    });
    sync();
    repaint (detailArea);
}

void SoundboardPage::stopAll()
{
    ctx.engine.sounds.stopAll();
    sync();
}

void SoundboardPage::updateDetail()
{
    auto* e = ctx.library.find (selectedKey);
    const bool has = e != nullptr;

    volumeSlider->setVisible (has);
    loopButton.setVisible (has);
    soundHotkey->setVisible (has);
    playButton.setVisible (has);

    if (has)
    {
        volumeSlider->setValue (volume300::toSlider (e->volume));
        loopButton.setToggleState (e->loop, juce::dontSendNotification);
        soundHotkey->setAction (playAction (selectedKey));
    }

    for (auto* t : tiles)
        t->setSelected (t->getKey() == selectedKey);

    resized();
    repaint();
}

void SoundboardPage::visibilityChanged()
{
    if (isVisible())
        ctx.library.checkForChangesAsync();      // vérifié en arrière-plan
}

void SoundboardPage::sync()
{
    // Détection automatique des nouveaux fichiers (toutes les ~3 s quand la page est visible)
    if (isVisible() && --rescanCountdown <= 0)
    {
        rescanCountdown = 90;
        ctx.library.checkForChangesAsync();      // en arrière-plan : l'interface ne bloque jamais
    }

    const auto playing = ctx.engine.sounds.getPlayingSnapshot();
    auto progressOf = [&playing] (const juce::String& key)
    {
        for (auto& [k, p] : playing)
            if (k == key) return p;
        return -1.0f;
    };

    int wavesBudget = 6;      // quelques formes d'onde par image : jamais de saccade, même avec 400 sons
    for (auto* t : tiles)
    {
        auto* e = ctx.library.find (t->getKey());
        t->setState (progressOf (t->getKey()), e != nullptr && e->loop,
                     ctx.hotkeys.getBinding (playAction (t->getKey())).displayParts());

        if (! t->hasWaveform() && e != nullptr && e->data != nullptr && wavesBudget > 0)
        {
            --wavesBudget;
            auto& buf = e->data->buffer;
            const int bins = 36, n = buf.getNumSamples();
            std::vector<float> peaks ((size_t) bins, 0.0f);
            float mx = 1.0e-6f;
            for (int b = 0; b < bins && n > 0; ++b)
            {
                const int s0 = (int) ((juce::int64) n * b / bins), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) n * (b + 1) / bins));
                float pk = 0;
                for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                    pk = juce::jmax (pk, buf.getMagnitude (ch, s0, juce::jmin (s1, n) - s0));
                peaks[(size_t) b] = pk;
                mx = juce::jmax (mx, pk);
            }
            for (auto& p : peaks) p = std::sqrt (p / mx);       // racine : les passages calmes restent visibles
            waveCache[t->getKey()] = peaks;
            t->setWaveform (std::move (peaks));
        }
    }

    if (playButton.isVisible())
    {
        const auto text = progressOf (selectedKey) >= 0.0f ? T ("Arrêter") : T ("Lire");
        if (playButton.getButtonText() != text)
            playButton.setButtonText (text);
    }

    if (hearButton.getToggleState() != ctx.engine.monitorSounds.load())
        hearButton.setToggleState (ctx.engine.monitorSounds.load(), juce::dontSendNotification);

    const bool focused = searchBox.hasKeyboardFocus (true);
    if (focused != searchWasFocused)
    {
        searchWasFocused = focused;
        searchBox.repaint();
    }
}

//==============================================================================
void SoundboardPage::paint (juce::Graphics& g)
{
    auto panel = [&g] (juce::Rectangle<int> r) { Theme::drawPanel (g, r.toFloat(), 16.0f); };

    panel (toolbarArea);
    panel (folderArea);
    panel (detailArea);

    // Titre de la colonne dossiers
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.0f, true));
    g.drawText (T ("DOSSIERS"), folderArea.reduced (16, 12).removeFromTop (18), juce::Justification::centredLeft);
    if (ctx.library.getFolders().isEmpty())
        drawWrappedText (g, T ("Crée des sous-dossiers dans le dossier Sons pour ranger tes sons par catégorie (Memes, Musiques…)."),
                         folderArea.reduced (16, 12).withTrimmedTop (34 + 40), Theme::font (12.5f), Theme::textFaint);

    g.setColour (Theme::textDim);
    g.setFont (Theme::font (13.0f));
    g.drawText (resultText, resultArea, juce::Justification::centredLeft, true);

    // Message si aucun son
    if (ctx.library.getEntries().empty())
    {
        auto r = tilesViewport.getBounds().withSizeKeepingCentre (juce::jmin (440, tilesViewport.getWidth()), 180);
        g.setColour (Theme::text);
        g.setFont (Theme::font (18.0f, true));
        g.drawText (T ("Aucun son pour l'instant"), r.removeFromTop (30), juce::Justification::centred);
        drawWrappedText (g, T ("Clique sur « Ouvrir le dossier » et dépose tes fichiers (.mp3, .wav, .ogg, .flac). "
                               "Crée des sous-dossiers pour les ranger : ils deviennent des catégories. "
                               "Les nouveaux fichiers apparaissent tout seuls."),
                         r, Theme::font (14.0f), Theme::textDim, juce::Justification::centredTop);
    }

    // Panneau de détail
    auto inner = detailArea.reduced (20, 18);
    if (auto* e = ctx.library.find (selectedKey))
    {
        g.setColour (Theme::text);
        g.setFont (Theme::font (20.0f, true));
        g.drawFittedText (e->displayName, inner.removeFromTop (30), juce::Justification::topLeft, 1, 0.85f);

        juce::String info;
        if (e->data != nullptr)  info = T ("Durée ") + formatDuration (e->data->lengthSeconds());
        else if (e->failed)      info = T ("Fichier illisible");
        else                     info = T ("Chargement…");
        info << T ("   ·   ") << (e->folder.isEmpty() ? T ("Dossier principal") : prettyFolder (e->folder));
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText (info, inner.removeFromTop (20), juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (14.0f));
        g.drawText (T ("Sélectionne un son"), inner.removeFromTop (30), juce::Justification::centredLeft);
    }

    const auto status = statusMessage.isNotEmpty() ? statusMessage : ctx.library.getLastError();
    if (status.isNotEmpty())
        drawWrappedText (g, status, statusArea, Theme::font (12.5f), Theme::orange);
}

void SoundboardPage::layoutTiles()
{
    const int gap = 2, minW = 172, tileH = 124;        // les tuiles ont déjà une marge de 5 px (ombre / lueur)
    const int w = tilesViewport.getWidth() - 12;
    const int cols = juce::jmax (1, (w + gap) / (minW + gap));
    const int tileW = (w - gap * (cols - 1)) / cols;
    const int rows = (tiles.size() + cols - 1) / cols;

    tilesHolder.setSize (w, juce::jmax (0, rows * tileH + (rows - 1) * gap));
    for (int i = 0; i < tiles.size(); ++i)
        tiles[i]->setBounds ((i % cols) * (tileW + gap), (i / cols) * (tileH + gap), tileW, tileH);
}

void SoundboardPage::resized()
{
    auto r = getLocalBounds().reduced (20);

    // Barre d'outils
    toolbarArea = r.removeFromTop (60);
    {
        auto t = toolbarArea.reduced (12, 12);
        openFolderButton.setBounds (t.removeFromLeft (160));
        t.removeFromLeft (8);
        refreshButton.setBounds (t.removeFromLeft (110));
        t.removeFromLeft (8);
        stopAllButton.setBounds (t.removeFromLeft (110));
        t.removeFromLeft (8);
        stopAllHotkey->setBounds (t.removeFromLeft (juce::jmin (290, t.getWidth() / 2)));
        t.removeFromLeft (12);
        hearButton.setBounds (t.removeFromRight (juce::jmin (220, t.getWidth())));
    }
    r.removeFromTop (14);

    // Colonnes
    folderArea = r.removeFromLeft (210);
    r.removeFromLeft (14);
    detailArea = r.removeFromRight (juce::jmin (310, r.getWidth() / 2));
    r.removeFromRight (14);

    folderViewport.setBounds (folderArea.reduced (8, 0).withTrimmedTop (36).withTrimmedBottom (8));
    folderList->setSize (folderViewport.getWidth() - (folderViewport.isVerticalScrollBarShown() ? 10 : 0), folderList->getHeight());

    searchBox.setBounds (r.removeFromTop (40));
    resultArea = r.removeFromTop (30);
    tilesViewport.setBounds (r.withTrimmedLeft (-5).withTrimmedTop (-4));
    layoutTiles();

    // Détail (les espaces se resserrent si la fenêtre est petite, pour garder la place du message)
    auto inner = detailArea.reduced (20, 18);
    inner.removeFromTop (30 + 20 + 18);
    const int fixedH = 62 + 38 + 40 + 42 + 62 + 38, gapsH = 14 + 12 + 12 + 22 + 12, messageH = 44;
    const float k = juce::jlimit (0.25f, 1.0f, (float) (inner.getHeight() - fixedH - messageH) / (float) gapsH);
    auto gap = [&inner, k] (int g) { inner.removeFromTop (juce::roundToInt ((float) g * k)); };
    volumeSlider->setBounds (inner.removeFromTop (62));
    gap (14);
    loopButton.setBounds (inner.removeFromTop (38));
    gap (12);
    soundHotkey->setBounds (inner.removeFromTop (40));
    gap (12);
    playButton.setBounds (inner.removeFromTop (42));
    gap (22);
    masterSlider->setBounds (inner.removeFromTop (62));
    gap (12);
    normaliseButton.setBounds (inner.removeFromTop (38));
    inner.removeFromTop (6);
    statusArea = inner;                 // le message d'erreur s'affiche dans la place restante
}
