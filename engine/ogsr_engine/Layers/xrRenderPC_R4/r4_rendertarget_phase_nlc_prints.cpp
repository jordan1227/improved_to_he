#include "stdafx.h"
#include "../../xr_3da/igame_persistent.h"
#include "../../xr_3da/nlc_prints.h"

// NLC: prints out of a Kisel ( nlc_prints.h, nlc_print.ps ). One card per print on the ground, each pixel asks the G-buffer what is really there. Drawn over the lit
// scene before the forward pass: wet = darker, plus their light. Immediate context only ( dynamic vertex stream )

namespace
{
struct SVert // read by nlc_tendril.vs
{
    Fvector p;
    Fvector n; // normal of the ground
    Fvector4 a; // middle of the print, m long ( below 0: the left foot )
    Fvector4 b; // ahead, kind + film left x 0.99
    float age;
};
constexpr D3DVERTEXELEMENT9 decl[]{{0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
                                   {0, 12, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0},
                                   {0, 24, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0},
                                   {0, 40, D3DDECLTYPE_FLOAT4, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1},
                                   {0, 56, D3DDECLTYPE_FLOAT1, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 2},
                                   D3DDECL_END()};
static_assert(sizeof(SVert) == 60);
xr_vector<SVert> s_v;
} // namespace

void CRenderTarget::nlc_prints_create()
{
    s_nlc_print.create("nlc_print");
    g_nlc_print.create(decl, RImplementation.Vertex.Buffer(), RImplementation.Index.Buffer());
}

void CRenderTarget::phase_nlc_prints(CBackend& cmd_list)
{
    auto& all = nlc_prints_all();
    if (all.empty() || !s_nlc_print)
        return;
    const SNlcPrintsCfg& cfg = nlc_prints_cfg();
    const float now = Device.fTimeGlobal;
    all.erase(std::remove_if(all.begin(), all.end(), [&](const SNlcPrint& P) { return now < P.at || now - P.at >= cfg.dry; }), all.end());

    s_v.clear();
    for (const SNlcPrint& P : all)
    {
        Fvector to;
        to.sub(P.p, Device.vCameraPosition);
        if (to.magnitude() >= cfg.gone || to.dotproduct(Device.vCameraDirection) < -1.f)
            continue;
        Fvector side;
        side.crossproduct(P.up, P.dir);
        const float half = P.size * 0.75f + 0.05f;
        for (int i = 0; i < 4; ++i)
        {
            SVert V;
            V.p.mad(P.p, side, i & 1 ? half : -half).mad(P.dir, i & 2 ? half : -half);
            V.n = P.up;
            V.a.set(P.p.x, P.p.y, P.p.z, P.size * P.side);
            V.b.set(P.dir.x, P.dir.y, P.dir.z, float(P.kind) + std::clamp(P.left, 0.f, 1.f) * 0.99f);
            V.age = now - P.at;
            s_v.push_back(V);
        }
    }
    if (s_v.empty())
        return;

    PIX_EVENT_CTX(cmd_list, nlc_prints);
    const u32 cards = u32(s_v.size() / 4);
    u32 v_at, i_at;
    std::memcpy(RImplementation.Vertex.Lock(cards * 4, sizeof(SVert), v_at), s_v.data(), s_v.size() * sizeof(SVert));
    RImplementation.Vertex.Unlock(cards * 4, sizeof(SVert));
    u16* I = RImplementation.Index.Lock(cards * 6, i_at);
    for (u32 c = 0; c < cards; ++c)
        for (const u32 j : {0, 1, 2, 2, 1, 3})
            *I++ = u16(c * 4 + j);
    RImplementation.Index.Unlock(cards * 6);

    u_setrt(cmd_list, rt_Generic_0, nullptr, nullptr, nullptr, rt_Base_Depth->pZRT[cmd_list.context_id]);
    RImplementation.rmNormal(cmd_list);
    cmd_list.set_CullMode(CULL_NONE);
    cmd_list.set_Stencil(FALSE);
    cmd_list.set_xform_world(Fidentity);
    cmd_list.set_Element(s_nlc_print->E[0]);
    cmd_list.set_c("nlc_print_k", cfg.dry, cfg.gone, 2.f / std::max(Device.mProject._22 * float(rt_Generic_0->dwHeight), 1.f), cfg.torch);
    cmd_list.set_c("nlc_print_glow", cfg.glow, std::max(cfg.glow_time, 0.1f), cfg.flare, std::max(cfg.flare_time, 0.05f));
    cmd_list.set_Geometry(g_nlc_print);
    cmd_list.Render(D3DPT_TRIANGLELIST, v_at, 0, cards * 4, i_at, cards * 2);
}
