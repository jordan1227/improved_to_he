#include "stdafx.h"
#include "nlc_locomotion.h"

#include "Actor.h"
#include "actor_defs.h"
#include "ActorCondition.h"
#include "CustomOutfit.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "nlc_gunplay.h"

// docs/LOCOMOTION_DESIGN.md. All tunables live in gamedata/config/misc/nlc_locomotion.ltx.

int g_nlc_loco = 1;
int g_nlc_loco_debug = 0;
float g_nlc_loco_assist = 0.f;
float g_nlc_loco_drive_k = 1.f;

using namespace ACTOR_DEFS;

namespace
{
constexpr LPCSTR CFG_FILE = "misc\\nlc_locomotion.ltx";
constexpr LPCSTR SECT = "nlc_locomotion";

struct SConfig // defaults = design revision 10 (accepted 2026-12-15); nlc_locomotion.ltx overrides them
{
    bool enabled{true};
    float diag_exp{2.f}; // <= 0: legacy whole-vector strafe factor
    float omega{40.f};
    float omega_brake{50.f};
    float a_walk{30.f};
    float a_run{22.f};
    float a_sprint{12.f};
    float a_crouch{18.f};
    float sprint_windup_from{2.6f}; // m/s: below this a sprint accelerates with a_run
    float a_brake{40.f};
    float a_brake_held{25.f};
    float a_turn{45.f};
    float stop_speed{0.4f};
    float slack_s{0.1f};
    float mass_exp{0.5f};
    float brake_exp{0.f};
    float brake_min_k{1.f};
    float turn_exp{0.25f};
    float a_min_k{0.6f};
    float over_accel_k{0.85f};
    float over_ramp_kg{10.f};
    float stam_low{0.15f};
    float stam_high{0.55f};
    float stam_low_k{0.85f};
    float exo_drive_k{0.3f};
    float exo_brake_share{0.5f};
};

SConfig cfg;
bool loaded = false;

// commanded horizontal velocity and its rate (spring state)
Fvector V{}, dV{};
bool coasting = false;
LPCSTR last_mode = "";
u32 dbg_next = 0, dbg_chain_next = 0;

float read_f(CInifile* ini, LPCSTR key, float def) { return (ini && ini->line_exist(SECT, key)) ? ini->r_float(SECT, key) : def; }

void load(CInifile* ini)
{
    SConfig c;
    if (ini && ini->section_exist(SECT))
    {
        c.enabled = ini->line_exist(SECT, "enabled") ? !!ini->r_bool(SECT, "enabled") : true;
#define NLC_LOCO_F(name) c.name = read_f(ini, #name, c.name)
        NLC_LOCO_F(diag_exp);
        NLC_LOCO_F(omega);
        NLC_LOCO_F(omega_brake);
        NLC_LOCO_F(a_walk);
        NLC_LOCO_F(a_run);
        NLC_LOCO_F(a_sprint);
        NLC_LOCO_F(a_crouch);
        NLC_LOCO_F(sprint_windup_from);
        NLC_LOCO_F(a_brake);
        NLC_LOCO_F(a_brake_held);
        NLC_LOCO_F(a_turn);
        NLC_LOCO_F(stop_speed);
        NLC_LOCO_F(slack_s);
        NLC_LOCO_F(mass_exp);
        NLC_LOCO_F(brake_exp);
        NLC_LOCO_F(brake_min_k);
        NLC_LOCO_F(turn_exp);
        NLC_LOCO_F(a_min_k);
        NLC_LOCO_F(over_accel_k);
        NLC_LOCO_F(over_ramp_kg);
        NLC_LOCO_F(stam_low);
        NLC_LOCO_F(stam_high);
        NLC_LOCO_F(stam_low_k);
        NLC_LOCO_F(exo_drive_k);
        NLC_LOCO_F(exo_brake_share);
#undef NLC_LOCO_F
    }
    else
        Msg("! [nlc_loco] section [%s] not found, using built-in defaults", SECT);

    // a cap of 0 would freeze the player: keep every rate positive
    c.omega = std::max(c.omega, 0.5f);
    c.omega_brake = std::max(c.omega_brake, 0.5f);
    c.a_walk = std::max(c.a_walk, 0.5f);
    c.a_run = std::max(c.a_run, 0.5f);
    c.a_sprint = std::max(c.a_sprint, 0.5f);
    c.a_crouch = std::max(c.a_crouch, 0.5f);
    c.a_brake = std::max(c.a_brake, 0.5f);
    c.a_brake_held = std::max(c.a_brake_held, 0.5f);
    c.a_turn = std::max(c.a_turn, 0.5f);
    c.stop_speed = std::clamp(c.stop_speed, 0.02f, 1.f);
    c.slack_s = std::clamp(c.slack_s, 0.02f, 1.f);
    c.a_min_k = std::clamp(c.a_min_k, 0.05f, 1.f);
    c.brake_min_k = std::clamp(c.brake_min_k, 0.05f, 1.f);
    c.over_accel_k = std::clamp(c.over_accel_k, 0.05f, 1.f);
    c.stam_low_k = std::clamp(c.stam_low_k, 0.05f, 1.f);
    if (c.stam_high <= c.stam_low)
    {
        Msg("! [nlc_loco] stam_high %.2f <= stam_low %.2f, stamina factor off", c.stam_high, c.stam_low);
        c.stam_low_k = 1.f;
        c.stam_high = c.stam_low + 0.01f;
    }
    cfg = c;
}

void ensure_loaded()
{
    if (loaded)
        return;
    loaded = true;
    load(pSettings);
}

float smoothstep(float e0, float e1, float x)
{
    const float t = std::clamp((x - e0) / (e1 - e0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void sync_to_real(const Fvector& vreal)
{
    V.set(vreal.x, 0.f, vreal.z);
    dV.set(0.f, 0.f, 0.f);
    coasting = false;
}

void set_mode(LPCSTR mode)
{
    if (g_nlc_loco_debug >= 2 && xr_strcmp(mode, last_mode))
        Msg("[nlc_loco] %s -> %s (cmd %.2f m/s)", last_mode, mode, V.magnitude());
    last_mode = mode;
}
} // namespace

float nlc_loco_strafe_k(float strafe_coef, float kx, float kz)
{
    ensure_loaded();
    const float x2 = kx * kx, z2 = kz * kz;
    if (cfg.diag_exp <= 0.f || x2 + z2 < EPS)
        return strafe_coef;
    const float side2 = x2 / (x2 + z2);
    const float w = side2 >= 1.f ? 1.f : powf(side2, cfg.diag_exp * 0.5f);
    return 1.f + (strafe_coef - 1.f) * w;
}

float nlc_loco_side_weight(u32 mstate)
{
    const bool side = (mstate & (mcLStrafe | mcRStrafe)) && (mstate & (mcLStrafe | mcRStrafe)) != (mcLStrafe | mcRStrafe);
    const bool fb = (mstate & (mcFwd | mcBack)) && (mstate & (mcFwd | mcBack)) != (mcFwd | mcBack);
    if (!side)
        return 0.f;
    if (!fb)
        return 1.f;
    return 1.f - nlc_loco_strafe_k(0.f, 1.f, 1.f); // strafe_k with coef 0 is 1 - w at the 45 degree key vector
}

void nlc_loco_reset()
{
    V.set(0.f, 0.f, 0.f);
    dV.set(0.f, 0.f, 0.f);
    coasting = false;
    last_mode = "";
    // script-pushed factors: the scripts push them again after the next load (sivol_exo, sivol_weapon_inertia)
    g_nlc_loco_assist = 0.f;
    g_nlc_loco_drive_k = 1.f;
}

bool nlc_loco_coasting() { return coasting; }

void nlc_loco_reload()
{
    string_path fn;
    FS.update_path(fn, "$game_config$", CFG_FILE);
    if (!FS.exist(fn))
    {
        Msg("! [nlc_loco] reload: %s not found", fn);
        return;
    }
    CInifile ini(fn, TRUE, TRUE, FALSE);
    load(&ini);
    loaded = true;
    Msg("[nlc_loco] reloaded %s", fn);
}

void nlc_loco_shape(CActor* A, Fvector& accel_world, bool keys, u32 mstate, bool accelerated, float dt, const SNlcSpeedChain& chain)
{
    ensure_loaded();
    if (!A || !A->character_physics_support() || !A->character_physics_support()->movement())
        return;
    CPHMovementControl* mc = A->character_physics_support()->movement();
    const Fvector& vel = mc->GetVelocity();
    const Fvector vreal{vel.x, 0.f, vel.z};
    const float vr = vreal.magnitude();

    // multiplier chain readout (also with g_nlc_loco 0: it explains the target, not the shaping)
    if (g_nlc_loco_debug >= 3 && chain.valid && keys && Device.dwTimeGlobal >= dbg_chain_next)
    {
        dbg_chain_next = Device.dwTimeGlobal + 500;
        Msg("[nlc_loco] chain: walk_accel %.2f (base %.2f) gait_k %.3f (base %.3f) strafe %.2f load_k %.3f load_speed_k %.3f "
            "speed_mult %.3f legs %.3f field %.2f -> target %.2f m/s, real %.2f",
            chain.walk_accel, pSettings->r_float("actor", "walk_accel"), chain.gait_k, chain.gait_k_base, chain.strafe_k, chain.load_k,
            chain.load_speed_k, chain.speed_mult, chain.legs_k, chain.field_k, chain.target, vr);
    }

    // bypasses: the legacy control vector goes to the physics unchanged and the command follows the real velocity
    const bool off = !g_nlc_loco || !cfg.enabled || !A->g_Alive();
    const bool air = mc->Environment() != CPHMovementControl::peOnGround || (mstate & (mcJump | mcFall | mcClimb));
    if (off || air)
    {
        sync_to_real(vreal);
        set_mode(off ? "off" : "air");
        return;
    }

    dt = std::clamp(dt, 0.f, 0.1f);
    if (dt <= 0.f)
        return;

    // acceleration caps from mass, stamina, overweight, exo assist and the script drive bonus
    const float body = std::max(A->GetMass(), 1.f);
    const float carry = std::max(A->GetCarryWeight(), 0.f);
    const CCustomOutfit* outfit = A->GetOutfit();
    const float suit_mass = outfit ? outfit->m_nlc_loco_mass : 0.f;
    const float turn_suit_k = outfit ? outfit->m_nlc_loco_turn_k : 1.f;
    const float m_eff = body + carry + std::max(suit_mass, 0.f);
    const float mass_k = powf(body / m_eff, cfg.mass_exp);

    const float max_carry = A->MaxCarryWeight();
    const float over = carry - max_carry;
    const float over_t = over <= 0.f ? 0.f : (cfg.over_ramp_kg <= 0.f ? 1.f : std::min(over / cfg.over_ramp_kg, 1.f));
    const float over_k = 1.f + (cfg.over_accel_k - 1.f) * over_t;

    const float power = A->conditions().GetPower();
    const float stam_k = cfg.stam_low_k + (1.f - cfg.stam_low_k) * smoothstep(cfg.stam_low, cfg.stam_high, power);

    const float assist = std::clamp(g_nlc_loco_assist, 0.f, 1.f);
    const float drive_mod = std::clamp(g_nlc_loco_drive_k, 0.3f, 1.5f);

    const float vcmd = V.magnitude();
    float a_gait;
    if (mstate & mcCrouch)
        a_gait = cfg.a_crouch;
    else if (mstate & mcSprint)
        a_gait = vcmd < cfg.sprint_windup_from ? cfg.a_run : cfg.a_sprint;
    else
        a_gait = accelerated ? cfg.a_run : cfg.a_walk;

    float a_drive = a_gait * mass_k * stam_k * (1.f + assist * cfg.exo_drive_k) * over_k * drive_mod;
    a_drive = std::max(a_drive, a_gait * cfg.a_min_k);
    const float brake_mass_k = std::max(powf(mass_k, cfg.brake_exp), cfg.brake_min_k);
    const float brake_assist = 1.f + assist * cfg.exo_drive_k * cfg.exo_brake_share;
    const float a_brake = cfg.a_brake * std::min(brake_mass_k * brake_assist, 1.f);
    const float a_brake_held = cfg.a_brake_held * std::min(brake_mass_k * brake_assist, 1.f);
    const float a_turn = std::max(cfg.a_turn * powf(mass_k, cfg.turn_exp) * turn_suit_k, cfg.a_turn * cfg.a_min_k);

    // target (keys) or zero (released)
    Fvector Vt{};
    if (keys)
        Vt.set(accel_world.x * 0.1f, 0.f, accel_world.z * 0.1f);

    // tied to reality: never command much more than the body actually does (walls, stairs, water, hits).
    // Not while a Whirligig draws him: his real speed holds the pull then, and a sprint against it would never get beyond about 3 m/s
    const float lim = vr + a_drive * cfg.slack_s;
    if (!mc->nlc_pulled() && vcmd > lim && vcmd > EPS)
        V.mul(lim / vcmd);

    const Fvector prevV = V;
    const float pv = prevV.magnitude();
    const float tv = Vt.magnitude();
    const bool reversing = pv > EPS && tv > EPS && prevV.dotproduct(Vt) < 0.f;
    const bool slowing = !keys || reversing || tv + 0.05f < pv;

    nlc_gunplay::spring_step(V, dV, Vt, slowing ? cfg.omega_brake : cfg.omega, 1.f, dt);
    V.y = 0.f;

    // cap the change: along the current motion (drive or brake) and across it (turn)
    Fvector delta;
    delta.sub(V, prevV);
    Fvector dir{};
    if (pv > 0.05f)
        dir.mul(prevV, 1.f / pv);
    else if (tv > EPS)
        dir.mul(Vt, 1.f / tv);

    LPCSTR mode;
    if (dir.square_magnitude() > EPS)
    {
        float par = delta.dotproduct(dir);
        Fvector perp;
        perp.mad(delta, dir, -par);
        float cap_par;
        if (par >= 0.f)
        {
            cap_par = a_drive * dt;
            mode = "drive";
        }
        else if (!keys || reversing)
        {
            cap_par = a_brake * dt;
            mode = keys ? "reverse" : "brake";
        }
        else
        {
            cap_par = a_brake_held * dt;
            mode = "ease";
        }
        par = std::clamp(par, -cap_par, cap_par);
        const float cap_perp = a_turn * dt;
        const float pm = perp.magnitude();
        if (pm > cap_perp)
            perp.mul(cap_perp / pm);
        delta.mad(perp, dir, par);
    }
    else
    {
        const float cap = a_drive * dt;
        const float dm = delta.magnitude();
        if (dm > cap)
            delta.mul(cap / dm);
        mode = "drive";
    }
    V.add(prevV, delta);
    // start from rest: the spring's first step can stay under the physics control threshold (|accel| 0.1 = 0.01 m/s)
    // at high frame rates; give it one capped drive step along the target
    if (keys && tv > 0.02f && V.magnitude() < 0.02f)
    {
        const float kick = std::min(tv, std::max(a_drive * dt, 0.02f));
        V.mul(Vt, kick / tv);
        delta.sub(V, prevV);
    }
    dV.mul(delta, 1.f / dt); // the spring continues from the capped rate (no wind-up)

    if (!keys && V.magnitude() < cfg.stop_speed)
    {
        // stopped: the legacy idle path (ground friction, sleeping body) takes over
        V.set(0.f, 0.f, 0.f);
        dV.set(0.f, 0.f, 0.f);
        coasting = false;
        accel_world.set(0.f, 0.f, 0.f);
        mode = "idle";
    }
    else
    {
        coasting = !keys;
        accel_world.set(V.x * 10.f, 0.f, V.z * 10.f);
        // steady speed: the spring rounds around the target, so the drive/ease label would flicker; label it "hold"
        if (keys && !reversing && _abs(tv - pv) < 0.02f)
            mode = "hold";
    }
    set_mode(mode);

    if (g_nlc_loco_debug >= 1 && Device.dwTimeGlobal >= dbg_next && (keys || coasting || vr > 0.05f))
    {
        dbg_next = Device.dwTimeGlobal + 100;
        Msg("[nlc_loco] v %.2f tgt %.2f cmd %.2f %s | m_eff %.1f mass_k %.2f stam %.2f over %.2f assist %.2f drive %.2f | a_drv %.1f a_brk %.1f a_turn %.1f",
            vr, tv, V.magnitude(), mode, m_eff, mass_k, stam_k, over_k, assist, drive_mod, a_drive, a_brake, a_turn);
    }
}
