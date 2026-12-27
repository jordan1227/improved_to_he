#pragma once

#include "../BaseMonster/base_monster.h"
#include "../ai_monster_bones.h"
#include "../controlled_actor.h"
#include "../anim_triple.h"
#include "script_export_space.h"
#include "bloodsucker_alien.h"

class CActor;

class CAI_Bloodsucker : public CBaseMonster, public CControlledActor
{
    typedef CBaseMonster inherited;

public:
    CAI_Bloodsucker();
    virtual ~CAI_Bloodsucker();

    bool nlc_ability(LPCSTR name, float k, float* cur) override; // NLC: per-object ability factors

    virtual void reinit();
    virtual void reload(LPCSTR section);

    virtual void UpdateCL();
    virtual void shedule_Update(u32 dt);
    virtual void Die(CObject* who);
    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void Load(LPCSTR section);
    virtual void Hit(SHit* pHDS);

    virtual void CheckSpecParams(u32 spec_params);
    virtual bool ability_invisibility() { return true; }
    virtual bool ability_pitch_correction() { return false; }
    virtual bool ability_can_drag() { return true; }

    virtual void post_fsm_update();

    virtual bool use_center_to_aim() const { return true; }
    virtual bool check_start_conditions(ControlCom::EControlType);
    virtual void on_activate_control(ControlCom::EControlType); // NLC
    virtual void HitEntityInJump(const CEntity* pEntity); // NLC: pounce
    virtual float step_volume_k(); // NLC: faint steps while cloaked
    virtual bool nlc_cloak_keeps_gait(); // NLC: edge sneak
    void HitEntity(const CEntity* pEntity, float fDamage, float impulse, Fvector& dir, ALife::EHitType hit_type = ALife::eHitTypeWound, bool draw_hit_marks = true) override;
    virtual bool nlc_run_target_override(Fvector& position, u32& vertex); // NLC: flank charge while unwatched
    virtual bool nlc_run_override_exact() const;

    //--------------------------------------------------------------------
    // Utils
    //--------------------------------------------------------------------
    void move_actor_cam(float angle);

    //--------------------------------------------------------------------
    // Bones
    //--------------------------------------------------------------------
private:
    static void BoneCallback(CBoneInstance* B);
    void vfAssignBones();
    void LookDirection(Fvector to_dir, float bone_turn_speed);

    bonesManipulation Bones;

    CBoneInstance* bone_spine;
    CBoneInstance* bone_head;
    bool collision_hit_off;

    //--------------------------------------------------------------------
    // Invisibility
    //--------------------------------------------------------------------
private:
    SMotionVel invisible_vel;
    LPCSTR invisible_particle_name;

public:
    void start_invisible_predator();
    void stop_invisible_predator();
    void nlc_on_stiffen() override;

    virtual bool in_solid_state();

    //--------------------------------------------------------------------
    // Vampire
    //--------------------------------------------------------------------
public:
    bool m_vampire_enable;
    u32 m_vampire_min_delay;
    float m_vampire_wound;
    float m_vampire_hold_time;
    float m_vampire_loss_health_speed;

    static u32 m_time_last_vampire;
    SAnimationTripleData anim_triple_vampire;

    SPPInfo pp_vampire_effector;

    void ActivateVampireEffector();
    bool WantVampire();
    void SatisfyVampire();

    // u32             get_last_critical_hit_tick () { return m_last_critical_hit_tick; }
    // void            clear_last_critical_hit_tick () { m_last_critical_hit_tick = 0; }
private:
    // TTime                   m_last_critical_hit_tick;
    // float                   m_critical_hit_chance; //0..1
    // float                   m_critical_hit_camera_effector_angle;

    float m_vampire_want_value;
    float m_vampire_want_speed; // load from ltx

    float m_vampire_gain_health;
    float m_vampire_distance;

    void LoadVampirePPEffector(LPCSTR section);

    //--------------------------------------------------------------------
    // Alien
    //--------------------------------------------------------------------
public:
    CBloodsuckerAlien m_alien_control;

    void set_alien_control(bool val);

    //--------------------------------------------------------------------
    // Predator
    //--------------------------------------------------------------------
public:
    shared_str m_visual_default;
    LPCSTR m_visual_predator;
    bool m_predator;

    void predator_start();
    void predator_stop();
    void predator_freeze();
    void predator_unfreeze();
    void jump(const Fvector& position, float factor);
    //--------------------------------------------------------------------
    // Sounds
    //--------------------------------------------------------------------
public:
    enum EBloodsuckerSounds
    {
        eAdditionalSounds = MonsterSound::eMonsterSoundCustom,

        eVampireGrasp = eAdditionalSounds | 0,
        eVampireSucking = eAdditionalSounds | 1,
        eVampireHit = eAdditionalSounds | 2,
        eVampireStartHunt = eAdditionalSounds | 3,
        eGrowl = eAdditionalSounds | 5,
        eChangeVisibility = eAdditionalSounds | 6,
        eAlien = eAdditionalSounds | 7,
        eCloakBreath = eAdditionalSounds | 8, // NLC: the breathing tell
        eDodgeGrowl = eAdditionalSounds | 9, // NLC: the dodge tell (own channel: attack sounds cut the base-channel growl)
    };

    //--------------------------------------------------------------------

public:
    void set_manual_control(bool value) {}
    void manual_activate();
    void manual_deactivate();

    float get_vampire_distance() const { return m_vampire_distance; }

    virtual void renderable_Render(u32 context_id, IRenderable* root) override;

#ifdef DEBUG
    virtual CBaseMonster::SDebugInfo show_debug_info();

#ifdef DEBUG
    void debug_on_key(int key);
#endif

#endif

    //-------------------------------------------------------------------
    // Bloodsucker's    Visibility States
    //-------------------------------------------------------------------
public:
    enum visibility_t
    {
        unset = -1,
        no_visibility = 0,
        partial_visibility = 1,
        full_visibility = 2
    };

private:
    u32 m_visibility_state_change_min_delay;

    float m_full_visibility_radius;
    float m_partial_visibility_radius;

    visibility_t m_visibility_state;
    visibility_t m_force_visibility_state;
    TTime m_visibility_state_last_changed_time;

    TTime m_runaway_invisible_time;

public:
    virtual float GetTransparency() override;

    float get_full_visibility_radius();
    float get_partial_visibility_radius();
    TTime get_visibility_state_change_min_delay();

    void start_runaway_invisible() { m_runaway_invisible_time = Device.dwTimeGlobal; }
    void clear_runaway_invisible() { m_runaway_invisible_time = 0; }

    virtual bool can_be_seen() const { return get_visibility_state() == full_visibility; }
    visibility_t get_visibility_state() const;
    void set_visibility_state(visibility_t new_state);
    void force_visibility_state(int state);
    void update_invisibility();

public:
    u32 m_hits_before_vampire;
    u32 m_sufficient_hits_before_vampire;
    int m_sufficient_hits_before_vampire_random;
    virtual void on_attack_on_run_hit();
    bool done_enough_hits_before_vampire();

    //-------------------------------------------------------------------
    // NLC: evasion pass (docs/DESIGN_monster_movement_under_fire.md 6, 8-10, 20). Every key is read with
    // READ_IF_EXISTS from the monster's own section and defaults to the stock behaviour; evade_enabled = false
    // ([monster_evasion] or the section) turns all of it off.
    //-------------------------------------------------------------------
public:
    struct SNlcBloodsuckerParams
    {
        // cloak and lunge
        bool run_attack_cfg{}; // read Run_Attack_Dist / Run_Attack_Delay (the ability is added after control().load(), so they were never read)
        bool run_attack_decloak{}; // the lunge may start cloaked and decloaks on its start
        float cloak_lunge_radius{}; // full-visibility radius while the lunge is ready (0 = stock radius)
        float cloak_step_volume{1.f}; // step volume factor while cloaked
        bool cloak_melee_reveal{}; // the first melee swing decloaks
        bool amb_cloak_hold{}; // cloaked at the siege hold point, even within the full-visibility radius
        float sneak_near_dist{}; // edge sneak: closer than this, unseen, near the edge of the view (0 = off)
        float sneak_edge_cone{deg2rad(75.f)};
        bool amb_pounce{}; // experimental jump strike
        float pounce_min{4.f}, pounce_max{7.f}; // perch pounce range (pounce_perch_dist, else jump_min/max_distance), 3D feet to the enemy's centre
        float pounce_flat_min{4.f}, pounce_flat_max{7.f}; // flat-ground pounce range (pounce_flat_dist)
        float pounce_flat_factor{};
        float pounce_min_vy{}; // the flat pounce keeps at least this takeoff speed upward (m/s; too flat, it dies in place) // jump time divider on flat ground (> jump_factor: lower, faster, longer; 0 = jump_factor)
        shared_str pounce_anim; // glide clip (pounce_anim, default stand_attack_1)
        float pounce_hit_dist{2.2f};
        float pounce_max_angle{deg2rad(20.f)}; // jump_max_angle (rad in the config, as CControlJump reads it) // own hit test during the pounce: centre to centre (the stock test missed perched targets)
        float cloak_xray_radius{}; // never fully invisible this close to the enemy: at least x-ray (0 = off)
        u32 tac_recover_cooldown_rand{}; // + random 0..this ms on the hit-and-run cooldown
        int tac_pair_rank{}; // pair: the highest rank baits (strong 2, normal 1); a pair forms only with a rank >= 1
        Fvector2 tac_flank_arc_dist{12.f, 15.f}; // flanker: the arc around the player it moves on, cloaked
        float tac_flank_arc_angle{deg2rad(110.f)}; // ... until this far off the player's view (side or back)
        u32 tac_flank_arc_max_ms{8000}; // ... strikes anyway after this long
        u32 tac_flank_wait_ms{1500}; // in position: strikes when the player watches the bait, or after this long
        bool tac_bait_mock{}; // bait: mock charges in and out, roaring, instead of standing
        float tac_bait_mock_dist{3.5f};
        float tac_bait_sync_dist{5.f}; // bait: the real charge once a striking flanker is this close to the player
        bool cloak_counts_hidden{}; // cloaked, beyond the x-ray radius and outside the view cone counts as hidden
        bool tac_recover_zz{}; // hit and run: zigzag legs while it is watched
        bool tac_feint_lateral{}; // feint: vanish sideways when aimed at
        u32 pounce_perch_hold_ms{500}; // a perch counts after the enemy stood on it this long (a jump is no perch)
        u32 pounce_perch_latch_ms{}; // an established perch survives a flicker (a step on the rock) this long
        Fvector2 tac_recover_regen_v{}; // hit and run: extra health per second while it retreats, rolled per retreat
        bool tac_recover_stop_bleed{}; // hit and run: its wounds close when the retreat starts
        float tac_recover_pack_k{}; // hit-and-run threshold lowered by this per bloodsucker mate within 15 m (bolder)
        bool tac_low_hp_relentless{}; // hurt and no retreat possible: straight at the player (no stalk, feint, bait)
        Fvector2 vampire_turn_speed{0.5f, 4.f}; // grab camera turn speed range, rad/s (stock 0.5-4)
        float vampire_struggle_turn_k{}; // struggle share counted while the camera still turns
        float npc_disp_cloaked{1.f}; // NPC weapon dispersion factor against it: invisible
        float npc_disp_xray{1.f}; // ... x-ray
        bool melee_dodge{}; // quick dodge steps in melee range while aimed at
        float melee_dodge_range{3.5f};
        int melee_dodge_steps{2}; // steps per burst, then it attacks
        u32 melee_dodge_cd{3000};
        float melee_dodge_dist{2.3f}; // step target: this far from the player
        Fvector2 melee_dodge_angle{40.f, 60.f}; // degrees around the player per step
        u32 melee_dodge_ms{450};
        float melee_dodge_speed_k{1.3f}; // speed and animation speed of a step
        float melee_dodge_turn_k{3.f}; // turn rate during and after a step
        float cloak_breath_dist{}; // the breathing tell while cloaked this close to the player (0 = off)
        Fvector2 cloak_breath_ms{3000.f, 5000.f};
        Fvector2 melee_dodge_step{2.2f, 2.8f}; // step length, m (the angle around the player follows from it)
        u32 melee_dodge_min_ms{250}; // a step lasts at least this long
        u32 melee_dodge_gap_ms{350}; // between the steps of a burst
        u32 melee_dodge_lunge_ms{300}; // no lunge this soon after a step (the turn finishes first)
        u32 melee_dodge_max_ms{700}; // a step's time: its length at run speed + 150 ms, capped by this
        float melee_dodge_start_k{1.6f}; // speed factor for the first 150 ms of a step (the start from standstill)
        float melee_dodge_close_range{3.2f}; // between melee start distance and this (no swing, no lunge): closing steps
        u32 melee_dodge_close_cd{1200};
        float melee_dodge_counter{}; // chance to strike at once after the last step of a burst (no lunge pause)
        bool melee_dodge_sound{}; // a growl on the first step of a burst (the tell)
        bool melee_dodge_alternate{}; // steps of a burst switch sides (false: a burst circles one way; a switch costs a 180 deg turn)
        float melee_dodge_reverse_back{1.f}; // a step that switches sides also backs off this far (a 90 deg turn, not 180)
        float melee_dodge_max_turn{deg2rad(100.f)}; // a step needing a bigger turn is not taken (it turned in place instead of moving)
        u32 melee_dodge_swing_wait_ms{700}; // a step decided mid-swing starts when the swing animation ends (it cannot be cut), up to this
        float melee_dodge_min_clear{0.6f}; // a step must cover this share of its length (walls cut it short)
        u32 pounce_perch_blind_ms{400}; // at the perch spot, enemy not seen this long: pounce at it anyway (seen within pounce_perch_blind_mem_ms)
        u32 pounce_perch_blind_mem_ms{5000};
        float tac_recover_pack_min{0.3f}; // the pack never lowers the retreat threshold below this
        float tac_recover_min_move{6.f}; // a retreat point closer than this to it is no retreat
        float tac_recover_shot_boost_k{1.f}; // retreating, shot with no other point: a speed burst and a zigzag switch
        u32 tac_recover_shot_boost_ms{600};
        float tac_recover_zz_angle{deg2rad(30.f)}; // retreat zigzag: leg angle off the way to the point
        Fvector2 tac_recover_zz_ms{900.f, 1300.f}; // ... and leg time
        u32 tac_recover_block_ms{1500}; // a retreat that moved under 1 m in this long ends in a fight
        float tac_recover_pack_dist{15.f}; // pack mates within this make it bolder (tac_recover_pack_k)
        u8 lunge_reveal{2}; // visibility a lunge or pounce reveals: 1 x-ray (partial), 2 full (stock-like); the pounce never goes above x-ray
        u32 lunge_reveal_ms{}; // after a lunge or pounce: hold the reveal state this long or until the first melee swing (0 = off)
        float vampire_intent_dist{8.f}; // a grab from behind is planned this close: no lunge or pounce, stay cloaked
        float strike_reveal_margin{}; // > 0: fully visible within (start distance of a ready lunge / pounce + this); 0 = cloak_lunge_radius rule
        u32 strike_reveal_ms{300}; // ... and a strike only after this long fully visible (the tell)
        float cloak_cooldown_radius{5.f}; // full-visibility radius while no strike is ready
        float pounce_chance{1.f}; // chance a ready pounce is used (else this cycle is left to the lunge)
        u32 pounce_delay{3000}; // jump_delay: ms between pounces (also the cycle after a refused roll)
        float pounce_max_h{2.5f}; // pounce_perch_max_h (else jump_max_height): a perched enemy this high (feet above its ground point) can be pounced at
        bool pounce_flat{true}; // pounce at an enemy on flat ground (else only at a perch)
        float pounce_perch_chance{1.f}; // chance a ready pounce is used at a perched enemy (rolled per pounce cycle)
        u32 pounce_perch_wait_ms{4000}; // siege perch-strike spot: no pounce this long after arriving -> hide
        u32 pounce_perch_block_ms{20000}; // ... and no perch strike again for this long
        u32 pounce_bounce_grace_ms{}; // the pounce ignores velocity bounces this long after takeoff (0 = stock)
        u32 strike_reveal_max_ms{}; // a strike reveal without a strike ends after this long (0 = never)
        u32 strike_reveal_block_ms{3000}; // ... then no strike reveal for this long
        // flanks
        bool tac_stalk_flank{}; // stalk points on the player's flank first (perpendicular to the view)
        float tac_stalk_flank_angle{deg2rad(35.f)};
        bool charge_flank{}; // unwatched charge curves toward the player's flank or back
        float charge_flank_angle{deg2rad(100.f)}; // goal bearing from the player's view (90 flank, 180 back)
        float charge_flank_step{deg2rad(40.f)}; // bearing gained per waypoint
        Fvector2 charge_flank_dist{8.f, 30.f}; // only between these distances
        // vampire grab as a true ambush
        bool vampire_ambush{};
        float vampire_ambush_chance{1.f};
        u32 vampire_unseen_ms{3000};
        float vampire_behind_angle{deg2rad(120.f)};
        float vampire_struggle_look{8.f};
        float vampire_struggle_need{1500.f}; // raw mouse counts, abs(dx) + abs(dy)
        float vampire_struggle_wound_k{0.6f};
        float vampire_backhit_chance{}; // a hit from behind turns into the grab (0 = off)
        float vampire_backhit_damage_k{0.2f}; // share of that hit's damage dealt at once (the rest only when no grab follows)
        u32 vampire_backhit_window_ms{1500}; // the grab must start within this long after the hit
        float vampire_break_dist{}; // an ambush grab breaks beyond this distance (0 = MaxAttackDist)
        // tactics
        bool tac_recover_enabled{};
        float tac_recover_health{0.35f}, tac_recover_until{0.8f}, tac_recover_min_dist{4.f};
        Fvector2 tac_recover_dist{18.f, 30.f};
        u32 tac_recover_max_time{25000}, tac_recover_cooldown{45000};
        u32 tac_recover_min_time{}; // hide at least this long even when regeneration is fast
        float tac_recover_break_health{}; // below this it breaks away even at point blank (0 = never: cornered fights)
        float tac_return_angle{deg2rad(90.f)};
        bool tac_stalk_enabled{};
        Fvector2 tac_stalk_dist{15.f, 25.f};
        u32 tac_stalk_max_time{40000};
        bool tac_open_reload{}, tac_open_switch{};
        float tac_open_away_angle{deg2rad(100.f)};
        u32 tac_open_away_ms{1500};
        bool tac_feint_enabled{};
        Fvector2 tac_feint_dist{8.f, 14.f};
        float tac_feint_chance{0.4f};
        u32 tac_feint_cooldown{30000}, tac_feint_show_ms{1200};
        float tac_feint_flank_angle{deg2rad(100.f)};
        u8 tac_feint_vis{2}; // 1 x-ray, 2 full
        u32 tac_feint_cloak_ms{2000}; // after the show: cloaked this long while it vanishes or charges on
        bool tac_pair_enabled{};
        Fvector2 tac_bait_dist{10.f, 14.f};
        u32 tac_bait_max_time{15000};
        bool tac_bait_advance{}; // the bait in place walks slowly at the player instead of standing
        u8 tac_bait_vis{2}; // 1 x-ray, 2 full
        float tac_night_brightness{0.15f}, tac_night_dist_k{1.3f}, tac_night_time_k{1.5f}, tac_night_chance_add{0.2f};
    };

    SNlcBloodsuckerParams m_nlc_b;
    bool m_nlc_on{}; // evade_enabled and at least one of the features above is configured
    bool m_nlc_vampire_ambush{}; // vampire_ambush with the vampire grab enabled (read by the execute state)

    void nlc_bs_load(LPCSTR section);
    void nlc_set_cloak(visibility_t state, bool bypass_delay);
    bool nlc_cloak_override(visibility_t& state);
    bool nlc_cloak_rules(visibility_t& state);
    void nlc_pounce_hit_update();
    bool nlc_lunge_ready();
    bool nlc_vampire_ambush_ok(const CEntityAlive* enemy);
    void nlc_tactic_update();
    void nlc_pounce_update();

    virtual bool nlc_tactic_wanted() { return m_nlc_tac.want; }
    virtual bool nlc_siege_perch_strike(const CEntityAlive* enemy, float& strike_dist);
    virtual void nlc_siege_perch_shot();
    virtual bool nlc_siege_cloak_hidden(const Fvector& feet, const CEntityAlive* enemy) const;
    virtual bool nlc_melee_override(); // NLC: melee dodge steps
    virtual float nlc_enemy_danger_k(const CEntityAlive* e); // NLC polish pass: group target weights
    float nlc_npc_disp_k() const; // NLC: NPC weapon dispersion factor against this bloodsucker (cloak)
    virtual u32 nlc_jump_bounce_grace() const { return m_nlc_on ? m_nlc_b.pounce_bounce_grace_ms : 0; }
    virtual float nlc_jump_min_vy() const { return m_nlc_on ? m_nlc_b.pounce_min_vy : 0.f; }
    virtual void nlc_tactic_begin();
    virtual void nlc_tactic_execute();
    virtual void nlc_tactic_end();

private:
    enum ENlcTacMode : u8
    {
        eTacNone,
        eTacRecover, // hurt: back off hidden, regenerate, return from another side
        eTacStalk, // shadow the enemy outside its view, strike on an opening
        eTacFeint, // show itself, vanish, return from a flank
        eTacBait, // decloaked decoy in front while the flankers come from behind
    };
    enum ENlcTacRole : u8
    {
        eRoleNone,
        eRoleBait,
        eRoleFlanker,
    };
    enum ENlcTacPick : int
    {
        eTacPickNone,
        eTacPickFound,
        eTacPickDeferred, // the per-frame search budget is spent: try again next update
    };

    struct SNlcTactic
    {
        ENlcTacMode mode{eTacNone};
        bool want{};
        visibility_t force_vis{unset};
        u16 enemy_id{u16(-1)};
        u32 next_update{};
        u32 mode_start{};
        // movement
        bool moving{};
        bool have_target{};
        Fvector target{};
        u32 node{u32(-1)};
        u32 move_until{};
        u32 burned{u32(-1)};
        u32 hit_seen{};
        // cooldowns
        u32 recover_cd{};
        u32 feint_cd{};
        u32 stalk_block{};
        // recover / return
        Fvector left_dir{};
        bool bias_set{};
        Fvector bias{};
        // stalk
        u32 next_pick{};
        u32 next_repick_ok{};
        u32 away_since{};
        // feint
        u8 feint_phase{};
        u32 feint_until{};
        // bait / flank
        ENlcTacRole role{eRoleNone};
        u32 next_rank{};
        u32 committed_until{}; // this monster left a stalk to strike (the bait reads it)
        u32 next_growl{};
        u32 flank_pos_since{}; // flanker in position (off the view) since
        bool flank_struck{}; // flanker committed from the arc (the bait reads it)
        bool mock_out{}; // bait: on the way in of a mock charge
        u32 next_mock{};
        Fvector bait_home{};
        u32 bait_home_node{u32(-1)};
        bool roared{}; // bait: the tell before the flanker strikes
        s8 zz_side{}; // recover: zigzag leg side
        u32 zz_next{};
        float regen_v{}; // recover: extra health per second this retreat
        u32 regen_last{};
        Fvector prog_pos{}; // recover: progress check (blocked retreat)
        u32 prog_time{};
        // vampire grab roll (tactics.cpp)
        u8 bias_stage{}; // stalk pick preference: 0 flank (tac_stalk_flank), 1 own side, 2 none; back to 0 after a pick
        bool rolled_grab{};
        bool grab_ok{};
        bool night{};
    };

    SNlcTactic m_nlc_tac;
    bool m_nlc_tac_any{}; // some tac_*_enabled
    bool m_nlc_allow_jump{}; // true only inside the pounce call (check_start_conditions(eControlJump))
    u32 m_nlc_next_pounce{};
    bool m_nlc_melee_logged{};
    u32 m_nlc_reveal_until{}; // lunge / pounce reveal window (lunge_reveal_ms), ended by the first melee swing
    bool m_nlc_grab_intent{}; // a grab from behind is planned (vampire_intent_dist): no lunge, no pounce, cloaked
    u32 m_nlc_full_since{}; // fully visible since (0 = not fully visible), for strike_reveal_ms
    u32 m_nlc_pounce_ready_at{}; // next pounce cycle (pounce_delay after a pounce or a refused roll)
    u32 m_nlc_cloak_until{}; // forced cloak window (after a feint)
    // pounce rolls (pounce_chance on flat ground, pounce_perch_chance at a perch): once per pounce cycle, a refused
    // roll again after jump_delay
    struct SNlcPounceRoll
    {
        bool rolled{};
        bool go{};
        u32 next{};
    };
    SNlcPounceRoll m_nlc_roll_flat, m_nlc_roll_perch;
    u32 m_nlc_pounce_fail_log{};
    u32 m_nlc_perch_block_log{}; // diagnostics: why a ready perch pounce does not start
    u32 m_nlc_perch_repick_at{}; // perch spot out of pounce range: pick it again (not before this)
    u32 m_nlc_perched_since{}; // the enemy stands on a perch since (pounce_perch_hold_ms)
    u32 m_nlc_perched_last{}; // ... last seen on it (pounce_perch_latch_ms)
    // melee dodge
    bool m_nlc_dodge_active{};
    Fvector m_nlc_dodge_target{};
    u32 m_nlc_dodge_node{u32(-1)};
    u32 m_nlc_dodge_until{};
    u32 m_nlc_dodge_next{};
    u32 m_nlc_dodge_cd{};
    int m_nlc_dodge_left{};
    int m_nlc_dodge_side{1};
    u32 m_nlc_breath_next{};
    u32 m_nlc_dodge_start{};
    u32 m_nlc_dodge_ended{}; // the last step ended (melee_dodge_lunge_ms)
    int m_nlc_dodge_prev{}; // side of the last step (reversal back-off)
    u32 m_nlc_perch_unseen{}; // at the perch spot, the enemy unseen since (pounce_perch_blind_ms)
    bool m_nlc_dodge_counter{}; // counter-strike after this burst: no lunge pause
    bool m_nlc_dodge_closing{}; // the current step closes in (gap between swing and lunge range)
    bool m_nlc_dodge_boosted{}; // the start boost of the current step is over
    u32 m_nlc_dodge_wait{}; // the step waits for the swing animation to end since (0: moving)
    u32 m_nlc_dodge_dur{}; // the step's time once it moves
    Fvector m_nlc_dodge_from{}; // step start (log)
    float m_nlc_dodge_bearing0{}; // bearing from the player at the step start (log)
    Fvector m_nlc_enemy_last{}; // the player's position last frame (strafe reading)
    float m_nlc_enemy_lat_v{}; // the player's speed across the line to the monster, m/s (+ = toward rotate +)
    u32 m_nlc_enemy_last_t{};
public:
    bool nlc_dodge_recent() const { return m_nlc_on && !m_nlc_dodge_counter && Device.dwTimeGlobal < m_nlc_dodge_ended + m_nlc_b.melee_dodge_lunge_ms; }
private:
    bool m_nlc_pounce_hit{}; // the current pounce has hit (own hit test or CControlJump)
    bool m_nlc_pouncing{}; // a pounce of ours is in the air
    u32 m_nlc_perch_since{}; // holding the siege perch-strike spot since
    u32 m_nlc_perch_block_until{}; // no perch strike before this
    // strike reveal timeout (strike_reveal_max_ms)
    u32 m_nlc_strike_reveal_since{};
    u32 m_nlc_strike_reveal_block_until{};
    // back-hit grab (vampire_backhit_chance)
    bool m_nlc_backhit{};
    bool m_nlc_backhit_in_grab{}; // the grab started from it is running
    u32 m_nlc_backhit_until{};
    u16 m_nlc_backhit_target{u16(-1)};
    float m_nlc_backhit_rest{};
    float m_nlc_backhit_impulse{};
    Fvector m_nlc_backhit_dir{};
    ALife::EHitType m_nlc_backhit_type{ALife::eHitTypeWound};
    // flank charge
    s8 m_nlc_flank_side{};
    u32 m_nlc_flank_side_until{};
    bool m_nlc_flank_on{};

    bool nlc_pounce_ready() const;
    void nlc_pounce_cooldown(u32 ms); // next pounce cycle in ms (a new roll then)
    bool nlc_pounce_wanted(bool perch) const; // ready and this cycle's roll allows it
    bool nlc_enemy_perch_h(const CEntityAlive* enemy, float& h) const; // enemy feet above its ground point
    bool nlc_enemy_perched(const CEntityAlive* enemy, float& h); // on a perch for real: held, not a jump, off the ai-map
    bool nlc_tac_hidden(const Fvector& pt, const CEntityAlive* enemy) const; // out of sight, or cloaked out of view
    bool nlc_tac_lateral(const CEntityAlive* enemy, float min_d, float max_d, Fvector& pos, u32& node); // sideways off the line of fire
    bool nlc_tac_graph_far(float min_gain, Fvector& pos, u32& node); // a reachable ai-map point away from the enemy (tunnels)
    u32 nlc_tac_mates_near(float radius); // bloodsucker squad mates on the same enemy within radius
    void nlc_melee_dodge_update();
    void nlc_breath_update();
    void nlc_perch_give_up(const char* why);
    void nlc_backhit_update();
    bool nlc_strike_tell_done() const; // fully visible long enough to strike (always true without strike_reveal_margin)

    visibility_t nlc_reveal_state(bool pounce) const;
    void nlc_strike_reveal(const char* what, bool pounce);
    bool nlc_grab_possible(const CEntityAlive* enemy, bool roll);
    bool nlc_backhit_try(const CEntity* entity, float damage, float impulse, Fvector& dir, ALife::EHitType hit_type, bool draw_hit_marks);

public:
    bool nlc_backhit_ready(); // a back hit landed and the grab may start now (read by the execute state)
    void nlc_backhit_grab_started();
    void nlc_backhit_end(bool landed); // the grab ended: landed or broke early (the rest of the hit lands)
    bool nlc_backhit_actor_ok(CActor* actor);

private:

    void nlc_tac_finish(const char* reason);
    void nlc_tac_commit(const char* reason);
    void nlc_tac_enter(ENlcTacMode mode, const Fvector& target, u32 node);
    void nlc_tac_try_enter(const CEntityAlive* enemy, bool actor_enemy);
    void nlc_tac_continue(const CEntityAlive* enemy, bool actor_enemy);
    void nlc_tac_update_role(const CEntityAlive* enemy);
    bool nlc_tac_flanker_struck(const CEntityAlive* enemy, float* nearest = nullptr); // a flanker of this squad left its stalk to strike (and its distance to the enemy)
    bool nlc_tac_night();
    // hidden / unwatched point on 3 radii x 8 angles around `center`, nearest to the monster (at most 4 searches per frame, all bloodsuckers)
    int nlc_tac_pick(const Fvector& center, Fvector2 ring, float bias_angle, const Fvector* bias_dir, bool need_hidden, bool prefer_hidden, bool need_unwatched, Fvector& pos,
                     u32& node);
    bool nlc_tac_radial(const CEntityAlive* enemy, float min_d, float max_d, bool need_hidden, Fvector& pos, u32& node);
    bool nlc_tac_bait_point(const CEntityAlive* enemy, Fvector& pos, u32& node);
    void nlc_tac_move(const Fvector& target, u32 node, EAction act);
    void nlc_tac_hold(const CEntityAlive* enemy);

    //-------------------------------------------------------------------
    // NLC: mutant polish pass, 2026-11 (bloodsucker_polish.cpp). Keys in the monster section, defaults = before the pass.
    //-------------------------------------------------------------------
public:
    struct SNlcBs2Params
    {
        // melee dodge
        int dodge_budget{}; // melee_dodge_budget: charges (0 = the fixed step count and cooldown)
        u32 dodge_regen_ms{2000}; // one charge back per this long
        u32 dodge_budget_cd{700}; // between bursts with the budget on
        Fvector2 dodge_gap{}; // melee_dodge_gap: random gap between the steps of a burst (y = 0: melee_dodge_gap_ms)
        bool dodge_aim_side{}; // the step side comes from the crosshair: against its sweep, else away from it
        float dodge_sweep_rate{0.8f}; // rad/s of view turn that counts as a sweep
        float dodge_aim_offset{deg2rad(2.f)};
        bool dodge_on_fire{}; // a shot in its direction triggers a burst; a slow gun between shots is an opening
        float dodge_behind{}; // chance of a pass behind the enemy (two long steps, no gap, then a strike)
        float dodge_doubleback{}; // chance the next step of a burst switches sides
        bool dodge_npc{}; // dodge steps against an aiming stalker
        // back-off lunge
        float backoff_chance{}; // the enemy backs straight off: chance of an immediate lunge
        float backoff_speed{1.8f};
        u32 backoff_ms{350};
        u32 backoff_cd{5000};
        u32 backoff_window_ms{1500};
        float backoff_min_dist{2.f};
        // flank charge
        u32 flank_glance_ms{}; // watched for less than this: the arc goes on
        float flank_sweep_s{}; // the view reaches it within this long: freeze
        u32 flank_freeze_ms{1200};
        u32 flank_tracked_n{}; // this many looks that find it cloaked within the window: reverse the arc
        u32 flank_tracked_window{12000};
        u32 flank_tracked_hold{4000};
        // noise masking
        float mask_dist{}; // cloaked and unwatched within this of a quiet enemy: creeps (0 = off)
        float mask_quiet_speed{1.5f};
        u32 mask_quiet_ms{1000};
        float mask_speed_k{0.6f};
        float mask_step_k{0.4f};
        // group
        bool grp{};
        float grp_radius{18.f};
        u32 grp_hit_ms{10000};
        u32 grp_melee_ms{2500};
        Fvector2 grp_break_ms{3000.f, 5000.f};
        float grp_recover_add{0.15f};
        bool grp_shield{};
        float grp_w_isolated{1.5f}, grp_w_unaware{1.3f}, grp_w_reload{1.4f}, grp_w_wounded{1.3f};
        float grp_isolated_dist{8.f};
        // NPC targets
        bool npc_flank{};
        float npc_backhit_k{1.f};
        float npc_backhit_angle{deg2rad(110.f)};
        // pass 4
        float npc_flank_min_dist{}; // the arc around a stalker goes on down to this distance (0 = charge_flank_dist.x)
        float npc_flank_angle{}; // ... and ends at this bearing off its view (0 = charge_flank_angle)
        bool npc_strike_cloaked{}; // against a stalker: no strike tell, no close-range reveal; the lunge or the first swing reveals it
        // pass 2
        float npc_see_cloaked{}; // stalkers do not see it cloaked beyond this (0 = stock: the cloak does not hide it from them)
        float npc_see_xray{}; // ... in x-ray
        u32 grp_latch_ms{5000}; // a group stays a group this long after its count drops
        float scar_heal_k{1.f}; // a retreat heals back only this share of the health lost (1 = all: off)
        float dmg_cloak_actor{0.5f}, dmg_xray_actor{0.5f}, dmg_cloak_npc{0.5f}, dmg_xray_npc{0.5f}; // damage taken while cloaked / in x-ray (stock 0.5)
        // pass 3
        float scar_floor{0.45f}; // ceiling at or under this: no more retreats or group breaks
        u32 npc_grudge_ms{}; // a stalker that hit it stays in its memory this long (0 = off)
        // pass 5
        float dodge_charge_range{}; // charge steps start within this (0 = melee_dodge_range)
        float lunge_still_speed{}; // a target slower than this inside the lunge band gets the lunge, not a charge step (0 = off)
        float obl_angle{}; // watched approach: each leg aims this far around the player (0 = straight in)
        float obl_close_k{0.7f}; // ... at this share of the distance
        Fvector2 obl_leg_ms{1000.f, 1500.f}; // ... switching sides after this long, or on a hit
        u32 orbit_ms{}; // watched and cloaked inside orbit_dist: circles this long at most, waiting for an opening (0 = off)
        Fvector2 orbit_dist{12.f, 16.f};
        u32 orbit_cd{12000};
    };
    struct SNlcBs2State
    {
        float charges{};
        bool behind{}; // the current burst is a pass behind
        bool approach{}; // the current burst is a single closing step (no charge)
        const char* side_why{""};
        Fvector view_prev{};
        u32 view_t{};
        u16 view_enemy{u16(-1)};
        float sweep{}; // signed view turn rate, rad/s
        u32 fire_last{};
        float fire_interval{};
        float away_v{}; // the enemy speed away from it, m/s
        float enemy_speed{};
        u32 backoff_since{}, backoff_cd{}, backoff_until{};
        u32 watch_since{};
        u32 looks[4]{};
        u32 looks_i{};
        u32 freeze_until{}, freeze_block{}, side_forced_until{};
        u32 quiet_since{};
        bool creeping{};
        u32 creep_until{};
        u16 grp_ids[6]{};
        u8 grp_n{};
        Fvector grp_others{};
        bool grp_have_others{};
        u32 grp_next{}, grp_t{};
        u32 melee_ms{};
        bool breaking{};
        u32 break_until{}, break_cd{};
        u32 shield_log{};
        u32 grp_latch{};
        float cap{1.f}; // health ceiling left by earlier retreats (scar_heal_k)
        u32 scar_next{}; // one scar per retreat: not again before this
        u32 grudge_seen{}, grudge_until{};
        u16 grudge_id{u16(-1)};
        bool dodge_checked{}; // the stall check of the current step is done
        u32 anom_susp{}; // a pounce lifted the anomaly restrictions at this time (0 = no)
        u32 run_polled{}; // the attack run state last asked for the override point (it is the only reader of a charge step)
        u32 still_log{};
        u32 obl_last{}, obl_switch{}, obl_shot_block{}, obl_hit_seen{};
        int obl_side{1};
        u32 orbit_until{}, orbit_cd{};
    };
    SNlcBs2Params m_nlc_p2;
    SNlcBs2State m_nlc_s2;

    void nlc_p2_load(LPCSTR section);
    void nlc_p2_frame();
    bool nlc_grp_active() const;
    float nlc_npc_see_dist() const; // > 0: a stalker farther than this does not see it now
    virtual float nlc_watch_limit(const CEntityAlive* enemy) const;
    bool nlc_npc_strike_cloaked(const CEntityAlive* enemy) const;
    float nlc_cloak_damage_k(const CObject* who) const;

private:
    int nlc_dodge_burst_size(int steps) const;
    int nlc_dodge_aim_side(const CEntityAlive* enemy, const Fvector& r, const char*& why) const;
    bool nlc_dodge_fire_trigger(u8 threat) const;
    bool nlc_dodge_cycle_opening() const;
    bool nlc_dodge_target_npc(const CEntityAlive* enemy) const;
    bool nlc_enemy_stalker(const CEntityAlive* enemy) const;
    void nlc_backoff_update(const CEntityAlive* enemy, float dist, bool in_melee, bool busy);
    int nlc_flank_watch(const CEntityAlive* enemy, float dist);
    bool nlc_watched_approach(const CEntityAlive* enemy, const Fvector& r, float dist, Fvector& position, u32& vertex);
    bool nlc_mask_creep(const CEntityAlive* enemy, float dist);
    float nlc_mask_step_k() const;
    void nlc_grp_update(const CEntityAlive* enemy);
    bool nlc_grp_shield_dir(const CEntityAlive* enemy, Fvector& dir) const;
    bool nlc_grp_break_due() const;
    void nlc_grp_break_begin();
    bool nlc_grp_break_over();
    void nlc_grp_break_end();
    float nlc_npc_backhit_k(const CEntity* entity) const;

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

add_to_type_list(CAI_Bloodsucker)
#undef script_type_list
#define script_type_list save_type_list(CAI_Bloodsucker)