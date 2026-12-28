#pragma once
// NLC: the stones of an electric poltergeist ( docs/POLTERGEIST_DESIGN.md 3 ): the shell with its gaps, the shield, its own stones as missiles, how it
// grows again; when it lays its mines ( poltergeist_ground.cpp ) and the last discharge. Keys nlc_shell_*, nlc_shield_*, nlc_mine_*,
// nlc_last_* in m_poltergeist.ltx. One skinned model per poltergeist, a bone for each stone, all of them moved by formulas.
#include "../../../../xr_3da/nlc_fx.h"
#include "alife_space.h"
#include "poltergeist_ground.h"
#include "poltergeist_strike.h"
#include "poltergeist_slip.h"
#include "../../../nlc_sounds.h"
#include "../telekinesis.h"

class CPoltergeist;
class CPHObject;
class CObject;
class CShieldBox;
class CShellModel;
struct SHit;

class CPolterShell
{
public:
    static constexpr u16 core_part = u16(-2);
    static constexpr u16 gap_part = u16(-4); // between the stones of the shield ( -3: CPolterFlame )
    // -5: nlc_polter::mine_part
    static constexpr u16 thing_part = 200; // and up: a thing in the shield

private:
    struct SParams
    {
        bool on{}, slide{}, own{}, last{}; // the shell itself, stones slide to where it is hit, throws its own, last discharge
        float stone_hp{}, core_radius{}, core_k{}, core_immunity{}, blast_immunity{}, bare_from{}, back{}, grow{}, bare_time{}, interrupted{}; // hit power, m, x a bare hit, shares, s
        float front{}, open{}, open_small{}; // how far the stones lean to him: always, when it throws its own, when it throws a thing
        Fvector2 core_loss{}; // stones
        float throw_share{}, throw_speed{}, throw_power{}, flame_time{};
        float blast_rocket{}, blast_all{}, blast_half{}, blast_k{};
        float shield_from{}, shield_gone{}, shield_pause{}, shield_left{}, shield_gap{};
        Fvector2 shield_time{};
        float shield_form{}, shield_turn{}; // s, rad/s
        Fvector shield_back{}; // m/s, m/s at first, so many s
        u32 shield_things{};
        float shield_reach{}; // m, from there it takes them
        Fvector2 shield_size{}; // m, their longest side
        bool guard{}; // stones watch where he aims
        float guard_late{}, guard_turn{}, guard_near{}, guard_far{}, guard_zap{}; // s, rad/s, m from the core to his aim, m, x its turn while a zap charges
        float shield_home{}; // s until those that stood in it are round the core again, 0: they fall
        bool zap_tight{}; // a zap: they crowd to his side and leave a small hole. Else they open
        float zap_hole{}; // rad from the way to him to the middle of the nearest stones
        float core_still{}; // s it stands after a hit on its core
        Fvector2 zap_angle{}; // rad from its way, those before him move to between the two
        float guard_angle{}, guard_most{}, guard_calm{}, guard_calm_from{}; // tan of the angle that counts from afar, m at most; s his aim is averaged, from so many m on
        u32 guard_n[3]{}; // stones
        Fvector2 guard_few{}; // below so many it has the second, the third number
        u32 shield_most{};
        nlc_polter::SRubble rubble;
        bool ground{}; // its stones are of the ground they come from
        nlc_polter::SMine mine, pair, camp; // under his feet; across his way while it retreats; under one who hides
        bool camps{};
        float camp_time{}, camp_again{}, camp_burnt{}, camp_radius{}, camp_pause{}, camp_dist{}; // s he stays, s while a place is burnt, s it is, m, s, m
        bool clod{}; // nothing to lift: a piece of the ground instead of its own armour
        float clod_tell{};
        u32 mine_own{}, mine_all{};
        float mine_dist{}, mine_speed{}, mine_pause{}, pair_gap{}; // m, m/s, s, m
        bool pairs{};
        float last_health{}, last_warn{}, last_radius{}, last_power{}, last_dist{}; // the last one: m, a killing blow with him so near
        float fuel_shell{}, fuel_body{}, alight_units{}, alight_shell{}, alight_time{}, alight_least{}; // units, units, units within 2 s, s, s, share of its health
        float open_hurt{}; // share of its health, when fire took all the stones
        float fire_holds{}; // s more in the open, at most, for one exposure
    } m_p;

    struct SStone
    {
        enum EState : u8
        {
            eGone,
            eShell,
            eShield,
            eAim, // in front of it, about to fly
            eFlies,
            eFalls // lies and crumbles too
        } state{eGone};
        Fvector dir{}, side{}, half{}; // half: of its box, m
        float far_{}, phase{};
        float hp{}, hot{};
        Fvector pull{}, pull_to{}; // off its way, to where it was hit
        float pull_until{};
        bool guards{};
        float guard{}, guard_r{}; // 0 .. 1 at its place before his aim, m from the core
        u8 guard_slot{}; // 0: the middle
        Fvector guard_to{};
        Fvector from_p{}; // a change of its way starts here
        Fquaternion from_q{}, to_q_{};
        bool fresh{}; // the blend has not begun
        float from_t{}, from_len{}; // s, 0: there
        float born{-1.f}, born_len{}; // grows since
        Fvector p{}; // now, in the world
        Fquaternion q{};
        float scale{};
        Fvector v{}, spin{};
        float since{}, floor{};
        u8 slot{};
    };

    CPoltergeist* m_object;
    CShellModel* m_model{};
    xr_vector<SStone> m_stones;
    CRandom m_rnd;
    bool m_soft{}; // clods and field stones instead of concrete
    u32 m_full{}; // as many as it had when it was whole
    u32 m_thrown{}, m_shields{};
    bool m_shield_used{};
    int m_loaded{-1};

    Fvector m_c{}, m_front{}; // the middle of its stones, where he is from there ( up to 1 long )
    Fvector m_k{}; // its core: the same, but for the moment after a jerk or a hop
    CPolterSlip m_slip;
    float m_clock{}, m_spread{}, m_apart{}; // s, stands still while they are open; 0 .. 1 how far they are open; 1 .. 0 they jump apart
    float m_broken_at{-100.f}; // a charge
    float m_turn{}, m_rate{}, m_lean{};
    float m_open_until{}, m_open_to{};
    float m_lim[10]{}; // free way: 8 round it, up, down
    float m_lim_ray[10]{};
    u32 m_next_ray{};
    Fvector m_guard{}, m_guard_a{}; // from the core to where the guard stands; across it
    float m_aimed_at{-100.f}; // when he last aimed at it
    float m_core_hit_at{-100.f}, m_jolt{};
    float m_burns_until{}, m_burn_debt{}, m_blast_at{-100.f};
    u32 m_lost{}, m_lost_fire{}; // stones since it was last open or whole, and those of them that fire took
    float m_grown_at{}, m_grow_after{}; // 0: not growing; not before
    u32 m_regrow{}; // after the shield: up to so many, from then on
    float m_regrow_at{};
    float m_home_at{}; // the stones of the shield are back then
    ref_light m_light;
    xr_vector<SNlcFxRibbon> m_arcs;
    float m_next_arcs{}, m_stroke_at{-100.f};
    nlc_snd::SSet m_snd_arc, m_snd_big, m_snd_open, m_snd_shield, m_snd_juke, m_snd_throw, m_snd_bang;
    ref_sound m_snd_tell, m_snd_last; // before a throw, before its last discharge

    // shield
    CShieldBox* m_box{};
    float m_shield_since{}, m_shield_until{}, m_shield_next{};
    u32 m_shield_n{};
    Fvector m_s{}, m_s_dir{}; // its middle, towards him
    Fvector2 m_s_wide{}, m_s_free{}; // to its left and right, m: now, and as the walls allow
    float m_s_ray{}, m_s_floor{};
    struct SThing
    {
        u16 id;
        u8 slot;
        float r;
        Fvector p, was; // now; its place a moment ago
    };
    xr_vector<SThing> m_things; // small things of the room in it
    CTelekinesis m_hands; // that holds them

    float m_aim_until{};

    float m_mine_next{}, m_pair_next{};
    bool m_pair_done{}, m_pair_now{}; // on this retreat; console
    Fvector m_him_was{};
    float m_him_speed{};

    // he hides: where, since when, last without a free line to him; until then a place is burnt
    Fvector m_camp{};
    float m_camp_since{}, m_unseen_at{-100.f}, m_camp_burnt{}, m_camp_next{};
    bool m_camp_now{}; // console

    // a piece torn out of the ground
    float m_clod_not{}; // no place for one until then
    SStone m_clod;
    CShellModel* m_clod_model{};
    u16 m_clod_bone{};
    bool m_clod_soft{};
    Fvector m_clod_at{}; // where it hovers
    float m_clod_floor{}, m_clod_len{};
    Fvector m_ahead{}; // the way from its core to his eyes, 1 long

    float m_last_since{};
    u16 m_last_killer{u16(-1)};
    bool m_last_done{};
    float m_boom_at{-100.f}, m_shown_at{-100.f}, m_hid_at{-100.f}; // its discharge; the core flashes: laid open, hidden again
    Fvector m_boom{};
    nlc_polter::SBurnt m_burnt;
    float m_fire_until{}, m_held{};
    // burning fuel of the flamethrower ( 6.5 )
    struct SFuel
    {
        float at, units;
    };
    xr_vector<SFuel> m_fuel;
    float m_fuel_debt{}, m_fuel_hot{}; // stones it still takes; they heat up fast until then
    float m_alight{}, m_alight_body{}; // since when it burns by itself, its body: s that are left
    float m_alight_owed{}, m_alight_next{};
    float m_smokes{}; // its fire has gone out: smoke until then
    u16 m_fuel_who{u16(-1)};
    void alight_frame(float now, float dt);
    void alight_out(LPCSTR why);
    bool m_dead{};

    u32 count(SStone::EState s) const;
    void place(SStone& S, const Fvector& p, const Fquaternion& q, float now, float len);
    void lose(SStone& S, const Fvector& v, float now);
    void lose_near(const Fvector& p, u32 n, float now, float push);
    void drop_all(float now, LPCSTR why);
    void interrupt(LPCSTR why, float now);
    void grow(u32 n, float now, LPCSTR why);
    void slide(const Fvector& at, float now);
    void core_hit(const Fvector& p, u16 shooter, float power, float now);
    void arm(); // the list for the bullets
    void walls(float dt);
    Fvector turned(const Fvector& v) const; // with the shell
    void guard(float now, float dt);
    void shell_pose(const SStone& S, float t, Fvector& p, Fquaternion& q) const;
    void shield_pose(const SStone& S, float t, Fvector& p, Fquaternion& q) const;
    void stones(float now, float dt);
    void fly(SStone& S, float now, float dt);
    Fvector slot_place(u8 slot) const;
    void shield_start(float now);
    void things_take(float now);
    void things_hold(float dt);
    void things_drop();
    void shield_frame(float now, float dt);
    void shield_end(float now, LPCSTR why, bool home = false); // home: what still stands flies back round the core
    float shield_gap(const Fvector& centre, const Fvector& dir) const; // m between him and its surface
    void arcs(float now);
    void ground_kind(); // of the stones, before the first one is there
    void mine_under(float now);
    void mine_pair(float now);
    void camper(float now);
    void clod_frame(float now, float dt);
    void last_starts(float now);
    void last_frame(float now);
    void boom(float now);
    void sound(nlc_snd::SSet& S, const Fvector& p, float vol, float pitch, float far_ = 40.f);
    void stone_fx(const Fvector& p, const Fvector& dir, bool metal = false) const;
    void dust(const Fvector& p, float size, float k) const;

public:
    explicit CPolterShell(CPoltergeist* object);
    ~CPolterShell();

    void load(LPCSTR section);
    void jerked(); // the sound of it
    void throw_sound();
    void reinit();
    void on_spawn();
    void on_destroy();
    void on_die();
    void save(NET_Packet& P) const;
    void load(IReader& P);

    bool on() const { return m_p.on; }
    u32 alive() const; // stones that protect it, shield included
    u32 full() const { return m_full; }

    void update(float now); // shedule_Update: what it decides
    void frame(float now, float dt);

    // hits. All on the main thread
    void bullet(u16 part, u16 shooter, u16 weapon, const Fvector& point, const Fvector& dir, float power, ALife::EHitType type);
    void blast(const Fvector& pos, float radius, bool rocket);
    bool takes(SHit& H); // of a hidden one. true: nothing of it is left for the body
    bool bare_hit(SHit& H); // the same for its body
    void fuel(float units, float strength, u16 who); // the flamethrower
    bool alight() const { return m_alight > 0.f; }
    bool last_blow(u16 killer); // true: it does not die yet
    void on_show();
    void on_hide();
    bool in_way(const Fvector& from, const Fvector& to, Fvector& at) const; // of a launcher round

    // exposed: its time is over. true: whole again
    bool rebuild(float now);
    void to_rebuild(float now); // console
    float share() const { return m_full && on() && !m_stones.empty() ? float(alive()) / float(m_full) : 1.f; } // of its whole shell
    bool returns() const; // the stones of its shield are on the way back
    bool regrows() const { return growing() || m_regrow; } // it stands bare
    bool growing() const { return m_grown_at > 0.f; }
    bool rooted() const { return growing() || m_last_since > 0.f; } // on foot it stands meanwhile
    void restore(LPCSTR why); // console: whole at once

    // its own stones as missiles
    bool can_throw() const;
    float throw_speed() const { return m_p.throw_speed; }
    bool throw_tell(float now, float tell, const Fvector& at);
    Fvector aims_from() const; // where that stone is
    bool clod_ready() const;
    float clod_tell() const { return m_p.clod_tell; }
    bool clod_starts(float now, const Fvector& at); // it comes out of the ground
    float throw_now(const Fvector& at); // s of flight, 0: it has none any more
    void throw_cancel();
    void open(float s, bool wide);

    // it gets out of his way
    const CPolterSlip& slip() const { return m_slip; }
    void zap_broken(u32 falls, float now);
    void zap_waited(float now); // fired at one who had hidden
    bool tight() const { return m_p.zap_tight; }
    void hopped(const Fvector& from, bool mine); // from: on the ground

    // shield and mines
    bool wants_shield(float now) const;
    bool shield_up() const { return m_shield_since > 0.f; }
    float back_speed() const; // m/s, with it before it
    void net_relcase(CObject* O) { m_hands.remove_links(O); }
    bool shield_pass(const Fvector& normal, float depth, bool actor) const; // the box lets it through
    bool mine_ready(float now) const; // under his feet

    void command(LPCSTR what, int n);
};

namespace nlc_polter
{
void shells_frame(float now, float dt);
void shells_clear();
void shell_bullet(u16 id, u16 part, u16 shooter, u16 weapon, const Fvector& point, const Fvector& dir, float power, ALife::EHitType type); // CBulletManager::CommitEvents
void blast(const Fvector& pos, float radius, bool rocket); // CExplosive::Explode
bool stone_in_way(const Fvector& from, const Fvector& to, Fvector& at); // CExplosiveRocket::UpdateCL
} // namespace nlc_polter
