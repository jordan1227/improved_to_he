#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_ground.h"
#include "poltergeist_model.h"
#include "poltergeist_math.h"
#include "poltergeist_fx.h"
#include "poltergeist_brain.h"
#include "poltergeist_strike.h"
#include "poltergeist_tingle.h"
#include "../../../nlc_arcs.h"
#include "../../../CustomZone.h"
#include "../../../Level.h"
#include "../../../Actor.h"
#include "../../../Bolt.h"
#include "../../../Level_Bullet_Manager.h"
#include "../../../ShootingObject.h"
#include "../../../../xr_3da/gamemtllib.h"

using nlc_polter::step;
using nlc_polter::ray;
using nlc_polter::free_static;

namespace
{
constexpr u32 bones = 50;
constexpr float see = 90.f; // m, no model beyond
constexpr float near_heap = 7.f; // m from the middle of a heap to its pieces

//////////////////////////////////////////////////////////////////////////
// Rubble
//////////////////////////////////////////////////////////////////////////
struct SPiece
{
    bool there{};
    float since{}, goes{}; // lies since, crumbles since ( 0: not yet )
    float life{};
    Fvector p{};
    Fquaternion q{};
    float scale{};
};
struct SHeap // the pieces of one poltergeist round one place, each shape once
{
    u16 owner;
    bool soft;
    Fvector c;
    float r{1.f};
    CShellModel* model{};
    bool changed{true};
    SPiece a[bones];
};
xr_vector<SHeap*> s_heaps;

// the oldest one of them crumbles now
void oldest_goes(u16 owner, u32 most, float now)
{
    u32 n = 0;
    SPiece* old = nullptr;
    for (SHeap* H : s_heaps)
        if (owner == u16(-1) || H->owner == owner)
            for (SPiece& P : H->a)
                if (P.there && P.goes <= 0.f)
                {
                    ++n;
                    if (!old || P.since < old->since)
                        old = &P;
                }
    if (n > most && old)
        old->goes = now;
}

void heaps_frame(float now)
{
    constexpr float crumble = 0.8f;
    for (SHeap* H : s_heaps)
    {
        bool any = false;
        for (u16 i = 0; i < bones; ++i)
        {
            SPiece& P = H->a[i];
            if (!P.there)
                continue;
            if (P.goes <= 0.f && now - P.since > P.life)
                P.goes = now;
            if (P.goes > 0.f)
            {
                const float k = (now - P.goes) / crumble;
                H->changed = true;
                if (k >= 1.f)
                {
                    P.there = false;
                    continue;
                }
                const Fcolor c = nlc_polter::dust_color(H->soft);
                Fvector p = P.p;
                p.y += 0.05f + 0.1f * k;
                const float size = 0.2f + 0.25f * k;
                nlc_fx().sprites.push_back({p, size, size, p.x * 7.f + p.z * 3.f, color_rgba_f(c.r, c.g, c.b, 0.35f * _sin(PI * std::clamp(k, 0.f, 1.f))), SNlcFxSprite::smoke, 0, false});
            }
            any = true;
        }
        if (!any || H->c.distance_to(Device.vCameraPosition) > see)
        {
            xr_delete(H->model);
            if (!any)
                H->owner = u16(-1); // swept below
            continue;
        }
        if (!H->model)
        {
            H->model = xr_new<CShellModel>(H->c, H->soft);
            H->changed = true;
        }
        if (!std::exchange(H->changed, false))
            continue;
        for (u16 i = 0; i < u16(std::min<size_t>(bones, H->model->at.size())); ++i)
        {
            const SPiece& P = H->a[i];
            const float k = P.goes > 0.f ? step(0.f, crumble, now - P.goes) : 0.f;
            if (!P.there || k >= 0.99f)
                H->model->hide(i);
            else
                H->model->put(i, Fvector().sub(P.p, H->c).add(Fvector{0.f, -0.07f * k, 0.f}), P.q, P.scale * (1.f - k)); // it sinks a little
        }
        H->model->moved(H->c, H->r + 0.4f);
    }
    for (size_t i = s_heaps.size(); i--;)
        if (s_heaps[i]->owner == u16(-1))
        {
            xr_delete(s_heaps[i]);
            s_heaps.erase(s_heaps.begin() + i);
        }
}

//////////////////////////////////////////////////////////////////////////
// Mines
//////////////////////////////////////////////////////////////////////////
constexpr u32 pebbles = 11, pieces = 26; // the big ones first
const Fcolor thread_color{0.62f, 0.8f, 1.f, 1.f};

struct SGrain
{
    float r, a, rad, h, w; // m, where in the ring, m, m, its own beat
    Fvector p, v, axis;
    Fquaternion q;
    float spin, way; // rad/s, m it may still fly
};
struct SLaid
{
    u16 owner;
    u16 id{};
    bool soft{};
    nlc_polter::SMine how;
    Fvector at; // on the ground
    float since, turn{};
    float ends{}; // 0: it waits. Else the stones are free since then
    bool bang{}; // it went off
    bool burst{}; // its pebbles have jumped out
    CShellModel* model{};
    ref_light light;
    ref_sound rise; // until it is armed
    SGrain g[pieces];
};
xr_vector<SLaid*> s_mines;

// the static triangle one stands on there, -1: none
int floor_tri(const Fvector& from, float range, float& at)
{
    const Fvector down{0.f, -1.f, 0.f};
    float done = 0.f;
    for (u32 i = 0; i < 8 && done < range; ++i)
    {
        collide::rq_result R;
        if (!Level().ObjectSpace.RayPick(Fvector{from.x, from.y - done, from.z}, down, range - done, collide::rqtStatic, R, nullptr) || R.O || R.element < 0)
            return -1;
        done += R.range;
        const u16 id = u16(Level().ObjectSpace.GetStaticTris()[R.element].material);
        const SGameMtl* M = id < GMLib.CountMaterial() ? GMLib.GetMaterialByIdx(id) : nullptr;
        if (!M || !M->Flags.test(SGameMtl::flPassable))
        {
            at = done;
            return R.element;
        }
        done += 0.01f;
    }
    return -1;
}
bool over(const Fvector& him, const Fvector& at, float r) { return _sqr(him.x - at.x) + _sqr(him.z - at.z) < _sqr(r) && him.y - at.y > -0.8f && him.y - at.y < 1.2f; }
u16 s_mine_id{};
constexpr u16 mine_holder = u16(-2); // no object has this id
bool s_mines_held{};
CRandom s_rnd{3};
ref_sound s_snd_rise;
nlc_snd::SSet s_snd_bang;

Fvector knot(const SLaid& M) { return Fvector{M.at.x, M.at.y + 0.19f, M.at.z}; }

void stones_sound(const Fvector& p, float vol)
{
    static const u16 bullet = GMLib.GetMaterialIdx(WEAPON_MATERIAL_NAME), stone = GMLib.GetMaterialIdx("materials\\concrete");
    const SGameMtlPair* pair = GMLib.GetMaterialPair(bullet, stone);
    if (!pair || pair->CollideSounds.empty())
        return;
    ref_sound S;
    S.clone(pair->CollideSounds[::Random.randI(0, int(pair->CollideSounds.size()))], st_Effect, SOUND_TYPE_WORLD);
    Fvector at = p;
    S.play_no_feedback(nullptr, 0, 0.f, &at, &vol);
}

// a dark spot on the ground, else it cannot be seen by day
void burnt_spot(const Fvector& at)
{
    static IWallMarkArray* marks{}; // for the life of the process, as those of the blood pools
    if (!marks)
    {
        marks = RenderFactory->CreateWallMarkArray();
        marks->AppendMark("wm\\wm_grenade");
    }
    const Fvector from{at.x, at.y + 0.4f, at.z}, down{0.f, -1.f, 0.f};
    float far_;
    const int tri = floor_tri(from, 1.f, far_);
    if (tri < 0)
        return;
    wm_static_params P;
    P.life = 25.f;
    P.grow = 0.5f;
    P.faint = 0.25f;
    ::Render->add_StaticWallmark(marks, Fvector().mad(from, down, far_), 0.42f, Level().ObjectSpace.GetStaticTris() + tri, Level().ObjectSpace.GetStaticVerts(), P);
}

void set_free(SLaid& M, float now, bool bang)
{
    M.ends = now;
    for (SGrain& G : M.g)
    {
        if (bang)
        {
            G.v.sub(G.p, M.at).y -= 0.08f;
            G.v.normalize_safe().mul(s_rnd.randF(2.5f, 6.f)).y += 1.6f;
        }
        else
            G.v.mul(nlc_arcs::some_dir(s_rnd), 0.25f);
        G.spin *= 6.f;
        Fvector d{G.v.x, 0.f, G.v.z};
        const float s = d.magnitude();
        G.way = 6.f;
        if (float at; s > 0.05f && ray(G.p, d.div(s), 6.f, at)) // not through a wall
            G.way = std::max(at - 0.1f, 0.f);
    }
}

void unbook(SLaid& M) // nothing came of it: the others need not wait for it
{
    if (std::exchange(M.how.booked, false))
        nlc_polter::lands_not(M.how.hit);
}

void drop(SLaid& M, float now, LPCSTR why)
{
    if (M.ends > 0.f)
        return;
    unbook(M);
    M.rise.stop();
    set_free(M, now, false);
    const Fvector c = knot(M);
    nlc_polter::sparks(c, 14, 1.1f, 0.3f, thread_color, 0.3f);
    nlc_polter::flash(c, 0.5f, 0.12f, thread_color);
    stones_sound(c, 0.5f);
    if (nlc_polter::log_on())
        Msg("~ [polter] a mine falls apart: %s", why);
}

void bang(SLaid& M, float now, CPoltergeist* P, CActor* A)
{
    set_free(M, now, true);
    M.rise.stop();
    M.bang = true;
    const Fvector c = knot(M);
    nlc_polter::sparks(c, 30, 4.5f, 1.f, {0.85f, 0.92f, 1.f, 1.f}, 0.35f);
    nlc_polter::flash(c, 1.6f, 0.16f, {1.f, 1.f, 1.f, 1.f});
    nlc_polter::flash(c, 0.7f, 0.2f, {1.f, 1.f, 1.f, 1.f});
    nlc_polter::needles(c, 12, 0.4f, 1.f, {0.9f, 0.95f, 1.f, 1.f}, 0.16f);
    const Fcolor d = nlc_polter::dust_color(M.soft);
    for (u32 i = 0; i < 9; ++i)
    {
        const float a = PI_MUL_2 * (float(i) + s_rnd.randF()) / 9.f;
        const Fvector v{_cos(a), 0.12f, _sin(a)};
        nlc_polter::puff(Fvector{M.at.x, M.at.y + 0.08f, M.at.z}, Fvector().mul(v, 3.f), 0.2f, 0.9f, 0.9f, {d.r, d.g, d.b, 0.3f});
    }
    if (M.how.under)
        nlc_polter::tingle_bang(M.at, M.soft, now);
    s_snd_bang.play(nullptr, c, 1.f, 1.f, Fvector2{4.f, 60.f});
    stones_sound(c, 1.f);
    Fvector to;
    to.sub(A->Position(), M.at);
    const float flat = _sqrt(to.x * to.x + to.z * to.z);
    const bool hit = flat < M.how.reach && to.y > -0.8f && to.y < 1.2f;
    nlc_polter::ring(c, 0.5f, 6.f, 0.13f, 0.1f);
    if (hit)
    {
        nlc_polter::lands(now);
        nlc_polter::shock(P, c, M.how.power);
    }
    if (nlc_polter::log_on())
        Msg("~ [polter] %s: a mine goes off, %.1f m from him%s", P->cName().c_str(), flat, hit ? ", hit" : "");
}

bool bolt_near(const SLaid& M)
{
    static xr_vector<CObject*> near_;
    near_.clear();
    Level().ObjectSpace.GetNearest(near_, knot(M), 0.6f, nullptr);
    return std::any_of(near_.begin(), near_.end(), [](CObject* O) {
        CBolt* B = smart_cast<CBolt*>(O);
        if (!B || B->H_Parent() || B->getDestroy())
            return false;
        Fvector v{};
        B->PHGetLinearVell(v);
        return v.square_magnitude() > 0.3f; // one that lies there already does nothing
    });
}

// It is laid: a flash, and a broken ring that flickers closes from the distance at which it goes off. Closed: armed
void tell(const SLaid& M, float now, float age, float eye, float& light, float& range)
{
    const float arm = std::max(M.how.arm, 0.3f);
    SNlcFx& fx = nlc_fx();
    static xr_vector<SNlcFxRibbon> list;
    list.clear();
    const CActor* A = Actor();
    if (age < 0.16f)
    {
        const float e = (1.f - age / 0.16f) * (A && A->Position().distance_to(M.at) < 1.2f ? 0.45f : 1.f); // right under him it would blind him
        light = 7.f * e;
        range = 7.f;
        const float s = 1.1f * e;
        for (u32 i = 0; i < 2; ++i)
            fx.sprites.push_back({Fvector{M.at.x, M.at.y + 0.16f, M.at.z}, s, s, 0.f, color_rgba_f(0.85f * e, 0.93f * e, e, 1.f), SNlcFxSprite::spark, 0, false});
        for (u32 i = 0; i < 4; ++i)
        {
            const float z = s_rnd.randF(PI_MUL_2);
            nlc_arcs::arc(list, s_rnd, thread_color, Fvector{M.at.x, M.at.y + 0.1f, M.at.z}, Fvector{M.at.x + 0.8f * _cos(z), M.at.y + 0.03f, M.at.z + 0.8f * _sin(z)}, 0.2f, std::max(0.03f, eye * 0.005f), e, 4, 1);
        }
    }
    if (age > 0.06f && age < arm + 0.15f)
    {
        constexpr u32 n = 44;
        const float u = std::clamp((age - 0.10f) / (arm - 0.10f), 0.f, 1.f), r = M.how.near_ + (0.26f - M.how.near_) * u;
        const float e = step(0.06f, 0.16f, age) * (1.f + 1.2f * step(0.7f, 1.f, u)) * step(arm + 0.15f, arm + 0.02f, age), width = std::max(0.03f, eye * 0.0045f);
        CRandom one(u32(now * 15.f) * 977u + M.owner + u32(M.since * 10.f)); // a new shape 15 times a second
        (void)one.randF();
        const float turn = now * 1.5f, own = float(u32(M.since * 10.f) % 63u);
        SNlcFxRibbon* R = nullptr;
        float first = 0.f;
        for (u32 z = 0; z <= n; ++z)
        {
            const float w = float(z % n) * PI_MUL_2 / float(n) + turn;
            float d = r * (1.f + 0.022f * one.randF(-1.7f, 1.7f));
            if (!z)
                first = d;
            else if (z == n)
                d = first;
            if (_sin(float(z) * 0.9f + own + age * 7.f) + _sin(float(z) * 0.37f - age * 11.f) < -0.75f) // a gap
            {
                R = nullptr;
                continue;
            }
            if (!R)
            {
                R = &list.emplace_back();
                R->arc = true;
                R->color.set(0.55f, 0.76f, 1.f, 1.f);
            }
            R->pts.push_back({Fvector{M.at.x + _cos(w) * d, M.at.y + 0.035f, M.at.z + _sin(w) * d}, width, float(z), std::min(1.1f * e * one.randF(0.4f, 1.3f), 1.f)});
        }
        light = std::max(light, 0.5f * e);
        range = std::max(range, 2.4f);
    }
    if (const float a = age - arm; a >= 0.f && a < 0.2f) // it is closed
    {
        const float e = 1.f - a / 0.2f, s = 0.8f * e;
        light = std::max(light, 2.2f * e);
        range = std::max(range, 3.5f);
        fx.sprites.push_back({knot(M), s, s, 0.f, color_rgba_f(0.8f * e, 0.9f * e, e, 1.f), SNlcFxSprite::spark, 0, false});
    }
    for (const SNlcFxRibbon& R : list)
        if (R.pts.size() > 1)
            fx.ribbon() = R;
}

// it turns over the ground; arming, the ring draws together and turns faster
void waits(SLaid& M, float now, float dt)
{
    CPoltergeist* P = smart_cast<CPoltergeist*>(Level().Objects.net_Find(M.owner));
    if (!P || !P->g_Alive())
    {
        drop(M, now, "its poltergeist is gone");
        return;
    }
    const bool told = M.how.tell;
    const float age = now - M.since, arm = told ? step(M.how.arm - 0.02f, M.how.arm + 0.2f, age) : step(M.how.arm - 0.35f, M.how.arm + 0.1f, age);
    float up = step(0.f, told ? 0.1f : 0.55f, age);
    if (told && age < 0.45f) // they jump out of the ground
        up *= 1.f + 1.71f * std::exp(-_sqr((age - 0.13f) / 0.1f));
    const float eye = M.at.distance_to(Device.vCameraPosition);
    M.turn += dt * (1.f + 4.2f * arm);
    for (SGrain& G : M.g)
    {
        const float a = G.a + M.turn, r = G.rad * (1.45f - 0.45f * arm) * (0.5f + 0.5f * up);
        G.p.set(M.at.x + _cos(a) * r, M.at.y + 0.02f + up * (0.17f + G.h + 0.018f * _sin(now * 2.3f + G.w)), M.at.z + _sin(a) * r);
        Fquaternion turn, was = G.q;
        turn.rotation(G.axis, G.spin * dt);
        G.q.mul(turn, was);
        G.q.normalize();
    }
    const Fcolor d = nlc_polter::dust_color(M.soft);
    if (told && !std::exchange(M.burst, true) && age < 0.3f)
    {
        const Fvector low{M.at.x, M.at.y + 0.06f, M.at.z};
        nlc_polter::grit(low, 46, 2.3f, 2.6f, {d.r * 1.5f, d.g * 1.5f, d.b * 1.5f, 1.f}, 0.8f, 0.022f);
        nlc_polter::sparks(low, 14, 3.f, 1.4f, thread_color, 0.35f);
        for (u32 z = 0; z < 4; ++z)
        {
            const float w = float(z) * PI_DIV_2 + s_rnd.randF(0.5f);
            nlc_polter::puff(Fvector{M.at.x + 0.22f * _cos(w), M.at.y + 0.08f, M.at.z + 0.22f * _sin(w)}, Fvector{0.5f * _cos(w), 0.5f, 0.5f * _sin(w)}, 0.4f, 0.95f, 1.1f, {d.r, d.g, d.b, 0.36f});
        }
    }
    if (!told && age < 0.4f && dt > 0.f && s_rnd.randF() < dt * 14.f)
        nlc_polter::puff(Fvector{M.at.x + s_rnd.randF(-0.2f, 0.2f), M.at.y + 0.05f, M.at.z + s_rnd.randF(-0.2f, 0.2f)}, Fvector{0.f, 0.25f, 0.f}, 0.15f, 0.4f, 0.7f, {d.r, d.g, d.b, 0.3f});
    if (eye < 40.f)
    {
        static xr_vector<SNlcFxRibbon> list;
        list.clear();
        const float k = told ? 0.30f * step(0.2f, 0.4f, age) + 0.95f * arm : up * (0.35f + 0.9f * arm), width = std::max(0.018f, eye * 0.0045f);
        for (u32 i = 0; i < pebbles && k > 0.02f; ++i)
        {
            CRandom one(i * 977u + u32(now * 11.f + float(i) * 0.37f) * 131u + M.owner); // a new shape 11 times a second
            (void)one.randF();
            if (one.randF() < 0.42f + 0.22f * k)
                nlc_arcs::arc(list, one, thread_color, M.g[i].p, M.g[(i + 1) % pebbles].p, 0.3f, width, std::min(1.5f * k * one.randF(0.5f, 1.2f), 1.f), 3, 0);
        }
        CRandom one(u32(now * 11.f) * 31u + M.owner);
        (void)one.randF();
        if (k > 0.6f && one.randF() < 0.5f)
        {
            const u32 i = u32(one.randI(int(pebbles)));
            nlc_arcs::arc(list, one, thread_color, M.g[i].p, M.g[(i + 3 + u32(one.randI(5))) % pebbles].p, 0.22f, width, std::min(1.4f * k, 1.f), 3, 0);
        }
        for (const SNlcFxRibbon& R : list)
            nlc_fx().ribbon() = R;
    }
    float flash_k = 0.f, range = 1.9f;
    if (told && eye < 45.f && age < M.how.arm + 0.3f)
        tell(M, now, age, eye, flash_k, range);
    if (nlc_polter::g_quality && eye < 25.f)
    {
        const float k = std::max(0.3f * std::min(up, 1.f) * (1.f + arm) * (0.85f + 0.15f * _sin(now * 9.f)), flash_k);
        nlc_polter::set_light(M.light, knot(M), range, Fvector{0.62f * k, 0.8f * k, k}, eye, false);
    }
    else
        nlc_polter::light_off(M.light);

    if (dt <= 0.f)
        return;
    if (up > 0.5f && bolt_near(M))
    {
        drop(M, now, "a bolt");
        return;
    }
    CActor* A = Actor();
    if (M.how.booked && age > M.how.arm + 0.15f + dt)
        unbook(M);
    if (age > M.how.stay)
        drop(M, now, "its time is over");
    else if (age >= M.how.arm && A && A->g_Alive() && !P->get_actor_ignore())
    {
        if (over(A->Position(), M.at, M.how.near_) && (M.how.booked || nlc_polter::lands_free(now, P->nlc_brain().params().gap)) &&
            free_static(knot(M), Fvector{A->Position().x, A->Position().y + 0.4f, A->Position().z}))
            bang(M, now, P, A);
    }
}

// true: the last of it is gone
bool lies(SLaid& M, float now, float dt)
{
    const float age = now - M.ends;
    for (SGrain& G : M.g)
    {
        if (G.spin > 0.05f)
        {
            Fquaternion turn, was = G.q;
            turn.rotation(G.axis, G.spin * dt);
            G.q.mul(turn, was);
            G.q.normalize();
        }
        G.v.y -= 9.8f * dt;
        if (const float flat = _sqrt(G.v.x * G.v.x + G.v.z * G.v.z) * dt; flat > G.way)
            G.v.x = G.v.z = 0.f;
        else
            G.way -= flat;
        G.p.mad(G.v, dt);
        if (G.p.y < M.at.y + G.r * 0.5f)
        {
            G.p.y = M.at.y + G.r * 0.5f;
            G.v.x *= 0.55f;
            G.v.z *= 0.55f;
            G.v.y = G.v.y < -0.6f ? G.v.y * -0.2f : 0.f;
            G.spin *= 0.6f;
        }
    }
    return age > 7.f;
}

// for the bullets of the next update
void mines_arm(float now)
{
    static xr_vector<CBulletManager::SNlcHeld> list;
    list.clear();
    for (const SLaid* M : s_mines)
        if (M->ends <= 0.f && M->how.shot && now - M->since > 0.1f)
            list.push_back({M->id, mine_holder, knot(*M), 0.31f, 0.6f, Device.dwTimeGlobal, nlc_polter::mine_part, Fvector{0.f, 1.f, 0.f}});
    if (!list.empty() || s_mines_held)
        CBulletManager::nlc_held_set(mine_holder, list);
    s_mines_held = !list.empty();
}

void mines_frame(float now, float dt)
{
    for (size_t i = s_mines.size(); i--;)
    {
        SLaid& M = *s_mines[i];
        const bool free_ = M.ends > 0.f;
        bool gone = false;
        if (free_)
            gone = lies(M, now, dt);
        else
            waits(M, now, dt);
        const float eye = M.at.distance_to(Device.vCameraPosition), age = M.ends > 0.f ? now - M.ends : 0.f;
        if (M.ends > 0.f)
        {
            const bool lit = M.bang && age < 0.16f && nlc_polter::g_quality && eye < 40.f;
            if (lit)
                nlc_polter::set_light(M.light, knot(M), 9.f, Fvector{0.8f, 0.9f, 1.f}.mul(5.f * (1.f - age / 0.16f)), eye);
            else
                nlc_polter::light_off(M.light);
        }
        if (gone)
        {
            xr_delete(M.model);
            nlc_polter::light_off(M.light);
            SLaid* L = &M;
            xr_delete(L);
            s_mines.erase(s_mines.begin() + i);
            continue;
        }
        if (eye > 45.f)
        {
            xr_delete(M.model);
            continue;
        }
        if (!M.model)
            M.model = xr_new<CShellModel>(M.at, M.soft);
        const float size = M.ends > 0.f ? 1.f - step(6.f, 7.f, age) : step(0.f, M.how.tell ? 0.08f : 0.25f, now - M.since);
        float far_ = 0.6f;
        for (u16 n = 0; n < pieces; ++n)
        {
            const SGrain& G = M.g[n];
            Fvector d;
            d.sub(G.p, M.at);
            far_ = std::max(far_, d.magnitude() + 0.2f);
            const Fvector half = M.model->half(n);
            M.model->put(n, d, G.q, size * G.r / std::max({half.x, half.y, half.z, 0.01f}));
        }
        M.model->nlc_no_shadow = nlc_polter::g_quality < 2 || eye > 12.f;
        M.model->moved(M.at, far_);
    }
}
} // namespace

//////////////////////////////////////////////////////////////////////////
bool nlc_polter::has_model(bool soft)
{
    static int there[2]{-1, -1};
    int& T = there[soft];
    if (T < 0)
    {
        string_path file;
        T = FS.exist(file, fsgame::game_meshes, shell_model[soft], ".ogf") ? 1 : 0;
        if (!T)
            Msg("! [polter] meshes\\%s.ogf is missing%s", shell_model[soft], soft ? ": concrete everywhere" : "");
    }
    return T > 0;
}
bool nlc_polter::soft_ground(const Fvector& p)
{
    float at;
    const int tri = floor_tri(Fvector{p.x, p.y + 0.2f, p.z}, 8.f, at);
    if (tri < 0)
        return false;
    const u16 id = u16(Level().ObjectSpace.GetStaticTris()[tri].material);
    const SGameMtl* M = id < GMLib.CountMaterial() ? GMLib.GetMaterialByIdx(id) : nullptr;
    return M && nlc_ground_kind_of(M->m_Name.c_str()) == eNlcGroundSoft;
}
Fcolor nlc_polter::dust_color(bool soft) { return soft ? Fcolor{0.25f, 0.2f, 0.14f, 1.f} : Fcolor{0.3f, 0.28f, 0.26f, 1.f}; }

bool nlc_polter::ground_under(const Fvector& from, float range, float& at) { return floor_tri(from, range, at) >= 0; }

void nlc_polter::rubble_add(u16 owner, bool soft, u16 bone, const Fvector& p, const Fquaternion& q, float scale, const SRubble& how)
{
    if (bone >= bones || how.life <= 0.f)
        return;
    const float now = Device.fTimeGlobal;
    SHeap* H = nullptr;
    for (SHeap* T : s_heaps)
        if (T->owner == owner && T->soft == soft && !T->a[bone].there && T->c.distance_to(p) < near_heap)
        {
            H = T;
            break;
        }
    if (!H)
    {
        H = xr_new<SHeap>();
        H->owner = owner;
        H->soft = soft;
        H->c = p;
        s_heaps.push_back(H);
    }
    SPiece& P = H->a[bone];
    P.there = true;
    P.since = now;
    P.goes = 0.f;
    P.life = how.life * (0.9f + 0.2f * float((bone * 7u) % 10u) / 10.f); // not all in one moment
    P.p = p;
    P.q = q;
    P.scale = scale;
    H->r = std::max(H->r, H->c.distance_to(p));
    H->changed = true;
    oldest_goes(owner, how.own, now);
    oldest_goes(u16(-1), how.all, now);
}
bool nlc_polter::rubble_take(u16 owner, bool soft, u16 bone, const Fvector& core, float reach, Fvector& p, Fquaternion& q, float& scale)
{
    if (bone >= bones)
        return false;
    SHeap* H = nullptr;
    float d = reach;
    for (SHeap* T : s_heaps)
        if (const SPiece& P = T->a[bone]; T->owner == owner && T->soft == soft && P.there && P.goes <= 0.f)
            if (const float t = P.p.distance_to(core); t < d && free_static(core, Fvector{P.p.x, P.p.y + 0.12f, P.p.z}))
            {
                d = t;
                H = T;
            }
    if (!H)
        return false;
    SPiece& P = H->a[bone];
    p = P.p;
    q = P.q;
    scale = P.scale;
    P.there = false;
    H->changed = true;
    return true;
}
u32 nlc_polter::rubble_count(u16 owner)
{
    u32 n = 0;
    for (const SHeap* H : s_heaps)
        if (H->owner == owner)
            n += u32(std::count_if(std::begin(H->a), std::end(H->a), [](const SPiece& P) { return P.there; }));
    return n;
}

bool nlc_polter::mine_lay(CPoltergeist* owner, const Fvector& at, const SMine& how)
{
    if (!has_model(false))
        return false;
    if (!s_snd_rise._handle())
    {
        LPCSTR s = owner->cNameSect().c_str();
        nlc_snd::create(s_snd_rise, s, "nlc_mine_sound_rise", "monsters\\poltergeist\\tele_get_0");
        s_snd_bang.load(s, "nlc_mine_sound_bang", "monsters\\poltergeist\\attack_hit_0");
    }
    SLaid* M = xr_new<SLaid>();
    M->owner = owner->ID();
    if (!++s_mine_id)
        ++s_mine_id;
    M->id = s_mine_id;
    M->soft = soft_ground(Fvector{at.x, at.y + 0.3f, at.z});
    M->how = how;
    M->at = at;
    M->since = Device.fTimeGlobal;
    for (u32 i = 0; i < pieces; ++i)
    {
        SGrain& G = M->g[i];
        const bool big = i < pebbles;
        G.r = big ? s_rnd.randF(0.048f, 0.08f) : s_rnd.randF(0.014f, 0.028f);
        G.a = float(i) * PI_MUL_2 / float(pebbles) + s_rnd.randF(-0.13f, 0.13f);
        G.rad = big ? s_rnd.randF(0.21f, 0.25f) : s_rnd.randF(0.13f, 0.33f);
        G.h = s_rnd.randF(-0.035f, 0.035f);
        G.w = s_rnd.randF(PI_MUL_2);
        G.axis = nlc_arcs::some_dir(s_rnd);
        G.spin = s_rnd.randF(0.4f, 1.6f);
        G.way = 0.f;
        G.v.set(0.f, 0.f, 0.f);
        Fvector way = nlc_arcs::some_dir(s_rnd);
        G.q.rotation(way, s_rnd.randF(PI));
        G.p = at;
    }
    s_mines.push_back(M);
    burnt_spot(at);
    M->rise.clone(s_snd_rise, st_Effect, SOUND_TYPE_WORLD);
    nlc_snd::starts(M->rise, nullptr, at, how.tell ? 1.f : 0.6f, std::clamp(0.9f / std::max(how.arm, 0.1f), 0.7f, 1.5f), Fvector2{3.f, 40.f}); // closed when it is armed
    if (how.tell)
        stones_sound(at, 0.6f);
    return true;
}
u32 nlc_polter::mine_count(u16 owner)
{
    return u32(std::count_if(s_mines.begin(), s_mines.end(), [owner](const SLaid* M) { return M->ends <= 0.f && !M->how.camp && (owner == u16(-1) || M->owner == owner); }));
}
bool nlc_polter::mine_near(const Fvector& p, float r)
{
    return std::any_of(s_mines.begin(), s_mines.end(), [&](const SLaid* M) { return M->ends <= 0.f && M->at.distance_to(p) < r; });
}
bool nlc_polter::mine_under_him(float now, SUnder& U)
{
    CActor* A = Actor();
    if (!A || !A->g_Alive() || A->Holder())
        return false;
    const SLaid* first = nullptr;
    for (const SLaid* M : s_mines)
        if (M->ends <= 0.f && M->how.under && over(A->Position(), M->at, M->how.near_) && (!first || M->since + M->how.arm < first->since + first->how.arm))
            first = M;
    if (!first)
        return false;
    U = {first->id, now - first->since, first->how.arm, first->at, first->soft};
    return true;
}
void nlc_polter::mine_shot(u16 id)
{
    for (SLaid* M : s_mines)
        if (M->id == id)
            drop(*M, Device.fTimeGlobal, "shot");
}
void nlc_polter::mines_drop(u16 owner, LPCSTR why)
{
    for (SLaid* M : s_mines)
        if (owner == u16(-1) || M->owner == owner)
            drop(*M, Device.fTimeGlobal, why);
}

void nlc_polter::ground_frame(float now, float dt)
{
    if (!s_heaps.empty())
        heaps_frame(now);
    if (!s_mines.empty())
        mines_frame(now, dt);
    mines_arm(now);
}
void nlc_polter::ground_clear()
{
    for (SHeap*& H : s_heaps)
    {
        xr_delete(H->model);
        xr_delete(H);
    }
    s_heaps.clear();
    for (SLaid*& M : s_mines)
    {
        xr_delete(M->model);
        light_off(M->light);
        xr_delete(M);
    }
    s_mines.clear();
    CBulletManager::nlc_held_set(mine_holder, {});
    s_mines_held = false;
    s_snd_rise.destroy();
    s_snd_bang.free();
}
