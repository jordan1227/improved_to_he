#include "stdafx.h"
#include "nlc_burning.h"
#include "nlc_flames.h"
#include "nlc_sounds.h"
#include "Level.h"
#include "ai/monsters/poltergeist/poltergeist_strike.h"

using namespace nlc_flames;

namespace
{
constexpr float catches = 0.12f, dies = 0.45f, see = 55.f, few = 25.f; // s, s, m, m
struct SPatch
{
    u16 who;
    u32 strip, seed;
    Fvector p;
    nlc_burning::SHow how;
    float since, until;
    float units{}; // fuel in it
    xr_vector<std::pair<u16, float>> given{}; // who has got how much of it

    float k(float now) const { return step(since, since + catches, now) * step(until, until - dies, now); }
};
xr_vector<SPatch> s_patches;
u32 s_seed{};
ref_light s_light;
ref_sound s_snd; // one for all of it
bool s_snd_ready{};

void out(SPatch& P, float now) { P.until = std::min(P.until, std::max(now, P.since) + dies); }

void draw(const SPatch& P, float now, float k)
{
    const float eye = P.p.distance_to(Device.vCameraPosition);
    if (eye > see || k < 0.03f)
        return;
    const nlc_flames::tips kind(P.how.tips);
    const float r = P.how.radius, low = r * (1.1f + 0.5f * k);
    ball(Fvector{P.p.x, P.p.y + low * 0.2f, P.p.z}, low, 0.8f * k * (P.how.bed ? step(P.since, P.since + 0.45f, now) : 1.f), P.seed, now); // the bed
    for (u32 i = 0; !P.how.bed && i < (eye > few ? 2u : 3u); ++i)
    {
        const u32 s = P.seed * 5u + i;
        const float a = PI_MUL_2 * (float(i) / 3.f + 0.25f * chance(s, 30)), d = r * (0.35f + 0.35f * chance(s, 31));
        tongues(Fvector{P.p.x + _cos(a) * d, P.p.y, P.p.z + _sin(a) * d}, r * 0.62f * (0.5f + 0.5f * k), k, s, 0.2f, now);
    }
    if (eye > few)
        return;
    const float u = now / 1.3f + chance(P.seed, 32), a = u - std::floor(u);
    const u32 s = P.seed * 17u + u32(u);
    ember(Fvector{P.p.x + (chance(s, 1) - 0.5f) * 1.4f * r, P.p.y + 0.2f + 1.4f * a, P.p.z + (chance(s, 2) - 0.5f) * 1.4f * r}, 0.03f, k * step(1.f, 0.4f, a));
    smoke(Fvector{P.p.x + (chance(s, 3) - 0.5f) * r, P.p.y + 0.7f + 1.1f * a, P.p.z + (chance(s, 4) - 0.5f) * r}, 0.5f + 0.5f * a, 0.16f * k * step(0.f, 0.25f, a) * step(1.f, 0.5f, a), chance(s, 5) * PI_MUL_2);
}
} // namespace

void nlc_burning::light(u16 who, u32 strip, const Fvector& at, const SHow& how, float units)
{
    const float now = Device.fTimeGlobal;
    u32 n = 0;
    SPatch* old = nullptr;
    for (SPatch& P : s_patches)
        if (P.who == who && now < P.until - dies)
        {
            if (strip && P.strip && P.strip != strip)
            {
                out(P, now);
                continue;
            }
            if (!strip && P.p.distance_to_sqr(at) < _sqr(P.how.radius * 0.6f)) // it burns here already: longer
            {
                P.until = std::max(P.until, now + how.seconds);
                P.units += units;
                return;
            }
            ++n;
            if (!old || std::make_pair(P.units > 0.f, P.until) < std::make_pair(old->units > 0.f, old->until)) // without fuel first, then what would go out first
                old = &P;
        }
    if (old && n >= std::max(how.most, 1u))
        out(*old, now);
    s_patches.push_back({who, strip, ++s_seed, at, how, now, now + std::max(how.seconds, catches + dies), units});
}

bool nlc_burning::under(const Fvector& feet, float& rate, float& every, u16& who)
{
    const float now = Device.fTimeGlobal;
    rate = 0.f;
    for (const SPatch& P : s_patches)
    {
        const float mine = P.how.power / std::max(P.how.every, 0.05f), h = feet.y - P.p.y;
        if (mine <= rate || h < -0.5f || h > 0.5f || P.p.distance_to_xz_sqr(feet) > _sqr(P.how.radius) || P.k(now) < 0.5f)
            continue;
        // not through a thin wall
        Fvector from{P.p.x, std::max(P.p.y, feet.y) + 0.3f, P.p.z}, to{feet.x, from.y, feet.z};
        to.sub(from);
        const float way = to.magnitude();
        if (way > 0.1f && Level().ObjectSpace.RayTest(from, to.div(way), way, collide::rqtStatic, nullptr, nullptr))
            continue;
        rate = mine;
        every = std::max(P.how.every, 0.05f);
        who = P.who;
    }
    return rate > 0.f;
}

bool nlc_burning::spread(Fvector& middle, float& radius)
{
    const float now = Device.fTimeGlobal;
    Fvector lo{flt_max, flt_max, flt_max}, hi{-flt_max, -flt_max, -flt_max};
    for (const SPatch& P : s_patches)
        if (P.how.lights && P.k(now) >= 0.5f)
        {
            lo.min(P.p);
            hi.max(P.p);
        }
    if (lo.x > hi.x)
        return false;
    middle.add(lo, hi).mul(0.5f);
    radius = 0.5f * lo.distance_to(hi) + 1.f;
    return true;
}

float nlc_burning::take(const Fvector& feet, float wide, u16 id, float want, u16& who)
{
    const float now = Device.fTimeGlobal;
    float got = 0.f;
    for (SPatch& P : s_patches)
    {
        if (want - got < 0.0001f)
            break;
        const float h = feet.y - P.p.y;
        if (!P.how.lights || h < -0.5f || h > 0.5f || P.p.distance_to_xz_sqr(feet) > _sqr(P.how.radius + wide) || P.k(now) < 0.5f)
            continue;
        Fvector from{P.p.x, std::max(P.p.y, feet.y) + 0.3f, P.p.z}, to{feet.x, from.y, feet.z};
        to.sub(from);
        const float way = to.magnitude();
        if (way > 0.1f && Level().ObjectSpace.RayTest(from, to.div(way), way, collide::rqtStatic, nullptr, nullptr)) // not through a thin wall
            continue;
        auto it = std::find_if(P.given.begin(), P.given.end(), [id](const auto& G) { return G.first == id; });
        if (it == P.given.end())
            it = P.given.insert(P.given.end(), {id, 0.f});
        const float mine = std::clamp(P.units - it->second, 0.f, want - got);
        if (mine <= 0.f)
            continue;
        it->second += mine;
        got += mine;
        who = P.who;
    }
    return got;
}

void nlc_burning::forget(u16 id)
{
    for (SPatch& P : s_patches)
        P.given.erase(std::remove_if(P.given.begin(), P.given.end(), [id](const auto& G) { return G.first == id; }), P.given.end());
}

u32 nlc_burning::count(u16 who)
{
    return u32(std::count_if(s_patches.begin(), s_patches.end(), [who](const SPatch& P) { return who == u16(-1) || P.who == who; }));
}

void nlc_burning::frame(float now)
{
    if (s_patches.empty())
    {
        s_snd.stop();
        if (s_light)
            nlc_polter::light_off(s_light);
        return;
    }
    s_patches.erase(std::remove_if(s_patches.begin(), s_patches.end(), [now](const SPatch& P) { return now >= P.until || now < P.since; }), s_patches.end());

    // one light for all of it, in the middle of what is near
    Fvector mid{};
    float sum = 0.f, seen = 0.f;
    for (SPatch& P : s_patches)
    {
        if (!Level().Objects.net_Find(P.who))
            out(P, now);
        const float k = P.k(now);
        draw(P, now, k);
        const float eye = P.p.distance_to(Device.vCameraPosition), w = k * step(45.f, 10.f, eye) + 0.001f * k;
        mid.mad(P.p, w);
        sum += w;
        seen += k * step(45.f, 30.f, eye);
    }
    if (!std::exchange(s_snd_ready, true))
        nlc_snd::create(s_snd, "nlc_flamer", "ground_sound", "", sg_Undefined);
    if (sum > 0.f)
        nlc_snd::loops(s_snd, nullptr, Fvector().mul(mid, 1.f / sum), std::min(0.35f + 0.12f * seen, 1.f) * std::min(seen, 1.f), 1.f, Fvector2{3.f, 30.f});
    else
        s_snd.stop();
    if (seen < 0.05f || sum <= 0.f || !nlc_polter::g_quality)
    {
        if (s_light)
            nlc_polter::light_off(s_light);
        return;
    }
    mid.mul(1.f / sum).y += 0.6f;
    const float k = std::min(1.f, 0.35f + 0.12f * seen) * std::min(seen, 1.f) * 3.2f * flicker(now, 3.5f);
    nlc_polter::set_light(s_light, mid, 5.f + std::min(0.5f * seen, 4.f), Fvector{k, k * 0.44f, k * 0.12f}, mid.distance_to(Device.vCameraPosition), false);
}

void nlc_burning::clear()
{
    s_patches.clear();
    s_snd.destroy();
    s_snd_ready = false;
    s_light = nullptr;
}
