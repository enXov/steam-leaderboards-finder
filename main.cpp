#include <windows.h>

// ============================================================
// Export forwarding: choose between linker and runtime methods
//
// The forwarding files are generated at CMake configure time
// by tools/extract_exports.py, which extracts the exports
// of the DLL passed via DLL_SOURCE. Their outputs are published
// under fixed names in the build tree ("exports/proxy_exports*"),
// so this file never needs changes when a new DLL type is used.
// ============================================================
#ifdef PROXY_RUNTIME
    // Runtime forwarding: LoadLibrary + GetProcAddress + thunks
    #include "exports/proxy_exports_runtime.h"
#elif defined(_MSC_VER)
    // Linker forwarding: MSVC pragma directives (default)
    // Simple and clean, works for most applications
    #include "exports/proxy_exports.h"
#endif
    // MinGW-w64 builds: exports are forwarded through proxy_exports.def,
    // passed directly to GNU ld (see CMakeLists.txt) - nothing to include.

#include "src/leaderboard_finder.h"

// Background thread — fallback safety net only
DWORD WINAPI Payload(LPVOID lpParam) {
    LeaderboardFinder::Run();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved) {
    switch (dwReason) {
        case DLL_PROCESS_ATTACH: {
            DisableThreadLibraryCalls(hModule);

            // Runtime forwarding: load the original DLL and resolve function pointers
            // This MUST happen before any forwarded export is called
            #ifdef PROXY_RUNTIME
            if (!LoadOriginalDLL()) {
                // Critical: if we can't load the original DLL, the process will crash
                // when any forwarded function is called (NULL function pointer)
                return FALSE;
            }
            #endif

            // Hook SteamInternal_FindOrCreateUserInterface SYNCHRONOUSLY
            // This must happen before SteamAPI_Init so we catch ISteamUserStats creation
            LeaderboardFinder::EarlyInit(hModule);

            // Background thread as fallback safety net
            HANDLE hThread = CreateThread(NULL, 0, Payload, NULL, 0, NULL);
            if (hThread != NULL) {
                CloseHandle(hThread);
            }
            break;
        }
        case DLL_PROCESS_DETACH:
            break;
    }
    return TRUE;
}
