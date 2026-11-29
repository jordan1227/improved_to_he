// NLC 2026-11-29: bleeding as a film of blood at the edge of sight (docs/BLEED_FX_DESIGN.md 12, pass 2 shape in 14).
// The film is a set of bands that grow from the screen edges, joined by a soft maximum: the bottom band first (uneven
// fingers rising from the bottom corners toward the middle), then the sides (thicker low, rivulets running down), the
// top only near arterial bleeding. The level L says how far the bands have grown, the depth how far they reach inward
// (soft cap NLC_BLEED_REACH, the middle of the screen is never filmed); the danger shows as greyout and a soft dark
// vignette. All values come from sivol_bleed_fx.script; the four vectors are listed in system.ltx
// [shader_params_export]. Noise comes from a tiling texture (s_nlc_bleed_noise, bound in combine.s element_3).
// With night vision the bands grow from the rim of the tubes (computed from the pnv_* constants of night_vision.h).
// The 2D gas-mask visor is a UI static drawn after this pass and covers the screen edge, so with a visor on the film
// stays where it is and a heartbeat pulse of dark-red tint inside the glass carries the bleeding (nlc_bleed_mask_tint,
// a centred ellipse small enough for the tightest visor; docs/BLEED_FX_DESIGN.md 16).
// combine_2_naa.ps: nlc_bleed_eval once, nlc_bleed_sample before bloom (defocus + refraction read s_image like
// every other tap of that stage), nlc_bleed_absorb after grading (bloom and flares cannot light the film up).
// The shader night vision (r_pnv_mode 1) runs before combine_2, so the film is drawn over the tube image; there it
// is neutral darkening with a faint liquid highlight on the front. All-zero inputs cost one test.

#ifndef NLC_BLEED_H
#define NLC_BLEED_H

uniform float4 m_nlc_bleed; // x level 0..1.2 (how far the bands have grown), y band depth (screen-height units), z danger 0..1, w beat dim 0..1
uniform float4 m_nlc_bleed_2; // x night-vision share 0..1, y absorption density (pulses with the heart), z refraction, w defocus radius
uniform float4 m_nlc_bleed_3; // x flow speed, y leading side -1..1 (+ = left reaches further), z front feather, w greyout strength
uniform float4 m_nlc_bleed_4; // xyz absorption per channel (red low = the film stays red), w meniscus darkness
uniform float4 m_nlc_bleed_5; // x in-visor pulse 0..1 (already beat-shaped), y in-visor reach 0..1 (level), z night-vision frame weight 0..1, w unused

Texture2D s_nlc_bleed_noise; // textures\fx\nlc_bleed_noise: four independent tiling fbm layers (engine/nlc_tools/make_bleed_noise.py)

#define NLC_BLEED_REACH 0.28f // soft cap of a band's depth (screen-height units)
#define NLC_BLEED_DETAIL 0.012f // fine front detail, a fixed size: the front wiggles but never breaks off into islands
#define NLC_BLEED_K 0.006f // soft maximum where two bands meet: an organic inner corner, not a bezel arc
#define NLC_BLEED_LUM float3(0.2126f, 0.7152f, 0.0722f)

// level 0 only: the field is evaluated inside branches and the texture is magnified anyway
float4 nlc_bleed_nz(float2 p) { return s_nlc_bleed_noise.SampleLevel(smp_linear, p, 0); }

// share of a band at the position s along its edge when it has grown to r (a ragged taper, not a hard end)
float nlc_bleed_cov(float s, float r, float n) { return 1.f - smoothstep(r * 0.72f - 0.04f, r + 0.04f, s + (n - 0.5f) * 0.12f); }

// soft cap of a band's depth at the reach
float nlc_bleed_cap(float d)
{
    const float k = 0.06f;
    float h = saturate(0.5f + 0.5f * (NLC_BLEED_REACH - d) / k);
    return lerp(NLC_BLEED_REACH, d, h) - k * h * (1.f - h);
}

float2 nlc_bleed_fold(float2 uv) { return 1.f - abs(1.f - abs(uv)); }

// Night-vision tubes (same layout and flip-down rule as night_vision.h): x bottom inset at this column, y top inset,
// z left inset at this row, w right inset (screen-height units). Columns or rows no tube reaches get NLC_BLEED_SHUT.
// `cor` = the visible bottom corners: the tube point nearest each bottom screen corner (x from that side, y up).
#define NLC_BLEED_SHUT (0.6f)
float2 nlc_bleed_tube_corner(float2 c, float r, float2 P, float flip, float a, float side)
{
    float2 d = P - c;
    float l = length(d);
    float2 Q = l > r ? c + d * (r / l) : P;
    return float2(side < 0.f ? Q.x - 0.5f + 0.5f * a : 0.5f * a + 0.5f - Q.x, 1.f - Q.y / flip);
}

float4 nlc_bleed_tubes(float2 tc, float a, out float4 cor)
{
    float n = pnv_param_4.x;
    float4 cx = float4(0.5f, -9.f, -9.f, -9.f); // 1 tube centred
    if (n > 1.09f && n < 1.11f)
        cx.x = 0.25f;
    else if (n > 1.19f && n < 1.21f)
        cx.x = 0.75f;
    else if (n > 1.99f && n < 2.01f)
        cx.xy = float2(0.25f, 0.75f);
    else if (n > 3.99f && n < 4.01f)
        cx = float4(0.05f, 0.3f, 0.7f, 0.95f);
    float pos = floor(pnv_param_1.x);
    float cy = -0.5f + pos / 100.f;
    float flip = clamp(5.f - pos / 20.f, 1.f, 5.f);
    float r = pnv_param_1.y;
    float X = (tc.x - 0.5f) * a + 0.5f; // aspect-corrected, as aspect_ratio_correction
    float Y = tc.y * flip;

    float4 dx = X - cx;
    float4 hy = sqrt(max(r * r - dx * dx, 0.f));
    float4 inx = step(abs(dx), r) * step(-8.f, cx); // tubes this column crosses
    float4 lo = lerp(NLC_BLEED_SHUT.xxxx, 1.f - (cy + hy) / flip, inx); // distance from the bottom to the tube floor
    float4 hi = lerp(NLC_BLEED_SHUT.xxxx, (cy - hy) / flip, inx);
    float dy = Y - cy;
    float wx = sqrt(max(r * r - dy * dy, 0.f));
    float rowin = step(abs(dy), r);
    float4 L4 = lerp(NLC_BLEED_SHUT.xxxx, cx - wx - 0.5f + 0.5f * a, rowin * step(-8.f, cx));
    float4 R4 = lerp(NLC_BLEED_SHUT.xxxx, 0.5f * a + 0.5f - (cx + wx), rowin * step(-8.f, cx));
    float4 ins = float4(min(min(lo.x, lo.y), min(lo.z, lo.w)), min(min(hi.x, hi.y), min(hi.z, hi.w)),
                        min(min(L4.x, L4.y), min(L4.z, L4.w)), min(min(R4.x, R4.y), min(R4.z, R4.w)));
    float v = 0.8f * pnv_param_2.z; // keep the film out of the darkened tube rim
    // leftmost and rightmost tube (unused slots are at -9)
    float cl = min(cx.x, min(cx.y < -8.f ? 9.f : cx.y, min(cx.z < -8.f ? 9.f : cx.z, cx.w < -8.f ? 9.f : cx.w)));
    float cr = max(max(cx.x, cx.y), max(cx.z, cx.w));
    cor.xy = nlc_bleed_tube_corner(float2(cl, cy), r, float2(0.5f - 0.5f * a, flip), flip, a, -1.f);
    cor.zw = nlc_bleed_tube_corner(float2(cr, cy), r, float2(0.5f + 0.5f * a, flip), flip, a, 1.f);
    cor = clamp(cor + 0.5f * v, 0.f, NLC_BLEED_SHUT);
    return clamp(ins + v, 0.f, NLC_BLEED_SHUT);
}

// The visible frame at this pixel: x bottom inset, y top, z left, w right (screen-height units), the larger of the
// visor and the night-vision insets, each by its fade weight. `cor` = the visible bottom corners (x from the left /
// right edge, y up from the bottom): the bands start growing there, not under the frame.
float4 nlc_bleed_frame(float2 tc, float a, out float4 cor)
{
    float4 ins = 0.f;
    cor = 0.f;
    // night vision on (r_pnv_mode 1) with black or blurred outside the tubes
    [branch] if (m_nlc_bleed_5.z > 0.001f && abs(pnv_param_1.z - 1.f) < 0.1f && pnv_param_4.w < 1.5f)
    {
        float4 tcor;
        ins = nlc_bleed_tubes(tc, a, tcor) * m_nlc_bleed_5.z;
        cor = tcor * m_nlc_bleed_5.z;
    }
    return ins;
}

// x = film value (> 0 inside the film, the front at 0, screen-height units), y = local depth of the leading bands.
// `ins`, `cor` = the visible frame and its bottom corners (nlc_bleed_frame). Each band is measured straight from its
// own frame line (no slope correction: scaling the distance by the rim slope, which steps at every texel of the rim
// texture, made vertical and horizontal spikes far from the rim).
float2 nlc_bleed_field(float2 tc, float4 ins, float4 cor)
{
    float a = screen_res.x * screen_res.w;
    float px = tc.x * a; // from the left edge
    float py = 1.f - tc.y; // from the bottom edge
    float t = timers.x;
    float L = m_nlc_bleed.x;
    float base = m_nlc_bleed.y;
    float fl = m_nlc_bleed_3.x;
    float asL = 1.f + 0.2f * m_nlc_bleed_3.y;
    float asR = 1.f - 0.2f * m_nlc_bleed_3.y;

    // bottom: from each bottom corner toward the middle (joined by L 0.32), rising in uneven fingers
    float rb = lerp(0.10f, 0.5f * a + 0.3f, smoothstep(0.03f, 0.32f, L)) * smoothstep(0.f, 0.03f, L);
    float nb = nlc_bleed_nz(float2(px * 0.55f + 0.13f, 0.37f + t * fl * 0.13f)).r;
    float cb = max(nlc_bleed_cov(px - cor.x, rb * asL, nb), nlc_bleed_cov(a - px - cor.z, rb * asR, nb));
    float dB = nlc_bleed_cap(base * 1.3f * (0.4f + 1.2f * nb) * cb);

    // sides: up from the bottom corners (L 0.13 .. 0.85), thinner high (it drains down), rivulets running down
    float rs = smoothstep(0.13f, 0.85f, L) * 1.25f;
    float sy = py * 0.8f + t * fl * 0.67f;
    float nl = nlc_bleed_nz(float2(0.21f, sy)).g;
    float nr = nlc_bleed_nz(float2(0.67f, sy + 0.5f)).g;
    float side = base * lerp(1.f, 0.5f, py);
    float dL = nlc_bleed_cap(side * (0.6f + 0.8f * nl) * nlc_bleed_cov(py - cor.y, rs * asL, nl));
    float dR = nlc_bleed_cap(side * (0.6f + 0.8f * nr) * nlc_bleed_cov(py - cor.w, rs * asR, nr));

    // top: thin, from the top corners inward, only near arterial bleeding
    float dT = 0.f;
    [branch] if (L > 0.8f)
    {
        float rt = smoothstep(0.82f, 1.f, L) * (0.5f * a + 0.25f);
        float nt = nlc_bleed_nz(float2(px * 0.5f + 0.4f, 0.81f)).b;
        dT = base * 0.5f * (0.6f + 0.8f * nt) * max(nlc_bleed_cov(px, rt, nt), nlc_bleed_cov(a - px, rt, nt)) * smoothstep(0.8f, 0.86f, L);
    }

    // fine front detail (domain-warped, drifting down), faded out where a band is thin
    float2 q = float2(px, py) * 2.2f + float2(0.f, t * fl);
    float det = (nlc_bleed_nz(q + (nlc_bleed_nz(q * 0.5f + 0.3f).ba - 0.5f) * 0.6f).a - 0.5f) * (2.f * NLC_BLEED_DETAIL);

    // distance from the visible frame; beyond it (under the visor, in the tube rim) a band keeps its full depth, and a
    // band that has not grown there (depth 0) makes no film, so no front line traces the frame
    // a band with no depth sits a little below zero, so where several meet beyond the frame line the soft maximum
    // cannot lift their zeros into a speck of film
    float fB = dB + det * saturate(dB / 0.015f) - max(py - ins.x, 0.f) - 0.01f * (1.f - saturate(dB * 1000.f));
    float fL = dL + det * saturate(dL / 0.015f) - max(px - ins.z, 0.f) - 0.01f * (1.f - saturate(dL * 1000.f));
    float fR = dR + det * saturate(dR / 0.015f) - max(a - px - ins.w, 0.f) - 0.01f * (1.f - saturate(dR * 1000.f));
    float fT = dT + det * saturate(dT / 0.015f) - max(1.f - py - ins.y, 0.f) - 0.01f * (1.f - saturate(dT * 1000.f));

    // soft maximum; the local depth is blended with the same weights, so the thickness has no seam between bands
    float m = max(max(fB, fL), max(fR, fT));
    float4 w = exp((float4(fB, fL, fR, fT) - m) / NLC_BLEED_K);
    float ws = w.x + w.y + w.z + w.w;
    float f = m + NLC_BLEED_K * log(ws);
    float dl = dot(w, float4(dB, dL, dR, dT)) / ws;
    return float2(f, max(dl, 0.0001f));
}

struct nlc_bleed_px
{
    float3 b; // x film coverage of the pixel 0..1, y thickness 0..1 (0 at the front, 1 deep), z film value
};

// All zero outside the film and when the effect is off.
nlc_bleed_px nlc_bleed_eval(float2 tc)
{
    nlc_bleed_px r;
    r.b = float3(0.f, 0.f, -1.f);
    [branch] if (m_nlc_bleed.x > 0.001f && m_nlc_bleed.y > 0.0001f)
    {
        // cheap band test, per edge: how deep that band can be (finger peaks: bottom 1.9, sides 1.3, top 0.7 x the
        // depth, never past the cap) and how far along its edge it has grown, plus the fine detail and the soft
        // maximum. The middle of the screen is always skipped, and so is everything under the visor frame or in the
        // black outside the tubes (the visor rims are conservative: glass is never beyond them).
        float a = screen_res.x * screen_res.w;
        float L = m_nlc_bleed.x;
        float y = m_nlc_bleed.y;
        float4 cor;
        float4 ins = nlc_bleed_frame(tc, a, cor);
        float px = tc.x * a;
        float py = 1.f - tc.y;
        float eB = py - ins.x, eT = 1.f - py - ins.y, eL = px - ins.z, eR = a - px - ins.w;
        const float m = NLC_BLEED_DETAIL + 0.012f;
        float rb = lerp(0.10f, 0.5f * a + 0.3f, smoothstep(0.03f, 0.32f, L)) * 1.2f + 0.1f;
        float rs = smoothstep(0.13f, 0.85f, L) * 1.25f * 1.2f + 0.1f;
        bool inB = eB < min(y * 1.9f, NLC_BLEED_REACH) + m && min(px - cor.x, a - px - cor.z) < rb;
        bool inS = min(eL, eR) < min(y * 1.3f, NLC_BLEED_REACH) + m && py - max(cor.y, cor.w) < rs; // either side band
        bool inT = L > 0.8f && eT < min(y * 0.7f, NLC_BLEED_REACH) + m;
        [branch] if ((inB || inS || inT) && min(min(eB, eT), min(eL, eR)) > -0.01f)
        {
            float2 F = nlc_bleed_field(tc, ins, cor);
            float feather = max(m_nlc_bleed_3.z, 0.001f);
            r.b = float3(smoothstep(0.f, feather, F.x), saturate(F.x / F.y), F.x);
        }
    }
    return r;
}

// Before bloom: the picture behind the film is out of focus by its thickness and bends at the liquid front.
// Greyout adds a soft blur to the periphery. `uv` is the coordinate the image is read from (Flytrap lens).
float3 nlc_bleed_sample(float2 tc, float2 uv, float3 img, nlc_bleed_px bp)
{
    float3 b = bp.b;
    // refraction: the gradient of the film field per screen-height unit, from the pixel quad (called outside any
    // branch). Where a quad straddles the band test it is wrong, but the coverage there is 0 (the test has a margin
    // past the deepest front) or it is under the visor frame.
    float2 g = float2(ddx(b.z), ddy(b.z)) * screen_res.y;
    g = any(abs(g) > 200.f) ? 0.f : g; // a quad touching a skipped pixel (value -1): no bend
    float D = m_nlc_bleed.z;
    float aspect = screen_res.x * screen_res.w;
    float2 pc = (tc - 0.5f) * float2(aspect, 1.f);
    float per = smoothstep(0.25f, 0.85f, length(pc));
    float rg = D * per * 0.004f; // greyout blur radius (screen-height units)

    [branch] if (b.x > 0.001f)
    {
        // refraction, strongest just inside the front
        float th = b.y;
        float2 off = clamp(g * m_nlc_bleed_2.z * b.x * (1.f - th) * (1.f - th), -0.02f, 0.02f) * float2(1.f / aspect, 1.f);
        float rb = max(th > 0.05f ? th * m_nlc_bleed_2.w * b.x : 0.f, rg); // no defocus taps at the thin front
        float3 c0 = s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv)).rgb; // what the earlier stages started from
        float3 s = s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv + off)).rgb;
        [branch] if (rb > 0.0002f)
        {
            // 6-tap golden-angle disc
            [unroll] for (int i = 0; i < 6; i++)
            {
                float an = float(i) * 2.39996f;
                float rr = sqrt((float(i) + 0.5f) / 6.f);
                s += s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv + off + float2(cos(an), sin(an)) * rr * rb * float2(1.f / aspect, 1.f))).rgb;
            }
            s /= 7.f;
        }
        // add only the change (bend + defocus), so IL, motion blur, psy vision and Flytrap stay in the picture
        img = max(0.f, img + (s - c0) * saturate(b.x * 1.5f));
    }
    else
    {
        [branch] if (rg > 0.0002f)
        {
            float2 o = float2(rg / aspect, rg);
            float3 s = s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv + float2(o.x, o.y))).rgb;
            s += s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv + float2(-o.x, o.y))).rgb;
            s += s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv + float2(o.x, -o.y))).rgb;
            s += s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv + float2(-o.x, -o.y))).rgb;
            float3 c0 = s_image.Sample(smp_rtlinear, nlc_bleed_fold(uv)).rgb;
            img = max(0.f, img + (s * 0.25f - c0) * saturate(D * per));
        }
    }
    return img;
}

// After grading: greyout (desaturation, flatter contrast, dimmer periphery), the beat dim, a soft dark vignette that
// closes in with the danger (vision fading: no edge, no meniscus), then the film absorbs light (Beer-Lambert): thin =
// translucent warm red, thick = nearly black-red; under night vision the absorption is equal on all channels and a
// little stronger (no colour cue there), and the front catches a faint highlight in the tube colour.
// With a 2D visor on: a soft dark-red tint closing in from the inner periphery of the glass, pulsing with the heart
// (the script shapes m_nlc_bleed_5.x by the beat, the level and the trickle settling). A centred ellipse that fits the
// tightest visor (gas mask), its edge broken up by slow noise so it reads as dimming, not a shape.
float3 nlc_bleed_mask_tint(float2 tc, float3 img)
{
    float k = m_nlc_bleed_5.x;
    [branch] if (k > 0.001f)
    {
        float aspect = screen_res.x * screen_res.w;
        float re = length((tc - 0.5f) / float2(0.47f, 0.40f));
        float n = nlc_bleed_nz(tc * float2(aspect, 1.f) * 0.8f + float2(0.31f, timers.x * m_nlc_bleed_3.x * 0.5f)).b;
        // a narrow band at the edge of the glass at a papercut, closing in as the bleeding gets worse
        float t = smoothstep(lerp(0.9f, 0.6f, saturate(m_nlc_bleed_5.y)), 1.08f, re + (n - 0.5f) * 0.12f);
        float nvd = m_nlc_bleed_2.x;
        float3 sig = lerp(m_nlc_bleed_4.xyz, dot(m_nlc_bleed_4.xyz, (1.f / 3.f).xxx).xxx, nvd);
        img *= exp(-sig * t * k);
    }
    return img;
}

float3 nlc_bleed_absorb(float2 tc, float3 img, nlc_bleed_px bp)
{
    float3 b = bp.b;
    img = nlc_bleed_mask_tint(tc, img);
    [branch] if (m_nlc_bleed.x + m_nlc_bleed.z + m_nlc_bleed.w > 0.001f)
    {
        float aspect = screen_res.x * screen_res.w;
        float2 pc = (tc - 0.5f) * float2(aspect, 1.f);
        float r = length(pc);
        float D = m_nlc_bleed.z;
        float per = smoothstep(0.18f, 0.85f, r);
        float gq = D * per * m_nlc_bleed_3.w;
        float lum = dot(img, NLC_BLEED_LUM);
        img = lerp(img, lum.xxx, saturate(gq * 0.85f));
        img = lerp(img, (0.17f).xxx, saturate(gq * 0.22f));
        img *= saturate(1.f - 0.28f * gq - m_nlc_bleed.w);
        float vr = lerp(0.95f, 0.42f, D);
        img *= saturate(1.f - D * 0.6f * m_nlc_bleed_3.w * smoothstep(vr, vr + 0.55f, r));

        [branch] if (b.x > 0.001f)
        {
            float nvd = m_nlc_bleed_2.x;
            float3 sig = lerp(m_nlc_bleed_4.xyz, dot(m_nlc_bleed_4.xyz, (1.f / 3.f).xxx).xxx, nvd) * (1.f + 0.3f * nvd);
            img *= exp(-sig * (b.y * 2.3f + 0.12f) * b.x * m_nlc_bleed_2.y);
            // meniscus: a thin darker line just inside the front gives the liquid edge its definition
            float fe = max(m_nlc_bleed_3.z, 0.001f);
            float mz = (b.z - fe * 1.05f) / (fe * 0.6f);
            img *= saturate(1.f - m_nlc_bleed_4.w * (1.f + 0.3f * nvd) * b.x * exp(-mz * mz));
            // a touch richer red just inside the front
            img = lerp(img, img * float3(1.08f, 0.96f, 0.96f), b.x * (1.f - b.y) * (1.f - nvd));
            // night vision: the liquid front catches a faint highlight, broken up along the edge
            [branch] if (nvd > 0.001f)
            {
                float aspect = screen_res.x * screen_res.w;
                float hz = (b.z - fe * 0.35f) / (fe * 0.45f);
                float brk = nlc_bleed_nz(tc * float2(aspect, 1.f) * 3.1f + float2(0.f, timers.x * m_nlc_bleed_3.x)).g;
                float glint = exp(-hz * hz) * smoothstep(0.38f, 0.62f, brk);
                img += pnv_color.rgb * nvd * glint * (0.06f + 0.35f * dot(img, NLC_BLEED_LUM));
            }
        }
    }
    return img;
}

#endif
