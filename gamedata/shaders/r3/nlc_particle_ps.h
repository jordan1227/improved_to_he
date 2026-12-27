// NLC particle lighting, pixel shader body ( docs/PARTICLE_LIGHTING_DESIGN.md A1 - A4, .53 hybrid: 14 ). Included by the per-mode
// wrappers after they define NLC_PTCL_MODE ( Blender_Particle blend id: 1 BLEND, 2 ADD, 3 MUL, 4 MUL_2X, 5 ALPHA-ADD ).
// Without the engine values ( nlc_ptcl_env.w = 0: switch off, ssfx_compare, UI tile ) it equals particle.ps, plus the
// fog of the additive / multiplicative modes when nlc_ptcl_env2.z is set.

#include "common.h"
#include "nlc_particle.h"

#ifndef NLC_PTCL_MODE
#define NLC_PTCL_MODE 1
#endif

struct p_particle_out
{
    float4 main : SV_Target0;
    float4 additional : SV_Target1;
};

#include "soft_particles.h"

uniform float4 nlc_ptcl_torch0; // xyz: torch position ( world ), w: 1 / range^2 ( 0 = torch off )
uniform float4 nlc_ptcl_torch1; // xyz: torch direction ( world ), w: cos of the half cone
uniform float4 nlc_ptcl_torch2; // rgb: torch colour x strength, w: cos where the cone is full

// colour factor for a lit particle: weather light from the corners ( env, particle_nlc.vs ) + the player's torch per pixel,
// blended toward 1 by the emissive share
float3 nlc_ptcl_light(float3 Pw, float env)
{
    float e = saturate(nlc_ptcl_class.x);
    float3 lit = env.xxx;

    [branch] if (nlc_ptcl_torch0.w > 0.0f && e < 0.999f)
    {
        float3 L = Pw - nlc_ptcl_torch0.xyz; // torch -> particle
        float d2 = dot(L, L);
        float att = saturate(1.0f - d2 * nlc_ptcl_torch0.w);
        att *= att;
        float cosa = dot(L * rsqrt(max(d2, 1e-4f)), nlc_ptcl_torch1.xyz);
        float spot = smoothstep(nlc_ptcl_torch1.w, nlc_ptcl_torch2.w, cosa);
        lit += nlc_ptcl_torch2.rgb * (att * spot);
    }

    lit = min(lit, 1.0f); // never brighter than the authored ( daylight ) look
    return lerp(1.0f.xxx, lerp(lit, 1.0f.xxx, e), saturate(nlc_ptcl_env.w));
}

//////////////////////////////////////////////////////////////////////////////////////////
// Pixel
p_particle_out main(v2p_nlc_particle I)
{
    p_particle_out O;

    float4 result = I.c * s_base.Sample(smp_base, I.tc0);

    result *= soft_particles_fade(I.tctexgen, I.hpos); // in a UI 3D model tile against its ground plane (soft_particles.h)

#ifdef NLC_PTCL_ROOM
    result.a *= NLC_PTCL_ROOM(I); // nlc_gas.ps
#endif

    clip(result.a - (0.01f / 255.0f));

    const bool ui_tile = ui3d_mode.x > 0.5f;
    const float fog2 = I.fog * I.fog;

#if (NLC_PTCL_MODE == 1) || (NLC_PTCL_MODE == 2) || (NLC_PTCL_MODE == 5)
    // BLEND keeps its alpha ( dark smoke still hides what is behind it ); additive modes lose colour = light added
    float3 light_k = 1.0f.xxx;
    [branch] if ((nlc_ptcl_env.w > 0.0f || nlc_ptcl_env2.w > 1.5f) && !ui_tile)
        light_k = nlc_ptcl_light(I.Pw, I.env);
    result.rgb *= light_k;
#endif
#ifdef NLC_PTCL_AFTER_LIGHT
    result.rgb = NLC_PTCL_AFTER_LIGHT(result.rgb, I); // nlc_gas.ps
#endif

    // fog: blend / alpha-add fade through alpha ( as particle.ps ); add and the multiply modes ignore alpha
    [branch] if (nlc_ptcl_env2.z > 0.5f && !ui_tile)
    {
#if NLC_PTCL_MODE == 2
        result.rgb *= fog2;
#elif NLC_PTCL_MODE == 3
        result.rgb = lerp(1.0f.xxx, result.rgb, fog2);
#elif NLC_PTCL_MODE == 4
        result.rgb = lerp(0.5f.xxx, result.rgb, fog2);
#endif
    }

    result.a *= fog2; // ForserX: Port Skyloader fog fix

#if (NLC_PTCL_MODE == 1) || (NLC_PTCL_MODE == 2) || (NLC_PTCL_MODE == 5)
    // ssfx_ptcl_debug: 1 = class ( green lit, red emissive, yellow partial ), 2 = the light factor as grey
    [branch] if (nlc_ptcl_env2.w > 0.5f && !ui_tile)
    {
        float3 dbg = nlc_ptcl_env2.w > 1.5f ? light_k : lerp(float3(0.0f, 1.0f, 0.0f), float3(1.0f, 0.0f, 0.0f), saturate(nlc_ptcl_class.x));
#if NLC_PTCL_MODE == 1
        result.rgb = dbg;
#else
        result.rgb = dbg * saturate(max(result.a, dot(result.rgb, 0.333f)) * 2.0f); // additive: keep the sprite's shape
#endif
    }
#endif

    O.main = result;

    if (result.a > 0.2)
    {
        O.additional = float4(0.0, (result.r + result.g + result.b) / 3.0f, 0.0, 1.0);
    }
    else
    {
        O.additional = float4(0.0, 0.0, 0.0, 0.0);
    }

    return O;
}
