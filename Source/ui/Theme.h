#pragma once

#include "../JuceIncludes.h"
#include "Anim.h"

/** Texte UTF-8 (accents) -> juce::String. */
inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace Theme
{
const juce::Colour bg        { 0xff0b0d12 };
const juce::Colour bg2       { 0xff10131a };
const juce::Colour panel     { 0xff151820 };
const juce::Colour panel2    { 0xff1c2029 };
const juce::Colour panel3    { 0xff262b36 };
const juce::Colour border    { 0xff2a303c };
const juce::Colour text      { 0xffeceef4 };
const juce::Colour textDim   { 0xff8d94a6 };
const juce::Colour textFaint { 0xff5d6477 };
const juce::Colour accent    { 0xff7c5cff };
const juce::Colour accent2   { 0xff3db4ff };
const juce::Colour green     { 0xff2fd27a };
const juce::Colour orange    { 0xffffb547 };
const juce::Colour red       { 0xffff5c6c };

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (size, bold ? juce::Font::bold : juce::Font::plain);
}

/** Lueur douce autour d'un rectangle arrondi (quelques couches transparentes, pas d'image). */
inline void drawGlow (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour c, float amount, float spread = 10.0f)
{
    if (amount <= 0.001f) return;
    const int layers = 4;
    for (int i = layers; i >= 1; --i)
    {
        const float e = spread * (float) i / (float) layers;
        g.setColour (c.withAlpha (0.07f * amount * (float) (layers + 1 - i) / (float) layers));
        g.fillRoundedRectangle (r.expanded (e), radius + e);
    }
}

/** Ombre portée douce sous un élément « soulevé ». */
inline void drawShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float amount, float dy = 4.0f)
{
    if (amount <= 0.001f) return;
    for (int i = 3; i >= 1; --i)
    {
        const float e = (float) i * 2.5f;
        g.setColour (juce::Colours::black.withAlpha (0.12f * amount));
        g.fillRoundedRectangle (r.translated (0.0f, dy * amount).expanded (e), radius + e);
    }
}

/** Panneau : léger dégradé vertical, bordure fine, reflet en haut. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius = 14.0f,
                       juce::Colour tint = juce::Colours::transparentBlack, float tintAmount = 0.0f)
{
    auto top = panel.brighter (0.04f), bottom = panel.darker (0.08f);
    if (tintAmount > 0.0f) { top = top.interpolatedWith (tint, tintAmount); bottom = bottom.interpolatedWith (tint, tintAmount * 0.4f); }
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    g.setColour (border);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    // reflet : fine ligne claire le long du bord haut
    juce::Path hl;
    hl.startNewSubPath (r.getX() + radius, r.getY() + 1.0f);
    hl.lineTo (r.getRight() - radius, r.getY() + 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.strokePath (hl, juce::PathStrokeType (1.0f));
}
} // namespace Theme

//==============================================================================
class VoixLabLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoixLabLookAndFeel()
    {
       #if JUCE_WINDOWS
        setDefaultSansSerifTypefaceName ("Segoe UI");
       #endif

        setColour (juce::ResizableWindow::backgroundColourId, Theme::bg);
        setColour (juce::Label::textColourId, Theme::text);
        setColour (juce::TextButton::buttonColourId, Theme::panel2);
        setColour (juce::TextButton::buttonOnColourId, Theme::accent);
        setColour (juce::TextButton::textColourOffId, Theme::text);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::ComboBox::backgroundColourId, Theme::panel2);
        setColour (juce::ComboBox::outlineColourId, Theme::border);
        setColour (juce::ComboBox::textColourId, Theme::text);
        setColour (juce::ComboBox::arrowColourId, Theme::textDim);
        setColour (juce::PopupMenu::backgroundColourId, Theme::panel2);
        setColour (juce::PopupMenu::textColourId, Theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Theme::accent.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::ScrollBar::thumbColourId, Theme::textFaint);
        setColour (juce::Slider::thumbColourId, juce::Colours::white);
        setColour (juce::Slider::trackColourId, Theme::accent);
        setColour (juce::Slider::backgroundColourId, Theme::panel3);
        setColour (juce::AlertWindow::backgroundColourId, Theme::panel);
        setColour (juce::AlertWindow::textColourId, Theme::text);
        setColour (juce::AlertWindow::outlineColourId, Theme::border);
        setColour (juce::TooltipWindow::backgroundColourId, Theme::panel3);
        setColour (juce::TooltipWindow::textColourId, Theme::text);
        setColour (juce::TooltipWindow::outlineColourId, Theme::border);
        setColour (juce::TextEditor::backgroundColourId, Theme::panel2);
        setColour (juce::TextEditor::outlineColourId, Theme::border);
        setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
        setColour (juce::TextEditor::textColourId, Theme::text);
        setColour (juce::TextEditor::highlightColourId, Theme::accent.withAlpha (0.4f));
        setColour (juce::CaretComponent::caretColourId, Theme::accent.brighter (0.4f));
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    }

    //------------------------------------------------------------------ curseurs
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float, float, const juce::Slider::SliderStyle,
                           juce::Slider& slider) override
    {
        const bool active = slider.isMouseOverOrDragging() && slider.isEnabled();
        const float hov  = anim::follow (slider, "lfHover", active ? 1.0f : 0.0f, 140.0f);
        const float drag = anim::follow (slider, "lfDrag", slider.isMouseButtonDown() ? 1.0f : 0.0f, 120.0f);

        const float trackH = 6.0f;
        const float cy = (float) y + (float) height * 0.5f;
        const juce::Rectangle<float> track ((float) x, cy - trackH * 0.5f, (float) width, trackH);

        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle (track, trackH * 0.5f);

        // crans (curseurs « par paliers » : hauteur en demi-tons, etc.)
        const double interval = slider.getInterval();
        if (interval > 0.0)
        {
            const int steps = (int) std::round ((slider.getMaximum() - slider.getMinimum()) / interval);
            if (steps >= 2 && steps <= 30)
            {
                g.setColour (Theme::textFaint.withAlpha (0.55f));
                for (int i = 0; i <= steps; ++i)
                {
                    const float px = (float) x + (float) width * (float) i / (float) steps;
                    g.fillEllipse (px - 1.2f, cy - 1.2f, 2.4f, 2.4f);
                }
            }
        }

        const auto accent = slider.findColour (juce::Slider::trackColourId);
        auto filled = track.withRight (sliderPos);
        if (filled.getWidth() > 0.5f)
        {
            g.setGradientFill (juce::ColourGradient (accent.darker (0.35f), filled.getX(), cy,
                                                     accent.brighter (0.25f), filled.getRight(), cy, false));
            g.fillRoundedRectangle (filled, trackH * 0.5f);
            Theme::drawGlow (g, filled, trackH * 0.5f, accent, 0.35f + 0.5f * hov, 5.0f);
        }

        const float r = 7.5f + 2.0f * hov + 1.0f * drag;
        g.setColour (accent.withAlpha (0.18f + 0.22f * hov));
        g.fillEllipse (sliderPos - r - 4.0f * (0.5f + hov), cy - r - 4.0f * (0.5f + hov),
                       (r + 4.0f * (0.5f + hov)) * 2, (r + 4.0f * (0.5f + hov)) * 2);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (sliderPos - r, cy - r + 1.5f, r * 2, r * 2);
        g.setColour (juce::Colours::white);
        g.fillEllipse (sliderPos - r, cy - r, r * 2, r * 2);
        g.setColour (accent);
        g.drawEllipse (sliderPos - r + 1.0f, cy - r + 1.0f, r * 2 - 2.0f, r * 2 - 2.0f, 2.0f);
    }

    int getSliderThumbRadius (juce::Slider&) override { return 10; }

    //------------------------------------------------------------------ boutons
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bgColour,
                               bool isOver, bool isDown) override
    {
        const float hov = anim::follow (b, "lfHover", isOver && b.isEnabled() ? 1.0f : 0.0f, 150.0f);
        const float on  = anim::follow (b, "lfOn", b.getToggleState() ? 1.0f : 0.0f, 200.0f);
        const float down = anim::follow (b, "lfDown", isDown ? 1.0f : 0.0f, 80.0f);

        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        r = r.withSizeKeepingCentre (r.getWidth() - 3.0f * down, r.getHeight() - 2.0f * down);
        const float radius = juce::jmin (10.0f, r.getHeight() * 0.5f);
        const auto onC = b.findColour (juce::TextButton::buttonOnColourId);

        auto base = bgColour.interpolatedWith (Theme::panel3, 0.6f * hov);
        if (! b.isEnabled()) base = base.withMultipliedAlpha (0.4f);

        if (on > 0.01f)
            Theme::drawGlow (g, r, radius, onC, on * (0.6f + 0.4f * hov), 9.0f);

        g.setColour (base);
        g.fillRoundedRectangle (r, radius);
        if (on > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (onC.brighter (0.15f).withAlpha (on), r.getX(), r.getY(),
                                                     onC.darker (0.2f).withAlpha (on), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, radius);
        }
        // reflet
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f + 0.04f * hov), r.getX(), r.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (Theme::border.brighter (0.25f * hov).withAlpha (0.9f * (1.0f - on)));
        g.drawRoundedRectangle (r, radius, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override
    {
        return Theme::font (juce::jmin (14.5f, (float) h * 0.45f), true);
    }

    //------------------------------------------------------------------ listes déroulantes
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const float hov = anim::follow (box, "lfHover", box.isMouseOver (true) && box.isEnabled() ? 1.0f : 0.0f, 150.0f);
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId).interpolatedWith (Theme::panel3, 0.5f * hov));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (box.hasKeyboardFocus (true) ? Theme::accent : Theme::border.brighter (0.3f * hov));
        g.drawRoundedRectangle (r, 9.0f, 1.0f);

        juce::Path arrow;
        const float ax = (float) w - 20.0f, ay = (float) h * 0.5f + 1.5f * hov - 0.5f;
        arrow.startNewSubPath (ax - 4, ay - 2);
        arrow.lineTo (ax, ay + 2);
        arrow.lineTo (ax + 4, ay - 2);
        g.setColour (Theme::textDim.interpolatedWith (Theme::text, hov));
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 36, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override   { return Theme::font (14.5f); }
    juce::Font getPopupMenuFont() override                  { return Theme::font (14.5f); }
    juce::Font getLabelFont (juce::Label& l) override       { return l.getFont(); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (Theme::panel2);
        g.setColour (Theme::border);
        g.drawRect (0, 0, w, h);
    }

    //------------------------------------------------------------------ champs de texte
    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
    {
        g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 9.0f);
    }

    void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
    {
        const float f = anim::follow (ed, "lfFocus", ed.hasKeyboardFocus (true) ? 1.0f : 0.0f, 160.0f);
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (Theme::border.interpolatedWith (Theme::accent, f));
        g.drawRoundedRectangle (r, 9.0f, 1.0f + 0.5f * f);
    }

    //------------------------------------------------------------------ bulles, fenêtres surgissantes
    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const auto f = Theme::font (13.5f);
        const int w = juce::jmin (360, f.getStringWidth (tip) + 24);
        juce::AttributedString as; as.append (tip, f); as.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout tl; tl.createLayout (as, (float) w - 20.0f);
        const int h = (int) tl.getHeight() + 14;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 18, w, h)
                   .constrainedWithin (parent);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        g.setColour (Theme::panel3);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (Theme::border.brighter (0.2f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        juce::AttributedString as; as.append (text, Theme::font (13.5f), Theme::text); as.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout tl; tl.createLayout (as, (float) w - 20.0f);
        tl.draw (g, r.reduced (10.0f, 7.0f));
    }

    void drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g, const juce::Path& path, juce::Image&) override
    {
        Theme::drawShadow (g, path.getBounds(), 12.0f, 1.0f, 6.0f);
        g.setColour (Theme::panel2);
        g.fillPath (path);
        g.setColour (Theme::border.brighter (0.2f));
        g.strokePath (path, juce::PathStrokeType (1.0f));
        juce::ignoreUnused (box);
    }
    int getCallOutBoxBorderSize (const juce::CallOutBox&) override { return 22; }
    float getCallOutBoxCornerSize (const juce::CallOutBox&) override { return 12.0f; }

    //------------------------------------------------------------------ barres de défilement
    void drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int w, int h,
                        bool vertical, int thumbPos, int thumbSize, bool over, bool down) override
    {
        const float hov = anim::follow (bar, "lfHover", over || down ? 1.0f : 0.0f, 150.0f);
        const auto track = vertical
            ? juce::Rectangle<float> ((float) x + (float) w * 0.3f, (float) y, (float) w * 0.4f, (float) h)
            : juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.3f, (float) w, (float) h * 0.4f);
        g.setColour (Theme::panel3.withAlpha (0.5f));
        g.fillRoundedRectangle (track, 3.0f);

        if (thumbSize <= 0) return;
        const float tw = 0.45f + 0.25f * hov;
        const auto thumb = vertical
            ? juce::Rectangle<float> ((float) x + (float) w * (0.5f - tw * 0.5f), (float) thumbPos, (float) w * tw, (float) thumbSize)
            : juce::Rectangle<float> ((float) thumbPos, (float) y + (float) h * (0.5f - tw * 0.5f), (float) thumbSize, (float) h * tw);
        const auto c = bar.findColour (juce::ScrollBar::thumbColourId);
        g.setColour (c.interpolatedWith (Theme::text, 0.35f * hov));
        g.fillRoundedRectangle (thumb, 3.0f);
    }

    int getDefaultScrollbarWidth() override { return 10; }
};
