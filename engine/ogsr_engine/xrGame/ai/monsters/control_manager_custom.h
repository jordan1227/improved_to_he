#pragma once
#include "control_combase.h"

#include "anim_triple.h"
#include "control_jump.h"
#include "control_rotation_jump.h"
#include "control_melee_jump.h"

class CAnimationSequencer;
class CControlRotationJump;
class CControlRunAttack;
class CControlThreaten;
class CControlCriticalWound;
class CEntityAlive;

class CControlManagerCustom : public CControl_ComBase
{
    typedef CControl_ComBase inherited;

    xr_vector<CObject*> m_nearest;

    CAnimationSequencer* m_sequencer;
    CAnimationTriple* m_triple_anim;

    CControlRotationJump* m_rotation_jump;
    CControlJump* m_jump;
    CControlRunAttack* m_run_attack;
    CControlThreaten* m_threaten;
    CControlMeleeJump* m_melee_jump;
    CControlCriticalWound* m_critical_wound{};

    using ROT_JUMP_DATA_VEC = xr_vector<SControlRotationJumpData>;
    ROT_JUMP_DATA_VEC m_rot_jump_data;

    SControlMeleeJumpData m_melee_jump_data;

    LPCSTR m_threaten_anim{};
    float m_threaten_time{};

public:
    CControlManagerCustom();
    ~CControlManagerCustom();

    virtual void reinit();
    virtual void on_event(ControlCom::EEventType, ControlCom::IEventData*);
    virtual void on_start_control(ControlCom::EControlType type);
    virtual void on_stop_control(ControlCom::EControlType type);
    virtual void update_frame();
    virtual void update_schedule();

    void add_ability(ControlCom::EControlType);
    // NLC: bloodsucker / boar add the run attack and jump abilities after control().load(), so their keys were never
    // read; the bloodsucker loads them on request (run_attack_cfg, amb_pounce) and reads the run attack state
    void nlc_load_ability(ControlCom::EControlType type, LPCSTR section);
    CControlRunAttack* nlc_run_attack() const { return m_run_attack; }

    //-------------------------------------------------------------------------------
    // Sequencer
    void seq_init();
    void seq_add(MotionID motion);
    void seq_switch(); // Перейти в следующее состояние, если такового не имеется - завершить
    void seq_run(MotionID motion);
    // NLC: single motion at a speed multiplier; seq_stop ends a running sequence early
    void seq_run(MotionID motion, float speed_k, float from_s = 0.f); // from_s: NLC, s into the clip
    void seq_stop();
    bool seq_active();

    //-------------------------------------------------------------------------------
    // Triple Animation
    void ta_activate(const SAnimationTripleData& data);
    void ta_pointbreak();
    void ta_fill_data(SAnimationTripleData& data, LPCSTR s1, LPCSTR s2, LPCSTR s3, bool execute_once, bool skip_prep,
                      u32 capture_type = ControlCom::eCaptureDir | ControlCom::eCapturePath | ControlCom::eCaptureMovement);
    bool ta_is_active();
    bool ta_is_active(const SAnimationTripleData& data);
    void ta_deactivate();

    //-------------------------------------------------------------------------------
    // Jump
    void jump(CObject* obj, const SControlJumpData& ta);
    bool jump(const SControlJumpData& ta);
    void jump(const Fvector& position);
    void load_jump_data(LPCSTR s1, LPCSTR s2, LPCSTR s3, LPCSTR s4, u32 vel_mask_prepare, u32 vel_mask_ground, u32 flags);
    bool is_jumping();

    bool check_if_jump_possible(Fvector const& target, bool full_check);
    bool jump_if_possible(Fvector const& target, CEntityAlive* target_object, bool use_target_direction, bool use_velocity_bounce = true, bool check_possibility = true);
    // NLC positioning jump (docs/CHIMERA_SNORK_HOP_DESIGN.md 3.1): to `position`, the enemy as the hit target (the
    // in-jump hit as usual), no prepare, no auto aim, the given clips (an invalid ground clip lands without one); the
    // stock jump data and cooldown stay as they are. The caller's species gate decides (CBaseMonster::nlc_pos_jump_call)
    bool nlc_pos_jump(CEntityAlive* target_object, const Fvector& position, MotionID glide, float glide_start, MotionID ground, u32 ground_vel_mask);

    void script_jump(const Fvector& position, float factor);
    void script_capture(ControlCom::EControlType type);
    void script_release(ControlCom::EControlType type);
    //-------------------------------------------------------------------------------
    // Rotation Jump
    void add_rotation_jump_data(LPCSTR left1, LPCSTR left2, LPCSTR right1, LPCSTR right2, float angle, u32 flags = 0);
    void add_melee_jump_data(LPCSTR left, LPCSTR right);

    //-------------------------------------------------------------------------------
    // Threaten Animation
    void set_threaten_data(LPCSTR anim, float time)
    {
        m_threaten_anim = anim;
        m_threaten_time = time;
    }

    void critical_wound(LPCSTR anim, float speed_k = 1.f); // NLC: speed_k
    void nlc_jump_cut(); // NLC: a jump of its own ends now, in any stage
    bool nlc_charges(); // NLC: in the running attack
    void nlc_charge_cut(); // NLC: it ends now
    float nlc_critical_clip(LPCSTR anim, float speed_k); // NLC
    float nlc_critical_run_out(const Fvector& dir, float far_m, float near_m, float time); // NLC: CControlCriticalWound::nlc_run_out
    bool nlc_critical_run_lost(); // CControlCriticalWound::nlc_run_lost
    void nlc_critical_end();
    void nlc_critical_held(const Fvector& to, float pace); // CControlCriticalWound::nlc_held

    void remove_links(CObject* object);

    CControlJump* get_jump_control() { return m_jump; }

private:
    void check_attack_jump();
    void check_jump_over_physics();
    void check_rotation_jump();
    void check_melee_jump();
    void check_run_attack();
    void check_threaten();

    void fill_rotation_data(SControlRotationJumpData& data, LPCSTR left1, LPCSTR left2, LPCSTR right1, LPCSTR right2, float angle, u32 flags);
};
