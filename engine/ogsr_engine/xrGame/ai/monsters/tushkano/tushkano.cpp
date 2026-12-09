#include "stdafx.h"
#include "tushkano.h"
#include "tushkano_state_manager.h"
#include "../monster_velocity_space.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../control_manager_custom.h"
#include "../control_path_builder.h"
#include "../control_manager.h"
#include "../control_movement.h"
#include "../control_direction.h"
#include "../monster_home.h"
#include "../state_manager.h"
#include "../state_defs.h"
#include "../../../actor.h"
#include "../../../ai_space.h"
#include "../../../ai_object_location.h"
#include "../../../movement_manager.h"
#include "../../../detail_path_manager.h"
#include "../../../sound_player.h"
#include "../../../restricted_object.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"
#include "level_graph.h"

// NLC: the last lunge target and time over all tushkanos: a pack does not lunge at one target in the same moment
static u16 s_nlc_last_hop_target = u16(-1);
static u32 s_nlc_last_hop_time = 0;

CTushkano::CTushkano()
{
    StateMan = xr_new<CStateManagerTushkano>(this);
    // NLC: added before control().load() so the jump_* keys are read (docs/TUSHKANO_JUMP_DESIGN.md)
    com_man().add_ability(ControlCom::eControlJump);
    // NLC: the jump-turn clips (E12); without rotation data (nlc_rot_jump off, rats) check_rotation_jump returns at once
    com_man().add_ability(ControlCom::eControlRotationJump);

    CControlled::init_external(this);
}

CTushkano::~CTushkano() { xr_delete(StateMan); }

void CTushkano::Load(LPCSTR section)
{
    inherited::Load(section);

    anim().accel_load(section);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRun);

    // NLC hop: glide clip only (no prepare, no landing clip; the landing ends the jump), docs/TUSHKANO_JUMP_DESIGN.md
    com_man().load_jump_data(0, 0, "stand_run_attack_0", 0, u32(-1), u32(-1), 0);
    m_nlc_hop_enabled = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_hop_enabled", false);
    m_nlc_jump_hit_power = READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_hit_power", 0.08f);
    m_nlc_jump_impulse = READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_impulse", 30.f);
    m_nlc_jump_hit_min_rel = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_hit_min_rel", 0.f), 0.f, 0.95f);
    m_nlc_jump_hit_yaw = deg2rad(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_hit_yaw", 30.f), 10.f, 90.f));
    m_nlc_jump_hit_pitch = deg2rad(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_hit_pitch", 30.f), 10.f, 90.f));
    // D9: per-lunge height variety (a lower factor is a longer, higher flight); x <= 0 keeps jump_factor
    m_nlc_jump_factor_rand = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_jump_factor_rand", Fvector2().set(0.f, 0.f));
    if (m_nlc_jump_factor_rand.x > 0.f)
    {
        m_nlc_jump_factor_rand.x = std::clamp(m_nlc_jump_factor_rand.x, 0.5f, 1.5f);
        m_nlc_jump_factor_rand.y = std::clamp(m_nlc_jump_factor_rand.y, m_nlc_jump_factor_rand.x, 1.5f);
    }
    m_nlc_hop_max_dist = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_hop_max_dist", 0.f), 0.f);
    m_nlc_jump_delay = READ_IF_EXISTS(pSettings, r_u32, section, "jump_delay", 3000);
    m_nlc_hop_extra_delay = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_hop_extra_delay", Fvector2().set(0.f, 0.f));
    if (m_nlc_hop_extra_delay.x < 0.f)
        m_nlc_hop_extra_delay.x = 0.f;
    if (m_nlc_hop_extra_delay.y < m_nlc_hop_extra_delay.x)
        m_nlc_hop_extra_delay.y = m_nlc_hop_extra_delay.x;
    m_nlc_hop_after_bite_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_hop_after_bite_ms", 0);
    m_nlc_wounded_hop = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_wounded_hop", false);
    m_nlc_jump_wounded_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_wounded_k", 1.f), 0.f, 2.f);

    // NLC snake approach (E9): the weave moved to CBaseMonster (base_monster_snake.cpp); the lunge hold stays here
    m_nlc_snake_hold = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_snake_hold", 0.f), 0.f, 3.f);

    // NLC stride hop (E10)
    m_nlc_stride_chance = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_stride_hop_chance", 0.f), 0.f, 1.f);
    m_nlc_stride_speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_stride_hop_speed", 1.3f), 0.5f, 3.f);
    m_nlc_stride_interval = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_stride_hop_interval", Fvector2().set(2500.f, 6000.f));
    if (m_nlc_stride_interval.x < 500.f)
        m_nlc_stride_interval.x = 500.f;
    if (m_nlc_stride_interval.y < m_nlc_stride_interval.x)
        m_nlc_stride_interval.y = m_nlc_stride_interval.x;
    m_nlc_stride_min_dist = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_stride_hop_min_dist", 4.f), 0.f);
    m_nlc_stride_clip = READ_IF_EXISTS(pSettings, r_string, section, "nlc_stride_hop_clip", "stand_ran_dmg_");
    m_nlc_stride_cut = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_stride_hop_cut", 1.f), 0.5f, 1.f);
    m_nlc_stride_blend_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_stride_blend_k", 1.f), 1.f, 10.f);

    // NLC rotation jump (E12)
    m_nlc_rot_jump_max_dist = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_rot_jump_max_dist", 4.f), 0.f);

    nlc_load_anims(section);

#ifdef DEBUG
    anim().accel_chain_test();
#endif

    PostLoad(section);
}

// NLC: the clip registrations. The optional sets (damaged, extra, stride, jump turn) are guarded by their key and by
// the clips existing in this visual: rats share the class and their rat_anm lacks or has fx-only versions of them
// (AddAnim R_ASSERTs "No animation" for a prefix without a cycle).
void CTushkano::nlc_load_anims(LPCSTR section)
{
    IKinematicsAnimated* skel = smart_cast<IKinematicsAnimated*>(Visual());
    auto has_cycle = [&](LPCSTR name) -> bool { return skel && skel->ID_Cycle_Safe(name).valid(); };
    auto has_fx = [&](LPCSTR name) -> bool { return skel && skel->ID_FX_Safe(name).valid(); };

    // E11: side hit flinches (stand_fx_f/b/l/r), as the snork's; all four or none
    const bool extra = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_extra_anims", false);
    const bool fx = extra && has_fx("stand_fx_f") && has_fx("stand_fx_b") && has_fx("stand_fx_l") && has_fx("stand_fx_r");
    LPCSTR ff = fx ? "stand_fx_f" : nullptr;
    LPCSTR fb = fx ? "stand_fx_b" : nullptr;
    LPCSTR fl = fx ? "stand_fx_l" : nullptr;
    LPCSTR fr = fx ? "stand_fx_r" : nullptr;
    if (extra && !fx)
        Msg("~ [tushkano_anim] [%s]: no stand_fx_* clips, hit flinches off", cName().c_str());

    SVelocityParam& velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam& velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam& velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
    SVelocityParam& velocity_run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
    SVelocityParam& velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
    SVelocityParam& velocity_run_dmg = move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);

    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND, ff, fb, fl, fr);
    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_left_", -1, &velocity_turn, PS_STAND, ff, fb, fl, fr);
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_right_", -1, &velocity_turn, PS_STAND, ff, fb, fl, fr);
    anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND, ff, fb, fl, fr);
    anim().AddAnim(eAnimRun, "stand_run_", -1, &velocity_run, PS_STAND, ff, fb, fl, fr);
    anim().AddAnim(eAnimAttack, "stand_attack_", -1, &velocity_turn, PS_STAND, ff, fb, fl, fr);

    // E6: the wounded set (stand_ran_dmg_: the clip's own typo; the old commented line said stand_run_dmg_)
    if (READ_IF_EXISTS(pSettings, r_bool, section, "nlc_damaged_anims", false))
    {
        const bool run_dmg = has_cycle("stand_ran_dmg_0");
        const bool walk_dmg = has_cycle("stand_walk_fwd_dmg_0");
        const bool idle_dmg = has_cycle("stand_idle_dmg_0");
        if (run_dmg)
        {
            anim().AddAnim(eAnimRunDamaged, "stand_ran_dmg_", -1, &velocity_run_dmg, PS_STAND, ff, fb, fl, fr);
            anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);
        }
        if (walk_dmg)
        {
            anim().AddAnim(eAnimWalkDamaged, "stand_walk_fwd_dmg_", -1, &velocity_walk_dmg, PS_STAND, ff, fb, fl, fr);
            anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
        }
        if (idle_dmg)
        {
            anim().AddAnim(eAnimStandDamaged, "stand_idle_dmg_", -1, &velocity_none, PS_STAND, ff, fb, fl, fr);
            anim().AddReplacedAnim(&m_bDamaged, eAnimStandIdle, eAnimStandDamaged);
        }
        if (run_dmg && walk_dmg)
            anim().accel_chain_add(eAnimWalkDamaged, eAnimRunDamaged);
        if (!run_dmg || !walk_dmg || !idle_dmg)
            Msg("~ [tushkano_anim] [%s]: damaged clips missing (run %d, walk %d, idle %d), those stay normal", cName().c_str(), run_dmg, walk_dmg, idle_dmg);
    }

    // E13: eating, corpse check, look-around (the states already ask for them; without the clips they played idle)
    bool eat = false, look = false;
    m_nlc_check_corpse = false;
    if (extra)
    {
        eat = has_cycle("stand_eat_0");
        look = has_cycle("stand_look_around_0");
        if (eat)
            anim().AddAnim(eAnimEat, "stand_eat_", -1, &velocity_none, PS_STAND, ff, fb, fl, fr);
        m_nlc_check_corpse = has_cycle("stand_check_corpse_0");
        if (m_nlc_check_corpse)
            anim().AddAnim(eAnimCheckCorpse, "stand_check_corpse_", -1, &velocity_none, PS_STAND, ff, fb, fl, fr);
        if (look)
            anim().AddAnim(eAnimLookAround, "stand_look_around_", -1, &velocity_none, PS_STAND, ff, fb, fl, fr);
    }

    // E10, D3: the stride hop as a separate anim id (not in an accel chain, so its speed is only ours); the clip is
    // nlc_stride_hop_clip (the AOM glide stand_run_attack_ in the ltx, the wounded leap stand_ran_dmg_ by default)
    m_nlc_stride_enabled = false;
    if (m_nlc_stride_chance > 0.f)
    {
        string128 clip0;
        xr_sprintf(clip0, "%s0", m_nlc_stride_clip.c_str());
        const MotionID m = skel ? skel->ID_Cycle_Safe(clip0) : MotionID();
        if (m.valid())
        {
            anim().AddAnim(eAnimMiscAction_00, m_nlc_stride_clip.c_str(), 0, &velocity_run, PS_STAND, ff, fb, fl, fr);
            m_nlc_stride_len = skel->get_animation_length(m) / m_nlc_stride_speed;
            m_nlc_stride_enabled = true;
        }
        else
            Msg("~ [tushkano_anim] [%s]: no %s cycle, stride hop off", cName().c_str(), clip0);

        // D7 diagnostics, once per game: the motion-def blend rates (per second) behind the stride-to-run transition
        static bool rates_logged = false;
        if (m_nlc_stride_enabled && !rates_logged && skel)
        {
            rates_logged = true;
            const LPCSTR names[] = {clip0, "stand_run_0", "stand_run_1"};
            for (LPCSTR name : names)
            {
                const MotionID id = skel->ID_Cycle_Safe(name);
                if (const CMotionDef* def = id.valid() ? skel->LL_GetMotionDef(id) : nullptr)
                    Msg("~ [tushkano_anim] %s: accrue %.2f, falloff %.2f, speed %.2f", name, def->Accrue(), def->Falloff(), def->Speed());
            }
        }
    }

    // E12: hop turn when the enemy is behind (boar pattern: one clip per side, stop at once, rotate once)
    m_nlc_rot_jump = false;
    if (READ_IF_EXISTS(pSettings, r_bool, section, "nlc_rot_jump", false))
    {
        if (has_cycle("stand_jump_turn_left_0") && has_cycle("stand_jump_turn_right_0"))
        {
            m_nlc_rot_jump = true; // the data is added in reinit: CControlManagerCustom::reinit clears it on every spawn
        }
        else
            Msg("~ [tushkano_anim] [%s]: no stand_jump_turn_* cycles, hop turn off", cName().c_str());
    }

    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_SIT_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_LIE_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    anim().LinkAction(ACT_WALK_BKWD, eAnimWalkFwd);
    anim().LinkAction(ACT_RUN, eAnimRun);
    anim().LinkAction(ACT_EAT, eat ? eAnimEat : eAnimStandIdle);
    anim().LinkAction(ACT_SLEEP, eAnimStandIdle);
    anim().LinkAction(ACT_REST, eAnimStandIdle);
    anim().LinkAction(ACT_DRAG, eAnimStandIdle);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);
    anim().LinkAction(ACT_STEAL, eAnimStandIdle);
    anim().LinkAction(ACT_LOOK_AROUND, look ? eAnimLookAround : eAnimStandIdle);
}

void CTushkano::reinit()
{
    inherited::reinit();
    // NLC E12 (boar pattern, boar.cpp reinit): with eStopAtOnce the jump turns straight to the enemy, the angle is unused
    if (m_nlc_rot_jump && !CCustomMonster::use_simplified_visual())
        com_man().add_rotation_jump_data("stand_jump_turn_left_0", nullptr, "stand_jump_turn_right_0", nullptr, PI - PI_DIV_6,
                                         SControlRotationJumpData::eStopAtOnce | SControlRotationJumpData::eRotateOnce);
    m_nlc_allow_hop = false;
    m_nlc_next_jump_check = 0;
    m_nlc_hop_kind = eNlcHopNone;
    m_nlc_hop_hit = false;
    m_nlc_was_jumping = false;
    m_nlc_hop_start = 0;
    m_nlc_hop_block_until = 0;
    m_nlc_hop_end_time = 0;
    m_nlc_aom_bite_time = 0;
    m_nlc_stride_active = false;
    m_nlc_stride_until = 0;
    m_nlc_stride_next_roll = 0;
    m_nlc_stride_blend_until = 0;
}

// D8: a tushkano whose UpdateCL stops (far away, out of view) still drops an overdue stride here
void CTushkano::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);
    if (m_nlc_stride_active && Device.dwTimeGlobal >= m_nlc_stride_until + 250)
        nlc_update_stride();
}

void CTushkano::UpdateCL()
{
    inherited::UpdateCL();
    nlc_update_hop();
    nlc_update_stride();
}

LPCSTR CTushkano::nlc_hop_kind_name(u8 kind)
{
    switch (kind)
    {
    case eNlcHopLunge: return "lunge";
    case eNlcHopPerch: return "perch";
    case eNlcHopWounded: return "wounded";
    default: return "other";
    }
}

void CTushkano::nlc_hop_begin(u8 kind)
{
    m_nlc_hop_kind = kind;
    m_nlc_hop_hit = false;
    m_nlc_hit_probe.valid = false;
    m_nlc_hop_start = Device.dwTimeGlobal;
    sound().play(MonsterSound::eMonsterSoundThreaten); // a cue: the hit comes only at the end of the flight (E2)
}

// NLC: the start and the end of every jump, whoever started it (lunge, wounded lunge, the siege's perch jump-up)
void CTushkano::nlc_update_hop()
{
    const bool jumping = g_Alive() && com_man().is_jumping();
    const u32 now = Device.dwTimeGlobal;
    if (jumping && !m_nlc_was_jumping)
    {
        if (m_nlc_hop_kind == eNlcHopNone) // not from nlc_try_jump: the gate opens otherwise only for the siege
        {
            nlc_hop_begin(eNlcHopPerch);
            const CEntityAlive* enemy = EnemyMan.get_enemy();
            Msg("~ [tushkano_hop] [%s]: perch jump at %.2f m, %.2f m up", cName().c_str(), enemy ? enemy->Position().distance_to(Position()) : -1.f,
                enemy ? enemy->Position().y - Position().y : 0.f);
        }
    }
    else if (!jumping && m_nlc_was_jumping)
    {
        const CEntityAlive* enemy = EnemyMan.get_enemy();
        string128 probe{};
        if (!m_nlc_hop_hit)
        {
            if (m_nlc_hit_probe.valid)
                xr_sprintf(probe, "; last test %.2f m, yaw %.0f / %.0f, pitch %.0f / %.0f deg", m_nlc_hit_probe.dist, rad2deg(m_nlc_hit_probe.dyaw),
                           rad2deg(m_nlc_jump_hit_yaw), rad2deg(m_nlc_hit_probe.dpitch), rad2deg(m_nlc_jump_hit_pitch));
            else
                xr_strcpy(probe, "; no test in the window");
        }
        // factor -1: the stock jump_factor (perch jump-up, or no nlc_jump_factor_rand)
        Msg("~ [tushkano_hop] [%s]: end (%s, factor %.2f): hit %s, flight %u ms, landed %.2f m from the enemy%s", cName().c_str(), nlc_hop_kind_name(m_nlc_hop_kind),
            (m_nlc_hop_kind == eNlcHopPerch || m_nlc_jump_factor_rand.x <= 0.f) ? -1.f : m_nlc_jump_factor_cur, m_nlc_hop_hit ? "yes" : "no", now - m_nlc_hop_start, enemy ? enemy->Position().distance_to(Position()) : -1.f, probe);
        m_nlc_hop_kind = eNlcHopNone;
        m_nlc_hop_end_time = now;
    }
    else if (!jumping && (m_nlc_hop_kind == eNlcHopLunge || m_nlc_hop_kind == eNlcHopWounded) && now > m_nlc_hop_start + 1500)
    {
        // an accepted lunge that never took off: drop its kind, or a later perch jump-up would take the lunge factor
        Msg("~ [tushkano_hop] [%s]: %s never took off", cName().c_str(), nlc_hop_kind_name(m_nlc_hop_kind));
        m_nlc_hop_kind = eNlcHopNone;
    }
    m_nlc_was_jumping = jumping;
}

void CTushkano::HitEntityInJump(const CEntity* pEntity)
{
    Fvector dir;
    dir.set(0.f, 0.3f, 0.7f); // PP's run-attack direction
    const float k = (m_nlc_hop_kind == eNlcHopWounded) ? m_nlc_jump_wounded_k : 1.f;
    HitEntity(pEntity, m_nlc_jump_hit_power * k, m_nlc_jump_impulse * k, dir);
    m_nlc_hop_hit = true;
    Msg("~ [tushkano_hop] [%s]: %s hit, power %.3f", cName().c_str(), nlc_hop_kind_name(m_nlc_hop_kind), m_nlc_jump_hit_power * k);
}

// NLC: an attacking tushkano lunges at its enemy within nlc_hop_max_dist (jump_* keys give the band, jump_delay the
// cooldown); not during an AOM bite or right after one, not during the stride hop
void CTushkano::nlc_try_jump()
{
    if (!m_nlc_hop_enabled)
        return;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_next_jump_check)
        return;
    m_nlc_next_jump_check = now + 250;
    if (now < m_nlc_hop_block_until)
        return;
    if (anim().has_override_animation()) // an AOM bite, the stride hop or a siege turn plays
        return;
    if (nlc_siege_active()) // a perched enemy: the siege's perch jump-up (E4) owns the jump then
        return;
    if (m_nlc_aom_bite_time && now < m_nlc_aom_bite_time + m_nlc_hop_after_bite_ms)
        return;

    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || !enemy->g_Alive() || !EnemyMan.see_enemy_now())
        return;
    const float dist = enemy->Position().distance_to(Position());
    if (m_nlc_hop_max_dist > 0.f && dist > m_nlc_hop_max_dist)
        return; // the band (jump_max_distance) is wider for the perch jump-up
    if (enemy->ID() == s_nlc_last_hop_target && now < s_nlc_last_hop_time + 600)
        return;
    // D10: no lunge while a weave swings wide of its line: the curve runs out first (a stale weave does not hold;
    // one weave holds 1.5 s at most, so a tushkano stuck wide of the line still lunges)
    SNlcSnake& sn = m_nlc_snake;
    if (m_nlc_snake_hold > 0.f && sn.active && now < sn.last_call + 500 && _abs(sn.lateral) > m_nlc_snake_hold)
    {
        if (!sn.hold_logged)
        {
            sn.hold_logged = true;
            sn.hold_since = now;
            if (m_nlc_snake_log) Msg("~ [snake] [%s]: lunge held at %.1f m (%.2f m off the line)", cName().c_str(), dist, _abs(sn.lateral));
        }
        if (now < sn.hold_since + 1500)
            return;
    }

    const bool wounded = m_bDamaged && m_nlc_wounded_hop;
    if (m_nlc_jump_factor_rand.x > 0.f)
        m_nlc_jump_factor_cur = ::Random.randF(m_nlc_jump_factor_rand.x, m_nlc_jump_factor_rand.y);
    m_nlc_allow_hop = true;
    const bool hopped = com_man().jump_if_possible(enemy->Position(), const_cast<CEntityAlive*>(enemy), false, true, true);
    m_nlc_allow_hop = false;

    if (hopped)
    {
        nlc_hop_begin(wounded ? eNlcHopWounded : eNlcHopLunge);
        s_nlc_last_hop_target = enemy->ID();
        s_nlc_last_hop_time = now;
        // jitter on top of jump_delay (CControlJump's own cooldown): the delay is 1/3 for an aggressive (wounded) jump
        const u32 base = wounded ? m_nlc_jump_delay / 3 : m_nlc_jump_delay;
        const float jitter = ::Random.randF(m_nlc_hop_extra_delay.x, m_nlc_hop_extra_delay.y) * (wounded ? (1.f / 3.f) : 1.f);
        m_nlc_hop_block_until = now + base + u32(jitter);
        Msg("~ [tushkano_hop] [%s]: %s at %.2f m", cName().c_str(), nlc_hop_kind_name(m_nlc_hop_kind), dist);
    }
}

bool CTushkano::can_use_agressive_jump(const CObject*)
{
    // only for nlc_try_jump's own call: the perch jump-up keeps the normal band and cooldown
    return m_nlc_allow_hop && m_nlc_wounded_hop && m_bDamaged;
}

bool CTushkano::check_start_conditions(ControlCom::EControlType type)
{
    if (type == ControlCom::eControlJump)
        return (m_nlc_allow_hop || nlc_siege_jump_call()) && inherited::check_start_conditions(type);

    if (type == ControlCom::eControlRotationJump)
    {
        if (!m_nlc_rot_jump)
            return false;
        if (com_man().is_jumping() || anim().has_override_animation())
            return false;
        if (inherited::check_start_conditions(type))
            return true; // the stock attack run states
        // NLC: also in AOM, but not while it circles out after a pass or a hop (the enemy is behind on purpose then),
        // and only for a close enemy (the player got behind it)
        if (!StateMan->check_control_start_conditions(type))
            return false;
        if (!is_state(StateMan->get_state_type(), eStateAttack_Attack_On_Run))
            return false;
        const u32 now = Device.dwTimeGlobal;
        if ((m_nlc_aom_bite_time && now < m_nlc_aom_bite_time + 2500) || (m_nlc_hop_end_time && now < m_nlc_hop_end_time + 2500))
            return false;
        const CEntityAlive* enemy = EnemyMan.get_enemy();
        return enemy && enemy->Position().distance_to(Position()) <= m_nlc_rot_jump_max_dist;
    }
    return inherited::check_start_conditions(type);
}

// E3, D4: the jump glide and the stride hop play the AOM bite clip; its attack-param hit belongs to the AOM bite only.
// The override id tells them apart (the AOM bite sets eAnimAttackOnRunLeft/Right, the stride eAnimMiscAction_00)
bool CTushkano::nlc_anim_hit_blocked()
{
    return inherited::nlc_anim_hit_blocked() || com_man().is_jumping() || (m_nlc_stride_active && anim().get_override_animation() == eAnimMiscAction_00);
}

// D9: only the lunge's own jumps (the geometry check while nlc_try_jump asks, then the launch); the perch jump-up keeps jump_factor
float CTushkano::nlc_jump_factor(float base) const
{
    if (m_nlc_jump_factor_rand.x <= 0.f || m_nlc_jump_factor_cur <= 0.f)
        return inherited::nlc_jump_factor(base);
    if (m_nlc_allow_hop || m_nlc_hop_kind == eNlcHopLunge || m_nlc_hop_kind == eNlcHopWounded)
        return m_nlc_jump_factor_cur;
    return inherited::nlc_jump_factor(base);
}

void CTushkano::nlc_jump_hit_probe(float dist, float dyaw, float dpitch)
{
    m_nlc_hit_probe.valid = true;
    m_nlc_hit_probe.dist = dist;
    m_nlc_hit_probe.dyaw = dyaw;
    m_nlc_hit_probe.dpitch = dpitch;
}

void CTushkano::on_attack_on_run_hit()
{
    inherited::on_attack_on_run_hit();
    m_nlc_aom_bite_time = Device.dwTimeGlobal;
}

// NLC E10, D3: now and then one sped-up leap (nlc_stride_hop_clip) while running at the enemy (any enemy)
void CTushkano::nlc_update_stride()
{
    const u32 now = Device.dwTimeGlobal;
    if (m_nlc_stride_active)
    {
        const bool ours = anim().get_override_animation() == eAnimMiscAction_00;
        LPCSTR why = nullptr;
        if (!ours)
            why = "replaced";
        else if (!g_Alive())
            why = "dead";
        else if (com_man().is_jumping())
            why = "jump";
        else if (now >= m_nlc_stride_until)
            why = "end";
        if (why)
        {
            if (ours)
                anim().clear_override_animation();
            m_nlc_stride_active = false;
            // D7: the clip that follows (the run) blends in faster; only after a normal end
            if (ours && now >= m_nlc_stride_until && m_nlc_stride_blend_k > 1.f)
                m_nlc_stride_blend_until = now + 300;
            Msg("~ [tushkano_stride] [%s]: cleared (%s)", cName().c_str(), why);
        }
        return;
    }
    if (!m_nlc_stride_enabled || !g_Alive() || now < m_nlc_stride_next_roll)
        return;
    m_nlc_stride_next_roll = now + u32(::Random.randF(m_nlc_stride_interval.x, m_nlc_stride_interval.y));

    if (m_bDamaged || is_under_control() || nlc_siege_active() || com_man().is_jumping() || anim().has_override_animation() || com_man().seq_active())
        return;
    // T3: no leap during a weave: the clip runs straight while the body turns (it slid sideways in the air); strides stay on
    // straight runs and after the weave
    if (m_nlc_snake.active)
        return;
    if (!is_state(StateMan->get_state_type(), eStateAttack))
        return;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || !enemy->g_Alive())
        return;
    const float d = enemy->Position().distance_to(Position());
    const float run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal).velocity.linear;
    // the leap must end before the AOM bite window (about 2-3 m): it blocks bites while it plays
    if (d < m_nlc_stride_min_dist + m_nlc_stride_len * run)
        return;
    if (!control().path_builder().is_moving_on_path() || control().movement().velocity_current() < run * 0.7f)
        return;
    if (::Random.randF() >= m_nlc_stride_chance)
        return;

    anim().set_override_animation(eAnimMiscAction_00, 0);
    m_nlc_stride_active = true;
    m_nlc_stride_until = now + std::min(u32(m_nlc_stride_len * m_nlc_stride_cut * 1000.f), 1000u);
    Msg("~ [tushkano_stride] [%s]: hop at %.1f m from [%s], speed %.2f", cName().c_str(), d, enemy->cName().c_str(), m_nlc_stride_speed);
}

// W6: the run speed factor at x along a weave amp * sin(pi x / len) * sin(2 pi x / wave): the path's length per metre of
// progress, sqrt(1 + y'^2), times nlc_snake_speed_match, capped at x1.4; 1 on the straight parts, most where it cuts across
float CTushkano::nlc_next_blend_k()
{
    if (!m_nlc_stride_blend_until)
        return 0.f;
    const bool live = Device.dwTimeGlobal < m_nlc_stride_blend_until && !anim().has_override_animation();
    m_nlc_stride_blend_until = 0; // once: the first clip started after the stride, or none
    return live ? m_nlc_stride_blend_k : 0.f;
}

float CTushkano::nlc_override_anim_speed_k()
{
    return (m_nlc_stride_active && anim().get_override_animation() == eAnimMiscAction_00) ? m_nlc_stride_speed : 0.f;
}

void CTushkano::CheckSpecParams(u32 spec_params)
{
    // NLC E13: the stock corpse sniff (dog pattern), only when the clip was registered
    if (m_nlc_check_corpse && (spec_params & ASP_CHECK_CORPSE) == ASP_CHECK_CORPSE) // get_motion_id needs a registered clip
        com_man().seq_run(anim().get_motion_id(eAnimCheckCorpse));
}
