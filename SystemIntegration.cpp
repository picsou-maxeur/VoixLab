#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shlobj.h>
 #include <tlhelp32.h>
 #include <objbase.h>
#endif

#include "SystemIntegration.h"

namespace sysint
{
#if defined (_WIN32)
namespace
{
juce::File shortcutFile()
{
    wchar_t path[MAX_PATH] = {};
    if (SUCCEEDED (SHGetFolderPathW (nullptr, CSIDL_STARTUP, nullptr, SHGFP_TYPE_CURRENT, path)))
        return juce::File (juce::String (path)).getChildFile ("VoixLab.lnk");
    return {};
}

bool writeShortcut (const juce::File& link)
{
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto folder = exe.getParentDirectory().getFullPathName();
    bool ok = false;
    const HRESULT com = CoInitialize (nullptr);
    IShellLinkW* shell = nullptr;
    if (SUCCEEDED (CoCreateInstance (CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**> (&shell))))
    {
        shell->SetPath (exe.getFullPathName().toWideCharPointer());
        shell->SetArguments (juce::String (kTrayArgument).toWideCharPointer());
        shell->SetWorkingDirectory (folder.toWideCharPointer());
        shell->SetDescription (L"VoixLab");
        IPersistFile* file = nullptr;
        if (SUCCEEDED (shell->QueryInterface (IID_IPersistFile, reinterpret_cast<void**> (&file))))
        {
            ok = SUCCEEDED (file->Save (link.getFullPathName().toWideCharPointer(), TRUE));
            file->Release();
        }
        shell->Release();
    }
    if (SUCCEEDED (com)) CoUninitialize();
    return ok;
}
} // namespace

bool canStartWithWindows() { return shortcutFile() != juce::File(); }
bool startsWithWindows()   { return shortcutFile().existsAsFile(); }

bool setStartsWithWindows (bool shouldStart)
{
    const auto link = shortcutFile();
    if (link == juce::File()) return false;
    if (! shouldStart) return ! link.existsAsFile() || link.deleteFile();
    return link.getParentDirectory().createDirectory().wasOk() && writeShortcut (link);
}

void refreshStartupShortcut()
{
    if (startsWithWindows()) writeShortcut (shortcutFile());
}

namespace
{
juce::String programOf (DWORD pid)
{
    juce::String name;
    if (HANDLE p = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid))
    {
        wchar_t path[1024] = {};
        DWORD n = (DWORD) std::size (path);
        if (QueryFullProcessImageNameW (p, 0, path, &n)) name = juce::String (path).fromLastOccurrenceOf ("\\", false, false);
        CloseHandle (p);
    }
    if (name.isEmpty())                                   // jeu protégé : son nom dans la liste des programmes suffit
    {
        const HANDLE list = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
        if (list != INVALID_HANDLE_VALUE)
        {
            PROCESSENTRY32W e {};
            e.dwSize = sizeof (e);
            for (BOOL ok = Process32FirstW (list, &e); ok; ok = Process32NextW (list, &e))
                if (e.th32ProcessID == pid) { name = juce::String (e.szExeFile); break; }
            CloseHandle (list);
        }
    }
    return name.toLowerCase();
}

/** Programme d'une fenêtre. Les applis du Microsoft Store sont dans un cadre commun : on regarde qui est dedans. */
juce::String programOf (HWND w)
{
    DWORD pid = 0;
    GetWindowThreadProcessId (w, &pid);
    if (pid == 0) return {};
    if (pid == GetCurrentProcessId()) return kOurselves;
    const auto name = programOf (pid);
    if (name != "applicationframehost.exe") return name;
    struct Inside { DWORD frame, pid; } in { pid, 0 };
    EnumChildWindows (w, [] (HWND c, LPARAM p) -> BOOL
    {
        auto& i = *reinterpret_cast<Inside*> (p);
        DWORD id = 0;
        GetWindowThreadProcessId (c, &id);
        if (id != 0 && id != i.frame) { i.pid = id; return FALSE; }
        return TRUE;
    }, reinterpret_cast<LPARAM> (&in));
    return in.pid != 0 ? programOf (in.pid) : juce::String();
}
}

juce::String frontApp()
{
    const HWND w = GetForegroundWindow();
    return w != nullptr ? programOf (w) : juce::String();
}

void neverActivate (void* nativeWindow)
{
    if (const auto w = static_cast<HWND> (nativeWindow)) SetWindowLongPtrW (w, GWL_EXSTYLE, GetWindowLongPtrW (w, GWL_EXSTYLE) | WS_EX_NOACTIVATE);
}

juce::StringArray openApps()
{
    juce::StringArray out;
    EnumWindows ([] (HWND w, LPARAM p) -> BOOL
    {
        if (! IsWindowVisible (w) || GetWindow (w, GW_OWNER) != nullptr || GetWindowTextLengthW (w) == 0) return TRUE;
        if ((GetWindowLongW (w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0) return TRUE;
        const auto name = programOf (w);
        if (name.isNotEmpty() && name != kOurselves) reinterpret_cast<juce::StringArray*> (p)->addIfNotAlreadyThere (name);
        return TRUE;
    }, reinterpret_cast<LPARAM> (&out));
    for (auto* system : { "explorer.exe", "textinputhost.exe", "applicationframehost.exe", "searchhost.exe", "shellexperiencehost.exe", "startmenuexperiencehost.exe", "lockapp.exe" }) out.removeString (system);
    out.sort (true);
    return out;
}

#else
bool canStartWithWindows()          { return false; }
bool startsWithWindows()            { return false; }
bool setStartsWithWindows (bool)    { return false; }
void refreshStartupShortcut()       {}
juce::String frontApp()             { return {}; }
juce::StringArray openApps()        { return {}; }
void neverActivate (void*)          {}
#endif
} // namespace sysint
