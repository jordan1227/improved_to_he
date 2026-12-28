#pragma once

#include "../../../sound_player.h"
#include "poltergeist_brain.h"

// NLC: hidden or exposed, it goes where its brain says ( poltergeist_brain.cpp ). Nothing is kept here: a restart changes nothing
template <typename _Object>
CStatePoltergeistAttackHidden<_Object>::CStatePoltergeistAttackHidden(_Object* obj) : inherited(obj)
{
}

template <typename _Object>
void CStatePoltergeistAttackHidden<_Object>::initialize()
{
    inherited::initialize();
    object->path().prepare_builder();
}

template <typename _Object>
void CStatePoltergeistAttackHidden<_Object>::execute()
{
    CPolterBrain& B = object->nlc_brain();
    Fvector target;
    u32 node;
    if (B.move_to(target, node))
    {
        object->path().set_target_point(target, node);
        object->path().set_rebuild_time(400);
        object->path().set_distance_to_end(0.5f);
        object->path().set_use_covers(false);
        object->anim().m_tAction = ACT_RUN;
        object->anim().accel_activate(eAT_Aggressive);
        object->anim().accel_set_braking(false);
    }
    else
    {
        object->anim().m_tAction = ACT_STAND_IDLE;
        object->dir().face_target(B.him(), 1200);
    }
    object->sound().play(MonsterSound::eMonsterSoundAggressive, 0, 0, object->db().m_dwAttackSndDelay);
}
