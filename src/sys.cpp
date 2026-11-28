// AVX Tweaker - system backend (real changes; every change backs up the original value first)
#include "sys.h"
#include <shellapi.h>
#include <shlobj.h>
#include <setupapi.h>
#include <winhttp.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <thread>
#include <deque>
#include <condition_variable>
#include <algorithm>
#include <chrono>
#include <cwctype>
#include <cstdio>
#include <cstring>

namespace sys
{
// ============================================================================
// strings / environment
// ============================================================================
std::wstring W(const std::string& s)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
std::string N(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring Env(const wchar_t* s)
{
    wchar_t buf[MAX_PATH * 2];
    ExpandEnvironmentStringsW(s, buf, MAX_PATH * 2);
    return buf;
}
static std::wstring Lower(std::wstring s) { for (auto& c : s) c = (wchar_t)towlower(c); return s; }
static bool ContainsI(const std::string& hay, const char* needle)
{
    std::string h = hay, n = needle;
    std::transform(h.begin(), h.end(), h.begin(), ::tolower);
    std::transform(n.begin(), n.end(), n.begin(), ::tolower);
    return h.find(n) != std::string::npos;
}

bool IsAdmin()
{
    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID grp = nullptr;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &grp))
    {
        CheckTokenMembership(nullptr, grp, &admin);
        FreeSid(grp);
    }
    return admin != FALSE;
}

// ============================================================================
// settings / backup file
// ============================================================================
static std::wstring g_ini;
std::wstring Setting(const wchar_t* section, const wchar_t* key, const wchar_t* def)
{
    std::vector<wchar_t> buf(8192);
    GetPrivateProfileStringW(section, key, def, buf.data(), (DWORD)buf.size(), g_ini.c_str());
    return buf.data();
}
void SetSetting(const wchar_t* section, const wchar_t* key, const std::wstring& v)
{
    WritePrivateProfileStringW(section, key, v.c_str(), g_ini.c_str());
}
static bool HasSetting(const wchar_t* section, const wchar_t* key)
{
    wchar_t b[8];
    GetPrivateProfileStringW(section, key, L"\x01", b, 8, g_ini.c_str());
    return !(b[0] == 1 && b[1] == 0);
}
static void DelSetting(const wchar_t* section, const wchar_t* key) { WritePrivateProfileStringW(section, key, nullptr, g_ini.c_str()); }

// ============================================================================
// worker
// ============================================================================
static std::mutex g_jm, g_um;
static std::condition_variable g_cv;
static std::deque<std::pair<std::function<void()>, std::function<void()>>> g_jobs;
static std::vector<std::function<void()>> g_ui;
static std::atomic<int> g_pending{ 0 };

void Post(std::function<void()> bg, std::function<void()> ui)
{
    g_pending++;
    { std::lock_guard<std::mutex> l(g_jm); g_jobs.emplace_back(std::move(bg), std::move(ui)); }
    g_cv.notify_one();
}
void PumpUI()
{
    std::vector<std::function<void()>> tmp;
    { std::lock_guard<std::mutex> l(g_um); tmp.swap(g_ui); }
    for (auto& f : tmp) f();
}
int PendingJobs() { return g_pending; }

static void WorkerLoop()
{
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;)
    {
        std::pair<std::function<void()>, std::function<void()>> j;
        {
            std::unique_lock<std::mutex> l(g_jm);
            g_cv.wait(l, [] { return !g_jobs.empty(); });
            j = std::move(g_jobs.front());
            g_jobs.pop_front();
        }
        if (j.first) j.first();
        if (j.second) { std::lock_guard<std::mutex> l(g_um); g_ui.push_back(std::move(j.second)); }
        g_pending--;
    }
}

// ============================================================================
// processes
// ============================================================================
int Run(const std::wstring& cmdline, std::string* out, unsigned timeoutMs)
{
    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE rd = nullptr, wr = nullptr;
    if (out && !CreatePipe(&rd, &wr, &sa, 0)) return -1;
    if (rd) SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW | (out ? STARTF_USESTDHANDLES : 0);
    si.wShowWindow = SW_HIDE;
    if (out) { si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = nullptr; }
    PROCESS_INFORMATION pi = {};
    std::wstring c = cmdline;
    BOOL ok = CreateProcessW(nullptr, &c[0], nullptr, nullptr, out ? TRUE : FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (wr) CloseHandle(wr);
    if (!ok) { if (rd) CloseHandle(rd); return -1; }
    if (out)
    {
        char buf[4096]; DWORD n = 0;
        while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n) out->append(buf, n);
        CloseHandle(rd);
    }
    WaitForSingleObject(pi.hProcess, timeoutMs);
    DWORD code = (DWORD)-1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return (int)code;
}

int RunVisible(const std::wstring& file, const std::wstring& params, bool wait)
{
    SHELLEXECUTEINFOW se = { sizeof(se) };
    se.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    se.lpVerb = L"open";
    se.lpFile = file.c_str();
    se.lpParameters = params.empty() ? nullptr : params.c_str();
    se.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&se)) return -1;
    DWORD code = 0;
    if (se.hProcess)
    {
        if (wait) { WaitForSingleObject(se.hProcess, INFINITE); GetExitCodeProcess(se.hProcess, &code); }
        CloseHandle(se.hProcess);
    }
    return (int)code;
}

static std::string Base64(const unsigned char* d, size_t n)
{
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    for (size_t i = 0; i < n; i += 3)
    {
        unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += t[(v >> 18) & 63]; o += t[(v >> 12) & 63];
        o += i + 1 < n ? t[(v >> 6) & 63] : '=';
        o += i + 2 < n ? t[v & 63] : '=';
    }
    return o;
}

int PowerShell(const std::string& script, std::string* out, unsigned timeoutMs)
{
    std::wstring s = W("[Console]::OutputEncoding=[Text.Encoding]::UTF8;$ProgressPreference='SilentlyContinue';" + script);
    std::string b64 = Base64((const unsigned char*)s.data(), s.size() * sizeof(wchar_t));
    return Run(L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -EncodedCommand " + W(b64), out, timeoutMs);
}

// ============================================================================
// registry operations with backup
// ============================================================================
struct RegOp
{
    HKEY root; std::wstring path, name;
    bool isStr = false; DWORD dv = 0; std::wstring sv;
    bool hasDef = false; DWORD ddv = 0; std::wstring dsv; // fallback when no backup exists (otherwise delete)
};
static RegOp DW(HKEY r, const std::wstring& p, const wchar_t* n, DWORD v) { RegOp o; o.root = r; o.path = p; o.name = n; o.dv = v; return o; }
static RegOp DWD(HKEY r, const std::wstring& p, const wchar_t* n, DWORD v, DWORD def) { RegOp o = DW(r, p, n, v); o.hasDef = true; o.ddv = def; return o; }
static RegOp SZ(HKEY r, const std::wstring& p, const wchar_t* n, const wchar_t* v) { RegOp o; o.root = r; o.path = p; o.name = n; o.isStr = true; o.sv = v; return o; }
static RegOp SZD(HKEY r, const std::wstring& p, const wchar_t* n, const wchar_t* v, const wchar_t* def) { RegOp o = SZ(r, p, n, v); o.hasDef = true; o.dsv = def; return o; }

static std::wstring OpKey(const RegOp& o) { return std::wstring(o.root == HKEY_LOCAL_MACHINE ? L"HKLM\\" : L"HKCU\\") + o.path + L"|" + o.name; }

// reads value; returns false if absent
static bool ReadReg(HKEY root, const std::wstring& path, const std::wstring& name, DWORD& type, DWORD& d, std::wstring& s)
{
    BYTE buf[2048]; DWORD sz = sizeof(buf);
    if (RegGetValueW(root, path.c_str(), name.c_str(), RRF_RT_REG_DWORD | RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, &type, buf, &sz) != ERROR_SUCCESS) return false;
    if (type == REG_DWORD) d = *(DWORD*)buf; else s = (wchar_t*)buf;
    return true;
}
static bool GetDword(HKEY root, const std::wstring& path, const wchar_t* name, DWORD& v)
{
    DWORD t, d = 0; std::wstring s;
    if (!ReadReg(root, path, name, t, d, s) || t != REG_DWORD) return false;
    v = d; return true;
}
static bool SetDword(HKEY root, const std::wstring& path, const wchar_t* name, DWORD v)
{
    return RegSetKeyValueW(root, path.c_str(), name, REG_DWORD, &v, sizeof(v)) == ERROR_SUCCESS;
}
static bool SetStr(HKEY root, const std::wstring& path, const wchar_t* name, const std::wstring& v)
{
    return RegSetKeyValueW(root, path.c_str(), name, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}
static bool DelValue(HKEY root, const std::wstring& path, const std::wstring& name)
{
    LSTATUS r = RegDeleteKeyValueW(root, path.c_str(), name.c_str());
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND || r == ERROR_PATH_NOT_FOUND;
}

static bool OpMatches(const RegOp& o)
{
    DWORD t, d = 0; std::wstring s;
    if (!ReadReg(o.root, o.path, o.name, t, d, s)) return false;
    return o.isStr ? (t != REG_DWORD && s == o.sv) : (t == REG_DWORD && d == o.dv);
}
static bool OpApply(const RegOp& o)
{
    std::wstring k = OpKey(o);
    if (!HasSetting(L"reg", k.c_str()))
    {
        DWORD t, d = 0; std::wstring s;
        if (!ReadReg(o.root, o.path, o.name, t, d, s)) SetSetting(L"reg", k.c_str(), L"-");
        else if (t == REG_DWORD) SetSetting(L"reg", k.c_str(), L"D:" + std::to_wstring(d));
        else SetSetting(L"reg", k.c_str(), L"S:" + s);
    }
    return o.isStr ? SetStr(o.root, o.path, o.name.c_str(), o.sv) : SetDword(o.root, o.path, o.name.c_str(), o.dv);
}
static bool OpRevert(const RegOp& o)
{
    std::wstring k = OpKey(o);
    bool ok;
    if (HasSetting(L"reg", k.c_str()))
    {
        std::wstring b = Setting(L"reg", k.c_str());
        if (b == L"-") ok = DelValue(o.root, o.path, o.name);
        else if (b.rfind(L"D:", 0) == 0) ok = SetDword(o.root, o.path, o.name.c_str(), (DWORD)wcstoul(b.c_str() + 2, nullptr, 10));
        else ok = SetStr(o.root, o.path, o.name.c_str(), b.substr(2));
        if (ok) DelSetting(L"reg", k.c_str());
    }
    else if (o.hasDef) ok = o.isStr ? SetStr(o.root, o.path, o.name.c_str(), o.dsv) : SetDword(o.root, o.path, o.name.c_str(), o.ddv);
    else ok = DelValue(o.root, o.path, o.name);
    return ok;
}

// ============================================================================
// services
// ============================================================================
static int SvcStart(const std::wstring& name)
{
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return -1;
    SC_HANDLE s = OpenServiceW(scm, name.c_str(), SERVICE_QUERY_CONFIG);
    int r = -1;
    if (s)
    {
        DWORD need = 0;
        QueryServiceConfigW(s, nullptr, 0, &need);
        std::vector<BYTE> buf(need + 16);
        auto* c = (QUERY_SERVICE_CONFIGW*)buf.data();
        if (QueryServiceConfigW(s, c, (DWORD)buf.size(), &need)) r = (int)c->dwStartType;
        CloseServiceHandle(s);
    }
    else
    {
        DWORD v; // per-user service templates may refuse access - fall back to registry
        if (GetDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\" + name, L"Start", v)) r = (int)v;
    }
    CloseServiceHandle(scm);
    return r;
}
static bool SvcSet(const std::wstring& name, DWORD start)
{
    bool ok = false;
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (scm)
    {
        SC_HANDLE s = OpenServiceW(scm, name.c_str(), SERVICE_CHANGE_CONFIG | SERVICE_STOP | SERVICE_QUERY_STATUS);
        if (s)
        {
            ok = ChangeServiceConfigW(s, SERVICE_NO_CHANGE, start, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) != FALSE;
            if (ok && start == SERVICE_DISABLED) { SERVICE_STATUS ss; ControlService(s, SERVICE_CONTROL_STOP, &ss); }
            CloseServiceHandle(s);
        }
        CloseServiceHandle(scm);
    }
    if (!ok) ok = SetDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\" + name, L"Start", start);
    return ok;
}
int SvcRowDetect(const std::vector<std::wstring>& names)
{
    int exist = 0, dis = 0;
    for (auto& n : names) { int s = SvcStart(n); if (s < 0) continue; exist++; if (s == SERVICE_DISABLED) dis++; }
    if (!exist) return -2;
    return dis == exist ? 1 : 0;
}
bool SvcRowApply(const std::vector<std::wstring>& names, bool disable)
{
    bool ok = true;
    for (auto& n : names)
    {
        int s = SvcStart(n);
        if (s < 0) continue;
        if (disable)
        {
            if (s == SERVICE_DISABLED) continue;
            if (!HasSetting(L"svc", n.c_str())) SetSetting(L"svc", n.c_str(), std::to_wstring(s));
            ok &= SvcSet(n, SERVICE_DISABLED);
        }
        else
        {
            DWORD orig = SERVICE_DEMAND_START;
            if (HasSetting(L"svc", n.c_str())) orig = (DWORD)_wtoi(Setting(L"svc", n.c_str()).c_str());
            if (s == SERVICE_DISABLED || orig != (DWORD)s) ok &= SvcSet(n, orig);
            if (ok) DelSetting(L"svc", n.c_str());
        }
    }
    return ok;
}

// ============================================================================
// HKCU Run (startup) entries
// ============================================================================
static const wchar_t* kRun = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static int RunKeyDetect(const wchar_t* substr)
{
    HKEY h; bool found = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRun, 0, KEY_READ, &h) == ERROR_SUCCESS)
    {
        wchar_t name[512]; BYTE data[4096];
        for (DWORD i = 0;; i++)
        {
            DWORD nl = 512, dl = sizeof(data), type;
            if (RegEnumValueW(h, i, name, &nl, nullptr, &type, data, &dl) != ERROR_SUCCESS) break;
            std::wstring all = Lower(std::wstring(name) + L" " + (type == REG_SZ || type == REG_EXPAND_SZ ? (wchar_t*)data : L""));
            if (all.find(substr) != std::wstring::npos) { found = true; break; }
        }
        RegCloseKey(h);
    }
    if (found) return 0;
    return HasSetting(L"run", substr) ? 1 : 2;
}
static bool RunKeyApply(const wchar_t* substr, bool disable)
{
    if (disable)
    {
        HKEY h;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRun, 0, KEY_READ | KEY_SET_VALUE, &h) != ERROR_SUCCESS) return false;
        std::vector<std::pair<std::wstring, std::wstring>> hit;
        wchar_t name[512]; BYTE data[4096];
        for (DWORD i = 0;; i++)
        {
            DWORD nl = 512, dl = sizeof(data), type;
            if (RegEnumValueW(h, i, name, &nl, nullptr, &type, data, &dl) != ERROR_SUCCESS) break;
            if (type != REG_SZ && type != REG_EXPAND_SZ) continue;
            std::wstring d = (wchar_t*)data;
            if (Lower(std::wstring(name) + L" " + d).find(substr) != std::wstring::npos) hit.push_back({ name, d });
        }
        std::wstring packed = Setting(L"run", substr);
        for (auto& e : hit)
        {
            packed += e.first + L"\x1e" + e.second + L"\x1f";
            RegDeleteValueW(h, e.first.c_str());
        }
        RegCloseKey(h);
        if (!packed.empty()) SetSetting(L"run", substr, packed);
        return true;
    }
    std::wstring packed = Setting(L"run", substr);
    size_t p = 0;
    while (p < packed.size())
    {
        size_t e = packed.find(L'\x1f', p); if (e == std::wstring::npos) e = packed.size();
        std::wstring item = packed.substr(p, e - p);
        size_t s = item.find(L'\x1e');
        if (s != std::wstring::npos) SetStr(HKEY_CURRENT_USER, kRun, item.substr(0, s).c_str(), item.substr(s + 1));
        p = e + 1;
    }
    DelSetting(L"run", substr);
    return true;
}

// ============================================================================
// IFEO priority (game profiles)
// ============================================================================
static std::wstring IfeoPath(const std::wstring& exe) { return L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" + exe + L"\\PerfOptions"; }
int IfeoDetect(const std::vector<std::wstring>& exes)
{
    for (auto& e : exes) { DWORD v = 0; if (!GetDword(HKEY_LOCAL_MACHINE, IfeoPath(e), L"CpuPriorityClass", v) || v != 3) return 0; }
    return 1;
}
bool IfeoApply(const std::vector<std::wstring>& exes, bool on)
{
    bool ok = true;
    for (auto& e : exes)
    {
        if (on) ok &= SetDword(HKEY_LOCAL_MACHINE, IfeoPath(e), L"CpuPriorityClass", 3);
        else
        {
            ok &= DelValue(HKEY_LOCAL_MACHINE, IfeoPath(e), L"CpuPriorityClass");
            // remove now-empty keys we created
            HKEY h; std::wstring base = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" + e;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, IfeoPath(e).c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS)
            {
                DWORD sub = 0, vals = 0;
                RegQueryInfoKeyW(h, nullptr, nullptr, nullptr, &sub, nullptr, nullptr, &vals, nullptr, nullptr, nullptr, nullptr);
                RegCloseKey(h);
                if (!sub && !vals) RegDeleteKeyW(HKEY_LOCAL_MACHINE, IfeoPath(e).c_str());
            }
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, base.c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS)
            {
                DWORD sub = 0, vals = 0;
                RegQueryInfoKeyW(h, nullptr, nullptr, nullptr, &sub, nullptr, nullptr, &vals, nullptr, nullptr, nullptr, nullptr);
                RegCloseKey(h);
                if (!sub && !vals) RegDeleteKeyW(HKEY_LOCAL_MACHINE, base.c_str());
            }
        }
    }
    return ok;
}

// ============================================================================
// power / bcdedit helpers
// ============================================================================
static std::wstring ParseGuid(const std::string& s)
{
    for (size_t i = 0; i + 36 <= s.size(); i++)
    {
        bool ok = true;
        for (int k = 0; k < 36 && ok; k++)
        {
            char c = s[i + k];
            if (k == 8 || k == 13 || k == 18 || k == 23) ok = c == '-';
            else ok = isxdigit((unsigned char)c) != 0;
        }
        if (ok) return W(s.substr(i, 36));
    }
    return L"";
}
static const wchar_t* kUltimate = L"e9a42b02-d5df-448d-aa00-03f14749eb61";
static const wchar_t* kBalanced = L"381b4222-f694-41f0-9685-ff5bb260df2e";

static int UltimateDetect()
{
    std::string out;
    if (Run(L"powercfg /getactivescheme", &out) != 0) return -2;
    std::wstring active = ParseGuid(out);
    if (Lower(active) == kUltimate || ContainsI(out, "ultimate")) return 1;
    std::wstring mark = Setting(L"power", L"ultimate");
    return (!mark.empty() && Lower(mark) == Lower(active)) ? 1 : 0;
}
static bool UltimateApply()
{
    std::string out;
    Run(L"powercfg /getactivescheme", &out);
    std::wstring prev = ParseGuid(out);
    if (!prev.empty() && !HasSetting(L"power", L"previous")) SetSetting(L"power", L"previous", prev);
    std::wstring guid = Setting(L"power", L"ultimate");
    std::string list;
    Run(L"powercfg /list", &list);
    if (guid.empty() || list.find(N(guid)) == std::string::npos)
    {
        guid.clear();
        // reuse an existing Ultimate scheme if there is one
        size_t p = 0;
        while ((p = list.find('\n', p)) != std::string::npos)
        {
            size_t e = list.find('\n', p + 1);
            std::string line = list.substr(p + 1, e == std::string::npos ? std::string::npos : e - p - 1);
            if (ContainsI(line, "ultimate")) { guid = ParseGuid(line); break; }
            p++;
        }
        if (guid.empty())
        {
            std::string dup;
            Run(std::wstring(L"powercfg -duplicatescheme ") + kUltimate, &dup);
            guid = ParseGuid(dup);
        }
        if (guid.empty()) return false;
        SetSetting(L"power", L"ultimate", guid);
    }
    return Run(L"powercfg /setactive " + guid) == 0;
}
static bool UltimateRevert()
{
    std::wstring prev = Setting(L"power", L"previous", kBalanced);
    if (Lower(prev) == kUltimate || prev == Setting(L"power", L"ultimate")) prev = kBalanced;
    bool ok = Run(L"powercfg /setactive " + prev) == 0;
    if (ok) DelSetting(L"power", L"previous");
    return ok;
}

static int CoreParkValue()
{
    std::string out;
    if (Run(L"powercfg /qh scheme_current sub_processor CPMINCORES", &out) != 0) return -1;
    std::vector<unsigned> vals;
    for (size_t p = 0; (p = out.find("0x", p)) != std::string::npos; p += 2) vals.push_back((unsigned)strtoul(out.c_str() + p, nullptr, 16));
    if (vals.size() < 2) return -1;
    return (int)vals[vals.size() - 2]; // AC index (second to last)
}
static bool CoreParkSet(int v)
{
    std::wstring s = std::to_wstring(v);
    bool ok = Run(L"powercfg /setacvalueindex scheme_current sub_processor CPMINCORES " + s) == 0;
    ok &= Run(L"powercfg /setdcvalueindex scheme_current sub_processor CPMINCORES " + s) == 0;
    Run(L"powercfg /setactive scheme_current");
    return ok;
}

static std::string BcdCurrent()
{
    std::string out;
    if (Run(L"bcdedit /enum {current}", &out) != 0) return "";
    return out;
}
static int BcdFlag(const char* name, const char* want)
{
    std::string out = BcdCurrent();
    if (out.empty()) return -2;
    std::string lo = out; std::transform(lo.begin(), lo.end(), lo.begin(), ::tolower);
    size_t p = lo.find(name);
    if (p == std::string::npos) return 0;
    size_t e = lo.find('\n', p);
    std::string line = lo.substr(p, e - p);
    return line.find(want) != std::string::npos ? 1 : 0;
}

static std::vector<std::wstring> DisplayDeviceMsiPaths()
{
    std::vector<std::wstring> r;
    static const GUID display = { 0x4d36e968, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };
    HDEVINFO di = SetupDiGetClassDevsW(&display, nullptr, nullptr, DIGCF_PRESENT);
    if (di == INVALID_HANDLE_VALUE) return r;
    SP_DEVINFO_DATA dd = { sizeof(dd) };
    for (DWORD i = 0; SetupDiEnumDeviceInfo(di, i, &dd); i++)
    {
        wchar_t id[512];
        if (!SetupDiGetDeviceInstanceIdW(di, &dd, id, 512, nullptr)) continue;
        if (wcsncmp(id, L"PCI\\", 4) != 0) continue;
        r.push_back(std::wstring(L"SYSTEM\\CurrentControlSet\\Enum\\") + id + L"\\Device Parameters\\Interrupt Management\\MessageSignaledInterruptProperties");
    }
    SetupDiDestroyDeviceInfoList(di);
    return r;
}

DWORD GetWin32Priority()
{
    DWORD v = 2;
    GetDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", v);
    return v;
}
bool SetWin32Priority(DWORD v)
{
    return SetDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", v);
}

int DefenderDetectOff()
{
    std::string out;
    PowerShell("(Get-MpComputerStatus).RealTimeProtectionEnabled", &out, 60000);
    if (ContainsI(out, "true")) return 0;
    if (ContainsI(out, "false")) return 1;
    return -2;
}
bool DefenderSetOff(bool off)
{
    std::string out;
    PowerShell(std::string("Set-MpPreference -DisableRealtimeMonitoring $") + (off ? "true" : "false"), &out, 60000);
    return DefenderDetectOff() == (off ? 1 : 0);
}

// ============================================================================
// tweak table
// ============================================================================
static std::vector<TweakImpl> g_tweaks;

static TweakImpl RegTweak(const char* key, std::vector<RegOp> ops, bool reboot = false)
{
    TweakImpl t; t.key = key; t.reboot = reboot;
    t.detect = [ops] { for (auto& o : ops) if (!OpMatches(o)) return 0; return 1; };
    t.apply = [ops] { bool ok = true; for (auto& o : ops) ok &= OpApply(o); return ok; };
    t.revert = [ops] { bool ok = true; for (auto& o : ops) ok &= OpRevert(o); return ok; };
    return t;
}
static TweakImpl RunKeyTweak(const char* key, const wchar_t* substr, std::vector<RegOp> ops = {})
{
    TweakImpl t; t.key = key;
    std::wstring sub = substr;
    t.detect = [sub, ops]
    {
        int r = RunKeyDetect(sub.c_str());
        if (ops.empty()) return r;
        bool all = true; for (auto& o : ops) all &= OpMatches(o);
        if (r == 0) return 0;
        return all ? 1 : 0;
    };
    t.apply = [sub, ops] { bool ok = RunKeyApply(sub.c_str(), true); for (auto& o : ops) ok &= OpApply(o); return ok; };
    t.revert = [sub, ops] { bool ok = RunKeyApply(sub.c_str(), false); for (auto& o : ops) ok &= OpRevert(o); return ok; };
    return t;
}

static void BuildTweaks()
{
    const HKEY LM = HKEY_LOCAL_MACHINE, CU = HKEY_CURRENT_USER;
    const std::wstring MM = L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management";
    const std::wstring GCS = L"System\\GameConfigStore";
    auto& T = g_tweaks;

    // ---------------- General
    {
        TweakImpl t; t.key = "ultimate"; t.detect = UltimateDetect; t.apply = UltimateApply; t.revert = UltimateRevert; T.push_back(t);
    }
    {
        TweakImpl t; t.key = "win32prio";
        t.detect = [] { return GetWin32Priority() != 2 ? 1 : 0; };
        t.apply = [] { return SetWin32Priority(0x26); };
        t.revert = [] { return SetWin32Priority(2); };
        T.push_back(t);
    }
    {
        MEMORYSTATUSEX ms = { sizeof(ms) }; GlobalMemoryStatusEx(&ms);
        DWORD kb = (DWORD)std::min<ULONGLONG>(ms.ullTotalPhys / 1024, 0xFFFFFFFFull);
        T.push_back(RegTweak("svchost", { DWD(LM, L"SYSTEM\\CurrentControlSet\\Control", L"SvcHostSplitThresholdInKB", kb, 0x380000) }, true));
    }
    T.push_back(RegTweak("powerthrottle", { DW(LM, L"SYSTEM\\CurrentControlSet\\Control\\Power\\PowerThrottling", L"PowerThrottlingOff", 1) }));
    T.push_back(RegTweak("timerres", { DW(LM, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel", L"GlobalTimerResolutionRequests", 1) }, true));
    {
        TweakImpl t; t.key = "coreparking";
        t.detect = [] { int v = CoreParkValue(); return v < 0 ? -2 : (v >= 100 ? 1 : 0); };
        t.apply = [] { int v = CoreParkValue(); if (v >= 0 && !HasSetting(L"power", L"cpmincores")) SetSetting(L"power", L"cpmincores", std::to_wstring(v)); return CoreParkSet(100); };
        t.revert = [] { int v = _wtoi(Setting(L"power", L"cpmincores", L"10").c_str()); bool ok = CoreParkSet(v); if (ok) DelSetting(L"power", L"cpmincores"); return ok; };
        T.push_back(t);
    }
    T.push_back(RegTweak("cloudsync", { DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\SettingSync", L"DisableSettingSync", 2),
                                        DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\SettingSync", L"DisableSettingSyncUserOverride", 1) }));
    T.push_back(RegTweak("dosolo", { DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DeliveryOptimization", L"DODownloadMode", 0) }));
    T.push_back(RegTweak("experiments", { DW(LM, L"SOFTWARE\\Microsoft\\PolicyManager\\current\\device\\System", L"AllowExperimentation", 0) }));
    {
        TweakImpl t; t.key = "hibernate";
        t.detect = [] { DWORD v = 1; GetDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power", L"HibernateEnabled", v); return v == 0 ? 1 : 0; };
        t.apply = [] { return Run(L"powercfg /hibernate off") == 0; };
        t.revert = [] { return Run(L"powercfg /hibernate on") == 0; };
        T.push_back(t);
    }
    T.push_back(RegTweak("startupdelay", { DW(CU, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize", L"StartupDelayInMSec", 0),
                                           DW(CU, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize", L"WaitForIdleState", 0) }));
    T.push_back(RegTweak("fastshutdown", { SZD(LM, L"SYSTEM\\CurrentControlSet\\Control", L"WaitToKillServiceTimeout", L"2000", L"5000"),
                                           SZ(CU, L"Control Panel\\Desktop", L"AutoEndTasks", L"1"),
                                           SZ(CU, L"Control Panel\\Desktop", L"HungAppTimeout", L"1000"),
                                           SZ(CU, L"Control Panel\\Desktop", L"WaitToKillAppTimeout", L"2000") }));
    T.push_back(RegTweak("gamedvr", { DW(CU, GCS, L"GameDVR_Enabled", 0),
                                      DW(CU, L"Software\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", 0),
                                      DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\GameDVR", L"AllowGameDVR", 0) }));
    T.push_back(RegTweak("hags", { DWD(LM, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", 2, 1) }, true));
    T.push_back(RegTweak("fso", { DWD(CU, GCS, L"GameDVR_FSEBehaviorMode", 2, 0), DWD(CU, GCS, L"GameDVR_HonorUserFSEBehaviorMode", 1, 0),
                                  DW(CU, GCS, L"GameDVR_FSEBehavior", 2), DW(CU, GCS, L"GameDVR_DXGIHonorFSEWindowsCompatible", 1) }));
    {
        // Game Mode is on by default when the value is absent
        TweakImpl t; t.key = "gamemode";
        t.detect = [] { DWORD v = 1; GetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", v); return v ? 1 : 0; };
        t.apply = [] { return SetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1) && SetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AllowAutoGameMode", 1); };
        t.revert = [] { return SetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 0); };
        T.push_back(t);
    }
    T.push_back(RegTweak("mpo", { DW(LM, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode", 5) }, true));
    T.push_back(RegTweak("wmp", { DW(CU, L"Software\\Microsoft\\MediaPlayer\\Preferences", L"UsageTracking", 0),
                                  DW(LM, L"SOFTWARE\\Policies\\Microsoft\\WindowsMediaPlayer", L"PreventCDDVDMetadataRetrieval", 1),
                                  DW(LM, L"SOFTWARE\\Policies\\Microsoft\\WindowsMediaPlayer", L"PreventMusicFileMetadataRetrieval", 1),
                                  DW(LM, L"SOFTWARE\\Policies\\Microsoft\\WindowsMediaPlayer", L"PreventRadioPresetsRetrieval", 1) }));
    {
        TweakImpl t = RegTweak("telemetry", { DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", 0) });
        std::function<int()> d = t.detect;
        std::function<bool()> a = t.apply, r = t.revert;
        std::vector<std::wstring> svc = { L"DiagTrack", L"dmwappushservice" };
        t.detect = [d, svc] { int x = d(); int s = SvcRowDetect(svc); return (x == 1 && s != 0) ? 1 : 0; };
        t.apply = [a, svc] { bool ok = a(); ok &= SvcRowApply(svc, true); return ok; };
        t.revert = [r, svc] { bool ok = r(); ok &= SvcRowApply(svc, false); return ok; };
        T.push_back(t);
    }
    T.push_back(RegTweak("adid", { DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\AdvertisingInfo", L"DisabledByGroupPolicy", 1),
                                   DW(CU, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", 0) }));
    T.push_back(RegTweak("activity", { DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"EnableActivityFeed", 0),
                                       DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"PublishUserActivities", 0),
                                       DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Windows\\System", L"UploadUserActivities", 0) }));

    // ---------------- Advanced
    T.push_back(RegTweak("spectre", { DW(LM, MM, L"FeatureSettingsOverride", 3), DW(LM, MM, L"FeatureSettingsOverrideMask", 3) }, true));
    {
        TweakImpl t; t.key = "hpet"; t.reboot = true;
        t.detect = [] { return BcdFlag("useplatformclock", "no"); };
        t.apply = [] { return Run(L"bcdedit /set useplatformclock false") == 0; };
        t.revert = [] { return Run(L"bcdedit /deletevalue useplatformclock") == 0 || BcdFlag("useplatformclock", "no") == 0; };
        T.push_back(t);
    }
    {
        std::vector<RegOp> ops;
        for (auto& p : DisplayDeviceMsiPaths()) ops.push_back(DW(LM, p, L"MSISupported", 1));
        if (ops.empty()) { TweakImpl t; t.key = "msi"; t.detect = [] { return -2; }; t.apply = [] { return false; }; t.revert = [] { return false; }; T.push_back(t); }
        else T.push_back(RegTweak("msi", ops, true));
    }
    {
        TweakImpl t; t.key = "dyntick"; t.reboot = true;
        t.detect = [] { return BcdFlag("disabledynamictick", "yes"); };
        t.apply = [] { return Run(L"bcdedit /set disabledynamictick yes") == 0; };
        t.revert = [] { return Run(L"bcdedit /deletevalue disabledynamictick") == 0 || BcdFlag("disabledynamictick", "yes") == 0; };
        T.push_back(t);
    }
    T.push_back(RegTweak("largecache", { DWD(LM, MM, L"LargeSystemCache", 1, 0) }, true));
    {
        TweakImpl t; t.key = "memcompress"; t.reboot = true;
        t.detect = [] { std::string o; PowerShell("(Get-MMAgent).MemoryCompression", &o, 60000); if (ContainsI(o, "false")) return 1; if (ContainsI(o, "true")) return 0; return -2; };
        t.apply = [] { return PowerShell("Disable-MMAgent -MemoryCompression") == 0; };
        t.revert = [] { return PowerShell("Enable-MMAgent -MemoryCompression") == 0; };
        T.push_back(t);
    }
    T.push_back(RegTweak("vbs", { DW(LM, L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity", L"Enabled", 0),
                                  DW(LM, L"SYSTEM\\CurrentControlSet\\Control\\DeviceGuard", L"EnableVirtualizationBasedSecurity", 0) }, true));
    T.push_back(RegTweak("pagingexec", { DWD(LM, MM, L"DisablePagingExecutive", 1, 0) }, true));
    T.push_back(RegTweak("netthrottle", { DWD(LM, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", 0xFFFFFFFF, 10),
                                          DWD(LM, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SystemResponsiveness", 10, 20) }));
    T.push_back(RegTweak("faststartup", { DWD(LM, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", L"HiberbootEnabled", 0, 1) }));

    // ---------------- App optimizer
    T.push_back(RegTweak("app_edge", { DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Edge", L"StartupBoostEnabled", 0), DW(LM, L"SOFTWARE\\Policies\\Microsoft\\Edge", L"BackgroundModeEnabled", 0) }));
    T.push_back(RegTweak("app_chrome", { DW(LM, L"SOFTWARE\\Policies\\Google\\Chrome", L"BackgroundModeEnabled", 0) }));
    T.push_back(RegTweak("app_brave", { DW(LM, L"SOFTWARE\\Policies\\BraveSoftware\\Brave", L"BackgroundModeEnabled", 0) }));
    T.push_back(RunKeyTweak("app_operagx", L"opera gx"));
    T.push_back(RunKeyTweak("app_opera", L"opera"));
    T.push_back(RegTweak("app_firefox", { DW(LM, L"SOFTWARE\\Policies\\Mozilla\\Firefox", L"BackgroundAppUpdate", 0), DW(LM, L"SOFTWARE\\Policies\\Mozilla\\Firefox", L"DisableTelemetry", 1) }));
    T.push_back(RunKeyTweak("app_discord", L"discord"));
    T.push_back(RunKeyTweak("app_spotify", L"spotify"));
    T.push_back(RunKeyTweak("app_steam", L"steam"));
}

const TweakImpl* FindTweak(const char* key)
{
    for (auto& t : g_tweaks) if (t.key == key) return &t;
    return nullptr;
}
const std::vector<TweakImpl>& AllTweaks() { return g_tweaks; }

void Init()
{
    std::wstring dir = Env(L"%LOCALAPPDATA%\\AVXTweaker");
    CreateDirectoryW(dir.c_str(), nullptr);
    g_ini = dir + L"\\backup.ini";
    BuildTweaks();
    std::thread(WorkerLoop).detach();
}

// ============================================================================
// restore points
// ============================================================================
static std::string PsQuote(const std::string& s)
{
    std::string r = "'";
    for (char c : s) { if (c == '\'') r += "''"; else r += c; }
    return r + "'";
}
bool CreateRestorePoint(const std::string& desc, std::string* err)
{
    std::string out;
    PowerShell("$ErrorActionPreference='Stop';"
               "New-ItemProperty -Path 'HKLM:\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\SystemRestore' -Name SystemRestorePointCreationFrequency -Value 0 -PropertyType DWord -Force | Out-Null;"
               "try { Enable-ComputerRestore -Drive ($env:SystemDrive + '\\') } catch {};"
               "try { Checkpoint-Computer -Description " + PsQuote(desc) + " -RestorePointType MODIFY_SETTINGS; 'RP_OK' } catch { 'RP_ERR ' + $_.Exception.Message }",
               &out, 300000);
    if (out.find("RP_OK") != std::string::npos) return true;
    if (err)
    {
        size_t p = out.find("RP_ERR ");
        *err = p != std::string::npos ? out.substr(p + 7) : (IsAdmin() ? "System Restore is unavailable" : "Administrator rights required");
        while (!err->empty() && (err->back() == '\n' || err->back() == '\r')) err->pop_back();
    }
    return false;
}
bool ListRestorePoints(std::vector<RestoreInfo>& out)
{
    std::string o;
    int rc = PowerShell("Get-ComputerRestorePoint -ErrorAction Stop | ForEach-Object { 'RP|{0}|{1}|{2}' -f $_.SequenceNumber, $_.Description, "
                        "([Management.ManagementDateTimeConverter]::ToDateTime($_.CreationTime)).ToString('MMM d, yyyy  HH:mm') }", &o, 120000);
    out.clear();
    size_t p = 0;
    while ((p = o.find("RP|", p)) != std::string::npos)
    {
        size_t e = o.find('\n', p);
        std::string line = o.substr(p + 3, e == std::string::npos ? std::string::npos : e - p - 3);
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        size_t a = line.find('|'), b = line.rfind('|');
        if (a != std::string::npos && b != a) out.push_back({ atoi(line.substr(0, a).c_str()), line.substr(a + 1, b - a - 1), line.substr(b + 1) });
        p += 3;
    }
    std::sort(out.begin(), out.end(), [](const RestoreInfo& x, const RestoreInfo& y) { return x.seq > y.seq; });
    return rc == 0;
}

// ============================================================================
// cleanup
// ============================================================================
static unsigned long long DeleteTree(const std::wstring& dir, bool removeSelf)
{
    unsigned long long freed = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { RemoveDirectoryW(full.c_str()); continue; }
                freed += DeleteTree(full, true);
            }
            else
            {
                unsigned long long sz = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileW(full.c_str())) freed += sz;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (removeSelf) RemoveDirectoryW(dir.c_str());
    return freed;
}
unsigned long long CleanTemp()
{
    unsigned long long f = 0;
    for (const wchar_t* d : { L"%TEMP%", L"%WINDIR%\\Temp", L"%LOCALAPPDATA%\\CrashDumps",
                              L"%PROGRAMDATA%\\Microsoft\\Windows\\WER\\ReportQueue", L"%PROGRAMDATA%\\Microsoft\\Windows\\WER\\ReportArchive" })
        f += DeleteTree(Env(d), false);
    return f;
}
unsigned long long ClearShaderCache()
{
    unsigned long long f = 0;
    for (const wchar_t* d : { L"%LOCALAPPDATA%\\D3DSCache", L"%LOCALAPPDATA%\\NVIDIA\\DXCache", L"%LOCALAPPDATA%\\NVIDIA\\GLCache",
                              L"%LOCALAPPDATA%\\AMD\\DxCache", L"%LOCALAPPDATA%\\AMD\\DxcCache", L"%LOCALAPPDATA%\\AMD\\VkCache", L"%LOCALAPPDATA%\\Intel\\ShaderCache" })
        f += DeleteTree(Env(d), false);
    return f;
}

static std::wstring Stamp()
{
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t b[32]; swprintf(b, 32, L"%04d%02d%02d%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return b;
}

bool FlushDns() { return Run(L"ipconfig /flushdns") == 0; }

bool RunFix(int idx, std::string* msg)
{
    char b[128];
    switch (idx)
    {
    case 0:
    {
        bool ok = Run(L"netsh winsock reset") == 0;
        ok &= Run(L"netsh int ip reset") == 0;
        FlushDns();
        if (msg) *msg = ok ? "Network stack reset - restart to finish" : "Network reset failed (needs administrator)";
        return ok;
    }
    case 1:
    {
        for (const wchar_t* s : { L"wuauserv", L"bits", L"cryptsvc" }) Run(std::wstring(L"net stop ") + s + L" /y");
        std::wstring win = Env(L"%WINDIR%");
        bool ok = MoveFileExW((win + L"\\SoftwareDistribution").c_str(), (win + L"\\SoftwareDistribution.bak" + Stamp()).c_str(), 0) != FALSE;
        MoveFileExW((win + L"\\System32\\catroot2").c_str(), (win + L"\\System32\\catroot2.bak" + Stamp()).c_str(), 0);
        for (const wchar_t* s : { L"cryptsvc", L"bits", L"wuauserv" }) Run(std::wstring(L"net start ") + s);
        if (msg) *msg = ok ? "Windows Update cache rebuilt" : "Could not reset the update cache (needs administrator)";
        return ok;
    }
    case 2:
    {
        Run(L"ie4uinit.exe -show");
        std::wstring la = Env(L"%LOCALAPPDATA%");
        DeleteFileW((la + L"\\IconCache.db").c_str());
        WIN32_FIND_DATAW fd;
        std::wstring ex = la + L"\\Microsoft\\Windows\\Explorer\\";
        HANDLE h = FindFirstFileW((ex + L"iconcache_*.db").c_str(), &fd);
        int n = 0;
        if (h != INVALID_HANDLE_VALUE) { do { if (DeleteFileW((ex + fd.cFileName).c_str())) n++; } while (FindNextFileW(h, &fd)); FindClose(h); }
        if (msg) *msg = "Icon cache refreshed - sign out to rebuild fully";
        return true;
    }
    case 3:
    {
        bool ok = RunVisible(L"wsreset.exe", L"", true) >= 0;
        if (msg) *msg = ok ? "Microsoft Store cache reset" : "wsreset.exe could not be started";
        return ok;
    }
    case 4:
    {
        Run(L"net stop wsearch /y");
        bool ok = SetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows Search", L"SetupCompletedSuccessfully", 0);
        Run(L"net start wsearch");
        if (msg) *msg = ok ? "Search index will rebuild in the background" : "Could not reset Windows Search (needs administrator)";
        return ok;
    }
    case 5:
    {
        unsigned long long f = ClearShaderCache();
        snprintf(b, sizeof(b), "Cleared %.1f MB of shader cache", f / 1048576.0);
        if (msg) *msg = b;
        return true;
    }
    }
    return false;
}

bool OptimizeNetwork()
{
    bool ok = Run(L"netsh int tcp set global autotuninglevel=normal") == 0;
    ok &= Run(L"netsh int tcp set global rss=enabled") == 0;
    Run(L"netsh int tcp set heuristics disabled");
    Run(L"netsh int tcp set global ecncapability=disabled");
    FlushDns();
    return ok;
}

static bool Winget(const wchar_t* id)
{
    std::string out;
    int rc = Run(std::wstring(L"winget install --id ") + id + L" -e --silent --accept-package-agreements --accept-source-agreements --disable-interactivity", &out);
    return rc == 0 || ContainsI(out, "already installed") || ContainsI(out, "no available upgrade") || ContainsI(out, "no newer package");
}
bool RunAutomation(int idx, std::atomic<int>* step, std::string* msg)
{
    bool ok = true;
    if (idx == 0)
    {
        *step = 0; ok = Run(L"DISM /Online /Cleanup-Image /AnalyzeComponentStore") == 0;
        *step = 1; ok &= Run(L"DISM /Online /Cleanup-Image /StartComponentCleanup") == 0;
        *step = 2; unsigned long long f = CleanTemp();
        *step = 3;
        char b[128]; snprintf(b, sizeof(b), ok ? "Component store cleaned, %.0f MB temp files removed" : "Cleanup failed (needs administrator)", f / 1048576.0);
        if (msg) *msg = b;
    }
    else if (idx == 1)
    {
        std::string probe;
        if (Run(L"winget --version", &probe) != 0) { if (msg) *msg = "winget (App Installer) is not available"; return false; }
        *step = 0; ok &= Winget(L"Microsoft.VCRedist.2015+.x64");
        *step = 1; ok &= Winget(L"Microsoft.DirectX");
        *step = 2; ok &= Winget(L"Microsoft.DotNet.DesktopRuntime.8");
        *step = 3;
        if (msg) *msg = ok ? "Runtimes are installed and up to date" : "Some runtimes failed to install";
    }
    else
    {
        *step = 0; int a = Run(L"sfc /scannow");
        *step = 1; int b = Run(L"DISM /Online /Cleanup-Image /ScanHealth");
        *step = 2; int c = Run(L"DISM /Online /Cleanup-Image /RestoreHealth");
        *step = 3;
        ok = a >= 0 && b >= 0 && c == 0;
        if (msg) *msg = ok ? "System files verified and repaired" : "Scan finished with errors - see CBS.log";
    }
    return ok;
}

// ============================================================================
// apps
// ============================================================================
// Manifest logos are referenced without their scale qualifier ("Assets\StoreLogo.png");
// the files on disk are "StoreLogo.scale-200.png" etc. Pick the best available variant.
static std::wstring ResolveLogo(const std::wstring& installDir, const std::wstring& logo)
{
    if (installDir.empty() || logo.empty()) return L"";
    std::wstring rel = logo;
    for (auto& c : rel) if (c == L'/') c = L'\\';
    size_t slash = rel.find_last_of(L'\\'), dot = rel.find_last_of(L'.');
    std::wstring dir = installDir + L"\\" + (slash == std::wstring::npos ? L"" : rel.substr(0, slash));
    std::wstring file = slash == std::wstring::npos ? rel : rel.substr(slash + 1);
    std::wstring base = (dot != std::wstring::npos && dot > slash) ? file.substr(0, file.find_last_of(L'.')) : file;
    std::wstring ext = (dot != std::wstring::npos && dot > slash) ? rel.substr(dot) : L".png";
    std::wstring exact = dir + L"\\" + file;
    if (GetFileAttributesW(exact.c_str()) != INVALID_FILE_ATTRIBUTES) return exact;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\" + base + L"*" + ext).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring best; int bestScore = -1;
    do
    {
        std::wstring n = Lower(fd.cFileName);
        int s = 1;
        if (n.find(L"scale-200") != std::wstring::npos) s = 6;
        else if (n.find(L"scale-150") != std::wstring::npos) s = 5;
        else if (n.find(L"scale-125") != std::wstring::npos) s = 4;
        else if (n.find(L"scale-100") != std::wstring::npos) s = 3;
        if (n.find(L"contrast") != std::wstring::npos) s -= 10; // high-contrast variants look wrong
        if (s > bestScore) { bestScore = s; best = dir + L"\\" + fd.cFileName; }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return best;
}

bool ListAppx(std::vector<AppxPkg>& out)
{
    std::string o;
    int rc = PowerShell("Get-AppxPackage | Where-Object { -not $_.IsFramework -and -not $_.NonRemovable -and $_.SignatureKind -ne 'System' } | "
                        "ForEach-Object { $logo = ''; try { $logo = [string](Get-AppxPackageManifest $_).Package.Properties.Logo } catch {}; "
                        "'PK|' + $_.Name + '|' + $_.PackageFullName + '|' + $_.InstallLocation + '|' + $logo }", &o, 180000);
    out.clear();
    size_t p = 0;
    while ((p = o.find("PK|", p)) != std::string::npos)
    {
        size_t e = o.find('\n', p);
        std::string line = o.substr(p + 3, e == std::string::npos ? std::string::npos : e - p - 3);
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
        std::vector<std::string> f;
        size_t s = 0;
        for (;;) { size_t b = line.find('|', s); f.push_back(line.substr(s, b == std::string::npos ? std::string::npos : b - s)); if (b == std::string::npos) break; s = b + 1; }
        if (f.size() >= 2)
        {
            AppxPkg pk; pk.name = f[0]; pk.fullName = f[1];
            if (f.size() >= 4) pk.logoFile = ResolveLogo(W(f[2]), W(f[3]));
            out.push_back(pk);
        }
        p += 3;
    }
    return rc == 0;
}
bool RemoveAppx(const std::string& fullName)
{
    std::string o;
    PowerShell("try { Remove-AppxPackage -Package " + PsQuote(fullName) + " -ErrorAction Stop; 'RM_OK' } catch { 'RM_ERR ' + $_.Exception.Message }", &o, 300000);
    return o.find("RM_OK") != std::string::npos;
}
static bool KeyExists(HKEY root, REGSAM wow, const std::wstring& path)
{
    HKEY h;
    if (RegOpenKeyExW(root, path.c_str(), 0, KEY_READ | wow, &h) != ERROR_SUCCESS) return false;
    RegCloseKey(h);
    return true;
}
bool UninstallDesktop(const std::wstring& cmd0, HKEY root, REGSAM wow, const std::wstring& keyPath)
{
    std::wstring cmd = cmd0, file, params;
    std::wstring lo = Lower(cmd);
    if (lo.find(L"msiexec") != std::string::npos)
    {
        size_t p = lo.find(L"/i");
        if (p != std::string::npos) cmd[p + 1] = L'X';
        size_t sp = cmd.find(L' ');
        file = L"msiexec.exe"; params = sp == std::wstring::npos ? L"" : cmd.substr(sp + 1);
    }
    else if (!cmd.empty() && cmd[0] == L'"')
    {
        size_t q = cmd.find(L'"', 1);
        file = cmd.substr(1, q - 1);
        params = q + 1 < cmd.size() ? cmd.substr(q + 1) : L"";
    }
    else
    {
        size_t e = lo.find(L".exe");
        if (e == std::wstring::npos) { file = cmd; }
        else { file = cmd.substr(0, e + 4); params = e + 4 < cmd.size() ? cmd.substr(e + 4) : L""; }
    }
    while (!params.empty() && params[0] == L' ') params.erase(0, 1);
    if (RunVisible(file, params, true) < 0) return false;
    // many uninstallers hand off to a copy of themselves - wait for the registration to disappear
    for (int i = 0; i < 180; i++)
    {
        if (!KeyExists(root, wow, keyPath)) return true;
        Sleep(1000);
    }
    return !KeyExists(root, wow, keyPath);
}

bool RestartToFirmware() { return Run(L"shutdown /r /fw /t 3") == 0; }
bool RestartPc() { return Run(L"shutdown /r /t 5") == 0; }

// ============================================================================
// network test
// ============================================================================
static float Median(std::vector<float> v)
{
    if (v.empty()) return 0;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}
static void DownloadLoop(std::atomic<unsigned long long>* bytes, std::atomic<bool>* stop)
{
    HINTERNET s = WinHttpOpen(L"AVXTweaker/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return;
    HINTERNET c = WinHttpConnect(s, L"speed.cloudflare.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    std::vector<char> buf(1 << 16);
    while (c && !*stop)
    {
        HINTERNET r = WinHttpOpenRequest(c, L"GET", L"/__down?bytes=50000000", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (!r) break;
        if (WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr))
        {
            DWORD n = 0;
            while (!*stop && WinHttpReadData(r, buf.data(), (DWORD)buf.size(), &n) && n) *bytes += n;
        }
        else { WinHttpCloseHandle(r); break; }
        WinHttpCloseHandle(r);
    }
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
}
static void UploadLoop(std::atomic<unsigned long long>* bytes, std::atomic<bool>* stop)
{
    HINTERNET s = WinHttpOpen(L"AVXTweaker/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return;
    HINTERNET c = WinHttpConnect(s, L"speed.cloudflare.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    std::vector<char> buf(1 << 16);
    for (size_t i = 0; i < buf.size(); i++) buf[i] = (char)(i * 131 + 7);
    const DWORD total = 20 * 1024 * 1024;
    while (c && !*stop)
    {
        HINTERNET r = WinHttpOpenRequest(c, L"POST", L"/__up", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (!r) break;
        if (!WinHttpSendRequest(r, L"Content-Type: application/octet-stream", (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, total, 0)) { WinHttpCloseHandle(r); break; }
        DWORD sent = 0;
        while (!*stop && sent < total)
        {
            DWORD w = 0, chunk = std::min<DWORD>((DWORD)buf.size(), total - sent);
            if (!WinHttpWriteData(r, buf.data(), chunk, &w) || !w) break;
            sent += w; *bytes += w;
        }
        if (!*stop) WinHttpReceiveResponse(r, nullptr);
        WinHttpCloseHandle(r);
    }
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
}

static std::atomic<bool> g_netRunning{ false };
void StartNetTest(NetLive* n)
{
    if (g_netRunning.exchange(true)) return;
    n->failed = false; n->idle = 0; n->loadD = 0; n->loadU = 0; n->down = 0; n->up = 0;
    { std::lock_guard<std::mutex> l(n->m); for (auto& v : n->samples) v.clear(); }
    n->phase = 1;
    std::thread([n]
    {
        HANDLE icmp = IcmpCreateFile();
        const IPAddr target = 0x01010101; // 1.1.1.1
        auto ping = [&](int bucket) -> float
        {
            char req[32] = "avxtweaker"; BYTE rep[sizeof(ICMP_ECHO_REPLY) + 64];
            if (icmp != INVALID_HANDLE_VALUE && IcmpSendEcho(icmp, target, req, sizeof(req), nullptr, rep, sizeof(rep), 1000) > 0)
            {
                float ms = (float)((ICMP_ECHO_REPLY*)rep)->RoundTripTime;
                std::lock_guard<std::mutex> l(n->m);
                n->samples[bucket].push_back(ms);
                return ms;
            }
            return -1;
        };
        auto medianOf = [&](int b) { std::lock_guard<std::mutex> l(n->m); return Median(n->samples[b]); };

        // idle latency
        auto t0 = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(2200)) { ping(0); n->idle = medianOf(0); Sleep(150); }

        auto loaded = [&](bool upload, int bucket, std::atomic<float>* rate, std::atomic<float>* lat, int seconds)
        {
            std::atomic<unsigned long long> bytes{ 0 };
            std::atomic<bool> stop{ false };
            std::vector<std::thread> th;
            for (int i = 0; i < (upload ? 3 : 4); i++) th.emplace_back(upload ? UploadLoop : DownloadLoop, &bytes, &stop);
            auto s = std::chrono::steady_clock::now();
            unsigned long long lastB = 0; auto lastT = s;
            while (std::chrono::steady_clock::now() - s < std::chrono::seconds(seconds))
            {
                ping(bucket);
                *lat = medianOf(bucket);
                auto now = std::chrono::steady_clock::now();
                double dt = std::chrono::duration<double>(now - lastT).count();
                if (dt > 0.4)
                {
                    unsigned long long b = bytes;
                    float inst = (float)((b - lastB) * 8.0 / dt / 1e6);
                    float cur = *rate;
                    *rate = cur <= 0 ? inst : cur * 0.6f + inst * 0.4f;
                    lastB = b; lastT = now;
                }
                Sleep(150);
            }
            stop = true;
            for (auto& t : th) t.join();
            double total = std::chrono::duration<double>(std::chrono::steady_clock::now() - s).count();
            if (bytes == 0) return false;
            *rate = (float)(bytes * 8.0 / total / 1e6);
            return true;
        };
        n->phase = 2;
        bool okD = loaded(false, 1, &n->down, &n->loadD, 7);
        n->phase = 3;
        bool okU = loaded(true, 2, &n->up, &n->loadU, 6);
        if (icmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(icmp);
        n->failed = !okD && !okU;
        n->phase = 4;
        g_netRunning = false;
    }).detach();
}
} // namespace sys
