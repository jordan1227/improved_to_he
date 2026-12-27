#pragma once
// NLC: the tendrils and the hole of the Greedy ( docs/ANOMALY_VISUALS_DESIGN.md 5.22 ). The game moves them ( xrGame\NlcTendrils.cpp ) and leaves
// their shape here, the R4 renderer draws them ( r4_rendertarget_phase_nlc_tendrils.cpp ). Main thread only

struct SNlcTendrilNode
{
    Fvector p; // axis of the tendril
    Fvector n; // normal of the ground or wall under it
    float r; // its radius, m
    float u; // 0 root .. 1 tip
    float h; // m from the axis to the ground or wall
    float hot{}; // how its cracks glow here
};

struct SNlcTendril
{
    float seed{};
    float solid{}; // 0 glassy as made .. 1 solid
    xr_vector<SNlcTendrilNode> nodes;
};

struct SNlcTendrils
{
    u16 id{u16(-1)};
    Fvector c{}, n{0.f, 1.f, 0.f}; // the middle on the ground, its normal
    float full{8.f}, gone{14.f}; // m from the camera: wholly there, not there at all
    float pit_x{}, pit_z{}, depth{0.55f}; // half axes of the hole, m; how deep it looks
    float reach{}; // no part of it is further from the middle, m
    float dead{}; // m of dead ground round it
    float time{};
    Fvector dark{}, light{}, glow{}; // colours, linear
    float gloss{};
    u32 count{}; // that many of the strands are in use
    xr_vector<SNlcTendril> strands;
    float sim_ms{}; // what moving it costs, smoothed

    float seen(float dist) const // 0 .. 1
    {
        const float t = std::clamp((gone - dist) / std::max(gone - full, 0.1f), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }
};

ENGINE_API extern int ps_nlc_tendrils; // console, session: 0 = neither moved nor drawn
ENGINE_API extern Fvector4 ps_nlc_tendrils_stat; // drawn last frame: Greedies, vertices, ms of the processor for their shapes ( smoothed )
ENGINE_API xr_vector<SNlcTendrils>& nlc_tendrils_all();
ENGINE_API SNlcTendrils& nlc_tendrils_of(u16 id); // makes it; valid until the next one is made or removed
ENGINE_API void nlc_tendrils_remove(u16 id);
ENGINE_API void nlc_tendrils_clear(); // level change
