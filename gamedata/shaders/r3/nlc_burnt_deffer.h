// NLC: his sooty hands and charred bodies in the g-buffer ( nlc_burnt.h ): deffer_base[_aref]_bump / _flat.ps + scorched cloth, black patches, some ash
#include "common.h"
#include "sload.h"
#include "nlc_burnt.h"
#include "nlc_cut.h"

#ifdef NLC_BURNT_FLAT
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

#ifdef NLC_BURNT_AREF
    calc_alpha_test(I.tcdh.xy, base.a);
#endif
    nlc_cut_flesh(nlc_burnt_body() ? saturate(I.RDrops.x) : 0.0f, I.position.xyz, 0.0f, 0.0f, base.rgb, Ne, gloss); // of a body without a part; his hands have rain drops there

    const float2 uv = I.tcdh.xy;
    const float e = nlc_burnt_front(uv), on = nlc_burnt_ss(0.0f, 0.05f, nlc_burnt_share());
    float3 D = pow(abs(base.rgb), 2.2f); // worked out in linear light, as the film was

    [branch] if (nlc_burnt_body())
    {
        const float2 q = uv * nlc_burnt_scale();
#ifdef NLC_BURNT_AREF
        clip(base.a - 0.97f * nlc_burnt_ss(-0.12f, 0.35f, e) * on); // its fur burns away
#endif
        const float charred = nlc_burnt_ss(0.0f, 0.06f, e) * on, grain = nlc_eaten_noise(float3(q * 340.0f, 1.5f));
        const float cr = abs(nlc_burnt_fb(q * 26.0f + 3.7f) - 0.5f), fine = abs(nlc_burnt_fb(q * 60.0f + 9.1f) - 0.5f);
        const float crack = max(nlc_burnt_ss(0.030f, 0.0f, cr), 0.6f * nlc_burnt_ss(0.035f, 0.0f, fine));
        const float grey = nlc_burnt_ss(0.52f, 0.74f, nlc_burnt_fb(q * 40.0f + 21.0f) * 0.7f + grain * 0.3f) * charred;
        float3 black = D * float3(0.13f, 0.11f, 0.10f) + float3(0.0045f, 0.0040f, 0.0038f);
        black *= lerp(1.0f, 0.25f, crack);
        black = lerp(black, float3(0.075f, 0.070f, 0.066f) * (0.4f + grain) * 0.8f, grey * 0.55f);
        D = lerp(D, D * float3(0.55f, 0.42f, 0.32f), nlc_burnt_ss(-0.12f, 0.0f, e) * on);
        D = pow(abs(lerp(D, black, charred)), 0.4545f);
        gloss = lerp(gloss, 0.055f * (1.0f - grey), charred);
        const float3 rough = float3(nlc_eaten_noise(float3(q * 130.0f, 2.5f)), nlc_eaten_noise(float3(q * 130.0f, 17.5f)), nlc_eaten_noise(float3(q * 130.0f, 31.5f))) - 0.5f;
        Ne = normalize(Ne + rough * 0.5f * charred);
    }
    else
    {
    const float scorched = nlc_burnt_ss(-0.09f, 0.0f, e) * on, burnt = nlc_burnt_ss(0.0f, 0.05f, e) * on;
    const float weave = saturate(0.55f + 2.2f * (nlc_eaten_noise(float3(uv * 340.0f, 1.5f)) - 0.5f));
    const float ash = nlc_burnt_ss(0.56f, 0.74f, nlc_eaten_noise(float3(uv * 60.0f, 21.5f)) * 0.7f + nlc_eaten_noise(float3(uv * 150.0f, 2.5f)) * 0.3f) * burnt;

    const float lum = dot(D, 0.333f);
    float3 coal = D * float3(0.20f, 0.175f, 0.16f) + 0.0006f;
    coal = lerp(coal, float3(0.040f, 0.037f, 0.034f) * (0.35f + weave) * (0.3f + saturate(lum * 9.0f)), ash * 0.6f);
    D = lerp(D, D * float3(0.62f, 0.50f, 0.40f), scorched);
    D = pow(abs(lerp(D, coal, burnt)), 0.4545f);
    gloss = lerp(gloss, min(gloss, 0.03f), burnt);
    }

    f_deffer O = pack_gbuffer(float4(Ne, I.position.w), float4(I.position.xyz + Ne * raised * def_virtualh, xmaterial), float4(D, gloss));
    O.Velocity = get_motion_vector(I.hpos_curr, I.hpos_old);
    return O;
}
