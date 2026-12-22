#pragma once
#include "../BaseMonster/base_monster.h"
#include "script_export_space.h"

class CChimera : public CBaseMonster
{
public:
    CChimera();
    virtual ~CChimera();

    virtual void Load(LPCSTR section);
    virtual void reinit();
    virtual void UpdateCL();

    virtual void CheckSpecParams(u32 spec_params);
    virtual void HitEntityInJump(const CEntity* pEntity);
    virtual void jump(Fvector const& position, float factor);

private:
    virtual EAction CustomVelocityIndex2Action(u32 velocity_index);

    typedef CBaseMonster inherited;

    SVelocityParam m_velocity_rotate;
    SVelocityParam m_velocity_jump_start;

    struct attack_params
    {
        float attack_radius;
        TTime prepare_jump_timeout;
        TTime attack_jump_timeout;
        TTime stealth_timeout;
        float force_attack_distance;
        u32 num_attack_jumps;
        u32 num_prepare_jumps;
    };

    attack_params m_attack_params;

    // NLC (docs/CHIMERA_SNORK_HOP_DESIGN.md 3.3, 3.3a): running prepare leaps, scored flank points, jump-count ranges
    bool m_nlc_running_leap{};
    bool m_nlc_flank{};
    Fvector2 m_nlc_flank_radii{7.f, 11.f};
    float m_nlc_flank_max_dy{2.f};
    float m_nlc_flank_max_off{PI}; // nlc_flank_max_off (deg in the ltx): a running flank spot at most this far off the line to the enemy
    float m_nlc_flank_w[6]{1.f, 0.6f, 0.4f, 0.3f, 0.3f, 0.2f}; // back, aim, hidden, room, lead, length
    float m_nlc_flank_w_aimed{1.f}; // the aim weight while the enemy aims at it or has it under the crosshair
    Fvector2 m_nlc_attack_jumps{}; // 0 = num_attack_jumps
    Fvector2 m_nlc_prepare_jumps{}; // 0 = num_prepare_jumps
    s8 m_nlc_flank_side{}; // the side of the enemy the last leap went to (variety)
    s8 m_nlc_flank_pending{}; // the side of the last pick, kept once the jump is taken (nlc_flank_done)
    u32 m_nlc_flank_next[2]{}; // a failed pick waits 250 ms (crouched, running)
    u32 m_nlc_leap_refuse_log_next{}; // the running leap's refusal reason, logged at most every 2 s (10.7)
    float m_nlc_crouch_speed{1.f}; // nlc_chimera_crouch_speed (14.4): jump_attack_0 before a crouched jump
    float m_nlc_turn_clip_speed{1.f}; // nlc_chimera_turn_clip_speed (13.2): the rotate step's turn clip speed factor (x the land turn)

public:
    attack_params const& get_attack_params() const { return m_attack_params; }
    bool nlc_running_leap() const { return m_nlc_running_leap && nlc_pos_enabled(); }
    bool nlc_flank_on() const { return m_nlc_flank; }
    // the number of attack / prepare jumps of the next cycle (ranges vary the rhythm)
    u32 nlc_roll_jumps(bool attack) const;
    // the best flank point by the advantage score (3.3a); running: the leap goes from the run (heading, clearance);
    // factor: the leap's factor (0 = stock, a crouched jump)
    bool nlc_flank_pick(bool running, Fvector& out, float& factor);
    // the picked point was used (its side counts for variety) or refused later (the pick waits 250 ms)
    void nlc_flank_done(bool running, bool used);
    // NLC CHIMERA_SNORK_REDESIGN.md 16.6: ChimeraAttackState hosts the siege substate (it was off: own attack state)
    // NLC 13.2: the rotate step's fast turn clip keeps up with the spin
    virtual float nlc_override_anim_speed_k();
    float nlc_crouch_speed() const { return m_nlc_crouch_speed; }
    u32 m_nlc_rotate_max_ms{}; // 24: nlc_chimera_rotate_max_ms: the attack state's turn-in-place gives up after this (0 = never)
    float m_nlc_prepare_aim{}; // 27.4: nlc_chimera_prepare_aim_deg (rad): a prepare leap launches within this of the target (attack: 20 deg)
    bool m_nlc_prepare_crouch{true}; // 27.4: nlc_chimera_prepare_crouch: the crouch clip before a prepare leap (attack leaps keep it)
    float m_nlc_run_leap_heading{}; // 27.4: nlc_chimera_run_leap_heading (rad): the running prepare leap's heading gate (was 45 deg)
    float m_nlc_attack_max_dist{}; // 28.4: nlc_chimera_attack_max_dist: no attack leap from farther (0 = no cap); a prepare leap closes in
    float m_nlc_leap_edge{}; // nlc_chimera_leap_edge, m: attack leaps at an enemy beside or in an anomaly, landing up to this far from him; 0 = off
    u32 m_nlc_leap_log_next{}; // a refused attack leap, logged once a second
    u32 m_nlc_edge_next{}; // no point before the anomaly found: looked for again after 250 ms
    // such a leap has started: the anomalies are not avoided until it has landed (UpdateCL lifts them: the restriction change may
    // start the state manager over, not from inside its own execute)
    void nlc_leap_commit() { m_nlc_leap_lift = 1; }
    u32 m_nlc_leap_lift{}; // 0 no, 1 to be lifted, else the time it was
    u32 m_nlc_aimed_delay_ms{}; // 28.4: nlc_chimera_aimed_delay_ms: an attack leap waits this much longer while the enemy aims at it

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CChimera)
#undef script_type_list
#define script_type_list save_type_list(CChimera)
