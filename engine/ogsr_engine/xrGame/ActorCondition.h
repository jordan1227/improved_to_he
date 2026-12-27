// ActorCondition.h: класс состояния игрока
//

#pragma once

#include "EntityCondition.h"
#include "actor_defs.h"
#include "..\xr_3da\feel_touch.h"

template <typename _return_type>
class CScriptCallbackEx;

class CActor;
class CActorBodyHealth; // NLC
class CCustomOutfit; // NLC

class CActorCondition : public CEntityCondition
{
    friend class CScriptActor;
    friend class CActorBodyHealth; // NLC

public:
    typedef CEntityCondition inherited;
    enum
    {
        eCriticalPowerReached = (1 << 0),
        eCriticalMaxPowerReached = (1 << 1),
        eCriticalBleedingSpeed = (1 << 2),
        eCriticalSatietyReached = (1 << 3),
        eCriticalRadiationReached = (1 << 4),
        eWeaponJammedReached = (1 << 5),
        ePhyHealthMinReached = (1 << 6),
        eCantWalkWeight = (1 << 7),

        eLimping = (1 << 8),
        eCantWalk = (1 << 9),
        eCantSprint = (1 << 10),

        eCriticalThirstReached = (1 << 11),
    };
    Flags16 m_condition_flags;

private:
    CActor* m_object;
    CActorBodyHealth* m_body{}; // NLC
    void UpdateTutorialThresholds();
    void UpdateSatiety();
    void UpdateThirst();

public:
    CActorCondition(CActor* object);
    virtual ~CActorCondition(void);

    virtual void LoadCondition(LPCSTR section);
    virtual void reinit();

    CActorBodyHealth& body() const { return *m_body; } // NLC

    // NLC: the last hit on the actor, for scripts (crit system, hit fx, hit log).
    // docs/damage_model/DESIGN_actor_damage_model.md A2. raw = power after belt artefacts, post = after the
    // outfit, dealt = health lost (before the body-part split), k_eff/armour = bullet model values.
    struct SNlcLastHit
    {
        u32 time{};
        u32 type{u32(-1)};
        s16 bone{-1};
        float raw{};
        float post{};
        float dealt{};
        float injury{}; // NLC: health loss before the single-pool limb scale (crit injury charge)
        float k_eff{1.f};
        float armour{};
        bool bullet_model{};
        bool guarded{};
        shared_str zone_profile; // NLC: actor_hit_profile section of an anomaly hit ("" otherwise)
    };
    const SNlcLastHit& nlc_last_hit() const { return m_nlc_last_hit; }
    float nlc_power_v() const { return m_fV_Power - m_fStandPower + m_fV_SatietyPower; } // NLC: stamina regeneration standing still, per game second (stand_power < 0 restores)
    // NLC: share of a bullet (power, ap) the worn outfit absorbs on a bone, -1 without the bullet model
    // (inventory hover, DESIGN_recovery_and_body_status.md 35); no wear, the last-hit record is kept
    float nlc_bullet_absorb(u16 bone, float power, float ap);
    // NLC: head protection of the worn mask (A6, set by vergas_masks): coverage 0..1 and armour
    void nlc_set_head_cover(float cov, float armour)
    {
        m_nlc_head_cov = cov;
        m_nlc_head_armour = armour;
    }
    float nlc_head_cover() const { return m_nlc_head_cov; }
    float nlc_head_armour() const { return m_nlc_head_armour; }
    // NLC: acid that works all the time ( docs/ANOMALY_VISUALS_DESIGN.md 5.11b ): health directly, from the whole body as bleeding does, and a wound on the bone.
    // No hit: he is not stopped, no script hears of it. suit: what wears the suit; belt: what the artifacts let through. Returns the health lost
    float nlc_acid_dose(CObject* who, float burn, float wound, float suit, float belt, u16 bone, float& wounds);
    void nlc_psy_dose(CObject* who, float dose); // NLC: psy health without a hit, through the suit and the difficulty
    // NLC: god mode: fill the last-hit record without changing anything (hit_scale from the damage table)
    void nlc_dry_hit(SHit* pHDS, float hit_scale);

    // NLC: god-mode time-to-kill estimate (docs/damage_model/DESIGN_npc_accuracy_and_leg_hits.md 10c). The dry hits go
    // to a copy of the body health (the single pool when body health is off); a run starts at the first dry hit after
    // nlc_sim_idle_ms without one, or after nlc_sim_reset(). Hits only: bleeding and regeneration are not applied.
    struct SNlcSim
    {
        u32 start{};
        u32 last{};
        u32 hits{};
        s32 dead_ms{-1}; // ms from the run start to the first death, -1 alive
        u32 dead_hits{};
        u8 dead_part{0xFE}; // body_part of the death (all = average / pool), none while alive
        float pool{};
    };
    const SNlcSim& nlc_sim() const { return m_nlc_sim; }
    float nlc_sim_part(u8 part) const; // white + green of the sim body (all = average)
    void nlc_sim_reset() { m_nlc_sim_pending_reset = true; }

private:
    float nlc_pool_limb_scale(SHit* pHDS); // NLC: design A, single pool only
    bool nlc_bullet_bone(SHit* pHDS, Fvector2& v); // NLC: [nlc_actor_bullet_bones] line of the hit bone (bullets only)
    void nlc_sim_hit(SHit* pHDS, float dealt);
    CActorBodyHealth* m_nlc_sim_body{}; // NLC
    SNlcSim m_nlc_sim; // NLC
    bool m_nlc_sim_pending_reset{true}; // NLC
    SNlcLastHit m_nlc_last_hit; // NLC
    float m_nlc_head_cov{}; // NLC
    float m_nlc_head_armour{}; // NLC
    u16 m_nlc_hit_weapon{}; // NLC: weapon of the hit being processed (ammo nlc_blunt_k)
    bool m_nlc_dry{}; // NLC: nlc_dry_hit running, no outfit wear
    float nlc_bullet_outfit(float hit_power, s16 element, float AP, CCustomOutfit* outfit); // NLC
    float OverweightRamp(float weight, float ramp_kg) const; // NLC: weight = share of the carry limit
    float OverweightJumpK(float weight) const; // NLC

protected:
    virtual float HitOutfitEffect(float hit_power, ALife::EHitType hit_type, s16 element, float AP) override; // NLC

public:
    virtual CWound* ConditionHit(SHit* pHDS);
    virtual void UpdateCondition();
    virtual bool NlcHealNeverRaises() const override { return true; } // NLC: EntityCondition.h CNlcBleedHeal

    virtual void ChangeAlcohol(float value);
    virtual void ChangeSatiety(float value);
    virtual void ChangeThirst(float value);

    // хромание при потере сил и здоровья
    virtual bool IsLimping();
    virtual bool IsCantWalk();
    virtual bool IsCantWalkWeight();
    virtual bool IsCantSprint();
    virtual bool IsCantJump(float weight);

    void PowerHit(float power, bool apply_outfit);
    virtual void UpdatePower();

    void ConditionJump(float weight);
    void ConditionWalk(float weight, bool accel, bool sprint);
    void ConditionStand(float weight);

    float GetAlcohol() { return m_fAlcohol; }
    float GetPsy() { return 1.0f - GetPsyHealth(); }
    float GetSatiety() { return m_fSatiety; }
    float GetThirst() { return m_fThirst; }
    void SetMaxWalkWeight(float _weight) { m_MaxWalkWeight = _weight; }
    bool getForceNextJam() { return m_forceNextJam; }
    void setForceNextJam(bool val) { m_forceNextJam = val; }

    void AffectDamage_InjuriousMaterialAndMonstersInfluence();
    float GetInjuriousMaterialDamage();

public:
    IC CActor& object() const
    {
        VERIFY(m_object);
        return (*m_object);
    }
    virtual void save(NET_Packet& output_packet);
    virtual void load(IReader& input_packet);
    float m_MaxWalkWeight;
    bool m_forceNextJam{};

    bool DisableSprint(SHit* pHDS);
    float HitSlowmo(SHit* pHDS);

protected:
    float m_fAlcohol;
    float m_fV_Alcohol;
    //--
    float m_fSatiety;
    float m_fSatietyLightLimit;
    float m_fSatietyCriticalLimit;
    float m_fV_Satiety;
    float m_fV_SatietyPower;
    float m_fV_SatietyHealth;
    //--

    float m_fThirst;
    float m_fThirstLightLimit;
    float m_fThirstCriticalLimit;
    float m_fV_Thirst;
    float m_fV_ThirstPower;
    float m_fV_ThirstHealth;

    float m_gamedata_flag{};
    float m_gamedata_flag_tmp{};

    float m_fPowerLeakSpeed;
    float m_fV_Power;

    float m_fJumpPower;
    float m_fStandPower;
    float m_fWalkPower;
    float m_fJumpWeightPower;
    float m_fWalkWeightPower;
    float m_fOverweightWalkK;
    float m_fOverweightJumpK;
    float m_fAccelK;
    float m_fSprintK;
    float m_fWalkRegenK; // NLC: share of stand_power regen kept while walking (not accelerated)
    float m_fWalkRegenFadeKg; // NLC: kg over max carry at which that regen is gone (0 = at once)
    float m_fOverweightJumpRampKg; // NLC: kg over max carry at which overweight_jump_k is fully applied (0 = at once)
    u32 m_SprintKeepHitMask; // NLC: hit types (bit 1 << ALife::EHitType) that do not break a sprint; set by scripts (sivol_glassbeads)
    float g_up_speed_k;

    bool m_bJumpRequirePower;

    float m_f_time_affected;

    //порог силы и здоровья меньше которого актер начинает хромать
    float m_fLimpingPowerBegin;
    float m_fLimpingPowerEnd;
    float m_fCantWalkPowerBegin;
    float m_fCantWalkPowerEnd;

    float m_fCantSprintPowerBegin;
    float m_fCantSprintPowerEnd;

    float m_fLimpingHealthBegin;
    float m_fLimpingHealthEnd;

protected:
    Feel::Touch* monsters_feel_touch;
    float monsters_aura_radius;

public:
    void net_Relcase(CObject* O);
    void set_monsters_aura_radius(float r)
    {
        if (r > monsters_aura_radius)
            monsters_aura_radius = r;
    };
};
