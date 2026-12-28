#include "Soundboard.h"
#include "MediaDecoder.h"
#include "Resampler.h"
#include <map>
#include <set>

void SoundData::setAudio (juce::AudioBuffer<float>& audio, double rate)
{
    sampleRate = rate;
    frames = audio.getNumSamples();
    channels = juce::jlimit (1, 2, audio.getNumChannels());
    const float* l = audio.getReadPointer (0);
    const float* r = audio.getReadPointer (channels > 1 ? 1 : 0);

    // Fichier corrompu (WAV flottant avec NaN / infini, valeurs délirantes) : on nettoie
    float peak = 0.0f;
    for (int c = 0; c < channels; ++c)
    {
        float* d = audio.getWritePointer (c);
        for (int i = 0; i < frames; ++i)
        {
            const float a = std::abs (d[i]);
            if (! (a <= 8.0f)) d[i] = a <= 1.0e6f ? (d[i] > 0 ? 8.0f : -8.0f) : 0.0f;
            peak = std::max (peak, std::abs (d[i]));
        }
    }

    // Partie utile : sans le blanc du début (les mp3 en ont toujours) ni celui de la fin
    {
        const float silence = std::max (peak * 0.003f, 1.0e-4f);
        int a = 0, b = frames - 1;
        while (a < frames && std::abs (l[a]) < silence && std::abs (r[a]) < silence) ++a;
        while (b > a && std::abs (l[b]) < silence && std::abs (r[b]) < silence) --b;
        firstFrame = a >= frames ? 0 : std::max (0, a - (int) (rate * 0.003));
        lastFrame  = a >= frames ? frames : std::min (frames, b + (int) (rate * 0.03));
    }

    // Volume « perçu » : moyenne des passages non silencieux (blocs de 50 ms)
    {
        const int block = std::max (64, (int) (rate * 0.05));
        double activeSum = 0; int activeCount = 0;
        for (int pos = 0; pos < frames; pos += block)
        {
            const int n = std::min (block, frames - pos);
            double sum = 0;
            for (int i = pos; i < pos + n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                sum += (double) m * m;
            }
            const double ms = sum / n;
            if (ms > 1.0e-5) { activeSum += ms; ++activeCount; }   // > -50 dB
        }
        if (activeCount > 0 && peak > 0.0f)
        {
            const float loudness = (float) std::sqrt (activeSum / activeCount);
            const float target = 0.1f;                              // ~ -20 dB RMS
            normGain = juce::jlimit (0.25f, 6.0f, std::min (target / loudness, 2.0f / peak));
        }
    }

    // Forme d'onde (racine : les passages calmes restent visibles)
    wave.assign ((size_t) kWaveBins, 0.0f);
    if (peak > 0.0f)
        for (int b = 0; b < kWaveBins; ++b)
        {
            const int s0 = (int) ((juce::int64) frames * b / kWaveBins);
            const int s1 = std::max (s0 + 1, (int) ((juce::int64) frames * (b + 1) / kWaveBins));
            float pk = 0;
            for (int i = s0; i < std::min (s1, frames); ++i)
                pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
            wave[(size_t) b] = std::sqrt (pk / peak);
        }

    // 16 bits, échelle calée sur la crête
    scale = peak > 0.0f ? peak / 32767.0f : 1.0f / 32768.0f;
    const float inv = 1.0f / scale;
    pcm.resize ((size_t) frames * (size_t) channels);
    for (int c = 0; c < channels; ++c)
    {
        const float* d = audio.getReadPointer (c);
        std::int16_t* o = pcm.data() + c;
        for (int i = 0; i < frames; ++i, o += channels)
            *o = (std::int16_t) juce::jlimit (-32767, 32767, juce::roundToInt (d[i] * inv));
    }
}

//==============================================================================
void SoundPlayer::prepare (double sampleRate)
{
    vdsp::SincKernel::get();                             // table calculée ici, jamais sur le fil audio
    const juce::SpinLock::ScopedLockType sl (lock);
    rate = sampleRate;
    fadeStep = (float) (1.0 / (sampleRate * 0.015));     // fondu de sortie de 15 ms
    fastFadeStep = (float) (1.0 / (sampleRate * 0.005)); // son remplacé : 5 ms
    gainSmooth = (float) (1.0 - std::exp (-1.0 / (sampleRate * 0.006)));
    limiter.prepare (sampleRate);
    quietFor = 1 << 20;
}

/** Réglages d'une voix. Positions entières : un son à la fréquence de la sortie reste une copie exacte, même en boucle. */
void SoundPlayer::setRegion (Voice& v, const SoundOptions& o)
{
    const auto& d = *v.data;
    const double n = (double) d.frames;
    const bool cutStart = o.start > 0.0005f, cutEnd = o.end < 0.9995f;
    // (une version étirée peut ne contenir qu'une partie du fichier)
    const auto place = [&d, n] (float where) { return juce::jlimit (0.0, n, std::floor (((double) where - d.origin) / d.span * n)); };

    v.loopFrom = cutStart ? place (o.start) : 0.0;
    v.first    = cutStart ? v.loopFrom : (double) d.firstFrame;
    v.last     = cutEnd ? place (o.end) : (o.loop ? n : (double) d.lastFrame);
    if (v.last - v.first < 64.0) { v.first = v.loopFrom = 0.0; v.last = n; }

    v.loop  = o.loop;
    v.gain  = juce::jlimit (0.0f, 3.0f, o.volume);
    v.speed = o.playRate();

    // Fondus choisis : à deux, ils ne dépassent jamais la partie jouée
    v.fadeIn  = (double) juce::jmax (0.0f, o.fadeIn) * d.sampleRate * v.speed;
    v.fadeOut = o.loop ? 0.0 : (double) juce::jmax (0.0f, o.fadeOut) * d.sampleRate * v.speed;
    if (const double both = v.fadeIn + v.fadeOut, room = v.last - v.first; both > room && both > 0.0) { v.fadeIn *= room / both; v.fadeOut *= room / both; }
}

SoundPlayer::Voice* SoundPlayer::freeVoice() noexcept
{
    for (auto& v : voices)
        if (! v.active) return &v;
    return nullptr;
}

SoundPlayer::Ticket SoundPlayer::toggle (const SoundPtr& sound, const SoundOptions& options)
{
    if (sound == nullptr || sound->frames < 2 || blocked.load())
        return 0;

    const auto mode = retrigger.load();
    const bool alone = oneAtATime.load();
    const juce::SpinLock::ScopedLockType sl (lock);

    bool wasPlaying = false;
    for (auto& v : voices)
    {
        if (! v.active || v.stopping || v.data == nullptr) continue;
        const bool same = v.data->key == sound->key;
        if (same) wasPlaying = true;
        if (same ? mode != Retrigger::overlap : alone && ! v.paused)       // (une liste en pause attend son tour)
        {
            v.stopping = true;
            v.fastFade = same && mode == Retrigger::restart;
        }
    }

    if (wasPlaying && mode == Retrigger::stop)
        return 0;
    return start (sound, options);
}

SoundPlayer::Ticket SoundPlayer::play (const SoundPtr& sound, const SoundOptions& options)
{
    if (sound == nullptr || sound->frames < 2 || blocked.load()) return 0;
    const juce::SpinLock::ScopedLockType sl (lock);
    if (oneAtATime.load())
        for (auto& v : voices) if (v.active && ! v.paused) v.stopping = true;
    return start (sound, options);
}

/** (verrou pris) Trouve une place et lance la lecture. */
SoundPlayer::Ticket SoundPlayer::start (const SoundPtr& sound, const SoundOptions& options)
{
    // Trop de sons en même temps : le plus ancien s'efface (fondu court, pas de clic)
    int playing = 0;
    Voice* oldest = nullptr;
    for (auto& v : voices)
        if (v.active && ! v.stopping)
        {
            ++playing;
            if (oldest == nullptr || v.order < oldest->order) oldest = &v;
        }
    if (playing >= kMaxPlaying && oldest != nullptr)
    {
        oldest->stopping = true;
        oldest->fastFade = true;
    }

    Voice* slot = freeVoice();
    if (slot == nullptr)          // tout est pris (y compris les fondus) : on prend le fondu le plus avancé
    {
        for (auto& v : voices)
            if (v.stopping && (slot == nullptr || v.fade < slot->fade)) slot = &v;
        if (slot == nullptr) slot = oldest != nullptr ? oldest : &voices[0];
    }

    slot->data = sound;
    slot->order = ++counter;
    slot->fastFade = false;
    slot->fade = 1.0f;
    slot->played = 0;
    slot->stopping = false;
    slot->paused = false;
    slot->hold = 1.0f;
    setRegion (*slot, options);
    slot->pos = slot->first;
    slot->active = true;
    return slot->order;
}

void SoundPlayer::stopTicket (Ticket t)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices) if (v.active && v.order == t) v.stopping = true;
}

void SoundPlayer::seek (Ticket t, float where)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
    {
        if (! v.active || v.stopping || v.order != t || v.data == nullptr) continue;
        auto next = v;
        next.pos = juce::jlimit (next.first, juce::jmax (next.first, next.last - 1.0), (double) where * next.data->frames);
        next.played = 0;
        auto* slot = freeVoice();
        if (slot == nullptr) { v = next; return; }
        v.stopping = v.fastFade = true;                       // l'ancien endroit s'efface en 5 ms
        v.order = 0;
        *slot = next;
        return;
    }
}

void SoundPlayer::setPaused (Ticket t, bool p)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices) if (v.active && v.order == t) v.paused = p;
}

SoundPlayer::State SoundPlayer::getState (Ticket t) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (t != 0)
    {
        for (auto& v : voices) if (v.active && v.order == t) return v.stopping ? State::gone : v.paused ? State::paused : State::playing;
        for (auto e : ended) if (e == t) return State::finished;
    }
    return State::gone;
}

void SoundPlayer::stop (const juce::String& key)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && v.data && v.data->key == key)
            v.stopping = true;
}

void SoundPlayer::stopAll()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active)
            v.stopping = true;
}

void SoundPlayer::clearAll()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
    {
        v.active = false;
        v.data = nullptr;
    }
}

void SoundPlayer::update (const juce::String& key, const SoundOptions& options, const SoundPtr& newData)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const auto last = counter;
    for (auto& v : voices)
    {
        if (! v.active || v.stopping || v.data == nullptr || v.data->key != key || v.order > last) continue;
        auto next = v;
        if (newData != nullptr && newData != v.data)          // même endroit du son, dans la nouvelle version
        {
            const double where = v.data->origin + v.pos / v.data->frames * v.data->span;
            next.data = newData;
            next.pos = std::floor ((where - newData->origin) / newData->span * newData->frames);
            setRegion (next, options);
            next.pos = juce::jlimit (next.first, juce::jmax (next.first, next.last - 1.0), next.pos);
            next.played = 0;
            next.hold = 1.0f;
            auto* slot = freeVoice();
            if (slot == nullptr) { v = next; continue; }
            const auto ticket = v.order;                       // la lecture garde son numéro ; l'ancienne version s'efface en 5 ms
            v.stopping = v.fastFade = true;
            v.order = 0;
            next.order = ticket;
            *slot = next;
            continue;
        }
        setRegion (next, options);
        const bool before = next.pos < next.first, after = next.pos >= next.last;
        if (! before && ! after) { v = next; continue; }

        // On vient de couper le passage qui joue : il s'efface en 5 ms (pas de clic), et la lecture
        // reprend au nouveau début, sauf si c'est la fin d'un son sans boucle.
        auto* slot = freeVoice();
        v.stopping = v.fastFade = true;
        if (slot == nullptr || (after && ! next.loop)) continue;
        v.order = 0;
        next.pos = before ? next.first : next.loopFrom;
        next.played = 0;
        *slot = next;
    }
}

bool SoundPlayer::isPlaying (const juce::String& key) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && ! v.stopping && v.data && v.data->key == key)
            return true;
    return false;
}

int SoundPlayer::countPlaying() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    int n = 0;
    for (auto& v : voices)
        if (v.active && ! v.stopping)
            ++n;
    return n;
}

namespace
{
/** Lit le son à une position quelconque (pos en images), filtré si on le lit plus vite que la sortie. */
inline void readAt (const SoundData& d, double pos, int reach, float inv, const vdsp::SincKernel& h, float& l, float& r) noexcept
{
    const int i0 = (int) std::floor (pos);
    const float frac = (float) (pos - i0);
    const int from = std::max (-reach + 1, -i0), to = std::min (reach, d.frames - 1 - i0);
    float al = 0.0f, ar = 0.0f;
    if (d.channels > 1)
    {
        const std::int16_t* p = d.pcm.data() + (size_t) std::max (0, i0 + from) * 2;
        for (int k = from; k <= to; ++k, p += 2)
        {
            const float w = h (std::abs ((float) k - frac) * inv);
            al += w * (float) p[0];
            ar += w * (float) p[1];
        }
    }
    else
    {
        const std::int16_t* p = d.pcm.data() + (size_t) std::max (0, i0 + from);
        for (int k = from; k <= to; ++k, ++p)
            al += h (std::abs ((float) k - frac) * inv) * (float) p[0];
        ar = al;
    }
    l = al * inv;
    r = ar * inv;
}

/** Forme d'un fondu : départ et arrivée en douceur. */
inline float fadeShape (double x) noexcept { const float t = (float) juce::jlimit (0.0, 1.0, x); return t * t * (3.0f - 2.0f * t); }
} // namespace

void SoundPlayer::render (float* L, float* R, int n)
{
    // L'interface ne garde le verrou que quelques microsecondes.
    const juce::SpinLock::ScopedLockType sl (lock);

    const float master = masterGain.load (std::memory_order_relaxed);
    const bool norm = normalise.load (std::memory_order_relaxed);
    const auto& kernel = vdsp::SincKernel::get();
    bool any = false;

    for (auto& v : voices)
    {
        if (! v.active || v.data == nullptr)
            continue;
        if (v.paused && v.hold <= 0.0f)                 // en pause : rien à calculer
        {
            if (v.stopping) { v.active = false; v.data = nullptr; }
            continue;
        }
        any = true;

        const auto& d = *v.data;
        const double step = d.sampleRate / rate * (double) v.speed;
        const double stretch = std::max (1.0, step);
        const float inv = (float) (1.0 / stretch);
        const int reach = (int) std::ceil (vdsp::SincKernel::kHalf * stretch);
        const bool exact = std::abs (step - 1.0) < 1.0e-9 && v.pos == std::floor (v.pos);   // même fréquence : copie directe
        const float target = v.gain * master * (norm ? d.normGain : 1.0f) * d.scale;
        if (v.played == 0) v.gainNow = target;

        // Fondus (en images du fichier) : fin du son, et raccord de boucle avec ce qui précède le début
        const double endFade = std::min (0.008 * d.sampleRate * v.speed, (v.last - v.first) * 0.25);
        const double loopFade = std::min (v.loopFrom >= 0.0015 * d.sampleRate ? std::min (0.010 * d.sampleRate, v.loopFrom)
                                                                               : 0.0015 * d.sampleRate, (v.last - v.loopFrom) * 0.25);
        const int fadeIn = (int) (rate * 0.0015) + 1;

        for (int s = 0; s < n; ++s)
        {
            if (v.stopping)
            {
                v.fade -= v.fastFade ? fastFadeStep : fadeStep;
                if (v.fade <= 0.0f) { v.active = false; break; }
            }
            if (v.pos >= v.last)
            {
                if (v.loop) { v.pos = v.loopFrom + std::fmod (v.pos - v.last, std::max (1.0, v.last - v.loopFrom)); v.fadeIn = 0.0; }
                else
                {
                    if (! v.stopping) { ended[endedPos] = v.order; endedPos = (endedPos + 1) % ended.size(); }
                    v.active = false;
                    break;
                }
            }

            float l, r;
            if (exact)
            {
                const auto* p = d.pcm.data() + (size_t) v.pos * (size_t) d.channels;
                l = (float) p[0];
                r = (float) p[d.channels > 1 ? 1 : 0];
            }
            else
                readAt (d, v.pos, reach, inv, kernel, l, r);

            const double left = v.last - v.pos;
            if (v.loop && left < loopFade)
            {
                float l2 = 0.0f, r2 = 0.0f;
                if (v.loopFrom - left >= 0.0) readAt (d, v.loopFrom - left, reach, inv, kernel, l2, r2);
                const float a = (float) (1.0 - left / loopFade);
                l += (l2 - l) * a;
                r += (r2 - r) * a;
            }

            v.gainNow += (target - v.gainNow) * gainSmooth;
            float g = v.gainNow * v.fade;
            if (! v.loop && left < endFade) g *= (float) (left / endFade);
            if (v.played < fadeIn) g *= (float) v.played / (float) fadeIn;
            if (v.fadeIn > 0.0 && v.pos - v.first < v.fadeIn) g *= fadeShape ((v.pos - v.first) / v.fadeIn);
            if (v.fadeOut > 0.0 && left < v.fadeOut) g *= fadeShape (left / v.fadeOut);
            if (v.paused || v.hold < 1.0f)
            {
                v.hold = juce::jlimit (0.0f, 1.0f, v.hold + (v.paused ? -fastFadeStep : fastFadeStep));
                g *= v.hold;
                if (v.hold <= 0.0f) break;
            }

            L[s] += l * g;
            R[s] += r * g;
            v.pos += step;
            if (v.played < 1 << 30) ++v.played;
        }

        if (! v.active)
            v.data = nullptr;   // la bibliothèque garde une référence : pas de libération mémoire ici
    }

    // Limiteur (au repos quand plus rien ne joue et que sa ligne à retard est vide)
    if (any) quietFor = 0;
    if (quietFor > (int) rate) return;
    limiter.process (L, R, n);
    if (! any && (quietFor += n) > (int) rate) limiter.reset();
}

std::vector<SoundPlayer::Playing> SoundPlayer::getPlayingSnapshot() const
{
    std::vector<std::pair<juce::uint64, Playing>> found;
    found.reserve (voices.size());               // aucune allocation pendant que le verrou est pris
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (auto& v : voices)
            if (v.active && ! v.stopping && v.data)
            {
                const double span = std::max (1.0, v.last - v.first), perSecond = std::max (1.0, v.data->sampleRate * (double) v.speed);
                found.push_back ({ v.order, { v.data->key, (float) juce::jlimit (0.0, 1.0, (v.pos - v.first) / span),
                                              (float) (v.data->origin + v.pos / std::max (1, v.data->frames) * v.data->span),
                                              v.order, juce::jmax (0.0, v.pos - v.first) / perSecond, span / perSecond, v.paused } });
            }
    }
    // Le dernier lancé d'abord : c'est lui qu'on montre si un son est superposé à lui-même
    std::sort (found.begin(), found.end(), [] (auto& a, auto& b) { return a.first > b.first; });
    std::vector<Playing> out;
    out.reserve (found.size());
    for (auto& f : found) out.push_back (std::move (f.second));
    return out;
}

//==============================================================================
SoundLibrary::SoundLibrary()
{
    formats.registerBasicFormats();
    loader = std::make_unique<Loader> (*this);
    loader->startThread (juce::Thread::Priority::low);
    watcher = std::make_unique<Watcher> (*this);
    watcher->startThread (juce::Thread::Priority::low);
}

SoundLibrary::~SoundLibrary()
{
    watcher->signalThreadShouldExit();
    watcher->poke();
    watcher->stopThread (5000);
    loader->clear();
    loader->stopThread (5000);
    masterReference.clear();
}

SoundEntry* SoundLibrary::find (const juce::String& key)
{
    const auto it = byKey.find (key);
    return it != byKey.end() ? &entries[it->second] : nullptr;
}

juce::Result SoundLibrary::relocate (const juce::String& key, const juce::File& destination, juce::String& newKey)
{
    auto* e = find (key);
    if (e == nullptr) return juce::Result::fail (juce::String::fromUTF8 ("Ce son n'existe plus."));
    const auto source = e->file;
    if (destination == source) { newKey = key; return juce::Result::ok(); }
    // (sous Windows, changer seulement les majuscules désigne le même fichier : ce n'est pas un doublon)
    if (destination.exists() && ! destination.getFullPathName().equalsIgnoreCase (source.getFullPathName()))
        return juce::Result::fail (juce::String::fromUTF8 ("Un son porte déjà ce nom dans ce dossier."));
    if (const auto r = destination.getParentDirectory().createDirectory(); r.failed()) return r;
    if (! source.moveFileTo (destination))
        return juce::Result::fail (juce::String::fromUTF8 ("Windows a refusé de déplacer le fichier (ouvert dans une autre appli ?)."));

    newKey = destination.getRelativePathFrom (folder).replaceCharacter ('\\', '/');
    // Le son reste en mémoire : seul son nom change
    if (e->data != nullptr)
    {
        auto copy = std::make_shared<SoundData> (*e->data);
        copy->key = newKey;
        copy->file = destination;
        copy->displayName = destination.getFileNameWithoutExtension();
        carried = { newKey, copy };
    }
    rescan();
    carried = {};
    return juce::Result::ok();
}

juce::Result SoundLibrary::rename (const juce::String& key, const juce::String& newName, juce::String& newKey)
{
    auto* e = find (key);
    if (e == nullptr) return juce::Result::fail (juce::String::fromUTF8 ("Ce son n'existe plus."));
    const auto clean = juce::File::createLegalFileName (newName.trim()).trim();
    if (clean.isEmpty() || clean.startsWithChar ('.')) return juce::Result::fail (juce::String::fromUTF8 ("Ce nom n'est pas possible."));
    return relocate (key, e->file.getSiblingFile (clean + e->file.getFileExtension()), newKey);
}

juce::Result SoundLibrary::moveTo (const juce::String& key, const juce::String& folderPath, juce::String& newKey)
{
    auto* e = find (key);
    if (e == nullptr) return juce::Result::fail (juce::String::fromUTF8 ("Ce son n'existe plus."));
    const auto dir = folderPath.isEmpty() ? folder : folder.getChildFile (folderPath);
    return relocate (key, dir.getChildFile (e->file.getFileName()), newKey);
}

juce::Result SoundLibrary::trash (const juce::String& key)
{
    auto* e = find (key);
    if (e == nullptr) return juce::Result::ok();
    if (! e->file.moveToTrash())
        return juce::Result::fail (juce::String::fromUTF8 ("Impossible de supprimer ce fichier (ouvert dans une autre appli ?)."));
    rescan();
    return juce::Result::ok();
}

bool SoundLibrary::isInFolder (const SoundEntry& e, const juce::String& folderPath)
{
    return folderPath.isEmpty() || e.folder == folderPath || e.folder.startsWith (folderPath + "/");
}

int SoundLibrary::countIn (const juce::String& folderPath) const
{
    int n = 0;
    for (auto& e : entries)
        if (isInFolder (e, folderPath)) ++n;
    return n;
}

int SoundLibrary::getNumLoaded() const
{
    int n = 0;
    for (auto& e : entries)
        if (e.data != nullptr) ++n;
    return n;
}

SoundLibrary::Listing SoundLibrary::listFolder (const juce::File& root)
{
    Listing l;
    l.files = root.findChildFiles (juce::File::findFiles, true, supportedWildcard());
    l.folders = root.findChildFiles (juce::File::findDirectories, true);
    l.files.sort();
    l.folders.sort();

    juce::String fp;
    for (auto& f : l.files)
        fp << f.getFullPathName() << '|' << f.getSize() << '|' << f.getLastModificationTime().toMilliseconds() << '\n';
    for (auto& f : l.folders)
        fp << f.getFullPathName() << '\n';
    l.fingerprint = juce::String::toHexString (fp.hashCode64()) + ":" + juce::String (l.files.size()) + ":" + juce::String (l.folders.size());
    return l;
}

void SoundLibrary::publishWatchState()
{
    const juce::ScopedLock sl (watchLock);
    watchFolder = folder;
    watchFingerprint = fingerprint;
}

void SoundLibrary::checkForChangesAsync()
{
    publishWatchState();
    watcher->poke();
}

bool SoundLibrary::rescanIfChanged()
{
    if (! folder.isDirectory() || listFolder (folder).fingerprint == fingerprint)
        return false;
    rescan();
    return true;
}

void SoundLibrary::rescan()
{
    if (! folder.isDirectory())
        folder.createDirectory();

    // Libère les anciens sons qui ne sont plus joués par aucune voix.
    graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                     [] (const SoundPtr& p) { return p.use_count() <= 1; }),
                     graveyard.end());

    const auto listing = listFolder (folder);
    fingerprint = listing.fingerprint;

    // Sons déjà chargés qu'on peut garder (même fichier, même date, même taille)
    std::map<juce::String, SoundEntry> old;
    for (auto& e : entries)
        old[e.key] = e;

    ++generation;
    loader->clear();
    entries.clear();
    juce::StringArray folderSet;
    juce::int64 bytes = 0;
    std::vector<Job> jobs;

    // (les fichiers et dossiers cachés sont ignorés)
    auto relative = [this] (const juce::File& f) { return f.getRelativePathFrom (folder).replaceCharacter ('\\', '/'); };
    auto hidden = [] (const juce::String& rel) { return rel.startsWithChar ('.') || rel.contains ("/."); };

    for (auto& d : listing.folders)                  // un dossier vide compte aussi : on peut y ranger des sons
        if (const auto rel = relative (d); ! hidden (rel)) folderSet.add (rel);

    for (auto& f : listing.files)
    {
        const auto rel = relative (f);
        if (hidden (rel)) continue;

        SoundEntry e;
        e.key = rel;
        e.file = f;
        e.displayName = f.getFileNameWithoutExtension();
        e.folder = rel.containsChar ('/') ? rel.upToLastOccurrenceOf ("/", false, false) : juce::String();
        e.size = f.getSize();
        e.modified = f.getLastModificationTime();

        auto it = old.find (rel);
        if (it != old.end() && it->second.size == e.size && it->second.modified == e.modified)
        {
            e.data = it->second.data;
            e.failed = it->second.failed;
        }
        else if (carried.data != nullptr && carried.key == rel)
            e.data = carried.data;                    // son qu'on vient de renommer ou de déplacer
        if (e.data) bytes += e.data->bytes();
        else if (! e.failed) jobs.push_back ({ generation, e.key, e.file });

        e.index.build (e.displayName, e.folder);
        entries.push_back (std::move (e));
    }

    // Deux fichiers du même nom dans le même dossier (ex. « vrai.mp3 » et « vrai.ogg ») :
    // on affiche l'extension pour les distinguer.
    {
        std::map<juce::String, int> count;
        for (auto& e : entries) ++count[e.folder + "/" + e.displayName.toLowerCase()];
        for (auto& e : entries)
            if (count[e.folder + "/" + e.displayName.toLowerCase()] > 1)
            {
                e.displayName << " (" << e.file.getFileExtension().trimCharactersAtStart (".").toLowerCase() << ")";
                e.index.build (e.displayName, e.folder);
            }
    }

    byKey.clear();
    for (size_t i = 0; i < entries.size(); ++i) byKey[entries[i].key] = i;

    // Rangés niveau par niveau : les sous-dossiers de « A » restent sous « A », même s'il existe « A B »
    std::sort (folderSet.begin(), folderSet.end(), [] (const juce::String& a, const juce::String& b)
    {
        const auto x = juce::StringArray::fromTokens (a, "/", {}), y = juce::StringArray::fromTokens (b, "/", {});
        for (int i = 0; i < juce::jmin (x.size(), y.size()); ++i)
            if (const int c = x[i].compareNatural (y[i]); c != 0) return c < 0;
        return x.size() < y.size();
    });
    folders = folderSet;
    bytesLoaded = bytes;

    // Les anciens sons qui ne sont plus dans la liste (supprimés / modifiés) : gardés vivants
    // tant qu'une voix les joue, puis libérés au prochain passage (jamais sur le thread audio).
    {
        std::set<const SoundData*> kept;
        for (auto& e : entries)
            if (e.data) kept.insert (e.data.get());
        for (auto& [key, e] : old)
            if (e.data && kept.count (e.data.get()) == 0)
                graveyard.push_back (e.data);
    }

    // D'abord ceux qu'une touche peut lancer, puis les favoris ; à égalité, les sons courts, prêts presque instantanément.
    std::vector<std::pair<std::pair<int, juce::int64>, Job>> order;
    order.reserve (jobs.size());
    for (auto& j : jobs) order.push_back ({ { urgency != nullptr ? urgency (j.key) : 2, j.file.getSize() }, std::move (j) });
    std::stable_sort (order.begin(), order.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    jobs.clear();
    for (auto& o : order) jobs.push_back (std::move (o.second));
    loader->add (jobs, generation);

    // Sons qu'on attendait pour les jouer : on les redemande en priorité (ou on répond tout de suite)
    std::vector<std::pair<std::vector<Waiter>, SoundPtr>> ready;
    for (auto it = pending.begin(); it != pending.end();)
    {
        auto* e = find (it->first);
        if (e != nullptr && e->data == nullptr && ! e->failed)
        {
            loader->addPriority ({ generation, e->key, e->file, true });
            ++it;
            continue;
        }
        ready.push_back ({ std::move (it->second), e != nullptr ? e->data : nullptr });
        it = pending.erase (it);
    }
    for (auto& [waiters, data] : ready)          // (hors de la boucle : un rappel peut arrêter ou demander d'autres sons)
        for (auto& w : waiters) w.callback (data);

    publishWatchState();
}

bool SoundLibrary::request (const juce::String& key, Use use, std::function<void (SoundPtr)> callback)
{
    auto* e = find (key);
    if (e == nullptr || e->data != nullptr || e->failed)
    {
        callback (e != nullptr ? e->data : nullptr);
        return true;
    }
    auto& waiters = pending[key];
    for (auto it = waiters.begin(); it != waiters.end(); ++it)
        if (it->use == use)
        {
            waiters.erase (it);      // 2e clic pendant le chargement : on annule
            if (waiters.empty()) pending.erase (key);
            return false;
        }
    waiters.push_back ({ use, std::move (callback) });
    loader->addPriority ({ generation, key, e->file, true });
    return true;
}

bool SoundLibrary::isWaiting (const juce::String& key, Use use) const
{
    const auto it = pending.find (key);
    return it != pending.end() && std::any_of (it->second.begin(), it->second.end(), [use] (auto& w) { return w.use == use; });
}

int SoundLibrary::countWaiting (Use use) const
{
    int n = 0;
    for (auto& [key, waiters] : pending)
        for (auto& w : waiters) n += w.use == use ? 1 : 0;
    return n;
}

SoundPtr SoundLibrary::ensureLoaded (SoundEntry& e)
{
    if (e.data != nullptr || e.failed)
        return e.data;

    juce::String err;
    auto data = decode (formats, e.file, e.key, err);
    if (data == nullptr) { e.failed = true; lastError = err; return nullptr; }
    e.data = data;
    bytesLoaded += data->bytes();
    return e.data;
}

void SoundLibrary::onLoaded (int gen, const juce::String& key, std::shared_ptr<SoundData> data, const juce::String& error)
{
    if (gen != generation) return;
    if (auto* e = find (key))
    {
        if (e->data == nullptr)
        {
            if (data != nullptr)
            {
                e->data = data;
                bytesLoaded += data->bytes();
            }
            else if (error.isNotEmpty())
            {
                e->failed = true;
                lastError = error;
            }
        }
    }
    // Quelqu'un attendait ce son pour le jouer
    auto it = pending.find (key);
    if (it != pending.end())
    {
        const auto waiters = std::move (it->second);
        pending.erase (it);
        auto* e = find (key);
        const SoundPtr d = e != nullptr ? e->data : nullptr;
        for (auto& w : waiters) w.callback (d);
    }

    if (onSoundLoaded) onSoundLoaded();
}

std::shared_ptr<SoundData> SoundLibrary::decode (juce::AudioFormatManager& fm, const juce::File& f, const juce::String& key,
                                                 juce::String& error, juce::Thread* thread)
{
    constexpr double maxSeconds = 10.0 * 60.0;
    auto stopped = [thread] { return thread != nullptr && thread->threadShouldExit(); };
    juce::AudioBuffer<float> audio;
    double rate = 0.0;

    if (auto reader = std::unique_ptr<juce::AudioFormatReader> (fm.createReaderFor (f));
        reader != nullptr && reader->lengthInSamples > 0 && reader->sampleRate > 0)
    {
        if ((double) reader->lengthInSamples / reader->sampleRate > maxSeconds)
        {
            error = juce::String::fromUTF8 ("Trop long (10 min max) : ") + f.getFileName();
            return nullptr;
        }
        rate = reader->sampleRate;
        const int len = (int) reader->lengthInSamples;
        audio.setSize (reader->numChannels > 1 ? 2 : 1, len);

        // Lecture par morceaux d'une seconde (le thread peut être interrompu entre deux)
        const int chunk = (int) rate;
        for (int pos = 0; pos < len; pos += chunk)
        {
            if (stopped()) return nullptr;
            reader->read (&audio, pos, std::min (chunk, len - pos), pos, true, true);
        }
    }
    else if (! mediadecoder::decode (f, audio, rate, maxSeconds, stopped, error))      // m4a, mp4, webm… (Windows)
    {
        if (stopped()) return nullptr;
        if (error.isEmpty()) error = juce::String::fromUTF8 ("Fichier illisible : ") + f.getFileName();
        return nullptr;
    }

    auto data = std::make_shared<SoundData>();
    data->key = key;
    data->displayName = f.getFileNameWithoutExtension();
    data->file = f;
    data->setAudio (audio, rate);
    return data;
}

juce::String SoundLibrary::supportedWildcard()
{
    static const juce::String all = juce::String ("*.wav;*.mp3;*.ogg;*.flac;*.aif;*.aiff") + mediadecoder::extraWildcard();
    return all;
}

bool SoundLibrary::isSupportedFile (const juce::File& f)
{
    return f.hasFileExtension (supportedWildcard().replace ("*", {}));
}

/** Range le son d'une vidéo dans un fichier .flac (sans perte), sans recopier l'image. */
static bool extractAudio (const juce::File& video, const juce::File& destination)
{
    juce::AudioBuffer<float> audio;
    double rate = 0.0;
    juce::String error;
    if (! mediadecoder::decode (video, audio, rate, 600.0, {}, error) || audio.getNumSamples() == 0) return false;
    if (const float peak = audio.getMagnitude (0, audio.getNumSamples()); peak > 1.0f) audio.applyGain (1.0f / peak);

    auto stream = destination.createOutputStream();
    if (stream == nullptr) return false;
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (stream.get(), rate, (unsigned int) audio.getNumChannels(), 16, {}, 5));
    if (w == nullptr) return false;
    stream.release();                                   // le writer s'en occupe maintenant
    if (! w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples())) return false;
    w.reset();
    return true;
}

/** Vide si le fichier contient bien du son, sinon ce qui cloche. */
static juce::String whyUnreadable (juce::AudioFormatManager& fm, const juce::File& f)
{
    constexpr double maxSeconds = 600.0;
    if (const std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f)); r != nullptr && r->lengthInSamples > 0 && r->sampleRate > 0)
        return (double) r->lengthInSamples / r->sampleRate > maxSeconds ? juce::String::fromUTF8 (" (plus de 10 minutes)") : juce::String();
    juce::AudioBuffer<float> audio;
    double rate = 0.0;
    juce::String error;
    return mediadecoder::decode (f, audio, rate, maxSeconds, {}, error) && audio.getNumSamples() > 0 ? juce::String() : juce::String (" (illisible)");
}

void SoundLibrary::importFilesAsync (const juce::StringArray& paths, const juce::String& targetFolder, bool keepTwins,
                                     std::function<void (Import)> done)
{
    const auto root = folder;
    const auto target = targetFolder.isEmpty() ? folder : folder.getChildFile (targetFolder);
    std::multimap<juce::int64, juce::File> bySize;                      // sons déjà là, pour reconnaître un doublon
    for (auto& e : entries) bySize.insert ({ e.size, e.file });
    juce::WeakReference<SoundLibrary> weak (this);

    background::run ([weak, root, target, paths, keepTwins, bySize = std::move (bySize), done]() mutable
    {
        Import r;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        auto copyOne = [&] (const juce::File& src, const juce::File& dir)
        {
            if (! isSupportedFile (src)) { r.ignored.add (src.getFileName()); return; }
            if (src.isAChildOf (root)) { r.twins.add (src.getFileName()); r.twinPaths.add (src.getFullPathName()); return; }        // déjà dans la bibliothèque
            const auto size = src.getSize();
            const bool video = src.hasFileExtension ("mp4;m4v;mov;webm");  // d'une vidéo, on ne garde que le son
            if (! keepTwins && ! video)
                for (auto [it, end] = bySize.equal_range (size); it != end; ++it)
                    if (it->second.hasIdenticalContentTo (src)) { r.twins.add (src.getFileName()); r.twinPaths.add (src.getFullPathName()); return; }
            if (const auto why = video ? juce::String() : whyUnreadable (fm, src); why.isNotEmpty()) { r.unreadable.add (src.getFileName() + why); return; }
            auto name = juce::File::createLegalFileName (src.getFileNameWithoutExtension()).trim();
            if (name.isEmpty()) name = "son";
            const auto outExt = video ? juce::String (".flac") : src.getFileExtension().toLowerCase();
            auto dst = dir.getChildFile (name + outExt);
            for (int n = 2; dst.exists(); ++n) dst = dir.getChildFile (name + " (" + juce::String (n) + ")" + outExt);
            // copié sous un nom que VoixLab ignore, puis renommé : jamais de son à moitié copié, même si tout s'arrête ici
            const auto part = dst.getSiblingFile (dst.getFileName() + ".part");
            bool ok = dir.createDirectory().wasOk() && (video ? extractAudio (src, part) : src.copyFileTo (part)) && ! background::closing;
            for (int tries = 0; ok && ! part.moveFileTo (dst); ++tries) { ok = tries < 10; juce::Thread::sleep (50); }          // (un antivirus peut le tenir un instant)
            if (! ok) part.deleteFile();
            if (ok)
            {
                r.added.add (dst.getRelativePathFrom (root).replaceCharacter ('\\', '/'));
                bySize.insert ({ dst.getSize(), dst });
            }
            else r.unreadable.add (src.getFileName());
        };

        // Garde-fou : un énorme dossier lâché par erreur (toute la musique du PC) ne doit pas être recopié
        int count = 0;
        juce::int64 bytes = 0;
        for (auto& p : paths)
            for (auto& c : juce::File (p).isDirectory() ? juce::File (p).findChildFiles (juce::File::findFiles, true, supportedWildcard()) : juce::Array<juce::File> { juce::File (p) })
            {
                ++count;
                bytes += c.getSize();
            }
        if (count > kMaxImport || bytes > (juce::int64) 2 * 1024 * 1024 * 1024) r.tooMany = count;
        else
            for (auto& p : paths)
            {
                if (background::closing) break;
                const juce::File f (p);
                if (f.isDirectory())                                    // un dossier devient une catégorie
                {
                    auto children = f.findChildFiles (juce::File::findFiles, true);
                    children.sort();
                    int sounds = 0;
                    for (auto& c : children)
                    {
                        if (background::closing) break;
                        if (c.isHidden() || (! isSupportedFile (c) && c.getFileName().equalsIgnoreCase ("desktop.ini"))) continue;
                        sounds += isSupportedFile (c) ? 1 : 0;
                        copyOne (c, target.getChildFile (f.getFileName()).getChildFile (c.getParentDirectory().getRelativePathFrom (f)));
                    }
                    if (sounds == 0 && children.isEmpty()) r.ignored.add (f.getFileName());
                }
                else if (f.existsAsFile()) copyOne (f, target);
            }

        juce::MessageManager::callAsync ([weak, r, done]
        {
            if (auto* lib = weak.get())
            {
                if (! r.added.isEmpty())
                {
                    lib->rescan();
                    if (lib->onFolderChanged) lib->onFolderChanged();
                }
                if (done) done (r);
            }
        });
    });
}

//==============================================================================
SoundLibrary::Loader::Loader (SoundLibrary& o) : juce::Thread ("VoixLab - chargement des sons"), owner (o), weakOwner (&o) {}

void SoundLibrary::Loader::add (const std::vector<Job>& jobs, int)
{
    {
        const juce::ScopedLock sl (lock);
        queue.insert (queue.end(), jobs.begin(), jobs.end());
    }
    wake.signal();
}

void SoundLibrary::Loader::addPriority (const Job& job)
{
    {
        const juce::ScopedLock sl (lock);
        queue.erase (std::remove_if (queue.begin(), queue.end(), [&job] (const Job& j) { return j.key == job.key; }), queue.end());
        queue.insert (queue.begin(), job);
    }
    wake.signal();
}

void SoundLibrary::Loader::clear()
{
    const juce::ScopedLock sl (lock);
    queue.clear();
}

void SoundLibrary::Loader::run()
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    while (! threadShouldExit())
    {
        Job job;
        bool has = false;
        {
            const juce::ScopedLock sl (lock);
            if (! queue.empty())
            {
                job = queue.front();
                queue.erase (queue.begin());
                has = true;
            }
        }

        if (! has) { wake.wait (500); continue; }
        if (! job.priority && owner.bytesLoaded.load() > memoryBudget) continue;   // au-delà : chargé au moment de jouer

        juce::String err;
        auto data = decode (fm, job.file, job.key, err, this);
        if (threadShouldExit()) break;

        auto weak = weakOwner;
        const int gen = job.generation;
        const auto key = job.key;
        juce::MessageManager::callAsync ([weak, gen, key, data, err]
        {
            if (auto* lib = weak.get())
                lib->onLoaded (gen, key, data, err);
        });
    }
}

//==============================================================================
SoundLibrary::Watcher::Watcher (SoundLibrary& o)
    : juce::Thread ("VoixLab - surveillance du dossier Sons"), weakOwner (&o), owner (o) {}

void SoundLibrary::Watcher::run()
{
    while (! threadShouldExit())
    {
        wake.wait (-1);
        if (threadShouldExit()) break;

        juce::File f;
        juce::String fp;
        {
            const juce::ScopedLock sl (owner.watchLock);
            f = owner.watchFolder;
            fp = owner.watchFingerprint;
        }
        if (! f.isDirectory()) continue;

        const auto now = listFolder (f).fingerprint;
        if (threadShouldExit()) break;

        if (now != fp)
        {
            auto weak = weakOwner;
            juce::MessageManager::callAsync ([weak]
            {
                if (auto* lib = weak.get())
                {
                    lib->rescan();
                    if (lib->onFolderChanged) lib->onFolderChanged();
                }
            });
        }
    }
}
