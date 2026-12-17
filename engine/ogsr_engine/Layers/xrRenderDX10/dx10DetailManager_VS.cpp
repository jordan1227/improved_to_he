#include "stdafx.h"
#include "../xrRender/DetailManager.h"

void CDetailManager::SetupCBuffer(CBackend& cmd_list, const ref_pass& pass, bool shadows)
{
    // Setup matrices + colors (and flush it as necessary)
    cmd_list.set_Pass(pass);
    cmd_list.apply_lmaterial();

    cmd_list.set_c("m_taa_jitter_disable", shadows ? 1.f : 0.f);
    cmd_list.set_c("grass_align", ps_ssfx_terrain_grass_align);

    if (ps_r2_ls_flags_ext.test(R2FLAGEXT_SSFX_INTER_GRASS))
    {
        // Bend map (render_PLAN_bend_map.md): both maps' corners (w = 0: empty, nothing to sample)
        constexpr const char* bm_cur{"bm_cur"}, *bm_old{"bm_old"};
        Fvector4 cur, old;
        RImplementation.Target->benders_map_constants(cur, old);
        cmd_list.set_c(bm_cur, cur);
        cmd_list.set_c(bm_old, old);
    }
}

void CDetailManager::hw_Render(CBackend& cmd_list, const bool shadows, light* L)
{
    ZoneScoped;

    PIX_EVENT_CTX(cmd_list, DetailManager_Render);

    if (!shadows)
        Device.Statistic->RenderDUMP_DT_Count = 0;

    // тут обычно не больше 16 или 32 визуалов. можно сгруппировать по шейдеру их...
    // так же как правил везде один pass

    const SPass* last_pass{};

    u32 dwBatchTotal{};

    // NLC ( SSS 24 far-grass LOD, docs/SSS24_UPGRADE_DESIGN.md 8.2 ): items beyond r__detail_lod_distance are drawn with
    // E[1] ( details_blend.s normal_lod: no bend map, no previous-frame wind ). Shadows keep E[0]
    const float lod_d2 = shadows ? 0.f : _sqr(ps_r__detail_lod_distance);

    // NLC (Quark port): tile occlusion predicates, main colour pass on the immediate context only ( not the shadow, sun or
    // rain passes, which come here with shadows true, and not the PiP scope on its own context: its depth is not this one )
    ID3D11Predicate* const* tile_pred{};
    if (!shadows && !L && ps_r__detail_occlusion && !m_tile_failed && cmd_list.context_id == CHW::IMM_CTX_ID && !m_tiles.empty() && query_grass_tiles(cmd_list))
        tile_pred = m_tile_pred.data();

    // Iterate
    for (u32 O{}; const auto& object : objects)
    {
        auto& vis = m_visibles.at(O++); // by object index

        if (vis.empty())
            continue;

        if (ref_pass& pass = object.shader->E[0]->passes[0]; !last_pass || !pass->equal(*last_pass))
        {
            last_pass = pass._get();

            SetupCBuffer(cmd_list, pass, shadows);
        }

        const ShaderElement* lod_e = object.shader->E[1]._get();
        const bool lod = lod_d2 > 0.f && lod_e && lod_e != object.shader->E[0]._get() && !lod_e->passes.empty();

        dwBatchTotal += render_items(cmd_list, object, vis, shadows, L, lod ? lod_d2 : 0.f, false, tile_pred);

        if (lod)
        {
            if (ref_pass& pass = object.shader->E[1]->passes[0]; !pass->equal(*last_pass))
            {
                last_pass = pass._get();

                SetupCBuffer(cmd_list, pass, shadows);
            }

            dwBatchTotal += render_items(cmd_list, object, vis, shadows, L, lod_d2, true, tile_pred);
        }
    }

    ZoneValue(dwBatchTotal);

    if (!shadows)
        Device.Statistic->RenderDUMP_DT_Count += dwBatchTotal;
}

u32 CDetailManager::render_items(CBackend& cmd_list, const CDetail& object, const vis_list_inner& vis_list, const bool shadows, light* L, const float lod_d2, const bool far_side,
                                 ID3D11Predicate* const* tile_pred)
{
    const Fvector& cam = Device.vCameraPosition;
    u32 dwBatchTotal{}, sizeof_vbuffer{}, all_items_size{vis_list.instance_count}, details_count{};
    ID3DVertexBuffer* current_vbuffer{};
    D3D11_MAPPED_SUBRESOURCE pSubRes{};
    FloraVertData* c_storage{};

    // NLC (Quark port): instances of the buffer already drawn since its last WRITE_DISCARD. A tile predicate switch
    // splits the batch; the next batch is appended after them ( WRITE_NO_OVERWRITE, the instance stream bound at that
    // offset ) instead of renaming the whole buffer. Only the predicated main pass splits, and it is on the immediate
    // context, where NO_OVERWRITE on a dynamic vertex buffer is always allowed; elsewhere vb_base stays 0 ( as before ).
    u32 vb_base{};

    auto bind_vertex_buffer = [&] {
        constexpr u32 vb_stride[]{sizeof(DetailVertData), sizeof(FloraVertData)};
        const u32 i_offset[]{0, vb_base * static_cast<u32>(sizeof(FloraVertData))};
        ID3DVertexBuffer* final_vbuffer[]{object.DetailVb, current_vbuffer};

        cmd_list.set_Vertices_Forced(std::size(final_vbuffer), final_vbuffer, vb_stride, i_offset);
    };

    auto update_vertex_buffer = [&] {
        sizeof_vbuffer = all_items_size;
        current_vbuffer = cmd_list.GetFloraVbuff(sizeof_vbuffer);
        vb_base = 0;

        cmd_list.set_Format(&*object.DetailGeom->dcl);
        bind_vertex_buffer();
        cmd_list.set_Indices(object.DetailIb);
    };

    auto render_call = [&] {
        ZoneScopedN("render_call");

        if (c_storage)
        {
            HW.get_context(cmd_list.context_id)->Unmap(current_vbuffer, 0);
            c_storage = nullptr;
        }
        if (details_count > 0)
        {
            dwBatchTotal += details_count;

            //Msg("--Called rendering [%u] grass instances", details_count);
            cmd_list.Render(D3DPT_TRIANGLELIST, 0, 0, object.number_vertices, 0, object.number_indices / 3, details_count);
            cmd_list.stat.r.s_details.add(details_count, object.number_vertices);

            // restart
            details_count = 0;
        }
    };

    {
        ZoneScopedN("render");

        update_vertex_buffer();

        const float L_range_sqr = L ? _sqr(L->range) * 1.05f : 0.f;

        // NLC (Quark port): a batch holds the instances of one tile predicate; it is split where the predicate changes
        if (tile_pred && vis_list.tiles.size() != vis_list.size())
            tile_pred = nullptr;
        ID3D11Predicate* current_pred{};

        for (size_t e{}; e < vis_list.size(); ++e)
        {
            const auto* items = vis_list[e];
            ID3D11Predicate* const entry_pred = tile_pred ? tile_pred[vis_list.tiles[e]] : nullptr;

            for (const auto* instance : *items)
            {
                if (instance->alpha <= 0.f || instance->scale_calculated <= 0.f)
                    break;

                if (shadows) // on SMAP phase only
                {
                    if (L && L->position.distance_to_sqr(instance->xform.c) > L_range_sqr)
                        continue;
                }

                if (lod_d2 > 0.f && (cam.distance_to_sqr(instance->xform.c) >= lod_d2) != far_side) // NLC: near / far half
                    continue;

                if (entry_pred != current_pred) // NLC (Quark port): only when an instance of the new tile is drawn
                {
                    if (details_count > 0)
                    {
                        const u32 drawn = details_count;
                        all_items_size -= drawn;
                        render_call(); // the batch so far, under the old predicate
                        vb_base += drawn; // < sizeof_vbuffer: a full buffer was flushed below at its last instance
                        bind_vertex_buffer();
                    }
                    HW.get_context(cmd_list.context_id)->SetPredication(entry_pred, FALSE);
                    current_pred = entry_pred;
                }

                if (!c_storage)
                {
                    //Msg("~~Called mapping buffer with size [%u]", sizeof_vbuffer);
                    R_CHK(HW.get_context(cmd_list.context_id)->Map(current_vbuffer, 0, vb_base ? D3D_MAP_WRITE_NO_OVERWRITE : D3D_MAP_WRITE_DISCARD, 0, &pSubRes));
                    c_storage = reinterpret_cast<FloraVertData*>(pSubRes.pData) + vb_base;
                }

                std::memcpy(&c_storage[details_count++], &instance->data, sizeof(instance->data));

                if (vb_base + details_count == sizeof_vbuffer)
                {
                    all_items_size -= details_count;

                    render_call();

                    if (vb_base) // NLC (Quark port): the buffer is full; the next batch starts it again with a DISCARD
                    {
                        vb_base = 0;
                        bind_vertex_buffer();
                    }

                    if (all_items_size > 0)
                    {
                        u32 temp_buff_size = all_items_size;
                        cmd_list.GetFloraVbuff(temp_buff_size);
                        if (temp_buff_size != sizeof_vbuffer)
                        {
                            //Msg("--Updated buff from [%u] to [%u]", sizeof_vbuffer, temp_buff_size);
                            update_vertex_buffer();
                        }
                    }
                }
            }
        }

        render_call();

        if (current_pred) // NLC (Quark port): nothing after the grass is predicated
            HW.get_context(cmd_list.context_id)->SetPredication(nullptr, FALSE);
    }

    return dwBatchTotal;
}

// NLC (Quark port, docs/QUARK_PERF_PORT_DESIGN.md item 2): one occlusion predicate per grass tile. Its box, grown by what
// the vertex shader may move a blade ( wind, benders, terrain align ), is drawn depth-test-only ( dumb.s element 0: no
// depth write; colour writes off ) against the depth of the frame so far: terrain, statics, dynamics and LODs are already
// in rt_Base_Depth ( r4_R_render.cpp: PART0 static + dynamic graph, then r_dsgraph_render_lods, then Details->Render ).
// Nothing waits for a result: the GPU skips the tile's draws when no sample of its box passed. Tiles at the camera get no
// predicate ( a box cut by the near plane could hide what is in it ), nor small tiles ( the predicate costs more ).
// The result of 3 frames ago ( oldest pool of the ring ), read without waiting, only chooses whether a tile is
// predicated: a tile seen then is drawn without one ( no front-end stall, its batches merge with the neighbours' ). What is drawn never depends on it.
// Returns true when at least one tile got a predicate ( m_tile_pred, by m_tiles index ).
bool CDetailManager::query_grass_tiles(CBackend& cmd_list)
{
    ZoneScopedN("DetailManager_TileQueries");

    // wind ( screenspace_wind.h ) + bend map push + terrain align ( deffer_grass.vs ) at full strength stay inside
    const Fvector margin{4.f, 2.5f, 4.f};
    constexpr u32 box_vertices = 36;
    constexpr u32 min_indices = 16384; // ~2 us of far grass vertex work: a smaller tile costs less drawn than predicated
    constexpr u32 max_tiles = 2048; // 864 KB of the 4 MB dynamic vertex stream

    m_tile_pred.assign(m_tiles.size(), nullptr);

    const Fvector& eye = Device.vCameraPosition;

    // the tiles worth a query
    u32 eligible[max_tiles];
    u32 count{};
    for (u32 i{}; i < m_tiles.size() && count < max_tiles; ++i)
    {
        const GrassTile& tile = m_tiles[i];
        if (tile.indices < min_indices || !tile.box.is_valid())
            continue;
        Fbox near_box = tile.box;
        near_box.grow(Fvector{margin.x + 2.f, margin.y + 2.f, margin.z + 2.f});
        if (near_box.contains(eye))
            continue;
        eligible[count++] = i;
    }

    TracyPlot("grass tiles", static_cast<s64>(m_tiles.size()));
    TracyPlot("grass tiles tested", static_cast<s64>(count));

    if (!count)
    {
        TracyPlot("grass tiles predicated", s64{0});
        return false;
    }

    const u32 pool = m_tile_pool = (m_tile_pool + 1) % grass_tile_pools;
    auto& predicates = m_tile_predicates[pool];
    while (predicates.size() < count)
    {
        const D3D11_QUERY_DESC desc{D3D11_QUERY_OCCLUSION_PREDICATE, 0};
        ID3D11Predicate* predicate{};
        if (FAILED(HW.pDevice->CreatePredicate(&desc, &predicate)) || !predicate)
        {
            Msg("! [%s] CreatePredicate failed: grass tile occlusion off until the level is reloaded", __FUNCTION__);
            m_tile_failed = true; // not the console value: it is saved to user.ltx
            return false;
        }
        predicates.push_back(predicate);
    }

    if (!m_tile_shader)
        m_tile_shader.create("dumb"); // element 0: dumb.vs ( m_WVP x P ), depth test, no depth write
    if (!m_tile_geom)
        m_tile_geom.create(D3DFVF_XYZ, RImplementation.Vertex.Buffer(), nullptr);

    PIX_EVENT_CTX(cmd_list, DetailTileQueries);

    // Fbox::getpoint corners: 0-3 the bottom ( min y ) ring, 4-7 the top ring above them; 12 triangles, no culling
    static constexpr u8 corners[box_vertices]{0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                              3, 2, 6, 3, 6, 7, 0, 3, 7, 0, 7, 4, 1, 2, 6, 1, 6, 5};
    u32 base{};
    Fvector* vertices = static_cast<Fvector*>(RImplementation.Vertex.Lock(count * box_vertices, m_tile_geom->vb_stride, base));
    for (u32 q{}; q < count; ++q)
    {
        Fbox box = m_tiles[eligible[q]].box;
        box.grow(margin);
        for (const u8 c : corners)
            box.getpoint(c, *vertices++);
    }
    RImplementation.Vertex.Unlock(count * box_vertices, m_tile_geom->vb_stride);

    cmd_list.set_Shader(m_tile_shader);
    cmd_list.set_PS(nullptr); // depth only
    cmd_list.set_ColorWriteEnable(FALSE);
    cmd_list.set_Stencil(FALSE);
    cmd_list.set_CullMode(CULL_NONE);
    cmd_list.set_Geometry(m_tile_geom);

    ID3D11DeviceContext* context = HW.get_context(cmd_list.context_id);
    // the oldest pool ( 3 frames ago ): its results are the most likely to be ready
    const auto& last = m_tile_queries[(pool + 1) % grass_tile_pools];
    auto& issued = m_tile_queries[pool];
    issued.clear(); // capacity kept

    u32 predicated{};
    for (u32 q{}; q < count; ++q)
    {
        const GrassTile& tile = m_tiles[eligible[q]];

        bool visible{}; // hidden or not known: predicated
        if (const auto it = std::lower_bound(last.begin(), last.end(), tile.key, [](const GrassTileQuery& a, const u32 key) { return a.key < key; });
            it != last.end() && it->key == tile.key)
        {
            BOOL seen{};
            visible = context->GetData(it->predicate, &seen, sizeof(seen), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK ? seen != FALSE : it->visible;
        }

        ID3D11Predicate* const predicate = predicates[q];
        context->Begin(predicate);
        cmd_list.Render(D3DPT_TRIANGLELIST, base + q * box_vertices, 12);
        context->End(predicate);

        issued.push_back(GrassTileQuery{tile.key, predicate, visible});
        if (!visible)
        {
            m_tile_pred[eligible[q]] = predicate;
            ++predicated;
        }
    }

    std::sort(issued.begin(), issued.end(), [](const GrassTileQuery& a, const GrassTileQuery& b) { return a.key < b.key; });

    // the grass passes set their own states ( set_Pass drops these overrides ); colour writes and culling as before
    cmd_list.set_ColorWriteEnable();
    cmd_list.set_CullMode(CULL_NONE);

    TracyPlot("grass tiles predicated", static_cast<s64>(predicated));

    return predicated > 0;
}
