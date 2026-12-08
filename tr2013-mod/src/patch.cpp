#include "common.h"

static constexpr uint32_t kImageBase = 0x400000;

uintptr_t GameBase() {
    static uintptr_t base = (uintptr_t)GetModuleHandleW(nullptr);
    return base;
}

uint8_t* VaToPtr(uint32_t va) {
    return (uint8_t*)(GameBase() + (va - kImageBase));
}

PatchState GetPatchState(const Patch& p) {
    const uint8_t* cur = VaToPtr(p.va);
    if (memcmp(cur, p.orig.data(), p.orig.size()) == 0) return PatchState::Original;
    if (memcmp(cur, p.repl.data(), p.repl.size()) == 0) return PatchState::Patched;
    return PatchState::Unknown;
}

bool WriteCode(void* dst, const void* src, size_t n) {
    DWORD old;
    if (!VirtualProtect(dst, n, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(dst, src, n);
    VirtualProtect(dst, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), dst, n);
    return true;
}

bool ApplyPatch(const Patch& p, bool enable) {
    PatchState s = GetPatchState(p);
    if (s == PatchState::Unknown) {
        Log("  ! %s @0x%08X: unexpected bytes, not touched", p.name, p.va);
        return false;
    }
    if ((s == PatchState::Patched) == enable) return true;  // already in wanted state
    const auto& bytes = enable ? p.repl : p.orig;
    return WriteCode(VaToPtr(p.va), bytes.data(), bytes.size());
}

bool GroupIsKnown(const std::vector<Patch>& group) {
    for (const auto& p : group)
        if (GetPatchState(p) == PatchState::Unknown) return false;
    return !group.empty();
}

bool ApplyPatchGroup(const std::vector<Patch>& group, bool enable, const char* groupName) {
    if (!GroupIsKnown(group)) {
        Log("%s: patch sites don't match, skipped", groupName);
        return false;
    }
    bool ok = true;
    for (const auto& p : group) ok &= ApplyPatch(p, enable);
    Log("%s: %s%s", groupName, enable ? "ON" : "off", ok ? "" : " (with errors)");
    return ok;
}

uint32_t FindPattern(const char* pattern) {
    // Parse "AA BB ?? CC"
    std::vector<int> pat;
    for (const char* s = pattern; *s;) {
        if (*s == ' ') { s++; continue; }
        if (*s == '?') { pat.push_back(-1); s++; if (*s == '?') s++; continue; }
        pat.push_back((int)strtoul(std::string(s, 2).c_str(), nullptr, 16));
        s += 2;
    }
    auto* dos = (IMAGE_DOS_HEADER*)GameBase();
    auto* nt = (IMAGE_NT_HEADERS*)(GameBase() + dos->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const uint8_t* start = (const uint8_t*)(GameBase() + sec->VirtualAddress);
        size_t size = sec->Misc.VirtualSize;
        for (size_t off = 0; off + pat.size() <= size; off++) {
            size_t k = 0;
            while (k < pat.size() && (pat[k] < 0 || start[off + k] == pat[k])) k++;
            if (k == pat.size())
                return (uint32_t)(sec->VirtualAddress + off + kImageBase);
        }
    }
    return 0;
}
