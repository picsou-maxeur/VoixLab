#include "ChainEditor.h"
#include "Anim.h"

using chain::Type;

namespace
{
/** Modèles pour démarrer (valeurs des curseurs dans [0, 1]). */
struct Template { const char* name; std::vector<std::pair<Type, std::vector<float>>> bricks; };

const std::vector<Template>& templates()
{
    static const std::vector<Template> t = {
        { "Radio pourrie",       { { Type::filter, { 1.0f, 0.576f, 0.3f } }, { Type::crush, { 0.55f, 0.45f } }, { Type::distortion, { 0.5f, 0.5f, 0.7f } } } },
        { "Monstre",             { { Type::pitch, { 0.21f, 0.2f } }, { Type::distortion, { 0.35f, 0.3f, 0.5f } }, { Type::reverb, { 0.6f, 0.6f, 0.25f } } } },
        { "Hélicoptère",         { { Type::tremolo, { 0.83f, 0.9f } } } },
        { "Robot maison",        { { Type::ring, { 0.24f, 0.6f } }, { Type::chorus, { 0.2f, 0.3f, 0.85f } } } },
        { "Avion (flanger)",     { { Type::chorus, { 0.25f, 0.6f, 1.0f } } } },
        { "Mégaphone maison",    { { Type::filter, { 1.0f, 0.62f, 0.45f } }, { Type::distortion, { 0.6f, 0.55f, 1.0f } } } },
        { "Cathédrale",          { { Type::reverb, { 0.95f, 0.3f, 0.55f } } } },
        { "Grosse voix radio",   { { Type::eq3, { 0.75f, 0.45f, 0.6f } }, { Type::compressor, { 0.55f, 0.45f, 0.25f } } } },
    };
    return t;
}
}

//==============================================================================
struct ChainEditor::BrickView : public juce::Component
{
    BrickView (ChainEditor& o, int idx, const chain::BrickDesc& d) : owner (o), index (idx), desc (d)
    {
        const auto& in = chain::info (d.type);
        for (size_t p = 0; p < in.params.size(); ++p)
        {
            const auto& spec = in.params[p];
            auto* s = sliders.add (new ParamSlider (spec.name, spec.lowLabel, spec.highLabel, spec.format, owner.colour,
                                                    spec.defaultValue, spec.steps));
            s->setValue (p < d.values.size() ? d.values[p] : spec.defaultValue);
            if (spec.markerPos >= 0.0f) s->setMarker (spec.markerPos, spec.markerLabel);
            s->setScrollWheelEnabled (false);
            const int pi = (int) p;
            s->onChange = [this, pi] (float v)
            {
                owner.api.setBrickValue (index, pi, v);
                if (owner.onEdited) owner.onEdited();
            };
            addAndMakeVisible (s);
        }
        const auto name = juce::String (chain::info (d.type).name);
        power.setTooltip (T ("Activer ou couper cet effet"));
        power.setTitle (name);
        power.setToggleState (d.on, juce::dontSendNotification);
        power.onClick = [this]
        {
            desc.on = power.getToggleState();
            owner.api.setBrickOn (index, desc.on);
            for (auto* s : sliders) s->setAlpha (desc.on ? 1.0f : 0.45f);
            if (owner.onEdited) owner.onEdited();
            repaint();
        };
        up.setHelp (T ("Monter : agit plus tôt dans la chaîne"), name + T (", monter"));
        down.setHelp (T ("Descendre : agit plus tard dans la chaîne"), name + T (", descendre"));
        remove.setHelp (T ("Retirer cet effet"), name + T (", retirer"));
        for (auto* b : { &up, &down, &remove }) b->setIconSize (16.0f);
        up.onClick = [this] { owner.edit ([i = index] (chain::Desc& c) { if (i > 0) std::swap (c[(size_t) i], c[(size_t) i - 1]); }); };
        down.onClick = [this] { owner.edit ([i = index] (chain::Desc& c) { if (i + 1 < (int) c.size()) std::swap (c[(size_t) i], c[(size_t) i + 1]); }); };
        remove.onClick = [this] { uisound::play (UiSound::toggleOff); owner.edit ([i = index] (chain::Desc& c) { c.erase (c.begin() + i); }); };
        for (auto* b : std::initializer_list<juce::Component*> { &power, &up, &down, &remove }) addAndMakeVisible (b);
        for (auto* s : sliders) s->setAlpha (d.on ? 1.0f : 0.45f);
    }

    static int heightFor (int width, int numParams)
    {
        const int cols = width > 360 && numParams > 1 ? 2 : 1;
        const int rows = (numParams + cols - 1) / cols;
        return 12 + 32 + rows * 70 + 6;
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        Theme::card (g, r, 10.0f, desc.on ? Theme::panel2 : Theme::panel, desc.on ? Theme::panel2.interpolatedWith (owner.colour, 0.45f) : Theme::border);
        const auto badge = juce::Rectangle<float> (14.0f, 15.0f, 22.0f, 22.0f);       // place dans la chaîne
        g.setColour (Theme::panel2.interpolatedWith (owner.colour, desc.on ? 0.32f : 0.12f));
        g.fillEllipse (badge);
        Theme::label (g, juce::String (index + 1), badge, Theme::type (12.0f, 600), desc.on ? juce::Colours::white : Theme::dim, juce::Justification::centred);
        Theme::label (g, chain::info (desc.type).name, { 46.0f, 14.0f, (float) up.getX() - 52.0f, 24.0f }, Theme::type (14.0f, 600), desc.on ? Theme::text : Theme::dim);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        auto head = r.removeFromTop (32);
        remove.setBounds (head.removeFromRight (30).withSizeKeepingCentre (30, 30));
        head.removeFromRight (10);
        power.setBounds (head.removeFromRight (44).withSizeKeepingCentre (44, 30));
        head.removeFromRight (8);
        for (auto* b : { &down, &up }) b->setBounds (head.removeFromRight (30).withSizeKeepingCentre (30, 30));
        up.setEnabled (index > 0);
        down.setEnabled (index + 1 < owner.views.size() || index + 1 < (int) owner.api.getDesc().size());
        const int cols = r.getWidth() > 360 && sliders.size() > 1 ? 2 : 1;
        const int colGap = 24, colW = (r.getWidth() - (cols - 1) * colGap) / cols;
        for (int i = 0; i < sliders.size(); ++i)
            sliders[i]->setBounds (r.getX() + (i % cols) * (colW + colGap), r.getY() + 6 + (i / cols) * 70, colW, 64);
    }

    ChainEditor& owner;
    int index;
    chain::BrickDesc desc;
    juce::OwnedArray<ParamSlider> sliders;
    using Look = FlatButton::Look;
    Switch power { T ("Activer") };
    FlatButton up { {}, icons::Ui::chevronUp, Look::ghost }, down { {}, icons::Ui::chevronDown, Look::ghost }, remove { {}, icons::Ui::trash, Look::ghost };
};

//==============================================================================
ChainEditor::ChainEditor (Effect& e, juce::Colour c)
    : fx (e), api (*CustomEffectApi::of (e)), colour (c)
{
    for (auto* b : { &addButton, &obsButton }) b->setFontSize (13.0f);
    addButton.setTooltip (T ("Ajoute un effet à la fin de la chaîne, ou pars d'un modèle"));
    addButton.onClick = [this] { showAddMenu(); };
    obsButton.setTooltip (T ("Reprend les filtres audio d'une source OBS (gain, égaliseur, compresseur, limiteur, porte de bruit)"));
    obsButton.onClick = [this] { importObs(); };
    addAndMakeVisible (addButton);
    addAndMakeVisible (obsButton);
    rebuild();
}

ChainEditor::~ChainEditor() = default;

void ChainEditor::refresh() { rebuild(); if (onLayoutChanged) onLayoutChanged(); }

void ChainEditor::rebuild()
{
    views.clear();
    const auto d = api.getDesc();
    for (int i = 0; i < (int) d.size(); ++i)
        addAndMakeVisible (views.add (new BrickView (*this, i, d[(size_t) i])));
    addButton.setEnabled ((int) d.size() < chain::kMaxBricks);
    emptyText = d.empty() ? T ("Aucun effet : ta voix passe telle quelle. Ajoute un effet, ou pars d'un modèle.") : juce::String();
    resized();
}

void ChainEditor::edit (const std::function<void (chain::Desc&)>& change)
{
    auto d = api.getDesc();
    change (d);
    api.setDesc (d);
    rebuild();
    if (onEdited) onEdited();
    if (onLayoutChanged) onLayoutChanged();
}

int ChainEditor::getIdealHeight (int width) const
{
    int h = 0;
    const auto d = api.getDesc();
    for (auto& b : d) h += BrickView::heightFor (width, (int) chain::info (b.type).params.size()) + 10;
    if (d.empty()) h += 56;
    return h + 44 + 4;
}

void ChainEditor::paint (juce::Graphics& g)
{
    if (emptyText.isNotEmpty())
        drawWrappedText (g, emptyText, getLocalBounds().removeFromTop (50).reduced (0, 6), Theme::type (13.0f), Theme::sub);
}

void ChainEditor::resized()
{
    auto r = getLocalBounds();
    if (views.isEmpty()) r.removeFromTop (56);
    const auto d = api.getDesc();
    for (int i = 0; i < views.size(); ++i)
    {
        const int h = BrickView::heightFor (r.getWidth(), (int) chain::info (d[(size_t) i].type).params.size());
        views[i]->setBounds (r.removeFromTop (h));
        r.removeFromTop (10);
    }
    auto row = r.removeFromTop (40);
    addButton.setBounds (row.removeFromLeft (juce::jmin (row.getWidth() / 2 - 5, addButton.getIdealWidth())));
    row.removeFromLeft (10);
    obsButton.setBounds (row.removeFromLeft (juce::jmin (row.getWidth(), obsButton.getIdealWidth())));
}

void ChainEditor::showAddMenu()
{
    uisound::play (UiSound::popup);
    juce::PopupMenu m;
    m.addSectionHeader (T ("Ajouter un effet"));
    for (int t = 0; t < chain::numTypes(); ++t)
        m.addItem (1 + t, chain::info ((Type) t).name);
    juce::PopupMenu tm;
    for (int k = 0; k < (int) templates().size(); ++k)
        tm.addItem (100 + k, juce::String::fromUTF8 (templates()[(size_t) k].name));
    m.addSeparator();
    m.addSubMenu (T ("Partir d'un modèle (remplace la chaîne)"), tm);

    juce::Component::SafePointer<ChainEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        uisound::play (UiSound::toggleOn);
        if (r >= 100)
        {
            const auto& t = templates()[(size_t) (r - 100)];
            safe->edit ([&t] (chain::Desc& c)
            {
                c.clear();
                for (auto& [type, vals] : t.bricks)
                {
                    auto b = chain::makeBrick (type);
                    for (size_t k = 0; k < vals.size() && k < b.values.size(); ++k) b.values[k] = vals[k];
                    c.push_back (b);
                }
            });
            return;
        }
        safe->edit ([r] (chain::Desc& c) { if ((int) c.size() < chain::kMaxBricks) c.push_back (chain::makeBrick ((Type) (r - 1))); });
    });
}

void ChainEditor::importObs()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("obs-studio/basic/scenes");
    if (! dir.isDirectory()) dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> (T ("Choisis ta collection de scènes OBS (fichier .json)"), dir, "*.json");
    juce::Component::SafePointer<ChainEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        juce::String error;
        auto sources = chain::readObsScenes (file, error);
        if (sources.empty())
        {
            uisound::play (UiSound::error);
            if (safe->onMessage) safe->onMessage (error, true);
            return;
        }
        if (sources.size() == 1) { safe->applyObsSource (sources[0]); return; }
        juce::PopupMenu m;
        m.addSectionHeader (T ("Quelle source OBS ?"));
        for (int i = 0; i < (int) sources.size(); ++i)
            m.addItem (1 + i, sources[(size_t) i].name + "  (" + juce::String ((int) sources[(size_t) i].chain.size()) + T (" filtre(s))"));
        auto shared = std::make_shared<std::vector<chain::ObsSource>> (std::move (sources));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&safe->obsButton), [safe, shared] (int r)
        {
            if (safe != nullptr && r > 0) safe->applyObsSource ((*shared)[(size_t) (r - 1)]);
        });
    });
}

void ChainEditor::applyObsSource (const chain::ObsSource& s)
{
    const auto c = s.chain;
    edit ([&c] (chain::Desc& d) { d = c; });
    uisound::play (UiSound::toggleOn);
    if (onMessage)
    {
        auto msg = T ("Filtres de « ") + s.name + T (" » repris (") + juce::String ((int) c.size()) + T (" effet(s)).");
        if (! s.skipped.isEmpty())
            msg << T (" Pas d'équivalent pour : ") << s.skipped.joinIntoString (", ") << T (" (plugins VST…)");
        onMessage (msg, ! s.skipped.isEmpty());
    }
}
