#pragma once
#include "step_manager_defs.h"

class CEntityAlive;
class CBlend;

class CStepManager
{
    u8 m_legs_count;

    STEPS_MAP m_steps_map;
    SStepInfo m_step_info;

    CEntityAlive* m_object;

    u16 m_foot_bones[MAX_LEGS_COUNT];
    CBlend* m_blend;

    u32 m_time_anim_started;

public:
    CStepManager();
    virtual ~CStepManager();

    // init on construction
    virtual DLL_Pure* _construct();
    virtual void reload(LPCSTR section);

    // call on set animation
    void on_animation_start(MotionID motion_id, CBlend* blend);
    // call on updateCL
    void update();

    // process event
    virtual void event_on_step() {}

    // NLC: factor on the step sound volume (and so on how far monsters hear it); only the bloodsucker overrides it
    virtual float step_volume_k() { return 1.f; }

    // NLC gait clock (docs/GAIT_CLOCK_DESIGN.md 3.3): one step of leg i at this power; foot_pos (optional) replaces the
    // leg's own foot bone for the ripple and particles. false: the material pair has no step sounds
    bool fire_step(u32 i, float power, const Fvector* foot_pos);
    // NLC: the step-table row of a legs clip, nullptr when the clip has none
    const SStepParam* nlc_step_params(MotionID motion_id) const;
    // NLC: world position of a foot bone (leg 0 = left, 1 = right); false when the leg has no bone
    bool nlc_foot_position(u32 leg, Fvector& out)
    {
        if (leg >= m_legs_count || m_foot_bones[leg] == BI_NONE)
            return false;
        out = get_foot_position(ELegType(leg));
        return true;
    }

protected:
    Fvector get_foot_position(ELegType leg_type);
    virtual bool is_on_ground() { return true; }

private:
    void reload_foot_bones();
    void load_foot_bones(CInifile::Sect& data);

    float get_blend_time();
};
