#pragma once

#include "Effects.h"

/**
    « Mon effet » (v1.12) : un effet que tu construis toi-même en empilant des briques
    (hauteur, égaliseur, filtre, distorsion, écho, réverb…), comme une chaîne de filtres dans OBS.

    Fils d'exécution :
    - l'interface modifie les curseurs d'une brique directement (valeurs atomiques) ;
    - ajouter / retirer / déplacer une brique construit une NOUVELLE chaîne (préparée sur le fil de
      l'interface), échangée en un seul pointeur atomique ; l'ancienne est libérée plus tard, quand le
      fil audio ne peut plus l'utiliser (aucune allocation ni verrou sur le fil audio).

    Sauvegarde : la chaîne s'écrit en clés « n », « m0.t », « m0.on », « m0.p0 »… (valeurs dans [0, 1]),
    ce qui la fait passer telle quelle dans les voix enregistrées et les fichiers .voixlab.
*/
namespace chain
{
enum class Type
{
    pitch = 0, eq3, filter, gain, distortion, crush, echo, reverb, tremolo, ring, chorus, compressor, gate, limiter,
    count
};

struct TypeInfo
{
    Type type;
    juce::String name, description;
    std::vector<ParamSpec> params;
};

/** Description des briques (nom, explication, curseurs). */
const TypeInfo& info (Type);
int numTypes();

/** Une brique dans une chaîne (description sérialisable, sans DSP). */
struct BrickDesc
{
    Type type = Type::gain;
    bool on = true;
    std::vector<float> values;      // un par curseur de la brique
};

using Desc = std::vector<BrickDesc>;
constexpr int kMaxBricks = 12;

Desc fromState (const std::map<juce::String, float>&);
void toState (const Desc&, std::map<juce::String, float>&);
BrickDesc makeBrick (Type);

/** Lit les filtres audio d'une collection de scènes OBS (fichier .json de
    %APPDATA%\\obs-studio\\basic\\scenes). Renvoie, pour chaque source qui a des filtres reconnus, son nom
    et la chaîne correspondante ; « skipped » liste les filtres impossibles à reprendre (VST…). */
struct ObsSource { juce::String name; Desc chain; juce::StringArray skipped; };
std::vector<ObsSource> readObsScenes (const juce::File& json, juce::String& error);
} // namespace chain

/** Fabrique l'effet « Mon effet » (enregistré dans la liste des effets). */
std::unique_ptr<Effect> createCustomEffect();

/** Accès à l'effet « Mon effet » pour l'interface (nullptr si ce n'est pas lui). */
class CustomEffectApi
{
public:
    virtual ~CustomEffectApi() = default;
    virtual chain::Desc getDesc() const = 0;
    /** Remplace toute la chaîne (structure + valeurs). Fil de l'interface. */
    virtual void setDesc (const chain::Desc&) = 0;
    /** Change un curseur d'une brique sans reconstruire la chaîne. Fil de l'interface. */
    virtual void setBrickValue (int brick, int param, float v) = 0;
    virtual void setBrickOn (int brick, bool on) = 0;
    /** Libère les anciennes chaînes que le fil audio n'utilise plus (appelé régulièrement par l'interface). */
    virtual void collectGarbage() = 0;
    static CustomEffectApi* of (Effect& e) { return dynamic_cast<CustomEffectApi*> (&e); }
};
