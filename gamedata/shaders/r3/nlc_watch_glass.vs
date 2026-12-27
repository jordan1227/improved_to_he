#include "common.h"
#include "skin.h"
#include "screenspace_fog.h"

// NLC: model_env_lq.vs of the base game for the glass of the watch, plus where a vertex lies on the face ( nlc_watch_glass.h ). The uv of the glass is turned
// differently between the hands models; the clock's uv is the common space. There are three watches: the usual one, of the exoskeletons and of wpn_hand_ddd.
// All 35 hands have the glass on one bone, so its vertices as they were modelled tell which: each glass is flat to 0.001 mm and lies in a plane of its own.

struct vf
{
    float2 tc0 : TEXCOORD0; // base
    float3 tc1 : TEXCOORD1; // environment
    float4 tc2 : TEXCOORD2; // xy: on the face as the display sees it, zw: on this glass, 1 = its rim
    float3 c0 : COLOR0; // color
    float fog : FOG;
    float4 hpos : SV_Position;
};

static const float4 plane_of[3] = {float4(0.87976027f, 0.21850947f, 0.42222681f, 0.19088640f), float4(-0.85502775f, -0.44429330f, -0.26745283f, -0.27754567f), float4(0.03449734f, -0.15007537f, -0.98807253f, -0.08455408f)};
static const float4 clock_u[3] = {float4(-22.55722f, -10.00239f, 52.17704f, -22.85858f), float4(-12.95526f, -0.04871f, 41.51341f, -14.81840f), float4(57.07767f, -7.94936f, 3.20020f, 27.85727f)};
static const float4 clock_v[3] = {float4(28.63762f, -101.59229f, -7.09449f, -13.75191f), float4(33.82325f, -71.41280f, 10.47180f, -8.19618f), float4(-15.27640f, -103.57177f, 15.19801f, -23.15023f)};
static const float4 rim_of[3] = {float4(0.4906f, 1.1733f, 1.0053f, 1.8428f), float4(0.4892f, 1.2036f, 0.9272f, 1.6708f), float4(0.4933f, 0.9539f, 1.0053f, 1.8428f)}; // middle and half size in the clock's uv

float4 on_face(float3 P, float2 tc)
{
    const float4 p = float4(P, 1.0f);
    const float3 off = abs(float3(dot(p, plane_of[0]), dot(p, plane_of[1]), dot(p, plane_of[2])));
    const int k = off.x <= off.y && off.x <= off.z ? 0 : off.y <= off.z ? 1 : 2;
    float2 c = float2(dot(p, clock_u[k]), dot(p, clock_v[k]));
    if (min(off.x, min(off.y, off.z)) > 0.0005f) // hands nobody knows yet: as the usual glass is turned
        c = float2(1.34f * tc.x - 1.718f * tc.y + 0.679f, 3.148f * tc.x + 2.457f * tc.y - 1.629f);
    return float4((c - rim_of[0].xy) / rim_of[0].zw, (c - rim_of[k].xy) / rim_of[k].zw);
}

vf _main(v_model v, float3 P)
{
    vf o;

    float4 pos = v.P;
    float3 pos_w = mul(m_W, pos);
    float3 norm_w = normalize(mul(m_W, v.N));

    o.hpos = mul(m_WVP, pos); // xform, input in world coords
    o.hpos.xy = get_taa_jitter(o.hpos);

    o.tc0 = v.tc.xy; // copy tc
    o.tc1 = calc_reflection(pos_w, norm_w);
    o.tc2 = on_face(P, v.tc.xy);
    o.c0 = calc_model_lq_lighting(float3(0, 1, 0)); // SSS 14.5 - Improve the illumination a little using a fake normal

    o.fog = saturate(calc_fogging(float4(pos_w, 1))); // fog, input in world coords
#ifdef SSFX_FOG
    o.fog = SSFX_FOGGING(1.0 - o.fog, pos.y); // Add SSFX Fog
#endif
    return o;
}

/////////////////////////////////////////////////////////////////////////
#ifdef SKIN_NONE
vf main(v_model v) { return _main(v, v.P.xyz); }
#endif

#ifdef SKIN_0
vf main(v_model_skinned_0 v) { return _main(skinning_0(v), v.P.xyz); }
#endif

#ifdef SKIN_1
vf main(v_model_skinned_1 v) { return _main(skinning_1(v), v.P.xyz); }
#endif

#ifdef SKIN_2
vf main(v_model_skinned_2 v) { return _main(skinning_2(v), v.P.xyz); }
#endif

#ifdef SKIN_3
vf main(v_model_skinned_3 v) { return _main(skinning_3(v), v.P.xyz); }
#endif

#ifdef SKIN_4
vf main(v_model_skinned_4 v) { return _main(skinning_4(v), v.P.xyz); }
#endif
