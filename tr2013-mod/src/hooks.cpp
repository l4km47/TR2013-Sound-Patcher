// Gameplay hooks for the cheats, plus game-side input blocking while the mod menu is open.
//
// Found in TombRaider.exe (Steam v1.01 build 9573671, addresses at image base 0x400000):
//   0x875610  Inventory::RemoveAmmo(this=inventory, const uint32_t* itemId, short amount)  thiscall, ret 8
//             Used for every shot (amount 1) and for spending salvage on upgrades
//             (salvage is the inventory item "Ammo/Salvage", id stored in 0x236FA84).
//   0x83ac7f  dec dword [esi+0A4h] in the weapon fire function: one round out of the magazine.
//             esi = weapon, [ebp-10h] = owning character instance.
//   0x5c17c0  HealthComponent::AdjustHealth(this, int delta, bool, int*, bool)  thiscall, ret 10h
//             health at +0x18, max at +0x1C, owning instance at +0x10.
//   0x9a40cc  sub eax,[edi+4] in PlayerProfile::BuySkill: skill points -= cost  (patched in cheats.cpp)
//
// "Is this Lara" uses the game's own test: instance flags (+94) & 0x400 (player-controlled),
// then instance+168 -> +20 = player object, and player+0x2DC4 == 0 (local player).
// Every hook checks it, so enemies are never affected.
#include "common.h"

static uint32_t g_salvageIdVa = 0x236FA84;

static uintptr_t g_retRemoveAmmo = 0;   // 0x875616
static uintptr_t g_retAdjustHealth = 0; // 0x5c17c5

bool g_hookAmmo = false, g_hookClip = false, g_hookHealth = false;

static bool IsLocalPlayerInstance(uintptr_t inst) {
    __try {
        if (!inst) return false;
        if ((*(const uint16_t*)(inst + 94) & 0x400) == 0) return false;
        uintptr_t ctl = *(const uintptr_t*)(inst + 168);
        if (!ctl) return false;
        uintptr_t player = *(const uintptr_t*)(ctl + 20);
        if (!player) return false;
        return *(const uint32_t*)(player + 0x2DC4) == 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// ---------------------------------------------------------------- decision helpers (cdecl)
extern "C" int __cdecl Mod_RemoveAmmoSkip(uintptr_t inventory, const uint32_t* item) {
    if (!g_cfg.infiniteAmmo && !g_cfg.unlimitedSalvage) return 0;
    __try {
        if (!inventory || !item) return 0;
        if (!IsLocalPlayerInstance(*(const uintptr_t*)(inventory + 16))) return 0;
        bool salvage = *item == *(const uint32_t*)VaToPtr(g_salvageIdVa);
        return salvage ? (g_cfg.unlimitedSalvage ? 1 : 0) : (g_cfg.infiniteAmmo ? 1 : 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

extern "C" int __cdecl Mod_KeepMagazine(uintptr_t ownerInstance) {
    return (g_cfg.noReload && IsLocalPlayerInstance(ownerInstance)) ? 1 : 0;
}

extern "C" int __cdecl Mod_BlockDamage(uintptr_t healthComponent, int delta) {
    if (!g_cfg.godMode || delta >= 0) return 0;
    __try {
        return IsLocalPlayerInstance(*(const uintptr_t*)(healthComponent + 16)) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// ---------------------------------------------------------------- naked detours
// pushad = 32 bytes, so after it the return address is at [esp+32] and stack args follow.
extern "C" __declspec(naked) void Hook_RemoveAmmo() {
    __asm {
        pushad
        push dword ptr [esp + 36]       // item id pointer (arg 1)
        push ecx                        // inventory (this)
        call Mod_RemoveAmmoSkip
        add esp, 8
        test eax, eax
        popad                           // does not change flags
        jnz skip
        push ebp                        // original prologue (6 bytes we overwrote)
        mov ebp, esp
        sub esp, 14h
        jmp dword ptr [g_retRemoveAmmo]
    skip:
        ret 8
    }
}

// Called (not jumped to) from 0x83ac7f in place of "dec dword [esi+0A4h]"; ebp is the caller's frame.
extern "C" __declspec(naked) void Hook_MagazineDec() {
    __asm {
        pushad
        push dword ptr [ebp - 10h]      // owning character instance
        call Mod_KeepMagazine
        add esp, 4
        test eax, eax
        popad
        jnz keep
        dec dword ptr [esi + 0A4h]
    keep:
        ret
    }
}

extern "C" __declspec(naked) void Hook_AdjustHealth() {
    __asm {
        pushad
        push dword ptr [esp + 36]       // delta (arg 1)
        push ecx                        // health component (this)
        call Mod_BlockDamage
        add esp, 8
        test eax, eax
        popad
        jz original
        mov dword ptr [esp + 4], 0      // damage -> 0
    original:
        push ebp                        // original prologue (5 bytes we overwrote)
        mov ebp, esp
        push ebx
        push esi
        jmp dword ptr [g_retAdjustHealth]
    }
}

// ---------------------------------------------------------------- install helpers
static bool BytesAre(uint32_t va, const std::vector<uint8_t>& expect) {
    return memcmp(VaToPtr(va), expect.data(), expect.size()) == 0;
}

// Writes "E8/E9 rel32" + NOPs over `len` bytes at va, after checking the original bytes.
static bool WriteBranch(const char* name, uint32_t va, const std::vector<uint8_t>& orig, void* target, bool isCall) {
    uint8_t* at = VaToPtr(va);
    if (!BytesAre(va, orig)) {
        // Already hooked by us (e.g. DLL re-init) counts as fine; anything else is a mismatch.
        int32_t rel = (int32_t)((uintptr_t)target - ((uintptr_t)at + 5));
        if (at[0] == (isCall ? 0xE8 : 0xE9) && memcmp(at + 1, &rel, 4) == 0) return true;
        Log("Hook %s @0x%08X: unexpected bytes, not installed", name, va);
        return false;
    }
    std::vector<uint8_t> code(orig.size(), 0x90);
    code[0] = isCall ? 0xE8 : 0xE9;
    int32_t rel = (int32_t)((uintptr_t)target - ((uintptr_t)at + 5));
    memcpy(&code[1], &rel, 4);
    bool ok = WriteCode(at, code.data(), code.size());
    Log("Hook %s @0x%08X: %s", name, va, ok ? "installed" : "write FAILED");
    return ok;
}

void HooksInstall() {
    g_retRemoveAmmo = (uintptr_t)VaToPtr(0x875616);
    g_retAdjustHealth = (uintptr_t)VaToPtr(0x5c17c5);
    g_hookAmmo = WriteBranch("RemoveAmmo", 0x875610, {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14},
                             (void*)&Hook_RemoveAmmo, false);
    g_hookClip = WriteBranch("MagazineDec", 0x83ac7f, {0xFF, 0x8E, 0xA4, 0x00, 0x00, 0x00},
                             (void*)&Hook_MagazineDec, true);
    g_hookHealth = WriteBranch("AdjustHealth", 0x5c17c0, {0x55, 0x8B, 0xEC, 0x53, 0x56},
                               (void*)&Hook_AdjustHealth, false);
}

// ---------------------------------------------------------------- game input blocking (IAT)
// While the menu is open the game must not move/clip the cursor or see keys/mouse buttons.
// Only the game's own import slots are replaced, so the mod's calls still reach user32.
static decltype(&SetCursorPos) o_SetCursorPos;
static decltype(&SetPhysicalCursorPos) o_SetPhysicalCursorPos;
static decltype(&ClipCursor) o_ClipCursor;
static decltype(&GetCursorPos) o_GetCursorPos;
static decltype(&GetAsyncKeyState) o_GetAsyncKeyState;
static decltype(&GetKeyState) o_GetKeyState;
static POINT g_frozenCursor{};

static BOOL WINAPI My_SetCursorPos(int x, int y) { return g_menuOpen ? TRUE : o_SetCursorPos(x, y); }
static BOOL WINAPI My_SetPhysicalCursorPos(int x, int y) { return g_menuOpen ? TRUE : o_SetPhysicalCursorPos(x, y); }
static BOOL WINAPI My_ClipCursor(const RECT* r) { return g_menuOpen ? TRUE : o_ClipCursor(r); }
static BOOL WINAPI My_GetCursorPos(LPPOINT p) {
    if (g_menuOpen && p) { *p = g_frozenCursor; return TRUE; }
    BOOL ok = o_GetCursorPos(p);
    if (ok && p) g_frozenCursor = *p;
    return ok;
}
static SHORT WINAPI My_GetAsyncKeyState(int vk) { return g_menuOpen ? 0 : o_GetAsyncKeyState(vk); }
static SHORT WINAPI My_GetKeyState(int vk) { return g_menuOpen ? 0 : o_GetKeyState(vk); }

template <class T>
static bool PatchIat(uint32_t slotVa, T hook, T* orig, const char* name) {
    void** slot = (void**)VaToPtr(slotVa);
    void* real = GetProcAddress(GetModuleHandleW(L"user32.dll"), name);
    if (!real) return false;
    if (*slot != real) {
        Log("IAT %s @0x%08X: slot does not point to user32 (%p), skipped", name, slotVa, *slot);
        return false;
    }
    *orig = (T)real;
    void* h = (void*)hook;
    return WriteCode(slot, &h, sizeof(h));
}

void InputHooksInstall() {
    int n = 0;
    n += PatchIat(0xd55678, &My_SetCursorPos, &o_SetCursorPos, "SetCursorPos");
    n += PatchIat(0xd5559c, &My_SetPhysicalCursorPos, &o_SetPhysicalCursorPos, "SetPhysicalCursorPos");
    n += PatchIat(0xd55684, &My_ClipCursor, &o_ClipCursor, "ClipCursor");
    n += PatchIat(0xd55688, &My_GetCursorPos, &o_GetCursorPos, "GetCursorPos");
    n += PatchIat(0xd556ec, &My_GetAsyncKeyState, &o_GetAsyncKeyState, "GetAsyncKeyState");
    n += PatchIat(0xd555ac, &My_GetKeyState, &o_GetKeyState, "GetKeyState");
    Log("Input hooks: %d of 6 installed", n);
}
