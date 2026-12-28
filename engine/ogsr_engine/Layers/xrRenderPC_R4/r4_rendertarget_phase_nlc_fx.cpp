#include "stdafx.h"
#include "../../xr_3da/nlc_fx.h"
#include "../xrRender/Debug/nlcCost.h"
#include "HUDInitializer.h"

// NLC: ribbons ( burning fuel, electric arcs ) and flames that code moves ( nlc_fx.h, docs/POLTERGEIST_DESIGN.md 8 ). In the forward pass, right after
// the particles and with their targets, vertex format, index buffer and vertex shader ( particle.vs ). Immediate context only ( dynamic vertex stream )

namespace
{
constexpr u32 MAX_QUADS = 4000; // the quad index buffer has 4096
xr_vector<FVF::LIT> s_v;
xr_vector<std::pair<float, u32>> s_order;

struct SSheet
{
    LPCSTR shader, texture;
    int columns, rows;
    u8 cost;
};
constexpr SSheet sheets[SNlcFxSprite::sheets] = {
    {"particles\\nlc_fire_day", "fx\\nlc_zhar_foot", 8, 8, nlcCostFlames},
    {"particles\\nlc_fire_day", "fx\\nlc_zhar_tall", 8, 8, nlcCostFlames},
    {"particles\\nlc_fire_day", "fx\\nlc_zhar_long", 8, 8, nlcCostFlames},
    {"particles\\nlc_arc", "fx\\nlc_zhar_spark", 1, 1, nlcCostFlames},
    {"particles\\blend", "pfx\\pfx_smoke_b", 1, 1, nlcCostSmoke},
    {"particles\\nlc_grit", "fx\\nlc_shield_grit", 1, 1, nlcCostDust},
};

struct SHudSheet
{
    u8 sheet;
    LPCSTR shader;
};
constexpr SHudSheet hud_sheets[3] = {{SNlcFxSprite::smoke, "particles\\nlc_smoke_hud"}, {SNlcFxSprite::tall, "particles\\nlc_fire_hud"}, {SNlcFxSprite::spark, "particles\\nlc_fire_hud"}}; // drawn in this order

float pixels_per_m() { return Device.mProject._22 * 0.5f; } // of 1 m at 1 m, in screen heights

void draw(CBackend& cmd_list, ref_shader& shader, ref_geom& geom, u8 cost, float screens, float m2)
{
    if (s_v.empty() || !shader)
        return;
    u32 at;
    const u32 n = u32(s_v.size());
    std::memcpy(RImplementation.Vertex.Lock(n, sizeof(FVF::LIT), at), s_v.data(), n * sizeof(FVF::LIT));
    RImplementation.Vertex.Unlock(n, sizeof(FVF::LIT));
    const nlc_cost::scope timer(cmd_list.context_id, cost);
    nlc_cost::sprites(cost, n / 4, screens, m2);
    cmd_list.set_Element(shader->E[0]);
    cmd_list.set_xform_world(Fidentity);
    cmd_list.set_Geometry(geom);
    static const shared_str s_class{"nlc_ptcl_class"};
    if (const ref_constant C = cmd_list.get_c(s_class))
        cmd_list.set_c(C._get(), 0.f, 0.f, 0.f, 0.f);
    static const shared_str s_camera{"nlc_hud_camera"}; // smoke on his hands is lit where he stands
    if (const ref_constant C = cmd_list.get_c(s_camera))
        cmd_list.set_c(C._get(), Device.vCameraPosition.x, Device.vCameraPosition.y, Device.vCameraPosition.z, 0.f);
    cmd_list.set_CullMode(CULL_NONE);
    cmd_list.Render(D3DPT_TRIANGLELIST, at, 0, n, 0, n / 2);
}

void ribbon(const SNlcFxRibbon& R, float& screens, float& m2, const Fvector& from)
{
    const float px = pixels_per_m(), aspect = float(Device.dwHeight) / float(Device.dwWidth);
    Fvector side_was{};
    for (size_t i = 0; i < R.pts.size(); ++i)
    {
        const SNlcFxPoint& P = R.pts[i];
        Fvector along, eye, side;
        along.sub(R.pts[std::min(i + 1, R.pts.size() - 1)].p, R.pts[i ? i - 1 : 0].p);
        eye.sub(from, P.p);
        side.crossproduct(along, eye);
        if (side.square_magnitude() < 1e-10f)
            side = i ? side_was : Device.vCameraRight;
        else
            side.normalize();
        if (i)
        {
            const SNlcFxPoint& Q = R.pts[i - 1];
            const u32 cq = color_rgba_f(R.color.r, R.color.g, R.color.b, Q.k), cp = color_rgba_f(R.color.r, R.color.g, R.color.b, P.k);
            FVF::LIT v[4];
            Fvector a;
            a.mad(Q.p, side_was, -Q.r);
            v[0].set(a, cq, Q.m, -1.f);
            a.mad(Q.p, side_was, Q.r);
            v[1].set(a, cq, Q.m, 1.f);
            a.mad(P.p, side, -P.r);
            v[2].set(a, cp, P.m, -1.f);
            a.mad(P.p, side, P.r);
            v[3].set(a, cp, P.m, 1.f);
            s_v.insert(s_v.end(), v, v + 4);

            Fvector seg, across;
            seg.sub(P.p, Q.p);
            const float d = std::max(eye.magnitude(), 0.2f);
            across.crossproduct(seg, eye);
            const float area = across.magnitude() / d * (P.r + Q.r);
            m2 += seg.magnitude() * (P.r + Q.r);
            screens += std::min(area * px * px / (d * d) * aspect, 1.f);
        }
        side_was = side;
    }
}

void sprite(const SNlcFxSprite& S, const SSheet& sheet, float& screens, float& m2, const Fvector& from = Device.vCameraPosition)
{
    const float s = _sin(S.rot), c = _cos(S.rot);
    Fvector right, top;
    right.mul(Device.vCameraRight, c * S.w * 0.5f).mad(Device.vCameraTop, -s * S.w * 0.5f);
    top.mul(Device.vCameraTop, c * S.h * 0.5f).mad(Device.vCameraRight, s * S.h * 0.5f);
    const float du = 1.f / float(sheet.columns), dv = 1.f / float(sheet.rows), u = float(S.frame % sheet.columns) * du, v = float(S.frame / sheet.columns) * dv;
    const float u0 = S.flip ? u + du : u, u1 = S.flip ? u : u + du;
    FVF::LIT q[4];
    Fvector a;
    a.sub(S.p, right).sub(top);
    q[0].set(a, S.color, u0, v + dv);
    a.sub(S.p, right).add(top);
    q[1].set(a, S.color, u0, v);
    a.add(S.p, right).sub(top);
    q[2].set(a, S.color, u1, v + dv);
    a.add(S.p, right).add(top);
    q[3].set(a, S.color, u1, v);
    s_v.insert(s_v.end(), q, q + 4);

    const float px = pixels_per_m(), d = std::max(S.p.distance_to(from), 0.2f);
    m2 += S.w * S.h;
    screens += std::min(S.w * S.h * px * px / (d * d) * float(Device.dwHeight) / float(Device.dwWidth), 1.f);
}

// One flat picture each, straight to the camera; what is in it nlc_eye.ps works out for every pixel. The furthest first
void soft(CBackend& cmd_list, ref_shader& shader, ref_geom& geom)
{
    const xr_vector<SNlcFxSoft>& all = nlc_fx().soft;
    if (all.empty() || !shader)
        return;
    s_order.clear();
    for (u32 i = 0; i < all.size(); ++i)
    {
        Fvector d;
        d.sub(all[i].p, Device.vCameraPosition);
        if (const float ahead = d.dotproduct(Device.vCameraDirection); ahead > 0.15f)
            s_order.emplace_back(ahead, i);
    }
    std::sort(s_order.begin(), s_order.end(), std::greater<>());
    static constexpr SSheet one{nullptr, nullptr, 1, 1, nlcCostEye};
    for (const auto& [ahead, i] : s_order)
    {
        const SNlcFxSoft& E = all[i];
        const float half = E.ball ? 3.6f * E.r + E.to.magnitude() : 2.1f * E.r;
        s_v.clear();
        float screens = 0.f, m2 = 0.f;
        sprite({E.p, 2.f * half, 2.f * half, 0.f, 0xffffffff, 0, 0, false}, one, screens, m2);
        u32 at;
        std::memcpy(RImplementation.Vertex.Lock(4, sizeof(FVF::LIT), at), s_v.data(), 4 * sizeof(FVF::LIT));
        RImplementation.Vertex.Unlock(4, sizeof(FVF::LIT));
        const nlc_cost::scope timer(cmd_list.context_id, nlcCostEye);
        nlc_cost::sprites(nlcCostEye, 1, screens, m2);
        cmd_list.set_Element(shader->E[0]);
        cmd_list.set_xform_world(Fidentity);
        cmd_list.set_Geometry(geom);
        cmd_list.set_c("nlc_ptcl_class", 0.f, 0.f, 0.f, 0.f);
        cmd_list.set_c("nlc_eye_at", E.p.x, E.p.y, E.p.z, E.r);
        cmd_list.set_c("nlc_eye_to", E.to.x, E.to.y, E.to.z, E.lit);
        cmd_list.set_c("nlc_eye_k", E.glow, E.suck, E.hole, E.white);
        cmd_list.set_c("nlc_eye_t", E.ball ? Device.fTimeGlobal : E.time, E.seed, float(nlc_fx().soft_fine), E.ball ? 1.f : 0.f);
        cmd_list.set_c("nlc_eye_calm", E.off.x, E.off.y, E.wisp, float(E.tips));
        cmd_list.set_c("nlc_eye_right", Device.vCameraRight.x, Device.vCameraRight.y, Device.vCameraRight.z, 0.f);
        cmd_list.set_c("nlc_eye_top", Device.vCameraTop.x, Device.vCameraTop.y, Device.vCameraTop.z, 0.f);
        cmd_list.set_c("nlc_eye_dent0", E.dents[0]);
        cmd_list.set_c("nlc_eye_dent1", E.dents[1]);
        cmd_list.set_c("nlc_eye_dent2", E.dents[2]);
        cmd_list.set_c("nlc_eye_dent3", E.dents[3]);
        cmd_list.set_CullMode(CULL_NONE);
        cmd_list.Render(D3DPT_TRIANGLELIST, at, 0, 4, 0, 2);
    }
}
} // namespace

void CRenderTarget::nlc_fx_create()
{
    s_nlc_fx_stream.create("particles\\nlc_stream");
    s_nlc_fx_beam.create("particles\\nlc_beam");
    s_nlc_fx_beam_hud.create("particles\\nlc_beam_hud");
    static_assert(std::extent_v<decltype(s_nlc_fx_sheet)> == SNlcFxSprite::sheets);
    for (u32 i = 0; i < SNlcFxSprite::sheets; ++i)
        s_nlc_fx_sheet[i].create(sheets[i].shader, sheets[i].texture);
    static_assert(std::extent_v<decltype(s_nlc_fx_hud)> == std::size(hud_sheets));
    for (u32 i = 0; i < std::size(hud_sheets); ++i)
        s_nlc_fx_hud[i].create(hud_sheets[i].shader, sheets[hud_sheets[i].sheet].texture);
    s_nlc_fx_soft.create("particles\\nlc_eye");
    s_nlc_fx_bend.create("particles\\nlc_fx_bend", "fx\\nlc_shield_noise");
    g_nlc_fx.create(FVF::F_LIT, RImplementation.Vertex.Buffer(), RImplementation.QuadIB);
}

void CRenderTarget::phase_nlc_fx(CBackend& cmd_list, bool scope)
{
    const SNlcFx& fx = nlc_fx();
    if (fx.sprites.empty() && fx.soft.empty() && !fx.ribbons_n && (scope || (!fx.hud_n && fx.hud_sprites.empty())))
        return;
    PIX_EVENT_CTX(cmd_list, nlc_fx);

    // the forward targets again: the rain and the lightning before the particles may have left others
    u_setrt(cmd_list, rt_Generic_0, scope ? nullptr : rt_heat._get(), nullptr, nullptr, rt_Base_Depth->pZRT[cmd_list.context_id]);
    RImplementation.rmNormal(cmd_list);
    cmd_list.set_Stencil(FALSE);
    cmd_list.set_ColorWriteEnable();
    cmd_list.set_xform_view(Device.mView);
    cmd_list.set_xform_project(Device.mProject);

    auto sprites_of = [&](u8 sheet) {
        s_order.clear();
        for (u32 i = 0; i < fx.sprites.size(); ++i)
            if (fx.sprites[i].sheet == sheet)
            {
                Fvector d;
                d.sub(fx.sprites[i].p, Device.vCameraPosition);
                const float ahead = d.dotproduct(Device.vCameraDirection);
                if (ahead > -fx.sprites[i].h)
                    s_order.emplace_back(ahead, i);
            }
        std::sort(s_order.begin(), s_order.end(), std::greater<>()); // the furthest first
        if (s_order.size() > MAX_QUADS)
            s_order.erase(s_order.begin(), s_order.end() - MAX_QUADS);
        s_v.clear();
        float screens = 0.f, m2 = 0.f;
        for (const auto& [d, i] : s_order)
            sprite(fx.sprites[i], sheets[sheet], screens, m2);
        draw(cmd_list, s_nlc_fx_sheet[sheet], g_nlc_fx, sheets[sheet].cost, screens, m2);
    };
    auto ribbons_of = [&](bool arc, ref_shader& shader, u8 cost) {
        s_v.clear();
        float screens = 0.f, m2 = 0.f;
        for (u32 i = 0; i < fx.ribbons_n; ++i)
            if (fx.ribbons[i].arc == arc && s_v.size() / 4 + fx.ribbons[i].pts.size() < MAX_QUADS)
                ribbon(fx.ribbons[i], screens, m2, Device.vCameraPosition);
        draw(cmd_list, shader, g_nlc_fx, cost, screens, m2);
    };

    sprites_of(SNlcFxSprite::grit);
    sprites_of(SNlcFxSprite::smoke);
    soft(cmd_list, s_nlc_fx_soft, g_nlc_fx);
    for (const u8 sheet : {u8(SNlcFxSprite::foot), u8(SNlcFxSprite::long_), u8(SNlcFxSprite::tall)})
        sprites_of(sheet);
    ribbons_of(false, s_nlc_fx_stream, nlcCostStream);
    sprites_of(SNlcFxSprite::spark);
    ribbons_of(true, s_nlc_fx_beam, nlcCostArc);

    if (!scope && (fx.hud_n || !fx.hud_sprites.empty())) // over his hands: their camera stands in the origin, their depth lies before everything else
    {
        const CHUDTransformHelper hud(cmd_list, true, true);
        RImplementation.rmNear(cmd_list);
        for (u32 k = 0; k < std::size(hud_sheets); ++k)
        {
            s_order.clear();
            for (u32 i = 0; i < fx.hud_sprites.size(); ++i)
                if (fx.hud_sprites[i].sheet == hud_sheets[k].sheet)
                    s_order.emplace_back(fx.hud_sprites[i].p.dotproduct(Device.vCameraDirection), i);
            std::sort(s_order.begin(), s_order.end(), std::greater<>());
            const SSheet& sheet = sheets[hud_sheets[k].sheet];
            s_v.clear();
            float all = 0.f, area = 0.f;
            for (const auto& [d, i] : s_order)
                sprite(fx.hud_sprites[i], sheet, all, area, Fvector{});
            draw(cmd_list, s_nlc_fx_hud[k], g_nlc_fx, sheet.cost, all, area);
        }
        s_v.clear();
        float screens = 0.f, m2 = 0.f;
        for (u32 i = 0; i < fx.hud_n; ++i)
            if (s_v.size() / 4 + fx.hud[i].pts.size() < MAX_QUADS)
                ribbon(fx.hud[i], screens, m2, Fvector{});
        draw(cmd_list, s_nlc_fx_beam_hud, g_nlc_fx, nlcCostArc, screens, m2);
        RImplementation.rmNormal(cmd_list);
    }

    cmd_list.set_CullMode(CULL_CCW);
}

bool CRenderTarget::nlc_fx_bends()
{
    for (const SNlcFxBend& B : nlc_fx().bends)
    {
        Fvector d;
        d.sub(B.p, Device.vCameraPosition);
        if (B.k > 0.01f && RImplementation.ViewBase.testSphere_dirty(B.p, B.r) && d.dotproduct(Device.vCameraDirection) > -B.r)
            return true;
    }
    return false;
}

// the caller has set the mask of the distortions, the depth buffer is the scene's
void CRenderTarget::nlc_fx_distort(CBackend& cmd_list)
{
    const xr_vector<SNlcFxBend>& bends = nlc_fx().bends;
    if (bends.empty())
        return;
    PIX_EVENT_CTX(cmd_list, nlc_fx_distort);
    cmd_list.set_xform_view(Device.mView);
    cmd_list.set_xform_project(Device.mProject);
    s_v.clear();
    float screens = 0.f, m2 = 0.f;
    static constexpr SSheet one{nullptr, nullptr, 1, 1, nlcCostHaze};
    for (const SNlcFxBend& B : bends)
        if (B.k > 0.01f && s_v.size() / 4 < 64)
        {
            const u32 color = B.twist > 0.f ? color_rgba_f(std::min(B.r / 4.f, 1.f), 0.5f, std::min(B.twist / 2.5f, 1.f), std::min(B.k, 1.f)) :
                                              color_rgba_f(std::clamp(B.shift * 4.f, 0.f, 1.f), B.ring ? 1.f : 0.f, std::clamp(B.beat, 0.f, 1.f), std::min(B.k, 1.f));
            sprite({B.p, 2.f * B.r, 2.f * B.r, 0.f, color, 0, 0, false}, one, screens, m2);
        }
    draw(cmd_list, s_nlc_fx_bend, g_nlc_fx, nlcCostHaze, screens, m2);
    cmd_list.set_CullMode(CULL_CCW);
}

// the edge of the picture while a hidden poltergeist senses the player ( docs/POLTERGEIST_DESIGN.md 2b, values from poltergeist_sense.cpp )
void CRenderTarget::phase_nlc_sense(CBackend& cmd_list)
{
    const SNlcSense& S = nlc_fx().sense;
    if (S.bright <= 0.004f || (S.reach <= 0.004f && S.beat <= 0.004f))
        return;
    PIX_EVENT(phase_nlc_sense);
    const nlc_cost::scope timer(cmd_list.context_id, nlcCostSense);
    const Fvector4 a{S.reach, S.bright, S.beat, S.fire}, b{S.steps, S.moving, S.time, S.width};
    RenderScreenTriangle(cmd_list, rt_Generic_combine, s_nlc_sense->E[0], [&]() {
        cmd_list.set_c("nlc_sense", a);
        cmd_list.set_c("nlc_sense_2", b);
        cmd_list.set_c("nlc_lens", m_nlc_lens);
    });
    HW.get_context(cmd_list.context_id)->CopyResource(rt_Postprocess_0->pSurface, rt_Generic_combine->pSurface);
}
