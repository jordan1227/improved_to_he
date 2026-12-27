#pragma once
// NLC: zones that are only seen because they bend the finished picture ( docs/ANOMALY_VISUALS_DESIGN.md 5.32 ): the threads of a Flytrap, the wrong memory of
// a Matrix. The game leaves them here ( xrGame\CustomZone.cpp, section key nlc_lens ), the R4 renderer draws them ( r4_rendertarget_phase_nlc_lens.cpp ).
// Main thread only

enum ENlcLens : int
{
    eNlcLensFlytrap,
    eNlcLensMatrix,
    eNlcLensKinds
};

struct SNlcLensCfg // misc\nlc_lens.ltx
{
    int look[eNlcLensKinds]{1, 1}; // Flytrap: 0 curves, 1 threads; Matrix: 0 the picture doubled, 1 pieces of it
    float strength[eNlcLensKinds][3]{{0.5f, 0.8f, 1.1f}, {0.5f, 0.8f, 1.1f}}; // weak, average, strong
    float gone[eNlcLensKinds]{26.f, 40.f}; // m from the camera to its edge: not seen from there on
    // somebody stands in a Matrix for a blink: s until the next time, from, to; 0 = never. One clock for all of them
    Fvector2 figure[3]{{0.f, 0.f}, {40.f, 90.f}, {20.f, 50.f}}; // weak, average, strong
    float figure_time{1.6f}; // s he is there
    Fvector2 ghost{2.2f, 3.2f}; // s an afterimage lasts, from, to; 0 = none
    float tell{1.f}; // how clearly a phantom slips apart for the one with a good psy mask, 0 = not at all
    // what a Matrix takes from the psy health of the actor in its middle, share per second before the suit and the difficulty; all 0 = it hits him as it hits everybody
    float drain[3]{0.05f, 0.1f, 0.2f}; // weak, average, strong
    float drain_edge{0.33f}; // share of it at the edge
    float letgo{2.f}; // s until it has let him go after he is out
    float echo{0.7f}; // what is heard near him comes back late in it, 0 = not
};

struct SNlcLens
{
    u16 id{u16(-1)};
    ENlcLens kind{};
    int tier{1}; // 0 weak, 1 average, 2 strong
    Fvector c{}; // middle
    float r{}; // radius, m
    Fvector ground{}, up{0.f, 1.f, 0.f}; // a place on the ground below the middle, its normal
    bool on{};
    Fvector touch{}; // what flew in last, where it is
    float touched{-1000.f}; // Device.fTimeGlobal when it came in
    // the renderer's own
    float k{}; // fades in and out
    Fvector foot{};
    float man_at{-1000.f}; // the last figure: when
};

// the afterimage of a phantom that is gone: the picture it was last seen in, its shape cut out by the depth of that picture
struct SNlcGhost
{
    u16 id{u16(-1)};
    Fvector c{}; // middle
    float r{};
    float asked{}; // Device.fTimeGlobal
    float at{-1.f}; // when the picture was kept, below 0 = not yet
    int slot{-1}; // which one
    float lasts{}; // s
};

// a phantom slips out of its own shape for a moment ( 5.35 ); the renderer finds it by its id
struct SNlcTell
{
    u16 id{u16(-1)};
    float at{}; // Device.fTimeGlobal
    float k{}; // 0 .. 1 how clearly
};
constexpr float NLC_TELL_TIME = 1.1f; // s

ENGINE_API extern int ps_nlc_lens; // console: 0 = not drawn
ENGINE_API extern Fvector4 ps_nlc_lens_stat; // last frame: zones drawn, share of the screen they cover ( summed up ), pictures kept so far
ENGINE_API SNlcLensCfg& nlc_lens_cfg();
ENGINE_API xr_vector<SNlcLens>& nlc_lens_all();
ENGINE_API SNlcLens* nlc_lens_find(u16 id);
ENGINE_API SNlcLens& nlc_lens_of(u16 id); // makes it; valid until the next one is made or removed
ENGINE_API void nlc_lens_remove(u16 id);
ENGINE_API void nlc_lens_clear(); // level change
ENGINE_API xr_vector<SNlcGhost>& nlc_ghosts();
ENGINE_API void nlc_ghost_ask(u16 id, const Fvector& c, float r);
ENGINE_API xr_vector<SNlcTell>& nlc_tells();
ENGINE_API void nlc_tell_ask(u16 id, float k);
ENGINE_API bool nlc_ghost_kept(u16 id); // true also when there is nothing to wait for: it is not on the screen, the lens is off
