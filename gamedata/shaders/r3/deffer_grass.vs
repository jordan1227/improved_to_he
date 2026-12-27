#define SSFX_WIND_ISGRASS
// NLC ( SSS 24 far-grass LOD, docs/SSS24_UPGRADE_DESIGN.md 8.2 ): deffer_grass_lod.vs builds this with NLC_GRASS_LOD for
// details beyond r__detail_lod_distance: wind and colour variation stay ( no pop at the border ), the bend map and
// the previous-frame wind are left out ( motion vectors from the camera and this frame's wind only )

#include "common.h"
#include "check_screenspace.h"

cbuffer dynamic_inter_grass
{
    uniform float m_taa_jitter_disable;
    uniform int grass_align;
}

#ifdef SSFX_WIND
#include "screenspace_wind.h"
#endif

#include "ssfx_flora_variation.h" // NLC: grass colour variation
#include "screenspace_benders.h"

// NLC Snezhnaya ( docs/ANOMALY_VISUALS_DESIGN.md 5.12b ): v.tnorm.w below 0 = the blade stands in or near such a zone, -( 0.02 + how white it is at rest ).
// The four nearest zones: x, z, radius, strength; the fuse, how much is gone after the burst, how far it has grown back, height
uniform float4 nlc_frost_at[4];
uniform float4 nlc_frost_state[4];

float3 nlc_blade_frost(float rest, float3 at) // x: frost now, y: wet; as nlc_ice.h, only about half of the blades. z: how stiff the wind finds it, that goes for all of them
{
    const float q = frac(abs(sin(at.x * 12.9898f + at.z * 78.233f)) * 43758.547f);
    float f = rest, wet = 0.0f, stiff = 0.0f;
    const float some = 1.0f - smoothstep(0.40f, 0.62f, q);
    [unroll] for (int i = 0; i < 4; ++i)
    {
        const float4 Z = nlc_frost_at[i], S = nlc_frost_state[i];
        const float d0 = distance(at.xz, Z.xy);
        if (Z.z <= 0.0f || d0 > Z.z * 1.4f || abs(at.y - S.w) > 2.5f)
            continue;
        const float d = d0 + (q - 0.5f) * 0.9f;
        const float front = Z.z * 0.95f * pow(max(S.x, 0.0f), 1.9f);
        const float k = saturate(Z.w), edge = 1.0f - smoothstep(Z.z * (k < 0.5f ? lerp(0.40f, 0.60f, k * 2.0f) : lerp(0.60f, 0.80f, k * 2.0f - 1.0f)), Z.z * 0.96f, d); // the outline at rest
        f = max(f, S.x > 0.0f ? (1.0f - smoothstep(front - 0.45f, front + 0.05f, d + 0.75f * (1.0f - S.x))) * edge * some * (0.45f + 0.4f * q) : 0.0f);
        // the crust is thrown off from the middle outwards and grows back the same way
        const float e = (Z.z * (0.80f + 0.20f * k) + 1.6f) * S.y;
        const float off = S.y >= 1.0f ? 1.0f : S.y > 0.0f ? 1.0f - smoothstep(e - 0.5f, e, d0 + (q - 0.5f) * 1.2f * min(1.0f, e)) : 0.0f;
        const float b = (Z.z + 4.2f) * S.z - 1.2f;
        const float grown = S.z >= 0.999f ? 1.0f : S.z > 0.0f ? 1.0f - smoothstep(b - 0.8f, b, d) : 0.0f;
        f = lerp(f * (1.0f - 0.95f * off), rest, grown);
        wet = max(wet, off * (1.0f - grown) * edge);
        // 60 / 85 / 100 % in a weak / average / strong one, less towards its rim; the burst sets it free, the frost that grows back holds it again
        const float hold = (k < 0.5f ? lerp(0.60f, 0.85f, k * 2.0f) : lerp(0.85f, 1.0f, k * 2.0f - 1.0f)) * (1.0f - smoothstep(Z.z * 0.70f, Z.z * 1.05f, d));
        stiff = max(stiff, hold * lerp(1.0f - 0.95f * off, 1.0f, grown));
    }
    return float3(saturate(f), wet, saturate(max(f, stiff)));
}

struct v2p_grass
{
    float3 tcdh : TEXCOORD0; // Texture coordinates, NLC: z = eaten away by an anomaly ( docs/ANOMALY_VISUALS_DESIGN.md 5.15 )
    float4 position : TEXCOORD1; // position + hemi
    float4 N : TEXCOORD2; // Eye-space normal(for lighting)
#ifdef G_FLORA_GRASS_VARIATION
    float2 flora_var : TEXCOORD3; // NLC: x = dry/lush patch, y = brightness jitter
#endif
    float4 hpos_curr : TEXCOORD8;
    float4 hpos_old : TEXCOORD9;
    float4 hpos : SV_Position;
};

v2p_grass main(v_detail v)
{
    v2p_grass O;

    const float3x4 m_xform = float3x4(v.m0, v.m1, v.m2);
    const float hemi = v.consts.x;
    const float alpha = v.consts.y;
    const bool use_wave = v.consts.z == 0.f;
    const float3 data = v.tnorm.xyz; // Terrain Normal [xyz]

    // Transform pos to world coords
    float3 P = mul(m_xform, v.pos);
    float H = P.y - m_xform._24; // height of vertex

    // Force grass to go up
    P.xz = P.xz - 0.5f * data.xz * H * grass_align;

    // NLC Snezhnaya: a frozen blade is stiff and a little shorter, a wet one hangs
    float frost = 0.0f, stiff = 0.0f, eaten = v.tnorm.w;
    [branch] if (v.tnorm.w < 0.0f)
    {
        const float3 root = float3(m_xform._14, m_xform._24, m_xform._34);
        const float3 f = nlc_blade_frost(saturate(-v.tnorm.w - 0.02f), root);
        frost = f.x;
        stiff = f.z;
        const float turn = root.x * 7.3f + root.z * 11.9f;
        P.xz += float2(cos(turn), sin(turn)) * H * f.y * 0.30f;
        H *= (1.0f - 0.12f * frost) * (1.0f - 0.22f * f.y);
        P.y = m_xform._24 + H;
        eaten = frost > 0.002f ? -lerp(smoothstep(0.5f, 1.0f, frost) * 0.22f, smoothstep(0.05f, 0.6f, frost) * 0.78f, smoothstep(0.08f, 0.30f, H)) : 0.30f * f.y; // the tips; wet = a little brown
    }

    float4 pos = float4(P.xyz, 1);
    float4 w_pos_previous = pos;

    if (use_wave)
    {
#ifdef SSFX_WIND
        wind_setup wset = ssfx_wind_setup();
        float3 wind_result = ssfx_wind_grass(P.xyz, H, wset) * (1.0f - stiff);
        pos = float4(P.xyz + wind_result.xyz, 1);

#ifdef NLC_GRASS_LOD
        w_pos_previous = pos;
#else
        wind_setup wset_old = ssfx_wind_setup(true);
        float3 wind_result_old = ssfx_wind_grass(P.xyz, H, wset_old, true) * (1.0f - stiff);
        w_pos_previous = float4(P.xyz + wind_result_old.xyz, 1);
#endif
#endif

    // INTERACTIVE GRASS - SSS Update 15.4
    // https://www.moddb.com/mods/stalker-anomaly/addons/screen-space-shaders/
#if defined(SSFX_INTER_GRASS) && !defined(NLC_GRASS_LOD)
        // The bend map (render_PLAN_bend_map.md B3, the per-vertex loop gone in B5): the push of all benders at once, limited by the blade height
        const bender_push bp = bender_sample(pos.xyz, false);
        pos.xz += bp.xz * 2.0f * bp.height * H;
        pos.y -= bp.down * 0.6f * bp.height * H;

        const bender_push bp_old = bender_sample(w_pos_previous.xyz, true);
        w_pos_previous.xz += bp_old.xz * 2.0f * bp_old.height * H;
        w_pos_previous.y -= bp_old.down * 0.6f * bp_old.height * H;
#endif
    }

    // Use terrain normal [ c0.xyz ]
    float3 N = mul((float3x3)m_WV, data.xyz);

    O.N = float4(N, alpha);

    // Eye-space pos/normal

    // Simp: clamp перенес в двиг, потому тут закомментировано!
    /// hemi = clamp(hemi, 0.05f, 1.0f); // Some spots are bugged ( Full black ), better if we limit the value till a better solution. // Option -> v_hemi(N);

    float3 Pe = mul(m_V, pos);
    O.tcdh = float3(v.misc.xy, eaten);
    O.hpos = mul(m_VP, pos);

    /////////////
    O.hpos_old = mul(m_VP_old, w_pos_previous);
    O.hpos_curr = O.hpos;
    if (!m_taa_jitter_disable)
    { // Disable for shadows generation
        O.hpos.xy = get_taa_jitter(O.hpos);
    }
    /////////////

    O.position = float4(Pe, hemi);

#ifdef G_FLORA_GRASS_VARIATION
    O.flora_var = ssfx_flora_variation_vs(float2(m_xform._14, m_xform._34)); // instance origin XZ
#endif

    return O;
}
