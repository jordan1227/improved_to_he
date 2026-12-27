#ifndef NLC_KISEL_TORCH_H
#define NLC_KISEL_TORCH_H

// NLC: Kisel lights up purple in the player's torch ( docs/ANOMALY_VISUALS_DESIGN.md 5.36 ): the film ( nlc_film_dim.ps ) and the prints ( nlc_print.ps )

#ifndef NLC_PARTICLE_H
uniform float4 nlc_ptcl_env; // x: ambient ratio, y: sun ratio ( nlc_particle.h )
#endif
#include "nlc_torch_beam.h"

static const float3 NLC_KISEL_PURPLE = float3(0.60f, 0.36f, 1.0f);

// 0 .. about 1: how much of the beam is there. The picture squared: a glow on dark ground is seen further out than lit ground
float nlc_kisel_torch(float3 P)
{
    if (nlc_ptcl_torch0.w <= 0.0f)
        return 0.0f;
    const float3 L = P - nlc_ptcl_torch0.xyz;
    const float beam = nlc_torch_beam(P), d2 = dot(L, L), att = saturate(1.0f - d2 * nlc_ptcl_torch0.w);
    return dot(nlc_ptcl_torch2.rgb, 0.3333f) * att * att * beam * beam;
}

#endif // NLC_KISEL_TORCH_H
