#pragma once
// NLC: current on what an electric poltergeist holds ( docs/POLTERGEIST_DESIGN.md 2b ): arcs over the real shape of the thing, sparks, a thread to where it
// hides. Before the throw the thread flares: that is the warning and the clue.
// Without a free line to the thing there is no thread: current climbs out of the floor onto it. A tail in flight, a crackle where it lands. No damage of its own, no light.
#include "../../../../xr_3da/nlc_fx.h"

class CPoltergeist;
class CPolterTele;
class CPhysicsShellHolder;

class CPolterTeleFx
{
    struct SSpot
    {
        Fvector p, n; // in the thing's own space
    };
    struct STrail
    {
        Fvector p, off[2];
        float at;
    };
    struct SThing
    {
        u16 id{u16(-1)};
        bool flies{}, seen{};
        bool line{true}; // from it to the thing
        float next_floor{}, floor{-1.f}; // m below the thing, -1: too far
        float since{}, next_shape{}, next_spark{}, next_tick{};
        float size{}; // m, from its middle to its farthest spot
        Fvector shaped_at{}, v{};
        xr_vector<SSpot> spots;
        xr_vector<STrail> trail;
        xr_vector<SNlcFxRibbon> arcs;
    };
    struct SSpark
    {
        Fvector p, v;
        float born, life, k;
    };
    struct SBurst
    {
        Fvector p;
        float at, size, next_shape;
        xr_vector<SNlcFxRibbon> arcs;
    };

    CPoltergeist* m_object;
    bool m_use{};
    xr_vector<SThing> m_things;
    xr_vector<SSpark> m_sparks;
    xr_vector<SBurst> m_bursts;
    ref_sound m_tick, m_crackle;

    void find_spots(CPhysicsShellHolder* O, SThing& T);
    void shape_held(SThing& T, const Fmatrix& X, const Fvector& c, float now, float tell);
    void flight(SThing& T, const Fmatrix& X, const Fvector& c, float now);
    void impact(const Fvector& p, const Fvector& v, float size, float now);
    void sparks(float now, float dt);
    void spark(const Fvector& p, const Fvector& v, float now, float k);

public:
    explicit CPolterTeleFx(CPoltergeist* object) : m_object(object) {}

    void load(LPCSTR section);
    void frame(CPolterTele& tele, float now, float dt, u16 thrown, float throw_at, float tell); // thrown: what is about to fly at throw_at
    void flies(u16 id); // it has just been thrown
    void clear();
};

namespace nlc_polter
{
extern int g_tele_fx; // console nlc_polter_tele_fx
}
