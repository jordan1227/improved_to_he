// NLC: a mutant without the part that was cut off, in the g-buffer ( nlc_cut.h ): deffer_base[_aref]_bump / _flat.ps + the flesh.
// The engine takes these shaders for such a body only ( dxRender_Visual::nlc_set_eaten, CCustomMonster::nlc_eaten ).
// L_hotness.z: 1 = with a bone in it, 2 = flesh only; w: how dry it is
#include "common.h"
#include "sload.h"
#include "nlc_eaten.h"
#include "nlc_cut.h"

#ifdef NLC_CUT_FLAT
f_deffer main(p_flat I)
{
    float4 base = tbase(I.tcdh.xy);
    float3 Ne = normalize((float3)I.N.xyz);
    float gloss = def_gloss;
    float raised = 0.5f;
#else
f_deffer main(p_bumped I)
{
    surface_bumped S = sload(I);
    float4 base = S.base;
    float3 Ne = normalize(mul(float3x3(I.M1, I.M2, I.M3), S.normal));
    float gloss = S.gloss;
    float raised = S.height;
#endif

    const float cut = saturate(I.RDrops.x);
#ifdef NLC_CUT_AREF
    calc_alpha_test(I.tcdh.xy, cut > 0.12f ? 1.0f : base.a);
#endif

    float3 D = base.rgb;
    nlc_cut_flesh(cut, I.position.xyz, L_hotness.z < 1.5f ? 1.0f : 0.0f, saturate(L_hotness.w), D, Ne, gloss);

    f_deffer O = pack_gbuffer(float4(Ne, I.position.w), float4(I.position.xyz + Ne * raised * def_virtualh, xmaterial), float4(D, gloss));
    O.Velocity = get_motion_vector(I.hpos_curr, I.hpos_old);
    return O;
}
