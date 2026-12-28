#include "Theme.h"
#include <array>

namespace Theme
{
float contrast (juce::Colour a, juce::Colour b)
{
    auto lum = [] (juce::Colour c)
    {
        auto f = [] (float v) { return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * f (c.getFloatRed()) + 0.7152f * f (c.getFloatGreen()) + 0.0722f * f (c.getFloatBlue());
    };
    const float x = lum (a), y = lum (b);
    return (juce::jmax (x, y) + 0.05f) / (juce::jmin (x, y) + 0.05f);
}

void setAccent (juce::Colour c)
{
    c = c.withAlpha (1.0f);
    accent = c;
    if (c.getARGB() == kDefaultAccent)              // valeurs choisies à la main
    {
        accentText = juce::Colour (0xffb5a7ff);  primary = juce::Colour (0xff6948e7);  primaryEdge = juce::Colour (0xff8e76fb);  primaryText = juce::Colours::white;
        selected = juce::Colour (0xff292345);    selectedEdge = juce::Colour (0xff53438b);
        segment = juce::Colour (0xff322a55);     segmentEdge = juce::Colour (0xff4e407f);  segmentText = juce::Colour (0xffd6cdff);
        focus = juce::Colour (0xffcabfff);
        return;
    }
    // Une couleur trop sombre ne se verrait pas sur le fond : on la remonte
    for (int i = 0; i < 20 && contrast (accent, panel) < 3.0f; ++i) accent = accent.interpolatedWith (juce::Colours::white, 0.08f);
    accentText = accent;
    for (int i = 0; i < 20 && contrast (accentText, panel) < 7.0f; ++i) accentText = accentText.interpolatedWith (juce::Colours::white, 0.12f);
    // Bouton principal : texte blanc si on peut l'assombrir sans le perdre, sinon texte foncé
    primary = accent;
    primaryText = juce::Colours::white;
    for (int i = 0; i < 6 && contrast (primary, primaryText) < 4.5f; ++i) primary = primary.darker (0.09f);
    if (contrast (primary, primaryText) < 4.5f) { primary = accent; primaryText = bg; }
    primaryEdge  = primary.interpolatedWith (juce::Colours::white, 0.25f);
    selected     = panel.interpolatedWith (accent, 0.19f);
    selectedEdge = panel.interpolatedWith (accent, 0.50f);
    segment      = panel.interpolatedWith (accent, 0.27f);
    segmentEdge  = panel.interpolatedWith (accent, 0.46f);
    segmentText  = accentText.interpolatedWith (juce::Colours::white, 0.45f);
    focus        = accentText.interpolatedWith (juce::Colours::white, 0.35f);
}

//==============================================================================
juce::Font type (float px, int weight)
{
    static const bool semibold = juce::Font::findAllTypefaceStyles ("Segoe UI").contains ("Semibold");
    const char* style = weight >= 700 ? "Bold" : weight >= 600 ? (semibold ? "Semibold" : "Bold") : "Regular";
    // Les corps des maquettes sont des cadratins ; JUCE compte la hauteur de ligne : conversion ici, une seule fois
    static std::map<juce::String, float> ratio;
    auto& k = ratio[style];
    juce::Font f (juce::Font::getDefaultSansSerifFontName(), style, 16.0f);
    if (k <= 0.0f) k = juce::jlimit (0.5f, 1.2f, f.getHeightInPoints() / f.getHeight());
    return f.withHeight (px / k);
}

juce::Font caps (float px)
{
    auto f = type (px, 700);
    return f.withExtraKerningFactor (1.1f / f.getHeight());
}

juce::Font fitted (const juce::Font& f, const juce::String& s, float width)
{
    if ((float) s.length() * f.getHeight() <= width) return f;                    // tient à coup sûr
    const float k = width / juce::jmax (1.0f, widthOf (f, s));
    if (k >= 1.0f || k < 0.82f) return f;
    return f.withHeight (f.getHeight() * std::sqrt (k)).withHorizontalScale (f.getHorizontalScale() * std::sqrt (k) * 0.995f);
}

void label (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, const juce::Font& f, juce::Colour c, juce::Justification j)
{
    const auto font = fitted (f, s, r.getWidth());
    if (cutText != nullptr)
    {
        if (r.contains (cutText->at) && widthOf (font, s) > r.getWidth() + 0.5f) cutText->text = s;
        return;
    }
    g.setColour (c);
    g.setFont (font);
    g.drawText (s, r, j, true);
}

void paragraph (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, const juce::Font& f, juce::Colour c, juce::Justification j, int lines, float squeeze)
{
    if (cutText != nullptr)
    {
        if (! r.contains (cutText->at)) return;
        juce::GlyphArrangement a;
        const auto b = r.toNearestInt();
        a.addFittedText (f, s, (float) b.getX(), (float) b.getY(), (float) b.getWidth(), (float) b.getHeight(), j, lines, squeeze);
        juce::String shown;
        for (int i = 0; i < a.getNumGlyphs(); ++i) if (! a.getGlyph (i).isWhitespace()) shown << juce::String::charToString (a.getGlyph (i).getCharacter());
        if (shown != s.removeCharacters (" \t\r\n") && shown.endsWith ("...")) cutText->text = s;
        return;
    }
    g.setColour (c);
    g.setFont (f);
    g.drawFittedText (s, r.toNearestInt(), j, lines, squeeze);
}

void title (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float px, juce::Colour c)
{
    const auto big = type (px, 600);
    if (widthOf (big, s) <= r.getWidth()) { label (g, s, r, big, c); return; }

    const auto f = type (px - 1.0f, 600);
    int cut = 0, nice = 0;
    for (int i = 1; i <= s.length() && widthOf (f, s.substring (0, i)) <= r.getWidth(); ++i)
    {
        cut = i;
        if (juce::String (" -_.,").containsChar (s[i - 1])) nice = i;
    }
    if (nice * 3 > cut) cut = nice;                                // sinon un mot interminable : on le coupe où il faut
    const auto first = s.substring (0, cut).trimEnd(), second = s.substring (cut).trimStart();
    if (cutText != nullptr)
    {
        if (r.contains (cutText->at) && widthOf (f, second) > r.getWidth() + 0.5f) cutText->text = s;
        return;
    }
    const float h = px * 1.22f;
    label (g, first,  r.withSizeKeepingCentre (r.getWidth(), h * 2.0f).withHeight (h), f, c);
    label (g, second, r.withSizeKeepingCentre (r.getWidth(), h * 2.0f).withTrimmedTop (h), f, c);
}

//==============================================================================
void glyph (juce::Graphics& g, voixlab_art::Id id, juce::Rectangle<float> box, juce::Colour c, bool filled)
{
    static std::array<juce::Path, 80> paths;
    const auto i = (size_t) id;
    if (i >= paths.size()) return;
    if (paths[i].isEmpty()) voixlab_art::append (paths[i], id);
    const float side = juce::jmin (box.getWidth(), box.getHeight());
    if (side <= 0.0f) return;
    const auto t = juce::AffineTransform::scale (side / 24.0f).translated (box.getCentreX() - side * 0.5f, box.getCentreY() - side * 0.5f);
    g.setColour (c);
    if (filled || voixlab_art::useFill (id)) g.fillPath (paths[i], t);
    if (! voixlab_art::useFill (id))
        g.strokePath (paths[i], juce::PathStrokeType (voixlab_art::strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
}
} // namespace Theme
