//////////////////////////////////////////////////////////////////////
// ExplosiveRocket.h:	ракета, которой стреляет RocketLauncher
//						взрывается при столкновении
//////////////////////////////////////////////////////////////////////

#pragma once

#include "CustomRocket.h"
#include "Explosive.h"
#include "inventory_item.h"

class CExplosiveRocket : public CCustomRocket, public CInventoryItem, public CExplosive
{
private:
    typedef CCustomRocket inherited;
    friend CRocketLauncher;

public:
    CExplosiveRocket(void);
    virtual ~CExplosiveRocket(void);
    virtual DLL_Pure* _construct();

public:
    // NLC burer: a returned / puppet-launched round explodes on any contact (no owner safe distance)
    void nlc_clear_safe_dist() { m_safe_dist_to_explode = 0.f; }
    virtual CExplosive* cast_explosive() { return this; }
    virtual CInventoryItem* cast_inventory_item() { return this; }
    virtual CAttachableItem* cast_attachable_item() { return this; }
    virtual CWeapon* cast_weapon() { return NULL; }
    virtual CGameObject* cast_game_object() { return this; }
    virtual IDamageSource* cast_IDamageSource() { return CExplosive::cast_IDamageSource(); }
    virtual void on_activate_physic_shell();

public:
    virtual void Load(LPCSTR section);
    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Destroy();
    virtual void net_Relcase(CObject* O);
    virtual void OnH_A_Independent();
    virtual void OnH_B_Independent(bool just_before_destroy);
    virtual void UpdateCL();

    virtual void Contact(const Fvector& pos, const Fvector& normal);

    virtual void OnEvent(NET_Packet& P, u16 type);

    virtual void Hit(SHit* pHDS);
    bool nlc_set_off(LPCSTR by); // NLC: at once, the blame stays with who fired it. false: it is not in flight
    void nlc_bullet_detonate(u16 shooter); // NLC: a bullet passed within nlc_bullet_detonate_radius (Level_Bullet_Manager)

public:
    virtual BOOL UsedAI_Locations() { return inherited::UsedAI_Locations(); }
    virtual void net_Export(CSE_Abstract* E) { inherited::net_Export(E); }

    virtual void save(NET_Packet& output_packet) { inherited::save(output_packet); }
    virtual void load(IReader& input_packet) { inherited::load(input_packet); }
    virtual BOOL net_SaveRelevant() { return inherited::net_SaveRelevant(); }

    virtual void OnH_A_Chield() { inherited::OnH_A_Chield(); }
    virtual void OnH_B_Chield() { inherited::OnH_B_Chield(); }
    virtual void renderable_Render(u32 context_id, IRenderable* root) override { inherited::renderable_Render(context_id, root); }
#ifdef DEBUG
    virtual void OnRender();
#endif
    virtual void reinit();
    virtual void reload(LPCSTR section);
    virtual void activate_physic_shell();
    virtual void setup_physic_shell();
    virtual void create_physic_shell();

public:
    virtual bool Useful() const;

private:
    // NLC (docs/BURER_REDESIGN.md 8.28): a launched round in the air or held by a burer goes off like a grenade (CGrenade)
    bool m_nlc_detonate_by_bullet{true};
    float m_nlc_detonation_explosion_hit{5.f};
    float m_nlc_bullet_radius{0.12f}, m_nlc_bullet_radius_held{0.25f};
    bool m_nlc_fuse_registered{};
    bool nlc_can_detonate() const;
    bool nlc_own_bullet(u16 shooter) const { return m_pOwner && m_pOwner->ID() == shooter; }
    void nlc_fuse_register(bool on);
    void nlc_detonate(CObject* who, LPCSTR by, const Fvector* at = nullptr);
    u16 m_nlc_lit{u16(-1)}; // the anomaly that sets it off as soon as it is there ( docs/ANOMALY_VISUALS_DESIGN.md 5.21 D )

protected:
    float m_safe_dist_to_explode;
    shared_str real_grenade_name;

public:
    void SetRealGrenadeName(shared_str name) { real_grenade_name = name; };
};