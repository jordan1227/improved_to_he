////////////////////////////////////////////////////////////////////////////
// NLC: evasion pass (docs/DESIGN_monster_movement_under_fire.md)
//
// The threat test (does the enemy watch, aim at or lock on this monster), the zigzag approach of charging
// species, the side-guard helper (moves toward or away from a watching enemy, never across its line of sight),
// the dodge speed factor and the lateral-run sampler. Every feature has its own key and defaults to off;
// [monster_evasion] in game_relations.ltx holds the shared values, a monster section overrides them.
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "base_monster.h"
#include "../ai_monster_squad.h"
#include "../ai_monster_squad_manager.h"
#include "../control_manager.h"
#include "../control_manager_custom.h"
#include "../controlled_entity.h"
#include "../control_movement_base.h"
#include "../control_path_builder.h"
#include "../control_path_builder_base.h"
#include "../monster_home.h"
#include "../monster_velocity_space.h"
#include "../../../actor.h"
#include "../../../ActorEffector.h"
#include "../../../ai_space.h"
#include "../../../ai_object_location.h"
#include "../../../ef_storage.h"
#include "../../../ef_pattern.h"
#include "../../../enemy_manager.h"
#include "../../../memory_manager.h"
#include "../../../hudmanager.h"
#include "../../../HudItem.h"
#include "../../../inventory.h"
#include "../../../level.h"
#include "../../../movement_manager.h"
#include "../../../restricted_object.h"
#include "../../../Weapon.h"
#include "../../../WeaponKnife.h"
#include "../../../WeaponBinoculars.h"
#include "../../../../Include/xrRender/Kinematics.h"
#include "level_graph.h"
#include "../state_manager.h"
#include "../state_defs.h"

bool CBaseMonster::s_nlc_evade_debug = false;
bool CBaseMonster::s_nlc_restr_debug = false;
bool CBaseMonster::s_nlc_flee_debug = false;
LPCSTR CBaseMonster::s_nlc_restr_why = nullptr;
u16 CBaseMonster::s_nlc_restr_zone = u16(-1);

// The anomaly detector changes the restrictions whenever an anomaly comes within its range or is forgotten, a lunge changes them
// twice. The state manager was started over each time: grabs, leaps, runs to cover and rings round the enemy ended in the middle
// (docs/BURER_REDESIGN.md 8.33). In a fight only the path is built anew. Not for changes by scripts and smart terrains (no
// s_nlc_restr_why), not outside of the attack (and the panic, key nlc_restr_keep_panic): rest and the thralls of a controller start over as before
bool CBaseMonster::nlc_restr_fighting()
{
    if (!StateMan || getDestroy() || !g_Alive() || !EnemyMan.get_enemy() || GetScriptControl())
        return false;
    const u32 state = StateMan->nlc_top_state();
    return state == eStateAttack || state == eStateVampire_Execute || (state == eStatePanic && m_nlc_flee_p.keep_panic);
}

bool CBaseMonster::nlc_restr_goes_on() { return m_nlc_evade_p.enabled && m_nlc_evade_p.restr_keep && s_nlc_restr_why && nlc_restr_fighting(); }

void CBaseMonster::nlc_restr_watch()
{
    m_nlc_restr_left = 3000;
    m_nlc_restr_last = Device.dwTimeGlobal;
    m_nlc_restr_stuck = 0;
}

void CBaseMonster::nlc_restr_restart()
{
    m_nlc_restr_left = 0;
    if (!StateMan)
        return;
    if (s_nlc_restr_debug && !getDestroy() && g_Alive() && EnemyMan.get_enemy())
        nlc_restr_log(nlc_flee_in_panic() ? "its flight starts over" : "its behaviour starts over in a fight");
    if (nlc_flee_in_panic())
        ++m_nlc_flee.restarts;
    StateMan->reinit();
}

void CBaseMonster::nlc_restr_check()
{
    if (!m_nlc_restr_left)
        return;
    const u32 now = Device.dwTimeGlobal;
    const u32 passed = now - m_nlc_restr_last;
    m_nlc_restr_last = now;
    if (!nlc_restr_fighting())
    {
        m_nlc_restr_left = 0;
        return;
    }
    // a jump, a lunge or a grab leads it: its own target is a stale one meanwhile
    if (control().is_captured(ControlCom::eControlPath))
    {
        m_nlc_restr_stuck = 0;
        return;
    }
    const u32 node = path().get_target_found_node();
    bool closed = !movement().restrictions().accessible(path().get_target_found()) || (ai().level_graph().valid_vertex_id(node) && !movement().restrictions().accessible(node));
    if (closed && !path().enabled())
    {
        m_nlc_restr_stuck = 0; // it stands on purpose; the watch waits: walking on to the closed point it would not move
        return;
    }
    m_nlc_restr_left = passed < m_nlc_restr_left ? m_nlc_restr_left - passed : 0;
    if (!closed)
    {
        m_nlc_restr_stuck = 0;
        return;
    }
    if (!m_nlc_restr_stuck)
        m_nlc_restr_stuck = _max(now, u32(1));
    m_nlc_restr_left = _max(m_nlc_restr_left, u32(1)); // the watch does not end while the point is closed
    if (now - m_nlc_restr_stuck < 400)
        return;
    if (nlc_flee_in_panic())
    {
        // a flight takes another way first
        if (now - m_nlc_flee.redo_start > 5000)
        {
            m_nlc_flee.redo_start = now;
            m_nlc_flee.redo_n = 0;
        }
        if (++m_nlc_flee.redo_n < 3)
        {
            m_nlc_restr_stuck = 0;
            path().prepare_builder();
            if (s_nlc_flee_debug)
                Msg("~ [flee] t=%u [%s] its way is closed now: another one (%u)", now, cName().c_str(), u32(m_nlc_flee.redo_n));
            return;
        }
    }
    s_nlc_restr_why = "stands at a closed point"; // for the log
    path().prepare_builder();
    nlc_restr_restart();
    s_nlc_restr_why = nullptr;
}

void CBaseMonster::nlc_restr_log(LPCSTR what) const
{
    if (!s_nlc_restr_debug)
        return;
    const CObject* zone = s_nlc_restr_zone != u16(-1) ? Level().Objects.net_Find(s_nlc_restr_zone) : nullptr;
    Msg("~ [restr] t=%u [%s] %s: %s [%s]", Device.dwTimeGlobal, cName().c_str(), what, s_nlc_restr_why ? s_nlc_restr_why : "changed by a script or the logic",
        zone ? zone->cName().c_str() : "-");
}
float CBaseMonster::s_nlc_wound_floor = 0.f;

#define EVADE_LOG(...) \
    do \
    { \
        if (s_nlc_evade_debug) \
            Msg(__VA_ARGS__); \
    } while (0)

namespace
{
constexpr LPCSTR EVADE_SECTION = "monster_evasion";

// [monster_evasion] value, overridden by the monster's own section
float evade_f(LPCSTR section, LPCSTR key, float def)
{
    const float shared = READ_IF_EXISTS(pSettings, r_float, EVADE_SECTION, key, def);
    return READ_IF_EXISTS(pSettings, r_float, section, key, shared);
}

bool evade_b(LPCSTR section, LPCSTR key, bool def)
{
    const bool shared = !!READ_IF_EXISTS(pSettings, r_bool, EVADE_SECTION, key, def);
    return !!READ_IF_EXISTS(pSettings, r_bool, section, key, shared);
}

Fvector2 evade_v2(LPCSTR section, LPCSTR key, Fvector2 def)
{
    const Fvector2 shared = READ_IF_EXISTS(pSettings, r_fvector2, EVADE_SECTION, key, def);
    Fvector2 v = READ_IF_EXISTS(pSettings, r_fvector2, section, key, shared);
    if (v.x < 0.f)
        v.x = 0.f;
    if (v.y < v.x)
        v.y = v.x;
    return v;
}

LPCSTR threat_text(u8 t)
{
    switch (t & 15)
    {
    case 0: return "none";
    case CBaseMonster::eThreatWatched: return "watched";
    case CBaseMonster::eThreatWatched | CBaseMonster::eThreatArmed: return "watched, armed";
    case CBaseMonster::eThreatWatched | CBaseMonster::eThreatArmed | CBaseMonster::eThreatAimed: return "watched, aimed";
    case CBaseMonster::eThreatWatched | CBaseMonster::eThreatArmed | CBaseMonster::eThreatAimed | CBaseMonster::eThreatLocked: return "watched, aimed, locked";
    case CBaseMonster::eThreatWatched | CBaseMonster::eThreatLocked: return "watched, locked";
    case CBaseMonster::eThreatWatched | CBaseMonster::eThreatArmed | CBaseMonster::eThreatLocked: return "watched, armed, locked";
    case CBaseMonster::eThreatArmed: return "armed (not watched)";
    default: return "other";
    }
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// config and lifecycle
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_evade_load(LPCSTR section)
{
    SNlcEvadeParams& p = m_nlc_evade_p;
    p = SNlcEvadeParams{};
    p.enabled = evade_b(section, "evade_enabled", true);
    p.watch_cone = deg2rad(std::clamp(evade_f(section, "evade_watch_cone", 55.f), 5.f, 170.f));
    p.aim_angle = deg2rad(std::clamp(evade_f(section, "evade_aim_angle", 12.f), 1.f, 90.f));
    p.zz_enabled = evade_b(section, "zz_enabled", false);
    p.zz_need_gun = std::clamp(int(evade_f(section, "zz_need_gun", 0.f)), 0, 3);
    p.zz_react_ms = u32(std::clamp(evade_f(section, "zz_react_ms", 0.f), 0.f, 5000.f));
    p.zz_dist = evade_v2(section, "zz_dist", Fvector2().set(8.f, 40.f));
    p.zz_speed_k = std::clamp(evade_f(section, "zz_speed_k", 1.2f), 1.f, 1.6f);
    p.zz_max_angle = deg2rad(std::clamp(evade_f(section, "zz_max_angle", 35.f), 0.f, 60.f));
    p.zz_leg_time = evade_v2(section, "zz_leg_time", Fvector2().set(500.f, 900.f));
    p.zz_leg_time.x = std::max(p.zz_leg_time.x, 200.f);
    p.zz_leg_time.y = std::max(p.zz_leg_time.y, p.zz_leg_time.x);
    p.zz_aim_leg_k = std::clamp(evade_f(section, "zz_aim_leg_k", 0.7f), 0.2f, 1.f);
    p.zz_lock_leg_k = std::clamp(evade_f(section, "zz_lock_leg_k", 0.5f), 0.2f, 1.f);
    p.zz_same_side = std::clamp(evade_f(section, "zz_same_side", 0.25f), 0.f, 1.f);
    p.zz_fire_switch = evade_b(section, "zz_fire_switch", true);
    p.zz_vs_npc = evade_b(section, "zz_vs_npc", false);
    p.zz_seen_grace = u32(std::clamp(evade_f(section, "zz_seen_grace", 800.f), 0.f, 5000.f));
    p.zz_chance = std::clamp(evade_f(section, "zz_chance", 1.f), 0.f, 1.f);
    p.zz_burst = evade_v2(section, "zz_burst", Fvector2().set(0.f, 0.f));
    p.zz_rest = evade_v2(section, "zz_rest", Fvector2().set(0.f, 0.f));
    p.zz_turn_share = std::clamp(evade_f(section, "zz_turn_share", 0.5f), 0.1f, 1.f);
    p.zz_min_leg_k = std::clamp(evade_f(section, "zz_min_leg_k", 1.5f), 0.f, 5.f);
    p.zz_heading_gate = deg2rad(std::clamp(evade_f(section, "zz_heading_gate", 60.f), 10.f, 180.f));
    p.zz_angle_rand = std::clamp(evade_f(section, "zz_angle_rand", 0.f), 0.f, 0.9f);
    p.zz_fake_chance = std::clamp(evade_f(section, "zz_fake_chance", 0.f), 0.f, 1.f);
    p.zz_boost_chance = std::clamp(evade_f(section, "zz_boost_chance", 0.f), 0.f, 1.f);
    p.zz_boost_k = std::clamp(evade_f(section, "zz_boost_k", 1.2f), 1.f, 1.6f);
    p.zz_pause_chance = std::clamp(evade_f(section, "zz_pause_chance", 0.f), 0.f, 1.f);
    p.zz_pause_ms = evade_v2(section, "zz_pause_ms", Fvector2().set(300.f, 500.f));
    p.zz_aim_switch = evade_b(section, "zz_aim_switch", false);
    p.anomaly_combat = evade_b(section, "anomaly_detect_combat", false);
    p.restr_keep = evade_b(section, "nlc_restr_keep", false);
    p.closed_nearest = evade_b(section, "nlc_closed_nearest", false);
    {
        SNlcFleeParams& f = m_nlc_flee_p;
        f = SNlcFleeParams{};
        f.enemy_ms = u32(std::clamp(evade_f(section, "nlc_panic_enemy_ms", 0.f), 0.f, 600000.f));
        f.enemy_dist = std::max(evade_f(section, "nlc_panic_enemy_dist", 0.f), 0.f);
        f.hold_ms = u32(std::clamp(evade_f(section, "nlc_panic_hold_ms", 0.f), 0.f, 60000.f));
        f.keep_panic = evade_b(section, "nlc_restr_keep_panic", false);
        f.best = evade_b(section, "nlc_flee_best", false);
        f.dist = std::clamp(evade_f(section, "nlc_flee_dist", 30.f), 10.f, 60.f);
        f.min_dist = std::clamp(evade_f(section, "nlc_flee_min", 6.f), 4.f, f.dist);
        f.rebuild_ms = u32(std::clamp(evade_f(section, "nlc_flee_rebuild_ms", 2000.f), 500.f, 10000.f));
        f.skip_home = evade_b(section, "nlc_flee_skip_home", false);
        f.stuck_ms = u32(std::clamp(evade_f(section, "nlc_flee_stuck_ms", 0.f), 0.f, 10000.f));
        f.corner_ms = u32(std::clamp(evade_f(section, "nlc_flee_corner_ms", 0.f), 0.f, 30000.f));
    }
    p.impact_damage = std::max(evade_f(section, "impact_slow_damage", 0.f), 0.f);
    p.impact_window = u32(std::clamp(evade_f(section, "impact_slow_window_ms", 500.f), 50.f, 3000.f));
    p.impact_k = std::clamp(evade_f(section, "impact_slow_k", 0.3f), 0.f, 0.9f);
    p.impact_k2 = std::clamp(evade_f(section, "impact_slow_k2", 0.5f), 0.f, 0.9f);
    p.impact_ms = u32(std::clamp(evade_f(section, "impact_slow_ms", 400.f), 0.f, 5000.f));
    p.impact_hold = std::clamp(evade_f(section, "impact_slow_hold", 0.75f), 0.f, 1.f);
    p.side_guard = evade_b(section, "side_guard", false);
    p.side_guard_angle = deg2rad(std::clamp(evade_f(section, "side_guard_angle", 30.f), 5.f, 85.f));
    p.side_guard_short = std::max(evade_f(section, "side_guard_short", 3.f), 0.f);
    p.run_attack_haste_k = std::clamp(evade_f(section, "run_attack_haste_k", 1.f), 1.f, 2.f);
    p.lunge_anomaly_commit = std::clamp(evade_f(section, "lunge_anomaly_commit", 0.f), 0.f, 1.f);

    // NLC siege pass 2: suppression (docs/DESIGN_monster_siege_pass2.md 11); the policy is per monster section only
    {
        LPCSTR pol = READ_IF_EXISTS(pSettings, r_string, section, "supp_policy", "none");
        if (!xr_strcmp(pol, "cover"))
            p.supp_policy = eSuppCover;
        else if (!xr_strcmp(pol, "panic"))
            p.supp_policy = eSuppPanic;
        else if (!xr_strcmp(pol, "ignore"))
            p.supp_policy = eSuppIgnore;
        else
        {
            if (xr_strcmp(pol, "none"))
                Msg("! [evade] [%s]: unknown supp_policy [%s], using none", section, pol);
            p.supp_policy = eSuppNone;
        }
    }
    p.supp_decay = std::clamp(evade_f(section, "supp_decay", 0.35f), 0.01f, 5.f);
    p.supp_hit = std::clamp(evade_f(section, "supp_hit", 0.5f), 0.f, 2.f);
    p.supp_near = std::clamp(evade_f(section, "supp_near", 0.25f), 0.f, 2.f);
    p.supp_aim = std::clamp(evade_f(section, "supp_aim", 0.15f), 0.f, 2.f);
    p.supp_lock = std::clamp(evade_f(section, "supp_lock", 0.3f), 0.f, 2.f);
    p.supp_pack = std::clamp(evade_f(section, "supp_pack", 0.4f), 0.f, 2.f);
    p.supp_threshold = std::clamp(evade_f(section, "supp_threshold", 0.6f), 0.05f, 2.f);
    p.statue_ms = u32(std::clamp(evade_f(section, "statue_ms", 1500.f), 500.f, 10000.f));

    s_nlc_evade_debug = !!READ_IF_EXISTS(pSettings, r_bool, EVADE_SECTION, "evade_debug_log", false);
    s_nlc_restr_debug = !!READ_IF_EXISTS(pSettings, r_bool, EVADE_SECTION, "restr_debug_log", false);
    s_nlc_flee_debug = !!READ_IF_EXISTS(pSettings, r_bool, EVADE_SECTION, "flee_debug_log", false);
    s_nlc_wound_floor = std::clamp(READ_IF_EXISTS(pSettings, r_float, EVADE_SECTION, "monster_wound_floor", 0.f), 0.f, 1.f);
}

void CBaseMonster::nlc_evade_reset() { m_nlc_evade = SNlcEvade{}; }

// the enemy changed (or appeared): drop the zigzag, the threat cache and the dodge factor
bool CBaseMonster::nlc_evade_sync(const CEntityAlive* enemy)
{
    if (!enemy)
        return false;
    if (enemy->ID() != m_nlc_evade.enemy_id)
    {
        const bool was_on = m_nlc_evade.zz_on;
        nlc_evade_reset();
        m_nlc_evade.enemy_id = enemy->ID();
        if (was_on)
            EVADE_LOG("~ [evade] [%s]: zigzag stop (enemy changed)", cName().c_str());
    }
    return true;
}

//////////////////////////////////////////////////////////////////////////
// panic and flight (docs/MUTANT_FLEE_DESIGN.md)
//////////////////////////////////////////////////////////////////////////

#define FLEE_LOG(...) \
    do \
    { \
        if (s_nlc_flee_debug) \
            Msg(__VA_ARGS__); \
    } while (0)

// a script that forces the panic (threshold 1: the Puzyrok, the balloon artefact) wins
bool CBaseMonster::nlc_flee_cornered() const { return Device.dwTimeGlobal < m_nlc_flee.corner_until && panic_threshold() < 0.999f; }

bool CBaseMonster::nlc_flee_in_panic() { return StateMan && StateMan->nlc_top_state() == eStatePanic; }

void CBaseMonster::nlc_flee_run_start()
{
    m_nlc_flee.ref = Position();
    m_nlc_flee.ref_time = Device.dwTimeGlobal + 1000; // it turns round first
}

void CBaseMonster::nlc_flee_run()
{
    const SNlcFleeParams& p = m_nlc_flee_p;
    SNlcFlee& f = m_nlc_flee;
    if (!p.best || !p.stuck_ms)
        return;
    const u32 now = Device.dwTimeGlobal;
    // led by something else (a jump, a hit), or told to stand
    if (!path().enabled() || control().is_captured(ControlCom::eControlPath))
    {
        f.ref = Position();
        f.ref_time = now;
        return;
    }
    if (Position().distance_to(f.ref) > 1.f)
    {
        f.ref = Position();
        f.ref_time = now;
        return;
    }
    if (now < f.ref_time + p.stuck_ms)
        return;

    f.ref_time = now;
    if (now - f.stuck_last > 8000)
        f.stuck_n = 0;
    f.stuck_last = now;
    const float dist = Position().distance_to(EnemyMan.get_enemy_position());
    if (++f.stuck_n < 3)
    {
        FLEE_LOG("~ [flee] t=%u [%s] stuck %.1f s, new way (%u of 2)", now, cName().c_str(), float(p.stuck_ms) / 1000.f, u32(f.stuck_n));
        path().nlc_flee_new_way();
        return;
    }
    f.stuck_n = 0;
    if (p.corner_ms && dist < 15.f && panic_threshold() < 0.999f && enemy_accessible())
    {
        f.corner_until = now + p.corner_ms;
        FLEE_LOG("~ [flee] t=%u [%s] cornered, enemy at %.1f m: attacks for %.1f s", now, cName().c_str(), dist, float(p.corner_ms) / 1000.f);
        return;
    }
    FLEE_LOG("~ [flee] t=%u [%s] stuck again, enemy at %.1f m: a random way", now, cName().c_str(), dist);
    path().nlc_flee_give_up(2000);
}

void CBaseMonster::nlc_flee_watch()
{
    SNlcFlee& f = m_nlc_flee;
    if (!s_nlc_flee_debug || !StateMan)
        return;
    const u32 state = StateMan->nlc_top_state();
    if (state == u32(-1)) // it starts over: the next update tells
        return;
    const u32 now = Device.dwTimeGlobal;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (state == eStatePanic)
    {
        if (f.on)
        {
            f.ran += Position().distance_to_xz(f.last);
            f.last = Position();
            return;
        }
        if (!enemy)
            return;
        f.on = true;
        f.start = now;
        f.restarts = 0;
        f.ran = 0.f;
        f.last = Position();
        f.dist0 = Position().distance_to(enemy->Position());

        xr_vector<const CEntityAlive*> list;
        EnemyMan.nlc_panic_enemies(list);
        string512 names{};
        for (const CEntityAlive* e : list)
        {
            string128 one;
            xr_sprintf(one, "%s[%s] %.0f m", names[0] ? ", " : "", e->cName().c_str(), e->Position().distance_to(Position()));
            if (xr_strlen(names) + xr_strlen(one) + 1 >= sizeof(names))
                break;
            xr_strcat(names, one);
        }
        ai().ef_storage().non_alife().member_item() = 0;
        ai().ef_storage().non_alife().enemy_item() = 0;
        ai().ef_storage().non_alife().member() = this;
        ai().ef_storage().non_alife().enemy() = enemy;
        const float chance = ai().ef_storage().m_pfVictoryProbability->ffGetValue() / 100.f;
        Msg("~ [flee] t=%u [%s] panics: %u enemies counted (%u known): %s; chance against one %.2f, threshold %.2f, health %.2f, target [%s] %.1f m", now, cName().c_str(),
            u32(list.size()), u32(memory().enemy().objects().size()), names, chance, panic_threshold(), conditions().GetHealth(), enemy->cName().c_str(), f.dist0);
        return;
    }
    if (!f.on)
        return;
    f.on = false;
    LPCSTR why = nlc_flee_cornered() ? "cornered" : !enemy ? "enemy lost" : state == eStateAttack ? "attack" : "other state";
    Msg("~ [flee] t=%u [%s] panic over after %.1f s: %s (state %u); ran %.0f m, distance %.0f -> %.0f m, restarts %u", now, cName().c_str(), float(now - f.start) / 1000.f, why,
        state, f.ran, f.dist0, enemy ? enemy->Position().distance_to(Position()) : -1.f, f.restarts);
}

//////////////////////////////////////////////////////////////////////////
// A: threat test
//////////////////////////////////////////////////////////////////////////

bool CBaseMonster::nlc_enemy_eye(const CEntityAlive* enemy, Fvector& eye, Fvector& view) const
{
    if (!enemy)
        return false;

    if (const CActor* actor = smart_cast<const CActor*>(enemy))
    {
        CActor* a = const_cast<CActor*>(actor);
        eye = a->Cameras().Position();
        view = a->Cameras().Direction();
        return true;
    }

    // NPC: head position (as anti_aim_ability), body direction; no skeleton or head bone: eye height above the feet
    CEntityAlive* e = const_cast<CEntityAlive*>(enemy);
    pcstr bone = "bip01_head";
    if (CBaseMonster* monster = smart_cast<CBaseMonster*>(e))
        bone = monster->get_head_bone_name();
    IKinematics* K = e->Visual() ? smart_cast<IKinematics*>(e->Visual()) : nullptr;
    if (K && K->LL_BoneID(bone) != BI_NONE)
        eye = get_head_position(e);
    else
    {
        eye = enemy->Position();
        eye.y += 1.6f;
    }
    view = enemy->Direction();
    return true;
}

bool CBaseMonster::nlc_enemy_armed(const CEntityAlive* enemy) const
{
    const CInventoryOwner* owner = smart_cast<const CInventoryOwner*>(enemy);
    if (!owner)
        return false;
    PIItem item = owner->inventory().ActiveItem();
    if (!item)
        return false;
    return smart_cast<CWeapon*>(item) && !smart_cast<CWeaponKnife*>(item) && !smart_cast<CWeaponBinoculars*>(item);
}

u8 CBaseMonster::nlc_threat()
{
    SNlcEvade& e = m_nlc_evade;
    const SNlcEvadeParams& p = m_nlc_evade_p;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || !p.enabled)
    {
        e.threat = 0;
        return 0;
    }
    nlc_evade_sync(enemy);

    const u32 now = Device.dwTimeGlobal;
    if (now < e.threat_next)
        return e.threat;
    e.threat_next = now + 200;

    u8 t = 0;
    Fvector eye, view;
    if (nlc_enemy_eye(enemy, eye, view))
    {
        const bool armed = nlc_enemy_armed(enemy);
        Fvector c;
        Center(c);
        Fvector to;
        to.sub(c, eye);
        const float range = to.magnitude();
        const float ang = angle_between_vectors(view, to);
        const float limit = nlc_watch_limit(enemy);
        if (ang < p.watch_cone && !(limit > 0.f && range > limit))
        {
            bool clear = range < EPS_L;
            if (!clear)
            {
                Fvector dir = to;
                dir.div(range);
                collide::rq_result R;
                clear = !Level().ObjectSpace.RayPick(eye, dir, range, collide::rqtStatic, R, this);
                // NLC siege pass 3: a monster holding foliage cover is seen through the leaves (RayPick stops at any face)
                if (!clear && nlc_siege_soft_hold())
                    clear = nlc_siege_see_through(eye, c);
            }
            if (clear)
            {
                t |= eThreatWatched;
                e.last_watched = now;
                if (armed && ang < p.aim_angle)
                    t |= eThreatAimed;
                if (smart_cast<const CActor*>(enemy) && HUD().GetCurrentRayQuery().O == this)
                    t |= eThreatLocked;
            }
        }
        if (armed)
            t |= eThreatArmed; // reported even when the monster is out of view
    }

    if (t != e.threat)
        EVADE_LOG("~ [evade] [%s]: threat %s -> %s", cName().c_str(), threat_text(e.threat), threat_text(t));
    e.threat = t;
    return t;
}

bool CBaseMonster::nlc_side_guard_watched() { return nlc_side_guard_on() && (nlc_threat() & eThreatWatched); }

//////////////////////////////////////////////////////////////////////////
// B: side guard
//////////////////////////////////////////////////////////////////////////

// a move from here to `pt` is lateral when it is longer than side_guard_short, deviates more than
// side_guard_angle from straight toward or straight away from the enemy, or needs a bent path
bool CBaseMonster::nlc_guard_lateral(const Fvector& pt, const CEntityAlive* enemy) const
{
    const SNlcEvadeParams& p = m_nlc_evade_p;
    const Fvector me = Position();

    Fvector m;
    m.sub(pt, me);
    m.y = 0.f;
    if (m.magnitude() <= p.side_guard_short)
        return false;

    Fvector r;
    r.sub(me, enemy->Position());
    r.y = 0.f;
    if (r.square_magnitude() < EPS_L)
        return false;

    const float a = angle_between_vectors(m, r);
    if (std::min(a, PI - a) > p.side_guard_angle)
        return true;

    const u32 mine = ai_location().level_vertex_id();
    if (ai().level_graph().valid_vertex_id(mine) && !ai().level_graph().valid_vertex_id(ai().level_graph().check_position_in_direction(mine, me, pt)))
        return true;
    return false;
}

//////////////////////////////////////////////////////////////////////////
// C: zigzag approach
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_zz_stop(const char* reason)
{
    SNlcEvade& e = m_nlc_evade;
    e.zz_leg = false;
    if (e.zz_legs_left == u32(-1))
        e.zz_legs_left = 0; // a continuous zigzag rolls again next time; a burst keeps its count and rest
    if (!e.zz_on)
        return;
    e.zz_on = false;
    nlc_clear_dodge();
    EVADE_LOG("~ [evade] [%s]: zigzag stop (%s)", cName().c_str(), reason);
}

bool CBaseMonster::nlc_zz_target(Fvector& pos, u32& node)
{
    const SNlcEvadeParams& p = m_nlc_evade_p;
    if (!p.enabled || !p.zz_enabled)
        return false; // every species without the key leaves here

    SNlcEvade& e = m_nlc_evade;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || !enemy->g_Alive())
    {
        nlc_zz_stop("no enemy");
        return false;
    }
    nlc_evade_sync(enemy);

    const u32 now = Device.dwTimeGlobal;
    const Fvector me = Position();
    Fvector dir;
    dir.sub(enemy->Position(), me);
    dir.y = 0.f;
    const float dist = dir.magnitude();

    // gate; the monster's own "sees the enemy now" flickers between vision updates, so it holds for zz_seen_grace
    if (EnemyMan.see_enemy_now())
        e.zz_seen_until = now + p.zz_seen_grace;
    const char* why = nullptr;
    u8 th = 0;
    if (nlc_siege_active() || m_nlc_siege.want)
        why = "siege";
    else if (is_jumping())
        why = "jumping";
    else if (!smart_cast<const CActor*>(enemy) && !p.zz_vs_npc)
        why = "npc enemy";
    else if (now >= e.zz_seen_until)
        why = "enemy not seen";
    else if (dist < p.zz_dist.x)
        why = "close";
    else if (dist > p.zz_dist.y)
        why = "far";
    else
    {
        th = nlc_threat();
        bool ok;
        switch (p.zz_need_gun)
        {
        case 3:
        {
            // aiming down sights at it (watched, armed, the weapon zoomed) or the crosshair ray on it
            // NLC polish pass: an NPC has neither; its aim cone counts (only reached with zz_vs_npc)
            if (!smart_cast<const CActor*>(enemy))
            {
                ok = (th & eThreatAimed) != 0;
                break;
            }
            bool ads = false;
            if ((th & eThreatWatched) && (th & eThreatArmed))
                if (const CInventoryOwner* owner = smart_cast<const CInventoryOwner*>(enemy))
                    if (CWeapon* w = smart_cast<CWeapon*>(owner->inventory().ActiveItem()))
                        ads = w->IsZoomed();
            ok = ads || (th & eThreatLocked);
            break;
        }
        case 2: ok = (th & eThreatAimed) != 0; break;
        case 1: ok = (th & eThreatWatched) && (th & eThreatArmed); break;
        default: ok = (th & eThreatWatched) != 0; break;
        }
        if (ok)
        {
            if (!e.zz_ok_since)
                e.zz_ok_since = now;
            // reaction time: the first leg only after the trigger held zz_react_ms
            if (!e.zz_on && now < e.zz_ok_since + p.zz_react_ms)
                why = "reacting";
            else
                e.zz_threat_until = now + 1000;
        }
        else
        {
            e.zz_ok_since = 0;
            if (!(e.zz_on && now < e.zz_threat_until))
                why = "not threatened";
        }
    }
    if (why)
    {
        if (strcmp(why, "reacting"))
            e.zz_ok_since = 0; // the reaction time starts again after any other stop (enemy out of sight, far, ...)
        nlc_zz_stop(why);
        return false;
    }

    // NLC: the crosshair on it mid-leg: switch side early, once per leg (it was easy to lead)
    if (p.zz_aim_switch && e.zz_leg && !e.zz_aim_switched && (th & eThreatLocked) && now > e.zz_leg_start + 200)
    {
        e.zz_aim_switched = true;
        e.zz_flip = true;
        e.zz_leg_end = 0;
        EVADE_LOG("~ [evade] [%s]: zigzag: crosshair on it, early switch", cName().c_str());
    }

    // a new leg: none yet, the time is up, the target is reached, or a fire switch asked for one
    if (!e.zz_leg || now >= e.zz_leg_end || me.distance_to_xz(e.zz_target) < 1.5f)
    {
        // NLC: a short straight run between legs now and then (a steady rhythm was easy to lead)
        if (now < e.zz_pause_until)
        {
            e.zz_leg = false;
            nlc_clear_dodge();
            return false;
        }
        if (e.zz_leg && p.zz_pause_chance > 0.f && ::Random.randF() < p.zz_pause_chance)
        {
            e.zz_leg = false;
            nlc_clear_dodge();
            e.zz_pause_until = now + u32(::Random.randF(p.zz_pause_ms.x, p.zz_pause_ms.y));
            EVADE_LOG("~ [evade] [%s]: zigzag pause %u ms", cName().c_str(), e.zz_pause_until - now);
            return false;
        }
        // bursts (zz_burst, zz_rest, zz_chance): a straight run between bursts; a failed roll rests too
        if (e.zz_legs_left == 0)
        {
            if (now < e.zz_rest_until)
            {
                e.zz_leg = false;
                nlc_clear_dodge();
                return false;
            }
            if (p.zz_chance < 1.f && ::Random.randF() >= p.zz_chance)
            {
                e.zz_leg = false;
                nlc_clear_dodge();
                e.zz_rest_until = now + u32(std::max(::Random.randF(p.zz_rest.x, p.zz_rest.y), 1000.f));
                EVADE_LOG("~ [evade] [%s]: zigzag burst skipped (chance %.2f), straight %.1f s", cName().c_str(), p.zz_chance, float(e.zz_rest_until - now) / 1000.f);
                return false;
            }
            e.zz_legs_left = (p.zz_burst.y > 0.f) ? u32(std::max(::Random.randI(int(p.zz_burst.x), int(p.zz_burst.y) + 1), 1)) : u32(-1);
            if (p.zz_burst.y > 0.f)
                EVADE_LOG("~ [evade] [%s]: zigzag burst of %u legs", cName().c_str(), e.zz_legs_left);
        }

        // heading gate: a leg started while the body faces away became a U-turn on the run turn radius (cats circled away)
        {
            Fvector fwd = Direction();
            fwd.y = 0.f;
            if (fwd.square_magnitude() > EPS_L && angle_between_vectors(fwd, dir) > p.zz_heading_gate)
            {
                e.zz_leg = false;
                nlc_clear_dodge();
                if (now >= e.zz_log_next)
                {
                    e.zz_log_next = now + 1000;
                    EVADE_LOG("~ [evade] [%s]: zigzag waits: heading %.0f deg off the enemy", cName().c_str(), rad2deg(angle_between_vectors(fwd, dir)));
                }
                return false;
            }
        }

        float t = std::min(std::acos(1.f / p.zz_speed_k), p.zz_max_angle);
        if (p.side_guard)
            t = std::min(t, std::max(p.side_guard_angle - deg2rad(10.f), 0.f));
        if (t < deg2rad(2.f))
        {
            nlc_zz_stop("leg angle too small");
            return false;
        }

        s8 side;
        const bool flipped = e.zz_flip;
        if (!e.zz_on || e.zz_side == 0)
            side = s8(::Random.randI(2) ? 1 : -1);
        else if (flipped)
            side = s8(-e.zz_side);
        else
            side = (::Random.randF() < p.zz_same_side) ? e.zz_side : s8(-e.zz_side);

        float ms = ::Random.randF(p.zz_leg_time.x, p.zz_leg_time.y);
        if (th & eThreatAimed)
            ms *= p.zz_aim_leg_k;
        if (th & eThreatLocked)
            ms *= p.zz_lock_leg_k;
        ms = std::max(ms, 200.f);

        const SVelocityParam& run_v = move().get_velocity(MonsterMovement::eVelocityParameterRunNormal);
        const float v_run = run_v.velocity.linear;
        // turn rate: the side switch (2 t) has to fit in zz_turn_share of the leg at the run heading speed (boosted by k
        // like the speed, see SelectVelocities); slow-turning species get a smaller angle
        const float w_run = std::max(run_v.velocity.angular_real, 0.1f);
        t = std::min(t, 0.5f * p.zz_turn_share * w_run * p.zz_speed_k * ms / 1000.f);
        if (p.zz_angle_rand > 0.f)
            t *= ::Random.randF(1.f - p.zz_angle_rand, 1.f); // NLC: a different angle every leg
        if (t < deg2rad(5.f))
        {
            e.zz_leg = false;
            nlc_clear_dodge();
            return false; // too slow a turn for this leg time: straight
        }

        float len = v_run * m_nlc_speed_base * m_nlc_speed_bonus * p.zz_speed_k * ms / 1000.f;
        len = std::min(len, dist - p.zz_dist.x); // never closer than zz_dist.x to the enemy
        // a leg much shorter than the turn radius forces curves too tight to run: the path drops to walk speed
        const float min_len = std::max(1.5f, p.zz_min_leg_k * v_run / w_run);
        if (len < min_len)
        {
            if (len < 1.5f)
            {
                nlc_zz_stop("close");
                return false;
            }
            e.zz_leg = false;
            nlc_clear_dodge();
            if (now >= e.zz_log_next)
            {
                e.zz_log_next = now + 1000;
                EVADE_LOG("~ [evade] [%s]: zigzag leg too short (%.1f m < %.1f m), straight", cName().c_str(), len, min_len);
            }
            return false;
        }

        const u32 mine = ai_location().level_vertex_id();
        Fvector d = dir;
        d.div(dist);
        Fvector cand{};
        u32 cnode = u32(-1);
        auto leg_ok = [&](s8 sd) -> bool {
            const float a = float(sd) * t;
            const float cs = _cos(a), sn = _sin(a);
            Fvector ld;
            ld.set(d.x * cs - d.z * sn, 0.f, d.x * sn + d.z * cs);
            cand.mad(me, ld, len);
            if (!ai().level_graph().valid_vertex_position(cand))
                return false;
            cnode = ai().level_graph().vertex_id(cand);
            if (!ai().level_graph().valid_vertex_id(cnode))
                return false;
            cand = ai().level_graph().vertex_position(cnode);
            if (_abs(cand.y - me.y) > 3.f)
                return false;
            if (!movement().restrictions().accessible(cand) || !Home->at_home(cand))
                return false;
            if (!ai().level_graph().valid_vertex_id(mine))
                return false;
            return ai().level_graph().valid_vertex_id(ai().level_graph().check_position_in_direction(mine, me, cand));
        };

        bool changed_side = false;
        bool found = leg_ok(side);
        if (!found)
        {
            side = s8(-side);
            changed_side = true;
            found = leg_ok(side);
        }
        if (!found)
        {
            e.zz_leg = false;
            e.zz_flip = false;
            if (now >= e.zz_log_next)
            {
                e.zz_log_next = now + 1000;
                EVADE_LOG("~ [evade] [%s]: zigzag leg blocked (%.1f m, %.0f deg), straight", cName().c_str(), len, rad2deg(t));
            }
            return false;
        }

        e.zz_side = side;
        e.zz_flip = false;
        e.zz_target = cand;
        e.zz_node = cnode;
        e.zz_leg_start = now;
        e.zz_leg_end = now + u32(ms) + 300;
        e.zz_leg = true;
        e.zz_aim_switched = false;
        // NLC: a fake leg reverses early; a boosted leg starts with a short burst
        bool fake = false;
        if (p.zz_fake_chance > 0.f && ::Random.randF() < p.zz_fake_chance)
        {
            fake = true;
            e.zz_leg_end = now + u32(::Random.randI(150, 250));
            e.zz_flip = true;
        }
        e.zz_boost_until = (p.zz_boost_chance > 0.f && ::Random.randF() < p.zz_boost_chance) ? now + 300 : 0;
        if (e.zz_legs_left != u32(-1) && e.zz_legs_left > 0 && --e.zz_legs_left == 0)
            e.zz_rest_until = e.zz_leg_end + u32(::Random.randF(p.zz_rest.x, p.zz_rest.y)); // the rest starts after this leg
        if (!e.zz_on)
        {
            e.zz_on = true;
            EVADE_LOG("~ [evade] [%s]: zigzag start vs [%s] at %.1f m, threat %s", cName().c_str(), enemy->cName().c_str(), dist, threat_text(th));
        }
        EVADE_LOG("~ [evade] [%s]: zigzag leg %s %.0f deg, %.0f ms, %.1f m, k %.2f%s%s%s%s", cName().c_str(), side > 0 ? "right" : "left", rad2deg(t), ms, len, p.zz_speed_k,
            changed_side ? " (side flipped: blocked)" : (flipped ? " (fire switch)" : ""), (th & eThreatLocked) ? " (locked)" : ((th & eThreatAimed) ? " (aimed)" : ""),
            fake ? " (fake)" : "", e.zz_boost_until ? " (burst)" : "");
    }

    if (!e.zz_leg)
        return false;

    nlc_set_dodge(p.zz_speed_k * (now < e.zz_boost_until ? p.zz_boost_k : 1.f), 400); // refreshed every call; lapses 400 ms after the last one
    pos = e.zz_target;
    node = e.zz_node;
    return true;
}

// NLC: a hard hit slows the monster briefly (all species, impact_slow_damage = 0 off): health lost within
// impact_slow_window_ms; impact_slow_k at the threshold, impact_slow_k2 at twice it
void CBaseMonster::nlc_impact_hit(float lost)
{
    const SNlcEvadeParams& p = m_nlc_evade_p;
    if (!p.enabled || p.impact_damage <= 0.f || lost <= 0.f)
        return;
    SNlcEvade& e = m_nlc_evade;
    const u32 now = Device.dwTimeGlobal;
    if (now > e.impact_start + p.impact_window)
    {
        e.impact_start = now;
        e.impact_sum = 0.f;
    }
    const float before = e.impact_sum;
    e.impact_sum += lost;
    float k = 0.f;
    if (e.impact_sum >= 2.f * p.impact_damage && before < 2.f * p.impact_damage)
        k = p.impact_k2;
    else if (e.impact_sum >= p.impact_damage && before < p.impact_damage)
        k = p.impact_k;
    if (k > 0.f)
    {
        nlc_apply_move_slow(k, p.impact_ms, p.impact_hold);
        EVADE_LOG("~ [evade] [%s]: impact: %.2f health in %u ms, slowed %.0f%%", cName().c_str(), e.impact_sum, now - e.impact_start, k * 100.f);
    }
}

void CBaseMonster::nlc_zz_on_fire()
{
    SNlcEvade& e = m_nlc_evade;
    if (!e.zz_on || !m_nlc_evade_p.zz_fire_switch || e.zz_flip)
        return;
    if (Device.dwTimeGlobal <= e.zz_leg_start + 300)
        return;
    e.zz_flip = true;
    e.zz_leg_end = 0;
    EVADE_LOG("~ [evade] [%s]: zigzag fire switch", cName().c_str());
}

//////////////////////////////////////////////////////////////////////////
// B5: lateral sampler (diagnostics)
//////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////
// NLC siege pass 2: suppression, the statue check, the pack commit (docs/DESIGN_monster_siege_pass2.md 10, 11, 14)
//////////////////////////////////////////////////////////////////////////

float CBaseMonster::nlc_supp()
{
    SNlcSupp& s = m_nlc_supp;
    const u32 now = Device.dwTimeGlobal;
    // no decay while aimed at or right after a near miss (the decay outran the aim input: the meter never rose)
    if (now < s.no_decay_until)
        s.time = now;
    else if (s.value > 0.f && now > s.time)
    {
        s.value = std::max(s.value - m_nlc_evade_p.supp_decay * float(now - s.time) / 1000.f, 0.f);
        s.time = now;
    }
    return s.value;
}

void CBaseMonster::nlc_supp_add(float v, LPCSTR why)
{
    if (v <= 0.f || m_nlc_evade_p.supp_policy == eSuppNone || m_nlc_evade_p.supp_policy == eSuppIgnore || !g_Alive())
        return;
    SNlcSupp& s = m_nlc_supp;
    const float before = nlc_supp();
    s.value = std::min(before + v, 2.f);
    s.time = Device.dwTimeGlobal;
    const float th = m_nlc_evade_p.supp_threshold;
    if (before < th && s.value >= th)
        EVADE_LOG("~ [supp] [%s]: suppressed (%.2f, %s)", cName().c_str(), s.value, why);
}

bool CBaseMonster::nlc_supp_over()
{
    const u8 pol = m_nlc_evade_p.supp_policy;
    return pol != eSuppNone && pol != eSuppIgnore && nlc_supp() >= m_nlc_evade_p.supp_threshold;
}

void CBaseMonster::nlc_supp_on_near_miss()
{
    m_nlc_supp.no_decay_until = std::max(m_nlc_supp.no_decay_until, Device.dwTimeGlobal + 2000);
    nlc_supp_add(m_nlc_evade_p.supp_near, "near miss");
}

void CBaseMonster::nlc_supp_on_pack_death(const CBaseMonster* dead)
{
    if (dead && dead->Position().distance_to(Position()) < 20.f)
        nlc_supp_add(m_nlc_evade_p.supp_pack, "pack death");
}

// hit, near-missed (suppression), crosshair-locked by the enemy, or the actor reloading within 20 m
bool CBaseMonster::nlc_pack_commit_trigger()
{
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    const u32 now = Device.dwTimeGlobal;
    LPCSTR why = nullptr;
    if (HitMemory.get_last_hit_object() == enemy && now < HitMemory.get_last_hit_time() + 1000)
        why = "hit";
    else if (nlc_supp_over())
        why = "suppressed";
    else if (nlc_threat() & eThreatLocked)
        why = "aimed at";
    else if (enemy == Actor() && Position().distance_to(enemy->Position()) < 20.f)
    {
        if (const CHudItem* hi = smart_cast<const CHudItem*>(Actor()->inventory().ActiveItem()))
            if (hi->GetState() == CHUDState::eReload)
                why = "reloading";
    }
    if (why && now >= m_nlc_supp.log_next)
    {
        m_nlc_supp.log_next = now + 3000;
        EVADE_LOG("~ [probe] [%s]: pack commits (%s)", cName().c_str(), why);
    }
    return why != nullptr;
}

// a monster that stays put after a hit by its enemy (not biting, not jumping, not under control): logged, and the
// species policy moves it (siege: leave the spot; else the stock run-away; a dog pack commits)
void CBaseMonster::nlc_statue_update()
{
    SNlcSupp& s = m_nlc_supp;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || !g_Alive())
    {
        s.st_hit_at = 0;
        return;
    }
    const u32 now = Device.dwTimeGlobal;

    // aimed at: suppression builds up while the crosshair stays on it (the threat test runs at 200 ms)
    if (m_nlc_evade_p.supp_policy != eSuppNone && m_nlc_evade_p.supp_policy != eSuppIgnore && smart_cast<const CActor*>(enemy))
    {
        const u8 t = nlc_threat();
        const float dt = std::min(Device.fTimeDelta, 0.1f);
        if (t & (eThreatLocked | eThreatAimed))
            m_nlc_supp.no_decay_until = std::max(m_nlc_supp.no_decay_until, now + 300);
        if (t & eThreatLocked)
            nlc_supp_add(m_nlc_evade_p.supp_lock * dt, "crosshair");
        else if (t & eThreatAimed)
            nlc_supp_add(m_nlc_evade_p.supp_aim * dt, "aimed at");
    }

    const u32 hit_t = HitMemory.get_last_hit_time();
    if (hit_t > s.st_hit_seen)
    {
        s.st_hit_seen = hit_t;
        if (HitMemory.get_last_hit_object() == enemy && now < hit_t + 1000)
        {
            s.st_hit_at = hit_t;
            s.st_pos = Position();
        }
    }
    if (!s.st_hit_at)
        return;
    if (Position().distance_to_xz(s.st_pos) > 0.5f)
    {
        s.st_hit_at = 0; // it moved
        return;
    }
    if (now < s.st_hit_at + m_nlc_evade_p.statue_ms)
        return;
    s.st_hit_at = 0;
    // standing still is right while it bites, jumps or is driven by something else
    if (now < MeleeChecker.last_attempt_time() + 2500 || com_man().is_jumping() || (m_controlled && m_controlled->is_under_control()) || GetScriptControl())
        return;
    // species without a policy (burer casting, controller, giant, bloodsucker tactics) only get the log line
    const u8 pol = m_nlc_evade_p.supp_policy;
    if (pol == eSuppIgnore)
        return;
    LPCSTR react = "log only (no supp_policy)";
    if (pol != eSuppNone)
    {
        if (nlc_siege_active())
        {
            nlc_siege_burn_at(Position());
            m_nlc_siege.reselect = true;
            react = "siege: leave the spot";
        }
        else if (CMonsterSquad* squad = nlc_pack_hunter() ? monster_squad().get_squad(this) : nullptr)
        {
            squad->set_home_in_danger();
            react = "pack commits";
        }
        else
        {
            s.run_away_at = now;
            react = "run away";
        }
    }
    EVADE_LOG("~ [statue] [%s]: still %.1f s after a hit by [%s], state %s, siege %u: %s", cName().c_str(), float(m_nlc_evade_p.statue_ms) / 1000.f, enemy->cName().c_str(),
        StateMan ? make_xrstr(StateMan->get_state_type()).c_str() : "?", nlc_siege_script_state(), react);
}

void CBaseMonster::nlc_evade_update()
{
    nlc_statue_update(); // NLC siege pass 2
    nlc_flee_watch();

    if (!s_nlc_evade_debug || !nlc_side_guard_on())
        return;

    SNlcEvade& e = m_nlc_evade;
    const u32 now = Device.dwTimeGlobal;
    const CEntityAlive* enemy = EnemyMan.get_enemy();

    auto end_run = [&]() {
        if (e.lateral_since && now - e.lateral_since > 500)
            Msg("~ [evade] [%s]: lateral %.1f s, max %.0f deg, state %s", cName().c_str(), float(now - e.lateral_since) / 1000.f, e.lateral_max,
                StateMan ? make_xrstr(StateMan->get_state_type()).c_str() : "?");
        e.lateral_since = 0;
        e.lateral_max = 0.f;
    };

    if (!enemy)
    {
        end_run();
        return;
    }
    if (now < e.next_sample)
        return;
    e.next_sample = now + 500;
    nlc_evade_sync(enemy);

    bool lateral = false;
    float deg = 0.f;
    if (control().path_builder().is_moving_on_path() && (nlc_threat() & eThreatWatched))
    {
        Fvector d = Direction();
        d.y = 0.f;
        Fvector to;
        to.sub(enemy->Position(), Position());
        to.y = 0.f;
        if (d.square_magnitude() > EPS_L && to.square_magnitude() > EPS_L)
        {
            float a = angle_between_vectors(d, to);
            a = std::min(a, PI - a); // toward or away: 0, across: 90
            deg = rad2deg(a);
            lateral = a > m_nlc_evade_p.side_guard_angle;
        }
    }

    if (lateral)
    {
        if (!e.lateral_since)
        {
            e.lateral_since = now;
            e.lateral_max = 0.f;
        }
        e.lateral_max = std::max(e.lateral_max, deg);
    }
    else
        end_run();
}
