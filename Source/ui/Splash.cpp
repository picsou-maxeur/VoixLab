#include "Splash.h"
#include "Theme.h"

//==============================================================================
namespace startup
{
    namespace
    {
        struct State
        {
            bool running = false;
            double t0 = 0, last = 0;
            std::function<void (const juce::String&, float)> reporter;
            juce::StringArray lines;
            juce::String lastStage;
        };
        State& state() { static State s; return s; }
    }

    void begin (std::function<void (const juce::String&, float)> reporter)
    {
        auto& s = state();
        s.running = true;
        s.t0 = s.last = juce::Time::getMillisecondCounterHiRes();
        s.reporter = std::move (reporter);
        s.lines.clear();
        s.lastStage = "Lancement";
    }

    bool isRunning() { return state().running; }

    void report (const juce::String& stage, float fraction)
    {
        auto& s = state();
        if (! s.running) return;
        const double now = juce::Time::getMillisecondCounterHiRes();
        s.lines.add (juce::String (juce::roundToInt (now - s.last)).paddedLeft (' ', 6) + " ms  " + s.lastStage);
        s.last = now;
        s.lastStage = stage;
        if (s.reporter) s.reporter (stage, fraction);
    }

    void finish()
    {
        auto& s = state();
        if (! s.running) return;
        report ("fin", 1.0f);
        s.running = false;
        s.reporter = nullptr;

        const double total = juce::Time::getMillisecondCounterHiRes() - s.t0;
        juce::String txt;
        txt << "VoixLab - durée du démarrage (" << juce::Time::getCurrentTime().toString (true, true) << ")\n"
            << "Total : " << juce::roundToInt (total) << " ms\n\n"
            << s.lines.joinIntoString ("\n") << "\n";
        auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                    .getChildFile ("VoixLab").getChildFile ("demarrage.txt");
        f.getParentDirectory().createDirectory();
        f.replaceWithText (txt);
    }
}

//==============================================================================
SplashWindow::SplashWindow (const juce::String& v, bool onDesktop) : version (v)
{
    setName ("VoixLab");
    setOpaque (false);
    setSize (460, 260);
    if (onDesktop)
    {
        addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        toFront (true);
    }
    startMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

SplashWindow::~SplashWindow() { stopTimer(); }

void SplashWindow::setStage (const juce::String& s, float fraction, bool paintNow)
{
    stage = s;
    target = juce::jlimit (0.0f, 1.0f, juce::jmax (target, fraction));
    if (paintNow)
    {
        // le fil de l'interface va rester occupé : on fait avancer la barre d'un coup et on dessine maintenant
        shown = juce::jmax (shown, target - 0.08f);
        repaint();
        if (auto* peer = getPeer())
            peer->performAnyPendingRepaintsNow();
    }
}

void SplashWindow::dismiss (std::function<void()> whenGone)
{
    onGone = std::move (whenGone);
    fading = true;
}

void SplashWindow::timerCallback()
{
    phase += 0.05f;
    shown += (target - shown) * 0.12f;
    if (fading)
    {
        alpha -= 0.09f;
        if (alpha <= 0.0f)
        {
            stopTimer();
            setVisible (false);
            if (auto cb = std::move (onGone)) cb();     // peut nous détruire : plus rien après
            return;
        }
        setAlpha (alpha);
    }
    repaint();
}

void SplashWindow::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float rad = 18.0f;

    // fond
    g.setGradientFill (juce::ColourGradient (Theme::panel, r.getX(), r.getY(), Theme::bg, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, rad);
        g.reduceClipRegion (clip);
        // halo violet / bleu qui dérive doucement
        const float cx = r.getX() + r.getWidth() * (0.25f + 0.08f * std::sin (phase * 0.7f));
        g.setGradientFill (juce::ColourGradient (Theme::accent.withAlpha (0.22f), cx, r.getY(),
                                                 Theme::accent.withAlpha (0.0f), cx + 220.0f, r.getY() + 200.0f, true));
        g.fillRect (r);
        const float cx2 = r.getRight() - r.getWidth() * (0.2f + 0.06f * std::cos (phase * 0.5f));
        g.setGradientFill (juce::ColourGradient (Theme::accent2.withAlpha (0.14f), cx2, r.getBottom(),
                                                 Theme::accent2.withAlpha (0.0f), cx2 - 200.0f, r.getBottom() - 180.0f, true));
        g.fillRect (r);
    }
    g.setColour (Theme::border);
    g.drawRoundedRectangle (r, rad, 1.2f);

    auto content = r.reduced (34.0f, 30.0f);

    // logo : onde sonore animée (même style que l'en-tête)
    auto top = content.removeFromTop (64.0f);
    auto logo = top.removeFromLeft (64.0f);
    Theme::drawGlow (g, logo, 15.0f, Theme::accent, 0.7f, 12.0f);
    g.setGradientFill (juce::ColourGradient (Theme::accent, logo.getX(), logo.getY(), Theme::accent2, logo.getRight(), logo.getBottom(), false));
    g.fillRoundedRectangle (logo, 15.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.25f), logo.getX(), logo.getY(),
                                             juce::Colours::white.withAlpha (0.0f), logo.getX(), logo.getCentreY(), false));
    g.fillRoundedRectangle (logo.reduced (1.0f), 14.0f);
    {
        const float bw = 4.6f, gap = 3.8f;
        float x = logo.getCentreX() - (5 * bw + 4 * gap) * 0.5f;
        g.setColour (juce::Colours::white);
        for (int i = 0; i < 5; ++i)
        {
            const float wob = 0.5f + 0.5f * std::sin (phase * 3.2f * (1.0f + 0.23f * (float) i) + (float) i * 1.3f);
            const float bh = 8.0f + 26.0f * wob;
            g.fillRoundedRectangle (x, logo.getCentreY() - bh * 0.5f, bw, bh, 2.2f);
            x += bw + gap;
        }
    }

    top.removeFromLeft (18.0f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (30.0f, true));
    g.drawText ("VoixLab", top.removeFromTop (38.0f), juce::Justification::bottomLeft, false);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (13.0f));
    g.drawText (juce::String::fromUTF8 ("Modificateur de voix & soundboard  ·  v") + version, top, juce::Justification::topLeft, false);

    // barre de progression
    content.removeFromTop (34.0f);
    auto bar = content.removeFromTop (10.0f);
    g.setColour (Theme::bg.withAlpha (0.8f));
    g.fillRoundedRectangle (bar, 5.0f);
    auto fill = bar.withWidth (juce::jmax (10.0f, bar.getWidth() * shown));
    g.setGradientFill (juce::ColourGradient (Theme::accent, fill.getX(), 0, Theme::accent2, fill.getRight(), 0, false));
    g.fillRoundedRectangle (fill, 5.0f);
    {
        // reflet qui glisse : montre que ça travaille
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (fill, 5.0f);
        g.reduceClipRegion (clip);
        const float sx = fill.getX() + std::fmod (phase * 160.0f, fill.getWidth() + 120.0f) - 60.0f;
        juce::ColourGradient sh (juce::Colours::white.withAlpha (0.0f), sx - 50.0f, 0, juce::Colours::white.withAlpha (0.0f), sx + 50.0f, 0, false);
        sh.addColour (0.5, juce::Colours::white.withAlpha (0.35f));
        g.setGradientFill (sh);
        g.fillRect (fill);
    }

    // étape en cours
    content.removeFromTop (14.0f);
    g.setColour (Theme::text.withAlpha (0.9f));
    g.setFont (Theme::font (14.0f));
    g.drawText (stage, content.removeFromTop (20.0f), juce::Justification::centredLeft, true);

    // si c'est long, on rassure
    if (juce::Time::getMillisecondCounterHiRes() - startMs > 5000.0)
    {
        g.setColour (Theme::textFaint);
        g.setFont (Theme::font (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Toujours en cours… Certains périphériques (Bluetooth, USB en veille) "
                                                   "mettent quelques secondes à répondre."),
                          content.removeFromTop (34.0f).toNearestInt(), juce::Justification::topLeft, 2);
    }
}
