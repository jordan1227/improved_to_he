#ifndef NLC_BURNT_H
#define NLC_BURNT_H

// NLC: soot on the gloves and sleeves of the player after a burn of a fire poltergeist ( docs/POLTERGEIST_DESIGN.md 11.26 ), for nlc_burnt_deffer.h and
// nlc_burnt_glow.ps. The engine takes these shaders for his hands ( player_hud::nlc_rime_update, CActor::nlc_eaten ) and for charred bodies ( 6.6,
// CCustomMonster::nlc_eaten ). L_hotness.z: whole hundredths = how much of the skin, fraction = heat; w: 20000, a body: 30000 + 1000 * how fine its pattern is
#include "nlc_eaten.h"

float nlc_burnt_ss(float a, float b, float x) // also for a > b
{
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

float nlc_burnt_share() { return L_hotness.w > 19000.0f ? saturate(floor(L_hotness.z) * 0.01f) : 0.0f; }
float nlc_burnt_heat() { return L_hotness.w > 19000.0f ? saturate(frac(L_hotness.z) / 0.99f) : 0.0f; }

bool nlc_burnt_body() { return L_hotness.w > 29000.0f; }
float nlc_burnt_scale() { return max(L_hotness.w - 30000.0f, 100.0f) * 0.001f; }

float nlc_burnt_fb(float2 p)
{
    float a = 0.5f, s = 0.0f;
    [unroll] for (int i = 0; i < 4; ++i)
    {
        s += a * nlc_eaten_noise(float3(p, 0.5f));
        p = mul(p, float2x2(1.6f, 1.2f, -1.2f, 1.6f)) + 7.3f;
        a *= 0.5f;
    }
    return s / 0.94f;
}

// > 0 inside a burnt patch, about 1 = 3 cm. The pattern sits on the cloth
float nlc_burnt_front(float2 uv)
{
    const bool body = nlc_burnt_body();
    const float2 q = body ? uv * nlc_burnt_scale() : uv;
    const float3 of = body ? float3(0.60f, 0.26f, 0.14f) : float3(0.66f, 0.24f, 0.10f);
    const float v = nlc_eaten_noise(float3(q * 9.0f, 11.5f)) * of.x + nlc_eaten_noise(float3(q * 24.0f, 4.5f)) * of.y + nlc_eaten_noise(float3(q * 90.0f, 8.5f)) * of.z;
    return lerp(0.12f, body ? 1.02f : 0.56f, nlc_burnt_share()) - v;
}

#endif // NLC_BURNT_H
