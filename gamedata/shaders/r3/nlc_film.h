#ifndef NLC_FILM_H
#define NLC_FILM_H

// NLC: the film of Kisel and the fruit punch ( docs/ANOMALY_VISUALS_DESIGN.md 5.11 ). One card lies in the plane of the ground under the zone; each of
// its pixels asks the G-buffer what is really there and paints by the distance from the middle, so the film follows bumps and stubble.
// vertex red: strength of the zone ( 0 weak .. 1 strong ), alpha: how much of it is there. The card is 1.3 times as wide as the film

struct v2p_nlc_film
{
    float2 tc0 : TEXCOORD0;
    float4 c : COLOR0;
    float4 hpos : SV_Position;
    float fog : FOG;
    float4 tctexgen : TEXCOORD1;
    float3 Pw : TEXCOORD2;
};

uniform float4 nlc_ptcl_at; // per draw: xyz: a point of the ground in the middle, w: half the card's size
uniform float4 nlc_ptcl_up; // per draw: xyz: the ground's normal, w: the effect is so many times larger than it was made ( nlc_set_size )

Texture2D s_ssfx_zbuffer; // $user$zbuffer: hardware depth, the hands are nearer than 0.02

float nlc_ss(float a, float b, float x) // a may be the larger one
{
    float t = saturate((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

struct SNlcFilm
{
    float2 x; // m from the middle
    float2 dx, dy; // its change from pixel to pixel, of the plane: no wrong mip at the edges of things
    float r; // share of the film's radius
    float keep; // 0 = nothing for the film here: too high, too steep, the hands, the sky
};

float4 nlc_film_noise(SNlcFilm F, float2 at, float k) // r, g: clouds of three octaves, period 8; b: one octave, period 32
{
    return s_base.SampleGrad(smp_base, at, F.dx * k, F.dy * k);
}
float4 nlc_film_cloud(SNlcFilm F, float2 at, float k) { return nlc_film_noise(F, (at * k) / 8.0f, k / 8.0f); }
float nlc_film_grain(SNlcFilm F, float2 at, float k) { return nlc_film_noise(F, (at * k) / 32.0f, k / 32.0f).b; }

SNlcFilm nlc_film_at(v2p_nlc_film I)
{
    SNlcFilm F;
    F.dx = ddx(I.Pw.xz);
    F.dy = ddy(I.Pw.xz);

    float2 tc = I.tctexgen.xy / I.tctexgen.w;
    float4 G = s_position.SampleLevel(smp_nofilter, tc, 0);
    float3 d = eye_position + (I.Pw - eye_position) * (G.z / I.tctexgen.w) - nlc_ptcl_at.xyz;
    float h = dot(d, nlc_ptcl_up.xyz);
    d -= nlc_ptcl_up.xyz * h;
    F.x = d.xz;
    F.r = length(d) / (nlc_ptcl_at.w / 1.3f);

    float3 N = mul((float3x3)m_inv_V, gbuf_unpack_normal(G.xy));
    F.keep = nlc_ss(0.70f, 0.25f, h) * nlc_ss(-1.1f, -0.7f, h) * nlc_ss(0.30f, 0.65f, dot(N, nlc_ptcl_up.xyz));
    if (G.z < 0.05f || s_ssfx_zbuffer.SampleLevel(smp_nofilter, tc, 0).x < 0.0199f)
        F.keep = 0.0f;
    return F;
}

// where the film lies, 0 .. 1; x: m from the middle + own, s: strength. Weak: a few damp spots, strong: nearly closed
float nlc_film_mask(SNlcFilm F, float2 x, float s)
{
    float w = (nlc_film_cloud(F, x, 0.8f).g - 0.5f) * 0.7f;
    return nlc_ss(lerp(0.80f, 1.0f, s), lerp(0.45f, 0.72f, s), F.r + w);
}
// how thick it is there, x mask
float nlc_film_thick(SNlcFilm F, float2 x, float s)
{
    float p = nlc_film_cloud(F, x - float2(0.0f, timers.x * 0.0096f), 1.25f).r + (nlc_film_grain(F, x, 9.0f) - 0.5f) * 0.10f;
    return nlc_ss(lerp(0.56f, 0.26f, s), lerp(0.80f, 0.60f, s), p) * lerp(0.70f, 1.0f, s);
}
// a skin with folds that creeps slowly: where to read them
float2 nlc_film_creep(SNlcFilm F, float2 x) { return x + 0.10f * sin(timers.x * 0.35f + F.x.yx * float2(1.3f, 1.1f)) + timers.x * 0.016f; }
float nlc_film_fold(SNlcFilm F, float2 a) { return 1.0f - saturate(abs(nlc_film_cloud(F, a, 2.1f).r - 0.5f) * 4.0f); }
float2 nlc_film_own() { return frac(nlc_ptcl_at.xz * 0.137f) * 8.0f; } // no two of them alike

#endif // NLC_FILM_H
