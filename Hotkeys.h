#pragma once

#include "JuceIncludes.h"
#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <vector>

/**
    Une combinaison de touches : jusqu'à 4 touches enfoncées en même temps
    (codes de touches virtuelles Windows) + les modificateurs Ctrl / Maj / Alt.
    Ex. « F1 », « Ctrl + F1 », « A + Z », « Num 1 + Num 2 ». Les boutons de souris du milieu et du
    côté (4 et 5) comptent comme des touches.
*/
struct Hotkey
{
    std::vector<int> keys;        // triées, sans doublon, sans modificateur
    bool ctrl = false, shift = false, alt = false;

    static constexpr int maxKeys = 4;

    bool isValid() const noexcept { return ! keys.empty(); }
    bool contains (int vk) const noexcept { return std::find (keys.begin(), keys.end(), vk) != keys.end(); }
    bool sameModifiers (const Hotkey& o) const noexcept { return ctrl == o.ctrl && shift == o.shift && alt == o.alt; }
    bool operator== (const Hotkey& o) const noexcept { return keys == o.keys && sameModifiers (o); }
    bool operator!= (const Hotkey& o) const noexcept { return ! operator== (o); }
    /** Toutes les touches de this sont dans o (et o en a plus) : this se déclenche « en route » vers o. */
    bool isStrictSubsetOf (const Hotkey& o) const;

    void addKey (int vk);
    static Hotkey single (int vk) { Hotkey h; h.keys.push_back (vk); return h; }

    juce::String toDisplayString() const;
    /** Les touches une par une (« Ctrl », « A »…), pour les dessiner comme des touches de clavier. */
    juce::StringArray displayParts() const;
    juce::String serialise() const;
    static Hotkey parse (const juce::String&);

    /** Nom lisible d'une touche (selon la disposition du clavier sous Windows). */
    static juce::String keyName (int vk);
    static bool isModifierKey (int vk);
    static bool isMouseButton (int vk) { return vk >= 0x04 && vk <= 0x06; }     // milieu, côté 1, côté 2
    /** Touche qui écrit ou qui sert à modifier un texte (lettres, chiffres, flèches, Entrée…). Faux pour F1 à F24, Pause, la souris… */
    static bool isTypingKey (int vk);

    /** Ce raccourci se déclenche-t-il quand la touche `pressed` vient de s'enfoncer ? Les autres
        touches tenues en même temps (Z pour avancer, Maj pour courir…) ne gênent pas.
        0 = non ; sinon une note : plus elle est haute, plus le raccourci est précis. */
    int matchScore (int pressed, const std::set<int>& down, bool ctrlDown, bool shiftDown, bool altDown) const;
};

/**
    Décide (sur le fil du hook clavier, sans attendre l'interface) si une touche doit être
    « avalée » : elle déclenche un raccourci et ne doit pas arriver dans l'appli au premier plan.
    Testable sans Windows.
*/
class KeyBlocker
{
public:
    /** Combinaisons à bloquer (copie des raccourcis, mise à jour par le fil de l'interface). */
    void setCombos (std::vector<Hotkey> combos);
    std::atomic<bool> enabled { false };
    /** true = ne rien bloquer (tu tapes dans VoixLab, ou tu es en train de définir un raccourci). */
    std::atomic<bool> paused { false };

    /** Renvoie true si l'évènement doit être avalé. */
    bool onKey (int vk, bool isDown, bool ctrl, bool shift, bool alt);

private:
public:
    std::function<bool (int vk)> isPhysicallyDown;

private:
    std::mutex lock;
    std::vector<Hotkey> combos;
    std::set<int> down, swallowed;
};

/**
    Raccourcis clavier GLOBAUX : ils fonctionnent même quand l'appli est en arrière-plan
    (jeu, Discord…). Sous Windows : hook clavier bas niveau (WH_KEYBOARD_LL).

    Chaque action (chaîne) a au plus un raccourci, mais plusieurs actions peuvent partager
    la même combinaison : elles se déclenchent alors ensemble.
      "fx.toggle", "monitor.toggle", "fx.select.robot", "sb.stopall", "sb.play.<fichier>"…

    Les actions qui commencent par "hold." sont « maintenues » : elles reçoivent
    "<action>:down" à l'appui et "<action>:up" au relâchement. Si le relâchement n'a pas été vu (mise en
    veille, écran de verrouillage…), elles reçoivent "<action>:lost" : à l'appli de choisir le plus sûr.
*/
class HotkeyManager
{
public:
    HotkeyManager();
    ~HotkeyManager();

    /** Option : les touches des raccourcis n'arrivent plus dans les autres applis (Discord, jeu…). */
    void setBlockKeys (bool shouldBlock) { blocker.enabled = shouldBlock; }
    bool getBlockKeys() const { return blocker.enabled.load(); }
    KeyBlocker& getBlocker() { return blocker; }

    static bool isSupported();

    void setBinding (const juce::String& action, const Hotkey& key);
    /** À appeler régulièrement par l'interface (état « pause » du bloqueur, touches maintenues perdues). */
    void updateBlockerState();
    /** Comme setBinding, mais retire d'abord cette combinaison des autres actions. */
    void replaceBinding (const juce::String& action, const Hotkey& key);
    Hotkey getBinding (const juce::String& action) const;
    void clearBinding (const juce::String& action);
    void clearAll() { bindings.clear(); ++version; publishCombos(); }

    /** Actions qui utilisent exactement cette combinaison. */
    juce::StringArray findActions (const Hotkey& key) const;
    /** Actions dont la combinaison utilise cette touche. */
    juce::StringArray findActionsUsingKey (int vk) const;
    /** Actions déclenchées par l'appui sur `pressed` : les raccourcis les plus précis qui sont complets
        (« Ctrl + F1 » passe avant « F1 »). */
    juce::StringArray findTriggered (int pressed, bool ctrl, bool shift, bool alt) const;
    const std::map<juce::String, Hotkey>& getAll() const { return bindings; }
    /** Augmente à chaque changement de raccourci (pour ne rafraîchir l'affichage que si besoin). */
    int getVersion() const { return version; }

    /** Texte lisible d'une action (fourni par l'appli). */
    std::function<juce::String (const juce::String& action)> describeAction;
    juce::String describe (const juce::String& action) const { return describeAction ? describeAction (action) : action; }

    /** Appelé (sur le thread de l'interface) quand un raccourci est déclenché. */
    std::function<void (const juce::String& action)> onAction;
    /** Si renvoie true, les raccourcis sont ignorés (ex. tu tapes dans la recherche de VoixLab), sauf les
        commandes de sécurité placées sur une touche qui n'écrit rien (F8, souris…). */
    std::function<bool()> shouldIgnore;
    /** Couper le micro, silence général, couper en maintenant, arrêter les sons. */
    static bool isSafetyAction (const juce::String& action);
    /** Appelé quand les raccourcis changent (pour rafraîchir l'affichage). */
    std::function<void()> onBindingsChanged;
    void notifyChanged() { if (onBindingsChanged) onBindingsChanged(); }

    /** Mode « appuie sur une ou plusieurs touches » : la combinaison est validée quand tu
        relâches une touche. Échap seul = annuler, Retour arrière seul = effacer. */
    void beginCapture (std::function<void (Hotkey key, bool cleared)> callback);
    void cancelCapture();
    bool isCapturing() const { return captureCallback != nullptr; }
    /** Combinaison en cours de saisie (pour l'aperçu). */
    Hotkey getCapturePreview() const { return capture; }

    /** Appelé par le hook (thread interface). mods = état de Ctrl/Maj/Alt au moment de l'appui. */
    void handleKeyEvent (int vk, bool isDown, bool ctrl, bool shift, bool alt);

    /** Pour vérifier qu'une touche est vraiment enfoncée (évite les touches « coincées »). */
    std::function<bool (int vk)> isKeyPhysicallyDown;

    /** Tests : déclenche les rappels immédiatement au lieu de passer par la file de messages. */
    bool synchronousCallbacks = false;

private:
    void fire (const juce::String& action);
    void publishCombos();
    void updateMousePolling();
    int version = 0;

    KeyBlocker blocker;
    struct HookThread;
    std::unique_ptr<HookThread> hookThread;

    std::map<juce::String, Hotkey> bindings;
    std::set<int> keysDown;
    struct Held { Hotkey key; juce::String action; int missing = 0; };
    std::vector<Held> heldActions;                              // actions maintenues en cours
    std::function<void (Hotkey, bool)> captureCallback;
    Hotkey capture;

    JUCE_DECLARE_NON_COPYABLE (HotkeyManager)
};
