#include "common.h"

// NLC: hand status pods (docs/HAND_STATUS_DESIGN.md 3.4 d). hud3d.vs plus the vertex colour (hud3d drops it) and a
// facing factor: the pods fade as the anchor plane turns edge-on to the camera.
// docs/WATCH_DISPLAY_DESIGN.md 8: the print / ink look also bends the pods onto the sleeve (hand_status_sleeve.ltx).
uniform float4 m_hand_status_2; // x = facing fade start, y = facing full (|cos| between plane normal and view); z = breathing, w = 1 print / ink look
uniform float4 m_hand_bend;     // the sleeve under the plane, UI units (mm), z into the arm: a, b (x), c (y), w = how much to bend 0..1
uniform float4 m_hand_bend_2;   // d (x^2), e (y^2), f (x*y), w = depth bias toward the eye, mm (folds stand higher than the sheet)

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
    float3 local : TEXCOORD2; // xy = place on the sleeve, mm; z = light on the slope 0..1
    float4 P : SV_Position;
};

hs_vert_out main(hs_vert_in v)
{
    hs_vert_out O;

    float4 pos = float4(v.P.xyz, 1.f);
    float3 nl = float3(0.f, 0.f, 1.f);
    float2 at = v.P.xy;
    // the control hints (atlas rows 4-7) stay on the flat plane: they must be readable, not cling
    float bend = (v.uv.y >= 0.25f && v.uv.y < 0.499f) ? 0.f : saturate(m_hand_bend.w) * step(0.5f, m_hand_status_2.w);
    if (bend > 0.f)
    {
        pos.z += bend * (m_hand_bend.x + m_hand_bend.y * at.x + m_hand_bend.z * at.y + m_hand_bend_2.x * at.x * at.x + m_hand_bend_2.y * at.y * at.y + m_hand_bend_2.z * at.x * at.y);
        float2 slope = float2(m_hand_bend.y + 2.f * m_hand_bend_2.x * at.x + m_hand_bend_2.z * at.y, m_hand_bend.z + 2.f * m_hand_bend_2.y * at.y + m_hand_bend_2.z * at.x);
        nl = normalize(float3(-slope * bend, 1.f));
    }

    // view space: the HUD UI stage draws camera-relative (CHUDTransformHelper, Actor.cpp trans.c -= camera), so
    // world-space eye_position would make the fade depend on where the player stands
    float3 vpos = mul(m_WV, pos);
    float3 n = normalize(mul(m_WV, float4(nl, 0.f)));
    float facing = abs(dot(n, normalize(-vpos)));
    float f0 = m_hand_status_2.x;
    float f1 = max(m_hand_status_2.y, f0 + 0.001f);

    O.tc0 = v.uv;
    O.c = v.color.bgra; // swizzle vertex colour (stub_notransform_t.vs)
    O.info = float2(saturate((facing - f0) / (f1 - f0)), (v.P.y * 1.f + v.P.x * 0.6f) * 0.001f); // UI-local (mm -> m-ish): the shimmer stays on the pod
    O.local = float3(at, saturate(facing));

    O.P = mul(m_WVP, pos);
    if (bend > 0.f)
    {
        // test the depth as if it lay a little above the cloth: a fold must not cut a pod
        float4 up = mul(m_WVP, float4(pos.xyz - nl * m_hand_bend_2.w * bend, 1.f));
        O.P.z = up.z / max(up.w, 1e-5f) * O.P.w;
    }
    O.P.xy = get_taa_jitter(O.P);

    return O;
}
