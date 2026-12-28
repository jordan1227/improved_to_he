#include "stdafx.h"
#include "../xrRender/Debug/nlcCost.h" // NLC

// NLC: r_nlc_cost; the six parts of a point light with shadows count as their light
static u8 nlc_cost_of(const light* L) { return L->ssfx_parent ? L->ssfx_parent->nlc_cost : L->nlc_cost; }

static bool check_grass_shadow(const light* L, const CFrustum& VB)
{
    // Inside the range?
    if (L->vis.distance > ps_ssfx_grass_shadows.z)
        return false;

    // Is in view? L->vis.visible?
    u32 mask = 0xff;
    if (!VB.testSphere(L->position, L->range * 0.6f, mask))
        return false;

    return true;
}

struct light_ctx
{
    u32 context_id{CHW::INVALID_CONTEXT_ID};
    u32 curr{};
    xr_vector<light*> lights;
};

//////////////////////////////////////////////////////////////////////////
// NLC (Quark port): static-lamp shadow cache ( docs/QUARK_PERF_PORT_DESIGN.md item 5, neXt-Ray C4 ).
// A shadowed face ( spot light, or one of the 6 OMNIPART faces of a point light ) that holds still owns a slot of one cache page. Its static
// casters are drawn into the slot once; each frame the slot is copied into the face's rect of the atlas ( rt_smap_lights ) and only trees and
// dynamic casters ( NPCs, physics props, doors, the HUD body ) and grass are drawn on top. Keyed by X.S.combine and X.S.size ( any move, turn,
// range, cone or size change of the light gives a new key ); rebuilt when the camera distance * FOV drifts 15 % ( static culling and LOD
// follow it ); LRU by used_frame. Slots are given out on the main thread before the faces are dispatched; the slot fill, the copy and the
// dynamic casters are recorded in the face's own deferred context, in that order.
// A depth-stencil view can not be cleared or copied in part ( CopySubresourceRegion copies only whole depth subresources ): one triangle over the
// viewport writes far depth ( clear ) or the slot's depth through SV_Depth ( copy ), drawn with raw D3D calls, then the backend's caches dropped.
//////////////////////////////////////////////////////////////////////////
int ps_r__light_shadow_cache = 0; // NLC (Quark port): console r__light_shadow_cache, default off, live ( a toggle drops every slot )

extern float ps_r__LOD_k;

namespace light_smap_cache
{
namespace
{
constexpr u32 cell_texels = 128;
constexpr u32 page_w = 4096; // D24S8: 4096 x 2048 x 4 bytes = 32 MB, created only while the switch is on
constexpr u32 page_h = 2048;
constexpr u32 grid_w = page_w / cell_texels;
constexpr u32 grid_h = page_h / cell_texels;
constexpr float rebuild_band = 0.15f;

using cache_t = light::smap_cache_t;

light* owners[grid_w * grid_h]{};

ID3D11Texture2D* page{};
ID3D11DepthStencilView* page_dsv{};
ID3D11ShaderResourceView* page_srv{};
ID3D11VertexShader* tri_vs{};
ID3D11PixelShader* copy_ps{};
ID3D11Buffer* copy_cb[R__NUM_CONTEXTS]{};
ID3D11DepthStencilState* depth_always{};
ID3D11RasterizerState* raster_plain{};

bool create_failed{}; // logged once, not retried until the next shutdown ( device reset, level unload, toggle )
bool too_big_logged{};
bool active{}; // this frame
int last_switch{};
u32 frame{u32(-1)};

// Settings the cached depth depends on: a change drops every slot's content
struct settings_t
{
    u64 ls_flags; // r2_ls_flags, static caster switches and smapvis: first, so the struct has no padding for memcmp
    float slope_bias, slope_bias_clamp, lod_k, ssa_discard, glod_start, glod_end, cascade_far;
    int static_geom, shadow_geom;
    u32 smapsize;
} settings{};
static_assert(sizeof(settings_t) == 48, "settings_t must have no padding ( compared with memcmp )");

std::atomic<u32> n_reused, n_rendered, n_volatile, n_no_slot, n_moved;

void release_resources()
{
    _RELEASE(page_srv);
    _RELEASE(page_dsv);
    _RELEASE(page);
    _RELEASE(tri_vs);
    _RELEASE(copy_ps);
    for (auto& cb : copy_cb)
        _RELEASE(cb);
    _RELEASE(depth_always);
    _RELEASE(raster_plain);
}

void create()
{
    static constexpr char tri_vs_src[] = "float4 main(uint id : SV_VertexID) : SV_Position"
                                         "{ return float4(float2((id << 1) & 2, id & 2) * float2(2, -2) + float2(-1, 1), 1, 1); }";
    static constexpr char copy_ps_src[] = "Texture2D<float> s_cache : register(t0); cbuffer c : register(b0) { int4 offset; };"
                                          "float main(float4 p : SV_Position) : SV_Depth { return s_cache.Load(int3(int2(p.xy) + offset.xy, 0)); }";

    const auto compile = [](const char* src, const size_t len, const char* profile) -> ID3DBlob* {
        ID3DBlob* code{};
        ID3DBlob* errors{};
        const HRESULT hr = D3DCompile(src, len, nullptr, nullptr, nullptr, "main", profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
        if (FAILED(hr) && errors)
            Msg("! [smap cache] shader compile: %s", static_cast<const char*>(errors->GetBufferPointer()));
        _RELEASE(errors);
        return SUCCEEDED(hr) ? code : nullptr;
    };

    bool ok = true;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = page_w;
    desc.Height = page_h;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R24G8_TYPELESS; // as rt_smap_lights
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    ok = ok && SUCCEEDED(HW.pDevice->CreateTexture2D(&desc, nullptr, &page));

    if (ok)
    {
        D3D11_DEPTH_STENCIL_VIEW_DESC dsv{};
        dsv.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        dsv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        ok = SUCCEEDED(HW.pDevice->CreateDepthStencilView(page, &dsv, &page_dsv));

        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srv.Texture2D.MipLevels = 1;
        ok = ok && SUCCEEDED(HW.pDevice->CreateShaderResourceView(page, &srv, &page_srv));
    }

    if (ok)
    {
        if (ID3DBlob* code = compile(tri_vs_src, sizeof(tri_vs_src) - 1, "vs_4_0"))
        {
            ok = SUCCEEDED(HW.pDevice->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &tri_vs));
            code->Release();
        }
        else
            ok = false;
    }
    if (ok)
    {
        if (ID3DBlob* code = compile(copy_ps_src, sizeof(copy_ps_src) - 1, "ps_4_0"))
        {
            ok = SUCCEEDED(HW.pDevice->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &copy_ps));
            code->Release();
        }
        else
            ok = false;
    }
    if (ok)
    {
        // One per context: the faces of a batch are recorded on several threads at once
        D3D11_BUFFER_DESC cb{16, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0};
        for (auto& b : copy_cb)
            ok = ok && SUCCEEDED(HW.pDevice->CreateBuffer(&cb, nullptr, &b));
    }
    if (ok)
    {
        D3D11_DEPTH_STENCIL_DESC depth{};
        depth.DepthEnable = TRUE;
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
        ok = SUCCEEDED(HW.pDevice->CreateDepthStencilState(&depth, &depth_always));

        D3D11_RASTERIZER_DESC raster{};
        raster.FillMode = D3D11_FILL_SOLID;
        raster.CullMode = D3D11_CULL_NONE;
        raster.DepthClipEnable = TRUE; // no depth bias: the slot already holds biased depth
        ok = ok && SUCCEEDED(HW.pDevice->CreateRasterizerState(&raster, &raster_plain));
    }

    if (!ok)
    {
        release_resources();
        create_failed = true;
        Msg("! [smap cache] r__light_shadow_cache: could not create the cache page or its shaders, every face is drawn the usual way");
        return;
    }

    Msg("* [smap cache] page %ux%u D24S8 (%u MB), %ux%u cells of %u texels", page_w, page_h, page_w * page_h * 4 / (1024 * 1024), grid_w, grid_h, cell_texels);
}

void release(light* L)
{
    cache_t& C = L->smap_cache;
    if (C.cell != u32(-1))
    {
        for (u32 y = 0; y < C.cells; ++y)
            for (u32 x = 0; x < C.cells; ++x)
            {
                light*& owner = owners[C.cell + y * grid_w + x];
                if (owner == L)
                    owner = nullptr;
            }
    }
    C.cell = u32(-1);
    C.cells = 0;
    C.valid = false;
    C.static_casters = false;
    C.trees.clear();
}

void invalidate_all()
{
    for (light* owner : owners)
        if (owner)
            owner->smap_cache.valid = false;
}

settings_t read_settings()
{
    settings_t s{};
    s.slope_bias = ps_r2_ls_slope_bias;
    s.slope_bias_clamp = ps_r2_ls_slope_bias_clamp;
    s.lod_k = ps_r__LOD_k;
    // the console sources, not r_ssaDISCARD / r_ssaGLOD_*: those follow the FOV every frame ( zoom ), covered by the eff_distance band
    s.ssa_discard = ps_r__ssaDISCARD * ps_r__LOD;
    s.glod_start = ps_r__GLOD_ssa_start;
    s.glod_end = ps_r__GLOD_ssa_end;
    s.cascade_far = ps_ssfx_shadow_cascades.z;
    s.static_geom = opt_static_geom;
    s.shadow_geom = opt_shadow_geom;
    // only the switches that change which static casters are drawn ( the others may be flipped often and do not touch the cached depth )
    s.ls_flags = ps_r2_ls_flags.get() &
        (R2FLAGEXT_DISABLE_STATIC_LOD | R2FLAGEXT_DISABLE_STATIC_TREE | R2FLAGEXT_DISABLE_STATIC_NORMAL | R2FLAGEXT_DISABLE_STATIC_TREE_PROGRESSIVE |
         R2FLAGEXT_DISABLE_STATIC_PROGRESSIVE | R2FLAGEXT_DISABLE_SMAPVIS);
    s.smapsize = RImplementation.o.lights_smapsize;
    return s;
}

// Main thread, once per frame before the first batch
void begin_frame()
{
    if (frame == Device.dwFrame)
        return;
    frame = Device.dwFrame;

    if (active)
    {
        TracyPlot("smap cache reused", static_cast<s64>(n_reused.load()));
        TracyPlot("smap cache rendered", static_cast<s64>(n_rendered.load()));
        TracyPlot("smap cache volatile", static_cast<s64>(n_volatile.load()));
        TracyPlot("smap cache no slot", static_cast<s64>(n_no_slot.load()));
        TracyPlot("smap cache moved", static_cast<s64>(n_moved.load()));
    }
    n_reused = n_rendered = n_volatile = n_no_slot = n_moved = 0;

    // Live toggle: drop every slot ( and the page, so the switch off gives the VRAM back )
    if (ps_r__light_shadow_cache != last_switch)
    {
        last_switch = ps_r__light_shadow_cache;
        shutdown();
    }

    active = false;
    if (!ps_r__light_shadow_cache)
        return;

    const settings_t now = read_settings();
    if (memcmp(&now, &settings, sizeof(settings_t)) != 0)
    {
        settings = now;
        invalidate_all();
    }

    if (!page && !create_failed)
        create();

    active = page != nullptr;
}

// Main thread, before the faces of a batch are dispatched: picks this frame's mode of the face
void prepare(light* L)
{
    cache_t& C = L->smap_cache;
    C.mode = cache_t::mode_none;

    if (!active)
        return;

    // Torches, the NVD lamp, flashlights, HUD lights: they move with the actor
    if (L->get_moveable())
    {
        if (C.cell != u32(-1))
            release(L);
        return;
    }

    if (C.size != L->X.S.size || memcmp(&C.combine, &L->X.S.combine, sizeof(Fmatrix)) != 0)
    {
        // A moving or resizing face would fill its slot every frame: drawn the usual way until it holds still for a frame
        n_moved.fetch_add(1, std::memory_order_relaxed);
        C.size = L->X.S.size;
        C.combine = L->X.S.combine;
        C.valid = false;
        C.uncacheable = false;
        return;
    }

    if (C.uncacheable)
    {
        n_volatile.fetch_add(1, std::memory_order_relaxed);
        if (C.cell != u32(-1))
            release(L);
        return;
    }

    const u32 cells = (L->X.S.size + cell_texels - 1) / cell_texels;
    if (cells > grid_h)
    {
        if (!too_big_logged)
        {
            too_big_logged = true;
            Msg("! [smap cache] a %u texel face is larger than the cache page height %u: such faces are drawn the usual way", L->X.S.size, page_h);
        }
        n_no_slot.fetch_add(1, std::memory_order_relaxed);
        return;
    }

    if (C.cells != cells || C.cell == u32(-1))
    {
        release(L);

        // Free cells first, then the slots unused for the longest time; never a slot that served this or the previous frame: when the page is full
        // the faces would evict each other and fill their slots every frame
        u32 best = u32(-1);
        u32 best_age = u32(-1);
        for (u32 y = 0; best_age && y + cells <= grid_h; ++y)
            for (u32 x = 0; best_age && x + cells <= grid_w; ++x)
            {
                u32 youngest = 0; // 0 = all cells free
                bool usable = true;
                for (u32 cy = y; usable && cy < y + cells; ++cy)
                    for (u32 cx = x; cx < x + cells; ++cx)
                    {
                        const light* owner = owners[cy * grid_w + cx];
                        if (!owner)
                            continue;
                        if (owner->smap_cache.used_frame + 1 >= Device.dwFrame)
                        {
                            usable = false;
                            break;
                        }
                        youngest = std::max(youngest, owner->smap_cache.used_frame + 1);
                    }
                if (usable && youngest < best_age)
                {
                    best = y * grid_w + x;
                    best_age = youngest;
                }
            }

        if (best == u32(-1))
        {
            n_no_slot.fetch_add(1, std::memory_order_relaxed);
            return;
        }

        for (u32 y = 0; y < cells; ++y)
            for (u32 x = 0; x < cells; ++x)
            {
                light* owner = owners[best + y * grid_w + x];
                if (owner)
                    release(owner);
                owners[best + y * grid_w + x] = L;
            }

        C.cell = best;
        C.cells = cells;
        C.x = best % grid_w * cell_texels;
        C.y = best / grid_w * cell_texels;
        C.valid = false;
    }

    C.used_frame = Device.dwFrame;

    const float eff_distance = Device.vCameraPosition.distance_to(L->position) * Device.fFOV;
    const float band = std::max(rebuild_band * C.eff_distance, 0.5f * Device.fFOV); // at least 0.5 m of camera movement
    if (C.valid && _abs(eff_distance - C.eff_distance) <= band)
    {
        C.mode = cache_t::mode_reuse;
        n_reused.fetch_add(1, std::memory_order_relaxed);
    }
    else
    {
        C.mode = cache_t::mode_build;
        C.valid = false;
        C.eff_distance = eff_distance;
    }
}

// One triangle over vp into dsv: far depth ( offset == nullptr ) or the depth of the cache page shifted by offset ( SV_Depth ). Raw calls on the
// face's context, then the backend's state caches are dropped: the caller binds its targets and passes again
void draw_triangle(CBackend& cmd_list, ID3D11DepthStencilView* dsv, const D3D_VIEWPORT& vp, const int* offset)
{
    ID3D11DeviceContext* ctx = HW.get_context(cmd_list.context_id);

    ctx->OMSetRenderTargets(0, nullptr, dsv);
    ctx->RSSetViewports(1, &vp);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(tri_vs, nullptr, 0);
    ctx->GSSetShader(nullptr, nullptr, 0);
    ctx->HSSetShader(nullptr, nullptr, 0);
    ctx->DSSetShader(nullptr, nullptr, 0);
    ctx->OMSetDepthStencilState(depth_always, 0);
    ctx->RSSetState(raster_plain);

    if (offset)
    {
        ID3D11Buffer* cb = copy_cb[cmd_list.context_id];
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(ctx->Map(cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
        {
            CopyMemory(mapped.pData, offset, 4 * sizeof(int));
            ctx->Unmap(cb, 0);
        }
        ctx->PSSetShader(copy_ps, nullptr, 0);
        ctx->PSSetConstantBuffers(0, 1, &cb);
        ctx->PSSetShaderResources(0, 1, &page_srv);
    }
    else
    {
        ctx->PSSetShader(nullptr, nullptr, 0); // depth only: z = 1 from the vertex shader
    }

    ctx->Draw(3, 0);

    if (offset)
    {
        ID3D11ShaderResourceView* no_srv{};
        ctx->PSSetShaderResources(0, 1, &no_srv); // the page is a depth target of the next slot fill
    }

    cmd_list.Invalidate();
}

D3D_VIEWPORT slot_viewport(const light* L)
{
    const cache_t& C = L->smap_cache;
    return {static_cast<float>(C.x), static_cast<float>(C.y), static_cast<float>(L->X.S.size), static_cast<float>(L->X.S.size), 0.f, 1.f};
}

// Worker: the slot gets far depth and becomes the depth target of the static casters ( same states and bias as CRenderTarget::phase_smap_spot )
void bind_slot(CBackend& cmd_list, const light* L)
{
    const D3D_VIEWPORT vp = slot_viewport(L);
    draw_triangle(cmd_list, page_dsv, vp, nullptr);

    for (u32 i = 0; i < 4; ++i)
        cmd_list.set_RT(nullptr, i);
    cmd_list.set_ZB(page_dsv);
    cmd_list.SetViewport(vp);

    cmd_list.set_CullMode(CULL_CCW);
    cmd_list.set_Stencil(FALSE);
    cmd_list.set_ColorWriteEnable(FALSE);
    if (ps_r2_ls_slope_bias > 0.f)
        cmd_list.StateManager.OverrideDepthBias(true, ps_r2_ls_slope_bias, ps_r2_ls_slope_bias_clamp);
}

// Worker: the face's atlas rect gets the slot's depth. The caller binds the atlas again ( phase_smap_spot )
void copy_to_atlas(CBackend& cmd_list, const light* L, ID3D11DepthStencilView* atlas_dsv)
{
    PIX_EVENT_CTX(cmd_list, smap_cache_copy);

    const cache_t& C = L->smap_cache;
    const D3D_VIEWPORT vp = {static_cast<float>(L->X.S.posX), static_cast<float>(L->X.S.posY), static_cast<float>(L->X.S.size), static_cast<float>(L->X.S.size), 0.f, 1.f};
    const int offset[4] = {static_cast<int>(C.x) - static_cast<int>(L->X.S.posX), static_cast<int>(C.y) - static_cast<int>(L->X.S.posY), 0, 0};
    draw_triangle(cmd_list, atlas_dsv, vp, offset);
}

// Worker: the face's static trees go into its graph ( drawn every frame over the copied slot )
void insert_trees(R_dsgraph_structure& dsgraph, const light* L)
{
    const auto& trees = L->smap_cache.trees;
    if (trees.empty())
        return;

    dsgraph.marker++; // the recording traversal already marked them
    for (dxRender_Visual* tree : trees)
        dsgraph.r_dsgraph_insert_static(tree);
}
} // namespace

void forget(light* L)
{
    if (L->smap_cache.cell != u32(-1))
        release(L);
    L->smap_cache.trees.clear();
}

void shutdown()
{
    for (light*& owner : owners)
        if (owner)
            release(owner); // clears every cell of that owner
    release_resources();
    create_failed = false;
    too_big_logged = false;
    active = false;
    settings = {};
}
} // namespace light_smap_cache

void CRender::render_lights_shadowed_one(light_ctx& task)
{
    auto build = [this, &task] {
        ZoneScopedN("smap_light_build");

        auto& dsgraph = get_context(task.context_id);
        light* L = task.lights[task.curr];

        // Point lights come in as 6 OMNIPART lights; value = shadow map size
        ZoneText(L->flags.type == IRender_Light::OMNIPART ? "omnipart" : "spot", L->flags.type == IRender_Light::OMNIPART ? 8 : 4);
        ZoneValue(L->X.S.size);

        // NLC (Quark port): static-lamp shadow cache, mode picked by light_smap_cache::prepare on the main thread ( mode_none when off )
        using cache_t = light::smap_cache_t;
        cache_t& C = L->smap_cache;

        // use smapvis only for static light sources. NLC (Quark port): not for a face whose static casters come from the cache ( nothing to test )
        C.svis_open = !ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_SMAPVIS) && !L->get_moveable() && C.mode != cache_t::mode_reuse;
        if (C.svis_open)
        {
            L->svis[dsgraph.context_id].begin(L->X.S.size);
        }

        dsgraph.phase = PHASE_SMAP_LIGHTS;
        dsgraph.r_pmask(true, false);

        CFrustum view_frustum;
        view_frustum.CreateFromMatrix(L->X.S.combine, FRUSTUM_P_ALL & (~FRUSTUM_P_NEAR));

        dsgraph.max_render_distance = std::max(30.f, L->get_range() + 20.f);

        // NLC (Quark port): filling the slot records the static trees and volatile content; reusing it skips the static traversal
        R_dsgraph_structure::smap_static_record record{&C.trees};
        if (C.mode == cache_t::mode_build)
        {
            C.trees.clear();
            dsgraph.smap_record = &record;
        }
        dsgraph.smap_skip_static = C.mode == cache_t::mode_reuse;

        dsgraph.smap_light = L;
        dsgraph.build_subspace(L->spatial.sector_id, view_frustum, L->X.S.combine, L->position, TRUE);
        dsgraph.smap_light = nullptr;

        dsgraph.smap_record = nullptr;
        dsgraph.smap_skip_static = false;

        if (C.mode == cache_t::mode_build)
        {
            if (record.volatile_content)
            {
                // drawn the usual way now and until the face changes ( light_smap_cache::prepare gives the slot back next frame )
                C.uncacheable = true;
                C.valid = false;
                C.mode = cache_t::mode_none;
                light_smap_cache::insert_trees(dsgraph, L);
                C.trees.clear();
                light_smap_cache::n_volatile.fetch_add(1, std::memory_order_relaxed);
            }
            else
            {
                // the trees are not in the graph yet: they go in after the static casters were drawn into the slot
                C.static_casters = dsgraph.mapNormalCount > 0;
                C.valid = true; // filled in this context's command list, before any later frame reads it
                light_smap_cache::n_rendered.fetch_add(1, std::memory_order_relaxed);
            }
        }
        else if (C.mode == cache_t::mode_reuse)
        {
            light_smap_cache::insert_trees(dsgraph, L);
        }

        const bool bNormal = dsgraph.mapNormalCount > 0 || dsgraph.mapMatrixCount > 0 || (C.mode == cache_t::mode_build && !C.trees.empty()) ||
            (C.mode != cache_t::mode_none && C.static_casters);
        if (bNormal)
        {
            auto render = [this, &task] {
                auto& dsgraph = get_context(task.context_id);
                light* L = task.lights[task.curr];
                cache_t& C = L->smap_cache;

                stats.s_merged++;
                std::optional<nlc_cost::scope> timer; // NLC: ends before the next light of this list
                timer.emplace(task.context_id, nlc_cost_of(L));

                if (C.mode == cache_t::mode_build)
                {
                    // NLC (Quark port): the static casters go into the face's cache slot; smapvis tests against them there
                    if (C.static_casters)
                    {
                        PIX_EVENT_CTX(dsgraph.cmd_list, smap_cache_fill);

                        light_smap_cache::bind_slot(dsgraph.cmd_list, L);
                        dsgraph.cmd_list.set_xform_world(Fidentity);
                        dsgraph.cmd_list.set_xform_view(L->X.S.view);
                        dsgraph.cmd_list.set_xform_project(L->X.S.project);

                        dsgraph.r_dsgraph_render_graph_static(0);

                        if (C.svis_open)
                            L->svis[dsgraph.context_id].end();

                        Target->phase_smap_spot_end(dsgraph.cmd_list);
                    }
                    else if (C.svis_open)
                    {
                        L->svis[dsgraph.context_id].end();
                    }
                    C.svis_open = false;

                    light_smap_cache::insert_trees(dsgraph, L);
                }

                Target->phase_smap_spot(dsgraph.cmd_list, L);

                if (C.mode != cache_t::mode_none && C.static_casters)
                {
                    // NLC (Quark port): the slot's depth into the atlas rect, then the atlas bound again ( the copy dropped the backend's caches )
                    light_smap_cache::copy_to_atlas(dsgraph.cmd_list, L, Target->rt_smap_lights->pZRT[dsgraph.cmd_list.context_id]);
                    Target->phase_smap_spot(dsgraph.cmd_list, L);
                }

                dsgraph.cmd_list.set_xform_world(Fidentity);
                dsgraph.cmd_list.set_xform_view(L->X.S.view);
                dsgraph.cmd_list.set_xform_project(L->X.S.project);

                // smapvis tests a static caster against what is in the shadow map so far, and a caster found invisible stays culled until the light
                // changes. So the test runs before dynamic objects (NPCs, doors) and grass are drawn: they come and go and must not hide a static caster
                // NLC (Quark port): with the cache this draws only the face's trees ( its other static casters came from the slot )
                dsgraph.r_dsgraph_render_graph_static(0);

                if (C.svis_open)
                {
                    L->svis[dsgraph.context_id].end();
                    C.svis_open = false;
                }

                dsgraph.r_dsgraph_render_graph_dynamic(0);

                if (ps_r2_ls_flags.test(R2FLAG_LIGHT_DETAILS))
                {
                    if (check_grass_shadow(L, ViewBase))
                    {
                        // Use light position to calc "fade"
                        Details->Render(dsgraph.cmd_list, true, L);
                    }
                }

                Target->phase_smap_spot_end(dsgraph.cmd_list);
                timer.reset(); // NLC

                if (++task.curr < task.lights.size())
                    render_lights_shadowed_one(task);
            };

            if (ps_r2_ls_flags.test(R2FLAG_EXP_MT_LIGHTS))
            {
                light_pool.submit_detach(render);
            }
            else
            {
                render();
            }
        }
        else
        {
            stats.s_finalclip++;

            if (C.svis_open)
            {
                L->svis[dsgraph.context_id].end();
                C.svis_open = false;
            }

            task.lights.erase(task.lights.begin() + task.curr);

            if (task.curr < task.lights.size())
                render_lights_shadowed_one(task);
        }
    };

    if (ps_r2_ls_flags.test(R2FLAG_EXP_MT_LIGHTS))
    {
        light_pool.submit_detach(build);
    }
    else
    {
        build();
    }
}

void CRender::render_lights_shadowed(light_Package& LP)
{
    auto& source = LP.v_shadowed;

    light_smap_cache::begin_frame(); // NLC (Quark port): static-lamp shadow cache ( toggle, settings, page, Tracy plots )

    // Refactor order based on ability to pack shadow-maps

    // 1. calculate area + sort in descending order
    {
        for (u32 it = 0; it < source.size(); it++)
        {
            light* L = source[it];
            // L->vis_update();
            if (!L->vis.visible)
            {
                source.erase(source.begin() + it);
                it--;
            }
            else
            {
                L->optimize_smap_size();

                // A light may already be in the list: one whose smapvis query was still pending at the last flush stays there
                if (!ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_SMAPVIS) && !L->get_moveable() && !L->in_last_frame)
                {
                    L->in_last_frame = true;
                    Lights_LastFrame.push_back(L);
                }
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////
    // sort lights by importance???
    // while (has_any_lights_that_cast_shadows) {
    //		if (has_point_shadowed)		->	generate point shadowmap
    //		if (has_spot_shadowed)		->	generate spot shadowmap
    //		switch-to-accumulator
    //		if (has_point_unshadowed)	-> 	accum point unshadowed
    //		if (has_spot_unshadowed)	-> 	accum spot unshadowed
    //		if (was_point_shadowed)		->	accum point shadowed
    //		if (was_spot_shadowed)		->	accum spot shadowed
    //	}
    //	if (left_some_lights_that_doesn't cast shadows)
    //		accumulate them

    // if (has_spot_shadowed)
    while (!source.empty())
    {
        stats.s_used++;

        static xr_vector<light_ctx> light_tasks;

        if (ps_r2_ls_flags.test(R2FLAG_EXP_MT_LIGHTS))
        {
            light_tasks.reserve(R__NUM_PARALLEL_CONTEXTS);

            // NLC: only the free contexts ( the true PiP scope view holds one until its combine, r4_scope_pip.cpp );
            // fewer contexts only means more batches
            const size_t n_tasks = std::min<size_t>(free_contexts(), source.size());
            R_ASSERT(n_tasks > 0);
            for (size_t i{}; i < n_tasks; i++)
            {
                light_tasks.emplace_back().context_id = alloc_context();
            }
        }
        else
        {
            light_tasks.emplace_back().context_id = get_imm_context().cmd_list.context_id;
        }

        const size_t num_tasks = light_tasks.size();

        // 2. refactor - infact we could go from the backside and sort in ascending order
        const auto light_cmp = [](const light* l1, const light* l2) {
            const u32 a0 = l1->X.S.size;
            const u32 a1 = l2->X.S.size;
            return a0 > a1; // reverse -> descending
        };

        std::ranges::sort(source, light_cmp);

        size_t curr_task = 0;
        bool init = true;

        for (size_t test = 0; test < source.size(); test++)
        {
            light* L = source[test];
            size_t fails = 0;

            while (true)
            {
                light_ctx& task = light_tasks[curr_task];

                auto& cmd_list = get_context(task.context_id).cmd_list;
                if (init)
                    cmd_list.LP_smap_pool.initialize(o.lights_smapsize);

                if (++curr_task == num_tasks)
                {
                    curr_task = 0;
                    init = false;
                }

                SMAP_Rect R{};
                if (cmd_list.LP_smap_pool.push(R, L->X.S.size))
                {
                    // OK
                    L->X.S.posX = R.min.x;
                    L->X.S.posY = R.min.y;
                    L->vis.smap_ID = static_cast<u16>(cmd_list.context_id); // ???
                    task.lights.push_back(L);

                    source.erase(source.begin() + test);
                    test--;
                    break;
                }

                if (++fails == num_tasks)
                {
                    goto calc;
                }
            }
        }

    calc:
        // NLC (Quark port): static-lamp shadow cache slots are given out here, on the main thread, before any face of the batch is recorded
        for (auto& task : light_tasks)
            for (light* L : task.lights)
                light_smap_cache::prepare(L);

        for (auto& task : light_tasks)
        {
            Target->phase_smap_spot_clear(get_context(task.context_id).cmd_list);
            render_lights_shadowed_one(task);
        }

        light_pool.wait_for_tasks();

        static xr_vector<light*> L_spot_s;

        auto& cmd_list = get_imm_context().cmd_list;

        {
            PIX_EVENT_CTX(cmd_list, SHADOWED_LIGHTS);

            for (auto& task : light_tasks)
            {
                for (auto* light : task.lights)
                    L_spot_s.push_back(light);

                if (ps_r2_ls_flags.test(R2FLAG_EXP_MT_LIGHTS))
                {
                    get_context(task.context_id).cmd_list.submit();
                    release_context(task.context_id);
                }
            }
        }

        cmd_list.Invalidate();

        light_tasks.clear();
        std::ranges::sort(L_spot_s, light_cmp);

        // Spot lighting (shadowed)
        if (!L_spot_s.empty())
        {
            PIX_EVENT_CTX(cmd_list, SPOT_LIGHTS_ACCUM_VOLUMETRIC);

            ZoneScopedN("render_lights spot shadowed");
            ZoneValue(L_spot_s.size());

            const bool needVolumetric = ps_r2_ls_flags.is(R2FLAG_VOLUMETRIC_LIGHTS);

            for (light* p_light : L_spot_s)
            {
                Target->rt_smap_lights->set_slice_read(p_light->vis.smap_ID);
                const nlc_cost::scope timer(cmd_list.context_id, nlc_cost_of(p_light)); // NLC
                Target->accum_spot(cmd_list, p_light);
                if (needVolumetric)
                {
                    Target->accum_volumetric(cmd_list, p_light);
                }
            }

            pip_accum_lights(L_spot_s, 2); // NLC: true PiP scope view, while the atlas holds this batch

            L_spot_s.clear();
        }
    }
}

void CRender::render_lights(light_Package& LP)
{
    ZoneScoped;

    if (!LP.v_shadowed.empty())
        render_lights_shadowed(LP);

    {
        auto& cmd_list = get_imm_context().cmd_list;

        // Point lighting (unshadowed)
        if (!LP.v_point.empty())
        {
            ZoneScopedN("render_lights point unshadowed");
            ZoneValue(LP.v_point.size());

            PIX_EVENT_CTX(cmd_list, POINT_LIGHTS_ACCUM);

            for (auto* p_light : LP.v_point)
            {
                if (p_light->vis.visible)
                {
                    const nlc_cost::scope timer(cmd_list.context_id, nlc_cost_of(p_light)); // NLC
                    Target->accum_point(cmd_list, p_light);
                }
            }
            pip_accum_lights(LP.v_point, 0); // NLC: true PiP scope view
            LP.v_point.clear();
        }

        // Spot lighting (unshadowed)
        if (!LP.v_spot.empty())
        {
            ZoneScopedN("render_lights spot unshadowed");
            ZoneValue(LP.v_spot.size());

            PIX_EVENT_CTX(cmd_list, SPOT_LIGHTS_ACCUM);

            for (auto* p_light : LP.v_spot)
            {
                //p_light->vis_update();
                if (p_light->vis.visible)
                {
                    p_light->smap_xform_calc(); // no shadow map: only the matrices, for the projective texture
                    Target->accum_spot(cmd_list, p_light);
                }
            }
            pip_accum_lights(LP.v_spot, 1); // NLC: true PiP scope view
            LP.v_spot.clear();
        }
    }
}