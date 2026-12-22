// NLC burer pass 10 (docs/BURER_REDESIGN.md 8.26, 8.27): pulls only from the ground, held things are hit anywhere in their veil and
// can be shot out of the hold without wearing them.
#include "stdafx.h"
#include "burer.h"
#include "../state_defs.h"
#include "level_graph.h"
#include "../../../ai_space.h"
#include "../../../movement_manager.h"
#include "../../../restricted_object.h"
#include "../control_movement_base.h"
#include "../control_path_builder.h"
#include "../control_path_builder_base.h"
#include "burer_fx.h"
#include "../../../actor.h"
#include "../../../level.h"
#include "../../../weapon.h"
#include "../../../WeaponMagazined.h"
#include "../../../Grenade.h"
#include "../../../Explosive.h"
#include "../../../PHCollisionDamageReceiver.h"
#include "../../../PhysicObject.h"
#include "../../../PHDestroyable.h"
#include "../../../hit_immunity.h"
#include "../../../damage_manager.h"
#include "../../../DestroyablePhysicsObject.h"
#include "../../../PhysicsShell.h"
#include "../../../PHMovementControl.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../inventory_item.h"
#include "../../../Level_Bullet_Manager.h"

namespace
{
constexpr u32 step_ms = 150; // off the ground this long is a jump or a fall, less is a step or a bump
constexpr u32 one_shot_ms = 50; // pellets of one shot, a shot on the veil and on the gun itself
constexpr u32 knocked_ms = 6000;
} // namespace

void CBurer::nlc_load_pass10(LPCSTR section)
{
    const auto sound = [section](ref_sound& snd, LPCSTR key) {
        LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, key, "");
        if (name && name[0])
            ::Sound->create(snd, name, st_Effect, SOUND_TYPE_WORLD);
    };
    sound(m_nlc_snd_held_hit, "nlc_snd_held_hit");
    sound(m_nlc_snd_held_slip, "nlc_snd_held_slip");
    m_nlc_pull_ground_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_pull_ground_ms", 0);
    m_nlc_pull_wait_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_pull_wait_ms", 600);
    m_nlc_held_hit_cap = READ_IF_EXISTS(pSettings, r_float, section, "nlc_held_hit_cap", 0.f);
    m_nlc_tele_hits = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_tele_hits", 0);
    m_nlc_held_safe_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_held_safe_ms", 0);

    // pass 12
    m_nlc_restr_keep = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_restr_keep", false);
    m_nlc_tele_seen_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_tele_seen_ms", 0);
    m_nlc_pull_breaks_tele = !!READ_IF_EXISTS(pSettings, r_bool, section, "nlc_pull_breaks_tele", false);
    m_nlc_pull_retry_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_pull_retry_ms", 0);
    m_nlc_floor_pull_zone_dist = READ_IF_EXISTS(pSettings, r_float, section, "nlc_floor_pull_zone_dist", 0.f);
}

//////////////////////////////////////////////////////////////////////////
// Pass 12: noticing or forgetting an anomaly within 15 m changes the restrictions, and CBaseMonster starts the whole behaviour
// over then: a cast, a run to cover or the telekinesis ended in the middle. In a fight only the path is built anew. Not when the
// point it walks to is closed now: CControlPathBuilder::update_schedule waits for an accessible target and would leave it standing

void CBurer::on_restrictions_change()
{
    if (!m_nlc_restr_keep || getDestroy() || !g_Alive() || m_nlc_logged_top_state != eStateAttack || !EnemyMan.get_enemy() || GetScriptControl())
    {
        CCustomMonster::on_restrictions_change();
        nlc_restr_restart(); // not the base class's: it keeps the behaviour too
        return;
    }
    if (!m_nlc_busy && path().enabled())
    {
        const u32 node = path().get_target_found_node();
        if (!movement().restrictions().accessible(path().get_target_found()) || (ai().level_graph().valid_vertex_id(node) && !movement().restrictions().accessible(node)))
        {
            nlc_restr_log("the point it walks to is closed now");
            CCustomMonster::on_restrictions_change();
            nlc_restr_restart();
            return;
        }
    }
    CCustomMonster::on_restrictions_change();
    nlc_restr_log("goes on in a fight");
    nlc_restr_watch();
}

void CBurer::nlc_reinit_pass10()
{
    m_nlc_foot_since = m_nlc_foot_air = 0;
    m_nlc_foot_y = 0.f;
    m_nlc_pull_wait_logged = false;
    m_nlc_seen_time = 0;
    m_nlc_seen_enemy = u16(-1);
    m_nlc_tele_drop = m_nlc_pull_fired = false;
    m_nlc_knocked.clear();
    nlc_held_shapes_clear();
}

//////////////////////////////////////////////////////////////////////////
// Pulls and jumps

void CBurer::nlc_footing_update()
{
    CActor* actor = Actor();
    CCharacterPhysicsSupport* cps = actor ? actor->character_physics_support() : nullptr;
    if (!m_nlc_pull_ground_ms || !cps || !cps->movement())
        return;
    const u32 now = _max(Device.dwTimeGlobal, u32(1));
    if (cps->movement()->Environment() == CPHMovementControl::peOnGround)
    {
        m_nlc_foot_air = 0;
        if (!m_nlc_foot_since)
            m_nlc_foot_since = now;
        m_nlc_foot_y = actor->Position().y;
        return;
    }
    if (!m_nlc_foot_air)
        m_nlc_foot_air = now;
    if (now >= m_nlc_foot_air + step_ms)
        m_nlc_foot_since = 0;
}

bool CBurer::nlc_footed() const { return !m_nlc_pull_ground_ms || (m_nlc_foot_since && Device.dwTimeGlobal >= m_nlc_foot_since + m_nlc_pull_ground_ms); }

bool CBurer::nlc_grounded() const { return !m_nlc_pull_ground_ms || (m_nlc_foot_since && !m_nlc_foot_air); }

// the floor he stands on or jumped from
float CBurer::nlc_actor_floor_y(const CEntityAlive* enemy) const
{
    return m_nlc_pull_ground_ms && enemy == Actor() && m_nlc_foot_y != 0.f ? m_nlc_foot_y : enemy->Position().y;
}

// jumping is no way out: the pull comes as he lands
bool CBurer::nlc_pull_waits_landing()
{
    if (nlc_grounded() || EnemyMan.get_enemy() != Actor())
        return false;
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_cast_hit + m_nlc_pull_wait_ms)
    {
        m_nlc_cast_end = _max(m_nlc_cast_end, now + 300);
        if (!m_nlc_pull_wait_logged)
            nlc_log("pull waits for him to land");
        m_nlc_pull_wait_logged = true;
        return true;
    }
    m_nlc_cast_hit_done = true;
    nlc_log("pull cancelled: still in the air after %u ms", m_nlc_pull_wait_ms);
    return true;
}

//////////////////////////////////////////////////////////////////////////
// Held things

void CBurer::nlc_held_shapes_clear()
{
    if (!m_nlc_held_shapes_on)
        return;
    m_nlc_held_shapes_on = false;
    CBulletManager::nlc_held_set(ID(), {});
}

// every UpdateCL, after the veils: knocked out props are let go, the veils of the rest are given to the bullets
void CBurer::nlc_held_shapes_update()
{
    const u32 now = Device.dwTimeGlobal;
    xr_vector<CBulletManager::SNlcHeld> list;
    for (NlcHeldFx& h : m_nlc_held_fx)
    {
        CPhysicsShellHolder* obj = h.let_go || !g_Alive() ? nullptr : smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(h.id));
        if (!obj || obj->getDestroy() || smart_cast<CGrenade*>(obj)) // grenades have their own (CGrenade::nlc_fuse_register)
            continue;
        const bool puppet = static_cast<CGameObject*>(m_nlc_puppet.gun) == obj;
        if (!puppet && !CTelekinesis::is_active_object(obj)) // the barricade is his cover
            continue;
        // what a bullet can blow up or break stays open to it: no veil, no protection; hits on the thing itself still count
        const bool fragile = smart_cast<CExplosive*>(obj) || smart_cast<CDestroyablePhysicsObject*>(obj);
        if (CInventoryItem* item = fragile ? nullptr : smart_cast<CInventoryItem*>(obj))
            item->m_nlc_hit_safe_until = now + m_nlc_held_safe_ms;
        if (h.drop)
        {
            nlc_held_drop(obj);
            continue;
        }
        if (fragile || m_nlc_held_hit_cap <= 0.f || (puppet ? !m_nlc_puppet_gun_hits : !m_nlc_tele_hits))
            continue;
        float radius = h.radius;
        if (radius > m_nlc_held_hit_cap)
        {
            if (!smart_cast<CWeapon*>(obj))
                continue; // big enough by itself
            radius = m_nlc_held_hit_cap;
        }
        Fvector centre;
        obj->Center(centre);
        list.push_back({h.id, ID(), centre, radius, h.squash, now});
    }
    if (list.empty())
    {
        nlc_held_shapes_clear();
        return;
    }
    m_nlc_held_shapes_on = true;
    CBulletManager::nlc_held_set(ID(), list);
}

void CBurer::nlc_held_drop(CPhysicsShellHolder* obj)
{
    const u32 now = Device.dwTimeGlobal;
    m_nlc_knocked.erase(std::remove_if(m_nlc_knocked.begin(), m_nlc_knocked.end(), [now](const std::pair<u16, u32>& it) { return now >= it.second; }), m_nlc_knocked.end());
    m_nlc_knocked.emplace_back(obj->ID(), now + knocked_ms);
    StopTeleObjectParticle(obj);
    CTelekinesis::deactivate(obj);
    nlc_log("tele drops %s: shot out of the hold", obj->cNameSect().c_str());
}

bool CBurer::nlc_knocked_out(const CObject* obj) const
{
    for (const auto& it : m_nlc_knocked)
        if (it.first == obj->ID() && Device.dwTimeGlobal < it.second)
            return true;
    return false;
}

void CBurer::nlc_held_hit_fx(CObject* obj, const Fvector& point, bool last)
{
    ref_sound& snd = last ? m_nlc_snd_held_slip : m_nlc_snd_held_hit;
    if (snd._handle())
    {
        Fvector at = point;
        float volume = last ? 0.7f : 1.f, pitch = (last ? 1.2f : 0.85f) * ::Random.randF(0.95f, 1.05f);
        ::Sound->play_no_feedback(snd, nullptr, 0, 0.f, &at, &volume, &pitch);
    }
    if (!m_nlc_fx.on || !m_nlc_fx.field.size())
        return;
    nlc_burer_fx::SPlay p;
    p.particle = m_nlc_fx.field.c_str();
    p.follow = obj->ID();
    p.pos.sub(point, obj->Position());
    p.r0 = 0.12f;
    p.r1 = last ? 0.7f : 0.35f;
    p.heat0 = last ? 1.f : 0.5f;
    p.heat1 = last ? 0.6f : 0.f;
    p.ms = last ? 450 : 300;
    nlc_burer_fx::play(p);
    nlc_fx_ripple(obj, point, last ? 0.6f : 0.42f); // pass 13
}

// a hit on the puppet gun, on its veil or on itself. Only counted here, nlc_puppet_update lets go
void CBurer::nlc_puppet_struck(CObject* who, const Fvector& point)
{
    NlcPuppet& p = m_nlc_puppet;
    const u32 now = Device.dwTimeGlobal;
    if (!p.gun || !m_nlc_puppet_gun_hits || p.broken_by || (p.gun_hit_at && now < p.gun_hit_at + one_shot_ms))
        return;
    p.gun_hit_at = _max(now, u32(1));
    ++p.gun_hits;
    p.kick_yaw += ::Random.randF(0.25f, 0.45f) * (::Random.randI(2) ? 1.f : -1.f);
    p.kick_pitch += ::Random.randF(-0.10f, 0.20f);
    nlc_puppet_stun("gun hit");
    const bool last = p.gun_hits >= m_nlc_puppet_gun_hits;
    if (last)
        p.broken_by = "gun shot out of the hold";
    nlc_held_hit_fx(p.gun, point, last);
    nlc_log("puppet gun hit %u/%u by %s", p.gun_hits, m_nlc_puppet_gun_hits, who ? who->cName().c_str() : "-");
}

// mesh: the bullet hit the thing itself. A puppet gun counts those in CWeapon::Hit
void CBurer::nlc_held_bullet(u16 id, u16 shooter, const Fvector& point, const Fvector& dir, float impulse, bool mesh)
{
    for (CBurer* burer : s_nlc_burers)
        for (NlcHeldFx& h : burer->m_nlc_held_fx)
        {
            if (h.id != id || h.let_go || shooter == burer->ID())
                continue;
            CPhysicsShellHolder* obj = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(id));
            if (!obj || obj->getDestroy())
                return;
            CObject* who = Level().Objects.net_Find(shooter);
            if (static_cast<CGameObject*>(burer->m_nlc_puppet.gun) == obj)
            {
                if (!mesh)
                    burer->nlc_puppet_struck(who, point);
                return;
            }
            if (burer->m_nlc_bar_obj == obj) // pass 13: his cover: nothing gives, the air round it rings
            {
                const u32 now = Device.dwTimeGlobal;
                if (mesh && (!h.hit_at || now >= h.hit_at + 120))
                {
                    h.hit_at = _max(now, u32(1));
                    burer->nlc_held_hit_fx(obj, point, false);
                }
                return;
            }
            if (!burer->m_nlc_tele_hits || h.drop || smart_cast<CGrenade*>(obj) || !burer->CTelekinesis::is_active_object(obj))
                return;
            if (!mesh && impulse > 0.f && obj->PPhysicsShell() && obj->PPhysicsShell()->isActive())
                obj->PPhysicsShell()->applyImpulse(dir, impulse);
            const u32 now = Device.dwTimeGlobal;
            if (h.hit_at && now < h.hit_at + one_shot_ms)
                return;
            h.hit_at = _max(now, u32(1));
            ++h.hits;
            h.drop = h.hits >= burer->m_nlc_tele_hits;
            burer->nlc_held_hit_fx(obj, point, h.drop);
            burer->nlc_log("held %s hit %u/%u by %s", obj->cNameSect().c_str(), h.hits, burer->m_nlc_tele_hits, who ? who->cName().c_str() : "-");
            return;
        }
}
