#pragma once

#include "Deck.h"
#include "Hotkeys.h"

/**
    Packs de sons à partager (.voixpack) : une archive zip avec les sons, leurs réglages, leurs images et, si tu
    veux, leurs raccourcis et des listes de lecture. Aucun chemin de ton PC n'est écrit dedans.

    Un pack reçu vient de quelqu'un d'autre : on n'en croit rien. Seuls les fichiers décrits et reconnus comme des
    sons ou des images sont extraits, avec un nom refait à neuf, dans le dossier choisi, et jamais plus gros
    qu'annoncé. À la moindre anomalie, la bibliothèque reste exactement comme avant.
*/
namespace packs
{
constexpr const char* extension = ".voixpack";
constexpr int kMaxSounds = 1000;
constexpr juce::int64 kMaxSound = (juce::int64) 300 << 20, kMaxTotal = (juce::int64) 2 << 30, kMaxImage = 8 << 20;

struct Item
{
    juce::String entry, name, ext, folder, image;    // chemins dans l'archive, nom affiché, sous-dossier
    juce::int64 size = 0;
    juce::uint64 hash = 0;
    juce::var options;
    Hotkey hotkey;
    juce::String twin;                               // son identique déjà dans la bibliothèque (vide = aucun)
};
struct List { juce::String name; std::vector<int> tracks; bool shuffle = false, repeat = false; };

/** Ce que contient un pack, vérifié mais pas encore importé. */
struct Pack
{
    juce::File file;
    juce::String name, error;                        // error : raison du refus (vide = bon)
    std::vector<Item> items;
    std::vector<List> lists;
    juce::StringArray missing;                       // sons annoncés mais absents de l'archive
    juce::int64 bytes = 0;
    int twins = 0, hotkeys = 0;
};

//--- Écriture
struct Export
{
    juce::String name;
    juce::StringArray keys;
    juce::StringArray lists;                         // uid des listes à joindre (leurs sons sont ajoutés)
    bool withHotkeys = false;
};
/** Ce qu'il y a à écrire (relevé rapide, sur le fil de l'interface). */
struct Plan
{
    struct Entry { juce::File file; juce::String entry; int compression = 0; juce::var sound; };
    std::vector<Entry> files;
    juce::var manifest;
    int sounds = 0;
    juce::int64 bytes = 0;
};
Plan prepare (const Export&, Deck&, SoundLibrary&, const HotkeyManager&);
/** Écrit l'archive (n'importe quel fil). progress : 0 … 1. */
juce::Result write (Plan&, const juce::File& destination, double* progress = nullptr);

//--- Lecture
/** Vérifie l'archive et la décrit. N'écrit rien. */
Pack inspect (const juce::File&);
/** Cherche les sons déjà présents dans la bibliothèque (même contenu). Lit des fichiers : hors du fil de l'interface. */
void compareSounds (Pack&, const std::vector<std::pair<juce::String, juce::File>>& library);
/** Compte les raccourcis du pack encore libres ici. */
void countFreeHotkeys (Pack&, const HotkeyManager&);

struct Options { juce::String folder; bool skipTwins = false; };
struct Result
{
    juce::String error;
    std::vector<juce::String> keys;                  // un par son du pack (vide = pas importé)
    std::vector<juce::File> images;                  // idem, extraites dans un dossier de travail
    juce::File work;                                 // dossier de travail, à supprimer après apply()
    std::vector<juce::File> placed;                  // fichiers créés dans la bibliothèque
    int added = 0, skipped = 0;
};
/** Extrait tout dans un dossier de travail, vérifie, puis range les sons. Tout ou rien. N'importe quel fil. */
Result extract (const Pack&, const Options&, const juce::File& soundFolder, const std::function<bool (double)>& progress = {});
/** Retire ce que extract() a rangé (import abandonné). */
void undo (const Result&);
/** Pose les réglages, images, listes et raccourcis (fil de l'interface, après un nouveau parcours de la bibliothèque). */
void apply (const Pack&, const Result&, Deck&, SoundLibrary&, Settings&, HotkeyManager&, bool withHotkeys, juce::StringArray* newLists = nullptr);

//--- Contrôles communs avec les sauvegardes
/** Nom de fichier sûr sous Windows : caractères interdits retirés, noms réservés (CON, NUL…) évités. */
juce::String safeName (const juce::String&);
/** Chemin dans l'archive : un seul niveau, sous le dossier attendu, sans remontée ni lecteur. */
bool safeEntry (const juce::String& path, const char* top);
bool soundExtension (const juce::String& ext);
juce::uint64 hashOf (juce::InputStream&);
/** Un fichier à mettre dans une archive : ouvert seulement à son tour, et lu tant que keepGoing le permet. */
struct FileSource : juce::InputStream
{
    FileSource (const juce::File& f, std::function<bool()> go = {}) : file (f), keepGoing (std::move (go)) {}
    juce::int64 getTotalLength() override { return file.getSize(); }
    juce::int64 getPosition() override { return in != nullptr ? in->getPosition() : 0; }
    bool setPosition (juce::int64) override { return false; }
    bool isExhausted() override { return in != nullptr && in->isExhausted(); }
    int read (void*, int) override;
    juce::File file;
    std::function<bool()> keepGoing;
    std::unique_ptr<juce::FileInputStream> in;
};
/** Extrait un fichier de l'archive : exactement « size » octets, jamais plus, et pas un programme déguisé en son. */
bool unpack (juce::ZipFile&, const juce::String& entry, const juce::File& to, juce::int64 size, juce::uint64* hash, bool sound);
}
