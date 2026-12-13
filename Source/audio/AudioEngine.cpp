#include "AudioEngine.h"

AudioEngine::AudioEngine()
{
    for (auto* v : { &voiceIn, &sbL, &sbR, &sbML, &sbMR })
        v->assign (kChunk, 0.0f);

    // On n'ouvre AUCUN périphérique ici (sans ça, JUCE ouvrirait le micro et la sortie par défaut de
    // Windows, pour rien : du temps perdu au lancement, et un casque Bluetooth pouvait basculer en
    // mode « kit mains libres »). Les bons périphériques sont ouverts juste après (openMain).
    const juce::XmlElement nothing ("DEVICESETUP");
    inputDM.initialise (2, 0, &nothing, false);      // micro : entrée seule
    mainDM.initialise (0, 2, &nothing, false);       // CABLE : sortie seule
    monitorDM.initialise (0, 2, &nothing, false);    // casque

    setDeviceType (getPreferredDeviceType());

    inputDM.addAudioCallback (&inputCallback);
    mainDM.addAudioCallback (this);
    monitorDM.addAudioCallback (&monitorCallback);

    // Ponts du micro : réserve minimale + marge qui s'adapte si le PC a des « hoquets » (voir DriftBridge)
    voiceBridge.setAdaptiveMargin (kVoiceMarginMs, 5.0, 25.0);
    monitorVoiceBridge.setAdaptiveMargin (kVoiceMarginMs, 5.0, 25.0);

    testBuf.assign ((size_t) (96000 * 4), 0.0f);
    uiSounds.getDeviceType = [this] { return uiDeviceType(); };
    uiSounds.getMainOutputName = [this] { return getCurrentOutputName().isNotEmpty() ? getCurrentOutputName() : outSlot.wanted; };

    inputDM.addChangeListener (this);
    mainDM.addChangeListener (this);
    monitorDM.addChangeListener (this);
    startTimer (2000);
}

AudioEngine::~AudioEngine()
{
    stopTimer();
    uiSounds.shutdown();          // son périphérique vient d'un type appartenant à monitorDM
    inputDM.removeChangeListener (this);
    mainDM.removeChangeListener (this);
    monitorDM.removeChangeListener (this);
    monitorDM.removeAudioCallback (&monitorCallback);
    mainDM.removeAudioCallback (this);
    inputDM.removeAudioCallback (&inputCallback);
    monitorDM.closeAudioDevice();
    mainDM.closeAudioDevice();
    inputDM.closeAudioDevice();
}

//==============================================================================
juce::StringArray AudioEngine::getDeviceTypeNames()
{
    juce::StringArray names;
    for (auto* t : mainDM.getAvailableDeviceTypes())
    {
        const auto n = t->getTypeName();
        // Sur Windows on ne propose que les deux pilotes utiles (pas l'exclusif ni ASIO).
       #if JUCE_WINDOWS
        if (n != "Windows Audio" && n != "DirectSound")
            continue;
       #endif
        names.add (n);
    }
    return names;
}

juce::String AudioEngine::getPreferredDeviceType()
{
    const auto names = getDeviceTypeNames();
    if (names.contains ("Windows Audio")) return "Windows Audio";
    if (names.contains ("ALSA"))          return "ALSA";
    return names.isEmpty() ? juce::String() : names[0];
}

void AudioEngine::setDeviceType (const juce::String& typeName)
{
    if (typeName.isEmpty() || typeName == deviceTypeName)
        return;

    deviceTypeName = typeName;
    // JUCE ferait une pause de 1,5 s PAR périphérique ouvert en changeant de pilote : on ferme
    // tout d'abord, et on ne fait qu'une seule pause (et aucune au lancement : rien n'est ouvert).
    const bool anyOpen = inputDM.getCurrentAudioDevice() != nullptr || mainDM.getCurrentAudioDevice() != nullptr
                      || monitorDM.getCurrentAudioDevice() != nullptr;
    monitorDM.closeAudioDevice();
    mainDM.closeAudioDevice();
    inputDM.closeAudioDevice();
    if (anyOpen) juce::Thread::sleep (1500);   // laisse Windows libérer les cartes (bugs DirectSound / ASIO)
    inputDM.setCurrentAudioDeviceType (typeName, true);
    mainDM.setCurrentAudioDeviceType (typeName, true);
    monitorDM.setCurrentAudioDeviceType (typeName, true);
    monitorDM.closeAudioDevice();   // le casque n'est ouvert que si l'écoute est activée
}

juce::AudioIODeviceType* AudioEngine::currentType (juce::AudioDeviceManager& dm)
{
    if (auto* t = dm.getCurrentDeviceTypeObject())
    {
        t->scanForDevices();
        return t;
    }
    return nullptr;
}

juce::StringArray AudioEngine::getInputNames()
{
    if (auto* t = currentType (inputDM)) return t->getDeviceNames (true);
    return {};
}

juce::StringArray AudioEngine::getOutputNames()
{
    if (auto* t = currentType (mainDM)) return t->getDeviceNames (false);
    return {};
}

juce::String AudioEngine::getDefaultInputName()
{
    if (auto* t = currentType (inputDM))
    {
        const auto names = t->getDeviceNames (true);
        return names[t->getDefaultDeviceIndex (true)];
    }
    return {};
}

juce::String AudioEngine::getDefaultOutputName()
{
    if (auto* t = currentType (mainDM))
    {
        const auto names = t->getDeviceNames (false);
        return names[t->getDefaultDeviceIndex (false)];
    }
    return {};
}

juce::String AudioEngine::openMain (const juce::String& inputName, const juce::String& outputName, int bufferSize)
{
    inSlot.wanted = inputName;
    outSlot.wanted = outputName;
    wantedBuffer = bufferSize;
    mainWanted = outputName.isNotEmpty();
    inSlot.missing = outSlot.missing = false;
    inSlot.retryMs = outSlot.retryMs = kRetryMs;

    // La sortie d'abord : c'est elle qui fixe la fréquence du moteur (le micro s'y aligne si possible)
    outSlot.problem = openOutputInternal (outputName, bufferSize);
    inSlot.problem  = openInputInternal (inputName);
    updateDeviceProblem();
    return deviceProblem;
}

juce::String AudioEngine::openOutputInternal (const juce::String& outputName, int bufferSize)
{
    outSlot.markOpened();
    if (outputName.isEmpty())
    {
        mainDM.closeAudioDevice();
        return {};
    }
    if (onOpening) onOpening (0, outputName);

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    mainDM.getAudioDeviceSetup (setup);
    setup.inputDeviceName = {};
    setup.outputDeviceName = outputName;
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    setup.useDefaultOutputChannels = true;
    setup.bufferSize = bufferSize;
    setup.sampleRate = 0;

    auto err = mainDM.setAudioDeviceSetup (setup, true);
    if (err.isEmpty() && mainDM.getCurrentAudioDevice() == nullptr)
        err = "?";
    if (err.isNotEmpty())
        return juce::String::fromUTF8 ("Impossible d'ouvrir la sortie « ") + outputName + juce::String::fromUTF8 (" »")
             + (err != "?" ? " (" + err + ")" : juce::String()) + ".";
    return {};
}

juce::String AudioEngine::openInputInternal (const juce::String& inputName)
{
    inSlot.markOpened();
    if (inputName.isEmpty())
    {
        inputDM.closeAudioDevice();
        return {};
    }
    if (onOpening) onOpening (1, inputName);

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    inputDM.getAudioDeviceSetup (setup);
    setup.inputDeviceName = inputName;
    setup.outputDeviceName = {};
    setup.useDefaultInputChannels = true;
    setup.useDefaultOutputChannels = false;
    setup.outputChannels.clear();
    // Taille de tampon du pilote : c'est celle qui suit exactement le rythme des paquets du micro
    // (un tampon plus petit fait perdre des paquets à l'entrée seule de JUCE sous WASAPI).
    setup.bufferSize = 0;
    // Même fréquence que la sortie si le micro l'accepte (pas de conversion), sinon la sienne :
    // le pont convertit tout seul (ex. micro 44,1 kHz -> CABLE 48 kHz).
    setup.sampleRate = getSampleRate();

    auto err = inputDM.setAudioDeviceSetup (setup, true);
    if (err.isNotEmpty() || inputDM.getCurrentAudioDevice() == nullptr)
    {
        setup.sampleRate = 0;
        err = inputDM.setAudioDeviceSetup (setup, true);
    }
    if (err.isEmpty() && inputDM.getCurrentAudioDevice() == nullptr)
        err = "?";
    if (err.isNotEmpty())
        return juce::String::fromUTF8 ("Impossible d'ouvrir le micro « ") + inputName + juce::String::fromUTF8 (" »")
             + (err != "?" ? " (" + err + ")" : juce::String()) + ".";
    return {};
}

void AudioEngine::updateDeviceProblem()
{
    juce::StringArray lines;
    if (inSlot.problem.isNotEmpty())  lines.add (inSlot.problem);
    if (outSlot.problem.isNotEmpty()) lines.add (outSlot.problem);
    deviceProblem = lines.joinIntoString ("\n");
}

juce::String AudioEngine::openMonitor (const juce::String& outputName)
{
    monSlot.wanted = outputName;
    monSlot.missing = false;
    monSlot.problem.clear();
    monSlot.retryMs = kRetryMs;
    return openMonitorInternal (outputName);
}

juce::String AudioEngine::openMonitorInternal (const juce::String& outputName)
{
    monSlot.markOpened();
    if (outputName.isEmpty())
    {
        monitorDM.closeAudioDevice();
        return {};
    }

    if (outputName == getCurrentOutputName())
        return juce::String::fromUTF8 ("Le casque ne peut pas être le même périphérique que la sortie vers les appels.");
    if (onOpening) onOpening (2, outputName);

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    monitorDM.getAudioDeviceSetup (setup);
    setup.inputDeviceName = {};
    setup.outputDeviceName = outputName;
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    setup.useDefaultOutputChannels = true;
    setup.sampleRate = getSampleRate();      // même fréquence si possible (sinon rééchantillonnage)
    setup.bufferSize = 0;

    auto err = monitorDM.setAudioDeviceSetup (setup, true);
    if (err.isNotEmpty())
    {
        setup.sampleRate = 0;                // on retente avec la fréquence par défaut du casque
        err = monitorDM.setAudioDeviceSetup (setup, true);
    }
    return err;
}

//==============================================================================
juce::String AudioEngine::Slot::currentName() const
{
    juce::AudioDeviceManager::AudioDeviceSetup s;
    dm.getAudioDeviceSetup (s);
    return dm.getCurrentAudioDevice() != nullptr ? (isInput ? s.inputDeviceName : s.outputDeviceName) : juce::String();
}

bool AudioEngine::Slot::running() const
{
    auto* d = dm.getCurrentAudioDevice();
    return d != nullptr && d->isPlaying();
}

void AudioEngine::Slot::markOpened()
{
    openedAt = progressAt = juce::Time::getMillisecondCounter();
    lastCallbacks = callbacks.load();
}

juce::String AudioEngine::getCurrentInputName() const    { return inSlot.currentName(); }
juce::String AudioEngine::getCurrentOutputName() const   { return outSlot.currentName(); }
juce::String AudioEngine::getCurrentMonitorName() const  { return monSlot.currentName(); }
bool AudioEngine::isOutputRunning() const                { return outSlot.running(); }
bool AudioEngine::isInputRunning() const                 { return inSlot.running(); }
bool AudioEngine::isMonitorRunning() const               { return monSlot.running(); }

bool AudioEngine::isMainRunning() const
{
    return outSlot.running() && (inSlot.wanted.isEmpty() || inSlot.running());
}

double AudioEngine::getSampleRate() const
{
    auto* d = mainDM.getCurrentAudioDevice();
    return d != nullptr ? d->getCurrentSampleRate() : 0.0;
}

double AudioEngine::getInputSampleRate() const
{
    auto* d = inputDM.getCurrentAudioDevice();
    return d != nullptr ? d->getCurrentSampleRate() : 0.0;
}

int AudioEngine::getBufferSize() const
{
    auto* d = mainDM.getCurrentAudioDevice();
    return d != nullptr ? d->getCurrentBufferSizeSamples() : 0;
}

juce::Array<int> AudioEngine::getAvailableBufferSizes() const
{
    if (auto* d = mainDM.getCurrentAudioDevice())
        return d->getAvailableBufferSizes();
    return {};
}

//==============================================================================
// Anti-repliement

void AudioEngine::AntiAlias::update (double srcRate, double dstRate) noexcept
{
    if (srcRate == src && dstRate == dst) return;
    src = srcRate; dst = dstRate;
    const bool want = dstRate > 0 && srcRate > dstRate * 1.02;
    if (want)
    {
        const double fc = std::min (dstRate * 0.45, 20000.0);
        const double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };      // Butterworth d'ordre 8
        for (int i = 0; i < 4; ++i) f4[i].setLowPass (srcRate, fc, q[i]);
        if (! on) reset();
    }
    on = want;
}

void AudioEngine::AntiAlias::process (float* x, int n) noexcept
{
    if (! on) return;
    for (auto& f : f4)
        for (int s = 0; s < n; ++s) x[s] = f.process (x[s]);
}

//==============================================================================
// Micro : entrée seule, à son propre rythme. C'est ici que la voix est traitée.

void AudioEngine::InputCallback::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    rate = device->getCurrentSampleRate();
    const int block = device->getCurrentBufferSizeSamples();
    const int burst = std::max (block, (int) std::lround (rate * 0.01));     // paquets de 10 ms (Windows)
    for (auto* v : { &mono, &voiceOut, &monV, &cableV })
        v->assign ((size_t) kChunk, 0.0f);

    picker.prepare (rate);
    owner.voice.prepare (rate, std::min (block, kChunk));
    limiter.prepare (rate);
    aaCable = {}; aaMonitor = {};

    for (auto* b : { &owner.voiceBridge, &owner.monitorVoiceBridge })
    {
        b->setSourceRate (rate);
        b->setSourceBlock (burst);
        b->setTargetShape (1.0, rate * 0.002);       // réglé par simulation de la boucle WASAPI (dérive ±300 ppm, retards du fil)
    }
}

void AudioEngine::InputCallback::audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                                                   float* const* outputs, int numOutputs,
                                                                   int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    // Les nombres « dénormaux » (traînes de filtres qui tendent vers 0) font exploser le CPU
    // sur un silence parfait : on les force à 0 pendant tout le traitement.
    const juce::ScopedNoDenormals noDenormals;
    owner.inSlot.callbacks.fetch_add (1, std::memory_order_relaxed);
    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputs[ch], numSamples);

    const float* c0 = nullptr;
    const float* c1 = nullptr;
    for (int ch = 0; ch < numInputs; ++ch)
    {
        if (inputs[ch] == nullptr) continue;
        if (c0 == nullptr) c0 = inputs[ch];
        else if (c1 == nullptr) c1 = inputs[ch];
    }

    for (int done = 0; done < numSamples;)
    {
        const int n = std::min (numSamples - done, kChunk);
        processChunk (c0 != nullptr ? c0 + done : nullptr, c1 != nullptr ? c1 + done : nullptr, n);
        done += n;
    }
    owner.micChannelInUse.store (c1 != nullptr ? picker.getChoice() : -1, std::memory_order_relaxed);
}

void AudioEngine::InputCallback::processChunk (const float* c0, const float* c1, int n)
{
    auto& e = owner;
    auto keepMax = [] (std::atomic<float>& a, float v) { if (v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };

    // 1) Micro -> mono (canal choisi automatiquement, voir MicChannelPicker)
    picker.process (c0, c1, mono.data(), n, e.micChannelMode.load (std::memory_order_relaxed));
    float pin = 0;
    for (int s = 0; s < n; ++s) pin = std::max (pin, std::abs (mono[(size_t) s]));
    keepMax (e.inPeak, pin);

    // 2) Effet de voix
    e.voice.process (mono.data(), voiceOut.data(), n);

    // 3) Protection : limiteur transparent (rien ne change sous -1 dBFS), sauf pour les
    //    recréations OBS qui gardent l'écrêtage d'OBS (fidélité).
    const bool obs = e.voice.isObsOutput();
    e.obsOutput.store (obs, std::memory_order_relaxed);
    {
        float pv = 0;
        for (int s = 0; s < n; ++s) pv = std::max (pv, std::abs (voiceOut[(size_t) s]));
        keepMax (e.voiceSendPeak, pv);
    }
    limiter.process (voiceOut.data(), n, obs);
    {
        const float g = limiter.takeMinGain();
        if (g < e.limiterGainUi.load (std::memory_order_relaxed)) e.limiterGainUi.store (g, std::memory_order_relaxed);
        float pv = 0;
        for (int s = 0; s < n; ++s) pv = std::max (pv, std::abs (voiceOut[(size_t) s]));
        keepMax (e.voicePeakUi, pv);
    }

    // 4) « Tester ma voix » : on garde ce que les autres entendent (sans la soundboard)
    if (e.testState.load (std::memory_order_acquire) == testRecording)
    {
        const int len = e.testLen.load (std::memory_order_relaxed);
        int pos = e.testPos.load (std::memory_order_relaxed);
        const int k = juce::jmin (n, len - pos);
        for (int s = 0; s < k; ++s)
            e.testBuf[(size_t) (pos + s)] = obs ? vdsp::hardClip (voiceOut[(size_t) s]) : vdsp::kneeClip (voiceOut[(size_t) s]);
        pos += juce::jmax (0, k);
        e.testPos.store (pos, std::memory_order_relaxed);
        if (pos >= len) e.testState.store (testReady, std::memory_order_release);
    }

    // 5) Écoute de soi : voix avec effet ou brute, au volume « voix » (le reste est fait côté casque)
    {
        const float vVol = e.monitorEnabled.load (std::memory_order_relaxed) ? e.monitorVoiceVolume.load (std::memory_order_relaxed) : 0.0f;
        const float* v = e.monitorMode.load (std::memory_order_relaxed) == rawVoice ? mono.data() : voiceOut.data();
        for (int s = 0; s < n; ++s) monV[(size_t) s] = v[s] * vVol;
        aaMonitor.update (rate, e.monRate.load (std::memory_order_relaxed));
        aaMonitor.process (monV.data(), n);
        e.monitorVoiceBridge.push (monV.data(), n);
    }

    // 6) Vers la sortie CABLE
    std::copy (voiceOut.begin(), voiceOut.begin() + n, cableV.begin());
    aaCable.update (rate, e.outRate.load (std::memory_order_relaxed));
    aaCable.process (cableV.data(), n);
    e.voiceBridge.push (cableV.data(), n);
}

//==============================================================================
// Sortie CABLE : voix (pont du micro) + soundboard

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    const double fs = device->getCurrentSampleRate();
    const int block = device->getCurrentBufferSizeSamples();
    // Sous Windows (mode partagé), le moteur audio travaille par tranches de 10 ms : même avec un
    // petit tampon, les appels arrivent par rafales de 10 ms. Les ponts doivent prévoir cette rafale.
    const int burst = std::max (block, (int) std::lround (fs * 0.01));
    outRate = fs;
    outBlock = burst;
    sounds.prepare (fs);
    monitorSoundBridge.setSourceRate (fs);
    monitorSoundBridge.setSourceBlock (burst);
    voiceBridge.resetReader();       // le lecteur de ce pont, c'est nous (fil pas encore démarré)
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const*, int,
                                                    float* const* outputs, int numOutputs,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    outSlot.callbacks.fetch_add (1, std::memory_order_relaxed);
    int done = 0;
    while (done < numSamples)
    {
        const int n = std::min (kChunk, numSamples - done);
        processOutput (outputs, numOutputs, done, n);
        done += n;
    }
}

void AudioEngine::processOutput (float* const* outputs, int numOutputs, int offset, int n)
{
    // 1) Voix (déjà traitée dans le fil du micro, recalée sur l'horloge de CABLE par le pont)
    voiceBridge.pull (voiceIn.data(), n, outRate.load (std::memory_order_relaxed), outBlock.load (std::memory_order_relaxed));
    voiceUnderruns.store (voiceBridge.getUnderrunsForTests(), std::memory_order_relaxed);

    // 2) Soundboard
    std::fill (sbL.begin(), sbL.begin() + n, 0.0f);
    std::fill (sbR.begin(), sbR.begin() + n, 0.0f);
    sounds.render (sbL.data(), sbR.data(), n);

    // 3) Sortie principale (vers CABLE Input) : protection transparente, ou écrêtage « comme OBS »
    const bool obs = obsOutput.load (std::memory_order_relaxed);
    float pout = 0;
    for (int ch = 0; ch < numOutputs; ++ch)
    {
        float* out = outputs[ch];
        if (out == nullptr) continue;
        out += offset;
        const float* sb = (ch % 2 == 0) ? sbL.data() : sbR.data();
        for (int s = 0; s < n; ++s)
        {
            const float x = vdsp::sanitize (voiceIn[(size_t) s] + sb[s]);
            const float v = obs ? vdsp::hardClip (x) : vdsp::kneeClip (x);
            out[s] = v;
            pout = std::max (pout, std::abs (v));
        }
    }
    if (pout > outPeak.load (std::memory_order_relaxed)) outPeak.store (pout, std::memory_order_relaxed);

    // 4) Sons vers le casque (au volume « sons »)
    const float sVol = monitorEnabled.load (std::memory_order_relaxed) && monitorSounds.load (std::memory_order_relaxed)
                         ? monitorSoundsVolume.load (std::memory_order_relaxed) : 0.0f;
    for (int s = 0; s < n; ++s)
    {
        sbML[(size_t) s] = sbL[(size_t) s] * sVol;
        sbMR[(size_t) s] = sbR[(size_t) s] * sVol;
    }
    monitorSoundBridge.push (sbML.data(), sbMR.data(), n);
}

//==============================================================================
// Casque

void AudioEngine::MonitorCallback::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    rate = device->getCurrentSampleRate();
    block = std::max (device->getCurrentBufferSizeSamples(), (int) std::lround (rate * 0.01));   // rafales de 10 ms
    const size_t cap = (size_t) std::max (device->getCurrentBufferSizeSamples(), 4096);
    tmpV.assign (cap, 0.0f);
    tmpL.assign (cap, 0.0f);
    tmpR.assign (cap, 0.0f);
    protector.prepare (rate);
    owner.monRate = rate;
    owner.monitorVoiceBridge.resetReader();
    owner.monitorSoundBridge.resetReader();
}

void AudioEngine::MonitorCallback::audioDeviceIOCallbackWithContext (const float* const*, int,
                                                                     float* const* outputs, int numOutputs,
                                                                     int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    owner.monSlot.callbacks.fetch_add (1, std::memory_order_relaxed);
    if (! owner.monitorEnabled.load (std::memory_order_relaxed) || numSamples > (int) tmpL.size())
    {
        for (int ch = 0; ch < numOutputs; ++ch)
            if (outputs[ch] != nullptr)
                juce::FloatVectorOperations::clear (outputs[ch], numSamples);
        return;
    }

    owner.monitorVoiceBridge.pull (tmpV.data(), numSamples, rate, block);
    owner.monitorSoundBridge.pull (tmpL.data(), tmpR.data(), numSamples, rate, block);
    for (int s = 0; s < numSamples; ++s)
    {
        tmpL[(size_t) s] = vdsp::sanitize (tmpV[(size_t) s] + tmpL[(size_t) s]);
        tmpR[(size_t) s] = vdsp::sanitize (tmpV[(size_t) s] + tmpR[(size_t) s]);
    }

    if (owner.monitorProtect.load (std::memory_order_relaxed))
        protector.process (tmpL.data(), tmpR.data(), numSamples, vdsp::dbToGain (owner.monitorCeilingDb.load (std::memory_order_relaxed)));

    const float vol = owner.monitorVolume.load (std::memory_order_relaxed);
    float pm = 0;
    for (int s = 0; s < numSamples; ++s)
    {
        tmpL[(size_t) s] = juce::jlimit (-1.0f, 1.0f, tmpL[(size_t) s] * vol);
        tmpR[(size_t) s] = juce::jlimit (-1.0f, 1.0f, tmpR[(size_t) s] * vol);
        pm = std::max (pm, std::max (std::abs (tmpL[(size_t) s]), std::abs (tmpR[(size_t) s])));
    }
    if (pm > owner.monPeak.load (std::memory_order_relaxed)) owner.monPeak.store (pm, std::memory_order_relaxed);

    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::copy (outputs[ch], ch % 2 == 0 ? tmpL.data() : tmpR.data(), numSamples);
}

//==============================================================================
// Surveillance des périphériques : micro / sortie / casque débranchés, sortie de veille.

namespace
{
    /** Windows renomme parfois un périphérique rebranché sur un autre port USB :
        « Microphone (fifine) » devient « Microphone (2- fifine) ». On ignore ce préfixe. */
    juce::String withoutPortPrefix (const juce::String& name)
    {
        juce::String out;
        for (int i = 0; i < name.length(); ++i)
        {
            out << juce::String::charToString (name[i]);
            if (name[i] == '(')
            {
                int j = i + 1;
                while (j < name.length() && juce::CharacterFunctions::isDigit (name[j])) ++j;
                if (j > i + 1 && j + 1 < name.length() && name[j] == '-' && name[j + 1] == ' ')
                    i = j + 1;
            }
        }
        return out;
    }

    /** Nom exact s'il est là, sinon la même chose rebranchée ailleurs, sinon vide. */
    juce::String findPresent (const juce::StringArray& names, const juce::String& wanted)
    {
        if (names.contains (wanted)) return wanted;
        const auto key = withoutPortPrefix (wanted);
        for (auto& n : names)
            if (withoutPortPrefix (n) == key) return n;
        return {};
    }
}

bool AudioEngine::supervise (Slot& slot, const std::function<juce::String()>& reopen, const juce::String& missingMessage)
{
    bool changed = false;
    juce::StringArray names;
    if (auto* t = slot.dm.getCurrentDeviceTypeObject())
        names = t->getDeviceNames (slot.isInput);

    const auto present = findPresent (names, slot.wanted);
    const bool ok = present.isNotEmpty();
    if (ok) slot.wanted = present;                  // rebranché sur un autre port : on suit le nouveau nom
    const bool wasMissing = slot.missing;
    slot.missing = ! ok;

    if (! ok)
    {
        // Débranché : on ferme tout de suite (sinon Windows / JUCE basculeraient sur le
        // périphérique par défaut, et ta voix pourrait partir dans les haut-parleurs).
        if (slot.dm.getCurrentAudioDevice() != nullptr)
        {
            slot.dm.closeAudioDevice();
            changed = true;
        }
        const auto msg = missingMessage.replace ("%NAME%", slot.wanted);
        if (slot.problem != msg) { slot.problem = msg; changed = true; }
        return changed;
    }

    const bool open = slot.dm.getCurrentAudioDevice() != nullptr;
    const bool nameOk = open && slot.currentName() == slot.wanted;

    // Carte « figée » (sortie de veille) : ouverte, mais plus aucun appel audio depuis 4,5 s
    const auto now = juce::Time::getMillisecondCounter();
    const auto count = slot.callbacks.load();
    if (count != slot.lastCallbacks) { slot.lastCallbacks = count; slot.progressAt = now; }
    const bool stalled = open && slot.running() && now - slot.progressAt > kStallMs;
    // réouverture « de secours » (figée, mauvais nom, échec d'ouverture) : pas plus d'une fois / 3 s
    const bool mayRetry = now - slot.openedAt > slot.retryMs;

    if (wasMissing || (mayRetry && ((open && ! nameOk) || stalled || ! open)))
    {
        const auto err = reopen();
        const bool nowOpen = slot.dm.getCurrentAudioDevice() != nullptr;
        slot.retryMs = err.isEmpty() && nowOpen ? kRetryMs : std::min<juce::uint32> (slot.retryMs * 2, 30000);
        // (un nouvel échec identique ne rafraîchit pas l'interface pour rien)
        if (slot.problem != err || nowOpen != open || wasMissing) changed = true;
        slot.problem = err;
    }
    else if (slot.problem.isNotEmpty() && slot.running())
    {
        slot.problem.clear();
        changed = true;
    }
    return changed;
}

void AudioEngine::checkDevices()
{
    if (checking) return;
    checking = true;
    bool changed = false;

    //------------------------------------------------------------------ sortie CABLE + micro
    if (mainWanted)
    {
        if (auto* t = mainDM.getCurrentDeviceTypeObject())
            t->scanForDevices();
        changed |= supervise (outSlot, [this] { return openOutputInternal (outSlot.wanted, wantedBuffer); },
                              juce::String::fromUTF8 ("« %NAME% » est débranché. VoixLab le reprendra tout seul dès qu'il revient."));

        if (inSlot.wanted.isNotEmpty())
        {
            if (auto* t = inputDM.getCurrentDeviceTypeObject())
                t->scanForDevices();
            changed |= supervise (inSlot, [this] { return openInputInternal (inSlot.wanted); },
                                  juce::String::fromUTF8 ("Micro « %NAME% » débranché. VoixLab le reprendra tout seul dès qu'il revient."));
        }
        if (changed) updateDeviceProblem();
    }

    //------------------------------------------------------------------ casque (M'écouter)
    if (monSlot.wanted.isNotEmpty())
    {
        if (auto* t = monitorDM.getCurrentDeviceTypeObject())
            t->scanForDevices();
        changed |= supervise (monSlot, [this] { return openMonitorInternal (monSlot.wanted); },
                              juce::String::fromUTF8 ("Casque « %NAME% » débranché : en attente."));
    }

    checking = false;
    if (changed && onDevicesChanged)
        onDevicesChanged();
}

void AudioEngine::addDeviceTypeForTests (std::unique_ptr<juce::AudioIODeviceType> forInput,
                                         std::unique_ptr<juce::AudioIODeviceType> forMain,
                                         std::unique_ptr<juce::AudioIODeviceType> forMonitor)
{
    const auto name = forMain->getTypeName();
    inputDM.addAudioDeviceType (std::move (forInput));
    mainDM.addAudioDeviceType (std::move (forMain));
    monitorDM.addAudioDeviceType (std::move (forMonitor));
    deviceTypeName = name;
    inputDM.setCurrentAudioDeviceType (name, true);
    mainDM.setCurrentAudioDeviceType (name, true);
    monitorDM.setCurrentAudioDeviceType (name, true);
    monitorDM.closeAudioDevice();
}

//==============================================================================
juce::AudioIODeviceType* AudioEngine::uiDeviceType()
{
    // Mode partagé (« Windows Audio ») de préférence : il cohabite avec le reste, même en mode exclusif ailleurs
    auto& types = monitorDM.getAvailableDeviceTypes();
    for (const char* wanted : { "Windows Audio", "DirectSound", "ALSA", "CoreAudio" })
        for (auto* t : types)
            if (t->getTypeName() == wanted)
                return t;
    return monitorDM.getCurrentDeviceTypeObject();
}

void AudioEngine::startVoiceTest (double seconds)
{
    if (! isMainRunning()) return;
    const double fs = getInputSampleRate() > 0 ? getInputSampleRate() : 48000.0;    // la voix est traitée au rythme du micro
    testState = testIdle;                                   // le fil audio arrête d'écrire
    testRate = fs;
    testLen = juce::jlimit (1, (int) testBuf.size(), (int) (seconds * fs));
    testPos = 0;
    testState.store (testRecording, std::memory_order_release);
}

float AudioEngine::getVoiceTestProgress() const
{
    const int len = testLen.load();
    return len > 0 ? juce::jlimit (0.0f, 1.0f, (float) testPos.load() / (float) len) : 0.0f;
}

bool AudioEngine::playVoiceTest()
{
    if (testState.load (std::memory_order_acquire) != testReady) return false;
    const bool ok = uiSounds.playRecording (testBuf.data(), testLen.load(), testRate.load());
    testState = testIdle;
    return ok;
}
