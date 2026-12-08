#include "common.h"
#include <mutex>
#include <deque>

// Cheats are hooks (hooks.cpp) that check g_cfg at runtime, plus optional byte patches.
// A cheat is available when its hook is installed and its patch sites match this build.
static std::vector<Cheat> g_cheats;
static std::mutex g_cheatMutex;

std::vector<Cheat>& Cheats() { return g_cheats; }

void CheatsInit() {
    g_cheats = {
        {"InfiniteAmmo",       "Infinite ammo",         &g_cfg.infiniteAmmo,     &g_cfg.keyInfiniteAmmo,     {}, &g_hookAmmo},
        {"NoReload",           "No reload",             &g_cfg.noReload,         &g_cfg.keyNoReload,         {}, &g_hookClip},
        {"GodMode",            "God mode",              &g_cfg.godMode,          &g_cfg.keyGodMode,          {}, &g_hookHealth},
        {"UnlimitedSalvageXP", "Unlimited salvage + free skills", &g_cfg.unlimitedSalvage, &g_cfg.keyUnlimitedSalvage,
         {{"skill points never spent", 0x9a40cc, {0x2B, 0x47, 0x04}, {0x90, 0x90, 0x90}}}, &g_hookAmmo},
    };
    for (auto& c : g_cheats) {
        bool patchesOk = c.patches.empty() || GroupIsKnown(c.patches);
        c.available = patchesOk && (!c.hookReady || *c.hookReady);
        if (c.available && !c.patches.empty()) ApplyPatchGroup(c.patches, *c.enabled, c.label);
        Log("Cheat %-22s %s%s", c.label, c.available ? "ready" : "not located yet",
            (c.available && *c.enabled) ? " (ON from ini)" : "");
    }
}

void CheatToggle(size_t index) {
    std::lock_guard<std::mutex> lock(g_cheatMutex);
    if (index >= g_cheats.size()) return;
    Cheat& c = g_cheats[index];
    if (!c.available) {
        Toast(std::string(c.label) + ": not available yet");
        return;
    }
    bool want = !*c.enabled;
    if (c.patches.empty() || ApplyPatchGroup(c.patches, want, c.label)) {
        *c.enabled = want;
        ConfigSaveCheats();
        Toast(std::string(c.label) + (want ? ": ON" : ": OFF"));
    } else {
        Toast(std::string(c.label) + ": failed (see log)");
    }
}

// ---------------------------------------------------------------- toasts
struct ToastItem { std::string text; ULONGLONG until; };
static std::deque<ToastItem> g_toasts;
static std::mutex g_toastMutex;

void Toast(const std::string& msg) {
    std::lock_guard<std::mutex> lock(g_toastMutex);
    g_toasts.push_back({msg, GetTickCount64() + 2500});
    while (g_toasts.size() > 4) g_toasts.pop_front();
}

std::vector<std::string> ActiveToasts() {
    std::lock_guard<std::mutex> lock(g_toastMutex);
    ULONGLONG now = GetTickCount64();
    while (!g_toasts.empty() && g_toasts.front().until < now) g_toasts.pop_front();
    std::vector<std::string> out;
    for (auto& t : g_toasts) out.push_back(t.text);
    return out;
}
