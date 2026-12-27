#include "stdafx.h"
#include "DetailManager.h"

#include <execution>

// NLC: orders from the game thread, carried out by the next cache_Update; one per id, strength 0 = gone
static SpinLock nlc_eat_lock;
static xr_vector<std::tuple<u32, Fvector, float, float>> nlc_eat_orders;

void nlc_grass_eat(u32 id, const Fvector& at, float radius, float strength)
{
    std::scoped_lock lock(nlc_eat_lock);
    std::erase_if(nlc_eat_orders, [id](const auto& O) { return std::get<0>(O) == id; });
    nlc_eat_orders.emplace_back(id, at, radius, strength);
}

// NLC Snezhnaya: what its frost does right now ( deffer_grass.vs ); the share of a blade stays as it was built
struct SNlcFrost
{
    u32 id;
    Fvector4 at, state; // x, z, radius, strength; fuse, gone, back, y
};
static xr_vector<SNlcFrost> nlc_frosts;

void nlc_grass_frost(u32 id, const Fvector& at, float radius, float strength, float fuse, float gone, float back)
{
    std::scoped_lock lock(nlc_eat_lock);
    const auto it = std::find_if(nlc_frosts.begin(), nlc_frosts.end(), [id](const SNlcFrost& F) { return F.id == id; });
    if (radius <= 0.f)
    {
        if (it != nlc_frosts.end())
            nlc_frosts.erase(it);
        return;
    }
    const SNlcFrost F{id, {at.x, at.z, radius, strength}, {fuse, gone, back, at.y}};
    if (it != nlc_frosts.end())
        *it = F;
    else
        nlc_frosts.push_back(F);
}

// the four nearest to the eye; a radius of 0 = none
void nlc_frost_values(Fvector4 (&at)[4], Fvector4 (&state)[4])
{
    for (u32 i = 0; i < 4; ++i)
        at[i].set(0.f, 0.f, 0.f, 0.f), state[i].set(0.f, 0.f, 0.f, 0.f);
    std::scoped_lock lock(nlc_eat_lock);
    const Fvector& eye = Device.vCameraPosition;
    float far_[4]{flt_max, flt_max, flt_max, flt_max};
    for (const SNlcFrost& F : nlc_frosts)
    {
        const float d = _sqr(F.at.x - eye.x) + _sqr(F.at.y - eye.z);
        u32 i = 0;
        while (i < 4 && far_[i] <= d)
            ++i;
        if (i == 4)
            continue;
        for (u32 j = 3; j > i; --j)
            far_[j] = far_[j - 1], at[j] = at[j - 1], state[j] = state[j - 1];
        far_[i] = d, at[i] = F.at, state[i] = F.state;
    }
}

xr_vector<CDetailManager::SEaten> CDetailManager::nlc_eaten_places;

static constexpr float nlc_eaten_reach = 1.4f; // x radius: nothing is eaten further out

bool CDetailManager::SEaten::near_slot(const Slot& S) const
{
    const float x0 = float(S.sx) * dm_slot_size, z0 = float(S.sz) * dm_slot_size;
    const float dx = at.x - std::clamp(at.x, x0, x0 + dm_slot_size), dz = at.z - std::clamp(at.z, z0, z0 + dm_slot_size);
    return dx * dx + dz * dz < _sqr(radius * nlc_eaten_reach + 1.f); // blades stand up to the jitter outside of their slot
}

static float nlc_smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// value noise, 0..1
static float nlc_noise(float x, float z)
{
    auto node = [](int i, int j) {
        u32 h = u32(i) * 0x9E3779B1u ^ u32(j) * 0x85EBCA77u;
        h = (h ^ h >> 15) * 0x2C1B3C6Du;
        h = (h ^ h >> 12) * 0x297A2D39u;
        return float((h ^ h >> 15) >> 8) * (1.f / 16777216.f);
    };
    const int i = iFloor(x), j = iFloor(z);
    float f = x - float(i), g = z - float(j);
    f = f * f * (3.f - 2.f * f);
    g = g * g * (3.f - 2.f * g);
    return (node(i, j) * (1.f - f) + node(i + 1, j) * f) * (1.f - g) + (node(i, j + 1) * (1.f - f) + node(i + 1, j + 1) * f) * g;
}
static float nlc_noise3(float x, float z) { return nlc_noise(x, z) * 0.5f + nlc_noise(x * 2.03f + 17.f, z * 2.03f) * 0.3f + nlc_noise(x * 4.1f, z * 4.1f + 31.f) * 0.2f; }

float CDetailManager::nlc_eaten(const Fvector& at)
{
    float most = 0.f;
    for (const SEaten& E : nlc_eaten_places)
    {
        if (E.strength < 0.f)
            continue; // frost
        const float r = at.distance_to_xz(E.at) / E.radius;
        if (r >= nlc_eaten_reach || _abs(at.y - E.at.y) > 2.5f)
            continue;
        const float ragged = (nlc_noise3(at.x * 0.62f, at.z * 0.62f) - 0.5f) * 1.5f + (nlc_noise(at.x * 2.2f, at.z * 2.2f) - 0.5f) * 0.45f;
        const float e = E.strength * (1.f - nlc_smooth(0.084f + 0.276f * E.strength, 0.956f + 0.224f * E.strength, r + ragged)) *
            (1.f - 0.35f * nlc_smooth(0.55f, 0.75f, nlc_noise3(at.x * 1.7f, at.z * 1.7f))) * (1.f - nlc_smooth(1.15f, nlc_eaten_reach, r));
        most = std::max(most, e);
    }
    return most;
}

float CDetailManager::nlc_frost(const Fvector& at, float q)
{
    float most = 0.f;
    for (const SEaten& E : nlc_eaten_places)
    {
        if (E.strength >= 0.f)
            continue;
        const float r = at.distance_to_xz(E.at) / E.radius, t = -1.f - E.strength;
        if (r >= nlc_eaten_reach || _abs(at.y - E.at.y) > 2.5f)
            continue;
        // as nlc_ice.h: weak, average, strong
        auto mix = [t](float a, float b, float c) { return t < 0.5f ? a + (b - a) * t * 2.f : b + (c - b) * (t * 2.f - 1.f); };
        const float w = nlc_noise3(at.x * 0.75f, at.z * 0.75f) - 0.5f, j = nlc_noise(at.x * 2.6f, at.z * 2.6f) - 0.5f;
        const float in = (1.f - nlc_smooth(mix(0.35f, 0.50f, 0.62f), 0.93f, r + w * 0.55f + j * 0.14f)) * (1.f - nlc_smooth(0.86f, 0.97f, r));
        const float rime = in * nlc_smooth(mix(0.48f, 0.40f, 0.32f), mix(0.76f, 0.72f, 0.68f), nlc_noise3(at.x * 1.25f + 8.f, at.z * 1.25f + 2.f)) * mix(0.75f, 0.90f, 1.f);
        const float ice = t < 0.25f ? 0.f : 1.f - nlc_smooth(mix(0.18f, 0.18f, 0.28f), mix(0.50f, 0.50f, 0.66f), r + w * 0.5f);
        most = std::max(most, 0.02f + std::clamp(rime * 1.1f + ice * 0.5f, 0.f, 1.f) * (1.f - nlc_smooth(0.40f, 0.62f, q))); // only about half of the blades
    }
    return most;
}

void CDetailManager::nlc_eaten_update()
{
    decltype(nlc_eat_orders) orders;
    {
        std::scoped_lock lock(nlc_eat_lock);
        if (nlc_eat_orders.empty())
            return;
        orders.swap(nlc_eat_orders);
    }

    xr_vector<SEaten> touched;
    for (const auto& [id, at, radius, strength] : orders)
    {
        const auto it = std::find_if(nlc_eaten_places.begin(), nlc_eaten_places.end(), [id = id](const SEaten& E) { return E.id == id; });
        if (it != nlc_eaten_places.end())
        {
            touched.push_back(*it);
            nlc_eaten_places.erase(it);
        }
        if (strength != 0.f && radius > 0.1f)
        {
            nlc_eaten_places.push_back({id, at, radius, strength});
            touched.push_back(nlc_eaten_places.back());
        }
    }

    for (u32 z = 0; z < dm_cache_line; z++)
        for (u32 x = 0; x < dm_cache_line; x++)
        {
            Slot* S = cache[z][x];
            if (S->empty || S->type == stPending) // a waiting one takes the places into account when its turn comes
                continue;
            if (std::none_of(touched.begin(), touched.end(), [S](const SEaten& E) { return E.near_slot(*S); }))
                continue;
            cache_Task(x, z, S); // the same slot anew, at once: waiting, its grass would be gone for a few frames
            cache_task.pop_back();
            cache_Decompress(S);
            S->frame = 0; // drawn in this frame already
            S->nlc_anew = true;
        }
}

void CDetailManager::cache_Initialize()
{
    // Centroid
    cache_cx = 0;
    cache_cz = 0;

    // Initialize cache-grid
    Slot* slt = cache_pool;
    for (u32 i = 0; i < dm_cache_line; i++)
        for (u32 j = 0; j < dm_cache_line; j++, slt++)
        {
            cache[i][j] = slt;
            cache_Task(j, i, slt);
        }
    VERIFY(cache_Validate());

    for (u32 _mz1 = 0; _mz1 < dm_cache1_line; _mz1++)
    {
        for (u32 _mx1 = 0; _mx1 < dm_cache1_line; _mx1++)
        {
            CacheSlot1& MS = cache_level1[_mz1][_mx1];
            for (int _z = 0; _z < dm_cache1_count; _z++)
                for (int _x = 0; _x < dm_cache1_count; _x++)
                    MS.slots[_z * dm_cache1_count + _x] = &cache[_mz1 * dm_cache1_count + _z][_mx1 * dm_cache1_count + _x];
        }
    }
}

void CDetailManager::cache_Task(int gx, int gz, Slot* D)
{
    const int sx = cg2w_X(gx);
    const int sz = cg2w_Z(gz);
    DetailSlot& DS = QueryDB(sx, sz);

    D->empty = (DS.id0 == DetailSlot::ID_Empty) && (DS.id1 == DetailSlot::ID_Empty) && (DS.id2 == DetailSlot::ID_Empty) && (DS.id3 == DetailSlot::ID_Empty);

    // Unpacking
    const u32 old_type = D->type;
    D->type = stPending;
    D->sx = sx;
    D->sz = sz;

    D->vis.box.min.set(sx * dm_slot_size, DS.r_ybase(), sz * dm_slot_size);
    D->vis.box.max.set(D->vis.box.min.x + dm_slot_size, DS.r_ybase() + DS.r_yheight(), D->vis.box.min.z + dm_slot_size);
    D->vis.box.grow(EPS_L);

    for (u32 i = 0; i < dm_obj_in_slot; i++)
    {
        auto& SP = D->G[i];
        SP.id = DS.r_id(i);
        SP.items.clear();
        SP.r_items.clear();
    }

    if (old_type != stPending)
    {
        VERIFY(stPending == D->type);
        cache_task.push_back(D);
    }
}

void CDetailManager::cache_Update(int v_x, int v_z, const Fvector& view)
{
    ZoneScoped;

    nlc_eaten_update(); // NLC

    const bool bNeedMegaUpdate = (cache_cx != v_x) || (cache_cz != v_z);

    {
        if (v_x > cache_cx)
        {
            while (cache_cx != v_x)
            {
                // shift matrix to left
                cache_cx++;
                for (u32 z = 0; z < dm_cache_line; z++)
                {
                    Slot* S = cache[z][0];
                    for (u32 x = 1; x < dm_cache_line; x++)
                        cache[z][x - 1] = cache[z][x];
                    cache[z][dm_cache_line - 1] = S;
                    cache_Task(dm_cache_line - 1, z, S);
                }
                // R_ASSERT(cache_Validate());
            }
        }
        else
        {
            while (cache_cx != v_x)
            {
                // shift matrix to right
                cache_cx--;
                for (u32 z = 0; z < dm_cache_line; z++)
                {
                    Slot* S = cache[z][dm_cache_line - 1];
                    for (u32 x = dm_cache_line - 1; x > 0; x--)
                        cache[z][x] = cache[z][x - 1];
                    cache[z][0] = S;
                    cache_Task(0, z, S);
                }
                // R_ASSERT(cache_Validate());
            }
        }

        if (v_z > cache_cz)
        {
            while (cache_cz != v_z)
            {
                // shift matrix down a bit
                cache_cz++;
                for (u32 x = 0; x < dm_cache_line; x++)
                {
                    Slot* S = cache[dm_cache_line - 1][x];
                    for (u32 z = dm_cache_line - 1; z > 0; z--)
                        cache[z][x] = cache[z - 1][x];
                    cache[0][x] = S;
                    cache_Task(x, 0, S);
                }
                // R_ASSERT(cache_Validate());
            }
        }
        else
        {
            while (cache_cz != v_z)
            {
                // shift matrix up
                cache_cz--;
                for (u32 x = 0; x < dm_cache_line; x++)
                {
                    Slot* S = cache[0][x];
                    for (u32 z = 1; z < dm_cache_line; z++)
                        cache[z - 1][x] = cache[z][x];
                    cache[dm_cache_line - 1][x] = S;
                    cache_Task(x, dm_cache_line - 1, S);
                }
                // R_ASSERT (cache_Validate());
            }
        }
    }

    // Task performer
    // NLC (Quark port): a big backlog (the whole cache after a load or a teleport, a fast jump over several slots) is decompressed at once on all
    // cores instead of nearest-first a few slots per frame. One row ( dm_cache_line slots, a normal slot crossing ) stays on the old spread-out
    // path: the renderer waits for this task, so a row at once would stall the frame on few cores. cache_Decompress touches only its own slot (per-slot seed, thread_local
    // collider in xrXRC), so the slots can run in any order on any thread. Runs on the std parallel pool, not TTAPI: we are inside a TTAPI task here.
    if (ps_r__detail_mt_decompress && cache_task.size() > 2 * dm_cache_line)
    {
        const u32 count = cache_task.size();
        const auto started = std::chrono::steady_clock::now();
        std::for_each(std::execution::par, cache_task.begin(), cache_task.end(), [this](Slot* S) { cache_Decompress(S); });
        cache_task.clear();
        if (count > 1024)
            Msg("* [DETAILS] %u grass slots decompressed in %.1f ms", count,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }
    else if (cache_task.size() == dm_cache_size) // full unpack, first time
    {
        while (!cache_task.empty())
        {
            // Decompress and remove task
            const u32 bestId = cache_task.size() - 1;
            cache_Decompress(cache_task[bestId]);
            cache_task.erase(bestId);
        }
    }
    else
    {
        const u32 invalidIndex = u32(-1);
        u32 bestIndexes[dm_max_decompress];
        std::fill_n(bestIndexes, dm_max_decompress, invalidIndex);

        float bestDistances[dm_max_decompress];
        std::fill_n(bestDistances, dm_max_decompress, flt_max);

        const auto bestDistancesBegin = std::begin(bestDistances);
        const auto bestDistancesEnd = std::end(bestDistances);
        ptrdiff_t maxIdx = 0;

        for (u32 i = 0, size = cache_task.size(); i < size; ++i)
        {
            // Gain access to data
            const Slot* S = cache_task[i];
            VERIFY(stPending == S->type);

            // Estimate
            Fvector C;
            S->vis.box.getcenter(C);
            const float D = view.distance_to_sqr(C);

            // Select
            if (D < bestDistances[maxIdx])
            {
                bestDistances[maxIdx] = D;
                bestIndexes[maxIdx] = i;

                const auto maxIt = std::max_element(bestDistancesBegin, bestDistancesEnd);
                maxIdx = std::distance(bestDistancesBegin, maxIt);
            }
        }

        std::sort(bestIndexes, bestIndexes + dm_max_decompress);

        for (int i = dm_max_decompress - 1; i >= 0; --i)
        {
            const u32 bestId = bestIndexes[i];

            if (bestId != invalidIndex)
            {
                // Decompress and remove task
                cache_Decompress(cache_task[bestId]);
                cache_task.erase(bestId);
            }
        }
    }

    if (bNeedMegaUpdate)
    {
        for (u32 _mz1 = 0; _mz1 < dm_cache1_line; _mz1++)
        {
            for (u32 _mx1 = 0; _mx1 < dm_cache1_line; _mx1++)
            {
                CacheSlot1& MS = cache_level1[_mz1][_mx1];
                MS.empty = TRUE;
                MS.vis.clear();
                for (const auto& slot : MS.slots)
                {
                    Slot* PS = *slot;
                    Slot& S = *PS;
                    MS.vis.box.merge(S.vis.box);
                    if (!S.empty)
                        MS.empty = FALSE;
                }
                MS.vis.box.getsphere(MS.vis.sphere.P, MS.vis.sphere.R);
            }
        }
    }
}

DetailSlot& CDetailManager::QueryDB(int sx, int sz)
{
    const int db_x = sx + dtH.offs_x;
    const int db_z = sz + dtH.offs_z;
    if ((db_x >= 0) && (db_x < int(dtH.size_x)) && (db_z >= 0) && (db_z < int(dtH.size_z)))
    {
        const u32 linear_id = db_z * dtH.size_x + db_x;
        return dtSlots[linear_id];
    }

    // Empty slot
    DS_empty.w_id(0, DetailSlot::ID_Empty);
    DS_empty.w_id(1, DetailSlot::ID_Empty);
    DS_empty.w_id(2, DetailSlot::ID_Empty);
    DS_empty.w_id(3, DetailSlot::ID_Empty);
    return DS_empty;
}
