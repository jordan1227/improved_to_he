#include "common.h"
#include "nlc_film.h"

// NLC: a card on the ground ( nlc_film.h )

struct vv
{
    float4 P : POSITION;
    float2 tc : TEXCOORD0;
    float4 c : COLOR0;
};

uniform float4x4 mVPTexgen;

v2p_nlc_film main(vv v)
{
    v2p_nlc_film o;

    o.hpos = mul(m_WVP, v.P); // input in world coords
    o.hpos.xy = get_taa_jitter(o.hpos);
    o.tc0 = v.tc;
    o.c = unpack_D3DCOLOR(v.c);
    o.tctexgen = mul(mVPTexgen, v.P);
    o.tctexgen.z = o.hpos.z;
    o.fog = saturate(calc_fogging(v.P));
    o.Pw = v.P.xyz;

    return o;
}
