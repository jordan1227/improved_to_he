// NLC: a tired blink (docs/PLAYER_FEEDBACK_DESIGN.md 6.3): two soft curved edges from above and below. Not the oval of the psy blink.
// sivol_need_cues.script, listed in system.ltx [shader_params_export].
#ifndef NLC_EYELIDS_H
#define NLC_EYELIDS_H

uniform float4 m_nlc_eyelids; // x closed 0..1

float nlc_eyelids_factor(float2 tc)
{
    float lid = m_nlc_eyelids.x;
    float f = 1.f;
    [branch] if (lid > 0.f)
    {
        float x = (tc.x - 0.5f) * 2.f;
        x *= x;
        float meet = 0.63f - 0.09f * x;
        float w = 0.10f * (1.f - lid) + 0.035f;
        float k = lid * 1.10f;
        float top = lerp(-0.42f + 0.24f * x, meet + 0.02f, k);
        float bot = lerp(1.28f - 0.12f * x, meet - 0.02f, k);
        f = smoothstep(top - w * 0.2f, top + w, tc.y) * (1.f - smoothstep(bot - w, bot + w * 0.2f, tc.y));
        f *= lid > 0.98f ? 0.f : 1.f - 0.35f * lid;
    }
    return f;
}
#endif
