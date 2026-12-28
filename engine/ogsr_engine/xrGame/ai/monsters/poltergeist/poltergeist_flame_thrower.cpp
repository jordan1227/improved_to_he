#include "stdafx.h"
#include <numeric>
#include "poltergeist.h"
#include "poltergeist_fire.h"
#include "poltergeist_brain.h"
#include "poltergeist_strike.h"
#include "poltergeist_fx.h"
#include "poltergeist_ground.h"
#include "poltergeist_math.h"
#include "poltergeist_him.h"
#include "poltergeist_dust.h"
#include "../../../PhysicsShell.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../../xr_3da/IGame_Persistent.h"
#include "../control_animation_base.h"
#include "../ai_monster_effector.h"
#include "../../../nlc_flames.h"
#include "../../../Level.h"
#include "../../../Grenade.h"
#include "../../../Actor.h"
#include "../../../ActorCondition.h"
#include "../../../ActorEffector.h"
#include "../../../hit.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../Level_Bullet_Manager.h"
#include "../../../../xr_3da/bone.h"
#include "../../../../Include/xrRender/Kinematics.h"

// NLC: rewritten ( docs/POLTERGEIST_DESIGN.md 4 ). The jets of the original are gone
using namespace nlc_flames;
using nlc_polter::chest;

namespace
{
constexpr float path_step = 0.6f, lane_step = 0.2f, after = 0.6f; // m; s its flames stand
constexpr float low_step = 0.30f, low_far = 0.34f, low_dies = 0.28f, ground_dies = 0.45f; // of the line: m between two, m until a new one is lit, s; s
constexpr float throw_at = 0.42f, blow_at = 0.45f, blow_time = 1.15f; // s into the clips: the arm comes down, the arm meets him, it is over
constexpr float trail_time = 0.55f;
constexpr float eye_far = 60.f, eye_few = 25.f; // m: nothing beyond, half of it beyond
constexpr float wave_from = 0.3f; // m, of the explosion
constexpr float boom_time = 5.3f, dead_time = 3.f; // s
xr_vector<CPolterFlame*> s_fires;

Fvector up(Fvector p, float h)
{
    p.y += h;
    return p;
}
bool ray(const Fvector& from, const Fvector& dir, float range, float& at)
{
    collide::rq_result R;
    if (!Level().ObjectSpace.RayPick(from, dir, range, collide::rqtStatic, R, nullptr))
        return false;
    at = R.range;
    return true;
}
// the same for its ways over the ground: it goes through leaves, as he does
bool ray_way(const Fvector& from, const Fvector& dir, float range, float& at)
{
    Fvector p = from;
    float done = 0.f;
    for (u32 i = 0; i < 12 && done < range; ++i)
    {
        collide::rq_result R;
        if (!Level().ObjectSpace.RayPick(p, dir, range - done, collide::rqtStatic, R, nullptr) || R.O || R.element < 0)
            return false;
        done += R.range;
        const u16 id = u16(Level().ObjectSpace.GetStaticTris()[R.element].material);
        const SGameMtl* M = id < GMLib.CountMaterial() ? GMLib.GetMaterialByIdx(id) : nullptr;
        if (!M || !M->Flags.test(SGameMtl::flPassable))
        {
            at = done;
            return true;
        }
        done += 0.01f;
        p.mad(from, dir, done);
    }
    if (done < range) // leaves all the way: no way
        at = done;
    return done < range;
}

// how far the wave is after b s, and when it is there
float wave_way(float speed, float b) { return speed * (1.f - std::exp(-1.9f * std::min(b, 0.9f))) / 1.9f * 1.25f; }
float wave_time(float speed, float way) { return std::min(-std::log(std::max(1.f - 1.9f * std::max(way, 0.f) / (1.25f * speed), 0.05f)) / 1.9f, 0.9f); }
// torn: no two of the same distance
float ring_angle(u32 i) { return PI_MUL_2 * (float(i) + 0.65f * (chance(i, 91) - 0.5f)) / 34.f; }

// for a moment it is dark, right before it explodes
class CPolterDark final : public CEffectorPP
{
    float m_k, m_whole;

public:
    CPolterDark(float s, float k) : CEffectorPP(EEffectorPPType(eCEHit), std::max(s, 0.02f)), m_k(k), m_whole(std::max(s, 0.02f)) {}
    BOOL Process(SPPInfo& pp) override
    {
        CEffectorPP::Process(pp);
        SPPInfo dark = pp_identity;
        dark.color_base.set(0.f, 0.f, 0.f);
        pp.lerp(pp_identity, dark, m_k * step(m_whole, 0.1f * m_whole, fLifeTime));
        return TRUE;
    }
};
} // namespace

CPolterFlame::CPolterFlame(CPoltergeist* polter) : inherited(polter) {}
CPolterFlame::~CPolterFlame() { on_destroy(); }

void CPolterFlame::load(LPCSTR section)
{
    inherited::load(section);
    const auto f = [section](LPCSTR key, float def) { return READ_IF_EXISTS(pSettings, r_float, section, key, def); };
    m_p.surge = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_surge", true);
    m_p.breath = std::max(f("nlc_surge_breath", 1.f), 0.1f);
    m_p.aim = std::clamp(f("nlc_surge_aim", 0.4f), 0.f, std::max(m_p.breath, throw_at));
    m_p.tell = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_surge_tell", true);
    m_p.lead = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_surge_lead", (Fvector2{0.7f, 3.5f}));
    m_p.dash_lead = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_dash_lead", m_p.lead);
    m_p.dash_grenade = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_dash_grenade", true);
    m_p.dash_grenade_r = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_dash_grenade_radius", 1.f), 0.f, 3.f);
    m_p.dash_grenade_open = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_dash_grenade_open", 10.f), 0.f, 60.f);
    m_p.again_k = std::max(f("nlc_surge_again_k", 0.5f), 0.f);
    m_p.ground_late = std::clamp(f("nlc_surge_ground_late", 0.5f), 0.f, 3.f);
    m_p.turn = std::max(f("nlc_surge_turn", 0.62f), 0.f);
    m_p.one_fire = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_surge_one_fire", true);
    m_p.eye_calm = std::clamp(f("nlc_eye_calm", 1.f), 0.f, 1.5f);
    m_p.boom_late = std::clamp(f("nlc_boom_wave_late", 0.1f), 0.f, 1.f);
    m_p.boom_reach = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_boom_push_reach", (Fvector2{4.f, 8.f}));
    m_p.boom_reach.y = std::max(m_p.boom_reach.y, m_p.boom_reach.x + 0.1f);
    m_p.compact = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_fire_compact", true);
    m_p.boom_wet = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_boom_wet", true);
    m_p.boom_look = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_boom_look", true);
    m_p.boom_push = std::max(f("nlc_boom_push", 2.75f), 0.f);
    m_p.boom_wave = std::max(f("nlc_boom_wave", 8.f), 2.f);
    m_p.boom_loose = std::max(f("nlc_boom_loose", 5.f), 0.f);
    m_p.tell_run = std::max(f("nlc_surge_tell_run", 0.42f), 0.05f);
    m_p.tell_low = std::clamp(f("nlc_surge_tell_low", 0.42f), 0.2f, 1.5f);
    m_p.speed = std::max(f("nlc_surge_speed", 18.f), 2.f);
    m_p.width = std::max(f("nlc_surge_width", 2.5f), 0.5f);
    m_p.height = f("nlc_surge_height", 0.5f);
    m_p.reach = std::clamp(f("nlc_surge_reach", 10.f), 2.f, 30.f);
    m_p.power = f("nlc_surge_power", 0.5f);
    m_p.pause = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_surge_pause", (Fvector2{4.f, 5.f}));
    m_p.low_after = u32(std::max(f("nlc_low_after", 0.f), 0.f));
    m_p.low_time = f("nlc_low_time", 2.5f);
    m_p.low_wait = f("nlc_low_wait", 0.f);
    m_p.feed = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_feed", true);
    m_p.feed_radius = f("nlc_feed_radius", 0.6f);
    m_p.feed_time = std::max(f("nlc_feed_time", 2.f), 0.1f);
    m_p.feed_fade = std::max(f("nlc_feed_fade", 4.f), 0.1f);
    m_p.feed_speed = std::clamp(f("nlc_feed_speed", 0.5f), 0.05f, 1.f);
    m_p.feed_near = f("nlc_feed_near", 2.f);
    m_p.warn = std::max(f("nlc_feed_warn", 1.f), 0.1f);
    m_p.boom_radius = std::max(f("nlc_feed_boom_radius", 4.f), 1.f);
    m_p.boom_power = f("nlc_feed_boom_power", 1.2f);
    m_p.bare_time = f("nlc_feed_bare_time", 15.f);
    m_p.feed_units = std::max(f("nlc_feed_units", 22.f), 1.f);
    m_p.feed_hold = f("nlc_feed_hold", 8.f);
    m_p.half_open = f("nlc_feed_half_open", 5.f);
    m_p.half_hurt = std::clamp(f("nlc_feed_half_hurt", 0.1f), 0.f, 1.f);
    m_p.fuel_body = std::max(f("nlc_fuel_body", 11.f), 1.f);
    m_p.open_hurt = std::clamp(f("nlc_fire_open_hurt", 0.25f), 0.f, 1.f);
    const auto f2 = [section](LPCSTR key, float x, float y) { return READ_IF_EXISTS(pSettings, r_fvector2, section, key, (Fvector2{x, y})); };
    m_p.blast_rocket = f("nlc_fire_blast_rocket", 3.f);
    m_p.blast_all = f("nlc_fire_blast", 3.f);
    m_p.blast_open = f2("nlc_fire_blast_open", 1.5f, 14.f);
    m_p.blast_most = f2("nlc_fire_blast_most", 7.f, 8.f);
    m_p.blast_least = f("nlc_fire_blast_least", 0.12f);
    m_p.blast_rocket_k = f("nlc_fire_blast_rocket_k", 3.2f);
    const Fvector burn = READ_IF_EXISTS(pSettings, r_fvector3, section, "nlc_surge_ground_burn", (Fvector{0.03f, 0.5f, 0.75f}));
    m_p.ground = {burn.z, f("nlc_surge_ground", 3.f), burn.x, std::max(burn.y, 0.1f), 24};
    m_p.row = u32(std::clamp(f("nlc_surge_row", 1.f), 1.f, 5.f));
    m_p.row_gap = std::max(f("nlc_surge_row_gap", 0.6f), 0.1f);
    m_p.bare_surge = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_surge_bare", true);
    m_p.bare_near = f("nlc_surge_bare_near", 3.f);
    m_p.blow = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_blow", true);
    m_p.blow_dist = f("nlc_blow_dist", 2.f);
    m_p.blow_reach = f("nlc_blow_reach", 2.6f);
    m_p.blow_lunge = std::clamp(f("nlc_blow_lunge", 0.6f), 0.f, 2.f);
    m_p.blow_power = f("nlc_blow_power", 0.15f);
    m_p.blow_pause = f("nlc_blow_pause", 1.5f);
    m_p.dash = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_dash", true);
    m_p.dash_tell = std::max(f("nlc_dash_tell", 0.7f), 0.1f);
    m_p.dash_curve = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_dash_curve", true);
    m_p.dash_angle = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_dash_curve_angle", (Fvector2{40.f, 45.f}));
    m_p.dash_angle = {deg2rad(std::clamp(m_p.dash_angle.x, 0.f, 80.f)), deg2rad(std::clamp(m_p.dash_angle.y, 0.f, 80.f))};
    m_p.dash_turn = std::clamp(f("nlc_dash_curve_turn", 0.55f), 0.05f, 2.f);
    m_p.dash_still = std::clamp(f("nlc_dash_still", 0.2f), 0.f, m_p.dash_tell * 0.8f);
    m_p.dash_lane = f2("nlc_dash_lane", 5.f, 16.f);
    m_p.dash_past = std::max(f("nlc_dash_past", 3.5f), 0.f);
    m_p.dash_past_least = std::clamp(f("nlc_dash_past_least", 1.3f), 0.f, m_p.dash_past);
    m_p.dash_speed = std::max(f("nlc_dash_speed", 16.f), 1.f);
    m_p.dash_power = f("nlc_dash_power", 0.35f);
    m_p.dash_push = f2("nlc_dash_push", 4.5f, 1.5f);
    m_p.dash_gather = std::max(f("nlc_dash_gather", 1.f), 0.05f);
    m_p.dash_pause = f("nlc_dash_pause", 8.f);
    m_p.dash_chance = f("nlc_dash_chance", 0.6f);
    m_p.dash_chance_far = f("nlc_dash_chance_far", m_p.dash_chance);
    m_p.surge_from = std::clamp(f("nlc_surge_from", m_p.reach + 1.f), 2.f, m_p.reach + 1.f);
    m_p.dash_from = std::max(f("nlc_dash_from", m_p.dash_lane.y), 0.f);
    m_p.dash_tell_far = std::clamp(f("nlc_dash_tell_far", 0.f), 0.f, 1.f);
    m_p.blast_k = f("nlc_fire_blast_k", 0.2f);
    m_p.eye = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_fire_eye", true);
    m_p.eye_r = std::clamp(f("nlc_eye_radius", 0.86f), 0.2f, 3.f);
    m_p.eye_high = std::clamp(f("nlc_eye_height", 1.2f), 0.3f, 2.5f);
    m_p.heat_calm = std::clamp(f("nlc_heat_calm", 0.f), 0.f, 1.f);
    m_p.balls = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_ball", true);
    m_p.ball_n = u32(std::clamp(f("nlc_ball_count", 2.f), 0.f, float(ball_most)));
    m_p.ball_grow = std::max(f("nlc_ball_grow", 5.f), 0.1f);
    m_p.ball_tell = std::max(f("nlc_ball_tell", 0.5f), 0.1f);
    m_p.ball_speed = std::max(f("nlc_ball_speed", 15.f), 3.f);
    m_p.ball_power = f("nlc_ball_power", 0.18f);
    m_p.ball_radius = std::max(f("nlc_ball_radius", 1.f), 0.3f);
    m_p.ball_patch = f("nlc_ball_patch", 3.f);
    m_p.ball_lead = f2("nlc_ball_lead", 0.5f, 3.f);
    m_p.ball_pause = f2("nlc_ball_pause", 1.2f, 2.f);
    m_p.ball_reach = f2("nlc_ball_reach", 3.f, 18.f);
    m_p.ball_stream = f2("nlc_ball_stream", 5.f, 0.8f);
    m_burnt.rate = std::max(f("nlc_fire_burn_rate", 0.08f), 0.f);
    m_p.blast_immunity = pSettings->r_float(pSettings->r_string(section, "immunities_sect"), "explosion_immunity");

    m_p.tips = u8(std::clamp(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_flame_tips", 0u), 0u, 2u));
    m_p.ground.tips = m_p.tips;
    nlc_snd::create(m_snd_breath, section, "nlc_surge_sound_breath", "anomaly\\nlc_zhar\\idle_strong");
    nlc_snd::create(m_snd_crack, section, "nlc_dash_sound_crack", "anomaly\\nlc_zhar\\idle_strong");
    nlc_snd::create(m_snd_dash, section, "nlc_dash_sound", "monsters\\poltergeist\\polter_flame1");
    nlc_snd::create(m_snd_swell, section, "nlc_feed_sound", "anomaly\\nlc_zhar\\fire_strong");
    nlc_snd::create(m_snd_fly, section, "nlc_ball_sound_fly", "");
    m_snd_surge.load(section, "nlc_surge_sound", "monsters\\poltergeist\\polter_flame1,monsters\\poltergeist\\polter_flame2");
    m_snd_flare.load(section, "nlc_ball_sound_flare", "monsters\\poltergeist\\polter_flame3");
    m_snd_burst.load(section, "nlc_ball_sound_burst", "monsters\\poltergeist\\polter_flame3");
    m_snd_boom.load(section, "nlc_feed_sound_boom", "weapons\\grenade\\rgd5_explode");
    m_snd_half.load(section, "nlc_feed_sound_half", "monsters\\poltergeist\\polter_flame2");
}

void CPolterFlame::reinit()
{
    m_state = eIdle;
    m_since = m_next = 0.f;
    m_aimed = m_struck = m_low = false;
    m_path.clear();
    m_patches.clear();
    m_runs.clear();
    m_low_line.clear();
    m_low_left.clear();
    m_turns = false;
    m_eye_clock = m_ring_due = m_ring_rain = 0.f;
    m_eye_at = m_object->Position();
    m_trail.clear();
    m_embers.clear();
    m_blast_own = false;
    m_dash_blown = m_blast_at = m_opened_at = m_boom_at = m_dash_at = m_dash_end = -100.f;
    m_next_dash = m_next_blow = m_light_k = 0.f;
    m_row = 0;
    m_force_dash = m_on_foot = m_clip = false;
    m_shown = m_light_p = m_object->Position();
    m_gathers = 1.f;
    m_surges = 0;
    m_shown_at = Device.fTimeGlobal;
    m_fed = m_fed_until = m_fed_last = m_swell_since = m_dead_at = 0.f;
    m_burnt.left = m_burnt.at = m_feels = m_front = 0.f;
    m_hits_at = 0.f;
    m_loose.clear();
    m_dark = false;
    m_row_hits = 0;
    m_lunged = false;
    m_lit = m_eye = 0.f;
    m_dents.clear();
    for (SFly& F : m_fly) // a loop goes on without its ball
        F.snd.stop();
    m_fly.clear();
    m_puffs.clear();
    m_flare = -1;
    m_ball_next = m_ball_hits = m_next_roof = 0.f;
    m_roof = 100.f;
    std::fill(std::begin(m_ball), std::end(m_ball), 1.f);
}

void CPolterFlame::on_spawn()
{
    if (!m_object->g_Alive() || m_listed)
        return;
    m_listed = true;
    s_fires.push_back(this);
}

void CPolterFlame::on_destroy()
{
    if (!m_listed)
        return;
    m_listed = false;
    s_fires.erase(std::remove(s_fires.begin(), s_fires.end(), this), s_fires.end());
    if (m_state != eIdle)
        surge_end();
    ball_drop(nullptr);
    for (SFly& F : m_fly) // a loop goes on without its ball
        F.snd.stop();
    m_fly.clear();
    nlc_polter::light_off(m_ball_light);
    m_ball_light = nullptr;
    m_snd_swell.stop();
    m_snd_dash.stop();
    for (ref_sound& S : m_snd_surge.s)
        S.stop();
    CBulletManager::nlc_held_set(m_object->ID(), {});
    if (m_light)
        m_light->set_active(false);
    m_light = nullptr;
    for (ref_light& L : m_lane_light)
    {
        nlc_polter::light_off(L);
        L = nullptr;
    }
}

void CPolterFlame::on_die()
{
    inherited::on_die();
    if (m_state != eIdle)
        surge_end();
    for (SRun& R : m_runs) // no ground will catch fire any more: only the flames over what burns already
        for (SLow& F : R.low)
            if (F.stays && F.s > float(R.lit) * path_step)
            {
                F.stays = false;
                if (Device.fTimeGlobal - R.at - F.s / m_p.speed > 0.1f)
                {
                    if (m_low_left.size() < 160)
                        m_low_left.push_back({F.p, Device.fTimeGlobal, F.s, F.seed, true});
                    F.s = -100.f; // over
                }
            }
    ball_drop(nullptr);
    m_snd_swell.stop();
    m_fed = m_swell_since = 0.f;
    m_dead_at = Device.fTimeGlobal;
}

void CPolterFlame::save(NET_Packet& P) const
{
    P.w_u8(u8(std::min(m_surges, 255u)));
    P.w_float(fed());
    P.w_u8(u8(std::count_if(std::begin(m_ball), std::begin(m_ball) + m_p.ball_n, [](float k) { return k >= 1.f; })));
}

void CPolterFlame::load(IReader& P, u8 version)
{
    m_surges = P.r_u8();
    m_fed = std::clamp(P.r_float(), 0.f, 1.f);
    m_fed_last = Device.fTimeGlobal;
    if (m_fed < 1.f) // it does not burst right after a load
        m_fed = std::min(m_fed, 0.49f);
    if (version < 4)
        return;
    const u32 n = P.r_u8();
    for (u32 i = 0; i < ball_most; ++i)
        m_ball[i] = i < n ? 1.f : 0.f;
}

void CPolterFlame::sound(nlc_snd::SSet& S, const Fvector& p, float vol, float pitch) { S.play(m_object, p, vol, pitch, Fvector2{6.f, 70.f}); }

//////////////////////////////////////////////////////////////////////////
// Decisions
//////////////////////////////////////////////////////////////////////////
bool CPolterFlame::ready() const
{
    const CActor* A = Actor();
    return A && m_p.surge && m_p.power > 0.f && m_state == eIdle && m_flare < 0 && Device.fTimeGlobal >= m_next && !comes() && A->Position().distance_to(m_object->Position()) < m_p.surge_from;
}

bool CPolterFlame::ready_dash() const
{
    CActor* A = Actor();
    const float now = Device.fTimeGlobal;
    // the same cheap tests as dash_starts(): what it can not do must not keep it from its fireballs
    return A && !A->Holder() && _abs(A->Position().y - m_object->m_current_position.y) <= 1.2f && dash_range(A->Position().distance_to_xz(m_object->Position())) && m_p.dash && m_p.dash_power > 0.f && m_state == eIdle && m_flare < 0 && now >= m_next && now >= m_next_dash && !comes();
}

bool CPolterFlame::dash_range(float dist) const
{
    return dist <= m_p.dash_from && dist + m_p.dash_past >= m_p.dash_lane.x &&
        std::ceil((dist + m_p.dash_past_least) / path_step) <= std::floor(m_p.dash_lane.y / path_step); // whole steps, as dash_starts()
}

bool CPolterFlame::waits_far(float dist) const
{
    CActor* A = Actor();
    return A && !A->Holder() && _abs(A->Position().y - m_object->m_current_position.y) <= 1.2f && m_object->nlc_brain().allowed(CPolterBrain::eDash) && m_p.dash &&
        m_p.dash_power > 0.f && m_state == eIdle && !comes() && dist > m_p.surge_from && dash_range(dist) && std::max(m_next, m_next_dash) < Device.fTimeGlobal + 3.f;
}

void CPolterFlame::update_schedule()
{
    inherited::update_schedule();
    if (!m_object->g_Alive())
        return;
    CPolterBrain& B = m_object->nlc_brain();
    const float now = Device.fTimeGlobal;
    if (B.bare())
    {
        m_shown_at = now;
        bare_acts(now);
        return;
    }
    m_low = false;
    if (!B.fighting())
    {
        m_shown_at = now;
        return;
    }
    if (m_state != eIdle || m_swell_since > 0.f)
        return;
    if (m_p.low_after && m_surges >= m_p.low_after)
    {
        burnt_low("after its surges");
        return;
    }
    if (m_p.low_wait > 0.f && B.knows() && now - m_shown_at > m_p.low_wait && !comes()) // no way to reach him: guns must not wait for ever
    {
        burnt_low("it could not get at him for long");
        return;
    }
    if (B.may(CPolterBrain::eBall)) // in the pauses
    {
        if (ready_ball() && B.line())
            ball_starts(now);
        return;
    }
    const bool near_ = ready(); // for a surge
    if (!B.may(CPolterBrain::eSurge) || (!near_ && !ready_dash()) || !B.line())
        return;
    if (dash_starts(now) || !near_)
        return;
    const float at = now + m_p.breath + m_object->Position().distance_to(Actor()->Position()) / m_p.speed;
    if (!nlc_polter::lands_free(at, B.params().gap))
        return;
    nlc_polter::lands(at);
    B.take(CPolterBrain::eSurge, "free line");
    m_row_hits = 0;
    m_row = m_p.row - 1;
    m_breath = m_p.breath;
    surge_start(now);
}

// the burning body: a surge from afar, a blow right before him, in between it comes nearer ( CPolterBrain::moves_bare )
void CPolterFlame::bare_acts(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    CActor* A = Actor();
    if (m_state != eIdle || !A || !A->g_Alive() || !B.fighting() || B.fading() || m_low || m_object->com_man().seq_active())
        return;
    const float dist = A->Position().distance_to_xz(m_object->Position()), high = _abs(A->Position().y - m_object->Position().y), gap = B.params().gap;
    if (dist < m_p.blow_dist)
    {
        if (!m_p.blow || high > 1.3f || now < m_next_blow || !B.line() || !B.ready_bare(CPolterBrain::eBlow) || !nlc_polter::lands_free(now + blow_at, gap) || B.bare_left() < blow_at)
            return;
        if (!m_object->nlc_clip(eAnimAttackFromBack))
            return;
        nlc_polter::lands(now + blow_at);
        B.take(CPolterBrain::eBlow, "right before him");
        B.still(blow_time);
        m_state = eBlow;
        m_since = now;
        m_struck = m_lunged = false;
        m_on_foot = true;
        m_next_blow = now + m_p.blow_pause;
        return;
    }
    const float breath = std::max(m_p.breath, throw_at);
    const float at = now + breath + dist / m_p.speed;
    if (!m_p.bare_surge || !m_p.surge || m_p.power <= 0.f || dist < m_p.bare_near || dist > m_p.surge_from || now < m_next || !B.line() || B.bare_left() < breath + 0.3f ||
        !B.ready_bare(CPolterBrain::eSurge) || !nlc_polter::lands_free(at, gap))
        return;
    nlc_polter::lands(at);
    B.take(CPolterBrain::eSurge, "out of its hands");
    m_row_hits = 0;
    m_row = m_p.row - 1;
    m_breath = breath;
    surge_start(now);
}

void CPolterFlame::blow_frame(float now)
{
    CActor* A = Actor();
    const float t = now - m_since;
    // half a step into it: who only leans back is still reached. Not over an edge, not into him
    if (!m_lunged && t >= blow_at - 0.25f)
    {
        m_lunged = true;
        CPHMovementControl* C = m_object->character_physics_support() ? m_object->character_physics_support()->movement() : nullptr;
        if (A && A->g_Alive() && C && C->CharacterExist() && m_p.blow_lunge > 0.f)
        {
            Fvector d;
            d.sub(A->Position(), m_object->Position()).y = 0.f;
            const float dist = d.magnitude(), way = std::min(m_p.blow_lunge, dist - 1.1f);
            float at;
            if (way > 0.1f && d.div(dist).dotproduct(m_object->Direction()) > 0.2f && !ray(up(m_object->Position(), 0.7f), d, way + 0.5f, at) &&
                ray(up(Fvector().mad(m_object->Position(), d, way), 0.5f), Fvector{0.f, -1.f, 0.f}, 1.1f, at))
                C->nlc_launch(d.mul(way / 0.2f), 200);
        }
    }
    if (!m_struck && t >= blow_at)
    {
        m_struck = true;
        const Fvector hand = up(m_object->Position(), 0.7f);
        Fvector d;
        bool hit = false;
        if (A && A->g_Alive() && !m_object->get_actor_ignore())
        {
            d.sub(A->Position(), m_object->Position());
            const float h = d.y;
            d.y = 0.f;
            const float dist = d.magnitude();
            hit = dist < m_p.blow_reach && _abs(h) < 1.4f && (dist < 0.5f || d.div(dist).dotproduct(m_object->Direction()) > 0.2f) && nlc_polter::free_line(m_object, hand, chest(A));
        }
        if (hit)
            nlc_polter::burn(m_object, hand, m_p.blow_power);
        sound(m_snd_burst, hand, 0.7f, 1.25f);
        POLTER_LOG(m_object, "%s", hit ? "its blow burns him" : "its blow misses him");
    }
    if (t >= blow_time)
        surge_end();
}

void CPolterFlame::burnt_low(LPCSTR why)
{
    m_surges = 0;
    if (m_p.low_time <= 0.f)
    {
        m_shown_at = Device.fTimeGlobal;
        return;
    }
    string128 s;
    xr_sprintf(s, "burnt low %s", why);
    m_object->nlc_brain().exposed(s, m_p.low_time, false);
    m_low = true;
}

//////////////////////////////////////////////////////////////////////////
// Surge
//////////////////////////////////////////////////////////////////////////
void CPolterFlame::surge_start(float now)
{
    m_state = eBreath;
    m_since = now;
    m_aimed = m_struck = m_clip = m_turns = false;
    m_on_foot = !m_object->is_hidden();
    m_object->nlc_brain().still(m_breath + 0.3f);
    nlc_snd::starts(m_snd_breath, m_object, m_object->Position(), 1.f, nlc_snd::pitch_for(m_snd_breath, m_breath), Fvector2{6.f, 60.f});
}

// where he will be when the surge comes to him, as far as nothing stops him on the way
Fvector CPolterFlame::surge_to(float s, float speed, const Fvector2& lead) const
{
    const CPolterBrain& B = m_object->nlc_brain();
    const CActor* A = Actor();
    if (!A || (!B.knows() && !m_on_foot))
        return B.him();
    const Fvector him = A->Position();
    Fvector v = nlc_polter::his_speed();
    const float runs = v.magnitude();
    if (runs < 0.5f)
        return him;
    v.div(runs);
    float at, far_ = std::min(runs * lead.x * (s + B.core().distance_to(him) / speed), lead.y);
    Fvector in;
    in.sub(B.core(), him).y = 0.f;
    const float dist = in.magnitude();
    if (const float nears = dist > 0.1f ? v.dotproduct(in) / dist : 0.f; nears > 0.05f) // he runs at it: not to behind it
        far_ = std::min(far_, std::max(dist - 1.5f, 0.f) / nears);
    if (ray_way(up(him, 0.6f), v, far_ + 0.35f, at)) // he runs through leaves
        far_ = std::min(far_, std::max(at - 0.35f, 0.f));
    return Fvector().mad(him, v, far_);
}

Fvector CPolterFlame::turned(const Fvector& to, float dt)
{
    const Fvector core = m_object->nlc_brain().core();
    const float x = to.x - core.x, z = to.z - core.z, far_ = _sqrt(x * x + z * z);
    if (m_p.turn <= 0.f || far_ < 0.1f)
        return to;
    const float want = atan2f(x, z);
    if (!std::exchange(m_turns, true))
    {
        m_turn_h = want;
        m_turn_v = 0.f;
    }
    const float v = std::clamp(angle_normalize_signed(want - m_turn_h) * 7.f, -m_p.turn, m_p.turn);
    m_turn_v += (v - m_turn_v) * std::min(9.f * dt, 1.f);
    m_turn_h = angle_normalize_signed(m_turn_h + m_turn_v * dt);
    return {core.x + _sin(m_turn_h) * far_, to.y, core.z + _cos(m_turn_h) * far_};
}

// three rows as wide as the surge, one flame after another, left, middle, right. Once it is aimed all of them stay
void CPolterFlame::line_burns(float now)
{
    const float whole = float(m_path.size() - 1) * path_step, reach = whole * std::clamp((now - m_since) / std::max(0.35f * m_breath, 0.05f), 0.f, 1.f);
    const Fvector right{m_dir.z, 0.f, -m_dir.x};
    const u32 id = m_object->ID() * 211u + m_strip * 37u, n = u32(m_p.reach / low_step) + 1u;
    if (m_low_line.size() != n)
        m_low_line.assign(n, SLow{});
    const auto leaves = [&](SLow& F) {
        if (!F.on)
            return;
        F.on = false;
        if (m_low_left.size() < 160)
            m_low_left.push_back({F.p, now, F.s, F.seed, true});
    };
    for (u32 i = 0; i < n; ++i)
    {
        SLow& F = m_low_line[i];
        const float s = 0.35f + float(i) * low_step;
        if (s > whole)
        {
            leaves(F);
            continue;
        }
        if (s > reach && !F.on)
            continue;
        const Fvector p = up(Fvector().mad(on_path(s), right, m_p.width * (0.38f * float(int(i % 3u) - 1) + 0.10f * (chance(id + i, 1) - 0.5f))).mad(m_dir, 0.25f * (chance(id + i, 2) - 0.5f)), 0.02f);
        if (F.on && (m_aimed || F.p.distance_to_sqr(p) < _sqr(low_far)))
            continue;
        leaves(F);
        F = {p, now, s, id + i * 5u + u32(now * 60.f) * 1009u, true};
    }
}

void CPolterFlame::low_flame(const SLow& F, float now, float k, float big) const
{
    tongues(F.p, (0.30f + 0.18f * big) * (0.8f + 0.4f * chance(F.seed, 41)), k, F.seed, 0.15f, now);
}

// the way over the ground: straight, over steps and slopes, not through walls, not up or down an edge
float CPolterFlame::surge_path(const Fvector& to, float beyond, float most)
{
    m_path.clear();
    const Fvector core = m_object->nlc_brain().core();
    float at;
    Fvector p = core;
    p.y = ray_way(core, Fvector{0.f, -1.f, 0.f}, 4.f, at) ? core.y - at : m_object->m_current_position.y;
    m_dir.sub(to, core).y = 0.f;
    if (m_dir.magnitude() < 0.1f)
        m_dir.set(m_object->Direction()).y = 0.f;
    m_dir.normalize_safe();
    m_path.push_back(p);
    const float len = std::min(core.distance_to_xz(to) + beyond, most);
    for (float d = path_step; d <= len; d += path_step)
    {
        if (ray_way(up(p, 0.45f), m_dir, path_step + 0.1f, at) && ray_way(up(p, 0.75f), m_dir, path_step + 0.1f, at)) // both: a step or a slope is no wall
            break;
        Fvector q;
        q.mad(p, m_dir, path_step);
        if (!ray_way(up(q, 0.9f), Fvector{0.f, -1.f, 0.f}, 1.7f, at))
            break;
        q.y += 0.9f - at;
        if (_abs(q.y - p.y) > 0.65f)
            break;
        m_path.push_back(q);
        p = q;
    }
    return float(m_path.size() - 1) * path_step;
}

Fvector CPolterFlame::on_path(float s) const
{
    const float x = std::clamp(s / path_step, 0.f, float(m_path.size() - 1));
    const size_t i = std::min(size_t(x), m_path.size() - 1), j = std::min(i + 1, m_path.size() - 1);
    Fvector p;
    p.lerp(m_path[i], m_path[j], x - float(i));
    return p;
}

Fvector CPolterFlame::on_lane(float s) const
{
    const float x = std::clamp(s / lane_step, 0.f, float(m_lane.size() - 1));
    const size_t i = std::min(size_t(x), m_lane.size() - 1), j = std::min(i + 1, m_lane.size() - 1);
    Fvector p;
    p.lerp(m_lane[i], m_lane[j], x - float(i));
    return p;
}

float CPolterFlame::lane_len() const { return m_lane.empty() ? 0.f : float(m_lane.size() - 1) * lane_step; }

Fvector CPolterFlame::lane_dir(float s) const // level
{
    const float whole = lane_len(), a = std::clamp(s - 0.15f, 0.f, std::max(whole - 0.3f, 0.f));
    Fvector d;
    d.sub(on_lane(std::min(a + 0.3f, whole)), on_lane(a)).y = 0.f;
    if (d.magnitude() < 0.01f)
        return m_dir;
    return d.normalize();
}

// The crack of a dash grows to him and its tip steers after him, what is there stays. Up to so many metres; past him it runs straighter and straighter
// ( docs/POLTERGEIST_DESIGN.md 11.23 B ). every: only each so manieth step looks for walls and the ground
void CPolterFlame::crack_grows(SCrack& C, xr_vector<Fvector>& lane, float share, const Fvector& aim, u32 every) const
{
    while (!C.ends)
    {
        const Fvector p = lane.back();
        const float len = float(lane.size() - 1) * lane_step, dx = aim.x - p.x, dz = aim.z - p.z, dist = _sqrt(dx * dx + dz * dz);
        const float e = angle_normalize_signed(atan2f(dx, dz) - C.h);
        if (!C.past && (dist < 0.45f || (dist < 2.f && _abs(e) > PI_DIV_2)))
        {
            C.past = true;
            C.whole = len + m_p.dash_past;
        }
        const float whole = std::min(C.past ? C.whole : len + dist + m_p.dash_past, m_p.dash_lane.y);
        if (len + lane_step > whole * share + 0.001f)
        {
            C.ends = share >= 1.f;
            return;
        }
        if (C.past)
            C.k *= 0.963f;
        else
            C.k = std::clamp(2.f * _sin(std::clamp(e, -1.5f, 1.5f)) / std::max(dist, 0.6f), -m_p.dash_turn, m_p.dash_turn);
        C.h = angle_normalize_signed(C.h + C.k * lane_step);
        const Fvector d{_sin(C.h), 0.f, _cos(C.h)}, right{d.z, 0.f, -d.x};
        Fvector q;
        q.mad(p, d, lane_step);
        if (lane.size() % every == 0)
        {
            const float far_ = lane_step * float(every) + 0.15f;
            float at;
            bool free_ = !(ray_way(up(p, 0.45f), d, far_, at) && ray_way(up(p, 0.75f), d, far_, at)); // both: a step or a slope is no wall
            for (const float side : {-0.4f, 0.4f})
                free_ = free_ && !ray_way(Fvector().mad(up(p, 1.f), right, side), d, far_, at);
            if (!free_ || !ray_way(up(q, 0.9f), Fvector{0.f, -1.f, 0.f}, 1.7f, at) || _abs(0.9f - at) > 0.65f)
            {
                C.ends = true;
                return;
            }
            q.y += 0.9f - at;
        }
        lane.push_back(q);
    }
}

// Is there room for a curve, on the side he runs to or else on the other one? It is laid out once for that, then grows with him
bool CPolterFlame::curve_starts(float now)
{
    const CActor* A = Actor();
    if (!m_p.dash_curve || !A)
        return false;
    const Fvector core = m_object->nlc_brain().core(), aim = surge_to(m_tell, m_p.dash_speed, m_p.dash_lead), v = nlc_polter::his_speed();
    const float dist = core.distance_to_xz(aim);
    float at;
    if (dist < 2.5f || dist + m_p.dash_past_least > m_p.dash_lane.y || !ray_way(core, Fvector{0.f, -1.f, 0.f}, 4.f, at))
        return false;
    const float h = atan2f(aim.x - core.x, aim.z - core.z), aside = v.x * _cos(h) - v.z * _sin(h);
    float side = _abs(aside) > 0.5f ? (aside > 0.f ? 1.f : -1.f) : m_rnd.randF() < 0.5f ? -1.f : 1.f;
    const float off = std::min(m_rnd.randF(m_p.dash_angle.x, m_p.dash_angle.y), 2.f * atan2f(4.f, dist)); // never further than 2 m beside the straight way
    for (u32 i = 0; i < 2; ++i, side = -side)
    {
        SCrack C;
        C.h = angle_normalize_signed(h + side * off);
        const SCrack first = C;
        m_lane.assign(1, up(core, -at));
        crack_grows(C, m_lane, 1.f, aim, 3);
        if (!C.past || !lane_ends() || lane_len() < C.whole - m_p.dash_past + m_p.dash_past_least || lane_len() < m_p.dash_lane.x)
            continue;
        m_crack = first;
        m_dir.set(_sin(first.h), 0.f, _cos(first.h));
        m_lane.assign(1, up(core, -at));
        return true;
    }
    return false;
}

// back to where it can stay
bool CPolterFlame::lane_ends()
{
    for (; m_lane.size() > 10; m_lane.pop_back())
    {
        const Fvector end = m_lane.back();
        Fvector pos;
        u32 node;
        if (!ai().level_graph().valid_vertex_position(end) || !m_object->nlc_point_on_map(end, pos, node) || pos.distance_to(end) > 1.f)
            continue;
        m_lane.back() = pos;
        return true;
    }
    return false;
}

//////////////////////////////////////////////////////////////////////////
// Dash: the flame itself, along a straight free lane that ends beside him. No body, so no clip
//////////////////////////////////////////////////////////////////////////
bool CPolterFlame::dash_starts(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    CActor* A = Actor();
    const bool forced = m_force_dash;
    if (!m_p.dash || m_p.dash_power <= 0.f || !B.allowed(CPolterBrain::eDash) || !A || A->Holder() || !B.knows() || (!forced && now < m_next_dash))
        return false;
    const Fvector core = m_object->Position(), him = A->Position();
    const float dist = core.distance_to_xz(him);
    if (!dash_range(dist) || _abs(him.y - m_object->m_current_position.y) > 1.2f)
        return false;
    if (!forced && m_rnd.randF() > (dist < m_p.surge_from ? m_p.dash_chance : m_p.dash_chance_far))
    {
        m_next_dash = now + 1.5f; // it thinks of it again a little later
        return false;
    }
    m_tell = m_p.dash_tell + m_p.dash_tell_far * std::clamp((dist - 10.f) / 10.f, 0.f, 1.5f);
    const float hits = now + m_tell + dist / m_p.dash_speed;
    if (!nlc_polter::lands_free(hits, B.params().gap))
        return false;
    const bool bends = curve_starts(now);
    // straight: to where he will be, as the curve; past him too, if he stops
    const Fvector aim = bends ? him : surge_to(m_tell, m_p.dash_speed, m_p.dash_lead);
    const float to_him = std::max(dist - core.distance_to_xz(aim), 0.f);
    if (!bends)
        surge_path(aim, to_him + std::max(m_p.dash_past, m_p.dash_past_least + path_step), m_p.dash_lane.y);
    // room for all of it, and the end has to be a place where it can stay. As far behind him as that goes
    const Fvector right{m_dir.z, 0.f, -m_dir.x};
    const size_t least = size_t(std::ceil(std::max(core.distance_to_xz(aim) + to_him + m_p.dash_past_least, m_p.dash_lane.x) / path_step));
    bool found = bends;
    for (; !found && m_path.size() > least; m_path.pop_back())
    {
        const Fvector end = m_path.back();
        bool free_ = true;
        for (const float side : {-0.4f, 0.4f})
        {
            Fvector a, b;
            a.mad(up(m_path.front(), 1.f), right, side);
            b.mad(up(end, 1.f), right, side);
            Fvector d;
            d.sub(b, a);
            const float len = d.magnitude();
            float at;
            free_ = free_ && !ray_way(a, d.div(len), len + 0.3f, at);
        }
        Fvector pos;
        u32 node;
        if (!free_ || !ai().level_graph().valid_vertex_position(end) || !m_object->nlc_point_on_map(end, pos, node) || pos.distance_to(end) > 1.f)
            continue;
        m_path.back() = pos;
        found = true;
        break;
    }
    if (!found)
    {
        if (forced)
            POLTER_LOG(m_object, "no lane for a dash, he is %.1f m away", dist);
        m_next_dash = std::max(m_next_dash, now + 0.7f); // each look costs a few dozen rays
        return false;
    }
    m_bends = bends;
    if (!bends)
    {
        m_lane.clear();
        const float whole = float(m_path.size() - 1) * path_step;
        for (float s = 0.f; s < whole - 0.05f; s += lane_step)
        {
            const float x = s / path_step;
            const size_t i = std::min(size_t(x), m_path.size() - 2);
            m_lane.push_back(Fvector().lerp(m_path[i], m_path[i + 1], x - float(i)));
        }
        m_lane.push_back(m_path.back());
    }
    const float way = bends ? 0.f : lane_len();
    m_force_dash = false;
    nlc_polter::lands(hits);
    m_dash_hits = hits;
    B.take(CPolterBrain::eDash, bends ? "a curve" : "a free lane");
    B.stop_going();
    B.far_over();
    B.still(m_tell + way / m_p.dash_speed + m_p.dash_gather + 0.2f);
    m_state = eTell;
    m_since = m_dash_at = now;
    m_dash_end = -100.f;
    m_struck = m_on_foot = false;
    m_was = core;
    m_front = 0.f;
    m_trail.clear();
    m_next_dash = now + m_p.dash_pause;
    nlc_snd::starts(m_snd_crack, m_object, m_object->Position(), 1.f, nlc_snd::pitch_for(m_snd_crack, m_tell), Fvector2{6.f, 60.f});
    return true;
}

bool CPolterFlame::carries(Fvector& at) const
{
    if (m_state != eDash || m_lane.empty())
        return false;
    at = on_lane(m_front);
    return true;
}

// It takes a live grenade with it: that bursts on its way and the dash ends there ( docs/POLTERGEIST_DESIGN.md 11.26 )
bool CPolterFlame::dash_grenade(const Fvector& core)
{
    if (!m_p.dash_grenade || m_p.dash_grenade_r <= 0.f)
        return false;
    // its way in this frame, 20 m/s are 0.7 m at 30 pictures a second
    Fvector way, mid;
    way.sub(core, m_was);
    const float l = way.square_magnitude();
    mid.mad(m_was, way, 0.5f);
    static xr_vector<CObject*> near_ones;
    Level().ObjectSpace.GetNearest(near_ones, mid, m_p.dash_grenade_r + 0.5f * _sqrt(l), m_object);
    for (CObject* O : near_ones)
    {
        CGrenade* G = smart_cast<CGrenade*>(O);
        if (!G)
            continue;
        Fvector to, near_;
        to.sub(O->Position(), m_was);
        near_.mad(m_was, way, l > EPS ? std::clamp(to.dotproduct(way) / l, 0.f, 1.f) : 1.f);
        const float d = near_.distance_to(O->Position());
        if (d > m_p.dash_grenade_r || !nlc_polter::free_static(near_, up(O->Position(), 0.1f)))
            continue;
        // where it can stay, not further back than it has come
        Fvector pos;
        u32 node;
        float s = m_front;
        bool stays = false;
        for (; s > 0.f && !stays; s -= lane_step)
        {
            const Fvector at = on_lane(s);
            stays = ai().level_graph().valid_vertex_position(at) && m_object->nlc_point_on_map(at, pos, node) && pos.distance_to(at) < 1.f;
        }
        if (!stays)
            return false;
        if (!G->nlc_set_off("a dash"))
            continue;
        m_object->m_current_position = pos;
        POLTER_LOG(m_object, "its dash sets off %s, %.1f m from its core, and ends after %.1f m", O->cNameSect().c_str(), d, m_front);
        return true;
    }
    return false;
}

void CPolterFlame::dash_frame(float now, float dt)
{
    const float t = now - m_since;
    if (m_state == eTell)
    {
        nlc_snd::moves(m_snd_crack, m_object->Position());
        m_object->nlc_height(1.f, 2.5f * dt);
        if (m_bends && !m_crack.set)
        {
            const float share = std::min(t / grow_time(), 1.f);
            crack_grows(m_crack, m_lane, std::pow(share, 0.8f), surge_to(m_tell - t, m_p.dash_speed, m_p.dash_lead), 1);
            if (share >= 1.f) // from here on it stands still
            {
                m_crack.set = true;
                if (!lane_ends() || (!m_crack.past && lane_len() < 3.f)) // something is in its way, or he has run too far: then it goes as far as the crack came
                {
                    nlc_polter::lands_not(m_dash_hits);
                    m_next = std::max(m_next, now + m_p.pause.x);
                    POLTER_LOG(m_object, "no dash, its lane ends after %.1f m", lane_len());
                    surge_end();
                    return;
                }
                if (!m_crack.past)
                    POLTER_LOG(m_object, "its lane ends before him, after %.1f m", lane_len());
                m_object->nlc_brain().still(m_tell - t + lane_len() / m_p.dash_speed + m_p.dash_gather + 0.3f);
            }
        }
        if (t < m_tell)
            return;
        m_state = eDash;
        m_since = now;
        m_was = m_object->Position();
        m_snd_crack.stop();
        // loudest 0.34 s after its beginning: then it is beside him
        const CActor* A = Actor();
        const float past = A ? std::min(m_was.distance_to(A->Position()), lane_len()) / m_p.dash_speed : 0.34f;
        nlc_snd::starts(m_snd_dash, m_object, m_was, 1.f, std::clamp(0.34f / std::max(past, 0.05f), 0.75f, 1.3f), Fvector2{6.f, 70.f});
        return;
    }
    if (m_state == eDash)
    {
        const float whole = lane_len(), slow = 0.09f; // the first metre
        m_front = std::min(m_p.dash_speed * (t < slow ? t * t / (2.f * slow) : t - 0.5f * slow), whole);
        m_dir = lane_dir(m_front);
        const Fvector core = up(on_lane(m_front), m_object->m_height);
        nlc_snd::moves(m_snd_dash, core);
        if (dash_grenade(core))
        {
            m_was = core;
            m_state = eGather; // the blast lays it open a moment later: blast(), takes()
            m_since = m_dash_end = m_dash_blown = now;
            m_next = std::max(m_next, now + m_p.dash_gather + m_rnd.randF(m_p.pause.x, m_p.pause.y) * 0.5f);
            return;
        }
        CActor* A = Actor();
        if (!m_struck && A && A->g_Alive() && !m_object->get_actor_ignore())
        {
            // how near its way in this frame came to him
            Fvector way, to;
            way.sub(core, m_was);
            to.sub(chest(A), m_was);
            const float l = way.square_magnitude();
            Fvector near_;
            near_.mad(m_was, way, l > EPS ? std::clamp(to.dotproduct(way) / l, 0.f, 1.f) : 1.f);
            if (near_.distance_to(chest(A)) < 1.f && nlc_polter::free_line(m_object, near_, chest(A)))
            {
                m_struck = true;
                nlc_polter::lands(now);
                nlc_polter::burn(m_object, near_, m_p.dash_power);
                nlc_polter::push_him(m_dir, m_p.dash_push.x, m_p.dash_push.y);
            }
        }
        // a point for every 0.16 m, however far it came in this frame
        if (m_trail.empty())
            m_trail.push_back({now, core, m_dir, m_front});
        const STrail last = m_trail.back();
        const float far_ = last.p.distance_to(core);
        for (float d = 0.16f; d <= far_; d += 0.16f)
        {
            STrail T;
            T.p.lerp(last.p, core, d / far_);
            T.at = last.at + (now - last.at) * d / far_;
            T.d = m_dir;
            T.s = last.s + (m_front - last.s) * d / far_;
            m_trail.push_back(T);
        }
        m_was = core;
        if (m_front < whole)
            return;
        m_state = eGather;
        m_since = m_dash_end = now;
        m_object->m_current_position = m_lane.back();
        m_next = std::max(m_next, now + m_p.dash_gather + m_rnd.randF(m_p.pause.x, m_p.pause.y) * 0.5f);
        nlc_polter::ring(core, 0.45f, 7.f, 0.3f, 0.3f);
        POLTER_LOG(m_object, "dashed %.1f m%s%s, gathers for %.1f s", whole, m_bends ? " in a curve" : "", m_struck ? " into him" : ", he stepped aside", m_p.dash_gather);
        return;
    }
    if (t >= m_p.dash_gather)
        surge_end();
}

void CPolterFlame::surge_frame(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    CActor* A = Actor();
    if (!A || !A->g_Alive() || m_on_foot == m_object->is_hidden() || B.fading() || m_object->get_actor_ignore() || !m_object->is_ability_enabled())
    {
        m_row = 0;
        surge_end();
        return;
    }
    if (m_state == eBlow)
    {
        blow_frame(now);
        return;
    }
    if (m_state >= eTell)
    {
        dash_frame(now, Device.fTimeDelta);
        return;
    }
    const float t = now - m_since;
    if (m_state == eBreath)
    {
        nlc_snd::moves(m_snd_breath, m_object->Position());
        if (m_p.tell && !m_on_foot)
            m_object->nlc_height(m_p.tell_low, 1.6f / m_breath * Device.fTimeDelta);
        if (m_on_foot && !m_clip && t >= m_breath - throw_at)
        {
            m_clip = true;
            m_object->nlc_clip(eAnimAttackRun);
        }
        if (!m_aimed) // its low flames follow him until it settles; from there on a step aside helps
        {
            const Fvector to = surge_to(m_breath - t, m_p.speed, m_p.lead), him = B.knows() || m_on_foot ? A->Position() : B.him();
            surge_path(turned(to, std::min(Device.fTimeDelta, 0.1f)), std::max(B.core().distance_to_xz(him) - B.core().distance_to_xz(to), 0.f) + 1.f, m_p.reach); // past him too, if he stops
            m_aimed = t >= m_breath - m_p.aim;
        }
        line_burns(now);
        if (t < m_breath)
            return;
        m_state = eRuns;
        m_since = now;
        m_front = 0.f;
        if (m_p.tell && !m_on_foot)
            m_object->nlc_height(1.f, 0.f); // it rises again by itself
        m_snd_breath.stop();
        if (m_runs.size() > 3)
            m_runs.erase(m_runs.begin());
        m_runs.push_back({m_path, m_dir, now, 0, ++m_strip, {}, 0.f});
        for (const SLow& F : m_low_line)
            if (F.on)
            {
                SLow one = F;
                one.stays = false; // only where a patch of ground_catches will hurt
                const Fvector right{m_dir.z, 0.f, -m_dir.x};
                for (size_t i = m_path.size() < 4 ? 0 : 2; i < m_path.size() && !one.stays; i += 2)
                    one.stays = F.p.distance_to_xz(Fvector().mad(m_path[i], right, m_p.width * (i & 2 ? 0.16f : -0.16f))) < m_p.ground.radius;
                m_runs.back().low.push_back(one);
            }
        m_low_line.clear();
        if (m_snd_surge.n) // it goes with the wall of flames; the last one of the row may still be heard
            nlc_snd::starts(m_snd_surge.s[++m_snd_n % m_snd_surge.n], m_object, B.core(), 1.f, m_rnd.randF(0.95f, 1.05f), Fvector2{6.f, 70.f});
        return;
    }
    const float whole = float(m_path.size() - 1) * path_step, s = t * m_p.speed, was = std::exchange(m_front, s) - 0.5f; // from there on it is new
    if (m_snd_surge.n && !m_path.empty())
        nlc_snd::moves(m_snd_surge.s[m_snd_n % m_snd_surge.n], up(m_path[std::min(size_t(std::max(s, 0.f) / path_step), m_path.size() - 1)], 0.7f));
    if (!m_struck && whole > 0.f)
    {
        Fvector d;
        d.sub(A->Position(), m_path.front());
        const float along = d.x * m_dir.x + d.z * m_dir.z, side = _abs(d.x * m_dir.z - d.z * m_dir.x);
        if (along > -0.3f && along >= was && along <= std::min(s, whole) + 0.4f && side < m_p.width * 0.5f + 0.25f)
        {
            const Fvector& g = m_path[std::clamp(int(along / path_step + 0.5f), 0, int(m_path.size()) - 1)];
            const float h = A->Position().y - g.y;
            if (h > -1.f && h < m_p.height && nlc_polter::free_line(m_object, up(g, 0.4f), chest(A)))
            {
                m_struck = true;
                nlc_polter::lands(now);
                nlc_polter::burn(m_object, up(g, 0.4f), m_p.power * (m_row_hits ? m_p.again_k : 1.f));
                ++m_row_hits;
                POLTER_LOG(m_object, "the surge catches him %.1f m from it, no. %u of this row", along, m_row_hits);
            }
        }
    }
    if (s > whole + 0.5f)
    {
        ++m_surges;
        POLTER_LOG(m_object, "the surge ran %.1f m%s, the ground burns for %.0f s", whole, m_struck ? "" : " and missed him", m_p.ground.seconds);
        if (m_row)
        {
            --m_row;
            const float way = B.core().distance_to(A->Position()) / m_p.speed;
            float breath = std::max(m_p.row_gap, m_on_foot ? throw_at : 0.f);
            for (u32 i = 0; i < 12 && !nlc_polter::lands_free(now + breath + way, B.params().gap); ++i)
                breath += 0.05f;
            if (B.line() && nlc_polter::lands_free(now + breath + way, B.params().gap) && (!m_on_foot || (B.bare_left() > breath + 0.3f && way * m_p.speed > m_p.bare_near)))
            {
                nlc_polter::lands(now + breath + way);
                m_breath = breath;
                POLTER_LOG(m_object, "and another one, in %.2f s", breath);
                surge_start(now);
                return;
            }
        }
        surge_end();
    }
}

// The ground burns where it has been, a moment later: who has jumped over it does not land in it. Now left, now right of its middle
void CPolterFlame::ground_catches(float now)
{
    if (m_p.ground.seconds <= 0.f)
        return;
    for (size_t n = 0; n < m_runs.size(); ++n)
    {
        SRun& R = m_runs[n];
        const float s = (now - R.at - m_p.ground_late) * m_p.speed;
        if (s < 0.f || (n + 1 < m_runs.size() && m_runs[n + 1].lit)) // the next strip has put this one out
            continue;
        const Fvector right{R.dir.z, 0.f, -R.dir.x};
        nlc_burning::SHow how = m_p.ground;
        how.bed = m_p.one_fire; // its low flames burn on here
        for (; R.lit < R.path.size() && float(R.lit) * path_step <= s; R.lit += 2)
            if (R.lit > 1 || R.path.size() < 4)
            {
                for (size_t old = 0; old < n; ++old)
                    if (m_runs[old].out <= 0.f)
                        m_runs[old].out = now;
                nlc_burning::light(m_object->ID(), R.strip, up(Fvector().mad(R.path[R.lit], right, m_p.width * (R.lit & 2 ? 0.16f : -0.16f)), 0.03f), how);
            }
    }
}

void CPolterFlame::surge_end()
{
    if (m_state == eIdle)
        return;
    const EState was = std::exchange(m_state, eIdle);
    const float now = Device.fTimeGlobal;
    m_snd_breath.stop();
    m_snd_crack.stop();
    CPolterBrain& B = m_object->nlc_brain();
    if (was == eBlow)
    {
        B.done(CPolterBrain::eBlow);
        return;
    }
    if (was >= eTell)
    {
        if (m_dash_end < m_dash_at)
            m_dash_end = now;
        B.done(CPolterBrain::eDash);
        return;
    }
    const auto dies = [&](const SLow& F) {
        if (F.on && m_low_left.size() < 160)
            m_low_left.push_back({F.p, now, F.s, F.seed, true});
    };
    for (const SLow& F : m_low_line) // it breathed in for nothing
        dies(F);
    m_low_line.clear();
    if (was == eRuns && !m_runs.empty()) // cut short: no flames that would not hurt
    {
        SRun& R = m_runs.back();
        R.path.resize(std::min(R.path.size(), size_t((now - m_since) * m_p.speed / path_step) + 1));
        const float end = float(R.path.size()) * path_step;
        for (const SLow& F : R.low)
            if (F.s > end)
                dies(F);
        R.low.erase(std::remove_if(R.low.begin(), R.low.end(), [end](const SLow& F) { return F.s > end; }), R.low.end());
    }
    m_next = now + m_rnd.randF(m_p.pause.x, m_p.pause.y);
    B.done(CPolterBrain::eSurge);
}

//////////////////////////////////////////////////////////////////////////
// Overfed
//////////////////////////////////////////////////////////////////////////
void CPolterFlame::feed(u16 shooter)
{
    if (!m_object->g_Alive() || !m_object->is_hidden() || !m_p.feed)
        return;
    const float now = Device.fTimeGlobal;
    if (now > m_fed_until)
        POLTER_LOG(m_object, "fire feeds it, %.0f%%", m_fed * 100.f);
    const bool again = m_fed_until > now + 0.2f; // hundreds of drops a second
    m_fed_until = now + 0.25f;
    m_fed_last = now;
    if (!again && Actor() && shooter == Actor()->ID())
        m_object->nlc_felt();
}

void CPolterFlame::fuel(float units, float strength)
{
    const float now = Device.fTimeGlobal;
    if (!m_object->is_hidden())
    {
        m_object->conditions().ChangeHealth(-units * strength / m_p.fuel_body);
        return;
    }
    if (!m_p.feed || m_swell_since > 0.f)
        return;
    if (now - m_fed_last > 1.f)
        POLTER_LOG(m_object, "the flamethrower feeds it, %.0f%%", m_fed * 100.f);
    m_fed = std::min(m_fed + units / m_p.feed_units, 1.f);
    m_fed_last = now;
}

// He has stopped half way: a small one, it burns in the open for a moment
void CPolterFlame::half_burst(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    const Fvector c = B.core();
    POLTER_LOG(m_object, "half overfed ( %.0f%% ), it bursts", m_fed * 100.f);
    m_fed = m_fed_until = 0.f;
    if (m_state != eIdle)
        surge_end();
    nlc_polter::sparks(c, 50, 5.f, 1.2f, {1.f, 0.58f, 0.2f, 1.f}, 0.8f);
    nlc_polter::ring(c, 0.5f, 6.f, 0.3f, 0.3f);
    sound(m_snd_half, c, 1.f, 1.f);
    m_object->nlc_fall(1.8f);
    m_opened_at = -100.f;
    nlc_polter::open_hurts(m_object, m_p.half_hurt);
    B.exposed("half overfed", m_p.half_open, false);
}

void CPolterFlame::explode(float now)
{
    CPolterBrain& B = m_object->nlc_brain();
    CActor* A = Actor();
    m_fed = m_fed_until = m_swell_since = 0.f;
    m_boom = B.core();
    m_boom_at = now;
    m_patches.clear();
    for (u32 i = 0; i < 9; ++i) // where it goes on burning for a while: only to look at
    {
        const float a = PI_MUL_2 * (float(i) + m_rnd.randF()) / 9.f, r = m_rnd.randF(0.5f, 2.4f);
        const Fvector d{_cos(a), 0.f, _sin(a)};
        float at;
        if (ray(m_boom, d, r + 0.2f, at))
            continue;
        Fvector p;
        p.mad(m_boom, d, r);
        if (ray(p, Fvector{0.f, -1.f, 0.f}, 4.f, at))
            m_patches.push_back(up(p, 0.04f - at));
    }
    m_snd_swell.stop();
    m_snd_boom.play(m_object, m_boom, 1.f, 1.f, Fvector2{10.f, 130.f});
    if (m_p.boom_look)
        boom_starts(now);
    else
        nlc_polter::wave(m_boom, 1.2f, nlc_polter::dust_color(nlc_polter::soft_ground(m_object->m_current_position)));

    float power = 0.f, dist = 100.f;
    if (A && A->g_Alive() && !m_object->get_actor_ignore())
    {
        const Fvector to = chest(A);
        dist = m_boom.distance_to(to);
        if (dist < m_p.boom_radius && nlc_polter::free_line(m_object, m_boom, to))
        {
            power = m_p.boom_power * (1.f - 0.7f * std::clamp((dist - 1.5f) / std::max(m_p.boom_radius - 1.5f, 0.1f), 0.f, 1.f));
            nlc_polter::lands(now);
            nlc_polter::burn(m_object, m_boom, power);
        }
        if (m_p.boom_look)
            m_hits_at = dist < m_p.boom_reach.y && nlc_polter::free_line(m_object, m_boom, to) ? now + m_p.boom_late + wave_time(m_p.boom_wave, dist - wave_from) : 0.f;
        if (m_hits_at <= 0.f && dist < 15.f) // no wave comes to him
            A->Cameras().AddCamEffector(xr_new<CMonsterEffectorHit>(0.6f, 5.f * (1.f - dist / 15.f), 6.f, 1.f));
    }
    POLTER_LOG(m_object, "explodes, he is %.1f m away, burn %.2f", dist, power);
    m_object->nlc_fall(0.f); // it stands in it
    m_opened_at = -100.f;
    nlc_polter::open_hurts(m_object, m_p.open_hurt);
    B.exposed("overfed", m_p.bare_time, true);
    if (m_p.boom_look)
        m_object->nlc_comes(0.22f, 0.40f); // the ball of fire hides it
}

float CPolterFlame::sucks(float now) const
{
    return m_p.boom_look && m_swell_since > 0.f ? step(m_p.warn - 0.22f, m_p.warn - 0.02f, now - m_swell_since) : 0.f;
}
float CPolterFlame::body_heat(float now) const { return m_swell_since > 0.f ? 0.5f + 0.4f * sucks(now) : 1.f; }

// what the wave runs along and into
void CPolterFlame::boom_starts(float now)
{
    nlc_polter::sparks(m_boom, 110, 9.f, 2.f, {1.f, 0.62f, 0.25f, 1.f}, 1.3f, 0.016f);
    m_ring_dust = nlc_polter::dust_color(nlc_polter::soft_ground(m_object->m_current_position));
    float at;
    m_ring_due = 0.f;
    m_ring_rain = g_pGamePersistent ? g_pGamePersistent->Environment().nlc_rain_density_base : 0.f;
    m_ring_rain = m_ring_rain <= 0.02f || ray(m_boom, Fvector{0.f, 1.f, 0.f}, 40.f, at) ? 0.f : std::min(m_ring_rain * 1.6f, 1.f); // not under a roof
    m_ring_mid = m_object->m_current_position.y;
    for (u32 i = 0; i < ring_n; ++i)
    {
        const float w = ring_angle(i);
        const Fvector d{_cos(w), 0.f, _sin(w)};
        const Fvector from{m_boom.x, m_ring_mid + 0.5f, m_boom.z};
        m_ring_to[i] = ray(from, d, 5.5f, at) ? std::max(at - 0.3f, 0.f) : 5.5f;
        const Fvector end = Fvector().mad(from, d, m_ring_to[i]);
        m_ring_y[i] = ray(end, Fvector{0.f, -1.f, 0.f}, 2.f, at) ? end.y - at : m_ring_mid;
    }
    m_loose.clear();
    if (m_p.boom_loose > 0.f)
    {
        static xr_vector<CObject*> near_;
        near_.clear();
        Level().ObjectSpace.GetNearest(near_, m_boom, m_p.boom_loose, nullptr);
        for (CObject* O : near_)
            if (nlc_polter::loose(O) && m_loose.size() < 24)
                m_loose.push_back({O->ID(), now + m_p.boom_late + wave_time(m_p.boom_wave, O->Position().distance_to(m_boom) - wave_from)});
    }
    if (g_pGamePersistent)
        g_pGamePersistent->GrassBendersAddExplosion(m_object->ID(), m_boom, {0.f, -99.f, 0.f}, 1.33f, 5.f, ps_ssfx_grass_interactive.w, 6.5f);
}

void CPolterFlame::boom_frame(float now)
{
    if (m_hits_at > now + 3.f || now < m_boom_at) // the time has jumped
    {
        m_hits_at = 0.f;
        m_loose.clear();
    }
    CActor* A = Actor();
    if (m_hits_at > 0.f && now >= m_hits_at)
    {
        m_hits_at = 0.f;
        if (A && A->g_Alive() && !A->Holder() && nlc_polter::free_line(m_object, m_boom, chest(A))) // he may have found cover meanwhile
        {
            Fvector d;
            d.sub(A->Position(), m_boom).y = 0.f;
            const float dist = d.magnitude(), k = step(m_p.boom_reach.y, m_p.boom_reach.x, dist);
            if (dist < 0.05f)
                d.set(0.f, 0.f, 1.f);
            if (m_p.boom_push > 0.f && k > 0.1f) // on top of how he runs, or it would stop him
            {
                Fvector v = nlc_polter::his_speed();
                v.mad(d.normalize_safe(), m_p.boom_push * k).y = 0.f;
                if (const float speed = v.magnitude(); speed > 0.05f)
                    nlc_polter::push_him(v.div(speed), speed, 0.9f * k);
            }
            A->Cameras().AddCamEffector(xr_new<CMonsterEffectorHit>(0.6f, 5.f * k, 6.f, 1.f));
            POLTER_LOG(m_object, "its wave reaches him after %.2f s, %.1f m away", now - m_boom_at, dist);
        }
    }
    for (size_t i = m_loose.size(); i--;)
    {
        if (now < m_loose[i].at)
            continue;
        CObject* O = Level().Objects.net_Find(m_loose[i].id);
        m_loose.erase(m_loose.begin() + i);
        if (!O || !nlc_polter::loose(O) || !nlc_polter::free_static(up(m_boom, 0.2f), up(O->Position(), 0.15f)))
            continue;
        CPhysicsShell* S = smart_cast<CPhysicsShellHolder*>(O)->PPhysicsShell();
        Fvector v;
        v.sub(O->Position(), m_boom).y = 0.f;
        v.normalize_safe().mul(5.5f).y = 3.f;
        const float mass = S->getMass(), speed = v.magnitude() * std::min(1.f, 6.f / std::max(mass, 0.1f)); // the heavy ones hardly move
        S->Enable();
        S->applyImpulse(v.normalize(), speed * mass);
    }
}

// only the place is known here. How hard it is comes with the hit, a moment later: takes()
void CPolterFlame::blast(const Fvector& pos, float radius, bool rocket)
{
    if (!m_object->g_Alive() || radius < 1.f)
        return;
    const Fvector core = m_object->nlc_brain().core();
    const float reach = rocket ? m_p.blast_rocket : m_p.blast_all, dist = pos.distance_to(core);
    float at;
    if (reach <= 0.f || dist > reach)
        return;
    const Fvector from = up(pos, 0.1f);
    Fvector d;
    d.sub(core, from);
    const float len = d.magnitude();
    if (len > 0.05f && ray(from, d.div(len), len, at))
        return;
    const float now = Device.fTimeGlobal;
    if (!rocket && now - m_dash_blown < 0.6f)
        m_blast_own = true;
    else if (now - m_blast_at > 1.5f)
        m_blast_own = false;
    m_blast_at = now;
    m_blast_rocket = rocket;
}

bool CPolterFlame::takes(SHit& H)
{
    const bool hidden = m_object->is_hidden();
    const float now = Device.fTimeGlobal, part = m_object->conditions().nlc_health_hit_part(H.hit_type);
    float k = m_object->conditions().GetHitImmunity(H.hit_type);
    if (H.hit_type == ALife::eHitTypeBurn && hidden && m_p.feed)
    {
        feed(H.who ? H.who->ID() : u16(-1));
        return true;
    }
    if (H.hit_type == ALife::eHitTypeBurn)
        return m_burnt.takes(m_object, H, now);
    if (H.hit_type != ALife::eHitTypeExplosion || part < EPS)
        return false;
    CPolterBrain& B = m_object->nlc_brain();
    // the harder it hits the hidden one, the longer its body is seen. Reckoned before the cut below
    // a blast hits three things a frame: in a full room its wave may come late
    if (now - m_blast_at < (m_blast_own ? 1.5f : 0.6f) && now - m_opened_at > 0.6f)
    {
        const float share = H.power * m_p.blast_k * m_p.blast_immunity * part * (m_blast_rocket ? m_p.blast_rocket_k : 1.f);
        float seconds = std::min(m_p.blast_open.x + m_p.blast_open.y * share, m_blast_rocket ? m_p.blast_most.y : m_p.blast_most.x);
        const bool own = hidden && m_blast_own && m_p.dash_grenade_open > 0.f; // it ran into that one
        if (own)
            seconds = std::max(seconds, m_p.dash_grenade_open);
        string128 why;
        xr_sprintf(why, "a close blast, %.2f of its health%s, %.1f s", share, m_blast_rocket ? " ( launcher )" : own ? " ( its own dash )" : "", seconds);
        if (share < m_p.blast_least && !own)
            POLTER_LOG(m_object, "a blast, too weak to lay it open: %.2f", share);
        else if (hidden)
        {
            m_opened_at = now;
            m_blast_own = false;
            m_object->nlc_fall(1.8f);
            if (m_state != eIdle)
                surge_end();
            B.exposed(why, seconds, false);
            k = m_object->conditions().GetHitImmunity(H.hit_type); // of the body now
        }
        else if (const float most = std::max(m_p.blast_most.x, m_p.blast_most.y) - B.bare_for(); !B.bare_for_good() && (B.fading() || std::min(seconds, most) > B.bare_left() + 0.1f) && most > 0.1f)
            B.exposed(why, std::min(seconds, most), false); // it cannot be held open with grenades
    }
    if (k * part < EPS || (!hidden && now - m_opened_at > 0.6f))
        return false;
    // as on a hidden one, also by the blast that has just laid it open. It shows itself first, it does not die unseen
    H.power = std::min(H.power * m_p.blast_k * m_p.blast_immunity / k, std::max(m_object->GetfHealth() + m_object->conditions().nlc_pending_health() - 0.05f, 0.f) / (k * part));
    return H.power < 0.0001f;
}

//////////////////////////////////////////////////////////////////////////
bool CPolterFlame::frame(float now, float dt)
{
    const bool alive = m_object->g_Alive();
    // only fire finds the hidden one, bullets fly through
    static xr_vector<CBulletManager::SNlcHeld> list;
    list.clear();
    if (alive && m_object->is_hidden() && m_p.feed)
        list.push_back({m_object->ID(), m_object->ID(), m_object->nlc_brain().core(), m_p.feed_radius * (1.f + 0.5f * fed()), 1.f, Device.dwTimeGlobal, feed_part, {0.f, 1.f, 0.f}});
    CBulletManager::nlc_held_set(m_object->ID(), list);
    if (alive && dt > 0.f)
    {
        CPolterBrain& B = m_object->nlc_brain();
        const bool hidden = m_object->is_hidden();
        const float feels = !hidden ? 0.f : B.busy() ? 1.f : std::clamp(B.senses(), 0.f, 1.f);
        m_feels += std::clamp(feels - m_feels, -2.f * dt, 2.f * dt);
        eye_frame(now, dt, hidden);
        if (!hidden)
        {
            if (m_swell_since > 0.f)
            {
                m_snd_swell.stop();
                m_object->nlc_threat(false);
            }
            m_fed = m_swell_since = 0.f;
        }
        else if (m_swell_since > 0.f)
        {
            if (!m_snd_swell._feedback() && now - m_swell_since < 0.15f)
                nlc_snd::starts(m_snd_swell, m_object, m_object->Position(), 1.f, nlc_snd::pitch_for(m_snd_swell, m_p.warn), Fvector2{6.f, 70.f});
            else
                nlc_snd::moves(m_snd_swell, m_object->Position());
            m_object->nlc_height(0.f, 3.f * dt); // its body stands in the flames
            if (CActor* A = Actor(); A && m_p.boom_look && !m_dark && now - m_swell_since >= m_p.warn - 0.24f)
            {
                m_dark = true;
                if (const float d = A->Position().distance_to(B.core()); d < 18.f && B.line())
                    A->Cameras().AddPPEffector(xr_new<CPolterDark>(m_swell_since + m_p.warn - now, 0.72f * step(18.f, 9.f, d)));
            }
            if (now - m_swell_since >= m_p.warn)
                explode(now);
        }
        else
        {
            if (m_fed < 1.f) // full: from a save, or the console
                m_fed = std::clamp(m_fed + (now < m_fed_until ? dt / m_p.feed_time : now - m_fed_last > m_p.feed_hold ? -dt / m_p.feed_fade : 0.f), 0.f, 1.f);
            if (m_fed >= 0.5f && m_fed < 1.f && now - m_fed_last > 1.2f && now - m_fed_last < m_p.feed_hold)
                half_burst(now);
            else if (m_fed >= 1.f)
            {
                if (m_state != eIdle)
                    surge_end();
                m_swell_since = now;
                B.still(m_p.warn + 0.2f);
                B.stop_going();
                m_object->nlc_threat(true);
                nlc_polter::lands(now + m_p.warn); // the others wait for it
                m_dark = false;
                POLTER_LOG(m_object, "overfed, it explodes in %.1f s", m_p.warn);
            }
        }
        if (m_state != eIdle)
            surge_frame(now);
    }
    if (m_p.boom_look)
        boom_frame(now);
    if (alive)
        ground_catches(now);
    draw(now, dt);
    balls_frame(now, dt, alive && m_object->is_hidden());
    return alive || (now - m_dead_at < dead_time) || now - m_boom_at < boom_time;
}

//////////////////////////////////////////////////////////////////////////
// What is seen of it
//////////////////////////////////////////////////////////////////////////
void CPolterFlame::light(const Fvector& p, float range, float k, float dt, bool snap, float white)
{
    // from the body to the core and back it glides
    if (snap || m_light_k < 0.02f || m_light_p.distance_to(p) > 6.f)
        m_light_p = p;
    else
        m_light_p.lerp(Fvector(m_light_p), p, 1.f - std::exp(-9.f * dt));
    m_light_r = snap ? range : m_light_r + (range - m_light_r) * (1.f - std::exp(-9.f * dt));
    m_light_k = k;
    const float eye = m_light_p.distance_to(Device.vCameraPosition);
    if (k < 0.02f || eye > 40.f)
        nlc_polter::light_off(m_light);
    else
        nlc_polter::set_light(m_light, m_light_p, m_light_r, Fvector{k, k * (0.44f + 0.30f * white), k * (0.12f + 0.33f * white)}, eye);
}

void CPolterFlame::draw(float now, float dt)
{
    const nlc_flames::tips kind(m_p.tips);
    const Fvector core = m_object->nlc_brain().core();
    if (core.distance_to(Device.vCameraPosition) > eye_far)
    {
        m_embers.clear();
        if (m_state != eRuns) // the running one is still needed
            m_runs.clear();
        m_shown = core;
        light(core, 1.f, 0.f, dt, true);
        m_dents.clear();
        for (ref_light& L : m_lane_light)
            nlc_polter::light_off(L);
        return;
    }
    const bool hidden = m_object->is_hidden() && m_object->g_Alive(), dashes = m_state == eDash;
    if (dashes || m_shown.distance_to(core) > 4.f)
        m_shown = core;
    else
        m_shown.lerp(Fvector(m_shown), core, 1.f - std::exp(-8.f * dt));
    m_gathers = hidden ? std::min(m_gathers + dt / 0.9f, 1.f) : 0.f;

    // one light for all of it, at what is brightest now
    const float boom = now - m_boom_at;
    const SRun* R = m_runs.empty() ? nullptr : &m_runs.back();
    const float run = R ? now - R->at : 0.f, whole = R ? float(R->path.size()) * path_step / m_p.speed : 0.f;
    if (m_p.boom_look && boom >= 0.f && boom < 0.9f)
        light(up(m_boom, 0.3f), 18.f, 0.55f * (16.f * std::exp(-boom * 13.f) + 10.f * std::exp(-boom * 2.6f)) + 3.f * step(0.35f, 0.9f, boom) * flicker(now, 3.5f), dt, true); // the last one: its burning body
    else if (boom < 0.7f)
        light(up(m_boom, 0.3f), 16.f, 14.f * std::exp(-boom * 5.f) + 2.f, dt, true);
    else if (dashes)
        light(core, 10.f, 6.f * flicker(now, 5.f), dt, true);
    else if (R && run < whole + 0.3f && !R->path.empty())
    {
        const size_t i = std::min(size_t(run * m_p.speed / path_step), R->path.size() - 1);
        light(up(R->path[i], 0.7f), 8.f, 4.5f * flicker(now, 3.5f) * step(whole + 0.3f, whole, run), dt, true);
    }
    else if (hidden)
    {
        const float breath = m_state == eBreath ? std::clamp((now - m_since) / m_breath, 0.f, 1.f) : m_state == eTell ? step(0.f, 0.65f, (now - m_since) / m_tell) : 0.f;
        const float swell = m_swell_since > 0.f ? std::clamp((now - m_swell_since) / m_p.warn, 0.f, 1.f) : 0.f;
        if (const float w = m_p.tell && m_state == eBreath ? step(0.3f, 1.f, breath) : 0.f; w > 0.f) // it flares up white
            light(up(m_shown, 0.25f), 5.f + 6.f * w, (m_p.eye ? 0.10f + 1.05f * m_lit : 0.45f + 0.7f * m_feels) + 7.f * w * w, dt, false, w);
        else
        {
        const float k = (m_p.eye ? 0.10f + 1.05f * m_lit : 0.45f + 0.7f * m_feels) + (m_p.tell && m_state == eBreath ? 0.f : 2.6f * breath * breath) + 2.f * fed();
        light(m_shown, 5.f + 3.f * std::max(breath, fed()), (k + 5.f * swell) * (1.f - 0.8f * sucks(now)) * (0.3f + 0.7f * m_gathers) * flicker(now, 3.5f + 6.f * swell), dt);
        }
    }
    else
    {
        const float k = m_object->g_Alive() ? (m_low ? 0.6f : 1.f) : std::max(std::exp(-(now - m_dead_at) * 1.4f), 0.22f * m_object->nlc_dead_glow(now)); // its cracks go cold
        light(up(core, 0.2f), 7.f, 3.f * k * flicker(now, 3.5f), dt);
    }
    if (hidden)
        draw_hidden(now, dt, m_shown);
    else
    {
        draw_body(now);
        embers(core, now, dt, 0.f, nullptr, m_object->nlc_goes_now() ? 1.f : 0.f); // those that are still in the air
    }
    draw_dash(now);
    draw_lane(now);
    draw_low(now);
    draw_surge(now);
    draw_boom(now);
}

// They live on, each on its own way: round it, to him when it feels him, into it when it breathes in
void CPolterFlame::embers(const Fvector& h, float now, float dt, float suck, const Fvector* to, float k)
{
    dt = std::min(dt, 0.05f);
    const bool few = h.distance_to(Device.vCameraPosition) > eye_few;
    const bool compact = m_p.compact;
    const size_t most = compact ? (few ? 110 : 150) : few ? 40 : 150;
    if (k > 0.f)
        m_embers_due = std::min(m_embers_due + dt * (compact ? 60.f + 120.f * k : few ? 25.f : 60.f + 60.f * k), 8.f);
    for (; m_embers_due >= 1.f; m_embers_due -= 1.f)
    {
        if (m_embers.size() >= most)
        {
            m_embers_due = 0.f;
            break;
        }
        Fvector d{m_rnd.randF(-1.f, 1.f), m_rnd.randF(-1.f, 1.f), m_rnd.randF(-1.f, 1.f)};
        d.normalize_safe();
        SEmber E;
        E.p.mad(h, d, m_rnd.randF(0.25f, 0.75f));
        E.v.set(-d.z, 0.f, d.x).mul(m_rnd.randF(0.5f, 1.5f)); // round it
        E.v.y = 0.3f;
        E.life = m_rnd.randF(0.8f, 1.8f);
        E.slow = m_rnd.randF() < 0.33f;
        m_embers.push_back(E);
    }
    for (size_t i = m_embers.size(); i--;)
    {
        SEmber& E = m_embers[i];
        E.life -= dt;
        if (E.life <= 0.f || E.p.distance_to_sqr(h) > _sqr(8.f))
        {
            E = m_embers.back();
            m_embers.pop_back();
            continue;
        }
        Fvector in, a;
        in.sub(h, E.p);
        a.mul(in, 1.6f + 16.f * suck);
        const float turn = 1.8f + 5.f * suck;
        a.x -= turn * in.z;
        a.z += turn * in.x;
        a.y += 0.5f;
        a.add(Fvector{m_rnd.randF(-4.f, 4.f), m_rnd.randF(-4.f, 4.f), m_rnd.randF(-4.f, 4.f)});
        if (to)
        {
            Fvector d;
            d.sub(*to, E.p).normalize_safe();
            a.mad(d, 3.2f * k * (E.slow ? 0.1f : 1.f));
        }
        E.v.mul(std::max(1.f - 1.4f * dt, 0.f)).mad(a, dt);
        E.p.mad(E.v, dt);
        if (compact) // a short streak each
        {
            const float eye = E.p.distance_to(Device.vCameraPosition), a = std::min(std::min(E.life, 1.f) * (0.8f + 0.45f * k), 1.f);
            SNlcFxRibbon& R = nlc_fx().ribbon();
            R.arc = true;
            R.color.set(1.f, 0.36f, 0.07f, 1.f);
            const float r = std::max(0.018f - 0.006f * suck, eye * 0.0032f);
            Fvector tail;
            tail.mad(E.p, E.v, -(0.035f - 0.022f * suck));
            if (tail.distance_to_sqr(E.p) < _sqr(r)) // seen as a dot at least
                tail.mad(E.p, Fvector(E.v).normalize_safe(), -r);
            R.pts.push_back({tail, r, 0.f, 0.4f * a});
            R.pts.push_back({E.p, r, 1.f, a});
        }
        else
            ember(E.p, 0.032f - 0.010f * suck, std::min(E.life, 1.f) * (0.8f + 0.4f * k));
    }
}

// a small fire is few flames, each of them as bright as in a big one
void CPolterFlame::show(const Fvector& h, float now, float dt, float k, const Fvector* to, float big, float suck, u32 n, float smoky, float dim)
{
    const u32 id = m_object->ID();
    const bool few = h.distance_to(Device.vCameraPosition) > eye_few;
    if (few && !m_p.compact)
        n = (n + 1) / 2;
    if (const float near_ = step(32.f, 26.f, h.distance_to(Device.vCameraPosition)); near_ > 0.f) // farther away it is nothing but cost
        nlc_fx().bends.push_back({h, 1.10f * big, 0.024f + 0.014f * k, near_, chance(id, 1), false});
    if (!few)
        nlc_fx().bends.push_back({up(h, 0.65f * big), 0.85f * big, 0.024f + 0.012f * k, 0.8f, chance(id, 2), false});
    const float size = (0.34f + 0.30f * k) * big * (1.f - 0.45f * suck), far_ = 0.30f * big * (1.f - 0.85f * suck);
    for (u32 q = 0; q < n; ++q)
    {
        const u32 s = id * 13u + q;
        Fvector d{chance(s, 41) - 0.5f, (chance(s, 42) - 0.5f) * 0.8f, chance(s, 43) - 0.5f}, p;
        p.mad(h, d.normalize_safe(), far_);
        tongues(up(p, -0.12f * big), size * (0.8f + 0.45f * chance(s, 44)), dim, s, 0.15f, now);
    }
    if (k > 0.5f || suck > 0.2f)
        for (u32 q = 0; q < 3; ++q)
        {
            const float w = float(q) * 2.4f + chance(id, 3);
            ball(Fvector{h.x + _cos(w) * 0.1f * big, h.y + 0.06f * big * _sin(w * 1.7f), h.z + _sin(w) * 0.1f * big}, 0.62f * big * (1.f - 0.4f * suck), std::max(step(0.45f, 0.75f, k), suck) * dim,
                id * 7u + q, now);
        }
    if (smoky > 0.02f)
        for (u32 q = 0; q < (few ? 2u : 3u); ++q)
        {
            const float f = float(q);
            smoke(Fvector{h.x + 0.10f * _sin(now * 1.1f + f * 2.f) * (1.f + f), h.y + 0.42f * big + 0.30f * f + 0.12f * _sin(now * 0.9f + f), h.z + 0.08f * _cos(now * 0.8f + f)}, 2.f * (0.26f * big + 0.09f * f),
                (0.34f + 0.16f * k) * smoky * (1.f - 0.22f * f) * (1.f - suck), f * 1.7f + 0.2f * now);
        }
    embers(h, now, dt, suck, to, std::max(k, 0.05f));
}

// calm: a few small flames in hot air. It feels him: more of them, embers fly to him. Breathing in: all is pulled into it. Fed: it swells and shakes
void CPolterFlame::draw_hidden(float now, float dt, const Fvector& core)
{
    if (m_p.eye)
    {
        draw_eye(now, dt, core);
        return;
    }
    const CPolterBrain& B = m_object->nlc_brain();
    const float t = now - m_since, breath = m_state == eBreath ? std::clamp(t / m_breath, 0.f, 1.f) : 0.f;
    const float eaten = fed(), swell = m_swell_since > 0.f ? std::clamp((now - m_swell_since) / m_p.warn, 0.f, 1.f) : 0.f;
    const float tell = m_state == eTell ? step(0.f, 0.65f, t / m_tell) : m_state == eDash ? step(0.08f, 0.f, t) : 0.f;
    const float spent = m_state == eGather ? step(0.f, 0.25f, t) * step(m_p.dash_gather, 0.6f * m_p.dash_gather, t) : 0.f; // the moment to shoot
    // the surge: it sinks and draws together, then it flares up white; after it there is little left of it for a moment
    const bool white = m_p.tell && m_state == eBreath;
    const float sinks = white ? step(0.f, 0.42f, breath) : 0.f, w = white ? step(0.3f, 1.f, breath) : 0.f;
    const float ran = m_p.tell && !m_runs.empty() ? now - m_runs.back().at : 100.f, weak = ran >= 0.f && m_state != eBreath ? step(1.2f, 0.25f, ran) : 0.f;
    const float in = sucks(now); // right before it explodes all of it goes in
    const float suck = std::max(std::max(tell, in), white ? 0.35f * sinks * (1.f - w) : 0.7f * breath * breath);
    Fvector c = core;
    const float shake = 0.03f * eaten + 0.05f * swell + 0.018f * w;
    c.x += shake * _sin(now * 41.f) + (m_state == eDash ? 0.f : 0.06f * _sin(now * 1.3f));
    c.y += shake * _sin(now * 37.f + 1.f) + (m_state == eDash ? 0.f : 0.07f * _sin(now * 2.f));
    c.z += shake * _sin(now * 43.f + 2.f);

    const float k = std::max(std::clamp(0.55f * m_feels + 0.45f * eaten + 0.45f * suck - 0.3f * spent - 0.3f * weak, 0.f, 1.f), w) * m_gathers;
    const float big = (1.f + 0.75f * eaten) * (1.f - 0.58f * in) - (white ? 0.18f * sinks : 0.30f * suck) - 0.25f * spent + 0.45f * w - 0.40f * weak;
    const Fvector him = up(B.him(), 1.f);
    show(c, now, dt, k, m_feels > 0.2f && m_state != eDash ? &him : nullptr, big, suck, u32((4.f + 5.f * k) * m_gathers + 0.5f), m_state == eDash ? 0.f : m_gathers * (1.f - sinks) * (m_p.boom_look ? step(0.3f, 0.f, swell) : 1.f), 1.f);
    draw_swell(now, core, swell, in);
    if (w > 0.02f)
    {
        const u32 own = m_object->ID() * 53u;
        for (u32 q = 0; q < 2; ++q) // laid over one another they are white
        {
            ball(c, 1.15f * (0.55f + 0.55f * w), w, own + q, now);
            ball(up(c, 0.1f), 1.15f * (0.40f + 0.45f * w), w, own + 7u + q, now);
            const float s = (q ? 1.1f : 2.2f) * (0.4f + 0.6f * w);
            nlc_fx().sprites.push_back({c, s, s, 0.f, color_rgba_f(w, 0.86f * w, 0.62f * w, 1.f), SNlcFxSprite::spark, 0, false});
        }
    }
}

// right before it explodes: flames all round the body that shows in them, then all of it goes in
void CPolterFlame::draw_swell(float now, const Fvector& core, float swell, float in)
{
    if (in > 0.f)
        for (u32 z = 0; z < 60; ++z)
        {
            const u32 s = m_object->ID() * 59u + z;
            Fvector d{chance(s, 1) - 0.5f, (chance(s, 2) - 0.5f) * 0.7f, chance(s, 3) - 0.5f};
            d.normalize_safe();
            const float q = 2.4f * (1.f - in) * (0.4f + 0.6f * chance(s, 4)) + 0.15f;
            SNlcFxRibbon& R = nlc_fx().ribbon();
            R.arc = true;
            R.color.set(1.f, 0.36f, 0.07f, 1.f);
            R.pts.push_back({Fvector().mad(core, d, q + 0.22f), 0.018f, 0.f, 0.3f * in});
            R.pts.push_back({Fvector().mad(core, d, q), 0.018f, 1.f, in});
        }
    const u32 id = m_object->ID();
    if (swell > 0.f)
    {
        const Fvector foot = up(core, -0.6f);
        for (u32 z = 0; z < 7; ++z)
        {
            const float w = float(z) * 0.9f;
            const float out = 0.62f * (1.f - 0.7f * in);
            tongues(Fvector{foot.x + _cos(w) * out, foot.y + 0.1f * _sin(w * 3.f), foot.z + _sin(w) * out}, 0.85f * (1.f - 0.6f * in), step(0.f, 0.25f, swell), id * 29u + z, 0.15f, now);
        }
    }
}

// Its tell: embers and small tongues come in on curved ways, a crack runs along the lane ( draw_lane ). Then the flame itself with a torn tail
void CPolterFlame::draw_dash(float now)
{
    const float t = now - m_dash_at, over = m_dash_end >= m_dash_at ? now - m_dash_end : -1.f;
    if (t < 0.f || t > 6.f || over > 1.7f)
    {
        m_trail.clear();
        return;
    }
    const u32 id = m_object->ID() * 307u + u32(m_dash_at * 10.f);
    const Fvector h = m_shown;
    const bool few = h.distance_to(Device.vCameraPosition) > eye_few;
    const float tell = m_tell;
    if (m_state == eTell)
    {
        const float suck = step(0.f, 0.65f, t / tell);
        ball(h, 0.42f * suck * 2.f, suck, id + 71u, now);
        for (u32 m = 0; m < 46; ++m)
        {
            if (few && (m & 1))
                continue;
            const u32 s = id * 61u + m;
            const float w = (t - (0.52f * chance(s, 0) - 0.12f) * tell / 0.7f) / (0.42f + 0.22f * chance(s, 1));
            if (w <= 0.f || w >= 1.f)
                continue;
            Fvector d{chance(s, 2) - 0.5f, (chance(s, 3) - 0.5f) * 0.8f, chance(s, 4) - 0.5f}, a, g{chance(s, 5) - 0.5f, chance(s, 6) - 0.5f, chance(s, 7) - 0.5f}, p;
            d.normalize_safe();
            a.crossproduct(d, g);
            a.normalize_safe();
            const float r = (0.55f + 0.6f * chance(s, 8)) * (1.f - std::pow(w, 1.7f)), k = step(0.f, 0.25f, w) * step(1.f, 0.8f, w);
            p.mad(h, d, r * _cos(1.7f * w)).mad(a, r * _sin(1.7f * w));
            if (m < 34)
                ember(p, 0.034f, k);
            else
            {
                const float z = 0.30f * (1.f - 0.55f * w);
                flame(p, z, z * 1.45f, (chance(s, 9) - 0.5f) * 1.2f, k, SNlcFxSprite::tall, u32(chance(s, 10) * 4.f) * 16u + std::min(u32(w * 15.f), 15u), chance(s, 11) < 0.5f);
            }
        }
    }
    if (m_state == eDash)
    {
        ball(h, 0.95f, 1.f, id + 90u, now);
        ball(h, 0.60f, 1.f, id + 91u, now);
        nlc_fx().bends.push_back({Fvector{}.mad(h, m_dir, 0.25f), 0.95f, 0.05f, 1.f, 0.4f, false});
        nlc_polter::sparks(h, 2, 2.2f, 0.6f, Fcolor{1.f, 0.55f, 0.18f, 1.f}, 0.7f);
    }
    // the tail: long torn flames that lie backwards and then rise
    for (size_t i = 0; i < m_trail.size(); ++i)
    {
        const STrail& T = m_trail[i];
        const float a = now - T.at;
        const u32 s = id * 97u + u32(i);
        if (a < trail_time)
        {
            Fvector v;
            v.mul(T.d, -1.f).mad(Fvector{0.f, 1.f, 0.f}, 0.1f + 1.8f * a);
            const float rot = std::atan2(v.dotproduct(Device.vCameraRight), v.dotproduct(Device.vCameraTop));
            for (u32 m = 0; m < (few ? 1u : 2u); ++m)
            {
                const float w = (0.75f + 0.55f * a) * (0.8f + 0.4f * chance(s, m));
                flame(Fvector{T.p.x + (chance(s, 3 + m) - 0.5f) * 0.4f, T.p.y + (chance(s, 6 + m) - 0.45f) * 0.45f + 0.5f * a, T.p.z + (chance(s, 9 + m) - 0.5f) * 0.4f}, w * 0.75f, w * 1.5f,
                    rot + (chance(s, 12 + m) - 0.5f) * 0.7f, step(trail_time, 0.18f, a), m ? SNlcFxSprite::long_ : SNlcFxSprite::tall, u32(chance(s, 15 + m) * 4.f) * 16u + std::min(u32(a * 29.f), 15u),
                    chance(s, 18 + m) < 0.5f);
            }
            if (a > 0.18f && i % 3 == 0)
                smoke(up(T.p, 0.45f + 0.8f * a), 0.68f, 0.20f * step(0.18f, 0.4f, a), chance(s, 21) * PI_MUL_2);
        }
        if (i % 4 == 0 && !m_lane.empty()) // what stays on the ground for a moment
        {
            const Fvector g = on_lane(T.s);
            tongues(g, 0.26f, step(1.6f, 0.4f, a) * step(0.05f, 0.2f, a), s * 3u, 0.3f, now);
        }
    }
}

// Before the surge: low flames as wide as it will be. They follow him, once it has settled they stand still and grow. Low: jump
void CPolterFlame::draw_low(float now)
{
    m_low_left.erase(std::remove_if(m_low_left.begin(), m_low_left.end(), [now](const SLow& F) { return now < F.at || now - F.at >= low_dies; }), m_low_left.end());
    for (const SLow& F : m_low_left)
        low_flame(F, now, 0.62f * step(low_dies, 0.f, now - F.at), 0.f);
    if (m_state != eBreath)
        return;
    const float settled = m_aimed ? step(0.f, 0.12f, now - m_since - (m_breath - m_p.aim)) : 0.f;
    for (const SLow& F : m_low_line)
        if (F.on)
            low_flame(F, now, step(0.f, 0.12f, now - F.at) * (0.68f + 0.32f * settled), 0.25f * settled);
}

// Before the dash: an uneven glowing crack runs along its lane, at the end of it after nlc_surge_tell_run, then it gets brighter. Narrow: step aside
void CPolterFlame::draw_lane(float now)
{
    const float flown = m_state == eDash ? now - m_since : 0.f, fades = std::max(lane_len() / m_p.dash_speed, 0.6f); // a long one is seen until it is there
    if ((m_state != eTell && m_state != eDash) || m_lane.size() < 2 || flown > fades)
    {
        for (ref_light& L : m_lane_light)
            nlc_polter::light_off(L);
        return;
    }
    constexpr float cell = 0.16f; // m
    const float whole = lane_len(), t = now - m_dash_at, run = m_bends ? grow_time() : std::min(m_p.tell_run, 0.6f * m_tell);
    const float u = std::clamp(t / run, 0.f, 1.f), s1 = m_bends ? whole : whole * u, k = (0.45f + 0.55f * step(0.3f, 1.f, t / m_tell)) * step(fades, fades - 0.5f, flown);
    const u32 id = m_object->ID() * 409u + u32(m_dash_at * 10.f), n = u32(whole / cell);
    const float eye = std::min(m_lane.front().distance_to(Device.vCameraPosition), m_lane.back().distance_to(Device.vCameraPosition));
    const auto spot = [&](u32 i) {
        const Fvector d = lane_dir(float(i) * cell), right{d.z, 0.f, -d.x};
        const float x = float(i) * 0.37f; // it wanders, up to 0.16 m to the side, and is not smooth
        const float off = 0.10f * _sin(x + 6.3f * chance(id, 1)) + 0.05f * _sin(2.3f * x + 6.3f * chance(id, 2)) + 0.05f * (chance(id + i, 3) - 0.5f);
        return up(on_lane(float(i) * cell).mad(right, off * std::min(float(i) * 0.25f, 1.f)), 0.05f);
    };
    SNlcFx& fx = nlc_fx();
    // two lines on one another, the thin one hot. By index: each ribbon() may move the others
    const u32 wide = fx.ribbons_n;
    fx.ribbon();
    fx.ribbon();
    fx.ribbons[wide].arc = fx.ribbons[wide + 1].arc = true;
    fx.ribbons[wide].color.set(1.f, 0.40f, 0.08f, 1.f);
    fx.ribbons[wide + 1].color.set(1.f, 0.78f, 0.45f, 1.f);
    for (u32 i = 0; i <= n && float(i) * cell <= s1; ++i)
    {
        const float s = float(i) * cell, head = u < 1.f ? std::exp(-_sqr((s1 - s) / 0.5f)) : 0.f;
        const float e = (k * (0.55f + 0.3f * _sin(now * 13.f - s * 2.6f)) + 1.6f * head) * (0.35f + 0.9f * chance(id + i, 4));
        const Fvector p = spot(i);
        const float least = p.distance_to(Device.vCameraPosition) * 0.004f;
        fx.ribbons[wide].pts.push_back({p, std::max(0.09f + 0.05f * k, 3.f * least), s, std::min(1.2f * e, 1.f)});
        fx.ribbons[wide + 1].pts.push_back({p, std::max(0.035f, least), s, std::min(1.6f * e, 1.f)});
        if (eye < eye_few && chance(id + i, 5) < 0.30f) // a twig to the side
        {
            SNlcFxRibbon& R = fx.ribbon();
            R.arc = true;
            R.color.set(1.f, 0.38f, 0.07f, 1.f);
            const Fvector d = lane_dir(s), right{d.z, 0.f, -d.x};
            const float side = (chance(id + i, 6) < 0.5f ? -1.f : 1.f) * (0.06f + 0.24f * chance(id + i, 7));
            R.pts.push_back({p, 0.05f, 0.f, std::min(e, 1.f)});
            R.pts.push_back({Fvector(p).mad(right, side).mad(d, 0.44f * (chance(id + i, 8) - 0.5f)), 0.02f, 1.f, 0.4f * std::min(e, 1.f)});
        }
        if (i % 3 == 0) // the ground beside it glows
            fx.sprites.push_back({up(p, 0.06f), 0.75f, 0.45f, 0.f, color_rgba_f(std::min(0.42f * e, 0.6f), std::min(0.16f * e, 0.25f), 0.03f * std::min(e, 1.f), 1.f), SNlcFxSprite::spark, 0, false});
    }
    // two lights for all of it, without shadows
    for (u32 j = 0; j < 2; ++j)
    {
        const float s = whole * (j ? 0.72f : 0.30f), e = 1.6f * k * step(s - 0.3f, s + 0.2f, s1);
        const Fvector p = up(on_lane(s), 0.3f);
        if (nlc_polter::g_quality && e > 0.02f && eye < 25.f)
            nlc_polter::set_light(m_lane_light[j], p, 3.8f, Fvector{e, 0.42f * e, 0.1f * e}, p.distance_to(Device.vCameraPosition), false);
        else
            nlc_polter::light_off(m_lane_light[j]);
    }
}

// a wall of flame on the way. What burns on behind it: nlc_burning
void CPolterFlame::draw_surge(float now)
{
    const float speed = m_p.speed, burns = m_p.ground.seconds > 0.f ? m_p.ground_late + m_p.ground.seconds : 0.f,
                stays = std::max({after, m_p.ground_late + 0.2f, m_p.one_fire ? burns : 0.f});
    m_runs.erase(std::remove_if(m_runs.begin(), m_runs.end(), [now, speed, stays](const SRun& R) { return now < R.at || now - R.at > float(R.path.size()) * path_step / speed + stays; }), m_runs.end());
    for (const SRun& R : m_runs)
    {
        if (R.path.empty())
            continue;
        const float run = now - R.at;
        const float put_out = R.out > 0.f ? step(R.out + ground_dies, R.out, now) : 1.f;
        for (const SLow& F : R.low) // the flames of the line: it goes over them, they burn on until the ground is out
        {
            const float b = run - F.s / speed, end = m_p.one_fire && F.stays && burns > 0.f ? burns : 0.4f;
            low_flame(F, now, put_out * (b < 0.f ? 1.f : step(end, end - std::min(ground_dies, 0.3f), b)), b < 0.f ? 0.25f : 0.25f + 0.75f * step(0.10f, 0.50f, b));
        }
        const Fvector right{R.dir.z, 0.f, -R.dir.x};
        const u32 id = m_object->ID() * 101u + u32(R.at * 10.f);
        const bool few = R.path.front().distance_to(Device.vCameraPosition) > eye_few;
        if (const size_t at = size_t(run * speed / path_step); at < R.path.size()) // the air bends before it
        {
            nlc_fx().bends.push_back({up(R.path[at], 0.6f), 1.1f, 0.07f, 1.f, chance(id, 1), false});
            nlc_fx().bends.push_back({up(R.path[at], 0.4f), 0.7f + 0.25f * _sin(run * 20.f), 0.10f, 0.5f, chance(id, 2), true});
        }
        for (size_t i = 0; i < R.path.size(); ++i)
        {
            const float a = run - float(i) * path_step / speed;
            if (a < 0.f || a > after)
                continue;
            const float front = step(0.f, 0.05f, a) * step(0.42f, 0.16f, a);
            const u32 s = id + u32(i) * 7u;
            const int rows = std::clamp(int(m_p.width / 0.5f + 0.5f), 3, 9);
            for (int j = 0; j < rows; ++j)
            {
                if ((few && ((j + int(i)) & 1)) || front <= 0.02f)
                    continue;
                Fvector p;
                p.mad(R.path[i], right, (float(j) / float(rows - 1) - 0.5f) * m_p.width * 0.85f + (chance(s, 40 + j) - 0.5f) * 0.25f);
                // it leans forward with the way it runs
                const float h = 1.35f * (0.85f + 0.4f * chance(s, 50 + j)), w = h * 0.68f;
                flame(up(Fvector(p).mad(R.dir, 0.5f * a), h * 0.42f), w, h, (chance(s, 60 + j) - 0.5f) * 0.4f, front, chance(s, 70 + j) < 0.5f ? SNlcFxSprite::long_ : SNlcFxSprite::tall,
                    u32(chance(s, 80 + j) * 4.f) * 16u + std::min(u32(a * 34.f), 15u), chance(s, 90 + j) < 0.5f);
            }
            if (front > 0.02f)
                for (const float side : {-0.25f, 0.25f})
                    ball(up(Fvector().mad(R.path[i], right, side * m_p.width), 0.35f), 0.95f, 0.8f * front, s + u32(side > 0.f), now);
            for (u32 n = 0; n < 2; ++n) // sparks fly up
            {
                const float r = chance(s, 10 + n);
                Fvector p;
                p.mad(R.path[i], right, (r - 0.5f) * m_p.width).mad(R.dir, 1.2f * a);
                ember(up(p, 0.3f + 2.4f * a * (0.5f + r)), 0.035f, step(after, 0.3f, a));
            }
            if (i % 4 == 0 && a > 0.2f)
                smoke(up(R.path[i], 0.8f + 0.9f * a), 0.8f + 0.7f * a, 0.22f * step(0.2f, 0.35f, a) * step(after, 0.4f, a), chance(s, 20) * PI_MUL_2);
        }
    }
}

void CPolterFlame::draw_body(float now)
{
    IKinematics* K = smart_cast<IKinematics*>(m_object->Visual());
    if (!K)
        return;
    const bool alive = m_object->g_Alive();
    const float gone = m_object->nlc_goes_now() ? m_object->nlc_gone() : 0.f, boom = now - m_boom_at;
    const float k = (alive ? (m_low ? 0.55f : 1.f) : 0.9f * std::exp(-(now - m_dead_at) * 1.4f)) * (m_p.boom_look && boom >= 0.f && boom < 1.f ? step(0.35f, 0.9f, boom) : 1.f);
    if (k < 0.04f)
        return;
    static constexpr LPCSTR bones[] = {"bip01_spine1", "bip01_head", "bip01_pelvis", "bip01_l_forearm", "bip01_r_forearm", "bip01_neck", "bip01_l_hand", "bip01_r_hand", "bip01_l_upperarm", "bip01_r_upperarm"};
    const u32 id = m_object->ID(), n = m_object->Position().distance_to(Device.vCameraPosition) > eye_few ? 5u : u32(std::size(bones));
    for (u32 i = 0; i < n; ++i)
    {
        const u16 b = K->LL_BoneID(bones[i]);
        if (b == BI_NONE)
            continue;
        Fvector p;
        K->LL_GetTransform(b).transform_tiny(p, Fvector{0.f, 0.f, 0.f});
        m_object->XFORM().transform_tiny(p);
        if (gone > 0.f) // up to where it will hang
            p.lerp(Fvector(p), m_shown, 0.8f * gone);
        tongues(up(p, -0.06f), 0.36f + 0.1f * gone, k, id * 19u + i, 0.12f, now);
        const float u = now / 1.1f + chance(id + i, 3), a = u - std::floor(u);
        const u32 s = id * 23u + i * 7u + u32(u);
        ember(Fvector{p.x + (chance(s, 1) - 0.5f) * 0.4f, p.y + 1.3f * a, p.z + (chance(s, 2) - 0.5f) * 0.4f}, 0.03f, k * step(1.f, 0.4f, a));
        if (i < 3)
            smoke(Fvector{p.x, p.y + 0.5f + 0.9f * a, p.z}, 0.5f + 0.5f * a, 0.20f * k * step(0.f, 0.3f, a) * step(1.f, 0.5f, a), chance(s, 4) * PI_MUL_2);
    }
    if (gone > 0.f) // a line of flames eats it upwards
    {
        const Fvector foot = m_object->Position();
        const float line = std::clamp(1.6f * gone - 0.2f, 0.f, 1.4f);
        for (u32 i = 0; i < 7; ++i)
        {
            const float w = float(i) * 0.9f;
            tongues(Fvector{foot.x + _cos(w) * 0.32f, foot.y + line, foot.z + _sin(w) * 0.32f}, 0.36f, step(0.f, 0.15f, gone), id * 41u + i, 0.12f, now);
        }
    }
}

void CPolterFlame::draw_boom(float now)
{
    const float a = now - m_boom_at;
    if (a < 0.f || a > boom_time)
        return;
    const u32 id = m_object->ID() * 211u + u32(m_boom_at * 10.f);
    if (m_p.boom_look)
    {
        boom_ball(now, a);
        boom_wave(now, a - m_p.boom_late);
    }
    if (!m_p.boom_look && a < 0.5f) // the first moment: one bright mass
        ball(up(m_boom, 0.35f), 2.6f + 2.4f * a, step(0.f, 0.03f, a) * step(0.5f, 0.12f, a), id + 77u, now);
    if (!m_p.boom_look && a < 1.2f)
        for (u32 z = 0; z < 12; ++z)
        {
            Fvector d{chance(id + z, 1) - 0.5f, (chance(id + z, 2) - 0.4f) * 0.7f, chance(id + z, 3) - 0.5f};
            d.normalize_safe();
            Fvector p;
            p.mad(m_boom, d, (0.3f + 2.0f * (1.f - std::exp(-a * 2.6f))) * (0.5f + 0.5f * chance(id + z, 4)));
            ball(up(p, 0.5f * a), 1.2f + 0.8f * chance(id + z, 5), step(0.f, 0.04f, a) * step(1.2f, 0.35f, a), id + z, now);
        }
    if (!m_p.boom_look && a < 1.6f)
        for (u32 z = 0; z < 40; ++z)
        {
            Fvector d{chance(id + z, 11) - 0.5f, chance(id + z, 12) - 0.25f, chance(id + z, 13) - 0.5f}, p;
            p.mad(m_boom, d.normalize_safe(), (4.f + 5.f * chance(id + z, 14)) * a);
            ember(up(p, -4.f * a * a), 0.05f, step(0.8f + 0.8f * chance(id + z, 15), 0.3f, a));
        }
    if (a < 4.2f)
        for (u32 z = 0; z < 12; ++z) // a column, thin at last from below
        {
            const float f = float(z), wide = 0.16f + 0.05f * f, drift = 0.035f * f * std::min(a, 2.f);
            smoke(Fvector{m_boom.x + _sin(f * 1.9f) * wide + drift, m_boom.y - 0.75f + 0.26f * f + (0.10f + 0.045f * f) * a * 2.2f, m_boom.z + _cos(f * 2.4f) * 0.25f}, 2.f * (0.40f + 0.030f * f + 0.22f * std::min(a, 2.f)),
                (m_p.boom_wet && m_ring_rain > 0.f ? 0.125f : 0.38f) * step(0.25f, 0.9f, a) * step(4.1f - 0.10f * (11.f - f), 1.3f, a), f * 2.4f);
        }
    const float k = step(0.05f, 0.4f, a) * step(5.2f, 3.f, a);
    for (u32 i = 0; k > 0.02f && i < m_patches.size(); ++i)
    {
        const float w = 0.8f * (0.55f + 0.45f * k);
        ball(up(m_patches[i], w * 0.2f), w, 0.85f * k, id + 60u + i, now);
        tongues(m_patches[i], 0.5f * (0.5f + 0.5f * k), k, id * 7u + i, 0.35f, now);
    }
}

// a dense ball of fire about 3 m wide, nearly white, that hides the body; gone after 0.95 s
void CPolterFlame::boom_ball(float now, float a)
{
    if (a >= 1.f)
        return;
    const u32 id = m_object->ID() * 223u + u32(m_boom_at * 10.f);
    const float out = 1.f - std::exp(-a * 9.f), k = step(0.f, 0.02f, a) * step(0.95f, 0.30f, a);
    for (u32 z = 0; z < 18; ++z)
    {
        Fvector d{chance(id + z, 1) - 0.5f, (chance(id + z, 2) - 0.5f) * 0.85f, chance(id + z, 3) - 0.5f}, p;
        p.mad(m_boom, d.normalize_safe(), (0.25f + 1.25f * out) * std::pow(0.35f + 0.65f * chance(id + z, 4), 0.6f));
        ball(up(p, 0.55f * a), 1.15f * (1.f + 0.55f * out) * (0.8f + 0.45f * chance(id + z, 5)), k * (0.75f + 0.25f * std::exp(-a * 5.f)), id + z, now);
    }
    // its white middle: over one another, one alone cannot be brighter than 1
    const float hot = std::exp(-a * 5.f) * step(0.f, 0.02f, a);
    for (u32 z = 0; z < 4 && hot > 0.02f; ++z)
    {
        const float s = (1.6f + 0.7f * float(z)) * (0.35f + 0.65f * out);
        nlc_fx().sprites.push_back({up(m_boom, 0.2f + 0.4f * a), s, s, 0.f, color_rgba_f(hot, 0.88f * hot, 0.62f * hot, 1.f), SNlcFxSprite::spark, 0, false});
    }
    nlc_fx().bends.push_back({up(m_boom, 0.4f), 1.6f + 0.8f * out, 0.06f, step(1.f, 0.4f, a), chance(id, 9), false});
}

// b: s since the wave has begun. No line and no ball, they look cheap: torn flames, scraps of glow and dust that run along the ground, each with its own speed and
// end, as far as there is room; between them bent air. In rain it takes the drops along and throws up spray
void CPolterFlame::boom_wave(float now, float b)
{
    if (b <= 0.f || b >= 1.5f)
        return;
    SNlcFx& fx = nlc_fx();
    const u32 id = m_object->ID() * 227u + u32(m_boom_at * 10.f);
    const float whole = wave_way(m_p.boom_wave, b);
    const float dust = step(0.04f, 0.18f, b) * step(1.5f, 0.55f, b), air = step(0.f, 0.05f, b) * step(0.90f, 0.35f, b);
    for (u32 i = 0; i < ring_n; ++i)
    {
        const float w = ring_angle(i), r = wave_from + whole * (0.80f + 0.32f * chance(id + i, 1));
        const bool wall = r > m_ring_to[i] + 0.35f;
        if (wall && b > 0.3f) // it has died there
            continue;
        const float high = 0.05f + 0.70f * chance(id + i, 2), life = 0.28f + 0.42f * chance(id + i, 3), size = 0.6f + 0.65f * chance(id + i, 4);
        const float at = std::min(r, m_ring_to[i]), y = m_ring_mid + (m_ring_y[i] - m_ring_mid) * at / std::max(m_ring_to[i], 0.1f);
        const Fvector d{_cos(w), 0.f, _sin(w)}, p{m_boom.x + d.x * at, y, m_boom.z + d.z * at};
        const float near_ = step(0.8f, 2.6f, p.distance_to(Device.vCameraPosition));
        if (const float fire = step(0.f, 0.04f, b) * step(life, 0.45f * life, b); fire > 0.02f)
        {
            tongues(up(Fvector().mad(p, d, -0.25f * high), 0.05f + high * (1.f + 0.5f * b)), (0.62f + 0.45f * b) * size, fire, id * 3u + i, 0.28f, now);
            if (chance(id + i, 5) < 0.55f) // scraps on the ground, with gaps
                ball(up(Fvector().mad(p, d, -0.3f), 0.06f), 0.55f * size, 0.55f * fire, id * 5u + i, now);
        }
        if (m_p.boom_wet && m_ring_rain > 0.f) // wet ground gives no dust: a little steam by the fire
        {
            const Fvector3& sun = g_pGamePersistent->Environment().CurrentEnv->sun_color;
            const float pale = std::clamp(1.6f * (sun.x + sun.y + sun.z) / 3.f, 0.16f, 0.75f), s = 2.f * (0.20f + 0.40f * b) * size, thick = 0.20f * dust * near_;
            if (i % 3 == 0 && thick > 0.01f)
                fx.sprites.push_back({up(Fvector().mad(p, d, -std::min(0.2f, at)), 0.15f + 0.5f * b), s, s, chance(id + i, 6) * PI_MUL_2 + 0.4f * b, color_rgba_f(0.95f * pale, 0.98f * pale, pale, thick), SNlcFxSprite::smoke, 0, false});
        }
        if (i % 4 == 0 && air > 0.02f && !wall) // thick and torn, never an even ring
            fx.bends.push_back({up(p, 0.45f + 0.5f * high), (0.55f + 0.7f * b) * (0.8f + 0.5f * chance(id + i, 7)), 0.05f, 0.8f * air, chance(id + i, 8), false});        const float k = m_p.boom_wet && m_ring_rain > 0.f ? 0.f : dust * near_ * (m_ring_rain > 0.f ? 0.40f : 0.48f);
        if (k <= 0.01f)
            continue;
        const auto cloud = [&](float back, float h, float s, float a) {
            fx.sprites.push_back({up(Fvector().mad(p, d, -std::min(back, at)), h), s, s, chance(id + i, 6) * PI_MUL_2 + 0.4f * b + back, color_rgba_f(std::min(1.25f * m_ring_dust.r, 1.f), std::min(1.25f * m_ring_dust.g, 1.f), std::min(1.25f * m_ring_dust.b, 1.f), a), SNlcFxSprite::smoke, 0, false});
        };
        cloud(0.2f, 0.20f + 0.35f * b + 0.35f * high * b, 2.f * (0.34f + 0.65f * b) * size, k);
        if (i & 1)
            cloud(0.65f, 0.35f + 0.7f * b * high, 2.f * (0.30f + 0.6f * b), 0.6f * k);

    }
    if (m_ring_rain <= 0.f || b > 0.9f)
        return;
    const Fvector3& sky = g_pGamePersistent->Environment().CurrentEnv->sun_color;
    const float lit = std::clamp((sky.x + sky.y + sky.z) / 3.f, 0.10f, 0.45f), hot = std::exp(-3.f * b);
    const Fcolor water{std::min(0.72f * lit + 0.6f * hot, 1.f), std::min(0.78f * lit + 0.42f * hot, 1.f), std::min(0.86f * lit + 0.24f * hot, 1.f), 1.f};
    for (m_ring_due = std::min(m_ring_due + (Device.Paused() ? 0.f : Device.fTimeDelta) * 420.f * m_ring_rain, 24.f); m_ring_due >= 1.f; m_ring_due -= 1.f)
    {
        const u32 i = u32(m_rnd.randI(int(ring_n)));
        const float w = ring_angle(i), r = std::min(wave_from + whole, m_ring_to[i]);
        const Fvector d{_cos(w), 0.f, _sin(w)};
        const float y = m_ring_mid + (m_ring_y[i] - m_ring_mid) * r / std::max(m_ring_to[i], 0.1f);
        const Fvector p{m_boom.x + d.x * r, y, m_boom.z + d.z * r};
        if (b < 0.75f && m_rnd.randF() < 0.6f)
            nlc_polter::drop(up(p, 0.05f), Fvector().mul(d, m_rnd.randF(3.f, 6.5f) * std::exp(-1.2f * b)).add(Fvector{0.f, m_rnd.randF(0.8f, 3.2f), 0.f}), 0.8f, water, 0.008f);
        else if (r < m_ring_to[i]) // the falling ones, blown away
            nlc_polter::drop(up(p, m_rnd.randF(0.3f, 3.5f)), Fvector().mul(d, 8.5f * std::exp(-b)).add(Fvector{0.f, 1.2f, 0.f}), 0.4f, water, 0.007f);
    }
}

void CPolterFlame::command(LPCSTR what, int n)
{
    const float now = Device.fTimeGlobal;
    if (!xr_strcmp(what, "do_surge"))
    {
        m_next = 0.f;
        m_surges = 0;
        m_object->nlc_brain().force(CPolterBrain::eSurge);
    }
    else if (!xr_strcmp(what, "do_dash"))
    {
        m_next = m_next_dash = 0.f;
        m_force_dash = true;
        m_object->nlc_brain().force(CPolterBrain::eSurge);
        const CActor* A = Actor();
        const float way = A ? A->Position().distance_to_xz(m_object->Position()) : 0.f;
        Msg("~ [polter] he is %.1f m away and it goes on %.1f to %.1f m behind him, a free lane of %.0f to %.0f m", way, m_p.dash_past_least, m_p.dash_past, m_p.dash_lane.x, m_p.dash_lane.y);
    }
    else if (!xr_strcmp(what, "curve"))
    {
        m_p.dash_curve = n >= 0 ? !!n : !m_p.dash_curve;
        Msg("~ [polter] it dashes %s", m_p.dash_curve ? "in a curve where there is room" : "straight");
    }
    else if (!xr_strcmp(what, "do_ball"))
    {
        std::fill(std::begin(m_ball), std::end(m_ball), 1.f);
        m_ball_next = 0.f;
        m_object->nlc_brain().force(CPolterBrain::eBall);
    }
    else if (!xr_strcmp(what, "do_blow"))
    {
        m_next_blow = 0.f;
        m_next = Device.fTimeGlobal + 5.f; // it comes nearer instead
        if (!m_object->nlc_brain().bare())
            m_object->nlc_brain().exposed("console", 15.f, false);
        m_object->nlc_brain().force(CPolterBrain::eBlow);
    }
    else if (!xr_strcmp(what, "feed") && m_object->is_hidden())
        m_fed = 1.f;
    else if (!xr_strcmp(what, "do_boom") && m_object->is_hidden())
        m_fed = 1.f;
    else if (!xr_strcmp(what, "low"))
        burnt_low("console");
    static constexpr LPCSTR states[]{"idle", "breathes in", "surge", "about to dash", "dash", "gathers", "blow"};
    Msg("~ [polter] fed %.0f%%%s, %s, next surge in %.1f s, next dash in %.1f s, %u burning patches, its edge burns %.0f%%, %.1f fireballs, next in %.1f s", m_fed * 100.f, m_swell_since > 0.f ? ", about to explode" : "", states[m_state],
        std::max(m_next - now, 0.f), std::max(m_next_dash - now, 0.f), nlc_burning::count(m_object->ID()), m_lit * 100.f,
        std::accumulate(std::begin(m_ball), std::begin(m_ball) + m_p.ball_n, 0.f), std::max(m_ball_next - now, 0.f));
}

//////////////////////////////////////////////////////////////////////////
void nlc_polter::fires_frame(float now, float dt)
{
    for (CPolterFlame* F : s_fires)
        F->frame(now, dt);
}
void nlc_polter::fires_clear() { s_fires.clear(); }
void nlc_polter::fires_blast(const Fvector& pos, float radius, bool rocket)
{
    for (CPolterFlame* F : s_fires)
        F->blast(pos, radius, rocket);
}
