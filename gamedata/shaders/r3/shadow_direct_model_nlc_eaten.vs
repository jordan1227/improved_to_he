#include "common.h"
#include "skin.h"

// NLC: shadow_direct_model.vs + world position for the holes of a dissolving body ( nlc_eaten.h )
struct v2p_nlc_eaten_shadow
{
#ifndef USE_HWSMAP
    float depth : TEXCOORD1;
#endif
    float3 Pw : TEXCOORD0;
    float4 hpos : SV_Position;
};

v2p_nlc_eaten_shadow _main(v_model I)
{
    v2p_nlc_eaten_shadow O;
    O.hpos = mul(m_WVP, I.P);
    O.Pw = mul(m_W, I.P).xyz;
#ifndef USE_HWSMAP
    O.depth = O.hpos.z;
#endif
    return O;
}

#ifdef SKIN_NONE
v2p_nlc_eaten_shadow main(v_model v) { return _main(v); }
#endif

#ifdef SKIN_0
v2p_nlc_eaten_shadow main(v_model_skinned_0 v) { return _main(skinning_0(v)); }
#endif

#ifdef SKIN_1
v2p_nlc_eaten_shadow main(v_model_skinned_1 v) { return _main(skinning_1(v)); }
#endif

#ifdef SKIN_2
v2p_nlc_eaten_shadow main(v_model_skinned_2 v) { return _main(skinning_2(v)); }
#endif

#ifdef SKIN_3
v2p_nlc_eaten_shadow main(v_model_skinned_3 v) { return _main(skinning_3(v)); }
#endif

#ifdef SKIN_4
v2p_nlc_eaten_shadow main(v_model_skinned_4 v) { return _main(skinning_4(v)); }
#endif
