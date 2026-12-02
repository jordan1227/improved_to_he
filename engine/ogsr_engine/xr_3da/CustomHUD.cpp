#include "stdafx.h"
#include "CustomHUD.h"

// NLC: fresh-start defaults (no user.ltx): crosshair, dynamic crosshair and NPC info off; hard crosshair and status icons on
Flags32 psHUD_Flags{HUD_DRAW | HUD_CROSSHAIR_RT | HUD_CROSSHAIR_RT2 | HUD_DRAW_RT | HUD_CROSSHAIR_HARD}; // NLC (HAND_STATUS 3.7): status icons off by default, the hand display replaces them

ENGINE_API CCustomHUD* g_hud = nullptr;

CCustomHUD::CCustomHUD()
{
    // g_hud = this; ???
}

CCustomHUD::~CCustomHUD()
{
    g_hud = nullptr;
}
