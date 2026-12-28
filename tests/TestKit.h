#pragma once
// Outils communs aux tests : faux périphériques audio pilotés à la main (aucun son réel, aucun fil audio).

#include "audio/AudioEngine.h"
#include "Settings.h"
#include <cstdio>
#include <functional>

namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }

namespace testkit
{
//==============================================================================
struct Report
{
    int passed = 0, failed = 0;
    void check (bool ok, const juce::String& what)
    {
        ++(ok ? passed : failed);
        std::printf ("  %s %s\n", ok ? "ok    " : "ECHEC ", what.toRawUTF8());
        std::fflush (stdout);
    }
    void title (const char* t) { std::printf ("\n%s\n", t); }
};

inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

//==============================================================================
/** Une carte son imaginaire : c'est le test qui appelle ses blocs. */
struct FakeDevice : juce::AudioIODevice
{
    FakeDevice (const void* owner, const juce::String& n, bool in, double r, int b) : juce::AudioIODevice (n, "Test"), rig (owner), input (in), rate (r), block (b) { all().add (this); }
    ~FakeDevice() override { all().removeFirstMatchingValue (this); }
    static juce::Array<FakeDevice*>& all() { static juce::Array<FakeDevice*> a; return a; }
    static FakeDevice* find (const void* owner, const juce::String& name) { for (auto* d : all()) if (d->rig == owner && d->getName() == name && d->isOpen()) return d; return nullptr; }

    juce::StringArray getOutputChannelNames() override { return input ? juce::StringArray() : juce::StringArray { "G", "D" }; }
    juce::StringArray getInputChannelNames() override  { return input ? juce::StringArray { "1" } : juce::StringArray(); }
    juce::Array<double> getAvailableSampleRates() override { return { rate }; }
    juce::Array<int> getAvailableBufferSizes() override { return { block }; }
    int getDefaultBufferSize() override { return block; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { opened = true; return {}; }
    void close() override { stop(); opened = false; }
    bool isOpen() override { return opened; }
    void start (juce::AudioIODeviceCallback* cb) override { if (cb != nullptr) cb->audioDeviceAboutToStart (this); callback = cb; }
    void stop() override { auto* cb = std::exchange (callback, nullptr); if (cb != nullptr) cb->audioDeviceStopped(); }
    bool isPlaying() override { return callback != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return block; }
    double getCurrentSampleRate() override { return rate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { juce::BigInteger b; b.setRange (0, input ? 0 : 2, true); return b; }
    juce::BigInteger getActiveInputChannels() const override  { juce::BigInteger b; b.setRange (0, input ? 1 : 0, true); return b; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

    /** Un bloc : in (micro) ou outL / outR (sortie). */
    void pump (const float* in, float* outL, float* outR, int n)
    {
        if (callback == nullptr) return;
        const float* ins[] = { in };
        float* outs[] = { outL, outR };
        callback->audioDeviceIOCallbackWithContext (ins, input ? 1 : 0, outs, input ? 0 : 2, n, {});
    }

    const void* rig;
    bool input, opened = false;
    double rate;
    int block;
    juce::AudioIODeviceCallback* callback = nullptr;
};

struct FakeType : juce::AudioIODeviceType
{
    FakeType (const void* owner, double micRate, double outRate, int micBlock, int outBlock)
        : juce::AudioIODeviceType ("Test"), rig (owner), inRate (micRate), rate (outRate), inBlock (micBlock), block (outBlock) {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool in) const override { return in ? mics() : outs(); }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool in) const override { return d != nullptr ? getDeviceNames (in).indexOf (d->getName()) : -1; }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String& in) override
    {
        if (in.isNotEmpty())  return mics().contains (in)  ? new FakeDevice (rig, in, true, inRate, inBlock) : nullptr;
        if (out.isNotEmpty()) return outs().contains (out) ? new FakeDevice (rig, out, false, rate, block)   : nullptr;
        return nullptr;
    }
    /** Appareils branchés (modifiable : on débranche en retirant le nom). */
    static juce::StringArray& mics() { static juce::StringArray a { "Micro test" }; return a; }
    static juce::StringArray& outs() { static juce::StringArray a { "CABLE test", "Casque test" }; return a; }
    const void* rig;
    double inRate, rate;
    int inBlock, block;
};

//==============================================================================
/** Moteur complet relié aux fausses cartes : on lui donne le micro, il rend ce qui part dans l'appel et au casque. */
struct Rig
{
    explicit Rig (double micRate = 48000.0, double outRate = 48000.0, int micBlock = 480, int outBlock = 480)
        : inRate (micRate), rate (outRate), inBlock (micBlock), block (outBlock)
    {
        engine.addDeviceTypeForTests (std::make_unique<FakeType> (this, micRate, outRate, micBlock, outBlock),
                                      std::make_unique<FakeType> (this, micRate, outRate, micBlock, outBlock),
                                      std::make_unique<FakeType> (this, micRate, outRate, micBlock, outBlock));
        engine.uiSounds.shutdown();
        engine.openMain ("Micro test", "CABLE test", outBlock);
    }
    void listen()
    {
        engine.monitorEnabled = true;
        engine.openMonitor ("Casque test");
    }

    /** Fait passer `seconds` de temps. mic (i) : échantillon n° i du micro. before (t) : appelé avant chaque bloc (commandes). */
    void run (double seconds, const std::function<float (juce::int64)>& mic, const std::function<void (double)>& before = {})
    {
        auto* in = FakeDevice::find (this, "Micro test");
        auto* out = FakeDevice::find (this, "CABLE test");
        auto* head = FakeDevice::find (this, "Casque test");
        std::vector<float> x ((size_t) inBlock), l ((size_t) block), r ((size_t) block);
        const double end = time + seconds;
        while (time < end - 1.0e-9)
        {
            if (before) before (time);
            // le micro d'abord, tant qu'il est en avance d'au plus un bloc sur la sortie
            while (in != nullptr && (double) micPos / inRate <= time)
            {
                for (int i = 0; i < inBlock; ++i) x[(size_t) i] = mic (micPos + i);
                in->pump (x.data(), nullptr, nullptr, inBlock);
                micPos += inBlock;
            }
            if (out != nullptr) { out->pump (nullptr, l.data(), r.data(), block); call.insert (call.end(), l.begin(), l.end()); callR.insert (callR.end(), r.begin(), r.end()); }
            if (head != nullptr) { head->pump (nullptr, l.data(), r.data(), block); phones.insert (phones.end(), l.begin(), l.end()); }
            time += block / rate;
        }
    }
    size_t at (double t) const { return (size_t) juce::jmin ((juce::int64) call.size(), (juce::int64) std::llround (t * rate)); }

    AudioEngine engine;
    double inRate, rate, time = 0;
    int inBlock, block;
    juce::int64 micPos = 0;
    std::vector<float> call, callR, phones;       // ce qui est parti dans l'appel (gauche, droite) et au casque
};

inline double rmsDb (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; b = juce::jmin (b, x.size());
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10.0 * std::log10 (s / juce::jmax ((size_t) 1, b > a ? b - a : 1) + 1.0e-20);
}
inline float peak (const std::vector<float>& x, size_t a, size_t b)
{
    float p = 0; b = juce::jmin (b, x.size());
    for (size_t i = a; i < b; ++i) p = juce::jmax (p, std::abs (x[i]));
    return p;
}
/** Plus grand écart entre deux enregistrements. */
inline float distance (const std::vector<float>& x, const std::vector<float>& y, size_t a, size_t b)
{
    float p = x.size() != y.size() ? 1.0e9f : 0.0f; b = juce::jmin (b, x.size(), y.size());
    for (size_t i = a; i < b; ++i) p = juce::jmax (p, std::abs (x[i] - y[i]));
    return p;
}

/** Une « voix » synthétique : hauteur qui bouge, formants, syllabes. Chaque graine donne une autre phrase. */
struct Speech
{
    explicit Speech (int seed, double fs = 48000.0) : rate (fs), rnd (seed)
    {
        const int n = (int) (fs * 4.0);
        data.resize ((size_t) n);
        double phase = 0, f0 = 110.0 + rnd.nextDouble() * 110.0; float a1 = 0, a2 = 0, b1 = 0, b2 = 0;
        double form1 = 600, form2 = 1500, level = 0, want = 1;
        for (int i = 0; i < n; ++i)
        {
            if (i % (int) (fs * 0.16) == 0) { form1 = 300 + rnd.nextDouble() * 600; form2 = 900 + rnd.nextDouble() * 1500; want = rnd.nextFloat() < 0.8f ? 0.6 + 0.4 * rnd.nextDouble() : 0.05; f0 = juce::jlimit (90.0, 260.0, f0 * (0.9 + 0.2 * rnd.nextDouble())); }
            level += (want - level) * 0.002;
            phase += f0 / fs; if (phase >= 1) phase -= 1;
            const float src = (float) (phase < 0.1 ? 1.0 - phase * 10 : 0.0) - 0.05f + 0.02f * (rnd.nextFloat() - 0.5f);
            auto reson = [fs] (float x, double f, float& y1, float& y2) { const double r = std::exp (-juce::MathConstants<double>::pi * 90.0 / fs); const float y = (float) (x * (1 - r) * 4 + 2 * r * std::cos (2 * juce::MathConstants<double>::pi * f / fs) * y1 - r * r * y2); y2 = y1; y1 = y; return y; };
            data[(size_t) i] = 0.5f * (float) level * (reson (src, form1, a1, a2) + 0.6f * reson (src, form2, b1, b2));
        }
        float p = 0; for (float v : data) p = juce::jmax (p, std::abs (v));
        for (float& v : data) v *= 0.4f / juce::jmax (0.001f, p);
    }
    float operator() (juce::int64 i) const { return data[(size_t) (i % (juce::int64) data.size())]; }
    double rate; juce::Random rnd; std::vector<float> data;
};

/** Un son de test prêt à jouer. */
inline SoundPtr tone (const juce::String& key, double hz, double seconds, double rate = 48000.0, float gain = 0.3f)
{
    juce::AudioBuffer<float> b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, gain * (float) std::sin (2 * juce::MathConstants<double>::pi * hz * i / rate));
    auto d = std::make_shared<SoundData>(); d->key = key; d->displayName = key; d->setAudio (b, rate); d->normGain = 1.0f;
    return d;
}

/** Laisse vivre la file de messages (chargements en arrière-plan, minuteries…) pendant ms, ou jusqu'à ce que `done` soit vrai. */
inline bool pumpMessages (int ms, const std::function<bool()>& done = {})
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
    {
        if (done && done()) return true;
        if (! juce::detail::dispatchNextMessageOnSystemQueue (true)) juce::Thread::sleep (1);
    }
    return done && done();
}
} // namespace testkit
