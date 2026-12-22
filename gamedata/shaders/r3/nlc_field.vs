// NLC: a small field of the burer, sprite ( nlc_shield.h )
#define NLC_FIELD
#include "nlc_shield.h"

struct vv
{
    float4 P : POSITION;
    float2 tc : TEXCOORD0;
    float4 c : COLOR0;
};

uniform float4x4 mVPTexgen;

v2p_nlc_shield main(vv v)
{
    v2p_nlc_shield o;

    o.hpos = mul(m_WVP, v.P); // input in world coords
    o.hpos.xy = get_taa_jitter(o.hpos);

    o.tc = v.tc;
    o.c = unpack_D3DCOLOR(v.c);

    o.tctexgen = mul(mVPTexgen, v.P);
    o.tctexgen.z = o.hpos.z;

    o.fog = saturate(calc_fogging(v.P));

    o.Pw = v.P.xyz;
    // the sprite spans the camera's right ( u ) and top ( v = 0 ) by NLC_SHIELD_HALF each way ( ParticleRenderStream )
    o.C = v.P.xyz - m_V[0].xyz * ((v.tc.x * 2.0f - 1.0f) * NLC_SHIELD_HALF) - m_V[1].xyz * ((1.0f - v.tc.y * 2.0f) * NLC_SHIELD_HALF);
    return o;
}
