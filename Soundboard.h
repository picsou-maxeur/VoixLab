#pragma once

#include "../Background.h"
#include <map>
#include <functional>

#include "../JuceIncludes.h"
#include "SoundSearch.h"
#include "DSP.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

/**
    Un son décodé en mémoire. Rangé en 16 bits (deux fois moins de mémoire qu'en flottant, sans
    différence audible : l'échelle est calée sur la crête du son).
*/
struct SoundData
{
    juce::String key;          // nom du fichier, sert d'identifiant
    juce::String displayName;  // nom sans extension
    juce::File file;

    std::vector<std::int16_t> pcm;     // canaux entrelacés
    int channels = 2, frames = 0;
    float scale = 1.0f / 32768.0f;     // valeur d'un pas
    double sampleRate = 48000.0;

    float normGain = 1.0f;             // gain pour amener le son à un volume standard (égalisation)
    int firstFrame = 0, lastFrame = 0; // partie utile (sans le blanc du début et de la fin)
    std::vector<float> wave;           // forme d'onde pour l'affichage (0 … 1)
    double origin = 0.0, span = 1.0;   // version étirée : quelle partie du fichier d'origine elle contient

    static constexpr int kWaveBins = 240;

    double lengthSeconds() const { return frames / sampleRate; }
    juce::int64 bytes() const    { return (juce::int64) pcm.size() * (juce::int64) sizeof (std::int16_t); }
    /** Remplit pcm (16 bits), l'échelle, la partie utile, l'égalisation et la forme d'onde. */
    void setAudio (juce::AudioBuffer<float>& audio, double rate);
};

using SoundPtr = std::shared_ptr<const SoundData>;

//==============================================================================
/** Réglages propres à un son. Le fichier d'origine n'est jamais modifié. */
struct SoundOptions
{
    float volume = 1.0f;         // 0 … 3 (300 %)
    bool  loop = false;
    float semitones = 0.0f;      // mode lié : vitesse + hauteur ensemble, comme une cassette (-12 … +12)
    float start = 0.0f;          // découpe : début et fin, 0 … 1 (0 et 1 = tout le son)
    float end = 1.0f;

    bool  linked = true;         // false : hauteur et vitesse séparées (voir TimeStretch)
    float pitch = 0.0f;          // mode séparé : demi-tons, -12 … +12
    float speed = 1.0f;          // mode séparé : 0,5 … 2
    float fadeIn = 0.0f, fadeOut = 0.0f;      // fondus, en secondes entendues

    bool isTrimmed() const { return start > 0.0005f || end < 0.9995f; }
    bool isRetuned() const { return linked ? semitones != 0.0f : (pitch != 0.0f || speed != 1.0f); }
    bool hasFades() const { return fadeIn > 0.0f || fadeOut > 0.0f; }
    /** Ce qu'on entend n'est plus tout à fait le fichier d'origine (découpe, hauteur, vitesse, fondus). */
    bool isModified() const { return isTrimmed() || isRetuned() || hasFades(); }
    bool isDefault() const { return volume == 1.0f && ! loop && ! isModified() && linked; }
    /** Vitesse de lecture du fichier (ou de sa version étirée) : c'est elle qui fait la hauteur. */
    float playRate() const { return std::pow (2.0f, juce::jlimit (-24.0f, 24.0f, linked ? semitones : pitch) / 12.0f); }
    /** Durée entendue de la partie choisie. */
    double heardSeconds (double fileSeconds) const { return fileSeconds * (double) (end - start) / (linked ? (double) playRate() : (double) speed); }
};

/**
    Lecteur multi-voix temps réel. Les commandes (play/stop) viennent de l'interface,
    le rendu se fait sur le thread audio.

    Un son part sans le blanc du début du fichier (un mp3 en a toujours un peu), ne claque ni au
    début, ni à la fin, ni au bouclage, et garde ses aigus quand sa fréquence n'est pas celle de la
    sortie (voir SincKernel).
*/
class SoundPlayer
{
public:
    /** Que faire quand on relance un son qui joue déjà ? */
    enum class Retrigger { stop = 0, restart = 1, overlap = 2 };

    void prepare (double sampleRate);

    /** Numéro d'une lecture (0 = pas lancée). */
    using Ticket = juce::uint64;

    /** Lance le son. S'il joue déjà : arrêt, reprise du début ou superposition (voir retrigger).
        Renvoie le numéro de la lecture, ou 0 si rien n'a été lancé. */
    Ticket toggle (const SoundPtr& sound, const SoundOptions& options);
    /** Lance toujours le son, sans jamais l'arrêter s'il joue déjà (piste d'une liste). */
    Ticket play (const SoundPtr& sound, const SoundOptions& options);
    void stop (const juce::String& key);
    void stopTicket (Ticket);
    void stopAll();
    /** Coupe tout immédiatement (la carte son s'est arrêtée : plus rien ne serait joué). */
    void clearAll();
    /** Applique tout de suite de nouveaux réglages au son s'il est en train de jouer. `newData` : autre version
        du même son (hauteur ou vitesse changée), reprise au même endroit. */
    void update (const juce::String& key, const SoundOptions& options, const SoundPtr& newData = nullptr);
    /** Pause et reprise d'une lecture, sans clic. */
    void setPaused (Ticket, bool);
    /** Va à cet endroit du fichier (0 … 1), sans clic. */
    void seek (Ticket, float where);

    enum class State { gone, playing, paused, finished };
    /** Où en est une lecture. « finished » = arrivée au bout toute seule ; « gone » = arrêtée (ou inconnue). */
    State getState (Ticket) const;

    bool isPlaying (const juce::String& key) const;
    bool anyPlaying() const { return countPlaying() > 0; }
    int countPlaying() const;

    struct Playing
    {
        juce::String key;
        float progress = 0;      // 0 … 1 dans la partie jouée
        float position = 0;      // 0 … 1 dans le fichier entier
        Ticket ticket = 0;
        double seconds = 0, total = 0;     // temps entendu et durée de la partie jouée
        bool paused = false;
    };
    /** État de tous les sons en cours. Un seul verrou pour toute l'interface. */
    std::vector<Playing> getPlayingSnapshot() const;

    std::atomic<float> masterGain { 0.8f };     // 0 … 3 (300 %)
    std::atomic<bool>  normalise  { true };     // égaliser le volume des sons
    std::atomic<Retrigger> retrigger { Retrigger::stop };
    std::atomic<bool>  oneAtATime { false };    // un nouveau son arrête les autres
    std::atomic<bool>  blocked    { false };    // silence général : toggle() refuse de lancer un son

    /** Thread audio : ajoute les sons en cours dans L/R (doivent être mis à zéro avant). Le total passe
        par un limiteur : un son poussé à 300 % est contenu au lieu de saturer (retard fixe de 1,5 ms). */
    void render (float* L, float* R, int numSamples);
    int getLatency() const { return limiter.getLatency(); }

private:
    struct Voice
    {
        SoundPtr data;
        double pos = 0, first = 0, last = 0;    // en images du fichier : position, début et fin de la partie jouée
        double loopFrom = 0;                    // où reprendre en boucle
        float speed = 1.0f;
        float gain = 1.0f, gainNow = 1.0f;      // (lissé : bouger le volume ne grésille pas)
        float fade = 1.0f;
        int played = 0;                         // échantillons rendus (fondu de départ)
        double fadeIn = 0, fadeOut = 0;         // fondus choisis, en images du fichier
        float hold = 1.0f;                      // pause : 1 = joue, 0 = en pause (glisse en quelques ms)
        bool paused = false;
        bool loop = false;
        bool active = false;
        bool stopping = false;
        bool fastFade = false;     // son « remplacé » : fondu court
        juce::uint64 order = 0;    // ordre de lancement (pour remplacer le plus ancien)
    };

    static void setRegion (Voice&, const SoundOptions&);
    Voice* freeVoice() noexcept;
    Ticket start (const SoundPtr&, const SoundOptions&);

    static constexpr int kMaxPlaying = 24;      // sons audibles en même temps
    std::array<Voice, kMaxPlaying + 8> voices;  // + places pour les fondus de sortie
    mutable juce::SpinLock lock;
    double rate = 48000.0;
    float fadeStep = 0.002f, fastFadeStep = 0.01f, gainSmooth = 0.002f;
    juce::uint64 counter = 0;
    std::array<Ticket, 32> ended {};            // dernières lectures arrivées au bout toutes seules
    size_t endedPos = 0;
    vdsp::StereoLimiter limiter;
    int quietFor = 1 << 20;                     // échantillons depuis le dernier son (le limiteur se repose)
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

    SoundOptions options;        // volume, boucle, découpe…
    bool favourite = false;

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

    // --- Fichiers (thread interface). newKey : nouvel identifiant du son. Reparcourt le dossier. ---
    juce::Result rename (const juce::String& key, const juce::String& newName, juce::String& newKey);
    juce::Result moveTo (const juce::String& key, const juce::String& folderPath, juce::String& newKey);
    /** Envoie le fichier dans la corbeille de Windows. */
    juce::Result trash (const juce::String& key);

    /** Sous-dossiers (chemins relatifs triés, parents inclus). */
    const juce::StringArray& getFolders() const { return folders; }
    /** Nombre de sons dans un dossier (sous-dossiers compris). "" = tous. */
    int countIn (const juce::String& folderPath) const;
    static bool isInFolder (const SoundEntry&, const juce::String& folderPath);

    /** Charge le son tout de suite s'il ne l'est pas (bloquant : réservé aux tests). */
    SoundPtr ensureLoaded (SoundEntry&);

    /** Pour quoi on attend un son : le jouer dans l'appel, ou l'écouter au casque. */
    enum class Use { call, headphones };
    /** Son prêt : rappel immédiat. Sinon chargement prioritaire en arrière-plan, puis rappel
        (thread interface) avec le son, ou nullptr si illisible. Renvoie false si ce son était
        déjà attendu pour la même chose (le second appel annule alors l'attente : clic = lire / ne plus lire). */
    bool request (const juce::String& key, Use, std::function<void (SoundPtr)> callback);
    /** Oublie les attentes : le son finit de se charger, mais personne n'est rappelé. */
    void cancel (const juce::String& key) { pending.erase (key); }
    void cancelAll() { pending.clear(); }
    bool isWaiting (const juce::String& key, Use) const;
    int countWaiting (Use) const;

    /** Ordre de préchargement : 0 = en premier (sons avec un raccourci), puis 1 (favoris), 2 (les autres). */
    std::function<int (const juce::String& key)> urgency;
    /** Appelé (thread interface) quand un son a fini de charger en arrière-plan. */
    std::function<void()> onSoundLoaded;

    int getNumLoaded() const;
    juce::String getLastError() const { return lastError; }

    static juce::String supportedWildcard();
    static bool isSupportedFile (const juce::File&);

    /** Résultat d'un ajout de fichiers. */
    struct Import
    {
        juce::StringArray added;                     // clés des nouveaux sons
        juce::StringArray twins, twinPaths;          // déjà dans la bibliothèque, au même contenu (« nom » et chemin d'origine)
        juce::StringArray ignored;                   // pas des sons
        juce::StringArray unreadable;                // fichiers abîmés, vides, ou impossibles à copier
        int tooMany = 0;                             // beaucoup trop de fichiers d'un coup : rien n'a été copié
    };
    /** Copie des fichiers dans un dossier de la bibliothèque, en arrière-plan (jamais d'écrasement : le
        nom est complété si besoin), puis reparcourt. D'une vidéo, seul le son est gardé (.flac).
        Un son déjà présent n'est pas recopié, sauf avec keepTwins. */
    static constexpr int kMaxImport = 500;
    void importFilesAsync (const juce::StringArray& paths, const juce::String& targetFolder, bool keepTwins,
                           std::function<void (Import)> done);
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
    /** Contenu du dossier Sons : fichiers lisibles, sous-dossiers (même vides), et une empreinte du tout. */
    struct Listing { juce::Array<juce::File> files, folders; juce::String fingerprint; };
    static Listing listFolder (const juce::File& root);
    void publishWatchState();

    juce::File folder;
    juce::AudioFormatManager formats;
    juce::Result relocate (const juce::String& key, const juce::File& destination, juce::String& newKey);

    std::vector<SoundEntry> entries;
    std::unordered_map<juce::String, size_t> byKey;      // identifiant -> place dans entries
    juce::StringArray folders;
    struct Carried { juce::String key; SoundPtr data; } carried;
    std::vector<SoundPtr> graveyard;
    juce::String fingerprint, lastError;
    int generation = 0;
    std::atomic<juce::int64> bytesLoaded { 0 };
    static constexpr juce::int64 memoryBudget = (juce::int64) 400 * 1024 * 1024;    // préchargé au plus (16 bits)
    std::unique_ptr<Loader> loader;
    std::unique_ptr<Watcher> watcher;
    struct Waiter { Use use; std::function<void (SoundPtr)> callback; };
    std::map<juce::String, std::vector<Waiter>> pending;
    juce::CriticalSection watchLock;      // protège les deux copies ci-dessous (lues par Watcher)
    juce::File watchFolder;
    juce::String watchFingerprint;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SoundLibrary)
};
