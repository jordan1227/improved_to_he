#include "stdafx.h"
#include "poltergeist_alight.h"
#include "poltergeist_tingle.h"
#include "poltergeist_math.h"
#include "poltergeist_strike.h"
#include "../../../nlc_flames.h"
#include "../../../nlc_sounds.h"
#include "../../../Actor.h"
#include "../../../Inventory.h"
#include "../../../../xr_3da/IGame_Persistent.h"

using nlc_polter::step;

namespace
{
constexpr u32 sites_n = 6, tongues_most = 40, puffs_most = 70;
constexpr float smokes = 2.2f, cools = 1.9f; // s after the last flame

struct SCfg
{
    bool ready{}, use{}, soot{};
    float time{}, rain{}, power{};
} s_cfg;

struct SSite // where the cloth burns
{
    bool on{};
    u8 part{};
    u16 spot{};
    float from{}, next{}, unseen{};
} s_site[sites_n];
struct STongue
{
    u8 part, row;
    u16 spot;
    bool flip, moved;
    float born, life, h, w, lean;
    Fvector was, v; // of its foot in the world
};
xr_vector<STongue> s_tongues;
struct SPuff // smoke or an ember, in the world: they stay behind when he moves
{
    Fvector p, v;
    float born, life, size, rot;
    bool ember;
};
xr_vector<SPuff> s_puffs;

CRandom s_rnd{47};
float s_since{-100.f}, s_until{-100.f};
u16 s_who{u16(-1)};
float s_soot{}, s_soot_from{}; // 0 .. 1 how much of the cloth
u32 s_slot{u32(-1)};
float s_smoke_due{}, s_ember_due{};
ref_light s_light;
ref_sound s_snd;

void config()
{
    if (std::exchange(s_cfg.ready, true))
        return;
    constexpr LPCSTR sect = "m_poltergeist_e";
    nlc_snd::create(s_snd, sect, "nlc_alight_sound", "", sg_Undefined);
    s_cfg.use = READ_IF_EXISTS(pSettings, r_bool, sect, "nlc_alight", true);
    s_cfg.soot = READ_IF_EXISTS(pSettings, r_bool, sect, "nlc_alight_soot", true);
    s_cfg.time = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_alight_time", 3.2f), 0.5f, 10.f);
    s_cfg.rain = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_alight_rain", 0.5f), 0.f, 1.f);
    s_cfg.power = std::max(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_alight_power", 0.015f), 0.f);
}

float burns(float now) { return step(s_since, s_since + 0.2f, now) * step(s_until, s_until - 1.1f, now); } // all in all, 0 .. 1

void out()
{
    s_since = s_until = -100.f;
    s_who = u16(-1);
    s_tongues.clear();
    s_puffs.clear();
    for (SSite& S : s_site)
        S = SSite{};
    s_smoke_due = s_ember_due = 0.f;
}

void sites_frame(float now, float dt, float k)
{
    for (SSite& S : s_site)
    {
        Fvector p, n;
        if (S.on && nlc_polter::hand_at(S.part, S.spot, p, n))
            S.unseen = 0.f;
        else if ((S.unseen += dt) > 0.25f || !S.on) // turned away or another model: somewhere else
        {
            S.on = nlc_polter::hand_some(s_rnd, S.part, S.spot);
            for (const SSite& O : s_site) // not all in one place
                if (Fvector q, m; S.on && &O != &S && O.on && nlc_polter::hand_at(S.part, S.spot, p, n) && nlc_polter::hand_at(O.part, O.spot, q, m) && p.distance_to(q) < 0.035f)
                    S.on = false;
            S.unseen = 0.f;
            S.next = std::max(now + s_rnd.randF(0.f, 0.12f), S.from);
        }
        if (!S.on || now < S.next || k < 0.08f || s_tongues.size() >= tongues_most)
            continue;
        STongue T{};
        T.part = S.part;
        T.spot = nlc_polter::hand_near(s_rnd, S.part, S.spot, 0.028f);
        T.row = u8(s_rnd.randI(4));
        T.flip = s_rnd.randF() < 0.5f;
        T.born = now;
        T.life = s_rnd.randF(0.38f, 0.62f);
        T.h = s_rnd.randF(0.030f, 0.066f) * (0.45f + 0.55f * k);
        T.w = T.h * s_rnd.randF(0.55f, 0.75f);
        T.lean = s_rnd.randF(-0.22f, 0.22f);
        s_tongues.push_back(T);
        S.next = now + T.life * s_rnd.randF(0.30f, 0.50f);
    }
}

void tongues_draw(float now, float dt, float k)
{
    s_tongues.erase(std::remove_if(s_tongues.begin(), s_tongues.end(), [now](const STongue& T) { return now < T.born || now - T.born >= T.life; }), s_tongues.end());
    for (STongue& T : s_tongues)
    {
        Fvector p, n;
        if (!nlc_polter::hand_at(T.part, T.spot, p, n))
            continue;
        const Fvector at = Fvector().add(p, Device.vCameraPosition);
        if (T.moved && dt > 0.001f)
        {
            Fvector v = Fvector().sub(at, T.was).div(dt);
            if (const float l = v.magnitude(); l > 7.f)
                v.mul(7.f / l);
            T.v.lerp(T.v, v, std::min(12.f * dt, 1.f));
        }
        T.was = at;
        T.moved = true;
        // up, and it stays behind when the arm moves
        const Fvector dir{-0.30f * T.v.x, 1.f - 0.30f * T.v.y, -0.30f * T.v.z};
        const float x = dir.dotproduct(Device.vCameraRight) + T.lean, y = std::max(dir.dotproduct(Device.vCameraTop), 0.15f), len = std::clamp(_sqrt(x * x + y * y), 0.6f, 1.5f);
        const float rot = atan2f(x, y), a = (now - T.born) / T.life, grows = step(0.f, 0.25f, a), h = T.h * len * (0.55f + 0.45f * grows);
        p.mul(1.f - std::min(0.008f / std::max(p.magnitude(), 0.05f), 0.1f)); // before the cloth
        p.mad(Device.vCameraTop, 0.40f * h * _cos(rot)).mad(Device.vCameraRight, 0.40f * h * _sin(rot));
        const float b = k * step(0.f, 0.14f, a) * step(1.f, 0.60f, a);
        if (b > 0.03f)
            nlc_fx().hud_sprites.push_back({p, T.w, h, rot, color_rgba_f(std::min(b, 1.f), std::min(0.74f * b, 1.f), std::min(0.50f * b, 1.f), 1.f), SNlcFxSprite::tall,
                                            u8(T.row * 16u + std::min(u32(a * 16.f), 15u)), T.flip});
    }
}

void puff_new(float now, bool ember)
{
    if (s_puffs.size() >= puffs_most)
        return;
    const SSite& S = s_site[s_rnd.randI(sites_n)];
    Fvector p, n;
    if (!S.on || !nlc_polter::hand_at(S.part, nlc_polter::hand_near(s_rnd, S.part, S.spot, 0.03f), p, n))
        return;
    SPuff P{};
    P.p.add(p, Device.vCameraPosition).mad(n, 0.004f);
    P.ember = ember;
    P.born = now;
    P.rot = s_rnd.randF(PI_MUL_2);
    P.life = ember ? s_rnd.randF(0.35f, 0.9f) : s_rnd.randF(0.7f, 1.3f);
    P.size = ember ? s_rnd.randF(0.0022f, 0.0042f) : s_rnd.randF(0.035f, 0.06f);
    P.v.set(s_rnd.randF(-0.05f, 0.05f), ember ? s_rnd.randF(0.15f, 0.42f) : s_rnd.randF(0.12f, 0.22f), s_rnd.randF(-0.05f, 0.05f));
    s_puffs.push_back(P);
}

void puffs_frame(float now, float dt, float k)
{
    s_puffs.erase(std::remove_if(s_puffs.begin(), s_puffs.end(), [now](const SPuff& P) { return now < P.born || now - P.born >= P.life; }), s_puffs.end());
    const float fire = 0.35f * k;
    for (SPuff& P : s_puffs)
    {
        const float a = (now - P.born) / P.life;
        P.p.mad(P.v, dt);
        if (P.ember)
            P.p.x += _sin(now * 9.f + P.rot) * 0.05f * dt;
        const Fvector p = Fvector().sub(P.p, Device.vCameraPosition);
        const float z = p.dotproduct(Device.vCameraDirection);
        if (z < 0.12f)
            continue;
        if (P.ember)
        {
            const float b = (1.f - a) * (0.6f + 0.4f * _sin(now * 31.f + P.rot * 7.f));
            nlc_fx().hud_sprites.push_back({p, P.size, P.size, 0.f, color_rgba_f(b, 0.42f * b, 0.10f * b, 1.f), SNlcFxSprite::spark, 0, false});
        }
        else
        {
            const float size = P.size * (1.f + 2.2f * a), b = 0.20f * step(0.f, 0.25f, a) * step(1.f, 0.35f, a) * step(0.12f, 0.25f, z);
            // nlc_smoke_hud.ps: r = the light of the fire on it, the light of the place it works out itself
            nlc_fx().hud_sprites.push_back({p, size, size, P.rot + a * 0.8f, color_rgba_f(fire, 0.f, 0.f, b), SNlcFxSprite::smoke, 0, false});
        }
    }
}
} // namespace

void nlc_polter::alight(u16 who)
{
    config();
    CActor* A = Actor();
    if (!s_cfg.use || !A || !A->g_Alive() || A->Holder())
        return;
    const float now = Device.fTimeGlobal;
    float time = s_cfg.time, rain = g_pGamePersistent ? g_pGamePersistent->Environment().nlc_rain_density_base : 0.f, at;
    if (rain > 0.02f && !ray(Device.vCameraPosition, Fvector{0.f, 1.f, 0.f}, 40.f, at)) // not under a roof
        time *= 1.f + (s_cfg.rain - 1.f) * std::min(rain * 1.6f, 1.f);
    if (now >= s_until || now < s_since)
    {
        out();
        s_since = now;
        for (SSite& S : s_site)
            S.from = now + s_rnd.randF(0.f, 0.35f);
        s_soot_from = s_soot;
    }
    s_until = std::max(s_until, now + time);
    s_who = who;
}

float nlc_polter::alight_rate(u16& who)
{
    const float now = Device.fTimeGlobal;
    if (s_who == u16(-1) || now < s_since || now >= s_until)
        return 0.f;
    who = s_who;
    return s_cfg.power;
}

void nlc_polter::alight_frame(float now, float dt)
{
    CActor* A = Actor();
    if (!A || !A->g_Alive() || A->Holder() || now < s_since)
    {
        if (s_until > 0.f || s_soot > 0.f)
        {
            out();
            s_soot = 0.f;
            if (A)
                A->nlc_soot(0.f, 0.f);
        }
        light_off(s_light);
        s_snd.stop();
        return;
    }
    const u32 slot = A->inventory().GetActiveSlot();
    if (std::exchange(s_slot, slot) != slot && now >= s_until)
        s_soot = 0.f; // he has put it away: his hands were out of sight
    if (s_until < 0.f)
    {
        light_off(s_light);
        s_snd.stop();
        A->nlc_soot(s_soot, 0.f);
        return;
    }

    const float k = now < s_until ? burns(now) : 0.f, after = now - s_until;
    if (after > smokes + 1.4f)
        out();
    else if (hand_parts())
    {
        if (dt > 0.f)
        {
            if (now < s_until + smokes)
                sites_frame(now, dt, k);
            const float left = k > 0.f ? 1.f : step(smokes, 0.f, after);
            for (s_smoke_due = std::min(s_smoke_due + dt * (now < s_until ? 9.f : 16.f * left), 4.f); s_smoke_due >= 1.f; s_smoke_due -= 1.f)
                puff_new(now, false);
            for (s_ember_due = std::min(s_ember_due + dt * (now < s_until ? 14.f * k : 5.f * left), 4.f); s_ember_due >= 1.f; s_ember_due -= 1.f)
                puff_new(now, true);
        }
        tongues_draw(now, dt, k);
        puffs_frame(now, dt, k);
    }

    nlc_snd::loops(s_snd, nullptr, Fvector{}, 0.8f * k, 1.f, Fvector2{2.f, 30.f}, sm_2D);
    // the soot spreads from where it was, its edge glows a little longer than the flames last
    const float a = now - s_since;
    if (s_cfg.soot && s_until > 0.f)
        s_soot = std::max(s_soot, s_soot_from + (std::min(s_soot_from + 0.75f, 1.f) - s_soot_from) * (1.f - std::exp(-a / 0.85f)));
    A->nlc_soot(s_soot, s_until > 0.f ? step(0.f, 0.3f, a) * step(cools, -0.6f, after) : 0.f);

    if (k > 0.02f && g_quality)
    {
        const float b = 1.15f * k * nlc_flames::flicker(now, 4.f);
        set_light(s_light, Fvector().mad(Device.vCameraPosition, Device.vCameraDirection, 0.34f).mad(Device.vCameraTop, -0.05f), 2.4f, Fvector{1.f * b, 0.42f * b, 0.11f * b}, 0.3f, false);
    }
    else
        light_off(s_light);
}

void nlc_polter::alight_clear()
{
    out();
    s_soot = s_soot_from = 0.f;
    s_slot = u32(-1);
    s_light = nullptr;
    s_snd.destroy();
    s_cfg.ready = false;
}
