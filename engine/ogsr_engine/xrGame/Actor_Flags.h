#pragma once

enum
{
    AF_GODMODE = (1 << 0),
    AF_KEYPRESS_ON_START = (1 << 1),
    AF_ALWAYSRUN = (1 << 2),
    AF_UNLIMITEDAMMO = (1 << 3),
    AF_DOF_ZOOM = (1 << 4),
    AF_WPN_AIM_TOGGLE = (1 << 5),
    AF_PSP = (1 << 6),
    AF_MUSIC_TRACKS = (1 << 7),
    AF_DOF_RELOAD = (1 << 8),
    AF_AMMO_ON_BELT = (1 << 9),
    AF_3D_SCOPES = (1 << 10),
    AF_ZONES_DBG = (1 << 11),
    AF_VERTEX_DBG = (1 << 12),
    AF_CROSSHAIR_DBG = (1 << 13),
    AF_CAM_COLLISION = 1 << 14,
    AF_MOUSE_WHEEL_SWITCH_SLOTS = 1 << 15,
    AF_3D_PDA = 1 << 16,
    AF_AI_VOLUMETRIC_LIGHTS = 1 << 17,
    AF_EFFECTS_ON_DEMORECORD = 1 << 18,
    AF_FIRST_PERSON_DEATH = 1 << 19,
    AF_LOCK_RELOAD = 1 << 20,
    AF_CAM_COLLISION_COP = 1 << 21,
    AF_ACTOR_SHADOW = 1 << 22,
    AF_SHOW_DYN_DESC_WND = (1 << 23),
    AF_HIDE_UNTRADABLE_ITEMS = (1 << 24),
    AF_THROW_DEBUG = 1 << 25,
    AF_WEAPON_BOBBING = 1 << 26,
    AF_WEAPON_BOBBING_ADS_ONLY = 1 << 27, // NLC: g_weapon_bobbing_ads_only
    AF_WEAPON_LOOK_FACTOR = 1 << 28, // NLC: g_weapon_look_factor, per-weapon mouse sensitivity slowdown
    AF_UI_FADE = 1 << 29, // upstream 25; NLC keeps 23-28 (flags persist by command name)
};

//enum
//{
//    CF_KEY_PRESS = (1 << 0),
//    CF_KEY_HOLD = (1 << 1),
//    CF_KEY_RELEASE = (1 << 2),
//    CF_MOUSE_MOVE = (1 << 3),
//    CF_MOUSE_WHEEL_ROT = (1 << 4),
//};

extern Flags32 psActorFlags;
//extern Flags32 psCallbackFlags;

// #+# Multiple quicksaves
inline int psActorQuickSaveNumberCurrent{1};
inline int psActorQuickSaveNumberMax{1}; // NLC: one engine quicksave as before 3.612 (NLC rotates its own campfire saves, dsh.make_quicksave)

extern BOOL GodMode();
