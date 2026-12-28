#include "UiSounds.h"
#include "../Cables.h"
#include "DSP.h"
#include <cmath>

namespace
{
constexpr double kTwoPiD = 6.283185307179586;

/** Enveloppe : montée linéaire puis décroissance exponentielle. */
inline double env (double t, double attack, double tau)
{
    if (t < 0) return 0;
    if (t < attack) return t / attack;
    return std::exp (-(t - attack) / tau);
}

void normalise (std::vector<float>& v, float peak)
{
    float m = 0;
    for (float x : v) m = std::max (m, std::abs (x));
    if (m > 0) for (auto& x : v) x *= peak / m;
    // micro-fondu de sortie (pas de clic en fin de son)
    const int fade = std::min ((int) v.size(), 64);
    for (int i = 0; i < fade; ++i) v[v.size() - 1 - (size_t) i] *= (float) i / (float) fade;
}

/** Cloche FM douce : porteuse f, modulante f·ratio, indice qui décroît. */
void addBell (std::vector<float>& out, double fs, double start, double f, double ratio, double index, double indexTau,
              double attack, double tau, double amp)
{
    const int s0 = (int) (start * fs);
    double pc = 0, pm = 0;
    for (int i = s0; i < (int) out.size(); ++i)
    {
        const double t = (i - s0) / fs;
        const double e = env (t, attack, tau);
        if (t > attack && e < 1e-4) break;
        const double I = index * std::exp (-t / indexTau);
        pm += kTwoPiD * f * ratio / fs;
        pc += kTwoPiD * f / fs;
        out[(size_t) i] += (float) (amp * e * std::sin (pc + I * std::sin (pm)));
    }
}

/** Sinus qui glisse (exponentiellement) de f0 à f1 en `glide` secondes. */
void addGlide (std::vector<float>& out, double fs, double start, double f0, double f1, double glide,
               double attack, double tau, double amp, double h2 = 0.0)
{
    const int s0 = (int) (start * fs);
    double ph = 0;
    for (int i = s0; i < (int) out.size(); ++i)
    {
        const double t = (i - s0) / fs;
        const double k = std::min (1.0, t / glide);
        const double f = f0 * std::pow (f1 / f0, k);
        ph += kTwoPiD * f / fs;
        const double e = env (t, attack, tau);
        out[(size_t) i] += (float) (amp * e * (std::sin (ph) + h2 * std::sin (2 * ph)));
    }
}
} // namespace

//==============================================================================
static UiSoundPlayer* gPlayer = nullptr;
void uisound::setPlayer (UiSoundPlayer* p) { gPlayer = p; }
void uisound::play (UiSound s, float gain, float semitones) { if (gPlayer != nullptr) gPlayer->play (s, gain, semitones); }

UiSoundPlayer::UiSoundPlayer()
{
    startTimer (2000);
}

UiSoundPlayer::~UiSoundPlayer()
{
    stopTimer();
    close();
}

void UiSoundPlayer::setPreferredOutput (const juce::String& name, bool evenCable)
{
    if (preferred == name && cableAllowed == evenCable) return;
    preferred = name;
    cableAllowed = evenCable;
    lastFailed = false;
    retryMs = 2000;
    update();
}

juce::String UiSoundPlayer::wantedName (juce::AudioIODeviceType& type, juce::String& whyNot)
{
    const auto names = type.getDeviceNames (false);
    const auto mainOut = getMainOutputName ? getMainOutputName() : juce::String();

    juce::String name;
    if (preferred.isNotEmpty() && names.contains (preferred))
        name = preferred;
    else
    {
        const int def = type.getDefaultDeviceIndex (false);
        if (juce::isPositiveAndBelow (def, names.size()))
            name = names[def];
    }

    if (name.isEmpty())
        whyNot = juce::String::fromUTF8 ("aucune sortie trouvée");
    else if ((cables::isCable (name) && ! (cableAllowed && name == preferred)) || name == mainOut)
    {
        // Sortie par défaut = le câble vers Discord : on se tait plutôt que de faire entendre les clics aux autres
        whyNot = juce::String::fromUTF8 ("ta sortie par défaut part dans l'appel");
        name.clear();
    }
    return name;
}

void UiSoundPlayer::update()
{
    if (previewWanted && ! preview.anyPlaying() && juce::Time::getMillisecondCounter() - previewSinceMs > 3000)
        previewWanted = false;          // pré-écoute finie depuis un moment
    if (! enabled.load() && ! keepOpen.load() && ! previewWanted)
    {
        if (device != nullptr && ! recPlaying.load()) close();
        problem.clear();
        return;
    }

    auto* type = getDeviceType ? getDeviceType() : nullptr;
    if (type == nullptr) { close(); problem = juce::String::fromUTF8 ("pas de pilote audio"); return; }

    type->scanForDevices();
    juce::String whyNot;
    const auto wanted = wantedName (*type, whyNot);

    if (wanted.isEmpty())
    {
        close();
        problem = whyNot;
        return;
    }
    problem.clear();

    // Déjà ouvert sur le bon périphérique et toujours là : rien à faire
    if (device != nullptr && openName == wanted && device->isPlaying())
        return;

    // Après un échec : pas plus d'une tentative toutes les 2 s (puis de plus en plus espacé)
    const auto now = juce::Time::getMillisecondCounter();
    if (lastFailed && now - lastAttempt < retryMs)
        return;
    lastAttempt = now;

    close();
    if (openDevice (*type, wanted))
    {
        retryMs = 2000;
        lastFailed = false;
    }
    else
    {
        if (lastFailed) retryMs = std::min<juce::uint32> (retryMs * 2, 30000);
        lastFailed = true;
        problem = juce::String::fromUTF8 ("« ") + wanted + juce::String::fromUTF8 (" » ne s'ouvre pas");
    }
}

bool UiSoundPlayer::openDevice (juce::AudioIODeviceType& type, const juce::String& name)
{
    std::unique_ptr<juce::AudioIODevice> d (type.createDevice (name, {}));
    if (d == nullptr) return false;

    const auto rates = d->getAvailableSampleRates();
    double fs = rates.contains (48000.0) ? 48000.0 : (rates.isEmpty() ? 48000.0 : rates[0]);
    for (double r : rates) if (r == 44100.0 && ! rates.contains (48000.0)) fs = r;

    int block = d->getDefaultBufferSize();
    for (int b : d->getAvailableBufferSizes())          // petit tampon : le son suit le clic sans retard
        if (b >= 256 && b <= 512) { block = b; break; }

    juce::BigInteger outs;
    outs.setRange (0, juce::jmin (2, juce::jmax (1, d->getOutputChannelNames().size())), true);
    if (d->open ({}, outs, fs, block).isNotEmpty())
        return false;

    rate = d->getCurrentSampleRate() > 0 ? d->getCurrentSampleRate() : fs;
    buildBank (rate);
    recBuf.assign ((size_t) (rate * 8.0), 0.0f);
    recLen = 0; recPos = 0; recPlaying = false;
    mix.assign ((size_t) juce::jmax (4096, d->getCurrentBufferSizeSamples() * 2), 0.0f);
    prevL.assign (mix.size(), 0.0f);
    prevR.assign (mix.size(), 0.0f);
    preview.clearAll();
    preview.prepare (rate);
    for (auto& v : voices) v.sound = -1;
    fifo.reset();

    device = std::move (d);
    openName = name;
    device->start (this);
    return true;
}

void UiSoundPlayer::close()
{
    if (device != nullptr)
    {
        device->stop();
        device->close();
        device.reset();
    }
    openName.clear();
    recPlaying = false;
    preview.clearAll();
}

bool UiSoundPlayer::togglePreview (const SoundPtr& sound, const SoundOptions& options, float masterGain, bool normalise)
{
    if (sound == nullptr) return false;
    if (preview.isPlaying (sound->key))
    {
        preview.stop (sound->key);
        return true;
    }
    previewWanted = true;
    previewSinceMs = juce::Time::getMillisecondCounter();
    if (device == nullptr) update();          // les sons d'interface peuvent être coupés : on ouvre quand même
    if (device == nullptr) { previewWanted = false; return false; }
    preview.masterGain = masterGain;
    preview.normalise = normalise;
    preview.oneAtATime = true;                // une seule pré-écoute à la fois : la suivante remplace la précédente
    return preview.toggle (sound, options);
}

//==============================================================================
void UiSoundPlayer::play (UiSound s, float gain, float semitones)
{
    if (! enabled.load() || device == nullptr) return;
    const auto now = juce::Time::getMillisecondCounter();

    if (s == UiSound::hover)
    {
        if (! hoverEnabled.load() || now - lastHoverMs < 45) return;    // pas de mitraillette en balayant
        lastHoverMs = now;
    }
    if (s == UiSound::tick)
    {
        if (now - lastTickMs < 25) return;
        lastTickMs = now;
    }
    if ((s == UiSound::hotkeyOn || s == UiSound::hotkeyOff || s == UiSound::micOn || s == UiSound::micOff) && ! hotkeyEnabled.load())
        return;

    const auto scope = fifo.write (1);
    if (scope.blockSize1 > 0)
        triggers[(size_t) scope.startIndex1] = { (int) s, gain, std::pow (2.0f, semitones / 12.0f) };
}

bool UiSoundPlayer::playRecording (const float* data, int n, double srcRate)
{
    if (device == nullptr || n <= 0 || recPlaying.load()) return false;
    // Rééchantillonnage vers la fréquence du casque (interpolation linéaire, largement suffisant ici)
    const double step = srcRate / rate;
    const int outN = juce::jmin ((int) recBuf.size(), (int) ((double) n / step));
    for (int i = 0; i < outN; ++i)
    {
        const double p = i * step;
        const int a = (int) p;
        const float f = (float) (p - a);
        const float x0 = data[juce::jmin (a, n - 1)], x1 = data[juce::jmin (a + 1, n - 1)];
        recBuf[(size_t) i] = x0 + (x1 - x0) * f;
    }
    // fondus d'entrée / sortie
    const int fade = juce::jmin (outN / 4, (int) (rate * 0.01));
    for (int i = 0; i < fade; ++i)
    {
        const float g = (float) i / (float) fade;
        recBuf[(size_t) i] *= g;
        recBuf[(size_t) (outN - 1 - i)] *= g;
    }
    recLen = outN;
    recPos = 0;
    recStop = false;
    recPlaying = true;
    return true;
}

float UiSoundPlayer::getRecordingProgress() const
{
    const int len = recLen.load();
    return len > 0 ? juce::jlimit (0.0f, 1.0f, (float) recPos.load() / (float) len) : 0.0f;
}

//==============================================================================
void UiSoundPlayer::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputs, int numOutputs,
                                                      int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    if (numSamples > (int) mix.size())
    {
        for (int ch = 0; ch < numOutputs; ++ch) if (outputs[ch] != nullptr) juce::FloatVectorOperations::clear (outputs[ch], numSamples);
        return;
    }

    // Nouveaux sons demandés par l'interface
    const auto scope = fifo.read (fifo.getNumReady());
    auto start = [this] (const Trigger& t)
    {
        if (t.sound < 0 || t.sound >= (int) UiSound::count || bank[(size_t) t.sound].empty()) return;
        Voice* slot = nullptr;
        for (auto& v : voices) if (v.sound < 0) { slot = &v; break; }
        if (slot == nullptr)                       // plus de place : on remplace le plus ancien
        {
            slot = &voices[0];
            for (auto& v : voices) if (v.order < slot->order) slot = &v;
        }
        *slot = { t.sound, 0.0, t.rate, t.gain, ++voiceCounter };
    };
    for (int i = 0; i < scope.blockSize1; ++i) start (triggers[(size_t) (scope.startIndex1 + i)]);
    for (int i = 0; i < scope.blockSize2; ++i) start (triggers[(size_t) (scope.startIndex2 + i)]);

    std::fill (mix.begin(), mix.begin() + numSamples, 0.0f);
    const float vol = volume.load();
    const float master = vol * vol;

    for (auto& v : voices)
    {
        if (v.sound < 0) continue;
        const auto& snd = bank[(size_t) v.sound];
        const int len = (int) snd.size();
        const float g = v.gain * master;
        for (int s = 0; s < numSamples; ++s)
        {
            const int a = (int) v.pos;
            if (a + 1 >= len) { v.sound = -1; break; }
            const float f = (float) (v.pos - a);
            mix[(size_t) s] += (snd[(size_t) a] + (snd[(size_t) a + 1] - snd[(size_t) a]) * f) * g;
            v.pos += v.rate;
        }
    }

    // Réécoute du test de voix (volume normal, indépendant du volume des sons d'interface)
    if (recPlaying.load())
    {
        int pos = recPos.load();
        const int len = recLen.load();
        if (recStop.load()) { pos = len; }
        const int n = juce::jmin (numSamples, len - pos);
        for (int s = 0; s < n; ++s) mix[(size_t) s] += recBuf[(size_t) (pos + s)];
        pos += juce::jmax (0, n);
        recPos = pos;
        if (pos >= len) recPlaying = false;
    }

    // Pré-écoute de la soundboard (stéréo)
    std::fill (prevL.begin(), prevL.begin() + numSamples, 0.0f);
    std::fill (prevR.begin(), prevR.begin() + numSamples, 0.0f);
    preview.render (prevL.data(), prevR.data(), numSamples);

    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
        {
            const float* p = (ch % 2 == 0 || numOutputs == 1) ? prevL.data() : prevR.data();
            for (int s = 0; s < numSamples; ++s)
                outputs[ch][s] = vdsp::kneeClip (vdsp::sanitize (mix[(size_t) s] + p[s]));
        }
}

//==============================================================================
void UiSoundPlayer::buildBank (double fs)
{
    auto make = [fs] (double seconds) { return std::vector<float> ((size_t) (fs * seconds), 0.0f); };
    juce::Random rnd (1234);

    // Survol : petit « tic » feutré
    {
        auto v = make (0.03);
        double ph = 0;
        float lp = 0;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const double t = (double) i / fs;
            ph += kTwoPiD * 2400.0 / fs;
            lp += (rnd.nextFloat() * 2 - 1 - lp) * 0.35f;
            v[i] = (float) (env (t, 0.0008, 0.0045) * std::sin (ph) + 0.25 * env (t, 0.0003, 0.0015) * lp);
        }
        normalise (v, 0.10f);
        bank[(size_t) UiSound::hover] = std::move (v);
    }
    // Clic : « tok » boisé (petite chute de hauteur + transitoire)
    {
        auto v = make (0.06);
        addGlide (v, fs, 0.0, 1700.0, 620.0, 0.02, 0.0008, 0.012, 1.0);
        float hp = 0, prev = 0;
        for (size_t i = 0; i < (size_t) (fs * 0.004) && i < v.size(); ++i)
        {
            const float x = rnd.nextFloat() * 2 - 1;
            hp = 0.6f * (hp + x - prev); prev = x;
            v[i] += 0.35f * hp * (float) env ((double) i / fs, 0.0002, 0.0012);
        }
        normalise (v, 0.28f);
        bank[(size_t) UiSound::click] = std::move (v);
    }
    // Interrupteurs : deux notes de cloche (quinte montante / descendante)
    {
        auto on = make (0.42), off = make (0.42);
        addBell (on,  fs, 0.000,  784.0, 2.0, 1.6, 0.05, 0.002, 0.09, 0.8);
        addBell (on,  fs, 0.070, 1175.0, 2.0, 1.6, 0.05, 0.002, 0.12, 1.0);
        addBell (off, fs, 0.000, 1175.0, 2.0, 1.4, 0.05, 0.002, 0.08, 0.8);
        addBell (off, fs, 0.070,  784.0, 2.0, 1.4, 0.05, 0.002, 0.12, 0.9);
        normalise (on, 0.30f);
        normalise (off, 0.26f);
        bank[(size_t) UiSound::toggleOn] = std::move (on);
        bank[(size_t) UiSound::toggleOff] = std::move (off);
    }
    // Onglet : souffle léger qui monte + petit tic
    {
        auto v = make (0.14);
        vdsp::Biquad bp;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const double t = (double) i / fs;
            if (i % 32 == 0) bp.setBandPass (fs, 1100.0 * std::pow (3.2, std::min (1.0, t / 0.11)), 1.4);
            v[i] = bp.process (rnd.nextFloat() * 2 - 1) * (float) env (t, 0.02, 0.035);
        }
        addGlide (v, fs, 0.0, 1300.0, 900.0, 0.01, 0.0006, 0.008, 0.25);
        normalise (v, 0.16f);
        bank[(size_t) UiSound::tab] = std::move (v);
    }
    // Choix d'un effet : note pincée chaleureuse (la hauteur change selon l'effet)
    {
        auto v = make (0.6);
        addBell (v, fs, 0.0, 523.25, 1.0, 1.4, 0.03, 0.002, 0.18, 1.0);
        addBell (v, fs, 0.0, 1046.5, 1.0, 0.5, 0.02, 0.002, 0.07, 0.25);
        normalise (v, 0.26f);
        bank[(size_t) UiSound::select] = std::move (v);
    }
    // Erreur : deux petits « bop » graves
    {
        auto v = make (0.24);
        addGlide (v, fs, 0.00, 330.0, 320.0, 0.05, 0.002, 0.035, 1.0, 0.3);
        addGlide (v, fs, 0.09, 262.0, 250.0, 0.05, 0.002, 0.045, 1.0, 0.3);
        normalise (v, 0.24f);
        bank[(size_t) UiSound::error] = std::move (v);
    }
    // Ouverture d'une liste / d'un panneau : « pop » montant
    {
        auto v = make (0.09);
        addGlide (v, fs, 0.0, 480.0, 1050.0, 0.035, 0.001, 0.02, 1.0);
        normalise (v, 0.18f);
        bank[(size_t) UiSound::popup] = std::move (v);
    }
    // Cran de curseur : tic très court (la hauteur suit la valeur)
    {
        auto v = make (0.014);
        double ph = 0;
        for (size_t i = 0; i < v.size(); ++i)
        {
            ph += kTwoPiD * 3200.0 / fs;
            v[i] = (float) (env ((double) i / fs, 0.0004, 0.0025) * std::sin (ph));
        }
        normalise (v, 0.09f);
        bank[(size_t) UiSound::tick] = std::move (v);
    }
    // Raccourci (confirmation quand tu ne vois pas l'appli) : « bloup » montant / descendant
    {
        auto on = make (0.28), off = make (0.28);
        addGlide (on,  fs, 0.0, 440.0, 880.0, 0.09, 0.003, 0.08, 1.0, 0.2);
        addGlide (off, fs, 0.0, 880.0, 440.0, 0.09, 0.003, 0.08, 1.0, 0.2);
        normalise (on, 0.36f);
        normalise (off, 0.32f);
        bank[(size_t) UiSound::hotkeyOn] = std::move (on);
        bank[(size_t) UiSound::hotkeyOff] = std::move (off);
    }
    // Micro coupé / rétabli : deux notes nettes qui descendent / montent, impossibles à confondre
    {
        auto on = make (0.24), off = make (0.24);
        addGlide (off, fs, 0.0,   659.3, 659.3, 0.06, 0.002, 0.055, 1.0, 0.12);
        addGlide (off, fs, 0.085, 440.0, 440.0, 0.06, 0.002, 0.075, 1.0, 0.12);
        addGlide (on,  fs, 0.0,   440.0, 440.0, 0.06, 0.002, 0.055, 1.0, 0.12);
        addGlide (on,  fs, 0.085, 659.3, 659.3, 0.06, 0.002, 0.075, 1.0, 0.12);
        normalise (on, 0.32f);
        normalise (off, 0.32f);
        bank[(size_t) UiSound::micOn] = std::move (on);
        bank[(size_t) UiSound::micOff] = std::move (off);
    }
}
