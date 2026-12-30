// CustomMonster.h: interface for the CCustomMonster class.
//
//////////////////////////////////////////////////////////////////////

#pragma once

#include "entity_alive.h"
#include "script_entity.h"
#include "..\xr_3da\feel_vision.h"
#include "..\xr_3da\feel_sound.h"
#include "..\xr_3da\feel_touch.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "associative_vector.h"
#include "ai\monsters\anomaly_detector.h"

namespace MonsterSpace
{
struct SBoneRotation;
};

class CMotionDef;
class CScriptGameObject; // NLC
class IKinematicsAnimated;
class CMemoryManager;
class CItemManager;
class CEnemyManager;
class CDangerManager;
class CMovementManager;
class CSoundPlayer;
class CAI_Stalker;
class CDangerObject;
class CCustomMonsterScript;

class CCustomMonster : public CEntityAlive, public CScriptEntity, public Feel::Vision, public Feel::Sound, public Feel::Touch
{
private:
    typedef CEntityAlive inherited;
    friend class CCustomMonsterScript;

private:
    CMemoryManager* m_memory_manager;
    CMovementManager* m_movement_manager;
    CSoundPlayer* m_sound_player;

private:
    u32 m_client_update_delta;
    u32 m_last_client_update_time;

protected:
    struct SAnimState
    {
        MotionID fwd;
        MotionID back;
        MotionID ls;
        MotionID rs;

        void Create(IKinematicsAnimated* K, LPCSTR base);
    };

private:
    xr_vector<CLASS_ID> m_killer_clsids;

public:
    // Eyes
    Fmatrix eye_matrix;
    int eye_bone;
    float eye_fov;
    float eye_range;

    float m_fCurSpeed;

    u32 eye_pp_stage;
    u32 eye_pp_timestamp;
    Fvector m_tEyeShift;
    float m_fEyeShiftYaw;
    // NLC: eye position relative to Position() and the time of the last eye_pp_s0 (eye_matrix is refreshed only
    // on every second scheduler tick; the stalker mutant aim rebuilds the shot ray from current values)
    Fvector m_nlc_eye_offset{};
    u32 m_nlc_eye_time{};
    // NLC: a corpse runs on a slow scheduler (nlc_dead_schedule); the values it had alive, restored on a revival
    bool m_nlc_dead_sched{};
    u32 m_nlc_sched_min{};
    u32 m_nlc_sched_max{};
    // NLC: call at the top of every shedule_Update override (CAI_Stalker skips CCustomMonster::shedule_Update)
    void nlc_dead_schedule();
    BOOL NET_WasExtrapolating;

    Fvector tWatchDirection;

    virtual void Think() = 0;

    float m_fTimeUpdateDelta;
    u32 m_dwLastUpdateTime;
    u32 m_current_update;
    //	Fmatrix				m_tServerTransform;

    u32 m_dwCurrentTime; // time updated in UpdateCL

    struct net_update
    {
        u32 dwTimeStamp; // server(game) timestamp
        float o_model; // model yaw
        SRotation o_torso; // torso in world coords
        Fvector p_pos; // in world coords
        float fHealth;

        // non-exported (temporal)

        net_update()
        {
            dwTimeStamp = 0;
            o_model = 0;
            o_torso.yaw = 0;
            o_torso.pitch = 0;
            p_pos.set(0, 0, 0);
            fHealth = 0.f;
        }
        void lerp(net_update& A, net_update& B, float f);
    };
    xr_deque<net_update> NET;
    net_update NET_Last;
    //------------------------------

    virtual BOOL feel_touch_on_contact(CObject*);
    virtual BOOL feel_touch_contact(CObject*);
    // utils
    void mk_orientation(Fvector& dir, Fmatrix& mR);
    void mk_rotation(Fvector& dir, SRotation& R);

    // stream executors
    virtual void Exec_Action(float dt);
    virtual void Exec_Look(float dt);
    void Exec_Visibility();
    void eye_pp_s0();
    void eye_pp_s1();
    void eye_pp_s2();

#ifdef DEBUG
    virtual void UpdateCamera();
#endif

public:
    CCustomMonster();
    virtual ~CCustomMonster();

public:
    virtual CEntityAlive* cast_entity_alive() { return this; }
    virtual CEntity* cast_entity() { return this; }

public:
    virtual DLL_Pure* _construct();
    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void Die(CObject* who);

    virtual void HitSignal(float P, Fvector& vLocalDir, CObject* who);
    virtual void g_WeaponBones(int& /**L/**/, int& /**R1/**/, int& /**R2/**/){};
    virtual void shedule_Update(u32 DT);
    virtual void UpdateCL();

    virtual void net_Export(CSE_Abstract*);
    virtual void net_Relcase(CObject* O);

    virtual void SelectAnimation(const Fvector& _view, const Fvector& _move, float speed) = 0;

    virtual bool is_base_monster_with_enemy() { return false; }

    // debug
#ifdef DEBUG
    virtual void OnRender();
#endif

    virtual bool bfExecMovement() { return (false); };

    IC bool angle_lerp_bounds(float& a, float b, float c, float d);
    IC void vfNormalizeSafe(Fvector& Vector);

public:
    virtual float ffGetFov() const { return eye_fov; }
    virtual float ffGetRange() const { return eye_range; }
    void set_fov(float new_fov);
    void set_range(float new_range);
    //	virtual	void				feel_touch_new			(CObject	*O);
    virtual BOOL feel_visible_isRelevant(CObject* O);
    virtual Feel::Sound* dcast_FeelSound() { return this; }
    virtual void Hit(SHit* pHDS);

    virtual void OnEvent(NET_Packet& P, u16 type);
    virtual void net_Destroy();
    virtual BOOL UsedAI_Locations();
    ///////////////////////////////////////////////////////////////////////
    virtual u16 PHGetSyncItemsNumber() { return inherited ::PHGetSyncItemsNumber(); }
    virtual CPHSynchronize* PHGetSyncItem(u16 item) { return inherited ::PHGetSyncItem(item); }
    virtual void PHUnFreeze() { return inherited ::PHUnFreeze(); }
    virtual void PHFreeze() { return inherited ::PHFreeze(); }
    ///////////////////////////////////////////////////////////////////////
public:
    virtual void Load(LPCSTR section);
    virtual void reinit();
    virtual void reload(LPCSTR section);
    virtual const SRotation Orientation() const;
    virtual float get_custom_pitch_speed(float def_speed) { return def_speed; }
    virtual bool human_being() const { return (false); }
    virtual void PitchCorrection();

    virtual void save(NET_Packet& output_packet);
    virtual void load(IReader& input_packet);
    virtual BOOL net_SaveRelevant() { return inherited::net_SaveRelevant(); }

    virtual const MonsterSpace::SBoneRotation& head_orientation() const;

    virtual void UpdatePositionAnimation();
    virtual CPhysicsShellHolder* cast_physics_shell_holder() { return this; }
    virtual CParticlesPlayer* cast_particles_player() { return this; }
    virtual CCustomMonster* cast_custom_monster() { return this; }
    virtual CScriptEntity* cast_script_entity() { return this; }

    void load_killer_clsids(LPCSTR section);
    bool is_special_killer(CObject* obj);

    IC CMemoryManager& memory() const;
    virtual float feel_vision_mtl_transp(CObject* O, u32 element);
    virtual bool feel_vision_resample(const CObject* O); // NLC: nlc_stealth ray_resample
    virtual float feel_vision_mtl_transp_for(CObject* O, u32 element, const CObject* target); // NLC: foliage table, foliage_k
    virtual float feel_vision_threshold(const CObject* target, float distance, float base); // NLC: close-range foliage cutoff
    virtual void feel_sound_new(CObject* who, int type, CSound_UserDataPtr user_data, const Fvector& Position, float power);

    virtual bool useful(const CItemManager* manager, const CGameObject* object) const;
    virtual float evaluate(const CItemManager* manager, const CGameObject* object) const;
    virtual bool useful(const CEnemyManager* manager, const CEntityAlive* object) const;
    virtual float evaluate(const CEnemyManager* manager, const CEntityAlive* object) const;
    virtual bool useful(const CDangerManager* manager, const CDangerObject& object) const;
    virtual float evaluate(const CDangerManager* manager, const CDangerObject& object) const;

protected:
    float m_panic_threshold;

public:
    IC float panic_threshold() const;

private:
    CSound_UserDataVisitor* m_sound_user_data_visitor;

protected:
    virtual CSound_UserDataVisitor* create_sound_visitor();
    virtual CMemoryManager* create_memory_manager();
    virtual CMovementManager* create_movement_manager();

public:
    IC CMovementManager& movement() const;
    IC CSoundPlayer& sound() const;
    IC CSound_UserDataVisitor* sound_user_data_visitor() const;

protected:
    float m_far_plane_factor;
    float m_fog_density_factor;

public:
    virtual void update_range_fov(float& new_range, float& new_fov, float start_range, float start_fov);

public:
    void update_sound_player();
    virtual void on_restrictions_change();
    virtual LPCSTR visual_name(CSE_Abstract* server_entity);

private:
    bool m_already_dead;

public:
    IC const bool& already_dead() const { return (m_already_dead); };
    virtual bool use_simplified_visual() const { return (already_dead()); };
    virtual void on_enemy_change(const CEntityAlive* enemy);
    virtual CVisualMemoryManager* visual_memory() const;

public:
    IC float client_update_fdelta() const;
    IC const u32& client_update_delta() const;
    IC const u32& last_client_update_time() const;

    //////////////////////////////////////////////////////////////////////////
    // Critical Wounds
    //////////////////////////////////////////////////////////////////////////
public:
    typedef u32 CriticalWoundType;

private:
    typedef associative_vector<u16, CriticalWoundType> BODY_PART;

protected:
    u32 m_last_hit_time;
    float m_critical_wound_threshold;
    float m_critical_wound_decrease_quant;
    float m_critical_wound_accumulator;
    // NLC (docs/damage_model/DESIGN_npc_damage_model.md 14, E3): share of the pre-armour bullet power that also charges
    // the critical wound, and whether a full charge waits for suitable conditions instead of being dropped
    float m_critical_wound_raw_part{};
    bool m_critical_wound_keep_charge{};
    CriticalWoundType m_critical_wound_type;
    BODY_PART m_bones_body_parts;

protected:
    virtual void load_critical_wound_bones() {}

    virtual bool critical_wound_external_conditions_suitable() { return true; }
    virtual void critical_wounded_state_start() {}

    bool update_critical_wounded(const u16& bone_id, const float& power, const float raw_power = 0.f);

public:
    IC void critical_wounded_state_stop();

    // NLC: start a critical-wound (stagger) of the given type without the hit-power threshold
    // (e.g. the pseudogiant stomp); false if already wounded or the conditions are not suitable
    bool force_critical_wound(CriticalWoundType type);
    // NLC: a killing hit from this object skips the CoP death animation, so the ragdoll gets the full impulse
    virtual bool nlc_kill_hit_ragdoll() const { return false; }
    // NLC (CHIMERA_SNORK_REDESIGN.md 22.1): a monster in jump flight; the path movement leaves the body to the physics
    virtual bool nlc_jump_in_flight() const { return false; }

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.15, 5.21 ): an anomaly dissolves this body, a mutant's or a stalker's
    virtual void renderable_Render(u32 context_id, IRenderable* root) override;
    void nlc_eaten(float& share, float& ground) override;
    void nlc_cut_from_save(ALife::_TIME_ID died); // at its spawn; died = 0: it lives
    void nlc_cut_update(); // docs/HARVEST_PARTS_DESIGN.md 2.6: its bones were hidden or shown, or it came dead from a save
    u32 nlc_coat() const; // the shaders its skin has now: rime, a film, or its own ( IRenderVisual::nlc* )
    bool nlc_eat_start(float seconds, Fvector& ground, bool dry = false); // dry: a Greedy sucks it dry, nlc_eaten.h. false = it cannot be; ground = the spot under it
    bool nlc_eat_step(float dt); // false = nothing is left
    void nlc_eat_stop(); // whole again
    float nlc_eat_at() const; // 0 .. 1, < 0 = nobody eats it
    float nlc_flesh_gone() const; // 0 .. 1
    bool nlc_eat_bones(CPhysicsShellHolder& bones, struct SNlcCrumble& c); // its real skeleton has come; false = too late

    // NLC Snezhnaya ( docs/ANOMALY_VISUALS_DESIGN.md 5.12d B ): each burst adds points of cold; at the limit of its kind the zone kills it. Until the cold is
    // gone it is slow, frosted and cold air runs off it. 30 s after the last burst the cold leaves within 5 s; a frozen corpse keeps it longer
    void nlc_cold_add(float points, float limit, u32 slow_ms, bool kills);
    float nlc_cold_points() const; // now
    float nlc_cold_share() const; // 0 .. 1 of the limit, as it shows: rises within half a second
    float nlc_cold_speed_k() const; // 1 = not slowed
    bool nlc_cold_leaves() const; // it thaws
    bool nlc_cold_leave_now(); // NLC test: false = it is not cold
    bool nlc_cold_through() const; // frozen through and not thawing: a body like that is left alone by the ice ( 5.12e D )
    void nlc_cold_keep(); // it does not thaw as long as this is called; afterwards it stays frozen for as long as a fresh one
    // the ice cracks under it: so much slower ( 0 .. 1 ), forgotten 0.4 s after the last call; deadly = this burst will kill it, so all it does gets slower, not only its steps
    void nlc_cold_grip(float slow, bool deadly)
    {
        m_nlc_grip = slow;
        m_nlc_grip_deadly = deadly;
        m_nlc_grip_until = Device.dwTimeGlobal + 400;
    }
    // 5.12h B: frozen to death, but not in one frame: all it does runs down to nothing within ms while the rime climbs, then it dies ( statue: standing )
    void nlc_cold_stiffen(u32 ms, u16 killer, bool statue);
    bool nlc_cold_stiff() const { return m_nlc_stiff.to != 0 && g_Alive(); }
    float nlc_cold_time_k() const; // of clips, turning and steps, 1 = not slowed
    float nlc_cold_drag(float from, float by) const;
    float nlc_cold_brittle(const SHit& H); // 5.12k: frozen flesh breaks more easily: x the power of a hit
    bool nlc_lay_here() const { return m_nlc_came_dead && Position().distance_to_sqr(m_nlc_came_at) < 1.f; } // a body that came online where it still lies
    void nlc_cold_clear();
    // 5.11c F: Kisel's film on its legs: called while it is in there; look 0 .. 1 = how much of it shows, it dries within dry s afterwards
    void nlc_wet_in(float look, float dry, float film = 1.f); // film: 0 .. 1 how full it is
    float nlc_wet_out() const; // of the film while it is outside, 0 inside
    // docs/POLTERGEIST_DESIGN.md 6.6: soot of a fire on its skin, 0 .. 1; heat: how much glows in its cracks. Rime goes first, a film last
    void nlc_burnt_look(float share, float heat);
    float nlc_burnt_share() const { return m_nlc_burnt; }

private:
    struct SNlcWet
    {
        float at{}, want{}, top{}, dry{1.f}, film{1.f};
        u32 seen{}, step{}; // the last call, the last update
    } m_nlc_wet;
    class IRenderVisual* m_nlc_wet_on{}; // as m_nlc_frosted, with Kisel's film; rime wins over it
    void nlc_wet_update();
    void nlc_wet_clear();
    float m_nlc_burnt{}, m_nlc_burnt_heat{};
    class IRenderVisual* m_nlc_burnt_on{}; // as m_nlc_frosted, with soot
    void nlc_burnt_update();
    bool m_nlc_cut{}, m_nlc_cut_meat{}; // a dead one without a part: raw flesh, with or without a bone in it
    ALife::_TIME_ID m_nlc_died{}; // from the save, GetGameDeathTime starts anew with every load; 0 = it died here
    void nlc_skin_whole(); // no coat any more: its own shaders, or those with the raw flesh
    void nlc_burnt_clear();
    struct SNlcCold
    {
        float points{}, from{}, limit{1.f}; // from: the share it showed when the last burst came
        u32 at{}, slow_ms{}, hold{}, fade{}; // 0 = never been cold
        u32 rise{500}; // ms until it shows in full
    } m_nlc_cold;
    struct SNlcStiff
    {
        u32 at{}, to{}; // 0 = it is not dying
        float from{1.f}; // the time factor it began with
        u16 killer{u16(-1)};
        bool statue{}, done{};
    } m_nlc_stiff;
    float m_nlc_grip{};
    bool m_nlc_grip_deadly{};
    u32 m_nlc_grip_until{};
    u32 m_nlc_brittle_log{};
    bool m_nlc_came_dead{};
    Fvector m_nlc_came_at{};
    void nlc_body_rime(); // the player's visible body: his rime, not a cold of its own
    class IRenderVisual* m_nlc_frosted{}; // the model that has the shaders with rime ( a bloodsucker changes its model ), only to compare
protected:
    void nlc_cold_update();
    virtual void nlc_on_stiffen() {}

private:
    // cold air that runs off it: haze ( ssfx_haze and ssfx_haze_bodies ) or particles
    CParticlesObject* m_nlc_vapour{};
    bool m_nlc_vapour_haze{}, m_nlc_vapour_thick{};
    u32 m_nlc_vapour_sun{};
    void nlc_vapour_update();
    void nlc_vapour_stop(bool at_once);
public:
    void nlc_vapour_leave(); // it breaks to pieces, the cold air stays behind and drifts apart
private:
    class CNlcEatenBody* m_nlc_eaten{};
    bool m_nlc_eaten_usable{}; // it could be searched before

public:
    IC bool critically_wounded();
    IC const u32& critical_wound_type() const;

    //////////////////////////////////////////////////////////////////////////
private:
    bool m_invulnerable;

public:
    IC void invulnerable(const bool& invulnerable);
    IC bool invulnerable() const;

protected:
    bool m_update_rotation_on_frame;

private:
    bool m_movement_enabled_before_animation_controller;

public:
    virtual void create_anim_mov_ctrl(CBlend* b);
    virtual void destroy_anim_mov_ctrl();

    bool m_visible_for_zones;
    virtual bool IsVisibleForZones() { return m_visible_for_zones; }

    // NLC: scripted psy phantom (sivol_psy_phantoms): invisible to AI vision (hit / sound memory can still pick it),
    // stalkers never throw grenades
    void nlc_set_phantom(bool value);
    bool nlc_phantom() const { return m_nlc_phantom; }
    // NLC: a monster knows `enemy` at once (phantom awareness without the zero-power hit); not for stalkers
    void nlc_add_enemy(CScriptGameObject* enemy);
    // NLC: a stalker knows `enemy` and its current position at once, without line of sight (phantom awareness); the
    // stalker counterpart of nlc_add_enemy, does nothing for monsters
    void nlc_reveal_enemy(CScriptGameObject* enemy);
    // NLC (docs/STEALTH_DESIGN.md 21.16): the same, but the record holds a guessed position (level vertex from the
    // script, or the vertex under the point; neither valid: the true position) instead of the enemy's own: combat
    // starts toward where the stalker thinks the shot came from. False when nothing was revealed.
    bool nlc_reveal_enemy_at(CScriptGameObject* enemy, const Fvector& position, u32 level_vertex_id);
    // NLC: controller thralls for scripts (save/load): ids as "1,2,3", and re-taking one after a load
    LPCSTR nlc_controller_thralls();
    bool nlc_controller_take(CScriptGameObject* thrall);
    LPCSTR nlc_controller_phase();
    u32 nlc_controller_herd_call(u32 duration_ms);

private:
    bool m_nlc_phantom{};
    shared_str m_nlc_thralls_buf;

public:
    void ForceTransform(const Fmatrix& m) override;

    // -----------------------------------------------------------------------------
    // Anomaly Detector
private:
    CAnomalyDetector* m_anomaly_detector;

public:
    CAnomalyDetector& anomaly_detector() { return (*m_anomaly_detector); }
    // -----------------------------------------------------------------------------
};

#include "custommonster_inline.h"
