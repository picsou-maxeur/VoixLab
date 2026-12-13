#include "Soundboard.h"
#include <map>
#include <set>

void SoundPlayer::prepare (double sampleRate)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    rate = sampleRate;
    fadeStep = (float) (1.0 / (sampleRate * 0.015));   // fondu de sortie de 15 ms
    fastFadeStep = (float) (1.0 / (sampleRate * 0.005)); // son remplacé : 5 ms
}

bool SoundPlayer::toggle (const SoundPtr& sound, float gain, bool loop)
{
    if (sound == nullptr || sound->buffer.getNumSamples() < 2)
        return false;

    const juce::SpinLock::ScopedLockType sl (lock);

    bool wasPlaying = false;
    for (auto& v : voices)
        if (v.active && ! v.stopping && v.data && v.data->key == sound->key)
        {
            v.stopping = true;
            wasPlaying = true;
        }

    if (wasPlaying)
        return false;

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

    Voice* slot = nullptr;
    for (auto& v : voices)
        if (! v.active) { slot = &v; break; }

    if (slot == nullptr)          // tout est pris (y compris les fondus) : on prend le fondu le plus avancé
    {
        for (auto& v : voices)
            if (v.stopping && (slot == nullptr || v.fade < slot->fade)) slot = &v;
        if (slot == nullptr) slot = oldest != nullptr ? oldest : &voices[0];
    }

    slot->data = sound;
    slot->order = ++counter;
    slot->fastFade = false;
    slot->pos = 0;
    slot->gain = gain;
    slot->loop = loop;
    slot->fade = 1.0f;
    slot->stopping = false;
    slot->active = true;
    return true;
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

void SoundPlayer::setGain (const juce::String& key, float gain)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && v.data && v.data->key == key)
            v.gain = gain;
}

void SoundPlayer::setLoop (const juce::String& key, bool loop)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && v.data && v.data->key == key)
            v.loop = loop;
}

bool SoundPlayer::isPlaying (const juce::String& key) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && ! v.stopping && v.data && v.data->key == key)
            return true;
    return false;
}

float SoundPlayer::getProgress (const juce::String& key) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && ! v.stopping && v.data && v.data->key == key)
            return (float) (v.pos / (double) v.data->buffer.getNumSamples());
    return -1.0f;
}

bool SoundPlayer::anyPlaying() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && ! v.stopping)
            return true;
    return false;
}

void SoundPlayer::render (float* L, float* R, int n)
{
    // L'interface ne garde le verrou que quelques microsecondes.
    const juce::SpinLock::ScopedLockType sl (lock);

    const float master = masterGain.load (std::memory_order_relaxed);
    const bool norm = normalise.load (std::memory_order_relaxed);

    for (auto& v : voices)
    {
        if (! v.active || v.data == nullptr)
            continue;

        const auto& buf = v.data->buffer;
        const int len = buf.getNumSamples();
        const float* srcL = buf.getReadPointer (0);
        const float* srcR = buf.getReadPointer (buf.getNumChannels() > 1 ? 1 : 0);
        const double step = v.data->sampleRate / rate;

        for (int s = 0; s < n; ++s)
        {
            if (v.stopping)
            {
                v.fade -= v.fastFade ? fastFadeStep : fadeStep;
                if (v.fade <= 0.0f) { v.active = false; break; }
            }

            int i0 = (int) v.pos;
            if (i0 >= len - 1)
            {
                if (v.loop) { v.pos -= (double) (len - 1); i0 = (int) v.pos; }
                else        { v.active = false; break; }
            }

            const float frac = (float) (v.pos - (double) i0);
            const float g = v.gain * v.fade * master * (norm ? v.data->normGain : 1.0f);
            L[s] += (srcL[i0] + (srcL[i0 + 1] - srcL[i0]) * frac) * g;
            R[s] += (srcR[i0] + (srcR[i0 + 1] - srcR[i0]) * frac) * g;
            v.pos += step;
        }

        if (! v.active)
            v.data = nullptr;   // la bibliothèque garde une référence : pas de libération mémoire ici
    }
}

std::vector<std::pair<juce::String, float>> SoundPlayer::getPlayingSnapshot() const
{
    std::vector<std::pair<juce::String, float>> out;
    out.reserve (voices.size());                 // aucune allocation pendant que le verrou est pris
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& v : voices)
        if (v.active && ! v.stopping && v.data)
            out.emplace_back (v.data->key, (float) (v.pos / (double) v.data->buffer.getNumSamples()));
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
    for (auto& e : entries)
        if (e.key == key)
            return &e;
    return nullptr;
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

juce::String SoundLibrary::computeFingerprint (const juce::Array<juce::File>& files)
{
    juce::String fp;
    for (auto& f : files)
        fp << f.getFullPathName() << '|' << f.getSize() << '|' << f.getLastModificationTime().toMilliseconds() << '\n';
    return juce::String::toHexString (fp.hashCode64()) + ":" + juce::String (files.size());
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
    if (! folder.isDirectory()) return false;
    auto files = folder.findChildFiles (juce::File::findFiles, true, supportedWildcard());
    files.sort();
    if (computeFingerprint (files) == fingerprint)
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

    auto files = folder.findChildFiles (juce::File::findFiles, true, supportedWildcard());
    files.sort();
    fingerprint = computeFingerprint (files);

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

    for (auto& f : files)
    {
        // Ignore les fichiers cachés et ceux des dossiers cachés
        auto rel = f.getRelativePathFrom (folder).replaceCharacter ('\\', '/');
        if (rel.startsWithChar ('.') || rel.contains ("/.")) continue;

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
        if (e.data) bytes += (juce::int64) e.data->buffer.getNumSamples() * 2 * (juce::int64) sizeof (float);
        else if (! e.failed) jobs.push_back ({ generation, e.key, e.file });

        e.index.build (e.displayName, e.folder);

        // Dossier + tous ses parents
        auto path = e.folder;
        while (path.isNotEmpty())
        {
            folderSet.addIfNotAlreadyThere (path);
            path = path.containsChar ('/') ? path.upToLastOccurrenceOf ("/", false, false) : juce::String();
        }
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

    folderSet.sortNatural();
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

    // Les sons courts d'abord : ils sont prêts presque instantanément.
    std::sort (jobs.begin(), jobs.end(), [] (const Job& a, const Job& b) { return a.file.getSize() < b.file.getSize(); });
    loader->add (jobs, generation);

    // Sons qu'on attendait pour les jouer : on les redemande en priorité (ou on répond tout de suite)
    for (auto it = pending.begin(); it != pending.end();)
    {
        auto* e = find (it->first);
        if (e != nullptr && e->data == nullptr && ! e->failed)
        {
            loader->addPriority ({ generation, e->key, e->file, true });
            ++it;
            continue;
        }
        auto callbacks = std::move (it->second);
        const SoundPtr d = e != nullptr ? e->data : nullptr;
        it = pending.erase (it);
        for (auto& cb : callbacks) cb (d);
    }

    publishWatchState();
}

bool SoundLibrary::playWhenLoaded (const juce::String& key, std::function<void (SoundPtr)> callback)
{
    auto* e = find (key);
    if (e == nullptr || e->data != nullptr || e->failed)
    {
        callback (e != nullptr ? e->data : nullptr);
        return true;
    }
    auto it = pending.find (key);
    if (it != pending.end())
    {
        pending.erase (it);          // 2e clic pendant le chargement : on annule
        return false;
    }
    pending[key].push_back (std::move (callback));
    loader->addPriority ({ generation, key, e->file, true });
    return true;
}

SoundPtr SoundLibrary::ensureLoaded (SoundEntry& e)
{
    if (e.data != nullptr || e.failed)
        return e.data;

    juce::String err;
    auto data = decode (formats, e.file, e.key, err);
    if (data == nullptr) { e.failed = true; lastError = err; return nullptr; }
    e.data = data;
    bytesLoaded += (juce::int64) data->buffer.getNumSamples() * 2 * (juce::int64) sizeof (float);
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
                bytesLoaded += (juce::int64) data->buffer.getNumSamples() * 2 * (juce::int64) sizeof (float);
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
        auto callbacks = std::move (it->second);
        pending.erase (it);
        auto* e = find (key);
        const SoundPtr d = e != nullptr ? e->data : nullptr;
        for (auto& cb : callbacks) cb (d);
    }

    if (onSoundLoaded) onSoundLoaded();
}

std::shared_ptr<SoundData> SoundLibrary::decode (juce::AudioFormatManager& fm, const juce::File& f, const juce::String& key,
                                                 juce::String& error, juce::Thread* thread)
{
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0)
    {
        error = juce::String::fromUTF8 ("Fichier illisible : ") + f.getFileName();
        return nullptr;
    }

    constexpr double maxSeconds = 6.0 * 60.0;
    if ((double) reader->lengthInSamples / reader->sampleRate > maxSeconds)
    {
        error = juce::String::fromUTF8 ("Trop long (6 min max) : ") + f.getFileName();
        return nullptr;
    }

    auto data = std::make_shared<SoundData>();
    data->key = key;
    data->displayName = f.getFileNameWithoutExtension();
    data->file = f;
    data->sampleRate = reader->sampleRate;
    const int len = (int) reader->lengthInSamples;
    data->buffer.setSize (2, len);

    // Lecture par morceaux d'une seconde (le thread peut être interrompu entre deux)
    const int chunk = (int) reader->sampleRate;
    for (int pos = 0; pos < len; pos += chunk)
    {
        if (thread != nullptr && thread->threadShouldExit()) return nullptr;
        const int n = std::min (chunk, len - pos);
        reader->read (&data->buffer, pos, n, pos, true, true);
    }
    if (reader->numChannels == 1)
        data->buffer.copyFrom (1, 0, data->buffer, 0, 0, len);

    // Fichier corrompu (WAV flottant avec NaN / infini, valeurs délirantes) : on nettoie
    for (int c = 0; c < 2; ++c)
    {
        float* d = data->buffer.getWritePointer (c);
        for (int i = 0; i < len; ++i)
            d[i] = std::abs (d[i]) <= 8.0f ? d[i] : (std::abs (d[i]) <= 1.0e6f ? (d[i] > 0 ? 8.0f : -8.0f) : 0.0f);
    }

    // Volume « perçu » : moyenne des passages non silencieux (blocs de 50 ms)
    {
        const int block = std::max (64, (int) (reader->sampleRate * 0.05));
        double activeSum = 0; int activeCount = 0; float peak = 0;
        const float* l = data->buffer.getReadPointer (0);
        const float* r = data->buffer.getReadPointer (1);
        for (int pos = 0; pos < len; pos += block)
        {
            const int n = std::min (block, len - pos);
            double sum = 0;
            for (int i = pos; i < pos + n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]);
                sum += (double) m * m;
                peak = std::max (peak, std::max (std::abs (l[i]), std::abs (r[i])));
            }
            const double ms = sum / n;
            if (ms > 1.0e-5) { activeSum += ms; ++activeCount; }   // > -50 dB
        }
        if (activeCount > 0 && peak > 0.0f)
        {
            const float loudness = (float) std::sqrt (activeSum / activeCount);
            const float target = 0.1f;                              // ~ -20 dB RMS
            data->normGain = juce::jlimit (0.25f, 6.0f, std::min (target / loudness, 2.0f / peak));
        }
    }
    return data;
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

        auto files = f.findChildFiles (juce::File::findFiles, true, supportedWildcard());
        files.sort();
        if (threadShouldExit()) break;

        if (computeFingerprint (files) != fp)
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
