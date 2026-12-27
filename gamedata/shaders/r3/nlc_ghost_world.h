// NLC: depth of the world, as it was before the weapon and the hands were drawn over it ( $user$ssfx_pos_world ). For nlc_ghost*.ps
Texture2D s_world;
uniform float4 ghost_world; // x: s_world is of this frame, y: s_albedo too

float world_z(float2 uv) // 1000 = the sky
{
    const float z = ghost_world.x > 0.5f ? s_world.SampleLevel(smp_nofilter, uv, 0).z : s_position.SampleLevel(smp_nofilter, uv, 0).z;
    return z > 0.001f ? min(z, 1000) : 1000;
}

// the weapon or the hands are in front of it
bool hidden(float2 uv, float world)
{
    const float z = s_position.SampleLevel(smp_nofilter, uv, 0).z;
    return z > 0.001f && z < 1.6f && (ghost_world.x < 0.5f ? z < 1.1f : z < world - 0.04f);
}
