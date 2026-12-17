/*
    Common functions used by lighting
    Material table

    /////////////////
    Anomaly Team 2020
    /////////////////
*/

#ifndef BRDF_H_INCLUDED
#define BRDF_H_INCLUDED

// SSS Settings
#include "settings_screenspace_FLORA.h"

////////////////////////

// NLC: light through thin foliage ( fast translucency ). Depends on how close the view is to the light's direction of
// travel, not mainly on the ground normal grass is lit with ( that drew a ring of glowing grass ~5 m around the player ).
// Colour comes from the light pass ( Ldynamic_color ); ssfx_florafixes_2.y ( old sun tint, applied twice ) is unused.
float3 SSS(float3 N, float3 V, float3 L)
{
    float3 H = normalize(L + N * G_FLORA_SSS_DISTORTION);
    float S = pow(saturate(dot(V, -H)), G_FLORA_SSS_POWER);
    return S * (ssfx_florafixes_2.x * G_FLORA_SSS_SCALE);
}

#endif
