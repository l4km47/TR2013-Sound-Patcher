#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <atomic>

#define MOD_NAME    "TR2013 Mod"
#define MOD_VERSION "1.1.0"

// ---------------------------------------------------------------- log.cpp
void LogInit(const std::wstring& path);
void Log(const char* fmt, ...);

// ---------------------------------------------------------------- config.cpp
struct Config {
    // [Features]
    bool soundFix = true;
    bool skipLauncher = true;
    bool noMouseSmoothing = true;
    bool skipIntros = true;
    bool logMovies = true;
    bool overlay = true;
    // [Intro]
    std::vector<std::string> skipMovies;   // lower-case substrings of movie names
    // [Cheats]
    bool infiniteAmmo = false;
    bool noReload = false;
    bool godMode = false;
    bool unlimitedSalvage = false;
    // [Hotkeys] virtual-key codes
    int keyMenu = VK_INSERT;
    int keyInfiniteAmmo = VK_F5;
    int keyNoReload = VK_F6;
    int keyGodMode = VK_F7;
    int keyUnlimitedSalvage = VK_F8;
    // [Overlay]
    bool showHud = true;
    float uiScale = 1.25f;
    int menuX = -1, menuY = -1;    // saved menu position, -1 = top-right default
};
extern Config g_cfg;
extern std::wstring g_gameDir;   // with trailing backslash
void ConfigLoad();
void ConfigSaveCheats();          // writes [Cheats] + [Overlay] ShowHud
void ConfigSaveMenuPos();
void ConfigSaveFeature(const char* key, bool value);
void ConfigWriteDefaultsIfMissing();

// ---------------------------------------------------------------- patch.cpp
struct Patch {
    const char* name;
    uint32_t va;                    // address in the original image (base 0x400000)
    std::vector<uint8_t> orig;
    std::vector<uint8_t> repl;
};
enum class PatchState { Original, Patched, Unknown };
uintptr_t GameBase();
uint8_t* VaToPtr(uint32_t va);
PatchState GetPatchState(const Patch& p);
bool WriteCode(void* dst, const void* src, size_t n);
bool ApplyPatch(const Patch& p, bool enable);   // enable=true -> repl, false -> orig
bool ApplyPatchGroup(const std::vector<Patch>& group, bool enable, const char* groupName);
bool GroupIsKnown(const std::vector<Patch>& group);
// Finds a byte pattern like "8B 45 ?? 89" in the game's code section. Returns VA or 0.
uint32_t FindPattern(const char* pattern);

// ---------------------------------------------------------------- features.cpp
bool BuildCheck();           // true if this is the supported TombRaider.exe build
void ApplyFeatures();
void InstallBinkHook();
void SetMouseSmoothingOff(bool off);
extern bool g_supported;     // build check passed

// ---------------------------------------------------------------- cheats.cpp
struct Cheat {
    const char* id;          // ini key
    const char* label;
    bool* enabled;           // points into g_cfg
    int* hotkey;
    std::vector<Patch> patches;   // byte patches toggled with the cheat (may be empty)
    bool* hookReady = nullptr;    // hook the cheat relies on (installed once, gated by *enabled)
    bool available = false;
};
std::vector<Cheat>& Cheats();
void CheatsInit();                    // resolve patches, apply saved states
void CheatToggle(size_t index);       // flip + apply + save + toast
void Toast(const std::string& msg);
std::vector<std::string> ActiveToasts();

// ---------------------------------------------------------------- hooks.cpp
extern bool g_hookAmmo, g_hookClip, g_hookHealth;
void HooksInstall();        // gameplay detours for the cheats (behaviour follows g_cfg flags)
void InputHooksInstall();   // keeps the game from reading input / moving the cursor while the menu is open

// ---------------------------------------------------------------- overlay.cpp
extern std::atomic<bool> g_menuOpen;
extern std::atomic<int> g_menuSel;
void OverlayThread();
int MenuItemCount();
void MenuActivate(int index, int dir);  // dir: 0 = toggle, -1/+1 = left/right

// ---------------------------------------------------------------- research.cpp
void ResearchInit();       // hardware-breakpoint "what writes" logger, driven by ini
void ResearchPoll();       // called from the background thread
