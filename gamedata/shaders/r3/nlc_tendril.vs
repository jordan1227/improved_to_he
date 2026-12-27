#include "common.h"
#include "nlc_tendril.h"

// NLC: tubes and cards in world coordinates ( nlc_tendril.h )
v2p_nlc_tendril main(vv_nlc_tendril v)
{
    v2p_nlc_tendril o;
    o.hpos = mul(m_WVP, float4(v.P, 1.0f));
    o.Pw = float4(v.P, o.hpos.w);
    o.hpos.xy = get_taa_jitter(o.hpos);
    o.a = v.a;
    o.b = v.b;
    o.hot = v.hot;
    o.N = v.N;
    return o;
}
