#include "stdafx.h"
#include "NlcGreedy.h"
#include "NlcTendrils.h"
#include "CustomZone.h"
#include "Actor.h"
#include "ActorCondition.h"
#include "Inventory.h"
#include "Level.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "PhysicsShell.h"
#include "PhysicsShellHolder.h"
#include "PHCapture.h"
#include "ai_space.h"
#include "script_engine.h"
#include "script_game_object.h"
#include "HUDManager.h"
#include "UIGameSP.h"
#include "ui/UICarBodyWnd.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "sound_player.h"
#include "Bolt.h"
#include "../Include/xrRender/Kinematics.h"

CObject* nlc_visible_body_object(); // HUDManager.cpp

bool g_nlc_greedy_calm = false;

static xr_vector<CNlcGreedy*> s_greedies;

constexpr float HEAVE = 1.05f; // s from one heave to the next
constexpr float FOOD_HEAVE = 0.75f;
constexpr float ARM_AFTER_ARM = 0.5f; // s

// ------------------------------------------------------------------------------------------------ sounds: [greedy_sounds] of misc\nlc_greedy.ltx

static constexpr LPCSTR SOUNDS[eGreedySounds] = {"rest", "hold", "suck", "notice", "grab", "heave", "cut", "gulp", "spit", "full", "snatch"};

struct SGreedySounds
{
    xr_string files[eGreedySounds];
    float loud[eGreedySounds];
    u32 made{}; // changes when it is read again, 0 = not yet
};
static SGreedySounds s_sounds;

void nlc_greedy_sounds_reload(CInifile& ini)
{
    for (int i = 0; i < eGreedySounds; ++i)
    {
        string64 key;
        xr_strconcat(key, SOUNDS[i], "_volume");
        const LPCSTR files = READ_IF_EXISTS((&ini), r_string, "greedy_sounds", SOUNDS[i], nullptr);
        s_sounds.files[i] = files ? files : "";
        s_sounds.loud[i] = std::clamp(READ_IF_EXISTS((&ini), r_float, "greedy_sounds", key, 1.f), 0.f, 4.f);
    }
    ++s_sounds.made;
}

void CNlcGreedy::sounds_load()
{
    if (!s_sounds.made)
        nlc_greedy_sounds_reload(*pSettings);
    if (m_snd_made == s_sounds.made)
        return;
    m_snd_made = s_sounds.made;
    for (int i = 0; i < eGreedySounds; ++i)
    {
        for (ref_sound& S : m_snd[i])
            S.destroy();
        m_snd[i].clear();
        LPCSTR files = s_sounds.files[i].c_str();
        for (int k = 0, n = *files ? _GetItemCount(files) : 0; k < n; ++k)
        {
            string_path one;
            _GetItem(files, k, one);
            if (!*one)
                continue;
            m_snd[i].emplace_back().create(one, st_Effect, sg_SourceType);
            m_zone.nlc_sound_shape(m_snd[i].back());
        }
        m_snd_last[i] = -1;
    }
    std::fill(m_loop, m_loop + 3, 0.f);
}

void CNlcGreedy::say(ENlcGreedySound s, const Fvector& at, float loud)
{
    sounds_load();
    const int n = int(m_snd[s].size());
    float vol = loud * s_sounds.loud[s];
    if (!n || vol <= 0.f)
        return;
    int i = ::Random.randI(n);
    if (n > 1 && i == m_snd_last[s])
        i = (i + 1) % n;
    m_snd_last[s] = i;
    Fvector pos = at;
    float pitch = ::Random.randF(0.96f, 1.04f);
    m_snd[s][i].play_no_feedback(nullptr, 0, 0.f, &pos, &vol, &pitch); // the same one may still be heard
}

bool CNlcGreedy::say(LPCSTR what)
{
    for (int i = eGreedyNotice; i < eGreedySounds; ++i)
        if (!xr_strcmp(what, SOUNDS[i]))
        {
            say(ENlcGreedySound(i), Fvector(m_t.middle()).add(Fvector{0.f, 0.15f, 0.f}));
            return true;
        }
    return false;
}

void CNlcGreedy::notice_sound(bool him)
{
    if (m_noticed[him] > 0.f)
        return;
    m_noticed[him] = 4.f;
    say(eGreedyNotice, m_t.middle(), him ? 1.f : 0.7f);
}

void CNlcGreedy::loop(ENlcGreedySound s, const Fvector& at, float want, float dt, float in, float out)
{
    if (m_snd[s].empty())
        return;
    ref_sound& S = m_snd[s].front();
    float& now = m_loop[s];
    now = want > now ? std::min(now + dt / in, want) : std::max(now - dt / out, want);
    if (now <= 0.001f)
    {
        now = 0.f;
        if (S._feedback())
            S.stop();
        return;
    }
    if (!S._feedback())
        S.play_at_pos(nullptr, at, sm_Looped);
    if (S._feedback())
    {
        S.set_position(at);
        S.set_volume(now * s_sounds.loud[s]);
    }
}

// The roar only while it has someone, louder towards the middle; else a breath one hears only beside it. Asleep: nothing
void CNlcGreedy::sounds(float dt, bool awake)
{
    sounds_load();
    for (float& t : m_noticed)
        t = std::max(t - dt, 0.f);
    if (m_held) // cut loose or let go for a meal: it knows him already
        m_noticed[1] = 3.f;
    const Fvector at = Fvector(m_t.middle()).add(Fvector{0.f, 0.15f, 0.f});
    const bool mob = std::any_of(m_mobs.begin(), m_mobs.end(), [](const SMob& B) { return B.on; });
    const float hold = !awake ? 0.f : m_held ? 0.45f + 0.55f * m_near_k : mob ? 0.5f : 0.f;
    loop(eGreedyHold, at, hold, dt, 2.f, 0.7f);
    loop(eGreedyRest, at, awake && hold <= 0.f && Device.vCameraPosition.distance_to(at) < 12.f ? 1.f : 0.f, dt, 2.5f, 0.6f);
    float suck = 0.f;
    if (m_body.id != u16(-1) && m_body.eats >= 0.f)
        if (CCustomMonster* O = smart_cast<CCustomMonster*>(Level().Objects.net_Find(m_body.id)))
        {
            O->Center(m_suck_at);
            suck = awake && O->nlc_eat_at() < 0.85f ? 1.f : 0.f;
        }
    loop(eGreedySuck, m_suck_at, suck, dt, 0.8f, 1.2f);
}

static float pulse(float at, float mid, float wide)
{
    const float d = (at - mid) / wide;
    return expf(-d * d);
}

CNlcGreedy::CNlcGreedy(CCustomZone& zone, CNlcTendrils& tendrils) : m_zone(zone), m_t(tendrils) { s_greedies.push_back(this); }

// it went through everything: solid again, over the hole
static void nlc_put_back(CObject* O, CPhysicsShell* S, const Fvector& M)
{
    S->SetStatic();
    S->SetDynamic();
    S->set_LinearVel(Fvector{0.f, 0.f, 0.f});
    Fmatrix up;
    up.translate(M.x - O->Position().x, M.y + 0.3f - O->Position().y, M.z - O->Position().z);
    S->TransformPosition(up);
}

CNlcGreedy::~CNlcGreedy()
{
    if (m_made == m_t.made())
        let_go("it is gone");
    for (const SMob& B : m_mobs)
        if (CBaseMonster* M = smart_cast<CBaseMonster*>(Level().Objects.net_Find(B.id)))
            M->nlc_grip_end();
    for (SFood& F : m_food)
    {
        drop_food(F, true);
        CPhysicsShellHolder* O = F.sink >= 0.f || F.slide >= 0.f ? smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(F.id)) : nullptr;
        if (CPhysicsShell* S = O && !O->getDestroy() && !O->H_Parent() ? O->PPhysicsShell() : nullptr; S && S->isActive()) // half swallowed: it would fall for ever
        {
            nlc_put_back(O, S, m_t.middle());
        }
    }
    body_end("it is gone");
    for (auto& all : m_snd)
        for (ref_sound& S : all)
            S.destroy();
    s_greedies.erase(std::remove(s_greedies.begin(), s_greedies.end(), this), s_greedies.end());
}

bool nlc_greedy_strike(const Fvector& pos, const Fvector& dir, const xr_vector<Fvector>& way, float range, float power)
{
    for (CNlcGreedy* G : s_greedies)
        if (G->strike(pos, dir, way, range, power))
            return true;
    return false;
}

// where an arm winds round his leg: from the ankle towards the knee
static void nlc_leg(CActor* A, int leg, Fvector& lo, Fvector& hi)
{
    for (CObject* O : {nlc_visible_body_object(), static_cast<CObject*>(A)}) // the legs he sees, if he sees any
    {
        IKinematics* K = O ? smart_cast<IKinematics*>(O->Visual()) : nullptr;
        if (!K)
            continue;
        const u16 foot = K->LL_BoneID(leg ? "bip01_r_foot" : "bip01_l_foot"), calf = K->LL_BoneID(leg ? "bip01_r_calf" : "bip01_l_calf");
        if (foot == BI_NONE || calf == BI_NONE)
            continue;
        O->XFORM().transform_tiny(lo, K->LL_GetTransform(foot).c);
        O->XFORM().transform_tiny(hi, K->LL_GetTransform(calf).c);
        const float l = lo.distance_to(hi);
        if (!_valid(lo) || !_valid(hi) || l < 0.15f || l > 0.8f || lo.distance_to(A->Position()) > 1.2f)
            continue;
        const Fvector knee = hi, ankle = lo;
        lo.lerp(ankle, knee, 0.1f);
        hi.lerp(ankle, knee, 0.72f);
        return;
    }
    lo.mad(A->Position(), A->XFORM().i, leg ? 0.12f : -0.12f);
    lo.y += 0.12f;
    hi.set(lo.x, lo.y + 0.28f, lo.z);
}

void CNlcGreedy::let_go(LPCSTR why)
{
    const bool made = m_made == m_t.made(); // else the arms are gone already
    for (const SHold& H : m_arms)
        if (made)
            m_t.free(H.chain);
    m_arms.clear();
    if (m_held)
    {
        CActor* A = Actor();
        if (A && A->g_Alive())
            A->nlc_numb(u32(m_t.cfg().numb * 1000.f));
        nlc_zone_msg("~ [greedy] %s lets the player go ( %s ): held %.1f s, %d heaves hurt, %d strands cut", m_zone.cName().c_str(), why, m_dragged, m_squeezed, m_cuts);
    }
    m_held = false;
    m_seen = m_middle = m_dragged = m_next = m_stuck = 0.f;
    m_squeezed = m_cuts = 0;
}

void CNlcGreedy::player(float dt, bool awake)
{
    const SNlcTendrilCfg& C = m_t.cfg();
    CActor* A = Actor();
    CPHMovementControl* mc = A && A->character_physics_support() ? A->character_physics_support()->movement() : nullptr;
    if (!awake || !C.arms || g_nlc_greedy_calm || !A || !A->g_Alive() || A->Holder() || !mc || !mc->CharacterExist() || Device.dwPrecacheFrame)
    {
        let_go(awake ? "out of its hands" : "it is fed or asleep");
        return;
    }
    const Fvector& M = m_t.middle();
    Fvector to{M.x - A->Position().x, 0.f, M.z - A->Position().z};
    const float d = to.magnitude(), high = A->Position().y - M.y;
    if (d > C.reach * (m_held ? 1.2f : 1.f) || _abs(high) > 2.2f)
    {
        if (m_held || m_seen > 0.f)
            let_go("he is out of its reach");
        return;
    }
    if (d > 0.01f)
        to.div(d);

    m_look -= dt;
    if (m_look <= 0.f)
    {
        m_look = 0.25f;
        m_clear = m_t.clear(Fvector(A->Position()).add(Fvector{0.f, 0.35f, 0.f})) || m_t.clear(Fvector(A->Position()).add(Fvector{0.f, 1.f, 0.f}));
    }
    if (!m_clear && !m_held)
    {
        if (m_seen > 0.f)
            let_go("something is in between");
        return;
    }

    // it notices him: the others draw in, one turns solid
    if (m_seen <= 0.f)
    {
        nlc_zone_msg("~ [greedy] %s notices the player at %.1f m, he carries %.1f kg", m_zone.cName().c_str(), d, A->inventory().TotalWeight());
        if (const int i = m_t.pick(A->Position()); i >= 0)
            m_t.alert(i);
        m_t.flinch();
        notice_sound(true);
    }
    m_seen += dt;
    m_t.ring(0.42f);

    // how many arms it has for him: cut ones are missing for a while, food takes some or all of them
    int most = C.arms - (m_missing > 0.f ? int(ceilf(m_missing / std::max(C.regrow, 0.01f))) : 0);
    for (const SFood& F : m_food)
        if (F.chains[0] >= 0)
            most = F.whole ? 0 : std::max(most - 1, 0);
    most -= int(m_mobs.size()) + (m_body.by.chains[0] >= 0 ? 1 : 0);
    while (int(m_arms.size()) > std::max(most, 0))
    {
        m_t.free(m_arms.back().chain);
        m_arms.pop_back();
    }
    m_next -= dt;
    if (m_seen > C.notice && int(m_arms.size()) < most && m_next <= 0.f && m_rest <= 0.f)
        if (const int i = m_t.pick(A->Position()); i >= 0)
        {
            m_next = ARM_AFTER_ARM;
            const int left = int(std::count_if(m_arms.begin(), m_arms.end(), [](const SHold& H) { return !H.leg; }));
            m_arms.push_back({i, left * 2 > int(m_arms.size()) ? 1 : 0, false});
        }

    int holding = 0;
    for (u32 n = 0; n < m_arms.size(); ++n)
    {
        SHold& H = m_arms[n];
        Fvector lo, hi;
        nlc_leg(A, H.leg, lo, hi);
        const float up = 0.09f * float(n / 2); // two on one leg lie above each other
        lo.y += up;
        hi.y += up;
        m_t.arm(H.chain, lo, hi, 0.078f);
        if (m_t.holds(H.chain))
        {
            if (!H.on)
            {
                H.on = true;
                A->nlc_air_jolt();
                if (!m_held)
                {
                    m_held = true;
                    m_beat = 0.f;
                    m_near = d;
                    m_stuck = 0.f;
                    say(eGreedyGrab, lo);
                    nlc_zone_msg("~ [greedy] %s has the player by a leg at %.1f m after %.1f s", m_zone.cName().c_str(), d, m_seen);
                }
            }
            ++holding;
        }
    }
    if (!m_held)
        return;
    if (!holding)
    {
        m_middle = 0.f;
        if (m_arms.empty())
            let_go(most > 0 ? "all are cut" : "it has something else to eat, or all are cut");
        return;
    }

    m_dragged += dt;
    m_near_k = 1.f - std::clamp((d - C.hole - 0.5f) / std::max(C.reach - C.hole - 0.5f, 0.5f), 0.f, 1.f);
    const float share = std::min(float(holding) / float(C.arms), 1.f), was = m_beat;
    m_beat += dt / HEAVE;
    if (m_beat >= 1.f)
        m_beat -= 1.f;
    const float heave = pulse(m_beat, 0.22f, 0.13f);
    if (d < m_near - 0.2f)
    {
        m_near = d;
        m_stuck = 0.f;
    }
    else
        m_stuck += dt;
    const bool middle = d < C.hole + 0.5f || m_stuck > 5.f; // a step or a crate holds him back: it takes from him there, else it would squeeze him to death

    const float heavy = std::clamp(0.6f + 0.4f * A->inventory().TotalWeight() / C.weight, 0.6f, 1.4f);
    const float v = C.drag * (0.35f + 2.8f * heave) * (0.45f + 0.55f * share) * heavy * std::min(d * 2.f, 1.f);
    if (d > 0.01f && v > 0.01f)
        mc->nlc_pull(Fvector{}.mul(to, v), 3.f);
    A->nlc_film_slow(0.65f - 0.43f * share);
    A->nlc_numb(200); // no sprint
    A->nlc_strain(1.f + share);

    // the view: slower, over to the side of the hole, trembling
    const float side = d > 0.3f ? to.dotproduct(Device.vCameraRight) : 0.f;
    A->nlc_air_view(1.f + (C.mouse - 1.f) * share, -0.055f * side * share * (0.6f + heave), deg2rad(0.35f) * share);

    if (was < 0.14f && m_beat >= 0.14f)
    {
        for (const SHold& H : m_arms)
            if (H.on)
                m_t.bulge(H.chain);
        say(eGreedyHeave, A->Position(), 0.6f + 0.4f * share);
        A->nlc_air_jolt();
        A->nlc_air_nod(deg2rad(middle ? 1.5f : 4.f) * (0.4f + 0.6f * share));
        // in the middle he has some seconds to choose; then it squeezes, half as hard, and rests after each thing it gets
        if (C.squeeze > 0.f && (!middle || (m_middle > C.choose && m_pause <= 0.f)))
        {
            u16 bone = 0;
            const SHold& H = m_arms[u32(m_squeezed) % m_arms.size()];
            if (IKinematics* K = smart_cast<IKinematics*>(A->Visual()))
                if (const u16 b = K->LL_BoneID(H.leg ? "bip01_r_calf" : "bip01_l_calf"); b != BI_NONE)
                    bone = b;
            A->nlc_squeezed();
            m_zone.CreateHit(A->ID(), m_zone.ID(), Fvector{to.x, -0.3f, to.z}.normalize(), C.squeeze * (0.5f + 0.5f * share) * (middle ? 0.5f : 1.f), s16(bone), Fvector{0.f, 0.f, 0.f}, 0.f, ALife::eHitTypeStrike);
            ++m_squeezed;
        }
    }
    if (middle)
    {
        if (m_middle <= 0.f)
            nlc_zone_msg("~ [greedy] %s has the player %s after %.1f s, %.1f m", m_zone.cName().c_str(), m_stuck > 5.f ? "stuck on the way" : "in its middle", m_dragged, d);
        m_middle += dt;
        A->conditions().ChangePower(-0.12f * dt);
    }
    else if (d > C.hole + 1.f)
        m_middle = 0.f;
}

// ------------------------------------------------------------------------------------------------ food

bool CNlcGreedy::takes_food() const { return m_t.moving() && m_t.open() >= 0.9f && m_made == m_t.made() && m_food.size() < 3; }

bool CNlcGreedy::offer(u16 id, bool whole, bool keep)
{
    if (!takes_food())
        return false;
    if (std::any_of(m_food.begin(), m_food.end(), [&](const SFood& F) { return F.id == id; }) || std::find(m_eaten.begin(), m_eaten.end(), id) != m_eaten.end())
        return false;
    CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(id));
    if (!O || O->getDestroy() || O->H_Parent() || !O->PPhysicsShell() || !O->PPhysicsShell()->isActive())
        return false;
    const float d = O->Position().distance_to_xz(m_t.middle());
    for (const CNlcGreedy* N : s_greedies) // a nearer one takes it
        if (N != this && N->takes_food() && N->in_reach(O, 1.f) && O->Position().distance_to_xz(N->m_t.middle()) < d - 0.05f)
            return false;
    m_food.push_back({id, whole, keep, 0.f, -1.f, {-1, -1, -1}, 0.f});
    nlc_zone_msg("~ [greedy] %s takes %s ( %.1f m )%s", m_zone.cName().c_str(), O->cName().c_str(), O->Position().distance_to_xz(m_t.middle()), whole ? ", with all it has" : "");
    return true;
}

u16 CNlcGreedy::eaten()
{
    if (m_eaten.empty())
        return u16(-1);
    const u16 id = m_eaten.front();
    m_eaten.erase(m_eaten.begin());
    return id;
}

void CNlcGreedy::drop_food(SFood& F, bool leaves)
{
    if (leaves && F.passes)
    {
        F.passes = false;
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(F.id));
        if (O && !O->getDestroy() && O->PPhysicsShell())
            O->PPhysicsShell()->nlc_pass_characters(F.passed);
    }
    for (int& c : F.chains)
    {
        if (c >= 0 && m_made == m_t.made())
            m_t.free(c);
        c = -1;
    }
}

void CNlcGreedy::food(float dt, bool awake)
{
    const Fvector& M = m_t.middle();
    for (u32 n = 0; n < m_food.size();)
    {
        SFood& F = m_food[n];
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(F.id));
        CPhysicsShell* S = O && !O->getDestroy() && !O->H_Parent() ? O->PPhysicsShell() : nullptr;
        F.t += dt;
        F.wait = std::max(F.wait - dt, 0.f);
        bool done = false;
        if (F.sink >= 0.f) // on its way down: nothing calls it back
        {
            F.sink += dt;
            if (S && S->isActive())
            {
                S->Enable();
                S->set_LinearVel(Fvector{(M.x - O->Position().x) * 3.f, -1.3f, (M.z - O->Position().z) * 3.f});
            }
            m_t.mouth(1.8f);
            if (F.sink > 0.6f || !S)
            {
                if (O && !O->H_Parent()) // else someone has picked it up in time
                {
                    m_eaten.push_back(F.id);
                    m_pause = 3.f;
                }
                done = true;
            }
        }
        else if (F.slide >= 0.f && S && S->isActive()) // through whatever held it up; nothing calls it back
        {
            F.slide += dt;
            Fvector at, to;
            O->Center(at);
            to.sub(Fvector{M.x, M.y + (at.distance_to_xz(M) > 0.5f ? 0.5f : F.keep ? 0.2f : 0.05f), M.z}, at); // over the ground, not along in it
            const float d = to.magnitude();
            for (const int c : F.chains)
                if (c >= 0)
                {
                    const float h = std::clamp(O->Radius(), 0.06f, 0.4f) * 0.35f;
                    m_t.arm(c, Fvector{at.x, at.y - h, at.z}, Fvector{at.x, at.y + h, at.z}, std::clamp(O->Radius() * 0.5f, 0.04f, 0.18f));
                }
            if (!F.keep && d < 1.f)
                m_t.mouth(1.8f);
            S->Enable();
            if (d > 0.12f && F.slide < 8.f)
                S->set_LinearVel(to.mul(std::min(d * 5.f, 2.5f) / d));
            else if (F.keep)
            {
                if (d > 0.12f)
                    nlc_put_back(O, S, M);
                else
                {
                    S->SetStatic();
                    S->SetDynamic();
                    S->set_LinearVel(Fvector{0.f, 0.f, 0.f});
                }
                F.slide = -1.f;
                m_eaten.push_back(F.id);
                m_pause = 3.f;
                done = true;
            }
            else
            {
                F.sink = 0.f;
                say(eGreedyGulp, M);
                drop_food(F, false);
            }
        }
        else if (!awake || !S || !S->isActive() || F.t > 12.f || O->Position().distance_to(M) > m_t.cfg().reach + 3.f)
        {
            nlc_zone_msg("~ [greedy] %s leaves %s after %.1f s", m_zone.cName().c_str(), O ? O->cName().c_str() : "a thing that is gone", F.t);
            done = true;
        }
        else
        {
            Fvector at;
            O->Center(at);
            const float size = std::clamp(O->Radius(), 0.06f, 0.4f);
            const int want = F.whole ? 3 : 1;
            bool on = false;
            for (int k = 0; k < want; ++k)
            {
                int& c = F.chains[k];
                if (c < 0 && F.wait <= 0.f && F.t > 0.3f + 0.2f * float(k))
                    c = m_t.pick(at);
                if (c < 0)
                    continue;
                const float h = size * 0.35f;
                m_t.arm(c, Fvector{at.x, at.y - h, at.z}, Fvector{at.x, at.y + h, at.z}, std::clamp(size * 0.5f, 0.04f, 0.18f));
                on |= m_t.holds(c);
            }
            if (on)
            {
                if (!F.passes) // else he stands in its way, over the hole
                {
                    F.passes = true;
                    F.passed = S->nlc_pass_characters(true);
                }
                Fvector to{M.x - at.x, 0.f, M.z - at.z}, v;
                const float d = to.magnitude(), beat = fmodf(F.t, FOOD_HEAVE) / FOOD_HEAVE, heave = pulse(beat, 0.25f, 0.14f);
                if (beat < 0.25f && beat + dt / FOOD_HEAVE >= 0.25f)
                    for (const int c : F.chains)
                        if (c >= 0)
                            m_t.bulge(c);
                if (d < 1.f && !F.keep)
                    m_t.mouth(1.8f);
                S->Enable();
                S->get_LinearVel(v);
                const float speed = std::min((0.35f + 3.4f * heave) * std::min(d * 3.f, 1.f), 4.f);
                if (d > 0.01f)
                    to.mul(speed / d);
                to.y = std::min(v.y, 0.f) + (d > 0.5f ? 0.45f * heave : 0.f); // over small steps
                S->set_LinearVel(to);
                if (d < F.near_ - 0.1f)
                {
                    F.near_ = d;
                    F.stuck = 0.f;
                }
                else
                    F.stuck += dt;
                if (d < std::max(m_t.cfg().hole, 0.18f) + 0.08f || (F.stuck > 2.f && d < 1.f)) // other things lie in the way
                {
                    if (F.keep)
                    {
                        S->set_LinearVel(Fvector{0.f, 0.f, 0.f});
                        m_eaten.push_back(F.id);
                        m_pause = 3.f;
                        done = true;
                    }
                    else
                    {
                        F.sink = 0.f;
                        say(eGreedyGulp, M);
                        S->SetIgnoreStatic(); // through the ground: the hole is only painted
                        S->SetIgnoreDynamic();
                        drop_food(F, false);
                    }
                }
                else if (F.stuck > 3.f || F.t > 9.f)
                {
                    nlc_zone_msg("~ [greedy] %s: %s does not get on, %.1f m from the middle: through what holds it up", m_zone.cName().c_str(), O->cName().c_str(), d);
                    F.slide = 0.f;
                    S->SetIgnoreStatic();
                    S->SetIgnoreDynamic();
                }
            }
        }
        if (done)
        {
            drop_food(F, F.sink < 0.f);
            m_food.erase(m_food.begin() + n);
        }
        else
            ++n;
    }
}

// ------------------------------------------------------------------------------------------------ living mutants and bodies

// limb 0 .. 3: from the foot or hand upwards
static bool nlc_limb(CObject* O, int limb, Fvector& lo, Fvector& hi)
{
    static constexpr LPCSTR BONES[4][2] = {{"bip01_l_foot", "bip01_l_calf"}, {"bip01_r_foot", "bip01_r_calf"}, {"bip01_l_hand", "bip01_l_forearm"}, {"bip01_r_hand", "bip01_r_forearm"}};
    IKinematics* K = limb >= 0 && limb < 4 ? smart_cast<IKinematics*>(O->Visual()) : nullptr;
    const u16 a = K ? K->LL_BoneID(BONES[limb][0]) : BI_NONE, b = K ? K->LL_BoneID(BONES[limb][1]) : BI_NONE;
    if (a == BI_NONE || b == BI_NONE)
        return false;
    O->XFORM().transform_tiny(lo, K->LL_GetTransform(a).c);
    O->XFORM().transform_tiny(hi, K->LL_GetTransform(b).c);
    return _valid(lo) && _valid(hi) && lo.distance_to(O->Position()) < 3.f;
}

int CNlcGreedy::hold_limbs(SLimbs& L, CObject* O, int want, float t)
{
    int on = 0;
    for (int k = 0; k < want; ++k)
    {
        if (L.limbs[k] < 0) // the one nearest to the hole that no other strand has
        {
            float least = flt_max;
            Fvector lo, hi;
            for (int i = 0; i < 4; ++i)
                if (std::find(L.limbs, L.limbs + 3, i) == L.limbs + 3 && nlc_limb(O, i, lo, hi))
                    if (const float d = lo.distance_to_sqr(m_t.middle()); d < least)
                    {
                        least = d;
                        L.limbs[k] = i;
                    }
        }
        Fvector lo, hi;
        if (!nlc_limb(O, L.limbs[k], lo, hi))
        {
            O->Center(lo);
            hi = lo;
            lo.y -= 0.08f;
            hi.y += 0.08f;
        }
        int& c = L.chains[k];
        if (c < 0 && L.wait <= 0.f && t > 0.2f + 0.3f * float(k))
            c = m_t.pick(lo);
        if (c < 0)
            continue;
        m_t.arm(c, lo, hi, std::clamp(O->Radius() * 0.07f, 0.035f, 0.075f));
        on += m_t.holds(c) ? 1 : 0;
    }
    return on;
}

void CNlcGreedy::free_limbs(SLimbs& L)
{
    for (int& c : L.chains)
    {
        if (c >= 0 && m_made == m_t.made())
            m_t.free(c);
        c = -1;
    }
}

void CNlcGreedy::bulge_limbs(const SLimbs& L)
{
    for (const int c : L.chains)
        if (c >= 0)
            m_t.bulge(c);
}

bool CNlcGreedy::in_reach(const CObject* O, float slack) const
{
    return O->Position().distance_to_xz(m_t.middle()) < m_t.cfg().reach * slack && _abs(O->Position().y - m_t.middle().y) < 1.8f;
}

bool CNlcGreedy::has(u16 id) const
{
    return m_body.id == id || std::any_of(m_mobs.begin(), m_mobs.end(), [id](const SMob& B) { return B.id == id; }) ||
        std::any_of(m_bolts.begin(), m_bolts.end(), [id](const SBolt& B) { return B.id == id; });
}

static bool nlc_lives(const CObject* O)
{
    const CEntityAlive* E = smart_cast<const CEntityAlive*>(O);
    return E && E->g_Alive();
}

bool CNlcGreedy::spared(const CObject* O) const
{
    const bool lives = nlc_lives(O); // what kept it off the living one says nothing about its body
    return std::any_of(m_spared.begin(), m_spared.end(), [O, lives](const SSpared& s) { return s.id == O->ID() && s.lived == lives && Device.dwTimeGlobal < s.until; });
}

void CNlcGreedy::spare(CObject* O, LPCSTR why, u32 ms)
{
    const auto it = std::find_if(m_spared.begin(), m_spared.end(), [O](const SSpared& s) { return s.id == O->ID(); });
    const bool known = it != m_spared.end() && !xr_strcmp(it->why, why);
    if (it != m_spared.end())
        *it = {O->ID(), Device.dwTimeGlobal + ms, why, nlc_lives(O)};
    else
    {
        if (m_spared.size() > 32)
            m_spared.erase(m_spared.begin());
        m_spared.push_back({O->ID(), Device.dwTimeGlobal + ms, why, nlc_lives(O)});
    }
    if (!known)
        nlc_zone_msg("~ [greedy] %s leaves %s alone: %s", m_zone.cName().c_str(), O->cName().c_str(), why);
}

// the scripts know what quests need: null = it may
static LPCSTR nlc_why_not(LPCSTR name, CGameObject* O)
{
    static string256 why;
    luabind::functor<LPCSTR> ask;
    if (!ai().script_engine().functor(name, ask))
    {
        static bool told = false;
        if (!told)
            Msg("! [greedy] %s is missing: no Greedy takes a creature", name);
        told = true;
        return "a script is missing";
    }
    LPCSTR no = ask(O->lua_game_object());
    if (!no || !*no)
        return nullptr;
    xr_strcpy(why, no);
    static xr_set<shared_str> kept; // the texts are few, and m_spared keeps the pointer
    return kept.emplace(why).first->c_str();
}

// s a creature is held: nlc_greedy_hold of its section, one number or three for a weak, an average and a strong Greedy; 0 = never
static float nlc_hold_of(const shared_str& section, int odds)
{
    LPCSTR key = "nlc_greedy_hold";
    if (!pSettings->line_exist(section, key))
        return 2.f;
    if (_GetItemCount(pSettings->r_string(section, key)) < 3)
        return pSettings->r_float(section, key);
    const Fvector all = pSettings->r_fvector3(section, key);
    return odds == 1 ? all.x : odds == 2 ? all.y : all.z;
}

void CNlcGreedy::mobs_look()
{
    xr_vector<CObject*> near_by;
    Level().ObjectSpace.GetNearest(near_by, m_t.middle(), m_t.cfg().reach + 1.f, &m_zone);
    CBaseMonster* best = nullptr;
    for (CObject* O : near_by)
    {
        CBaseMonster* M = smart_cast<CBaseMonster*>(O);
        if (!M || M->getDestroy() || !M->g_Alive() || !M->Local() || nlc_zone_spares(M) || nlc_visible_body(M) || !M->IsVisibleForZones() || M->nlc_phantom() || M->GetScriptControl())
            continue;
        if (!in_reach(M, 0.95f) || spared(M) || std::any_of(s_greedies.begin(), s_greedies.end(), [M](const CNlcGreedy* G) { return G->has(M->ID()); }))
            continue;
        if (nlc_hold_of(M->cNameSect(), m_t.cfg().odds) <= 0.f)
            continue;
        if (best && best->Position().distance_to_xz_sqr(m_t.middle()) < M->Position().distance_to_xz_sqr(m_t.middle()))
            continue;
        Fvector c;
        M->Center(c);
        if (!m_t.clear(c))
            continue;
        if (LPCSTR why = nlc_why_not("sivol_anom_effects.why_not_frozen", M))
        {
            spare(M, why, 10000);
            continue;
        }
        best = M;
    }
    if (!best)
        return;
    SMob& B = m_mobs.emplace_back();
    B.id = best->ID();
    B.hold = std::clamp(nlc_hold_of(best->cNameSect(), m_t.cfg().odds), 0.3f, 20.f);
    m_t.flinch();
    notice_sound(false);
    nlc_zone_msg("~ [greedy] %s reaches for %s at %.1f m", m_zone.cName().c_str(), best->cName().c_str(), best->Position().distance_to_xz(m_t.middle()));
}

// nlc_greedy_lost of its section: the chance not to get away from a weak, an average and a strong one, more when it is badly hurt; 0 = it always does
void CNlcGreedy::catch_it(SMob& B, CBaseMonster* M)
{
    const SNlcTendrilCfg& C = m_t.cfg();
    B.health = M->GetfHealth();
    B.hold *= Random.randF(0.7f, 1.4f);
    const Fvector lost = READ_IF_EXISTS(pSettings, r_fvector3, M->cNameSect(), "nlc_greedy_lost", (Fvector{0.f, 0.f, 0.f}));
    float chance = std::clamp((C.odds == 1 ? lost.x : C.odds == 2 ? lost.y : lost.z) * C.lose, 0.f, 1.f);
    if (chance > 0.f)
        chance += (1.f - chance) * 0.95f * std::clamp((0.5f - B.health / std::max(M->conditions().GetMaxHealth(), 0.01f)) / 0.45f, 0.f, 1.f);
    LPCSTR why = nullptr;
    B.lost = C.bodies && Random.randF() < chance;
    if (B.lost && (why = nlc_why_not("sivol_anom_effects.why_not_eaten", M)) != nullptr)
        B.lost = false;
    nlc_zone_msg("~ [greedy] %s holds %s at %.1f m for %.1f s ( %s ), health %.2f, %.0f %% not to get away: it %s%s%s", m_zone.cName().c_str(), M->cName().c_str(),
                 M->Position().distance_to_xz(m_t.middle()), B.hold, M->nlc_grip_how(), B.health, chance * 100.f, B.lost ? "will not" : "will", why ? ", " : "", why ? why : "");
}

// with each heave it loses some of its health, never the last of it; nlc_greedy_bite of its section: x that
void CNlcGreedy::nip(CBaseMonster* M)
{
    const float health = M->GetfHealth() + std::min(M->conditions().nlc_pending_health(), 0.f), all = M->conditions().GetMaxHealth(); // hits that do not count yet
    const float k = std::max(READ_IF_EXISTS(pSettings, r_float, M->cNameSect(), "nlc_greedy_bite", 1.f), 0.f);
    if (const float loss = std::min(k * m_t.cfg().bite * HEAVE * all, health - 0.05f * all); loss > 0.f)
        M->conditions().ChangeHealth(-loss);
}

// It tears the strands off: the player has a few seconds with fewer of them
void CNlcGreedy::tear_loose(SMob& B, CBaseMonster* M)
{
    const SNlcTendrilCfg& C = m_t.cfg();
    M->nlc_grip_end();
    M->sound().play(MonsterSound::eMonsterSoundTakeDamage);
    int torn = 0;
    for (int& c : B.by.chains)
        if (c >= 0)
        {
            m_t.cut(c, 11);
            c = -1;
            ++torn;
        }
    if (torn)
        say(eGreedyCut, M->Position(), 0.9f);
    m_missing += C.regrow * float(torn);
    M->nlc_apply_move_slow(0.35f, 4000, 0.4f);
    const u32 mates = m_zone.nlc_learn_pack(M);
    nlc_zone_msg("~ [greedy] %s: %s tears itself loose after %.1f s, %d strands torn off, health %.2f -> %.2f, %u mates learn it", m_zone.cName().c_str(), M->cName().c_str(), B.held, torn, B.health,
                 M->GetfHealth(), mates);
    spare(M, "it has just torn itself loose", 20000);
}

void CNlcGreedy::mobs(float dt, bool awake)
{
    const SNlcTendrilCfg& C = m_t.cfg();
    const Fvector& H = m_t.middle();
    for (u32 n = 0; n < m_mobs.size();)
    {
        SMob& B = m_mobs[n];
        CBaseMonster* M = smart_cast<CBaseMonster*>(Level().Objects.net_Find(B.id));
        LPCSTR over = nullptr;
        B.t += dt;
        B.by.wait = std::max(B.by.wait - dt, 0.f);
        if (!M || M->getDestroy())
            over = "it is gone";
        else if (!M->g_Alive())
        {
            over = "it has died";
            if (B.on)
            {
                m_prey = B.id; // it need not wait for the body to cool
                m_prey_left = 3.f;
            }
        }
        else if (!awake || !C.mobs || g_nlc_greedy_calm)
            over = "it sleeps";
        else if (!in_reach(M, 1.25f))
            over = "it is out of its reach";
        else
        {
            const int on = hold_limbs(B.by, M, 2, B.t);
            if (!B.on)
            {
                if (on)
                {
                    if (LPCSTR why = M->nlc_grip())
                    {
                        if (B.t > 4.f)
                            over = why;
                    }
                    else
                    {
                        B.on = true;
                        say(eGreedyGrab, M->Position(), 0.8f);
                        M->sound().play(MonsterSound::eMonsterSoundTakeDamage);
                        catch_it(B, M);
                    }
                }
                else if (B.t > 4.f)
                    over = "it was too quick";
            }
            else
            {
                B.held += dt;
                B.loose = on ? 0.f : B.loose + dt;
                const float was = B.beat;
                B.beat = fmodf(B.beat + dt / HEAVE, 1.f);
                if (was < 0.14f && B.beat >= 0.14f)
                {
                    bulge_limbs(B.by);
                    if (on)
                    {
                        say(eGreedyHeave, M->Position(), 0.7f);
                        nip(M);
                    }
                }
                const bool lost = B.lost && B.held >= B.hold;
                if (B.loose > 0.4f)
                    over = "all its strands are cut";
                else if (!M->nlc_grip_hold(H, on ? pulse(B.beat, 0.22f, 0.13f) : 0.f, 1.6f + 0.4f * C.drag, lost))
                    over = "something else has taken it";
                else if (lost)
                {
                    const float d = M->Position().distance_to_xz(H);
                    if (d < B.near_ - 0.1f)
                    {
                        B.near_ = d;
                        B.stuck = 0.f;
                    }
                    else
                        B.stuck += dt;
                    if (d < C.hole + 0.6f || (B.stuck > 2.5f && d < 1.8f))
                    {
                        const u32 mates = m_zone.nlc_learn_pack(M);
                        nlc_zone_msg("~ [greedy] %s: %s has not got away, dead after %.1f s, %.1f m from the middle, health was %.2f -> %.2f, %u mates learn it", m_zone.cName().c_str(), M->cName().c_str(), B.held, d,
                                     B.health, M->GetfHealth(), mates);
                        M->nlc_grip_end();
                        free_limbs(B.by);
                        m_prey = B.id;
                        m_prey_left = 3.f;
                        spare(M, "it is its prey", 3000); // alive for another moment
                        M->KillEntity(m_zone.ID());
                        m_mobs.erase(m_mobs.begin() + n);
                        continue;
                    }
                    if (B.stuck > 4.f || B.held > B.hold + 12.f) // it cannot get it over there
                    {
                        tear_loose(B, M);
                        m_mobs.erase(m_mobs.begin() + n);
                        continue;
                    }
                }
                else if (B.held >= B.hold)
                {
                    tear_loose(B, M);
                    m_mobs.erase(m_mobs.begin() + n);
                    continue;
                }
            }
        }
        if (over)
        {
            nlc_zone_msg("~ [greedy] %s lets %s go: %s", m_zone.cName().c_str(), M ? M->cName().c_str() : "a mutant", over);
            free_limbs(B.by);
            if (M && !M->getDestroy())
            {
                M->nlc_grip_end();
                if (M->g_Alive())
                    spare(M, over, 6000);
            }
            m_mobs.erase(m_mobs.begin() + n);
        }
        else
            ++n;
    }
    m_mob_look -= dt;
    if (awake && m_mob_look <= 0.f && int(m_mobs.size()) < C.mobs && !g_nlc_greedy_calm)
    {
        m_mob_look = 0.3f;
        mobs_look();
    }
}

// the player drags it or looks through it
static bool nlc_body_busy(const CObject* O)
{
    if (CActor* A = Actor(); A && A->character_physics_support() && A->character_physics_support()->movement())
        if (CPHCapture* held = A->character_physics_support()->movement()->PHCapture(); held && held->taget_object() == O)
            return true;
    const CUIGameSP* ui = smart_cast<CUIGameSP*>(HUD().GetUI() ? HUD().GetUI()->UIGame() : nullptr);
    return ui && ui->UICarBodyMenu && ui->UICarBodyMenu->IsShown();
}

void CNlcGreedy::body_look()
{
    xr_vector<CObject*> near_by;
    Level().ObjectSpace.GetNearest(near_by, m_t.middle(), m_t.cfg().reach + 1.f, &m_zone);
    CCustomMonster* best = nullptr;
    for (CObject* it : near_by)
    {
        CCustomMonster* O = smart_cast<CCustomMonster*>(it);
        if (!O || O->getDestroy() || O->g_Alive() || O->H_Parent() || !O->Local() || O->nlc_eat_at() >= 0.f || nlc_visible_body(O) || O->nlc_phantom() || !O->PPhysicsShell())
            continue;
        if (!in_reach(O, 0.95f) || std::any_of(s_greedies.begin(), s_greedies.end(), [O](const CNlcGreedy* G) { return G->has(O->ID()); }))
            continue;
        const bool prey = O->ID() == m_prey;
        if (!prey && (spared(O) || Device.dwTimeGlobal <= O->GetLevelDeathTime() + 2500))
            continue;
        if (best && !prey && best->Position().distance_to_xz_sqr(m_t.middle()) < O->Position().distance_to_xz_sqr(m_t.middle()))
            continue;
        Fvector c;
        O->Center(c);
        c.y += 0.15f;
        if (!m_t.clear(c) || nlc_body_busy(O))
            continue;
        LPCSTR why = !O->cast_stalker() && O->story_id() != INVALID_STORY_ID ? "a story needs it" : nlc_why_not("sivol_anom_effects.why_not_eaten", O);
        if (why)
        {
            spare(O, why, 5000);
            continue;
        }
        best = O;
        if (prey)
            break;
    }
    if (!best)
        return;
    if (best->ID() == m_prey)
        m_prey = u16(-1);
    m_body = {};
    m_body.id = best->ID();
    m_body.size = std::clamp(READ_IF_EXISTS(pSettings, r_float, best->cNameSect(), "nlc_eaten_size", 1.f), 0.05f, 3.f);
    m_body.small_ = !best->cast_stalker() && m_body.size < 0.9f;
    nlc_zone_msg("~ [greedy] %s takes the body of %s at %.1f m, %s", m_zone.cName().c_str(), best->cName().c_str(), best->Position().distance_to_xz(m_t.middle()),
                 m_body.small_ ? "to swallow it" : "to suck it dry");
}

void CNlcGreedy::body_end(LPCSTR why)
{
    if (m_body.id == u16(-1))
        return;
    CCustomMonster* O = smart_cast<CCustomMonster*>(Level().Objects.net_Find(m_body.id));
    nlc_zone_msg("~ [greedy] %s leaves %s: %s", m_zone.cName().c_str(), O ? O->cName().c_str() : "a body", why);
    free_limbs(m_body.by);
    if (O && !O->getDestroy())
    {
        const bool half = m_body.sink >= 0.f || (m_body.eats >= 0.f && O->nlc_flesh_gone() >= 0.15f);
        if (half && O->Local() && !Level().is_removing_objects()) // it does not become whole again
            O->DestroyObject();
        else if (m_body.eats >= 0.f)
            O->nlc_eat_stop();
    }
    m_body = {};
}

void CNlcGreedy::body_done(CCustomMonster* O)
{
    const float worth = std::clamp(READ_IF_EXISTS(pSettings, r_float, O->cNameSect(), "nlc_greedy_meal", 1.f) * m_t.cfg().meal, 0.f, 1.f);
    nlc_zone_msg("~ [greedy] %s has eaten the body of %s, %.0f %% of a meal", m_zone.cName().c_str(), O->cName().c_str(), worth * 100.f);
    free_limbs(m_body.by);
    O->setVisible(FALSE);
    O->DestroyObject();
    if (worth > 0.f)
        m_meals.push_back(worth);
    m_body = {};
}

float CNlcGreedy::meal()
{
    if (m_meals.empty())
        return 0.f;
    const float worth = m_meals.front();
    m_meals.erase(m_meals.begin());
    return worth;
}

// Small ones are swallowed whole; the others are dragged to the rim and sucked dry there
void CNlcGreedy::body(float dt, bool awake)
{
    const SNlcTendrilCfg& C = m_t.cfg();
    if (m_prey != u16(-1) && m_body.id == u16(-1) && (m_prey_left -= dt) <= 0.f)
        m_prey = u16(-1);
    if (m_body.id == u16(-1))
    {
        m_body_look -= dt;
        if (awake && C.bodies && !g_nlc_greedy_calm && m_body_look <= 0.f)
        {
            m_body_look = m_prey != u16(-1) ? 0.1f : 0.7f;
            body_look();
        }
        return;
    }
    SBody& B = m_body;
    CCustomMonster* O = smart_cast<CCustomMonster*>(Level().Objects.net_Find(B.id));
    if (!O || O->getDestroy() || O->g_Alive())
    {
        free_limbs(B.by);
        m_body = {};
        return;
    }
    const Fvector& M = m_t.middle();
    CPhysicsShell* S = O->PPhysicsShell();
    const bool active = S && S->isActive();
    B.t += dt;
    B.by.wait = std::max(B.by.wait - dt, 0.f);
    const float was = fmodf(B.t - dt, HEAVE) / HEAVE, beat = fmodf(B.t, HEAVE) / HEAVE, heave = pulse(beat, 0.22f, 0.13f);
    const bool lump = was < 0.14f && beat >= 0.14f;

    if (B.sink >= 0.f) // on its way down: nothing calls it back
    {
        B.sink += dt;
        m_t.mouth(2.2f);
        if (active)
        {
            S->Enable();
            for (u16 i = 0; i < S->get_ElementsNumber(); ++i)
            {
                CPhysicsElement* e = S->get_ElementByStoreOrder(i);
                Fvector at;
                e->GetGlobalPositionDynamic(&at);
                e->set_LinearVel(Fvector{std::clamp((M.x - at.x) * 5.f, -3.f, 3.f), -1.1f, std::clamp((M.z - at.z) * 5.f, -3.f, 3.f)});
            }
        }
        if (B.sink > 1.2f || !active)
            body_done(O);
        return;
    }

    if (B.eats >= 0.f)
    {
        B.eats += dt;
        if (!in_reach(O, 1.3f))
        {
            body_end("something has carried it away");
            return;
        }
        if (!awake || O->nlc_eat_at() > 0.55f)
            free_limbs(B.by);
        else if (hold_limbs(B.by, O, 3, B.t) && lump)
            bulge_limbs(B.by);
        if (awake && heave > 0.3f)
            m_t.mouth(1.25f);
        if (!O->nlc_eat_step(dt))
            body_done(O);
        return;
    }

    if (!awake || !active || g_nlc_greedy_calm)
    {
        body_end(awake ? "it cannot move it" : "it sleeps");
        return;
    }
    if (!in_reach(O, 1.3f))
    {
        body_end("it is out of its reach");
        return;
    }
    if (nlc_body_busy(O))
    {
        spare(O, "the player is at it", 3000);
        body_end("the player is at it");
        return;
    }

    const int on = hold_limbs(B.by, O, B.small_ ? 2 : 3, B.t);
    if (!on)
    {
        B.lost = B.by.wait > 0.f ? 0.f : B.lost + dt;
        if (B.lost > 6.f)
        {
            spare(O, "it cannot get hold of it", 15000);
            body_end("it cannot get hold of it");
        }
        return;
    }
    B.lost = 0.f;
    if (lump)
    {
        say(eGreedyHeave, O->Position(), 0.6f);
        bulge_limbs(B.by);
    }

    Fvector at;
    O->Center(at);
    const float d = at.distance_to_xz(M);
    if (d < B.near_ - 0.15f)
    {
        B.near_ = d;
        B.stuck = 0.f;
    }
    else
        B.stuck += dt;

    const bool there = d < C.hole + (B.small_ ? 0.22f : 0.8f) || (B.small_ && B.stuck > 3.f && d < 1.f);
    if (there || B.stuck > 6.f)
    {
        Fvector v;
        S->get_LinearVel(v);
        B.still += dt;
        if (!B.small_ && v.magnitude() > 0.5f && B.still < 2.f) // it comes to rest first
            return;
        if (LPCSTR why = nlc_why_not("sivol_anom_effects.why_not_eaten", O)) // much can have happened on the way
        {
            spare(O, why, 10000);
            body_end(why);
            return;
        }
        if (B.small_ && there)
        {
            O->set_nonscript_usable(false);
            S->SetIgnoreStatic(); // through the ground: the hole is only painted
            S->SetIgnoreDynamic();
            free_limbs(B.by);
            say(eGreedyGulp, M);
            B.sink = 0.f;
            return;
        }
        Fvector ground;
        if (!O->nlc_eat_start(C.body_time * (0.5f + 0.5f * B.size), ground, true))
        {
            spare(O, "it cannot be eaten", 30000);
            body_end("it cannot be eaten");
            return;
        }
        B.eats = 0.f;
        nlc_zone_msg("~ [greedy] %s sucks %s dry, %.1f m from its middle%s", m_zone.cName().c_str(), O->cName().c_str(), d, there ? "" : ", it is stuck there");
        if (O->cast_stalker())
        {
            luabind::functor<void> spill;
            if (ai().script_engine().functor("sivol_anom_effects.spill_body", spill))
                spill(O->lua_game_object(), m_zone.lua_game_object());
            else
                Msg("! [greedy] sivol_anom_effects.spill_body is missing: what %s carries is lost", O->cName().c_str());
        }
        return;
    }

    // limp: the limb they hold goes first, the rest follows
    xr_vector<CPhysicsElement*> held;
    IKinematics* K = smart_cast<IKinematics*>(O->Visual());
    static constexpr LPCSTR FEET[4] = {"bip01_l_foot", "bip01_r_foot", "bip01_l_hand", "bip01_r_hand"};
    for (int k = 0; K && k < 3; ++k)
        if (B.by.chains[k] >= 0 && B.by.limbs[k] >= 0 && m_t.holds(B.by.chains[k]))
            if (const u16 b = K->LL_BoneID(FEET[B.by.limbs[k]]); b != BI_NONE)
                if (CPhysicsElement* e = S->get_Element(b))
                    held.push_back(e);
    Fvector to{M.x - at.x, 0.f, M.z - at.z};
    if (d > 0.01f)
        to.div(d);
    const float v = (B.small_ ? 1.f : 0.7f) * (0.3f + 3.2f * heave) * std::min(d * 2.f, 1.f), follow = 1.f - expf(-dt * (held.empty() ? 14.f : 9.f));
    S->Enable();
    for (u16 i = 0; i < S->get_ElementsNumber(); ++i)
    {
        CPhysicsElement* e = S->get_ElementByStoreOrder(i);
        Fvector w;
        e->get_LinearVel(w);
        const bool first = std::find(held.begin(), held.end(), e) != held.end();
        const float k = first ? 1.f - expf(-dt * 25.f) : follow;
        w.x += (to.x * v * (first ? 1.15f : 1.f) - w.x) * k;
        w.z += (to.z * v * (first ? 1.15f : 1.f) - w.z) * k;
        if (d > 0.5f)
            w.y = std::max(w.y, std::min(w.y, 0.f) + (first ? 0.7f : 0.35f) * heave); // over small steps
        e->set_LinearVel(w);
    }
}

// ------------------------------------------------------------------------------------------------ bolts

// A strand snatches it out of the air, it is tasted and spat out again
void CNlcGreedy::bolts(float dt, bool awake)
{
    const Fvector& M = m_t.middle();
    for (u32 n = 0; n < m_bolts.size();)
    {
        SBolt& B = m_bolts[n];
        CBolt* O = smart_cast<CBolt*>(Level().Objects.net_Find(B.id));
        CPhysicsShell* S = O && !O->getDestroy() && !O->H_Parent() ? O->PPhysicsShell() : nullptr;
        B.t += dt;
        bool done = !awake || !S || !S->isActive() || (B.stage < 2 && B.chain < 0);
        if (!done)
        {
            const Fvector at = O->Position();
            if (B.stage < 2)
                m_t.arm(B.chain, Fvector{at.x, at.y - 0.025f, at.z}, Fvector{at.x, at.y + 0.025f, at.z}, 0.035f, 3.5f);
            if (B.stage == 0)
            {
                if (m_t.holds(B.chain))
                {
                    B.stage = 1;
                    B.t = 0.f;
                    m_t.bulge(B.chain);
                    say(eGreedySnatch, at);
                    nlc_zone_msg("~ [greedy] %s snatches a bolt at %.1f m, %.1f m up", m_zone.cName().c_str(), at.distance_to_xz(M), at.y - M.y);
                }
                else
                    done = B.t > 0.7f || at.distance_to_xz(M) > m_t.cfg().reach * 1.3f; // it was too quick
            }
            else
            {
                Fvector to;
                to.sub(Fvector{M.x, M.y + 0.1f, M.z}, at);
                const float d = to.magnitude();
                S->Enable();
                m_t.mouth(1.6f);
                if (B.stage == 1)
                {
                    if (d > 0.01f)
                        S->set_LinearVel(to.mul(std::min(d * 9.f, 9.f) / d));
                    if (d < 0.2f)
                    {
                        B.stage = 2;
                        B.t = 0.f;
                        m_t.free(B.chain);
                        B.chain = -1;
                    }
                    else
                        done = B.t > 1.5f; // something is in its way
                }
                else if (B.t < 0.6f)
                    S->set_LinearVel(to.mul(4.f));
                else
                {
                    const float a = Random.randF(0.f, PI_MUL_2), v = Random.randF(1.f, 2.2f);
                    S->set_LinearVel(Fvector{_cos(a) * v, Random.randF(2.6f, 3.6f), _sin(a) * v});
                    say(eGreedySpit, M, 0.8f);
                    done = true;
                }
            }
        }
        if (done)
        {
            if (B.chain >= 0 && m_made == m_t.made())
                m_t.free(B.chain);
            if (O && !O->getDestroy())
                spare(O, "it does not taste", 15000);
            m_bolts.erase(m_bolts.begin() + n);
        }
        else
            ++n;
    }

    m_bolt_look -= dt;
    if (!awake || !m_t.cfg().bolts || m_bolt_look > 0.f || m_bolts.size() >= 2)
        return;
    m_bolt_look = 0.04f;
    xr_vector<CObject*> near_by;
    Level().ObjectSpace.GetNearest(near_by, m_t.middle(), m_t.cfg().reach + 0.5f, &m_zone);
    for (CObject* it : near_by)
    {
        CBolt* O = smart_cast<CBolt*>(it);
        CPhysicsShell* S = O && !O->getDestroy() && !O->H_Parent() ? O->PPhysicsShell() : nullptr;
        if (!S || !S->isActive() || spared(O) || O->Position().distance_to_xz(M) > m_t.cfg().reach || O->Position().y < M.y - 0.8f || O->Position().y > M.y + 2.6f)
            continue;
        Fvector v;
        S->get_LinearVel(v);
        if (v.magnitude() < 1.f || std::any_of(s_greedies.begin(), s_greedies.end(), [O](const CNlcGreedy* G) { return G->has(O->ID()); }))
            continue;
        const int c = m_t.pick(O->Position());
        if (c < 0 || !m_t.clear(O->Position()))
            continue;
        m_bolts.push_back({O->ID(), c, 0, 0.f});
        m_t.arm(c, O->Position(), O->Position(), 0.035f, 3.5f); // taken, else the next one picks it too
        break;
    }
}

// ------------------------------------------------------------------------------------------------ the knife

bool CNlcGreedy::strike(const Fvector& pos, const Fvector& dir, const xr_vector<Fvector>& way, float range, float power)
{
    if (m_made != m_t.made() || !m_t.moving())
        return false;
    xr_vector<CNlcTendrils::SHit> hits;
    m_t.strike(pos, dir, way, range, hits);
    const float tough = m_t.cfg().tough, regrow = m_t.cfg().regrow;
    int cut = 0, notched = 0;
    const bool had_him = !m_arms.empty(); // or were on their way to him
    for (const CNlcTendrils::SHit& H : hits) // the nearest takes what it needs, only the rest goes on
    {
        if (power <= 0.001f)
            break;
        const float need = tough - m_t.wound(H.i);
        if (power + 0.001f < need)
        {
            m_t.notch(H.i, H.node, power);
            ++notched;
            break;
        }
        power -= need;
        m_t.cut(H.i, H.node);
        ++cut;
        const int chain = H.i;
        const auto was = m_arms.size();
        m_arms.erase(std::remove_if(m_arms.begin(), m_arms.end(), [chain](const SHold& A) { return A.chain == chain; }), m_arms.end());
        if (m_arms.size() < was)
            m_missing += regrow; // they come again one after the other
        for (SFood& F : m_food)
            for (int& c : F.chains)
                if (c == chain)
                {
                    c = -1;
                    F.wait = regrow;
                }
        auto limbs = [chain, regrow](SLimbs& L) {
            for (int& c : L.chains)
                if (c == chain)
                {
                    c = -1;
                    L.wait = regrow;
                }
        };
        for (SMob& B : m_mobs)
            limbs(B.by);
        limbs(m_body.by);
        for (SBolt& B : m_bolts)
            if (B.chain == chain)
                B.chain = -1;
    }
    if (!cut && !notched)
        return false;
    say(eGreedyCut, Fvector().mad(pos, dir, std::min(range, 1.2f) * 0.8f), cut ? 1.f : 0.5f); // half through: half as loud
    m_next = std::max(m_next, ARM_AFTER_ARM);
    m_cuts += cut;
    if (had_him && m_arms.empty()) // free: the first strand comes back after that pause, however fast he was, the others after it
    {
        m_rest = std::max(m_t.cfg().pause - 0.4f, 0.f); // it takes 0.4 s to get to him
        m_missing = std::min(m_missing, std::max(float(m_t.cfg().arms - 1) * regrow + m_rest - 0.01f, 0.f));
    }
    nlc_zone_msg("~ [greedy] %s: %d strands cut, %d cut into, %d left on the player, all back in %.1f s", m_zone.cName().c_str(), cut, notched, int(m_arms.size()), m_missing);
    return true;
}

void CNlcGreedy::update(float dt, bool awake)
{
    if (m_made != m_t.made()) // they grew anew: the old arms do not exist any more
    {
        let_go("they grow anew");
        for (SFood& F : m_food)
            for (int& c : F.chains)
                c = -1;
        for (SMob& B : m_mobs)
            std::fill(B.by.chains, B.by.chains + 3, -1);
        std::fill(m_body.by.chains, m_body.by.chains + 3, -1);
        for (SBolt& B : m_bolts)
            B.chain = -1;
        m_made = m_t.made();
    }
    dt = std::clamp(dt, 0.f, 0.1f);
    m_missing = std::max(m_missing - dt, 0.f);
    m_rest = std::max(m_rest - dt, 0.f);
    m_pause = std::max(m_pause - dt, 0.f);
    const bool ready = m_t.moving() && m_t.open() > 0.9f;
    food(dt, awake && ready);
    mobs(dt, awake && ready);
    body(dt, awake && ready);
    bolts(dt, awake && ready);
    player(dt, awake && ready);
    sounds(dt, awake && ready);
}
