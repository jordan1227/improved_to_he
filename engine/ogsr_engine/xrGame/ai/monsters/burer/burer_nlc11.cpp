// NLC burer pass 13 (docs/BURER_REDESIGN.md 8.33, 8.34): the thing held as cover swings out of the blast's line, to the left, the
// right or up, and comes back once the wave has left. The wave used to fly through it.
#include "stdafx.h"
#include "burer.h"
#include "burer_fx.h"
#include "../../../level.h"
#include "../../../PhysicsShell.h"
#include "../../../PhysicsShellHolder.h"
#include "../ai_monster_utils.h"

namespace
{
constexpr float slack = 0.15f; // m short of its place is good enough for the blast to leave
constexpr u32 wait_ms = 150; // the blast waits this long for a slow one, then it is let go
constexpr u32 back_time = 450;

bool nlc11_static_hit(const Fvector& from, const Fvector& dir, float len)
{
    collide::rq_result rq;
    return Level().ObjectSpace.RayPick(from, dir, len, collide::rqtStatic, rq, nullptr);
}
} // namespace

void CBurer::nlc_load_pass13(LPCSTR section)
{
    NlcSwingCfg& c = m_nlc_swing_cfg;
    c.on = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_barricade_swing", false);
    c.ms = std::clamp(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_barricade_swing_ms", 270), u32(100), u32(1000));
    c.back_ms = _min(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_barricade_swing_back_ms", 80), u32(1000));
    c.speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_barricade_swing_speed", 12.f), 1.f, 30.f);
    c.accel = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_barricade_swing_accel", 130.f), 5.f, 400.f);
    c.gain = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_barricade_swing_gain", 14.f), 1.f, 30.f);
    m_nlc_bar_dy_max = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_barricade_dy_max", 0.f), 0.f);
    m_nlc_bar_unblock_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_barricade_unblock_ms", 0);
    m_nlc_spot_eye = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_spot_eye_height", 0.f), 0.f);
    c.clear = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_barricade_swing_clear", 0.5f), 0.2f, 1.5f);
}

void CBurer::nlc_reinit_pass13()
{
    m_nlc_swing = NlcSwing{};
    m_nlc_bar_post_ok = false;
    nlc_bar_way_reset();
    m_nlc_bar_skip_id = u16(-1);
    m_nlc_bar_skip_until = 0;
    m_nlc_swing_last = 0;
    m_nlc_gravi_hold_min = 0;
    m_nlc_swing_dropped = u16(-1);
    m_nlc_swing_dropped_until = 0;
}

bool CBurer::nlc_swing_let_go(const CObject* obj) const { return obj && obj->ID() == m_nlc_swing_dropped && Device.dwTimeGlobal < m_nlc_swing_dropped_until; }

float CBurer::nlc_bar_half(const Fvector& axis) const
{
    if (m_nlc_bar_corpse) // a ragdoll's box is its bind pose: the live extents instead, along the world's axes
    {
        const float* e = m_nlc_bar_ext;
        return 0.5f * (_abs(axis.x) * (e[1] - e[0]) + _abs(axis.y) * (e[3] - e[2]) + _abs(axis.z) * (e[5] - e[4]));
    }
    Fvector size;
    m_nlc_bar_obj->BoundingBox().getsize(size);
    const Fmatrix& m = m_nlc_bar_obj->XFORM();
    return 0.5f * (_abs(axis.dotproduct(m.i)) * size.x + _abs(axis.dotproduct(m.j)) * size.y + _abs(axis.dotproduct(m.k)) * size.z);
}

void CBurer::nlc_swing_begin()
{
    m_nlc_gravi_hold_min = 0;
    const NlcSwingCfg& c = m_nlc_swing_cfg;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!c.on || !enemy || !m_nlc_bar_obj || m_nlc_bar_obj->getDestroy() || !m_nlc_bar_post_ok || !m_nlc_gravi_aim_locked)
        return;
    const Fvector from = nlc_cast_origin();
    Fvector line = Fvector().sub(m_nlc_gravi_aim, from);
    const float dist = line.magnitude();
    if (dist < EPS_L)
        return;
    line.div(dist);
    if (_abs(line.y) > 0.9f) // straight up or down: it is not in the way
        return;
    Fvector right, up;
    right.crossproduct(Fvector().set(0.f, 1.f, 0.f), line);
    right.normalize_safe();
    up.crossproduct(line, right);

    // where its middle is while it is held in front of him, off the line
    const Fvector at = Fvector().add(m_nlc_bar_post, m_nlc_bar_mid);
    Fvector off = Fvector().sub(at, from);
    off.mad(line, -off.dotproduct(line));
    const float half_r = nlc_bar_half(right), half_u = nlc_bar_half(up);
    const float off_r = off.dotproduct(right), off_u = off.dotproduct(up);
    const float need_r = half_r + c.clear, need_u = half_u + c.clear;
    if (_abs(off_r) >= need_r || _abs(off_u) >= need_u)
        return; // the blast passes it as it is

    // the way out: short is good, the side the enemy moves to keeps the cover between them, not always the same one
    Fvector run = nlc_lead_point(enemy, enemy->Position(), 1.f, 1.f);
    run.sub(enemy->Position());
    struct SWay
    {
        Fvector axis;
        float way;
        LPCSTR name;
        u8 id;
    } ways[3] = {{right, need_r - off_r, "right", 1}, {Fvector().mul(right, -1.f), need_r + off_r, "left", 2}, {up, need_u - off_u, "up", 3}};
    const SWay* best = nullptr;
    float best_score = 0.f;
    string128 blocked = "";
    for (const SWay& w : ways)
    {
        const Fvector& side = w.id == 3 ? right : up;
        const float half = w.id == 3 ? half_u : half_r, side_half = w.id == 3 ? half_r : half_u;
        bool hit = w.way > c.max_way;
        for (const float k : {0.f, 0.7f, -0.7f})
        {
            if (hit)
                break;
            hit = nlc11_static_hit(Fvector().mad(at, side, side_half * k), w.axis, w.way + half);
        }
        if (hit)
        {
            xr_strcat(blocked, w.name);
            xr_strcat(blocked, " ");
            continue;
        }
        float score = w.way + ::Random.randF(0.f, 0.3f) + (w.id == 3 ? 0.25f : 0.f) + (w.id == m_nlc_swing_last ? 0.2f : 0.f);
        if (w.id != 3)
            score -= 0.4f * std::clamp(run.dotproduct(w.axis) / 3.f, -1.f, 1.f);
        if (!best || score < best_score)
        {
            best = &w;
            best_score = score;
        }
    }
    const u32 now = Device.dwTimeGlobal;
    if (!best)
    {
        nlc_log("barricade: no way out of the blast's line (blocked: %s)", blocked);
        m_nlc_swing_dropped = m_nlc_bar_obj->ID();
        m_nlc_swing_dropped_until = now + 1500;
        nlc_barricade_drop("no room to swing aside");
        return;
    }
    NlcSwing& s = m_nlc_swing;
    s = NlcSwing{};
    s.phase = NlcSwing::eOut;
    s.post = m_nlc_bar_post;
    s.dir.sub(m_nlc_gravi_aim, from);
    s.dir.y = 0.f;
    s.dir.normalize_safe();
    s.line = from;
    s.ray = line;
    s.right = right;
    s.up = up;
    s.axis = best->axis;
    s.way = best->way;
    s.need_r = need_r;
    s.need_u = need_u;
    s.name = best->name;
    // the enemy right behind it: not thrown into his face
    s.speed = enemy->Position().distance_to_xz(Position()) < 3.f ? _min(c.speed, 6.f) : c.speed;
    m_nlc_swing_last = best->id;
    m_nlc_gravi_hold_min = c.ms;
    // as late as the charge allows: the opening stays short
    const float hold = std::clamp(_abs(Position().distance_to(enemy->Position()) - m_gravi.min_dist) / _max(m_gravi.min_dist, 0.1f), 0.f, 1.f) * float(m_gravi.time_to_hold);
    s.start = now + (u32(hold) > c.ms ? u32(hold) - c.ms : 0);
    nlc_log("barricade aside: %s, %.2f m%s%s", s.name, s.way, blocked[0] ? ", blocked: " : "", blocked);
}

bool CBurer::nlc_swing_ready()
{
    NlcSwing& s = m_nlc_swing;
    if (s.phase != NlcSwing::eOut || !m_nlc_bar_obj)
        return true;
    const float* e = m_nlc_bar_ext;
    const Fvector mid = Fvector().set((e[0] + e[1]) * 0.5f, (e[2] + e[3]) * 0.5f, (e[4] + e[5]) * 0.5f);
    const Fvector off = Fvector().sub(mid, s.line);
    // clear to either side, above or below, wherever it really is (one that was still on its way to him, too), or behind him
    const float miss = _max(_abs(off.dotproduct(s.right)) - s.need_r, _abs(off.dotproduct(s.up)) - s.need_u);
    if (miss >= -slack || off.dotproduct(s.ray) < 0.f)
        return true;
    if (Device.dwTimeGlobal < s.start + m_nlc_swing_cfg.ms + wait_ms)
        return false;
    nlc_log("barricade: stuck, %.2f m short of leaving the blast's line", -miss);
    m_nlc_swing_dropped = m_nlc_bar_obj->ID();
    m_nlc_swing_dropped_until = Device.dwTimeGlobal + 1500;
    nlc_barricade_drop("in the way of the blast");
    return true;
}

void CBurer::nlc_swing_fired()
{
    if (m_nlc_swing.phase == NlcSwing::eOut)
        m_nlc_swing.release = _max(Device.dwTimeGlobal, u32(1));
}

void CBurer::nlc_swing_cancel()
{
    NlcSwing& s = m_nlc_swing;
    m_nlc_gravi_hold_min = 0;
    if (s.phase != NlcSwing::eOut || s.release)
        return;
    s.phase = NlcSwing::eBack;
    s.since = Device.dwTimeGlobal;
}

// every UpdateCL while it is held: center is where it belongs, mid leads from there to the middle of the thing
void CBurer::nlc_swing_update(CTelekineticObject& tele, Fvector& center, Fvector& dir, const Fvector& mid)
{
    const NlcSwingCfg& c = m_nlc_swing_cfg;
    NlcSwing& s = m_nlc_swing;
    const u32 now = Device.dwTimeGlobal;
    if (s.phase == NlcSwing::eOut && (s.release ? now >= s.release + c.back_ms : now > s.start + 1500))
    {
        s.phase = NlcSwing::eBack;
        s.since = now;
    }
    if (s.phase == NlcSwing::eBack && now >= s.since + back_time)
    {
        nlc_log("barricade back after %u ms", now - s.start);
        s.phase = NlcSwing::eNone;
    }

    tele.m_nlc_max_speed = m_nlc_barricade_speed;
    tele.m_nlc_max_accel = m_nlc_barricade_accel;
    tele.m_nlc_gain = m_nlc_barricade_gain;
    if (s.phase == NlcSwing::eOut)
    {
        // the post stays where it was as the aim was locked, the enemy may run
        dir = s.dir;
        center = s.post;
        if (now >= s.start)
        {
            center.mad(s.axis, s.way);
            tele.m_nlc_max_speed = s.speed;
            tele.m_nlc_max_accel = c.accel;
            tele.m_nlc_gain = c.gain;
        }
        return;
    }
    if (s.phase == NlcSwing::eBack)
    {
        tele.m_nlc_max_speed = _max(s.speed, m_nlc_barricade_speed);
        tele.m_nlc_max_accel = _max(c.accel * 0.6f, m_nlc_barricade_accel);
        tele.m_nlc_gain = _max(c.gain * 0.72f, m_nlc_barricade_gain); // softer: it must not swing past
    }
    m_nlc_bar_post = center;
    m_nlc_bar_mid = mid;
    m_nlc_bar_post_ok = true;
}

void CBurer::nlc_fx_ripple(const CObject* follow, const Fvector& point, float size)
{
    if (!m_nlc_fx.on || !m_nlc_fx.ripple.size() || !follow)
        return;
    nlc_burer_fx::SPlay p;
    p.ripple = true;
    p.particle = m_nlc_fx.ripple.c_str();
    p.follow = follow->ID();
    p.pos.sub(point, follow->Position());
    p.r1 = size;
    p.ms = 550;
    nlc_burer_fx::play(p);
}

//////////////////////////////////////////////////////////////////////////
// Pass 18 (docs/BURER_REDESIGN.md 8.44, 8.45): the thing held as cover and tight places

void CBurer::nlc_bar_way_reset()
{
    m_nlc_bar_way = eBarFront;
    m_nlc_bar_way_until = 0;
    m_nlc_bar_moving = false;
}

// not one from another floor: it hung at the ceiling and never arrived
bool CBurer::nlc_bar_reachable(CPhysicsShellHolder* obj) const
{
    if (m_nlc_bar_dy_max <= 0.f)
        return true;
    Fvector at;
    obj->Center(at);
    const float dy = at.y - (Position().y + 0.8f);
    if (dy > m_nlc_bar_dy_max || dy < -m_nlc_bar_dy_max - 1.f) // one from down the stairs comes up well
        return false;
    const Fvector head = get_head_position(const_cast<CBurer*>(this));
    const auto clear = [](const Fvector& from, const Fvector& to) {
        Fvector dir = Fvector().sub(to, from);
        const float len = dir.magnitude();
        return len < 0.2f || !nlc11_static_hit(from, dir.div(len), len - 0.1f);
    };
    if (clear(head, at))
        return true;
    const Fvector over = Fvector().set(at.x, at.y + 1.f, at.z); // behind something low
    return clear(at, over) && clear(head, over);
}

// every UpdateCL while it is held in front of him, not during a swing: center is where it belongs
bool CBurer::nlc_bar_unblock(Fvector& center, float hang)
{
    if (!m_nlc_bar_unblock_ms)
        return true;
    const u32 now = Device.dwTimeGlobal;
    if (m_nlc_swing.phase != NlcSwing::eNone)
    {
        nlc_bar_way_reset();
        return true;
    }
    constexpr float over_head = 1.45f; // m, its lowest point over his feet
    constexpr float body = 0.35f; // half his width
    const float* e = m_nlc_bar_ext;
    const Fvector mid = Fvector().set((e[0] + e[1]) * 0.5f, (e[2] + e[3]) * 0.5f, (e[4] + e[5]) * 0.5f);
    const Fvector off = Fvector().sub(mid, Position());
    const auto half = [e](const Fvector& axis) { return 0.5f * (_abs(axis.x) * (e[1] - e[0]) + _abs(axis.z) * (e[5] - e[4])); };
    const auto side_of = [](const Fvector& ahead) {
        Fvector right;
        right.crossproduct(Fvector().set(0.f, 1.f, 0.f), ahead);
        return right.normalize_safe();
    };
    const bool moving = !m_nlc_busy && (m_nlc_move_active || !xr_strcmp(m_nlc_state_name, "approach") || !xr_strcmp(m_nlc_state_name, "run_around"));
    if (!moving)
        m_nlc_bar_moving = false;
    else if (!m_nlc_bar_moving)
    {
        m_nlc_bar_moving = true;
        m_nlc_bar_prog_pos = Position();
        m_nlc_bar_prog_time = now + 600; // it may have to turn first
    }
    else if (Position().distance_to_xz(m_nlc_bar_prog_pos) > 0.3f)
    {
        m_nlc_bar_prog_pos = Position();
        m_nlc_bar_prog_time = _max(m_nlc_bar_prog_time, now);
    }
    else if (now >= m_nlc_bar_prog_time + m_nlc_bar_unblock_ms)
    {
        m_nlc_bar_prog_pos = Position();
        m_nlc_bar_prog_time = now;
        Fvector ahead = Direction();
        ahead.y = 0.f;
        ahead.normalize_safe();
        const Fvector right = side_of(ahead);
        const float half_r = half(right), half_y = 0.5f * (e[3] - e[2]);
        const float at_a = off.dotproduct(ahead), at_r = off.dotproduct(right);
        // he runs into it: at its place in front of him there is about a metre between them
        if (at_a > 0.f && at_a - half(ahead) < body + 0.25f && _abs(at_r) < half_r + body && e[2] < Position().y + 1.35f)
        {
            const Fvector top = Fvector().set(0.f, 1.f, 0.f);
            const auto room = [&](const Fvector& axis, float way, const Fvector& side, float side_half) {
                for (const float k : {0.f, 0.7f, -0.7f})
                    if (nlc11_static_hit(Fvector().mad(mid, side, side_half * k), axis, way))
                        return false;
                return true;
            };
            const float need = half_r + body + 0.3f;
            LPCSTR how = nullptr;
            if (m_nlc_bar_way_until && now < m_nlc_bar_way_until + 4000)
                ; // it has just been out of the way, and is in it again
            else if (room(top, _max(Position().y + over_head - e[2], 0.f) + half_y, right, half_r))
            {
                m_nlc_bar_way = eBarOver;
                how = "over its head";
            }
            else
            {
                const float first = at_r >= 0.f ? 1.f : -1.f; // the shorter way
                for (const float s : {first, -first})
                    if (room(Fvector().mul(right, s), need - at_r * s + half_r, top, half_y))
                    {
                        m_nlc_bar_way = eBarAside;
                        m_nlc_bar_way_side = need * s;
                        how = s > 0.f ? "aside, right" : "aside, left";
                        break;
                    }
            }
            nlc_log("barricade in its own way (%s, %.1f m ahead): %s", m_nlc_move_active ? m_nlc_move_kind : m_nlc_state_name, at_a, how ? how : "let go");
            if (!how)
            {
                CPhysicsShellHolder* obj = m_nlc_bar_obj;
                m_nlc_bar_skip_id = obj->ID();
                m_nlc_bar_skip_until = now + 8000;
                nlc_barricade_drop("in its own way");
                if (obj->m_pPhysicsShell && obj->m_pPhysicsShell->isActive()) // on ahead, not down at his feet
                    obj->m_pPhysicsShell->set_LinearVel(Fvector().set(ahead.x * 4.f, 1.f, ahead.z * 4.f));
                return false;
            }
            m_nlc_bar_way_dir = ahead;
            m_nlc_bar_way_until = now + 1500;
            m_nlc_bar_prog_time = now + 400; // the thing needs that long to get there
        }
    }

    if (m_nlc_bar_way != eBarFront && now >= m_nlc_bar_way_until)
    {
        // not down on his own head while he runs under it, but not for ever
        const Fvector right = side_of(m_nlc_bar_way_dir);
        const bool above = m_nlc_bar_way == eBarOver && _abs(off.dotproduct(m_nlc_bar_way_dir)) < half(m_nlc_bar_way_dir) + body + 0.1f &&
            _abs(off.dotproduct(right)) < half(right) + body + 0.1f;
        if (!above || now >= m_nlc_bar_way_until + 2500)
        {
            m_nlc_bar_way = eBarFront;
            m_nlc_bar_way_until = now; // from here on it counts as "just been"
        }
    }
    if (m_nlc_bar_way == eBarOver)
        center.y = Position().y + over_head + hang;
    else if (m_nlc_bar_way == eBarAside)
    {
        const float y = center.y;
        center.mad(Position(), m_nlc_bar_way_dir, 0.6f);
        center.mad(side_of(m_nlc_bar_way_dir), m_nlc_bar_way_side);
        center.y = y;
    }
    return true;
}

// from a place on the ground, with its own height: its head is far lower than a man's
bool CBurer::nlc_spot_sees(const Fvector& feet, const CEntityAlive* enemy, float old_height) const
{
    if (m_nlc_spot_eye <= 0.f)
        return nlc_los_to(feet, enemy, old_height);
    const Fvector from = Fvector().set(feet.x, feet.y + m_nlc_spot_eye, feet.z);
    Fvector dir = Fvector().sub(get_head_position(const_cast<CEntityAlive*>(enemy)), from);
    const float len = dir.magnitude();
    return len < 0.2f || !nlc11_static_hit(from, dir.div(len), len);
}
