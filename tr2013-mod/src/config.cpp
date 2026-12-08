#include "common.h"
#include <algorithm>
#include <sstream>

Config g_cfg;
std::wstring g_gameDir;

static std::wstring IniPath() { return g_gameDir + L"TR2013Mod.ini"; }

static bool ReadBool(const wchar_t* sec, const wchar_t* key, bool def) {
    return GetPrivateProfileIntW(sec, key, def ? 1 : 0, IniPath().c_str()) != 0;
}
static int ReadInt(const wchar_t* sec, const wchar_t* key, int def) {
    wchar_t buf[64];
    GetPrivateProfileStringW(sec, key, L"", buf, 64, IniPath().c_str());
    if (!buf[0]) return def;
    return (int)wcstol(buf, nullptr, 0);   // accepts 0x.. hex or decimal
}
static std::string ReadStr(const wchar_t* sec, const wchar_t* key, const wchar_t* def) {
    wchar_t buf[2048];
    GetPrivateProfileStringW(sec, key, def, buf, 2048, IniPath().c_str());
    char out[2048];
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, out, sizeof(out), nullptr, nullptr);
    return out;
}
static void WriteBool(const wchar_t* sec, const wchar_t* key, bool v) {
    WritePrivateProfileStringW(sec, key, v ? L"1" : L"0", IniPath().c_str());
}

void ConfigLoad() {
    Config& c = g_cfg;
    c.soundFix         = ReadBool(L"Features", L"SoundFix", c.soundFix);
    c.skipLauncher     = ReadBool(L"Features", L"SkipLauncher", c.skipLauncher);
    c.noMouseSmoothing = ReadBool(L"Features", L"NoMouseSmoothing", c.noMouseSmoothing);
    c.skipIntros       = ReadBool(L"Features", L"SkipIntros", c.skipIntros);
    c.logMovies        = ReadBool(L"Features", L"LogMovies", c.logMovies);
    c.overlay          = ReadBool(L"Features", L"Overlay", c.overlay);

    c.skipMovies.clear();
    std::string list = ReadStr(L"Intro", L"SkipMovies", L"");
    std::stringstream ss(list);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item.erase(0, item.find_first_not_of(" \t"));
        item.erase(item.find_last_not_of(" \t") + 1);
        std::transform(item.begin(), item.end(), item.begin(), ::tolower);
        if (!item.empty()) c.skipMovies.push_back(item);
    }

    c.infiniteAmmo     = ReadBool(L"Cheats", L"InfiniteAmmo", c.infiniteAmmo);
    c.noReload         = ReadBool(L"Cheats", L"NoReload", c.noReload);
    c.godMode          = ReadBool(L"Cheats", L"GodMode", c.godMode);
    c.unlimitedSalvage = ReadBool(L"Cheats", L"UnlimitedSalvageXP", c.unlimitedSalvage);

    c.keyMenu             = ReadInt(L"Hotkeys", L"Menu", c.keyMenu);
    c.keyInfiniteAmmo     = ReadInt(L"Hotkeys", L"InfiniteAmmo", c.keyInfiniteAmmo);
    c.keyNoReload         = ReadInt(L"Hotkeys", L"NoReload", c.keyNoReload);
    c.keyGodMode          = ReadInt(L"Hotkeys", L"GodMode", c.keyGodMode);
    c.keyUnlimitedSalvage = ReadInt(L"Hotkeys", L"UnlimitedSalvageXP", c.keyUnlimitedSalvage);

    c.showHud = ReadBool(L"Overlay", L"ShowHud", c.showHud);
    c.uiScale = ReadInt(L"Overlay", L"ScalePercent", (int)(c.uiScale * 100)) / 100.0f;
    if (c.uiScale < 0.5f || c.uiScale > 4.0f) c.uiScale = 1.25f;
    c.menuX = ReadInt(L"Overlay", L"MenuX", -1);
    c.menuY = ReadInt(L"Overlay", L"MenuY", -1);
}

void ConfigSaveCheats() {
    WriteBool(L"Cheats", L"InfiniteAmmo", g_cfg.infiniteAmmo);
    WriteBool(L"Cheats", L"NoReload", g_cfg.noReload);
    WriteBool(L"Cheats", L"GodMode", g_cfg.godMode);
    WriteBool(L"Cheats", L"UnlimitedSalvageXP", g_cfg.unlimitedSalvage);
    WriteBool(L"Overlay", L"ShowHud", g_cfg.showHud);
}

void ConfigSaveMenuPos() {
    wchar_t buf[32];
    swprintf_s(buf, L"%d", g_cfg.menuX);
    WritePrivateProfileStringW(L"Overlay", L"MenuX", buf, IniPath().c_str());
    swprintf_s(buf, L"%d", g_cfg.menuY);
    WritePrivateProfileStringW(L"Overlay", L"MenuY", buf, IniPath().c_str());
}

void ConfigSaveFeature(const char* key, bool value) {
    wchar_t wkey[64];
    MultiByteToWideChar(CP_UTF8, 0, key, -1, wkey, 64);
    WriteBool(L"Features", wkey, value);
}

void ConfigWriteDefaultsIfMissing() {
    if (GetFileAttributesW(IniPath().c_str()) != INVALID_FILE_ATTRIBUTES) return;
    const char* text =
        "; TR2013 Mod settings. 1 = on, 0 = off. Changes in the in-game menu (INSERT) are saved here.\r\n"
        "[Features]\r\n"
        "SoundFix=1\r\n"
        "SkipLauncher=1\r\n"
        "NoMouseSmoothing=1\r\n"
        "SkipIntros=1\r\n"
        "LogMovies=1\r\n"
        "Overlay=1\r\n"
        "\r\n"
        "[Intro]\r\n"
        "; Comma-separated parts of movie names to skip (see TR2013Mod.log for names the game opens)\r\n"
        "SkipMovies=\r\n"
        "\r\n"
        "[Cheats]\r\n"
        "; Single-player only. Toggle in game with the hotkeys below.\r\n"
        "InfiniteAmmo=0\r\n"
        "NoReload=0\r\n"
        "GodMode=0\r\n"
        "UnlimitedSalvageXP=0\r\n"
        "\r\n"
        "[Hotkeys]\r\n"
        "; Windows virtual-key codes: 0x2D=INSERT, 0x74=F5, 0x75=F6, 0x76=F7, 0x77=F8\r\n"
        "Menu=0x2D\r\n"
        "InfiniteAmmo=0x74\r\n"
        "NoReload=0x75\r\n"
        "GodMode=0x76\r\n"
        "UnlimitedSalvageXP=0x77\r\n"
        "\r\n"
        "[Overlay]\r\n"
        "ShowHud=1\r\n"
        "ScalePercent=125\r\n"
        "\r\n"
        "[Research]\r\n"
        "; Developer use: hex address to watch for writes (0 = off). Results go to TR2013Mod.log.\r\n"
        "WatchAddress=0\r\n"
        "WatchSize=4\r\n";
    HANDLE h = CreateFileW(IniPath().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w;
    WriteFile(h, text, (DWORD)strlen(text), &w, nullptr);
    CloseHandle(h);
}
