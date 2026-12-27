// NLC: a part of a dissolving body in the g-buffer: deffer_base[_aref]_bump / _flat.ps + nlc_eaten.h
#include "common.h"
#include "sload.h"
#include "nlc_eaten.h"

#ifdef NLC_EATEN_FLAT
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

#ifdef NLC_EATEN_AREF
    calc_alpha_test(I.tcdh.xy, base.a);
#endif

    const float S_GLOSS = gloss;
    float3 W = mul(m_inv_V, float4(I.position.xyz, 1.0f)).xyz;
    float share;
    float left = nlc_eaten_left(W, share);
    clip(left);

    float grain = nlc_eaten_noise(W * 60.0f);
    float3 D = base.rgb;
#ifdef NLC_EATEN_BONES
    D *= float3(0.90f, 0.83f, 0.71f) * (0.80f + 0.30f * grain);
    D = lerp(D, float3(0.24f, 0.11f, 0.08f), 0.55f * smoothstep(0.50f, 0.70f, nlc_eaten_noise(W * 21.0f)) * (1.0f - share)); // rags of flesh
    float rot = (1.0f - smoothstep(0.0f, 0.20f, left)) * step(0.004f, share);
    D *= lerp(1.0f.xxx, float3(0.62f, 0.60f, 0.46f), rot);
    gloss = max(gloss, 0.05f + 0.12f * rot);
#else
    float act = smoothstep(0.0f, 0.10f, share);
    float rot = (1.0f - smoothstep(0.02f, 0.30f, left)) * act;
    float raw = (1.0f - smoothstep(0.0f, 0.055f, left)) * act;
    float3 meat = float3(0.44f, 0.20f, 0.17f) * (0.75f + 0.45f * grain);
    D = lerp(D, D * float3(0.67f, 0.66f, 0.52f), rot);
    D = lerp(D, meat, raw);
    if (!front)
    {
        D = meat * 0.8f;
        raw = 1.0f;
    }
    gloss = max(gloss, (0.10f + 0.16f * rot + 0.10f * raw) * act * (0.4f + 0.6f * grain)); // wet
    if (nlc_eaten_dry()) // a black net spreads over it, the flesh between shrinks to something like bark
    {
        float net = nlc_eaten_net_here, spread = smoothstep(0.0f, 0.10f, share + 0.05f * nlc_eaten_noise(W * 5.0f) * step(0.002f, share)), parch = smoothstep(0.03f, 0.40f, share);
        D = front ? base.rgb : float3(0.10f, 0.075f, 0.06f);
        D = lerp(D, dot(D, float3(0.3f, 0.5f, 0.2f)) * float3(0.60f, 0.50f, 0.43f) * (0.65f + 0.6f * grain), parch);
        D = lerp(D, float3(0.030f, 0.024f, 0.021f) * (0.6f + 0.8f * grain), max(net * spread, 1.0f - smoothstep(0.0f, 0.05f, left)) * step(0.002f, share));
        gloss = lerp(front ? min(S_GLOSS, 1.0f) : 0.02f, 0.02f, max(parch, net * spread));
    }
#endif
    if (!front)
        Ne = -Ne;

    f_deffer O = pack_gbuffer(float4(Ne, I.position.w), float4(I.position.xyz + Ne * raised * def_virtualh, xmaterial), float4(D, gloss));
    O.Velocity = get_motion_vector(I.hpos_curr, I.hpos_old);
    return O;
}
