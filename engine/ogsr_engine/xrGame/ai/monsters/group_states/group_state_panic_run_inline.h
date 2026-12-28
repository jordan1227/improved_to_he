#pragma once

#define TEMPLATE_SPECIALIZATION template <typename _Object>

#define CStateGroupPanicRunAbstract CStateGroupPanicRun<_Object>

#define MIN_UNSEEN_TIME 15000
#define MIN_DIST_TO_ENEMY 15.f

TEMPLATE_SPECIALIZATION
void CStateGroupPanicRunAbstract::initialize()
{
    inherited::initialize();

    object->path().prepare_builder();
    object->nlc_flee_run_start(); // NLC
}

TEMPLATE_SPECIALIZATION
void CStateGroupPanicRunAbstract::execute()
{
    object->set_action(ACT_RUN);
    object->set_state_sound(MonsterSound::eMonsterSoundPanic);
    object->anim().accel_activate(eAT_Aggressive);
    object->anim().accel_set_braking(false);

    object->nlc_flee_run(); // NLC: before the target is set, it may reset the path builder
    if (object->m_nlc_flee_p.best) // NLC: away from the enemy, the far side of its home may lie behind him
        object->path().set_retreat_from_point(object->EnemyMan.get_enemy_position(), true);
    else
    {
        Fvector enemy2home = object->Home->get_home_point();
        enemy2home.sub(object->EnemyMan.get_enemy_position());
        enemy2home.normalize_safe();

        object->path().set_target_point(object->Home->get_place_in_max_home_to_direction(enemy2home));
    }

    object->path().set_generic_parameters();
    if (object->m_nlc_flee_p.best)
        object->path().set_rebuild_time(object->m_nlc_flee_p.rebuild_ms);
}
TEMPLATE_SPECIALIZATION
bool CStateGroupPanicRunAbstract::check_completion()
{
    float dist_to_enemy = object->Position().distance_to(object->EnemyMan.get_enemy_position());
    u32 time_delta = Device.dwTimeGlobal - object->EnemyMan.get_enemy_time_last_seen();

    if (dist_to_enemy < MIN_DIST_TO_ENEMY)
        return false;
    if (time_delta < MIN_UNSEEN_TIME)
        return false;

    return true;
}

#undef DIST_TO_PATH_END
#undef MIN_DIST_TO_ENEMY
#undef TEMPLATE_SPECIALIZATION
#undef CStateGroupPanicRunAbstract
