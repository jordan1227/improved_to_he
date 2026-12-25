#ifndef NLC_WATCH_FACE_H
#define NLC_WATCH_FACE_H
// NLC: the redesigned watch face, "field LCD" ( docs/WATCH_DISPLAY_DESIGN.md 8 ). One picture in one space; every piece of the display
// ( separate meshes ) draws its own part of it, so there are no seams and the layout does not follow the pieces.
// Included at the end of he_watch_common.h. Atlas: engine/nlc_tools/make_watch_face_atlas.py. Writer: sivol_watch_face.script.
// Face units: 100 = the height of the old clock, the centre of the disc = ( 0, 0 ), x right, y down; the disc has r 144, the ring 144 .. 164.
uniform float4 m_nlc_face;   // x 1 = this face, 0 = the old one; y stamina 0 .. 1; z 1 = exoskeleton watch ( eight-sided window ); w 1 = date instead of the pulse
uniform float4 m_nlc_face_2; // x weekday 0 .. 6 from Monday, y day, z month, w phase of the heart 0 .. 1
uniform float4 m_nlc_face_3; // x beats per second; limbs as bits ( 1 head, 2 torso, 4 left arm, 8 right arm, 16 left leg, 32 right leg ): y bleeding, z broken, w splinted
uniform float4 m_timearrow2;    // z sin, w cos of the compass ( he_watch_compass.script )
uniform float4 m_nlc_clock_old; // the digits before the last change ( ogsr_shaders_control.script )
uniform float4 m_nlc_watch_2;   // x = how much of them is still seen: a display is slow in the cold ( sivol_chill.script )
Texture2D s_nlc_face;           // act\\watch\\nlc_face

static const float3 nlc_wf_ink = float3(0.60, 0.65, 0.57);
static const float nlc_wf_ghost = 0.075; // an unlit segment
static const float nlc_wf_exo_scale = 0.84;

static float2 nlc_wf_dx, nlc_wf_dy; // of the face units, per pixel
static float nlc_wf_px;             // size of a pixel in face units

static bool nlc_wf_all = false; // the first moment after power-on: every segment lit, as an lcd tests itself

bool nlc_wf_on() { return m_nlc_face.x > 0.5; }

// ---- parts of a picture; coverage 0 .. 1
float nlc_wf_box(float2 p, float2 a, float2 b)
{
    const float2 d = min(p - a, b - p) / nlc_wf_px + 0.5;
    return saturate(d.x) * saturate(d.y);
}
float nlc_wf_line(float2 p, float2 a, float2 b, float w)
{
    const float2 v = b - a, q = p - a;
    return saturate((w * 0.5 - length(q - v * saturate(dot(q, v) / dot(v, v)))) / nlc_wf_px + 0.5);
}
// cell of the atlas; size = height of the shape. x lit, y unlit segments
float2 nlc_wf_cell(float2 p, float2 mid, float size, int i)
{
    const float k = 1.0 / (size * 128.0 / 108.0);
    const float2 uv = (p - mid) * k + 0.5;
    if (any(uv < 0.03) || any(uv > 0.97)) return 0.0; // the filter must not reach the next cell
    const float2 to = float2(k / 8.0, k / 8.0);
    return s_nlc_face.SampleGrad(smp_base, (uv + float2(i % 8, i / 8)) / 8.0, nlc_wf_dx * to, nlc_wf_dy * to).rg;
}
float nlc_wf_icon(float2 p, float2 mid, float r, int i) { return nlc_wf_cell(p, mid, r * 2.0, i).x; }

int nlc_wf_scramble(int d, float seed) // interference garbles the digits, as on the old face
{
    return electronics_problems.x > 0.25 ? int(he_watch_hash(float2(floor(timers.x * 12.0), seed)) * 9.99) : d;
}
float nlc_wf_digit(float2 p, float2 at, float h, int d) // at = upper left corner
{
    const float2 c = nlc_wf_cell(p, at + float2(0.27, 0.5) * h, h, d);
    return c.x + c.y * (nlc_wf_all ? 1.0 : nlc_wf_ghost);
}
float nlc_wf_colon(float2 p, float2 at, float h)
{
    const float t = 0.135 * h;
    return nlc_wf_box(p, at + float2(0.0, 0.30 * h), at + float2(t, 0.30 * h + t)) + nlc_wf_box(p, at + float2(0.0, 0.62 * h), at + float2(t, 0.62 * h + t));
}
float nlc_wf_point(float2 p, float2 at, float h) { return nlc_wf_box(p, at + float2(0.0, 0.865 * h), at + float2(0.135 * h, h)); }
// two digits, a mark, two digits; width 2.85 h
float nlc_wf_pair(float2 p, float2 at, float h, int4 d, bool colon)
{
    if (p.x < at.x - 0.1 * h || p.x > at.x + 3.0 * h || p.y < at.y - 0.1 * h || p.y > at.y + 1.1 * h) return 0.0;
    float c = nlc_wf_digit(p, at, h, d.x) + nlc_wf_digit(p, at + float2(0.68 * h, 0), h, d.y);
    c += nlc_wf_digit(p, at + float2(1.63 * h, 0), h, d.z) + nlc_wf_digit(p, at + float2(2.31 * h, 0), h, d.w);
    const float2 m = at + float2(1.36 * h, 0);
    return c + (colon ? nlc_wf_colon(p, m, h) : nlc_wf_point(p, m, h));
}
int nlc_wf_pct(float v) { return nlc_wf_all ? 88 : int(floor(saturate(v) * 100.0 + 0.5)); }
// 0 .. 100, from its left end; a hundred is 1.44 h wide ( the one is narrow ), otherwise 1.22 h
float nlc_wf_number(float2 p, float2 at, float h, int v)
{
    if (v >= 100)
        return nlc_wf_cell(p, at + float2(-0.13, 0.5) * h, h, 1).x + nlc_wf_digit(p, at + float2(0.22 * h, 0), h, 0) + nlc_wf_digit(p, at + float2(0.90 * h, 0), h, 0);
    return nlc_wf_digit(p, at, h, v >= 10 ? v / 10 : 11) + nlc_wf_digit(p, at + float2(0.68 * h, 0), h, v % 10);
}
float nlc_wf_bar(float2 p, float2 a, float2 size, float n, float v, float unlit)
{
    const float st = size.x / n, i = clamp(floor((p.x - a.x) / st), 0.0, n - 1.0);
    return nlc_wf_box(p, a + float2(i * st, 0), a + float2(i * st + st * 0.83, size.y)) * ((i + 0.5) / n <= v || nlc_wf_all ? 1.0 : unlit);
}

// ---- the pulse: a dot matrix written from left to right, with the shared heart's beat
#define NLC_WF_P 3.4     // pitch of the dots
#define NLC_WF_COLS 52
#define NLC_WF_ROWS 13
#define NLC_WF_SWEEP 2.2 // s for the whole strip

float nlc_wf_beat(float x)
{
    x = frac(x);
    const float4 a = (x - float4(0.10, 0.185, 0.22, 0.262)) / float4(0.035, 0.016, 0.020, 0.018);
    const float t = (x - 0.40) / 0.05;
    return dot(float4(0.12, -0.14, 1.0, -0.36), exp(-a * a)) + 0.2 * exp(-t * t);
}
float nlc_wf_row(float age, float bps, float amp) // row of the trace that many seconds ago
{
    float best = 0.0;
    [unroll] for (int k = 0; k < 5; ++k)
    {
        const float v = nlc_wf_beat(m_nlc_face_2.w - (age + (k / 5.0) * NLC_WF_SWEEP / NLC_WF_COLS) * bps);
        best = abs(v) > abs(best) ? v : best;
    }
    return clamp(round(NLC_WF_ROWS - 4 - best * amp * (NLC_WF_ROWS - 5)), 0.0, NLC_WF_ROWS - 1.0);
}
float nlc_wf_pulse(float2 p, float2 at, float health)
{
    const float2 g = (p - at) / NLC_WF_P;
    const float2 c = floor(g);
    if (any(c < 0.0) || c.x >= NLC_WF_COLS || c.y >= NLC_WF_ROWS) return 0.0;
    const float bps = clamp(m_nlc_face_3.x, 0.5, 3.5), amp = lerp(0.45, 1.0, saturate(health * 1.6));
    const float head = frac(timers.x / NLC_WF_SWEEP) * NLC_WF_COLS;
    float back = head - c.x; // columns since this one was written
    if (back < 0.0) back += NLC_WF_COLS;
    const float col = NLC_WF_SWEEP / NLC_WF_COLS;
    const float r = nlc_wf_row(back * col, bps, amp), q = nlc_wf_row((back + 1.0) * col, bps, amp);
    const float lo = min(r, q + (q < r ? 1.0 : 0.0)), hi = max(r, q - (q > r ? 1.0 : 0.0));
    float on = c.y >= lo && c.y <= hi ? 1.0 : 0.0;
    on *= smoothstep(0.0, 1.0, NLC_WF_COLS - 3.0 - back) * lerp(1.0, 0.35, back / NLC_WF_COLS); // a gap before the head, older dots are paler
    const float2 f = abs(frac(g) - 0.5);
    const float px = nlc_wf_px / NLC_WF_P;
    const float d = saturate((0.40 - f.x) / px + 0.5) * saturate((0.40 - f.y) / px + 0.5);
    return lerp(d, 0.64, saturate(px * 1.6 - 0.6)) * (nlc_wf_all ? 1.0 : max(on, 0.085)); // dots smaller than a pixel: their mean
}

// ---- page 1
float nlc_wf_page1(float2 p)
{
    const bool editing = m_he_watch_alarm.y > 0.5;
    float c = 0.0;
    [branch] if (p.y < -36.0)
    {
        const int4 d = int4(floor(m_digiclock * 10.0 + 0.5));
        const float2 at = float2(-81.2, -101.0);
        c = nlc_wf_pair(p, at, 57.0, int4(nlc_wf_scramble(d.x, 1), nlc_wf_scramble(d.y, 2), nlc_wf_scramble(d.z, 3), nlc_wf_scramble(d.w, 4)), true);
        [branch] if (m_nlc_watch_2.x > 0.004)
            c = lerp(c, nlc_wf_pair(p, at, 57.0, int4(floor(m_nlc_clock_old * 10.0 + 0.5)), true), saturate(m_nlc_watch_2.x));
        if (editing) c *= lerp(0.35, 1.0, step(0.5, frac(timers.x * 1.5))); // the draft time blinks, never fully off
        return c;
    }
    c = nlc_wf_box(p, float2(-133, -35.8), float2(133, -34.2)) * 0.34;
    [branch] if (p.y < 18.0)
    {
        const float hp = nlc_wf_all ? 1.0 : saturate(m_actor_params.x);
        const float strip = nlc_wf_pulse(p, float2(-128, -29), hp);
        float day = 0.0;
        [branch] if (m_nlc_face.w > 0.004)
        {
            static const int2 names[7] = {int2(25, 26), int2(20, 21), int2(22, 23), int2(24, 21), int2(25, 21), int2(22, 27), int2(20, 22)}; // Mon .. Sun
            const int2 w = names[clamp(int(m_nlc_face_2.x + 0.5), 0, 6)];
            const int dd = int(m_nlc_face_2.y + 0.5), mm = int(m_nlc_face_2.z + 0.5);
            day = nlc_wf_icon(p, float2(-113, -6.9), 12.5, w.x) + nlc_wf_icon(p, float2(-91, -6.9), 12.5, w.y);
            day += nlc_wf_pair(p, float2(-68, -21.5), 29.0, int4(dd / 10, dd % 10, mm / 10, mm % 10), false);
        }
        c += lerp(strip, day, nlc_wf_all ? 0.0 : saturate(m_nlc_face.w));
        const float beat = m_he_watch_heart.y > 0.5 ? lerp(0.55, 1.0, saturate(m_he_watch_heart.x)) : 1.0;
        const float full = saturate((p.y - (-7.0 + 8.5 - 17.1 * hp)) / nlc_wf_px + 0.5); // the heart drains from the top
        const int v = nlc_wf_pct(hp);
        const float sign = nlc_wf_icon(p, float2(v >= 100 ? 61.0 : 66.0, -7), 10.0, 12), num = nlc_wf_number(p, float2(v >= 100 ? 78.0 : 81.0, v >= 100 ? -19.5 : -22.0), v >= 100 ? 25.0 : 29.0, v);
        if (v <= 25) // critical: a lit block with dark signs that throbs with the heart
            return c + nlc_wf_box(p, float2(52, -28), float2(122, 13)) * lerp(0.75, 1.0, beat) * (1.0 - saturate(sign * lerp(0.35, 1.0, full) + num));
        return c + sign * lerp(0.24, beat, full) + num;
    }
    [branch] if (p.y < 31.0)
        return c + nlc_wf_icon(p, float2(-123, 23), 8.5, 14) + nlc_wf_bar(p, float2(-110, 19.5), float2(241, 7), 19.0, saturate(m_nlc_face.y), 0.12);
    [branch] if (p.y < 70.0)
    {
        // awake: 1 = rested. At a fifth the cell turns into a lit block with dark signs
        const float awake = nlc_wf_all ? 1.0 : 1.0 - saturate(m_actor_watch_params.x);
        const int v = nlc_wf_pct(awake);
        float s = nlc_wf_icon(p, float2(-110, 49), 9.5, 13) + nlc_wf_number(p, float2(-95, 38), v >= 100 ? 19.0 : 22.0, v);
        s += nlc_wf_bar(p, float2(-58, 43), float2(51.6, 12), 6.0, awake, 0.16);
        if (awake <= 0.2) s = nlc_wf_box(p, float2(-124, 32), float2(-3, 66)) * (1.0 - saturate(s));
        c += s + nlc_wf_box(p, float2(2.2, 34), float2(3.8, 64)) * 0.34;
        const bool alarm = m_he_watch_alarm.x > 0.5 || nlc_wf_all;
        if (alarm || editing)
        {
            const float bell = editing ? 0.35 : (m_he_watch_alarm_fx.x > 0.5 ? lerp(0.25, 1.0, he_watch_alarm_pulse()) : 1.0);
            c += nlc_wf_icon(p, float2(20, 49), 8.5, 15) * bell;
            if (alarm)
            {
                const int h = int(m_he_watch_alarm.z + 0.5), m = int(m_he_watch_alarm.w + 0.5);
                c += nlc_wf_pair(p, float2(35, 39.5), 19.0, int4(h / 10, h % 10, m / 10, m % 10), true);
            }
            return c;
        }
        const int dd = int(m_nlc_face_2.y + 0.5), mm = int(m_nlc_face_2.z + 0.5); // the day of the month: the traders go by it
        return c + nlc_wf_pair(p, float2(27, 37), 24.0, int4(dd / 10, dd % 10, mm / 10, mm % 10), false);
    }
    // radiation; from 1 R up a lit block
    float r = 0.0;
    [branch] if (m_he_watch_ring.y > 0.5 || nlc_wf_all)
    {
        const int v = nlc_wf_all ? 88 : int(floor(saturate(m_he_watch_ring.x) * 1000.0 + 0.5));
        const float h = 27.0, x = v >= 1000 ? -29.0 : -37.0;
        r = nlc_wf_icon(p, float2(-58, 92.5), 12.0, 16) + nlc_wf_digit(p, float2(x, 79), h, (v / 100) % 10) + nlc_wf_point(p, float2(x + 0.68 * h, 79), h);
        if (v >= 1000) r += nlc_wf_digit(p, float2(x - 0.55 * h, 79), h, 1);
        r += nlc_wf_digit(p, float2(x + 0.95 * h, 79), h, (v / 10) % 10) + nlc_wf_digit(p, float2(x + 1.63 * h, 79), h, v % 10);
        r += nlc_wf_cell(p, float2(x + 78.5, 96), 20.0, 10).x * (v > 100 ? 1.0 : 0.75);
        if (v > 100)
        {
            const float w = 96.0 - (p.y - 76.0) * 24.0 / 33.0;
            r = nlc_wf_box(p, float2(-w, 76), float2(w, 109)) * (1.0 - saturate(r));
        }
    }
    else // no detector: a crossed-out sign and empty digits, never a false zero
    {
        r = nlc_wf_icon(p, float2(-58, 92.5), 12.0, 16) * 0.45 * (1.0 - nlc_wf_line(p, float2(-71, 105), float2(-45, 80), 7.0)) + nlc_wf_line(p, float2(-70, 104), float2(-46, 81), 3.0) * 0.8;
        r += nlc_wf_digit(p, float2(-37, 79), 27.0, 11) + nlc_wf_digit(p, float2(-11.35, 79), 27.0, 11) + nlc_wf_digit(p, float2(7, 79), 27.0, 11);
    }
    return c + nlc_wf_box(p, float2(-121, 70.2), float2(121, 71.8)) * 0.34 + r;
}

// ---- page 2: the body. A sound limb is an outline; a hurt one is filled up to its health and gets a number
bool nlc_wf_bit(float mask, int i) { return (uint(mask + 0.5) >> uint(i)) & 1u; }

float nlc_wf_page2(float2 p)
{
    static const float2 span[6] = {float2(-95, -61), float2(-56, 6), float2(-56, 18), float2(-56, 18), float2(11, 101), float2(11, 101)}; // top, bottom
    // number: left end, top; the link line: x from, to ( 0 0 = none ); all in face units
    static const float4 label[6] = {float4(24, -111, 0, 0), float4(0, 0, 0, 0), float4(77, -58, 62, 73), float4(-113, -58, -78, -67), float4(60, 46, 46, 56), float4(-95, 46, -60, -47)};
    const float white[6] = {m_he_watch_body.x, m_he_watch_body.y, m_he_watch_body.z, m_he_watch_body.w, m_he_watch_body2.x, m_he_watch_body2.y};
    const float green[6] = {m_he_watch_green.x, m_he_watch_green.y, m_he_watch_green.z, m_he_watch_green.w, m_he_watch_green2.x, m_he_watch_green2.y};
    const bool parts = m_he_watch_body2.z > 1.5; // health of its own per part; otherwise only the injuries are known
    float c = 0.0;

    const float2 b = (p + float2(0, 7)) / 1.12; // the figure's own units
    const float2 at = (b + float2(66, 103)) * 2.4;
    const float pw = nlc_wf_px / 1.12;
    [branch] if (all(at > 0.5) && at.x < 319.5 && at.y < 511.5)
    {
        const float2 to = 2.4 / 1.12 / 1024.0;
        const float d = (s_nlc_face.SampleGrad(smp_base, (at + float2(0, 512)) / 1024.0, nlc_wf_dx * to, nlc_wf_dy * to).r - 0.5) * 24.0;
        const int i = int(s_nlc_face.Load(int3(int2(at) + int2(0, 512), 0)).g * 255.0 / 32.0 + 0.5) - 1;
        if (i >= 0 && i < 6)
        {
            const float in_ = saturate(-d / pw + 0.5), line_ = saturate((1.2 - abs(d + 0.6)) / pw + 0.5);
            const float w = saturate(white[i]), g = saturate(green[i]);
            const float level = i == 0 ? m_he_watch_injury.z : (i == 1 ? 0.0 : (i < 4 ? m_he_watch_injury.x : m_he_watch_injury.y));
            const bool broken = nlc_wf_bit(m_nlc_face_3.z, i), splint = nlc_wf_bit(m_nlc_face_3.w, i);
            const float h = (span[i].y - b.y) / (span[i].y - span[i].x);
            float f = 0.12;
            if (parts && w < 0.95)
            {
                const float edge = (span[i].y - span[i].x) / pw;
                f = lerp(0.13, 1.0, saturate((w - h) * edge + 0.5));
                const float stripe = saturate((abs(frac(b.y / 4.8) - 0.5) - 0.25) * 4.8 / pw + 0.5);
                f = max(f, stripe * saturate((w + g - h) * edge + 0.5)); // stripes: temporary health
            }
            if (level > 0.5 && !broken && !splint) f = max(f, 0.45 * he_watch_alarm_pulse()); // a light injury or a concussion
            c = max(in_ * f, line_ * (parts && w < 0.95 ? 1.0 : 0.72));
            // the signs of the limb, dark rim first
            const float s = b.x < 0.0 ? -1.0 : 1.0;
            if (i >= 2 && broken)
            {
                const float2 m = i < 4 ? float2(46.0 * s, -16) : float2(16.0 * s, 52);
                const float2 k0 = m + float2(-17, 2), k1 = m + float2(-6, -6), k2 = m + float2(2, 5), k3 = m + float2(16, -4);
                #define NLC_WF_CRACK(w) max(nlc_wf_line(b, k0, k1, w), max(nlc_wf_line(b, k1, k2, w), nlc_wf_line(b, k2, k3, w)))
                c = max(c * (1.0 - NLC_WF_CRACK(9.0)), NLC_WF_CRACK(3.2) * lerp(0.55, 1.0, he_watch_alarm_pulse()));
            }
            else if (i >= 2 && splint)
            {
                const float2 m = i < 4 ? float2(46.0 * s, -16) : float2(16.0 * s, 54);
                const float q = b.y - m.y, near_ = q - 14.0 * clamp(round(q / 14.0), -1.0, 1.0), x = abs(b.x - m.x);
                const float in_x = saturate((15.0 - x) / pw + 0.5);
                c = max(c * (1.0 - in_x * saturate((3.6 - abs(near_)) / pw + 0.5)), in_x * saturate((1.5 - abs(near_)) / pw + 0.5));
            }
        }
    }
    // numbers: only where something is wrong
    [unroll] for (int k = 0; k < 6; ++k)
    {
        const bool bleeds = nlc_wf_bit(m_nlc_face_3.y, k);
        const bool hurt = parts && white[k] < 0.95;
        if (!(hurt || bleeds)) continue;
        const int v = min(nlc_wf_pct(white[k]), 99);
        if (k == 1) // torso: on the chest, in a window of its own
        {
            const float x0 = bleeds ? -24.0 : -16.0;
            if (hurt)
            {
                c *= 1.0 - nlc_wf_box(p, float2(x0 - 4.0, -48), float2(-x0 + 4.0, -20));
                c += nlc_wf_number(p, float2(x0 + 2.0, -45), 22.0, v);
                if (bleeds) c += nlc_wf_icon(p, float2(17.0, -34), 7.5, 17);
            }
            else // bleeding only: the sign on the chest, no window
                c = max(c * (1.0 - nlc_wf_icon(p, float2(0, -34), 13.0, 17)), nlc_wf_icon(p, float2(0, -34), 9.5, 17));
            continue;
        }
        const float h = k == 0 ? 24.0 : 27.0;
        const float2 n = label[k].xy;
        if (hurt)
        {
            c += nlc_wf_number(p, n, h, v);
            if (label[k].z != label[k].w) c += nlc_wf_box(p, float2(label[k].z, n.y + 13.0), float2(label[k].w, n.y + 15.0));
        }
        if (bleeds)
            c += nlc_wf_icon(p, k == 0 ? n + float2(hurt ? 44.0 : 10.0, 12.0) : n + float2(17.5, hurt ? 40.0 : 14.0), 8.5, 17);
    }
    // adrenaline, while it runs: drains over the rush, blinks empty in the crash
    const int st = int(m_he_watch_adrenaline.y + 0.5);
    if (m_he_watch_adrenaline.z > 0.5 && (st == 1 || st == 2))
        c += (nlc_wf_icon(p, float2(-43, 121), 7.0, 18) + nlc_wf_bar(p, float2(-32, 117), float2(76, 8), 9.0, st == 1 ? saturate(m_he_watch_adrenaline.x) : 0.0, 0.14)) * (st == 2 ? lerp(0.3, 1.0, he_watch_alarm_pulse()) : 1.0);
    return c;
}

// ---- the exoskeletons' case covers the ring: radiation, alarm and compass go round its eight-sided window
#define NLC_WF_OCT_A 130.0 // to the flats on the axes
#define NLC_WF_OCT_D 119.0 // to the flats on the diagonals

float nlc_wf_oct(float2 p) { p = abs(p); return max(max(p.x, p.y) / NLC_WF_OCT_A, (p.x + p.y) * 0.70710678 / NLC_WF_OCT_D); } // 1 = on the track
float nlc_wf_mark(float2 p, float2 dir)
{
    const float2 tip = dir * (1.0 / nlc_wf_oct(dir) + 6.0), q = p - tip;
    const float a = -dot(q, dir), x = abs(dot(q, float2(-dir.y, dir.x)));
    return saturate((min(17.0 - a, a) ) / nlc_wf_px + 0.5) * saturate((a * 0.6 - x) / nlc_wf_px + 0.5);
}
float3 nlc_wf_ring(float3 col, float2 p)
{
    const float k = nlc_wf_oct(p), d = (k - 1.0) * NLC_WF_OCT_D;
    [branch] if (abs(d) > 24.0) return col;
    const float turn = frac(atan2(p.x, -p.y) / 6.28318530718 + 1.0); // from the top, clockwise
    const float t = turn * 72.0, n = round(t), off = abs(t - n) / 72.0 * 6.28318530718 * length(p);
    const bool major = fmod(n + 0.5, 6.0) < 1.0;
    const float tick = saturate((major ? 1.1 : 0.7) - off + 0.5) * saturate((major ? 5.5 : 4.0) - abs(d) + 0.5);
    col = lerp(col, nlc_wf_ink, tick * (major ? 0.5 : 0.2));
    const float band = saturate((5.5 - abs(d)) / nlc_wf_px + 0.5);
    const float hold = saturate(m_he_watch_alarm_fx.y);
    if (hold > 0.0)
        col = lerp(col, he_watch_alarm_amber, band * he_watch_arc(turn, hold));
    else
    {
        if (m_he_watch_ring.y > 0.5) col = lerp(col, he_watch_radiation_color(saturate(m_he_watch_ring.x)), band * he_watch_arc(turn, saturate(m_he_watch_ring.x)));
        if (m_he_watch_alarm_fx.x > 0.5) col = lerp(col, he_watch_alarm_amber, band * he_watch_alarm_pulse());
    }
    const float2 north = -float2(m_timearrow2.w, m_timearrow2.z); // as the ring mesh turns its marks ( model_compass_icon.ps )
    if (dot(north, north) > 0.5)
    {
        col = lerp(col, float3(0.10, 0.18, 0.31) * 1.5, nlc_wf_mark(p, north));
        col = lerp(col, float3(0.37, 0.20, 0.06) * 1.5, nlc_wf_mark(p, -north));
    }
    return col;
}

float3 nlc_wf_color(float2 p)
{
    const bool exo = m_nlc_face.z > 0.5;
    float3 col = he_watch_page2_bg;
    if (exo) col = nlc_wf_ring(col, p);
    const float back = exo ? 1.0 / nlc_wf_exo_scale : 1.0;
    p *= back;
    nlc_wf_px *= back;
    nlc_wf_dx *= back;
    nlc_wf_dy *= back;
    nlc_wf_all = m_he_watch_power.y > 3.5 && m_he_watch_power.z < 0.8;
    const float k = nlc_wf_all ? 0.0 : he_watch_page2_k();
    float c = 0.0;
    [branch] if (k < 0.999) c = nlc_wf_page1(p) * (1.0 - k);
    [branch] if (k > 0.001) c += nlc_wf_page2(p) * k;
    return lerp(col, nlc_wf_ink, saturate(c));
}

// a piece of the display at its own uv
float3 nlc_wf_piece(float2 uv)
{
    const float3 mu = HE_WATCH_FACE_U, mv = HE_WATCH_FACE_V;
    #define NLC_WF_AT(t) ((float2(dot(mu, float3(t, 1.0)), dot(mv, float3(t, 1.0))) - float2(0.5, 1.2275)) * float2(183.3, 100.0))
    const float2 flat_ = NLC_WF_AT(uv);
    nlc_wf_dx = ddx(flat_);
    nlc_wf_dy = ddy(flat_);
    nlc_wf_px = max(max(length(nlc_wf_dx), length(nlc_wf_dy)), 1e-3);
    he_watch_distort_uv(uv); // drops on the glass and tears: he_watch_loose_uv, not kept inside the piece
    float3 col = nlc_wf_color(NLC_WF_AT(he_watch_loose_uv));
    float brightness = 1.0;
    brightness *= calc_glitch_brightness_watch_ui(brightness);
    return he_watch_apply_signal(lerp(he_watch_page2_bg, col, brightness), uv);
}
#endif
