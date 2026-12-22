// NLC: the burer's wave ( docs/BURER_REDESIGN.md 8.24, 8.25 ): a torn front of bent air, ONE shape from the first wisp in its
// hands to the landing. One camera-facing sprite ( particles\nlc\burer_front.pe ) with its centre at the front; the shader meets
// the front ( a cap of a sphere ), the air that streams in while it charges and the wake it drags. The engine
// ( nlc_burer_fx::front ) passes in the particle's colour: r brightness, g life ( 0 - 0.5 the charge, 0.5 - 1 the first metres
// of the flight, then it stays at 1 ), b a the flight direction ( octahedral ). Everything below is a continuous function of
// the life: nothing may jump at 0.5. nlc_burer_fx::front_size repeats the size.
#ifndef NLC_FRONT_H
#define NLC_FRONT_H

#define NLC_SHIELD_HALF 3.4f // burer_front.pe ( 6.8 m )
#include "nlc_shield.h"

#define NLC_FRONT_GAIN 1.5f // light, on top of nlc_fx_bright_day / _night
#define NLC_FRONT_BEND 0.34f // bending of the air at the front, metres at full size
#define NLC_FRONT_GROW 4.0f // metres of flight the life 0.5 - 1 stands for ( burer_fx.h front_grow )

#ifdef NLC_SHIELD_PS
float3 nlc_front_dir(float2 e)
{
    e = e * 2.0f - 1.0f;
    float3 n = float3(e, 1.0f - abs(e.x) - abs(e.y));
    float k = saturate(-n.z);
    n.x += n.x >= 0.0f ? -k : k;
    n.y += n.y >= 0.0f ? -k : k;
    return normalize(n);
}

SNlcShield nlc_front_eval(v2p_nlc_shield I)
{
    SNlcShield O = (SNlcShield)0;
    const float t = timers.x;
    const float3 dir = nlc_front_dir(I.c.ba);
    const float q = saturate(I.c.g * 2.0f), f = saturate(I.c.g * 2.0f - 1.0f);
    const float form = smoothstep(0.10f, 0.95f, q);
    const float grow = smoothstep(0.0f, 1.0f, f);
    const float s = lerp(0.42f * (0.75f + 0.25f * q), 1.0f, grow);
    const float heat = 0.25f + 0.60f * q - 0.15f * grow;
    const float inn = min(q * 3.0f, 1.0f) * (1.0f - 0.75f * smoothstep(0.6f, 1.0f, q)) * (1.0f - smoothstep(0.0f, 0.2f, f));
    const float wake = smoothstep(0.0f, 0.65f, f);
    const float lvl = 1.0f - form;

    const float3 V = normalize(I.Pw - eye_position);
    const float3 eye = eye_position - I.C; // the camera from the front's centre
    const float D = length(eye);
    const float lod = clamp(log2(max(D, 0.1f) * 0.10f), 0.0f, 4.0f);
    const float sceneZ = gbuffer_load_depth(I.tctexgen.xy / I.tctexgen.w);
    const float scene = sceneZ < 0.01f ? 100000.0f : sceneZ / max(dot(V, m_V[2].xyz), 0.05f);
    const float3 cold = NLC_SHIELD_COLD;
    const float3 hot = float3(1.00f, 0.45f, 0.20f);

    float3 glow = 0.0f;
    float2 bend = 0.0f; // sum of weight x shift
    float mask = 0.0f;
    const float2 dir_s = float2(dot(dir, m_V[0].xyz), dot(dir, m_V[1].xyz));

    // the front: a cap of a sphere whose top is the centre of the sprite
    {
        const float3 oc = eye + dir * (1.05f * s);
        const float along = -dot(oc, V);
        const float3 near_v = oc + V * along;
        const float b = length(near_v);
        const float3 rd = near_v / max(b, 1e-4f);
        [branch] if (b < 1.75f * s)
        {
            const float R = 1.15f * s * (1.0f + 0.30f * (nlc_shield_noise(rd, 0.60f, float2(0.35f, 0.20f) * t, lod).g - 0.5f));
            const float x = sqrt(max(R * R - b * b, 0.0f));
            const float cs = x / R;
            const float over = max(b - R, 0.0f) / ((0.05f + 0.10f * lvl) * s);
            // the way through a thin sheet is longer the more it is seen from the side
            const float thick = 0.37f / sqrt(cs * cs + 0.14f) * (0.5f + 0.5f * cs) * exp(-over * over);
            [unroll] for (int i = 0; i < 2; ++i)
            {
                const float dist = along + (i ? x : -x);
                const float3 n = normalize(oc + V * dist);
                const float ang = acos(clamp(dot(n, dir), -1.0f, 1.0f));
                [branch] if (ang < 1.55f && dist > 0.0f)
                {
                    const float3 w = nlc_shield_noise(n, 0.60f, float2(0.35f, 0.20f) * t, lod);
                    // seen from the front it is torn into rays that run outward, from the side into folds
                    const float3 rn = nlc_shield_noise(normalize(n - dir * (dot(n, dir) - 0.02f)), 1.10f, float2(0.10f, 0.06f) * t + ang * 0.05f, lod);
                    const float rays = smoothstep(0.46f, 0.70f, rn.g) * smoothstep(0.10f, 0.55f, ang) * 1.5f;
                    const float torn = lerp(smoothstep(0.30f + 0.35f * lvl, 0.60f + 0.30f * lvl, w.b), rays, 0.85f * cs * cs);
                    // torn border: it reaches further out in some places than in others
                    const float am = ang / (0.92f + 1.3f * (w.g - 0.5f) + 0.9f * (rn.g - 0.5f));
                    const float cap = (am > 0.0f ? exp(-am * am * am * am) : 0.0f) * smoothstep(1.30f, 0.90f, ang);
                                        const float seen = saturate((scene - dist) / 0.12f);
                    // from straight ahead it is mostly bent air
                    const float body = thick * cap * ((0.35f - 0.25f * cs * cs) * form + 0.65f * torn) * (1.0f - 0.35f * cs * cs);
                    const float k = pow(max(form, 1e-4f), 0.7f) * seen;
                    const float side = 1.15f * sin(ang) / 0.60f;
                    glow += body * 0.60f * k * lerp(cold, hot, saturate(heat * exp(-side * side)));
                    const float wb = thick * cap * 0.9f * k;
                    const float2 out_s = float2(dot(n, m_V[0].xyz), dot(n, m_V[1].xyz));
                    bend += wb * (dir_s * 0.75f + out_s * 0.45f) * s;
                    mask += wb;
                }
            }
        }
    }

    // the wake: streaks of torn air that stand where the front has passed ( the plane of the flight line that faces the camera )
    [branch] if (wake > 0.0f)
    {
        const float vd = dot(V, dir);
        const float denom = 1.0f - vd * vd;
        const float k = (vd * dot(dir, eye) - dot(V, eye)) / max(denom, 0.02f);
        const float u = -(dot(dir, eye) - vd * dot(V, eye)) / max(denom, 0.02f); // metres behind the front
        const float3 across = cross(dir, V) / sqrt(max(denom, 0.02f));
        const float h = dot(eye, across);
        [branch] if (u > 0.0f && u < 3.6f && k > 0.0f)
        {
            const float wd = 0.85f * s * exp(-u / 3.2f) + 0.06f;
            const float hw = h / wd;
            const float3 st = s_base.SampleLevel(smp_base, float2((dot(I.C, dir) - u) * 0.07f, h * 0.85f + 0.03f * sin(u * 1.7f)), lod).rgb;
            const float e = exp(-hw * hw * hw * hw) * smoothstep(0.0f, 0.5f, u) * exp(-u / 1.3f) * smoothstep(0.50f, 0.72f, st.g) * wake *
                saturate((f * NLC_FRONT_GROW + 0.3f - u) / 0.5f + step(0.999f, f)) * smoothstep(0.05f, 0.30f, denom) * saturate((scene - k) / 0.3f);
            glow += e * 0.30f * lerp(cold, hot, 0.45f * exp(-u / 0.5f));
            bend += e * float2(dot(across, m_V[0].xyz), dot(across, m_V[1].xyz)) * (st.b - 0.5f) * 1.2f;
            mask += e * 0.6f;
        }
    }

    // the charge: air torn in from around, what is left of it dies in its hands
    [branch] if (inn > 0.0f)
    {
        const float along = -dot(eye, V);
        const float3 nv = eye + V * along;
        const float d = length(nv);
        [branch] if (d < 1.9f && along > 0.0f)
        {
            const float2 rs = float2(dot(nv, m_V[0].xyz), dot(nv, m_V[1].xyz)) / max(d, 1e-3f);
            const float turn = (atan2(rs.y, rs.x) + 1.1f * d) / 6.28318f;
            float sa, ca;
            sincos(1.1f * d, sa, ca);
            const float3 ray_n = float3(rs.x * ca - rs.y * sa, rs.x * sa + rs.y * ca, 0.2f);
            const float ray = nlc_shield_noise(normalize(ray_n), 1.2f, float2(0.10f, 0.08f) * t, lod).g;
            const float m = s_base.SampleLevel(smp_base, float2(turn * 2.0f, d * 0.55f + frac(t * 1.7f)), lod).g;
            const float ring = (d - 0.75f) / 0.42f;
            const float e = smoothstep(0.42f, 0.74f, ray) * smoothstep(0.36f, 0.70f, m) * exp(-ring * ring) * inn * saturate((scene - along) / 0.2f);
            const float core = d / 0.5f;
            glow += e * 0.24f * lerp(cold, hot, 0.6f * heat * exp(-core * core));
            bend -= e * rs * 0.55f;
            mask += e * 0.8f;
        }
    }

    const float close = saturate((D - 0.7f) / 0.8f); // nothing in the face of someone it flies into
    const float sprite = saturate((NLC_SHIELD_HALF - length(I.Pw - I.C)) / 0.5f);
    const float k = I.c.r * close * sprite;
    O.glow = glow * k * NLC_FRONT_GAIN;
    O.mask = saturate(mask * k * 1.3f);
    O.bend = bend / max(mask, 1e-3f) * NLC_FRONT_BEND;
    O.dist = max(D, 0.5f);
    return O;
}
#endif

#endif // NLC_FRONT_H
