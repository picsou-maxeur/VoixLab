#include "Widgets.h"

//==============================================================================
FlatButton::FlatButton (juce::String t, icons::Ui i, Look l) : juce::Button (t), text (std::move (t)), icon (i), look (l)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    setTitle (text);
}

void FlatButton::setText (const juce::String& t)
{
    if (text == t) return;
    text = t;
    if (t.isNotEmpty()) setTitle (t);
    repaint();
}

void FlatButton::setHelp (const juce::String& help, const juce::String& accessibleName)
{
    if (getTooltip() != help) setTooltip (help);
    if (accessibleName.isNotEmpty()) setTitle (accessibleName);
    else if (text.isEmpty()) setTitle (help.upToFirstOccurrenceOf (T (" · "), false, false));
}

int FlatButton::getIdealWidth (int padding) const
{
    float w = 0.0f;
    if (text.isNotEmpty()) w += Theme::widthOf (Theme::type (px, weight), text);
    if (icon != icons::Ui::none) w += iconSize + (text.isNotEmpty() ? 8.5f : 0.0f);
    if (chevron) w += 20.0f;
    return (int) std::ceil (w) + padding;
}

void FlatButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const bool en = isEnabled();
    const float hov = anim::follow (*this, "hov", en && (over || down) ? 1.0f : 0.0f, 90.0f);
    const auto r = getLocalBounds().toFloat();

    juce::Colour fill, edge, ink;
    switch (look)
    {
        case Look::normal:  fill = Theme::panel2; edge = Theme::line; ink = Theme::text; break;
        case Look::primary: fill = Theme::primary; edge = Theme::primaryEdge; ink = Theme::primaryText; break;
        case Look::ghost:   fill = Theme::panel2.withAlpha (0.0f); edge = Theme::line.withAlpha (0.0f); ink = Theme::sub; break;
        case Look::link:    fill = Theme::panel3.withAlpha (hov); edge = fill; ink = Theme::accentText; break;
        case Look::chosen:  fill = Theme::selected; edge = Theme::selectedEdge; ink = Theme::accentText; break;
        case Look::on:      fill = Theme::on.fill;  edge = Theme::on.edge;  ink = Theme::on.text; break;
        case Look::off:     fill = Theme::off.fill; edge = Theme::off.edge; ink = Theme::off.text; break;
        case Look::hot:     fill = Theme::hot.fill; edge = Theme::hot.edge; ink = Theme::hot.text; break;
        case Look::own:     fill = Theme::own.fill; edge = Theme::own.edge; ink = Theme::own.text; break;
    }
    if (look == Look::ghost)
    {
        fill = Theme::panel2.withAlpha (hov);
        edge = Theme::line.withAlpha (hov);
        ink = ink.interpolatedWith (Theme::text, hov);
    }
    else
    {
        fill = fill.interpolatedWith (juce::Colours::white, (look == Look::primary ? 0.07f : 0.045f) * hov);
        edge = edge.interpolatedWith (juce::Colours::white, 0.12f * hov);
    }
    if (down && en) fill = fill.darker (0.12f);
    if (! en)
    {
        const bool bare = look == Look::ghost || look == Look::link;
        fill = bare ? fill.withAlpha (0.0f) : Theme::disabled;
        edge = bare ? edge.withAlpha (0.0f) : Theme::border;
        ink = Theme::disabledText;
    }
    if (fill.getAlpha() > 0) Theme::card (g, r, juce::jmin (radius, r.getHeight() * 0.5f), fill, edge);

    const auto iconInk = en && ! iconColour.isTransparent() ? iconColour : ink;
    if (text.isEmpty())
    {
        icons::draw (g, icon, r.withSizeKeepingCentre (iconSize, iconSize), iconInk);
        return;
    }
    const auto font = Theme::type (px, weight);
    const float tw = Theme::widthOf (font, text);
    const float ic = icon != icons::Ui::none ? iconSize + 8.5f : 0.0f;
    const float ch = chevron ? 20.0f : 0.0f;
    const float room = r.getWidth() - 6.0f;
    float x = r.getX() + 3.0f + juce::jmax (0.0f, (room - ic - tw - ch) * 0.5f);
    if (ic > 0.0f) icons::draw (g, icon, { x, r.getCentreY() - iconSize * 0.5f, iconSize, iconSize }, iconInk);
    Theme::label (g, text, juce::Rectangle<float> (x + ic, r.getY(), juce::jmin (tw + 2.0f, r.getRight() - 2.0f - x - ic - ch), r.getHeight()), font, ink);
    if (chevron) icons::draw (g, icons::Ui::chevronDown, { r.getRight() - 24.0f, r.getCentreY() - 7.0f, 14.0f, 14.0f }, en ? Theme::dim : ink);
}

//==============================================================================
Switch::Switch (juce::String n) : juce::Button (n)
{
    setTitle (n);
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    getProperties().set ("noClickSound", true);
}

void Switch::clicked()
{
    juce::Component::SafePointer<Switch> sp (this);       // l'état final peut être corrigé par onClick : on lit après coup
    juce::MessageManager::callAsync ([sp] { if (sp != nullptr) uisound::play (sp->getToggleState() ? UiSound::toggleOn : UiSound::toggleOff); });
}

void Switch::paintButton (juce::Graphics& g, bool over, bool)
{
    const float on = anim::follow (*this, "on", getToggleState() ? 1.0f : 0.0f, 120.0f);
    const float hov = anim::follow (*this, "hov", over && isEnabled() ? 1.0f : 0.0f, 90.0f);
    const auto t = getLocalBounds().toFloat().withSizeKeepingCentre (36.0f, 20.0f);
    auto c = juce::Colour (0xff40485c).interpolatedWith (Theme::accent, on).interpolatedWith (juce::Colours::white, 0.08f * hov);
    if (! isEnabled()) c = Theme::panel3;
    g.setColour (c);
    g.fillRoundedRectangle (t, 10.0f);
    g.setColour (isEnabled() ? juce::Colours::white : Theme::disabledText);
    g.fillEllipse (t.getX() + 3.0f + 16.0f * on, t.getY() + 3.0f, 14.0f, 14.0f);
}

Tick::Tick (juce::String t) : juce::Button (t), text (std::move (t))
{
    setTitle (text);
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
}

void Tick::paintButton (juce::Graphics& g, bool over, bool)
{
    const float hov = anim::follow (*this, "hov", over && isEnabled() ? 1.0f : 0.0f, 90.0f);
    const auto r = getLocalBounds().toFloat();
    const auto b = juce::Rectangle<float> (r.getX() + 1.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f);
    const bool on = getToggleState();
    Theme::card (g, b, 5.0f, on ? (isEnabled() ? Theme::accent : Theme::panel3) : Theme::bg, on ? Theme::primaryEdge.withAlpha (isEnabled() ? 1.0f : 0.2f) : Theme::line.interpolatedWith (Theme::sub, hov * 0.5f));
    if (on) icons::draw (g, icons::Ui::check, b.reduced (2.5f), isEnabled() ? Theme::primaryText : Theme::disabledText);
    Theme::label (g, text, r.withTrimmedLeft (28.0f), Theme::type (13.0f), isEnabled() ? Theme::sub.interpolatedWith (Theme::text, hov) : Theme::disabledText);
}

//==============================================================================
void Segments::setItems (const juce::StringArray& names)
{
    items.clear();
    for (int i = 0; i < names.size(); ++i)
    {
        auto it = std::make_unique<Item> (names[i]);
        it->label = names[i];
        it->setTitle (names[i]);
        it->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        it->setWantsKeyboardFocus (true);
        it->setMouseClickGrabsKeyboardFocus (false);
        it->setHasFocusOutline (true);
        it->getProperties().set ("noClickSound", true);
        it->onClick = [this, i]
        {
            if (i == selected) return;
            uisound::play (UiSound::click, 0.8f, (float) i);
            setSelected (i);
            if (onChange) onChange (i);
        };
        addAndMakeVisible (*it);
        items.push_back (std::move (it));
    }
    setSelected (selected);
    resized();
}

void Segments::setSelected (int index)
{
    selected = juce::jlimit (0, juce::jmax (0, (int) items.size() - 1), index);
    for (int i = 0; i < (int) items.size(); ++i) items[(size_t) i]->setToggleState (i == selected, juce::dontSendNotification);
    repaint();
}

void Segments::resized()
{
    const auto r = getLocalBounds().toFloat().reduced (bare ? 0.0f : 4.0f);
    const float w = r.getWidth() / (float) juce::jmax (1, (int) items.size());
    for (int i = 0; i < (int) items.size(); ++i)
        items[(size_t) i]->setBounds (juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).toNearestInt());
}

void Segments::paint (juce::Graphics& g)
{
    if (! bare) Theme::card (g, getLocalBounds().toFloat(), 10.0f, Theme::panel, Theme::border);
}

void Segments::Item::paintButton (juce::Graphics& g, bool over, bool)
{
    const float on = anim::follow (*this, "on", getToggleState() ? 1.0f : 0.0f, 120.0f);
    const float hov = anim::follow (*this, "hov", over && isEnabled() ? 1.0f : 0.0f, 90.0f);
    const auto r = getLocalBounds().toFloat();
    if (on < 1.0f && hov > 0.0f) { g.setColour (Theme::panel2.withAlpha (hov)); g.fillRoundedRectangle (r, 8.0f); }
    if (on > 0.0f) Theme::card (g, r, 8.0f, Theme::segment.withAlpha (on), Theme::segmentEdge.withAlpha (on));
    Theme::label (g, label, r.reduced (4.0f, 0.0f), Theme::type (13.0f, 600), isEnabled() ? Theme::sub.interpolatedWith (Theme::text, hov * 0.6f).interpolatedWith (Theme::segmentText, on) : Theme::disabledText,
                  juce::Justification::centred);
}

//==============================================================================
void SegmentMeter::push (float peak)
{
    level = peak > level ? peak : level * 0.86f;
    if (level < 1.0e-5f) level = 0.0f;
    if (lit() != shown) repaint();
}

int SegmentMeter::lit() const
{
    const float db = juce::Decibels::gainToDecibels (level, -100.0f);
    return juce::jlimit (0, 24, (int) std::ceil ((db + 54.0f) / 54.0f * 24.0f));      // -54 … 0 dB
}

void SegmentMeter::paint (juce::Graphics& g)
{
    shown = lit();
    const auto r = getLocalBounds().toFloat();
    const float pitch = r.getWidth() / 24.0f;
    for (int i = 0; i < 24; ++i)
    {
        const bool on = i < shown;
        g.setColour (! on ? juce::Colour (0xff323848) : i >= 23 ? Theme::red : i >= 20 ? Theme::orange : Theme::green);
        g.fillRoundedRectangle (r.getX() + (float) i * pitch, r.getY(), juce::jmin (2.2f, pitch * 0.6f), r.getHeight(), 0.8f);
    }
}

//==============================================================================
// Dialogues

/** Le voile et le dialogue ouvert. Un seul dialogue à la fois : en ouvrir un autre remplace le premier. */
struct DialogVeil : juce::Component
{
    std::unique_ptr<Dialog> dialog;

    DialogVeil() { setInterceptsMouseClicks (true, true); setFocusContainerType (juce::Component::FocusContainerType::keyboardFocusContainer); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff04060b).withAlpha (0.8f));
        if (dialog != nullptr) Theme::drawShadow (g, dialog->getBounds().toFloat(), 16.0f, 1.0f, 10.0f);
    }
    void resized() override
    {
        if (dialog == nullptr) return;
        const auto area = getLocalBounds().reduced (16, 12);
        dialog->setBounds (area.withSizeKeepingCentre (juce::jmin (dialog->idealW, area.getWidth()), juce::jmin (dialog->idealH, area.getHeight())));
    }
    void mouseUp (const juce::MouseEvent& e) override { if (e.eventComponent == this && dialog != nullptr) uisound::play (UiSound::hover); }
};

namespace
{
juce::Component::SafePointer<juce::Component> dialogHost;
std::unique_ptr<DialogVeil> veil;
}

Dialog::Dialog (juce::String t, int w, int h, icons::Ui i) : title (std::move (t)), icon (i), idealW (w), idealH (h)
{
    setTitle (title);
    setWantsKeyboardFocus (true);
    closeButton.setHelp (T ("Fermer"));
    closeButton.setIconSize (18.0f);
    closeButton.onClick = [this] { close(); };
    addAndMakeVisible (closeButton);
}

Dialog::~Dialog() = default;

void Dialog::setHost (juce::Component* host)
{
    veil.reset();
    dialogHost = host;
}

std::function<void()> Dialog::onStackChanged;
Dialog* Dialog::current() { return veil != nullptr ? veil->dialog.get() : nullptr; }

Dialog& Dialog::show (std::unique_ptr<Dialog> d)
{
    jassert (dialogHost != nullptr);
    auto& ref = *d;
    juce::Component::SafePointer<juce::Component> focused (juce::Component::getCurrentlyFocusedComponent());
    if (veil != nullptr && veil->dialog != nullptr)
    {
        focused = veil->dialog->before;
        if (auto done = veil->dialog->onClosed) done();
    }
    veil = std::make_unique<DialogVeil>();
    ref.before = focused;
    veil->dialog = std::move (d);
    veil->addAndMakeVisible (ref);
    if (dialogHost != nullptr) { dialogHost->addAndMakeVisible (*veil); dialogHost->toFront (false); }          // au-dessus de l'assistant aussi
    hostResized();
    veil->toFront (false);
    anim::fadeIn (ref, 160.0f, 6.0f);
    uisound::play (UiSound::popup);
    if (onStackChanged) onStackChanged();
    if (ref.isShowing()) ref.grabKeyboardFocus();
    return ref;
}

void Dialog::hostResized()
{
    if (veil == nullptr || dialogHost == nullptr) return;
    veil->setBounds (dialogHost->getLocalBounds());
    veil->resized();
}

void Dialog::close()
{
    if (! mayClose()) return;
    if (current() != this) return;
    const auto done = onClosed;
    const auto back = before;
    // la destruction est différée : close() est souvent appelé par un bouton du dialogue lui-même
    std::shared_ptr<DialogVeil> old (veil.release());
    old->setVisible (false);
    juce::MessageManager::callAsync ([old] {});
    if (back != nullptr && back->isShowing()) back->grabKeyboardFocus();
    else if (dialogHost != nullptr && dialogHost->getParentComponent() != nullptr) dialogHost->getParentComponent()->grabKeyboardFocus();
    if (onStackChanged) onStackChanged();
    if (done) done();
}

FlatButton& Dialog::addFooterButton (const juce::String& t, FlatButton::Look l, std::function<void()> fn, icons::Ui i, bool left)
{
    auto* b = footer.add (new FlatButton (t, i, l));
    b->getProperties().set ("left", left);
    b->onClick = std::move (fn);
    addAndMakeVisible (b);
    return *b;
}

bool Dialog::keyPressed (const juce::KeyPress& k)
{
    if (k.isKeyCode (juce::KeyPress::escapeKey)) { close(); return true; }
    return false;
}

void Dialog::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    Theme::card (g, r, 16.0f, Theme::panel, Theme::line);
    float x = (float) margin;
    if (icon != icons::Ui::none)
    {
        const juce::Rectangle<float> tile (24.0f, (float) headerHeight * 0.5f - 19.0f, 38.0f, 38.0f);
        g.setGradientFill (juce::ColourGradient (Theme::accent, tile.getX(), tile.getY(), Theme::accent.interpolatedWith (Theme::panel2, 0.58f), tile.getRight(), tile.getBottom(), false));
        g.fillRoundedRectangle (tile, 10.0f);
        icons::draw (g, icon, tile.reduced (8.0f), juce::Colours::white);
        x = 76.0f;
    }
    const float right = r.getRight() - 64.0f;
    if (subtitle.isEmpty()) Theme::label (g, title, { x, 0.0f, right - x, (float) headerHeight }, Theme::type (21.0f, 700), juce::Colours::white);
    else
    {
        Theme::label (g, title, { x, (float) headerHeight * 0.5f - 27.0f, right - x, 28.0f }, Theme::type (21.0f, 700), juce::Colours::white);
        Theme::label (g, subtitle, { x, (float) headerHeight * 0.5f + 5.0f, right - x, 20.0f }, Theme::type (13.0f), Theme::sub);
    }
    Theme::rule (g, 1.0f, r.getRight() - 1.0f, (float) headerHeight);
    if (! footer.isEmpty()) Theme::rule (g, (float) margin, r.getRight() - (float) margin, r.getBottom() - (float) footerHeight);
    paintContent (g);
}

void Dialog::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (headerHeight + 1);
    closeButton.setBounds (head.removeFromRight (headerHeight).withSizeKeepingCentre (40, 40));
    if (! footer.isEmpty())
    {
        auto foot = r.removeFromBottom (footerHeight).reduced (margin, 0);
        auto widthFor = [] (FlatButton& b, bool roomy) { return roomy ? juce::jmax (132, b.getIdealWidth (66)) : b.getIdealWidth (32); };
        int need = -12;
        for (auto* b : footer) if (b->isVisible()) need += widthFor (*b, true) + 12;
        const bool roomy = need <= foot.getWidth();
        for (auto* b : footer)
        {
            if (! b->isVisible()) continue;
            const int w = juce::jmin (foot.getWidth(), widthFor (*b, roomy));
            const bool left = b->getProperties()["left"];
            b->setBounds ((left ? foot.removeFromLeft (w) : foot.removeFromRight (w)).withSizeKeepingCentre (w, 42));
            if (left) foot.removeFromLeft (12); else foot.removeFromRight (12);
        }
    }
    layout (r.reduced (margin, 0));
}

//==============================================================================
AskDialog::AskDialog (const juce::String& t, const juce::String& m, std::vector<Choice> choices, icons::Ui i)
    : Dialog (t, 560, 0, i), message (m)
{
    headerHeight = 72;
    footerHeight = 78;
    setIdealSize (560, headerHeight + footerHeight + heightFor (m) + 48);
    for (auto& c : choices)
        addFooterButton (c.text, c.look, [this, fn = c.action] { auto f = fn; close(); if (f) f(); });
}

int AskDialog::heightFor (const juce::String& m)
{
    juce::AttributedString as (m);
    as.setFont (Theme::type (14.0f));
    as.setLineSpacing (4.0f);
    juce::TextLayout tl;
    tl.createLayout (as, 504.0f);
    return (int) std::ceil (tl.getHeight());
}

void AskDialog::paintContent (juce::Graphics& g)
{
    juce::AttributedString as (message);
    as.setFont (Theme::type (14.0f));
    as.setColour (Theme::sub);
    as.setLineSpacing (4.0f);
    as.draw (g, area.toFloat().reduced (0.0f, 24.0f));
}

void AskDialog::ask (const juce::String& t, const juce::String& m, std::vector<Choice> choices, icons::Ui i)
{
    Dialog::show (std::make_unique<AskDialog> (t, m, std::move (choices), i));
}

//==============================================================================
/** Redessine à blanc la composante (et ce qu'elle porte, là où est la souris) avec la sonde posée. */
static void lookForCutText (juce::Component& c, juce::Point<float> at, Theme::CutText& probe)
{
    juce::Image scrap (juce::Image::ARGB, 6, 6, true);
    juce::Graphics g (scrap);
    g.setOrigin (3 - juce::roundToInt (at.x), 3 - juce::roundToInt (at.y));
    probe.at = at;
    c.paint (g);
    for (auto* child : c.getChildren())
        if (const auto p = child->getLocalPoint (&c, at); child->isVisible() && child->getLocalBounds().toFloat().contains (p)) lookForCutText (*child, p, probe);
}

juce::String FullTextTip::getTipFor (juce::Component& c)
{
    const auto help = juce::TooltipWindow::getTipFor (c);
    if (! juce::Process::isForegroundProcess() || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() || c.isCurrentlyBlockedByAnotherModalComponent()) return help;
    const auto at = c.getMouseXYRelative();
    if (last != &c || at != lastAt)
    {
        last = &c;
        lastAt = at;
        Theme::CutText probe;
        Theme::cutText = &probe;
        lookForCutText (c, at.toFloat(), probe);
        Theme::cutText = nullptr;
        whole = probe.text;
    }
    return whole.isEmpty() || help.startsWith (whole) ? help : help.isEmpty() ? whole : whole + "\n" + help;
}

//==============================================================================
float drawKeyPill (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> area, juce::Justification just, float px, float height)
{
    const auto f = Theme::type (px, 600);
    const float w = juce::jmin (area.getWidth(), juce::jmax (height, Theme::widthOf (f, t) + 16.0f));
    auto r = juce::Rectangle<float> (area.getX(), area.getCentreY() - height * 0.5f, w, height);
    if (just.testFlags (juce::Justification::right)) r.setX (area.getRight() - w);
    else if (just.testFlags (juce::Justification::horizontallyCentred)) r.setX (area.getCentreX() - w * 0.5f);
    Theme::card (g, r, 5.0f, Theme::panel3, juce::Colour (0xff393f4a));
    Theme::label (g, t, r.reduced (5.0f, 0.0f), f, Theme::sub, juce::Justification::centred);
    return w;
}

//==============================================================================
ParamSlider::ParamSlider (juce::String n, juce::String lo, juce::String hi,
                          std::function<juce::String (float)> fmt, juce::Colour acc, float defVal,
                          int numSteps)
    : name (std::move (n)), low (std::move (lo)), high (std::move (hi)), format (std::move (fmt)),
      defaultValue (defVal), steps (numSteps), accent (acc), followsAccent (acc == Theme::accentText || acc == Theme::accent)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (0.0, 1.0, steps > 1 ? 1.0 / (double) (steps - 1) : 0.0);
    slider.setColour (juce::Slider::trackColourId, accent);
    slider.setValue (defaultValue, juce::dontSendNotification);
    slider.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    slider.setTitle (name);
    slider.setWantsKeyboardFocus (true);
    slider.setMouseClickGrabsKeyboardFocus (false);
    slider.setHasFocusOutline (true);
    slider.textFromValueFunction = [this] (double v) { return format ? format ((float) v) : juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    slider.onValueChange = [this]
    {
        repaint();
        const float v = (float) slider.getValue();
        // petit « cran » sonore quand on fait glisser (la hauteur suit la valeur)
        const int step = steps > 1 ? juce::roundToInt (v * (float) (steps - 1)) : (int) std::floor (v * 10.0f + 0.0001f);
        if (step != lastStep)
        {
            if (lastStep >= 0 && slider.isMouseButtonDown())
                uisound::play (UiSound::tick, steps > 1 ? 1.0f : 0.6f, (v - 0.5f) * 14.0f);
            lastStep = step;
        }
        if (onChange) onChange (v);
        if (onRelease && ! slider.isMouseButtonDown()) onRelease();        // clavier, molette
    };
    slider.onDragEnd = [this] { if (onRelease) onRelease(); };
    slider.onDoubleClick = [this]
    {
        uisound::play (UiSound::click, 0.7f);
        animateTo (defaultValue);
    };
    slider.setTooltip (T ("Double-clic pour revenir à la valeur par défaut"));
    addAndMakeVisible (slider);
}

void ParamSlider::setAccent (juce::Colour c)
{
    followsAccent = c == Theme::accentText;
    accent = c;
    slider.setColour (juce::Slider::trackColourId, c);
    repaint();
}

void ParamSlider::setOrigin (float position)
{
    slider.getProperties().set ("origin", position);
    repaint();
}

void ParamSlider::setValue (float v)
{
    ++animToken;
    if (juce::approximatelyEqual ((float) slider.getValue(), v)) return;
    slider.setValue (v, juce::dontSendNotification);
    lastStep = steps > 1 ? juce::roundToInt (v * (float) (steps - 1)) : (int) std::floor (v * 10.0f + 0.0001f);
    repaint();
}

void ParamSlider::animateTo (float target, float durationMs)
{
    const float start = (float) slider.getValue();
    if (std::abs (target - start) < 1.0e-4f) return;
    if (anim::reduced) { slider.setValue (target, juce::sendNotificationSync); return; }
    const auto token = ++animToken;
    auto elapsed = std::make_shared<float> (0.0f);
    juce::Component::SafePointer<ParamSlider> safe (this);
    anim::every (*this, [safe, token, start, target, durationMs, elapsed] (float dt)
    {
        if (safe == nullptr || safe->animToken != token) return false;
        *elapsed += dt;
        const float t = juce::jlimit (0.0f, 1.0f, *elapsed / durationMs);
        const float v = start + (target - start) * anim::ease (t, anim::Ease::inOutCubic);
        safe->slider.setValue (t >= 1.0f ? target : v, juce::sendNotificationSync);
        return t < 1.0f;
    });
}

void ParamSlider::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto v = (float) slider.getValue();
    const auto valueText = format ? format (v) : juce::String (juce::roundToInt (v * 100)) + " %";
    const bool en = isEnabled();

    const auto head = r.withHeight (22.0f);
    auto vf = Theme::type (14.0f, 600);
    if (const float need = Theme::widthOf (vf, name) + Theme::widthOf (vf, valueText) + 11.0f; need > head.getWidth())
    {
        const float k = std::sqrt (juce::jmax (0.8f, head.getWidth() / need));             // le nom et la valeur se serrent ensemble
        vf = vf.withHeight (vf.getHeight() * k).withHorizontalScale (k);
    }
    const float vw = Theme::widthOf (vf, valueText) + 2.0f;
    Theme::label (g, valueText, head, vf, en ? accent.interpolatedWith (juce::Colours::white, Theme::contrast (accent, Theme::panel) < 5.0f ? 0.3f : 0.0f) : Theme::disabledText, juce::Justification::centredRight);
    Theme::label (g, name, head.withTrimmedRight (vw + 8.0f), vf, en ? Theme::text : Theme::disabledText);

    const auto lf = Theme::type (12.0f);
    const bool labels = r.getHeight() >= 60.0f;
    const auto foot = juce::Rectangle<float> (r.getX(), r.getY() + 48.0f, r.getWidth(), 18.0f);
    if (labels)
    {
        Theme::label (g, low, foot, lf, Theme::dim);
        Theme::label (g, high, foot, lf, Theme::dim, juce::Justification::centredRight);
    }
    if (markerPos >= 0.0f)
    {
        const float x = r.getX() + 6.0f + (r.getWidth() - 12.0f) * markerPos;
        g.setColour (Theme::dim);
        g.fillRect (x - 0.5f, (float) slider.getBounds().getCentreY() + 7.0f, 1.0f, 5.0f);
        if (labels) Theme::label (g, markerLabel, foot.withX (x - 30.0f).withWidth (60.0f), lf, Theme::dim, juce::Justification::centred);
    }
}

void ParamSlider::resized()
{
    slider.setBounds (getLocalBounds().withTop (24).withHeight (24));       // piste centrée à 36 px du haut
}

//==============================================================================
SearchField::SearchField (juce::String p) : placeholder (std::move (p))
{
    setFont (Theme::type (14.0f));
    setJustification (juce::Justification::centredLeft);
    setIndents (38, 0);
    setColour (juce::TextEditor::backgroundColourId, Theme::panel);
    setTextToShowWhenEmpty (placeholder, Theme::dim);
    setSelectAllWhenFocused (false);
    setBorder (juce::BorderSize<int> (0, 0, 0, 30));     // place pour la croix « effacer »
    setTitle (placeholder);
}

void SearchField::setPlaceholder (const juce::String& p)
{
    if (placeholder == p) return;
    placeholder = p;
    setTextToShowWhenEmpty (placeholder, Theme::dim);
    setTitle (p);
    repaint();
}

juce::Rectangle<float> SearchField::clearArea() const
{
    return getLocalBounds().toFloat().removeFromRight (36.0f).withSizeKeepingCentre (24.0f, 24.0f);
}

void SearchField::paintOverChildren (juce::Graphics& g)
{
    juce::TextEditor::paintOverChildren (g);
    const float f = anim::follow (*this, "focus", hasKeyboardFocus (true) ? 1.0f : 0.0f, 120.0f);
    icons::draw (g, icons::Ui::search, { 12.0f, (float) getHeight() * 0.5f - 9.0f, 18.0f, 18.0f }, Theme::dim.interpolatedWith (Theme::accentText, f));
    if (! isEmpty())
    {
        const auto c = clearArea();
        const bool over = isMouseOver() && c.contains (getMouseXYRelative().toFloat());
        if (over) { g.setColour (Theme::panel3); g.fillRoundedRectangle (c, 6.0f); }
        icons::draw (g, icons::Ui::close, c.reduced (5.0f), over ? Theme::text : Theme::sub);
    }
    else if (f < 0.5f && getWidth() >= 300)
        drawKeyPill (g, "Ctrl F", getLocalBounds().toFloat().withTrimmedRight (15.0f), juce::Justification::centredRight);
}

void SearchField::mouseUp (const juce::MouseEvent& e)
{
    if (! isEmpty() && clearArea().contains (e.position))
    {
        uisound::play (UiSound::click, 0.7f);
        clear();
        if (onTextChange) onTextChange();
        repaint();
        return;
    }
    juce::TextEditor::mouseUp (e);
}

bool SearchField::keyPressed (const juce::KeyPress& k)
{
    if (k.isKeyCode (juce::KeyPress::escapeKey))
    {
        if (! isEmpty()) { clear(); if (onTextChange) onTextChange(); return true; }     // 1re pression : efface la recherche
        if (onEscapeKey) onEscapeKey();
        return true;
    }
    return juce::TextEditor::keyPressed (k);
}

//==============================================================================
juce::Array<HotkeyButton*> HotkeyButton::instances;

HotkeyButton::HotkeyButton (HotkeyManager& m, juce::String a, juce::String label) : juce::Button (label), manager (m), action (std::move (a))
{
    instances.add (this);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    setTitle (label);
    onClick = [this] { KeyDialog::open (manager, action, onChanged); };
}

HotkeyButton::~HotkeyButton() { instances.removeAllInstancesOf (this); }

void HotkeyButton::setAction (const juce::String& a) { action = a; repaint(); }
void HotkeyButton::refreshAll() { for (auto* b : instances) b->repaint(); }

void HotkeyButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const float hov = anim::follow (*this, "hov", over ? 1.0f : 0.0f, 90.0f);
    const auto r = getLocalBounds().toFloat();
    const auto key = manager.getBinding (action);
    Theme::label (g, getName(), r, Theme::type (14.0f), Theme::sub.interpolatedWith (Theme::text, hov));
    if (key.isValid()) drawKeyPill (g, key.toDisplayString(), r.withTrimmedLeft (90.0f), juce::Justification::centredRight, 12.0f);
    else Theme::label (g, T ("Attribuer une touche"), r, Theme::type (13.0f, 600), Theme::accentText.interpolatedWith (juce::Colours::white, 0.3f * hov), juce::Justification::centredRight);
}

//==============================================================================
void KeyDialog::open (HotkeyManager& m, const juce::String& action, std::function<void()> onChanged)
{
    if (! HotkeyManager::isSupported())
    {
        AskDialog::ask (T ("Raccourcis"), T ("Les raccourcis globaux ne sont disponibles que sous Windows."), { { T ("Fermer"), FlatButton::Look::primary, nullptr } });
        return;
    }
    auto& d = static_cast<KeyDialog&> (Dialog::show (std::make_unique<KeyDialog> (m, action, std::move (onChanged))));
    d.listen();
}

KeyDialog::KeyDialog (HotkeyManager& m, juce::String a, std::function<void()> fn)
    : Dialog (T ("Attribuer un raccourci"), 592, 388, icons::Ui::keyboard), manager (m), action (std::move (a)), onChanged (std::move (fn))
{
    using Look = FlatButton::Look;
    for (auto* b : { &again, &replace, &cancel, &both, &remove })
    {
        b->setFontSize (13.0f);
        addChildComponent (*b);
    }
    again.setText (T ("Autre touche"));
    again.setIcon (icons::Ui::keyboard);
    again.setLook (Look::primary);
    again.onClick = [this] { listen(); };
    replace.onClick = [this] { apply (true); };
    both.setText (T ("Garder les deux"));
    both.setLook (Look::ghost);
    both.onClick = [this] { apply (false); };
    cancel.setText (T ("Annuler"));
    cancel.onClick = [this] { close(); };
    remove.setText (T ("Retirer la touche"));
    remove.onClick = [this] { manager.clearBinding (action); received ({}, true); };
}

KeyDialog::~KeyDialog() { if (listening) manager.cancelCapture(); }

void KeyDialog::listen()
{
    key = {};
    same.clear();
    warning = warningDetail = {};
    listening = true;
    juce::Component::SafePointer<KeyDialog> safe (this);
    manager.beginCapture ([safe] (Hotkey k, bool cleared) { if (safe != nullptr) safe->received (k, cleared); });
    grabKeyboardFocus();
    startTimerHz (20);
    resized();
    repaint();
}

void KeyDialog::timerCallback()
{
    if (listening && ! manager.isCapturing()) { listening = false; stopTimer(); close(); return; }     // Échap
    repaint();
}

void KeyDialog::received (const Hotkey& k, bool cleared)
{
    listening = false;
    stopTimer();
    if (cleared)
    {
        manager.clearBinding (action);
        uisound::play (UiSound::toggleOff, 0.8f);
        HotkeyButton::refreshAll();
        const auto fn = onChanged;
        close();
        if (fn) fn();
        return;
    }
    key = k;
    same = manager.findActions (key);
    same.removeString (action);
    juce::StringArray overlaps;                  // ex. « A » et « A + Z »
    for (auto& [other, o] : manager.getAll())
        if (other != action && ! same.contains (other) && (o.isStrictSubsetOf (key) || key.isStrictSubsetOf (o)))
            overlaps.add (T ("« ") + o.toDisplayString() + T (" » (") + manager.describe (other) + ")");

    const auto keyName = key.toDisplayString();
    if (! same.isEmpty())
    {
        warning = keyName + T (" lance déjà « ") + manager.describe (same[0]) + T (" »") + (same.size() > 1 ? T (" et ") + juce::String (same.size() - 1) + T (" autre action.") : T ("."));
        warningDetail = T ("Rien n'est changé pour l'instant.");
        replace.setText (T ("Remplacer ") + keyName);
        replace.setHelp (keyName + T (" ne lancera plus « ") + manager.describe (same[0]) + T (" »"));
    }
    else if (! overlaps.isEmpty())
    {
        warning = keyName + T (" se mélange avec ") + overlaps[0] + ".";
        warningDetail = T ("Les deux peuvent se déclencher en même temps.");
        replace.setText (T ("Garder ") + keyName);
        replace.setHelp ({});
    }
    else { apply (false); return; }
    uisound::play (UiSound::error, 0.6f);
    resized();
    repaint();
}

void KeyDialog::apply (bool shouldReplace)
{
    if (shouldReplace && ! same.isEmpty()) manager.replaceBinding (action, key);
    else manager.setBinding (action, key);
    uisound::play (UiSound::toggleOn, 0.8f);
    HotkeyButton::refreshAll();
    const auto fn = onChanged;
    close();
    if (fn) fn();
}

void KeyDialog::layout (juce::Rectangle<int> r)
{
    area = r;
    const bool asked = warning.isNotEmpty();
    auto row = getLocalBounds().removeFromBottom (67).reduced (28, 0).withHeight (42);
    for (auto* b : { &again, &replace, &both }) b->setVisible (asked);
    both.setVisible (asked && ! same.isEmpty());
    cancel.setVisible (true);
    remove.setVisible (! asked && manager.getBinding (action).isValid());
    cancel.setBounds (row.removeFromLeft (121));
    if (asked)
    {
        again.setBounds (row.removeFromRight (179));
        row.removeFromRight (12);
        replace.setBounds (row.removeFromRight (juce::jmin (row.getWidth() - 12, juce::jmax (178, replace.getIdealWidth (32)))));
        both.setBounds (area.getRight() - 150, area.getY() + 167, 138, 36);
    }
    else remove.setBounds (row.removeFromRight (170));
}

void KeyDialog::paintContent (juce::Graphics& g)
{
    // (repères de la maquette, par rapport au contenu)
    const auto r = area.toFloat();
    const auto line = r.withTop (r.getY() + 24.0f).withHeight (26.0f);
    Theme::label (g, T ("Action"), line, Theme::type (14.0f, 600), Theme::sub);
    Theme::label (g, manager.describe (action), line.withTrimmedLeft (80.0f), Theme::type (16.0f, 600), juce::Colours::white, juce::Justification::centredRight);

    const auto field = r.withTop (r.getY() + 70.0f).withHeight (64.0f);
    const float pulse = listening && ! anim::reduced ? 0.75f + 0.25f * (float) std::sin (anim::nowMs() * 0.005) : 1.0f;
    Theme::card (g, field, 10.0f, Theme::bg, Theme::accentText.withMultipliedAlpha (pulse), 2.0f);
    const auto shown = listening ? manager.getCapturePreview() : key;
    if (shown.isValid()) drawKeyPill (g, shown.toDisplayString(), field, juce::Justification::centred, 15.0f, 24.0f);
    else Theme::label (g, T ("Appuie sur une touche, une combinaison ou un bouton de souris…"), field, Theme::type (14.0f), Theme::sub, juce::Justification::centred);

    const auto box = r.withTop (r.getY() + 150.0f).withHeight (70.0f);
    if (warning.isNotEmpty())
    {
        Theme::card (g, box, 10.0f, juce::Colour (0xff30251a), juce::Colour (0xff664b28));
        icons::draw (g, icons::Ui::warning, { box.getX() + 15.0f, box.getCentreY() - 10.0f, 20.0f, 20.0f }, Theme::orange);
        const float right = both.isVisible() ? 164.0f : 16.0f;
        Theme::label (g, warning, { box.getX() + 48.0f, box.getY() + 12.0f, box.getWidth() - 48.0f - right, 22.0f }, Theme::type (14.0f, 600), juce::Colour (0xffffd08a));
        Theme::label (g, warningDetail, { box.getX() + 48.0f, box.getY() + 36.0f, box.getWidth() - 48.0f - right, 20.0f }, Theme::type (13.0f), juce::Colour (0xffeccdaa));
    }
    else
    {
        const auto now = manager.getBinding (action);
        Theme::label (g, now.isValid() ? T ("Touche actuelle : ") + now.toDisplayString() + T (". Elle reste active tant que tu ne valides pas autre chose.") : T ("Aucune touche pour l'instant."),
                      box.withHeight (22.0f), Theme::type (13.0f), Theme::dim, juce::Justification::centred);
        Theme::label (g, T ("Échap annule. Tu peux tenir plusieurs touches à la fois."), box.withTrimmedTop (24.0f).withHeight (22.0f), Theme::type (13.0f), Theme::dim, juce::Justification::centred);
    }
}

//==============================================================================
float keycapsWidth (const juce::StringArray& keys, float height)
{
    if (keys.isEmpty()) return 0.0f;
    return juce::jmax (height, Theme::widthOf (Theme::type (11.0f, 600), keyText (keys)) + 16.0f);
}

float drawKeycaps (juce::Graphics& g, const juce::StringArray& keys, juce::Rectangle<float> area, float height, juce::Justification just, float)
{
    return keys.isEmpty() ? 0.0f : drawKeyPill (g, keyText (keys), area, just, 11.0f, height);
}

//==============================================================================
float drawWrappedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area,
                       const juce::Font& font, juce::Colour colour, juce::Justification just)
{
    juce::AttributedString as;
    as.setJustification (just);
    as.setWordWrap (juce::AttributedString::byWord);
    as.append (text, font, colour);
    juce::TextLayout layout;
    layout.createLayout (as, (float) area.getWidth());
    layout.draw (g, area.toFloat());
    return layout.getHeight();
}

//==============================================================================
namespace
{
class ComboListPopup : public juce::Component,
                       private juce::ListBoxModel
{
public:
    ComboListPopup (juce::ComboBox& b, const juce::String& countLabel) : box (&b)
    {
        int numItems = 0;
        if (auto* menu = b.getRootMenu())
        {
            for (juce::PopupMenu::MenuItemIterator it (*menu); it.next();)
            {
                const auto& item = it.getItem();
                if (item.isSeparator) continue;
                if (item.isSectionHeader) { all.add ({ 0, item.text, true }); continue; }
                if (item.itemID == 0) continue;
                all.add ({ item.itemID, item.text, false });
                ++numItems;
            }
        }
        current = b.getSelectedId();

        if (countLabel.isNotEmpty())
            caption = juce::String (numItems) + " " + countLabel;

        if (numItems > 12)
        {
            filter.setFont (Theme::font (14.0f));
            filter.setJustification (juce::Justification::centredLeft);
            filter.setIndents (10, 0);
            filter.setColour (juce::TextEditor::backgroundColourId, Theme::panel3);
            filter.setColour (juce::TextEditor::outlineColourId, Theme::border);
            filter.setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
            filter.setColour (juce::TextEditor::textColourId, Theme::text);
            filter.onTextChange = [this] { applyFilter(); };
            filter.onNav = [this] (int dir) { move (dir); };
            filter.onReturn = [this] { choose (list.getSelectedRow()); };
            filter.onEscape = [this] { close(); };
            addAndMakeVisible (filter);
            hasFilter = true;
        }

        list.setModel (this);
        list.setRowHeight (rowH);
        list.setMouseMoveSelectsRows (true);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        list.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, Theme::textDim);
        list.getVerticalScrollBar().setAutoHide (false);
        addAndMakeVisible (list);

        // Taille : assez large pour les noms, et au plus ~55 % de la hauteur de l'écran
        auto area = juce::Desktop::getInstance().getDisplays().getDisplayForRect (b.getScreenBounds())->userArea;
        const auto font = Theme::font (15.0f);
        int w = b.getWidth();
        for (auto& r : all)
            w = juce::jmax (w, (int) font.getStringWidthFloat (r.text) + 70);
        w = juce::jmin (w, area.getWidth() - 120);

        const int maxRows = juce::jmax (5, (int) (area.getHeight() * 0.55f) / rowH);
        const int rows = juce::jlimit (1, maxRows, all.size());
        setSize (w, topHeight() + rows * rowH + 8);

        applyFilter();
    }

    ~ComboListPopup() override
    {
        list.setModel (nullptr);
        if (box != nullptr)
            box->hidePopup();          // la liste peut se rouvrir au prochain clic
    }

    void parentHierarchyChanged() override
    {
        juce::Component* target = hasFilter ? static_cast<juce::Component*> (&filter) : &list;
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<juce::Component> (target)]
                                         { if (sp != nullptr && sp->isShowing()) sp->grabKeyboardFocus(); });
    }

    void paint (juce::Graphics& g) override
    {
        if (caption.isNotEmpty())
        {
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (12.0f, true));
            g.drawText (caption.toUpperCase(), 10, 4, getWidth() - 20, 20, juce::Justification::centredLeft);
        }
        if (shown.isEmpty())
        {
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (14.0f));
            g.drawText (juce::String::fromUTF8 ("Rien ne correspond"), list.getBounds(), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (caption.isNotEmpty()) r.removeFromTop (captionH);
        if (hasFilter)
        {
            filter.setBounds (r.removeFromTop (filterH).reduced (6, 2));
            r.removeFromTop (4);
        }
        list.setBounds (r.reduced (2, 2));
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.isKeyCode (juce::KeyPress::returnKey)) { choose (list.getSelectedRow()); return true; }
        if (k.isKeyCode (juce::KeyPress::escapeKey)) { close(); return true; }
        return false;
    }

private:
    struct Row { int id; juce::String text; bool heading; };

    /** Champ de recherche qui laisse les flèches / Entrée / Échap piloter la liste. */
    struct FilterEditor : juce::TextEditor
    {
        std::function<void (int)> onNav;
        std::function<void()> onReturn, onEscape;
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k.isKeyCode (juce::KeyPress::upKey))     { if (onNav) onNav (-1); return true; }
            if (k.isKeyCode (juce::KeyPress::downKey))   { if (onNav) onNav (1);  return true; }
            if (k.isKeyCode (juce::KeyPress::returnKey)) { if (onReturn) onReturn(); return true; }
            if (k.isKeyCode (juce::KeyPress::escapeKey)) { if (onEscape) onEscape(); return true; }
            return juce::TextEditor::keyPressed (k);
        }
        void paintOverChildren (juce::Graphics& g) override
        {
            juce::TextEditor::paintOverChildren (g);
            if (getTotalNumChars() == 0)       // indication visible même quand on peut taper
            {
                g.setColour (Theme::textFaint);
                g.setFont (Theme::font (14.0f));
                g.drawText (juce::String::fromUTF8 ("Tape pour chercher…"), getLocalBounds().reduced (10, 0),
                            juce::Justification::centredLeft);
            }
        }
    };

    int topHeight() const { return (caption.isNotEmpty() ? captionH : 0) + (hasFilter ? filterH + 4 : 0) + 4; }

    void applyFilter()
    {
        const auto q = filter.getText().trim();
        shown.clear();
        int pendingHeading = -1;
        for (int i = 0; i < all.size(); ++i)
        {
            const auto& r = all.getReference (i);
            if (r.heading) { pendingHeading = i; continue; }
            if (q.isNotEmpty() && ! r.text.containsIgnoreCase (q)) continue;
            if (pendingHeading >= 0) { shown.add (pendingHeading); pendingHeading = -1; }
            shown.add (i);
        }
        list.updateContent();

        // Sélection : l'élément actuel s'il est visible, sinon le premier élément
        int sel = -1;
        for (int k = 0; k < shown.size(); ++k)
        {
            const auto& r = all.getReference (shown[k]);
            if (r.heading) continue;
            if (sel < 0) sel = k;
            if (r.id == current) { sel = k; break; }
        }
        if (sel >= 0)
        {
            list.selectRow (sel, true, true);
            list.scrollToEnsureRowIsOnscreen (sel);
        }
        else list.deselectAllRows();
        repaint();
    }

    void move (int dir)
    {
        int r = list.getSelectedRow();
        for (int guard = 0; guard < shown.size(); ++guard)
        {
            r += dir;
            if (r < 0 || r >= shown.size()) return;
            if (! all[shown[r]].heading) break;
        }
        list.selectRow (r);
    }

    int getNumRows() override { return shown.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, shown.size())) return;
        const auto& r = all.getReference (shown[row]);
        if (r.heading)
        {
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (12.0f, true));
            g.drawText (r.text.toUpperCase(), 12, 0, w - 16, h, juce::Justification::bottomLeft);
            return;
        }
        if (selected)
        {
            auto rr = juce::Rectangle<float> (3.0f, 1.5f, (float) w - 6.0f, (float) h - 3.0f);
            g.setGradientFill (juce::ColourGradient (Theme::accent.withAlpha (0.45f), rr.getX(), rr.getY(),
                                                     Theme::accent.withAlpha (0.25f), rr.getRight(), rr.getY(), false));
            g.fillRoundedRectangle (rr, 7.0f);
        }
        if (r.id == current)
        {
            // coche dessinée (la police n'a pas forcément le symbole ✓)
            juce::Path tick;
            const float cy = (float) h * 0.5f;
            tick.startNewSubPath (11.0f, cy);
            tick.lineTo (15.0f, cy + 4.0f);
            tick.lineTo (22.0f, cy - 5.0f);
            g.setColour (Theme::accent.brighter (0.5f));
            g.strokePath (tick, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        Theme::label (g, r.text, juce::Rectangle<int> (30, 0, w - 36, h).toFloat(), Theme::font (15.0f, r.id == current), Theme::text);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override { choose (row); }
    void selectedRowsChanged (int) override { if (list.isMouseOver (true)) uisound::play (UiSound::hover); }
    void returnKeyPressed (int row) override                          { choose (row); }

    void choose (int row)
    {
        if (! juce::isPositiveAndBelow (row, shown.size())) return;
        const auto& r = all.getReference (shown[row]);
        if (r.heading) return;
        uisound::play (UiSound::click, 0.8f);
        if (box != nullptr)
            box->setSelectedId (r.id, juce::sendNotificationAsync);
        close();
    }

    void close()
    {
        if (auto* c = findParentComponentOfClass<juce::CallOutBox>())
            c->dismiss();
    }

    static constexpr int rowH = 30, captionH = 24, filterH = 34;
    juce::Component::SafePointer<juce::ComboBox> box;
    juce::Array<Row> all;
    juce::Array<int> shown;
    int current = 0;
    juce::String caption;
    bool hasFilter = false;
    FilterEditor filter;
    juce::ListBox list;
};
} // namespace

void ListComboBox::showPopup()
{
    if (getNumItems() == 0)
        return;
    uisound::play (UiSound::popup);
    auto popup = std::make_unique<ComboListPopup> (*this, countLabel);
    juce::CallOutBox::launchAsynchronously (std::move (popup), getScreenBounds(), nullptr);
}

//==============================================================================
NamePrompt::NamePrompt (juce::String t, juce::String initial, juce::String okText, std::function<void (juce::String)> cb)
    : Dialog (std::move (t), 460, 220), onOk (std::move (cb))
{
    headerHeight = 68;
    footerHeight = 78;
    editor.setFont (Theme::type (15.0f));
    editor.setIndents (12, 0);
    editor.setJustification (juce::Justification::centredLeft);
    editor.setInputRestrictions (60);
    editor.setText (initial, false);
    editor.setSelectAllWhenFocused (true);
    editor.onReturnKey = [this] { confirm(); };
    editor.onEscapeKey = [this] { close(); };
    editor.onTextChange = [this] { okButton->setEnabled (editor.getText().trim().isNotEmpty()); };
    addAndMakeVisible (editor);
    okButton = &addFooterButton (okText, FlatButton::Look::primary, [this] { confirm(); });
    addFooterButton (T ("Annuler"), FlatButton::Look::normal, [this] { close(); });
    okButton->setEnabled (initial.trim().isNotEmpty());
}

void NamePrompt::show (juce::Component&, juce::String title, juce::String initial, juce::String okText,
                       std::function<void (juce::String)> onOk)
{
    auto& d = static_cast<NamePrompt&> (Dialog::show (std::make_unique<NamePrompt> (std::move (title), std::move (initial), std::move (okText), std::move (onOk))));
    if (d.editor.isShowing()) { d.editor.grabKeyboardFocus(); d.editor.selectAll(); }
}

void NamePrompt::confirm()
{
    const auto text = editor.getText().trim();
    if (text.isEmpty()) { uisound::play (UiSound::error); return; }
    auto cb = onOk;
    close();
    if (cb) cb (text);
}

void NamePrompt::layout (juce::Rectangle<int> r)
{
    editor.setBounds (r.withSizeKeepingCentre (r.getWidth(), 42));
}

//==============================================================================
Toast::Toast()
{
    setInterceptsMouseClicks (true, true);
    actionButton.setFontSize (13.0f);
    actionButton.onClick = [this]
    {
        auto a = action;
        hide();
        if (a) a();
    };
    addChildComponent (actionButton);
    closeButton.setIconSize (14.0f);
    closeButton.setHelp (T ("Fermer"));
    closeButton.onClick = [this] { hide(); };
    addAndMakeVisible (closeButton);
    setVisible (false);
}

void Toast::show (const juce::String& m, const juce::String& actionText, std::function<void()> a, bool w, int durationMs)
{
    message = m;
    action = std::move (a);
    warning = w;
    actionButton.setText (actionText);
    actionButton.setVisible (actionText.isNotEmpty() && action != nullptr);
    // Une confirmation simple passe vite ; ce qu'on peut annuler reste au moins 6 s
    left = durationMs > 0 ? durationMs : actionButton.isVisible() ? 7000 : juce::jmax (warning ? 4500 : 2200, message.length() * 55);
    last = juce::Time::getMillisecondCounterHiRes();
    if (onLayoutNeeded) onLayoutNeeded();
    if (! isVisible())
    {
        setVisible (true);
        anim::fadeIn (*this, 160.0f, 6.0f);
    }
    toFront (false);
    resized();
    repaint();
    startTimerHz (10);
}

void Toast::hide()
{
    stopTimer();
    action = nullptr;
    setVisible (false);
}

int Toast::getIdealWidth() const
{
    int w = 66 + (int) std::ceil (Theme::widthOf (Theme::type (14.0f, 500), message)) + 22 + 44;
    if (actionButton.isVisible()) w += actionButton.getIdealWidth() + 8;
    return w;
}

void Toast::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (! isMouseOver (true) && ! hasKeyboardFocus (true)) left -= now - last;       // le temps s'arrête sous la souris ou au clavier
    last = now;
    if (left <= 0) hide();
}

void Toast::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (6.0f, slim ? 2.0f : 4.0f);
    Theme::drawShadow (g, r, 10.0f, 1.0f, 4.0f);
    Theme::card (g, r, 10.0f, warning ? Theme::hot.fill : Theme::panel2, warning ? Theme::hot.edge : Theme::line);
    icons::draw (g, warning ? icons::Ui::warning : icons::Ui::check, { r.getX() + 18.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f }, warning ? Theme::hot.text : Theme::aqua);
    const auto textArea = r.withTrimmedLeft (52.0f).withTrimmedRight (44.0f + (actionButton.isVisible() ? (float) actionButton.getWidth() + 8.0f : 0.0f));
    Theme::paragraph (g, message, textArea, Theme::type (slim ? 13.0f : 14.0f, 500), warning ? Theme::hot.text : Theme::text);
}

void Toast::resized()
{
    auto r = getLocalBounds().reduced (12, 6);
    closeButton.setBounds (r.removeFromRight (32).withSizeKeepingCentre (32, 32));
    r.removeFromRight (4);
    if (actionButton.isVisible())
        actionButton.setBounds (r.removeFromRight (actionButton.getIdealWidth()).withSizeKeepingCentre (actionButton.getIdealWidth(), 34));
}

//==============================================================================
void SendMeter::push (float peak, float limiterGain)
{
    const float db = juce::Decibels::gainToDecibels (peak, -90.0f);
    // affichage : monte tout de suite, redescend doucement
    levelDb = db > levelDb ? db : juce::jmax (db, levelDb - 1.2f);
    if (db >= holdDb) { holdDb = db; holdFrames = 50; }
    else if (--holdFrames < 0) holdDb = juce::jmax (-90.0f, holdDb - 0.8f);
    // niveau « de parole » : crêtes récentes, lissées sur ~1,5 s (sert au verdict)
    if (db > -50.0f) { speechDb = speechDb < -80.0f ? db : speechDb + (db - speechDb) * (db > speechDb ? 0.08f : 0.015f); silentFrames = 0; }
    else if (++silentFrames > 90) speechDb = -90.0f;
    const float red = -juce::Decibels::gainToDecibels (juce::jlimit (0.0001f, 1.0f, limiterGain), -80.0f);
    limDb = red > limDb ? red : limDb + (red - limDb) * 0.05f;

    const auto v = speechDb < -80.0f ? Verdict::silent
                 : (limDb > 3.0f || speechDb > -1.5f) ? Verdict::loud
                 : speechDb < -24.0f ? Verdict::low : Verdict::good;
    if (v != verdict) verdict = v;
    repaint();
}

void SendMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto bar = area.removeFromTop (12.0f).reduced (1.0f, 0.0f);
    const float rad = bar.getHeight() * 0.5f;
    auto toX = [&bar] (float db) { return bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb)); };

    g.setColour (Theme::bg.withAlpha (0.7f));
    g.fillRoundedRectangle (bar, rad);
    // zones : faible | bon | fort | limiteur
    auto zone = [&] (float a, float b, juce::Colour c)
    {
        g.setColour (c.withAlpha (0.13f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (toX (a), bar.getY(), toX (b), bar.getBottom()));
    };
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (bar, rad);
        g.reduceClipRegion (clip);
        zone (-24.0f, -6.0f, Theme::green);
        zone (-6.0f, -1.0f, Theme::orange);
        zone (-1.0f, maxDb, Theme::red);

        const float x = toX (levelDb);
        if (x > bar.getX() + 1.0f)
        {
            juce::ColourGradient grad (Theme::accent2, bar.getX(), 0, Theme::red, bar.getRight(), 0, false);
            grad.addColour ((double) ((-24.0f - minDb) / (maxDb - minDb)), Theme::green);
            grad.addColour ((double) ((-6.0f - minDb) / (maxDb - minDb)), Theme::green);
            grad.addColour ((double) ((-1.0f - minDb) / (maxDb - minDb)), Theme::orange);
            g.setGradientFill (grad);
            g.fillRect (bar.withRight (x));
        }
        g.setColour (Theme::text.withAlpha (0.85f));
        const float hx = toX (holdDb);
        if (holdDb > minDb) g.fillRect (hx - 1.0f, bar.getY(), 2.0f, bar.getHeight());
    }
    g.setColour (Theme::border.withAlpha (0.9f));
    g.drawRoundedRectangle (bar, rad, 1.0f);

    // graduations
    g.setFont (Theme::font (10.5f));
    const bool wide = bar.getWidth() > 340.0f;
    for (float db : { -36.0f, -24.0f, -12.0f, -6.0f, 0.0f, 6.0f })
    {
        if (! wide && (db == -6.0f || db == 6.0f)) continue;
        const float x = toX (db);
        g.setColour (Theme::textFaint.withAlpha (0.6f));
        g.fillRect (x - 0.5f, bar.getBottom() + 2.0f, 1.0f, 3.0f);
        g.setColour (Theme::textFaint);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (x - 18.0f, bar.getBottom() + 4.0f, 36.0f, 13.0f),
                    juce::Justification::centred, false);
    }
}
