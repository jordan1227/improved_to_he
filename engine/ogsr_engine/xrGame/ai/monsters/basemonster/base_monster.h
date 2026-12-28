#pragma once

#include <map>
#include <string>
#include <type_traits>
#include "../../../CustomMonster.h"

#include "../monster_enemy_memory.h"
#include "../monster_corpse_memory.h"
#include "../monster_sound_memory.h"
#include "../monster_hit_memory.h"

#include "../monster_enemy_manager.h"
#include "../monster_corpse_manager.h"

#include "../../../step_manager.h"
#include "../monster_event_manager.h"
#include "../melee_checker.h"
#include "../monster_morale.h"

#include "../control_manager.h"
#include "../control_sequencer.h"

#include "../ai_monster_utils.h"

#include "../control_manager_custom.h"
#include "../ai_monster_shared_data.h"
#include "../monster_sound_defs.h"
#include "../monster_aura.h"
#include "../../../inventoryowner.h"
#include "../ai_monster_squad.h"

class CCharacterPhysicsSupport;
class CMonsterCorpseCoverEvaluator;
class CCoverEvaluatorFarFromEnemy;
class CCoverEvaluatorCloseToEnemy;
class CMonsterEventManager;
class CJumping;
class CControlledEntityBase;
class CMovementManager;
class IStateManagerBase;
class CAnomalyDetector;

class CControlAnimationBase;
class CControlMovementBase;
class CControlPathBuilderBase;
class CControlDirectionBase;
class CMonsterCoverManager;

class CMonsterHome;

// Lain: added
class CMonsterSquad;
class squad_grouping_behaviour;

class anti_aim_ability;

class CBaseMonster : public CCustomMonster, public CStepManager, public CInventoryOwner
{
    typedef CCustomMonster inherited;

public:
    CBaseMonster();
    virtual ~CBaseMonster();

    // NLC: per-object ability factors (docs/ALIFE_TACTICS_DESIGN.md 8). A species overrides nlc_ability: with cur set it
    // writes the named ability's current value there, otherwise it sets the ability to its first-seen (config) value
    // times k, so repeated calls never compound. false = the species has no such ability.
    // Scripts: nlc_ability_k / nlc_ability_get (script_game_object_use2.cpp).
    virtual bool nlc_ability(LPCSTR name, float k, float* cur) { return false; }
    // NLC burer pass 6: the anti-aim ability asks the species whether it sees the actor (burer: its exposure probe too)
    virtual bool nlc_anti_aim_sees_actor();

protected:
    std::map<std::string, float> m_nlc_abil_base;
    template <class T>
    bool nlc_abil(LPCSTR name, LPCSTR want, T& member, float k, float* cur)
    {
        if (xr_strcmp(name, want))
            return false;
        auto it = m_nlc_abil_base.find(want);
        if (it == m_nlc_abil_base.end())
            it = m_nlc_abil_base.emplace(want, float(member)).first;
        if (cur)
        {
            *cur = float(member);
            return true;
        }
        const float v = it->second * k;
        if constexpr (std::is_integral_v<T>)
            member = T(v + 0.5f);
        else
            member = v;
        return true;
    }

public:

public:
    virtual Feel::Sound* dcast_FeelSound() { return this; }
    virtual CCharacterPhysicsSupport* character_physics_support() { return m_pPhysics_support; }
    virtual CPHDestroyable* ph_destroyable();
    virtual CEntityAlive* cast_entity_alive() { return this; }
    virtual CEntity* cast_entity() { return this; }
    virtual CPhysicsShellHolder* cast_physics_shell_holder() { return this; }
    virtual CParticlesPlayer* cast_particles_player() { return this; }
    virtual CCustomMonster* cast_custom_monster() { return this; }
    virtual CScriptEntity* cast_script_entity() { return this; }
    virtual CBaseMonster* cast_base_monster() { return this; }

    virtual CInventoryOwner* cast_inventory_owner() { return this; }
    virtual bool unlimited_ammo() { return false; }
    virtual CGameObject* cast_game_object() { return this; }

public:
    virtual void Die(CObject* who);
    virtual void HitSignal(float amount, Fvector& vLocalDir, CObject* who, s16 element);
    virtual void Hit(SHit* pHDS);
    virtual void PHHit(SHit& H);
    virtual void SelectAnimation(const Fvector& _view, const Fvector& _move, float speed);

    virtual void Load(LPCSTR section);
    virtual void PostLoad(LPCSTR);
    virtual DLL_Pure* _construct();

    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Destroy();
    virtual void net_Save(NET_Packet& P);
    virtual BOOL net_SaveRelevant();
    virtual void net_Export(CSE_Abstract* E);
    virtual void net_Relcase(CObject* O);

    // save/load server serialization
    virtual void save(NET_Packet& output_packet) { inherited::save(output_packet); }
    virtual void load(IReader& input_packet) { inherited::load(input_packet); }

    virtual void UpdateCL();
    virtual void shedule_Update(u32 dt);

    virtual void InitThink() {}
    virtual void Think();
    virtual void reinit();
    virtual void reload(LPCSTR section);

    virtual void init() {}

    virtual void feel_sound_new(CObject* who, int eType, CSound_UserDataPtr user_data, const Fvector& Position, float power);
    virtual BOOL feel_vision_isRelevant(CObject* O);
    virtual BOOL feel_touch_on_contact(CObject* O);
    virtual BOOL feel_touch_contact(CObject*);

    virtual bool useful(const CItemManager* manager, const CGameObject* object) const;
    virtual float evaluate(const CItemManager* manager, const CGameObject* object) const;

    virtual void OnEvent(NET_Packet& P, u16 type);
    virtual void OnHUDDraw(CCustomHUD* hud, u32 context_id, IRenderable* root) override { return inherited::OnHUDDraw(hud, context_id, root); }
    virtual u16 PHGetSyncItemsNumber() { return inherited::PHGetSyncItemsNumber(); }
    virtual CPHSynchronize* PHGetSyncItem(u16 item) { return inherited::PHGetSyncItem(item); }
    virtual void PHUnFreeze() { return inherited::PHUnFreeze(); }
    virtual void PHFreeze() { return inherited::PHFreeze(); }
    virtual BOOL UsedAI_Locations() { return inherited::UsedAI_Locations(); }

    virtual const SRotation Orientation() const { return inherited::Orientation(); }
    virtual void renderable_Render(u32 context_id, IRenderable* root) override { inherited::renderable_Render(context_id, root); }

    virtual void on_restrictions_change();

    virtual void SetAttackEffector();

    virtual void update_fsm();

    virtual void post_fsm_update();
    void squad_notify();

    virtual bool IsTalkEnabled() { return false; }

    virtual void HitEntity(const CEntity* pEntity, float fDamage, float impulse, Fvector& dir, ALife::EHitType hit_type = ALife::eHitTypeWound, bool draw_hit_marks = true);
    virtual void HitEntityInJump(const CEntity* pEntity) {}

    virtual void on_before_sell(CInventoryItem* item);
    float GetSatiety() { return 0.5f; }
    void ChangeSatiety(float v) {}
    // ---------------------------------------------------------------------------------
    // Process scripts
    // ---------------------------------------------------------------------------------
    virtual bool bfAssignMovement(CScriptEntityAction* tpEntityAction);
    bool AssignGamePathIfNeeded(Fvector target_pos, u32 level_vertex);
    virtual bool bfAssignObject(CScriptEntityAction* tpEntityAction);
    virtual bool bfAssignWatch(CScriptEntityAction* tpEntityAction);
    virtual bool bfAssignAnimation(CScriptEntityAction* tpEntityAction);
    virtual bool bfAssignMonsterAction(CScriptEntityAction* tpEntityAction);
    virtual bool bfAssignSound(CScriptEntityAction* tpEntityAction);

    virtual void vfFinishAction(CScriptEntityAction* tpEntityAction);

    virtual void ProcessScripts();

    virtual CEntity* GetCurrentEnemy();
    virtual CEntity* GetCurrentCorpse();
    virtual int get_enemy_strength();

    virtual void SetScriptControl(const bool bScriptControl, shared_str caSciptName);

    virtual void SetEnemy(const CEntityAlive* sent);
    bool m_force_real_speed;
    bool m_script_processing_active;
    bool m_script_state_must_execute;

    virtual void jump(const Fvector& position, float factor) {}

    bool m_skip_transfer_enemy;
    IC void skip_transfer_enemy(bool value) { m_skip_transfer_enemy = value; }

    IC int Rank() { return m_rank; }

    //----------------------------------------------------------------------------------

    virtual void SetTurnAnimation(bool turn_left);

    // установка специфических анимаций
    virtual void CheckSpecParams(u32 /**spec_params/**/) {}
    virtual void ForceFinalAnimation() {}
    virtual void LookPosition(Fvector to_point, float angular_speed = PI_DIV_3); // каждый монстр может по-разному реализвать эту функ (e.g. кровосос с поворотом головы и т.п.)

    // Team
    virtual void ChangeTeam(int team, int squad, int group);

    // ---------------------------------------------------------------------------------
    // Abilities
    // ---------------------------------------------------------------------------------
    virtual bool ability_invisibility() { return false; }
    virtual bool ability_can_drag() { return false; }
    virtual bool ability_psi_attack() { return false; }
    virtual bool ability_earthquake() { return false; }
    virtual bool ability_can_jump() { return false; }
    virtual bool ability_distant_feel() { return false; }
    virtual bool ability_run_attack() { return false; }
    virtual bool ability_rotation_jump() { return false; }
    virtual bool ability_jump_over_physics() { return false; }
    virtual bool ability_pitch_correction() { return true; }
    // ---------------------------------------------------------------------------------

    virtual void event_on_step() {}
    virtual void on_threaten_execute() {}
    // ---------------------------------------------------------------------------------
    // Memory
    void UpdateMemory();

    // Cover
    bool GetCorpseCover(Fvector& position, u32& vertex_id);
    bool GetCoverFromEnemy(const Fvector& enemy_pos, Fvector& position, u32& vertex_id);
    bool GetCoverFromPoint(const Fvector& pos, Fvector& position, u32& vertex_id, float min_dist, float max_dist, float radius);
    bool GetCoverCloseToPoint(const Fvector& dest_pos, float min_dist, float max_dist, float deviation, float radius, Fvector& position, u32& vertex_id);

    // Movement Manager
protected:
    CControlPathBuilder* m_movement_manager;

protected:
    virtual CMovementManager* create_movement_manager();
    
    // --------------------------------------------------------------------------------------
    // Monster Settings
    SMonsterSettings m_current_settings;

    // members
public:
    void set_force_anti_aim(bool force_anti_aim) { m_force_anti_aim = force_anti_aim; }
    bool get_force_anti_aim() const { return m_force_anti_aim; }

    void settings_read(CInifile* ini, LPCSTR section, SMonsterSettings& data);
    void settings_load(LPCSTR section);
    void settings_overrides();

    SMonsterSettings& db() { return (m_current_settings); }

    // NLC: stalkers do not ignore this monster inside this distance (nlc_npc_threat_dist, 0 = the stalker's
    // max_ignore_distance only); docs/damage_model/DESIGN_npc_aim_vs_mutants.md 6 B1
    float m_nlc_npc_threat_dist{};
    float m_nlc_npc_aim_cone{}; // nlc_npc_aim_cone, degrees: extra stalker dispersion against this monster inside its threat distance
    float nlc_npc_aim_cone() const { return m_nlc_npc_aim_cone; }
    float nlc_npc_threat_dist() const { return m_nlc_npc_threat_dist; }
    // --------------------------------------------------------------------------------------

    CCharacterPhysicsSupport* m_pPhysics_support;

    CMonsterCorpseCoverEvaluator* m_corpse_cover_evaluator;
    CCoverEvaluatorFarFromEnemy* m_enemy_cover_evaluator;
    CCoverEvaluatorCloseToEnemy* m_cover_evaluator_close_point;

    // ---------------------------------------------------------------------------------
    IStateManagerBase* StateMan;
    // ---------------------------------------------------------------------------------

    CMonsterEnemyMemory EnemyMemory;
    CMonsterSoundMemory SoundMemory;
    CMonsterCorpseMemory CorpseMemory;
    CMonsterHitMemory HitMemory;

    CMonsterEnemyManager EnemyMan;
    CMonsterCorpseManager CorpseMan;

    const CEntityAlive* EatedCorpse;
    // Lain: added
    bool check_eated_corpse_draggable();
    virtual bool is_base_monster_with_enemy() { return EnemyMan.get_enemy() != NULL; }

    bool hear_dangerous_sound;
    bool hear_interesting_sound;

    // -----------------------------------------------------------------------------
    CMonsterEventManager EventMan;
    // -----------------------------------------------------------------------------

    CMeleeChecker MeleeChecker;
    CMonsterMorale Morale;

    // -----------------------------------------------------------------------------

    CMonsterCoverManager* CoverMan;

    // -----------------------------------------------------------------------------

    CControlledEntityBase* m_controlled;

    // -----------------------------------------------------------------------------
    enum EMonsterType
    {
        eMonsterTypeUniversal = u32(0),
        eMonsterTypeIndoor,
        eMonsterTypeOutdoor,
    } m_monster_type;

    // -----------------------------------------------------------------------------
    // Home
    CMonsterHome* Home;

private:
    bool m_force_anti_aim;

    //	//-----------------------------------------------------------------
    //	// Spawn Inventory Item
    //	//-----------------------------------------------------------------
    // private:
    //	LPCSTR					m_item_section;
    //	float					m_spawn_probability;

    //--------------------------------------------------------------------
    // Berserk
    //--------------------------------------------------------------------
public:
    bool script_berserk{};
    bool berserk_always;

    //--------------------------------------------------------------------
    // Panic Threshold (extension for scripts)
    //--------------------------------------------------------------------

    float m_default_panic_threshold;
    IC void set_custom_panic_threshold(float value);
    IC void set_default_panic_threshold();
    //--------------------------------------------------------------------

    //////////////////////////////////////////////////////////////////////////
    // -----------------------------------------------------------------------------
    // Special Services (refactoring needed)

    void on_kill_enemy(const CEntity* obj);
    void Hit_Psy(CObject* object, float value);
    void Hit_Wound(CObject* object, float value, const Fvector& dir, float impulse);
    CParticlesObject* PlayParticles(const shared_str& name, const Fvector& position, const Fvector& dir, BOOL auto_remove = TRUE, BOOL xformed = TRUE);
    void load_effector(LPCSTR section, LPCSTR line, SAttackEffector& effector);

    // --------------------------------------------------------------------------------------
    // Kill From Here
    // --------------------------------------------------------------------------------------
    // State flags
    bool m_bDamaged;
    bool m_bAngry;
    bool m_bGrowling;
    bool m_bAggressive;
    bool m_bSleep;
    bool m_bRunTurnLeft;
    bool m_bRunTurnRight;

    void set_aggressive(bool val = true) { m_bAggressive = val; }

    //---------------------------------------------------------------------------------------

    u32 m_prev_sound_type;
    u32 get_attack_rebuild_time();

    IC virtual EAction CustomVelocityIndex2Action(u32 velocity_index) { return ACT_STAND_IDLE; }
    virtual void TranslateActionToPathParams();

    bool state_invisible;

    void set_action(EAction action);
    void set_state_sound(u32 type, bool once = false);
    IC void fall_asleep() { m_bSleep = true; }
    IC void wake_up() { m_bSleep = false; }

    // Temp
    u32 m_time_last_attack_success;
    int m_rank;
    float m_melee_rotation_factor;

private:
    bool ignore_collision_hit;

public:
    IC void set_ignore_collision_hit(bool value) { ignore_collision_hit = value; }
    // -----------------------------------------------------------------------------
    //////////////////////////////////////////////////////////////////////////

public:
    CControl_Manager& control() { return (*m_control_manager); }

    CControlAnimationBase& anim() { return (*m_anim_base); }
    CControlMovementBase& move() { return (*m_move_base); }
    CControlPathBuilderBase& path() { return (*m_path_base); }
    CControlDirectionBase& dir() { return (*m_dir_base); }

    CControlManagerCustom& com_man() { return m_com_manager; }

    virtual bool check_start_conditions(ControlCom::EControlType);
    virtual void on_activate_control(ControlCom::EControlType) {}

protected:
    CControl_Manager* m_control_manager;

    CControlAnimationBase* m_anim_base;
    CControlMovementBase* m_move_base;
    CControlPathBuilderBase* m_path_base;
    CControlDirectionBase* m_dir_base;

    CControlManagerCustom m_com_manager;

    virtual void create_base_controls();

    //////////////////////////////////////////////////////////////////////////
    // Critical Wounded
    //////////////////////////////////////////////////////////////////////////
    enum
    {
        critical_wound_type_head = u32(0),
        critical_wound_type_torso,
        critical_wound_type_legs
    };

    virtual void load_critical_wound_bones();
    virtual bool critical_wound_external_conditions_suitable();
    virtual void critical_wounded_state_start();

    void fill_bones_body_parts(LPCSTR body_part, CriticalWoundType wound_type);

    LPCSTR m_critical_wound_anim_head{};
    LPCSTR m_critical_wound_anim_torso{};
    LPCSTR m_critical_wound_anim_legs{};

    //////////////////////////////////////////////////////////////////////////
    // NLC: external stagger and movement slow (pseudogiant stomp)
    //////////////////////////////////////////////////////////////////////////
private:
    s8 m_nlc_stagger_state{-1}; // -1 = not resolved, 0 = no usable anim, 1 = m_nlc_stagger_anim valid
    LPCSTR m_nlc_stagger_anim{};
    float m_nlc_slow_k{};
    u32 m_nlc_slow_start{};
    u32 m_nlc_slow_end{};
    float m_nlc_slow_recover{0.25f}; // share of the slow time spent recovering
    float m_nlc_time_k{1.f}; // NLC flytrap: playback factor of the natural-speed clips (attacks, idles) until m_nlc_time_end
    u32 m_nlc_time_end{};
    float m_nlc_speed_base{1.f}; // section key move_speed_k (movement + clip speed together)
    float m_nlc_speed_bonus{1.f}; // persistent multiplier (pseudogiant rage)
    float m_nlc_haste_k{1.f}; // temporary multiplier (pseudogiant charge)
    u32 m_nlc_haste_end{};

public:
    void nlc_set_speed_bonus(float k) { m_nlc_speed_bonus = k; }
    void nlc_set_speed_base(float k) { m_nlc_speed_base = k; }
    void nlc_set_haste(float k, u32 time_ms)
    {
        m_nlc_haste_k = k;
        m_nlc_haste_end = Device.dwTimeGlobal + time_ms;
    }
    void nlc_clear_haste() { m_nlc_haste_end = 0; }
    // forces the damaged walk/run (clips + velocities) for time_ms, on top of the DamagedThreshold health rule
    void nlc_force_damaged(u32 time_ms) { m_nlc_damaged_until = Device.dwTimeGlobal + time_ms; }
    // attack run substate: path to this point instead of the enemy (e.g. a locked charge line)
    virtual bool nlc_run_target_override(Fvector& position, u32& vertex) { return false; }
    // NLC polish pass 5: the override point is a short manoeuvre: go exactly there (no cover point in its place, the
    // path rebuilt at once)
    virtual bool nlc_run_override_exact() const { return false; }

private:
    u32 m_nlc_damaged_until{};

public:
    // called from Hit with the health actually lost (fraction of max health)
    virtual void nlc_on_health_lost(const CObject* who, float fraction) {}
    // plays the species' critical-hit animation (torso, legs, head key order), ignoring the threshold
    bool nlc_stagger(float speed_k = 1.f);
    // plays the stagger `count` times in a row (controller thrall release), speed_k < 1 = slower
    void nlc_stagger_repeat(u32 count, float speed_k);
    void nlc_update_stagger_repeat();

private:
    u32 m_nlc_stagger_left{};
    float m_nlc_stagger_speed{1.f};
    u32 m_nlc_stagger_until{}; // a stagger that cannot start by then (running, busy sequencer) is dropped

    LPCSTR nlc_stagger_clip(); // the species' critical-hit animation, null = none

    //////////////////////////////////////////////////////////////////////////
    // NLC: thrown into the air by the Springboard ( docs/ANOMALY_VISUALS_DESIGN.md 5.3f ). The stagger control holds the path, the
    // attacks and the clip, the physics flies the body
    //////////////////////////////////////////////////////////////////////////
    struct
    {
        u32 at{}; // the throw, 0 = none
        u32 time{}; // ms it should take
        u32 end{}; // after the landing: when the AI gets the body back, 0 = still in the air
        float y{}, top{};
        LPCSTR land{}; // clip after the landing, null = none
        float land_k{1.f}; // its speed
        float blend{}; // rate the clips of the flight blend with, per s, 0 = their own
        Fvector side{}; // the throw's speed over the ground
        LPCSTR stand{}; // key nlc_thrown_stand_anim: the landing clip when it does not come down moving forwards or there is no room; null = land
        float run{}; // key nlc_thrown_run_out: m the landing clip goes on along the flight, 0 = it plays where the body came down
        Fvector down{}; // where it came down
        LPCSTR tag{"springboard"}; // of its lines in the log
    } m_nlc_fly;
    u32 m_nlc_fly_ready{}; // not thrown again before by the same zone
    u16 m_nlc_fly_zone{u16(-1)};
    u32 m_nlc_fly_ready2{}; // the same for the zone before
    u16 m_nlc_fly_zone2{u16(-1)};
    void nlc_fly_update();

    // NLC: a Greedy holds it by the legs ( docs/ANOMALY_VISUALS_DESIGN.md 5.22, build 3 ). A species with the clip that drags a body backwards leans
    // against it with that; the others keep their own movement, slowed almost to a stand
    struct
    {
        u32 at{}, until{}; // 0 = nobody holds it; until: the hold is renewed every frame
        u32 frame{}; // ... the last time in this one: a single long frame is no reason to let go
        bool clip{};
        float pace{0.5f}; // m/s its feet make in that clip
        LPCSTR away{}; // no such clip: it turns its back on the hole and struggles on the spot in this one
        u32 reel{}; // until then it reels in its stagger clip
        bool heaved{};
        Fvector face{};
    } m_nlc_grip;
    void nlc_grip_update();

public:
    LPCSTR nlc_throw_refused(u16 zone, bool cuts_charge = false); // why it cannot be thrown now, null = it can
    bool nlc_throw(const Fvector& velocity, float time, u16 zone, LPCSTR tag = "springboard", bool cuts_charge = false); // time = s until it is down again
    void nlc_throw_on(const Fvector& velocity, float time); // carried until now ( by a Whirligig ), from here on it flies by itself
    LPCSTR nlc_grip(); // why it cannot be held now, null = it is held
    bool nlc_grip_hold(const Fvector& hole, float heave, float pull, bool lost = false); // every frame. heave: 0 .. 1, pull: m/s in a heave; lost: it is dragged in. false = it is free
    void nlc_grip_end();
    bool nlc_gripped() const { return m_nlc_grip.at != 0; }
    LPCSTR nlc_grip_how() const { return m_nlc_grip.away ? m_nlc_grip.away : m_nlc_grip.clip ? "stand_drag_0" : "only slowed"; }
    bool nlc_thrown() const { return m_nlc_fly.at && !m_nlc_fly.end; } // in the air
    bool nlc_rolling(); // down again, the landing clip carries it along a line, also after a leap of its own: nothing may take its path away
    bool nlc_throw_clips() const { return m_nlc_fly.at && m_nlc_fly.blend > 0.f; } // in the air or landing, species with nlc_thrown_blend

    // k = fraction of speed removed (0..0.9), fades out over the last quarter of time_ms
    void nlc_apply_move_slow(float k, u32 time_ms, float hold = 0.75f); // hold: share of the time at full strength, the rest recovers linearly
    float nlc_move_speed_k() const;
    float nlc_move_speed_k_unslowed() const; // NLC flytrap: the same without the timed slow (haste, rage, dodge only)
    // NLC flytrap: every natural-speed clip (not only the movement ones) plays at k for time_ms; renewed by the zone
    void nlc_set_time_k(float k, u32 time_ms, bool log = false)
    {
        m_nlc_time_k = k;
        m_nlc_time_end = Device.dwTimeGlobal + time_ms;
        if (log)
            m_nlc_time_log_end = Device.dwTimeGlobal + 3000; // longer than the factor: gaps in the renewal show as k 1.00
    }
    u32 m_nlc_time_log_end{}; // NLC flytrap: CControlAnimation::play writes [flytrap_anim] lines until then
    float m_nlc_jump_k{1.f}; // NLC flytrap: time factor of the jump in flight (CControlJump::nlc_launch); the zone sets gravity k^2 g
    u32 m_nlc_jump_air_frame{u32(-1)}; // NLC flytrap: the frame the airborne gravity was last undone (overlapping zones: once)
    float nlc_flytrap_k() const { return Device.dwTimeGlobal < m_nlc_time_end ? m_nlc_time_k : 1.f; }
    float nlc_time_k() const { return std::min(nlc_flytrap_k(), nlc_cold_time_k()); } // and what freezes to death in Snezhnaya

    // threaten (stomp) control hooks: skip the facing check / scale the animation speed
    virtual bool threaten_skip_facing() { return false; }
    virtual float threaten_anim_speed_k() { return 1.f; }

    //////////////////////////////////////////////////////////////////////////

public:
    virtual void on_attack_on_run_hit() {}

//////////////////////////////////////////////////////////////////////////
// DEBUG stuff
#ifdef DEBUG
public:
    struct SDebugInfo
    {
        bool active;
        float x;
        float y;
        float delta_y;
        u32 color;
        u32 delimiter_color;

        SDebugInfo() : active(false) {}
        SDebugInfo(float px, float py, float dy, u32 c, u32 dc) : active(true), x(px), y(py), delta_y(dy), color(c), delimiter_color(dc) {}
    };

    u8 m_show_debug_info; // 0 - none, 1 - first column, 2 - second column
    void set_show_debug_info(u8 show = 1) { m_show_debug_info = show; }
    virtual SDebugInfo show_debug_info();

    void debug_fsm();
#endif

#ifdef DEBUG
    virtual void debug_on_key(int key) {}
#endif
    //////////////////////////////////////////////////////////////////////////

public:
    bool is_jumping();

    //-------------------------------------------------------------------
    // CBaseMonster's      Steering Behaviour
    //-------------------------------------------------------------------
public:
    steering_behaviour::manager* get_steer_manager();

    float get_feel_enemy_who_just_hit_max_distance() { return m_feel_enemy_who_just_hit_max_distance; }
    float get_feel_enemy_who_made_sound_max_distance() { return m_feel_enemy_who_made_sound_max_distance; }
    float get_feel_enemy_max_distance() { return m_feel_enemy_max_distance; }
    virtual bool can_use_agressive_jump(const CObject*) { return false; }

private:
    steering_behaviour::manager* m_steer_manager;
    squad_grouping_behaviour* m_grouping_behaviour; // freed by manager

    void update_enemy_accessible_and_at_home_info();
    // updates position by applying little "pushing" force
    // so that monsters rarely intersect
    void update_pos_by_grouping_behaviour();
    TTime m_last_grouping_behaviour_update_tick;

    float m_feel_enemy_who_made_sound_max_distance;
    float m_feel_enemy_who_just_hit_max_distance;
    float m_feel_enemy_max_distance;

    //-------------------------------------------------------------------
    // CBaseMonster's  Atack on Move Parameters
    //-------------------------------------------------------------------
public:
    struct attack_on_move_params_t
    {
        bool enabled;
        float max_go_close_time;
        float far_radius;
        float prepare_radius;
        float prepare_time;
        float attack_radius;
        float update_side_period;
        float prediction_factor;
        float close_melee_dist; // NLC: "aom_close_melee_dist", 0 = off
    };

    bool can_attack_on_move();
    // NLC: attack-on-move monsters fall back to the standing melee state when the enemy is
    // closer than aom_close_melee_dist (or keep it once started); classic melee then ends past MaxAttackDist
    bool aom_close_melee_allowed(bool continuing);
    float aom_close_melee_dist() const { return m_attack_on_move_params.enabled ? m_attack_on_move_params.close_melee_dist : 0.f; } // NLC
    float get_attack_on_move_max_go_close_time();
    float get_attack_on_move_far_radius();
    float get_attack_on_move_attack_radius();
    float get_attack_on_move_update_side_period();
    float get_attack_on_move_prediction_factor();
    float get_attack_on_move_prepare_radius();
    float get_attack_on_move_prepare_time();

    bool enemy_accessible();
    bool at_home();

protected:
    attack_on_move_params_t m_attack_on_move_params;

    //-------------------------------------------------------------------
    // CBaseMonster's  Auras
    //-------------------------------------------------------------------
public:
    float get_psy_influence();
    float get_radiation_influence();
    float get_fire_influence();
    void play_detector_sound();

    enum EAuraType
    {
        eAuraTypeBase = 0,
        eAuraTypePsy,
        eAuraTypeFire,
        eAuraTypeRad,
    };

    void enable_aura(EAuraType aura_type, bool enable);
    bool is_aura_enabled(EAuraType aura_type);

private:
    monster_aura m_psy_aura;
    monster_aura m_radiation_aura;
    monster_aura m_fire_aura;
    monster_aura m_base_aura;

protected:
    //-------------------------------------------------------------------
    // CBaseMonster's  Anti-Aim Ability
    //-------------------------------------------------------------------
    anti_aim_ability* m_anti_aim;

private:
    pcstr m_head_bone_name;
    pcstr m_left_eye_bone_name;
    pcstr m_right_eye_bone_name;

public:
    pcstr get_head_bone_name() const { return m_head_bone_name; }
    anti_aim_ability* get_anti_aim() { return m_anti_aim; }

private:
    void update_eyes_visibility();
    float get_screen_space_coverage_diagonal();

    void GenerateNewOffsetFromLeader();
    u32 m_offset_from_leader_chosen_tick;
    Fvector m_offset_from_leader;

    // very special copies, used when pos is not on ai-map
    // in that situation m_action_target_node is close node
    Fvector m_action_target_pos;
    u32 m_action_target_node;

    TTime m_first_tick_enemy_inaccessible;
    TTime m_last_tick_enemy_inaccessible;
    TTime m_first_tick_object_not_at_home;

public:
    // NLC: why the current enemy counts as inaccessible (last update), for diagnostics
    enum ENlcInaccessible : u8
    {
        eNlcAccessible = 0,
        eNlcInaccessibleHigh, // far above/below its ai-map vertex (roof, ledge)
        eNlcInaccessibleOffMap, // more than 1.2 m off its ai-map vertex (crate, vehicle)
        eNlcInaccessibleHome, // outside this monster's home restrictor
        eNlcInaccessibleRestrictor, // no accessible point within 1.5 m (restrictor, anomaly)
        eNlcInaccessibleVertexPos,
        eNlcInaccessibleVertexId,
    };
    u8 nlc_inaccessible_reason() const { return m_nlc_inaccessible_reason; }

private:
    u8 m_nlc_inaccessible_reason{eNlcAccessible};

public:
    virtual bool run_home_point_when_enemy_inaccessible() const { return true; }
    virtual bool need_shotmark() const { return true; }

    //////////////////////////////////////////////////////////////////////////
    // NLC: siege of an elevated enemy (docs/DESIGN_monster_elevation_siege.md). Config
    // [monster_elevation] in game_relations.ltx, the same keys override per monster section.
    //////////////////////////////////////////////////////////////////////////
public:
    // species without the attack substate or with their own logic return false
    virtual bool nlc_siege_capable() const { return true; }
    // the attack state machine owns a siege substate (CStateMonsterAttackSiege)
    void nlc_siege_register() { m_nlc_siege_supported = true; }
    bool nlc_siege_wanted() const { return m_nlc_siege.want; }
    LPCSTR nlc_siege_end_reason() const { return m_nlc_siege.end_reason; } // 17.3: null while only the want flag flickers
    bool nlc_siege_active() const { return m_nlc_siege.active; }
    void nlc_siege_begin();
    void nlc_siege_execute();
    void nlc_siege_end(bool clear_anim = true);
    // hooks: a heard sound (feel_sound_new, before the faint-shot return), a near miss and a bolt
    // (nlc_stealth, main thread), a squad mate died (Die)
    void nlc_siege_on_noise(const CObject* who, int sound_type, const Fvector& position, float power);
    void nlc_siege_on_near_miss(const Fvector& origin);
    bool nlc_siege_on_bolt(const Fvector& position);
    // NLC siege pass 3: pack losses per enemy (any state, across siege restarts; squad mates and the same class nearby)
    void nlc_pack_loss_notify(CObject* who);
    bool nlc_pack_loss_counts(u16 enemy_id); // non-const: EnemyMan.get_enemy() has no const overload
    void nlc_pack_loss_add(u16 enemy_id, u8 pack_n);
    bool m_nlc_no_pack_loss{}; // a psy dog's phantom: its death is no pack loss (script phantoms: nlc_phantom())
    // NLC siege pass 3: static line from `from` to `to` seen through materials by their transparency (the siege rule)
    bool nlc_siege_see_through(const Fvector& from, const Fvector& to) const;
    bool nlc_siege_soft_hold() const { return m_nlc_siege.active && m_nlc_siege.soft; }

    // a point on the ai-map reachable for this monster at or near `wanted` (also used by the controller)
    bool nlc_point_on_map(const Fvector& wanted, Fvector& pos, u32& node) const;
    // static-geometry line from `feet` + eye_height to the enemy's chest
    bool nlc_los_to(const Fvector& feet, const CEntityAlive* enemy, float eye_height) const;
    // the siege's hidden test for species tactics: can the enemy see a monster standing at `feet`
    bool nlc_hidden_test_visible(const Fvector& feet, const CEntityAlive* enemy) const { return nlc_siege_visible(feet, enemy); }
    // a bloodsucker's ambush hold: siege active, not fled, holding a hidden point or moving there unseen
    bool nlc_siege_hidden_hold() const;
    bool nlc_siege_perch() const { return m_nlc_siege.active && m_nlc_siege.perch; } // NLC: holding a perch-strike spot
    // NLC: arrived at the perch-strike spot and holding it
    bool nlc_siege_perch_holding() const { return m_nlc_siege.active && m_nlc_siege.perch && m_nlc_siege.move == eNlcSiegeHold; }
    // NLC: leave the perch-strike spot: the siege picks a hidden point next (the species blocks the perch strike itself)
    void nlc_siege_perch_abandon();
    // NLC: a species that can jump up at a perched enemy goes to strike_dist from its ground point instead of hiding.
    // The base version (siege pass 2) serves every species with elev_jump = true, using its own jump_* keys.
    virtual bool nlc_siege_perch_strike(const CEntityAlive* enemy, float& strike_dist);
    // NLC: shot at the perch-strike spot: the species stops using it for a while
    virtual void nlc_siege_perch_shot();
    // NLC siege pass 2: the siege for scripts: 0 none, 1 besieging, 2 watcher peeking, 3 perch strike, 4 fled
    u8 nlc_siege_script_state() const;
    u16 nlc_siege_enemy_id() const { return m_nlc_siege.active ? m_nlc_siege.enemy_id : u16(-1); }
    // NLC siege pass 2: a stock run-away was requested (flee dead end, statue reaction): true once, then cleared
    bool nlc_take_run_away();
    // NLC siege pass 2: a dead-end flee hands over to the stock run-away; no siege meanwhile
    bool nlc_siege_stock_flee() const { return Device.dwTimeGlobal < m_nlc_siege.stock_flee_until; }
    // NLC: a point the enemy cannot see the monster at although in its line of sight (a cloaked bloodsucker far enough)
    virtual bool nlc_siege_cloak_hidden(const Fvector& feet, const CEntityAlive* enemy) const { return false; }
    // NLC: CControlJump ignores velocity bounces this long after takeoff (0 = stock)
    // (species section nlc_jump_bounce_grace_ms, docs/CHIMERA_SNORK_HOP_DESIGN.md 3.1; the bloodsucker keeps its own)
    virtual u32 nlc_jump_bounce_grace() const { return m_nlc_pos_p.bounce_grace; }
    // NLC: a forced (faster) jump keeps at least this takeoff speed upward, m/s (0 = stock; nlc_jump_min_vy)
    virtual float nlc_jump_min_vy() const { return m_nlc_pos_p.min_vy; }
    bool nlc_jump_min_vy_all() const { return m_nlc_pos_p.min_vy_all && m_nlc_pos_p.min_vy > 0.f; }
    float nlc_prepare_land_speed() const { return m_nlc_pos_p.prepare_land_speed; } // 27.4
    bool nlc_aom_commit() const { return m_nlc_pos_p.aom_commit; } // 28.1
    // 30.1: nlc_aom_prefer = chance, dist: per go_close phase, no pounce inside dist when the roll wins (a running bite)
    float nlc_aom_prefer_chance() const { return m_nlc_pos_p.aom_prefer.x; }
    float nlc_aom_prefer_dist() const { return m_nlc_pos_p.aom_prefer.y; }
    float nlc_aom_runup_dist() const { return m_nlc_pos_p.aom_runup; } // 32.1
    LPCSTR m_nlc_jump_tag{}; // 30.2: set by a species state right before its jump call (static string), for the [jump_hit] log
    u32 m_nlc_jump_tag_at{}; // 30.2 (review): when it was set; a tag older than 300 ms at the jump start is stale
    // NLC 31.1: the attack-on-move bite is playing (the standing melee waits for it); the 30.1 roll kept over a melee
    // interlude (the AOM state left at m_nlc_aom_left_at with m_nlc_aom_prefer_kept)
    bool m_nlc_aom_biting{};
    bool m_nlc_aom_prefer_kept{};
    u32 m_nlc_aom_left_at{};
    // NLC 32.1: the approach prefers the running bite until this time (refreshed by the AOM state while it does; it outlives
    // a standing-melee interlude); check_start_conditions refuses stock jumps inside nlc_aom_prefer dist meanwhile
    u32 m_nlc_aom_prefer_until{};
    virtual bool nlc_jump_in_flight() const; // NLC 22.1 (nlc_jump_hold_path)
    // NLC: CControlJump's time divisor for an unforced jump (stock: jump_factor; lower = a longer, higher arc); a
    // positioning leg uses its own rolled factor while it is checked and while it flies
    virtual float nlc_jump_factor(float base) const;
    // NLC S2: the landing clip of an attack jump that hit (invalid = the stock landing; nlc_jump_ground_on_hit)
    virtual MotionID nlc_jump_ground_on_hit() const { return m_nlc_pos.ground_on_hit; }
    // NLC tushkano overhaul (docs/TUSHKANO_REDESIGN_DESIGN.md): CControlJump::hit_test hits only from this relative
    // flight time on (0 = stock: the first frame in range, even before liftoff)
    virtual float nlc_jump_hit_min_rel() const { return 0.f; }
    // NLC: CControlJump::hit_test's field of hit, half angles in rad (stock PI/6 each)
    virtual float nlc_jump_hit_yaw() const { return PI_DIV_6; }
    virtual float nlc_jump_hit_pitch() const { return PI_DIV_6; }
    // NLC: diagnostics, each distance-and-angle jump hit test reports its geometry (rad)
    virtual void nlc_jump_hit_probe(float dist, float dyaw, float dpitch) {}
    // NLC: CControlAnimationBase::check_hit drops attack-param hit events while true (a clip shared by a jump glide)
    // (base: nlc_jump_clip_hit = false gives a jump one hit, from whichever source lands first: a clip hit after the
    // in-jump hit is dropped; docs/CHIMERA_SNORK_HOP_DESIGN.md 10.7)
    virtual bool nlc_anim_hit_blocked();
    // NLC: check_hit landed a clip hit; during a jump (nlc_jump_clip_hit = false) it becomes the jump's one hit
    void nlc_on_clip_hit();
    // NLC: an approach point for the attack run and the attack-on-move far branch, asked before the zigzag
    // (CHIMERA_SNORK_REDESIGN.md 3.1: the tushkano's snake moved here, base_monster_snake.cpp; off unless nlc_snake_chance > 0)
    virtual bool nlc_approach_target(Fvector& pos, u32& node);
    // NLC W1: an attack-on-move pass starts closing in again (a new approach: the species may roll it afresh)
    virtual void nlc_approach_reset();
    // NLC: > 0 plays an override animation at its clip speed times this (0 = stock speed rules)
    virtual float nlc_override_anim_speed_k() { return 0.f; }
    // NLC: > 0 blends the next global clip in this many times faster than its motion def (asked once per clip start)
    virtual float nlc_next_blend_k() { return 0.f; }
    // NLC (CHIMERA_SNORK_REDESIGN.md 13.1): nlc_blend_fix = clip, rate, ...: a listed clip blends in, and the old clip out,
    // at this rate per second (the chimera's glide has accrue 0 in its motion def: a one-frame pose switch); 0 = not listed
    float nlc_blend_fix_rate(MotionID motion);
    // NLC: true only while the siege's perch jump-up calls jump_if_possible (a species jump gate may open for it)
    bool nlc_siege_jump_call() const { return m_nlc_siege_jump_call; }
    // NLC clip debug view (E8): plays a clip `loops` times through the sequencer and logs the pelvis height per frame
    bool nlc_anim_test(LPCSTR clip, u32 loops, float speed_k);

private:
    bool m_nlc_siege_jump_call{};
    struct SNlcAnimTest
    {
        shared_str clip;
        u32 loops_left{};
        float speed_k{1.f};
        u32 until{};
        u32 start{};
        u32 loop_start{};
        u16 pelvis{u16(-1)};
        float pelvis_y0{};
        float max_rise{};
        float max_rise_t{};
        float len{};
        bool active{};
    };
    SNlcAnimTest m_nlc_anim_test;
    void nlc_anim_test_update();

public:
    // turn toward a point with the standing turn clips (the siege's facing, for species tactics)
    void nlc_face_point(const Fvector& point) { nlc_siege_face(point); }
    // NLC: the attack state machine owns a tactic substate (CStateMonsterAttackTactic); species override the hooks
    virtual bool nlc_tactic_wanted() { return false; }
    virtual void nlc_tactic_begin() {}
    virtual void nlc_tactic_execute() {}
    virtual void nlc_tactic_end() {}

private:
    enum ENlcSiegeMove : u8
    {
        eNlcSiegeNone,
        eNlcSiegeGoto, // to a hidden point
        eNlcSiegeHold, // at a hidden point
        eNlcSiegePeek, // watcher: to / at a point with line of sight
        eNlcSiegeRetreat, // shot: out of sight, farther away
        eNlcSiegeDistract, // bolt: go and look
        eNlcSiegeFlee, // pack losses: far away, no lock
    };

    struct SNlcSiegeParams
    {
        bool enabled{};
        bool vs_npc{};
        bool distractible{};
        u32 grace_first{3000};
        u32 grace_repeat{1000};
        float reengage_close{10.f};
        Fvector reengage_delay{3000.f, 6000.f, 10000.f};
        u32 toggle_decay{60000};
        u32 min_episode{1000};
        float reach_height{1.6f};
        u32 reach_timeout{4000};
        float eye_height{1.f};
        Fvector2 ambush_dist{8.f, 20.f};
        u32 ambush_time{45000};
        Fvector2 watch_dist{20.f, 35.f};
        u32 watch_count{1};
        Fvector2 peek_interval{15000.f, 25000.f};
        u32 peek_time{2500};
        float peek_detect_k{1.5f}; // vision rate factor while a watcher peeks
        Fvector2 hold_time{6000.f, 12000.f};
        Fvector2 growl_interval{8000.f, 15000.f};
        float lock_radius{10.f};
        u32 patience{75000};
        u32 third_ms{}; // elev_third_ms: shot by someone else, the siege is suspended this long (0 = off)
        float third_target_k{0.3f}; // target weight of the besieged enemy meanwhile
        float third_shooter_k{2.f}; // ... and of the shooter
        float other_dist{}; // elev_other_dist: a reachable enemy this close also suspends the siege (0 = off)
        u32 faint_patience{30000};
        u32 distract_after{10000};
        float retreat_dist{28.f};
        u32 retreat_time{7000};
        u32 max_time{600000};
        u32 flee_losses{}; // 0 = never
        EAction gait{ACT_RUN};
        EAction rest{ACT_STAND_IDLE};
        bool pick_near_anchor{}; // ambush placement: the hidden point nearest the enemy's ground point wins (elev_pick_near_anchor)
        // NLC siege pass 2 (docs/DESIGN_monster_siege_pass2.md)
        u32 reach_latch{2000}; // the low-perch carve-out survives a flicker of the reason this long
        u32 reach_block_ms{30000}; // a failed low perch is not attacked again while the enemy stays near it
        float burn_radius{5.f}; // an exposed or shot spot blocks candidates this close ...
        u32 burn_ms{30000}; // ... this long
        float body_h{}, body_len{}, body_w{}; // body height, half length, half width (0 = measured from the bones)
        float vis_min{0.3f}; // a ray whose material transparency stays above this sees the monster
        bool lie_hide{}; // a spot hidden only lying down is accepted (held lying)
        float lie_h_k{0.45f}; // lying height share
        float join_dist{}; // farther from the enemy's ground point without an own sighting for 10 s: no siege (0 = off)
        bool crowd{}; // elev_style = crowd: gather under the perch, no hiding, no retreat (zombies)
        Fvector2 crowd_dist{1.5f, 5.f};
        bool growl_idle{}; // the growl timer plays the idle sound (zombie moans)
        bool jump{}; // jump up at a perched enemy (species jump_* keys)
        float jump_min_h{0.6f};
        float jump_max_h{};
        float jump_min{2.f}, jump_max{7.f}; // 3D distance to the enemy's centre
        float jump_angle{0.5f};
        float jump_chance{1.f};
        Fvector2 jump_cooldown{6000.f, 10000.f};
        u32 jump_wait{10000}; // at the spot without a jump this long: give it up
        u32 jump_block{20000};
        float direct_h{}; // 17.3: elev_direct_h, a jumper attacks (its own jumps) an enemy up to this high instead of besieging
        u32 direct_ms{12000}; // 17.3: elev_direct_ms, ... while it jumped within this long (else the siege, blocked direct_block_ms)
        u32 direct_block_ms{30000};
        bool shot_strike{}; // 17.3: elev_shot_policy = strike: shot in the siege, it strikes on (no retreat ring)
        // NLC siege pass 3 (docs/DESIGN_monster_siege_pass2.md 20)
        float flee_share{}; // the flee threshold also scales with the pack: max(flee_losses, round(share x pack))
        u32 loss_window{120000}; // a loss count is forgotten this long after its last loss
        float loss_radius{40.f}; // monsters of the same class this close count a death as a pack loss
        float peek_reach{8.f}; // a peek point lies this close to the hidden spot (the edge of its cover)
        float vis_soft{0.12f}; // a ray blocked only by foliage hides when its product falls to this; else "soft" cover
    };

    struct SNlcLoss
    {
        u16 enemy_id{u16(-1)};
        u8 count{};
        u8 pack_n{}; // losses + alive mates in range at the first loss
        u32 last{};
    };
    SNlcLoss m_nlc_loss;
    u32 nlc_flee_need() const;
    bool nlc_pack_losses_over() const;

    struct SNlcSiege
    {
        // tracking, every UpdateCL
        u16 enemy_id{u16(-1)};
        bool want{};
        bool owns{}; // elevation case handled by the siege: stock enemy_accessible() stays true
        u32 third_until{}; // suspended: someone else shoots it
        u32 third_seen{};
        u16 third_id{u16(-1)}, third_from{u16(-1)};
        u32 other_next{};
        u32 elev_since{};
        u32 ground_since{};
        u32 reach_since{};
        u32 reach_block_until{}; // low-perch attack given up: not again before this ...
        Fvector reach_block_pos{}; // ... while the enemy stays within 4 m of this point
        u32 reach_last{}; // last frame the low-perch condition held (latch)
        u32 direct_since{}; // 17.3: the direct-reach episode
        u32 direct_jump{}; // 17.3: the last frame of a jump in it
        u32 direct_block_until{};
        u32 third_start{}; // NLC pass 2: start of a suspension (logged once if the target did not switch)
        u32 fled_until{}; // NLC pass 2: a re-begun siege against the same enemy starts fled
        u32 stock_flee_until{}; // NLC pass 2: flee dead end: the stock run-away, no siege meanwhile
        bool lie{}; // holding a spot hidden only lying down
        u32 perch_since{}; // NLC pass 2: jump-up timers
        u32 next_jump{};
        u32 jump_block_until{};
        u32 jump_log_next{};
        u32 jumped_at{};
        bool offmap_logged{};
        u32 supp_next{};
        u32 toggles{};
        u32 toggle_time{};
        LPCSTR end_reason{};
        // siege
        bool active{};
        bool watch{}; // Watch phase (else Ambush)
        bool watcher{};
        bool patience_over{};
        bool max_logged{};
        bool fled{};
        bool sneak{}; // this move uses the species gait (started out of sight)
        bool escape{}; // side guard: a radial escape move; on arrival the monster reselects at once
        bool perch{}; // NLC: a perch-strike spot (nlc_siege_perch_strike): visible on purpose, no exposure reselect
        bool fallback{}; // holding a visible point (no hidden one found): lie low, no exposure checks
        bool peek_boost{}; // m_nlc_rate_k raised for this peek
        u32 diag_until{}; // debug: log which state interrupted the siege
        u32 start{};
        u32 last_exec{}; // a siege not executed for 2 s was left without finalize: ended by tracking
        u32 contact{};
        Fvector anchor{};
        u32 anchor_node{u32(-1)};
        bool soft{}; // NLC pass 3: holding a spot hidden only by foliage (kept for one hold)
        // NLC pass 3: edge peek
        Fvector peek_from{};
        u32 peek_from_node{u32(-1)};
        u32 peek_hold_start{};
        u32 peek_aim_at{};
        u32 peek_start{}; // burns made since then do not block the way back (the edge lies within burn_radius)
        bool peek_lie{}, peek_soft{}; // the hidden spot's posture and tier, restored on the way back
        // movement
        ENlcSiegeMove move{eNlcSiegeNone};
        bool reselect{};
        Fvector target{};
        u32 target_node{u32(-1)};
        u32 locked_node{u32(-1)};
        u32 move_until{};
        u32 hold_until{};
        u32 next_los{};
        u32 next_peek{};
        u32 next_growl{};
        u32 next_watcher{};
        u32 next_near_miss{};
        u32 hit_seen{};
        struct SBurned
        {
            Fvector pos{};
            u32 time{};
        };
        SBurned burned[4]{}; // NLC pass 2: exposed or shot spots (an area, not a node)
        u8 burned_next{};
    };

    // NLC siege pass 2: body size from the bones (the visual box is the bind pose)
    struct SNlcBody
    {
        float h{}, half_len{}, half_w{};
        float hs[15]{}, ls[15]{}, ws[15]{}; // samples; the 80th percentile is kept (a rearing clip or a stray bone overshoots)
        u32 next{};
        u8 samples{};
    };
    SNlcBody m_nlc_body;
    void nlc_body_measure();
    void nlc_body_dims(float& h, float& half_len, float& half_w) const;
    bool nlc_siege_burned(const Fvector& pt, u32 ignore_since = 0) const; // NLC pass 3: burns at or after ignore_since do not count
    void nlc_siege_burn_at(const Fvector& pt);
    bool nlc_siege_flee_ladder(LPCSTR why);
    bool nlc_siege_radial_escape(LPCSTR why, bool need_hidden, ENlcSiegeMove kind);
    void nlc_siege_try_jump(const CEntityAlive* enemy);
    bool nlc_siege_pick_crowd(LPCSTR why);
    bool nlc_siege_pick_peek(const CEntityAlive* enemy, LPCSTR why);
    void nlc_siege_peek_return(LPCSTR why);
    bool nlc_siege_peek_aimed(const CEntityAlive* enemy);

    void nlc_siege_load(LPCSTR section);
    void nlc_siege_track();
    void nlc_siege_reset();
    bool nlc_siege_pick(ENlcSiegeMove kind, LPCSTR why);
    void nlc_siege_set_target(const Fvector& pos, u32 node, ENlcSiegeMove kind, u32 timeout);
    void nlc_siege_hold(u32 time_ms);
    void nlc_siege_burn_target();
    void nlc_siege_unlock();
    void nlc_siege_update_watcher();
    void nlc_siege_face(const Fvector& point);
    // can the enemy see a monster standing (or lying) at `feet`: five rays from its eyes to the body top, both ends and
    // both sides, seen through materials by their transparency; hidden only if all are blocked
    // NLC pass 3: `tier` (optional) gets 0 hidden by solid cover, 1 hidden only by foliage, 2 visible
    bool nlc_siege_visible(const Fvector& feet, const CEntityAlive* enemy, bool lying = false, u8* tier = nullptr) const;
    bool nlc_siege_in_ring(const Fvector& pos) const;

    SNlcSiegeParams m_nlc_siege_p;
    SNlcSiege m_nlc_siege;
    bool m_nlc_siege_supported{};
    static bool s_nlc_siege_debug;

    //////////////////////////////////////////////////////////////////////////
    // NLC: evasion pass (docs/DESIGN_monster_movement_under_fire.md): threat test, zigzag approach, side
    // guard, dodge speed. Config [monster_evasion] in game_relations.ltx, the same keys override per monster
    // section; every feature has its own key and defaults to off.
    //////////////////////////////////////////////////////////////////////////
public:
    enum ENlcThreat : u8
    {
        eThreatWatched = 1, // the enemy looks toward this monster and has a clear line to it
        eThreatArmed = 2, // the enemy holds a gun (no knife, no binoculars)
        eThreatAimed = 4, // armed and the crosshair cone is on this monster
        eThreatLocked = 8, // actor: the crosshair ray hits this monster
    };

    // flags above, recomputed at most every 200 ms; 0 without an enemy or with evade_enabled off
    u8 nlc_threat();
    // NLC polish pass 4: > 0: this enemy cannot be watching it from farther than this (a cloaked bloodsucker and a stalker)
    virtual float nlc_watch_limit(const CEntityAlive* enemy) const { return 0.f; }
    // eye position and view direction of an enemy (actor camera, NPC head and Direction())
    bool nlc_enemy_eye(const CEntityAlive* enemy, Fvector& eye, Fvector& view) const;
    // active item is a CWeapon, not a knife or binoculars
    bool nlc_enemy_armed(const CEntityAlive* enemy) const;
    // zigzag: replaces the charge target and returns true while a leg is active
    bool nlc_zz_target(Fvector& pos, u32& node);
    // an enemy shot heard, a near miss or a hit: the next leg goes to the other side
    void nlc_zz_on_fire();
    // side guard and the threat test says watched
    bool nlc_side_guard_watched();
    // would a move from here to `pt` cross the line of sight of a watching enemy (side guard)
    bool nlc_guard_lateral(const Fvector& pt, const CEntityAlive* enemy) const;
    // lateral sampler (diagnostics), after nlc_siege_track
    void nlc_evade_update();

    // timed speed factor on top of nlc_move_speed_k (zigzag legs, lunge); not the giant's haste slot
    void nlc_set_dodge(float k, u32 time_ms)
    {
        m_nlc_evade.dodge_k = k;
        m_nlc_evade.dodge_end = Device.dwTimeGlobal + time_ms;
    }
    void nlc_clear_dodge() { m_nlc_evade.dodge_end = 0; }
    // the dodge factor now (1 = none); the heading speed follows it so the turn radius stays as planned
    float nlc_dodge_k() const { return Device.dwTimeGlobal < m_nlc_evade.dodge_end ? m_nlc_evade.dodge_k : 1.f; }
    // NLC: heading speed factor on top of the dodge factor (melee dodge: turn fast, keep the temples away)
    void nlc_set_turn_boost(float k, u32 time_ms)
    {
        m_nlc_evade.turn_k = k;
        m_nlc_evade.turn_end = Device.dwTimeGlobal + time_ms;
    }
    float nlc_turn_boost_k() const { return Device.dwTimeGlobal < m_nlc_evade.turn_end ? m_nlc_evade.turn_k : 1.f; }
    // NLC: the melee substate hands movement to the species this frame (bloodsucker dodge steps)
    virtual bool nlc_melee_override() { return false; }
    // NLC polish pass: per-enemy factor on the target choice (CMonsterEnemyMemory::update): a third party shooting a
    // besieging monster; species add their own (bloodsucker group weights)
    virtual float nlc_enemy_danger_k(const CEntityAlive* e);
    void nlc_impact_hit(float lost); // impact slow bookkeeping (CBaseMonster::Hit)
    float nlc_run_attack_haste_k() const { return m_nlc_evade_p.enabled ? m_nlc_evade_p.run_attack_haste_k : 1.f; }
    float nlc_lunge_anomaly_commit() const { return m_nlc_evade_p.enabled ? m_nlc_evade_p.lunge_anomaly_commit : 0.f; }

    bool nlc_evade_enabled() const { return m_nlc_evade_p.enabled; }
    bool nlc_side_guard_on() const { return m_nlc_evade_p.enabled && m_nlc_evade_p.side_guard; }
    float nlc_watch_cone() const { return m_nlc_evade_p.watch_cone; }
    u32 nlc_last_watched() const { return m_nlc_evade.last_watched; }
    static bool nlc_evade_debug() { return s_nlc_evade_debug; }
    static bool nlc_restr_debug() { return s_nlc_restr_debug; }
    bool nlc_closed_nearest() const { return m_nlc_evade_p.enabled && m_nlc_evade_p.closed_nearest; }

    // NLC: who changes the restrictions right now (CAnomalyDetector), for the "~ [restr]" log; null = someone else
    static LPCSTR s_nlc_restr_why;
    static u16 s_nlc_restr_zone;
    void nlc_restr_log(LPCSTR what) const; // key restr_debug_log
    // a restriction change by the anomaly detector in a fight: the behaviour goes on. Watched for a moment after it: a monster whose
    // point is closed now would stand still (CControlPathBuilder::update_schedule), it gets the old restart
    bool nlc_restr_goes_on();
    void nlc_restr_watch(); // arms nlc_restr_check
    void nlc_restr_restart();
    void nlc_restr_check(); // every Think, before the state manager
    virtual bool nlc_restr_fighting(); // a poltergeist has its own
    u32 m_nlc_restr_left{}; // ms left of the watch, 0 = off
    u32 m_nlc_restr_last{}, m_nlc_restr_stuck{};

    // NLC: panic and flight (docs/MUTANT_FLEE_DESIGN.md), keys in [monster_evasion]; the defaults here are the stock behaviour
    struct SNlcFleeParams
    {
        u32 enemy_ms{}; // others than its target count for panic this long after they were seen, 0 = always
        float enemy_dist{}; // ... and only this near, 0 = at any distance
        u32 hold_ms{}; // shortest panic
        bool keep_panic{}; // nlc_restr_keep for the panic state too
        bool best{}; // the best of 8 straight ways (CControlPathBuilderBase::nlc_flee_target)
        float dist{30.f}, min_dist{6.f};
        u32 rebuild_ms{2000};
        bool skip_home{}; // to its home only when it is outside of it, not because the enemy is inaccessible
        u32 stuck_ms{}; // less than 1 m of ground in this time: stuck, 0 = no check
        u32 corner_ms{}; // stuck three times with the enemy near: it attacks this long, 0 = a random way
    };
    struct SNlcFlee
    {
        // stuck check of the run
        Fvector ref{};
        u32 ref_time{}, stuck_last{};
        u8 stuck_n{};
        u32 corner_until{};
        // new ways instead of a restart (nlc_restr_check)
        u32 redo_start{};
        u8 redo_n{};
        // log
        bool on{};
        u32 start{}, restarts{};
        float ran{}, dist0{};
        Fvector last{};
    };
    SNlcFleeParams m_nlc_flee_p;
    SNlcFlee m_nlc_flee;
    static bool s_nlc_flee_debug; // key flee_debug_log
    bool nlc_flee_cornered() const;
    bool nlc_flee_in_panic();
    void nlc_flee_run_start(); // the panic run (re)starts
    void nlc_flee_run(); // every update of the panic run
    void nlc_flee_watch(); // every frame: when a panic starts and ends, for the log

    // bloodsucker: a cloaked monster keeps its sneak gait for an edge approach (TranslateActionToPathParams)
    virtual bool nlc_cloak_keeps_gait() { return false; }

    // NLC siege pass 2: suppression (docs/DESIGN_monster_siege_pass2.md 11): hits, near misses, being aimed at and pack
    // deaths fill a meter that decays; the species policy (supp_policy) says what a suppressed monster does
    enum ENlcSuppPolicy : u8
    {
        eSuppNone, // no reaction (default)
        eSuppCover, // break the line of sight
        eSuppPanic, // stock run-away
        eSuppIgnore, // never reacts (zombies), not even to the statue check
    };
    float nlc_supp();
    void nlc_supp_add(float v, LPCSTR why);
    bool nlc_supp_over();
    u8 nlc_supp_policy() const { return m_nlc_evade_p.supp_policy; }
    void nlc_supp_on_near_miss(); // nlc_stealth near_miss_process, monsters with an enemy
    void nlc_supp_on_pack_death(const CBaseMonster* dead); // a squad mate died near it
    // dogs: hit, near-missed or crosshair-locked by the enemy, or suppressed: the pack commits (squad home danger)
    bool nlc_pack_commit_trigger();
    // the species runs the group attack machine (blind dogs): the statue reaction commits the pack
    virtual bool nlc_pack_hunter() const { return false; }

private:
    struct SNlcSupp
    {
        float value{};
        u32 time{};
        u32 log_next{};
        // statue check: still after a hit by the enemy
        u32 st_hit_seen{};
        u32 st_hit_at{};
        Fvector st_pos{};
        u32 run_away_at{}; // nlc_take_run_away: a request, valid for 1.5 s
        u32 no_decay_until{}; // the meter does not decay while aimed at or just near-missed
    };
    SNlcSupp m_nlc_supp;
    void nlc_statue_update();

    struct SNlcEvadeParams
    {
        bool enabled{true};
        float watch_cone{deg2rad(55.f)};
        float aim_angle{deg2rad(12.f)};
        bool zz_enabled{};
        int zz_need_gun{}; // 0 watched, 1 watched and armed, 2 aimed, 3 aiming down sights or crosshair lock
        u32 zz_react_ms{}; // the trigger must hold this long before the first leg (reaction time)
        Fvector2 zz_dist{8.f, 40.f};
        float zz_speed_k{1.2f};
        float zz_max_angle{deg2rad(35.f)};
        Fvector2 zz_leg_time{500.f, 900.f};
        float zz_aim_leg_k{0.7f};
        float zz_lock_leg_k{0.5f};
        float zz_same_side{0.25f};
        bool zz_fire_switch{true};
        bool zz_vs_npc{};
        u32 zz_seen_grace{800}; // ms the "monster sees the enemy" gate holds after the last sighting (vision flickers)
        float zz_chance{1.f}; // chance that a burst of legs starts (rolled per burst)
        Fvector2 zz_burst{0.f, 0.f}; // legs per burst (0, 0 = continuous zigzag)
        Fvector2 zz_rest{0.f, 0.f}; // ms of straight run between bursts (and after a failed roll)
        float zz_turn_share{0.5f}; // the side switch (2 x leg angle) must fit in this share of a leg at the run turn rate
        float zz_min_leg_k{1.5f}; // a leg shorter than this x the run turn radius runs straight instead
        float zz_heading_gate{deg2rad(60.f)}; // no new leg while the body heads more than this away from the enemy
        float zz_angle_rand{}; // leg angle x random(1 - this .. 1) (the same angle every leg was easy to lead)
        float zz_fake_chance{}; // a leg reverses after 150-250 ms
        float zz_boost_chance{}; // a leg starts with a short speed burst
        float zz_boost_k{1.2f};
        float zz_pause_chance{}; // a short straight run before the next leg
        Fvector2 zz_pause_ms{300.f, 500.f};
        bool zz_aim_switch{}; // the crosshair on it mid-leg: switch side early (once per leg)
        bool closed_nearest{}; // a target beside an anomaly: the nearest open point, not a random one (CControlPathBuilderBase::nlc_closed_target)
        bool restr_keep{}; // an anomaly noticed or forgotten in a fight changes the path only (nlc_restr_goes_on)
        bool anomaly_combat{}; // the anomaly detector also runs while it has an enemy (stock: only at rest)
        float impact_damage{}; // health lost within impact_window: a short slow (0 = off)
        u32 impact_window{500};
        float impact_k{0.3f}; // slow at impact_damage; impact_k2 at twice that
        float impact_k2{0.5f};
        u32 impact_ms{400};
        float impact_hold{0.75f}; // share of impact_ms at full strength
        bool side_guard{};
        float side_guard_angle{deg2rad(30.f)};
        float side_guard_short{3.f};
        float run_attack_haste_k{1.f};
        float lunge_anomaly_commit{}; // chance a lunge / pounce ignores the noticed anomalies past its target (0 = never)
        // NLC siege pass 2: suppression
        u8 supp_policy{}; // ENlcSuppPolicy
        float supp_decay{0.35f}; // per second
        float supp_hit{0.5f}; // per hit by its enemy, plus 2 x the health share lost
        float supp_near{0.25f};
        float supp_aim{0.15f}; // per second aimed at
        float supp_lock{0.3f}; // per second under the crosshair
        float supp_pack{0.4f}; // a squad mate died within 20 m
        float supp_threshold{0.6f};
        u32 statue_ms{1500}; // still this long after a hit by its enemy: the statue check reacts
    };

    struct SNlcEvade
    {
        u16 enemy_id{u16(-1)};
        // threat cache
        u32 threat_next{};
        u8 threat{};
        u32 last_watched{};
        // zigzag
        bool zz_on{};
        bool zz_leg{}; // a leg is planned
        bool zz_flip{}; // fire switch pending: the next leg goes to the other side
        s8 zz_side{}; // +1 / -1, 0 = no leg yet
        u32 zz_threat_until{}; // the threat gate holds for 1 s after it last passed
        u32 zz_seen_until{}; // the sight gate holds until then (zz_seen_grace)
        u32 zz_ok_since{}; // the trigger holds since (zz_react_ms), 0 = not now
        u32 zz_legs_left{}; // legs left in the current burst (0 = none: rest or roll)
        u32 zz_rest_until{}; // straight run until then (between bursts)
        u32 zz_leg_start{};
        u32 zz_leg_end{};
        Fvector zz_target{};
        u32 zz_node{u32(-1)};
        u32 zz_log_next{};
        u32 zz_boost_until{};
        u32 zz_pause_until{};
        bool zz_aim_switched{};
        // turn-rate boost (bloodsucker melee dodge)
        float turn_k{1.f};
        u32 turn_end{};
        // impact slow
        float impact_sum{};
        u32 impact_start{};
        // dodge speed factor
        float dodge_k{1.f};
        u32 dodge_end{};
        // lateral sampler
        u32 next_sample{};
        u32 lateral_since{};
        float lateral_max{};
    };

    void nlc_evade_load(LPCSTR section);
    void nlc_evade_reset();
    // resets the runtime state when the enemy changed; true with an enemy
    bool nlc_evade_sync(const CEntityAlive* enemy);
    void nlc_zz_stop(const char* reason);

    SNlcEvadeParams m_nlc_evade_p;
    SNlcEvade m_nlc_evade;
    static bool s_nlc_evade_debug;
    static bool s_nlc_restr_debug;
    static float s_nlc_wound_floor; // [monster_evasion] monster_wound_floor: least wound-hit share one monster takes from another (0 = off)

    //////////////////////////////////////////////////////////////////////////
    // NLC positioning jumps (docs/CHIMERA_SNORK_HOP_DESIGN.md, base_monster_posjump.cpp): chains of short legs toward
    // the enemy (approach, pursuit), single sideways jukes, species leaps (chimera running prepare leap); the carry
    // boost after a chain; the jump logs; the check-corpse sniff. Every key is off in code; species data enables it.
public:
    enum ENlcPosKind : u8
    {
        eNlcPosNone,
        eNlcPosApproach,
        eNlcPosPursuit,
        eNlcPosJuke,
        eNlcPosPrepare, // a species leap (chimera running prepare leap)
    };
    static LPCSTR nlc_pos_kind_name(u8 kind);
    bool nlc_pos_enabled() const { return m_nlc_pos_p.enabled; }
    // true only while the planner launches a leg (species jump gates open for it, as for the siege's jump-up)
    bool nlc_pos_jump_call() const { return m_nlc_pos_call; }
    bool nlc_pos_chain_active() const { return m_nlc_pos.kind != eNlcPosNone; }
    // a chain runs or its attack gap is not over: pounces and attack jumps wait
    bool nlc_pos_blocking() const;
    // a species state holds the planner off for `ms` (the chimera's turn and crouch)
    void nlc_pos_hold(u32 ms) { m_nlc_pos.hold_until = Device.dwTimeGlobal + ms; }
    // NLC 28.5 (CHIMERA_SNORK_REDESIGN.md): a frenzy after the chimera's roar (script: obj:nlc_monster_frenzy(ms)): no
    // repositioning leaps or jukes, attack leaps whenever they can
    u32 m_nlc_frenzy_until{};
    void nlc_set_frenzy(u32 ms) { m_nlc_frenzy_until = ms ? Device.dwTimeGlobal + std::min(ms, 15000u) : 0; }
    bool nlc_frenzy() const { return Device.dwTimeGlobal < m_nlc_frenzy_until; }
    // one leg to `land` as a chain of its own (species leap); the leg checks run first unless `checked` (the caller ran
    // nlc_pos_leg_ok with the trajectory test); true when it took off
    bool nlc_pos_leap(const Fvector& land, u8 kind, float factor, bool aimed_leg, bool checked, LPCSTR why);
    // a species leap could start now (profile on, no chain, not jumping, the common gates): ask before a costly pick
    bool nlc_pos_leap_ready();
    // the same with the refusal named (nullptr when ready)
    bool nlc_pos_leap_ready(LPCSTR& reason);
    // the leg checks for a landing point from the monster's position; `land` gets the AI-map height; `full` adds the
    // trajectory test (expensive); `aimed_leg` drops the clearance rule; `reason` names the first refusal
    // (max_dy > 0 replaces nlc_pos_max_dy: the chimera's flank points)
    bool nlc_pos_leg_ok(Fvector& land, const CEntityAlive* enemy, float factor, bool aimed_leg, bool full, LPCSTR& reason, float max_dy = 0.f);
    // ground speed measured over 0.2 s windows (tushkano W7) and the species run speed
    float nlc_ground_speed() const { return m_nlc_pos.ground_speed; }
    float nlc_run_speed();
    // the enemy's ground velocity (0.25 s samples; xz)
    Fvector nlc_pos_enemy_velocity() const { return m_nlc_pos.enemy_vel; }
    bool nlc_pos_log() const { return m_nlc_pos_p.debug_log; }
    bool nlc_jump_log() const { return m_nlc_pos_p.jump_log; }
    // CHIMERA_SNORK_REDESIGN.md 15.3: a hit by the enemy opens a short reaction window (an early juke, a weave roll)
    void nlc_hit_react();
    float nlc_pos_roll_factor() const { return ::Random.randF(m_nlc_pos_p.factor.x, m_nlc_pos_p.factor.y); }
    // a positioning chain or leap ended: the attack gap and the carry start (kind: what ended)
    void nlc_pos_chain_end(LPCSTR why, bool carry);

    // NLC check-corpse sniff (3.5): K1 the eat state's check step plays the clip (nlc_eat_sniff_chance), K2 a snork
    // sniffs a dead pack mate it walked over to (nlc_corpse_sniff)
    u32 nlc_eat_sniff_ms(); // rolled per meal: the check step's time-out with the clip, 0 = stock (no clip)
    void nlc_sniff_run(); // ASP_CHECK_CORPSE: the clip through the sequencer at nlc_eat_sniff_speed
    void nlc_on_notice(LPCSTR why, const Fvector& point, u32 serial); // nlc_stealth::monster_notice accepted an impulse
    u32 nlc_take_corpse_sniff(u32 serial, Fvector& point); // the investigate state arrived: sniff once (ms, 0 = none)

protected:
    // species hooks: may this kind start now (a species condition on top of the planner's), and the leg clips
    virtual bool nlc_pos_species_ok(u8 kind) { return true; }

private:
    struct SNlcPosParams
    {
        bool enabled{};
        bool debug_log{};
        bool jump_log{};
        bool corpse_log{};
        float chance{};
        float chance_aimed{};
        Fvector2 roll_ms{1500.f, 3000.f};
        Fvector2 cooldown{4000.f, 8000.f};
        Fvector2 legs{3.f, 6.f};
        Fvector2 dist{7.f, 30.f}; // end, start
        float start_min{}; // an approach chain starts this far at least (0 = end + shortest leg)
        Fvector2 len{2.5f, 4.5f};
        Fvector2 angle{deg2rad(15.f), deg2rad(30.f)};
        Fvector2 factor{1.4f, 1.7f};
        Fvector2 gap_ms{40.f, 150.f};
        float pause_chance{};
        Fvector2 pause_ms{250.f, 400.f};
        float same_side{};
        float juke_chance{};
        Fvector2 juke_dist{4.f, 10.f};
        Fvector2 juke_len{2.f, 3.5f};
        Fvector2 juke_angle{deg2rad(50.f), deg2rad(70.f)};
        Fvector2 juke_every{4000.f, 6000.f};
        u32 juke_after_attack{}; // 24: nlc_pos_juke_after_attack_ms: no juke this long after an attack jump ends
        Fvector2 juke_factor{}; // 16.3: nlc_pos_juke_factor (0 = nlc_pos_factor); lower = a higher arc
        float juke_end{3.f}; // 16.3: nlc_pos_juke_end, m: a juke lands at least this far from the enemy
        float clear{2.5f};
        float max_dy{1.f};
        Fvector2 attack_gap{400.f, 700.f};
        Fvector2 juke_attack_gap{}; // S-B (CHIMERA_SNORK_REDESIGN.md 3.2): the gap after a juke (0 = attack_gap)
        u32 seen_ms{}; // C-A (4.1): the enemy counts as seen this long after the last sighting (0 = seen now)
        Fvector2 land_turn{1.f, 0.f}; // C-A / S-C: heading-speed factor and ms after a jump lands (k 1 = off)
        bool land_turn_miss_only{}; // S-C: nlc_land_turn_on = miss: only after a stock attack jump that missed
        bool land_turn_skip_miss{}; // 25.1: nlc_land_turn_on = hit: none after a stock attack jump that missed (the opening)
        bool aom_commit{}; // 28.1: nlc_aom_commit, no jump starts while the attack-on-move bite runs
        Fvector2 aom_prefer{}; // 30.1: nlc_aom_prefer = chance, dist (m)
        float aom_runup{}; // 32.1: nlc_aom_runup_dist: a preferring approach backs off at least this far first (m)
        Fvector2 land_turn_juke{1.f, 0.f}; // 13.3: the turn boost after a juke (k 1 = off)
        shared_str juke_land; // 17.1: nlc_pos_juke_land = <clip>: the juke's own landing clip (the snork's somersault)
        float juke_land_speed{1.f}; // 17.1: nlc_pos_juke_land_speed
        float prepare_land_speed{1.f}; // 27.4: nlc_pos_prepare_land_speed, the chimera's prepare leap landing
        bool juke_land_none{}; // 13.3: nlc_pos_juke_land = none: a juke lands straight into the run (no landing clip, no heading lock)
        bool pursuit{};
        Fvector2 carry{1.f, 0.f}; // k0, ms
        Fvector2 carry_pursuit{1.f, 0.f};
        bool ground_skip{true}; // middle legs land without the landing clip
        bool actor_only{true};
        bool wounded{};
        float hp_min{}; // 15.4: nlc_pos_hp_min, no positioning jumps below this health (0 = off; m_bDamaged still gates)
        float hit_juke{}; // 15.3: nlc_pos_hit_juke, added to the juke chance in the hit window (0 = no hit reaction)
        shared_str glide;
        float glide_start{};
        shared_str land;
        // jump keys for every jump of the species
        bool clip_hit{true}; // false: attack-param clip hits are dropped while jumping (S3)
        u32 bounce_grace{};
        float min_vy{};
        bool min_vy_all{}; // 22.2: nlc_jump_min_vy_all, the minimum takeoff speed for every jump, not only forced ones
        bool hold_path{}; // 22.1: nlc_jump_hold_path, no path movement in jump flight
        shared_str ground_on_hit; // S2
        // check-corpse sniff
        float sniff_chance{};
        float sniff_speed{1.f};
        bool corpse_sniff{};
    };

    struct SNlcPos
    {
        u8 kind{eNlcPosNone};
        u16 enemy_id{u16(-1)};
        u32 legs_left{};
        u32 legs_done{};
        u32 legs_planned{};
        s8 side{};
        u32 next_leg_at{};
        u32 chain_start{};
        Fvector chain_start_pos{};
        float chain_start_dist{};
        u32 cooldown_until{};
        u32 next_roll_at{};
        u32 next_check_at{};
        u32 attack_gap_until{};
        u32 juke_next_at{};
        u32 juke_hold_until{}; // 24: set when an attack jump ends
        u32 pos_jump_end_at{}; // 26.2: when the last positioning jump (juke, prepare leg) ended
        u32 pursuit_next_at{};
        u32 hold_until{};
        u8 grounded{}; // legs that stayed on the ground
        // the leg in flight
        bool leg_flying{};
        bool checking{}; // the trajectory test of a candidate runs (the leg factor applies)
        float leg_factor{};
        Fvector leg_from{};
        Fvector leg_to{};
        u32 leg_start{};
        bool leg_last{};
        // jump edges (every jump, for the logs)
        bool was_jumping{};
        bool jump_pos{};
        u32 jump_start{};
        Fvector jump_from{};
        float jump_dist0{};
        u32 clip_blocked{};
        LPCSTR jump_tag{}; // 30.2: the species' own name for this jump (log), taken from m_nlc_jump_tag at the start
        // ground speed (0.2 s windows)
        Fvector gs_pos{};
        u32 gs_time{};
        float ground_speed{};
        // the enemy: distance and position samples every 250 ms (pursuit, lead)
        float dist_hist[8]{};
        u32 hist_time[8]{};
        u32 hist_n{};
        u32 hist_next{};
        Fvector enemy_prev{};
        u32 enemy_prev_time{};
        Fvector enemy_vel{};
        // carry
        u32 carry_start{};
        float carry_k0{};
        u32 carry_ms{};
        float carry_dist{};
        bool carry_dodge{};
        float carry_k_set{}; // the factor the carry last wrote into the shared dodge slot (ownership test)
        // clips
        MotionID glide;
        MotionID land;
        MotionID juke_land; // 17.1
        MotionID ground_on_hit;
        u32 land_vel_mask{u32(-1)};
        // sniff
        bool sniff_active{};
        u32 sniff_start{};
        LPCSTR sniff_why{"other"};
        bool corpse_notice{};
        u32 corpse_serial{};
        Fvector corpse_point{};
        u32 log_next{};
        // 15.3: the hit reaction window and its cooldown
        u32 hit_until{};
        u32 hit_next{};
        LPCSTR hit_why{}; // 16.2: why the open window has no juke yet (logged when it closes)
    };

    SNlcPosParams m_nlc_pos_p;
    SNlcPos m_nlc_pos;
    bool m_nlc_pos_call{};

    void nlc_pos_load(LPCSTR section);
    void nlc_pos_reinit();
    void nlc_pos_update(); // UpdateCL
    void nlc_pos_track_jumps(const CEntityAlive* enemy);
    void nlc_pos_update_carry();
    void nlc_pos_end_carry(LPCSTR why);
    bool nlc_pos_state_ok();
    bool nlc_pos_common_ok(const CEntityAlive* enemy, LPCSTR& reason);
    bool nlc_pos_enemy_seen(const CEntityAlive* enemy); // nlc_pos_seen_ms (C-A)
    bool nlc_pos_try_start(const CEntityAlive* enemy);
    bool nlc_pos_next_leg(const CEntityAlive* enemy);
    bool nlc_pos_launch(const CEntityAlive* enemy, const Fvector& land, float factor, bool last, LPCSTR what);
    void nlc_pos_stop(LPCSTR why);

protected:
    // snake approach (E9, TUSHKANO_REDESIGN_DESIGN.md 3.5; shared since CHIMERA_SNORK_REDESIGN.md 3.1)
    float m_nlc_snake_chance{}; // nlc_snake_chance (0 = off)
    float m_nlc_snake_amp{0.8f}; // nlc_snake_amp, m
    float m_nlc_snake_wavelength{8.f}; // nlc_snake_wavelength, m
    Fvector2 m_nlc_snake_dist{5.f, 30.f}; // nlc_snake_dist: end, start (m to the enemy)
    float m_nlc_snake_lookahead{2.5f}; // nlc_snake_lookahead, m
    bool m_nlc_snake_actor_only{true}; // nlc_snake_actor_only
    float m_nlc_snake_min_len{3.f}; // nlc_snake_min_len: no weave with less run than this left to the end distance, m
    float m_nlc_snake_hp_min{}; // 15.4: nlc_pos_hp_min (shared with the jumps), no weave below this health
    bool m_nlc_snake_hit_roll{}; // 15.3: nlc_snake_hit_roll, a hit in the reaction window turns a "snake no" approach on
    float m_nlc_snake_turn_margin{1.2f}; // nlc_snake_turn_margin: the sharpest bend is at least this x the run turn radius
    float m_nlc_snake_min_amp{0.35f}; // nlc_snake_min_amp: a shorter run whose bends would need less amplitude: no weave, m
    float m_nlc_snake_speed_match{}; // nlc_snake_speed_match: share of the weave's extra path made up in speed (0-1)
    bool m_nlc_snake_log{}; // nlc_snake_debug_log: the "[snake]" log lines
    Fvector2 m_nlc_snake_amp_rand{1.f, 1.f}; // nlc_snake_amp_rand: each weave rolls this share of nlc_snake_amp (S-A, the snork's skitter)
    bool m_nlc_snake_pack_sides{}; // nlc_snake_pack_sides: the first bend's side alternates through the squad (S-A)
    // CHIMERA_SNORK_REDESIGN.md 12.2: count lobes (half waves) instead of whole loops, so a short run is one C-swerve
    bool m_nlc_snake_lobes{}; // nlc_snake_lobes (default false: whole left-right loops, the tushkano)
    float m_nlc_snake_lobe_len{9.f}; // nlc_snake_lobe_len, m: the length of one lobe
    // NLC 13.1: nlc_blend_fix, by name from the ltx; resolved to motion IDs on first use (reset in reinit: a new visual)
    xr_vector<std::pair<shared_str, float>> m_nlc_blend_fix_names;
    xr_vector<std::pair<MotionID, float>> m_nlc_blend_fix;
    bool m_nlc_blend_fix_resolved{};
    void nlc_blend_fix_load(LPCSTR section);
    struct SNlcSnake
    {
        bool rolled{};
        bool on{};
        bool active{};
        u16 enemy_id{u16(-1)};
        u32 last_call{};
        u32 seen_until{};
        u32 log_next{};
        Fvector origin{};
        Fvector axis{};
        float phase{};
        float wave{}; // fitted wavelength, m
        float amp{}; // fitted amplitude (turn-limited), m
        float amp_share{1.f}; // S-A: this weave's rolled share of nlc_snake_amp
        float turn_r{}; // the run turn radius times the margin at the fit, m
        float speed_k{1.f}; // W3/W6: speed (and turn) factor while weaving; W6: from the local slope
        float speed_max{1.f}; // W6: the largest local factor of the fitted weave (log)
        bool boosted{}; // W3: nlc_set_dodge was applied
        float run_v{}; // D12: Velocity_RunFwdNormal linear at the fit
        u32 slow_since{}; // D12: slow-weave diagnostics
        bool slow_logged{};
        bool reached{}; // P2: ran at 90 % of the expected speed once in this weave
        u32 turn_kept{}; // T1: stand-turn clips replaced by the run in this weave
        float turn_max{}; // T1: the largest yaw lag kept on the run, deg
        Fvector meas_pos{}; // W7: measured ground speed over 0.2 s windows
        u32 meas_t{};
        float v_meas{-1.f}; // m/s, -1 = no window yet
        float end_prog{}; // the weave ends this far along the axis from the origin, m
        float lateral{}; // the monster's offset from the line at the last call, m
        int loops{};
        bool hold_logged{};
        u32 hold_since{};
    };
    SNlcSnake m_nlc_snake;
    void nlc_snake_load(LPCSTR section);
    float nlc_snake_slope_k(float amp, float len, float wave, float x) const;
    bool nlc_snake_keep_run_turn(); // T1: true = the run clip stays on this weave bend (SetTurnAnimation)
};

#include "base_monster_inline.h"
