#include "common.h"
#include <algorithm>

// Supported build: Steam v1.01 build 9573671 (TombRaider.exe sha256 F36B8DD2...618F5)
static constexpr DWORD kTimeDateStamp = 0x632CE0FA;
static constexpr DWORD kSizeOfImage   = 0x024C2000;

static const std::vector<Patch> kSoundFix = {
    {"FMOD output AUTODETECT -> DSOUND", 0x6d774c, {0x6a, 0x00}, {0x6a, 0x06}},
    {"setSpeakerMode(stereo)",           0x6d7772, {0xff, 0x75, 0xfc}, {0x6a, 0x02, 0x90}},
    {"stored speaker mode = stereo",     0x6d7780, {0x8b, 0x45, 0xfc}, {0x6a, 0x02, 0x58}},
    {"logged speaker mode = stereo",     0x6d780f, {0xff, 0x75, 0xfc}, {0x6a, 0x02, 0x90}},
};

static const std::vector<Patch> kSkipLauncher = {
    // cmovne ecx, esi -> mov ecx, esi   (forces the "-nolauncher" flag on)
    {"-nolauncher flag always on", 0x53d4bd, {0x0f, 0x45, 0xce}, {0x8b, 0xce, 0x90}},
};

static const std::vector<Patch> kNoMouseSmoothing = {
    {"smoothing getter returns 0", 0xcefb70, {0x8a, 0x81, 0xe1, 0x04, 0x00, 0x00}, {0x32, 0xc0, 0x90, 0x90, 0x90, 0x90}},
    {"smoothing check #1 -> off",  0xcf076e, {0x74, 0x18}, {0xeb, 0x18}},
    {"smoothing check #2 -> off",  0xcf188d, {0x74, 0x32}, {0xeb, 0x32}},
    {"smoothing check #3 -> off",  0xcf1974, {0x74, 0x25}, {0xeb, 0x25}},
};

bool BuildCheck() {
    auto* dos = (IMAGE_DOS_HEADER*)GameBase();
    auto* nt = (IMAGE_NT_HEADERS*)(GameBase() + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage) {
        Log("Build check FAILED: timestamp 0x%08X size 0x%08X (expected 0x%08X / 0x%08X)",
            nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage, kTimeDateStamp, kSizeOfImage);
        return false;
    }
    for (auto* g : {&kSoundFix, &kSkipLauncher, &kNoMouseSmoothing}) {
        if (!GroupIsKnown(*g)) {
            Log("Build check FAILED: unexpected bytes at a patch site");
            return false;
        }
    }
    Log("Build check OK (Steam v1.01 build 9573671), image base 0x%08X", (unsigned)GameBase());
    return true;
}

void ApplyFeatures() {
    if (g_cfg.soundFix)         ApplyPatchGroup(kSoundFix, true, "Sound fix (FMOD DirectSound + stereo)");
    else                        ApplyPatchGroup(kSoundFix, false, "Sound fix (FMOD DirectSound + stereo)");
    if (g_cfg.skipLauncher)     ApplyPatchGroup(kSkipLauncher, true, "Skip launcher");
    if (g_cfg.noMouseSmoothing) ApplyPatchGroup(kNoMouseSmoothing, true, "Mouse smoothing off");
}

void SetMouseSmoothingOff(bool off) {
    if (ApplyPatchGroup(kNoMouseSmoothing, off, "Mouse smoothing off")) {
        g_cfg.noMouseSmoothing = off;
        ConfigSaveFeature("NoMouseSmoothing", off);
        Toast(off ? "Mouse smoothing: OFF (direct mouse)" : "Mouse smoothing: game setting");
    }
}

// ---------------------------------------------------------------- intro movies
void* BinkOpenReal(const void* name, unsigned int flags);   // proxy_bink.cpp

static std::string MovieName(const void* p) {
    if (!p) return "";
    const char* c = (const char*)p;
    std::string out;
    if (c[0] && c[1] == 0) {                     // UTF-16 path (the game passes flag 0x4000)
        for (const wchar_t* w = (const wchar_t*)p; *w && out.size() < 512; w++)
            out.push_back(*w < 128 ? (char)*w : '?');
    } else {
        out.assign(c, strnlen(c, 512));
    }
    return out;
}

// Exported as binkw32.dll!_BinkOpen@8 (see binkw32.def).
extern "C" void* __stdcall Proxy_BinkOpen(const void* name, unsigned int flags) {
    if (g_supported) {
        std::string full = MovieName(name);
        std::string lower = full;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        bool skip = false;
        if (g_cfg.skipIntros)
            for (const auto& s : g_cfg.skipMovies)
                if (lower.find(s) != std::string::npos) { skip = true; break; }
        if (g_cfg.logMovies) Log("Movie: %s%s", full.c_str(), skip ? "   -> SKIPPED" : "");
        if (skip) return nullptr;   // the game treats this as "movie not available" and moves on
    }
    return BinkOpenReal(name, flags);
}

void InstallBinkHook() {
    Log("Intro skip: %s, %zu skip rules, movie logging %s", g_cfg.skipIntros ? "on" : "off",
        g_cfg.skipMovies.size(), g_cfg.logMovies ? "on" : "off");
}
