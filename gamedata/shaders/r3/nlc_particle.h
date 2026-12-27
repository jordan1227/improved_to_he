#ifndef NLC_PARTICLE_H
#define NLC_PARTICLE_H

// NLC particle lighting ( docs/PARTICLE_LIGHTING_DESIGN.md ): forward particles dim with the weather light ( ambient +
// sun x sky access, night = nearly gone ), the player's torch lights them, and additive / multiplicative modes get the
// fog they lacked. Shared by particle_nlc.vs and the per-mode pixel shaders ( particle_blend / _add / _aadd / _mul /
// _mul2x.ps, NLC_PTCL_MODE = the Blender_Particle blend id ). Values come from the engine ( nlc_ptcl_* binders ), tuning
// from config\environment\particle_light.ltx and the ssfx_ptcl_* console variables.

struct v2p_nlc_particle
{
    float2 tc0 : TEXCOORD0;
    float4 c : COLOR0;
    float4 hpos : SV_Position;
    float fog : FOG;
    float4 tctexgen : TEXCOORD1;
    float3 Pw : TEXCOORD2; // world position ( HUD particles: next to the camera )
    float env : TEXCOORD3; // .53 hybrid ( design 14 ): weather light at the corner ( floor .. 1 ), blended across the card
};

// engine values ( Blender_Recorder_StandartBinding.cpp nlc_ptcl_* ), read by both stages
uniform float4 nlc_ptcl_env; // x: ambient ratio, y: sun ratio ( 0 underground ), z: floor, w: strength ( 0 = off )
uniform float4 nlc_ptcl_env2; // x: rain map valid, y: camera sky openness ( fallback ), z: fog fix, w: debug view
uniform float4 nlc_ptcl_env3; // x: curve ( exponent on the weather light ), y: share of the sky light in nlc_ptcl_env.x
uniform float4 nlc_ptcl_class; // per draw: x: emissive share of this effect ( 0 lit .. 1 emissive ), y: missing share of the sky light ( rooms )

#endif // NLC_PARTICLE_H
