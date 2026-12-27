/////////////////////////////////////////////////////
// Аномальная зона: "мясорубка"
// При попадании живого объекта в зону происходит
// электрический разряд
// Зона восстанавливает заряд через определенное время
// (через m_dwPeriod заряжается с 0 до m_fMaxPower)
//
/////////////////////////////////////////////////////
#pragma once

#include "gravizone.h"
#include "telewhirlwind.h"
#include "PhysicsShellHolder.h"
#include "script_export_space.h"
#include "PHDestroyable.h"

class CMincer : public CBaseGraviZone, public CPHDestroyableNotificator
{
private:
    typedef CBaseGraviZone inherited;
    CTeleWhirlwind m_telekinetics;
    shared_str m_torn_particles;
    ref_sound m_tearing_sound;
    float m_fActorBlowoutRadiusPercent;
    float m_fArtefactSpawnProbabilityTorn{}; // bak
    bool m_nlc_tear{true}; // NLC: key nlc_tear: false = bodies are only thrown
    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.5g ): key nlc_tear_particles: three groups for small, middle and big bodies, at the place where one is torn
    // ( tearing_particles hang on the body and go with it ); key nlc_tear_pool: m, the blood pool under a middle one
    shared_str m_nlc_tear_ptcl[3];
    float m_nlc_tear_pool{};
    u32 m_nlc_skeleton_ms{}; // key nlc_skeleton_time, s: then the bones of a torn body vanish out of sight, 0 = never

    // NLC swarm ( the Whirligig, docs/ANOMALY_VISUALS_DESIGN.md 5.5f ): the idle particles hang overhead ( [nlc_swarm] of their .pe ), are drawn into
    // a knot, burst and gather again. Key nlc_swarm_height > 0. Bodies are lifted to the same height, both stay under a ceiling
    float m_nlc_sw_height{}; // m above the ground
    Fvector m_nlc_sw_pace{0.75f, 0.4f, 0.f}; // key nlc_swarm_pace: slowest, + this much, + this much when it lurches
    float m_nlc_sw_lurch{}; // key nlc_swarm_lurch: per second; a bunch is torn loose with it
    u32 m_nlc_sw_gather{2000}; // key nlc_swarm_gather: ms before the zone is armed again the swarm gathers
    float m_nlc_sw_lap{4.f}; // key nlc_swarm_sound_lap: s, the idle sound goes round, 0 = it stays
    shared_str m_nlc_sw_burst; // key nlc_swarm_burst_particles, at the centre
    shared_str m_nlc_sw_streak; // key nlc_swarm_streak_particles, now and then at the centre
    float m_nlc_sw_streak_wait{5.f}; // key nlc_swarm_streak_wait: s
    float m_nlc_sw_pull{}; // strength of the lift: throw_in_impulse, scaled from tele_height to the height of the swarm
    void nlc_tele_center(bool swarm); // bodies hang at the swarm only from the blowout on, at rest the authored tele_height

    IParticleCustom::SNlcSwarmState m_nlc_sw;
    bool m_nlc_sw_done{}; // the room has been measured
    Fvector m_nlc_sw_at{}; // for this position
    Fvector m_nlc_sw_center{};
    bool m_nlc_sw_pulling{};
    float m_nlc_sw_lurching{}; // 1 .. 0
    float m_nlc_sw_next{}; // s to the next streak
    float m_nlc_sw_angle{}; // of the sound
    float m_nlc_sw_sway{1.f}; // 1 .. 0 in every lap, for the camera
    float m_nlc_sw_sink{}; // m it hangs lower than at rest: round whom it has lifted
    void nlc_swarm_place();
    void nlc_swarm_update(float dt);
    void nlc_swarm_show(const shared_str& particles, bool turned);

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.16, 5.18 ): it draws in in surges, mutants and a little the player from beyond its edge too. Null = only the old pull
    const struct SNlcWhirl* m_nlc_whirl{}; // key nlc_whirl: a section of misc\nlc_whirl.ltx
    struct SNlcDrawn
    {
        u16 id;
        float k; // share it feels, 0 = nothing
        bool outside; // it was, when it was first seen
        bool in; // and has been drawn in
        bool gone{}; // out of reach, behind a wall: only for the log
        // light ones are lifted too ( 5.27 )
        enum : u8
        {
            eGround,
            eUp,
            eLimp, // dead up there, the telekinesis carries the body
            eLetGo // not again this time
        } up{eGround};
        bool told{}; // why not, once
        bool stays{}; // it cannot be lifted at all
        u32 ask{}, live{}; // the next try, the next line in the log
        float t{}, angle{}, radius{}, rests{}, ground{}, height{}, stuck{}; // s; its way round, rests: m from the middle it tends to
        // it dies as soon as it has been raised by this much, and goes on as a body ( 5.28 )
        float start{}, dies_at{}; // m above the ground when it was grabbed; m
        u32 killed{}; // when
        float body{}; // m: its centre of mass above the way
        Fvector own{}; // m/s: the speed it had, soon gone
        // for the line at the end
        float since{-1.f}, until{}, lifted{}, nearest{100.f}, at{}, fastest{}; // s, s, s, radii, radii, m/s
        bool jumped{};
    };
    xr_vector<SNlcDrawn> m_nlc_drawn; // living mutants within reach, only while it draws in
    u32 m_nlc_look_next{};
    bool m_nlc_draws{}, m_nlc_actor_near{};
    float m_nlc_actor_time{}, m_nlc_actor_at{}; // s it had him, the last distance in radii
    float m_nlc_actor_out{}, m_nlc_actor_own{}; // m/s: the fastest he got outwards, the most his legs did
    u32 m_nlc_live_next{}; // the next [whirl_live] line
    // It lifts the player, carries him round and hurls him off at the burst ( docs/ANOMALY_VISUALS_DESIGN.md 5.26 )
    enum ENlcAir
    {
        eNlcAirNone,
        eNlcAirPinned, // too low a ceiling: he stays on the ground this time
        eNlcAirUp,
        eNlcAirFree, // he broke loose; not lifted again this time
        eNlcAirHurled, // the burst has had him: no other hit
    };
    struct
    {
        ENlcAir state{eNlcAirNone};
        bool view{}; // the view may lean and turn
        float t{}; // s in the air
        float angle{}, radius{}, ground{}, height{}; // his way round: where he should be; height = the most of it
        float turn{}; // rad/s
        u32 counts{}; // of the mouse, at the last update
        double turned{}; // degrees, the same
        float mouse{}, swing{}; // counts/s, degrees/s
        float by_keys{}, by_mouse{}; // of all his might, together 0 .. 1
        u32 keys_seen{}, keys_first{}; // CActor::m_nlc_key_changes at the last update, at the start
        float tugs{}; // changes of the key, fading
        float bar{}; // 0 .. 1
        bool loose{}; // he has broken loose, not merely been lost
        bool gave{}; // he has felt that it is enough not to be torn
        float full{}; // s the bar has been full
        float limit{}; // m from the middle, where a wall lets him circle
        u32 free_at{};
        float work_keys{}, work_mouse{}, stuck{}, mouse_most{}, swing_most{}, power{}; // for the log: s of full effort, s against a wall, his stamina at the start
    } m_nlc_air;
    bool m_nlc_guarded{}; // he has struggled enough: the one-shot guard counts for this burst
    struct SNlcDoomed
    {
        u16 id;
        u32 until;
    };
    xr_vector<SNlcDoomed> m_nlc_doomed; // whoever the burst kills is torn at once
    xr_vector<u16> m_nlc_hurled; // mutants the burst has had in the air: no other hit
    float nlc_fuse() const; // 0 just set off .. 1 it bursts
    bool nlc_air_start(class CActor* A, const Fvector& C);
    void nlc_air_update(class CActor* A, const Fvector& C, float dt);
    void nlc_air_free(class CActor* A, LPCSTR why, bool landing);
    void nlc_air_burst(class CActor* A);
    xr_string nlc_air_told(class CActor* A) const;
    static void nlc_carry_on(class CPHMovementControl* mc, const Fvector& to, const Fvector& from, const Fvector& off, float real, float dt);
    bool nlc_hurl_plan(const Fvector& from, float angle, float body, bool mutant, float slow_fall, float hangs, SNlcFlight& F);
    bool nlc_mob_update(class CBaseMonster* M, SNlcDrawn& d, const Fvector& C, float dt);
    void nlc_mob_limp(class CBaseMonster* M, SNlcDrawn& d, const Fvector& C, float dt);
    Fvector nlc_mob_way(const SNlcDrawn& d, const Fvector& C) const;
    float nlc_mob_step(SNlcDrawn& d, const Fvector& C, const Fvector& off, float dt); // returns rad/s
    void nlc_mob_told(const SNlcDrawn& d, bool burst);
    void nlc_mob_burst(class CBaseMonster* M, SNlcDrawn& d);
    void nlc_tear_update();
    bool nlc_spared_by_pull(class CEntityAlive* EA);
    size_t m_nlc_ring_id{}; // a bender of its own instead of the one of the zone: the swirl ( benders_map.cs )
    u32 m_nlc_ring_frame{};
    float m_nlc_ring_turn{}, m_nlc_ring_after{-1.f}, m_nlc_ring_held{}; // how far its gusts have run; s since the burst, < 0 = none; radii within which it lies flat
    void nlc_whirl_grass_rest(float dt);
    void nlc_whirl_grass_after(float dt);
    void nlc_whirl_grass_release();
    void nlc_whirl_grass_fade();
    float m_nlc_ring_calm{}; // 1 = the shape of the resting swirl, 0 = that of the pull

    // NLC: the swarm's answer to a bolt, always the same for a strength: lifted, carried round, let go
    float m_nlc_carry_time{}; // key nlc_carry_time: s, 0 = off
    float m_nlc_carry_height{}, m_nlc_carry_turn{}, m_nlc_carry_fling{}; // m above the ground, radians, m/s outwards at the end
    struct SNlcCarried
    {
        u16 id;
        float t; // s since it was caught
        float angle, radius, height; // where
    };
    xr_vector<SNlcCarried> m_nlc_carried;
    void nlc_carry_update(float dt);

    float m_nlc_rustle{1.f}; // the leaves are quieter where hardly any lie: hard ground
    bool nlc_draws_in() const { return m_eZoneState == eZoneStateBlowout && m_iStateTime < s32(m_dwBlowoutExplosionTime); }
    float nlc_surge() const; // 0 slack .. 1 full pull
    float nlc_weight(class CBaseMonster* M) const;
    void nlc_whirl_look();
    void nlc_whirl_update(float dt);
    void nlc_whirl_grass(float surge);
    void nlc_whirl_end();

public:
    virtual CTelekinesis& Telekinesis() { return m_telekinetics; }

public:
    CMincer();
    virtual ~CMincer();
    bool nlc_tears() const { return m_nlc_tear; }
    bool nlc_whirl_bursts() const { return m_nlc_whirl && m_eZoneState == eZoneStateBlowout && !getDestroy(); } // not at rest and not when the level goes
    void nlc_torn_small(const Fvector& at, bool flesh = true); // false: a frozen one, no blood and no tearing
    bool nlc_tear_show(CPhysicsShellHolder* obj); // false = the section has only the old effects
    //	virtual void	SwitchZoneState				(EZoneState new_state);
    virtual void OnStateSwitch(EZoneState new_state);
    virtual BOOL feel_touch_contact(CObject* O);
    virtual void feel_touch_new(CObject* O);
    virtual void Load(LPCSTR section);
    virtual bool BlowoutState();
    virtual void AffectPullDead(CPhysicsShellHolder* GO, const Fvector& throw_in_dir, float dist) {}
    virtual void AffectPullAlife(CEntityAlive* EA, const Fvector& throw_in_dir, float dist);
    virtual void AffectThrow(SZoneObjectInfo* O, CPhysicsShellHolder* GO, const Fvector& throw_in_dir, float dist);
    virtual void ThrowInCenter(Fvector& C);
    virtual BOOL net_Spawn(CSE_Abstract* DC);
    virtual void net_Destroy();
    virtual void Center(Fvector& C) const;
    virtual void NotificateDestroy(CPHDestroyableNotificate* dn);
    virtual float BlowoutRadiusPercent(CPhysicsShellHolder* GO);
    virtual void UpdateWorkload(u32 dt) override;
    virtual float nlc_tug_state() const override;
    virtual void nlc_sleep_update(u32 dt) override;
    virtual bool nlc_skip_tele(CObject* O) const override;
    virtual bool nlc_grass_held() const override { return m_nlc_whirl != nullptr; }
    virtual bool nlc_hit_guarded() const override { return m_nlc_guarded; }
    bool nlc_will_tear(u16 id) const
    {
        return std::any_of(m_nlc_doomed.begin(), m_nlc_doomed.end(), [id](const SNlcDoomed& d) { return d.id == id; });
    }

    DECLARE_SCRIPT_REGISTER_FUNCTION
};
add_to_type_list(CMincer)
#undef script_type_list
#define script_type_list save_type_list(CMincer)