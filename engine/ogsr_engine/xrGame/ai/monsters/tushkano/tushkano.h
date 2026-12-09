#pragma once
#include "../BaseMonster/base_monster.h"
#include "../controlled_entity.h"
#include "script_export_space.h"

// NLC: docs/TUSHKANO_JUMP_DESIGN.md (the .612.7 hop) and docs/TUSHKANO_REDESIGN_DESIGN.md (the overhaul). Rats
// (m_rat_e, class SM_TUSHK) share this class: every NLC feature below is off unless its key is set in the section.
class CTushkano : public CBaseMonster, public CControlledEntity<CTushkano>
{
    typedef CBaseMonster inherited;
    typedef CControlledEntity<CTushkano> CControlled;

public:
    CTushkano();
    virtual ~CTushkano();

    virtual void Load(LPCSTR section);
    virtual void reinit();
    virtual void UpdateCL();
    virtual void CheckSpecParams(u32 spec_params);
    virtual void shedule_Update(u32 dt);

    // NLC hop: the state manager calls it in the attack state (a lunge at the enemy, nlc_hop_max_dist at most)
    void nlc_try_jump();
    virtual void HitEntityInJump(const CEntity* pEntity);
    // the jump gate: open only for nlc_try_jump's own call and the siege's perch jump-up (CControlManagerCustom's
    // automatic check_attack_jump runs every tick once the jump control exists); the rotation jump also in AOM
    virtual bool check_start_conditions(ControlCom::EControlType type);
    // E7: a wounded tushkano lunges from 1.0 m with a third of the cooldown (CControlJump aggressive jump)
    virtual bool can_use_agressive_jump(const CObject*);
    // E2: the jump hits only in the last part of the flight
    virtual float nlc_jump_hit_min_rel() const { return m_nlc_jump_hit_min_rel; }
    // D2: a wider field of hit at landing, and the last test's geometry for the miss log
    virtual float nlc_jump_hit_yaw() const { return m_nlc_jump_hit_yaw; }
    virtual float nlc_jump_hit_pitch() const { return m_nlc_jump_hit_pitch; }
    virtual void nlc_jump_hit_probe(float dist, float dyaw, float dpitch);
    // D9: the lunge (not the siege's perch jump-up) rolls its height per try within nlc_jump_factor_rand
    virtual float nlc_jump_factor(float base) const;
    // E3: the hop glide shares stand_run_attack_0 with the AOM bite: no attack-param hit while jumping
    virtual bool nlc_anim_hit_blocked();
    virtual void on_attack_on_run_hit();
    // E10: the stride hop plays faster than its natural speed
    virtual float nlc_override_anim_speed_k();
    // D7: the run takes over from the stride hop with a faster blend
    virtual float nlc_next_blend_k();

private:
    enum ENlcHopKind : u8
    {
        eNlcHopNone = 0,
        eNlcHopLunge,
        eNlcHopPerch,
        eNlcHopWounded,
    };
    static LPCSTR nlc_hop_kind_name(u8 kind);
    void nlc_hop_begin(u8 kind);
    void nlc_update_hop();
    void nlc_update_stride();
    void nlc_load_anims(LPCSTR section);

    // hop (E1, E2, E4, E5, E7)
    bool m_nlc_allow_hop{};
    bool m_nlc_hop_enabled{}; // nlc_hop_enabled (off: rats)
    u32 m_nlc_next_jump_check{};
    float m_nlc_jump_hit_power{0.08f}; // nlc_jump_hit_power
    float m_nlc_jump_impulse{30.f}; // nlc_jump_impulse
    float m_nlc_jump_hit_min_rel{}; // nlc_jump_hit_min_rel (0 = stock: the first frame in range)
    float m_nlc_jump_hit_yaw{PI_DIV_6}; // nlc_jump_hit_yaw, deg in the ltx
    float m_nlc_jump_hit_pitch{PI_DIV_6}; // nlc_jump_hit_pitch, deg in the ltx
    Fvector2 m_nlc_jump_factor_rand{}; // nlc_jump_factor_rand: lunge jump_factor range (x = 0: off, jump_factor)
    float m_nlc_jump_factor_cur{}; // this lunge try's roll
    struct SNlcHitProbe
    {
        bool valid{};
        float dist{}, dyaw{}, dpitch{};
    };
    SNlcHitProbe m_nlc_hit_probe; // the last distance-and-angle test of this jump
    float m_nlc_hop_max_dist{}; // nlc_hop_max_dist, m (0 = the jump band only)
    u32 m_nlc_jump_delay{}; // jump_delay (the CControlJump cooldown), ms
    Fvector2 m_nlc_hop_extra_delay{}; // nlc_hop_extra_delay, ms: a random extra lunge cooldown (pack de-sync)
    u32 m_nlc_hop_after_bite_ms{}; // nlc_hop_after_bite_ms: no lunge this long after an AOM bite
    bool m_nlc_wounded_hop{}; // nlc_wounded_hop
    float m_nlc_jump_wounded_k{1.f}; // nlc_jump_wounded_k
    u8 m_nlc_hop_kind{};
    bool m_nlc_hop_hit{};
    bool m_nlc_was_jumping{};
    u32 m_nlc_hop_start{};
    u32 m_nlc_hop_block_until{};
    u32 m_nlc_hop_end_time{};
    u32 m_nlc_aom_bite_time{};

    bool m_nlc_check_corpse{}; // stand_check_corpse_ registered (E13)

    // rotation jump with the jump-turn clips (E12)
    bool m_nlc_rot_jump{}; // nlc_rot_jump
    float m_nlc_rot_jump_max_dist{4.f}; // nlc_rot_jump_max_dist: in AOM only for an enemy this close

    float m_nlc_snake_hold{}; // nlc_snake_hold: no lunge while this far off the weave's line, m (0 = off)

    // stride hop (E10)
    bool m_nlc_stride_enabled{}; // nlc_stride_hop_chance > 0 and the clip exists
    float m_nlc_stride_chance{}; // nlc_stride_hop_chance
    float m_nlc_stride_speed{1.3f}; // nlc_stride_hop_speed
    Fvector2 m_nlc_stride_interval{2500.f, 6000.f}; // nlc_stride_hop_interval, ms
    float m_nlc_stride_min_dist{4.f}; // nlc_stride_hop_min_dist, m
    float m_nlc_stride_len{}; // the clip length at the stride speed, s
    shared_str m_nlc_stride_clip; // nlc_stride_hop_clip, the clip prefix (index 0 is played)
    float m_nlc_stride_cut{1.f}; // nlc_stride_hop_cut: the share of the clip played before the run takes over
    float m_nlc_stride_blend_k{1.f}; // nlc_stride_blend_k: the run's blend-in speed after the stride
    u32 m_nlc_stride_blend_until{}; // a faster blend is pending for the next clip until this time
    bool m_nlc_stride_active{};
    u32 m_nlc_stride_until{};
    u32 m_nlc_stride_next_roll{};

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CTushkano)
#undef script_type_list
#define script_type_list save_type_list(CTushkano)
