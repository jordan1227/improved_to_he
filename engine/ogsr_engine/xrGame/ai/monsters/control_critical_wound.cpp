#include "stdafx.h"
#include "control_critical_wound.h"
#include "BaseMonster/base_monster.h"
#include "control_animation_base.h"
#include "control_direction_base.h"
#include "control_movement_base.h"
#include "monster_velocity_space.h"

void CControlCriticalWound::activate()
{
    m_nlc_run = {};
    m_nlc_turns = false;
    m_man->capture_pure(this);
    m_man->subscribe(this, ControlCom::eventAnimationEnd);

    m_man->path_stop(this);
    m_man->move_stop(this);
    m_man->dir_stop(this);

    IKinematicsAnimated* skel = smart_cast<IKinematicsAnimated*>(m_object->Visual());

    SControlAnimationData* ctrl_anim = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation);
    VERIFY(ctrl_anim);
    const MotionID motion = skel->ID_Cycle_Safe(m_data.animation);
    ctrl_anim->global.set_motion(motion);
    ctrl_anim->global.actual = false;

    // NLC: optional slower/faster playback (absolute blend speed, as in CAnimationSequencer)
    if (!fsimilar(m_data.speed_k, 1.f) && motion.valid())
        ctrl_anim->set_speed(skel->LL_GetMotionDef(motion)->Speed() * m_data.speed_k);
    else
        ctrl_anim->set_speed(-1.f);
}

float CControlCriticalWound::nlc_switch(LPCSTR anim, float speed_k)
{
    IKinematicsAnimated* skel = smart_cast<IKinematicsAnimated*>(m_object->Visual());
    SControlAnimationData* ctrl_anim = is_active() ? (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation) : nullptr;
    const MotionID motion = skel ? skel->ID_Cycle_Safe(anim) : MotionID();
    if (!ctrl_anim || !motion.valid())
        return 0.f;
    ctrl_anim->global.set_motion(motion);
    ctrl_anim->global.actual = false;
    ctrl_anim->set_speed(fsimilar(speed_k, 1.f) ? -1.f : skel->LL_GetMotionDef(motion)->Speed() * speed_k);
    return m_man->animation().motion_time(motion, m_object->Visual()) / speed_k / std::max(m_object->nlc_time_k(), 0.3f); // chilled or in a Flytrap the clip is slower
}

float CControlCriticalWound::nlc_run_out(const Fvector& dir, float far_m, float near_m, u32 vel_mask, float time)
{
    if (!is_active() || vel_mask == u32(-1) || !m_man->check_capturer(this, ControlCom::eControlPath))
        return 0.f;
    const Fvector from = m_object->Position();
    for (float len = far_m; len >= near_m - EPS_L; len -= 0.5f)
        for (const float aside : {0.f, 25.f, -25.f})
        {
            Fvector way, to;
            way.setHP(dir.getH() + deg2rad(aside), 0.f);
            to.mad(from, way, len);
            if (!m_object->anomaly_detector().nlc_segment_clear(from, to, true))
                continue;
            m_man->path_stop(this); // a retry must not read the failed attempt's path as built
            if (!m_man->build_path_line(this, to, u32(-1), vel_mask | MonsterMovement::eVelocityParameterStand))
                continue;
            ((SControlPathBuilderData*)m_man->data(this, ControlCom::eControlPath))->enable = true;
            m_man->lock(this, ControlCom::eControlPath);
            SControlDirectionData* turn = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir);
            if (turn)
            {
                float now, target;
                m_man->direction().get_heading(now, target);
                turn->heading.target_angle = m_man->direction().angle_to_target(to);
                turn->heading.target_speed = angle_difference(now, turn->heading.target_angle) / 0.2f;
                turn->linear_dependency = false;
            }
            m_nlc_run.start(from, len, time);
            return len;
        }
    m_man->path_stop(this);
    return 0.f;
}

bool CControlCriticalWound::nlc_run_lost()
{
    if (!is_active() || !m_nlc_run.end || m_man->path_builder().is_moving_on_path() || !m_nlc_run.cut_short(m_object->Position()))
        return false;
    m_nlc_run.len = 0.f; // m_nlc_run.end stays: on_release gives the path back
    return true;
}

void CControlCriticalWound::update_frame()
{
    if (!m_nlc_run.end)
        return;
    if (auto* move = (SControlMovementData*)m_man->data(this, ControlCom::eControlMovement))
    {
        move->velocity_target = m_man->path_builder().is_moving_on_path() ? m_nlc_run.speed(m_object->Position()) : 0.f;
        move->acc = flt_max;
    }
}

void CControlCriticalWound::nlc_held(const Fvector& to, float pace)
{
    if (!is_active())
        return;
    if (SControlDirectionData* turn = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir))
    {
        float now, target;
        m_man->direction().get_heading(now, target);
        turn->heading.target_angle = m_man->direction().angle_to_target(to);
        turn->heading.target_speed = std::min(angle_difference(now, turn->heading.target_angle) / 0.25f, 9.f);
        turn->linear_dependency = false;
        m_nlc_turns = true;
    }
    IKinematicsAnimated* skel = smart_cast<IKinematicsAnimated*>(m_object->Visual());
    SControlAnimationData* ctrl_anim = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation);
    if (skel && ctrl_anim && ctrl_anim->global.get_motion().valid())
        ctrl_anim->set_speed(skel->LL_GetMotionDef(ctrl_anim->global.get_motion())->Speed() * pace);
}

void CControlCriticalWound::on_release()
{
    if (m_nlc_turns) // NLC
    {
        m_nlc_turns = false;
        if (auto* turn = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir))
            turn->linear_dependency = true;
    }
    if (m_nlc_run.end) // NLC
    {
        m_nlc_run = {};
        m_man->unlock_owned(this, ControlCom::eControlPath);
        if (auto* turn = (SControlDirectionData*)m_man->data(this, ControlCom::eControlDir))
            turn->linear_dependency = true;
    }

    // NLC: drop the speed override before giving the animation back
    if (SControlAnimationData* ctrl_anim = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation))
        ctrl_anim->set_speed(-1.f);

    m_man->release_pure_owned(this); // NLC: only what no later control has taken over
    m_man->unsubscribe(this, ControlCom::eventAnimationEnd);

    m_object->critical_wounded_state_stop();
}

bool CControlCriticalWound::check_start_conditions()
{
    if (is_active())
        return false;
    if (m_man->is_captured_pure())
        return false;

    return true;
}

void CControlCriticalWound::on_event(ControlCom::EEventType type, ControlCom::IEventData* dat)
{
    switch (type)
    {
    case ControlCom::eventAnimationEnd:
        if (m_object->nlc_gripped()) // NLC: until the Greedy lets go; a clip that does not loop begins again
        {
            IKinematicsAnimated* skel = smart_cast<IKinematicsAnimated*>(m_object->Visual());
            auto* held = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation);
            if (skel && held && held->global.get_motion().valid() && skel->LL_GetMotionDef(held->global.get_motion())->StopAtEnd())
                held->global.actual = false;
            break;
        }
        if (m_object->nlc_thrown()) // NLC: in the air: the last pose stays until it is down ( CBaseMonster::nlc_fly_update )
            break;
        // NLC: the landing clip is set but not started yet: this is still the end of the clip in the air
        if (const auto* ctrl_anim = (SControlAnimationData*)m_man->data(this, ControlCom::eControlAnimation); ctrl_anim && !ctrl_anim->global.actual)
            break;
        m_man->notify(ControlCom::eventCriticalWoundEnd, 0); break;
    }
}
