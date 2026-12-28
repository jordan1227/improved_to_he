#pragma once
// NLC: an electric arc for the ribbons of nlc_fx.h: a line broken in the middle again and again
#include "../xr_3da/nlc_fx.h"

namespace nlc_arcs
{
inline Fvector some_dir(CRandom& rnd)
{
    Fvector v;
    do
    {
        v.x = rnd.randF(-1.f, 1.f); // one by one: the order of arguments is not fixed
        v.y = rnd.randF(-1.f, 1.f);
        v.z = rnd.randF(-1.f, 1.f);
    } while (v.square_magnitude() < 0.01f);
    return v.normalize();
}

inline void line(xr_vector<SNlcFxRibbon>& out, CRandom& rnd, const Fcolor& color, const xr_vector<Fvector>& p, float width, float k)
{
    SNlcFxRibbon& R = out.emplace_back();
    R.arc = true;
    R.color = color;
    for (size_t i = 0; i < p.size(); ++i)
        R.pts.push_back({p[i], width, float(i), k * rnd.randF(0.75f, 1.f)});
}

inline void arc(xr_vector<SNlcFxRibbon>& out, CRandom& rnd, const Fcolor& color, const Fvector& a, const Fvector& b, float amp, float width, float k, u32 halvings, u32 branches)
{
    xr_vector<Fvector> p{a, b}, q;
    const float len = a.distance_to(b);
    float kink = amp * len * 0.42f;
    for (u32 n = 0; n < halvings; ++n)
    {
        q.clear();
        for (size_t i = 0; i + 1 < p.size(); ++i)
        {
            q.push_back(p[i]);
            Fvector m;
            m.lerp(p[i], p[i + 1], 0.5f).mad(some_dir(rnd), kink * rnd.randF(0.3f, 1.f));
            q.push_back(m);
        }
        q.push_back(p.back());
        p.swap(q);
        kink *= 0.52f;
    }
    line(out, rnd, color, p, width, k);
    for (u32 n = 0; n < branches; ++n)
    {
        const size_t i = 1 + size_t(rnd.randI(int(p.size()) - 2));
        Fvector d, e = p[i];
        d.sub(p[std::min(i + 2, p.size() - 1)], p[i - 1]).normalize_safe();
        q.clear();
        q.push_back(e);
        for (u32 j = 0; j < 4; ++j)
        {
            Fvector s = d;
            s.mad(some_dir(rnd), 0.7f);
            e.mad(s, len * 0.06f);
            q.push_back(e);
        }
        line(out, rnd, color, q, width * 0.6f, k * 0.5f);
    }
}
} // namespace nlc_arcs
