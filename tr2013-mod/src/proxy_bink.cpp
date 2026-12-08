// GENERATED from the original binkw32.dll export table (77 exports).
// The game loads binkw32.dll from its own folder; this proxy forwards every call to
// binkw32_original.dll, except BinkOpen, which goes through the intro-skip logic.
#include "common.h"

static const char* kBinkExports[77] = {
    "_BinkBufferBlit@12",
    "_BinkBufferCheckWinPos@12",
    "_BinkBufferClear@8",
    "_BinkBufferClose@4",
    "_BinkBufferGetDescription@4",
    "_BinkBufferGetError@0",
    "_BinkBufferLock@4",
    "_BinkBufferOpen@16",
    "_BinkBufferSetDirectDraw@8",
    "_BinkBufferSetHWND@8",
    "_BinkBufferSetOffset@12",
    "_BinkBufferSetResolution@12",
    "_BinkBufferSetScale@12",
    "_BinkBufferUnlock@4",
    "_BinkCheckCursor@20",
    "_BinkClose@4",
    "_BinkCloseTrack@4",
    "_BinkControlBackgroundIO@8",
    "_BinkControlPlatformFeatures@8",
    "_BinkCopyToBuffer@28",
    "_BinkCopyToBufferRect@44",
    "_BinkDDSurfaceType@4",
    "_BinkDX8SurfaceType@4",
    "_BinkDX9SurfaceType@4",
    "_BinkDoFrame@4",
    "_BinkDoFrameAsync@12",
    "_BinkDoFrameAsyncWait@8",
    "_BinkDoFramePlane@8",
    "_BinkFreeGlobals@0",
    "_BinkGetError@0",
    "_BinkGetFrameBuffersInfo@8",
    "_BinkGetKeyFrame@12",
    "_BinkGetPalette@4",
    "_BinkGetPlatformInfo@8",
    "_BinkGetRealtime@12",
    "_BinkGetRects@8",
    "_BinkGetSummary@8",
    "_BinkGetTrackData@8",
    "_BinkGetTrackID@8",
    "_BinkGetTrackMaxSize@8",
    "_BinkGetTrackType@8",
    "_BinkGoto@12",
    "_BinkIsSoftwareCursor@8",
    "_BinkLogoAddress@0",
    "_BinkNextFrame@4",
    "_BinkOpen@8",
    "_BinkOpenDirectSound@4",
    "_BinkOpenMiles@4",
    "_BinkOpenTrack@8",
    "_BinkOpenWaveOut@4",
    "_BinkOpenWithOptions@12",
    "_BinkOpenXAudio2@4",
    "_BinkPause@8",
    "_BinkRegisterFrameBuffers@8",
    "_BinkRequestStopAsyncThread@4",
    "_BinkRestoreCursor@4",
    "_BinkService@4",
    "_BinkSetError@4",
    "_BinkSetFileOffset@8",
    "_BinkSetFrameRate@8",
    "_BinkSetIO@4",
    "_BinkSetIOSize@4",
    "_BinkSetMemory@8",
    "_BinkSetPan@12",
    "_BinkSetSimulate@4",
    "_BinkSetSoundOnOff@8",
    "_BinkSetSoundSystem@8",
    "_BinkSetSoundTrack@8",
    "_BinkSetSpeakerVolumes@20",
    "_BinkSetVideoOnOff@8",
    "_BinkSetVolume@12",
    "_BinkSetWillLoop@8",
    "_BinkShouldSkip@4",
    "_BinkStartAsyncThread@8",
    "_BinkWait@4",
    "_BinkWaitStopAsyncThread@4",
    "_RADTimerRead@0",
};

extern "C" FARPROC g_bink[77] = {};

bool ProxyInit() {
    HMODULE real = LoadLibraryW((g_gameDir + L"binkw32_original.dll").c_str());
    if (!real) return false;
    for (int i = 0; i < 77; i++) g_bink[i] = GetProcAddress(real, kBinkExports[i]);
    return true;
}

void* BinkOpenReal(const void* name, unsigned int flags) {
    typedef void*(__stdcall* Fn)(const void*, unsigned int);
    return ((Fn)g_bink[45])(name, flags);
}

// stdcall with an N-byte dummy arg so the symbol is _bstub_i@N (the .def needs decorated targets to keep the @N export names)
template <int N> struct StubArgs { char b[N]; };
#define STUB(i, n) extern "C" __declspec(naked) void __stdcall bstub_##i(StubArgs<n>) { __asm { jmp dword ptr [g_bink + i * 4] } }
#define STUB0(i) extern "C" __declspec(naked) void __stdcall bstub_##i() { __asm { jmp dword ptr [g_bink + i * 4] } }
STUB(0, 12)
STUB(1, 12)
STUB(2, 8)
STUB(3, 4)
STUB(4, 4)
STUB0(5)
STUB(6, 4)
STUB(7, 16)
STUB(8, 8)
STUB(9, 8)
STUB(10, 12)
STUB(11, 12)
STUB(12, 12)
STUB(13, 4)
STUB(14, 20)
STUB(15, 4)
STUB(16, 4)
STUB(17, 8)
STUB(18, 8)
STUB(19, 28)
STUB(20, 44)
STUB(21, 4)
STUB(22, 4)
STUB(23, 4)
STUB(24, 4)
STUB(25, 12)
STUB(26, 8)
STUB(27, 8)
STUB0(28)
STUB0(29)
STUB(30, 8)
STUB(31, 12)
STUB(32, 4)
STUB(33, 8)
STUB(34, 12)
STUB(35, 8)
STUB(36, 8)
STUB(37, 8)
STUB(38, 8)
STUB(39, 8)
STUB(40, 8)
STUB(41, 12)
STUB(42, 8)
STUB0(43)
STUB(44, 4)
STUB(46, 4)
STUB(47, 4)
STUB(48, 8)
STUB(49, 4)
STUB(50, 12)
STUB(51, 4)
STUB(52, 8)
STUB(53, 8)
STUB(54, 4)
STUB(55, 4)
STUB(56, 4)
STUB(57, 4)
STUB(58, 8)
STUB(59, 8)
STUB(60, 4)
STUB(61, 4)
STUB(62, 8)
STUB(63, 12)
STUB(64, 4)
STUB(65, 8)
STUB(66, 8)
STUB(67, 8)
STUB(68, 20)
STUB(69, 8)
STUB(70, 12)
STUB(71, 8)
STUB(72, 4)
STUB(73, 8)
STUB(74, 4)
STUB(75, 4)
STUB0(76)
