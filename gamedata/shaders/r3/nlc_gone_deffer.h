// NLC: the body of a poltergeist that shows or hides itself ( docs/POLTERGEIST_DESIGN.md 11.9 ) in the g-buffer: deffer_base[_aref]_bump / _flat.ps + what is
// gone of it. The engine takes these shaders only while that happens ( CPoltergeist::nlc_eaten ), or for as long as it is seen, with its own look.
// L_hotness.z, w: nlc_skin.h
#include "common.h"
#include "sload.h"
#include "nlc_skin.h"

#ifdef NLC_GONE_FLAT
f_deffer main(p_flat I, bool front : SV_IsFrontFace)
{
    float4 base = tbase(I.tcdh.xy);
    float3 Ne = normalize((float3)I.N.xyz);
    float gloss = def_gloss;
    float raised = 0.5f;
#else
f_deffer main(p_bumped I, bool front : SV_IsFrontFace)
{
    surface_bumped S = sload(I);
    float4 base = S.base;
    float3 Ne = normalize(mul(float3x3(I.M1, I.M2, I.M3), S.normal));
    float gloss = S.gloss;
    float raised = S.height;
#endif

#ifdef NLC_GONE_AREF
    calc_alpha_test(I.tcdh.xy, base.a);
#endif

    const bool fire = nlc_skin_fire();
    const float share = nlc_skin_gone(), look = nlc_skin_look();
    const float3 W = mul(m_inv_V, float4(I.position.xyz, 1.0f)).xyz;
    const float left = nlc_skin_left(W, fire, share); // m to the edge, below 0 = gone
    clip(left);

    float3 D = base.rgb;
    [branch] if (fire && look > 0.01f) // burnt; what glows of it: nlc_skin_glow.ps
    {
        const float burnt = saturate(look * 1.6f) * 0.92f;
        D = lerp(D, pow(nlc_skin_coal(I.tcdh.xy), 0.4545f), burnt);
        gloss = lerp(gloss, 0.12f, burnt);
    }
    const float edge = share <= 0.002f ? 0.0f : 1.0f - smoothstep(0.0f, 0.16f, left), rim = share <= 0.002f ? 0.0f : 1.0f - smoothstep(0.0f, 0.045f, left);
    if (fire) // charred, the very edge glows
        D = lerp(lerp(D, 0.02f, edge), float3(1.0f, 0.42f, 0.08f), rim);
    else // it turns pale and clear before it goes
        D = lerp(D, float3(0.62f, 0.80f, 1.0f), max(edge * 0.8f, rim));
    if (!front)
        Ne = -Ne;

    f_deffer O = pack_gbuffer(float4(Ne, I.position.w), float4(I.position.xyz + Ne * raised * def_virtualh, xmaterial), float4(D, gloss));
    O.Velocity = get_motion_vector(I.hpos_curr, I.hpos_old);
    return O;
}
