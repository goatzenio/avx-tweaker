// AVX Tweaker - Win32 + DirectX11 host for the Dear ImGui UI
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <d3d11.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "app.h"
#include "sys.h"
#include "tunnel.h"
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>

// ---- Prism background pass
static ID3D11VertexShader*    g_tVS = nullptr;
static ID3D11PixelShader*     g_tPS = nullptr;
static ID3D11Buffer*          g_tCB = nullptr;
static ID3D11BlendState*      g_tBlend = nullptr;
static ID3D11RasterizerState* g_tRaster = nullptr;
// reduced-resolution target for the tunnel (the effect is soft, so it upscales cleanly)
static float                     g_tScale = 0.26f;  // Prism: 3.7 ms at 0.5 on an R5 340X; the glow is soft so 0.26 looks the same
static ID3D11Texture2D*          g_tTex = nullptr;
static ID3D11RenderTargetView*   g_tRTV = nullptr;
static ID3D11ShaderResourceView* g_tSRV = nullptr;
static UINT                      g_tW = 0, g_tH = 0;
static ID3D11VertexShader*       g_bVS = nullptr;
static ID3D11PixelShader*        g_bPS = nullptr;
static ID3D11SamplerState*       g_bSamp = nullptr;
static ID3D11BlendState*         g_tOpaque = nullptr;

static void ReleaseTunnelTarget()
{
    if (g_tSRV) { g_tSRV->Release(); g_tSRV = nullptr; }
    if (g_tRTV) { g_tRTV->Release(); g_tRTV = nullptr; }
    if (g_tTex) { g_tTex->Release(); g_tTex = nullptr; }
    g_tW = g_tH = 0;
}
static bool EnsureTunnelTarget(ID3D11Device* dev, UINT w, UINT h)
{
    if (g_tTex && g_tW == w && g_tH == h) return true;
    ReleaseTunnelTarget();
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(dev->CreateTexture2D(&td, nullptr, &g_tTex))) return false;
    dev->CreateRenderTargetView(g_tTex, nullptr, &g_tRTV);
    dev->CreateShaderResourceView(g_tTex, nullptr, &g_tSRV);
    g_tW = w; g_tH = h;
    return g_tRTV && g_tSRV;
}

static bool CreateTunnel(ID3D11Device* dev)
{
    {
        ID3DBlob *bv = nullptr, *bp = nullptr, *e = nullptr;
        size_t bl = strlen(kBlitHLSL);
        if (SUCCEEDED(D3DCompile(kBlitHLSL, bl, "blit", nullptr, nullptr, "VSBlit", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &bv, &e)) &&
            SUCCEEDED(D3DCompile(kBlitHLSL, bl, "blit", nullptr, nullptr, "PSBlit", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &bp, &e)))
        {
            dev->CreateVertexShader(bv->GetBufferPointer(), bv->GetBufferSize(), nullptr, &g_bVS);
            dev->CreatePixelShader(bp->GetBufferPointer(), bp->GetBufferSize(), nullptr, &g_bPS);
        }
        if (bv) bv->Release(); if (bp) bp->Release(); if (e) e->Release();
        D3D11_SAMPLER_DESC sd = {};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        dev->CreateSamplerState(&sd, &g_bSamp);
        D3D11_BLEND_DESC ob = {};
        ob.RenderTarget[0].BlendEnable = FALSE;
        ob.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        dev->CreateBlendState(&ob, &g_tOpaque);
    }
    ID3DBlob *vs = nullptr, *ps = nullptr, *err = nullptr;
    size_t len = strlen(kTunnelHLSL);
    if (FAILED(D3DCompile(kTunnelHLSL, len, "tunnel", nullptr, nullptr, "VSMain", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vs, &err)))
    { if (err) { OutputDebugStringA((const char*)err->GetBufferPointer()); err->Release(); } return false; }
    if (FAILED(D3DCompile(kTunnelHLSL, len, "tunnel", nullptr, nullptr, "PSMain", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &ps, &err)))
    { if (err) { OutputDebugStringA((const char*)err->GetBufferPointer()); err->Release(); } vs->Release(); return false; }
    dev->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_tVS);
    dev->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_tPS);
    vs->Release(); ps->Release();

    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(TunnelCB); bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    dev->CreateBuffer(&bd, nullptr, &g_tCB);

    D3D11_BLEND_DESC bl = {};                       // premultiplied alpha over the cleared background
    bl.RenderTarget[0].BlendEnable = TRUE;
    bl.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE; bl.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA; bl.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE; bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    dev->CreateBlendState(&bl, &g_tBlend);

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    dev->CreateRasterizerState(&rd, &g_tRaster);
    return g_tVS && g_tPS && g_tCB;
}

static void DrawTunnel(ID3D11Device* dev, ID3D11DeviceContext* ctx, ID3D11RenderTargetView* backRTV, float w, float h)
{
    if (!g_tVS) return;
    TunnelCB cb;
    App_FillTunnel(cb, w, h);
    bool low = g_bVS && g_bPS && g_tScale < 0.999f;
    UINT lw = (UINT)std::max(1.f, floorf(w * g_tScale)), lh = (UINT)std::max(1.f, floorf(h * g_tScale));
    float k = 1.f;
    if (low && EnsureTunnelTarget(dev, lw, lh))
    {
        // same picture in fewer pixels: every pixel-space quantity scales with the target
        k = (float)lw / w;
        cb.res[0] = (float)lw; cb.res[1] = (float)lh;
        cb.offset[0] *= k; cb.offset[1] *= k; cb.pxScale /= k;
    }
    else low = false;
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ctx->Map(g_tCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    memcpy(m.pData, &cb, sizeof(cb));
    ctx->Unmap(g_tCB, 0);
    const float bf[4] = { 0, 0, 0, 0 };
    ctx->RSSetState(g_tRaster);
    ctx->OMSetDepthStencilState(nullptr, 0);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(g_tVS, nullptr, 0);
    ctx->PSSetShader(g_tPS, nullptr, 0);
    ctx->PSSetConstantBuffers(0, 1, &g_tCB);
    if (low)
    {
        // pass 1: tunnel into the small target
        const float zero[4] = { 0, 0, 0, 0 };
        ctx->OMSetRenderTargets(1, &g_tRTV, nullptr);
        ctx->ClearRenderTargetView(g_tRTV, zero);
        D3D11_VIEWPORT vp = { 0, 0, (float)lw, (float)lh, 0, 1 };
        ctx->RSSetViewports(1, &vp);
        ctx->OMSetBlendState(g_tOpaque, bf, 0xffffffff);
        ctx->Draw(3, 0);
        // pass 2: filtered upscale onto the back buffer (premultiplied alpha)
        ctx->OMSetRenderTargets(1, &backRTV, nullptr);
        D3D11_VIEWPORT fvp = { 0, 0, w, h, 0, 1 };
        ctx->RSSetViewports(1, &fvp);
        ctx->OMSetBlendState(g_tBlend, bf, 0xffffffff);
        ctx->VSSetShader(g_bVS, nullptr, 0);
        ctx->PSSetShader(g_bPS, nullptr, 0);
        ctx->PSSetShaderResources(0, 1, &g_tSRV);
        ctx->PSSetSamplers(0, 1, &g_bSamp);
        ctx->Draw(3, 0);
        ID3D11ShaderResourceView* nul = nullptr;
        ctx->PSSetShaderResources(0, 1, &nul);
        return;
    }
    D3D11_VIEWPORT vp = { 0, 0, w, h, 0, 1 };
    ctx->RSSetViewports(1, &vp);
    ctx->OMSetBlendState(g_tBlend, bf, 0xffffffff);
    ctx->Draw(3, 0);
}


static ID3D11Device*           g_dev = nullptr;
static ID3D11DeviceContext*    g_ctx = nullptr;
static IDXGISwapChain*         g_swap = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static bool                    g_occluded = false;
static UINT                    g_resizeW = 0, g_resizeH = 0;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static void CreateRT()
{
    ID3D11Texture2D* back = nullptr;
    g_swap->GetBuffer(0, IID_PPV_ARGS(&back));
    if (back) { g_dev->CreateRenderTargetView(back, nullptr, &g_rtv); back->Release(); }
}
static void CleanupRT() { if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; } }

static bool CreateDevice(HWND hwnd)
{
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = 0;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; // flip model: no extra DWM copy, lower latency

    D3D_FEATURE_LEVEL fl;
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                               D3D11_SDK_VERSION, &sd, &g_swap, &g_dev, &fl, &g_ctx);
    if (hr == DXGI_ERROR_UNSUPPORTED)
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2,
                                           D3D11_SDK_VERSION, &sd, &g_swap, &g_dev, &fl, &g_ctx);
    if (hr != S_OK) return false;
    IDXGIDevice1* dx1 = nullptr;
    if (SUCCEEDED(g_dev->QueryInterface(__uuidof(IDXGIDevice1), (void**)&dx1))) { dx1->SetMaximumFrameLatency(1); dx1->Release(); }
    CreateRT();
    return true;
}

static void CleanupDevice()
{
    CleanupRT();
    if (g_swap) { g_swap->Release(); g_swap = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
}

// ---- frame rendering (shared by the main loop and the move/size modal loop)
static HWND g_hwnd = nullptr;
static bool g_inMoveLoop = false;
static bool g_tunnelOn = true;
static int  g_vsync = 1;

static void RenderFrame()
{
    if (g_resizeW != 0 && g_resizeH != 0)
    {
        CleanupRT();
        g_swap->ResizeBuffers(0, g_resizeW, g_resizeH, DXGI_FORMAT_UNKNOWN, 0);
        g_resizeW = g_resizeH = 0;
        CreateRT();
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    g_sig = AppSignals{};
    App_Frame();
    ImGui::Render();
    ImGuiIO& io = ImGui::GetIO();
    const float clear[4] = { 0.010f, 0.013f, 0.012f, 1.0f };
    g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_ctx->ClearRenderTargetView(g_rtv, clear);
    if (g_tunnelOn) DrawTunnel(g_dev, g_ctx, g_rtv, io.DisplaySize.x, io.DisplaySize.y);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;
    switch (msg)
    {
    // Windows runs its own modal loop while the window is being moved; keep animating from a timer.
    case WM_ENTERSIZEMOVE:
        g_inMoveLoop = true;
        SetTimer(hWnd, 1, USER_TIMER_MINIMUM, nullptr);
        return 0;
    case WM_EXITSIZEMOVE:
        g_inMoveLoop = false;
        KillTimer(hWnd, 1);
        return 0;
    case WM_TIMER:
        if (wParam == 1 && g_inMoveLoop && g_rtv)
        {
            RenderFrame();
            g_swap->Present(1, 0);
        }
        return 0;
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED) return 0;
        g_resizeW = (UINT)LOWORD(lParam);
        g_resizeH = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

static bool HasArg(const wchar_t* a)
{
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool r = false;
    for (int i = 1; argv && i < argc; i++) if (wcscmp(argv[i], a) == 0) r = true;
    if (argv) LocalFree(argv);
    return r;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int)
{
    // Ask for administrator rights up front (tweaks need them). If declined, run in limited mode.
    if (!sys::IsAdmin() && !HasArg(L"--no-elevate"))
    {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring params = L"--no-elevate";
        int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        for (int i = 1; argv && i < argc; i++) { params += L" \""; params += argv[i]; params += L"\""; }
        if (argv) LocalFree(argv);
        SHELLEXECUTEINFOW se = { sizeof(se) };
        se.lpVerb = L"runas"; se.lpFile = exe; se.lpParameters = params.c_str(); se.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&se)) return 0;
    }

    ImGui_ImplWin32_EnableDpiAwareness();
    float scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    if (scale < 1.0f) scale = 1.0f;

    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0, 0, hInst,
                       LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION), LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW),
                       nullptr, nullptr, L"AVXTweakerWnd", nullptr };
    RegisterClassExW(&wc);

    int w = (int)(1200 * scale), h = (int)(744 * scale);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"AVX Tweaker",
                                WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, x, y, w, h,
                                nullptr, nullptr, hInst, nullptr);

    // Windows 11 rounded corners + dark frame
    DWORD corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));

    if (!CreateDevice(hwnd)) { CleanupDevice(); UnregisterClassW(wc.lpszClassName, hInst); return 1; }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    App_Setup(scale);
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    App_Init(g_dev, hwnd);
    CreateTunnel(g_dev);

    g_hwnd = hwnd;
    bool done = false;
    while (!done)
    {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (g_occluded && g_swap->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) { Sleep(10); continue; }
        g_occluded = false;

        RenderFrame();
        HRESULT hr = g_swap->Present(g_vsync, 0);
        g_occluded = (hr == DXGI_STATUS_OCCLUDED);

        if (g_sig.wantClose) { done = true; }
        if (g_sig.wantMinimize) { ShowWindow(hwnd, SW_MINIMIZE); }
        if (g_sig.wantDrag)
        {
            // native move: smooth, supports Aero Snap; WM_TIMER above keeps rendering during it
            ReleaseCapture();
            SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            io.AddMouseButtonEvent(0, false); // the move loop swallows the button-up
        }
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDevice();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInst);
    return 0;
}
