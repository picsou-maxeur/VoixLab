#pragma once

#include "../JuceIncludes.h"
#include "Anim.h"
#include "VoixLabGlyphs.h"

/** Texte UTF-8 (accents) -> juce::String. */
inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace Theme
{
//--- Fonds et traits
const juce::Colour bg        { 0xff0b0d12 };     // fond de la fenêtre et des champs
const juce::Colour nav       { 0xff10131a };     // barre d'onglets
const juce::Colour top       { 0xff11141d };     // bandeau et pied de fenêtre
const juce::Colour panel     { 0xff151820 };
const juce::Colour panel2    { 0xff1c2029 };     // cartes et boutons
const juce::Colour panel3    { 0xff262b36 };     // touches, pastilles
const juce::Colour border    { 0xff2a303c };
const juce::Colour line      { 0xff353c4b };     // bord d'un élément qu'on peut manipuler
const juce::Colour divider   { 0xff20242e };
//--- Textes
const juce::Colour text      { 0xffeceef4 };
const juce::Colour sub       { 0xffadb5c8 };     // secondaire
const juce::Colour dim       { 0xff949eb5 };     // aide
const juce::Colour disabled  { 0xff191d25 };
const juce::Colour disabledText { 0xff838ea4 };
//--- États : ces couleurs ne changent jamais, quelle que soit la couleur d'accent
struct State { juce::Colour fill, edge, text; };
const State on   { juce::Colour (0xff132e29), juce::Colour (0xff23674c), juce::Colour (0xff67edb0) };   // micro ouvert
const State off  { juce::Colour (0xff3a1d29), juce::Colour (0xff813344), juce::Colour (0xffff8796) };   // coupé, silence
const State hot  { juce::Colour (0xff392d1c), juce::Colour (0xff6b5124), juce::Colour (0xffffd18a) };   // lecture à arrêter, attention
const State own  { juce::Colour (0xff16302f), juce::Colour (0xff2a6a60), juce::Colour (0xff54e4c6) };   // écoute privée
const juce::Colour green     { 0xff2fd27a };
const juce::Colour orange    { 0xffffb547 };
const juce::Colour red       { 0xffff5c6c };
const juce::Colour rose      { 0xffff8796 };
const juce::Colour blue      { 0xff3db4ff };
const juce::Colour cyan      { 0xff66cbff };     // information
const juce::Colour aqua      { 0xff54e4c6 };     // casque, privé

//--- Couleur d'accent (Réglages > Apparence) et ses variantes
inline juce::Colour accent       { 0xff7c5cff };     // pistes, sélection, interrupteurs
inline juce::Colour accentText   { 0xffb5a7ff };
inline juce::Colour primary      { 0xff6948e7 };     // bouton principal
inline juce::Colour primaryEdge  { 0xff8e76fb };
inline juce::Colour primaryText  { 0xffffffff };
inline juce::Colour selected     { 0xff292345 };     // ligne ou bouton choisi
inline juce::Colour selectedEdge { 0xff53438b };
inline juce::Colour segment      { 0xff322a55 };     // choix dans un sélecteur
inline juce::Colour segmentEdge  { 0xff4e407f };
inline juce::Colour segmentText  { 0xffd6cdff };
inline juce::Colour focus        { 0xffcabfff };     // contour au clavier
constexpr juce::uint32 kDefaultAccent = 0xff7c5cff;
/** Change la couleur d'accent ; les variantes sont calculées pour rester lisibles (contraste d'au moins 4,5 pour 1). */
void setAccent (juce::Colour);
float contrast (juce::Colour a, juce::Colour b);

/** Taille des cartes d'effets et de sons (Réglages > Apparence) : petites, ou grandes. */
inline bool bigCards = false;

// anciens noms, encore utilisés par quelques fenêtres
const juce::Colour bg2       = nav;
const juce::Colour textDim   = sub;
const juce::Colour textFaint = dim;
const juce::Colour accent2   = blue;

//--- Texte. px = corps (comme dans les maquettes), weight = 400, 500, 600 ou 700
juce::Font type (float px, int weight = 400);
/** Petites capitales espacées (« VOIX ACTIVE »). */
juce::Font caps (float px = 11.0f);
/** Ancienne écriture : `size` = hauteur de ligne JUCE. */
inline juce::Font font (float size, bool bold = false) { return type (size * 0.86f, bold ? 600 : 400); }

/** Texte coupé sous la souris. FullTextTip pose cette sonde un instant et fait redessiner à blanc ce qui est dessous : les
    trois fonctions de texte ci-dessous y notent ce qui n'a pas tenu, au lieu de dessiner. */
struct CutText { juce::Point<float> at; juce::String text; };
inline CutText* cutText = nullptr;

inline float widthOf (const juce::Font& f, const juce::String& s) { return f.getStringWidthFloat (s); }
/** La même police, ou un peu plus petite et resserrée si le texte dépasse de peu. Au-delà, elle ne change pas. */
juce::Font fitted (const juce::Font&, const juce::String&, float width);
/** Une ligne. Ce qui ne tient vraiment pas finit par « … », et la bulle d'aide le montre en entier (FullTextTip). */
void label (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, juce::Colour,
            juce::Justification = juce::Justification::centredLeft);
/** Quelques lignes ; ce qui dépasse finit par « … ». squeeze : jusqu'où les lettres peuvent se resserrer (1 = pas du tout). */
void paragraph (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, juce::Colour,
                juce::Justification = juce::Justification::centredLeft, int lines = 2, float squeeze = 1.0f);
/** Nom d'une carte : sur une ligne, sinon sur deux, un peu plus petit. Coupé aux espaces et aux tirets, sinon dans le mot. */
void title (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float px, juce::Colour);

//--- Pictogrammes (VoixLabGlyphs.h), dessinés dans `box`
void glyph (juce::Graphics&, voixlab_art::Id, juce::Rectangle<float> box, juce::Colour, bool filled = false);

/** Panneau plat : fond uni, bord d'un pixel à l'intérieur. */
inline void card (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour fill, juce::Colour edge, float width = 1.0f)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (width * 0.5f), radius - width * 0.5f, width);
}
inline void rule (juce::Graphics& g, float x1, float x2, float y) { g.setColour (divider); g.fillRect (x1, y, x2 - x1, 1.0f); }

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
        setDefaultSansSerifTypefaceName ("Segoe UI");
        refreshColours();
    }

    /** À rappeler quand la couleur d'accent change. */
    void refreshColours()
    {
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
        setColour (juce::PopupMenu::backgroundColourId, Theme::panel);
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
        setColour (juce::TextEditor::backgroundColourId, Theme::bg);
        setColour (juce::TextEditor::outlineColourId, Theme::border);
        setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent);
        setColour (juce::TextEditor::textColourId, Theme::text);
        setColour (juce::TextEditor::highlightColourId, Theme::accent.withAlpha (0.4f));
        setColour (juce::CaretComponent::caretColourId, Theme::accent.brighter (0.4f));
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    }

    //------------------------------------------------------------------ curseurs
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float, float,
                           juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const bool en = slider.isEnabled();
        const float hov = anim::follow (slider, "lfHover", en && slider.isMouseOverOrDragging() ? 1.0f : 0.0f, 90.0f);
        const float cy = (float) y + (float) height * 0.5f;
        const float x0 = (float) x, x1 = (float) (x + width);
        const auto accent = en ? slider.findColour (juce::Slider::trackColourId) : Theme::disabledText.withAlpha (0.5f);

        g.setColour (juce::Colour (0xff363b4d));
        g.fillRoundedRectangle (x0, cy - 2.5f, x1 - x0, 5.0f, 2.5f);
        // la partie remplie part du bord, ou d'un point donné pour un réglage « plus ou moins »
        const float origin = x0 + (x1 - x0) * (float) slider.getProperties().getWithDefault ("origin", 0.0);
        const float a = juce::jmin (origin, sliderPos), b = juce::jmax (origin, sliderPos);
        if (b - a > 0.5f) { g.setColour (accent); g.fillRoundedRectangle (a, cy - 2.5f, b - a, 5.0f, 2.5f); }
        if (origin > x0 + 1.0f) { g.setColour (Theme::dim); g.fillRect (origin - 0.5f, cy - 6.0f, 1.0f, 12.0f); }

        const float r = 8.0f + 0.8f * hov;
        g.setColour (en ? accent.interpolatedWith (juce::Colours::white, 0.32f) : Theme::disabledText);
        g.fillEllipse (sliderPos - r, cy - r, r * 2.0f, r * 2.0f);
        g.setColour (en ? juce::Colour (0xfffcfbff) : Theme::panel3);
        g.fillEllipse (sliderPos - r + 1.8f, cy - r + 1.8f, (r - 1.8f) * 2.0f, (r - 1.8f) * 2.0f);
    }

    int getSliderThumbRadius (juce::Slider&) override { return 6; }

    //------------------------------------------------------------------ boutons
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool isOver, bool isDown) override
    {
        const float hov = anim::follow (b, "lfHover", isOver && b.isEnabled() ? 1.0f : 0.0f, 90.0f);
        const bool on = b.getToggleState();
        auto fill = (on ? Theme::selected : Theme::panel2).interpolatedWith (juce::Colours::white, 0.045f * hov);
        if (isDown) fill = fill.darker (0.12f);
        Theme::card (g, b.getLocalBounds().toFloat(), juce::jmin (9.0f, (float) b.getHeight() * 0.5f), b.isEnabled() ? fill : Theme::disabled,
                     b.isEnabled() ? (on ? Theme::selectedEdge : Theme::line) : Theme::border);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int h) override
    {
        return Theme::type (juce::jmin (13.0f, (float) h * 0.42f), 600);
    }

    //------------------------------------------------------------------ listes déroulantes
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const float hov = anim::follow (box, "lfHover", box.isMouseOver (true) && box.isEnabled() ? 1.0f : 0.0f, 90.0f);
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        if (box.getProperties()["bare"])            // juste le texte et la flèche (nom de la voix, profil)
        {
            g.setColour (Theme::panel2.withAlpha (hov));
            g.fillRoundedRectangle (r, 8.0f);
            if (const int id = box.getProperties().getWithDefault ("glyph", -1); id >= 0) Theme::glyph (g, (voixlab_art::Id) id, { 8.0f, (float) h * 0.5f - 8.0f, 16.0f, 16.0f }, Theme::sub);
            Theme::glyph (g, voixlab_art::Id::iChev, { (float) w - 25.0f, (float) h * 0.5f - 7.0f, 14.0f, 14.0f }, Theme::dim.interpolatedWith (Theme::text, hov));
            return;
        }
        Theme::card (g, r, 9.0f, box.isEnabled() ? Theme::bg : Theme::disabled, Theme::line.interpolatedWith (Theme::sub, 0.35f * hov));
        if (const int id = box.getProperties().getWithDefault ("glyph", -1); id >= 0)
            Theme::glyph (g, (voixlab_art::Id) id, juce::Rectangle<float> (10.0f, (float) h * 0.5f - 9.0f, 18.0f, 18.0f), Theme::dim);
        Theme::glyph (g, voixlab_art::Id::iChev, juce::Rectangle<float> ((float) w - 27.0f, (float) h * 0.5f - 7.0f, 14.0f, 14.0f), Theme::dim.interpolatedWith (Theme::text, hov));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        const bool glyph = (int) box.getProperties().getWithDefault ("glyph", -1) >= 0;
        const int left = box.getProperties()["bare"] ? (glyph ? 29 : 4) : glyph || box.getProperties()["indent"] ? 32 : 9;
        label.setBounds (left, 1, box.getWidth() - left - (box.getProperties()["bare"] ? 24 : 30), box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setMinimumHorizontalScale (1.0f);
    }

    void drawComboBoxTextWhenNothingSelected (juce::Graphics& g, juce::ComboBox& box, juce::Label& label) override
    {
        Theme::label (g, box.getTextWhenNothingSelected(), label.getBorderSize().subtractedFrom (label.getBounds()).toFloat(), getComboBoxFont (box), Theme::dim);
    }

    /** Le texte d'une liste reste sur une ligne, avec « … » s'il est trop long. */
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (label.isBeingEdited() || dynamic_cast<juce::ComboBox*> (label.getParentComponent()) == nullptr) { LookAndFeel_V4::drawLabel (g, label); return; }
        Theme::label (g, label.getText(), label.getBorderSize().subtractedFrom (label.getLocalBounds()).toFloat(), getLabelFont (label),
                      label.findColour (juce::Label::textColourId).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f), label.getJustificationType());
    }

    juce::Font getComboBoxFont (juce::ComboBox& b) override { return Theme::type ((float) b.getProperties().getWithDefault ("px", 14.0), b.getProperties().getWithDefault ("weight", 500)); }
    juce::Font getPopupMenuFont() override                  { return Theme::type (13.5f); }
    juce::Font getLabelFont (juce::Label& l) override       { return l.getFont(); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (Theme::panel);
        g.setColour (Theme::line);
        g.drawRect (0, 0, w, h);
    }
    int getPopupMenuBorderSize() override { return 6; }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int, int& idealWidth, int& idealHeight) override
    {
        idealHeight = isSeparator ? 11 : 32;
        idealWidth  = isSeparator ? 50 : getPopupMenuFont().getStringWidth (text) + 66;
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut, const juce::Drawable*,
                            const juce::Colour* textColour) override
    {
        if (isSeparator)
        {
            Theme::rule (g, (float) area.getX() + 10.0f, (float) area.getRight() - 10.0f, (float) area.getCentreY());
            return;
        }
        const auto r = area.toFloat().reduced (5.0f, 1.0f);
        if (isHighlighted && isActive)
        {
            g.setColour (Theme::selected);
            g.fillRoundedRectangle (r, 7.0f);
        }
        auto c = textColour != nullptr ? *textColour : (isHighlighted ? juce::Colours::white : Theme::text);
        if (! isActive) c = Theme::disabledText;
        if (isTicked) Theme::glyph (g, voixlab_art::Id::iCheck, r.withWidth (28.0f).withSizeKeepingCentre (15.0f, 15.0f), Theme::accentText);
        Theme::label (g, text, r.withTrimmedLeft (28.0f).withTrimmedRight (hasSubMenu ? 24.0f : 10.0f), getPopupMenuFont(), c);
        if (shortcut.isNotEmpty()) Theme::label (g, shortcut, r.withTrimmedRight (12.0f), Theme::type (12.0f), Theme::dim, juce::Justification::centredRight);
        if (hasSubMenu) Theme::glyph (g, voixlab_art::Id::iRight, r.withTrimmedLeft (r.getWidth() - 24.0f).withSizeKeepingCentre (13.0f, 13.0f), c);
    }

    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name) override
    {
        Theme::label (g, name, area.toFloat().withTrimmedLeft (14.0f).withTrimmedRight (10.0f), Theme::type (12.5f, 600), Theme::dim);
    }

    //------------------------------------------------------------------ champs de texte
    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
    {
        g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h), 9.0f);
    }

    void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
    {
        const float f = anim::follow (ed, "lfFocus", ed.hasKeyboardFocus (true) ? 1.0f : 0.0f, 120.0f);
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        const bool wrong = ed.getProperties()["wrong"];
        g.setColour (wrong ? Theme::off.edge : Theme::line.interpolatedWith (Theme::accentText, f));
        const float t = 1.0f + 0.5f * f;
        g.drawRoundedRectangle (r.reduced (t * 0.5f), 9.0f, t);
    }

    //------------------------------------------------------------------ bulles, fenêtres surgissantes
    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const auto f = Theme::type (12.5f);
        int longest = 0;
        for (auto& l : juce::StringArray::fromLines (tip)) longest = juce::jmax (longest, f.getStringWidth (l));
        const int w = juce::jmin (360, longest + 24);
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
        Theme::card (g, r, 8.0f, Theme::panel3, juce::Colour (0xff454c5a));
        juce::AttributedString as; as.append (text, Theme::type (12.5f), Theme::text); as.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout tl; tl.createLayout (as, (float) w - 20.0f);
        tl.draw (g, r.reduced (10.0f, 7.0f));
    }

    void drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g, const juce::Path& path, juce::Image&) override
    {
        Theme::drawShadow (g, path.getBounds(), 12.0f, 1.0f, 6.0f);
        g.setColour (Theme::panel);
        g.fillPath (path);
        g.setColour (Theme::line);
        g.strokePath (path, juce::PathStrokeType (1.0f));
        juce::ignoreUnused (box);
    }
    int getCallOutBoxBorderSize (const juce::CallOutBox&) override { return 22; }
    float getCallOutBoxCornerSize (const juce::CallOutBox&) override { return 12.0f; }

    //------------------------------------------------------------------ focus au clavier : double contour, 2 px, décalé de 2
    std::unique_ptr<juce::FocusOutline> createFocusOutlineForComponent (juce::Component&) override
    {
        struct Ring : juce::FocusOutline::OutlineWindowProperties
        {
            juce::Rectangle<int> getOutlineBounds (juce::Component& c) override { return c.getScreenBounds().expanded (4); }
            void drawOutline (juce::Graphics& g, int w, int h) override
            {
                const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
                g.setColour (Theme::bg);
                g.drawRoundedRectangle (r.reduced (3.0f), 11.0f, 2.0f);
                g.setColour (Theme::focus);
                g.drawRoundedRectangle (r.reduced (1.0f), 12.0f, 2.0f);
            }
        };
        return std::make_unique<juce::FocusOutline> (std::make_unique<Ring>());
    }

    //------------------------------------------------------------------ barres de défilement
    void drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int w, int h,
                        bool vertical, int thumbPos, int thumbSize, bool over, bool down) override
    {
        const float hov = anim::follow (bar, "lfHover", over || down ? 1.0f : 0.0f, 120.0f);
        const float t = 3.0f + 2.0f * hov;
        auto strip = [&] (float from, float len)
        {
            return vertical ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - t * 0.5f, from, t, len)
                            : juce::Rectangle<float> (from, (float) y + (float) h * 0.5f - t * 0.5f, len, t);
        };
        g.setColour (Theme::panel2);
        g.fillRoundedRectangle (vertical ? strip ((float) y, (float) h) : strip ((float) x, (float) w), t * 0.5f);
        if (thumbSize <= 0) return;
        g.setColour (Theme::line.interpolatedWith (Theme::sub, 0.5f * hov));
        g.fillRoundedRectangle (strip ((float) thumbPos, (float) thumbSize), t * 0.5f);
    }

    int getDefaultScrollbarWidth() override { return 9; }
};
