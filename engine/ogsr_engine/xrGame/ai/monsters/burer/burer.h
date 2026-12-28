#pragma once
#include "../BaseMonster/base_monster.h"
#include "../telekinesis.h"
#include "../anim_triple.h"
#include "Actor.h"
#include "../scanning_ability.h"
#include "script_export_space.h"
#include "../../../Level_Bullet_Manager.h" // SNlcStreak
#include "burer_fx.h" // SNearMiss

class CCharacterPhysicsSupport;
class CBurerFastGravi;
class CGrenade;
class CWeaponMagazined;
class CTelekineticObject;
class CExplosiveRocket;
class CParticlesObject;
class CPhysicsElement;
struct SHit;

class CBurer : public CBaseMonster, public CTelekinesis
{
    typedef CBaseMonster inherited;

private:
    xr_vector<CObject*> m_nearest;

public:
    bool nlc_ability(LPCSTR name, float k, float* cur) override; // NLC: per-object ability factors
    void nlc_on_stiffen() override; // NLC: Snezhnaya freezes it to death: a blast that is being cast does not come

    static bool can_scan;

    u32 last_hit_frame;
    u32 time_last_scan;

    typedef CTelekinesis TTelekinesis;

    struct GraviObject
    {
        bool active;
        Fvector cur_pos;
        Fvector target_pos;
        Fvector from_pos;

        u32 time_last_update{};

        const CEntityAlive* enemy;

        GraviObject()
        {
            active = false;
            enemy = 0;
        }

        void activate(const CEntityAlive* e, const Fvector& cp, const Fvector& tp)
        {
            active = true;
            from_pos = cp;
            cur_pos = cp;
            target_pos = tp;
            time_last_update = Device.dwTimeGlobal;
            enemy = e;
        }

        void deactivate() { active = false; }

    } m_gravi_object;

    LPCSTR particle_gravi_wave;
    LPCSTR particle_gravi_prepare;
    LPCSTR particle_tele_object;

    //////////////////////////////////////////////////////////////////////////
    // Sounds
    ref_sound sound_gravi_wave;
    ref_sound sound_scan;

    ref_sound sound_tele_hold;
    ref_sound sound_tele_throw;

    enum EBurerSounds
    {
        eAdditionalSounds = MonsterSound::eMonsterSoundCustom,

        eMonsterSoundGraviAttack = eAdditionalSounds | 0,
        eMonsterSoundTeleAttack = eAdditionalSounds | 1,
    };
    //////////////////////////////////////////////////////////////////////////

    struct gravi_params
    {
        float speed;
        u32 cooldown;
        float min_dist;
        float max_dist;
        float step;
        TTime time_to_hold;
        float radius;
        float impulse_to_objects;
        float impulse_to_enemy;
        float hit_power;

    } m_gravi;

    u32 m_tele_max_handled_objects;
    u32 m_tele_time_to_hold;
    u32 m_tele_max_time;
    float m_tele_object_min_mass;
    float m_tele_object_max_mass;
    float m_tele_find_radius;
    float m_tele_min_distance;
    float m_tele_max_distance;
    float m_tele_raise_speed;
    float m_tele_fly_velocity;
    float m_tele_object_height;

    float m_weight_to_stamina_hit;
    float m_weapon_drop_stamina_k;
    float m_runaway_distance;
    float m_normal_distance;
    TTime m_max_runaway_time;

    float m_weapon_drop_velocity;

    TTime m_shield_cooldown;
    TTime m_shield_time;
    bool m_shield_active;
    LPCSTR m_shield_keep_particle;
    TTime m_shield_keep_particle_period;
    LPCSTR particle_fire_shield;

    CBurerFastGravi* m_fast_gravi;

    // ---------------------------------------------------------------------
    // NLC burer pass 1 (docs/BURER_REDESIGN.md 5.2)
    // nlc_burer_debug: "~ [burer]" decision log for test rounds
    bool m_nlc_debug{};
    void nlc_log(LPCSTR format, ...);

    // tele throws: mass-scaled impact damage, lead, clear path
    float m_nlc_tele_dmg_min{};
    float m_nlc_tele_dmg_max{};
    float m_nlc_tele_dmg_mass_min{10.f};
    float m_nlc_tele_dmg_mass_max{150.f};
    float m_nlc_tele_lead{};

    float nlc_tele_damage(CPhysicsShellHolder* obj) const;
    // aim point moved by the target's movement over the flight time (actor only), max 4 m
    Fvector nlc_lead_point(const CEntityAlive* target, const Fvector& aim, float flight_time, float lead_k) const;
    // true when nothing but 'target' blocks the segment (ignore = the moving object itself)
    bool nlc_clear_path(const Fvector& from, const Fvector& to, CObject* ignore, const CObject* target) const;

    // repulse (close-range blast)
    struct NlcRepulse
    {
        bool enabled{};
        float trigger_dist{4.f};
        float radius{6.f};
        u32 cooldown{9000};
        float hit{0.12f};
        float push_speed{9.f}; // horizontal speed set on the target at the burer (falloff to the edge)
        float push_up{4.5f}; // upward speed: off the ground, so friction and the character controller do not eat it
        u32 push_ms{250}; // the actor's horizontal push is held this long against the controller
        float impulse_objects{8.f};
        float hit_time{0.35f};
        float cam_inert{0.6f};
        float falloff_min{0.7f}; // push / damage share at the edge of the radius
        shared_str particle;
        ref_sound sound;
    } m_nlc_repulse;
    u32 m_nlc_repulse_next{};
    u32 m_nlc_push_until{};
    Fvector m_nlc_push_vel{};
    Fvector m_nlc_push_origin{};
    u32 m_nlc_push_log_at{};
    LPCSTR m_nlc_push_kind{""};
    void nlc_push_update();
    // velocity push (horizontal along dir + up); the actor's horizontal part is held for hold_ms against the controller
    void nlc_push(CEntityAlive* entity, const Fvector& dir, float speed, float up, u32 hold_ms, LPCSTR kind);
    float m_nlc_gravi_push_speed{}, m_nlc_gravi_push_up{};
    u32 m_nlc_gravi_push_ms{300};

    // tele: pause between tele states so the burer moves and casts instead of channelling for half a minute
    u32 m_nlc_tele_cooldown{5000};
    u32 m_nlc_tele_next{};

    bool nlc_repulse_ready();
    void nlc_repulse_blast();
    u32 m_nlc_repulse_due{}; // the moment of a blast that is being cast, 0 = none
    void nlc_repulse_check(u32 late_ms);

    // disarm grace shared with the script stare (bind_monster.burer_on_disarm)
    u32 m_nlc_disarm_grace{20000};

    // gravi: weapons and other inventory items get their own impulse (x mass), and no gravi right after a disarm
    float m_nlc_gravi_item_impulse{6.f};
    u32 m_nlc_gravi_after_disarm_ms{2500};
    u32 m_nlc_disarm_query_next{};
    bool m_nlc_disarm_recent{};
    bool nlc_gravi_blocked_by_disarm();

    // top-level state last written to the nlc_burer_debug log (CStateManagerBurer)
    u32 m_nlc_logged_top_state{u32(-1)};

    // ---------------------------------------------------------------------
    // NLC burer pass 2-4 (docs/BURER_REDESIGN.md 3.1, 3.2, 4): puppet gun, defenses, brain (burer_nlc.cpp)

    // --- defenses: threat meter (the actor's crosshair on the burer), shield on threat, camera wrench, shield strain
    float m_nlc_threat{};
    float m_nlc_threat_gain{2.5f}; // per second while aimed at (x phase factor)
    float m_nlc_threat_loss{1.5f};
    float m_nlc_threat_radius{0.7f}; // crosshair-ray distance from the burer's centre that counts as aimed at
    bool m_nlc_threat_shield{};
    u32 m_nlc_threat_shield_ms{2500};
    u32 m_nlc_shield_next{}; // shared by the shield state and the threat shield
    u32 m_nlc_overlay_shield_until{};
    u32 m_nlc_overlay_particle_next{};
    float m_nlc_shield_strain{}; // health the blocked hits would have cost
    float m_nlc_shield_strain_hp{}; // capacity, share of max health (0 = never breaks)
    float m_nlc_shield_leak_start{0.5f}; // strain share from which hits leak through
    float m_nlc_shield_leak_max{1.f};
    u32 m_nlc_shield_crackle_next{};
    u32 m_nlc_shield_break_cooldown{8000};
    float m_nlc_break_stamina{0.35f}; // psi pulse on a break
    float m_nlc_break_shake{20.f}; // degrees of the pulse's camera shake (non-wrench burers)
    float m_nlc_deflect_chance{}; // passive: bullets turned away while not busy
    bool m_nlc_busy{}; // casting / channelling (set by the attack state)
    u32 m_nlc_deflect_count{};
    u32 m_nlc_deflect_log_next{};
    bool m_nlc_wrench{};
    u32 m_nlc_wrench_cooldown{15000};
    u32 m_nlc_wrench_next{};
    // tug (mutant polish pass): threat full with the shield recharging: a small aim jerk and a stamina hit, the gun
    // drops when stamina is low (the stamina attack weight rule)
    float m_nlc_threat_shot{}; // nlc_threat_shot: a shot of the actor that hits it (or its shield) adds this to the threat meter
    u32 m_nlc_threat_shot_frame{};
    u32 m_nlc_puppet_seen_ms{}; // nlc_puppet_seen_ms: the puppet gun also fires while the target was seen within this long
    u32 m_nlc_puppet_gate_log{};
    bool m_nlc_tug{};
    u32 m_nlc_tug_cooldown{4000};
    u32 m_nlc_tug_next{};
    float m_nlc_tug_stamina{0.2f};
    float m_nlc_tug_yaw_min{10.f}, m_nlc_tug_yaw_max{22.f};
    bool m_nlc_tug_drop{true};
    float m_nlc_gaze_drain_start{0.5f}; // the gaze drains stamina above this meter level
    bool nlc_drop_actor_weapon(float stamina_hit, float power_before, LPCSTR why); // the weight rule + the shared disarm grace
    float m_nlc_wrench_min{90.f}, m_nlc_wrench_max{180.f}; // degrees
    float m_nlc_wrench_pitch{15.f}; // degrees, random sign
    u32 m_nlc_wrench_ms_min{250}, m_nlc_wrench_ms_max{450};
    struct NlcWrench
    {
        bool active{};
        u32 start{}, dur{};
        float yaw_total{}, pitch_total{}, yaw_applied{}, pitch_applied{};
        float shake{}, shake_yaw_prev{}, shake_pitch_prev{};
    } m_nlc_wr;

    void nlc_defense_update();
    void nlc_overlay_shield_stop(LPCSTR why);
    bool nlc_shielded() const { return m_shield_active; }
    bool nlc_shield_allowed() const { return Device.dwTimeGlobal >= m_nlc_shield_next; }
    float nlc_on_shield_blocked(const SHit* hit); // returns the share that leaks through
    void nlc_shield_break_reaction();
    bool nlc_try_deflect(const SHit* hit);
    void nlc_start_wrench(float yaw_deg, float pitch_deg, u32 ms, float shake_deg, LPCSTR why);
    void nlc_wrench_update();

    // --- barricade: a held object parked between the burer and its enemy while it channels tele
    float m_nlc_barricade_dist{1.6f};
    float m_nlc_barricade_height{1.1f};
    float m_nlc_barricade_min_size{0.8f}; // largest bounding-box side, m
    float m_nlc_barricade_min_volume{0.12f}; // m^3
    float m_nlc_barricade_mass_min{20.f}, m_nlc_barricade_mass_max{400.f};
    xr_vector<shared_str> m_nlc_barricade_allow, m_nlc_barricade_deny, m_nlc_corpse_species;
    bool m_nlc_barricade{};
    u32 m_nlc_barricade_mode{1}; // 0 off, 1 when threatened / hurt / wounded, 2 whenever fighting
    u32 m_nlc_barricade_max_ms{12000};
    u32 m_nlc_barricade_cooldown{4000};
    CPhysicsShellHolder* m_nlc_bar_obj{};
    CTelekinesis m_nlc_bar_tele;
    u32 m_nlc_bar_next{};
    u32 m_nlc_bar_until{};
    u32 m_nlc_bar_far_since{}; // the object has been far from its post since then
    float m_nlc_barricade_speed{9.f}; // faster than the burer runs: it keeps up when it moves
    float m_nlc_barricade_gain{5.f}; // spring gain: how fast it swings round to stay between the burer and the enemy
    float m_nlc_barricade_accel{20.f};
    float m_nlc_tele_weapon_speed_k{1.6f}; // thrown guns fly this much faster (flatter) than props
    u32 m_nlc_puppet_blind_ms{8000}; // no shot and no line of fire this long: the gun is put down
    u32 m_nlc_grudge_log_next{};
    float nlc_throw_speed(CPhysicsShellHolder* obj) const; // tele throw speed (guns faster)
    float m_nlc_barricade_leash{8.f}; // m from its post; dropped after 2 s beyond it
    bool nlc_barricade_ok(CPhysicsShellHolder* obj) const;
    CPhysicsShellHolder* nlc_find_corpse_barricade();
    void nlc_barricade_update(); // a free action: held through every state, no animation
    void nlc_barricade_drop(LPCSTR why);
    bool nlc_own_held(CPhysicsShellHolder* obj); // held by any of this burer's telekinesis (its own waves skip it)
    static xr_vector<CBurer*> s_nlc_burers; // live burers: searches skip objects any of them holds
    static bool nlc_held_by_any(CPhysicsShellHolder* obj);
    u32 m_nlc_pick_retry{}; // a failed tactical pick is not repeated before then
    u32 m_nlc_rocket_scan_next{};
    u32 m_nlc_bar_ext_next{};
    float m_nlc_bar_ext[6]{}; // lo/hi x, y, z of the held object's shell (refreshed every 100 ms)
    bool m_nlc_tele_vs_npc{};

    // --- puppet gun: a loaded gun lying around is raised, aimed and fired at the enemy
    struct NlcPuppet
    {
        CWeaponMagazined* gun{};
        u32 phase{}; // 0 none, 1 seize, 2 aim, 3 fire
        u32 phase_start{};
        u32 seized{};
        u32 ubgl_at{};
        bool ubgl_done{};
        bool burst_start{};
        float seed{};
        u32 ubgl_log_next{};
        float lift_kick{}; // m, vertical bounce from shots
        u32 unjam_until{}; // a jam: no shots, rattling, until then
        bool unjam_sound_done{};
        u32 hover_since{}; // the current hover point was taken then (kept for a while)
        u32 los_lost_since{};
        u32 next_shot{};
        u32 burst_left{};
        u32 next_hover{};
        u32 end_by{};
        u32 shots{};
        Fvector hover{};
        float kick_pitch{}, kick_yaw{};
        float hp_at_start{};
        bool keep_away{};
        bool los{};
        u32 stun_until{}; // pass 9: disturbed, no shots until then
        u32 last_shot{};
        u32 gun_hits{}, gun_hit_at{}; // pass 8: hits on the gun, hits its shield stopped
        u32 shield_hits{}, shield_hit_frame{};
        LPCSTR broken_by{}; // let go on the next update
    } m_nlc_puppet;
    CTelekinesis m_nlc_gun_tele;
    bool m_nlc_puppet_enabled{};
    float m_nlc_puppet_radius{20.f}; // search around the burer (and around the enemy: half of it)
    float m_nlc_puppet_max_dist{30.f}; // gun - burer
    u32 m_nlc_puppet_seize_delay{1500}; // a gun must lie this long before it is taken (time to grab it back)
    u32 m_nlc_puppet_settle_ms{900};
    u32 m_nlc_puppet_cooldown{4000};
    u32 m_nlc_puppet_max_ms{25000};
    float m_nlc_puppet_hit_k{1.f};
    float m_nlc_puppet_disp_k{2.f};
    float m_nlc_puppet_blind_disp_k{1.6f}; // the burer itself does not see the target
    float m_nlc_puppet_fire_cone{4.f}; // degrees between the barrel and the aim
    float m_nlc_puppet_recoil{0.06f}; // radians of barrel kick per shot
    float m_nlc_puppet_break_damage{0.05f}; // health lost since the seize that breaks the hold
    float m_nlc_puppet_keep_away_chance{0.5f};
    float m_nlc_puppet_keep_dist{5.f};
    float m_nlc_puppet_drift_speed{3.f};
    float m_nlc_puppet_hover_height{2.f};
    u32 m_nlc_puppet_lock_ms{1500};
    u32 m_nlc_puppet_burst_min{2}, m_nlc_puppet_burst_max{5};
    bool m_nlc_puppet_head_aim{};
    float m_nlc_puppet_bob{0.06f}, m_nlc_puppet_tremor{0.015f}, m_nlc_puppet_jitter{1.f};
    bool m_nlc_puppet_ubgl{};
    u32 m_nlc_puppet_ubgl_min{6000}, m_nlc_puppet_ubgl_max{8000};
    float m_nlc_puppet_ubgl_min_dist{10.f};
    float m_nlc_puppet_jam_cap{0.03f};
    u32 m_nlc_puppet_unjam_ms{3000};
    u32 m_nlc_puppet_hover_commit{2500};
    u32 m_nlc_puppet_los_grace{600};
    u32 m_nlc_puppet_next{};
    u16 m_nlc_puppet_candidate{u16(-1)};
    u32 m_nlc_puppet_candidate_since{};

    void nlc_puppet_update();
    bool nlc_puppet_active() const { return m_nlc_puppet.gun != nullptr; }
    bool nlc_puppet_reserved(CPhysicsShellHolder* obj) const; // loaded guns are left to the puppet, not thrown
    void nlc_puppet_release(LPCSTR why, bool throw_at_enemy);
    bool nlc_puppet_hover_ok(const Fvector& p) const;
    void nlc_puppet_pick_hover(const CEntityAlive* enemy, const Fvector& aim, bool crowded);

    // --- brain: phases, cover / advance moves (eStateBurerAttack_Tactical)
    bool m_nlc_brain{};
    float m_nlc_phase_wounded{0.6f}, m_nlc_phase_desperate{0.3f};
    u32 m_nlc_logged_phase{u32(-1)};
    float m_nlc_engage_max{25.f}; // beyond this it advances
    float m_nlc_cover_min{8.f}, m_nlc_cover_max{22.f};
    u32 m_nlc_cover_hold_min{2000}, m_nlc_cover_hold_max{4000};
    u32 m_nlc_move_next{};
    u32 m_nlc_hold_until{};
    Fvector m_nlc_move_target{};
    u32 m_nlc_move_node{u32(-1)};
    bool m_nlc_move_run{};
    LPCSTR m_nlc_move_kind{""};
    u32 m_nlc_move_until{};
    bool m_nlc_move_active{};
    float m_nlc_move_start_dist{};
    Fvector m_nlc_move_start_enemy{}; // where the enemy was then
    u32 m_nlc_last_cover_move{};
    u32 m_nlc_cover_retry{6000};
    u32 m_nlc_advance_straight_until{};
    bool m_nlc_force_cover{}; // a broken shield sends it to cover at once
    void nlc_on_move_end();

    u32 nlc_phase(); // 0 healthy, 1 wounded, 2 desperate (logged on change)
    float nlc_phase_k(float healthy, float wounded, float desperate) { const u32 p = nlc_phase(); return p == 0 ? healthy : (p == 1 ? wounded : desperate); }
    bool nlc_brain_pick_move(bool want_cover, bool hurt, bool ready); // sets m_nlc_move_* for the tactical state
    bool nlc_set_move(const Fvector& pos, u32 node, bool run, LPCSTR kind);
    bool nlc_gravi_path_clear(); // the wave would not hit cover first
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 5 (docs/BURER_REDESIGN.md 5.13, burer_nlc5.cpp): barricade fit, gravi push timing, NPC disarm,
    // grenade snatch, shield bullet catch, pull, elevation (overwatch), gaze
    enum ENlcCast
    {
        eNlcCastStare = 0, // the gaze's stare window
        eNlcCastNpcDisarm,
        eNlcCastPull,
        eNlcCastStrike, // pass 6: the exposure strike
    };
    bool nlc_cast_ready(u32 kind);
    void nlc_cast_begin(u32 kind);
    void nlc_cast_execute(u32 kind);
    bool nlc_cast_done(u32 kind);
    void nlc_cast_end(u32 kind, bool critical);
    u32 m_nlc_cast_start{}, m_nlc_cast_hit{}, m_nlc_cast_end{};
    bool m_nlc_cast_hit_done{};
    void nlc_load_pass5(LPCSTR section);
    void nlc_reinit_pass5();
    void nlc_pass5_update(); // every UpdateCL while alive

    // barricade fit: box centre at chest height, broad side to the enemy, effort tremor, optional one-bone grip
    float m_nlc_barricade_tremor{0.03f}; // m, x effort
    float m_nlc_barricade_turn{2.f}; // rad/s cap of the broad-side turn
    u8 m_nlc_barricade_grip{}; // 0 whole, 1 head, 2 torso (corpses)
    xr_vector<shared_str> m_nlc_grip_head_bones, m_nlc_grip_torso_bones;
    float m_nlc_bar_hp{}; // health when it was raised
    float m_nlc_bar_hang{}; // grip: how far the body hangs below the held element
    bool m_nlc_bar_corpse{};
    u32 m_nlc_bar_log_next{};
    CPhysicsElement* nlc_grip_element(CPhysicsShellHolder* obj, const xr_vector<shared_str>& bones);

    // gravi push applied the frame after the hit, horizontally away from the burer; velocity logs
    u16 m_nlc_gravi_push_id{u16(-1)};
    u32 m_nlc_gravi_push_frame{};
    Fvector m_nlc_gravi_push_dir{};
    u32 m_nlc_push_frame{};
    bool m_nlc_push_first_logged{true};

    // NPC disarm: a stalker that keeps a main weapon on the burer loses it (stamina-attack clip)
    bool m_nlc_npc_disarm{};
    float m_nlc_npc_disarm_range{20.f};
    u32 m_nlc_npc_disarm_aim_ms{1500};
    u32 m_nlc_npc_disarm_grace{30000}; // per stalker
    u32 m_nlc_npc_disarm_cooldown{8000};
    u32 m_nlc_npc_disarm_next{};
    u16 m_nlc_npc_aim_id{u16(-1)};
    u32 m_nlc_npc_aim_since{};
    u32 m_nlc_npc_track_next{};
    u16 m_nlc_npc_target{u16(-1)};
    xr_map<u16, u32> m_nlc_npc_disarmed; // stalker id -> no disarm again until
    float m_nlc_npc_disarm_mag_k{0.33f}; // only a gun with at least this share of its magazine (not mid-reload)
    u32 m_nlc_npc_drop_lock_ms{6000}; // nobody takes the torn-out gun for this long (the burer seizes it)
    u32 m_nlc_npc_seize_delay{500}; // puppet seize delay for that gun (the player's grab-back delay is longer)
    u16 m_nlc_npc_drop_gun{u16(-1)};
    bool m_nlc_npc_aiming{}; // the stalker it fights has a gun on it (threat meter, nlc_threat_npc_k)
    bool m_nlc_npc_disarm_need_sidearm{true}; // only a stalker left with another usable gun is disarmed
    shared_str m_nlc_npc_spare; // a stalker disarmed without another usable gun gets this pistol (empty: none)
    shared_str m_nlc_npc_spare_ammo;
    u16 m_nlc_npc_spare_rounds{16};
    float m_nlc_npc_spare_cond_min{0.4f}, m_nlc_npc_spare_cond_max{0.7f};
    bool nlc_npc_has_fallback(const CEntityAlive* stalker, const CWeapon* except) const; // another gun it can fire
    void nlc_npc_give_spare(CEntityAlive* stalker);
    u16 m_nlc_npc_skip_logged{u16(-1)};

    // grudge: an enemy that hurt it recently is not forgotten, and it keeps looking for a line of sight
    u32 m_nlc_grudge_ms{60000};
    u32 m_nlc_grudge_next{};
    u16 m_nlc_grudge_id{u16(-1)};
    u32 m_nlc_grudge_unseen_since{};
    void nlc_grudge_update();
    bool nlc_grudge_hunt() const; // grudge held and the enemy unseen a while: peek even with nothing ready
    float m_nlc_threat_npc_k{0.6f};
    bool nlc_npc_aiming_at_me(const CEntityAlive* enemy, bool primary_only) const;
    bool nlc_tele_skip(CPhysicsShellHolder* obj); // tele never throws a gun at a stalker (it would pick it up)
    bool nlc_npc_disarm_candidate(const CEntityAlive* enemy) const;
    void nlc_npc_track();
    void nlc_npc_disarm_fire();

    // grenade snatch (strong / hos / yan): the grenade is yanked out of the actor's hand, armed, held, thrown back
    bool m_nlc_snatch{};
    bool m_nlc_snatch_idle{}; // also a merely selected grenade (nlc_snatch_selected)
    float m_nlc_snatch_range{14.f};
    float m_nlc_snatch_chance{0.5f}; // per check (twice a second)
    u32 m_nlc_snatch_cooldown{20000};
    float m_nlc_snatch_speed{4.f};
    u32 m_nlc_snatch_next{};
    u32 m_nlc_snatch_check_next{};
    u16 m_nlc_snatch_id{u16(-1)};
    u32 m_nlc_snatch_until{};
    void nlc_snatch_update();

    // shield bullet catch: blocked bullets hang in the air, go back when the shield drops, fall when it breaks
    struct NlcCaught
    {
        shared_str ammo;
        u8 ammo_type{};
        Fvector offset{}; // from the burer's position
        float power{}, impulse{}, speed{};
        u16 shooter{u16(-1)};
        CParticlesObject* ps{};
        u32 glow_next{};
        Fvector dir{}; // pass 7: the way it was flying (held streak)
    };
    xr_vector<NlcCaught> m_nlc_caught;
    u32 m_nlc_catch_max{}; // 0 = off
    float m_nlc_catch_return_k{0.7f};
    float m_nlc_catch_disp{1.5f}; // degrees
    u32 m_nlc_catch_delay_ms{200};
    u32 m_nlc_catch_interval_min{40}, m_nlc_catch_interval_max{80};
    bool m_nlc_catch_drop_on_break{true};
    shared_str m_nlc_catch_particle; // looping, one per bullet (optional)
    shared_str m_nlc_catch_glow; // replayed every m_nlc_catch_glow_ms at each bullet
    u32 m_nlc_catch_glow_ms{1200};
    u32 m_nlc_catch_glow_fast_ms{350}; // in the shield's last second
    shared_str m_nlc_catch_flare; // the tell: a flash at every caught bullet when the return starts
    u32 m_nlc_shield_ends{}; // when the running shield (state or threat) is due to drop
    u32 m_nlc_catch_frame{};
    u16 m_nlc_catch_weapon{u16(-1)};
    bool m_nlc_catch_broken{};
    bool m_nlc_catch_returning{};
    u32 m_nlc_catch_next_shot{};
    u32 m_nlc_catch_returned{};
    void nlc_catch_bullet(const SHit* hit);
    void nlc_catch_update();
    void nlc_catch_drop(LPCSTR why);

    // pull: an enemy up on a roof / ledge is yanked toward the burer, over the edge
    bool m_nlc_pull{};
    float m_nlc_pull_range{20.f};
    float m_nlc_pull_speed{10.f}, m_nlc_pull_up{3.5f};
    u32 m_nlc_pull_ms{300};
    u32 m_nlc_pull_cooldown{12000};
    u32 m_nlc_pull_delay_ms{500};
    float m_nlc_pull_tug{8.f}; // degrees of the camera tug
    u32 m_nlc_pull_next{};
    u32 m_nlc_pull_check_next{};
    bool m_nlc_pull_ok{};
    Fvector m_nlc_pull_dir{};
    float m_nlc_pull_landing_dist{};
    bool nlc_pull_landing(const CEntityAlive* enemy, Fvector& dir, float& landing) const;
    void nlc_pull_fire();

    // elevation: the enemy up on a roof is pinned in memory and watched from a point with a line of sight
    bool m_nlc_elev_enabled{};
    bool m_nlc_elev{};
    float m_nlc_elev_min_height{1.8f};
    float m_nlc_elev_height{};
    u32 m_nlc_elev_change_since{};
    u32 m_nlc_elev_unseen_since{};
    u32 m_nlc_elev_next{};
    u32 m_nlc_elev_patience{90000}; // the pin lasts this long after the last contact
    bool m_nlc_elev_pinned{};
    float m_nlc_overwatch_min{10.f}, m_nlc_overwatch_max{20.f};
    u32 m_nlc_overwatch_hold_min{4000}, m_nlc_overwatch_hold_max{8000};
    u32 m_nlc_overwatch_settle_until{}; // just arrived: it turns to the enemy before the point counts as lost
    void nlc_elev_update();
    bool nlc_overwatch_pick();

    // gaze: mutual sight fills a meter; the stare window fills it fast; full = the stamina attack
    bool m_nlc_gaze{};
    float m_nlc_gaze_level{};
    float m_nlc_gaze_range{25.f};
    float m_nlc_gaze_min_dist{4.f};
    float m_nlc_gaze_cone{12.f}, m_nlc_gaze_cone_full{3.f}; // degrees off its head
    float m_nlc_gaze_gain{0.6f}; // per second at full contact in the window
    float m_nlc_gaze_passive_k{0.25f}; // outside the window
    float m_nlc_gaze_passive_cap{0.5f};
    float m_nlc_gaze_loss{0.5f};
    float m_nlc_gaze_drain{0.15f}; // stamina per second at a full meter (from half)
    float m_nlc_gaze_seize_stamina{0.5f};
    u32 m_nlc_gaze_window_min{2000}, m_nlc_gaze_window_max{3000};
    u32 m_nlc_gaze_cooldown{8000};
    u32 m_nlc_gaze_look_ms{500};
    u32 m_nlc_gaze_next{};
    u32 m_nlc_gaze_look_since{};
    u32 m_nlc_gaze_unseen_since{};
    u32 m_nlc_stare_until{};
    bool m_nlc_gaze_seize{}; // the next StaminaHit is the gaze's seize
    u32 m_nlc_gaze_force_until{};
    u32 m_nlc_gaze_script_next{};
    float m_nlc_gaze_sent{};
    float m_nlc_gaze_logged_band{};
    u32 m_nlc_glass_check_next{};
    bool m_nlc_glass{};
    ref_sound m_nlc_gaze_warn_sound;
    void nlc_gaze_update();
    void nlc_gaze_send(float level, bool window);
    void nlc_gaze_seize();
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 6 (docs/BURER_REDESIGN.md 8, burer_nlc6.cpp): exposure probe, squeeze, exposure strike, blast
    // commitment and cover / peek loop, floor pull
    void nlc_load_pass6(LPCSTR section);
    void nlc_reinit_pass6();
    void nlc_pass6_update(); // every UpdateCL while alive

    // exposure probe: rays from its head to the actor's bones (static by material transparency, dynamic obstacles solid)
    struct NlcExposeBone
    {
        shared_str name;
        float weight{};
        bool vital{}; // head, neck, chest: counts for the squeeze, the strike and the floor pull
        u8 strike_rank{}; // lower = preferred strike point (head first)
        u16 id{BI_NONE};
    };
    xr_vector<NlcExposeBone> m_nlc_expose_bones; // in blast-aim order (centre mass first, the stalker visible-bone rule)
    const void* m_nlc_expose_visual{}; // the actor visual the bone ids belong to
    bool m_nlc_expose_on{};
    u32 m_nlc_expose_ms{150};
    float m_nlc_expose_range{35.f};
    float m_nlc_expose_min{0.05f};
    u32 m_nlc_expose_hold_ms{400};
    float m_nlc_expose_vis_min{0.3f}; // transparency product that still counts as seen
    u32 m_nlc_expose_next{};
    float m_nlc_expose{}; // 0..1 weighted share of the body in view
    bool m_nlc_expose_vital{};
    u32 m_nlc_expose_seen{}; // last probe with exposure >= min
    u32 m_nlc_expose_since{}; // continuous exposure >= min since
    u32 m_nlc_expose_vital_since{}; // continuous vital exposure since
    Fvector m_nlc_expose_aim{}; // first visible bone in blast order
    Fvector m_nlc_expose_strike{}; // best strike point (head first)
    u16 m_nlc_expose_strike_bone{BI_NONE};
    shared_str m_nlc_expose_aim_name, m_nlc_expose_strike_name;
    u32 m_nlc_expose_mask{}; // visible bones (bit = index in m_nlc_expose_bones)
    float m_nlc_expose_logged{-1.f};
    u32 m_nlc_expose_log_next{};
    float nlc_ray_vis(const Fvector& from, const Fvector& to, const CObject* target, LPCSTR* blocker) const; // 0..1
    const CEntityAlive* m_nlc_pass6_enemy{}; // pass 6 request state belongs to this enemy
    float nlc_opaque_wall(const Fvector& from, const Fvector& dir, float len) const; // range of the first opaque static face, -1 none
    bool nlc_expose_bone_pos(CActor* actor, NlcExposeBone& bone, Fvector& pos);
    void nlc_expose_update();
    bool nlc_expose_fresh() const; // exposure >= min within the hold time
    bool nlc_sees_enemy(); // see_enemy_now, or the actor exposed (probe) within the hold time
    bool nlc_anti_aim_sees_actor() override;

    // squeeze: stamina drain while a vital part stays exposed
    float m_nlc_squeeze_drain{}; // stamina per second (0 = off)
    u32 m_nlc_squeeze_delay_ms{600};
    float m_nlc_squeeze_range{25.f};
    u32 m_nlc_squeeze_log_next{};
    void nlc_squeeze_update();

    // exposure strike: a short telekinetic blow at the exposed part (eNlcCastStrike)
    bool m_nlc_strike{};
    float m_nlc_strike_hit{0.07f};
    float m_nlc_strike_head_k{1.5f};
    float m_nlc_strike_stamina{0.25f};
    float m_nlc_strike_expose_min{0.2f};
    u32 m_nlc_strike_expose_ms{800};
    u32 m_nlc_strike_cooldown{4000};
    u32 m_nlc_strike_cast_ms{350};
    float m_nlc_strike_min_dist{4.f}, m_nlc_strike_max_dist{25.f};
    float m_nlc_strike_kick{8.f}; // degrees of camera kick
    shared_str m_nlc_strike_particle;
    u32 m_nlc_strike_next{};
    u16 m_nlc_strike_bone{BI_NONE};
    shared_str m_nlc_strike_bone_name;
    bool nlc_strike_ready();
    void nlc_strike_begin();
    void nlc_strike_fire();
    void nlc_hit_bone(CEntityAlive* entity, float power, const Fvector& dir, u16 bone, ALife::EHitType type);

    // blast: commitment (aim locked at the charge, flies on past it, stops at walls, a tube hit test), knock-back
    bool m_nlc_gravi_commit{};
    bool m_nlc_gravi_wall_stop{};
    float m_nlc_gravi_cast_height{1.25f};
    float m_nlc_gravi_hit_radius{1.4f};
    float m_nlc_gravi_overshoot{3.f};
    float m_nlc_gravi_lead{};
    float m_nlc_gravi_stamina{};
    float m_nlc_gravi_cam_inert{}, m_nlc_repulse_cam_hold{}, m_nlc_repulse_cam_recover{};
    u32 m_nlc_gravi_cam_hold{400}, m_nlc_gravi_cam_recover{2500};
    u32 m_nlc_gravi_miss_relocate{2};
    u32 m_nlc_gravi_misses{};
    u32 m_nlc_gravi_next{}; // the gravi state's cooldown end (mirrored for the brain)
    u32 m_nlc_gravi_block_until{}; // no wave before then (after a floor pull landing)
    u32 m_nlc_last_gravi_cast{};
    Fvector m_nlc_gravi_aim{};
    bool m_nlc_gravi_aim_locked{};
    shared_str m_nlc_gravi_aim_name;
    Fvector nlc_cast_origin();
    void nlc_gravi_lock_aim();
    void nlc_gravi_fire_committed();
    void nlc_gravi_missed(LPCSTR why);
    void nlc_cam_inert(LPCSTR source, float value, u32 hold_ms, u32 recover_ms);
    bool nlc_blast_ready_soon(u32 lead_ms);

    // cover / peek loop
    bool m_nlc_peek_loop{};
    float m_nlc_cover_shift_deg{25.f};
    u32 m_nlc_peek_cast_ms{1500};
    u32 m_nlc_peek_lead_ms{800};
    bool m_nlc_relocate{}; // after a cast, a shield break or misses: a new cover at another angle
    float m_nlc_relocate_shift{}; // the shift wanted for that move (deg)
    LPCSTR m_nlc_relocate_why{""};
    Fvector m_nlc_last_cast_pos{};
    bool m_nlc_last_cast_valid{};
    Fvector m_nlc_peek_pt{};
    u32 m_nlc_peek_node{u32(-1)};
    bool m_nlc_peek_valid{};
    u32 m_nlc_peek_deadline{}; // arrived at a peek point: a cast is expected before then
    u32 m_nlc_peek_arrived{};
    u32 m_nlc_dry_peeks{};
    bool nlc_cover_pick(float shift_deg, LPCSTR kind);
    bool nlc_peek_move();
    void nlc_peek_check(); // a dry peek: relocate

    // floor pull: a target one floor up or down, through an opening, along a swept arc
    bool m_nlc_floor_pull{};
    float m_nlc_floor_pull_dy_min{2.2f}, m_nlc_floor_pull_dy_max{7.5f};
    float m_nlc_floor_pull_range{16.f};
    u32 m_nlc_floor_pull_seen_ms{600};
    u32 m_nlc_floor_pull_cooldown{16000};
    u32 m_nlc_floor_pull_global_ms{10000};
    float m_nlc_floor_pull_apex{0.8f}, m_nlc_floor_pull_apex_below{0.4f};
    float m_nlc_floor_pull_speed_max{12.f};
    bool m_nlc_floor_pull_below{true}; // nlc_floor_pull_below = open | off
    u32 m_nlc_floor_pull_gravi_grace{1000};
    float m_nlc_floor_pull_break_hit{0.1f};
    static u32 s_nlc_floor_pull_global_next;
    u8 m_nlc_pull_mode{}; // 0 roof pull, 1 floor pull
    bool m_nlc_floor_ok{};
    u32 m_nlc_floor_check_next{};
    u32 m_nlc_floor_log_next{};
    Fvector m_nlc_gravi_path_pt{}; // the point the last clear gravi line test found (chest to a visible bone)
    bool m_nlc_gravi_path_ok{};
    u32 m_nlc_gravi_path_next{};
    shared_str m_nlc_gravi_path_name;
    struct NlcFlight
    {
        bool active{};
        u32 start{};
        float T{}; // seconds
        Fvector S{}, dir{}, L{};
        float vh{}, vy0{};
        float hp{};
        bool landed_logged{};
    } m_nlc_flight, m_nlc_floor_plan;
    bool nlc_floor_pull_ready(const CEntityAlive* enemy);
    bool nlc_floor_pull_plan(const CEntityAlive* enemy, NlcFlight& plan, LPCSTR* why);
    bool nlc_arc_clear(const NlcFlight& plan, LPCSTR* why) const;
    bool nlc_roof_pull_clear(const CEntityAlive* enemy, const Fvector& dir, float landing) const;
    void nlc_floor_pull_fire();
    void nlc_flight_update();
    void nlc_flight_end(LPCSTR why);
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 7 (docs/BURER_REDESIGN.md 8.16, 8.17, burer_nlc7.cpp)
    void nlc_load_pass7(LPCSTR section);
    void nlc_reinit_pass7();
    void nlc_pass7_update(); // every UpdateCL while alive

    // push: no collision damage during the hold, it ends when something stops him (one small knock), the rest is capped
    bool m_nlc_push_no_crash{};
    float m_nlc_push_wall_hit{0.05f};
    float m_nlc_push_end_speed{13.f}; // m/s, under the actor's crash speed (14)
    bool m_nlc_push_guard{};
    u32 m_nlc_push_start{}, m_nlc_push_sim_frame{}, m_nlc_push_fails{};
    float m_nlc_push_sim{}, m_nlc_push_prev_dt{}; // s of physics since the last check; the last frame's step
    Fvector m_nlc_push_check_pos{};
    void nlc_push_guard_begin(CActor* actor, u32 hold_ms);
    bool nlc_push_blocked(CActor* actor);
    void nlc_push_guard_end(CActor* actor, bool blocked);

    // NLC pass 11 (8.28): the actor is launched like a jump, a push that did not get going is tried again
    bool m_nlc_push_launch{};
    u32 m_nlc_push_again{}; // tries of this push after the first
    bool nlc_push_wall(CActor* actor, LPCSTR* what = nullptr) const;
    void nlc_push_retry(CActor* actor, LPCSTR why);
    static u16 s_nlc_launch_by; // the burer whose launch the actor is in: only that one ends it
    void nlc_launch_actor(CActor* actor, const Fvector& v, u32 ms);
    void nlc_launch_actor_stop(CActor* actor);
    struct // the close-range push of the actor, one frame after its hit
    {
        bool on{};
        u32 frame{};
        Fvector dir{};
        float speed{}, up{};
    } m_nlc_repulse_push;

    // graze: the wave passes someone its cast point could not see
    bool m_nlc_gravi_graze{};
    float m_nlc_gravi_graze_stamina{0.08f};
    float m_nlc_drain_floor_hit{}; // nlc_drain_floor_hit: no single hit of the burer takes the stamina lower (0 = no limit)
    float m_nlc_drain_floor_view{}; // nlc_drain_floor_view: the same for the squeeze and the gaze
    float m_nlc_gravi_graze_shake{3.f}; // degrees
    bool m_nlc_gravi_grazed{}; // this wave
    // pass 19: near miss, one per wave, at its closest point to the actor
    nlc_burer_fx::SNearMiss m_nlc_near_miss;
    struct
    {
        bool done{true};
        float best{};
        Fvector at{}, last{}; // last: where the wave has got to
    } m_nlc_near;
    void nlc_near_miss_step(const Fvector& from, const Fvector& to);
    void nlc_near_miss_end(bool wall);
    bool nlc_gravi_target_exposed();
    void nlc_gravi_graze_hit();

    // the last seen part; the actor's eye as a second sample of the head
    u32 m_nlc_aim_memory_ms{}; // 0 = the body centre
    bool m_nlc_expose_eye{};
    u32 m_nlc_expose_aim_time{};
    Fvector m_nlc_expose_aim_actor{}; // where he stood then
    LPCSTR nlc_enemy_aim_point(const CEntityAlive* enemy, Fvector& aim); // returns the part's name
    float nlc_expose_bone_vis(const Fvector& from, CActor* actor, NlcExposeBone& bone, Fvector& pos, LPCSTR* blocker); // -1 no bone

    // stamina drains; estimates in god mode
    struct NlcDrainLog
    {
        LPCSTR why;
        float sum;
        u32 since;
    };
    xr_vector<NlcDrainLog> m_nlc_drain_log;
    static float nlc_sim_stamina();
    float nlc_drain(float amount, LPCSTR why, bool continuous); // what it took (in god mode: would have taken)
    float nlc_drop_limit(float stamina_hit) const; // a weapon leaves the hands below this stamina

    // diagnostics while the enemy is out of sight
    LPCSTR m_nlc_state_name{"-"};
    LPCSTR m_nlc_probe_note{"not run"};
    u32 m_nlc_probe_static{}, m_nlc_probe_object{}, m_nlc_probe_foliage{};
    u32 m_nlc_unseen_since{}, m_nlc_unseen_log_next{}, m_nlc_unseen_hit_next{};
    void nlc_ray_report(const Fvector& from, const Fvector& to, const CObject* target, string128& out) const;
    void nlc_unseen_hit(const SHit* hit);
    void nlc_unseen_status();

    // held and returned bullets
    bool m_nlc_catch_streaks{}; // drawn as glowing streaks (Level_Bullet_Manager), returned ones as white-hot tracers
    float m_nlc_catch_return_speed{}; // m/s, 0 = the speed they came with
    u32 m_nlc_catch_memory_ms{}; // return to the last seen spot this long
    bool m_nlc_catch_new_sight{}; // the exposure probe counts as seeing him
    bool m_nlc_streaks_shown{};
    xr_vector<CBulletManager::SNlcStreak> m_nlc_streak_buf;
    bool nlc_catch_target(u16 shooter_id, Fvector& aim, const CEntityAlive*& lead, LPCSTR& how);
    void nlc_streaks_update();

    shared_str m_nlc_deflect_particle; // passive field; empty = the full shield's hit effect

    // shield effect
    struct NlcShieldFx
    {
        enum EState
        {
            eNone,
            eUp,
            eDrop,
            eBreak
        };
        shared_str particle, dust;
        float radius{1.25f}, height{1.f};
        float bright_day{1.f}, bright_night{0.6f};
        float light_range{};
        Fvector light_cold{}, light_hot{};
        float hum_volume{0.5f}, hum_pitch{1.5f}, tick_volume{0.4f};
        ref_sound hum, tick, crack;
        ref_light light;
        CParticlesObject* ps{};
        CParticlesObject* dust_ps{};
        EState state{eNone};
        bool broken{}; // set by the strain break, read when the shield drops
        u32 start{}, updated{}, pulse_start{}, tick_next{}, ripple_next{};
        float raise{}, amp{}, strain{};
        struct SHit // pass 15: a light running over the field from the point of a hit
        {
            CParticlesObject* ps{};
            Fvector dir{};
            u32 start{};
        };
        SHit hits[5];
        u32 hit_next{};
    } m_nlc_sfx;
    void nlc_shield_fx_hit(const Fvector& point, const Fvector& dir);
    void nlc_shield_fx_hits(const Fvector& centre, float amp, float bright);
    void nlc_shield_fx_update(); // every UpdateCL, also after death (the fade)
    void nlc_shield_fx_blocked(const Fvector& point, const Fvector& dir);
    void nlc_shield_fx_kill();
    void nlc_shield_fx_watch();
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 8 (docs/BURER_REDESIGN.md 8.21, 8.22, burer_nlc8.cpp, burer_fx.h)
    void nlc_load_pass8(LPCSTR section);
    void nlc_reinit_pass8();
    void nlc_pass8_update(); // every UpdateCL while alive

    // puppet gun: hits on the held gun and hits its shield stops break the hold too
    u32 m_nlc_puppet_gun_hits{}; // 0 = never
    u32 m_nlc_puppet_gun_stun_ms{700};
    u32 m_nlc_puppet_shield_hits{}; // 0 = never
    void nlc_puppet_shield_hit(const SHit* hit);
    float nlc_puppet_slip() const; // 0 firm .. 1 about to be let go

    // passive field
    enum ENlcDeflect
    {
        eDeflDone,
        eDeflMissed,
        eDeflMissedBusy,
        eDeflBehind,
        eDeflPuppet,
        eDeflShield,
        eDeflCount
    };
    float m_nlc_deflect_busy_k{}; // share of the chance left while casting
    float m_nlc_deflect_front{0.2f}; // cosine between its facing and the shooter
    u32 m_nlc_deflect_stat[eDeflCount]{};
    u32 m_nlc_deflect_stat_next{};
    void nlc_deflect_status();

    // effects
    struct NlcFxCfg
    {
        bool on{};
        shared_str field, pulse, wake, burst, ground, deflect;
        shared_str hit_light; // pass 15: a hit lights up the shield; empty = off
        float hit_light_k{0.6f};
        shared_str held, ripple; // pass 13; held empty = field, ripple empty = the pulse from the middle
        shared_str front, wave_dust; // pass 9; front empty = the old ball
        float bright_day{0.9f}, bright_night{0.5f};
        float light_range{};
        Fvector light{};
    } m_nlc_fx;
    struct NlcHeldFx
    {
        u16 id{u16(-1)};
        CParticlesObject* ps{};
        u32 start{}, let_go{};
        float radius{}, squash{1.f}, heat{};
        u32 hits{}, hit_at{}; // pass 10
        bool drop{};
    };
    xr_vector<NlcHeldFx> m_nlc_held_fx;
    struct NlcCastFx
    {
        enum EState
        {
            eNone,
            eCharge,
            eRepulse,
            eWave,
            eFade
        };
        EState state{eNone};
        CParticlesObject* ps{};
        ref_light light;
        u32 start{}, ms{};
        Fvector pos{}, prev{}, cur{};
        float radius{}, heat{}, amp{};
        // pass 9: the wave as one shape
        bool front{}, ended{};
        Fvector dir{}, end{};
        float life{}, release_life{};
        u32 glide_ms{};
    } m_nlc_cast_fx;
    u32 nlc_fx_step_ms() const; // the wave's step in time
    u32 m_nlc_fx_updated{};
    float nlc_fx_bright() const;
    void nlc_held_fx_start(CGameObject* obj);
    void nlc_held_fx_stop(CGameObject* obj);
    void nlc_held_fx_update(float dt);
    void nlc_fx_cast_begin(bool repulse, u32 ms);
    void nlc_fx_cast_place(float q);
    void nlc_fx_cast_end();
    void nlc_fx_cast_kill();
    void nlc_fx_burst(const Fvector& pos, const Fvector& dir);
    void nlc_fx_wave_begin();
    void nlc_fx_wake(const Fvector& pos, const Fvector& dir);
    void nlc_fx_repulse(const Fvector& pos, float radius);
    void nlc_fx_deflect(const Fvector& pos);
    void nlc_fx_update(); // every UpdateCL, also after death (the fades)
    void nlc_fx_kill();
    void nlc_fx_watch();
    static void nlc_puppet_gun_hit(CWeapon* gun, const SHit* hit); // CWeapon::Hit of a held gun
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 9 (docs/BURER_REDESIGN.md 8.23 - 8.25, burer_nlc9.cpp)
    void nlc_load_pass9(LPCSTR section);
    void nlc_reinit_pass9();
    void nlc_sounds_update(); // every UpdateCL, also after death

    // sounds; an empty key keeps the old sound of that event
    struct NlcSounds
    {
        ref_sound charge, release, hit, aoe, shield_up, deflect, volley;
        bool charging{}, aoe_pending{}, wave_on{};
        u32 aoe_blast{}; // the moment the boom belongs to
        u32 deflect_next{};
    } m_nlc_snd;
    void nlc_snd_charge(u32 hold_ms);
    void nlc_snd_release();
    bool nlc_snd_aoe(u32 blast_in_ms);
    void nlc_snd_aoe_cancel();
    void nlc_snd_at(ref_sound& sound, const Fvector& pos, float pitch_spread);

    // the actor is knocked: the mouse slows down and the world goes dull for a moment
    float m_nlc_knock_look[2]{1.f, 1.f}; // 0 blast, 1 close-range blast
    u32 m_nlc_knock_hold[2]{400, 800}, m_nlc_knock_recover[2]{1500, 2500};
    float m_nlc_knock_dull_gain{1.f}, m_nlc_knock_dull_hf{1.f}; // the same hold and recovery; 1 = off
    void nlc_actor_knock(bool repulse, float k);

    // puppet gun: a disturbed gun does not fire
    void nlc_puppet_stun(LPCSTR why);
    void nlc_puppet_body_hit(const SHit* hit);

    // spacing: the blast and the held gun take turns, no first shot in the actor's face
    u32 m_nlc_gravi_gun_gap_ms{};
    float m_nlc_puppet_first_dist{};
    u32 m_nlc_puppet_first_ms{3000};
    u32 m_nlc_gravi_locked_at{};
    u32 m_nlc_gravi_wants{}; // the blast was ready but waited for the gun
    u32 m_nlc_space_log_next{};
    bool nlc_gravi_waits_for_gun();
    bool nlc_gravi_has_turn() const; // the blast is ready and only waits for the gun: no other cast now
    bool nlc_puppet_waits(const CEntityAlive* enemy);

    // a peek that would lead away from the enemy
    float m_nlc_peek_away_max{}; // m, 0 = off
    float m_nlc_peek_moved_max{8.f};
    Fvector m_nlc_peek_enemy_pos{};
    bool nlc_peek_leads_away(const Fvector& point, const CEntityAlive* enemy) const;
    bool nlc_peek_astray(); // the walk there turned into a retreat
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 12 (docs/BURER_REDESIGN.md 8.30, 8.31, burer_nlc10.cpp)
    bool m_nlc_restr_keep{}; // a restriction change in a fight rebuilds the path only
    u32 m_nlc_seen_time{}; // last time it saw the enemy (nlc_sees_enemy), 0 = never
    u32 m_nlc_tele_seen_ms{}; // telekinesis only this long after that, 0 = off
    bool m_nlc_tele_drop{}; // the channel is broken off for a pull: nothing is thrown
    bool m_nlc_pull_breaks_tele{};
    u32 m_nlc_pull_retry_ms{}; // a pull that did not fire: next try after this instead of the cooldown, 0 = off
    bool m_nlc_pull_fired{};
    u8 m_nlc_pull_cast_mode{}; // m_nlc_pull_mode of the running cast: the start check changes that one before the cast's end
    u16 m_nlc_seen_enemy{u16(-1)}; // whom m_nlc_seen_time is about
    float m_nlc_floor_pull_zone_dist{}; // no landing this close to an anomaly, 0 = off

    // ---------------------------------------------------------------------
    // NLC burer pass 13 (docs/BURER_REDESIGN.md 8.33, 8.34, burer_nlc11.cpp): the barricade swings out of the blast's line
    struct NlcSwingCfg
    {
        bool on{};
        u32 ms{270}, back_ms{80};
        float speed{12.f}, accel{130.f}, gain{14.f};
        float clear{0.5f}; // m between the blast's line and the object's border
        float max_way{2.2f};
    } m_nlc_swing_cfg;
    struct NlcSwing
    {
        enum EPhase
        {
            eNone,
            eOut, // on its way out, or out
            eBack
        };
        EPhase phase{eNone};
        Fvector post{}, dir{}; // where it was held, which way it faced
        Fvector line{}, ray{}, right{}, up{}; // the blast's line: a point, its direction, square to it
        Fvector axis{}; // the way out
        float way{}, need_r{}, need_u{};
        u32 start{}, release{}, since{};
        float speed{12.f};
        LPCSTR name{""};
    } m_nlc_swing;
    Fvector m_nlc_bar_post{}, m_nlc_bar_mid{}; // its place in front of the burer; from the steered point to the middle of the thing
    bool m_nlc_bar_post_ok{};
    u8 m_nlc_swing_last{}; // 1 right, 2 left, 3 up
    u32 m_nlc_gravi_hold_min{}; // the charge lasts at least this long: the object needs the time
    u16 m_nlc_swing_dropped{u16(-1)}; // let go for a blast: that blast passes through it
    u32 m_nlc_swing_dropped_until{};
    // pass 18 (8.44, 8.45): only things it can reach; one that stops it on its way goes over its head, aside or down
    float m_nlc_bar_dy_max{}; // m above or below it a thing may lie to be picked, 0 = not checked
    u32 m_nlc_bar_unblock_ms{}; // it hardly gets on for this long with the thing ahead, 0 = off
    enum ENlcBarWay : u8
    {
        eBarFront,
        eBarOver,
        eBarAside
    };
    ENlcBarWay m_nlc_bar_way{eBarFront};
    u32 m_nlc_bar_way_until{};
    float m_nlc_bar_way_side{}; // aside: m to the right of its way, negative = left
    u16 m_nlc_bar_skip_id{u16(-1)}; // let go because it was in its own way: not its cover again before this time (it may throw it)
    u32 m_nlc_bar_skip_until{};
    Fvector m_nlc_bar_way_dir{};
    bool m_nlc_bar_moving{};
    u32 m_nlc_bar_prog_time{};
    Fvector m_nlc_bar_prog_pos{};
    void nlc_bar_way_reset();
    bool nlc_bar_reachable(CPhysicsShellHolder* obj) const;
    bool nlc_bar_unblock(Fvector& center, float hang); // hang: from the steered point down to its lowest; false = it was let go
    bool nlc_bar_skipped(const CObject* obj) const { return obj->ID() == m_nlc_bar_skip_id && Device.dwTimeGlobal < m_nlc_bar_skip_until; }
    float m_nlc_spot_eye{}; // m over the ground, its eyes when it judges a place; 0 = 1.5 m (1.7 m for the overwatch)
    bool nlc_spot_sees(const Fvector& feet, const CEntityAlive* enemy, float old_height) const;
    void nlc_load_pass13(LPCSTR section);
    void nlc_reinit_pass13();
    float nlc_bar_half(const Fvector& axis) const; // half its size along the axis
    void nlc_swing_begin(); // the charge starts, the aim is locked
    bool nlc_swing_ready(); // the blast may leave
    void nlc_swing_fired();
    void nlc_swing_cancel(); // the cast is over, fired or not
    void nlc_swing_update(CTelekineticObject& tele, Fvector& center, Fvector& dir, const Fvector& mid);
    bool nlc_swing_let_go(const CObject* obj) const;
    void nlc_fx_ripple(const CObject* follow, const Fvector& point, float size); // rings of bent air from a hit
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 15 (docs/BURER_REDESIGN.md 8.38, burer_nlc12.cpp)
    bool m_nlc_blast_quiet{}; // no camera wrench, tug or stamina attack while a blast is charged or in the air ...
    u32 m_nlc_blast_quiet_ms{}; // ... nor this long after it left
    u32 m_nlc_strike_gravi_gap_ms{}, m_nlc_puppet_gravi_gap_ms{}; // no strike / no shot of the held gun this soon after a blast left
    u32 m_nlc_gun_shot_time{}; // the last shot of a held gun, also after it let go
    bool m_nlc_break_wrench{true};
    u32 m_nlc_break_gravi_ms{}; // no blast this long after its shield broke
    bool m_nlc_gravi_cut{}; // the shield broke during the charge
    float m_nlc_puppet_head_min_dist{}; // a held gun closer than this aims at the chest
    float m_nlc_drop_tug{}; // m/s towards the burer for a gun torn from the actor's hands, 0 = where he looks
    float m_nlc_path_ratio{}, m_nlc_path_extra{3.f}; // the way to a cover or a peek: at most ratio x straight + extra m; 0 = not checked
    u32 m_nlc_path_budget{5};
    xr_vector<u32> m_nlc_path;
    bool m_nlc_floor_spot{};
    u32 m_nlc_floor_spot_ms{2000}, m_nlc_floor_spot_next{};
    // pass 16: what worked before, for when nothing is found from here
    float m_nlc_floor_way_max{80.f};
    float m_nlc_floor_spot_radius{14.f};
    u32 m_nlc_floor_way_node{u32(-1)}; // where he was when a way to him was found
    bool m_nlc_floor_way_retry{}; // no way to where he is now: the next search goes there
    Fvector m_nlc_floor_seen_pos{}; // from here it last saw him on another floor
    u32 m_nlc_floor_seen_node{u32(-1)};
    Fvector m_nlc_floor_seen_enemy{}; // ... and where he was then
    void nlc_floor_forget()
    {
        m_nlc_floor_way_node = u32(-1);
        m_nlc_floor_way_retry = false;
        m_nlc_floor_seen_node = u32(-1);
        m_nlc_floor_stay_until = m_nlc_floor_route_until = 0;
    }
    float m_nlc_floor_leg{}; // length of the leg being ordered, when it is known already (0 = search)
    u32 m_nlc_floor_stay_until{}; // a floor spot led to sight of him: no walking off towards him while it lasts
    u32 m_nlc_floor_route_until{}; // a leg of the way to him ended without sight: the next one, no advance on its own floor
    u32 nlc_floor_way_nodes() const { return m_nlc_floor_way_max > 80.f ? 30000 : 20000; }
    bool nlc_floor_stay() { return Device.dwTimeGlobal < m_nlc_floor_stay_until && nlc_sees_enemy(); }
    void nlc_floor_spot_ended(const CEntityAlive* enemy);
    void nlc_floor_seen_update(const CEntityAlive* enemy);
    u32 m_nlc_tele_unseen_ms{}; // the channel ends this long after it last saw the enemy, 0 = off
    float m_nlc_tele_start_near{}, m_nlc_tele_start_far{}; // m inside the limits it ends at
    bool m_nlc_anti_aim_smart{};
    u32 m_nlc_quiet_log_next{}, m_nlc_anti_aim_log_next{};
    void nlc_load_pass15(LPCSTR section);
    void nlc_reinit_pass15();
    bool nlc_blast_quiet() const;
    void nlc_break_gravi();
    bool nlc_gravi_cut_now(); // asked once a charge
    bool nlc_anti_aim_pointless();
    Fvector nlc_drop_velocity(const CActor* actor) const;
    void nlc_torn_gun(const CObject* gun);
    bool nlc_torn_guard(const CObject* obj) const;
    float nlc_path_length(u32 dest, float max_length, u32 max_nodes, xr_vector<u32>& path) const;
    bool nlc_move_way(const Fvector& pos, u32 node, bool run, LPCSTR kind, u32& time);
    void nlc_path_budget_reset();
    bool nlc_floor_spot_pick(const CEntityAlive* enemy);
    bool nlc_floor_spot_done() { return (!xr_strcmp(m_nlc_move_kind, "floor spot") || !xr_strcmp(m_nlc_move_kind, "seek")) && nlc_sees_enemy(); }
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 17 (docs/BURER_REDESIGN.md 8.42, 8.43, burer_nlc12.cpp): it turns to an enemy it has lost, and goes to him
    u32 m_nlc_turn_ms{}; // it stands and turns to him this long, 0 = off
    u32 m_nlc_seek_ms{}; // out of sight this long and no peek: by the way to him, 0 = off
    u32 m_nlc_lost_since{}; // out of sight since, 0 = seen
    u32 m_nlc_turn_until{}, m_nlc_turn_check_next{};
    bool m_nlc_turn_hold{}; // the hold is the turn's own: over when it sees him
    bool m_nlc_move_cut{}; // the move ends now
    u32 m_nlc_seek_next{}, m_nlc_floor_fail_time{};
    float m_nlc_seek_way{-1.f}; // what the floor search of this frame found, not searched twice
    xr_vector<u32> m_nlc_seek_path;
    void nlc_turn_reset();
    void nlc_turn_update(const CEntityAlive* enemy);
    float nlc_off_enemy(const CEntityAlive* enemy) const; // rad in the plane between where it looks and him
    void nlc_turn_start(LPCSTR why, float off);
    bool nlc_turning() { return Device.dwTimeGlobal < m_nlc_turn_until && !nlc_sees_enemy(); }
    bool nlc_seek_pick(const CEntityAlive* enemy);
    // ---------------------------------------------------------------------

    // ---------------------------------------------------------------------
    // NLC burer pass 10 (docs/BURER_REDESIGN.md 8.26, 8.27, burer_nlc10.cpp)
    void nlc_load_pass10(LPCSTR section);
    void nlc_reinit_pass10();

    // pulls count from the ground the actor stands on, never from a jump
    u32 m_nlc_pull_ground_ms{}, m_nlc_pull_wait_ms{}; // 0 ground ms = off
    u32 m_nlc_foot_since{}, m_nlc_foot_air{};
    float m_nlc_foot_y{};
    bool m_nlc_pull_wait_logged{};
    void nlc_footing_update();
    bool nlc_footed() const; // has stood for nlc_pull_ground_ms
    bool nlc_grounded() const; // stands now
    float nlc_actor_floor_y(const CEntityAlive* enemy) const;
    bool nlc_pull_waits_landing(); // the cast's moment came with the actor in the air

    // held things: the veil is their hit shape, hits knock them out of the hold
    float m_nlc_held_hit_cap{}; // m, 0 = only the thing itself
    u32 m_nlc_tele_hits{}; // hits on a prop that make it drop it, 0 = never
    u32 m_nlc_held_safe_ms{};
    ref_sound m_nlc_snd_held_hit, m_nlc_snd_held_slip;
    bool m_nlc_held_shapes_on{};
    xr_vector<std::pair<u16, u32>> m_nlc_knocked; // knocked out of the hold: not picked up again before this time
    void nlc_held_shapes_update();
    void nlc_held_shapes_clear();
    void nlc_held_hit_fx(CObject* obj, const Fvector& point, bool last);
    void nlc_puppet_struck(CObject* who, const Fvector& point);
    void nlc_held_drop(CPhysicsShellHolder* obj);
    bool nlc_knocked_out(const CObject* obj) const;
    static void nlc_held_bullet(u16 id, u16 shooter, const Fvector& point, const Fvector& dir, float impulse, bool mesh); // CBulletManager
    static void nlc_round_lost(CExplosiveRocket* rocket); // a held launcher round was set off
    // ---------------------------------------------------------------------

private:
    // grenade catch: own telekinesis container, so the tele attack state never touches grenades
    struct NlcGrenadeParams
    {
        bool enabled{};
        float catch_radius{10.f};
        u32 max_held{2};
        u32 min_hold_ms{700};
        u32 max_hold_ms{10000};
        float safe_dist{7.f};
        float throw_speed{14.f};
        bool airburst{true};
        u32 fuse_extra_ms{1500}; // airburst: fuse = flight time + this (time to run after it lands)
        u32 late_ms{4000}; // held this long: thrown at a closer target too
        float late_safe_dist{5.f};
    } m_nlc_gren;
    struct NlcHeldGrenade
    {
        CGrenade* grenade;
        u32 remaining; // paused fuse
        u32 caught;
        u16 sender; // CExplosive::Initiator at catch time
    };
    CTelekinesis m_nlc_gren_tele;
    xr_vector<NlcHeldGrenade> m_nlc_held;
    struct NlcHeldRocket // underbarrel / RPG rounds caught in flight
    {
        CExplosiveRocket* rocket;
        float fuse_left; // seconds
        u32 caught;
        u16 sender;
    };
    xr_vector<NlcHeldRocket> m_nlc_held_rockets;
    void nlc_rocket_update(const Fvector& eye);
    void nlc_rocket_throw(u32 index, const Fvector& target, LPCSTR reason);
    xr_vector<CObject*> m_nlc_nearest;
    u32 m_nlc_gren_scan_next{};

    void nlc_grenade_update();
    bool nlc_grenade_catch(CGrenade* grenade, u16 sender);
    void nlc_grenade_throw(u32 index, const Fvector& target, LPCSTR reason);
    void nlc_grenade_release_all();
    void nlc_on_grenade_destroyed(CGrenade* grenade);
    void nlc_grenade_forget(CObject* O);

    // scan feedback for the stealth M2 psy sense
    bool m_nlc_scan_fx{};
    u32 m_nlc_scan_fx_cooldown{30000};
    u32 m_nlc_scan_next{};
    float m_nlc_scan_prev_level{};
    bool m_nlc_scan_playing{};
    SPPInfo m_nlc_scan_ppi;
    float m_nlc_scan_time{}, m_nlc_scan_attack{}, m_nlc_scan_release{};

    void nlc_load(LPCSTR section);
    void nlc_load_pass2(LPCSTR section);
    void nlc_reinit_pass2();
    void nlc_scan_update();
    // ---------------------------------------------------------------------

public:
    CBurer();
    virtual ~CBurer();

    virtual bool nlc_siege_capable() const { return false; } // NLC: own attack state (species pass)

    virtual void reinit();
    virtual void on_restrictions_change(); // NLC pass 12
    virtual void reload(LPCSTR section);

    virtual void Load(LPCSTR section);
    virtual void PostLoad(LPCSTR section);

    virtual void net_Destroy();
    virtual void net_Relcase(CObject* O);
    virtual void shedule_Update(u32 dt);
    virtual void UpdateCL();
    virtual void Hit(SHit* pHDS);
    virtual void Die(CObject* who);
    void ProcessTurn();
    virtual void CheckSpecParams(u32 spec_params);

    void UpdateGraviObject();

    void StartGraviPrepare();
    void StopGraviPrepare();

    void StartTeleObjectParticle(CGameObject* pO);
    void StopTeleObjectParticle(CGameObject* pO);

    void ActivateShield();
    void DeactivateShield();

    bool need_shotmark() const { return !m_shield_active; }

    virtual bool ability_distant_feel() { return true; }

    /*
    #ifdef DEBUG
        virtual CBaseMonster::SDebugInfo show_debug_info();
    #endif
    */

    void set_force_gravi_attack(bool force_gravi) { m_force_gravi_attack = force_gravi; }
    bool get_force_gravi_attack() const { return m_force_gravi_attack; }

private:
    bool m_force_gravi_attack;

    void StaminaHit();

    DECLARE_SCRIPT_REGISTER_FUNCTION

    void face_enemy();
};

bool actor_is_reloading_weapon();

add_to_type_list(CBurer)
#undef script_type_list
#define script_type_list save_type_list(CBurer)
