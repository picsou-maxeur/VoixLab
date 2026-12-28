#pragma once

#include "Settings.h"
#include "SystemIntegration.h"

/** Un profil : des réglages pour un jeu ou un usage. */
struct Profile
{
    /** Ce qu'un profil peut régler. Le reste vient du profil « Par défaut ». Les coupures (micro, silence) et leurs
        touches n'en font jamais partie. */
    enum Part { voice = 1, mix = 2, sounds = 4, mini = 8, look = 16, keys = 32, every = 63,
                soundsPlace = 64, miniPlace = 128 };             // dossier ouvert, place de la mini-fenêtre : suivent sans « Enregistrer »
    /** Que faire quand on quitte l'appli qui l'a déclenché. */
    enum Leave { previous = 0, keep, common };

    juce::String uid, name;
    int icon = 0;
    bool automatic = false;
    juce::StringArray apps;                       // noms de programmes, en minuscules (« jeu.exe »)
    int onLeave = previous;
    int parts = voice | mix | sounds | mini;
    std::map<int, juce::String> saved;            // réglages enregistrés, un texte par partie
    std::map<int, juce::String> draft;            // retouches faites depuis, gardées quand on change de profil

    juce::String value (int part) const;
    bool has (int part) const { return (parts & (part == soundsPlace ? sounds : part == miniPlace ? mini : part)) != 0; }
    static bool isSoft (int part) { return part > every; }
};

/**
    Profils par jeu ou par usage. Le premier, « Par défaut », contient tes choix habituels et s'enregistre tout seul ;
    il sert aussi pour tout ce qu'un autre profil ne règle pas. Les retouches faites dans un autre profil restent un
    brouillon (retrouvé en revenant dessus) jusqu'à « Enregistrer » ou « Annuler ».

    Changer de profil ne lance aucun son, ne change aucun appareil et ne touche à aucune coupure.
*/
class Profiles : private juce::Timer
{
public:
    explicit Profiles (Settings&);
    ~Profiles() override;

    /** Fournis par l'appli : lire une partie des réglages en cours, et la remettre. */
    std::function<juce::String (int part)> capture;
    std::function<void (int part, const juce::String& value)> apply;
    /** Un son a changé d'identifiant : à corriger dans ce texte. */
    std::function<void (int part, juce::String& value, const juce::String& from, const juce::String& to)> follow;
    std::function<void()> onChanged;
    /** Le profil vient de changer tout seul. */
    std::function<void (const Profile&)> onAutomatic;

    //--- Liste
    const std::vector<Profile>& getAll() const { return all; }
    const Profile* find (const juce::String& uid) const;
    const Profile& getActive() const;
    static bool isCommon (const Profile& p) { return p.uid == kCommon; }

    /** Nouveau profil avec les réglages en cours ; il devient actif (rien ne change à l'oreille). */
    juce::String create (const juce::String& name, int icon);
    juce::String duplicate (const juce::String& uid);
    void rename (const juce::String& uid, const juce::String& name, int icon);
    /** Retire un profil (« Par défaut » reprend la main s'il était actif). De quoi l'annuler : restore(). */
    std::pair<Profile, int> remove (const juce::String& uid);
    void restore (const Profile&, int index);
    juce::String uniqueName (const juce::String& wanted, const juce::String& exceptUid = {}) const;

    //--- Changer de profil
    /** Choix fait à la main : il tient tant que la même appli reste devant. */
    bool activate (const juce::String& uid);
    /** Le profil actif a des retouches pas encore enregistrées. */
    bool isModified() const;
    void saveChanges();
    void revertChanges();
    void setPart (const juce::String& uid, int part, bool on);

    //--- Automatisme
    void setAutomatic (const juce::String& uid, bool);
    /** Associe un programme (une appli n'appartient qu'à un profil). Renvoie le nom du profil qui l'avait, s'il y en a un. */
    juce::String addApp (const juce::String& uid, const juce::String& program);
    void removeApp (const juce::String& uid, const juce::String& program);
    void setOnLeave (const juce::String& uid, int leave);
    /** Verrouillé : il ne change plus tout seul, jusqu'à la fermeture de VoixLab. */
    bool isLocked() const { return locked; }
    void setLocked (bool);
    /** Changer tout seul (réglage général). */
    bool isAutomaticOn() const;
    void setAutomaticOn (bool);
    bool hasAutomatic() const;

    void soundMoved (const juce::String& from, const juce::String& to);
    /** À appeler une fois l'appli prête. */
    void start();

    //--- Pour les tests
    std::function<juce::String()> frontApp = sysint::frontApp;
    void watch (double nowMs);
    static constexpr double kDelayMs = 700.0;            // l'appli doit rester devant ce temps-là

private:
    static constexpr const char* kCommon = "defaut";
    void timerCallback() override { watch (juce::Time::getMillisecondCounterHiRes()); }
    Profile* get (const juce::String& uid);
    Profile& ownerOf (const juce::String& activeUid, int part);
    const Profile* wantedFor (const juce::String& app) const;
    void keepCurrent();
    bool switchTo (const juce::String& uid);
    void changed();
    void save();

    Settings& settings;
    std::vector<Profile> all;
    juce::String active;
    juce::String before;                                  // profil à remettre en quittant l'appli
    bool byItself = false, locked = false;
    juce::String candidate, settled, handFor;             // appli vue devant, appli stable, appli pour laquelle on a choisi à la main
    double since = 0;
};
