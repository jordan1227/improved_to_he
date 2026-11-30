////////////////////////////////////////////////////////////////////////////
//	Module 		: stalker_animation_global.cpp
//	Created 	: 25.02.2003
//  Modified 	: 19.11.2004
//	Author		: Dmitriy Iassenev
//	Description : Stalker animation manager : global animations
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "stalker_animation_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "inventory.h"
#include "fooditem.h"
#include "property_storage.h"
#include "stalker_movement_manager.h"
#include "ai/stalker/ai_stalker_space.h"
#include "stalker_animation_data.h"
#include "weapon.h"
#include "missile.h"
#include "stalker_animation_manager_impl.h"

using namespace StalkerSpace;

void CStalkerAnimationManager::global_play_callback(CBlend* blend)
{
    CAI_Stalker* object = (CAI_Stalker*)blend->CallbackParam;
    VERIFY(object);

    CStalkerAnimationPair& pair = object->animation().global();
    pair.on_animation_end();
}

u32 nlc_crit_anim_slot(u32 slot); // NLC: ai_stalker_fire.cpp

MotionID CStalkerAnimationManager::global_critical_hit()
{
    if (!object().critically_wounded())
        return (MotionID());

    if (global().animation())
        return (global().animation());

    // NLC: the stagger can outlive its clip (script animation, panic run) and the firearm in hand: end it, do not crash
    // (docs/COMBAT_FIXES_BATCH_DESIGN.md A)
    CWeapon* weapon = smart_cast<CWeapon*>(object().inventory().ActiveItem());
    if (!weapon)
    {
        object().nlc_end_stalled_critical_hit(object().inventory().ActiveItem() ? "active item is not a firearm" : "no active item");
        return (MotionID());
    }

    u32 animation_slot = nlc_crit_anim_slot(weapon->animation_slot()); // NLC: types 4+ map onto 2 / 3
    if (!animation_slot)
    {
        object().nlc_end_stalled_critical_hit("weapon has no critical-hit animation slot");
        return (MotionID());
    }
    VERIFY(animation_slot >= 1);
    VERIFY(animation_slot <= 3);

    return (global().select(m_data_storage->m_part_animations.A[eBodyStateStand].m_global.A[object().critical_wound_type() + 6 * (animation_slot - 1)].A,
                            &object().critical_wound_weights()));
}

MotionID CStalkerAnimationManager::assign_global_animation()
{
    if (eMentalStatePanic != object().movement().mental_state())
        return (global_critical_hit());

    if (fis_zero(object().movement().speed(object().character_physics_support()->movement())))
        return (MotionID());

    return (global().select(m_data_storage->m_part_animations.A[body_state()].m_global.A[1].A));
}
