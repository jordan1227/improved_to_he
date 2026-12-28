#pragma once
#include "missile.h"
#include "explosive.h"
#include "..\xr_3da\feel_touch.h"

#define SND_RIC_COUNT 5

class CGrenade : public CMissile, public CExplosive
{
    typedef CMissile inherited;

public:
    CGrenade();
    virtual ~CGrenade();

    virtual void Load(LPCSTR section);

    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Destroy();
    virtual void net_Relcase(CObject* O);

    virtual void OnH_B_Independent(bool just_before_destroy);
    virtual void OnH_A_Independent();
    virtual void OnH_A_Chield();

    virtual void OnEvent(NET_Packet& P, u16 type);

    virtual void OnAnimationEnd(u32 state);
    virtual void UpdateCL();

    virtual void Throw();
    virtual void Destroy();

    virtual bool Action(s32 cmd, u32 flags);
    virtual bool Useful() const;
    virtual void State(u32 state, u32 oldState);

    virtual void OnH_B_Chield() { inherited::OnH_B_Chield(); }

    virtual void Hit(SHit* pHDS);
    bool nlc_detonate(u16 who) override;

    void PutNextToSlot();
    void nlc_finish_thrown(); // NLC: the eThrowEnd cleanup, also used for an interrupted throw
    void nlc_snatch_arm(u16 initiator); // NLC burer snatch: the pin of a dropped grenade is pulled (sound, fuse)
    bool nlc_set_off(LPCSTR by); // NLC: a lit one, at once; the blame stays with who threw it. false: not lit
    void nlc_bullet_detonate(u16 shooter); // NLC: a bullet passed within nlc_bullet_detonate_radius (Level_Bullet_Manager)

    virtual void Deactivate(bool = false);
    virtual void GetBriefInfo(xr_string& str_name, xr_string& icon_sect_name, xr_string& str_count);
    virtual bool StopSprintOnFire() { return false; }

    virtual bool CanTake() const override;

protected:
    HUD_SOUND sndCheckout;
    ESoundTypes m_eSoundCheckout;
    virtual size_t GetWeaponTypeForCollision() const override { return Knife_and_other; }

private:
    void TrySwitchGrenade(CGrenade* grenade = nullptr);
    float m_grenade_detonation_threshold_hit{};
    bool m_nlc_detonate_by_bullet{true}; // NLC: a bullet detonates a parentless grenade
    float m_nlc_detonation_explosion_hit{5.f}; // NLC: explosion hit power that detonates a parentless grenade
    float m_nlc_bullet_radius_held{0.12f}; // the same while a burer holds it
    float m_nlc_bullet_radius{0.12f}; // NLC: m, a bullet passing this close to an armed thrown grenade detonates it
    bool m_nlc_fuse_registered{};
    void nlc_fuse_register(bool on);
    bool m_thrown{};

protected:
    virtual void UpdateXForm() { CMissile::UpdateXForm(); };

public:
    virtual BOOL UsedAI_Locations();
    virtual CExplosive* cast_explosive() { return this; }
    virtual CMissile* cast_missile() { return this; }
    virtual CHudItem* cast_hud_item() { return this; }
    virtual CGameObject* cast_game_object() { return this; }
    virtual IDamageSource* cast_IDamageSource() { return CExplosive::cast_IDamageSource(); }

    using destroy_callback = fastdelegate::FastDelegate<void(CGrenade*)>;
    void set_destroy_callback(destroy_callback callback) { m_destroy_callback = callback; }

private:
    destroy_callback m_destroy_callback;
};
