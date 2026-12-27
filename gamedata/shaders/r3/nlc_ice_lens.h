#ifndef nlc_ice_lens_h_included
#define nlc_ice_lens_h_included
// NLC Snezhnaya ( docs/ANOMALY_VISUALS_DESIGN.md 5.12c, lens B ): a thin uneven rim of frost on the lens of a scope. Used by 3dss_reticle.ps and nlc_frost.ps

float nlc_lens_hash(float2 p) { return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.547f); }
float nlc_lens_ring(float a, float cells, float shear) // smooth noise round the ring, a 0 .. 1 without a seam; shear: the needles lean
{
    const float x = a * cells + shear, i = floor(x), f = x - i, u = f * f * (3.0f - 2.0f * f);
    return lerp(nlc_lens_hash(float2(i - cells * floor(i / cells), cells)), nlc_lens_hash(float2(i + 1.0f - cells * floor((i + 1.0f) / cells), cells)), u);
}
float nlc_lens_grain(float2 p)
{
    const float2 i = floor(p), f = p - i, u = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(nlc_lens_hash(i), nlc_lens_hash(i + float2(1, 0)), u.x), lerp(nlc_lens_hash(i + float2(0, 1)), nlc_lens_hash(i + float2(1, 1)), u.x), u.y);
}

// p: place on the lens, 1 = its rim; cold 0 .. 1. Returns how much ice covers it, 0 over the middle
float nlc_lens_rim(float2 p, float cold)
{
    const float d = length(p);
    [branch] if (cold < 0.02f || d < 0.55f)
        return 0.0f;
    const float a = atan2(p.y, p.x) / 6.2831853f + 0.5f, s = 1.0f - d;
    const float n = nlc_lens_ring(a, 94.0f, s * 9.0f), t = nlc_lens_ring(a, 276.0f, -s * 14.0f);
    const float w = (0.035f + 0.10f * nlc_lens_ring(a, 19.0f, 0.0f) + 0.09f * n * n + 0.12f * t * t * t * t) * (0.55f + 0.75f * cold);
    const float q = saturate((d - 1.0f + w) / w);
    return min(pow(q, 0.8f) * (0.40f + 0.60f * nlc_lens_grain(p * 50.0f)) * (0.55f + 0.45f * nlc_lens_ring(a, 440.0f, s * 20.0f)) * 0.85f, 0.62f) * saturate(cold * 8.0f);
}
#endif
