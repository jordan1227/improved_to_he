#ifndef NLC_EATEN_H
#define NLC_EATEN_H

// NLC: a body that an anomaly dissolves ( docs/ANOMALY_VISUALS_DESIGN.md 5.15 ): holes that start near the ground and grow, rotten and raw
// around their edges, raw flesh on the inside. The engine takes these shaders for the parts of such a body only ( dxRender_Visual::nlc_set_eaten ).
// L_hotness.z: whole hundredths = share of the bones that is gone, fraction = share of the flesh, + 1000 = a Greedy sucks it dry;
// w: world height of the ground under it

float nlc_eaten_hash(float3 p)
{
    p = frac(p * 0.3183099f + 0.1f) * 17.0f;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float nlc_eaten_noise(float3 x)
{
    float3 i = floor(x), f = frac(x);
    f = f * f * (3.0f - 2.0f * f);
    float4 a = float4(nlc_eaten_hash(i), nlc_eaten_hash(i + float3(1, 0, 0)), nlc_eaten_hash(i + float3(0, 1, 0)), nlc_eaten_hash(i + float3(1, 1, 0)));
    float4 b = float4(nlc_eaten_hash(i + float3(0, 0, 1)), nlc_eaten_hash(i + float3(1, 0, 1)), nlc_eaten_hash(i + float3(0, 1, 1)), nlc_eaten_hash(i + 1.0f));
    a = lerp(a, b, f.z);
    a.xy = lerp(a.xy, a.zw, f.y);
    return lerp(a.x, a.y, f.x);
}

bool nlc_eaten_dry() { return L_hotness.z > 999.5f; }

// 1 on the strands of the net that spreads over a body sucked dry, 0 between them
float nlc_eaten_net(float3 W)
{
    // the borders of bent cells of about 10 cm, finer strands inside
    float3 q = W * 8.5f + 1.1f * float3(nlc_eaten_noise(W * 16.0f), nlc_eaten_noise(W * 16.0f + 19.7f), nlc_eaten_noise(W * 16.0f + 41.1f));
    float3 i = floor(q), f = q - i;
    float2 near = 9.0f;
    for (uint n = 0; n < 27; ++n)
    {
        float3 o = float3(n % 3, (n / 3) % 3, n / 9) - 1.0f;
        float k = nlc_eaten_hash(i + o);
        float d = length(o + float3(k, frac(k * 57.31f), frac(k * 113.7f)) - f);
        near = d < near.x ? float2(d, near.x) : float2(near.x, min(near.y, d));
    }
    float fine = abs(nlc_eaten_noise(W * 31.0f + q * 0.9f) - 0.5f);
    return max(1.0f - smoothstep(0.05f, 0.17f, near.y - near.x), 0.7f * (1.0f - smoothstep(0.02f, 0.07f, fine)));
}
static float nlc_eaten_net_here = 0.0f; // of this point, once nlc_eaten_left has been asked

// what is left around this point: < 0 = gone. share: 0 whole .. 1 gone
float nlc_eaten_left(float3 W, out float share)
{
#ifdef NLC_EATEN_BONES
    share = saturate(fmod(floor(L_hotness.z), 1000.0f) * 0.01f);
    float v = nlc_eaten_noise(W * 13.0f) * 0.55f + nlc_eaten_noise(W * 37.0f) * 0.45f;
#else
    share = saturate(frac(L_hotness.z) / 0.99f);
    float v = (nlc_eaten_noise(W * 7.0f) * 0.52f + nlc_eaten_noise(W * 17.0f) * 0.30f + nlc_eaten_noise(W * 45.0f) * 0.18f) * 0.70f
        + saturate((W.y - L_hotness.w) * 1.8f) * 0.30f; // what lies in the film goes first
    [branch] if (nlc_eaten_dry()) // the flesh between the strands of the net goes first, then these, from above
    {
        nlc_eaten_net_here = nlc_eaten_net(W);
        v = 0.12f + 0.30f * nlc_eaten_noise(W * 7.0f) + 0.10f * nlc_eaten_noise(W * 45.0f) + 0.40f * nlc_eaten_net_here;
        return share > 0.995f ? -1.0f : v - (share <= 0.002f ? -1.0f : lerp(0.02f, 0.93f, share));
    }
#endif
    if (share > 0.995f)
        return -1.0f;
    return v - (share <= 0.002f ? -1.0f : lerp(0.10f, 0.86f, share));
}

#endif // NLC_EATEN_H
