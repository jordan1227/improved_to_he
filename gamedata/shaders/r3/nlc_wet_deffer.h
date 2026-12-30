// NLC: a body that comes out of Kisel in the g-buffer ( docs/ANOMALY_VISUALS_DESIGN.md 5.11c F, the draft is make_film_boar.py ): deffer_base[_aref]_bump / _flat.ps +
// a glossy film on its legs with single runs above it. It dries from the top down while the slowness goes.
// The engine takes these shaders for such a body only ( dxRender_Visual::nlc_set_eaten, CCustomMonster::nlc_eaten ).
// L_hotness.z: whole centimetres = height of the body, fraction = how much film; w: world height of its feet
#include "common.h"
#include "sload.h"
#include "nlc_eaten.h"
#include "nlc_cut.h"

float nlc_wet_ss(float a, float b, float x) // also for a > b
{
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

float nlc_wet_height(float2 uv) { return nlc_eaten_noise(float3(uv * 30.0f, 2.5f)) * 0.6f + nlc_eaten_noise(float3(uv.x * 80.0f, uv.y * 80.0f + timers.x * 0.15f, 5.5f)) * 0.4f; }

#ifdef NLC_WET_FLAT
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

#ifdef NLC_WET_AREF
    calc_alpha_test(I.tcdh.xy, base.a);
#endif
    nlc_cut_flesh(saturate(I.RDrops.x), I.position.xyz, 0.0f, 0.0f, base.rgb, Ne, gloss); // of a body without a part

    const float A = saturate(frac(abs(L_hotness.z)) / 0.99f), high = max(floor(abs(L_hotness.z)) * 0.01f, 0.25f);
    const float2 uv = I.tcdh.xy;
    const float3 W = mul(m_inv_V, float4(I.position.xyz, 1.0f)).xyz;
    const float y = (W.y - L_hotness.w) / high, top = 0.46f * pow(max(A, 1e-3f), 0.8f) - 0.04f;

    float3 D = base.rgb;
    [branch] if (A > 0.003f && y < top + 0.32f)
    {
        // ragged edge about a third of the way up, single runs above it; the pattern sits on the skin
        const float no = nlc_eaten_noise(float3(uv * 8.0f, 0.5f)) * 0.62f + nlc_eaten_noise(float3(uv * 17.0f, 3.5f)) * 0.38f - 0.5f;
        const float fine = nlc_eaten_noise(float3(uv * 46.0f, 1.5f)) - 0.5f;
        float f = nlc_wet_ss(top + 0.07f, top - 0.10f, y + no * 0.42f + fine * 0.06f) * min(1.0f, A * 2.2f);
        const float run = nlc_wet_ss(0.72f, 0.80f, nlc_eaten_noise(float3(uv.x * 34.0f, uv.y * 5.0f + timers.x * 0.10f, 9.5f)));
        f = max(f, run * nlc_wet_ss(top + 0.20f, top, y) * nlc_wet_ss(top - 0.12f, top, y) * min(1.0f, A * 2.0f) * 0.8f);

        // it lies in folds and lumps; far away they would only flicker
        const float k = f * 2.4f * saturate(1.3f - I.position.z / 14.0f), e = 0.004f, h = nlc_wet_height(uv);
        const float3 t1 = normalize(cross(Ne, float3(0.0f, 1.0f, 0.01f)) + 1e-5f), t2 = cross(Ne, t1);
        Ne = normalize(Ne - (t1 * (nlc_wet_height(uv + float2(e, 0.0f)) - h) + t2 * (nlc_wet_height(uv + float2(0.0f, e)) - h)) * k);

        // darker, a trace of violet; the draft was computed in linear light
        const float3 lin = pow(max(D, 1e-4f), 2.2f) * (1.0f - 0.5f * f);
        D = pow(lerp(lin, float3(0.074f, 0.064f, 0.082f), 0.42f * f), 0.4545f);
        const float nv = saturate(dot(Ne, normalize(-I.position.xyz)));
        gloss = lerp(gloss, 0.62f + 0.30f * (1.0f - nv) * (1.0f - nv), f);
    }

    f_deffer O = pack_gbuffer(float4(Ne, I.position.w), float4(I.position.xyz + Ne * raised * def_virtualh, xmaterial), float4(D, gloss));
    O.Velocity = get_motion_vector(I.hpos_curr, I.hpos_old);
    return O;
}
