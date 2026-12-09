#pragma once

#include "../state.h"

template <typename _Object>
class CStateMonsterAttackOnRun : public CState<_Object>
{
    typedef CState<_Object> inherited;
    using inherited::object;

public:
    CStateMonsterAttackOnRun(_Object* obj);

    virtual void initialize();
    virtual void execute();
    virtual void finalize();
    virtual void critical_finalize();
    virtual void remove_links(CObject* object);

    virtual bool check_completion();
    virtual bool check_start_conditions();

private:
    enum phaze
    {
        go_close,
        go_far,
        go_prepare
    };
    phaze m_phaze;
    Fvector m_go_far_start_point;
    TTime m_phaze_chosen_time;

    enum aim_side
    {
        left = 0,
        right = 1
    }; // coupled
    aim_side m_attack_side;
    aim_side m_prepare_side;
    TTime m_prepare_side_chosen_time;
    TTime m_attack_side_chosen_time;

    bool m_can_do_rotation_jump;
    bool m_attacking;
    TTime m_attack_end_time;

    bool m_try_min_time;
    TTime m_try_min_time_period;
    TTime m_try_min_time_chosen_time;

    Fvector m_target;
    u32 m_target_vertex;

    u32 m_animation_index[3];
    float m_animation_hit_time[3];

    TTime m_last_update_time;
    TTime m_last_prediction_time;
    Fvector m_last_update_enemy_pos;
    Fvector m_predicted_enemy_velocity;
    Fvector m_predicted_enemy_pos;
    bool m_can_do_preparation;
    bool m_is_jumping;
    bool m_reach_old_target;
    TTime m_reach_old_target_start_time;
    CEntityAlive const* m_enemy_to_attack;
    // NLC M2 close-in band (docs/TUSHKANO_REDESIGN_DESIGN.md 14): closer than the stock disallowed bite distance the
    // monster drives at the enemy for up to 1.5 s so the standing melee (aom_close_melee_dist) can start
    TTime m_nlc_band_since{};
    float m_nlc_band_outer{}; // the last disallowed AOM bite distance for the main enemy
    bool m_nlc_prefer_bite{}; // 30.1: this go_close phase rolled for the running bite (no pounce inside nlc_aom_prefer dist)
    bool m_nlc_runup_logged{}; // 32.1: the run-up hold logged once per run-off
    bool m_nlc_close_in{};
    bool m_nlc_band_timeout_logged{};

private:
    void update_try_min_time();
    void update_attack();
    void update_movement_target();
    void update_aim_side();
    void calculate_predicted_enemy_pos();
    void set_movement_phaze(phaze new_phaze, LPCSTR why = nullptr); // NLC: why = a reason for the [aom] log
    void choose_next_atack_animation();
    void select_prepare_fallback_target();
    virtual bool check_control_start_conditions(ControlCom::EControlType type);
};

inline bool is_valid_point_to_move(Fvector const& point);

#include "monster_state_attack_on_run_inline.h"
