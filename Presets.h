#pragma once

#include "audio/VoiceEngine.h"
#include "Settings.h"
#include "Hotkeys.h"

#include <map>
#include <optional>

/**
    « Mes voix » : réglages enregistrés sous un nom (v1.10).

    Une voix = un effet + tous ses curseurs (par identifiant, jamais par position : si un effet
    gagne un curseur dans une version future, la voix se charge quand même et le nouveau curseur
    prend sa valeur par défaut) + Dosage + Volume + le 2e effet combiné et ses réglages.

    Les voix sont INDÉPENDANTES des réglages « de base » de chaque effet : appliquer une voix
    ne touche pas aux réglages que tu as faits sur la carte de l'effet. Quand tu reviens sur la
    carte de l'effet, tu retrouves tes réglages d'avant.

    Pendant qu'une voix est active, bouger un curseur la met dans l'état « modifié » (brouillon
    gardé même si tu fermes l'appli) : « Mettre à jour » l'enregistre, « Annuler les changements »
    revient à la voix enregistrée.
*/
class PresetManager
{
public:
    struct Snapshot
    {
        juce::String effectId;
        std::map<juce::String, float> params;
        float dosage = 1.0f, volume = 0.5f;
    };

    struct Preset
    {
        juce::String uid, name;
        Snapshot main;
        bool hasSecond = false;
        Snapshot second;

        // Apparence (v1.12.2) : icône d'un effet au choix, couleur, ou une image perso
        juce::String iconId;          // vide = icône de l'effet de base
        juce::uint32 colour = 0;      // 0 = couleur de l'effet de base
        juce::String imageData;       // PNG en base64 (128 × 128), vide = pas d'image
        juce::Image image;            // image décodée (pour l'affichage)
    };

    PresetManager (VoiceEngine&, Settings&, HotkeyManager&);

    /** Lit les voix enregistrées et ré-applique la voix active (avec son brouillon s'il y en a un). */
    void load();

    int size() const noexcept                      { return (int) presets.size(); }
    const Preset& get (int i) const                { return presets[(size_t) i]; }
    int indexOf (const juce::String& uid) const;
    const Preset* find (const juce::String& uid) const;

    static juce::String actionFor (const juce::String& uid)          { return "preset." + uid; }
    static bool isPresetAction (const juce::String& action)          { return action.startsWith ("preset."); }
    static juce::String uidFromAction (const juce::String& action)   { return action.fromFirstOccurrenceOf ("preset.", false, false); }

    // --- état ---
    const juce::String& getActiveUid() const noexcept { return active; }
    bool hasActive() const noexcept { return active.isNotEmpty(); }
    /** Les réglages en cours ne sont plus ceux de la voix active. */
    bool isModified() const;
    /** Petite description : « Naturel », « Démon + Talkie-walkie »… */
    juce::String describe (const Preset&) const;

    // --- actions (thread de l'interface) ---
    /** Applique une voix : l'effet (et le 2e) prennent ses réglages. enable = active aussi l'effet
        (raccourci clavier) ; sinon l'état activé / coupé ne change pas (comme un clic sur une carte). */
    bool apply (const juce::String& uid, bool enable = true);
    /** Choisit un effet « de base » (carte d'effet) : quitte la voix active et remet les réglages
        de base des effets qu'elle avait modifiés. Gère aussi le 2e effet. */
    void selectEffect (int index);
    /** Enregistre les réglages en cours comme nouvelle voix (qui devient active). Renvoie son uid. */
    juce::String saveNew (const juce::String& name);
    /** Ajoute une voix toute faite (comparaison) sans toucher à celle en cours. Renvoie son uid. */
    juce::String add (Preset, const juce::String& name);
    /** Écrase la voix active avec les réglages en cours. */
    void updateActive();
    /** Annule les changements faits sur la voix active. */
    void revertActive();
    void rename (const juce::String& uid, const juce::String& name);
    /** Icône (identifiant d'effet, vide = celle de l'effet de base), couleur (0 = celle de l'effet),
        image perso (PNG base64, vide = aucune). */
    void setAppearance (const juce::String& uid, const juce::String& iconId, juce::uint32 colour, const juce::String& imageData);
    /** Couleur et icône réellement affichées pour une voix. */
    juce::Colour colourOf (const Preset&) const;
    juce::String iconOf (const Preset&) const;
    /** Prépare une image choisie par l'utilisateur : carrée, 128 × 128, PNG base64. Vide si illisible. */
    static juce::String encodeImage (const juce::File&);
    static juce::Image decodeImage (const juce::String& base64);
    juce::String duplicate (const juce::String& uid);
    /** Supprime une voix (son raccourci aussi). Annulable avec undoRemove() tant qu'on n'a pas
        supprimé une autre voix. */
    void remove (const juce::String& uid);
    bool canUndoRemove() const noexcept { return lastRemoved.has_value(); }
    juce::String lastRemovedName() const { return lastRemoved ? lastRemoved->preset.name : juce::String(); }
    bool undoRemove();
    void forgetUndo() { lastRemoved.reset(); }

    /** À appeler après chaque réglage modifié à la main (curseur, 2e effet…). Renvoie true si le
        changement concerne la voix active (brouillon) : dans ce cas, ne PAS l'écrire dans les
        réglages de base de l'effet. */
    bool noteLiveEdit();

    /** Nom libre pour une nouvelle voix (« Démon », « Démon 2 »…). */
    juce::String uniqueName (const juce::String& wanted, const juce::String& exceptUid = {}) const;
    static juce::String cleanName (const juce::String&);

    // --- fichiers (partage) ---
    bool exportTo (const juce::String& uid, const juce::File& file) const;
    /** Importe une voix. Renvoie l'uid créé, ou vide avec un message d'erreur. */
    juce::String importFrom (const juce::File& file, juce::String& error);
    static constexpr const char* fileExtension = ".voixlab";

    /** Prévenu quand la liste ou la voix active change (pour l'interface). */
    std::function<void()> onChanged;

    /** Anciens réglages d'un effet refait (ex. Connexion qui lag v1.12) → nouveaux curseurs. */
    static void migrateParams (const juce::String& effectId, std::map<juce::String, float>& params);

    /** Donne à un moteur (celui en direct, ou une copie pour un essai) l'effet et les réglages d'une voix. */
    static bool configure (VoiceEngine&, const Preset&);
    /** Réglages actuels d'un effet, sous forme de voix sans nom. */
    Preset presetOf (int effectIndex) const;
    /** Met ces réglages en direct (comparaison de voix, « Appliquer A »). */
    void applyLoose (const Preset&);
    /** La voix en cours dans un texte (profils), et l'inverse. */
    juce::String toText() const;
    void fromText (const juce::String&);

    // --- pour les tests ---
    Preset capture (const juce::String& name) const;
    juce::var toVar (const Preset&, bool withUid) const;
    bool fromVar (const juce::var&, Preset& out) const;

private:
    Snapshot captureEffect (int index) const;
    void applySnapshot (int index, const Snapshot& s) { applySnapshot (voice, index, s); }
    static void applySnapshot (VoiceEngine&, int index, const Snapshot&);
    void restoreBase (int index);
    void restoreTouched();
    bool sameState (const Preset&) const;
    bool sameSnapshot (int index, const Snapshot&) const;
    void applyPresetValues (const Preset&);
    void save();
    void changed() { if (onChanged) onChanged(); }
    static juce::String newUid();

    VoiceEngine& voice;
    Settings& settings;
    HotkeyManager& hotkeys;

    std::vector<Preset> presets;
    juce::String active;
    std::vector<int> touched;          // effets dont les réglages en cours viennent d'une voix

    struct Removed { Preset preset; int index; Hotkey key; bool wasActive; };
    std::optional<Removed> lastRemoved;
};
