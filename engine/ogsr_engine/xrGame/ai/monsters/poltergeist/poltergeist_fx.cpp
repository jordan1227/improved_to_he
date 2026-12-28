#include "stdafx.h"
#include "poltergeist_fx.h"
#include "poltergeist_math.h"
#include "../../../nlc_arcs.h"

namespace
{
struct SBit
{
    enum EKind : u8
    {
        eSpark,
        eGrit,
        ePuff,
        eFlash,
        eNeedle,
        eRing
    } kind;
    Fvector p, v;
    float born, life, from, to, rot;
    Fcolor color;
};
xr_vector<SBit> s_bits;
CRandom s_rnd{7};
constexpr size_t most = 700;
constexpr float see = 60.f;

bool room(const Fvector& p) { return s_bits.size() < most && p.distance_to_sqr(Device.vCameraPosition) < _sqr(see); }
} // namespace

void nlc_polter::sparks(const Fvector& p, u32 n, float speed, float up, const Fcolor& color, float life, float width)
{
    for (; n && room(p); --n)
    {
        Fvector v = nlc_arcs::some_dir(s_rnd);
        v.mul(speed * s_rnd.randF(0.35f, 1.f)).y += up;
        s_bits.push_back({SBit::eSpark, p, v, Device.fTimeGlobal, life * s_rnd.randF(0.5f, 1.2f), width, width, 0.f, color});
    }
}
void nlc_polter::drop(const Fvector& p, const Fvector& v, float life, const Fcolor& color, float width)
{
    if (room(p))
        s_bits.push_back({SBit::eSpark, p, v, Device.fTimeGlobal, std::max(life, 0.05f), width, width, 0.f, color});
}
void nlc_polter::grit(const Fvector& p, u32 n, float speed, float up, const Fcolor& color, float life, float size)
{
    for (; n && room(p); --n)
    {
        Fvector v = nlc_arcs::some_dir(s_rnd);
        v.mul(speed * s_rnd.randF(0.35f, 1.f)).y += up * s_rnd.randF(0.6f, 1.2f);
        s_bits.push_back({SBit::eGrit, p, v, Device.fTimeGlobal, life * s_rnd.randF(0.6f, 1.2f), size * s_rnd.randF(0.6f, 1.3f), 0.f, s_rnd.randF(PI_MUL_2), color});
    }
}
void nlc_polter::puff(const Fvector& p, const Fvector& v, float from, float to, float life, const Fcolor& color)
{
    if (room(p))
        s_bits.push_back({SBit::ePuff, p, v, Device.fTimeGlobal, std::max(life, 0.05f), from, to, s_rnd.randF(PI_MUL_2), color});
}
void nlc_polter::flash(const Fvector& p, float size, float life, const Fcolor& color)
{
    if (room(p))
        s_bits.push_back({SBit::eFlash, p, {}, Device.fTimeGlobal, std::max(life, 0.02f), size, size, 0.f, color});
}
void nlc_polter::needles(const Fvector& p, u32 n, float from, float to, const Fcolor& color, float life)
{
    for (; n && room(p); --n)
    {
        Fvector d = nlc_arcs::some_dir(s_rnd);
        d.y = _abs(d.y);
        s_bits.push_back({SBit::eNeedle, p, d.mul(s_rnd.randF(from, to)), Device.fTimeGlobal, std::max(life, 0.02f), 0.02f, 0.f, 0.f, color});
    }
}

void nlc_polter::ring(const Fvector& p, float k, float speed, float life, float from)
{
    if (room(p))
        s_bits.push_back({SBit::eRing, p, {}, Device.fTimeGlobal, std::max(life, 0.05f), from, from + speed * life, s_rnd.randF(), {0.f, 0.f, 0.f, k}});
}
void nlc_polter::wave(const Fvector& p, float k, const Fcolor& dust)
{
    ring(p, k, 13.f, 0.45f);
    float at;
    if (!ray(p, Fvector{0.f, -1.f, 0.f}, 3.f, at))
        return;
    for (u32 i = 0; i < 14; ++i)
    {
        const float a = PI_MUL_2 * float(i) / 14.f + s_rnd.randF(-0.2f, 0.2f), v = 7.f * k * s_rnd.randF(0.75f, 1.1f);
        const Fvector d{_cos(a), 0.f, _sin(a)};
        float wall;
        const float room_ = ray(Fvector{p.x, p.y - at + 0.4f, p.z}, d, 3.5f, wall) ? std::max(wall - 0.4f, 0.f) : 3.5f; // not through walls
        puff(Fvector{p.x + d.x * std::min(0.4f, room_), p.y - at + 0.16f, p.z + d.z * std::min(0.4f, room_)}, Fvector{d.x * std::min(v, room_ * 2.2f), 0.35f, d.z * std::min(v, room_ * 2.2f)}, 0.35f, 1.1f, 1.9f,
             {dust.r, dust.g, dust.b, 0.42f * std::min(k, 1.f)});
    }
}

void nlc_polter::fx_frame(float now, float dt)
{
    if (s_bits.empty())
        return;
    s_bits.erase(std::remove_if(s_bits.begin(), s_bits.end(), [now](const SBit& B) { return now >= B.born + B.life || now < B.born; }), s_bits.end());
    SNlcFx& fx = nlc_fx();
    for (SBit& B : s_bits)
    {
        const float a = (now - B.born) / B.life, eye = std::max(B.p.distance_to(Device.vCameraPosition), 0.5f);
        const auto shine = [&](float k) { return color_rgba_f(std::min(B.color.r * k, 1.f), std::min(B.color.g * k, 1.f), std::min(B.color.b * k, 1.f), 1.f); };
        switch (B.kind)
        {
        case SBit::eSpark: {
            B.v.y -= 9.8f * dt;
            B.p.mad(B.v, dt);
            SNlcFxRibbon& R = fx.ribbon();
            R.arc = true;
            R.color = B.color;
            Fvector tail;
            tail.mad(B.p, B.v, -0.022f);
            const float r = std::max(B.from, eye * 0.0035f), k = 1.f - a * a;
            R.pts.push_back({tail, r, 0.f, 0.2f * k});
            R.pts.push_back({B.p, r, 1.f, k});
            break;
        }
        case SBit::eGrit: {
            B.v.y -= 9.8f * dt;
            B.p.mad(B.v, dt);
            const float size = std::max(B.from, eye * 0.0025f);
            fx.sprites.push_back({B.p, size, size, B.rot + a * 9.f, color_rgba_f(B.color.r, B.color.g, B.color.b, std::min((1.f - a) * 4.f, 1.f)), SNlcFxSprite::grit, 0, false});
            break;
        }
        case SBit::ePuff: {
            B.v.mul(std::exp(-dt * 2.2f)); // the air stops it
            B.p.mad(B.v, dt);
            const float size = B.from + (B.to - B.from) * _sqrt(a), k = B.color.a * std::min(a * 8.f, 1.f) * (1.f - a) * std::clamp((eye - 0.6f) / 1.4f, 0.f, 1.f);
            if (k > 0.01f)
                fx.sprites.push_back({B.p, size, size, B.rot + a * 0.5f, color_rgba_f(B.color.r, B.color.g, B.color.b, k), SNlcFxSprite::smoke, 0, false});
            break;
        }
        case SBit::eFlash: fx.sprites.push_back({B.p, B.from, B.from, B.rot, shine(1.f - a), SNlcFxSprite::spark, 0, false}); break;
        case SBit::eRing: fx.bends.push_back({B.p, (B.from + (B.to - B.from) * a) / 0.8f, 0.16f, B.color.a * (1.f - a), B.rot, true}); break;
        case SBit::eNeedle: {
            SNlcFxRibbon& R = fx.ribbon();
            R.arc = true;
            R.color = B.color;
            Fvector near_, far_;
            near_.mad(B.p, B.v, 0.6f * a);
            far_.mad(B.p, B.v, std::min(0.4f + a, 1.f));
            const float r = std::max(B.from, eye * 0.005f);
            R.pts.push_back({near_, r, 0.f, 1.f - a});
            R.pts.push_back({far_, r, 1.f, 0.4f * (1.f - a)});
            break;
        }
        }
    }
}
void nlc_polter::fx_clear() { s_bits.clear(); }
