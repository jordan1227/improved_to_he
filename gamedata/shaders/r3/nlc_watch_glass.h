#ifndef NLC_WATCH_GLASS_H
#define NLC_WATCH_GLASS_H
// NLC: rain and frost on the glass of the watch ( docs/ANOMALY_VISUALS_DESIGN.md 5.11e F, 5.11g; the draft: make_watch.py ).
// One function of ( place on the face, time ): the glass ( ssfx_hud_glass.ps ) draws the drops, the pieces of the display ( he_watch_common.h )
// are magnified under the very same ones. Face space: -1 .. 1, y down, the same for all hands; from the uv of the clock ( surface 1.83 : 1 ).
#include "he_hash.h"

uniform float4 m_nlc_watch; // sivol_chill.script: x how far the frost reaches ( share of the radius ), y how much of it has melted, z cold 0 .. 1, w drops it melts into 0 .. 1
uniform float4 ssfx_hud_drops_1; // y: rain on the hands 0 .. 1, none under a roof; dries within 20 s

static const float2 nlc_wg_mid = float2(0.4906f, 1.1733f), nlc_wg_half = float2(1.0053f, 1.8428f); // of the face, in the clock's uv
float2 nlc_wg_face(float2 clock_uv) { return (clock_uv - nlc_wg_mid) / nlc_wg_half; }
float nlc_wg_wet() { return saturate(max(ssfx_hud_drops_1.y, m_nlc_watch.w)); }

float nlc_wg_ss(float a, float b, float x) // also for a > b
{
    const float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}
float4 nlc_wg_hash(int2 cell, int k)
{
    const uint h = he_hash_mix(he_hash_mix(uint(cell.x + 512) * 1024u + uint(cell.y + 512)) + uint(k));
    return float4((h >> uint4(0, 8, 16, 24)) & 255u) / 255.0f;
}

struct SNlcDrop
{
    float h; // height, 0 = none here
    float2 d; // from its middle to here
    float r;
};
void nlc_wg_put(inout SNlcDrop D, float2 d, float r, float keep) // a flat dome with a steep rim, the highest one counts
{
    const float q = 1.0f - dot(d, d) / max(r * r, 1e-8f);
    const float h = q > 0.0f ? r * sqrt(q) * keep : 0.0f;
    if (h > D.h)
    {
        D.h = h;
        D.d = d;
        D.r = r;
    }
}

// one per cell: lands, sits, grows, dries. wet: share of the cells that have one
void nlc_wg_beads(inout SNlcDrop D, float2 p, float tm, float wet, float n, float rmax, float rate, int seed, float keep)
{
    const float2 g = p * n;
    const int2 c0 = int2(floor(g - 0.5f));
    [unroll] for (int i = 0; i < 4; ++i)
    {
        const int2 c = c0 + int2(i & 1, i >> 1);
        const float4 a = nlc_wg_hash(c, seed);
        const float ph = tm * rate * (0.6f + 0.8f * a.y) + a.x, k = floor(ph), f = ph - k;
        const float4 b = nlc_wg_hash(c, seed + 1 + (int(k) & 0xffff) * 64);
        float r = rmax * (0.35f + 0.65f * b.z * b.z) * min(1.0f, 0.62f + 0.76f * f) * nlc_wg_ss(0.0f, 0.025f, f) * nlc_wg_ss(1.0f, 0.80f, f) * saturate((wet - b.w) * 8.0f);
        float2 d = p - (float2(c) + 0.5f + 0.62f * (b.xy - 0.5f)) / n;
        d.y *= d.y < 0.0f ? 0.92f : 1.06f;
        r *= 1.0f + (0.20f * (a.z - 0.5f) * 2.0f * d.x * d.y + 0.20f * (a.w - 0.5f) * (d.x * d.x - d.y * d.y)) / max(r * r, dot(d, d) + 1e-8f); // none is round
        nlc_wg_put(D, d, r, keep);
    }
}

// some get heavy and run down: stop and go, a narrow wet track with small beads behind them. Returns the track
float nlc_wg_runs(inout SNlcDrop D, float2 p, float tm, float wet)
{
    const float n = 3.0f;
    const int c0 = int(floor(p.x * n - 0.5f));
    float track = 0.0f;
    [unroll] for (int i = 0; i < 2; ++i)
    {
        const int c = c0 + i;
        const float4 a = nlc_wg_hash(int2(c, 300), 7);
        const float ph = tm * (0.10f + 0.07f * a.y) + a.x, k = floor(ph), f = ph - k;
        const float4 b = nlc_wg_hash(int2(c, 301), int(k) & 0xffff);
        const float on = saturate((wet * 0.75f - b.w) * 8.0f), g = f * 7.0f, y = -1.15f + 2.5f * (floor(g) + nlc_wg_ss(0.35f, 1.0f, frac(g))) / 7.0f;
        const float x = (float(c) + 0.5f + 0.4f * (b.x - 0.5f)) / n + 0.035f * sin(p.y * 7.0f + a.x * 20.0f) + 0.018f * sin(p.y * 17.0f + a.x * 7.0f);
        const float r = 0.095f * (0.75f + 0.5f * b.y) * on;
        const float2 d = float2(p.x - x, p.y - y);
        nlc_wg_put(D, float2(d.x, d.y * (d.y < 0.0f ? 0.526f : 1.15f)), r, 1.0f);
        const float behind = nlc_wg_ss(0.0f, -0.05f, d.y) * nlc_wg_ss(-1.3f, -0.2f, d.y) * nlc_wg_ss(1.0f, 0.86f, f) * on;
        track = max(track, behind * nlc_wg_ss(r * 0.75f + 1e-4f, r * 0.45f, abs(d.x)));
        const float q = floor(p.y * 11.0f);
        const float4 e = nlc_wg_hash(int2(c, int(q)), 21 + (int(k) & 0xffff) * 64);
        nlc_wg_put(D, float2(d.x - 0.02f * (e.x - 0.5f), p.y - (q + 0.5f) / 11.0f), 0.0192f * e.y * behind, 1.0f);
    }
    return track;
}

SNlcDrop nlc_wg_water(float2 p, float tm, float wet)
{
    SNlcDrop D = (SNlcDrop)0;
    D.r = 1.0f;
    [branch] if (wet > 0.002f)
    {
        const float keep = 1.0f - nlc_wg_runs(D, p, tm, wet);
        nlc_wg_beads(D, p, tm, wet * 0.62f, 3.6f, 0.135f, 0.075f, 1, keep);
        nlc_wg_beads(D, p + float2(0.13f, 0.31f), tm, wet * 0.7f, 7.5f, 0.062f, 0.11f, 12, keep);
        nlc_wg_beads(D, p, tm, wet * 0.8f, 19.0f, 0.019f, 0.20f, 33, keep);
    }
    return D;
}

// how far a drop shifts what is seen through it, in face units: it magnifies
float2 nlc_wg_lens(SNlcDrop D) { return -0.30f * D.d * nlc_wg_ss(0.001f, 0.006f, D.h); }
#endif
