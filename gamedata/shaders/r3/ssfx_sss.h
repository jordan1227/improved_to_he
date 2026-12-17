/**
 * @ Description: Screen-space shadows, sun and point/spot lights ( temporal pass version )
 * @ Based on: SCREEN SPACE SHADERS - UPDATE 22 screenspace_shadows.h ( https://www.moddb.com/members/ascii1457 )
 * @ NLC: 2026-10-12 - OGSR G-buffer, HUD mask from ssfx_temporal.h, no MSAA paths.
 *        The old inline version ( screenspace_shadows.h, Update 11.3 ) stays for upstream shaders.
 */

#ifndef SSFX_SSS_H
#define SSFX_SSS_H

#include "screenspace_common.h"
#include "settings_screenspace_SSS.h"
#include "ssfx_temporal.h"

uniform float4 ssfx_sss; // Sun length, light length, lamp SSS on all surfaces ( ssfx_sss_lights_all ), SSS 24 ray ( ssfx_sss_v24 )

#ifndef SSFX_SSS_DIR_QUALITY
#define SSFX_SSS_DIR_QUALITY 12
#endif
#ifndef SSFX_SSS_OMNI_QUALITY
#define SSFX_SSS_OMNI_QUALITY 4
#endif

// NLC: object motion of the occluder that casts this shadow ( 0 = static / camera only, 1 = clearly moving NPC or mutant ).
// The temporal pass keeps it in history alpha: where a moving object's shadow was, old frames are not trusted, so the
// shadow does not trail behind it ( the ground there keeps its depth, the disocclusion test cannot see it ).
float SSFX_sss_occluder_motion(float2 occ_uv)
{
    float3 occ_P = gbuffer_load_position(occ_uv, occ_uv * render_res.xy);
    // in render pixels, so the gate does not depend on resolution: ~0.3 px of own motion = static, ~0.8 px = moving
    return saturate((length((ssfx_motion_uv(occ_uv) - ssfx_camera_motion_uv(occ_P)) * render_res.xy) - 0.3f) * 2.0f);
}

// NLC ( SSS 24 ): per-material ray [ x = thickness | y = length | z = depth tolerance ( x dz_px ) | w = far multiplier ]
static const int SSFX_SSS24_DIRECT = 0;
static const int SSFX_SSS24_OMNI = 4;
static const float4 SSFX_SSS24_SETUP[8] = {
    // Direct
    float4(0.05f, 0.10f, 0.50f, 20.0f), // Scene
    float4(0.20f, 1.00f, 0.10f, 20.0f), // Flora
    float4(0.20f, 1.00f, 0.50f, 20.0f), // Terrain
    float4(1.00f, 0.10f, 0.00f, 1.0f), // HUD
    // Omni
    float4(0.05f, 0.10f, 0.50f, 1.0f), // Scene
    float4(1.00f, 0.75f, 0.10f, 1.0f), // Flora
    float4(0.20f, 0.75f, 0.50f, 1.0f), // Terrain
    float4(1.00f, 0.09f, 0.00f, 1.0f), // HUD
};

// NLC ( docs/SSS24_UPGRADE_DESIGN.md 9.9 B ): the rays read the 24-bit hardware depth copy ( $user$zbuffer, bound in
// every ssfx_sss.s element ) instead of the fp16 view depth of the position buffer: fp16 steps are 1.6 cm at 16-32 m,
// which the 3 mm SSS 24 bias read as occluders ( flicker on flat walls ). 24-bit steps: 0.3 mm at 30 m, 3 mm at 100 m.
// HUD pixels ( depth range [ 0, 0.02 ], own near plane ) keep the position buffer; the sky returns 0 like it.
// Bilinear on flat surfaces ( 9.15 ): hardware depth is affine in screen space across a plane, so blending the 4 texels
// around the ray gives the exact depth at the ray's sub-pixel position. Nearest-texel depth was off by up to half a pixel
// of depth slope, more than the ray's offset from a wall lit at a grazing angle: false hits that moved with the per-frame
// noise ( Darkscape wall flicker ). At depth breaks ( silhouettes ) the nearest texel is kept, so edges do not grow.
float SSFX_sss_depth(float2 uv)
{
    // The 2x2 group is chosen here, not by the hardware: gathering exactly at the corner the 4 texels share. Gathering at uv
    // let the hardware's fixed-point rounding pick a neighbouring group near texel borders while f still described the
    // old one: blends of the wrong texels, false hits in lines along texel rows ( stripes, 9.16 ).
    float2 px = uv * render_res.xy - 0.5f;
    float2 base = floor(px);
    float2 f = px - base;
    float4 g = s_ssfx_zbuffer.GatherRed(smp_nofilter, (base + 1.0f) * render_res.zw); // x ( 0, 1 ) y ( 1, 1 ) z ( 1, 0 ) w ( 0, 0 )
    float d_near = f.y < 0.5f ? (f.x < 0.5f ? g.w : g.z) : (f.x < 0.5f ? g.x : g.y);
    float d_lin = lerp(lerp(g.w, g.z, f.x), lerp(g.x, g.y, f.x), f.y);

    // inverse of SSFX_view_to_uv's mul( m_P, P ): d = _33 + _34 / z
    float4 z4 = m_P._34 / min(g - m_P._33, -1e-6f);
    float z_min = min(min(z4.x, z4.y), min(z4.z, z4.w));
    float z_max = max(max(z4.x, z4.y), max(z4.z, z4.w));
    bool planar = max(g.x, max(g.y, max(g.z, g.w))) < 1.0f && min(g.x, min(g.y, min(g.z, g.w))) >= 0.0199f && z_max - z_min < z_min * 0.01f + 0.02f;

    float d = planar ? d_lin : d_near;
    float z = m_P._34 / min(d - m_P._33, -1e-6f);
    [branch] if (d < 0.0199f)
        z = SSFX_get_depth(uv, 0);
    return d >= 1.0f ? 0.0f : z;
}

// The pixel itself from the same depth ( start and samples agree ); P keeps its view ray
float3 SSFX_sss_P(float3 P, float2 tc)
{
    float z = SSFX_sss_depth(tc);
    return (z > SKY_EPS && P.z > SKY_EPS) ? P * (z / P.z) : P;
}

// SSFX_ray_intersect on that depth
float3 SSFX_sss_intersect(RayTrace Ray)
{
    float len = length(Ray.r_pos - Ray.r_start);
    float alpha = len / Ray.r_length;
    float depth_ray = (Ray.z_start * Ray.z_end) / lerp(Ray.z_end, Ray.z_start, alpha);
    float depth_scene = SSFX_sss_depth(Ray.r_pos);
    return float3(depth_ray - depth_scene, depth_scene, len);
}

// NLC: depth change per pixel ( grows with distance and grazing angles ), the SSS 24 acne guard. Call it before any
// early return of the pixel shader ( screen derivatives ).
float SSFX_sss_dz_px(float3 P)
{
    float dz_px = length(float2(ddx_fine(P.z), ddy_fine(P.z)));
    return min(dz_px, P.z * 0.02f);
}

// NLC ( SSS 24 ): one ray for the sun and the lamps. Material from our G-buffer ( flora, terrain mtl 0.95, HUD from the
// depth copy ) instead of the SSS 24 material buffer. The hit fades over the last half of the ray, the ray stops
// before the camera plane when the light is behind the camera ( black shadow fix ).
float SSFX_sss_trace24(float3 P, float dz_px, float mtl, float2 tc, float3 L, bool IsHUD, int SetupNum, float LenMul, int STEPS, out float occ_motion)
{
    occ_motion = 0;

    bool IsFlora = abs(mtl - MAT_FLORA) <= 0.04f;
    bool IsTerrain = abs(mtl - 0.95f) <= 0.04f;

    float4 ray_set = SSFX_SSS24_SETUP[(IsHUD ? 3 : (IsTerrain ? 2 : (IsFlora ? 1 : 0))) + SetupNum];

    // Thicker and longer rays far away
    float far_factor = saturate((length(P) - 80.0f) * 0.01f);

    float ray_detail = G_SSS_DETAIL + dz_px * ray_set.z * (IsHUD ? 0.0f : 1.0f);
    ray_detail = max(ray_detail, P.z * P.z * 1e-6f); // ~3 steps of the 24-bit depth ( 0.9 mm at 30 m, 1 cm at 100 m )
    float ray_thick = lerp(ray_set.x, ray_set.w * 0.5f, far_factor);
    float ray_dist = lerp(ray_set.y, ray_set.w, far_factor) * LenMul;

    if (L.z < 0)
        ray_dist = min(ray_dist, max(P.z - 0.05f, 0.0f) / -L.z);

    float noise = ssfx_ign(tc * render_res.xy);
    RayTrace sss_ray = SSFX_ray_init(P, L, ray_dist, STEPS, noise);

    [unroll(STEPS)]
    for (int i = 0; i < STEPS; i++)
    {
        if (!SSFX_is_valid_uv(sss_ray.r_pos))
            return 1;

        // x = depth difference, y = sampled depth, z = ray length
        float3 depth_ray = SSFX_sss_intersect(sss_ray);
        float diff = depth_ray.x;

        if (depth_ray.y <= SKY_EPS)
            return 1;

        // HUD and world do not shadow each other ( the HUD sits inside 1 m )
        bool sample_hud = depth_ray.y < 1.0f;
        if (IsHUD != sample_hud)
            diff = 0;

        if (diff > ray_detail && diff < ray_thick)
        {
            // SSS 24: terrain steeper than ~25 degrees does not occlude ( no striping / self shadow on hillsides; 24 marks
            // those faces SSFX_MAT_ICE ). Checked on the hit only: one extra fetch
            float4 hit_P = SSFX_get_position(sss_ray.r_pos, 0);
            if (!IsHUD && abs(gbuf_unpack_mtl(hit_P.w) - 0.95f) <= 0.04f && mul(m_inv_V, float4(gbuf_unpack_normal(hit_P.xy), 0.0f)).y < 0.9f)
                return 1;

            if (!IsHUD) // the HUD moves with the camera on purpose
                occ_motion = SSFX_sss_occluder_motion(sss_ray.r_pos);
            float t = (i + noise) / STEPS;
            return 1.0f - G_SSS_INTENSITY * (1.0f - smoothstep(0.5f, 1.0f, t));
        }

        sss_ray.r_pos += sss_ray.r_step;
    }

    return 1;
}

float SSFX_sss_sun_v22(float3 P, float2 tc, float HudMask, out float occ_motion)
{
    occ_motion = 0;

    bool IsHUD = HudMask > 0;

    float pLen = length(P);

    // Distance factor ( far shadows: thicker and longer rays )
    float DFactor = saturate((pLen - 80.0f) * 0.01f);

    float ray_detail = lerp(G_SSS_DETAIL, 0.05f, pLen * 0.02f);
    float ray_thick = lerp(0.2f, 10.0f, DFactor);
    float ray_len = lerp(1.0f, 20.0f, DFactor);

    ray_len *= saturate(P.z); // Avoid issues when surfaces are extremely close

    if (IsHUD)
    {
        ray_detail = 0;
        ray_len = G_SSS_WEAPON_LENGTH;
        ray_thick = 1.0f;
    }

    float noise = ssfx_hash12(tc * 100.0f + timers.xx * 100.0f);
    RayTrace sss_ray = SSFX_ray_init(P, -L_sun_dir_e, ray_len * ssfx_sss.x, SSFX_SSS_DIR_QUALITY, noise);

    [unroll(SSFX_SSS_DIR_QUALITY)]
    for (int i = 0; i < SSFX_SSS_DIR_QUALITY; i++)
    {
        if (!SSFX_is_valid_uv(sss_ray.r_pos))
            return 1;

        // x = depth difference, y = sampled depth, z = ray length
        float3 depth_ray = SSFX_sss_intersect(sss_ray);
        float diff = depth_ray.x;

        if (depth_ray.y <= SKY_EPS)
            return 1;

        // The HUD must not shadow the ground
        if (!IsHUD)
            diff *= depth_ray.y >= 1.0f;

        if (diff > ray_detail && diff < ray_thick)
        {
            if (!IsHUD) // the HUD moves with the camera on purpose
                occ_motion = SSFX_sss_occluder_motion(sss_ray.r_pos);
            return saturate(1.0f - G_SSS_INTENSITY);
        }

        sss_ray.r_pos += sss_ray.r_step * (1.0f + noise);
    }

    return 1;
}

float SSFX_sss_light_v22(float3 P, float mtl, float2 tc, float3 LightPos, float HudMask, out float occ_motion)
{
    occ_motion = 0;

    float3 L_dir = -normalize(P - LightPos);

    bool mat_flora = abs(mtl - MAT_FLORA) <= 0.04f;
    bool IsHUD = HudMask > 0;

    float ray_detail = G_SSS_DETAIL;
    float ray_thick = 0.2f;
    float ray_len = 0.5f;

    if (IsHUD)
    {
        ray_thick = 1.0f;
        ray_len = 0.06f;
    }
    else if (mat_flora)
    {
        ray_thick = 10.0f;
        ray_len = 0.5f;
    }

    float noise = ssfx_hash12(tc * 100.0f + timers.xx * 100.0f);
    RayTrace sss_ray = SSFX_ray_init(P, L_dir, ray_len * ssfx_sss.y, SSFX_SSS_OMNI_QUALITY, noise);

    [unroll(SSFX_SSS_OMNI_QUALITY)]
    for (int i = 0; i < SSFX_SSS_OMNI_QUALITY; i++)
    {
        if (!SSFX_is_valid_uv(sss_ray.r_pos))
            return 1;

        float3 depth_ray = SSFX_sss_intersect(sss_ray);
        float diff = depth_ray.x;

        if (depth_ray.y <= SKY_EPS)
            return 1;

        if (!IsHUD)
            diff *= depth_ray.y >= 1.0f;

        if (diff > ray_detail && diff < ray_thick)
        {
            if (!IsHUD) // NLC: shadow of a moving NPC or mutant ( see SSFX_sss_occluder_motion )
                occ_motion = SSFX_sss_occluder_motion(sss_ray.r_pos);
            return 1.0f - saturate(G_SSS_INTENSITY - smoothstep(SSFX_SSS_OMNI_QUALITY * 0.5f, SSFX_SSS_OMNI_QUALITY + 1, i));
        }

        sss_ray.r_pos += sss_ray.r_step * (1.0f + noise);
    }

    return 1;
}

// ssfx_sss.w ( ssfx_sss_v24 ): 1 = SSS 24 ray, 0 = the SSS 22 ray accepted before ( A/B, live )
float SSFX_ScreenSpaceShadows_Sun(float3 P, float dz_px, float mtl, float2 tc, float HudMask, out float occ_motion)
{
    occ_motion = 0;

    if (ssfx_sss.x <= 0.0f) // ssfx_sss_length 0 = off
        return 1;

    [branch] if (ssfx_sss.w > 0.5f)
        return SSFX_sss_trace24(P, dz_px, mtl, tc, -L_sun_dir_e, HudMask > 0, SSFX_SSS24_DIRECT, ssfx_sss.x, SSFX_SSS_DIR_QUALITY, occ_motion);

    return SSFX_sss_sun_v22(P, tc, HudMask, occ_motion);
}

float SSFX_ScreenSpaceShadows_Light(float3 P, float dz_px, float mtl, float2 tc, float3 LightPos, float HudMask, out float occ_motion)
{
    occ_motion = 0;

    if (ssfx_sss.y <= 0.0f)
        return 1;

    [branch] if (ssfx_sss.w > 0.5f)
        return SSFX_sss_trace24(P, dz_px, mtl, tc, -normalize(P - LightPos), HudMask > 0, SSFX_SSS24_OMNI, ssfx_sss.y, SSFX_SSS_OMNI_QUALITY, occ_motion);

    return SSFX_sss_light_v22(P, mtl, tc, LightPos, HudMask, occ_motion);
}

#endif // SSFX_SSS_H
