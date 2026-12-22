// NLC burer pass 7 (docs/BURER_REDESIGN.md 8.16, 8.17): push without wall damage, the blast's graze, the last seen part for
// the cover search and the bullet return, stamina drains with god mode estimates, unseen diagnostics, the shield effect
// (field sprite, dust, light, hum), held and returned bullets. Pass 6 is in burer_nlc6.cpp.
#include "stdafx.h"
#include "burer.h"
#include "burer_fx.h"
#include "../../../level.h"
#include "../../../actor.h"
#include "../../../actor_defs.h"
#include "../../../ActorCondition.h"
#include "../../../Inventory.h"
#include "../../../WeaponKnife.h"
#include "../../../WeaponBinoculars.h"
#include "../../../Actor_Flags.h"
#include "../../../Level_Bullet_Manager.h"
#include "../../../ParticlesObject.h"
#include "../../../PHWorld.h"
#include "../../../PhysicsCommon.h"
#include "../../../PHMovementControl.h"
#include "../../../characterphysicssupport.h"
#include "../../../memory_manager.h"
#include "../../../visual_memory_manager.h"
#include "../../../../xr_3da/CameraBase.h"
#include "../../../../xr_3da/IGame_Persistent.h"
#include "../../../../xr_3da/Environment.h"
#include "../../../../xr_3da/gamemtllib.h"
#include "../../../../Include/xrRender/Kinematics.h"
#include "../ai_monster_utils.h"

namespace
{
float nlc7_smooth(float a, float b, float v)
{
    const float t = std::clamp((v - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// the actor's stamina as it would be without god mode (shared by all burers)
float s_nlc_sim_power = 1.f;
u32 s_nlc_sim_time = 0;

void nlc7_color(LPCSTR section, LPCSTR key, LPCSTR fallback, Fvector& out)
{
    out.set(0.f, 0.f, 0.f);
    LPCSTR text = READ_IF_EXISTS(pSettings, r_string, section, key, fallback);
    if (sscanf(text, "%f,%f,%f", &out.x, &out.y, &out.z) != 3)
        Msg("! [burer] %s: %s = %s is not three numbers", section, key, text);
}

// what a ray meets first that hides the target (diagnostics only)
struct SNlc7Report
{
    CBurer* self;
    const CObject* target;
    float vis;
    float range;
    LPCSTR material;
    const CObject* object;
};

BOOL nlc7_report_cb(collide::rq_result& result, LPVOID params)
{
    SNlc7Report* r = static_cast<SNlc7Report*>(params);
    if (!result.O)
    {
        const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + result.element;
        const SGameMtl* mtl = GMLib.GetMaterialByIdx(T->material);
        r->vis *= mtl->fVisTransparencyFactor;
        if (!r->material || mtl->fVisTransparencyFactor < 0.05f)
        {
            r->material = mtl->m_Name.c_str();
            r->range = result.range;
        }
        return r->vis > 0.01f;
    }
    if (result.O == r->target || result.O == r->self || smart_cast<CInventoryItem*>(result.O))
        return TRUE;
    r->vis = 0.f;
    r->object = result.O;
    r->range = result.range;
    return FALSE;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// config and lifecycle

void CBurer::nlc_load_pass7(LPCSTR section)
{
    // push
    m_nlc_push_launch = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_push_launch", false);
    m_nlc_push_no_crash = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_push_no_crash", false);
    m_nlc_push_wall_hit = READ_IF_EXISTS(pSettings, r_float, section, "nlc_push_wall_hit", 0.05f);
    m_nlc_push_end_speed = READ_IF_EXISTS(pSettings, r_float, section, "nlc_push_end_speed_max", 13.f);

    // graze
    m_nlc_near_miss.load(section);
    m_nlc_gravi_graze = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_gravi_graze", false);
    m_nlc_gravi_graze_stamina = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_graze_stamina", 0.08f);
    m_nlc_drain_floor_hit = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_drain_floor_hit", 0.f), 0.f, 0.9f);
    m_nlc_drain_floor_view = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_drain_floor_view", 0.f), 0.f, 0.9f);
    m_nlc_gravi_graze_shake = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_graze_shake", 3.f);

    // last seen part, eye point
    m_nlc_aim_memory_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_cover_aim_memory_ms", 0);
    m_nlc_expose_eye = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_expose_eye", false);

    // returned bullets
    m_nlc_catch_streaks = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_catch_streaks", false);
    m_nlc_catch_return_speed = READ_IF_EXISTS(pSettings, r_float, section, "nlc_catch_return_speed", 0.f);
    m_nlc_catch_memory_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_catch_memory_ms", 0);
    m_nlc_catch_new_sight = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_catch_new_sight", false);

    // passive field
    m_nlc_deflect_particle = READ_IF_EXISTS(pSettings, r_string, section, "nlc_deflect_particle", "");

    // shield effect
    NlcShieldFx& f = m_nlc_sfx;
    f.particle = READ_IF_EXISTS(pSettings, r_string, section, "nlc_shield_fx", "");
    f.dust = READ_IF_EXISTS(pSettings, r_string, section, "nlc_shield_fx_dust", "");
    f.radius = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_fx_radius", 1.25f), 0.3f, 1.4f);
    f.height = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_fx_height", 1.f);
    f.bright_day = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_fx_bright_day", 1.f);
    f.bright_night = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_fx_bright_night", 0.6f);
    f.light_range = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_fx_light_range", 0.f);
    nlc7_color(section, "nlc_shield_fx_light_color", "0.16,0.24,0.30", f.light_cold);
    nlc7_color(section, "nlc_shield_fx_light_hot", "0.42,0.19,0.09", f.light_hot);
    f.hum_volume = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_hum_volume", 0.5f);
    f.hum_pitch = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_hum_pitch", 1.5f);
    f.tick_volume = READ_IF_EXISTS(pSettings, r_float, section, "nlc_shield_tick_volume", 0.4f);
    const auto sound = [section](ref_sound& snd, LPCSTR key) {
        LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, key, "");
        if (name && name[0])
            ::Sound->create(snd, name, st_Effect, SOUND_TYPE_WORLD);
    };
    sound(f.hum, "nlc_shield_hum");
    sound(f.tick, "nlc_shield_tick");
    sound(f.crack, "nlc_shield_crack");
}

void CBurer::nlc_reinit_pass7()
{
    m_nlc_push_guard = false;
    m_nlc_gravi_grazed = false;
    m_nlc_near.done = true;
    m_nlc_expose_aim_time = 0;
    m_nlc_probe_note = "not run";
    m_nlc_probe_static = m_nlc_probe_object = m_nlc_probe_foliage = 0;
    m_nlc_unseen_since = 0;
    m_nlc_unseen_log_next = 0;
    m_nlc_unseen_hit_next = 0;
    m_nlc_drain_log.clear();
    nlc_shield_fx_kill();
}

void CBurer::nlc_pass7_update()
{
    nlc_unseen_status();
}

//////////////////////////////////////////////////////////////////////////
// Push: no collision damage while the hold drives the actor into something; one small capped knock instead

void CBurer::nlc_push_guard_begin(CActor* actor, u32 hold_ms)
{
    m_nlc_push_guard = false;
    CCharacterPhysicsSupport* cps = actor->character_physics_support();
    if (!m_nlc_push_no_crash || !hold_ms || !cps || !cps->movement() || !ph_world)
        return;
    m_nlc_push_guard = true;
    m_nlc_push_start = Device.dwTimeGlobal;
    m_nlc_push_sim_frame = Device.dwFrame;
    m_nlc_push_fails = 0;
    m_nlc_push_sim = 0.f;
    m_nlc_push_prev_dt = Device.fTimeDelta;
    m_nlc_push_check_pos = actor->Position();
    cps->movement()->BlockDamageSet(u64(ceilf(float(hold_ms + 150) * 0.001f / float(fixed_step))));
}

u16 CBurer::s_nlc_launch_by = u16(-1);

void CBurer::nlc_launch_actor(CActor* actor, const Fvector& v, u32 ms)
{
    s_nlc_launch_by = ID();
    actor->character_physics_support()->movement()->nlc_launch(v, ms);
}

void CBurer::nlc_launch_actor_stop(CActor* actor)
{
    CCharacterPhysicsSupport* cps = actor ? actor->character_physics_support() : nullptr;
    if (!m_nlc_push_launch || s_nlc_launch_by != ID() || !cps || !cps->movement())
        return;
    s_nlc_launch_by = u16(-1);
    cps->movement()->nlc_launch_stop();
}

// something solid right in front of him, on the way of the push
bool CBurer::nlc_push_wall(CActor* actor, LPCSTR* what) const
{
    Fvector dir = m_nlc_push_vel;
    dir.y = 0.f;
    if (dir.magnitude() < EPS_L)
        return false;
    dir.normalize();
    for (float off : {0.3f, 0.9f, 1.4f})
    {
        if (off > 1.2f && (actor->MovingState() & mcCrouch))
            continue;
        const Fvector from = Fvector().set(actor->Position().x, actor->Position().y + off, actor->Position().z);
        collide::rq_result rq;
        if (!Level().ObjectSpace.RayPick(from, dir, 0.9f, collide::rqtBoth, rq, actor))
            continue;
        if (rq.O)
        {
            if (smart_cast<CInventoryItem*>(rq.O))
                continue;
            if (what)
                *what = rq.O->cNameSect().c_str();
            return true;
        }
        const SGameMtl* mtl = GMLib.GetMaterialByIdx((Level().ObjectSpace.GetStaticTris() + rq.element)->material);
        if (mtl->Flags.test(SGameMtl::flPassable))
            continue;
        if (what)
            *what = mtl->m_Name.c_str();
        return true;
    }
    return false;
}

void CBurer::nlc_push_retry(CActor* actor, LPCSTR why)
{
    CCharacterPhysicsSupport* cps = actor->character_physics_support();
    const u32 now = Device.dwTimeGlobal;
    if (m_nlc_push_again >= 2 || now >= m_nlc_push_until || !cps || !cps->movement())
        return;
    ++m_nlc_push_again;
    nlc_log("%s push: %s, launched again (%u)", m_nlc_push_kind, why, m_nlc_push_again);
    nlc_launch_actor(actor, m_nlc_push_vel, _max(m_nlc_push_until - now, u32(100)));
}

// true: the actor is held up by something, the hold must end
bool CBurer::nlc_push_blocked(CActor* actor)
{
    const u32 now = Device.dwTimeGlobal;
    if (!m_nlc_push_guard || m_nlc_push_sim_frame == Device.dwFrame)
        return false;
    // only what physics has stepped counts (it runs after this, by fTimeDelta, which is capped): a frame hitch is no wall
    m_nlc_push_sim_frame = Device.dwFrame;
    m_nlc_push_sim += m_nlc_push_prev_dt;
    m_nlc_push_prev_dt = Device.fTimeDelta;
    if (m_nlc_push_sim < 0.08f)
        return false;
    Fvector dir = m_nlc_push_vel;
    dir.y = 0.f;
    const float speed = dir.magnitude();
    const float expected = speed * m_nlc_push_sim;
    const Fvector moved = Fvector().sub(actor->Position(), m_nlc_push_check_pos);
    m_nlc_push_sim = 0.f;
    m_nlc_push_check_pos = actor->Position();
    if (speed < EPS_L)
        return false;
    dir.div(speed);
    const float got = moved.x * dir.x + moved.z * dir.z;
    if (got >= expected * 0.3f)
    {
        m_nlc_push_fails = 0;
        return false;
    }
    if (++m_nlc_push_fails < 2)
        return false;

    LPCSTR what = "?";
    const bool wall = !m_nlc_push_launch || nlc_push_wall(actor, &what);
    if (!wall && m_nlc_push_again < 2)
    {
        nlc_push_retry(actor, "no way made, no wall there");
        m_nlc_push_fails = 0;
        return false;
    }
    if (wall)
        nlc_log("%s push: blocked after %u ms (%.2f of %.2f m in the last step) by %s, wall knock %.2f%s", m_nlc_push_kind, now - m_nlc_push_start, got, expected, what,
            m_nlc_push_wall_hit, GodMode() ? " (god mode)" : "");
    else
        nlc_log("%s push: stuck after %u ms (%.2f of %.2f m in the last step), no wall found", m_nlc_push_kind, now - m_nlc_push_start, got, expected);
    if (wall && m_nlc_push_wall_hit > 0.f)
    {
        IKinematics* kinematics = smart_cast<IKinematics*>(actor->Visual());
        u16 bone = kinematics ? kinematics->LL_BoneID("bip01_spine1") : 0;
        if (bone == BI_NONE)
            bone = kinematics->LL_GetBoneRoot();
        nlc_hit_bone(actor, m_nlc_push_wall_hit, dir, bone, ALife::eHitTypeStrike);
    }
    return true;
}

// the hold is over: what is left of the speed must stay under the crash speed (14 m/s), or the first wall met while coasting
// costs health again; the vertical part (a real fall) is untouched
void CBurer::nlc_push_guard_end(CActor* actor, bool blocked)
{
    if (!m_nlc_push_guard)
        return;
    m_nlc_push_guard = false;
    CCharacterPhysicsSupport* cps = actor->character_physics_support();
    if (!cps || !cps->movement())
        return;
    nlc_launch_actor_stop(actor);
    Fvector v;
    cps->movement()->GetCharacterVelocity(v);
    const float h = _sqrt(v.x * v.x + v.z * v.z);
    const float limit = blocked ? 1.f : m_nlc_push_end_speed;
    if (h <= limit || h < EPS_L)
        return;
    v.x *= limit / h;
    v.z *= limit / h;
    cps->movement()->SetVelocity(v);
}

//////////////////////////////////////////////////////////////////////////
// Exposure helpers: the actor's own eye as a second sample of the head, the last seen part

float CBurer::nlc_expose_bone_vis(const Fvector& from, CActor* actor, NlcExposeBone& bone, Fvector& pos, LPCSTR* blocker)
{
    if (!nlc_expose_bone_pos(actor, bone, pos))
        return -1.f;
    const float vis = nlc_ray_vis(from, pos, actor, blocker);
    if (vis >= m_nlc_expose_vis_min || !m_nlc_expose_eye || actor->active_cam() != eacFirstEye || !strstr(bone.name.c_str(), "head"))
        return vis;
    // he looks over an edge that still hides the skull's bone point: whoever sees it can be seen by it
    const Fvector eye = actor->cam_Active()->vPosition;
    const float eye_vis = nlc_ray_vis(from, eye, actor, nullptr);
    if (eye_vis <= vis)
        return vis;
    pos = eye;
    return eye_vis;
}

LPCSTR CBurer::nlc_enemy_aim_point(const CEntityAlive* enemy, Fvector& aim)
{
    if (m_nlc_aim_memory_ms && enemy == Actor() && m_nlc_expose_aim_time && Device.dwTimeGlobal < m_nlc_expose_aim_time + m_nlc_aim_memory_ms &&
        enemy->Position().distance_to(m_nlc_expose_aim_actor) < 1.5f)
    {
        aim = m_nlc_expose_aim;
        return m_nlc_expose_aim_name.c_str();
    }
    enemy->Center(aim);
    return "centre";
}

//////////////////////////////////////////////////////////////////////////
// Graze: the wave passes a target that nothing at its cast point could see

bool CBurer::nlc_gravi_target_exposed()
{
    const CEntityAlive* target = m_gravi_object.enemy;
    const Fvector& from = m_gravi_object.from_pos;
    if (CActor* actor = Actor(); actor && target == actor && !m_nlc_expose_bones.empty())
    {
        bool any = false;
        for (NlcExposeBone& b : m_nlc_expose_bones)
        {
            Fvector pos;
            const float vis = nlc_expose_bone_vis(from, actor, b, pos, nullptr);
            any = any || vis >= 0.f;
            if (vis >= m_nlc_expose_vis_min)
                return true;
        }
        if (any)
            return false;
    }
    Fvector p;
    target->Center(p);
    if (nlc_ray_vis(from, p, target, nullptr) >= m_nlc_expose_vis_min)
        return true;
    if (nlc_ray_vis(from, get_head_position(const_cast<CEntityAlive*>(target)), target, nullptr) >= m_nlc_expose_vis_min)
        return true;
    p = target->Position();
    p.y += 0.3f;
    return nlc_ray_vis(from, p, target, nullptr) >= m_nlc_expose_vis_min;
}

void CBurer::nlc_gravi_graze_hit()
{
    m_nlc_gravi_grazed = true;
    nlc_log("gravi graze %s: hidden from the cast point, travelled=%.1f", m_gravi_object.enemy->cName().c_str(), m_gravi_object.from_pos.distance_to(m_gravi_object.cur_pos));
    if (m_gravi_object.enemy != Actor())
        return;
    nlc_drain(m_nlc_gravi_graze_stamina, "gravi graze", false);
    if (m_nlc_gravi_graze_shake > 0.f && m_nlc_near_miss.radius <= 0.f) // else the near miss shakes him
        nlc_start_wrench(::Random.randF(-0.4f, 0.4f) * m_nlc_gravi_graze_shake, ::Random.randF(-0.4f, 0.4f) * m_nlc_gravi_graze_shake, 260, m_nlc_gravi_graze_shake * 0.6f, "graze");
}

// the wave flew this piece without a hit
void CBurer::nlc_near_miss_step(const Fvector& from, const Fvector& to)
{
    if (m_nlc_near.done || m_nlc_near_miss.radius <= 0.f || !Actor() || m_gravi_object.enemy != Actor())
        return;
    Fvector parts[3];
    m_gravi_object.enemy->Center(parts[0]);
    parts[1] = get_head_position(Actor());
    parts[2] = m_gravi_object.enemy->Position();
    parts[2].y += 0.3f;
    const Fvector seg = Fvector().sub(to, from);
    const float len2 = seg.square_magnitude();
    float best = flt_max;
    Fvector at = to;
    for (const Fvector& part : parts)
    {
        const float t = len2 > EPS_S ? std::clamp(Fvector().sub(part, from).dotproduct(seg) / len2, 0.f, 1.f) : 0.f;
        const Fvector p = Fvector().mad(from, seg, t);
        if (const float d = p.distance_to(part); d < best)
        {
            best = d;
            at = p;
        }
    }
    m_nlc_near.last = to;
    if (best < m_nlc_near.best)
    {
        m_nlc_near.best = best;
        m_nlc_near.at = at;
    }
    else if (best > m_nlc_near.best + 0.2f)
        nlc_near_miss_end(false); // it is past him
}

void CBurer::nlc_near_miss_end(bool wall)
{
    if (m_nlc_near.done || m_nlc_near_miss.radius <= 0.f || !Actor() || m_gravi_object.enemy != Actor())
        return;
    m_nlc_near.done = true;
    float k = m_nlc_near_miss.strength(m_nlc_near.best);
    const bool passed = !wall || m_nlc_near.at.distance_to(m_nlc_near.last) > 0.3f; // it may burst right behind him
    bool clear = m_nlc_gravi_grazed; // the graze had a clear line
    if (k > 0.f)
    {
        Fvector center, feet = m_gravi_object.enemy->Position();
        m_gravi_object.enemy->Center(center);
        feet.y += 0.3f;
        for (const Fvector& part : {center, get_head_position(Actor()), feet})
            clear = clear || nlc_ray_vis(m_nlc_near.at, part, m_gravi_object.enemy, nullptr) >= m_nlc_expose_vis_min;
        if (!clear)
            k *= passed ? 0.f : m_nlc_near_miss.wall_k;
    }
    nlc_log("near miss: %.1f m, strength %.2f (%s%s%s)", m_nlc_near.best, k, passed ? "passed" : "burst on a wall", clear ? ", clear" : "", m_nlc_gravi_grazed ? ", graze" : "");
    if (k > 0.03f)
        nlc_burer_fx::near_miss(m_nlc_near_miss, k, m_nlc_near.at, passed);
}

//////////////////////////////////////////////////////////////////////////
// Stamina: every drain on the actor goes through here; in god mode nothing is taken and the log shows what would have been

float CBurer::nlc_sim_stamina()
{
    const u32 now = Device.dwTimeGlobal;
    CActor* actor = Actor();
    if (!s_nlc_sim_time || now < s_nlc_sim_time)
        s_nlc_sim_power = 1.f; // first use, or another level / save
    else if (actor)
        s_nlc_sim_power += actor->conditions().nlc_power_v() * float(now - s_nlc_sim_time) * 0.001f * Level().GetGameTimeFactor();
    clamp(s_nlc_sim_power, 0.f, 1.f);
    s_nlc_sim_time = _max(now, u32(1));
    return s_nlc_sim_power;
}

// A drain stops at its floor (nlc_drain_floor_hit / _view): his drains together kept the bar at zero, where the actor can
// neither run nor walk (docs/BURER_REDESIGN.md 8.35). A bar already lower is left alone, not raised
float CBurer::nlc_drain(float amount, LPCSTR why, bool continuous)
{
    CActor* actor = Actor();
    if (!actor || !actor->g_Alive() || amount <= 0.f)
        return 0.f;
    const bool god = GodMode();
    const float before = god ? nlc_sim_stamina() : actor->conditions().GetPower();
    const float floor = continuous ? m_nlc_drain_floor_view : m_nlc_drain_floor_hit;
    const float wanted = amount;
    amount = _min(wanted, _max(before - floor, 0.f));
    if (!god)
    {
        if (amount > 0.f)
            actor->conditions().PowerHit(amount, false);
        if (!continuous && amount < wanted)
            nlc_log("%s took %.2f of %.2f stamina: %.2f -> %.2f, floor %.2f", why, amount, wanted, before, before - amount, floor);
        return amount;
    }
    s_nlc_sim_power = before - amount;
    if (!m_nlc_debug)
        return amount;
    if (!continuous)
    {
        nlc_log("god mode: %s would take %.2f stamina%s, simulated bar %.2f -> %.2f", why, amount, amount < wanted ? " (cut by the floor)" : "", before, s_nlc_sim_power);
        return amount;
    }
    if (amount <= 0.f)
        return 0.f;
    const u32 now = Device.dwTimeGlobal;
    auto it = std::find_if(m_nlc_drain_log.begin(), m_nlc_drain_log.end(), [why](const NlcDrainLog& d) { return !xr_strcmp(d.why, why); });
    if (it == m_nlc_drain_log.end())
    {
        m_nlc_drain_log.push_back({why, 0.f, now});
        it = m_nlc_drain_log.end() - 1;
    }
    it->sum += amount;
    if (now >= it->since + 1000)
    {
        nlc_log("god mode: %s would have taken %.2f stamina, simulated bar %.2f", why, it->sum, s_nlc_sim_power);
        it->sum = 0.f;
        it->since = now;
    }
    return amount;
}

// The weight rule. With a floor under his hits a light pistol (its own limit about 0.11) could never be torn away: every
// gun goes from a bar close to the floor; the limits of the heavier ones stay their own
float CBurer::nlc_drop_limit(float stamina_hit) const
{
    const float limit = stamina_hit * m_weapon_drop_stamina_k;
    // guns only: the knife and the binoculars keep their own tiny limit
    const CInventoryItem* item = Actor() ? Actor()->inventory().ActiveItem() : nullptr;
    if (m_nlc_drain_floor_hit <= 0.f || !item || smart_cast<const CWeaponKnife*>(item) || smart_cast<const CWeaponBinoculars*>(item))
        return limit;
    return _max(limit, m_nlc_drain_floor_hit + 0.1f);
}

//////////////////////////////////////////////////////////////////////////
// Diagnostics while it cannot see the enemy

void CBurer::nlc_ray_report(const Fvector& from, const Fvector& to, const CObject* target, string128& out) const
{
    Fvector dir = Fvector().sub(to, from);
    const float range = dir.magnitude();
    if (range < 0.1f)
    {
        xr_strcpy(out, "clear");
        return;
    }
    dir.div(range);
    collide::rq_results storage;
    collide::ray_defs RD(from, dir, range - 0.05f, CDB::OPT_CULL, collide::rq_target(collide::rqtStatic | collide::rqtObject | collide::rqtObstacle));
    SNlc7Report r{const_cast<CBurer*>(this), target, 1.f, -1.f, nullptr, nullptr};
    Level().ObjectSpace.RayQuery(storage, RD, nlc7_report_cb, &r, nullptr, const_cast<CBurer*>(this));
    if (r.object)
        xr_sprintf(out, "object %s at %.1f m", r.object->cNameSect().c_str(), r.range);
    else if (r.material)
        xr_sprintf(out, "%s at %.1f m, see-through %.2f", r.material, r.range, r.vis);
    else
        xr_strcpy(out, "clear");
}

void CBurer::nlc_unseen_hit(const SHit* hit)
{
    const u32 now = Device.dwTimeGlobal;
    CActor* actor = Actor();
    if (!g_Alive()) // Hit also comes for the corpse
        return;
    if (!m_nlc_debug || now < m_nlc_unseen_hit_next || hit->hit_type != ALife::eHitTypeFireWound || !actor || hit->who != actor || nlc_sees_enemy())
        return;
    m_nlc_unseen_hit_next = now + 1000;
    const Fvector eye = actor->cam_Active()->vPosition;
    const Fvector head = get_head_position(this);
    Fvector centre;
    Center(centre);
    string128 eye_line, shot_line;
    nlc_ray_report(head, eye, actor, eye_line);
    nlc_ray_report(eye, centre, actor, shot_line);
    const Fvector to = Fvector().sub(actor->Position(), Position());
    nlc_log("hit while unseen: from %.1f m, facing %.0f deg off him, enemy=%d, probe %s (blocked: static %u, object %u, foliage %u), its head to his eye: %s, his eye to its body: %s",
        to.magnitude(), rad2deg(angle_between_vectors(to, Direction())), EnemyMan.get_enemy() == actor ? 1 : 0, m_nlc_probe_note, m_nlc_probe_static, m_nlc_probe_object,
        m_nlc_probe_foliage, eye_line, shot_line);
}

void CBurer::nlc_unseen_status()
{
    if (!m_nlc_debug)
        return;
    const u32 now = Device.dwTimeGlobal;

    // a pause stops the game clock (t=) but not the real one: mark it, or a gap in the log reads as a passive burer
    static u32 s_frame = 0, s_real = 0, s_game = 0;
    if (s_frame != Device.dwFrame)
    {
        const u32 real = Device.dwTimeContinual;
        if (s_frame && now >= s_game && real > s_real && real - s_real > (now - s_game) + 1500)
            Msg("~ [burer] t=%u ---- the game stood still for %.1f s (pause, menu or load) ----", now, float((real - s_real) - (now - s_game)) * 0.001f);
        s_frame = Device.dwFrame;
        s_real = real;
        s_game = now;
    }

    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || nlc_sees_enemy())
    {
        m_nlc_unseen_since = 0;
        return;
    }
    if (!m_nlc_unseen_since)
    {
        m_nlc_unseen_since = now;
        m_nlc_unseen_log_next = now + 2000;
        return;
    }
    if (now < m_nlc_unseen_log_next)
        return;
    m_nlc_unseen_log_next = now + 2000;
    const Fvector to = Fvector().sub(enemy->Position(), Position());
    const auto left = [now](u32 t) { return t > now ? float(t - now) * 0.001f : 0.f; };
    nlc_log("unseen for %.1f s: state %s, move %s%s, %.1f m away, facing %.0f deg off, probe %s (blocked: static %u, object %u, foliage %u), blast in %.1f s, shield in %.1f s%s, hp %.2f",
        float(now - m_nlc_unseen_since) * 0.001f, m_nlc_state_name, m_nlc_move_active ? m_nlc_move_kind : "none", m_nlc_move_active && m_nlc_move_run ? " (run)" : "", to.magnitude(),
        rad2deg(angle_between_vectors(to, Direction())), m_nlc_probe_note, m_nlc_probe_static, m_nlc_probe_object, m_nlc_probe_foliage, left(m_nlc_gravi_next),
        left(m_nlc_shield_next), m_shield_active ? " (up)" : "", conditions().GetHealth());
}

//////////////////////////////////////////////////////////////////////////
// Held and returned bullets

// where the volley goes: the part it sees, else the last spot it saw him at, else whoever fired the bullet
bool CBurer::nlc_catch_target(u16 shooter_id, Fvector& aim, const CEntityAlive*& lead, LPCSTR& how)
{
    lead = nullptr;
    const u32 now = Device.dwTimeGlobal;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    const bool is_actor = enemy && enemy == Actor();
    if (enemy && enemy->g_Alive() && (EnemyMan.see_enemy_now() || (m_nlc_catch_new_sight && nlc_sees_enemy())))
    {
        lead = enemy;
        if (m_nlc_catch_new_sight && is_actor && nlc_expose_fresh() && m_nlc_expose_aim_time && now < m_nlc_expose_aim_time + m_nlc_expose_hold_ms)
        {
            aim = m_nlc_expose_aim;
            how = m_nlc_expose_aim_name.c_str();
        }
        else
        {
            enemy->Center(aim);
            how = "centre";
        }
        return true;
    }
    if (m_nlc_catch_memory_ms && is_actor && enemy->g_Alive() && m_nlc_expose_aim_time && now < m_nlc_expose_aim_time + m_nlc_catch_memory_ms)
    {
        aim = m_nlc_expose_aim;
        how = "the last spot it saw";
        return true;
    }
    const CEntityAlive* shooter = smart_cast<const CEntityAlive*>(Level().Objects.net_Find(shooter_id));
    if (shooter && shooter != this && shooter->g_Alive() && memory().visual().visible_now(shooter))
    {
        lead = shooter;
        shooter->Center(aim);
        how = "the shooter";
        return true;
    }
    return false;
}

void CBurer::nlc_streaks_update()
{
    if (!m_nlc_catch_streaks)
        return;
    if (m_nlc_caught.empty())
    {
        if (m_nlc_streaks_shown)
            CBulletManager::nlc_streaks_remove(ID());
        m_nlc_streaks_shown = false;
        return;
    }
    // the tell: over the delay before the volley they swing round to the target and heat from dull orange to white
    float heat = 0.f;
    Fvector aim{};
    bool aimed = false;
    if (m_nlc_catch_returning)
    {
        heat = 1.f;
        if (!m_nlc_catch_returned && m_nlc_catch_delay_ms)
            heat = 1.f - std::clamp(float(m_nlc_catch_next_shot > Device.dwTimeGlobal ? m_nlc_catch_next_shot - Device.dwTimeGlobal : 0) / float(m_nlc_catch_delay_ms), 0.f, 1.f);
        const CEntityAlive* lead;
        LPCSTR how;
        aimed = nlc_catch_target(m_nlc_caught.back().shooter, aim, lead, how);
    }
    const float turn = nlc7_smooth(0.f, 0.75f, heat);
    const float t = float(Device.dwTimeGlobal % 100000) * 0.001f;
    m_nlc_streak_buf.clear();
    u32 index = 0;
    for (const NlcCaught& c : m_nlc_caught)
    {
        const float phase = float(index++) * 1.7f;
        CBulletManager::SNlcStreak s;
        s.pos.add(Position(), c.offset);
        s.dir = c.dir;
        // still spinning down in the field: a slow sway until it is aimed
        s.dir.x += _sin(t * 1.3f + phase) * 0.10f * (1.f - turn);
        s.dir.y += _sin(t * 1.7f + phase * 2.f) * 0.10f * (1.f - turn);
        if (aimed)
        {
            Fvector to = Fvector().sub(aim, s.pos);
            to.normalize_safe();
            if (to.dotproduct(s.dir) < -0.95f) // straight back: swing sideways, not through zero
                s.dir.add(Device.vCameraRight);
            s.dir.lerp(s.dir, to, turn);
        }
        s.dir.normalize_safe();
        s.pos.y += _sin(t * 2.1f + phase) * 0.012f * (1.f - turn);
        const float flicker = 0.92f + 0.08f * _sin(t * 9.f + phase * 3.f);
        s.length = 0.22f + 0.16f * heat;
        s.width = 0.055f + 0.02f * heat;
        s.halo = 0.13f + 0.08f * heat;
        s.color = color_argb_f(1.f, (0.60f + 0.40f * heat) * flicker, (0.21f + 0.29f * heat) * flicker, (0.05f + 0.13f * heat) * flicker);
        s.core = color_argb_f(1.f, 0.45f + 0.55f * heat, 0.24f + 0.70f * heat, 0.10f + 0.74f * heat);
        m_nlc_streak_buf.push_back(s);
    }
    CBulletManager::nlc_streaks_set(ID(), m_nlc_streak_buf);
    m_nlc_streaks_shown = true;
}

//////////////////////////////////////////////////////////////////////////
// Shield effect: one sprite with its own shader (particles_nlc_shield.s) follows the burer. The particle's colour carries
// its state: r brightness, g radius / 2 m, b event (0 none, up to 0.5 the pulse of a blocked hit, 0.5..1 the break), a strain

// Pass 15: the light of a hit starts where the shot entered the field and runs over it (nlc_hit_light.h), one sprite per hit
void CBurer::nlc_shield_fx_hit(const Fvector& point, const Fvector& dir)
{
    NlcShieldFx& f = m_nlc_sfx;
    const u32 now = Device.dwTimeGlobal;
    if (!m_nlc_fx.on || !m_nlc_fx.hit_light.size() || !f.particle.size() || f.state != NlcShieldFx::eUp || now < f.hit_next)
        return;
    NlcShieldFx::SHit* slot = nullptr;
    for (NlcShieldFx::SHit& h : f.hits)
        if (!h.ps)
        {
            slot = &h;
            break;
        }
    if (!slot)
        return;
    f.hit_next = now + nlc_burer_fx::hit_light_ms / u32(std::size(f.hits)); // a free place again by then
    Fvector centre = Position(), d = dir;
    centre.y += f.height;
    d.normalize_safe();
    const Fvector oc = Fvector().sub(point, centre);
    const float b = oc.dotproduct(d), disc = b * b - oc.square_magnitude() + f.radius * f.radius;
    slot->dir.mad(oc, d, disc > 0.f ? -(b + _sqrt(disc)) : -b); // back along the shot to the field
    if (slot->dir.magnitude() < 0.01f)
        slot->dir.mul(d, -1.f);
    slot->dir.normalize_safe();
    slot->start = now;
    slot->ps = nlc_burer_fx::create(m_nlc_fx.hit_light.c_str(), centre);
}

void CBurer::nlc_shield_fx_hits(const Fvector& centre, float amp, float bright)
{
    NlcShieldFx& f = m_nlc_sfx;
    const u32 now = Device.dwTimeGlobal;
    // many hits add up smoothly and level off: the sprites are additive, automatic fire would make a white ball
    float sum = 0.f;
    for (NlcShieldFx::SHit& h : f.hits)
    {
        if (!h.ps)
            continue;
        if (now >= h.start + nlc_burer_fx::hit_light_ms)
        {
            nlc_burer_fx::destroy(h.ps);
            continue;
        }
        const float t = float(now - h.start) * 0.001f;
        sum += _min(t / 0.1f, 1.f) * expf(-t / 0.42f);
    }
    const float k = sum > 0.01f ? _min((1.f - expf(-0.9f * sum)) / (0.594f * sum), 1.f) : 1.f; // 0.594: a single hit keeps all of it
    for (NlcShieldFx::SHit& h : f.hits)
    {
        if (!h.ps)
            continue;
        const float q = float(now - h.start) / float(nlc_burer_fx::hit_light_ms);
        nlc_burer_fx::hit_light(h.ps, centre, h.dir, q, f.strain, m_nlc_fx.hit_light_k * bright * amp * k * _min((1.f - q) * 3.6f, 1.f));
    }
}

void CBurer::nlc_shield_fx_blocked(const Fvector& point, const Fvector& dir)
{
    NlcShieldFx& f = m_nlc_sfx;
    const u32 now = Device.dwTimeGlobal;
    nlc_shield_fx_hit(point, dir);
    // automatic fire: a running pulse gets most of the way out before the next one starts
    if (m_nlc_fx.on && m_nlc_fx.ripple.size())
    {
        // pass 13: rings in the air where the shot met the field, at most three at a time
        if (now >= f.ripple_next)
        {
            f.ripple_next = now + 180;
            Fvector at;
            at.mad(point, dir, -0.8f); // the hit is on the body, the field is in front of it
            nlc_fx_ripple(this, at, 0.7f);
        }
    }
    else if (now >= f.pulse_start + 260)
        f.pulse_start = now;
    if (f.tick._handle() && now >= f.tick_next)
    {
        f.tick_next = now + 70;
        float volume = f.tick_volume;
        float pitch = ::Random.randF(0.92f, 1.08f) * (1.f + 0.25f * f.strain);
        Fvector at = point;
        ::Sound->play_no_feedback(f.tick, nullptr, 0, 0.f, &at, &volume, &pitch);
    }
}

void CBurer::nlc_shield_fx_kill()
{
    NlcShieldFx& f = m_nlc_sfx;
    if (f.ps)
    {
        f.ps->Stop(FALSE);
        CParticlesObject::Destroy(f.ps);
    }
    for (NlcShieldFx::SHit& h : f.hits)
        nlc_burer_fx::destroy(h.ps);
    f.hit_next = 0;
    if (f.dust_ps)
        CParticlesObject::SoftRelease(f.dust_ps, 2500);
    if (f.light)
    {
        f.light->set_active(false);
        f.light.destroy();
    }
    if (f.hum._feedback())
        f.hum.stop();
    f.state = NlcShieldFx::eNone;
    f.raise = f.amp = f.strain = 0.f;
    f.pulse_start = f.ripple_next = 0;
}

void CBurer::nlc_shield_fx_update()
{
    NlcShieldFx& f = m_nlc_sfx;
    const u32 now = Device.dwTimeGlobal;
    // a far burer updates only at the scheduler's rate: take the time since the last call, not one frame
    const float dt = f.state == NlcShieldFx::eNone ? _min(Device.fTimeDelta, 0.1f) : _min(float(now - f.updated) * 0.001f, 0.1f);
    f.updated = now;
    const bool up = m_shield_active && g_Alive();
    if (!up && f.state == NlcShieldFx::eNone)
    {
        f.broken = false;
        return;
    }

    Fvector centre = Position();
    centre.y += f.height;

    if (up && f.state != NlcShieldFx::eUp)
    {
        if (f.state == NlcShieldFx::eBreak)
            nlc_shield_fx_kill();
        f.state = NlcShieldFx::eUp;
        f.start = now;
        nlc_snd_at(m_nlc_snd.shield_up, centre, 0.05f); // pass 9
        f.broken = false;
    }
    else if (!up && f.state == NlcShieldFx::eUp)
    {
        f.state = f.broken ? NlcShieldFx::eBreak : NlcShieldFx::eDrop;
        f.start = now;
        if (f.broken && f.crack._handle())
            ::Sound->play_at_pos(f.crack, nullptr, centre);
        f.broken = false;
        if (f.dust_ps)
            CParticlesObject::SoftRelease(f.dust_ps, 2500);
    }

    const float age = float(now - f.start) * 0.001f;
    float radius = f.radius, event = 0.f, light_k = 1.f;
    switch (f.state)
    {
    case NlcShieldFx::eUp: {
        f.raise = _min(f.raise + dt / 0.35f, 1.f);
        f.amp = _min(f.amp + dt / 0.25f, 1.f);
        const float q = 1.f - f.raise;
        radius *= 0.55f + 0.45f * (1.f - q * q * q) + 0.05f * _sin(f.raise * PI);
        const float capacity = m_nlc_shield_strain_hp * conditions().GetMaxHealth();
        const float ratio = capacity > EPS ? std::clamp(m_nlc_shield_strain / capacity, 0.f, 1.f) : 0.f;
        f.strain += (ratio - f.strain) * (1.f - expf(-dt / 0.09f));
        break;
    }
    case NlcShieldFx::eDrop: {
        f.amp = _max(f.amp - dt / 0.4f, 0.f);
        radius *= 1.f + 0.07f * (1.f - f.amp);
        if (f.amp <= 0.f)
        {
            nlc_shield_fx_kill();
            return;
        }
        break;
    }
    case NlcShieldFx::eBreak: {
        // 0.2 s pulled in, then 0.6 s let go: the shader draws the released ring from the same progress
        const float q = age / 0.8f;
        if (q >= 1.f)
        {
            nlc_shield_fx_kill();
            return;
        }
        f.strain = 1.f;
        const float in = _min(age / 0.2f, 1.f);
        const float out = _max((age - 0.2f) / 0.6f, 0.f);
        radius *= age < 0.2f ? 1.f - 0.2f * in * in : 0.8f + 0.45f * powf(out, 0.6f);
        event = 0.5f + 0.5f * q;
        light_k = age < 0.2f ? 1.f + in : 2.5f * (1.f - out) * (1.f - out);
        break;
    }
    }
    if (f.state != NlcShieldFx::eBreak && f.pulse_start)
    {
        const float p = float(now - f.pulse_start) / 420.f;
        if (p < 1.f)
            event = 0.02f + 0.46f * p;
        else
            f.pulse_start = 0;
    }

    if (f.particle.size())
    {
        if (!f.ps)
        {
            f.ps = CParticlesObject::Create(f.particle.c_str(), FALSE);
            Fmatrix m;
            m.translate(centre);
            f.ps->SetXFORM(m);
            f.ps->Play(false);
        }
        // additive light looks far stronger in the dark: the sky's light picks between the two brightness keys
        const float day = nlc_burer_fx::daylight();
        const float bright = f.bright_night + (f.bright_day - f.bright_night) * day;
        Fmatrix m;
        m.translate(centre);
        f.ps->SetXFORM(m);
        f.ps->nlc_set_color(std::clamp(f.amp * bright, 0.f, 1.f), std::clamp(radius * 0.5f, 0.f, 1.f), event, std::clamp(f.strain, 0.f, 1.f));
        nlc_shield_fx_hits(centre, f.state == NlcShieldFx::eBreak ? _max(1.f - age / 0.25f, 0.f) : f.amp * f.raise * f.raise, bright);
    }

    if (f.dust.size() && f.state == NlcShieldFx::eUp)
    {
        Fmatrix m;
        m.translate(Position());
        if (!f.dust_ps)
        {
            f.dust_ps = CParticlesObject::Create(f.dust.c_str(), FALSE);
            f.dust_ps->UpdateParent(m, Fvector().set(0.f, 0.f, 0.f));
            f.dust_ps->Play(false);
        }
        else
            f.dust_ps->UpdateParent(m, Fvector().set(0.f, 0.f, 0.f));
    }

    if (f.light_range > 0.f)
    {
        if (!f.light)
        {
            f.light = ::Render->light_create();
            f.light->set_type(IRender_Light::POINT);
            f.light->set_shadow(false);
            f.light->set_moveable(true);
        }
        Fvector c;
        c.lerp(f.light_cold, f.light_hot, f.strain);
        c.mul(f.amp * light_k * (0.93f + 0.07f * _sin(float(now % 100000) * 0.0021f)));
        f.light->set_position(centre);
        f.light->set_range(f.light_range);
        f.light->set_color(c.x, c.y, c.z);
        f.light->set_active(true);
    }

    if (f.hum._handle())
    {
        if (!f.hum._feedback() && f.state == NlcShieldFx::eUp)
            f.hum.play_at_pos(nullptr, centre, sm_Looped);
        if (f.hum._feedback())
        {
            f.hum.set_position(centre);
            f.hum.set_frequency(1.f + (f.hum_pitch - 1.f) * f.strain);
            f.hum.set_volume(f.hum_volume * (f.state == NlcShieldFx::eBreak ? _max(1.f - age / 0.25f, 0.f) : f.amp));
        }
    }
}

// the far or switched-off burer gets no UpdateCL: nothing of the effect may stay behind (shedule_Update)
void CBurer::nlc_shield_fx_watch()
{
    if (m_nlc_sfx.state != NlcShieldFx::eNone && Device.dwTimeGlobal > m_nlc_sfx.updated + 700)
        nlc_shield_fx_kill();
}
