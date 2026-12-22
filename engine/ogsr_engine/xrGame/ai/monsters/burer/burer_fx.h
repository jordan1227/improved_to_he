#pragma once
// NLC: the burer's effects in one style (docs/BURER_REDESIGN.md 8.21, 8.22). A "field" is a small copy of the shield's
// sphere (particles_nlc_field.s: held things, the charge, the flying wave, a deflection), a "pulse" is a ring that runs out
// over the surfaces (particles_nlc_pulse.s: the wave's end, the close-range blast). Both are one still sprite; the
// particle's colour carries the state: r brightness, g radius, b squash (field), a heat (0 pale, 1 ember orange).
// Short effects are played here and outlive their burer; what follows a burer is in burer_nlc8.cpp.

class CParticlesObject;

namespace nlc_burer_fx
{
constexpr float field_radius_max = 2.f; // NLC_FIELD: g x 2 m
constexpr float pulse_radius_max = 10.f; // NLC_PULSE: g x 10 m
constexpr float front_grow = 4.f; // m of flight over which the front grows ( NLC_FRONT_GROW )

float daylight(); // 0 night .. 1 a clear noon, from the weather's ambient and sky light

CParticlesObject* create(LPCSTR particle, const Fvector& pos); // looped, the caller destroys it
void destroy(CParticlesObject*& ps);
void field(CParticlesObject* ps, const Fvector& pos, float radius, float squash, float heat, float bright);
// pass 9: the wave as one shape ( nlc_front.h ). life: 0 - 0.5 the charge, 0.5 - 1 the first front_grow metres of the flight
void front(CParticlesObject* ps, const Fvector& pos, const Fvector& dir, float life, float bright);
float front_size(float life); // 1 = full size, about 0.95 m to its border
float front_life(float life_at_release, float flown); // a charge cut short catches up on the way

// pass 15: a hit lights up the shield (nlc_hit_light.h). dir: from the shield's centre to the point of the hit
constexpr u32 hit_light_ms = 1100; // NLC_HIT_LIGHT_LIFE
void hit_light(CParticlesObject* ps, const Fvector& centre, const Fvector& dir, float age, float strain, float bright);

struct SPlay
{
    bool pulse{};
    LPCSTR particle{};
    Fvector pos{}; // world, or from the followed object's position
    Fvector vel{};
    u16 follow{u16(-1)};
    float r0{}, r1{};
    float heat0{}, heat1{};
    float squash{1.f};
    float bright{1.f};
    u32 ms{400};
    bool hold{}; // fades in and out at the ends only (console demo)
    bool blast{}; // pulse: runs out like a shock wave, 0.7 of the way in the first third
    u32 delay{}; // ms before it shows
    bool ripple{}; // rings of bent air from a hit (nlc_ripple.h): r1 is its size, the shader draws it from the age
    // the wave, for the console: charged for charge ms, then it flies along dir at vel for the rest of ms
    bool front{};
    bool shield{}, light{}; // console: the shield itself (r1, heat0 = wear), the light of a hit on it (dir)
    Fvector dir{};
    u32 charge{};
};
void play(const SPlay& p);

// pass 19: the wave went by close to the actor: his view is jolted and comes back, the mouse and the ears take a moment
struct SNearMiss
{
    float radius{}; // m, 0 = off
    float full{1.f}; // m, full strength up to here
    float jolt{}, shake{}; // degrees
    u32 ms{700};
    float look{1.f}; // the mouse at full strength, and the dull world: share of the blast hit's
    u32 hold{300}, recover{1200};
    float dull{}, dull_gain{1.f}, dull_hf{1.f};
    float wall_k{}; // it burst on the wall he is behind
    ref_sound snd;

    void load(LPCSTR section);
    float strength(float dist) const;
};
void near_miss(const SNearMiss& cfg, float k, const Fvector& at, bool passed); // at: where it was closest; passed: with the sound

void on_frame(); // CLevel::OnFrame
void clear(); // CLevel::~CLevel

// console: fl level.nlc_burer_fx("deflect" | "blast" | "aoe" | "tele" | "ripple" | "light", metres ahead; "near", metres to the side)
void demo(LPCSTR what, float dist);
} // namespace nlc_burer_fx
