#pragma once
#include "control_combase.h"
#include "nlc_run_out.h"
#include "../../../Include\xrRender\Kinematics.h"
#include "../../../Include\xrRender\animation_motion.h"

struct SControlJumpData : public ControlCom::IComData
{
    CObject* target_object;
    Fvector target_position;
    float force_factor;

    enum EFlags
    {
        eEnablePredictPosition = u32(1) << 0,
        ePrepareSkip = u32(1) << 1, // do not use prepare state
        ePrepareInMove = u32(1) << 2,
        eGlideOnPrepareFailed = u32(1) << 3, // if not set then cannot start jump
        eGlidePlayAnimOnce = u32(1) << 4,
        eGroundSkip = u32(1) << 5,
        eUseTargetPosition = u32(1) << 6,
        eDontUseVelocityBounce = u32(1) << 7,
        eUseAutoAim = u32(1) << 8,
        eNlcPosJump = u32(1) << 9, // NLC: a positioning jump (docs/CHIMERA_SNORK_HOP_DESIGN.md 3.1)
    };

    Flags32 flags;

    struct _prepare
    {
        MotionID motion;
    } state_prepare;

    struct _prepare_in_move
    {
        MotionID motion;
        u32 velocity_mask;
    } state_prepare_in_move;

    struct _glide
    {
        MotionID motion;
    } state_glide;

    struct _ground
    {
        MotionID motion;
        u32 velocity_mask;
    } state_ground;
};

class CControlJump : public CControl_ComCustom<SControlJumpData>
{
    typedef CControl_ComCustom<SControlJumpData> inherited;

    enum EStateAnimJump
    {
        eStatePrepare,
        eStatePrepareInMove,
        eStateGlide,
        eStateGround,
        eStateNone
    };

    // loadable parameters
    u32 m_delay_after_jump{};
    float m_jump_factor{};
    float m_trace_ground_range{};
    float m_hit_trace_range{};
    float m_build_line_distance{};
    float m_min_distance{};
    float m_max_distance{};
    float m_max_angle{};
    float m_max_height{};
    float m_auto_aim_factor{};
    Fvector m_jump_start_pos{};
    LPCSTR m_nlc_end_reason{}; // NLC: diagnostics, why the jump ended
    u8 m_nlc_relaunch{}; // NLC: relaunches of a jump that stayed on the ground
    Fvector m_nlc_touch_pos{}; // NLC: first touch-down of the current jump (grounding)
    u32 m_nlc_touch_ms{}; // NLC: Device.dwTimeGlobal of that touch-down, 0 = none yet
    float m_nlc_planned_time{}; // NLC flytrap: the jump time before the slowed-time stretch (log)
    float nlc_chilled_k() const; // NLC: how slow the cold of Snezhnaya makes it, 1 = not at all
    void nlc_launch(); // NLC flytrap: Jump(), or in a Flytrap a slow-motion jump (docs/ANOMALY_DESIGN.md 22)
    void nlc_jump_done(LPCSTR why);

    // run-time params
    u32 m_time_next_allowed{};
    u32 m_time_started{}; // time jump started
    float m_jump_time{}; // physical-counted time of jump
    float m_blend_speed{}; // current anim blend speed
    Fvector m_target_position{}; // save target position for internal needs

    u32 m_last_saved_pos_time{};
    Fvector m_last_saved_pos{};

    // state flags
    bool m_object_hitted{};
    bool m_nlc_hit_window_off{}; // NLC: one hit test without the species' landing window (a bounce into the target)
    bool m_velocity_bounced{};

    // animation
    EStateAnimJump m_anim_state_prev{};
    EStateAnimJump m_anim_state_current{};

    u32 m_last_time_added_impulse{};

    // NLC positioning jumps (docs/CHIMERA_SNORK_HOP_DESIGN.md 3.1): CControlManagerCustom::jump writes into m_data, so
    // the stock data (pounce / attack jump clips and flags) is kept aside while a positioning jump flies and put back
    // on release; a positioning jump leaves the stock cooldown (m_time_next_allowed) alone
    SControlJumpData m_nlc_stock{};
    bool m_nlc_stock_saved{};
    bool m_nlc_pos{}; // the active jump is a positioning jump
    bool m_nlc_last_pos{}; // the last jump that ended was a positioning jump (the AOM "landed" phase change skips it)
    float m_nlc_glide_start{}; // share of the glide clip skipped at the launch (positioning jumps)
    // NLC 16.2: the launch probe (nlc_jump_debug_log): physics state at launch, +60 and +120 ms
    u8 m_nlc_probe_stage{};
    char m_nlc_probe_env[3]{};
    bool m_nlc_stuck_logged{};
    Fvector m_nlc_probe_v{}; // 17.1: the body velocity at +60 ms
    float m_nlc_pos_land_speed{1.f};
    u32 m_nlc_phys_grace{}; // NLC 19.2: nlc_jump_phys_grace_steps (physics steps, 20 ms each) armed with every launch
    bool m_nlc_pass_bushes{};
    xr_vector<float> m_nlc_land_steps; // 25.1: nlc_jump_land_line_steps, shorter run-out lines tried after the first fails
    // docs/ANOMALY_VISUALS_DESIGN.md 5.18: a landing clip without a way of its own ( the snork's roll )
    float m_nlc_land_aside{}; // key nlc_jump_land_aside: deg, the shorter lines are also tried this much to both sides
    bool m_nlc_land_fit{}; // key nlc_jump_land_fit: a line shorter than jump_build_line_distance is run out at the speed that takes as long as the clip
    LPCSTR m_nlc_land_place_anim{}; // key nlc_jump_land_place_anim: played instead when no line is free, as long as the landing clip would take
    float m_nlc_place_speed{}; // its speed factor for this jump, 0 = not used
    SNlcRunOut m_nlc_run;

public:
    bool nlc_rolling() { return is_active() && m_nlc_run.running(); }

private:
    bool m_nlc_land_in_place{}; // 25.1: nlc_jump_land_in_place, an attack jump with no run-out plays its landing clip in place // NLC 19.3: nlc_jump_pass_bushes, the trajectory test ignores passable materials // 17.1: the positioning landing clip's speed factor (armed per jump)
    float m_nlc_relaunch_min_t{}; // NLC 15.7: nlc_jump_relaunch_min_flight, s: no stuck relaunch for shorter planned flights
    float m_nlc_plan_len{}; // NLC 14.1: the planned ground distance of the current jump (log)
    float m_nlc_ground_speed{1.f}; // NLC 13.4: nlc_jump_ground_speed, the stock landing clip's speed factor (not the quick or positioning landing)
    float m_nlc_land_line{}; // NLC 13.5: nlc_pos_land_line, m: the landing run-out of a positioning leg (0 = jump_build_line_distance)
    MotionID m_nlc_ground_override{}; // S2: the species' landing clip after a hit
    bool m_nlc_clip_hit{}; // the jump's one hit came from the clip's attack params, not hit_test (batch 2, 10.7)

public:
    // NLC: keep the stock data before a positioning jump is written; glide_start: share of the glide clip skipped
    void nlc_pos_arm(float glide_start);
    void nlc_pos_set_land_speed(float k) // 17.1: after nlc_pos_arm, for this jump (called only for a juke with its own landing clip)
    {
        m_nlc_pos_land_speed = k;
        m_nlc_pos_land_clip = true; // 23: the clip may play in place when the run-out path fails
    }
    bool m_nlc_pos_land_clip{};
    u32 m_nlc_hit_min_ms{}; // 27.4: nlc_jump_hit_min_ms, no jump hit (in-jump or clip) until this long after the launch
    float m_nlc_next_ground_speed{}; // 27.4: a species' landing speed for the next stock jump only (0 = nlc_jump_ground_speed)
    float m_nlc_cur_ground_speed{1.f};
    // 27.4: the hit floor is still closed (the launch not yet done, or under nlc_jump_hit_min_ms since it)
    // (review: not after the touch-down, where m_time_started is 0 again and a landing clip may carry its own hit)
    bool nlc_hit_floor_closed() const
    {
        return m_nlc_hit_min_ms && !m_nlc_touch_ms && (!m_time_started || Device.dwTimeGlobal < m_time_started + m_nlc_hit_min_ms);
    }
    void nlc_set_next_ground_speed(float k) { m_nlc_next_ground_speed = k; }
    // NLC (CHIMERA_SNORK_REDESIGN.md, "Anomalies"): a leap at an enemy beside an anomaly. The caller has tested the way against the
    // anomalies themselves: can_jump lets the closed target pass while this is on
    void nlc_permit_closed(bool on) { m_nlc_closed_ok = on; }
    // the next jump runs out only where no anomaly is on the line (its restrictions are lifted for the leap)
    void nlc_set_next_clear_runout(bool on) { m_nlc_next_clear_runout = on; }
    // why the last can_jump said no (nullptr: it did not)
    LPCSTR nlc_refuse_reason() const { return m_nlc_refuse; }
    void nlc_refuse_reset() { m_nlc_refuse = nullptr; }
    bool m_nlc_closed_ok{};
    void nlc_forget_risk() { m_nlc_risk = false; } // allowed, but it did not start
    bool m_nlc_risk{}; // the leap allowed last goes past a Springboard ( CAnomalyDetector::nlc_spring_risk )
    bool m_nlc_risk_on{}; // the running one does: the Springboards are not avoided until it ends, its roll included
    bool m_nlc_next_clear_runout{};
    bool m_nlc_clear_runout{};
    LPCSTR m_nlc_refuse{};
    // NLC: the positioning jump did not start: the stock data is put back
    void nlc_pos_disarm();
    bool nlc_pos_active() { return m_nlc_pos && is_active(); }
    bool nlc_last_was_pos() const { return m_nlc_last_pos; }
    // NLC: the in-jump hit of the current or the last jump landed (reset when the next jump starts)
    bool nlc_hit_done() const { return m_object_hitted; }
    // NLC (10.7): a clip attack-param hit landed during this jump: it is the jump's one hit (hit_test stops; the S2
    // landing after a hit applies)
    void nlc_mark_clip_hit()
    {
        m_object_hitted = true;
        m_nlc_clip_hit = true;
    }
    bool nlc_clip_hit_done() const { return m_nlc_clip_hit; }
    u8 nlc_relaunches() const { return m_nlc_relaunch; }
    // NLC (CHIMERA_SNORK_REDESIGN.md 12.4): where and when the body first touched down (the landing clip may carry it on)
    bool nlc_touched() const { return m_nlc_touch_ms != 0; }
    // NLC 22.1: between the launch and the landing (the glide phase of an active jump)
    bool nlc_in_flight() { return is_active() && m_time_started != 0 && m_anim_state_current == eStateGlide; }
    float nlc_plan_len() const { return m_nlc_plan_len; }
    const Fvector& nlc_touch_pos() const { return m_nlc_touch_pos; }
    u32 nlc_touch_ms() const { return m_nlc_touch_ms; }
    LPCSTR nlc_end_reason() const { return m_nlc_end_reason; }
    u32 nlc_time_next_allowed() const { return m_time_next_allowed; }

    virtual void load(LPCSTR section);
    virtual void reinit();
    virtual bool check_start_conditions();
    virtual void activate();
    virtual void on_release();
    virtual void on_event(ControlCom::EEventType, ControlCom::IEventData*);

    float relative_time();
    bool in_auto_aim();
    float get_auto_aim_factor() const { return m_auto_aim_factor; }
    Fvector get_jump_start_pos() const { return m_jump_start_pos; }
    // process jump
    virtual void update_frame();

    // check for distance and angle difference
    virtual bool can_jump(CObject* target);

    bool can_jump(Fvector const& target, bool const aggressive_jump);
    bool jump_intersect_geometry(Fvector const& target, CObject* ignored_object);

    // stop/break jump and all of jumping states
    virtual void stop();

    float get_max_distance() const { return m_max_distance; }
    float get_min_distance() const { return m_min_distance; }

    SControlJumpData& setup_data() { return m_data; }

    void remove_links(CObject* object);

private:
    void calculate_jump_time(Fvector const& target, bool check_force_factor);
    // service routines
    // build path after jump
    void grounding();
    // get target position according to object center point
    Fvector get_target(CObject* obj);
    // check for hit object
    void hit_test();

    // check current jump state
    bool is_on_the_ground();

    // position prediction
    Fvector predict_position(CObject* obj, const Fvector& pos);

    void start_jump(const Fvector& point);

    // animation control method
    void select_next_anim_state();

    IC bool is_flag(SControlJumpData::EFlags flag);
};

IC bool CControlJump::is_flag(SControlJumpData::EFlags flag) { return (m_data.flags.is(flag) == TRUE); }
