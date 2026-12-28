#pragma once

#include "Soundboard.h"

/**
    Change la durée d'un son sans changer sa hauteur. Calcul long : jamais sur le fil audio.

    Vocodeur de phase à phases verrouillées autour de chaque pic (Laroche et Dolson, 1999) :
      - les attaques passent à vitesse normale et gardent leur phase d'origine : elles claquent comme avant ;
      - la longueur d'analyse s'adapte au contenu : courte pour une voix, longue dans les graves pour des notes tenues ;
      - les deux canaux partagent les mêmes phases : l'image stéréo ne bouge pas.

    La hauteur, elle, se change en lisant le résultat plus ou moins vite (SoundPlayer) :
    durée × hauteur puis lecture × hauteur = même durée, autre hauteur.
*/
namespace stretch
{
/** Étire les images [from, to[ de `in` d'un facteur `factor` (2 = deux fois plus long). Renvoie false si `stop` l'a demandé. */
bool process (const SoundData& in, int from, int to, double factor, juce::AudioBuffer<float>& out, const std::function<bool()>& stop = {});

/** Facteur d'étirement dont un son a besoin avec ces réglages. 1 = rien à préparer. */
inline double factorFor (const SoundOptions& o)
{
    if (o.linked) return 1.0;
    const double f = std::pow (2.0, (double) o.pitch / 12.0) / (double) o.speed;
    return std::abs (f - 1.0) < 1.0e-4 ? 1.0 : f;
}
}

/**
    Prépare les versions étirées en arrière-plan et garde les dernières en mémoire (budget limité).
    Une demande plus récente pour le même son remplace la précédente : un vieux calcul n'arrive jamais après coup.
*/
class StretchCache : private juce::Thread
{
public:
    StretchCache();
    ~StretchCache() override;

    /** Version prête pour ces réglages : `base` lui-même s'il n'y a rien à étirer, nullptr s'il faut la préparer. */
    SoundPtr find (const SoundPtr& base, const SoundOptions&);
    /** Prépare la version (rappel sur le fil de l'interface, avec nullptr si elle est trop longue ou abandonnée). */
    void prepare (const SoundPtr& base, const SoundOptions&, std::function<void (SoundPtr)> done);
    /** Oublie les rappels en attente (le calcul en cours finit et reste en mémoire). */
    void cancel (const juce::String& key);
    void cancelAll();
    bool isPreparing (const juce::String& key) const;
    int countPreparing() const;

    static constexpr juce::int64 kBudget = (juce::int64) 128 * 1024 * 1024;
    static constexpr double kWholeSeconds = 90.0;      // au-delà, seule la partie choisie est préparée
    static constexpr double kMaxSeconds = 300.0;       // durée maximale préparée (en sortie)
    juce::int64 getBytes() const;

private:
    struct Request { SoundPtr base; double factor = 1; int from = 0, to = 0; std::uint64_t id = 0; };
    struct Item { SoundPtr base, data; double factor = 1; int from = 0, to = 0; std::uint64_t used = 0; };
    static Request describe (const SoundPtr&, const SoundOptions&);
    static bool covers (const Item&, const Request&);
    void run() override;

    mutable juce::CriticalSection lock;
    std::vector<Request> queue;
    std::vector<Item> items;
    std::uint64_t clock = 0;
    std::atomic<std::uint64_t> running { 0 };           // calcul en cours (0 = aucun)
    std::atomic<bool> abandon { false };
    struct Waiting { std::uint64_t id; std::function<void (SoundPtr)> done; };
    std::map<juce::String, Waiting> waiting;             // fil de l'interface seulement

    JUCE_DECLARE_WEAK_REFERENCEABLE (StretchCache)
};
