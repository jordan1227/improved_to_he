#pragma once

template <typename Object>
CStateBurerRepulse<Object>::CStateBurerRepulse(Object* obj) : inherited(obj)
{
}

template <typename Object>
void CStateBurerRepulse<Object>::initialize()
{
    inherited::initialize();

    // the cast clip is the gravi one (stand_power_attack_0 on the shipped visuals)
    const float length = object->anim().get_animation_length(eAnimGraviFire, 0);
    const TTime now = current_time();
    m_end_tick = now + TTime(length * 1000.f);
    // NLC pass 9: it goes off in CBurer::UpdateCL; from here (a think every 100 ms or more) it came up to 0.13 s after its own boom
    object->m_nlc_repulse_due = _max(Device.dwTimeGlobal + u32(length * object->m_nlc_repulse.hit_time * 1000.f), 1u);

    object->m_nlc_repulse_next = Device.dwTimeGlobal + u32(object->m_nlc_repulse.cooldown * object->nlc_phase_k(1.f, 1.f, 0.6f));
    object->set_script_capture(false);
    if (!object->nlc_snd_aoe(u32(length * object->m_nlc_repulse.hit_time * 1000.f))) // NLC pass 9
        object->sound().play(CBurer::eMonsterSoundGraviAttack);
    object->nlc_fx_cast_begin(true, u32(length * object->m_nlc_repulse.hit_time * 1000.f)); // NLC pass 8
}

template <typename Object>
void CStateBurerRepulse<Object>::execute()
{
    object->nlc_repulse_check(200); // only when UpdateCL did not

    object->face_enemy();
    object->anim().set_override_animation(eAnimGraviFire);
    object->set_action(ACT_STAND_IDLE);
}

template <typename Object>
void CStateBurerRepulse<Object>::finalize()
{
    inherited::finalize();
    object->set_script_capture(true);
}

template <typename Object>
void CStateBurerRepulse<Object>::critical_finalize()
{
    inherited::critical_finalize();
    object->m_nlc_repulse_due = 0;
    object->nlc_fx_cast_end();
    object->nlc_snd_aoe_cancel();
    object->set_script_capture(false);
}

template <typename Object>
bool CStateBurerRepulse<Object>::check_start_conditions()
{
    return object->nlc_repulse_ready();
}

template <typename Object>
bool CStateBurerRepulse<Object>::check_completion()
{
    return !object->m_nlc_repulse_due && current_time() > m_end_tick;
}
