#pragma once

#include "customzone.h"
#include <array>

class CInventoryItem;
#include "script_export_space.h"

class CMosquitoBald : public CCustomZone
{
private:
    typedef CCustomZone inherited;

public:
    CMosquitoBald(void);
    virtual ~CMosquitoBald(void);

    virtual void Load(LPCSTR section);
    virtual void Postprocess(f32 val);

    virtual void Affect(SZoneObjectInfo* O);
    virtual BOOL net_Spawn(CSE_Abstract* DC) override;
    virtual void UpdateWorkload(u32 dt) override;
    virtual void net_Destroy() override;
    virtual void feel_touch_new(CObject* O) override;
    virtual float nlc_fire_state() const override;
    virtual void nlc_disabled() override;
    virtual void nlc_look_at(SZoneObjectInfo& io) override;
    virtual bool nlc_is_ice() const override { return m_nlc_ice >= 0.f; }
    virtual bool nlc_is_acid() const override { return m_nlc_acid != nullptr || CCustomZone::nlc_is_acid(); }
    virtual bool nlc_sets_off(const SZoneObjectInfo& io) const override;
    virtual bool nlc_rearms_idle() const override { return m_nlc_ice >= 0.f; } // whoever still stands there hears the ice crack again first
    bool nlc_eats_here(const Fvector& at) const; // it dissolves bodies, and this is inside
    float nlc_eats_player() const { return m_nlc_eat_player; }
    void nlc_feed_show(const Fvector& at);
    virtual float nlc_gas_state(float& spread, float& glow) override;
    virtual bool nlc_quiet() const override { return m_nlc_sated > 0 || m_nlc_meal != u16(-1); }
    virtual float nlc_quiet_left() const override { return m_nlc_meal != u16(-1) ? m_nlc_feed_sated : float(m_nlc_sated) * 0.001f; }

private:
    // NLC: the Springboard throws the player ( docs/ANOMALY_VISUALS_DESIGN.md 5.3c, 5.3d ); everything is off without its section keys
    float m_nlc_launch{}; // key nlc_launch_height: m, in the middle
    float m_nlc_launch_land{}; // key nlc_launch_land: share of the damage dealt by the landing, 0 .. 0.9
    u32 m_nlc_launch_again{4000}; // key nlc_launch_again: ms, he is not thrown twice within
    float m_nlc_launch_wear{}; // key nlc_launch_art_wear: condition a punch costs the artifact that takes its damage ( CActor::nlc_spring_artefact )
    u32 m_nlc_launch_last{}; // 0 = never
    bool nlc_launch_actor(CActor* A, float rel, float power, const CArtefact* art);
    float m_nlc_launch_mob{}; // key nlc_launch_height_mob: m, living mutants up to 100 kg; heavier ones lower
    void nlc_launch_monster(CBaseMonster* M, float rel);
    float m_nlc_launch_carry{}; // key nlc_launch_carry: share of the speed it came with that it keeps, 0 = only outwards

    // bodies and loose things go straight up ( nlc_throw_* ); the ones killed by a punch become bodies a few frames later
    struct SNlcDying
    {
        u16 id;
        u32 until;
        float height;
    };
    xr_vector<SNlcDying> m_nlc_dying;
    float m_nlc_throw_body{}; // key nlc_throw_height_body: m, dead bodies up to 100 kg ( x nlc_throw_k of their section ); default nlc_throw_height
    float nlc_body_height(CEntityAlive* E, float rel) const;
    void nlc_throw_thing(SZoneObjectInfo* O, CPhysicsShellHolder* obj, float rel);
    float m_nlc_throw_lean{}; // key nlc_throw_lean: bodies and loose things, sideways speed at the edge as a share of the speed up, none in the middle
    Fvector nlc_throw_side(CPhysicsShellHolder* obj, float height); // m/s

    // the Burner ( docs/ANOMALY_VISUALS_DESIGN.md 5.2d )
    u32 m_nlc_fire{}; // key nlc_fire_time: ms the pillar stands after the explosion and burns whoever is inside, 0 = one hit as elsewhere
    float m_nlc_fire_first{0.6f}; // key nlc_fire_first: share of the damage at the first touch
    bool m_nlc_fire_bolt{}; // key nlc_fire_bolt: a bolt sets it off, else it answers with nlc_fire_lick_*
    shared_str m_nlc_fire_lick, m_nlc_fire_hot; // nlc_fire_hot_particles: on a bolt the fire has touched
    ref_sound m_nlc_fire_lick_snd;
    u32 m_nlc_lick_next{};
    struct SNlcBurnt
    {
        u16 id;
        s32 last; // ms of the burn it has paid for
        float sum;
        bool inside; // at this update
    };
    xr_vector<SNlcBurnt> m_nlc_burnt; // in this burn
    bool m_nlc_fire_over{};
    float m_nlc_fire_rest{}, m_nlc_heat{}; // key nlc_fire_rest_heat: how much the seams glow at rest; now
    shared_str m_nlc_fire_ground; // key nlc_fire_ground_particles
    shared_str m_nlc_fire_ground_grass; // key nlc_fire_ground_grass_particles: the same where the ground is grass
    CParticlesObject* m_nlc_ground_obj{};
    // key nlc_fire_breath: s, the glow at rest swells and sinks once in this time, a beat ( hot air ) goes with each crest; 0 = it follows the beats.
    // Keys nlc_fire_light_range, nlc_fire_light_color ( at full heat ): a light that does what the glow does
    float m_nlc_breath{}, m_nlc_breath_at{};
    float m_nlc_fire_light_range{};
    Fvector m_nlc_fire_light_color{1.1f, 0.46f, 0.15f};
    ref_light m_nlc_fire_light;
    void nlc_fire_light_update(float heat);
    void nlc_fire_ground_update(u32 dt);
    void nlc_fire_update();
    void nlc_fire_glow(CPhysicsShellHolder* obj);

    // Snezhnaya ( docs/ANOMALY_VISUALS_DESIGN.md 5.12 ): it freezes, it does not hit
    float m_nlc_ice{-1.f}; // key nlc_ice: 0 weak .. 1 strong, below 0 = not an ice zone
    shared_str m_nlc_ice_ground_soft; // key nlc_ice_ground_soft_particles: the same on grass and earth, nothing cracks there
    // Sounds: the rise before the burst, for the player and bolts nlc_ice_crack_sound, the short one for creatures nlc_ice_crack_mob_sound; nlc_ice_grow_sound with the rime that comes back
    ref_sound m_nlc_ice_crack, m_nlc_ice_crack_mob, m_nlc_ice_grow;
    float m_nlc_ice_crack_vol{}, m_nlc_ice_crack_mob_vol{}; // they fade when something else takes over
    int m_nlc_ice_cracks{}; // 0 nothing yet, 1 the long one, 2 the short one plays
    bool m_nlc_ice_grows{};
    void nlc_ice_sound_load(LPCSTR section, LPCSTR key, ref_sound& snd);
    static void nlc_ice_fade(ref_sound& snd, float& vol, u32 dt);
    struct SNlcDoomed
    {
        u16 id;
        bool dead;
    };
    xr_vector<SNlcDoomed> m_nlc_ice_doomed; // whom this burst will freeze to death, asked once per cracking
    bool nlc_ice_kills(CCustomMonster* M, LPCSTR& why, float cold);
    shared_str m_nlc_ice_ground; // key nlc_ice_ground_particles: rime, ice and cracks; its colour tells the state: red fuse, green gone, blue grown back
    float m_nlc_ice_chill{30.f}; // key nlc_ice_chill: s the player is chilled without a warm suit
    float m_nlc_ice_first{}, m_nlc_ice_again{}; // keys nlc_ice_first, nlc_ice_again: power of the hit; again = the player is chilled already
    float m_nlc_ice_glaze{-1.f}; // 0 .. 1: clear ice the rain has left on it, grows for 25 s and melts for 30 s; below 0 = not asked yet
    float nlc_ice_glaze_update(u32 dt);
    float m_nlc_ice_fog_wet{}; // m_nlc_wet comes in steps of half a second, the fog follows it smoothly
    float m_nlc_ice_rain{1.f}; // key nlc_ice_rain: x damage and chill in full rain on it ( 5.11e G )
    float m_nlc_ice_rain_cold{}; // key nlc_ice_rain_cold: points of cold more while at least half as much rain falls on it
    float nlc_ice_cold_now() { return m_nlc_ice_cold + (m_nlc_ice_rain_cold > 0.f && nlc_rain_here() >= 0.5f ? m_nlc_ice_rain_cold : 0.f); }
    float nlc_ice_rain_k() { return 1.f + (m_nlc_ice_rain - 1.f) * nlc_rain_here(); }
    float m_nlc_ice_cold{1.f}; // key nlc_ice_cold: points of cold for mutants and stalkers, their limits: section nlc_ice_limits
    u32 m_nlc_ice_slow{8000}; // key nlc_ice_slow: ms they are slow
    Fvector4 m_nlc_ice_fog{0.4f, 1.55f, 0.22f, 0.30f}; // key nlc_ice_fog: of the haze: density at rest, after the burst, height at rest, after the burst
    float m_nlc_ice_fog_time{4.5f}; // key nlc_ice_fog_time: s the heavy fog stays
    u32 m_nlc_ice_fuse_mob{600}; // key nlc_ice_fuse_mob: ms the ice cracks under a living creature before it bursts, awaking_time is for the player, a bolt and bodies; 0 = the same
    float m_nlc_ice_grip{0.6f}; // key nlc_ice_grip: so much slower a creature is at the end of the cracking
    u32 m_nlc_ice_catch_time{800}; // key nlc_ice_catch_time: ms after the burst in which whoever steps in is caught too
    float m_nlc_ice_tear{1.1f}; // key nlc_ice_tear: s until the last crumb of the crust is torn off, from the middle outwards
    s32 m_nlc_ice_fuse_end{}; // ms, of this cracking
    float m_nlc_ice_fuse{}; // 0 .. 1, of this cracking
    void nlc_ice_fuse_update(u32 dt);
    void nlc_ice_catch_all();
    void nlc_ice_fog(float fuse, float back, float age);
    float nlc_ice_freeze(CCustomMonster* M, float cold, float share); // share of the damage. Hit power, below 0 = it freezes to death
    // 5.12i C: the cold of the burst rolls out further than what sets it off, key nlc_ice_reach x its radius; out there it is weaker
    float m_nlc_ice_reach{1.f};
    void nlc_ice_ring(float age);
    // 5.12i E: the player can steal through. Key nlc_ice_sneak: 0 never, 1 with a low crouch, 2 with any; key nlc_ice_creep: s until the cold gets to him
    int m_nlc_ice_sneak{};
    float m_nlc_ice_creep{6.f};
    float m_nlc_ice_noise{}; // 0 .. 1, at 1 it goes off
    bool m_nlc_ice_heard{}; // it was at 1: the zone looks not every frame
    float m_nlc_ice_inside{}; // s he has been in there
    bool m_nlc_ice_crept{};
    bool m_nlc_ice_crouched{}; // he was, a moment ago
    u32 m_nlc_ice_ask{}, m_nlc_ice_step_at{};
    ref_sound m_nlc_ice_step; // key nlc_ice_step_sound: he was a little too fast
    void nlc_ice_listen(u32 dt);
    void nlc_ice_crack_under(CActor* A);
    void nlc_ice_freeze_body(CCustomMonster* M);
    // 5.12k: a statue in it warns other mutants. Key nlc_ice_statue_warns: the chance that one, two or more of them make a mutant notice the zone, 0 = never
    Fvector2 m_nlc_ice_warns{};
    virtual u32 nlc_statues(const Fvector* from = nullptr) const override;
    virtual float nlc_statue_chance(u32 statues) const override { return !statues ? 0.f : statues == 1 ? m_nlc_ice_warns.x : m_nlc_ice_warns.y; }
    bool m_nlc_frost_on{}; // the grass knows this zone
    xr_vector<u16> m_nlc_ice_caught; // in this burst
    void nlc_ice_update(u32 dt);
    void nlc_ice_catch(CPhysicsShellHolder* obj, bool ring = false);
    void nlc_frost_off();

    // Kisel and the fruit punch ( docs/ANOMALY_VISUALS_DESIGN.md 5.11, 5.15 )
    const struct SNlcAcid* m_nlc_acid{}; // key nlc_acid: a section of misc\\nlc_acids.ltx; the player gets doses instead of bites. Null = it only bites
    u32 m_nlc_acid_seen{}, m_nlc_acid_hiss{}; // when the player was last in it; when it hissed at him
    float m_nlc_acid_top{}; // m, how high he got above it in this jump
    bool m_nlc_acid_air{};
    shared_str m_nlc_blast_ptcl; // key nlc_blast_particles: the crown an explosion throws up
    ref_sound m_nlc_blast_snd; // key nlc_blast_sound
    friend void nlc_acid_blast(const Fvector& at, CObject* who);
    friend bool nlc_acid_blast_test();
    void nlc_blast(const Fvector& at, CObject* who);
    float m_nlc_eat_player{7.f}; // key nlc_eat_player: s the player's body takes, whoever watches it is dead already
    float m_nlc_feed_time{}; // key nlc_feed_time: s a mutant's body takes to dissolve, 0 = it does not eat
    float m_nlc_feed_sated{}; // key nlc_feed_sated: s it is harmless afterwards
    shared_str m_nlc_feed_ptcl; // key nlc_feed_particles: on the ground under the body
    s32 m_nlc_sated{}; // ms left
    u32 m_nlc_blast_at{}; // the last explosion in it
    float m_nlc_gas_glow{1.f}; // the light of its film, as the gas over it sees it
    u16 m_nlc_meal{u16(-1)}; // the body
    float m_nlc_meal_size{1.f}; // its key nlc_eaten_size
    u32 m_nlc_feed_next{}; // the next look for food
    u16 m_nlc_waiting{u16(-1)}; // the last body it told the log about while it rests
    CParticlesObject* m_nlc_feed_obj{};
    struct SNlcRefused
    {
        u16 id;
        shared_str why;
        u32 again; // not asked about before
    };
    xr_vector<SNlcRefused> m_nlc_refused; // bodies it does not take
    bool m_nlc_spilled{}; // what the stalker carries has come out ( 5.21 G )
    void nlc_feed_spill(CCustomMonster* M);
    void nlc_set_off_round(CPhysicsShellHolder* ammo, LPCSTR round); // 5.21 D: a grenade of a launcher
    void nlc_bones_update(class CPhysicsSkeletonObject* bones, float s); // 5.21 E: what is left of a skeleton

    // docs/ANOMALY_VISUALS_DESIGN.md 5.20 C: a touch sends a wave through the film. Everything is off without the first key
    shared_str m_nlc_wave; // key nlc_touch_wave_particles: the light that runs through all of the film
    shared_str m_nlc_touch; // key nlc_touch_particles: a few bubbles at the point of contact
    Fvector m_nlc_touch_light_color{}; // key nlc_touch_light_color
    float m_nlc_touch_light_range{}; // key nlc_touch_light_range: m, 0 = none
    float m_nlc_touch_light_left{}; // 1 .. 0
    ref_light m_nlc_touch_light;
    struct SNlcTouching
    {
        u16 id;
        bool in; // it is in the film now
        u32 next; // no wave of its own before
        Fvector at; // of its last wave
        u32 melt{}; // a bolt: when it is dissolved, -1 = it is
        Fvector lay{}; // a bolt: where it was last seen in motion, and when
        u32 lay_since{};
    };
    xr_vector<SNlcTouching> m_nlc_touching;
    std::array<u32, 5> m_nlc_waves{}; // when the running ones end: not more at a time; the last two only for things that fall in
    bool nlc_in_film(CGameObject* obj);
    bool nlc_sounds_later(CGameObject* obj) override;
    void nlc_touch_update(u32 dt);
    void nlc_touch_wave(const Fvector& at, float size);
    void nlc_touch_bubbles(const Fvector& at);
    void nlc_bolt_dissolve(CGameObject* bolt);

    // 5.20 H: loose things that lie in it. sivol_anom_effects.dissolve_time says after how many s ( nlc_dissolve in zone_sakbuzz.ltx )
    bool m_nlc_items{}; // key nlc_dissolve_items
    struct SNlcLoose
    {
        u16 id;
        bool here; // at this update
        float need; // s, below 0 = never
        float time{}; // s it lies there; of a weapon or a suit since its condition is gone
        float sink{-1.f}; // 0 .. 1 = it goes down, below 0 = not yet
        float depth{}; // m
        float bubbles{}; // s to the next ones
    };
    xr_vector<SNlcLoose> m_nlc_loose;
    void nlc_items_update(u32 dt);
    void nlc_items_stop(); // what is half gone does not come back
    float nlc_above_film(const Fvector& at); // m
    bool nlc_film() const { return m_nlc_wave.size() > 0; }
    void nlc_film_update();
    void nlc_feed_update(u32 dt);
    void nlc_feed_look();
    void nlc_feed_quiet_objects(); // no more puffs on what lies inside
    void nlc_feed_end(float sated); // s
    void nlc_feed_stop(bool leave); // it is switched off or goes away

    u32 m_nlc_bolt_melt{}; // key nlc_bolt_melt_time: s in the file, ms here: so long after it has touched the film a bolt is dissolved, 0 = never
    shared_str m_nlc_bolt_melt_ptcl;
    ref_sound m_nlc_bolt_melt_snd;

protected:
    virtual bool AwakingState() override;
    virtual bool BlowoutState();
    //для того чтобы blowout обновился один раз
    //после того как зона перключилась в другое состояние
    bool m_bLastBlowoutUpdate;

    DECLARE_SCRIPT_REGISTER_FUNCTION
};
add_to_type_list(CMosquitoBald)
#undef script_type_list
#define script_type_list save_type_list(CMosquitoBald)