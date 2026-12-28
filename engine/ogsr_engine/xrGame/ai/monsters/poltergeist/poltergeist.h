#pragma once
#include "../BaseMonster/base_monster.h"
#include "../telekinesis.h"
#include "../energy_holder.h"
#include "poltergeist_look.h"
#include "script_export_space.h"

class CPhysicsShellHolder;
class CStateManagerPoltergeist;
class CPoltergeisMovementManager;
class CPolterSpecialAbility;
class CPolterTele;
class CPolterStrike; // NLC
class CPolterBrain; // NLC
class CPolterTeleFx; // NLC
class CPolterShell; // NLC
class CPolterFlame; // NLC: poltergeist_fire.h

//////////////////////////////////////////////////////////////////////////

class CPoltergeist : public CBaseMonster, public CTelekinesis, public CEnergyHolder
{
    typedef CBaseMonster inherited;
    typedef CEnergyHolder Energy;

    friend class CPoltergeisMovementManager;
    friend class CPolterTele;
    friend class CPolterStrike; // NLC
    friend class CPolterBrain; // NLC
    friend class CPolterTeleFx; // NLC
    friend class CPolterShell; // NLC

    float m_height;
    bool m_disable_hide;
    bool m_dead_always_visible;

    SMotionVel invisible_vel;

    CPolterSpecialAbility* m_flame;
    CPolterSpecialAbility* m_tele;
    CPolterStrike* m_nlc_strike; // NLC: zap or heat, poltergeist_strike.h
    CPolterBrain* m_nlc_brain; // NLC: what it does and when, poltergeist_brain.h
    CPolterShell* m_nlc_shell{}; // NLC: the stones of an electric one, poltergeist_shell.h

    enum ENlcBody : u8
    {
        eBodyNone,
        eBodyComes,
        eBodyGoes
    } m_nlc_body{eBodyNone};
    float m_nlc_body_since{}, m_nlc_body_time{}, m_nlc_goes_time{0.8f}, m_nlc_fall{1.5f}, m_nlc_fall_cfg{1.5f}, m_nlc_threat_since{};
    u32 m_nlc_fuel_told{};
    bool m_nlc_threat{};
    bool m_nlc_skin{true}, m_nlc_skin_on{}; // nlc_body_look; its body wears its own shaders now
    const void* m_nlc_skin_of{}; // that model
    float m_nlc_skin_k{}; // nlc_skin.h
    float m_nlc_dead_glow{7.f}; // s its cracks and edges glow on after its death
    float m_nlc_dead_at{-100.f};
    nlc_polter::SElecLook m_nlc_elec;
    void nlc_skin_frame(float now);

public:
    static void nlc_dead_frame(float now); // the glow of the dead goes on: the engine leaves a body alone once it rests
    static void nlc_dead_clear();

private:
    u32 nlc_look() const; // the shaders it has while it neither comes nor goes

    bool m_actor_ignore;

    TTime m_last_detection_time;
    Fvector m_last_actor_pos;
    char const* m_detection_pp_effector_name;
    u32 m_detection_pp_type_index;
    float m_detection_near_range_factor;
    float m_detection_far_range_factor;
    float m_detection_far_range;
    float m_detection_speed_factor;
    float m_detection_loose_speed;
    float m_current_detection_level;
    float m_detection_success_level;
    float m_detection_max_level;

public:
    bool m_detect_without_sight;

public:
    CPoltergeist();
    virtual ~CPoltergeist();

    bool nlc_ability(LPCSTR name, float k, float* cur) override; // NLC: per-object ability factors

    virtual void Load(LPCSTR section);
    virtual void reload(LPCSTR section);
    virtual void reinit();

    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Destroy();
    virtual void net_Relcase(CObject* O);

    virtual void UpdateCL();
    virtual void shedule_Update(u32 dt);

    void set_actor_ignore(bool const actor_ignore) { m_actor_ignore = actor_ignore; }
    bool get_actor_ignore() const { return m_actor_ignore; }

    virtual void Die(CObject* who);

    void OnDie();

    virtual CMovementManager* create_movement_manager();

    virtual void ForceFinalAnimation();

    virtual void on_activate();
    virtual void on_deactivate();
    virtual void Hit(SHit* pHDS);

    // NLC
    CPolterBrain& nlc_brain() const { return *m_nlc_brain; }
    CPolterStrike* nlc_strike() const { return m_nlc_strike; }
    CPolterShell* nlc_shell() const { return m_nlc_shell; } // null: a fire one
    CPolterFlame* nlc_fire() const; // null: an electric one
    const nlc_polter::SElecLook& nlc_elec() const { return m_nlc_elec; }
    void nlc_felt(); // the player has hit something of it
private:
    bool m_nlc_notice{};
    Fvector4 m_nlc_notice_v{}, m_nlc_notice_s{}; // m/s, and s until it notices him at that speed. 0: never
    float nlc_notices(float speed) const;

public:
    bool nlc_throw_ready() const; // it holds something it could throw at him
    bool nlc_surge_ready() const;
    bool nlc_dash_ready() const; // from farther than a surge
    void nlc_tele_info() const; // console
    void nlc_tele_fx(float now, float dt) const; // a frame of the current on what it holds
    bool nlc_restr_fighting() override; // its brain knows, not EnemyMan
    // its body: it comes and goes by a shader ( nlc_gone_deffer.h ), docs/POLTERGEIST_DESIGN.md 11.9
    void nlc_fuel(float units, float strength, u16 who); // so many units of burning fuel have hit it, nlc_flamer.h
    bool nlc_clip(u32 anim, float speed = 1.f, float from = 0.f); // one clip of an EMotionAnim, now
    float nlc_goes(); // it begins to hide: s until nothing is left of the body
    void nlc_comes(float s, float wait = 0.f); // wait: s nothing of it is seen yet
    void nlc_body_whole();
    float nlc_gone() const; // 0 the body is whole .. 1 nothing of it
    bool nlc_goes_now() const { return m_nlc_body == eBodyGoes; }
    bool nlc_not_yet(u16 killer); // CEntity::KillEntity: it has one more second
    void nlc_threat(bool on); // still hidden, but its body shows in the flames with a claw raised
    void nlc_fall(float speed) { m_nlc_fall = speed; } // the clip it shows itself with, 0: none
    float nlc_dead_glow(float now) const { return std::pow(1.f - std::clamp((now - m_nlc_dead_at) / m_nlc_dead_glow, 0.f, 1.f), 1.5f); } // like embers that go cold
    float nlc_lift() const; // m, its middle above its place while hidden
    void nlc_height(float to, float most); // it glides there
    void nlc_eaten(float& share, float& ground) override;
    bool nlc_anim_hit_blocked() override { return true; } // what its clips do is code
    void save(NET_Packet& P) override;
    void load(IReader& P) override;

    virtual void renderable_Render(u32 context_id, IRenderable* root) override;

    IC CPolterSpecialAbility* ability() { return (m_flame ? m_flame : m_tele); }
    void enable_ability(bool flag);
    bool is_ability_enabled();

    IC bool is_hidden() { return state_invisible; }

    // Poltergeist ability
    bool PhysicalImpulse(const Fvector& position); // NLC: false: nothing there to move
    void StrangeSounds(const Fvector& position);

    ref_sound m_strange_sound;

    // Movement
    Fvector m_current_position; // Позиция на ноде

    // Dynamic Height
    u32 time_height_updated;
    float target_height;

    void UpdateHeight();

    // Invisibility

    void EnableHide() { m_disable_hide = false; }
    void DisableHide() { m_disable_hide = true; }

public:
    virtual bool run_home_point_when_enemy_inaccessible() const { return false; }
    virtual bool nlc_siege_capable() const { return false; } // NLC: flies

private:
    void Hide();
    void Show();

    float m_height_change_velocity;
    u32 m_height_change_min_time;
    u32 m_height_change_max_time;
    float m_height_min;
    float m_height_max;

    float get_current_detection_level() const { return m_current_detection_level; }
    bool check_work_condition() const;
    void remove_pp_effector();
    void update_detection();

    float get_detection_near_range_factor();
    float get_detection_far_range_factor();
    float get_detection_loose_speed();
    float get_detection_far_range();
    float get_detection_speed_factor();
    float get_detection_success_level();
    float get_post_process_factor() const;

public:
#ifdef DEBUG
    virtual CBaseMonster::SDebugInfo show_debug_info();
#endif

    friend class CPolterFlame;
    DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CPoltergeist)
#undef script_type_list
#define script_type_list save_type_list(CPoltergeist)

    //////////////////////////////////////////////////////////////////////////
    // Interface
    //////////////////////////////////////////////////////////////////////////

    class CPolterSpecialAbility
{
    CParticlesObject* m_particles_object;
    CParticlesObject* m_particles_object_electro;

    LPCSTR m_particles_hidden;
    LPCSTR m_particles_damage;
    LPCSTR m_particles_death;
    LPCSTR m_particles_idle;

    ref_sound m_sound_base;
    u32 m_last_hit_frame;

protected:
    CPoltergeist* m_object;

public:
    bool m_enabled{true};

    CPolterSpecialAbility(CPoltergeist* polter);
    virtual ~CPolterSpecialAbility();

    virtual void load(LPCSTR section);
    virtual void update_schedule();
    virtual void update_frame();
    virtual void on_hide();
    virtual void on_show();
    virtual void on_destroy() {}
    virtual void on_die();
    virtual void on_hit(SHit* pHDS);
};

//////////////////////////////////////////////////////////////////////////
// TELE
//////////////////////////////////////////////////////////////////////////
class CPolterTele : public CPolterSpecialAbility
{
    typedef CPolterSpecialAbility inherited;

    xr_vector<CObject*> m_nearest;

    // external params
    float m_pmt_radius;
    float m_pmt_object_min_mass;
    u32 m_pmt_object_count;
    u32 m_pmt_raise_time_to_wait_in_objects;
    float m_pmt_distance;
    float m_pmt_object_height;
    u32 m_pmt_time_object_keep;
    float m_pmt_raise_speed;

    float m_pmt_object_collision_damage;

    ref_sound m_sound_tele_hold;
    ref_sound m_sound_tele_throw;

    // NLC: lifting is free, a throw is an attack of the brain's budget
    // how a thing flies goes by its size, not its weight: small, medium, large
    struct SNlcSize
    {
        float speed{}, damage{}, tell{}; // m/s, x Tele_Collision_Damage, s
    } m_nlc_size[3];
    float m_nlc_from[4]{}; // m3 of its bounds: the least it lifts, medium from, large from, the most
    xr_vector<shared_str> m_nlc_as[3]; // models that belong elsewhere than their bounds say
    float m_nlc_line_k{1.f}, m_nlc_blind_k{1.f}, m_nlc_blind_tell{}; // x speed with and without a free line from it to the thing, s longer without
    Fvector2 m_nlc_lead{}; // of the way to where he will be, m at most
    Fvector2 m_nlc_push{}; // m/s along and up, from a large one
    struct SNlcLine
    {
        u16 id;
        bool free;
        float at;
    };
    xr_vector<SNlcLine> m_nlc_lines;
    float m_nlc_tell{}; // s from the decision to the throw, of the one it throws
    float m_nlc_next_raise{}, m_nlc_next_look{};
    u16 m_nlc_ready{u16(-1)}; // the one it would throw
    u16 m_nlc_thrown{u16(-1)}; // the one it is throwing
    float m_nlc_throw_at{}, m_nlc_lands{}; // 0: not
    CPolterTeleFx* m_nlc_fx; // what is seen of it
    bool m_nlc_own_clod{}; // it would be a piece of the ground
    float m_nlc_tell_own{}; // the same for a stone of its shell
    bool m_nlc_nothing{}, m_nlc_own{}, m_nlc_own_flies{}; // nothing to lift here; so it could throw one of its own; it does

public:
    CPolterTele(CPoltergeist* polter);
    virtual ~CPolterTele();

    virtual void load(LPCSTR section);
    virtual void update_schedule();
    virtual void update_frame();
    virtual void on_destroy();
    virtual void on_die();

    bool nlc_ready() const { return (m_nlc_ready != u16(-1) || m_nlc_own) && m_nlc_throw_at <= 0.f && m_nlc_lands <= 0.f; } // NLC
    void nlc_fx_frame(float now, float dt);
    bool nlc_line(const CPhysicsShellHolder* O, bool look = false); // from it to a thing, a quarter of a second old at most
    void nlc_info() const; // console

private:
    u32 nlc_size(const CPhysicsShellHolder* O) const;
    bool nlc_may_lift(const CPhysicsShellHolder* O) const;
    float nlc_speed(CPhysicsShellHolder* O, bool look = false);
    void tele_find_objects(xr_vector<CObject*>& objects, const Fvector& pos);
    bool tele_raise_objects();
    bool nlc_target(CPhysicsShellHolder* O, Fvector& at, bool* seen = nullptr); // him, or something beside him if he hides
    void nlc_look();
    void nlc_throw();
    void nlc_drop();

    bool trace_object(CObject* obj, const Fvector& target);

    void deactivate();
};
