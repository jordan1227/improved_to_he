#include "common.h"

// NLC: hand status pods (docs/HAND_STATUS_DESIGN.md 3.4 d). hud3d.vs plus the vertex colour (hud3d drops it) and a
// facing factor: the pods fade as the anchor plane turns edge-on to the camera.
uniform float4 m_hand_status_2; // x = facing fade start, y = facing full (|cos| between plane normal and view); z/w reserved

struct hs_vert_in
{
    float4 P : POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

struct hs_vert_out
{
    float2 tc0 : TEXCOORD0;
    float4 c : COLOR0;
    float2 info : TEXCOORD1; // x = facing fade 0..1, y = UI-local coordinate for the shimmer
    float4 P : SV_Position;
};

hs_vert_out main(hs_vert_in v)
{
    hs_vert_out O;

    // view space: the HUD UI stage draws camera-relative (CHUDTransformHelper, Actor.cpp trans.c -= camera), so
    // world-space eye_position would make the fade depend on where the player stands
    float4 pos = float4(v.P.xyz, 1.f);
    float3 vpos = mul(m_WV, pos);
    float3 n = normalize(mul(m_WV, float4(0.f, 0.f, 1.f, 0.f)));
    float facing = abs(dot(n, normalize(-vpos)));
    float f0 = m_hand_status_2.x;
    float f1 = max(m_hand_status_2.y, f0 + 0.001f);

    O.tc0 = v.uv;
    O.c = v.color.bgra; // swizzle vertex colour (stub_notransform_t.vs)
    O.info = float2(saturate((facing - f0) / (f1 - f0)), (v.P.y * 1.f + v.P.x * 0.6f) * 0.001f); // UI-local (mm -> m-ish): the shimmer stays on the pod

    O.P = mul(m_WVP, pos);
    O.P.xy = get_taa_jitter(O.P);

    return O;
}
