#include "stdafx.h"

// NLC Snezhnaya ( docs/ANOMALY_VISUALS_DESIGN.md 5.12b ): m_nlc_frost: how far the ice reaches, how much of it is there, glass, breath; m_nlc_frost_2: drops, cold tint, kind of visor
// the frost stays while he aims through a 3D scope, only the circle of its lens is left out ( 5.12c )

// the largest 3D lens in his hands: xy its middle on the screen ( 0 .. 1 ), z its radius in screen heights; w 1 = there is one. Before the lens is drawn: that empties the list
void CRenderTarget::nlc_find_lens(R_dsgraph_structure& dsgraph)
{
    m_nlc_lens.set(0.f, 0.f, 0.f, 0.f);
    for (auto& node : dsgraph.mapScopeHUDSorted)
    {
        const R_dsgraph::_MatrixItemS& it = node.second;
        if (!it.pVisual)
            continue;
        const vis_data& v = it.pVisual->getVisData();
        Fvector c_w, c_v, c_n;
        it.Matrix.transform_tiny(c_w, v.sphere.P);
        Device.mView_hud.transform_tiny(c_v, c_w);
        if (c_v.z < 0.01f)
            continue;
        const float r = 0.5f * v.sphere.R * it.Matrix.i.magnitude() * Device.mProject_hud._22 / c_v.z;
        Device.mFullTransform_hud.transform(c_n, c_w);
        if (_valid(r) && _valid(c_n) && r > m_nlc_lens.z)
            m_nlc_lens.set(0.5f + 0.5f * c_n.x, 0.5f - 0.5f * c_n.y, r, 1.f);
    }
}

void CRenderTarget::phase_nlc_frost(CBackend& cmd_list)
{
    static const shared_str key{"m_nlc_frost"}, key2{"m_nlc_frost_2"};
    const Fvector4 frost = shader_exports.get_custom_params(key), frost2 = shader_exports.get_custom_params(key2);
    if (frost.x * frost.y < 0.004f && frost2.y < 0.004f)
        return;

    PIX_EVENT(phase_nlc_frost);
    RenderScreenTriangle(cmd_list, rt_Generic_combine, s_nlc_frost->E[0], [&]() { cmd_list.set_c("nlc_lens", m_nlc_lens); });
    HW.get_context(cmd_list.context_id)->CopyResource(rt_Postprocess_0->pSurface, rt_Generic_combine->pSurface);
}

void CRenderTarget::phase_rain_drops(CBackend& cmd_list)
{
    static float rain_drops_factor = 0.f;
    static u32 steps_finished = 0;

    // Чтобы по команде r2_rain_drops_control off/on эффект перезапускался.
    static bool saved_rain_drops_control = false;
    const bool current_rain_drops_control = !!ps_r2_ls_flags_ext.test(R2FLAGEXT_RAIN_DROPS_CONTROL);
    if (saved_rain_drops_control != current_rain_drops_control)
    {
        saved_rain_drops_control = current_rain_drops_control;

        rain_drops_factor = 0.f;
        steps_finished = 0;
    }

    // NLC: the ice on the mask melts into the same drops, also when the option is off
    static const shared_str melt_key{"m_nlc_frost_2"};
    extern bool Is3dssZoomed;
    const float melt = Is3dssZoomed ? 0.f : std::clamp(shader_exports.get_custom_params(melt_key).x, 0.f, 1.f);
    const bool rain = current_rain_drops_control && ps_r2_ls_flags_ext.test(R2FLAGEXT_RAIN_DROPS);
    if (!rain && melt < 0.004f)
        return;

    // Функция рассчитывает интенсивность эффекта капель на худе. В шейдере нормально рассчитать слишком муторно, проще посчитать здесь и получить в шейдере через c_timers.w
    auto update_rain_drops_factor = [](bool act_on_rain) {
        const float rain_factor = g_pGamePersistent->Environment().CurrentEnv->rain_density;
        if (!fis_zero(rain_factor))
        {
            // В данном варианте настроек - при выходе из укрытия в шторм, капли заработают на полную мощность за 20 секунд. При заходе в укрытие - эффект отключится так же через
            // 20 секунд.
            constexpr u32 change_step = 200; //Интервал в миллисекундах между ступенями изменения rain_drops_factor
            constexpr u32 steps_count = 100; //Кол-во ступеней. Чем меньше интервал - тем больше ступеней должно быть.
            constexpr float step_rain_factor_change = 1.f / float(steps_count);

            static bool saved_rain_flag = act_on_rain;
            if (saved_rain_flag != act_on_rain)
            {
                saved_rain_flag = act_on_rain;
                steps_finished = 0;
            }

            if (steps_finished < (steps_count + 1))
            { // + 1 обязательно из за неровного деления. Иначе эффект при максимальном шторме может не до конца отключаться при входе в укрытие.
                static u32 last_update = Device.dwTimeGlobal;
                if (Device.dwTimeGlobal > (last_update + change_step))
                {
                    last_update = Device.dwTimeGlobal;
                    steps_finished++;
                    if (act_on_rain)
                    { //плавное повышение интенсивности капель.
                        rain_drops_factor += step_rain_factor_change;
                    }
                    else
                    { //плавное понижение интенсивности капель.
                        rain_drops_factor -= step_rain_factor_change;
                    }
                }
            }
            else if (act_on_rain)
            { //Если актор не находится в укрытии - синхронизируем rain_drops_factor с интенсивностью дождя
                rain_drops_factor = std::max(rain_drops_factor, rain_factor);
            }

            rain_drops_factor = std::clamp(rain_drops_factor, 0.f, rain_factor); //Уравниваем, чтобы не было превышения
        }
        else
        {
            steps_finished = 0;
            rain_drops_factor = 0.f;
        }
    };

    const bool actor_in_hideout = IGame_Persistent::IsActorInHideout();

    if (rain)
        update_rain_drops_factor(!actor_in_hideout);

    const float factor = std::max(rain ? rain_drops_factor : 0.f, melt);
    if (fis_zero(factor))
        return;

    PIX_EVENT(phase_rain_drops);

    const Fvector4 params{factor, melt > 0.f ? std::max(ps_r2_rain_drops_intensity, 0.00003f) : ps_r2_rain_drops_intensity, ps_r2_rain_drops_speed, 0.0f};
    RenderScreenTriangle(cmd_list, rt_Generic_combine, s_rain_drops->E[0], [&]() { cmd_list.set_c("rain_drops_params", params); });

    HW.get_context(cmd_list.context_id)->CopyResource(rt_Postprocess_0->pSurface, rt_Generic_combine->pSurface);
}
