#pragma once

#include "monster_state_attack_melee.h"
#include "monster_state_attack_run.h"
#include "monster_state_attack_run_attack.h"
#include "monster_state_attack_on_run.h"
#include "state_hide_from_point.h"
#include "monster_state_find_enemy.h"
#include "monster_state_steal.h"
#include "monster_state_attack_camp.h"
#include "monster_state_home_point_attack.h"
#include "monster_state_attack_siege.h" // NLC
#include "monster_state_attack_tactic.h" // NLC

#include "../ai_monster_squad.h"
#include "../ai_monster_squad_manager.h"
#include "../controlled_entity.h" // NLC siege pass 2: panic policy skips thralls

#include "../../../actor.h"

#define TEMPLATE_SPECIALIZATION template <typename _Object>

#define CStateMonsterAttackAbstract CStateMonsterAttack<_Object>

TEMPLATE_SPECIALIZATION
CStateMonsterAttackAbstract::CStateMonsterAttack(_Object* obj) : inherited(obj)
{
    add_state(eStateAttack_Run, xr_new<CStateMonsterAttackRun<_Object>>(obj));
    add_state(eStateAttack_Melee, xr_new<CStateMonsterAttackMelee<_Object>>(obj));
    add_state(eStateAttack_RunAttack, xr_new<CStateMonsterAttackRunAttack<_Object>>(obj));
    add_state(eStateAttack_Attack_On_Run, xr_new<CStateMonsterAttackOnRun<_Object>>(obj));
    add_state(eStateAttack_RunAway, xr_new<CStateMonsterHideFromPoint<_Object>>(obj));
    add_state(eStateAttack_FindEnemy, xr_new<CStateMonsterFindEnemy<_Object>>(obj));
    add_state(eStateAttack_Steal, xr_new<CStateMonsterSteal<_Object>>(obj));
    add_state(eStateAttackCamp, xr_new<CStateMonsterAttackCamp<_Object>>(obj));
    add_state(eStateAttack_MoveToHomePoint, xr_new<CStateMonsterAttackMoveToHomePoint<_Object>>(obj));
    add_state(eStateAttack_Siege, xr_new<CStateMonsterAttackSiege<_Object>>(obj)); // NLC
    add_state(eStateAttack_NlcTactic, xr_new<CStateMonsterAttackTactic<_Object>>(obj)); // NLC
}

// Lain: added
TEMPLATE_SPECIALIZATION
CStateMonsterAttackAbstract::CStateMonsterAttack(_Object* obj, state_ptr state_move2home) : inherited(obj)
{
    add_state(eStateAttack_Run, xr_new<CStateMonsterAttackRun<_Object>>(obj));
    add_state(eStateAttack_Melee, xr_new<CStateMonsterAttackMelee<_Object>>(obj));
    add_state(eStateAttack_RunAttack, xr_new<CStateMonsterAttackRunAttack<_Object>>(obj));
    add_state(eStateAttack_Attack_On_Run, xr_new<CStateMonsterAttackOnRun<_Object>>(obj));
    add_state(eStateAttack_RunAway, xr_new<CStateMonsterHideFromPoint<_Object>>(obj));
    add_state(eStateAttack_FindEnemy, xr_new<CStateMonsterFindEnemy<_Object>>(obj));
    add_state(eStateAttack_Steal, xr_new<CStateMonsterSteal<_Object>>(obj));
    add_state(eStateAttackCamp, xr_new<CStateMonsterAttackCamp<_Object>>(obj));
    add_state(eStateAttack_MoveToHomePoint, state_move2home);
    add_state(eStateAttack_Siege, xr_new<CStateMonsterAttackSiege<_Object>>(obj)); // NLC
    add_state(eStateAttack_NlcTactic, xr_new<CStateMonsterAttackTactic<_Object>>(obj)); // NLC
}

TEMPLATE_SPECIALIZATION
CStateMonsterAttackAbstract::CStateMonsterAttack(_Object* obj, state_ptr state_run, state_ptr state_melee) : inherited(obj)
{
    add_state(eStateAttack_Run, state_run);
    add_state(eStateAttack_Melee, state_melee);
    add_state(eStateAttack_RunAttack, xr_new<CStateMonsterAttackRunAttack<_Object>>(obj));
    add_state(eStateAttack_Attack_On_Run, xr_new<CStateMonsterAttackOnRun<_Object>>(obj));
    add_state(eStateAttack_RunAway, xr_new<CStateMonsterHideFromPoint<_Object>>(obj));
    add_state(eStateAttack_FindEnemy, xr_new<CStateMonsterFindEnemy<_Object>>(obj));
    add_state(eStateAttack_Steal, xr_new<CStateMonsterSteal<_Object>>(obj));
    add_state(eStateAttackCamp, xr_new<CStateMonsterAttackCamp<_Object>>(obj));
    add_state(eStateAttack_MoveToHomePoint, xr_new<CStateMonsterAttackMoveToHomePoint<_Object>>(obj));
    add_state(eStateAttack_Siege, xr_new<CStateMonsterAttackSiege<_Object>>(obj)); // NLC
    add_state(eStateAttack_NlcTactic, xr_new<CStateMonsterAttackTactic<_Object>>(obj)); // NLC
}

TEMPLATE_SPECIALIZATION
CStateMonsterAttackAbstract::~CStateMonsterAttack() {}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackAbstract::initialize()
{
    inherited::initialize();
    object->MeleeChecker.init_attack();

    m_time_next_run_away = 0;
    m_time_start_check_behinder = 0;
    m_time_start_behinder = 0;
    m_nlc_run_until = 0;
}

#define FIND_ENEMY_DELAY 12000

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackAbstract::execute()
{
    bool can_attack_on_move = object->can_attack_on_move();

    // NLC siege pass 2: a requested run-away (flee dead end, statue check, panic policy): the stock hide-from-point
    if (m_nlc_run_until && prev_substate == eStateAttack_RunAway && get_state(eStateAttack_RunAway)->check_completion())
        m_nlc_run_until = 0; // one hide-from-point per request
    // (supp_policy panic: a suppressed monster runs while the meter stays over the threshold). A new run starts only
    // after another substate ran: re-selecting a completed RunAway does not initialize it again (it would stand)
    if (!m_nlc_run_until && prev_substate != eStateAttack_RunAway &&
        (object->nlc_take_run_away() ||
            (!object->nlc_siege_wanted() && !(object->m_controlled && object->m_controlled->is_under_control()) && object->nlc_supp_policy() == CBaseMonster::eSuppPanic && object->nlc_supp_over())))
        m_nlc_run_until = Device.dwTimeGlobal + 5000;
    const bool nlc_run = Device.dwTimeGlobal < m_nlc_run_until;

    if (object->nlc_siege_wanted()) // NLC: elevated enemy
        select_state(eStateAttack_Siege);
    else if (nlc_run) // NLC siege pass 2
        select_state(eStateAttack_RunAway);
    else if (object->nlc_tactic_wanted()) // NLC: species tactic (bloodsucker)
        select_state(eStateAttack_NlcTactic);
    else if (check_home_point())
        select_state(eStateAttack_MoveToHomePoint);
    else if (check_steal_state())
        select_state(eStateAttack_Steal);
    else if (check_camp_state())
        select_state(eStateAttackCamp);
    else if (check_find_enemy_state())
        select_state(eStateAttack_FindEnemy);
    else if (check_run_away_state())
        select_state(eStateAttack_RunAway);
    else if (!can_attack_on_move && check_run_attack_state())
        select_state(eStateAttack_RunAttack);
    // NLC: attack-on-move monsters may use the standing melee when very close (aom_close_melee_dist)
    else if (can_attack_on_move &&
             (prev_substate == eStateAttack_Melee ? (!get_state_current()->check_completion() && object->aom_close_melee_allowed(true)) :
                                                     (!object->m_nlc_aom_biting && // NLC 31.1: not during the running bite
                                                      get_state(eStateAttack_Melee)->check_start_conditions() && object->aom_close_melee_allowed(false))))
        select_state(eStateAttack_Melee);
    else if (can_attack_on_move)
        select_state(eStateAttack_Attack_On_Run);
    else
    {
        // определить тип атаки
        bool b_melee = false;
        if (prev_substate == eStateAttack_Melee)
        {
            if (!get_state_current()->check_completion())
            {
                b_melee = true;
            }
        }
        else if (get_state(eStateAttack_Melee)->check_start_conditions())
        {
            b_melee = true;
        }

        // установить целевое состояние
        select_state(b_melee ? eStateAttack_Melee : eStateAttack_Run);
    }

    // NLC M1 (docs/TUSHKANO_REDESIGN_DESIGN.md 14): the standing-melee gate of attack-on-move monsters, logged with
    // [monster_melee] debug_log: start and end, and once a second why it does not start close to the enemy
    if (can_attack_on_move && CMeleeChecker::debug_log())
    {
        const CEntityAlive* const enemy = object->EnemyMan.get_enemy();
        const float close = object->aom_close_melee_dist();
        if (enemy && close > 0.f)
        {
            const float d = object->MeleeChecker.distance_to_enemy(enemy);
            const float start = object->MeleeChecker.get_min_distance();
            const bool seen = object->EnemyMan.see_enemy_now();
            const xr_string sname = current_substate == eStateAttack_Attack_On_Run ? xr_string("Attack_On_Run") : make_xrstr(EMonsterState(current_substate));
            if (current_substate == eStateAttack_Melee && prev_substate != eStateAttack_Melee)
            {
                m_nlc_melee_start_time = Device.dwTimeGlobal;
                m_nlc_melee_start_bites = object->MeleeChecker.nlc_attempts();
                Msg("~ [melee_gate] [%s]: standing melee start at %.2f m", object->cName().c_str(), d);
            }
            else if (current_substate != eStateAttack_Melee && prev_substate == eStateAttack_Melee)
                Msg("~ [melee_gate] [%s]: standing melee end at %.2f m after %u ms, %u bite(s) (stop past %.2f, seen %s) -> %s", object->cName().c_str(), d,
                    Device.dwTimeGlobal - m_nlc_melee_start_time, object->MeleeChecker.nlc_attempts() - m_nlc_melee_start_bites,
                    object->MeleeChecker.get_max_distance(), seen ? "yes" : "no", sname.c_str());
            else if (current_substate != eStateAttack_Melee && d < close + 0.6f && Device.dwTimeGlobal >= m_nlc_gate_log_next)
            {
                m_nlc_gate_log_next = Device.dwTimeGlobal + 1000;
                LPCSTR why = current_substate != eStateAttack_Attack_On_Run ? "another state" :
                    (d >= start || d >= close)                             ? "distance" :
                    !seen                                                  ? "enemy not seen" :
                    object->com_man().is_jumping()                         ? "jumping" : // NLC 10.7: the gate is shut mid-jump
                                                                             "?";
                Msg("~ [melee_gate] [%s]: no standing melee at %.2f m (start < %.2f, close < %.2f, seen %s, state %s %u): %s", object->cName().c_str(), d, start, close,
                    seen ? "yes" : "no", sname.c_str(), current_substate & 0xff, why);
            }
        }
    }

    get_state_current()->execute();

    prev_substate = current_substate;

    // Notify squad
    CMonsterSquad* squad = monster_squad().get_squad(object);
    if (squad)
    {
        SMemberGoal goal;
        goal.type = MG_AttackEnemy;
        goal.entity = const_cast<CEntityAlive*>(object->EnemyMan.get_enemy());

        squad->UpdateGoal(object, goal);
    }
    //////////////////////////////////////////////////////////////////////////
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackAbstract::check_steal_state()
{
    if (prev_substate == u32(-1))
    {
        if (get_state(eStateAttack_Steal)->check_start_conditions())
            return true;
    }
    else if (prev_substate == eStateAttack_Steal)
    {
        if (!get_state(eStateAttack_Steal)->check_completion())
            return true;
    }
    return false;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackAbstract::check_camp_state()
{
    if (prev_substate == u32(-1))
    {
        if (get_state(eStateAttackCamp)->check_start_conditions())
            return true;
    }
    else if (prev_substate == eStateAttackCamp)
    {
        if (!get_state(eStateAttackCamp)->check_completion())
            return true;
    }
    return false;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackAbstract::check_find_enemy_state()
{
    // check state find enemy
    if (object->EnemyMan.get_enemy_time_last_seen() + FIND_ENEMY_DELAY < Device.dwTimeGlobal)
        return true;
    return false;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackAbstract::check_run_away_state()
{
    if (m_time_start_behinder != 0)
        return false;

    if (prev_substate == eStateAttack_RunAway)
    {
        if (!get_state(eStateAttack_RunAway)->check_completion())
            return true;
        else
            m_time_next_run_away = Device.dwTimeGlobal + 10000;
    }
    else if ((object->EnemyMan.get_enemy() != Actor()) && object->Morale.is_despondent() && (m_time_next_run_away < Device.dwTimeGlobal))
    {
        return true;
    }

    return false;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackAbstract::check_home_point()
{
    if (prev_substate != eStateAttack_MoveToHomePoint)
    {
        if (get_state(eStateAttack_MoveToHomePoint)->check_start_conditions())
            return true;
    }
    else
    {
        if (!get_state(eStateAttack_MoveToHomePoint)->check_completion())
            return true;
    }

    return false;
}

TEMPLATE_SPECIALIZATION
bool CStateMonsterAttackAbstract::check_run_attack_state()
{
    if (!object->ability_run_attack())
        return false;

    if (prev_substate == eStateAttack_Run)
    {
        if (get_state(eStateAttack_RunAttack)->check_start_conditions())
            return true;
    }
    else if (prev_substate == eStateAttack_RunAttack)
    {
        if (!get_state(eStateAttack_RunAttack)->check_completion())
            return true;
    }

    return false;
}

TEMPLATE_SPECIALIZATION
void CStateMonsterAttackAbstract::setup_substates()
{
    state_ptr state = get_state_current();

    if (current_substate == eStateAttack_RunAway)
    {
        SStateHideFromPoint data;
        data.point = object->EnemyMan.get_enemy_position();
        data.accelerated = true;
        data.braking = false;
        data.accel_type = eAT_Aggressive;
        data.distance = 20.f;
        data.action.action = ACT_RUN;
        data.action.sound_type = MonsterSound::eMonsterSoundAggressive;
        data.action.sound_delay = object->db().m_dwAttackSndDelay;
        data.action.time_out = 5000;

        state->fill_data_with(&data, sizeof(SStateHideFromPoint));

        return;
    }
}

#undef TEMPLATE_SPECIALIZATION
#undef CStateMonsterAttackAbstract
