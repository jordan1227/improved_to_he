#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_state_manager.h"
#include "poltergeist_strike.h" // NLC
#include "../control_direction_base.h"
#include "poltergeist_brain.h" // NLC
#include "poltergeist_shell.h" // NLC
#include "poltergeist_fire.h" // NLC
#include "../../../hit.h" // NLC
#include "../../../CustomZone.h" // NLC
#include "level_graph.h"
#include "../../../ai_space.h"
#include "../../../ai_object_location.h"
#include "../../../characterphysicssupport.h"
#include "../../../PHMovementControl.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../ai_debug.h"
#include "poltergeist_movement.h"
#include "../../../detail_path_manager.h"
#include "../monster_velocity_space.h"
#include "../../../level.h"
#include "../../../level_debug.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../control_path_builder_base.h"
#include "../../../PhysicsShell.h"
#include "../../../actor.h"
#include "../../../actor_memory.h"
#include "../../../visual_memory_manager.h"
#include "ActorEffector.h"
#include "../../../ActorCondition.h"

CPoltergeist::CPoltergeist()
{
    StateMan = xr_new<CStateManagerPoltergeist>(this);

    invisible_vel.set(0.1f, 0.1f);

    m_flame = 0;
    m_tele = 0;
    m_nlc_strike = xr_new<CPolterStrike>(this); // NLC
    m_nlc_brain = xr_new<CPolterBrain>(this); // NLC
    m_actor_ignore = false;
}

CPoltergeist::~CPoltergeist()
{
    remove_pp_effector();

    xr_delete(StateMan);
    xr_delete(m_flame);
    xr_delete(m_tele);
    xr_delete(m_nlc_strike);
    xr_delete(m_nlc_shell);
    xr_delete(m_nlc_brain); // after the strike, which gives its place back
}

void CPoltergeist::Load(LPCSTR section)
{
    inherited::Load(section);
    m_nlc_elec.load(section);

    anim().accel_load(section);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRun);

    invisible_vel.set(pSettings->r_float(section, "Velocity_Invisible_Linear"), pSettings->r_float(section, "Velocity_Invisible_Angular"));
    movement().detail().add_velocity(MonsterMovement::eVelocityParameterInvisible, CDetailPathManager::STravelParams(invisible_vel.linear, invisible_vel.angular));

    anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
    anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);

    SVelocityParam& velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam& velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam& velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
    SVelocityParam& velocity_run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
    SVelocityParam& velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
    SVelocityParam& velocity_run_dmg = move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
    // SVelocityParam &velocity_steal		= move().get_velocity(MonsterMovement::eVelocityParameterSteal);
    // SVelocityParam &velocity_drag		= move().get_velocity(MonsterMovement::eVelocityParameterDrag);

    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_ls_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_rs_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRun, "stand_run_fwd_", -1, &velocity_run, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimAttack, "stand_attack_", -1, &velocity_turn, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimDie, "stand_idle_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    // NLC ( docs/POLTERGEIST_DESIGN.md 11.3 ): blow, surge out of its hands, the warning of a big blast, getting up, curling up
    anim().AddAnim(eAnimAttackFromBack, "stand_attack_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimAttackRun, "stand_attack_", 1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimThreaten, "stand_threaten_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSleepStandUp, "sleep_to_stand_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandLieDown, "stand_to_sleep_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimScared, "stand_scared_", 0, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimMiscAction_00, "fall_down_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimMiscAction_01, "fly_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimCheckCorpse, "stand_check_corpse_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimEat, "stand_eat_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimLookAround, "stand_look_around_", -1, &velocity_none, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkDamaged, "stand_walk_dmg_", -1, &velocity_walk_dmg, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRunDamaged, "stand_walk_dmg_", -1, &velocity_run_dmg, PS_STAND, "fx_stand_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_SIT_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_LIE_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    anim().LinkAction(ACT_WALK_BKWD, eAnimWalkFwd);
    anim().LinkAction(ACT_RUN, eAnimRun);
    anim().LinkAction(ACT_EAT, eAnimEat);
    anim().LinkAction(ACT_SLEEP, eAnimStandIdle);
    anim().LinkAction(ACT_REST, eAnimStandIdle);
    anim().LinkAction(ACT_DRAG, eAnimStandIdle);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);
    anim().LinkAction(ACT_STEAL, eAnimWalkFwd);
    anim().LinkAction(ACT_LOOK_AROUND, eAnimLookAround);

#ifdef DEBUG
    anim().accel_chain_test();
#endif

    // READ_IF_EXISTS(pSettings,r_u32,section,"PsyAura_Fake_Delay", 8000);
    // READ_IF_EXISTS(pSettings,r_float,section,"PsyAura_Fake_MaxAddDist", 90.f);

    m_height_change_velocity = READ_IF_EXISTS(pSettings, r_float, section, "Height_Change_Velocity", 0.5f);
    m_height_change_min_time = READ_IF_EXISTS(pSettings, r_u32, section, "Height_Change_Min_Time", 3000);
    m_height_change_max_time = READ_IF_EXISTS(pSettings, r_u32, section, "Height_Change_Max_Time", 10000);
    m_height_min = READ_IF_EXISTS(pSettings, r_float, section, "Height_Min", 0.4f);
    m_height_max = READ_IF_EXISTS(pSettings, r_float, section, "Height_Max", 2.f);

    LPCSTR polter_type = pSettings->r_string(section, "type");

    if (xr_strcmp(polter_type, "flamer") == 0)
    {
        m_flame = xr_new<CPolterFlame>(this);
        m_flame->load(section);
    }
    else
    {
        m_tele = xr_new<CPolterTele>(this);
        m_tele->load(section);
        m_nlc_shell = xr_new<CPolterShell>(this); // NLC
        m_nlc_shell->load(section);
    }
    m_nlc_strike->load(section, !!m_flame); // NLC
    m_nlc_brain->load(section, !!m_flame); // NLC

    m_detection_pp_effector_name = READ_IF_EXISTS(pSettings, r_string, section, "detection_pp_effector_name", "");
    m_detection_near_range_factor = READ_IF_EXISTS(pSettings, r_float, section, "detection_near_range_factor", 2.f);
    m_detection_far_range_factor = READ_IF_EXISTS(pSettings, r_float, section, "detection_far_range_factor", 1.f);
    m_detection_speed_factor = READ_IF_EXISTS(pSettings, r_float, section, "detection_speed_factor", 4.f);
    m_detection_loose_speed = READ_IF_EXISTS(pSettings, r_float, section, "detection_loose_speed", 2.f);
    m_detection_far_range = READ_IF_EXISTS(pSettings, r_float, section, "detection_far_range", 30.f);
    m_detection_success_level = READ_IF_EXISTS(pSettings, r_float, section, "detection_success_level", 10.f);
    m_detection_max_level = READ_IF_EXISTS(pSettings, r_float, section, "detection_max_level", 15.f);
    m_nlc_notice = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_notice", true); // NLC
    m_nlc_notice_v = READ_IF_EXISTS(pSettings, r_fvector4, section, "nlc_notice_speed", (Fvector4{1.4f, 2.f, 4.3f, 6.5f}));
    m_nlc_notice_s = READ_IF_EXISTS(pSettings, r_fvector4, section, "nlc_notice_time", (Fvector4{0.f, 5.f, 2.5f, 1.2f}));

    m_current_detection_level = 0;
    m_last_detection_time = 0;
    m_detection_pp_type_index = 0;

    m_nlc_skin = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_body_look", true); // NLC
    m_nlc_goes_time = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_body_goes", 0.8f), 0.f, 3.f); // NLC
    m_nlc_dead_glow = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_dead_glow", 7.f), 0.1f);
    m_nlc_fall_cfg = READ_IF_EXISTS(pSettings, r_float, section, "nlc_body_fall", 1.5f);
    m_dead_always_visible = READ_IF_EXISTS(pSettings, r_bool, section, "dead_always_visible", false);
    PostLoad(section);
}

float CPoltergeist::get_post_process_factor() const
{
    float factor = m_current_detection_level / m_detection_success_level;
    clamp(factor, 0.f, 1.f);
    return factor;
}

bool CPoltergeist::check_work_condition() const { return g_Alive() && Actor() && Actor()->g_Alive(); }

void CPoltergeist::remove_pp_effector()
{
    if (m_detection_pp_type_index != 0 && Actor())
    {
        RemoveEffector(Actor(), m_detection_pp_type_index);
        m_detection_pp_type_index = 0;
    }
}

void CPoltergeist::update_detection()
{
    if (!check_work_condition())
    {
        remove_pp_effector();
        return;
    }

    //-------------------------------------------------------------------
    // calculate detection level and turn on/off post processing effect
    //-------------------------------------------------------------------
    Fvector const actor_pos = Actor()->Position();
    float const dist2actor = actor_pos.distance_to(Position());

    float const time_passed_sec = float(Device.dwTimeGlobal - m_last_detection_time) / 1000.f;
    m_last_detection_time = Device.dwTimeGlobal;

    if (!get_actor_ignore() && time_passed_sec > 0.f && time_passed_sec < 2.f && dist2actor < get_detection_far_range())
    {
        float const relative_range = dist2actor / get_detection_far_range();
        float const range_factor = relative_range * get_detection_far_range_factor() + (1.f - relative_range) * get_detection_near_range_factor();

        float const speed_factor = get_detection_speed_factor();
        float const raw_speed = m_last_actor_pos.distance_to(actor_pos) / time_passed_sec;

        float const speed = powf(1.f + raw_speed, speed_factor) - 1.f;

        float const actor_psy_immunity = Actor()->conditions().GetHitImmunity(ALife::eHitTypeTelepatic);
        if (m_nlc_notice && !m_nlc_brain->fighting()) // NLC: before a fight, else a run filled it in 0.2 s ( docs/POLTERGEIST_DESIGN.md 11.26 )
        {
            // against what it loses, then the rest by range and protection: these make it slower, never impossible. 2.56: 12 of 30 m, weak protection, master
            if (const float gain = nlc_notices(raw_speed); gain > 0.f)
                m_current_detection_level += time_passed_sec * (m_detection_loose_speed + gain * actor_psy_immunity * range_factor / 2.56f);
        }
        else
            m_current_detection_level += time_passed_sec * 0.03f * actor_psy_immunity * range_factor * speed;
    }

    m_current_detection_level -= time_passed_sec * get_detection_loose_speed();
    m_current_detection_level = (m_current_detection_level < 0) ? 0.f : m_current_detection_level;

    if (m_current_detection_level > m_detection_max_level)
        m_current_detection_level = m_detection_max_level;

    if (time_passed_sec != 0.f)
        m_last_actor_pos = actor_pos;

    Actor()->SetActorVisibility(ID(), get_post_process_factor());

    if (m_current_detection_level > 0.01f && m_detection_pp_effector_name && m_detection_pp_effector_name[0])
    {
        if (!m_detection_pp_type_index)
        {
            for (m_detection_pp_type_index = (u32)effPoltergeistTeleDetectStartEffect; Actor()->Cameras().GetPPEffector((EEffectorPPType)m_detection_pp_type_index);
                 ++m_detection_pp_type_index)
            {
                ;
            }

            AddEffector(Actor(), m_detection_pp_type_index, m_detection_pp_effector_name, fastdelegate::MakeDelegate(this, &CPoltergeist::get_post_process_factor));
        }
    }
    else if (m_detection_pp_type_index != 0)
    {
        RemoveEffector(Actor(), m_detection_pp_type_index);
        m_detection_pp_type_index = 0;
    }
}

// NLC
// a second, beside what it loses: so that it notices him after the time the config gives for that speed. Between two of them in a straight line
float CPoltergeist::nlc_notices(float speed) const
{
    const float v[4] = {m_nlc_notice_v.x, m_nlc_notice_v.y, m_nlc_notice_v.z, m_nlc_notice_v.w}, s[4] = {m_nlc_notice_s.x, m_nlc_notice_s.y, m_nlc_notice_s.z, m_nlc_notice_s.w};
    const auto rate = [&](u32 i) { return s[i] > 0.01f ? m_detection_success_level / s[i] : 0.f; };
    if (speed <= v[0])
        return rate(0);
    for (u32 i = 1; i < 4; ++i)
        if (speed < v[i])
            return rate(i - 1) + (rate(i) - rate(i - 1)) * (speed - v[i - 1]) / std::max(v[i] - v[i - 1], 0.01f);
    return rate(3);
}
void CPoltergeist::nlc_tele_info() const
{
    if (m_tele)
        static_cast<const CPolterTele*>(m_tele)->nlc_info();
}
bool CPoltergeist::nlc_throw_ready() const { return m_tele && static_cast<const CPolterTele*>(m_tele)->nlc_ready(); }
void CPoltergeist::nlc_tele_fx(float now, float dt) const
{
    if (m_tele)
        static_cast<CPolterTele*>(m_tele)->nlc_fx_frame(now, dt);
}
void CPoltergeist::nlc_felt()
{
    SHit H;
    H.who = Actor();
    m_nlc_brain->on_hit(H);
    m_current_detection_level = m_detection_max_level;
}
CPolterFlame* CPoltergeist::nlc_fire() const { return static_cast<CPolterFlame*>(m_flame); }
bool CPoltergeist::nlc_surge_ready() const { return m_flame && nlc_fire()->ready(); }
bool CPoltergeist::nlc_dash_ready() const { return m_flame && nlc_fire()->ready_dash(); }

bool CPoltergeist::nlc_not_yet(u16 killer) { return m_nlc_shell && !getDestroy() && m_nlc_shell->last_blow(killer); }

void CPoltergeist::nlc_fuel(float units, float strength, u16 who)
{
    if (!g_Alive() || getDestroy() || invulnerable() || units <= 0.f)
        return;
    if (Actor() && who == Actor()->ID() && (Device.dwTimeGlobal >= m_nlc_fuel_told || m_nlc_fuel_told > Device.dwTimeGlobal + 300))
    {
        m_nlc_fuel_told = Device.dwTimeGlobal + 300;
        nlc_felt();
    }
    if (CObject* W = who == u16(-1) ? nullptr : Level().Objects.net_Find(who))
        conditions().nlc_blame(W);
    if (m_flame)
        nlc_fire()->fuel(units, strength);
    else if (m_nlc_shell && m_nlc_shell->on())
        m_nlc_shell->fuel(units, strength, who);
    else
        conditions().ChangeHealth(-units * strength / 25.f);
}

bool CPoltergeist::nlc_clip(u32 a, float speed, float from)
{
    if (com_man().seq_active())
        com_man().seq_stop();
    if (!control().check_start_conditions(ControlCom::eControlSequencer))
        return false;
    const MotionID M = anim().get_motion_id(EMotionAnim(a));
    if (!M.valid())
        return false;
    com_man().seq_run(M, speed, from);
    return true;
}

float CPoltergeist::nlc_goes()
{
    if (state_invisible || !g_Alive() || !Visual() || m_nlc_goes_time <= 0.f)
        return 0.f;
    nlc_clip(eAnimStandLieDown, 1.f / std::max(m_nlc_goes_time + 0.1f, 0.2f)); // the clip takes 1 s
    m_nlc_body = eBodyGoes;
    m_nlc_body_since = Device.fTimeGlobal;
    m_nlc_body_time = m_nlc_goes_time;
    Visual()->nlc_set_eaten(IRenderVisual::nlcGone);
    return m_nlc_goes_time;
}

void CPoltergeist::nlc_comes(float s, float wait)
{
    if (!Visual() || s <= 0.f)
    {
        nlc_body_whole();
        return;
    }
    m_nlc_body = eBodyComes;
    m_nlc_body_since = Device.fTimeGlobal + wait;
    m_nlc_body_time = s;
    Visual()->nlc_set_eaten(IRenderVisual::nlcGone);
}

void CPoltergeist::nlc_body_whole()
{
    if (m_nlc_body == eBodyNone)
        return;
    m_nlc_body = eBodyNone;
    if (Visual())
        Visual()->nlc_set_eaten(nlc_look());
}

u32 CPoltergeist::nlc_look() const { return m_nlc_skin_on ? IRenderVisual::nlcGone : nlc_coat(); }

// While it is seen: a fire one is burnt, its cracks glow; an electric one shines at its edges. Dead: its own skin again, slowly. Rime and films go first
void CPoltergeist::nlc_skin_frame(float now)
{
    const bool alive = g_Alive();
    float k = m_flame ? nlc_fire()->body_heat(now) : 0.55f;
    if (!alive)
        k *= nlc_dead_glow(now);
    m_nlc_skin_k = m_flame ? k : 0.5f * k;
    const bool on = m_nlc_skin && Visual() && (!state_invisible || m_nlc_threat) && k > 0.02f && nlc_coat() == IRenderVisual::nlcWhole && nlc_eat_at() < 0.f;
    if (on == m_nlc_skin_on && (!on || m_nlc_skin_of == Visual()))
        return;
    m_nlc_skin_on = on;
    m_nlc_skin_of = on ? Visual() : nullptr;
    if (m_nlc_body == eBodyNone && Visual() && nlc_eat_at() < 0.f)
        Visual()->nlc_set_eaten(nlc_look());
}

namespace
{
xr_vector<u16> s_dead; // they still glow
}
void CPoltergeist::nlc_dead_frame(float now)
{
    for (size_t i = s_dead.size(); i--;)
    {
        CPoltergeist* P = smart_cast<CPoltergeist*>(Level().Objects.net_Find(s_dead[i]));
        const bool dead = P && !P->getDestroy() && !P->g_Alive();
        if (dead)
            P->nlc_skin_frame(now); // with nothing left it takes its own skin again
        if (!dead || P->nlc_dead_glow(now) <= 0.f)
            s_dead.erase(s_dead.begin() + i);
    }
}
void CPoltergeist::nlc_dead_clear() { s_dead.clear(); }

float CPoltergeist::nlc_gone() const
{
    if (m_nlc_body == eBodyNone)
        return state_invisible && !m_nlc_threat ? 1.f : 0.f;
    const float k = std::clamp((Device.fTimeGlobal - m_nlc_body_since) / std::max(m_nlc_body_time, 0.01f), 0.f, 1.f);
    return m_nlc_body == eBodyGoes ? k : 1.f - k;
}

void CPoltergeist::nlc_eaten(float& share, float& ground)
{
    if (m_nlc_body == eBodyNone && !m_nlc_skin_on)
    {
        inherited::nlc_eaten(share, ground);
        return;
    }
    // nlc_skin.h takes it apart
    share = (m_flame ? 2.f : 1.f) + (m_nlc_skin_on ? 10.f * std::floor(50.f * std::clamp(m_nlc_skin_k, 0.f, 1.2f) + 0.5f) : 0.f) + (m_nlc_body == eBodyNone ? 0.f : 0.99f * nlc_gone());
    ground = Position().y;
}

void CPoltergeist::nlc_threat(bool on)
{
    if (!state_invisible || on == m_nlc_threat || !g_Alive())
        return;
    m_nlc_threat = on;
    m_nlc_threat_since = Device.fTimeGlobal;
    setVisible(on);
    if (!on)
    {
        nlc_body_whole();
        return;
    }
    nlc_clip(eAnimThreaten);
    nlc_comes(0.25f);
}

float CPoltergeist::nlc_lift() const { return m_nlc_threat ? 0.6f * std::clamp((Device.fTimeGlobal - m_nlc_threat_since) * 3.f, 0.f, 1.f) : 0.f; }

void CPoltergeist::nlc_height(float to, float most)
{
    m_height += std::clamp(to - m_height, -most, most);
    target_height = to;
    time_height_updated = Device.dwTimeGlobal + 1000;
}

bool CPoltergeist::nlc_restr_fighting() { return StateMan && !getDestroy() && g_Alive() && !GetScriptControl() && m_nlc_brain->busy(); }

void CPoltergeist::save(NET_Packet& P)
{
    inherited::save(P);
    m_nlc_brain->save(P);
}

void CPoltergeist::load(IReader& P)
{
    inherited::load(P);
    m_nlc_brain->load(P);
}

void CPoltergeist::reload(LPCSTR section)
{
    inherited::reload(section);
    Energy::reload(section, "Invisible_");
}

void CPoltergeist::reinit()
{
    inherited::reinit();
    Energy::reinit();

    m_current_position = Position();

    target_height = 0.3f;
    time_height_updated = 0;

    Energy::set_auto_activate(false); // NLC: only the brain hides and exposes it
    Energy::set_auto_deactivate(false);
    Energy::enable();
    m_actor_ignore = false;

    // start hidden
    nlc_body_whole(); // NLC
    m_nlc_threat = false;
    m_nlc_fall = m_nlc_fall_cfg;
    state_invisible = true;
    setVisible(false);
    m_current_position = Position();
    character_physics_support()->movement()->DestroyCharacter();

    m_height = 0.3f;
    time_height_updated = 0;
    m_actor_ignore = false;

    EnableHide(); // DisableHide();
    m_nlc_brain->reinit(); // NLC, before load()
    if (m_nlc_shell)
        m_nlc_shell->reinit();
    if (m_flame)
        nlc_fire()->reinit();
}

void CPoltergeist::Hide()
{
    if (state_invisible)
        return;

    nlc_body_whole(); // NLC
    if (com_man().seq_active())
        com_man().seq_stop();
    state_invisible = true;
    setVisible(false);

    m_current_position = Position();
    character_physics_support()->movement()->DestroyCharacter();
    if (m_nlc_shell) // NLC
        m_nlc_shell->on_hide();

    ability()->on_hide();

    if (pSettings->line_exist(cNameSect().c_str(), "visible_immunities_sect"))
        conditions().LoadImmunities(pSettings->r_string(cNameSect().c_str(), "immunities_sect"), pSettings);
}

void CPoltergeist::Show()
{
    if (!state_invisible)
        return;

    const float nlc_high = m_nlc_brain->core().y - m_current_position.y; // where it hovers
    state_invisible = false;

    setVisible(TRUE);

    // NLC: turned to him. After a warning in the flames it stands there already
    const bool stands = std::exchange(m_nlc_threat, false);
    const float fall = std::exchange(m_nlc_fall, m_nlc_fall_cfg);
    if (Actor() && (m_nlc_brain->fighting() || m_nlc_brain->busy()))
    {
        Fvector d;
        d.sub(m_nlc_brain->him(), m_current_position);
        if (d.x * d.x + d.z * d.z > 0.01f)
        {
            const float yaw = angle_normalize(-d.getH());
            dir().set_heading(yaw);
            control().direction().nlc_force_heading(yaw);
        }
    }
    if (com_man().seq_active())
        com_man().seq_stop();
    if (!stands && fall > 0.f)
        nlc_clip(eAnimMiscAction_00, fall, std::clamp((1.94f - nlc_high) / 4.75f, 0.f, 0.32f)); // fall_down_0: its hips are 1.94 m up at first and fall 4.75 m a second
    nlc_comes(stands ? 0.f : 0.18f);
    if (m_nlc_shell && fall > 0.f) // not as it was saved
        m_nlc_shell->on_show();

    Position() = m_current_position;
    character_physics_support()->movement()->SetPosition(Position());
    character_physics_support()->movement()->CreateCharacter();

    ability()->on_show();

    if (pSettings->line_exist(cNameSect().c_str(), "visible_immunities_sect"))
        conditions().LoadImmunities(pSettings->r_string(cNameSect().c_str(), "visible_immunities_sect"), pSettings);
}

void CPoltergeist::renderable_Render(u32 context_id, IRenderable* root)
{
    Visual()->getVisData().hom_frame = Device.dwFrame;
    inherited::renderable_Render(context_id, root);
}

void CPoltergeist::UpdateCL()
{
    update_detection();
    inherited::UpdateCL();

    def_lerp(m_height, target_height, m_height_change_velocity, client_update_fdelta());

    ability()->update_frame();

    nlc_no_shadow = g_Alive(); // NLC: it would snap on and off while the body fades
    if (m_nlc_body == eBodyComes && Device.fTimeGlobal - m_nlc_body_since >= m_nlc_body_time)
        nlc_body_whole();
    nlc_skin_frame(Device.fTimeGlobal);

    if (Actor()->memory().visual().visible_now(this) && Actor()->Position().distance_to(Position()) < 85.f)
    {
        MakeMeCrow();
    }

    //	Visual()->getVisData().hom_frame = Device.dwFrame;
}

void CPoltergeist::ForceFinalAnimation()
{
    if (state_invisible)
        anim().SetCurAnim(eAnimMiscAction_01);
}

void CPoltergeist::shedule_Update(u32 dt)
{
    if (!check_work_condition())
    {
        remove_pp_effector();
    }

    m_nlc_brain->update(); // NLC
    if (m_nlc_shell)
        m_nlc_shell->update(Device.fTimeGlobal);
    inherited::shedule_Update(dt);
    CTelekinesis::schedule_update();
    Energy::schedule_update();

    UpdateHeight();

    ability()->update_schedule();
}

BOOL CPoltergeist::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
        return (FALSE);
    VERIFY(character_physics_support());
    VERIFY(character_physics_support()->movement());
    character_physics_support()->movement()->DestroyCharacter();

    if (g_Alive())
    {
        // спаунится нивидимым
        setVisible(false);
        ability()->on_hide();
    }
    else
        OnDie();
    m_nlc_strike->on_spawn(); // NLC
    m_nlc_brain->on_spawn();
    if (m_nlc_shell)
        m_nlc_shell->on_spawn();
    if (m_flame)
        nlc_fire()->on_spawn();
    // NLC: a hidden one is saved where it hovers; its place on the ground is below, or it would come back higher after every load
    if (g_Alive() && ai().level_graph().valid_vertex_id(ai_location().level_vertex_id()))
    {
        const float y = ai().level_graph().vertex_plane_y(ai_location().level_vertex_id(), Position().x, Position().z);
        if (Position().y > y && Position().y - y < m_height_max + 0.5f)
            m_current_position.set(Position().x, y, Position().z);
    }

    return (TRUE);
}

void CPoltergeist::net_Destroy()
{
    if (std::exchange(m_nlc_skin_on, false) && m_nlc_body == eBodyNone && Visual() && nlc_eat_at() < 0.f) // NLC: the model goes back to the pool
        Visual()->nlc_set_eaten(nlc_coat());
    m_nlc_skin_of = nullptr;
    m_nlc_dead_at = -100.f;
    nlc_body_whole(); // NLC
    if (m_nlc_shell) // NLC
        m_nlc_shell->on_destroy();
    m_nlc_strike->on_destroy(); // NLC
    m_nlc_brain->on_destroy();
    inherited::net_Destroy();

    CTelekinesis::remove_object_callbacks();
    CTelekinesis::deactivate();

    Energy::disable();

    ability()->on_destroy();
}

void CPoltergeist::OnDie() 
{
    if ((m_tele || m_dead_always_visible) && state_invisible)
    {
        setVisible(true);

        if (PPhysicsShell())
        {
            Fmatrix M;
            M.set(XFORM());
            M.translate_over(m_current_position);
            PPhysicsShell()->SetTransform(M);
        }
        else
            Position() = m_current_position;
    }

    Energy::disable();
    CTelekinesis::deactivate();
}

void CPoltergeist::Die(CObject* who)
{
    nlc_body_whole(); // NLC
    m_nlc_threat = false;
    nlc_no_shadow = false;
    m_nlc_dead_at = Device.fTimeGlobal;
    s_dead.push_back(ID());
    inherited::Die(who);
    OnDie();

    ability()->on_die();
    if (m_nlc_shell) // NLC
        m_nlc_shell->on_die();
    m_nlc_brain->on_destroy(); // NLC
}

void CPoltergeist::Hit(SHit* pHDS)
{
    // NLC: it flies through anomalies; who may be the owner of a zone
    if (is_hidden() && g_Alive() && (smart_cast<CCustomZone*>(pHDS->who) || smart_cast<CCustomZone*>(Level().Objects.net_Find(pHDS->weaponID))))
        return;
    m_nlc_brain->on_hit(*pHDS);
    if (pHDS->who == Actor())
    {
        m_current_detection_level = m_detection_max_level;
    }
    if (m_nlc_shell && g_Alive()) // NLC: its stones keep most of it off
    {
        if (!is_hidden())
        {
            if (m_nlc_shell->bare_hit(*pHDS))
                return;
        }
        else if (m_nlc_shell->takes(*pHDS))
            return;
    }
    if (m_flame && g_Alive() && nlc_fire()->takes(*pHDS)) // NLC: fire feeds the hidden one
        return;
    ability()->on_hit(pHDS);

    inherited::Hit(pHDS);
}

void CPoltergeist::UpdateHeight()
{
    if (!state_invisible)
        return;

    u32 cur_time = Device.dwTimeGlobal;

    if (time_height_updated < cur_time)
    {
        time_height_updated = cur_time + Random.randI(m_height_change_min_time, m_height_change_max_time);
        target_height = Random.randF(m_height_min, m_height_max);
    }
}

void CPoltergeist::on_activate()
{
    if (m_disable_hide)
        return;

    Hide();

    m_height = m_flame || (m_nlc_shell && m_nlc_shell->on()) ? 1.f : 0.3f; // NLC: 1 m is where its middle is on foot, stones and embers do not jump
    time_height_updated = 0;
}

void CPoltergeist::on_deactivate()
{
    if (m_disable_hide)
        return;

    Show();
}

CMovementManager* CPoltergeist::create_movement_manager()
{
    m_movement_manager = xr_new<CPoltergeisMovementManager>(this);

    control().add(m_movement_manager, ControlCom::eControlPath);
    control().install_path_manager(m_movement_manager);
    control().set_base_controller(m_path_base, ControlCom::eControlPath);

    return (m_movement_manager);
}

void CPoltergeist::net_Relcase(CObject* O)
{
    inherited::net_Relcase(O);
    CTelekinesis::remove_links(O);
    if (m_nlc_shell)
        m_nlc_shell->net_relcase(O);
}

float CPoltergeist::get_detection_near_range_factor() { return m_detection_near_range_factor; }

float CPoltergeist::get_detection_far_range_factor() { return m_detection_far_range_factor; }

float CPoltergeist::get_detection_speed_factor() { return m_detection_speed_factor; }

float CPoltergeist::get_detection_loose_speed() { return m_detection_loose_speed; }

float CPoltergeist::get_detection_far_range() { return m_detection_far_range; }

float CPoltergeist::get_detection_success_level() { return m_detection_success_level; }

#ifdef DEBUG
CBaseMonster::SDebugInfo CPoltergeist::show_debug_info()
{
    CBaseMonster::SDebugInfo info = inherited::show_debug_info();
    if (!info.active)
        return CBaseMonster::SDebugInfo();

    string128 text;
    sprintf_s(text, "Invisibility Value = [%f]", Energy::get_value());
    DBG().text(this).add_item(text, info.x, info.y += info.delta_y, info.color);
    DBG().text(this).add_item("---------------------------------------", info.x, info.y += info.delta_y, info.delimiter_color);

    return CBaseMonster::SDebugInfo();
}
#endif

void CPoltergeist::enable_ability(bool flag) { ability()->m_enabled = flag; }

bool CPoltergeist::is_ability_enabled() { return ability()->m_enabled; }

// NLC: per-object ability factors (docs/ALIFE_TACTICS_DESIGN.md 8)
bool CPoltergeist::nlc_ability(LPCSTR name, float k, float* cur)
{
    if (nlc_abil(name, "detect_far", m_detection_far_range, k, cur))
        return true;
    if (nlc_abil(name, "detect_speed", m_detection_speed_factor, k, cur))
        return true;
    return false;
}
