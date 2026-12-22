#include "stdafx.h"
#include "chimera.h"
#include "chimera_state_manager.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"
#include "../../../detail_path_manager.h"
#include "../monster_velocity_space.h"
#include "../../../level.h"
//#include "../../../PhysicsShell.h"
#include "../../../sound_player.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../control_path_builder_base.h"
#include "../../../ai_space.h"
#include "../../../movement_manager.h"
#include "../../../restricted_object.h"
#include "level_graph.h"

CChimera::CChimera()
{
    StateMan = xr_new<CStateManagerChimera>(this);
    com_man().add_ability(ControlCom::eControlJump);
}

CChimera::~CChimera() { xr_delete(StateMan); }

void CChimera::Load(LPCSTR section)
{
    inherited::Load(section);

    anim().accel_load(section);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRun);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRunTurnLeft);
    anim().accel_chain_add(eAnimWalkFwd, eAnimRunTurnRight);
    anim().accel_chain_add(eAnimWalkDamaged, eAnimRunDamaged);

    anim().AddReplacedAnim(&m_bDamaged, eAnimRun, eAnimRunDamaged);
    anim().AddReplacedAnim(&m_bDamaged, eAnimWalkFwd, eAnimWalkDamaged);
    anim().AddReplacedAnim(&m_bRunTurnLeft, eAnimRun, eAnimRunTurnLeft);
    anim().AddReplacedAnim(&m_bRunTurnRight, eAnimRun, eAnimRunTurnRight);

    SVelocityParam& velocity_none = move().get_velocity(MonsterMovement::eVelocityParameterIdle);
    SVelocityParam& velocity_turn = move().get_velocity(MonsterMovement::eVelocityParameterStand);
    SVelocityParam& velocity_walk = move().get_velocity(MonsterMovement::eVelocityParameterWalkNormal);
    SVelocityParam& velocity_run = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
    SVelocityParam& velocity_walk_dmg = move().get_velocity(MonsterMovement::eVelocityParameterWalkDamaged);
    SVelocityParam& velocity_run_dmg = move().get_velocity(MonsterMovement::eVelocityParameterRunDamaged);
    SVelocityParam& velocity_steal = move().get_velocity(MonsterMovement::eVelocityParameterSteal);

    bool use_cop_anims = READ_IF_EXISTS(pSettings, r_bool, section, "use_cop_anims", false);
    if (use_cop_anims)
    {
        m_velocity_rotate.Load(section, "Velocity_Rotate");
        m_velocity_jump_start.Load(section, "Velocity_JumpStart");
    }
    else
    {
        m_velocity_rotate.Load(section, "Velocity_Stand");
        m_velocity_jump_start.Load(section, "Velocity_JumpGround");
    }

    anim().AddAnim(eAnimStandIdle, "stand_idle_", -1, &velocity_none, PS_STAND);

    //@

    IKinematicsAnimated* KA = smart_cast<IKinematicsAnimated*>(Visual());
    MotionID idle_motion_id1 = KA->LL_MotionID("stand_idle_0");
    MotionID idle_motion_id2 = KA->LL_MotionID("stand_idle_1");

    if (use_cop_anims)
    {
        anim().AddAnim(eAnimWalkFwd, "stand_walk_", -1, &velocity_walk, PS_STAND);
        anim().AddAnim(eAnimFastStandTurnLeft, "stand_run_turn_90_ls_", -1, &m_velocity_rotate, PS_STAND);
        anim().AddAnim(eAnimFastStandTurnRight, "stand_run_turn_90_rs_", -1, &m_velocity_rotate, PS_STAND);
        anim().AddAnim(eAnimWalkDamaged, "stand_walk_dmg_", -1, &velocity_walk_dmg, PS_STAND);
        anim().AddAnim(eAnimSteal, "stand_walk_", -1, &velocity_steal, PS_STAND);
        anim().AddAnim(eAnimPrepareAttack, "stand_agressive_idle_", -1, &velocity_none, PS_STAND);
        anim().AddAnim(eAnimRunTurnLeft, "stand_run_turn_ls_", -1, &velocity_run, PS_STAND);
        anim().AddAnim(eAnimRunTurnRight, "stand_run_turn_rs_", -1, &velocity_run, PS_STAND);
    }
    else
    {
        anim().AddAnim(eAnimWalkFwd, "stand_walk_fwd_", -1, &velocity_walk, PS_STAND);
        anim().AddAnim(eAnimFastStandTurnLeft, "stand_turn_ls_", -1, &m_velocity_rotate, PS_STAND);
        anim().AddAnim(eAnimFastStandTurnRight, "stand_turn_ls_", -1, &m_velocity_rotate, PS_STAND);
        anim().AddAnim(eAnimWalkDamaged, "stand_walk_fwd_dmg_", -1, &velocity_walk_dmg, PS_STAND);
        anim().AddAnim(eAnimSteal, "stand_steal_", -1, &velocity_steal, PS_STAND);
        anim().AddAnim(eAnimPrepareAttack, "stand_idle_", -1, &velocity_none, PS_STAND);
        anim().AddAnim(eAnimRunTurnLeft, "stand_run_fwd_", -1, &velocity_run, PS_STAND);
        anim().AddAnim(eAnimRunTurnRight, "stand_run_fwd_", -1, &velocity_run, PS_STAND);
    }

    anim().AddAnim(eAnimLieIdle, "stand_idle_", -1, &velocity_none, PS_LIE);
    anim().AddAnim(eAnimSleep, "stand_idle_", -1, &velocity_none, PS_LIE);

    anim().AddAnim(eAnimStandTurnLeft, "stand_turn_ls_", -1, &velocity_turn, PS_STAND);
    anim().AddAnim(eAnimStandTurnRight, "stand_turn_rs_", -1, &velocity_turn, PS_STAND);

    anim().AddAnim(eAnimRun, "stand_run_fwd_", -1, &velocity_run, PS_STAND);
    anim().AddAnim(eAnimRunDamaged, "stand_run_dmg_", -1, &velocity_run_dmg, PS_STAND);
    anim().AddAnim(eAnimCheckCorpse, "stand_check_corpse_", -1, &velocity_none, PS_STAND);
    anim().AddAnim(eAnimEat, "stand_eat_", -1, &velocity_none, PS_STAND);
    anim().AddAnim(eAnimAttack, "stand_idle_", -1, &velocity_turn, PS_STAND);

    anim().AddAnim(eAnimLookAround, "stand_idle_", -1, &velocity_none, PS_STAND);
    anim().AddAnim(eAnimDie, "stand_idle_", -1, &velocity_none, PS_STAND);
    anim().AddAnim(eAnimThreaten, "stand_idle_", -1, &velocity_none, PS_STAND);

    anim().AddAnim(eAnimUpperAttack, "jump_attack_", -1, &m_velocity_jump_start, PS_STAND);

    // link action
    anim().LinkAction(ACT_STAND_IDLE, eAnimStandIdle);
    anim().LinkAction(ACT_SIT_IDLE, eAnimLieIdle);
    anim().LinkAction(ACT_LIE_IDLE, eAnimLieIdle);
    anim().LinkAction(ACT_WALK_FWD, eAnimWalkFwd);
    // anim().LinkAction						(ACT_WALK_BKWD,		eAnimDragCorpse);
    anim().LinkAction(ACT_RUN, eAnimRun);
    anim().LinkAction(ACT_EAT, eAnimEat);
    anim().LinkAction(ACT_SLEEP, eAnimSleep);
    anim().LinkAction(ACT_REST, eAnimLieIdle);
    // anim().LinkAction						(ACT_DRAG,			eAnimDragCorpse);
    anim().LinkAction(ACT_ATTACK, eAnimAttack);
    anim().LinkAction(ACT_STEAL, eAnimSteal);
    anim().LinkAction(ACT_LOOK_AROUND, eAnimLookAround);

    m_attack_params.attack_radius = READ_IF_EXISTS(pSettings, r_float, section, "attack_radius", 10.f);
    m_attack_params.prepare_jump_timeout = READ_IF_EXISTS(pSettings, r_u32, section, "prepare_jump_timeout", 2000);
    m_attack_params.attack_jump_timeout = READ_IF_EXISTS(pSettings, r_u32, section, "attack_jump_timeout", 1000);
    m_attack_params.stealth_timeout = READ_IF_EXISTS(pSettings, r_u32, section, "stealth_timeout", 2000);
    m_attack_params.force_attack_distance = READ_IF_EXISTS(pSettings, r_float, section, "force_attack_distance", 8);
    m_attack_params.num_attack_jumps = READ_IF_EXISTS(pSettings, r_u32, section, "num_attack_jumps", 4);
    m_attack_params.num_prepare_jumps = READ_IF_EXISTS(pSettings, r_u32, section, "num_prepare_jumps", 2);

    // NLC (docs/CHIMERA_SNORK_HOP_DESIGN.md 3.3, 3.3a); every key off in code
    m_nlc_running_leap = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_chimera_running_leap", false);
    m_nlc_flank = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_chimera_flank", false);
    m_nlc_flank_radii = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_flank_radii", Fvector2().set(7.f, 11.f));
    m_nlc_flank_radii.x = std::clamp(m_nlc_flank_radii.x, 3.f, 15.f);
    m_nlc_flank_radii.y = std::clamp(m_nlc_flank_radii.y, 3.f, 15.f);
    m_nlc_flank_max_dy = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_flank_max_dy", 2.f), 0.2f, 4.f);
    m_nlc_crouch_speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_chimera_crouch_speed", 1.f), 0.5f, 3.f);
    m_nlc_rotate_max_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_chimera_rotate_max_ms", 0); // 24
    // 27.4: the prepare leap: aim gate (under the jump's own 57 deg refusal), crouch, the running heading gate
    m_nlc_prepare_aim = deg2rad(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_chimera_prepare_aim_deg", 20.f), 10.f, 55.f));
    m_nlc_prepare_crouch = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_chimera_prepare_crouch", true);
    m_nlc_run_leap_heading = deg2rad(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_chimera_run_leap_heading", 45.f), 20.f, 90.f));
    m_nlc_attack_max_dist = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_chimera_attack_max_dist", 0.f), 0.f); // 28.4
    m_nlc_leap_edge = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_chimera_leap_edge", 0.f), 0.f, 8.f);
    m_nlc_aimed_delay_ms = std::min(u32(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_chimera_aimed_delay_ms", 0)), 3000u); // 28.4
    m_nlc_turn_clip_speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_chimera_turn_clip_speed", 1.f), 0.5f, 3.f);
    m_nlc_flank_max_off = deg2rad(std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_flank_max_off", 180.f), 30.f, 180.f));
    if (pSettings->line_exist(section, "nlc_flank_w"))
    {
        LPCSTR w = pSettings->r_string(section, "nlc_flank_w");
        string64 item;
        const int n = std::min(_GetItemCount(w), 6);
        for (int i = 0; i < n; ++i)
            m_nlc_flank_w[i] = std::max(float(atof(_GetItem(w, i, item))), 0.f);
    }
    m_nlc_flank_w_aimed = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_flank_w_aimed", m_nlc_flank_w[1]), 0.f);
    m_nlc_attack_jumps = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_chimera_attack_jumps", Fvector2().set(0.f, 0.f));
    m_nlc_prepare_jumps = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_chimera_prepare_jumps", Fvector2().set(0.f, 0.f));
#ifdef DEBUG
    anim().accel_chain_test();
#endif

    PostLoad(section);
}

EAction CChimera::CustomVelocityIndex2Action(u32 velocity_index)
{
    switch (velocity_index)
    {
    case MonsterMovement::eChimeraVelocityParameterJumpGround: return ACT_RUN;
    case MonsterMovement::eChimeraVelocityParameterPrepare: return ACT_RUN;
    }

    return ACT_STAND_IDLE;
}

void CChimera::reinit()
{
    inherited::reinit();
    m_nlc_leap_lift = 0; // the anomaly detector has been reset too
    m_nlc_leap_log_next = m_nlc_edge_next = 0;

    move().load_velocity(*cNameSect(), "Velocity_JumpGround", MonsterMovement::eChimeraVelocityParameterJumpGround);

    com_man().load_jump_data(0, //"jump_attack_0",
                             0, //"jump_attack_0",
                             "jump_attack_1", "jump_attack_2",
                             u32(-1), // MonsterMovement::eVelocityParameterRunNormal,
                             MonsterMovement::eChimeraVelocityParameterJumpGround, 0);
}

void CChimera::CheckSpecParams(u32 spec_params)
{
    // NLC 3.5 (dog pattern): the check-corpse clip before eating
    if ((spec_params & ASP_CHECK_CORPSE) == ASP_CHECK_CORPSE)
        nlc_sniff_run();

    // 	if ( (spec_params & ASP_THREATEN) == ASP_THREATEN )
    // 	{
    // 		anim().SetCurAnim(eAnimThreaten);
    // 	}
    // 	if ( (spec_params & ASP_ATTACK_RUN) == ASP_ATTACK_RUN )
    // 	{
    // 		anim().SetCurAnim(eAnimAttackRun);
    // 	}
}

void CChimera::HitEntityInJump(const CEntity* pEntity)
{
    SAAParam& params = anim().AA_GetParams("jump_attack_1");

    HitEntity(pEntity, params.hit_power, params.impulse, params.impulse_dir);
}

void CChimera::jump(Fvector const& position, float const factor)
{
    com_man().script_jump(position, factor);
    sound().play(MonsterSound::eMonsterSoundAggressive);
}

void CChimera::UpdateCL()
{
    inherited::UpdateCL();

    if (!m_nlc_leap_lift)
        return;
    const u32 now = Device.dwTimeGlobal;
    const bool leaping = com_man().is_jumping();
    if (m_nlc_leap_lift == 1)
    {
        m_nlc_leap_lift = 0;
        if (leaping && !anomaly_detector().nlc_suspended())
        {
            anomaly_detector().nlc_suspend();
            m_nlc_leap_lift = _max(now, u32(2));
        }
    }
    else if (!leaping)
    {
        m_nlc_leap_lift = 0;
        anomaly_detector().nlc_resume(); // each one is avoided again once it is out of it
    }
}

u32 CChimera::nlc_roll_jumps(bool attack) const
{
    const Fvector2& r = attack ? m_nlc_attack_jumps : m_nlc_prepare_jumps;
    if (r.x < 1.f)
        return attack ? m_attack_params.num_attack_jumps : m_attack_params.num_prepare_jumps;
    return u32(::Random.randI(int(r.x), int(std::max(r.y, r.x)) + 1));
}

// NLC 3.3a: candidate points around the enemy (12 directions from his view x 2 radii, plus the stock behind-point),
// hard filters first (cheap), then a weighted score; the trajectory test only for the best three
void CChimera::nlc_flank_done(bool running, bool used)
{
    if (used)
        m_nlc_flank_side = m_nlc_flank_pending;
    else
        m_nlc_flank_next[running] = Device.dwTimeGlobal + 250;
}

// NLC (CHIMERA_SNORK_REDESIGN.md 13.2): the rotate step plays stand_run_turn_90 at its natural pace while the body spins
// at Velocity_Rotate (x the land turn); the clip runs faster so the feet keep up
float CChimera::nlc_override_anim_speed_k()
{
    const EMotionAnim a = anim().get_override_animation();
    if (a == eAnimUpperAttack) // 14.4: the crouch before a crouched jump
        return fsimilar(m_nlc_crouch_speed, 1.f) ? 0.f : m_nlc_crouch_speed;
    if (a != eAnimFastStandTurnLeft && a != eAnimFastStandTurnRight)
        return 0.f;
    const float k = m_nlc_turn_clip_speed * nlc_turn_boost_k(); // boost_k >= 1
    return fsimilar(k, 1.f) ? 0.f : k;
}

bool CChimera::nlc_flank_pick(bool running, Fvector& out, float& factor)
{
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_flank_next[running])
        return false;
    // a running leap that could not start anyway (wounded, an NPC enemy, unseen, captured): no pick (review 1)
    LPCSTR refused = nullptr;
    if (running && !nlc_pos_leap_ready(refused))
    {
        m_nlc_flank_next[running] = now + 250;
        // 10.7: the first test refused every running leap without a word
        if (nlc_pos_log() && now >= m_nlc_leap_refuse_log_next)
        {
            m_nlc_leap_refuse_log_next = now + 2000;
            Msg("~ [posjump] [%s]: running leap refused: %s", cName().c_str(), refused ? refused : "?");
        }
        return false;
    }
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    CControlJump* jc = com_man().get_jump_control();
    if (!jc || com_man().is_jumping())
        return false;

    Fvector eye, view;
    if (!nlc_enemy_eye(enemy, eye, view))
        return false;
    const Fvector E = enemy->Position();
    const Fvector S = Position();
    Fvector view_xz = Fvector().set(view.x, 0.f, view.z);
    if (view_xz.magnitude() < 0.1f)
        view_xz.set(enemy->Direction().x, 0.f, enemy->Direction().z);
    view_xz.normalize_safe();
    const Fvector body = Fvector().set(Direction().x, 0.f, Direction().z).normalize_safe();
    const bool aimed = (nlc_threat() & (eThreatAimed | eThreatLocked)) != 0;
    const float w_aim = aimed ? m_nlc_flank_w_aimed : m_nlc_flank_w[1];
    const float min_len = std::max(jc->get_min_distance(), 1.5f);
    const float max_len = jc->get_max_distance() - 0.5f; // CControlJump::can_jump measures in 3D
    const float leg_factor = running ? nlc_pos_roll_factor() : 0.f;
    const Fvector2 enemy_vel = Fvector2().set(nlc_pos_enemy_velocity().x, nlc_pos_enemy_velocity().z);
    const float enemy_speed = enemy_vel.magnitude();

    struct SCand
    {
        Fvector p;
        float score;
        float t[6];
        s8 side;
    };
    SCand cands[25];
    u32 n = 0;
    struct SReject
    {
        LPCSTR why;
        u32 count;
    };
    SReject rejects[12]{};
    u32 nrej = 0, total = 0;
    auto reject = [&](LPCSTR why) {
        for (u32 i = 0; i < nrej; ++i)
            if (!xr_strcmp(rejects[i].why, why))
            {
                ++rejects[i].count;
                return;
            }
        if (nrej < 12)
            rejects[nrej++] = {why, 1};
    };

    auto consider = [&](Fvector p) {
        ++total;
        const float L = S.distance_to_xz(p);
        if (L < min_len || L > max_len)
            return reject("length");
        if (E.distance_to_xz(p) < 3.f)
            return reject("near the enemy");
        Fvector dir = Fvector().set(p.x - S.x, 0.f, p.z - S.z).normalize_safe();
        if (running && _abs(angle_difference(dir.getH(), body.getH())) > m_nlc_run_leap_heading) // 27.4: was 45 deg
            return reject("heading");
        // CHIMERA_SNORK_REDESIGN.md 12.4: a running leg flanks, it does not retreat (118-148 deg legs landed 15 m away
        // facing away, and the leap after them was refused as unseen)
        if (running && m_nlc_flank_max_off < PI - EPS_L)
        {
            const Fvector to_e = Fvector().set(E.x - S.x, 0.f, E.z - S.z).normalize_safe();
            if (_abs(angle_difference(dir.getH(), to_e.getH())) > m_nlc_flank_max_off)
                return reject("away from the enemy");
        }
        LPCSTR why = nullptr;
        // the crouched jump is telegraphed: it may cross the enemy (stock); a running leap keeps the clearance
        if (!nlc_pos_leg_ok(p, enemy, leg_factor, !running, false, why, m_nlc_flank_max_dy))
            return reject(why ? why : "?");
        if (S.distance_to(p) > max_len)
            return reject("length");
        SCand& c = cands[n++];
        c.p = p;
        const Fvector ep = Fvector().set(p.x - E.x, 0.f, p.z - E.z).normalize_safe();
        // back: 1 straight behind him, 0 in front
        c.t[0] = (1.f - view_xz.dotproduct(ep)) * 0.5f;
        // aim: 0 at the crosshair, 1 at 60 deg or more
        Fvector up = p;
        up.y += 0.8f;
        c.t[1] = std::min(angle_between_vectors(view, Fvector().sub(up, eye)) / deg2rad(60.f), 1.f);
        // hidden: one static ray from his eye (weight 0 skips it)
        c.t[2] = 0.f;
        if (m_nlc_flank_w[2] > 0.f)
        {
            Fvector to = Fvector().sub(up, eye);
            const float range = to.magnitude();
            collide::rq_result R;
            if (range > EPS_L && Level().ObjectSpace.RayPick(eye, to.div(range), range, collide::rqtStatic, R, this))
                c.t[2] = 1.f;
        }
        // room: free ground 1.5 m around the landing
        u32 free = 0;
        static const float probe[4][2] = {{1.5f, 0.f}, {-1.5f, 0.f}, {0.f, 1.5f}, {0.f, -1.5f}};
        for (const auto& pr : probe)
        {
            const Fvector q = Fvector().set(p.x + pr[0], p.y, p.z + pr[1]);
            if (ai().level_graph().valid_vertex_position(q) && movement().restrictions().accessible(q))
                ++free;
        }
        c.t[3] = float(free) / 4.f;
        // lead: ahead of a moving enemy (a cut-off)
        c.t[4] = enemy_speed > 2.f ? std::max((enemy_vel.x * ep.x + enemy_vel.y * ep.z) / enemy_speed, 0.f) : 0.f;
        // length: near the preferred 8.5 m
        c.t[5] = std::clamp(1.f - _abs(L - 8.5f) / 6.f, 0.f, 1.f);
        c.side = (view_xz.z * ep.x - view_xz.x * ep.z) >= 0.f ? 1 : -1;
        c.score = m_nlc_flank_w[0] * c.t[0] + w_aim * c.t[1] + m_nlc_flank_w[2] * c.t[2] + m_nlc_flank_w[3] * c.t[3] + m_nlc_flank_w[4] * c.t[4] +
            m_nlc_flank_w[5] * c.t[5];
        if (m_nlc_flank_side && c.side == m_nlc_flank_side)
            c.score -= 0.3f; // variety
    };

    for (int i = 0; i < 12; ++i)
    {
        const Fvector d = rotate_point(view_xz, deg2rad(30.f) * float(i));
        consider(Fvector().mad(E, d, m_nlc_flank_radii.x));
        if (!fsimilar(m_nlc_flank_radii.x, m_nlc_flank_radii.y))
            consider(Fvector().mad(E, d, m_nlc_flank_radii.y));
    }
    {
        const float r = 3.f + ::Random.randF(0.f, std::max(m_attack_params.attack_radius - 3.f, 0.f));
        Fvector edir = Fvector(enemy->Direction()).normalize_safe();
        consider(Fvector().mad(E, edir, -r)); // the stock behind-point
    }

    if (!n)
    {
        m_nlc_flank_next[running] = now + 250;
        if (nlc_pos_log())
        {
            // 13.5: why (the running pick after a landing facing away: heading and the 100 deg cap)
            string512 rej{};
            for (u32 i = 0; i < nrej; ++i)
            {
                string64 one;
                xr_sprintf(one, "%s%s %u", i ? ", " : "", rejects[i].why, rejects[i].count);
                xr_strcat(rej, one);
            }
            Msg("~ [posjump] [%s]: flank pick (%s): none of %u candidates passed; rejected: %s", cName().c_str(), running ? "running" : "crouched", total,
                nrej ? rej : "none");
        }
        return false;
    }

    std::sort(cands, cands + n, [](const SCand& a, const SCand& b) { return a.score > b.score; });
    // the trajectory test for the best three; then the best, or the runner-up when within 0.1 (not predictable)
    const SCand* ok[3]{};
    u32 nok = 0;
    for (u32 i = 0; i < n && i < 3; ++i)
    {
        LPCSTR why = nullptr;
        Fvector p = cands[i].p;
        if (nlc_pos_leg_ok(p, enemy, leg_factor, !running, true, why, m_nlc_flank_max_dy))
            ok[nok++] = &cands[i];
        else
            reject(why ? why : "?");
    }
    if (!nok)
    {
        m_nlc_flank_next[running] = now + 250;
        if (nlc_pos_log())
            Msg("~ [posjump] [%s]: flank pick (%s): the best %u failed the trajectory test", cName().c_str(), running ? "running" : "crouched", std::min(n, 3u));
        return false;
    }
    const SCand* pick = ok[0];
    if (nok > 1 && ok[0]->score - ok[1]->score < 0.1f && ::Random.randI(2))
        pick = ok[1];

    out = pick->p;
    factor = leg_factor;
    m_nlc_flank_pending = pick->side;
    if (nlc_pos_log())
    {
        string512 rej{};
        for (u32 i = 0; i < nrej; ++i)
        {
            string64 one;
            xr_sprintf(one, "%s%s %u", i ? ", " : "", rejects[i].why, rejects[i].count);
            xr_strcat(rej, one);
        }
        Msg("~ [posjump] [%s]: flank pick (%s%s): %.1f m from it, %.1f m from the enemy, score %.2f (back %.2f, aim %.2f, hidden %.2f, room %.2f, lead %.2f, length %.2f; "
            "runner-up %.2f); %u of %u kept; rejected: %s",
            cName().c_str(), running ? "running" : "crouched", aimed ? ", aimed" : "", S.distance_to_xz(out), E.distance_to_xz(out), pick->score, pick->t[0], pick->t[1],
            pick->t[2], pick->t[3], pick->t[4], pick->t[5], nok > 1 ? (pick == ok[0] ? ok[1]->score : ok[0]->score) : -1.f, n, total, nrej ? rej : "none");
    }
    return true;
}
