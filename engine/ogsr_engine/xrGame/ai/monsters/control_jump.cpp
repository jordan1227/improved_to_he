#include "stdafx.h"
#include "control_jump.h"
#include "BaseMonster/base_monster.h"
#include "control_manager.h"
#include "../../PHMovementControl.h"
#include "../../../Include\xrRender\Kinematics.h"
#include "../../detail_path_manager.h"
#include "../../level.h"
#include "control_animation_base.h"
#include "control_direction_base.h"
#include "control_movement_base.h"
#include "control_path_builder_base.h"
#include "monster_velocity_space.h"
#include "../../ai_space.h"
#include "level_graph.h"
#include "../../ai_object_location.h"
#include "../../CharacterPhysicsSupport.h"
/*
#ifdef DEBUG
#include "../../level_debug.h"
#endif
*/

#include "../../trajectories.h"
#include "../../PHWorld.h"
#include "../../PHCharacter.h"

void CControlJump::reinit()
{
    inherited::reinit();

    m_time_started = 0;
    m_time_next_allowed = 0;
}

void CControlJump::load(LPCSTR section)
{
    m_delay_after_jump = READ_IF_EXISTS(pSettings, r_u32, section, "jump_delay", 3000);
    m_jump_factor = READ_IF_EXISTS(pSettings, r_float, section, "jump_factor", 1.f);
    m_trace_ground_range = READ_IF_EXISTS(pSettings, r_float, section, "jump_ground_trace_range", 1.f);
    m_hit_trace_range = READ_IF_EXISTS(pSettings, r_float, section, "jump_hit_trace_range", 2.f);
    m_build_line_distance = READ_IF_EXISTS(pSettings, r_float, section, "jump_build_line_distance", 1.f);
    m_min_distance = READ_IF_EXISTS(pSettings, r_float, section, "jump_min_distance", 4.f);
    m_max_distance = READ_IF_EXISTS(pSettings, r_float, section, "jump_max_distance", 7.f);
    m_max_angle = READ_IF_EXISTS(pSettings, r_float, section, "jump_max_angle", 0.1f);
    m_max_height = READ_IF_EXISTS(pSettings, r_float, section, "jump_max_height", 2.5f);

    m_auto_aim_factor = 0.f;

    if (pSettings->line_exist(section, "jump_auto_aim_factor"))
        m_auto_aim_factor = pSettings->r_float(section, "jump_auto_aim_factor");
}

bool CControlJump::check_start_conditions()
{
    if (is_active())
        return false;
    if (m_man->is_captured_pure())
        return false;

    return true;
}

void CControlJump::remove_links(CObject* object)
{
    if (m_data.target_object == object)
        m_data.target_object = NULL;
}

void CControlJump::activate()
{
    m_man->capture_pure(this);
    m_man->subscribe(this, ControlCom::eventAnimationEnd);
    m_man->subscribe(this, ControlCom::eventAnimationStart);

    if (!m_data.flags.test(SControlJumpData::eDontUseVelocityBounce))
    {
        m_man->subscribe(this, ControlCom::eventVelocityBounce);
        m_data.flags.set(SControlJumpData::eDontUseVelocityBounce, false);
    }

    if (m_data.target_object && !m_data.flags.test(SControlJumpData::eUseTargetPosition))
    {
        start_jump(get_target(m_data.target_object));
    }
    else
    {
        m_data.flags.set(SControlJumpData::eUseTargetPosition, false);
        start_jump(m_data.target_position);
    }
}

void CControlJump::on_release()
{
    // NLC flytrap: a jump cut short (another control took over, death) must not leave the zone undoing gravity
    if (m_object->m_nlc_jump_k < 0.999f)
        nlc_jump_done("released");

    // NLC: owner-safe (a later control may have taken some of the captures; nlc-3.589.32 crash here)
    m_man->unlock_owned(this, ControlCom::eControlPath);

    if (SControlDirectionData* ctrl_data_dir = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir))
        ctrl_data_dir->linear_dependency = true;

    m_man->release_pure_owned(this);
    m_man->unsubscribe(this, ControlCom::eventVelocityBounce);
    m_man->unsubscribe(this, ControlCom::eventAnimationEnd);
    m_man->unsubscribe(this, ControlCom::eventAnimationStart);

    if (m_data.target_object && m_data.flags.test(SControlJumpData::eUseAutoAim))
    {
        m_object->character_physics_support()->movement()->PHCharacter()->SetAirControlFactor(0.f);
    }

    m_data.flags.set(SControlJumpData::eUseAutoAim, 0);

    m_object->path().prepare_builder();
    m_object->set_ignore_collision_hit(false);
}

//////////////////////////////////////////////////////////////////////////
// Start jump
//////////////////////////////////////////////////////////////////////////
void CControlJump::start_jump(const Fvector& point)
{
    // initialize internals
    m_last_time_added_impulse = 0;
    m_velocity_bounced = false;
    m_object_hitted = false;

    m_target_position = point;
    m_blend_speed = -1.f;

    // NLC: evasion pass diagnostics (item 4): jumps whose target is above the monster (chimera / snork ledges)
    if (CBaseMonster::nlc_evade_debug() && point.y - m_object->Position().y > 1.f)
        Msg("~ [evade] [%s]: jump up %.1f m, %.1f m away", m_object->cNameSect().c_str(), point.y - m_object->Position().y, point.distance_to(m_object->Position()));

    m_jump_start_pos = m_object->Position();
    m_nlc_end_reason = "?";
    m_nlc_relaunch = 0;
    m_time_started = 0;
    m_jump_time = 0;
    m_last_saved_pos_time = 0;

    // ignore collision hit when object is landing
    m_object->set_ignore_collision_hit(true);

    // select correct state
    if (is_flag(SControlJumpData::ePrepareSkip))
    {
        m_anim_state_current = eStateGlide;
        m_anim_state_prev = eStatePrepare;

        m_man->path_stop(this);
        m_man->move_stop(this);
    }
    else
    {
        // check if can prepare in move
        bool prepared = false;

        if (is_flag(SControlJumpData::ePrepareInMove))
        {
            // get animation time
            float time = m_man->animation().motion_time(m_data.state_prepare_in_move.motion, m_object->Visual());
            // set acceleration and velocity
            SVelocityParam& vel = m_object->move().get_velocity(m_data.state_prepare_in_move.velocity_mask);
            float dist = time * vel.velocity.linear;

            // check nodes in direction
            Fvector target_point;
            target_point.mad(m_object->Position(), m_object->Direction(), dist);
            if (m_man->path_builder().accessible(target_point))
            {
                // нода в прямой видимости?
                m_man->path_builder().restrictions().add_border(m_object->Position(), target_point);
                u32 node = ai().level_graph().check_position_in_direction(m_object->ai_location().level_vertex_id(), m_object->Position(), target_point);
                m_man->path_builder().restrictions().remove_border();

                if (ai().level_graph().valid_vertex_id(node) && m_man->path_builder().accessible(node))
                    prepared = true;
            }

            // node is checked, so try to build path
            if (prepared)
            {
                if (m_man->build_path_line(this, target_point, u32(-1), m_data.state_prepare_in_move.velocity_mask | MonsterMovement::eVelocityParameterStand))
                {
                    //---------------------------------------------------------------------------------------------------
                    // set path params
                    SControlPathBuilderData* ctrl_path = (SControlPathBuilderData*)m_man->data(this, ControlCom::eControlPath);
                    VERIFY(ctrl_path);
                    ctrl_path->enable = true;

                    m_man->lock(this, ControlCom::eControlPath);
                    //---------------------------------------------------------------------------------------------------

                    m_anim_state_current = eStatePrepareInMove;
                    m_anim_state_prev = eStateNone;

                    m_man->dir_stop(this);
                }
                else
                {
                    prepared = false;
                }
            }
        }

        // if cannot perform prepare in move
        if (!prepared)
        {
            VERIFY(m_data.state_prepare.motion.valid() || is_flag(SControlJumpData::eGlideOnPrepareFailed));

            if (m_data.state_prepare.motion.valid())
            {
                m_anim_state_current = eStatePrepare;
                m_anim_state_prev = eStateNone;

                m_man->path_stop(this);
                m_man->move_stop(this);
            }
            else
            {
                m_anim_state_current = eStateGlide;
                m_anim_state_prev = eStatePrepare;
            }
        }
    }

    select_next_anim_state();
}

//////////////////////////////////////////////////////////////////////////
// Animation startup
//////////////////////////////////////////////////////////////////////////
void CControlJump::select_next_anim_state()
{
    if (m_anim_state_current == eStateNone)
    {
        stop();
        return;
    }
    // check gliding state
    if ((m_anim_state_current == eStateGlide) && (m_anim_state_prev == eStateGlide))
        if (is_flag(SControlJumpData::eGlidePlayAnimOnce))
            return;

    //---------------------------------------------------------------------------------------------------
    // start new animation
    SControlAnimationData* ctrl_data = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation);
    VERIFY(ctrl_data);
    ctrl_data->global.actual = false;

    switch (m_anim_state_current)
    {
    case eStatePrepare: ctrl_data->global.set_motion(m_data.state_prepare.motion); break;
    case eStatePrepareInMove: ctrl_data->global.set_motion(m_data.state_prepare_in_move.motion); break;
    case eStateGlide: ctrl_data->global.set_motion(m_data.state_glide.motion); break;
    case eStateGround: ctrl_data->global.set_motion(m_data.state_ground.motion); break;
    default: NODEFAULT;
    }

    //---------------------------------------------------------------------------------------------------
    // switch state if needed
    m_anim_state_prev = m_anim_state_current;

    if (m_anim_state_current != eStateGlide)
    {
        if (m_anim_state_current != eStatePrepare)
            m_anim_state_current = EStateAnimJump(m_anim_state_current + 1);
        else
            m_anim_state_current = eStateGlide;
    }

    if (in_auto_aim())
        m_object->character_physics_support()->movement()->PHCharacter()->SetAirControlFactor(100.f * m_auto_aim_factor);
}

float CControlJump::relative_time()
{
    float time = ((Device.dwTimeGlobal - m_time_started) / 1000.f) / m_jump_time;
    if (time > 1.f)
        time = 1.f;

    return time;
}

bool CControlJump::in_auto_aim()
{
    if (!m_data.target_object)
        return false;

    if (!m_data.flags.test(SControlJumpData::eUseAutoAim))
        return false;

    if (!m_auto_aim_factor)
        return false;

    if (m_anim_state_prev != eStateGlide)
        return false;

    return true;
}

//////////////////////////////////////////////////////////////////////////
// Frame update jump state
//////////////////////////////////////////////////////////////////////////
void CControlJump::update_frame()
{
    // check if all jump stages are ended
    if (m_velocity_bounced && m_man->path_builder().is_path_end(0.1f))
    {
        m_nlc_end_reason = "landed";
        stop();
        return;
    }

    // NLC: a jump that is still on the ground shortly after its launch: the character kept its ground contact over the
    // launch step, took ground control back and the speed limit ate the jump velocity (it "landed" after the jump
    // time having moved 0.3 m, at random, flat or perch). Launch it again from here, at most twice; only species
    // with an NLC jump (nlc_jump_bounce_grace). "On the ground": less than half the expected flight progress, checked
    // from 120 ms through the first half of the jump (a fixed 0.5 m test missed a jump started at a run: the run's own
    // momentum carried it 0.5 m)
    bool nlc_stuck = false;
    if (m_time_started && m_nlc_relaunch < 2 && m_object->nlc_jump_bounce_grace() && m_jump_time > EPS_L)
    {
        const float elapsed = float(time() - m_time_started) / 1000.f;
        if (elapsed > 0.12f && elapsed < 0.5f * m_jump_time)
        {
            const float expected = m_target_position.distance_to_xz(m_jump_start_pos) * elapsed / m_jump_time;
            nlc_stuck = m_object->Position().distance_to_xz(m_jump_start_pos) < 0.5f * expected;
        }
    }
    if (nlc_stuck)
    {
        ++m_nlc_relaunch;
        m_jump_start_pos = m_object->Position();
        calculate_jump_time(m_target_position, true);
        nlc_launch();
        m_time_started = time();
        m_time_next_allowed = m_time_started + m_delay_after_jump;
        if (CBaseMonster::nlc_evade_debug())
            Msg("~ [evade] [%s]: jump still on the ground, launched again (%u)", m_object->cNameSect().c_str(), m_nlc_relaunch);
    }

    if (m_anim_state_current == eStateGlide && in_auto_aim())
    {
        // set angular speed in exclusive force mode
        SControlDirectionData* ctrl_data_dir = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir);
        VERIFY(ctrl_data_dir);

        ctrl_data_dir->heading.target_angle = m_man->direction().angle_to_target(m_data.target_object->Position());

        float cur_yaw, target_yaw;
        m_man->direction().get_heading(cur_yaw, target_yaw);
        ctrl_data_dir->heading.target_speed = angle_difference(cur_yaw, target_yaw) / m_jump_time;
        ctrl_data_dir->linear_dependency = false;

        // 		ctrl_data->set_speed	(m_man->animation().current_blend()->timeTotal / m_man->animation().current_blend()->speed / m_jump_time);
    }

    // trace enemy for hit
    hit_test();

    // set velocity from path if we are on it
    if (m_man->path_builder().is_moving_on_path())
    {
        //---------------------------------------------------------------------------------------------------------------------------------
        // Set Velocity from path
        //---------------------------------------------------------------------------------------------------------------------------------
        SControlMovementData* ctrl_move = (SControlMovementData*)m_man->data(this, ControlCom::eControlMovement);
        VERIFY(ctrl_move);

        if (ctrl_move)
        {
            ctrl_move->velocity_target = m_object->move().get_velocity_from_path();
            ctrl_move->acc = flt_max;
        }
        //---------------------------------------------------------------------------------------------------------------------------------
    }

    // check if we landed
    if (is_on_the_ground())
    {
        m_nlc_end_reason = "landed";
        grounding();
    }
}

// NLC flytrap (docs/ANOMALY_DESIGN.md 22): a jump inside a Flytrap is the normal jump in slowed time. The launch velocity
// for the planned time is multiplied by k, the zone makes gravity k^2 g while the body is in the air (CCustomZone, monster
// branch) and the jump time is stretched by 1 / k, so the arc is the same, only slower; the glide clip, the landing test and
// the relaunch check follow the stretched time.
void CControlJump::nlc_launch()
{
    CPHMovementControl* mc = m_object->character_physics_support()->movement();
    const float tk = m_object->nlc_time_k();
    m_nlc_planned_time = m_jump_time;
    if (tk < 0.999f && m_jump_time > EPS_L)
    {
        Fvector v;
        v.sub(m_target_position, m_object->Position());
        TransferenceToThrowVel(v, m_jump_time, ph_world->Gravity());
        const float speed = v.magnitude();
        v.mul(tk);
        mc->JumpV(v);
        m_jump_time /= tk;
        m_object->m_nlc_jump_k = tk;
        if (Device.dwTimeGlobal < m_object->m_nlc_time_log_end)
            Msg("~ [flytrap_jump] [%s] launch k %.2f: speed %.1f -> %.1f m/s, time %.2f -> %.2f s, %.1f m to the target", m_object->cName().c_str(), tk, speed,
                speed * tk, m_nlc_planned_time, m_jump_time, m_target_position.distance_to(m_object->Position()));
    }
    else
    {
        mc->Jump(m_target_position, m_jump_time);
        m_object->m_nlc_jump_k = 1.f;
    }
}

void CControlJump::nlc_jump_done(LPCSTR why)
{
    if (m_object->m_nlc_jump_k < 0.999f && Device.dwTimeGlobal < m_object->m_nlc_time_log_end)
        Msg("~ [flytrap_jump] [%s] %s after %.2f s (stretched %.2f, planned %.2f), %.1f m from the target", m_object->cName().c_str(), why,
            m_time_started ? float(time() - m_time_started) / 1000.f : 0.f, m_jump_time, m_nlc_planned_time, m_target_position.distance_to(m_object->Position()));
    m_object->m_nlc_jump_k = 1.f;
}

//////////////////////////////////////////////////////////////////////////
// Trace ground to check if we have already landed
//////////////////////////////////////////////////////////////////////////
bool CControlJump::is_on_the_ground()
{
    if (m_time_started == 0)
        return false;
    if (m_time_started + (m_jump_time * 1000) > time())
    {
        // NLC flytrap: a slow-motion jump waits for the stretched time; once it left the zone (normal gravity back) or
        // hit something it comes down sooner, so past the planned time a descending body may land on the ray test
        if (m_object->m_nlc_jump_k >= 0.999f || m_time_started + (m_nlc_planned_time * 1000) > time())
            return false;
        CPHMovementControl* mc = m_object->character_physics_support()->movement();
        if (!mc || mc->GetVelocity().y > 0.1f)
            return false;
    }

    Fvector direction;
    direction.set(0.f, -1.f, 0.f);
    Fvector trace_from;
    m_object->Center(trace_from);

    collide::rq_result l_rq;

    bool on_the_ground = false;
    if (Level().ObjectSpace.RayPick(trace_from, direction, m_trace_ground_range, collide::rqtStatic, l_rq, m_object))
    {
        if (l_rq.range < m_trace_ground_range)
            on_the_ground = true;
    }
    return (on_the_ground);
}

//////////////////////////////////////////////////////////////////////////
//
//////////////////////////////////////////////////////////////////////////

void CControlJump::grounding()
{
    if ((m_data.state_ground.velocity_mask == u32(-1)) || is_flag(SControlJumpData::eGroundSkip) || !m_data.state_ground.motion.valid())
    {
        stop();
        return;
    }

    Fvector target_position;
    target_position.mad(m_object->Position(), m_object->Direction(), m_build_line_distance);

    if (!m_man->build_path_line(this, target_position, u32(-1), m_data.state_ground.velocity_mask | MonsterMovement::eVelocityParameterStand))
    {
        stop();
    }
    else
    {
        SControlPathBuilderData* ctrl_path = (SControlPathBuilderData*)m_man->data(this, ControlCom::eControlPath);
        VERIFY(ctrl_path);
        if (!ctrl_path)
        {
            stop();
            return;
        }
        ctrl_path->enable = true;
        m_man->lock(this, ControlCom::eControlPath);

        // lock dir
        m_man->dir_stop(this);

        nlc_jump_done("landed"); // NLC flytrap
        m_time_started = 0;
        m_jump_time = 0;
        m_anim_state_current = eStateGround;
        select_next_anim_state();
    }
}

void CControlJump::stop()
{
    nlc_jump_done("ended"); // NLC flytrap
    // NLC: evasion pass diagnostics: where an upward jump ended, relative to the ai-map under it
    if (CBaseMonster::nlc_evade_debug() && (m_target_position.y - m_jump_start_pos.y > 1.f || m_object->nlc_jump_bounce_grace()))
    {
        const u32 vertex = m_object->ai_location().level_vertex_id();
        if (ai().level_graph().valid_vertex_id(vertex))
            Msg("~ [evade] [%s]: jump ended (%s, %u ms, moved %.1f m), %.1f m above its ai vertex", m_object->cNameSect().c_str(), m_nlc_end_reason ? m_nlc_end_reason : "?",
                m_time_started ? time() - m_time_started : 0u, m_object->Position().distance_to(m_jump_start_pos), m_object->Position().y - ai().level_graph().vertex_position(vertex).y);
        else
            Msg("~ [evade] [%s]: upward jump ended, no ai vertex", m_object->cNameSect().c_str());
    }
    m_man->notify(ControlCom::eventJumpEnd, 0);
}

//////////////////////////////////////////////////////////////////////////
// Get target point in world space
Fvector CControlJump::get_target(CObject* obj)
{
    u16 bone_id = smart_cast<IKinematics*>(obj->Visual())->LL_GetBoneRoot();
    CBoneInstance& bone = smart_cast<IKinematics*>(obj->Visual())->LL_GetBoneInstance(bone_id);

    Fmatrix global_transform;
    global_transform.mul(obj->XFORM(), bone.mTransform);

    if (m_object->m_monster_type == CBaseMonster::eMonsterTypeOutdoor)
        return (predict_position(obj, global_transform.c));
    else
        return (global_transform.c);
}

void CControlJump::calculate_jump_time(Fvector const& target, bool const check_force_factor)
{
    float ph_time = m_object->character_physics_support()->movement()->JumpMinVelTime(target);
    // выполнить прыжок в соответствии с делителем времени
    // NLC: a species may vary the factor per jump (the tushkano lunge height); the geometry check and the launch ask the same value
    float cur_factor = (check_force_factor && m_data.force_factor > 0) ? m_data.force_factor : m_object->nlc_jump_factor(m_jump_factor);

    // NLC: a forced faster (flatter) jump keeps a minimum takeoff speed upward (nlc_jump_min_vy): too flat, the
    // character stays in ground contact on the first physics step, regains ground control and the jump dies in place
    // (bloodsucker flat pounce: "landed" after 0.5 s, moved 0.3 m)
    if (check_force_factor && m_data.force_factor > 0)
    {
        const float vy_min = m_object->nlc_jump_min_vy();
        const float g = ph_world->Gravity();
        const float dy = target.y - m_object->Position().y;
        const float f0 = cur_factor;
        for (int i = 0; vy_min > 0.f && i < 40 && cur_factor > 0.5f; ++i)
        {
            const float t = ph_time / cur_factor;
            if (t > EPS_L && dy / t + 0.5f * g * t >= vy_min)
                break;
            cur_factor *= 0.95f;
        }
        if (CBaseMonster::nlc_evade_debug() && cur_factor < f0)
            Msg("~ [evade] [%s]: jump factor %.2f -> %.2f (takeoff at least %.1f m/s up)", m_object->cNameSect().c_str(), f0, cur_factor, vy_min);
    }

    m_jump_time = ph_time / cur_factor;
}

void CControlJump::on_event(ControlCom::EEventType type, ControlCom::IEventData* data)
{
    if (type == ControlCom::eventVelocityBounce)
    {
        SEventVelocityBounce* event_data = (SEventVelocityBounce*)data;
        // !TEMP!
        if ((event_data->m_ratio < 0) && !m_velocity_bounced && (m_jump_time != 0))
        {
            // NLC: a bounce right at takeoff (the feet scraping the ground or a rock edge) ended half of the bloodsucker's
            // pounces after one frame; a species may ignore bounces for its first nlc_jump_bounce_grace() ms
            if (const u32 grace = m_object->nlc_jump_bounce_grace(); grace && time() < m_time_started + grace)
                return;
            m_nlc_end_reason = "velocity bounce";
            // NLC (docs/TUSHKANO_REDESIGN_DESIGN.md, E2): with a landing window, a jump aimed at the target's feet ends by
            // bumping into its body before the window opens; that contact counts as the landing (one test, past the
            // first quarter of the flight so a takeoff scrape does not)
            if (m_object->nlc_jump_hit_min_rel() > 0.f && m_time_started && m_jump_time > EPS_L && relative_time() >= 0.25f)
            {
                m_nlc_hit_window_off = true;
                hit_test();
                m_nlc_hit_window_off = false;
            }
            if (is_on_the_ground())
            {
                m_velocity_bounced = true;
                grounding();
            }
            else
            {
                stop();
            }
        }
    }
    else if (type == ControlCom::eventAnimationEnd)
    {
        select_next_anim_state();
    }
    else if (type == ControlCom::eventAnimationStart)
    {
        // start new animation
        SControlAnimationData* ctrl_data = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation);
        VERIFY(ctrl_data);

        // NLC: a lost capture or a null blend (LL_PlayCycle can return none, e.g. after a visual swap) used to crash
        // below (nlc-3.589.31, bloodsucker pounce); end the jump instead, as the run attack does
        if (!ctrl_data || ((m_anim_state_current == eStateGlide) && (m_anim_state_prev == eStateGlide) &&
                              (!m_man->animation().current_blend() || !m_man->data(this, ControlCom::eControlDir))))
        {
            Msg("! [jump] [%s]: animation start without %s, jump ended", m_object->cName().c_str(),
                !ctrl_data ? "animation capture" : (!m_man->animation().current_blend() ? "blend" : "direction capture"));
            stop();
            return;
        }

        if ((m_anim_state_current == eStateGlide) && (m_anim_state_prev == eStateGlide))
        {
            //---------------------------------------------------------------------------------
            // start jump here
            //---------------------------------------------------------------------------------
            // получить время физ.прыжка
            calculate_jump_time(m_target_position, true);

            nlc_launch(); // NLC flytrap: may stretch m_jump_time by 1 / k
            m_time_started = time();
            m_time_next_allowed = m_time_started + m_delay_after_jump;
            //---------------------------------------------------------------------------------

            // set angular speed in exclusive force mode
            SControlDirectionData* ctrl_data_dir = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir);
            VERIFY(ctrl_data_dir);

            if (!m_data.flags.test(SControlJumpData::eUseAutoAim) || !m_data.target_object)
            {
                ctrl_data_dir->heading.target_angle = m_man->direction().angle_to_target(m_target_position);
            }

            float cur_yaw, target_yaw;
            m_man->direction().get_heading(cur_yaw, target_yaw);
            ctrl_data_dir->heading.target_speed = angle_difference(cur_yaw, target_yaw) / m_jump_time;
            ctrl_data_dir->linear_dependency = false;
            //---------------------------------------------------------------------------------

            // NLC flytrap: the glide clip is timed to the jump. In a Flytrap m_jump_time is already the slowed flight
            // (nlc_launch), so no extra factor here (an explicit speed is not scaled in CControlAnimation::play). The
            // clip's own speed comes from its motion def: the blend's may already be slowed by play() (docs 21, 22)
            CBlend* glide = m_man->animation().current_blend();
            float natural = glide->speed;
            if (IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(m_object->Visual()))
                if (CMotionDef* def = ka->LL_GetMotionDef(glide->motionID))
                    natural = def->Speed();
            ctrl_data->set_speed(glide->timeTotal / std::max(natural, 0.01f) / m_jump_time);
        }
        else
            ctrl_data->set_speed(-1.f);
    }
}

void CControlJump::hit_test()
{
    if (m_object_hitted)
        return;
    if (!m_data.target_object)
        return;
    // NLC (docs/TUSHKANO_REDESIGN_DESIGN.md, E2): a species may hit only late in the flight (a landing window); the
    // landing frame still tests once (update_frame calls hit_test before the landing check)
    if (const float min_rel = m_object->nlc_jump_hit_min_rel(); min_rel > 0.f && !m_nlc_hit_window_off && (!m_time_started || (m_jump_time > EPS_L && relative_time() < min_rel)))
        return;

    // Проверить на нанесение хита во время прыжка
    Fvector trace_from;
    m_object->Center(trace_from);

    collide::rq_result l_rq;

    if (Level().ObjectSpace.RayPick(trace_from, m_object->Direction(), m_hit_trace_range, collide::rqtObject, l_rq, m_object))
    {
        if ((l_rq.O == m_data.target_object) && (l_rq.range < m_hit_trace_range))
        {
            m_object_hitted = true;
        }
    }

    if (!m_object_hitted && m_data.target_object)
    {
        m_object_hitted = true;
        // определить дистанцию до врага
        Fvector d;
        d.sub(m_data.target_object->Position(), m_object->Position());
        if (d.magnitude() > m_hit_trace_range)
            m_object_hitted = false;

        // проверка на  Field-Of-Hit
        float my_h, my_p;
        float h, p;

        m_object->Direction().getHP(my_h, my_p);
        d.getHP(h, p);

        // NLC (docs/TUSHKANO_REDESIGN_DESIGN.md 11, D2): the half angles may be widened per species (stock PI/6)
        const float fov_h = m_object->nlc_jump_hit_yaw();
        const float fov_p = m_object->nlc_jump_hit_pitch();
        m_object->nlc_jump_hit_probe(d.magnitude(), angle_difference(h, my_h), angle_difference(p, my_p));

        float from = angle_normalize(my_h - fov_h);
        float to = angle_normalize(my_h + fov_h);

        if (!is_angle_between(h, from, to))
            m_object_hitted = false;

        from = angle_normalize(my_p - fov_p);
        to = angle_normalize(my_p + fov_p);

        if (!is_angle_between(p, from, to))
            m_object_hitted = false;
    }

    if (m_object_hitted)
        m_object->HitEntityInJump(smart_cast<CEntity*>(m_data.target_object));
}

bool CControlJump::can_jump(CObject* target)
{
    const bool aggressive_jump = m_object->can_use_agressive_jump(target);
    Fvector target_position;
    target->Center(target_position);

    return can_jump(target_position, aggressive_jump);
}

bool CControlJump::jump_intersect_geometry(Fvector const& target, CObject* const ignored_object)
{
    calculate_jump_time(target, false);

    Fvector velocity;
    velocity.sub(target, m_object->Position());

    TransferenceToThrowVel(velocity, m_jump_time, ph_world->Gravity());

    Fvector collide_position;
    collide::rq_results temp_rq_results;
    xr_vector<trajectory_pick>* pass_jump_picks = NULL;
    xr_vector<Fvector>* pass_collide_tris = NULL;
    /*
    #ifdef DEBUG
        xr_vector<trajectory_pick>	jump_picks;
        pass_jump_picks		=	&jump_picks;
        xr_vector<Fvector>		collide_tris;
        pass_collide_tris	=	&collide_tris;
    #endif // #ifdef DEBUG
    */

    Fvector const sizes = {0.8f, 1.4f, 0.8f};

    Fvector const start_to_target = target - m_object->Position();
    if (magnitude(start_to_target) < 1.f)
        return false;

    Fvector const traj_start = m_object->Position() + Fvector().set(0, 1.2f, 0);
    Fvector const traj_target = target + Fvector().set(0, 1.2f, 0) - (normalize(start_to_target) * 1);

    if (trajectory_intersects_geometry(m_jump_time, traj_start, traj_target, velocity, collide_position, m_object, ignored_object, temp_rq_results, pass_jump_picks,
                                       pass_collide_tris, sizes))
    {
        /*
        #ifdef DEBUG
                m_object->m_jump_picks			=	jump_picks;
                m_object->m_jump_collide_tris	=	collide_tris;
        #endif // #ifdef DEBUG
        */

        return true;
    }

    /*
    #ifdef DEBUG
        m_object->m_jump_picks				=	jump_picks;
        m_object->m_jump_collide_tris		=	collide_tris;
    #endif // #ifdef DEBUG
    */

    return false;
}

bool CControlJump::can_jump(Fvector const& target, bool const aggressive_jump)
{
    if (m_time_next_allowed != 0)
    {
        // in aggressive mode we can jump after 1/3 of m_delay_after_jump
        if (m_time_next_allowed - (int)aggressive_jump * (2 * m_delay_after_jump / 3) > Device.dwTimeGlobal)
        {
            return false;
        }
    }

    if (!m_object->movement().restrictions().accessible(target))
        return false;

    Fvector source_position = m_object->Position();
    Fvector target_position = target;

    // проверка на dist
    float dist = source_position.distance_to(target_position);

    // in aggressive mode we can jump from distance >= 1
    const float test_min_distance = aggressive_jump ? std::min(1.f, m_min_distance) : m_min_distance;
    if ((dist < test_min_distance) || (dist > m_max_distance))
        return false;

    // получить вектор направления и его мир угол
    float dir_yaw = Fvector().sub(target_position, source_position).getH();
    dir_yaw = angle_normalize(-dir_yaw);

    // проверка на angle
    float yaw_current, yaw_target;
    m_object->control().direction().get_heading(yaw_current, yaw_target);

    if (angle_difference(yaw_current, dir_yaw) > m_max_angle)
        return false;

    // check if target on the same floor etc
    if (_abs(target_position.y - source_position.y) > m_max_height)
        return false;

    // проверка prepare
    if (!is_flag(SControlJumpData::ePrepareSkip) && !is_flag(SControlJumpData::eGlideOnPrepareFailed))
    {
        if (!is_flag(SControlJumpData::ePrepareInMove))
        {
            VERIFY(m_data.state_prepare.motion.valid());
        }
        else
        {
            VERIFY(m_data.state_prepare_in_move.motion.valid());
            VERIFY(m_data.state_prepare_in_move.velocity_mask != u32(-1));

            // try to trace distance according to prepare animation
            bool good_trace_res = false;

            // get animation time
            float time = m_man->animation().motion_time(m_data.state_prepare_in_move.motion, m_object->Visual());
            // set acceleration and velocity
            SVelocityParam& vel = m_object->move().get_velocity(m_data.state_prepare_in_move.velocity_mask);
            float dist = time * vel.velocity.linear;

            // check nodes in direction
            Fvector target_point;
            target_point.mad(m_object->Position(), m_object->Direction(), dist);

            if (m_man->path_builder().accessible(target_point))
            {
                // нода в прямой видимости?
                m_man->path_builder().restrictions().add_border(m_object->Position(), target_point);
                u32 node = ai().level_graph().check_position_in_direction(m_object->ai_location().level_vertex_id(), m_object->Position(), target_point);
                m_man->path_builder().restrictions().remove_border();

                if (ai().level_graph().valid_vertex_id(node) && m_man->path_builder().accessible(node))
                    good_trace_res = true;
            }

            if (!good_trace_res)
            {
                // cannot prepare in move, so check if can prepare in stand state
                if (!m_data.state_prepare.motion.valid())
                    return false;
            }
        }
    }

    return true;
}

Fvector CControlJump::predict_position(CObject* obj, const Fvector& pos) { return pos; }
