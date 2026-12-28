#pragma once
// NLC: flames that code moves, as in the accepted drafts ( docs/POLTERGEIST_DESIGN.md 6.1 ). They go to nlc_fx(), after nlc_polter::on_frame emptied it
#include "../xr_3da/nlc_fx.h"

namespace nlc_flames
{
inline float step(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
inline float chance(u32 seed, u32 n) // the same for one flame all its life
{
    u32 h = seed * 2654435761u ^ (n + 1u) * 0x9E3779B9u;
    h ^= h >> 15;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    return float(h & 0xFFFFFF) / float(0x1000000);
}
inline Fvector up_(Fvector p, float h)
{
    p.y += h;
    return p;
}
inline float flicker(float t, float f) { return 0.75f + 0.25f * _sin(t * f * 2.1f) + 0.18f * _sin(t * f * 5.3f + 1.f); }
inline u8 s_tips{}; // 0 none, 1 bluish, 2 crimson: the tips of all flames made meanwhile ( docs/POLTERGEIST_DESIGN.md 6.11 )
struct tips
{
    const u8 was;
    explicit tips(u8 kind) : was(s_tips) { s_tips = kind; }
    ~tips() { s_tips = was; }
    tips(const tips&) = delete;
    tips& operator=(const tips&) = delete;
};
// a: read by nlc_fire_day.ps, 1 = no colour, then 0.8 and 0.6 bluish ( upright, round ), 0.4 and 0.2 crimson
inline u32 glow(float k, bool round = false)
{
    const float a = s_tips ? 1.2f - 0.4f * float(s_tips) - (round ? 0.2f : 0.f) : 1.f;
    return color_rgba_f(std::clamp(k, 0.f, 1.f), std::clamp(k * 0.9f, 0.f, 1.f), std::clamp(k * 0.8f, 0.f, 1.f), a);
}

// never right before the eyes: that costs most and shows least
inline void flame(const Fvector& p, float w, float h, float rot, float k, u8 sheet, u32 picture, bool flip)
{
    k *= step(0.4f, 1.3f, p.distance_to(Device.vCameraPosition));
    if (k > 0.02f)
        nlc_fx().sprites.push_back({p, w, h, rot, glow(k, sheet == SNlcFxSprite::foot), sheet, u8(picture), flip});
}

// a round one that never ends
inline void ball(const Fvector& p, float size, float k, u32 seed, float now)
{
    flame(p, size, size, 0.f, k, SNlcFxSprite::foot, (u32(now * 30.f) + u32(chance(seed, 1) * 64.f)) % 64u, chance(seed, 2) < 0.5f);
}

// two flames take turns, each keeps one animation, place and side until it is gone
inline void tongues(const Fvector& p, float size, float k, u32 seed, float spread, float now)
{
    constexpr float life = 0.55f;
    for (u32 j = 0; j < 2; ++j)
    {
        const float u = now / life + chance(seed, 9) + float(j) * 0.5f, whole = std::floor(u), a = (u - whole) * life;
        const u32 s = seed * 31u + u32(whole) * 2u + j;
        const float w = size * (0.62f + 0.5f * a / life) * (0.8f + 0.4f * chance(s, 0)), h = w * 1.45f;
        Fvector q = p;
        q.x += (chance(s, 1) - 0.5f) * 2.f * spread * size;
        q.z += (chance(s, 2) - 0.5f) * 2.f * spread * size;
        q.y += 0.45f * a + h * 0.3f;
        flame(q, w, h, (chance(s, 3) - 0.5f) * 0.5f, k * step(0.f, 0.09f, a) * step(life, 0.62f * life, a), chance(s, 4) < 0.35f ? SNlcFxSprite::long_ : SNlcFxSprite::tall,
            u32(chance(s, 5) * 4.f) * 16u + std::min(u32(a * 29.f), 15u), chance(s, 6) < 0.5f);
    }
}

inline void ember(const Fvector& p, float size, float k)
{
    if (k > 0.02f)
        nlc_fx().sprites.push_back({p, size, size, 0.f, color_rgba_f(std::min(k, 1.f), std::min(0.5f * k, 1.f), std::min(0.15f * k, 1.f), 1.f), SNlcFxSprite::spark, 0, false});
}

inline void smoke(const Fvector& p, float size, float k, float rot)
{
    k *= step(0.8f, 2.6f, p.distance_to(Device.vCameraPosition));
    if (k > 0.01f)
        nlc_fx().sprites.push_back({p, size, size, rot, color_rgba_f(0.25f, 0.24f, 0.23f, std::min(k, 1.f)), SNlcFxSprite::smoke, 0, false});
}
} // namespace nlc_flames
