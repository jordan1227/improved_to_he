#pragma once

// NLC gait clock (docs/GAIT_CLOCK_DESIGN.md): one stride phase for the player, driven by the real horizontal speed
// and the movement state. It fires the actor's step events (sound, AI range, ripple, particles, on_footstep), drives
// the camera headbob, and locks the playback of the hidden actor legs clip and of the visible-body puppet's clip to
// the same phase. Config: gamedata/config/misc/nlc_gait.ltx (g_nlc_gait_reload re-reads it while the game runs).

class CActor;
class CObject;
class IKinematicsAnimated;
struct MotionID;

namespace nlc_gait
{
enum EGait : u8
{
    gStand,
    gWalk,
    gRun,
    gSprint,
    gCrouchWalk,
    gCrouchRun,
    gClimb,
    gAir,
    gCount
};

enum EDir : u8
{
    dFwd,
    dBack,
    dSide
};

struct SState
{
    float phase{}; // 0..1: left contact at 0, right contact at right_contact
    float rate{}; // stride cycles per second
    float v{}; // smoothed horizontal speed, m/s
    float right_contact{0.5f};
    float bob_r{0.5f}; // pass 4 (design 13.2, 13.5): right_contact smoothed, for the bob shape only (no jump on a clip change)
    float gait_w{}; // pass 4: smoothed gait weight for the bob amplitude: 0 walk, 1 run, 2 sprint
    float crouch_w{}; // pass 4: smoothed crouch weight 0..1
    float land_y{}; // pass 4 (design 13.3): camera landing dip, m (negative = down), springs back to 0
    float limp{}; // 0..1, smoothed
    s8 limp_side{-1}; // -1 none (both legs), 0 left, 1 right
    EGait gait{gStand};
    EGait last_ground_gait{gRun}; // for the bob amplitude while in the air
    EDir dir{dFwd};
    float side_w{}; // strafe weight of the keys (nlc_loco_side_weight): a diagonal blends forward / back with side
    bool diag{}; // side_w > 0 with forward or back held (pass 3, design 12.2 F, docs/LOCOMOTION_DESIGN.md 9.1)
    bool coasting{}; // no move keys, the body still sliding to rest (locomotion braking): counts as the last gait
    float speed_k{1.f}; // cadence factor: (v / nominal)^k_rate clamped, with the limp (HUD moving clips follow it)
    float exh{}; // exhaustion 0..1 (stamina below exh_begin), smoothed
    bool moving{}; // walking on the ground (after the still filter)
    bool settling{}; // stopped: finishing the stride to the next contact
    bool owns_steps{}; // the clock fires the actor's steps this frame
};

struct SBobConfig
{
    float amp_walk{0.005f};
    float amp_run{0.0075f};
    float amp_sprint{0.009f};
    float crouch_k{0.75f};
    float k_amp{0.5f};
    float amp_min{0.6f};
    float amp_max{1.3f};
    float limp_dip_k{0.4f};
    float limp_roll_k{0.25f};
    // pass 3 (design 12.2 E): exhaustion
    float exh_begin{0.35f}; // stamina where it starts ...
    float exh_full{0.1f}; // ... and is full
    float exh_amp_k{0.3f}; // bob amplitude + this share at full exhaustion
    float exh_smooth{1.f}; // s
    float exh_breath_k{0.35f}; // camera pitch share of the hands' breathing clip at full exhaustion, standing
    shared_str exh_breath_anm; // that clip (sivol_weapon_inertia.script plays it on the hands)
    // pass 3 (design 12.2 B): HUD moving / sprint clips follow the cadence
    float hud_k_min{0.6f};
    float hud_k_max{1.4f};
    float hud_k_smooth{0.2f}; // s
    // pass 4 (design 13.2, 13.3)
    float bob_r_smooth{0.25f}; // s, the bob's half-stride split follows the clip's
    float bob_amp_smooth{0.15f}; // s, the bob's gait amplitude blend
    float land_v0{2.f}; // m/s fall speed with no dip ...
    float land_v1{8.f}; // ... and the full dip
    float land_depth{0.05f}; // m
    float land_pitch{0.03f}; // rad at the full depth
    float land_omega{14.f};
    float land_zeta{0.8f};
    float land_crouch_k{0.6f}; // the weapon has its own landing kick (nlc_gunplay, CHudItem): camera only
};

// one bob sample on the clock (camera and weapon): height 0..1 (0 at each contact), sway -1..1 (+1 left contact),
// both with the limp dip / lean already applied (limp_k = the caller's limp strength share)
struct SBobShape
{
    EGait gait{gWalk}; // ground gait (or the last one)
    float gait_w{}; // smoothed 0 walk .. 1 run .. 2 sprint (pass 4: amplitude blend, no switch on a gait change)
    float crouch_w{}; // smoothed 0..1
    float height{};
    float sway{};
    float speed_k{1.f}; // amplitude factor: (v / nominal)^k_amp clamped
    float exh_k{1.f}; // 1 + exh_amp_k x exhaustion
    bool crouch{};
};

const SState& state();
const SBobConfig& bob_config();
bool enabled(); // console switch and config switch
float speed_ratio(); // v / nominal speed of the current (or last ground) gait, 1 when unknown
void bob_shape(SBobShape& out, float limp_k);
bool hud_moving(); // the HUD's moving clips / layers may play: false only while blocked (keys held, no motion: a wall)
float hud_move_k(); // speed factor for the HUD's moving / sprint loops, 1 while not moving or the clock is off
} // namespace nlc_gait

void nlc_gait_update(CActor* actor, float dt); // CActor::UpdateCL, before CStepManager::update
void nlc_gait_reset();
void nlc_gait_reload();
bool nlc_gait_owns_steps(const CObject* o); // step_manager.cpp: the clock fires this object's steps
MotionID nlc_gait_actor_clip(IKinematicsAnimated* K, LPCSTR name); // ActorAnimation.cpp: [nlc_gait_actor_legs] override
int nlc_gait_class(); // script: current gait (EGait), -1 while the clock is off
bool nlc_gait_moving();
float nlc_gait_hud_k(); // script: the HUD moving-clip speed factor (pass 3), also the engine-support probe

extern int g_nlc_gait_clock;
extern int g_nlc_gait_debug;
extern float g_nlc_cam_bob_k;
extern float g_nlc_cam_bob_limp_k;
extern float g_nlc_snd_steps_k; // console snd_steps_k (saved): the player's own step volume, NPC hearing unchanged (pass 3)
