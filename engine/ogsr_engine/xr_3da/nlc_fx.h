#pragma once
// NLC: ribbons and flames that code moves, not a particle file ( docs/POLTERGEIST_DESIGN.md 8, step 0 ). The game leaves them here
// ( xrGame\nlc_polter_test.cpp ), the R4 renderer draws them ( r4_rendertarget_phase_nlc_fx.cpp ). Main thread only.
// And what a draw is counted as by the cost log, console r_nlc_cost ( Layers\xrRender\Debug\nlcCost.h )

enum ENlcCost : u8
{
    nlcCostNone = 0,
    nlcCostShell, // the stones in the picture
    nlcCostShellShadow, // the same in every shadow map
    nlcCostStream, // ribbon of the flamethrower
    nlcCostFlames, // its flames and burning patches
    nlcCostEye, // the aura of a hidden fire poltergeist, its fireballs
    nlcCostSmoke,
    nlcCostArc,
    nlcCostSense, // the edge of the picture while a poltergeist senses him
    nlcCostDust, // the grains and the glow of some of them
    nlcCostHaze, // bent air
    nlcCostLight, // lights of the effects, with their shadow maps
    nlcCostBurner, // particles of a Burner: the yardstick
    nlcCostBurnerLight,
    nlcCostFrame, // the whole frame
    nlcCostCount
};

struct SNlcFxSprite // faces the camera
{
    enum : u8
    {
        foot = 0, // 64 pictures, round
        tall, // 4 x 16 pictures: one flame keeps one of the four
        long_,
        spark,
        smoke,
        grit, // lit, with a pale shimmer in the dark
        sheets
    };
    Fvector p;
    float w, h; // m
    float rot; // rad, 0 = upright, clockwise on the screen
    u32 color; // of a flame: alpha says which colour its tips have, nlc_fire_day.ps
    u8 sheet, frame;
    bool flip;
};

struct SNlcFxPoint
{
    Fvector p;
    float r; // m, half the width
    float m; // m along it
    float k; // brightness 0 .. 1
};

struct SNlcFxRibbon
{
    bool arc{}; // else burning fuel
    Fcolor color{1.f, 1.f, 1.f, 1.f};
    xr_vector<SNlcFxPoint> pts;
};

struct SNlcFxBend // bent air, nlc_fx_bend.ps
{
    Fvector p;
    float r; // m
    float shift; // m, 0.25 at most
    float k; // 0 .. 1
    float beat; // 0 .. 1, its own
    bool ring; // the edge of it runs outwards, else hot air
    float twist{}; // rad in its middle, 2.5 at most: a lens that turns what is behind it. Then shift and ring do not count
};

struct SNlcFxSoft // nlc_eye.ps: the aura of a hidden fire poltergeist, or one of its fireballs
{
    bool ball{};
    Fvector p{};
    float r{}; // m
    // the aura: where its hole looks ( unit ); a ball: its tail, m
    Fvector to{};
    float lit{}, glow{}, suck{}, hole{}, white{}; // the aura. lit: the edge burns, 0 .. 1 all round. A ball: glow is how hot it is
    float seed{};
    float time{}; // s, the aura has its own clock
    Fvector2 off{}; // its hole is so much beside the middle, 1 = its radius
    float wisp{}; // 0 .. 1 torn off its edge
    u8 tips{}; // colour of the ends of its flames, as nlc_flames::s_tips
    Fvector4 dents[4]{}; // where bullets went through: right, up ( 1 = its radius ), s ago, 1 = there is one
};

struct SNlcSense // nlc_sense.ps, one for all poltergeists
{
    float reach{}; // 0 .. 1 how far in from the edges
    float bright{};
    float beat{}; // 1 .. 0 when it notices him
    float fire{}; // 0 electric, 1 fire
    float steps{}, moving{}; // his own: how many, how fast now 0 .. 1
    float time{}; // s
    float width{1.5f}; // of a filament, pixels of 1080 lines
};

struct SNlcFx
{
    SNlcSense sense;
    xr_vector<SNlcFxSprite> sprites;
    xr_vector<SNlcFxBend> bends;
    xr_vector<SNlcFxSoft> soft;
    u32 soft_fine{2}; // 0 .. 2, how finely the auras are drawn
    xr_vector<SNlcFxRibbon> ribbons;
    u32 ribbons_n{}; // that many are in use
    xr_vector<SNlcFxRibbon> hud; // arcs over his hands and what he holds: from the eye, as player_hud places them, drawn with the camera of the hands
    u32 hud_n{};
    xr_vector<SNlcFxSprite> hud_sprites; // the same: flames ( tall ), sparks and smoke on his sleeves. The other sheets are not drawn there
    string128 what{}; // for the cost log
    float move_ms{}; // moving it all this frame, ms of the processor

    SNlcFxRibbon& ribbon() // the next one, empty
    {
        if (ribbons_n == ribbons.size())
            ribbons.emplace_back();
        SNlcFxRibbon& R = ribbons[ribbons_n++];
        R.pts.clear();
        return R;
    }
    SNlcFxRibbon& ribbon_hud()
    {
        if (hud_n == hud.size())
            hud.emplace_back();
        SNlcFxRibbon& R = hud[hud_n++];
        R.arc = true;
        R.pts.clear();
        return R;
    }
    void empty()
    {
        sprites.clear();
        hud_sprites.clear();
        bends.clear();
        soft.clear();
        ribbons_n = hud_n = 0;
        sense = SNlcSense{};
        move_ms = 0.f;
    }
};
ENGINE_API SNlcFx& nlc_fx();
