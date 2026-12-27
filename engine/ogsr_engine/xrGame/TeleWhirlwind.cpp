#include "stdafx.h"
#include "telewhirlwind.h"
#include "PhysicsShell.h"
#include "PhysicsShellHolder.h"
#include "level.h"
#include "hit.h"
#include "phdestroyable.h"
#include "xrmessages.h"
#include "../Include/xrRender/Kinematics.h"
#include "PHWorld.h"
#include "entity_alive.h"
#include "mincer.h"
#include "ai_space.h"
#include "script_engine.h"
#include "InventoryOwner.h"
#include "script_game_object.h"
#include "CharacterPhysicsSupport.h"
CTeleWhirlwind ::CTeleWhirlwind()
{
    m_owner_object = NULL;
    m_center.set(0.f, 0.f, 0.f);
    m_keep_radius = 1.f;
    m_throw_power = 100.f;
}

CTelekineticObject* CTeleWhirlwind::activate(CPhysicsShellHolder* obj, float strength, float height, u32 max_time_keep, bool rot)
{
    if (inherited::activate(obj, strength, height, max_time_keep, rot))
    {
        CTeleWhirlwindObject* o = smart_cast<CTeleWhirlwindObject*>(objects.back());
        VERIFY(o);
        o->set_throw_power(m_throw_power);
        return o;
    }
    else
        return 0;
}
void CTeleWhirlwind::clear_impacts() { m_saved_impacts.clear(); }
void CTeleWhirlwind::clear() { inherited::clear(); }

void CTeleWhirlwind::add_impact(const Fvector& dir, float val)
{
    Fvector force, point;
    force.set(dir);
    force.mul(val);
    point.set(0.f, 0.f, 0.f);
    m_saved_impacts.emplace_back(force, point, 0);
}
void CTeleWhirlwind::set_throw_power(float throw_pow) { m_throw_power = throw_pow; }

void CTeleWhirlwind::draw_out_impact(Fvector& dir, float& val)
{
    VERIFY2(m_saved_impacts.size(), "NO IMPACTS ADDED!");
    // Будет вылет, если вектор пустой, а пустым он бывает. Просто добавим проверку. Real Wolf.
    if (0 == m_saved_impacts.size())
        return;
    dir.set(m_saved_impacts[0].force);
    val = dir.magnitude();
    if (!fis_zero(val))
        dir.mul(1.f / val);
    m_saved_impacts.erase(m_saved_impacts.begin());
}

static bool RemovePred(CTelekineticObject* tele_object) { return (!tele_object->get_object() || tele_object->get_object()->getDestroy()); }

void CTeleWhirlwind::clear_notrelevant()
{
    //убрать все объеты со старыми параметрами
    objects.erase(std::remove_if(objects.begin(), objects.end(), &RemovePred), objects.end());
}

void CTeleWhirlwind::play_destroy(CTeleWhirlwindObject* obj) {}
CTeleWhirlwindObject::CTeleWhirlwindObject()
{
    m_telekinesis = 0;
    throw_power = 0.f;
}

bool CTeleWhirlwindObject::init(CTelekinesis* tele, CPhysicsShellHolder* obj, float s, float h, u32 ttk, bool rot)
{
    bool result = inherited::init(tele, obj, s, h, ttk, rot);
    m_telekinesis = static_cast<CTeleWhirlwind*>(tele);

    throw_power = strength;
    if (m_telekinesis->is_active_object(obj))
    {
        return false;
    }
    if (obj->PPhysicsShell())
    {
        obj->PPhysicsShell()->SetAirResistance(0.f, 0.f);
        obj->m_pPhysicsShell->set_ApplyByGravity(TRUE);
    }

    if (CCharacterPhysicsSupport* support = object->character_physics_support(); support && support->nlc_statue() && !object->cast_actor())
        support->nlc_statue_loosen(); // NLC 5.12j: frozen to the ground nothing would pull it

    if (object->ph_destroyable() && object->ph_destroyable()->CanDestroy())
        b_destroyable = true;
    else
        b_destroyable = false;

    return result;
}
void CTeleWhirlwindObject::raise_update()
{
    // u32 time=Device.dwTimeGlobal;
    //	if (time_raise_started + 100000 < time) release();
}

void CTeleWhirlwindObject::release()
{
    if (!object || object->getDestroy() || !object->m_pPhysicsShell || !object->m_pPhysicsShell->isActive())
        return;

    Fvector dir_inv;
    dir_inv.sub(object->Position(), m_telekinesis->Center());
    float magnitude = dir_inv.magnitude();

    // включить гравитацию
    // Fvector zer;zer.set(0,0,0);
    // object->m_pPhysicsShell->set_LinearVel(zer);
    object->m_pPhysicsShell->set_ApplyByGravity(TRUE);
    /////////////////////////////////////
    float impulse = 0.f;
    if (magnitude > 0.2f)
    {
        dir_inv.mul(1.f / magnitude);
        impulse = throw_power / magnitude / magnitude;
    }
    else
    {
        dir_inv.random_dir();
        impulse = throw_power * 100.f;
    }
    /////////////////////////////////////////////////
    bool b_destroyed = false;
    if (magnitude < 2.f * object->Radius() || m_nlc_led) // NLC: whom the zone carries round it has
    {
        b_destroyed = destroy_object(dir_inv, throw_power * 100.f);
    }

    if (!b_destroyed)
    {
        // NLC: a body that stays whole in the very middle would get a hundred times the usual shove: 14 m/s at most
        if (const CMincer* zone = smart_cast<CMincer*>(m_telekinesis->OwnerObject()); zone && !zone->nlc_tears() && b_destroyable)
            impulse = std::min(impulse, 14.f * object->m_pPhysicsShell->getMass());
        // NLC 5.28: the ragdolls of small animals weigh as much as those of big ones: a speed, not a shove, or they would drop where they are
        if (const CMincer* zone = smart_cast<CMincer*>(m_telekinesis->OwnerObject()); zone && zone->nlc_whirl_bursts() && smart_cast<CEntityAlive*>(object))
        {
            const float mass = object->m_pPhysicsShell->getMass();
            if (m_nlc_led) // off along its round, outwards and a little up: the centre hangs above it
            {
                dir_inv.y = 0.f;
                dir_inv.normalize_safe();
                dir_inv.mad(Fvector{m_nlc_vel.x, 0.f, m_nlc_vel.z}.normalize_safe(), 0.7f);
                dir_inv.y = 0.35f;
                dir_inv.normalize_safe();
                impulse = 8.f * mass;
            }
            else
                impulse = std::max(impulse, std::clamp(throw_power * 0.01f / _sqr(std::max(magnitude, 0.3f)), 4.f, 14.f) * mass);
        }
        object->m_pPhysicsShell->applyImpulse(dir_inv, impulse);
    }
    switch_state(TS_None);
}

bool CTeleWhirlwindObject::destroy_object(const Fvector dir, float val) { return m_telekinesis->nlc_tear(object, dir, val); }

bool CTeleWhirlwind::nlc_tear(CPhysicsShellHolder* object, const Fvector& dir, float val)
{
    CTeleWhirlwind* m_telekinesis = this;
    // NLC: let go because the zone or the level goes away: no burst, nothing is torn
    if (Level().is_removing_objects() || !m_telekinesis->OwnerObject() || m_telekinesis->OwnerObject()->getDestroy())
        return false;

    if (object->story_id() != INVALID_STORY_ID)
    {
        const CEntityAlive* EA = smart_cast<const CEntityAlive*>(object);
        if (!EA || EA->g_Alive()) // NLC: story corpses are torn by anomalies too
            return false;
    }

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 6.6c ): a weak zone only throws
    CMincer* zone = smart_cast<CMincer*>(m_telekinesis->OwnerObject());
    if (zone && !zone->nlc_tears())
        return false;

    CPHDestroyable* D = object->ph_destroyable();
    if (D)
    {
        if (CCharacterPhysicsSupport* support = object->character_physics_support(); support && support->nlc_statue_gone())
            return true; // NLC 5.12j: it has broken by itself just now
        // NLC: what the body carries is deleted with it: quest things fall out beside the zone first
        if (zone && !object->cast_actor() && smart_cast<CInventoryOwner*>(object))
        {
            luabind::functor<void> before;
            if (ai().script_engine().functor("sivol_anom_effects.before_tear", before))
                before(object->lua_game_object(), zone->lua_game_object());
            else
                Msg("! [tear] sivol_anom_effects.before_tear is missing, quest things in torn bodies are lost");
        }
        // NLC 5.12j: frozen through it does not bleed, it breaks
        if (CCharacterPhysicsSupport* support = object->character_physics_support(); zone && support && support->nlc_statue() && !object->cast_actor())
        {
            support->nlc_statue_pieces(Fvector(dir).mul(2.f));
            const Fvector at = object->Position();
            D->PhysicallyRemoveSelf();
            zone->nlc_torn_small(at, false);
            if (object->Local())
                object->DestroyObject();
            return true;
        }
        const bool shown = zone && zone->nlc_tear_show(object); // before the body is gone
        if (zone && READ_IF_EXISTS(pSettings, r_bool, object->cNameSect(), "nlc_torn_no_skeleton", false)) // a rat: only blood
        {
            D->PhysicallyRemoveSelf();
            zone->nlc_torn_small(object->Position());
            if (object->Local())
                object->DestroyObject();
            return true;
        }
        D->PhysicallyRemoveSelf();
        D->Destroy(m_telekinesis->OwnerObject()->ID());

        m_telekinesis->add_impact(dir, val * 10.f);

        CParticlesPlayer* PP = smart_cast<CParticlesPlayer*>(object);
        if (PP && !shown)
        {
            u16 root = (smart_cast<IKinematics*>(object->Visual()))->LL_GetBoneRoot();
            PP->StartParticles(m_telekinesis->destroing_particles(), root, Fvector().set(0, 1, 0), m_telekinesis->OwnerObject()->ID());
        }
        return true;
    }

    return false;
}

// NLC 5.12j: a frozen body takes a sudden stop for an impact and breaks
static void nlc_held(CPhysicsShellHolder* object)
{
    if (CCharacterPhysicsSupport* support = object->character_physics_support())
        support->nlc_statue_held();
}

bool CTeleWhirlwindObject::nlc_mass_center(Fvector& at, Fvector& vel) const
{
    CPhysicsShell* p = object ? object->PPhysicsShell() : nullptr;
    if (!p || !p->isActive())
        return false;
    const u16 n = p->get_ElementsNumber();
    at.set(0.f, 0.f, 0.f);
    vel.set(0.f, 0.f, 0.f);
    float mass = 0.f;
    for (u16 i = 0; i < n; ++i)
    {
        CPhysicsElement* E = p->get_ElementByStoreOrder(i);
        if (!E->isActive())
            continue;
        Fvector v;
        E->get_LinearVel(v);
        const float m = E->getMass();
        at.mad(E->mass_Center(), m);
        vel.mad(v, m);
        mass += m;
    }
    if (mass < 0.001f)
        return false;
    at.div(mass);
    vel.div(mass);
    return true;
}

// NLC: the body as a whole follows the way and turns with it, its limbs hang loose
void CTeleWhirlwindObject::nlc_raise_led()
{
    CPhysicsShell* p = get_object()->PPhysicsShell();
    const u16 n = p->get_ElementsNumber();
    Fvector at, vel;
    if (!nlc_mass_center(at, vel))
        return;
    Fvector accel;
    accel.sub(m_nlc_to, at).mul(4.f);
    if (const float l = accel.magnitude(); l > 5.f)
        accel.mul(5.f / l);
    accel.add(m_nlc_vel).sub(vel).mul(8.f).add(m_nlc_acc); // with what keeps it on its round: else it would trail behind
    if (const float l = accel.magnitude(); l > 60.f)
        accel.mul(60.f / l);
    const float g = get_object()->EffectiveGravity();
    for (u16 i = 0; i < n; ++i)
    {
        CPhysicsElement* E = p->get_ElementByStoreOrder(i);
        if (!E->isActive())
            continue;
        Fvector v, r, f;
        E->get_LinearVel(v);
        r.sub(E->mass_Center(), at);
        f.set(vel.x - r.z * m_nlc_spin, vel.y, vel.z + r.x * m_nlc_spin).sub(v).mul(2.f).add(accel);
        const float m = E->getMass();
        E->applyForce(f.x * m, (f.y + g) * m, f.z * m);
    }
}

void CTeleWhirlwindObject::raise(float step)
{
    CPhysicsShell* p = get_object()->PPhysicsShell();

    if (!p || !p->isActive())
        return;
    else
    {
        p->SetAirResistance(0.f, 0.f);
        p->set_ApplyByGravity(TRUE);
    }
    if (m_nlc_led)
    {
        p->Enable();
        nlc_raise_led();
        return;
    }
    u16 element_number = p->get_ElementsNumber();
    Fvector center = m_telekinesis->Center();
    CPhysicsElement* maxE = p->get_ElementByStoreOrder(0);
    for (u16 element = 0; element < element_number; ++element)
    {
        float k = strength; // 600.f;
        float predict_v_eps = 0.1f;
        float mag_eps = .01f;

        CPhysicsElement* E = p->get_ElementByStoreOrder(element);
        if (maxE->getMass() < E->getMass())
            maxE = E;
        if (!E->isActive())
            continue;
        Fvector pos = E->mass_Center();

        Fvector diff;
        diff.sub(center, pos);
        float mag = _sqrt(diff.x * diff.x + diff.z * diff.z);
        Fvector lc;
        lc.set(center);
        if (mag > 1.f)
        {
            // NLC: the further aside, the lower the aim: a share of the height above the zone. It was a share of the world
            // height, so on low maps things were aimed far above the centre and on high maps into the ground
            const float base = m_telekinesis->OwnerObject()->Position().y;
            lc.y = base + (center.y - base) / mag;
        }
        diff.sub(lc, pos);
        mag = diff.magnitude();
        float accel = std::max(k / mag / mag / mag, m_telekinesis->nlc_pull_min()); //*E->getMass()
        Fvector dir;
        if (mag < mag_eps)
        {
            accel = 0.f;
            // Fvector zer;zer.set(0,0,0);
            // E->set_LinearVel(zer);
            dir.random_dir();
        }
        else
        {
            dir.set(diff);
            dir.mul(1.f / mag);
        }
        Fvector vel;
        E->get_LinearVel(vel);
        float delta_v = accel * fixed_step;
        Fvector delta_vel;
        delta_vel.set(dir);
        delta_vel.mul(delta_v);
        Fvector predict_vel;
        predict_vel.add(vel, delta_vel);
        Fvector delta_pos;
        delta_pos.set(predict_vel);
        delta_pos.mul(fixed_step);
        Fvector predict_pos;
        predict_pos.add(pos, delta_pos);

        Fvector predict_diff;
        predict_diff.sub(lc, predict_pos);
        float predict_mag = predict_diff.magnitude();
        float predict_v = predict_vel.magnitude();

        Fvector force;
        force.set(dir);
        if (predict_mag > mag && predict_vel.dotproduct(dir) > 0.f && predict_v > predict_v_eps)
        {
            Fvector motion_dir;
            motion_dir.set(predict_vel);
            motion_dir.mul(1.f / predict_v);
            float needed_d = diff.dotproduct(motion_dir);
            Fvector needed_diff;
            needed_diff.set(motion_dir);
            needed_diff.mul(needed_d);
            Fvector nearest_p;
            nearest_p.add(pos, needed_diff); //
            Fvector needed_vel;
            needed_vel.set(needed_diff);
            needed_vel.mul(1.f / fixed_step);
            force.sub(needed_vel, vel);
            force.mul(E->getMass() / fixed_step);
        }
        else
        {
            force.mul(accel * E->getMass());
            force.mad(vel, -m_telekinesis->nlc_pull_drag() * E->getMass());
        }

        E->applyForce(force.x, force.y + get_object()->EffectiveGravity() * E->getMass(), force.z);
    }
    Fvector dist;
    dist.sub(center, maxE->mass_Center());
    if (dist.magnitude() < m_telekinesis->keep_radius() && b_destroyable)
    {
        p->setTorque(Fvector().set(0, 0, 0));
        p->setForce(Fvector().set(0, 0, 0));
        p->set_LinearVel(Fvector().set(0, 0, 0));
        p->set_AngularVel(Fvector().set(0, 0, 0));
        nlc_held(get_object());
        switch_state(TS_Keep);
    }
}

void CTeleWhirlwindObject::keep()
{
    CPhysicsShell* p = get_object()->PPhysicsShell();
    if (!p || !p->isActive())
        return;
    else
    {
        p->SetAirResistance(0.f, 0.f);
        p->set_ApplyByGravity(FALSE);
    }

    u16 element_number = p->get_ElementsNumber();
    Fvector center = m_telekinesis->Center();

    CPhysicsElement* maxE = p->get_ElementByStoreOrder(0);
    for (u16 element = 0; element < element_number; ++element)
    {
        CPhysicsElement* E = p->get_ElementByStoreOrder(element);
        if (maxE->getMass() < E->getMass())
            maxE = E;
        Fvector dir;
        dir.sub(center, E->mass_Center());
        dir.normalize_safe();
        Fvector vel;
        E->get_LinearVel(vel);
        float force = dir.dotproduct(vel) * E->getMass() / 2.f;
        if (force < 0.f)
        {
            dir.mul(force);
        }
    }

    maxE->setTorque(Fvector().set(0, 500.f, 0));

    Fvector dist;
    dist.sub(center, maxE->mass_Center());
    if (dist.magnitude() > m_telekinesis->keep_radius() * 1.5f)
    {
        p->setTorque(Fvector().set(0, 0, 0));
        p->setForce(Fvector().set(0, 0, 0));
        p->set_LinearVel(Fvector().set(0, 0, 0));
        p->set_AngularVel(Fvector().set(0, 0, 0));
        p->set_ApplyByGravity(TRUE);
        nlc_held(get_object());
        switch_state(TS_Raise);
    }
}
void CTeleWhirlwindObject::fire(const Fvector& target)
{
    // inherited::fire(target);
}
void CTeleWhirlwindObject::fire(const Fvector& target, float power)
{
    // inherited:: fire(target,power);
}

void CTeleWhirlwindObject::set_throw_power(float throw_pow) { throw_power = throw_pow; }
void CTeleWhirlwindObject::switch_state(ETelekineticState new_state) { inherited::switch_state(new_state); }

bool CTeleWhirlwindObject::can_activate(CPhysicsShellHolder* obj) { return (obj != NULL); }
