/**
 * @ Version: SCREEN SPACE SHADERS - UPDATE 20
 * @ Description: Terrain Shader ( Shadows )
 * @ Modified time: 2024-01-13 22:30
 * @ Author: https://www.moddb.com/members/ascii1457
 * @ Mod: https://www.moddb.com/mods/stalker-anomaly/addons/screen-space-shaders
 */

#include "common.h"
#include "settings_screenspace_TERRAIN.h"

uniform float4 ssfx_terrain_pom; // Samples, Range, Height, Water Limit

struct a2v
{
    float4 P : POSITION; // Object-space position
};

//////////////////////////////////////////////////////////////////////////////////////////
// Vertex
v2p_shadow_direct main(a2v I)
{
    v2p_shadow_direct O;

    // Apply a small offset to avoid the Parallax depth offset.
    // NLC ( SSS 24 ): matched to the POM depth offset of deffer_terrain_high_flat.ps ( 0.2 m at the default height 0.04 ),
    // at least the old 0.1 m against acne where parallax is off or flat
    float4 pos = I.P;
    pos.y -= max(0.1f, TERRAIN_POM_PLANE * ssfx_terrain_pom.z * 10.0f);

    O.hpos = mul(m_WVP, pos);

    return O;
}
