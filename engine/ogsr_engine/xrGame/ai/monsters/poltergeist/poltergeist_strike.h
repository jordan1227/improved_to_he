#pragma once
// NLC: the zap of an electric poltergeist and the heat of a fire one ( docs/POLTERGEIST_DESIGN.md 2a ). Keys nlc_zap_*, nlc_heat_* in m_poltergeist.ltx.
// What a zap does to the devices, the battery and the player's step: sivol_polter_zap.script, which sees its hit first.
#include "../../../../xr_3da/nlc_fx.h"
#include "../../../nlc_sounds.h"

class CPoltergeist;
struct SHit;

class CPolterStrike
{
    struct SZap
    {
        float power{}, reach{}, full{}, far_k{}; // power 0: none
        Fvector2 charge{}, pause{}; // s
        bool grenade{}; // one near the core while it charges goes off
        float grenade_radius{}, grenade_from{};
        bool open{}; // its stones open to him while it charges
        Fvector2 hold{}; // s it keeps its full charge while he hides, 0: not; s he must be seen then
        Fvector2 spot{}; // he does not come out: share of the zap where it last saw him, 0: the charge is lost; m round it
        u32 breaks{}, falls{}; // so many hits on the open core break it off; stones that fall then
    } m_zap;
    struct SHeat
    {
        float power{}, reach{}, full{}, near_{}, build{1.f};
    } m_heat;

    CPoltergeist* m_object;
    ref_sound m_snd_charge, m_snd_hold, m_burn[3];
    nlc_snd::SSet m_snd_zap;

    enum EState : u8
    {
        eIdle,
        eCharge,
        eFlash
    } m_state{eIdle};
    u32 m_hits{}; // on its core, of this charge
    float m_hit_at{};
    float m_since{}, m_length{}, m_next{}, m_next_look{}, m_next_shape{}, m_held{};
    bool m_waited{}; // he hid from the full charge
    float m_seen_at{}; // since then, 0: he hides
    bool m_hit{}; // the last arc found him
    Fvector m_spot{}, m_edge{}; // where it saw him last, what is beside it
    float m_next_spot{}, m_feel_at{};
    bool m_feels{}, m_at_spot{}; // thin arcs feel along it; the last arc went there
    Fvector m_to{}; // the end of an arc that did not
    xr_vector<SNlcFxRibbon> m_arcs; // kept between two shapes

    float m_warm{}; // 0 .. 1, builds up
    bool m_warm_free{};
    float m_next_burn{};

    bool able() const;
    void zap_start(float now, float dist);
    void zap_fire(float now, float dist, const Fvector& to);
    void spot_fire(float now);
    void find_edge(const Fvector& him);
    void zap_end();
    void quiet(); // its charge is not heard any more
    void core_look(const Fvector& core, float now, float k) const;
    bool zap_grenade(float now);
    void shape(float now);

public:
    explicit CPolterStrike(CPoltergeist* object);
    ~CPolterStrike();

    void load(LPCSTR section, bool fire);
    void on_spawn();
    void on_destroy();

    bool charging() const { return m_state == eCharge; }
    float charge_k() const { return m_state == eCharge ? std::clamp((Device.fTimeGlobal - m_since) / std::max(m_length, 0.1f), 0.f, 1.f) : 0.f; }
    bool zaps() const { return m_state != eIdle; }
    void zap_drop(LPCSTR why); // the charge is lost
    bool opens() const { return m_zap.open && m_state != eIdle; } // its stones stand still, away from its front
    void core_hit(float now); // by a bullet
    void do_zap(); // console
    void hold_command(int n);
    void spot_command(int n);
    bool zap_ready(float dist) const; // it could start one now
    void zap_update(float now);
    float heat_update(float now, float dt); // raw burn a second at the player
    u16 id() const;
};

namespace nlc_polter
{
extern u32 g_quality; // console nlc_polter_quality, menu: 0 low, 1 medium, 2 high. Only the lights, never a warning, a hit or a body
void set_light(ref_light& L, const Fvector& p, float range, const Fvector& color, float eye, bool shadows = true); // makes it, one with shadows on high
void light_off(ref_light& L);
bool zap_lit(); // the light of a zap is on: on low the only one
void on_frame(); // CLevel::OnFrame, after the objects. Empties nlc_fx() first: whoever else adds to it comes later
float charge(); // 0 .. 1, how far a zap at the player is charged, less from afar: his devices feel it coming
void clear(); // level change and quick load
void push_him(const Fvector& dir, float speed, float up); // in the next frame: a hit in the same one would stop it
void shock(CPoltergeist* object, const Fvector& from, float power); // hits the player, whatever he wears does its part
struct SBurnt // what fire may still take of a body: it is the time in the flame that counts, a flamethrower lands hundreds of drops a second
{
    float rate{}, left{}, at{}; // health a second
    bool takes(CPoltergeist* object, SHit& H, float now); // true: nothing is left of this one
};
void open_hurts(CPoltergeist* object, float share); // fire has laid it open: so much of its full health, never the last of it
void thrown_frame(float now); // poltergeist_telekinesis.cpp: the things in flight
void thrown_clear();
void burn(CPoltergeist* object, const Fvector& from, float power); // the same with fire, divided over the body by nlc_fire_hit_profile
} // namespace nlc_polter
