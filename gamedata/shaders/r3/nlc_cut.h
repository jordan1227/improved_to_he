#ifndef NLC_CUT_H
#define NLC_CUT_H

// NLC ( docs/HARVEST_PARTS_DESIGN.md 2.6 ): raw flesh where a part of a mutant was cut off. The skin around the cut is stretched to a point in the
// joint, RDrops.x says how far along this pixel is: 0 whole skin .. 1 the middle ( skin.h, nlc_skin_cut ). Needs nlc_eaten.h.

float nlc_cut_ss(float a, float b, float x)
{
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

// bony: 1 = there is a bone in the middle; dry: 0 fresh .. 1 half a day old
void nlc_cut_flesh(float cut, float3 Pe, float bony, float dry, inout float3 D, inout float3 Ne, inout float gloss)
{
    const float3 dx = ddx(Pe), dy = ddy(Pe);
    [branch] if (cut > 0.02f)
    {
        const float3 W = mul(m_inv_V, float4(Pe, 1.0f)).xyz;
        const float g = nlc_eaten_noise(W * 90.0f), fine = nlc_eaten_noise(W * 260.0f), s = cut + (g - 0.5f) * 0.18f;

        const float3 meat = float3(0.502f, 0.133f, 0.110f) * (0.65f + 0.5f * g + 0.25f * fine);
        float3 C = lerp(float3(0.275f, 0.063f, 0.055f), meat, nlc_cut_ss(0.15f, 0.45f, s));
        C = lerp(C, C * float3(0.55f, 0.62f, 0.62f), dry);
        const float marrow = nlc_cut_ss(0.86f, 0.93f, s), bone = nlc_cut_ss(0.60f, 0.68f, s) * bony;
        C = lerp(C, lerp(float3(0.804f, 0.737f, 0.588f) * (0.85f + 0.2f * fine), float3(0.471f, 0.235f, 0.176f), marrow) * (1.0f - 0.25f * dry), bone);

        const float on = nlc_cut_ss(0.05f, 0.20f, s);
        D = lerp(D, C, on);
        gloss = lerp(gloss, lerp(0.45f, 0.08f, dry) * (1.0f - 0.6f * bone), on);

        // the vertices still have the normals of the limb: the cut looks where its surface looks
        float3 flat_n = cross(dx, dy);
        flat_n *= dot(flat_n, Pe) > 0.0f ? -1.0f : 1.0f;
        flat_n /= max(length(flat_n), 1e-12f);
        const float3 rough = float3(fine, nlc_eaten_noise(W * 260.0f + 17.3f), nlc_eaten_noise(W * 260.0f + 41.9f)) - 0.5f;
        Ne = normalize(lerp(Ne, flat_n + rough * 0.35f, nlc_cut_ss(0.12f, 0.45f, s)) + 1e-5f);
    }
}

#endif
