#pragma once

#include "JuceIncludes.h"

/**
    Installer une nouvelle version à la fermeture, sans jamais croire le serveur sur parole.

    - Chaque version publiée est décrite par un petit fichier (kManifest), signé avec la clé privée de l'auteur. VoixLab ne
      connaît que la clé publique : sans signature juste, rien ne s'installe.
    - L'archive doit avoir la taille et l'empreinte écrites dans cette description, et la version doit être plus récente que
      celle-ci : une ancienne version, même bien signée, est refusée.
    - Le nouveau VoixLab.exe est sorti à part et se vérifie lui-même (kSelfTest) avant qu'on touche à quoi que ce soit.
    - Quand VoixLab est complètement fermé : l'ancien exe devient « VoixLab.ancien.exe », le nouveau prend sa place. Au
      moindre problème, l'ancien revient.
    - Au démarrage suivant, la nouvelle version confirme qu'elle marche. Après deux démarrages ratés, VoixLab propose de
      remettre l'ancienne.

    Comment signer une version : docs/PUBLIER.md.
*/
namespace update
{
constexpr const char* kManifest = "VoixLab-maj.json";
constexpr const char* kSignature = "VoixLab-maj.json.sig";
constexpr const char* kSelfTest = "--verifier";

/** Ce que dit une description signée. error : raison du refus. */
struct Release
{
    juce::String version, file, sha256, exe, exeSha256, error;
    juce::int64 size = 0;
};

/** Signature RSA (PKCS #1 v1.5, SHA-256). key : module en hexadécimal ; l'exposant est 65537. */
bool signatureIsGood (const juce::MemoryBlock& text, const juce::MemoryBlock& signature, const juce::String& key);
/** Contrôle la signature d'abord, le contenu ensuite. */
Release read (const juce::MemoryBlock& text, const juce::MemoryBlock& signature, const juce::String& key, const juce::String& current);
/** Contrôle l'archive et en sort le nouvel exe, contrôlé lui aussi. */
juce::Result extract (const juce::File& zip, const Release&, const juce::File& exe);
/** Lance cet exe avec kSelfTest (ni fenêtre, ni audio, ni réglages) et attend son verdict. */
bool tryOut (const juce::File& exe);

/** Remplace l'exe en service. L'ancien reste à côté. Tout ou rien. */
juce::Result install (const juce::File& target, const juce::File& fresh, const juce::String& sha256);
juce::File previousOf (const juce::File& target);
/** Remet l'ancien exe à sa place. */
juce::Result goBack (const juce::File& target);

/** Suivi des premiers démarrages d'une version fraîchement installée (folder : dossier des réglages). */
void markInstalled (const juce::File& folder, const juce::String& from, const juce::String& to);
/** À appeler au démarrage. Nombre d'essais sans confirmation, celui-ci compris ; 0 : rien à surveiller. */
int countStart (const juce::File& folder, const juce::String& version, juce::String* from = nullptr);
void confirmStart (const juce::File& folder);
}

//==============================================================================
/**
    Nouvelles versions, lues sur la page publique du projet (GitHub Releases). Rien n'est envoyé.

    Vérifier et télécharger marchent dès qu'une version est publiée : le fichier reçu est contrôlé (taille et
    empreinte SHA-256 annoncées par GitHub), puis rangé dans Téléchargements. L'installation à la fermeture demande
    en plus que la version soit signée : voir kPublicKey et l'espace de noms update.
*/
class UpdateChecker : private juce::Thread
{
public:
    explicit UpdateChecker (juce::String currentVersion);
    ~UpdateChecker() override;

    struct Result
    {
        bool ok = false;          // la vérification a marché
        bool newer = false;       // une version plus récente existe
        bool ahead = false;       // la nôtre est plus récente que la dernière publiée
        bool nothing = false;     // aucune version n'est publiée (ou la page n'est pas publique)
        juce::String version;     // ex. "2.1"
        juce::String url;         // page à ouvrir
        juce::String notes, error;
        juce::String asset, assetName, sha256;       // archive de l'appli
        juce::String manifest, signature;            // description signée (vides : version pas signée)
        juce::int64 size = 0;
    };
    enum class State { idle, checking, downloading, ready };

    /** Rappel sur le fil de l'interface. Une seule opération à la fois. */
    void check (std::function<void (Result)> done);
    /** Appelé après chaque vérification, d'où qu'elle vienne. */
    std::function<void (const Result&)> onResult;
    const Result& getLast() const { return last; }

    bool canDownload() const { return last.newer && last.asset.isNotEmpty(); }
    void download();
    void cancelDownload();
    float getProgress() const { return progress.load(); }
    juce::File getDownloadedFile() const { return file; }
    juce::String getDownloadError() const { return downloadError; }

    State getState() const { return state; }
    bool isBusy() const { return state == State::checking || state == State::downloading; }
    bool isChecking() const { return state == State::checking; }
    /** Augmente à chaque changement (pour rafraîchir l'affichage). */
    int getChangeCount() const { return changes; }

    /** L'installation à la fermeture est-elle possible ? Il faut une clé publique, donc des versions signées. */
    bool canInstall() const { return publicKey.isNotEmpty(); }
    /** La version téléchargée est signée, vérifiée, essayée : elle peut s'installer à la fermeture. */
    bool isInstallable() const { return state == State::ready && fresh.existsAsFile(); }
    /** Demandée pour la prochaine fermeture. automatic : le demander tout seul dès qu'une version est prête (Réglages). */
    bool installOnExit = false, automatic = false;
    /** À exécuter quand plus rien ne tourne (vide : rien à installer). target : l'exe à remplacer. */
    std::function<juce::Result()> getInstaller (const juce::File& target, const juce::File& settingsFolder) const;

    /** -1, 0 ou 1 selon que a est plus ancienne, égale ou plus récente que b (« 1.12.4 », « v2.0 »…). */
    static int compareVersions (const juce::String& a, const juce::String& b);
    /** Réponse de GitHub → résultat. Tout ce qui sort du projet est refusé. */
    static Result parse (const juce::String& json, const juce::String& currentVersion);
    static juce::String sha256 (juce::InputStream&);
    static constexpr const char* kProjectPage = "https://github.com/picsou-maxeur/VoixLab";
    /** Clé publique RSA (module, en hexadécimal) qui signe les versions. Vide : canal pas encore signé. */
    static constexpr const char* kPublicKey = "";

    /** Lit une adresse dans un flux. Remplaçable par les tests (aucun accès au réseau). */
    using Fetch = std::function<bool (const juce::String& url, juce::OutputStream&, std::function<bool (juce::int64)> onBytes)>;
    Fetch fetch;
    juce::String publicKey = kPublicKey;
    std::function<bool (const juce::File&)> tryOut = update::tryOut;
    /** Fichiers de travail d'une installation (jamais Téléchargements). */
    juce::File workFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VoixLab-maj");
    juce::File downloadFolder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");

private:
    void run() override;
    bool rested();
    void post (std::function<void()>);
    bool fetchFromWeb (const juce::String& url, juce::OutputStream&, std::function<bool (juce::int64)> onBytes);
    juce::String current;
    std::function<void (Result)> callback;
    Result last;
    State state = State::idle;
    int changes = 0;
    std::atomic<float> progress { 0.0f };
    juce::File file, fresh;
    update::Release release;
    juce::String downloadError;
    std::atomic<int> httpStatus { 0 };
    juce::CriticalSection streamLock;
    std::unique_ptr<juce::WebInputStream> stream;
    JUCE_DECLARE_WEAK_REFERENCEABLE (UpdateChecker)
};
