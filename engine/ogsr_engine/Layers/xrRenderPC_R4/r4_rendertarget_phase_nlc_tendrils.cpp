#include "stdafx.h"
#include "../../xr_3da/igame_persistent.h"
#include "../../xr_3da/environment.h"
#include "../../xr_3da/nlc_tendrils.h"

// NLC: the Greedy ( docs/ANOMALY_VISUALS_DESIGN.md 5.22 ). Two passes:
// - phase_nlc_tendrils_ground  with the wall marks, before the lighting: dead ground, the hole ( false depth ) and the dark under each tendril go into
//                              albedo and gloss, so sun, lamps and the torch light them
// - phase_nlc_tendrils         before the forward pass: the tendrils, tubes of eight sides. Glassy parts bend the copy of the scene that is there anyway
// Both read the shapes the game leaves in nlc_tendrils_all(). Immediate context only ( dynamic vertex stream )

namespace
{
struct SVert
{
    Fvector p;
    Fvector n; // tube: its normal; strip: which way the offset a.x goes
    Fvector4 a; // tube: along 0 .. 1, seed, solid, share of a pixel it covers; strip: m from the middle, radius, along, 0
    Fvector4 b; // tube: m along, cos, sin, radius; strip: normal of the ground, height of the axis over it
    float hot; // tube: how its cracks glow
};
constexpr D3DVERTEXELEMENT9 decl[]{{0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
                                   {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
                                   {0, 24, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
                                   {0, 40, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
                                   {0, 56, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2},
                                   D3DDECL_END()};
static_assert(sizeof(SVert) == 60);

constexpr float DEAD_FURTHER = 14.f; // m: the dead ground is seen so much further than the tendrils
xr_vector<SVert> s_v;
xr_vector<u16> s_i;

Fvector across(const Fvector& t, const Fvector& n)
{
    Fvector s;
    s.crossproduct(t, n);
    if (s.square_magnitude() < 0.0001f)
        s.crossproduct(t, _abs(t.y) < 0.9f ? Fvector{0.f, 1.f, 0.f} : Fvector{1.f, 0.f, 0.f});
    return s.normalize();
}

Fvector along(const xr_vector<SNlcTendrilNode>& N, u32 i)
{
    Fvector t;
    t.sub(N[std::min<u32>(i + 1, N.size() - 1)].p, N[i ? i - 1 : 0].p);
    if (t.square_magnitude() < 0.0000001f)
        t.set(0.f, 1.f, 0.f);
    return t.normalize();
}

bool in_view(const SNlcTendrils& Z, float further, float& dist)
{
    Fvector d;
    d.sub(Z.c, Device.vCameraPosition);
    dist = d.magnitude();
    return dist < Z.gone + further && d.dotproduct(Device.vCameraDirection) > -Z.reach - 0.5f;
}

void draw(CBackend& cmd_list, ref_geom& geom)
{
    if (s_i.empty())
        return;
    u32 v_at, i_at;
    std::memcpy(RImplementation.Vertex.Lock(u32(s_v.size()), sizeof(SVert), v_at), s_v.data(), s_v.size() * sizeof(SVert));
    RImplementation.Vertex.Unlock(u32(s_v.size()), sizeof(SVert));
    std::memcpy(RImplementation.Index.Lock(u32(s_i.size()), i_at), s_i.data(), s_i.size() * sizeof(u16));
    RImplementation.Index.Unlock(u32(s_i.size()));
    cmd_list.set_Geometry(geom);
    cmd_list.Render(D3DPT_TRIANGLELIST, v_at, 0, u32(s_v.size()), i_at, u32(s_i.size() / 3));
}
} // namespace

void CRenderTarget::nlc_tendrils_create()
{
    s_nlc_tendril.create("nlc_tendril");
    s_nlc_tendril_ground.create("nlc_tendril_ground");
    g_nlc_tendril.create(decl, RImplementation.Vertex.Buffer(), RImplementation.Index.Buffer());
}

void CRenderTarget::phase_nlc_tendrils_ground(CBackend& cmd_list)
{
    if (!ps_nlc_tendrils || nlc_tendrils_all().empty() || !s_nlc_tendril_ground)
        return;
    PIX_EVENT_CTX(cmd_list, nlc_tendrils_ground);

    bool begun = false;
    for (const SNlcTendrils& Z : nlc_tendrils_all())
    {
        float dist;
        if (Z.reach <= 0.f || !in_view(Z, DEAD_FURTHER, dist))
            continue;
        if (!begun)
        {
            begun = true;
            phase_wallmarks(cmd_list);
            RImplementation.rmNormal(cmd_list);
            cmd_list.set_CullMode(CULL_NONE);
            cmd_list.set_xform_world(Fidentity);
        }
        const float seen = Z.seen(dist);
        const float far_ = std::clamp((Z.gone + DEAD_FURTHER - dist) / 8.f, 0.f, 1.f);
        auto constants = [&] {
            cmd_list.set_c("nlc_tnd_at", Z.c.x, Z.c.y, Z.c.z, Z.dead);
            cmd_list.set_c("nlc_tnd_up", Z.n.x, Z.n.y, Z.n.z, Z.depth);
            cmd_list.set_c("nlc_tnd_k", Z.pit_x, Z.pit_z, seen, far_);
        };

        // the card: dead ground and the hole
        s_v.clear();
        s_i.clear();
        const float size = std::max({Z.dead * 1.5f, Z.pit_x * 2.2f, 0.1f});
        const Fvector x = across(Fvector{0.f, 0.f, 1.f}, Z.n), z = across(Z.n, x);
        for (int i = 0; i < 4; ++i)
        {
            SVert V{};
            V.p.mad(Z.c, x, i & 1 ? size : -size).mad(z, i & 2 ? size : -size);
            V.n = Z.n;
            s_v.push_back(V);
        }
        for (const int i : {0, 1, 2, 2, 1, 3})
            s_i.push_back(u16(i));
        for (int e = 0; e < 2; ++e) // colour, then gloss
        {
            cmd_list.set_Element(s_nlc_tendril_ground->E[e]);
            constants();
            draw(cmd_list, g_nlc_tendril);
        }

        // under the tendrils
        if (seen <= 0.f || dist > Z.gone)
            continue;
        s_v.clear();
        s_i.clear();
        for (u32 k = 0; k < Z.count; ++k)
        {
            const auto& N = Z.strands[k].nodes;
            const u32 step = dist > 6.f ? 3 : 1;
            if (N.size() < 2 || s_v.size() + N.size() * 2 + 4 > 65000)
                continue;
            for (u32 i = 0, last = 0; !last; i += step)
            {
                last = i + 1 >= N.size();
                const SNlcTendrilNode& P = N[std::min<u32>(i, N.size() - 1)];
                const Fvector s = across(along(N, std::min<u32>(i, N.size() - 1)), P.n);
                const float w = P.r + 0.07f;
                for (int q = -1; q < 2; q += 2)
                {
                    SVert V{};
                    V.p.mad(P.p, s, float(q) * w).mad(P.n, -P.h);
                    V.n = s;
                    V.a.set(float(q) * w, P.r, P.u, std::min({float(i), float(N.size()) - 1.f - float(i), 4.f}) * 0.25f); // w: no hard end across another tendril
                    V.b.set(P.n.x, P.n.y, P.n.z, P.h);
                    s_v.push_back(V);
                }
                if (i)
                {
                    const u32 v = u32(s_v.size()) - 4;
                    for (const u32 j : {0, 1, 2, 2, 1, 3})
                        s_i.push_back(u16(v + j));
                }
            }
        }
        cmd_list.set_Element(s_nlc_tendril_ground->E[2]);
        constants();
        draw(cmd_list, g_nlc_tendril);
    }
    if (begun)
        phase_wallmarks(cmd_list); // as it was
}

bool CRenderTarget::phase_nlc_tendrils(CBackend& cmd_list)
{
    if (!ps_nlc_tendrils || nlc_tendrils_all().empty() || !s_nlc_tendril)
        return false;
    PIX_EVENT_CTX(cmd_list, nlc_tendrils);
    CTimer T;
    T.Start();
    u32 zones = 0, verts = 0;
    const float px = Device.mProject._22 * float(rt_Generic_0->dwHeight) * 0.5f; // pixels of 1 m at 1 m

    for (const SNlcTendrils& Z : nlc_tendrils_all())
    {
        float dist;
        if (!Z.count || !in_view(Z, 0.f, dist))
            continue;
        const float seen = Z.seen(dist);
        if (seen <= 0.001f)
            continue;
        if (!zones)
        {
            // what lies behind the glassy part: with the reflections and the haze already drawn
            HW.get_context(cmd_list.context_id)->CopyResource(rt_Generic_0_temp->pSurface, rt_Generic_0->pSurface);
            u_setrt(cmd_list, rt_Generic_0, nullptr, nullptr, nullptr, rt_Base_Depth->pZRT[cmd_list.context_id]);
            RImplementation.rmNormal(cmd_list);
            cmd_list.set_CullMode(CULL_NONE);
            cmd_list.set_Stencil(FALSE);
            cmd_list.set_xform_world(Fidentity);
        }

        const u32 step = dist > 7.f ? 2 : 1, sides = dist > 7.f ? 5 : 8;
        s_v.clear();
        s_i.clear();
        for (u32 k = 0; k < Z.count; ++k)
        {
            const SNlcTendril& S = Z.strands[k];
            const auto& N = S.nodes;
            if (N.size() < 2 || s_v.size() + (N.size() + 2) * (sides + 1) > 65000)
                continue;
            Fvector ref = N[0].n;
            float m = 0.f;
            Fvector was = N[0].p;
            for (u32 i = 0, last = 0, ring = 0; !last; i += step, ++ring)
            {
                last = i + 1 >= N.size();
                const u32 at = std::min<u32>(i, N.size() - 1);
                const SNlcTendrilNode& P = N[at];
                const Fvector t = along(N, at), s = across(t, ref);
                ref.crossproduct(s, t).normalize(); // carried along: no twist
                m += P.p.distance_to(was);
                was = P.p;
                const float thin = P.r * px / std::max(P.p.distance_to(Device.vCameraPosition), 0.1f); // no thinner than a pixel, but fainter
                const float r = thin < 0.6f ? P.r * 0.6f / std::max(thin, 0.01f) : P.r;
                for (u32 q = 0; q <= sides; ++q)
                {
                    const float a = PI_MUL_2 * float(q) / float(sides), c = _cos(a), si = _sin(a);
                    SVert V;
                    V.n.mul(s, c).mad(ref, si);
                    V.p.mad(P.p, V.n, r);
                    V.a.set(P.u, S.seed, S.solid, std::min(thin / 0.6f, 1.f));
                    V.b.set(m, c, si, P.r);
                    V.hot = P.hot;
                    s_v.push_back(V);
                }
                if (ring)
                    for (u32 q = 0; q < sides; ++q)
                    {
                        const u16 b = u16(s_v.size() - (sides + 1) + q), a = u16(b - (sides + 1));
                        for (const u16 j : {a, u16(a + 1), b, b, u16(a + 1), u16(b + 1)})
                            s_i.push_back(j);
                    }
            }
        }
        cmd_list.set_Element(s_nlc_tendril->E[0]);
        cmd_list.set_c("nlc_tnd_at", Z.c.x, Z.c.y, Z.c.z, Z.dead);
        cmd_list.set_c("nlc_tnd_up", Z.n.x, Z.n.y, Z.n.z, Z.depth);
        cmd_list.set_c("nlc_tnd_k", Z.pit_x, Z.pit_z, seen, px);
        cmd_list.set_c("nlc_tnd_t", Z.time, Z.gloss, 0.f, 0.f);
        cmd_list.set_c("nlc_tnd_dark", Z.dark.x, Z.dark.y, Z.dark.z, 0.f);
        cmd_list.set_c("nlc_tnd_light", Z.light.x, Z.light.y, Z.light.z, 0.f);
        cmd_list.set_c("nlc_tnd_glow", Z.glow.x, Z.glow.y, Z.glow.z, 0.f);
        draw(cmd_list, g_nlc_tendril);
        ++zones;
        verts += u32(s_v.size());
    }
    ps_nlc_tendrils_stat.x = float(zones);
    ps_nlc_tendrils_stat.y = float(verts);
    ps_nlc_tendrils_stat.z += (T.GetElapsed_sec() * 1000.f - ps_nlc_tendrils_stat.z) * 0.05f;
    return zones > 0;
}
