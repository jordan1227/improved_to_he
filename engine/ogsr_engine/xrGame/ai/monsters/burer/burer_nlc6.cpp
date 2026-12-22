// NLC burer pass 6 (docs/BURER_REDESIGN.md 8): exposure probe, squeeze, exposure strike, blast commitment, cover / peek
// loop, floor pull. Pass 1 lives in burer.cpp, passes 2-4 in burer_nlc.cpp, pass 5 in burer_nlc5.cpp.
#include "stdafx.h"
#include "burer.h"
#include "script_engine.h"
#include "../../../ai_space.h"
#include "../../../level.h"
#include "../../../actor.h"
#include "../../../ActorCondition.h"
#include "../../../Actor_Flags.h"
#include "../../../inventory_item.h"
#include "../../../CustomZone.h"
#include "../../../ParticlesObject.h"
#include "../../../PhysicsShell.h"
#include "../../../PHWorld.h"
#include "../../../PHMovementControl.h"
#include "../../../characterphysicssupport.h"
#include "../../../memory_manager.h"
#include "../../../visual_memory_manager.h"
#include "../../../ai_object_location.h"
#include "../../../movement_manager.h"
#include "../../../restricted_object.h"
#include "../../../nlc_stealth.h"
#include "../../../sound_player.h"
#include "../../../../xr_3da/gamemtllib.h"
#include "../../../../Include/xrRender/Kinematics.h"
#include "xrmessages.h"
#include "level_graph.h"
#include "cover_point.h"
#include "../monster_cover_manager.h"
#include "../ai_monster_utils.h"
#include "../control_animation_base.h"
#include "../control_direction_base.h"

u32 CBurer::s_nlc_floor_pull_global_next = 0;

namespace
{
void nlc6_read_list(LPCSTR section, LPCSTR key, LPCSTR fallback, xr_vector<shared_str>& out)
{
    out.clear();
    LPCSTR value = pSettings->line_exist(section, key) ? pSettings->r_string(section, key) : fallback;
    if (!value)
        return;
    const int count = _GetItemCount(value);
    string256 item;
    for (int i = 0; i < count; ++i)
    {
        LPCSTR name = _Trim(_GetItem(value, i, item));
        if (name && name[0])
            out.push_back(name);
    }
}

bool nlc6_in(const xr_vector<shared_str>& list, const shared_str& name) { return std::find(list.begin(), list.end(), name) != list.end(); }

float nlc6_gravity() { return ph_world ? ph_world->Gravity() : 2.f * 9.81f; }

// horizontal rotation of a direction by a (radians)
Fvector nlc6_rot(const Fvector& d, float a)
{
    const float c = _cos(a), s = _sin(a);
    return Fvector().set(d.x * c - d.z * s, 0.f, d.x * s + d.z * c);
}

// distance from p to the segment ab, and the closest point
float nlc6_seg_dist(const Fvector& a, const Fvector& b, const Fvector& p, Fvector& closest)
{
    Fvector ab = Fvector().sub(b, a);
    const float len2 = ab.square_magnitude();
    float t = len2 > EPS_S ? Fvector().sub(p, a).dotproduct(ab) / len2 : 0.f;
    clamp(t, 0.f, 1.f);
    closest.mad(a, ab, t);
    return closest.distance_to(p);
}

float nlc6_seg_dist_xz(const Fvector& a, const Fvector& b, const Fvector& p)
{
    Fvector a2 = a, b2 = b, p2 = p, c;
    a2.y = b2.y = p2.y = 0.f;
    return nlc6_seg_dist(a2, b2, p2, c);
}

bool nlc6_static_hit(const Fvector& from, const Fvector& to, float* range = nullptr)
{
    Fvector dir = Fvector().sub(to, from);
    const float len = dir.magnitude();
    if (len < EPS_L)
        return false;
    dir.div(len);
    collide::rq_result rq;
    if (!Level().ObjectSpace.RayPick(from, dir, len, collide::rqtStatic, rq, nullptr))
        return false;
    if (range)
        *range = rq.range;
    return true;
}

// the probe's ray: static faces by their see-through factor, dynamic objects solid except the target, the burer itself,
// items and whatever the burer holds (its barricade must not blind it)
struct SNlc6Ray
{
    CBurer* self;
    const CObject* target;
    float vis;
    float cutoff;
    LPCSTR blocker;
};

BOOL nlc6_ray_cb(collide::rq_result& result, LPVOID params)
{
    SNlc6Ray* r = static_cast<SNlc6Ray*>(params);
    if (!result.O)
    {
        const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + result.element;
        const float f = GMLib.GetMaterialByIdx(T->material)->fVisTransparencyFactor;
        r->vis *= f;
        r->blocker = f < 0.05f ? "static" : (r->blocker ? r->blocker : "foliage");
        return r->vis > r->cutoff;
    }
    if (result.O == r->target || result.O == r->self || smart_cast<CInventoryItem*>(result.O))
        return TRUE;
    if (CPhysicsShellHolder* holder = smart_cast<CPhysicsShellHolder*>(result.O); holder && (r->self->nlc_own_held(holder) || r->self->nlc_swing_let_go(holder)))
        return TRUE;
    r->vis = 0.f;
    r->blocker = "object";
    return FALSE;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// config and lifecycle

void CBurer::nlc_load_pass6(LPCSTR section)
{
    // exposure probe
    m_nlc_expose_on = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_expose", false);
    m_nlc_expose_ms = _max(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_expose_ms", 150), u32(50));
    m_nlc_expose_range = READ_IF_EXISTS(pSettings, r_float, section, "nlc_expose_range", 35.f);
    m_nlc_expose_min = READ_IF_EXISTS(pSettings, r_float, section, "nlc_expose_min", 0.05f);
    m_nlc_expose_hold_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_expose_hold_ms", 400);
    m_nlc_expose_vis_min = READ_IF_EXISTS(pSettings, r_float, section, "nlc_expose_vis_min", 0.3f);
    xr_vector<shared_str> names, vital, strike;
    nlc6_read_list(section, "nlc_expose_bones", "bip01_spine1,bip01_spine2,bip01_pelvis,bip01_head,bip01_neck,bip01_l_upperarm,bip01_r_upperarm,bip01_l_thigh,bip01_r_thigh,bip01_l_calf,bip01_r_calf", names);
    nlc6_read_list(section, "nlc_expose_vital", "bip01_head,bip01_neck,bip01_spine1,bip01_spine2", vital);
    nlc6_read_list(section, "nlc_strike_bones", "bip01_head,bip01_neck,bip01_spine2,bip01_spine1", strike);
    LPCSTR weights = READ_IF_EXISTS(pSettings, r_string, section, "nlc_expose_weights", "0.15,0.15,0.10,0.25,0.07,0.05,0.05,0.05,0.05,0.04,0.04");
    m_nlc_expose_bones.clear();
    float total = 0.f;
    for (u32 i = 0; i < names.size(); ++i)
    {
        NlcExposeBone b;
        b.name = names[i];
        string64 item;
        b.weight = i < u32(_GetItemCount(weights)) ? (float)atof(_GetItem(weights, int(i), item)) : 0.05f;
        b.vital = nlc6_in(vital, b.name);
        b.strike_rank = 255;
        for (u32 k = 0; k < strike.size(); ++k)
            if (strike[k] == b.name)
                b.strike_rank = u8(k);
        total += b.weight;
        m_nlc_expose_bones.push_back(b);
    }
    if (total > EPS_L)
        for (NlcExposeBone& b : m_nlc_expose_bones)
            b.weight /= total;
    if (m_nlc_expose_bones.size() > 32)
        m_nlc_expose_bones.resize(32);

    // squeeze
    m_nlc_squeeze_drain = READ_IF_EXISTS(pSettings, r_float, section, "nlc_squeeze_drain", 0.f);
    m_nlc_squeeze_delay_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_squeeze_delay_ms", 600);
    m_nlc_squeeze_range = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_squeeze_range", 25.f), 1.f);

    // exposure strike
    m_nlc_strike = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_strike", false);
    m_nlc_strike_hit = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_hit", 0.07f);
    m_nlc_strike_head_k = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_head_k", 1.5f);
    m_nlc_strike_stamina = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_stamina", 0.25f);
    m_nlc_strike_expose_min = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_expose_min", 0.2f);
    m_nlc_strike_expose_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_strike_expose_ms", 800);
    m_nlc_strike_cooldown = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_strike_cooldown", 4000);
    m_nlc_strike_cast_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_strike_cast_ms", 350);
    m_nlc_strike_min_dist = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_min_dist", 4.f);
    m_nlc_strike_max_dist = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_max_dist", 25.f);
    m_nlc_strike_kick = READ_IF_EXISTS(pSettings, r_float, section, "nlc_strike_kick", 8.f);
    m_nlc_strike_particle = READ_IF_EXISTS(pSettings, r_string, section, "nlc_strike_particle", "");

    // blast
    m_nlc_gravi_commit = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_gravi_commit", false);
    m_nlc_gravi_wall_stop = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_gravi_wall_stop", false);
    m_nlc_gravi_cast_height = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_cast_height", 1.25f);
    m_nlc_gravi_hit_radius = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_hit_radius", 1.4f), 0.3f);
    m_nlc_gravi_overshoot = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_overshoot", 3.f), 0.f);
    m_nlc_gravi_lead = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_lead", 0.f);
    clamp(m_nlc_gravi_lead, 0.f, 1.f);
    m_nlc_gravi_stamina = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_stamina", 0.f);
    m_nlc_gravi_cam_inert = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_cam_inert", 0.f);
    m_nlc_gravi_cam_hold = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_gravi_cam_hold_ms", 400);
    m_nlc_gravi_cam_recover = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_gravi_cam_recover_ms", 2500);
    m_nlc_repulse_cam_hold = float(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_repulse_cam_hold_ms", 0));
    m_nlc_repulse_cam_recover = float(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_repulse_cam_recover_ms", 0));
    m_nlc_gravi_miss_relocate = _max(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_gravi_miss_relocate", 2), u32(1));

    // cover / peek loop
    m_nlc_peek_loop = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_peek_loop", false);
    m_nlc_cover_shift_deg = READ_IF_EXISTS(pSettings, r_float, section, "nlc_cover_shift_deg", 25.f);
    m_nlc_peek_cast_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_peek_cast_ms", 1500);
    m_nlc_peek_lead_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_peek_lead_ms", 800);

    // floor pull
    m_nlc_floor_pull = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_floor_pull", false);
    m_nlc_floor_pull_dy_min = READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_dy_min", 2.2f);
    m_nlc_floor_pull_dy_max = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_dy_max", 7.5f), m_nlc_floor_pull_dy_min);
    m_nlc_floor_pull_range = READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_range", 16.f);
    m_nlc_floor_pull_seen_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_floor_pull_seen_ms", 600);
    m_nlc_floor_pull_cooldown = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_floor_pull_cooldown", 16000);
    m_nlc_floor_pull_global_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_floor_pull_global_ms", 10000);
    m_nlc_floor_pull_apex = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_apex", 0.8f), 0.1f);
    m_nlc_floor_pull_apex_below = _max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_apex_below", 0.4f), 0.1f);
    m_nlc_floor_pull_speed_max = READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_speed_max", 12.f);
    m_nlc_floor_pull_below = xr_strcmp(READ_IF_EXISTS(pSettings, r_string, section, "nlc_floor_pull_below", "open"), "off") != 0;
    m_nlc_floor_pull_gravi_grace = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_floor_pull_gravi_grace", 1000);
    m_nlc_floor_pull_break_hit = READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_break_hit", 0.1f);
}

void CBurer::nlc_reinit_pass6()
{
    m_nlc_expose_visual = nullptr;
    for (NlcExposeBone& b : m_nlc_expose_bones)
        b.id = BI_NONE;
    m_nlc_expose_next = 0;
    m_nlc_expose = 0.f;
    m_nlc_expose_vital = false;
    m_nlc_expose_seen = m_nlc_expose_since = m_nlc_expose_vital_since = 0;
    m_nlc_expose_strike_bone = BI_NONE;
    m_nlc_expose_mask = 0;
    m_nlc_expose_logged = -1.f;
    m_nlc_strike_next = 0;
    m_nlc_gravi_misses = 0;
    m_nlc_gravi_next = 0;
    m_nlc_gravi_block_until = 0;
    m_nlc_last_gravi_cast = 0;
    m_nlc_gravi_aim_locked = false;
    m_nlc_gravi_path_ok = false;
    m_nlc_gravi_path_next = 0;
    m_nlc_relocate = false;
    m_nlc_last_cast_valid = false;
    m_nlc_peek_valid = false;
    m_nlc_peek_deadline = 0;
    m_nlc_dry_peeks = 0;
    m_nlc_pull_mode = 0;
    m_nlc_floor_ok = false;
    m_nlc_floor_check_next = 0;
    m_nlc_flight.active = false;
    m_nlc_pass6_enemy = nullptr;
}

void CBurer::nlc_pass6_update()
{
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (enemy != m_nlc_pass6_enemy)
    {
        // a new or lost enemy: no relocate, peek or miss count carried over from the last fight
        m_nlc_pass6_enemy = enemy;
        m_nlc_relocate = false;
        m_nlc_peek_valid = false;
        m_nlc_peek_deadline = 0;
        m_nlc_dry_peeks = 0;
        m_nlc_gravi_misses = 0;
        m_nlc_last_cast_valid = false;
    }
    nlc_expose_update();
    nlc_squeeze_update();
    nlc_footing_update(); // pass 10
    nlc_flight_update();
}

//////////////////////////////////////////////////////////////////////////
// Exposure probe

float CBurer::nlc_ray_vis(const Fvector& from, const Fvector& to, const CObject* target, LPCSTR* blocker) const
{
    Fvector dir = Fvector().sub(to, from);
    float range = dir.magnitude();
    if (range < EPS_L)
        return 1.f;
    dir.div(range);
    range = _max(range - 0.05f, 0.f);
    collide::rq_results storage;
    collide::ray_defs RD(from, dir, range, CDB::OPT_CULL, collide::rq_target(collide::rqtStatic | collide::rqtObject | collide::rqtObstacle));
    SNlc6Ray r{const_cast<CBurer*>(this), target, 1.f, 0.01f, nullptr};
    Level().ObjectSpace.RayQuery(storage, RD, nlc6_ray_cb, &r, nullptr, const_cast<CBurer*>(this));
    if (blocker)
        *blocker = r.blocker;
    return r.vis;
}

namespace
{
struct SNlc6Wall
{
    float range;
};
BOOL nlc6_wall_cb(collide::rq_result& result, LPVOID params)
{
    const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + result.element;
    if (GMLib.GetMaterialByIdx(T->material)->fVisTransparencyFactor >= 0.05f)
        return TRUE; // see-through (foliage, grids): the wave passes, as the probe sees through it
    SNlc6Wall* w = static_cast<SNlc6Wall*>(params);
    w->range = result.range;
    return FALSE;
}
} // namespace

float CBurer::nlc_opaque_wall(const Fvector& from, const Fvector& dir, float len) const
{
    if (len < EPS_L)
        return -1.f;
    collide::rq_results storage;
    collide::ray_defs RD(from, dir, len, CDB::OPT_CULL, collide::rqtStatic);
    SNlc6Wall w{-1.f};
    Level().ObjectSpace.RayQuery(storage, RD, nlc6_wall_cb, &w, nullptr, nullptr);
    return w.range;
}

bool CBurer::nlc_expose_bone_pos(CActor* actor, NlcExposeBone& bone, Fvector& pos)
{
    IKinematics* k = smart_cast<IKinematics*>(actor->Visual());
    if (!k)
        return false;
    if (bone.id == BI_NONE)
    {
        bone.id = k->LL_BoneID(bone.name);
        if (bone.id == BI_NONE)
            return false;
    }
    Fmatrix m;
    m.mul_43(actor->XFORM(), k->LL_GetBoneInstance(bone.id).mTransform);
    pos = m.c;
    return true;
}

bool CBurer::nlc_expose_fresh() const { return m_nlc_expose_seen && Device.dwTimeGlobal < m_nlc_expose_seen + m_nlc_expose_hold_ms; }

bool CBurer::nlc_sees_enemy()
{
    if (!g_Alive()) // a dead monster has left its group: its visual memory has no object list any more
        return false;
    if (EnemyMan.see_enemy_now())
        return true;
    return m_nlc_expose_on && EnemyMan.get_enemy() && EnemyMan.get_enemy() == Actor() && nlc_expose_fresh();
}

bool CBurer::nlc_anti_aim_sees_actor()
{
    CActor* actor = Actor();
    if (!actor)
        return false;
    if (EnemyMan.see_enemy_now(actor))
        return true;
    return m_nlc_expose_on && EnemyMan.get_enemy() == actor && nlc_expose_fresh();
}

void CBurer::nlc_expose_update()
{
    if (!m_nlc_expose_on || m_nlc_expose_bones.empty())
        return;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_expose_next)
        return;
    m_nlc_expose_next = now + m_nlc_expose_ms;

    CActor* actor = Actor();
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    bool ok = actor && enemy == actor && actor->g_Alive() && !actor->getDestroy();
    float dist = 0.f;
    if (ok)
    {
        dist = Position().distance_to(actor->Position());
        Fvector to = Fvector().sub(actor->Position(), Position());
        ok = dist <= m_nlc_expose_range && (dist < 2.f || angle_between_vectors(to, Direction()) < deg2rad(75.f));
    }
    if (!ok)
    {
        if (m_nlc_expose > 0.f)
            nlc_log("expose 0.00 (%s)", !actor || enemy != actor ? "no actor enemy" : "out of range or behind");
        m_nlc_probe_note = !actor || enemy != actor ? "off: no actor enemy" : (dist > m_nlc_expose_range ? "off: out of range" : "off: behind it");
        m_nlc_probe_static = m_nlc_probe_object = m_nlc_probe_foliage = 0;
        m_nlc_expose = 0.f;
        m_nlc_expose_vital = false;
        m_nlc_expose_mask = 0;
        m_nlc_expose_since = m_nlc_expose_vital_since = 0;
        m_nlc_expose_strike_bone = BI_NONE;
        m_nlc_expose_logged = 0.f;
        return;
    }
    if (actor->Visual() != m_nlc_expose_visual)
    {
        m_nlc_expose_visual = actor->Visual();
        for (NlcExposeBone& b : m_nlc_expose_bones)
            b.id = BI_NONE;
    }

    const Fvector eye = get_head_position(this);
    float sum = 0.f;
    bool vital = false, aim_found = false;
    u8 best_rank = 255;
    u32 mask = 0, blocked_static = 0, blocked_object = 0, blocked_foliage = 0;
    const u32 n = m_nlc_expose_bones.size();
    for (u32 i = 0; i < n; ++i)
    {
        NlcExposeBone& b = m_nlc_expose_bones[i];
        // the first four (chest, pelvis, head) in view: the whole body counts, no more rays (fights in the open)
        if (i == 4 && (mask & 0xF) == 0xF)
        {
            for (u32 j = 4; j < n; ++j)
            {
                mask |= 1u << j;
                sum += m_nlc_expose_bones[j].weight;
                vital = vital || m_nlc_expose_bones[j].vital;
            }
            break;
        }
        Fvector pos;
        LPCSTR blocker = nullptr;
        const float vis = nlc_expose_bone_vis(eye, actor, b, pos, &blocker); // pass 7: the head counts his eye too
        if (vis < 0.f)
            continue;
        if (vis < m_nlc_expose_vis_min)
        {
            if (blocker && !xr_strcmp(blocker, "object"))
                ++blocked_object;
            else if (blocker && !xr_strcmp(blocker, "foliage"))
                ++blocked_foliage;
            else
                ++blocked_static;
            continue;
        }
        mask |= 1u << i;
        sum += b.weight;
        if (!aim_found)
        {
            aim_found = true;
            m_nlc_expose_aim = pos;
            m_nlc_expose_aim_name = b.name;
            m_nlc_expose_aim_time = now;
            m_nlc_expose_aim_actor = actor->Position();
        }
        if (b.vital)
        {
            vital = true;
            if (b.strike_rank < best_rank)
            {
                best_rank = b.strike_rank;
                m_nlc_expose_strike = pos;
                m_nlc_expose_strike_bone = b.id;
                m_nlc_expose_strike_name = b.name;
            }
        }
    }
    if (best_rank == 255)
        m_nlc_expose_strike_bone = BI_NONE;
    clamp(sum, 0.f, 1.f);
    m_nlc_probe_note = aim_found ? "sees a part" : "sees nothing";
    m_nlc_probe_static = blocked_static;
    m_nlc_probe_object = blocked_object;
    m_nlc_probe_foliage = blocked_foliage;

    m_nlc_expose = sum;
    m_nlc_expose_mask = mask;
    const bool exposed = sum >= m_nlc_expose_min && aim_found;
    if (exposed)
    {
        m_nlc_expose_seen = now;
        if (!m_nlc_expose_since)
            m_nlc_expose_since = now;
    }
    else
        m_nlc_expose_since = 0;
    m_nlc_expose_vital = exposed && vital;
    if (m_nlc_expose_vital)
    {
        if (!m_nlc_expose_vital_since)
            m_nlc_expose_vital_since = now;
    }
    else
        m_nlc_expose_vital_since = 0;

    // logged when it crosses 0.05 / 0.25 / 0.6, and every 2 s while partly covered
    const float band = sum >= 0.6f ? 0.6f : (sum >= 0.25f ? 0.25f : (sum >= 0.05f ? 0.05f : 0.f));
    const bool partial = sum > 0.f && sum < 0.6f;
    if (!fsimilar(band, m_nlc_expose_logged) || (partial && now >= m_nlc_expose_log_next))
    {
        m_nlc_expose_logged = band;
        m_nlc_expose_log_next = now + 2000;
        if (m_nlc_debug)
        {
            string256 seen = "";
            for (u32 i = 0; i < n; ++i)
                if (mask & (1u << i))
                {
                    if (seen[0])
                        xr_strcat(seen, ",");
                    LPCSTR name = m_nlc_expose_bones[i].name.c_str();
                    xr_strcat(seen, !strncmp(name, "bip01_", 6) ? name + 6 : name);
                }
            nlc_log("expose %.2f dist=%.1f [%s] blocked: static %u, object %u, foliage %u%s", sum, dist, seen, blocked_static, blocked_object, blocked_foliage,
                vital ? ", vital" : "");
        }
    }
}

//////////////////////////////////////////////////////////////////////////
// Squeeze: a stamina drain while a vital part stays in its view

void CBurer::nlc_squeeze_update()
{
    if (m_nlc_squeeze_drain <= 0.f || !m_nlc_expose_on || !m_nlc_expose_vital || !m_nlc_expose_vital_since)
        return;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_expose_vital_since + m_nlc_squeeze_delay_ms || !nlc_expose_fresh())
        return;
    CActor* actor = Actor();
    if (!actor || !actor->g_Alive() || EnemyMan.get_enemy() != actor || m_nlc_glass)
        return;
    const float dist = Position().distance_to(actor->Position());
    if (dist > m_nlc_squeeze_range)
        return;
    const float fall = 1.f - 0.5f * _min(dist / m_nlc_squeeze_range, 1.f);
    float psy = nlc_stealth::actor_psy_k(actor);
    clamp(psy, 0.f, 1.5f);
    const float rate = m_nlc_squeeze_drain * (1.f + m_nlc_expose) * fall * psy;
    const float wanted = rate * Device.fTimeDelta;
    const bool at_floor = nlc_drain(wanted, "squeeze", true) < wanted * 0.99f;
    if (now >= m_nlc_squeeze_log_next && !GodMode())
    {
        m_nlc_squeeze_log_next = now + 1000;
        nlc_log("squeeze -%.3f/s exposure %.2f dist=%.1f psy=%.2f stamina=%.2f%s", rate, m_nlc_expose, dist, psy, actor->conditions().GetPower(), at_floor ? " (held at the floor)" : "");
    }
}

//////////////////////////////////////////////////////////////////////////
// Exposure strike: a short telekinetic blow at the part of the actor it can see

bool CBurer::nlc_strike_ready()
{
    const u32 now = Device.dwTimeGlobal;
    CActor* actor = Actor();
    if (!m_nlc_strike || !m_nlc_expose_on || !actor || EnemyMan.get_enemy() != actor || now < m_nlc_strike_next)
        return false;
    if (m_nlc_last_gravi_cast && now < m_nlc_last_gravi_cast + m_nlc_strike_gravi_gap_ms) // pass 15: his mouse is still slow from the blast
        return false;
    if (!nlc_expose_fresh() || !m_nlc_expose_vital || m_nlc_expose < m_nlc_strike_expose_min || m_nlc_expose_strike_bone == BI_NONE ||
        !m_nlc_expose_vital_since || now < m_nlc_expose_vital_since + m_nlc_strike_expose_ms)
        return false;
    const float dist = Position().distance_to(actor->Position());
    if (dist < m_nlc_strike_min_dist || dist > m_nlc_strike_max_dist)
        return false;
    return control().direction().is_face_target(actor, deg(45));
}

void CBurer::nlc_strike_begin()
{
    const u32 now = Device.dwTimeGlobal;
    m_nlc_cast_hit = now + m_nlc_strike_cast_ms;
    m_nlc_cast_end = m_nlc_cast_hit + 450;
    m_nlc_strike_next = now + u32(float(m_nlc_strike_cooldown) * nlc_phase_k(1.f, 0.85f, 0.7f));
    m_nlc_strike_bone = m_nlc_expose_strike_bone;
    m_nlc_strike_bone_name = m_nlc_expose_strike_name;
    sound().play(eMonsterSoundTeleAttack);
    nlc_log("strike cast at %s, exposure %.2f", m_nlc_strike_bone_name.c_str(), m_nlc_expose);
}

void CBurer::nlc_hit_bone(CEntityAlive* entity, float power, const Fvector& dir, u16 bone, ALife::EHitType type)
{
    if (!entity || entity->getDestroy())
        return;
    NET_Packet packet;
    SHit hit;
    hit.GenHeader(GE_HIT, entity->ID());
    hit.whoID = ID();
    hit.weaponID = ID();
    hit.dir = dir;
    hit.power = power;
    hit.boneID = bone;
    hit.p_in_bone_space.set(0.f, 0.f, 0.f);
    hit.impulse = 0.f;
    hit.hit_type = type;
    hit.Write_Packet(packet);
    u_EventSend(packet);
}

void CBurer::nlc_strike_fire()
{
    CActor* actor = Actor();
    if (!actor || !actor->g_Alive() || EnemyMan.get_enemy() != actor)
    {
        nlc_log("strike lost the target");
        return;
    }
    // the part must still be in view at the hit moment: a duck during the cast dodges it
    NlcExposeBone* bone = nullptr;
    for (NlcExposeBone& b : m_nlc_expose_bones)
        if (b.id == m_nlc_strike_bone && b.id != BI_NONE)
            bone = &b;
    Fvector pos;
    const Fvector eye = get_head_position(this);
    if (!bone || nlc_expose_bone_vis(eye, actor, *bone, pos, nullptr) < m_nlc_expose_vis_min)
    {
        nlc_log("strike dodged: %s out of view", m_nlc_strike_bone_name.c_str());
        return;
    }
    const bool head = strstr(m_nlc_strike_bone_name.c_str(), "head") != nullptr;
    const float power = m_nlc_strike_hit * (head ? m_nlc_strike_head_k : 1.f);
    Fvector dir = Fvector().sub(pos, eye);
    dir.normalize_safe();
    nlc_hit_bone(actor, power, dir, m_nlc_strike_bone, ALife::eHitTypeStrike);
    nlc_drain(m_nlc_strike_stamina, "strike", false);
    if (m_nlc_strike_kick > 0.f)
        nlc_start_wrench(::Random.randF(-0.5f, 0.5f) * m_nlc_strike_kick, -m_nlc_strike_kick * ::Random.randF(0.6f, 1.f), 140, 1.5f, "strike");
    if (m_nlc_strike_particle.size())
    {
        CParticlesObject* ps = CParticlesObject::Create(m_nlc_strike_particle.c_str(), TRUE);
        Fmatrix xform;
        xform.identity();
        xform.k.set(dir);
        Fvector::generate_orthonormal_basis_normalized(xform.k, xform.j, xform.i);
        xform.c.set(pos);
        ps->UpdateParent(xform, {});
        ps->Play(false);
    }
    nlc_log("strike hit %s power=%.3f stamina=%.2f%s", m_nlc_strike_bone_name.c_str(), power, m_nlc_strike_stamina, GodMode() ? " (god mode)" : "");
}

//////////////////////////////////////////////////////////////////////////
// Blast: cast from the hands, aim locked at the charge at a part it sees, a miss counts

Fvector CBurer::nlc_cast_origin() { return Fvector().set(Position().x, Position().y + m_nlc_gravi_cast_height, Position().z); }

bool CBurer::nlc_blast_ready_soon(u32 lead_ms)
{
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    const u32 now = Device.dwTimeGlobal;
    if (now + lead_ms < m_nlc_gravi_next || now < m_nlc_gravi_block_until || nlc_gravi_blocked_by_disarm())
        return false;
    const float dist = Position().distance_to(enemy->Position());
    return dist >= m_gravi.min_dist && dist <= m_gravi.max_dist;
}

void CBurer::nlc_gravi_lock_aim()
{
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    m_nlc_gravi_aim_locked = false;
    if (!enemy)
        return;
    Fvector aim;
    if (m_nlc_gravi_path_ok && Device.dwTimeGlobal < m_nlc_gravi_path_next + 200)
    {
        aim = m_nlc_gravi_path_pt;
        m_nlc_gravi_aim_name = m_nlc_gravi_path_name;
    }
    else
    {
        enemy->Center(aim);
        m_nlc_gravi_aim_name = "centre";
    }
    if (m_nlc_gravi_lead > 0.f && m_gravi.speed > EPS_L)
        aim = nlc_lead_point(enemy, aim, nlc_cast_origin().distance_to(aim) / m_gravi.speed, m_nlc_gravi_lead);
    m_nlc_gravi_aim = aim;
    m_nlc_gravi_aim_locked = true;
    m_nlc_gravi_locked_at = Device.dwTimeGlobal;
}

void CBurer::nlc_gravi_fire_committed()
{
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return;
    const Fvector from = nlc_cast_origin();
    Fvector target;
    if (m_nlc_gravi_aim_locked)
        target = m_nlc_gravi_aim;
    else
    {
        enemy->Center(target);
        m_nlc_gravi_aim_name = "centre";
    }
    Fvector dir = Fvector().sub(target, from);
    const float dist = dir.magnitude();
    dir.normalize_safe();
    Fvector end;
    end.mad(target, dir, m_nlc_gravi_overshoot);
    m_gravi_object.activate(enemy, from, end);
    m_nlc_gravi_grazed = false;
    m_nlc_near.done = false;
    m_nlc_near.best = flt_max;
    m_nlc_gravi_aim_locked = false;
    const u32 now = Device.dwTimeGlobal;
    m_nlc_last_gravi_cast = now;
    m_nlc_last_cast_pos = Position();
    m_nlc_last_cast_valid = true;
    if (m_nlc_peek_loop)
    {
        m_nlc_relocate = true;
        m_nlc_relocate_shift = m_nlc_cover_shift_deg;
        m_nlc_relocate_why = "after the cast";
    }
    nlc_log("gravi fire (committed) at %s dist=%.1f", m_nlc_gravi_aim_name.c_str(), dist);
}

void CBurer::nlc_gravi_missed(LPCSTR why)
{
    ++m_nlc_gravi_misses;
    nlc_log("gravi missed: %s (%u in a row)", why, m_nlc_gravi_misses);
    if (m_nlc_peek_loop && m_nlc_gravi_misses >= m_nlc_gravi_miss_relocate)
    {
        m_nlc_gravi_misses = 0;
        m_nlc_relocate = true;
        m_nlc_relocate_shift = _max(m_nlc_cover_shift_deg, 40.f);
        m_nlc_relocate_why = "misses";
    }
}

void CBurer::nlc_cam_inert(LPCSTR source, float value, u32 hold_ms, u32 recover_ms)
{
    luabind::functor<void> func;
    if (value > 0.f && ai().script_engine().functor("bind_monster.burer_cam_inert", func))
        func(source, value, hold_ms, recover_ms);
}

//////////////////////////////////////////////////////////////////////////
// Cover / peek loop: hide while the blast recharges, peek when it is almost ready, cast, move to another angle

bool CBurer::nlc_cover_pick(float shift_deg, LPCSTR kind)
{
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    const CLevelGraph& graph = ai().level_graph();
    const Fvector enemy_pos = enemy->Position();
    const Fvector enemy_eye = get_head_position(const_cast<CEntityAlive*>(enemy));
    Fvector enemy_low = enemy_pos;
    enemy_low.y += 1.f;
    Fvector enemy_aim;
    LPCSTR aim_name = nlc_enemy_aim_point(enemy, enemy_aim); // pass 7: the part it last saw (behind a panel the centre is never in view)
    Fvector ref = Fvector().sub(m_nlc_last_cast_valid ? m_nlc_last_cast_pos : Position(), enemy_pos);
    ref.y = 0.f;
    ref.normalize_safe();

    struct Cand
    {
        Fvector pos;
        u32 node;
        float d;
    };
    xr_vector<Cand> cands;
    const float start = ::Random.randF(0.f, PI_MUL_2);
    const float mid = (m_nlc_cover_min + m_nlc_cover_max) * 0.5f;
    u32 shift_rejected = 0, path_rejected = 0;
    for (float radius : {m_nlc_cover_min, mid, m_nlc_cover_max})
    {
        for (int i = 0; i < 12; ++i)
        {
            const float angle = start + float(i) * (PI_MUL_2 / 12.f);
            Fvector c = Fvector().set(enemy_pos.x + _cos(angle) * radius, Position().y, enemy_pos.z + _sin(angle) * radius);
            const u32 node = graph.vertex_id(c);
            if (!graph.valid_vertex_id(node))
                continue;
            c = graph.vertex_position(node);
            const float ring = c.distance_to_xz(enemy_pos);
            if (_abs(c.y - Position().y) > 3.f || ring < m_nlc_cover_min - 2.f || ring > m_nlc_cover_max + 2.f || !movement().restrictions().accessible(c))
                continue;
            Fvector off = Fvector().sub(c, enemy_pos);
            off.y = 0.f;
            off.normalize_safe();
            if (shift_deg > 0.f && rad2deg(acosf(clampr(off.dotproduct(ref), -1.f, 1.f))) < shift_deg)
            {
                ++shift_rejected;
                continue;
            }
            // the run must not cross close in front of the enemy
            if (nlc6_seg_dist_xz(Position(), c, enemy_pos) < 6.f)
            {
                ++path_rejected;
                continue;
            }
            cands.push_back({c, node, c.distance_to(Position())});
        }
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });

    u32 rays = 0, hidden = 0;
    const u32 budget = 40;
    for (const Cand& cand : cands)
    {
        if (rays >= budget)
            break;
        Fvector chest = cand.pos;
        chest.y += m_nlc_gravi_cast_height;
        // hidden from his eye at its chest and at knee height
        rays += 2;
        if (nlc_ray_vis(enemy_eye, chest, enemy, nullptr) >= m_nlc_expose_vis_min)
            continue;
        Fvector low = cand.pos;
        low.y += 0.8f;
        if (nlc_ray_vis(enemy_low, low, enemy, nullptr) >= m_nlc_expose_vis_min)
            continue;
        ++hidden;
        // a peek point 2-6 m away with a clear cast line to him
        const float pstart = ::Random.randF(0.f, PI_MUL_2);
        bool move_failed = false;
        for (float pr : {3.f, 5.f})
        {
            for (int k = 0; k < 6 && rays < budget && !move_failed; ++k)
            {
                const float a = pstart + float(k) * (PI_MUL_2 / 6.f);
                Fvector p = Fvector().set(cand.pos.x + _cos(a) * pr, cand.pos.y, cand.pos.z + _sin(a) * pr);
                const u32 pnode = graph.vertex_id(p);
                if (!graph.valid_vertex_id(pnode))
                    continue;
                p = graph.vertex_position(pnode);
                if (_abs(p.y - cand.pos.y) > 2.f || !movement().restrictions().accessible(p))
                    continue;
                Fvector pchest = p;
                pchest.y += m_nlc_gravi_cast_height;
                ++rays;
                if (nlc_ray_vis(pchest, enemy_aim, enemy, nullptr) < m_nlc_expose_vis_min)
                    continue;
                if (!nlc_set_move(cand.pos, cand.node, true, kind))
                {
                    move_failed = true; // no path there: the next candidate
                    break;
                }
                m_nlc_peek_pt = p;
                m_nlc_peek_node = pnode;
                m_nlc_peek_valid = true;
                m_nlc_peek_enemy_pos = enemy_pos;
                nlc_log("cover pick: %u candidates, %u hidden, chose %.1f m away with a peek point %.1f m from it on his %s (%u rays, shift %.0f deg, rejected shift %u path %u)",
                    u32(cands.size()), hidden, cand.d, p.distance_to(cand.pos), aim_name, rays, shift_deg, shift_rejected, path_rejected);
                return true;
            }
        }
    }
    nlc_log("cover pick failed: %u candidates, %u hidden, %u rays on his %s (rejected shift %u path %u)", u32(cands.size()), hidden, rays, aim_name, shift_rejected, path_rejected);
    return false;
}

bool CBurer::nlc_peek_move()
{
    if (!m_nlc_peek_valid)
        return false;
    m_nlc_peek_valid = false;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy || m_nlc_peek_pt.distance_to(Position()) > 12.f)
        return false;
    if (enemy->Position().distance_to(m_nlc_peek_enemy_pos) > m_nlc_peek_moved_max || nlc_peek_leads_away(m_nlc_peek_pt, enemy)) // pass 9
    {
        nlc_log("peek point dropped: he moved %.1f m, it is %.1f m from him, the burer %.1f m", enemy->Position().distance_to(m_nlc_peek_enemy_pos),
            m_nlc_peek_pt.distance_to(enemy->Position()), Position().distance_to(enemy->Position()));
        return false;
    }
    Fvector chest = m_nlc_peek_pt;
    chest.y += m_nlc_gravi_cast_height;
    Fvector aim;
    nlc_enemy_aim_point(enemy, aim);
    if (nlc_ray_vis(chest, aim, enemy, nullptr) < m_nlc_expose_vis_min)
        return false;
    const float d = m_nlc_peek_pt.distance_to(Position());
    if (!nlc_set_move(m_nlc_peek_pt, m_nlc_peek_node, d > 3.f, "peek"))
        return false;
    nlc_log("peek: blast ready in %d ms", int(m_nlc_gravi_next) - int(Device.dwTimeGlobal));
    return true;
}

void CBurer::nlc_peek_check()
{
    if (!m_nlc_peek_deadline || Device.dwTimeGlobal < m_nlc_peek_deadline)
        return;
    if (m_nlc_gravi_wants && Device.dwTimeGlobal < m_nlc_gravi_wants + 300)
        return; // pass 9: not dry, the blast waits for the held gun to finish
    m_nlc_peek_deadline = 0;
    if (m_nlc_last_gravi_cast >= m_nlc_peek_arrived)
    {
        m_nlc_dry_peeks = 0;
        return;
    }
    ++m_nlc_dry_peeks;
    m_nlc_relocate = true;
    m_nlc_relocate_shift = m_nlc_dry_peeks >= 2 ? _max(m_nlc_cover_shift_deg, 40.f) : m_nlc_cover_shift_deg;
    m_nlc_relocate_why = m_nlc_dry_peeks >= 2 ? "two dry peeks" : "dry peek";
    nlc_log("peek dry (no cast in %u ms), %u in a row", m_nlc_peek_cast_ms, m_nlc_dry_peeks);
    if (m_nlc_dry_peeks >= 2)
        m_nlc_dry_peeks = 0;
}

//////////////////////////////////////////////////////////////////////////
// Floor pull: a target one floor up or down is pulled along a swept arc through the opening between them

bool CBurer::nlc_arc_clear(const NlcFlight& plan, LPCSTR* why) const
{
    const float g = nlc6_gravity();
    const float hd = plan.vh * plan.T;
    const float apex_t = plan.vy0 / g;
    const float drop = _abs(plan.S.y + plan.vy0 * apex_t * 0.5f - plan.L.y);
    const u32 n = u32(std::clamp(ceilf((hd + drop + plan.vy0 * apex_t) / 0.25f), 4.f, 40.f));
    static const float offsets[3] = {0.3f, 0.9f, 1.6f};
    Fvector prev = plan.S;
    for (u32 i = 1; i <= n; ++i)
    {
        const float t = plan.T * float(i) / float(n);
        Fvector p;
        p.mad(plan.S, plan.dir, plan.vh * t);
        p.y = plan.S.y + plan.vy0 * t - 0.5f * g * t * t;
        for (float off : offsets)
        {
            const Fvector a = Fvector().set(prev.x, prev.y + off, prev.z);
            const Fvector b = Fvector().set(p.x, p.y + off, p.z);
            if (nlc6_static_hit(a, b))
            {
                if (why)
                    *why = off > 1.f ? "ceiling, slab or wall at head height" : (off > 0.5f ? "railing or wall at chest height" : "edge or step at the feet");
                return false;
            }
        }
        prev = p;
    }
    // head room above the top of the arc
    Fvector top;
    top.mad(plan.S, plan.dir, plan.vh * apex_t);
    top.y = plan.S.y + plan.vy0 * apex_t * 0.5f + 1.6f;
    if (nlc6_static_hit(top, Fvector().set(top.x, top.y + 0.6f, top.z)))
    {
        if (why)
            *why = "no head room above the arc";
        return false;
    }
    return true;
}

bool CBurer::nlc_floor_pull_plan(const CEntityAlive* enemy, NlcFlight& plan, LPCSTR* why)
{
    const CLevelGraph& graph = ai().level_graph();
    const float g = nlc6_gravity();
    const Fvector S = enemy->Position();
    const Fvector B = Position();
    const bool above = S.y > B.y;
    const float apex = above ? m_nlc_floor_pull_apex : m_nlc_floor_pull_apex_below;
    Fvector h = above ? Fvector().sub(S, B) : Fvector().sub(B, S);
    h.y = 0.f;
    if (h.square_magnitude() < EPS_L)
        h = Direction();
    h.y = 0.f;
    h.normalize_safe();
    const Fvector base = above ? B : S;
    const Fvector eye = get_head_position(this);
    const float dists_above[4] = {3.f, 2.f, 4.f, 5.f};
    const float dists_below[4] = {3.f, 5.f, 2.f, 4.f};
    const float* dists = above ? dists_above : dists_below;
    *why = "no landing node";
    for (float a : {0.f, PI / 6.f, -PI / 6.f, PI / 3.f, -PI / 3.f})
    {
        const Fvector d = nlc6_rot(h, a);
        for (int i = 0; i < 4; ++i)
        {
            Fvector p;
            p.mad(base, d, dists[i]);
            const u32 node = graph.vertex_id(p);
            if (!graph.valid_vertex_id(node))
                continue;
            const Fvector L = graph.vertex_position(node);
            if (L.distance_to_xz(p) > 1.2f || _abs(L.y - (above ? B.y : S.y)) > 1.f)
                continue;
            // pass 12: an anomaly it avoids itself is no reason to spare him, unless nlc_floor_pull_zone_dist says so
            if (m_nlc_floor_pull_zone_dist > 0.f && !movement().restrictions().accessible(L))
            {
                *why = "landing closed to the burer";
                continue;
            }
            if (!above)
            {
                // in the open, in its sight
                if (nlc_ray_vis(eye, Fvector().set(L.x, L.y + 1.f, L.z), enemy, nullptr) < m_nlc_expose_vis_min)
                {
                    *why = "no landing in its sight";
                    continue;
                }
            }
            // no anomaly at the landing
            if (m_nlc_floor_pull_zone_dist > 0.f)
            {
                const CObject* zone = nullptr;
                m_nlc_nearest.clear();
                Level().ObjectSpace.GetNearest(m_nlc_nearest, L, m_nlc_floor_pull_zone_dist, this);
                for (CObject* O : m_nlc_nearest)
                    if (smart_cast<CCustomZone*>(O))
                        zone = O;
                if (zone)
                {
                    static string256 s_why;
                    xr_sprintf(s_why, "anomaly %s at the landing", zone->cName().c_str());
                    *why = s_why;
                    continue;
                }
            }
            const float top = S.y + apex;
            const float fall = top - L.y;
            if (fall < 0.1f)
            {
                *why = "landing above the arc";
                continue;
            }
            const float vy0 = _sqrt(2.f * g * apex);
            const float T = vy0 / g + _sqrt(2.f * fall / g);
            const float hd = S.distance_to_xz(L);
            const float vh = hd / T;
            if (vh > m_nlc_floor_pull_speed_max)
            {
                *why = "too far for one pull";
                continue;
            }
            NlcFlight f;
            f.S = S;
            f.L = L;
            f.dir = Fvector().sub(L, S);
            f.dir.y = 0.f;
            f.dir.normalize_safe();
            f.vh = vh;
            f.vy0 = vy0;
            f.T = T;
            if (!nlc_arc_clear(f, why))
                continue;
            plan = f;
            *why = above ? "down through the opening" : "out into the open";
            return true;
        }
    }
    return false;
}

bool CBurer::nlc_floor_pull_ready(const CEntityAlive* enemy)
{
    CActor* actor = Actor();
    if (!m_nlc_floor_pull || !m_nlc_expose_on || !actor || enemy != actor || !actor->g_Alive())
        return false;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_pull_next || now < s_nlc_floor_pull_global_next || m_nlc_flight.active)
        return false;
    if (actor->Holder() || (actor->MovingState() & mcClimb))
        return false;
    const float dy = nlc_actor_floor_y(enemy) - Position().y; // pass 10: the floor he stands on, not the top of a jump
    if (_abs(dy) < m_nlc_floor_pull_dy_min || _abs(dy) > m_nlc_floor_pull_dy_max || (dy < 0.f && !m_nlc_floor_pull_below))
        return false;
    const float hd = enemy->Position().distance_to_xz(Position());
    if (hd < 1.5f || hd > m_nlc_floor_pull_range)
        return false;
    if (!nlc_expose_fresh() || !m_nlc_expose_vital || !m_nlc_expose_vital_since || now < m_nlc_expose_vital_since + m_nlc_floor_pull_seen_ms)
        return false;
    if (!nlc_footed())
    {
        if (now >= m_nlc_floor_log_next)
        {
            m_nlc_floor_log_next = now + 2000;
            nlc_log("floor pull waits: he does not stand on the ground (dy=%+.1f, his floor %+.1f)", enemy->Position().y - Position().y, dy);
        }
        return false;
    }
    // the arc sweep casts rays: four times a second at most
    if (now >= m_nlc_floor_check_next)
    {
        m_nlc_floor_check_next = now + 250;
        LPCSTR why = "";
        m_nlc_floor_ok = nlc_floor_pull_plan(enemy, m_nlc_floor_plan, &why);
        if (now >= m_nlc_floor_log_next)
        {
            m_nlc_floor_log_next = now + 2000;
            if (m_nlc_floor_ok)
                nlc_log("floor pull plan: dy=%+.1f dist=%.1f, landing %.1f m from the burer, arc ok (%s)", dy, hd, m_nlc_floor_plan.L.distance_to(Position()), why);
            else
                nlc_log("floor pull rejected: dy=%+.1f dist=%.1f, %s", dy, hd, why);
        }
    }
    return m_nlc_floor_ok;
}

void CBurer::nlc_floor_pull_fire()
{
    CActor* actor = Actor();
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!actor || enemy != actor || !actor->g_Alive())
    {
        nlc_log("floor pull lost the target");
        return;
    }
    LPCSTR why = "";
    const float dy = _abs(nlc_actor_floor_y(enemy) - Position().y);
    if (m_nlc_pull_ground_ms && (dy < m_nlc_floor_pull_dy_min - 0.3f || dy > m_nlc_floor_pull_dy_max + 0.3f))
    {
        nlc_log("floor pull cancelled: he is on another floor now (%.1f m)", dy);
        return;
    }
    NlcFlight plan;
    if (!nlc_floor_pull_plan(enemy, plan, &why))
    {
        nlc_log("floor pull cancelled: %s", why);
        return;
    }
    m_nlc_pull_fired = true;
    plan.active = true;
    plan.start = Device.dwTimeGlobal;
    plan.hp = actor->conditions().GetHealth();
    plan.landed_logged = false;
    m_nlc_flight = plan;
    if (m_nlc_pull_tug > 0.f)
        nlc_start_wrench(::Random.randF(-0.5f, 0.5f) * m_nlc_pull_tug, -m_nlc_pull_tug, 260, 2.f, "floor pull");
    nlc_log("floor pull fire: %s, %.1f m, flight %.2f s, %.1f m/s", why, plan.S.distance_to(plan.L), plan.T, plan.vh);
}

void CBurer::nlc_flight_end(LPCSTR why)
{
    if (!m_nlc_flight.active)
        return;
    m_nlc_flight.active = false;
    CActor* actor = Actor();
    if (!m_nlc_push_until) // a push of its own took over
        nlc_launch_actor_stop(actor);
    const u32 now = Device.dwTimeGlobal;
    if (m_nlc_floor_pull_gravi_grace)
        m_nlc_gravi_block_until = _max(m_nlc_gravi_block_until, now + m_nlc_floor_pull_gravi_grace);
    nlc_log("floor pull flight over (%s) after %u ms, %.1f m from the planned landing", why, now - m_nlc_flight.start,
        actor ? actor->Position().distance_to(m_nlc_flight.L) : -1.f);
}

void CBurer::nlc_flight_update()
{
    NlcFlight& f = m_nlc_flight;
    if (!f.active)
        return;
    CActor* actor = Actor();
    if (!actor || !actor->g_Alive() || actor->getDestroy())
    {
        nlc_flight_end("target lost");
        return;
    }
    const float t = float(Device.dwTimeGlobal - f.start) * 0.001f;
    if (t > f.T + 0.3f)
    {
        nlc_flight_end("time");
        return;
    }
    if (f.hp - actor->conditions().GetHealth() > m_nlc_floor_pull_break_hit)
    {
        nlc_flight_end("hit");
        return;
    }
    CCharacterPhysicsSupport* cps = actor->character_physics_support();
    if (!cps || !cps->movement())
    {
        nlc_flight_end("no movement");
        return;
    }
    if (t > f.T * 0.5f && cps->movement()->Environment() == CPHMovementControl::peOnGround)
    {
        nlc_flight_end("landed");
        return;
    }
    const float g = nlc6_gravity();
    Fvector v;
    v.mul(f.dir, f.vh);
    v.y = f.vy0 - g * t;
    // a look-ahead along the flight: anything in the way ends the steering, physics takes over
    Fvector vdir = v;
    vdir.normalize_safe();
    for (float off : {0.3f, 0.9f, 1.6f})
    {
        const Fvector a = Fvector().set(actor->Position().x, actor->Position().y + off, actor->Position().z);
        Fvector b;
        b.mad(a, vdir, 0.6f);
        if (nlc6_static_hit(a, b))
        {
            nlc_flight_end("blocked");
            return;
        }
    }
    // the first half free of the ground (8.28: the walk speed limit held him on his floor), the second lands as usual
    if (m_nlc_push_launch && t < f.T * 0.5f)
        nlc_launch_actor(actor, v, 60);
    else
    {
        cps->movement()->EnableCharacter();
        cps->movement()->SetVelocity(v);
    }
}

// the roof pull's flight: the fixed push (pull speed out, pull up) swept as an arc down to the landing ground
bool CBurer::nlc_roof_pull_clear(const CEntityAlive* enemy, const Fvector& dir, float landing) const
{
    const CLevelGraph& graph = ai().level_graph();
    Fvector p;
    p.mad(enemy->Position(), dir, landing);
    const u32 node = graph.vertex_id(p);
    if (!graph.valid_vertex_id(node))
        return false;
    const float g = nlc6_gravity();
    const float ground = graph.vertex_plane_y(node, p.x, p.z);
    NlcFlight f;
    f.S = enemy->Position();
    f.dir = dir;
    f.vh = m_nlc_pull_speed;
    f.vy0 = m_nlc_pull_up;
    const float drop = f.S.y - ground;
    f.T = (f.vy0 + _sqrt(_max(f.vy0 * f.vy0 + 2.f * g * drop, 0.f))) / g;
    f.L.mad(f.S, dir, f.vh * f.T);
    f.L.y = ground;
    return nlc_arc_clear(f, nullptr);
}
