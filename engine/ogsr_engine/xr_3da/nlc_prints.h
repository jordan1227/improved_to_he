#pragma once
// NLC: wet prints that whoever comes out of a Kisel leaves while its film sticks to him ( docs/ANOMALY_VISUALS_DESIGN.md 5.36 ), and how Kisel lights up in the
// player's torch. The game leaves them here ( xrGame\MosquitoBald.cpp, misc\nlc_acids.ltx [nlc_prints] ), the R4 renderer draws them
// ( r4_rendertarget_phase_nlc_prints.cpp ). Main thread only

enum ENlcPrint : int
{
    eNlcPrintBoot,
    eNlcPrintPaw,
    eNlcPrintHoof
};

struct SNlcPrintsCfg
{
    u32 most{96}; // at once, the oldest gives way; 0 = none
    float dry{24.f}; // s until it is gone
    float glow{1.f}, glow_time{10.f}; // purple, and s it fades in
    float flare{1.f}, flare_time{0.8f}; // brighter at the step
    float torch{0.8f}; // how a print lights up in the torch
    Fvector torch_film{0.35f, 0.7f, 1.1f}; // the film of a Kisel: weak, average, strong
    float gone{35.f}; // m from the camera
};

struct SNlcPrint
{
    Fvector p, up, dir; // middle on the ground, its normal, ahead ( in the plane of the ground )
    ENlcPrint kind{};
    float side{1.f}; // -1 left, 1 right
    float size{}; // m long
    float left{}; // 0 .. 1 film he had
    float at{}; // Device.fTimeGlobal
};

ENGINE_API SNlcPrintsCfg& nlc_prints_cfg();
ENGINE_API xr_vector<SNlcPrint>& nlc_prints_all();
ENGINE_API void nlc_print_add(const SNlcPrint& print);
ENGINE_API void nlc_prints_clear(); // level change
