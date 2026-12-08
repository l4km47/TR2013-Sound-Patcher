// Developer tool: "find out what writes to this address".
// Set [Research] WatchAddress (runtime address, hex) in TR2013Mod.ini while the game runs.
// A hardware write-breakpoint (DR0) is armed on every game thread; each distinct instruction
// that writes the address is logged once, with the value and nearby return addresses.
#include "common.h"
#include <tlhelp32.h>
#include <mutex>
#include <map>

struct Hit { uint32_t eip; uint32_t stack[4]; };
static constexpr int kMaxHits = 256;
static Hit g_hits[kMaxHits];
static std::atomic<int> g_hitCount{0};
static std::atomic<uint32_t> g_watchAddr{0};
static uint32_t g_watchSize = 4;
static std::map<uint32_t, int> g_seen;        // eip -> times logged (background thread only)

static bool InGameCode(uint32_t a) {
    auto* dos = (IMAGE_DOS_HEADER*)GameBase();
    auto* nt = (IMAGE_NT_HEADERS*)(GameBase() + dos->e_lfanew);
    return a >= GameBase() && a < GameBase() + nt->OptionalHeader.SizeOfImage;
}
static uint32_t ToVa(uint32_t a) { return InGameCode(a) ? (uint32_t)(a - GameBase() + 0x400000) : a; }

static LONG CALLBACK Veh(EXCEPTION_POINTERS* ep) {
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* c = ep->ContextRecord;
    if (!(c->Dr6 & 1)) return EXCEPTION_CONTINUE_SEARCH;
    int i = g_hitCount.load();
    if (i < kMaxHits) {
        Hit& h = g_hits[i];
        h.eip = c->Eip;                      // instruction AFTER the write
        int n = 0;
        uint32_t* sp = (uint32_t*)c->Esp;
        for (int k = 0; k < 64 && n < 4; k++) {
            uint32_t v;
            __try { v = sp[k]; } __except (EXCEPTION_EXECUTE_HANDLER) { break; }
            if (InGameCode(v)) h.stack[n++] = v;
        }
        for (; n < 4; n++) h.stack[n] = 0;
        g_hitCount.store(i + 1);
    }
    c->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void ArmAllThreads(uint32_t addr, uint32_t size) {
    DWORD lenBits = size == 1 ? 0 : size == 2 ? 1 : 3;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 te{sizeof(te)};
    DWORD pid = GetCurrentProcessId(), self = GetCurrentThreadId();
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == self) continue;
        HANDLE t = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
        if (!t) continue;
        if (SuspendThread(t) != (DWORD)-1) {
            CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(t, &ctx)) {
                if (addr) {
                    ctx.Dr0 = addr;
                    ctx.Dr7 = (ctx.Dr7 & ~0x000F0003u) | 1u | (1u << 16) | (lenBits << 18);  // L0, write, len
                } else {
                    ctx.Dr0 = 0;
                    ctx.Dr7 &= ~0x000F0003u;
                }
                SetThreadContext(t, &ctx);
            }
            ResumeThread(t);
        }
        CloseHandle(t);
    }
    CloseHandle(snap);
}

static uint32_t SafeRead32(uint32_t addr) {
    uint32_t v = 0;
    __try { v = *(volatile uint32_t*)(uintptr_t)addr; } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return v;
}

void ResearchInit() {
    AddVectoredExceptionHandler(1, Veh);
}

void ResearchPoll() {
    static ULONGLONG nextCheck = 0, nextRearm = 0;
    ULONGLONG now = GetTickCount64();
    if (now >= nextCheck) {
        nextCheck = now + 1000;
        std::wstring ini = g_gameDir + L"TR2013Mod.ini";
        wchar_t buf[64];
        GetPrivateProfileStringW(L"Research", L"WatchAddress", L"0", buf, 64, ini.c_str());
        uint32_t addr = wcstoul(buf, nullptr, 16);
        uint32_t size = GetPrivateProfileIntW(L"Research", L"WatchSize", 4, ini.c_str());
        if (size != 1 && size != 2) size = 4;
        if (addr != g_watchAddr.load() || size != g_watchSize) {
            g_watchAddr = addr;
            g_watchSize = size;
            g_seen.clear();
            g_hitCount = 0;
            ArmAllThreads(addr, size);
            Log(addr ? "Research: watching writes to 0x%08X (%u bytes)" : "Research: watch off", addr, size);
            nextRearm = now + 2000;
        }
    }
    if (g_watchAddr && now >= nextRearm) {     // catch threads created since the last arm
        nextRearm = now + 2000;
        ArmAllThreads(g_watchAddr, g_watchSize);
    }
    int n = g_hitCount.load();
    for (int i = 0; i < n; i++) {
        const Hit& h = g_hits[i];
        int& count = g_seen[h.eip];
        if (count++ == 0) {
            uint32_t value = SafeRead32(g_watchAddr.load());
            Log("Research: write by code before VA 0x%08X  value now %u (0x%08X / %f)  callers: %08X %08X %08X %08X",
                ToVa(h.eip), value, value, *(float*)&value,
                ToVa(h.stack[0]), ToVa(h.stack[1]), ToVa(h.stack[2]), ToVa(h.stack[3]));
        }
    }
    g_hitCount = 0;
}
