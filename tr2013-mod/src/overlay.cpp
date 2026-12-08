// In-game overlay: hooks IDXGISwapChain::Present / ResizeBuffers through the vtable and draws
// a Dear ImGui HUD + menu. Input for the menu is read with GetAsyncKeyState (the game uses raw
// input), and WM_INPUT is held back from the game while the menu is open.
#include "common.h"
#include <d3d11.h>
#include <dxgi.h>
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

std::atomic<bool> g_menuOpen{false};
std::atomic<int> g_menuSel{0};

typedef HRESULT(__stdcall* Present_t)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT(__stdcall* ResizeBuffers_t)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
static Present_t g_oPresent = nullptr;
static ResizeBuffers_t g_oResize = nullptr;

static bool g_imguiReady = false;
static ID3D11Device* g_dev = nullptr;
static ID3D11DeviceContext* g_ctx = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static HWND g_hwnd = nullptr;
static WNDPROC g_oWndProc = nullptr;
static bool g_menuWasOpen = false;
static RECT g_savedClip{};
static bool g_haveSavedClip = false;
static ImVec2 g_menuPosAtOpen, g_menuPosLive;

// ---------------------------------------------------------------- menu model
// 0..3 cheats, 4 mouse smoothing, 5 HUD, 6 close
int MenuItemCount() { return (int)Cheats().size() + 3; }

void MenuActivate(int index, int /*dir*/) {
    int nCheats = (int)Cheats().size();
    if (index < nCheats) CheatToggle(index);
    else if (index == nCheats) SetMouseSmoothingOff(!g_cfg.noMouseSmoothing);
    else if (index == nCheats + 1) { g_cfg.showHud = !g_cfg.showHud; ConfigSaveCheats(); }
    else g_menuOpen = false;
}

static const char* KeyName(int vk) {
    static char buf[32];
    if (vk >= VK_F1 && vk <= VK_F24) { sprintf_s(buf, "F%d", vk - VK_F1 + 1); return buf; }
    UINT sc = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    if (vk == VK_INSERT || vk == VK_DELETE || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT)
        sc |= 0x100;
    if (!GetKeyNameTextA((LONG)(sc << 16), buf, sizeof(buf))) sprintf_s(buf, "0x%02X", vk);
    return buf;
}

// ---------------------------------------------------------------- drawing
static void DrawOverlay() {
    ImGuiIO& io = ImGui::GetIO();
    auto toasts = ActiveToasts();
    auto& cheats = Cheats();

    bool anyCheat = false;
    for (auto& c : cheats) anyCheat |= (c.available && *c.enabled);

    if ((g_cfg.showHud && anyCheat) || !toasts.empty()) {
        ImGui::SetNextWindowPos(ImVec2(12, 12));
        ImGui::SetNextWindowBgAlpha(0.45f);
        ImGui::Begin("##hud", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
        if (g_cfg.showHud && anyCheat) {
            for (auto& c : cheats)
                if (c.available && *c.enabled) ImGui::TextColored(ImVec4(0.4f, 1, 0.4f, 1), "%s", c.label);
        }
        for (auto& t : toasts) ImGui::TextColored(ImVec4(1, 0.85f, 0.3f, 1), "%s", t.c_str());
        ImGui::End();
    }

    if (!g_menuOpen) return;

    // Top-right by default; the user can drag it, and a dragged position is saved to the ini.
    const float pad = 20.0f;
    bool custom = g_cfg.menuX >= 0 && g_cfg.menuY >= 0 &&
                  g_cfg.menuX < io.DisplaySize.x - 60 && g_cfg.menuY < io.DisplaySize.y - 40;
    ImVec2 pos = custom ? ImVec2((float)g_cfg.menuX, (float)g_cfg.menuY) : ImVec2(io.DisplaySize.x - pad, pad);
    ImVec2 pivot = custom ? ImVec2(0, 0) : ImVec2(1, 0);
    ImGui::SetNextWindowPos(pos, ImGuiCond_Appearing, pivot);
    ImGui::SetNextWindowBgAlpha(0.88f);
    ImGui::Begin(MOD_NAME " v" MOD_VERSION, nullptr,
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    if (ImGui::IsWindowAppearing()) g_menuPosAtOpen = ImGui::GetWindowPos();
    g_menuPosLive = ImGui::GetWindowPos();

    int sel = g_menuSel;
    int row = 0;
    const float keyCol = 330 * g_cfg.uiScale;
    auto marker = [&]() {
        ImGui::TextColored(ImVec4(1, 0.85f, 0.3f, 1), row == sel ? ">" : " ");
        ImGui::SameLine();
    };

    ImGui::TextDisabled("Cheats (single-player only)");
    for (auto& ch : cheats) {
        marker();
        ImGui::BeginDisabled(!ch.available);
        bool v = ch.available && *ch.enabled;
        char label[96];
        sprintf_s(label, "%s##%s", ch.label, ch.id);
        if (ImGui::Checkbox(label, &v)) { g_menuSel = row; MenuActivate(row, 0); }
        ImGui::EndDisabled();
        ImGui::SameLine(keyCol);
        if (ch.available) ImGui::TextDisabled("%s", KeyName(*ch.hotkey));
        else ImGui::TextDisabled("not available");
        row++;
    }
    ImGui::Separator();
    ImGui::TextDisabled("Options");
    {
        marker();
        bool v = g_cfg.noMouseSmoothing;
        if (ImGui::Checkbox("Mouse smoothing off", &v)) { g_menuSel = row; MenuActivate(row, 0); }
        row++;
        marker();
        v = g_cfg.showHud;
        if (ImGui::Checkbox("Show active cheats on screen", &v)) { g_menuSel = row; MenuActivate(row, 0); }
        row++;
    }
    ImGui::Separator();
    marker();
    if (ImGui::Button("Close")) g_menuOpen = false;
    row++;
    ImGui::SameLine();
    if (ImGui::Button("Move to top-right")) {
        g_cfg.menuX = g_cfg.menuY = -1;
        ConfigSaveMenuPos();
        ImGui::SetWindowPos(ImVec2(io.DisplaySize.x - pad - ImGui::GetWindowWidth(), pad));
        g_menuPosAtOpen = g_menuPosLive = ImGui::GetWindowPos();
    }
    ImGui::TextDisabled("Always on: sound fix %s, skip launcher %s, skip intros %s",
                        g_cfg.soundFix ? "yes" : "no", g_cfg.skipLauncher ? "yes" : "no",
                        g_cfg.skipIntros ? "yes" : "no");
    ImGui::TextDisabled("Mouse: click / drag title   Keys: Up/Down + Enter   %s or Esc: close",
                        KeyName(g_cfg.keyMenu));
    ImGui::End();
}

// Called on the render thread when the menu opens or closes.
static void OnMenuToggled(bool open) {
    if (open) {
        // Let the cursor move over the whole game window (the game may have clipped it).
        g_haveSavedClip = GetClipCursor(&g_savedClip) != FALSE;
        RECT rc;
        if (g_hwnd && GetClientRect(g_hwnd, &rc)) {
            POINT tl{rc.left, rc.top}, br{rc.right, rc.bottom};
            ClientToScreen(g_hwnd, &tl);
            ClientToScreen(g_hwnd, &br);
            RECT scr{tl.x, tl.y, br.x, br.y};
            ClipCursor(&scr);
            POINT cur;
            GetCursorPos(&cur);
            if (!PtInRect(&scr, cur)) SetCursorPos((tl.x + br.x) / 2, (tl.y + br.y) / 2);
        }
    } else {
        ClipCursor(g_haveSavedClip ? &g_savedClip : nullptr);
        float dx = g_menuPosLive.x - g_menuPosAtOpen.x, dy = g_menuPosLive.y - g_menuPosAtOpen.y;
        if (dx * dx + dy * dy > 4.0f) {      // the user dragged it: remember where
            g_cfg.menuX = (int)g_menuPosLive.x;
            g_cfg.menuY = (int)g_menuPosLive.y;
            ConfigSaveMenuPos();
        }
    }
}

static void FeedMouse() {
    ImGuiIO& io = ImGui::GetIO();
    POINT p;
    if (GetCursorPos(&p) && ScreenToClient(g_hwnd, &p)) io.AddMousePosEvent((float)p.x, (float)p.y);
    io.AddMouseButtonEvent(0, (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
    io.AddMouseButtonEvent(1, (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
}

// ---------------------------------------------------------------- D3D hooks
static void CreateRtv(IDXGISwapChain* sc) {
    ID3D11Texture2D* bb = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return;
    D3D11_TEXTURE2D_DESC td;
    bb->GetDesc(&td);
    D3D11_RENDER_TARGET_VIEW_DESC rd{};
    rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    rd.Format = td.Format;
    if (td.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS) rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    if (td.Format == DXGI_FORMAT_B8G8R8A8_TYPELESS) rd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    g_dev->CreateRenderTargetView(bb, &rd, &g_rtv);
    bb->Release();
}

static LRESULT CALLBACK HookWndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (g_menuOpen) {
        // Keep the game from moving the camera / Lara or reacting to clicks while the menu is open.
        bool mouse = msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST;
        bool keys = msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_CHAR;
        if (msg == WM_INPUT || mouse || keys) return DefWindowProcW(h, msg, w, l);
        if (msg == WM_SETCURSOR) { SetCursor(nullptr); return TRUE; }   // ImGui draws the cursor
    }
    return CallWindowProcW(g_oWndProc, h, msg, w, l);
}

static bool InitImGui(IDXGISwapChain* sc) {
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void**)&g_dev))) return false;
    g_dev->GetImmediateContext(&g_ctx);
    DXGI_SWAP_CHAIN_DESC sd;
    sc->GetDesc(&sd);
    g_hwnd = sd.OutputWindow;

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange | ImGuiConfigFlags_NoKeyboard;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.FontGlobalScale = g_cfg.uiScale;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().ScaleAllSizes(g_cfg.uiScale);
    ImGui::GetStyle().WindowRounding = 6.0f;
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    g_oWndProc = (WNDPROC)SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, (LONG_PTR)HookWndProc);
    Log("Overlay: ready (%ux%u, window %p)", sd.BufferDesc.Width, sd.BufferDesc.Height, g_hwnd);
    Toast(MOD_NAME " loaded - press " + std::string(KeyName(g_cfg.keyMenu)) + " for menu");
    return true;
}

static HRESULT __stdcall Hook_Present(IDXGISwapChain* sc, UINT sync, UINT flags) {
    if (!g_imguiReady) g_imguiReady = InitImGui(sc);
    if (g_imguiReady) {
        if (!g_rtv) CreateRtv(sc);
        if (g_rtv) {
            ImGuiIO& io = ImGui::GetIO();
            bool open = g_menuOpen;
            if (open != g_menuWasOpen) { OnMenuToggled(open); g_menuWasOpen = open; }
            if (open) io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
            else io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
            io.MouseDrawCursor = open;
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            if (open) FeedMouse();
            ImGui::NewFrame();
            DrawOverlay();
            ImGui::Render();
            ImDrawData* dd = ImGui::GetDrawData();
            if (dd->CmdListsCount > 0) {
                ID3D11RenderTargetView* oldRtv = nullptr;
                ID3D11DepthStencilView* oldDsv = nullptr;
                g_ctx->OMGetRenderTargets(1, &oldRtv, &oldDsv);
                g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
                ImGui_ImplDX11_RenderDrawData(dd);
                g_ctx->OMSetRenderTargets(1, &oldRtv, oldDsv);
                if (oldRtv) oldRtv->Release();
                if (oldDsv) oldDsv->Release();
            }
        }
    }
    return g_oPresent(sc, sync, flags);
}

static HRESULT __stdcall Hook_ResizeBuffers(IDXGISwapChain* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT fl) {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    return g_oResize(sc, n, w, h, f, fl);
}

static bool HookSwapChainVtable() {
    WNDCLASSEXW wc{sizeof(wc), CS_CLASSDC, DefWindowProcW, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr,
                   nullptr, nullptr, L"TR2013ModDummy", nullptr};
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr,
                              wc.hInstance, nullptr);
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    IDXGISwapChain* sc = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                               D3D11_SDK_VERSION, &sd, &sc, &dev, nullptr, &ctx);
    bool ok = false;
    if (SUCCEEDED(hr)) {
        void** vt = *(void***)sc;
        g_oPresent = (Present_t)vt[8];
        g_oResize = (ResizeBuffers_t)vt[13];
        void* p = (void*)&Hook_Present;
        void* r = (void*)&Hook_ResizeBuffers;
        ok = WriteCode(&vt[8], &p, sizeof(p)) && WriteCode(&vt[13], &r, sizeof(r));
        sc->Release(); ctx->Release(); dev->Release();
    }
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    Log(ok ? "Overlay: Present hook installed" : "Overlay: hook FAILED (hr=0x%08X)", hr);
    return ok;
}

// ---------------------------------------------------------------- background thread
static bool GameIsForeground() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

static bool Pressed(int vk) {
    static bool down[256];
    if (vk <= 0 || vk > 255) return false;
    bool now = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool edge = now && !down[vk];
    down[vk] = now;
    return edge;
}

void OverlayThread() {
    bool hooked = false;
    ULONGLONG start = GetTickCount64();
    for (;;) {
        if (g_cfg.overlay && !hooked && GetModuleHandleW(L"d3d11.dll") && GetTickCount64() - start > 1500) {
            hooked = true;   // try once
            HookSwapChainVtable();
        }
        if (g_supported && GameIsForeground()) {
            auto& cheats = Cheats();
            if (Pressed(g_cfg.keyMenu)) g_menuOpen = !g_menuOpen;
            for (size_t i = 0; i < cheats.size(); i++)
                if (Pressed(*cheats[i].hotkey)) CheatToggle(i);
            if (g_menuOpen) {
                int n = MenuItemCount();
                if (Pressed(VK_UP))   g_menuSel = (g_menuSel + n - 1) % n;
                if (Pressed(VK_DOWN)) g_menuSel = (g_menuSel + 1) % n;
                if (Pressed(VK_RETURN) || Pressed(VK_SPACE)) MenuActivate(g_menuSel, 0);
                if (Pressed(VK_LEFT))  MenuActivate(g_menuSel, -1);
                if (Pressed(VK_RIGHT)) MenuActivate(g_menuSel, +1);
                if (Pressed(VK_ESCAPE)) g_menuOpen = false;
            } else {
                // keep edge state fresh so a key held while opening the menu doesn't fire
                Pressed(VK_UP); Pressed(VK_DOWN); Pressed(VK_RETURN); Pressed(VK_SPACE);
                Pressed(VK_LEFT); Pressed(VK_RIGHT); Pressed(VK_ESCAPE);
            }
        }
        ResearchPoll();
        Sleep(15);
    }
}
