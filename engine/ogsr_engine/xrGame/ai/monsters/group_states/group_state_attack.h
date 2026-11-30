#pragma once

#include "../state.h"
#include "../../../ai_debug.h"

class CMonsterSquad;

template <typename _Object>
class CStateGroupAttack : public CState<_Object>
{
public:
    CStateGroupAttack(_Object* obj);
    virtual ~CStateGroupAttack();

    virtual void initialize();
    virtual void execute();
    virtual void setup_substates();
    virtual void critical_finalize();
    virtual void finalize();
    virtual void remove_links(CObject* object);

protected:
    typedef CState<_Object> inherited;
    typedef CState<_Object>* state_ptr;
    using inherited::add_state;
    using inherited::current_substate;
    using inherited::get_state;
    using inherited::get_state_current;
    using inherited::object;
    using inherited::prev_substate;
    using inherited::select_state;

    const CEntityAlive* m_enemy;
    u32 m_time_next_run_away;
    u32 m_time_start_check_behinder;
    u32 m_time_start_behinder;
    float m_delta_distance;
    u32 m_time_start_drive_out;
    bool m_drive_out;

    // NLC: [monster_melee] debug_log throttling
    u32 m_nlc_melee_log_time{};
    u32 m_nlc_melee_log_state{u32(-1)};
    void nlc_log_melee_decision(const CEntityAlive* enemy);

    // NLC siege pass 2: requested run-away, the probe loop of a free-roaming pack (docs/DESIGN_monster_siege_pass2.md 14)
    u32 m_nlc_run_until{};
    u32 m_nlc_probe_start{}; // this dog darts in since (0 = not probing)
    u32 m_nlc_probe_back_until{}; // ... and runs back out of sight until
    // true: this dog holds the probe token (claims it when free and due); ends a finished probe
    bool nlc_probe_update(CMonsterSquad* squad, const CEntityAlive* enemy);

protected:
    bool check_home_point();
    bool check_behinder();
};

#include "group_state_attack_inline.h"
