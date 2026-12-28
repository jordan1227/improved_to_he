#pragma once
// NLC: the fire poltergeist ( docs/POLTERGEIST_DESIGN.md 4 ): a surge that runs along the ground and leaves it burning, a dash of the flame itself,
// overfed by a flamethrower, its explosion and the burning body that fights on ( 11.2, 11.3 ). Keys nlc_surge_*, nlc_dash_*, nlc_blow_*, nlc_low_*, nlc_feed_*, nlc_fire_* in m_poltergeist.ltx. Its steady heat: poltergeist_strike.cpp.
// What is seen of the hidden one ( "the hot eye" ) and its fireballs, nlc_fire_eye, nlc_eye_*, nlc_ball* ( 11.19 ): poltergeist_eye.cpp
#include "poltergeist.h"

#include "../../../nlc_burning.h"
#include "../../../nlc_sounds.h"
#include "poltergeist_strike.h"

struct SHit;

class CPolterFlame final : public CPolterSpecialAbility
{
    typedef CPolterSpecialAbility inherited;

public:
    static constexpr u16 feed_part = u16(-3); // CBulletManager::SNlcHeld: takes only what burns, all else flies through

private:
    struct SParams
    {
        bool surge{}, feed{};
        float breath{}, aim{}, speed{}, width{}, height{}, reach{}, power{}; // s, s before it runs, m/s, m, m, m, burn
        Fvector2 pause{};
        Fvector2 lead{}; // ahead of him: share of his way, m at most
        float again_k{}; // x the power for the second and third hit of a row
        float ground_late{}; // s until the ground burns behind it
        float turn{}; // rad/s its line turns after him at most while it breathes in, 0: at once
        bool one_fire{}; // the low flames of the line stay lit and become the burning ground
        float eye_calm{}; // 0 .. 1.5 how lively the aura is while it feels nobody
        bool tell{}; // it sinks, flares up white
        float tell_run{}, tell_low{}; // s until the crack of a dash is at its end, m over the ground
        u32 low_after{};
        float low_time{}, low_wait{}; // s
        float feed_units{}, feed_hold{}, half_open{}, half_hurt{}, fuel_body{}; // units, s, s, share of its health, units
        float feed_radius{}, feed_time{}, feed_fade{}, feed_speed{}, feed_near{}; // m, s, s, x its speed, m
        bool eye{}; // the aura of 11.19, else the flames of before
        float eye_r{}, eye_high{}, heat_calm{}; // m, m over the ground, share of its heat while it feels nobody
        bool balls{};
        u32 ball_n{};
        float ball_grow{}, ball_tell{}, ball_speed{}, ball_power{}, ball_radius{}, ball_patch{}; // s, s, m/s, burn, m, s
        Fvector2 ball_lead{}, ball_pause{}, ball_reach{}, ball_stream{}; // as lead; s; m, nearest and farthest; m, a flamethrower's stream: length and half its width
        bool compact{}, boom_wet{}, boom_look{}; // one bright bundle, also from afar; the explosion of 11.17
        float boom_wave{}; // m/s
        float boom_push{}; // m/s, when the wave is at him
        float boom_late{}; // s after the explosion
        Fvector2 boom_reach{}; // m, the whole push up to, none from
        float boom_loose{}; // m, loose things nearer than that fly
        float warn{}, boom_radius{}, boom_power{}, bare_time{}, open_hurt{}; // open_hurt: share of its health
        float blast_rocket{}, blast_all{}, blast_k{}, blast_immunity{}; // m, m
        Fvector2 blast_open{}, blast_most{}; // s and s per share of its health; s at most, hand and launcher
        float blast_least{}, blast_rocket_k{}; // share; x the share, for the time only
        nlc_burning::SHow ground{}; // what a surge leaves
        u8 tips{}; // nlc_flames::s_tips
        u32 row{1}; // surges in a row
        float row_gap{};
        bool bare_surge{}, blow{}, dash{};
        float bare_near{}; // m, nearer than that the body sends none
        float blow_reach{}, blow_lunge{}; // m, m
        float blow_dist{}, blow_power{}, blow_pause{};
        Fvector2 dash_lead{}; // as lead
        bool dash_grenade{};
        float dash_grenade_r{}; // m beside its way
        float dash_grenade_open{}; // s it lays it open at least
        float dash_past_least{}; // m, where there is no room for more
        float dash_tell{}, dash_past{}, dash_speed{}, dash_power{}, dash_gather{}, dash_pause{}, dash_chance{};
        float surge_from{}, dash_from{}, dash_chance_far{}, dash_tell_far{}; // m, he is at most so far when it starts one; from surge_from on the other chance; s more warning at 20 m
        bool dash_curve{};
        Fvector2 dash_angle{}; // rad, how far beside the way to him it sets out
        float dash_turn{}, dash_still{}; // 1/m, how sharp it bends at most; s before it runs from which on its lane stands still
        Fvector2 dash_lane{}, dash_push{}; // m, m/s along and up
    } m_p;

    CRandom m_rnd;
    ref_sound m_snd_breath, m_snd_crack, m_snd_dash, m_snd_swell, m_snd_fly; // warnings end when the attack comes
    nlc_snd::SSet m_snd_surge, m_snd_flare, m_snd_burst, m_snd_boom, m_snd_half;
    u32 m_snd_n{}; // of its surges
    bool m_listed{};

    enum EState : u8
    {
        eIdle,
        eBreath,
        eRuns,
        eTell, // the dash: flames are sucked into it
        eDash,
        eGather,
        eBlow
    } m_state{eIdle};
    float m_since{}, m_next{}, m_front{}; // front: how far it was in the last frame, m
    bool m_aimed{}, m_struck{};
    bool m_on_foot{}, m_clip{}; // it began this as a body; its clip has begun
    float m_breath{}; // of this surge
    u32 m_row{}; // how many of this row are still to come
    u32 m_row_hits{}; // he took from it
    bool m_lunged{};
    float m_next_dash{}, m_next_blow{};
    bool m_force_dash{};
    xr_vector<Fvector> m_path; // on the ground, every path_step m
    Fvector m_dir{}; // along it
    struct SLow // a low flame of the line. It never moves: where the line has gone on, a new one is lit and this one dies
    {
        Fvector p;
        float at, s; // s: lit, or left by the line; m along it
        u32 seed;
        bool on; // there is a line under it
        bool stays{true}; // the ground will burn here
    };
    xr_vector<SLow> m_low_line, m_low_left;
    float m_turn_h{}, m_turn_v{}; // where the line points, how fast it turns
    bool m_turns{};
    struct SRun // what is seen of one
    {
        xr_vector<Fvector> path;
        Fvector dir;
        float at;
        size_t lit; // so many of its patches burn
        u32 strip;
        xr_vector<SLow> low;
        float out; // from then on the next strip has put it out
    };
    xr_vector<SRun> m_runs;
    struct STrail // of the dash
    {
        float at;
        Fvector p, d; // d: where it flew to
        float s; // m along the lane
    };
    xr_vector<STrail> m_trail;
    struct SCrack // the tip of a lane that still grows
    {
        float h{}, k{}, whole{}; // where it points, how it bends 1/m, m when it is past him
        bool past{}, ends{}, set{}; // past him; no way on; it stands still
    } m_crack;
    xr_vector<Fvector> m_lane; // of a dash, on the ground, every lane_step m
    bool m_bends{}; // a curve
    float m_dash_hits{}; // told to the others
    Fvector m_was{}; // core in the last frame
    float m_tell{0.7f}; // s, of this dash: longer from afar
    float m_dash_blown{-100.f}; // when its dash set a grenade off
    bool m_blast_own{}; // the last near blast was that grenade
    float m_dash_at{-100.f}, m_dash_end{-100.f}; // when its tell began, when it was over
    u32 m_strip{};
    struct SEmber
    {
        Fvector p, v;
        float life;
        bool slow;
    };
    xr_vector<SEmber> m_embers;
    float m_embers_due{};
    Fvector m_shown{}, m_light_p{}; // core and light, smooth
    float m_light_k{}, m_light_r{5.f};
    float m_gathers{}; // 0 .. 1, back in its flame after it hid
    u32 m_surges{};
    float m_shown_at{};

    float m_fed{}; // 0 .. 1
    float m_fed_until{}, m_swell_since{};
    float m_fed_last{}; // the last time it ate
    float m_blast_at{-100.f}, m_opened_at{-100.f};
    bool m_blast_rocket{};
    float m_boom_at{-100.f};
    Fvector m_boom{};
    xr_vector<Fvector> m_patches;
    static constexpr u32 ring_n = 34;
    float m_ring_to[ring_n]{}, m_ring_y[ring_n]{}; // m to the wall there, height of the ground at its end
    float m_ring_mid{}, m_ring_rain{}, m_ring_due{}; // rain: how much falls here; due: drops to be thrown
    float m_eye_clock{};
    Fvector m_eye_at{}; // its middle as it is drawn
    Fcolor m_ring_dust{};
    bool m_dark{}; // it has gone dark for this explosion
    float m_hits_at{}; // when the wave is at him, 0: it is not
    struct SLoose
    {
        u16 id;
        float at;
    };
    xr_vector<SLoose> m_loose; // what it still throws
    float m_feels{}; // how much its embers show that it feels him, smooth
    bool m_low{}; // shown because it is burnt low: burns less
    nlc_polter::SBurnt m_burnt;
    float m_dead_at{};
    ref_light m_light, m_lane_light[2], m_ball_light;

    // the hot eye
    float m_lit{}, m_eye{}; // 0 .. 1 its edge burns, slower than m_feels; its radius now
    Fvector m_eye_to{0.f, 0.f, 1.f}; // where its hole looks
    struct SDent // a bullet went through
    {
        Fvector p; // from its middle
        float at;
    };
    xr_vector<SDent> m_dents;
    // fireballs
    static constexpr u32 ball_most = 5;
    float m_ball[ball_most]{}; // 0 .. 1 grown
    int m_flare{-1}; // the one that is about to fly
    float m_flare_at{}, m_ball_next{}, m_ball_hits{}; // hits: told to the others
    float m_roof{100.f}, m_next_roof{}; // m over its core
    struct SFly
    {
        Fvector p, v;
        float g, at; // m/s2, s
        u32 seed;
        ref_sound snd{};
    };
    xr_vector<SFly> m_fly;
    struct SPuff
    {
        Fvector p;
        float at;
        u32 seed;
    };
    xr_vector<SPuff> m_puffs;

    void sound(nlc_snd::SSet& S, const Fvector& p, float vol, float pitch);
    void surge_start(float now);
    float surge_path(const Fvector& to, float beyond, float most); // m
    Fvector surge_to(float s, float speed, const Fvector2& lead) const; // where he will be when it is there, s until it runs
    void ground_catches(float now);
    Fvector turned(const Fvector& to, float dt); // the same distance, but the line turns only so fast
    void line_burns(float now); // its low flames
    void low_flame(const SLow& F, float now, float k, float big) const;
    void surge_frame(float now);
    void surge_end();
    bool dash_starts(float now);
    void dash_frame(float now, float dt);
    bool dash_grenade(const Fvector& core); // it has set one off, the dash is over
    Fvector on_path(float s) const;
    Fvector on_lane(float s) const; // of a dash
    Fvector lane_dir(float s) const;
    float lane_len() const;
    float grow_time() const { return std::max(m_tell - m_p.dash_still, 0.05f); }
    void crack_grows(SCrack& C, xr_vector<Fvector>& lane, float share, const Fvector& aim, u32 every) const;
    bool curve_starts(float now);
    bool dash_range(float dist) const; // level, m
    bool lane_ends();
    void bare_acts(float now);
    void blow_frame(float now);
    void burnt_low(LPCSTR why);
    void explode(float now);
    void light(const Fvector& p, float range, float k, float dt, bool snap = false, float white = 0.f);
    void draw(float now, float dt);
    void show(const Fvector& h, float now, float dt, float k, const Fvector* to, float big, float suck, u32 n, float smoky, float dim);
    void embers(const Fvector& h, float now, float dt, float suck, const Fvector* to, float k);
    void draw_dash(float now);
    void draw_surge(float now);
    void draw_lane(float now); // of a dash: a crack
    void draw_low(float now); // of a surge: low flames as wide as it
    void draw_hidden(float now, float dt, const Fvector& core);
    void draw_swell(float now, const Fvector& core, float swell, float in);
    void draw_eye(float now, float dt, const Fvector& core);
    void eye_embers(const Fvector& h, float now, float dt, float suck, float k);
    void eye_frame(float now, float dt, bool hidden);
    Fvector ball_place(u32 i, float now) const;
    int ball_ready() const; // -1: none
    void ball_starts(float now);
    void ball_flies(float now);
    void ball_drop(LPCSTR why);
    void ball_bursts(const SFly& B, float now, LPCSTR harmless); // null: it burns
    bool in_stream(const Fvector& p) const; // of his flamethrower
    void balls_frame(float now, float dt, bool hidden);
    void draw_balls(float now);
    void draw_body(float now);
    void draw_boom(float now);
    void boom_starts(float now);
    void boom_frame(float now);
    void boom_ball(float now, float a);
    void boom_wave(float now, float b);
    float sucks(float now) const; // 0 .. 1, right before it explodes

public:
    explicit CPolterFlame(CPoltergeist* polter);
    ~CPolterFlame() override;

    void load(LPCSTR section) override;
    void update_schedule() override;
    void on_destroy() override;
    void on_die() override;

    void reinit();
    void on_spawn();
    void save(NET_Packet& P) const;
    void load(IReader& P, u8 version);

    bool ready() const; // for a surge
    bool ready_ball() const;
    float heat_k() const; // share of its heat: calm, its aura hurts nobody
    void passed(const Fvector& p, const Fvector& dir); // a bullet, through its aura
    bool ready_dash() const; // he is too far for a surge, but not for that
    bool dashes() const { return m_state >= eTell && m_state <= eGather; } // its lane is fixed
    bool acts() const { return m_state != eIdle; }
    float surge_from() const { return m_p.surge_from; }
    bool waits_far(float dist) const; // too far for a surge, a dash is nearly ready: it need not float nearer
    bool carries(Fvector& at) const; // the dash: where it is, on the ground
    float body_heat(float now) const; // nlc_skin.h
    float fed() const { return m_swell_since > 0.f ? 1.f : m_fed; }
    bool comes() const { return fed() > 0.12f; } // whoever feeds it, it wants to him
    float comes_near() const { return m_p.feed_near; }
    float comes_speed() const { return m_p.feed_speed; }

    void fuel(float units, float strength); // the flamethrower
    void half_burst(float now);
    void feed(u16 shooter); // what burns hits it while it is hidden
    void blast(const Fvector& pos, float radius, bool rocket);
    bool takes(SHit& H); // true: nothing of it is left for the body

    bool frame(float now, float dt); // false: it is over
    void command(LPCSTR what, int n);
};

namespace nlc_polter
{
void fires_frame(float now, float dt);
void fires_clear();
void fires_blast(const Fvector& pos, float radius, bool rocket);
} // namespace nlc_polter
