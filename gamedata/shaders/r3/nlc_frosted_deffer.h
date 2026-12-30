// NLC: a frozen body in the g-buffer ( docs/ANOMALY_VISUALS_DESIGN.md 5.12d D ): deffer_base[_aref]_bump / _flat.ps + rime that follows its cold.
// The engine takes these shaders for such a body only ( dxRender_Visual::nlc_set_eaten, CCustomMonster::nlc_eaten ).
// L_hotness.z: whole centimetres = height of the body, fraction = share of the cold, below 0 = it thaws; w: world height of its feet,
// 10000 = the player's hands in front of the camera ( CActor::nlc_eaten ): in patches all over them, a height would make it swim when they move
#include "common.h"
#include "sload.h"
#include "nlc_eaten.h"
#include "nlc_cut.h"

Texture2D s_nlc_rime; // fx\nlc_ice_ground, g: snow

float nlc_rime_ss(float a, float b, float x) // also for a > b
{
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

#ifdef NLC_FROSTED_FLAT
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

#ifdef NLC_FROSTED_AREF
    calc_alpha_test(I.tcdh.xy, base.a);
#endif
    nlc_cut_flesh(L_hotness.w < 9000.0f ? saturate(I.RDrops.x) : 0.0f, I.position.xyz, 0.0f, 0.0f, base.rgb, Ne, gloss); // of a body without a part; his hands have rain drops there

    const float A = saturate(frac(abs(L_hotness.z)) / 0.99f), top = max(floor(abs(L_hotness.z)) * 0.01f, 0.25f);
    const float2 uv = I.tcdh.xy;
    const float3 W = mul(m_inv_V, float4(I.position.xyz, 1.0f)).xyz, N = mul((float3x3)m_inv_V, Ne);
    const float y = L_hotness.w > 9000.0f ? 0.30f : (W.y - L_hotness.w) / top, lie = saturate(N.y * 0.5f + 0.5f), nv = saturate(dot(Ne, normalize(-I.position.xyz)));
    // the pattern sits on the skin: it moves with the body
    const float no = nlc_eaten_noise(float3(uv * 9.0f, 0.5f)) * 0.62f + nlc_eaten_noise(float3(uv * 21.0f, 3.5f)) * 0.38f - 0.5f;
    const float grain = s_nlc_rime.Sample(smp_base, uv * 3.0f).g * 0.55f + nlc_eaten_noise(float3(uv * 160.0f, 7.5f)) * 0.45f;

    // legs and belly first, then the ridge of the back, at 1 all of it
    const float A2 = min(1.0f, A * 2.0f), over = max(0.0f, A * 2.0f - 1.0f);
    const float edge = A <= 0.5f ? 1.04f * A : 0.52f + (A - 0.5f) * 2.0f;
    const float legs = nlc_rime_ss(edge + 0.16f, edge - 0.30f, y + no * 0.75f) * (A > 0.5f ? min(1.0f, 0.62f + 0.76f * (A - 0.5f)) : A2 * 0.62f);
    const float ridge = nlc_rime_ss(0.70f, 0.95f, lie) * nlc_rime_ss(0.55f, 0.85f, y) * nlc_rime_ss(0.0f, 0.5f, A) * 0.55f * A2 * (0.8f + 0.4f * over);
    const float f = lerp(max(legs, ridge), 1.0f, nlc_rime_ss(0.80f, 1.0f, A));
    const float c = clamp(f * (0.10f + 0.58f * nlc_rime_ss(0.38f, 0.85f, grain * 0.85f + 0.30f * (no + 0.5f) + 0.26f * lie * lie)) + 0.20f * f * (1.0f - nv) * (1.0f - nv), 0.0f, 0.68f);

    const float wet = L_hotness.z < 0.0f ? nlc_rime_ss(0.69f, 0.30f, y + no * 0.75f) * 0.8f * (1.0f - A) * nlc_rime_ss(0.0f, 0.15f, A) : 0.0f;
    const float3 rime = pow(abs(float3(0.40f, 0.45f, 0.50f) * (0.55f + 0.75f * grain)), 0.4545f); // the drafts were computed in linear light
    const float3 D = lerp(base.rgb * (1.0f - 0.20f * wet), rime, c);

    // rime is dull, single crystals flash when the body or the eye moves
    const float2 cell = floor(uv * 210.0f);
    const float h = frac(abs(sin(dot(cell, float2(127.1f, 311.7f)))) * 43758.5f), h2 = frac(abs(sin(dot(cell, float2(269.5f, 183.3f)))) * 27183.1f);
    const float turn = frac(h2 * 9.0f + dot(normalize(I.position.xyz).xy, float2(14.0f, 9.0f)) + W.x * 3.0f);
    gloss = lerp(gloss, 0.04f, c) + 0.22f * wet;
    gloss = max(gloss, step(0.90f, h) * nlc_rime_ss(0.84f, 0.98f, turn) * f * 0.75f * saturate(1.0f - I.position.z / 9.0f));

    f_deffer O = pack_gbuffer(float4(Ne, I.position.w), float4(I.position.xyz + Ne * raised * def_virtualh, xmaterial), float4(D, gloss));
    O.Velocity = get_motion_vector(I.hpos_curr, I.hpos_old);
    return O;
}
