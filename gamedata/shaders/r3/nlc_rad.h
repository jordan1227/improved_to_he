// NLC: radiation specks (docs/PLAYER_FEEDBACK_DESIGN.md 3): particles that hit the eye itself, more of them in a night vision
// device. Values from sivol_rad_fx.script, listed in system.ltx [shader_params_export]; all zero = off.
// Called at the end of combine_2_naa.ps, after the upscaler, which would smear or drop them.
#ifndef NLC_RAD_H
#define NLC_RAD_H
#include "he_hash.h"

uniform float4 m_nlc_rad; // chance of a speck per cell and flash: x eye, y device; z phase of the eye's flashes, w slot of the device
uniform float4 m_nlc_rad_2; // x size (px), y share of streaks, z glow, w height / 1080
uniform float4 m_nlc_rad_3; // brightness: x eye, y device

// at most one speck per cell, kept inside it, so no neighbour has to be looked up
float3 nlc_rad_specks(float2 px, float cell, float chance, float slot, bool eye)
{
    float2 c = floor(px / cell);
    // in the eye every cell flashes at its own time
    float s = eye ? fmod(floor(he_hash21(c + 0.37f) + slot), 4096.f) : slot;
    float2 k = c + float2(s * 71.f + 0.5f, s * 13.f + 0.25f);
    float3 res = 0.f;
    [branch] if (he_hash21(k) < chance)
    {
        float size = m_nlc_rad_2.x;
        float m = min(cell * 0.3f, 8.f * size);
        float2 at = c * cell + m + float2(he_hash21(k + 3.1f), he_hash21(k + 7.7f)) * (cell - 2.f * m);
        float2 r = px - (floor(at) + 0.5f);
        if (he_hash21(k + 11.3f) < m_nlc_rad_2.y) // a grazing hit: a short streak
        {
            float2 d;
            sincos(he_hash21(k + 17.9f) * 3.14159f, d.y, d.x);
            float l = lerp(1.f, 3.f, he_hash21(k + 23.f)) * size;
            r -= d * clamp(dot(r, d), -l, l);
        }
        float q = length(r);
        float v = 1.f - smoothstep(size * 0.45f, size * 0.45f + 0.75f, q); // the core stays sharp
        v += exp(-q * q / (5.f * size * size)) * 0.16f * m_nlc_rad_2.z;
        float t = he_hash21(k + 31.f);
        float3 tint = t < 0.033f ? float3(1.f, 0.35f, 0.3f) : t < 0.066f ? float3(0.35f, 1.f, 0.4f) : t < 0.1f ? float3(0.4f, 0.5f, 1.f) :
            eye ? float3(0.86f, 0.93f, 1.f) : 1.f;
        res = tint * v * lerp(0.55f, 1.3f, he_hash21(k + 41.f));
    }
    return res;
}

// on the tube of the night vision device, so only inside its view
float3 nlc_rad_device(float2 tc, float2 px, float3 img)
{
    [branch] if (m_nlc_rad.y > 0.f)
    {
        float cell = 22.f * m_nlc_rad_2.w;
        float chance = m_nlc_rad.y * 0.5f;
        float3 s = nlc_rad_specks(px, cell, chance, m_nlc_rad.w, false) + nlc_rad_specks(px + cell * 0.5f, cell, chance, m_nlc_rad.w + 4977.f, false);
        float lens = 1.f;
#ifdef SSFX_BEEFS_NVG
        if (pnv_param_1.z > 0.f)
            lens = compute_lens_mask(aspect_ratio_correction(tc), pnv_param_4.x);
#endif
        img += dot(s, 0.34f) * float3(0.75f, 1.f, 0.8f) * m_nlc_rad_3.y * lens;
    }
    return img;
}

// in the eye: also over a blink
float3 nlc_rad_eye(float2 px, float3 img)
{
    [branch] if (m_nlc_rad.x > 0.f)
        img += nlc_rad_specks(px, 64.f * m_nlc_rad_2.w, m_nlc_rad.x, m_nlc_rad.z, true) * m_nlc_rad_3.x;
    return img;
}
#endif
