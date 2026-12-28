#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

#include "Hotkeys.h"
#include <thread>

namespace
{
HotkeyManager* activeManager = nullptr;

// Codes de touches virtuelles (valeurs Windows, utilisables sur toutes les plateformes)
namespace vk
{
    constexpr int mouseMiddle = 0x04, mouseSide1 = 0x05, mouseSide2 = 0x06;
    constexpr int back = 0x08, tab = 0x09, enter = 0x0D, shift = 0x10, control = 0x11, menu = 0x12, pause = 0x13,
                  capital = 0x14, escape = 0x1B, space = 0x20, prior = 0x21, next = 0x22, end = 0x23, home = 0x24,
                  left = 0x25, up = 0x26, right = 0x27, down = 0x28, snapshot = 0x2C, insert = 0x2D, del = 0x2E,
                  lwin = 0x5B, rwin = 0x5C, apps = 0x5D, numpad0 = 0x60, multiply = 0x6A, add = 0x6B,
                  subtract = 0x6D, decimal = 0x6E, divide = 0x6F, f1 = 0x70, f24 = 0x87, numlock = 0x90, scroll = 0x91,
                  lshift = 0xA0, rshift = 0xA1, lcontrol = 0xA2, rcontrol = 0xA3, lmenu = 0xA4, rmenu = 0xA5;
}

#if defined (_WIN32)
std::atomic<KeyBlocker*> hookBlocker { nullptr };

/*  Le hook tourne sur son propre fil (voir HookThread) : il ne fait que lire la touche,
    décider s'il faut l'avaler, et transmettre l'évènement au fil de l'interface.
    Il répond donc toujours en quelques microsecondes : Windows ne le désactive jamais,
    même si l'interface est occupée (chargement d'un gros son, etc.). */
LRESULT CALLBACK lowLevelKeyboardProc (int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HC_ACTION)
    {
        const auto* k = reinterpret_cast<const KBDLLHOOKSTRUCT*> (lParam);
        const bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        const bool isUp   = (wParam == WM_KEYUP   || wParam == WM_SYSKEYUP);

        // Pendant la réinstallation périodique, deux hooks coexistent un instant :
        // on ignore le doublon exact du même évènement.
        static thread_local DWORD lastTime = 0, lastVk = 0, lastFlags = 0; static thread_local WPARAM lastMsg = 0;
        const bool duplicate = k->time == lastTime && k->vkCode == lastVk && k->flags == lastFlags && wParam == lastMsg;
        lastTime = k->time; lastVk = k->vkCode; lastFlags = k->flags; lastMsg = wParam;

        if ((isDown || isUp) && ! duplicate)
        {
            auto pressed = [] (int key) { return (GetAsyncKeyState (key) & 0x8000) != 0; };
            const int code = (int) k->vkCode;
            const bool c = pressed (VK_CONTROL), sh = pressed (VK_SHIFT), a = pressed (VK_MENU);

            bool swallow = false;
            if (auto* b = hookBlocker.load())
                swallow = b->onKey (code, isDown, c, sh, a);

            juce::MessageManager::callAsync ([code, isDown, c, sh, a]
            {
                if (activeManager != nullptr)
                    activeManager->handleKeyEvent (code, isDown, c, sh, a);
            });

            if (swallow)
                return 1;                       // la touche n'arrive pas dans l'appli au premier plan
        }
    }
    return CallNextHookEx (nullptr, nCode, wParam, lParam);
}
#endif
} // namespace

//==============================================================================
bool Hotkey::isModifierKey (int k)
{
    switch (k)
    {
        case vk::shift: case vk::lshift: case vk::rshift:
        case vk::control: case vk::lcontrol: case vk::rcontrol:
        case vk::menu: case vk::lmenu: case vk::rmenu:
        case vk::lwin: case vk::rwin:
            return true;
        default: return false;
    }
}

void Hotkey::addKey (int k)
{
    if (contains (k) || (int) keys.size() >= maxKeys) return;
    keys.push_back (k);
    std::sort (keys.begin(), keys.end());
}

bool Hotkey::isStrictSubsetOf (const Hotkey& o) const
{
    if (! sameModifiers (o) || keys.size() >= o.keys.size() || keys.empty()) return false;
    for (int k : keys)
        if (! o.contains (k)) return false;
    return true;
}

int Hotkey::matchScore (int pressed, const std::set<int>& down, bool ctrlDown, bool shiftDown, bool altDown) const
{
    if (! contains (pressed)) return 0;
    if ((ctrl && ! ctrlDown) || (shift && ! shiftDown) || (alt && ! altDown)) return 0;

    // Ctrl ou Alt « en trop » : accepté pour les touches qui ne servent pas à écrire (jeu : accroupi avec Ctrl + F1).
    // Pour une lettre, non : Ctrl + C doit rester « copier » même si C lance un son.
    const bool mouseOrPad = isMouseButton (pressed) || (pressed >= vk::numpad0 && pressed <= vk::divide);
    const bool notTyping = mouseOrPad || (pressed >= vk::f1 && pressed <= vk::f24) || pressed == vk::pause
                        || pressed == vk::scroll || pressed == vk::snapshot || (pressed >= 0xA6 && pressed <= 0xB7);
    if ((ctrlDown && ! ctrl && ! notTyping) || (altDown && ! alt && ! mouseOrPad)) return 0;

    for (int k : keys)
        if (down.count (k) == 0) return 0;
    return (int) keys.size() * 8 + (ctrl ? 1 : 0) + (shift ? 1 : 0) + (alt ? 1 : 0);
}

bool Hotkey::isTypingKey (int k)
{
    return ! (isMouseButton (k) || (k >= vk::f1 && k <= vk::f24) || k == vk::pause || k == vk::scroll || k == vk::snapshot
              || (k >= 0xA6 && k <= 0xB7));              // (touches multimédia et navigateur)
}

juce::String Hotkey::keyName (int k)
{
    if (k >= vk::f1 && k <= vk::f24)                return "F" + juce::String (k - vk::f1 + 1);
    if (k >= vk::numpad0 && k <= vk::numpad0 + 9)   return "Num " + juce::String (k - vk::numpad0);

    switch (k)
    {
        case vk::mouseMiddle: return "Clic molette";
        case vk::mouseSide1:  return "Souris 4";
        case vk::mouseSide2:  return "Souris 5";
        case vk::space:    return juce::String::fromUTF8 ("Espace");
        case vk::enter:    return juce::String::fromUTF8 ("Entrée");
        case vk::tab:      return "Tab";
        case vk::back:     return juce::String::fromUTF8 ("Retour arr.");
        case vk::escape:   return juce::String::fromUTF8 ("Échap");
        case vk::insert:   return "Inser";
        case vk::del:      return "Suppr";
        case vk::home:     return juce::String::fromUTF8 ("Début");
        case vk::end:      return "Fin";
        case vk::prior:    return juce::String::fromUTF8 ("Page préc.");
        case vk::next:     return "Page suiv.";
        case vk::left:     return juce::String::fromUTF8 ("←");
        case vk::right:    return juce::String::fromUTF8 ("→");
        case vk::up:       return juce::String::fromUTF8 ("↑");
        case vk::down:     return juce::String::fromUTF8 ("↓");
        case vk::pause:    return "Pause";
        case vk::scroll:   return juce::String::fromUTF8 ("Arrêt défil.");
        case vk::snapshot: return juce::String::fromUTF8 ("Impr. écran");
        case vk::capital:  return "Verr. Maj";
        case vk::numlock:  return "Verr. Num";
        case vk::apps:     return "Menu";
        case vk::multiply: return "Num *";
        case vk::add:      return "Num +";
        case vk::subtract: return "Num -";
        case vk::divide:   return "Num /";
        case vk::decimal:  return "Num .";
        default: break;
    }

   #if defined (_WIN32)
    // Nom selon la disposition du clavier (AZERTY : la touche « 1 » s'appelle « & »…)
    UINT scan = MapVirtualKeyW ((UINT) k, MAPVK_VK_TO_VSC);
    wchar_t buf[64] = {};
    if (scan != 0 && GetKeyNameTextW ((LONG) (scan << 16), buf, 64) > 0)
        return juce::String (buf).toUpperCase();
   #endif

    if ((k >= '0' && k <= '9') || (k >= 'A' && k <= 'Z'))
        return juce::String::charToString ((juce::juce_wchar) k);
    return juce::String::fromUTF8 ("Touche ") + juce::String (k);
}

juce::String Hotkey::toDisplayString() const
{
    if (! isValid())
        return juce::String::fromUTF8 ("Aucun");

    return displayParts().joinIntoString (" + ");
}

juce::StringArray Hotkey::displayParts() const
{
    juce::StringArray parts;
    if (! isValid()) return parts;
    if (ctrl)  parts.add ("Ctrl");
    if (shift) parts.add ("Maj");
    if (alt)   parts.add ("Alt");
    for (int k : keys) parts.add (keyName (k));
    return parts;
}

juce::String Hotkey::serialise() const
{
    if (! isValid()) return {};
    juce::StringArray ks;
    for (int k : keys) ks.add (juce::String (k));
    return ks.joinIntoString (",") + ":" + (ctrl ? "1" : "0") + (shift ? "1" : "0") + (alt ? "1" : "0");
}

Hotkey Hotkey::parse (const juce::String& s)
{
    Hotkey h;
    if (! s.containsChar (':')) return h;
    juce::StringArray ks;
    ks.addTokens (s.upToFirstOccurrenceOf (":", false, false), ",", "");
    for (auto& k : ks)
        if (k.getIntValue() > 0) h.addKey (k.getIntValue());
    const auto mods = s.fromFirstOccurrenceOf (":", false, false);
    h.ctrl  = mods[0] == '1';
    h.shift = mods[1] == '1';
    h.alt   = mods[2] == '1';
    return h;
}

//==============================================================================
#if defined (_WIN32)
/** Fil dédié au hook clavier, avec sa propre boucle de messages. */
struct HotkeyManager::HookThread
{
    HookThread()
    {
        thread = std::thread ([this]
        {
            MSG msg;
            PeekMessageW (&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);   // crée la file de messages du fil
            threadId = GetCurrentThreadId();
            if (quitRequested.load())          // arrêt demandé avant même d'avoir démarré
            {
                started = true;
                return;
            }
            SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

            HHOOK hook = SetWindowsHookExW (WH_KEYBOARD_LL, lowLevelKeyboardProc, GetModuleHandleW (nullptr), 0);
            // Ceinture et bretelles : réinstalle le hook toutes les 60 s (au cas où Windows l'aurait retiré)
            const UINT_PTR timer = SetTimer (nullptr, 0, 60000, nullptr);
            UINT_PTR mouseTimer = 0;
            started = true;

            while (GetMessageW (&msg, nullptr, 0, 0) > 0)
            {
                if (msg.message == kMouseMessage || (msg.message == WM_TIMER && mouseTimer != 0 && msg.wParam == mouseTimer))
                {
                    const bool wanted = pollMouse.load();
                    if (wanted && mouseTimer == 0)
                    {
                        for (auto& b : mouseButtons) b.down = (GetAsyncKeyState (b.vk) & 0x8000) != 0;   // déjà enfoncé : ne compte pas
                        mouseTimer = SetTimer (nullptr, 0, 10, nullptr);
                    }
                    else if (! wanted && mouseTimer != 0) { KillTimer (nullptr, mouseTimer); mouseTimer = 0; }
                    if (wanted) checkMouse();
                    continue;
                }
                if (msg.message == WM_TIMER)
                {
                    if (HHOOK fresh = SetWindowsHookExW (WH_KEYBOARD_LL, lowLevelKeyboardProc, GetModuleHandleW (nullptr), 0))
                    {
                        if (hook != nullptr) UnhookWindowsHookEx (hook);
                        hook = fresh;
                    }
                    continue;
                }
                TranslateMessage (&msg);
                DispatchMessageW (&msg);
            }

            KillTimer (nullptr, timer);
            if (mouseTimer != 0) KillTimer (nullptr, mouseTimer);
            if (hook != nullptr) UnhookWindowsHookEx (hook);
        });

        for (int i = 0; i < 2000 && ! started.load(); ++i)
            Sleep (1);
    }

    ~HookThread()
    {
        // Ordre important : on signale l'arrêt AVANT de lire threadId. Si le fil n'a pas encore
        // de file de messages, il verra quitRequested et s'arrêtera tout seul (pas de blocage à la fermeture).
        quitRequested = true;
        if (const DWORD id = threadId.load())
            for (int i = 0; i < 100 && ! PostThreadMessageW (id, WM_QUIT, 0, 0); ++i)
                Sleep (1);
        if (thread.joinable())
            thread.join();
    }

    /** Boutons de souris (milieu, côté) : on regarde leur état 100 fois par seconde, seulement si un
        raccourci en utilise un. Un hook souris verrait passer CHAQUE mouvement : mauvais pour les jeux. */
    void setMousePolling (bool wanted)
    {
        if (pollMouse.exchange (wanted) != wanted)
            if (const DWORD id = threadId.load())
                PostThreadMessageW (id, kMouseMessage, 0, 0);
    }

    void checkMouse()
    {
        for (auto& b : mouseButtons)
        {
            const bool down = (GetAsyncKeyState (b.vk) & 0x8000) != 0;
            if (down == b.down) continue;
            b.down = down;
            auto pressed = [] (int key) { return (GetAsyncKeyState (key) & 0x8000) != 0; };
            const int code = b.vk;
            const bool c = pressed (VK_CONTROL), sh = pressed (VK_SHIFT), a = pressed (VK_MENU);
            juce::MessageManager::callAsync ([code, down, c, sh, a]
            {
                if (activeManager != nullptr)
                    activeManager->handleKeyEvent (code, down, c, sh, a);
            });
        }
    }

    static constexpr UINT kMouseMessage = WM_APP + 1;
    struct Button { int vk; bool down = false; };
    Button mouseButtons[3] { { VK_MBUTTON }, { VK_XBUTTON1 }, { VK_XBUTTON2 } };
    std::atomic<bool> pollMouse { false };

    std::thread thread;
    std::atomic<DWORD> threadId { 0 };
    std::atomic<bool> started { false }, quitRequested { false };
};
#else
struct HotkeyManager::HookThread {};
#endif

HotkeyManager::HotkeyManager()
{
    activeManager = this;
   #if defined (_WIN32)
    blocker.isPhysicallyDown = [] (int k) { return (GetAsyncKeyState (k) & 0x8000) != 0; };
    hookBlocker = &blocker;
    hookThread = std::make_unique<HookThread>();
    isKeyPhysicallyDown = [] (int k) { return (GetAsyncKeyState (k) & 0x8000) != 0; };
   #endif
}

HotkeyManager::~HotkeyManager()
{
    hookThread.reset();          // arrête le fil et retire le hook
   #if defined (_WIN32)
    hookBlocker = nullptr;
   #endif
    activeManager = nullptr;
}

//==============================================================================
void KeyBlocker::setCombos (std::vector<Hotkey> c)
{
    std::lock_guard<std::mutex> g (lock);
    combos = std::move (c);
}

bool KeyBlocker::onKey (int vk, bool isDown, bool ctrl, bool shift, bool alt)
{
    std::lock_guard<std::mutex> g (lock);
    if (! isDown)
    {
        down.erase (vk);
        return swallowed.erase (vk) > 0;     // on avale aussi le relâchement d'une touche avalée
    }

    // Oublie les touches « coincées » (relâchement manqué)
    if (isPhysicallyDown != nullptr)
        for (auto it = down.begin(); it != down.end();)
            it = (*it != vk && ! isPhysicallyDown (*it)) ? down.erase (it) : std::next (it);

    const bool repeat = ! down.insert (vk).second;
    if (swallowed.count (vk) > 0) return true;                 // répétition d'une touche avalée
    if (repeat || Hotkey::isModifierKey (vk) || ! enabled.load() || paused.load()) return false;

    for (auto& c : combos)
        if (c.matchScore (vk, down, ctrl, shift, alt) > 0)
        {
            swallowed.insert (vk);
            return true;
        }
    return false;
}

void HotkeyManager::publishCombos()
{
    std::vector<Hotkey> combos;
    for (auto& [action, key] : bindings)
        if (key.isValid())
            combos.push_back (key);
    blocker.setCombos (std::move (combos));
    updateMousePolling();
}

void HotkeyManager::updateBlockerState()
{
    blocker.paused = isCapturing() || (shouldIgnore != nullptr && shouldIgnore());

    // Touche maintenue dont le relâchement a été manqué : absente du clavier depuis ~0,3 s
    if (isKeyPhysicallyDown == nullptr) return;
    for (size_t i = 0; i < heldActions.size();)
    {
        auto& h = heldActions[i];
        const bool gone = std::any_of (h.key.keys.begin(), h.key.keys.end(), [this] (int k) { return ! isKeyPhysicallyDown (k); });
        h.missing = gone ? h.missing + 1 : 0;
        if (h.missing < 10) { ++i; continue; }
        for (int k : h.key.keys)
            if (! isKeyPhysicallyDown (k)) keysDown.erase (k);
        const auto action = h.action;
        heldActions.erase (heldActions.begin() + (std::ptrdiff_t) i);
        fire (action + ":lost");
    }
}

bool HotkeyManager::isSafetyAction (const juce::String& a)
{
    return a == "sb.stopall" || a == "mic.toggleMute" || a == "output.toggleMute" || a == "hold.micMute";
}

bool HotkeyManager::isSupported()
{
   #if defined (_WIN32)
    return true;
   #else
    return false;
   #endif
}

void HotkeyManager::setBinding (const juce::String& action, const Hotkey& key)
{
    if (! key.isValid()) { clearBinding (action); return; }
    bindings[action] = key;
    ++version;
    publishCombos();
    notifyChanged();
}

void HotkeyManager::replaceBinding (const juce::String& action, const Hotkey& key)
{
    for (auto it = bindings.begin(); it != bindings.end();)
        it = (it->second == key && it->first != action) ? bindings.erase (it) : std::next (it);
    ++version;
    setBinding (action, key);
}

Hotkey HotkeyManager::getBinding (const juce::String& action) const
{
    auto it = bindings.find (action);
    return it != bindings.end() ? it->second : Hotkey();
}

void HotkeyManager::clearBinding (const juce::String& action)
{
    if (bindings.erase (action) > 0)
    {
        ++version;
        publishCombos();
        notifyChanged();
    }
}

juce::StringArray HotkeyManager::findActions (const Hotkey& key) const
{
    juce::StringArray out;
    for (auto& [action, k] : bindings)
        if (k == key)
            out.add (action);
    return out;
}

juce::StringArray HotkeyManager::findTriggered (int pressed, bool ctrl, bool shift, bool alt) const
{
    juce::StringArray out;
    int best = 0;
    for (auto& [action, k] : bindings)
    {
        const int score = k.matchScore (pressed, keysDown, ctrl, shift, alt);
        if (score == 0 || score < best) continue;
        if (score > best) { best = score; out.clear(); }
        out.add (action);
    }
    return out;
}

juce::StringArray HotkeyManager::findActionsUsingKey (int k) const
{
    juce::StringArray out;
    for (auto& [action, h] : bindings)
        if (h.contains (k))
            out.add (action);
    return out;
}

void HotkeyManager::beginCapture (std::function<void (Hotkey, bool)> callback)
{
    capture = {};
    captureCallback = std::move (callback);
    updateMousePolling();
}

void HotkeyManager::cancelCapture()
{
    capture = {};
    captureCallback = nullptr;
    updateMousePolling();
}

void HotkeyManager::fire (const juce::String& action)
{
    if (onAction == nullptr) return;
    auto fn = onAction;
    if (synchronousCallbacks) { fn (action); return; }
    juce::MessageManager::callAsync ([fn, action] { fn (action); });
}

void HotkeyManager::handleKeyEvent (int k, bool isDown, bool ctrl, bool shift, bool alt)
{
    //------------------------------------------------------------------ relâchement
    if (! isDown)
    {
        keysDown.erase (k);

        for (auto it = heldActions.begin(); it != heldActions.end();)
        {
            if (it->key.contains (k)) { fire (it->action + ":up"); it = heldActions.erase (it); }
            else ++it;
        }

        // Fin de saisie : dès qu'une des touches de la combinaison est relâchée
        if (captureCallback != nullptr && capture.contains (k))
        {
            auto cb = std::move (captureCallback);
            captureCallback = nullptr;
            const auto result = capture;
            capture = {};
            if (synchronousCallbacks) cb (result, false);
            else juce::MessageManager::callAsync ([cb, result] { cb (result, false); });
            updateMousePolling();
        }
        return;
    }

    //------------------------------------------------------------------ appui
    // Retire les touches « coincées » (relâchement manqué, ex. verrouillage de session)
    if (isKeyPhysicallyDown != nullptr)
        for (auto it = keysDown.begin(); it != keysDown.end();)
            it = (*it != k && ! isKeyPhysicallyDown (*it)) ? keysDown.erase (it) : std::next (it);

    if (! keysDown.insert (k).second)
        return;                                  // répétition automatique
    if (Hotkey::isModifierKey (k))
        return;

    // Saisie d'un nouveau raccourci
    if (captureCallback != nullptr)
    {
        const bool noMods = ! ctrl && ! shift && ! alt;
        if (capture.keys.empty() && noMods && (k == vk::escape || k == vk::back))
        {
            auto cb = std::move (captureCallback);
            captureCallback = nullptr;
            capture = {};
            if (k == vk::back)
            {
                if (synchronousCallbacks) cb (Hotkey(), true);
                else juce::MessageManager::callAsync ([cb] { cb (Hotkey(), true); });
            }
            updateMousePolling();
            return;                              // Échap : annulé (aucun rappel)
        }
        capture.addKey (k);
        capture.ctrl  = capture.ctrl  || ctrl;
        capture.shift = capture.shift || shift;
        capture.alt   = capture.alt   || alt;
        return;
    }

    const bool typing = shouldIgnore != nullptr && shouldIgnore();
    if (typing && Hotkey::isTypingKey (k))
        return;

    // Le raccourci le plus précis parmi ceux qui sont complets (les autres touches tenues ne gênent pas)
    for (auto& action : findTriggered (k, ctrl, shift, alt))
    {
        if (typing && ! isSafetyAction (action)) continue;
        if (action.startsWith ("hold."))
        {
            heldActions.push_back ({ getBinding (action), action, 0 });
            fire (action + ":down");
        }
        else
            fire (action);
    }
}

void HotkeyManager::updateMousePolling()
{
   #if defined (_WIN32)
    bool wanted = captureCallback != nullptr;
    for (auto& [action, key] : bindings)
        for (int k : key.keys)
            wanted = wanted || Hotkey::isMouseButton (k);
    if (hookThread != nullptr) hookThread->setMousePolling (wanted);
   #endif
}
