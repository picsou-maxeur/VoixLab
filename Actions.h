#pragma once

#include "Hotkeys.h"

/** Les commandes générales de VoixLab : un seul nom pour la même commande, partout dans l'interface. */
namespace actions
{
inline constexpr const char* micMute   = "mic.toggleMute";
inline constexpr const char* silence   = "output.toggleMute";
inline constexpr const char* holdMute  = "hold.micMute";
inline constexpr const char* stopAll   = "sb.stopall";
inline constexpr const char* fxToggle  = "fx.toggle";
inline constexpr const char* fxHold    = "hold.fx";
inline constexpr const char* monitor   = "monitor.toggle";
inline constexpr const char* listPause = "list.toggle";
inline constexpr const char* listNext  = "list.next";
inline constexpr const char* listPrev  = "list.prev";
inline constexpr const char* random    = "sb.random";
inline constexpr const char* mini      = "mini.toggle";
inline constexpr const char* miniClicks = "mini.through";
inline const juce::String playList { "list.play." };          // suivi de l'identifiant de la playlist
inline const juce::String profile  { "profile." };            // suivi de l'identifiant du profil

struct Command
{
    const char* id;
    const char* label;
    const char* help;
    int suggested;          // touche proposée (code Windows), 0 = aucune
    bool sound = false;     // rangée avec les sons plutôt qu'avec les commandes générales
};

/** Dans l'ordre d'affichage. Les quatre premières sont les commandes de l'appel (F7 à F10). */
inline const std::vector<Command>& all()
{
    static const std::vector<Command> list {
        { stopAll,  "Arrêter les sons",      "Sons, boucles et écoutes. Ta voix continue.",               0x76 },
        { micMute,  "Couper mon micro",      "Seule ta voix est coupée, les sons restent possibles.",     0x77 },
        { silence,  "Silence général",       "Plus rien ne part dans l'appel : ni voix, ni sons.",         0x78 },
        { holdMute, "Couper en maintenant",  "Micro coupé tant que la touche est enfoncée.",               0x79 },
        { fxToggle, "Activer ou couper l'effet",      "Sans effet, on entend ta voix naturelle.",          0 },
        { fxHold,   "Effet en maintenant",            "Effet actif tant que la touche est enfoncée.",      0 },
        { monitor,  "M'écouter",                      "T'entendre dans ton casque.",                       0 },
        { mini,     "Afficher la mini-fenêtre",       "Par-dessus ton jeu, sans lui prendre le clavier.",  0 },
        { miniClicks, "Mini-fenêtre : laisser passer les clics", "Pour cliquer dans le jeu à travers elle.", 0 },
        { listPause, "Lire ou mettre en pause la playlist", "Sans playlist en cours : relance la dernière.", 0, true },
        { listNext, "Piste suivante",                 "Dans la playlist en cours.",                        0, true },
        { listPrev, "Piste précédente",               "Dans la playlist en cours.",                        0, true },
        { random,   "Un son au hasard",               "Dans le dossier ouvert de la soundboard.",          0, true },
    };
    return list;
}
inline const Command* find (const juce::String& id)
{
    for (auto& c : all()) if (id == c.id) return &c;
    return nullptr;
}
inline juce::String labelOf (const juce::String& id)
{
    const auto* c = find (id);
    return c != nullptr ? juce::String::fromUTF8 (c->label) : id;
}
} // namespace actions
