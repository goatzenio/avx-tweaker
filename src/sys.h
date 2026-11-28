// AVX Tweaker - system backend: every action here really changes Windows.
// All functions that touch the system are blocking; call them from the worker (sys::Post).
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <mutex>

namespace sys
{
    // ---- environment / worker
    bool IsAdmin();
    void Init();                                   // backup file location, tweak table, worker thread
    void Post(std::function<void()> bg, std::function<void()> ui = nullptr); // bg on worker, ui on main thread
    void PumpUI();                                 // run finished ui callbacks (call once per frame)
    int  PendingJobs();

    // ---- process helpers
    int  Run(const std::wstring& cmdline, std::string* out = nullptr, unsigned timeoutMs = 600000);
    int  RunVisible(const std::wstring& file, const std::wstring& params, bool wait); // ShellExecute (for GUI uninstallers)
    int  PowerShell(const std::string& script, std::string* out = nullptr, unsigned timeoutMs = 600000);
    std::wstring W(const std::string& s);
    std::string  N(const std::wstring& s);

    // ---- persistent settings (backup.ini in %LOCALAPPDATA%\AVXTweaker)
    std::wstring Setting(const wchar_t* section, const wchar_t* key, const wchar_t* def = L"");
    void SetSetting(const wchar_t* section, const wchar_t* key, const std::wstring& v);

    // ---- tweak table
    // detect(): 1 = applied, 0 = not applied, 2 = already optimal / nothing to do, -2 = not available
    struct TweakImpl
    {
        std::string key;
        std::function<int()> detect;
        std::function<bool()> apply;
        std::function<bool()> revert;
        bool reboot = false;
    };
    const TweakImpl* FindTweak(const char* key);
    const std::vector<TweakImpl>& AllTweaks();

    // Win32PrioritySeparation (value-based card)
    DWORD GetWin32Priority();
    bool  SetWin32Priority(DWORD v);

    // ---- services (a "row" is a group of services toggled together)
    int  SvcRowDetect(const std::vector<std::wstring>& names); // 1 all disabled, 0 not, -2 none installed
    bool SvcRowApply(const std::vector<std::wstring>& names, bool disable);

    // ---- Defender real-time protection
    int  DefenderDetectOff();      // 1 = real-time protection off, 0 = on, -2 unknown
    bool DefenderSetOff(bool off);

    // ---- game profiles (Image File Execution Options CPU priority)
    int  IfeoDetect(const std::vector<std::wstring>& exes);
    bool IfeoApply(const std::vector<std::wstring>& exes, bool on);

    // ---- restore points
    struct RestoreInfo { int seq; std::string desc, date; };
    bool CreateRestorePoint(const std::string& desc, std::string* err);
    bool ListRestorePoints(std::vector<RestoreInfo>& out);

    // ---- cleanup / repairs
    unsigned long long CleanTemp();
    unsigned long long ClearShaderCache();
    bool RunFix(int idx, std::string* msg);       // 0 net stack, 1 WU, 2 icons, 3 store, 4 search, 5 shaders
    bool OptimizeNetwork();
    bool FlushDns();

    // ---- automations (multi-step); step is updated while running
    bool RunAutomation(int idx, std::atomic<int>* step, std::string* msg);

    // ---- apps
    struct AppxPkg { std::string name, fullName; std::wstring logoFile; };   // logoFile: resolved PNG on disk (may be empty)
    bool ListAppx(std::vector<AppxPkg>& out);
    bool RemoveAppx(const std::string& fullName);
    bool UninstallDesktop(const std::wstring& uninstallCmd, HKEY root, REGSAM wow, const std::wstring& keyPath);

    // ---- firmware / restart
    bool RestartToFirmware();
    bool RestartPc();

    // ---- live network test (Cloudflare speed endpoints + ICMP to 1.1.1.1)
    struct NetLive
    {
        std::atomic<int> phase{ 0 };      // 0 idle, 1 idle ping, 2 download, 3 upload, 4 done
        std::atomic<bool> failed{ false };
        std::atomic<float> idle{ 0 }, loadD{ 0 }, loadU{ 0 }, down{ 0 }, up{ 0 };
        std::mutex m;
        std::vector<float> samples[3];
    };
    void StartNetTest(NetLive* n);
}
