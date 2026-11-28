#pragma once
struct ID3D11Device;

struct AppSignals
{
    bool wantDrag = false;
    bool wantClose = false;
    bool wantMinimize = false;
};
extern AppSignals g_sig;

void App_Setup(float dpiScale);      // fonts + style (call after ImGui::CreateContext)
void App_Init(ID3D11Device* device, void* hwnd); // system info probing, images, window icon
void App_Frame();                    // build one UI frame

// Constant buffer for the Prism background shader (layout matches kTunnelHLSL, 160 bytes)
struct TunnelCB
{
    float ray0[4], ray1[4], ray2[4];
    float hue0[4], hue1[4], hue2[4];
    float res[2], offset[2];
    float glow, colorFreq, centerShift, invBaseHalf;
    float invHeight, minAxis, pxScale, time;
    float noise, saturation, useHue, pad0;
};
void App_FillTunnel(TunnelCB& cb, float width, float height); // call after App_Frame
