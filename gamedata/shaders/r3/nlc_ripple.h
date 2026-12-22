// NLC: a bullet meets the burer's shield or what it holds: rings of bent air run out from the point ( burer_fx.h,
// docs/BURER_REDESIGN.md 8.33 ). One camera-facing sprite ( particles\nlc\burer_ripple.pe ). The particle's colour: r light,
// g age 0 - 1, b size / 2.
#ifndef NLC_RIPPLE_H
#define NLC_RIPPLE_H

#define NLC_SHIELD_HALF 1.4f // burer_ripple.pe ( 2.8 m )
#include "nlc_shield.h"

#define NLC_RIPPLE_BEND 0.19f // metres, x size
#define NLC_RIPPLE_LIGHT 0.16f // a faint edge on the first ring

#ifdef NLC_SHIELD_PS
SNlcShield nlc_ripple_eval(v2p_nlc_shield I)
{
    SNlcShield O = (SNlcShield)0;
    const float q = saturate(I.c.g);
    const float L = max(I.c.b * 2.0f, 0.05f);

    float3 p = I.Pw - I.C;
    float2 xy = float2(dot(p, m_V[0].xyz), dot(p, m_V[1].xyz));
    float d = length(xy);
    float R = 0.08f + 1.25f * pow(q, 0.7f) * L;
    [branch] if (d > R + 0.5f * L || d > NLC_SHIELD_HALF)
        return O;

    float3 V = I.C - eye_position;
    float D = length(V);
    float3 ray = normalize(I.Pw - eye_position);
    float sceneZ = gbuffer_load_depth(I.tctexgen.xy / I.tctexgen.w);
    float scene = sceneZ < 0.01f ? 100000.0f : sceneZ / max(dot(ray, m_V[2].xyz), 0.05f);
    float seen = saturate((scene - D + 0.5f) / 0.3f) * saturate((D - 0.4f) / 0.6f) * saturate((NLC_SHIELD_HALF - d) / 0.2f);

    float e = (d - R * 0.8f) / (0.24f * L);
    e = exp(-e * e) * pow(1.0f - q, 1.2f);
    float g = (d - R) / (0.06f * L);
    g = exp(-g * g) * pow(1.0f - q, 1.5f);

    O.glow = NLC_SHIELD_COLD * (g * NLC_RIPPLE_LIGHT * I.c.r * seen);
    O.mask = saturate(e * 4.0f) * seen;
    O.bend = xy / max(d, 1e-3f) * sin((d - R) / (0.055f * L)) * NLC_RIPPLE_BEND * L;
    O.dist = D;
    return O;
}
#endif

#endif // NLC_RIPPLE_H
