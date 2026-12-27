// Bend map (agent/render_PLAN_bend_map.md 2.3): a top-down map of the grass / bush push around the camera, filled once per frame from the bender list
// (CRenderTarget::phase_benders_map). Each texel sums the SSS 15.4 bender formula (its per-vertex loop was in deffer_grass.vs and screenspace_benders.h until B5) at its centre and the
// bender's height, without the per-shader scales (grass 2.0 / 0.6, branches 2.25 / 0.67) and the per-vertex height limit, which the VS apply.
//   s_benders (RGBA16F): offset x, z (texel - bender) x bend x strength x direction limit (smooth across the bender centre, so bilinear filtering
//   is exact; a normalized direction flips there), down, weight (sum of the bends)
//   s_benders_aux (RGBA16F): bender height (relative to bm_origin.z) x bend, height range (2 m for default-radius benders, else the radius) x bend,
//   sum of bend x strength x direction limit (with the offset it gives the distance: the VS applies the loop's 3D normalize, B4), summed: divided by the (filtered) weight where read, so bilinear filtering blends them by weight (screenspace_benders_map.h)

// B6 (render_PLAN_bend_map.md 6.7): up to 64 benders (GRASS_SHADER_DATA_COUNT, one per thread of a group), culled per 8 x 8 tile: each thread
// tests one bender against the tile, the hits go into a 64-bit mask, and the texels sum only those, in bender order (the same result as all)
#define BM_MAX 64

cbuffer benders_map_cs
{
    float4 bm_pos[BM_MAX]; // x, y, z, radius (<= 0: the default radius)
    float4 bm_dir[BM_MAX]; // x, y, z direction (y < -1: no direction limit; -60 .. -10: a swirl, see swirl_lean), w strength
    float4 bm_setup; // default radius, horizontal / vertical strength of default-radius benders, count
    float4 bm_origin; // x, z of the map corner, height the reference heights are relative to, texel size
}

RWTexture2D<float4> bm_map : register(u0);
RWTexture2D<float4> bm_aux : register(u1);

groupshared uint tile_mask[2];

float bender_radius(const float4 b_pos) { return b_pos.w <= 0 ? bm_setup.x : b_pos.w; }

// NLC, the Whirligig ( docs/ANOMALY_VISUALS_DESIGN.md 5.28, CMincer::nlc_whirl_grass ): blades lie along an uneven swirl. Returns the lean: direction x sine.
// dir.x: how far its gusts have run, radians; dir.y: -20 - 30 x radius of the zone / radius of the bender; dir.z: >= 0 radius within which it lies flat / radius of
// the bender ( + 0 .. 32: how much it is the shape at rest, 5.30 ), < 0: - age of the burst, 0 .. 1; w: strength
float swirl_hash(const float2 c) { return frac(sin(dot(c, float2(127.1f, 311.7f))) * 43758.5453f); }

float swirl_noise(const float2 q)
{
    const float2 c = floor(q);
    float2 f = q - c;
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(swirl_hash(c), swirl_hash(c + float2(1, 0)), f.x), lerp(swirl_hash(c + float2(0, 1)), swirl_hash(c + 1), f.x), f.y);
}

float2 swirl_turn(const float2 v, const float a)
{
    float s, c;
    sincos(a, s, c);
    return float2(v.x * c - v.y * s, v.x * s + v.y * c);
}

float2 swirl_lean(const float2 d, const float dist, const float2 centre, const float radius, const float4 b_dir)
{
    const float zone = radius * saturate((-b_dir.y - 20.0f) / 30.0f); // m
    const float x = dist / max(zone, 0.1f);
    const float2 n = dist > 0.02f ? d / dist : float2(1, 0), t = float2(-n.y, n.x); // t: the way the leaves go round
    const float2 at = d + frac(centre * 0.37f) * 40.0f; // each zone has other patches
    const float patch = swirl_noise(at * 1.9f), fine = swirl_noise(at * 5.3f + 7.0f);
    const float edge = 1.0f - smoothstep(0.75f, 1.0f, dist / radius);
    const float most = 1.13f; // 65 degrees

    float2 way;
    float lean;
    [branch] if (b_dir.z < 0)
    {
        const float age = -b_dir.z, late = swirl_noise(at * 1.2f + 31.0f);
        way = n + t * 0.35f;
        lean = most * lerp(0.6f, 1.0f, smoothstep(0.03f * x, 0.03f * x + 0.06f, age)) * (1.0f - smoothstep(0.12f + 0.4f * late, 0.5f + 0.5f * late, age)) * (0.7f + 0.3f * fine) * edge;
    }
    else
    {
        // gusts: two copies of a turning pattern that shrink towards the middle, one fades in while the other fades out
        float gust = 0;
        for (int i = 0; i < 2; i++)
        {
            const float f = frac(b_dir.x * 0.16f + 0.5f * i);
            const float2 q = swirl_turn(d, -b_dir.x * (0.75f + 0.25f * i)) * exp(0.8f * f) * 0.75f + 13.0f * i + 50.0f;
            gust += (1.0f - abs(2.0f * f - 1.0f)) * swirl_noise(q);
        }
        gust = smoothstep(0.25f, 0.75f, gust);
        const float ring = lerp(0.15f, 1.0f, smoothstep(0.02f, 0.32f, x)) * lerp(1.0f, 0.45f, smoothstep(0.7f, 1.1f, x));
        lean = most * ring * (0.25f + 0.55f * gust + 0.20f * patch) * edge;
        const float calm = floor(b_dir.z) / 32.0f, held = frac(b_dir.z) * radius;
        // at rest: combed for good, so that it shows in the wind as well; it thins out evenly towards the rim
        const float r01 = dist / radius, thin = (1.0f - smoothstep(0.15f, 1.0f, r01)) * smoothstep(0.0f, 0.10f, r01);
        lean = lerp(lean, most * thin * (0.62f + 0.26f * gust + 0.12f * patch), calm);
        const float flat_here = held > 0.05f ? 1.0f - smoothstep(held * (0.75f + 0.25f * patch), held * (1.0f + 0.3f * patch), dist) : 0.0f;
        lean = max(lean, flat_here * most * (0.62f + 0.38f * fine) * smoothstep(0.02f, 0.25f, x));
        way = t - n * lerp(0.35f, 0.75f, patch);
    }
    const float rest = b_dir.z < 0 ? 0.0f : floor(b_dir.z) / 32.0f;
    way = swirl_turn(normalize(way), ((patch - 0.5f) * 1.1f + (fine - 0.5f) * 0.5f) * (1.0f - 0.35f * rest));
    return way * sin(min(lean * abs(b_dir.w), most));
}

[numthreads(8, 8, 1)]
void main(uint2 texel : SV_DispatchThreadID, uint2 group : SV_GroupID, uint gi : SV_GroupIndex)
{
    if (gi < 2)
        tile_mask[gi] = 0;
    GroupMemoryBarrierWithGroupSync();

    // The tile's texel centres; a bender reaches the tile when its circle reaches that rectangle
    const int count = min((int)bm_setup.w, BM_MAX);
    if ((int)gi < count)
    {
        const float2 lo = bm_origin.xy + (float2(group * 8) + 0.5f) * bm_origin.w;
        const float2 hi = lo + 7.0f * bm_origin.w;
        const float2 c = bm_pos[gi].xz;
        const float r = bender_radius(bm_pos[gi]) + 0.001f; // bend > 0 below this distance (main loop)
        const float2 q = clamp(c, lo, hi) - c;
        if (dot(q, q) < r * r)
            InterlockedOr(tile_mask[gi >> 5], 1u << (gi & 31));
    }
    GroupMemoryBarrierWithGroupSync();

    const float2 p = bm_origin.xy + (float2(texel) + 0.5f) * bm_origin.w;

    float2 push = 0;
    float down = 0, weight = 0, ref_y = 0, range = 0, k_sum = 0;

    [unroll]
    for (uint w = 0; w < 2; w++)
    {
    uint mask = tile_mask[w];
    [loop]
    while (mask)
    {
        const uint b = w * 32 + firstbitlow(mask);
        mask &= mask - 1;

        const float4 b_pos = bm_pos[b];
        const float4 b_dir = bm_dir[b];

        const bool non_dynamic = b_pos.w <= 0;
        const float radius = bender_radius(b_pos);
        const float2 str = b_dir.ww * (non_dynamic ? bm_setup.yz : 1.0f);

        const float2 d = p - b_pos.xz;
        const float dist = length(d);
        const float bend = 1.0f - saturate(dist / (radius + 0.001f));
        if (bend <= 0)
            continue;

        [branch] if (b_dir.y < -10 && b_dir.y > -60)
        {
            // As far as the shaders of the grass go it is a push from 1 m away: the tip moves by 2 x height x k and sinks by 0.6 x height x down, so the blade
            // keeps its length
            const float2 lean = swirl_lean(d, dist, b_pos.xz, radius, b_dir);
            const float s = length(lean), k = 0.5f * s, there = saturate(bend * 8.0f);
            push += lean * 0.5f;
            k_sum += k;
            down += (1.0f - sqrt(saturate(1.0f - s * s))) / 0.6f;
            weight += there;
            ref_y += (b_pos.y - bm_origin.z) * there;
            range += radius * there;
            continue;
        }

        // At the bender's height the 3D normalize of the loop is a 2D one
        const float2 n = dist > 0.0001f ? d / dist : 0;
        const float dir_limit = b_dir.y >= -1 ? saturate(dot(float3(n.x, 0, n.y) * bend, b_dir.xyz) * 5.0f) : 1.0f;

        const float k = bend * str.x * dir_limit;
        push += d * k;
        k_sum += k;
        down += bend * str.y * dir_limit;

        weight += bend;
        ref_y += (b_pos.y - bm_origin.z) * bend;
        range += (non_dynamic ? 2.0f : radius) * bend;
    }
    }

    bm_map[texel] = float4(push, down, weight);
    bm_aux[texel] = float4(ref_y, range, k_sum, 0);
}
