#pragma once

#include "Packs.h"

/**
    Sauvegardes (.voixsave) : une archive zip avec tes réglages et, si tu veux, tes sons. Pour changer de PC ou revenir
    en arrière. À ne pas confondre avec un pack (.voixpack), fait pour être envoyé à quelqu'un.

    Restaurer ne supprime rien : ce qui n'existe que dans la sauvegarde est ajouté, ce qui est pareil ne bouge pas, et ce
    qui diffère est montré, à toi de choisir. Tout est vérifié et préparé avant le premier changement, l'état d'avant part
    dans une copie de sécurité, et si quelque chose rate, tout revient comme avant. Les coupures en cours, la place des
    fenêtres et les mises à jour ne sont jamais touchées.
*/
namespace backup
{
constexpr const char* extension = ".voixsave";
/** Version des réglages enregistrés : 1 jusqu'à VoixLab 2.1, 2 depuis. */
constexpr int kSchema = 2;
constexpr juce::int64 kMaxTotal = (juce::int64) 1900 << 20;          // ce que le lecteur zip sait ouvrir

using Map = Settings::Map;
using Sounds = std::vector<std::pair<juce::String, juce::File>>;     // identifiant (chemin dans la bibliothèque), fichier

/** Dossier des sauvegardes : Documents\VoixLab\Sauvegardes. */
juce::File folder();
/** Réglages propres à ce PC : jamais sauvegardés, jamais restaurés. */
bool staysHere (const juce::String& key);

struct Count { int sounds = 0, recordings = 0, voices = 0, profiles = 0, lists = 0, hotkeys = 0; };
Count count (const Map&);
/** Dossier où vont les enregistrements de ta voix. */
juce::String recordingsFolder();

/** Avancement et annulation, partagés avec le fil qui travaille. */
struct Work
{
    std::atomic<double> progress { 0.0 };
    std::atomic<bool> cancelled { false };
};

//==============================================================================
/** Ce qu'il y a à écrire. */
struct Plan
{
    struct Item { juce::File file; juce::String key, entry; juce::int64 size = 0; bool image = false; };
    std::vector<Item> items;
    Map settings;
    Count count;
    juce::int64 bytes = 0;               // sons et images à copier
    bool full = false;                   // avec les fichiers des sons
    juce::String app;                    // version de VoixLab
};
/** Relevé rapide (fil de l'interface). sounds : toute la bibliothèque. */
Plan prepare (const Settings&, const Sounds& sounds, bool withSounds, bool withRecordings, const juce::String& appVersion);
/** Écrit l'archive, puis la relit en entier et la compare. N'importe quel fil. */
juce::Result write (const Plan&, const juce::File& destination, Work&);

//==============================================================================
/** Une sauvegarde, relue et vérifiée. Accepte aussi un ancien fichier VoixLab.settings. */
struct Archive
{
    struct Item { juce::String key, entry; juce::int64 size = 0; juce::uint64 hash = 0; };     // entry vide : fichier absent de l'archive
    juce::File file;
    juce::String error, app;             // error : raison du refus (vide = bonne)
    juce::Time date;
    bool full = false;
    Map settings;
    std::vector<Item> sounds, images;
    Count count;
    juce::int64 bytes = 0;
};
Archive open (const juce::File&, Work&);
/** Date et genre d'une sauvegarde, sans tout relire (pour la liste). */
struct Brief { juce::File file; juce::Time date; juce::int64 size = 0; bool full = false, automatic = false; };
std::vector<Brief> list (int most = 50);

//==============================================================================
/** Ce qui existe des deux côtés, en différent. */
struct Conflict
{
    enum Kind { group, device, voice, profile, list, hotkey, sound };
    Kind kind = group;
    juce::String id, name, here, there;
    juce::StringArray options;                        // device : appareils possibles ; sinon vide (garder, prendre, les deux)
    bool mayKeepBoth = false;
    int choice = 0;                                   // 0 : garder ce qui est ici ; 1 : prendre la sauvegarde ; 2 : les deux
};

struct Here
{
    Map settings;
    Sounds sounds;
    juce::File soundFolder;
    juce::StringArray inputs, outputs;                // appareils branchés
    std::function<juce::String (const juce::String&)> tidyVoices;       // remet la liste des voix au format du jour
};

struct Merge
{
    Archive archive;
    Here here;
    std::vector<Conflict> conflicts;
    juce::StringArray absent;                         // appareils de la sauvegarde qui ne sont pas là
    Count added;                                      // ce qui sera ajouté, quels que soient les choix
    int same = 0, missing = 0;                        // sons déjà là ; sons dont le fichier n'est nulle part
};
/** Compare avec ce qui est ici. Lit des fichiers : hors du fil de l'interface. */
Merge compare (Archive, Here, Work&);

//==============================================================================
/** Trace de la dernière restauration, dans le dossier des réglages : de quoi revenir en arrière, même après une coupure de courant. */
struct Journal
{
    bool valid = false, finished = false, seen = false, undone = false;
    juce::Time date;
    juce::String name, error;
    juce::File safety;
    juce::StringArray added, lines;                   // fichiers ajoutés (chemins complets) ; résumé
};
Journal readJournal (const juce::File& settingsFolder);
void writeJournal (const juce::File& settingsFolder, const Journal&);

/** Une restauration prête : tout est extrait, vérifié, et la copie de sécurité est faite. Rien n'a encore changé. */
struct Ready
{
    struct Move { juce::File from, to; };             // from vide : fichier à retirer
    juce::String error;
    juce::File work;
    Map settings;                                     // réglages après restauration (sans ceux de ce PC)
    std::vector<Move> moves;
    Journal journal;
};
Ready stage (const Merge&, const juce::File& settingsFolder, const juce::String& appVersion, Work&);
/** Pareil, pour annuler la dernière restauration à partir de sa copie de sécurité. */
Ready stageUndo (const Journal&, const Map& now, const juce::File& soundFolder, const juce::File& settingsFolder, Work&);
/** Abandon : retire les fichiers de travail. */
void discard (const Ready&);
/** Applique. À appeler quand plus rien n'utilise les sons ni les réglages (fenêtre fermée). Tout ou rien. */
bool commit (Ready&, Settings&);

//==============================================================================
/** Avant qu'une autre version touche aux réglages : une copie datée du fichier, une seule fois par version. */
void copyBeforeUpdate (Settings&, const juce::String& appVersion);
}
