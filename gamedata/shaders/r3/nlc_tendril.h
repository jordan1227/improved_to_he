#ifndef NLC_TENDRIL_H
#define NLC_TENDRIL_H

// NLC: the Greedy's tendrils and hole ( docs/ANOMALY_VISUALS_DESIGN.md 5.22, engine r4_rendertarget_phase_nlc_tendrils.cpp )

uniform float4 nlc_tnd_at; // xyz: the middle on the ground, w: m of dead ground round it
uniform float4 nlc_tnd_up; // xyz: normal of the ground there, w: how deep the hole looks, m
uniform float4 nlc_tnd_k; // xy: half axes of the hole, m, z: how much of the tendrils is seen, w: ground: of the dead ground; tendrils: pixels of 1 m at 1 m
uniform float4 nlc_tnd_t; // x: time, y: gloss, 0 = matt
uniform float4 nlc_tnd_dark, nlc_tnd_light; // xyz: colours of the fibres
uniform float4 nlc_tnd_glow; // xyz: of the cracks of a strand that holds something, 0 = none

struct vv_nlc_tendril
{
    float3 P : POSITION;
    float3 N : NORMAL;
    float4 a : TEXCOORD0;
    float4 b : TEXCOORD1;
    float hot : TEXCOORD2;
};

struct v2p_nlc_tendril
{
    float4 a : TEXCOORD0;
    float4 b : TEXCOORD1;
    float3 N : TEXCOORD2;
    float4 Pw : TEXCOORD3; // xyz: world, w: depth
    float hot : TEXCOORD4;
    float4 hpos : SV_Position;
};

float tnd_h(float2 p)
{
    p = frac(p * float2(0.1031f, 0.1030f));
    p += dot(p, p.yx + 33.33f);
    return frac((p.x + p.y) * p.x);
}
float tnd_h3(float3 p)
{
    p = frac(p * 0.1031f);
    p += dot(p, p.zyx + 31.32f);
    return frac((p.x + p.y) * p.z);
}
float tnd_n(float2 p)
{
    float2 i = floor(p), f = p - i;
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(tnd_h(i), tnd_h(i + float2(1, 0)), f.x), lerp(tnd_h(i + float2(0, 1)), tnd_h(i + float2(1, 1)), f.x), f.y);
}
float tnd_n3(float3 p)
{
    float3 i = floor(p), f = p - i;
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(lerp(tnd_h3(i), tnd_h3(i + float3(1, 0, 0)), f.x), lerp(tnd_h3(i + float3(0, 1, 0)), tnd_h3(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(tnd_h3(i + float3(0, 0, 1)), tnd_h3(i + float3(1, 0, 1)), f.x), lerp(tnd_h3(i + float3(0, 1, 1)), tnd_h3(i + float3(1, 1, 1)), f.x), f.y), f.z);
}
float tnd_fb(float2 p) // four octaves, about 0 .. 1
{
    float a = 0.53f, s = 0.0f;
    [unroll] for (int i = 0; i < 4; ++i)
    {
        s += a * tnd_n(p);
        p = float2(p.x * 1.6f - p.y * 1.2f, p.x * 1.2f + p.y * 1.6f) + 7.3f;
        a *= 0.5f;
    }
    return s;
}
float tnd_ss(float a, float b, float x) // a may be the larger one
{
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

// thin dark veins, 0 .. 1
float tnd_vein(float2 x)
{
    float w = tnd_n(x * 3.1f) * 1.3f;
    float a = abs(tnd_n(x * 7.0f + w) - 0.5f), b = abs(tnd_n(x * 17.0f + w * 2.0f) - 0.5f);
    return max(tnd_ss(0.055f, 0.0f, a), 0.75f * tnd_ss(0.075f, 0.0f, b));
}

// what the scene really has at this pixel of a card on the ground: m from the middle; w: 0 = hands or sky
Texture2D s_ssfx_zbuffer; // $user$zbuffer: hardware depth, the hands are nearer than 0.02
float4 tnd_scene(v2p_nlc_tendril I, out float3 N)
{
    int3 at = int3(I.hpos.xy, 0);
    float4 G = s_position.Load(at);
    N = mul((float3x3)m_inv_V, gbuf_unpack_normal(G.xy));
    float keep = (G.z < 0.05f || s_ssfx_zbuffer.Load(at).x < 0.0199f) ? 0.0f : 1.0f;
    return float4(eye_position + (I.Pw.xyz - eye_position) * (G.z / I.Pw.w) - nlc_tnd_at.xyz, keep);
}

// the hole's edge: < 1 inside
float tnd_edge(float2 x)
{
    float a = atan2(x.y, x.x);
    float2 c = float2(cos(a), sin(a));
    float2 p = max(nlc_tnd_k.xy * tnd_ss(0.1f, 0.9f, nlc_tnd_k.z), 0.004f);
    return length(x / p) + (tnd_n(c * 2.3f + 5.0f) - 0.5f) * 0.30f + (tnd_n(c * 7.0f + 9.0f) - 0.5f) * 0.16f;
}
float tnd_dead(float2 x)
{
    float w = max(nlc_tnd_at.w, 0.001f);
    return nlc_tnd_at.w > 0.0f ? tnd_ss(w, w * 0.25f, length(x) + (tnd_fb(x * 2.3f) - 0.5f) * 1.1f * min(w, 1.0f)) * nlc_tnd_k.w : 0.0f;
}
// where the card may paint: near the plane of the ground and not on walls
float tnd_flat(float3 d, float3 N)
{
    float h = dot(d, nlc_tnd_up.xyz);
    return tnd_ss(0.45f, 0.20f, h) * tnd_ss(-0.8f, -0.45f, h) * tnd_ss(0.30f, 0.65f, dot(N, nlc_tnd_up.xyz));
}
float2 tnd_plane(float3 d) { return (d - nlc_tnd_up.xyz * dot(d, nlc_tnd_up.xyz)).xz; }

#endif
