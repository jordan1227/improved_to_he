// DetailManager.h: interface for the CDetailManager class.
//
//////////////////////////////////////////////////////////////////////

#pragma once

#include "detailformat.h"
#include "detailmodel.h"

const int dm_max_decompress = 7;
const int dm_cache1_count = 4; //
const int dm_max_objects = 64;
const int dm_obj_in_slot = 4;
const float dm_slot_size = DETAIL_SLOT_SIZE;

const u32 dm_max_cache_size = 62001 * 2; // assuming max dm_size = 124

extern u32 dm_size;
extern u32 dm_cache1_line;
extern u32 dm_cache_line;
extern u32 dm_cache_size;
extern float dm_fade;
extern u32 dm_current_size; //				= iFloor((float)ps_r__detail_radius/4)*2;				//!
extern u32 dm_current_cache1_line; //		= dm_current_size*2/dm_cache1_count;		//! dm_current_size*2 must be div dm_cache1_count
extern u32 dm_current_cache_line; //		= dm_current_size+1+dm_current_size;
extern u32 dm_current_cache_size; //		= dm_current_cache_line*dm_current_cache_line;
extern float dm_current_fade; //				= float(2*dm_current_size)-.5f;
extern float ps_current_detail_density;
extern int ps_r__detail_occlusion; // NLC (Quark port): grass tile occlusion predication, 1 = on ( default ), live

struct DetailVertData
{
    float data[6];
};

class ECORE_API CDetailManager
{
public:
    static constexpr float max_fade_distance = 99999.f;

private:
    struct SlotItem
    {
        // один кустик
        float scale{};
        float scale_calculated{};

        Fmatrix xform{};

        float alpha{};
        float alpha_target{};
        float lod_rank{}; // NLC ( grass thinning ): fixed [ 0, 1 ) per blade from its position, kept while rank < keep share

        FloraVertData data{};
    };
    using SlotItemVec = xr_vector<SlotItem*>;
    struct SlotPart
    { //
        u32 id{}; // ID модельки
        xr_vector<SlotItem> items; // список кустиков
        SlotItemVec r_items; // список указателей на кустики for render
    };
    enum SlotType
    {
        stReady = 0, // Ready to use
        stPending, // Pending for decompression

        stFORCEDWORD = 0xffffffff
    };
    struct Slot
    { // распакованый слот размером DETAIL_SLOT_SIZE
        struct
        {
            u32 empty : 1;
            u32 type : 1;
            u32 frame : 30;
        };
        int sx, sz; // координаты слота X x Y
        vis_data vis; //
        SlotPart G[dm_obj_in_slot]; //
        bool hidden;
        bool nlc_anew{}; // NLC: rebuilt in place while it was on the screen ( nlc_eaten_update ): its blades do not fade in again
        float lod_cover{}; // NLC ( grass thinning ): sum of ( scale x R )^2 of the slot's blades
        Fvector lod_ground{0.f, 1.f, 0.f}; // NLC: mean ground normal of the slot

        Slot()
            : G{}
        {
            frame = 0;
            empty = 1;
            type = stReady;
            sx = sz = 0;
            vis.clear();
        }
    };
    struct CacheSlot1
    {
        u32 empty;
        vis_data vis;
        Slot** slots[dm_cache1_count * dm_cache1_count];
        CacheSlot1()
            : slots{}
        {
            empty = 1;
            vis.clear();
        }
    };
    class vis_list_inner : public xr_vector<SlotItemVec*>
    {
    public:
        u32 instance_count{};
        xr_vector<u32> tiles; // NLC (Quark port): m_tiles index per entry; empty when tile occlusion is off

        void clear()
        {
            xr_vector<SlotItemVec*>::clear();
            tiles.clear();
        }
    };

    // NLC (Quark port, docs/QUARK_PERF_PORT_DESIGN.md item 2): grass tile occlusion predication. Grass slots are grouped in
    // 16 m tiles ( 8 x 8 slots ); before the main-pass grass, each tile's box is drawn depth-test-only into an occlusion
    // predicate and the tile's grass is drawn under SetPredication, so the GPU skips grass hidden behind terrain and
    // buildings with no CPU readback. Immediate context, main colour pass only ( never shadows, sun, rain or the PiP scope ).
    struct GrassTile
    {
        u32 key{};
        Fbox box{}; // merged boxes of its slots that have grass to draw this frame
        u32 indices{}; // of its instances: a small tile costs less drawn than predicated
    };
    struct GrassTileQuery
    {
        u32 key{};
        ID3D11Predicate* predicate{};
        bool visible{};
    };
    // the CPU runs up to 3 frames ahead: the history is read from the oldest of 4 frames, so it is usually ready
    static constexpr u32 grass_tile_pools = 4;
    static constexpr int grass_tile_shift = 3; // 8 x 8 slots of 2 m
    static u32 grass_tile_key(const Slot& S) { return (u32(S.sx >> grass_tile_shift) & 0xffffu) << 16 | (u32(S.sz >> grass_tile_shift) & 0xffffu); }

    xr_vector<GrassTile> m_tiles; // built by UpdateVisibleM ( MT_CALC ), read by the main pass after the wait
    xr_unordered_map<u32, u32> m_tile_map; // key -> m_tiles index
    xr_vector<std::pair<u32, SlotItemVec*>> m_tile_sort; // scratch: lists reordered tile by tile, nearer tiles first
    xr_vector<u32> m_tile_rank;
    xr_vector<u32> m_tile_order;

    xr_vector<ID3D11Predicate*> m_tile_predicates[grass_tile_pools]; // ring of per-frame pools, grow only
    u32 m_tile_pool{};
    xr_vector<GrassTileQuery> m_tile_queries[grass_tile_pools]; // per pool: the frame's queries, sorted by key ( capacity kept )
    bool m_tile_failed{}; // CreatePredicate failed: off until the next Unload ( the console value is left alone )
    xr_vector<ID3D11Predicate*> m_tile_pred; // per m_tiles index: this pass's predicate, null = drawn unconditionally
    ref_geom m_tile_geom;
    ref_shader m_tile_shader;

    u32 grass_tile_index(const Slot& S);
    void sort_grass_tiles(const Fvector& eye);
    bool query_grass_tiles(CBackend& cmd_list);
    void release_grass_tiles();

    int dither[16][16];

    IReader* dtFS;
    DetailHeader dtH;
    DetailSlot* dtSlots; // note: pointer into VFS
    DetailSlot DS_empty;

    xr_vector<CDetail> objects;
    xr_vector<vis_list_inner> m_visibles; // per object store vector of pointer to draw items

    xrXRC xrc;
    CacheSlot1** cache_level1;
    Slot*** cache; // grid-cache itself
    svector<Slot*, dm_max_cache_size> cache_task; // non-unpacked slots
    Slot* cache_pool; // just memory for slots
    int cache_cx;
    int cache_cz;

    void UpdateVisibleM();

    static void SetupCBuffer(CBackend& cmd_list, const ref_pass& pass, bool shadows);

    void hw_Render(CBackend& cmd_list, bool shadows, light* L);

    // NLC ( SSS 24 far-grass LOD ): lod_d2 > 0 draws only the items nearer ( far_side false ) or farther than sqrt( lod_d2 )
    // NLC (Quark port): tile_pred non-null = main pass with tile predicates ( indexed by vis_list.tiles )
    static u32 render_items(CBackend& cmd_list, const CDetail& object, const vis_list_inner& vis_list, bool shadows, light* L, float lod_d2 = 0.f, bool far_side = false,
                            ID3D11Predicate* const* tile_pred = nullptr);

    std::future<void> awaiter;
    std::atomic_bool async_started{};
    SpinLock check_lock;

    void MT_CALC();

    // get unpacked slot
    DetailSlot& QueryDB(int sx, int sz);

    void cache_Initialize();
    void cache_Update(int sx, int sz, const Fvector& view);
    void cache_Task(int gx, int gz, Slot* D);
    void cache_Decompress(Slot* D);

    // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.15 ): places where the grass is eaten away ( nlc_grass_eat ). A blade's share is worked out when its slot is
    // unpacked: the middle stays bare, further out short brown stumps. Only the slots around a new or a gone place are unpacked again
    struct SEaten
    {
        u32 id;
        Fvector at;
        float radius, strength;
        bool near_slot(const Slot& S) const;
    };
    static xr_vector<SEaten> nlc_eaten_places; // outlives a reload of the grass ( vid_restart ); changed by cache_Update only
    void nlc_eaten_update();
    static float nlc_eaten(const Fvector& at); // 0 = untouched .. 1 = bare
    static float nlc_frost(const Fvector& at, float q); // 0 = no ice zone near, else 0.02 + how white at rest; q: 0 .. 1, the blade's own

    // cache grid to world
    int cg2w_X(int x) const { return cache_cx - dm_size + x; }
    int cg2w_Z(int z) const { return cache_cz - dm_size + (dm_cache_line - 1 - z); }
    // world to cache grid
    int w2cg_X(int x) const { return x - cache_cx + dm_size; }
    int w2cg_Z(int z) const { return cache_cz - dm_size + (dm_cache_line - 1 - z); }

public:
    bool need_init{};

public:
    CDetailManager();
    virtual ~CDetailManager();

    void StartCalculationAsync();

    void Load();
    void Unload();
    void Render(CBackend& cmd_list, bool shadows = false, light* L = nullptr);
    void Clear();
};
