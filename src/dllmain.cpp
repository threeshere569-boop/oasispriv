#include <windows.h>
#include <string>
#include "oasis/logger.h"
#include "oasis/il2cpp.h"
#include "oasis/phase1b.h"

static HMODULE g_hThisModule = nullptr;
static HMODULE g_hRealVersion = nullptr; // real version.dll from System32

static std::wstring GetModuleDirectory(HMODULE hModule) {
    wchar_t path[MAX_PATH] = {0};
    GetModuleFileNameW(hModule, path, MAX_PATH);
    std::wstring p(path);
    size_t slash = p.find_last_of(L"/\\");
    if (slash != std::wstring::npos) return p.substr(0, slash);
    return L".";
}

static bool IsRecRoomExe() {
    wchar_t exePath[MAX_PATH] = {0};
    DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (len == 0) return false;
    std::wstring path(exePath);
    size_t slash = path.find_last_of(L"/\\");
    std::wstring name = (slash != std::wstring::npos) ? path.substr(slash + 1) : path;
    return (name == L"RecRoom.exe" || name == L"recroom.exe");
}

static std::wstring GameAssemblyPath() {
    return GetModuleDirectory(g_hThisModule) + L"\\GameAssembly.dll";
}

static DWORD WINAPI ProbeWorker(LPVOID lpParam);

// ---- version.dll thunks ----
// All 17 exports from C:\Windows\System32\version.dll (confirmed in file via PE parsing).
// Ordinals: 1-17. We do NOT use .def forwarding (could resolve back to our proxy DLL).
// Instead, we load the real version.dll from System32 at runtime and forward calls.
// Internal functions are renamed (Oasis_*) to avoid conflicting with winver.h
// declarations (which windows.h pulls in). Linker export pragmas map the real
// names to our internal functions with the correct ordinals.

// Function-pointer typedefs matching winver.h exactly.
typedef DWORD (WINAPI *GetFileVersionInfoA_t)(LPCSTR, DWORD, DWORD, LPVOID);
typedef DWORD (WINAPI *GetFileVersionInfoByHandle_t)(DWORD, DWORD, DWORD, LPVOID);
typedef DWORD (WINAPI *GetFileVersionInfoExA_t)(DWORD, LPCSTR, DWORD, DWORD, LPVOID, PDWORD);
typedef DWORD (WINAPI *GetFileVersionInfoExW_t)(DWORD, LPCWSTR, DWORD, DWORD, LPVOID, PDWORD);
typedef DWORD (WINAPI *GetFileVersionInfoSizeA_t)(LPCSTR, PDWORD);
typedef DWORD (WINAPI *GetFileVersionInfoSizeExA_t)(DWORD, LPCSTR, PDWORD, PDWORD);
typedef DWORD (WINAPI *GetFileVersionInfoSizeExW_t)(DWORD, LPCWSTR, PDWORD, PDWORD);
typedef DWORD (WINAPI *GetFileVersionInfoSizeW_t)(LPCWSTR, PDWORD);
typedef DWORD (WINAPI *GetFileVersionInfoW_t)(LPCWSTR, DWORD, DWORD, LPVOID);
typedef DWORD (WINAPI *VerFindFileA_t)(DWORD, LPCSTR, LPCSTR, LPCSTR, LPSTR, PUINT);
typedef DWORD (WINAPI *VerFindFileW_t)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, PUINT);
typedef DWORD (WINAPI *VerInstallFileA_t)(DWORD, LPCSTR, LPCSTR, LPCSTR, LPCSTR, LPSTR, PUINT);
typedef DWORD (WINAPI *VerInstallFileW_t)(DWORD, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, PUINT);
typedef DWORD (WINAPI *VerLanguageNameA_t)(DWORD, LPSTR, DWORD);
typedef DWORD (WINAPI *VerLanguageNameW_t)(DWORD, LPWSTR, DWORD);
typedef BOOL  (WINAPI *VerQueryValueA_t)(LPCVOID, LPCSTR, LPVOID*, PUINT);
typedef BOOL  (WINAPI *VerQueryValueW_t)(LPCVOID, LPCWSTR, LPVOID*, PUINT);

static GetFileVersionInfoA_t        pGetFileVersionInfoA        = nullptr;
static GetFileVersionInfoByHandle_t pGetFileVersionInfoByHandle = nullptr;
static GetFileVersionInfoExA_t      pGetFileVersionInfoExA      = nullptr;
static GetFileVersionInfoExW_t      pGetFileVersionInfoExW      = nullptr;
static GetFileVersionInfoSizeA_t    pGetFileVersionInfoSizeA    = nullptr;
static GetFileVersionInfoSizeExA_t  pGetFileVersionInfoSizeExA  = nullptr;
static GetFileVersionInfoSizeExW_t  pGetFileVersionInfoSizeExW  = nullptr;
static GetFileVersionInfoSizeW_t    pGetFileVersionInfoSizeW    = nullptr;
static GetFileVersionInfoW_t        pGetFileVersionInfoW        = nullptr;
static VerFindFileA_t               pVerFindFileA               = nullptr;
static VerFindFileW_t               pVerFindFileW               = nullptr;
static VerInstallFileA_t            pVerInstallFileA            = nullptr;
static VerInstallFileW_t            pVerInstallFileW            = nullptr;
static VerLanguageNameA_t           pVerLanguageNameA           = nullptr;
static VerLanguageNameW_t           pVerLanguageNameW           = nullptr;
static VerQueryValueA_t             pVerQueryValueA             = nullptr;
static VerQueryValueW_t             pVerQueryValueW             = nullptr;

static bool LoadRealVersionDll() {
    if (g_hRealVersion) return true;

    wchar_t sysDir[MAX_PATH] = {0};
    GetSystemDirectoryW(sysDir, MAX_PATH);
    std::wstring realPath = sysDir;
    realPath += L"\\version.dll";

    g_hRealVersion = LoadLibraryW(realPath.c_str());
    if (!g_hRealVersion) {
        Logger::Log("ERROR", "Failed to load real version.dll from %ls", realPath.c_str());
        return false;
    }
    Logger::Log("INFO", "Loaded real version.dll from %ls", realPath.c_str());

    pGetFileVersionInfoA        = reinterpret_cast<GetFileVersionInfoA_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoA"));
    pGetFileVersionInfoByHandle = reinterpret_cast<GetFileVersionInfoByHandle_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoByHandle"));
    pGetFileVersionInfoExA      = reinterpret_cast<GetFileVersionInfoExA_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoExA"));
    pGetFileVersionInfoExW      = reinterpret_cast<GetFileVersionInfoExW_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoExW"));
    pGetFileVersionInfoSizeA    = reinterpret_cast<GetFileVersionInfoSizeA_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoSizeA"));
    pGetFileVersionInfoSizeExA  = reinterpret_cast<GetFileVersionInfoSizeExA_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoSizeExA"));
    pGetFileVersionInfoSizeExW  = reinterpret_cast<GetFileVersionInfoSizeExW_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoSizeExW"));
    pGetFileVersionInfoSizeW    = reinterpret_cast<GetFileVersionInfoSizeW_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoSizeW"));
    pGetFileVersionInfoW        = reinterpret_cast<GetFileVersionInfoW_t>(GetProcAddress(g_hRealVersion, "GetFileVersionInfoW"));
    pVerFindFileA               = reinterpret_cast<VerFindFileA_t>(GetProcAddress(g_hRealVersion, "VerFindFileA"));
    pVerFindFileW               = reinterpret_cast<VerFindFileW_t>(GetProcAddress(g_hRealVersion, "VerFindFileW"));
    pVerInstallFileA            = reinterpret_cast<VerInstallFileA_t>(GetProcAddress(g_hRealVersion, "VerInstallFileA"));
    pVerInstallFileW            = reinterpret_cast<VerInstallFileW_t>(GetProcAddress(g_hRealVersion, "VerInstallFileW"));
    pVerLanguageNameA           = reinterpret_cast<VerLanguageNameA_t>(GetProcAddress(g_hRealVersion, "VerLanguageNameA"));
    pVerLanguageNameW           = reinterpret_cast<VerLanguageNameW_t>(GetProcAddress(g_hRealVersion, "VerLanguageNameW"));
    pVerQueryValueA             = reinterpret_cast<VerQueryValueA_t>(GetProcAddress(g_hRealVersion, "VerQueryValueA"));
    pVerQueryValueW             = reinterpret_cast<VerQueryValueW_t>(GetProcAddress(g_hRealVersion, "VerQueryValueW"));

    return true;
}

// Internal thunks (renamed to avoid winver.h name conflicts).
// Exported under real names via linker pragmas below with correct ordinals.
DWORD WINAPI Oasis_GetFileVersionInfoA(LPCSTR lpszFileName, DWORD dwHandle, DWORD dwLen, LPVOID lpData) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoA) return 0;
    return pGetFileVersionInfoA(lpszFileName, dwHandle, dwLen, lpData);
}

DWORD WINAPI Oasis_GetFileVersionInfoByHandle(DWORD dwHandle, DWORD dwLen, LPVOID lpData) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoByHandle) return 0;
    return pGetFileVersionInfoByHandle(dwHandle, dwLen, lpData);
}

DWORD WINAPI Oasis_GetFileVersionInfoExA(DWORD dwFlags, LPCSTR lpszFileName, DWORD dwHandle, DWORD dwLen, LPVOID lpData, PDWORD pdwHandle) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoExA) return 0;
    return pGetFileVersionInfoExA(dwFlags, lpszFileName, dwHandle, dwLen, lpData, pdwHandle);
}

DWORD WINAPI Oasis_GetFileVersionInfoExW(DWORD dwFlags, LPCWSTR lpszFileName, DWORD dwHandle, DWORD dwLen, LPVOID lpData, PDWORD pdwHandle) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoExW) return 0;
    return pGetFileVersionInfoExW(dwFlags, lpszFileName, dwHandle, dwLen, lpData, pdwHandle);
}

DWORD WINAPI Oasis_GetFileVersionInfoSizeA(LPCSTR lpszFileName, PDWORD lpdwHandle) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoSizeA) return 0;
    return pGetFileVersionInfoSizeA(lpszFileName, lpdwHandle);
}

DWORD WINAPI Oasis_GetFileVersionInfoSizeExA(DWORD dwFlags, LPCSTR lpszFileName, PDWORD lpdwHandle) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoSizeExA) return 0;
    return pGetFileVersionInfoSizeExA(dwFlags, lpszFileName, lpdwHandle);
}

DWORD WINAPI Oasis_GetFileVersionInfoSizeExW(DWORD dwFlags, LPCWSTR lpszFileName, PDWORD lpdwHandle) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoSizeExW) return 0;
    return pGetFileVersionInfoSizeExW(dwFlags, lpszFileName, lpdwHandle);
}

DWORD WINAPI Oasis_GetFileVersionInfoSizeW(LPCWSTR lpszFileName, PDWORD lpdwHandle) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoSizeW) return 0;
    return pGetFileVersionInfoSizeW(lpszFileName, lpdwHandle);
}

DWORD WINAPI Oasis_GetFileVersionInfoW(LPCWSTR lpszFileName, DWORD dwHandle, DWORD dwLen, LPVOID lpData) {
    LoadRealVersionDll();
    if (!pGetFileVersionInfoW) return 0;
    return pGetFileVersionInfoW(lpszFileName, dwHandle, dwLen, lpData);
}

DWORD WINAPI Oasis_VerFindFileA(DWORD uFlags, LPCSTR lpszFileName, LPCSTR lpszSearchPath, LPCSTR lpszDestPath, LPSTR lpszDestFile, PUINT puLen) {
    LoadRealVersionDll();
    if (!pVerFindFileA) return 0;
    return pVerFindFileA(uFlags, lpszFileName, lpszSearchPath, lpszDestPath, lpszDestFile, puLen);
}

DWORD WINAPI Oasis_VerFindFileW(DWORD uFlags, LPCWSTR lpszFileName, LPCWSTR lpszSearchPath, LPCWSTR lpszDestPath, LPWSTR lpszDestFile, PUINT puLen) {
    LoadRealVersionDll();
    if (!pVerFindFileW) return 0;
    return pVerFindFileW(uFlags, lpszFileName, lpszSearchPath, lpszDestPath, lpszDestFile, puLen);
}

DWORD WINAPI Oasis_VerInstallFileA(DWORD uFlags, LPCSTR lpszSrcFileName, LPCSTR lpszDestFileName, LPCSTR lpszSrcFilePath, LPCSTR lpszDestFilePath, LPSTR lpszCurFile, PUINT puLen) {
    LoadRealVersionDll();
    if (!pVerInstallFileA) return 0;
    return pVerInstallFileA(uFlags, lpszSrcFileName, lpszDestFileName, lpszSrcFilePath, lpszDestFilePath, lpszCurFile, puLen);
}

DWORD WINAPI Oasis_VerInstallFileW(DWORD uFlags, LPCWSTR lpszSrcFileName, LPCWSTR lpszDestFileName, LPCWSTR lpszSrcFilePath, LPCWSTR lpszDestFilePath, LPWSTR lpszCurFile, PUINT puLen) {
    LoadRealVersionDll();
    if (!pVerInstallFileW) return 0;
    return pVerInstallFileW(uFlags, lpszSrcFileName, lpszDestFileName, lpszSrcFilePath, lpszDestFilePath, lpszCurFile, puLen);
}

DWORD WINAPI Oasis_VerLanguageNameA(DWORD wLang, LPSTR lpBuffer, DWORD nSize) {
    LoadRealVersionDll();
    if (!pVerLanguageNameA) return 0;
    return pVerLanguageNameA(wLang, lpBuffer, nSize);
}

DWORD WINAPI Oasis_VerLanguageNameW(DWORD wLang, LPWSTR lpBuffer, DWORD nSize) {
    LoadRealVersionDll();
    if (!pVerLanguageNameW) return 0;
    return pVerLanguageNameW(wLang, lpBuffer, nSize);
}

BOOL WINAPI Oasis_VerQueryValueA(LPCVOID pBlock, LPCSTR lpszSubBlock, LPVOID* lplpBuffer, PUINT puLen) {
    LoadRealVersionDll();
    if (!pVerQueryValueA) return FALSE;
    return pVerQueryValueA(pBlock, lpszSubBlock, lplpBuffer, puLen);
}

BOOL WINAPI Oasis_VerQueryValueW(LPCVOID pBlock, LPCWSTR lpszSubBlock, LPVOID* lplpBuffer, PUINT puLen) {
    LoadRealVersionDll();
    if (!pVerQueryValueW) return FALSE;
    return pVerQueryValueW(pBlock, lpszSubBlock, lplpBuffer, puLen);
}

// Linker export pragmas: map real Windows API names to our internal thunks
// with the correct ordinals (confirmed from version.dll PE parsing).
#pragma comment(linker, "/EXPORT:GetFileVersionInfoA=Oasis_GetFileVersionInfoA,1")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoByHandle=Oasis_GetFileVersionInfoByHandle,2")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoExA=Oasis_GetFileVersionInfoExA,3")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoExW=Oasis_GetFileVersionInfoExW,4")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoSizeA=Oasis_GetFileVersionInfoSizeA,5")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoSizeExA=Oasis_GetFileVersionInfoSizeExA,6")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoSizeExW=Oasis_GetFileVersionInfoSizeExW,7")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoSizeW=Oasis_GetFileVersionInfoSizeW,8")
#pragma comment(linker, "/EXPORT:GetFileVersionInfoW=Oasis_GetFileVersionInfoW,9")
#pragma comment(linker, "/EXPORT:VerFindFileA=Oasis_VerFindFileA,10")
#pragma comment(linker, "/EXPORT:VerFindFileW=Oasis_VerFindFileW,11")
#pragma comment(linker, "/EXPORT:VerInstallFileA=Oasis_VerInstallFileA,12")
#pragma comment(linker, "/EXPORT:VerInstallFileW=Oasis_VerInstallFileW,13")
#pragma comment(linker, "/EXPORT:VerLanguageNameA=Oasis_VerLanguageNameA,14")
#pragma comment(linker, "/EXPORT:VerLanguageNameW=Oasis_VerLanguageNameW,15")
#pragma comment(linker, "/EXPORT:VerQueryValueA=Oasis_VerQueryValueA,16")
#pragma comment(linker, "/EXPORT:VerQueryValueW=Oasis_VerQueryValueW,17")

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    switch (ul_reason_for_call) {
    case DLL_PROCESS_ATTACH: {
        g_hThisModule = hModule;
        DisableThreadLibraryCalls(hModule);

        // Only start the worker if the host process is RecRoom.exe.
        // Otherwise, just act as a transparent version.dll proxy.
        if (!IsRecRoomExe()) {
            Logger::Log("INFO", "Host process is not RecRoom.exe - proxy only, no probe");
            // Still load real version.dll so thunks work.
            LoadRealVersionDll();
            break;
        }

        // Log proxy DLL load timestamp.
        std::wstring logPath = GetModuleDirectory(hModule) + L"\\oasis.log";
        Logger::Open(logPath);
        Logger::Log("INFO", "=== Oasis client patch Phase 1B (log-only, no patching) ===");
        Logger::Log("INFO", "Proxy DLL loaded (version.dll proxy) for RecRoom.exe");

        // Load the real version.dll from System32 so thunks work.
        LoadRealVersionDll();

        // Spawn worker: do NOT touch il2cpp from DllMain (VM may not be initialized).
        CreateThread(nullptr, 0, ProbeWorker, nullptr, 0, nullptr);
        break;
    }
    case DLL_PROCESS_DETACH:
        if (g_hRealVersion) FreeLibrary(g_hRealVersion);
        Logger::Log("INFO", "Proxy DLL unloading");
        Logger::Close();
        break;
    }
    return TRUE;
}

static DWORD WINAPI ProbeWorker(LPVOID lpParam) {
    (void)lpParam;

    Il2CppApi api;
    if (!il2cpp_load(api, GameAssemblyPath())) {
        Logger::Log("ERROR", "Failed to load GameAssembly.dll or resolve il2cpp exports");
        return 1;
    }

    // Step-by-step init wait with timestamps.
    if (!il2cpp_wait_for_ready(api, 120000, 1000)) {
        Logger::Log("ERROR", "il2cpp not ready within timeout");
        return 1;
    }

    void* attached = il2cpp_attach_thread(api);
    if (!attached) {
        Logger::Log("WARN", "il2cpp_thread_attach returned nullptr");
    }

    // Run the log-only Phase 1B probe.
    phase1b_run(api, g_hThisModule);

    return 0;
}
