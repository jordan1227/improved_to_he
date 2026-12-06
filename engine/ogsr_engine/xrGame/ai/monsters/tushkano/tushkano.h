#pragma once
#include "../BaseMonster/base_monster.h"
#include "../controlled_entity.h"
#include "script_export_space.h"

class CTushkano : public CBaseMonster, public CControlledEntity<CTushkano>
{
    typedef CBaseMonster inherited;
    typedef CControlledEntity<CTushkano> CControlled;

public:
    CTushkano();
    virtual ~CTushkano();

    virtual void Load(LPCSTR section);
    virtual void CheckSpecParams(u32 spec_params);

    // NLC: hop at an enemy 1.2-3.5 m away (docs/TUSHKANO_JUMP_DESIGN.md); the state manager calls it in the attack state
    void nlc_try_jump();
    virtual void HitEntityInJump(const CEntity* pEntity);
    // CControlManagerCustom::check_attack_jump runs every tick in any state once the jump control exists: the gate
    // stays shut except during nlc_try_jump's own call (bloodsucker pounce pattern)
    virtual bool check_start_conditions(ControlCom::EControlType type);
    bool m_nlc_allow_hop{};
    u32 m_nlc_next_jump_check{};
    float m_nlc_jump_hit_power{0.08f}; // hit of the hop on landing (nlc_jump_hit_power); not an attack param, see TUSHKANO_JUMP_DESIGN
    float m_nlc_jump_impulse{30.f};

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CTushkano)
#undef script_type_list
#define script_type_list save_type_list(CTushkano)
