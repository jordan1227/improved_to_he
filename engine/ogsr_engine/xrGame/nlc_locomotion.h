#pragma once

// NLC player locomotion (docs/LOCOMOTION_DESIGN.md): the speed target that CActor::g_cl_CheckControls computes from
// every writer (actor.ltx coefficients, params.script tiredness, speed_multiplier, leg health, flytrap) is followed by
// a commanded velocity: a critically damped spring (nlc_gunplay::spring_step) whose rate of change is capped by a
// drive / brake / turn acceleration that depends on the moving mass (body + carried kg + suit), stamina, the exo servo
// assist and a script drive bonus. The physics character gets the commanded velocity as its control vector.
// Also owns the diagonal strafe factor (design 3.2a). Config: gamedata/config/misc/nlc_locomotion.ltx.

class CActor;

// Factors of the speed target, filled by g_cl_CheckControls for the multiplier-chain readout (g_nlc_loco_debug 3).
struct SNlcSpeedChain
{
    float walk_accel{}; // CActor::m_fWalkAccel (params.script tiredness writes it)
    float gait_k{1.f}; // run/back/crouch/sprint/climb coefficients multiplied (current values)
    float gait_k_base{1.f}; // the same product from actor.ltx
    float strafe_k{1.f}; // strafe factor after the diagonal blend
    float load_k{}; // (mass + carry) / (mass + max carry)
    float load_speed_k{}; // max(load_k, 0.85)
    float speed_mult{1.f}; // speed_multiplier
    float legs_k{1.f}; // CActorBodyHealth::LegsSpeedK
    float field_k{1.f}; // flytrap
    float target{}; // resulting top speed, m/s (before hit_slowmo)
    bool valid{};
};

// Strafe factor for the key vector (kx, kz): with diag_exp > 0 only the sideways share gets the factor (lerp by the
// squared sideways share ^ (diag_exp / 2)); diag_exp <= 0 = the legacy whole-vector factor.
float nlc_loco_strafe_k(float strafe_coef, float kx, float kz);
// Weight w (0..1) of the strafe factor for a digital key state from mstate bits: 0 = no strafe key, 1 = strafe only,
// 0.5 ^ (diag_exp / 2) = a diagonal (fwd or back + strafe); legacy (diag_exp <= 0) gives 1 whenever a strafe key is held.
// The engine speed of that key state is the forward/back speed x lerp(1, strafe_coef, w) (nlc_gait nominal blend).
float nlc_loco_side_weight(u32 mstate);

// g_cl_CheckControls, after the local-to-world transform: shapes the world control vector (|accel| = 10 x m/s).
// keys: the player holds a move key this frame; flags from mstate_real.
void nlc_loco_shape(CActor* A, Fvector& accel_world, bool keys, u32 mstate_real, bool accelerated, float dt, const SNlcSpeedChain& chain);
void nlc_loco_reset();
void nlc_loco_reload();
bool nlc_loco_coasting(); // braking after the key release (no move keys, body still moving under control)

extern int g_nlc_loco; // console g_nlc_loco (saved): 0 = legacy (instant) speed changes
extern int g_nlc_loco_debug; // console g_nlc_loco_debug (not saved): 1 stat line, 2 + state changes, 3 + multiplier chain
extern float g_nlc_loco_assist; // level.nlc_set_actor_loco_assist: exo servo assist 0..1 (sivol_exo)
extern float g_nlc_loco_drive_k; // level.nlc_set_actor_loco_mod: drive multiplier 0.3..1.5 (energy drink, adrenaline)
