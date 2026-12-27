#pragma once

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.21 ): when bones appear ( under a body that is dissolved ) and when they are gone, Device.dwTimeGlobal
struct SNlcCrumble
{
    u32 show_from{}, show_to{}; // equal: they are there from the beginning
    u32 gone_from{}, gone_to{};
    float ground{};

    bool on() const { return gone_to != 0; }
    float gone(u32 now) const // 0 .. 1
    {
        if (now >= gone_from)
            return gone_to > gone_from ? std::min(float(now - gone_from) / float(gone_to - gone_from), 1.f) : 1.f;
        if (now >= show_to)
            return 0.f;
        return now <= show_from ? 1.f : 1.f - float(now - show_from) / float(show_to - show_from);
    }
};
