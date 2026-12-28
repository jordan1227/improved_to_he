#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_slip.h"
#include "poltergeist_shell.h"
#include "poltergeist_brain.h"
#include "poltergeist_him.h"
#include "poltergeist_math.h"
#include "../../../Actor.h"
#include "../../../ai_space.h"
#include "level_graph.h"

using nlc_polter::free_static;
using nlc_polter::ray;

namespace
{
Fvector up(Fvector p, float h)
{
    p.y += h;
    return p;
}
} // namespace

void CPolterSlip::load(LPCSTR section)
{
    const auto f = [section](LPCSTR key, float def) { return READ_IF_EXISTS(pSettings, r_float, section, key, def); };
    const auto f2 = [section](LPCSTR key, float x, float y) { return READ_IF_EXISTS(pSettings, r_fvector2, section, key, (Fvector2{x, y})); };
    m_p.juke = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_juke", true);
    m_p.acts = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_juke_acts", true);
    m_p.hit = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_juke_hit", true);
    m_p.after_zap = std::max(f("nlc_juke_after_zap", 0.55f), 0.f);
    m_p.aim = std::max(f("nlc_juke_aim", 0.25f), 0.f);
    m_p.fired = f("nlc_juke_fired", 1.f);
    m_p.near_ = f("nlc_juke_near", 0.45f);
    m_p.far_ = f("nlc_juke_far", 30.f);
    m_p.way = std::clamp(f("nlc_juke_way", 1.6f), 0.1f, 3.f);
    m_p.time = std::max(f("nlc_juke_time", 0.25f), 0.05f);
    m_p.pause = f2("nlc_juke_pause", 1.f, 1.8f);
    m_p.twice = f("nlc_juke_twice", 0.f);
    m_p.twice_after = std::max(f("nlc_juke_twice_after", 0.42f), m_p.time);
    m_p.hop = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_hop", true);
    m_p.hop_from = f("nlc_hop_from", 6.f);
    m_p.hop_way = f2("nlc_hop_way", 3.f, 4.f);
    m_p.hop_way.x = std::max(m_p.hop_way.x, 0.5f);
    m_p.hop_way.y = std::clamp(m_p.hop_way.y, m_p.hop_way.x, 10.f);
    m_p.hop_time = std::max(f("nlc_hop_time", 0.35f), 0.05f);
    m_p.hop_up = f("nlc_hop_up", 0.22f);
    m_p.hop_chance = f("nlc_hop_chance", 0.6f);
    m_p.hop_pause = f("nlc_hop_pause", 5.f);
    m_p.hop_mine = f("nlc_hop_mine", 0.35f);
    m_p.room = std::clamp(f("nlc_slip_room", 0.45f), 0.f, 2.f);
    m_p.late = std::clamp(f("nlc_slip_late", 0.2f), 0.f, 1.f);
    m_p.guard = f("nlc_slip_guard", 0.35f);
}

void CPolterSlip::reinit()
{
    m_way[0] = m_way[1] = {};
    m_on = m_said = m_force_juke = m_force_hop = false;
    m_next = m_next_hop = m_aimed = m_twice_at = m_force_until = m_ask_at = 0.f;
    m_hit_at = -100.f;
    m_rnd = CRandom(u32(m_object->ID()) * 6151u + Device.dwTimeGlobal);
}

float CPolterSlip::share(const SWay& W, float t) const { return 1.f - std::pow(1.f - std::clamp(t / W.len, 0.f, 1.f), 2.4f); } // off at once, then it slows down

float CPolterSlip::since() const { return Device.fTimeGlobal - m_way[0].at; }

bool CPolterSlip::on() const { return m_on || since() < m_way[0].len + m_p.late; }

bool CPolterSlip::carries(Fvector& at) const
{
    if (!m_on)
        return false;
    const SWay& W = m_way[0];
    const float t = since();
    at.lerp(W.from, W.to, share(W, t));
    at.y += W.up * _sin(PI * std::clamp(t / W.len, 0.f, 1.f));
    return true;
}

Fvector CPolterSlip::was(float ago) const
{
    Fvector p;
    const SWay& W = m_way[0];
    p.lerp(W.from, W.to, share(W, since() - ago));
    return p;
}

Fvector CPolterSlip::lag(float now) const
{
    Fvector sum{};
    for (const SWay& W : m_way)
        if (const float t = now - W.at; t >= 0.f && t < W.len + m_p.late)
            sum.mad(Fvector().sub(W.to, W.from), share(W, t) - share(W, t - m_p.late));
    return sum;
}

// a free way, wide enough, that ends on the level's grid and on its own ground
bool CPolterSlip::room(const Fvector& dir, float way, Fvector& to) const
{
    const Fvector from = m_object->m_current_position, right{dir.z, 0.f, -dir.x};
    const float high = std::max(m_object->Position().y - from.y, 0.4f);
    Fvector want;
    want.mad(from, dir, way);
    u32 node;
    if (!ai().level_graph().valid_vertex_position(want) || !m_object->nlc_point_on_map(want, to, node) || to.distance_to_xz(want) > 0.3f)
        return false;
    to.y = ai().level_graph().vertex_plane_y(node, to.x, to.z);
    Fvector along; // up or down a slope with it
    along.sub(to, from);
    const float len = along.magnitude();
    if (len < 0.1f)
        return false;
    along.div(len);
    float at;
    for (const float side : {-0.3f, 0.3f})
        if (ray(Fvector().mad(up(from, high), right, side), along, len + m_p.room, at))
            return false;
    return _abs(to.y - from.y) < 1.2f && free_static(up(from, high), up(to, high)) && m_object->nlc_brain().inside(to);
}

void CPolterSlip::start(const Fvector& to, float len, float up_, bool hop, float now)
{
    m_way[1] = m_way[0];
    SWay& W = m_way[0];
    W.from = m_object->m_current_position;
    W.to = to;
    W.at = now;
    W.len = len;
    W.up = up_;
    W.hop = hop;
    m_on = true;
    m_said = false;
    m_aimed = 0.f;
    m_force_until = m_ask_at = 0.f;
    m_hit_at = -100.f;
}

bool CPolterSlip::juke(float now, bool again)
{
    const CActor* A = Actor();
    Fvector d, to;
    d.sub(m_object->Position(), A->Position()).y = 0.f;
    const float dist = d.magnitude();
    if (dist < 0.5f)
        return false;
    d.div(dist);
    const Fvector right{d.z, 0.f, -d.x};
    if (again)
        m_side = -m_side; // back again: he has just turned after it
    else
        m_side = m_rnd.randF() < 0.5f ? -1.f : 1.f;
    for (u32 n = 0; n < 2; ++n, m_side = -m_side)
        if (room(Fvector().mul(right, m_side), m_p.way, to))
        {
            start(to, m_p.time, 0.f, false, now);
            if (CPolterShell* S = m_object->nlc_shell())
                S->jerked();
            m_next = std::max(m_next, now + m_rnd.randF(m_p.pause.x, m_p.pause.y));
            POLTER_LOG(m_object, "%s %.1f m to the %s, he is %.1f m away", again ? "and jerks again," : "jerks", m_p.way, m_side > 0.f ? "one side" : "other side", dist);
            m_twice_at = !again && m_rnd.randF() < m_p.twice ? now + m_p.twice_after : 0.f;
            return true;
        }
    return false;
}

bool CPolterSlip::hop(float now)
{
    const CActor* A = Actor();
    Fvector d, to;
    d.sub(m_object->Position(), A->Position()).y = 0.f;
    const float dist = d.magnitude();
    if (dist < 0.1f)
        d.set(m_object->Direction()).y = 0.f;
    const float yaw = d.getH(), side = m_rnd.randF() < 0.5f ? -1.f : 1.f;
    for (const float way : {m_rnd.randF(m_p.hop_way.x, m_p.hop_way.y), m_p.hop_way.x})
        for (const float turn : {0.f, 0.5f, -0.5f, 1.f, -1.f}) // away from him, the straight way first
        {
            Fvector dir;
            dir.setHP(yaw + turn * side, 0.f);
            if (!room(dir, way, to) || to.distance_to_xz(A->Position()) < dist + 0.4f * way)
                continue;
            start(to, m_p.hop_time, m_p.hop_up, true, now);
            m_next = now + m_rnd.randF(m_p.pause.x, m_p.pause.y);
            m_next_hop = now + m_p.hop_pause;
            m_twice_at = 0.f;
            m_object->nlc_brain().stop_going(); // the old way leads from where it was
            POLTER_LOG(m_object, "hops %.1f m, he was %.1f m away", way, dist);
            m_object->nlc_shell()->hopped(m_way[0].from, m_rnd.randF() < m_p.hop_mine);
            return true;
        }
    return false;
}

void CPolterSlip::update(float now, bool free, bool light)
{
    if (m_next > now + 60.f) // the time has jumped
        m_next = 0.f;
    if (m_next_hop > now + 60.f)
        m_next_hop = 0.f;
    if ((m_force_hop || m_force_juke) && now > m_force_until)
    {
        POLTER_LOG(m_object, "no moment to %s: it has to be hidden, in a fight, and nothing else going on", m_force_hop ? "hop" : "jerk");
        m_force_hop = m_force_juke = false;
    }
    const CActor* A = Actor();
    if (m_ask_at > 0.f && (now > m_ask_at + 0.5f || m_ask_at > now + 5.f)) // that moment has passed
        m_ask_at = 0.f;
    if (!light || m_on || !A || !A->g_Alive())
    {
        if (!light)
            m_twice_at = 0.f;
        return;
    }
    if (m_force_juke || (m_force_hop && free))
    {
        const bool done = m_force_hop ? hop(now) : juke(now, false);
        if (!done)
            POLTER_LOG(m_object, "no room to %s", m_force_hop ? "hop" : "jerk");
        m_force_hop = m_force_juke = false;
        return;
    }
    if (m_twice_at > 0.f && now >= m_twice_at)
    {
        m_twice_at = 0.f;
        juke(now, true);
        return;
    }
    if (m_ask_at > 0.f && now >= m_ask_at)
    {
        m_ask_at = 0.f;
        if (m_p.juke && juke(now, false))
            return;
    }
    if (now < m_next || on())
        return;
    const CPolterBrain& B = m_object->nlc_brain();
    if (free && m_p.hop && now >= m_next_hop && B.line() && A->Position().distance_to(m_object->Position()) < m_p.hop_from)
    {
        if (m_rnd.randF() >= m_p.hop_chance)
        {
            m_next_hop = now + m_p.hop_pause; // it lets him come this time. To the side it may still jerk
            POLTER_LOG(m_object, "lets him come near, %.1f m", A->Position().distance_to(m_object->Position()));
        }
        else if (hop(now))
            return;
        else
        {
            POLTER_LOG(m_object, "no room to hop");
            m_next_hop = now + 0.5f * m_p.hop_pause;
        }
    }
    const bool aimed = m_aimed >= m_p.aim && nlc_polter::his_last_shot() < m_p.fired, hit = m_p.hit && now - m_hit_at < 0.5f;
    if (m_p.juke && (aimed || hit) && B.line() && !juke(now, false))
    {
        if (!m_said)
            POLTER_LOG(m_object, "no room to jerk");
        m_said = true;
        m_next = now + 0.7f;
    }
}

void CPolterSlip::frame(float now, float dt)
{
    if (m_way[0].at > now) // a load, or the time has jumped
        m_way[0].at = m_way[1].at = -100.f, m_on = false;
    if (m_hit_at > now)
        m_hit_at = -100.f;
    if (m_on && !m_object->is_hidden()) // laid open on its way
    {
        m_on = false;
        m_way[0].at = m_way[1].at = -100.f;
    }
    if (m_on && since() >= m_way[0].len)
    {
        m_on = false;
        m_object->m_current_position = m_way[0].to;
    }
    // how long his aim has been on the core; the sight wanders with every shot
    Fvector eye, dir;
    bool on_it = false;
    if (m_p.juke && dt > 0.f && nlc_polter::he_has_a_gun() && nlc_polter::his_aim(0.f, eye, dir))
    {
        const Fvector to = Fvector().sub(m_object->Position(), eye);
        const float along = to.dotproduct(dir);
        on_it = along > 0.3f && along < m_p.far_ && Fvector().mul(dir, along).sub(to).square_magnitude() < _sqr(m_p.near_);
    }
    m_aimed = std::clamp(m_aimed + (on_it ? dt : -1.5f * dt), 0.f, m_p.aim + 0.2f);
}

void CPolterSlip::command(LPCSTR what, int n)
{
    if (!xr_strcmp(what, "do_juke"))
        m_force_juke = true;
    else if (!xr_strcmp(what, "do_hop"))
        m_force_hop = true;
    else if (!xr_strcmp(what, "juke"))
        m_p.juke = n >= 0 ? !!n : !m_p.juke;
    else if (!xr_strcmp(what, "hop"))
        m_p.hop = n >= 0 ? !!n : !m_p.hop;
    if (strstr(what, "juke") || strstr(what, "hop"))
        m_next = m_next_hop = 0.f;
    if (!strncmp(what, "do_", 3))
        m_force_until = Device.fTimeGlobal + 6.f;
    Msg("~ [polter] jerks aside: %s, hops: %s, next in %.1f s, your aim is on its core for %.1f s, you fired %.1f s ago", m_p.juke ? "on" : "off", m_p.hop ? "on" : "off",
        std::max(m_next - Device.fTimeGlobal, 0.f), m_aimed, std::min(nlc_polter::his_last_shot(), 99.f));
}
