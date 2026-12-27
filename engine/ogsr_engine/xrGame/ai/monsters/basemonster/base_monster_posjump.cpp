// NLC positioning jumps (docs/CHIMERA_SNORK_HOP_DESIGN.md): the shared planner for jumping species.
//  - approach chains: short legs toward the enemy, alternating sides off the line (snork: skittering hops; chimera:
//    long approach leaps), the last leg landing inside the species' attack band;
//  - pursuit chains: the enemy runs away (the distance grew); no roll;
//  - jukes: one sideways leg when the enemy aims at the monster (side away from the crosshair);
//  - species leaps (nlc_pos_leap): the chimera's running prepare leap, scored by the species;
//  - the carry after a chain: a speed boost that tapers off (nlc_set_dodge);
//  - the jump logs ([jump_hit]: every jump, the S3 clip-hit check) and the check-corpse sniff (3.5).
// Positioning jumps go through CControlManagerCustom::nlc_pos_jump: the enemy stays the hit target (one in-jump hit,
// as every jump), the stock jump data and cooldown are not touched. Every key is off in code; species data enables it.
#include "stdafx.h"
#include "base_monster.h"
#include "../control_manager.h"
#include "../control_manager_custom.h"
#include "../control_jump.h"
#include "../control_animation_base.h"
#include "../control_movement_base.h"
#include "../anomaly_detector.h"
#include "../monster_home.h"
#include "../monster_velocity_space.h"
#include "../state_manager.h"
#include "../state_defs.h"
#include "../../../actor.h"
#include "../../../ai_space.h"
#include "../../../ai_object_location.h"
#include "../../../level.h"
#include "../../../movement_manager.h"
#include "../../../memory_manager.h"
#include "../../../visual_memory_manager.h"
#include "../../../restricted_object.h"
#include "../../../../Include/xrRender/KinematicsAnimated.h"
#include "level_graph.h"

#define POS_LOG(...) \
    do \
    { \
        if (m_nlc_pos_p.debug_log) \
            Msg(__VA_ARGS__); \
    } while (0)

namespace
{
Fvector2 pos_v2(LPCSTR section, LPCSTR key, Fvector2 def)
{
    Fvector2 v = READ_IF_EXISTS(pSettings, r_fvector2, section, key, def);
    if (v.x < 0.f)
        v.x = 0.f;
    if (v.y < v.x)
        v.y = v.x;
    return v;
}

Fvector2 pos_deg2(LPCSTR section, LPCSTR key, Fvector2 def_deg)
{
    const Fvector2 v = pos_v2(section, key, def_deg);
    return Fvector2().set(deg2rad(std::min(v.x, 89.f)), deg2rad(std::min(v.y, 89.f)));
}

float rnd(const Fvector2& v) { return ::Random.randF(v.x, v.y); }
u32 rnd_ms(const Fvector2& v) { return u32(::Random.randF(v.x, v.y)); }

// horizontal direction from a to b (unit; zero length gives +z)
Fvector dir_xz(const Fvector& a, const Fvector& b)
{
    Fvector d;
    d.set(b.x - a.x, 0.f, b.z - a.z);
    const float m = d.magnitude();
    if (m < EPS_L)
        return Fvector().set(0.f, 0.f, 1.f);
    return d.div(m);
}

// distance from p to the segment a-b, horizontal
float seg_dist_xz(const Fvector& p, const Fvector& a, const Fvector& b)
{
    const float abx = b.x - a.x, abz = b.z - a.z, apx = p.x - a.x, apz = p.z - a.z;
    const float l2 = abx * abx + abz * abz;
    float t = l2 > EPS_L ? (apx * abx + apz * abz) / l2 : 0.f;
    clamp(t, 0.f, 1.f);
    const float dx = apx - t * abx, dz = apz - t * abz;
    return _sqrt(dx * dx + dz * dz);
}

// yaw difference of two horizontal directions, rad (0..PI)
float yaw_diff(const Fvector& a, const Fvector& b) { return _abs(angle_difference(a.getH(), b.getH())); }

// the planned flight of a minimum-speed jump over L m at factor f (world gravity 19.62): diagnostics only
float flight_estimate(float L, float f) { return _sqrt(2.f * L / 19.62f) / std::max(f, 0.1f); }
} // namespace

LPCSTR CBaseMonster::nlc_pos_kind_name(u8 kind)
{
    switch (kind)
    {
    case eNlcPosApproach: return "approach";
    case eNlcPosPursuit: return "pursuit";
    case eNlcPosJuke: return "juke";
    case eNlcPosPrepare: return "prepare";
    default: return "none";
    }
}

//////////////////////////////////////////////////////////////////////////
// config and lifecycle
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_pos_load(LPCSTR section)
{
    SNlcPosParams& p = m_nlc_pos_p;
    p = SNlcPosParams{};
    p.enabled = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pos_enabled", false);
    p.debug_log = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pos_debug_log", false);
    p.jump_log = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_jump_debug_log", false);
    p.corpse_log = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_corpse_debug_log", false);

    p.chance = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_chance", 0.f), 0.f, 1.f);
    p.chance_aimed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_chance_aimed", p.chance), 0.f, 1.f);
    p.roll_ms = pos_v2(section, "nlc_pos_roll_ms", p.roll_ms);
    p.roll_ms.x = std::max(p.roll_ms.x, 250.f);
    p.roll_ms.y = std::max(p.roll_ms.y, p.roll_ms.x);
    p.cooldown = pos_v2(section, "nlc_pos_cooldown", p.cooldown);
    p.legs = pos_v2(section, "nlc_pos_legs", p.legs);
    p.legs.x = std::max(p.legs.x, 1.f);
    p.legs.y = std::max(p.legs.y, p.legs.x);
    p.dist = pos_v2(section, "nlc_pos_dist", p.dist); // end, start
    p.start_min = READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_start_min", 0.f);
    p.len = pos_v2(section, "nlc_pos_len", p.len);
    p.len.x = std::max(p.len.x, 1.5f);
    p.len.y = std::max(p.len.y, p.len.x);
    p.angle = pos_deg2(section, "nlc_pos_angle", Fvector2().set(15.f, 30.f));
    p.factor = pos_v2(section, "nlc_pos_factor", p.factor);
    // at most the stock 2.0 (design 4: faster, flatter legs die on the ground; legs are unforced jumps, so
    // nlc_jump_min_vy does not guard them, only the relaunch with nlc_jump_bounce_grace_ms does)
    p.factor.x = std::clamp(p.factor.x, 0.8f, 2.f);
    p.factor.y = std::clamp(p.factor.y, p.factor.x, 2.f);
    p.gap_ms = pos_v2(section, "nlc_pos_gap_ms", p.gap_ms);
    const Fvector pause = READ_IF_EXISTS(pSettings, r_fvector3, section, "nlc_pos_pause", Fvector().set(0.f, 250.f, 400.f)); // chance, ms min, ms max
    p.pause_chance = std::clamp(pause.x, 0.f, 1.f);
    p.pause_ms.set(std::max(pause.y, 0.f), std::max(pause.z, pause.y));
    p.same_side = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_same_side", 0.f), 0.f, 1.f);
    p.juke_chance = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_juke_chance", 0.f), 0.f, 1.f);
    p.juke_dist = pos_v2(section, "nlc_pos_juke_dist", p.juke_dist);
    p.juke_len = pos_v2(section, "nlc_pos_juke_len", p.juke_len);
    p.juke_len.x = std::max(p.juke_len.x, 1.5f);
    p.juke_len.y = std::max(p.juke_len.y, p.juke_len.x);
    p.juke_angle = pos_deg2(section, "nlc_pos_juke_angle", Fvector2().set(50.f, 70.f));
    p.juke_factor = pos_v2(section, "nlc_pos_juke_factor", p.juke_factor);
    if (p.juke_factor.x > 0.f)
    {
        p.juke_factor.x = std::clamp(p.juke_factor.x, 0.8f, 2.f);
        p.juke_factor.y = std::clamp(p.juke_factor.y, p.juke_factor.x, 2.f);
    }
    p.juke_end = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_juke_end", 3.f), 1.f, 20.f);
    p.juke_every = pos_v2(section, "nlc_pos_juke_every", p.juke_every);
    p.juke_after_attack = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_pos_juke_after_attack_ms", 0); // 24
    p.clear = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_clear", 2.5f), 0.f);
    p.max_dy = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_max_dy", 1.f), 0.2f);
    p.attack_gap = pos_v2(section, "nlc_pos_attack_gap_ms", p.attack_gap);
    p.juke_attack_gap = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_pos_juke_attack_gap_ms", Fvector2().set(0.f, 0.f));
    p.juke_attack_gap.x = std::max(p.juke_attack_gap.x, 0.f);
    p.juke_attack_gap.y = std::max(p.juke_attack_gap.y, p.juke_attack_gap.x);
    p.seen_ms = std::min(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_pos_seen_ms", 0), 5000u);
    p.land_turn = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_land_turn", Fvector2().set(1.f, 0.f));
    p.land_turn.x = std::clamp(p.land_turn.x, 1.f, 3.f);
    p.land_turn.y = std::clamp(p.land_turn.y, 0.f, 3000.f);
    // 28 (batch B): nlc_land_turn_on = all | miss | hit: after which stock attack jumps the land turn runs (positioning legs
    // and jukes always); replaces nlc_land_turn_miss_only and nlc_land_turn_skip_miss
    {
        LPCSTR on = READ_IF_EXISTS(pSettings, r_string, section, "nlc_land_turn_on", "all");
        p.land_turn_miss_only = on && !xr_strcmp(on, "miss");
        p.land_turn_skip_miss = on && !xr_strcmp(on, "hit");
    }
    p.land_turn_juke = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_land_turn_juke", Fvector2().set(1.f, 0.f));
    p.land_turn_juke.x = std::clamp(p.land_turn_juke.x, 1.f, 3.f);
    p.land_turn_juke.y = std::clamp(p.land_turn_juke.y, 0.f, 3000.f);
    {
        LPCSTR jl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_pos_juke_land", "");
        p.juke_land_none = jl && !xr_strcmp(jl, "none");
        if (jl && jl[0] && !p.juke_land_none)
            p.juke_land = jl;
        p.juke_land_speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_juke_land_speed", 1.f), 0.5f, 4.f);
    }
    p.pursuit = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pos_pursuit", false);
    p.carry = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_pos_carry", Fvector2().set(1.f, 0.f));
    p.carry_pursuit = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_pos_carry_pursuit", p.carry);
    p.carry.x = std::clamp(p.carry.x, 1.f, 1.6f);
    p.carry_pursuit.x = std::clamp(p.carry_pursuit.x, 1.f, 1.6f);
    p.ground_skip = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pos_ground_skip", true);
    p.actor_only = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pos_actor_only", true);
    p.wounded = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pos_wounded", false);
    p.hp_min = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_hp_min", 0.f), 0.f, 1.f);
    p.hit_juke = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_hit_juke", 0.f), 0.f, 1.f);
    p.glide = READ_IF_EXISTS(pSettings, r_string, section, "nlc_pos_glide", "");
    p.glide_start = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_glide_start", 0.f), 0.f, 0.9f);
    p.land = READ_IF_EXISTS(pSettings, r_string, section, "nlc_pos_land", "");

    p.clip_hit = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_jump_clip_hit", true);
    p.bounce_grace = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_jump_bounce_grace_ms", 0);
    p.min_vy_all = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_jump_min_vy_all", false); // 22.2
    p.prepare_land_speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pos_prepare_land_speed", 1.f), 0.5f, 3.f); // 27.4
    p.aom_commit = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_aom_commit", false); // 28.1
    p.aom_prefer = pos_v2(section, "nlc_aom_prefer", Fvector2().set(0.f, 0.f)); // 30.1
    p.aom_prefer.x = std::clamp(p.aom_prefer.x, 0.f, 1.f);
    p.aom_prefer.y = std::clamp(p.aom_prefer.y, 0.f, 15.f);
    p.aom_runup = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_aom_runup_dist", 0.f), 0.f, 15.f); // 32.1
    p.hold_path = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_jump_hold_path", false); // 22.1
    p.min_vy = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_jump_min_vy", 0.f), 0.f);
    p.ground_on_hit = READ_IF_EXISTS(pSettings, r_string, section, "nlc_jump_ground_on_hit", "");

    p.sniff_chance = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_eat_sniff_chance", 0.f), 0.f, 1.f);
    p.sniff_speed = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_eat_sniff_speed", 1.f), 0.3f, 3.f);
    p.corpse_sniff = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_corpse_sniff", false);

    // jukes and the aimed chance read the threat test, which is off with evade_enabled = false (nlc_threat returns 0)
    if (p.enabled && !m_nlc_evade_p.enabled && (p.juke_chance > 0.f || p.chance_aimed != p.chance))
        Msg("! [posjump] [%s]: evade_enabled is off: no jukes and no aimed chance (nlc_threat is 0)", section);
    if (p.enabled && !p.bounce_grace)
        Msg("! [posjump] [%s]: nlc_jump_bounce_grace_ms is 0: a leg that stays on the ground is not launched again", section);
}

// 15.3: called from HitSignal for a hit by the current enemy; at most one window per 1.5 s
void CBaseMonster::nlc_hit_react()
{
    if (m_nlc_pos_p.hit_juke <= 0.f && !m_nlc_snake_hit_roll)
        return;
    const u32 now = Device.dwTimeGlobal;
    SNlcPos& r = m_nlc_pos;
    if (now < r.hit_next)
        return;
    r.hit_next = now + 1500;
    r.hit_until = now + 700;
    r.hit_why = nullptr;
    POS_LOG("~ [posjump] [%s]: hit by the enemy: reaction window open", cName().c_str());
}

// 22.1: in jump flight (launch to landing) the path movement leaves the body to the physics (nlc_jump_hold_path species)
bool CBaseMonster::nlc_jump_in_flight() const
{
    if (nlc_thrown()) // by the Springboard, every species
        return true;
    if (!m_nlc_pos_p.hold_path)
        return false;
    CControlJump* jc = const_cast<CBaseMonster*>(this)->com_man().get_jump_control();
    return jc && jc->nlc_in_flight();
}

void CBaseMonster::nlc_pos_reinit()
{
    m_nlc_pos = SNlcPos{};
    m_nlc_pos_call = false;
    SNlcPos& r = m_nlc_pos;
    // pack de-sync: the first roll comes at a random offset
    r.next_roll_at = Device.dwTimeGlobal + u32(::Random.randF(0.f, m_nlc_pos_p.roll_ms.y));

    if (CCustomMonster::use_simplified_visual())
        return;
    IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(Visual());
    if (!ka)
        return;
    // a missing clip is reported once per reinit and leaves its use on the stock clip (pitfalls: guard AddAnim)
    auto clip = [&](const shared_str& name, LPCSTR key) {
        MotionID m;
        if (name.size())
        {
            m = ka->ID_Cycle_Safe(name.c_str());
            if (!m.valid())
                Msg("! [posjump] [%s]: %s clip '%s' is not in the visual", cNameSect().c_str(), key, name.c_str());
        }
        return m;
    };
    r.glide = clip(m_nlc_pos_p.glide, "nlc_pos_glide");
    r.land = clip(m_nlc_pos_p.land, "nlc_pos_land");
    r.juke_land = clip(m_nlc_pos_p.juke_land, "nlc_pos_juke_land");
    r.ground_on_hit = clip(m_nlc_pos_p.ground_on_hit, "nlc_jump_ground_on_hit");
    r.land_vel_mask = MonsterMovement::eVelocityParameterRunNormal; // the landing runs on (3.2)
}

//////////////////////////////////////////////////////////////////////////
// jump hooks
//////////////////////////////////////////////////////////////////////////

float CBaseMonster::nlc_jump_factor(float base) const
{
    const SNlcPos& r = m_nlc_pos;
    if (r.leg_factor <= 0.f)
        return base;
    if (r.checking || m_nlc_pos_call)
        return r.leg_factor;
    // a relaunch of a grounded leg asks again in flight
    CControlJump* jc = const_cast<CBaseMonster*>(this)->com_man().get_jump_control();
    return (jc && jc->nlc_pos_active()) ? r.leg_factor : base;
}

bool CBaseMonster::nlc_anim_hit_blocked()
{
    // S3 (10.7): the glide clip of a jump may carry attack params (snork stand_attack_2_1, chimera jump_attack_1). A
    // jump hits once, from whichever source lands first: a clip event after the in-jump hit (CControlJump::hit_test)
    // or an earlier clip hit is dropped. The chimera's damage comes from its clip (its ray test never connects when it
    // leaps through the target), so blocking every clip event left its jumps harmless (first test, 10.6)
    if (m_nlc_fly.at) // thrown: the clip may be one of its attacks
        return true;
    if (!com_man().is_jumping())
        return false;
    const CControlJump* jc = com_man().get_jump_control();
    // 27.4: no clip hit while the hit floor is closed (nlc_jump_hit_min_ms: the takeoff)
    if (jc && jc->nlc_hit_floor_closed())
    {
        ++m_nlc_pos.clip_blocked;
        return true;
    }
    if (m_nlc_pos_p.clip_hit)
        return false;
    if (!jc || !jc->nlc_hit_done())
        return false;
    ++m_nlc_pos.clip_blocked;
    return true;
}

void CBaseMonster::nlc_on_clip_hit()
{
    if (m_nlc_pos_p.clip_hit || !com_man().is_jumping())
        return;
    if (CControlJump* jc = com_man().get_jump_control())
        jc->nlc_mark_clip_hit();
}

bool CBaseMonster::nlc_pos_blocking() const
{
    return m_nlc_pos_p.enabled && (m_nlc_pos.kind != eNlcPosNone || Device.dwTimeGlobal < m_nlc_pos.attack_gap_until);
}

float CBaseMonster::nlc_run_speed() { return move().get_velocity(MonsterMovement::eVelocityParameterRunNormal).velocity.linear * m_nlc_speed_base * m_nlc_speed_bonus; }

//////////////////////////////////////////////////////////////////////////
// checks
//////////////////////////////////////////////////////////////////////////

bool CBaseMonster::nlc_pos_state_ok()
{
    if (!StateMan)
        return false;
    // the attack run, attack on move, or a species attack state without substates (the chimera's)
    const EMonsterState st = StateMan->get_state_type();
    return st == eStateAttack_Run || st == eStateAttack_Attack_On_Run || st == eStateAttack;
}

bool CBaseMonster::nlc_pos_common_ok(const CEntityAlive* enemy, LPCSTR& reason)
{
    const SNlcPosParams& p = m_nlc_pos_p;
    reason = nullptr;
    if (!g_Alive())
        reason = "dead";
    else if (!enemy || !enemy->g_Alive())
        reason = "no enemy";
    else if (p.actor_only && !smart_cast<const CActor*>(enemy))
        reason = "not the actor";
    else if (m_bDamaged && !p.wounded)
        reason = "wounded";
    else if (conditions().GetHealth() < p.hp_min)
        reason = "low health"; // 15.4
    else if (GetScriptControl())
        reason = "script";
    else if (nlc_siege_active())
        reason = "siege";
    else if (!nlc_pos_state_ok())
        reason = "state";
    else if (Device.dwTimeGlobal < m_nlc_pos.hold_until)
        reason = "held by the species state";
    else if (anim().has_override_animation())
        reason = "override clip";
    else if (com_man().seq_active() || com_man().ta_is_active() || control().is_captured_pure())
        reason = "captured";
    else if (!nlc_pos_enemy_seen(enemy))
        reason = "enemy unseen";
    return reason == nullptr;
}

// C-A (docs/CHIMERA_SNORK_REDESIGN.md 4.1): with nlc_pos_seen_ms the enemy counts as seen for that long after the last
// sighting (visual memory only; get_enemy_time_last_seen also counts sounds). The chimera lands past the player facing
// away, and visible_now refused every running leap (second test, HOP_DESIGN 10.8)
bool CBaseMonster::nlc_pos_enemy_seen(const CEntityAlive* enemy)
{
    if (!m_nlc_pos_p.seen_ms)
        return EnemyMan.see_enemy_recently();
    if (EnemyMan.see_enemy_recently())
        return true;
    if (!enemy || !Actor())
        return false;
    const u32 t = memory().visual().visible_object_time_last_seen(enemy);
    return t != u32(-1) && Device.dwTimeGlobal <= t + m_nlc_pos_p.seen_ms;
}

bool CBaseMonster::nlc_pos_leg_ok(Fvector& land, const CEntityAlive* enemy, float factor, bool aimed_leg, bool full, LPCSTR& reason, float max_dy)
{
    const SNlcPosParams& p = m_nlc_pos_p;
    const Fvector self = Position();
    reason = nullptr;

    const CLevelGraph& graph = ai().level_graph();
    if (!graph.valid_vertex_position(land))
    {
        reason = "off the AI map";
        return false;
    }
    const u32 v = graph.vertex_id(land);
    if (!graph.valid_vertex_id(v))
    {
        reason = "off the AI map";
        return false;
    }
    land.y = graph.vertex_plane_y(v, land.x, land.z);
    if (_abs(land.y - self.y) > (max_dy > 0.f ? max_dy : p.max_dy))
    {
        reason = "height";
        return false;
    }
    if (self.distance_to_xz(land) < 1.2f)
    {
        reason = "too short";
        return false;
    }
    if (!movement().restrictions().accessible(land))
    {
        reason = "restricted";
        return false;
    }
    if (Home->has_home() && !Home->at_home(land))
    {
        reason = "out of home";
        return false;
    }
    const u32 my_vertex = ai_location().level_vertex_id();
    if (!graph.valid_vertex_id(my_vertex))
    {
        reason = "no own vertex";
        return false;
    }
    movement().restrictions().add_border(self, land);
    const u32 node = graph.check_position_in_direction(my_vertex, self, land);
    movement().restrictions().remove_border();
    if (!graph.valid_vertex_id(node))
    {
        reason = "AI-map line blocked";
        return false;
    }
    if (!anomaly_detector().nlc_segment_clear(self, land, true)) // NLC: also one it stands beside, whose restriction is lifted
    {
        reason = "anomaly";
        return false;
    }
    if (!aimed_leg && enemy && seg_dist_xz(enemy->Position(), self, land) < p.clear)
    {
        reason = "clearance";
        return false;
    }
    if (full)
    {
        CControlJump* jc = com_man().get_jump_control();
        if (!jc || com_man().is_jumping())
        {
            reason = "jumping";
            return false;
        }
        // calculate_jump_time asks nlc_jump_factor: the leg's own factor while this test runs (tushkano D9)
        m_nlc_pos.checking = true;
        const float keep = m_nlc_pos.leg_factor;
        m_nlc_pos.leg_factor = factor;
        const bool blocked = jc->jump_intersect_geometry(land, const_cast<CEntityAlive*>(enemy));
        m_nlc_pos.leg_factor = keep;
        m_nlc_pos.checking = false;
        if (blocked)
        {
            reason = "geometry";
            return false;
        }
    }
    return true;
}

//////////////////////////////////////////////////////////////////////////
// legs
//////////////////////////////////////////////////////////////////////////

bool CBaseMonster::nlc_pos_launch(const CEntityAlive* enemy, const Fvector& land, float factor, bool last, LPCSTR what)
{
    SNlcPos& r = m_nlc_pos;
    CControlJump* jc = com_man().get_jump_control();
    if (!jc)
        return false;
    // the profile's clips, else the stock glide / landing
    const SControlJumpData& stock = jc->setup_data();
    const MotionID glide = r.glide.valid() ? r.glide : stock.state_glide.motion;
    MotionID ground;
    u32 ground_mask = u32(-1);
    // 13.3: a juke may land straight into the run (no landing clip: the clip locked the heading for about 0.5 s)
    const bool juke_clip = r.kind == eNlcPosJuke && r.juke_land.valid(); // 17.1
    if (juke_clip)
    {
        ground = r.juke_land;
        ground_mask = r.land_vel_mask;
    }
    else if ((last || !m_nlc_pos_p.ground_skip) && !(r.kind == eNlcPosJuke && m_nlc_pos_p.juke_land_none))
    {
        if (r.land.valid())
        {
            ground = r.land;
            ground_mask = r.land_vel_mask;
        }
        else
        {
            ground = stock.state_ground.motion;
            ground_mask = stock.state_ground.velocity_mask;
        }
    }

    const Fvector self = Position();
    r.leg_factor = factor;
    m_nlc_pos_call = true;
    // 17.1: the juke's landing clip speed (nlc_pos_jump arms the jump, which resets it to 1 first: set after a successful start)
    const bool ok = com_man().nlc_pos_jump(const_cast<CEntityAlive*>(enemy), land, glide, r.glide.valid() ? m_nlc_pos_p.glide_start : 0.f, ground, ground_mask);
    if (ok && juke_clip)
        jc->nlc_pos_set_land_speed(m_nlc_pos_p.juke_land_speed);
    else if (ok && r.kind == eNlcPosPrepare && !fsimilar(m_nlc_pos_p.prepare_land_speed, 1.f)) // 27.4: the running prepare leap
        jc->nlc_pos_set_land_speed(m_nlc_pos_p.prepare_land_speed);
    m_nlc_pos_call = false;
    if (!ok)
    {
        r.leg_factor = 0.f;
        POS_LOG("~ [posjump] [%s]: %s leg refused by the jump control (captured or gated)", cName().c_str(), what);
        return false;
    }

    const float L = self.distance_to_xz(land);
    r.leg_flying = true;
    r.leg_from = self;
    r.leg_to = land;
    r.leg_start = Device.dwTimeGlobal;
    r.leg_last = last;
    if (r.legs_left)
        --r.legs_left;
    ++r.legs_done;
    nlc_pos_end_carry("jump");
    if (m_nlc_pos_p.debug_log)
    {
        const Fvector to_enemy = dir_xz(self, enemy->Position());
        Msg("~ [posjump] [%s]: %s leg %u/%u: %.1f deg off the line, %.1f m, factor %.2f (flight ~%.2f s), %.1f m clear of the enemy, %s, glide %s, %s", cName().c_str(), what,
            r.legs_done, r.legs_planned, rad2deg(yaw_diff(to_enemy, dir_xz(self, land))), L, factor, flight_estimate(L, factor), seg_dist_xz(enemy->Position(), self, land),
            last ? "last" : "middle", r.glide.valid() ? m_nlc_pos_p.glide.c_str() : "stock", ground.valid() ? "landing clip" : "no landing clip");
    }
    return true;
}

bool CBaseMonster::nlc_pos_next_leg(const CEntityAlive* enemy)
{
    const SNlcPosParams& p = m_nlc_pos_p;
    SNlcPos& r = m_nlc_pos;
    const Fvector self = Position();
    const Fvector epos = enemy->Position();
    const float D = self.distance_to_xz(epos);
    const Fvector to = dir_xz(self, epos);
    const bool juke = r.kind == eNlcPosJuke;
    const float end = juke ? p.juke_end : p.dist.x;

    Fvector2 len = juke ? p.juke_len : p.len;
    if (r.kind == eNlcPosPursuit)
        len.x = 0.5f * (len.x + len.y); // pursuit: the long end
    float L = rnd(len);
    bool last = r.legs_left <= 1;
    if (!juke && D - L <= end + 0.5f * len.x)
    {
        last = true;
        L = D - end; // the last leg lands at the end distance (inside the attack band)
    }
    if (!juke && L < 0.6f * len.x)
    {
        nlc_pos_chain_end("inside the end distance", true);
        return false;
    }

    float ang;
    if (juke)
        ang = rnd(p.juke_angle);
    else if (last)
        ang = ::Random.randF(0.f, std::min(deg2rad(10.f), p.angle.x)); // the last leg lands facing the enemy
    else
        ang = rnd(p.angle);

    // side: the first leg toward the body's heading, a juke away from the crosshair; then alternate (same_side keeps it)
    const Fvector body = Fvector().set(Direction().x, 0.f, Direction().z);
    s8 side = r.side;
    if (juke)
    {
        Fvector eye, view;
        side = 1;
        if (nlc_enemy_eye(enemy, eye, view))
        {
            auto aim_off = [&](s8 s) {
                Fvector pt = Fvector().mad(self, rotate_point(to, s * ang), L);
                pt.y += 0.8f;
                return angle_between_vectors(view, Fvector().sub(pt, eye));
            };
            side = aim_off(1) >= aim_off(-1) ? 1 : -1;
            if (::Random.randF() < 0.2f)
                side = -side;
        }
    }
    else if (r.legs_done == 0)
        side = yaw_diff(rotate_point(to, ang), body) <= yaw_diff(rotate_point(to, -ang), body) ? 1 : -1;
    else if (::Random.randF() >= p.same_side)
        side = -side;
    if (!side)
        side = 1;

    // heading limit: a chain starts within 45 deg of the body (P1), a middle leg within 65, a juke within 80
    const float head_limit = deg2rad(juke ? 80.f : (r.legs_done == 0 ? 45.f : 65.f));
    const float factor = rnd(juke && p.juke_factor.x > 0.f ? p.juke_factor : p.factor); // 16.3
    struct SAttempt
    {
        s8 side;
        float ang;
    };
    const SAttempt attempts[3] = {{side, ang}, {s8(-side), ang}, {side, 0.5f * ang}};
    LPCSTR reason = "?";
    for (const SAttempt& a : attempts)
    {
        const Fvector dir = rotate_point(to, a.side * a.ang);
        if (yaw_diff(dir, body) > head_limit)
        {
            reason = "heading";
            continue;
        }
        float l = L;
        Fvector land = Fvector().mad(self, dir, l);
        // keep the end distance (the leg angle brings the landing closer than D - L)
        while (land.distance_to_xz(epos) < end && l > 1.5f) // 16.3: a juke keeps its own end distance too
        {
            l -= 0.5f;
            land.mad(self, dir, l);
        }
        if (!nlc_pos_leg_ok(land, enemy, factor, false, true, reason))
            continue;
        if (!nlc_pos_launch(enemy, land, factor, last, nlc_pos_kind_name(r.kind)))
        {
            reason = "launch";
            continue;
        }
        r.side = a.side;
        return true;
    }
    POS_LOG("~ [posjump] [%s]: %s leg %u refused (%s) at %.1f m", cName().c_str(), nlc_pos_kind_name(r.kind), r.legs_done + 1, reason, D);
    nlc_pos_chain_end("leg refused", r.legs_done > 0);
    return false;
}

bool CBaseMonster::nlc_pos_try_start(const CEntityAlive* enemy)
{
    const SNlcPosParams& p = m_nlc_pos_p;
    SNlcPos& r = m_nlc_pos;
    const u32 now = Device.dwTimeGlobal;
    const float D = Position().distance_to_xz(enemy->Position());
    const u8 threat = nlc_threat();
    const bool aimed = (threat & (eThreatAimed | eThreatLocked)) != 0;
    const float run = nlc_run_speed();
    const bool running = r.ground_speed >= 0.7f * run;
    const float start_min = p.start_min > 0.f ? p.start_min : p.dist.x + p.len.x;

    u8 kind = eNlcPosNone;
    float chance = 1.f;

    // pursuit: the distance grew by 2 m over the last 1.5 s while the enemy is seen (no roll)
    if (p.pursuit && now >= r.pursuit_next_at && running && D >= p.dist.x + p.len.x && D <= p.dist.y && r.hist_n >= 7)
    {
        float then = -1.f;
        for (u32 i = 0; i < 8; ++i)
            if (r.hist_time[i] && now - r.hist_time[i] >= 1500 && now - r.hist_time[i] < 2100)
                then = r.dist_hist[i];
        if (then > 0.f && D - then >= 2.f && nlc_pos_species_ok(eNlcPosPursuit))
            kind = eNlcPosPursuit;
    }
    // juke: aimed at inside the juke band
    // 15.3: a hit by the enemy opens a 700 ms window: the roll comes at once (no aim needed, the timer skipped) with
    // nlc_pos_hit_juke added; one roll per window
    const bool hit_react = p.hit_juke > 0.f && now < r.hit_until;
    // 24 (CHIMERA_SNORK_REDESIGN.md): no juke right after an attack jump (the snork landed and juked in the same frame)
    if (kind == eNlcPosNone && p.juke_chance > 0.f && (aimed || hit_react) && (now >= r.juke_next_at || hit_react) && now >= r.juke_hold_until && !nlc_frenzy() &&
        D >= p.juke_dist.x && D <= p.juke_dist.y &&
        nlc_pos_species_ok(eNlcPosJuke))
    {
        r.juke_next_at = now + rnd_ms(p.juke_every);
        chance = std::min(1.f, p.juke_chance + (hit_react ? p.hit_juke : 0.f));
        if (hit_react)
            r.hit_until = 0;
        if (::Random.randF() < chance)
            kind = eNlcPosJuke;
        else
            POS_LOG("~ [posjump] [%s]: juke roll failed (%.2f%s) at %.1f m", cName().c_str(), chance, hit_react ? ", hit" : "", D);
        if (kind == eNlcPosJuke && hit_react)
            POS_LOG("~ [posjump] [%s]: juke on a hit (chance %.2f)", cName().c_str(), chance);
    }
    // 16.2: an open hit window without a juke roll: remember why (logged when the window closes)
    if (hit_react && r.hit_until)
    {
        if (kind != eNlcPosNone)
            r.hit_why = "another chain";
        else if (D < p.juke_dist.x || D > p.juke_dist.y)
            r.hit_why = "out of the juke band";
        else if (!nlc_pos_species_ok(eNlcPosJuke))
            r.hit_why = "species gate (pounce ready)";
        else if (now < r.juke_hold_until)
            r.hit_why = "after an attack jump";
        else
            r.hit_why = "?";
    }
    // approach: rolled every roll_ms within the window, after the cooldown
    if (kind == eNlcPosNone && p.chance > 0.f && running && !nlc_frenzy() && now >= r.cooldown_until && now >= r.next_roll_at && D >= start_min && D <= p.dist.y &&
        nlc_pos_species_ok(eNlcPosApproach))
    {
        r.next_roll_at = now + rnd_ms(p.roll_ms);
        chance = aimed ? p.chance_aimed : p.chance;
        if (::Random.randF() < chance)
            kind = eNlcPosApproach;
        else
            POS_LOG("~ [posjump] [%s]: approach roll failed (%.2f%s) at %.1f m", cName().c_str(), chance, aimed ? ", aimed" : "", D);
    }
    if (kind == eNlcPosNone)
        return false;

    r.kind = kind;
    r.enemy_id = enemy->ID();
    r.legs_done = 0;
    r.grounded = 0;
    r.side = 0;
    if (kind == eNlcPosJuke)
        r.legs_planned = 1;
    else if (kind == eNlcPosPursuit)
        r.legs_planned = u32(::Random.randI(int(std::min(p.legs.x + 1.f, p.legs.y)), int(p.legs.y) + 1));
    else
        r.legs_planned = u32(::Random.randI(int(p.legs.x), int(p.legs.y) + 1));
    r.legs_left = r.legs_planned;
    r.chain_start = now;
    r.chain_start_pos = Position();
    r.chain_start_dist = D;
    POS_LOG("~ [posjump] [%s]: %s chain starts at %.1f m: %u legs, threat %u, chance %.2f, ground speed %.1f / run %.1f m/s", cName().c_str(), nlc_pos_kind_name(kind), D,
            r.legs_planned, u32(threat), chance, r.ground_speed, run);
    return nlc_pos_next_leg(enemy);
}

bool CBaseMonster::nlc_pos_leap(const Fvector& land_in, u8 kind, float factor, bool aimed_leg, bool checked, LPCSTR why)
{
    SNlcPos& r = m_nlc_pos;
    if (!m_nlc_pos_p.enabled || r.kind != eNlcPosNone || com_man().is_jumping())
        return false;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    LPCSTR reason;
    if (!nlc_pos_common_ok(enemy, reason))
    {
        POS_LOG("~ [posjump] [%s]: %s leap refused (%s)", cName().c_str(), why, reason);
        return false;
    }
    Fvector land = land_in;
    if (!checked && !nlc_pos_leg_ok(land, enemy, factor, aimed_leg, true, reason))
    {
        POS_LOG("~ [posjump] [%s]: %s leap refused (%s)", cName().c_str(), why, reason);
        return false;
    }
    r.kind = kind;
    r.enemy_id = enemy->ID();
    r.legs_planned = 1;
    r.legs_left = 1;
    r.legs_done = 0;
    r.grounded = 0;
    r.chain_start = Device.dwTimeGlobal;
    r.chain_start_pos = Position();
    r.chain_start_dist = Position().distance_to_xz(enemy->Position());
    if (!nlc_pos_launch(enemy, land, factor, true, why))
    {
        r.kind = eNlcPosNone;
        return false;
    }
    return true;
}

bool CBaseMonster::nlc_pos_leap_ready()
{
    LPCSTR reason;
    return nlc_pos_leap_ready(reason);
}

bool CBaseMonster::nlc_pos_leap_ready(LPCSTR& reason)
{
    if (!m_nlc_pos_p.enabled)
        reason = "profile off";
    else if (m_nlc_pos.kind != eNlcPosNone)
        reason = "chain active";
    else if (com_man().is_jumping())
        reason = "jumping";
    else if (nlc_pos_common_ok(EnemyMan.get_enemy(), reason))
        reason = nullptr;
    return reason == nullptr;
}

void CBaseMonster::nlc_pos_chain_end(LPCSTR why, bool carry)
{
    const SNlcPosParams& p = m_nlc_pos_p;
    SNlcPos& r = m_nlc_pos;
    if (r.kind == eNlcPosNone)
        return;
    const u32 now = Device.dwTimeGlobal;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    const float D = enemy ? Position().distance_to_xz(enemy->Position()) : -1.f;
    if (p.debug_log)
    {
        const float secs = std::max(float(now - r.chain_start) / 1000.f, 0.05f);
        Msg("~ [posjump] [%s]: %s chain ends (%s): %u/%u legs in %.2f s, %.1f -> %.1f m, progress %.1f m/s (run %.1f)", cName().c_str(), nlc_pos_kind_name(r.kind), why,
            r.legs_done, r.legs_planned, secs, r.chain_start_dist, D, enemy ? (r.chain_start_dist - D) / secs : 0.f, nlc_run_speed());
    }
    if (r.legs_done)
        r.attack_gap_until = now + rnd_ms(r.kind == eNlcPosJuke && p.juke_attack_gap.y > 0.f ? p.juke_attack_gap : p.attack_gap); // S-B: juke into pounce
    if (r.kind == eNlcPosApproach || r.kind == eNlcPosPursuit)
        r.cooldown_until = now + (r.legs_done ? rnd_ms(p.cooldown) : 1000);
    r.pursuit_next_at = now + 2500;
    const Fvector2 c = r.kind == eNlcPosPursuit ? p.carry_pursuit : p.carry;
    r.kind = eNlcPosNone;
    r.legs_left = 0;
    if (carry && r.legs_done && c.x > 1.001f && c.y > 0.f)
    {
        r.carry_start = now;
        r.carry_k0 = c.x;
        r.carry_ms = u32(c.y);
        r.carry_dist = 0.f;
        POS_LOG("~ [posjump] [%s]: carry %.2f over %u ms", cName().c_str(), r.carry_k0, r.carry_ms);
    }
}

void CBaseMonster::nlc_pos_stop(LPCSTR why) { nlc_pos_chain_end(why, false); }

//////////////////////////////////////////////////////////////////////////
// carry
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_pos_end_carry(LPCSTR why)
{
    SNlcPos& r = m_nlc_pos;
    if (!r.carry_start)
        return;
    const u32 held = Device.dwTimeGlobal - r.carry_start;
    POS_LOG("~ [posjump] [%s]: carry %.2f / %u ms ends (%s) after %u ms: %.1f m/s average (run %.1f)", cName().c_str(), r.carry_k0, r.carry_ms, why, held,
            held > 50 ? r.carry_dist / (float(held) / 1000.f) : 0.f, nlc_run_speed());
    // clear the shared dodge slot only while it still holds the carry's own short refresh (review: zigzag, run-attack haste)
    if (r.carry_dodge && m_nlc_evade.dodge_k == r.carry_k_set && m_nlc_evade.dodge_end <= Device.dwTimeGlobal + 150)
        nlc_clear_dodge();
    r.carry_start = 0;
    r.carry_dodge = false;
}

void CBaseMonster::nlc_pos_update_carry()
{
    SNlcPos& r = m_nlc_pos;
    if (!r.carry_start)
        return;
    const u32 t = Device.dwTimeGlobal - r.carry_start;
    if (t >= r.carry_ms)
        nlc_pos_end_carry("done");
    else if (!g_Alive())
        nlc_pos_end_carry("death");
    else if (anim().has_override_animation())
        nlc_pos_end_carry("bite or override clip");
    else if (!nlc_pos_state_ok())
        nlc_pos_end_carry("state");
    else
    {
        // k(t) = 1 + (k0 - 1)(1 - t / T)^2: strong at the landing, easing back (3.4); the dodge slot scales the turn
        // rate with the speed, so the turn radius holds
        const float x = 1.f - float(t) / float(r.carry_ms);
        const u32 now = Device.dwTimeGlobal;
        // another system's longer boost in the shared slot (zigzag leg, run-attack haste) wins; the carry waits
        const bool foreign = now < m_nlc_evade.dodge_end && m_nlc_evade.dodge_end > now + 150 && !(r.carry_dodge && m_nlc_evade.dodge_k == r.carry_k_set);
        if (!foreign)
        {
            r.carry_k_set = 1.f + (r.carry_k0 - 1.f) * x * x;
            nlc_set_dodge(r.carry_k_set, 150);
            r.carry_dodge = true;
        }
        else
            r.carry_dodge = false;
    }
}

//////////////////////////////////////////////////////////////////////////
// update
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_pos_track_jumps(const CEntityAlive* enemy)
{
    const SNlcPosParams& p = m_nlc_pos_p;
    SNlcPos& r = m_nlc_pos;
    CControlJump* jc = com_man().get_jump_control();
    if (!jc)
        return;
    const u32 now = Device.dwTimeGlobal;
    const bool jumping = com_man().is_jumping();
    if (jumping && !r.was_jumping)
    {
        r.jump_pos = jc->nlc_pos_active();
        r.jump_tag = (r.jump_pos || now > m_nlc_jump_tag_at + 300) ? nullptr : m_nlc_jump_tag; // 30.2
        m_nlc_jump_tag = nullptr;
        r.jump_start = now;
        r.jump_from = Position();
        r.jump_dist0 = enemy ? Position().distance_to(enemy->Position()) : -1.f;
        r.clip_blocked = 0;
        if (!r.jump_pos)
        {
            // a stock jump (pounce, attack jump, siege jump-up) ends a chain and the carry
            if (r.kind != eNlcPosNone)
                nlc_pos_stop("attack jump");
            nlc_pos_end_carry("attack jump");
        }
    }
    else if (!jumping && r.was_jumping)
    {
        const bool hit = jc->nlc_hit_done();
        if (r.jump_pos) // 26.2: the snarl window (set_state_sound)
            r.pos_jump_end_at = now;
        if (!r.jump_pos && p.juke_after_attack) // 24
            r.juke_hold_until = now + p.juke_after_attack;
        if (p.jump_log)
        {
            LPCSTR kind = r.jump_pos ? nlc_pos_kind_name(r.kind != eNlcPosNone ? r.kind : eNlcPosApproach) :
                                       (nlc_siege_active() ? "siege" : (r.jump_tag ? r.jump_tag : "attack")); // 30.2
            const bool quick = !r.jump_pos && hit && r.ground_on_hit.valid();
            // 12.4: the touch-down (first grounding) apart from the end of the landing clip
            string128 touch;
            if (jc->nlc_touched() && jc->nlc_touch_ms() >= r.jump_start)
            {
                const float td = r.jump_from.distance_to_xz(jc->nlc_touch_pos());
                // 14.1: a touch-down under 30 % of the plan is a stuck launch (it hung in the air over its take-off point)
                xr_sprintf(touch, "touch-down %.1f m at %u ms%s", td, jc->nlc_touch_ms() - r.jump_start,
                           jc->nlc_plan_len() > 2.f && td < 0.3f * jc->nlc_plan_len() ? ", STUCK" : "");
            }
            else
                xr_strcpy(touch, "no touch-down");
            Msg("~ [jump_hit] [%s]: %s jump from %.1f m: %u ms, moved %.1f m (%s), hit %s, clip hits blocked %u, relaunches %u, end %s, landing %s", cName().c_str(), kind,
                r.jump_dist0, now - r.jump_start, r.jump_from.distance_to_xz(Position()), touch, !hit ? "no" : (jc->nlc_clip_hit_done() ? "yes (clip)" : "yes (in-jump)"),
                r.clip_blocked, u32(jc->nlc_relaunches()), jc->nlc_end_reason() ? jc->nlc_end_reason() : "?", quick ? "quick (hit)" : "stock");
        }
        // C-A / S-C (docs/CHIMERA_SNORK_REDESIGN.md 4.1, 3.3): turn fast after the landing (the bloodsucker's melee-dodge
        // hook, nlc_set_turn_boost: run and turn clips); miss_only limits it to a stock attack jump that missed
        // 13.3: after a juke its own boost (it lands facing 50-65 deg off the enemy)
        const bool juke_landed = r.jump_pos && r.kind == eNlcPosJuke;
        const Fvector2 lt = juke_landed ? p.land_turn_juke : p.land_turn;
        const bool missed_attack = !r.jump_pos && !hit;
        if (lt.x > 1.001f && lt.y > 0.f && g_Alive() && !nlc_siege_active() && (juke_landed || !p.land_turn_miss_only || missed_attack) &&
            !(p.land_turn_skip_miss && missed_attack) && // 25.1: a missed leap turns at its normal speed (the opening)
            nlc_turn_boost_k() < lt.x) // a stronger running boost (melee dodge) stays
        {
            nlc_set_turn_boost(lt.x, u32(lt.y));
            if (p.jump_log)
                Msg("~ [jump_hit] [%s]: land turn x%.2f for %u ms%s", cName().c_str(), lt.x, u32(lt.y), juke_landed ? " (juke)" : "");
        }
        if (r.leg_flying)
        {
            r.leg_flying = false;
            r.leg_factor = 0.f;
            const float planned = r.leg_from.distance_to_xz(r.leg_to);
            const float moved = r.leg_from.distance_to_xz(Position());
            if (moved < 0.5f * planned)
                ++r.grounded;
            POS_LOG("~ [posjump] [%s]: %s leg landed: moved %.1f of %.1f m in %u ms, %.1f m from the enemy, hit %s, end %s", cName().c_str(), nlc_pos_kind_name(r.kind), moved,
                    planned, now - r.leg_start, enemy ? Position().distance_to_xz(enemy->Position()) : -1.f, hit ? "yes" : "no", jc->nlc_end_reason() ? jc->nlc_end_reason() : "?");
            if (r.kind != eNlcPosNone)
            {
                if (r.grounded >= 2)
                    nlc_pos_stop("stayed on the ground twice");
                else if (r.legs_left == 0 || r.leg_last)
                    nlc_pos_chain_end("legs done", true);
                else
                {
                    const bool pause = r.kind != eNlcPosPursuit && ::Random.randF() < p.pause_chance;
                    r.next_leg_at = now + (r.kind == eNlcPosPursuit ? u32(p.gap_ms.x) : (pause ? rnd_ms(p.pause_ms) : rnd_ms(p.gap_ms)));
                }
            }
        }
    }
    else if (!jumping && !r.was_jumping && r.leg_flying && now > r.leg_start + 150)
    {
        // a leg whose jump ended before this update saw it start (the jump control's bail-outs): no falling edge
        r.leg_flying = false;
        r.leg_factor = 0.f;
        POS_LOG("~ [posjump] [%s]: %s leg never flew (end %s)", cName().c_str(), nlc_pos_kind_name(r.kind), jc->nlc_end_reason() ? jc->nlc_end_reason() : "?");
        nlc_pos_stop("leg never flew");
    }
    r.was_jumping = jumping;
}

void CBaseMonster::nlc_pos_update()
{
    const SNlcPosParams& p = m_nlc_pos_p;
    SNlcPos& r = m_nlc_pos;
    const u32 now = Device.dwTimeGlobal;

    // the sniff: its end, or an interruption (an enemy, a hit, a sound changed the state)
    if (r.sniff_active)
    {
        if (!com_man().seq_active())
        {
            r.sniff_active = false;
            if (p.corpse_log)
                Msg("~ [corpse] [%s]: sniff (%s) ended after %u ms", cName().c_str(), r.sniff_why, now - r.sniff_start);
        }
        else if (StateMan)
        {
            const EMonsterState st = StateMan->get_state_type();
            if (!g_Alive() || !(is_state(st, eStateEat) || is_state(st, eStateHearInterestingSound)))
            {
                com_man().seq_stop();
                r.sniff_active = false;
                if (p.corpse_log)
                    Msg("~ [corpse] [%s]: sniff (%s) cut after %u ms (state changed)", cName().c_str(), r.sniff_why, now - r.sniff_start);
            }
        }
    }

    if (!p.enabled && !p.jump_log)
        return;

    const CEntityAlive* enemy = EnemyMan.get_enemy();
    nlc_pos_track_jumps(enemy);
    if (!p.enabled)
        return;

    if (!g_Alive())
    {
        nlc_pos_stop("death");
        nlc_pos_end_carry("death");
        return;
    }

    // ground speed over 0.2 s windows (tushkano W7); the carry's covered distance
    if (now >= r.gs_time + 200)
    {
        const Fvector pos = Position();
        if (r.gs_time)
        {
            const float d = r.gs_pos.distance_to_xz(pos);
            r.ground_speed = d / (float(now - r.gs_time) / 1000.f);
            if (r.carry_start)
                r.carry_dist += d;
        }
        r.gs_pos = pos;
        r.gs_time = now;
    }

    // the enemy: a new one resets the history and the first roll
    if (enemy && enemy->ID() != r.enemy_id)
    {
        if (r.kind != eNlcPosNone)
            nlc_pos_stop("enemy changed");
        r.enemy_id = enemy->ID();
        r.hist_n = 0;
        for (u32 i = 0; i < 8; ++i)
            r.hist_time[i] = 0;
        r.enemy_prev_time = 0;
        r.next_roll_at = now + u32(::Random.randF(0.f, p.roll_ms.y));
    }
    if (enemy && now >= r.hist_next)
    {
        r.hist_next = now + 250;
        const u32 i = r.hist_n++ % 8;
        r.dist_hist[i] = Position().distance_to_xz(enemy->Position());
        r.hist_time[i] = now;
        const Fvector e = enemy->Position();
        if (r.enemy_prev_time)
        {
            const float dt = float(now - r.enemy_prev_time) / 1000.f;
            r.enemy_vel.set((e.x - r.enemy_prev.x) / dt, 0.f, (e.z - r.enemy_prev.z) / dt);
        }
        r.enemy_prev = e;
        r.enemy_prev_time = now;
    }

    nlc_pos_update_carry();

    // 16.2: the hit window closes: log why no juke came of it (a juke roll clears hit_until)
    if (r.hit_until && now >= r.hit_until)
    {
        POS_LOG("~ [posjump] [%s]: hit window closed without a juke roll (%s)", cName().c_str(), r.hit_why ? r.hit_why : "no check ran");
        r.hit_until = 0;
        r.hit_why = nullptr;
    }
    const bool hit_open = r.hit_until && m_nlc_pos_p.hit_juke > 0.f;

    if (com_man().is_jumping() || r.leg_flying)
    {
        if (hit_open)
            r.hit_why = "jumping";
        return;
    }

    LPCSTR reason;
    if (r.kind != eNlcPosNone)
    {
        if (hit_open)
            r.hit_why = "chain running";
        if (!nlc_pos_common_ok(enemy, reason))
            nlc_pos_stop(reason);
        else if (enemy->ID() != r.enemy_id)
            nlc_pos_stop("enemy changed");
        else if (now >= r.next_leg_at)
            nlc_pos_next_leg(enemy);
        return;
    }

    if (now < r.next_check_at)
        return;
    r.next_check_at = now + 250;
    if (!nlc_pos_common_ok(enemy, reason))
    {
        if (hit_open)
            r.hit_why = reason;
        return;
    }
    nlc_pos_try_start(enemy);
}

//////////////////////////////////////////////////////////////////////////
// check-corpse sniff (3.5)
//////////////////////////////////////////////////////////////////////////

u32 CBaseMonster::nlc_eat_sniff_ms()
{
    const SNlcPosParams& p = m_nlc_pos_p;
    if (p.sniff_chance <= 0.f || ::Random.randF() >= p.sniff_chance)
        return 0;
    MotionID motion;
    float len = 0.f;
    if (!anim().get_animation_info(eAnimCheckCorpse, 0, motion, len) || len <= 0.f)
        return 0;
    m_nlc_pos.sniff_why = "eat";
    // the time-out ends before the clip so the step does not start it a second time
    const float ms = len / p.sniff_speed * 1000.f;
    return u32(ms > 650.f ? ms - 150.f : ms * 0.75f);
}

void CBaseMonster::nlc_sniff_run()
{
    SNlcPos& r = m_nlc_pos;
    if (com_man().seq_active())
        return;
    const MotionID motion = anim().get_motion_id(eAnimCheckCorpse);
    if (!motion.valid())
        return;
    com_man().seq_run(motion, m_nlc_pos_p.sniff_speed);
    if (com_man().seq_active() && !r.sniff_active)
    {
        r.sniff_active = true;
        r.sniff_start = Device.dwTimeGlobal;
        if (m_nlc_pos_p.corpse_log)
            Msg("~ [corpse] [%s]: sniff (%s) starts, speed %.2f", cName().c_str(), r.sniff_why, m_nlc_pos_p.sniff_speed);
    }
}

void CBaseMonster::nlc_on_notice(LPCSTR why, const Fvector& point, u32 serial)
{
    SNlcPos& r = m_nlc_pos;
    r.corpse_notice = m_nlc_pos_p.corpse_sniff && why && !xr_strcmp(why, "corpse");
    r.corpse_serial = serial;
    r.corpse_point = point;
}

u32 CBaseMonster::nlc_take_corpse_sniff(u32 serial, Fvector& point)
{
    SNlcPos& r = m_nlc_pos;
    if (!r.corpse_notice || serial != r.corpse_serial)
        return 0;
    r.corpse_notice = false;
    MotionID motion;
    float len = 0.f;
    if (!anim().get_animation_info(eAnimCheckCorpse, 0, motion, len) || len <= 0.f)
        return 0;
    point = r.corpse_point;
    r.sniff_why = "pack mate";
    const float ms = len / m_nlc_pos_p.sniff_speed * 1000.f;
    return u32(ms > 650.f ? ms - 150.f : ms * 0.75f);
}
