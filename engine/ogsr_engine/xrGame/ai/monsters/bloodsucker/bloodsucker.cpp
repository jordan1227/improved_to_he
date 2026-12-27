#include "stdafx.h"
#include "bloodsucker.h"
#include "bloodsucker_state_manager.h"
#include "../../../actor.h"
#include "../../../ActorEffector.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../level.h"
#include "../../../material_manager.h"
#include "bloodsucker_vampire_effector.h"
#include "../../../detail_path_manager.h"
#include "../../../level_debug.h"
#include "../monster_velocity_space.h"
#include "../../../gamepersistent.h"
#include "../../../game_object_space.h"

#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../control_rotation_jump.h"

#include "../../../sound_player.h"
#include "../../../../xr_3da/camerabase.h"
#include "../../../xr_level_controller.h"
#include "../../../ActorCondition.h"

#include "../../../PHDestroyable.h"
#include "../../../CharacterPhysicsSupport.h"

#ifdef DEBUG
#include <dinput.h>
#endif // DEBUG

#define VAMPIRE_TIME_HOLD 4000

namespace detail
{
namespace bloodsucker
{
// default hit settings
float const default_runaway_invisible_time = 3000;

float const default_full_visibility_radius = 5;
float const default_partial_visibility_radius = 10;
u32 const default_visibility_state_change_min_delay = 1000;

char const* const full_visibility_radius_string = "full_visibility_radius";
char const* const partial_visibility_radius_string = "partial_visibility_radius";
char const* const visibility_state_change_min_delay_string = "visibility_state_change_min_delay";

} // namespace bloodsucker
} // namespace detail

u32 CAI_Bloodsucker::m_time_last_vampire = 0;

CAI_Bloodsucker::CAI_Bloodsucker()
{
    StateMan = xr_new<CStateManagerBloodsucker>(this);
    m_alien_control.init_external(this);
    m_force_visibility_state = unset;
    m_runaway_invisible_time = 0;
    m_vampire_enable = false;

    using namespace detail::bloodsucker;
}

CAI_Bloodsucker::~CAI_Bloodsucker() { xr_delete(StateMan); }

void CAI_Bloodsucker::Load(LPCSTR section)
{
    inherited::Load(section);

    collision_hit_off = (pSettings->line_exist(section, "collision_hit_off")) ? true : false;

    if (!pSettings->line_exist(section, "is_friendly"))
        com_man().add_ability(ControlCom::eControlRunAttack);
    com_man().add_ability(ControlCom::eControlRotationJump);
    com_man().add_ability(ControlCom::eControlJump);

    invisible_vel.set(0.1f, 0.1f);

    EnemyMemory.init_external(this, 40000);

    anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);
    anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
    anim().AddReplacedAnim(&m_bDamaged, eAnimStandIdle, eAnimStandDamaged);
    anim().AddReplacedAnim(&m_bRunTurnLeft, eAnimRun, eAnimRunTurnLeft);
    anim().AddReplacedAnim(&m_bRunTurnRight, eAnimRun, eAnimRunTurnRight);

    anim().accel_load(section);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRun);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRunTurnLeft);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRunTurnRight);
    anim().accel_chain_add(eAnimWalkDamaged, eAnimRunDamaged);

    SVelocityParam& velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam& velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam& velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
    SVelocityParam& velocity_run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
    SVelocityParam& velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
    SVelocityParam& velocity_run_dmg = move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
    SVelocityParam& velocity_steal = move().get_velocity(MonsterMovement::eVelocityParameterSteal);

    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandDamaged, "stand_damaged_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_ls_", -1, &velocity_turn, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_rs_", -1, &velocity_turn, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSleep, "lie_sleep_", -1, &velocity_none, PS_LIE, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimWalkDamaged, "stand_walk_fwd_dmg_", -1, &velocity_walk_dmg, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRun, "stand_run_", -1, &velocity_run, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRunDamaged, "stand_run_dmg_", -1, &velocity_run_dmg, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimRunTurnLeft, "stand_run_turn_left_", -1, &velocity_run, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimRunTurnRight, "stand_run_turn_right_", -1, &velocity_run, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimScared, "stand_scared_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimCheckCorpse, "stand_check_corpse_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimEat, "sit_eat_", -1, &velocity_none, PS_SIT, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimDie, "stand_idle_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimAttack, "stand_attack_", -1, &velocity_turn, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimAttackRun, "stand_attack_run_", -1, &velocity_run, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimLookAround, "stand_look_around_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSitIdle, "sit_idle_", -1, &velocity_none, PS_SIT, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSitStandUp, "sit_stand_up_", -1, &velocity_none, PS_SIT, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimSitToSleep, "sit_sleep_down_", -1, &velocity_none, PS_SIT, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimStandSitDown, "stand_sit_down_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimSteal, "stand_steal_", -1, &velocity_steal, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    anim().AddAnim(eAnimThreaten, "stand_threaten_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");
    anim().AddAnim(eAnimMiscAction_00, "stand_to_aggressive_", -1, &velocity_none, PS_STAND, "fx_run_f", "fx_stand_b", "fx_stand_l", "fx_stand_r");

    // define transitions
    //	anim().AddTransition(PS_STAND,			eAnimThreaten,	eAnimMiscAction_00,	false);
    anim().AddTransition(eAnimStandSitDown, eAnimSleep, eAnimSitToSleep, false);
    anim().AddTransition(PS_STAND, eAnimSleep, eAnimStandSitDown, true);
    anim().AddTransition(PS_STAND, PS_SIT, eAnimStandSitDown, false);
    anim().AddTransition(PS_STAND, PS_LIE, eAnimStandSitDown, false);
    anim().AddTransition(PS_SIT, PS_STAND, eAnimSitStandUp, false);
    anim().AddTransition(PS_LIE, PS_STAND, eAnimSitStandUp, false);

    // define links from Action to animations
    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_SIT_IDLE, eAnimSitIdle);
    anim().LinkAction(ACT_LIE_IDLE, eAnimSitIdle);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    anim().LinkAction(ACT_WALK_BKWD, eAnimWalkBkwd);
    anim().LinkAction(ACT_RUN, eAnimRun);
    anim().LinkAction(ACT_EAT, eAnimEat);
    anim().LinkAction(ACT_SLEEP, eAnimSleep);
    anim().LinkAction(ACT_REST, eAnimSitIdle);
    // anim().LinkAction(ACT_DRAG,			eAnimWalkBkwd);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);
    anim().LinkAction(ACT_STEAL, eAnimSteal);
    anim().LinkAction(ACT_LOOK_AROUND, eAnimLookAround);

    m_hits_before_vampire = 0;

#ifdef DEBUG
    anim().accel_chain_test();
#endif

    // load other misc stuff
    invisible_vel.set(pSettings->r_float(section, "Velocity_Invisible_Linear"), pSettings->r_float(section, "Velocity_Invisible_Angular"));
    movement().detail().add_velocity(MonsterMovement::eVelocityParameterInvisible, CDetailPathManager::STravelParams(invisible_vel.linear, invisible_vel.angular));

    LoadVampirePPEffector(pSettings->r_string(section, "vampire_effector"));

    invisible_particle_name = pSettings->r_string(section, "Particle_Invisible");

    m_visual_predator = pSettings->r_string(section, "Predator_Visual");

    if (pSettings->line_exist(section, "Vampire_On"))
    {
        m_vampire_enable = pSettings->r_bool(section, "Vampire_On");

        if (m_vampire_enable)
        {
            m_vampire_min_delay = pSettings->r_u32(section, "Vampire_Delay");
            m_vampire_want_speed = pSettings->r_float(section, "Vampire_Want_Speed");
            m_vampire_wound = pSettings->r_float(section, "Vampire_Wound");
            m_vampire_hold_time = pSettings->r_float(section, "Vampire_HoldTime");
            m_vampire_loss_health_speed = pSettings->r_float(section, "Vampire_LossHealthSpeed");
            m_vampire_gain_health = pSettings->r_float(section, "Vampire_GainHealth");
            m_vampire_distance = pSettings->r_float(section, "Vampire_Distance");

            m_sufficient_hits_before_vampire = pSettings->r_u32(section, "Vampire_Sufficient_Hits");
            m_sufficient_hits_before_vampire_random = -1 + (rand() % 3);
        }
    }

    using namespace detail::bloodsucker;

    m_visibility_state_change_min_delay = READ_IF_EXISTS(pSettings, r_u32, section, visibility_state_change_min_delay_string, default_visibility_state_change_min_delay);

    m_full_visibility_radius = READ_IF_EXISTS(pSettings, r_float, section, full_visibility_radius_string, default_full_visibility_radius);

    m_partial_visibility_radius = READ_IF_EXISTS(pSettings, r_float, section, partial_visibility_radius_string, default_partial_visibility_radius);

    m_visibility_state = unset;
    m_visibility_state_last_changed_time = 0;

    nlc_bs_load(section); // NLC: evasion pass keys
    nlc_p2_load(section); // NLC: mutant polish pass keys

    PostLoad(section);
}

void CAI_Bloodsucker::reinit()
{
    m_force_visibility_state = unset;
    m_nlc_tac = SNlcTactic{}; // NLC
    m_nlc_allow_jump = false;
    m_nlc_next_pounce = 0;
    m_nlc_melee_logged = false;
    m_nlc_reveal_until = 0;
    m_nlc_grab_intent = false;
    m_nlc_full_since = 0;
    m_nlc_pounce_ready_at = 0;
    m_nlc_cloak_until = 0;
    m_nlc_roll_flat = SNlcPounceRoll{};
    m_nlc_roll_perch = SNlcPounceRoll{};
    m_nlc_pounce_fail_log = 0;
    m_nlc_perch_since = 0;
    m_nlc_perch_block_until = 0;
    m_nlc_strike_reveal_since = 0;
    m_nlc_strike_reveal_block_until = 0;
    m_nlc_backhit = false;
    m_nlc_backhit_in_grab = false;
    m_nlc_perch_repick_at = 0;
    m_nlc_pounce_hit = false;
    m_nlc_pouncing = false;
    m_nlc_perched_last = 0;
    m_nlc_dodge_active = false;
    m_nlc_s2 = SNlcBs2State{};
    m_nlc_s2.charges = float(m_nlc_p2.dodge_budget);
    m_nlc_dodge_until = m_nlc_dodge_next = m_nlc_dodge_cd = 0;
    m_nlc_dodge_left = 0;
    m_nlc_dodge_prev = 0;
    m_nlc_dodge_wait = 0;
    m_nlc_perch_unseen = 0;
    m_nlc_breath_next = 0;
    m_nlc_backhit_until = 0;
    m_nlc_backhit_target = u16(-1);
    m_nlc_backhit_rest = 0.f;
    m_nlc_flank_side = 0;
    m_nlc_flank_side_until = 0;
    m_nlc_flank_on = false;

    inherited::reinit();
    CControlledActor::reinit();
    // m_visual_default			= cNameVisual();

    if (CCustomMonster::use_simplified_visual())
        return;

    Bones.Reset();

    com_man().ta_fill_data(anim_triple_vampire, "vampire_0", "vampire_1", "vampire_2", TA_EXECUTE_LOOPED, TA_DONT_SKIP_PREPARE,
                           0); // ControlCom::eCapturePath | ControlCom::eCaptureMovement);

    // NLC: pounce (amb_pounce): the only clip with both hands forward, played as the glide; no prepare, no ground state
    if (m_nlc_b.amb_pounce)
        com_man().load_jump_data(0, 0, m_nlc_b.pounce_anim.size() ? m_nlc_b.pounce_anim.c_str() : "stand_attack_1", 0, u32(-1), MonsterMovement::eVelocityParameterRunNormal, 0);

    m_alien_control.reinit();

    state_invisible = false;

    // com_man().add_rotation_jump_data("run_turn_r_0","run_turn_r_1","run_turn_r_0","run_turn_r_1", PI - 0.01f, SControlRotationJumpData::eStopAtOnce |
    // SControlRotationJumpData::eRotateOnce);
    com_man().add_rotation_jump_data("run_turn_l_0", "run_turn_l_1", "run_turn_r_0", "run_turn_r_1", PI_DIV_2);

    // save visual
    m_visual_default = cNameVisual();

    m_vampire_want_value = 0.f;
    m_predator = false;

	//start_invisible_predator();
}

void CAI_Bloodsucker::reload(LPCSTR section)
{
    inherited::reload(section);

    if (!g_Alive())
        return;

    sound().add_deferred(pSettings->r_string(section, "Sound_Vampire_Grasp"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 4, MonsterSound::eBaseChannel, eVampireGrasp, "bip01_head");
    sound().add_deferred(pSettings->r_string(section, "Sound_Vampire_Sucking"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 3, MonsterSound::eBaseChannel, eVampireSucking, "bip01_head");
    sound().add_deferred(pSettings->r_string(section, "Sound_Vampire_Hit"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 2, MonsterSound::eBaseChannel, eVampireHit, "bip01_head");
    sound().add_deferred(pSettings->r_string(section, "Sound_Vampire_StartHunt"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 5, MonsterSound::eBaseChannel, eVampireStartHunt, "bip01_head");
    sound().add_deferred(pSettings->r_string(section, "Sound_Invisibility_Change_State"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eNormalPriority, MonsterSound::eChannelIndependent << 1, eChangeVisibility, "bip01_head");
    sound().add_deferred(pSettings->r_string(section, "Sound_Growl"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority + 6, MonsterSound::eBaseChannel, eGrowl, "bip01_head");
    // NLC: the breathing tell while cloaked (cloak_breath_dist)
    sound().add_deferred(READ_IF_EXISTS(pSettings, r_string, section, "Sound_Cloak_Breath", "monsters\\bloodsucker\\sucker_breath_"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING,
        MonsterSound::eNormalPriority, MonsterSound::eChannelIndependent << 2, eCloakBreath, "bip01_head");
    // NLC: the dodge growl on its own channel (the base-channel growl was cut by the swing sounds)
    sound().add_deferred(pSettings->r_string(section, "Sound_Growl"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eHighPriority,
        MonsterSound::eChannelIndependent << 3, eDodgeGrowl, "bip01_head");
    sound().add_deferred(pSettings->r_string(section, "Sound_Alien"), DEFAULT_SAMPLE_COUNT, SOUND_TYPE_MONSTER_ATTACKING, MonsterSound::eCriticalPriority, u32(MonsterSound::eCaptureAllChannels), eAlien, "bip01_head");
}

void CAI_Bloodsucker::LoadVampirePPEffector(LPCSTR section)
{
    pp_vampire_effector.duality.h = pSettings->r_float(section, "duality_h");
    pp_vampire_effector.duality.v = pSettings->r_float(section, "duality_v");
    pp_vampire_effector.gray = pSettings->r_float(section, "gray");
    pp_vampire_effector.blur = pSettings->r_float(section, "blur");
    pp_vampire_effector.noise.intensity = pSettings->r_float(section, "noise_intensity");
    pp_vampire_effector.noise.grain = pSettings->r_float(section, "noise_grain");
    pp_vampire_effector.noise.fps = pSettings->r_float(section, "noise_fps");
    VERIFY(!fis_zero(pp_vampire_effector.noise.fps));

    sscanf(pSettings->r_string(section, "color_base"), "%f,%f,%f", &pp_vampire_effector.color_base.r, &pp_vampire_effector.color_base.g, &pp_vampire_effector.color_base.b);
    sscanf(pSettings->r_string(section, "color_gray"), "%f,%f,%f", &pp_vampire_effector.color_gray.r, &pp_vampire_effector.color_gray.g, &pp_vampire_effector.color_gray.b);
    sscanf(pSettings->r_string(section, "color_add"), "%f,%f,%f", &pp_vampire_effector.color_add.r, &pp_vampire_effector.color_add.g, &pp_vampire_effector.color_add.b);
}

void CAI_Bloodsucker::BoneCallback(CBoneInstance* B)
{
    CAI_Bloodsucker* this_class = static_cast<CAI_Bloodsucker*>(B->callback_param());

    this_class->Bones.Update(B, Device.dwTimeGlobal);
}

void CAI_Bloodsucker::vfAssignBones()
{
    // Установка callback на кости

    bone_spine = &smart_cast<IKinematics*>(Visual())->LL_GetBoneInstance(smart_cast<IKinematics*>(Visual())->LL_BoneID("bip01_spine"));
    bone_head = &smart_cast<IKinematics*>(Visual())->LL_GetBoneInstance(smart_cast<IKinematics*>(Visual())->LL_BoneID("bip01_head"));
    if (!PPhysicsShell()) //нельзя ставить колбеки, если создан физ шел - у него стоят свои колбеки!!!
    {
        bone_spine->set_callback(bctCustom, BoneCallback, this);
        bone_head->set_callback(bctCustom, BoneCallback, this);
    }

    // Bones settings
    Bones.Reset();
    Bones.AddBone(bone_spine, AXIS_X);
    Bones.AddBone(bone_spine, AXIS_Y);
    Bones.AddBone(bone_head, AXIS_X);
    Bones.AddBone(bone_head, AXIS_Y);
}

//#define MAX_BONE_ANGLE PI_DIV_4

void CAI_Bloodsucker::LookDirection(Fvector to_dir, float bone_turn_speed)
{
    //// получаем вектор направления к источнику звука и его мировые углы
    // float		yaw,pitch;
    // to_dir.getHP(yaw,pitch);

    //// установить параметры вращения по yaw
    // float cur_yaw = -movement().m_body.current.yaw;						// текущий мировой угол монстра
    // float bone_angle;											// угол для боны

    // float dy = _abs(angle_normalize_signed(yaw - cur_yaw));		// дельта, на которую нужно поворачиваться

    // if (angle_difference(cur_yaw,yaw) <= MAX_BONE_ANGLE) {		// bone turn only
    //	bone_angle = dy;
    // } else {													// torso & bone turn
    //	if (movement().IsMoveAlongPathFinished() || !movement().enabled()) movement().m_body.target.yaw = angle_normalize(-yaw);
    //	if (dy / 2 < MAX_BONE_ANGLE) bone_angle = dy / 2;
    //	else bone_angle = MAX_BONE_ANGLE;
    // }

    // bone_angle /= 2;
    // if (from_right(yaw,cur_yaw)) bone_angle *= -1.f;

    // Bones.SetMotion(bone_spine, AXIS_X, bone_angle, bone_turn_speed, 100);
    // Bones.SetMotion(bone_head,	AXIS_X, bone_angle, bone_turn_speed, 100);

    //// установить параметры вращения по pitch
    // clamp(pitch, -MAX_BONE_ANGLE, MAX_BONE_ANGLE);
    // pitch /= 2;

    // Bones.SetMotion(bone_spine, AXIS_Y, pitch, bone_turn_speed, 100);
    // Bones.SetMotion(bone_head,	AXIS_Y, pitch, bone_turn_speed, 100);
}

void CAI_Bloodsucker::ActivateVampireEffector()
{
    Actor()->Cameras().AddCamEffector(xr_new<CVampireCameraEffector>(6.0f, get_head_position(this), get_head_position(Actor())));
    Actor()->Cameras().AddPPEffector(xr_new<CVampirePPEffector>(pp_vampire_effector, 6.0f));
}

bool CAI_Bloodsucker::WantVampire() { return m_vampire_enable && !!fsimilar(m_vampire_want_value, 1.f); }

void CAI_Bloodsucker::SatisfyVampire()
{
    m_vampire_want_value = 0.f;

    float health = conditions().GetHealth();
    health += m_vampire_gain_health;

    health = std::min(health, conditions().GetMaxHealth());
    conditions().health() = health;
}

void CAI_Bloodsucker::CheckSpecParams(u32 spec_params)
{
    if ((spec_params & ASP_CHECK_CORPSE) == ASP_CHECK_CORPSE)
    {
        com_man().seq_run(anim().get_motion_id(eAnimCheckCorpse));
    }

    if ((spec_params & ASP_THREATEN) == ASP_THREATEN)
    {
        anim().SetCurAnim(eAnimThreaten);
        return;
    }

    if ((spec_params & ASP_STAND_SCARED) == ASP_STAND_SCARED)
    {
        anim().SetCurAnim(eAnimLookAround);
        return;
    }
}

BOOL CAI_Bloodsucker::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
        return (FALSE);

    vfAssignBones();

    return (TRUE);
}

float CAI_Bloodsucker::get_full_visibility_radius()
{
    using namespace detail::bloodsucker;
    return m_full_visibility_radius;
}

float CAI_Bloodsucker::get_partial_visibility_radius()
{
    using namespace detail::bloodsucker;
    return m_partial_visibility_radius;
}

TTime CAI_Bloodsucker::get_visibility_state_change_min_delay()
{
    using namespace detail::bloodsucker;
    return m_visibility_state_change_min_delay;
}

CAI_Bloodsucker::visibility_t CAI_Bloodsucker::get_visibility_state() const { return m_force_visibility_state != unset ? m_force_visibility_state : m_visibility_state; }

void CAI_Bloodsucker::set_visibility_state(visibility_t new_state)
{
    if (m_force_visibility_state != unset)
    {
        new_state = m_force_visibility_state;
    }

    if (new_state == unset)
    {
        return;
    }

    if (m_visibility_state == new_state)
    {
        return;
    }

    if (Device.dwTimeGlobal < m_visibility_state_last_changed_time + get_visibility_state_change_min_delay())
    {
        return;
    }

    m_visibility_state_last_changed_time = Device.dwTimeGlobal;

    m_visibility_state = new_state;

    if (m_visibility_state == full_visibility)
    {
        stop_invisible_predator();
    }
    else if (m_visibility_state == partial_visibility)
    {
        start_invisible_predator();
    }
    else if (m_visibility_state == no_visibility)
    {
        start_invisible_predator();
    }
    else
    {
        sound().play(CAI_Bloodsucker::eChangeVisibility);
    }
}

void CAI_Bloodsucker::force_visibility_state(int state)
{
    m_force_visibility_state = (visibility_t)state;
    set_visibility_state((visibility_t)state);
}

void CAI_Bloodsucker::update_invisibility()
{
    if (CCustomMonster::use_simplified_visual())
        return;

    using namespace detail::bloodsucker;

    visibility_t nlc_state = unset; // NLC

    if (!g_Alive())
    {
        set_visibility_state(full_visibility);
    }
    else if (Device.dwTimeGlobal < m_runaway_invisible_time + default_runaway_invisible_time / 6)
    {
        set_visibility_state(partial_visibility);
    }
    else if (Device.dwTimeGlobal < m_runaway_invisible_time + default_runaway_invisible_time)
    {
        set_visibility_state(no_visibility);
    }
    else if (nlc_cloak_override(nlc_state)) // NLC: ambush hold, melee reveal, tactic cloak, lunge radius
    {
        set_visibility_state(nlc_state);
    }
    else if (CEntityAlive const* const enemy = EnemyMan.get_enemy())
    {
        float const dist2enemy = enemy->Position().distance_to(Position());

        if (dist2enemy <= get_full_visibility_radius())
        {
            set_visibility_state(full_visibility);
        }
        else if (dist2enemy <= get_partial_visibility_radius())
        {
            set_visibility_state(partial_visibility);
        }
        else
        {
            set_visibility_state(no_visibility);
        }
    }
    else
    {
        set_visibility_state(full_visibility);
    }
}

void CAI_Bloodsucker::UpdateCL()
{
    nlc_tactic_update(); // NLC: before the visibility rule (forced cloak state, grab roll reset)
    update_invisibility();
    // NLC: fully visible since (strike_reveal_ms tell)
    if (get_visibility_state() == full_visibility)
    {
        if (!m_nlc_full_since)
            m_nlc_full_since = Device.dwTimeGlobal;
    }
    else
        m_nlc_full_since = 0;
    inherited::UpdateCL();
    CControlledActor::frame_update();
    // character_physics_support()->movement()->CollisionEnable(!is_collision_off()); -- that cause crash

    if (g_Alive())
    {
        // update vampire need
        m_vampire_want_value += m_vampire_want_speed * client_update_fdelta();
        clamp(m_vampire_want_value, 0.f, 1.f);
        nlc_pounce_update(); // NLC
        nlc_backhit_update(); // NLC
        nlc_pounce_hit_update(); // NLC
        nlc_p2_frame(); // NLC polish pass: dodge charges, view sweep, enemy fire and noise
        nlc_melee_dodge_update(); // NLC
        nlc_breath_update(); // NLC
    }
}

void CAI_Bloodsucker::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);

    if (!g_Alive())
    {
        setVisible(TRUE);
        if (state_invisible)
        {
            stop_invisible_predator();
        }
    }

    if (m_alien_control.active())
        sound().play(eAlien);
}

void CAI_Bloodsucker::Die(CObject* who)
{
    m_nlc_tac.want = false; // NLC
    m_nlc_tac.force_vis = unset;
    stop_invisible_predator();
    inherited::Die(who);
}

void CAI_Bloodsucker::post_fsm_update()
{
    inherited::post_fsm_update();

    // EMonsterState state = StateMan->get_state_type();
    //
    //  установить агрессивность
    // bool aggressive =	(is_state(state, eStateAttack)) ||
    //					(is_state(state, eStatePanic))	||
    //					(is_state(state, eStateHitted));
}

bool CAI_Bloodsucker::check_start_conditions(ControlCom::EControlType type)
{
    if (type == ControlCom::eControlJump)
    {
        // NLC: stock never jumps; the pounce opens the gate for the duration of its own call (m_nlc_allow_jump)
        return m_nlc_allow_jump && inherited::check_start_conditions(type);
    }

    if (!inherited::check_start_conditions(type))
    {
        return false;
    }

    if (type == ControlCom::eControlRunAttack)
    {
        // NLC: no lunge while a grab from behind is planned; run_attack_decloak lets the lunge start cloaked
        if (m_nlc_grab_intent)
            return false;
        // NLC: no lunge right after a dodge step (the turn finishes first)
        // NLC polish pass: the back-off lunge (the enemy backs straight out of swing range) skips the pause and the tell
        const bool punish = m_nlc_on && Device.dwTimeGlobal < m_nlc_s2.backoff_until;
        if (nlc_dodge_recent() && !punish)
            return false;
        // NLC: no lunge during a siege or at a perched enemy: it cannot reach it (it lunged at once at a perch-strike
        // spot, then stood visible, nlc-3.589.35)
        if (m_nlc_on)
        {
            float h = 0.f;
            if (nlc_siege_active() || nlc_siege_wanted() || (EnemyMan.get_enemy() && nlc_enemy_perched(EnemyMan.get_enemy(), h)))
                return false;
        }
        // NLC polish pass 6: a player who stands gets the lunge without the tell (out of a stalk it ran through the
        // whole lunge band before the 300 ms were over); the lunge reveals it at its start
        const bool still = m_nlc_on && m_nlc_p2.lunge_still_speed > 0.f && EnemyMan.get_enemy() && smart_cast<const CActor*>(EnemyMan.get_enemy()) &&
            m_nlc_s2.enemy_speed < m_nlc_p2.lunge_still_speed;
        if (m_nlc_on && !punish && !still && !nlc_npc_strike_cloaked(EnemyMan.get_enemy()) && !nlc_strike_tell_done())
            return false; // strike_reveal_margin: fully visible for strike_reveal_ms first (the tell)
        if (state_invisible && !m_nlc_b.run_attack_decloak)
            return false;
        // NLC: reveal here, right before the control activates: a visual swap (cloak <-> full) must never happen while
        // the lunge plays (the swap replaces the model and restarts its animations; nlc-3.589.31 crash with the pounce)
        if (m_nlc_on && m_nlc_b.run_attack_decloak)
            nlc_strike_reveal("lunge", false);
        if (m_nlc_on && nlc_evade_debug() && EnemyMan.get_enemy())
            Msg("~ [evade] [%s]: lunge at %.1f m%s", cName().c_str(), EnemyMan.get_enemy()->Position().distance_to(Position()), punish ? " (back-off)" : (still && !nlc_strike_tell_done() ? " (standing target, no tell)" : ""));
        return true;
    }

    return true;
}

void CAI_Bloodsucker::on_activate_control(ControlCom::EControlType type)
{
    inherited::on_activate_control(type);

    if (type == ControlCom::eControlRunAttack && m_nlc_on)
    {
        m_nlc_tac.rolled_grab = false; // NLC: a lunge re-opens the grab roll
        m_nlc_s2.backoff_until = 0;
    }
}

void CAI_Bloodsucker::HitEntityInJump(const CEntity* pEntity)
{
    // NLC: pounce strike, the both-hands clip's hit parameters (as CChimera::HitEntityInJump); once per pounce (the
    // stock jump test and ours, nlc_pounce_hit_update, may both fire)
    if (m_nlc_pounce_hit)
        return;
    m_nlc_pounce_hit = true;
    SAAParam& params = anim().AA_GetParams("stand_attack_1");
    HitEntity(pEntity, params.hit_power, params.impulse, params.impulse_dir);
}

void CAI_Bloodsucker::set_alien_control(bool val) { val ? m_alien_control.activate() : m_alien_control.deactivate(); }

void CAI_Bloodsucker::jump(const Fvector& position, float factor)
{
    com_man().script_jump(position, factor);
    sound().play(MonsterSound::eMonsterSoundAggressive);
}

void CAI_Bloodsucker::predator_start()
{
    if (m_predator)
        return;

    cNameVisual_set(m_visual_predator);
    CDamageManager::reload(*cNameSect(), "damage", pSettings);

    control().animation().restart();

    CParticlesPlayer::StartParticles(invisible_particle_name, Fvector().set(0.0f, 0.1f, 0.0f), ID());
    sound().play(CAI_Bloodsucker::eChangeVisibility);

    m_predator = true;
    // state_invisible				= false;
}

void CAI_Bloodsucker::predator_stop()
{
    if (!m_predator)
    {
        return;
    }

    cNameVisual_set(*m_visual_default);
    character_physics_support()->in_ChangeVisual();

    CDamageManager::reload(*cNameSect(), "damage", pSettings);

    control().animation().restart();

    CParticlesPlayer::StartParticles(invisible_particle_name, Fvector().set(0.0f, 0.1f, 0.0f), ID());
    sound().play(CAI_Bloodsucker::eChangeVisibility);
    m_predator = false;
}

void CAI_Bloodsucker::predator_freeze() { control().animation().freeze(); }

void CAI_Bloodsucker::predator_unfreeze() { control().animation().unfreeze(); }

void CAI_Bloodsucker::move_actor_cam(float angle)
{
    if (Actor()->cam_Active())
    {
        Actor()->cam_Active()->Move(Random.randI(2) ? kRIGHT : kLEFT, angle);
        Actor()->cam_Active()->Move(Random.randI(2) ? kUP : kDOWN, angle);
    }
}

void CAI_Bloodsucker::HitEntity(const CEntity* pEntity, float fDamage, float impulse, Fvector& dir, ALife::EHitType hit_type, bool draw_hit_marks)
{
#pragma todo("KRodin: тут недоперенесено из ЗП, очевидно.")
    // bool is_critical = rand()/(float)RAND_MAX <= m_critical_hit_chance;

    // if ( is_critical )
    //{
    //	impulse *= 10.f;
    // }

    // NLC: a hit from behind may turn into the grab (vampire_backhit_chance)
    fDamage *= nlc_npc_backhit_k(pEntity); // NLC polish pass: a strike into a stalker back
    if (nlc_backhit_try(pEntity, fDamage, impulse, dir, hit_type, draw_hit_marks))
        return;
    inherited::HitEntity(pEntity, fDamage, impulse, dir, hit_type, draw_hit_marks); // NLC: pass the hit type and marks on
}

bool CAI_Bloodsucker::in_solid_state() { return true; }

void CAI_Bloodsucker::Hit(SHit* pHDS)
{
    SHit HDS = *pHDS;
    if (HDS.hit_type != ALife::eHitTypeExplosion && m_visibility_state <= partial_visibility)
    {
        const float k = nlc_cloak_damage_k(pHDS->who); // NLC polish pass 2: by who shoots (stock 0.5)
        HDS.power *= k;
        HDS.impulse *= k;
    }

    if (!collision_hit_off)
    {
        inherited::Hit(&HDS);
    }
}

// its two models have separate clips, so the change must be over before it stiffens
void CAI_Bloodsucker::nlc_on_stiffen()
{
    m_nlc_tac.want = false;
    m_nlc_tac.force_vis = unset;
    stop_invisible_predator();
}

void CAI_Bloodsucker::start_invisible_predator()
{
    if (nlc_cold_stiff()) // NLC
        return;
    state_invisible = true;
    predator_start();
}
void CAI_Bloodsucker::stop_invisible_predator()
{
    state_invisible = false;
    predator_stop();
}

void CAI_Bloodsucker::manual_activate()
{
    state_invisible = true;
    setVisible(FALSE);
}

void CAI_Bloodsucker::manual_deactivate()
{
    state_invisible = false;
    setVisible(TRUE);
}

void CAI_Bloodsucker::renderable_Render(u32 context_id, IRenderable* root)
{
    //--DSR-- HeatVision_start
    //if (m_visibility_state != no_visibility)
        inherited::renderable_Render(context_id, root);
    //--DSR-- HeatVision_end
}

bool CAI_Bloodsucker::done_enough_hits_before_vampire() { return (int)m_hits_before_vampire >= (int)m_sufficient_hits_before_vampire + m_sufficient_hits_before_vampire_random; }

void CAI_Bloodsucker::on_attack_on_run_hit()
{
    // Msg("on_attack_on_run_hit");
    ++m_hits_before_vampire;
}

float CAI_Bloodsucker::GetTransparency()
{
    if (m_visibility_state == no_visibility)
    {
        return 1.0f;
    }
    else
    {
        return 0.0f;
    }
}

#ifdef DEBUG
CBaseMonster::SDebugInfo CAI_Bloodsucker::show_debug_info()
{
    CBaseMonster::SDebugInfo info = inherited::show_debug_info();
    if (!info.active)
        return CBaseMonster::SDebugInfo();

    string128 text;
    xr_sprintf(text, "Vampire Want Value = [%f] Speed = [%f]", m_vampire_want_value, m_vampire_want_speed);
    DBG().text(this).add_item(text, info.x, info.y += info.delta_y, info.color);
    DBG().text(this).add_item("---------------------------------------", info.x, info.y += info.delta_y, info.delimiter_color);

    return CBaseMonster::SDebugInfo();
}

#ifdef DEBUG
void CAI_Bloodsucker::debug_on_key(int key)
{
    switch (key)
    {
    case DIK_MINUS:
        Actor()->cam_Active()->Move(Random.randI(2) ? kRIGHT : kLEFT, PI_DIV_2);
        // set_alien_control(true);
        break;
    case DIK_EQUALS:
        Actor()->cam_Active()->Move(Random.randI(2) ? kUP : kDOWN, PI_DIV_2);
        // set_alien_control(false);
        break;
    }
}
#endif //_DEBUG

#endif // DEBUG

// NLC: per-object ability factors (docs/ALIFE_TACTICS_DESIGN.md 8); the vampire ones only exist when Vampire_On
bool CAI_Bloodsucker::nlc_ability(LPCSTR name, float k, float* cur)
{
    if (m_vampire_enable)
    {
        if (nlc_abil(name, "vampire_delay", m_vampire_min_delay, k, cur))
            return true;
        if (nlc_abil(name, "vampire_wound", m_vampire_wound, k, cur))
            return true;
    }
    if (nlc_abil(name, "vis_full", m_full_visibility_radius, k, cur))
        return true;
    if (nlc_abil(name, "vis_partial", m_partial_visibility_radius, k, cur))
        return true;
    return false;
}
