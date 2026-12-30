#include "StdAfx.h"
#include "player_hud.h"
#include "physic_item.h"
#include "actor.h"
#include "ActorEffector.h"
#include "HudItem.h"
#include "ui_base.h"
#include "level.h"
#include "weapon.h"
#include "nlc_hud_anchors.h" // NLC
#include "nlc_gunplay.h" // NLC 7.19: crouch clips for empty hands
#include "nlc_gait.h" // NLC pass 3: HUD moving loops follow the gait cadence

player_hud* g_player_hud{};


// Рассчитать стартовую секунду анимации --#SM+#--
float CalculateMotionStartSeconds(float fStartFromTime, float fMotionLength)
{
    R_ASSERT(fStartFromTime >= -1.0f);

    //if (fStartFromTime >= 0.0f)
    //{ 
    //    // Выставляем время в точных значениях
    //    clamp(fStartFromTime, 0.0f, fMotionLength);
    //    return abs(fStartFromTime);
    //}
    //else
    {   // Выставляем время в процентных значениях (от всей длины анимации)
        return (abs(fStartFromTime) * fMotionLength);
    }
}

player_hud_motion* player_hud_motion_container::find_motion(const shared_str& name)
{
    auto it = m_anims.find(name);
    return it != m_anims.end() ? &it->second : nullptr;
}

void player_hud_motion_container::load(bool has_separated_hands, IKinematicsAnimated* model, IKinematicsAnimated* animatedHudItem, const shared_str& sect)
{
    string512 buff;
    MotionID motion_ID;

    for (const auto& [name, anm] : pSettings->r_section(sect).Data)
    {
        if ((strstr(name.c_str(), "anm_") == name.c_str() || strstr(name.c_str(), "anim_") == name.c_str()) 
            && !strstr(name.c_str(), "_speed_k") && !strstr(name.c_str(), "_start_k") && !strstr(name.c_str(), "_stop_k") && !strstr(name.c_str(), "_effector"))
        {
            player_hud_motion pm;

            if (has_separated_hands)
            {
                if (_GetItemCount(anm.c_str()) == 1)
                {
                    pm.m_base_name = anm;
                    pm.m_additional_name = anm;
                }
                else
                {
                    R_ASSERT2(_GetItemCount(anm.c_str()) == 2, anm.c_str());
                    string512 str_item;
                    _GetItem(anm.c_str(), 0, str_item);
                    pm.m_base_name = str_item;

                    _GetItem(anm.c_str(), 1, str_item);
                    pm.m_additional_name = str_item;
                }
            }
            else
            {
                string512 str_item;
                _GetItem(anm.c_str(), 0, str_item);
                pm.m_base_name = str_item;
                pm.m_additional_name = str_item;
            }

            string128 speed_param;
            xr_strconcat(speed_param, name.c_str(), "_speed_k");
            if (pSettings->line_exist(sect, speed_param))
            {
                const float k = pSettings->r_float(sect, speed_param);
                if (!fsimilar(k, 1.f) && k > 0.001f)
                    pm.params.speed_k = k;
            }

            string128 stop_param;
            xr_strconcat(stop_param, name.c_str(), "_stop_k");
            if (pSettings->line_exist(sect, stop_param))
            {
                const float k = pSettings->r_float(sect, stop_param);
                if (k < 1.f && k > 0.001f)
                    pm.params.stop_k = k;
            }

            string128 start_param;
            xr_strconcat(start_param, name.c_str(), "_start_k");
            if (pSettings->line_exist(sect, start_param))
            {
                const float k = pSettings->r_float(sect, start_param);
                if (k < 1.f && k > 0.001f)
                    pm.params.start_k = k;
            }

            IKinematicsAnimated* final_model{};
            if (model && has_separated_hands)
                final_model = model;
            else if (animatedHudItem && !has_separated_hands)
                final_model = animatedHudItem;

            // and load all motions for it

            for (u32 i = 0; i <= 8; ++i)
            {
                if (i == 0)
                    xr_strcpy(buff, pm.m_base_name.c_str());
                else
                    xr_sprintf(buff, "%s%d", pm.m_base_name.c_str(), i);

                {
                    motion_ID = final_model->ID_Cycle_Safe(buff);

                    if (motion_ID.valid())
                    {
                        auto& Anim = pm.m_animations.emplace_back();
                        Anim.mid = motion_ID;
                        Anim.name = buff;

                        string128 eff_param;
                        Anim.eff_name = READ_IF_EXISTS(pSettings, r_string, sect, xr_strconcat(eff_param, name.c_str(), "_effector"), nullptr);
                    }
                }
            }

            if (pm.m_base_name != pm.m_additional_name)
            {
                // and additiona motions for it

                for (u32 i = 0; i <= 8; ++i)
                {
                    if (i == 0)
                        xr_strcpy(buff, pm.m_additional_name.c_str());
                    else
                        xr_sprintf(buff, "%s%d", pm.m_additional_name.c_str(), i);

                    {
                        motion_ID = animatedHudItem->ID_Cycle_Safe(buff);

                        if (motion_ID.valid())
                        {
                            auto& Anim = pm.m_additional_animations.emplace_back();
                            Anim.mid = motion_ID;
                            Anim.name = buff;

                            /*string128 eff_param;
                            Anim.eff_name = READ_IF_EXISTS(pSettings, r_string, sect, xr_strconcat(eff_param, name.c_str(), "_effector"), nullptr);*/
                        }
                    }
                }

                if (pm.m_additional_animations.empty())
                {
                    MsgDbg("additional motion [%s](%s) not found in section [%s], will use main!", pm.m_additional_name.c_str(), name.c_str(), sect.c_str());

                    pm.m_additional_name = pm.m_base_name;
                }
            }

            if (pm.m_animations.empty())
            {
                if (has_separated_hands)
                {
                    FATAL("[%s] motion [%s](%s) not found in section [%s]", __FUNCTION__, pm.m_base_name.c_str(), name.c_str(), sect.c_str());
                }
                else
                {
                    Msg("! [%s] motion [%s](%s) not found in section [%s]", __FUNCTION__, pm.m_base_name.c_str(), name.c_str(), sect.c_str());
                    continue;
                }
            }

            m_anims.emplace(name, std::move(pm));
        }
    }
}

Fvector& attachable_hud_item::hands_attach_pos() { return m_measures.m_hands_attach[0]; }
Fvector& attachable_hud_item::hands_attach_rot() { return m_measures.m_hands_attach[1]; }
Fvector& attachable_hud_item::hands_offset_pos() { return m_measures.m_hands_offset[hud_item_measures::m_hands_offset_pos][m_parent_hud_item->GetCurrentHudOffsetIdx()]; }

Fvector& attachable_hud_item::hands_offset_rot() { return m_measures.m_hands_offset[hud_item_measures::m_hands_offset_rot][m_parent_hud_item->GetCurrentHudOffsetIdx()]; }

void attachable_hud_item::set_bone_visible(const shared_str& bone_name, BOOL bVisibility, BOOL bSilent)
{
    u16 bone_id;
    BOOL bVisibleNow;
    bone_id = m_model->LL_BoneID(bone_name);
    if (bone_id == BI_NONE)
    {
        if (bSilent)
            return;
        FATAL("model [%s] has no bone [%s]", m_visual_name.c_str(), bone_name.c_str());
    }
    bVisibleNow = m_model->LL_GetBoneVisible(bone_id);
    if (bVisibleNow != bVisibility)
        m_model->LL_SetBoneVisible(bone_id, bVisibility, TRUE);
}

void attachable_hud_item::set_bone_visible(const xr_vector<shared_str>& bone_names, BOOL bVisibility, BOOL bSilent)
{
    for (const auto& bone_name : bone_names)
        set_bone_visible(bone_name, bVisibility, bSilent);
}

BOOL attachable_hud_item::get_bone_visible(const shared_str& bone_name)
{
    u16 bone_id = m_model->LL_BoneID(bone_name);
    return m_model->LL_GetBoneVisible(bone_id);
}

bool attachable_hud_item::has_bone(const shared_str& bone_name)
{
    u16 bone_id = m_model->LL_BoneID(bone_name);
    return (bone_id != BI_NONE);
}

void attachable_hud_item::update(bool bForce)
{
    if (!bForce && m_upd_firedeps_frame == Device.dwFrame)
        return;
    bool is_16x9 = UI()->is_widescreen();

    if (!!m_measures.m_prop_flags.test(hud_item_measures::e_16x9_mode_now) != is_16x9)
        m_measures.load(m_sect_name, m_model);

    Fvector ypr = m_measures.m_item_attach[1];
    ypr.mul(PI / 180.f);
    m_attach_offset.setHPB(ypr.x, ypr.y, ypr.z);
    m_attach_offset.translate_over(m_measures.m_item_attach[0]);

    m_parent->calc_transform(m_attach_place_idx, m_attach_offset, m_item_transform);
    m_upd_firedeps_frame = Device.dwFrame;

    IKinematicsAnimated* ka = m_model->dcast_PKinematicsAnimated();
    if (ka)
    {
        ka->UpdateTracks();
        ka->dcast_PKinematics()->CalculateBones_Invalidate();
        ka->dcast_PKinematics()->CalculateBones(TRUE);
    }
}

player_hud_motion* attachable_hud_item::find_motion(const shared_str& name)
{ 
    return m_hand_motions.find_motion(name); 
}

void attachable_hud_item::setup_firedeps(firedeps& fd)
{
    update(false);
    // fire point&direction
    if (m_measures.m_prop_flags.test(hud_item_measures::e_fire_point))
    {
        Fmatrix& fire_mat = m_model->LL_GetTransform(m_measures.m_fire_bone);
        fire_mat.transform_tiny(fd.vLastFP, m_measures.m_fire_point_offset);
        m_item_transform.transform_tiny(fd.vLastFP);
        fd.vLastFP.add(Device.vCameraPosition);

        // KRodin придумал костыль. Из-за того, что fire_point расположен сильно впереди ствола, попробуем точку вылета пули считать от позиции fire_point.z == -0.5, т.е. ближе к
        // актору, чтобы нельзя было стрелять сквозь стены.
        if (m_measures.useCopFirePoint)
        {
            fire_mat.transform_tiny(fd.vLastShootPoint, m_measures.m_shoot_point_offset);
            m_item_transform.transform_tiny(fd.vLastShootPoint);
            fd.vLastShootPoint.add(Device.vCameraPosition);
        }
        else //На ТЧ - стволах fire_point живет от стволов отдельной жизнью, поэтому если пытаться там править координаты - всё плывёт, оставим как есть.
            fd.vLastShootPoint = fd.vLastFP;

        fd.vLastFD.set(0.f, 0.f, 1.f);
        m_item_transform.transform_dir(fd.vLastFD);
        if (m_measures.useCopFirePoint)
            m_parent_hud_item->CorrectDirFromWorldToHud(fd.vLastFD);
        VERIFY(_valid(fd.vLastFD));
        VERIFY(_valid(fd.vLastFD));

        fd.m_FireParticlesXForm.identity();
        fd.m_FireParticlesXForm.k.set(fd.vLastFD);
        Fvector::generate_orthonormal_basis_normalized(fd.m_FireParticlesXForm.k, fd.m_FireParticlesXForm.j, fd.m_FireParticlesXForm.i);
        VERIFY(_valid(fd.m_FireParticlesXForm));
    }

    if (m_measures.m_prop_flags.test(hud_item_measures::e_fire_point2))
    {
        Fmatrix& fire_mat = m_model->LL_GetTransform(m_measures.m_fire_bone2);
        fire_mat.transform_tiny(fd.vLastFP2, m_measures.m_fire_point2_offset);
        m_item_transform.transform_tiny(fd.vLastFP2);
        fd.vLastFP2.add(Device.vCameraPosition);
        VERIFY(_valid(fd.vLastFP2));
        VERIFY(_valid(fd.vLastFP2));
    }

    if (m_measures.m_prop_flags.test(hud_item_measures::e_shell_point))
    {
        Fmatrix& fire_mat = m_model->LL_GetTransform(m_measures.m_shell_bone);
        fire_mat.transform_tiny(fd.vLastSP, m_measures.m_shell_point_offset);
        m_item_transform.transform_tiny(fd.vLastSP);
        fd.vLastSP.add(Device.vCameraPosition);
        VERIFY(_valid(fd.vLastSP));
        VERIFY(_valid(fd.vLastSP));
    }
}

bool attachable_hud_item::need_renderable() { return m_parent_hud_item->need_renderable(); }

void attachable_hud_item::render(u32 context_id, IRenderable* root)
{
    ::Render->add_Visual(context_id, root, m_model->dcast_RenderVisual(), m_item_transform);
    debug_draw_firedeps();
    m_parent_hud_item->render_hud_mode(context_id, root);
}

bool attachable_hud_item::render_item_ui_query() { return m_parent_hud_item->render_item_3d_ui_query(); }

void attachable_hud_item::render_item_ui() { m_parent_hud_item->render_item_3d_ui(); }

void hud_item_measures::load(const shared_str& sect_name, IKinematics* K)
{
    bool is_16x9 = UI()->is_widescreen();
    string64 _prefix;
    xr_sprintf(_prefix, "%s", is_16x9 ? "_16x9" : "");
    string128 val_name, val_name2;

    strconcat(sizeof(val_name), val_name, "hands_position", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "hands_position");
    m_hands_attach[0] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    strconcat(sizeof(val_name), val_name, "hands_orientation", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "hands_orientation");
    m_hands_attach[1] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    if (!pSettings->line_exist(sect_name, "item_position") && pSettings->line_exist(sect_name, "position"))
        m_item_attach[0] = pSettings->r_fvector3(sect_name, "position");
    else
        m_item_attach[0] = pSettings->r_fvector3(sect_name, "item_position");

    if (!pSettings->line_exist(sect_name, "item_orientation") && pSettings->line_exist(sect_name, "orientation"))
        m_item_attach[1] = pSettings->r_fvector3(sect_name, "orientation");
    else
        m_item_attach[1] = pSettings->r_fvector3(sect_name, "item_orientation");

    shared_str bone_name;
    if (pSettings->line_exist(sect_name, "use_cop_fire_point"))
        useCopFirePoint = !!pSettings->r_bool(sect_name, "use_cop_fire_point");
    else
        useCopFirePoint = !!pSettings->line_exist(sect_name, "item_visual");

    if (!useCopFirePoint) // shoc configs
    {
        m_prop_flags.set(e_fire_point, pSettings->line_exist(sect_name, "fire_bone") && pSettings->line_exist(sect_name, "fire_point"));
        if (m_prop_flags.test(e_fire_point))
        {
            bone_name = pSettings->r_string(sect_name, "fire_bone");
            m_fire_bone = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_fire_bone != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_fire_point_offset = pSettings->r_fvector3(sect_name, "fire_point");
        }
        else
            m_fire_point_offset.set(0.f, 0.f, 0.f);

        m_prop_flags.set(e_fire_point2, pSettings->line_exist(sect_name, "fire_bone") && pSettings->line_exist(sect_name, "fire_point2"));
        if (m_prop_flags.test(e_fire_point2))
        {
            bone_name = pSettings->r_string(sect_name, "fire_bone");
            m_fire_bone2 = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_fire_bone2 != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_fire_point2_offset = pSettings->r_fvector3(sect_name, "fire_point2");
        }
        else if (m_prop_flags.test(e_fire_point))
        {
            m_prop_flags.set(e_fire_point2, true);
            bone_name = pSettings->r_string(sect_name, "fire_bone");
            m_fire_bone2 = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_fire_bone2 != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_fire_point2_offset.set(m_fire_point_offset);
        }
        else
            m_fire_point2_offset.set(0.f, 0.f, 0.f);

        m_prop_flags.set(e_shell_point, pSettings->line_exist(sect_name, "fire_bone") && pSettings->line_exist(sect_name, "shell_point"));
        if (m_prop_flags.test(e_shell_point))
        {
            bone_name = pSettings->r_string(sect_name, "fire_bone");
            m_shell_bone = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_shell_bone != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_shell_point_offset = pSettings->r_fvector3(sect_name, "shell_point");
        }
        else
            m_shell_point_offset.set(0.f, 0.f, 0.f);
    }
    else // cop configs
    {
        m_prop_flags.set(e_fire_point, pSettings->line_exist(sect_name, "fire_bone"));
        if (m_prop_flags.test(e_fire_point))
        {
            bone_name = pSettings->r_string(sect_name, "fire_bone");
            m_fire_bone = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_fire_bone != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_fire_point_offset = pSettings->r_fvector3(sect_name, "fire_point");
            m_shoot_point_offset = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, "shoot_point", (Fvector{m_fire_point_offset.x, m_fire_point_offset.y, -0.5f}));
        }
        else
            m_fire_point_offset.set(0.f, 0.f, 0.f);

        m_prop_flags.set(e_fire_point2, pSettings->line_exist(sect_name, "fire_bone2"));
        if (m_prop_flags.test(e_fire_point2))
        {
            bone_name = pSettings->r_string(sect_name, "fire_bone2");
            m_fire_bone2 = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_fire_bone2 != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_fire_point2_offset = pSettings->r_fvector3(sect_name, "fire_point2");
        }
        else
            m_fire_point2_offset.set(0.f, 0.f, 0.f);

        m_prop_flags.set(e_shell_point, pSettings->line_exist(sect_name, "shell_bone"));
        if (m_prop_flags.test(e_shell_point))
        {
            bone_name = pSettings->r_string(sect_name, "shell_bone");
            m_shell_bone = K->LL_BoneID(bone_name);
            ASSERT_FMT(m_shell_bone != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), sect_name.c_str());
            m_shell_point_offset = pSettings->r_fvector3(sect_name, "shell_point");
        }
        else
            m_shell_point_offset.set(0.f, 0.f, 0.f);
    }

    strconcat(sizeof(val_name), val_name, "aim_hud_offset_pos", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "aim_hud_offset_pos");
    if (!pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, "zoom_offset"))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim] = pSettings->r_fvector3(sect_name, "zoom_offset");
    else
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    strconcat(sizeof(val_name), val_name, "aim_hud_offset_rot", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "aim_hud_offset_rot");
    if (!pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, "zoom_rotate_x") && pSettings->line_exist(sect_name, "zoom_rotate_y"))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim] =
            Fvector().set(pSettings->r_float(sect_name, "zoom_rotate_x"), pSettings->r_float(sect_name, "zoom_rotate_y"), 0.f);
    else
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    strconcat(sizeof(val_name), val_name, "alt_aim_hud_offset_pos", _prefix);
    if (pSettings->line_exist(sect_name, "alt_aim_hud_offset_pos"))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim_alt] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    strconcat(sizeof(val_name), val_name, "alt_aim_hud_offset_rot", _prefix);
    if (pSettings->line_exist(sect_name, "alt_aim_hud_offset_rot"))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim_alt] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    strconcat(sizeof(val_name), val_name, "gl_hud_offset_pos", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "gl_hud_offset_pos");
    if (!pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, "grenade_zoom_offset"))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_gl] = pSettings->r_fvector3(sect_name, "grenade_zoom_offset");
    else
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_gl] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    strconcat(sizeof(val_name), val_name, "gl_hud_offset_rot", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "gl_hud_offset_rot");
    if (!pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, "grenade_zoom_rotate_x") && pSettings->line_exist(sect_name, "grenade_zoom_rotate_y"))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_gl] =
            Fvector().set(pSettings->r_float(sect_name, "grenade_zoom_rotate_x"), pSettings->r_float(sect_name, "grenade_zoom_rotate_y"), 0.f);
    else
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_gl] = READ_IF_EXISTS(pSettings, r_fvector3, sect_name, val_name, Fvector{});

    //ОГСР-специфичные параметры
    xr_strconcat(val_name, "scope_zoom_offset", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "scope_zoom_offset");
    if (pSettings->line_exist(sect_name, val_name))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim_scope] = pSettings->r_fvector3(sect_name, val_name);

    xr_strconcat(val_name, "scope_zoom_rotate_x", _prefix);
    xr_strconcat(val_name2, "scope_zoom_rotate_y", _prefix);
    if (is_16x9 && (!pSettings->line_exist(sect_name, val_name) || !pSettings->line_exist(sect_name, val_name2)))
    {
        xr_strcpy(val_name, "scope_zoom_rotate_x");
        xr_strcpy(val_name2, "scope_zoom_rotate_y");
    }
    if (pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, val_name2))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim_scope] = Fvector{pSettings->r_float(sect_name, val_name), pSettings->r_float(sect_name, val_name2)};
    //
    xr_strconcat(val_name, "scope_grenade_zoom_offset", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "scope_grenade_zoom_offset");
    if (pSettings->line_exist(sect_name, val_name))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_gl_scope] = pSettings->r_fvector3(sect_name, val_name);

    xr_strconcat(val_name, "scope_grenade_zoom_rotate_x", _prefix);
    xr_strconcat(val_name2, "scope_grenade_zoom_rotate_y", _prefix);
    if (is_16x9 && (!pSettings->line_exist(sect_name, val_name) || !pSettings->line_exist(sect_name, val_name2)))
    {
        xr_strcpy(val_name, "scope_grenade_zoom_rotate_x");
        xr_strcpy(val_name2, "scope_grenade_zoom_rotate_y");
    }
    if (pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, val_name2))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_gl_scope] = Fvector{pSettings->r_float(sect_name, val_name), pSettings->r_float(sect_name, val_name2)};
    //
    xr_strconcat(val_name, "grenade_normal_zoom_offset", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "grenade_normal_zoom_offset");
    if (pSettings->line_exist(sect_name, val_name))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim_gl_normal] = pSettings->r_fvector3(sect_name, val_name);
    else
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim_gl_normal] = m_hands_offset[m_hands_offset_pos][m_hands_offset_type_aim];

    xr_strconcat(val_name, "grenade_normal_zoom_rotate_x", _prefix);
    xr_strconcat(val_name2, "grenade_normal_zoom_rotate_y", _prefix);
    if (is_16x9 && (!pSettings->line_exist(sect_name, val_name) || !pSettings->line_exist(sect_name, val_name2)))
    {
        xr_strcpy(val_name, "grenade_normal_zoom_rotate_x");
        xr_strcpy(val_name2, "grenade_normal_zoom_rotate_y");
    }
    if (pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, val_name2))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim_gl_normal] = Fvector{pSettings->r_float(sect_name, val_name), pSettings->r_float(sect_name, val_name2)};
    else
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim_gl_normal] = m_hands_offset[m_hands_offset_rot][m_hands_offset_type_aim];
    //
    xr_strconcat(val_name, "scope_grenade_normal_zoom_offset", _prefix);
    if (is_16x9 && !pSettings->line_exist(sect_name, val_name))
        xr_strcpy(val_name, "scope_grenade_normal_zoom_offset");
    if (pSettings->line_exist(sect_name, val_name))
        m_hands_offset[m_hands_offset_pos][m_hands_offset_type_gl_normal_scope] = pSettings->r_fvector3(sect_name, val_name);

    xr_strconcat(val_name, "scope_grenade_normal_zoom_rotate_x", _prefix);
    xr_strconcat(val_name2, "scope_grenade_normal_zoom_rotate_y", _prefix);
    if (is_16x9 && (!pSettings->line_exist(sect_name, val_name) || !pSettings->line_exist(sect_name, val_name2)))
    {
        xr_strcpy(val_name, "scope_grenade_normal_zoom_rotate_x");
        xr_strcpy(val_name2, "scope_grenade_normal_zoom_rotate_y");
    }
    if (pSettings->line_exist(sect_name, val_name) && pSettings->line_exist(sect_name, val_name2))
        m_hands_offset[m_hands_offset_rot][m_hands_offset_type_gl_normal_scope] = Fvector{pSettings->r_float(sect_name, val_name), pSettings->r_float(sect_name, val_name2)};
    //

    if (useCopFirePoint) // cop configs
    {
        R_ASSERT2(pSettings->line_exist(sect_name, "fire_point") == pSettings->line_exist(sect_name, "fire_bone"), sect_name.c_str());
        R_ASSERT2(pSettings->line_exist(sect_name, "fire_point2") == pSettings->line_exist(sect_name, "fire_bone2"), sect_name.c_str());
        R_ASSERT2(pSettings->line_exist(sect_name, "shell_point") == pSettings->line_exist(sect_name, "shell_bone"), sect_name.c_str());
    }

    m_prop_flags.set(e_16x9_mode_now, is_16x9);
}

attachable_hud_item::~attachable_hud_item()
{
    IRenderVisual* v = m_model->dcast_RenderVisual();
    ::Render->model_Delete(v);
    m_model = nullptr;
}

void attachable_hud_item::load(const shared_str& sect_name)
{
    m_sect_name = sect_name;

    // Visual
    if (pSettings->line_exist(sect_name, "visual"))
    {
        m_visual_name = pSettings->r_string(sect_name, "visual");
        m_has_separated_hands = false;
    }
    else
    {
        m_visual_name = pSettings->r_string(sect_name, "item_visual");
        m_has_separated_hands = true;
    }

    ::Render->shader_option_hud_loading(true);
    m_model = smart_cast<IKinematics*>(::Render->model_Create(m_visual_name.c_str()));
    m_nlc_rimed = nullptr; // NLC
    m_model->dcast_RenderVisual()->MarkAsHot(false);
    ::Render->shader_option_hud_loading(false);

    m_attach_place_idx = READ_IF_EXISTS(pSettings, r_u16, sect_name, "attach_place_idx", 0);
    m_measures.load(sect_name, m_model);

    IKinematicsAnimated* animatedHudItem = smart_cast<IKinematicsAnimated*>(m_model);
    m_hand_motions.load(m_has_separated_hands, m_parent->Model(), animatedHudItem, sect_name);
}

// NLC: actor weapon handling speed = product of named factors per kind, set from Lua ("injury" for the
// arm injury, docs/damage_model/DESIGN_actor_damage_model.md 18.3; later e.g. an artifact bonus; total clamped 0.3..2).
// Kinds: reload (magazine / grenade-launcher reloads, shotgun tube loading) and draw (show / hide).
// Applied to the actor weapon's HUD motions, their state timing and their sounds (HudSound.cpp).
float g_nlc_hud_speed_k[NLC_SPEED_KINDS] = {1.f, 1.f, 1.f, 1.f, 1.f};
float g_nlc_hud_time_k = 1.f; // NLC Snezhnaya: FIELD without "chill" (docs/ANOMALY_VISUALS_DESIGN.md 5.12c)
static xr_map<shared_str, float> g_nlc_hud_factors[NLC_SPEED_KINDS];

bool nlc_shot_motion(LPCSTR anm_name) { return strstr(anm_name, "shot") || strstr(anm_name, "shoot"); }

void nlc_set_hud_speed_factor(u8 kind, LPCSTR name, float k)
{
    if (kind == NLC_SPEED_NONE || kind >= NLC_SPEED_KINDS)
        return;
    auto& factors = g_nlc_hud_factors[kind];
    if (fsimilar(k, 1.f))
        factors.erase(name);
    else
        factors[name] = k;
    float total = 1.f, time = 1.f;
    for (const auto& [n, f] : factors)
    {
        total *= f;
        if (xr_strcmp(n, "chill"))
            time *= f;
    }
    g_nlc_hud_speed_k[kind] = std::clamp(total, 0.3f, 2.f);
    if (kind == NLC_SPEED_FIELD)
        g_nlc_hud_time_k = std::clamp(time, 0.3f, 2.f);
}

float nlc_get_hud_speed_factor(u8 kind, LPCSTR name)
{
    if (kind == NLC_SPEED_NONE || kind >= NLC_SPEED_KINDS)
        return 1.f;
    const auto it = g_nlc_hud_factors[kind].find(name);
    return it == g_nlc_hud_factors[kind].end() ? 1.f : it->second;
}

// kind of a motion of the actor's weapon (NLC_SPEED_NONE for other items, other owners and other motions)
u8 nlc_actor_motion_kind(const CHudItem* item, LPCSTR anm_name)
{
    if (!item || !smart_cast<CWeapon*>(&item->object()) || item->object().H_Parent() != Actor())
        return NLC_SPEED_NONE;
    // show / hide first: the pistol's empty holster motion is "anim_close"
    if (strstr(anm_name, "show") || strstr(anm_name, "hide") || strstr(anm_name, "draw") || strstr(anm_name, "holster") || !xr_strcmp(anm_name, "anim_close"))
        return NLC_SPEED_DRAW;
    if (strstr(anm_name, "reload") || strstr(anm_name, "_open") || strstr(anm_name, "add_cartridge") || strstr(anm_name, "_close"))
        return NLC_SPEED_RELOAD;
    return NLC_SPEED_NONE;
}

// NLC flytrap: the reload / draw factor of a weapon motion, times the field factor that covers every motion of any item
// in the actor's hands (knife strikes, grenade and bolt throws, binoculars)
float nlc_actor_motion_speed_k(const CHudItem* item, LPCSTR anm_name)
{
    const u8 kind = nlc_actor_motion_kind(item, anm_name);
    float k = nlc_hud_speed_k(kind);
    if (kind == NLC_SPEED_DRAW)
        k *= item->nlc_draw_k(); // NLC: the weapon's own draw speed ( draw_speed_k x mass factor ), kind DRAW implies item
    if (item && item->object().H_Parent() == Actor())
        k *= nlc_field_k(nlc_shot_motion(anm_name));
    return k;
}

// NLC flytrap (docs/ANOMALY_DESIGN.md 23): the actor's fire rate follows the field factor like the shot clips do
float nlc_actor_fire_interval_k(const CHudItem* item)
{
    if (!item || item->object().H_Parent() != Actor())
        return 1.f;
    return 1.f / std::max(g_nlc_hud_time_k, 0.1f);
}

namespace
{
struct nlc_scale_blends : public IterateBlendsCallback
{
    float ratio;
    void operator()(CBlend& B) override
    {
        if (B.blend_state() != CBlend::eFREE_SLOT && B.speed > 0.f)
            B.speed *= ratio;
    }
};
} // namespace

void nlc_scale_running_blends(IKinematicsAnimated* ka, float ratio)
{
    if (!ka)
        return;
    nlc_scale_blends scale;
    scale.ratio = ratio;
    ka->LL_IterateBlends(scale);
}

// NLC flytrap (docs/ANOMALY_DESIGN.md 25): every hands motion starts at the field factor of its moment (anim_play,
// script_anim_play); walking into or out of a Flytrap rescales what already runs. Once per frame for the hands and the
// scripted motion (its item model and end time); each CHudItem rescales only its own item model, end time and marks.
void player_hud::nlc_follow_field_factor()
{
    if (m_nlc_hands_field_frame == Device.dwFrame)
        return;
    m_nlc_hands_field_frame = Device.dwFrame;
    const float cur = nlc_hud_speed_k(NLC_SPEED_FIELD);
    const float time = g_nlc_hud_time_k;
    if (m_nlc_hands_field_k <= 0.f || m_nlc_hands_time_k <= 0.f ||
        (_abs(cur - m_nlc_hands_field_k) < 0.005f * m_nlc_hands_field_k && _abs(time - m_nlc_hands_time_k) < 0.005f * m_nlc_hands_time_k))
        return;
    const float ratio = cur / m_nlc_hands_field_k;
    const float shot_ratio = time / m_nlc_hands_time_k;
    m_nlc_hands_field_k = cur;
    m_nlc_hands_time_k = time;

    const attachable_hud_item* gun = attached_item(0);
    const float hands_ratio = gun && gun->m_parent_hud_item && gun->m_parent_hud_item->nlc_shot_runs() ? shot_ratio : ratio;
    nlc_scale_running_blends(m_model, hands_ratio);
    if (m_model_2 && m_model_2 != m_model) // separated hands
        nlc_scale_running_blends(m_model_2, hands_ratio);
    if (script_anim_item_model)
        nlc_scale_running_blends(script_anim_item_model, ratio);
    for (auto& e : script_anim_blends)
        if (e.base_speed > 0.f)
            e.base_speed *= ratio;

    const u32 now = Device.dwTimeGlobal;
    if (script_free_part != u8(-1) && script_free_end > now)
        script_free_end = now + iFloor(float(script_free_end - now) / ratio);
    if (script_anim_part != u8(-1) && m_bStopAtEndAnimIsRunning && script_anim_end > now)
        script_anim_end = now + iFloor(float(script_anim_end - now) / ratio);
}

// NLC pass 3 (docs/GAIT_CLOCK_DESIGN.md 12.2 B, C): the hands' moving / sprint loop (the main item's idle_moving / idle_sprint
// clip, or a scripted motion whose section has hud_follow_gait = true, e.g. sivol_sprint_hands) and the movement layers
// play at the gait cadence factor (slower tired / loaded, faster with speed buffs). Each motion starts at its authored
// speed (serial change), then its running blends are rescaled by the ratio of the smoothed factor; other motions
// (reload, draw) are never touched. Once per frame, here only (not per item: a second item would scale twice).
void player_hud::nlc_follow_gait()
{
    if (m_nlc_gait_frame == Device.dwFrame)
        return;
    m_nlc_gait_frame = Device.dwFrame;

    const auto& B = nlc_gait::bob_config();
    const float target = nlc_gait::hud_move_k();
    // exponential, frame-rate independent: about 95% settled after hud_k_smooth
    m_nlc_gait_k += (target - m_nlc_gait_k) * (1.f - expf(-3.f * Device.fTimeDelta / std::max(B.hud_k_smooth, 0.01f)));

    // movement layers: speed every frame, and re-selected when the gait stops / starts with the keys held
    const bool layers_moving = nlc_gait::hud_moving();
    if (layers_moving != m_nlc_layers_moving)
    {
        m_nlc_layers_moving = layers_moving;
        updateMovementLayerState();
    }
    for (movement_layer* L : m_movement_layers)
        if (L && L->anm && L->active)
            L->anm->Speed() = L->m_nlc_base_speed * m_nlc_gait_k;

    // the main item's loop and an empty-hands scripted loop keep separate records (owner, motion serial, applied factor),
    // so a scripted clip in between does not reset the item loop's factor (its blends keep the speed they were given)
    CHudItem* item = m_attached_items[0] ? m_attached_items[0]->m_parent_hud_item : nullptr;
    if (script_anim_part != u8(-1))
    {
        // only with empty hands: a one-hand clip next to an item would scale that item's blends on the shared model
        if (!m_nlc_script_follow_gait || m_attached_items[0] || m_attached_items[1])
            return;
        if (m_nlc_script_serial != m_nlc_script_rec_serial)
        {
            m_nlc_script_rec_serial = m_nlc_script_serial;
            m_nlc_script_k = 1.f; // the motion started at its authored speed
        }
        if (_abs(m_nlc_gait_k - m_nlc_script_k) < 0.002f * m_nlc_script_k)
            return;
        const float ratio = m_nlc_gait_k / m_nlc_script_k;
        m_nlc_script_k = m_nlc_gait_k;
        nlc_scale_running_blends(m_model, ratio);
        if (m_model_2 && m_model_2 != m_model)
            nlc_scale_running_blends(m_model_2, ratio);
        if (script_anim_item_model)
            nlc_scale_running_blends(script_anim_item_model, ratio);
        for (auto& e : script_anim_blends)
            if (e.base_speed > 0.f)
                e.base_speed *= ratio;
        return;
    }
    if (!item || item->object().H_Parent() != Actor() || !item->nlc_is_move_loop())
        return;
    if (item != m_nlc_move_owner || item->m_nlc_motion_serial != m_nlc_move_serial)
    {
        m_nlc_move_owner = item;
        m_nlc_move_serial = item->m_nlc_motion_serial;
        m_nlc_move_k = 1.f; // the motion started at its authored speed
    }
    if (_abs(m_nlc_gait_k - m_nlc_move_k) < 0.002f * m_nlc_move_k)
        return;
    const float ratio = m_nlc_gait_k / m_nlc_move_k;
    m_nlc_move_k = m_nlc_gait_k;
    nlc_scale_running_blends(m_model, ratio);
    if (m_model_2 && m_model_2 != m_model && !m_attached_items[1]) // separated hands, nothing in the left one
        nlc_scale_running_blends(m_model_2, ratio);
    if (m_attached_items[0]->m_model)
        nlc_scale_running_blends(m_attached_items[0]->m_model->dcast_PKinematicsAnimated(), ratio);
}

u32 attachable_hud_item::anim_play(const shared_str& anm_name_b, BOOL bMixIn, const CMotionDef*& md, bool randomAnim, float speed)
{
    R_ASSERT(strstr(anm_name_b.c_str(), "anm_") == anm_name_b.c_str() || strstr(anm_name_b.c_str(), "anim_") == anm_name_b.c_str());
    string256 anim_name_r;
    bool is_16x9 = UI()->is_widescreen();
    xr_sprintf(anim_name_r, "%s%s", anm_name_b.c_str(), ((m_attach_place_idx == 1) && is_16x9) ? "_16x9" : "");

    player_hud_motion* anm = m_hand_motions.find_motion(anim_name_r);
    ASSERT_FMT(anm, "model [%s] has no motion alias defined [%s]", m_visual_name.c_str(), anim_name_r);
    ASSERT_FMT(anm->m_animations.size(), "model [%s] has no motion defined in motion_alias [%s]", m_visual_name.c_str(), anim_name_r);

    u8 rnd_idx = 0;

    if (randomAnim)
        rnd_idx = (u8)Random.randI(anm->m_animations.size());

    const motion_descr& M = anm->m_animations[rnd_idx];

    if (speed == 1.f)
        speed = anm->params.speed_k;

    // NLC: handling speed factors (reload, draw); the returned length follows, so weapon states stay in sync
    speed *= nlc_actor_motion_speed_k(m_parent_hud_item, anm_name_b.c_str());

    IKinematicsAnimated* ka = m_model->dcast_PKinematicsAnimated();
    u32 ret = g_player_hud->anim_play(m_attach_place_idx, anm->params, M, bMixIn, md, speed, m_has_separated_hands, ka);

    if (ka)
    {
        MotionID M2;

        if (anm->m_base_name != anm->m_additional_name)
        {
            u8 rnd_idx2 = 0;

            if (randomAnim)
                rnd_idx2 = (u8)Random.randI(anm->m_additional_animations.size());

            motion_descr& additional = anm->m_additional_animations[rnd_idx2];

            if (bDebug)
                Msg("playing item animation [%s]", additional.name.c_str());

            M2 = ka->ID_Cycle_Safe(additional.name);
        }
        else
        {
            shared_str item_anm_name = M.name;

            if (bDebug)
                Msg("playing item animation [%s]", item_anm_name.c_str());

            M2 = ka->ID_Cycle_Safe(item_anm_name);
        }
        
        if (!M2.valid())
            M2 = ka->ID_Cycle_Safe("idle");
        
        R_ASSERT3(M2.valid(), "model has no motion [idle] ", m_visual_name.c_str());

        if (m_has_separated_hands)
        {
            u16 root_id = m_model->LL_GetBoneRoot();
            CBoneInstance& root_binst = m_model->LL_GetBoneInstance(root_id);
            root_binst.set_callback_overwrite(TRUE);
            root_binst.mTransform.identity();
        }

        u16 pc = ka->partitions().count();
        for (u16 pid = 0; pid < pc; ++pid)
        {
            CBlend* B = ka->PlayCycle(pid, M2, bMixIn);
            R_ASSERT(B);
            B->speed *= speed;
            B->timeCurrent = CalculateMotionStartSeconds(anm->params.start_k, B->timeTotal);
        }

        m_model->CalculateBones_Invalidate();
    }

    R_ASSERT2(m_parent_hud_item, "parent hud item is NULL");
    CPhysicItem& parent_object = m_parent_hud_item->object();

    if (parent_object.H_Parent() == Level().CurrentControlEntity())
    {
        CActor* current_actor = smart_cast<CActor*>(Level().CurrentControlEntity());
        VERIFY(current_actor);

        string_path ce_path, anm_name;
        xr_strconcat(anm_name, "camera_effects\\weapon\\", M.eff_name ? M.eff_name : M.name.c_str(), ".anm");
        if (FS.exist(ce_path, "$game_anims$", anm_name))
        {
            current_actor->Cameras().RemoveCamEffector(eCEWeaponAction);

            CAnimatorCamEffector* e = xr_new<CAnimatorCamEffector>();
            e->SetType(eCEWeaponAction);
            e->SetHudAffect(false);
            e->SetCyclic(false);
            e->Start(anm_name);
            current_actor->Cameras().AddCamEffector(e);
        }
    }
    return ret;
}

player_hud::player_hud()
{
    m_transform.identity();
    m_transform_2.identity();
    m_nlc_anchors = xr_new<CNlcHudAnchors>(); // NLC: HUD anchors

    script_anim_part = u8(-1);
    script_anim_offset_factor = 0.f;
    m_item_pos.identity();
    script_override_arms = false;
    script_override_item = false;

    if (pSettings->section_exist("hud_movement_layers"))
    {
        m_movement_layers.reserve(move_anms_end);

        for (int i = 0; i < move_anms_end; i++)
        {
            movement_layer* anm = xr_new<movement_layer>();

            char temp[20];
            string512 tmp;
            strconcat(sizeof(temp), temp, "movement_layer_", std::to_string(i).c_str());
            R_ASSERT2(pSettings->line_exist("hud_movement_layers", temp), make_string("Missing definition for [hud_movement_layers] %s", temp));
            LPCSTR layer_def = pSettings->r_string("hud_movement_layers", temp);
            R_ASSERT2(_GetItemCount(layer_def) > 0, make_string("Wrong definition for [hud_movement_layers] %s", temp));

            _GetItem(layer_def, 0, tmp);
            anm->Load(tmp);
            _GetItem(layer_def, 1, tmp);
            anm->anm->Speed() = (atof(tmp) ? atof(tmp) : 1.f);
            anm->m_nlc_base_speed = anm->anm->Speed(); // NLC pass 3
            _GetItem(layer_def, 2, tmp);
            anm->m_power = (atof(tmp) ? atof(tmp) : 1.f);
            m_movement_layers.push_back(anm);
        }
    }
}

player_hud::~player_hud()
{
    xr_delete(m_nlc_anchors); // NLC: before the models it reads bones from

    if (m_model)
    {
        IRenderVisual* v = m_model->dcast_RenderVisual();
        ::Render->model_Delete(v);
        m_model = nullptr;
    }
    if (m_model_2)
    {
        IRenderVisual* v2 = m_model_2->dcast_RenderVisual();
        ::Render->model_Delete(v2);
        m_model_2 = nullptr;
    }

    auto it = m_pool.begin();
    auto it_e = m_pool.end();
    for (; it != it_e; ++it)
    {
        attachable_hud_item* a = *it;
        xr_delete(a);
    }
    m_pool.clear();

    delete_data(m_script_layers);
    delete_data(m_movement_layers);
}

void player_hud::load(const shared_str& player_hud_sect, bool force)
{
    if (!force && player_hud_sect == m_sect_name)
        return;

    if (script_override_arms) return;

    const bool b_reload = m_model != nullptr || m_model_2 != nullptr;
    script_anim_blends.clear(); // E-1: the blends belong to the models deleted below
    script_free_part = u8(-1);
    m_nlc_rimed[0] = m_nlc_rimed[1] = nullptr; // NLC: in the pool they are whole again
    if (m_model)
    {
        IRenderVisual* v = m_model->dcast_RenderVisual();
        ::Render->model_Delete(v);
        m_model = nullptr;
    }
    if (m_model_2)
    {
        IRenderVisual* v = m_model_2->dcast_RenderVisual();
        ::Render->model_Delete(v);
        m_model_2 = nullptr;
    }

    if (!pSettings->line_exist(player_hud_sect, "visual"))
        return;

    m_sect_name = player_hud_sect;
    const char* model_name = pSettings->r_string(player_hud_sect, "visual");

    ::Render->shader_option_hud_loading(true);
    m_model = smart_cast<IKinematicsAnimated*>(::Render->model_Create(model_name));
    const char* model_name_2 = READ_IF_EXISTS(pSettings, r_string, player_hud_sect, "visual_2", model_name);
    m_model_2 = smart_cast<IKinematicsAnimated*>(::Render->model_Create(model_name_2));
    ::Render->shader_option_hud_loading(false);

    u16 l_arm = m_model->dcast_PKinematics()->LL_BoneID("l_clavicle");
    ASSERT_FMT(l_arm != BI_NONE, "[%s]: bone [%s] not found in sect [%s] visual [%s]", __FUNCTION__, "l_clavicle", m_sect_name.c_str(), model_name);
    u16 r_arm = m_model_2->dcast_PKinematics()->LL_BoneID("r_clavicle");
    ASSERT_FMT(r_arm != BI_NONE, "[%s]: bone [%s] not found in sect [%s] visual [%s]", __FUNCTION__, "r_clavicle", m_sect_name.c_str(), model_name_2);

    u16 r_finger0 = m_model->dcast_PKinematics()->LL_BoneID("r_finger0");
    ASSERT_FMT(r_finger0 != BI_NONE, "[%s]: bone [%s] not found in sect [%s] visual [%s]", __FUNCTION__, "r_finger0", m_sect_name.c_str(), model_name);
    u16 r_finger01 = m_model->dcast_PKinematics()->LL_BoneID("r_finger01");
    ASSERT_FMT(r_finger01 != BI_NONE, "[%s]: bone [%s] not found in sect [%s] visual [%s]", __FUNCTION__, "r_finger01", m_sect_name.c_str(), model_name);
    u16 r_finger02 = m_model->dcast_PKinematics()->LL_BoneID("r_finger02");
    ASSERT_FMT(r_finger02 != BI_NONE, "[%s]: bone [%s] not found in sect [%s] visual [%s]", __FUNCTION__, "r_finger02", m_sect_name.c_str(), model_name);

    m_model->dcast_PKinematics()->LL_GetBoneInstance(r_finger0).set_callback(bctCustom, Thumb0Callback, this);
    m_model->dcast_PKinematics()->LL_GetBoneInstance(r_finger01).set_callback(bctCustom, Thumb01Callback, this);
    m_model->dcast_PKinematics()->LL_GetBoneInstance(r_finger02).set_callback(bctCustom, Thumb02Callback, this);

    // hides the unused arm meshes
    m_model->dcast_PKinematics()->LL_SetBoneVisible(l_arm, FALSE, TRUE);
    m_model_2->dcast_PKinematics()->LL_SetBoneVisible(r_arm, FALSE, TRUE);

    if (m_nlc_anchors) // NLC: HUD anchors follow the new arm models
        m_nlc_anchors->bind(m_sect_name, m_model->dcast_PKinematics(), m_model_2->dcast_PKinematics());

    m_ancors.clear();
    for (const auto& [key, _bone] : pSettings->r_section(player_hud_sect).Data)
    {
        if (strstr(key.c_str(), "ancor_") == key.c_str())
        {
            m_ancors.push_back(m_model->dcast_PKinematics()->LL_BoneID(_bone));
        }
    }

    //	Msg("hands visual changed to[%s] [%s] [%s]", model_name.c_str(), b_reload?"R":"", m_attached_items[0]?"Y":"");

    if (!b_reload)
    {
        m_model->PlayCycle("hand_idle_doun");
        m_model_2->PlayCycle("hand_idle_doun");
    }
    else
    {
        if (m_attached_items[1])
            m_attached_items[1]->m_parent_hud_item->on_a_hud_attach();

        if (m_attached_items[0])
            m_attached_items[0]->m_parent_hud_item->on_a_hud_attach();
    }
    m_model->dcast_PKinematics()->CalculateBones_Invalidate();
    m_model->dcast_PKinematics()->CalculateBones(TRUE);
    m_model_2->dcast_PKinematics()->CalculateBones_Invalidate();
    m_model_2->dcast_PKinematics()->CalculateBones(TRUE);

    m_model->dcast_RenderVisual()->MarkAsHot(true);
    m_model_2->dcast_RenderVisual()->MarkAsHot(true);
}

bool player_hud::render_item_ui_query()
{
    bool res = false;
    if (m_attached_items[0])
        res |= m_attached_items[0]->render_item_ui_query();

    if (m_attached_items[1])
        res |= m_attached_items[1]->render_item_ui_query();

    if (m_nlc_anchors && m_model && m_model_2) // NLC: HUD anchors
        res |= m_nlc_anchors->render_query();

    return res;
}

void player_hud::render_item_ui()
{
    IUIRender::ePointType bk = UI()->m_currentPointType;
    UI()->m_currentPointType = IUIRender::pttLIT;
    UIRender->CacheSetCullMode(IUIRender::cmNONE);

    // NLC: the stage may now run for the anchors alone, so each item draws only when it asked to (an elite detector
    // that is not working would draw its stale screen)
    if (m_attached_items[0] && m_attached_items[0]->render_item_ui_query())
        m_attached_items[0]->render_item_ui();

    if (m_attached_items[1] && m_attached_items[1]->render_item_ui_query())
        m_attached_items[1]->render_item_ui();

    // NLC: HUD anchors (docs/HAND_STATUS_DESIGN.md 3.4), same point type, culling and HUD projection as the items' UI
    if (m_nlc_anchors && m_model && m_model_2)
        m_nlc_anchors->render(m_transform, m_model->dcast_PKinematics(), m_transform_2, m_model_2->dcast_PKinematics());

    UIRender->CacheSetCullMode(IUIRender::cmCCW);
    UI()->m_currentPointType = bk;
}

void player_hud::render_hud(u32 context_id, IRenderable* root)
{
    //if (!m_attached_items[0] && !m_attached_items[1])
    //    return;

	bool b_r0 = ((m_attached_items[0] && m_attached_items[0]->need_renderable()) || script_anim_part == 0 || script_anim_part == 2 || script_free_part == 0);
    bool b_r1 = ((m_attached_items[1] && m_attached_items[1]->need_renderable()) || script_anim_part == 1 || script_anim_part == 2 || script_free_part == 1);

    if (!b_r0 && !b_r1)
        return;

    bool b_has_hands =
        (m_attached_items[0] && m_attached_items[0]->m_has_separated_hands) || (m_attached_items[1] && m_attached_items[1]->m_has_separated_hands) || script_anim_item_model;

    if ((b_has_hands || script_anim_part != u8(-1)) && Device.dwFrame >= script_anim_hands_show_frame)
    {
        // NLC (LOOT_INTERACTION_DESIGN 18): with nothing held, an arm no clip animates is not drawn. It kept the last
        // pose it had (the bind pose after a load, a frozen sprint pose) and showed beside a one-hand clip.
        const bool nlc_no_items = !m_attached_items[0] && !m_attached_items[1];
        if (!nlc_no_items || nlc_hand_drawn(0))
        {
            ::Render->add_Visual(context_id, root, m_model->dcast_RenderVisual(), m_transform);
            m_nlc_part_frame[0] = Device.dwFrame;
            if (m_nlc_anchors)
                m_nlc_anchors->arm_drawn(0); // NLC: anchors on this arm may draw
        }

        if (!nlc_no_items || nlc_hand_drawn(1))
        {
            ::Render->add_Visual(context_id, root, m_model_2->dcast_RenderVisual(), m_transform_2);
            m_nlc_part_frame[1] = Device.dwFrame;
            if (m_nlc_anchors)
                m_nlc_anchors->arm_drawn(1);
        }
    }

    if (!script_override_item) // можно скрывать предметы в руках во время скриптовой анимаии, но выглядит кривовато
    {
        if (m_attached_items[0])
            m_attached_items[0]->render(context_id, root), m_nlc_part_frame[2] = Device.dwFrame;

        if (m_attached_items[1])
            m_attached_items[1]->render(context_id, root), m_nlc_part_frame[3] = Device.dwFrame;
    }

    if (b_has_hands)
    {
        // NLC: not on the clip's first frames, before the hands and m_item_pos follow the new clip
        if (script_anim_item_model && Device.dwFrame >= script_anim_item_show_frame)
        {
            ::Render->add_Visual(context_id, root, script_anim_item_model->dcast_RenderVisual(), m_item_pos);
        }
    }
}

void player_hud::render_script_item_only(u32 context_id, IRenderable* root)
{
    if (script_anim_item_model && Device.dwFrame >= script_anim_item_show_frame)
        ::Render->add_Visual(context_id, root, script_anim_item_model->dcast_RenderVisual(), m_item_pos);
}

#include "../xr_3da/motion.h"

u32 player_hud::motion_length(const shared_str& anim_name, const shared_str& hud_name, const CMotionDef*& md, float speed)
{
    attachable_hud_item* pi = create_hud_item(hud_name);
    player_hud_motion* pm = pi->find_motion(anim_name);
    if (!pm)
        return 100; // ms TEMPORARY
    ASSERT_FMT(pm, "hudItem model [%s] has no motion with alias [%s]", hud_name.c_str(), anim_name.c_str());
    return motion_length(pm->params, pm->m_animations[0], md, pi->m_has_separated_hands ? m_model : smart_cast<IKinematicsAnimated*>(pi->m_model), speed == 1.f ? pm->params.speed_k : speed);
}

u32 player_hud::motion_length(const motion_params& P, const motion_descr& M, const CMotionDef*& md, IKinematicsAnimated* itemModel, float speed)
{
    IKinematicsAnimated* model = itemModel;

    // Msg("~~[%s] model->LL_GetMotionDef [%s] [%s], hasHands = [%u]", __FUNCTION__, M.name.c_str(), model->dcast_RenderVisual()->getDebugName().c_str(), hasHands);

    md = model->LL_GetMotionDef(M.mid);
    VERIFY(md);
    if (md->flags & esmStopAtEnd)
    {
        CMotion* motion = model->LL_GetRootMotion(M.mid);

        auto fStartFromTime = CalculateMotionStartSeconds(P.start_k, motion->GetLength());

        if (speed >= 0.0f)
            return iFloor(0.5f + 1000.f * (motion->GetLength() - fStartFromTime) / (md->Speed() * speed) * P.stop_k);
        else
            return iFloor(0.5f + 1000.f * (fStartFromTime) / (md->Speed() * abs(speed)) * P.stop_k);
    }
    return 0;
}

bool player_hud::nlc_part(u32 i, IKinematics*& K, Fmatrix& X, shared_str& name)
{
    if (i > 3 || !m_nlc_part_frame[i] || Device.dwFrame > m_nlc_part_frame[i] + 1) // drawn in the last picture
        return false;
    if (i < 2)
    {
        IKinematicsAnimated* const M = i ? m_model_2 : m_model;
        K = M ? M->dcast_PKinematics() : nullptr;
        X = i ? m_transform_2 : m_transform;
        name = m_sect_name;
        return !!K;
    }
    const attachable_hud_item* const I = m_attached_items[i - 2];
    if (!I || !I->m_model)
        return false;
    K = I->m_model;
    X = I->m_item_transform;
    name = I->m_visual_name;
    return true;
}

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.11c E ): chilled, his gloves and sleeves get rime, and the case of his watch; its display and glass stay clear ( dxRender_Visual::nlc_set_eaten )
void player_hud::nlc_rime_update()
{
    const bool on = Actor() && Actor()->nlc_rime() != 0.f;
    IRenderVisual* const hands[2] = {m_model ? m_model->dcast_RenderVisual() : nullptr, m_model_2 ? m_model_2->dcast_RenderVisual() : nullptr};
    for (int i = 0; i < 2; ++i)
    {
        const u32 coat = on ? IRenderVisual::nlcFrosted : Actor() && Actor()->nlc_soot() > 0.f ? IRenderVisual::nlcBurnt : IRenderVisual::nlcWhole;
        IRenderVisual* const want = coat != IRenderVisual::nlcWhole ? hands[i] : nullptr;
        if (m_nlc_rimed[i] == want && (!want || m_nlc_coat[i] == coat))
            continue;
        if (hands[i])
        {
            if (want && m_nlc_rimed[i] == want) // from one coat to the other: not every part has both
                hands[i]->nlc_set_eaten(IRenderVisual::nlcWhole);
            hands[i]->nlc_set_eaten(coat);
        }
        m_nlc_rimed[i] = want;
        m_nlc_coat[i] = coat;
    }
    // and whatever he holds. One he puts away keeps it until he holds it again; lenses, glass and screens have shaders of their own and stay clear
    for (attachable_hud_item* item : m_attached_items)
    {
        IRenderVisual* const model = item && item->m_model ? item->m_model->dcast_RenderVisual() : nullptr;
        IRenderVisual* const want = on ? model : nullptr;
        if (!model || item->m_nlc_rimed == want)
            continue;
        model->nlc_set_eaten(want ? IRenderVisual::nlcFrosted : IRenderVisual::nlcWhole);
        item->m_nlc_rimed = want;
    }
}

void player_hud::update(const Fmatrix& cam_trans)
{
    nlc_rime_update();
    //Костыли для правильной работы системы коллизии худа. Это всё плохо и надо будет как-то переделать в будущем. Здесь два апдейта худа подряд делаются для того, чтобы менеджер
    //коллизи мог получить координаты ствола в обычном режиме, из которых уже будет делаться рейтрейс. skip_updated_frame тоже к этому относится.
    nlc_follow_field_factor(); // NLC flytrap (frame-guarded: this function calls itself once more)
    nlc_follow_gait(); // NLC pass 3 (frame-guarded)
    if (m_nlc_anchors)
        m_nlc_anchors->update(); // NLC: HUD anchors' UI (frame-guarded)

    static bool need_update_collision{};
    need_update_collision = !need_update_collision;
    bool need_update_collision_local = need_update_collision;
    if (need_update_collision)
        this->update(cam_trans);

    Fmatrix trans = cam_trans;
    Fmatrix trans_b = cam_trans;
    
    auto attach_pos = [this](size_t part) {
        if (m_attached_items[part])
            return m_attached_items[part]->hands_attach_pos();
        else if (m_attached_items[!part])
            return m_attached_items[!part]->hands_attach_pos();
        else
            return Fvector{};
    };
    auto attach_rot = [this](size_t part) {
        if (m_attached_items[part])
            return m_attached_items[part]->hands_attach_rot();
        else if (m_attached_items[!part])
            return m_attached_items[!part]->hands_attach_rot();
        else
            return Fvector{};
    };

    Fvector m1pos = attach_pos(0);
    Fvector m1rot = attach_rot(0);

    Fvector m2pos = attach_pos(1);
    Fvector m2rot = attach_rot(1);

    Fmatrix trans_2 = trans;

    if (m_attached_items[0])
        m_attached_items[0]->m_parent_hud_item->UpdateHudAdditional(trans, need_update_collision_local);

    if (m_attached_items[1])
    {
        m_attached_items[1]->m_parent_hud_item->UpdateHudAdditional(trans_2, need_update_collision_local);
        if (!m_attached_items[0])
            trans = trans_2;
    }
    else
        trans_2 = trans;

    const bool nlc_no_items = !m_attached_items[0] && !m_attached_items[1];
    // NLC (WATCH_DISPLAY_DESIGN 7.19): with nothing in the hands the stance changes still start the crouch clips
    // (frame-guarded in nlc_gunplay; an item calls it from UpdateHudAdditional while held)
    if (need_update_collision_local)
    {
        if (const CActor* A = Actor(); A && nlc_no_items)
        {
            const u32 ms = A->MovingState();
            const u8 stance = (ms & ACTOR_DEFS::mcCrouch) ? ((ms & ACTOR_DEFS::mcAccel) ? 2 : 1) : 0;
            // an item may not have fed the stance while held: the first empty frame only takes it, no late clip
            if (nlc_was_empty)
                nlc_gunplay::on_stance(stance, 1.f, 1.f);
            else
                nlc_gunplay::prime_stance(stance);
        }
        nlc_was_empty = nlc_no_items;
    }
    if (nlc_no_items && script_anim_part != u8(-1))
    {
        // NLC (LOOT_INTERACTION_DESIGN 18): empty hands, each arm takes the offset of the clip it runs (main or free slot).
        // An arm drawn on the last frame eases to a new offset (the sprint pose's offset differs from the pickup's by
        // ~0.24 m, and the arm jumped by that much); an arm that was not drawn takes it at once.
        for (u8 h = 0; h < 2; ++h)
        {
            if (!nlc_hand_drawn(h))
                continue;
            const Fvector* target = script_free_part == h ? script_free_offset : script_anim_offset;
            if (!nlc_hand_was_drawn(h))
            {
                nlc_hand_offs[h][0] = target[0];
                nlc_hand_offs[h][1] = target[1];
            }
            else if (need_update_collision_local)
            {
                const float k = 1.f - std::exp(-Device.fTimeDelta / 0.08f);
                nlc_hand_offs[h][0].lerp(nlc_hand_offs[h][0], target[0], k);
                nlc_hand_offs[h][1].lerp(nlc_hand_offs[h][1], target[1], k);
            }
            if (need_update_collision_local)
                nlc_hand_frame[h] = Device.dwFrame;
        }
        m1pos = nlc_hand_offs[0][0];
        m1rot = nlc_hand_offs[0][1];
        m2pos = nlc_hand_offs[1][0];
        m2rot = nlc_hand_offs[1][1];
        trans = trans_b;
        trans_2 = trans_b;
        // NLC (WATCH_DISPLAY_DESIGN 7.15, 7.19): a clip with nothing in the hands sways with the view and takes the crouch
        // clips like one with a weapon, on every drawn arm (collision pass only: that is the final transform, as for
        // CHudItem::UpdateHudAdditional)
        if (need_update_collision_local)
        {
            const bool d0 = nlc_hand_drawn(0), d1 = nlc_hand_drawn(1);
            if (d0 || d1)
            {
                const Fvector d = nlc_empty_inertion(trans_b);
                Fmatrix clip;
                const bool has_clip = nlc_gunplay::clip_xform(false, 1.f, clip);
                if (d0)
                {
                    trans.c.add(d);
                    if (has_clip)
                        trans.mulB_43(clip);
                }
                if (d1)
                {
                    trans_2.c.add(d);
                    if (has_clip)
                        trans_2.mulB_43(clip);
                }
            }
        }
    }
    else
    {
        // override hand offset for single hand animation
        if (script_anim_part == 2 || (script_anim_part && !m_attached_items[0] && !m_attached_items[1]))
        {
            m1pos = script_anim_offset[0];
            m2pos = script_anim_offset[0];
            m1rot = script_anim_offset[1];
            m2rot = script_anim_offset[1];

            trans = trans_b;
            trans_2 = trans_b;
        }
        else if (script_anim_offset_factor != 0.f)
        {
            Fvector& hand_pos = script_anim_part == 0 ? m1pos : m2pos;
            Fvector& hand_rot = script_anim_part == 0 ? m1rot : m2rot;

            hand_pos.lerp(script_anim_part == 0 ? m1pos : m2pos, script_anim_offset[0], script_anim_offset_factor);
            hand_rot.lerp(script_anim_part == 0 ? m1rot : m2rot, script_anim_offset[1], script_anim_offset_factor);

            if (script_anim_part == 0)
            {
                trans_b.inertion(trans, script_anim_offset_factor);
                trans = trans_b;
            }
            else
            {
                trans_b.inertion(trans_2, script_anim_offset_factor);
                trans_2 = trans_b;
                // NLC (WATCH_DISPLAY_DESIGN 7.15): the blend toward the camera drops the weapon's inertia from the left arm
                // (the blend keeps (1 - f) of it); add back the f share so the arm sways with the weapon through the clip
                // (trans_2 came from item 1 when there is one, else from item 0: take the delta from the same item)
                attachable_hud_item* nlc_src = m_attached_items[1] ? m_attached_items[1] : m_attached_items[0];
                if (need_update_collision_local && nlc_src)
                {
                    trans_2.c.mad(nlc_src->m_parent_hud_item->NlcInertDelta(), script_anim_offset_factor);
                    // 7.19: the same for the authored HUD clips (crouch, flinch): the blend kept (1 - f) of them
                    Fmatrix clip;
                    if (nlc_src->m_parent_hud_item->NlcClipXform(clip))
                    {
                        Fmatrix share;
                        share.identity();
                        share.inertion(clip, 1.f - script_anim_offset_factor); // identity * (1 - f) + clip * f
                        trans_2.mulB_43(share);
                    }
                }
            }
        }
    }

    // override hand offset for single hand animation
    m1rot.mul(PI / 180.f);
    m_attach_offset.setHPB(m1rot.x, m1rot.y, m1rot.z);
    m_attach_offset.translate_over(m1pos);

    m2rot.mul(PI / 180.f);
    m_attach_offset_2.setHPB(m2rot.x, m2rot.y, m2rot.z);
    m_attach_offset_2.translate_over(m2pos);

    if (need_update_collision_local)
    {
        if (m_attached_items[0] && m_attached_items[0]->m_parent_hud_item->HudBobbingAllowed())
        {
            // m_bobbing привазан к айтему только что б получить zoom factor. Зумится может только основной предмет в руках потому можно считать только по нему
            m_attached_items[0]->m_parent_hud_item->m_bobbing->Update(m_attach_offset, m_attach_offset_2);
        }
        // NLC: low-psy hand shake, independent of the bobbing setting
        if (m_attached_items[0])
            m_attached_items[0]->m_parent_hud_item->m_bobbing->NlcPsyShake(m_attach_offset, m_attach_offset_2);
        else if (nlc_no_items) // NLC (WATCH_DISPLAY_DESIGN 7.19): the hands shake with nothing in them too
            nlc_empty_psy_shake(m_attach_offset, m_attach_offset_2);
    }

    m_transform.mul(trans, m_attach_offset);
    m_transform_2.mul(trans_2, m_attach_offset_2);

    bool hasHands = (m_attached_items[0] && m_attached_items[0]->m_has_separated_hands) || (m_attached_items[1] && m_attached_items[1]->m_has_separated_hands);
    // NLC (LOOT_INTERACTION_DESIGN 18): also while an empty-hand clip runs, so those clips advance here every frame like
    // clips with an item model, not only when the renderer calculates the bones
    if (hasHands || script_anim_item_model || script_anim_part != u8(-1))
    {
        m_model->UpdateTracks();
        m_model->dcast_PKinematics()->CalculateBones_Invalidate();
        m_model->dcast_PKinematics()->CalculateBones(TRUE);

        m_model_2->UpdateTracks();
        m_model_2->dcast_PKinematics()->CalculateBones_Invalidate();
        m_model_2->dcast_PKinematics()->CalculateBones(TRUE);       
    }

    for (script_layer* anm : m_script_layers)
    {
        if (!anm || !anm->anm || (!anm->active && anm->blend_amount == 0.f))
            continue;

        if (need_update_collision_local)
        {
            if (anm->active)
                anm->blend_amount += Device.fTimeDelta / .4f;
            else
                anm->blend_amount -= Device.fTimeDelta / .4f;

            clamp(anm->blend_amount, 0.f, 1.f);

            if (anm->blend_amount > 0.f)
            {
                if (anm->anm->bLoop || anm->anm->m_MParam.t_current < anm->anm->m_MParam.max_t)
                    anm->anm->Update(Device.fTimeDelta);
                else
                    anm->Stop(false);
            }
            else
            {
                anm->Stop(true);
                continue;
            }
        }

        Fmatrix blend = anm->XFORM();

        if (anm->m_part == 0 || anm->m_part == 2)
        {
            const IKinematics* K = m_model->dcast_PKinematics();
            const u16 bone_id = K ? K->LL_BoneID(anm->m_pivot_bone) : static_cast<u16>(-1);
            if (bone_id != static_cast<u16>(-1))
            {
                Fmatrix B = K->LL_GetTransform(bone_id);
                Fmatrix invB;
                invB.invert(B);
                Fmatrix tmp;
                tmp.mul_43(B, blend);
                tmp.mulB_43(invB);
                m_transform.mulB_43(tmp);
            }
            else
                m_transform.mulB_43(blend);
        }

        if (anm->m_part == 1 || anm->m_part == 2)
        {
            const IKinematics* K = m_model_2->dcast_PKinematics();
            const u16 bone_id = K ? K->LL_BoneID(anm->m_pivot_bone) : static_cast<u16>(-1);
            if (bone_id != static_cast<u16>(-1))
            {
                Fmatrix B = K->LL_GetTransform(bone_id);
                Fmatrix invB;
                invB.invert(B);
                Fmatrix tmp;
                tmp.mul_43(B, blend);
                tmp.mulB_43(invB);
                m_transform_2.mulB_43(tmp);
            }
            else
                m_transform_2.mulB_43(blend);
        }
    }

    bool need_blend[2];
    need_blend[0] = ((script_anim_part == 0 || script_anim_part == 2 || script_free_part == 0) || (m_attached_items[0] && m_attached_items[0]->m_parent_hud_item->NeedBlendAnm()));
    need_blend[1] = ((script_anim_part == 1 || script_anim_part == 2 || script_free_part == 1) || (m_attached_items[1] && m_attached_items[1]->m_parent_hud_item->NeedBlendAnm()));

    for (movement_layer* anm : m_movement_layers)
    {
        if (!anm || !anm->anm || (!anm->active && anm->blend_amount[0] == 0.f && anm->blend_amount[1] == 0.f))
            continue;

        if (need_update_collision_local)
        {
            if (anm->active && (need_blend[0] || need_blend[1]))
            {
                if (need_blend[0])
                {
                    anm->blend_amount[0] += Device.fTimeDelta / .4f;

                    if (!m_attached_items[1])
                        anm->blend_amount[1] += Device.fTimeDelta / .4f;
                    else if (!need_blend[1])
                        anm->blend_amount[1] -= Device.fTimeDelta / .4f;
                }

                if (need_blend[1])
                {
                    anm->blend_amount[1] += Device.fTimeDelta / .4f;

                    if (!m_attached_items[0])
                        anm->blend_amount[0] += Device.fTimeDelta / .4f;
                    else if (!need_blend[0])
                        anm->blend_amount[0] -= Device.fTimeDelta / .4f;
                }
            }
            else
            {
                anm->blend_amount[0] -= Device.fTimeDelta / .4f;
                anm->blend_amount[1] -= Device.fTimeDelta / .4f;
            }

            clamp(anm->blend_amount[0], 0.f, 1.f);
            clamp(anm->blend_amount[1], 0.f, 1.f);

            if (anm->blend_amount[0] == 0.f && anm->blend_amount[1] == 0.f)
            {
                anm->Stop(true);
                continue;
            }

            anm->anm->Update(Device.fTimeDelta);
        }

        if (anm->blend_amount[0] == anm->blend_amount[1])
        {
            Fmatrix blend = anm->XFORM(0);
            m_transform.mulB_43(blend);
            m_transform_2.mulB_43(blend);
        }
        else
        {
            if (anm->blend_amount[0] > 0.f)
                m_transform.mulB_43(anm->XFORM(0));

            if (anm->blend_amount[1] > 0.f)
                m_transform_2.mulB_43(anm->XFORM(1));
        }
    }


    if (m_attached_items[0])
        m_attached_items[0]->update(true);

    if (m_attached_items[1])
        m_attached_items[1]->update(true);

    if (script_anim_item_attached && script_anim_item_model)
        update_script_item();

    {
        // single hand offset smoothing + syncing back to other hand animation on end
        if (script_anim_part != static_cast<u8>(-1))
        {
            if (!script_anim_blends.empty())
                nlc_update_script_ease();

            if (need_update_collision_local)
                script_anim_offset_factor += Device.fTimeDelta * 2.5f;

            if (m_bStopAtEndAnimIsRunning && Device.dwTimeGlobal >= script_anim_end)
                script_anim_stop();

            if (script_free_part != u8(-1) && Device.dwTimeGlobal >= script_free_end)
                nlc_free_hand_stop();
        }
        else if (need_update_collision_local)
            script_anim_offset_factor -= Device.fTimeDelta * 5.f;

        clamp(script_anim_offset_factor, 0.f, 1.f);
    }
}

u32 player_hud::anim_play(u16 part, const motion_params& P, const motion_descr& M, BOOL bMixIn, const CMotionDef*& md, float speed, bool hasHands, IKinematicsAnimated* itemModel)
{
    // Msg("~~[%s] model->LL_GetMotionDef [%s] [%s] attached_item(0): [%p], hasHands = [%u]", __FUNCTION__, M.name.c_str(), itemModel ?
    // itemModel->dcast_RenderVisual()->getDebugName().c_str() : "", attached_item(0), hasHands); Msg("~~[%s] model->LL_GetMotionDef [%s] [%s], hasHands = [%u]", __FUNCTION__,
    // M.name.c_str(), itemModel ? itemModel->dcast_RenderVisual()->getDebugName().c_str() : "", hasHands);

    if (hasHands)
    {
        u16 part_id = u16(-1);
        if (attached_item(0) && attached_item(1))
            part_id = m_model->partitions().part_id((part == 0) ? "right_hand" : "left_hand");

        if (script_anim_part != u8(-1))
        {
            if (script_anim_part != 2)
                part_id = script_anim_part == 0 ? 1 : 0;
            else
                return 0;
        }

        if (part_id == u16(-1))
        {
            for (u8 pid = 0; pid < 3; pid++)
            {
                if (pid == 0 || pid == 2)
                {
                    CBlend* B = m_model->PlayCycle(pid, M.mid, bMixIn || m_nlc_yielded);
                    R_ASSERT(B);
                    B->speed *= speed;
                    B->timeCurrent = CalculateMotionStartSeconds(P.start_k, B->timeTotal);
                }
                if (pid == 0 || pid == 1)
                {
                    CBlend* B = m_model_2->PlayCycle(pid, M.mid, bMixIn);
                    R_ASSERT(B);
                    B->speed *= speed;
                    B->timeCurrent = CalculateMotionStartSeconds(P.start_k, B->timeTotal);
                }
            }

            m_model->dcast_PKinematics()->CalculateBones_Invalidate();
            m_model_2->dcast_PKinematics()->CalculateBones_Invalidate();
        }
        else if (part_id == 0 || part_id == 2)
        {
            for (u8 pid = 0; pid < 3; pid++)
            {
                if (pid != 1)
                {
                    CBlend* B = m_model->PlayCycle(pid, M.mid, bMixIn || m_nlc_yielded);
                    R_ASSERT(B);
                    B->speed *= speed;
                    B->timeCurrent = CalculateMotionStartSeconds(P.start_k, B->timeTotal);
                }
            }

            m_model->dcast_PKinematics()->CalculateBones_Invalidate();
        }
        else if (part_id == 1)
        {
            for (u8 pid = 0; pid < 3; pid++)
            {
                if (pid != 2)
                {
                    CBlend* B = m_model_2->PlayCycle(pid, M.mid, bMixIn);
                    R_ASSERT(B);
                    B->speed *= speed;
                    B->timeCurrent = CalculateMotionStartSeconds(P.start_k, B->timeTotal);
                }
            }

            m_model_2->dcast_PKinematics()->CalculateBones_Invalidate();
        }
    }

    return motion_length(P, M, md, hasHands ? m_model : itemModel, speed);
}

attachable_hud_item* player_hud::create_hud_item(const shared_str& sect)
{
    auto it = m_pool.begin();
    auto it_e = m_pool.end();
    for (; it != it_e; ++it)
    {
        attachable_hud_item* itm = *it;
        if (itm->m_sect_name == sect)
            return itm;
    }
    attachable_hud_item* res = xr_new<attachable_hud_item>(this);
    res->load(sect);
    m_pool.push_back(res);

    return res;
}

bool player_hud::allow_activation(CHudItem* item)
{
    if (m_attached_items[1])
        return m_attached_items[1]->m_parent_hud_item->CheckCompatibility(item);
    else
        return true;
}

void player_hud::attach_item(CHudItem* item)
{
    attachable_hud_item* pi = create_hud_item(item->HudSection());
    int item_idx = pi->m_attach_place_idx;

    if (m_attached_items[item_idx] != pi || pi->m_parent_hud_item != item)
    {
        if (m_attached_items[item_idx])
            m_attached_items[item_idx]->m_parent_hud_item->on_b_hud_detach();

        m_attached_items[item_idx] = pi;
        pi->m_parent_hud_item = item;
        // NLC ( docs/HARVEST_PARTS_DESIGN.md 5.2 ): the hand that picked this up draws it: its clip ends here, or the draw would play on the other arm only
        m_nlc_yielded = item_idx == 0 && m_nlc_script_yields && (script_anim_part == 0 || script_free_part == 0);
        // NLC (LOOT_INTERACTION_DESIGN 20, review 3): the free-hand slot is for empty hands only
        if (script_free_part != u8(-1))
            nlc_free_hand_stop();

        if (item_idx == 0 && m_attached_items[1])
            m_attached_items[1]->m_parent_hud_item->CheckCompatibility(item);

        if (m_nlc_yielded && script_anim_part == 0)
            script_anim_stop();

        item->on_a_hud_attach();
        m_nlc_yielded = false;

        updateMovementLayerState();
    }
    pi->m_parent_hud_item = item;
}

void player_hud::detach_item_idx(u16 idx)
{
    if (!attached_item(idx))
        return;

    const bool hasHands = attached_item(idx)->m_has_separated_hands;

    m_attached_items[idx]->m_parent_hud_item->on_b_hud_detach();

    m_attached_items[idx]->m_parent_hud_item = nullptr;
    m_attached_items[idx] = nullptr;

    if (hasHands)
    {
        if (idx == 1)
        {
            if (m_attached_items[0])
                re_sync_anim(2);
            else
            {
                m_model_2->PlayCycle("hand_idle_doun");
            }
        }
        else if (idx == 0)
        {
            if (m_attached_items[1])
            {
                // fix for a rare case where the right hand stays visible on screen after detaching the right hand's attached item
                player_hud_motion* pm = m_attached_items[1]->find_motion("anm_idle");
                if (pm)
                {
                    const motion_descr& M = pm->m_animations[0];
                    m_model->PlayCycle(0, M.mid, false);
                    m_model->PlayCycle(2, M.mid, false);
                }
            }
            else
            {
                m_model->PlayCycle("hand_idle_doun");
            }
        }

        if (!m_attached_items[0] && !m_attached_items[1])
        {
            m_model->PlayCycle("hand_idle_doun");
            m_model_2->PlayCycle("hand_idle_doun");
        }
    }

    // KRodin: закомментировал этот кусок, не понятно для чего он может быть нужен.
    /*else if (idx == 0 && attached_item(1))
    {
        OnMovementChanged(mcAnyMove);
    }*/
}

void player_hud::detach_item(CHudItem* item)
{
    if (nullptr == item->HudItemData())
        return;

    u16 item_idx = item->HudItemData()->m_attach_place_idx;
    if (m_attached_items[item_idx] == item->HudItemData())
        detach_item_idx(item_idx);
}

void player_hud::calc_transform(u16 attach_slot_idx, const Fmatrix& offset, Fmatrix& result)
{
    bool hasHands = m_attached_items[attach_slot_idx] && m_attached_items[attach_slot_idx]->m_has_separated_hands;

    if (hasHands || script_anim_item_model)
    {
        IKinematics* kin = (attach_slot_idx == 0) ? m_model->dcast_PKinematics() : m_model_2->dcast_PKinematics();
        Fmatrix ancor_m = kin->LL_GetTransform(m_ancors.at(attach_slot_idx));
        result.mul((attach_slot_idx == 0) ? m_transform : m_transform_2, ancor_m);
        result.mulB_43(offset);
    }
    else
    {
        result.set(m_transform);
        result.mulB_43(offset);
    }
}

void player_hud::OnMovementChanged(ACTOR_DEFS::EMoveCommand cmd)
{
    if (cmd == 0)
    {
        if (m_attached_items[0])
        {
            if (m_attached_items[0]->m_parent_hud_item->GetState() == CHUDState::eIdle)
                m_attached_items[0]->m_parent_hud_item->PlayAnimIdle();
        }
        if (m_attached_items[1])
        {
            if (m_attached_items[1]->m_parent_hud_item->GetState() == CHUDState::eIdle)
                m_attached_items[1]->m_parent_hud_item->PlayAnimIdle();
        }
    }
    else
    {
        if (m_attached_items[0])
            m_attached_items[0]->m_parent_hud_item->OnMovementChanged(cmd);

        if (m_attached_items[1])
            m_attached_items[1]->m_parent_hud_item->OnMovementChanged(cmd);
    }

    updateMovementLayerState();
}

// NLC: clip speed over its progress u (0..1): ease_k at the ends, 1 in the middle, smoothstep between
static float nlc_ease_speed(float u, float a, float b, float k)
{
    float w = 1.f;
    if (a > 0.f && u < a)
    {
        const float t = u / a;
        w = t * t * (3.f - 2.f * t);
    }
    else if (b > 0.f && u > 1.f - b)
    {
        const float t = (1.f - u) / b;
        w = t * t * (3.f - 2.f * t);
    }
    return k + (1.f - k) * w;
}

// how much longer the eased clip takes than the plain one: the integral of 1 / speed over the progress
static float nlc_ease_time_factor(float a, float b, float k)
{
    constexpr int N = 64;
    float sum = 0.f;
    for (int i = 0; i < N; ++i)
        sum += 1.f / nlc_ease_speed((float(i) + 0.5f) / float(N), a, b, k);
    return sum / float(N);
}

// E-1 (review 2026-11-26): the pointer is matched in its model's part list before B is read; a model that
// was rebuilt (player_hud::load) no longer equals m_model / m_model_2, and load() clears the list anyway
bool player_hud::nlc_script_blend_alive(const nlc_script_blend& e) const
{
    if (!e.B || !e.model || e.part >= 4)
        return false;
    if (e.model != m_model && e.model != m_model_2 && e.model != script_anim_item_model)
        return false;
    const u32 count = e.model->LL_PartBlendsCount(e.part);
    for (u32 i = 0; i < count; ++i)
        if (e.model->LL_PartBlend(e.part, i) == e.B)
            return e.B->blend_state() != CBlend::eFREE_SLOT && e.B->motionID == e.mid;
    return false;
}

void player_hud::nlc_track_script_blend(CBlend* B)
{
    if (!B || B->speed <= 0.f) // reverse clips are not eased (E-4)
        return;
    const u16 part = B->bone_or_part;
    if (part >= 4)
        return;
    IKinematicsAnimated* models[3] = {m_model, m_model_2, script_anim_item_model};
    for (IKinematicsAnimated* m : models)
    {
        if (!m)
            continue;
        const u32 count = m->LL_PartBlendsCount(part);
        for (u32 i = 0; i < count; ++i)
            if (m->LL_PartBlend(part, i) == B)
            {
                script_anim_blends.push_back({B, B->speed, m, part, B->motionID});
                return;
            }
    }
}

// steers the speed of the running clip's blends along the ease curve (docs/LOOT_INTERACTION_DESIGN.md 13)
void player_hud::nlc_update_script_ease()
{
    for (auto it = script_anim_blends.begin(); it != script_anim_blends.end();)
    {
        if (!nlc_script_blend_alive(*it) || it->B->timeTotal <= EPS)
        {
            it = script_anim_blends.erase(it);
            continue;
        }
        CBlend* B = it->B;
        // E-4: progress over the played window (start_k .. stop_k), not the whole motion
        const float t0 = script_anim_ease_start_k * B->timeTotal;
        const float t1 = t0 + (B->timeTotal - t0) * script_anim_ease_stop_k;
        const float u = t1 - t0 > EPS ? std::clamp((B->timeCurrent - t0) / (t1 - t0), 0.f, 1.f) : 1.f;
        B->speed = it->base_speed * nlc_ease_speed(u, script_anim_ease_in, script_anim_ease_out, script_anim_ease_k);
        ++it;
    }
}

// NLC: PlayCycle with an explicit crossfade time (s); <= 0 keeps the motion's own accrue/falloff
static CBlend* nlc_play_cycle(IKinematicsAnimated* model, u16 part, MotionID mid, BOOL mix, float blend_time)
{
    if (blend_time <= 0.f || !mix)
        return model->PlayCycle(part, mid, mix);
    const CMotionDef* d = model->LL_GetMotionDef(mid);
    const float rate = 1.f / blend_time;
    return model->LL_PlayCycle(part, mid, mix, rate, rate, d->Speed(), d->StopAtEnd(), nullptr, nullptr);
}

// sync anim of other part to selected part (1 = sync to left hand anim; 2 = sync to right hand anim)
void player_hud::re_sync_anim(u8 part, float blend_time)
{
    u32 bc = part == 1 ? m_model_2->LL_PartBlendsCount(part) : m_model->LL_PartBlendsCount(part);
    for (u32 bidx = 0; bidx < bc; ++bidx)
    {
        CBlend* BR = part == 1 ? m_model_2->LL_PartBlend(part, bidx) : m_model->LL_PartBlend(part, bidx);
        if (!BR)
            continue;

        MotionID M = BR->motionID;

        u16 pc = m_model->partitions().count(); // same on both armatures
        for (u16 pid = 0; pid < pc; ++pid)
        {
            if (pid == 0)
            {
                CBlend* B = nlc_play_cycle(m_model, 0, M, TRUE, blend_time);
                B->timeCurrent = BR->timeCurrent;
                B->speed = BR->speed;
                B = nlc_play_cycle(m_model_2, 0, M, TRUE, blend_time);
                B->timeCurrent = BR->timeCurrent;
                B->speed = BR->speed;
            }
            else if (pid != part)
            {
                CBlend* B = part == 1 ? nlc_play_cycle(m_model, pid, M, TRUE, blend_time) : nlc_play_cycle(m_model_2, pid, M, TRUE, blend_time);
                B->timeCurrent = BR->timeCurrent;
                B->speed = BR->speed;
            }
        }
    }
}

void player_hud::GetLHandBoneOffsetPosDir(const shared_str& bone_name, Fvector& dest_pos, Fvector& dest_dir, const Fvector& offset)
{
    const u16 bone_id = m_model_2->dcast_PKinematics()->LL_BoneID(bone_name);
    ASSERT_FMT(bone_id != BI_NONE, "!![%s] bone [%s] not found in weapon [%s]", __FUNCTION__, bone_name.c_str(), m_sect_name.c_str());
    Fmatrix& fire_mat = m_model_2->dcast_PKinematics()->LL_GetTransform(bone_id);
    fire_mat.transform_tiny(dest_pos, offset);
    m_transform_2.transform_tiny(dest_pos);
    dest_pos.add(Device.vCameraPosition);
    dest_dir.set(0.f, 0.f, 1.f);
    m_transform_2.transform_dir(dest_dir);
}

void player_hud::Thumb0Callback(CBoneInstance* B)
{
    player_hud* P = static_cast<player_hud*>(B->callback_param());

    Fvector& target = P->target_thumb0rot;
    Fvector& current = P->thumb0rot;

    if (!target.similar(current))
    {
        Fvector diff[2];
        diff[0] = target;
        diff[0].sub(current);
        diff[0].mul(Device.fTimeDelta / .1f);
        current.add(diff[0]);
    }
    else
        current.set(target);

    Fmatrix rotation;
    rotation.identity();
    rotation.rotateX(current.x);

    Fmatrix rotation_y;
    rotation_y.identity();
    rotation_y.rotateY(current.y);
    rotation.mulA_43(rotation_y);

    rotation_y.identity();
    rotation_y.rotateZ(current.z);
    rotation.mulA_43(rotation_y);

    B->mTransform.mulB_43(rotation);
}

void player_hud::Thumb01Callback(CBoneInstance* B)
{
    player_hud* P = static_cast<player_hud*>(B->callback_param());

    Fvector& target = P->target_thumb01rot;
    Fvector& current = P->thumb01rot;

    if (!target.similar(current))
    {
        Fvector diff[2];
        diff[0] = target;
        diff[0].sub(current);
        diff[0].mul(Device.fTimeDelta / .1f);
        current.add(diff[0]);
    }
    else
        current.set(target);

    Fmatrix rotation;
    rotation.identity();
    rotation.rotateX(current.x);

    Fmatrix rotation_y;
    rotation_y.identity();
    rotation_y.rotateY(current.y);
    rotation.mulA_43(rotation_y);

    rotation_y.identity();
    rotation_y.rotateZ(current.z);
    rotation.mulA_43(rotation_y);

    B->mTransform.mulB_43(rotation);
}

void player_hud::Thumb02Callback(CBoneInstance* B)
{
    player_hud* P = static_cast<player_hud*>(B->callback_param());

    Fvector& target = P->target_thumb02rot;
    Fvector& current = P->thumb02rot;

    if (!target.similar(current))
    {
        Fvector diff[2];
        diff[0] = target;
        diff[0].sub(current);
        diff[0].mul(Device.fTimeDelta / .1f);
        current.add(diff[0]);
    }
    else
        current.set(target);

    Fmatrix rotation;
    rotation.identity();
    rotation.rotateX(current.x);

    Fmatrix rotation_y;
    rotation_y.identity();
    rotation_y.rotateY(current.y);
    rotation.mulA_43(rotation_y);

    rotation_y.identity();
    rotation_y.rotateZ(current.z);
    rotation.mulA_43(rotation_y);

    B->mTransform.mulB_43(rotation);
}

bool player_hud::allow_script_anim()
{
    if (m_attached_items[0] && (m_attached_items[0]->m_parent_hud_item->IsPending() || m_attached_items[0]->m_parent_hud_item->GetState() == CHudItem::EHudStates::eBore))
        return false;
    else if (m_attached_items[1] && (m_attached_items[1]->m_parent_hud_item->IsPending() || m_attached_items[1]->m_parent_hud_item->GetState() == CHudItem::EHudStates::eBore))
        return false;
    else if (script_anim_part != u8(-1))
        return false;

    return true;
}

void player_hud::load_script(LPCSTR section)
{
    script_override_arms = false;
    load(section, true);
    script_override_arms = true;
}

u32 player_hud::script_anim_play(u8 hand, LPCSTR hud_section, LPCSTR anm_name, bool bMixIn, float speed, bool bOverride_item)
{
    // NLC flytrap (docs/ANOMALY_DESIGN.md 22): every scripted hands motion (consumables, masks, flask, torch...) is slowed with
    // the actor's item motions; the returned duration follows (motion_length uses the speed)
    speed *= nlc_hud_speed_k(NLC_SPEED_FIELD);

    // NLC (docs/LOOT_INTERACTION_DESIGN.md 17): state before this clip replaces anything.
    // Hidden hands (no clip, nothing held) are not posed while hidden (update() gates on items), so a clip from
    // that state starts clean (no mix from a stale pose: the sprint pose, or the bind pose after a load) and the
    // hands are drawn from the 3rd frame on. A clip that follows a clip with an item model keeps the item drawn.
    // NLC (22): a clip stopped on this or the previous frame (stop, then play at once: watch lower, resonator hide)
    // does not count as hidden hands; that clip mixes from the pose just left and is drawn at once (it blinked)
    const bool nlc_just_stopped = nlc_script_stop_frame != 0 && nlc_script_stop_frame + 1 >= Device.dwFrame;
    const bool nlc_hands_hidden = script_anim_part == u8(-1) && !m_attached_items[0] && !m_attached_items[1] && !nlc_just_stopped;
    const bool nlc_item_running = (script_anim_part != u8(-1) && script_anim_item_model != nullptr) || (nlc_just_stopped && nlc_script_stop_item);
    if (nlc_hands_hidden)
    {
        bMixIn = false;
        // the arms were not updated while hidden: settle their track clock now, or the first update of the new clip
        // advances it by up to 66 ms (UpdateTracks clamp) after a load or a long idle
        m_model->UpdateTracks();
        m_model_2->UpdateTracks();
    }
    // NLC pass 3 (docs/GAIT_CLOCK_DESIGN.md 12.2 C): the section's hud_follow_gait lists its looping motions that follow the
    // gait cadence (e.g. anm_sprint of sivol_emptyhand_sprint_hud_test); its other motions keep their authored speed
    m_nlc_script_follow_gait = false;
    if (anm_name && pSettings->section_exist(hud_section) && pSettings->line_exist(hud_section, "hud_follow_gait"))
    {
        LPCSTR list = pSettings->r_string(hud_section, "hud_follow_gait");
        string128 item;
        for (int i = 0, n = _GetItemCount(list); i < n && !m_nlc_script_follow_gait; ++i)
            m_nlc_script_follow_gait = !xr_strcmp(_Trim(_GetItem(list, i, item)), anm_name);
    }
    ++m_nlc_script_serial;
    m_nlc_script_yields = pSettings->section_exist(hud_section) && READ_IF_EXISTS(pSettings, r_bool, hud_section, "yield_to_item", false);
    if (!pSettings->section_exist(hud_section))
    {
        Msg("! script motion section [%s] does not exist", hud_section);
        m_bStopAtEndAnimIsRunning = true;
        script_anim_end = Device.dwTimeGlobal;

        return 0;
    }

    xr_string pos = "hands_position";
    xr_string rot = "hands_orientation";

    if (UI()->is_widescreen())
    {
        pos.append("_16x9");
        rot.append("_16x9");
    }

    Fvector def = {0.f, 0.f, 0.f};
    Fvector offs = READ_IF_EXISTS(pSettings, r_fvector3, hud_section, pos.c_str(), def);
    Fvector rrot = READ_IF_EXISTS(pSettings, r_fvector3, hud_section, rot.c_str(), def);

    if (pSettings->line_exist(hud_section, "item_visual"))
    {
        ::Render->shader_option_hud_loading(true);
        script_anim_item_model = ::Render->model_Create(pSettings->r_string(hud_section, "item_visual"))->dcast_PKinematicsAnimated();
        ::Render->shader_option_hud_loading(false);

        item_pos[0] = READ_IF_EXISTS(pSettings, r_fvector3, hud_section, "item_position", def);
        item_pos[1] = READ_IF_EXISTS(pSettings, r_fvector3, hud_section, "item_orientation", def);
        script_anim_item_attached = READ_IF_EXISTS(pSettings, r_bool, hud_section, "item_attached", true);
        m_attach_idx = READ_IF_EXISTS(pSettings, r_u8, hud_section, "attach_place_idx", 0);

        if (!script_anim_item_attached)
        {
            Fmatrix attach_offs;
            Fvector ypr = item_pos[1];
            ypr.mul(PI / 180.f);
            attach_offs.setHPB(ypr.x, ypr.y, ypr.z);
            attach_offs.translate_over(item_pos[0]);
            m_item_pos = attach_offs;
        }
    }
    else
        script_anim_item_model = nullptr;

    script_anim_offset[0] = offs;
    script_anim_offset[1] = rrot;
    script_anim_part = hand;
    script_anim_blend_in = READ_IF_EXISTS(pSettings, r_float, hud_section, "blend_in", -1.f);
    script_anim_blend_out = READ_IF_EXISTS(pSettings, r_float, hud_section, "blend_out", -1.f);
    script_anim_item_show_frame = nlc_item_running ? 0 : Device.dwFrame + 2;
    script_anim_hands_show_frame = nlc_hands_hidden ? Device.dwFrame + 2 : 0;
    script_anim_blends.clear();
    script_anim_ease_in = std::clamp(READ_IF_EXISTS(pSettings, r_float, hud_section, "ease_in", 0.f), 0.f, 0.45f);
    script_anim_ease_out = std::clamp(READ_IF_EXISTS(pSettings, r_float, hud_section, "ease_out", 0.f), 0.f, 0.45f);
    script_anim_ease_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, hud_section, "ease_speed", 0.5f), 0.1f, 1.f);
    const bool nlc_ease = (script_anim_ease_in > 0.f || script_anim_ease_out > 0.f) && script_anim_ease_k < 1.f && speed > 0.f;
    // the free-hand slot never shares a hand with the main clip
    if (script_free_part != u8(-1) && (hand == 2 || hand == script_free_part))
        nlc_free_hand_stop();

    player_hud_motion_container* pm = get_hand_motions(hud_section, script_anim_item_model);
    player_hud_motion* phm = pm->find_motion(anm_name);

    if (!phm)
    {
        Msg("! script motion [%s] not found in section [%s]", anm_name, hud_section);
        m_bStopAtEndAnimIsRunning = true;
        script_anim_end = Device.dwTimeGlobal;

        return 0;
    }

    const motion_descr& M = phm->m_animations[Random.randI(phm->m_animations.size())];

    if (script_anim_item_model)
    {
        MotionID M2;

        if (phm->m_base_name != phm->m_additional_name)
        {
            u8 rnd_idx2 = 0;

            if (false) // randomAnim
                rnd_idx2 = (u8)Random.randI(phm->m_additional_animations.size());

            motion_descr& additional = phm->m_additional_animations[rnd_idx2];

            if (bDebug)
                Msg("playing item animation [%s]", additional.name.c_str());

            M2 = script_anim_item_model->ID_Cycle_Safe(additional.name);
        }
        else
        {
            shared_str item_anm_name = M.name;

            if (bDebug)
                Msg("playing item animation [%s]", item_anm_name.c_str());

            M2 = script_anim_item_model->ID_Cycle_Safe(item_anm_name);
        }

        if (!M2.valid())
            M2 = script_anim_item_model->ID_Cycle_Safe("idle");

        R_ASSERT(M2.valid(), "model %s has no motion [idle] ", pSettings->r_string(hud_section, "item_visual"));

        u16 root_id = script_anim_item_model->dcast_PKinematics()->LL_GetBoneRoot();
        CBoneInstance& root_binst = script_anim_item_model->dcast_PKinematics()->LL_GetBoneInstance(root_id);
        root_binst.set_callback_overwrite(TRUE);
        root_binst.mTransform.identity();

        u16 pc = script_anim_item_model->partitions().count();
        for (u16 pid = 0; pid < pc; ++pid)
        {
            CBlend* B = script_anim_item_model->PlayCycle(pid, M2, bMixIn);
            R_ASSERT(B);
            B->speed *= speed;
            B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
            if (nlc_ease)
                nlc_track_script_blend(B);
        }

        script_anim_item_model->dcast_PKinematics()->CalculateBones_Invalidate();
    }

    const float bi = script_anim_blend_in;
    // NLC (LOOT_INTERACTION_DESIGN 20, review 2): with nothing held, an arm that was not drawn has a stale pose
    // (re-sync, stopped or promoted free clip): its model starts without mixing even when the other arm runs a clip
    const bool nlc_empty = !m_attached_items[0] && !m_attached_items[1];
    const BOOL mix0 = bMixIn && (!nlc_empty || nlc_hand_was_drawn(0));
    const BOOL mix1 = bMixIn && (!nlc_empty || nlc_hand_was_drawn(1));
    if (hand == 0) // right hand
    {
        CBlend* B = nlc_play_cycle(m_model, 0, M.mid, mix0, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
        B = nlc_play_cycle(m_model, 2, M.mid, mix0, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
    }
    else if (hand == 1) // left hand
    {
        CBlend* B = nlc_play_cycle(m_model_2, 0, M.mid, mix1, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
        B = nlc_play_cycle(m_model_2, 1, M.mid, mix1, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
    }
    else if (hand == 2) // both hands
    {
        CBlend* B = nlc_play_cycle(m_model, 0, M.mid, mix0, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
        B = nlc_play_cycle(m_model_2, 0, M.mid, mix1, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
        B = nlc_play_cycle(m_model, 2, M.mid, mix0, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
        B = nlc_play_cycle(m_model_2, 1, M.mid, mix1, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
        if (nlc_ease)
            nlc_track_script_blend(B);
    }

    const CMotionDef* md;
    u32 length = motion_length(phm->params, M, md, m_model, speed);
    script_anim_ease_start_k = phm->params.start_k;
    script_anim_ease_stop_k = phm->params.stop_k;
    if (length == 0) // looping clip: no ease, it would slow at every loop seam
        script_anim_blends.clear();
    if (nlc_ease && length > 0) // the eased clip lasts longer; scripts time their steps from this length
        length = u32(iFloor(float(length) * nlc_ease_time_factor(script_anim_ease_in, script_anim_ease_out, script_anim_ease_k) + 0.5f));

    if (length > 0)
    {
        script_override_item = bOverride_item;

        m_bStopAtEndAnimIsRunning = true;
        script_anim_end = Device.dwTimeGlobal + length;
    }
    else
        m_bStopAtEndAnimIsRunning = false;

    updateMovementLayerState();

    return length;
}

void player_hud::script_anim_stop()
{
    if (script_anim_part == u8(-1))
        return;

    // NLC: the other hand still runs a free-hand clip: it becomes the main clip. No re-sync: the freed hand
    // would copy the other hand's clip. It simply stops being drawn (empty hands, nothing to return to).
    if (script_free_part != u8(-1) && (m_attached_items[0] || m_attached_items[1]))
        nlc_free_hand_stop(); // an item was attached meanwhile (review 3): no promotion onto its hand
    if (script_free_part != u8(-1))
    {
        script_anim_part = script_free_part;
        script_anim_end = script_free_end;
        script_anim_blend_in = -1.f;
        script_anim_blend_out = script_free_blend_out;
        script_anim_offset[0] = script_free_offset[0];
        script_anim_offset[1] = script_free_offset[1];
        script_anim_blends.clear();
        script_anim_item_model = nullptr;
        script_override_item = false;
        m_bStopAtEndAnimIsRunning = true;
        script_free_part = u8(-1);
        updateMovementLayerState();
        return;
    }

    u8 part = script_anim_part;
    const float blend_out = script_anim_blend_out;
    nlc_script_stop_frame = Device.dwFrame;
    nlc_script_stop_item = script_anim_item_model != nullptr;
    script_anim_part = u8(-1);
    script_anim_item_model = nullptr;
    script_override_item = false;
    script_anim_blend_in = -1.f;
    script_anim_blend_out = -1.f;
    script_anim_blends.clear();

    updateMovementLayerState();

    if (part != 2 && !m_attached_items[part])
        re_sync_anim(part + 1, blend_out); // NLC: blend_out from the clip's HUD section
    else
        OnMovementChanged((ACTOR_DEFS::EMoveCommand)0);
}

void player_hud::nlc_free_hand_stop() { script_free_part = u8(-1); }

// NLC (LOOT_INTERACTION_DESIGN 18): a clip (main or free slot) animates this arm
bool player_hud::nlc_hand_drawn(u8 hand) const
{
    return hand < 2 && (script_anim_part == 2 || script_anim_part == hand || script_free_part == hand);
}

// this arm was drawn (empty hands, animated) on this or the previous frame
bool player_hud::nlc_hand_was_drawn(u8 hand) const { return hand < 2 && nlc_hand_frame[hand] != 0 && nlc_hand_frame[hand] + 1 >= Device.dwFrame; }

// NLC (WATCH_DISPLAY_DESIGN 7.19): CHudItem::CWeaponBobbing::NlcPsyShake for empty hands, with the
// wpn_bobbing_effector values it reads (controller_amplitude, crouch_k); no zoom factor (empty hands cannot aim)
void player_hud::nlc_empty_psy_shake(Fmatrix& m, Fmatrix& m2)
{
    const CActor* A = Actor();
    if (!A || A->PsyAuraAffect || A->NlcPsyHandShake <= 0.01f)
        return;
    static const float amp_controller = READ_IF_EXISTS(pSettings, r_float, "wpn_bobbing_effector", "controller_amplitude", 0.003f);
    static const float crouch_k = READ_IF_EXISTS(pSettings, r_float, "wpn_bobbing_effector", "crouch_k", 0.75f);
    const float k = (A->get_state() & ACTOR_DEFS::mcCrouch) ? crouch_k : 1.f;
    const float amp = amp_controller * k * A->NlcPsyHandShake;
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

// NLC (WATCH_DISPLAY_DESIGN 7.15): CHudItem::UpdateInertion for empty hands (hip mode, the defaults of CHudItem::Load
// times GetInertionPowerFactor 0.5); returns the origin shift. Call once per frame (collision pass); after a gap of more
// than a frame it starts at rest, so the arm does not jump by the view turned while it was not drawn.
Fvector player_hud::nlc_empty_inertion(const Fmatrix& cam)
{
    constexpr float POWER = 0.5f, TENDTO_SPEED = 5.f * POWER, ORIGIN_OFFSET = -0.03f * POWER, PITCH_OFFSET_D = 0.02f;
    if (nlc_inert_frame == 0 || nlc_inert_frame + 1 < Device.dwFrame)
        nlc_inert_last_dir = cam.k;
    nlc_inert_frame = Device.dwFrame;

    Fvector diff_dir;
    diff_dir.sub(cam.k, nlc_inert_last_dir);
    Fvector last;
    last.normalize_safe(nlc_inert_last_dir);
    if (last.dotproduct(cam.k) < EPS)
    {
        Fvector v0;
        v0.crossproduct(nlc_inert_last_dir, cam.k);
        nlc_inert_last_dir.crossproduct(cam.k, v0);
        diff_dir.sub(cam.k, nlc_inert_last_dir);
    }
    nlc_inert_last_dir.mad(diff_dir, TENDTO_SPEED * Device.fTimeDelta);

    Fvector d{};
    d.mad(diff_dir, -ORIGIN_OFFSET);
    const float pitch = angle_normalize_signed(cam.k.getP());
    d.mad(cam.k, -pitch * PITCH_OFFSET_D);
    return d;
}

// NLC (review 4): every clip ends, the free one included (no promotion); the timed end in update() still promotes
void player_hud::nlc_script_anim_stop_all()
{
    nlc_free_hand_stop();
    script_anim_stop();
}

// NLC (review 1): 0 = no clip on that hand, 1 = main slot, 2 = free-hand slot
u8 player_hud::nlc_hand_slot(u8 hand) const
{
    if (hand < 2 && script_free_part == hand)
        return 2;
    if (script_anim_part != u8(-1) && (script_anim_part == hand || script_anim_part == 2))
        return 1;
    return 0;
}

void player_hud::script_anim_stop_hand(u8 hand)
{
    if (hand == 2)
    {
        nlc_script_anim_stop_all();
        return;
    }
    if (script_free_part != u8(-1) && script_free_part == hand)
        nlc_free_hand_stop();
    else if (script_anim_part != u8(-1) && (script_anim_part == hand || hand == 2))
        script_anim_stop();
}

// NLC: one-hand clip on the hand the main clip leaves free (empty hands only). Returns 0 and logs when refused.
u32 player_hud::script_anim_play_free_hand(u8 hand, LPCSTR hud_section, LPCSTR anm_name, bool bMixIn, float speed)
{
    if (hand > 1 || script_anim_part > 1 || script_anim_part == hand || m_attached_items[0] || m_attached_items[1])
    {
        Msg("! [free_hand] refused: hand %u, main clip part %u, items %d/%d", u32(hand), u32(script_anim_part), m_attached_items[0] ? 1 : 0,
            m_attached_items[1] ? 1 : 0);
        return 0;
    }
    if (!pSettings->section_exist(hud_section))
    {
        Msg("! [free_hand] motion section [%s] does not exist", hud_section);
        return 0;
    }
    speed *= nlc_hud_speed_k(NLC_SPEED_FIELD);

    player_hud_motion_container* pm = get_hand_motions(hud_section, nullptr);
    player_hud_motion* phm = pm ? pm->find_motion(anm_name) : nullptr;
    if (!phm)
    {
        Msg("! [free_hand] motion [%s] not found in section [%s]", anm_name, hud_section);
        return 0;
    }
    const motion_descr& M = phm->m_animations[Random.randI(phm->m_animations.size())];
    const float bi = READ_IF_EXISTS(pSettings, r_float, hud_section, "blend_in", -1.f);
    // the free hand was not drawn before this clip: no mix from its stale pose (LOOT_INTERACTION_DESIGN 17). An arm still
    // drawn on the last frame (the two-hand sprint pose a one-hand clip just replaced) mixes from that pose (18).
    if (script_free_part != hand && !nlc_hand_was_drawn(hand))
        bMixIn = false;

    IKinematicsAnimated* model = hand == 0 ? m_model : m_model_2;
    const u16 parts[2] = {0, u16(hand == 0 ? 2 : 1)};
    for (const u16 pid : parts)
    {
        CBlend* B = nlc_play_cycle(model, pid, M.mid, bMixIn, bi);
        B->speed *= speed;
        B->timeCurrent = CalculateMotionStartSeconds(phm->params.start_k, B->timeTotal);
    }

    const CMotionDef* md;
    const u32 length = motion_length(phm->params, M, md, m_model, speed);
    if (length == 0)
    {
        Msg("! [free_hand] [%s] is a looping motion, not supported", anm_name);
        return 0;
    }
    script_free_part = hand;
    script_free_end = Device.dwTimeGlobal + length;
    script_free_blend_out = READ_IF_EXISTS(pSettings, r_float, hud_section, "blend_out", -1.f);
    {
        const bool wide = UI()->is_widescreen();
        const Fvector def = {0.f, 0.f, 0.f};
        script_free_offset[0] = READ_IF_EXISTS(pSettings, r_fvector3, hud_section, wide ? "hands_position_16x9" : "hands_position", def);
        script_free_offset[1] = READ_IF_EXISTS(pSettings, r_fvector3, hud_section, wide ? "hands_orientation_16x9" : "hands_orientation", def);
    }
    return length;
}

u32 player_hud::motion_length_script(LPCSTR hud_section, LPCSTR anm_name, float speed)
{
    if (!pSettings->section_exist(hud_section))
    {
        Msg("! script motion section [%s] does not exist", hud_section);
        return 0;
    }

    IKinematicsAnimated* animatedHudItem = NULL;

    if (pSettings->line_exist(hud_section, "item_visual"))
    {
        ::Render->shader_option_hud_loading(true);
        animatedHudItem = ::Render->model_Create(pSettings->r_string(hud_section, "item_visual"))->dcast_PKinematicsAnimated();
        ::Render->shader_option_hud_loading(false);
    }

    player_hud_motion_container* pm = get_hand_motions(hud_section, animatedHudItem);
    if (!pm)
        return 0;

    player_hud_motion* phm = pm->find_motion(anm_name);
    if (!phm)
    {
        Msg("! script motion [%s] not found in section [%s]", anm_name, hud_section);
        return 0;
    }

    const CMotionDef* md;
    return motion_length(phm->params, phm->m_animations[0], md, m_model, speed);
}

void player_hud::update_script_item()
{
    Fvector ypr = item_pos[1];
    ypr.mul(PI / 180.f);
    m_attach_offset.setHPB(ypr.x, ypr.y, ypr.z);
    m_attach_offset.translate_over(item_pos[0]);

    calc_transform(m_attach_idx, m_attach_offset, m_item_pos);

    if (script_anim_item_model)
    {
        script_anim_item_model->UpdateTracks();
        script_anim_item_model->dcast_PKinematics()->CalculateBones_Invalidate();
        script_anim_item_model->dcast_PKinematics()->CalculateBones(TRUE);
    }
}

void player_hud::updateMovementLayerState()
{
    if (!m_movement_layers.size())
        return;

    CActor* pActor = Actor();

    if (!pActor)
        return;

    for (movement_layer* anm : m_movement_layers)
    {
        anm->Stop(false);
    }

    bool need_blend = (script_anim_part != u8(-1) 
            || (m_attached_items[0] && m_attached_items[0]->m_parent_hud_item->NeedBlendAnm()) 
            || (m_attached_items[1] && m_attached_items[1]->m_parent_hud_item->NeedBlendAnm()));

    if (pActor->AnyMove() && need_blend && nlc_gait::hud_moving()) // NLC pass 3: not against a wall
    {
        CEntity::SEntityState state;
        pActor->g_State(state);

        CWeapon* wep = nullptr;

        if (m_attached_items[0] && m_attached_items[0]->m_parent_hud_item->object().cast_weapon())
            wep = m_attached_items[0]->m_parent_hud_item->object().cast_weapon();

        if (wep && wep->IsZoomed())
            state.bCrouch ? m_movement_layers[eAimCrouch]->Play() : m_movement_layers[eAimWalk]->Play();
        else if (state.bCrouch)
            m_movement_layers[eCrouch]->Play();
        else if (state.bSprint)
            m_movement_layers[eSprint]->Play();
        else if (!isActorAccelerated(pActor->MovingState(), false))
            m_movement_layers[eWalk]->Play();
        else
            m_movement_layers[eRun]->Play();
    }
}


float player_hud::PlayBlendAnm(LPCSTR name, u8 part, float speed, float power, bool bLooped, bool no_restart, LPCSTR pivot_bone)
{
    for (script_layer* anm : m_script_layers)
    {
        if (!xr_strcmp(*anm->m_name, name))
        {
            if (!no_restart)
            {
                anm->anm->Stop();
                anm->blend_amount = 0.f;
                anm->blend.identity();
            }

            if (!anm->anm->IsPlaying())
                anm->anm->Play(bLooped);

            anm->anm->bLoop = bLooped;
            anm->m_part = part;
            anm->anm->Speed() = speed;
            anm->m_power = power;
            anm->active = true;
            anm->m_pivot_bone = pivot_bone;
            return (anm->anm->m_MParam.max_t - anm->anm->m_MParam.t_current) / anm->anm->Speed();
        }
    }

    script_layer* anm = xr_new<script_layer>(name, part, speed, power, bLooped, pivot_bone);
    m_script_layers.push_back(anm);
    return (anm->anm->m_MParam.max_t - anm->anm->m_MParam.t_current) / anm->anm->Speed();
}

void player_hud::StopBlendAnm(LPCSTR name, bool bForce)
{
    for (script_layer* anm : m_script_layers)
    {
        if (!xr_strcmp(*anm->m_name, name))
        {
            anm->Stop(bForce);
            return;
        }
    }
}

void player_hud::StopAllBlendAnms(bool bForce)
{
    for (script_layer* anm : m_script_layers)
    {
        anm->Stop(bForce);
    }
}

float player_hud::SetBlendAnmTime(LPCSTR name, float time)
{
    for (script_layer* anm : m_script_layers)
    {
        if (!xr_strcmp(*anm->m_name, name))
        {
            if (!anm->anm->IsPlaying())
                return 0;

            float speed = (anm->anm->m_MParam.max_t - anm->anm->m_MParam.t_current) / time;
            anm->anm->Speed() = speed;
            return speed;
        }
    }

    return 0;
}


player_hud_motion_container* player_hud::get_hand_motions(LPCSTR section, IKinematicsAnimated* animatedHudItem)
{
    for (hand_motions& phm : _m_hand_motions)
    {
        if (phm.section == section)
            return &phm.pm;
    }

    hand_motions& res = _m_hand_motions.emplace_back();
    res.section = section;
    res.pm.load(true, m_model, animatedHudItem, section);

    return &res.pm;
}
