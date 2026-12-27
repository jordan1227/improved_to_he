//////////////////////////////////////////////////////////////////////
// HudItem.cpp: класс родитель для всех предметов имеющих
//				собственный HUD (CWeapon, CMissile etc)
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "fl_hook.h"
#include "nlc_gunplay.h"
#include "HudItem.h"
#include "player_hud.h"
#include "../xr_3da/gamemtllib.h"
#include <array>
#include "HUDManager.h"
#include "Weapon.h"
#include "ActorCondition.h"
#include "Missile.h"
#include "../xr_3da/x_ray.h"
#include "../../xr_3da/igame_persistent.h"
#include "Pda.h"
#include "Actor.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "HudSound.h" // NLC flytrap: field factor follow
#include "nlc_gait.h" // NLC pass 3: weapon bob and moving clips on the gait clock
#include "../Include/xrRender/KinematicsAnimated.h"
#include "../Include/xrRender/animation_blend.h"

ENGINE_API extern float psHUD_FOV_def;

CHudItem::CHudItem()
{
    m_huditem_flags.zero();
    m_animation_slot = u32(-1);

    EnableHudInertion(TRUE);
    AllowHudInertion(TRUE);
    m_bobbing = std::make_unique<CWeaponBobbing>(this);
    m_current_motion_def = nullptr;
}

DLL_Pure* CHudItem::_construct()
{
    m_object = smart_cast<CPhysicItem*>(this);
    VERIFY(m_object);

    m_item = smart_cast<CInventoryItem*>(this);
    VERIFY(m_item);

    return (m_object);
}

void CHudItem::Load(LPCSTR section)
{
    world_sect = section;

    //загрузить hud, если он нужен
    if (pSettings->line_exist(section, "hud"))
    {
        hud_sect = pSettings->r_string(section, "hud");

        if (pSettings->line_exist(hud_sect, "allow_inertion"))
            EnableHudInertion(pSettings->r_bool(hud_sect, "allow_inertion"));

        if (pSettings->line_exist(hud_sect, "allow_bobbing"))
            allow_bobbing = pSettings->r_bool(hud_sect, "allow_bobbing");

        if (pSettings->line_exist(hud_sect, "allow_drum_anims"))
            allow_drum_anims = pSettings->r_bool(hud_sect, "allow_drum_anims");
        if (pSettings->line_exist(hud_sect, "use_alt_aim_zoom"))
            m_bUseAltAimZoom = pSettings->r_bool(hud_sect, "use_alt_aim_zoom");
    }

    m_animation_slot = pSettings->r_u32(section, "animation_slot");

    m_nearwall_on = READ_IF_EXISTS(pSettings, r_bool, section, "nearwall_on", IS_OGSR_GA ? true : READ_IF_EXISTS(pSettings, r_bool, "features", "default_nearwall_on", true));
    //AimAlt = READ_IF_EXISTS(pSettings, r_bool, section, "use_alt_aim_hud", false);

    if (m_nearwall_on)
    {
        // Координаты офсетов для сдвига худа нашел в интернетах :)
        static std::array<std::tuple<float, float, Fvector, Fvector, float, float>, _CollisionWeaponTypesCount_> CollisionParamsBase{{
            // Min, Max dist, offset, rotate, HudFov, HudFov Aim
            {0.25f, 0.95f, {-0.0615f, -0.4380f, 0.1235f}, {-0.9219f, -0.0972f, 0.2525f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // Общие для всех оружий
            {0.25f, 0.70f, {-0.1000f, -0.5537f, 0.0350f}, {-1.0630f, 0.1751f, -0.0600f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.20f : 0.10f}, // Пистолеты
            {0.30f, 1.30f, {-0.0615f, -0.4380f, 0.1235f}, {-0.9219f, -0.0972f, 0.2525f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // СВД и прочие длинные снайперки
            {0.35f, 1.85f, {-0.0399f, 0.0929f, -0.0589f}, {0.3908f, 0.0488f, -0.0193f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // РПГ
            {0.25f, 0.80f, {0.0015f, -0.5655f, 0.1240f}, {-1.0319f, 0.0678f, 0.0700f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // РГ-6
            {0.25f, 0.80f, {-0.0406f, -0.4191f, 0.1718f}, {-0.8981f, -0.1101f, 0.4420f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // Гроза
            {0.25f, 0.80f, {-0.0335f, -0.4618f, 0.1098f}, {-0.9119f, -0.0973f, 0.4143f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // ФН2000
            {0.25f, 0.60f, {-0.0650f, -0.5170f, 0.0465f}, {-1.0405f, 0.1051f, -0.0350f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // БМ-16
            {0.30f, 0.50f, {-0.0025f, -0.4045f, -0.1415f}, {-0.7900f, 0.0100f, 0.f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // Болт
            {0.25f, 0.65f, {0.0120f, -0.4780f, -0.1150f}, {-0.6250f, -0.0725f, -0.1950f}, 0.5f, 1.f}, //Детектор
            {0.30f, 0.50f, {-0.0025f, -0.4045f, -0.1415f}, {-0.7900f, 0.0100f, 0.f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.25f : 0.15f}, // Нож, гранаты и прочее
            {0.25f, 0.70f, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}, IS_OGSR_GA ? 0.5f : 0.25f, IS_OGSR_GA ? 0.40f : 0.30f}, // Бинокль
        }};
        const size_t type = GetWeaponTypeForCollision();
        const auto& CollisionParams = CollisionParamsBase.at(type);

        // Параметры изменения коллизии когда игрок стоит вплотную к стене
        m_nearwall_hud_offset_speed = READ_IF_EXISTS(pSettings, r_float, section, "nearwall_hud_offset_speed", 0.1f); // Скорость поднятия\опускания ствола
        m_nearwall_dist_min = READ_IF_EXISTS(pSettings, r_float, section, "nearwall_dist_min", std::get<0>(CollisionParams)); //Максимальное расстояние, на которое камера ГГ может упереться к стене
        m_nearwall_dist_max = READ_IF_EXISTS(pSettings, r_float, section, "nearwall_dist_max", std::get<1>(CollisionParams)); //Расстояние, ближе которого начинаем поднимать ствол
        m_nearwall_target_hud_offset = READ_IF_EXISTS(pSettings, r_fvector3, section, "nearwall_target_hud_offset", std::get<2>(CollisionParams)); //Максимальный оффсет худа
        m_nearwall_target_hud_rotate = READ_IF_EXISTS(pSettings, r_fvector3, section, "nearwall_target_hud_rotate", std::get<3>(CollisionParams)); //Максимальный поворот худа
        m_nearwall_target_hud_fov = READ_IF_EXISTS(pSettings, r_float, section, "nearwall_target_hud_fov", std::get<4>(CollisionParams));
        m_nearwall_target_aim_hud_fov = READ_IF_EXISTS(pSettings, r_float, section, "nearwall_target_aim_hud_fov", std::get<5>(CollisionParams));
        m_nearwall_speed_mod = READ_IF_EXISTS(pSettings, r_float, section, "nearwall_speed_mod", 10.f);
    }

    //if (pSettings->line_exist(hud_sect, "hud_fov"))
    //    m_base_fov = READ_IF_EXISTS(pSettings, r_float, hud_sect, "hud_fov", 0.0f);
    //else
        m_base_fov = READ_IF_EXISTS(pSettings, r_float, section, "hud_fov", 0.0f);

    m_nearwall_last_hud_fov = m_base_fov > 0.0f ? m_base_fov : psHUD_FOV_def;

    ////////////////////////////////////////////
    m_strafe_offset[0][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "strafe_hud_offset_pos", (Fvector{0.025f, 0.f, 0.f}));
    m_strafe_offset[1][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "strafe_hud_offset_rot", (Fvector{0.f, 0.f, 5.5f}));

    m_strafe_offset[0][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "strafe_aim_hud_offset_pos", (Fvector{0.f, 0.f, 0.f}));
    m_strafe_offset[1][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "strafe_aim_hud_offset_rot", (Fvector{0.f, 0.f, 3.5f}));

    m_strafe_offset[2][0].set(READ_IF_EXISTS(pSettings, r_bool, section, "strafe_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "strafe_transition_time", 0.25f), 0.f);
    m_strafe_offset[2][1].set(READ_IF_EXISTS(pSettings, r_bool, section, "strafe_aim_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "strafe_aim_transition_time", 0.15f), 0.f);

    ////////////////////////////////////////////
    ////////////////////////////////////////////
    m_lookout_offset[0][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "lookout_hud_offset_pos", (Fvector{0.045f, 0.f, 0.f}));
    m_lookout_offset[1][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "lookout_hud_offset_rot", (Fvector{0.f, 0.f, 10.f}));

    m_lookout_offset[0][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "lookout_aim_hud_offset_pos", (Fvector{0.f, 0.f, 0.f}));
    m_lookout_offset[1][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "lookout_aim_hud_offset_rot", (Fvector{0.f, 0.f, 15.f}));

    m_lookout_offset[2][0].set(READ_IF_EXISTS(pSettings, r_bool, section, "lookout_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "lookout_transition_time", 0.25f), 0.f);
    m_lookout_offset[2][1].set(READ_IF_EXISTS(pSettings, r_bool, section, "lookout_aim_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "lookout_aim_transition_time", 0.15f), 0.f);
    ////////////////////////////////////////////
    ////////////////////////////////////////////
    m_jump_offset[0][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "jump_hud_offset_pos", (Fvector{0.f, 0.05f, 0.03f}));
    m_jump_offset[1][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "jump_hud_offset_rot", (Fvector{0.f, -10.f, -10.f}));

    m_jump_offset[0][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "jump_aim_hud_offset_pos", (Fvector{0.f, 0.03f, 0.01f}));
    m_jump_offset[1][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "jump_aim_hud_offset_rot", (Fvector{0.f, 2.5f, -3.f}));

    m_jump_offset[2][0].set(READ_IF_EXISTS(pSettings, r_bool, section, "jump_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "jump_transition_time", 0.35f), 0.f);
    m_jump_offset[2][1].set(READ_IF_EXISTS(pSettings, r_bool, section, "jump_aim_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "jump_aim_transition_time", 0.4f), 0.f);
    ////////////////////////////////////////////
    ////////////////////////////////////////////
    m_fall_offset[0][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "fall_hud_offset_pos", (Fvector{0.f, -0.05f, 0.06f}));
    m_fall_offset[1][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "fall_hud_offset_rot", (Fvector{0.f, 5.f, 0.f}));

    m_fall_offset[0][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "fall_aim_hud_offset_pos", (Fvector{0.f, 0.03f, -0.01f}));
    m_fall_offset[1][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "fall_aim_hud_offset_rot", (Fvector{0.f, -2.5f, 3.f}));
    ////////////////////////////////////////////
    ////////////////////////////////////////////
    m_landing_offset[0][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_hud_offset_pos", (Fvector{0.f, -0.2f, 0.03f}));
    m_landing_offset[1][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_hud_offset_rot", (Fvector{0.f, -5.f, 10.f}));

    m_landing_offset[0][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_aim_hud_offset_pos", (Fvector{0.f, -0.1f, 0.02f}));
    m_landing_offset[1][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_aim_hud_offset_rot", (Fvector{0.f, -2.5f, 5.f}));

    // NLC: gunplay feel springs (nlc_gunplay.h, docs/GUNPLAY_FEEL_DESIGN.md). hud_motion_freq = 0 restores the lerps above.
    m_nlc_motion_freq = READ_IF_EXISTS(pSettings, r_float, section, "hud_motion_freq", 9.35f); // 11 x 0.85 after the 2026-10-22 test
    m_nlc_motion_damping = READ_IF_EXISTS(pSettings, r_float, section, "hud_motion_damping", 0.8f);
    m_nlc_landing_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_landing_k", 1.f);
    m_nlc_landing_shape[0][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_spring_hud_offset_pos", (Fvector{0.f, -0.045f, 0.008f}));
    m_nlc_landing_shape[1][0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_spring_hud_offset_rot", (Fvector{0.f, -1.6f, 2.5f}));
    m_nlc_landing_shape[0][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_spring_aim_hud_offset_pos", (Fvector{0.f, -0.012f, 0.004f}));
    m_nlc_landing_shape[1][1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "landing_spring_aim_hud_offset_rot", (Fvector{0.f, -0.6f, 0.8f}));
    m_nlc_rot_inertia_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_rot_inertia_k", 0.016f);
    m_nlc_rot_inertia_freq = READ_IF_EXISTS(pSettings, r_float, section, "hud_rot_inertia_freq", 11.f);
    m_nlc_rot_inertia_aim_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_rot_inertia_aim_k", 0.2f);
    m_nlc_rot_inertia_roll = READ_IF_EXISTS(pSettings, r_float, section, "hud_rot_inertia_roll", 0.5f);
    m_nlc_move_inertia_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_move_inertia_k", 0.010f);
    m_nlc_move_inertia_freq = READ_IF_EXISTS(pSettings, r_float, section, "hud_move_inertia_freq", 9.f);
    m_nlc_move_inertia_aim_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_move_inertia_aim_k", 0.35f);
    m_nlc_crouch_kick_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_crouch_kick_k", 1.f);
    m_nlc_clip_speed_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_clip_speed_k", 1.f);
    // NLC: one show / hide speed for the whole item ( next to the per-motion anm_*_speed_k of the hud section ); unlike those
    // it also drives the show / hide sound timing and pitch ( HUD_SOUND::PlaySound )
    m_nlc_draw_speed_k = READ_IF_EXISTS(pSettings, r_float, section, "draw_speed_k", 1.f);
    if (hud_sect.size() && pSettings->section_exist(hud_sect))
        m_nlc_draw_speed_k = READ_IF_EXISTS(pSettings, r_float, hud_sect, "draw_speed_k", m_nlc_draw_speed_k);
    clamp(m_nlc_draw_speed_k, 0.3f, 3.f);
    m_nlc_rot_inertia_pivot_z = READ_IF_EXISTS(pSettings, r_float, section, "hud_rot_inertia_pivot_z", 0.22f);
    m_nlc_rot_inertia_shift = READ_IF_EXISTS(pSettings, r_float, section, "hud_rot_inertia_shift", 0.15f);
    m_nlc_ads_damping = READ_IF_EXISTS(pSettings, r_float, section, "hud_ads_damping", 0.74f);
    m_nlc_lookup_k = READ_IF_EXISTS(pSettings, r_float, section, "hud_lookup_k", 1.f);
    m_nlc_lookup_offset[0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "lookup_hud_offset_pos", (Fvector{0.f, -0.035f, -0.01f}));
    m_nlc_lookup_offset[1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "lookup_hud_offset_rot", (Fvector{0.f, 0.f, 0.f}));
    ////////////////////////////////////////////
    ////////////////////////////////////////////
    m_move_offset[0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "stay_hud_offset_pos", (Fvector{0.f, -0.03f, 0.f}));
    m_move_offset[1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "stay_hud_offset_rot", (Fvector{0.f, 0.5f, -3.f}));
    m_move_offset[2].set(READ_IF_EXISTS(pSettings, r_bool, section, "move_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "move_transition_time", 0.25f), 0.f);
    ////////////////////////////////////////////
    ////////////////////////////////////////////
    m_walk_offset[0] = READ_IF_EXISTS(pSettings, r_fvector3, section, "walk_hud_offset_pos", (Fvector{-0.02f, -0.02f, -0.03f}));
    m_walk_offset[1] = READ_IF_EXISTS(pSettings, r_fvector3, section, "walk_hud_offset_rot", (Fvector{0.f, 0.05f, -1.f}));
    m_walk_offset[2].set(READ_IF_EXISTS(pSettings, r_bool, section, "walk_enabled", true), READ_IF_EXISTS(pSettings, r_float, section, "walk_transition_time", 0.25f), 0.f);

    //Загрузка параметров инерции --#SM+# Begin--
    constexpr float PITCH_OFFSET_R = 0.0f; // Насколько сильно ствол смещается вбок (влево) при вертикальных поворотах камеры
    constexpr float PITCH_OFFSET_N = 0.0f; // Насколько сильно ствол поднимается\опускается при вертикальных поворотах камеры
    constexpr float PITCH_OFFSET_D = 0.02f; // Насколько сильно ствол приближается\отдаляется при вертикальных поворотах камеры
    constexpr float PITCH_LOW_LIMIT = -PI; // Минимальное значение pitch при использовании совместно с PITCH_OFFSET_N
    constexpr float ORIGIN_OFFSET = -0.03f; // Фактор влияния инерции на положение ствола (чем меньше, тем масштабней инерция)
    constexpr float ORIGIN_OFFSET_AIM = -0.02f; // (Для прицеливания)
    constexpr float TENDTO_SPEED = 5.f; // Скорость нормализации положения ствола
    constexpr float TENDTO_SPEED_AIM = 10.f; // (Для прицеливания)

    inertion_data.m_pitch_offset_r = READ_IF_EXISTS(pSettings, r_float, hud_sect, "pitch_offset_right", PITCH_OFFSET_R);
    inertion_data.m_pitch_offset_n = READ_IF_EXISTS(pSettings, r_float, hud_sect, "pitch_offset_up", PITCH_OFFSET_N);
    inertion_data.m_pitch_offset_d = READ_IF_EXISTS(pSettings, r_float, hud_sect, "pitch_offset_forward", PITCH_OFFSET_D);
    inertion_data.m_pitch_low_limit = READ_IF_EXISTS(pSettings, r_float, hud_sect, "pitch_offset_up_low_limit", PITCH_LOW_LIMIT);

    inertion_data.m_origin_offset = READ_IF_EXISTS(pSettings, r_float, hud_sect, "inertion_origin_offset", ORIGIN_OFFSET);
    inertion_data.m_origin_offset_aim = READ_IF_EXISTS(pSettings, r_float, hud_sect, "inertion_zoom_origin_offset", ORIGIN_OFFSET_AIM);
    inertion_data.m_tendto_speed = READ_IF_EXISTS(pSettings, r_float, hud_sect, "inertion_tendto_speed", TENDTO_SPEED);
    inertion_data.m_tendto_speed_aim = READ_IF_EXISTS(pSettings, r_float, hud_sect, "inertion_zoom_tendto_speed", TENDTO_SPEED_AIM);
    //--#SM+# End--
}

void CHudItem::PlaySound(HUD_SOUND& hud_snd, const Fvector& position, bool overlap)
{
    // NLC: the actor's show / hide sounds follow this item's draw speed ( timing in full, pitch clamped in HUD_SOUND::PlaySound )
    hud_snd.m_nlc_item_k = (hud_snd.m_nlc_speed_kind == NLC_SPEED_DRAW && object().H_Parent() == Actor()) ? nlc_draw_k() : 1.f;
    HUD_SOUND::PlaySound(hud_snd, position, object().H_Root(), !!GetHUDmode(), false, overlap);
    if (hud_snd.m_nlc_speed_kind != NLC_SPEED_NONE && !overlap)
        m_nlc_motion_snd = &hud_snd; // NLC flytrap: its pitch follows a field factor change (nlc_follow_field_factor)
}

// NLC flytrap (docs/ANOMALY_DESIGN.md 22, 25): the field factor is applied when a motion starts (clip speed, end time, sound
// pitch); walking out of (or into) a Flytrap mid-motion rescales what is already running. The hands are rescaled once per
// frame by player_hud::nlc_follow_field_factor; here only this item's own model, end time, marks and sound.
void CHudItem::nlc_follow_field_factor()
{
    if (object().H_Parent() != Actor() || m_nlc_field_k_start <= 0.f)
        return;
    const float cur = nlc_hud_speed_k(NLC_SPEED_FIELD);
    const float cur_shot = nlc_field_k(true);
    const bool same = _abs(cur - m_nlc_field_k_start) < 0.005f * m_nlc_field_k_start, same_shot = _abs(cur_shot - m_nlc_time_k_start) < 0.005f * m_nlc_time_k_start;
    if (same && same_shot)
        return;
    const float ratio = nlc_shot_runs() ? cur_shot / m_nlc_time_k_start : cur / m_nlc_field_k_start;
    m_nlc_field_k_start = cur;
    m_nlc_time_k_start = cur_shot;

    // the item model's idle loops carry the factor too (anim_play), so it follows whether a motion runs or not
    if (HudItemData() && HudItemData()->m_model)
        nlc_scale_running_blends(HudItemData()->m_model->dcast_PKinematicsAnimated(), ratio);

    if (!m_bStopAtEndAnimIsRunning)
        return;
    m_nlc_mark_k *= ratio;
    const u32 now = Device.dwTimeGlobal;
    if (m_dwMotionEndTm > now)
        m_dwMotionEndTm = now + iFloor(float(m_dwMotionEndTm - now) / ratio);

    if (m_nlc_motion_snd && m_nlc_motion_snd->m_activeSnd && m_nlc_motion_snd->m_activeSnd->snd._feedback())
        m_nlc_motion_snd->m_activeSnd->snd.set_frequency(m_nlc_motion_snd->m_activeSnd->freq * nlc_hud_speed_k(m_nlc_motion_snd->m_nlc_speed_kind) * cur
                                                          * HUD_SOUND::nlc_item_pitch_k(m_nlc_motion_snd->m_nlc_item_k));
}

void CHudItem::net_Destroy() { m_dwStateTime = 0; }

BOOL CHudItem::net_Spawn(CSE_Abstract* DC) { return TRUE; }

void CHudItem::renderable_Render(u32 context_id, IRenderable* root)
{
    UpdateXForm();

    const bool _hud_render = root && root->renderable_HUD() && GetHUDmode();
    if (_hud_render && !IsHidden())
        return;

    if (!object().H_Parent() || (!_hud_render && !IsHidden()))
    {
        on_renderable_Render(context_id, root);
    }
    else if (object().H_Parent())
    {
        const CInventoryOwner* owner = smart_cast<CInventoryOwner*>(object().H_Parent());
        VERIFY(owner);
        const CInventoryItem* self = smart_cast<CInventoryItem*>(this);
        if (owner->attached(self))
            on_renderable_Render(context_id, root);
    }
}

bool CHudItem::Action(s32 cmd, u32 flags) { return false; }

void CHudItem::SwitchState(u32 S)
{
    SetNextState(S); // Very-very important line of code!!! :)

    if (object().Local() && !object().getDestroy())
    {
        // !!! Just single entry for given state !!!
        NET_Packet P;
        object().u_EventGen(P, GE_WPN_STATE_CHANGE, object().ID());
        P.w_u8(u8(S));
        object().u_EventSend(P);
    }
}

void CHudItem::OnEvent(NET_Packet& P, u16 type)
{
    switch (type)
    {
    case GE_WPN_STATE_CHANGE: {
        u8 S;
        P.r_u8(S);
        OnStateSwitch(u32(S), GetState());
    }
    break;
    }
}

void CHudItem::OnStateSwitch(u32 S, u32 oldState)
{
    m_dwStateTime = 0;
    SetState(S);
    if (object().Remote())
        SetNextState(S);

    if (S == eHidden)
    {
        m_nearwall_last_hud_fov = m_base_fov > 0.0f ? m_base_fov : psHUD_FOV_def;
        SprintType = false;
    }
    else if (S == eSprintStart)
        PlayAnimSprintStart();
    else if (S == eSprintEnd)
        PlayAnimSprintEnd();
    else if (S != eIdle)
        SprintType = false;

    g_player_hud->updateMovementLayerState();
}

bool CHudItem::Activate(bool now)
{
    Show(now);
    OnActiveItem();
    return true;
}

void CHudItem::Deactivate(bool now)
{
    Hide(now);
    OnHiddenItem();
}

void CHudItem::UpdateCL()
{
    m_dwStateTime += Device.dwTimeDelta;
    nlc_follow_field_factor(); // NLC flytrap

    if (m_current_motion_def)
    {
        if (m_bStopAtEndAnimIsRunning)
        {
            const xr_vector<motion_marks>& marks = m_current_motion_def->marks;
            if (!marks.empty())
            {
                // NLC: clip time (real time x the reload / draw / field factor the clip plays at), not real time: a slowed
                // reload refilled the magazine before the hand brought it (docs/ANOMALY_DESIGN.md 23)
                float motion_prev_time = m_nlc_mark_time;
                m_nlc_mark_time += float(Device.dwTimeGlobal - m_dwMotionCurrTm) / 1000.0f * m_nlc_mark_k;
                float motion_curr_time = m_nlc_mark_time;

                xr_vector<motion_marks>::const_iterator it = marks.begin();
                xr_vector<motion_marks>::const_iterator it_e = marks.end();
                for (; it != it_e; ++it)
                {
                    const motion_marks& M = (*it);
                    if (M.is_empty())
                        continue;

                    const motion_marks::interval* Iprev = M.pick_mark(motion_prev_time);
                    const motion_marks::interval* Icurr = M.pick_mark(motion_curr_time);
                    if (Iprev == nullptr && Icurr != nullptr /* || M.is_mark_between(motion_prev_time, motion_curr_time)*/)
                    {
                        OnMotionMark(m_startedMotionState, M);
                    }
                }
            }

            m_dwMotionCurrTm = Device.dwTimeGlobal;
            if (m_dwMotionCurrTm > m_dwMotionEndTm)
            {
                m_current_motion_def = nullptr;
                m_dwMotionStartTm = 0;
                m_dwMotionEndTm = 0;
                m_dwMotionCurrTm = 0;
                m_bStopAtEndAnimIsRunning = false;
                OnAnimationEnd(m_startedMotionState);
            }
        }
    }

    // NLC: with g_weapon_bobbing_ads_only, bob only while aiming so the regular walk/run HUD animations
    // (disabled while bobbing is allowed, see AnmIdleMovingAllowed) keep playing when not aiming.
    const bool bobbing_ads_ok = !psActorFlags.test(AF_WEAPON_BOBBING_ADS_ONLY) || (g_actor && g_actor->IsZoomAimingMode());
    const bool bobbing_was_allowed = HudBobbingAllowed();
    AllowHudBobbing((psActorFlags.test(AF_WEAPON_BOBBING) && allow_bobbing && bobbing_ads_ok) || (g_actor && g_actor->PsyAuraAffect));

    // NLC: leaving ADS picks the idle animation (OnZoomOut) while bobbing is still allowed, so a moving actor
    // got plain idle and nothing re-selected it until the movement changed. Re-select once bobbing stops.
    if (bobbing_was_allowed && !HudBobbingAllowed() && GetState() == eIdle && !m_bStopAtEndAnimIsRunning)
    {
        if (const auto* pActor = smart_cast<CActor*>(object().H_Parent()); pActor && (pActor->get_state() & mcAnyMove))
        {
            PlayAnimIdle();
            ResetSubStateTime();
        }
    }

    // NLC pass 3 (docs/GAIT_CLOCK_DESIGN.md 12.2 B): keys held but the body stopped (a wall) or moving again: re-select
    // the idle / moving clip once the gait state has held for 250 ms (a bump does not flip clips)
    {
        const bool mv = nlc_gait::hud_moving();
        if (mv == m_nlc_hud_moving)
            m_nlc_hud_moving_ms = 0.f;
        else if ((m_nlc_hud_moving_ms += Device.fTimeDelta * 1000.f) >= 250.f)
        {
            m_nlc_hud_moving = mv;
            m_nlc_hud_moving_ms = 0.f;
            const auto* pActor = smart_cast<CActor*>(object().H_Parent());
            // pass 4 (13.8): sprinting too: TryPlayAnimIdle plays the sprint end clip when blocked, the start clip when free
            const bool sprinting = (pActor && (pActor->get_state() & mcSprint)) || SprintType;
            if (pActor && pActor == Actor() && (pActor->get_state() & mcAnyMove) && GetState() == eIdle && !m_bStopAtEndAnimIsRunning &&
                (sprinting || AnmIdleMovingAllowed()) && (!IsZoomed() || !smart_cast<CWeapon*>(this)))
            {
                PlayAnimIdle();
                ResetSubStateTime();
            }
        }
    }

    TimeLockAnimation();
}

bool CHudItem::nlc_is_move_loop() const
{
    if (!m_current_motion.size() || m_bStopAtEndAnimIsRunning)
        return false;
    LPCSTR n = m_current_motion.c_str();
    const bool move = strstr(n, "idle_moving") || strstr(n, "idle_sprint");
    return move && !strstr(n, "_start") && !strstr(n, "_end");
}

void CHudItem::OnH_A_Chield() {}

void CHudItem::OnH_B_Chield()
{
    StopCurrentAnimWithoutCallback();

    m_nearwall_last_hud_fov = m_base_fov > 0.0f ? m_base_fov : psHUD_FOV_def;
}

void CHudItem::OnH_B_Independent(bool just_before_destroy)
{
    StopHUDSounds();
    UpdateXForm();

    m_nearwall_last_hud_fov = m_base_fov > 0.0f ? m_base_fov : psHUD_FOV_def;
}

void CHudItem::OnH_A_Independent()
{
    if (HudItemData())
        g_player_hud->detach_item(this);
    StopCurrentAnimWithoutCallback();
}

void CHudItem::on_b_hud_detach() {}

void CHudItem::on_a_hud_attach()
{
    if (m_current_motion_def)
    {
        PlayHUDMotion_noCB(m_current_motion, false);
#ifdef DEBUG
        //		Msg("continue playing [%s][%d]",m_current_motion.c_str(), Device.dwFrame);
#endif // #ifdef DEBUG
    }
    else
    {
#ifdef DEBUG
        //		Msg("no active motion");
#endif // #ifdef DEBUG
    }
}

u32 CHudItem::PlayHUDMotion(const char* M, const bool bMixIn, const u32 state, const bool randomAnim, float speed)
{
    if (fl_hook::knife_combo_applicable(this))
        return fl_hook::knife_play_motion(this, M, bMixIn, state, randomAnim, speed);
    return PlayHUDMotion_base(M, bMixIn, state, randomAnim, speed);
}

u32 CHudItem::PlayHUDMotion_base(const char* M, const bool bMixIn, const u32 state, const bool randomAnim, float speed)
{
    auto Wpn = g_player_hud->attached_item(0);
    auto Det = g_player_hud->attached_item(1);

    if (Det && Det->m_parent_hud_item != this && Wpn && Wpn->m_parent_hud_item == this && (smart_cast<CWeapon*>(this) || smart_cast<CMissile*>(this)) &&
        Det->m_parent_hud_item->GetState() == eIdle)
    {
        if (strstr(M, "anm_") && !strstr(M, "idle"))
        { 
            //с айдловыми анимациями слишком много багов
            string128 det_anm_name;
            xr_strconcat(det_anm_name, "anm_lefthand_", Det->m_parent_hud_item->world_sect.c_str(), "_wpn_", M + 4);
            if (Det->m_parent_hud_item->AnimationExist(det_anm_name))
                Det->m_parent_hud_item->PlayHUDMotion(det_anm_name, true, Det->m_parent_hud_item->GetState());
        }
    }

    // Msg("~~[%s] Playing motion [%s] for [%s]", __FUNCTION__, M.c_str(), HudSection().c_str());
    u32 anim_time = PlayHUDMotion_noCB(M, bMixIn, randomAnim, speed);
    if (anim_time > 0)
    {
        m_bStopAtEndAnimIsRunning = true;
        m_dwMotionStartTm = Device.dwTimeGlobal;
        m_dwMotionCurrTm = m_dwMotionStartTm;
        m_dwMotionEndTm = m_dwMotionStartTm + anim_time;
        m_startedMotionState = state;
        m_nlc_field_k_start = object().H_Parent() == Actor() ? nlc_hud_speed_k(NLC_SPEED_FIELD) : 1.f; // NLC flytrap
        m_nlc_time_k_start = object().H_Parent() == Actor() ? nlc_field_k(true) : 1.f;
        m_nlc_shot = nlc_shot_motion(M);
        // NLC (docs/ANOMALY_DESIGN.md 23): motion marks (reload refill, visible rounds) follow the clip, not real time
        m_nlc_mark_time = 0.f;
        m_nlc_mark_k = nlc_actor_motion_speed_k(this, M);
    }
    else
        m_bStopAtEndAnimIsRunning = false;

    return anim_time;
}

u32 CHudItem::PlayHUDMotion(std::initializer_list<const char*> Ms, const bool bMixIn, const u32 state, const bool randomAnim, float speed)
{
    for (const auto* M : Ms)
        if (AnimationExist(M))
            return PlayHUDMotion(M, bMixIn, state, randomAnim, speed);
    /*
    xr_string dbg_anim_name;
    for (const auto* M : Ms) {
        dbg_anim_name += M;
        dbg_anim_name += ", ";
    }
    Msg("~~[%s] Motions [%s] not found for [%s]", __FUNCTION__, dbg_anim_name.c_str(), HudSection().c_str());
    */
    return 0;
}

u32 CHudItem::PlayHUDMotion_noCB(const shared_str& motion_name, const bool bMixIn, const bool randomAnim, float speed)
{
    m_current_motion = motion_name;
    ++m_nlc_motion_serial; // NLC pass 3: a new motion starts at its authored speed (player_hud::nlc_follow_gait)

    if (HudItemData())
    {
        return HudItemData()->anim_play(motion_name, bMixIn, m_current_motion_def, randomAnim, speed);
    }
    else
    {
        const u32 length = g_player_hud->motion_length(motion_name, HudSection(), m_current_motion_def, speed);
        // NLC: no HUD model (third-person view): reload / draw states keep the handling speed factors too
        return iFloor(length / nlc_actor_motion_speed_k(this, motion_name.c_str()));
    }
}

void CHudItem::StopCurrentAnimWithoutCallback()
{
    m_dwMotionStartTm = 0;
    m_dwMotionEndTm = 0;
    m_dwMotionCurrTm = 0;
    m_bStopAtEndAnimIsRunning = false;
    m_current_motion_def = nullptr;
    m_dwStateTime = 0;
}

BOOL CHudItem::GetHUDmode()
{
    if (object().H_Parent())
    {
        CActor* A = smart_cast<CActor*>(object().H_Parent());
        return (A && A->HUDview() && HudItemData());
    }
    else
        return FALSE;
}

void CHudItem::PlayBlendAnm(LPCSTR name, float speed, float power, bool stop_old)
{
    u8 part = (object().cast_weapon()->IsZoomed() ? 2 : (g_player_hud->attached_item(1) ? 0 : 2));

    if (stop_old)
        g_player_hud->StopBlendAnm(name, true);
    g_player_hud->PlayBlendAnm(name, part, speed, power, false);
}

void CHudItem::PlayAnimIdle()
{
    if (TryPlayAnimIdle())
        return;

    auto wpn = smart_cast<CWeapon*>(this);
    PlayHUDMotion({(wpn && wpn->IsMisfire()) ?
                       "anm_idle_jammed" :
                       ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "anm_idle_empty" : "nullptr"),
                   "anim_idle", "anm_idle"},
                  true, GetState());
}

void CHudItem::PlayAnimSprintStart()
{
    auto wpn = smart_cast<CWeapon*>(this);
    string128 guns_sprint_start_anm;
    xr_strconcat(guns_sprint_start_anm, "anm_idle_sprint_start",
                 (wpn && wpn->IsMisfire()) ?
                     "_jammed" :
                     ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "_empty" : ""),
                 (wpn && wpn->IsGrenadeLauncherAttached()) ? (wpn && wpn->IsGrenadeMode() ? "_g" : "_w_gl") : "");
    if (AnimationExist(guns_sprint_start_anm))
        PlayHUDMotion(guns_sprint_start_anm, true, GetState());
    else
    {
        SprintType = true;
        SwitchState(eIdle);
    }
}

void CHudItem::PlayAnimSprintEnd()
{
    auto wpn = smart_cast<CWeapon*>(this);
    string128 guns_sprint_end_anm;
    xr_strconcat(guns_sprint_end_anm, "anm_idle_sprint_end",
                 (wpn && wpn->IsMisfire()) ?
                     "_jammed" :
                     ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "_empty" : ""),
                 (wpn && wpn->IsGrenadeLauncherAttached()) ? (wpn && wpn->IsGrenadeMode() ? "_g" : "_w_gl") : "");
    if (AnimationExist(guns_sprint_end_anm))
        PlayHUDMotion(guns_sprint_end_anm, true, GetState());
    else
    {
        SprintType = false;
        SwitchState(eIdle);
    }
}

bool CHudItem::TryPlayAnimIdle()
{
    if (!IsZoomed() || !smart_cast<CWeapon*>(this))
    {
        if (auto pActor = smart_cast<CActor*>(object().H_Parent()))
        {
            const u32 State = pActor->get_state();
            // NLC pass 4 (GAIT_CLOCK_DESIGN 13.8): sprint keys against a wall end the sprint clip like a release
            // (blocked only once the 250 ms debounced state agrees, so a reload end or draw at a wall does not flip clips)
            if ((State & mcSprint) && (nlc_gait::hud_moving() || m_nlc_hud_moving))
            {
                if (!SprintType)
                {
                    SwitchState(eSprintStart);
                    return true;
                }
                PlayAnimIdleSprint();
                return true;
            }
            else if (SprintType)
            {
                SwitchState(eSprintEnd);
                return true;
            }
            else if ((State & mcAnyMove) && AnmIdleMovingAllowed() && nlc_gait::hud_moving()) // NLC pass 3: not against a wall
            {
                if (!(State & mcCrouch))
                {
                    if (State & mcAccel) //Ходьба медленная (SHIFT)
                        PlayAnimIdleMovingSlow();
                    else
                        PlayAnimIdleMoving();
                    return true;
                }
                else if (State & mcAccel) //Ходьба в присяде (CTRL+SHIFT)
                {
                    PlayAnimIdleMovingCrouchSlow();
                    return true;
                }
                else
                {
                    PlayAnimIdleMovingCrouch();
                    return true;
                }
            }
        }
    }
    return false;
}

/*void CHudItem::PlayAnimBore()
{
    PlayHUDMotion({ "anim_idle", "anm_bore" }, true, GetState());
}*/

bool CHudItem::AddSuffixName(shared_str& anim, LPCSTR suffix, LPCSTR suffix2) const
{
    string128 new_name{};
    xr_strconcat(new_name, anim.c_str(), suffix, suffix2);
    if (!AnimationExist(new_name))
        return false;
    anim = new_name;
    return true;
}

bool CHudItem::AnimationExist(const char* anim_name) const
{
    if (HudItemData())
    {
        string256 anim_name_r;
        bool is_16x9 = UI()->is_widescreen();
        u16 attach_place_idx = HudItemData()->m_attach_place_idx;
        xr_sprintf(anim_name_r, "%s%s", anim_name, (attach_place_idx == 1 && is_16x9) ? "_16x9" : "");
        player_hud_motion* anm = HudItemData()->find_motion(anim_name_r);
        if (anm)
            return true;
    }
    else // Third person
    {
        const CMotionDef* temp_motion_def;
        if (g_player_hud->motion_length(anim_name, HudSection(), temp_motion_def) > 100)
            return true;
    }
#ifdef DEBUG
    Msg("~ [WARNING] ------ Animation [%s] does not exist in [%s]", anim_name, HudSection().c_str());
#endif
    return false;
}

void CHudItem::PlayAnimIdleMoving()
{
    auto wpn = smart_cast<CWeapon*>(this);
    PlayHUDMotion(
        {(wpn && wpn->IsMisfire()) ?
             "anm_idle_moving_jammed" :
             ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "anm_idle_moving_empty" : "nullptr"),
         "anm_idle_moving", "anm_idle", "anim_idle_moving", "anim_idle"},
        true, GetState());
}

void CHudItem::PlayAnimIdleMovingSlow()
{
    auto wpn = smart_cast<CWeapon*>(this);
    PlayHUDMotion(
        {(wpn && wpn->IsMisfire()) ?
             "anm_idle_moving_slow_jammed" :
             ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "anm_idle_moving_slow_empty" : "nullptr"),
         "anm_idle_moving_slow", "anm_idle_moving_slow", "anm_idle", "anim_idle_moving", "anim_idle"},
        true, GetState());
}

void CHudItem::PlayAnimIdleMovingCrouch()
{
    auto wpn = smart_cast<CWeapon*>(this);
    PlayHUDMotion({(wpn && wpn->IsMisfire()) ?
                       "anm_idle_moving_crouch_jammed" :
                       ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "anm_idle_moving_crouch_empty" :
                                                                                                                                                    "nullptr"),
                   "anm_idle_moving_crouch", "anm_idle_moving", "anm_idle", "anim_idle_moving", "anim_idle"},
                  true, GetState());
}

void CHudItem::PlayAnimIdleMovingCrouchSlow()
{
    auto wpn = smart_cast<CWeapon*>(this);
    PlayHUDMotion({(wpn && wpn->IsMisfire()) ? "anm_idle_moving_crouch_slow_jammed" :
                                               ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ?
                                                    "anm_idle_moving_crouch_slow_empty" :
                                                    "nullptr"),
                   "anm_idle_moving_crouch_slow", "anm_idle_moving_crouch", "anm_idle_moving", "anm_idle", "anim_idle_moving", "anim_idle"},
                  true, GetState());
}

void CHudItem::PlayAnimIdleSprint()
{
    auto wpn = smart_cast<CWeapon*>(this);
    PlayHUDMotion(
        {(wpn && wpn->IsMisfire()) ?
             "anm_idle_sprint_jammed" :
             ((wpn && ((wpn->GetAmmoElapsed() == 0 && !wpn->IsGrenadeMode()) || (wpn->GetAmmoElapsed2() == 0 && wpn->IsGrenadeMode()))) ? "anm_idle_sprint_empty" : "nullptr"),
         "anm_idle_sprint", "anm_idle", "anim_idle_sprint", "anim_idle"},
        true, GetState());
}

bool CHudItem::NeedBlendAnm()
{
    u32 state = GetState();
    return (state != eIdle && state != eHidden);
}

void CHudItem::OnMovementChanged(ACTOR_DEFS::EMoveCommand cmd)
{
    if (GetState() == eIdle && !m_bStopAtEndAnimIsRunning)
    {
        PlayAnimIdle();
        ResetSubStateTime();
    }
}

attachable_hud_item* CHudItem::HudItemData() const
{
    attachable_hud_item* hi = nullptr;
    if (!g_player_hud)
        return hi;

    hi = g_player_hud->attached_item(0);
    if (hi && hi->m_parent_hud_item == this)
        return hi;

    hi = g_player_hud->attached_item(1);
    if (hi && hi->m_parent_hud_item == this)
        return hi;

    return nullptr;
}

bool CHudItem::used_cop_fire_point() const
{
    auto hd = HudItemData();
    return hd && hd->m_measures.useCopFirePoint;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// Сделано на базе увиденного в старом скрипте от Shoker.
// Перевёл его в движок и доработал под современные реалии для OGSR Engine: KRodin
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// TODO: Желательно бы сделать визуальную настройку всех этих офсетов через hud_adjust
// TODO: Придумать более годный способ получения полиции и направления для коллизии болтов, детекторов, биноклей и ножей. У стволов есть shoot_point - там легко считать от него, в
// отличие от.
// TODO: Придумать какой-то способ получения нужной позиции для рейтрейса. Сейчас сделал не оптиматьно, по сути худ считается два раза за фрейм (не полностью, но такое решение всё
// равно выглядит плохо)
//              Эти костыли для двойного рассчета можно найти по skip_updated_frame, need_update_collision
//
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
bool CHudItem::CollisionAllowed() const
{
    //Если выкл реалистичный прицел или у ствола ТЧ-стайл фейр поинт или ствол в режиме зума - коллизия работать не будет.
    return m_nearwall_on && psHUD_Flags.test(HUD_CROSSHAIR_HARD) && used_cop_fire_point();
}

void CHudItem::UpdateCollision(Fmatrix& trans)
{
    if (!CollisionAllowed())
        return;

    skip_updated_frame = Device.dwFrame;

    collide::rq_result RQ{nullptr, m_nearwall_dist_max * 1.1f, -1};
    const collide::ray_defs RD{GetPositionForCollision(), GetDirectionForCollision(), RQ.range, CDB::OPT_CULL, collide::rqtBoth};
    collide::rq_results RQR;

    Level().ObjectSpace.RayQuery(
        RQR, RD,
        [](collide::rq_result& result, LPVOID params) {
            //Копипаст из  CHUDTarget
            auto RQ = reinterpret_cast<collide::rq_result*>(params);

            if (result.O)
            {
                if (auto* e = smart_cast<CEntityAlive*>(result.O); e && e->g_Alive())
                    return TRUE;

                //if (smart_cast<CCustomShell*>(result.O))
                //    return TRUE;

                *RQ = result;
                return FALSE;
            }

            CDB::TRI* T = Level().ObjectSpace.GetStaticTris() + result.element;
            SGameMtl* mtl = GMLib.GetMaterialByIdx(T->material);
            if (mtl->Flags.is(SGameMtl::flPassable))
                return TRUE;

            *RQ = result;
            return FALSE;
        },
        &RQ, nullptr, Level().CurrentEntity());

    saved_rq_range = RQ.range;
    clamp(RQ.range, m_nearwall_dist_min, RQ.range);

    float dist_coef{};
    if (RQ.range <= m_nearwall_dist_max)
        dist_coef = 1.f - (RQ.range - m_nearwall_dist_min) / (m_nearwall_dist_max - m_nearwall_dist_min);

    const float fStepPerUpd = Device.fTimeDelta / m_nearwall_hud_offset_speed; // Величина изменение фактора смещения коллизии худа

    auto curr_offs = Fvector{}.mul(m_nearwall_target_hud_offset, dist_coef), curr_rot = Fvector{}.mul(m_nearwall_target_hud_rotate, dist_coef);

    // Плавный переход между смещением от коллизии и прицеливания
    curr_offs.mul(!IsZoomed());
    curr_rot.mul(!IsZoomed());

    //auto wpn = smart_cast<CWeapon*>(this);
    //curr_offs.mul(wpn && !wpn->LoweredActive);
    //curr_rot.mul(wpn && !wpn->LoweredActive);

    if (m_nlc_motion_freq > EPS) // NLC: near-wall pose on a spring
    {
        if (m_nlc_step_now)
        {
            float omega = 2.2f / _max(m_nearwall_hud_offset_speed, 0.03f) * nlc_gunplay::motion_freq_k();
            clamp(omega, 3.f, 30.f);
            nlc_gunplay::spring_step(m_nearwall_last_pos, m_nlc_wall_v[0], curr_offs, omega, m_nlc_motion_damping, Device.fTimeDelta);
            nlc_gunplay::spring_step(m_nearwall_last_rot, m_nlc_wall_v[1], curr_rot, omega, m_nlc_motion_damping, Device.fTimeDelta);
        }
    }
    else
    {
        if (!curr_offs.similar(m_nearwall_last_pos, EPS))
            m_nearwall_last_pos.lerp(m_nearwall_last_pos, curr_offs, fStepPerUpd);

        if (!curr_rot.similar(m_nearwall_last_rot, EPS))
            m_nearwall_last_rot.lerp(m_nearwall_last_rot, curr_rot, fStepPerUpd);
    }

    Fmatrix hud_rotation;
    hud_rotation.identity();
    hud_rotation.rotateX(m_nearwall_last_rot.x);

    Fmatrix hud_rotation_y;
    hud_rotation_y.identity();
    hud_rotation_y.rotateY(m_nearwall_last_rot.y);
    hud_rotation.mulA_43(hud_rotation_y);

    hud_rotation_y.identity();
    hud_rotation_y.rotateZ(m_nearwall_last_rot.z);
    hud_rotation.mulA_43(hud_rotation_y);

    hud_rotation.translate_over(m_nearwall_last_pos);
    trans.mulB_43(hud_rotation);
}
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void CHudItem::UpdateInertion(Fmatrix& trans)
{
    if (HudInertionEnabled() && HudInertionAllowed())
    {
        Fmatrix xform;
        Fvector& origin = trans.c;
        xform = trans;

        // calc difference
        Fvector diff_dir;
        diff_dir.sub(xform.k, inert_st_last_dir);

        // clamp by PI_DIV_2
        Fvector last;
        last.normalize_safe(inert_st_last_dir);
        const float dot = last.dotproduct(xform.k);
        if (dot < EPS)
        {
            Fvector v0;
            v0.crossproduct(inert_st_last_dir, xform.k);
            inert_st_last_dir.crossproduct(xform.k, v0);
            diff_dir.sub(xform.k, inert_st_last_dir);
        }

        // tend to forward
        float _tendto_speed, _origin_offset;
        if (GetCurrentHudOffsetIdx() > 0)
        { // Худ в режиме "Прицеливание"
            float factor = GetInertionFactor();
            _tendto_speed = inertion_data.m_tendto_speed_aim - (inertion_data.m_tendto_speed_aim - inertion_data.m_tendto_speed) * factor;
            _origin_offset = inertion_data.m_origin_offset_aim - (inertion_data.m_origin_offset_aim - inertion_data.m_origin_offset) * factor;
        }
        else
        { // Худ в режиме "От бедра"
            _tendto_speed = inertion_data.m_tendto_speed;
            _origin_offset = inertion_data.m_origin_offset;
        }

        // Фактор силы инерции
        const float power_factor = GetInertionPowerFactor();
        _tendto_speed *= power_factor;
        _origin_offset *= power_factor;

        inert_st_last_dir.mad(diff_dir, _tendto_speed * Device.fTimeDelta);
        origin.mad(diff_dir, -_origin_offset); // Инвертировал

        // pitch compensation
        float pitch = angle_normalize_signed(xform.k.getP());

        pitch *= GetInertionFactor();

        // Отдаление\приближение
        origin.mad(xform.k, -pitch * inertion_data.m_pitch_offset_d);

        // Сдвиг в противоположную часть экрана
        origin.mad(xform.i, -pitch * inertion_data.m_pitch_offset_r);

        // Подьём\опускание
        clamp(pitch, inertion_data.m_pitch_low_limit, PI);
        origin.mad(xform.j, -pitch * inertion_data.m_pitch_offset_n);
    }
}

// Обновление координат текущего худа
void CHudItem::UpdateHudAdditional(Fmatrix& trans, const bool need_update_collision)
{
    if (!need_update_collision)
        return;

    const Fvector nlc_c0 = trans.c;
    UpdateInertion(trans);
    m_nlc_inert_delta.sub(trans.c, nlc_c0); // NLC 7.15: UpdateInertion moves only the origin
    m_nlc_clip_on = false; // NLC 7.19: set below when a HUD clip runs

    // NLC: gunplay springs advance once per frame even if the HUD transform is rebuilt twice
    const bool nlc_step = m_nlc_last_frame != Device.dwFrame;
    if (nlc_step)
    {
        if (Device.dwTimeGlobal - m_nlc_last_update > 300) // item was not on screen: start from rest
        {
            for (Fvector& v : m_nlc_spring_state)
                v.set(0.f, 0.f, 0.f);
            for (auto& pair : m_nlc_blk_v)
                for (Fvector& v : pair)
                    v.set(0.f, 0.f, 0.f);
            for (int i = 0; i < 2; ++i)
            {
                m_nlc_ads_v[i].set(0.f, 0.f, 0.f);
                m_nlc_wall_v[i].set(0.f, 0.f, 0.f);
            }
            m_nlc_jump_out[0].set(0.f, 0.f, 0.f);
            m_nlc_jump_out[1].set(0.f, 0.f, 0.f);
            m_nlc_inertia_out[0].set(0.f, 0.f, 0.f);
            m_nlc_inertia_out[1].set(0.f, 0.f, 0.f);
            m_nlc_land_seen = nlc_gunplay::land_count();
            m_nlc_vel_filtered.set(0.f, 0.f, 0.f);
            Device.vCameraDirection.getHP(m_nlc_prev_hp.x, m_nlc_prev_hp.y);
        }
        m_nlc_last_frame = Device.dwFrame;
        m_nlc_last_update = Device.dwTimeGlobal;

        // 3D PDA in use (zoomed for the cursor): fade its motion layers so they do not fight the clicks
        auto* pda = smart_cast<CPda*>(this);
        const float pda_target = (pda && pda->IsZoomed()) ? nlc_gunplay::param(nlc_gunplay::ePdaUseShare) : 1.f;
        m_nlc_pda_fade += (pda_target - m_nlc_pda_fade) * (1.f - expf(-8.f * Device.fTimeDelta));
    }
    m_nlc_step_now = nlc_step;

    Fvector summary_offset{}, summary_rotate{};

    attachable_hud_item* hi = HudItemData();
    u8 idx = GetCurrentHudOffsetIdx();
    const bool b_aiming = idx != hud_item_measures::m_hands_offset_type_normal;
    Fvector zr_offs = hi->m_measures.m_hands_offset[hud_item_measures::m_hands_offset_pos][idx];
    Fvector zr_rot = hi->m_measures.m_hands_offset[hud_item_measures::m_hands_offset_rot][idx];

    //============= Поворот ствола во время аима =============//
    {
        const float nlc_ads_k = nlc_hud_speed_k(NLC_SPEED_ADS); // NLC: Lua level.nlc_set_ads_speed_factor (flytrap)
        const float factor = Device.fTimeDelta / m_fZoomRotateTime * nlc_ads_k;

        // I AM DEAD - Dirty hack from delayed exit from aim
        if (IsZoomed())
            m_fZoomRotationFactor += factor * 2.f;
        else
            m_fZoomRotationFactor -= factor * 2.f;

        clamp(m_fZoomRotationFactor, 0.f, 1.f);

        if (m_nlc_motion_freq > EPS) // NLC: settle into the sights on a spring (small overshoot), stiffness from the ADS time
        {
            if (nlc_step)
            {
                float omega = nlc_gunplay::param(nlc_gunplay::eAdsOmegaK) / _max(m_fZoomRotateTime, 0.05f) * nlc_gunplay::motion_freq_k() * nlc_ads_k;
                clamp(omega, 4.f, 40.f);
                nlc_gunplay::spring_step(current_difference[0], m_nlc_ads_v[0], zr_offs, omega, m_nlc_ads_damping, Device.fTimeDelta);
                nlc_gunplay::spring_step(current_difference[1], m_nlc_ads_v[1], zr_rot, omega, m_nlc_ads_damping, Device.fTimeDelta);
            }
        }
        else
        {
            if (!zr_offs.similar(current_difference[0], EPS))
                current_difference[0].lerp(current_difference[0], zr_offs, factor * 2.f);

            if (!zr_rot.similar(current_difference[1], EPS))
                current_difference[1].lerp(current_difference[1], zr_rot, factor * 2.f);
        }

        summary_offset.add(current_difference[0]);
    }
    //====================================================//

    auto pActor = smart_cast<const CActor*>(object().H_Parent());
    const u32 iMovingState = pActor->MovingState();
    idx = b_aiming ? 1ui8 : 0ui8;

    //============= Боковой стрейф с оружием =============//
    {
        const bool bEnabled = m_strafe_offset[2][idx].x;
        if (bEnabled)
        {
            float fStrafeMaxTime = m_strafe_offset[2][idx].y; // Макс. время в секундах, за которое произойдет смещение худа при стрейфах

            if (fStrafeMaxTime <= EPS)
                fStrafeMaxTime = 0.01f;

            const float fStepPerUpd = Device.fTimeDelta / fStrafeMaxTime; // Величина изменение фактора смещения худа при стрейфах

            Fvector current_moving_offs{}, current_moving_rot{};

            if (iMovingState & mcLStrafe) // Двигаемся влево
            {
                current_moving_offs.set(-m_strafe_offset[0][idx]);
                current_moving_rot.set(-m_strafe_offset[1][idx]);
            }
            else if (iMovingState & mcRStrafe) // Двигаемся вправо
            {
                current_moving_offs.set(m_strafe_offset[0][idx]);
                current_moving_rot.set(m_strafe_offset[1][idx]);
            }
            else // Двигаемся в любом другом направлении
            {
                current_moving_offs.set(Fvector{});
                current_moving_rot.set(Fvector{});
            }

            current_moving_rot.mul(-PI / 180.f); // Преобразуем углы в радианы

            NlcBlend(0, current_strafe, current_moving_offs, current_moving_rot, fStepPerUpd, fStrafeMaxTime, nlc_step); // NLC: spring, or the original lerp

            summary_offset.add(current_strafe[0]);
            summary_rotate.add(current_strafe[1]);
        }
    }

    //=============== Эффекты прыжка ===============//
    {
        const bool bEnabled = m_jump_offset[2][idx].x;
        if (bEnabled && m_nlc_motion_freq > EPS) // NLC: spring with a landing kick instead of the lerps
            NlcUpdateJumpSpring(iMovingState, idx, nlc_step, summary_offset, summary_rotate);
        else if (bEnabled)
        {
            float fJumpMaxTime = m_jump_offset[2][idx].y; // Макс. время в секундах, за которое произойдет смещение худа при прыжке

            if (fJumpMaxTime <= EPS)
                fJumpMaxTime = 0.01f;

            const float fStepPerUpd = Device.fTimeDelta / fJumpMaxTime; // Величина изменение фактора смещения худа при прыжке

            Fvector current_jump_offs{}, current_jump_rot{};

            if (iMovingState & mcJump) // Прыжок
            {
                current_jump_offs.set(m_jump_offset[0][idx]);
                current_jump_rot.set(m_jump_offset[1][idx]);
            }
            else if (iMovingState & mcFall) // Полет
            {
                current_jump_offs.set(m_fall_offset[0][idx]);
                current_jump_rot.set(m_fall_offset[1][idx]);
            }
            else if (iMovingState & mcLanding || iMovingState & mcLanding2) // Полет
            {
                current_jump_offs.set(m_landing_offset[0][idx]);
                current_jump_rot.set(m_landing_offset[1][idx]);
            }
            else
            {
                current_jump_offs.set(Fvector{});
                current_jump_rot.set(Fvector{});
            }

			float koef = iMovingState & mcLanding2 ? 1.3 : 1.0;
            current_jump_offs.mul(koef);
            current_jump_rot.mul(koef);
            current_jump_rot.mul(-PI / 180.f); // Преобразуем углы в радианы

            if (!current_jump_offs.similar(current_jump[0], EPS))
                current_jump[0].lerp(current_jump[0], current_jump_offs, fStepPerUpd);

            if (!current_jump_rot.similar(current_jump[1], EPS))
                current_jump[1].lerp(current_jump[1], current_jump_rot, fStepPerUpd);

            summary_offset.add(current_jump[0]);
            summary_rotate.add(current_jump[1]);
        }
    }

    //=============== Эффекты наклонов ===================//
    {
        const bool bEnabled = m_lookout_offset[2][idx].x;
        if (bEnabled)
        {
            float fLookoutMaxTime = m_lookout_offset[2][idx].y; // Макс. время в секундах, за которое мы наклонимся из центрального положения
            if (fLookoutMaxTime <= EPS)
                fLookoutMaxTime = 0.01f;

            const float fStepPerUpd = Device.fTimeDelta / fLookoutMaxTime; // Величина изменение фактора поворота

            float koef{1.f};
            if ((iMovingState & mcCrouch) && (iMovingState & mcAccel))
                koef = 0.5; // во сколько раз менять амплитуду при полном присяде
            else if (iMovingState & mcCrouch)
                koef = 0.75; // во сколько раз менять амплитуду при присяде

            Fvector current_lookout_offs{}, current_lookout_rot{};

            if ((iMovingState & mcLLookout) && !(iMovingState & mcRLookout)) // Выглядываем влево
            {
                current_lookout_offs.set(-m_lookout_offset[0][idx]);
                current_lookout_rot.set(-m_lookout_offset[1][idx]);
            }
            else if ((iMovingState & mcRLookout) && !(iMovingState & mcLLookout)) // Выглядываем вправо
            {
                current_lookout_offs.set(m_lookout_offset[0][idx]);
                current_lookout_rot.set(m_lookout_offset[1][idx]);
            }
            else
            {
                current_lookout_offs.set(Fvector{});
                current_lookout_rot.set(Fvector{});
            }

            current_lookout_offs.mul(koef);
            current_lookout_rot.mul(koef);
            current_lookout_rot.mul(-PI / 180.f); // Преобразуем углы в радианы

            NlcBlend(1, current_lookout, current_lookout_offs, current_lookout_rot, fStepPerUpd, fLookoutMaxTime, nlc_step); // NLC: spring, or the original lerp

            summary_offset.add(current_lookout[0]);
            summary_rotate.add(current_lookout[1]);
        }
    }

    //=============== Эффекты стойки ===================//
    {
        const bool bEnabled = m_move_offset[2].x;
        if (bEnabled)
        {
            float fMoveMaxTime = m_move_offset[2].y; // Макс. время в секундах, за которое мы наклонимся из центрального положения
            if (fMoveMaxTime <= EPS)
                fMoveMaxTime = 0.01f;

            const float fStepPerUpd = Device.fTimeDelta / fMoveMaxTime; // Величина изменение фактора поворота

            float koef{};
            if ((iMovingState & mcCrouch) && (iMovingState & mcAccel))
                koef = 1.0; // во сколько раз менять амплитуду при полном присяде
            else if (iMovingState & mcCrouch)
                koef = 0.5; // во сколько раз менять амплитуду при присяде

            Fvector current_move_offs{}, current_move_rot{};

            if (iMovingState & mcCrouch) // Выглядываем влево
            {
                current_move_offs.set(m_move_offset[0]);
                current_move_rot.set(m_move_offset[1]);
            }
            else
            {
                current_move_offs.set(Fvector{});
                current_move_rot.set(Fvector{});
            }

            auto pda = smart_cast<CPda*>(this);
            auto missile = smart_cast<CMissile*>(this);

            current_move_offs.mul(koef);
            current_move_rot.mul(koef);
            current_move_offs.mul(!IsZoomed());
            current_move_rot.mul(!IsZoomed());
            current_move_offs.mul(!pda && !missile);
            current_move_rot.mul(!pda && !missile);
            current_move_rot.mul(-PI / 180.f); // Преобразуем углы в радианы

            // NLC: crouch clips on stance changes (all hand items) and the look-up dip (weapons only),
            // formerly script .anm files (sivol_weapon_inertia)
            if (m_nlc_motion_freq > EPS)
                nlc_gunplay::on_stance((iMovingState & mcCrouch) ? ((iMovingState & mcAccel) ? 2 : 1) : 0, m_nlc_crouch_kick_k, m_nlc_clip_speed_k);
            if (m_nlc_motion_freq > EPS && !pda && !missile)
            {
                if (!IsZoomed() && m_nlc_lookup_k > EPS)
                {
                    float look_h, look_p;
                    Device.vCameraDirection.getHP(look_h, look_p);
                    float t = (look_p - 0.6f) / 0.9f;
                    clamp(t, 0.f, 1.f);
                    t *= m_nlc_lookup_k;
                    current_move_offs.mad(m_nlc_lookup_offset[0], t);
                    Fvector lr{m_nlc_lookup_offset[1]};
                    lr.mul(t * -PI / 180.f);
                    current_move_rot.add(lr);
                }
            }

            NlcBlend(2, current_move, current_move_offs, current_move_rot, fStepPerUpd, fMoveMaxTime, nlc_step); // NLC: spring, or the original lerp

            summary_offset.add(current_move[0]);
            summary_rotate.add(current_move[1]);
        }
    }

    //=============== Эффекты ходьбы ===================//
    {
        const bool bEnabled = m_walk_offset[2].x;
        if (bEnabled)
        {
            float fWalkMaxTime = m_walk_offset[2].y; // Макс. время в секундах, за которое мы наклонимся из центрального положения
            if (fWalkMaxTime <= EPS)
                fWalkMaxTime = 0.01f;

            const float fStepPerUpd = Device.fTimeDelta / fWalkMaxTime; // Величина изменение фактора поворота

            float koef{1.f};
            if ((iMovingState & mcCrouch) && (iMovingState & mcAccel))
                koef = 0.5; // во сколько раз менять амплитуду при полном присяде
            else if (iMovingState & mcCrouch)
                koef = 0.7; // во сколько раз менять амплитуду при присяде

            Fvector current_walk_offs{}, current_walk_rot{};

            if (iMovingState & mcFwd)
            {
                current_walk_offs.set(m_walk_offset[0]);
                current_walk_rot.set(m_walk_offset[1]);
            }
            else if (iMovingState & mcBack)
            {
                current_walk_offs.set(m_walk_offset[0].x, m_walk_offset[0].y, -m_walk_offset[0].z);
                current_walk_rot.set(m_walk_offset[1]);
            }
            else
            {
                current_walk_offs.set(Fvector{});
                current_walk_rot.set(Fvector{});
            }

            auto pda = smart_cast<CPda*>(this);
            auto missile = smart_cast<CMissile*>(this);

            current_walk_offs.mul(koef);
            current_walk_rot.mul(koef);
            current_walk_offs.mul(!IsZoomed());
            current_walk_rot.mul(!IsZoomed());
            current_walk_offs.mul(!pda && !missile);
            current_walk_rot.mul(!pda && !missile);
            current_walk_rot.mul(-PI / 180.f); // Преобразуем углы в радианы

            NlcBlend(3, current_walk, current_walk_offs, current_walk_rot, fStepPerUpd, fWalkMaxTime, nlc_step); // NLC: spring, or the original lerp

            summary_offset.add(current_walk[0]);
            summary_rotate.add(current_walk[1]);
        }
    }

    if (m_nlc_rot_inertia_k > EPS || m_nlc_move_inertia_k > EPS) // NLC: rotational and movement inertia
        NlcUpdateInertia(pActor, b_aiming, nlc_step, summary_offset, summary_rotate);
    if (m_nlc_motion_freq > EPS) // NLC: shared impulse spring (Lua nlc_gunplay.hud_impulse)
    {
        Fvector fx_pos, fx_rot;
        nlc_gunplay::fx_sample(fx_pos, fx_rot);
        const float k = NlcItemK(false) * (b_aiming ? nlc_gunplay::param(nlc_gunplay::eFxAimK) : 1.f);
        summary_offset.mad(fx_pos, k);
        summary_rotate.mad(fx_rot, k);
    }

    //================ Применение эффектов ===============//
    {
        // поворот с сохранением смещения by Zander
        Fvector _angle{}, _pos{trans.c};
        trans.getHPB(_angle);
        _angle.add(-summary_rotate);

        // Msg("##[%s] summary_rotate: [%f,%f,%f]", __FUNCTION__, summary_rotate.x, summary_rotate.y, summary_rotate.z);
        trans.setHPB(_angle.x, _angle.y, _angle.z);
        trans.c = _pos;

        Fmatrix hud_rotation;
        hud_rotation.identity();

        //================ Прицеливание ===============//
        hud_rotation.rotateX(current_difference[1].x);

        Fmatrix hud_rotation_part;
        hud_rotation_part.identity();
        hud_rotation_part.rotateY(current_difference[1].y);
        hud_rotation.mulA_43(hud_rotation_part);

        hud_rotation_part.identity();
        hud_rotation_part.rotateZ(current_difference[1].z);
        hud_rotation.mulA_43(hud_rotation_part);

        //Msg("--[%s] summary_offset: [%f,%f,%f]", __FUNCTION__, summary_offset.x, summary_offset.y, summary_offset.z);

        hud_rotation.translate_over(summary_offset);
        trans.mulB_43(hud_rotation);
    }
    //====================================================//

    // NLC: authored HUD clips (crouch, hit flinch) and the shared impulse spring, scaled for PDA / grenades
    if (m_nlc_motion_freq > EPS)
    {
        Fmatrix clip;
        if (nlc_gunplay::clip_xform(b_aiming, NlcItemK(false), clip))
        {
            trans.mulB_43(clip);
            m_nlc_clip = clip; // NLC 7.19
            m_nlc_clip_on = true;
        }
    }

    UpdateCollision(trans);
}

// NLC: gunplay feel (docs/GUNPLAY_FEEL_DESIGN.md)
// The authored transition time keeps its meaning (a shorter time is a stiffer spring); handling scales it through
// hud_motion_freq relative to the 9.35 default.
float CHudItem::NlcBlockOmega(float transition_time) const
{
    float omega = 2.2f / _max(transition_time, 0.03f) * (m_nlc_motion_freq / 9.35f) * nlc_gunplay::motion_freq_k();
    clamp(omega, 3.f, 30.f);
    return omega;
}

void CHudItem::NlcBlend(int block, Fvector* cur, const Fvector& tp, const Fvector& tr, float step_lerp, float transition_time, bool step)
{
    if (m_nlc_motion_freq <= EPS)
    {
        if (!tp.similar(cur[0], EPS))
            cur[0].lerp(cur[0], tp, step_lerp);
        if (!tr.similar(cur[1], EPS))
            cur[1].lerp(cur[1], tr, step_lerp);
        return;
    }
    if (!step)
        return;
    const float omega = NlcBlockOmega(transition_time);
    nlc_gunplay::spring_step(cur[0], m_nlc_blk_v[block][0], tp, omega, m_nlc_motion_damping, Device.fTimeDelta);
    nlc_gunplay::spring_step(cur[1], m_nlc_blk_v[block][1], tr, omega, m_nlc_motion_damping, Device.fTimeDelta);
}

// PDA: pda_share (pda_turn_share of the turn lag), times pda_use_share while the 3D PDA is in use;
// grenades and bolts missile_share (nlc_gunplay params).
float CHudItem::NlcItemK(bool rotation) const
{
    if (smart_cast<CPda*>(const_cast<CHudItem*>(this)))
        return nlc_gunplay::param(rotation ? nlc_gunplay::ePdaTurnShare : nlc_gunplay::ePdaShare) * m_nlc_pda_fade;
    if (smart_cast<CMissile*>(const_cast<CHudItem*>(this)))
        return nlc_gunplay::param(nlc_gunplay::eMissileShare);
    return 1.f;
}

float CHudItem::NlcGetInertion(int i) const
{
    switch (i)
    {
    case 0: return inertion_data.m_tendto_speed;
    case 1: return inertion_data.m_tendto_speed_aim;
    case 2: return inertion_data.m_origin_offset;
    default: return inertion_data.m_origin_offset_aim;
    }
}

void CHudItem::NlcSetInertion(int i, float v)
{
    if (!_valid(v))
        return;
    switch (i)
    {
    case 0: inertion_data.m_tendto_speed = v; break;
    case 1: inertion_data.m_tendto_speed_aim = v; break;
    case 2: inertion_data.m_origin_offset = v; break;
    default: inertion_data.m_origin_offset_aim = v; break;
    }
}

// Jump/fall poses are approached by a spring (slower while airborne), every ground contact after a fall adds a
// velocity kick scaled by contact speed, and the return to rest uses the full spring speed.
void CHudItem::NlcUpdateJumpSpring(u32 moving_state, u8 idx, bool step, Fvector& summary_offset, Fvector& summary_rotate)
{
    if (step)
    {
        const float dt = Device.fTimeDelta;
        Fvector tp{}, tr{};
        if (moving_state & mcJump)
        {
            tp.set(m_jump_offset[0][idx]);
            tr.set(m_jump_offset[1][idx]);
        }
        else if (moving_state & mcFall)
        {
            tp.set(m_fall_offset[0][idx]);
            tr.set(m_fall_offset[1][idx]);
        }
        tr.mul(-PI / 180.f);

        const u32 lc = nlc_gunplay::land_count();
        if (lc != m_nlc_land_seen)
        {
            m_nlc_land_seen = lc;
            if (Device.dwTimeGlobal - nlc_gunplay::land_time() < 250)
            {
                float s = (nlc_gunplay::land_speed() - 1.5f) / 4.f; // 1 at 5.5 m/s
                clamp(s, 0.f, 1.6f);
                s *= m_nlc_landing_k;
                if (s > EPS)
                {
                    // a critically damped spring kicked with v0 peaks near v0 / (omega * e)
                    const float g = s * m_nlc_motion_freq * 2.7182818f;
                    Fvector kr{m_nlc_landing_shape[1][idx]};
                    kr.mul(-PI / 180.f);
                    m_nlc_spring_state[1].mad(m_nlc_landing_shape[0][idx], g);
                    m_nlc_spring_state[3].mad(kr, g);
                }
            }
        }

        const float freq = m_nlc_motion_freq * nlc_gunplay::motion_freq_k();
        const float omega = (moving_state & (mcJump | mcFall)) ? freq * 0.55f : freq;
        nlc_gunplay::spring_step(m_nlc_spring_state[0], m_nlc_spring_state[1], tp, omega, m_nlc_motion_damping, dt);
        nlc_gunplay::spring_step(m_nlc_spring_state[2], m_nlc_spring_state[3], tr, omega, m_nlc_motion_damping, dt);
        m_nlc_jump_out[0] = m_nlc_spring_state[0];
        m_nlc_jump_out[1] = m_nlc_spring_state[2];
    }
    summary_offset.add(m_nlc_jump_out[0]);
    summary_rotate.add(m_nlc_jump_out[1]);
}

// The model lags behind the player's own mouse turns (heading/pitch, plus roll from heading) and behind velocity
// changes. Camera motion the player did not make (scripted recoil, psy pulls, sway) is capped out by the mouse rate.
void CHudItem::NlcUpdateInertia(const CActor* actor, bool aiming, bool step, Fvector& summary_offset, Fvector& summary_rotate)
{
    if (step)
    {
        const float dt = _max(Device.fTimeDelta, 0.0005f);
        const float amp = nlc_gunplay::motion_amp_k();
        const float freq_k = nlc_gunplay::motion_freq_k();

        float h, p;
        Device.vCameraDirection.getHP(h, p);
        float yaw_rate = angle_difference_signed(h, m_nlc_prev_hp.x) / dt;
        float pitch_rate = angle_difference_signed(p, m_nlc_prev_hp.y) / dt;
        m_nlc_prev_hp.set(h, p, 0.f);

        float mouse_yaw, mouse_pitch;
        nlc_gunplay::look_rate(mouse_yaw, mouse_pitch);
        clamp(yaw_rate, -mouse_yaw, mouse_yaw);
        clamp(pitch_rate, -mouse_pitch, mouse_pitch);

        constexpr float MAX_ROT = 6.f * (PI / 180.f);
        const float lag = m_nlc_rot_inertia_k * (aiming ? m_nlc_rot_inertia_aim_k : 1.f) * NlcItemK(true) * amp;
        Fvector rt{yaw_rate * lag, pitch_rate * lag, 0.f};
        clamp(rt.x, -MAX_ROT, MAX_ROT);
        clamp(rt.y, -MAX_ROT, MAX_ROT);
        rt.z = rt.x * m_nlc_rot_inertia_roll;
        nlc_gunplay::spring_step(m_nlc_spring_state[4], m_nlc_spring_state[5], rt, m_nlc_rot_inertia_freq * freq_k, 0.75f, dt);

        Fvector mt{};
        if (actor && m_nlc_move_inertia_k > EPS)
        {
            auto* support = const_cast<CActor*>(actor)->character_physics_support();
            Fvector vel = (support && support->movement()) ? support->movement()->GetVelocity() : Fvector{};
            vel.y = 0.f; // vertical motion belongs to the jump/landing spring
            m_nlc_vel_filtered.lerp(m_nlc_vel_filtered, vel, 1.f - expf(-dt / 0.22f));
            Fvector dv{};
            dv.sub(vel, m_nlc_vel_filtered); // only a change of velocity drives the lag
            Fvector fwd{Device.vCameraDirection.x, 0.f, Device.vCameraDirection.z};
            fwd.normalize_safe();
            Fvector right{fwd.z, 0.f, -fwd.x};
            const float k = m_nlc_move_inertia_k * (aiming ? m_nlc_move_inertia_aim_k : 1.f) * NlcItemK(false) * amp;
            mt.set(-dv.dotproduct(right) * k, 0.f, -dv.dotproduct(fwd) * k * 0.6f);
            clamp(mt.x, -0.04f, 0.04f);
            clamp(mt.z, -0.03f, 0.03f);
        }
        nlc_gunplay::spring_step(m_nlc_spring_state[6], m_nlc_spring_state[7], mt, m_nlc_move_inertia_freq * freq_k, 0.62f, dt);

        // Rotate the lag around a point near the stock instead of the eye, so the stock stays planted and the
        // muzzle swings; the whole rig then follows a share of the muzzle swing.
        const Fvector& r = m_nlc_spring_state[4];
        Fmatrix R;
        R.setHPB(-r.x, -r.y, -r.z);
        const Fvector pivot{0.f, 0.f, m_nlc_rot_inertia_pivot_z};
        Fvector moved;
        R.transform_dir(moved, pivot);
        Fvector pivot_fix{};
        pivot_fix.sub(pivot, moved);
        const Fvector fwd{0.f, 0.f, 1.f};
        Fvector fwd_moved;
        R.transform_dir(fwd_moved, fwd);
        Fvector follow{};
        follow.sub(fwd_moved, fwd);
        follow.mul(m_nlc_rot_inertia_shift * 0.5f); // half a metre of reach per radian of swing
        m_nlc_inertia_out[0].add(m_nlc_spring_state[6], pivot_fix);
        m_nlc_inertia_out[0].add(follow);
        m_nlc_inertia_out[1] = m_nlc_spring_state[4];
    }
    summary_offset.add(m_nlc_inertia_out[0]);
    summary_rotate.add(m_nlc_inertia_out[1]);
}

float CHudItem::GetHudFov()
{
    // Рассчитываем HUD FOV от бедра (с учётом упирания в стены)
    if (m_nearwall_on)
    {
        // Получаем расстояние от камеры до точки в прицеле
        float dist = CollisionAllowed() ? saved_rq_range : HUD().GetCurrentRayQuery().range;

        // Интерполируем расстояние в диапазон от 0 (min) до 1 (max)
        clamp(dist, m_nearwall_dist_min, m_nearwall_dist_max);
        const float fDistanceMod = ((dist - m_nearwall_dist_min) / (m_nearwall_dist_max - m_nearwall_dist_min)); // 0.f ... 1.f

        // Плавно высчитываем итоговый FOV от бедра
        float src = m_nearwall_speed_mod * Device.fTimeDelta;
        clamp(src, 0.f, 1.f);

        const float fTrgFov = (IsZoomed() ? m_nearwall_target_aim_hud_fov : m_nearwall_target_hud_fov) +
            fDistanceMod * ((m_base_fov > 0.0f ? m_base_fov : psHUD_FOV_def) - (IsZoomed() ? m_nearwall_target_aim_hud_fov : m_nearwall_target_hud_fov));
        m_nearwall_last_hud_fov = m_nearwall_last_hud_fov * (1 - src) + fTrgFov * src;
    }

    return m_nearwall_last_hud_fov;
}

constexpr const char* BOBBING_SECT = "wpn_bobbing_effector";
constexpr float SPEED_REMINDER = 5.f;
CHudItem::CWeaponBobbing::CWeaponBobbing(CHudItem* parent) : parent_hud_item(parent)
{
    fTime = 0.f;
    fReminderFactor = 0.f;
    is_limping = false;

    m_fAmplitudeController = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "controller_amplitude", 0.003f);
    m_fAmplitudeRun = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "run_amplitude", 0.0075f);
    m_fAmplitudeWalk = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "walk_amplitude", 0.005f);
    m_fAmplitudeLimp = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "limp_amplitude", 0.011f);

    m_fSpeedRun = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "run_speed", 6.74f);
    m_fSpeedWalk = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "walk_speed", 6.26f);
    m_fSpeedLimp = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "limp_speed", 4.6f);

    m_fCrouchFactor = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "crouch_k", 0.75f);
    m_fZoomFactor = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "zoom_k", 1.f);
    m_fScopeZoomFactor = READ_IF_EXISTS(pSettings, r_float, BOBBING_SECT, "scope_zoom_k", m_fZoomFactor);
}

void CHudItem::CWeaponBobbing::CheckState()
{
    // NLC: Update() only runs while bobbing is allowed (ADS-only mode pauses it between aims);
    // restart the fade-in instead of resuming with a stale full amplitude.
    if (Device.dwFrame > m_dwLastUpdateFrame + 1)
        fReminderFactor = 0.f;
    m_dwLastUpdateFrame = Device.dwFrame;

    dwMState = Actor()->get_state();
    is_limping = Actor()->conditions().IsLimping();
    m_bZoomMode = Actor()->IsZoomAimingMode();
    fTime += Device.fTimeDelta;
}

// NLC pass 3 (docs/GAIT_CLOCK_DESIGN.md 12.2 A): the weapon bob on the gait clock, in step with the camera: a bump per step
// (0 at each contact), the sway once per stride, amplitude per gait x the clock's speed and exhaustion factors; it fades
// with the clock (not the keys), so it stops against a wall. Same matrix application as the legacy bob below.
bool CHudItem::CWeaponBobbing::nlc_update_clock(Fmatrix& m, Fmatrix& m2)
{
    const auto& G = nlc_gait::state();
    if (G.moving) // pass 4 (design 13.6): fades from the release while the stride settles
        fReminderFactor = std::min(1.f, fReminderFactor + SPEED_REMINDER * Device.fTimeDelta);
    else
        fReminderFactor = std::max(0.f, fReminderFactor - SPEED_REMINDER * Device.fTimeDelta);
    if (fsimilar(fReminderFactor, 0))
        return true;

    nlc_gait::SBobShape sh;
    nlc_gait::bob_shape(sh, 1.f);
    float k = 1.f + (m_fCrouchFactor - 1.f) * sh.crouch_w; // pass 4 (13.2): blended, no jump on crouch / stand
    if (m_bZoomMode)
    {
        float zoom_factor = m_fZoomFactor;
        auto wpn = smart_cast<CWeapon*>(parent_hud_item);
        if (wpn && wpn->IsScopeAttached() && !wpn->IsGrenadeMode())
            zoom_factor = m_fScopeZoomFactor;
        k *= zoom_factor;
    }
    // pass 4 (13.2, 13.5): walk -> run -> sprint amplitude blended over bob_amp_smooth instead of switched
    float A = m_fAmplitudeWalk + (m_fAmplitudeRun - m_fAmplitudeWalk) * std::min(sh.gait_w, 1.f);
    A *= 1.f + 0.2f * std::max(sh.gait_w - 1.f, 0.f);
    A *= k * sh.speed_k * sh.exh_k * fReminderFactor;

    const float _sinA = sh.height * A;
    const float _cosA = sh.sway * A;

    Fvector dangle;
    Fmatrix R, mR;
    dangle.x = _cosA;
    dangle.z = _cosA;
    dangle.y = _sinA;
    R.setHPB(dangle.x, dangle.y, dangle.z);

    m.c.y += _sinA;
    mR.mul(m, R);
    m.k.set(mR.k);
    m.j.set(mR.j);

    m2.c.y += _sinA;
    mR.mul(m2, R);
    m2.k.set(mR.k);
    m2.j.set(mR.j);
    return true;
}

void CHudItem::CWeaponBobbing::Update(Fmatrix& m, Fmatrix& m2)
{
    CheckState();

    // mmccxvii: Тряска рук при воздействии контролера
    const bool ControllerCondition = Actor()->PsyAuraAffect;
    if (!ControllerCondition && nlc_gait::enabled() && nlc_update_clock(m, m2)) // NLC pass 3
        return;

    if ((dwMState & ACTOR_DEFS::mcAnyMove) || ControllerCondition)

    {
        if (fReminderFactor < 1.f)
            fReminderFactor += SPEED_REMINDER * Device.fTimeDelta;
        else
            fReminderFactor = 1.f;
    }
    else
    {
        if (fReminderFactor > 0.f)
            fReminderFactor -= SPEED_REMINDER * Device.fTimeDelta;
        else
            fReminderFactor = 0.f;
    }

    if (!fsimilar(fReminderFactor, 0))
    {
        float k = (dwMState & ACTOR_DEFS::mcCrouch) ? m_fCrouchFactor : 1.f;
        float k2 = k;

        if (m_bZoomMode)
        {
            float zoom_factor = m_fZoomFactor;

            auto wpn = smart_cast<CWeapon*>(parent_hud_item);
            if (wpn && wpn->IsScopeAttached() && !wpn->IsGrenadeMode())
                zoom_factor = m_fScopeZoomFactor;

            k2 *= zoom_factor;
        }

        float A, ST;

        // mmccxvii: Тряска рук при воздействии контролера
        if (ControllerCondition)
        {
            A = m_fAmplitudeController * k;
            ST = m_fSpeedRun * 10 * fTime * k;
        }
        else if (isActorAccelerated(dwMState, m_bZoomMode))
        {
            A = m_fAmplitudeRun * k2;
            ST = m_fSpeedRun * fTime * k;
        }
        else if (is_limping)
        {
            A = m_fAmplitudeLimp * k2;
            ST = m_fSpeedLimp * fTime * k;
        }
        else
        {
            A = m_fAmplitudeWalk * k2;
            ST = m_fSpeedWalk * fTime * k;
        }

        float _sinA = _abs(_sin(ST) * A) * fReminderFactor;

        // mmccxvii: Тряска рук при воздействии контролера
        if (ControllerCondition)
            _sinA *= ::Random.randF(-1.0f, 1.0f);

        float _cosA = _cos(ST) * A * fReminderFactor;

        // применяем к матрице положения рук

        Fvector dangle;
        Fmatrix R, mR;

        dangle.x = _cosA;
        dangle.z = _cosA;
        dangle.y = _sinA;

        R.setHPB(dangle.x, dangle.y, dangle.z);

        m.c.y += _sinA;

        mR.mul(m, R);

        m.k.set(mR.k);
        m.j.set(mR.j);

        m2.c.y += _sinA;

        mR.mul(m2, R);

        m2.k.set(mR.k);
        m2.j.set(mR.j);
    }
}

// NLC: the walk/run bobbing above stays untouched (the controller branch is for PsyAuraAffect only); this adds a
// smooth multi-sine tremor at NlcPsyHandShakeHz, scaled by the script's share of the controller amplitude
void CHudItem::CWeaponBobbing::NlcPsyShake(Fmatrix& m, Fmatrix& m2)
{
    const CActor* A = Actor();
    if (!A || A->PsyAuraAffect || A->NlcPsyHandShake <= 0.01f)
        return;

    // read the actor directly: dwMState / m_bZoomMode are only refreshed while bobbing runs
    float k = (A->get_state() & ACTOR_DEFS::mcCrouch) ? m_fCrouchFactor : 1.f;
    if (A->IsZoomAimingMode())
    {
        auto wpn = smart_cast<CWeapon*>(parent_hud_item);
        k *= (wpn && wpn->IsScopeAttached() && !wpn->IsGrenadeMode()) ? m_fScopeZoomFactor : m_fZoomFactor;
    }
    const float amp = m_fAmplitudeController * k * A->NlcPsyHandShake;
    const float ph = Device.fTimeGlobal * PI_MUL_2 * A->NlcPsyHandShakeHz;

    Fvector dangle;
    dangle.x = amp * (_sin(ph) * 0.6f + _sin(ph * 1.73f + 1.3f) * 0.4f);
    dangle.y = amp * (_sin(ph * 0.91f + 2.1f) * 0.6f + _sin(ph * 1.47f + 0.4f) * 0.4f);
    dangle.z = dangle.x * 0.5f;

    Fmatrix R, mR;
    R.setHPB(dangle.x, dangle.y, dangle.z);
    for (Fmatrix* t : {&m, &m2})
    {
        t->c.y += dangle.y * 0.5f;
        mR.mul(*t, R);
        t->k.set(mR.k);
        t->j.set(mR.j);
    }
}

void CHudItem::GetBoneOffsetPosDir(const shared_str& bone_name, Fvector& dest_pos, Fvector& dest_dir, const Fvector& offset)
{
    const u16 bone_id = HudItemData()->m_model->LL_BoneID(bone_name);
    ASSERT_FMT(bone_id != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), world_sect.c_str());
    Fmatrix& fire_mat = HudItemData()->m_model->LL_GetTransform(bone_id);
    fire_mat.transform_tiny(dest_pos, offset);
    HudItemData()->m_item_transform.transform_tiny(dest_pos);
    dest_pos.add(Device.vCameraPosition);
    dest_dir.set(0.f, 0.f, 1.f);
    HudItemData()->m_item_transform.transform_dir(dest_dir);
}

extern ENGINE_API float psHUD_FOV;

void CHudItem::CorrectDirFromWorldToHud(Fvector& worldPos)
{
    Fmatrix hud_project;
    hud_project.build_projection(deg2rad(psHUD_FOV * 67.5f), Device.fASPECT, HUD_VIEWPORT_NEAR,
                                 g_pGamePersistent->Environment().CurrentEnv->far_plane);

    Device.mView.transform_dir(worldPos);
    hud_project.transform_dir(worldPos);

    Fmatrix{Device.mProject}.invert().transform_dir(worldPos);
    Fmatrix{Device.mView}.invert().transform_dir(worldPos);
}

void CHudItem::TimeLockAnimation()
{
    const u32 state = GetState();
    if ((state == eDeviceSwitch || state == eReload) && GetHUDmode())
    {
        string128 anm_time_param;
        xr_strconcat(anm_time_param, "lock_time_end_", m_current_motion.c_str());
        const float time = READ_IF_EXISTS(pSettings, r_float, HudSection(), anm_time_param, 0) * 1000.f; // Читаем с конфига время анимации (например, lock_time_end_anm_reload)
        const float current_time = Device.dwTimeGlobal - m_dwMotionStartTm;
        if (time && current_time >= time)
        {
            if (state == eDeviceSwitch)
            {
                DeviceUpdate();
            }
            else if (state == eReload)
            {
                if (auto wpn = smart_cast<CWeapon*>(this))
                    wpn->update_visual_bullet_textures();
            }
        }
    }
}

void CHudItem::OnAnimationEnd(u32 state)
{
    switch (state)
    {
    case eSprintStart:
        SprintType = true;
        SwitchState(eIdle);
        break;
    case eSprintEnd:
        SprintType = false;
        SwitchState(eIdle);
        break;
    }
}

bool CHudItem::AnmIdleMovingAllowed() const { return !HudBobbingAllowed() || Actor()->PsyAuraAffect; }
