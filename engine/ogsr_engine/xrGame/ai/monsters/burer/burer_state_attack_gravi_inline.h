#pragma once

template <typename Object>
CStateBurerAttackGravi<Object>::CStateBurerAttackGravi(Object* obj) : inherited(obj)
{
    m_next_gravi_allowed_tick = 0;
    m_anim_end_tick = 0;
}

template <typename Object>
void CStateBurerAttackGravi<Object>::initialize()
{
    inherited::initialize();
    m_action = ACTION_GRAVI_STARTED;
    m_time_gravi_started = 0;
    m_anim_end_tick = 0;
    const TTime cooldown = TTime(object->m_gravi.cooldown * object->nlc_phase_k(1.f, 1.f, 0.7f));
    m_next_gravi_allowed_tick = current_time() + cooldown;
    object->m_nlc_gravi_next = Device.dwTimeGlobal + u32(cooldown); // NLC pass 6: the brain plans peeks with it
    object->set_force_gravi_attack(false);
    object->set_script_capture(false);
}

template <typename Object>
void CStateBurerAttackGravi<Object>::execute()
{
    switch (m_action)
    {
    case ACTION_GRAVI_STARTED: ExecuteGraviStart(); break;

    case ACTION_GRAVI_CONTINUE: ExecuteGraviContinue(); break;

    case ACTION_GRAVI_FIRE:
        ExecuteGraviFire();
        m_action = ACTION_WAIT_ANIM_END;
        break;

    case ACTION_WAIT_ANIM_END:
        if (current_time() > m_anim_end_tick)
        {
            m_action = ACTION_COMPLETED;
        }

    case ACTION_COMPLETED: break;
    }

    object->face_enemy();

    if (current_time() < m_anim_end_tick)
    {
        object->anim().set_override_animation(eAnimGraviFire);
    }

    object->set_action(ACT_STAND_IDLE);
}

template <typename Object>
void CStateBurerAttackGravi<Object>::finalize()
{
    inherited::finalize();
    object->nlc_swing_cancel(); // NLC pass 13
    object->set_script_capture(true);
}

template <typename Object>
void CStateBurerAttackGravi<Object>::critical_finalize()
{
    inherited::critical_finalize();

    object->StopGraviPrepare();
    object->nlc_swing_cancel(); // NLC pass 13
    object->set_script_capture(false);
}

template <typename Object>
bool CStateBurerAttackGravi<Object>::check_start_conditions()
{
    if (object->get_force_gravi_attack())
        return true;
    float dist = object->Position().distance_to(object->EnemyMan.get_enemy()->Position());
    if (current_time() < m_next_gravi_allowed_tick)
        return false;
    if (object->m_nlc_blast_quiet && object->m_nlc_wr.active) // NLC pass 15: his camera is still being turned
        return false;
    if (dist < object->m_gravi.min_dist)
        return false;
    if (dist > object->m_gravi.max_dist)
        return false;
    if (!object->nlc_sees_enemy()) // NLC pass 6: the exposure probe counts (a head over cover)
        return false;
    if (Device.dwTimeGlobal < object->m_nlc_gravi_block_until) // NLC pass 6: a moment after a floor pull landing
        return false;
    if (!object->control().direction().is_face_target(object->EnemyMan.get_enemy(), deg(45)))
        return false;
    // NLC: a wave right after a disarm flung the dropped gun away; give the player a moment
    if (object->nlc_gravi_blocked_by_disarm())
        return false;
    // NLC: the wave travels in a straight line and dies on the first wall; do not spend it into cover
    if (!object->nlc_gravi_path_clear())
        return false;
    // NLC pass 9: not on top of a burst of the held gun; the gun then leaves room for it (nlc_puppet_waits)
    if (object->nlc_gravi_waits_for_gun())
        return false;

    return true;
}

template <typename Object>
bool CStateBurerAttackGravi<Object>::check_completion()
{
    return m_action == ACTION_COMPLETED;
}

//////////////////////////////////////////////////////////////////////////

template <typename Object>
void CStateBurerAttackGravi<Object>::ExecuteGraviStart()
{
    float const time = object->anim().get_animation_length(eAnimGraviFire, 0);
    m_anim_end_tick = current_time() + TTime(time * 1000);
    m_action = ACTION_GRAVI_CONTINUE;
    m_time_gravi_started = Device.dwTimeGlobal;
    object->nlc_gravi_cut_now(); // NLC pass 15: an old one does not count
    if (object->m_nlc_gravi_commit)
        object->nlc_gravi_lock_aim(); // NLC pass 6: committed to the point it saw as the charge started
    object->nlc_swing_begin(); // NLC pass 13: its barricade leaves the locked line; may ask for a longer charge
    object->StartGraviPrepare();
}

template <typename Object>
void CStateBurerAttackGravi<Object>::ExecuteGraviContinue()
{
    if (object->nlc_gravi_cut_now()) // NLC pass 15: its shield broke, the charge is lost
    {
        object->StopGraviPrepare();
        m_anim_end_tick = 0;
        m_action = ACTION_COMPLETED;
        return;
    }
    float dist = object->Position().distance_to(object->EnemyMan.get_enemy()->Position());

    float time_to_hold = (abs(dist - object->m_gravi.min_dist) / object->m_gravi.min_dist);
    clamp(time_to_hold, 0.f, 1.f);
    time_to_hold *= float(object->m_gravi.time_to_hold);

    if (m_time_gravi_started + _max(u32(time_to_hold), object->m_nlc_gravi_hold_min) < Device.dwTimeGlobal && object->nlc_swing_ready())
    {
        m_action = ACTION_GRAVI_FIRE;
    }
}

template <typename Object>
void CStateBurerAttackGravi<Object>::ExecuteGraviFire()
{
    Fvector from_pos{};
    Fvector target_pos{};
    if (object->m_nlc_gravi_commit)
    {
        // NLC pass 6: from the hands at the locked point, on past it, a miss counts (docs/BURER_REDESIGN.md 8.13)
        object->nlc_gravi_fire_committed();
        from_pos = object->nlc_cast_origin();
    }
    else
    {
        from_pos = object->Position();
        from_pos.y += 0.5f;
        target_pos = object->EnemyMan.get_enemy()->Position();
        target_pos.y += 0.5f;

        object->m_gravi_object.activate(object->EnemyMan.get_enemy(), from_pos, target_pos);
        object->nlc_log("gravi fire dist=%.1f", from_pos.distance_to(target_pos));
    }

    object->nlc_swing_fired(); // NLC pass 13
    object->StopGraviPrepare();
    if (object->m_nlc_snd.release._handle()) // NLC pass 9
        object->nlc_snd_release();
    else
        object->sound().play(CBurer::eMonsterSoundGraviAttack);

    g_pGamePersistent->GrassBendersAddExplosion(object->ID(), from_pos, object->Direction(), 1.33f, 3.0f, ps_ssfx_grass_interactive.w, 13.0f);
}
