//////////////////////////////////////////////////////////////////////
// ExplosiveRocket.cpp:	ракета, которой стреляет RocketLauncher
//						взрывается при столкновении
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"

#include "ExplosiveRocket.h"
#include "xrserver_objects_alife_items.h"
#include "level.h"
#include "ai_object_location.h"
#include "actor.h"
#include "Level_Bullet_Manager.h"
#include "ai/monsters/burer/burer.h"
#include "ai/monsters/poltergeist/poltergeist_shell.h" // NLC

CExplosiveRocket::CExplosiveRocket() {}

CExplosiveRocket::~CExplosiveRocket() {}

DLL_Pure* CExplosiveRocket::_construct()
{
    CCustomRocket::_construct();
    CInventoryItem::_construct();
    return (this);
}

void CExplosiveRocket::Load(LPCSTR section)
{
    inherited::Load(section);
    CInventoryItem::Load(section);
    CExplosive::Load(section);
    m_safe_dist_to_explode = READ_IF_EXISTS(pSettings, r_float, section, "safe_dist_to_explode", 0);
    m_nlc_detonate_by_bullet = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_detonate_by_bullet", true);
    m_nlc_detonation_explosion_hit = READ_IF_EXISTS(pSettings, r_float, section, "nlc_detonation_explosion_hit", 5.f);
    m_nlc_bullet_radius = READ_IF_EXISTS(pSettings, r_float, section, "nlc_bullet_detonate_radius", 0.12f);
    m_nlc_bullet_radius_held = READ_IF_EXISTS(pSettings, r_float, section, "nlc_bullet_detonate_radius_held", _max(m_nlc_bullet_radius, 0.25f));
}

// NLC: launched, out of the launcher, not exploding yet
bool CExplosiveRocket::nlc_can_detonate() const
{
    // not in the face of the one who fires it; a round a burer caught or fired from a held gun has an owner id
    if (m_nlc_owner_id == u16(-1) && m_LaunchXForm.c.distance_to_sqr(Position()) < 5.f * 5.f)
        return false;
    return nlc_in_flight() && m_bLaunched && !m_contact.contact && !H_Parent() && !getDestroy() && CExplosive::Useful();
}

void CExplosiveRocket::nlc_fuse_register(bool on)
{
    if (on)
    {
        Fvector C;
        Center(C);
        CBulletManager::nlc_fuse_set(ID(), C, m_nlc_tele_held ? m_nlc_bullet_radius_held : m_nlc_bullet_radius);
        m_nlc_fuse_registered = true;
    }
    else if (m_nlc_fuse_registered)
    {
        CBulletManager::nlc_fuse_remove(ID());
        m_nlc_fuse_registered = false;
    }
}

void CExplosiveRocket::nlc_detonate(CObject* who, LPCSTR by, const Fvector* at)
{
    nlc_fuse_register(false);
    const bool held = m_nlc_tele_held;
    m_nlc_tele_held = false;
    CBurer::nlc_round_lost(this);
    if (who)
        CExplosive::SetCurrentParentID(CExplosive::nlc_blame(who));
    Msg("~ [round] %s [%d]%s detonated by %s from [%s]", cNameSect().c_str(), ID(), held ? " (burer-held)" : "", by, who ? who->cName().c_str() : "?");
    // as a contact does, without the safe distance to the owner
    const Fvector pos = at ? *at : Position(), up = Fvector().set(0.f, 1.f, 0.f);
    CExplosive::GenExplodeEvent(pos, up);
    inherited::Contact(pos, up);
}

bool CExplosiveRocket::nlc_set_off(LPCSTR by)
{
    if (!nlc_can_detonate())
        return false;
    nlc_detonate(nullptr, by);
    return true;
}

void CExplosiveRocket::nlc_bullet_detonate(u16 shooter)
{
    if (m_nlc_detonate_by_bullet && !nlc_own_bullet(shooter) && nlc_can_detonate())
        nlc_detonate(Level().Objects.net_Find(shooter), "a bullet passing by");
}

void CExplosiveRocket::Hit(SHit* pHDS)
{
    const bool by_bullet = m_nlc_detonate_by_bullet && ALife::eHitTypeFireWound == pHDS->hit_type && !(pHDS->who && nlc_own_bullet(pHDS->who->ID()));
    const bool by_blast = ALife::eHitTypeExplosion == pHDS->hit_type && pHDS->damage() >= m_nlc_detonation_explosion_hit;
    if ((by_bullet || by_blast) && nlc_can_detonate())
        nlc_detonate(pHDS->who, by_bullet ? "a bullet" : "an explosion");
    inherited::Hit(pHDS);
}

BOOL CExplosiveRocket::net_Spawn(CSE_Abstract* DC)
{
    BOOL result = inherited::net_Spawn(DC);
    result = result && CInventoryItem::net_Spawn(DC);
    Fvector box;
    BoundingBox().getsize(box);
    float max_size = _max(_max(box.x, box.y), box.z);
    box.set(max_size, max_size, max_size);
    box.mul(3.f);
    CExplosive::SetExplosionSize(box);
    u32 lit;
    m_nlc_lit = sscanf_s(cName().c_str(), "nlc_lit_%u", &lit) == 1 ? u16(lit) : u16(-1); // NLC
    return result;
}

void CExplosiveRocket::Contact(const Fvector& pos, const Fvector& normal)
{
    if (eCollide == m_eState)
        return;

    bool safe_to_explode = true;
    if (m_bLaunched)
    {
        if (m_pOwner)
        {
            float dist = m_pOwner->Position().distance_to(pos);
            if (dist < m_safe_dist_to_explode)
            {
                safe_to_explode = false;
                CActor* pActor = smart_cast<CActor*>(m_pOwner);
                if (pActor)
                {
                    u32 lvid = UsedAI_Locations() ? ai_location().level_vertex_id() : ai().level_graph().nearest_vertex_id(pos);
                    CSE_Abstract* object = Level().spawn_item(real_grenade_name.c_str(), pos, lvid, 0xffff, true);

                    CSE_ALifeItemAmmo* ammo = smart_cast<CSE_ALifeItemAmmo*>(object);
                    ammo->m_boxSize = 1;

                    NET_Packet P;
                    object->Spawn_Write(P, TRUE);
                    Level().Send(P, net_flags(TRUE));
                    F_entity_Destroy(object);
                }
                DestroyObject();
            }
        }
        if (safe_to_explode)
            CExplosive::GenExplodeEvent(pos, normal);
    }

    inherited::Contact(pos, normal);
}

void CExplosiveRocket::net_Destroy()
{
    nlc_fuse_register(false); // NLC
    CInventoryItem::net_Destroy();
    CExplosive::net_Destroy();
    inherited::net_Destroy();
}

void CExplosiveRocket::OnH_A_Independent() { inherited::OnH_A_Independent(); }

void CExplosiveRocket::OnH_B_Independent(bool just_before_destroy)
{
    CInventoryItem::OnH_B_Independent(just_before_destroy);
    inherited::OnH_B_Independent(just_before_destroy);
}

void CExplosiveRocket::UpdateCL()
{
    if (m_nlc_lit != u16(-1) && !H_Parent() && !getDestroy())
    {
        CObject* zone = Level().Objects.net_Find(m_nlc_lit);
        m_nlc_lit = u16(-1);
        nlc_detonate(zone, "an anomaly");
    }
    if (eCollide == m_eState)
    {
        CExplosive::UpdateCL();
        inherited::UpdateCL();
    }
    else
        inherited::UpdateCL();
    // NLC: the stones of an electric poltergeist are no physics objects: it bursts on the one it would fly through until the next frame
    if (nlc_can_detonate())
    {
        Fvector to, at;
        PHGetLinearVell(to);
        to.mul(std::min(Device.fTimeDelta, 0.05f) * 1.5f).add(Position());
        if (nlc_polter::stone_in_way(Position(), to, at))
            nlc_detonate(nullptr, "a stone of a poltergeist", &at);
    }
    nlc_fuse_register(m_nlc_detonate_by_bullet && nlc_can_detonate()); // NLC
}

void CExplosiveRocket::OnEvent(NET_Packet& P, u16 type)
{
    CExplosive::OnEvent(P, type);
    inherited::OnEvent(P, type);
}

#ifdef DEBUG
void CExplosiveRocket::OnRender() { inherited::OnRender(); }
#endif

void CExplosiveRocket::reinit()
{
    inherited::reinit();
    CInventoryItem::reinit();
}

void CExplosiveRocket::reload(LPCSTR section)
{
    inherited::reload(section);
    CInventoryItem::reload(section);
}

void CExplosiveRocket::activate_physic_shell() { inherited::activate_physic_shell(); }

void CExplosiveRocket::on_activate_physic_shell() { CCustomRocket::activate_physic_shell(); }

void CExplosiveRocket::setup_physic_shell() { inherited::setup_physic_shell(); }

void CExplosiveRocket::create_physic_shell() { inherited::create_physic_shell(); }

bool CExplosiveRocket::Useful() const { return (inherited::Useful()); }
void CExplosiveRocket::net_Relcase(CObject* O)
{
    // NLC: a caught (burer) or puppet-launched (gun) round keeps a raw owner; Contact dereferenced it after it was gone
    if (m_pOwner && m_pOwner == O)
    {
        m_pOwner = nullptr;
        m_nlc_owner_id = u16(-1);
    }
    CExplosive::net_Relcase(O);
    inherited::net_Relcase(O);
}