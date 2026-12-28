#include "stdafx.h"
#include "poltergeist_dust.h"
#include "poltergeist_fx.h"
#include "poltergeist_ground.h"
#include "poltergeist_math.h"
#include "poltergeist_strike.h"
#include "../../../Actor.h"
#include "../../../PhysicsShell.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../nlc_arcs.h"

namespace
{
constexpr float box = 9.f, half = box * 0.5f; // m: the grains repeat in it, so they stay where they are while he walks through them
constexpr float cell = 0.5f;
constexpr int cells = 18;
static_assert(cell * float(cells) == box);
constexpr float hangs = 0.42f, rises = 0.25f, crackles = 0.16f; // s
const Fcolor blue{0.45f, 0.65f, 1.f, 1.f};

struct SCfg
{
    bool ready{};
    u32 grains{};
    float light{}, things{}, push{};
    bool big{}; // larger grains, from the knees to the chest
    float glow{}, haze{}; // share of them that glow; thin veils over the ground
} s_cfg;

struct SGrain
{
    float x, z, top, size, late, own, turn, spin; // top: how high it rises, m
    int chain; // -1: alone
    bool pebble, glows;
    float up, y, v; // 0 .. 1, m over the ground, m/s
    int ix, iz; // which copy of the box it is in
    Fcolor color;
};
struct SGround
{
    int ix{-100000}, iz{}, level{};
    bool there{};
    float y{};
    Fvector n{0.f, 1.f, 0.f};
};

xr_vector<SGrain> s_grains;
SGround s_ground[cells][cells];
CRandom s_rnd{23};
enum : u8
{
    eRise,
    eHang,
    eFall
} s_state{eRise};
float s_since{}, s_quick_until{}, s_next_thing{}, s_next_look{};
bool s_active{}, s_soft{};
float s_haze{};
xr_vector<SNlcFxRibbon> s_arc;
Fvector s_arc_at{};
float s_arc_since{-100.f};
ref_light s_light;
xr_vector<u16> s_things;

void grains_make()
{
    if (!s_cfg.ready)
    {
        s_cfg.ready = true;
        constexpr LPCSTR sect = "m_poltergeist_e";
        s_cfg.grains = u32(std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_dust", 2600.f), 0.f, 3500.f));
        s_cfg.light = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_dust_light", 3.5f);
        s_cfg.things = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_things", 8.f);
        s_cfg.push = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_things_push", 0.7f);
        s_cfg.big = READ_IF_EXISTS(pSettings, r_bool, sect, "nlc_sense_dust_big", true);
        s_cfg.glow = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_dust_glow", 0.065f), 0.f, 0.3f);
        s_cfg.haze = std::clamp(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_dust_haze", 0.5f), 0.f, 1.f);
    }
    if (s_grains.size() == s_cfg.grains)
        return;
    s_grains.assign(s_cfg.grains, {});
    for (SGrain& G : s_grains)
    {
        const float kind = s_rnd.randF();
        G.pebble = kind > 0.87f;
        G.x = s_rnd.randF(0.f, box);
        G.z = s_rnd.randF(0.f, box);
        G.top = std::clamp(-0.26f * (std::log(s_rnd.randF(0.001f, 1.f)) + std::log(s_rnd.randF(0.001f, 1.f))), 0.04f, 1.5f) * (G.pebble ? 0.6f : 1.f);
        G.size = G.pebble ? s_rnd.randF(0.006f, 0.0135f) : s_rnd.randF(0.0018f, 0.005f);
        G.glows = false;
        if (s_cfg.big)
        {
            G.pebble = kind > 0.80f;
            G.top = std::clamp(0.18f - 0.26f * (std::log(s_rnd.randF(0.001f, 1.f)) + std::log(s_rnd.randF(0.001f, 1.f)) + std::log(s_rnd.randF(0.001f, 1.f))), 0.10f, 1.25f);
            G.size = G.pebble ? s_rnd.randF(0.007f, 0.0165f) : s_rnd.randF(0.0028f, 0.0068f);
        }
        G.late = s_rnd.randF(0.f, 0.8f);
        G.own = s_rnd.randF();
        G.turn = s_rnd.randF(0.f, PI_MUL_2);
        G.spin = s_rnd.randF(-2.f, 2.f);
        G.chain = -1;
        G.color.set(0.6f, 0.6f, 0.6f, 1.f).mul_rgb(s_rnd.randF(0.7f, 1.45f));
    }
    // some of them stand in rows, like filings along a field
    int chain = 0;
    for (size_t i = 0; i + 18 < s_grains.size() * 45 / 100; ++chain)
    {
        const u32 n = 9 + u32(s_rnd.randI(9));
        const float step_ = s_rnd.randF(0.013f, 0.021f), from = 0.03f + (s_rnd.randF() < 0.5f ? s_rnd.randF(0.f, 0.22f) : 0.f), x = s_grains[i].x, z = s_grains[i].z, late = s_grains[i].late;
        for (u32 j = 0; j < n; ++j, ++i)
        {
            SGrain& G = s_grains[i];
            G.x = std::clamp(x + s_rnd.randF(-0.009f, 0.009f), 0.f, box - 0.001f);
            G.z = std::clamp(z + s_rnd.randF(-0.009f, 0.009f), 0.f, box - 0.001f);
            G.top = from + float(j) * step_;
            G.size = s_cfg.big ? s_rnd.randF(0.0028f, 0.0060f) : s_rnd.randF(0.0018f, 0.0045f);
            G.pebble = false;
            G.late = late;
            G.chain = chain;
        }
    }
    for (SGrain& G : s_grains)
        if (s_cfg.glow > 0.f && s_rnd.randF() < s_cfg.glow)
        {
            G.glows = true;
            G.pebble = false;
            G.size = s_rnd.randF(0.0060f, 0.0125f);
        }
}

// the ground under a place, asked once for each half metre
const SGround* ground(float x, float z, float feet, int& rays)
{
    const int ix = int(std::floor(x / cell)), iz = int(std::floor(z / cell)), level = int(std::floor(feet / 1.5f + 0.5f));
    SGround& C = s_ground[((ix % cells) + cells) % cells][((iz % cells) + cells) % cells];
    if (C.ix != ix || C.iz != iz || C.level != level)
    {
        if (rays <= 0)
            return C.ix == ix && C.iz == iz && C.there ? &C : nullptr; // the same place, asked from another height: good enough for a few frames
        --rays;
        C.ix = ix;
        C.iz = iz;
        C.level = level;
        const Fvector from{(float(ix) + 0.5f) * cell, feet + 1.1f, (float(iz) + 0.5f) * cell};
        collide::rq_result R;
        C.there = Level().ObjectSpace.RayPick(from, Fvector{0.f, -1.f, 0.f}, 3.f, collide::rqtStatic, R, nullptr) && !R.O && R.element >= 0;
        if (C.there)
        {
            const CDB::TRI& T = Level().ObjectSpace.GetStaticTris()[R.element];
            const Fvector* V = Level().ObjectSpace.GetStaticVerts();
            C.y = from.y - R.range;
            C.n.mknormal(V[T.verts[0]], V[T.verts[1]], V[T.verts[2]]);
            if (C.n.y < 0.f)
                C.n.invert();
            if (C.n.y < 0.5f)
                C.n.set(0.f, 1.f, 0.f);
        }
    }
    return C.there ? &C : nullptr;
}
float height(const SGround& C, float x, float z)
{
    const float dx = x - (float(C.ix) + 0.5f) * cell, dz = z - (float(C.iz) + 0.5f) * cell;
    return C.y - (C.n.x * dx + C.n.z * dz) / C.n.y;
}

// through the hanging dust, from grain to grain, beside what he looks at
void discharge(const Fvector& eye, const xr_vector<Fvector>& hanging)
{
    s_arc.clear();
    Fvector sum{};
    float n = 0.f;
    const float width = 0.012f;
    Fvector right, ahead = Device.vCameraDirection;
    ahead.y = 0.f;
    ahead.normalize_safe();
    right.set(ahead.z, 0.f, -ahead.x);
    const float side = s_rnd.randF() < 0.5f ? -1.f : 1.f;
    struct
    {
        float a0, r0, a1, r1, k;
    } const ways[]{{0.75f, 1.9f, -0.10f, 2.5f, 1.f}, {-0.10f, 2.5f, -0.45f, 2.9f, 0.6f}, {0.45f, 2.1f, 0.25f, 3.1f, 0.45f}, {0.15f, 2.3f, 0.35f, 1.8f, 0.4f}};
    for (const auto& W : ways)
    {
        const auto place = [&](float a, float r) { return Fvector().mad(eye, ahead, r * _cos(a * side)).mad(right, r * _sin(a * side)); };
        const Fvector a = place(W.a0, W.r0), b = place(W.a1, W.r1);
        xr_vector<Fvector> p;
        for (u32 i = 0; i <= 5; ++i)
        {
            Fvector want;
            want.lerp(a, b, float(i) / 5.f);
            want.y = eye.y - 1.05f + 0.25f * _sin(float(i) * 1.9f + W.a0 * 9.f);
            const Fvector* best = nullptr;
            float d = _sqr(0.45f);
            for (const Fvector& h : hanging)
                if (const float t = h.distance_to_sqr(want); t < d && h.distance_to_xz_sqr(eye) > _sqr(1.1f)) // never at him
                {
                    d = t;
                    best = &h;
                }
            if (best && (p.empty() || p.back().distance_to(*best) > 0.05f))
                p.push_back(*best);
        }
        for (size_t i = 0; i + 1 < p.size(); ++i)
            nlc_arcs::arc(s_arc, s_rnd, blue, p[i], p[i + 1], 0.35f, width, W.k, 3, i % 2);
        for (const Fvector& q : p)
        {
            sum.add(q);
            n += 1.f;
        }
    }
    if (n > 0.f)
        s_arc_at.mul(sum, 1.f / n);
    else
        s_arc_at = Fvector().mad(eye, ahead, 2.f).add(Fvector{0.f, -1.f, 0.f});
}

void tremble(const Fvector& at, float level, float now)
{
    if (s_cfg.things <= 0.f || now < s_next_thing)
        return;
    s_next_thing = now + s_rnd.randF(0.12f, 0.5f) / std::max(level, 0.3f);
    if (now >= s_next_look || now < s_next_look - 5.f)
    {
        s_next_look = now + 1.5f;
        static xr_vector<CObject*> near_;
        near_.clear();
        Level().ObjectSpace.GetNearest(near_, at, s_cfg.things, nullptr);
        s_things.clear();
        for (CObject* O : near_)
            if (nlc_polter::loose(O) && smart_cast<CPhysicsShellHolder*>(O)->PPhysicsShell()->getMass() < 25.f)
                s_things.push_back(O->ID());
        while (s_things.size() > 6) // a few at a time
        {
            s_things[size_t(s_rnd.randI(int(s_things.size())))] = s_things.back();
            s_things.pop_back();
        }
    }
    if (s_things.empty())
        return;
    CObject* O = Level().Objects.net_Find(s_things[size_t(s_rnd.randI(int(s_things.size())))]);
    if (!O || !nlc_polter::loose(O))
        return;
    CPhysicsShell* P = smart_cast<CPhysicsShellHolder*>(O)->PPhysicsShell();
    Fvector d = nlc_arcs::some_dir(s_rnd);
    d.y = _abs(d.y) + 0.8f;
    P->Enable();
    P->applyImpulse(d.normalize(), s_cfg.push * s_rnd.randF(0.5f, 1.f) * P->getMass());
}
} // namespace

void nlc_polter::dust_notice(float now)
{
    if (s_state != eRise)
        return;
    grains_make();
    float up = 0.f;
    for (const SGrain& G : s_grains)
        up += G.up;
    s_quick_until = up < 0.35f * float(s_grains.size()) ? now + rises : now; // out of nothing: first it has to be in the air
    s_state = eHang;
    s_since = s_quick_until;
    if (!s_active && Actor())
        s_soft = soft_ground(Actor()->Position());
    s_active = true;
}

bool nlc_polter::dust_seen() { return s_active || s_arc_since > Device.fTimeGlobal - crackles; }

bool nlc_polter::dust_frame(float now, float dt, float level)
{
    CActor* A = Actor();
    if (!A)
        return false;
    bool now_it_does = false;
    level = std::pow(std::clamp(level, 0.f, 1.f), 1.15f);
    if (level > 0.01f && !s_active)
    {
        s_active = true;
        grains_make();
        s_soft = soft_ground(A->Position());
    }
    if (s_active && now < s_since - 5.f) // the time has jumped
        s_state = eRise;

    if (s_state == eHang && now >= s_since + hangs)
    {
        s_state = eFall;
        s_since = now;
        now_it_does = true;
    }
    else if (s_state == eFall && now >= s_since + 1.f)
    {
        s_state = eRise;
        for (SGrain& G : s_grains)
            G.up = G.y = G.v = 0.f;
    }
    if (s_active && s_state == eRise && level > 0.45f && dt > 0.f)
        tremble(A->Position(), level, now);

    if (s_active)
    {
        const Fvector at = A->Position(), eye = Device.vCameraPosition;
        const Fcolor tint = dust_color(s_soft);
        const float px = 1.25f / std::max(Device.mProject._22 * 0.5f * float(Device.dwHeight), 1.f); // m a metre away that are a bit more than one point of the picture
        int rays = 30;
        static xr_vector<Fvector> hanging;
        hanging.clear();
        bool any = level > 0.01f || s_state != eRise;
        const bool quick = s_state == eHang && now < s_quick_until;
        // thin veils that creep over the ground, at the same places as the grains
        s_haze += ((s_state == eRise ? level : 0.f) - s_haze) * (1.f - std::exp(-dt * 1.5f));
        if (s_cfg.haze > 0.f && s_haze > 0.02f)
            for (u32 i = 0; i < 16; ++i)
            {
                CRandom one(i * 7919u + 11u);
                (void)one.randF();
                const float x0 = one.randF() * box + 0.10f * now * (one.randF() - 0.5f), z0 = one.randF() * box + 0.10f * now * (one.randF() - 0.5f), own = one.randF();
                const float x = x0 + box * std::floor((at.x - x0) / box + 0.5f), z = z0 + box * std::floor((at.z - z0) / box + 0.5f), d = _sqrt(_sqr(x - eye.x) + _sqr(z - eye.z));
                const float k = 0.20f * s_cfg.haze * s_haze * step(half, half - 1.4f, d) * step(0.7f, 1.8f, d) * (0.7f + 0.3f * _sin(now * 0.7f + own * 20.f));
                if (k < 0.004f)
                    continue;
                if (const SGround* C = ground(x, z, at.y, rays))
                {
                    const float s = 1.5f + 0.8f * own;
                    nlc_fx().sprites.push_back({Fvector{x, height(*C, x, z) + 0.22f + 0.15f * own, z}, s, 0.55f * s, 0.f, color_rgba_f(std::min(tint.r * 1.2f, 1.f), std::min(tint.g * 1.2f, 1.f), std::min(tint.b * 1.2f, 1.f), k),
                        SNlcFxSprite::smoke, 0, own < 0.5f});
                }
            }
        for (SGrain& G : s_grains)
        {
            const int ix = int(std::floor((at.x - G.x) / box + 0.5f)), iz = int(std::floor((at.z - G.z) / box + 0.5f));
            if (ix != G.ix || iz != G.iz) // the other side of the box: a new place
            {
                G.ix = ix;
                G.iz = iz;
                G.up = G.y = G.v = 0.f;
            }
            if (s_state == eRise || quick)
            {
                const float to = std::clamp(((quick ? 0.8f : level) - G.late * 0.55f) / 0.45f, 0.f, 1.f), rate = quick ? 11.f : (to > G.up ? 0.95f : 1.5f) + G.own;
                G.up += (to - G.up) * (1.f - std::exp(-dt * rate));
                G.y = G.top * G.up;
            }
            else if (s_state == eFall && G.y > 0.f)
            {
                G.v -= 19.6f * dt;
                G.y = std::max(G.y + G.v * dt, 0.f);
            }
            if (G.y < 0.006f)
                continue;
            any = true;
            const float sway = (G.chain < 0 ? 0.035f : 0.012f) * G.up, wx = G.x + float(ix) * box, wz = G.z + float(iz) * box;
            Fvector p{wx + sway * _sin(now * 0.9f + G.turn + G.top * 3.f), 0.f, wz + sway * _cos(now * 0.8f + G.turn * 1.7f)};
            const float dx = p.x - eye.x, dz = p.z - eye.z, d2 = dx * dx + dz * dz;
            if (d2 > half * half || (d2 > 1.f && dx * Device.vCameraDirection.x + dz * Device.vCameraDirection.z < -0.3f)) // behind him
                continue;
            const SGround* C = ground(wx, wz, at.y, rays);
            if (!C)
                continue;
            p.y = height(*C, wx, wz) + 0.012f + G.y + (s_state == eRise ? 0.02f * G.up * _sin(now * 1.7f + G.turn * 3.f) : 0.f);
            if (now_it_does)
                hanging.push_back(p);
            const float dist = std::max(p.distance_to(eye), 0.2f), want = 2.4f * G.size, least = px * dist, size = std::max(want, least);
            const float k = std::clamp(want / least, 0.3f, 1.f) * step(0.004f, 0.03f, G.y) * step(half, half - 1.2f, _sqrt(d2)) * step(0.35f, 0.7f, dist);
            if (k < 0.03f)
                continue;
            float light = 0.85f + 0.25f * _sin(now * 3.f * (1.f + G.own) + G.turn * 5.f);
            if (G.glows)
            {
                // each flares up now and then, the better it senses him the more of them; all of them while they hang
                float g;
                if (s_state == eHang && !quick)
                    g = 0.80f + 0.35f * G.own;
                else if (s_state == eFall)
                    g = std::exp(-9.f * (now - s_since));
                else
                {
                    const float u = now * (0.55f + 0.6f * G.own) + G.turn, ph = u - std::floor(u);
                    g = step(0.75f * G.own, 0.75f * G.own + 0.2f, quick ? 0.8f : level) * (0.16f + 0.90f * step(0.f, 0.16f, ph) * step(0.75f, 0.22f, ph));
                }
                g = std::min(g * std::max(G.up, s_state == eFall ? 1.f : 0.f) * std::min(1.5f * k, 1.f), 1.f);
                light *= 0.55f; // a dark rim, so that it is seen by day too
                if (g > 0.03f)
                {
                    const float core = std::max(3.5f * G.size, 3.f * least), halo = std::max(12.f * G.size, 7.f * least);
                    nlc_fx().sprites.push_back({p, core, core, 0.f, color_rgba_f(0.72f * g, 0.86f * g, g, 1.f), SNlcFxSprite::spark, 0, false});
                    nlc_fx().sprites.push_back({p, halo, halo, 0.f, color_rgba_f(0.12f * g, 0.17f * g, 0.30f * g, 1.f), SNlcFxSprite::spark, 0, false});
                }
            }
            nlc_fx().sprites.push_back({p, size, s_state == eFall ? size - G.v * 0.012f : size, s_state == eFall ? 0.f : G.turn + G.spin * now,
                color_rgba_f(std::min(tint.r * 2.f * G.color.r * light, 1.f), std::min(tint.g * 2.f * G.color.g * light, 1.f), std::min(tint.b * 2.f * G.color.b * light, 1.f), k), SNlcFxSprite::grit, 0,
                G.own < 0.5f});
        }
        if (now_it_does)
        {
            discharge(eye, hanging);
            s_arc_since = now;
            for (u32 i = 0; i < 12; ++i) // it raises a little dust where it lands
            {
                const float a = s_rnd.randF(0.f, PI_MUL_2), r = s_rnd.randF(0.8f, 3.2f);
                if (const SGround* C = ground(at.x + _cos(a) * r, at.z + _sin(a) * r, at.y, rays))
                    puff(Fvector{at.x + _cos(a) * r, height(*C, at.x + _cos(a) * r, at.z + _sin(a) * r) + 0.1f, at.z + _sin(a) * r}, Fvector{0.f, 0.15f, 0.f}, 0.4f, 1.1f, 1.6f, {tint.r, tint.g, tint.b, 0.14f});
            }
        }
        if (!any)
        {
            float left = 0.f;
            for (const SGrain& G : s_grains)
                left = std::max(left, G.up);
            s_active = left > 0.02f;
        }
    }

    const float a = now - s_arc_since;
    if (a >= 0.f && a < crackles)
    {
        const float k = std::min((a < 0.05f ? 1.f : std::exp(-(a - 0.05f) * 16.f)) * (0.75f + 0.25f * _sin(a * 190.f)), 1.f);
        SNlcFx& fx = nlc_fx();
        for (const SNlcFxRibbon& R : s_arc)
        {
            SNlcFxRibbon& O = fx.ribbon();
            O = R;
            for (SNlcFxPoint& P : O.pts)
            {
                P.k *= k;
                P.r = std::max(P.r, P.p.distance_to(Device.vCameraPosition) * 0.0045f);
            }
        }
        const float low = g_quality ? 1.f : 0.6f; // the same on every quality: set_light() makes the others weaker there
        if (s_cfg.light > 0.f)
            set_light(s_light, s_arc_at, s_cfg.light / low, Fvector{blue.r * 3.2f * k / low, blue.g * 3.2f * k / low, blue.b * 3.2f * k / low}, s_arc_at.distance_to(Device.vCameraPosition), false);
    }
    else if (s_light)
        light_off(s_light);
    return now_it_does;
}

void nlc_polter::dust_clear()
{
    s_active = false;
    s_haze = 0.f;
    s_state = eRise;
    s_arc.clear();
    s_arc_since = -100.f;
    s_things.clear();
    s_next_thing = s_next_look = 0.f;
    for (SGrain& G : s_grains)
        G.up = G.y = G.v = 0.f;
    for (auto& row : s_ground)
        for (SGround& C : row)
            C.ix = -100000;
    s_light = nullptr;
}
