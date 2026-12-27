// NLC: walls, steps and edges round the pool of the fruit punch ( docs/ANOMALY_VISUALS_DESIGN.md 5.11e C, CCustomZone::nlc_gas_measure ): its gas ends there softly.
// a, b: how far it may spread in eight directions, the first along x, then towards z, in 1 / m, 0 = as far as it likes; p: from the middle, m
float nlc_gas_reach(float4 a, float4 b, float2 p)
{
    const float v[8] = {a.x, a.y, a.z, a.w, b.x, b.y, b.z, b.w};
    float k = atan2(p.y, abs(p.x) < 1e-4f ? 1e-4f : p.x) * 1.2732395f;
    k += k < 0.0f ? 8.0f : 0.0f;
    const uint i = (uint)k;
    return 1.0f - smoothstep(-0.4f, 0.0f, length(p) - 1.0f / max(lerp(v[i & 7], v[(i + 1) & 7], k - i), 0.05f));
}
