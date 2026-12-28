#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_brain.h"
#include "poltergeist_alight.h"
#include "poltergeist_sense.h"
#include "../../../nlc_lamps.h"
#include "poltergeist_strike.h"
#include "poltergeist_shell.h"
#include "poltergeist_fire.h"
#include "../anomaly_detector.h"
#include "../monster_home.h"
#include "../../../Actor.h"
#include "../../../Level.h"
#include "../../../hit.h"
#include "../../../Grenade.h"
#include "../../../inventory_item.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../ai_space.h"
#include "../../../../xr_3da/gamemtllib.h"
#include "level_graph.h"

namespace
{
constexpr u32 save_magic = 0x31544C50; // "PLT1"
constexpr u8 save_version = 5; // 2: and the stones of an electric one, 3: and the surges and the food of a fire one, 4: and its fireballs, 5: and that it fights
constexpr float for_good = 1e9f; // s
constexpr float fly_speed = 5.f; // m/s, only to guess how long a way takes

struct SSlot
{
    const CPolterBrain* who{};
    CPolterBrain::EAct act{CPolterBrain::eNone};
};
SSlot s_slot[2]; // small, big
xr_vector<CPolterBrain*> s_brains;
float s_points{}, s_budget_at{};
bool s_budget_on{};
xr_vector<float> s_lands;
u32 s_pick_frame{}; // one search for a place a frame among all
bool s_off[CPolterBrain::eActs]{}; // console

constexpr float wait_from = 2.f, wait_most = 10.f; // s, see waits()

constexpr LPCSTR act_names[CPolterBrain::eActs + 1] = {"zap", "mine", "ball", "throw", "shield", "surge", "dash", "blow", "nothing"};
constexpr LPCSTR mode_names[] = {"calm", "fight", "search", "cover", "home"};

float now_() { return Device.fTimeGlobal; }
SSlot& slot(CPolterBrain::EAct a) { return s_slot[CPolterBrain::big(a)]; }

// how near the straight way from a to b leads past p, m
float passes(const Fvector& a, const Fvector& b, const Fvector& p)
{
    const float dx = b.x - a.x, dz = b.z - a.z, l = dx * dx + dz * dz;
    const float t = l > EPS_L ? std::clamp(((p.x - a.x) * dx + (p.z - a.z) * dz) / l, 0.f, 1.f) : 0.f;
    return _sqrt(_sqr(a.x + dx * t - p.x) + _sqr(a.z + dz * t - p.z));
}

Fvector up(Fvector p, float h)
{
    p.y += h;
    return p;
}
} // namespace

Fvector nlc_polter::chest(CActor* A) { return up(A->Position(), A->CameraHeight() * 0.7f); }

const xr_vector<CPolterBrain*>& nlc_polter::brains() { return s_brains; }

bool nlc_polter::log_on()
{
    static const bool on = READ_IF_EXISTS(pSettings, r_bool, "m_poltergeist_e", "nlc_ai_log", true);
    return on;
}

bool nlc_polter::free_line(CPoltergeist* object, const Fvector& from, const Fvector& to)
{
    Fvector p = from, dir;
    dir.sub(to, p);
    float len = dir.magnitude();
    if (len < 0.1f)
        return true;
    dir.div(len);
    const CObject* ignore = object;
    for (u32 n = 0; n < 8; ++n)
    {
        collide::rq_result R;
        if (!Level().ObjectSpace.RayPick(p, dir, len, collide::rqtBoth, R, ignore))
            return true;
        if (R.O)
        {
            if (R.O == Actor())
                return true;
            CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(R.O);
            if (O && !smart_cast<CEntityAlive*>(O) && !smart_cast<CInventoryItem*>(O) && O->Radius() > 0.6f && !object->CTelekinesis::is_active_object(O))
                return false;
            ignore = R.O;
        }
        else
        {
            const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + R.element;
            if (GMLib.GetMaterialByIdx(T->material)->fVisTransparencyFactor < 0.05f)
                return false;
            ignore = object;
        }
        const float gone = R.range + 0.02f;
        if (gone >= len)
            return true;
        p.mad(dir, gone);
        len -= gone;
    }
    return false;
}

//////////////////////////////////////////////////////////////////////////
// Budget
//////////////////////////////////////////////////////////////////////////
void nlc_polter::budget_frame()
{
    const float now = now_(), dt = std::clamp(now - s_budget_at, 0.f, 0.5f);
    s_budget_at = now;
    s_lands.erase(std::remove_if(s_lands.begin(), s_lands.end(), [now](float t) { return t < now - 3.f; }), s_lands.end());

    u32 n = 0;
    const CPolterBrain* first = nullptr;
    for (const CPolterBrain* B : s_brains)
        if (B->fighting())
        {
            ++n;
            if (!first)
                first = B;
        }
    if (!first)
    {
        s_budget_on = false;
        return;
    }
    const CPolterBrain::SParams& p = first->params();
    const float k = n > 2 ? p.group.y : n > 1 ? p.group.x : 1.f;
    if (!s_budget_on)
    {
        s_budget_on = true;
        s_points = p.start;
    }
    s_points = std::min(s_points + p.refill * k * dt, p.points * k);
}

void nlc_polter::budget_clear()
{
    s_slot[0] = s_slot[1] = {};
    s_budget_on = false;
    s_lands.clear();
}

bool nlc_polter::lands_free(float at, float gap)
{
    return std::none_of(s_lands.begin(), s_lands.end(), [at, gap](float t) { return _abs(t - at) < gap; });
}
void nlc_polter::lands(float at) { s_lands.push_back(at); }
void nlc_polter::lands_not(float at)
{
    if (const auto it = std::find(s_lands.begin(), s_lands.end(), at); it != s_lands.end())
        s_lands.erase(it);
}

//////////////////////////////////////////////////////////////////////////
CPolterBrain::CPolterBrain(CPoltergeist* object) : m_object(object) {}
CPolterBrain::~CPolterBrain() { on_destroy(); }

LPCSTR CPolterBrain::name(EAct a) { return act_names[a]; }

void CPolterBrain::load(LPCSTR section, bool fire)
{
    m_fire = fire;
    m_p.sense = READ_IF_EXISTS(pSettings, r_float, section, "nlc_sense", 1.f);
    const auto f = [section](LPCSTR key, float def) { return READ_IF_EXISTS(pSettings, r_float, section, key, def); };
    const auto f2 = [section](LPCSTR key, float x, float y) { return READ_IF_EXISTS(pSettings, r_fvector2, section, key, (Fvector2{x, y})); };

    constexpr float costs[eActs] = {1.f, 1.f, 1.f, 2.f, 3.f, 3.f, 3.f, 2.f};
    for (u8 i = 0; i < eActs; ++i)
    {
        string64 key;
        xr_sprintf(key, "nlc_ai_%s", act_names[i]);
        m_p.use[i] = READ_IF_EXISTS(pSettings, r_bool, section, key, true);
        xr_sprintf(key, "nlc_ai_cost_%s", act_names[i]);
        m_p.cost[i] = f(key, costs[i]);
    }
    m_p.cost_bare = f("nlc_ai_cost_surge_bare", 2.f);
    m_p.points = f("nlc_ai_points", 4.f);
    m_p.start = f("nlc_ai_points_start", 2.f);
    m_p.refill = f("nlc_ai_refill", 1.f);
    m_p.group = f2("nlc_ai_group", 1.4f, 1.8f);
    m_p.gap = f("nlc_ai_hit_gap", 0.7f);
    m_p.repeat_k = f("nlc_ai_repeat_k", 0.5f);
    m_p.dist = fire ? f2("nlc_ai_dist_fire", 4.f, 8.f) : f2("nlc_ai_dist", 7.f, 12.f);
    m_p.rest = std::max(f("nlc_ai_rest", 1.f), 0.f);
    m_p.weak = f("nlc_ai_weak", 0.5f);
    m_p.weak_dist = f2("nlc_ai_weak_dist", 10.f, 12.f);
    m_p.stay = f2("nlc_ai_stay", 4.f, 7.f);
    m_p.flank = f("nlc_ai_flank", 2.5f);
    m_p.flank_angle = deg2rad(std::clamp(f("nlc_ai_flank_angle", 60.f), 0.f, 170.f));
    m_p.flank_dist = f2("nlc_ai_flank_dist", 8.f, 12.f);
    m_p.bare_hunts = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_ai_bare_hunts", true);
    m_p.bare_hides = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_ai_bare_hides", true);
    m_p.pass = f("nlc_ai_pass", 2.5f);
    m_p.cover = f2("nlc_ai_cover", 8.f, 15.f);
    m_p.cover_time = f("nlc_ai_cover_time", 10.f);
    m_p.hit_rest = f("nlc_ai_hit_rest", 2.5f);
    m_p.near_ = f("nlc_ai_near", 1.5f);
    m_p.memory = f("nlc_ai_memory", 11.f);
    m_p.lose = std::max(f("nlc_ai_lose", 1.f), 0.f);
    m_p.peace = std::max(f("nlc_ai_load_peace", 1.5f), 0.f);
    m_p.give_up = std::max(f("nlc_ai_give_up", 20.f), m_p.memory);
    m_p.grenade = f("nlc_ai_grenade", 0.4f);
    m_p.grenade_see = f("nlc_ai_grenade_see", 6.f);
    m_p.ground = f2("nlc_ai_ground", 40.f, 25.f);
    m_p.margin = f("nlc_ai_ground_margin", 10.f);
    m_p.away = f("nlc_ai_ground_time", 8.f);
    m_p.height_k = f("nlc_ai_ground_height_k", 3.f);
    m_p.calm = f("nlc_ai_calm", 60.f);
    m_p.noise = f2("nlc_ai_noise", 25.f, 60.f);
    m_p.noise_dist = f("nlc_ai_noise_dist", 25.f);
    m_p.exposures = u8(std::clamp(f("nlc_ai_exposures", 2.f), 1.f, 100.f));
}

void CPolterBrain::reinit()
{
    const float now = now_();
    m_mode = eCalm;
    m_calm_at = -for_good;
    m_rest_until = now + m_p.rest;
    m_felt = m_cover_until = m_line_at = m_next_line = m_go_until = m_stay_until = m_next_pick = m_still_until = m_bad_until = m_want_until = m_flee_until = 0.f;
    m_hit_at = -for_good;
    m_seen_at = m_no_flank = 0.f;
    m_line = m_going = m_hit_here = m_backs = false;
    m_feels = m_lost = false;
    m_had_him = now;
    m_failed = 0;
    m_ground_r = 0.f;
    m_out_since = -1.f;
    m_want = m_last = m_wait = eNone;
    m_grenades.clear();
    m_next_grenade = now + ::Random.randF(0.3f); // not all in the same frame
    m_next_noise = now + ::Random.randF(m_p.noise.x, m_p.noise.y);
    m_bare_until = m_loaded_bare = 0.f;
    m_loaded = eCalm;
    m_loaded_felt = m_peace_until = 0.f;
    m_exposed = 0;
    m_counted = false;
    m_bare_since = m_fades = 0.f;
}

void CPolterBrain::on_spawn()
{
    if (m_object->g_Alive() && std::find(s_brains.begin(), s_brains.end(), this) == s_brains.end())
        s_brains.push_back(this);
}

void CPolterBrain::on_destroy()
{
    s_brains.erase(std::remove(s_brains.begin(), s_brains.end(), this), s_brains.end());
    for (SSlot& S : s_slot)
        if (S.who == this)
            S = {};
    m_mode = eCalm;
    m_want = eNone;
}

void CPolterBrain::save(NET_Packet& P) const
{
    const float now = now_();
    P.w_u32(save_magic);
    P.w_u8(save_version);
    P.w_u8(m_exposed);
    P.w_u8(m_counted);
    P.w_float(m_loaded_bare > 0.f ? m_loaded_bare : bare() ? std::max(m_bare_until - now, 0.1f) : 0.f);
    P.w_float(std::min(calm_for(), for_good));
    P.w_vec3(m_ground);
    P.w_float(m_ground_r);
    const CPolterShell* S = m_object->nlc_shell();
    P.w_u8(!!S);
    if (S)
        S->save(P);
    const CPolterFlame* F = m_object->nlc_fire();
    P.w_u8(!!F);
    if (F)
        F->save(P);
    const bool waits = m_loaded != eCalm; // loaded, not updated since
    P.w_u8(waits ? m_loaded : fighting() ? m_mode : eCalm);
    P.w_float(waits ? m_loaded_felt : std::clamp(now - m_felt, 0.f, for_good));
    P.w_vec3(m_him);
    P.w_u64(waits ? m_loaded_time : Level().GetGameTime());
}

// A save from before this has no such block, what follows is not ours
void CPolterBrain::load(IReader& P)
{
    if (P.elapsed() < int(sizeof(u32) + sizeof(u8)))
        return;
    const auto pos = P.tell();
    if (P.r_u32() != save_magic)
    {
        P.seek(pos);
        return;
    }
    const u8 version = P.r_u8();
    m_exposed = P.r_u8();
    m_counted = !!P.r_u8();
    m_loaded_bare = P.r_float();
    m_calm_at = now_() - P.r_float();
    P.r_fvector3(m_ground);
    m_ground_r = P.r_float();
    if (version < 2)
        return;
    if (P.r_u8())
    {
        if (CPolterShell* S = m_object->nlc_shell())
            S->load(P);
        else
            CPolterShell(m_object).load(P); // another kind under this name now
    }
    if (version < 3)
        return;
    if (P.r_u8())
    {
        if (CPolterFlame* F = m_object->nlc_fire())
            F->load(P, version);
        else
            CPolterFlame(m_object).load(P, version);
    }
    if (version < 5)
        return;
    const u8 was = P.r_u8();
    m_loaded_felt = P.r_float();
    P.r_fvector3(m_him);
    m_loaded_time = P.r_u64();
    m_loaded = was == eFight || was == eCover ? eFight : was == eSearch ? eSearch : eCalm;
}

//////////////////////////////////////////////////////////////////////////
Fvector CPolterBrain::feet() const { return m_object->is_hidden() ? m_object->m_current_position : m_object->Position(); }

Fvector CPolterBrain::core() const { return m_object->is_hidden() ? up(m_object->Position(), m_object->nlc_lift()) : up(m_object->Position(), 1.f); }

Fvector CPolterBrain::aim() const { return knows() && Actor() ? nlc_polter::chest(Actor()) : up(m_him, m_lost ? m_him_h : 1.2f); }

float CPolterBrain::senses() const { return m_object->get_current_detection_level() / std::max(m_object->m_detection_success_level, 0.1f); }

float CPolterBrain::calm_for() const { return m_mode == eCalm ? now_() - m_calm_at : 0.f; }

float CPolterBrain::outside(const Fvector& p) const
{
    if (m_object->Home->has_home())
        return m_object->Home->nlc_outside(p, m_p.height_k);
    if (m_ground_r <= 0.f)
        return -1.f;
    Fvector d;
    d.sub(p, m_ground).y *= m_p.height_k;
    return d.magnitude() - m_ground_r;
}

// where the fight begins, for those the level gave no home. Kept until it has been calm for a while: it does not follow him step by step
void CPolterBrain::ground_here()
{
    if (m_ground_r > 0.f || m_object->Home->has_home())
        return;
    m_ground = feet();
    collide::rq_result R;
    const bool roof = !!Level().ObjectSpace.RayPick(up(m_ground, 1.f), Fvector{0.f, 1.f, 0.f}, 30.f, collide::rqtStatic, R, m_object);
    m_ground_r = roof ? m_p.ground.y : m_p.ground.x;
    if (m_mode == eCalm)
        m_calm_at = now_(); // it keeps it for a while even if no fight comes of it: he may be outside
    POLTER_LOG(m_object, "its ground is here now, %.0f m, %s", m_ground_r, roof ? "indoors" : "outdoors");
}

void CPolterBrain::mode(EMode m, float now, LPCSTR why)
{
    if (m == m_mode)
        return;
    POLTER_LOG(m_object, "%s -> %s: %s", mode_names[m_mode], mode_names[m], why);
    if (m_mode == eCalm || m_mode == eHome)
    {
        m_out_since = -1.f;
        m_line_at = m_seen_at = now;
        m_stay_until = 0.f; // to its distance at once
    }
    m_mode = m;
    m_lost = false;
    m_had_him = now;
    m_going = m_hit_here = false;
    m_want = m_wait = eNone;
    m_failed = 0;
    m_flee_until = 0.f;
    if (m == eCalm)
    {
        m_calm_at = now;
        m_grenades.clear();
        m_next_noise = now + ::Random.randF(m_p.noise.x, m_p.noise.y);
    }
}

void CPolterBrain::end(float now, LPCSTR why) { mode(m_object->Home->has_home() || m_ground_r <= 0.f ? eCalm : eHome, now, why); }

void CPolterBrain::on_hit(const SHit& H)
{
    if (!m_object->g_Alive() || !Actor() || H.who != Actor() || m_object->get_actor_ignore())
        return;
    const float now = now_();
    if (now - m_hit_at > m_p.hit_rest)
    {
        m_hit_here = true; // until it has found a place to go: more hits do not take it back
        m_hit_at = now;
    }
    m_him = Actor()->Position();
    m_felt = now;
    ground_here();
    // a fight goes on a little beyond the edge, none begins there
    if (!hunts() && outside(m_him) > (m_mode == eFight || m_mode == eSearch ? m_p.margin : 0.f))
    {
        m_cover_until = now + m_p.cover_time;
        mode(eCover, now, "shot from outside of its ground");
    }
    // else update() sees it: a hit fills its senses
}

void CPolterBrain::still(float s)
{
    m_still_until = std::max(m_still_until, now_() + s);
}

//////////////////////////////////////////////////////////////////////////
// Attacks
//////////////////////////////////////////////////////////////////////////
bool CPolterBrain::can_attack() const
{
    const CActor* A = Actor();
    return A && A->g_Alive() && m_object->g_Alive() && m_object->is_hidden() && !bare() && m_object->is_ability_enabled() && !m_object->get_actor_ignore() && !rests() &&
        (m_mode == eFight || m_mode == eSearch);
}
bool CPolterBrain::peace() const { return now_() < m_peace_until && m_peace_until - now_() <= m_p.peace; }
bool CPolterBrain::rests() const { return peace() || (now_() < m_rest_until && m_rest_until - now_() <= m_p.rest); } // or the time has jumped
bool CPolterBrain::weak() const
{
    const CPolterShell* S = m_object->nlc_shell();
    return S && !bare() && S->share() < m_p.weak;
}
bool CPolterBrain::acting() const { return s_slot[0].who == this || s_slot[1].who == this; }

// Throws are cheap and ready again at once: without this one that throws leaves a second one no points for its surge or shield, ever
void CPolterBrain::waits(float now)
{
    EAct a = eNone;
    if (can_attack() && knows() && m_line)
    {
        const CPolterShell* S = m_object->nlc_shell();
        if (m_fire ? m_object->nlc_surge_ready() || m_object->nlc_dash_ready() : S && S->wants_shield(now))
            a = m_fire ? eSurge : eShield;
        if (a != eNone && (!m_p.use[a] || s_off[a]))
            a = eNone;
    }
    if (a != m_wait || now - m_wait_at > wait_most) // whatever keeps it from it, the others go on
        m_wait_at = now;
    m_wait = a;
}

const CPolterBrain* CPolterBrain::first_waiting()
{
    const CPolterBrain* first = nullptr;
    for (const CPolterBrain* B : s_brains)
        if (B->m_wait != eNone && now_() - B->m_wait_at > wait_from && B->can_attack() && (!first || B->m_wait_at < first->m_wait_at))
            first = B;
    return first;
}

bool CPolterBrain::may(EAct a) const
{
    if (m_want != a || !can_attack() || slot(a).who || s_points < m_p.cost[a])
        return false;
    if (m_object->nlc_shell() && (m_object->nlc_shell()->slip().on() || m_object->nlc_shell()->returns() || m_object->nlc_shell()->regrows())) // it or its stones are on the way. What it holds and what it saves up for stays
        return false;
    const CPolterBrain* B = first_waiting();
    return !B || B == this || (!big(a) && s_points - m_p.cost[a] >= B->m_p.cost[B->m_wait]);
}

bool CPolterBrain::can_pay(EAct a) const
{
    if (!m_p.use[a] || s_off[a] || !m_object->g_Alive() || !m_object->is_hidden() || bare() || !m_object->is_ability_enabled() || m_object->get_actor_ignore() || rests() || slot(a).who ||
        s_points < m_p.cost[a])
        return false;
    const CPolterBrain* B = first_waiting();
    return !B || B == this || (!big(a) && s_points - m_p.cost[a] >= B->m_p.cost[B->m_wait]);
}

bool CPolterBrain::allowed(EAct a) const { return m_p.use[a] && !s_off[a]; }

bool CPolterBrain::ready_bare(EAct a) const
{
    const CActor* A = Actor();
    return allowed(a) && A && A->g_Alive() && m_object->g_Alive() && bare() && !fading() && !m_object->is_hidden() && m_object->is_ability_enabled() && !m_object->get_actor_ignore() &&
        fighting() && !peace() && !slot(a).who && s_points >= (a == eSurge ? m_p.cost_bare : m_p.cost[a]);
}

float CPolterBrain::bare_left() const { return bare() ? std::max(m_bare_until - now_(), 0.f) : 0.f; }
float CPolterBrain::bare_for() const { return bare() ? now_() - m_bare_since : 0.f; }

void CPolterBrain::take(EAct a, LPCSTR how)
{
    s_points -= a == eSurge && bare() ? m_p.cost_bare : m_p.cost[a];
    slot(a) = {this, a};
    m_last = a;
    m_want = m_wait = eNone;
    m_forced_until = 0.f;
    POLTER_LOG(m_object, "%s, %.1f m, %s, %.1f points left", name(a), m_object->Position().distance_to(aim()), how, s_points);
}

void CPolterBrain::done(EAct a)
{
    SSlot& S = slot(a);
    if (S.who == this && S.act == a)
        S = {};
}

// It settles on one attack and may save up for it; after a while it thinks again
void CPolterBrain::wants(float now)
{
    waits(now);
    if (!can_attack())
    {
        m_want = eNone;
        return;
    }
    const CPolterShell* S = m_object->nlc_shell();
    if (S && S->shield_up()) // nothing else meanwhile
    {
        m_want = eNone;
        return;
    }
    if (S && m_p.use[eShield] && !s_off[eShield] && !slot(eShield).who && S->wants_shield(now)) // before all others, and it saves up for it
    {
        m_want = eShield;
        m_want_until = now + 1.f;
        return;
    }
    if (m_want == eShield)
        m_want = eNone;
    const bool surges = m_fire && m_object->nlc_surge_ready(), dashes = m_fire && m_object->nlc_dash_ready();
    const bool big_ = allowed(eSurge) && !slot(eSurge).who && (surges || (m_line && allowed(eDash) && dashes)); // it could do it now
    if (now >= m_forced_until || m_forced_until > now + 10.f)
    {
        if (m_want == eBall && big_) // only what fills its pauses
            m_want = eNone;
        if (m_fire && m_want == eSurge && !surges && !dashes) // no way for it: do not wait it out
            m_want = eNone;
    }
    if (m_want != eNone && now < m_want_until && !slot(m_want).who)
        return;

    const float dist = m_object->Position().distance_to(aim());
    float w[eActs]{};
    if (!m_fire)
    {
        if (knows() && m_line && m_object->nlc_strike()->zap_ready(dist))
            w[eZap] = 1.7f - std::min(dist / 12.f, 1.2f); // near
        if (m_object->nlc_throw_ready())
            w[eThrow] = 0.5f + std::min(dist / 12.f, 1.2f); // far
        if (S && knows() && S->mine_ready(now))
            w[eMine] = 1.f; // he runs
    }
    else if (knows() && big_)
        w[eSurge] = 1.f;
    else if (knows() && m_line && m_object->nlc_fire()->ready_ball())
        w[eBall] = 1.f;

    float sum = 0.f;
    for (u8 i = 0; i < eActs; ++i)
    {
        if (!m_p.use[i] || s_off[i] || slot(EAct(i)).who)
            w[i] = 0.f;
        if (i == m_last)
            w[i] *= m_p.repeat_k;
        sum += w[i];
    }
    m_want = eNone;
    m_want_until = now + 1.5f + (m_p.refill > 0.f ? 1.f / m_p.refill : 0.f);
    if (sum <= 0.f)
        return;
    float r = ::Random.randF(sum);
    for (u8 i = 0; i < eActs; ++i)
    {
        if (w[i] <= 0.f)
            continue;
        m_want = EAct(i); // the last one takes a rounding remainder
        if (r < w[i])
            break;
        r -= w[i];
    }
}

//////////////////////////////////////////////////////////////////////////
// Where it goes
//////////////////////////////////////////////////////////////////////////
void CPolterBrain::look(float now)
{
    if (now >= m_next_line)
    {
        m_next_line = now + ::Random.randF(0.2f, 0.3f);
        const CActor* A = Actor();
        if (m_mode == eFight && !bare() && m_p.lose > 0.f && A && (m_lost || !m_feels))
        {
            const bool sees = nlc_polter::free_line(m_object, core(), nlc_polter::chest(Actor()));
            if (sees)
                m_had_him = now;
            if (m_lost != (!sees && now - m_had_him > m_p.lose))
            {
                m_lost = !m_lost;
                if (m_lost)
                    POLTER_LOG(m_object, "he sneaked away, it knows only where he was, %.1f m from here", m_object->Position().distance_to(m_him));
                else
                {
                    m_him = A->Position();
                    m_felt = now;
                    POLTER_LOG(m_object, "it sees him again, %.1f m", m_object->Position().distance_to(m_him));
                }
            }
        }
        m_line = nlc_polter::free_line(m_object, core(), aim());
    }
    if (m_line)
        m_line_at = m_seen_at = now;
}

bool CPolterBrain::pick(EPick what, float now, LPCSTR why, bool flank)
{
    if (now < m_next_pick || s_pick_frame == Device.dwFrame)
        return false;
    s_pick_frame = Device.dwFrame;
    m_next_pick = now + 0.5f;

    const Fvector self = feet(), target = aim(), center = what == eRing ? m_him : what == eAway ? m_bomb : self;
    Fvector2 r = what == eRing ? m_p.dist : what == eAway ? Fvector2{m_p.grenade_see + 1.f, m_p.grenade_see + 6.f} : m_p.cover;
    const bool few = what == eRing && weak();
    if (few)
        r = m_p.weak_dist;
    if (flank)
        r = m_p.flank_dist;
    const float self_dist = self.distance_to(m_him);
    const bool any = !flank && m_failed >= (bare() ? 1u : 3u); // a corridor, or he stands at the edge of its ground: anything that brings it nearer or gives another angle
    if (any && what != eAway)
        r = {r.x * 0.6f, r.y * 1.8f};
    const float turn = ::Random.randF(PI_MUL_2), clear = std::min(m_p.pass, self.distance_to_xz(m_him) - 0.1f);
    u32 rays = 6;
    const auto go = [&](const Fvector& pos, u32 node) {
        m_go = pos;
        m_go_node = node;
        m_going = true;
        m_backs = false;
        m_hides = what == eHidden;
        m_go_until = now + 3.f + 2.f * self.distance_to(pos) / fly_speed;
        POLTER_LOG(m_object, "moves %.1f m to %.1f m from him: %s", self.distance_to(pos), pos.distance_to(m_him), why);
    };
    Fvector far_pos{};
    u32 far_node = u32(-1);
    float far_dist = 0.f;
    for (u32 i = 0; i < 18 && rays; ++i)
    {
        const float a = turn + 2.4f * float(i), d = ::Random.randF(r.x, r.y);
        Fvector pos, wanted = center;
        wanted.x += _cos(a) * d;
        wanted.z += _sin(a) * d;
        u32 node;
        if (!ai().level_graph().valid_vertex_position(wanted) || !m_object->nlc_point_on_map(wanted, pos, node))
            continue;
        pos.y = ai().level_graph().vertex_plane_y(node, pos.x, pos.z);
        // his floor or its own: he may stand on something high
        if ((_abs(pos.y - center.y) > 3.f && _abs(pos.y - self.y) > 3.f) || outside(pos) > 0.f || pos.distance_to(self) < 2.f)
            continue;
        if (now < m_bad_until && pos.distance_to(m_bad) < 4.f)
            continue;
        if (passes(self, pos, m_him) < clear || (what != eRing && pos.distance_to(m_him) < 4.f))
            continue;
        if (flank)
        {
            const Fvector here{self.x - m_him.x, 0.f, self.z - m_him.z}, there{pos.x - m_him.x, 0.f, pos.z - m_him.z};
            if (_abs(angle_normalize_signed(here.getH() - there.getH())) < m_p.flank_angle)
                continue;
        }
        if (few && pos.distance_to(m_him) < std::min(self_dist, m_p.weak_dist.x) - 0.5f) // never nearer than it is
            continue;
        const bool taken = std::any_of(s_brains.begin(), s_brains.end(), [this, &pos](const CPolterBrain* B) {
            return B != this && B->busy() && (B->m_going ? B->m_go : B->feet()).distance_to(pos) < 4.f;
        });
        if (taken)
            continue;
        if (what != eAway)
        {
            --rays;
            const bool free = nlc_polter::free_line(m_object, up(pos, 1.f), target);
            if (what == eHidden && free)
            {
                if (const float d2 = pos.distance_to(m_him); any && d2 > far_dist)
                {
                    far_dist = d2;
                    far_pos = pos;
                    far_node = node;
                }
                continue;
            }
            if (what == eRing && !free && !any && !few)
                continue;
            // the surge runs along the ground
            if (m_fire && what == eRing && free && !any && !nlc_polter::free_line(m_object, up(pos, 0.4f), up(m_him, 0.4f)))
                continue;
        }
        go(pos, node);
        m_failed = 0;
        return true;
    }
    if (far_node != u32(-1)) // nowhere to hide: at least it keeps moving, as far from him as it gets. it goes on like that
    {
        ++m_failed;
        go(far_pos, far_node);
        return true;
    }
    if (flank) // the old way then, for a while
    {
        m_no_flank = now + 6.f;
        m_next_pick = now;
        return false;
    }
    if (++m_failed == 6)
        POLTER_LOG(m_object, "finds no place: %s", why);
    return false;
}

void CPolterBrain::moves(float now)
{
    const Fvector self = feet();
    if (m_going)
    {
        const bool there = self.distance_to_xz(m_go) < 1.f;
        if (!there && now > m_go_until)
        {
            POLTER_LOG(m_object, "does not get there, %.1f m left", self.distance_to(m_go));
            m_bad = m_go;
            m_bad_until = now + 15.f;
        }
        if (there || now > m_go_until)
        {
            m_going = false;
            m_stay_until = now + (there ? ::Random.randF(m_p.stay.x, m_p.stay.y) : 0.f);
            m_line_at = now;
            if (m_mode == eHome)
                mode(eCalm, now, there ? "home" : "no way home");
        }
    }
    if (m_mode == eHome)
    {
        if (!m_going)
        {
            Fvector pos;
            u32 node;
            if (self.distance_to_xz(m_ground) < 2.f || !ai().level_graph().valid_vertex_position(m_ground) || !m_object->nlc_point_on_map(m_ground, pos, node))
            {
                mode(eCalm, now, "home");
                return;
            }
            m_go = pos;
            m_go_node = node;
            m_going = true;
            m_go_until = now + 3.f + 2.f * self.distance_to(pos) / fly_speed;
        }
        return;
    }
    if (const CPolterShell* S = m_object->nlc_shell(); S && S->shield_up())
    {
        m_hit_here = false;
        m_flee_until = 0.f;
        if (!m_going && m_line && now >= m_still_until && !pick(eHidden, now, "behind its shield") && m_failed)
            back_off(now);
        return;
    }
    if (m_backs) // the shield is gone
        m_backs = m_going = false;
    if (const CPolterFlame* F = m_object->nlc_fire(); F && F->comes()) // the more it is fed, the more it wants to him
    {
        m_hit_here = false;
        m_flee_until = 0.f;
        Fvector pos;
        u32 node;
        m_going = self.distance_to(m_him) > F->comes_near() && ai().level_graph().valid_vertex_position(m_him) && m_object->nlc_point_on_map(m_him, pos, node);
        if (m_going)
        {
            m_go = pos;
            m_go_node = node;
            m_go_until = now + 1.5f;
        }
        return;
    }
    if (now < m_flee_until)
    {
        if (pick(eAway, now, "a grenade"))
            m_flee_until = 0.f;
        return;
    }
    if (now < m_still_until)
        return;

    if (m_mode == eCover)
    {
        if (!m_going && (m_line || m_hit_here) && pick(eHidden, now, "cover"))
            m_hit_here = false;
        return;
    }
    if (m_hit_here)
    {
        if (!m_going)
        {
            m_bad = self;
            m_bad_until = now + 8.f;
            m_going = false;
            if (!pick(eRing, now, "hit here"))
                return; // the next update tries again
        }
        m_hit_here = false;
        return;
    }
    const float dist = self.distance_to(m_him);
    if (m_going)
    {
        if (m_go.distance_to(m_him) > m_p.dist.y * 1.6f && self.distance_to(m_go) > 2.f && m_failed == 0)
            pick(eRing, now, "he moved on");
        return;
    }
    if (const CPolterFlame* F = m_object->nlc_fire(); F && m_mode == eFight && knows() && m_line && F->waits_far(dist)) // it closes in with a dash
    {
        if (m_far_since < 0.f || m_far_since > now)
            m_far_since = now;
        if (now - m_far_since < 5.f) // up to 3 s until it is ready, then some time for points and a free lane
            return;
    }
    else
        m_far_since = -1.f;
    if (weak()) // it does not come nearer for a free line: it waits for him, now and then in another place
    {
        if (dist < m_p.weak_dist.x * 0.8f)
            pick(eRing, now, "few stones left, away from him");
        else if (now > m_stay_until)
            pick(eRing, now, "few stones left, it stays far away");
    }
    else if (dist < m_p.dist.x * 0.6f)
        pick(eRing, now, "he is too near");
    else if (dist > (m_fire ? std::max(std::min(m_p.dist.y * 1.4f, m_object->nlc_fire()->surge_from()), m_p.dist.y) : m_p.dist.y * 1.4f)) // a fire one: near enough for a surge
        pick(eRing, now, "he is too far");
    else if (!m_line && !m_fire && m_mode == eFight && m_p.flank > 0.f && (now >= m_no_flank || m_no_flank > now + 10.f)) // before the old rule, that one would always be first
    {
        if (now - std::max(m_seen_at, m_line_at) > m_p.flank)
            pick(eRing, now, "he hides, from another side", true);
    }
    else if (!m_line && now - m_line_at > 1.5f)
        pick(eRing, now, m_mode == eSearch ? "looks for him" : "no line to him");
    else if (now > m_stay_until)
        pick(eRing, now, "long enough here");
}

float CPolterBrain::fly_k() const
{
    if (backs_off())
        return m_object->nlc_shell()->back_speed() / fly_speed;
    const CPolterFlame* F = m_object->nlc_fire();
    return F && F->comes() ? F->comes_speed() : 1.f;
}

void CPolterBrain::behind_shield()
{
    m_going = m_backs = m_hit_here = false;
    m_still_until = 0.f; // a hit on its core raised it: it backs off at once all the same
    m_failed = 0;
    m_next_pick = 0.f;
    m_line = true; // it was a moment ago
    m_object->target_height = 1.1f; // the middle of the shield
    m_object->time_height_updated = Device.dwTimeGlobal + 6000;
}

// no place out of his sight: straight away from him, slowly enough for the shield to come along
void CPolterBrain::back_off(float now)
{
    const Fvector self = feet();
    Fvector d, pos;
    d.sub(self, m_him).y = 0.f;
    u32 node;
    for (const Fvector2 way : {Fvector2{0.f, 4.f}, Fvector2{0.f, 2.5f}, Fvector2{0.6f, 2.5f}, Fvector2{-0.6f, 2.5f}}) // to the side, m
    {
        Fvector wanted;
        wanted.setHP(d.getH() + way.x, 0.f);
        wanted.mul(way.y).add(self);
        if (!ai().level_graph().valid_vertex_position(wanted) || !m_object->nlc_point_on_map(wanted, pos, node) || pos.distance_to(m_him) < self.distance_to(m_him) + 1.f ||
            outside(pos) > 0.f)
            continue;
        m_go = pos;
        m_go.y = ai().level_graph().vertex_plane_y(node, pos.x, pos.z);
        m_go_node = node;
        m_going = m_backs = true;
        m_go_until = now + 3.f;
        POLTER_LOG(m_object, "backs off behind its shield");
        return;
    }
}

void CPolterBrain::force(EAct a)
{
    const float now = now_();
    if (Actor())
        m_him = Actor()->Position();
    m_felt = now;
    ground_here();
    mode(eFight, now, "console");
    m_lost = false;
    m_had_him = now;
    m_next_line = 0.f;
    for (CPolterBrain* B : s_brains)
        B->m_wait = eNone;
    m_want = a;
    m_want_until = m_forced_until = now + 10.f;
    m_rest_until = 0.f;
    s_points = std::max(s_points, m_p.cost[a]);
}

// on foot: the electric one out of his sight, the fire one at him
void CPolterBrain::moves_bare(float now)
{
    if (fading())
    {
        m_going = false;
        return;
    }
    // after him only in a fight and not out of its ground: walking away is always possible, unless it is exposed for good. Else it does not stand there to be
    // shot at: out of his sight. Or back to its middle, or it stands
    const bool after = m_fire && fighting() && (hunts() || outside(m_him) <= m_p.margin);
    if (m_fire && (after || !m_p.bare_hides || bare_for_good()))
    {
        m_going = m_hides = false;
        Fvector pos;
        u32 node;
        if (!after && (m_ground_r <= 0.f || outside(feet()) <= 0.f))
            return;
        const Fvector& to = after ? m_him : m_ground;
        if (feet().distance_to(to) > 1.5f && ai().level_graph().valid_vertex_position(to) && m_object->nlc_point_on_map(to, pos, node))
        {
            m_go = pos;
            m_go_node = node;
            m_going = true;
        }
        return;
    }
    if (m_going && (feet().distance_to_xz(m_go) < 1.f || now > m_go_until || (m_fire && !m_hides)))
        m_going = false;
    if (!m_going && m_line)
        pick(eHidden, now, "bare, away from him");
}

bool CPolterBrain::move_to(Fvector& p, u32& node) const
{
    if (!m_going || ((!bare() || m_fire) && now_() < m_still_until) || (m_object->nlc_shell() && m_object->nlc_shell()->rooted()))
        return false;
    p = m_go;
    node = m_go_node;
    return true;
}

void CPolterBrain::grenades(float now)
{
    if (now < m_next_grenade || (m_object->nlc_fire() && m_object->nlc_fire()->acts())) // it sees them after its surge or dash, whose way is fixed
        return;
    m_next_grenade = now + 0.3f;
    static xr_vector<CObject*> near_ones;
    Level().ObjectSpace.GetNearest(near_ones, m_object->Position(), m_p.grenade_see, m_object);
    for (CObject* O : near_ones)
    {
        CGrenade* G = smart_cast<CGrenade*>(O);
        if (!G || G->H_Parent() || G->getDestroy() || G->destroy_time() == 0xffffffff || std::find(m_grenades.begin(), m_grenades.end(), G->ID()) != m_grenades.end())
            continue;
        m_grenades.push_back(G->ID());
        const bool runs = ::Random.randF() < m_p.grenade;
        POLTER_LOG(m_object, "a grenade, %.1f m: %s", G->Position().distance_to(m_object->Position()), runs ? "goes away from it" : "stays");
        if (!runs)
            continue;
        if (CPolterStrike* Z = m_object->nlc_strike(); Z && Z->opens()) // it does not fly with its stones open
            Z->zap_drop("a grenade");
        m_bomb = G->Position();
        m_next_pick = m_still_until = 0.f;
        m_flee_until = now + 1.5f; // moves() looks for the place, it may take more than one search
        return;
    }
}

// Before a fight: things move and knock near it. More often while its senses rise
void CPolterBrain::noises(float now, float dist)
{
    if (dist > m_p.noise_dist || outside(m_him) > 0.f)
    {
        m_next_noise = std::max(m_next_noise, now + 3.f);
        return;
    }
    const float level = std::clamp(m_object->get_current_detection_level() / std::max(m_object->m_detection_success_level, 0.1f), 0.f, 1.f);
    if (now < m_next_noise - m_p.noise.y * 0.6f * level || now - m_hit_at < 3.f)
        return;
    m_next_noise = now + std::max(::Random.randF(m_p.noise.x, m_p.noise.y), m_p.noise.y * 0.6f * level + 4.f);
    if (::Random.randI(3) && m_object->PhysicalImpulse(m_object->Position()))
        POLTER_LOG(m_object, "moves something, %.1f m from him, senses at %.0f%%", dist, level * 100.f);
    else
    {
        m_object->StrangeSounds(m_object->Position());
        POLTER_LOG(m_object, "makes a noise, %.1f m from him, senses at %.0f%%", dist, level * 100.f);
    }
}

//////////////////////////////////////////////////////////////////////////
// Exposed
//////////////////////////////////////////////////////////////////////////
void CPolterBrain::exposed(LPCSTR why, float seconds, bool counts)
{
    if (!m_object->g_Alive())
        return;
    const bool was = bare();
    if (counts && !(was && m_counted) && m_exposed < 255)
        ++m_exposed;
    m_counted = counts || (was && m_counted);
    const bool last = m_exposed >= m_p.exposures;
    m_fades = 0.f;
    m_still_until = 0.f; // it turns to him at once
    if (!was)
        m_bare_since = now_();
    if (!was)
        m_failed = 0; // places it did not find while it flew say nothing about these
    m_object->nlc_body_whole();
    m_bare_until = std::max(m_bare_until, now_() + (last ? for_good : std::max(seconds, 0.1f)));
    m_going = m_hit_here = false;
    m_next_pick = 0.f;
    m_want = m_wait = eNone;
    POLTER_LOG(m_object, "exposed, %u of %u%s: %s", u32(m_exposed), u32(m_p.exposures), last ? ", for good" : "", why);
    m_object->CEnergyHolder::deactivate(); // Show
}

void CPolterBrain::hidden_again(LPCSTR why)
{
    if (!bare() || fading())
        return;
    m_going = false;
    POLTER_LOG(m_object, "hides again: %s", why);
    const float s = m_object->g_Alive() ? m_object->nlc_goes() : 0.f;
    if (s <= 0.f)
        hide_now();
    else
        m_fades = now_() + s;
}

//////////////////////////////////////////////////////////////////////////
void CPolterBrain::hide_now()
{
    if (!bare())
        return;
    m_bare_until = m_fades = 0.f;
    m_going = false;
    m_rest_until = now_() + m_p.rest; // nothing covers the end of its hiding
    m_object->CEnergyHolder::activate(); // Hide
}

void CPolterBrain::hold(float s)
{
    if (bare() && !fading() && !bare_for_good())
        m_bare_until = std::max(m_bare_until, now_()) + s;
}

void CPolterBrain::dies(float s)
{
    m_fades = 0.f;
    m_object->nlc_body_whole();
    m_going = false;
    m_bare_until = std::max(m_bare_until, now_() + s);
}

void CPolterBrain::update()
{
    if (!m_object->g_Alive())
        return;
    const float now = now_();
    if (fading() && now >= m_fades)
        hide_now();
    if (m_loaded != eCalm && Actor())
    {
        const EMode was = std::exchange(m_loaded, eCalm);
        const u64 time = Level().GetGameTime();
        if (time - std::min(m_loaded_time, time) < 10 * 60 * 1000 && Actor()->g_Alive() && !m_object->get_actor_ignore() && Actor()->Position().distance_to(m_object->Position()) < 80.f) // else it was offline, or he has been away
        {
            m_felt = was == eFight ? now : now - m_loaded_felt; // it takes a while until its senses have him again
            m_peace_until = now + m_p.peace;
            mode(was, now, "as it was saved");
            m_lost = was == eFight && m_p.lose > 0.f && m_loaded_felt > m_p.lose; // else a load would tell it where he hides
            m_him_h = std::clamp(nlc_polter::chest(Actor()).y - Actor()->Position().y, 0.3f, 1.6f);
        }
    }
    if (m_loaded_bare > 0.f)
    {
        const bool counted = m_counted;
        m_object->nlc_fall(0.f);
        if (Actor())
            m_him = Actor()->Position(); // it turns to him
        exposed("as it was saved", std::exchange(m_loaded_bare, 0.f), false);
        m_counted = counted;
    }
    if (bare() && !fading() && !bare_for_good() && now >= m_bare_until && (!m_object->nlc_fire() || !m_object->nlc_fire()->acts()) && (!m_object->nlc_shell() || m_object->nlc_shell()->rebuild(now)))
        hidden_again("its time is over");

    // it flies through anomalies, on foot it walks round them
    CAnomalyDetector& D = m_object->anomaly_detector();
    if (m_object->is_hidden())
    {
        if (!D.nlc_suspended())
            D.nlc_suspend();
    }
    else
    {
        if (D.nlc_suspended())
            D.nlc_resume();
        D.activate();
    }

    CActor* A = Actor();
    if (!A || !A->g_Alive() || m_object->get_actor_ignore())
    {
        if (m_mode != eCalm)
            mode(eCalm, now, "no player to fight");
        m_going = false;
        return;
    }

    const float dist = A->Position().distance_to(m_object->Position());
    const bool feels = dist < m_p.near_ || m_object->get_current_detection_level() >= m_object->m_detection_success_level;
    m_feels = feels;
    if (feels || bare())
    {
        m_lost = false;
        m_had_him = now;
    }
    if (feels || knows() || m_mode == eCalm || bare())
    {
        m_him = A->Position();
        m_him_h = std::clamp(nlc_polter::chest(A).y - m_him.y, 0.3f, 1.6f);
    }
    if (feels)
        m_felt = now;

    if (m_mode == eCalm && !m_object->Home->has_home() && m_ground_r > 0.f && now - m_calm_at > m_p.calm)
    {
        m_ground_r = 0.f;
        POLTER_LOG(m_object, "calm for %.0f s, its ground is anywhere again", m_p.calm);
    }

    if (m_mode == eCover)
    {
        const float out = outside(A->Position());
        if (hunts() || (out <= 0.f && feels))
            mode(eFight, now, "he came in");
        else if (now > m_cover_until)
        {
            if (out > m_p.margin || !feels)
                end(now, "he shot from outside and does not come");
            else
                mode(eFight, now, "he stays at the edge of its ground");
        }
    }
    if ((m_mode == eCalm || m_mode == eHome) && feels)
    {
        ground_here();
        if (hunts() || outside(m_him) <= 0.f)
            mode(eFight, now, dist < m_p.near_ ? "he is right here" : now - m_hit_at < 1.f ? "hit" : "it feels him");
    }
    if (m_mode == eFight && now - m_felt > m_p.memory)
        mode(eSearch, now, "he keeps still");
    if (m_mode == eSearch)
    {
        if (feels)
            mode(eFight, now, "it feels him again");
        else if (now - m_felt > m_p.give_up)
            end(now, "it gives up");
    }
    if (m_mode == eFight || m_mode == eSearch)
    {
        if (hunts() || outside(knows() ? A->Position() : m_him) <= m_p.margin)
            m_out_since = -1.f;
        else if (m_out_since < 0.f)
            m_out_since = now;
        else if (now - m_out_since > m_p.away)
            end(now, "he left its ground");
    }

    if (bare())
    {
        look(now);
        moves_bare(now);
        return;
    }
    if (m_mode == eCalm)
    {
        noises(now, dist);
        return;
    }
    if (m_mode != eHome)
    {
        look(now);
        grenades(now);
    }
    moves(now);
    wants(now);
}

//////////////////////////////////////////////////////////////////////////
// Console: nlc_polter_ai
//////////////////////////////////////////////////////////////////////////
void CPolterBrain::command(LPCSTR what, int n)
{
    const float now = now_();
    if (!xr_strcmp(what, "flank"))
    {
        m_p.flank = (n >= 0 ? !!n : m_p.flank <= 0.f) ? 2.5f : 0.f;
        Msg("~ [polter] from another side when you hide: %s", m_p.flank > 0.f ? "on" : "off");
        return;
    }
    if (!xr_strcmp(what, "expose"))
        exposed("console", 12.f, true);
    else if (!xr_strcmp(what, "last"))
    {
        m_exposed = u8(m_p.exposures - 1);
        hide_now();
        exposed("console", 12.f, true);
    }
    else if (!xr_strcmp(what, "rebuild")) // its time in the open is over: it takes up its stones, then it hides
    {
        if (!bare())
            exposed("console", 0.1f, false);
        m_exposed = std::min(m_exposed, u8(m_p.exposures - 1));
        m_bare_until = now + 0.1f;
        if (CPolterShell* S = m_object->nlc_shell())
            S->to_rebuild(now);
    }
    else if (!xr_strcmp(what, "hide"))
    {
        m_exposed = 0;
        hidden_again("console");
        if (CPolterShell* S = m_object->nlc_shell())
            S->restore("console");
    }
    else if (!xr_strcmp(what, "fight"))
    {
        if (Actor())
            m_him = Actor()->Position();
        m_felt = now;
        ground_here();
        mode(eFight, now, "console");
        m_lost = false;
        m_had_him = now;
    }
    else if (!xr_strcmp(what, "calm"))
        end(now, "console");
    Msg("~ [polter] %s: %s, health %.2f, exposed %u of %u%s, he is %.1f m away, senses %.1f, last felt %.1f s ago, %s, %.1f m %s its ground", m_object->cName().c_str(), mode_names[m_mode],
        m_object->GetfHealth(), u32(m_exposed), u32(m_p.exposures), bare() ? ", bare" : "", Actor() ? Actor()->Position().distance_to(m_object->Position()) : 0.f,
        m_object->get_current_detection_level(), now - m_felt, m_line ? "free line" : "no line", _abs(outside(m_him)), outside(m_him) > 0.f ? "outside of" : "inside");
    if (CPolterShell* S = m_object->nlc_shell())
        S->command(what, n);
    if (CPolterFlame* F = m_object->nlc_fire())
        F->command(what, n);
    m_object->nlc_tele_info();
}

void nlc_polter::ai_command(LPCSTR args)
{
    string64 word{};
    int on = -1;
    if (args)
        sscanf(args, "%63s %d", word, &on);
    for (u8 i = 0; i < CPolterBrain::eActs; ++i)
        if (!xr_strcmp(word, act_names[i]))
        {
            s_off[i] = on >= 0 ? !on : !s_off[i];
            Msg("~ [polter] %s is %s", word, s_off[i] ? "off" : "on");
            return;
        }
    if (!xr_strcmp(word, "lamps"))
    {
        nlc_lamps::test(float(std::clamp(on, 0, 10)) / 10.f, 10.f);
        Msg("~ [polter] all lamps are disturbed at %d of 10 for 10 s", std::clamp(on, 0, 10));
        return;
    }
    if (!xr_strcmp(word, "alight"))
    {
        nlc_polter::alight(u16(-1));
        Msg("~ [polter] your sleeves burn, the looks only");
        return;
    }
    if (!xr_strcmp(word, "sense"))
    {
        const bool fire = args && strstr(args, "fire");
        nlc_polter::sense_test(float(std::max(on, 0)), fire);
        Msg("~ [polter] for 10 s as if %s one sensed you at %d ( noticed at 10 )", fire ? "a fire" : "an electric", std::max(on, 0));
        return;
    }
    CPolterBrain* best = nullptr;
    float d = flt_max;
    if (Actor())
        for (CPolterBrain* B : s_brains)
            if (const float t = B->object()->Position().distance_to(Actor()->Position()); t < d)
            {
                d = t;
                best = B;
            }
    Msg("~ [polter] nlc_polter_ai info | fight | calm | expose | rebuild | last | hide ( the nearest one ), zap | mine | ball | throw | shield | surge | dash | blow 0 or 1 ( all of them ), sense 0 .. 15 [ fire ], lamps 0 .. 10, alight");
    Msg("~ [polter] an electric one: do_zap | do_shield | do_throw | do_mine ( under your feet, as soon as it can ) | do_mines ( the pair of a retreat, now ) | do_camp ( where you stand, as if you hid ) | camp, sparks ( on your hands over its mine ), clod, tight, hold, spot ( a held zap strikes where you hid ), flank 0 or 1 | do_last ( its last discharge, now ) | stones N ( so many stay ) | guard 0 or 1 | do_juke | do_hop | juke 0 or 1 | hop 0 or 1. A fire one: do_surge | do_dash | curve 0 or 1 | do_ball | do_blow | do_boom or feed ( it is full at once ) | low ( burnt low )");
    Msg("~ [polter] %.1f points, big: %s, small: %s, %u poltergeists", s_points, act_names[s_slot[1].act], act_names[s_slot[0].act], u32(s_brains.size()));
    if (best)
        best->command(word, on);
}
