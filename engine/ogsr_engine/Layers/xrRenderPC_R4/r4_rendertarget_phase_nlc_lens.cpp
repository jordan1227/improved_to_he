#include "stdafx.h"
#include "../../xr_3da/igame_persistent.h"
#include "../../xr_3da/nlc_lens.h"
#include "../../xr_3da/IGame_Level.h"
#include "../../xr_3da/xr_object.h"

// NLC: the threads of a Flytrap and the wrong memory of a Matrix ( docs/ANOMALY_VISUALS_DESIGN.md 5.32 ), nlc_lens.ps. They work on the finished picture
// after the anti-aliasing ( display size, so thin lines stay thin ) and before the lens of a scope, blur and depth of field. One draw per zone, only
// where it is on the screen. The Matrix also reads three older pictures of half the size; they are kept only while one is in view.
// Not in the view of a true PiP scope and not with thermal vision

namespace
{
constexpr float KEEP = 0.35f; // s from one kept picture to the next

struct Item
{
    SNlcLens* z;
    float dist; // m from the camera to its middle
    Irect rect;
};

// the rectangle of the screen a sphere is in; false = it is not on the screen
bool screen_rect(const Fvector& c, float R, float W, float H, Irect& rc)
{
    rc = Irect{0, 0, int(W), int(H)};
    if (Device.vCameraPosition.distance_to(c) <= R * 1.75f) // a corner of its box may be behind the camera
        return true;
    const Fmatrix& M = Device.mFullTransform;
    float x0 = flt_max, y0 = flt_max, x1 = -flt_max, y1 = -flt_max;
    for (u32 i = 0; i < 8; ++i)
    {
        const Fvector v{c.x + ((i & 1) ? R : -R), c.y + ((i & 2) ? R : -R), c.z + ((i & 4) ? R : -R)};
        const float cx = v.x * M._11 + v.y * M._21 + v.z * M._31 + M._41;
        const float cy = v.x * M._12 + v.y * M._22 + v.z * M._32 + M._42;
        const float cw = v.x * M._14 + v.y * M._24 + v.z * M._34 + M._44;
        if (cw <= 0.05f)
            return true;
        const float sx = (cx / cw * 0.5f + 0.5f) * W, sy = (0.5f - cy / cw * 0.5f) * H;
        x0 = std::min(x0, sx);
        x1 = std::max(x1, sx);
        y0 = std::min(y0, sy);
        y1 = std::max(y1, sy);
    }
    rc.x1 = int(std::clamp(x0 - 2.f, 0.f, W));
    rc.y1 = int(std::clamp(y0 - 2.f, 0.f, H));
    rc.x2 = int(std::clamp(x1 + 3.f, 0.f, W));
    rc.y2 = int(std::clamp(y1 + 3.f, 0.f, H));
    return rc.x2 > rc.x1 && rc.y2 > rc.y1;
}

int tier_of(const SNlcLens& z) { return std::clamp(z.tier, 0, 2); }

// one clock for every Matrix: he comes in one of those the player looks at. After a while without any he waits a little, not to stand there at the first look
void figure_clock(const xr_vector<Item>& items, const SNlcLensCfg& cfg, float now)
{
    static float next = -1.f, looked = -1000.f, was = 0.f;
    if (now < was) // another level or a load
        next = looked = -1000.f;
    was = now;
    static xr_vector<SNlcLens*> may;
    may.clear();
    for (const Item& it : items)
    {
        const SNlcLens& z = *it.z;
        Fvector to;
        to.sub(z.c, Device.vCameraPosition);
        if (z.kind == eNlcLensMatrix && z.on && z.k > 0.9f && it.dist < 25.f && cfg.figure[tier_of(z)].y > 0.f && (it.dist < z.r || to.dotproduct(Device.vCameraDirection) > it.dist * 0.88f))
            may.push_back(it.z);
    }
    if (may.empty())
        return;
    if (now - looked > 2.f)
        next = std::max(next, now + ::Random.randF(3.f, 12.f));
    looked = now;
    if (now < next)
        return;
    SNlcLens& z = *may[::Random.randI(int(may.size()))];
    const float a = ::Random.randF(0.f, PI_MUL_2), r = ::Random.randF(0.15f, 0.5f) * z.r; // where he stands
    const float x = std::cos(a) * r, y = std::sin(a) * r;
    z.foot = {z.ground.x + x, z.ground.y - (z.up.x * x + z.up.z * y) / std::max(z.up.y, 0.5f), z.ground.z + y};
    z.man_at = now;
    const Fvector2& pause = cfg.figure[tier_of(z)];
    next = now + (pause.y > pause.x ? ::Random.randF(pause.x, pause.y) : pause.x);
}

// he is there for a blink, gone, and there once more for less than that. How much of him is there now
// 0 .. 1 how old he is, -1 = nobody is there
float figure(const SNlcLens& z, float lasts, float now)
{
    const float t = (now - z.man_at) / lasts;
    return t >= 0.f && t < 1.f ? t : -1.f;
}

constexpr float WIDE = 1.2f; // a Matrix is uneven and reaches beyond its ball here and there
} // namespace

void CRenderTarget::nlc_lens_create(u32 w, u32 h)
{
    for (u32 i = 0; i < 3; ++i)
    {
        string64 name;
        xr_sprintf(name, "$user$nlc_lens_%u", i);
        rt_nlc_lens[i].create(name, std::max(w / 2, 1u), std::max(h / 2, 1u), DXGI_FORMAT_R16G16B16A16_FLOAT);
        nlc_lens_kept[i] = -1000.f;
    }
    for (u32 i = 0; i < NLC_GHOSTS; ++i)
    {
        string64 name;
        xr_sprintf(name, "$user$nlc_ghost_%u", i);
        rt_nlc_ghost[i].create(name, w, h, DXGI_FORMAT_R16G16B16A16_FLOAT);
        nlc_ghost_cam[i].at = -1000.f;
    }
    s_nlc_lens.create("nlc_lens");
    rt_nlc_ghost_albedo.create("$user$nlc_ghost_albedo", rt_Color->dwWidth, rt_Color->dwHeight, rt_Color->fmt);
    nlc_ghost_albedo_frame = 0;
    s_nlc_ghost.create("nlc_ghost");
}

// a picture of a phantom will be kept in this frame: the weapon may hide half of it, so its own colours and depth are taken before that is drawn
void CRenderTarget::nlc_ghost_world(CBackend& cmd_list)
{
    if (!ps_nlc_lens || !rt_nlc_ghost_albedo || !rt_ssfx_pos_world || ssfx_pos_world_frame != Device.dwFrame)
        return;
    const auto& all = nlc_ghosts();
    if (std::none_of(all.begin(), all.end(), [](const SNlcGhost& g) { return g.at < 0.f && Device.fTimeGlobal - g.asked <= 0.3f; }))
        return;
    HW.get_context(cmd_list.context_id)->CopyResource(rt_nlc_ghost_albedo->pSurface, rt_Color->pSurface);
    nlc_ghost_albedo_frame = Device.dwFrame;
}

// the pictures somebody asked for, and what is left of the older ones. Before the zones are drawn: it is kept as it was seen without them
void CRenderTarget::nlc_ghosts_draw(CBackend& cmd_list, float W, float H, float now)
{
    auto& all = nlc_ghosts();
    if (all.empty())
        return;
    const Fvector2 span = nlc_lens_cfg().ghost;
    const float world = rt_ssfx_pos_world && ssfx_pos_world_frame == Device.dwFrame ? 1.f : 0.f;
    for (const SNlcGhost& g : all)
        if (g.at < 0.f && now - g.asked > 0.3f)
            Msg("~ [phantom] %u is gone, no picture of it", g.id);
    all.erase(std::remove_if(all.begin(), all.end(),
                  [&](const SNlcGhost& g) { return !ps_nlc_lens || span.y <= 0.f || now < g.asked || (g.at >= 0.f ? now - g.at > g.lasts : now - g.asked > 0.3f); }),
        all.end());

    Fvector right, top;
    right.set(Device.vCameraRight).mul(1.f / Device.mProject._11);
    top.set(Device.vCameraTop).mul(1.f / Device.mProject._22);
    int fresh = -1;
    for (size_t n = 0; n < all.size();)
    {
        SNlcGhost& g = all[n];
        Irect rc;
        if (g.at >= 0.f)
        {
            ++n;
            continue;
        }
        if (Device.vCameraPosition.distance_to(g.c) > 80.f || !RImplementation.ViewBase.testSphere_dirty(g.c, g.r) || !screen_rect(g.c, g.r, W, H, rc))
        {
            Msg("~ [phantom] %u is gone, not on the screen", g.id);
            all.erase(all.begin() + n); // nobody sees it go
            continue;
        }
        if (fresh < 0) // one picture for all who go now; the oldest gives way, with those in it
        {
            fresh = 0;
            for (u32 i = 1; i < NLC_GHOSTS; ++i)
                if (nlc_ghost_cam[i].at < nlc_ghost_cam[fresh].at)
                    fresh = int(i);
            for (SNlcGhost& other : all)
                if (other.at >= 0.f && other.slot == fresh)
                    other.at = now - other.lasts - 1.f;
            const float albedo = world > 0.f && nlc_ghost_albedo_frame == Device.dwFrame ? 1.f : 0.f;
            RenderScreenTriangle(cmd_list, rt_nlc_ghost[fresh], s_nlc_ghost->E[0], [&]() { cmd_list.set_c("ghost_world", world, albedo, 0.f, 0.f); });
            nlc_ghost_cam[fresh] = {Device.vCameraPosition, right, top, Device.vCameraDirection, now};
        }
        g.slot = fresh;
        g.at = now;
        g.lasts = std::max(::Random.randF(span.x, span.y), 0.1f);
        Msg("~ [phantom] %u is gone, afterimage at %.1f m, size %.1f m, %.1f s%s", g.id, Device.vCameraPosition.distance_to(g.c), g.r, g.lasts,
            nlc_ghost_albedo_frame == Device.dwFrame ? "" : ", what the weapon covers is missing");
        ++n;
    }

    ID3D11DeviceContext* ctx = HW.get_context(cmd_list.context_id);
    const Fvector &eye = Device.vCameraPosition, &fwd = Device.vCameraDirection;
    for (const SNlcGhost& g : all)
    {
        const float age = (now - g.at) / g.lasts;
        Irect rc;
        if (g.at < 0.f || age >= 1.f || age <= 0.f || !RImplementation.ViewBase.testSphere_dirty(Fvector(g.c), g.r * 1.4f) || !screen_rect(g.c, g.r * 1.4f, W, H, rc))
            continue;
        const auto& cam = nlc_ghost_cam[g.slot];
        const Fvector o{cam.eye.x - eye.x, cam.eye.y - eye.y, cam.eye.z - eye.z}; // small numbers for the shader
        RenderScreenTriangle(cmd_list, rt_Generic_combine, s_nlc_ghost->E[2 + g.slot], [&]() {
            cmd_list.set_Scissor(&rc);
            cmd_list.set_c("lens_res", W, H, Device.mProject._22, float(g.id % 97));
            cmd_list.set_c("lens_right", right.x, right.y, right.z, 0.f);
            cmd_list.set_c("lens_top", top.x, top.y, top.z, 0.f);
            cmd_list.set_c("lens_fwd", fwd.x, fwd.y, fwd.z, 0.f);
            cmd_list.set_c("ghost_zone", g.c.x - eye.x, g.c.y - eye.y, g.c.z - eye.z, g.r);
            cmd_list.set_c("ghost_eye", o.x, o.y, o.z, age);
            cmd_list.set_c("ghost_right", cam.right.x, cam.right.y, cam.right.z, g.lasts);
            cmd_list.set_c("ghost_world", world, 0.f, 0.f, 0.f);
            cmd_list.set_c("ghost_top", cam.top.x, cam.top.y, cam.top.z, 0.f);
            cmd_list.set_c("ghost_fwd", cam.fwd.x, cam.fwd.y, cam.fwd.z, 0.f);
        });
        cmd_list.set_Scissor(nullptr);
        const D3D11_BOX box{UINT(rc.x1), UINT(rc.y1), 0, UINT(rc.x2), UINT(rc.y2), 1};
        ctx->CopySubresourceRegion(rt_Postprocess_0->pSurface, 0, box.left, box.top, 0, rt_Generic_combine->pSurface, 0, &box);
    }
}

// phantoms that slip out of their own shape: over the finished picture, where the body is now
void CRenderTarget::nlc_tells_draw(CBackend& cmd_list, float W, float H, float now)
{
    auto& all = nlc_tells();
    all.erase(std::remove_if(all.begin(), all.end(), [&](const SNlcTell& t) { return !ps_nlc_lens || now < t.at || now - t.at >= NLC_TELL_TIME; }), all.end());
    if (all.empty() || !g_pGameLevel)
        return;
    Fvector right, top;
    right.set(Device.vCameraRight).mul(1.f / Device.mProject._11);
    top.set(Device.vCameraTop).mul(1.f / Device.mProject._22);
    const Fvector &eye = Device.vCameraPosition, &fwd = Device.vCameraDirection;
    const float world = rt_ssfx_pos_world && ssfx_pos_world_frame == Device.dwFrame ? 1.f : 0.f;
    for (const SNlcTell& t : all)
    {
        const CObject* O = g_pGameLevel->Objects.net_Find(t.id);
        if (!O || O->getDestroy() || !O->Visual())
            continue;
        Fvector c;
        O->Center(c);
        const float r = std::clamp(O->Radius() * 1.05f, 0.5f, 3.5f);
        Irect rc;
        if (eye.distance_to(c) > 60.f || !RImplementation.ViewBase.testSphere_dirty(c, r * 1.4f) || !screen_rect(c, r * 1.4f, W, H, rc))
            continue;
        // its own box, and only while something of it can be seen: walls and bushes beside it stay as they are
        Fbox own;
        own.set(O->Visual()->getVisData().box);
        const Fmatrix& M = O->XFORM();
        Fvector half, mid, head;
        own.getradius(half);
        own.getcenter(mid);
        M.transform_tiny(mid);
        head.set(mid.x, mid.y + half.y * 0.7f, mid.z);
        const auto blocked = [&](const Fvector& to) {
            Fvector dir;
            dir.sub(to, eye);
            const float far_ = dir.magnitude();
            if (far_ < 0.5f)
                return false;
            dir.div(far_);
            return !!g_pGameLevel->ObjectSpace.RayTest(eye, dir, far_ - 0.3f, collide::rqtStatic, nullptr, nullptr);
        };
        if (blocked(mid) && blocked(head))
            continue;
        const float age = (now - t.at) / NLC_TELL_TIME;
        RenderScreenTriangle(cmd_list, rt_Generic_combine, s_nlc_ghost->E[1], [&]() {
            cmd_list.set_Scissor(&rc);
            cmd_list.set_c("lens_res", W, H, Device.mProject._22, float(t.id % 97));
            cmd_list.set_c("lens_right", right.x, right.y, right.z, 0.f);
            cmd_list.set_c("lens_top", top.x, top.y, top.z, 0.f);
            cmd_list.set_c("lens_fwd", fwd.x, fwd.y, fwd.z, 0.f);
            cmd_list.set_c("ghost_zone", c.x - eye.x, c.y - eye.y, c.z - eye.z, r);
            cmd_list.set_c("ghost_tell", age, t.k, O->Position().y - eye.y, mid.y + half.y - eye.y);
            cmd_list.set_c("ghost_side", M.i.x, M.i.y, M.i.z, std::min(half.x, 1.5f) + 0.08f);
            cmd_list.set_c("ghost_ahead", M.k.x, M.k.y, M.k.z, std::min(half.z, 2.5f) + 0.08f);
            cmd_list.set_c("ghost_mid", mid.x - eye.x, mid.y - eye.y, mid.z - eye.z, 0.f);
            cmd_list.set_c("ghost_world", world, 0.f, 0.f, 0.f);
        });
        cmd_list.set_Scissor(nullptr);
        const D3D11_BOX box{UINT(rc.x1), UINT(rc.y1), 0, UINT(rc.x2), UINT(rc.y2), 1};
        HW.get_context(cmd_list.context_id)->CopySubresourceRegion(rt_Postprocess_0->pSurface, 0, box.left, box.top, 0, rt_Generic_combine->pSurface, 0, &box);
    }
}

void CRenderTarget::phase_nlc_lens(CBackend& cmd_list)
{
    ps_nlc_lens_stat.x = ps_nlc_lens_stat.y = 0.f;
    auto& all = nlc_lens_all();
    if ((all.empty() && nlc_ghosts().empty() && nlc_tells().empty()) || !s_nlc_lens || !s_nlc_ghost || !g_pGamePersistent)
        return;

    const SNlcLensCfg& cfg = nlc_lens_cfg();
    const float W = float(rt_Postprocess_0->dwWidth), H = float(rt_Postprocess_0->dwHeight), now = Device.fTimeGlobal;
    nlc_ghosts_draw(cmd_list, W, H, now); // before the tells: a picture is kept without them
    nlc_tells_draw(cmd_list, W, H, now);
    const float step = std::min(Device.fTimeDelta, 0.1f) / 1.2f;
    static xr_vector<Item> items;
    items.clear();
    for (SNlcLens& z : all)
    {
        z.k = std::clamp(z.k + (z.on ? step : -step), 0.f, 1.f);
        const float dist = Device.vCameraPosition.distance_to(z.c);
        Irect rc;
        const float r = z.kind == eNlcLensMatrix ? z.r * WIDE : z.r;
        if (!ps_nlc_lens || z.k <= 0.f || z.r < 0.1f || dist - z.r >= cfg.gone[z.kind] || !RImplementation.ViewBase.testSphere_dirty(z.c, r) || !screen_rect(z.c, r, W, H, rc))
            continue;
        items.push_back({&z, dist, rc});
    }
    if (items.empty())
        return;
    // the nearest of them, the farthest one first
    constexpr size_t MOST = 8;
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.dist < b.dist; });
    if (items.size() > MOST)
        items.resize(MOST);
    std::reverse(items.begin(), items.end());
    figure_clock(items, cfg, now);

    PIX_EVENT_CTX(cmd_list, nlc_lens);
    ID3D11DeviceContext* ctx = HW.get_context(cmd_list.context_id);

    // the older pictures, before anything is drawn over this one. Too old ( none was in view ): all of them anew
    if (std::any_of(items.begin(), items.end(), [](const Item& it) { return it.z->kind == eNlcLensMatrix; }))
    {
        const u32 last = nlc_lens_last;
        const float age = now - nlc_lens_kept[last];
        const bool anew = age > KEEP * 3.f || age < 0.f;
        if (anew || age >= KEEP)
            for (u32 n = 0; n < (anew ? 3u : 1u); ++n)
            {
                nlc_lens_last = (nlc_lens_last + 1) % 3;
                RenderScreenTriangle(cmd_list, rt_nlc_lens[nlc_lens_last], s_nlc_lens->E[1]);
                nlc_lens_vp[nlc_lens_last] = Device.mFullTransform;
                nlc_lens_kept[nlc_lens_last] = now;
                ps_nlc_lens_stat.z += 1.f;
            }
    }

    Fvector right, top;
    right.set(Device.vCameraRight).mul(1.f / Device.mProject._11);
    top.set(Device.vCameraTop).mul(1.f / Device.mProject._22);
    const Fvector& fwd = Device.vCameraDirection;
    const float time = std::fmod(now, 3600.f);
    const float between = std::clamp((now - nlc_lens_kept[nlc_lens_last]) / KEEP, 0.f, 1.f);

    for (const Item& it : items)
    {
        SNlcLens& z = *it.z;
        const float touched = now - z.touched;
        const bool wave = z.kind == eNlcLensFlytrap && touched >= 0.f && touched < 8.f;
        const float man = z.kind == eNlcLensMatrix && it.dist < 25.f ? figure(z, cfg.figure_time, now) : -1.f;
        Irect rc = it.rect;
        RenderScreenTriangle(cmd_list, rt_Generic_combine, s_nlc_lens->E[0], [&]() {
            cmd_list.set_Scissor(&rc);
            cmd_list.set_c("lens_res", W, H, Device.mProject._22, time);
            cmd_list.set_c("lens_right", right.x, right.y, right.z, 0.f);
            cmd_list.set_c("lens_top", top.x, top.y, top.z, 0.f);
            cmd_list.set_c("lens_fwd", fwd.x, fwd.y, fwd.z, 0.f);
            cmd_list.set_c("lens_zone", z.c.x, z.c.y, z.c.z, z.r);
            cmd_list.set_c("lens_kind", float(z.kind), float(cfg.look[z.kind]), cfg.strength[z.kind][tier_of(z)], z.k);
            if (z.kind == eNlcLensMatrix) // its shape
                cmd_list.set_c("lens_touch", float(z.id % 251) * 0.61f, float(tier_of(z)), 0.f, -1.f);
            else
                cmd_list.set_c("lens_touch", z.touch.x, z.touch.y, z.touch.z, wave ? touched : -1.f);
            cmd_list.set_c("lens_man", z.foot.x, z.foot.y, z.foot.z, man >= 0.f ? z.k : 0.f);
            cmd_list.set_c("lens_far", cfg.gone[z.kind], float(nlc_lens_last), between, std::max(man, 0.f));
            cmd_list.set_c("lens_vp0", nlc_lens_vp[0]);
            cmd_list.set_c("lens_vp1", nlc_lens_vp[1]);
            cmd_list.set_c("lens_vp2", nlc_lens_vp[2]);
        });
        cmd_list.set_Scissor(nullptr);
        const D3D11_BOX box{UINT(rc.x1), UINT(rc.y1), 0, UINT(rc.x2), UINT(rc.y2), 1};
        ctx->CopySubresourceRegion(rt_Postprocess_0->pSurface, 0, box.left, box.top, 0, rt_Generic_combine->pSurface, 0, &box);
        ps_nlc_lens_stat.x += 1.f;
        ps_nlc_lens_stat.y += float((rc.x2 - rc.x1) * (rc.y2 - rc.y1)) / (W * H);
    }
}
