#include "Anim.h"

namespace anim
{
namespace
{
struct Tween : juce::ReferenceCountedObject
{
    float start = 0, target = 0;
    double t0 = 0;
    float duration = 160;
    Ease ease = Ease::outCubic;

    float valueAt (double now) const
    {
        if (duration <= 0) return target;
        const float t = (float) juce::jlimit (0.0, 1.0, (now - t0) / duration);
        return start + (target - start) * anim::ease (t, ease);
    }
    bool running (double now) const { return now - t0 < duration; }
};

Tween* getTween (juce::Component& c, const juce::Identifier& key)
{
    if (auto* obj = c.getProperties()[key].getObject())
        return dynamic_cast<Tween*> (obj);
    return nullptr;
}

Tween& makeTween (juce::Component& c, const juce::Identifier& key, float value)
{
    auto* t = new Tween();
    t->start = t->target = value;
    t->duration = 0;
    c.getProperties().set (key, juce::var (t));
    return *t;
}

/** Un seul minuteur pour toutes les animations ; il s'arrête dès que plus rien ne bouge. */
class Ticker : private juce::Timer, public juce::DeletedAtShutdown
{
public:
    static Ticker& get()
    {
        if (instance == nullptr) instance = new Ticker();
        return *instance;
    }
    ~Ticker() override { stopTimer(); instance = nullptr; }

    void request (juce::Component& c)
    {
        for (auto& p : pending) if (p.getComponent() == &c) return;
        pending.push_back (&c);
        wake();
    }
    void add (juce::Component& owner, std::function<bool (float)> fn)
    {
        jobs.push_back ({ &owner, std::move (fn) });
        wake();
    }

private:
    struct Job { juce::Component::SafePointer<juce::Component> owner; std::function<bool (float)> fn; };

    void wake()
    {
        if (! isTimerRunning()) { last = nowMs(); startTimerHz (60); }
    }

    void timerCallback() override
    {
        const double now = nowMs();
        const float dt = (float) juce::jlimit (0.0, 100.0, now - last);
        last = now;

        // Les tâches d'abord (elles peuvent redemander des images)
        auto running = std::move (jobs);
        jobs.clear();
        for (auto& j : running)
            if (j.owner != nullptr && j.fn && j.fn (dt))
                jobs.push_back (std::move (j));

        auto toPaint = std::move (pending);
        pending.clear();
        for (auto& p : toPaint)
            if (auto* c = p.getComponent())
                c->repaint();            // le prochain paint() redemandera une image s'il bouge encore

        if (jobs.empty() && pending.empty() && toPaint.empty())
            stopTimer();
    }

    static inline Ticker* instance = nullptr;
    std::vector<juce::Component::SafePointer<juce::Component>> pending;
    std::vector<Job> jobs;
    double last = 0;
};
} // namespace

double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

float ease (float t, Ease e)
{
    t = juce::jlimit (0.0f, 1.0f, t);
    switch (e)
    {
        case Ease::linear:     return t;
        case Ease::inOutCubic: return t < 0.5f ? 4 * t * t * t : 1 - std::pow (-2 * t + 2, 3.0f) / 2;
        case Ease::outBack:    { const float c1 = 1.70158f, c3 = c1 + 1; return 1 + c3 * std::pow (t - 1, 3.0f) + c1 * std::pow (t - 1, 2.0f); }
        case Ease::outCubic:
        default:               return 1 - std::pow (1 - t, 3.0f);
    }
}

float follow (juce::Component& c, const juce::Identifier& key, float target, float durationMs, Ease e)
{
    auto* tw = getTween (c, key);
    if (tw == nullptr)
        return makeTween (c, key, target).target;
    if (reduced)
    {
        tw->start = tw->target = target;
        tw->duration = 0;
        return target;
    }

    const double now = nowMs();
    if (tw->target != target)
    {
        tw->start = tw->valueAt (now);
        tw->target = target;
        tw->t0 = now;
        tw->duration = durationMs;
        tw->ease = e;
    }
    const float v = tw->valueAt (now);
    if (tw->running (now))
        Ticker::get().request (c);
    return v;
}

void snap (juce::Component& c, const juce::Identifier& key, float value)
{
    auto* tw = getTween (c, key);
    if (tw == nullptr) { makeTween (c, key, value); return; }
    tw->start = tw->target = value;
    tw->duration = 0;
}

void trigger (juce::Component& c, const juce::Identifier& key, float delayMs)
{
    auto* tw = getTween (c, key);
    if (tw == nullptr) tw = &makeTween (c, key, 0.0f);
    tw->start = 0; tw->target = 1;
    tw->t0 = nowMs() + delayMs;
    tw->duration = 1;           // la vraie durée est donnée à progress()
    Ticker::get().request (c);
}

float progress (juce::Component& c, const juce::Identifier& key, float durationMs, Ease e)
{
    auto* tw = getTween (c, key);
    if (tw == nullptr || tw->duration == 0 || reduced) return 1.0f;
    const double now = nowMs();
    const float t = (float) juce::jlimit (0.0, 1.0, (now - tw->t0) / durationMs);
    if (t < 1.0f) Ticker::get().request (c);
    else tw->duration = 0;      // terminé : plus besoin de calculer
    return ease (t, e);
}

void requestFrame (juce::Component& c) { Ticker::get().request (c); }

void every (juce::Component& owner, std::function<bool (float)> fn) { Ticker::get().add (owner, std::move (fn)); }

void fadeIn (juce::Component& c, float durationMs, float riseDy)
{
    if (reduced)
    {
        c.setAlpha (1.0f);
        c.setTransform ({});
        return;
    }
    c.setAlpha (0.0f);
    c.setTransform (juce::AffineTransform::translation (0.0f, riseDy));
    auto elapsed = std::make_shared<float> (0.0f);
    juce::Component::SafePointer<juce::Component> sp (&c);
    every (c, [sp, elapsed, durationMs, riseDy] (float dt)
    {
        if (sp == nullptr) return false;
        *elapsed += dt;
        const float t = juce::jlimit (0.0f, 1.0f, *elapsed / durationMs);
        const float k = ease (t, Ease::outCubic);
        sp->setAlpha (k);
        sp->setTransform (t >= 1.0f ? juce::AffineTransform() : juce::AffineTransform::translation (0.0f, riseDy * (1.0f - k)));
        return t < 1.0f;
    });
}
} // namespace anim
