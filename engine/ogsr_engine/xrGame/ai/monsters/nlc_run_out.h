#pragma once

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.18 ): a landing clip without a way of its own ( the snork's roll ) is carried along a line. The speed is
// set every frame from what is left of the way and of the time, so the body and the clip come to rest together
struct SNlcRunOut
{
    u32 end{}; // Device.dwTimeGlobal, 0 = none
    u32 began{};
    float len{}; // m
    Fvector from{};

    void start(const Fvector& at, float length, float seconds)
    {
        from = at;
        len = length;
        began = Device.dwTimeGlobal;
        end = Device.dwTimeGlobal + std::max(u32(seconds * 1000.f), 1u);
    }

    bool running() const { return end && Device.dwTimeGlobal < end; }
    // it still had a way to go when the path under it went away
    bool cut_short(const Fvector& at) const { return Device.dwTimeGlobal > began + 150 && end > Device.dwTimeGlobal + 250 && len - from.distance_to_xz(at) > 0.5f; }

    float speed(const Fvector& at) const // m/s, it slows down towards the end
    {
        const float left = len - from.distance_to_xz(at), s = float(int(end - Device.dwTimeGlobal)) * 0.001f;
        return s > 0.02f && left > 0.02f ? std::min(1.4f * left / s, 8.f) : 0.f;
    }
};
