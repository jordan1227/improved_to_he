// NLC: a hit lights up the burer's shield ( docs/BURER_REDESIGN.md 8.37, 8.38 ): the light starts where the shot met the field, runs
// over the ball through the field's own folds to the rim and dies slowly. One sprite per hit on top of the shield's
// ( particles\nlc\burer_hit_light.pe, the same size and centre ). The engine ( nlc_burer_fx::hit_light ) passes in the particle's
// colour: r brightness ( many hits level off there ), g age / NLC_HIT_LIGHT_LIFE, b a the direction of the hit ( octahedral, the
// upper 5 bits of each ) and the wear of the shield ( the lower 3 bits of each ).
#ifndef NLC_HIT_LIGHT_H
#define NLC_HIT_LIGHT_H

#include "nlc_shield.h"

#define NLC_HIT_LIGHT_GAIN 0.45f // x nlc_fx_hit_light_k
#define NLC_HIT_LIGHT_LIFE 1.1f // seconds, burer_fx.h hit_light_ms
#define NLC_HIT_LIGHT_R 1.25f // nlc_shield_fx_radius of m_burer.ltx

#ifdef NLC_SHIELD_PS
// how much of the light has reached a point of the ball, th radians away from the hit
float nlc_hit_light_at(float th, float T)
{
    float f = 0.12f + 2.0f * (1.0f - exp(-T / 0.33f));
    float body = smoothstep(0.0f, 0.75f, (f - th) / 0.9f + 0.35f) * exp(-th * 0.55f) * exp(-T / 0.42f);
    float e = (th - f) / 0.22f;
    return body + 0.55f * exp(-e * e) * exp(-T / 0.26f);
}

float3 nlc_hit_light(v2p_nlc_shield I)
{
    const float t = timers.x;
    const float T = saturate(I.c.g) * NLC_HIT_LIGHT_LIFE;
    const uint2 packed = uint2(round(saturate(I.c.ba) * 255.0f));
    const uint2 wear = packed & 7u;
    const float strain = float(wear.x * 8u + wear.y) / 63.0f;
    float2 e = float2(packed >> 3u) / 31.0f * 2.0f - 1.0f;
    float3 hit = float3(e, 1.0f - abs(e.x) - abs(e.y));
    float k = saturate(-hit.z);
    hit.x += hit.x >= 0.0f ? -k : k;
    hit.y += hit.y >= 0.0f ? -k : k;
    hit = normalize(hit);

    // the shield's ball and its wobbling outline, as in nlc_shield_eval
    float3 V = normalize(I.Pw - eye_position);
    float3 oc = eye_position - I.C;
    float D = length(oc);
    float along = -dot(oc, V);
    float3 near_v = oc + V * along;
    float d = length(near_v);
    float3 rd = near_v / max(d, 1e-4f);
    float R = NLC_HIT_LIGHT_R;
    [branch] if (d > R * 1.3f)
        return 0.0f;
    float lod = clamp(log2(max(D, 0.1f) * 0.10f), 0.0f, 4.0f);
    float n1 = nlc_shield_noise(rd, 0.35f, float2(0.05f, 0.09f) * t, lod).g - 0.5f;
    float n2 = nlc_shield_noise(rd * (0.75f + 0.25f * d), 0.55f, float2(-0.07f, 0.11f) * t, lod).r - 0.5f;
    R *= 1.0f + 0.010f * sin(t * 2.1f) + (0.024f + 0.07f * strain) * n1 + NLC_SHIELD_WOBBLE * (0.55f * n1 + 0.45f * n2);
    float r = d / R;
    [branch] if (r >= 1.0f)
        return 0.0f;

    float nz = sqrt(saturate(1.0f - r * r));
    float t1 = along - R * nz, t2 = along + R * nz;
    float sceneZ = gbuffer_load_depth(I.tctexgen.xy / I.tctexgen.w);
    float scene = sceneZ < 0.01f ? 100000.0f : sceneZ / max(dot(V, m_V[2].xyz), 0.05f);
    float front = t1 > 0.0f ? saturate((scene - t1) / 0.12f) : 0.0f;
    float back = saturate((scene - t2) / 0.12f);

    float3 nf = (oc + V * t1) / R, nb = (oc + V * t2) / R;
    float lit = nlc_hit_light_at(acos(clamp(dot(nf, hit), -1.0f, 1.0f)), T) * front;
    lit += nlc_hit_light_at(acos(clamp(dot(nb, hit), -1.0f, 1.0f)), T) * back * 0.35f;
    [branch] if (lit < 0.004f)
        return 0.0f;

    // the folds of nlc_shield_side, turned by the same swirl
    float3 axis = -oc / max(D, 0.1f);
    float sa, ca;
    sincos(NLC_SHIELD_WHIRL * (1.9f * (1.0f - r) - 0.55f * t), sa, ca);
    float3 n = nf * ca + cross(axis, nf) * sa + axis * (dot(axis, nf) * (1.0f - ca));
    float w = (nlc_shield_noise(n, 0.25f, float2(0.030f, 0.055f) * t, lod).r - 0.5f) * 0.35f;
    float a2 = nlc_shield_noise(n, 0.21f, float2(-0.025f, 0.070f) * t + w, lod).b;
    float a3 = (nlc_shield_noise(n, 0.31f, float2(0.045f, 0.080f) * t + w * 1.2f, lod).g - 0.5f) / 0.10f;
    float fold = exp(-a3 * a3) * (0.35f + 0.65f * smoothstep(0.30f, 0.62f, a2));
    float keep = 1.0f; // no light where the worn field has opened
    [branch] if (strain > 0.004f)
    {
        float m = nlc_shield_noise(n, 0.24f, float2(0.010f, -0.008f) * t, lod).b * 0.62f + nlc_shield_noise(n, 0.48f, float2(0.05f, 0.03f) * t, lod).g * 0.16f + 0.22f * nz;
        float lvl = 0.10f + 0.40f * pow(strain, 0.9f);
        keep = lerp(1.0f, 0.22f + 0.78f * smoothstep(lvl - 0.05f, lvl + 0.07f, m), smoothstep(0.0f, 0.12f, strain));
    }

    float light = lit * smoothstep(0.0f, 0.07f, T) * (0.22f + 1.15f * fold + 0.55f * pow(max(1.0f - nz, 1e-4f), 1.6f));
    light = (1.0f - exp(-1.15f * light)) * keep * smoothstep(0.0f, 0.22f, 1.0f - r);
    float near_k = saturate((D - R * 1.05f) / 0.6f); // nothing in the face of someone standing next to it
    float sprite = saturate((NLC_SHIELD_HALF - d * D / max(along, 0.1f)) / 0.25f);
    float3 tint = lerp(NLC_SHIELD_COLD, float3(1.00f, 0.50f, 0.24f), 0.75f * strain);
    return tint * (light * NLC_HIT_LIGHT_GAIN * I.c.r * near_k * sprite);
}
#endif

#endif // NLC_HIT_LIGHT_H
