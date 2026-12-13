#pragma once
#include <map>

#include "../JuceIncludes.h"
#include "SoundSearch.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

/** Un son décodé en mémoire (stéréo). */
struct SoundData
{
    juce::String key;          // nom du fichier, sert d'identifiant
    juce::String displayName;  // nom sans extension
    juce::File file;
    juce::AudioBuffer<float> buffer;
    double sampleRate = 48000.0;
    float normGain = 1.0f;     // gain pour amener le son à un volume standard (égalisation)
    double lengthSeconds() const { return buffer.getNumSamples() / sampleRate; }
};

using SoundPtr = std::shared_ptr<const SoundData>;

//==============================================================================
/**
    Lecteur multi-voix temps réel. Les commandes (play/stop) viennent de l'interface,
    le rendu se fait sur le thread audio.
*/
class SoundPlayer
{
public:
    void prepare (double sampleRate);

    /** Lance le son, ou l'arrête s'il joue déjà. Renvoie true s'il a été lancé. */
    bool toggle (const SoundPtr& sound, float gain, bool loop);
    void stop (const juce::String& key);
    void stopAll();
    /** Coupe tout immédiatement (la carte son s'est arrêtée : plus rien ne serait joué). */
    void clearAll();
    void setGain (const juce::String& key, float gain);
    void setLoop (const juce::String& key, bool loop);

    bool isPlaying (const juce::String& key) const;
    /** Progression 0..1 du son (première voix trouvée), -1 si arrêté. */
    float getProgress (const juce::String& key) const;
    bool anyPlaying() const;
    /** État de tous les sons en cours : (clé, progression 0..1). Un seul verrou pour toute l'interface. */
    std::vector<std::pair<juce::String, float>> getPlayingSnapshot() const;

    std::atomic<float> masterGain { 0.8f };     // 0 … 3 (300 %)
    std::atomic<bool>  normalise  { true };     // égaliser le volume des sons

    /** Thread audio : ajoute les sons en cours dans L/R (doivent être mis à zéro avant). */
    void render (float* L, float* R, int numSamples);

private:
    struct Voice
    {
        SoundPtr data;
        double pos = 0;
        float gain = 1.0f;
        float fade = 1.0f;
        bool loop = false;
        bool active = false;
        bool stopping = false;
        bool fastFade = false;     // son « remplacé » : fondu court
        juce::uint64 order = 0;    // ordre de lancement (pour remplacer le plus ancien)
    };

    static constexpr int kMaxPlaying = 24;      // sons audibles en même temps
    std::array<Voice, kMaxPlaying + 8> voices;  // + places pour les fondus de sortie
    mutable juce::SpinLock lock;
    double rate = 48000.0;
    float fadeStep = 0.002f, fastFadeStep = 0.01f;
    juce::uint64 counter = 0;
};

//==============================================================================
/** Un son de la bibliothèque (le fichier n'est décodé en mémoire qu'au besoin). */
struct SoundEntry
{
    juce::String key;            // chemin relatif au dossier Sons, ex. "Memes/FR/airhorn.mp3"
    juce::String displayName;    // nom sans extension
    juce::String folder;         // dossier relatif, ex. "Memes/FR" ("" = à la racine)
    juce::File file;
    juce::int64 size = 0;
    juce::Time modified;

    SoundPtr data;               // nullptr tant que pas chargé
    bool failed = false;         // fichier illisible

    float volume = 1.0f;         // 0 … 3 (300 %)
    bool loop = false;

    soundsearch::Indexed index;  // pour la recherche
};

/**
    Bibliothèque de sons : parcourt le dossier Sons et ses sous-dossiers (= catégories).
    Les fichiers sont décodés en arrière-plan (budget mémoire limité), ou à la demande
    au moment de les jouer.
*/
class SoundLibrary
{
public:
    SoundLibrary();
    ~SoundLibrary();

    juce::File getFolder() const { return folder; }
    void setFolder (const juce::File& f) { folder = f; }

    /** Reparcourt le dossier (rapide : ne décode rien). Garde les sons déjà chargés. */
    void rescan();
    /** Reparcourt seulement si des fichiers ont été ajoutés / supprimés / modifiés. */
    bool rescanIfChanged();
    /** Vérifie le dossier en arrière-plan (sans bloquer l'interface) ; s'il a changé,
        reparcourt puis appelle onFolderChanged (thread interface). */
    void checkForChangesAsync();
    std::function<void()> onFolderChanged;

    std::vector<SoundEntry>& getEntries() { return entries; }
    SoundEntry* find (const juce::String& key);

    /** Sous-dossiers (chemins relatifs triés, parents inclus). */
    const juce::StringArray& getFolders() const { return folders; }
    /** Nombre de sons dans un dossier (sous-dossiers compris). "" = tous. */
    int countIn (const juce::String& folderPath) const;
    static bool isInFolder (const SoundEntry&, const juce::String& folderPath);

    /** Charge le son tout de suite s'il ne l'est pas (bloquant : réservé aux tests). */
    SoundPtr ensureLoaded (SoundEntry&);

    /** Son prêt : rappel immédiat. Sinon chargement prioritaire en arrière-plan, puis rappel
        (thread interface) avec le son, ou nullptr si illisible. Renvoie false si ce son était
        déjà en attente (le second appel annule alors l'attente : clic = lire / ne plus lire). */
    bool playWhenLoaded (const juce::String& key, std::function<void (SoundPtr)> callback);
    bool isPending (const juce::String& key) const { return pending.count (key) > 0; }

    /** Appelé (thread interface) quand un son a fini de charger en arrière-plan. */
    std::function<void()> onSoundLoaded;

    int getNumLoaded() const;
    juce::String getLastError() const { return lastError; }

    static juce::String supportedWildcard() { return "*.wav;*.mp3;*.ogg;*.flac;*.aif;*.aiff"; }
    static std::shared_ptr<SoundData> decode (juce::AudioFormatManager&, const juce::File&, const juce::String& key,
                                              juce::String& error, juce::Thread* thread = nullptr);

private:
    struct Job { int generation; juce::String key; juce::File file; bool priority = false; };

    class Loader : public juce::Thread
    {
    public:
        explicit Loader (SoundLibrary&);
        void run() override;
        void add (const std::vector<Job>& jobs, int generation);
        void addPriority (const Job& job);
        void clear();

    private:
        SoundLibrary& owner;
        juce::WeakReference<SoundLibrary> weakOwner;
        juce::CriticalSection lock;
        std::vector<Job> queue;
        juce::WaitableEvent wake;
    };

    class Watcher : public juce::Thread
    {
    public:
        explicit Watcher (SoundLibrary&);
        void run() override;
        void poke() { wake.signal(); }
    private:
        juce::WeakReference<SoundLibrary> weakOwner;
        SoundLibrary& owner;
        juce::WaitableEvent wake;
    };

    void onLoaded (int generation, const juce::String& key, std::shared_ptr<SoundData> data, const juce::String& error);
    static juce::String computeFingerprint (const juce::Array<juce::File>& files);
    void publishWatchState();

    juce::File folder;
    juce::AudioFormatManager formats;
    std::vector<SoundEntry> entries;
    juce::StringArray folders;
    std::vector<SoundPtr> graveyard;
    juce::String fingerprint, lastError;
    int generation = 0;
    std::atomic<juce::int64> bytesLoaded { 0 };
    static constexpr juce::int64 memoryBudget = (juce::int64) 1024 * 1024 * 1024;   // ~1 Go préchargé max
    std::unique_ptr<Loader> loader;
    std::unique_ptr<Watcher> watcher;
    std::map<juce::String, std::vector<std::function<void (SoundPtr)>>> pending;
    juce::CriticalSection watchLock;      // protège les deux copies ci-dessous (lues par Watcher)
    juce::File watchFolder;
    juce::String watchFingerprint;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SoundLibrary)
};
