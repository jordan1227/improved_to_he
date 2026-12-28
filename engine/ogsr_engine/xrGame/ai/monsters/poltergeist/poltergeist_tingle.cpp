#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_tingle.h"
#include "poltergeist_ground.h"
#include "poltergeist_math.h"
#include "poltergeist_strike.h"
#include "../../../nlc_arcs.h"
#include "../../../Actor.h"
#include "../../../player_hud.h"
#include "../../../../Include/xrRender/Kinematics.h"
#include "../../../../xr_3da/bone.h"
#include "../../../../xr_3da/EnnumerateVertices.h"

using nlc_polter::step;

namespace
{
constexpr u32 parts = 4, spots_most = 520, chain_most = 7, sparks_most = 70, grit_most = 260;
constexpr float burst_time = 0.5f; // s
const Fcolor blue{0.45f, 0.62f, 1.f, 1.f};

struct SCfg
{
    bool ready{}, use{};
    float sparks{}, grit{};
    ref_sound tick;
} s_cfg;

struct SSpot
{
    Fvector p, n; // of the model at rest
    u16 bone;
};
struct SPart // of what is seen of him
{
    const IKinematics* model{};
    shared_str name;
    xr_vector<SSpot> spots;
    IKinematics* K{}; // this frame only
    Fmatrix X{};
} s_part[parts];
struct SSpark // it runs to and fro along a chain of spots
{
    u8 part;
    u32 n, seed;
    u16 at[chain_most];
    float whole, from, len, v; // m, m, m, m/s
    float born, life;
};
xr_vector<SSpark> s_sparks;
struct SGrit
{
    Fvector p, v;
    float born, life, size, rot;
    bool falls;
    Fcolor color;
};
xr_vector<SGrit> s_grit;
CRandom s_rnd{31};
u16 s_mine{}; // the one of the last frame, 0: none
float s_due{}, s_grit_due{}, s_next_tick{};
u32 s_jolt{}; // sparks that come at once
float s_bang{-100.f};
Fvector s_bang_at{};
ref_light s_light, s_bang_light;

void config()
{
    if (std::exchange(s_cfg.ready, true))
        return;
    constexpr LPCSTR sect = "m_poltergeist_e";
    s_cfg.use = READ_IF_EXISTS(pSettings, r_bool, sect, "nlc_mine_sparks", true);
    s_cfg.sparks = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_mine_sparks_k", 1.f), 0.f, 3.f);
    s_cfg.grit = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_mine_grit_k", 1.f), 0.f, 2.f);
    s_cfg.tick.create(READ_IF_EXISTS(pSettings, r_string, sect, "nlc_mine_sound_sparks", "anomaly\\nlc_electra\\tick"), st_Effect, SOUND_TYPE_WORLD);
}

struct STri
{
    Fvector c, n;
    float area, far_; // m to the joint of this bone
    u16 bone;
};
struct SGather final : SEnumVerticesCallback
{
    xr_vector<STri>& out;
    Fvector joint{}, v[3]{};
    u16 bone{};
    u32 i{};
    explicit SGather(xr_vector<STri>& o) : out(o) {}
    void operator()(const Fvector& p) override
    {
        v[i++] = p;
        if (i < 3)
            return;
        i = 0;
        STri T;
        T.c.add(v[0], v[1]).add(v[2]).div(3.f);
        Fvector a, b;
        a.sub(v[1], v[0]);
        b.sub(v[2], v[0]);
        T.n.crossproduct(a, b);
        T.area = T.n.magnitude() * 0.5f;
        if (T.area < 1e-9f)
            return;
        T.n.div(2.f * T.area);
        T.bone = bone;
        T.far_ = T.c.distance_to(joint);
        out.push_back(T);
    }
};

// places all over the model, more where it is large. Once for each model he holds
void find_spots(SPart& P)
{
    P.spots.clear();
    static xr_vector<STri> all;
    all.clear();
    SGather G(all);
    for (u16 b = 0; b < P.K->LL_BoneCount(); ++b)
    {
        G.bone = b;
        G.i = 0;
        G.joint = Fmatrix().invert(P.K->LL_GetData(b).m2b_transform).c;
        P.K->EnumBoneVertices(G, b);
    }
    // a face between two joints is there for both: the nearer one moves it
    std::sort(all.begin(), all.end(), [](const STri& a, const STri& b) {
        return a.c.x != b.c.x ? a.c.x < b.c.x : a.c.y != b.c.y ? a.c.y < b.c.y : a.c.z != b.c.z ? a.c.z < b.c.z : a.far_ < b.far_;
    });
    all.erase(std::unique(all.begin(), all.end(), [](const STri& a, const STri& b) { return a.c.x == b.c.x && a.c.y == b.c.y && a.c.z == b.c.z; }), all.end());
    if (all.empty())
        return;
    float sum = 0.f, out = 0.f;
    Fvector mid{};
    for (const STri& T : all)
    {
        sum += T.area;
        mid.mad(T.c, T.area);
    }
    mid.div(sum);
    for (const STri& T : all)
        out += Fvector().sub(T.c, mid).dotproduct(T.n) * T.area;
    const float side = out < 0.f ? -1.f : 1.f;
    const float every = sum / float(spots_most);
    float next = every * s_rnd.randF(), done = 0.f;
    for (const STri& T : all)
    {
        done += T.area;
        if (done < next)
            continue;
        P.spots.push_back({T.c, Fvector().mul(T.n, side), T.bone});
        next = std::max(next + every, done); // one for each face at most
    }
}

bool parts_now()
{
    bool any = false, looked = false;
    for (u32 i = 0; i < parts; ++i)
    {
        SPart& P = s_part[i];
        P.K = nullptr;
        shared_str name;
        IKinematics* K{};
        if (!g_player_hud || !g_player_hud->nlc_part(i, K, P.X, name))
            continue;
        if (P.model != K || P.name != name)
        {
            if (std::exchange(looked, true)) // one model a frame, the others in the next ones
                continue;
            P.model = K;
            P.name = name;
            P.K = K;
            find_spots(P);
            s_sparks.erase(std::remove_if(s_sparks.begin(), s_sparks.end(), [i](const SSpark& S) { return S.part == i; }), s_sparks.end());
        }
        P.K = K;
        any = any || P.spots.size() > 20;
    }
    return any;
}

// from the camera
void place(const SPart& P, const SSpot& S, Fvector& p, Fvector& n)
{
    Fmatrix M;
    M.mul_43(P.X, P.K->LL_GetTransform_R(S.bone));
    M.transform_tiny(p, S.p);
    M.transform_dir(n, S.n);
}
bool seen(const Fvector& p, const Fvector& n)
{
    const float z = p.dotproduct(Device.vCameraDirection);
    return z > 0.08f && _abs(p.dotproduct(Device.vCameraRight)) * Device.mProject_hud._11 < z && _abs(p.dotproduct(Device.vCameraTop)) * Device.mProject_hud._22 < z && n.dotproduct(p) < 0.f;
}

void spark_new(float now, bool jolt)
{
    if (s_sparks.size() >= sparks_most)
        return;
    u32 many = 0;
    for (const SPart& P : s_part)
        many += P.K && P.spots.size() > 20 ? u32(P.spots.size()) : 0;
    if (!many)
        return;
    SSpark S{};
    const SPart* P = nullptr;
    bool found = false;
    for (u32 i = 0; i < 24 && !found; ++i)
    {
        u32 k = u32(s_rnd.randI(int(many)));
        for (u32 j = 0; j < parts; ++j)
        {
            const u32 n = s_part[j].K && s_part[j].spots.size() > 20 ? u32(s_part[j].spots.size()) : 0;
            if (k >= n)
            {
                k -= n;
                continue;
            }
            P = &s_part[j];
            S.part = u8(j);
            S.at[0] = u16(k);
            Fvector p, n_;
            if (P->K->LL_GetBoneVisible(P->spots[k].bone))
            {
                place(*P, P->spots[k], p, n_);
                found = seen(p, n_);
            }
            break;
        }
    }
    if (!found)
        return;
    S.n = 1;
    Fvector way = nlc_arcs::some_dir(s_rnd);
    while (S.n < chain_most) // the next one more or less straight on
    {
        const SSpot& A = P->spots[S.at[S.n - 1]];
        float best = 0.f;
        u32 to = u32(-1);
        for (u32 i = 0; i < P->spots.size(); ++i)
        {
            const SSpot& B = P->spots[i];
            if (!P->K->LL_GetBoneVisible(B.bone)) // a scope that is not on it
                continue;
            Fvector d;
            d.sub(B.p, A.p);
            const float l = d.magnitude();
            if (l < 0.006f || l > 0.045f || A.n.dotproduct(B.n) < -0.2f)
                continue;
            const float k = (d.dotproduct(way) / l - (S.n > 1 ? 0.2f : -1.f)) * (1.f - l * 14.f);
            if (k > best)
            {
                best = k;
                to = i;
            }
        }
        if (to == u32(-1))
            break;
        Fvector d;
        d.sub(P->spots[to].p, A.p);
        const float l = d.magnitude();
        S.whole += l;
        way.mul(0.4f).mad(d, 0.6f / l).normalize_safe();
        S.at[S.n++] = u16(to);
    }
    if (S.n < 2)
        return;
    S.len = std::min(s_rnd.randF(0.012f, 0.032f), S.whole * 0.8f);
    S.from = s_rnd.randF(0.f, S.whole - S.len);
    S.v = (s_rnd.randF() < 0.5f ? -1.f : 1.f) * s_rnd.randF(0.02f, 0.06f) * (jolt ? 1.8f : 1.f);
    S.born = now;
    S.life = s_rnd.randF(0.16f, 0.34f);
    S.seed = u32(s_rnd.randI(1 << 20));
    s_sparks.push_back(S);
}

void sparks_draw(float now)
{
    SNlcFx& fx = nlc_fx();
    for (const SSpark& S : s_sparks)
    {
        const SPart& P = s_part[S.part];
        if (!P.K || std::any_of(S.at, S.at + S.n, [&P](u16 i) { return !P.K->LL_GetBoneVisible(P.spots[i].bone); }))
            continue;
        Fvector p[chain_most], n[chain_most];
        float m[chain_most]{};
        for (u32 i = 0; i < S.n; ++i)
        {
            place(P, P.spots[S.at[i]], p[i], n[i]);
            if (i)
                m[i] = m[i - 1] + p[i].distance_to(p[i - 1]);
        }
        const float a = now - S.born, u = a / S.life, room = std::max(m[S.n - 1] - S.len, 0.001f);
        float from = fmodf(S.from + S.v * a, 2.f * room);
        if (from < 0.f)
            from += 2.f * room;
        if (from > room)
            from = 2.f * room - from;
        CRandom one(S.seed + u32(a * 24.f) * 7919u); // a new shape 24 times a second
        (void)one.randF();
        const float k = std::min(a / 0.012f + 0.3f, 1.f) * step(1.f, 0.55f, u) * one.randF(0.7f, 1.f);
        if (k < 0.02f)
            continue;
        SNlcFxRibbon& R = fx.ribbon_hud();
        R.color = blue;
        const u32 steps = std::clamp(u32(S.len / 0.0025f), 4u, 14u);
        u32 j = 0;
        for (u32 i = 0; i <= steps; ++i)
        {
            const float s = std::min(from + S.len * float(i) / float(steps), m[S.n - 1]);
            while (j + 2 < S.n && m[j + 1] < s)
                ++j;
            const float t = std::clamp((s - m[j]) / std::max(m[j + 1] - m[j], 1e-5f), 0.f, 1.f);
            Fvector q, out;
            q.lerp(p[j], p[j + 1], t);
            out.lerp(n[j], n[j + 1], t).normalize_safe();
            q.mad(out, 0.003f).mad(nlc_arcs::some_dir(one), i && i < steps ? one.randF(0.0004f, 0.0018f) : 0.f);
            R.pts.push_back({q, std::max(q.magnitude() * 0.0058f, 0.0008f), s, k * one.randF(0.75f, 1.f)});
        }
    }
}

void grit_new(const Fvector& ground, bool soft, float now, bool thrown)
{
    if (s_grit.size() >= grit_most)
        return;
    const float a = s_rnd.randF(PI_MUL_2), r = _sqrt(s_rnd.randF(0.06f, 1.2f)), pale = s_rnd.randF(1.1f, 2.2f);
    const Fcolor d = nlc_polter::dust_color(soft);
    SGrit G;
    G.p.set(ground.x + _cos(a) * r, ground.y + 0.03f, ground.z + _sin(a) * r);
    G.v.set(s_rnd.randF(-0.2f, 0.2f), thrown ? s_rnd.randF(2.5f, 7.5f) : s_rnd.randF(1.3f, 3.1f), s_rnd.randF(-0.2f, 0.2f));
    G.born = now;
    G.life = s_rnd.randF(0.55f, 1.f);
    G.size = s_rnd.randF(0.006f, 0.017f);
    G.rot = s_rnd.randF(PI_MUL_2);
    G.falls = thrown;
    G.color = {std::min(d.r * pale, 1.f), std::min(d.g * pale, 1.f), std::min(d.b * pale, 1.f), 1.f};
    s_grit.push_back(G);
}

void grit_frame(float now, float dt)
{
    s_grit.erase(std::remove_if(s_grit.begin(), s_grit.end(), [now](const SGrit& G) { return now < G.born || now - G.born >= G.life; }), s_grit.end());
    for (SGrit& G : s_grit)
    {
        G.falls = G.falls || !s_mine;
        G.v.y -= (G.falls ? 9.8f : 0.6f) * dt;
        G.p.mad(G.v, dt);
        const float a = (now - G.born) / G.life, eye = G.p.distance_to(Device.vCameraPosition), k = std::min(a * 8.f, 1.f) * std::min((1.f - a) * 4.f, 1.f) * std::clamp((eye - 0.22f) / 0.25f, 0.f, 1.f);
        const float size = std::max(G.size, eye * 0.003f);
        if (k > 0.01f)
            nlc_fx().sprites.push_back({G.p, size, size, G.rot + a * 5.f, color_rgba_f(G.color.r, G.color.g, G.color.b, k), SNlcFxSprite::grit, 0, false});
    }
}

// out of the ground under him, up to his chest
void burst_draw(float now)
{
    const float a = now - s_bang;
    if (a < 0.f || a >= burst_time)
    {
        nlc_polter::light_off(s_bang_light);
        return;
    }
    const float e = std::exp(-8.f * a), eye = s_bang_at.distance_to(Device.vCameraPosition), up = step(0.f, 0.1f, a);
    static xr_vector<SNlcFxRibbon> list;
    list.clear();
    CRandom shape(u32(a * 24.f) * 977u + u32(s_bang * 10.f));
    (void)shape.randF();
    for (u32 j = 0; j < 15; ++j)
    {
        CRandom one(j * 7919u + u32(s_bang * 10.f)); // it keeps its place, only its kinks change
        (void)one.randF();
        const float w = PI_MUL_2 * (float(j) + one.randF()) / 15.f, r = one.randF(0.28f, 0.70f), high = one.randF(0.55f, 1.35f) * (0.45f + 0.55f * up), k = std::min(2.f * e * one.randF(0.6f, 1.2f), 1.f);
        const Fvector from{s_bang_at.x + _cos(w) * r, s_bang_at.y + 0.02f, s_bang_at.z + _sin(w) * r};
        const Fvector to{s_bang_at.x + _cos(w + 0.25f) * r * 1.7f, s_bang_at.y + high, s_bang_at.z + _sin(w + 0.25f) * r * 1.7f};
        nlc_arcs::arc(list, shape, blue, from, to, 0.28f, std::max(0.02f, eye * 0.006f), k, 5, j & 1);
    }
    SNlcFx& fx = nlc_fx();
    for (const SNlcFxRibbon& R : list)
        fx.ribbon() = R;
    if (nlc_polter::g_quality && eye < 40.f)
        nlc_polter::set_light(s_bang_light, Fvector{s_bang_at.x, s_bang_at.y + 0.6f, s_bang_at.z}, 6.f, Fvector{0.6f, 0.78f, 1.f}.mul(4.f * e), eye, false);
    else
        nlc_polter::light_off(s_bang_light);
}
} // namespace

void nlc_polter::tingle_bang(const Fvector& at, bool soft, float now)
{
    config();
    if (!s_cfg.use)
        return;
    s_bang = now;
    s_bang_at = at;
    for (SGrit& G : s_grit)
    {
        G.falls = true;
        G.v.y = s_rnd.randF(2.5f, 7.5f);
    }
    for (u32 i = 0; i < u32(45.f * s_cfg.grit); ++i)
        grit_new(at, soft, now, true);
}

void nlc_polter::tingle_frame(float now, float dt)
{
    if (now < s_bang) // the time has jumped
        s_bang = -100.f;
    SUnder U;
    const bool on = mine_under_him(now, U) && (config(), s_cfg.use);
    float l = 0.f;
    if (on)
    {
        const float x = std::min(U.age / std::max(U.arm, 0.1f), 1.f);
        l = std::min(0.5f + 0.5f * std::pow(x, 1.2f) + 0.35f * std::exp(-5.f * U.age), 1.f) * step(0.f, 0.05f, U.age);
        if (s_mine != U.id)
        {
            s_mine = U.id;
            s_jolt = u32(22.f * s_cfg.sparks);
            s_next_tick = now;
            s_due = s_grit_due = 0.f;
        }
        if (now >= s_next_tick || s_next_tick > now + 1.f)
        {
            s_next_tick = now + 0.20f - 0.15f * x;
            Fvector p{U.at.x, U.at.y + 0.3f, U.at.z};
            float vol = 0.55f + 0.4f * x, freq = 0.95f + 0.95f * x;
            Fvector2 range{4.f, 25.f};
            if (s_cfg.tick._handle())
                s_cfg.tick.play_no_feedback(nullptr, 0, 0.f, &p, &vol, &freq, &range);
        }
    }
    else
    {
        s_mine = 0; // he is off it: at once
        s_jolt = 0;
        s_sparks.clear();
    }

    s_sparks.erase(std::remove_if(s_sparks.begin(), s_sparks.end(), [now](const SSpark& S) { return now < S.born || now - S.born >= S.life; }), s_sparks.end());
    if (on && parts_now())
    {
        if (dt > 0.f)
        {
            for (float n = 22.f * dt / 0.12f + s_rnd.randF(); n >= 1.f && s_jolt; n -= 1.f, --s_jolt)
                spark_new(now, true);
            for (s_due = std::min(s_due + dt * (6.f + 88.f * std::pow(l, 1.5f)) * s_cfg.sparks, 12.f); s_due >= 1.f; s_due -= 1.f)
                spark_new(now, false);
        }
        sparks_draw(now);
    }
    // they light the gloves
    if (on && !s_sparks.empty() && g_quality)
    {
        const float k = 1.1f * l * (0.7f + 0.3f * _sin(now * 53.f) * _sin(now * 31.f));
        set_light(s_light, Fvector().mad(Device.vCameraPosition, Device.vCameraDirection, 0.30f).mad(Device.vCameraTop, 0.03f), 1.1f, Fvector{0.45f * k, 0.6f * k, k}, 0.3f, false);
    }
    else
        light_off(s_light);

    if (on && dt > 0.f)
        for (s_grit_due = std::min(s_grit_due + dt * 190.f * l * s_cfg.grit, 14.f); s_grit_due >= 1.f; s_grit_due -= 1.f)
            grit_new(U.at, U.soft, now, false);
    if (!s_grit.empty())
        grit_frame(now, dt);
    burst_draw(now);
}

bool nlc_polter::hand_parts() { return parts_now() && (s_part[0].K || s_part[1].K); }

bool nlc_polter::hand_at(u8 part, u16 spot, Fvector& p, Fvector& n)
{
    if (part > 1 || !s_part[part].K || spot >= s_part[part].spots.size() || !s_part[part].K->LL_GetBoneVisible(s_part[part].spots[spot].bone))
        return false;
    place(s_part[part], s_part[part].spots[spot], p, n);
    return seen(p, n);
}

bool nlc_polter::hand_some(CRandom& rnd, u8& part, u16& spot)
{
    for (u32 i = 0; i < 40; ++i)
    {
        part = u8(rnd.randI(2));
        const SPart& P = s_part[part];
        if (!P.K || P.spots.empty())
            continue;
        spot = u16(rnd.randI(int(P.spots.size())));
        const LPCSTR bone = P.K->LL_BoneName(P.spots[spot].bone);
        Fvector p, n;
        if ((i < 30 && !(bone && (strstr(bone, "forearm") || strstr(bone, "upperarm")))) || !hand_at(part, spot, p, n))
            continue;
        return true;
    }
    return false;
}

u16 nlc_polter::hand_near(CRandom& rnd, u8 part, u16 spot, float r)
{
    if (part > 1 || spot >= s_part[part].spots.size())
        return spot;
    const xr_vector<SSpot>& all = s_part[part].spots;
    for (u32 i = 0; i < 30; ++i)
        if (const u16 k = u16(rnd.randI(int(all.size()))); all[k].p.distance_to(all[spot].p) < r)
            return k;
    return spot;
}

void nlc_polter::tingle_command(int n)
{
    config();
    s_cfg.use = n >= 0 ? !!n : !s_cfg.use;
    Msg("~ [polter] sparks on your hands over a mine: %s", s_cfg.use ? "on" : "off");
}

void nlc_polter::tingle_clear()
{
    s_sparks.clear();
    s_grit.clear();
    for (SPart& P : s_part)
        P = SPart{};
    s_mine = 0;
    s_jolt = 0;
    s_bang = -100.f;
    light_off(s_light);
    light_off(s_bang_light);
    s_cfg.tick.destroy();
    s_cfg.ready = false;
}
