#include "Trial.h"

Trial::Trial (AudioEngine& e) : engine (e) { startTimerHz (30); }

Trial::~Trial()
{
    stopTimer();
    masterReference.clear();
    pool.removeAllJobs (true, 10000);
    engine.uiSounds.preview.stop (kKey);
    engine.cancelCapture();
    engine.setGate (CallGate::trial, false);            // ta voix ne repart que si rien d'autre ne la coupe
}

juce::String Trial::record (double seconds)
{
    auto tr = [] (const char* s) { return juce::String::fromUTF8 (s); };
    stop();
    if (state == State::waiting || state == State::recording) return {};
    if (! engine.isInputRunning()) return tr ("Le micro n'est pas ouvert. Choisis-le dans Réglages.");
    if (engine.getVoiceTestState() == AudioEngine::testRecording) return tr ("Un autre enregistrement est déjà en cours.");
    engine.setGate (CallGate::trial, true);             // la coupure d'abord
    if (! engine.startCapture (seconds)) return tr ("Impossible de démarrer l'essai.");
    error = {};
    state = State::waiting;
    startAt = 0.0f;
    changed();
    return {};
}

double Trial::getSeconds() const { return clean != nullptr ? (double) clean->size() / rate : 0.0; }

void Trial::timerCallback()
{
    if (state == State::waiting || state == State::recording)
    {
        const int s = engine.getCaptureState();
        if (s == AudioEngine::captureRecording && state == State::waiting) { state = State::recording; changed(); }
        if (! engine.isInputRunning()) { engine.cancelCapture(); state = State::failed; error = juce::String::fromUTF8 ("Le micro s'est fermé pendant l'essai."); changed(); return; }
        if (s != AudioEngine::captureReady) return;
        const bool cut = engine.wasCaptureCut();
        std::vector<float> raw, cl;
        const bool ok = engine.takeCapture (raw, cl, rate);
        float peak = 0;
        for (float v : cl) peak = juce::jmax (peak, std::abs (v));
        if (cut || ! ok || peak < 0.004f)
        {
            state = State::failed;
            error = juce::String::fromUTF8 (cut ? "Essai arrêté : tu as coupé ton micro." : ! ok ? "Phrase trop courte. Recommence." : "Je n'ai entendu que du silence. Vérifie ton micro et recommence.");
            changed();
            return;
        }
        clean = std::make_shared<const std::vector<float>> (std::move (cl));
        audio[original] = *clean;
        rebuild (original);
        for (auto t : { a, b }) { takes[t] = nullptr; if (voices[t].main.effectId.isNotEmpty()) renderNext (t); }
        state = State::ready;
        changed();
        return;
    }
    if (ticket != 0 && engine.uiSounds.preview.getState (ticket) != SoundPlayer::State::playing && engine.uiSounds.preview.getState (ticket) != SoundPlayer::State::paused)
    {
        ticket = 0;                                     // arrivé au bout, ou casque débranché
        startAt = 0.0f;
        changed();
    }
}

//==============================================================================
void Trial::setVoice (Take t, const PresetManager::Preset& p)
{
    if (t == original) return;
    voices[t] = p;
    if (clean != nullptr) renderNext (t);
}

void Trial::renderNext (Take t)
{
    const int g = ++generation[t];
    pending[t] = true;
    juce::WeakReference<Trial> weak (this);
    pool.addJob ([weak, t, g, in = clean, r = rate, p = voices[t]]
    {
        auto out = std::make_shared<std::vector<float>> (render (*in, r, p));
        juce::MessageManager::callAsync ([weak, t, g, in, out]
        {
            if (weak == nullptr || weak->generation[t] != g || weak->clean != in) return;           // périmé
            weak->audio[t] = std::move (*out);
            weak->pending[t] = false;
            weak->rebuild (t);
            weak->changed();
        });
    });
}

std::vector<float> Trial::render (const std::vector<float>& in, double rate, const PresetManager::Preset& p)
{
    VoiceEngine v;
    if (! PresetManager::configure (v, p)) return in;
    constexpr int block = 480;
    v.prepare (rate, block);
    // Amorce : une demi-seconde de silence, le temps que l'effet s'installe. À la fin, de quoi laisser sortir la traîne.
    const int lead = (int) (rate * 0.5);
    double late = 0.0;
    for (const int i : { v.selected.load(), v.secondary.load() }) if (i >= 0) late += v.getEffect (i).getProcessingSeconds();
    vdsp::LookaheadLimiter limiter;
    limiter.prepare (rate);
    const int skip = lead + (int) std::lround (late * rate) + limiter.getLatency();        // (le limiteur aussi a un léger retard)
    const int total = skip + (int) in.size();
    std::vector<float> x ((size_t) block), y ((size_t) block), out;
    out.reserve ((size_t) total + (size_t) block);
    const juce::ScopedNoDenormals noDenormals;
    for (int pos = 0; pos < total; pos += block)
    {
        for (int i = 0; i < block; ++i) { const int k = pos + i - lead; x[(size_t) i] = k >= 0 && k < (int) in.size() ? in[(size_t) k] : 0.0f; }
        v.process (x.data(), y.data(), block);
        limiter.process (y.data(), block, v.isObsOutput());
        for (float s : y) out.push_back (v.isObsOutput() ? vdsp::hardClip (s) : vdsp::kneeClip (s));
    }
    std::vector<float> aligned (in.size(), 0.0f);
    for (size_t i = 0; i < aligned.size(); ++i) { const size_t k = i + (size_t) skip; aligned[i] = k < out.size() ? out[k] : 0.0f; }
    return aligned;
}

float Trial::loudness (const std::vector<float>& x, double rate)
{
    // Pondération simple proche de l'oreille (graves sous 120 Hz écartés, présence relevée), par tranches de 50 ms,
    // sans compter les silences
    const auto hp = juce::IIRCoefficients::makeHighPass (rate, 120.0), sh = juce::IIRCoefficients::makeHighShelf (rate, 1500.0, 0.7, 1.58f);
    juce::IIRFilter f1, f2;
    f1.setCoefficients (hp);
    f2.setCoefficients (sh);
    auto y = x;
    f1.processSamples (y.data(), (int) y.size());
    f2.processSamples (y.data(), (int) y.size());
    const size_t w = (size_t) (rate * 0.05);
    std::vector<double> e;
    for (size_t i = 0; i + w <= y.size(); i += w) { double s = 0; for (size_t k = 0; k < w; ++k) s += (double) y[i + k] * y[i + k]; e.push_back (s / (double) w); }
    if (e.empty()) return -100.0f;
    const double top = *std::max_element (e.begin(), e.end());
    double sum = 0; int n = 0;
    for (double v : e) if (v > top * 0.003) { sum += v; ++n; }
    return n > 0 ? (float) (10.0 * std::log10 (sum / n + 1.0e-12)) : -100.0f;
}

SoundPtr Trial::wrap (const std::vector<float>& x, float gain) const
{
    juce::AudioBuffer<float> buf (1, (int) x.size());
    for (int i = 0; i < buf.getNumSamples(); ++i) buf.setSample (0, i, x[(size_t) i] * gain);
    auto d = std::make_shared<SoundData>();
    d->key = kKey;
    d->setAudio (buf, rate);
    d->normGain = 1.0f;
    d->firstFrame = 0;                                  // les trois versions gardent exactement la même durée
    d->lastFrame = d->frames;
    return d;
}

void Trial::rebuild (Take t)
{
    if (audio[t].empty()) return;
    float gain = 1.0f;
    if (matched && t != original)
    {
        const float want = loudness (audio[original], rate), got = loudness (audio[t], rate);
        gain = juce::Decibels::decibelsToGain (juce::jlimit (-15.0f, 15.0f, want - got));
    }
    float peak = 0;
    for (float v : audio[t]) peak = juce::jmax (peak, std::abs (v));
    if (peak * gain > 0.98f) gain = 0.98f / peak;
    takes[t] = wrap (audio[t], gain);
    if (t == current && isPlaying()) play (t);
}

void Trial::setMatched (bool m)
{
    if (m == matched) return;
    matched = m;
    for (auto t : { a, b }) rebuild (t);
    changed();
}

//==============================================================================
juce::String Trial::play (Take t)
{
    current = t;
    if (takes[t] == nullptr) { changed(); return {}; }
    auto& p = engine.uiSounds.preview;
    SoundOptions o;
    o.loop = loop;
    if (ticket != 0 && p.getState (ticket) == SoundPlayer::State::playing) { p.update (kKey, o, takes[t]); changed(); return {}; }
    if (ticket != 0) p.stopTicket (ticket);
    ticket = 0;
    if (! engine.uiSounds.togglePreview (takes[t], o, 1.0f, false))
    {
        const auto why = engine.uiSounds.getProblem();
        changed();
        return juce::String::fromUTF8 ("Écoute privée impossible") + (why.isNotEmpty() ? " : " + why : juce::String()) + ".";
    }
    for (auto& s : p.getPlayingSnapshot()) if (s.key == kKey) ticket = s.ticket;
    if (startAt > 0.0f && startAt < 0.98f) p.seek (ticket, startAt);
    changed();
    return {};
}

void Trial::pause()
{
    startAt = juce::jmax (0.0f, getPosition());
    if (ticket != 0) engine.uiSounds.preview.stopTicket (ticket);
    ticket = 0;
    changed();
}

void Trial::stop() { pause(); startAt = 0.0f; }
bool Trial::isPlaying() const { return ticket != 0; }

void Trial::setLoop (bool l)
{
    loop = l;
    if (isPlaying()) { SoundOptions o; o.loop = loop; engine.uiSounds.preview.update (kKey, o); }
    changed();
}

float Trial::getPosition() const
{
    if (ticket != 0) for (auto& s : engine.uiSounds.preview.getPlayingSnapshot()) if (s.ticket == ticket) return s.position;
    return startAt > 0.0f ? startAt : -1.0f;
}

void Trial::seek (float where)
{
    startAt = juce::jlimit (0.0f, 0.97f, where);
    if (ticket != 0) engine.uiSounds.preview.seek (ticket, startAt);
    changed();
}
