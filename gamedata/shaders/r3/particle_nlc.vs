#include "common.h"
#include "nlc_particle.h"

// NLC: particle.vs + world position for the lit particle pixel shaders ( nlc_particle_ps.h ). .53 hybrid lighting
// ( docs/PARTICLE_LIGHTING_DESIGN.md 14 ): the weather light ( ambient + sun x sky access, curve, floor ) is worked out
// here at each corner and blended across the card; only the torch stays per pixel.

// rain depth map ( $user$smap_rain ), the same test as ssfx_fog_map_open in ssfx_fog_atmo.h; vertex stage only, read with
// Load ( no sampler ) as a manual 2x2 gather
uniform float4 ssfx_fog_map; // y: map depth per metre, z: map texel size in metres
uniform float4x4 ssfx_fog_map_xf; // world -> map ( uv, depth )
Texture2D s_fog_map;

// 1 = open sky above Pw, 0 = covered; the camera's openness when the map was not drawn this frame
float nlc_ptcl_open(float3 Pw)
{
    float open = nlc_ptcl_env2.y;
    [branch] if (nlc_ptcl_env2.x > 0.5f)
    {
        float4 p = mul(ssfx_fog_map_xf, float4(Pw, 1.0f));
        p.xyz /= p.w;
        if (all(p.xy > 0.0f) && all(p.xy < 1.0f))
        {
            uint w, h;
            s_fog_map.GetDimensions(w, h);
            const int2 hi = int2(w, h) - 1;
            const int2 t = clamp(int2(floor(p.xy * float2(w, h) - 0.5f)), 0, hi);
            const int2 t1 = min(t + 1, hi);
            float4 d4;
            d4.x = s_fog_map.Load(int3(t.x, t1.y, 0)).r;
            d4.y = s_fog_map.Load(int3(t1.x, t1.y, 0)).r;
            d4.z = s_fog_map.Load(int3(t1.x, t.y, 0)).r;
            d4.w = s_fog_map.Load(int3(t.x, t.y, 0)).r;
            open = dot(step(p.z - max(0.3f, ssfx_fog_map.z) * ssfx_fog_map.y, d4), 0.25f);
        }
    }
    return open;
}

// weather light of a lit particle at this corner: floor .. 1
float nlc_ptcl_env_light(float3 Pw)
{
    float sky = 1.0f - saturate(nlc_ptcl_class.y) * nlc_ptcl_env3.y; // an anomaly in a room ( docs/PARTICLE_LIGHTING_DESIGN.md 16 )
    float env = saturate(nlc_ptcl_env.x * sky + nlc_ptcl_env.y * nlc_ptcl_open(Pw));
    return max(pow(env, max(nlc_ptcl_env3.x, 0.1f)), nlc_ptcl_env.z);
}

struct vv
{
    float4 P : POSITION;
    float2 tc : TEXCOORD0;
    float4 c : COLOR0;
};

uniform float4x4 mVPTexgen;
#ifdef NLC_PTCL_AT_CAMERA
uniform float4 nlc_hud_camera;
#endif

v2p_nlc_particle main(vv v)
{
    v2p_nlc_particle o;

    o.hpos = mul(m_WVP, v.P); // xform, input in world coords
    o.hpos.xy = get_taa_jitter(o.hpos);

    o.tc0 = v.tc; // copy tc
    o.c = unpack_D3DCOLOR(v.c); // copy color

    o.tctexgen = mul(mVPTexgen, v.P);
    o.tctexgen.z = o.hpos.z;

    o.fog = saturate(calc_fogging(v.P)); // ForserX (Port SkyLoader fog fix): fog, input in world coords

    o.Pw = v.P.xyz;
#ifdef NLC_PTCL_AT_CAMERA // nlc_smoke_hud.vs
    o.Pw += nlc_hud_camera.xyz;
#endif

    o.env = 1.0f;
    [branch] if (nlc_ptcl_env.w > 0.0f || nlc_ptcl_env2.w > 1.5f)
        o.env = nlc_ptcl_env_light(o.Pw);

    return o;
}
