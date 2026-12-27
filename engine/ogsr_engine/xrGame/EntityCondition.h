#pragma once

class CWound;
class NET_Packet;
class CEntityAlive;
class CLevel;

#include "hit_immunity.h"
#include "Hit.h"
#include "Level.h"

class CEntityCondition;
class CEntityConditionSimple
{
    float m_fHealth;
    float m_fHealthMax;

public:
    CEntityConditionSimple();
    virtual ~CEntityConditionSimple();

    IC float GetHealth() const { return m_fHealth; }
    IC float GetMaxHealth() const { return m_fHealthMax; }
    IC float& health() { return m_fHealth; }
    IC float& max_health() { return m_fHealthMax; }

    virtual CEntityCondition* cast_entity_condition() { return NULL; }
};

class CEntityCondition : public CEntityConditionSimple, public CHitImmunity
{
    friend class CActorBodyHealth; // NLC

private:
    bool m_use_limping_state;
    CEntityAlive* m_object;

public:
    CEntityCondition(CEntityAlive* object);
    virtual ~CEntityCondition(void);

    virtual void LoadCondition(LPCSTR section);
    virtual void remove_links(const CObject* object);

    virtual void save(NET_Packet& output_packet);
    virtual void load(IReader& input_packet);

    IC float GetPower() const { return m_fPower; }
    IC float GetRadiation() const { return m_fRadiation; }
    IC float GetPsyHealth() const { return m_fPsyHealth; }
    IC float GetEntityMorale() const { return m_fEntityMorale; }
    virtual float GetAlcohol() { return 0.f; }
    virtual float GetSatiety() { return 0.f; }
    virtual float GetThirst() { return 0.f; }

    IC float GetHealthLost() const { return m_fHealthLost; }

    void ChangeHealth(float value);
    float nlc_pending_health() const { return m_fDeltaHealth; } // changes that count from the next UpdateCondition on
    void ChangePower(float value);
    void ChangeRadiation(float value);
    void ChangePsyHealth(float value);
    virtual void ChangeSatiety(float value){};
    virtual void ChangeAlcohol(float value){};
    virtual void ChangeThirst(float value){};

    IC void SetMaxPower(float val)
    {
        m_fPowerMax = val;
        clamp(m_fPowerMax, 0.1f, 1.0f);
    };
    IC float GetMaxPower() const { return m_fPowerMax; };

    void ChangeBleeding(float percent);

    // NLC: healing never raises bleeding. wound_model 1 bleeds by the average wound size, so closing the small
    // wounds could raise it. While a guard lives, wounds heal as before; when the outermost guard ends and the
    // average of the open wounds is higher than at its start, the open wounds shrink to bring it back.
    // Only where NlcHealNeverRaises() is true (the player). New hits are not guarded.
    class CNlcBleedHeal
    {
    public:
        CNlcBleedHeal(CEntityCondition& condition, bool healing);
        ~CNlcBleedHeal();
        CNlcBleedHeal(const CNlcBleedHeal&) = delete;
        CNlcBleedHeal& operator=(const CNlcBleedHeal&) = delete;

    private:
        CEntityCondition* m_condition{};
    };
    virtual bool NlcHealNeverRaises() const { return false; }
    float NlcOpenWoundsBleeding(); // average over the wounds still open (closed ones wait for UpdateWounds)

    void ChangeEntityMorale(float value);

    virtual CWound* ConditionHit(SHit* pHDS);
    // NLC: health share of a hit type (burer shield strain counts the health a blocked hit would have cost)
    float nlc_health_hit_part(ALife::EHitType type) const { return m_fHealthHitPart[type]; }
    void nlc_blame(CObject* who); // harm without a hit follows: who has done it
    void nlc_no_wound(bool on) { m_nlc_no_wound = on; } // the next ConditionHit adds none
    //обновления состояния с течением времени
    virtual void UpdateCondition();
    void UpdateWounds();
    void UpdateConditionTime();
    IC void SetConditionDeltaTime(float DeltaTime) { m_fDeltaTime = DeltaTime; };

    virtual void UpdatePower();

    //скорость потери крови из всех открытых ран
    float BleedingSpeed();

    CObject* GetWhoHitLastTime() { return m_pWho; }
    u16 GetWhoHitLastTimeID() { return m_iWhoID; }

    CWound* AddWound(float hit_power, ALife::EHitType hit_type, u16 element);

    IC void SetCanBeHarmedState(bool CanBeHarmed) { m_bCanBeHarmed = CanBeHarmed; }
    IC bool CanBeHarmed() const { return m_bCanBeHarmed; };

    void ClearWounds();

protected:
    void UpdateHealth();
    void NlcCloseWounds(float percent); // NLC: ChangeBleeding without the never-raise guard, for natural closing
    void UpdateSatiety(float k = 1.0f);
    void UpdateRadiation(float k = 1.0f);
    void UpdatePsyHealth(float k = 1.0f);

    void UpdateEntityMorale();

    //изменение силы хита в зависимости от надетого костюма
    //(только для InventoryOwner)
    virtual float HitOutfitEffect(float hit_power, ALife::EHitType hit_type, s16 element, float AP); // NLC: virtual (actor bullet model)
    //изменение потери сил в зависимости от надетого костюма
    float HitPowerEffect(float power_loss);

    //для подсчета состояния открытых ран,
    //запоминается кость куда был нанесен хит
    //и скорость потери крови из раны
    DEFINE_VECTOR(CWound*, WOUND_VECTOR, WOUND_VECTOR_IT);
    WOUND_VECTOR m_WoundVector;
    //очистка массива ран

    //все величины от 0 до 1
    float m_fPower; //сила
    float m_fRadiation; //доза радиактивного облучения
    float m_fPsyHealth; //здоровье

    float m_fEntityMorale; //мораль

    //максимальные величины
    float m_fPowerMax;
    float m_fRadiationMax;
    float m_fPsyHealthMax;

    float m_fEntityMoraleMax;

    //величины изменения параметров на каждом обновлении
    float m_fDeltaHealth;
    float m_fDeltaPower;
    float m_fDeltaRadiation;
    float m_fDeltaPsyHealth;
    float m_fDeltaEntityMorale{};

    struct SConditionChangeV
    {
        const static int PARAMS_COUNT = 7;

        float m_fV_Radiation;
        float m_fV_PsyHealth;
        float m_fV_EntityMorale;
        float m_fV_RadiationHealth;
        float m_fV_Bleeding;
        float m_fV_WoundIncarnation;
        float m_fV_HealthRestore;
        float& value(LPCSTR name);
        void load(LPCSTR sect, LPCSTR prefix);
    };

    SConditionChangeV m_change_v{};

    float m_fMinWoundSize;
    bool m_bIsBleeding;

    // NLC: "wound_model" in the condition section. 1 (default) = original: bleeding uses the
    // average wound size and wounds heal by a fixed amount. 2 = bleeding sums the wounds and
    // wounds heal in proportion to their size, so total bleed is proportional to the damage.
    u8 m_wound_model{1};
    u32 m_nlc_heal_depth{}; // NLC: CNlcBleedHeal nesting and the bleeding when the outermost one started
    float m_nlc_heal_before{};

    //части хита, затрачиваемые на уменьшение здоровья и силы
    float m_fHealthHitPart[ALife::eHitTypeMax]{};
    float m_fPowerHitPart;

    //потеря здоровья от последнего хита
    float m_fHealthLost;

    //для отслеживания времени
    u64 m_iLastTimeCalled;
    float m_fDeltaTime{};
    //кто нанес последний хит
    CObject* m_pWho;
    u16 m_iWhoID;

    //для передачи параметров из DamageManager
    float m_fHitBoneScale;
    float m_fWoundBoneScale;
    bool m_nlc_no_wound{}; // NLC: set by a derived ConditionHit for one hit: health is lost, no wound is added

    float m_limping_threshold{};

    bool m_bTimeValid;
    bool m_bCanBeHarmed;

public:
    virtual void reinit();

    IC const float fdelta_time() const { return (m_fDeltaTime); }
    IC const WOUND_VECTOR& wounds() const { return (m_WoundVector); }
    IC float& radiation() { return (m_fRadiation); }
    IC float& hit_bone_scale() { return (m_fHitBoneScale); }
    IC float& wound_bone_scale() { return (m_fWoundBoneScale); }
    virtual CEntityCondition* cast_entity_condition() { return this; }
    static void script_register(lua_State* L);
    virtual float GetParamByName(LPCSTR name);
    IC SConditionChangeV& GetChangeValues() { return m_change_v; }
};
