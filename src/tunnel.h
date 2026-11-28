// Background Prism shader pass
#pragma once

// Upscale pass: the tunnel is rendered at reduced resolution, then filtered up onto the back buffer.
static const char* kBlitHLSL = R"HLSL(
Texture2D tex : register(t0);
SamplerState smp : register(s0);
struct VO { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
VO VSBlit(uint id : SV_VertexID)
{
    float2 p = float2(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0);
    VO o; o.pos = float4(p, 0.0, 1.0); o.uv = float2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    return o;
}
float4 PSBlit(VO i) : SV_Target { return tex.Sample(smp, i.uv); }
)HLSL";

static const char* kTunnelHLSL = R"HLSL(
// HLSL port of the React Bits <Prism/> fragment shader (dark mode, built-in spectrum).
cbuffer CB : register(b0)
{
    float4 uRay0; float4 uRay1; float4 uRay2;      // columns of the GLSL mat3 uRay
    float4 uHue0; float4 uHue1; float4 uHue2;      // columns of uHue
    float2 uResolution; float2 uOffset;
    float uGlow; float uColorFreq; float uCenterShift; float uInvBaseHalf;
    float uInvHeight; float uMinAxis; float uPxScale; float uTime;
    float uNoise; float uSaturation; float uUseHue; float uPad0;
};

float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 p = float2(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0);
    return float4(p, 0.0, 1.0);
}

static const float4 PHASE_COS = float4(1.0, 0.5403023058681398, -0.4161468365471424, -0.9899924966004454);
static const float4 PHASE_SIN = float4(0.0, 0.8414709848078965, 0.9092974268256817, 0.1411200080598672);

float rand(float2 co) { return frac(sin(dot(co, float2(12.9898, 78.233))) * 43758.5453123); }

float pyramid(float3 p)
{
    float3 q = float3(abs(p.x) * uInvBaseHalf, abs(p.y) * uInvHeight, abs(p.z) * uInvBaseHalf);
    return max((q.x + q.y + q.z - 1.0) * uMinAxis * 0.5773502691896258, -p.y);
}

float3 grade(float3 col, float2 seed)
{
    col += (rand(seed) - 0.5) * uNoise;
    col = saturate(col);
    float L = dot(col, float3(0.2126, 0.7152, 0.0722));
    col = saturate(lerp(float3(L, L, L), col, uSaturation));
    if (uUseHue > 0.5) col = saturate(uHue0.xyz * col.r + uHue1.xyz * col.g + uHue2.xyz * col.b);
    return col;
}

float4 PSMain(float4 pos : SV_Position) : SV_Target
{
    float2 fc = float2(pos.x, uResolution.y - pos.y);
    float2 f = (fc - 0.5 * uResolution - uOffset) * uPxScale;
    float3 origin = uRay0.xyz * f.x + uRay1.xyz * f.y;
    float3 axis = uRay2.xyz;
    float z = 5.0;
    float4 o = float4(0.0, 0.0, 0.0, 0.0);
    [loop] for (int i = 0; i < 100; i++)
    {
        float3 p = origin + axis * z;
        float d = 0.1 + 0.2 * abs(pyramid(p + float3(0.0, uCenterShift, 0.0)));
        z -= d;
        float phase = (p.y + z) * uColorFreq;
        float4 band = sin(phase) * PHASE_COS + cos(phase) * PHASE_SIN + 1.0;
        o += band / d;
    }
    float4 raw = o * o * uGlow / 1e5;
    float4 mapped = 1.0 - 2.0 / (exp(2.0 * raw) + 1.0);   // tanh, safe when exp overflows
    float2 seed = fc + float2(uTime, uTime);
    return float4(grade(mapped.rgb, seed) * mapped.a, mapped.a);
}
)HLSL";
