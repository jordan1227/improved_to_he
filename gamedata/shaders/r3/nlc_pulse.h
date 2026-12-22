// NLC: the ring that runs out when the burer's wave lands or its close-range blast goes off ( burer_fx.h,
// docs/BURER_REDESIGN.md 8.22 ). One camera-facing sprite ( particles\nlc\burer_pulse.pe ); the shader finds the surface behind
// each pixel and lights the band the ring is passing over, plus a thin shell in the air. The particle's colour: r brightness,
// g radius / 10 m, b age 0 - 1, a heat 0 - 1.
#ifndef NLC_PULSE_H
#define NLC_PULSE_H

#define NLC_SHIELD_HALF 14.0f // burer_pulse.pe ( 28 m ): wide, the ring passes close by the camera
#include "nlc_shield.h"

#define NLC_PULSE_GAIN 0.62f // light
#define NLC_PULSE_WOBBLE 0.16f // how ragged the front is, share of the radius
#define NLC_PULSE_BEND 0.22f // bending of the air at the shell

#ifdef NLC_SHIELD_PS
SNlcShield nlc_pulse_eval(v2p_nlc_shield I)
{
    SNlcShield O = (SNlcShield)0;
    const float t = timers.x;
    const float R = I.c.g * 10.0f;
    const float age = saturate(I.c.b);
    const float heat = saturate(I.c.a);
    const float width = 0.10f + 0.30f * age + 0.03f * R;

    float3 V = normalize(I.Pw - eye_position);
    float3 oc = eye_position - I.C;
    float D = length(oc);
    float along = -dot(oc, V);
    float3 near_v = oc + V * along;
    float d = length(near_v);

    float sceneZ = gbuffer_load_depth(I.tctexgen.xy / I.tctexgen.w);
    float scene = sceneZ < 0.01f ? 100000.0f : sceneZ / max(dot(V, m_V[2].xyz), 0.05f);
    float3 surf = oc + V * scene;
    float sd = length(surf);

    const float reach = R * (1.0f + NLC_PULSE_WOBBLE) + width * 4.0f;
    [branch] if (d > reach && sd > reach)
        return O;

    float lod = clamp(log2(max(D, 0.1f) * 0.10f), 0.0f, 4.0f);
    float close = saturate((scene - 0.4f) / 0.8f);

    // over the ground and the walls: a bright front, dust-like light trailing behind it
    float band = 0.0f;
    [branch] if (sd < reach)
    {
        float3 n = surf / max(sd, 1e-3f);
        float3 w = nlc_shield_noise(n, 0.62f, float2(0.05f, 0.04f) * t, lod);
        float Rw = R * (1.0f + NLC_PULSE_WOBBLE * 2.0f * (w.g - 0.5f));
        float q = (sd - Rw) / width;
        float front = exp(-q * q);
        float trail = q < 0.0f ? exp(q * 0.55f) * smoothstep(0.35f, 0.75f, w.b) : 0.0f;
        band = front * (0.35f + 0.9f * smoothstep(0.30f, 0.65f, w.r)) + trail * 0.30f;
    }

    // in the air: the silhouette of the shell, only where nothing stands in front of it
    float shell = 0.0f, bend = 0.0f;
    float3 rd = near_v / max(d, 1e-3f);
    [branch] if (along > 0.0f && d < reach)
    {
        float3 w = nlc_shield_noise(rd, 0.55f, float2(0.06f, 0.05f) * t, lod);
        float q = (d - R * (1.0f + NLC_PULSE_WOBBLE * 1.4f * (w.g - 0.5f))) / (width * 0.8f);
        float p = exp(-q * q) * saturate((scene - along) / 0.4f);
        shell = p * smoothstep(0.28f, 0.66f, w.b) * 0.45f;
        bend = p;
    }

    const float3 cold = NLC_SHIELD_COLD;
    const float3 hot = float3(1.00f, 0.45f, 0.20f);
    const float side = saturate((NLC_SHIELD_HALF - length(I.Pw - I.C)) / 2.0f); // the sprite's border
    O.glow = lerp(cold, hot, heat) * (band + shell) * I.c.r * NLC_PULSE_GAIN * close * side;
    O.mask = saturate(bend * I.c.r * 1.3f) * side;
    O.bend = float2(dot(rd, m_V[0].xyz), dot(rd, m_V[1].xyz)) * bend * NLC_PULSE_BEND;
    O.dist = max(along, 0.5f);
    return O;
}
#endif

#endif // NLC_PULSE_H
