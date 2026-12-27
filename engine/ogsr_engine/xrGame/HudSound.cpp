//////////////////////////////////////////////////////////////////////
// HudSound.cpp:	структура для работы со звуками применяемыми в
//					HUD-объектах (обычные звуки, но с доп. параметрами)
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"

#include "HudSound.h"
#include "../xr_3da/x_ray.h"
#include "Actor.h"
#include "player_hud.h"

void HUD_SOUND::LoadSound(LPCSTR section, LPCSTR line, HUD_SOUND& hud_snd, int type)
{
    hud_snd.m_activeSnd = NULL;
    hud_snd.sounds.clear();

    string256 sound_line;
    strcpy_s(sound_line, line);
    int k = 0;
    while (pSettings->line_exist(section, sound_line))
    {
        SSnd& s = hud_snd.sounds.emplace_back();

        LoadSound(section, sound_line, s.snd, type, &s.volume, &s.delay, &s.freq);
        sprintf_s(sound_line, "%s%d", line, ++k);
    } // while

    ASSERT_FMT(!hud_snd.sounds.empty(), "there is no sounds [%s] for [%s]", line, section);

    // NLC: magazine / grenade-launcher reloads and shotgun tube loading (see nlc_actor_motion_kind);
    // weapon draw / holster sounds are tagged by the weapon (WeaponMagazined.cpp)
    const bool reload = strstr(line, "reload") || strstr(line, "snd_open_weapon") || strstr(line, "snd_add_cartridge") || strstr(line, "snd_close_weapon");
    hud_snd.m_nlc_speed_kind = reload ? NLC_SPEED_RELOAD : NLC_SPEED_NONE;
}

void HUD_SOUND::LoadSound(LPCSTR section, LPCSTR line, ref_sound& snd, int type, float* volume, float* delay, float* freq)
{
    LPCSTR str = pSettings->r_string(section, line);
    string256 buf_str;

    int count = _GetItemCount(str);
    R_ASSERT(count);

    _GetItem(str, 0, buf_str);
    snd.create(buf_str, st_Effect, type);

    if (volume != NULL)
    {
        *volume = 1.f;
        if (count > 1)
        {
            _GetItem(str, 1, buf_str);
            if (xr_strlen(buf_str) > 0)
                *volume = (float)atof(buf_str);
        }
    }

    if (delay != NULL)
    {
        *delay = 0;
        if (count > 2)
        {
            _GetItem(str, 2, buf_str);
            if (xr_strlen(buf_str) > 0)
                *delay = (float)atof(buf_str);
        }
    }

    if (freq != NULL)
    {
        *freq = 1.f;
        if (count > 3)
        {
            _GetItem(str, 3, buf_str);
            if (xr_strlen(buf_str) > 0)
                *freq = (float)atof(buf_str);
        }
    }
}

void HUD_SOUND::DestroySound(HUD_SOUND& hud_snd)
{
    xr_vector<SSnd>::iterator it = hud_snd.sounds.begin();
    for (; it != hud_snd.sounds.end(); ++it)
        (*it).snd.destroy();
    hud_snd.sounds.clear();

    hud_snd.m_activeSnd = NULL;
}

void HUD_SOUND::PlaySound(HUD_SOUND& hud_snd, const Fvector& position, const CObject* parent, bool b_hud_mode, bool looped, bool overlap)
{
    if (hud_snd.sounds.empty())
        return;

    if (!overlap)
        StopSound(hud_snd);

    u32 flags = b_hud_mode ? sm_2D : 0;
    if (looped)
        flags |= sm_Looped;

    hud_snd.m_activeSnd = &hud_snd.sounds[Random.randI(hud_snd.sounds.size())];
    float freq = hud_snd.m_activeSnd->freq;
    float delay = hud_snd.m_activeSnd->delay;
    // NLC: the actor's reload / draw sounds play at the animation speed (pitch follows), delays scale with it
    const float nlc_k = nlc_hud_speed_k(hud_snd.m_nlc_speed_kind) * nlc_hud_speed_k(NLC_SPEED_FIELD); // field: the clip has it too (nlc_actor_motion_speed_k)
    // the actor's own sounds: the detectors pass themselves as the parent, the others the actor (H_Root)
    const bool nlc_actor = parent && Actor() && parent->H_Root() == Actor();
    const float item_k = hud_snd.m_nlc_item_k; // NLC: this item's draw speed ( show / hide only, 1 otherwise )
    if (hud_snd.m_nlc_speed_kind != NLC_SPEED_NONE && nlc_actor && !(fsimilar(nlc_k, 1.f) && fsimilar(item_k, 1.f)))
    {
        freq *= nlc_k * nlc_item_pitch_k(item_k);
        delay /= nlc_k * item_k;
    }
    else if (hud_snd.m_nlc_speed_kind == NLC_SPEED_NONE && nlc_actor)
    {
        // NLC flytrap (docs/ANOMALY_DESIGN.md 23): the actor's other item sounds (shots, empty clicks) are pitched down by
        // the square root of the field factor (a full factor sounded broken on shots)
        const float field = g_nlc_hud_time_k; // not the cold hands of Snezhnaya
        if (field < 0.999f)
            freq *= _sqrt(std::max(field, 0.1f));
    }
    Fvector pos = (flags & sm_2D) ? Fvector{} : position;

    static const float hud_vol = READ_IF_EXISTS(pSettings, r_float, "hud_sound", "hud_sound_vol_k", 1.0f);
    float vol = hud_snd.m_activeSnd->volume * (b_hud_mode ? hud_vol : 1.0f);

    if (overlap)
    {
        hud_snd.m_activeSnd->snd.play_no_feedback(const_cast<CObject*>(parent), flags, delay, &pos, &vol , &freq);
    }
    else
    {
        hud_snd.m_activeSnd->snd.play_at_pos(const_cast<CObject*>(parent), pos, flags, delay);
        hud_snd.m_activeSnd->snd.set_volume(vol);
        hud_snd.m_activeSnd->snd.set_frequency(freq);
    }
}

void HUD_SOUND::StopSound(HUD_SOUND& hud_snd)
{
    for (auto& sound : hud_snd.sounds)
        sound.snd.stop();

    hud_snd.m_activeSnd = nullptr;
}
