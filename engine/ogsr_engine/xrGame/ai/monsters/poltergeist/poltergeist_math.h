#pragma once
// NLC: small helpers of the poltergeist's own files
#include "../../../Level.h"

namespace nlc_polter
{
inline float step(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
inline float towards(float now, float to, float rate, float dt) { return now + (to - now) * (1.f - std::exp(-rate * dt)); }
inline bool ray(const Fvector& from, const Fvector& dir, float range, float& at) // walls and ground only
{
    collide::rq_result R;
    if (!Level().ObjectSpace.RayPick(from, dir, range, collide::rqtStatic, R, nullptr))
        return false;
    at = R.range;
    return true;
}
inline bool free_static(const Fvector& a, const Fvector& b)
{
    Fvector d;
    d.sub(b, a);
    const float len = d.magnitude();
    float at;
    return len < 0.05f || !ray(a, d.div(len), len, at);
}
} // namespace nlc_polter
