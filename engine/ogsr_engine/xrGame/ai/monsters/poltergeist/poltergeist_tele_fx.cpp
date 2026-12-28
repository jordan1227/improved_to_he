#include "stdafx.h"
#include "../../../nlc_arcs.h"
#include "poltergeist.h"
#include "poltergeist_brain.h"
#include "poltergeist_tele_fx.h"
#include "../../../Level.h"
#include "../../../Actor.h"
#include "../../../PhysicsShell.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../nlc_sounds.h"

int nlc_polter::g_tele_fx = 1;

namespace
{
constexpr float shape_time = 0.05f, trail_time = 0.22f, burst_time = 0.2f; // s
constexpr float seen_from = 60.f; // m
constexpr size_t most_sparks = 90;
const Fcolor blue{0.45f, 0.65f, 1.f, 1.f};
CRandom s_rnd;

// a thread is never thinner than about a pixel and a half, however far away
void thicken(SNlcFxRibbon& R)
{
    for (SNlcFxPoint& P : R.pts)
        P.r = std::max(P.r, P.p.distance_to(Device.vCameraPosition) * 0.0065f);
}

void add(const xr_vector<SNlcFxRibbon>& arcs, const Fvector& moved, const nlc_polter::SElecLook& look)
{
    static SNlcFxRibbon R;
    for (const SNlcFxRibbon& A : arcs)
    {
        R = A;
        for (SNlcFxPoint& P : R.pts)
            P.p.add(moved);
        thicken(R);
        nlc_polter::arc_out(R, look);
    }
}
} // namespace

void CPolterTeleFx::load(LPCSTR section)
{
    m_use = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_tele_fx", true);
    if (!m_use)
        return;
    nlc_snd::create(m_tick, section, "nlc_tele_sound_tell", "anomaly\\nlc_electra\\tick");
    nlc_snd::create(m_crackle, section, "nlc_tele_sound_impact", "anomaly\\nlc_electra\\arc");
}

void CPolterTeleFx::clear()
{
    m_things.clear();
    m_sparks.clear();
    m_bursts.clear();
}

// where rays from around meet its bones' shapes: the arcs lie on a barrel, not on the box around it
void CPolterTeleFx::find_spots(CPhysicsShellHolder* O, SThing& T)
{
    Fmatrix inv;
    inv.invert(O->XFORM());
    Fvector c;
    O->Center(c);
    const float r = std::max(O->Radius(), 0.1f) + 0.3f;
    collide::rq_results hits;
    for (u32 i = 0; i < 28; ++i)
    {
        Fvector from, dir;
        from.mad(c, nlc_arcs::some_dir(s_rnd), r);
        dir.sub(c, from).normalize_safe();
        const collide::ray_defs ray(from, dir, r, CDB::OPT_ONLYNEAREST, collide::rqtObject);
        if (!Level().ObjectSpace.RayQuery(hits, ray, nullptr, static_cast<CObject*>(O), [](const collide::ray_defs&, CObject* it, LPVOID mine) -> BOOL { return it == static_cast<CObject*>(mine); }, nullptr))
            continue;
        SSpot S;
        Fvector p, n;
        p.mad(from, dir, hits.r_begin()->range);
        n.invert(dir);
        inv.transform_tiny(S.p, p);
        inv.transform_dir(S.n, n);
        T.spots.push_back(S);
        T.size = std::max(T.size, p.distance_to(c));
    }
    if (T.spots.size() >= 6)
        return;
    T.spots.clear(); // no shape to be found: a ball
    T.size = std::max(O->Radius() * 0.6f, 0.1f);
    Fvector mid;
    inv.transform_tiny(mid, c);
    for (u32 i = 0; i < 16; ++i)
    {
        SSpot S;
        S.n = nlc_arcs::some_dir(s_rnd);
        S.p.mad(mid, S.n, T.size);
        T.spots.push_back(S);
    }
}

// tell: 0 not, else .. 1 it flies
void CPolterTeleFx::shape_held(SThing& T, const Fmatrix& X, const Fvector& c, float now, float tell)
{
    T.arcs.clear();
    T.shaped_at = c;
    const float eye = c.distance_to(Device.vCameraPosition), in_ = std::min((now - T.since) / 0.5f, 1.f), bulk = std::clamp(T.size, 0.2f, 1.5f);
    Fvector to_him = Fvector().sub(nlc_polter::chest(Actor()), c).normalize_safe();
    const Fvector core = m_object->nlc_brain().core();
    Fvector to_it = Fvector().sub(core, c).normalize_safe();

    // the best of a few for a direction, any of them without one
    auto spot = [&](const Fvector* side, Fvector& n) {
        const SSpot* best = nullptr;
        float most = -2.f;
        for (u32 i = 0; i < (side ? 6u : 1u); ++i)
        {
            const SSpot& S = T.spots[s_rnd.randI(int(T.spots.size()))];
            Fvector d;
            X.transform_dir(d, S.n);
            const float k = side ? d.dotproduct(*side) : 0.f;
            if (k <= most)
                continue;
            most = k;
            best = &S;
            n = d;
        }
        Fvector p;
        X.transform_tiny(p, best->p);
        return p.mad(n, 0.03f);
    };

    const u32 count = u32((2.f + 2.f * bulk) * in_ + 5.f * tell);
    for (u32 i = 0; i < count; ++i)
    {
        Fvector na, nb;
        const bool gathers = tell > 0.f && s_rnd.randF() < 0.4f + 0.6f * tell;
        const Fvector a = spot(gathers ? &to_him : nullptr, na);
        Fvector b = a;
        for (u32 n = 0; n < 5; ++n) // not through the thing
        {
            b = spot(gathers ? &to_him : nullptr, nb);
            if (na.dotproduct(nb) > 0.1f && a.distance_to(b) > 0.25f * T.size)
                break;
        }
        const float len = a.distance_to(b);
        if (len < 0.03f)
            continue;
        // over it in a bow
        Fvector m = Fvector().lerp(a, b, 0.5f);
        m.mad(Fvector().add(na, nb).normalize_safe(), len * 0.22f);
        const float k = (0.45f + 0.55f * tell) * s_rnd.randF(0.6f, 1.f), w = std::max(0.02f, eye * 0.005f) * (1.f + 0.4f * tell);
        nlc_arcs::arc(T.arcs, s_rnd, blue, a, m, 0.35f, w, k, 3, 0);
        nlc_arcs::arc(T.arcs, s_rnd, blue, m, b, 0.35f, w, k, 3, s_rnd.randF() < 0.4f ? 1 : 0);
    }

    if (!m_object->is_hidden() || in_ < 0.4f)
        return;
    if (!T.line)
    {
        // it sees the thing no more than he sees it: the current takes the way through the ground
        if (T.floor < 0.f)
            return;
        const u32 legs = tell > 0.f ? 3 + u32(2.f * tell) : s_rnd.randF() < 0.25f ? 0 : 1 + u32(s_rnd.randI(2));
        for (u32 i = 0; i < legs; ++i)
        {
            const float turn = s_rnd.randF(PI_MUL_2), out = T.size * 0.4f + s_rnd.randF(0.15f, 0.6f);
            const Fvector foot{c.x + _cos(turn) * out, c.y - T.floor + 0.02f, c.z + _sin(turn) * out};
            const Fvector side = Fvector().sub(foot, c).normalize_safe();
            Fvector n;
            const Fvector a = spot(&side, n);
            const float k = tell > 0.f ? 0.6f + 0.4f * tell : s_rnd.randF(0.3f, 0.6f);
            nlc_arcs::arc(T.arcs, s_rnd, blue, foot, a, 0.18f, std::max(0.022f + 0.03f * tell, eye * 0.005f), k, 5, tell > 0.f ? 2 : 1);
            // and crawls on the floor round its foot
            const Fvector on{foot.x + s_rnd.randF(-0.35f, 0.35f), foot.y, foot.z + s_rnd.randF(-0.35f, 0.35f)};
            nlc_arcs::arc(T.arcs, s_rnd, blue, foot, on, 0.3f, 0.02f, k * 0.7f, 3, 0);
        }
        return;
    }
    // the thread: comes and goes while it only holds the thing, stands and swells before the throw
    if (tell <= 0.f && s_rnd.randF() < 0.4f)
        return;
    Fvector n;
    const Fvector a = spot(&to_it, n);
    const float len = a.distance_to(core), amp = std::min(0.08f, 0.5f / std::max(len, 0.1f));
    const u32 halvings = len > 12.f ? 6 : 5;
    if (tell <= 0.f)
        nlc_arcs::arc(T.arcs, s_rnd, blue, a, core, amp, 0.018f, s_rnd.randF(0.2f, 0.45f), halvings, 0);
    else
    {
        const float up = std::min(0.5f + tell, 1.f);
        nlc_arcs::arc(T.arcs, s_rnd, blue, a, core, amp, 0.05f + 0.05f * up, 0.5f + 0.5f * up, halvings, 3);
        nlc_arcs::arc(T.arcs, s_rnd, blue, a, core, amp * 1.8f, 0.03f, 0.35f + 0.35f * up, halvings, 1);
    }
}

void CPolterTeleFx::spark(const Fvector& p, const Fvector& v, float now, float k)
{
    if (m_sparks.size() < most_sparks)
        m_sparks.push_back({p, v, now, s_rnd.randF(0.3f, 0.7f), k});
}

void CPolterTeleFx::sparks(float now, float dt)
{
    m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(), [&](const SSpark& S) { return now - S.born >= S.life; }), m_sparks.end());
    SNlcFx& fx = nlc_fx();
    for (SSpark& S : m_sparks)
    {
        S.v.y -= 9.8f * dt;
        S.p.mad(S.v, dt);
        const float k = S.k * (1.f - (now - S.born) / S.life), w = std::max(0.022f, S.p.distance_to(Device.vCameraPosition) * 0.0035f);
        fx.sprites.push_back({S.p, w, w, 0.f, color_rgba_f(0.7f * k, 0.85f * k, k, 1.f), SNlcFxSprite::spark, 0, false});
    }
}

void CPolterTeleFx::impact(const Fvector& p, const Fvector& v, float size, float now)
{
    m_crackle.play_at_pos(m_object, p);
    for (u32 i = 0; i < 16; ++i)
    {
        Fvector d = nlc_arcs::some_dir(s_rnd);
        d.mul(s_rnd.randF(1.5f, 4.5f)).mad(v, -0.06f);
        d.y += 1.5f;
        spark(p, d, now, 1.f);
    }
    SBurst& B = m_bursts.emplace_back();
    B.p = p;
    B.at = now;
    B.size = std::clamp(size, 0.3f, 1.2f);
    B.next_shape = 0.f;
    POLTER_LOG(m_object, "what it threw has hit something, %.1f m from him", Actor() ? p.distance_to(Actor()->Position()) : 0.f);
}

void CPolterTeleFx::flies(u16 id)
{
    for (SThing& T : m_things)
        if (T.id == id)
        {
            T.flies = true;
            T.since = Device.fTimeGlobal;
            T.v.set(0.f, 0.f, 0.f);
            T.trail.clear();
            T.next_shape = 0.f;
        }
}

void CPolterTeleFx::flight(SThing& T, const Fmatrix& X, const Fvector& c, float now)
{
    if (T.trail.empty() || T.trail.back().p.distance_to(c) > 0.12f)
    {
        STrail P{c, {}, now};
        for (Fvector& off : P.off)
            off.mul(nlc_arcs::some_dir(s_rnd), s_rnd.randF(0.05f, 0.35f) * std::max(T.size, 0.2f));
        T.trail.push_back(P);
    }
    T.trail.erase(std::remove_if(T.trail.begin(), T.trail.end(), [&](const STrail& P) { return now - P.at > trail_time; }), T.trail.end());
    SNlcFx& fx = nlc_fx();
    if (T.trail.size() > 1)
        for (u32 n = 0; n < 2; ++n)
        {
            SNlcFxRibbon& R = fx.ribbon();
            R.arc = true;
            R.color = m_object->nlc_elec().c;
            for (const STrail& P : T.trail)
            {
                const float k = 1.f - (now - P.at) / trail_time;
                R.pts.push_back({Fvector().add(P.p, P.off[n]), 0.03f * (0.4f + 0.6f * k), 0.f, k * s_rnd.randF(0.6f, 1.f)});
            }
            thicken(R);
        }
    if (now < T.next_shape)
        return;
    T.next_shape = now + shape_time;
    T.arcs.clear();
    T.shaped_at = c;
    for (u32 i = 0; i < 3; ++i)
    {
        Fvector a, b;
        X.transform_tiny(a, T.spots[s_rnd.randI(int(T.spots.size()))].p);
        X.transform_tiny(b, T.spots[s_rnd.randI(int(T.spots.size()))].p);
        if (a.distance_to(b) > 0.05f)
            nlc_arcs::arc(T.arcs, s_rnd, blue, a, b, 0.6f, 0.03f, s_rnd.randF(0.5f, 0.9f), 3, 0);
    }
}

void CPolterTeleFx::frame(CPolterTele& tele, float now, float dt, u16 thrown, float throw_at, float tell_time)
{
    if (!m_use || !nlc_polter::g_tele_fx || !Actor())
    {
        clear();
        return;
    }

    // what it holds now
    for (SThing& T : m_things)
        T.seen = T.flies;
    for (CTelekineticObject* K : m_object->CTelekinesis::objects)
    {
        CPhysicsShellHolder* O = K->get_object();
        if (!O || O->getDestroy() || (K->get_state() != TS_Raise && K->get_state() != TS_Keep))
            continue;
        SThing* T = nullptr;
        for (SThing& H : m_things)
            if (H.id == O->ID())
                T = &H;
        if (!T)
        {
            T = &m_things.emplace_back();
            T->id = O->ID();
            T->since = now;
            find_spots(O, *T);
        }
        T->flies = false; // caught again
        T->seen = true;
    }

    for (SThing& T : m_things)
    {
        if (!T.seen)
            continue;
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(T.id));
        CPhysicsShell* S = O && !O->getDestroy() ? O->PPhysicsShell() : nullptr;
        if (!S || !S->isActive())
        {
            T.seen = false;
            continue;
        }
        const Fmatrix X = O->XFORM();
        Fvector c;
        O->Center(c);
        const bool near_ = c.distance_to(Device.vCameraPosition) < seen_from;
        if (T.flies)
        {
            // a jump of its speed that gravity does not explain: it has hit something
            Fvector v;
            S->get_LinearVel(v);
            // or it lies there already: it rolled out, or has gone to sleep
            const bool hit = (T.v.square_magnitude() > 1.f && v.distance_to(T.v) > 3.f + 20.f * dt) || (now - T.since > 0.2f && v.square_magnitude() < 4.f);
            if (hit && near_)
                impact(Fvector().mad(c, Fvector(T.v).normalize_safe(), T.size * 0.7f), T.v, T.size, now);
            T.v = v;
            if (hit || now - T.since > 3.f || !S->get_ApplyByGravity()) // the last: another one has caught it
                T.seen = false;
            else if (near_)
            {
                flight(T, X, c, now);
                add(T.arcs, Fvector().sub(c, T.shaped_at), m_object->nlc_elec());
            }
            continue;
        }
        if (!near_)
            continue;
        const float tell = T.id == thrown && throw_at > 0.f ? std::clamp(1.f - (throw_at - now) / std::max(tell_time, 0.05f), 0.01f, 1.f) : 0.f;
        T.line = tele.nlc_line(O);
        if (!T.line && now >= T.next_floor)
        {
            T.next_floor = now + 0.25f;
            collide::rq_result R;
            T.floor = Level().ObjectSpace.RayPick(c, Fvector{0.f, -1.f, 0.f}, 5.f, collide::rqtStatic, R, O) ? R.range : -1.f;
        }
        if (now >= T.next_shape)
        {
            T.next_shape = now + (tell > 0.f ? 0.6f : 1.f) * shape_time * s_rnd.randF(0.8f, 1.4f);
            shape_held(T, X, c, now, tell);
        }
        add(T.arcs, Fvector().sub(c, T.shaped_at), m_object->nlc_elec());
        if (now >= T.next_spark)
        {
            T.next_spark = now + s_rnd.randF(0.5f, 1.5f) * (tell > 0.f ? 0.03f : 0.16f);
            const SSpot& P = T.spots[s_rnd.randI(int(T.spots.size()))];
            Fvector p, v;
            X.transform_tiny(p, P.p);
            X.transform_dir(v, P.n);
            v.mul(s_rnd.randF(0.3f, 1.2f));
            spark(p, v, now, 0.8f);
        }
        if (tell > 0.f && now >= T.next_tick)
        {
            T.next_tick = now + 0.13f;
            float vol = 0.6f + 0.4f * tell, freq = 1.2f + 0.8f * tell;
            Fvector2 range{4.f, 35.f};
            Fvector p = c;
            m_tick.play_no_feedback(m_object, 0, 0.f, &p, &vol, &freq, &range);
        }
    }
    m_things.erase(std::remove_if(m_things.begin(), m_things.end(), [](const SThing& T) { return !T.seen; }), m_things.end());

    for (SBurst& B : m_bursts)
    {
        const float k = 1.f - (now - B.at) / burst_time;
        if (k <= 0.f)
            continue;
        if (now >= B.next_shape)
        {
            B.next_shape = now + 0.04f;
            B.arcs.clear();
            for (u32 i = 0; i < 6; ++i)
                nlc_arcs::arc(B.arcs, s_rnd, blue, B.p, Fvector().mad(B.p, nlc_arcs::some_dir(s_rnd), B.size * s_rnd.randF(0.5f, 1.2f)), 0.4f, 0.04f, 0.3f + 0.7f * k, 4, 1);
        }
        add(B.arcs, Fvector{}, m_object->nlc_elec());
    }
    m_bursts.erase(std::remove_if(m_bursts.begin(), m_bursts.end(), [&](const SBurst& B) { return now - B.at >= burst_time; }), m_bursts.end());
    sparks(now, dt);
}
