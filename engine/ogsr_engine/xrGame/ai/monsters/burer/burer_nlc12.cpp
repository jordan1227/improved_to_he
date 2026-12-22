// NLC burer pass 15 (docs/BURER_REDESIGN.md 8.38): room after a blast, a broken shield is an opening, the torn gun flies to the burer,
// moves are judged by the way there, an enemy on another floor is looked for from a place that sees him.
#include "stdafx.h"
#include "burer.h"
#include "../../../actor.h"
#include "../../../ActorCondition.h"
#include "../../../ai_object_location.h"
#include "../../../ai_space.h"
#include "../../../level.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../restricted_object.h"

namespace
{
constexpr u32 path_budget = 5; // searches per pick for the covers, and again for the peeks
constexpr u32 max_move_ms = 12000;

// a gun a burer tore from the actor's hands: no burer lifts it as a prop while he may still grab it back
u16 s_nlc_torn_gun = u16(-1);
u32 s_nlc_torn_until = 0;
} // namespace

void CBurer::nlc_load_pass15(LPCSTR section)
{
    m_nlc_blast_quiet = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_blast_quiet", false);
    m_nlc_blast_quiet_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_blast_quiet_ms", 0);
    m_nlc_strike_gravi_gap_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_strike_gravi_gap_ms", 0);
    m_nlc_puppet_gravi_gap_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_puppet_gravi_gap_ms", 0);
    m_nlc_break_wrench = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_shield_break_wrench", true);
    m_nlc_break_gravi_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_shield_break_gravi_ms", 0);
    m_nlc_puppet_head_min_dist = READ_IF_EXISTS(pSettings, r_float, section, "nlc_puppet_head_min_dist", 0.f);
    m_nlc_drop_tug = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_drop_tug_speed", 0.f), 0.f);
    m_nlc_path_ratio = READ_IF_EXISTS(pSettings, r_float, section, "nlc_path_ratio", 0.f);
    m_nlc_path_extra = READ_IF_EXISTS(pSettings, r_float, section, "nlc_path_extra", 3.f);
    m_nlc_floor_spot = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_floor_spot", false);
    m_nlc_floor_spot_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_floor_spot_ms", 2000);
    m_nlc_floor_way_max = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_way_max", 80.f), 20.f, 200.f);
    m_nlc_floor_spot_radius = READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_spot_radius", 14.f);
    m_nlc_tele_unseen_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_tele_unseen_ms", 0);
    m_nlc_tele_start_near = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_tele_start_near", 0.f), 0.f);
    m_nlc_tele_start_far = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_tele_start_far", 0.f), 0.f);
    m_nlc_turn_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_turn_ms", 0);
    m_nlc_seek_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_seek_ms", 0);
    m_nlc_anti_aim_smart = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_anti_aim_smart", false);
}

void CBurer::nlc_reinit_pass15()
{
    m_nlc_gun_shot_time = 0;
    m_nlc_gravi_cut = false;
    m_nlc_floor_spot_next = 0;
    nlc_floor_forget();
    nlc_turn_reset();
    m_nlc_quiet_log_next = 0;
    m_nlc_anti_aim_log_next = 0;
    m_nlc_path_budget = path_budget;
}

//////////////////////////////////////////////////////////////////////////
// Room

// a blast is charged, in the air, or has only just landed: his view is left alone
bool CBurer::nlc_blast_quiet() const
{
    if (!m_nlc_blast_quiet)
        return false;
    const u32 now = Device.dwTimeGlobal;
    return m_gravi_object.active || (m_nlc_gravi_aim_locked && now < m_nlc_gravi_locked_at + 2000) ||
        (m_nlc_last_gravi_cast && now < m_nlc_last_gravi_cast + m_nlc_blast_quiet_ms);
}

// the shield broke: no blast for a moment, one being charged is lost
void CBurer::nlc_break_gravi()
{
    if (!m_nlc_break_gravi_ms)
        return;
    const u32 until = Device.dwTimeGlobal + m_nlc_break_gravi_ms;
    m_nlc_gravi_block_until = _max(m_nlc_gravi_block_until, until);
    if (!m_nlc_break_wrench) // he shoots at it right now: the threat meter would be full again in 0.3 s
    {
        m_nlc_wrench_next = _max(m_nlc_wrench_next, until);
        m_nlc_tug_next = _max(m_nlc_tug_next, until);
    }
    m_nlc_gravi_cut = m_nlc_gravi_aim_locked;
    nlc_log("no blast for %u ms%s", m_nlc_break_gravi_ms, m_nlc_gravi_cut ? ", the charge is lost" : "");
}

bool CBurer::nlc_gravi_cut_now()
{
    const bool cut = m_nlc_gravi_cut;
    m_nlc_gravi_cut = false;
    return cut;
}

// the stamina attack is wasted: nothing left to take and no gun can fall. The gaze's own seize is earned and stays
bool CBurer::nlc_anti_aim_pointless()
{
    if (get_force_anti_aim())
        return false;
    LPCSTR why = nullptr;
    if (nlc_blast_quiet())
        why = "a blast is on its way";
    else if (m_nlc_anti_aim_smart && Actor())
    {
        const float power = GodMode() ? nlc_sim_stamina() : Actor()->conditions().GetPower();
        luabind::functor<bool> allowed;
        if (power <= m_nlc_drain_floor_hit + 0.1f && ai().script_engine().functor("bind_monster.burer_disarm_allowed", allowed) && !allowed())
            why = "no stamina left and no gun to take";
    }
    if (!why)
        return false;
    if (Device.dwTimeGlobal >= m_nlc_anti_aim_log_next)
    {
        m_nlc_anti_aim_log_next = Device.dwTimeGlobal + 2000;
        nlc_log("anti-aim saved: %s", why);
    }
    return true;
}

//////////////////////////////////////////////////////////////////////////
// The torn gun

// it flies towards the burer and lands short of him: getting it back is a risk
Fvector CBurer::nlc_drop_velocity(const CActor* actor) const
{
    Fvector dir = Fvector().sub(Position(), actor->Position());
    dir.y = 0.f;
    const float dist = dir.magnitude();
    if (dist < EPS_L)
        return Fvector().set(0.f, 1.f, 0.f);
    dir.div(dist);
    // about half a second in the air
    dir.mul(_min(m_nlc_drop_tug, _max(dist - 2.f, 0.f) * 1.5f));
    dir.y = 2.5f;
    return dir;
}

void CBurer::nlc_torn_gun(const CObject* gun)
{
    s_nlc_torn_gun = gun->ID();
    s_nlc_torn_until = Device.dwTimeGlobal + m_nlc_puppet_seize_delay;
}

bool CBurer::nlc_torn_guard(const CObject* obj) const
{
    return m_nlc_drop_tug > 0.f && obj->ID() == s_nlc_torn_gun && Device.dwTimeGlobal < s_nlc_torn_until && s_nlc_torn_until - Device.dwTimeGlobal <= 60000;
}

//////////////////////////////////////////////////////////////////////////
// The way there

// the same search the movement uses, with the anomalies it avoids closed; metres along it, -1 = no way within max_length
float CBurer::nlc_path_length(u32 dest, float max_length, u32 max_nodes, xr_vector<u32>& path) const
{
    path.clear();
    const CLevelGraph& graph = ai().level_graph();
    const u32 start = ai_location().level_vertex_id();
    if (!graph.valid_vertex_id(start) || !graph.valid_vertex_id(dest))
        return -1.f;
    if (start == dest)
        return 0.f;
    // the search counts cells along x and z (up to 1.42 of the way) and its estimate is twice the rest
    const GraphEngineSpace::CBaseParameters params(max_length * 2.f * 1.42f + 10.f, u32(-1), max_nodes);
    const CRestrictedObject& restrictions = const_cast<CBurer*>(this)->movement().restrictions();
    restrictions.add_border(start, dest);
    const bool found = ai().graph_engine().search(graph, start, dest, &path, params);
    restrictions.remove_border();
    if (!found || path.empty())
        return -1.f;
    float length = 0.f;
    Fvector prev = Position();
    for (u32 i = 4; i < path.size() + 4; i += 4) // every fourth cell: the staircase of the grid evens out
    {
        const Fvector p = graph.vertex_position(path[_min(i, u32(path.size()) - 1)]);
        length += prev.distance_to(p);
        prev = p;
    }
    return length <= max_length ? length : -1.f;
}

// a move to a point close by (cover, peek) may not be a long way round; a far one has to be reachable
bool CBurer::nlc_move_way(const Fvector& pos, u32 node, bool run, LPCSTR kind, u32& time)
{
    time = 8000;
    if (m_nlc_path_ratio <= 0.f)
        return true;
    const bool close_by = !xr_strcmp(kind, "peek") || !xr_strcmp(kind, "cover");
    const float straight = Position().distance_to(pos);
    if (close_by)
    {
        if (!m_nlc_path_budget)
            return false;
        --m_nlc_path_budget;
    }
    const bool floor_spot = !xr_strcmp(kind, "floor spot") || !xr_strcmp(kind, "seek");
    float max_length = close_by ? straight * m_nlc_path_ratio + m_nlc_path_extra : straight * 3.f + 60.f;
    if (floor_spot)
        max_length = _max(max_length, m_nlc_floor_way_max);
    if (close_by && !run)
        max_length = _min(max_length, 9.f); // at a walk it would not get there in time
    const float length = floor_spot && m_nlc_floor_leg > 0.f ? m_nlc_floor_leg :
                                                                nlc_path_length(node, max_length, close_by ? 4000 : (floor_spot ? nlc_floor_way_nodes() : 20000), m_nlc_path);
    if (length < 0.f)
    {
        nlc_log("move %s refused: %.1f m away, %s", kind, straight, close_by ? "a long way round or no way" : "no way there");
        return false;
    }
    time = std::clamp(u32(length / (run ? 3.5f : 1.2f) * 1000.f) + 2000, u32(4000), max_move_ms);
    return true;
}

void CBurer::nlc_path_budget_reset() { m_nlc_path_budget = path_budget; }

//////////////////////////////////////////////////////////////////////////
// An enemy on another floor, out of sight: a place on its own floor that sees him (a floor pull starts from there), else the first
// place on the way to him that does

void CBurer::nlc_floor_seen_update(const CEntityAlive* enemy)
{
    if (!m_nlc_floor_spot || m_nlc_elev || _abs(nlc_actor_floor_y(enemy) - Position().y) < m_nlc_floor_pull_dy_min)
        return;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_floor_stay_until)
        m_nlc_floor_stay_until = now + 8000;
    // "seen" lasts a moment longer than the sight: by then it may be behind the corner already
    if (!EnemyMan.see_enemy_now() && now > m_nlc_expose_seen + 200)
        return;
    const u32 node = ai_location().level_vertex_id();
    if (!ai().level_graph().valid_vertex_id(node))
        return;
    m_nlc_floor_seen_node = node;
    m_nlc_floor_seen_pos = Position();
    m_nlc_floor_seen_enemy = enemy->Position();
}

void CBurer::nlc_floor_spot_ended(const CEntityAlive* enemy)
{
    const u32 now = Device.dwTimeGlobal;
    if (_abs(nlc_actor_floor_y(enemy) - Position().y) < m_nlc_floor_pull_dy_min)
        return; // pass 17: on one floor by now, or a "seek" there
    if (nlc_sees_enemy())
        m_nlc_floor_stay_until = now + 8000;
    else
        m_nlc_floor_route_until = now + 6000;
}

bool CBurer::nlc_floor_spot_pick(const CEntityAlive* enemy)
{
    if (!m_nlc_floor_spot || m_nlc_elev)
        return false;
    const u32 now = Device.dwTimeGlobal;
    const float dy = nlc_actor_floor_y(enemy) - Position().y;
    if (_abs(dy) < m_nlc_floor_pull_dy_min || now < m_nlc_floor_spot_next || nlc_sees_enemy() || now < m_nlc_seen_time + m_nlc_floor_spot_ms)
        return false;
    m_nlc_floor_spot_next = now + 4000;

    const CLevelGraph& graph = ai().level_graph();
    const Fvector enemy_pos = enemy->Position();
    // on a slope the way to him is about the straight line: no other floor, the covers and peeks do
    const u32 enemy_node = enemy->ai_location().level_vertex_id();
    // pass 16: he stands where no way leads (a table, a ledge): every other search goes to the last place near him that had one
    const bool old_way = m_nlc_floor_way_retry && graph.valid_vertex_id(m_nlc_floor_way_node) &&
        graph.vertex_position(m_nlc_floor_way_node).distance_to(enemy_pos) < 12.f && _abs(graph.vertex_position(m_nlc_floor_way_node).y - enemy_pos.y) < 2.f;
    m_nlc_floor_way_retry = false;
    const float way = nlc_path_length(old_way ? m_nlc_floor_way_node : enemy_node, m_nlc_floor_way_max, nlc_floor_way_nodes(), m_nlc_path);
    m_nlc_seek_way = way; // pass 17: nlc_seek_pick takes it from here
    m_nlc_seek_path = m_nlc_path;
    LPCSTR way_why = "found"; // for the log
    if (way < 0.f)
    {
        auto& search = ai().graph_engine().m_algorithm->data_storage();
        way_why = search.get_visited_node_count() >= nlc_floor_way_nodes() ? "too many cells" : (search.is_opened_empty() ? "no connection" : "too long");
    }
    if (!old_way)
    {
        if (way >= 0.f)
            m_nlc_floor_way_node = enemy_node;
        else
            m_nlc_floor_way_retry = true;
    }
    m_nlc_floor_fail_time = now; // unless a move is ordered below: nlc_seek_pick may go now
    if (const float straight = Position().distance_to(old_way ? graph.vertex_position(m_nlc_floor_way_node) : enemy_pos); way >= 0.f && way < straight * 1.4f + 2.f)
    {
        nlc_log("floor spot: he is %+.1f m up, but the way to him (%.0f m) is about the straight line (%.0f m): no other floor", dy, way, straight);
        return false;
    }
    const xr_vector<u32> path = m_nlc_path; // nlc_set_move searches into the same one
    struct Cand
    {
        Fvector pos;
        u32 node;
        float score;
    };
    xr_vector<Cand> cands;
    const float start = ::Random.randF(0.f, PI_MUL_2);
    for (float radius : {3.f, 6.f, 10.f, 14.f, 18.f, 22.f})
    {
        if (radius > m_nlc_floor_spot_radius)
            break;
        for (int i = 0; i < 10; ++i)
        {
            const float angle = start + float(i) * (PI_MUL_2 / 10.f);
            Fvector c = Fvector().set(enemy_pos.x + _cos(angle) * radius, Position().y, enemy_pos.z + _sin(angle) * radius);
            const u32 node = graph.vertex_id(c);
            if (!graph.valid_vertex_id(node))
                continue;
            c = graph.vertex_position(node);
            const float d = c.distance_to(Position());
            if (_abs(c.y - Position().y) > 1.2f || d < 3.f || c.distance_to(enemy_pos) > m_nlc_engage_max - 1.f || !movement().restrictions().accessible(c))
                continue;
            // too steep for a pull right below him, too far for one from the outer rings: those only if nothing nearer sees him
            const float across = c.distance_to_xz(enemy_pos);
            cands.push_back({c, node, d + (across < 2.f ? 4.f : 0.f) + (across > m_nlc_floor_pull_range - 1.f ? 15.f : 0.f)});
        }
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.score < b.score; });
    u32 rays = 0, ways = 0;
    for (const Cand& cand : cands)
    {
        if (rays >= (m_nlc_floor_spot_radius > 14.f ? 30u : 20u) || ways >= 3)
            break;
        ++rays;
        if (!nlc_spot_sees(cand.pos, enemy, 1.5f))
            continue;
        ++ways;
        if (nlc_set_move(cand.pos, cand.node, true, "floor spot"))
        {
            nlc_log("floor spot: he is %+.1f m up, a place on this floor sees him (%u of %u tried)", dy, rays, u32(cands.size()));
            return true;
        }
    }

    // pass 16: back to where it last saw him from, if he is still about there; there and still nothing = it is no use any more
    if (graph.valid_vertex_id(m_nlc_floor_seen_node))
    {
        const u32 node = m_nlc_floor_seen_node;
        const Fvector seen_pos = m_nlc_floor_seen_pos;
        m_nlc_floor_seen_node = u32(-1); // one try; seeing him sets it again
        if (seen_pos.distance_to(Position()) >= 3.f && m_nlc_floor_seen_enemy.distance_to(enemy_pos) < 10.f && movement().restrictions().accessible(seen_pos) &&
            nlc_set_move(seen_pos, node, true, "floor spot"))
        {
            nlc_log("floor spot: he is %+.1f m up, back to where it last saw him from (%u places tried)", dy, rays);
            return true;
        }
    }

    // by the stairs: the first place on the way that sees him, not one right beside him
    if (way > 0.f)
    {
        const u32 step = _max(u32(3), u32(path.size()) / 24);
        Fvector prev = Position();
        float leg = 0.f;
        for (u32 i = step; i < path.size(); i += step)
        {
            const Fvector p = graph.vertex_position(path[i]);
            leg += prev.distance_to(p);
            prev = p;
            if (p.distance_to(enemy_pos) < 5.f)
                break;
            if (p.distance_to(Position()) < 3.f || !nlc_spot_sees(p, enemy, 1.5f))
                continue;
            m_nlc_floor_leg = leg; // known: no second search
            const bool going = nlc_set_move(p, path[i], true, "floor spot");
            m_nlc_floor_leg = 0.f;
            if (!going)
                break;
            nlc_log("floor spot: he is %+.1f m up, the first place on the way to him (%.0f m) that sees him", dy, way);
            return true;
        }
    }
    nlc_log("floor spot: he is %+.1f m up, no place sees him (%u of %u tried, the way to %s %.0f m: %s)", dy, rays, u32(cands.size()), old_way ? "where he was" : "him", way, way_why);
    return false;
}

//////////////////////////////////////////////////////////////////////////
// Pass 17 (docs/BURER_REDESIGN.md 8.42, 8.43): an enemy it has lost

void CBurer::nlc_turn_reset()
{
    m_nlc_lost_since = 0;
    m_nlc_turn_until = m_nlc_turn_check_next = 0;
    m_nlc_turn_hold = false;
    m_nlc_move_cut = false;
    m_nlc_seek_next = 0;
    m_nlc_floor_fail_time = 0;
}

float CBurer::nlc_off_enemy(const CEntityAlive* enemy) const
{
    Fvector to = Fvector().sub(enemy->Position(), Position()), dir = Direction();
    to.y = dir.y = 0.f;
    if (to.magnitude() < 0.5f || dir.magnitude() < EPS_L)
        return 0.f;
    return angle_between_vectors(to, dir);
}

void CBurer::nlc_turn_start(LPCSTR why, float off)
{
    m_nlc_turn_until = Device.dwTimeGlobal + m_nlc_turn_ms;
    m_nlc_turn_check_next = m_nlc_turn_until + 2500; // it has just looked: a new move does not shorten this
    if (m_nlc_hold_until < m_nlc_turn_until)
    {
        m_nlc_hold_until = m_nlc_turn_until;
        m_nlc_turn_hold = true;
    }
    if (m_nlc_move_active)
        m_nlc_move_cut = true;
    nlc_log("turns to him: %s, %.0f deg off, unseen for %.1f s", why, rad2deg(off), m_nlc_lost_since ? float(Device.dwTimeGlobal - m_nlc_lost_since) * 0.001f : 0.f);
}

// every frame: he is out of sight, but only because it looks the other way
void CBurer::nlc_turn_update(const CEntityAlive* enemy)
{
    if (!enemy || !enemy->g_Alive() || !g_Alive() || nlc_sees_enemy())
    {
        // the turn at the end of a leg on another floor found him: it stays, as it does when it arrives with him in sight
        if (enemy && enemy->g_Alive() && g_Alive() && m_nlc_turn_until && Device.dwTimeGlobal < m_nlc_turn_until + 500 &&
            (!xr_strcmp(m_nlc_move_kind, "floor spot") || !xr_strcmp(m_nlc_move_kind, "seek")))
            nlc_floor_spot_ended(enemy);
        m_nlc_lost_since = 0;
        if (m_nlc_turn_hold)
            m_nlc_hold_until = 0;
        m_nlc_turn_hold = false;
        m_nlc_turn_until = 0;
        return;
    }
    const u32 now = Device.dwTimeGlobal;
    if (!m_nlc_lost_since)
        m_nlc_lost_since = now;
    if (now >= m_nlc_turn_until)
        m_nlc_turn_hold = false;
    if (!m_nlc_turn_ms || m_nlc_elev || m_nlc_busy || now < m_nlc_lost_since + 1000 || now < m_nlc_turn_check_next)
        return;
    m_nlc_turn_check_next = now + 500;
    // on the run to a cover it wants to be out of sight
    if (m_nlc_move_active && xr_strcmp(m_nlc_move_kind, "floor spot") && xr_strcmp(m_nlc_move_kind, "seek") && xr_strcmp(m_nlc_move_kind, "peek") && xr_strcmp(m_nlc_move_kind, "search"))
        return;
    const float off = nlc_off_enemy(enemy);
    if (off < deg2rad(70.f) || Position().distance_to(enemy->Position()) > m_nlc_engage_max + 5.f)
        return;
    if (nlc_ray_vis(get_head_position(this), get_head_position(const_cast<CEntityAlive*>(enemy)), enemy, nullptr) >= m_nlc_expose_vis_min)
        nlc_turn_start("the line to him is clear", off);
}

// nothing sees him from here: along the way to him, to the first place that does, else as near as it goes without running from him
// again (the runaway distance); it stops when it sees him
bool CBurer::nlc_seek_pick(const CEntityAlive* enemy)
{
    const u32 now = Device.dwTimeGlobal;
    if (!m_nlc_seek_ms || m_nlc_elev || !m_nlc_lost_since || now < m_nlc_lost_since + m_nlc_seek_ms || now < m_nlc_seek_next)
        return false;
    // on another floor the search for a place that sees him comes first
    if (m_nlc_floor_spot && _abs(nlc_actor_floor_y(enemy) - Position().y) >= m_nlc_floor_pull_dy_min && m_nlc_floor_fail_time != now)
        return false;
    m_nlc_seek_next = now + 4000;

    const CLevelGraph& graph = ai().level_graph();
    const Fvector enemy_pos = enemy->Position();
    float way;
    if (m_nlc_floor_fail_time == now) // the floor search has just looked for it
    {
        way = m_nlc_seek_way;
        m_nlc_path = m_nlc_seek_path;
    }
    else
        way = nlc_path_length(enemy->ai_location().level_vertex_id(), m_nlc_floor_way_max, nlc_floor_way_nodes(), m_nlc_path);
    // he stands where no way leads (a table, a ledge): the last place near him that had one
    if (way < 0.f && graph.valid_vertex_id(m_nlc_floor_way_node) && graph.vertex_position(m_nlc_floor_way_node).distance_to(enemy_pos) < 12.f &&
        _abs(graph.vertex_position(m_nlc_floor_way_node).y - enemy_pos.y) < 2.f)
        way = nlc_path_length(m_nlc_floor_way_node, m_nlc_floor_way_max, nlc_floor_way_nodes(), m_nlc_path);
    if (way < 0.f)
    {
        nlc_log("seek: no way to him, %.1f m away", Position().distance_to(enemy_pos));
        return false;
    }
    const xr_vector<u32> path = m_nlc_path; // nlc_set_move searches into the same one
    const u32 step = _max(u32(2), u32(path.size()) / 24);
    Fvector prev = Position(), best{};
    float leg = 0.f, best_leg = 0.f;
    u32 best_node = u32(-1);
    bool sees = false;
    for (u32 i = step; i < path.size(); i += step)
    {
        const Fvector p = graph.vertex_position(path[i]);
        leg += prev.distance_to(p);
        prev = p;
        if (p.distance_to(enemy_pos) < 3.f)
            break;
        if (p.distance_to_xz(Position()) < 2.5f || !movement().restrictions().accessible(p))
            continue;
        sees = nlc_spot_sees(p, enemy, 1.5f);
        if (!sees && p.distance_to(enemy_pos) < m_runaway_distance + 1.5f)
            continue;
        best = p;
        best_leg = leg;
        best_node = path[i];
        if (sees)
            break;
    }
    if (best_node == u32(-1))
    {
        nlc_log("seek: no place on the way to him (%.1f m)", way);
        return false;
    }
    m_nlc_floor_leg = best_leg; // known: no second search
    const bool going = nlc_set_move(best, best_node, best_leg > 12.f, "seek");
    m_nlc_floor_leg = 0.f;
    if (going)
        nlc_log("seek: unseen for %.1f s, %.0f m along the way to him (%.0f m), %s", float(now - m_nlc_lost_since) * 0.001f, best_leg, way, sees ? "a place that sees him" : "no place sees him");
    return going;
}
