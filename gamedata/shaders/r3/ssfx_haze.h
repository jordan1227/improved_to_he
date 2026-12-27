/**
 * @ Description: Anomaly haze ( docs/ANOMALY_HAZE_DESIGN.md ): one analytic volume of local haze, integrated over the
 *                part of the view ray inside it and in front of the scene
 * @ NLC: 2026-11-14. Drawn once per volume by phase_ssfx_haze ( r4_rendertarget_phase_ssfx.cpp ), scissored to the
 *        volume, back to front, blend one / srcalpha: dst = in-scattered light + dst x transmittance. Colours are in the
 *        same ( gamma ) space the combine fog uses. Per-volume constants are set by the engine for each draw.
 * @ NLC: .203 - softer zone light window, debug view 4 shows the light term alone.
 * @ NLC: 2026-11-17 vapour pass ( shader only, ANOMALY_HAZE_DESIGN.md 20 ): ground-shaped volumes read as vapour
 *        boiling off a pool - a thin dense layer on the ground, tall swaying wisps from the second noise octave that
 *        grow with height, a slow density swell per zone. The noise now moves along noise_drift ( was against it ).
 * @ NLC: .72 - nothing below the floor under the zone ( haze_p10, ANOMALY_HAZE_DESIGN.md 22 ).
 * @ NLC: .85 - ssfx_haze_cold: the fog of Snezhnaya and the cold air off frozen bodies ( docs/ANOMALY_VISUALS_DESIGN.md 5.12d A ).
 * @ NLC: .94 - ssfx_haze_gas: the gas over the fruit punch ( docs/ANOMALY_VISUALS_DESIGN.md 5.11c B ).
 */

#ifndef SSFX_HAZE_H
#define SSFX_HAZE_H

#define NLC_HAZE_VAPOUR 1 // 0 = the .203 look ( one layer, isotropic noise ); restart the game after a change
#define G_HAZE_WISP_STRETCH 0.4f // second octave, frequency along Y x this: strands ~2.5x taller than wide
#define G_HAZE_SWAY 0.3f // sideways bend of the strands with height, noise units of the second octave
#define G_HAZE_POOL_H 0.22f // m, e-fold height of the dense layer on the ground
#define G_HAZE_POOL_K 1.5f // pool layer density, x the core density
#define G_HAZE_FLOOR 0.35f // m, no haze deeper than this under the floor ( stairs, upper storeys ); it fades out over G_HAZE_FLOOR_SOFT
#define G_HAZE_FLOOR_SOFT 0.2f
#define G_HAZE_BREATH 0.12f // slow density swell ( 4.5 s ), each zone on its own phase

uniform float4 haze_p0; // xyz: centre ( world ), w: radius
uniform float4 haze_p1; // x: height ( ground shape ), y: density per metre ( x fade x global ), z: radial falloff, w: noise amount
uniform float4 haze_p2; // rgb: ambient light x albedo, w: shape ( 0 sphere, 1 ground, 2 fog on the floor, 3 off a body, 4 gas: see ssfx_haze_gas ); 2, 3, 4: rgb = albedo
uniform float4 haze_p3; // rgb: sun light x albedo x sun visibility, w: phase g; 2, 3: w = sun visibility
uniform float4 haze_p4; // x: noise scale ( 1/m ), yzw: noise drift ( m/s ); 2: y = m/s the pattern creeps outwards; 3: z = up ( < 0 down )
uniform float4 haze_p5; // rgb: emissive, w: samples
uniform float4 haze_p6; // xyz: zone light position, w: light range ( 0 = no light )
uniform float4 haze_p7; // rgb: zone light x albedo x scatter, w: debug view
uniform float4 haze_p8; // xyz: direction towards the sun ( world )
uniform float4 haze_p9; // x: noise time ( s ), y: frame index ( jitter ), z: split view, w: missing share of the sky light ( rooms; 2, 3 )
uniform float4 haze_p11; // the wind ( not for shape 3 ): xy = how far it has carried the pattern ( x, z in m ), zw = lean ( m per m of height )
uniform float4 haze_p12; // shape 4: how far it may spread in eight directions, 1 / m ( nlc_gas_reach.h )
uniform float4 haze_p13;
uniform float4 haze_p10; // the floor under the zone: dot( xyz, position ) + w = height above it ( w huge = none )

float ssfx_haze_hash(float3 p)
{
    p = frac(p * 0.1031f);
    p += dot(p, p.yzx + 33.33f);
    return frac((p.x + p.y) * p.z);
}

float ssfx_haze_noise(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);

    return lerp(lerp(lerp(ssfx_haze_hash(i), ssfx_haze_hash(i + float3(1, 0, 0)), f.x),
                     lerp(ssfx_haze_hash(i + float3(0, 1, 0)), ssfx_haze_hash(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(ssfx_haze_hash(i + float3(0, 0, 1)), ssfx_haze_hash(i + float3(1, 0, 1)), f.x),
                     lerp(ssfx_haze_hash(i + float3(0, 1, 1)), ssfx_haze_hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
}

// Henyey-Greenstein, 1 = isotropic. c: cosine between the light's travel direction and the direction to the eye
float ssfx_haze_phase(float c, float g)
{
    float g2 = g * g;
    return (1.0f - g2) / pow(max(1.0f + g2 - 2.0f * g * c, 0.0001f), 1.5f);
}

float3 ssfx_haze_heat(float v)
{
    v = saturate(v);
    return saturate(float3(v * 3.0f - 1.0f, v * 3.0f, 3.0f - v * 3.0f) * float3(1.0f, 1.0f - v, 0.6f));
}

// ---- .85: cold fog. Light as on the particles ( nlc_particle_ps.h, particle_nlc.vs ): the weather and the player's torch, so by night
// it is seen in a light only; haze and sprites look alike
uniform float4 nlc_ptcl_env, nlc_ptcl_env3;
uniform float4 nlc_ptcl_torch0, nlc_ptcl_torch1, nlc_ptcl_torch2;
#define G_COLD_TOP 3.3f // the layer's upper limit, x its height
#define G_COLD_RIM 0.7f // m between the front of the fog and the edge of the volume
#define G_COLD_WIND 0.4f // share of the speed of the gas ( shape 4 ) at which the wind carries the pattern: cold air is heavy, it does not lean either
#define G_COLD_PERIOD 3.2f // s, one of the two copies of the pattern; 3600 / it must be whole
#define G_COLD_TORCH 0.55f

float ssfx_haze_cold_weather()
{
    float env = saturate(nlc_ptcl_env.x * (1.0f - saturate(haze_p9.w) * nlc_ptcl_env3.y) + nlc_ptcl_env.y * haze_p3.w);
    return max(pow(env, max(nlc_ptcl_env3.x, 0.1f)), nlc_ptcl_env.z);
}

float3 ssfx_haze_torch(float3 x)
{
    if (nlc_ptcl_torch0.w <= 0.0f)
        return float3(0.0f, 0.0f, 0.0f);
    float3 L = x - nlc_ptcl_torch0.xyz;
    float d2 = dot(L, L);
    float att = saturate(1.0f - d2 * nlc_ptcl_torch0.w);
    float spot = smoothstep(nlc_ptcl_torch1.w, nlc_ptcl_torch2.w, dot(L * rsqrt(max(d2, 1e-4f)), nlc_ptcl_torch1.xyz));
    return nlc_ptcl_torch2.rgb * (att * att * spot * G_COLD_TORCH);
}

// patches at x that creep outwards: two copies take turns, each starts anew while it cannot be seen
float ssfx_haze_creep(float3 q, float h, float r)
{
    float t = haze_p9.x / G_COLD_PERIOD, n = 0.0f;
    float2 o = q.xz / max(r, 0.05f) * (haze_p4.y * G_COLD_PERIOD * smoothstep(0.0f, 0.8f, r));
    [unroll] for (int i = 0; i < 2; i++)
    {
        float p = frac(t + 0.5f * i), turn = fmod(floor(t + 0.5f * i), 32.0f);
        float2 a = (q.xz - o * (p - 0.5f) - haze_p11.xy * G_COLD_WIND) * haze_p4.x + haze_p0.xz * 0.7f + 9.7f * turn + 31.0f * i;
        float w = 1.0f - abs(2.0f * p - 1.0f);
        n += w * (0.62f * ssfx_haze_noise(float3(a.x, h * 1.5f, a.y)) + 0.38f * ssfx_haze_noise(float3(a.x * 2.7f + 7.0f, h * 3.6f, a.y * 2.7f)));
    }
    return n;
}

float4 ssfx_haze_cold(float3 eye, float3 dir, float scene, float2 pix, bool body)
{
    float3 oc = eye - haze_p0.xyz;
    float R = haze_p0.w, H = haze_p1.x, front = max(R - G_COLD_RIM, 0.1f);
    float eye_h = haze_p10.w > 100000.0f ? oc.y : dot(haze_p10.xyz, eye) + haze_p10.w;
    float dir_h = haze_p10.w > 100000.0f ? dir.y : dot(haze_p10.xyz, dir);

    // the part of the ray in the ball round the body, or in the layer on the floor: that is where the samples have to be
    float A = body ? 1.0f : max(dot(dir.xz, dir.xz), 1e-5f);
    float B = body ? dot(oc, dir) : dot(oc.xz, dir.xz);
    float C = body ? dot(oc, oc) - R * R : dot(oc.xz, oc.xz) - R * R;
    float q = B * B - A * C, s = sqrt(max(q, 0.0f));
    float t0 = max((-B - s) / A, 0.0f), t1 = min((-B + s) / A, scene);
    if (!body)
    {
        float k = 1.0f / (abs(dir_h) < 1e-5f ? 1e-5f : dir_h);
        float a = (H * G_COLD_TOP - eye_h) * k, b = (-G_HAZE_FLOOR - eye_h) * k;
        t0 = max(t0, min(a, b));
        t1 = min(t1, max(a, b));
    }
    if (q <= 0.0f || t1 <= t0)
    {
        discard;
        return float4(0.0f, 0.0f, 0.0f, 1.0f);
    }

    int n = (int)clamp(haze_p5.w, 2.0f, 16.0f);
    float dt = (t1 - t0) / n;
    float jitter = frac(52.9829189f * frac(dot(pix, float2(0.06711056f, 0.00583715f))) + haze_p9.y * 0.6180339f);
    float weather = ssfx_haze_cold_weather(), T = 1.0f;
    const float ws = body ? 0.0f : saturate(length(haze_p11.zw)); // the wind: its downwind edge frays and reaches a little further
    const float2 wd = haze_p11.zw / max(ws, 1e-3f);
    float3 L = float3(0.0f, 0.0f, 0.0f);

    [loop] for (int i = 0; i < n; i++)
    {
        float t = t0 + (float(i) + jitter) * dt;
        float3 x = eye + dir * t, p = x - haze_p0.xyz;
        float sigma, up;
        if (body)
        {
            // runs down and off it
            float3 a = (x - float3(0.0f, haze_p4.z * haze_p9.x, 0.0f)) * haze_p4.x;
            float nz = 0.6f * ssfx_haze_noise(a) + 0.4f * ssfx_haze_noise(a * 2.3f + 7.1f);
            up = saturate(p.y / R * 0.5f + 0.5f);
            sigma = haze_p1.y * pow(saturate(1.0f - dot(p, p) / (R * R)), haze_p1.z) * smoothstep(0.42f, 0.72f, nz) * 2.0f * lerp(1.3f, 0.6f, up);
        }
        else
        {
            float h = max(eye_h + dir_h * t, 0.0f), r = length(p.xz);
            float nz = ssfx_haze_creep(p, h, r);
            const float down = ws * dot(p.xz, wd) / max(r, 0.05f); // 1 .. -1: downwind .. upwind
            const float fray = 0.55f * max(down, 0.0f) * (ssfx_haze_noise(float3((p.x - haze_p11.x * G_COLD_WIND) * 1.7f, 4.5f, (p.z - haze_p11.y * G_COLD_WIND) * 1.7f)) - 0.5f) * 2.0f;
            float e = saturate((r - 0.30f * down * smoothstep(0.0f, front, r) + fray + (sin(p.x * 1.9f + haze_p0.z) + sin(p.z * 2.3f + p.x * 0.8f + haze_p0.x)) * 0.32f) / front / 1.2f) * 1.2f; // no round edge
            float hill = smoothstep(1.05f, 0.35f, e); // lower towards the edge
            hill *= lerp(1.0f, smoothstep(R, R - 0.4f, r), saturate(ws * 4.0f)); // what the wind takes out must not end at the edge of the volume
            float top = H * (0.3f + 0.7f * hill) * (0.25f + 2.6f * clamp(nz - 0.28f, 0.0f, 0.5f));
            up = saturate(h / H);
            sigma = haze_p1.y * hill * (smoothstep(top * 2.1f, top * 0.5f, h) + 0.35f * exp(-h / (H * 0.22f))) * (0.08f + 2.1f * smoothstep(0.38f + 0.08f * up, 0.66f, nz));
        }
        sigma *= smoothstep(0.15f, 0.9f, t); // not across the camera

        float3 Li = haze_p2.rgb * min(weather * (0.78f + 0.22f * up) + ssfx_haze_torch(x), 1.0f); // never brighter than by day, as the particles
        [branch] if (haze_p6.w > 0.0f)
            Li += haze_p7.rgb * (1.0f - smoothstep(0.0f, 1.0f, length(x - haze_p6.xyz) / haze_p6.w));

        float tr = exp(-sigma * dt);
        L += T * Li * (1.0f - tr);
        T *= tr;
    }

    if (haze_p7.w > 3.5f)
        return float4(L, 0.0f);
    if (haze_p7.w > 1.5f && haze_p7.w < 2.5f)
        return float4(ssfx_haze_heat(-log(max(T, 0.0001f)) / 3.0f), 0.0f);

    float f = saturate((t0 + t1) * 0.5f * fog_params.w + fog_params.x);
    return float4(L * (1.0f - f), lerp(T, 1.0f, f));
}

// ---- .94: the gas over the fruit punch ( docs/ANOMALY_VISUALS_DESIGN.md 5.11c B, the draft is make_gas.py ): a low heavy layer that spills over the rim of the
// pool in tongues, a few slow wisps, lit by the weather and the torch and from below by the pool, all of it leaning with the wind. No light of its own.
// haze_p1: x height of the layer, y density per m, z how far it reaches ( m ), w how high a wisp gets; haze_p2.rgb: albedo; haze_p3: x light of the pool, y wisps,
// z spread ( 1, more while an explosion throws it apart ), w sun visibility; haze_p4.x: strength of the zone, y: m under the floor it still is; haze_p5.rgb: colour of the pool x strength;
// haze_p11: xy how far the wind has carried the pattern, zw wind ( 0 .. 1 )
#include "nlc_gas_reach.h"
#define G_GAS_WISP_TIME 5.2173913f // s, whole times per hour ( the noise time wraps there )

float ssfx_haze_noise2(float2 a, float t)
{
    return 0.6f * ssfx_haze_noise(float3(a.x, t, a.y)) + 0.4f * ssfx_haze_noise(float3(a.x * 2.03f + 3.1f, t * 1.7f, a.y * 2.03f + 1.7f));
}

float4 ssfx_haze_gas(float3 eye, float3 dir, float scene, float2 pix)
{
    const float3 oc = eye - haze_p0.xyz;
    const float layer = haze_p1.x, reach = max(haze_p1.z, 0.1f), top = haze_p1.w, pool = reach / max(haze_p3.z, 0.05f), tm = haze_p9.x;
    const float eye_h = haze_p10.w > 100000.0f ? oc.y : dot(haze_p10.xyz, eye) + haze_p10.w;
    const float dir_h0 = haze_p10.w > 100000.0f ? dir.y : dot(haze_p10.xyz, dir), dir_h = abs(dir_h0) < 1e-4f ? 1e-4f : dir_h0;
    const float ws = saturate(length(haze_p11.zw));
    const float2 wd = haze_p11.zw / max(ws, 1e-3f);

    // the part of the ray in the disc of the volume, from the floor to the top of the wisps
    const float A = max(dot(dir.xz, dir.xz), 1e-5f), B = dot(oc.xz, dir.xz), C = dot(oc.xz, oc.xz) - haze_p0.w * haze_p0.w, q = B * B - A * C, s = sqrt(max(q, 0.0f));
    const float ta = (top * 1.1f - eye_h) / dir_h, tb = (-haze_p4.y - eye_h) / dir_h;
    const float t0 = max(max((-B - s) / A, 0.0f), min(ta, tb)), t1 = min(min((-B + s) / A, scene), max(ta, tb));
    if (q <= 0.0f || t1 <= t0)
    {
        discard;
        return float4(0.0f, 0.0f, 0.0f, 1.0f);
    }

    // two thirds of the samples go into the layer, the rest into the air above it, where only the wisps are
    const float low = layer * 2.3f, tc = (low - eye_h) / dir_h;
    const bool both = tc > t0 && tc < t1;
    const int n = (int)clamp(haze_p5.w, 3.0f, 16.0f), nl = (int)(n * 0.667f), n0 = both ? (dir_h > 0.0f ? nl : n - nl) : n;
    const float d0 = ((both ? tc : t1) - t0) / n0, d1 = both ? (t1 - tc) / (n - n0) : 0.0f;
    const float jitter = frac(52.9829189f * frac(dot(pix, float2(0.06711056f, 0.00583715f))) + haze_p9.y * 0.6180339f);

    // the wisps: where one stands, its age, its turn
    float4 wisp[4];
    const int wisps = (int)clamp(haze_p3.y, 0.0f, 4.0f);
    [unroll] for (int k = 0; k < 4; k++)
    {
        const float a = tm / G_GAS_WISP_TIME + float(k) / max(wisps, 1), g = floor(a);
        const float3 seed = float3(g, 17.0f * k + 3.0f, dot(haze_p0.xz, float2(1.37f, 2.11f)));
        const float an = 6.2832f * ssfx_haze_hash(seed), d = pool * 0.62f * min(haze_p3.z, 1.0f) * sqrt(ssfx_haze_hash(seed + 5.7f));
        wisp[k] = float4(cos(an) * d, sin(an) * d, a - g, 6.2832f * ssfx_haze_hash(seed + 11.3f));
    }

    // the pool breathes as its glow does ( nlc_film_glow.ps )
    const float beat = 0.5f - 0.5f * cos(6.2832f * timers.x / lerp(6.2f, 2.2f, saturate(haze_p4.x)) + frac(haze_p0.x * 0.137f) * 8.0f);
    const float3 glow = haze_p5.rgb * (haze_p3.x * (0.62f + 0.38f * beat * beat));
    const float weather = ssfx_haze_cold_weather();
    const float2 own = frac(haze_p0.xz * 0.137f) * 64.0f;
    float T = 1.0f;
    float3 L = float3(0.0f, 0.0f, 0.0f);

    [loop] for (int i = 0; i < n; i++)
    {
        const bool first = i < n0;
        const float dt = first ? d0 : d1, t = first ? t0 + (float(i) + jitter) * d0 : tc + (float(i - n0) + jitter) * d1;
        const float3 x = eye + dir * t;
        const float2 p = x.xz - haze_p0.xz;
        const float deep = eye_h + dir_h * t, h = max(deep, 0.0f);
        const float room = nlc_gas_reach(haze_p12, haze_p13, p) * smoothstep(-haze_p4.y, -0.3f * haze_p4.y, deep);
        [branch] if (room < 0.002f)
            continue;

        float up = 0.0f; // of the wisps here
        [loop] for (int k = 0; k < wisps; k++)
        {
            const float4 w = wisp[k];
            const float sway = 0.10f + 0.10f * h, wide = 0.11f + 0.17f * h, rise = top * max(smoothstep(0.0f, 0.75f, w.z), 0.02f);
            const float2 v = p - w.xy - float2(sin(h * 3.4f - tm * 1.0995574f + w.w), cos(h * 2.7f - tm * 0.8988446f + w.w)) * sway - haze_p11.zw * (0.15f * h + 0.55f * h * h);
            up += exp(-1.3f * dot(v, v) / (wide * wide)) * smoothstep(rise, rise * 0.55f, h) * smoothstep(0.0f, 0.12f, w.z) * smoothstep(1.0f, 0.62f, w.z);
        }
        [branch] if (h > low * 1.05f && up < 0.01f)
            continue;

        const float2 lp = p - haze_p11.zw * (0.35f * h + 0.9f * h * h), c = lp - haze_p11.xy + own;
        const float r = length(lp), lee = dot(lp, wd) / max(r, 0.01f);
        const float tongue = ssfx_haze_noise2(c * 0.62f + 5.0f, tm * 0.035f + 2.0f) - 0.5f;
        const float hill = smoothstep(1.06f, 0.30f, (r + tongue * 2.5f * min(haze_p3.z, 1.0f)) / (reach * 1.10f * (1.0f + 0.30f * ws * lee)));
        [branch] if (hill < 0.002f && up < 0.01f)
            continue;

        const float3 a1 = float3(c.x * 1.55f + 9.0f, h * 2.2f - tm * 0.13f, c.y * 1.55f + 9.0f), a2 = float3(c.x * 3.7f + 7.0f, h * 4.4f - tm * 0.2f, c.y * 3.7f + 3.0f);
        const float n1 = ssfx_haze_noise(a1), n2 = ssfx_haze_noise(a2), n3 = ssfx_haze_noise(float3(c.x * 8.3f + 3.0f, h * 8.6f - tm * 0.3f, c.y * 8.3f + 5.0f));
        // what lies towards the sky is thinner: lit, else it is in its own shadow
        const float shade = clamp(0.80f + 1.15f * (n1 - ssfx_haze_noise(a1 + float3(-0.17f, 0.34f, -0.20f))) + 0.75f * (n2 - ssfx_haze_noise(a2 + float3(-0.20f, 0.40f, -0.22f))), 0.30f, 1.40f);
        const float nz = 0.52f * n1 + 0.30f * n2 + 0.18f * n3;
        const float crest = layer * (0.35f + 0.65f * hill) * (0.35f + 2.3f * clamp(nz - 0.30f, 0.0f, 0.5f));
        float sigma = hill * smoothstep(crest * 2.2f, crest * 0.35f, h) * (0.06f + 2.0f * smoothstep(0.42f, 0.66f, nz));
        sigma += 2.4f * up * (0.15f + 1.7f * smoothstep(0.40f, 0.62f, nz));
        sigma *= room * haze_p1.y * smoothstep(0.15f, 0.9f, t) * smoothstep(1.0f, 0.86f, length(p) / haze_p0.w); // not across the camera, no edge where the volume ends

        // the draft was computed in linear light
        const float3 light = pow(clamp(weather + ssfx_haze_torch(x) * 0.8f, 0.0f, 1.0f), 1.9f);
        const float3 lin = haze_p2.rgb * light * (0.63f * (0.92f - 0.36f * smoothstep(0.05f, top * 0.8f, h)) * shade) + glow * (exp(-h / 0.27f) * smoothstep(1.15f, 0.45f, length(p) / pool));
        const float3 Li = pow(max(lin * 1.12f, 1e-6f), 0.5263f);

        const float tr = exp(-sigma * dt);
        L += T * Li * (1.0f - tr);
        T *= tr;
    }

    if (haze_p7.w > 3.5f)
        return float4(L, 0.0f);
    if (haze_p7.w > 1.5f && haze_p7.w < 2.5f)
        return float4(ssfx_haze_heat(-log(max(T, 0.0001f)) / 3.0f), 0.0f);

    const float f = saturate((t0 + t1) * 0.5f * fog_params.w + fog_params.x);
    return float4(L * (1.0f - f), lerp(T, 1.0f, f));
}

// eye, dir: view ray ( world, dir normalized ); scene: distance to the scene along the ray; pix: pixel position
// Returns rgb = in-scattered light, a = transmittance
float4 ssfx_haze_eval(float3 eye, float3 dir, float scene, float2 pix)
{
    float debug = haze_p7.w;

    // Debug view 1: the scissor rectangle of every volume ( draw cost )
    if (debug > 0.5f && debug < 1.5f)
        return float4(0.04f, 0.0f, 0.05f, 1.0f);

    [branch] if (haze_p2.w > 3.5f)
        return ssfx_haze_gas(eye, dir, scene, pix);
    [branch] if (haze_p2.w > 1.5f)
        return ssfx_haze_cold(eye, dir, scene, pix, haze_p2.w > 2.5f);

    // Exact segment of the ray inside the bounding sphere, cut by the scene
    float3 c = haze_p0.xyz;
    float R = haze_p0.w;
    float3 oc = eye - c;
    float b = dot(oc, dir);
    float disc = b * b - (dot(oc, oc) - R * R);
    if (disc <= 0.0f)
    {
        discard;
        return float4(0.0f, 0.0f, 0.0f, 1.0f); // never reached ( X4000 )
    }
    float sq = sqrt(disc);
    float t0 = max(-b - sq, 0.0f);
    float t1 = min(-b + sq, scene);
    // .72: the part of the ray under the floor is cut off
    float eye_h = dot(haze_p10.xyz, eye) + haze_p10.w + G_HAZE_FLOOR;
    float dir_h = dot(haze_p10.xyz, dir);
    if (eye_h + dir_h * t1 < 0.0f && dir_h < 0.0f)
        t1 = eye_h / -dir_h;
    if (eye_h + dir_h * t0 < 0.0f)
        t0 = dir_h > 0.0001f ? -eye_h / dir_h : t1;
    if (t1 <= t0)
    {
        discard;
        return float4(0.0f, 0.0f, 0.0f, 1.0f); // never reached ( X4000 )
    }

    bool flat_view = debug > 2.5f && debug < 3.5f;
    bool light_only = debug > 3.5f;
    float g = haze_p3.w;

    int n = (int)clamp(haze_p5.w, 2.0f, 16.0f);
    float dt = (t1 - t0) / n;
    // interleaved gradient noise, rotated per frame ( resolved by TAA / DLSS )
    float jitter = frac(52.9829189f * frac(dot(pix, float2(0.06711056f, 0.00583715f))) + haze_p9.y * 0.6180339f);

    float3 Li_base = light_only ? float3(0.0f, 0.0f, 0.0f) : haze_p2.rgb + haze_p5.rgb + haze_p3.rgb * ssfx_haze_phase(dot(dir, haze_p8.xyz), g);
    if (flat_view)
        Li_base = float3(0.25f, 0.9f, 0.3f);

    float invR2 = 1.0f / (R * R);
    float T = 1.0f;
    float3 L = float3(0.0f, 0.0f, 0.0f);

    bool ground = haze_p2.w > 0.5f;
    float core = haze_p1.y;
#if NLC_HAZE_VAPOUR
    // slow swell; the angular speeds here and in the sway are whole cycles per 3600 s, the noise time wraps there
    if (ground && !flat_view)
        core *= 1.0f + G_HAZE_BREATH * sin(haze_p9.x * 1.396263f + dot(c.xz, float2(1.7f, 2.3f)));
#endif

    [loop] for (int i = 0; i < n; i++)
    {
        float t = t0 + (float(i) + jitter) * dt;
        float3 x = eye + dir * t;
        float3 q = x - c;

        float inside = saturate(1.0f - dot(q, q) * invR2);
        float3 xw = x; // where this air was without the wind
        if (ground)
        {
            float2 lean = haze_p11.zw * max(q.y, 0.0f);
            xw.xz -= haze_p11.xy + lean;
            q.xz -= lean;
            inside = min(saturate(1.0f - dot(q, q) * invR2), inside * 2.0f); // still 0 at the rim of the volume
        }
        float sigma = core * pow(inside, haze_p1.z);
        sigma *= saturate((eye_h + dir_h * t) / G_HAZE_FLOOR_SOFT);
        float hk = 0.0f; // 0 on the ground .. 1 at the vapour's e-fold height
        if (ground)
        {
            float h = max(q.y, 0.0f);
#if NLC_HAZE_VAPOUR
            hk = saturate(h / haze_p1.x);
            sigma *= exp(-h / haze_p1.x) + G_HAZE_POOL_K * exp(-h / G_HAZE_POOL_H);
#else
            sigma *= exp(-h / haze_p1.x);
#endif
        }

        [branch] if (!flat_view && haze_p1.w > 0.0f)
        {
#if NLC_HAZE_VAPOUR
            float3 np = (xw - haze_p4.yzw * haze_p9.x) * haze_p4.x; // the pattern moves along noise_drift
            float3 np2 = np * 2.3f + 7.1f;
            float w2 = 0.35f, lo = 0.2f, hi = 0.8f, amount = haze_p1.w;
            if (ground)
            {
                // strands: the fine octave stretched upwards, bent sideways more the higher it is, and stronger
                // and crisper with height; the pool below stays smooth
                np2.y *= G_HAZE_WISP_STRETCH;
                np2.xz += float2(sin(x.y * 2.1f + haze_p9.x * 0.698132f), sin(x.y * 1.7f - haze_p9.x * 0.872665f + 1.3f)) * (G_HAZE_SWAY * hk);
                w2 = lerp(0.35f, 0.6f, hk);
                lo = lerp(0.2f, 0.36f, hk);
                hi = lerp(0.8f, 0.74f, hk);
                amount *= lerp(0.5f, 1.0f, hk);
            }
            float nz = ssfx_haze_noise(np) * (1.0f - w2) + ssfx_haze_noise(np2) * w2;
            sigma *= lerp(1.0f, smoothstep(lo, hi, nz) * 2.0f, amount);
#else
            float3 np = x * haze_p4.x + haze_p4.yzw * haze_p9.x * haze_p4.x;
            float nz = ssfx_haze_noise(np) * 0.65f + ssfx_haze_noise(np * 2.3f + 7.1f) * 0.35f;
            sigma *= lerp(1.0f, smoothstep(0.2f, 0.8f, nz) * 2.0f, haze_p1.w);
#endif
        }

        float3 Li = Li_base;
        [branch] if (!flat_view && haze_p6.w > 0.0f)
        {
            float3 lv = x - haze_p6.xyz;
            float ld = length(lv);
            float att = 1.0f - smoothstep(0.0f, 1.0f, ld / haze_p6.w); // .203: softer than att^2, range x light_range_k
            Li += haze_p7.rgb * att * ssfx_haze_phase(dot(-dir, lv / max(ld, 0.001f)), g);
        }

        float tr = exp(-sigma * dt);
        L += T * Li * (1.0f - tr);
        T *= tr;
    }

    // Debug view 4: the zone light term alone, replaces the scene ( black where the haze gets no zone light )
    if (light_only)
        return float4(L, 0.0f);

    // Debug view 2: optical depth ( blue thin .. red dense, replaces the scene )
    if (debug > 1.5f && debug < 2.5f)
        return float4(ssfx_haze_heat(-log(max(T, 0.0001f)) / 3.0f), 0.0f);

    // Weather distance fog in front of the haze
    float f = saturate((t0 + t1) * 0.5f * fog_params.w + fog_params.x);
    L *= 1.0f - f;
    T = lerp(T, 1.0f, f);

    return float4(L, T);
}

#endif // SSFX_HAZE_H
