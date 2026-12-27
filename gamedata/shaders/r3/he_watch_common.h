#ifndef HE_WATCH_COMMON_H
#define HE_WATCH_COMMON_H
/*
	[HE-PORT] Shared watch HUD contract for the radiation ring and alarm editor.
	Lua writers: gamedata/scripts/ogsr_shaders_control.script (watch_update);
	m_he_watch_alarm_fx only: gamedata/scripts/he_watch_ui.script.
*/

uniform float4 m_he_watch_page; // x = time/bleeding 0 or radiation/psy 1, y = icon slide 0..1
uniform float4 m_he_watch_ring;   // x = radiation fill 0..1, y = ring available 1/0, z/w reserved
uniform float4 m_he_watch_alarm;  // x = alarm enabled 1/0, y = editor active 1/0, z = saved alarm hour, w = saved alarm minute
uniform float4 m_he_watch_alarm_fx; // x = alarm ringing 1/0, y = hold progress 0..1 (he_watch_ui.script), z/w reserved

// NLC page-2 body layout and adrenaline meter (docs/damage_model/DESIGN_recovery_and_body_status.md 16.5, 22).
// Writer: ogsr_shaders_control.script (watch_update).
uniform float4 m_he_watch_injury;    // x = arm level, y = leg level (0 none, 1 light, 2 severe), z = head (1 = concussion running)
uniform float4 m_he_watch_body;      // white health: head, torso, left arm, right arm (total health with body health off)
uniform float4 m_he_watch_body2;     // left leg, right leg, z = mode (0 = page 2 as before, 1 = injuries only, 2 = body health), w = psy damage
uniform float4 m_he_watch_green;     // green health: head, torso, left arm, right arm
uniform float4 m_he_watch_green2;    // left leg, right leg, reserved, reserved
uniform float4 m_he_watch_adrenaline; // x = meter 0..1, y = state (0 ready, 1 rush, 2 crash, 3 cooldown), z = meter shown 1/0
uniform float4 m_he_watch_body_rect; // figure rect in the frame (watch_ui.dds) UV: x, y, w, h
// NLC (docs/WATCH_DISPLAY_DESIGN.md 7.7): precise radiation number on page 1, across the bottom row; box in clock UV
uniform float4 m_he_watch_rad_box;   // x, y, w, h; w = 0 (not written yet) = the default below

// 0 on page 1 .. 1 on page 2 for the meshes the body figure replaces; 0 without the figure or while editing the alarm
float he_watch_body_hide()
{
	return (m_he_watch_body2.z > 0.5 && m_he_watch_alarm.y < 0.5) ? saturate(m_he_watch_page.y) : 0.0;
}

// Warm amber shared by the bell icon, ringing pulse and hold arc; distinct from the radiation yellow.
static const float3 he_watch_alarm_amber = float3(1.0, 0.88, 0.55);

// ~1 Hz, close to the beeper rate: short bright peak, longer dim tail.
float he_watch_alarm_pulse()
{
	float p = 0.5 + 0.5 * cos(timers.x * 6.28318530718);
	return p * p;
}

float he_watch_arc(float progress, float fraction)
{
	if (fraction <= 0.0) return 0.0;
	if (fraction >= 1.0) return 1.0;
	return step(progress, fraction);
}

float3 he_watch_radiation_color(float fraction)
{
	float f = saturate(fraction);
	float3 yellow = float3(1.0, 1.0, 0.0);
	float3 orange = float3(1.0, 0.5, 0.0);
	float3 red    = float3(1.0, 0.0, 0.0);

	if (f <= 0.5)
		return lerp(yellow, orange, f * 2.0);

	return lerp(orange, red, (f - 0.5) * 2.0);
}

uniform float4 m_he_watch_effects; // x = interference 0..1, y = unavailable 1/0

#include "he_hash.h"

float he_watch_hash(float2 p)
{
    return he_hash21(p);
}

// NLC: this piece's UV -> the shared face space (the clock's own UV, as page 2 below), so interference bands line up
// across the separate watch meshes. A piece other than the clock defines both before including this header (affine
// fit of the OGF vertices): face U = dot(HE_WATCH_FACE_U, float3(uv, 1)), face V alike.
#ifndef HE_WATCH_FACE_U
#define HE_WATCH_FACE_U float3(1.0, 0.0, 0.0)
#define HE_WATCH_FACE_V float3(0.0, 1.0, 0.0)
#endif
#include "nlc_watch_glass.h" // rain and frost on the glass over it

// NLC interference tuning. Burst A: one per slot at any strength; slot 4.8 s with up to 2.2 s jitter = 2.6-7 s apart.
#define HE_WATCH_BURST_SLOT   4.8
#define HE_WATCH_BURST_JITTER 2.2
#define HE_WATCH_BURST_MIN    0.17  // length, s
#define HE_WATCH_BURST_MAX    0.35
#define HE_WATCH_FILL_MIN     0.23  // burst B length, s (its slots are 0.75 s)
#define HE_WATCH_FILL_MAX     0.46
#define HE_WATCH_FILL_SHARE   1.15  // multiplier of the share of used B slots
#define HE_WATCH_TEAR_WEAK    0.04  // largest band jump, face U units, at strength 0 ..
#define HE_WATCH_TEAR_STRONG  0.07  // .. and at 1, plus 0.005 in a surge
#define HE_WATCH_TEAR_SHARE   1.15  // multiplier of the share of bands that jump

// NLC interference arrives in bursts (0 = calm, 1 = inside one), so the watch stays readable between them.
// A: one short burst per slot at any strength. B: 0.75 s slots that fill in as the strength rises, with no gaps
// from 0.85 (a surge). Every watch piece computes the same value.
float he_watch_burst(float strength)
{
    if (strength <= 0.005) return 0.0;
    float slot = floor(timers.x / HE_WATCH_BURST_SLOT);
    float t = timers.x - slot * HE_WATCH_BURST_SLOT - HE_WATCH_BURST_JITTER * he_watch_hash(float2(slot, 11.0));
    float len = lerp(HE_WATCH_BURST_MIN, HE_WATCH_BURST_MAX, he_watch_hash(float2(slot, 12.0)));
    float on = step(0.0, t) * step(t, len);
    slot = floor(timers.x / 0.75);
    t = timers.x - slot * 0.75;
    len = lerp(HE_WATCH_FILL_MIN, HE_WATCH_FILL_MAX, he_watch_hash(float2(slot, 14.0)));
    len = lerp(len, 0.76, smoothstep(0.65, 0.85, strength));
    float used = step(he_watch_hash(float2(slot, 13.0)), HE_WATCH_FILL_SHARE * smoothstep(0.05, 0.85, strength));
    return max(on, used * step(t, len));
}

// rain on the glass magnifies what lies under each drop, the same on every piece ( nlc_watch_glass.h )
static float2 he_watch_loose_uv; // the bent uv, not kept inside the piece: for what spans several pieces ( radiation row, page 2 )

float2 he_watch_drops_uv(float2 uv)
{
    he_watch_loose_uv = uv;
#if !defined(HE_WATCH_NO_LINES) && !defined(HE_WATCH_NO_DROPS)
    const float wet = nlc_wg_wet();
    [branch] if (wet > 0.002)
    {
        const float3 mu = HE_WATCH_FACE_U, mv = HE_WATCH_FACE_V;
        const float2 p = nlc_wg_face(float2(dot(mu, float3(uv, 1.0)), dot(mv, float3(uv, 1.0))));
        const float2 step_ = nlc_wg_lens(nlc_wg_water(p, timers.x, wet)) * nlc_wg_half; // in the clock's uv
        const float2 own = float2(mv.y * step_.x - mu.y * step_.y, mu.x * step_.y - mv.x * step_.x) / (mu.x * mv.y - mu.y * mv.x);
        he_watch_loose_uv += own;
        if (any(own != 0.0))
            uv = saturate(uv + own); // stay in this icon BEFORE its atlas remapping
    }
#endif
    return uv;
}

// tear bands: inside a burst some bands of the face jump sideways, by the same distance on every piece
float2 he_watch_distort_uv(float2 uv)
{
    uv = he_watch_drops_uv(uv);
    float strength = saturate(m_he_watch_effects.x);
    if (he_watch_burst(strength) <= 0.0) return uv;
    float frame = floor(timers.x * 24.0);
    float3 mu = HE_WATCH_FACE_U;
    float3 mv = HE_WATCH_FACE_V;
    float band = floor(dot(mv, float3(uv, 1.0)) / 0.085);
    float gate = step(he_watch_hash(float2(frame, band)), HE_WATCH_TEAR_SHARE * (0.25 + 0.2 * strength));
    float r = he_watch_hash(float2(band + 19.0, frame)) - 0.5;
    float amp = lerp(HE_WATCH_TEAR_WEAK, HE_WATCH_TEAR_STRONG, strength) + 0.005 * smoothstep(0.65, 0.85, strength);
    float dx = (r < 0.0 ? -1.0 : 1.0) * (0.4 + 1.2 * abs(r)) * amp * gate; // face U units
    float2 tear = dx / (mu.x * mv.y - mu.y * mv.x) * float2(mv.y, -mv.x); // that face step in this piece's UV
    he_watch_loose_uv += tear;
    return saturate(uv + tear); // stay in this icon BEFORE its atlas remapping
}

// NLC display power states (docs/WATCH_DISPLAY_DESIGN.md 3.2 A1-A4, 7.10). Writer: he_watch_status.script, per frame.
// x reserved, y = state (0 on, 1 low battery, 2 dead battery, 3 EMP outage, 4 boot), z = seconds in the state,
// w = charge 0..1. All zero (not written) = on, so an old script keeps the old behaviour.
uniform float4 m_he_watch_power;
// NLC (WATCH_DISPLAY_DESIGN 7.17): x = heartbeat 0..1 (sivol_hand_status, shared heart), y = 1 drive the heart icon
uniform float4 m_he_watch_heart;

// a coarse cell of the piece's own UV: pieces drop out / come back cell by cell, in a fixed (hashed) order
float he_watch_cell_hash(float2 uv)
{
    return he_watch_hash(floor(saturate(uv) * float2(6.0, 3.0)) + float2(3.7, 1.3));
}

// brightness multiplier of the power state (1 = normal; may exceed 1 for the overload flash)
float he_watch_power_k(float2 uv)
{
    float st = m_he_watch_power.y;
    float age = m_he_watch_power.z;
    if (st < 0.5)
        return 1.0;
    if (st < 1.5) // low battery: dimmer, more so below 5% (no dropouts: they read like EMP glitching; 7.11)
        return lerp(0.7, 0.5, step(m_he_watch_power.w, 0.05));
    if (st < 2.5) // dead battery: fades over 0.5 s, cells going out in hash order as it falls
    {
        float env = 1.0 - saturate(age / 0.5);
        if (env <= 0.0)
            return 0.0;
        return step(he_watch_cell_hash(uv), env) * lerp(0.45, 1.0, env);
    }
    if (st < 3.5) // EMP outage: overload flash, garbage, then dark with failed restarts
    {
        if (age < 0.15)
            return 1.6;
        if (age < 0.4)
            return 1.2 * step(0.45, he_watch_hash(float2(floor(timers.x * 30.0), he_watch_cell_hash(uv) * 53.0)));
        float win = floor(age / 1.5);
        float t0 = 0.2 + 0.9 * he_watch_hash(float2(win, 5.0));
        float in_win = age - win * 1.5;
        float flash = step(he_watch_hash(float2(win, 9.0)), 0.6) * step(t0, in_win) * step(in_win, t0 + 0.08);
        return flash * 0.35 * step(0.3, he_watch_cell_hash(uv));
    }
    // boot (0.6 s): each piece lights top-down with an overshoot, then settles
    float t = saturate(age / 0.6);
    float reveal = step(saturate(uv.y), t * 1.25);
    return reveal * (1.0 + 0.5 * (1.0 - t));
}

float he_watch_signal(float2 uv)
{
    float pk = 1.0;
    if (m_he_watch_power.y > 0.5)
    {
        pk = he_watch_power_k(uv); // the power state owns on / off (the fade needs it while gameplay is already off)
        if (pk <= 0.0) return 0.0;
    }
    else if (m_he_watch_effects.y > 0.5)
        return 0.0;
    float strength = saturate(m_he_watch_effects.x);
    if (he_watch_burst(strength) <= 0.0) return pk;
    float frame = floor(timers.x * 24.0);
    // Shared temporal pulse makes separate mesh surfaces fail together.
    float pulse = he_watch_hash(float2(frame, 71.0));
    // darkest level by strength: weak 0.75, medium 0.35, surge 0.12 plus whole-face black frames
    float surge = smoothstep(0.65, 0.85, strength);
    float low = lerp(lerp(0.75, 0.35, smoothstep(0.25, 0.45, strength)), 0.12, surge);
    float k = 1.0 - strength * (0.18 + 0.45 * pulse);
#ifndef HE_WATCH_NO_LINES
    float scan = floor(dot(HE_WATCH_FACE_V, float3(uv, 1.0)) / 0.035);
    k *= lerp(low, 1.0, step(0.08 + 0.22 * strength, he_watch_hash(float2(scan, frame + 31.0))));
#endif
    k = max(k, low) * (1.0 - surge * step(pulse, strength * 0.10));
    return pk * k;
}

float3 he_watch_apply_signal(float3 color, float2 uv)
{
    // Additive materials: black contributes no light, with no opaque rectangles.
#ifndef HE_WATCH_NO_LINES
    color *= 1.0 - 0.38 * saturate(m_nlc_watch.z); // NLC: a display in the cold is pale
#endif
    return color * he_watch_signal(uv);
}
// NLC debug mesh map (docs/damage_model/DESIGN_recovery_and_body_status.md 17/20): x > 0.5 paints every
// watch mesh in its own colour, brighter with UV x, a black 10x10 UV grid and a white square at UV (0,0).
// Writer: ogsr_shaders_control.watch_debug(on). Off by default. y > 0.5: body figure always shown with its rect outlined.
uniform float4 m_he_watch_debug;
float4 he_watch_debug_map(float2 uv, float3 col)
{
	float2 g = abs(frac(uv * 10.0) - 0.5);
	float3 c = col * lerp(0.35, 1.0, saturate(uv.x));
	if (g.x > 0.44 || g.y > 0.44) c *= 0.4;
	if (uv.x < 0.12 && uv.y < 0.12) c = float3(1.0, 1.0, 1.0);
	return float4(c, 1.0);
}
// NLC page 2 with the body figure (docs/damage_model/DESIGN_recovery_and_body_status.md 12.3, 22, 24, 25).
// The watch pieces are separate meshes (the frame mesh is outline strips with holes), so page 2 is composed
// in one shared space, the clock's own UV, and every piece draws its share: all hands models put the clock at
// u 0..1, v 0..1 (surface 1.83 : 1), the health bar at v 1.159..1.355, the tiredness bar 1.588..1.783, the
// bottom tiles 1.917..2.455 (measured from the OGF vertices); the frame's inner face maps to it affinely.
// Content: the body figure in m_he_watch_body_rect, the radiation number centred over the bottom tiles.
Texture2D s_he_body; // act\\watch\\icon_body, 128x128: R part index (32 head .. 192 right leg), G fill height, B outline, A figure
Texture2D s_he_rad;  // addon glyph atlas: 14 columns, 12 rows (not 14x14)

static const float3 he_watch_page2_bg = float3(16.0, 18.0, 20.0) / 255.0; // the frame's background
// radiation number box in clock UV (x, y, w, h); the bottom row is u 0.032..0.968, v 1.917..2.455
static const float4 he_watch_rad_box_default = float4(0.25, 1.936, 0.5, 0.5);
float4 he_watch_rad_box()
{
    return m_he_watch_rad_box.z > 0.001 ? m_he_watch_rad_box : he_watch_rad_box_default;
}

// 0..1 how much of page 2 is shown (also 1 in the placement debug)
float he_watch_page2_k()
{
    return m_he_watch_debug.y > 0.5 ? 1.0 : he_watch_body_hide();
}

// rgb + a (1 inside the figure rect)
float4 he_watch_body_figure(float2 cuv)
{
    float2 r = (cuv - m_he_watch_body_rect.xy) / max(m_he_watch_body_rect.zw, 0.001);
    if (any(r < 0.0) || any(r > 1.0))
        return float4(0, 0, 0, 0);
    float3 col = he_watch_page2_bg;
    float4 m = s_he_body.SampleLevel(smp_nofilter, r, 0);
    int part = int(m.r * 255.0 / 32.0 + 0.5);
    if (m.a > 0.5 && part >= 1 && part <= 6)
    {
        float white[6] = {m_he_watch_body.x, m_he_watch_body.y, m_he_watch_body.z, m_he_watch_body.w, m_he_watch_body2.x, m_he_watch_body2.y};
        float green[6] = {m_he_watch_green.x, m_he_watch_green.y, m_he_watch_green.z, m_he_watch_green.w, m_he_watch_green2.x, m_he_watch_green2.y};
        float w = saturate(white[part - 1]);
        float g = saturate(green[part - 1]);
        float3 wc = lerp(float3(1.0, 0.18, 0.08), float3(1.0, 0.72, 0.25), saturate((w - 0.3) / 0.3));
        wc = lerp(wc, float3(0.72, 0.80, 0.72), saturate((w - 0.6) / 0.3));
        float h = m.g; // 0 at the part's bottom .. 1 at its top
        if (h <= w)
            col = wc;
        else if (h <= w + g)
            col = float3(0.25, 0.85, 0.35);
        else
            col = he_watch_page2_bg * 1.8;

        float inj = part == 1 ? m_he_watch_injury.z : (part <= 2 ? 0.0 : (part <= 4 ? m_he_watch_injury.x : m_he_watch_injury.y));
        if (inj > 1.5)
            col = lerp(col, float3(1.0, 0.22, 0.12), 0.65 * lerp(0.3, 1.0, he_watch_alarm_pulse()));
        else if (inj > 0.5)
            col = lerp(col, he_watch_alarm_amber, 0.45);
        if (part == 1)
            col = lerp(col, float3(0.55, 0.35, 1.0), 0.7 * saturate(m_he_watch_body2.w));
    }
    if (m.b > 0.5)
        col = float3(0.55, 0.62, 0.55);
    if (m_he_watch_debug.y > 0.5 && (r.x < 0.01 || r.y < 0.008 || r.x > 0.99 || r.y > 0.992))
        col = float3(1.0, 0.0, 1.0);
    return float4(col, 1.0);
}

float4 he_watch_rad_digit(float2 uv, int digit)
{
    if (any(uv < 0.0) || any(uv > 1.0) || digit == 11)
        return float4(0, 0, 0, 0);
    if (digit == 14) // unavailable measurement: a dash, never a false zero
    {
        float mask = step(0.25, uv.x) * step(uv.x, 0.75) * step(0.45, uv.y) * step(uv.y, 0.55);
        return float4(float3(0.55, 0.62, 0.55) * mask, mask);
    }
    uv = clamp(uv, 0.5 / 128.0, 1.0 - 0.5 / 128.0);
    return s_he_rad.SampleLevel(smp_base, (uv + float2(digit, 0)) / float2(14.0, 12.0), 0);
}

// NLC (docs/WATCH_DISPLAY_DESIGN.md 7.10): dim outlined trefoil with a slash, centred in the number box. The clock UV
// is 1.83 : 1 wide, so x is scaled to keep the icon round. rgb + a
float4 he_watch_rad_nosensor(float2 cuv, float4 box)
{
    float2 c = box.xy + box.zw * 0.5;
    float r = box.w * 0.42;
    float2 p = float2((cuv.x - c.x) * 1.83, cuv.y - c.y) / r; // -1..1 inside the icon
    float d = length(p);
    float ang = atan2(p.x, -p.y); // 0 = up, clockwise
    float sector = abs(frac(ang / 2.0943951 + 0.5) - 0.5) * 2.0943951; // distance to the nearest blade centre (rad)
    float blade = step(sector, 0.5236) * step(0.28, d) * step(d, 0.86);
    float dot_ = step(d, 0.16);
    float slash = step(abs(p.x * 0.7071 + p.y * 0.7071), 0.07) * step(d, 1.0);
    float a = saturate((blade + dot_) * 0.45 + slash);
    return float4(float3(0.55, 0.62, 0.55) * 0.75 * a, a);
}

// the clock's radiation readout (model_clock.ps), drawn in he_watch_rad_box; rgb + a (glyph coverage)
float4 he_watch_rad_number(float2 cuv)
{
    float4 box = he_watch_rad_box();
    float2 uv = (cuv - box.xy) / box.zw;
    if (any(uv < 0.0) || any(uv > 1.0))
        return float4(0, 0, 0, 0);
    bool available = m_he_watch_ring.y > 0.5;
    if (!available) // NLC (7.10): no detector, no reading: a dim "no sensor" radiation icon instead of dashes
        return he_watch_rad_nosensor(cuv, box);
    int value = int(floor(saturate(m_he_watch_ring.x) * 1000.0 + 0.5));
    int d0 = available ? (value >= 1000 ? 1 : 11) : 14;
    int d1 = available ? (value / 100) % 10 : 14;
    int d2 = available ? (value / 10) % 10 : 14;
    int d3 = available ? value % 10 : 14;
    float2 cell = float2(0.21, 1.0);
    float4 r = float4(0, 0, 0, 0);
    r += he_watch_rad_digit((uv - float2(0.00, 0)) / cell, d0);
    r += he_watch_rad_digit((uv - float2(0.17, 0)) / cell, d1);
    r += he_watch_rad_digit((uv - float2(0.265, 0)) / cell, 13); // decimal point
    r += he_watch_rad_digit((uv - float2(0.43, 0)) / cell, d2);
    r += he_watch_rad_digit((uv - float2(0.60, 0)) / cell, d3);
    r += he_watch_rad_digit((uv - float2(0.78, 0)) / cell, 12); // Cyrillic R glyph
    return float4(r.rgb, saturate(r.a));
}

// page-2 colour of a pixel at clock UV cuv. keep: the piece keeps its own picture where page 2 has no
// content (frame artwork); otherwise it shows the background there (hidden icons and bars).
float3 he_watch_page2(float3 base, float2 cuv, bool keep)
{
    float k = he_watch_page2_k();
    if (k <= 0.0)
        return base;
    float3 col = keep ? base : he_watch_page2_bg;
    float4 fig = he_watch_body_figure(cuv);
    if (fig.a > 0.5)
        col = fig.rgb;
    // NLC (7.7): page 2 is the body page only; the radiation number lives on page 1 (he_watch_rad_row)
    return lerp(base, col, k);
}

// NLC (docs/WATCH_DISPLAY_DESIGN.md 7.7): page 1 bottom row = the precise radiation readout. A tile piece shows the
// background with its share of the number (keep = false); the frame keeps its artwork under the glyphs (keep = true).
// Fades out as page 2 comes in (with the body figure; without it the row stays on both pages).
float3 he_watch_rad_row(float3 base, float2 cuv, bool keep)
{
    float k = 1.0 - he_watch_page2_k();
    if (k <= 0.0)
        return base;
    float4 num = he_watch_rad_number(cuv);
    float3 col = keep ? base : he_watch_page2_bg;
    col = lerp(col, num.rgb, num.a);
    return lerp(base, col, k);
}

// a piece with no page-2 content at all (heart, sleep icon): the background on page 2
float3 he_watch_page2_blank(float3 base)
{
    return lerp(base, he_watch_page2_bg, he_watch_body_hide());
}
#ifndef HE_WATCH_NO_LINES // the pieces of the display; not the backlight
#include "nlc_watch_face.h" // the redesigned face (docs/WATCH_DISPLAY_DESIGN.md 8)
#endif
#endif
