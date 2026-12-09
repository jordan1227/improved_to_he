#pragma once
#include "../BaseMonster/base_monster.h"
#include "script_export_space.h"

class CSnork : public CBaseMonster
{
    typedef CBaseMonster inherited;

    SVelocityParam m_fsVelocityJumpPrepare;
    SVelocityParam m_fsVelocityJumpGround;

public:
    CSnork();
    virtual ~CSnork();

    virtual void Load(LPCSTR section);
    virtual void reinit();
    virtual void UpdateCL();
    virtual void CheckSpecParams(u32 spec_params);
    virtual void jump(const Fvector& position, float factor);
    virtual bool ability_jump_over_physics() { return true; }
    virtual bool ability_distant_feel() { return true; }
    virtual void HitEntityInJump(const CEntity* pEntity);

    bool find_geometry(Fvector& dir);
    float trace(const Fvector& dir);

    bool trace_geometry(const Fvector& d, float& range);

    virtual bool check_start_conditions(ControlCom::EControlType type);
    virtual void on_activate_control(ControlCom::EControlType);
    virtual float threaten_anim_speed_k() { return m_nlc_threaten_speed; } // NLC 13.4

protected:
    // NLC (docs/CHIMERA_SNORK_HOP_DESIGN.md 3.2): a juke only while the pounce is not ready (its cooldown runs), unless
    // nlc_snork_juke_any_time (10.7: jukes are the snork's trick once the chains are off)
    virtual bool nlc_pos_species_ok(u8 kind);
    bool m_nlc_juke_any_time{};
    // NLC (CHIMERA_SNORK_REDESIGN.md 13.4): the stock threaten (stand_threaten_0, 4.57 s) on entering the attack substate
    float m_nlc_threaten_chance{0.5f}; // nlc_snork_threaten_chance (stock 0.5)
    float m_nlc_threaten_speed{1.f}; // nlc_snork_threaten_speed: clip speed factor
    float m_nlc_threaten_min_dist{}; // nlc_snork_threaten_min_dist, m: no threaten with the enemy closer (a free bite window)

public:

    virtual bool run_home_point_when_enemy_inaccessible() const { return false; }
    // NLC siege pass 2: snorks besiege and jump up at a perched enemy (elev_jump in m_snork.ltx)

public:
    u32 m_target_node;
    bool start_threaten;

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CSnork)
#undef script_type_list
#define script_type_list save_type_list(CSnork)
