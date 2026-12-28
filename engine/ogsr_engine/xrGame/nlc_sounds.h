#pragma once
// NLC: sounds of the poltergeists and of burning things ( docs/POLTERGEIST_DESIGN.md 6.12, 6.13 ). Several files in a key, with commas: one of them by chance
#include "ai_sounds.h"

namespace nlc_snd
{
inline void create(ref_sound& S, LPCSTR section, LPCSTR key, LPCSTR def, int type = SOUND_TYPE_WORLD)
{
    LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, key, def);
    if (name && *name)
        S.create(name, st_Effect, type);
}

struct SSet // heard once, nobody stops it
{
    ref_sound s[3];
    u32 n{};

    void load(LPCSTR section, LPCSTR key, LPCSTR def, int type = SOUND_TYPE_WORLD)
    {
        LPCSTR all = READ_IF_EXISTS(pSettings, r_string, section, key, def);
        n = 0;
        const int most = all && *all ? std::min(_GetItemCount(all), 3) : 0;
        for (int i = 0; i < most; ++i)
        {
            string_path name;
            _GetItem(all, i, name);
            if (*name)
                s[n++].create(name, st_Effect, type);
        }
    }
    // Fvector2: m, whole up to the first, nothing from the second
    void play(CObject* O, const Fvector& p, float vol, float pitch, Fvector2 range, u32 flags = 0)
    {
        if (!n)
            return;
        ref_sound& S = s[n > 1 ? ::Random.randI(int(n)) : 0];
        if (!S._handle())
            return;
        Fvector at = flags & sm_2D ? Fvector{} : p;
        S.play_no_feedback(O, flags, 0.f, &at, &vol, &pitch, &range);
    }
    void free()
    {
        for (ref_sound& S : s)
            S.destroy();
        n = 0;
    }
};

// a warning: as long as s says, from its beginning. Whoever starts it stops it when the attack comes
inline void starts(ref_sound& S, CObject* O, const Fvector& p, float vol, float pitch, const Fvector2& range)
{
    if (!S._handle())
        return;
    S.stop();
    S.play_at_pos(O, p);
    if (!S._feedback())
        return;
    S.set_range(range.x, range.y);
    S.set_volume(vol);
    S.set_frequency(pitch);
}
inline float pitch_for(const ref_sound& S, float s, float least = 0.6f, float most = 1.7f)
{
    const float len = S.get_length_sec();
    return len > 0.05f && s > 0.05f ? std::clamp(len / s, least, most) : 1.f;
}
inline void moves(ref_sound& S, const Fvector& p)
{
    if (S._feedback())
        S.set_position(p);
}

// a loop: starts by itself, nothing left of its volume: it ends
inline void loops(ref_sound& S, CObject* O, const Fvector& p, float vol, float pitch, const Fvector2& range, u32 flags = 0)
{
    if (vol < 0.01f)
    {
        S.stop();
        return;
    }
    if (!S._handle())
        return;
    const Fvector at = flags & sm_2D ? Fvector{} : p;
    if (!S._feedback())
    {
        S.play_at_pos(O, at, sm_Looped | flags);
        if (!S._feedback())
            return;
        S.set_range(range.x, range.y);
    }
    S.set_position(at);
    S.set_volume(vol);
    S.set_frequency(pitch);
}
} // namespace nlc_snd
