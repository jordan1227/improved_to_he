#pragma once

#include "chimera_attack_state.h"
#include "../states/monster_state_attack_siege.h" // NLC 16.6

/*
#ifdef DEBUG
#include "../../../debug_renderer.h"
#define	DEBUG_STATE
#endif
*/

float const num_scan_points = 10;
float const scan_angle = deg2rad(360.f) / num_scan_points;

template <class Object>
ChimeraAttackState<Object>::ChimeraAttackState(Object* obj) : inherited(obj)
{
    // NLC 16.6: the siege of an enemy out of reach (the constructor registers the species for the siege)
    this->add_state(eStateAttack_Siege, xr_new<CStateMonsterAttackSiege<Object>>(obj));
}

template <class Object>
float ChimeraAttackState<Object>::calculate_min_run_distance() const
{
    float const cos_half_scan_angle = _cos(scan_angle);
    float const sin_half_scan_angle = _sin(scan_angle);

    float const attack_radius = object->get_attack_params().attack_radius;

    float const h = attack_radius * sin_half_scan_angle;
    float const min_run_part1 = attack_radius * cos_half_scan_angle;

    float const jump_max_radius = object->com_man().get_jump_control()->get_max_distance();

    VERIFY(h < jump_max_radius);
    float const min_run_part2 = _sqrt(jump_max_radius * jump_max_radius - h * h);

    return min_run_part1 + min_run_part2;
}

template <class Object>
void ChimeraAttackState<Object>::initialize()
{
    inherited::initialize();
    object->MeleeChecker.init_attack();
    m_target_vertex = (u32)(-1);
    m_allow_jump = false;
    m_last_jump_time = current_time();
    m_attack_jump = false;
    m_min_run_distance = calculate_min_run_distance();
    m_capturer = object->com_man().get_jump_control();
    m_stealth_end_tick = 0;
    m_run_side = run_side_undefined;
    m_state = state_undefined;
    m_state_end_tick = 0;
    m_nlc_step_until = 0;
    m_num_attack_jumps = 0;
    m_num_prepare_jumps = 0;
    m_max_attack_jumps = object->nlc_roll_jumps(true); // NLC
    m_max_prepare_jumps = object->nlc_roll_jumps(false);

    R_ASSERT(m_capturer);
}

template <class Object>
void ChimeraAttackState<Object>::finalize()
{
    nlc_release_controls();
    if (m_nlc_siege)
    {
        m_nlc_siege = false;
        this->get_state(eStateAttack_Siege)->finalize();
    }
}

template <class Object>
void ChimeraAttackState<Object>::nlc_release_controls()
{
    if (m_state == state_rotate || m_state == state_prepare_jump)
    {
        if (object->control().get_capturer(ControlCom::eControlPath) == m_capturer)
        {
            object->control().release(m_capturer, ControlCom::eControlPath);
        }
        if (object->control().get_capturer(ControlCom::eControlMovement) == m_capturer)
        {
            object->control().release(m_capturer, ControlCom::eControlMovement);
        }
        if (object->anim().has_override_animation())
        {
            object->anim().clear_override_animation();
        }
    }
}

template <class Object>
void ChimeraAttackState<Object>::critical_finalize()
{
    nlc_release_controls();
    if (m_nlc_siege)
    {
        m_nlc_siege = false;
        this->get_state(eStateAttack_Siege)->critical_finalize();
    }
}

template <class Object>
bool ChimeraAttackState<Object>::check_control_start_conditions(ControlCom::EControlType type)
{
    if (type == ControlCom::eControlJump)
    {
        // NLC: the positioning planner's legs (approach chains, ring jukes, running leaps) pass too
        return m_allow_jump || object->nlc_pos_jump_call() || object->nlc_siege_jump_call(); // NLC 16.6: the siege jump-up
    }

    return true;
}

bool is_valid_point_to_move(Fvector const& point, u32* out_vertex);

// NLC: the zone kept around an anomaly is wider than the anomaly, so an enemy beside one was never leapt at: only prepare leaps
// all round him. An attack leap tests the anomalies themselves; a restrictor of a script still counts
template <class Object>
bool ChimeraAttackState<Object>::nlc_leap_past_restriction(Fvector const& target)
{
    if (object->m_nlc_leap_edge <= 0.f || !ai().level_graph().valid_vertex_position(target) || object->movement().restrictions().accessible(target))
        return false;
    return object->anomaly_detector().nlc_segment_clear(object->Position(), target, true) && object->anomaly_detector().nlc_closed_by_anomalies_only(target);
}

// a zone reaches for the whole body, and an anomaly nearer than 1 m stays "lifted" (CAnomalyDetector::update_schedule)
template <class Object>
bool ChimeraAttackState<Object>::nlc_landing_clear(Fvector const& point) const
{
    return object->anomaly_detector().nlc_segment_clear(point, point, true, 1.2f);
}

template <class Object>
bool ChimeraAttackState<Object>::nlc_edge_point(Fvector& out)
{
    float const max_off = object->m_nlc_leap_edge;
    if (max_off <= 0.f)
        return false;
    Fvector const self_pos = object->Position();
    Fvector const enemy_pos = object->EnemyMan.get_enemy()->Position();
    float const dist = self_pos.distance_to_xz(enemy_pos);
    if (dist < 2.5f)
        return false;
    if (object->anomaly_detector().nlc_segment_clear(self_pos, enemy_pos, true) && nlc_landing_clear(enemy_pos)) // refused for another reason
        return false;
    const CLevelGraph& graph = ai().level_graph();
    for (float off = 0.5f; off <= max_off && dist - off >= 2.f; off += 0.5f)
    {
        Fvector point;
        point.lerp(enemy_pos, self_pos, off / dist);
        if (!graph.valid_vertex_position(point))
            continue;
        u32 const vertex = graph.vertex_id(point);
        if (!graph.valid_vertex_id(vertex))
            continue;
        point.y = graph.vertex_plane_y(vertex, point.x, point.z);
        if (!nlc_landing_clear(point) || !object->anomaly_detector().nlc_segment_clear(self_pos, point, true))
            continue;
        if (check_if_jump_possible(point, true))
        {
            out = point;
            return true;
        }
    }
    return false;
}

template <class Object>
void ChimeraAttackState<Object>::nlc_leap_refused(LPCSTR when)
{
    if (!object->nlc_pos_log() || Device.dwTimeGlobal < object->m_nlc_leap_log_next)
        return;
    object->m_nlc_leap_log_next = Device.dwTimeGlobal + 1000;
    CEntityAlive const* const enemy = object->EnemyMan.get_enemy();
    Msg("~ [posjump] [%s]: attack leap refused (%s): %s; enemy %.1f m away, %.1f m up, %s", object->cName().c_str(), when, m_nlc_refuse ? m_nlc_refuse : "?",
        object->Position().distance_to_xz(enemy->Position()), enemy->Position().y - object->Position().y,
        !object->anomaly_detector().nlc_segment_clear(object->Position(), enemy->Position(), true) ?
            "an anomaly in the way" :
            (object->movement().restrictions().accessible(enemy->Position()) ? "no anomaly near him" : "he stands at a closed point"));
}

template <class Object>
bool ChimeraAttackState<Object>::check_if_jump_possible(Fvector const& target, bool attack)
{
    CControlJump* const jc = object->com_man().get_jump_control();
    // no leap lands in an anomaly it knows, also while its restriction is lifted (the leap after one that ended at its edge)
    if (object->m_nlc_leap_edge > 0.f && !nlc_landing_clear(target))
    {
        m_nlc_refuse = "lands in an anomaly";
        return false;
    }
    // beside an anomaly its restriction is lifted: no leap right through it
    if (nlc_in_ring() && !object->anomaly_detector().nlc_segment_clear(object->Position(), target, true))
    {
        m_nlc_refuse = "through the anomaly it stands beside";
        return false;
    }
    jc->nlc_refuse_reset();
    jc->nlc_permit_closed(attack && nlc_leap_past_restriction(target));
    m_allow_jump = true;
    bool const possible = object->com_man().check_if_jump_possible(target, true);
    m_allow_jump = false;
    jc->nlc_permit_closed(false);
    m_nlc_refuse = jc->nlc_refuse_reason() ? jc->nlc_refuse_reason() : "busy";
    if (!possible)
        return false;

    m_nlc_refuse = "off the AI map";
    if (!ai().level_graph().valid_vertex_position(target))
        return false;

    m_nlc_refuse = "geometry";
    if (jc->jump_intersect_geometry(target, (CObject*)object->EnemyMan.get_enemy()))
        return false;

    m_nlc_refuse = nullptr;
    return true;
}

template <class Object>
bool ChimeraAttackState<Object>::jump(Fvector const& target, bool attack_jump)
{
    // получить вектор направления и его мир угол
    float dir_yaw = (target - object->Position()).getH();
    dir_yaw = angle_normalize(-dir_yaw);
    float yaw_current, yaw_target;
    object->control().direction().get_heading(yaw_current, yaw_target);
    if (angle_difference(yaw_current, dir_yaw) > 1.f)
        return false;

    m_allow_jump = true;
    // 27.4: a prepare leap lands at its own speed (nlc_pos_prepare_land_speed); cleared again below if it did not start
    CControlJump* const nlc_jc = object->com_man().get_jump_control();
    if (nlc_jc && !attack_jump && !fsimilar(object->nlc_prepare_land_speed(), 1.f))
        nlc_jc->nlc_set_next_ground_speed(object->nlc_prepare_land_speed());
    object->m_nlc_jump_tag = attack_jump ? "chimera attack" : "chimera prepare (crouched)"; // 30.2: the log tells them apart
    object->m_nlc_jump_tag_at = Device.dwTimeGlobal;
    // a leap past the restriction of an anomaly: the landing stays out of the anomalies, no steering towards an enemy who stands in one
    bool const past = attack_jump && nlc_leap_past_restriction(target);
    bool const he_is_clear = object->m_nlc_leap_edge <= 0.f || nlc_landing_clear(object->EnemyMan.get_enemy()->Position());
    if (nlc_jc)
    {
        nlc_jc->nlc_refuse_reset();
        nlc_jc->nlc_permit_closed(past);
        nlc_jc->nlc_set_next_clear_runout(object->m_nlc_leap_edge > 0.f);
    }
    bool const jumped = object->com_man().jump_if_possible(target, (CEntityAlive*)object->EnemyMan.get_enemy(),
                                                           attack_jump && he_is_clear, // use_direction_to_target
                                                           true, // use velocity bounce
                                                           true);

    m_allow_jump = false;
    if (!jumped)
        object->m_nlc_jump_tag = nullptr;
    if (nlc_jc)
    {
        nlc_jc->nlc_set_next_ground_speed(0.f);
        nlc_jc->nlc_permit_closed(false);
        nlc_jc->nlc_set_next_clear_runout(false);
        if (!jumped && attack_jump)
        {
            m_nlc_refuse = nlc_jc->nlc_refuse_reason() ? nlc_jc->nlc_refuse_reason() : "busy";
            nlc_leap_refused("at the launch");
        }
    }
    if (jumped && past)
    {
        object->nlc_leap_commit();
        if (object->nlc_pos_log())
            Msg("~ [posjump] [%s]: attack leap beside an anomaly: lands %.1f m from the enemy%s", object->cName().c_str(),
                target.distance_to_xz(object->EnemyMan.get_enemy()->Position()), he_is_clear ? "" : ", he stands in it or at its very edge");
    }
    return jumped;
}

template <class Object>
float ChimeraAttackState<Object>::get_attack_radius() const
{
    return object->get_attack_params().attack_radius;
}

template <class Object>
bool ChimeraAttackState<Object>::nlc_point_open(Fvector const& point) const
{
    if (!ai().level_graph().valid_vertex_position(point) || !object->movement().restrictions().accessible(point))
        return false;
    u32 const vertex = ai().level_graph().vertex_id(point);
    return ai().level_graph().valid_vertex_id(vertex) && object->movement().restrictions().accessible(vertex);
}

template <class Object>
bool ChimeraAttackState<Object>::nlc_in_ring() const
{
    Fvector const self_pos = object->Position();
    return object->m_nlc_leap_edge > 0.f && ai().level_graph().valid_vertex_position(self_pos) &&
        (!object->movement().restrictions().accessible(self_pos) || !object->anomaly_detector().nlc_segment_clear(self_pos, self_pos, true, 1.3f)); // the test is 0.5 m above the feet
}

template <class Object>
bool ChimeraAttackState<Object>::nlc_run_point_ok(Fvector const& point, bool in_ring) const
{
    if (object->m_nlc_leap_edge <= 0.f)
        return !!ai().level_graph().valid_vertex_position(point); // stock
    return nlc_point_open(point) && (!in_ring || object->anomaly_detector().nlc_segment_clear(object->Position(), point, true));
}

// within 1 m of an anomaly that lies on the way to m_target: a clear point beside it, the one nearest to the target
template <class Object>
bool ChimeraAttackState<Object>::nlc_step_out(Fvector& out)
{
    Fvector const self_pos = object->Position();
    CAnomalyDetector const& anomalies = object->anomaly_detector();
    if (!nlc_in_ring() || !object->movement().restrictions().accessible(self_pos) || anomalies.nlc_segment_clear(self_pos, m_target, true))
    {
        m_nlc_step_until = 0;
        return false;
    }
    // the point picked before is kept, or it would dither between two
    if (Device.dwTimeGlobal < m_nlc_step_until && m_nlc_step.distance_to_xz(self_pos) > 0.7f && nlc_point_open(m_nlc_step))
    {
        out = m_nlc_step;
        return true;
    }
    float best = flt_max;
    for (float radius : {2.5f, 4.f})
    {
        for (int i = 0; i < 8; ++i)
        {
            float const angle = float(i) * PI_DIV_4;
            Fvector const point = Fvector().set(self_pos.x + _cos(angle) * radius, self_pos.y, self_pos.z + _sin(angle) * radius);
            float const dist = point.distance_to_xz(m_target);
            if (dist >= best || !nlc_point_open(point) || !nlc_landing_clear(point) || !anomalies.nlc_segment_clear(self_pos, point, true))
                continue;
            best = dist;
            out = point;
        }
        if (best < flt_max)
        {
            m_nlc_step = out;
            m_nlc_step_until = Device.dwTimeGlobal + 1500;
            return true;
        }
    }
    return false;
}

template <class Object>
bool ChimeraAttackState<Object>::select_target_for_move()
{
    bool const in_ring = nlc_in_ring();
    CEntityAlive const* const enemy = object->EnemyMan.get_enemy();
    Fvector const enemy_pos = enemy->Position();
    Fvector const self_pos = object->Position();

    Fvector const self2enemy = enemy_pos - self_pos;

    float const attack_radius = get_attack_radius();

    Fvector const enemy_dir = normalize(enemy->Direction());
    Fvector const behind_point = enemy_pos - (enemy_dir * attack_radius);

    float const dist2attack_pos = magnitude(behind_point - self_pos);

    if (dist2attack_pos < 5.f && (object->m_nlc_leap_edge <= 0.f || nlc_run_point_ok(behind_point, in_ring))) // NLC: not a point an anomaly closes
    {
        m_target = behind_point;
        return true;
    }
    else
    {
        Fvector const self2behind = behind_point - self_pos;

        if (m_run_side == run_side_undefined || current_time() > m_run_side_select_tick)
        {
            bool left_side = self2enemy.x * self2behind.z - self2enemy.z * self2behind.x > 0.f;
            if (!(rand() % 2))
            {
                left_side ^= true;
            }

            m_run_side = left_side ? run_side_left : run_side_right;
            m_run_side_select_tick = current_time() + 4000;
        }

        Fvector const enemy2self = -attack_radius * normalize(self2enemy);

        float const move_scan_points = 8;
        float const move_scan_angle = deg2rad(360.f) / move_scan_points;

        u32 index = 0;
        for (; index < move_scan_points; ++index)
        {
            float const angle = move_scan_angle * (index + 1) * (m_run_side == run_side_left ? -1.f : +1.f);

            Fvector const scan_point = enemy_pos + rotate_point(enemy2self, angle);

            if (nlc_run_point_ok(scan_point, in_ring)) // NLC: was valid_vertex_position only
            {
                m_target = scan_point;
                break;
            }
        }

        return index < move_scan_points; // NLC: was num_scan_points (10 of 8): never false, the last target stayed
    }
}

template <class Object>
Fvector ChimeraAttackState<Object>::correct_jump_pos(Fvector const& pos)
{
    //	return										pos;
    Fvector const self_pos = object->Position();
    Fvector const self2pos_norm = normalize(pos - self_pos);

    return pos + self2pos_norm * 1.f;
}

template <class Object>
bool ChimeraAttackState<Object>::select_target_for_attack_jump()
{
    CEntityAlive const* const enemy = object->EnemyMan.get_enemy();
    Fvector const enemy_pos = enemy->Position();

    Fvector const& corrected_enemy_pos = correct_jump_pos(enemy_pos);
    if (check_if_jump_possible(corrected_enemy_pos, true))
    {
        m_target = corrected_enemy_pos;
        m_attack_jump = true;
        return true;
    }

    if (check_if_jump_possible(enemy_pos, true))
    {
        m_target = enemy_pos;
        m_attack_jump = true;
        return true;
    }

    LPCSTR const why = m_nlc_refuse;
    if (Device.dwTimeGlobal >= object->m_nlc_edge_next)
    {
        if (Fvector edge; nlc_edge_point(edge))
        {
            m_target = edge;
            m_attack_jump = true;
            return true;
        }
        object->m_nlc_edge_next = Device.dwTimeGlobal + 250;
    }

    m_nlc_refuse = why;
    nlc_leap_refused("pick");
    return false;
}

template <class Object>
bool ChimeraAttackState<Object>::select_target_for_jump(enum_action const action)
{
    CEntityAlive const* const enemy = object->EnemyMan.get_enemy();
    Fvector const enemy_pos = enemy->Position();

    if (action == action_attack)
    {
        if (select_target_for_attack_jump())
            return true;
    }

    Fvector const self_pos = object->Position();
    Fvector const self2enemy = enemy_pos - self_pos;

    m_attack_jump = false;

    // NLC 3.3a: a scored flank point (behind him when there is room, else away from his crosshair); the stock scan
    // below stays the fallback
    if (object->nlc_flank_on())
    {
        Fvector flank;
        float factor;
        if (object->nlc_flank_pick(false, flank, factor))
        {
            // the rotate step re-checks with can_jump (3D distance, accessible); a point it would refuse is dropped here
            // so the turn does not stutter on it (review 2)
            const bool usable = check_if_jump_possible(flank);
            object->nlc_flank_done(false, usable);
            if (usable)
            {
                m_target = flank;
                return true;
            }
        }
    }

    VERIFY(magnitude(self2enemy) < m_min_run_distance);
    VERIFY(get_attack_radius() >= 4);
    float const attack_radius = 3 + float(rand() % (u32)(get_attack_radius() - 3));

    Fvector const enemy_dir = normalize(enemy->Direction());
    Fvector const behind_point = enemy_pos - (enemy_dir * attack_radius);

    if (check_if_jump_possible(behind_point))
    {
        m_target = behind_point;
        return true;
    }

    bool left_side_first = true;
    for (u32 index = 0; index < num_scan_points; ++index)
    {
        if (!(index % 2))
        {
            left_side_first = !(rand() % 2);
        }

        bool const left_side = (!(index % 2)) ^ left_side_first;
        float const angle = scan_angle * ((index / 2) + 1) * (left_side ? -1.f : +1.f);

        Fvector const scan_point = enemy_pos + rotate_point(behind_point - enemy_pos, angle);

        if (magnitude(self_pos - scan_point) >= 7.f && check_if_jump_possible(scan_point))
        {
            m_target = scan_point;
            return true;
        }

        ++index;
    }

    return select_target_for_attack_jump();
}

template <class Object>
void ChimeraAttackState<Object>::set_turn_animation()
{
    bool const rotate_right = object->control().direction().is_from_right(m_target);
    object->anim().set_override_animation(rotate_right ? eAnimFastStandTurnRight : eAnimFastStandTurnLeft, 0);
}

template <class Object>
void ChimeraAttackState<Object>::execute()
{
    /*
    #ifdef DEBUG_STATE
        DBG().get_text_tree().clear					();
        debug::text_tree& text_tree				=	DBG().get_text_tree().find_or_add("ActorView");
    #endif // DEBUG_STATE
    */

    CEntityAlive* enemy = const_cast<CEntityAlive*>(object->EnemyMan.get_enemy());
    Fvector const enemy_pos = enemy->Position();
    Fvector const self_pos = object->Position();
    Fvector const self2enemy = enemy_pos - self_pos;
    float const self2enemy_mag = magnitude(self2enemy);
    Fvector const self2enemy_norm = normalize(self2enemy);

    // NLC 16.6: an enemy out of reach (elevated, no path): the siege runs instead (cover, ambush, jump-up spots)
    // (a jump in flight lands first: the siege builds paths and the jump owns the movement)
    if (object->nlc_siege_wanted() && (m_nlc_siege || !object->com_man().is_jumping()))
    {
        if (!m_nlc_siege)
        {
            nlc_release_controls();
            m_state = state_undefined;
            m_nlc_siege = true;
            this->get_state(eStateAttack_Siege)->initialize();
        }
        m_nlc_siege_off_since = 0;
        this->get_state(eStateAttack_Siege)->execute();
        return;
    }
    // 17.3: the want flag fell without an end reason: a flicker; the siege runs on up to 1.5 s (episodes of 0.6-1.4 s
    // restarted the role and the pick every time)
    if (m_nlc_siege && !object->nlc_siege_end_reason() && object->nlc_siege_active())
    {
        if (!m_nlc_siege_off_since)
            m_nlc_siege_off_since = Device.dwTimeGlobal;
        if (Device.dwTimeGlobal < m_nlc_siege_off_since + 1500)
        {
            this->get_state(eStateAttack_Siege)->execute();
            return;
        }
        if (object->nlc_pos_log())
            Msg("~ [siege] [%s]: the want flag stayed off 1.5 s without an end reason: siege ends", object->cName().c_str());
    }
    if (m_nlc_siege)
    {
        m_nlc_siege = false;
        m_nlc_siege_off_since = 0;
        this->get_state(eStateAttack_Siege)->finalize();
        initialize(); // a fresh attack cycle
    }

    u32 const max_attack_jumps = m_max_attack_jumps; // NLC: rolled per cycle
    u32 const max_prepare_jumps = m_max_prepare_jumps;

    // NLC: the positioning planner stays off while this state turns, crouches or jumps
    if (m_state != state_undefined)
        object->nlc_pos_hold(300);

    Fvector const enemy_dir = normalize(enemy->Direction());
    float behind_angle_cos = dotproduct(self2enemy_norm, enemy_dir);
    clamp(behind_angle_cos, -1.f, +1.f);
    bool const behind_enemy = acosf(behind_angle_cos) < deg2rad(30.f);
    bool const can_attack_from_behind = behind_enemy && self2enemy_mag >= 6;

    // NLC 28.5: a frenzy (after the roar) skips the prepare phase (>=: the count may pass the max while frenzied)
    bool const frenzy = object->nlc_frenzy();
    bool const preparing_state = (m_num_attack_jumps >= max_attack_jumps) && !frenzy;

    // NLC 28.4: no attack leap from beyond nlc_chimera_attack_max_dist (a prepare leap closes in instead: from 15-29 m
    // they hit 0 of 11), and while the enemy aims at it the attack leap waits nlc_chimera_aimed_delay_ms longer
    bool const attack_in_range = object->m_nlc_attack_max_dist <= 0.f || self2enemy_mag <= object->m_nlc_attack_max_dist;
    u32 const aimed_delay = (!frenzy && (object->nlc_threat() & CBaseMonster::eThreatAimed)) ? object->m_nlc_aimed_delay_ms : 0u;
    bool const can_prepare_jump = (preparing_state || !attack_in_range) && current_time() > m_last_jump_time + object->get_attack_params().prepare_jump_timeout;
    bool const can_attack_jump = !preparing_state && attack_in_range &&
        current_time() > m_last_jump_time + object->get_attack_params().attack_jump_timeout + aimed_delay;

    bool do_move = false;

    if (m_state == state_rotate)
    {
        m_target = m_jump_target;
        if (m_attack_jump)
        {
            m_target = correct_jump_pos(enemy_pos);
            if (!ai().level_graph().valid_vertex_position(m_target))
            {
                m_target_vertex = enemy->ai_location().level_vertex_id();
                m_target = ai().level_graph().vertex_position(m_target_vertex);
            }
            else
            {
                m_target_vertex = ai().level_graph().vertex_id(m_target);
            }
        }

        Fvector const self2target_norm = normalize(m_target - self_pos);
        Fvector const self_dir = normalize(object->Direction());

        float const self2target_yaw = self2target_norm.getH();
        float const self_dir_yaw = self_dir.getH();

        // NLC 13.2: angle_difference (the plain difference failed across the +-180 deg seam until the heading matched exactly)
        // 27.4: a prepare leap launches within nlc_chimera_prepare_aim_deg (the body turns in the air); attack leaps keep 20 deg
        bool const good_aiming = angle_difference(self2target_yaw, self_dir_yaw) < (m_attack_jump ? deg2rad(20.f) : object->m_nlc_prepare_aim);
        bool const in_stealth = current_time() < m_stealth_end_tick && !object->EnemyMan.enemy_see_me_now();
        if (!in_stealth)
            m_stealth_end_tick = 0;

        if (object->anim().has_override_animation())
            object->anim().clear_override_animation();

        // NLC 24 (CHIMERA_SNORK_REDESIGN.md): a turn that never reaches the aim (the crouch-turn clip looped for 9.6 s with
        // the enemy on a truck) gives up and picks again
        if (object->m_nlc_rotate_max_ms && m_nlc_rotate_since && Device.dwTimeGlobal - m_nlc_rotate_since > object->m_nlc_rotate_max_ms)
        {
            if (object->nlc_pos_log())
                Msg("~ [posjump] [%s]: rotate step gave up after %u ms: %.0f deg off, target %.1f m away (%.1f up), %s", object->cName().c_str(),
                    Device.dwTimeGlobal - m_nlc_rotate_since, rad2deg(angle_difference(self2target_yaw, self_dir_yaw)), self_pos.distance_to_xz(m_target),
                    m_target.y - self_pos.y, in_stealth ? "stealth hold" : (good_aiming ? "aimed" : "turning"));
            // review: rotate holds the path and the movement (as the invalid-target exit below, release them), and the jump
            // timeouts restart so the next frame does not pick the same unreachable turn at once
            object->control().release(m_capturer, ControlCom::eControlPath);
            object->control().release(m_capturer, ControlCom::eControlMovement);
            m_last_jump_time = current_time();
            m_nlc_rotate_since = 0;
            m_stealth_end_tick = 0;
            m_run_side = run_side_undefined;
            m_state = state_undefined;
        }
        else if (!good_aiming || in_stealth)
        {
            if (good_aiming && in_stealth)
                object->anim().set_override_animation(eAnimPrepareAttack, 0);
            else
                set_turn_animation();

            object->dir().face_target(m_target);
        }
        else
        {
            object->control().release(m_capturer, ControlCom::eControlPath);
            object->control().release(m_capturer, ControlCom::eControlMovement);

            bool valid_target = check_if_jump_possible(m_target, m_attack_jump);

            if (!valid_target && m_attack_jump)
            {
                // NLC: he may have moved during the turn: the edge of his anomaly anew, then the first pick
                Fvector edge;
                bool const found = nlc_edge_point(edge);
                m_target = found ? edge : m_jump_target;
                m_target_vertex = ai().level_graph().vertex_id(m_target);
                valid_target = found || check_if_jump_possible(m_target, true);
                if (!valid_target)
                    nlc_leap_refused("after the turn");
            }

            if (valid_target)
            {
                if (object->nlc_pos_log() && m_nlc_rotate_since)
                    Msg("~ [posjump] [%s]: rotate step done in %u ms", object->cName().c_str(), Device.dwTimeGlobal - m_nlc_rotate_since);
                m_nlc_rotate_since = 0;
                m_state = state_prepare_jump;
                float length = object->anim().get_animation_length(eAnimUpperAttack, 0) / object->nlc_crouch_speed(); // NLC 14.4
                // 27.4: the crouch is the warning before an attack leap; a prepare leap may skip it (nlc_chimera_prepare_crouch)
                if (!m_attack_jump && !object->m_nlc_prepare_crouch)
                    length = 0.f;
                m_state_end_tick = current_time() + u32(length * 1000);
            }
            else
            {
                m_state = state_undefined;
            }

            m_run_side = run_side_undefined;
            m_stealth_end_tick = 0;
        }
    }
    else if (m_state == state_prepare_jump)
    {
        if (object->anim().has_override_animation())
        {
            object->anim().clear_override_animation();
        }

        if (current_time() > m_state_end_tick)
        {
            if (jump(m_target, m_attack_jump))
            {
                m_last_jump_time = current_time();
                if (m_attack_jump)
                {
                    if (m_num_attack_jumps < max_attack_jumps) // NLC 28.5: a frenzy leaps past the count
                        ++m_num_attack_jumps;
                }
                else if (preparing_state)
                {
                    ++m_num_prepare_jumps;
                    if (m_num_prepare_jumps == max_prepare_jumps)
                    {
                        m_num_attack_jumps = 0;
                        m_num_prepare_jumps = 0;
                        m_max_attack_jumps = object->nlc_roll_jumps(true); // NLC: a new rhythm per cycle
                        m_max_prepare_jumps = object->nlc_roll_jumps(false);
                    }
                }
            }

            m_target_vertex = enemy->ai_location().level_vertex_id();
            m_target = ai().level_graph().vertex_position(m_target_vertex);

            m_state = state_undefined;
        }
        else
        {
            object->anim().set_override_animation(eAnimUpperAttack, 0);
        }
    }
    else if (object->is_jumping())
    {}
    else if (self2enemy_mag >= m_min_run_distance)
    {
        m_target_vertex = enemy->ai_location().level_vertex_id();
        m_target = ai().level_graph().vertex_position(m_target_vertex);
    }
    else if ((can_prepare_jump || can_attack_jump) && !object->nlc_pos_blocking()) // NLC: not during a chain or its attack gap
    {
        // NLC 3.3: a prepare jump leaps straight from the run when a scored flank point lies within 45 deg of the
        // heading and keeps the clearance; otherwise the stock stop-turn-crouch jump below. Attack jumps keep the crouch
        bool leapt = false;
        if (!can_attack_jump && object->nlc_running_leap())
        {
            Fvector flank;
            float factor;
            if (object->nlc_flank_pick(true, flank, factor))
            {
                leapt = object->nlc_pos_leap(flank, CBaseMonster::eNlcPosPrepare, factor, false, true, "running prepare");
                object->nlc_flank_done(true, leapt);
            }
            if (leapt)
            {
                m_last_jump_time = current_time();
                if (preparing_state)
                {
                    ++m_num_prepare_jumps;
                    if (m_num_prepare_jumps == max_prepare_jumps)
                    {
                        m_num_attack_jumps = 0;
                        m_num_prepare_jumps = 0;
                        m_max_attack_jumps = object->nlc_roll_jumps(true);
                        m_max_prepare_jumps = object->nlc_roll_jumps(false);
                    }
                }
            }
        }

        if (leapt)
        {
            do_move = true;
        }
        else if (select_target_for_jump(can_attack_jump ? action_attack : action_jump))
        {
            m_target_vertex = ai().level_graph().vertex_id(m_target);
            m_jump_target = m_target;
            m_state = state_rotate;
            m_nlc_rotate_since = Device.dwTimeGlobal; // NLC 13.2 (log)

            if (can_attack_from_behind)
            {
                m_stealth_end_tick = current_time() + object->get_attack_params().stealth_timeout;
            }

            object->control().capture(m_capturer, ControlCom::eControlPath);
            object->control().capture(m_capturer, ControlCom::eControlMovement);
            object->control().path_stop(m_capturer);
            object->control().move_stop(m_capturer);

            set_turn_animation();
        }
        else
        {
            do_move = true;
        }
    }
    else
    {
        do_move = true;
    }

    if (do_move)
    {
        if (select_target_for_move())
        {
            m_target_vertex = ai().level_graph().vertex_id(m_target);
        }
        else
        {
            m_target_vertex = enemy->ai_location().level_vertex_id();
            m_target = ai().level_graph().vertex_position(m_target_vertex);
        }
    }

    /*
        #ifdef DEBUG_STATE
        text_tree.add_line						("num_prepare_jumps", m_num_prepare_jumps);
        text_tree.add_line						("num_attack_jumps", m_num_attack_jumps);
        #endif // #ifdef DEBUG_STATE
    */

    object->set_action(ACT_RUN);
    object->path().set_use_dest_orient(false);
    object->path().set_try_min_time(false);
    object->anim().accel_activate(eAT_Aggressive);
    object->anim().accel_set_braking(false);
    object->path().set_rebuild_time(250);
    object->path().extrapolate_path(true);
    // NLC: for a closed point (the enemy beside an anomaly) the path builder takes a random one within 30 m, and the chimera ran off
    // from him; the open point nearest to it instead
    // (only a point some restrictor closes: accessible_nearest needs one)
    // Standing in the closed zone itself it would path straight through the anomaly (no borders from there): out of the zone first
    Fvector wanted = m_target;
    if (m_state == state_undefined && nlc_in_ring() && !object->movement().restrictions().accessible(self_pos) &&
        !object->anomaly_detector().nlc_segment_clear(self_pos, m_target, true))
        wanted = self_pos;
    // so near that the restriction is lifted: every point counts as open and the way leads through the anomaly. A step out first
    if (Fvector out; m_state == state_undefined && nlc_step_out(out))
    {
        object->path().set_target_point(out, ai().level_graph().vertex_id(out));
        return;
    }
    if (object->m_nlc_leap_edge > 0.f && m_state != state_rotate && ai().level_graph().valid_vertex_position(wanted) &&
        !object->movement().restrictions().accessible(wanted))
    {
        Fvector open = wanted;
        u32 const vertex = object->movement().restrictions().accessible_nearest(wanted, open);
        if (ai().level_graph().valid_vertex_id(vertex))
        {
            object->path().set_target_point(open, vertex);
            return;
        }
    }
    object->path().set_target_point(m_target, m_target_vertex);
}
