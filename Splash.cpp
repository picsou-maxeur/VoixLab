#include "Splash.h"
#include "Theme.h"
#include <BinaryData.h>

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
    const auto r = getLocalBounds().toFloat();
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, 16.0f);
        g.reduceClipRegion (clip);
        juce::ColourGradient grad (juce::Colour (0xff161b2e), 0.0f, 0.0f, juce::Colour (0xff191833), r.getRight(), r.getBottom(), false);
        grad.addColour (0.6, juce::Colour (0xff221d39));
        g.setGradientFill (grad);
        g.fillRect (r);
        static const auto ribbon = juce::ImageCache::getFromMemory (BinaryData::ruban_assistant_png, BinaryData::ruban_assistant_pngSize);
        g.setOpacity (0.55f);
        g.drawImage (ribbon, { r.getRight() - 300.0f, 20.0f, 304.0f, 186.0f }, juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
    }
    g.setColour (Theme::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 15.5f, 1.0f);

    // logo : l'onde bouge, on voit que l'appli est vivante
    const juce::Rectangle<float> logo (34.0f, 40.0f, 56.0f, 56.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a66ff), logo.getX(), logo.getY(), juce::Colour (0xff3fa9ff), logo.getRight(), logo.getBottom(), false));
    g.fillRoundedRectangle (logo, 14.0f);
    g.setColour (juce::Colours::white);
    for (int i = 0; i < 5; ++i)
    {
        const float h = 7.0f + 24.0f * (0.5f + 0.5f * std::sin (phase * 3.2f * (1.0f + 0.23f * (float) i) + (float) i * 1.3f));
        g.fillRoundedRectangle (logo.getX() + 11.5f + (float) i * 7.0f, logo.getCentreY() - h * 0.5f, 4.2f, h, 2.1f);
    }
    Theme::label (g, "VoixLab", { 108.0f, 40.0f, 220.0f, 34.0f }, Theme::type (27.0f, 700), juce::Colours::white);
    Theme::label (g, "Version " + version, { 108.0f, 73.0f, 220.0f, 22.0f }, Theme::type (13.0f), Theme::sub);

    const juce::Rectangle<float> bar (34.0f, 160.0f, r.getWidth() - 68.0f, 6.0f);
    g.setColour (Theme::bg.withAlpha (0.8f));
    g.fillRoundedRectangle (bar, 3.0f);
    g.setColour (Theme::accent);
    g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * shown)), 3.0f);
    Theme::label (g, stage, { 34.0f, 178.0f, r.getWidth() - 68.0f, 22.0f }, Theme::type (14.0f), Theme::text);

    // si c'est long, on rassure
    if (juce::Time::getMillisecondCounterHiRes() - startMs > 5000.0)
        Theme::label (g, T ("Certains appareils (Bluetooth, USB en veille) mettent quelques secondes."), { 34.0f, 202.0f, r.getWidth() - 68.0f, 20.0f }, Theme::type (12.5f), Theme::dim);
}
