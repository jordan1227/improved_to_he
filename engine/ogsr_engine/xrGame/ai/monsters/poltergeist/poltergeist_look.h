#pragma once
// NLC: the two looks of an electric poltergeist ( docs/POLTERGEIST_DESIGN.md 6.11 ): blue, or hot white with a violet haze. The arcs are made blue and change on their way out
#include "../../../../xr_3da/nlc_fx.h"

namespace nlc_polter
{
struct SElecLook
{
    bool white{};
    float strokes{}; // a second, from its core to the ground
    Fcolor c{0.45f, 0.65f, 1.f, 1.f}, light{0.45f, 0.65f, 1.f, 1.f};

    void load(LPCSTR section)
    {
        white = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_look_white", false);
        strokes = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_look_strokes", 2.f), 0.f, 10.f);
        if (white)
        {
            c.set(0.885f, 0.81f, 1.f, 1.f);
            light.set(0.47f, 0.385f, 0.69f, 1.f);
        }
    }
};

inline void arc_out(const SNlcFxRibbon& A, const SElecLook& L)
{
    SNlcFx& fx = nlc_fx();
    if (!L.white || A.pts.empty())
    {
        fx.ribbon() = A;
        return;
    }
    // only round the thin and bright ones. The second ribbon() may move the first one: one after the other
    if (const SNlcFxPoint& P = A.pts.front(); P.r < 0.08f && P.k > 0.4f && P.p.distance_to_sqr(Device.vCameraPosition) < _sqr(25.f))
    {
        SNlcFxRibbon& H = fx.ribbon();
        H = A;
        H.color.set(0.32f, 0.09f, 1.f, 1.f);
        for (SNlcFxPoint& Q : H.pts)
        {
            Q.r *= 5.5f;
            Q.k *= 0.34f;
        }
    }
    SNlcFxRibbon& R = fx.ribbon();
    R = A;
    R.color = L.c;
    for (SNlcFxPoint& Q : R.pts)
    {
        Q.r *= 1.35f;
        Q.k = std::min(Q.k * 1.35f, 1.f);
    }
}
inline void arcs_out(const xr_vector<SNlcFxRibbon>& all, const SElecLook& L)
{
    for (const SNlcFxRibbon& A : all)
        arc_out(A, L);
}
} // namespace nlc_polter
