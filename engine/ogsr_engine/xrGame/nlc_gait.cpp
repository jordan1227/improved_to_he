#include "stdafx.h"
#include "nlc_gait.h"

#include "Actor.h"
#include "actor_defs.h"
#include "ActorCondition.h"
#include "nlc_body_health.h"
#include "nlc_locomotion.h"
#include "nlc_gunplay.h" // pass 4: spring_step for the landing dip // pass 3: brake coast and diagonal weight (docs/LOCOMOTION_DESIGN.md 9.1)
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "Level.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"
#include "../xr_3da/motion.h"
#include "../xr_3da/SkeletonMotions.h"

// docs/GAIT_CLOCK_DESIGN.md. All tunables live in gamedata/config/misc/nlc_gait.ltx.

int g_nlc_gait_clock = 1; // console g_nlc_gait_clock (saved): 0 = the legacy timers everywhere
int g_nlc_gait_debug = 0; // console g_nlc_gait_debug (not saved): 1 = stat line in the log, 2 = also foot minima and steps
float g_nlc_cam_bob_k = 1.f; // console cam_bob_k (saved): headbob strength
float g_nlc_cam_bob_limp_k = 1.f; // console cam_bob_limp_k (saved): extra limp dip / lean
float g_nlc_snd_steps_k = 1.f; // console snd_steps_k (saved): the player's own step volume (docs/GAIT_CLOCK_DESIGN.md 12.2 D)

CObject* nlc_visible_body_object(); // HUDManager.cpp: the visible-body puppet while it is shown, else nullptr

using namespace ACTOR_DEFS;

namespace nlc_gait
{
namespace
{
constexpr LPCSTR CFG_FILE = "misc\\nlc_gait.ltx";
constexpr LPCSTR SECT_GAIT = "nlc_gait";
constexpr LPCSTR SECT_BOB = "nlc_gait_bob";
constexpr LPCSTR SECT_PUPPET = "nlc_gait_puppet_contacts";
constexpr LPCSTR SECT_ACTOR_LEGS = "nlc_gait_actor_legs";

struct SConfig
{
    bool enabled{true};
    float still_speed{0.15f};
    float still_hold_ms{150.f};
    float v_smooth{0.1f};
    float k_rate{0.5f};
    float rate_min{0.7f};
    float rate_max{1.3f};
    // cycles per second at the nominal speed, [gait][dir]
    float f_nom[gCount][3]{};
    // nominal speed, m/s, per gait; back / side scale it
    float v_nom[gCount]{};
    float v_back_k{0.7f};
    float v_side_k{0.85f};
    float blend_scale_min{0.5f};
    float blend_scale_max{1.6f};
    float puppet_blend_scale_max{1.8f};
    float correct_rate{12.f}; // 1/s, how fast a locked clip is pulled onto the clock phase
    float max_advance{0.4f}; // largest phase step per frame (keeps one contact per foot per frame)
    float limp_rate_k{0.9f};
    float limp_shift{0.06f};
    float limp_inj1{0.5f};
    float limp_inj2{1.f};
    float limp_splint{0.6f};
    float limp_exhaust{0.4f};
    float limp_side_eps{0.05f};
    float limp_smooth{0.5f};
    float coast_ms{800.f}; // pass 3: guard on the locomotion brake (nlc_loco_coasting) after the last move
    float r_min{0.42f}; // pass 4 (design 13.1): the right contact's share of the stride, clamped (no double step) ...
    float r_max{0.58f};
    float settle_rate{2.f}; // pass 4 (design 13.6): strides/s at least while finishing the stride on a stop

    struct SContact
    {
        shared_str clip;
        float left, right;
    };
    xr_vector<SContact> puppet;
};

SConfig cfg;
SBobConfig bob;
SState S;
u32 cfg_generation = 1;

float still_ms = 0.f;
float rest_ms = 1000.f; // time since the stride came to rest
u16 puppet_id = u16(-1);
float last_power[2]{0.2f, 0.2f};
float last_r0 = 0.5f;
u32 dbg_next_log = 0;
float since_move_ms = 1e6f; // pass 3: time since the last frame with move keys on the ground
Fvector land_x{}, land_vv{}; // pass 4 (13.3): landing spring (x only)
u32 land_seen = 0;

struct SLockTrack
{
    MotionID motion{};
    const CBlend* blend{};
    float last_frac{-1.f};
    float min_y[2]{};
    float min_frac[2]{};
    float scale{1.f};
    bool clamped{};
};
SLockTrack actor_lock, puppet_lock;

// puppet contact table resolved for the puppet's current visual
const IRenderVisual* puppet_visual = nullptr;
u32 puppet_generation = 0;
struct SPuppetClip
{
    MotionID motion;
    float left, right;
};
xr_vector<SPuppetClip> puppet_clips;

float read_f(CInifile* ini, LPCSTR sect, LPCSTR key, float def) { return (ini && ini->line_exist(sect, key)) ? ini->r_float(sect, key) : def; }

void load(CInifile* ini)
{
    SConfig c;
    // defaults from the design (puppet clip rates, section 1.2)
    c.f_nom[gWalk][dFwd] = 0.75f;
    c.f_nom[gWalk][dBack] = 0.75f;
    c.f_nom[gWalk][dSide] = 1.03f;
    c.f_nom[gRun][dFwd] = 1.25f;
    c.f_nom[gRun][dBack] = 1.15f;
    c.f_nom[gRun][dSide] = 1.03f;
    c.f_nom[gSprint][dFwd] = c.f_nom[gSprint][dBack] = c.f_nom[gSprint][dSide] = 1.5f;
    c.f_nom[gCrouchWalk][dFwd] = c.f_nom[gCrouchWalk][dBack] = 0.55f;
    c.f_nom[gCrouchWalk][dSide] = 0.77f;
    c.f_nom[gCrouchRun][dFwd] = c.f_nom[gCrouchRun][dBack] = c.f_nom[gCrouchRun][dSide] = 0.9f;
    c.v_nom[gWalk] = 1.5f;
    c.v_nom[gRun] = 3.5f;
    c.v_nom[gSprint] = 5.f;
    c.v_nom[gCrouchWalk] = 0.8f;
    c.v_nom[gCrouchRun] = 1.6f;

    if (ini && ini->section_exist(SECT_GAIT))
    {
        c.enabled = ini->line_exist(SECT_GAIT, "enabled") ? !!ini->r_bool(SECT_GAIT, "enabled") : true;
        c.still_speed = read_f(ini, SECT_GAIT, "still_speed", c.still_speed);
        c.still_hold_ms = read_f(ini, SECT_GAIT, "still_hold_ms", c.still_hold_ms);
        c.v_smooth = read_f(ini, SECT_GAIT, "v_smooth", c.v_smooth);
        c.k_rate = read_f(ini, SECT_GAIT, "k_rate", c.k_rate);
        c.rate_min = read_f(ini, SECT_GAIT, "rate_min", c.rate_min);
        c.rate_max = read_f(ini, SECT_GAIT, "rate_max", c.rate_max);
        c.f_nom[gWalk][dFwd] = read_f(ini, SECT_GAIT, "f_walk", c.f_nom[gWalk][dFwd]);
        c.f_nom[gWalk][dBack] = read_f(ini, SECT_GAIT, "f_walk_back", c.f_nom[gWalk][dBack]);
        c.f_nom[gWalk][dSide] = read_f(ini, SECT_GAIT, "f_walk_side", c.f_nom[gWalk][dSide]);
        c.f_nom[gRun][dFwd] = read_f(ini, SECT_GAIT, "f_run", c.f_nom[gRun][dFwd]);
        c.f_nom[gRun][dBack] = read_f(ini, SECT_GAIT, "f_run_back", c.f_nom[gRun][dBack]);
        c.f_nom[gRun][dSide] = read_f(ini, SECT_GAIT, "f_run_side", c.f_nom[gRun][dSide]);
        c.f_nom[gSprint][dFwd] = read_f(ini, SECT_GAIT, "f_sprint", c.f_nom[gSprint][dFwd]);
        c.f_nom[gSprint][dBack] = c.f_nom[gSprint][dFwd];
        c.f_nom[gSprint][dSide] = read_f(ini, SECT_GAIT, "f_sprint_side", c.f_nom[gSprint][dFwd]);
        c.f_nom[gCrouchWalk][dFwd] = read_f(ini, SECT_GAIT, "f_crouch_walk", c.f_nom[gCrouchWalk][dFwd]);
        c.f_nom[gCrouchWalk][dBack] = read_f(ini, SECT_GAIT, "f_crouch_walk_back", c.f_nom[gCrouchWalk][dFwd]);
        c.f_nom[gCrouchWalk][dSide] = read_f(ini, SECT_GAIT, "f_crouch_walk_side", c.f_nom[gCrouchWalk][dSide]);
        c.f_nom[gCrouchRun][dFwd] = read_f(ini, SECT_GAIT, "f_crouch_run", c.f_nom[gCrouchRun][dFwd]);
        c.f_nom[gCrouchRun][dBack] = read_f(ini, SECT_GAIT, "f_crouch_run_back", c.f_nom[gCrouchRun][dFwd]);
        c.f_nom[gCrouchRun][dSide] = read_f(ini, SECT_GAIT, "f_crouch_run_side", c.f_nom[gCrouchRun][dFwd]);
        c.v_nom[gWalk] = read_f(ini, SECT_GAIT, "v_walk", c.v_nom[gWalk]);
        c.v_nom[gRun] = read_f(ini, SECT_GAIT, "v_run", c.v_nom[gRun]);
        c.v_nom[gSprint] = read_f(ini, SECT_GAIT, "v_sprint", c.v_nom[gSprint]);
        c.v_nom[gCrouchWalk] = read_f(ini, SECT_GAIT, "v_crouch_walk", c.v_nom[gCrouchWalk]);
        c.v_nom[gCrouchRun] = read_f(ini, SECT_GAIT, "v_crouch_run", c.v_nom[gCrouchRun]);
        c.v_back_k = read_f(ini, SECT_GAIT, "v_back_k", c.v_back_k);
        c.v_side_k = read_f(ini, SECT_GAIT, "v_side_k", c.v_side_k);
        c.blend_scale_min = read_f(ini, SECT_GAIT, "blend_scale_min", c.blend_scale_min);
        c.blend_scale_max = read_f(ini, SECT_GAIT, "blend_scale_max", c.blend_scale_max);
        c.puppet_blend_scale_max = read_f(ini, SECT_GAIT, "puppet_blend_scale_max", c.puppet_blend_scale_max);
        c.correct_rate = read_f(ini, SECT_GAIT, "correct_rate", c.correct_rate);
        c.max_advance = read_f(ini, SECT_GAIT, "max_advance", c.max_advance);
        c.limp_rate_k = read_f(ini, SECT_GAIT, "limp_rate_k", c.limp_rate_k);
        c.limp_shift = read_f(ini, SECT_GAIT, "limp_shift", c.limp_shift);
        c.limp_inj1 = read_f(ini, SECT_GAIT, "limp_inj1", c.limp_inj1);
        c.limp_inj2 = read_f(ini, SECT_GAIT, "limp_inj2", c.limp_inj2);
        c.limp_splint = read_f(ini, SECT_GAIT, "limp_splint", c.limp_splint);
        c.limp_exhaust = read_f(ini, SECT_GAIT, "limp_exhaust", c.limp_exhaust);
        c.limp_side_eps = read_f(ini, SECT_GAIT, "limp_side_eps", c.limp_side_eps);
        c.limp_smooth = read_f(ini, SECT_GAIT, "limp_smooth", c.limp_smooth);
        c.coast_ms = read_f(ini, SECT_GAIT, "coast_ms", c.coast_ms);
        c.r_min = read_f(ini, SECT_GAIT, "r_min", c.r_min);
        c.r_max = read_f(ini, SECT_GAIT, "r_max", c.r_max);
        c.settle_rate = read_f(ini, SECT_GAIT, "settle_rate", c.settle_rate);
    }
    else
        Msg("! [nlc_gait] section [%s] not found, built-in defaults", SECT_GAIT);

    for (int g = 0; g < gCount; ++g)
    {
        if (c.v_nom[g] < 0.05f)
            c.v_nom[g] = 0.05f;
        for (int d = 0; d < 3; ++d)
            if (c.f_nom[g][d] < 0.05f)
                c.f_nom[g][d] = 0.05f; // also gives stand / climb / air a harmless rate
    }
    c.v_back_k = std::max(c.v_back_k, 0.05f);
    c.v_side_k = std::max(c.v_side_k, 0.05f);
    c.rate_min = std::max(c.rate_min, 0.05f);
    c.blend_scale_min = std::max(c.blend_scale_min, 0.05f);
    c.blend_scale_max = std::max(c.blend_scale_max, c.blend_scale_min);
    c.puppet_blend_scale_max = std::max(c.puppet_blend_scale_max, c.blend_scale_min);
    c.limp_rate_k = std::clamp(c.limp_rate_k, 0.3f, 1.f);
    c.r_min = std::clamp(c.r_min, 0.3f, 0.5f);
    c.r_max = std::clamp(c.r_max, 0.5f, 0.7f);
    c.settle_rate = std::max(c.settle_rate, 0.1f);
    clamp(c.max_advance, 0.05f, 0.45f);
    if (c.rate_min > c.rate_max)
        std::swap(c.rate_min, c.rate_max);

    if (ini && ini->section_exist(SECT_PUPPET))
    {
        CInifile::Sect& sect = ini->r_section(SECT_PUPPET);
        for (const auto& item : sect.Ordered_Data)
        {
            float l = 0.f, r = 0.5f;
            if (item.second.size() && sscanf(item.second.c_str(), "%f,%f", &l, &r) == 2)
                c.puppet.push_back({item.first, l - floorf(l), r - floorf(r)});
            else
                Msg("! [nlc_gait] [%s] %s: expected 'left, right'", SECT_PUPPET, item.first.c_str());
        }
    }

    SBobConfig b;
    if (ini && ini->section_exist(SECT_BOB))
    {
        b.amp_walk = read_f(ini, SECT_BOB, "amp_walk", b.amp_walk);
        b.amp_run = read_f(ini, SECT_BOB, "amp_run", b.amp_run);
        b.amp_sprint = read_f(ini, SECT_BOB, "amp_sprint", b.amp_sprint);
        b.crouch_k = read_f(ini, SECT_BOB, "crouch_k", b.crouch_k);
        b.k_amp = read_f(ini, SECT_BOB, "k_amp", b.k_amp);
        b.amp_min = read_f(ini, SECT_BOB, "amp_min", b.amp_min);
        b.amp_max = read_f(ini, SECT_BOB, "amp_max", b.amp_max);
        b.limp_dip_k = read_f(ini, SECT_BOB, "limp_dip_k", b.limp_dip_k);
        b.limp_roll_k = read_f(ini, SECT_BOB, "limp_roll_k", b.limp_roll_k);
        b.exh_begin = read_f(ini, SECT_BOB, "exh_begin", b.exh_begin);
        b.exh_full = read_f(ini, SECT_BOB, "exh_full", b.exh_full);
        b.exh_amp_k = read_f(ini, SECT_BOB, "exh_amp_k", b.exh_amp_k);
        b.exh_smooth = read_f(ini, SECT_BOB, "exh_smooth", b.exh_smooth);
        b.exh_breath_k = read_f(ini, SECT_BOB, "exh_breath_k", b.exh_breath_k);
        if (ini->line_exist(SECT_BOB, "exh_breath_anm"))
            b.exh_breath_anm = ini->r_string(SECT_BOB, "exh_breath_anm");
        b.hud_k_min = read_f(ini, SECT_BOB, "hud_k_min", b.hud_k_min);
        b.hud_k_max = read_f(ini, SECT_BOB, "hud_k_max", b.hud_k_max);
        b.hud_k_smooth = read_f(ini, SECT_BOB, "hud_k_smooth", b.hud_k_smooth);
        b.bob_r_smooth = read_f(ini, SECT_BOB, "bob_r_smooth", b.bob_r_smooth);
        b.bob_amp_smooth = read_f(ini, SECT_BOB, "bob_amp_smooth", b.bob_amp_smooth);
        b.land_v0 = read_f(ini, SECT_BOB, "land_v0", b.land_v0);
        b.land_v1 = read_f(ini, SECT_BOB, "land_v1", b.land_v1);
        b.land_depth = read_f(ini, SECT_BOB, "land_depth", b.land_depth);
        b.land_pitch = read_f(ini, SECT_BOB, "land_pitch", b.land_pitch);
        b.land_omega = read_f(ini, SECT_BOB, "land_omega", b.land_omega);
        b.land_zeta = read_f(ini, SECT_BOB, "land_zeta", b.land_zeta);
        b.land_crouch_k = read_f(ini, SECT_BOB, "land_crouch_k", b.land_crouch_k);
    }
    if (b.exh_begin <= b.exh_full + 0.01f)
        b.exh_begin = b.exh_full + 0.01f;
    b.hud_k_min = std::clamp(b.hud_k_min, 0.2f, 1.f);
    if (b.land_v1 <= b.land_v0 + 0.1f)
        b.land_v1 = b.land_v0 + 0.1f;
    b.land_depth = std::clamp(b.land_depth, 0.f, 0.3f);
    b.land_omega = std::clamp(b.land_omega, 1.f, 60.f);
    b.land_zeta = std::clamp(b.land_zeta, 0.2f, 2.f);
    b.hud_k_max = std::clamp(b.hud_k_max, 1.f, 3.f);

    cfg = std::move(c);
    bob = b;
    ++cfg_generation;
}

bool loaded = false;
void ensure_loaded()
{
    if (loaded)
        return;
    loaded = true;
    load(pSettings);
}

bool is_ground(EGait g) { return g >= gWalk && g <= gCrouchRun; }

float frac(float x) { return x - floorf(x); }

LPCSTR gait_name(EGait g)
{
    constexpr LPCSTR names[gCount]{"stand", "walk", "run", "sprint", "crouch_walk", "crouch_run", "climb", "air"};
    return g < gCount ? names[g] : "?";
}

// a diagonal (w = nlc_loco_side_weight > 0 with forward / back): the engine's lerp(1, strafe_coef, w) (LOCOMOTION 9.1)
float nominal_speed(EGait g, EDir d, float w = 0.f)
{
    const float v = cfg.v_nom[g < gCount ? g : gRun];
    if (d == dSide)
        return v * cfg.v_side_k;
    const float vd = d == dBack ? v * cfg.v_back_k : v;
    return w > 0.f ? vd * (1.f + (cfg.v_side_k - 1.f) * w) : vd;
}

float nominal_rate(EGait g, EDir d, float w)
{
    const EGait gg = g < gCount ? g : gRun;
    if (d == dSide || w <= 0.f)
        return cfg.f_nom[gg][d];
    return cfg.f_nom[gg][d] + (cfg.f_nom[gg][dSide] - cfg.f_nom[gg][d]) * w;
}

void update_limp(CActor* A, float dt)
{
    float target = 0.f;
    s8 side = -1;
    CActorCondition& cond = A->conditions();
    CActorBodyHealth& body = cond.body();
    if (body.Enabled())
    {
        // the legs share one injury level (CActorBodyHealth::Injury); the side is the leg with less health
        const u8 inj = body.Injury(body_part::left_leg);
        const float lvl = inj == 1 ? cfg.limp_inj1 : (inj == 2 ? cfg.limp_inj2 : (inj >= 3 ? cfg.limp_splint : 0.f));
        if (lvl > 0.f)
        {
            target = lvl;
            const float hl = body.PartHealth(body_part::left_leg);
            const float hr = body.PartHealth(body_part::right_leg);
            if (_abs(hl - hr) > cfg.limp_side_eps)
                side = hl < hr ? 0 : 1;
        }
    }
    if (cond.IsLimping())
        target = std::max(target, cfg.limp_exhaust);
    S.limp += (target - S.limp) * std::min(1.f, dt / std::max(cfg.limp_smooth, 0.01f));
    if (S.limp < 0.005f)
        S.limp = 0.f;
    S.limp_side = side;
}

// pull a playing cycle onto the clock: speed from the rate, phase corrected toward (phase + left contact)
void lock_blend(IKinematicsAnimated* K, CBlend* B, float left_contact, float scale_min, float scale_max, float dt, SLockTrack& track)
{
    CMotionDef* md = K->LL_GetMotionDef(B->motionID);
    if (!md || (md->flags & esmFX))
        return;
    // one cycle of the blend as the engine loops it (CBlend::loop_length: an open loop plays through its last key, a
    // closed one wraps on it); speed, target and wrap all use it, so the lock never fights the engine's wrap
    const float T = B->loop_length();
    if (T < 0.05f)
        return;
    float authored = md->Speed();
    if (authored <= 0.f)
        authored = 1.f;

    float scale = S.rate * T / authored;
    track.clamped = scale < scale_min || scale > scale_max;
    clamp(scale, scale_min, scale_max);
    track.scale = scale;
    B->speed = authored * scale;

    const bool changed = track.blend != B || !(track.motion == B->motionID);
    track.blend = B;
    track.motion = B->motionID;
    if (track.clamped && !changed)
        return;

    const float target = frac(S.phase + left_contact) * T;
    float err = target - B->timeCurrent;
    if (err > T * 0.5f)
        err -= T;
    else if (err < -T * 0.5f)
        err += T;
    float t;
    if (changed)
    {
        t = target; // a new clip starts on the beat (the clip switch is a pop anyway)
        if (g_nlc_gait_debug >= 2)
        {
            const auto name = K->LL_MotionDefName_dbg(B->motionID);
            Msg("[nlc_gait] clip start %s: %.2f -> %.2f (%s loop, scale %.2f%s)", name.first ? name.first : "?", B->timeCurrent / T, target / T,
                B->nlc_open_loop ? "open" : "closed", scale, track.clamped ? ", clamped" : "");
        }
    }
    else if (_abs(err) > T * 0.02f)
        t = B->timeCurrent + err * (1.f - expf(-cfg.correct_rate * dt));
    else
        return;
    if (t < 0.f)
        t += T;
    if (t >= T)
        t -= T;
    B->timeCurrent = std::clamp(t, 0.f, T);
}

// g_nlc_gait_debug 2: the clip fraction at which each foot is lowest, per cycle of a locked clip
void track_feet(CStepManager* sm, const CObject* obj, IKinematicsAnimated* K, const CBlend* B, SLockTrack& track, LPCSTR who)
{
    if (g_nlc_gait_debug < 2 || !sm || !B || B->loop_length() < 0.05f)
        return;
    const float f = B->timeCurrent / B->loop_length();
    if (track.last_frac >= 0.f && f < track.last_frac - 0.5f)
    {
        const auto name = K->LL_MotionDefName_dbg(B->motionID);
        Msg("[nlc_gait] %s %s: foot minimum L at %.2f, R at %.2f (scale %.2f%s)", who, name.first ? name.first : "?", track.min_frac[0], track.min_frac[1],
            track.scale, track.clamped ? ", clamped" : "");
        track.min_y[0] = track.min_y[1] = flt_max;
    }
    if (track.last_frac < 0.f)
        track.min_y[0] = track.min_y[1] = flt_max;
    track.last_frac = f;
    for (u32 leg = 0; leg < 2; ++leg)
    {
        Fvector p;
        if (!sm->nlc_foot_position(leg, p))
            continue;
        const float y = p.y - obj->Position().y;
        if (y < track.min_y[leg])
        {
            track.min_y[leg] = y;
            track.min_frac[leg] = f;
        }
    }
}

void resolve_puppet_clips(IKinematicsAnimated* K, const IRenderVisual* visual, u16 id)
{
    if (puppet_visual == visual && puppet_id == id && puppet_generation == cfg_generation)
        return;
    puppet_visual = visual;
    puppet_id = id;
    puppet_generation = cfg_generation;
    puppet_clips.clear();
    for (const auto& c : cfg.puppet)
    {
        const MotionID id = K->LL_MotionID(c.clip.c_str());
        if (id.valid())
            puppet_clips.push_back({id, c.left, c.right});
        else if (g_nlc_gait_debug)
            Msg("! [nlc_gait] puppet clip [%s] not in the visual", c.clip.c_str());
    }
}

void lock_puppet(float dt)
{
    CObject* obj = nlc_visible_body_object();
    if (!obj || !obj->Visual())
    {
        puppet_lock.blend = nullptr;
        puppet_lock.last_frac = -1.f;
        return;
    }
    IKinematicsAnimated* K = obj->Visual()->dcast_PKinematicsAnimated();
    if (!K)
    {
        puppet_lock.blend = nullptr;
        puppet_lock.last_frac = -1.f;
        return;
    }
    resolve_puppet_clips(K, obj->Visual(), obj->ID());

    struct SFind : public IterateBlendsCallback
    {
        CBlend* found{};
        float left{};
        void operator()(CBlend& B) override
        {
            if (found || !B.playing || B.stop_at_end || B.blend_state() != CBlend::eAccrue)
                return;
            for (const auto& c : puppet_clips)
                if (c.motion == B.motionID)
                {
                    found = &B;
                    left = c.left;
                    return;
                }
        }
    } find;
    K->LL_IterateBlends(find);
    if (!find.found)
    {
        puppet_lock.blend = nullptr;
        puppet_lock.last_frac = -1.f;
        return;
    }
    lock_blend(K, find.found, find.left, cfg.blend_scale_min, cfg.puppet_blend_scale_max, dt, puppet_lock);
    track_feet(smart_cast<CBaseMonster*>(obj), obj, K, find.found, puppet_lock, "puppet");
}

void fire(CActor* A, u32 leg, bool stopping)
{
    float power = last_power[leg];
    const SStepParam* row = A->m_current_legs.valid() ? A->nlc_step_params(A->m_current_legs) : nullptr;
    if (row)
        power = row->step[leg].power;
    else if (!stopping && !S.coasting)
        return; // a clip without a step row stays silent (legacy rule); the stop step and the coast (the legs are
                // already on the idle clip) use the last walking row

    Fvector foot;
    const Fvector* foot_pos = nullptr;
    if (CObject* puppet = nlc_visible_body_object())
        if (CBaseMonster* m = smart_cast<CBaseMonster*>(puppet))
            if (m->nlc_foot_position(leg, foot))
                foot_pos = &foot;

    A->fire_step(leg, power, foot_pos);
    if (g_nlc_gait_debug >= 2)
        Msg("[nlc_gait] step %s power %.2f phase %.2f rate %.2f v %.2f%s", leg ? "R" : "L", power, S.phase, S.rate, S.v, stopping ? " (stop)" : "");
}
} // namespace

const SState& state() { return S; }
const SBobConfig& bob_config()
{
    ensure_loaded();
    return bob;
}
bool enabled()
{
    ensure_loaded();
    return g_nlc_gait_clock != 0 && cfg.enabled;
}
float speed_ratio()
{
    const EGait g = is_ground(S.gait) ? S.gait : S.last_ground_gait;
    return S.v / nominal_speed(g, S.dir, S.side_w);
}

void bob_shape(SBobShape& out, float limp_k)
{
    ensure_loaded();
    out.gait = is_ground(S.gait) ? S.gait : S.last_ground_gait;
    out.crouch = out.gait == gCrouchWalk || out.gait == gCrouchRun;
    out.gait_w = S.gait_w;
    out.crouch_w = S.crouch_w;
    float vk = powf(std::max(speed_ratio(), 0.01f), bob.k_amp);
    clamp(vk, bob.amp_min, bob.amp_max);
    out.speed_k = vk;
    out.exh_k = 1.f + bob.exh_amp_k * S.exh;

    const float r = S.bob_r; // pass 4: smoothed, so a clip / gait / direction change does not jump the curve
    const bool half_a = S.phase < r; // half A ends on the right contact, half B on the left one
    const float u = half_a ? S.phase / r : (S.phase - r) / (1.f - r);
    const float sway = half_a ? _cos(PI * u) : -_cos(PI * u); // +1 at the left contact, -1 at the right one

    const float L = S.limp * limp_k;
    float dip_a = 1.f, dip_b = 1.f, lean_l = 1.f, lean_r = 1.f;
    if (L > 0.f)
    {
        const float dip = 1.f + bob.limp_dip_k * L;
        const float lean = 1.f + bob.limp_roll_k * L;
        if (S.limp_side == 1)
            dip_a = dip, lean_r = lean;
        else if (S.limp_side == 0)
            dip_b = dip, lean_l = lean;
        else
            dip_a = dip_b = dip, lean_l = lean_r = lean;
    }
    out.height = _sin(PI * u) * (half_a ? dip_a : dip_b);
    out.sway = sway * (sway < 0.f ? lean_r : lean_l);
}

// false only when blocked: on the ground with move keys held, not moving past the still filter (a wall). True at a walk
// start before the clock has seen the keys, in the air, on a ladder and at rest, so the key-driven selection stands.
bool hud_moving() { return !(enabled() && is_ground(S.gait) && !S.coasting && !S.moving && !S.settling && still_ms >= cfg.still_hold_ms); }

float hud_move_k()
{
    if (!enabled() || !(S.moving || S.settling))
        return 1.f;
    return std::clamp(S.speed_k, bob.hud_k_min, bob.hud_k_max);
}
} // namespace nlc_gait

using namespace nlc_gait;

void nlc_gait_reset()
{
    S.moving = S.settling = S.owns_steps = S.coasting = false;
    S.v = 0.f;
    S.exh = S.side_w = 0.f;
    S.land_y = 0.f;
    land_x.set(0.f, 0.f, 0.f);
    land_vv.set(0.f, 0.f, 0.f);
    land_seen = nlc_gunplay::land_count();
    since_move_ms = 1e6f;
    still_ms = 0.f;
    rest_ms = 1000.f;
    actor_lock = SLockTrack{};
    puppet_lock = SLockTrack{};
    puppet_visual = nullptr; // a new visual may reuse the address
    puppet_clips.clear();
}

void nlc_gait_reload()
{
    string_path fn;
    FS.update_path(fn, "$game_config$", CFG_FILE);
    if (!FS.exist(fn))
    {
        Msg("! [nlc_gait] reload: %s not found", fn);
        return;
    }
    CInifile ini(fn, TRUE, TRUE, FALSE);
    load(&ini);
    loaded = true;
    Msg("[nlc_gait] reloaded %s (%u puppet clips)", fn, (u32)cfg.puppet.size());
}

bool nlc_gait_owns_steps(const CObject* o) { return S.owns_steps && o && o == Actor(); }

int nlc_gait_class() { return enabled() ? int(S.gait) : -1; }
bool nlc_gait_moving() { return S.moving; }
float nlc_gait_hud_k() { return hud_move_k(); }

MotionID nlc_gait_actor_clip(IKinematicsAnimated* K, LPCSTR name)
{
    if (g_nlc_gait_clock && pSettings->line_exist(SECT_ACTOR_LEGS, name))
    {
        LPCSTR alt = pSettings->r_string(SECT_ACTOR_LEGS, name);
        const MotionID id = K->ID_Cycle_Safe(alt);
        if (id.valid())
            return id;
        Msg("! [nlc_gait] [%s] %s = %s: no such cycle, the original clip stays", SECT_ACTOR_LEGS, name, alt);
    }
    return K->ID_Cycle(name);
}

void nlc_gait_update(CActor* A, float dt)
{
    S.owns_steps = false;
    if (!A || !enabled() || A->Holder() || dt <= 0.f)
    {
        S.moving = S.settling = false;
        S.land_y = 0.f;
        land_x.set(0.f, 0.f, 0.f);
        land_vv.set(0.f, 0.f, 0.f);
        land_seen = nlc_gunplay::land_count();
        return;
    }
    dt = std::min(dt, 0.1f);

    const u32 m = A->MovingState();

    // pass 4 (design 13.3): camera landing dip, from the same actor landing event as the HUD landing kick
    {
        const u32 lc = nlc_gunplay::land_count();
        if (lc != land_seen)
        {
            land_seen = lc;
            if (Device.dwTimeGlobal - nlc_gunplay::land_time() < 250)
            {
                float k = (nlc_gunplay::land_speed() - bob.land_v0) / (bob.land_v1 - bob.land_v0);
                clamp(k, 0.f, 1.f);
                if (m & mcCrouch)
                    k *= bob.land_crouch_k;
                // a damped spring kicked with v0 from rest peaks near v0 / (omega * e)
                land_vv.x -= bob.land_depth * k * std::max(bob.land_omega, 0.1f) * 2.7182818f;
            }
        }
        const Fvector zero{};
        nlc_gunplay::spring_step(land_x, land_vv, zero, bob.land_omega, bob.land_zeta, dt);
        S.land_y = land_x.x;
    }
    const bool accel = isActorAccelerated(m, A->IsZoomAimingMode());

    // speed: horizontal physics velocity, low-passed
    const Fvector& vel = A->character_physics_support()->movement()->GetVelocity();
    const float vh = _sqrt(vel.x * vel.x + vel.z * vel.z);
    S.v += (vh - S.v) * std::min(1.f, dt / std::max(cfg.v_smooth, 0.01f));

    // gait class: same rules as nlc_stealth::actor_step_ai_dist
    if (m & mcClimb)
        S.gait = gClimb;
    else if ((m & (mcJump | mcFall | mcLanding | mcLanding2)) ||
             A->character_physics_support()->movement()->Environment() == CPHMovementControl::peInAir)
        S.gait = gAir;
    else if (!(m & mcAnyMove))
        S.gait = gStand;
    else if (m & mcSprint)
        S.gait = gSprint;
    else if (m & mcCrouch)
        S.gait = accel ? gCrouchRun : gCrouchWalk;
    else
        S.gait = accel ? gRun : gWalk;
    // pass 3 (locomotion braking, docs/LOCOMOTION_DESIGN.md 9.1): no keys but the body still brakes under control
    // (nlc_loco_coasting): the last gait, direction and strafe weight go on, so the steps, legs and bobs follow the
    // body to rest; when the brake ends, the normal stop path finishes the stride
    S.coasting = false;
    if (S.gait == gStand && since_move_ms < cfg.coast_ms && nlc_loco_coasting())
    {
        S.gait = S.last_ground_gait;
        S.coasting = true;
    }
    if (!S.coasting)
    {
        S.dir = (m & mcFwd) ? dFwd : ((m & mcBack) ? dBack : dSide);
        S.side_w = S.dir == dSide ? 0.f : nlc_loco_side_weight(m);
        S.diag = S.side_w > 0.f;
    }
    if (is_ground(S.gait))
        S.last_ground_gait = S.gait;
    if (is_ground(S.gait) && !S.coasting)
        since_move_ms = 0.f;
    else
        since_move_ms = std::min(since_move_ms + dt * 1000.f, 1e6f);

    // pass 3 (design 12.2 E): exhaustion from stamina, smoothed
    {
        float e = (bob.exh_begin - A->conditions().GetPower()) / (bob.exh_begin - bob.exh_full);
        clamp(e, 0.f, 1.f);
        S.exh += (e - S.exh) * std::min(1.f, dt / std::max(bob.exh_smooth, 0.01f));
    }

    update_limp(A, dt);

    // still filter: moving keys against a wall make no steps
    bool want_move = is_ground(S.gait);
    if (want_move && S.v < cfg.still_speed)
    {
        still_ms += dt * 1000.f;
        if (still_ms >= cfg.still_hold_ms)
            want_move = false;
    }
    else
        still_ms = 0.f;

    // contacts of the current legs clip (its step-table row), shifted by the limp
    const SStepParam* row = A->m_current_legs.valid() ? A->nlc_step_params(A->m_current_legs) : nullptr;
    if (row && is_ground(S.gait))
    {
        last_r0 = frac(row->step[1].time - row->step[0].time);
        last_power[0] = row->step[0].power;
        last_power[1] = row->step[1].power;
    }
    float r = last_r0;
    clamp(r, cfg.r_min, cfg.r_max); // pass 4 (13.1): an uneven row can not make a double step; the limp shift is added below
    if (S.limp_side == 1)
        r += cfg.limp_shift * S.limp;
    else if (S.limp_side == 0)
        r -= cfg.limp_shift * S.limp;
    clamp(r, 0.3f, 0.7f);
    S.right_contact = r;
    // pass 4 (13.2, 13.5): the bob's split and gait amplitude follow smoothly
    {
        const float kr = 1.f - expf(-3.f * dt / std::max(bob.bob_r_smooth, 0.01f));
        S.bob_r += (r - S.bob_r) * kr;
        const EGait bg = is_ground(S.gait) ? S.gait : S.last_ground_gait;
        const float gw = bg == gSprint ? 2.f : ((bg == gRun || bg == gCrouchRun) ? 1.f : 0.f);
        const float cw = (bg == gCrouchWalk || bg == gCrouchRun) ? 1.f : 0.f;
        const float ka = 1.f - expf(-3.f * dt / std::max(bob.bob_amp_smooth, 0.01f));
        S.gait_w += (gw - S.gait_w) * ka;
        S.crouch_w += (cw - S.crouch_w) * ka;
    }

    // rate
    const EGait rg = is_ground(S.gait) ? S.gait : S.last_ground_gait;
    const float ratio = std::max(S.v, 0.01f) / nominal_speed(rg, S.dir, S.side_w);
    float k = powf(ratio, cfg.k_rate);
    clamp(k, cfg.rate_min, cfg.rate_max);
    S.speed_k = k * (1.f - (1.f - cfg.limp_rate_k) * S.limp);
    S.rate = nominal_rate(rg, S.dir, S.side_w) * S.speed_k;

    // air, ladder: the phase holds and the legacy timers play landings and ladder steps
    const bool ground = is_ground(S.gait) || S.gait == gStand;
    if (!ground)
    {
        S.moving = S.settling = false;
        actor_lock.blend = nullptr;
        actor_lock.last_frac = -1.f;
        return;
    }

    if (want_move)
    {
        // from a longer rest the first contact comes a quarter stride after the start; after a short stop (the bob
        // has not faded yet) the stride goes on from the held contact, so the bob does not pop
        if (!S.moving && !S.settling && rest_ms >= 400.f)
            S.phase = frac((::Random.randI(2) ? r : 1.f) - 0.25f);
        S.moving = true;
        S.settling = false;
        rest_ms = 0.f;
    }
    else if (S.moving)
    {
        S.moving = false;
        S.settling = true;
    }
    else if (!S.settling)
        rest_ms += dt * 1000.f;

    // the clock owns the steps on the ground, walking or not (no legacy steps against a wall); a one-shot legs
    // clip (landing) keeps the legacy timer until it ends
    const CBlend* lb = A->m_current_legs_blend;
    const bool one_shot = lb && lb->motionID == A->m_current_legs && lb->stop_at_end;
    S.owns_steps = !one_shot;

    if (S.moving || S.settling)
    {
        const bool was_settling = S.settling;
        const float prev = S.phase;
        // pass 4 (13.6): a stop finishes the stride quickly instead of at the falling walking rate
        const float adv_rate = S.settling ? std::max(S.rate, cfg.settle_rate) : S.rate;
        float next = prev + std::min(adv_rate * dt, cfg.max_advance);
        // contacts in the order they happen: right at r, left at 1, right again at 1 + r
        u32 order[2]{};
        u32 count = 0;
        if (prev < r && next >= r)
            order[count++] = 1;
        if (next >= 1.f)
        {
            order[count++] = 0;
            next -= 1.f;
            if (count == 1 && next >= r)
                order[count++] = 1;
        }
        if (was_settling && count)
        {
            next = order[count - 1] == 1 ? r : 0.f; // the last foot plants and the stride holds there
            S.settling = false;
        }
        S.phase = next;
        if (S.owns_steps)
            for (u32 i = 0; i < count; ++i)
                fire(A, order[i], was_settling);
    }

    // lock the hidden actor legs clip and the puppet clip while walking
    if (S.moving && A->m_current_legs.valid() && lb && lb->motionID == A->m_current_legs && lb->playing && !lb->stop_at_end && row)
    {
        IKinematicsAnimated* K = A->Visual()->dcast_PKinematicsAnimated();
        if (K)
        {
            lock_blend(K, A->m_current_legs_blend, row->step[0].time, cfg.blend_scale_min, cfg.blend_scale_max, dt, actor_lock);
            track_feet(A, A, K, lb, actor_lock, "actor");
        }
    }
    else
    {
        actor_lock.blend = nullptr;
        actor_lock.last_frac = -1.f;
    }
    if (S.moving)
        lock_puppet(dt);
    else
    {
        puppet_lock.blend = nullptr;
        puppet_lock.last_frac = -1.f;
    }

    if (g_nlc_gait_debug && Device.dwTimeGlobal >= dbg_next_log)
    {
        dbg_next_log = Device.dwTimeGlobal + 250;
        Msg("[nlc_gait] %s/%s v %.2f (x%.2f) rate %.2f phase %.2f r %.2f limp %.2f/%d own %d actor x%.2f%s puppet x%.2f%s", gait_name(S.gait),
            S.coasting ? "coast" : (S.dir == dFwd ? (S.diag ? "fwd+side" : "fwd") : (S.dir == dBack ? (S.diag ? "back+side" : "back") : "side")), S.v, ratio, S.rate, S.phase, S.right_contact, S.limp, S.limp_side, S.owns_steps ? 1 : 0,
            actor_lock.scale, actor_lock.clamped ? "c" : "", puppet_lock.scale, puppet_lock.clamped ? "c" : "");
    }
}
