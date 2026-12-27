#include "stdafx.h"
#include "NlcTendrils.h"
#include "NlcGreedy.h"
#include "../xr_3da/nlc_tendrils.h"
#include "../xr_3da/GameMtlLib.h"
#include "Level.h"
#include "CustomZone.h"

// ------------------------------------------------------------------------------------------------ config

void SNlcTendrilCfg::load(CInifile& ini, LPCSTR section)
{
    const SNlcTendrilCfg def;
    auto num = [&](LPCSTR key, float to, float lo, float hi) { return std::clamp(READ_IF_EXISTS((&ini), r_float, section, key, to), lo, hi); };
    count = int(num("count", float(def.count), 1.f, 16.f));
    length = num("length", def.length, 0.3f, 2.6f); // the longest is 1.2 x as long; the ground is known for 3.2 m
    hole = num("hole", def.hole, 0.03f, 0.6f);
    thick = num("thick", def.thick, 0.003f, 0.08f);
    dead = num("dead", def.dead, 0.f, 3.f);
    full = num("full", def.full, 1.f, 35.f);
    gone = num("gone", def.gone, full + 0.5f, 40.f);
    glass = num("glass", def.glass, 0.f, 1.f);
    speed = num("speed", def.speed, 0.f, 4.f);
    restless = num("restless", def.restless, 0.f, 2.f);
    const LPCSTR said = READ_IF_EXISTS((&ini), r_string, section, "still", "hybrid");
    string32 how;
    strncpy_s(how, said ? said : "hybrid", _TRUNCATE);
    _strlwr_s(how);
    rest = !xr_strcmp(how, "hybrid") ? 2 : CInifile::IsBOOL(how) ? 1 : 0;
    dark = READ_IF_EXISTS((&ini), r_fvector3, section, "color_dark", def.dark);
    light = READ_IF_EXISTS((&ini), r_fvector3, section, "color_light", def.light);
    gloss = num("gloss", def.gloss, 0.f, 1.f);
    glow = num("glow", def.glow, 0.f, 5.f);
    glow_color = READ_IF_EXISTS((&ini), r_fvector3, section, "glow_color", def.glow_color);
    arms = int(num("arms", float(def.arms), 0.f, 6.f));
    reach = num("reach", def.reach, 1.f, 9.f);
    notice = num("notice", def.notice, 0.1f, 5.f);
    drag = num("drag", def.drag, 0.f, 6.f);
    weight = num("weight", def.weight, 1.f, 500.f);
    squeeze = num("squeeze", def.squeeze, 0.f, 1.f);
    mouse = num("mouse", def.mouse, 1.f, 10.f);
    regrow = num("regrow", def.regrow, 0.f, 60.f);
    pause = num("pause", def.pause, 0.f, 60.f);
    numb = num("numb", def.numb, 0.f, 60.f);
    choose = num("choose", def.choose, 0.f, 120.f);
    tough = num("tough", def.tough, 0.1f, 20.f);
    mobs = int(num("mobs", float(def.mobs), 0.f, 3.f));
    bite = num("bite", def.bite, 0.f, 0.9f);
    odds = int(num("odds", float(def.odds), 1.f, 3.f));
    lose = num("lose", def.lose, 0.f, 10.f);
    bolts = READ_IF_EXISTS((&ini), r_bool, section, "bolts", def.bolts);
    pieces = num("pieces", def.pieces, 3.f, 3600.f);
    bodies = READ_IF_EXISTS((&ini), r_bool, section, "bodies", def.bodies);
    body_time = num("body_time", def.body_time, 2.f, 120.f);
    meal = num("meal", def.meal, 0.f, 20.f);
    ++version;
}

static xr_map<xr_string, SNlcTendrilCfg>& nlc_tendril_cfgs()
{
    static xr_map<xr_string, SNlcTendrilCfg> all;
    return all;
}

const SNlcTendrilCfg* nlc_tendril_cfg(LPCSTR section)
{
    if (!section || !*section)
        return nullptr;
    auto& all = nlc_tendril_cfgs();
    if (const auto it = all.find(section); it != all.end())
        return &it->second;
    if (!pSettings->section_exist(section))
    {
        Msg("! [tendrils] there is no section [%s] in misc\\nlc_greedy.ltx", section);
        return nullptr;
    }
    SNlcTendrilCfg& C = all[section]; // stays where it is, the zones keep the address
    C.load(*pSettings, section);
    return &C;
}

int nlc_tendrils_reload()
{
    string_path name;
    FS.update_path(name, "$game_config$", "misc\\nlc_greedy.ltx");
    if (!FS.exist(name))
    {
        Msg("! [tendrils] %s is missing", name);
        return 0;
    }
    CInifile ini(name, TRUE, TRUE, FALSE);
    int n = 0;
    for (const auto& [section, lines] : ini.sections())
        if (strstr(section.c_str(), "nlc_greedy_") == section.c_str())
        {
            nlc_tendril_cfgs()[section.c_str()].load(ini, section.c_str());
            ++n;
        }
    nlc_greedy_sounds_reload(ini);
    return n;
}

static LPCSTR nlc_name(u16 id)
{
    const CObject* O = Level().Objects.net_Find(id);
    return O ? O->cName().c_str() : "?";
}

// ------------------------------------------------------------------------------------------------ the ground

static float smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// the next thing of the level that is no foliage: where, and its normal towards the ray
static bool nlc_cast(Fvector from, const Fvector& dir, float reach, Fvector& at, Fvector& normal)
{
    float done = 0.f;
    for (u32 i = 0; i < 6 && done < reach; ++i)
    {
        collide::rq_result rq;
        if (!Level().ObjectSpace.RayPick(from, dir, reach - done, collide::rqtStatic, rq, nullptr) || rq.O || rq.element < 0)
            return false;
        const CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + rq.element;
        const SGameMtl* mtl = GMLib.GetMaterialByIdx(T->material);
        if (!mtl || !mtl->Flags.test(SGameMtl::flPassable))
        {
            const Fvector* V = Level().ObjectSpace.GetStaticVerts();
            at.mad(from, dir, rq.range);
            normal.mknormal(V[T->verts[0]], V[T->verts[1]], V[T->verts[2]]);
            if (normal.dotproduct(dir) > 0.f)
                normal.invert();
            return normal.square_magnitude() > 0.5f;
        }
        done += rq.range + 0.02f;
        from.mad(dir, rq.range + 0.02f);
    }
    return false;
}

// a direction that lay in the plane of the normal a, turned into the plane of b
static void nlc_turn(Fvector& d, const Fvector& a, const Fvector& b)
{
    Fvector axis, t;
    axis.crossproduct(a, b);
    const float c = a.dotproduct(b);
    if (c > -0.98f)
    {
        t.crossproduct(axis, d);
        const float k = axis.dotproduct(d) / (1.f + c);
        d.mul(c).add(t).mad(axis, k);
    }
    d.mad(b, -d.dotproduct(b));
    if (d.square_magnitude() > 0.0001f)
        d.normalize();
}

void CNlcTendrils::begin(const Fmatrix& ground)
{
    m_version = m_cfg.version;
    m_ground = ground;
    m_dirs.resize(DIRS);
    m_chains.clear(); // no old turns on new ground
    m_chains.resize(m_cfg.count);
    m_measured = 0;
    m_moving = false;
    ++m_made;
    m_settled = m_try = 0;
    m_loosened = 0;
    m_loose.clear();
    nlc_tendrils_remove(m_id);
    CRandom rnd(s32(m_id) * 7919 + 13);
    m_time = rnd.randF(0.f, 200.f);
    for (int i = 0; i < m_cfg.count; ++i)
    {
        SChain& C = m_chains[i];
        C.th = PI_MUL_2 * float(i) / float(m_cfg.count) + rnd.randF(-0.13f, 0.13f);
        C.var = rnd.randF(0.78f, 1.2f);
        for (float& q : C.q)
            q = rnd.randF(0.f, PI_MUL_2);
        for (int k = 0; k < NODES; ++k)
        {
            C.p[k] = m_ground.c;
            C.v[k].set(0.f, 0.f, 0.f);
        }
    }
}

void CNlcTendrils::measure(int dir)
{
    SDir& D = m_dirs[dir];
    const float a = PI_MUL_2 * float(dir) / float(DIRS);
    Fvector d, n = m_ground.j, p, hp, hn;
    d.mul(m_ground.i, _cos(a)).mad(m_ground.k, _sin(a));
    p.mad(m_ground.c, d, m_cfg.hole * 1.05f);
    if (nlc_cast(Fvector{}.mad(p, n, 0.35f), Fvector{}.invert(n), 0.8f, hp, hn) && hn.dotproduct(n) > 0.5f)
    {
        p = hp;
        nlc_turn(d, n, hn);
        n = hn;
    }
    D.at[0] = {p, n};
    int i = 1;
    for (; i < STEPS; ++i)
    {
        const Fvector q = Fvector{}.mad(p, n, 0.10f);
        Fvector q2 = Fvector{}.mad(q, d, STEP);
        const Fvector down = Fvector{}.invert(n);
        if (nlc_cast(q, d, STEP + 0.04f, hp, hn)) // a wall, a step, a crate: up it goes
        {
            const float left = std::max(STEP - hp.distance_to(q), 0.f);
            nlc_turn(d, n, hn);
            if (left > 0.02f)
            {
                Fvector hp2, hn2;
                if (nlc_cast(Fvector{}.mad(hp, d, left).mad(hn, 0.06f), Fvector{}.invert(hn), 0.16f, hp2, hn2) && hn2.dotproduct(hn) > 0.7f)
                    hp = hp2;
            }
        }
        else if (nlc_cast(q2, down, 0.32f, hp, hn))
            nlc_turn(d, n, hn);
        else if (nlc_cast(q2.mad(n, -0.24f), Fvector{}.invert(d), STEP + 0.08f, hp, hn)) // over an edge and down
            nlc_turn(d, n, hn);
        else
            break;
        if (hn.y < -0.35f) // no ceilings
            break;
        p = hp;
        n = hn;
        D.at[i] = {p, n};
    }
    D.reach = float(i - 1) * STEP;
    for (; i < STEPS; ++i)
        D.at[i] = {p, n};
}

CNlcTendrils::SPoint CNlcTendrils::fold(float x, float z) const
{
    const float far_ = _sqrt(x * x + z * z), from = m_cfg.hole * 1.05f;
    float a = far_ > 0.0001f ? atan2f(z, x) / PI_MUL_2 : 0.f;
    a = (a - floorf(a)) * float(DIRS);
    const int ia = int(a) % DIRS, ib = (ia + 1) % DIRS;
    const float fa = a - floorf(a);

    const float s = std::clamp((far_ - from) / STEP, 0.f, float(STEPS - 1) - 0.001f);
    const int is = int(s);
    const float fs = s - float(is);
    auto along = [&](const SDir& D) {
        SPoint P;
        P.p.lerp(D.at[is].p, D.at[is + 1].p, fs);
        P.n.lerp(D.at[is].n, D.at[is + 1].n, fs);
        return P;
    };
    SPoint A = along(m_dirs[ia]);
    const SPoint B = along(m_dirs[ib]);
    // one of them goes up a crate and the other past it: nothing lies between them
    if (A.p.distance_to(B.p) < 0.12f + 3.f * PI_MUL_2 / float(DIRS) * far_)
    {
        A.p.lerp(Fvector(A.p), B.p, fa);
        A.n.lerp(Fvector(A.n), B.n, fa);
    }
    else if (fa > 0.5f)
        A = B;
    if (far_ < from) // the hole has drawn together
        A.p.lerp(m_ground.c, Fvector(A.p), far_ / from);
    if (A.n.square_magnitude() > 0.0001f)
        A.n.normalize();
    else
        A.n = m_ground.j;
    return A;
}

// ------------------------------------------------------------------------------------------------ movement

float CNlcTendrils::radius(const SChain& C, float L, float u) const
{
    const float r = m_cfg.thick * (0.3f + 0.7f * std::min(L / 0.8f, 1.f));
    const float lump = C.bulge >= 0.f ? 0.85f * expf(-(u - C.bulge) * (u - C.bulge) / (0.055f * 0.055f)) : 0.f;
    return (r * C.fat * powf(1.f - u, 0.62f) * (1.f - 0.15f * u) + 0.0018f) * (1.f + 0.16f * _sin(u * 23.f - 2.2f * m_time + C.q[4]) * (1.f - u)) * (1.f + lump);
}

// where the chain wants to lie now
void CNlcTendrils::aim(SChain& C, float L, float R, Fvector* to)
{
    struct SAt
    {
        Fvector p;
        SPoint on;
        float air, s, x, z;
    } P[PATH + 2];
    const float c = _cos(C.th), si = _sin(C.th);
    static constexpr float RATE[4] = {0.23f, 0.55f, 0.95f, 0.8f};
    float ph[4];
    for (int k = 0; k < 4; ++k)
        ph[k] = m_cfg.rest ? C.phase[k] : RATE[k] * m_time;
    Fvector out;
    out.mul(m_ground.i, c).mad(m_ground.k, si);
    const SPoint mid{m_ground.c, m_ground.j};
    P[0].p.mad(m_ground.c, out, R * 0.72f).mad(m_ground.j, -0.12f);
    P[1].p.mad(m_ground.c, out, R * 0.9f).mad(m_ground.j, -0.045f);
    P[0].on = P[1].on = mid;
    P[0].air = P[1].air = 0.f;
    P[0].x = P[1].x = c * R;
    P[0].z = P[1].z = si * R;

    float x = c * R * 1.05f, z = si * R * 1.05f;
    const float ds = L / float(PATH - 1), k = 1.f / m_cfg.length, lift = smooth(0.f, 1.f, _sin(ph[3] + C.q[3])) * 0.10f * std::min(L, 1.f);
    float turn = 0.f; // where the ground jumps ( up a crate beside a way past it ) it goes round
    for (int i = 0; i < PATH; ++i)
    {
        const float s = ds * float(i), u = float(i) / float(PATH - 1), w = m_cfg.restless * std::min(s / 0.5f, 1.f);
        const float f = C.th + w * (0.22f * _sin(ph[0] + C.q[0]) + 0.8f * _sin(4.f * s * k - ph[1] + C.q[1]) +
                                    (0.42f + 0.5f * u * u * u) * _sin(8.96f * s * k - ph[2] + C.q[2]));
        SAt& A = P[i + 2];
        if (i)
        {
            float best = flt_max, x1 = x, z1 = z, turn1 = turn;
            // what it did last frame comes first, a little less of it if that goes: it never swings from one side to the other without need
            const float had = C.turn[i], less = had > 0.f ? std::max(had - m_dt * 0.35f, 0.f) : std::min(had + m_dt * 0.35f, 0.f);
            for (const float more : {less, had, had + 0.12f, had - 0.12f, had + 0.45f, had - 0.45f, had + 0.9f, had - 0.9f, had + 1.5f, had - 1.5f})
            {
                const float g = f + turn + more, x2 = x + _cos(g) * ds, z2 = z + _sin(g) * ds;
                const SPoint q = fold(x2, z2);
                const float far_ = q.p.distance_to(P[i + 1].on.p);
                if (far_ >= best)
                    continue;
                best = far_;
                A.on = q;
                x1 = x2;
                z1 = z2;
                turn1 = turn + more;
                if (far_ < ds * 1.7f + 0.03f)
                    break;
            }
            x = x1;
            z = z1;
            C.turn[i] = std::clamp(turn1 - turn, -2.4f, 2.4f);
            turn = turn1;
        }
        else
            A.on = fold(x, z);
        A.air = 1.f;
        A.x = x;
        A.z = z;
        A.p.mad(A.on.p, A.on.n, radius(C, L, u) * 0.8f + 0.003f + lift * smooth(0.8f, 1.f, u)); // now and then a tip feels about
    }
    for (int i = 2; i < PATH + 1; ++i) // over an edge it bulges out, the straight way would lead through the corner
    {
        SAt &A = P[i], &B = P[i + 1];
        Fvector d;
        d.sub(B.on.p, A.on.p);
        const float below = std::min(-d.dotproduct(A.on.n), d.dotproduct(B.on.n));
        if (below > 0.004f && A.on.n.dotproduct(B.on.n) < 0.8f)
        {
            const float out_ = std::min(below * 0.7f, 0.05f);
            A.p.mad(A.on.n, out_);
            B.p.mad(B.on.n, out_);
        }
    }
    P[0].s = 0.f;
    for (int i = 1; i < PATH + 2; ++i)
        P[i].s = P[i - 1].s + P[i].p.distance_to(P[i - 1].p);
    int j = 0;
    for (int i = 0; i < NODES; ++i)
    {
        const float s = P[PATH + 1].s * float(i) / float(NODES - 1);
        while (j < PATH && P[j + 1].s < s)
            ++j;
        const SAt &A = P[j], &B = P[j + 1];
        const float f = std::clamp((s - A.s) / std::max(B.s - A.s, 0.0001f), 0.f, 1.f);
        to[i].lerp(A.p, B.p, f);
        C.x[i] = A.x + (B.x - A.x) * f;
        C.z[i] = A.z + (B.z - A.z) * f;
        C.on[i].p.lerp(A.on.p, B.on.p, f);
        C.on[i].n.lerp(A.on.n, B.on.n, f);
        if (C.on[i].n.square_magnitude() > 0.0001f)
            C.on[i].n.normalize();
        else
            C.on[i].n = m_ground.j;
        C.air[i] = B.air > 0.f && A.air > 0.f ? 1.f : 0.f;
    }
}

// ------------------------------------------------------------------------------------------------ arms

// from the hole over the ground ( what lies between lifts it ) and in a coil from C.lo up to C.hi
void CNlcTendrils::aim_arm(SChain& C, float R, Fvector* to)
{
    constexpr int WAY = 14, COIL = 14, ALL = 2 + WAY + COIL;
    struct SAt
    {
        Fvector p, on;
        float air, s;
    } P[ALL];
    Fvector out, u, v;
    out.mul(m_ground.i, _cos(C.th)).mad(m_ground.k, _sin(C.th));
    P[0].p.mad(m_ground.c, out, R * 0.72f).mad(m_ground.j, -0.12f);
    P[1].p.mad(m_ground.c, out, R * 0.9f).mad(m_ground.j, -0.045f);
    P[0].on = P[1].on = m_ground.c;
    P[0].air = P[1].air = 0.f;
    const Fvector A = Fvector{}.mad(m_ground.c, out, R * 1.1f).mad(m_ground.j, m_cfg.thick * 0.9f);
    u.set(A.x - C.lo.x, 0.f, A.z - C.lo.z);
    const float dist = u.magnitude();
    if (dist > 0.01f)
        u.div(dist);
    else
        u.set(1.f, 0.f, 0.f);
    v.set(u.z, 0.f, -u.x);
    Fvector axis, cu = u, cv = v; // the coil lies across what it holds, a leg that stands or a limb on the ground
    axis.sub(C.hi, C.lo);
    if (const float l = axis.magnitude(); l > 0.01f)
    {
        axis.div(l);
        cu.mad(u, axis, -u.dotproduct(axis));
        if (cu.magnitude() < 0.2f)
            cu.mad(v, axis, -v.dotproduct(axis));
        cu.normalize();
        cv.crossproduct(axis, cu);
    }
    const Fvector B = Fvector{}.mad(C.lo, cu, C.coil);
    const float slack = 0.5f - 0.38f * C.hold, top = std::max(A.y, B.y) + 0.7f, turn = C.q[2] > PI ? 1.f : -1.f;
    float ground[WAY];
    for (int i = 0; i < WAY; ++i)
    {
        const float f = float(i) / float(WAY - 1);
        SAt& W = P[i + 2];
        W.p.lerp(A, B, f).mad(v, _sin(f * PI) * _sin(f * 5.5f + C.q[1] - 1.4f * m_time) * (0.05f + 0.22f * slack) * std::min(dist, 2.f));
        W.p.y += 0.3f * _sin(powf(f, 1.5f) * PI) * (1.f - C.hold) * std::min(dist * 0.5f, 1.f);
        Fvector hp, hn;
        ground[i] = nlc_cast({W.p.x, top, W.p.z}, Fvector{0.f, -1.f, 0.f}, 2.5f, hp, hn) ? hp.y : std::min(A.y, B.y) - 1.f;
        W.air = 1.f;
    }
    for (int i = 0; i < WAY; ++i)
    {
        SAt& W = P[i + 2];
        float y = ground[i];
        if (i && i + 1 < WAY) // taut over an edge, not through it
            y = std::max(y, (ground[i - 1] + ground[i + 1]) * 0.5f);
        W.on.set(W.p.x, y, W.p.z);
        W.p.y = std::max(W.p.y, y + m_cfg.thick * 0.8f + 0.003f);
    }
    for (int i = 0; i < COIL; ++i)
    {
        const float f = float(i + 1) / float(COIL), a = turn * f * 1.6f * PI_MUL_2;
        SAt& W = P[2 + WAY + i];
        W.p.lerp(C.lo, C.hi, f).mad(cu, _cos(a) * C.coil).mad(cv, _sin(a) * C.coil);
        W.on.set(W.p.x, std::min(ground[WAY - 1], W.p.y), W.p.z);
        W.air = 1.f;
    }
    P[0].s = 0.f;
    for (int i = 1; i < ALL; ++i)
        P[i].s = P[i - 1].s + P[i].p.distance_to(P[i - 1].p);
    const float all = P[ALL - 1].s, way = P[1 + WAY].s;
    C.far_ = std::min(C.far_ + m_dt * 7.f * C.quick, all);
    C.hold = std::clamp(C.hold + (C.far_ >= all - 0.01f || C.hold > 0.f ? m_dt * 4.f * C.quick : 0.f), 0.f, 1.f);
    if (C.hold > 0.f)
        C.far_ = all;
    C.L = std::max(C.far_, 0.8f);
    int j = 0;
    for (int i = 0; i < NODES; ++i)
    {
        const float even = C.far_ * float(i) / float(NODES - 1);
        const float round = i <= GRASP ? way * float(i) / float(GRASP) : way + (all - way) * float(i - GRASP) / float(NODES - 1 - GRASP);
        const float s = even + (round - even) * C.hold;
        while (j < ALL - 2 && P[j + 1].s < s)
            ++j;
        const SAt &X = P[j], &Y = P[j + 1];
        const float f = std::clamp((s - X.s) / std::max(Y.s - X.s, 0.0001f), 0.f, 1.f);
        to[i].lerp(X.p, Y.p, f);
        C.on[i].p.lerp(X.on, Y.on, f);
        C.on[i].n.set(0.f, 1.f, 0.f);
        C.air[i] = X.air > 0.f && Y.air > 0.f ? 1.f : 0.f;
    }
}

int CNlcTendrils::pick(const Fvector& at) const
{
    Fvector d;
    d.sub(at, m_ground.c);
    const float a = atan2f(d.dotproduct(m_ground.k), d.dotproduct(m_ground.i));
    int best = -1;
    float least = flt_max;
    for (int i = 0; i < int(m_chains.size()); ++i)
    {
        const SChain& C = m_chains[i];
        if (C.arm || C.size < 0.5f || C.L < 0.06f)
            continue;
        const float off = _abs(atan2f(_sin(C.th - a), _cos(C.th - a))) - (C.alert ? 10.f : 0.f); // the one that has turned solid goes first
        if (off < least)
        {
            least = off;
            best = i;
        }
    }
    return best;
}

void CNlcTendrils::arm(int i, const Fvector& lo, const Fvector& hi, float coil, float quick)
{
    SChain& C = m_chains[i];
    if (!C.arm)
    {
        C.arm = true;
        C.far_ = C.L;
        C.hold = C.hurry = 0.f;
        C.lies = false;
    }
    C.lo = lo;
    C.hi = hi;
    C.coil = coil;
    C.quick = quick;
}

void CNlcTendrils::free(int i)
{
    SChain& C = m_chains[i];
    C.alert = false;
    if (!C.arm)
        return;
    C.arm = false;
    C.hold = C.wound = 0.f;
    C.hurry = 1.f;
    C.size = std::min(C.size, 0.6f);
}

void CNlcTendrils::cut(int i, int node)
{
    SChain& C = m_chains[i];
    if (!C.arm)
        return;
    node = std::clamp(node, 5, NODES - 5);
    if (m_loose.size() >= 24)
        m_loose.erase(m_loose.begin());
    SLoose& O = m_loose.emplace_back();
    O.age = 0.f;
    O.rests = false;
    O.seed = C.q[5];
    O.hot = C.hot;
    for (int k = 0; k < SLoose::N; ++k)
    {
        const float s = float(node) + float(NODES - 1 - node) * float(k) / float(SLoose::N - 1);
        const int j = std::min(int(s), NODES - 2);
        O.p[k].lerp(C.p[j], C.p[j + 1], s - float(j));
        O.v[k].set(_sin(C.q[0] + float(k)) * 0.5f, 0.4f, _cos(C.q[1] + float(k)) * 0.5f);
        O.r[k] = radius(C, C.L, s / float(NODES - 1));
    }
    O.seg = 0.f;
    for (int k = 0; k + 1 < SLoose::N; ++k)
        O.seg += O.p[k].distance_to(O.p[k + 1]) / float(SLoose::N - 1);

    Fvector stub[NODES];
    for (int k = 0; k < NODES; ++k)
    {
        const float s = float(node) * float(k) / float(NODES - 1);
        const int j = std::min(int(s), NODES - 2);
        stub[k].lerp(C.p[j], C.p[j + 1], s - float(j));
    }
    for (int k = 0; k < NODES; ++k)
    {
        C.p[k] = stub[k];
        C.v[k].set(0.f, 0.f, 0.f);
    }
    free(i);
    C.size = 0.15f;
    C.bulge = -1.f;
}

void CNlcTendrils::notch(int i, int node, float power)
{
    SChain& C = m_chains[i];
    if (C.wound <= 0.f)
        C.cut_at = std::clamp(node, 5, NODES - 5);
    C.wound += power;
}

void CNlcTendrils::strike(const Fvector& pos, const Fvector& dir, const xr_vector<Fvector>& sweep, float range, xr_vector<SHit>& hits) const
{
    for (int c = 0; c < int(m_chains.size()); ++c)
    {
        const SChain& C = m_chains[c];
        if (!C.arm || C.far_ < 0.5f)
            continue;
        float best = 1.f;
        int node = -1;
        for (int k = 3; k < NODES; ++k)
        {
            const Fvector to = Fvector{}.sub(C.p[k], pos);
            auto beside = [&](const Fvector& d, float at_eye, float per_m) { // 1 = just out of its way
                const float t = to.dotproduct(d);
                return t < 0.05f || t > range ? flt_max : Fvector{}.mad(to, d, -t).magnitude() / (at_eye + per_m * t);
            };
            float off = beside(dir, 0.16f, 0.1f);
            for (const Fvector& d : sweep)
                off = std::min(off, 0.35f + 0.65f * beside(d, 0.07f, 0.06f));
            Fvector hp, hn;
            const float far_ = to.magnitude();
            if (off < best && !(far_ > 0.2f && nlc_cast(pos, Fvector{}.div(to, far_), far_ - 0.12f, hp, hn))) // not through a wall
            {
                best = off;
                node = k;
            }
        }
        if (node >= 0)
            hits.push_back({c, C.wound > 0.f ? C.cut_at : node, best - (C.wound > 0.f ? 0.5f : 0.f)}); // first the one it has cut into already
    }
    std::sort(hits.begin(), hits.end(), [](const SHit& a, const SHit& b) { return a.off < b.off; });
}

bool CNlcTendrils::clear(const Fvector& to) const
{
    Fvector from = Fvector{}.mad(m_ground.c, m_ground.j, 0.35f), d, hp, hn;
    d.sub(to, from);
    const float far_ = d.magnitude();
    return far_ < 0.1f || !nlc_cast(from, d.div(far_), far_, hp, hn);
}

void CNlcTendrils::fall(float dt)
{
    for (SLoose& O : m_loose)
    {
        O.age += dt;
        if (O.rests)
            continue;
        Fvector p[SLoose::N];
        for (int k = 0; k < SLoose::N; ++k)
        {
            O.v[k].y -= 9.8f * dt;
            O.v[k].mul(1.f - 1.2f * dt);
            p[k].mad(O.p[k], O.v[k], dt);
        }
        const float seg = O.seg * (1.f - 0.35f * std::min(O.age, 1.f)); // it draws itself together
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k + 1 < SLoose::N; ++k)
            {
                Fvector d;
                d.sub(p[k + 1], p[k]);
                const float l = std::max(d.magnitude(), 0.0001f);
                d.mul((1.f - seg / l) * 0.5f);
                p[k + 1].sub(d);
                p[k].add(d);
            }
        for (int k = 0; k < SLoose::N; ++k)
        {
            Fvector hp, hn;
            float rub = 1.f;
            if (nlc_cast(Fvector{p[k].x, std::max(O.p[k].y, p[k].y) + 0.15f, p[k].z}, Fvector{0.f, -1.f, 0.f}, 0.8f, hp, hn) && p[k].y < hp.y + O.r[k] * 0.8f)
            {
                p[k].y = hp.y + O.r[k] * 0.8f;
                rub = 0.82f;
            }
            O.v[k].sub(p[k], O.p[k]).mul(rub / std::max(dt, 0.001f));
            if (const float v = O.v[k].magnitude(); v > 8.f)
                O.v[k].mul(8.f / v);
            O.p[k] = p[k];
        }
        float most = 0.f;
        for (const Fvector& v : O.v)
            most = std::max(most, v.magnitude());
        O.rests = O.age > 6.f || (O.age > 1.5f && most < 0.05f);
    }
    m_loose.erase(std::remove_if(m_loose.begin(), m_loose.end(), [this](const SLoose& O) { return O.age > m_cfg.pieces; }), m_loose.end());
}

// ------------------------------------------------------------------------------------------------ cfg.rest

static Fvector nlc_curve(const Fvector& a, const Fvector& b, const Fvector& c, const Fvector& d, float t);
static constexpr int FINE = 3; // drawn points from node to node

int CNlcTendrils::mend(const SChain& C, Fvector* to) const
{
    int bad = 0;
    for (int round = 0; round < 6; ++round)
    {
        bad = 0;
        for (int j = 0; j + 1 < NODES; ++j)
        {
            if (C.air[j] <= 0.f || C.air[j + 1] <= 0.f)
                continue;
            const Fvector a = j ? to[j - 1] : to[0], d = j + 2 < NODES ? to[j + 2] : to[j + 1], b = to[j], c = to[j + 1];
            Fvector was = b;
            for (int k = 1; k <= FINE; ++k)
            {
                const Fvector p = nlc_curve(a, b, c, d, float(k) / float(FINE));
                Fvector way, hp, hn;
                way.sub(p, was);
                const float l = way.magnitude();
                if (l > 0.001f && nlc_cast(was, way.div(l), l, hp, hn))
                {
                    ++bad;
                    if (round < 5)
                    {
                        to[j].mad(C.on[j].n, 0.012f);
                        to[j + 1].mad(C.on[j + 1].n, 0.012f);
                    }
                    break;
                }
                was = p;
            }
        }
        if (!bad)
            break;
    }
    return bad;
}

bool CNlcTendrils::settle()
{
    if (m_settled >= m_chains.size())
        return true;
    SChain& C = m_chains[m_settled];
    if (!m_try)
        C.bad = 1000;
    CRandom rnd(s32(m_id) * 7919 + 13 + s32(m_settled) * 131 + s32(m_try) * 17);
    float was[4];
    for (int k = 0; k < 4; ++k)
    {
        was[k] = C.q[k];
        if (m_try)
            C.q[k] = rnd.randF(0.f, PI_MUL_2);
    }
    for (float& t : C.turn)
        t = 0.f;
    const float time = m_time;
    m_time = m_dt = 0.f;
    Fvector to[NODES];
    aim(C, m_cfg.length * C.var, m_cfg.hole, to);
    m_time = time;
    const int bad = mend(C, to);
    if (bad < C.bad)
    {
        C.bad = bad;
        for (int k = 0; k < NODES; ++k)
            C.rest[k] = {to[k], C.on[k], C.x[k], C.z[k], C.air[k]};
    }
    else
        std::copy(was, was + 4, C.q);
    if (!C.bad || ++m_try >= TRIES)
    {
        // its side shoots: as long as they cut through nothing
        aim_rest(C, 1.f, C.p);
        C.L = m_cfg.length * C.var;
        for (int k = 0; k < shoots_of(int(m_settled)); ++k)
            for (const float much : {1.f, 0.75f, 0.5f, 0.3f, 0.f})
            {
                C.twig[k] = much;
                SShoot B;
                shoot(int(m_settled), k, B);
                bool hit = false;
                for (int m = 1; m < B.count && !hit; ++m)
                {
                    Fvector way, hp, hn;
                    way.sub(B.p[m], B.p[m - 1]);
                    const float l = way.magnitude();
                    hit = l > 0.001f && nlc_cast(B.p[m - 1], way.div(l), l, hp, hn);
                }
                if (!hit)
                    break;
            }
        ++m_settled;
        m_try = 0;
    }
    return m_settled >= m_chains.size();
}

// The widest movement of a chain that cuts through nothing. Not known = still, so it never cuts through a wall meanwhile
void CNlcTendrils::loosen()
{
    static constexpr float LEVELS[] = {FREE, 1.2f, 0.6f, 0.3f};
    if (m_loosened >= int(m_chains.size()))
        return;
    SChain& C = m_chains[m_loosened];
    if (C.arm || !C.lies || C.size < 1.f)
        return;
    const SChain keep = C;
    const float a = LEVELS[C.level];
    CRandom rnd(s32(m_id) * 31 + m_loosened * 977 + C.level * 101 + C.sample);
    for (float& p : C.phase) // the first sample is its place at rest, where it starts; those of a swaying one lie near the ends of its way
        p = !C.sample ? 0.f : a >= FREE ? rnd.randF(0.f, PI_MUL_2) : (rnd.randF(0.f, 1.f) < 0.5f ? -a : a) * rnd.randF(0.6f, 1.f);
    for (float& t : C.turn)
        t = 0.f;
    C.sway = a;
    C.clock = rnd.randF(0.f, 60.f);
    C.shoots = 1.f;
    C.L = m_cfg.length * C.var;
    const float dt = m_dt;
    m_dt = 0.f;
    Fvector to[NODES];
    aim(C, C.L, m_cfg.hole, to);
    m_dt = dt;

    auto cuts = [](const Fvector& from, const Fvector& p) {
        Fvector way, hp, hn;
        way.sub(p, from);
        const float l = way.magnitude();
        return l > 0.001f && nlc_cast(from, way.div(l), l, hp, hn);
    };
    bool bad = false;
    for (int j = 0; j + 1 < NODES && !bad; ++j)
    {
        if (C.air[j] <= 0.f || C.air[j + 1] <= 0.f)
            continue;
        Fvector was = to[j];
        for (int k = 1; k <= FINE && !bad; ++k)
        {
            const Fvector p = nlc_curve(j ? to[j - 1] : to[0], to[j], to[j + 1], j + 2 < NODES ? to[j + 2] : to[j + 1], float(k) / float(FINE));
            bad = cuts(was, p);
            was = p;
        }
    }
    std::copy(to, to + NODES, C.p);
    for (int k = 0; k < shoots_of(m_loosened) && !bad; ++k)
    {
        SShoot B;
        shoot(m_loosened, k, B);
        for (int m = 1; m < B.count && !bad; ++m)
            bad = cuts(B.p[m - 1], B.p[m]);
    }

    const int level = C.level, sample = C.sample;
    C = keep;
    C.level = bad ? level + 1 : level;
    C.sample = bad ? 0 : sample + 1;
    if (C.level < int(std::size(LEVELS)) && C.sample < (C.level ? 8 : 14))
        return;
    C.sway = C.level < int(std::size(LEVELS)) ? LEVELS[C.level] : 0.f;
    C.clock = 0.f;
    C.lies = C.sway <= 0.f;
    for (float& t : C.turn)
        t = 0.f;
    if (++m_loosened == int(m_chains.size()))
    {
        int free_ = 0, sways = 0;
        for (const SChain& K : m_chains)
            K.sway >= FREE ? ++free_ : K.sway > 0.f ? ++sways : 0;
        nlc_zone_msg("~ [tendrils] %s: %d move freely, %d sway, %d lie still", nlc_name(m_id), free_, sways, int(m_chains.size()) - free_ - sways);
    }
}

// the first part of its one shape: it grows and draws in along itself
void CNlcTendrils::aim_rest(SChain& C, float share, Fvector* to)
{
    float s[NODES];
    s[0] = 0.f;
    for (int i = 1; i < NODES; ++i)
        s[i] = s[i - 1] + C.rest[i].p.distance_to(C.rest[i - 1].p);
    int j = 0;
    for (int i = 0; i < NODES; ++i)
    {
        float at = float(i);
        if (share < 0.999f)
        {
            const float m = s[NODES - 1] * share * float(i) / float(NODES - 1);
            while (j < NODES - 2 && s[j + 1] < m)
                ++j;
            at = float(j) + std::clamp((m - s[j]) / std::max(s[j + 1] - s[j], 0.0001f), 0.f, 1.f);
        }
        const int k = std::min(int(at), NODES - 2);
        const float f = at - float(k);
        const SChain::SRest &A = C.rest[k], &B = C.rest[k + 1];
        to[i].lerp(A.p, B.p, f);
        C.on[i].p.lerp(A.on.p, B.on.p, f);
        C.on[i].n.lerp(A.on.n, B.on.n, f);
        if (C.on[i].n.square_magnitude() > 0.0001f)
            C.on[i].n.normalize();
        else
            C.on[i].n = m_ground.j;
        C.x[i] = A.x + (B.x - A.x) * f;
        C.z[i] = A.z + (B.z - A.z) * f;
        C.air[i] = (f < 0.001f || B.air > 0.f) && (f > 0.999f || A.air > 0.f) ? 1.f : 0.f;
    }
}

void CNlcTendrils::step(SChain& C, const Fvector* to, float L, float dt)
{
    const int n = std::clamp(int(ceilf(dt * 60.f)), 1, 4);
    const float h = dt / float(n);
    for (int k = 0; k < n; ++k)
    {
        Fvector p[NODES];
        for (int i = 0; i < NODES; ++i)
        {
            const float u = float(i) / float(NODES - 1);
            // stiff at the root, slack at the tip
            const float w = std::min(u < 0.12f ? 60.f - 250.f * u :
                                         C.arm ? (u < 0.4f ? 30.f - 50.f * (u - 0.12f) : 16.f + 16.7f * (u - 0.4f)) * std::min(C.quick, 1.5f) :
                                         u < 0.3f ? 30.f - 116.7f * (u - 0.12f) : 9.f - 4.3f * (u - 0.3f), 45.f);
            Fvector a;
            a.sub(to[i], C.p[i]).mul(w * w * h);
            C.v[i].add(a).div(1.f + 1.25f * w * h);
            p[i].mad(C.p[i], C.v[i], h);
        }
        for (int r = 0; r < 3; ++r) // it does not stretch
            for (int i = 0; i + 1 < NODES; ++i)
            {
                Fvector d;
                d.sub(p[i + 1], p[i]);
                const float l = d.magnitude(), most = to[i + 1].distance_to(to[i]) * 1.06f;
                if (l <= most || l < 0.0001f)
                    continue;
                d.mul((1.f - most / l) * 0.5f);
                p[i + 1].sub(d);
                if (i)
                    p[i].add(d);
            }
        for (int i = 0; i < NODES; ++i)
        {
            if (C.air[i] > 0.f)
            {
                const float in = radius(C, L, float(i) / float(NODES - 1)) * 0.75f - Fvector{}.sub(p[i], C.on[i].p).dotproduct(C.on[i].n);
                if (in > 0.f)
                    p[i].mad(C.on[i].n, in);
            }
            // whatever the ground asks for: no node jumps
            Fvector way;
            way.sub(p[i], C.p[i]);
            const float far_ = way.magnitude(), most = (C.arm ? 14.f * C.quick : 1.1f + 5.f * C.hurry) * h;
            if (far_ > most)
                p[i].mad(C.p[i], way, most / far_);
            if (C.arm && C.hold > 0.f && i >= GRASP) // it goes with the leg it holds
                p[i].lerp(Fvector(p[i]), to[i], C.hold * (i == GRASP ? 0.6f : 1.f));
            C.v[i].sub(p[i], C.p[i]).div(h);
            C.p[i] = p[i];
        }
    }
}

// ------------------------------------------------------------------------------------------------ what the renderer gets

static Fvector nlc_curve(const Fvector& a, const Fvector& b, const Fvector& c, const Fvector& d, float t)
{
    const float t2 = t * t, t3 = t2 * t;
    return Fvector{}.mul(a, 0.5f * (2.f * t2 - t - t3)).mad(b, 0.5f * (2.f - 5.f * t2 + 3.f * t3)).mad(c, 0.5f * (t + 4.f * t2 - 3.f * t3)).mad(d, 0.5f * (t3 - t2));
}

static float nlc_length(float open) { return smooth(0.1f, 1.f, open); }

// a side shoot of tendril i, as far as it goes
void CNlcTendrils::shoot(int i, int k, SShoot& B) const
{
    const SChain& C = m_chains[i];
    B.count = 0;
    const float at = shoots_of(i) == 1 ? 0.6f : k ? 0.72f : 0.46f, L = C.L, much = C.shoots * C.twig[k];
    const int j = int(at * float(NODES - 1));
    if (C.air[j] <= 0.f || much < 0.05f)
        return;
    const float time = !m_cfg.rest ? m_time : C.sway >= FREE ? C.clock : 0.f;
    const SPoint on = C.arm ? fold(C.x[j], C.z[j]) : C.on[j];
    float dx = C.x[j + 1] - C.x[j], dz = C.z[j + 1] - C.z[j];
    const float dl = _sqrt(dx * dx + dz * dz);
    if (dl < 0.001f)
        return;
    dx /= dl;
    dz /= dl;
    const float side = (C.q[k] > PI) == (k == 0) ? 1.f : -1.f, h0 = Fvector{}.sub(C.p[j], on.p).dotproduct(on.n);
    const Fvector slip = Fvector{}.sub(C.p[j], on.p).mad(on.n, -h0); // the chain lags behind its place
    const float l = std::min(L * (0.24f - 0.06f * float(k)) * std::min(1.f, L * 2.f), 0.5f) * much, r0 = radius(C, L, at) * 0.6f;
    Fvector was = on.p;
    for (int m = 0; m < SShoot::PTS; ++m)
    {
        const float c = float(m) / float(SShoot::PTS - 1);
        const float f = c * l, a = side * (powf(c, 1.4f) * (0.75f + 0.3f * _sin(time * 0.7f + C.q[k])) * l + _sin(c * 5.f + time * 0.8f + float(k + i)) * 0.06f * l * std::min(c * 3.f, 1.f));
        const SPoint q = fold(C.x[j] + dx * f - dz * a, C.z[j] + dz * f + dx * a);
        if (m && q.p.distance_to(was) > l / float(SShoot::PTS - 1) * 3.f + 0.04f) // the ground jumps there: it ends
            break;
        was = q.p;
        B.p[m].mad(q.p, slip, 1.f - c).mad(q.n, h0 + (0.004f - h0) * std::min(c * 1.5f, 1.f));
        B.on[m] = q;
        B.r[m] = std::max(r0 * powf(1.f - c, 0.7f), 0.0014f);
        B.count = m + 1;
    }
}

void CNlcTendrils::show()
{
    SNlcTendrils& Z = nlc_tendrils_of(m_id);
    const float o = std::max(m_open * (1.f + 0.05f * _sin(1.5f * m_time)) * m_mouth, 0.1f); // it breathes; closed it is a slit
    Z.c = m_ground.c;
    Z.n = m_ground.j;
    Z.full = m_cfg.full;
    Z.gone = m_cfg.gone;
    Z.dead = m_cfg.dead;
    Z.pit_x = m_cfg.hole * (o < 1.f ? powf(o, 0.75f) : o);
    Z.pit_z = m_cfg.hole * (o < 1.f ? powf(o, 1.6f) : o);
    Z.depth = std::max(m_cfg.hole * 3.f * std::min(o, 1.f), 0.08f);
    Z.time = m_time;
    Z.sim_ms = m_ms;
    Z.reach = std::max(m_cfg.dead * 1.5f, 1.f);
    Z.dark = m_cfg.dark;
    Z.light = m_cfg.light;
    Z.gloss = m_cfg.gloss;
    Z.glow.mul(m_cfg.glow_color, m_cfg.glow);

    u32 used = 0;
    auto next = [&](float seed) -> SNlcTendril& {
        if (Z.strands.size() <= used)
            Z.strands.emplace_back();
        SNlcTendril& S = Z.strands[used++];
        S.seed = seed;
        S.solid = 1.f - m_cfg.glass;
        S.nodes.clear();
        return S;
    };
    auto put = [&](SNlcTendril& S, const Fvector& p, const SPoint& on, float r, float u, bool air, float hot = 0.f) {
        SNlcTendrilNode N{p, on.n, r, u, Fvector{}.sub(p, on.p).dotproduct(on.n), hot};
        if (air && N.h < r * 0.7f && N.h > -0.05f) // deeper: it is on its way round an edge
        {
            N.p.mad(on.n, r * 0.7f - N.h);
            N.h = r * 0.7f;
        }
        Z.reach = std::max(Z.reach, N.p.distance_to(Z.c));
        S.nodes.push_back(N);
    };

    for (u32 i = 0; i < m_chains.size(); ++i)
    {
        const SChain& C = m_chains[i];
        const float L = C.L;
        if (L < 0.06f)
            continue;
        SNlcTendril& S = next(float(i) + 0.31f);
        S.solid = 1.f - m_cfg.glass * (1.f - C.solid);
        auto near_ = [](float d, float wide) { return expf(-d * d / (wide * wide)); };
        auto hot = [&](float u) { // it runs to the hole, brighter with each heave; and where it is cut into
            const float run = powf(0.5f + 0.5f * _cos((u * 1.6f + m_time * 0.95f) * PI_MUL_2), 4.f);
            return C.hot * (0.25f + 0.75f * std::max(0.45f * run, C.bulge >= 0.f ? near_(u - C.bulge, 0.12f) : 0.f)) +
                (C.wound > 0.f ? 1.6f * std::min(C.wound / m_cfg.tough, 1.f) * near_(u - float(C.cut_at) / float(NODES - 1), 0.035f) : 0.f);
        };
        for (int j = 0; j + 1 < NODES; ++j)
            for (int k = 0; k < FINE + (j + 2 == NODES); ++k)
            {
                const float f = float(k) / float(FINE), u = (float(j) + f) / float(NODES - 1);
                const Fvector a = j ? C.p[j - 1] : Fvector{}.mul(C.p[0], 2.f).sub(C.p[1]);
                const Fvector d = j + 2 < NODES ? C.p[j + 2] : Fvector{}.mul(C.p[j + 1], 2.f).sub(C.p[j]);
                SPoint on;
                on.p.lerp(C.on[j].p, C.on[j + 1].p, f);
                on.n.lerp(C.on[j].n, C.on[j + 1].n, f);
                if (on.n.square_magnitude() > 0.0001f)
                    on.n.normalize();
                else
                    on.n = C.on[j].n;
                put(S, nlc_curve(a, C.p[j], C.p[j + 1], d, f), on, radius(C, L, u), u, C.air[j] > 0.f, hot(u));
            }

        for (int k = 0; k < shoots_of(int(i)); ++k)
        {
            SShoot B;
            shoot(int(i), k, B);
            if (!B.count)
                continue;
            SNlcTendril& T = next(float(i) + 0.31f + 0.3f * float(k + 1));
            for (int m = 0; m < B.count; ++m)
                put(T, B.p[m], B.on[m], B.r[m], 0.5f + 0.5f * float(m) / float(SShoot::PTS - 1), true);
        }
    }
    for (const SLoose& O : m_loose)
    {
        SNlcTendril& S = next(O.seed);
        S.solid = 1.f;
        const float thin = (1.f - 0.3f * smooth(1.f, 20.f, O.age)) * (1.f - smooth(m_cfg.pieces - std::min(m_cfg.pieces * 0.5f, 12.f), m_cfg.pieces, O.age)); // it dries, at last it withers
        for (int k = 0; k < SLoose::N; ++k)
        {
            const SPoint on{Fvector{O.p[k].x, O.p[k].y - O.r[k], O.p[k].z}, Fvector{0.f, 1.f, 0.f}};
            put(S, O.p[k], on, std::max(O.r[k] * thin, 0.0008f), 0.5f + 0.5f * float(k) / float(SLoose::N - 1), false,
                O.hot * expf(-O.age * 1.7f) * (1.f + 1.5f * expf(-float(k)))); // it cools, last where it was cut
        }
    }
    Z.count = used;
}

CNlcTendrils::~CNlcTendrils() { nlc_tendrils_remove(m_id); }

void CNlcTendrils::update(float dt, const Fmatrix& ground, bool awake)
{
    if (!ps_nlc_tendrils)
    {
        m_moving = false;
        return;
    }
    CTimer T;
    T.Start();
    const float dist = Device.vCameraPosition.distance_to(ground.c);
    if (m_measured < 0 || m_version != m_cfg.version || m_ground.c.distance_to_sqr(ground.c) > 0.0025f)
    {
        if (dist > m_cfg.gone + 16.f) // the dead ground is seen from gone + 14 on
            return;
        begin(ground);
    }
    if (m_measured < DIRS) // a few directions a frame
    {
        for (int i = 0; i < 3 && m_measured < DIRS; ++i)
            measure(m_measured++);
        if (m_measured < DIRS)
            return;
        for (SChain& C : m_chains) // no longer than the ground goes on in its direction
        {
            int d = int(floorf(C.th / PI_MUL_2 * float(DIRS) + 0.5f));
            d = (d % DIRS + DIRS) % DIRS;
            const float room = std::min({m_dirs[d].reach, m_dirs[(d + 1) % DIRS].reach, m_dirs[(d + DIRS - 1) % DIRS].reach});
            C.var = std::min(C.var, std::max(room, 0.3f) / m_cfg.length);
        }
    }
    if (m_cfg.rest && !settle())
        return;
    {
        if (m_open < 0.f)
            m_open = awake && dist < m_cfg.gone ? 0.f : awake ? 1.f : 0.f; // made before the player's eyes it grows out of the ground
    }

    m_open = std::clamp(m_open + std::clamp((awake ? 1.f : 0.f) - m_open, -dt * 0.25f, dt * 0.25f), 0.f, 1.f);
    if (dist >= m_cfg.gone)
    {
        m_moving = false;
        for (int i = 0; i < int(m_chains.size()); ++i)
            free(i);
        if (nlc_tendrils_of(m_id).reach > 0.f && !nlc_tendrils_of(m_id).count)
            return;
        show(); // the dead ground is seen from further away
        nlc_tendrils_of(m_id).count = 0;
        return;
    }

    dt = std::clamp(dt, 0.f, 0.05f);
    m_time += dt * m_cfg.speed;
    m_dt = dt;
    m_ring += (m_ring_to - m_ring) * std::min(dt * 4.2f, 1.f);
    m_mouth += (m_mouth_to - m_mouth) * std::min(dt * 4.f, 1.f);
    m_ring_to = m_mouth_to = 1.f;
    m_flinch = std::max(m_flinch - dt * 1.8f, 0.f);
    const float R = m_cfg.hole * std::max(m_open, 0.05f);
    if (m_cfg.rest == 2 && m_moving && m_open >= 1.f)
        loosen();
    for (SChain& C : m_chains)
    {
        C.solid += ((C.arm || C.alert ? 1.f : 0.f) - C.solid) * std::min(dt * 5.f, 1.f);
        C.hot += ((C.arm && C.hold > 0.f ? 1.f : 0.f) - C.hot) * std::min(dt * 3.f, 1.f);
        C.fat += ((C.arm ? 1.25f : 1.f) - C.fat) * std::min(dt * 5.f, 1.f);
        C.shoots += ((C.arm || C.hurry > 0.f ? 0.f : 1.f) - C.shoots) * std::min(dt * 5.f, 1.f);
        if (C.bulge >= 0.f && (C.bulge -= dt * 1.5f) < 0.f)
            C.bulge = -1.f;
        if (!C.arm)
        {
            C.size = std::min(C.size + dt * 0.25f, 1.f);
            C.hurry = std::max(C.hurry - dt / 1.5f, 0.f);
        }

        Fvector to[NODES];
        if (C.arm)
            aim_arm(C, R, to);
        else
        {
            const float share = nlc_length(m_open) * C.size;
            C.L = m_cfg.length * C.var * share * (m_cfg.rest && C.sway <= 0.f ? 1.f : m_ring);
            if (C.L < 0.06f)
                continue;
            if (C.sway > 0.f) // out of its shape at rest, gently
            {
                static constexpr float RATE[4] = {0.23f, 0.55f, 0.95f, 0.8f};
                C.clock += dt * m_cfg.speed;
                const float grow = std::min(C.clock * 0.25f, 1.f);
                for (int k = 0; k < 4; ++k)
                    C.phase[k] = C.sway >= FREE ? C.phase[k] + RATE[k] * dt * m_cfg.speed * grow : C.sway * grow * _sin(C.clock * RATE[k]);
                aim(C, C.L, R, to);
            }
            else if (m_cfg.rest)
            {
                aim_rest(C, share, to);
                if (!C.lies && m_moving) // on its way back from a grab
                {
                    float off = 0.f;
                    for (int i = 0; i < NODES; ++i)
                        off = std::max(off, C.p[i].distance_to(to[i]));
                    C.lies = off < 0.02f;
                    if (!C.lies && C.hurry <= 0.f) // the ground may keep it off its place for good: glide the rest
                    {
                        for (int i = 0; i < NODES; ++i)
                        {
                            C.p[i].lerp(C.p[i], to[i], std::min(dt * 3.f, 1.f));
                            C.v[i].set(0.f, 0.f, 0.f);
                        }
                        continue;
                    }
                }
                if (C.lies || !m_moving)
                {
                    C.lies = true;
                    for (int i = 0; i < NODES; ++i)
                    {
                        const float u = float(i) / float(NODES - 1);
                        C.p[i].mad(to[i], C.on[i].n, 0.045f * u * m_flinch * _abs(_sin(u * 7.f + m_flinch * 11.f + C.q[4]))); // away from the ground: that cuts through nothing
                        C.v[i].set(0.f, 0.f, 0.f);
                    }
                    continue;
                }
            }
            else
                aim(C, C.L, R, to);
        }
        const float L = C.L;
        if (!m_moving || C.p[0].distance_to_sqr(to[0]) > 1.f)
            for (int i = 0; i < NODES; ++i)
            {
                C.p[i] = to[i];
                C.v[i].set(0.f, 0.f, 0.f);
            }
        else if (dt > 0.0001f)
            step(C, to, L, dt);
    }
    fall(dt);
    m_moving = true;
    show();
    m_ms += (T.GetElapsed_sec() * 1000.f - m_ms) * 0.05f;
}
