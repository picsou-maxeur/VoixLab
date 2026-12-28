#pragma once

#include "Settings.h"
#include "audio/AudioEngine.h"
#include "audio/Soundboard.h"
#include "audio/TimeStretch.h"

/** Une liste de lecture : des sons de la bibliothèque, dans un ordre, éventuellement plusieurs fois le même. */
struct Playlist
{
    struct Track { juce::String key; int id = 0; };      // id : distingue deux passages du même son
    juce::String uid, name;
    std::vector<Track> tracks;
    bool shuffle = false, repeat = false;
};

/**
    La « platine » : tout ce qui lance ou arrête un son passe par ici (page Soundboard, raccourcis, bandeau,
    menu près de l'horloge, mode compact, mini-fenêtre). Un seul arrêt pour tout le monde, qui annule
    aussi les sons encore en préparation : ils finissent de se préparer, mais ne partent plus.

    Priorités entre les modes de lecture :
      - une piste de liste se joue une fois, même si le son est réglé en boucle, puis la suivante part ;
      - « Un seul son à la fois » : un son lancé à la main met la liste en pause (elle se reprend quand tu veux) ;
      - « Quand on relance un son » ne concerne que les sons lancés à la main, jamais les pistes d'une liste ;
      - « Arrêter les sons » et « Silence général » arrêtent la liste : rien ne repart tout seul.
*/
class Deck : private juce::Timer
{
public:
    Deck (AudioEngine&, SoundLibrary&, Settings&);
    ~Deck() override;

    //--- Sons
    /** Lance le son dans l'appel. S'il joue déjà : arrêt, reprise ou superposition (réglage « Quand on relance un son »).
        S'il est en préparation : annule ce départ. */
    void toggle (const juce::String& key);
    /** Écoute privée : seulement dans le casque, jamais dans l'appel. */
    void togglePreview (const juce::String& key);
    /** Écoute privée avec d'autres réglages (découpe à l'essai, son d'origine). */
    void previewWith (const juce::String& key, const SoundOptions&);
    /** Arrête ce son partout, et annule son départ s'il est en préparation. */
    void stop (const juce::String& key);
    /** « Arrêter les sons » : sons, boucles, listes, écoutes privées et départs en attente. Ne touche ni au micro ni aux effets. */
    void stopAll();
    /** Un son au hasard parmi ceux-ci, jamais deux fois de suite le même si on a le choix. */
    void playRandom (const juce::StringArray& keys);

    /** Les réglages d'un son ont changé : on l'entend tout de suite ; hauteur et vitesse dès que c'est prêt. */
    void optionsChanged (const juce::String& key);

    enum class Where { call = 0, headphones = 1 };
    /** Ce son se prépare (chargement, ou hauteur / vitesse en calcul) avant de partir. */
    bool isPreparing (const juce::String& key, Where) const;
    /** Départs en préparation, pour les montrer et les annuler un par un. */
    std::vector<std::pair<juce::String, Where>> getWaiting() const;
    void cancelStart (const juce::String& key, Where);
    /** Charge ce son (et sa version à la bonne hauteur) sans le jouer : son choisi, son avec raccourci… */
    void loadSoon (const juce::String& key) { need (key, Where::headphones); }
    /** Sa nouvelle hauteur / vitesse est en cours de calcul (qu'il soit lancé ou non). */
    bool isTuning (const juce::String& key) const { return stretch.isPreparing (key); }

    struct Activity
    {
        int playing = 0;       // sons entendus dans l'appel (superpositions comprises)
        int waiting = 0;       // départs en préparation
        int previews = 0;      // écoutes privées
        bool listOn = false;   // une liste est en cours, même en pause
        bool canStop() const { return playing + waiting + previews > 0 || listOn; }
    };
    Activity getActivity() const;

    /** Sons favoris (identifiants), dans l'ordre alphabétique, y compris ceux dont le fichier a disparu. */
    juce::StringArray getFavourites() const;
    void setFavourites (const juce::StringArray&);
    /** Playlist que relance la touche « Lire la playlist ». */
    juce::String getLastList() const { return lastList; }
    void setLastList (const juce::String& uid) { if (now.uid.isEmpty()) { lastList = uid; settings.set ("sb.lastList", uid); } }

    //--- Listes de lecture
    const std::vector<Playlist>& getLists() const { return lists; }
    Playlist* findList (const juce::String& uid);
    juce::String createList (const juce::String& name, const juce::StringArray& keys = {});
    juce::String duplicateList (const juce::String& uid);
    void renameList (const juce::String& uid, const juce::String& name);
    /** Retire la liste (les sons restent dans la bibliothèque). La liste retirée peut être remise avec restoreList(). */
    Playlist removeList (const juce::String& uid);
    void restoreList (const Playlist&, int position);
    void addTracks (const juce::String& uid, const juce::StringArray& keys, int position = -1);
    /** Retire une piste ; renvoie son son, pour pouvoir annuler. */
    juce::String removeTrack (const juce::String& uid, int index);
    void moveTrack (const juce::String& uid, int from, int to);
    void setListMode (const juce::String& uid, bool shuffle, bool repeat);

    /** Lance une liste, depuis le début ou à partir d'une piste. */
    void playList (const juce::String& uid, int index = -1);
    /** Pause ou reprise de la liste en cours ; sans liste en cours, relance la dernière. */
    void togglePause();
    void nextTrack();
    void previousTrack();
    void stopList();

    struct ListState
    {
        juce::String uid;            // vide = aucune liste en cours
        int index = -1, next = -1;   // piste en cours et suivante (place dans la liste, -1 = aucune)
        bool paused = false, loading = false;
        double seconds = 0, total = 0;
        float position = 0;          // 0 … 1 dans le fichier
    };
    ListState getListState() const;

    //--- Historique (sons réellement partis dans l'appel)
    juce::StringArray getRecent() const;
    int getPlays (const juce::String& key) const { return settings.getInt (settingKey (key, "n"), 0); }
    void clearHistory();
    bool keepsHistory() const { return settings.getBool ("sb.history", true); }

    //--- Ordre manuel (tri « Ordre manuel ») : les sons absents de l'ordre viennent à la fin
    juce::StringArray getManualOrder() const;
    void setManualOrder (const juce::StringArray& keys);

    //--- Un son a changé de nom ou de dossier : réglages, image, ordre, listes, historique et raccourci suivent
    void keyChanged (const juce::String& oldKey, const juce::String& newKey);
    std::function<void (const juce::String& oldKey, const juce::String& newKey)> onKeyChanged;
    /** Oublie tout d'un son (il a été retiré). */
    void forget (const juce::String& key);
    /** Sons dont le fichier a disparu alors qu'on y tient (raccourci, favori, image, liste). */
    juce::StringArray findMissing (const juce::StringArray& withHotkey) const;

    /** Message à afficher (raison d'un refus, fichier illisible…). */
    std::function<void (const juce::String& text, bool warning)> say;
    /** Aucune sortie privée pour une écoute au casque (raison) : proposer d'en choisir une. */
    std::function<void (const juce::String& text)> noHeadphones;
    /** Un son a démarré, s'est arrêté ou se prépare ; une liste a changé. */
    std::function<void()> onChange;

    //--- Réglages propres à chaque son : « sound.<clé>.<réglage> », absents quand ils sont par défaut
    static constexpr int kNumFields = 13;
    static const char* const kFields[kNumFields];
    static juce::String settingKey (const juce::String& soundKey, const char* field) { return "sound." + soundKey + "." + field; }
    static juce::String playAction (const juce::String& soundKey) { return "sb.play." + soundKey; }
    static void load (Settings&, SoundEntry&);
    static void save (Settings&, const SoundEntry&);

    //--- Images des sons (miniatures carrées, dans le dossier de réglages)
    static constexpr int kImageSize = 160;
    juce::File imageFile (const juce::String& key) const;
    juce::Image getImage (const juce::String& key);
    /** crop : carré choisi dans l'image, en proportions (0 … 1). Image vide = retirer. */
    bool setImage (const juce::String& key, const juce::Image& source, juce::Rectangle<float> crop);

private:
    using StartKey = std::pair<juce::String, int>;
    void begin (const juce::String& key, Where, const SoundOptions&);
    void need (const juce::String& key, Where);
    /** Fait partir tout ce qui attend ce son et qui est prêt ; lance la préparation de ce qui ne l'est pas. */
    void serve (const juce::String& key);
    void tuned (const juce::String& key, const SoundPtr&);
    void launch (const juce::String& key, Where, const SoundPtr&, const SoundOptions&);
    void drop (const juce::String& key);
    bool mayPlay();
    void noteStart (const juce::String& key);

    void timerCallback() override;
    void saveLists();
    void startTrack();
    void trackReady (const SoundPtr&, const SoundOptions&);
    void advance (int direction);
    juce::String currentKey() const;
    void buildOrder (const Playlist&, int firstId);
    void syncOrder (const Playlist&);

    void changed() const { if (onChange) onChange(); }
    void tell (const juce::String& text, bool warning) const { if (say) say (text, warning); }

    AudioEngine& engine;
    SoundLibrary& library;
    Settings& settings;
    StretchCache stretch;
    std::map<StartKey, SoundOptions> starts;         // départs en préparation
    std::map<juce::String, SoundOptions> heard;      // hauteur / vitesse avec lesquelles chaque son joue en ce moment
    juce::Random random;
    juce::String lastRandom;

    std::vector<Playlist> lists;
    int nextTrackId = 1;
    struct Current
    {
        juce::String uid;
        std::vector<int> order;      // pistes (id), dans l'ordre de passage
        int pos = 0;
        SoundPlayer::Ticket ticket = 0;
        bool paused = false, loading = false;
        int missed = 0;              // pistes introuvables d'affilée
    } now;
    juce::String lastList;
    std::map<juce::String, juce::Image> images;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Deck)
};
