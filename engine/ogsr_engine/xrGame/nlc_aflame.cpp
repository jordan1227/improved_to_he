#include "stdafx.h"
#include "nlc_aflame.h"
#include "nlc_burning.h"
#include "nlc_flames.h"
#include "nlc_sounds.h"
#include "nlc_arcs.h"
#include "CustomMonster.h"
#include "CustomZone.h"
#include "Level.h"
#include "Actor.h"
#include "hit.h"
#include "ai_space.h"
#include "script_engine.h"
#include "script_game_object.h"
#include "game_object_space.h"
#include "../xr_3da/gamemtllib.h"
#include "../Include/xrRender/Kinematics.h"
#include "../xr_3da/IGame_Persistent.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/monsters/poltergeist/poltergeist.h"
#include "ai/monsters/poltergeist/poltergeist_strike.h"

using namespace nlc_flames;

namespace
{
constexpr LPCSTR sect = "nlc_flamer", kinds = "nlc_flamer_kinds";
constexpr float window = 2.f; // s, fuel from the ground counts so long. What hits it directly sticks longer: stick_time
constexpr float dies_down = 7.5f, glows = 34.f; // s after its death
constexpr float see = 60.f, few = 22.f; // m
constexpr u32 flames_most = 260;

struct SKind
{
    float light{}, stream{}, share{}, time{}; // units until it burns, units of the stream alone that kill it; what the burn takes, share of its health, within s
    bool panic{};
};

struct SFuel
{
    float at, until, units;
};
struct SSite
{
    u16 bone;
    float size, late;
    float stuck{-100.f}; // fuel burns here until then, not enough to set all of it alight
};
struct SBody
{
    u16 id{u16(-1)}, who{u16(-1)};
    SKind kind;
    xr_vector<SFuel> fuel;
    float lit{-100.f}, until{-100.f}; // it burns by itself
    float shown{-100.f}; // flames only, until then
    float dead{-100.f}; // it died on fire, or fire has caught its body
    float hurt{-100.f}; // the last time any fire took health from it
    float soot{}, soot_from{}, soot_to{}, heat{};
    float smokes{-100.f}; // smoke only, until then
    Fvector stick_at{};
    float stick_until{-100.f}; // a new place, draw() finds the bone
    float touch{}; // units it still gets at once from the ground
    float ground{-100.f}, owed{}, next_take{}, next_told{}, next_cry{}, next_run{};
    float next_look{}, pace{1.f}; // how fast it burns out: rain, water
    bool alive{true}, spared{}, asked{};
    float flames{}; // 0 .. 1 now
    xr_vector<SSite> sites;
    const IRenderVisual* of{};
    float size{};
    Fvector was{}, v{};
    float smoke_due{}, ember_due{};
};
xr_vector<SBody> s_bodies;

struct SPuff // smoke or an ember: they stay behind
{
    Fvector p, v;
    float born, life, size, rot;
    bool ember;
};
xr_vector<SPuff> s_puffs;
CRandom s_rnd{53};
ref_light s_light[2];
struct SVoice // the nearest of them are heard, one keeps its voice until it is out
{
    u16 id{u16(-1)};
    float vol{};
} s_voice[3];
nlc_snd::SSet s_snd;
bool s_own_hit{};
u32 s_flames{};

float cfg(LPCSTR key, float def) { return READ_IF_EXISTS(pSettings, r_float, sect, key, def); }

SKind kind_of(const CCustomMonster* M)
{
    LPCSTR species = READ_IF_EXISTS(pSettings, r_string, M->cNameSect(), "species", "");
    if (!pSettings->section_exist(kinds))
        return {};
    if (!smart_cast<const CBaseMonster*>(M)) // a stalker, whatever his section says ( Sakharov: dogfrend )
        species = "human";
    else if (LPCSTR own = READ_IF_EXISTS(pSettings, r_string, M->cNameSect(), "nlc_flamer_kind", ""); own && own[0])
        species = own;
    else if (!species || !species[0] || !pSettings->line_exist(kinds, species))
        species = "default";
    if (!pSettings->line_exist(kinds, species))
        return {};
    LPCSTR s = pSettings->r_string(kinds, species);
    float light = 0.f, stream = 0.f, share = 0.f, time = 0.f;
    int panic = 0;
    if (sscanf(s, "%f,%f,%f,%f,%d", &light, &stream, &share, &time, &panic) < 4)
    {
        Msg("! [flamer] %s, %s: four or five numbers are needed: %s", kinds, species, s);
        return {};
    }
    return {std::max(light, 0.f), std::max(stream, 0.f), std::clamp(share, 0.f, 1.f), std::max(time, 0.5f), panic != 0};
}

SBody* find(u16 id)
{
    const auto it = std::find_if(s_bodies.begin(), s_bodies.end(), [id](const SBody& B) { return B.id == id; });
    return it == s_bodies.end() ? nullptr : &*it;
}

SBody& body(CCustomMonster* M)
{
    if (SBody* B = find(M->ID()))
        return *B;
    s_bodies.emplace_back();
    SBody& B = s_bodies.back();
    B.id = M->ID();
    if (!M->nlc_phantom()) // a phantom does not burn
        B.kind = kind_of(M);
    B.alive = !!M->g_Alive();
    B.soot = M->nlc_burnt_share();
    B.was = M->Position();
    return B;
}

bool on_fire(const SBody& B, float now) { return now < B.until && now >= B.lit; }

// whom a story or a task needs does not burn to death
bool spared(CCustomMonster* M)
{
    luabind::functor<LPCSTR> ask;
    if (!ai().script_engine().functor("sivol_anom_effects.why_not_frozen", ask))
    {
        Msg("! [flamer] sivol_anom_effects.why_not_frozen is missing: nobody burns to death by himself");
        return true;
    }
    LPCSTR why = ask(M->lua_game_object());
    if (why && *why)
        Msg("~ [flamer] [%s] will not burn to death: %s", M->cName().c_str(), why);
    return why && *why;
}

void harm(CCustomMonster* M, float share, u16 who)
{
    if (share <= 0.f || M->invulnerable())
        return;
    if (CObject* W = who == u16(-1) ? nullptr : Level().Objects.net_Find(who))
        M->conditions().nlc_blame(W);
    M->conditions().ChangeHealth(-share * M->conditions().GetMaxHealth());
}

// it feels it and knows who it was: a hit that takes nothing
void tell(CCustomMonster* M, u16 who)
{
    CObject* W = who == u16(-1) ? nullptr : Level().Objects.net_Find(who);
    if (!W || W->getDestroy() || !M->g_Alive())
        return;
    SHit H;
    H.GenHeader(GE_HIT, M->ID());
    H.whoID = H.weaponID = who;
    H.who = W;
    H.dir.sub(M->Position(), W->Position());
    if (H.dir.square_magnitude() < 0.01f)
        H.dir.set(0.f, 0.f, 1.f);
    H.dir.normalize();
    H.power = 0.001f;
    H.impulse = 0.f;
    H.hit_type = ALife::eHitTypeBurn;
    IKinematics* K = smart_cast<IKinematics*>(M->Visual());
    const u16 bone = K ? K->LL_BoneID("bip01_spine") : BI_NONE;
    H.boneID = bone == BI_NONE ? 0 : bone;
    H.p_in_bone_space.set(0.f, 0.f, 0.f);
    s_own_hit = true;
    M->Hit(&H);
    s_own_hit = false;
}

// a stalker drops everything and runs, as long as it is said again ( sivol_rout.script )
void runs(CCustomMonster* M, const SBody& B)
{
    if (!B.kind.panic || !smart_cast<CAI_Stalker*>(M))
        return;
    luabind::functor<void> f;
    if (ai().script_engine().functor("sivol_rout.on_fire", f))
        f(M->lua_game_object());
}

void ignite(CCustomMonster* M, SBody& B, float now)
{
    const bool dead = !M->g_Alive();
    if (!dead && !B.asked)
    {
        B.asked = true;
        B.spared = spared(M);
    }
    B.fuel.clear();
    for (SSite& S : B.sites) // all of it burns now
        S.stuck = -100.f;
    B.stick_until = -100.f;
    M->nlc_cold_leave_now();
    B.soot_from = B.soot;
    if (dead)
    {
        B.dead = now;
        B.soot_to = 0.88f;
        Msg("~ [flamer] the body of [%s] catches fire", M->cName().c_str());
        return;
    }
    B.lit = now;
    B.until = now + B.kind.time;
    B.soot_to = std::max(B.soot, B.kind.share >= 1.f ? 0.88f : 0.30f + 0.55f * B.kind.share);
    B.next_take = B.next_run = now;
    B.owed = 0.f;
    Msg("~ [flamer] [%s] is alight: it loses %.0f %% of its health within %.0f s%s", M->cName().c_str(), B.kind.share * 100.f, B.kind.time, B.spared ? ", but does not die of it" : "");
}

void find_sites(SBody& B, IKinematics* K)
{
    static constexpr std::pair<LPCSTR, float> parts[] = {{"pelvis", 0.95f}, {"spine", 1.03f}, {"neck", 0.90f}, {"head", 0.72f}, {"thigh", 0.70f}, {"calf", 0.54f}, {"upperarm", 0.68f}, {"forearm", 0.53f}};
    B.sites.clear();
    B.size = std::clamp(0.52f * B.size, 0.10f, 0.95f);
    const u16 n = K->LL_BoneCount();
    for (u16 i = 0; i < n && B.sites.size() < 16; ++i)
    {
        const LPCSTR name = K->LL_BoneName(i);
        if (!name || !K->LL_GetBoneVisible(i))
            continue;
        for (const auto& [part, k] : parts)
            if (strstr(name, part))
            {
                B.sites.push_back({i, k * B.size, 0.10f * float(B.sites.size() % 7)});
                break;
            }
    }
    if (B.sites.size() < 4) // another skeleton
    {
        B.sites.clear();
        for (u16 i = 0; i < std::min<u16>(n, 8); ++i)
            B.sites.push_back({u16(u32(i) * n / std::min<u16>(n, 8)), 0.8f * B.size, 0.1f * float(i)});
    }
}

// Flames on a moving body: each keeps its animation, its place and its side until it is gone, the draught bends them back
void cling(const Fvector& p, float size, float k, u32 seed, const Fvector& v, float life, float now)
{
    if (k < 0.04f)
        return;
    for (u32 j = 0; j < 2 && s_flames < flames_most; ++j)
    {
        const float u = now / life + chance(seed, 9) + float(j) * 0.5f, whole = std::floor(u), a = (u - whole) * life;
        const u32 s = seed * 31u + u32(whole) * 2u + j;
        Fvector up{(chance(s, 5) - 0.5f) * 0.35f - v.x * 0.17f, 1.f - v.y * 0.17f, (chance(s, 6) - 0.5f) * 0.35f - v.z * 0.17f};
        up.normalize_safe();
        const float w = size * (0.60f + 0.55f * a / life) * (0.75f + 0.5f * chance(s, 0)), h = w * 1.45f;
        Fvector q = p;
        q.x += (chance(s, 1) - 0.5f) * 0.55f * size;
        q.y += (chance(s, 2) - 0.5f) * 0.33f * size;
        q.z += (chance(s, 3) - 0.5f) * 0.55f * size;
        q.mad(up, 0.75f * size * a / life + 0.40f * w);
        const float x = up.dotproduct(Device.vCameraRight), y = up.dotproduct(Device.vCameraTop);
        flame(q, w, h, atan2f(x, std::max(y, 0.05f)), k * step(0.f, 0.08f, a) * step(life, 0.6f * life, a), chance(s, 7) < 0.33f ? SNlcFxSprite::long_ : SNlcFxSprite::tall,
              u32(chance(s, 4) * 4.f) * 16u + std::min(u32(a * 30.f), 15u), chance(s, 8) < 0.5f);
        ++s_flames;
    }
}

void puff(const Fvector& at, const Fvector& v, float size, bool ember, float now)
{
    if (s_puffs.size() >= 160)
        return;
    SPuff P{};
    P.p = at;
    P.p.x += s_rnd.randFs(0.6f * size);
    P.p.y += s_rnd.randFs(0.4f * size);
    P.p.z += s_rnd.randFs(0.6f * size);
    P.v.set(s_rnd.randFs(0.25f), ember ? s_rnd.randF(0.7f, 1.7f) : s_rnd.randF(0.45f, 0.75f), s_rnd.randFs(0.25f)).mad(v, 0.35f);
    P.born = now;
    P.life = ember ? s_rnd.randF(0.6f, 1.2f) : s_rnd.randF(1.5f, 2.6f);
    P.size = ember ? 0.028f : size * s_rnd.randF(0.6f, 0.9f);
    P.rot = s_rnd.randF(PI_MUL_2);
    P.ember = ember;
    s_puffs.push_back(P);
}

void draw(CCustomMonster* M, SBody& B, float now, float dt)
{
    IKinematics* K = smart_cast<IKinematics*>(M->Visual());
    const float eye = M->Position().distance_to(Device.vCameraPosition);
    if (!K || M->H_Parent() || eye > see)
        return;
    if (B.of != M->Visual())
    {
        B.of = M->Visual();
        B.size = M->Visual()->getVisData().sphere.R;
        find_sites(B, K);
    }
    if (dt > 0.001f)
    {
        Fvector v = Fvector().sub(M->Position(), B.was).div(dt);
        if (const float l = v.magnitude(); l > 9.f)
            v.mul(l > 40.f ? 0.f : 9.f / l);
        B.v.lerp(Fvector(B.v), v, std::min(8.f * dt, 1.f));
        B.was = M->Position();
    }
    if (B.sites.empty())
        return;
    const auto at = [&](const SSite& S) {
        Fvector p;
        M->XFORM().transform_tiny(p, K->LL_GetTransform(S.bone).c);
        return p;
    };
    if (now < B.stick_until) // fuel has hit it: the nearest bone keeps it
    {
        SSite* near_ = nullptr;
        float best = flt_max;
        for (SSite& S : B.sites)
            if (const float d = at(S).distance_to_sqr(B.stick_at); d < best)
            {
                best = d;
                near_ = &S;
            }
        if (near_)
            near_->stuck = B.stick_until;
    }
    B.stick_until = -100.f;
    for (size_t i = 0; i < B.sites.size() && B.flames < 0.3f; ++i)
        if (const SSite& S = B.sites[i]; now < S.stuck && eye < few * 1.5f)
            cling(at(S), 0.45f * S.size, 0.8f * step(S.stuck, S.stuck - 1.2f, now), u32(B.id) * 64u + 48u + u32(i), B.v, 0.45f, now);
    const float since = now - std::max(std::max(B.lit, B.dead), 0.f), cold = now - B.dead;
    for (size_t i = 0; i < B.sites.size() && B.flames > 0.03f; ++i)
    {
        if (eye > few && (i & 1))
            continue;
        const SSite& S = B.sites[i];
        float k = B.flames * (since < 1.2f ? std::max(step(S.late, S.late + 0.5f, since), B.soot_from > 0.3f ? 0.6f : 0.f) : 1.f);
        if (!B.alive && B.dead > 0.f) // they go out one after another
            k *= step(dies_down - 0.45f * float(i % 6), 3.2f - 0.45f * float(i % 6), cold);
        const Fvector p = at(S);
        const u32 seed = u32(B.id) * 64u + u32(i);
        cling(p, S.size * (0.55f + 0.45f * k), 0.95f * k, seed, B.v, 0.50f, now);
        if (S.size > 0.8f * B.size && eye < few)
            cling(up_(p, 0.10f * B.size), 0.8f * S.size, 0.8f * k, seed + 32u, B.v, 0.62f, now);
    }
    if (dt <= 0.f || eye > few * 1.5f)
        return;
    const SSite& S = B.sites[s_rnd.randI(int(B.sites.size()))];
    const float smokes = 3.5f * std::max(B.flames, now < B.smokes ? 0.8f : 0.f) + (B.alive ? 0.f : 2.f * step(0.5f, 3.f, cold) * step(glows * 0.5f, 6.f, cold));
    for (B.smoke_due = std::min(B.smoke_due + dt * smokes, 2.f); B.smoke_due >= 1.f; B.smoke_due -= 1.f)
        puff(at(S), B.v, B.size, false, now);
    for (B.ember_due = std::min(B.ember_due + dt * (16.f * B.flames + 1.2f * B.heat), 3.f); B.ember_due >= 1.f; B.ember_due -= 1.f)
        puff(at(S), B.v, B.size, true, now);
}

void puffs_frame(float now, float dt)
{
    s_puffs.erase(std::remove_if(s_puffs.begin(), s_puffs.end(), [now](const SPuff& P) { return now < P.born || now - P.born >= P.life; }), s_puffs.end());
    for (SPuff& P : s_puffs)
    {
        const float a = (now - P.born) / P.life;
        P.p.mad(P.v, dt);
        if (P.ember)
        {
            P.v.mul(1.f - std::min(0.6f * dt, 1.f));
            ember(P.p, P.size, 1.f - a);
        }
        else
            smoke(P.p, P.size * (1.f + 1.6f * a), 0.17f * step(0.f, 0.25f, a) * step(1.f, 0.4f, a), P.rot + 0.5f * a);
    }
}

// rain, unless there is a roof over it, and water put it out sooner
float pace_of(CCustomMonster* M)
{
    Fvector c;
    M->Center(c);
    collide::rq_result R;
    float pace = 1.f;
    if (const float rain = g_pGamePersistent ? g_pGamePersistent->Environment().nlc_rain_density_base : 0.f; rain > 0.02f && !Level().ObjectSpace.RayPick(c, Fvector{0.f, 1.f, 0.f}, 40.f, collide::rqtStatic, R, nullptr))
        pace += (std::max(cfg("rain", 1.7f), 1.f) - 1.f) * std::min(rain * 1.6f, 1.f);
    if (Level().ObjectSpace.RayPick(up_(M->Position(), 1.f), Fvector{0.f, -1.f, 0.f}, 0.8f, collide::rqtStatic, R, nullptr) && !R.O && R.element >= 0)
    {
        const u16 id = u16(Level().ObjectSpace.GetStaticTris()[R.element].material);
        if (const SGameMtl* T = id < GMLib.CountMaterial() ? GMLib.GetMaterialByIdx(id) : nullptr; T && T->Flags.test(SGameMtl::flLiquid)) // deeper than 0.2 m
            pace *= std::max(cfg("water", 4.f), 1.f);
    }
    return pace;
}

// false: nothing is left to do
bool body_frame(SBody& B, float now, float dt)
{
    CCustomMonster* M = smart_cast<CCustomMonster*>(Level().Objects.net_Find(B.id));
    if (!M || M->getDestroy() || !M->Visual())
        return false;
    const bool alive = !!M->g_Alive(), looks = !!smart_cast<CPoltergeist*>(M);
    bool burning = on_fire(B, now);
    if (B.alive && !alive && !looks) // it died of it, or on fire
    {
        if (burning || now - B.hurt < 3.f)
        {
            B.dead = now;
            B.soot_from = B.soot;
            B.soot_to = 0.88f;
            Msg("~ [flamer] [%s] has burnt to death after %.1f s", M->cName().c_str(), B.lit > 0.f ? now - B.lit : 0.f);
        }
        B.until = now;
        burning = false;
    }
    B.alive = alive;

    const auto take = [&] {
        const float has = (M->GetfHealth() + M->conditions().nlc_pending_health()) / std::max(M->conditions().GetMaxHealth(), 0.01f);
        harm(M, B.spared ? std::min(B.owed, std::max(has - 0.15f, 0.f)) : B.owed, B.who);
        B.owed = 0.f;
        B.hurt = now;
    };
    if (alive && !burning && B.owed > 0.f) // the last of it
        take();
    if (alive && burning && dt > 0.f)
    {
        if (now >= B.next_look)
        {
            B.next_look = now + 0.5f;
            B.pace = pace_of(M);
        }
        B.until -= (B.pace - 1.f) * dt;
        // a little more than it has: it heals meanwhile
        B.owed += 1.04f * B.kind.share * dt / B.kind.time;
        if (now >= B.next_take)
        {
            B.next_take = now + 0.2f;
            take();
        }
        if (now >= B.next_cry)
        {
            B.next_cry = now + 1.6f;
            tell(M, B.who);
        }
        if (now >= B.next_run) // a clock of its own: fuel that keeps hitting him moves the other one
        {
            B.next_run = now + 1.6f;
            runs(M, B);
        }
    }

    // how it looks
    float want = 0.f;
    if (alive)
        want = burning ? 1.f - 0.12f * step(0.5f, 1.f, (now - B.lit) / B.kind.time) : 0.f;
    else if (B.dead > 0.f)
        want = step(dies_down, 1.f, now - B.dead);
    if (now < B.shown)
        want = std::max(want, step(0.f, 0.8f, B.shown - now));
    B.flames += std::clamp(want - B.flames, -1.2f * dt, 2.5f * dt);
    if (!looks)
    {
        const float a = now - B.dead;
        if (alive && burning)
        {
            const float k = std::clamp((now - B.lit) / B.kind.time, 0.f, 1.f);
            B.soot = std::max(B.soot, B.soot_from + (B.soot_to - B.soot_from) * (0.55f * step(0.f, 1.05f, k) + 0.45f * k));
            B.heat = std::max(B.heat, 0.35f * step(0.2f, 0.8f, k));
        }
        else if (!alive && B.dead > 0.f)
        {
            B.soot = std::max(B.soot, B.soot_from + (B.soot_to - B.soot_from) * step(0.f, 4.f, a));
            B.heat = std::max(B.heat * (1.f - std::min(0.13f * dt, 1.f)), a < 4.5f ? 0.35f + 0.65f * step(0.5f, 3.f, a) : 0.f);
        }
        else
            B.heat = std::max(B.heat - 0.12f * dt, 0.f);
        if (B.dead > 0.f && a > glows)
            B.heat = std::max(B.heat - 0.3f * dt, 0.f);
        M->nlc_burnt_look(B.soot, B.heat);
    }
    draw(M, B, now, dt);
    return burning || B.flames > 0.01f || B.heat > 0.005f || now < B.shown || now < B.smokes || std::any_of(B.fuel.begin(), B.fuel.end(), [now](const SFuel& F) { return now < F.until; }) || now - B.hurt < 4.f || now - B.ground < window;
}
} // namespace

namespace
{
void feed(CCustomMonster* M, float units, float strength, u16 who, float lasts, const Fvector* at)
{
    if (!M || M->getDestroy() || units <= 0.f || nlc_visible_body(M) || smart_cast<CPoltergeist*>(M))
        return;
    const float now = Device.fTimeGlobal;
    if (SBody& T = body(M); now >= T.next_told && M->g_Alive())
    {
        T.next_told = now + 0.3f;
        T.next_cry = now + 1.6f;
        tell(M, who);
    }
    SBody& B = body(M); // anew: a hit may bring scripts that add another one
    if (who != u16(-1))
        B.who = who;
    if (M->g_Alive() && strength > 0.f && B.kind.stream > 0.f)
    {
        harm(M, units * strength / B.kind.stream, who);
        B.hurt = now;
    }
    if (B.kind.light <= 0.f || M->nlc_cold_through() || M->nlc_cold_stiff()) // ice has to melt first
        return;
    const bool alive = !!M->g_Alive();
    if (alive && on_fire(B, now)) // the fire is fed: never more than one whole burn. By single units it goes on for as long as they are worth
    {
        const float more = units / B.kind.light * B.kind.time;
        const float left = std::min(B.until - now + more, B.kind.time);
        B.until = now + left;
        return;
    }
    if (at)
    {
        B.stick_at = *at;
        B.stick_until = now + lasts;
    }
    B.fuel.push_back({now, now + lasts, units});
    B.fuel.erase(std::remove_if(B.fuel.begin(), B.fuel.end(), [now](const SFuel& F) { return now > F.until || F.at > now; }), B.fuel.end());
    float sum = 0.f;
    for (const SFuel& F : B.fuel)
        sum += F.units;
    if (sum < B.kind.light - 0.01f)
        return;
    if (alive || B.dead < 0.f || now - B.dead > 2.f)
        ignite(M, B, now);
}

} // namespace

void nlc_aflame::fuel(CCustomMonster* M, float units, float strength, u16 who, const Fvector& at) { feed(M, units, strength, who, std::max(cfg("stick_time", 4.f), 0.1f), &at); }

void nlc_aflame::ground(CCustomMonster* M, float dt, float wide)
{
    if (!M || M->getDestroy() || !M->g_Alive() || nlc_visible_body(M) || smart_cast<CPoltergeist*>(M))
        return;
    if (M->nlc_cold_through() || M->nlc_cold_stiff()) // ice has to melt first, the fuel stays there
        return;
    const float now = Device.fTimeGlobal;
    SBody* B = find(M->ID());
    const float touch = std::max(cfg("ground_touch", 2.f), 0.f), first = B && now - B->ground <= 1.f ? B->touch : touch, rate = std::max(cfg("ground_rate", 2.f), 0.f) * dt;
    u16 who = u16(-1);
    const float got = nlc_burning::take(M->Position(), wide, M->ID(), first + rate, who);
    if (got <= 0.f)
        return;
    if (!B)
        B = &body(M);
    B->ground = now;
    B->touch = std::max(first - got, 0.f);
    feed(M, got, 0.f, who, window, nullptr);
}

void nlc_aflame::burnt(CCustomMonster* M, const SHit& H, float lost)
{
    if (s_own_hit || H.hit_type != ALife::eHitTypeBurn || lost <= 0.f || !M || M->getDestroy() || nlc_visible_body(M) || smart_cast<CPoltergeist*>(M))
        return;
    CObject* O = Level().Objects.net_Find(H.weaponID);
    if (const CCustomZone* Z = smart_cast<CCustomZone*>(O ? O : H.who); Z && Z->nlc_is_ice())
        return;
    SBody& B = body(M);
    if (B.kind.light <= 0.f)
        return;
    B.alive = true; // before this hit: the next frame sees whether it has died of it
    B.hurt = Device.fTimeGlobal;
    B.soot = std::max(B.soot, std::min(B.soot + 0.6f * lost, 0.6f));
}

void nlc_aflame::show(CCustomMonster* M, float s)
{
    if (M && !M->getDestroy())
        body(M).shown = Device.fTimeGlobal + s;
}

void nlc_aflame::smoke(CCustomMonster* M, float s)
{
    if (M && !M->getDestroy())
        body(M).smokes = Device.fTimeGlobal + s;
}

bool nlc_aflame::burns(u16 id)
{
    const SBody* B = find(id);
    return B && B->alive && on_fire(*B, Device.fTimeGlobal);
}

bool nlc_aflame::panics(u16 id)
{
    const SBody* B = s_bodies.empty() ? nullptr : find(id);
    return B && B->kind.panic && B->alive && on_fire(*B, Device.fTimeGlobal);
}

bool nlc_aflame::own_hit() { return s_own_hit; }

void nlc_aflame::forget(u16 id)
{
    s_bodies.erase(std::remove_if(s_bodies.begin(), s_bodies.end(), [id](const SBody& B) { return B.id == id; }), s_bodies.end());
}

void voices(float dt)
{
    if (!s_snd.n && !s_bodies.empty())
        s_snd.load(sect, "burn_sound", "", sg_Undefined);
    for (u32 i = 0; i < s_snd.n; ++i)
    {
        SVoice& V = s_voice[i];
        const SBody* B = V.id == u16(-1) ? nullptr : find(V.id);
        if (!B && V.vol <= 0.f)
        {
            float d = 35.f;
            for (const SBody& T : s_bodies)
                if (const float far_ = T.was.distance_to(Device.vCameraPosition);
                    T.flames > 0.2f && far_ < d && std::none_of(std::begin(s_voice), std::end(s_voice), [&T](const SVoice& O) { return O.id == T.id; }))
                {
                    d = far_;
                    B = &T;
                }
            V.id = B ? B->id : u16(-1);
        }
        const float want = B ? 0.9f * std::min(B->flames * 1.2f, 1.f) : 0.f;
        V.vol += std::clamp(want - V.vol, -2.5f * dt, 4.f * dt);
        if (want <= 0.f && V.vol < 0.01f)
        {
            V = SVoice{};
            s_snd.s[i].stop();
            continue;
        }
        nlc_snd::loops(s_snd.s[i], nullptr, B ? up_(B->was, 0.5f) : s_snd.s[i]._feedback() ? s_snd.s[i].get_params()->position : Fvector{}, V.vol, 1.f, Fvector2{3.f, 40.f});
    }
}

void nlc_aflame::frame(float now, float dt)
{
    s_flames = 0;
    // by id: a hit may bring scripts that add another one
    static xr_vector<u16> ids;
    ids.clear();
    for (const SBody& B : s_bodies)
        ids.push_back(B.id);
    for (const u16 id : ids)
    {
        SBody* B = find(id);
        if (!B)
            continue;
        SBody now_ = std::move(*B); // tell() may make s_bodies grow
        const bool goes_on = body_frame(now_, now, dt);
        B = find(id);
        if (!B)
            continue;
        if (goes_on)
            *B = std::move(now_);
        else
            forget(id);
    }
    puffs_frame(now, dt);
    voices(dt);

    // the two nearest light up
    const SBody* best[2]{};
    float far_[2]{see, see};
    for (const SBody& B : s_bodies)
        if (const float d = B.was.distance_to(Device.vCameraPosition); B.flames > 0.05f && d < far_[1])
        {
            const u32 i = d < far_[0] ? 0 : 1;
            if (!i)
            {
                best[1] = best[0];
                far_[1] = far_[0];
            }
            best[i] = &B;
            far_[i] = d;
        }
    for (u32 i = 0; i < 2; ++i)
    {
        if (!best[i] || i >= std::max(nlc_polter::g_quality, 1u))
        {
            nlc_polter::light_off(s_light[i]);
            continue;
        }
        const float k = (1.4f + 3.f * best[i]->size) * best[i]->flames * flicker(now + float(i), 3.5f);
        nlc_polter::set_light(s_light[i], up_(best[i]->was, 0.5f + best[i]->size), 4.5f + 5.f * best[i]->size, Fvector{k, 0.44f * k, 0.12f * k}, far_[i], false);
    }
}

void nlc_aflame::clear()
{
    s_bodies.clear();
    s_puffs.clear();
    s_snd.free();
    for (SVoice& V : s_voice)
        V = SVoice{};
    for (ref_light& L : s_light)
        L = nullptr;
    s_own_hit = false;
}

void nlc_aflame::command(LPCSTR what)
{
    CActor* A = Actor();
    CCustomMonster* best = nullptr;
    float d = 60.f;
    if (A)
        for (u32 i = 0; i < Level().Objects.o_count(); ++i)
            if (CCustomMonster* M = smart_cast<CCustomMonster*>(Level().Objects.o_get_by_iterator(i)); M && !nlc_visible_body(M) && !smart_cast<CPoltergeist*>(M) && M->Visual() && !M->getDestroy())
                if (const float t = M->Position().distance_to(A->Position()); t < d)
                {
                    d = t;
                    best = M;
                }
    if (!best)
    {
        Msg("~ [flamer] nobody within 60 m");
        return;
    }
    SBody& B = body(best);
    if (!xr_strcmp(what, "light"))
    {
        B.who = A->ID();
        ignite(best, B, Device.fTimeGlobal);
    }
    else if (!xr_strcmp(what, "char"))
    {
        B.soot = 0.88f;
        B.heat = 1.f;
        B.hurt = Device.fTimeGlobal;
    }
    Msg("~ [flamer] [%s], %.1f m: health %.2f, alight after %.0f units, %.0f units of the stream alone kill it, the burn takes %.0f %% within %.0f s, soot %.2f", best->cName().c_str(), d,
        best->GetfHealth(), B.kind.light, B.kind.stream, B.kind.share * 100.f, B.kind.time, B.soot);
}
