////////////////////////////////////////////////////////////////////////////
//	Module 		: ai_stalker.h
//	Created 	: 25.02.2003
//  Modified 	: 25.02.2003
//	Author		: Dmitriy Iassenev
//	Description : AI Behaviour for monster "Stalker"
////////////////////////////////////////////////////////////////////////////

#pragma once

#include "../../CustomMonster.h"
#include "../../object_handler.h"
#include "../../AI_PhraseDialogManager.h"
#include "../../step_manager.h"
#include "script_export_space.h"

#ifdef DEBUG
template <typename _object_type>
class CActionBase;

template <typename _object_type>
class CPropertyEvaluator;

template <typename _object_type, bool _reverse_search, typename _world_operator, typename _condition_evaluator, typename _world_operator_ptr, typename _condition_evaluator_ptr>
class CActionPlanner;

typedef CActionPlanner<CScriptGameObject, false, CActionBase<CScriptGameObject>, CPropertyEvaluator<CScriptGameObject>, CActionBase<CScriptGameObject>*,
                       CPropertyEvaluator<CScriptGameObject>*>
    script_planner;
#endif

namespace MonsterSpace
{
enum EMovementDirection;
};

namespace StalkerSpace
{
enum EBodyAction;
};

enum ECriticalWoundType;

class CALifeSimulator;
class CCharacterPhysicsSupport;
class CWeapon;
class CCoverPoint;
class CCoverEvaluatorCloseToEnemy;
class CCoverEvaluatorFarFromEnemy;
class CCoverEvaluatorBest;
class CCoverEvaluatorAngle;
class CCoverEvaluatorSafe;
class CCoverEvaluatorRandomGame;
class CCoverEvaluatorAmbush;
class CCoverEvaluatorBestByTime;
class CAgentManager;
class CMotionDef;
class CStalkerAnimationManager;
class CStalkerPlanner;
class CSightManager;
class CStalkerMovementManager;
class CStalkerSoundDataVisitor;
class CWeaponShotEffector;
struct SBoneProtections;
class CBaseMonster;
class CDangerLocation;
class CRestrictedObject;

u32 nlc_crit_anim_slot(u32 slot); // NLC: weapon animation type -> critical-hit animation set (ai_stalker_fire.cpp)

class CAI_Stalker : public CCustomMonster, public CObjectHandler, public CAI_PhraseDialogManager, public CStepManager
{
private:
    typedef CCustomMonster inherited;

public:
    using inherited::evaluate;
    using inherited::useful;

private:
    CStalkerAnimationManager* m_animation_manager;
    CStalkerPlanner* m_brain{};
    CSightManager* m_sight_manager;
    CStalkerMovementManager* m_movement_manager;

#ifdef DEBUG
    const script_planner* m_debug_planner;
#endif

    // ALife
private:
    SBoneProtections* m_boneHitProtection;

public:
    SBoneProtections* bone_hit_protection() const { return m_boneHitProtection; } // NLC: script export
    bool nlc_relation_exempt() const { return m_nlc_relation_exempt; } // NLC: quest exemption (relation_registry_actions.cpp)
    void nlc_relation_exempt(bool exempt) { m_nlc_relation_exempt = exempt; }
    // NLC: factor on this stalker's footstep volume, and so on how far others hear it (a sneaking NPC sets it low;
    // scripts: nlc_step_k, see sivol_melee). Not saved: it is 1 again after a load or an online switch.
    float nlc_step_k() const { return m_nlc_step_k; }
    void nlc_on_stiffen() override; // Snezhnaya freezes him to death
    void nlc_step_k(float k) { m_nlc_step_k = k; }
    float step_volume_k() override { return m_nlc_step_k; }

private:
    // NLC: head-hit concussion (docs/damage_model/DESIGN_npc_damage_model.md 14, E4). A surviving bullet hit on a
    // critical-wound head bone where armour absorbed at least nlc_concussion_min_absorb of the power
    // multiplies the weapon dispersion by nlc_concussion_disp_k for nlc_concussion_time ms.
    float m_nlc_concussion_min_absorb{};
    u32 m_nlc_concussion_time{};
    float m_nlc_concussion_disp_k{1.f};
    bool m_nlc_concussion_force_anim{};
    u32 m_nlc_concussion_until{};
    void nlc_check_concussion(u16 bone, float raw_power, float power);
    // NLC: impact stagger (docs/damage_model/DESIGN_npc_damage_model.md 21), off while nlc_impact_power is 0
    float m_nlc_impact_power{};
    u32 m_nlc_impact_window{60};
    u32 m_nlc_impact_aim_time{};
    u32 m_nlc_impact_cooldown{};
    float m_nlc_impact_raw{};
    float m_nlc_impact_post{};
    u32 m_nlc_impact_start{};
    u32 m_nlc_impact_ready{};
    bool m_nlc_impact_pending{};
    void nlc_check_impact(u16 bone, float raw_power, float power);
    // NLC: forced stagger requests (section 21.1): retry queue and the no-animation fallback
    u32 m_nlc_stagger_retry{};
    u32 m_nlc_stagger_queue_until{};
    u32 m_nlc_stagger_queue_type{};
    bool m_nlc_stagger_queue_impact{};
    LPCSTR nlc_stagger_block_reason();
    void nlc_request_stagger(u32 type, bool impact, LPCSTR source, float raw, float absorbed);
    void nlc_stagger_fallback(bool impact);
    void nlc_update_stagger_queue();

public:
    // NLC: aim and engagement against mutants (docs/damage_model/DESIGN_npc_aim_vs_mutants.md 6, nlc_mutant_aim.h).
    // Runtime only (not saved). The script log (sivol_mut_aim_log.script) reads it through nlc_mut_get().
    struct SNlcMutHist
    {
        Fvector pos;
        u32 time;
    };
    struct SNlcMutState
    {
        static constexpr u32 HIST = 48;
        u16 target{u16(-1)}; // monster the aim history belongs to
        SNlcMutHist hist[HIST]{};
        u32 hist_n{}, hist_head{}; // ring buffer, hist_head = next write slot
        Fvector vel{};
        float lag_jit{1.f};
        u32 lag_reroll{};
        float lag_used{};
        // polish pass: a cloaked bloodsucker beyond cloak_blind_dist is aimed at this point (where it was last made out)
        Fvector blind_pos{};
        u32 blind_time{};
        bool blind_on{};
        u32 blind_fire_until{}, blind_fire_next{};
        // last shot at a mutant
        u16 shot_target{u16(-1)};
        float dist{}, ang_rate{}, side_speed{}, err_head{}, err_stale{}, err_shot{}, eye_age{};
        int mode{-1}; // 0 fresh direction, 1 switched off, 2 no mutant object sight
        u32 shot_time{};
        int gate{}; // last can_fire_to_enemy result (script_game_object4.cpp), > 0 fire, < 0 reason
        u32 gate_time{};
        // engagement (reset when the shot target changes or by nlc_mut_reset)
        u16 fight_target{u16(-1)};
        u32 fight_start{};
        u32 rounds[3]{}, hits[3]{}; // bands < 5, 5-15, > 15 m; hits: shots with at least one hit
        u32 pellets[3]{};            // every bullet/pellet hit (shotguns: several per shot)
        u32 shot_seq{}, hit_seq{u32(-1)}; // weapon shots so far / shot that already counted a hit
        u32 flinch_until{};          // melee flinch: a mutant hit us from close range (HitSignal)
        u32 strays{};                // bullet hits on another mutant while the fight target is alive (packs)
        u32 rounds_nosight{};        // shots while the selected enemy is a mutant but the sight is not aimed at it
        int nosight_type{-1};        // sight type of the last such shot (SightManager::ESightType)
        // range events
        u16 eng_id{u16(-1)};
        float eng_dist{};
        int eng_rule{};
        u32 eng_time{};
        u16 far_id{u16(-1)};
        float far_dist{};
        u32 far_time{};
        shared_str far_section;
    };
    SNlcMutState m_nlc_mut;
    const CBaseMonster* nlc_mut_sight_target() const; // sight object is a live CBaseMonster
    // the mutant the gun points at: the sight object (kind 0), or the selected enemy while a torso position sight looks
    // at its remembered place (kind 1, xrs look.fire_point when it is not seen)
    const CBaseMonster* nlc_mut_fire_target(int* kind = nullptr) const;
    int nlc_mut_sight_type() const; // current sight type, -1 without an action
    Fvector nlc_mut_aim_point(const CBaseMonster* monster, const Fvector& look_pos); // A2, from CSightAction
    bool nlc_aim_chest() const { return m_nlc_aim_chest; } // NLC: nlc_aim_chest, from CSightAction
    float nlc_mut_lag_ms(const CBaseMonster* monster);
    void nlc_mut_on_shot(CWeapon* weapon);
    void nlc_mut_on_hit(const CBaseMonster* monster);
    void nlc_mut_engage_event(const CEntityAlive* monster, float dist, int rule);
    bool nlc_mut_blind_fire_ok(const CEntityAlive* enemy); // pass 3: short bursts at a cloaked bloodsucker it cannot make out
    void nlc_mut_set_gate(int code)
    {
        m_nlc_mut.gate = code;
        m_nlc_mut.gate_time = Device.dwTimeGlobal;
    }
    void nlc_mut_reset_fight();
    float nlc_mut_get(LPCSTR key) const;
    static int nlc_mut_band(float dist) { return dist < 5.f ? 0 : (dist < 15.f ? 1 : 2); }

    // weapon dispersion
public:
    float m_fDispBase;

private:
    float m_disp_walk_stand;
    float m_disp_walk_crouch;
    float m_disp_run_stand;
    float m_disp_run_crouch;
    float m_disp_stand_stand;
    float m_disp_stand_crouch;
    float m_disp_stand_stand_zoom;
    float m_disp_stand_crouch_zoom;
    float m_nlc_psy_disp_k{}; // NLC: nlc_psy_dispersion_k, dispersion x (1 + k * (1 - psy health))
    // NLC: nlc_aim_chest (zombified stalkers): in the engine's own combat, aim at a living actor's / stalker's chest bone
    // from the eye instead of its centre from our centre (that aim lands ~0.7 m high, on the head; sight_action.cpp)
    bool m_nlc_aim_chest{};
    // NLC: quest exemption, set by script (not saved): the actor attacking or killing this stalker changes no
    // reputation or goodwill (relation_registry_actions.cpp ATTACK / KILL; docs/YURIK_QUEST_DESIGN.md 8)
    bool m_nlc_relation_exempt{};
    float m_nlc_step_k{1.f};
    float nlc_weapon_accuracy_base() const;
    bool m_fast_can_kill_entity;

private:
    float m_power_fx_factor;

private:
    float m_fRankDisperison;
    float m_fRankVisibility;
    float m_fRankImmunity;

public:
    float nlc_rank_immunity() const { return m_fRankImmunity; }

private:

    // best item/ammo selection members
public:
    bool m_item_actuality;
    CInventoryItem* m_best_item_to_kill;
    float m_best_item_value;
    CInventoryItem* m_best_ammo;
    const CInventoryItem* m_best_found_item_to_kill;
    const CInventoryItem* m_best_found_ammo;

    // covers being used
public:
    CCoverEvaluatorCloseToEnemy* m_ce_close;
    CCoverEvaluatorFarFromEnemy* m_ce_far;
    CCoverEvaluatorBest* m_ce_best;
    CCoverEvaluatorAngle* m_ce_angle;
    CCoverEvaluatorSafe* m_ce_safe;
    CCoverEvaluatorRandomGame* m_ce_random_game;
    CCoverEvaluatorAmbush* m_ce_ambush;
    CCoverEvaluatorBestByTime* m_ce_best_by_time;

    // physics support
public:
    CCharacterPhysicsSupport* m_pPhysics_support;

public:
    bool m_wounded{};
    bool m_headshot{};
    bool m_nlc_last_hit_head{}; // NLC: latest hit (while alive) was on a critical-wound head bone
    u32 m_nlc_last_hit_time{};

public:
    CAI_Stalker();
    virtual ~CAI_Stalker();

public:
    virtual CCharacterPhysicsSupport* character_physics_support() { return m_pPhysics_support; }
    virtual CPHDestroyable* ph_destroyable();
    virtual CAttachmentOwner* cast_attachment_owner() { return this; }
    virtual CInventoryOwner* cast_inventory_owner() { return this; }
    virtual CEntityAlive* cast_entity_alive() { return this; }
    virtual CEntity* cast_entity() { return this; }
    virtual CGameObject* cast_game_object() { return this; }
    virtual CPhysicsShellHolder* cast_physics_shell_holder() { return this; }
    virtual CParticlesPlayer* cast_particles_player() { return this; }
    virtual Feel::Sound* dcast_FeelSound() { return this; }
    virtual CAI_Stalker* cast_stalker() { return this; }
    virtual CCustomMonster* cast_custom_monster() { return this; }
    virtual CScriptEntity* cast_script_entity() { return this; }

public:
    void init();
    virtual void Load(LPCSTR section);
    virtual void reinit();
    virtual void reload(LPCSTR section);
    virtual void LoadSounds(LPCSTR section);

    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Export(CSE_Abstract* E);
    virtual void net_Destroy();
    virtual void net_Save(NET_Packet& P);
    virtual BOOL net_SaveRelevant();
    virtual void net_Relcase(CObject* O);

    // save/load server serialization
    virtual void save(NET_Packet& output_packet);
    virtual void load(IReader& input_packet);

    virtual void UpdateCL();
    virtual void shedule_Update(u32 dt);
    virtual void Think();
    virtual void SelectAnimation(const Fvector& _view, const Fvector& _move, float speed);
    virtual BOOL UsedAI_Locations();

    virtual void g_WeaponBones(int& L, int& R1, int& R2);
    virtual void g_fireParams(CHudItem* pHudItem, Fvector& P, Fvector& D, const bool for_cursor = false) override;
    virtual void HitSignal(float P, Fvector& vLocalDir, CObject* who, s16 element);
    virtual void Die(CObject* who);

    virtual void OnEvent(NET_Packet& P, u16 type);
    virtual void feel_touch_new(CObject* O);

    virtual void renderable_Render(u32 context_id, IRenderable* root) override;
    virtual void Exec_Look(float dt);
    virtual void Hit(SHit* pHDS);
    virtual void PHHit(SHit& H);
    virtual BOOL feel_vision_isRelevant(CObject* who);
    virtual float Radius() const;
#ifdef DEBUG
    virtual void OnHUDDraw(CCustomHUD* hud, u32 context_id, IRenderable* root) override;
    virtual void OnRender();
#endif

    virtual bool useful(const CItemManager* manager, const CGameObject* object) const;
    virtual float evaluate(const CItemManager* manager, const CGameObject* object) const;
    virtual bool useful(const CEnemyManager* manager, const CEntityAlive* object) const;

    // PDA && Dialogs
    //	virtual void						ReceivePdaMessage					(u16 who, EPdaMsg msg, shared_str info_id);
    virtual void UpdateAvailableDialogs(CPhraseDialogManager* partner);

    // scripts
    virtual CWeapon* GetCurrentWeapon() const;
    virtual u32 GetWeaponAmmo() const;
    //	virtual CInventoryItem				*GetCurrentEquipment	() const; <- moved to InventoryOwner::GetCurrentOutfit
    virtual CInventoryItem* GetMedikit() const;
    virtual CInventoryItem* GetFood() const;
    virtual bool bfAssignMovement(CScriptEntityAction* tpEntityAction);
    virtual bool bfAssignWatch(CScriptEntityAction* tpEntityAction);
    virtual void ResetScriptData(void* P = 0);
    virtual bool bfAssignObject(CScriptEntityAction* tpEntityAction);
    virtual bool bfAssignAnimation(CScriptEntityAction* tpEntityAction);

    // physics
    virtual u16 PHGetSyncItemsNumber() { return inherited ::PHGetSyncItemsNumber(); }
    virtual CPHSynchronize* PHGetSyncItem(u16 item) { return inherited ::PHGetSyncItem(item); }
    virtual void PHUnFreeze() { return inherited ::PHUnFreeze(); }
    virtual void PHFreeze() { return inherited ::PHFreeze(); }

    // miscellanious functions
    void DropItemSendMessage(CObject* O);
    bool bfCheckForNodeVisibility(u32 dwNodeID, bool bIfRyPick = false);
    virtual ALife::ERelationType tfGetRelationType(const CEntityAlive* tpEntityAlive) const;
    virtual const SRotation Orientation() const;
    virtual const MonsterSpace::SBoneRotation& head_orientation() const;

    // InventoryOwner stuff
    virtual bool CanPutInSlot(PIItem item, u32 slot) override;

    //////////////////////////////////////////////////////////////////////////
    // action/evaluators support functions
    //////////////////////////////////////////////////////////////////////////
public:
    virtual void OnItemTake(CInventoryItem* inventory_item);
    virtual void OnItemDrop(CInventoryItem* inventory_item);
    bool item_to_kill();
    bool item_can_kill();
    bool remember_item_to_kill();
    bool remember_ammo();
    bool ready_to_kill();
    bool ready_to_detour();
    void update_best_item_info();
    virtual float GetWeaponAccuracy() const;
    virtual bool unlimited_ammo();
    virtual void spawn_supplies();
    CAgentManager& agent_manager() const;

    virtual bool human_being() const { return (true); }

    bool undetected_anomaly();
    bool inside_anomaly();

private:
    bool m_can_kill_member;
    bool m_can_kill_enemy;
    float m_pick_distance;
    u32 m_pick_frame_id;
    collide::rq_results rq_storage;

private:
    void can_kill_entity(const Fvector& position, const Fvector& direction, float distance, collide::rq_results& rq_storage);
    void can_kill_entity_from(const Fvector& position, Fvector direction, float distance);
    void update_can_kill_info();

public:
    bool can_kill_member();
    bool can_kill_enemy();
    float pick_distance();
    IC float start_pick_distance() const;
    bool fire_make_sense();
    bool can_fire_to_enemy(const CEntityAlive* enemy);

    LPCSTR Name() override { return CInventoryOwner::Name(); }
    
    virtual BOOL feel_touch_contact(CObject* O);
    virtual BOOL feel_touch_on_contact(CObject* O);

    //флаги, какие действия совершал актер по отношению к сталкеру
    //(помог, атаковал и т.д.)
    Flags32 m_actor_relation_flags;

    // ALife
private:
    struct CTradeItem
    {
        CInventoryItem* m_item;
        ALife::_OBJECT_ID m_owner_id;
        ALife::_OBJECT_ID m_new_owner_id;

        IC CTradeItem(CInventoryItem* item, ALife::_OBJECT_ID owner_id, ALife::_OBJECT_ID new_owner_id)
        {
            m_item = item;
            m_owner_id = owner_id;
            m_new_owner_id = new_owner_id;
        }

        IC bool operator<(const CTradeItem& trade_item) const;
        IC bool operator==(u16 id) const;
    };

private:
    CGameObject* m_trader_game_object;
    CInventoryOwner* m_current_trader;
    xr_vector<CTradeItem> m_temp_items;
    u32 m_total_money;
    bool m_sell_info_actuality;

protected:
    u32 fill_items(CInventory& inventory, CGameObject* old_owner, ALife::_OBJECT_ID new_owner_id);

    IC void buy_item_virtual(CTradeItem& item);
    void attach_available_ammo(CWeapon* weapon);
    void choose_food();
    void choose_weapon(ALife::EWeaponPriorityType weapon_priority_type);
    void choose_medikit();
    // void						choose_detector					();
    void choose_equipment();

    void select_items();
    void transfer_item(CInventoryItem* item, CGameObject* old_owner, CGameObject* new_owner);

    void update_sell_info();
    bool tradable_item(CInventoryItem* inventory_item, const u16& current_owner_id);
    bool can_sell(CInventoryItem const* item);
    bool can_take(CInventoryItem const* item);

    bool non_conflicted(const CInventoryItem* item, const CWeapon* new_weapon) const;
    bool enough_ammo(const CWeapon* new_weapon) const;
    bool conflicted(const CInventoryItem* item, const CWeapon* new_weapon, bool new_wepon_enough_ammo, int new_weapon_rank) const;
    void update_conflicted(CInventoryItem* item, const CWeapon* new_weapon);
    void remove_personal_only_ammo(const CInventoryItem* item);
    void on_after_take(const CGameObject* object);
    virtual bool AllowItemToTrade(CInventoryItem const* item, EItemPlace place) const;

public:
    IC CStalkerAnimationManager& animation() const;
    IC CStalkerPlanner& brain() const;
    IC CSightManager& sight() const;

private:
    CStalkerSoundDataVisitor* m_sound_user_data_visitor;

protected:
    virtual CSound_UserDataVisitor* create_sound_visitor();
    virtual CMemoryManager* create_memory_manager();
    virtual CMovementManager* create_movement_manager();

public:
    IC CStalkerMovementManager& movement() const;
    virtual DLL_Pure* _construct();

private:
    IC bool frame_check(u32& frame);
    virtual bool natural_weapon() const { return false; }
    virtual bool natural_detector() const { return false; }
    virtual bool use_center_to_aim() const;
    void process_enemies();

private:
    bool m_group_behaviour;

public:
    IC bool group_behaviour() const;
    virtual void update_range_fov(float& new_range, float& new_fov, float start_range, float start_fov);
    void update_object_handler();
    bool zoom_state() const;
    void react_on_grenades();
    void react_on_member_death();

private:
    CWeaponShotEffector* m_weapon_shot_effector;

public:
    virtual void on_weapon_shot_start(CWeapon* weapon);
    virtual void on_weapon_shot_stop(CWeapon* weapon);
    virtual void on_weapon_hide(CWeapon* weapon);
    IC CWeaponShotEffector& weapon_shot_effector() const;
    IC Fvector weapon_shot_effector_direction(const Fvector& current) const;
#ifdef DEBUG
    virtual void UpdateCamera();
#endif
    virtual bool can_attach(const CInventoryItem* inventory_item) const;
    virtual bool use_simplified_visual() const { return (already_dead()); };
#ifdef DEBUG
    void debug_planner(const script_planner* planner);
#endif

private:
    u32 m_min_queue_size_far;
    u32 m_max_queue_size_far;
    u32 m_min_queue_interval_far;
    u32 m_max_queue_interval_far;

    u32 m_min_queue_size_medium;
    u32 m_max_queue_size_medium;
    u32 m_min_queue_interval_medium;
    u32 m_max_queue_interval_medium;

    u32 m_min_queue_size_close;
    u32 m_max_queue_size_close;
    u32 m_min_queue_interval_close;
    u32 m_max_queue_interval_close;

public:
    IC u32 min_queue_size_far() const;
    IC u32 max_queue_size_far() const;
    IC u32 min_queue_interval_far() const;
    IC u32 max_queue_interval_far() const;

    IC u32 min_queue_size_medium() const;
    IC u32 max_queue_size_medium() const;
    IC u32 min_queue_interval_medium() const;
    IC u32 max_queue_interval_medium() const;

    IC u32 min_queue_size_close() const;
    IC u32 max_queue_size_close() const;
    IC u32 min_queue_interval_close() const;
    IC u32 max_queue_interval_close() const;

public:
    using on_best_cover_changed_delegate = fastdelegate::FastDelegate<void(const CCoverPoint*, const CCoverPoint*)>;

private:
    typedef xr_vector<on_best_cover_changed_delegate> cover_delegates;

private:
    cover_delegates m_cover_delegates;
    const CCoverPoint* m_best_cover;
    float m_best_cover_value;
    bool m_best_cover_actual;
    bool m_best_cover_can_try_advance;
    const CCoverPoint* m_best_cover_advance_cover;

private:
    float best_cover_value(const Fvector& position_to_cover_from);
    const CCoverPoint* find_best_cover(const Fvector& position_to_cover_from);
    void update_best_cover_actuality(const Fvector& position_to_cover_from);
    void on_best_cover_changed(const CCoverPoint* new_cover, const CCoverPoint* old_cover);

public:
    void best_cover_can_try_advance();
    const CCoverPoint* best_cover(const Fvector& position_to_cover_from);

public:
    void subscribe_on_best_cover_changed(const on_best_cover_changed_delegate& delegate);
    void unsubscribe_on_best_cover_changed(const on_best_cover_changed_delegate& delegate);

public:
    virtual void on_enemy_change(const CEntityAlive* enemy);
    virtual void on_restrictions_change();
    void on_cover_blocked(const CCoverPoint* cover);
    void on_danger_location_add(const CDangerLocation& location);
    void on_danger_location_remove(const CDangerLocation& location);

public:
    void wounded(bool value);
    bool wounded(const CRestrictedObject* object) const;
    IC bool wounded() const;

    // throwing grenades
private:
    // actuality parameters
    bool m_throw_actual;
    Fvector m_computed_object_position;
    Fvector m_computed_object_direction;
    // target parameters
    Fvector m_throw_target_position;
    CObject* m_throw_ignore_object;
    // computed
    Fvector m_throw_position;
    Fvector m_throw_velocity;
    // collision prediction
    Fvector m_throw_collide_position;
    bool m_throw_enabled;

    u32 m_last_throw_time;
    u32 m_throw_time_interval;

#ifdef DEBUG
    xr_vector<Fvector> m_throw_picks;
#endif // DEBUG

public:
    IC const bool& throw_enabled();

private:
    bool m_can_throw_grenades;

public:
    IC const bool& can_throw_grenades() const;
    IC void can_throw_grenades(const bool& value);

private:
    bool throw_check_error(float low, float high, const Fvector& start, const Fvector& velocity, const Fvector& gravity);
    void check_throw_trajectory(const float& throw_time);
    void throw_target_impl(const Fvector& position, CObject* throw_ignore_object);
    void compute_throw_miss(u32 const vertex_id);

public:
    virtual bool use_default_throw_force();
    virtual float missile_throw_force();
    virtual bool use_throw_randomness();
    void throw_target(const Fvector& position, CObject* throw_ignore_object = nullptr);
    void throw_target(const Fvector& position, u32 const vertex_id, CObject* throw_ignore_object = nullptr);
    IC const Fvector& throw_target() const;
    void update_throw_params();
    void on_throw_completed();
    IC const u32& last_throw_time() const;

#ifdef DEBUG
public:
    void dbg_draw_vision();
    void dbg_draw_visibility_rays();
#endif

    //////////////////////////////////////////////////////////////////////////
    // Critical Wounds
    //////////////////////////////////////////////////////////////////////////
private:
    virtual void load_critical_wound_bones();
    virtual bool critical_wound_external_conditions_suitable();
    virtual void critical_wounded_state_start();

    void fill_bones_body_parts(LPCSTR bone_id, const ECriticalWoundType& wound_type);

public:
    typedef xr_vector<float> CRITICAL_WOUND_WEIGHTS;

private:
    CRITICAL_WOUND_WEIGHTS m_critical_wound_weights;

public:
    bool critically_wounded();
    IC const CRITICAL_WOUND_WEIGHTS& critical_wound_weights() const;
    // NLC: ends a stagger whose clip can no longer be chosen (no firearm in hand); docs/COMBAT_FIXES_BATCH_DESIGN.md A
    void nlc_end_stalled_critical_hit(LPCSTR reason);

private:
    bool can_cry_enemy_is_wounded() const;
    void on_critical_wound_initiator(const CAI_Stalker* critically_wounded);
    void on_enemy_wounded_or_killed(const CAI_Stalker* wounded_or_killed);
    void notify_on_wounded_or_killed(CObject* object);
    void notify_on_wounded_or_killed();
    void remove_critical_hit();
    //////////////////////////////////////////////////////////////////////////
private:
    bool m_registered_in_combat_on_migration;

public:
    virtual void on_before_change_team();
    virtual void on_after_change_team();

private:
    bool m_sight_enabled_before_animation_controller;

public:
    virtual void create_anim_mov_ctrl(CBlend* b);
    virtual void destroy_anim_mov_ctrl();

private:
    bool m_can_select_items;

public:
    IC const u32& throw_time_interval() const;
    IC void throw_time_interval(const u32& value);

public:
    DECLARE_SCRIPT_REGISTER_FUNCTION
};
add_to_type_list(CAI_Stalker)
#undef script_type_list
#define script_type_list save_type_list(CAI_Stalker)

#include "ai_stalker_inline.h"
