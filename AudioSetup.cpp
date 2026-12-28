#include "AudioSetup.h"
#include "Cables.h"

namespace
{
juce::String tr (const char* s) { return juce::String::fromUTF8 (s); }
juce::String samplesText (int n, double rate)
{
    juce::String t (n);
    t << tr (" échantillons");
    if (rate > 0) t << " (" << juce::String (1000.0 * n / rate, 1).replaceCharacter ('.', ',') << " ms)";
    return t;
}
}

//==============================================================================
Journal::Journal (Settings& s) : file (s.getFolder().getChildFile ("journal.txt"))
{
    if (file.existsAsFile() && file.getSize() < 100000) lines.addLines (file.loadFileAsString());
    lines.removeEmptyStrings();
}

void Journal::add (const juce::String& text)
{
    lines.add (juce::Time::getCurrentTime().formatted ("%d/%m %H:%M:%S  ") + text.replaceCharacters ("\r\n", "  "));
    while (lines.size() > kMaxLines) lines.remove (0);
    file.getParentDirectory().createDirectory();
    file.replaceWithText (lines.joinIntoString ("\n") + "\n");
}

void Journal::clear() { lines.clear(); file.deleteFile(); }

//==============================================================================
bool GainFinder::feed (float peak, float gain)
{
    if (! running) return false;
    peaks.push_back (peak / juce::jmax (1.0e-3f, gain));              // niveau d'origine du micro
    if (juce::Time::getMillisecondCounterHiRes() < endMs) return false;
    running = false;
    // Niveau des syllabes fortes (90e centile des crêtes où tu parles), amené à -10 dB
    std::vector<float> voiced;
    for (float p : peaks) if (p > 0.0032f) voiced.push_back (p);      // > -50 dB
    ok = voiced.size() >= 15;
    if (! ok) return true;
    std::sort (voiced.begin(), voiced.end());
    db = juce::jlimit (-12.0f, 24.0f, std::round (-10.0f - juce::Decibels::gainToDecibels (voiced[voiced.size() * 9 / 10])));
    return true;
}

//==============================================================================
AudioSetup::AudioSetup (AudioEngine& e, Settings& s) : journal (s), engine (e), settings (s)
{
    cables::load (settings);
    // Avant la 2.5, il n'y avait qu'une taille de tampon choisie à la main
    mode = (Mode) juce::jlimit (0, 3, settings.getInt ("audio.mode", settings.getInt ("audio.buffer", 0) > 0 ? (int) manual : (int) balanced));
}

juce::String AudioSetup::findCable (bool mixersToo) { return cables::best (engine.getOutputNames(), mixersToo); }
juce::String AudioSetup::callMic() const { return cables::micText (engine.getWantedOutput(), engine.getInputNames()); }

void AudioSetup::openSaved (bool otherDriver)
{
    auto type = settings.getString ("audio.type", engine.getPreferredDeviceType());
    if (! engine.getDeviceTypeNames().contains (type)) type = engine.getPreferredDeviceType();
    engine.setDeviceType (type);
    const auto inputs = engine.getInputNames(), outputs = engine.getOutputNames();

    // Micro absent (casque éteint, prise débranchée) : on l'attend. En prendre un autre d'office, c'est parler dans la webcam sans le savoir.
    const auto saved = [&] (const char* key, const juce::StringArray& names)
    {
        const auto name = settings.getString (key), here = AudioEngine::findPresent (names, name);
        return here.isNotEmpty() || otherDriver ? here : name;
    };
    auto in = saved ("audio.in", inputs);
    if (in.isEmpty())
    {
        in = engine.getDefaultInputName();
        if (cables::isCable (in)) for (auto& i : inputs) if (! cables::isCable (i)) { in = i; break; }       // un câble tout juste installé se met souvent par défaut
    }
    auto out = settings.getString ("audio.out");
    if (const auto here = AudioEngine::findPresent (outputs, out); here.isNotEmpty()) out = here;
    else if (out.isEmpty() || otherDriver || ! cables::isCable (out))              // un câble absent reste choisi, on l'attend
        if (const auto cable = findCable (false); cable.isNotEmpty()) out = cable;      // sinon rien : jamais les enceintes d'office

    auto headset = saved ("monitor.device", outputs);
    if (headset.isEmpty() || headset == out)
    {
        headset = engine.getDefaultOutputName();
        if (headset == out || cables::isCable (headset))
        {
            headset = {};
            for (auto& o : outputs) if (! cables::isCable (o) && o != out) { headset = o; break; }
        }
    }
    settings.set ("monitor.device", headset);
    engine.uiSounds.setPreferredOutput (headset, settings.getString ("monitor.cable") == headset);
    engine.setReserve (mode == performance ? AudioEngine::Reserve::shortest : mode == studio ? AudioEngine::Reserve::comfortable : AudioEngine::Reserve::normal);
    open (in, out, settings.getInt ("audio.buffer", 0));
}

void AudioSetup::open (const juce::String& in, const juce::String& out, int buffer)
{
    const auto oldIn = engine.getWantedInput(), oldOut = engine.getWantedOutput();
    const int oldBuffer = engine.getWantedBuffer();
    const bool worked = engine.isOutputRunning();

    lastProblem = engine.openMain (in, out, buffer);
    // Un tampon refusé par le pilote ne doit pas laisser sans son : on reprend le réglage d'avant
    if (! engine.isOutputRunning() && worked && out == oldOut && buffer != oldBuffer)
    {
        journal.add (tr ("Tampon refusé : ") + juce::String (buffer) + tr (", retour à ") + juce::String (oldBuffer));
        lastProblem = engine.openMain (in, out, oldBuffer);
        buffer = oldBuffer;
    }
    juce::ignoreUnused (oldIn);
    // Appareil absent : le dire tout de suite, au lieu d'un message du pilote remplacé deux secondes plus tard
    if (lastProblem.isNotEmpty()) { engine.checkDevices(); lastProblem = engine.getDeviceProblem(); }
    settings.set ("audio.in", in);
    settings.set ("audio.out", out);
    settings.set ("audio.buffer", buffer);
    const auto h = engine.getHealth();
    journal.add (lastProblem.isNotEmpty() ? tr ("Ouverture incomplète : ") + lastProblem
                                          : nameOf (mode) + tr (" : micro ") + juce::String (juce::roundToInt (h.inRate)) + " Hz / " + juce::String (h.inBlock)
                                            + tr (", sortie ") + juce::String (juce::roundToInt (h.outRate)) + " Hz / " + juce::String (h.outBlock));
    stableSince = 0;
    cutsAtStart = engine.getHealth().callCuts;
    cutsSince = juce::Time::getMillisecondCounter();
    told = false;
    if (applyMonitor) applyMonitor();
    if (onChanged) onChanged();
}

void AudioSetup::setDriver (const juce::String& type)
{
    if (type.isEmpty() || type == engine.getDeviceType()) return;
    settings.set ("audio.type", type);
    settings.set ("audio.buffer", 0);
    if (mode == manual) { mode = balanced; settings.set ("audio.mode", (int) mode); }
    openSaved (true);
    if (mode != balanced) setMode (mode);                    // les tailles possibles dépendent du pilote
}

void AudioSetup::setInput (const juce::String& n)  { if (n.isNotEmpty()) open (n, engine.getWantedOutput(), settings.getInt ("audio.buffer", 0)); }
void AudioSetup::setOutput (const juce::String& n)
{
    if (n.isEmpty()) return;
    open (engine.getWantedInput(), n, mode == manual ? settings.getInt ("audio.buffer", 0) : 0);
    if (mode == performance || mode == studio) setMode (mode);
}

void AudioSetup::setHeadset (const juce::String& n, bool evenCable)
{
    settings.set ("monitor.device", n);
    if (evenCable) { settings.set ("monitor.cable", n); cables::distrust (settings, n); }          // finalement un casque
    engine.uiSounds.setPreferredOutput (n, settings.getString ("monitor.cable") == n);
    if (applyMonitor) applyMonitor();
    if (onChanged) onChanged();
}

void AudioSetup::setMicChannel (int m)
{
    engine.micChannelMode = juce::jlimit (0, 3, m);
    settings.set ("audio.micChannel", engine.micChannelMode.load());
}

void AudioSetup::useCable()
{
    const auto now = engine.getWantedOutput(), c = findCable();
    if (c.isNotEmpty() && c != now && ! (cables::isCable (now) && engine.getOutputNames().contains (now))) setOutput (c);
}

juce::String AudioSetup::getProblem() const
{
    const auto p = engine.getDeviceProblem();
    return p.isNotEmpty() ? p : engine.isMainRunning() ? juce::String() : lastProblem.isNotEmpty() ? lastProblem : tr ("Choisis un micro et une sortie.");
}

//==============================================================================
juce::String AudioSetup::nameOf (Mode m)
{
    switch (m) { case performance: return "Performance"; case balanced: return tr ("Équilibré"); case studio: return "Studio"; case manual: break; }
    return tr ("Réglage manuel");
}

int AudioSetup::bufferFor (Mode m) const
{
    if (m == balanced) return 0;
    if (m == manual) return settings.getInt ("audio.buffer", 0);
    const auto sizes = engine.getAvailableBufferSizes();
    if (sizes.isEmpty()) return 0;
    const double rate = juce::jmax (8000.0, engine.getSampleRate());
    int best = 0;
    for (int s : sizes)
    {
        if (m == performance && s >= rate * 0.0026 && (best == 0 || s < best)) best = s;           // le plus court raisonnable
        if (m == studio && s >= rate * 0.02 && (best == 0 || s < best)) best = s;                   // au moins 20 ms
    }
    if (m == studio && best == 0) for (int s : sizes) best = juce::jmax (best, s);
    return best;
}

juce::String AudioSetup::describe (Mode m) const
{
    switch (m)
    {
        case performance: return tr ("Réserve courte et affichage allégé, pour réduire le délai.");
        case balanced:    return tr ("Ajuste la réserve selon la stabilité de ton PC.");
        case studio:      return tr ("Réserve large, pour ne jamais couper. Un peu plus de délai.");
        case manual:      break;
    }
    return tr ("Taille de tampon choisie dans les réglages avancés.");
}

void AudioSetup::setMode (Mode m)
{
    mode = m;
    settings.set ("audio.mode", (int) m);
    engine.setReserve (m == performance ? AudioEngine::Reserve::shortest : m == studio ? AudioEngine::Reserve::comfortable : AudioEngine::Reserve::normal);
    const int want = bufferFor (m);
    const auto sizes = engine.getAvailableBufferSizes();
    const int now = engine.getBufferSize();
    // Même taille en pratique : inutile de rouvrir (et de couper le son une fraction de seconde)
    if (engine.isOutputRunning() && want == now) { settings.set ("audio.buffer", want); journal.add (nameOf (m) + tr (" : tampon inchangé, ") + samplesText (now, engine.getSampleRate())); stableSince = 0; told = false; if (onChanged) onChanged(); }
    else open (engine.getWantedInput(), engine.getWantedOutput(), want);
}

void AudioSetup::setBuffer (int samples)
{
    mode = samples > 0 ? manual : balanced;
    settings.set ("audio.mode", (int) mode);
    engine.setReserve (AudioEngine::Reserve::normal);
    open (engine.getWantedInput(), engine.getWantedOutput(), samples);
}

//==============================================================================
juce::String AudioSetup::snapshot() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("type", engine.getDeviceType());
    o->setProperty ("in", engine.getWantedInput());
    o->setProperty ("out", engine.getWantedOutput());
    o->setProperty ("buffer", settings.getInt ("audio.buffer", 0));
    o->setProperty ("mode", (int) mode);
    return juce::JSON::toString (juce::var (o), true);
}

void AudioSetup::watch()
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto h = engine.getHealth();
    if (! engine.isMainRunning()) { stableSince = 0; return; }
    const int cuts = h.callCuts - cutsAtStart;
    if (cuts != cutsSeen) { cutsSeen = cuts; stableSince = now; }
    if (stableSince == 0) stableSince = now;

    // Une minute sans coupure : ce réglage est bon à garder
    if (now - stableSince > 60000)
    {
        const auto s = snapshot();
        if (s != stableCandidate) { stableCandidate = s; settings.set ("audio.stable", s); }
    }
    // Plus de 6 coupures en moins de 2 minutes (hors démarrage) : ce mode est trop juste pour ce PC
    if (! told && mode != studio && now - cutsSince > 10000 && now - cutsSince < 120000 && cuts > 6)
    {
        told = true;
        journal.add (tr ("Coupures répétées en mode ") + nameOf (mode) + " : " + juce::String (cuts));
        if (onUnstable) onUnstable();
    }
    if (now - cutsSince >= 120000) { cutsSince = now - 10000; cutsAtStart = h.callCuts; cutsSeen = 0; }
}

bool AudioSetup::hasStable() const
{
    const auto s = settings.getString ("audio.stable");
    return s.isNotEmpty() && s != snapshot();
}

bool AudioSetup::restoreStable()
{
    const auto v = juce::JSON::parse (settings.getString ("audio.stable"));
    if (! v.isObject()) return false;
    settings.set ("audio.type", v["type"].toString());
    settings.set ("audio.in", v["in"].toString());
    settings.set ("audio.out", v["out"].toString());
    settings.set ("audio.buffer", (int) v["buffer"]);
    mode = (Mode) juce::jlimit (0, 3, (int) v["mode"]);
    settings.set ("audio.mode", (int) mode);
    journal.add (tr ("Retour au dernier réglage stable : ") + nameOf (mode));
    openSaved();
    return engine.isOutputRunning();
}
