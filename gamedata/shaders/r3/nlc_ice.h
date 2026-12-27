#ifndef NLC_ICE_H
#define NLC_ICE_H

// NLC: the ground of Snezhnaya ( docs/ANOMALY_VISUALS_DESIGN.md 5.12b, c ): rime, clear ice with depth, running cracks. A card as in nlc_film.h; its colour is the
// state of the zone ( CMosquitoBald::nlc_ice_update ): red the fuse, green how much is gone after the burst, blue how far it has grown back, alpha its share.
// The strength follows from the radius the card was made for: 3 m weak .. 4 m strong. s_base: r cracks, g snow, b, a clouds in the ice.
// In the rain a glaze of clear dark ice grows between the rime ( nlc_ptcl_touch.w, 5.11e E ).
// NLC_ICE_SOFT ( nlc_ice_soft.ps ): on grass and earth nothing cracks, there only the white runs outwards ( 5.12g B )

#include "nlc_film.h"

Texture2D s_ice_noise; // fx\nlc_film_noise
uniform float4 nlc_ptcl_touch; // per draw, w: how far the glaze of the rain has grown 0 .. 1 ( CMosquitoBald::nlc_ice_glaze_update )

float4 nlc_ice_cloud(SNlcFilm F, float2 at, float k) { return s_ice_noise.SampleGrad(smp_base, at * k / 8.0f, F.dx * k / 8.0f, F.dy * k / 8.0f); }
float nlc_ice_grain(SNlcFilm F, float2 at, float k) { return s_ice_noise.SampleGrad(smp_base, at * k / 32.0f, F.dx * k / 32.0f, F.dy * k / 32.0f).b; }
float4 nlc_ice_tex(SNlcFilm F, float2 at, float size) { return s_base.SampleGrad(smp_base, at / size, F.dx / size, F.dy / size); } // size: m per tile

struct SNlcIce
{
    float rime, ice, crack, wet; // 0 .. 1
};

float nlc_ice_tier() { return saturate(nlc_ptcl_at.w / (1.3f * max(nlc_ptcl_up.w, 0.1f)) - 3.0f); } // 0 weak .. 1 strong, by the size the card was made for ( up.w: its scale )
float nlc_ice_3(float t, float a, float b, float c) { return t < 0.5f ? lerp(a, b, t * 2.0f) : lerp(b, c, t * 2.0f - 1.0f); } // weak, average, strong

// ice2_scene.py, State2.field: thin and broken, never past 0.95 of the zone. One outline for all states ( 5.12e A ): what grows, is torn off and comes back is
// the rime at rest of this strength; only thin cracks run on to the edge, there it catches
SNlcIce nlc_ice_at(SNlcFilm F, float2 x, float4 state)
{
    const float R = nlc_ptcl_at.w / 1.3f, t = nlc_ice_tier(), fuse = state.r, gone = state.g, back = state.b;
    const float r0 = F.r * R;
    const float w = nlc_ice_cloud(F, x, 0.75f).r - 0.5f, j = nlc_ice_grain(F, x, 2.6f) - 0.5f;
    const float in_ = nlc_ss(0.93f, nlc_ice_3(t, 0.35f, 0.50f, 0.62f), F.r + w * 0.55f + j * 0.14f) * nlc_ss(0.97f, 0.86f, F.r);
    const float p = nlc_ice_cloud(F, x + 5.0f, 1.25f).g + (nlc_ice_grain(F, x, 8.0f) - 0.5f) * 0.14f;

    SNlcIce I;
    I.rime = in_ * nlc_ss(nlc_ice_3(t, 0.48f, 0.40f, 0.32f), nlc_ice_3(t, 0.76f, 0.72f, 0.68f), p) * nlc_ice_3(t, 0.75f, 0.90f, 1.0f);
    I.ice = t < 0.25f ? 0.0f : nlc_ss(nlc_ice_3(t, 0.50f, 0.50f, 0.66f), nlc_ice_3(t, 0.18f, 0.18f, 0.28f), F.r + w * 0.5f) *
            nlc_ss(nlc_ice_3(t, 0.50f, 0.50f, 0.38f), nlc_ice_3(t, 0.60f, 0.60f, 0.50f), nlc_ice_cloud(F, x + 3.0f, 0.9f).g);
    I.crack = I.wet = 0.0f;

    // rain freezes to clear ice, first in the hollows between the rime, in patches with a torn edge; soaked rime gets darker. Limits: quantiles of the noise, 45 / 60 / 78 % at last
    [branch] if (nlc_ptcl_touch.w > 0.004f)
    {
        const float g = saturate(nlc_ptcl_touch.w);
        const float rim = nlc_ss(0.90f, 0.52f, F.r + w * 0.95f + j * 0.30f) * nlc_ss(0.97f, 0.88f, F.r);
        const float q = 0.72f * nlc_ice_cloud(F, x + 11.0f, 1.1f).g + 0.28f * nlc_ice_grain(F, x + 3.0f, 6.0f);
        const float lim = lerp(0.80f, nlc_ice_3(t, 0.48f, 0.42f, 0.37f), g);
        const float a = nlc_ss(lim, lim + 0.07f, q - 0.22f * (1.0f - rim)) * nlc_ss(0.0f, 0.25f, rim);
        I.rime *= 1.0f - 0.75f * a;
        I.ice = max(I.ice, a * nlc_ice_3(t, 0.80f, 0.92f, 1.0f));
        I.wet = 0.25f * g * rim * (1.0f - a);
    }

    const float jag = (nlc_ice_cloud(F, x + 2.0f, 1.9f).g - 0.5f) * 2.4f;
    // never compare the state with exactly 1: a corner's 1 arrives a little below it in half of the pixels, and that flickers ( 5.12g A )
    if (fuse > 0.0f && back <= 0.0f && gone < 0.998f)
    {
        // the cracks run ahead of the rime, faster and faster, never as a ring
        const float front = R * 0.95f * pow(abs(fuse), 1.9f);
        const float d = r0 + (w + jag + j * 0.5f) * min(1.0f, front / 1.2f);
        const float edge = nlc_ss(1.0f, 0.84f, F.r + w * 0.2f);
        const float out_ = nlc_ss(0.96f, nlc_ice_3(t, 0.46f, 0.68f, 0.90f), F.r + w * 0.45f + j * 0.14f) * nlc_ss(0.98f, 0.88f, F.r);
        const float run = nlc_ss(front + 0.05f, front - 0.45f, d + 0.75f * (1.0f - fuse)) * out_;
        I.rime = max(I.rime, run * nlc_ss(0.0f, 0.10f, fuse) *
            (nlc_ice_3(t, 0.12f, 0.24f, 0.40f) + nlc_ice_3(t, 0.62f, 0.60f, 0.50f) * nlc_ss(nlc_ice_3(t, 0.36f, 0.31f, 0.26f), nlc_ice_3(t, 0.60f, 0.55f, 0.50f), p)));
#ifndef NLC_ICE_SOFT
        I.crack = nlc_ss(front + 0.10f, front - 0.05f, d - 0.35f) * edge * lerp(nlc_ice_3(t, 0.50f, 0.65f, 0.85f), 1.0f, out_) * (0.40f + 0.60f * exp(-max(front - d, 0.0f) / 0.9f)) * nlc_ss(0.0f, 0.10f, fuse);
#endif
    }
    if (gone > 0.0f)
    {
        // the crust is torn off from the middle outwards ( CMosquitoBald::nlc_ice_update ), some pieces hold a little longer; it grows back the same way
        const float e = (R * nlc_ice_3(t, 0.80f, 0.92f, 1.0f) + 1.6f) * gone;
        const float torn = nlc_ss(e, e - 0.45f, r0 + (w * 1.1f + jag * 0.30f + j * 0.5f) * min(1.0f, e) + 0.5f * nlc_ss(0.58f, 0.76f, p));
        const float off = gone >= 1.0f ? 1.0f : 1.0f - (1.0f - torn) * (1.0f - nlc_ss(0.85f, 1.0f, gone));
        float k = 1.0f - off * (1.0f - 0.08f * nlc_ss(0.60f, 0.75f, p));
        const float soaked = I.wet; // by the rain: goes and comes back with the crust
        I.wet = in_ * off;
        if (back > 0.0f)
        {
            // the rime at rest, uncovered from the middle; the mask has passed the last of it before back is 1, so nothing jumps then ( deffer_grass.vs: the same )
            const float b = (R + 4.2f) * back - 1.2f, g = back >= 0.999f ? 1.0f : nlc_ss(b, b - 0.8f, r0 + w * 1.1f + jag * 0.55f);
            k = max(k, g);
            I.wet *= 1.0f - g;
        }
        I.wet += soaked * k;
        I.rime *= k;
        I.ice *= k;
        I.crack *= k;
    }
    return I;
}

float3 nlc_ice_gamma(float3 c) { return pow(max(c, 0.0f), 0.4545f); } // the drafts were computed in linear light

// rime: grows in tufts, the ground shows through, thinner over clear ice. x: how much it covers, y: its grain
float2 nlc_ice_rime(SNlcFilm F, float2 x, SNlcIce I)
{
    const float t = nlc_ice_tier();
    const float fine = nlc_ice_tex(F, x + float2(3.3f, 1.7f), 0.55f).g;
    const float grain = 0.30f * nlc_ice_tex(F, x, 1.9f).g + 0.26f * fine + 0.24f * nlc_ice_tex(F, x * 1.3f + float2(9.0f, 0.0f), 0.19f * 1.3f).g + 0.20f * nlc_ice_grain(F, x, 47.0f);
    const float tuft = nlc_ss(0.84f - 0.46f * I.rime, 1.06f - 0.30f * I.rime, grain + 0.12f);
    const float fern = 1.0f - saturate(abs(nlc_ice_cloud(F, x + 1.2f * nlc_ice_cloud(F, x, 2.0f).r, 4.6f).r - 0.5f) * 7.0f);
    const float k = nlc_ice_3(t, 0.45f, 0.50f, 0.55f) * clamp(tuft * (0.20f + grain) + 0.30f * fern * I.rime, 0.0f, 1.25f) * nlc_ss(0.0f, 0.75f, I.rime + 0.5f * (grain - 0.5f)) *
        nlc_ss(0.0f, 0.04f, I.rime) * (1.0f - 0.85f * nlc_ss(0.15f, 0.75f, I.ice));
    return float2(k, fine);
}

bool nlc_ice_grass(float2 tc) // the blades have a frost of their own ( deffer_grass.vs )
{
    return abs(gbuf_unpack_mtl(s_position.SampleLevel(smp_nofilter, tc, 0).w) - MAT_FLORA) <= MAT_FLORA_ELIPSON;
}

#endif // NLC_ICE_H
