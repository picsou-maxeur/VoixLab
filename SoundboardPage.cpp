#include "SoundboardPage.h"
#include "SoundDialogs.h"
#include "Shell.h"
#include "../Actions.h"
#include "../audio/SoundSearch.h"

using Look = FlatButton::Look;

namespace
{
// Vues spéciales de la bibliothèque (jamais des noms de dossier : « : » est interdit sous Windows)
const juce::String kFavourites = ":fav", kRecent = ":recent", kMost = ":most", kList = ":list:";
bool isSpecial (const juce::String& p) { return p.startsWithChar (':'); }
constexpr int kMostPlayed = 40;

/** Curseur de vitesse : 1,0× au milieu, 0,5× et 2× aux bouts, par pas de 0,05. */
float speedOf (float v) { return std::round (std::pow (2.0f, v * 2.0f - 1.0f) * 20.0f) / 20.0f; }
juce::String timesText (float v)
{
    auto t = juce::String (v, 2);
    if (t.endsWithChar ('0')) t = t.dropLastCharacters (1);
    return t.replaceCharacter ('.', ',') + T ("×");
}

std::vector<float> shrink (const std::vector<float>& w, int bins)
{
    std::vector<float> out ((size_t) bins, 0.0f);
    for (size_t i = 0; i < w.size(); ++i) { auto& b = out[i * (size_t) bins / w.size()]; b = juce::jmax (b, w[i]); }
    return out;
}
}

namespace soundtext
{
juce::String seconds (double s, int decimals) { return juce::String (s, decimals).replaceCharacter ('.', ',') + " s"; }
juce::String clock (double s)
{
    const int t = juce::jmax (0, juce::roundToInt (s));
    return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
}
juce::String count (int n, const char* one, const char* many) { return juce::String (n) + " " + juce::String::fromUTF8 (n > 1 ? many : one); }
juce::String size (juce::int64 b)
{
    if (b < 1000000) return juce::String (juce::jmax ((juce::int64) 1, b / 1000)) + " ko";
    return juce::String ((double) b / 1.0e6, 1).replaceCharacter ('.', ',') + " Mo";
}
juce::String folder (const juce::String& p) { return p.isEmpty() ? T ("Sans dossier") : p.replace ("/", T (" › ")); }
}

juce::Colour soundColour (const juce::String& key)
{
    static const juce::uint32 palette[] = { 0xff9b87f5, 0xff52cfa6, 0xffff9f5a, 0xffee7fc0, 0xff62a8ff, 0xffb09bff, 0xff66cddd, 0xfff0936a };
    return juce::Colour (palette[(juce::uint32) key.hashCode() % 8u]);
}

void drawBars (juce::Graphics& g, const std::vector<float>& wave, juce::Rectangle<float> r, juce::Colour c, float done, float from, float to, juce::Colour rest, float step)
{
    if (wave.empty() || r.isEmpty()) return;
    const int n = juce::jlimit (8, 400, (int) (r.getWidth() / step));
    const float pitch = r.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float a = from + (to - from) * (float) i / (float) n, b = from + (to - from) * (float) (i + 1) / (float) n;
        float v = 0.0f;
        const int k0 = juce::jlimit (0, (int) wave.size() - 1, (int) (a * (float) wave.size())), k1 = juce::jlimit (k0 + 1, (int) wave.size(), (int) std::ceil (b * (float) wave.size()));
        for (int k = k0; k < k1; ++k) v = juce::jmax (v, wave[(size_t) k]);
        const float h = juce::jmax (2.5f, v * r.getHeight());
        g.setColour (done < 0.0f || a <= done ? c : rest);
        g.fillRoundedRectangle (r.getX() + pitch * (float) i + pitch * 0.18f, r.getCentreY() - h * 0.5f, juce::jmin (3.0f, pitch * 0.64f), h, 1.3f);
    }
}

bool SoundboardPage::isSoundFile (const juce::String& path)
{
    const juce::File f (path);
    return f.isDirectory() || SoundLibrary::isSupportedFile (f) || path.endsWithIgnoreCase (packs::extension);
}

//==============================================================================
WaveEditor::WaveEditor (bool withFades) : fades (withFades), colour (Theme::accentText)
{
    setTitle (T ("Découpe du son"));
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
}

void WaveEditor::setSound (const SoundPtr& s, const SoundOptions& opts, juce::Colour c, bool failed)
{
    sound = s;
    if (dragging == none) o = opts;
    colour = c;
    unreadable = failed;
    repaint();
}

void WaveEditor::setPosition (float p, bool priv)
{
    if (juce::approximatelyEqual (p, position) && priv == privately) return;
    position = p;
    privately = priv;
    repaint();
}

float WaveEditor::fadeX (bool out) const
{
    const double len = sound != nullptr ? sound->lengthSeconds() : 1.0;
    // les fondus sont en secondes entendues : sur la forme d'onde, ils s'étalent selon la vitesse
    const double rate = o.linked ? (double) o.playRate() : (double) o.speed;
    const float span = o.end - o.start;
    float a = (float) ((double) o.fadeIn * rate / len), b = (float) ((double) o.fadeOut * rate / len);
    if (a + b > span && a + b > 0.0f) { const float k = span / (a + b); a *= k; b *= k; }
    return out ? toX (o.end - b) : toX (o.start + a);
}

void WaveEditor::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    Theme::card (g, r, 9.0f, Theme::bg, Theme::border);
    if (sound == nullptr)
    {
        Theme::label (g, unreadable ? T ("Fichier illisible") : T ("Chargement…"), r, Theme::type (13.0f), unreadable ? Theme::hot.text : Theme::dim, juce::Justification::centred);
        return;
    }
    const float x0 = toX (o.start), x1 = toX (o.end);
    g.setColour (Theme::bg.interpolatedWith (Theme::accent, 0.16f));
    g.fillRect (juce::Rectangle<float> (x0, 1.0f, juce::jmax (1.0f, x1 - x0), r.getHeight() - 2.0f));

    const auto area = waveArea().withTrimmedLeft (2.0f).withTrimmedRight (2.0f).reduced (0.0f, r.getHeight() * 0.12f);
    const int n = juce::jlimit (20, 240, (int) (area.getWidth() / 5.0f));
    const float pitch = area.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const size_t k0 = (size_t) i * sound->wave.size() / (size_t) n, k1 = juce::jmax (k0 + 1, (size_t) (i + 1) * sound->wave.size() / (size_t) n);
        float v = 0.0f;
        for (size_t k = k0; k < juce::jmin (k1, sound->wave.size()); ++k) v = juce::jmax (v, sound->wave[k]);
        const float x = area.getX() + pitch * ((float) i + 0.5f), h = juce::jmax (3.0f, v * area.getHeight());
        const bool in = x >= x0 && x <= x1;
        g.setColour (in ? colour : juce::Colour (0xff4a5064));
        g.fillRoundedRectangle (x - 1.4f, area.getCentreY() - h * 0.5f, 2.8f, h, 1.4f);
    }

    if (fades || o.hasFades())
    {
        const float top = r.getY() + 8.0f, bottom = r.getBottom() - 9.0f;
        juce::Path p;
        p.startNewSubPath (x0, o.fadeIn > 0.0f ? bottom : top);
        p.lineTo (fadeX (false), top);
        p.lineTo (fadeX (true), top);
        p.lineTo (x1, o.fadeOut > 0.0f ? bottom : top);
        g.setColour (Theme::aqua.withAlpha (fades ? 1.0f : 0.5f));
        g.strokePath (p, juce::PathStrokeType (fades ? 2.0f : 1.3f));
        if (fades)
            for (const bool out : { false, true })
            {
                const float x = fadeX (out), s = hovered == (out ? fadeOutHandle : fadeInHandle) ? 5.0f : 4.0f;
                g.fillEllipse (x - s, top - s, 2.0f * s, 2.0f * s);
            }
    }
    for (const bool end : { false, true })
    {
        const float x = end ? x1 : x0;
        const bool hot = hovered == (end ? endHandle : startHandle);
        g.setColour (Theme::accentText);
        g.fillRect (x - 1.0f, 0.0f, 2.0f, r.getHeight());
        g.setColour (hot ? juce::Colours::white : Theme::segmentText);
        const float h = r.getHeight() > 110.0f ? 28.0f : 18.0f, w = hot ? 9.0f : 7.0f;
        g.fillRoundedRectangle (x - w * 0.5f, r.getCentreY() - h * 0.5f, w, h, 3.0f);
    }
    if (position >= 0.0f)
    {
        g.setColour (privately ? Theme::aqua : juce::Colours::white);
        g.fillRect (toX (position) - 1.0f, 0.0f, 2.0f, r.getHeight());
    }
}

WaveEditor::Handle WaveEditor::at (juce::Point<float> p) const
{
    if (sound == nullptr) return none;
    if (fades && p.y < 22.0f)
        for (const bool out : { false, true })
            if (std::abs (p.x - fadeX (out)) < 11.0f) return out ? fadeOutHandle : fadeInHandle;
    const float a = std::abs (p.x - toX (o.start)), b = std::abs (p.x - toX (o.end));
    if (juce::jmin (a, b) > 14.0f) return none;
    return a <= b ? startHandle : endHandle;
}

void WaveEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto h = at (e.position);
    if (h != hovered) { hovered = h; setMouseCursor (h != none ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); repaint(); }
}
void WaveEditor::mouseExit (const juce::MouseEvent&) { hovered = none; repaint(); }
void WaveEditor::mouseDown (const juce::MouseEvent& e) { dragging = at (e.position); if (dragging != none) focused = dragging; }

void WaveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == none || sound == nullptr) return;
    const auto r = waveArea();
    const float where = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
    const float least = juce::jmax (0.004f, (float) (0.05 / juce::jmax (0.05, sound->lengthSeconds())));
    const double len = sound->lengthSeconds(), rate = o.linked ? (double) o.playRate() : (double) o.speed;
    const float room = (float) ((double) (o.end - o.start) * len / rate);
    if (dragging == startHandle)    o.start = juce::jmin (where < 0.004f ? 0.0f : where, juce::jmax (0.0f, o.end - least));
    if (dragging == endHandle)      o.end = juce::jmax (where > 0.996f ? 1.0f : where, juce::jmin (1.0f, o.start + least));
    if (dragging == fadeInHandle)   o.fadeIn = juce::jlimit (0.0f, juce::jmax (0.0f, room - o.fadeOut), (float) ((double) (where - o.start) * len / rate));
    if (dragging == fadeOutHandle)  o.fadeOut = juce::jlimit (0.0f, juce::jmax (0.0f, room - o.fadeIn), (float) ((double) (o.end - where) * len / rate));
    change (false);
}

void WaveEditor::mouseUp (const juce::MouseEvent&) { if (dragging != none) { dragging = none; change (true); } }
void WaveEditor::mouseDoubleClick (const juce::MouseEvent&)
{
    if (sound == nullptr) return;
    o.start = 0.0f;
    o.end = 1.0f;
    change (true);
}

bool WaveEditor::keyPressed (const juce::KeyPress& k)
{
    const bool left = k.isKeyCode (juce::KeyPress::leftKey), right = k.isKeyCode (juce::KeyPress::rightKey);
    if (sound == nullptr || (! left && ! right)) return false;
    const float step = (float) (0.05 / juce::jmax (0.05, sound->lengthSeconds())) * (left ? -1.0f : 1.0f);
    if (k.getModifiers().isShiftDown()) { o.end = juce::jlimit (o.start + 0.004f, 1.0f, o.end + step); focused = endHandle; }
    else                                { o.start = juce::jlimit (0.0f, o.end - 0.004f, o.start + step); focused = startHandle; }
    change (true);
    return true;
}

void WaveEditor::change (bool finished) { if (onChange) onChange (o, finished); repaint(); }

//==============================================================================
SoundCard::SoundCard() : juce::Button ("sound")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
    setHasFocusOutline (true);
    getProperties().set ("noClickSound", true);
    for (auto* b : { &play, &star, &listen })
    {
        b->setLook (Look::ghost);
        b->getProperties().set ("noClickSound", true);
        addAndMakeVisible (*b);
    }
    play.setAlpha (0.0f);                    // (dessiné par la carte : cercle, horloge, avertissement)
    star.setIconSize (16.0f);
    listen.setIcon (icons::Ui::headphones);
    listen.setIconSize (18.0f);
    locate.setText (T ("Localiser le fichier"));
    locate.setIcon (icons::Ui::folder);
    locate.setFontSize (12.5f);
    locate.setIconSize (16.0f);
    addChildComponent (locate);
}

void SoundCard::show (const State& n)
{
    const bool same = n.key == s.key && n.name == s.name && n.hotkey == s.hotkey && n.colour == s.colour && n.image == s.image && n.favourite == s.favourite && n.loop == s.loop
                   && n.selected == s.selected && n.missing == s.missing && n.failed == s.failed && n.blocked == s.blocked && n.loading == s.loading && n.loadingPrivately == s.loadingPrivately
                   && n.call == s.call && n.headphones == s.headphones && n.where == s.where;
    if (same) return;
    const bool newSound = n.key != s.key, layout = newSound || n.missing != s.missing || n.image.isValid() != s.image.isValid();
    s = n;
    if (newSound) { wave.clear(); setTitle (s.name); }
    setToggleState (s.selected, juce::dontSendNotification);

    const bool playing = s.call >= 0.0f, privately = s.headphones >= 0.0f;
    play.setEnabled (! s.missing && ! s.failed && (! s.blocked || playing));
    play.setHelp (s.missing ? T ("Fichier introuvable") : s.failed ? T ("Fichier illisible") : playing ? T ("Arrêter ce son") : s.loading ? T ("Annuler ce départ")
                  : s.blocked ? T ("Silence général : rien ne part dans l'appel") : T ("Jouer dans l'appel"), s.name + (playing ? T (", arrêter") : T (", jouer dans l'appel")));
    listen.setEnabled (! s.missing && ! s.failed);
    listen.setLook (privately || s.loadingPrivately ? Look::own : Look::ghost);
    listen.setHelp (privately ? T ("Arrêter l'écoute privée") : T ("Écouter au casque : les autres n'entendent rien"), s.name + T (", écouter au casque"));
    star.setIcon (s.favourite ? icons::Ui::starFilled : icons::Ui::star);
    star.setIconColour (s.favourite ? Theme::orange : juce::Colour());
    star.setHelp (s.favourite ? T ("Retirer des favoris") : T ("Ajouter aux favoris"), s.name + (s.favourite ? T (", retirer des favoris") : T (", ajouter aux favoris")));
    locate.setVisible (s.missing);
    if (layout) resized();
    repaint();
}

void SoundCard::resized()
{
    const int w = getWidth();
    const bool wide = w >= 260, small = ! wide && getHeight() < 114;
    const int cy = wide ? 29 : small ? 25 : 26;
    play.setBounds (cy - 20, cy - 20, 40, 40);
    listen.setBounds (w - (wide ? 26 : small ? 21 : 22) - 17, cy - 17, 34, 34);
    star.setBounds (w - (wide ? 58 : small ? 47 : 53) - 16, cy - 17, 32, 34);
    locate.setBounds (12, getHeight() - (small ? 41 : 45), w - 24, small ? 32 : 34);
}

void SoundCard::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onClick) onClick(); if (onMenu) onMenu(); return; }
    juce::Button::mouseDown (e);
}
void SoundCard::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() >= 6 && ! e.mods.isPopupMenu() && onDrag) onDrag();
    else juce::Button::mouseDrag (e);
}
void SoundCard::mouseUp (const juce::MouseEvent& e)
{
    // après un déplacement, relâcher ne choisit ni ne lance rien
    if (e.mods.isPopupMenu()) return;
    if (e.mouseWasDraggedSinceMouseDown() && e.getDistanceFromDragStart() >= 6) { setState (juce::Button::buttonNormal); return; }
    juce::Button::mouseUp (e);
}

bool SoundCard::keyPressed (const juce::KeyPress& k)
{
    if (k.isKeyCode (juce::KeyPress::F10Key) && k.getModifiers().isShiftDown()) { if (onMenu) onMenu(); return true; }
    return juce::Button::keyPressed (k);
}

void SoundCard::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 90.0f);
    const float sel = anim::follow (*this, "sel", s.selected ? 1.0f : 0.0f, 120.0f);
    const auto r = getLocalBounds().toFloat();
    const bool wide = getWidth() >= 260, small = ! wide && getHeight() < 114, playing = s.call >= 0.0f, privately = s.headphones >= 0.0f;

    auto fill = Theme::panel2.interpolatedWith (Theme::panel.interpolatedWith (Theme::accent, 0.17f), sel);
    const float bw = 1.0f + 0.5f * sel;
    g.setColour (fill);
    g.fillRoundedRectangle (r, 11.0f);
    g.setColour (Theme::border.interpolatedWith (juce::Colour (0xff6a7288), hov).interpolatedWith (Theme::accentText.interpolatedWith (Theme::accent, 0.25f), sel));
    g.drawRoundedRectangle (r.reduced (bw * 0.5f), 11.0f, bw);

    // Cercle : jouer, arrêter, en préparation, introuvable
    const float cr = wide ? 16.0f : small ? 14.0f : 15.0f, cx = wide ? 29.0f : small ? 25.0f : 26.0f, cy = cx;
    const bool overPlay = play.isOver() && play.isEnabled();
    const auto circle = juce::Rectangle<float> (cx - cr, cy - cr, cr * 2.0f, cr * 2.0f);
    g.setColour (playing ? Theme::accent.brighter (overPlay ? 0.15f : 0.0f) : Theme::panel3.brighter (overPlay ? 0.12f : 0.0f));
    g.fillEllipse (circle);
    if (s.missing || s.failed)  icons::draw (g, icons::Ui::warning, circle.reduced (cr * 0.45f), Theme::orange);
    else if (playing)           icons::draw (g, icons::Ui::stop, circle.reduced (cr * 0.42f), juce::Colours::white);
    else if (s.loading)         icons::draw (g, icons::Ui::clock, circle.reduced (cr * 0.45f), Theme::accentText);
    else                        icons::draw (g, icons::Ui::play, circle.reduced (cr * 0.42f), play.isEnabled() ? (overPlay ? juce::Colours::white : Theme::sub) : juce::Colour (0xff5b6377));

    // Touche, boucle
    float x = wide ? 58.0f : small ? 45.0f : 50.0f;
    const float right = (float) star.getX() + (s.favourite || hov > 0.0f || star.hasKeyboardFocus (true) ? 0.0f : 18.0f);
    if (s.loop)
    {
        const float lx = right - 20.0f;
        icons::draw (g, icons::Ui::loop, { lx, cy - 7.5f, 15.0f, 15.0f }, Theme::accentText);
    }
    if (s.hotkey.isNotEmpty()) drawKeyPill (g, s.hotkey, { x, cy - 11.0f, juce::jmax (22.0f, right - x - (s.loop ? 26.0f : 4.0f)), 22.0f }, juce::Justification::centredLeft);
    star.setAlpha (s.favourite || star.hasKeyboardFocus (true) ? 1.0f : hov);

    // Nom (et miniature)
    const float pad = wide ? 16.0f : small ? 11.0f : 14.0f, ty = wide ? 74.0f : small ? 60.0f : getHeight() < 122 ? 56.0f : 62.0f;
    float tx = pad;
    if (s.image.isValid() && (small || getWidth() >= 186))
    {
        const float side = small ? 28.0f : 34.0f;
        const auto t = juce::Rectangle<float> (pad, ty - side * 0.5f, side, side);
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (t, 8.0f);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (s.missing ? 0.5f : 1.0f);
        g.drawImage (s.image, t);
        tx += side + (small ? 7.0f : 9.0f);
    }
    juce::String badge;
    auto bc = Theme::accentText;
    if (s.missing)                              { badge = T ("Introuvable"); bc = Theme::orange; }
    else if (s.failed)                          { badge = T ("Illisible"); bc = Theme::orange; }
    else if (playing)                           badge = T ("En direct");
    else if (s.loading || s.loadingPrivately)   badge = T ("Chargement");
    else if (privately)                         { badge = T ("Privé"); bc = Theme::aqua; }
    float titleRight = r.getRight() - pad;
    if (badge.isNotEmpty() && (wide || s.missing || s.failed) && ! small)
    {
        const auto f = Theme::type (wide ? 12.0f : 11.0f, 600);
        const float w = Theme::widthOf (f, badge) + 20.0f, h = wide ? 24.0f : 20.0f;
        const auto pill = juce::Rectangle<float> (r.getRight() - (wide ? 42.0f : 12.0f) - w, ty - h * 0.5f, w, h);
        g.setColour (Theme::panel2.interpolatedWith (bc, 0.17f));
        g.fillRoundedRectangle (pill, h * 0.5f);
        Theme::label (g, badge, pill, f, bc, juce::Justification::centred);
        titleRight = pill.getX() - 6.0f;
    }
    const auto ink = s.missing ? Theme::sub : wide || s.selected ? juce::Colours::white : Theme::text;
    if (small) Theme::title (g, s.name, { tx, ty - 16.0f, titleRight - tx + 3.0f, 32.0f }, 13.0f, ink);
    else       Theme::label (g, s.name, { tx, ty - 11.0f, titleRight - tx, 22.0f }, Theme::type (wide ? 16.0f : getHeight() < 122 ? 13.0f : 14.0f, 600), ink);

    // Forme d'onde, ou préparation
    const auto wr = small ? juce::Rectangle<float> (pad, r.getBottom() - 32.0f, r.getWidth() - 2.0f * pad, 22.0f)
                          : juce::Rectangle<float> (pad, r.getBottom() - (wide ? 32.0f : getHeight() < 122 ? 28.0f : 29.0f) - 15.0f, r.getWidth() - 2.0f * pad, wide ? 32.0f : 28.0f);
    if (s.missing) return;
    if ((s.loading || s.loadingPrivately) && wave.empty())
    {
        const float t = anim::reduced ? 0.4f : (float) std::fmod (anim::nowMs() * 0.0006, 1.0);
        g.setColour (juce::Colour (0xff363b4d));
        g.fillRoundedRectangle (wr.withSizeKeepingCentre (wr.getWidth(), 4.0f), 2.0f);
        g.setColour (Theme::accentText);
        g.fillRoundedRectangle (wr.withSizeKeepingCentre (wr.getWidth(), 4.0f).withTrimmedLeft (wr.getWidth() * t * 0.7f).withWidth (wr.getWidth() * 0.3f), 2.0f);
        if (! anim::reduced) anim::requestFrame (*this);
        return;
    }
    if (s.failed) Theme::label (g, small ? T ("Fichier illisible") : T ("Ce fichier ne contient pas de son lisible."), wr, Theme::type (12.0f), small ? Theme::orange : Theme::dim);
    else drawBars (g, wave, wr, s.missing ? Theme::disabledText : privately && ! playing ? Theme::aqua : s.colour, playing || privately ? s.where : -1.0f);
}

//==============================================================================
TuningPanel::TuningPanel (AppContext& c)
    : ctx (c),
      both  (T ("Plus grave ou plus aigu"), {}, {}, [] (float v) { const int st = juce::roundToInt (v * 24.0f) - 12; return (st > 0 ? "+" : "") + juce::String (st) + " dt"; }, Theme::accentText, 0.5f, 25),
      pitch (T ("Hauteur"), {}, {}, [] (float v) { const int st = juce::roundToInt (v * 24.0f) - 12; return (st > 0 ? "+" : "") + juce::String (st) + " dt"; }, Theme::accentText, 0.5f, 25),
      speed (T ("Vitesse"), {}, {}, [] (float v) { return timesText (speedOf (v)); }, Theme::cyan, 0.5f),
      master (T ("Volume général"), {}, {}, volume300::format, Theme::aqua, volume300::toSlider (0.8f))
{
    both.setOrigin (0.5f);
    pitch.setOrigin (0.5f);
    for (auto* s : { &both, &pitch }) s->setHelp (T ("En demi-tons (dt). Double-clic : hauteur d'origine"));
    speed.setHelp (T ("La durée change, pas la hauteur. Double-clic : vitesse d'origine"));
    both.onChange  = [this] (float v) { change ([v] (SoundOptions& o) { o.semitones = (float) (juce::roundToInt (v * 24.0f) - 12); }); };
    pitch.onChange = [this] (float v) { change ([v] (SoundOptions& o) { o.pitch = (float) (juce::roundToInt (v * 24.0f) - 12); }); };
    speed.onChange = [this] (float v) { change ([v] (SoundOptions& o) { o.speed = speedOf (v); }); };
    master.onChange = [this] (float v)
    {
        ctx.engine.sounds.masterGain = volume300::toGain (v);
        ctx.engine.uiSounds.preview.masterGain = volume300::toGain (v);
        ctx.settings.set ("sb.master", volume300::toGain (v));
    };
    link.setTooltip (T ("Lier : hauteur et vitesse changent ensemble, comme une cassette"));
    link.onClick = [this]
    {
        const bool on = link.getToggleState();
        change ([on] (SoundOptions& o)
        {
            if (on == o.linked) return;
            o.linked = on;                     // on garde ce qu'on entendait
            if (on) o.semitones = o.pitch;
            else { o.pitch = o.semitones; o.speed = juce::jlimit (0.5f, 2.0f, std::round (std::pow (2.0f, o.semitones / 12.0f) * 20.0f) / 20.0f); }
        });
        refresh();
        resized();
    };
    trim.setFontSize (13.0f);
    trim.onClick = [this] { if (onTrim) onTrim(); };
    for (auto* c2 : std::initializer_list<juce::Component*> { &link, &both, &pitch, &speed, &trim, &master }) addAndMakeVisible (c2);
}

void TuningPanel::change (const std::function<void (SoundOptions&)>& fn)
{
    auto* e = ctx.library.find (key);
    if (e == nullptr) return;
    fn (e->options);
    ctx.deck.optionsChanged (key);
    if (onChanged) onChanged();
}

void TuningPanel::show (const juce::String& k)
{
    if (k != key || hotkey == nullptr)
    {
        key = k;
        hotkey = std::make_unique<HotkeyButton> (ctx.hotkeys, Deck::playAction (key));
        hotkey->onChanged = [this] { ctx.saveHotkeys(); };
        addAndMakeVisible (*hotkey);
        resized();
    }
    refresh();
}

void TuningPanel::refresh()
{
    const auto* e = ctx.library.find (key);
    const auto o = e != nullptr ? e->options : SoundOptions();
    link.setToggleState (o.linked, juce::dontSendNotification);
    both.setVisible (o.linked);
    pitch.setVisible (! o.linked);
    speed.setVisible (! o.linked);
    both.setValue ((o.semitones + 12.0f) / 24.0f);
    pitch.setValue ((o.pitch + 12.0f) / 24.0f);
    speed.setValue ((std::log2 (o.speed) + 1.0f) * 0.5f);
    master.setValue (volume300::toSlider (ctx.engine.sounds.masterGain.load()));
    for (auto* c2 : std::initializer_list<juce::Component*> { &link, &both, &pitch, &speed, &trim }) c2->setEnabled (e != nullptr);
    repaint();
}

void TuningPanel::resized()
{
    const int w = getWidth();
    link.setBounds (w - 42, 10, 48, 32);
    both.setBounds (0, 51, w, 46);
    const int half = (w - 22) / 2;
    pitch.setBounds (0, 51, half, 46);
    speed.setBounds (w - half, 51, half, 46);
    const int less = juce::jlimit (0, 16, preferredHeight - getHeight());                  // resserré quand la fenêtre est basse
    trim.setBounds (0, 107 - less / 4, w, 36);
    if (hotkey) hotkey->setBounds (0, 151 - less / 2, w, 34);
    master.setBounds (0, 207 - less, w, 46);
}

void TuningPanel::paint (juce::Graphics& g)
{
    if (! inPopover) Theme::rule (g, 0.0f, (float) getWidth(), 0.0f);
    Theme::label (g, T ("Hauteur et vitesse"), { 0.0f, 14.0f, 200.0f, 24.0f }, Theme::type (14.0f, 600), Theme::text);
    const bool busy = ctx.deck.isTuning (key);
    Theme::label (g, busy ? T ("Préparation…") : T ("Lier"), { 0.0f, 14.0f, (float) getWidth() - 46.0f, 24.0f }, Theme::type (13.0f), busy ? Theme::accentText : Theme::sub, juce::Justification::centredRight);
    Theme::rule (g, 0.0f, (float) getWidth(), (float) master.getY() - 16.0f + 0.2f * (float) (207 - master.getY()));
}

//==============================================================================
/** Bibliothèque : vues, dossiers, listes. On peut y déposer un son (dossier : le ranger ; liste : l'ajouter). */
class SoundboardPage::Library : public juce::Component, public juce::DragAndDropTarget, public juce::TooltipClient
{
public:
    explicit Library (SoundboardPage& p) : page (p)
    {
        newFolder.setHelp (T ("Nouveau dossier"));
        newFolder.setIconSize (17.0f);
        newFolder.onClick = [this] { page.askNewFolder(); };
        newList.setHelp (T ("Nouvelle playlist"));
        newList.setIconSize (17.0f);
        newList.onClick = [this] { page.askNewList(); };
        addAndMakeVisible (newFolder);
        addAndMakeVisible (newList);
        setTitle (T ("Bibliothèque"));
        setWantsKeyboardFocus (true);
        setMouseClickGrabsKeyboardFocus (false);
        setHasFocusOutline (true);
    }

    struct Row { enum Kind { special, folderHead, folder, listHead, list } kind; juce::String path, name; int count = -1, depth = 0; icons::Ui icon = icons::Ui::folder; };

    void setRows (std::vector<Row> r, const juce::String& selected)
    {
        rows = std::move (r);
        current = selected;
        placeRows (page.getWidth() < 1100);
    }
    void placeRows (bool tight)
    {
        // Lignes un peu plus serrées si ça suffit à tout montrer sans défiler
        int heads = 0;
        for (auto& row : rows) heads += row.kind == Row::folderHead || row.kind == Row::listHead ? 1 : 0;
        const int lines = (int) rows.size() - heads, room = page.libraryViewport.getHeight() - (tight ? 4 : 22) - heads * 35;
        step = lines > 0 && room > 0 && lines * 39 > room && lines * 33 <= room ? room / lines : 39;
        int y = tight ? 4 : 8;
        tops.clear();
        for (auto& row : rows)
        {
            const bool head = row.kind == Row::folderHead || row.kind == Row::listHead;
            if (head && ! tight) y += row.kind == Row::listHead ? 8 : 6;
            tops.push_back (y);
            y += head && (! tight || step < 39) ? 35 : step;
        }
        height = y;
        setSize (getWidth(), height);
        resized();
        repaint();
    }
    int getIdealHeight() const { return height; }
    /** Hauteur de la ligne choisie (pour la garder visible). */
    juce::Range<int> getSelectedRange() const
    {
        for (size_t i = 0; i < rows.size(); ++i) if (rows[i].path == current && rows[i].kind != Row::folderHead && rows[i].kind != Row::listHead) return { tops[i], tops[i] + step };
        return {};
    }
    void setPlaying (const juce::String& uid) { if (uid != playingList) { playingList = uid; repaint(); } }

    void resized() override
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            if (rows[i].kind == Row::folderHead) newFolder.setBounds (getWidth() - 36, tops[i] + 2, 32, 32);
            if (rows[i].kind == Row::listHead) newList.setBounds (getWidth() - 36, tops[i] + 2, 32, 32);
        }
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth();
        const bool narrow = w < 170.0f;
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            const float y = (float) tops[i];
            if (row.kind == Row::folderHead || row.kind == Row::listHead)
            {
                Theme::label (g, row.name, { 9.0f, y + 8.0f, w - 50.0f, 20.0f }, Theme::caps(), Theme::dim);
                continue;
            }
            const float h = (float) step - 3.0f;
            const auto r = juce::Rectangle<float> (0.0f, y, w, h);
            const bool sel = row.path == current, drop = (int) i == dropRow;
            const float hov = anim::follow (*this, juce::Identifier ("h" + row.path), hover == (int) i || drop ? 1.0f : 0.0f, 90.0f);
            const float on = anim::follow (*this, juce::Identifier ("s" + row.path), sel ? 1.0f : 0.0f, 120.0f);
            if (hov > 0.0f) { g.setColour (Theme::panel2.withAlpha (hov)); g.fillRoundedRectangle (r, 8.0f); }
            if (on > 0.0f)  { g.setColour (Theme::selected.withAlpha (on)); g.fillRoundedRectangle (r, 8.0f); }
            if (drop) { g.setColour (Theme::focus); g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 2.0f); }
            const bool live = row.kind == Row::list && row.path == kList + playingList && playingList.isNotEmpty();
            const auto ink = Theme::sub.interpolatedWith (Theme::text, hov * 0.7f).interpolatedWith (juce::Colours::white, on);
            const float x = 9.0f + (float) juce::jmin (3, row.depth) * 13.0f;
            icons::draw (g, live ? icons::Ui::level : row.icon, { x, y + h * 0.5f - 8.5f, 17.0f, 17.0f }, live ? Theme::accentText : sel ? Theme::accentText : Theme::sub);
            float right = w - 11.0f;
            if (row.count >= 0 && ! narrow)
            {
                const auto cf = Theme::type (12.0f, 500);
                const auto t = juce::String (row.count);
                Theme::label (g, t, { right - 40.0f, y, 40.0f, h }, cf, sel ? Theme::accentText : Theme::sub, juce::Justification::centredRight);
                right -= Theme::widthOf (cf, t) + 8.0f;
            }
            Theme::label (g, row.name, { x + 27.0f, y, right - x - 27.0f, h }, Theme::type (narrow ? 13.0f : 14.0f, sel || narrow ? 600 : 500), ink);
        }
    }

    juce::String getTooltip() override
    {
        if (! juce::isPositiveAndBelow (hover, (int) rows.size())) return {};
        const auto& r = rows[(size_t) hover];
        return r.kind == Row::folder ? soundtext::folder (r.path) : Theme::widthOf (Theme::type (14.0f, 500), r.name) > (float) getWidth() - 60.0f ? r.name : juce::String();
    }

    /** Dossier réel à cette hauteur, ou « déf ». */
    juce::String folderAt (int y, const juce::String& def) const
    {
        const int i = rowAt (y);
        if (i < 0) return def;
        const auto& r = rows[(size_t) i];
        return r.kind == Row::folder ? r.path : r.kind == Row::special && r.path.isEmpty() ? juce::String() : def;
    }
    void setDropFolder (const juce::String& path, bool active)
    {
        int found = -1;
        if (active && path.isNotEmpty())
            for (size_t i = 0; i < rows.size(); ++i) if (rows[i].kind == Row::folder && rows[i].path == path) found = (int) i;
        if (found != dropRow) { dropRow = found; repaint(); }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (rowAt (e.y)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = rowAt (e.y);
        if (i < 0) return;
        const auto r = rows[(size_t) i];                     // (copie : la liste est refaite pendant l'appel)
        if (e.mods.isPopupMenu())
        {
            if (r.kind == Row::folder) page.showFolderMenu (r.path, *this);
            if (r.kind == Row::list) page.showListMenu (r.path.substring (kList.length()), *this);
            return;
        }
        uisound::play (UiSound::click, 0.8f);
        page.open (r.path);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int dir = k.isKeyCode (juce::KeyPress::downKey) ? 1 : k.isKeyCode (juce::KeyPress::upKey) ? -1 : 0;
        if (dir == 0) return false;
        int i = 0;
        for (size_t n = 0; n < rows.size(); ++n) if (rows[n].path == current && rows[n].kind != Row::folderHead && rows[n].kind != Row::listHead) i = (int) n;
        do i += dir; while (juce::isPositiveAndBelow (i, (int) rows.size()) && (rows[(size_t) i].kind == Row::folderHead || rows[(size_t) i].kind == Row::listHead));
        if (juce::isPositiveAndBelow (i, (int) rows.size())) page.open (juce::String (rows[(size_t) i].path));
        return true;
    }

    // Un son qu'on fait glisser depuis la grille
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("sound:"); }
    void itemDragMove (const SourceDetails& d) override
    {
        const int i = rowAt (d.localPosition.y);
        const bool ok = i >= 0 && (rows[(size_t) i].kind == Row::folder || rows[(size_t) i].kind == Row::list || (rows[(size_t) i].kind == Row::special && rows[(size_t) i].path.isEmpty()));
        const int n = ok ? i : -1;
        if (n != dropRow) { dropRow = n; repaint(); }
        const auto what = n < 0 ? juce::String() : rows[(size_t) n].kind == Row::list ? T ("Ajouter à la playlist « ") + rows[(size_t) n].name + T (" »")
                                                                                       : T ("Ranger dans « ") + (rows[(size_t) n].path.isEmpty() ? T ("Sans dossier") : rows[(size_t) n].name) + T (" »");
        if (what != page.dragHint) { page.dragHint = what; page.repaint (page.footArea); }
    }
    void itemDragExit (const SourceDetails&) override { dropRow = -1; page.dragHint = {}; repaint(); page.repaint (page.footArea); }
    void itemDropped (const SourceDetails& d) override
    {
        const int i = dropRow;
        itemDragExit (d);
        if (i < 0) return;
        const auto key = d.description.toString().substring (6);
        const auto r = rows[(size_t) i];
        juce::Component::SafePointer<SoundboardPage> safe (&page);
        juce::MessageManager::callAsync ([safe, key, r]
        {
            if (safe == nullptr) return;
            if (r.kind == Row::list)
            {
                const auto uid = r.path.substring (kList.length());
                safe->ctx.deck.addTracks (uid, { key });
                const int at = (int) (safe->ctx.deck.findList (uid) != nullptr ? safe->ctx.deck.findList (uid)->tracks.size() : 1) - 1;
                safe->ctx.offer (T ("Ajouté à « ") + r.name + T (" »"), T ("Annuler"), [safe, uid, at] { if (safe != nullptr) safe->ctx.deck.removeTrack (uid, at); });
            }
            else safe->moveSound (key, r.path);
        });
    }

private:
    int rowAt (int y) const
    {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].kind != Row::folderHead && rows[i].kind != Row::listHead && y >= tops[i] && y < tops[i] + step) return (int) i;
        return -1;
    }
    void setHover (int i)
    {
        if (i == hover) return;
        hover = i;
        if (i >= 0) uisound::play (UiSound::hover);
        setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    SoundboardPage& page;
    std::vector<Row> rows;
    std::vector<int> tops;
    juce::String current, playingList;
    int height = 0, step = 39, hover = -1, dropRow = -1;
    FlatButton newFolder { {}, icons::Ui::folderPlus, Look::ghost }, newList { {}, icons::Ui::plus, Look::ghost };
};

//==============================================================================
/** Grille des sons. Seules les cartes visibles existent vraiment : mille sons ne coûtent pas plus que dix. */
class SoundboardPage::Grid : public juce::Component, public juce::DragAndDropTarget
{
public:
    explicit Grid (SoundboardPage& p) : page (p) {}

    void setItems (const juce::StringArray& k) { items = k; for (auto* c : cards) c->setVisible (false); layout(); }
    int getColumns() const { return cols; }

    void layout()
    {
        auto* vp = page.gridViewport.getViewedComponent() == this ? &page.gridViewport : nullptr;
        if (vp == nullptr || vp->getWidth() < 40) return;
        const bool tight = page.getWidth() < 1100;
        const bool big = Theme::bigCards;
        gapX = gapY = big ? 12 : 10;
        cardH = big ? (tight ? 117 : 128) : 110;
        const int w = vp->getWidth() - 14;
        const int target = big ? (tight ? 200 : 185) : juce::jlimit (137, 166, 137 + (page.getWidth() - 1280) / 22);        // largeur minimale d'une carte
        cols = juce::jmax (1, (w + gapX) / (target + gapX));
        cardW = (float) (w - gapX * (cols - 1)) / (float) cols;
        const int rows = (items.size() + cols - 1) / cols;
        setSize (w, juce::jmax (vp->getHeight(), rows * (cardH + gapY) - gapY));
        fill();
    }

    /** Pose les cartes visibles (et une rangée de chaque côté). */
    void fill()
    {
        auto& vp = page.gridViewport;
        const int first = juce::jmax (0, vp.getViewPositionY() / (cardH + gapY) - 1) * cols;
        const int count = ((vp.getHeight() / (cardH + gapY)) + 4) * cols;
        while (cards.size() < count) make();
        std::map<juce::String, SoundCard*> held;
        std::vector<SoundCard*> free;
        const int last = juce::jmin (items.size(), first + count);
        std::set<juce::String> wanted;
        for (int i = first; i < last; ++i) wanted.insert (items[i]);
        for (auto* c : cards) if (c->isVisible() && wanted.count (c->getKey()) && ! held.count (c->getKey())) held[c->getKey()] = c; else free.push_back (c);
        size_t f = 0;
        for (int i = first; i < last; ++i)
        {
            auto it = held.find (items[i]);
            auto* c = it != held.end() ? it->second : free[f++];
            const int col = i % cols, x = juce::roundToInt ((float) col * (cardW + (float) gapX));
            c->setBounds (x, (i / cols) * (cardH + gapY), juce::roundToInt ((float) col * (cardW + (float) gapX) + cardW) - x, cardH);
            c->show (page.stateOf (items[i]));
            c->setVisible (true);
        }
        for (; f < free.size(); ++f) free[f]->setVisible (false);
        refreshWaves();
    }

    void refresh()
    {
        for (auto* c : cards) if (c->isVisible()) c->show (page.stateOf (c->getKey()));
        refreshWaves();
    }
    void refreshWaves()
    {
        for (auto* c : cards)
            if (c->isVisible() && ! c->hasWave())
                if (const auto* e = page.ctx.library.find (c->getKey()); e != nullptr && e->data != nullptr) c->setWave (shrink (e->data->wave, 96));
    }

    void showKey (const juce::String& key, bool focus)
    {
        const int i = items.indexOf (key);
        if (i < 0) return;
        const int y = (i / cols) * (cardH + gapY);
        auto& vp = page.gridViewport;
        if (y < vp.getViewPositionY()) vp.setViewPosition (0, y);
        else if (y + cardH > vp.getViewPositionY() + vp.getHeight()) vp.setViewPosition (0, y + cardH - vp.getHeight());
        fill();
        if (focus) for (auto* c : cards) if (c->isVisible() && c->getKey() == key) c->grabKeyboardFocus();
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        const int i = items.indexOf (page.selectedKey);
        int n = i;
        if (k.isKeyCode (juce::KeyPress::rightKey)) n = i + 1;
        else if (k.isKeyCode (juce::KeyPress::leftKey)) n = i - 1;
        else if (k.isKeyCode (juce::KeyPress::downKey)) n = i + cols;
        else if (k.isKeyCode (juce::KeyPress::upKey)) n = i - cols;
        else return false;
        if (! juce::isPositiveAndBelow (n, items.size())) return true;
        if (k.getModifiers().isCtrlDown()) { if (page.sort.getSelectedId() - 1 == manual) { page.dropInGrid (items[i], n > i ? n + 1 : n); showKey (page.selectedKey, true); } return true; }     // déplacer au clavier
        page.select (items[n]);
        showKey (items[n], true);
        return true;
    }

    // Changer l'ordre à la main
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("sound:"); }
    void itemDragMove (const SourceDetails& d) override
    {
        const int row = juce::jmax (0, d.localPosition.y / (cardH + gapY));
        const int col = juce::jlimit (0, cols, juce::roundToInt ((float) d.localPosition.x / (cardW + (float) gapX)));
        const int n = juce::jlimit (0, items.size(), row * cols + col);
        const auto hint = page.canReorder() ? T ("Placer ici (ordre manuel)") : juce::String();
        if (n != insertAt || page.dragHint != hint) { insertAt = n; insertCol = col; insertRow = row; page.dragHint = hint; repaint(); page.repaint (page.footArea); }
        page.gridViewport.autoScroll (d.localPosition.x - page.gridViewport.getViewPositionX(), d.localPosition.y - page.gridViewport.getViewPositionY(), 30, 12);
    }
    void itemDragExit (const SourceDetails&) override { insertAt = -1; page.dragHint = {}; repaint(); page.repaint (page.footArea); }
    void itemDropped (const SourceDetails& d) override
    {
        const int n = insertAt;
        itemDragExit (d);
        if (n >= 0) page.dropInGrid (d.description.toString().substring (6), n);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (insertAt < 0) return;
        const float x = juce::jlimit (1.0f, (float) getWidth() - 3.0f, (float) insertCol * (cardW + (float) gapX) - (float) gapX * 0.5f);
        g.setColour (Theme::focus);
        g.fillRoundedRectangle (x - 1.5f, (float) (insertRow * (cardH + gapY)), 3.0f, (float) cardH, 1.5f);
    }

private:
    void make()
    {
        auto* c = cards.add (new SoundCard());
        addChildComponent (c);
        juce::Component::SafePointer<SoundCard> safe (c);
        auto& p = page;
        c->onClick = [&p, c] { p.select (c->getKey()); };
        c->play.onClick = [&p, c] { const auto k = c->getKey(); p.select (k); p.ctx.deck.toggle (k); };
        c->listen.onClick = [&p, c] { const auto k = c->getKey(); p.select (k); p.ctx.deck.togglePreview (k); };
        c->star.onClick = [&p, c]
        {
            const auto k = c->getKey();
            juce::Component::SafePointer<SoundboardPage> sp (&p);
            juce::MessageManager::callAsync ([sp, k] { if (sp != nullptr) if (auto* s = sp->ctx.library.find (k)) sp->setFavourite (k, ! s->favourite); });
        };
        c->locate.onClick = [&p, c] { p.locateSound (c->getKey()); };
        c->onMenu = [&p, safe] { if (safe != nullptr) p.showSoundMenu (safe->getKey(), *safe); };
        c->onDrag = [&p, c]
        {
            if (p.isDragAndDropActive() || c->isMissing()) return;
            const float s = 0.8f;
            auto img = c->createComponentSnapshot (c->getLocalBounds(), true, s);
            img.multiplyAllAlphas (0.85f);
            p.startDragging ("sound:" + c->getKey(), c, juce::ScaledImage (img, (double) s), false);
        };
    }
    SoundboardPage& page;
    juce::StringArray items;
    juce::OwnedArray<SoundCard> cards;
    int cols = 3, cardH = 128, gapX = 12, gapY = 12, insertAt = -1, insertCol = 0, insertRow = 0;
    float cardW = 190.0f;
};

//==============================================================================
/** Une playlist ouverte : ses pistes, qu'on réordonne à la souris ou au clavier, et la lecture en cours. */
class SoundboardPage::PlaylistView : public juce::Component
{
public:
    explicit PlaylistView (SoundboardPage& p) : page (p), deck (p.ctx.deck), tracks (*this)
    {
        addSounds.onClick = [this] { pick(); };
        addSounds.setFontSize (13.0f);
        dots.setHelp (T ("Renommer, dupliquer, partager, supprimer…"));
        dots.onClick = [this] { page.showListMenu (uid, dots); };
        previous.setHelp (T ("Piste précédente"));
        previous.onClick = [this] { deck.previousTrack(); };
        pause.onClick = [this] { if (isCurrent()) deck.togglePause(); else deck.playList (uid, tracks.selected); };
        next.setHelp (T ("Piste suivante"));
        next.onClick = [this] { deck.nextTrack(); };
        stop.setHelp (T ("Arrêter la playlist"));
        stop.onClick = [this] { deck.stopList(); };
        stop.setIconSize (15.0f);
        end.onClick = [this] { if (isCurrent()) deck.stopList(); else deck.playList (uid, -1); };
        end.setFontSize (13.0f);
        mode.addItem (T ("Dans l'ordre"), 1);
        mode.addItem (T ("Au hasard, sans répéter"), 2);
        mode.setTitle (T ("Ordre de lecture"));
        mode.onChange = [this] { if (const auto* l = deck.findList (uid)) deck.setListMode (uid, mode.getSelectedId() == 2, l->repeat); };
        repeat.onClick = [this] { if (const auto* l = deck.findList (uid)) deck.setListMode (uid, l->shuffle, repeat.getToggleState()); };
        for (auto* b : { &previous, &pause, &next, &stop, &end }) b->getProperties().set ("noClickSound", true);
        viewport.setViewedComponent (&tracks, false);
        viewport.setScrollBarsShown (true, false);
        for (auto* c : std::initializer_list<juce::Component*> { &addSounds, &dots, &previous, &pause, &next, &stop, &end, &mode, &repeat, &viewport, &emptyAdd }) addAndMakeVisible (c);
        emptyAdd.onClick = addSounds.onClick;
    }
    ~PlaylistView() override { viewport.setViewedComponent (nullptr, false); }

    void show (const juce::String& u)
    {
        if (u != uid) { uid = u; tracks.selected = 0; viewport.setViewPosition (0, 0); }
        refresh();
    }
    const juce::String& getUid() const { return uid; }

    void refresh()
    {
        const auto* l = deck.findList (uid);
        const int n = l != nullptr ? (int) l->tracks.size() : 0;
        tracks.selected = juce::jlimit (0, juce::jmax (0, n - 1), tracks.selected);
        if (l != nullptr)
        {
            mode.setSelectedId (l->shuffle ? 2 : 1, juce::dontSendNotification);
            mode.getProperties().set ("glyph", (int) (l->shuffle ? voixlab_art::Id::iShuffle : voixlab_art::Id::iList));
            repeat.setToggleState (l->repeat, juce::dontSendNotification);
        }
        emptyAdd.setVisible (n == 0);
        resized();
        repaint();
        sync();
    }

    void sync()
    {
        const auto s = deck.getListState();
        const bool on = s.uid == uid && uid.isNotEmpty();
        const auto* l = deck.findList (uid);
        const bool any = l != nullptr && ! l->tracks.empty(), blocked = page.ctx.engine.gate.has (CallGate::silence);
        if (l != nullptr && (int) l->tracks.size() != count) { refresh(); return; }
        previous.setEnabled (on);
        next.setEnabled (on);
        stop.setEnabled (on);
        pause.setEnabled (any && (! blocked || on));
        pause.setIcon (on && ! s.paused ? icons::Ui::pause : icons::Ui::play);
        pause.setHelp (blocked && ! on ? T ("Silence général : rien ne part dans l'appel") : ! on ? T ("Lire la playlist") : s.paused ? T ("Reprendre") : T ("Mettre en pause"));
        end.setText (on ? T ("Arrêter") : T ("Lire"));
        end.setIcon (on ? icons::Ui::stop : icons::Ui::play);
        end.setEnabled (on || (any && ! blocked));
        const bool changed = s.uid != last.uid || s.index != last.index || s.next != last.next || s.paused != last.paused || s.loading != last.loading;
        if (changed && on && s.index >= 0 && s.index != last.index) tracks.reveal (s.index);
        const bool moved = on && ! s.paused;
        last = s;
        if (changed) repaint();
        else if (moved) repaint (panel);
    }

    void resized() override
    {
        const auto* l = deck.findList (uid);
        count = l != nullptr ? (int) l->tracks.size() : 0;
        const bool tight = getWidth() < 860, low = getHeight() < 520;
        auto r = getLocalBounds();
        panel = r.removeFromRight (tight ? juce::jlimit (260, 330, juce::roundToInt ((float) getWidth() * 0.38f)) : juce::jlimit (330, 460, juce::roundToInt ((float) getWidth() * 0.4014f)));
        r.removeFromRight (tight ? 14 : 20);

        auto head = r.removeFromTop (low ? 66 : 91);
        titleArea = head;
        auto tools = head.withHeight (42).withY (head.getY() + (low ? 4 : 15));
        dots.setBounds (tools.removeFromRight (46));
        tools.removeFromRight (tight ? 8 : 11);
        addSounds.setText (tight ? T ("Ajouter") : T ("Ajouter des sons"));
        addSounds.setBounds (tools.removeFromRight (tight ? 112 : 185));
        titleArea.setRight (addSounds.getX() - 10);
        box = r;
        viewport.setBounds (r.reduced (10, 7));
        const int rowH = Tracks::rowHeight();
        tracks.setSize (viewport.getWidth() - (count * rowH > viewport.getHeight() ? 12 : 0), juce::jmax (viewport.getHeight(), count * rowH));
        emptyAdd.setBounds (box.withSizeKeepingCentre (emptyAdd.getIdealWidth (40), 42).translated (0, 46));

        // Lecture en cours
        auto p = panel.reduced (tight ? 16 : 22, 0);
        auto foot = p.removeFromBottom (low ? 74 : 112);
        end.setBounds (foot.removeFromRight (tight ? 104 : 134).withSizeKeepingCentre (tight ? 104 : 134, 42).translated (0, low ? 0 : -6));
        nextArea = foot.withSizeKeepingCentre (foot.getWidth(), 56).translated (0, low ? 0 : -6);
        footRule = p.getBottom();
        p.removeFromTop (low ? 48 : 63);
        auto sw = p.removeFromBottom (low ? 44 : 74);
        repeat.setBounds (sw.removeFromRight (56).translated (10, 0).withSizeKeepingCentre (56, 44));
        repeatArea = sw;
        mode.setBounds (p.removeFromBottom (low ? 38 : 44));
        p.removeFromBottom (low ? 10 : 22);
        auto keys = p.removeFromBottom (low ? 40 : 44);
        const int w = (keys.getWidth() - 30) / 4;
        for (auto* b : { &previous, &pause, &next, &stop }) { b->setBounds (keys.removeFromLeft (w)); keys.removeFromLeft (10); }
        nameArea = p.removeFromBottom (low ? 42 : 69);
        waveArea = p;
    }

    void paint (juce::Graphics& g) override
    {
        const auto* l = deck.findList (uid);
        if (l == nullptr) return;
        const bool low = getHeight() < 520, on = isCurrent();
        const float x = (float) titleArea.getX() + 4.0f;
        const auto nf = Theme::type (low ? 20.0f : 24.0f, 700);
        Theme::label (g, T ("PLAYLIST"), { x, (float) titleArea.getY() + (low ? 2.0f : 8.0f), 200.0f, 18.0f }, Theme::caps(), Theme::accentText);
        const auto line = juce::Rectangle<float> (x, (float) titleArea.getY() + (low ? 22.0f : 32.0f), (float) titleArea.getWidth() - 4.0f, 34.0f);
        const auto n = soundtext::count (count, "titre", "titres");
        const auto cf = Theme::type (14.0f);
        const float cw = Theme::widthOf (cf, n), nw = juce::jmin (Theme::widthOf (nf, l->name), line.getWidth() - cw - 24.0f);
        Theme::label (g, l->name, line.withWidth (nw + 2.0f), nf, juce::Colours::white);
        Theme::label (g, n, line.withTrimmedLeft (nw + (low ? 18.0f : 38.0f)).translated (0.0f, 3.0f), cf, Theme::sub);

        drawPanel (g, box);
        drawPanel (g, panel);
        if (count == 0)
        {
            const auto e = box.toFloat().withSizeKeepingCentre ((float) box.getWidth() - 40.0f, 60.0f).translated (0.0f, -30.0f);
            Theme::label (g, T ("Cette playlist est vide"), e.withHeight (28.0f), Theme::type (17.0f, 600), Theme::text, juce::Justification::centred);
            Theme::label (g, T ("Ajoute des sons, ou glisse une carte sur son nom à gauche."), e.withTrimmedTop (30.0f).withHeight (24.0f), Theme::type (13.5f), Theme::sub, juce::Justification::centred);
        }

        // À droite : la piste en cours, ou celle qui partirait
        const int shown = on && last.index >= 0 ? last.index : tracks.selected;
        const auto key = juce::isPositiveAndBelow (shown, count) ? l->tracks[(size_t) shown].key : juce::String();
        const auto* e = page.ctx.library.find (key);
        const auto tint = soundColour (key);
        const float px = (float) panel.getX() + (getWidth() < 860 ? 16.0f : 22.0f), pr = (float) panel.getRight() - (getWidth() < 860 ? 16.0f : 22.0f);
        icons::draw (g, icons::Ui::level, { px, (float) panel.getY() + (low ? 15.0f : 22.0f), 18.0f, 18.0f }, Theme::accentText);
        Theme::label (g, ! on ? T ("Prête à jouer") : last.paused ? T ("En pause") : last.loading ? T ("Préparation…") : T ("Lecture en cours"),
                      { px + 31.0f, (float) panel.getY() + (low ? 9.0f : 16.0f), pr - px - 31.0f, 30.0f }, Theme::type (low ? 16.0f : 18.0f, 600), juce::Colours::white);

        const auto wa = waveArea.toFloat();
        if (wa.getHeight() > 20.0f)
        {
            g.setGradientFill (juce::ColourGradient (Theme::panel.interpolatedWith (tint, 0.19f), wa.getX(), wa.getY(), Theme::panel.interpolatedWith (tint, 0.12f).interpolatedWith (Theme::accent, 0.06f), wa.getRight(), wa.getBottom(), false));
            g.fillRoundedRectangle (wa, 11.0f);
            if (e != nullptr && e->data != nullptr)
            {
                const auto in = wa.reduced (20.0f, wa.getHeight() * 0.24f);
                const float at = on ? last.position : 0.0f, mx = in.getX() + in.getWidth() * at;
                drawBars (g, e->data->wave, in, tint, on ? at : 2.0f, 0.0f, 1.0f, tint.withMultipliedAlpha (0.42f), 5.0f);
                if (on && at > 0.0f) { g.setColour (juce::Colour (0xffc9ccd8)); g.fillRect (mx - 1.0f, wa.getY() + 14.0f, 1.5f, wa.getHeight() - 28.0f); }
            }
            else Theme::label (g, count == 0 ? juce::String() : e == nullptr ? T ("Fichier introuvable") : e->failed ? T ("Fichier illisible") : T ("Chargement…"), wa, Theme::type (13.0f), e == nullptr ? Theme::orange : Theme::sub, juce::Justification::centred);
        }
        const double total = on && last.total > 0.0 ? last.total : e != nullptr && e->data != nullptr ? e->options.heardSeconds (e->data->lengthSeconds()) : 0.0;
        const auto time = soundtext::clock (on ? last.seconds : 0.0) + "  /  " + soundtext::clock (total);
        const auto tf = Theme::type (13.0f);
        const auto na = nameArea.toFloat();
        if (count > 0)
        {
            Theme::label (g, time, na, tf, Theme::sub, juce::Justification::centredRight);
            Theme::label (g, nameOf (key), na.withTrimmedRight (Theme::widthOf (tf, time) + 14.0f), Theme::type (low ? 17.0f : 21.0f, 700), juce::Colours::white);
        }
        Theme::label (g, T ("Répéter la liste"), repeatArea.toFloat(), Theme::type (15.0f, 600), Theme::text);
        Theme::rule (g, px, pr, (float) footRule);
        const auto f = nextArea.toFloat();
        const bool shuffled = l->shuffle;
        const auto what = ! on ? soundtext::count (count, "titre", "titres") : last.next >= 0 && last.next < count ? nameOf (l->tracks[(size_t) last.next].key)
                        : l->repeat && count > 0 ? (shuffled ? T ("Au hasard") : nameOf (l->tracks[0].key)) : T ("Fin de la playlist");
        Theme::label (g, on ? T ("À suivre") : T ("Dans cette playlist"), f.withHeight (22.0f), tf, Theme::sub);
        Theme::label (g, what, f.withTrimmedTop (26.0f).withTrimmedRight (10.0f), Theme::type (low ? 15.0f : 17.0f, 600), Theme::text);
    }

    /** Choisir des sons à ajouter. */
    void pick()
    {
        juce::Component::SafePointer<PlaylistView> safe (this);
        const auto to = uid;
        Dialog::show (std::make_unique<PickSoundsDialog> (page.ctx, T ("Ajouter des sons"), juce::StringArray(),
            [] (int n) { return n == 0 ? T ("Ajouter") : T ("Ajouter ") + soundtext::count (n, "son", "sons"); },
            [safe, to] (juce::StringArray keys) { if (safe != nullptr) { safe->deck.addTracks (to, keys); safe->page.applyFilter(); } }));
    }

    void remove (int i)
    {
        const auto* l = deck.findList (uid);
        if (l == nullptr || ! juce::isPositiveAndBelow (i, (int) l->tracks.size())) return;
        const auto u = uid;
        const auto key = deck.removeTrack (uid, i);
        page.applyFilter();
        juce::Component::SafePointer<SoundboardPage> safe (&page);
        page.ctx.offer (T ("« ") + nameOf (key) + T (" » a quitté la playlist."), T ("Annuler"), [safe, u, key, i] { if (safe != nullptr) { safe->ctx.deck.addTracks (u, { key }, i); safe->applyFilter(); } });
    }

private:
    bool isCurrent() const { return last.uid == uid && uid.isNotEmpty(); }
    juce::String nameOf (const juce::String& key) const
    {
        const auto* e = page.ctx.library.find (key);
        return e != nullptr ? e->displayName : key.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
    }

    /** Les pistes. Glisser une ligne (ou Ctrl + flèches) change l'ordre. */
    struct Tracks : juce::Component, juce::TooltipClient
    {
        explicit Tracks (PlaylistView& v) : view (v)
        {
            setTitle (T ("Pistes de la playlist"));
            setWantsKeyboardFocus (true);
            setMouseClickGrabsKeyboardFocus (true);
        }
        static int rowHeight() { return Theme::bigCards ? 64 : 54; }
        int rowAt (int y) const { const int i = y / rowHeight(); return juce::isPositiveAndBelow (i, view.count) ? i : -1; }

        void paint (juce::Graphics& g) override
        {
            const auto* l = view.deck.findList (view.uid);
            if (l == nullptr) return;
            const int h = rowHeight(), top = g.getClipBounds().getY() / h, bottom = g.getClipBounds().getBottom() / h + 1;
            const float w = (float) getWidth();
            const bool narrow = w < 500.0f, on = view.isCurrent();
            for (int i = juce::jmax (0, top); i < juce::jmin ((int) l->tracks.size(), bottom); ++i)
            {
                const auto& key = l->tracks[(size_t) i].key;
                const auto* e = view.page.ctx.library.find (key);
                const bool now = on && view.last.index == i, next = on && view.last.next == i, missing = e == nullptr || e->failed;
                auto r = juce::Rectangle<float> (0.0f, (float) (i * h), w, (float) h);
                if (dragging && i == selected) r = r.translated (0.0f, 0.0f);
                const auto cell = r.reduced (0.0f, 3.0f);
                if (now) { g.setColour (Theme::selected); g.fillRoundedRectangle (cell, 9.0f); }
                else if (i == hover || i == selected) { g.setColour (Theme::panel2); g.fillRoundedRectangle (cell, 9.0f); }
                if (i == selected && ring && hasKeyboardFocus (false)) { g.setColour (Theme::focus); g.drawRoundedRectangle (cell.reduced (1.0f), 9.0f, 2.0f); }
                if (i > 0 && ! now && ! (on && view.last.index == i - 1)) Theme::rule (g, 8.0f, w - 9.0f, r.getY());
                const float cy = r.getCentreY(), k = narrow ? 0.72f : 1.0f;
                const auto ink = missing ? Theme::orange : now ? Theme::accentText : Theme::sub;
                icons::draw (g, icons::Ui::drag, { 19.0f * k - 9.0f, cy - 9.0f, 18.0f, 18.0f }, i == hover ? Theme::text : Theme::sub);
                Theme::label (g, juce::String (i + 1).paddedLeft ('0', 2), { 42.0f * k, cy - 10.0f, 30.0f, 20.0f }, Theme::type (13.0f, 600), ink);
                const auto icon = juce::Rectangle<float> (83.0f * k, cy - 9.0f, 18.0f, 18.0f);
                if (missing) icons::draw (g, icons::Ui::warning, icon, Theme::orange);
                else if (now && ! view.last.paused) icons::draw (g, icons::Ui::level, icon, Theme::accentText);
                else icons::draw (g, icons::Ui::play, icon.reduced (2.0f), i == hover && hoverPlay ? juce::Colours::white : Theme::sub);

                const auto df = Theme::type (14.0f, 500);
                const auto length = e != nullptr && e->data != nullptr ? soundtext::clock (e->options.heardSeconds (e->data->lengthSeconds())) : missing ? T ("—") : juce::String();
                Theme::label (g, length, { w - 120.0f, cy - 11.0f, 47.0f, 22.0f }, df, Theme::sub, juce::Justification::centredRight);
                icons::draw (g, icons::Ui::more, { w - 37.0f, cy - 9.0f, 18.0f, 18.0f }, i == hover && hoverMore ? juce::Colours::white : Theme::sub);
                const auto state = e == nullptr ? T ("Introuvable") : e->failed ? T ("Illisible") : now ? (view.last.paused ? T ("En pause") : view.last.loading ? T ("Préparation…") : T ("En cours")) : next ? T ("À suivre") : juce::String();
                const auto sf = Theme::type (12.0f, 600);
                const float nameX = 116.0f * k;
                float right = w - 126.0f;
                if (state.isNotEmpty() && ! narrow)
                {
                    const float sw = Theme::widthOf (sf, state) + 2.0f;
                    Theme::label (g, state, { w - 164.0f - sw, cy - 10.0f, sw, 20.0f }, sf, ink, juce::Justification::centredRight);
                    right = w - 176.0f - sw;
                }
                const auto name = juce::Rectangle<float> (nameX, cy - 12.0f, juce::jmax (30.0f, right - nameX), 24.0f);
                const bool under = state.isNotEmpty() && narrow;
                Theme::label (g, view.nameOf (key), under ? name.translated (0.0f, -8.0f) : name, Theme::type (15.0f, 600), now ? juce::Colours::white : missing ? Theme::sub : Theme::text);
                if (under) Theme::label (g, state, name.translated (0.0f, 10.0f), Theme::type (11.5f, 600), ink);
            }
            if (dragging && target >= 0)
            {
                g.setColour (Theme::focus);
                g.fillRoundedRectangle (4.0f, juce::jlimit (0.0f, (float) getHeight() - 3.0f, (float) (target * h) - 1.5f), w - 8.0f, 3.0f, 1.5f);
            }
        }

        void mouseMove (const juce::MouseEvent& e) override { setHover (rowAt (e.y), e.x); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1, 0); }
        void setHover (int i, int x)
        {
            const float k = getWidth() < 500 ? 0.72f : 1.0f;
            const bool p = i >= 0 && x > (int) (70.0f * k) && x < (int) (110.0f * k), m = i >= 0 && x > getWidth() - 50;
            if (i == hover && p == hoverPlay && m == hoverMore) return;
            hover = i; hoverPlay = p; hoverMore = m;
            setMouseCursor (p || m ? juce::MouseCursor::PointingHandCursor : i >= 0 && x < 40 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int i = rowAt (e.y);
            ring = false;
            if (i < 0) return;
            setHover (i, e.x);
            select (i);
            if (e.mods.isPopupMenu() || hoverMore) menu (i);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() || hoverMore || view.count < 2 || e.getDistanceFromDragStart() < 6 || rowAt (e.getMouseDownY()) < 0) return;
            dragging = true;
            target = juce::jlimit (0, view.count, (e.y + rowHeight() / 2) / rowHeight());
            const auto pos = view.viewport.getLocalPoint (this, e.getPosition());
            view.viewport.autoScroll (pos.x, pos.y, 26, 10);
            repaint();
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (dragging)
            {
                const int to = target > selected ? target - 1 : target;
                dragging = false;
                target = -1;
                move (selected, to);
                return;
            }
            if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown()) return;
            if (hoverPlay) start (rowAt (e.y));
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (! hoverPlay && ! hoverMore) start (rowAt (e.y)); }

        void start (int i)
        {
            const auto* l = view.deck.findList (view.uid);
            if (l == nullptr || ! juce::isPositiveAndBelow (i, (int) l->tracks.size())) return;
            if (view.page.ctx.library.find (l->tracks[(size_t) i].key) == nullptr) { view.page.locateSound (l->tracks[(size_t) i].key); return; }
            if (view.isCurrent() && view.last.index == i) view.deck.togglePause(); else view.deck.playList (view.uid, i);
        }
        void move (int from, int to)
        {
            if (from == to || ! juce::isPositiveAndBelow (to, view.count)) { repaint(); return; }
            view.deck.moveTrack (view.uid, from, to);
            select (to);
            view.sync();
            repaint();
        }
        void select (int i) { selected = i; reveal (i); view.repaint(); }
        void reveal (int i)
        {
            const int h = rowHeight(), y = i * h;
            auto& vp = view.viewport;
            if (y < vp.getViewPositionY()) vp.setViewPosition (0, y);
            else if (y + h > vp.getViewPositionY() + vp.getHeight()) vp.setViewPosition (0, y + h - vp.getHeight());
        }
        bool keyPressed (const juce::KeyPress& k) override
        {
            const int dir = k.isKeyCode (juce::KeyPress::downKey) ? 1 : k.isKeyCode (juce::KeyPress::upKey) ? -1 : 0;
            ring = true;
            if (dir != 0)
            {
                if (k.getModifiers().isCtrlDown()) move (selected, selected + dir);
                else if (juce::isPositiveAndBelow (selected + dir, view.count)) select (selected + dir);
                return true;
            }
            if (k.isKeyCode (juce::KeyPress::returnKey)) { start (selected); return true; }
            if (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey)) { view.remove (selected); return true; }
            if (k.isKeyCode (juce::KeyPress::F10Key) && k.getModifiers().isShiftDown()) { menu (selected); return true; }
            return false;
        }
        void focusGained (FocusChangeType t) override { ring = t == focusChangedByTabKey; repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
        juce::String getTooltip() override
        {
            const auto* l = view.deck.findList (view.uid);
            if (l == nullptr || ! juce::isPositiveAndBelow (hover, (int) l->tracks.size())) return {};
            return hoverPlay ? T ("Lire à partir d'ici") : view.page.ctx.library.find (l->tracks[(size_t) hover].key) == nullptr ? T ("Fichier introuvable : clique sur le triangle pour le localiser") : juce::String();
        }
        void menu (int i)
        {
            const auto* l = view.deck.findList (view.uid);
            if (l == nullptr || ! juce::isPositiveAndBelow (i, (int) l->tracks.size())) return;
            const auto key = l->tracks[(size_t) i].key;
            const bool there = view.page.ctx.library.find (key) != nullptr;
            juce::PopupMenu m;
            m.addSectionHeader (view.nameOf (key));
            if (there) { m.addItem (1, T ("Lire à partir d'ici")); m.addItem (2, T ("Écouter au casque")); }
            else m.addItem (3, T ("Localiser le fichier…"));
            m.addSeparator();
            m.addItem (4, T ("Monter"), i > 0);
            m.addItem (5, T ("Descendre"), i + 1 < view.count);
            if (there) m.addItem (6, T ("Voir dans la bibliothèque"));
            m.addSeparator();
            m.addItem (7, T ("Retirer de la playlist"));
            juce::Component::SafePointer<Tracks> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, i, key] (int r)
            {
                if (safe == nullptr) return;
                auto& v = safe->view;
                if (r == 1) safe->start (i);
                if (r == 2) v.deck.togglePreview (key);
                if (r == 3) v.page.locateSound (key);
                if (r == 4) safe->move (i, i - 1);
                if (r == 5) safe->move (i, i + 1);
                if (r == 6) { auto& p = v.page; p.open (key.containsChar ('/') ? key.upToLastOccurrenceOf ("/", false, false) : juce::String()); p.select (key); p.grid->showKey (key, false); }
                if (r == 7) v.remove (i);
            });
        }
        PlaylistView& view;
        int selected = 0, hover = -1, target = -1;
        bool hoverPlay = false, hoverMore = false, dragging = false, ring = false;      // ring : contour du clavier
    };

    SoundboardPage& page;
    Deck& deck;
    juce::String uid;
    int count = 0, footRule = 0;
    Deck::ListState last;
    Tracks tracks;
    juce::Viewport viewport;
    FlatButton addSounds { T ("Ajouter des sons"), icons::Ui::plus, Look::primary }, dots { {}, icons::Ui::more };
    FlatButton previous { {}, icons::Ui::chevronLeft }, pause { {}, icons::Ui::play, Look::primary }, next { {}, icons::Ui::chevronRight }, stop { {}, icons::Ui::stop }, end { T ("Arrêter"), icons::Ui::stop };
    FlatButton emptyAdd { T ("Ajouter des sons"), icons::Ui::plus };
    ListComboBox mode;
    Switch repeat { T ("Répéter la liste") };
    juce::Rectangle<int> titleArea, box, panel, waveArea, nameArea, repeatArea, nextArea;
};

//==============================================================================
void SoundboardPage::KeyedButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const float hov = anim::follow (*this, "hov", over || down ? 1.0f : 0.0f, 90.0f);
    const auto r = getLocalBounds().toFloat();
    if (look != Look::ghost || hov > 0.0f) { g.setColour (look == Look::off ? Theme::off.fill : Theme::panel2.withAlpha (hov)); g.fillRoundedRectangle (r, 9.0f); }
    const auto ink = look == Look::off ? Theme::off.text : Theme::sub.interpolatedWith (juce::Colours::white, hov);
    icons::draw (g, icon, { 6.0f, r.getCentreY() - 8.5f, 17.0f, 17.0f }, ink);
    const auto f = Theme::type (13.0f, 600);
    Theme::label (g, text, r.withTrimmedLeft (35.0f), f, ink);
    if (pill.isNotEmpty()) drawKeyPill (g, pill, r.withTrimmedLeft (35.0f + Theme::widthOf (f, text) + 15.0f), juce::Justification::centredLeft, 12.0f, 22.0f);
}

SoundboardPage::SoundboardPage (AppContext& c)
    : ctx (c), volume (T ("Volume du son"), {}, {}, volume300::format, Theme::accentText, 0.5f), tuning (c)
{
    auto& deck = ctx.deck;
    juce::ignoreUnused (deck);

    //--- Bibliothèque
    library = std::make_unique<Library> (*this);
    libraryViewport.setViewedComponent (library.get(), false);
    libraryViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (libraryViewport);
    packButton.setFontSize (13.0f);
    packButton.setHelp (T ("Ajoute des sons, des réglages et des listes envoyés par un pote (.voixpack)"));
    packButton.onClick = [this] { choosePack(); };
    addAndMakeVisible (packButton);

    //--- Outils
    search.onTextChange = [this] { scheduleFilter(); };
    search.onReturnKey = [this] { if (! keys.isEmpty()) { const auto k = keys[0]; select (k); ctx.deck.toggle (k); } };      // Entrée : joue le premier résultat
    search.onEscapeKey = [this] { if (auto* p = getParentComponent()) p->grabKeyboardFocus(); };
    addAndMakeVisible (search);
    add.setFontSize (13.0f);
    add.setHelp (T ("Ajouter des fichiers (mp3, wav, ogg, flac, m4a, vidéos…). Tu peux aussi les glisser dans la fenêtre."), T ("Ajouter un son"));
    add.onClick = [this] { chooseFiles(); };
    record.setHelp (T ("Enregistrer ma voix (30 s au plus)"));
    record.getProperties().set ("noClickSound", true);
    record.onClick = [this] { toggleRecording(); };
    options.setHelp (T ("Paramètres de lecture"));
    options.onClick = [this] { openOptions(); };
    more.setHelp (T ("Plus d'options"));
    more.onClick = [this]
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        m.addItem (1, recording ? T ("Terminer l'enregistrement") : T ("Enregistrer ma voix"));
        m.addItem (2, T ("Paramètres de lecture…"));
        m.addSeparator();
        m.addItem (3, T ("Nouveau dossier…"));
        m.addItem (4, T ("Nouvelle playlist…"));
        m.addItem (5, T ("Importer un pack…"));
        m.addSeparator();
        m.addItem (6, T ("Ouvrir le dossier des sons"));
        juce::Component::SafePointer<SoundboardPage> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (more), [safe] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->toggleRecording();
            if (r == 2) safe->openOptions();
            if (r == 3) safe->askNewFolder();
            if (r == 4) safe->askNewList();
            if (r == 5) safe->choosePack();
            if (r == 6) safe->ctx.library.getFolder().startAsProcess();
        });
    };
    for (auto* b : { &add, &record, &options, &more }) { b->setRadius (10.0f); addAndMakeVisible (*b); }
    shuffle.setHelp (T ("Jouer un son au hasard parmi ceux-ci"));
    shuffle.onClick = [this] { ctx.deck.playRandom (getSoundsHere()); };
    addAndMakeVisible (shuffle);
    sort.addItem (T ("Par nom"), 1);
    sort.addItem (T ("Plus récents"), 2);
    sort.addItem (T ("Ordre manuel"), 3);
    sort.setTitle (T ("Trier les sons"));
    sort.setTooltip (T ("Ordre manuel : fais glisser les cartes où tu veux"));
    sort.setSelectedId (juce::jlimit (0, 2, ctx.settings.getInt ("sb.order", 0)) + 1, juce::dontSendNotification);
    sort.onChange = [this] { ctx.settings.set ("sb.order", sort.getSelectedId() - 1); applyFilter(); };
    addAndMakeVisible (sort);

    //--- Sons
    grid = std::make_unique<Grid> (*this);
    gridViewport.setViewedComponent (grid.get(), false);
    gridViewport.setScrollBarsShown (true, false);
    gridViewport.onScroll = [this] { grid->fill(); };
    addAndMakeVisible (gridViewport);
    addChildComponent (emptyButton);
    stopAll.setFontSize (13.0f);
    stopAll.onClick = [this] { ctx.run (actions::stopAll); };
    addAndMakeVisible (stopAll);
    active.onClick = [this]
    {
        if (recording) toggleRecording();
        else if (ctx.deck.getActivity().canStop()) showActive (active.getScreenBounds());
        else KeyDialog::open (ctx.hotkeys, actions::stopAll, [this] { ctx.saveHotkeys(); });
    };
    addAndMakeVisible (active);

    //--- Son choisi
    star.onClick = [this] { if (auto* e = ctx.library.find (selectedKey)) setFavourite (selectedKey, ! e->favourite); };
    dots.setHelp (T ("Renommer, image, ajouter à une liste, déplacer…"));
    dots.onClick = [this] { showSoundMenu (selectedKey, dots); };
    wave.setTooltip (T ("Fais glisser les deux barres pour ne garder qu'une partie. Double-clic : tout le son."));
    wave.onChange = [this] (const SoundOptions& o, bool finished)
    {
        auto* e = ctx.library.find (selectedKey);
        if (e == nullptr) return;
        e->options.start = o.start;
        e->options.end = o.end;
        ctx.deck.optionsChanged (selectedKey);
        if (finished) refreshInspector(); else repaint (panel);
    };
    play.onClick = [this] { ctx.deck.toggle (selectedKey); };
    listen.onClick = [this] { ctx.deck.togglePreview (selectedKey); };
    loop.setHelp (T ("Lire en boucle"));
    loop.onClick = [this]
    {
        auto* e = ctx.library.find (selectedKey);
        if (e == nullptr) return;
        e->options.loop = ! e->options.loop;
        ctx.deck.optionsChanged (selectedKey);
        refreshInspector();
        grid->refresh();
    };
    for (auto* b : { &play, &listen }) b->setFontSize (13.0f);
    for (auto* b : { &play, &listen, &loop }) b->getProperties().set ("noClickSound", true);
    volume.onChange = [this] (float v)
    {
        auto* e = ctx.library.find (selectedKey);
        if (e == nullptr) return;
        e->options.volume = volume300::toGain (v);
        ctx.deck.optionsChanged (selectedKey);
    };
    tuning.onTrim = [this] { Popover::dismiss(); openTrim(); };
    tuning.onChanged = [this] { refreshInspector(); };
    montage.setFontSize (13.0f);
    montage.onClick = [this]
    {
        struct Box : juce::Component
        {
            Box (AppContext& ctx, const juce::String& key, SoundboardPage& p) : panel (ctx)
            {
                panel.show (key);
                panel.inPopover = true;
                panel.onTrim = [&p] { Popover::dismiss(); p.openTrim(); };
                panel.onChanged = [&p] { p.refreshInspector(); };
                addAndMakeVisible (panel);
                setSize (320, TuningPanel::preferredHeight + 32);
            }
            void paint (juce::Graphics& g) override { Theme::card (g, getLocalBounds().toFloat(), 14.0f, Theme::panel, Theme::line); }
            void resized() override { panel.setBounds (getLocalBounds().reduced (20, 14)); }
            TuningPanel panel;
        };
        Popover::show (*getParentComponent(), std::make_unique<Box> (ctx, selectedKey, *this), montage.getScreenBounds());
    };
    for (auto* child : std::initializer_list<juce::Component*> { &star, &dots, &wave, &play, &listen, &loop, &volume, &tuning, &montage }) addAndMakeVisible (child);

    list = std::make_unique<PlaylistView> (*this);
    addChildComponent (*list);

    ctx.library.onSoundLoaded = [this] { grid->refreshWaves(); refreshInspector(); };
    ctx.library.onFolderChanged = [this] { refreshAfterRescan(); };
    place = ctx.settings.getString ("sb.folder");
    reload();
}

SoundboardPage::~SoundboardPage()
{
    ctx.library.onSoundLoaded = nullptr;
    ctx.library.onFolderChanged = nullptr;
    gridViewport.onScroll = nullptr;
    gridViewport.setViewedComponent (nullptr, false);
    libraryViewport.setViewedComponent (nullptr, false);
}

//==============================================================================
void SoundboardPage::reload() { ctx.library.rescan(); refreshAfterRescan(); }

void SoundboardPage::refreshAfterRescan()
{
    for (auto& e : ctx.library.getEntries()) Deck::load (ctx.settings, e);
    if (place.isNotEmpty() && ! isSpecial (place) && ! ctx.library.getFolders().contains (place)) place.clear();
    if (isListOpen() && ctx.deck.findList (place.substring (kList.length())) == nullptr) place.clear();
    applyFilter();
}

bool SoundboardPage::isListOpen() const { return place.startsWith (kList); }

juce::StringArray SoundboardPage::getSoundsHere() const
{
    if (! isListOpen() && ! keys.isEmpty()) return keys;
    juce::StringArray all;
    for (auto& e : ctx.library.getEntries()) all.add (e.key);
    return all;
}

void SoundboardPage::open (const juce::String& p)
{
    if (p == place) return;
    place = p;
    ctx.settings.set ("sb.folder", place);
    applyFilter();
    gridViewport.setViewPosition (0, 0);
    resized();
}

void SoundboardPage::show (const juce::String& p)
{
    const bool known = p.isEmpty() || isSpecial (p) || ctx.library.getFolders().contains (p);
    place = known ? p : juce::String();
    if (isListOpen() && ctx.deck.findList (place.substring (kList.length())) == nullptr) place.clear();
    applyFilter();
    resized();
    refreshInspector();
}

void SoundboardPage::scheduleFilter()
{
    // On attend une petite pause dans la frappe avant de chercher (grosse bibliothèque = plus d'attente)
    const int token = ++filterToken;
    juce::Component::SafePointer<SoundboardPage> safe (this);
    juce::Timer::callAfterDelay (ctx.library.getEntries().size() > 300 ? 140 : 40, [safe, token] { if (safe != nullptr && safe->filterToken == token) safe->applyFilter(); });
}

void SoundboardPage::applyFilter()
{
    auto& lib = ctx.library;
    auto& entries = lib.getEntries();
    juce::StringArray bound;
    for (auto& [a, k] : ctx.hotkeys.getAll()) if (a.startsWith ("sb.play.")) bound.add (a.substring (8));
    const auto missing = ctx.deck.findMissing (bound);
    auto recent = ctx.deck.getRecent();
    for (int i = recent.size(); --i >= 0;) if (lib.find (recent[i]) == nullptr) recent.remove (i);

    // Bibliothèque
    using Row = Library::Row;
    std::vector<Row> rows;
    int favourites = 0;
    for (auto& e : entries) favourites += e.favourite ? 1 : 0;
    rows.push_back ({ Row::special, {}, T ("Tous les sons"), (int) entries.size(), 0, icons::Ui::grid });
    rows.push_back ({ Row::special, kFavourites, T ("Favoris"), favourites, 0, icons::Ui::star });
    rows.push_back ({ Row::special, kRecent, T ("Récents"), -1, 0, icons::Ui::history });
    rows.push_back ({ Row::special, kMost, T ("Souvent joués"), -1, 0, icons::Ui::trend });
    rows.push_back ({ Row::folderHead, ":h1", T ("DOSSIERS") });
    for (auto& f : lib.getFolders())
        rows.push_back ({ Row::folder, f, f.fromLastOccurrenceOf ("/", false, false), lib.countIn (f), f.retainCharacters ("/").length(), icons::Ui::folder });
    rows.push_back ({ Row::listHead, ":h2", T ("PLAYLISTS") });
    for (auto& l : ctx.deck.getLists()) rows.push_back ({ Row::list, kList + l.uid, l.name, (int) l.tracks.size(), 0, icons::Ui::list });
    library->setRows (std::move (rows), place);

    list->setVisible (isListOpen());
    if (isListOpen()) list->show (place.substring (kList.length()));

    // Sons à afficher
    const auto query = soundsearch::normalise (search.getText());
    const auto prepared = soundsearch::prepareQuery (query);
    const int order = juce::jlimit (0, 2, sort.getSelectedId() - 1);
    std::vector<std::pair<float, const SoundEntry*>> shown;
    const auto rankOf = [] (const juce::StringArray& l) { std::map<juce::String, int> m; for (int i = 0; i < l.size(); ++i) m[l[i]] = i; return m; };
    const auto recentRank = place == kRecent ? rankOf (recent) : std::map<juce::String, int>();
    const auto manualRank = order == manual ? rankOf (ctx.deck.getManualOrder()) : std::map<juce::String, int>();
    for (auto& e : entries)
    {
        const bool here = place == kFavourites ? e.favourite : place == kRecent ? recentRank.count (e.key) > 0 : place == kMost ? ctx.deck.getPlays (e.key) > 0 : SoundLibrary::isInFolder (e, isSpecial (place) ? juce::String() : place);
        if (! here) continue;
        if (query.isNotEmpty())
        {
            const float s = soundsearch::score (prepared, e.index);
            if (s >= soundsearch::kMinScore) shown.push_back ({ s, &e });
        }
        else shown.push_back ({ place == kMost ? (float) ctx.deck.getPlays (e.key) : place == kRecent ? (float) -recentRank.at (e.key) : 0.0f, &e });
    }
    if (query.isNotEmpty() || place == kMost || place == kRecent) std::stable_sort (shown.begin(), shown.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    else if (order == newest) std::stable_sort (shown.begin(), shown.end(), [] (auto& a, auto& b) { return a.second->modified > b.second->modified; });
    else if (order == manual)
        std::stable_sort (shown.begin(), shown.end(), [&] (auto& a, auto& b)
        {
            const auto x = manualRank.find (a.second->key), y = manualRank.find (b.second->key);
            return (x != manualRank.end() ? x->second : 1 << 30) < (y != manualRank.end() ? y->second : 1 << 30);
        });
    if (place == kMost && shown.size() > (size_t) kMostPlayed) shown.resize ((size_t) kMostPlayed);

    keys.clear();
    keys.ensureStorageAllocated ((int) shown.size());
    for (auto& p : shown) keys.add (p.second->key);
    // sons dont le fichier a disparu : à leur place, avec leurs réglages, le temps de le retrouver
    if (query.isEmpty() && (place.isEmpty() || place == kFavourites || ! isSpecial (place)))
        for (auto& k : missing)
            if (place.isEmpty() || (place == kFavourites ? ctx.settings.getBool (Deck::settingKey (k, "fav"), false) : k.startsWith (place + "/"))) keys.add (k);

    shownCount = (int) shown.size();
    title = place.isEmpty() ? T ("Tous les sons") : place == kFavourites ? T ("Favoris") : place == kRecent ? T ("Récents") : place == kMost ? T ("Souvent joués")
          : isListOpen() ? juce::String() : place.fromLastOccurrenceOf ("/", false, false);
    if (query.isNotEmpty()) title = T ("Résultats");

    // Rien à afficher : on dit quoi faire
    emptyTitle = emptyText = {};
    emptyButton.setVisible (false);
    if (keys.isEmpty() && ! isListOpen())
    {
        auto offer = [this] (const juce::String& t, std::function<void()> fn) { emptyButton.setText (t); emptyButton.onClick = std::move (fn); emptyButton.setVisible (true); };
        if (query.isNotEmpty())
        {
            emptyTitle = T ("Aucun son pour « ") + search.getText().trim() + T (" »");
            offer (T ("Effacer la recherche"), [this] { search.clear(); applyFilter(); });
        }
        else if (entries.empty())
        {
            emptyTitle = T ("Glisse tes sons ici");
            emptyText = T ("Des fichiers (mp3, wav, ogg, flac, m4a, vidéos…) ou un dossier entier. Chaque sous-dossier devient une catégorie.");
            offer (T ("Ajouter un son"), [this] { chooseFiles(); });
        }
        else if (place == kFavourites) { emptyTitle = T ("Pas encore de favori"); emptyText = T ("Clique sur l'étoile d'un son pour le retrouver ici."); offer (T ("Voir tous les sons"), [this] { open ({}); }); }
        else if (place == kRecent || place == kMost)
        {
            emptyTitle = T ("Rien de joué pour l'instant");
            emptyText = ctx.deck.keepsHistory() ? T ("Les sons que tu joues dans l'appel apparaîtront ici.") : T ("L'historique est coupé dans les paramètres de lecture.");
            offer (T ("Voir tous les sons"), [this] { open ({}); });
        }
        else { emptyTitle = T ("Ce dossier est vide"); emptyText = T ("Glisse des sons dans la fenêtre pour les ranger ici."); offer (T ("Ajouter un son"), [this] { chooseFiles(); }); }
    }

    // Le son choisi doit faire partie de ce qui est affiché (sinon : le premier)
    if (! keys.contains (selectedKey) || query.isNotEmpty()) selectedKey = keys.isEmpty() ? juce::String() : keys[0];
    hotkeyVersion = ctx.hotkeys.getVersion();
    grid->setItems (keys);
    refreshInspector();
    resized();
    const auto row = library->getSelectedRange();
    const auto seen = libraryViewport.getViewArea().getVerticalRange();
    if (! row.isEmpty() && ! seen.contains (row)) libraryViewport.setViewPosition (0, row.getStart() < seen.getStart() ? row.getStart() - 8 : row.getEnd() + 8 - seen.getLength());
    repaint();
}

SoundCard::State SoundboardPage::stateOf (const juce::String& key) const
{
    SoundCard::State s;
    s.key = key;
    const auto* e = ctx.library.find (key);
    s.missing = e == nullptr;
    s.name = e != nullptr ? e->displayName : key.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
    s.hotkey = keyText (ctx.hotkeys.getBinding (Deck::playAction (key)).displayParts());
    s.colour = soundColour (key);
    s.image = ctx.deck.getImage (key);
    s.selected = key == selectedKey;
    s.blocked = ctx.engine.gate.has (CallGate::silence);
    s.favourite = e != nullptr ? e->favourite : ctx.settings.getBool (Deck::settingKey (key, "fav"), false);
    if (e != nullptr) { s.loop = e->options.loop; s.failed = e->failed; }
    s.loading = ctx.deck.isPreparing (key, Deck::Where::call);
    s.loadingPrivately = ctx.deck.isPreparing (key, Deck::Where::headphones);
    if (const auto it = playing.find (key); it != playing.end())
    {
        s.call = it->second.call;
        s.headphones = it->second.headphones;
        s.where = it->second.where;
    }
    return s;
}

void SoundboardPage::select (const juce::String& key)
{
    if (selectedKey == key) return;
    selectedKey = key;
    grid->refresh();
    refreshInspector();
}

void SoundboardPage::refreshInspector()
{
    const auto* e = ctx.library.find (selectedKey);
    const bool has = e != nullptr && ! isListOpen();
    for (auto* c : std::initializer_list<juce::Component*> { &star, &wave, &play, &listen, &loop, &volume }) c->setVisible (has);
    dots.setVisible (selectedKey.isNotEmpty() && ! isListOpen());
    tuning.setVisible (has && ! shortPanel);
    montage.setVisible (has && shortPanel);
    if (e == nullptr) { repaint (panel); return; }
    if (e->data == nullptr && ! e->failed) ctx.deck.loadSoon (selectedKey);            // prêt à partir dès le clic sur ▶
    star.setIcon (e->favourite ? icons::Ui::starFilled : icons::Ui::star);
    star.setIconColour (e->favourite ? Theme::orange : juce::Colour());
    star.setHelp (e->favourite ? T ("Retirer des favoris") : T ("Ajouter aux favoris"));
    wave.setSound (e->data, e->options, Theme::accentText, e->failed);
    volume.setValue (volume300::toSlider (e->options.volume));
    loop.setLook (e->options.loop ? Look::chosen : Look::normal);
    loop.setHelp (e->options.loop ? T ("Lecture en boucle activée") : T ("Lire en boucle"));
    tuning.show (selectedKey);
    repaint (panel);
}

//==============================================================================
void SoundboardPage::visibilityChanged() { if (isVisible()) ctx.library.checkForChangesAsync(); }

void SoundboardPage::sync()
{
    ++tick;
    // Nouveaux fichiers dans le dossier (vérifié toutes les ~3 s, en arrière-plan)
    if (isVisible() && --rescanCountdown <= 0) { rescanCountdown = 90; ctx.library.checkForChangesAsync(); }

    if (recording)
    {
        auto& eng = ctx.engine;
        if (eng.getVoiceTestState() == AudioEngine::testReady) finishRecording();
        else if (eng.getVoiceTestState() == AudioEngine::testIdle || ! eng.isInputRunning()) { eng.cancelVoiceTest(); recording = false; }      // micro débranché…
    }
    const bool open = ctx.engine.gate.read().voiceOpen();
    record.setEnabled (recording || open);
    record.setHelp (recording ? T ("Terminer l'enregistrement") : open ? T ("Enregistrer ma voix (30 s au plus)") : T ("Rouvre ton micro pour t'enregistrer"), T ("Enregistrer ma voix"));
    record.setLook (recording ? Look::off : Look::normal);
    record.setIcon (recording ? icons::Ui::stop : icons::Ui::record);

    // États de lecture
    playing.clear();
    auto note = [this] (const std::vector<SoundPlayer::Playing>& l, bool call)
    {
        for (auto& p : l)
        {
            auto& s = playing[p.key];
            if ((call ? s.call : s.headphones) >= 0.0f) continue;                // (superposé : on montre le dernier lancé)
            (call ? s.call : s.headphones) = p.progress;
            if (call || s.call < 0.0f) s.where = p.position;
        }
    };
    note (ctx.engine.sounds.getPlayingSnapshot(), true);
    note (ctx.engine.uiSounds.preview.getPlayingSnapshot(), false);
    const auto act = ctx.deck.getActivity();
    const bool silent = ctx.engine.gate.has (CallGate::silence);
    const bool busy = act.canStop() || silent || ctx.deck.isTuning (selectedKey), newKeys = ctx.hotkeys.getVersion() != hotkeyVersion;
    if (! isVisible() && ! newKeys) return;

    // Pied de la grille
    const auto key = ctx.hotkeys.getBinding (actions::stopAll);
    const auto text = recording ? T ("Enregistrement  ") + soundtext::clock (ctx.engine.getVoiceTestProgress() * 30.0f) + T ("  ·  Terminer")
                    : act.playing > 0 ? soundtext::count (act.playing, "son en cours", "sons en cours")
                    : act.waiting > 0 ? T ("Préparation…") : act.previews > 0 ? T ("Écoute privée") : act.listOn ? T ("Playlist en pause")
                    : key.isValid() ? T ("Arrêter les sons") : T ("Attribuer une touche d'arrêt");
    const auto pill = recording ? juce::String() : keyText (key.displayParts());
    if (active.getText() != text || active.pill != pill)
    {
        active.setText (text);
        active.pill = pill;
        active.setIcon (recording ? icons::Ui::record : act.canStop() ? icons::Ui::level : icons::Ui::keyboard);
        active.setHelp (recording ? T ("Terminer l'enregistrement") : act.canStop() ? T ("Voir les sons en cours et les arrêter un par un") : T ("Changer la touche qui arrête tous les sons"));
        active.setLook (recording ? Look::off : Look::ghost);
        resized();
    }
    if (silent != stopAll.getProperties().contains ("silent")) { if (silent) stopAll.getProperties().set ("silent", true); else stopAll.getProperties().remove ("silent"); resized(); repaint(); }

    if (busy || wasBusy || newKeys)
    {
        hotkeyVersion = ctx.hotkeys.getVersion();
        grid->refresh();
        const auto it = playing.find (selectedKey);
        const bool on = it != playing.end() && it->second.call >= 0.0f, priv = it != playing.end() && it->second.headphones >= 0.0f;
        const bool prep = ctx.deck.isPreparing (selectedKey, Deck::Where::call);
        wave.setPosition (on || priv ? it->second.where : -1.0f, ! on);
        play.setText (on ? T ("Arrêter") : prep ? T ("Annuler") : T ("Jouer"));
        play.setIcon (on ? icons::Ui::stop : prep ? icons::Ui::clock : icons::Ui::play);
        play.setEnabled (on || ! silent);
        play.setHelp (silent && ! on ? T ("Silence général : rien ne part dans l'appel") : on ? T ("Arrêter ce son") : T ("Jouer dans l'appel"));
        listen.setText (priv ? T ("Arrêter") : T ("Écouter"));
        listen.setIcon (priv ? icons::Ui::stop : icons::Ui::headphones);
        listen.setLook (priv ? Look::own : Look::normal);
        listen.setHelp (T ("Au casque seulement : les autres n'entendent rien"));
        if (tick % 5 == 0 || ! busy) tuning.repaint();
    }
    wasBusy = busy;
    library->setPlaying (ctx.deck.getListState().uid);
    if (isListOpen()) list->sync();
}

//==============================================================================
void SoundboardPage::paint (juce::Graphics& g)
{
    drawPanel (g, libraryPanel);
    if (isListOpen()) return;
    drawPanel (g, panel);

    const bool tight = getWidth() < 1100;
    const auto tf = Theme::type (tight ? 18.0f : 20.0f, 700);
    Theme::label (g, title, titleArea.toFloat(), tf, Theme::text);
    Theme::label (g, juce::String (shownCount), titleArea.toFloat().withTrimmedLeft (juce::jmin (Theme::widthOf (tf, title), (float) titleArea.getWidth() - 40.0f) + 14.0f).translated (0.0f, 1.0f), Theme::type (13.0f, 600), Theme::dim);

    if (ctx.engine.gate.has (CallGate::silence))
    {
        const auto r = footArea.toFloat().withSizeKeepingCentre ((float) footArea.getWidth(), 40.0f);
        Theme::card (g, r, 9.0f, juce::Colour (0xff351d28), juce::Colour (0xff673246));
        icons::draw (g, icons::Ui::mute, { r.getX() + 13.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f }, Theme::rose);
        Theme::label (g, T ("Silence général  ·  Seule l'écoute au casque est disponible."), r.withTrimmedLeft (40.0f).withTrimmedRight (10.0f), Theme::type (13.0f, 600), Theme::rose);
    }
    if (keys.isEmpty())
    {
        const auto r = emptyArea.toFloat();
        icons::draw (g, search.isEmpty() ? icons::Ui::empty : icons::Ui::search, r.withHeight (50.0f).withSizeKeepingCentre (38.0f, 38.0f), Theme::dim);
        Theme::label (g, emptyTitle, r.withTrimmedTop (60.0f).withHeight (26.0f), Theme::type (17.0f, 600), Theme::text, juce::Justification::centred);
        Theme::paragraph (g, emptyText, r.withTrimmedTop (90.0f).withHeight (46.0f).withSizeKeepingCentre (juce::jmin (430.0f, r.getWidth() - 20.0f), 46.0f), Theme::type (13.5f), Theme::sub, juce::Justification::centredTop, 3, 1.0f);
    }

    // Son choisi
    const float x = (float) panel.getX() + (shortPanel ? 16.0f : 20.0f), right = (float) panel.getRight() - (shortPanel ? 16.0f : 20.0f), y = (float) panel.getY();
    const auto* e = ctx.library.find (selectedKey);
    if (selectedKey.isEmpty()) { Theme::label (g, T ("Choisis un son pour voir ses réglages."), panel.toFloat(), Theme::type (14.0f), Theme::dim, juce::Justification::centred); return; }
    const auto name = e != nullptr ? e->displayName : selectedKey.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
    float tx = x;
    if (const auto img = ctx.deck.getImage (selectedKey); img.isValid())
    {
        juce::Graphics::ScopedSaveState ss (g);
        const auto t = juce::Rectangle<float> (x, y + 16.0f, 44.0f, 44.0f);
        juce::Path clip;
        clip.addRoundedRectangle (t, 10.0f);
        g.reduceClipRegion (clip);
        g.drawImage (img, t);
        tx += 56.0f;
    }
    Theme::label (g, name, { tx, y + 16.0f, right - tx - 78.0f, 28.0f }, Theme::type (21.0f, 700), juce::Colours::white);
    if (e == nullptr)
    {
        Theme::label (g, T ("Fichier introuvable"), { tx, y + 46.0f, right - tx, 20.0f }, Theme::type (13.0f), Theme::orange);
        Theme::paragraph (g, T ("Son raccourci, son image et ses réglages sont gardés. Clique sur « Localiser le fichier » sur sa carte pour le retrouver."), juce::Rectangle<float> (x, y + 84.0f, right - x, 60.0f), Theme::type (13.5f), Theme::sub, juce::Justification::topLeft, 3, 1.0f);
        return;
    }
    const double len = e->data != nullptr ? e->data->lengthSeconds() : 0.0;
    const auto sub = soundtext::folder (e->folder) + (len > 0.0 ? "  /  " + soundtext::seconds (len) : juce::String());
    const auto sf = Theme::type (13.0f);
    Theme::label (g, sub, { tx, y + 46.0f, right - tx - 80.0f, 20.0f }, sf, Theme::dim);
    if (e->options.isModified())
    {
        const auto f = Theme::type (11.0f, 600);
        const float w = Theme::widthOf (f, T ("Modifié")) + 20.0f;
        const auto pill = juce::Rectangle<float> (juce::jmin (right - w, tx + Theme::widthOf (sf, sub) + 18.0f), y + 43.0f, w, 24.0f);
        g.setColour (Theme::panel.interpolatedWith (Theme::accentText, 0.14f));
        g.fillRoundedRectangle (pill, 12.0f);
        Theme::label (g, T ("Modifié"), pill, f, Theme::accentText, juce::Justification::centred);
    }
    // Sous la forme d'onde : début, durée entendue, fin
    if (len > 0.0)
    {
        const auto r = juce::Rectangle<float> (x, (float) wave.getBottom() + 6.0f, right - x, 20.0f);
        const auto& o = e->options;
        Theme::label (g, soundtext::seconds (o.start * len), r, Theme::type (12.0f), Theme::dim);
        Theme::label (g, soundtext::seconds (o.end * len), r, Theme::type (12.0f), Theme::dim, juce::Justification::centredRight);
        Theme::label (g, (o.isTrimmed() ? T ("Sélection  ") : T ("Durée  ")) + soundtext::seconds (o.heardSeconds (len)), r, Theme::type (12.0f, 600), Theme::accentText, juce::Justification::centred);
    }
}

void SoundboardPage::paintOverChildren (juce::Graphics& g)
{
    if (dragHint.isEmpty()) return;
    const auto f = Theme::type (13.0f, 600);
    const auto r = footArea.toFloat().withSizeKeepingCentre (juce::jmin ((float) footArea.getWidth(), Theme::widthOf (f, dragHint) + 60.0f), 38.0f);
    Theme::card (g, r, 10.0f, Theme::selected, Theme::selectedEdge);
    Theme::label (g, dragHint, r, f, Theme::accentText, juce::Justification::centred);
}

void SoundboardPage::resized()
{
    const int W = getWidth(), H = getHeight();
    if (W <= 0 || H <= 0) return;
    const bool tight = W < 1100;
    shortPanel = tight || H < 556;
    const int margin = tight ? 16 : 24, gap = tight ? 14 : 20;
    auto r = getLocalBounds().reduced (margin, 0).withTrimmedTop (tight ? 16 : 24).withTrimmedBottom (tight ? 16 : 20);
    const float t = juce::jlimit (0.0f, 1.0f, (float) (W - 960) / 320.0f);
    const float tp = Theme::bigCards ? t : juce::jlimit (0.0f, 1.0f, (float) (W - 1180) / 100.0f);       // petites cartes : le panneau de droite cède la place
    const int inner = r.getWidth();
    libraryPanel = r.removeFromLeft (W >= 1280 ? juce::jlimit (200, 232, juce::roundToInt ((float) inner * 0.1688f)) : juce::roundToInt (172.0f + 36.0f * t));
    r.removeFromLeft (gap);

    // Bibliothèque
    {
        auto l = libraryPanel.reduced (tight ? 9 : 10, 8);
        packButton.setVisible (! tight);
        if (! tight) { packButton.setBounds (l.removeFromBottom (47).withHeight (40).reduced (4, 0)); l.removeFromBottom (8); }
        libraryViewport.setBounds (l);
        library->placeRows (tight);
        library->setSize (l.getWidth() - (library->getIdealHeight() > l.getHeight() ? 11 : 0), library->getIdealHeight());
    }
    if (isListOpen()) { list->setBounds (r); }
    for (auto* child : std::initializer_list<juce::Component*> { &search, &add, &shuffle, &gridViewport, &stopAll, &active }) child->setVisible (! isListOpen());
    record.setVisible (! tight && ! isListOpen());
    options.setVisible (! isListOpen());
    more.setVisible (tight && ! isListOpen());
    sort.setVisible (! tight && ! isListOpen());
    const int panelW = W >= 1280 ? juce::jlimit (344, 420, juce::roundToInt ((float) inner * 0.3052f)) : juce::roundToInt (292.0f + 84.0f * tp);
    panel = r.removeFromRight (panelW);
    r.removeFromRight (gap);

    // Outils
    auto top = r.removeFromTop (42);
    if (tight)
    {
        more.setBounds (top.removeFromRight (44));
        top.removeFromRight (8);
        add.setText ({});
        add.setBounds (top.removeFromRight (44));
        top.removeFromRight (9);
    }
    else
    {
        options.setBounds (top.removeFromRight (42));
        top.removeFromRight (10);
        record.setBounds (top.removeFromRight (42));
        top.removeFromRight (8);
        add.setText (T ("Ajouter un son"));
        add.setBounds (top.removeFromRight (142));
        top.removeFromRight (10);
    }
    search.setBounds (top);
    r.removeFromTop (tight ? 17 : 18);
    auto line = r.removeFromTop (36);
    if (tight) { options.setBounds (line.removeFromRight (42).withSizeKeepingCentre (40, 36)); options.setLook (Look::ghost); line.removeFromRight (14); }
    else       { options.setLook (Look::normal); sort.setBounds (line.removeFromRight (162)); line.removeFromRight (6); }
    shuffle.setBounds (line.removeFromRight (42).withSizeKeepingCentre (40, 36));
    titleArea = line;
    r.removeFromTop (tight ? 17 : 16);

    // Pied : ce qui joue, et l'arrêt
    footArea = r.removeFromBottom (tight ? 41 : 40).withHeight (tight ? 32 : 40);
    const bool silent = ctx.engine.gate.has (CallGate::silence);
    stopAll.setVisible (! isListOpen() && ! silent);
    active.setVisible (! isListOpen() && ! silent);
    {
        auto f = footArea.withSizeKeepingCentre (footArea.getWidth(), tight ? 32 : 34);
        stopAll.setText (tight ? T ("Arrêter") : T ("Arrêter les sons"));
        stopAll.setBounds (f.removeFromRight (tight ? 100 : 157));
        f.removeFromRight (10);
        active.setBounds (f.withWidth (juce::jmin (f.getWidth(), active.idealWidth())).translated (-6, 0));
    }
    r.removeFromBottom (tight ? 9 : 16);
    gridViewport.setBounds (r.withWidth (r.getWidth() + 14));
    emptyArea = r.withTrimmedTop (juce::jmin (70, r.getHeight() / 6)).withHeight (200);
    emptyButton.setBounds (emptyArea.withTrimmedTop (148).withHeight (40).withSizeKeepingCentre (emptyButton.getIdealWidth (36), 40));
    grid->layout();

    // Son choisi
    // Fenêtre un peu basse : tout reste là, resserré (l'onde d'abord)
    const float loose = shortPanel ? 0.0f : juce::jlimit (0.0f, 1.0f, (float) (panel.getHeight() - 508) / 62.0f);
    auto mix = [loose] (int low, int normal) { return low + juce::roundToInt ((float) (normal - low) * loose); };
    auto p = panel.reduced (shortPanel ? 16 : 20, 0);
    dots.setBounds (panel.getRight() - 50, panel.getY() + 10, 40, 40);
    star.setBounds (panel.getRight() - 88, panel.getY() + 10, 40, 40);
    p.removeFromTop (75);
    wave.setBounds (p.removeFromTop (shortPanel ? 62 : mix (50, 84)));
    p.removeFromTop (shortPanel ? 36 : mix (32, 36));
    auto row = p.removeFromTop (40);
    loop.setBounds (row.removeFromRight (42));
    row.removeFromRight (8);
    play.setBounds (row.removeFromLeft ((row.getWidth() - 8) / 2));
    row.removeFromLeft (8);
    listen.setBounds (row);
    p.removeFromTop (shortPanel ? 17 : mix (10, 14));
    volume.setBounds (p.removeFromTop (46));
    p.removeFromTop (shortPanel ? 10 : mix (8, 12));
    montage.setBounds (p.withHeight (36));
    tuning.setBounds (p.withHeight (mix (TuningPanel::preferredHeight - 16, TuningPanel::preferredHeight)));
    const auto* e = ctx.library.find (selectedKey);
    tuning.setVisible (e != nullptr && ! isListOpen() && ! shortPanel);
    montage.setVisible (e != nullptr && ! isListOpen() && shortPanel);
}

//==============================================================================
// Ajout de sons et de packs

void SoundboardPage::importFiles (const juce::StringArray& all, const juce::String& targetFolder)
{
    juce::StringArray paths;
    juce::File pack;
    for (auto& p : all) if (p.endsWithIgnoreCase (packs::extension)) pack = juce::File (p); else paths.add (p);
    if (pack != juce::File()) openPack (pack);
    if (paths.isEmpty()) return;
    addFiles (paths, isSpecial (targetFolder) ? juce::String() : targetFolder, false);
}

void SoundboardPage::addFiles (const juce::StringArray& paths, const juce::String& target, bool keepTwins)
{
    bool slow = paths.size() > 3;                       // une vidéo ou un dossier peut prendre quelques secondes : on le dit
    for (auto& p : paths) slow = slow || juce::File (p).hasFileExtension ("mp4;m4v;mov;webm") || juce::File (p).isDirectory();
    if (slow) ctx.notify (T ("Ajout en cours…"), false);
    juce::Component::SafePointer<SoundboardPage> safe (this);
    ctx.library.importFilesAsync (paths, target, keepTwins, [safe, target] (SoundLibrary::Import r)
    {
        if (safe == nullptr) return;
        auto& self = *safe;
        if (r.tooMany > 0)
        {
            self.ctx.notify (juce::String (r.tooMany) + T (" fichiers d'un coup, c'est trop (500 fichiers et 2 Go au plus). Choisis un dossier plus petit."), true);
            return;
        }
        if (! r.added.isEmpty())
        {
            const auto first = r.added[0];
            self.search.setText ({}, false);
            self.open (first.containsChar ('/') ? first.upToLastOccurrenceOf ("/", false, false) : juce::String());
            self.applyFilter();
            self.select (first);
            self.grid->showKey (first, false);
            uisound::play (UiSound::toggleOn);
        }
        juce::StringArray parts;
        if (! r.added.isEmpty()) parts.add (soundtext::count (r.added.size(), "son ajouté", "sons ajoutés"));
        if (! r.twins.isEmpty()) parts.add (soundtext::count (r.twins.size(), "déjà présent", "déjà présents"));
        if (! r.unreadable.isEmpty()) parts.add (soundtext::count (r.unreadable.size(), "illisible", "illisibles"));
        if (! r.ignored.isEmpty()) parts.add (soundtext::count (r.ignored.size(), "fichier ignoré", "fichiers ignorés"));
        if (parts.isEmpty()) { self.ctx.notify (T ("Rien à ajouter ici."), true); return; }
        const auto text = parts.joinIntoString (", ") + ".";
        if (parts.size() == 1 && ! r.added.isEmpty()) { self.ctx.notify (T ("Ajouté dans « ") + soundtext::folder (target) + T (" » : ") + text, false); return; }
        self.ctx.offer (text, T ("Voir le détail"), [safe, r, target]
        {
            Dialog::show (std::make_unique<ImportReportDialog> (r, [safe, r, target] { if (safe != nullptr) safe->addFiles (r.twinPaths, target, true); }));
        });
    });
}

void SoundboardPage::chooseFiles()
{
    const auto saved = ctx.settings.getString ("sb.importDir");
    auto dir = juce::File::isAbsolutePath (saved) ? juce::File (saved) : juce::File();
    if (! dir.isDirectory()) dir = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
    chooser = std::make_unique<juce::FileChooser> (T ("Choisis des sons à ajouter"), dir, SoundLibrary::supportedWildcard());
    juce::Component::SafePointer<SoundboardPage> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        juce::StringArray paths;
        for (auto& f : fc.getResults()) paths.add (f.getFullPathName());
        if (paths.isEmpty()) return;
        safe->ctx.settings.set ("sb.importDir", juce::File (paths[0]).getParentDirectory().getFullPathName());
        safe->importFiles (paths, safe->place);
    });
}

void SoundboardPage::choosePack()
{
    chooser = std::make_unique<juce::FileChooser> (T ("Choisis un pack de sons"), juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"), juce::String ("*") + packs::extension);
    juce::Component::SafePointer<SoundboardPage> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult() != juce::File()) safe->openPack (fc.getResult());
    });
}

void SoundboardPage::openPack (const juce::File& f)
{
    juce::Component::SafePointer<SoundboardPage> safe (this);
    ImportPackDialog::open (ctx, f, [safe] (juce::StringArray newKeys, juce::StringArray lists)
    {
        if (safe == nullptr) return;
        safe->search.setText ({}, false);
        if (! lists.isEmpty()) safe->open (kList + lists[0]);
        else if (! newKeys.isEmpty())
        {
            const auto k = newKeys[0];
            safe->open (k.containsChar ('/') ? k.upToLastOccurrenceOf ("/", false, false) : juce::String());
            safe->select (k);
        }
        safe->applyFilter();
    });
}

void SoundboardPage::exportPack (packs::Export e)
{
    if (! e.lists.isEmpty()) { Dialog::show (std::make_unique<ExportPackDialog> (ctx, std::move (e))); return; }
    // Une sélection ou un dossier : on montre ce qui part, et on peut en changer
    juce::Component::SafePointer<SoundboardPage> safe (this);
    const auto name = e.name;
    Dialog::show (std::make_unique<PickSoundsDialog> (ctx, T ("Sons du pack"), e.keys,
        [] (int n) { return n == 0 ? T ("Continuer") : T ("Continuer avec ") + soundtext::count (n, "son", "sons"); },
        [safe, name] (juce::StringArray chosen)
        {
            if (safe == nullptr) return;
            packs::Export x;
            x.name = name;
            x.keys = chosen;
            Dialog::show (std::make_unique<ExportPackDialog> (safe->ctx, x));
        }));
}

juce::String SoundboardPage::dropFolderAt (juce::Point<int> screenPos) const
{
    const auto here = isSpecial (place) ? juce::String() : place;
    return libraryViewport.getLocalBounds().contains (libraryViewport.getLocalPoint (nullptr, screenPos)) ? library->folderAt (library->getLocalPoint (nullptr, screenPos).y, here) : here;
}

void SoundboardPage::showDropTarget (const juce::String& folderPath, bool isActive) { library->setDropFolder (folderPath, isActive); }

void SoundboardPage::showActive (juce::Rectangle<int> anchor) { ActiveSounds::open (*getParentComponent(), ctx, anchor); }

//==============================================================================
// Enregistrer sa voix

void SoundboardPage::toggleRecording()
{
    auto& eng = ctx.engine;
    if (recording) { eng.finishVoiceTest(); return; }
    if (! eng.isMainRunning() || ! eng.isInputRunning()) { ctx.notify (T ("Le micro n'est pas ouvert. Choisis-le dans Réglages."), true); return; }
    if (eng.getVoiceTestState() == AudioEngine::testRecording) { ctx.notify (T ("Un test de voix est déjà en cours."), true); return; }
    if (! eng.startVoiceTest (30.0, AudioEngine::Recorder::soundboard)) { ctx.notify (T ("Rouvre ton micro pour t'enregistrer."), true); return; }
    uisound::play (UiSound::toggleOn, 0.8f);
    recording = true;
}

void SoundboardPage::finishRecording()
{
    recording = false;
    auto& eng = ctx.engine;
    const auto folder = T ("Mes enregistrements");
    const auto file = ctx.library.getFolder().getChildFile (folder).getNonexistentChildFile (T ("Voix ") + juce::Time::getCurrentTime().formatted ("%d-%m %Hh%M"), ".wav");
    const bool cut = eng.wasRecordingCut();
    if (! eng.takeVoiceRecording() || ! eng.saveVoiceRecording (file))
    {
        ctx.notify (cut ? T ("Enregistrement arrêté : ton micro a été coupé.") : T ("Rien n'a été enregistré : je n'ai entendu que du silence."), true);
        return;
    }
    reload();
    search.setText ({}, false);
    open (folder);
    applyFilter();
    const auto key = folder + "/" + file.getFileName();
    select (key);
    grid->showKey (key, false);
    uisound::play (UiSound::toggleOn);
    juce::Component::SafePointer<SoundboardPage> safe (this);
    ctx.offer (T ("Enregistré dans « ") + folder + T (" ».") + (cut ? T (" (arrêté par la coupure du micro)") : juce::String()), T ("Renommer"), [safe, key] { if (safe != nullptr) safe->askRename (key); });
}

//==============================================================================
// Menus : son, dossier, playlist

void SoundboardPage::setFavourite (const juce::String& key, bool fav)
{
    auto* e = ctx.library.find (key);
    if (e == nullptr) return;
    e->favourite = fav;
    Deck::save (ctx.settings, *e);
    uisound::play (fav ? UiSound::toggleOn : UiSound::toggleOff, 0.7f);
    const auto pos = gridViewport.getViewPosition();
    const auto was = selectedKey;
    applyFilter();
    if (keys.contains (was)) selectedKey = was;
    gridViewport.setViewPosition (pos);
    grid->refresh();
    refreshInspector();
}

void SoundboardPage::askRename (const juce::String& key)
{
    auto* e = ctx.library.find (key);
    if (e == nullptr) return;
    juce::Component::SafePointer<SoundboardPage> safe (this);
    NamePrompt::show (*this, T ("Renommer le son"), e->file.getFileNameWithoutExtension(), T ("Renommer"), [safe, key] (juce::String name)
    {
        if (safe == nullptr) return;
        safe->ctx.deck.stop (key);
        juce::String newKey;
        const auto r = safe->ctx.library.rename (key, name, newKey);
        if (r.failed()) { safe->ctx.notify (r.getErrorMessage(), true); return; }
        safe->ctx.deck.keyChanged (key, newKey);
        if (safe->selectedKey == key) safe->selectedKey = newKey;
        safe->refreshAfterRescan();
    });
}

void SoundboardPage::askNewFolder (std::function<void (juce::String)> then)
{
    juce::Component::SafePointer<SoundboardPage> safe (this);
    NamePrompt::show (*this, T ("Nouveau dossier"), T ("Nouveau dossier"), T ("Créer"), [safe, then] (juce::String name)
    {
        if (safe == nullptr) return;
        const auto clean = packs::safeName (name);
        if (clean.isEmpty()) return;
        const auto dir = safe->ctx.library.getFolder().getChildFile (clean);
        if (dir.createDirectory().failed()) { safe->ctx.notify (T ("Impossible de créer ce dossier."), true); return; }
        if (then) { then (clean); return; }
        safe->reload();
        safe->ctx.notify (T ("Dossier « ") + clean + T (" » prêt : glisse des sons dedans."), false);
    });
}

void SoundboardPage::askNewList (const juce::StringArray& withKeys)
{
    juce::Component::SafePointer<SoundboardPage> safe (this);
    NamePrompt::show (*this, T ("Nouvelle playlist"), T ("Ma playlist"), T ("Créer"), [safe, withKeys] (juce::String name)
    {
        if (safe == nullptr) return;
        const auto uid = safe->ctx.deck.createList (name, withKeys);
        safe->open (kList + uid);
        safe->applyFilter();
    });
}

void SoundboardPage::moveSound (const juce::String& key, const juce::String& folderPath)
{
    const auto* e = ctx.library.find (key);
    if (e == nullptr || e->folder == folderPath) return;
    const auto from = e->folder;
    ctx.deck.stop (key);
    juce::String newKey;
    const auto r = ctx.library.moveTo (key, folderPath, newKey);
    if (r.failed()) { ctx.notify (r.getErrorMessage(), true); return; }
    ctx.deck.keyChanged (key, newKey);
    if (selectedKey == key) selectedKey = newKey;
    refreshAfterRescan();
    juce::Component::SafePointer<SoundboardPage> safe (this);
    ctx.offer (T ("Rangé dans « ") + soundtext::folder (folderPath) + T (" »."), T ("Annuler"), [safe, newKey, from] { if (safe != nullptr) safe->moveSound (newKey, from); });
}

void SoundboardPage::deleteSound (const juce::String& key)
{
    const auto* e = ctx.library.find (key);
    if (e == nullptr) return;
    int lists = 0;
    for (auto& l : ctx.deck.getLists()) for (auto& t : l.tracks) if (t.key == key) { ++lists; break; }
    juce::String more2;
    if (ctx.hotkeys.getBinding (Deck::playAction (key)).isValid()) more2 << T (" Sa touche se libère.");
    if (lists > 0) more2 << T (" Il quitte ") << soundtext::count (lists, "playlist", "playlists") << ".";
    juce::Component::SafePointer<SoundboardPage> safe (this);
    AskDialog::ask (T ("Supprimer « ") + e->displayName + T (" » ?"), T ("Le fichier part dans la corbeille de Windows.") + more2,
                    { { T ("Supprimer"), Look::primary, [safe, key]
                      {
                          if (safe == nullptr) return;
                          auto& self = *safe;
                          self.ctx.deck.stop (key);
                          const auto r = self.ctx.library.trash (key);
                          if (r.failed()) { self.ctx.notify (r.getErrorMessage(), true); return; }
                          self.ctx.deck.forget (key);
                          self.refreshAfterRescan();
                          self.ctx.notify (T ("Le son est dans la corbeille de Windows."), false);
                      } },
                      { T ("Annuler"), Look::normal, nullptr } }, icons::Ui::trash);
}

/** Le fichier d'un son a disparu : on lui en redonne un, sans rien perdre (touche, image, réglages, playlists). */
void SoundboardPage::locateSound (const juce::String& key)
{
    const auto name = key.fromLastOccurrenceOf ("/", false, false), folder = key.containsChar ('/') ? key.upToLastOccurrenceOf ("/", false, false) : juce::String();
    chooser = std::make_unique<juce::FileChooser> (T ("Où est « ") + name + T (" » ?"), ctx.library.getFolder(), SoundLibrary::supportedWildcard());
    juce::Component::SafePointer<SoundboardPage> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, key, folder] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (safe == nullptr || f == juce::File()) return;
        safe->relink (key, f);
    });
}

void SoundboardPage::relink (const juce::String& key, const juce::File& f)
{
    const auto root = ctx.library.getFolder();
    const auto folder = key.containsChar ('/') ? key.upToLastOccurrenceOf ("/", false, false) : juce::String();
    if (! SoundLibrary::isSupportedFile (f)) { ctx.notify (T ("Ce fichier n'est pas un son."), true); return; }
    auto here = f;
    if (! f.isAChildOf (root))                              // ailleurs sur le PC : on en range une copie
    {
        const auto dir = folder.isEmpty() ? root : root.getChildFile (folder);
        here = dir.getChildFile (f.getFileName());
        if (here.exists() && ! here.hasIdenticalContentTo (f)) here = here.getNonexistentSibling();
        if (dir.createDirectory().failed() || (! here.exists() && ! f.copyFileTo (here))) { ctx.notify (T ("Impossible de copier ce fichier."), true); return; }
    }
    ctx.library.rescan();
    const auto found = here.getRelativePathFrom (root).replaceCharacter ('\\', '/');
    ctx.deck.keyChanged (key, found);
    // Même déménagement pour ses voisins (un dossier renommé dans l'Explorateur, par exemple)
    int others = 0;
    const auto newFolder = found.containsChar ('/') ? found.upToLastOccurrenceOf ("/", false, false) : juce::String();
    juce::StringArray bound;
    for (auto& [a, k] : ctx.hotkeys.getAll()) if (a.startsWith ("sb.play.")) bound.add (a.substring (8));
    if (newFolder != folder)
        for (auto& k : ctx.deck.findMissing (bound))
        {
            if ((k.containsChar ('/') ? k.upToLastOccurrenceOf ("/", false, false) : juce::String()) != folder) continue;
            const auto candidate = (newFolder.isEmpty() ? juce::String() : newFolder + "/") + k.fromLastOccurrenceOf ("/", false, false);
            if (ctx.library.find (candidate) != nullptr) { ctx.deck.keyChanged (k, candidate); ++others; }
        }
    if (selectedKey == key) selectedKey = found;
    refreshAfterRescan();
    ctx.notify (T ("Retrouvé, avec ses réglages.") + (others > 0 ? T (" Et ") + soundtext::count (others, "voisin aussi.", "voisins aussi.") : juce::String()), false);
}

/** Pose une image sur un son (ou la retire). */
void SoundboardPage::chooseImage (const juce::String& key)
{
    juce::Component::SafePointer<SoundboardPage> safe (this);
    CropDialog::choose (*this, ctx, [safe, key] (juce::Image img, juce::Rectangle<float> crop)
    {
        if (safe == nullptr) return;
        if (! safe->ctx.deck.setImage (key, img, crop)) safe->ctx.notify (T ("Impossible d'enregistrer cette image."), true);
        safe->grid->refresh();
        safe->repaint (safe->panel);
    });
}

void SoundboardPage::showSoundMenu (const juce::String& key, juce::Component& target)
{
    juce::ignoreUnused (target);
    if (key.isEmpty()) return;
    const auto* e = ctx.library.find (key);
    enum { play1 = 1, listen1, rename, image, noImage, hotkey, share, reveal, resetAll, remove, newFolder, newList, locate, forget, moveBase = 1000, listBase = 5000 };
    juce::PopupMenu m, move, add2;
    const auto name = e != nullptr ? e->displayName : key.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false);
    const auto folders = ctx.library.getFolders();
    m.addSectionHeader (name);
    if (e == nullptr)
    {
        m.addItem (locate, T ("Localiser le fichier…"));
        m.addSeparator();
        m.addItem (forget, T ("Retirer de la soundboard"));
    }
    else
    {
        const bool on = ctx.engine.sounds.isPlaying (key);
        m.addItem (play1, on ? T ("Arrêter") : T ("Jouer dans l'appel"), on || ! ctx.engine.gate.has (CallGate::silence));
        m.addItem (listen1, T ("Écouter au casque"));
        m.addSeparator();
        for (size_t i = 0; i < ctx.deck.getLists().size(); ++i) add2.addItem (listBase + (int) i, ctx.deck.getLists()[i].name);
        if (! ctx.deck.getLists().empty()) add2.addSeparator();
        add2.addItem (newList, T ("Nouvelle playlist…"));
        m.addSubMenu (T ("Ajouter à une playlist"), add2);
        move.addItem (moveBase, T ("Sans dossier"), e->folder.isNotEmpty(), e->folder.isEmpty());
        for (int i = 0; i < folders.size(); ++i) move.addItem (moveBase + 1 + i, soundtext::folder (folders[i]), folders[i] != e->folder, folders[i] == e->folder);
        move.addSeparator();
        move.addItem (newFolder, T ("Nouveau dossier…"));
        m.addSubMenu (T ("Ranger dans"), move);
        m.addSeparator();
        m.addItem (rename, T ("Renommer…"));
        const bool hasImage = ctx.deck.getImage (key).isValid();
        m.addItem (image, hasImage ? T ("Changer l'image…") : T ("Mettre une image…"));
        if (hasImage) m.addItem (noImage, T ("Retirer l'image"));
        m.addItem (hotkey, T ("Attribuer une touche…"));
        m.addItem (resetAll, T ("Rétablir ses réglages"), ! e->options.isDefault());
        m.addSeparator();
        m.addItem (share, T ("Partager en pack…"));
        m.addItem (reveal, T ("Montrer dans l'Explorateur"));
        m.addItem (remove, T ("Supprimer…"));
    }
    juce::Component::SafePointer<SoundboardPage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, key, folders, name] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto& deck = self.ctx.deck;
        auto* entry = self.ctx.library.find (key);
        if (r == locate) { self.locateSound (key); return; }
        if (r == forget)
        {
            AskDialog::ask (T ("Retirer « ") + name + T (" » ?"), T ("Son fichier a déjà disparu. Sa touche, son image et ses réglages seront oubliés."),
                            { { T ("Retirer"), Look::primary, [safe, key] { if (safe != nullptr) { safe->ctx.deck.forget (key); safe->applyFilter(); } } }, { T ("Annuler"), Look::normal, nullptr } }, icons::Ui::trash);
            return;
        }
        if (entry == nullptr) return;
        if (r >= listBase)
        {
            const auto& lists = deck.getLists();
            if (r - listBase >= (int) lists.size()) return;
            const auto uid = lists[(size_t) (r - listBase)].uid, listName = lists[(size_t) (r - listBase)].name;
            deck.addTracks (uid, { key });
            const int at = (int) deck.findList (uid)->tracks.size() - 1;
            self.applyFilter();
            self.ctx.offer (T ("Ajouté à « ") + listName + T (" »."), T ("Annuler"), [safe, uid, at] { if (safe != nullptr) { safe->ctx.deck.removeTrack (uid, at); safe->applyFilter(); } });
            return;
        }
        if (r >= moveBase) { self.moveSound (key, r == moveBase ? juce::String() : folders[r - moveBase - 1]); return; }
        switch (r)
        {
            case play1:     deck.toggle (key); break;
            case listen1:   deck.togglePreview (key); break;
            case rename:    self.askRename (key); break;
            case image:     self.chooseImage (key); break;
            case noImage:   deck.setImage (key, {}, {}); self.grid->refresh(); self.repaint(); break;
            case hotkey:    KeyDialog::open (self.ctx.hotkeys, Deck::playAction (key), [safe] { if (safe != nullptr) safe->ctx.saveHotkeys(); }); break;
            case reveal:    entry->file.revealToUser(); break;
            case remove:    self.deleteSound (key); break;
            case newFolder: self.askNewFolder ([safe, key] (juce::String f) { if (safe != nullptr) safe->moveSound (key, f); }); break;
            case newList:   self.askNewList ({ key }); break;
            case share:     { packs::Export x; x.name = name; x.keys = { key }; self.exportPack (x); break; }
            case resetAll:
            {
                const auto before = entry->options;
                entry->options = {};
                deck.optionsChanged (key);
                self.select (key);
                self.refreshInspector();
                self.grid->refresh();
                self.ctx.offer (T ("Réglages rétablis."), T ("Annuler"), [safe, key, before]
                {
                    if (safe == nullptr) return;
                    if (auto* back = safe->ctx.library.find (key)) { back->options = before; safe->ctx.deck.optionsChanged (key); safe->refreshInspector(); safe->grid->refresh(); }
                });
                break;
            }
            default: break;
        }
    });
}

void SoundboardPage::showFolderMenu (const juce::String& folderPath, juce::Component&)
{
    juce::PopupMenu m;
    m.addSectionHeader (soundtext::folder (folderPath));
    m.addItem (1, T ("Ouvrir dans l'Explorateur"));
    m.addItem (2, T ("Renommer…"));
    m.addItem (3, T ("Partager en pack…"), ctx.library.countIn (folderPath) > 0);
    m.addItem (4, T ("En faire une playlist"), ctx.library.countIn (folderPath) > 0);
    m.addSeparator();
    m.addItem (5, T ("Supprimer…"));
    juce::Component::SafePointer<SoundboardPage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, folderPath] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& self = *safe;
        const auto dir = self.ctx.library.getFolder().getChildFile (folderPath);
        juce::StringArray inside;
        for (auto& e : self.ctx.library.getEntries()) if (SoundLibrary::isInFolder (e, folderPath)) inside.add (e.key);
        if (result == 1) dir.startAsProcess();
        if (result == 2)
            NamePrompt::show (self, T ("Renommer le dossier"), dir.getFileName(), T ("Renommer"), [safe, folderPath] (juce::String n) { if (safe != nullptr) safe->renameFolder (folderPath, n); });
        if (result == 3) { packs::Export x; x.name = dir.getFileName(); x.keys = inside; self.exportPack (x); }
        if (result == 4) { const auto uid = self.ctx.deck.createList (dir.getFileName(), inside); self.open (kList + uid); self.applyFilter(); }
        if (result == 5)
            AskDialog::ask (T ("Supprimer « ") + dir.getFileName() + T (" » ?"),
                            inside.isEmpty() ? T ("Ce dossier est vide.") : soundtext::count (inside.size(), "son part", "sons partent") + T (" dans la corbeille de Windows, avec leurs touches et leurs réglages."),
                            { { T ("Supprimer"), Look::primary, [safe, folderPath, inside]
                              {
                                  if (safe == nullptr) return;
                                  auto& page = *safe;
                                  for (auto& k : inside) page.ctx.deck.stop (k);
                                  if (! page.ctx.library.getFolder().getChildFile (folderPath).moveToTrash()) { page.ctx.notify (T ("Impossible de supprimer ce dossier (ouvert dans une autre appli ?)."), true); return; }
                                  for (auto& k : inside) page.ctx.deck.forget (k);
                                  page.reload();
                                  page.ctx.notify (T ("Le dossier est dans la corbeille de Windows."), false);
                              } },
                              { T ("Annuler"), Look::normal, nullptr } }, icons::Ui::trash);
    });
}

void SoundboardPage::renameFolder (const juce::String& folderPath, const juce::String& newName)
{
    const auto root = ctx.library.getFolder(), dir = root.getChildFile (folderPath);
    const auto clean = packs::safeName (newName);
    if (clean.isEmpty() || clean == dir.getFileName()) return;
    const auto dest = dir.getSiblingFile (clean);
    juce::StringArray inside, bound;
    for (auto& e : ctx.library.getEntries()) if (SoundLibrary::isInFolder (e, folderPath)) inside.add (e.key);
    for (auto& k : inside) ctx.deck.stop (k);
    if ((dest.exists() && ! clean.equalsIgnoreCase (dir.getFileName())) || ! dir.moveFileTo (dest))
    {
        ctx.notify (T ("Impossible de renommer ce dossier : nom déjà pris, ou dossier ouvert ailleurs."), true);
        return;
    }
    const auto renamed = dest.getRelativePathFrom (root).replaceCharacter ('\\', '/');
    for (auto& [a, k] : ctx.hotkeys.getAll()) if (a.startsWith ("sb.play.")) bound.add (a.substring (8));
    for (auto& k : ctx.deck.findMissing (bound)) if (k.startsWith (folderPath + "/")) inside.addIfNotAlreadyThere (k);      // sons absents, mais pas oubliés
    for (auto& k : inside) ctx.deck.keyChanged (k, renamed + k.substring (folderPath.length()));
    if (selectedKey.startsWith (folderPath + "/")) selectedKey = renamed + selectedKey.substring (folderPath.length());
    if (place == folderPath || place.startsWith (folderPath + "/")) { place = renamed + place.substring (folderPath.length()); ctx.settings.set ("sb.folder", place); }
    reload();
}

void SoundboardPage::showListMenu (const juce::String& uid, juce::Component&)
{
    const auto* l = ctx.deck.findList (uid);
    if (l == nullptr) return;
    const bool on = ctx.deck.getListState().uid == uid;
    juce::PopupMenu m;
    m.addSectionHeader (l->name);
    m.addItem (1, on ? T ("Arrêter") : T ("Lire"), on || ! l->tracks.empty());
    m.addSeparator();
    m.addItem (2, T ("Renommer…"));
    m.addItem (3, T ("Dupliquer"));
    m.addItem (4, T ("Attribuer une touche…"));
    m.addItem (5, T ("Partager en pack…"), ! l->tracks.empty());
    m.addSeparator();
    m.addItem (6, T ("Supprimer la playlist"));
    juce::Component::SafePointer<SoundboardPage> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, uid, on] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        auto& deck = self.ctx.deck;
        const auto* list2 = deck.findList (uid);
        if (list2 == nullptr) return;
        if (r == 1) { if (on) deck.stopList(); else deck.playList (uid); }
        if (r == 2) NamePrompt::show (self, T ("Renommer la playlist"), list2->name, T ("Renommer"), [safe, uid] (juce::String n) { if (safe != nullptr) { safe->ctx.deck.renameList (uid, n); safe->applyFilter(); } });
        if (r == 3) { const auto copy = deck.duplicateList (uid); self.open (kList + copy); self.applyFilter(); }
        if (r == 4) KeyDialog::open (self.ctx.hotkeys, actions::playList + uid, [safe] { if (safe != nullptr) safe->ctx.saveHotkeys(); });
        if (r == 5) { packs::Export x; x.name = list2->name; x.lists = { uid }; self.exportPack (x); }
        if (r == 6)
        {
            int at = 0;
            for (size_t i = 0; i < deck.getLists().size(); ++i) if (deck.getLists()[i].uid == uid) at = (int) i;
            const auto action = actions::playList + uid;
            const auto key = self.ctx.hotkeys.getBinding (action);
            const auto gone = deck.removeList (uid);
            if (key.isValid()) { self.ctx.hotkeys.clearBinding (action); self.ctx.saveHotkeys(); }
            if (self.place == kList + uid) self.open ({});
            self.applyFilter();
            self.ctx.offer (T ("Playlist « ") + gone.name + T (" » supprimée. Ses sons sont toujours là."), T ("Annuler"), [safe, gone, at, action, key]
            {
                if (safe == nullptr) return;
                safe->ctx.deck.restoreList (gone, at);
                if (key.isValid() && safe->ctx.hotkeys.findActions (key).isEmpty()) { safe->ctx.hotkeys.setBinding (action, key); safe->ctx.saveHotkeys(); }
                safe->open (kList + gone.uid);
                safe->applyFilter();
            });
        }
    });
}

/** Une carte a été déposée dans la grille : elle prend cette place dans l'ordre manuel. */
void SoundboardPage::dropInGrid (const juce::String& key, int index)
{
    if (! canReorder()) { ctx.notify (T ("L'ordre manuel se règle dans un dossier ou dans « Tous les sons »."), true); return; }
    const int from = keys.indexOf (key);
    if (from < 0 || index == from || index == from + 1) return;
    // La place se prend par rapport aux voisins affichés ; les sons des autres dossiers gardent la leur
    const auto before = index < keys.size() ? keys[index] : juce::String();
    const auto after = keys[juce::jmax (0, index - 1)];
    auto order = ctx.deck.getManualOrder();
    if (sort.getSelectedId() - 1 != manual)                          // premier déplacement : on part de l'ordre qu'on a sous les yeux
        for (auto& k : keys) { order.removeString (k); order.add (k); }
    for (auto& e : ctx.library.getEntries()) order.addIfNotAlreadyThere (e.key);
    order.removeString (key);
    const int at = before.isNotEmpty() ? order.indexOf (before) : order.indexOf (after) + 1;
    order.insert (at, key);
    ctx.deck.setManualOrder (order);
    const int was = sort.getSelectedId();
    if (was - 1 != manual)
    {
        sort.setSelectedId (manual + 1, juce::dontSendNotification);
        ctx.settings.set ("sb.order", (int) manual);
        juce::Component::SafePointer<SoundboardPage> safe (this);
        ctx.offer (T ("Tri « Ordre manuel » activé."), T ("Revenir au tri d'avant"), [safe, was] { if (safe != nullptr) safe->sort.setSelectedId (was, juce::sendNotificationSync); });
    }
    const auto pos = gridViewport.getViewPosition();
    applyFilter();
    selectedKey = key;
    gridViewport.setViewPosition (pos);
    grid->refresh();
    refreshInspector();
}

bool SoundboardPage::canReorder() const
{
    return ! isListOpen() && search.isEmpty() && place != kRecent && place != kMost;
}

void SoundboardPage::openTrim()
{
    if (ctx.library.find (selectedKey) == nullptr) return;
    juce::Component::SafePointer<SoundboardPage> safe (this);
    Dialog::show (std::make_unique<TrimDialog> (ctx, selectedKey, [safe] { if (safe != nullptr) { safe->refreshInspector(); safe->grid->refresh(); } }));
}

void SoundboardPage::openOptions()
{
    juce::Component::SafePointer<SoundboardPage> safe (this);
    Dialog::show (std::make_unique<PlaybackDialog> (ctx, [safe] { if (safe != nullptr) safe->applyFilter(); }));
}
