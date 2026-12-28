#ifndef NLC_SKIN_H
#define NLC_SKIN_H

// NLC: the body of a poltergeist while it is seen ( docs/POLTERGEIST_DESIGN.md 11.17 d ), used by nlc_gone_deffer.h ( what it looks like ) and nlc_skin_glow.ps
// ( what of it shines by itself ). L_hotness.z = kind ( 1 an electric one, 2 a fire one ) + 10 * whole steps of the look, 50 = 1, + how much is gone * 0.99;
// w: world height of its feet
#include "nlc_eaten.h"

bool nlc_skin_fire() { return fmod(floor(L_hotness.z), 10.0f) > 1.5f; }
float nlc_skin_look() { return floor(floor(L_hotness.z) * 0.1f) / 50.0f; } // a fire one: its heat; an electric one: half of its glow
float nlc_skin_gone() { return saturate(frac(L_hotness.z) / 0.99f); }

// m to the edge of what is gone, below 0 = gone
float nlc_skin_left(float3 W, bool fire, float share)
{
    [branch] if (share <= 0.002f)
        return 1.0f;
    if (share > 0.995f)
        return -1.0f;
    const float ragged = nlc_eaten_noise(W * 9.0f) * 0.6f + nlc_eaten_noise(W * 31.0f) * 0.4f - 0.5f;
    if (fire)
        return (W.y - L_hotness.w) - (share * 2.1f - 0.35f) + ragged * 0.34f;
    const float3 chest = float3(m_W[0][3], L_hotness.w + 0.6f, m_W[2][3]);
    return 1.55f * (1.0f - share) - 0.12f - length(W - chest) + ragged * 0.30f;
}

float nlc_skin_fb(float3 p)
{
    float a = 0.5f, s = 0.0f;
    [unroll] for (int i = 0; i < 4; ++i)
    {
        s += a * nlc_eaten_noise(p);
        p = p.zxy * 2.03f + 5.1f;
        a *= 0.5f;
    }
    return s / 0.94f;
}

// the pattern sits on the skin, in about metres
float3 nlc_skin_at(float2 uv) { return float3(uv * 1.7f, 0.35f); }

float3 nlc_skin_heat(float x)
{
    x = max(x, 0.0f);
    return float3(3.1f, 1.02f, 0.17f) * pow(x, 1.35f) + float3(1.4f, 1.75f, 1.1f) * pow(x, 4.2f);
}

// burnt skin, linear
float3 nlc_skin_coal(float2 uv) { return float3(0.035f, 0.030f, 0.028f) * (0.6f + nlc_skin_fb(nlc_skin_at(uv) * 42.0f + 3.0f)); }

// its cracks glow
float3 nlc_skin_embers(float2 uv, float h)
{
    const float3 r = nlc_skin_at(uv);
    const float crack = abs(nlc_skin_fb(r * 9.0f + 7.0f) - 0.5f), spots = nlc_skin_fb(r * 14.0f);
    return nlc_skin_heat(0.95f * (1.0f - smoothstep(0.0f, 0.05f, crack)) * (0.6f + 0.4f * sin(timers.x * 5.0f + r.y * 9.0f)) + 0.5f * smoothstep(0.55f, 0.8f, spots)) * h * 0.5f;
}

#endif // NLC_SKIN_H
