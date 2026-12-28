#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_fire.h"
#include "poltergeist_brain.h"
#include "poltergeist_strike.h"
#include "poltergeist_fx.h"
#include "poltergeist_math.h"
#include "poltergeist_him.h"
#include "../../../nlc_flames.h"
#include "../../../Level.h"
#include "../../../Actor.h"
#include "../../../Inventory.h"
#include "../../../WeaponMagazined.h"
#include "../../../../xr_3da/cameraBase.h"

// NLC: what is seen of a hidden fire poltergeist, "the hot eye", and its fireballs ( docs/POLTERGEIST_DESIGN.md 11.19 b, c ). Drawn by nlc_eye.ps and, what
// is bent behind it, nlc_fx_bend.ps. Numbers of the look as in the accepted film. The rest of the fire one: poltergeist_flame_thrower.cpp
using nlc_flames::chance;
using nlc_polter::chest;
using nlc_polter::ray;
using nlc_polter::step;

namespace
{
constexpr float ball_r = 0.095f, ball_apart = 0.60f; // m
constexpr float him_r = 0.5f, fly_most = 4.f, puff_time = 0.45f, dent_time = 0.78f; // m, s, s, s
constexpr float see = 60.f; // m

Fvector up(Fvector p, float h)
{
    p.y += h;
    return p;
}
// how near the way from a to b comes to p, and where
float passes(const Fvector& a, const Fvector& b, const Fvector& p, Fvector& at)
{
    Fvector way, to;
    way.sub(b, a);
    to.sub(p, a);
    const float l = way.square_magnitude();
    at.mad(a, way, l > EPS ? std::clamp(to.dotproduct(way) / l, 0.f, 1.f) : 0.f);
    return at.distance_to(p);
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// The aura
//////////////////////////////////////////////////////////////////////////
float CPolterFlame::heat_k() const { return !m_p.eye || !m_object->is_hidden() ? 1.f : m_p.heat_calm + (1.f - m_p.heat_calm) * step(0.35f, 0.85f, m_lit); }

void CPolterFlame::eye_frame(float now, float dt, bool hidden)
{
    const CPolterBrain& B = m_object->nlc_brain();
    // the edge catches fire within two seconds, it goes out as slowly
    const float lit = !hidden ? 0.f : B.fighting() || m_state != eIdle || fed() > 0.05f ? 1.f : step(0.25f, 1.f, std::clamp(B.senses(), 0.f, 1.f));
    m_lit = hidden ? m_lit + std::clamp(lit - m_lit, -0.5f * dt, 0.5f * dt) : 0.f;
    if (hidden && m_p.eye && m_state == eIdle && m_swell_since <= 0.f)
        m_object->nlc_height(m_p.eye_high, 1.2f * dt);
}

void CPolterFlame::passed(const Fvector& p, const Fvector& dir)
{
    if (!m_p.eye || !m_object->is_hidden() || !m_object->g_Alive() || m_eye <= 0.f)
        return;
    // where it goes through the plane of its middle
    const float now = Device.fTimeGlobal;
    Fvector to;
    to.sub(m_eye_at, p);
    const Fvector at = Fvector().mad(p, dir, to.dotproduct(dir)).sub(m_eye_at);
    if (at.magnitude() > 1.25f * m_eye)
        return;
    for (const SDent& D : m_dents)
        if (now - D.at < 0.03f && D.p.distance_to(at) < 0.03f) // the same one, in its next step
            return;
    if (m_dents.size() >= 4)
        m_dents.erase(m_dents.begin());
    m_dents.push_back({at, now});
}

// Few, they rise from its edge; when it breathes in they are pulled into it
void CPolterFlame::eye_embers(const Fvector& h, float now, float dt, float suck, float k)
{
    dt = std::min(dt, 0.05f);
    const float eye = h.distance_to(Device.vCameraPosition);
    if (k >= 0.f)
        m_embers_due = std::min(m_embers_due + dt * (5.f + 34.f * k), 4.f);
    for (; m_embers_due >= 1.f; m_embers_due -= 1.f)
    {
        if (m_embers.size() >= 70)
        {
            m_embers_due = 0.f;
            break;
        }
        const float a = m_rnd.randF(0.f, PI_MUL_2), r = m_eye * m_rnd.randF(0.8f, 1.05f);
        SEmber E;
        E.p.mad(h, Device.vCameraRight, _cos(a) * r).mad(Device.vCameraTop, _sin(a) * r);
        E.v.set(m_rnd.randF(-0.3f, 0.3f), m_rnd.randF(0.4f, 1.2f), m_rnd.randF(-0.3f, 0.3f));
        E.life = m_rnd.randF(0.7f, 1.8f);
        E.slow = false;
        m_embers.push_back(E);
    }
    for (size_t i = m_embers.size(); i--;)
    {
        SEmber& E = m_embers[i];
        E.life -= dt;
        if (E.life <= 0.f || E.p.distance_to_sqr(h) > _sqr(8.f))
        {
            E = m_embers.back();
            m_embers.pop_back();
            continue;
        }
        Fvector in, a;
        in.sub(h, E.p);
        a.mul(in, 26.f * suck);
        a.x -= 9.f * suck * in.z;
        a.z += 9.f * suck * in.x;
        a.add(Fvector{m_rnd.randF(-3.f, 3.f), m_rnd.randF(-2.f, 2.f), m_rnd.randF(-3.f, 3.f)});
        E.v.mul(std::max(1.f - (0.3f + 3.f * suck) * dt, 0.f)).mad(a, dt);
        E.p.mad(E.v, dt);
        const float r = std::max(0.010f, eye * 0.0022f), bright = std::min(E.life, 1.f);
        Fvector tail;
        tail.mad(E.p, E.v, -0.03f);
        if (tail.distance_to_sqr(E.p) < _sqr(r)) // seen as a dot at least
            tail.mad(E.p, Fvector(E.v).normalize_safe(), -r);
        SNlcFxRibbon& R = nlc_fx().ribbon();
        R.arc = true;
        R.color.set(1.f, 0.42f, 0.09f, 1.f);
        R.pts.push_back({tail, r, 0.f, 0.4f * bright});
        R.pts.push_back({E.p, r, 1.f, bright});
    }
}

// Calm: a dark, slowly turning mist with a hole, what is behind it is bent; it looks past him. It feels him: the edge catches fire, the hole turns to him. Surge and
// dash: all of it is twisted into one white point. Fed: it swells, the hole closes
void CPolterFlame::draw_eye(float now, float dt, const Fvector& core)
{
    const float t = now - m_since, breath = m_state == eBreath ? std::clamp(t / m_breath, 0.f, 1.f) : 0.f;
    const float tell = m_state == eTell ? step(0.f, 0.85f, t / m_tell) : 0.f;
    const float eaten = fed(), swell = m_swell_since > 0.f ? std::clamp((now - m_swell_since) / m_p.warn, 0.f, 1.f) : 0.f, in = sucks(now);
    const float ran = !m_runs.empty() && m_state != eBreath ? std::max(now - m_runs.back().at, 0.f) : 100.f, goes = step(0.2f, 0.f, ran); // it has just let go
    const bool dash = m_state == eDash;
    const float suck = std::max({step(0.f, 0.85f, breath), tell, in, goes, dash ? 0.55f : 0.f});
    const float white = std::max({1.25f * step(0.45f, 1.f, breath), 0.9f * tell * tell, goes, 0.55f * swell});
    const float gathers = m_state == eGather ? step(0.f, m_p.dash_gather, t) : dash ? 0.6f : 1.f; // small and weak after a dash: the moment for a grenade
    const float k = m_lit * (0.4f + 0.6f * gathers);

    // calm: it hurries and hesitates, drifts, its hole wanders. All of that is gone when it burns: that look stays as it was
    const float calm = m_p.eye_calm * (1.f - m_lit) * (1.f - suck) * (1.f - eaten), speed = 1.f + calm * (1.1f + 0.935f * _cos(1.1f * now) + 1.134f * _cos(2.7f * now + 1.f));
    m_eye_clock += dt * std::max(speed, 0.f);

    m_eye = m_p.eye_r * (1.f + calm * (0.05f * _sin(2.3f * now) + 0.045f * _sin(3.9f * now + 0.6f))) * (1.f - 0.62f * suck) * (1.f + 0.10f * k + 0.55f * eaten) * (1.f + 0.22f * _sin(PI * std::min(ran / 0.45f, 1.f))) * (1.f + 0.02f * _sin(2.1f * now)) * (0.45f + 0.55f * gathers) *
        (0.35f + 0.65f * step(0.f, 1.f, m_gathers));
    Fvector c = core;
    const float shake = 0.03f * eaten + 0.05f * swell + 0.018f * white, sways = dash ? 0.f : 1.f;
    c.x += shake * _sin(now * 41.f) + sways * 0.06f * _sin(1.1f * now);
    c.y += shake * _sin(now * 37.f + 1.f) + sways * 0.05f * _sin(1.7f * now);
    c.z += shake * _sin(now * 43.f + 2.f) + sways * 0.04f * _sin(0.9f * now);
    c.x += calm * (0.26f * _sin(0.83f * now) + 0.10f * _sin(2.1f * now));
    c.y += calm * 0.13f * _sin(1.9f * now + 0.5f);
    c.z += calm * (0.22f * _sin(0.71f * now + 2.f) + 0.08f * _sin(1.8f * now));
    m_eye_at = c;

    // calm it looks past him
    Fvector to, side;
    to.sub(Device.vCameraPosition, c);
    const float eye = to.magnitude();
    to.normalize_safe();
    side.set(to.z, 0.f, -to.x).normalize_safe();
    const float past = tanf((1.f - k) * (0.85f + 0.12f * _sin(0.8f * now)) + calm * 0.30f * _sin(1.4f * now)) * 0.9f;
    to.mad(side, past).y += (1.f - k) * 0.30f * _sin(0.6f * now + 1.f) + calm * 0.22f * _sin(1.9f * now) + 0.05f * _sin(1.3f * now);
    m_eye_to.lerp(Fvector(m_eye_to), to.normalize_safe(), 1.f - std::exp(-5.f * dt));
    if (m_eye_to.square_magnitude() < 0.01f)
        m_eye_to = to;

    SNlcFxSoft E;
    E.p = c;
    E.r = m_eye;
    E.tips = m_p.tips;
    E.to = m_eye_to;
    E.lit = k * (1.f - 0.35f * suck);
    E.suck = suck;
    E.time = m_eye_clock;
    E.off.set(calm * (0.17f * _sin(1.27f * now) + 0.09f * _sin(2.9f * now)), calm * (0.13f * _sin(1.63f * now + 1.f) + 0.07f * _sin(3.3f * now)));
    E.wisp = calm;
    E.hole = (0.34f + 0.03f * _sin(1.9f * now) + calm * 0.05f * _sin(3.1f * now)) * (1.f - 0.75f * suck) * (1.f - 0.85f * eaten);
    E.glow = 0.38f + 0.55f * k + 0.8f * suck + 1.1f * eaten + 0.08f * _sin(3.3f * now) + calm * 0.30f * std::max(_sin(2.3f * now) * _sin(0.7f * now), 0.f);
    E.white = white;
    E.seed = chance(m_object->ID(), 11);
    m_dents.erase(std::remove_if(m_dents.begin(), m_dents.end(), [now](const SDent& D) { return now < D.at || now - D.at > dent_time; }), m_dents.end());
    for (size_t i = 0; i < std::min(m_dents.size(), std::size(E.dents)); ++i)
        E.dents[i].set(m_dents[i].p.dotproduct(Device.vCameraRight) / m_eye, m_dents[i].p.dotproduct(Device.vCameraTop) / m_eye, now - m_dents[i].at, 1.f);
    nlc_fx().soft.push_back(E);
    if (const float near_ = step(40.f, 30.f, eye); near_ > 0.f)
    {
        SNlcFxBend L{c, 1.1f * m_eye, 0.f, near_, 0.f, false};
        L.twist = std::min(0.95f + 0.25f * _sin(0.7f * now) + 0.35f * k + 4.2f * suck + calm * 0.5f * _sin(1.7f * now), 2.5f);
        nlc_fx().bends.push_back(L);
    }
    draw_swell(now, core, swell, in);
    eye_embers(c, now, dt, suck, k);
}

//////////////////////////////////////////////////////////////////////////
// Fireballs: they hover above it, as many as it can throw. Bullets do nothing to them, the stream of a flamethrower burns away what flies at him
//////////////////////////////////////////////////////////////////////////
int CPolterFlame::ball_ready() const
{
    for (u32 i = 0; i < m_p.ball_n; ++i)
        if (m_ball[i] >= 1.f)
            return int(i);
    return -1;
}

bool CPolterFlame::ready_ball() const
{
    CActor* A = Actor();
    if (!A || A->Holder() || !m_p.balls || m_p.ball_power <= 0.f || m_state != eIdle || m_flare >= 0 || m_swell_since > 0.f || comes() || Device.fTimeGlobal < m_ball_next || ball_ready() < 0)
        return false;
    if (m_gathers < 0.8f || (m_p.eye ? m_lit < 0.5f : m_feels < 0.35f)) // they are not seen yet
        return false;
    const float dist = A->Position().distance_to(m_object->Position());
    return dist > m_p.ball_reach.x && dist < m_p.ball_reach.y;
}

// side by side for him, whichever way he looks at it; the middle one highest, all under the ceiling
Fvector CPolterFlame::ball_place(u32 i, float now) const
{
    Fvector side;
    side.sub(Device.vCameraPosition, m_shown).y = 0.f;
    side.normalize_safe();
    side.set(side.z, 0.f, -side.x);
    const float n = float(i) - 0.5f * float(m_p.ball_n - 1);
    const float high = std::min(1.45f * std::max(m_eye, 0.6f * m_p.eye_r) + 0.62f - 0.21f * n * n, std::max(m_roof - 0.2f, 0.3f));
    return up(Fvector().mad(m_shown, side, n * ball_apart), high + 0.03f * _sin(2.3f * now + 2.f * float(i)));
}

void CPolterFlame::ball_starts(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    CActor* A = Actor();
    const Fvector to = chest(A);
    Fvector from{};
    int i = -1;
    for (u32 n = 0; n < m_p.ball_n && i < 0; ++n) // the first one that sees him
        if (m_ball[n] >= 1.f)
        {
            from = ball_place(n, now);
            if (nlc_polter::free_line(m_object, B.core(), from) && nlc_polter::free_line(m_object, from, to))
                i = int(n);
        }
    if (i < 0)
    {
        m_ball_next = now + 0.4f;
        return;
    }
    const float hits = now + m_p.ball_tell + from.distance_to(to) / m_p.ball_speed;
    if (!nlc_polter::lands_free(hits, B.params().gap))
        return;
    nlc_polter::lands(hits);
    B.take(CPolterBrain::eBall, "a fireball");
    B.still(m_p.ball_tell + 0.1f);
    m_ball_hits = hits;
    m_flare = i;
    m_flare_at = now;
    sound(m_snd_flare, from, 0.9f, 1.f);
}

void CPolterFlame::ball_drop(LPCSTR why)
{
    if (m_flare < 0)
        return;
    m_flare = -1;
    m_ball_next = Device.fTimeGlobal + 0.5f;
    nlc_polter::lands_not(m_ball_hits);
    m_object->nlc_brain().done(CPolterBrain::eBall);
    if (why)
        POLTER_LOG(m_object, "keeps its fireball: %s", why);
}

void CPolterFlame::ball_flies(float now)
{
    CActor* A = Actor();
    const Fvector from = ball_place(u32(m_flare), now), him = chest(A);
    if (!nlc_polter::free_line(m_object, from, him))
    {
        ball_drop("no free line any more");
        return;
    }
    const Fvector to = nlc_polter::ahead_of_him(m_object, from, him, m_p.ball_speed, m_p.ball_lead);
    const float way = std::max(from.distance_to(to), 0.1f), time = way / m_p.ball_speed, fall = std::max(time, 0.35f);
    SFly F;
    F.p = from;
    F.g = 8.f * std::min(0.45f, 0.06f * way) / (fall * fall); // a flat arc
    F.v.sub(to, from).mul(1.f / time).y += 0.5f * F.g * time;
    F.at = now;
    F.seed = m_rnd.randI(1, 100000);
    m_fly.push_back(F);
    m_ball[m_flare] = 0.f;
    m_flare = -1;
    m_ball_next = now + m_rnd.randF(m_p.ball_pause.x, m_p.ball_pause.y);
    m_object->nlc_brain().done(CPolterBrain::eBall);
    if (m_snd_fly._handle())
    {
        ref_sound& S = m_fly.back().snd;
        S.clone(m_snd_fly, st_Effect, SOUND_TYPE_WORLD);
        nlc_snd::loops(S, m_object, from, 1.f, 1.f, Fvector2{4.f, 45.f});
    }
    POLTER_LOG(m_object, "its fireball flies %.1f m, %.1f m ahead of him", way, to.distance_to(him));
}

bool CPolterFlame::in_stream(const Fvector& p) const
{
    CActor* A = Actor();
    if (!A || !A->g_Alive() || !A->cam_Active() || m_p.ball_stream.x <= 0.f)
        return false;
    PIItem I = A->inventory().ActiveItem();
    CWeapon* W = I ? smart_cast<CWeapon*>(I) : nullptr;
    if (!W || W->GetState() != CWeapon::eFire || !W->IsWorking() || W->nlc_hit_type() != ALife::eHitTypeBurn)
        return false;
    Fvector to;
    to.sub(p, A->cam_Active()->vPosition);
    const float along = to.dotproduct(A->cam_Active()->vDirection);
    return along > 0.3f && along < m_p.ball_stream.x && Fvector().mad(to, A->cam_Active()->vDirection, -along).magnitude() < m_p.ball_stream.y;
}

void CPolterFlame::ball_bursts(const SFly& B, float now, LPCSTR harmless)
{
    CActor* A = Actor();
    m_puffs.push_back({B.p, now, B.seed});
    nlc_polter::sparks(B.p, 26, 2.6f, 0.8f, Fcolor{1.f, 0.55f, 0.18f, 1.f}, 0.6f);
    nlc_polter::ring(B.p, 0.3f, 5.f, 0.22f, 0.2f);
    sound(m_snd_burst, B.p, 1.f, 1.f);
    if (harmless)
    {
        POLTER_LOG(m_object, "its fireball is gone: %s", harmless);
        return;
    }
    bool hit = false;
    float dist = 100.f;
    if (A && A->g_Alive() && !m_object->get_actor_ignore())
    {
        const Fvector to = chest(A);
        dist = std::min(B.p.distance_to(to), B.p.distance_to(up(A->Position(), 0.4f)));
        if (dist < m_p.ball_radius && nlc_polter::free_static(B.p, to))
        {
            hit = true;
            nlc_polter::lands(now);
            nlc_polter::burn(m_object, B.p, m_p.ball_power * (1.f - 0.6f * step(0.5f * m_p.ball_radius, m_p.ball_radius, dist)));
        }
    }
    float at;
    if (m_p.ball_patch > 0.f && m_object->g_Alive() && ray(up(B.p, 0.1f), Fvector{0.f, -1.f, 0.f}, 1.7f, at))
    {
        nlc_burning::SHow how = m_p.ground;
        how.radius = 0.6f;
        how.seconds = m_p.ball_patch;
        nlc_burning::light(m_object->ID(), 0, up(B.p, 0.13f - at), how);
    }
    POLTER_LOG(m_object, "its fireball %s, %.1f m from him", hit ? "burns him" : "bursts", dist);
}

void CPolterFlame::balls_frame(float now, float dt, bool hidden)
{
    CActor* A = Actor();
    if (now >= m_next_roof || m_next_roof > now + 1.f)
    {
        m_next_roof = now + 0.3f;
        float at;
        m_roof = ray(m_shown, Fvector{0.f, 1.f, 0.f}, 3.5f, at) ? at : 100.f;
    }
    if (dt > 0.f)
    {
        if (!hidden || !m_p.balls)
        {
            ball_drop(hidden || !m_object->g_Alive() ? nullptr : "it is in the open");
            std::fill(std::begin(m_ball), std::end(m_ball), 0.f); // they go out with the aura
        }
        else
        {
            if (m_flare >= 0)
            {
                if (!A || !A->g_Alive() || m_state != eIdle || m_swell_since > 0.f || m_object->get_actor_ignore() || !m_object->is_ability_enabled())
                    ball_drop("something else comes first");
                else if (now - m_flare_at >= m_p.ball_tell || now < m_flare_at)
                    ball_flies(now);
            }
            if (m_state == eIdle && m_swell_since <= 0.f) // one after another
                for (u32 i = 0; i < m_p.ball_n; ++i)
                    if (m_ball[i] < 1.f)
                    {
                        m_ball[i] = std::min(m_ball[i] + dt / m_p.ball_grow, 1.f);
                        break;
                    }
        }
        for (size_t i = m_fly.size(); i--;)
        {
            SFly& F = m_fly[i];
            const Fvector was = F.p;
            F.v.y -= F.g * dt;
            F.p.mad(F.v, dt);
            nlc_snd::moves(F.snd, F.p);
            Fvector way, at = F.p;
            way.sub(F.p, was);
            LPCSTR harmless = nullptr;
            bool over = now < F.at || now - F.at > fly_most;
            if (over)
                harmless = "it burnt out";
            if (!over && A && A->g_Alive()) // into him
                for (const Fvector& p : {chest(A), up(A->Position(), 0.4f), up(A->Position(), 0.8f * A->CameraHeight())})
                    if (Fvector near_; !over && passes(was, F.p, p, near_) < him_r)
                    {
                        over = true;
                        at = near_;
                    }
            const float len = way.magnitude();
            if (len > EPS_L) // walls, doors and other big things. Looked at a little ahead: a very short way is always free
            {
                way.div(len);
                const float until = over && !harmless ? was.distance_to(at) : std::max(len, 0.15f);
                if (until > 0.1f && !nlc_polter::free_line(m_object, was, Fvector().mad(was, way, until)))
                {
                    float d;
                    over = true;
                    at.mad(was, way, ray(was, way, until + 0.05f, d) ? std::max(d - 0.08f, 0.f) : 0.f);
                }
            }
            if (in_stream(at) || in_stream(was)) // before it is at him
            {
                over = true;
                harmless = "the stream of his flamethrower";
            }
            if (!over)
                continue;
            F.snd.stop();
            SFly gone = F;
            gone.p = at;
            m_fly.erase(m_fly.begin() + i);
            ball_bursts(gone, now, harmless);
        }
    }
    draw_balls(now);
}

void CPolterFlame::draw_balls(float now)
{
    const nlc_flames::tips kind(m_p.tips);
    const auto one = [&](const Fvector& p, float r, const Fvector& tail, float hot, float seed) {
        if (r < 0.006f || p.distance_to(Device.vCameraPosition) > see)
            return;
        SNlcFxSoft S;
        S.ball = true;
        S.tips = m_p.tips;
        S.p = p;
        S.r = r;
        S.to = tail;
        S.glow = hot;
        S.seed = seed;
        nlc_fx().soft.push_back(S);
    };
    Fvector lit_at{};
    float lit = 0.f;
    const float shows = (m_p.eye ? step(0.15f, 0.55f, m_lit) : step(0.1f, 0.4f, m_feels)) * m_gathers;
    if (shows > 0.f && m_p.balls && m_object->g_Alive())
        for (u32 i = 0; i < m_p.ball_n; ++i)
        {
            const bool flares = m_flare == int(i);
            const float u = flares ? step(0.f, 0.45f, now - m_flare_at) : 0.f, r = ball_r * m_ball[i] * shows * (1.f + 0.35f * u);
            const Fvector p = ball_place(i, now);
            one(p, r, Fvector{0.f, 0.9f * r, 0.f}, 0.75f + 0.08f * _sin(9.f * now + 2.f * float(i)) + 0.9f * u, float(i) + 0.37f);
            if (flares)
            {
                lit_at = p;
                lit = 1.f + 2.f * u;
            }
        }
    for (const SFly& F : m_fly)
    {
        Fvector back;
        back.mul(F.v, -1.f).normalize_safe();
        one(F.p, 1.35f * ball_r, Fvector().mul(back, 0.8f * step(0.f, 0.12f, now - F.at)), 1.6f, float(F.seed % 64) * 0.173f);
        if (m_rnd.randF() < 45.f * Device.fTimeDelta) // none while the game is paused
            nlc_polter::sparks(F.p, 1, 0.5f, 0.2f, Fcolor{1.f, 0.6f, 0.2f, 1.f}, 0.5f);
        lit_at = F.p;
        lit = 3.f;
    }
    m_puffs.erase(std::remove_if(m_puffs.begin(), m_puffs.end(), [now](const SPuff& P) { return now < P.at || now - P.at > puff_time; }), m_puffs.end());
    for (const SPuff& P : m_puffs)
    {
        const float a = now - P.at, k = step(puff_time, 0.12f, a), out = 1.f - std::exp(-9.f * a);
        nlc_flames::ball(P.p, 0.5f + 0.9f * out, k, P.seed, now);
        for (u32 i = 0; i < 6; ++i)
        {
            Fvector d{chance(P.seed, 20 + i) - 0.5f, chance(P.seed, 30 + i) - 0.35f, chance(P.seed, 40 + i) - 0.5f};
            nlc_flames::tongues(Fvector().mad(P.p, d.normalize_safe(), 0.55f * out), 0.45f, k, P.seed * 7u + i, 0.1f, now);
        }
        nlc_flames::smoke(up(P.p, 0.2f + 0.6f * a), 0.7f + 0.6f * a, 0.3f * step(0.05f, 0.2f, a) * step(puff_time, 0.25f, a), chance(P.seed, 50) * PI_MUL_2);
        if (k * 5.f > lit)
        {
            lit_at = P.p;
            lit = 5.f * k;
        }
    }
    const float eye = lit_at.distance_to(Device.vCameraPosition);
    if (lit > 0.02f && eye < 40.f && nlc_polter::g_quality)
        nlc_polter::set_light(m_ball_light, lit_at, 5.f, Fvector{lit, 0.45f * lit, 0.12f * lit}, eye, false);
    else
        nlc_polter::light_off(m_ball_light);
}
