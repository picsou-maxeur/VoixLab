#include "Widgets.h"

//==============================================================================
ParamSlider::ParamSlider (juce::String n, juce::String lo, juce::String hi,
                          std::function<juce::String (float)> fmt, juce::Colour acc, float defVal,
                          int numSteps)
    : name (std::move (n)), low (std::move (lo)), high (std::move (hi)), format (std::move (fmt)),
      defaultValue (defVal), steps (numSteps), accent (acc)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (0.0, 1.0, steps > 1 ? 1.0 / (double) (steps - 1) : 0.0);
    slider.setColour (juce::Slider::trackColourId, accent);
    slider.setValue (defaultValue, juce::dontSendNotification);
    slider.setMouseCursor (juce::MouseCursor::PointingHandCursor);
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
    };
    slider.onDoubleClick = [this]
    {
        uisound::play (UiSound::click, 0.7f);
        animateTo (defaultValue);
    };
    slider.setTooltip (T ("Double-clic pour revenir à la valeur par défaut"));
    addAndMakeVisible (slider);
}

void ParamSlider::setValue (float v)
{
    ++animToken;
    slider.setValue (v, juce::dontSendNotification);
    lastStep = steps > 1 ? juce::roundToInt (v * (float) (steps - 1)) : (int) std::floor (v * 10.0f + 0.0001f);
    repaint();
}

void ParamSlider::animateTo (float target, float durationMs)
{
    const float start = (float) slider.getValue();
    if (std::abs (target - start) < 1.0e-4f) return;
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
    auto r = getLocalBounds();
    auto top = r.removeFromTop (22);

    const auto v = (float) slider.getValue();
    const auto valueText = format ? format (v) : juce::String (juce::roundToInt (v * 100)) + " %";

    // Valeur dans une petite pastille teintée
    const auto vf = Theme::font (13.0f, true);
    const float vw = (float) vf.getStringWidth (valueText) + 16.0f;
    auto pill = juce::Rectangle<float> ((float) top.getRight() - vw, (float) top.getY() + 1.0f, vw, 20.0f);
    const float hov = anim::follow (*this, "valHover", slider.isMouseOverOrDragging() ? 1.0f : 0.0f, 150.0f);
    g.setColour (accent.withAlpha (0.12f + 0.12f * hov));
    g.fillRoundedRectangle (pill, 10.0f);
    g.setColour (accent.brighter (0.55f));
    g.setFont (vf);
    g.drawText (valueText, pill, juce::Justification::centred);

    g.setColour (Theme::text);
    g.setFont (Theme::font (14.5f, true));
    g.drawText (name, top.withTrimmedRight ((int) vw + 6), juce::Justification::centredLeft, true);

    auto bottom = r.removeFromBottom (18);
    g.setColour (Theme::textFaint.interpolatedWith (Theme::textDim, 0.6f));
    g.setFont (Theme::font (12.0f));
    g.drawText (low, bottom, juce::Justification::centredLeft);
    g.drawText (high, bottom, juce::Justification::centredRight);

    if (markerPos >= 0.0f)
    {
        // même géométrie que la piste du slider (LookAndFeel : marge = rayon du curseur)
        const auto sb = slider.getBounds();
        const float rad = (float) slider.getLookAndFeel().getSliderThumbRadius (slider);
        const float x0 = (float) sb.getX() + rad, x1 = (float) sb.getRight() - rad;
        const float x = x0 + (x1 - x0) * markerPos;
        g.setColour (Theme::textDim.withAlpha (0.8f));
        g.fillRoundedRectangle (juce::Rectangle<float> (x - 1.0f, (float) sb.getCentreY() + 7.0f, 2.0f, 5.0f), 1.0f);
        g.setFont (Theme::font (11.5f, true));
        g.drawText (markerLabel, juce::Rectangle<float> (x - 30.0f, (float) bottom.getY(), 60.0f, (float) bottom.getHeight()),
                    juce::Justification::centred);
    }
}

void ParamSlider::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (22);
    r.removeFromBottom (18);
    slider.setBounds (r.reduced (-4, 0));
}

//==============================================================================
PillButton::PillButton (juce::String on, juce::String off, juce::Colour c)
    : juce::Button (on), onText (std::move (on)), offText (std::move (off)), onColour (c)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    onStateChange = [this] { repaint(); };
}

void PillButton::clicked()
{
    // l'état final peut être fixé par onClick : on lit après coup
    juce::Component::SafePointer<PillButton> sp (this);
    juce::MessageManager::callAsync ([sp]
    {
        if (sp != nullptr) uisound::play (sp->getToggleState() ? UiSound::toggleOn : UiSound::toggleOff);
    });
}

void PillButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const bool isOn = getToggleState();
    const float on   = anim::follow (*this, "on",   isOn ? 1.0f : 0.0f, 260.0f, anim::Ease::outCubic);
    const float knob = anim::follow (*this, "knob", isOn ? 1.0f : 0.0f, 320.0f, anim::Ease::outBack);
    const float hov  = anim::follow (*this, "hov",  over ? 1.0f : 0.0f, 150.0f);
    const float dn   = anim::follow (*this, "down", down ? 1.0f : 0.0f, 90.0f);

    auto r = getLocalBounds().toFloat().reduced (2.0f);
    r = r.withSizeKeepingCentre (r.getWidth() - 4.0f * dn, r.getHeight() - 2.0f * dn);
    const float radius = r.getHeight() * 0.5f;

    Theme::drawGlow (g, r, radius, onColour, on * (0.55f + 0.45f * hov), 10.0f);

    const auto offFill = Theme::panel2.interpolatedWith (Theme::panel3, 0.6f * hov);
    g.setColour (offFill);
    g.fillRoundedRectangle (r, radius);
    if (on > 0.01f)
    {
        g.setGradientFill (juce::ColourGradient (onColour.brighter (0.15f).withAlpha (on), r.getX(), r.getY(),
                                                 onColour.darker (0.25f).withAlpha (on), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
    g.fillRoundedRectangle (r, radius);
    g.setColour (Theme::border.brighter (0.3f * hov).interpolatedWith (onColour.brighter (0.35f), on));
    g.drawRoundedRectangle (r, radius, 1.0f);

    // Petit interrupteur à gauche
    const float th = juce::jmin (18.0f, r.getHeight() - 14.0f), tw = th * 1.75f;
    auto track = juce::Rectangle<float> (r.getX() + 12.0f, r.getCentreY() - th * 0.5f, tw, th);
    g.setColour (Theme::bg.withAlpha (0.55f).interpolatedWith (juce::Colours::white.withAlpha (0.28f), on));
    g.fillRoundedRectangle (track, th * 0.5f);
    const float kd = th - 4.0f;
    const float kx = track.getX() + 2.0f + (tw - kd - 4.0f) * knob;
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillEllipse (kx, track.getY() + 2.5f, kd, kd);
    g.setColour (Theme::textDim.interpolatedWith (juce::Colours::white, on));
    g.fillEllipse (kx, track.getY() + 2.0f, kd, kd);

    g.setColour (Theme::textDim.interpolatedWith (Theme::text, hov).interpolatedWith (juce::Colours::white, on));
    g.setFont (Theme::font (14.0f, true));
    g.drawText (isOn ? onText : offText, r.withTrimmedLeft (tw + 18.0f).withTrimmedRight (12.0f),
                juce::Justification::centred, true);
}

//==============================================================================
IconButton::IconButton (icons::Ui i, juce::String tip, bool r) : juce::Button ("icon"), icon (i), round (r)
{
    setTooltip (tip);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", over && isEnabled() ? 1.0f : 0.0f, 150.0f);
    const float on  = anim::follow (*this, "on", getToggleState() ? 1.0f : 0.0f, 220.0f);
    const float dn  = anim::follow (*this, "down", down ? 1.0f : 0.0f, 90.0f);

    auto r = getLocalBounds().toFloat().reduced (2.0f);
    r = r.withSizeKeepingCentre (r.getWidth() - 3.0f * dn, r.getHeight() - 3.0f * dn);
    const float radius = round ? r.getHeight() * 0.5f : 10.0f;

    Theme::drawGlow (g, r, radius, activeColour, on * 0.8f, 8.0f);
    g.setColour (Theme::panel2.interpolatedWith (Theme::panel3, hov));
    g.fillRoundedRectangle (r, radius);
    if (on > 0.01f)
    {
        g.setColour (activeColour.withAlpha (0.85f * on));
        g.fillRoundedRectangle (r, radius);
    }
    g.setColour (Theme::border.brighter (0.3f * hov).withAlpha (1.0f - 0.7f * on));
    g.drawRoundedRectangle (r, radius, 1.0f);

    const float is = juce::jmin (20.0f, r.getHeight() * 0.52f);
    auto iconArea = label.isEmpty() ? r.withSizeKeepingCentre (is, is)
                                    : juce::Rectangle<float> (r.getX() + 12.0f, r.getCentreY() - is * 0.5f, is, is);
    const auto c = (! isEnabled() ? Theme::textFaint : Theme::textDim.interpolatedWith (Theme::text, hov)).interpolatedWith (juce::Colours::white, on);

    juce::Graphics::ScopedSaveState ss (g);
    if (spinning)
    {
        const float a = (float) std::fmod (anim::nowMs() * 0.004, juce::MathConstants<double>::twoPi);
        g.addTransform (juce::AffineTransform::rotation (std::sin (a) * 0.35f, iconArea.getCentreX(), iconArea.getCentreY()));
        anim::requestFrame (*this);
    }
    const bool filled = icon == icons::Ui::play || icon == icons::Ui::stop || icon == icons::Ui::starFilled || icon == icons::Ui::record;
    if (filled) icons::fill (g, icons::get (icon), iconArea, c);
    else        icons::draw (g, icons::get (icon), iconArea, c, 1.9f);

    if (label.isNotEmpty())
    {
        g.setColour (c);
        g.setFont (Theme::font (14.0f, true));
        g.drawText (label, r.withTrimmedLeft (is + 20.0f).withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
    }
}

//==============================================================================
SearchField::SearchField (juce::String p) : placeholder (std::move (p))
{
    setFont (Theme::font (14.5f));
    setJustification (juce::Justification::centredLeft);
    setIndents (36, 0);
    setColour (juce::TextEditor::backgroundColourId, Theme::panel2);
    setTextToShowWhenEmpty (placeholder, Theme::textFaint);
    setSelectAllWhenFocused (false);
    setBorder (juce::BorderSize<int> (0, 0, 0, 30));     // place pour la croix « effacer »
}


juce::Rectangle<float> SearchField::clearArea() const
{
    return getLocalBounds().toFloat().removeFromRight (34.0f).withSizeKeepingCentre (22.0f, 22.0f);
}

void SearchField::paintOverChildren (juce::Graphics& g)
{
    juce::TextEditor::paintOverChildren (g);
    const float f = anim::follow (*this, "focus", hasKeyboardFocus (true) ? 1.0f : 0.0f, 160.0f);
    icons::draw (g, icons::get (icons::Ui::search), juce::Rectangle<float> (11.0f, (float) getHeight() * 0.5f - 9.0f, 18.0f, 18.0f),
                 Theme::textFaint.interpolatedWith (Theme::accent.brighter (0.5f), f), 2.0f);
    if (! isEmpty())
    {
        const bool over = isMouseOver() && clearArea().contains (getMouseXYRelative().toFloat());
        auto c = clearArea();
        g.setColour ((over ? Theme::panel3.brighter (0.2f) : Theme::panel3));
        g.fillEllipse (c);
        icons::draw (g, icons::get (icons::Ui::close), c.reduced (6.0f), Theme::text, 2.4f);
    }
    if (isEmpty() && ! hasKeyboardFocus (true))
    {
        // rien : le texte indicatif est dessiné par l'éditeur
    }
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
        if (! isEmpty()) { clear(); if (onTextChange) onTextChange(); }
        if (onEscapeKey) onEscapeKey();
        return true;
    }
    return juce::TextEditor::keyPressed (k);
}

//==============================================================================
void SegmentedTabs::addTab (const juce::String& name, icons::Ui icon) { tabs.push_back ({ name, icon }); repaint(); }

void SegmentedTabs::setSelected (int index, bool notify)
{
    if (index == selected) return;
    selected = index;
    repaint();
    if (notify && onChange) onChange (index);
}

juce::Rectangle<float> SegmentedTabs::tabBounds (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    const float w = r.getWidth() / (float) juce::jmax (1, (int) tabs.size());
    return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
}

int SegmentedTabs::indexAt (juce::Point<int> p) const
{
    for (int i = 0; i < (int) tabs.size(); ++i)
        if (tabBounds (i).contains (p.toFloat())) return i;
    return -1;
}

void SegmentedTabs::paint (juce::Graphics& g)
{
    auto bg = getLocalBounds().toFloat();
    g.setColour (Theme::panel.withAlpha (0.9f));
    g.fillRoundedRectangle (bg, 13.0f);
    g.setColour (Theme::border);
    g.drawRoundedRectangle (bg.reduced (0.5f), 13.0f, 1.0f);

    // Indicateur qui glisse vers l'onglet choisi
    const auto target = tabBounds (selected);
    const float ix = anim::follow (*this, "ix", target.getX(), 320.0f, anim::Ease::outCubic);
    const auto ind = juce::Rectangle<float> (ix, target.getY(), target.getWidth(), target.getHeight());
    Theme::drawGlow (g, ind, 10.0f, Theme::accent, 0.7f, 8.0f);
    g.setGradientFill (juce::ColourGradient (Theme::accent.brighter (0.12f), ind.getX(), ind.getY(),
                                             Theme::accent.darker (0.25f), ind.getRight(), ind.getBottom(), false));
    g.fillRoundedRectangle (ind, 10.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.14f), ind.getX(), ind.getY(),
                                             juce::Colours::white.withAlpha (0.0f), ind.getX(), ind.getCentreY(), false));
    g.fillRoundedRectangle (ind, 10.0f);

    for (int i = 0; i < (int) tabs.size(); ++i)
    {
        auto r = tabBounds (i);
        const float hov = anim::follow (*this, juce::Identifier ("h" + juce::String (i)), i == hovered && i != selected ? 1.0f : 0.0f, 150.0f);
        if (hov > 0.01f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f * hov));
            g.fillRoundedRectangle (r, 10.0f);
        }
        // le texte passe en blanc dès que l'indicateur le recouvre
        const float cover = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (ix - r.getX()) / r.getWidth());
        const auto c = Theme::textDim.interpolatedWith (Theme::text, hov).interpolatedWith (juce::Colours::white, cover);

        const auto f = Theme::font (14.5f, true);
        const float textW = (float) f.getStringWidth (tabs[(size_t) i].name);
        const float total = 18.0f + 8.0f + textW;
        const float x0 = r.getCentreX() - total * 0.5f;
        icons::draw (g, icons::get (tabs[(size_t) i].icon), { x0, r.getCentreY() - 9.0f, 18.0f, 18.0f }, c, 1.9f);
        g.setColour (c);
        g.setFont (f);
        g.drawText (tabs[(size_t) i].name, juce::Rectangle<float> (x0 + 26.0f, r.getY(), textW + 4.0f, r.getHeight()),
                    juce::Justification::centredLeft);
    }
}

void SegmentedTabs::mouseMove (const juce::MouseEvent& e)
{
    const int h = indexAt (e.getPosition());
    if (h != hovered)
    {
        hovered = h;
        if (h >= 0 && h != selected) uisound::play (UiSound::hover);
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void SegmentedTabs::mouseExit (const juce::MouseEvent&) { hovered = -1; repaint(); }

void SegmentedTabs::mouseUp (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i >= 0 && i != selected)
    {
        uisound::play (UiSound::tab);
        setSelected (i, true);
    }
}

//==============================================================================
void ChipBar::setChips (std::vector<Chip> c)
{
    chips = std::move (c);
    selected = juce::jlimit (0, juce::jmax (0, (int) chips.size() - 1), selected);
    layout();
    repaint();
}

void ChipBar::setCount (int index, int count)
{
    if (! juce::isPositiveAndBelow (index, (int) chips.size()) || chips[(size_t) index].count == count) return;
    chips[(size_t) index].count = count;
    layout();
    repaint();
}

void ChipBar::setSelected (int index)
{
    if (index == selected) return;
    selected = index;
    // garder la pastille choisie visible
    if (juce::isPositiveAndBelow (index, (int) rects.size()))
    {
        const auto r = rects[(size_t) index];
        if (r.getX() - scroll < 0) scroll = r.getX();
        else if (r.getRight() - scroll > (float) getWidth()) scroll = r.getRight() - (float) getWidth();
    }
    repaint();
}

void ChipBar::layout()
{
    rects.clear();
    float x = 0;
    const auto f = Theme::font (13.5f, true);
    for (auto& c : chips)
    {
        float w = (float) f.getStringWidth (c.text) + 26.0f;
        if (c.star) w += 18.0f;
        if (c.count >= 0) w += (float) Theme::font (11.5f, true).getStringWidth (juce::String (c.count)) + 12.0f;
        rects.push_back ({ x, 0.0f, w, (float) getHeight() });
        x += w + 6.0f;
    }
    contentW = juce::jmax (0.0f, x - 6.0f);
    scroll = juce::jlimit (0.0f, juce::jmax (0.0f, contentW - (float) getWidth()), scroll);
}

int ChipBar::indexAt (juce::Point<int> p) const
{
    for (int i = 0; i < (int) rects.size(); ++i)
        if (rects[(size_t) i].translated (-scroll, 0).contains (p.toFloat())) return i;
    return -1;
}

void ChipBar::paint (juce::Graphics& g)
{
    if (rects.empty()) return;
    const float sc = anim::follow (*this, "scroll", scroll, 220.0f);
    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::translation (-sc, 0.0f));

    // pastille de sélection qui glisse
    const auto target = rects[(size_t) juce::jlimit (0, (int) rects.size() - 1, selected)];
    const float sx = anim::follow (*this, "sx", target.getX(), 300.0f);
    const float sw = anim::follow (*this, "sw", target.getWidth(), 300.0f);
    const auto sel = juce::Rectangle<float> (sx, target.getY(), sw, target.getHeight()).reduced (0.5f);

    for (int i = 0; i < (int) chips.size(); ++i)
    {
        const auto r = rects[(size_t) i].reduced (0.5f);
        const float hov = anim::follow (*this, juce::Identifier ("h" + juce::String (i)), i == hovered ? 1.0f : 0.0f, 140.0f);
        g.setColour (Theme::panel2.interpolatedWith (Theme::panel3, hov));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (Theme::border.brighter (0.2f * hov));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    }

    Theme::drawGlow (g, sel, sel.getHeight() * 0.5f, Theme::accent, 0.55f, 7.0f);
    g.setGradientFill (juce::ColourGradient (Theme::accent.brighter (0.12f), sel.getX(), sel.getY(),
                                             Theme::accent.darker (0.2f), sel.getX(), sel.getBottom(), false));
    g.fillRoundedRectangle (sel, sel.getHeight() * 0.5f);

    for (int i = 0; i < (int) chips.size(); ++i)
    {
        const auto r = rects[(size_t) i];
        const auto& c = chips[(size_t) i];
        const float cover = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (sx - r.getX()) / juce::jmax (1.0f, r.getWidth()));
        const auto col = Theme::textDim.interpolatedWith (Theme::text, i == hovered ? 1.0f : 0.0f).interpolatedWith (juce::Colours::white, cover);
        float x = r.getX() + 13.0f;
        if (c.star)
        {
            icons::fill (g, icons::get (icons::Ui::starFilled), { x - 1.0f, r.getCentreY() - 7.5f, 15.0f, 15.0f },
                         Theme::orange.interpolatedWith (juce::Colours::white, cover * 0.3f));
            x += 18.0f;
        }
        const auto f = Theme::font (13.5f, true);
        g.setColour (col);
        g.setFont (f);
        const float tw = (float) f.getStringWidth (c.text);
        g.drawText (c.text, juce::Rectangle<float> (x, r.getY(), tw + 2.0f, r.getHeight()), juce::Justification::centredLeft);
        if (c.count >= 0)
        {
            const auto cf = Theme::font (11.5f, true);
            const auto t = juce::String (c.count);
            auto badge = juce::Rectangle<float> (x + tw + 6.0f, r.getCentreY() - 8.0f, (float) cf.getStringWidth (t) + 9.0f, 16.0f);
            g.setColour ((cover > 0.5f ? juce::Colours::white : Theme::textFaint).withAlpha (0.18f));
            g.fillRoundedRectangle (badge, 8.0f);
            g.setColour (col.withAlpha (0.9f));
            g.setFont (cf);
            g.drawText (t, badge, juce::Justification::centred);
        }
    }

    // fondu sur les bords quand la rangée déborde (on devine qu'on peut faire défiler)
    g.addTransform (juce::AffineTransform::translation (sc, 0.0f));
    const float w = (float) getWidth(), h = (float) getHeight();
    if (contentW - sc > w + 1.0f)
    {
        g.setGradientFill (juce::ColourGradient (Theme::bg2.withAlpha (0.0f), w - 36.0f, 0.0f, Theme::bg2, w, 0.0f, false));
        g.fillRect (w - 36.0f, 0.0f, 36.0f, h);
    }
    if (sc > 1.0f)
    {
        g.setGradientFill (juce::ColourGradient (Theme::bg2, 0.0f, 0.0f, Theme::bg2.withAlpha (0.0f), 36.0f, 0.0f, false));
        g.fillRect (0.0f, 0.0f, 36.0f, h);
    }
}

void ChipBar::mouseMove (const juce::MouseEvent& e)
{
    const int h = indexAt (e.getPosition());
    if (h != hovered)
    {
        hovered = h;
        if (h >= 0) uisound::play (UiSound::hover);
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ChipBar::mouseExit (const juce::MouseEvent&) { hovered = -1; repaint(); }

void ChipBar::mouseUp (const juce::MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i < 0) return;
    uisound::play (UiSound::click, 0.8f);
    if (i != selected)
    {
        setSelected (i);
        if (onChange) onChange (i);
    }
}

void ChipBar::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (contentW <= (float) getWidth()) { juce::Component::mouseWheelMove (e, w); return; }
    const float d = (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 140.0f;
    scroll = juce::jlimit (0.0f, contentW - (float) getWidth(), scroll - d);
    repaint();
}

//==============================================================================
juce::Array<HotkeyButton*> HotkeyButton::instances;

HotkeyButton::HotkeyButton (HotkeyManager& m, juce::String a) : manager (m), action (std::move (a))
{
    instances.add (this);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    clearButton.setTooltip (T ("Supprimer le raccourci"));
    clearButton.onClick = [this]
    {
        manager.clearBinding (action);
        finishChange();
    };
    addAndMakeVisible (clearButton);
}

HotkeyButton::~HotkeyButton()
{
    if (capturing)
        manager.cancelCapture();
    instances.removeAllInstancesOf (this);
}

void HotkeyButton::setAction (const juce::String& a)
{
    if (capturing) { manager.cancelCapture(); capturing = false; stopTimer(); }
    action = a;
    resized();
    repaint();
}

void HotkeyButton::refreshAll()
{
    for (auto* b : instances)
    {
        b->resized();
        b->repaint();
    }
}

void HotkeyButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto key = manager.getBinding (action);
    const bool over = isMouseOver (false) && ! clearButton.isMouseOver();
    const float hov = anim::follow (*this, "hov", over ? 1.0f : 0.0f, 150.0f);
    const float cap = anim::follow (*this, "cap", capturing ? 1.0f : 0.0f, 200.0f);

    g.setColour (Theme::panel2.interpolatedWith (Theme::panel3, 0.7f * hov).interpolatedWith (Theme::accent.withAlpha (0.25f), cap));
    g.fillRoundedRectangle (r, 9.0f);
    if (capturing)
    {
        // contour qui « respire » pendant qu'on attend les touches
        const float pulse = 0.5f + 0.5f * (float) std::sin (anim::nowMs() * 0.008);
        Theme::drawGlow (g, r, 9.0f, Theme::accent, 0.4f + 0.5f * pulse, 7.0f);
        anim::requestFrame (*this);
    }
    g.setColour (Theme::border.brighter (0.3f * hov).interpolatedWith (Theme::accent, cap));
    g.drawRoundedRectangle (r, 9.0f, 1.0f + 0.5f * cap);

    auto textArea = getLocalBounds().reduced (12, 0).toFloat();
    if (clearButton.isVisible())
        textArea.removeFromRight ((float) clearButton.getWidth() + 4.0f);

    if (capturing)
    {
        const auto preview = manager.getCapturePreview();
        g.setColour (juce::Colours::white);
        g.setFont (Theme::font (14.0f, preview.isValid()));
        if (preview.isValid())
        {
            const float w = drawKeycaps (g, preview.displayParts(), textArea, 22.0f);
            g.setColour (Theme::text.withAlpha (0.8f));
            g.setFont (Theme::font (13.0f));
            g.drawText (T ("relâche pour valider"), textArea.withTrimmedLeft (w + 10.0f), juce::Justification::centredLeft, true);
        }
        else
            g.drawText (T ("Appuie sur une ou plusieurs touches…  (Échap = annuler)"), textArea, juce::Justification::centredLeft, true);
    }
    else if (key.isValid())
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        const juce::String prefix = T ("Raccourci");
        g.drawText (prefix, textArea, juce::Justification::centredLeft);
        drawKeycaps (g, key.displayParts(), textArea.withTrimmedLeft ((float) Theme::font (13.0f).getStringWidth (prefix) + 10.0f), 22.0f);
    }
    else
    {
        icons::draw (g, icons::get (icons::Ui::keyboard), { textArea.getX(), textArea.getCentreY() - 9.0f, 18.0f, 18.0f },
                     Theme::textDim.interpolatedWith (Theme::text, hov), 1.7f);
        g.setColour (Theme::textDim.interpolatedWith (Theme::text, hov));
        g.setFont (Theme::font (13.5f));
        g.drawText (placeholder.isNotEmpty() ? placeholder : T ("Définir un raccourci clavier"),
                    textArea.withTrimmedLeft (26.0f), juce::Justification::centredLeft, true);
    }
}

void HotkeyButton::resized()
{
    const bool hasKey = manager.getBinding (action).isValid();
    clearButton.setVisible (hasKey && ! capturing);
    clearButton.setBounds (getLocalBounds().removeFromRight (getHeight()).reduced (5));
}

void HotkeyButton::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition()))
        return;

    if (! HotkeyManager::isSupported())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, T ("Raccourcis"),
                                                T ("Les raccourcis globaux ne sont disponibles que sous Windows."));
        return;
    }

    uisound::play (UiSound::click, 0.8f);
    if (capturing) { manager.cancelCapture(); capturing = false; stopTimer(); resized(); repaint(); return; }
    startCapture();
}

void HotkeyButton::startCapture()
{
    // Un seul bouton en capture à la fois.
    for (auto* b : instances)
        if (b != this && b->capturing) { b->capturing = false; b->stopTimer(); b->resized(); b->repaint(); }

    capturing = true;
    resized();
    repaint();

    juce::Component::SafePointer<HotkeyButton> safe (this);
    manager.beginCapture ([safe] (Hotkey key, bool cleared)
    {
        if (safe == nullptr) return;
        safe->capturing = false;
        safe->stopTimer();

        if (cleared)
        {
            safe->manager.clearBinding (safe->action);
            safe->finishChange();
            return;
        }
        safe->proposeBinding (key);
    });
    startTimer (60);
}

void HotkeyButton::proposeBinding (const Hotkey& key)
{
    auto& m = manager;

    // Même combinaison déjà utilisée par d'autres actions ?
    juce::StringArray same = m.findActions (key);
    same.removeString (action);

    // Combinaisons qui se chevauchent (ex. « A » et « A + Z »)
    juce::StringArray overlaps;
    for (auto& [other, k] : m.getAll())
    {
        if (other == action) continue;
        if (k.isStrictSubsetOf (key))
            overlaps.add (T ("« ") + k.toDisplayString() + T (" » (") + m.describe (other) + T (") se déclenchera aussi au début de ce combo."));
        else if (key.isStrictSubsetOf (k))
            overlaps.add (T ("Ce raccourci se déclenchera aussi au début de « ") + k.toDisplayString() + T (" » (") + m.describe (other) + ").");
    }

    if (same.isEmpty() && overlaps.isEmpty())
    {
        m.setBinding (action, key);
        finishChange();
        return;
    }

    juce::String msg;
    if (! same.isEmpty())
    {
        msg << T ("« ") << key.toDisplayString() << T (" » est déjà associé à :") << "\n";
        for (auto& a : same) msg << T ("   •  ") << m.describe (a) << "\n";
        msg << "\n" << T ("Si tu gardes les deux, ils se déclencheront en même temps.");
    }
    if (! overlaps.isEmpty())
    {
        if (msg.isNotEmpty()) msg << "\n\n";
        msg << T ("Attention :") << "\n";
        for (auto& o : overlaps) msg << T ("   •  ") << o << "\n";
    }

    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (same.isEmpty() ? T ("Raccourcis qui se chevauchent") : T ("Raccourci déjà utilisé"))
                       .withMessage (msg)
                       .withAssociatedComponent (this);

    if (! same.isEmpty())
        options = options.withButton (T ("Garder les deux")).withButton (T ("Remplacer")).withButton (T ("Annuler"));
    else
        options = options.withButton (T ("Continuer")).withButton (T ("Annuler"));

    const bool threeButtons = ! same.isEmpty();
    juce::Component::SafePointer<HotkeyButton> safe (this);
    juce::AlertWindow::showAsync (options, [safe, key, threeButtons] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1)                         // Garder les deux / Continuer
            safe->manager.setBinding (safe->action, key);
        else if (threeButtons && result == 2)    // Remplacer
            safe->manager.replaceBinding (safe->action, key);
        else
        {
            safe->resized(); safe->repaint();
            return;                              // Annuler
        }
        safe->finishChange();
    });
}

void HotkeyButton::finishChange()
{
    uisound::play (UiSound::toggleOn, 0.8f);
    refreshAll();
    if (onChanged) onChanged();
}

void HotkeyButton::timerCallback()
{
    // Capture annulée (Échap) ou reprise par un autre bouton.
    if (! manager.isCapturing())
    {
        capturing = false;
        stopTimer();
        resized();
        repaint();
        return;
    }
    repaint();   // aperçu des touches en cours
}


//==============================================================================
float keycapsWidth (const juce::StringArray& keys, float height)
{
    const auto f = Theme::font (juce::jmin (13.0f, height * 0.56f), true);
    float w = 0;
    for (int i = 0; i < keys.size(); ++i)
    {
        w += juce::jmax (height, (float) f.getStringWidth (keys[i]) + height * 0.6f);
        if (i < keys.size() - 1) w += height * 0.55f;
    }
    return w;
}

float drawKeycaps (juce::Graphics& g, const juce::StringArray& keys, juce::Rectangle<float> area, float height,
                   juce::Justification just, float alpha)
{
    if (keys.isEmpty()) return 0;
    const float total = keycapsWidth (keys, height);
    float x = area.getX();
    if (just.testFlags (juce::Justification::right)) x = area.getRight() - total;
    else if (just.testFlags (juce::Justification::horizontallyCentred)) x = area.getCentreX() - total * 0.5f;
    const float y = area.getCentreY() - height * 0.5f;
    const auto f = Theme::font (juce::jmin (13.0f, height * 0.56f), true);

    for (int i = 0; i < keys.size(); ++i)
    {
        const float w = juce::jmax (height, (float) f.getStringWidth (keys[i]) + height * 0.6f);
        auto cap = juce::Rectangle<float> (x, y, w, height);
        // touche en relief : bord bas plus sombre
        g.setColour (juce::Colour (0xff11141a).withAlpha (alpha));
        g.fillRoundedRectangle (cap.translated (0.0f, 1.5f), 5.0f);
        g.setGradientFill (juce::ColourGradient (Theme::panel3.brighter (0.15f).withAlpha (alpha), cap.getX(), cap.getY(),
                                                 Theme::panel3.withAlpha (alpha), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 5.0f);
        g.setColour (Theme::border.brighter (0.35f).withAlpha (alpha));
        g.drawRoundedRectangle (cap.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (Theme::text.withAlpha (alpha));
        g.setFont (f);
        g.drawText (keys[i], cap.translated (0.0f, -0.5f), juce::Justification::centred, false);
        x += w;
        if (i < keys.size() - 1)
        {
            g.setColour (Theme::textFaint.withAlpha (alpha));
            g.setFont (Theme::font (height * 0.55f, true));
            g.drawText ("+", juce::Rectangle<float> (x, y, height * 0.55f, height), juce::Justification::centred);
            x += height * 0.55f;
        }
    }
    return total;
}

//==============================================================================
void LevelMeter::pushPeak (float peak)
{
    const float before = display, holdBefore = hold;
    display = std::max (peak, display * 0.82f);
    if (peak >= hold) { hold = peak; holdFrames = 30; }
    else if (--holdFrames <= 0) hold *= 0.92f;
    if (std::abs (display - before) > 0.0005f || std::abs (hold - holdBefore) > 0.0005f)
        repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.0f, 1.0f);
    const float rad = r.getHeight() * 0.5f;
    g.setColour (Theme::bg.withAlpha (0.7f));
    g.fillRoundedRectangle (r, rad);
    g.setColour (Theme::border.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);

    auto toPos = [] (float lin)
    {
        const float db = juce::Decibels::gainToDecibels (lin, -60.0f);
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    };

    const float w = r.getWidth() * toPos (display);
    if (w > 1.0f)
    {
        juce::ColourGradient grad (Theme::green, r.getX(), 0, Theme::red, r.getRight(), 0, false);
        grad.addColour (0.72, Theme::green);
        grad.addColour (0.88, Theme::orange);
        auto bar = r.withWidth (juce::jmax (w, r.getHeight()));
        Theme::drawGlow (g, bar, rad, Theme::green.interpolatedWith (Theme::orange, juce::jlimit (0.0f, 1.0f, (toPos (display) - 0.7f) * 4.0f)), 0.5f, 4.0f);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bar, rad);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.25f), r.getX(), r.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), r.getX(), r.getCentreY() + 1.0f, false));
        g.fillRoundedRectangle (bar, rad);
    }

    const float hx = r.getX() + r.getWidth() * toPos (hold);
    if (hold > 0.001f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillRoundedRectangle (juce::Rectangle<float> (hx - 1.0f, r.getY() + 1.0f, 2.0f, r.getHeight() - 2.0f), 1.0f);
    }
}

//==============================================================================
void Card::paint (juce::Graphics& g)
{
    const float appear = anim::progress (*this, "appear", 340.0f, anim::Ease::outCubic);
    const bool hi = cardHighlighted();
    const auto accent = cardAccent();
    const float hov = anim::follow (*this, "hov", hover ? 1.0f : 0.0f, 170.0f);
    const float sel = anim::follow (*this, "sel", hi ? 1.0f : 0.0f, 240.0f);
    const float prs = anim::follow (*this, "prs", pressed ? 1.0f : 0.0f, 90.0f);

    if (appear < 1.0f) g.beginTransparencyLayer (appear);

    auto r = getLocalBounds().toFloat().reduced (5.0f);
    r = r.translated (0.0f, -1.5f * hov + 10.0f * (1.0f - appear));
    r = r.withSizeKeepingCentre (r.getWidth() - 4.0f * prs, r.getHeight() - 3.0f * prs);
    const float radius = 14.0f;

    Theme::drawShadow (g, r, radius, 0.8f * hov, 5.0f);
    Theme::drawGlow (g, r, radius, accent, 0.75f * sel, 9.0f);

    auto top = Theme::panel.brighter (0.05f).interpolatedWith (Theme::panel3, 0.45f * hov);
    auto bottom = Theme::panel.interpolatedWith (Theme::panel2, 0.6f * hov);
    top = top.interpolatedWith (accent, 0.13f * sel);
    bottom = bottom.interpolatedWith (accent, 0.07f * sel);
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);

    g.setColour (Theme::border.brighter (0.35f * hov).interpolatedWith (accent, sel));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f + 0.6f * sel);

    paintContent (g, r);

    if (appear < 1.0f) g.endTransparencyLayer();
}

//==============================================================================
EffectCard::EffectCard (juce::String i, juce::String n, juce::String d, juce::Colour c)
    : id (std::move (i)), name (std::move (n)), description (std::move (d)), colour (c)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void EffectCard::setLevel (float l)
{
    const float target = selected && active ? juce::jlimit (0.0f, 1.0f, l) : 0.0f;
    if (std::abs (target - level) < 0.01f && target < 0.01f) return;
    level = target;
    phase += 0.35f;
    repaint();
}

juce::Rectangle<float> EffectCard::starArea() const
{
    auto r = getLocalBounds().toFloat().reduced (5.0f);
    return { r.getRight() - 34.0f, r.getY() + 8.0f, 26.0f, 26.0f };
}

void EffectCard::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (presetStyle && onMenu) { uisound::play (UiSound::popup); onMenu(); }
        return;
    }
    Card::mouseDown (e);
}

void EffectCard::mouseUp (const juce::MouseEvent& e)
{
    pressed = false; repaint();
    if (e.mods.isPopupMenu()) return;
    if (! getLocalBounds().contains (e.getPosition())) return;
    if (presetStyle)
    {
        if (starArea().contains (e.position) && onMenu) { uisound::play (UiSound::popup); onMenu(); return; }
        if (onClick) onClick();
        return;
    }
    if (starArea().contains (e.position) && onFavourite)
    {
        favourite = ! favourite;
        uisound::play (favourite ? UiSound::toggleOn : UiSound::toggleOff, 0.7f);
        anim::trigger (*this, "starPop");
        onFavourite();
        return;
    }
    if (onClick) onClick();
}

void EffectCard::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float sel = anim::follow (*this, "selC", selected ? 1.0f : 0.0f, 240.0f);
    auto inner = r.reduced (12.0f, 10.0f);

    // Icône de l'effet
    const float ts = juce::jmin (46.0f, inner.getHeight());
    auto tile = juce::Rectangle<float> (inner.getX(), inner.getCentreY() - ts * 0.5f, ts, ts);
    if (image.isValid())
        icons::drawImageTile (g, image, tile, colour, sel * (active ? 1.0f : 0.3f), selected && ! active);
    else
        icons::drawEffectTile (g, tileId.isNotEmpty() ? tileId : id, tile, colour, sel * (active ? 1.0f : 0.3f), selected && ! active);
    inner.removeFromLeft (ts + 12.0f);

    if (presetStyle)
    {
        // petit marque-page sur l'icône : « voix enregistrée »
        auto b = juce::Rectangle<float> (tile.getRight() - 13.0f, tile.getBottom() - 13.0f, 17.0f, 17.0f);
        g.setColour (Theme::panel.withAlpha (0.95f));
        g.fillEllipse (b);
        g.setColour (colour.brighter (0.4f));
        g.drawEllipse (b.reduced (0.5f), 1.0f);
        icons::draw (g, icons::get (icons::Ui::save), b.reduced (3.0f), colour.brighter (0.7f), 2.4f);
    }

    // Étoile (favori) : visible au survol ou si l'effet est en favori. Voix enregistrée : bouton ⋯
    const float starVis = anim::follow (*this, "starVis", hover || favourite ? 1.0f : 0.0f, 160.0f);
    auto star = starArea();
    if (presetStyle)
    {
        const bool overMenu = hover && star.contains (getMouseXYRelative().toFloat());
        if (overMenu)
        {
            g.setColour (Theme::panel3.withAlpha (0.9f));
            g.fillRoundedRectangle (star, 7.0f);
        }
        icons::draw (g, icons::get (icons::Ui::more), star.withSizeKeepingCentre (18.0f, 18.0f),
                     (overMenu ? Theme::text : Theme::textDim).withAlpha (0.35f + 0.65f * starVis), 2.6f);
    }
    else if (starVis > 0.01f)
    {
        const bool overStar = hover && star.contains (getMouseXYRelative().toFloat());
        const float pop = anim::progress (*this, "starPop", 380.0f, anim::Ease::outBack);
        const float s = 16.0f * (0.75f + 0.25f * pop) + (overStar ? 2.0f : 0.0f);
        auto sr = star.withSizeKeepingCentre (s, s);
        if (favourite) icons::fill (g, icons::get (icons::Ui::starFilled), sr, Theme::orange.withAlpha (starVis));
        else           icons::draw (g, icons::get (icons::Ui::star), sr, (overStar ? Theme::orange : Theme::textDim).withAlpha (starVis), 1.8f);
    }
    inner.removeFromRight (28.0f);

    // Nom + badge d'état
    auto nameRow = inner.removeFromTop (inner.getHeight() * 0.5f + 2.0f);
    const auto nf = Theme::font (15.5f, true);
    g.setColour (Theme::text);
    g.setFont (nf);
    const float nw = juce::jmin ((float) nf.getStringWidth (name), nameRow.getWidth());
    g.drawText (name, nameRow.withWidth (nw + 2.0f), juce::Justification::bottomLeft, true);

    float bx = nameRow.getX() + nw + 8.0f;
    if (selected || combined)
    {
        const bool on = active;
        const auto text = selected ? (on ? T ("ACTIF") : T ("COUPÉ")) : T ("+ COMBINÉ");
        const auto bf = Theme::font (10.5f, true);
        const float bw = (float) bf.getStringWidth (text) + (selected && on ? 30.0f : 14.0f);
        auto badge = juce::Rectangle<float> (bx, nameRow.getBottom() - 18.0f, bw, 17.0f);
        if (badge.getRight() <= nameRow.getRight() + 26.0f)
        {
            g.setColour (on ? colour.withAlpha (0.22f) : Theme::panel3);
            g.fillRoundedRectangle (badge, 8.5f);
            g.setColour (on ? colour.brighter (0.5f) : Theme::textDim);
            g.setFont (bf);
            if (selected && on)
            {
                // petites barres qui dansent avec ta voix
                for (int b = 0; b < 3; ++b)
                {
                    const float wob = 0.35f + 0.65f * (0.5f + 0.5f * std::sin (phase * (1.3f + 0.4f * (float) b) + (float) b * 1.7f));
                    const float h = 3.0f + 8.0f * juce::jlimit (0.0f, 1.0f, level * 2.2f) * wob;
                    g.fillRoundedRectangle (badge.getX() + 7.0f + (float) b * 4.0f, badge.getCentreY() + 5.0f - h, 2.6f, h, 1.2f);
                }
                g.drawText (text, badge.withTrimmedLeft (20.0f), juce::Justification::centredLeft);
            }
            else
                g.drawText (text, badge, juce::Justification::centred);
        }
    }

    // Description (2 lignes) + raccourci en bas à droite
    auto descRow = inner.withTrimmedTop (2.0f);
    float keysW = 0;
    if (! hotkey.isEmpty())
    {
        keysW = juce::jmin (descRow.getWidth() * 0.5f, keycapsWidth (hotkey, 18.0f));
        drawKeycaps (g, hotkey, descRow.withTrimmedTop (descRow.getHeight() - 20.0f).translated (28.0f, 0.0f), 18.0f,
                     juce::Justification::right, 0.95f);
    }
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.5f));
    g.drawFittedText (description, descRow.withTrimmedRight (keysW > 0 ? keysW - 20.0f : 0.0f).toNearestInt(),
                      juce::Justification::topLeft, 2, 1.0f);
}

//==============================================================================
SoundTile::SoundTile (juce::String k, juce::String n) : key (std::move (k)), name (std::move (n))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SoundTile::setState (float p, bool l, const juce::StringArray& h)
{
    if (std::abs (p - progress) > 0.002f || l != loop || h != hotkey)
    {
        progress = p; loop = l; hotkey = h;
        repaint();
    }
}

void SoundTile::paintContent (juce::Graphics& g, juce::Rectangle<float> r)
{
    const bool playing = progress >= 0.0f;
    const float play = anim::follow (*this, "play", playing ? 1.0f : 0.0f, 220.0f);
    auto inner = r.reduced (12.0f, 10.0f);

    // Bouton lecture / stop avec anneau de progression
    auto head = inner.removeFromTop (30.0f);
    auto circle = head.removeFromLeft (30.0f);
    if (playing)
    {
        const float pulse = 0.5f + 0.5f * (float) std::sin (anim::nowMs() * 0.006);
        Theme::drawGlow (g, circle, 15.0f, accentColour, 0.5f + 0.4f * pulse, 6.0f);
        anim::requestFrame (*this);
    }
    g.setColour (Theme::panel3.interpolatedWith (accentColour, play));
    g.fillEllipse (circle);
    if (playing)
    {
        juce::Path ring;
        ring.addCentredArc (circle.getCentreX(), circle.getCentreY(), 17.5f, 17.5f, 0.0f, 0.0f,
                            juce::MathConstants<float>::twoPi * juce::jlimit (0.0f, 1.0f, progress), true);
        g.setColour (accentColour.brighter (0.5f));
        g.strokePath (ring, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    icons::fill (g, icons::get (playing ? icons::Ui::stop : icons::Ui::play), circle.reduced (8.5f).translated (playing ? 0.0f : 0.8f, 0.0f),
                 juce::Colours::white);

    if (loop)
        icons::draw (g, icons::get (icons::Ui::loop), head.removeFromRight (20.0f).withSizeKeepingCentre (18.0f, 18.0f),
                     accentColour.brighter (0.5f), 1.9f);

    inner.removeFromTop (6.0f);

    // Mini forme d'onde en bas (la partie déjà jouée en couleur)
    auto waveRow = inner.removeFromBottom (18.0f);
    if (! wave.empty())
    {
        const int n = (int) wave.size();
        const float bw = waveRow.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float h = juce::jmax (2.0f, waveRow.getHeight() * wave[(size_t) i]);
            const bool done = playing && (float) i / (float) n <= progress;
            g.setColour (done ? accentColour.brighter (0.3f) : Theme::textFaint.withAlpha (selected ? 0.8f : 0.55f));
            g.fillRoundedRectangle (waveRow.getX() + (float) i * bw + bw * 0.2f, waveRow.getCentreY() - h * 0.5f,
                                    juce::jmax (1.0f, bw * 0.6f), h, 1.0f);
        }
    }

    if (! hotkey.isEmpty())
    {
        auto kr = inner.removeFromBottom (20.0f);
        drawKeycaps (g, hotkey, kr, 18.0f, juce::Justification::left, 0.9f);
    }
    if (subtitle.isNotEmpty())
    {
        auto sub = inner.removeFromBottom (16.0f);
        g.setColour (accentColour.brighter (0.45f).withAlpha (0.85f));
        g.setFont (Theme::font (11.5f));
        g.drawText (subtitle, sub, juce::Justification::centredLeft, true);
    }
    g.setColour (Theme::text);
    g.setFont (Theme::font (14.5f, true));
    g.drawFittedText (name, inner.toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
}

//==============================================================================
juce::Colour colourForName (const juce::String& s)
{
    if (s.isEmpty()) return Theme::accent;
    const auto h = (juce::uint32) s.hashCode();
    static const juce::uint32 palette[] = { 0xff7c5cff, 0xff3db4ff, 0xff2fd27a, 0xffffb547, 0xffff5c8a, 0xffb36bff, 0xff27c4c4, 0xffff7a45 };
    return juce::Colour (palette[h % 8]);
}

void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, const juce::String& subtitle)
{
    g.setColour (Theme::text);
    g.setFont (Theme::font (18.0f, true));
    g.drawText (title, area.removeFromTop (24), juce::Justification::centredLeft);
    if (subtitle.isNotEmpty())
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText (subtitle, area.removeFromTop (18), juce::Justification::centredLeft);
    }
}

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
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f, r.id == current));
        g.drawText (r.text, 30, 0, w - 36, h, juce::Justification::centredLeft, true);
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
ActionButton::ActionButton (icons::Ui i, juce::String t, juce::Colour c, bool p)
    : juce::Button (t), icon (i), text (std::move (t)), colour (c), primary (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
}

int ActionButton::getIdealWidth (int height) const
{
    const float is = juce::jmin (18.0f, (float) height * 0.48f);
    if (text.isEmpty()) return height;
    return (int) std::ceil (12.0f + is + 8.0f + (float) Theme::font (13.5f, true).getStringWidth (text) + 14.0f);
}

void ActionButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const bool en = isEnabled();
    const float hov = anim::follow (*this, "hov", over && en ? 1.0f : 0.0f, 150.0f);
    const float dn  = anim::follow (*this, "dn", down ? 1.0f : 0.0f, 90.0f);
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    r = r.withSizeKeepingCentre (r.getWidth() - 3.0f * dn, r.getHeight() - 2.0f * dn);
    const float radius = 9.0f;
    juce::Graphics::ScopedSaveState ss (g);
    if (! en) g.setOpacity (0.45f);

    if (primary)
    {
        Theme::drawGlow (g, r, radius, colour, 0.35f * hov, 7.0f);
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.24f + 0.10f * hov), r.getX(), r.getY(),
                                                 colour.withAlpha (0.12f + 0.08f * hov), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (colour.withAlpha (0.6f + 0.4f * hov));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.1f);
    }
    else
    {
        g.setColour (Theme::panel2.interpolatedWith (Theme::panel3, hov));
        g.fillRoundedRectangle (r, radius);
        g.setColour (Theme::border.brighter (0.3f * hov));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    const float is = juce::jmin (18.0f, r.getHeight() * 0.48f);
    const auto ic = primary ? colour.brighter (0.7f) : Theme::textDim.interpolatedWith (Theme::text, hov);
    auto iconArea = text.isEmpty() ? r.withSizeKeepingCentre (is, is)
                                   : juce::Rectangle<float> (r.getX() + 11.0f, r.getCentreY() - is * 0.5f, is, is);
    icons::draw (g, icons::get (icon), iconArea, ic, 2.0f);
    if (text.isNotEmpty())
    {
        g.setColour (primary ? Theme::text : Theme::textDim.interpolatedWith (Theme::text, 0.5f + 0.5f * hov));
        g.setFont (Theme::font (13.5f, true));
        g.drawText (text, r.withTrimmedLeft (is + 19.0f).withTrimmedRight (8.0f), juce::Justification::centredLeft, true);
    }
}

//==============================================================================
NamePrompt::NamePrompt (juce::String t, juce::String initial, juce::String okText, std::function<void (juce::String)> cb)
    : title (std::move (t)), onOk (std::move (cb)),
      okButton (icons::Ui::check, okText, Theme::accent, true),
      cancelButton (icons::Ui::close, T ("Annuler"))
{
    editor.setFont (Theme::font (15.5f));
    editor.setIndents (10, 8);
    editor.setInputRestrictions (40);
    editor.setText (initial, false);
    editor.setSelectAllWhenFocused (true);
    editor.onReturnKey = [this] { confirm(); };
    editor.onEscapeKey = [this] { close(); };
    editor.onTextChange = [this] { okButton.setEnabled (editor.getText().trim().isNotEmpty()); };
    addAndMakeVisible (editor);

    okButton.onClick = [this] { confirm(); };
    cancelButton.onClick = [this] { close(); };
    addAndMakeVisible (okButton);
    addAndMakeVisible (cancelButton);
    okButton.setEnabled (initial.trim().isNotEmpty());
    setSize (360, 150);
}

void NamePrompt::show (juce::Component& near, juce::String title, juce::String initial, juce::String okText,
                       std::function<void (juce::String)> onOk)
{
    uisound::play (UiSound::popup);
    auto p = std::make_unique<NamePrompt> (std::move (title), std::move (initial), std::move (okText), std::move (onOk));
    juce::CallOutBox::launchAsynchronously (std::move (p), near.getScreenBounds(), nullptr);
}

void NamePrompt::visibilityChanged()
{
    if (! isVisible()) return;
    juce::Component::SafePointer<juce::TextEditor> ed (&editor);
    juce::MessageManager::callAsync ([ed]
    {
        if (ed != nullptr && ed->isShowing())
        {
            ed->grabKeyboardFocus();
            ed->selectAll();
        }
    });
}

void NamePrompt::confirm()
{
    const auto name = editor.getText().trim();
    if (name.isEmpty()) { uisound::play (UiSound::error); return; }
    auto cb = onOk;
    close();
    if (cb) cb (name);
}

void NamePrompt::close()
{
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
}

void NamePrompt::paint (juce::Graphics& g)
{
    g.setColour (Theme::text);
    g.setFont (Theme::font (16.5f, true));
    g.drawText (title, getLocalBounds().removeFromTop (30), juce::Justification::centredLeft, true);
}

void NamePrompt::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (36);
    editor.setBounds (r.removeFromTop (40));
    r.removeFromTop (14);
    auto row = r.removeFromTop (38);
    okButton.setBounds (row.removeFromRight (juce::jmax (130, okButton.getIdealWidth (38))));
    row.removeFromRight (8);
    cancelButton.setBounds (row.removeFromRight (cancelButton.getIdealWidth (38)));
}

//==============================================================================
Toast::Toast()
{
    setInterceptsMouseClicks (true, true);
    actionButton.onClick = [this]
    {
        auto a = action;
        hide();
        if (a) a();
    };
    addChildComponent (actionButton);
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
    actionButton.setIcon (actionText == T ("Annuler") ? icons::Ui::reset : icons::Ui::check);
    actionButton.setVisible (actionText.isNotEmpty() && action != nullptr);
    hideAt = juce::Time::getMillisecondCounterHiRes() + durationMs;
    if (onLayoutNeeded) onLayoutNeeded();
    if (! isVisible())
    {
        setVisible (true);
        anim::fadeIn (*this, 200.0f, 10.0f);
    }
    toFront (false);
    resized();
    repaint();
    startTimerHz (5);
}

void Toast::hide()
{
    stopTimer();
    action = nullptr;
    setVisible (false);
}

int Toast::getIdealWidth() const
{
    int w = 24 + Theme::font (14.0f).getStringWidth (message) + 16 + 30;
    if (actionButton.isVisible()) w += actionButton.getIdealWidth (32) + 10;
    return w;
}

void Toast::timerCallback()
{
    if (juce::Time::getMillisecondCounterHiRes() >= hideAt && ! isMouseOver (true))
        hide();
}

void Toast::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    Theme::drawShadow (g, r, 12.0f, 1.0f, 5.0f);
    g.setColour (Theme::panel3);
    g.fillRoundedRectangle (r, 12.0f);
    const auto c = warning ? Theme::orange : Theme::accent;
    g.setColour (c.withAlpha (0.55f));
    g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    g.setColour (warning ? Theme::orange.brighter (0.3f) : Theme::text);
    g.setFont (Theme::font (14.0f));
    auto text = r.withTrimmedLeft (16.0f).withTrimmedRight (36.0f + (actionButton.isVisible() ? (float) actionButton.getWidth() + 10.0f : 0.0f));
    g.drawFittedText (message, text.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
}

void Toast::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    closeButton.setBounds (r.removeFromRight (26).withSizeKeepingCentre (26, 26));
    r.removeFromRight (6);
    if (actionButton.isVisible())
        actionButton.setBounds (r.removeFromRight (actionButton.getIdealWidth (32)).withSizeKeepingCentre (actionButton.getIdealWidth (32), 32));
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
