#ifndef NLC_TORCH_BEAM_H
#define NLC_TORCH_BEAM_H

// NLC: the beam of the player's torch, the one place that knows its shape ( docs/ANOMALY_VISUALS_DESIGN.md 5.36 ). Everything the torch lights without
// accum_spot asks here: particles, ice, Kisel and its prints, the Greedy, cold fog, rain. The engine sends the cone the torch has right now
// ( CTorch::SetAngle: both torches, near and far mode ), so a new angle needs no change here

uniform float4 nlc_ptcl_torch0; // xyz: torch position ( world ), w: 1 / range^2 ( 0 = off )
uniform float4 nlc_ptcl_torch1; // xyz: its direction ( world ), w: how bright it is now, 0 .. 1 ( flicker, blackout )
uniform float4 nlc_ptcl_torch2; // rgb: colour x strength x that brightness, w: 1 / tan of the half cone, with the border accum_spot has

// the picture it throws ( internal\internal_light_torch_r2 ), from its middle ( 0 ) to the edge of the cone ( 1 ): measured 0.98 at 0.12, 0.80 at 0.32, 0.47 at
// 0.47, 0.26 at 0.62, 0.07 at 0.82, 0 from 0.95. For another picture ( spot_texture ) fit these
float nlc_torch_picture(float r)
{
    return 0.52f * (1.0f - smoothstep(0.20f, 0.60f, r)) + 0.48f * (1.0f - smoothstep(0.30f, 0.97f, r));
}

// cosa: cos of the angle to its axis, inv_tan: 1 / tan of the half cone
float nlc_torch_spot(float cosa, float inv_tan)
{
    return cosa <= 0.05f ? 0.0f : nlc_torch_picture(sqrt(saturate(1.0f - cosa * cosa)) / cosa * inv_tan);
}

// 0 .. 1 at a place of the world, without the distance
float nlc_torch_beam(float3 P)
{
    const float3 L = P - nlc_ptcl_torch0.xyz;
    return nlc_torch_spot(dot(L * rsqrt(max(dot(L, L), 1e-4f)), nlc_ptcl_torch1.xyz), nlc_ptcl_torch2.w);
}

#endif // NLC_TORCH_BEAM_H
