// The mod is a proxy binkw32.dll: Steam starts the game with "prefer System32 images", so a
// proxy of a Windows DLL (version.dll, winmm.dll...) is ignored. binkw32.dll exists only in the
// game folder, so the game always loads this file. The real one is binkw32_original.dll.
#include "common.h"

bool ProxyInit();
bool g_supported = false;

static DWORD WINAPI BackgroundThread(LPVOID) {
    OverlayThread();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(module);

    // binkw32_original.dll sits next to this DLL (the game folder).
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(module, self, MAX_PATH);
    std::wstring selfPath = self;
    g_gameDir = selfPath.substr(0, selfPath.find_last_of(L"\\/") + 1);
    if (!ProxyInit()) {
        MessageBoxW(nullptr, L"binkw32_original.dll is missing next to binkw32.dll.\n"
                    L"Reinstall the TR2013 mod or run Steam \"Verify integrity of game files\".",
                    L"TR2013 Mod", MB_ICONERROR);
        return FALSE;
    }

    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    const wchar_t* exeName = wcsrchr(exe, L'\\');
    exeName = exeName ? exeName + 1 : exe;
    if (_wcsicmp(exeName, L"TombRaider.exe") != 0) return TRUE;   // some other program: proxy only

    ConfigWriteDefaultsIfMissing();
    LogInit(g_gameDir + L"TR2013Mod.log");
    Log(MOD_NAME " v" MOD_VERSION " loaded into %ls", exe);
    ConfigLoad();

    g_supported = BuildCheck();
    if (g_supported) {
        ApplyFeatures();
        InstallBinkHook();
        HooksInstall();
        if (g_cfg.overlay) InputHooksInstall();
        CheatsInit();
        ResearchInit();
        CreateThread(nullptr, 0, BackgroundThread, nullptr, 0, nullptr);
    } else {
        Log("Unsupported game build: mod disabled, game runs unmodified.");
    }
    return TRUE;
}
