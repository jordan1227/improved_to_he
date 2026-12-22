////////////////////////////////////////////////////////////////////////////
// NLC: siege of an elevated enemy (docs/DESIGN_monster_elevation_siege.md)
//
// An enemy out of reach because of height (roof, ledge, vehicle) is besieged instead of the stock
// home-point shuffle: the monster waits at a point the enemy cannot see, near the enemy's ground point.
// Noise or sight keeps the enemy remembered (memory pin) for a per-species patience window; a pack
// that loses too many members gives up; a monster shot at moves out of sight; coming down near a
// waiting monster gets an instant attack, repeated bait gets an escalating delay.
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "base_monster.h"
#include "../ai_monster_squad.h"
#include "../ai_monster_squad_manager.h"
#include "../controlled_entity.h"
#include "../control_animation_base.h"
#include "../control_direction_base.h"
#include "../control_direction.h"
#include "../control_manager.h"
#include "../control_path_builder_base.h"
#include "../control_path_builder.h"
#include "../monster_cover_manager.h"
#include "../monster_home.h"
#include "../control_manager_custom.h"
#include "../../../actor.h"
#include "../../../hudmanager.h"
#include "../../../sound_player.h"
#include "../../../../xr_3da/gamemtllib.h"
#include "../../../../Include/xrRender/Kinematics.h"
#include "../../../ai_space.h"
#include "../../../ai_object_location.h"
#include "../../../level.h"
#include "../../../memory_manager.h"
#include "../../../visual_memory_manager.h"
#include "../../../movement_manager.h"
#include "../../../restricted_object.h"
#include "../../../nlc_stealth.h"
#include "cover_point.h"
#include "level_graph.h"
#include "../state_manager.h"
#include "../state_defs.h"

bool CBaseMonster::s_nlc_siege_debug = false;

#define SIEGE_LOG(...) \
    do \
    { \
        if (s_nlc_siege_debug) \
            Msg(__VA_ARGS__); \
    } while (0)

#define EVADE_LOG(...) \
    do \
    { \
        if (nlc_evade_debug()) \
            Msg(__VA_ARGS__); \
    } while (0)

namespace
{
constexpr LPCSTR SIEGE_SECTION = "monster_elevation";

// [monster_elevation] value, overridden by the monster's own section
float siege_f(LPCSTR section, LPCSTR key, float def)
{
    const float shared = READ_IF_EXISTS(pSettings, r_float, SIEGE_SECTION, key, def);
    return READ_IF_EXISTS(pSettings, r_float, section, key, shared);
}

u32 siege_ms(LPCSTR section, LPCSTR key, u32 def) { return u32(std::max(siege_f(section, key, float(def)), 0.f)); }

bool siege_b(LPCSTR section, LPCSTR key, bool def)
{
    const bool shared = !!READ_IF_EXISTS(pSettings, r_bool, SIEGE_SECTION, key, def);
    return !!READ_IF_EXISTS(pSettings, r_bool, section, key, shared);
}

Fvector2 siege_v2(LPCSTR section, LPCSTR key, Fvector2 def)
{
    const Fvector2 shared = READ_IF_EXISTS(pSettings, r_fvector2, SIEGE_SECTION, key, def);
    Fvector2 v = READ_IF_EXISTS(pSettings, r_fvector2, section, key, shared);
    if (v.x < 0.f)
        v.x = 0.f;
    if (v.y < v.x)
        v.y = v.x;
    return v;
}

Fvector siege_v3(LPCSTR section, LPCSTR key, Fvector def)
{
    const Fvector shared = READ_IF_EXISTS(pSettings, r_fvector3, SIEGE_SECTION, key, def);
    return READ_IF_EXISTS(pSettings, r_fvector3, section, key, shared);
}

LPCSTR siege_s(LPCSTR section, LPCSTR key, LPCSTR def)
{
    LPCSTR shared = READ_IF_EXISTS(pSettings, r_string, SIEGE_SECTION, key, def);
    return READ_IF_EXISTS(pSettings, r_string, section, key, shared);
}

EAction gait_action(LPCSTR section, LPCSTR name)
{
    if (!xr_strcmp(name, "run"))
        return ACT_RUN;
    if (!xr_strcmp(name, "walk"))
        return ACT_WALK_FWD;
    if (!xr_strcmp(name, "steal"))
        return ACT_STEAL;
    Msg("! [siege] [%s]: unknown elev_gait [%s], using run", section, name);
    return ACT_RUN;
}

EAction rest_action(LPCSTR section, LPCSTR name)
{
    if (!xr_strcmp(name, "stand"))
        return ACT_STAND_IDLE;
    if (!xr_strcmp(name, "sit"))
        return ACT_SIT_IDLE;
    if (!xr_strcmp(name, "lie"))
        return ACT_LIE_IDLE;
    Msg("! [siege] [%s]: unknown elev_rest [%s], using stand", section, name);
    return ACT_STAND_IDLE;
}

u32 rand_ms(const Fvector2& range) { return u32(::Random.randF(range.x, range.y)); }

// at most this many point searches per frame over all monsters (a pack starting a siege together);
// the rest keep their state and search on a later frame. Retreats when shot are not budgeted.
constexpr u32 PICKS_PER_FRAME = 4;
u32 s_pick_frame = u32(-1);
u32 s_pick_count = 0;
bool pick_budget()
{
    if (s_pick_frame != Device.dwFrame)
    {
        s_pick_frame = Device.dwFrame;
        s_pick_count = 0;
    }
    return ++s_pick_count <= PICKS_PER_FRAME;
}

// NLC siege pass 2: a static ray seen through materials by their transparency (the stock vision rule): chain-link
// fences, grates and glass do not hide; stops once the product falls below the cutoff
struct SSiegeRay
{
    float vis;
    float cutoff; // the query stops once the product falls to this (faces come nearest first)
    bool solid; // NLC pass 3: crossed a face that blocks sight (transparency under 0.05)
};
BOOL siege_ray_cb(collide::rq_result& result, LPVOID params)
{
    SSiegeRay* r = static_cast<SSiegeRay*>(params);
    if (!result.O)
    {
        const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + result.element;
        const float f = GMLib.GetMaterialByIdx(T->material)->fVisTransparencyFactor;
        if (f < 0.05f)
            r->solid = true;
        r->vis *= f;
    }
    return r->vis > r->cutoff;
}

// NLC pass 3: 2 visible (the product stays above vis_min), 1 blocked only by foliage (the product ends between vis_soft
// and vis_min), 0 blocked by solid geometry or by foliage down to vis_soft. Only a foliage ray queries on to vis_soft.
u8 siege_ray_class(const Fvector& from, const Fvector& to, float vis_min, float vis_soft, const CObject* ignore)
{
    Fvector dir = Fvector().sub(to, from);
    const float range = dir.magnitude();
    if (range < EPS_L)
        return 2;
    dir.div(range);
    collide::rq_results storage;
    collide::ray_defs RD(from, dir, range, CDB::OPT_CULL, collide::rqtStatic);
    SSiegeRay r{1.f, std::min(vis_soft, vis_min), false};
    Level().ObjectSpace.RayQuery(storage, RD, siege_ray_cb, &r, nullptr, const_cast<CObject*>(ignore));
    if (r.vis > vis_min)
        return 2;
    return (r.solid || r.vis <= vis_soft) ? 0 : 1;
}

bool siege_ray_clear(const Fvector& from, const Fvector& to, float cutoff, const CObject* ignore) { return siege_ray_class(from, to, cutoff, cutoff, ignore) == 2; }

LPCSTR reason_name(u8 reason)
{
    switch (reason)
    {
    case CBaseMonster::eNlcInaccessibleHigh: return "high";
    case CBaseMonster::eNlcInaccessibleOffMap: return "off map";
    default: return "other";
    }
}
} // namespace

static LPCSTR nlc_siege_move_name(u8 move) // ENlcSiegeMove order
{
    switch (move)
    {
    case 1: return "goto";
    case 2: return "hold";
    case 3: return "peek";
    case 4: return "retreat";
    case 5: return "distract";
    case 6: return "flee";
    default: return "none";
    }
}

//////////////////////////////////////////////////////////////////////////
// helpers shared with the controller
//////////////////////////////////////////////////////////////////////////

bool CBaseMonster::nlc_point_on_map(const Fvector& wanted, Fvector& pos, u32& node) const
{
    const CRestrictedObject& restrictions = movement().restrictions();

    node = ai().level_graph().vertex_id(wanted);
    if (ai().level_graph().valid_vertex_id(node) && restrictions.accessible(wanted))
    {
        pos = wanted;
        return true;
    }

    // accessible_nearest requires an inaccessible point (VERIFY in CRestrictedObject::accessible_nearest);
    // called on an accessible one it returns some restrictor border vertex far away
    if (restrictions.accessible(wanted))
        return false; // accessible but off the ai-map

    node = restrictions.accessible_nearest(wanted, pos);
    return ai().level_graph().valid_vertex_id(node) && (pos.distance_to_xz(wanted) <= 6.f);
}

bool CBaseMonster::nlc_los_to(const Fvector& feet, const CEntityAlive* enemy, float eye_height) const
{
    Fvector from = feet;
    from.y += eye_height;
    Fvector to = enemy->Position();
    to.y += 1.4f;

    Fvector dir = Fvector().sub(to, from);
    const float range = dir.magnitude();
    if (range < EPS_L)
        return true;
    dir.div(range);

    collide::rq_result R;
    return !Level().ObjectSpace.RayPick(from, dir, range, collide::rqtStatic, R, const_cast<CBaseMonster*>(this));
}

// NLC burer pass 6: the stock anti-aim rule (anti_aim_ability::calculate_angle); species may widen it
bool CBaseMonster::nlc_anti_aim_sees_actor() { return Actor() && EnemyMan.see_enemy_now(Actor()); }

//////////////////////////////////////////////////////////////////////////
// config and lifecycle
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_siege_load(LPCSTR section)
{
    SNlcSiegeParams& p = m_nlc_siege_p;
    p.enabled = siege_b(section, "elev_enabled", false);
    p.vs_npc = siege_b(section, "elev_vs_npc", false);
    p.distractible = siege_b(section, "elev_distractible", false);
    p.grace_first = siege_ms(section, "elev_grace_first", 3000);
    p.grace_repeat = siege_ms(section, "elev_grace_repeat", 1000);
    p.reengage_close = std::max(siege_f(section, "elev_reengage_close", 10.f), 0.f);
    p.reengage_delay = siege_v3(section, "elev_reengage_delay", Fvector().set(3000.f, 6000.f, 10000.f));
    p.toggle_decay = std::max(siege_ms(section, "elev_toggle_decay", 60000), 1000u);
    p.min_episode = siege_ms(section, "elev_min_episode", 1000);
    p.reach_height = siege_f(section, "elev_reach_height", 1.6f);
    p.reach_timeout = siege_ms(section, "elev_reach_timeout", 3000);
    p.eye_height = std::clamp(siege_f(section, "elev_eye_height", 1.f), 0.2f, 4.f);
    p.ambush_dist = siege_v2(section, "elev_ambush_dist", Fvector2().set(8.f, 20.f));
    p.ambush_time = siege_ms(section, "elev_ambush_time", 45000);
    p.watch_dist = siege_v2(section, "elev_watch_dist", Fvector2().set(20.f, 35.f));
    p.watch_count = std::min(siege_ms(section, "elev_watch_count", 1), 4u);
    p.peek_interval = siege_v2(section, "elev_peek_interval", Fvector2().set(15000.f, 25000.f));
    p.peek_time = siege_ms(section, "elev_peek_time", 2500);
    p.peek_detect_k = std::clamp(siege_f(section, "elev_peek_detect_k", 1.5f), 1.f, 5.f);
    p.hold_time = siege_v2(section, "elev_hold_time", Fvector2().set(6000.f, 12000.f));
    p.growl_interval = siege_v2(section, "elev_growl_interval", Fvector2().set(8000.f, 15000.f));
    p.lock_radius = std::max(siege_f(section, "elev_lock_radius", 10.f), 1.f);
    p.patience = std::max(siege_ms(section, "elev_patience", 75000), 1000u);
    p.third_ms = siege_ms(section, "elev_third_ms", 0);
    p.third_target_k = std::clamp(siege_f(section, "elev_third_target_k", 0.3f), 0.01f, 1.f);
    p.third_shooter_k = std::clamp(siege_f(section, "elev_third_shooter_k", 2.f), 1.f, 10.f);
    p.other_dist = std::max(siege_f(section, "elev_other_dist", 0.f), 0.f);
    p.faint_patience = std::min(siege_ms(section, "elev_faint_patience", 30000), p.patience);
    p.distract_after = siege_ms(section, "elev_distract_after", 10000);
    p.retreat_dist = std::max(siege_f(section, "elev_retreat_dist", 28.f), 5.f);
    p.retreat_time = siege_ms(section, "elev_retreat_time", 7000);
    p.max_time = std::max(siege_ms(section, "elev_max_time", 600000), 10000u);
    // own key, else the stealth pass-5 key (pack losses before a hunt turns into a flight)
    p.flee_losses = u32(std::max(READ_IF_EXISTS(pSettings, r_float, section, "elev_flee_losses", READ_IF_EXISTS(pSettings, r_float, section, "hunt_flee_losses", 0.f)), 0.f));
    p.gait = gait_action(section, siege_s(section, "elev_gait", "run"));
    p.rest = rest_action(section, siege_s(section, "elev_rest", "stand"));
    p.pick_near_anchor = siege_b(section, "elev_pick_near_anchor", false); // NLC: evasion pass, ambush placement

    // NLC siege pass 2 (docs/DESIGN_monster_siege_pass2.md)
    p.reach_latch = siege_ms(section, "elev_reach_latch", 2000);
    p.reach_block_ms = std::max(siege_ms(section, "elev_reach_block_ms", 30000), 2000u);
    p.burn_radius = std::max(siege_f(section, "elev_burn_radius", 5.f), 0.f);
    p.burn_ms = siege_ms(section, "elev_burn_ms", 30000);
    p.body_h = std::max(READ_IF_EXISTS(pSettings, r_float, section, "elev_body_height", 0.f), 0.f);
    p.body_len = std::max(READ_IF_EXISTS(pSettings, r_float, section, "elev_body_len", 0.f), 0.f);
    p.body_w = std::max(READ_IF_EXISTS(pSettings, r_float, section, "elev_body_width", 0.f), 0.f);
    p.vis_min = std::clamp(siege_f(section, "elev_vis_min", 0.3f), 0.01f, 0.99f);
    p.lie_hide = siege_b(section, "elev_lie_hide", false);
    p.lie_h_k = std::clamp(siege_f(section, "elev_lie_h_k", 0.45f), 0.2f, 1.f);
    p.join_dist = std::max(siege_f(section, "elev_join_dist", 0.f), 0.f);
    {
        LPCSTR style = siege_s(section, "elev_style", "hide");
        p.crowd = !xr_strcmp(style, "crowd");
        if (!p.crowd && xr_strcmp(style, "hide"))
            Msg("! [siege] [%s]: unknown elev_style [%s], using hide", section, style);
    }
    p.crowd_dist = siege_v2(section, "elev_crowd_dist", Fvector2().set(1.5f, 5.f));
    p.growl_idle = siege_b(section, "elev_growl_idle", false);
    // jump-up: the species' own jump keys (CControlJump) give the band, the angle and the height
    p.jump = siege_b(section, "elev_jump", false);
    // NLC CHIMERA_SNORK_REDESIGN.md 16.6: elev_jump_min_dist / _max_dist override the species jump band for the perch strike
    // (its strike spot sits at the band's middle: a 9 m jump-up needs a middle above 10 m)
    p.jump_min = std::max(READ_IF_EXISTS(pSettings, r_float, section, "elev_jump_min_dist", READ_IF_EXISTS(pSettings, r_float, section, "jump_min_distance", 2.f)), 1.f);
    p.jump_max = std::max(READ_IF_EXISTS(pSettings, r_float, section, "elev_jump_max_dist", READ_IF_EXISTS(pSettings, r_float, section, "jump_max_distance", 7.f)), p.jump_min + 0.5f);
    p.jump_angle = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "jump_max_angle", 0.5f), 0.05f, 1.5f);
    p.jump_max_h = std::max(siege_f(section, "elev_jump_max_h", READ_IF_EXISTS(pSettings, r_float, section, "jump_max_height", 2.5f)), 0.f);
    p.jump_min_h = std::max(siege_f(section, "elev_jump_min_h", 0.6f), 0.f);
    p.jump_chance = std::clamp(siege_f(section, "elev_jump_chance", 1.f), 0.f, 1.f);
    p.jump_cooldown = siege_v2(section, "elev_jump_cooldown", Fvector2().set(6000.f, 10000.f));
    p.jump_wait = std::max(siege_ms(section, "elev_jump_wait_ms", 10000), 1000u);
    p.direct_h = std::max(siege_f(section, "elev_direct_h", 0.f), 0.f); // NLC CHIMERA_SNORK_REDESIGN.md 17.3
    p.direct_ms = std::max(siege_ms(section, "elev_direct_ms", 12000), 2000u);
    p.direct_block_ms = siege_ms(section, "elev_direct_block_ms", 30000);
    {
        LPCSTR sp = siege_s(section, "elev_shot_policy", "retreat");
        p.shot_strike = sp && !xr_strcmp(sp, "strike");
    }
    p.jump_block = std::max(siege_ms(section, "elev_jump_block_ms", 20000), 2000u);

    // NLC siege pass 3 (docs/DESIGN_monster_siege_pass2.md 20)
    p.flee_share = std::clamp(siege_f(section, "elev_flee_share", 0.f), 0.f, 1.f);
    p.loss_window = std::max(siege_ms(section, "elev_loss_window", 120000), 10000u);
    p.loss_radius = std::max(siege_f(section, "elev_loss_radius", 40.f), 0.f);
    p.peek_reach = std::clamp(siege_f(section, "elev_peek_reach", 8.f), 2.f, 20.f);
    p.vis_soft = std::clamp(siege_f(section, "elev_vis_soft", 0.12f), 0.01f, p.vis_min);

    s_nlc_siege_debug = !!READ_IF_EXISTS(pSettings, r_bool, SIEGE_SECTION, "elev_debug_log", false);
}

void CBaseMonster::nlc_siege_reset()
{
    m_nlc_siege = SNlcSiege{};
    m_nlc_body = SNlcBody{};
    m_nlc_loss = SNlcLoss{}; // NLC pass 3
    m_nlc_supp = SNlcSupp{};
    EnemyMemory.unpin();
}

//////////////////////////////////////////////////////////////////////////
// NLC siege pass 2: body size from the bones
//////////////////////////////////////////////////////////////////////////

// the highest bone above the feet and the farthest along and across the facing, sampled every 2 s for the first 15
// samples while it is not jumping; the maximum is kept, so lying or sitting samples do not shrink it. The visual box
// is the bind pose and useless for this (a boar corpse is "2 m tall").
void CBaseMonster::nlc_body_measure()
{
    SNlcBody& b = m_nlc_body;
    const u32 now = Device.dwTimeGlobal;
    if (b.samples >= 15 || now < b.next || !g_Alive())
        return;
    b.next = now + 2000;
    IKinematics* K = smart_cast<IKinematics*>(Visual());
    if (!K || com_man().is_jumping())
        return;

    Fvector fwd = Direction();
    fwd.y = 0.f;
    if (fwd.square_magnitude() < EPS_L)
        return;
    fwd.normalize();
    const Fvector side = Fvector().set(-fwd.z, 0.f, fwd.x);
    const Fvector& feet = Position();

    float top = 0.f, front = 0.f, back = 0.f, lat = 0.f;
    const u16 count = K->LL_BoneCount();
    for (u16 i = 0; i < count; ++i)
    {
        Fvector p;
        XFORM().transform_tiny(p, K->LL_GetTransform(i).c);
        const Fvector d = Fvector().sub(p, feet);
        top = std::max(top, d.y);
        const float along = d.x * fwd.x + d.z * fwd.z;
        front = std::max(front, along);
        back = std::min(back, along);
        lat = std::max(lat, _abs(d.x * side.x + d.z * side.z));
    }
    // joints sit inside the body: a little skin on top; clamp stray helper bones. The value used is the 80th percentile
    // of the samples so far (lying samples do not shrink it, one rearing clip does not inflate it)
    const u8 i = b.samples;
    b.hs[i] = std::clamp(top + 0.1f, 0.2f, 4.f);
    b.ls[i] = std::clamp(std::max(front, -back) + 0.1f, 0.15f, 2.5f);
    b.ws[i] = std::clamp(lat + 0.05f, 0.1f, 1.2f);
    ++b.samples;
    auto pct = [n = b.samples](const float* v) {
        float tmp[15];
        std::copy(v, v + n, tmp);
        std::sort(tmp, tmp + n);
        return tmp[std::min<int>(n - 1, int(float(n) * 0.8f))];
    };
    b.h = pct(b.hs);
    b.half_len = pct(b.ls);
    b.half_w = pct(b.ws);
    if (b.samples == 15)
        SIEGE_LOG("~ [siege] [%s]: body %.2f m high, %.2f long, %.2f wide (bones)", cName().c_str(), b.h, b.half_len * 2.f, b.half_w * 2.f);
}

// config values win; then the measurement; then the old shape from the eye height (head, +-0.6 m ends)
void CBaseMonster::nlc_body_dims(float& h, float& half_len, float& half_w) const
{
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const SNlcBody& b = m_nlc_body;
    h = p.body_h > 0.f ? p.body_h : (b.samples ? b.h : p.eye_height + 0.1f);
    half_len = p.body_len > 0.f ? p.body_len * 0.5f : (b.samples ? b.half_len : 0.6f);
    half_w = p.body_w > 0.f ? p.body_w * 0.5f : (b.samples ? b.half_w : 0.3f);
}

//////////////////////////////////////////////////////////////////////////
// tracking (every UpdateCL): elevation episodes, the low-crate carve-out, re-engage, the gate
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_siege_track()
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const u32 now = Device.dwTimeGlobal;

    s.want = false;
    s.owns = false;

    // the attack state was left without finalizing its substate: end the siege here (lock, ownership);
    // generous for monsters on a slow update schedule
    // NLC pass 3: a scripted triple animation (a zombie's fake death) stops the state manager: not a stall
    if (s.active && com_man().ta_is_active())
        s.last_exec = now;
    if (s.active && now > s.last_exec + 5000)
    {
        if (StateMan)
            SIEGE_LOG("~ [siege] [%s]: not executed for 5 s (state %s)", cName().c_str(), make_xrstr(StateMan->get_state_type()).c_str());
        s.end_reason = "not executed";
        nlc_siege_end(false);
    }

    // debug: name the state that interrupted a siege ("state change")
    if (s.diag_until)
    {
        if (now >= s.diag_until || s.active)
            s.diag_until = 0;
        else if (StateMan && StateMan->get_state_type() != eStateAttack)
        {
            SIEGE_LOG("~ [siege] [%s]: interrupted by state %s, enemy %s", cName().c_str(), make_xrstr(StateMan->get_state_type()).c_str(),
                EnemyMan.get_enemy() ? "remembered" : "forgotten");
            s.diag_until = 0;
        }
    }

    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!p.enabled || !m_nlc_siege_supported || !nlc_siege_capable() || !enemy || enemy->getDestroy() || (m_controlled && m_controlled->is_under_control()) ||
        (!smart_cast<const CActor*>(enemy) && !p.vs_npc))
    {
        s.elev_since = s.ground_since = s.reach_since = 0;
        if (!enemy)
            s.contact = 0;
        if (s.active)
            s.end_reason = enemy ? "not applicable" : "enemy lost";
        return;
    }

    nlc_body_measure(); // NLC pass 2

    if (enemy->ID() != s.enemy_id)
    {
        s.enemy_id = enemy->ID();
        s.toggles = 0;
        s.contact = 0;
        s.elev_since = s.ground_since = s.reach_since = s.reach_block_until = 0;
        s.reach_last = s.fled_until = s.stock_flee_until = s.jump_block_until = 0; // NLC pass 2
        s.direct_since = s.direct_jump = s.direct_block_until = 0; // NLC 17.3
        for (auto& b : s.burned)
            b.time = 0;
        if (s.active)
        {
            s.end_reason = "enemy changed";
            return;
        }
    }

    // B: one remembered bait episode fades per toggle_decay
    if (s.toggles && now >= s.toggle_time + p.toggle_decay)
    {
        --s.toggles;
        s.toggle_time = now;
    }

    const u32 vertex = enemy->ai_location().level_vertex_id();
    if (!ai().level_graph().valid_vertex_id(vertex))
    {
        if (s.active)
            s.end_reason = "enemy off the ai-map";
        return;
    }

    const Fvector ground = ai().level_graph().vertex_position(vertex);
    const float height = enemy->Position().y - ground.y;
    const u8 reason = m_nlc_inaccessible_reason;
    // above its ground point (a pit or a cellar below the ai-map stays stock)
    const bool geom = (reason == eNlcInaccessibleHigh || reason == eNlcInaccessibleOffMap) && height > -0.5f;

    // F: a low perch is attacked as reachable, until no bite was tried for reach_timeout, or the monster is shot
    // without biting; never during a siege (a perch change on the rock must not end it). NLC pass 2: the episode
    // survives a flicker of the reason (reach_latch: a step on the rock edge restarted the timer and the log line,
    // a boar "attacked" a rock for 50 s), and a failed perch stays blocked while the enemy stays within 4 m of it.
    bool reach = false;
    const bool perch_blocked = now < s.reach_block_until && enemy->Position().distance_to_xz(s.reach_block_pos) < 4.f;
    if (geom && reason == eNlcInaccessibleOffMap && height <= p.reach_height && !s.active && !perch_blocked)
    {
        s.reach_last = now;
        if (!s.reach_since)
        {
            s.reach_since = now;
            SIEGE_LOG("~ [siege] [%s]: [%s] %s (%.1f m): attack", cName().c_str(), enemy->cName().c_str(),
                height < 0.5f ? "off the ai-map at ground level" : "on a low perch", height); // NLC pass 3: wording
        }
        const u32 last_bite = MeleeChecker.last_attempt_time();
        reach = now < std::max(s.reach_since, last_bite) + p.reach_timeout;
        LPCSTR why = "no bite attempt";
        if (reach && HitMemory.get_last_hit_time() > s.reach_since && HitMemory.get_last_hit_object() == enemy && now > last_bite + 2000)
        {
            reach = false;
            why = "shot without biting";
        }
        if (!reach)
        {
            s.reach_since = 0;
            s.reach_block_until = now + p.reach_block_ms;
            s.reach_block_pos = enemy->Position();
            SIEGE_LOG("~ [siege] [%s]: low perch: %s, siege", cName().c_str(), why);
        }
    }
    else if (s.reach_since && (s.active || now >= s.reach_last + p.reach_latch))
        s.reach_since = 0;

    // NLC siege pass 2: the monster is up there with the enemy (a jump-up landed on the perch): not a siege, the stock
    // attack and melee run (the enemy's own reason still says "off map")
    // NLC pass 3: only when the monster itself is up there (above its own ai-vertex plane, off the map, or in the air):
    // a dog at its strike spot below a 1.2-1.9 m perch on sloped ground read as "up with the enemy"
    bool self_up = com_man().is_jumping(); // a failed jump-up back on the ground is not up (no 3 s window)
    if (!self_up)
    {
        const u32 own_v = ai_location().level_vertex_id();
        self_up = !ai().level_graph().valid_vertex_id(own_v) || Position().y - ai().level_graph().vertex_plane_y(own_v, Position().x, Position().z) > 0.5f;
    }
    const bool up_with_enemy = geom && self_up && _abs(Position().y - enemy->Position().y) < 1.f && Position().distance_to(enemy->Position()) < 4.f;
    // NLC CHIMERA_SNORK_REDESIGN.md 17.3: a jumper attacks an enemy within its own jump height with its attack jumps (the
    // ai-map does not matter: the stock path returns a monster off the map to its vertex), while it keeps jumping;
    // elev_direct_ms without a jump: the siege takes over, and the direct attack is blocked direct_block_ms
    bool direct = false;
    // (only before a siege: re-checked during one, an expired block ended a running siege and restarted it 12 s later;
    // a low perch the reach test gave up stays given up)
    if (!s.active && geom && p.jump && p.direct_h > 0.f && height <= p.direct_h && now >= s.direct_block_until && !perch_blocked)
    {
        if (!s.direct_since)
        {
            s.direct_since = s.direct_jump = now;
            SIEGE_LOG("~ [siege] [%s]: [%s] %.1f m up, within its jump reach: attack", cName().c_str(), enemy->cName().c_str(), height);
        }
        if (com_man().is_jumping())
            s.direct_jump = now;
        direct = now < s.direct_jump + p.direct_ms;
        if (!direct)
        {
            s.direct_since = 0;
            s.direct_block_until = now + p.direct_block_ms;
            SIEGE_LOG("~ [siege] [%s]: no jump in %u s within its jump reach: siege", cName().c_str(), p.direct_ms / 1000);
        }
    }
    else if (s.direct_since)
        s.direct_since = 0;
    const bool elevated = geom && !reach && !up_with_enemy && !direct;
    // a leashed monster (or an enemy outside the leash) keeps the stock home-point behaviour
    const bool home_ok = at_home() && Home->at_home(ground);
    s.owns = s.active || (geom && home_ok);

    if (elevated)
    {
        if (!s.elev_since)
            s.elev_since = now;
        s.ground_since = 0;
    }
    else
    {
        s.elev_since = 0;
        if (s.active && !s.ground_since)
            s.ground_since = now;
    }

    // NLC polish pass: the siege is a solo-target behaviour. Shot by someone else while its enemy is out of reach, it is
    // suspended for elev_third_ms and the shooter gets the attention (nlc_enemy_danger_k); it stood cloaked under fire.
    if (p.third_ms && (elevated || s.active))
    {
        const u32 hit_time = HitMemory.get_last_hit_time();
        if (hit_time > s.third_seen)
        {
            s.third_seen = hit_time;
            const CEntityAlive* who = smart_cast<const CEntityAlive*>(HitMemory.get_last_hit_object());
            if (who && who != enemy && who != this && who->g_Alive() && now < hit_time + 3000)
            {
                if (now >= s.third_until)
                {
                    SIEGE_LOG("~ [siege] [%s]: shot by [%s] while [%s] is out of reach: siege suspended %u s", cName().c_str(), who->cName().c_str(), enemy->cName().c_str(),
                        p.third_ms / 1000);
                    s.third_start = now;
                }
                s.third_until = now + p.third_ms;
                s.third_id = who->ID();
                s.third_from = enemy->ID();
            }
        }
    }
    // pass 3: a remembered enemy on the ground within elev_other_dist does the same without a hit (stalkers stop
    // shooting once a cloak hides the monster, and it sat out a 90 s siege under the player with them next to it).
    // NLC siege pass 2: stalkers and other non-monsters only (rival mutants suspended each other: 9 of 12 cases in a
    // tester log)
    if (p.third_ms && p.other_dist > 0.f && (elevated || s.active) && now >= s.other_next)
    {
        s.other_next = now + 1000;
        const CEntityAlive* best = nullptr;
        float best_d = p.other_dist;
        for (const auto& it : EnemyMemory.get_memory())
        {
            const CEntityAlive* e = it.first;
            if (!e || e == enemy || !e->g_Alive() || e->getDestroy() || smart_cast<const CBaseMonster*>(e))
                continue;
            const float d = e->Position().distance_to(Position());
            if (d >= best_d)
                continue;
            const u32 v = e->ai_location().level_vertex_id();
            if (!ai().level_graph().valid_vertex_id(v) || _abs(e->Position().y - ai().level_graph().vertex_position(v).y) > 1.5f)
                continue; // it is up somewhere too
            best = e;
            best_d = d;
        }
        if (best)
        {
            if (now >= s.third_until)
            {
                SIEGE_LOG("~ [siege] [%s]: [%s] is %.1f m away on the ground while [%s] is out of reach: siege suspended %u s", cName().c_str(), best->cName().c_str(), best_d,
                    enemy->cName().c_str(), p.third_ms / 1000);
                s.third_start = now;
            }
            s.third_until = now + p.third_ms;
            s.third_id = best->ID();
            s.third_from = enemy->ID();
        }
    }
    // NLC siege pass 2: the suspension only re-weights the target choice (nlc_enemy_danger_k); the siege goes on until
    // the target really switches (the enemy change ends it). Ending it here left the monster in the stock attack
    // against the unreachable enemy, running under the rock.
    if (s.third_start && now < s.third_until && s.third_from == enemy->ID() && now >= s.third_start + 1500)
    {
        SIEGE_LOG("~ [siege] [%s]: [%s] is still the target %.1f s after the third party: besieging on", cName().c_str(), enemy->cName().c_str(),
            float(now - s.third_start) / 1000.f);
        s.third_start = 0;
    }

    if (!s.active)
    {
        // NLC siege pass 2: a flee dead end hands over to the stock run-away for a while; the elevation is not the
        // siege's then (owns off), or the stock attack ran straight back at the rock after the run-away
        if (now < s.stock_flee_until)
        {
            s.owns = false;
            return;
        }
        // NLC siege pass 2: a monster far away that only remembers the enemy does not cross the map to join (first
        // start against this enemy only: a hidden besieger never has a fresh sighting, so a restart must not be blocked)
        if (elevated && p.join_dist > 0.f && !s.contact && Position().distance_to_xz(enemy->Position()) > p.join_dist)
        {
            const MemorySpace::CVisibleObject* seen = memory().visual().visible_object(enemy);
            if (!seen || now > seen->m_level_time + 10000)
            {
                s.owns = false;
                return;
            }
        }
        const u32 grace = s.toggles ? p.grace_repeat : p.grace_first;
        s.want = elevated && home_ok && now >= s.elev_since + grace;
        return;
    }

    // NLC pass 2: the flee ladder found nothing: the stock run-away takes over (nlc_take_run_away)
    if (now < s.stock_flee_until)
    {
        s.end_reason = "fled: stuck";
        return;
    }

    if (!home_ok)
    {
        s.end_reason = "outside home";
        return;
    }

    if (!elevated)
    {
        const float dist = Position().distance_to(enemy->Position());
        // NLC pass 3: not elevated for 0.5 s (the reason flickers on 1.2-1.9 m perches); the cause is in the reason
        if (dist < p.reengage_close && now >= s.ground_since + 500)
        {
            s.end_reason = s.fled ? "cornered" : (up_with_enemy ? "reengage close (up with the enemy)" : "reengage close (reachable)");
            return;
        }
        if (!s.fled)
        {
            const float delay = (s.toggles == 0) ? p.reengage_delay.x : ((s.toggles == 1) ? p.reengage_delay.y : p.reengage_delay.z);
            if (now >= s.ground_since + u32(std::max(delay, 0.f)))
            {
                s.end_reason = "reengage delay";
                return;
            }
        }
    }

    s.want = true;
}

float CBaseMonster::nlc_enemy_danger_k(const CEntityAlive* e)
{
    const SNlcSiege& s = m_nlc_siege;
    if (!e || Device.dwTimeGlobal >= s.third_until)
        return 1.f;
    if (e->ID() == s.third_from)
        return m_nlc_siege_p.third_target_k;
    if (e->ID() == s.third_id)
        return m_nlc_siege_p.third_shooter_k;
    return 1.f;
}

//////////////////////////////////////////////////////////////////////////
// the siege substate
//////////////////////////////////////////////////////////////////////////

void CBaseMonster::nlc_siege_begin()
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    const u32 now = Device.dwTimeGlobal;

    s.active = true;
    s.start = now;
    s.last_exec = now;
    // a restart after an interruption keeps the patience running (no fresh 75 s per restart)
    s.contact = (enemy && s.contact && enemy->ID() == s.enemy_id) ? std::max(s.contact, EnemyMan.get_enemy_time_last_seen()) : now;
    s.watch = s.watcher = s.patience_over = s.max_logged = s.fled = false;
    s.lie = false;
    s.perch_since = s.next_jump = s.jumped_at = 0;
    s.offmap_logged = false;
    // NLC siege pass 2: abandoned this enemy recently (pack losses): the restart flees at once, no lock
    if (enemy && enemy->ID() == s.enemy_id && now < s.fled_until)
        s.fled = true;
    s.end_reason = nullptr;
    s.anchor = enemy ? enemy->Position() : Position();
    s.anchor_node = enemy ? enemy->ai_location().level_vertex_id() : ai_location().level_vertex_id();
    s.move = eNlcSiegeNone;
    s.reselect = true;
    s.target_node = s.locked_node = u32(-1);
    s.hold_until = s.move_until = s.next_los = s.next_watcher = s.next_near_miss = 0;
    s.next_peek = now + rand_ms(p.peek_interval);
    s.next_growl = now + rand_ms(p.growl_interval);
    s.hit_seen = HitMemory.get_last_hit_time();
    // NLC pass 2: burned areas are kept across a restart (they are timed); a hit just before the restart still counts
    if (HitMemory.get_last_hit_object() == enemy && now < s.hit_seen + 1000)
        s.hit_seen = 0;

    SIEGE_LOG("~ [siege] [%s]: start vs [%s] (%s, %.1f m up), toggles %u, patience %u s", cName().c_str(), enemy ? enemy->cName().c_str() : "?",
        reason_name(m_nlc_inaccessible_reason), enemy ? enemy->Position().y - ai().level_graph().vertex_position(s.anchor_node).y : 0.f, s.toggles, p.patience / 1000);
}

void CBaseMonster::nlc_siege_end(bool clear_anim)
{
    SNlcSiege& s = m_nlc_siege;
    if (!s.active)
        return;

    const SNlcSiegeParams& p = m_nlc_siege_p;
    const u32 now = Device.dwTimeGlobal;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    LPCSTR why = s.end_reason ? s.end_reason : (enemy ? "state change" : "enemy lost");
    const bool reengage = s.end_reason && !strncmp(s.end_reason, "reengage", 8);

    // interrupted (hit reaction, a sound state, ...) with the enemy still up there: the lock (pin) stays until it
    // runs out, so a besieger is not forgotten by the interruption; any other end releases it
    const bool keep_lock = !s.end_reason && enemy && enemy->ID() == s.enemy_id && !s.fled;
    nlc_siege_unlock();
    if (!keep_lock)
        EnemyMemory.unpin();
    if (clear_anim)
        anim().clear_override_animation();
    if (s.peek_boost)
    {
        memory().visual().m_nlc_rate_k = 1.f;
        s.peek_boost = false;
    }
    s.diag_until = keep_lock ? now + 3000 : 0;

    if (reengage)
    {
        // B: the enemy came down after a siege; repeated bait raises the next re-engage delay
        // NLC pass 3: an end right after a perch strike or a jump-up is not bait (dogs reached 4 toggles)
        if (now >= s.start + p.min_episode && !s.perch && !(s.jumped_at && now < s.jumped_at + 5000))
        {
            ++s.toggles;
            s.toggle_time = now;
        }
        // the stock inaccessible ticks would send the monster to its home point for up to 3 s
        m_first_tick_enemy_inaccessible = 0;
        m_last_tick_enemy_inaccessible = 0;
    }

    // lost by silence: the stealth "lost the trail" alert (sharper senses; nlc_stealth::monster_hunt_update ends it)
    if (!enemy && s.patience_over && !s.fled)
    {
        CVisualMemoryManager& v = memory().visual();
        v.m_nlc_alert_until = now + u32(std::max(v.m_nlc_hunt_alert_ms, 0.f));
        v.m_nlc_rate_k = std::max(1.f, v.m_nlc_hunt_detect_k);
        SIEGE_LOG("~ [siege] [%s]: lost the trail, alert %.0f s", cName().c_str(), v.m_nlc_hunt_alert_ms / 1000.f);
    }

    SIEGE_LOG("~ [siege] [%s]: end (%s) after %.1f s, toggles %u, enemy sensed %.0f s ago%s", cName().c_str(), why, float(now - s.start) / 1000.f, s.toggles,
        enemy ? float(now - std::min(now, EnemyMan.get_enemy_time_last_seen())) / 1000.f : -1.f, keep_lock ? ", lock kept" : "");

    s.active = false;
    s.watcher = false;
    s.move = eNlcSiegeNone;
    s.end_reason = nullptr;
}

void CBaseMonster::nlc_siege_execute()
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const CEntityAlive* enemy = EnemyMan.get_enemy();

    anim().clear_override_animation();

    if (!s.active || !enemy)
    {
        set_action(ACT_STAND_IDLE);
        return;
    }

    const u32 now = Device.dwTimeGlobal;
    s.last_exec = now;

    // NLC siege pass 2: a jump-up is in the air: the jump control owns the monster
    if (com_man().is_jumping())
        return;
    // NLC siege pass 2: landed on the perch (off the ai-map): logged once, the stock movement brings it back down
    if (s.jumped_at && now > s.jumped_at + 4000 && !s.offmap_logged)
    {
        const u32 v = ai_location().level_vertex_id();
        if (!ai().level_graph().valid_vertex_id(v) || _abs(Position().y - ai().level_graph().vertex_position(v).y) > 1.2f)
        {
            s.offmap_logged = true;
            SIEGE_LOG("~ [siege] [%s]: still off the ai-map 4 s after a jump (%.1f m above its vertex)", cName().c_str(),
                ai().level_graph().valid_vertex_id(v) ? Position().y - ai().level_graph().vertex_position(v).y : -1.f);
        }
    }

    // contact: the enemy was sensed (sight, feel, hit, its sound in sound memory, pack sharing)
    const u32 sensed = EnemyMan.get_enemy_time_last_seen();
    if (sensed > s.contact)
    {
        s.contact = sensed;
        const Fvector pos = EnemyMan.get_enemy_position();
        const bool seen = EnemyMan.see_enemy_now();
        const float moved = pos.distance_to(s.anchor);
        // sight re-anchors anywhere; a sound only within the lock radius (a shot from the next roof keeps the siege here)
        if (seen || moved <= p.lock_radius)
        {
            s.anchor = pos;
            if (pos.distance_to(enemy->Position()) < 3.f)
                s.anchor_node = enemy->ai_location().level_vertex_id();
            if (moved > 4.f)
            {
                if (s.move == eNlcSiegeHold || s.move == eNlcSiegeGoto)
                    s.reselect = true;
                SIEGE_LOG("~ [siege] [%s]: anchor moved %.1f m (%s)", cName().c_str(), moved, seen ? "sight" : "contact");
            }
        }
        if (s.patience_over)
        {
            s.patience_over = false;
            SIEGE_LOG("~ [siege] [%s]: contact again, lock renewed", cName().c_str());
        }
    }

    // C: the lock (memory pin) holds for patience after the last contact, then the stock memory time
    if (!s.fled)
    {
        const u32 patience_end = s.contact + p.patience;
        const u32 lock_end = std::min(patience_end, s.start + p.max_time);
        EnemyMemory.pin(enemy, lock_end + EnemyMemory.memory_time());
        if (now >= patience_end && !s.patience_over)
        {
            s.patience_over = true;
            SIEGE_LOG("~ [siege] [%s]: patience over (%u s without noise or sight), forgetting in %u s", cName().c_str(), p.patience / 1000,
                EnemyMemory.memory_time() / 1000);
        }
        if (!s.max_logged && now >= s.start + p.max_time)
        {
            s.max_logged = true;
            SIEGE_LOG("~ [siege] [%s]: fail-safe, lock no longer renewed after %u s", cName().c_str(), p.max_time / 1000);
        }
    }

    // pack losses: abandon the siege and flee (elev_flee_losses, else hunt_flee_losses)
    // NLC pass 3: the count is kept per enemy across restarts (m_nlc_loss) and scales with the pack (elev_flee_share)
    if (!s.fled && nlc_pack_losses_over())
    {
        s.fled = true;
        s.fled_until = now + 60000; // NLC pass 2: a restart against this enemy flees too
        EnemyMemory.unpin();
        SIEGE_LOG("~ [siege] [%s]: pack lost %u of %u: abandon and flee", cName().c_str(), u32(m_nlc_loss.count), nlc_flee_need());
        sound().play(MonsterSound::eMonsterSoundPanic); // NLC pass 3: the break reads
        if (!nlc_siege_flee_ladder("flee"))
            return; // stock run-away: the siege ends
    }

    // Ambush -> Watch
    if (!s.watch && now >= s.start + p.ambush_time)
    {
        s.watch = true;
        if (s.move == eNlcSiegeHold || s.move == eNlcSiegeGoto)
            s.reselect = true;
        SIEGE_LOG("~ [siege] [%s]: watch phase", cName().c_str());
    }
    nlc_siege_update_watcher();

    // D: shot by the enemy: out of sight, farther away
    const u32 hit_time = HitMemory.get_last_hit_time();
    if (hit_time > s.hit_seen)
    {
        s.hit_seen = hit_time;
        if (HitMemory.get_last_hit_object() == enemy && !p.crowd)
        {
            if (s.fled)
            {
                // NLC pass 2: a fled monster was ignoring hits while it stood at a dead end (a boar, 22 s); a flee
                // point not reached yet stays usable (shot on the way there)
                if (s.hold_until)
                    nlc_siege_burn_target();
                nlc_siege_burn_at(Position());
                if (!nlc_siege_flee_ladder("shot while fleeing"))
                    return;
            }
            else if (p.shot_strike)
            {
                // NLC 17.3: an aggressive besieger strikes on: at a strike spot it may jump at once, elsewhere it
                // re-picks (a strike spot first); no retreat ring, no jump block
                if (s.perch)
                    s.next_jump = 0;
                else
                    s.reselect = true;
                SIEGE_LOG("~ [siege] [%s]: shot: strikes on (%s)", cName().c_str(), s.perch ? "jump now" : "re-pick");
            }
            else if (s.move != eNlcSiegeRetreat)
            {
                nlc_siege_burn_target();
                nlc_siege_burn_at(Position());
                // NLC: shot at a perch-strike spot: give it up, or the failed retreat re-picked the same spot every shot
                if (s.perch)
                {
                    nlc_siege_perch_shot();
                    s.perch = false;
                }
                const bool peeking = s.move == eNlcSiegePeek;
                if (!nlc_siege_pick(eNlcSiegeRetreat, "shot"))
                {
                    if (peeking) // NLC pass 3: no retreat point: duck back to its cover
                        nlc_siege_peek_return("shot");
                    else
                        s.reselect = true;
                }
            }
        }
    }

    // NLC pass 2: suppressed (aimed at for a while, near misses) at a held spot: out of sight before the shot lands
    if (!s.fled && !p.crowd && !p.shot_strike && s.move == eNlcSiegeHold && !s.perch && now >= s.supp_next && nlc_supp_over()) // 17.3: not a striker
    {
        s.supp_next = now + 3000;
        nlc_siege_burn_target();
        nlc_siege_burn_at(Position());
        SIEGE_LOG("~ [siege] [%s]: suppressed (%.2f): leaving the spot", cName().c_str(), nlc_supp());
        if (!nlc_siege_pick(eNlcSiegeRetreat, "suppressed"))
            s.reselect = true;
    }

    // movement progress
    const bool moving = s.move != eNlcSiegeNone && s.move != eNlcSiegeHold && !s.hold_until;
    if (moving)
    {
        // NLC pass 3: a hidden spot is reached at the spot itself: stopping 1 m short on the approach side left it exposed
        // ("exposed at the hold point" 0.1 s after "goto reached")
        const bool exact = s.move == eNlcSiegeGoto && !s.fallback && !s.perch;
        // (in the target vertex at the end of its path counts too: a spot the path cannot reach exactly)
        const float to_target = Position().distance_to_xz(s.target);
        const bool in_node = ai_location().level_vertex_id() == s.target_node;
        const bool arrived = exact ? (to_target < 0.6f || (in_node && to_target < 1.2f && control().path_builder().is_path_end(0.2f)) ||
                                         (to_target < 1.5f && !control().path_builder().is_moving_on_path() && now > s.move_until - 4000))
                                   : (in_node || to_target < 1.5f);
        // NLC pass 3: edge peek: it stops at the first position that sees the enemy (the edge of its cover)
        bool edge = false;
        if (s.move == eNlcSiegePeek && !arrived && now >= s.next_los)
        {
            s.next_los = now + 300;
            edge = nlc_siege_visible(Position(), enemy);
        }
        if (arrived || edge || now >= s.move_until)
        {
            SIEGE_LOG("~ [siege] [%s]: %s %s", cName().c_str(), nlc_siege_move_name(s.move), edge ? "at the edge" : (arrived ? "reached" : "timed out"));
            if (s.escape)
            {
                // NLC: side guard radial escape: now out of sight, so the next pick may move laterally
                s.escape = false;
                s.reselect = true;
                nlc_siege_hold(500);
            }
            else
                switch (s.move)
                {
                case eNlcSiegePeek:
                    // NLC pass 3: there and still out of sight (the enemy moved): no hidden hold, straight back
                    if (!edge && !nlc_siege_visible(Position(), enemy))
                        nlc_siege_peek_return("nothing in view");
                    else
                    {
                        s.hold_until = now + std::max(p.peek_time, 500u); // stays eNlcSiegePeek (nlc_siege_hold would end it)
                        s.peek_hold_start = now;
                        s.peek_aim_at = 0;
                        s.next_los = now;
                    }
                    break;
                case eNlcSiegeDistract: nlc_siege_hold(u32(::Random.randI(3000, 5000))); break;
                case eNlcSiegeRetreat: nlc_siege_hold(u32(::Random.randI(2000, 4000))); break;
                case eNlcSiegeFlee: nlc_siege_hold(10000); break;
                default: nlc_siege_hold(rand_ms(p.hold_time)); break;
                }
        }
    }
    else if (s.hold_until && s.move == eNlcSiegePeek)
    {
        // NLC pass 3: the peek ends on a sighting (after 0.5 s), at the species maximum (elev_peek_time), or 0.3-0.6 s
        // after the enemy aims at it (a fair snap shot, then it ducks)
        if (!s.peek_aim_at && now >= s.next_los)
        {
            s.next_los = now + 150;
            if (nlc_siege_peek_aimed(enemy))
                s.peek_aim_at = now + u32(::Random.randI(300, 600));
        }
        if (s.peek_aim_at && now >= s.peek_aim_at)
        {
            nlc_siege_burn_at(Position()); // the player covers this edge: the next peek uses another one
            nlc_siege_peek_return("aimed at");
        }
        else if (now >= s.peek_hold_start + 500 && EnemyMan.see_enemy_now())
        {
            if (s.peek_aim_at) // sighted while the aim reaction runs: the edge is covered all the same
                nlc_siege_burn_at(Position());
            nlc_siege_peek_return("sighted");
        }
        else if (now >= s.hold_until)
            nlc_siege_peek_return("time");
    }
    else if (s.hold_until)
    {
        if (now >= s.hold_until)
        {
            if (s.move == eNlcSiegeFlee)
                s.hold_until = now + 10000;
            else if (s.move == eNlcSiegeHold && !s.fallback && !s.soft && !p.crowd && nlc_siege_in_ring(Position()) && !nlc_siege_visible(Position(), enemy, s.lie))
                s.hold_until = now + rand_ms(p.hold_time); // still a good spot: stay
            else
            {
                if (s.move == eNlcSiegeHold && s.soft) // NLC pass 3: a foliage spot is held once (else the re-pick took it again)
                    nlc_siege_burn_at(Position());
                s.reselect = true; // voluntary move, or the end of a distraction / retreat pause
            }
        }
        else if (((s.move == eNlcSiegeHold && !s.fallback) || (s.fled && s.move == eNlcSiegeFlee)) && !p.crowd && now >= s.next_los)
        {
            // the enemy moved on the roof and can see this spot (NLC pass 2: a fled monster too)
            s.next_los = now + 400 + u32(::Random.randI(200)); // staggered over a pack
            if (nlc_siege_visible(Position(), enemy, s.lie))
            {
                SIEGE_LOG("~ [siege] [%s]: exposed at the hold point", cName().c_str());
                nlc_siege_burn_target();
                nlc_siege_burn_at(Position());
                s.reselect = true;
            }
        }
    }

    // watcher peek (Watch phase): a real sighting refreshes memory and spreads through pack sharing
    if (s.watcher && s.watch && !s.fled && s.move == eNlcSiegeHold && !s.perch && !s.fallback && !s.reselect && now >= s.next_peek && pick_budget())
    {
        s.next_peek = now + rand_ms(p.peek_interval);
        // NLC pass 3: an edge peek, only from a hidden spot (else the spot is given up first)
        if (nlc_siege_visible(Position(), enemy, s.lie))
        {
            SIEGE_LOG("~ [siege] [%s]: peek: its spot is exposed, moving first", cName().c_str());
            nlc_siege_burn_target();
            nlc_siege_burn_at(Position());
            s.reselect = true;
        }
        else if (!nlc_siege_pick_peek(enemy, "peek"))
            SIEGE_LOG("~ [siege] [%s]: no peek point within %.0f m", cName().c_str(), p.peek_reach);
    }

    if ((s.reselect || s.move == eNlcSiegeNone) && pick_budget())
    {
        s.reselect = false;
        if (s.fled)
        {
            if (!nlc_siege_flee_ladder("flee"))
                return; // stock run-away: the siege ends
        }
        else if (p.crowd)
        {
            if (!nlc_siege_pick_crowd("crowd"))
                nlc_siege_hold(rand_ms(p.hold_time));
        }
        else if (!nlc_siege_pick(eNlcSiegeGoto, "hide"))
            nlc_siege_hold(rand_ms(p.hold_time));
    }

    // growl (0, 0 = silent species); NLC pass 2: elev_growl_idle plays the idle sound (zombie moans)
    if (p.growl_interval.y > 0.f && now >= s.next_growl)
    {
        s.next_growl = now + rand_ms(p.growl_interval);
        if (!s.fled)
            set_state_sound(p.growl_idle ? MonsterSound::eMonsterSoundIdle : MonsterSound::eMonsterSoundAggressive, true);
    }

    // apply
    if (s.move != eNlcSiegeNone && s.move != eNlcSiegeHold && !s.hold_until)
    {
        // the species gait (sneak, walk) only for a move that starts out of sight; exposed monsters run
        EAction act = ACT_RUN;
        if (s.move == eNlcSiegePeek || s.move == eNlcSiegeDistract)
            act = ACT_WALK_FWD;
        else if (s.move == eNlcSiegeGoto && s.sneak)
            act = p.gait;
        set_action(act);
        if (act == ACT_RUN)
        {
            anim().accel_activate(eAT_Aggressive);
            anim().accel_set_braking(false);
        }
        else
            anim().accel_deactivate();
        path().set_target_point(s.target, s.target_node);
        path().set_rebuild_time(250);
        path().set_distance_to_end((s.move == eNlcSiegeGoto && !s.fallback && !s.perch) ? 0.3f : 1.f); // NLC pass 3: hidden spots exactly
        path().set_use_covers(false);
        path().set_use_dest_orient(false);
        return;
    }

    // holding: rest in the Watch phase (not the watchers), else stand and face
    EAction act = ACT_STAND_IDLE;
    if (s.move == eNlcSiegeHold && (s.perch || p.crowd))
        act = ACT_STAND_IDLE; // NLC pass 2: a perch-strike spot (jump-up) or a crowd: stand facing the enemy
    else if (s.move == eNlcSiegeHold && s.lie)
        act = ACT_LIE_IDLE; // NLC pass 2: a spot hidden only lying down
    else if (s.move == eNlcSiegeHold && s.fallback)
        act = nlc_side_guard_on() ? ACT_STAND_IDLE : ACT_LIE_IDLE; // visible: keep a low profile; NLC: a side-guard species stands facing the enemy
    else if ((s.move == eNlcSiegeHold && s.watch && !s.watcher) || s.move == eNlcSiegeFlee)
        act = p.rest;
    set_action(act);
    if (act == ACT_STAND_IDLE)
        nlc_siege_face(s.move == eNlcSiegeDistract ? s.target : ((s.perch || p.crowd) ? enemy->Position() : s.anchor));

    // NLC pass 2: jump up at the enemy from the perch-strike spot (species with elev_jump)
    if (s.move == eNlcSiegeHold && s.perch && p.jump)
        nlc_siege_try_jump(enemy);
}

//////////////////////////////////////////////////////////////////////////
// points
//////////////////////////////////////////////////////////////////////////

bool CBaseMonster::nlc_siege_pick(ENlcSiegeMove kind, LPCSTR why)
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || !ai().level_graph().valid_vertex_id(s.anchor_node))
        return false;

    const Fvector ground = ai().level_graph().vertex_position(s.anchor_node);

    // NLC: perch strike: a species that can jump up at the enemy (bloodsucker pounce) goes to its strike distance on
    // its own side instead of hiding or holding a far visible spot (a strong one stood 87 s 7.9 m from a 1.4 m rock)
    float strike_d = 0.f;
    if (kind == eNlcSiegeGoto && nlc_siege_perch_strike(enemy, strike_d))
    {
        // NLC: around the enemy itself (its ai vertex can lie metres away on a rock: the spot was 9 m off)
        Fvector base = enemy->Position();
        base.y = ground.y;
        Fvector side;
        side.set(Position().x - base.x, 0.f, Position().z - base.z);
        if (side.square_magnitude() < EPS_L)
            side.set(0.f, 0.f, 1.f);
        side.normalize();
        Fvector wanted;
        Fvector pos;
        u32 node;
        bool found = false;
        // 12 directions around the enemy: behind it and at its sides first (away from its view), on its own side of the
        // rock next; the straight one was often off the ai-map, and a spot in front is the one it is watched from
        Fvector eye{}, view{};
        const bool have_view = nlc_enemy_eye(enemy, eye, view) && (view.y = 0.f, view.square_magnitude() > EPS_L);
        if (have_view)
            view.normalize();
        float best = -flt_max;
        Fvector best_pos{};
        u32 best_node = u32(-1);
        for (int i = 0; i < 12; ++i)
        {
            const float r = deg2rad(30.f * float(i)), cs = _cos(r), sn = _sin(r);
            Fvector d;
            d.set(side.x * cs - side.z * sn, 0.f, side.x * sn + side.z * cs);
            // score: off the enemy's view (0 in front .. 1 behind), minus the way around from its own side
            const float off_view = have_view ? angle_between_vectors(view, d) / PI : 0.5f;
            const float around = _abs(angle_normalize_signed(r)) / PI;
            const float score = off_view - 0.35f * around;
            if (score <= best)
                continue;
            wanted.mad(base, d, strike_d);
            if (nlc_point_on_map(wanted, pos, node) && Home->at_home(pos) && _abs(pos.y - base.y) < 1.5f)
            {
                best = score;
                best_pos = pos;
                best_node = node;
                found = true;
            }
        }
        pos = best_pos;
        node = best_node;
        if (found)
        {
            nlc_siege_set_target(pos, node, eNlcSiegeGoto, 6000 + u32(pos.distance_to(Position()) * 300.f));
            s.perch = true;
            s.fallback = true; // visible on purpose: stand facing the enemy, no exposure reselect
            SIEGE_LOG("~ [siege] [%s]: %s -> perch strike spot %.1f m from the enemy's ground point", cName().c_str(), why, pos.distance_to_xz(ground));
            return true;
        }
        SIEGE_LOG("~ [siege] [%s]: %s: perch strike: no spot on the ai-map", cName().c_str(), why);
    }

    Fvector2 ring;
    bool want_los = false;
    switch (kind)
    {
    case eNlcSiegePeek:
        ring.set(p.ambush_dist.x, p.watch_dist.y);
        want_los = true;
        break;
    case eNlcSiegeRetreat: ring.set(p.retreat_dist * 0.8f, p.retreat_dist * 1.2f); break;
    case eNlcSiegeFlee: ring.set(p.retreat_dist * 1.5f, p.retreat_dist * 2.2f); break;
    default: ring = s.watch ? p.watch_dist : p.ambush_dist; break;
    }

    // NLC: is the monster exposed at its current spot (one 3-ray test, shared with the sneak rule below)
    int exposed_cache = -1;
    auto exposed_here = [&]() {
        if (exposed_cache < 0)
            exposed_cache = nlc_siege_visible(Position(), enemy) ? 1 : 0;
        return exposed_cache == 1;
    };
    // NLC: side guard (evasion pass): an exposed monster does not cross the line of sight of a watching enemy
    const bool guard = nlc_side_guard_on() && (kind == eNlcSiegeGoto || kind == eNlcSiegeRetreat || kind == eNlcSiegeFlee) && exposed_here();
    // NLC: ambush placement: rank hidden points by their distance to the enemy's ground point
    const bool near_anchor = kind == eNlcSiegeGoto && !s.watch && p.pick_near_anchor;
    auto rank_of = [&](const Fvector& pt) { return near_anchor ? pt.distance_to_xz(ground) : pt.distance_to(Position()); };

    CMonsterSquad* squad = monster_squad().get_squad(this);
    // NLC pass 2: why samples were rejected (a "no point" line with 0 checks said nothing)
    u32 rej_map = 0, rej_restr = 0, rej_home = 0, rej_lock = 0, rej_burn = 0, rej_ring = 0, rej_guard = 0, rej_height = 0;
    auto usable = [&](const Fvector& pt, u32 node) {
        if (!ai().level_graph().valid_vertex_id(node))
            return ++rej_map, false;
        if (!movement().restrictions().accessible(pt))
            return ++rej_restr, false;
        if (!Home->at_home(pt))
            return ++rej_home, false;
        if (squad && node != s.locked_node && squad->is_locked_cover(node))
            return ++rej_lock, false;
        if (nlc_siege_burned(pt))
            return ++rej_burn, false;
        const float d = pt.distance_to_xz(ground);
        if (d < ring.x * 0.9f || d > ring.y * 1.1f)
            return ++rej_ring, false;
        if (guard && nlc_guard_lateral(pt, enemy)) // NLC
            return ++rej_guard, false;
        return true;
    };

    Fvector best_pos{};
    u32 best_node = u32(-1);
    float best_dist = flt_max;
    LPCSTR best_kind = nullptr;
    Fvector fall_pos{};
    u32 fall_node = u32(-1);
    float fall_r = -1.f;
    u32 rays = 0;
    // NLC pass 2: lie to hide: a spot hidden only lying down, used when no standing-hidden one exists
    const bool try_lie = kind == eNlcSiegeGoto && p.lie_hide; // only a waiting spot is held lying down

    // NLC pass 3: cover tiers. Solid standing is the best (best_*); then solid lying, foliage-only standing, foliage-only
    // lying (two bush edges passed as cover and the monster stood in plain view)
    struct SCand
    {
        Fvector pos{};
        u32 node{u32(-1)};
        float rank{flt_max};
        void offer(const Fvector& at, u32 n, float r)
        {
            if (r >= rank)
                return;
            pos = at;
            node = n;
            rank = r;
        }
    };
    SCand c_lie, c_soft, c_soft_lie;
    // a hidden-kind candidate: true when it is hidden standing behind solid cover (the caller takes it as the best)
    auto grade = [&](const Fvector& pt, u32 node, float my) {
        ++rays;
        u8 tier = 2;
        nlc_siege_visible(pt, enemy, false, &tier);
        if (tier == 0)
            return true;
        if (tier == 1)
            c_soft.offer(pt, node, my);
        // a soft lying spot can only win while no solid lying and no soft standing spot exists
        if (try_lie && (my < c_lie.rank || (c_lie.node == u32(-1) && c_soft.node == u32(-1) && my < c_soft_lie.rank)))
        {
            u8 lt = 2;
            nlc_siege_visible(pt, enemy, true, &lt);
            if (lt == 0)
                c_lie.offer(pt, node, my);
            else if (lt == 1)
                c_soft_lie.offer(pt, node, my);
        }
        return false;
    };
    auto have_any = [&]() { return best_node != u32(-1) || c_lie.node != u32(-1) || c_soft.node != u32(-1) || c_soft_lie.node != u32(-1); };

    // 1. a cover point graded against the elevated position (hidden kinds)
    if (!want_los)
    {
        if (const CCoverPoint* cp = CoverMan->find_cover(ground, s.anchor, ring.x, ring.y))
        {
            const Fvector cpos = cp->position();
            const u32 cnode = cp->level_vertex_id();
            // NLC pass 3: a retreat or flee cover point no farther than the ring from the monster and on its own side of
            // the anchor (a cat ran 48-50 m around or under the perch to one)
            bool cp_ok = true;
            if (kind == eNlcSiegeRetreat || kind == eNlcSiegeFlee)
            {
                Fvector a = Fvector().sub(Position(), ground), b = Fvector().sub(cpos, ground);
                a.y = b.y = 0.f;
                cp_ok = cpos.distance_to_xz(Position()) <= ring.y && (a.square_magnitude() < EPS_L || b.square_magnitude() < EPS_L || a.dotproduct(b) >= 0.f);
                if (!cp_ok)
                    ++rej_ring;
            }
            if (cp_ok && usable(cpos, cnode))
            {
                const float my = rank_of(cpos); // NLC
                if (grade(cpos, cnode, my))
                {
                    best_pos = cpos;
                    best_node = cnode;
                    best_dist = my;
                    best_kind = "cover";
                }
            }
        }
    }

    // 2. samples on rings around the enemy's ground point; the nearest one with the wanted visibility; hidden kinds
    // try a farther ring before settling for a visible point (open ground). NLC pass 3: the far ring only when the
    // phase ring gave nothing hidden in any tier (a foliage or lying spot near beats a 35-60 m run)
    const Fvector2 phase_ring = ring;
    for (int pass = 0; pass < (want_los ? 1 : 2) && best_node == u32(-1) && (pass == 0 || !have_any()); ++pass)
    {
        if (pass == 1)
            ring.set(phase_ring.y, phase_ring.y * 1.7f);
        const float start = ::Random.randF(0.f, PI_MUL_2);
        for (float k : {0.15f, 0.55f, 0.95f})
        {
            const float r = ring.x + (ring.y - ring.x) * k;
            for (int i = 0; i < 8; ++i)
            {
                const float a = start + float(i) * PI_DIV_4 + k;
                Fvector pt;
                pt.set(ground.x + _cos(a) * r, ground.y, ground.z + _sin(a) * r);
                const u32 node = ai().level_graph().vertex_id(pt);
                if (!ai().level_graph().valid_vertex_id(node))
                    continue;
                pt = ai().level_graph().vertex_position(node);
                if (_abs(pt.y - ground.y) > 6.f)
                {
                    ++rej_height;
                    continue; // other floors, cliffs
                }
                if (!usable(pt, node))
                    continue;
                if (!want_los && pass == 0 && r > fall_r)
                {
                    fall_r = r;
                    fall_pos = pt;
                    fall_node = node;
                }
                const float my = rank_of(pt); // NLC
                if (my >= best_dist)
                    continue;
                if (want_los)
                {
                    ++rays;
                    if (!nlc_siege_visible(pt, enemy))
                        continue;
                }
                else if (!grade(pt, node, my)) // NLC pass 3: the lower tiers are noted inside
                    continue;
                best_pos = pt;
                best_node = node;
                best_dist = my;
                best_kind = "ring";
            }
        }
    }

    // NLC pass 2: no standing-hidden spot: one hidden while lying down beats a visible fallback
    bool lie = false;
    bool soft = false; // NLC pass 3
    if (best_node == u32(-1))
    {
        const SCand* c = c_lie.node != u32(-1) ? &c_lie : (c_soft.node != u32(-1) ? &c_soft : (c_soft_lie.node != u32(-1) ? &c_soft_lie : nullptr));
        if (c)
        {
            best_pos = c->pos;
            best_node = c->node;
            best_dist = c->rank;
            lie = c != &c_soft;
            soft = c != &c_lie;
            best_kind = c == &c_lie ? "lying" : (c == &c_soft ? "foliage" : "lying in foliage");
        }
    }

    // NLC: side guard: no usable hidden point without crossing the line of sight: back straight off (radial escape)
    if (best_node == u32(-1) && guard)
    {
        if (nlc_siege_radial_escape(why, true, eNlcSiegeGoto))
            return true;
    }

    // NLC: a side-guard species (bloodsucker) does not hold a visible spot when a hidden one exists farther out: the
    // retreat ring first (a low rock gave a visible fallback 7 m away, held side-on for seconds)
    if (best_node == u32(-1) && kind == eNlcSiegeGoto && nlc_side_guard_on())
    {
        SIEGE_LOG("~ [siege] [%s]: %s: no close hidden point, trying the retreat ring", cName().c_str(), why);
        if (nlc_siege_pick(eNlcSiegeRetreat, "hide far"))
            return true;
    }

    if (best_node == u32(-1))
    {
        if (want_los || fall_node == u32(-1))
        {
            SIEGE_LOG("~ [siege] [%s]: %s: no %s point (%.0f-%.0f m, %u rays; rejected: map %u, restrictor %u, home %u, locked %u, burned %u, ring %u, "
                      "side guard %u, height %u)",
                cName().c_str(), why, nlc_siege_move_name(kind), ring.x, ring.y, rays, rej_map, rej_restr, rej_home, rej_lock, rej_burn, rej_ring, rej_guard, rej_height);
            return false;
        }
        // no hidden point: the farthest usable one of the phase ring, lying low there
        best_pos = fall_pos;
        best_node = fall_node;
        best_kind = "fallback (visible)";
    }

    const bool sneak = kind == eNlcSiegeGoto && p.gait != ACT_RUN && !exposed_here();
    const float dist = best_pos.distance_to(Position());
    const float speed_k = sneak ? 900.f : 300.f;
    nlc_siege_set_target(best_pos, best_node, kind, 6000 + u32(dist * speed_k));
    s.sneak = sneak;
    s.fallback = best_kind && !xr_strcmp(best_kind, "fallback (visible)");
    s.lie = lie; // NLC pass 2
    s.soft = soft; // NLC pass 3
    // a watcher peeking looks hard (the stealth hunt factor): a short peek at 30 m would rarely see anything
    if (kind == eNlcSiegePeek)
    {
        CVisualMemoryManager& v = memory().visual();
        v.m_nlc_rate_k = std::max(v.m_nlc_rate_k, p.peek_detect_k);
        s.peek_boost = true;
    }
    SIEGE_LOG("~ [siege] [%s]: %s -> %s %s, %.1f m away, %.1f m from the enemy's ground point, %u checks%s", cName().c_str(), why, nlc_siege_move_name(kind),
        best_kind, dist, best_pos.distance_to_xz(ground), rays, sneak ? ", sneaking" : "");
    return true;
}

void CBaseMonster::nlc_siege_set_target(const Fvector& pos, u32 node, ENlcSiegeMove kind, u32 timeout)
{
    SNlcSiege& s = m_nlc_siege;
    if (kind != eNlcSiegePeek) // NLC pass 3: a peek keeps its hidden spot locked (it comes back to it)
        nlc_siege_unlock();

    s.move = kind;
    s.target = pos;
    s.target_node = node;
    s.hold_until = 0;
    s.sneak = false;
    s.escape = false; // NLC: set again by the side-guard escape after this call
    s.perch = false; // NLC: set again by the perch strike after this call
    s.fallback = false;
    s.lie = false; // NLC pass 2: set again by the pick after this call
    s.soft = false; // NLC pass 3: likewise
    s.perch_since = 0;
    if (s.peek_boost && kind != eNlcSiegePeek)
    {
        memory().visual().m_nlc_rate_k = 1.f;
        s.peek_boost = false;
    }
    s.move_until = Device.dwTimeGlobal + timeout;

    // waiting spots are spread over the squad (the home-point state's cover locks)
    if (kind == eNlcSiegeGoto || kind == eNlcSiegeRetreat || kind == eNlcSiegeFlee)
    {
        if (CMonsterSquad* squad = monster_squad().get_squad(this))
        {
            squad->lock_cover(node);
            s.locked_node = node;
        }
    }

    path().prepare_builder();
}

// NLC: a bloodsucker's ambush hold (cloak hold, evasion pass): holding a hidden point, or moving there unseen
bool CBaseMonster::nlc_siege_hidden_hold() const
{
    const SNlcSiege& s = m_nlc_siege;
    if (!s.active || s.fled)
        return false;
    // NLC: every hold or move of the siege except a perch-strike spot (a bloodsucker held a visible fallback fully
    // visible for 87 s); a cloaked bloodsucker takes half damage there
    return !s.perch;
}

void CBaseMonster::nlc_siege_perch_abandon()
{
    SNlcSiege& s = m_nlc_siege;
    if (!s.active || !s.perch)
        return;
    s.perch = false;
    s.fallback = false;
    s.reselect = true;
}

void CBaseMonster::nlc_siege_hold(u32 time_ms)
{
    SNlcSiege& s = m_nlc_siege;
    // NLC pass 3: a peek too (a failed retreat pick after a shot at the edge held 6-12 s in the peek branch); the peek's
    // own hold at the edge is set directly where it starts
    if (s.move == eNlcSiegeGoto || s.move == eNlcSiegeNone || s.move == eNlcSiegePeek)
    {
        if (s.move == eNlcSiegePeek && s.peek_boost)
        {
            memory().visual().m_nlc_rate_k = 1.f;
            s.peek_boost = false;
        }
        s.move = eNlcSiegeHold;
    }
    s.hold_until = Device.dwTimeGlobal + std::max(time_ms, 500u);
}

void CBaseMonster::nlc_siege_burn_target()
{
    SNlcSiege& s = m_nlc_siege;
    if (s.target_node == u32(-1))
        return;
    nlc_siege_burn_at(s.target);
}

// NLC pass 2: an area, not a node: a re-pick 1 m from an exposed spot was exposed again
void CBaseMonster::nlc_siege_burn_at(const Fvector& pt)
{
    SNlcSiege& s = m_nlc_siege;
    const u32 now = Device.dwTimeGlobal;
    // the same area again: refresh it instead of using a slot
    for (auto& b : s.burned)
        if (b.time && now < b.time + m_nlc_siege_p.burn_ms && b.pos.distance_to_xz(pt) < 1.5f)
        {
            b.time = now;
            return;
        }
    auto& b = s.burned[s.burned_next % 4];
    b.pos = pt;
    b.time = now;
    s.burned_next = u8((s.burned_next + 1) % 4);
}

bool CBaseMonster::nlc_siege_burned(const Fvector& pt, u32 ignore_since) const
{
    const SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    if (p.burn_radius <= 0.f)
        return false;
    const u32 now = Device.dwTimeGlobal;
    for (const auto& b : s.burned)
        if (b.time && now < b.time + p.burn_ms && !(ignore_since && b.time >= ignore_since) && b.pos.distance_to_xz(pt) < p.burn_radius)
            return true;
    return false;
}

// NLC pass 2: straight away from the enemy (the side-guard escape, now for everyone): 4-20 m, hidden first; a fled
// monster also takes a visible spot (moving beats standing)
bool CBaseMonster::nlc_siege_radial_escape(LPCSTR why, bool need_hidden, ENlcSiegeMove kind)
{
    SNlcSiege& s = m_nlc_siege;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    Fvector away;
    away.sub(Position(), enemy->Position());
    away.y = 0.f;
    const u32 mine = ai_location().level_vertex_id();
    u32 rays = 0;
    if (away.square_magnitude() > EPS_L && ai().level_graph().valid_vertex_id(mine))
    {
        away.normalize();
        for (float d : {4.f, 7.f, 10.f, 14.f, 20.f})
        {
            const float j = deg2rad(::Random.randF(-25.f, 25.f));
            const float cs = _cos(j), sn = _sin(j);
            Fvector pt;
            pt.set(Position().x + (away.x * cs - away.z * sn) * d, Position().y, Position().z + (away.x * sn + away.z * cs) * d);
            if (!ai().level_graph().valid_vertex_position(pt))
                continue;
            const u32 node = ai().level_graph().vertex_id(pt);
            if (!ai().level_graph().valid_vertex_id(node))
                continue;
            pt = ai().level_graph().vertex_position(node);
            if (_abs(pt.y - Position().y) > 3.f || !movement().restrictions().accessible(pt) || !Home->at_home(pt) || nlc_siege_burned(pt))
                continue;
            if (!ai().level_graph().valid_vertex_id(ai().level_graph().check_position_in_direction(mine, Position(), pt)))
                continue;
            ++rays;
            if (need_hidden && nlc_siege_visible(pt, enemy))
                continue;
            nlc_siege_set_target(pt, node, kind, 6000 + u32(d * 300.f));
            s.escape = kind == eNlcSiegeGoto;
            EVADE_LOG("~ [evade] [%s]: %s: radial escape %.0f m (%s), %u checks", cName().c_str(), why, d, need_hidden ? "hidden" : "any", rays);
            return true;
        }
    }
    EVADE_LOG("~ [evade] [%s]: %s: no radial move (%u checks)", cName().c_str(), why, rays);
    return false;
}

// NLC pass 2: a fled monster always moves away or hides: flee ring, retreat ring, straight away (hidden, then any),
// else the stock run-away (the siege ends with "fled: stuck"). A boar stood 22 s at a dead end, shot and silent.
bool CBaseMonster::nlc_siege_flee_ladder(LPCSTR why)
{
    SNlcSiege& s = m_nlc_siege;
    if (nlc_siege_pick(eNlcSiegeFlee, why))
        return true;
    if (nlc_siege_pick(eNlcSiegeRetreat, "flee near"))
    {
        s.move = eNlcSiegeFlee; // hold and rest as a flight
        return true;
    }
    if (nlc_siege_radial_escape("flee", true, eNlcSiegeFlee) || nlc_siege_radial_escape("flee", false, eNlcSiegeFlee))
        return true;
    const u32 now = Device.dwTimeGlobal;
    s.stock_flee_until = now + 8000;
    s.end_reason = "fled: stuck";
    m_nlc_supp.run_away_at = now;
    SIEGE_LOG("~ [siege] [%s]: %s: no way out, stock run-away", cName().c_str(), why);
    return false;
}

// NLC pass 2: elev_style = crowd (zombies): a spot 1.5-5 m around the enemy itself, line of sight ignored
bool CBaseMonster::nlc_siege_pick_crowd(LPCSTR why)
{
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    const u32 v = enemy->ai_location().level_vertex_id();
    if (!ai().level_graph().valid_vertex_id(v))
        return false;
    Fvector base = enemy->Position();
    base.y = ai().level_graph().vertex_position(v).y;
    CMonsterSquad* squad = monster_squad().get_squad(this);
    const float start = ::Random.randF(0.f, PI_MUL_2);
    Fvector best_pos{};
    u32 best_node = u32(-1);
    float best = flt_max;
    for (int i = 0; i < 12; ++i)
    {
        const float a = start + float(i) * PI_MUL_2 / 12.f;
        const float r = ::Random.randF(p.crowd_dist.x, p.crowd_dist.y);
        Fvector wanted;
        wanted.set(base.x + _cos(a) * r, base.y, base.z + _sin(a) * r);
        Fvector pos;
        u32 node;
        if (!nlc_point_on_map(wanted, pos, node) || !Home->at_home(pos) || _abs(pos.y - base.y) > 2.5f)
            continue;
        if (squad && node != m_nlc_siege.locked_node && squad->is_locked_cover(node))
            continue;
        const float d = pos.distance_to(Position());
        if (d < best)
        {
            best = d;
            best_pos = pos;
            best_node = node;
        }
    }
    if (best_node == u32(-1))
    {
        SIEGE_LOG("~ [siege] [%s]: %s: no crowd spot", cName().c_str(), why);
        return false;
    }
    nlc_siege_set_target(best_pos, best_node, eNlcSiegeGoto, 6000 + u32(best * 600.f));
    m_nlc_siege.fallback = true; // in view on purpose: no exposure reselect
    SIEGE_LOG("~ [siege] [%s]: %s -> crowd spot %.1f m away, %.1f m from the enemy", cName().c_str(), why, best, best_pos.distance_to_xz(base));
    return true;
}

// NLC pass 2: the base perch strike: species with elev_jump go to a spot their jump reaches the enemy from
bool CBaseMonster::nlc_siege_perch_strike(const CEntityAlive* enemy, float& strike_dist)
{
    const SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    if (!p.jump || !enemy || !smart_cast<const CActor*>(enemy) || Device.dwTimeGlobal < s.jump_block_until)
        return false;
    const u32 v = enemy->ai_location().level_vertex_id();
    if (!ai().level_graph().valid_vertex_id(v))
        return false;
    const float h = enemy->Position().y - ai().level_graph().vertex_position(v).y;
    if (h < p.jump_min_h || h > p.jump_max_h)
        return false;
    // the jump band is 3D, feet to the enemy's centre (about 0.9 m above its feet): the xz distance for mid band
    const float mid = 0.5f * (p.jump_min + p.jump_max);
    const float dy = h + 0.9f;
    if (mid <= dy + 0.5f)
        return false; // too high for this band
    strike_dist = std::max(_sqrt(mid * mid - dy * dy), 1.5f);
    return true;
}

void CBaseMonster::nlc_siege_perch_shot()
{
    SNlcSiege& s = m_nlc_siege;
    if (!m_nlc_siege_p.jump)
        return;
    s.jump_block_until = Device.dwTimeGlobal + m_nlc_siege_p.jump_block;
    SIEGE_LOG("~ [siege] [%s]: shot at the jump spot: no jump-up for %u s", cName().c_str(), m_nlc_siege_p.jump_block / 1000);
}

// NLC pass 2: at the perch-strike spot: face the enemy, wait for range and angle, roll, jump (CControlJump checks the
// species delay, band, angle, height and the trajectory); give the spot up after jump_wait without a jump
void CBaseMonster::nlc_siege_try_jump(const CEntityAlive* enemy)
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const u32 now = Device.dwTimeGlobal;
    if (!s.perch_since)
        s.perch_since = now;
    if (now > s.perch_since + p.jump_wait)
    {
        s.jump_block_until = now + p.jump_block;
        SIEGE_LOG("~ [siege] [%s]: no jump-up from the spot in %u s: giving it up for %u s", cName().c_str(), p.jump_wait / 1000, p.jump_block / 1000);
        nlc_siege_perch_abandon();
        return;
    }
    dir().face_target(enemy);
    if (now < s.next_jump)
        return;

    Fvector target;
    enemy->Center(target);
    const float dist = target.distance_to(Position());
    Fvector face = Direction();
    face.y = 0.f;
    Fvector to = Fvector().sub(enemy->Position(), Position());
    to.y = 0.f;
    const float off = (face.square_magnitude() < EPS_L || to.square_magnitude() < EPS_L) ? 0.f : angle_between_vectors(face, to);
    LPCSTR why = nullptr;
    if (dist < p.jump_min || dist > p.jump_max)
        why = "distance";
    else if (off > p.jump_angle)
        why = "facing";
    if (why)
    {
        if (now >= s.jump_log_next)
        {
            s.jump_log_next = now + 2000;
            SIEGE_LOG("~ [siege] [%s]: jump-up waits: %s (%.1f m, %.0f deg)", cName().c_str(), why, dist, rad2deg(off));
        }
        return;
    }
    // a failed roll or a refusal (the species jump_delay after an earlier jump, the trajectory) retries soon; only a
    // jump starts the cooldown. jump_wait bounds the whole stay at the spot.
    if (::Random.randF() >= p.jump_chance)
    {
        s.next_jump = now + 2500;
        SIEGE_LOG("~ [siege] [%s]: jump-up roll failed, next roll in 2.5 s", cName().c_str());
        return;
    }
    if (!com_man().get_jump_control()) // elev_jump on a species without the jump ability
    {
        s.jump_block_until = now + 600000;
        Msg("! [siege] [%s]: elev_jump set but the species has no jump control", cName().c_str());
        nlc_siege_perch_abandon();
        return;
    }
    // NLC: a species whose jump gate is closed (the tushkano's) opens it for this call only
    m_nlc_siege_jump_call = true;
    const bool jumped = com_man().jump_if_possible(target, const_cast<CEntityAlive*>(enemy), true, true, true);
    m_nlc_siege_jump_call = false;
    if (jumped)
    {
        s.next_jump = now + rand_ms(p.jump_cooldown);
        s.jumped_at = now;
        s.offmap_logged = false;
        s.perch_since = now;
        SIEGE_LOG("~ [siege] [%s]: jump-up at [%s], %.1f m, %.1f m up", cName().c_str(), enemy->cName().c_str(), dist, enemy->Position().y - Position().y);
    }
    else
    {
        s.next_jump = now + 1000;
        if (now >= s.jump_log_next)
        {
            s.jump_log_next = now + 2000;
            SIEGE_LOG("~ [siege] [%s]: jump-up refused by the jump control (%.1f m)", cName().c_str(), dist);
        }
    }
}

u8 CBaseMonster::nlc_siege_script_state() const
{
    const SNlcSiege& s = m_nlc_siege;
    if (!s.active)
        return 0;
    if (s.fled)
        return 4;
    if (s.perch)
        return 3;
    if (s.move == eNlcSiegePeek)
        return 2;
    return 1;
}

// a request is valid for 1.5 s (a lair dog pack can leave the attack state meanwhile; a stale request fired minutes later)
bool CBaseMonster::nlc_take_run_away()
{
    if (!m_nlc_supp.run_away_at)
        return false;
    const bool fresh = Device.dwTimeGlobal < m_nlc_supp.run_away_at + 1500;
    m_nlc_supp.run_away_at = 0;
    return fresh;
}

void CBaseMonster::nlc_siege_unlock()
{
    SNlcSiege& s = m_nlc_siege;
    if (s.locked_node == u32(-1))
        return;
    if (CMonsterSquad* squad = monster_squad().get_squad(this))
        squad->unlock_cover(s.locked_node);
    s.locked_node = u32(-1);
}

// watchers: the lowest-ID besiegers of this enemy in the squad (elev_watch_count)
void CBaseMonster::nlc_siege_update_watcher()
{
    SNlcSiege& s = m_nlc_siege;
    const u32 now = Device.dwTimeGlobal;
    if (now < s.next_watcher)
        return;
    s.next_watcher = now + 2000;

    u32 rank = 0;
    if (CMonsterSquad* squad = monster_squad().get_squad(this))
    {
        xr_vector<CEntity*> mates;
        squad->nlc_members(mates);
        for (CEntity* e : mates)
        {
            CBaseMonster* m = smart_cast<CBaseMonster*>(e);
            if (!m || m == this || !m->g_Alive() || m->getDestroy())
                continue;
            const SNlcSiege& ms = m->m_nlc_siege;
            if (ms.active && !ms.fled && ms.enemy_id == s.enemy_id && m->ID() < ID())
                ++rank;
        }
    }

    const bool watcher = !s.fled && rank < m_nlc_siege_p.watch_count;
    if (watcher != s.watcher)
    {
        s.watcher = watcher;
        SIEGE_LOG("~ [siege] [%s]: %s", cName().c_str(), watcher ? "watcher" : "not a watcher");
    }
}

// rays from the enemy's eyes to five points of the body: top centre, both ends along the line toward the enemy (a
// holding monster faces it) and both sides; static geometry seen through materials by their transparency (fences,
// grates, glass do not hide; NLC pass 3: bushes are in the CFORM, see the `tier` foliage class). NLC pass 2: the body size comes
// from the bones (a boar's back stood above a rock that hid the old 0.9 m head point); lying scales the height.
bool CBaseMonster::nlc_siege_visible(const Fvector& feet, const CEntityAlive* enemy, bool lying, u8* tier) const
{
    if (tier)
        *tier = 0;
    if (nlc_siege_cloak_hidden(feet, enemy)) // NLC: open ground, cloaked out of view
        return false;
    Fvector eye = enemy->Position();
    eye.y += 1.7f;
    Fvector fwd = Fvector().sub(eye, feet);
    fwd.y = 0.f;
    if (fwd.square_magnitude() < EPS_L)
    {
        if (tier)
            *tier = 2;
        return true;
    }
    fwd.normalize();
    const Fvector side = Fvector().set(-fwd.z, 0.f, fwd.x);

    float h, hl, hw;
    nlc_body_dims(h, hl, hw);
    if (lying)
        h *= m_nlc_siege_p.lie_h_k;

    // ordered by how likely the ray is clear: a visible spot usually costs one ray
    Fvector points[5];
    points[0].set(feet.x, feet.y + h * 0.95f, feet.z);
    points[1].mad(feet, fwd, hl * 0.8f);
    points[1].y = feet.y + h * 0.8f;
    points[2].mad(feet, fwd, -hl * 0.8f);
    points[2].y = feet.y + h * 0.75f;
    points[3].mad(feet, side, hw);
    points[3].y = feet.y + h * 0.6f;
    points[4].mad(feet, side, -hw);
    points[4].y = feet.y + h * 0.6f;

    const float cutoff = m_nlc_siege_p.vis_min;
    if (!tier)
    {
        for (const Fvector& to : points)
            if (siege_ray_clear(eye, to, cutoff, this))
                return true;
        return false;
    }
    // NLC pass 3: the tier: visible on the first clear ray; else foliage-only when any ray was blocked only by foliage
    u8 t = 0;
    for (const Fvector& to : points)
    {
        const u8 c = siege_ray_class(eye, to, cutoff, m_nlc_siege_p.vis_soft, this);
        if (c == 2)
        {
            *tier = 2;
            return true;
        }
        t = std::max(t, c);
    }
    *tier = t;
    return false;
}

bool CBaseMonster::nlc_siege_see_through(const Fvector& from, const Fvector& to) const { return siege_ray_clear(from, to, m_nlc_siege_p.vis_min, this); }

bool CBaseMonster::nlc_siege_in_ring(const Fvector& pos) const
{
    const SNlcSiege& s = m_nlc_siege;
    if (!ai().level_graph().valid_vertex_id(s.anchor_node))
        return false;
    const Fvector2& ring = s.watch ? m_nlc_siege_p.watch_dist : m_nlc_siege_p.ambush_dist;
    const float d = pos.distance_to_xz(ai().level_graph().vertex_position(s.anchor_node));
    return d >= ring.x * 0.9f && d <= ring.y * 1.1f;
}

void CBaseMonster::nlc_siege_face(const Fvector& point)
{
    Fvector dir_xz = Direction();
    dir_xz.y = 0.f;
    Fvector to = Fvector().sub(point, Position());
    to.y = 0.f;
    if (to.square_magnitude() < 0.01f || dir_xz.square_magnitude() < EPS_L)
        return;

    if (_abs(angle_between_vectors(dir_xz, to)) > deg2rad(30.f))
    {
        const bool rotate_right = control().direction().is_from_right(point);
        anim().set_override_animation(rotate_right ? eAnimStandTurnRight : eAnimStandTurnLeft, 0);
        dir().face_target(point);
    }
}

//////////////////////////////////////////////////////////////////////////
// hooks
//////////////////////////////////////////////////////////////////////////

// a sound of the besieged enemy (feel_sound_new, before the stealth faint-shot return). Sounds that reach sound
// memory already renew the lock through the enemy's last-sensed time; a faint (suppressed outer-tier) shot does
// not, so it renews here, but only up to faint_patience.
void CBaseMonster::nlc_siege_on_noise(const CObject* who, int sound_type, const Fvector& position, float power)
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    if (!s.active || s.fled || !who || who->ID() != s.enemy_id || who != Actor())
        return;
    if (!nlc_stealth::monster_shot_is_faint(this, sound_type, power))
        return;

    const u32 now = Device.dwTimeGlobal;
    const u32 contact = (p.patience > p.faint_patience && now > p.patience - p.faint_patience) ? now - (p.patience - p.faint_patience) : now;
    if (contact > s.contact)
    {
        s.contact = contact;
        SIEGE_LOG("~ [siege] [%s]: faint shot, %.1f m from the anchor: lock at least %u s", cName().c_str(), position.distance_to(s.anchor), p.faint_patience / 1000);
    }
}

void CBaseMonster::nlc_siege_on_near_miss(const Fvector& origin)
{
    SNlcSiege& s = m_nlc_siege;
    if (!s.active || s.fled || s.move == eNlcSiegeRetreat || m_nlc_siege_p.crowd)
        return;
    const u32 now = Device.dwTimeGlobal;
    if (now < s.next_near_miss)
        return;
    s.next_near_miss = now + 2000;
    SIEGE_LOG("~ [siege] [%s]: near miss, spot exposed", cName().c_str());
    nlc_siege_burn_target();
    nlc_siege_burn_at(Position());
    if (s.move == eNlcSiegePeek) // NLC pass 3: a peeking monster ducks back to its cover
    {
        nlc_siege_peek_return("near miss");
        return;
    }
    s.reselect = true;
}

bool CBaseMonster::nlc_siege_on_bolt(const Fvector& position)
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    if (!s.active || !p.distractible || s.fled || s.watcher || (s.move != eNlcSiegeHold && s.move != eNlcSiegeGoto))
        return false;
    const u32 now = Device.dwTimeGlobal;
    if (now < s.contact + p.distract_after || position.distance_to(s.anchor) <= p.lock_radius)
        return false;

    Fvector pos;
    u32 node;
    if (!nlc_point_on_map(position, pos, node) || !Home->at_home(pos))
        return false;

    nlc_siege_set_target(pos, node, eNlcSiegeDistract, 15000);
    SIEGE_LOG("~ [siege] [%s]: bolt %.1f m from the anchor: going to look", cName().c_str(), position.distance_to(s.anchor));
    return true;
}

//////////////////////////////////////////////////////////////////////////
// NLC siege pass 3: pack losses per enemy (docs/DESIGN_monster_siege_pass2.md 20)
//////////////////////////////////////////////////////////////////////////

// called at the start of Die (before the state machine is finalized): squad mates and monsters of the same class within
// elev_loss_radius that fight the same enemy count the loss. The enemy is the killer when it is a living thing (its ID is
// read here, the pointer never stored), else (an anomaly, bleeding out) the dead monster's own enemy.
void CBaseMonster::nlc_pack_loss_notify(CObject* who)
{
    if (m_nlc_no_pack_loss || nlc_phantom()) // a psy dog's phantom, a sivol_psy_phantoms phantom (nlc_set_phantom)
        return;
    u16 enemy_id = u16(-1);
    const CEntityAlive* killer = smart_cast<const CEntityAlive*>(who);
    if (killer && killer != this)
        enemy_id = killer->ID();
    else if (m_nlc_siege.active)
        enemy_id = m_nlc_siege.enemy_id;
    else if (const CEntityAlive* e = EnemyMan.get_enemy())
        enemy_id = e->ID();
    if (enemy_id == u16(-1))
        return;

    xr_vector<CBaseMonster*> mates;
    auto add = [&](CBaseMonster* m) {
        if (!m || m == this || std::find(mates.begin(), mates.end(), m) != mates.end())
            return;
        if (m->nlc_pack_loss_counts(enemy_id))
            mates.push_back(m);
    };
    if (CMonsterSquad* squad = monster_squad().get_squad(this))
    {
        xr_vector<CEntity*> members;
        squad->nlc_members(members);
        for (CEntity* e : members)
            add(smart_cast<CBaseMonster*>(e));
    }
    if (m_nlc_siege_p.loss_radius > 0.f)
    {
        xr_vector<CObject*> nearest;
        Level().ObjectSpace.GetNearest(nearest, Position(), m_nlc_siege_p.loss_radius, this);
        for (CObject* o : nearest)
        {
            CBaseMonster* m = smart_cast<CBaseMonster*>(o);
            if (m && m->CLS_ID == CLS_ID)
                add(m);
        }
    }
    if (mates.empty())
        return;
    const u8 pack_n = u8(std::min<size_t>(mates.size() + 1, 255));
    for (CBaseMonster* m : mates)
        m->nlc_pack_loss_add(enemy_id, pack_n);
}

bool CBaseMonster::nlc_pack_loss_counts(u16 enemy_id)
{
    if (!g_Alive() || getDestroy() || m_nlc_no_pack_loss || nlc_phantom())
        return false;
    const CEntityAlive* e = EnemyMan.get_enemy();
    return (e && e->ID() == enemy_id) || (m_nlc_siege.active && m_nlc_siege.enemy_id == enemy_id);
}

void CBaseMonster::nlc_pack_loss_add(u16 enemy_id, u8 pack_n)
{
    SNlcLoss& l = m_nlc_loss;
    const u32 now = Device.dwTimeGlobal;
    // a loss against another enemy, or the window run out: a new count (an enemy flicker does not reset it)
    if (l.enemy_id != enemy_id || !l.count || now > l.last + m_nlc_siege_p.loss_window)
    {
        l.enemy_id = enemy_id;
        l.count = 0;
        l.pack_n = pack_n;
    }
    if (l.count < 255)
        ++l.count;
    l.last = now;
    if (m_nlc_siege_p.flee_losses) // NLC pass 2: "pack loss N of 0" was noise
        SIEGE_LOG("~ [siege] [%s]: pack loss %u of %u (pack of %u)%s", cName().c_str(), u32(l.count), nlc_flee_need(), u32(l.pack_n),
            m_nlc_siege.active ? "" : ", not besieging");
}

u32 CBaseMonster::nlc_flee_need() const
{
    const SNlcSiegeParams& p = m_nlc_siege_p;
    return std::max(p.flee_losses, u32(p.flee_share * float(m_nlc_loss.pack_n) + 0.5f));
}

bool CBaseMonster::nlc_pack_losses_over() const
{
    const SNlcLoss& l = m_nlc_loss;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    if (!p.flee_losses || !l.count || l.enemy_id != m_nlc_siege.enemy_id || Device.dwTimeGlobal > l.last + p.loss_window)
        return false;
    return l.count >= nlc_flee_need();
}

//////////////////////////////////////////////////////////////////////////
// NLC siege pass 3: edge peek
//////////////////////////////////////////////////////////////////////////

// a visible point close to the hidden spot (8 bearings at 3/8, 5/8 and all of elev_peek_reach), points outside the
// enemy's view cone first; the move stops at the first position that sees the enemy (the edge of the cover)
bool CBaseMonster::nlc_siege_pick_peek(const CEntityAlive* enemy, LPCSTR why)
{
    SNlcSiege& s = m_nlc_siege;
    const SNlcSiegeParams& p = m_nlc_siege_p;
    const Fvector here = Position();
    Fvector eye, view;
    const bool have_view = nlc_enemy_eye(enemy, eye, view);
    const float cone = m_nlc_evade_p.watch_cone;

    struct SPeek
    {
        Fvector pos;
        u32 node;
        float score;
    };
    SPeek cands[24];
    u32 n = 0;
    const float start = ::Random.randF(0.f, PI_MUL_2);
    for (float k : {0.375f, 0.625f, 1.f})
    {
        const float r = p.peek_reach * k;
        for (int i = 0; i < 8; ++i)
        {
            const float a = start + float(i) * PI_DIV_4 + k;
            Fvector pt;
            pt.set(here.x + _cos(a) * r, here.y, here.z + _sin(a) * r);
            const u32 node = ai().level_graph().vertex_id(pt);
            if (!ai().level_graph().valid_vertex_id(node))
                continue;
            pt = ai().level_graph().vertex_position(node);
            if (_abs(pt.y - here.y) > 2.f || !movement().restrictions().accessible(pt) || !Home->at_home(pt) || nlc_siege_burned(pt))
                continue;
            float score = pt.distance_to_xz(here);
            if (have_view)
            {
                const Fvector to = Fvector().sub(pt, eye);
                if (to.square_magnitude() > EPS_L && angle_between_vectors(view, to) < cone)
                    score += 6.f; // in the enemy's view: a point off its view first
            }
            cands[n++] = {pt, node, score};
        }
    }
    std::sort(cands, cands + n, [](const SPeek& a, const SPeek& b) { return a.score < b.score; });

    // at most 10 line tests (a hidden candidate costs 5 rays)
    for (u32 i = 0; i < n && i < 10; ++i)
    {
        if (!nlc_siege_visible(cands[i].pos, enemy))
            continue;
        // the way back: the held spot itself (its node is the one locked for this monster) with its posture and tier
        const bool at_target = s.target_node != u32(-1) && s.target.distance_to_xz(here) < 1.5f;
        const Fvector from = at_target ? s.target : here;
        const u32 from_node = at_target ? s.target_node : ai_location().level_vertex_id();
        const bool from_lie = s.lie, from_soft = s.soft;
        nlc_siege_set_target(cands[i].pos, cands[i].node, eNlcSiegePeek, 4000);
        s.peek_from = from;
        s.peek_from_node = from_node;
        s.peek_lie = from_lie;
        s.peek_soft = from_soft;
        s.peek_start = Device.dwTimeGlobal;
        s.peek_hold_start = s.peek_aim_at = 0;
        s.next_los = Device.dwTimeGlobal + 300;
        // a watcher peeking looks hard (the stealth hunt factor)
        CVisualMemoryManager& v = memory().visual();
        v.m_nlc_rate_k = std::max(v.m_nlc_rate_k, p.peek_detect_k);
        s.peek_boost = true;
        SIEGE_LOG("~ [siege] [%s]: %s -> edge peek toward a point %.1f m away (%u tests)", cName().c_str(), why, cands[i].pos.distance_to(here), i + 1);
        return true;
    }
    return false;
}

// back to the hidden spot it peeked from, at a run; a burned or lost spot: a new pick
void CBaseMonster::nlc_siege_peek_return(LPCSTR why)
{
    SNlcSiege& s = m_nlc_siege;
    if (ai().level_graph().valid_vertex_id(s.peek_from_node) && !nlc_siege_burned(s.peek_from, s.peek_start))
    {
        const float d = s.peek_from.distance_to(Position());
        nlc_siege_set_target(s.peek_from, s.peek_from_node, eNlcSiegeGoto, 4000 + u32(d * 300.f));
        s.lie = s.peek_lie; // a lie-only spot is held lying again (else the exposure poll burned it on return)
        s.soft = s.peek_soft;
        SIEGE_LOG("~ [siege] [%s]: peek ends (%s) -> back to its cover %.1f m", cName().c_str(), why, d);
        return;
    }
    SIEGE_LOG("~ [siege] [%s]: peek ends (%s), its cover is burned: a new spot", cName().c_str(), why);
    if (s.peek_boost)
    {
        memory().visual().m_nlc_rate_k = 1.f;
        s.peek_boost = false;
    }
    s.move = eNlcSiegeHold;
    s.hold_until = Device.dwTimeGlobal + 500;
    s.reselect = true;
}

// the enemy aims at the peeking monster: the crosshair object, or an armed enemy's view within evade_aim_angle of the
// head or the centre with a line to it (nlc_threat's centre ray never clears for a monster half behind an edge)
bool CBaseMonster::nlc_siege_peek_aimed(const CEntityAlive* enemy)
{
    if (smart_cast<const CActor*>(enemy) && HUD().GetCurrentRayQuery().O == this)
        return true;
    if (!nlc_enemy_armed(enemy))
        return false;
    Fvector eye, view;
    if (!nlc_enemy_eye(enemy, eye, view))
        return false;
    float h, hl, hw;
    nlc_body_dims(h, hl, hw);
    Fvector c, head = Position();
    Center(c);
    head.y += h * 0.9f;
    const float limit = m_nlc_evade_p.aim_angle;
    const bool in_cone = angle_between_vectors(view, Fvector().sub(c, eye)) < limit || angle_between_vectors(view, Fvector().sub(head, eye)) < limit;
    return in_cone && nlc_siege_visible(Position(), enemy);
}
