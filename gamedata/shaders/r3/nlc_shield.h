// NLC: the burer's shield ( docs/BURER_REDESIGN.md 8.17 ), shared by nlc_shield.vs, nlc_shield.ps ( glow ) and
// nlc_shield_distort.ps ( bent background ). One camera-facing sprite ( particles\nlc\burer_shield.pe ) stands in for a sphere:
// the pixel shader meets the real sphere along the view ray. The engine ( CBurer::nlc_shield_fx_update ) passes the state in
// the particle's colour: r brightness, g radius / 2 m, b event ( 0 none, 0.02 - 0.48 pulse of a blocked hit, 0.5 - 1 break ),
// a strain ( share of the shield that is spent ).
// NLC_FIELD ( nlc_field.vs / .ps, nlc_field_distort.ps ): the same sphere for what the burer holds, charges and throws
// ( burer_fx.h, docs/BURER_REDESIGN.md 8.22 ). NLC_HELD on top of it: round held things ( nlc_held.ps ). No wear and no events there: b squash ( height / width ), a heat 0 - 1.
#ifndef NLC_SHIELD_H
#define NLC_SHIELD_H

#include "common.h"

#ifndef NLC_SHIELD_HALF
#ifdef NLC_FIELD
#define NLC_SHIELD_HALF 2.6f // burer_field.pe ( 5.2 m )
#else
#define NLC_SHIELD_HALF 1.9f // half of the sprite's size in burer_shield.pe ( 3.8 m )
#endif
#endif
#define NLC_FIELD_GAIN 1.35f // light of the small fields, on top of nlc_fx_bright_day / _night
#define NLC_SHIELD_GAIN 1.0f // light, on top of nlc_shield_fx_bright_day / _night of m_burer.ltx

// the look ( docs/BURER_REDESIGN.md 8.20, variant C ): no clean circle, after the swirling air of the original effects
#define NLC_SHIELD_COLD float3(0.70f, 0.74f, 0.77f) // colour of the fresh field, a hint of blue
#define NLC_SHIELD_WOBBLE 0.24f // how far the outline moves in and out
#define NLC_SHIELD_RIM_MIN 0.12f // width over which the rim fades, share of the radius
#define NLC_SHIELD_RIM_VAR 0.24f // and how much wider it gets in places
#define NLC_SHIELD_GAPS 0.55f // 0 - 1, how much of the light is missing in the gaps
#define NLC_SHIELD_WHIRL 0.55f // 0 = no swirl
#define NLC_SHIELD_BEND 1.4f // bending of the air

// pass 13 ( docs/BURER_REDESIGN.md 8.33 ): the fresh field is mostly bent, shimmering air. Only the pale light is taken back: wear,
// breaks and a slipping grip keep theirs. 0.22 = "nearly air", 0.5 = "half the light"
#define NLC_SHIELD_LIGHT 0.50f // light of the fresh shield ( 0.22 was too faint )
#define NLC_SHIELD_LIGHT_WORN 1.0f // of the spent one
#define NLC_HELD_LIGHT 0.22f // round held things
#define NLC_HELD_LIGHT_HOT 0.85f // while the grip slips
#define NLC_SHIELD_SHIMMER 0.055f // metres, fine quick ripples rising like hot air; 0 = off
#define NLC_HELD_SHIMMER 0.045f

struct v2p_nlc_shield
{
    float2 tc : TEXCOORD0;
    float4 c : COLOR0;
    float4 hpos : SV_Position;
    float fog : FOG;
    float4 tctexgen : TEXCOORD1;
    float3 Pw : TEXCOORD2;
    float3 C : TEXCOORD3; // centre of the sphere, world
};

#ifdef NLC_SHIELD_PS

struct SNlcShield
{
    float3 glow; // additive light
    float2 bend; // background shift, in metres at the shield's distance ( x right, y up )
    float mask; // how much of the bend applies
    float dist; // camera to centre
};

// three noises ( r soft clouds, g large folds, b fine ) wrapped on a direction without poles or seams
float3 nlc_shield_noise(float3 n, float scale, float2 flow, float lod)
{
    float3 w = n * n;
    w *= w;
    w /= max(w.x + w.y + w.z, 1e-6f);
    float3 a = s_base.SampleLevel(smp_base, n.zy * scale + flow, lod).rgb;
    float3 b = s_base.SampleLevel(smp_base, n.xz * scale + flow.yx + 0.37f, lod).rgb;
    float3 c = s_base.SampleLevel(smp_base, n.xy * scale + flow + 0.71f, lod).rgb;
    return a * w.x + b * w.y + c * w.z;
}

// one side of the field: x light without colour, y light of the frayed edges, z bend along the radius, w bend across it
float4 nlc_shield_side(float3 n, float nz, float fres, float strain, float tear, float t, float lod)
{
    float a1 = nlc_shield_noise(n, 0.25f, float2(0.030f, 0.055f) * t, lod).r;
    float w = (a1 - 0.5f) * 0.35f;
    float a2 = nlc_shield_noise(n, 0.21f, float2(-0.025f, 0.070f) * t + w, lod).b;
    float a3 = nlc_shield_noise(n, 0.31f, float2(0.045f, 0.080f) * t + w * 1.2f, lod).g;

    // soft folds drifting over the surface, stronger toward the rim
    float f = (a3 - 0.5f) / 0.085f;
    float fold = exp(-f * f) * smoothstep(0.30f, 0.62f, a2);
    float light = fres * 0.40f + fold * (0.06f + 0.42f * pow(max(fres, 1e-4f), 0.6f));
    float bend = fres * 0.15f + (a3 - 0.5f) * 0.17f * (0.3f + nz * 0.5f);
    float lip = 0.0f;

    // the field wears thin: it opens where the mask is below the damage, the edges fray and glow; the middle goes last
    [branch] if (strain > 0.004f || tear > 0.0f)
    {
        float m = nlc_shield_noise(n, 0.24f, float2(0.010f, -0.008f) * t, lod).b * 0.62f + nlc_shield_noise(n, 0.48f, float2(0.05f, 0.03f) * t, lod).g * 0.16f + 0.22f * nz;
        float lvl = 0.10f + 0.40f * pow(max(strain, 1e-4f), 0.9f) + 0.7f * tear;
        float keep = lerp(0.22f, 0.0f, tear) + (0.78f + 0.22f * tear) * smoothstep(lvl - 0.05f, lvl + 0.07f, m);
        keep = lerp(1.0f, keep, smoothstep(0.0f, 0.12f, strain + tear));
        float e = (m - lvl - 0.02f) / 0.034f;
        float fray = smoothstep(0.35f, 0.70f, nlc_shield_noise(n, 0.42f, float2(0.15f, -0.13f) * t + w * 2.0f, lod).r);
        lip = exp(-e * e) * smoothstep(0.0f, 0.15f, strain);
        bend = bend * keep + lip * 0.09f * strain * (fray - 0.3f);
        light *= keep;
        lip *= (0.10f + 0.55f * fray) * (0.35f + 0.65f * sqrt(max(fres, 0.0f))) * (0.5f + 0.5f * strain);
    }
    return float4(light, lip, bend, a3 - 0.5f);
}

SNlcShield nlc_shield_eval(v2p_nlc_shield I)
{
    SNlcShield O = (SNlcShield)0;

    const float t = timers.x;
#ifdef NLC_FIELD
    const float strain = 0.0f, ev = 0.0f;
    const float heat = saturate(I.c.a);
    const float squash = clamp(I.c.b, 0.2f, 1.0f);
#else
    const float strain = saturate(I.c.a);
    const float ev = I.c.b;
#endif
    float amp = I.c.r;
    float R = I.c.g * 2.0f;

    // the event
    float pulse = ev > 0.01f && ev < 0.49f ? saturate((ev - 0.02f) / 0.46f) : -1.0f;
    float tear = 0.0f, ring_k = -1.0f;
    if (ev >= 0.495f)
    {
        float q = saturate((ev - 0.5f) * 2.0f); // 0 - 0.25 pulled in, then let go
        amp *= 1.0f + 0.5f * saturate(q * 4.0f);
        ring_k = saturate((q - 0.25f) / 0.75f);
        tear = ring_k;
        amp *= q > 0.25f ? 0.8f * (1.0f - ring_k) : 1.0f;
    }

    // the view ray and the point of it nearest to the centre
    float3 V = normalize(I.Pw - eye_position);
    float3 oc = eye_position - I.C;
    float ray_k = 1.0f; // length of one metre of the ray in the sphere's space
#ifdef NLC_FIELD
    // flattened: the space is stretched upward until the ellipsoid is a sphere
    const float3 Vw = V;
    V.y /= squash;
    oc.y /= squash;
    ray_k = length(V);
    V /= ray_k;
#endif
    float D = length(oc);
    float along = -dot(oc, V);
    float3 near_v = oc + V * along;
    float d = length(near_v);
    float3 rd = near_v / max(d, 1e-4f);
    float lod = clamp(log2(max(D, 0.1f) * 0.10f), 0.0f, 4.0f);

    // the sprite is larger than what it shows: nothing outside the widest wobble and the ring of a break
    [branch] if (ring_k <= 0.0f && d > R * 1.3f)
        return O;

    const float R0 = R; // before the wobble
    float n1 = nlc_shield_noise(rd, 0.35f, float2(0.05f, 0.09f) * t, lod).g - 0.5f;
    float n2 = nlc_shield_noise(rd * (0.75f + 0.25f * d), 0.55f, float2(-0.07f, 0.11f) * t, lod).r - 0.5f;
    R *= 1.0f + 0.010f * sin(t * 2.1f) + (0.024f + 0.07f * strain) * n1 + NLC_SHIELD_WOBBLE * (0.55f * n1 + 0.45f * n2);

    float r = d / max(R, 0.01f);
    float sprite = saturate((NLC_SHIELD_HALF - d * D / max(along, 0.1f)) / 0.25f); // measured in the plane of the sprite

    // what is behind this pixel, as a distance along the ray ( the sky does not write into the position buffer )
    float sceneZ = gbuffer_load_depth(I.tctexgen.xy / I.tctexgen.w);
#ifdef NLC_FIELD
    float scene = sceneZ < 0.01f ? 100000.0f : sceneZ * ray_k / max(dot(Vw, m_V[2].xyz), 0.05f);
#else
    float scene = sceneZ < 0.01f ? 100000.0f : sceneZ / max(dot(V, m_V[2].xyz), 0.05f);
#endif

    float close = saturate((D - R * 1.05f) / 0.6f); // nothing in the face of someone standing next to it
    const float3 cold = NLC_SHIELD_COLD;
    const float3 hot = float3(1.00f, 0.45f, 0.20f);
    const float3 ember = float3(0.95f, 0.50f, 0.36f);
#ifdef NLC_FIELD
    float3 base = lerp(cold, hot, 0.95f * heat);
#else
    float3 base = lerp(cold, hot, 0.55f * strain);
#endif

    float bend = 0.0f, across = 0.0f, open = 0.0f;
    float2 shimmer = 0.0f;
#if defined(NLC_HELD)
    const float pale = lerp(NLC_HELD_LIGHT, NLC_HELD_LIGHT_HOT, heat), shimmer_k = NLC_HELD_SHIMMER;
#elif defined(NLC_FIELD)
    const float pale = 1.0f, shimmer_k = 0.0f;
#else
    const float pale = lerp(NLC_SHIELD_LIGHT, NLC_SHIELD_LIGHT_WORN, strain), shimmer_k = NLC_SHIELD_SHIMMER;
#endif
    [branch] if (r < 1.0f)
    {
        float nz = sqrt(saturate(1.0f - r * r));
        float fres = pow(1.0f - nz, 2.6f);
        // the rim thins out over a width that varies round it, and part of it is missing
        float wide = NLC_SHIELD_RIM_MIN + NLC_SHIELD_RIM_VAR * smoothstep(0.35f, 0.68f, nlc_shield_noise(rd, 0.42f, float2(0.06f, -0.05f) * t, lod).b);
        float edge = smoothstep(0.0f, 1.0f, (1.0f - r) / wide);
        float gaps = 1.0f - NLC_SHIELD_GAPS * smoothstep(0.42f, 0.62f, nlc_shield_noise(rd, 0.28f, float2(-0.04f, 0.06f) * t, lod).g);
        float rim = fres * 1.9f; // the soft edge takes the outermost, brightest part away
        float t1 = along - R * nz, t2 = along + R * nz;
        float front = t1 > 0.0f ? saturate((scene - t1) / 0.12f) : 0.0f;
        float back = saturate((scene - t2) / 0.12f);

        // the swirl: the pattern turns round the line from the camera to the burer, more toward the middle
        float3 axis = -oc / max(D, 0.1f);
        float sa, ca;
#ifdef NLC_FIELD
        sincos(1.9f * (1.0f - r) * (0.6f + 1.0f * heat) - 1.4f * t, sa, ca); // tighter as it heats, the speed stays
#else
        sincos(NLC_SHIELD_WHIRL * (1.9f * (1.0f - r) - 0.55f * t), sa, ca);
#endif
        float3 nf = (oc + V * t1) / R, nb = (oc + V * t2) / R;
        nf = nf * ca + cross(axis, nf) * sa + axis * (dot(axis, nf) * (1.0f - ca));
        nb = nb * ca + cross(axis, nb) * sa + axis * (dot(axis, nb) * (1.0f - ca));

        float4 sf = nlc_shield_side(nf, nz, rim, strain, tear, t, lod);
        float4 sb = nlc_shield_side(nb, nz, rim, strain, tear, t, lod);
        float light = (sf.x * front + sb.x * back * 0.40f) * gaps;
        float lip = (sf.y * front + sb.y * back * 0.40f) * 1.25f;
        bend = sf.z * NLC_SHIELD_BEND;
        across = sf.w * 0.30f * NLC_SHIELD_WHIRL * pow(1.0f - tear, 0.8f);
        open = front * edge;

        // a blocked hit: one pressure wave from the middle out to the rim
        [branch] if (pulse >= 0.0f)
        {
            float p = (acos(nz) / 1.5708f - pulse * 1.15f) / 0.11f;
            p = exp(-p * p) * (1.0f - pulse);
            light += p * (0.05f + 0.34f * pow(max(fres, 1e-4f), 0.35f)) * front;
            bend += p * 0.10f;
        }

        [branch] if (shimmer_k > 0.0f)
        {
            float3 no = (oc + V * t1) / R; // not turned by the swirl: it rises
            float2 h1 = nlc_shield_noise(no, 0.62f, float2(0.08f, -0.34f) * t, lod).rg - 0.5f;
            float2 h2 = nlc_shield_noise(no, 1.30f, float2(-0.12f, -0.55f) * t, lod).rg - 0.5f;
            shimmer = (h1 + 0.22f * h2) * 3.4f * shimmer_k * smoothstep(0.0f, 0.35f, 1.0f - r) * (1.0f - tear);
        }

        O.glow = (light * pale * base + lip * lerp(cold, ember, strain)) * edge * pow(1.0f - tear, 0.8f);

        // where the field meets the ground, a wall or a prop
        float c = (length(oc + V * scene) - R) / 0.07f;
        O.glow += base * pale * exp(-c * c) * 0.20f * edge * (1.0f - tear);
        bend *= pow(1.0f - tear, 0.8f);
    }

    // the break lets go in one ring that leaves the burer
    [branch] if (ring_k > 0.0f)
    {
        float Rr = R0 / (0.8f + 0.45f * pow(ring_k, 0.6f)) * (0.75f + 0.85f * ring_k);
        float p = (d - Rr) / (0.07f + 0.10f * ring_k);
        p = exp(-p * p) * pow(1.0f - ring_k, 1.5f) * saturate((scene - along) / 0.2f);
        O.glow = O.glow * 1.0f + p * 0.36f * (cold * 0.5f + hot * 0.5f) / max(amp, 0.05f) * I.c.r;
        bend += p * 0.20f;
        open = max(open, saturate(p * 2.0f) / max(amp, 0.05f));
    }

#ifdef NLC_FIELD
    O.glow *= amp * close * sprite * NLC_FIELD_GAIN * (1.0f + 0.5f * heat);
#else
    O.glow *= amp * close * sprite * NLC_SHIELD_GAIN;
#endif
#if defined(NLC_FIELD) && !defined(NLC_HELD)
    O.mask = saturate(open * amp * 1.3f) * close * sprite;
#else
    O.mask = saturate(open * amp * 2.2f) * close * sprite; // the bend does not get weaker with the light, at night neither
#endif
    float2 out_dir = float2(dot(rd, m_V[0].xyz), dot(rd, m_V[1].xyz));
    O.bend = (out_dir * bend + float2(-out_dir.y, out_dir.x) * across) * R0 + shimmer;
    O.dist = D;
    return O;
}

#endif // NLC_SHIELD_PS
#endif // NLC_SHIELD_H
