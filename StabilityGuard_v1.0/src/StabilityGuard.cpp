#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <Psapi.h>
#include <cstdint>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <mutex>
#include <string>
#include <vector>

#pragma comment(lib, "Psapi.lib")

// F4SE 0.6.23 / Fallout 4 1.10.163 ABI subset.
// Field order follows F4SE PluginAPI.h. Keep this in sync with the official SDK.
using UInt32 = std::uint32_t;
using PluginHandle = UInt32;
struct F4SEPluginInfo { UInt32 infoVersion; const char* name; UInt32 version; };
struct F4SEInterface {
    UInt32 f4seVersion;
    UInt32 runtimeVersion;
    UInt32 editorVersion;
    UInt32 isEditor;
    void* (*QueryInterface)(UInt32 id);
    PluginHandle (*GetPluginHandle)();
    UInt32 (*GetReleaseIndex)();
    const F4SEPluginInfo* (*GetPluginInfo)(const char* name);
    const char* (*GetSaveFolderName)(); // added in newer F4SE; unused here
};
struct F4SEMessagingInterface {
    struct Message { const char* sender; UInt32 type; UInt32 dataLen; void* data; };
    UInt32 interfaceVersion;
    bool (*RegisterListener)(PluginHandle listener, const char* sender,
        void (*handler)(Message*));
    bool (*Dispatch)(PluginHandle sender, UInt32 messageType, void* data,
        UInt32 dataLen, const char* receiver);
    void* (*GetEventDispatcher)(UInt32 dispatcherId);
};

namespace {
constexpr UInt32 kRuntime_1_10_163 = 0x010A00A3;
constexpr UInt32 kPluginVersion = 10000; // 1.0.0
constexpr UInt32 kInterface_Messaging = 1;
constexpr UInt32 kMsg_PreLoadGame = 2;
constexpr UInt32 kMsg_PostLoadGame = 3;
constexpr UInt32 kMsg_PreSaveGame = 4;
constexpr UInt32 kMsg_PostSaveGame = 5;
constexpr UInt32 kMsg_NewGame = 7;
constexpr UInt32 kMsg_GameLoaded = 8;
constexpr UInt32 kMsg_GameDataReady = 9;

std::mutex g_logMutex;
std::atomic_bool g_running{ false };
HANDLE g_worker = nullptr;
PluginHandle g_pluginHandle = 0;
std::wstring g_gameRoot, g_logPath, g_userIni, g_defaultIni;

struct Settings {
    bool enabled = true;
    bool moduleAudit = true;
    bool memoryTelemetry = true;
    bool warnHighPrivateMemory = false;
    int intervalSeconds = 10;
    int privateMemoryWarningMB = 0;
};

std::wstring Join(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    return a.back() == L'\\' ? a + b : a + L"\\" + b;
}

std::wstring GetGameRoot() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p(path);
    const auto pos = p.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : p.substr(0, pos);
}

void EnsureDirectory(const std::wstring& path) {
    CreateDirectoryW(path.c_str(), nullptr);
}

void WriteLog(const wchar_t* level, const std::wstring& message) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logPath.empty()) return;
    FILE* f = nullptr;
    if (_wfopen_s(&f, g_logPath.c_str(), L"a, ccs=UTF-8") != 0 || !f) return;
    SYSTEMTIME st{}; GetLocalTime(&st);
    fwprintf(f, L"[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] %s\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        st.wMilliseconds, level, message.c_str());
    fclose(f);
}

int ReadInt(const std::wstring& file, const wchar_t* section,
            const wchar_t* key, int fallback) {
    return GetPrivateProfileIntW(section, key, fallback, file.c_str());
}

Settings LoadSettings() {
    Settings s;
    const DWORD attr = GetFileAttributesW(g_userIni.c_str());
    const bool hasUser = attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
    const std::wstring& primary = hasUser ? g_userIni : g_defaultIni;
    s.enabled = ReadInt(primary, L"General", L"bEnabled", 1) != 0;
    s.moduleAudit = ReadInt(primary, L"Diagnostics", L"bEnableModuleAudit", 1) != 0;
    s.memoryTelemetry = ReadInt(primary, L"Diagnostics", L"bEnableMemoryTelemetry", 1) != 0;
    s.warnHighPrivateMemory = ReadInt(primary, L"Protection", L"bWarnHighPrivateMemory", 0) != 0;
    s.intervalSeconds = (std::clamp)(ReadInt(primary, L"Diagnostics", L"iLogIntervalSeconds", 10), 5, 60);
    s.privateMemoryWarningMB = (std::max)(0, ReadInt(primary, L"Protection", L"iPrivateMemoryWarningMB", 0));
    return s;
}

std::wstring AuditModules() {
    std::vector<HMODULE> modules(4096);
    DWORD needed = 0;
    if (!EnumProcessModules(GetCurrentProcess(), modules.data(),
        static_cast<DWORD>(modules.size() * sizeof(HMODULE)), &needed)) {
        return L"Module audit unavailable; Win32=" + std::to_wstring(GetLastError());
    }
    const size_t count = (std::min)(static_cast<size_t>(needed / sizeof(HMODULE)), modules.size());
    const wchar_t* targets[] = {
        L"HighFPSPhysicsFix.dll", L"SmoothCellLoading.dll",
        L"SprintSpeedController.dll", L"SprintStutteringFix.dll",
        L"ActorVelocityFramework.dll", L"FO4FasterHdtSMP-AVX2.dll", L"cbp.dll"
    };
    std::wstring out = L"Module presence audit (presence is NOT evidence of conflict):";
    for (const auto* target : targets) {
        bool found = false;
        for (size_t i = 0; i < count; ++i) {
            wchar_t name[MAX_PATH]{};
            if (GetModuleBaseNameW(GetCurrentProcess(), modules[i], name, MAX_PATH) &&
                _wcsicmp(name, target) == 0) { found = true; break; }
        }
        out += L"\n  "; out += target; out += found ? L" = loaded" : L" = not loaded";
    }
    return out;
}

void LogMemory(const Settings& s, bool& aboveThreshold) {
    PROCESS_MEMORY_COUNTERS_EX pmc{}; pmc.cb = sizeof(pmc);
    MEMORYSTATUSEX ms{}; ms.dwLength = sizeof(ms);
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        WriteLog(L"WARN", L"GetProcessMemoryInfo failed; Win32=" + std::to_wstring(GetLastError()));
        return;
    }
    GlobalMemoryStatusEx(&ms);
    const auto privateMB = static_cast<unsigned long long>(pmc.PrivateUsage / (1024ull * 1024ull));
    const auto workingMB = static_cast<unsigned long long>(pmc.WorkingSetSize / (1024ull * 1024ull));
    const auto availMB = static_cast<unsigned long long>(ms.ullAvailPhys / (1024ull * 1024ull));
    const auto totalMB = static_cast<unsigned long long>(ms.ullTotalPhys / (1024ull * 1024ull));
    WriteLog(L"INFO", L"Memory: private=" + std::to_wstring(privateMB) + L" MB, working-set=" +
        std::to_wstring(workingMB) + L" MB, system-available=" + std::to_wstring(availMB) +
        L" MB / " + std::to_wstring(totalMB) + L" MB");
    const bool over = s.warnHighPrivateMemory && s.privateMemoryWarningMB > 0 &&
        privateMB >= static_cast<unsigned long long>(s.privateMemoryWarningMB);
    if (over && !aboveThreshold) {
        WriteLog(L"WARN", L"Private Bytes crossed configured threshold. Warning only; no memory cleanup or game-state change was performed.");
    }
    if (!over && aboveThreshold) WriteLog(L"INFO", L"Private Bytes returned below configured threshold.");
    aboveThreshold = over;
}

void WorkerMain() {
    WriteLog(L"INFO", L"Diagnostics worker started. Passive mode: no Havok hooks, no memory patching, no automatic object reset.");
    std::wstring previousAudit;
    bool aboveThreshold = false;
    while (g_running.load()) {
        const Settings s = LoadSettings();
        if (!s.enabled) { Sleep(1000); continue; }
        if (s.moduleAudit) {
            auto audit = AuditModules();
            if (audit != previousAudit) { WriteLog(L"INFO", audit); previousAudit = std::move(audit); }
        }
        if (s.memoryTelemetry) LogMemory(s, aboveThreshold);
        for (int i = 0; i < s.intervalSeconds && g_running.load(); ++i) Sleep(1000);
    }
    WriteLog(L"INFO", L"Diagnostics worker stopped.");
}

DWORD WINAPI WorkerProc(void*) { WorkerMain(); return 0; }

std::wstring DataToString(const F4SEMessagingInterface::Message* msg) {
    if (!msg || !msg->data || msg->dataLen == 0) return L"";
    const char* p = static_cast<const char*>(msg->data);
    const size_t n = (std::min)(static_cast<size_t>(msg->dataLen), static_cast<size_t>(2048));
    std::wstring out; out.reserve(n);
    for (size_t i = 0; i < n && p[i] != '\0'; ++i) out.push_back(static_cast<unsigned char>(p[i]));
    return out;
}

void F4SEMessageHandler(F4SEMessagingInterface::Message* msg) {
    if (!msg) return;
    switch (msg->type) {
    case kMsg_PreLoadGame:
        WriteLog(L"EVENT", L"F4SE PreLoadGame: " + DataToString(msg)); break;
    case kMsg_PostLoadGame:
        if (msg->data && msg->dataLen >= sizeof(bool)) {
            const bool ok = *static_cast<const bool*>(msg->data);
            WriteLog(L"EVENT", ok ? L"F4SE PostLoadGame: success" : L"F4SE PostLoadGame: failed");
        } else WriteLog(L"EVENT", L"F4SE PostLoadGame received (result unavailable)");
        break;
    case kMsg_PreSaveGame:
        WriteLog(L"EVENT", L"F4SE PreSaveGame: " + DataToString(msg)); break;
    case kMsg_PostSaveGame:
        WriteLog(L"EVENT", L"F4SE PostSaveGame: " + DataToString(msg)); break;
    case kMsg_NewGame:
        WriteLog(L"EVENT", L"F4SE NewGame event"); break;
    case kMsg_GameLoaded:
        WriteLog(L"EVENT", L"F4SE GameLoaded event"); break;
    case kMsg_GameDataReady:
        if (msg->data && msg->dataLen >= sizeof(bool))
            WriteLog(L"EVENT", *static_cast<const bool*>(msg->data) ? L"F4SE GameDataReady: ready" : L"F4SE GameDataReady: not ready");
        else WriteLog(L"EVENT", L"F4SE GameDataReady event");
        break;
    default: break;
    }
}

void InitializePaths() {
    g_gameRoot = GetGameRoot();
    const auto data = Join(g_gameRoot, L"Data");
    const auto f4se = Join(data, L"F4SE");
    const auto plugins = Join(f4se, L"Plugins");
    EnsureDirectory(f4se); EnsureDirectory(plugins);
    g_logPath = Join(plugins, L"StabilityGuard.log");
    g_userIni = Join(Join(Join(data, L"MCM"), L"Settings"), L"StabilityGuard.ini");
    g_defaultIni = Join(Join(Join(Join(data, L"MCM"), L"Config"), L"StabilityGuard"), L"settings.ini");
}
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Query(const F4SEInterface* f4se, F4SEPluginInfo* info) {
    if (!f4se || !info || f4se->isEditor) return false;
    info->infoVersion = 1;
    info->name = "StabilityGuard";
    info->version = kPluginVersion;
    return f4se->runtimeVersion == kRuntime_1_10_163;
}

extern "C" __declspec(dllexport) bool F4SEPlugin_Load(const F4SEInterface* f4se) {
    if (!f4se || f4se->runtimeVersion != kRuntime_1_10_163 || !f4se->QueryInterface || !f4se->GetPluginHandle)
        return false;
    InitializePaths();
    g_pluginHandle = f4se->GetPluginHandle();
    WriteLog(L"INFO", L"Stability Guard v1.0.0 loaded for Fallout 4 1.10.163 / F4SE 0.6.23.");
    WriteLog(L"INFO", L"Scope: module presence, process/system memory, and F4SE game/save lifecycle events.");
    WriteLog(L"WARN", L"This build does not collect true FPS, player sprint/jump, or cell transition events; it does not repair Havok.");

    auto* messaging = static_cast<F4SEMessagingInterface*>(f4se->QueryInterface(kInterface_Messaging));
    if (messaging && messaging->interfaceVersion >= 1 && messaging->RegisterListener) {
        if (messaging->RegisterListener(g_pluginHandle, "F4SE", F4SEMessageHandler))
            WriteLog(L"INFO", L"Registered F4SE lifecycle message listener.");
        else WriteLog(L"WARN", L"Could not register F4SE lifecycle message listener.");
    } else WriteLog(L"WARN", L"F4SE messaging interface unavailable; lifecycle events disabled.");

    g_running.store(true);
    g_worker = CreateThread(nullptr, 0, WorkerProc, nullptr, 0, nullptr);
    if (!g_worker) {
        g_running.store(false);
        WriteLog(L"ERROR", L"Failed to start diagnostics worker; Win32=" + std::to_wstring(GetLastError()));
        return false;
    }
    return true;
}
