#include "stdafx.h"

#include "ResourceManager.h"
#include "blenders/Blender_Recorder.h"
#include "blenders/Blender.h"

#include "../../xr_3da/igame_persistent.h"
#include "../../xr_3da/environment.h"
#include "../../xr_3da/nlc_prints.h" // NLC

#include "dxRenderDeviceRender.h"

// -- capture R_constant !!!
#define BIND_DECLARE(xf) \
    static class cl_xform_##xf final : public R_constant_setup_cap \
    { \
        void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.xforms.set_c_##xf(C); } \
    } binder_##xf
BIND_DECLARE(w);
BIND_DECLARE(invw);
BIND_DECLARE(v);
BIND_DECLARE(p);
BIND_DECLARE(wv);
BIND_DECLARE(vp);
BIND_DECLARE(wvp);

BIND_DECLARE(w_old);
BIND_DECLARE(v_old);
BIND_DECLARE(p_old);
BIND_DECLARE(wv_old);
BIND_DECLARE(vp_old);
BIND_DECLARE(wvp_old);

static class cl_hemi_cube_pos_faces final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.hemi.set_c_pos_faces(C); }
} binder_hemi_cube_pos_faces;

static class cl_hemi_cube_neg_faces final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.hemi.set_c_neg_faces(C); }
} binder_hemi_cube_neg_faces;

static class cl_material final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.hemi.set_c_material(C); }
} binder_material;

static class cl_heatvision_hotness final : public R_constant_setup_cap
{
    virtual void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.hemi.set_c_hotness(C); }
} binder_heatvision_hotness;

static class cl_dt_scaler final : public R_constant_setup_cap
{
    virtual void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.hemi.set_c_scale(C); }
} binder_scale;

static class cl_lod : public R_constant_setup_cap
{
    virtual void setup(CBackend& cmd_list, R_constant* C) { cmd_list.lod.set_lod(C); }
} binder_lod;

static class cl_texgen final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fmatrix mTexgen;
        const Fmatrix mTexelAdjust = {0.5f, 0.0f, 0.0f, 0.0f, 0.0f, -0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 0.5f, 0.0f, 1.0f};

        mTexgen.mul(mTexelAdjust, cmd_list.xforms.m_wvp);

        cmd_list.set_c(C, mTexgen);
    }
} binder_texgen;

static class cl_VPtexgen final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fmatrix mTexgen;
        const Fmatrix mTexelAdjust = {0.5f, 0.0f, 0.0f, 0.0f, 0.0f, -0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 0.5f, 0.0f, 1.0f};

        mTexgen.mul(mTexelAdjust, cmd_list.xforms.m_vp);

        cmd_list.set_c(C, mTexgen);
    }
} binder_VPtexgen;

// fog
static class cl_fog_plane final : public R_constant_setup
{
    Fvector4 result;

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        // 3D models in UI: no fog (the plane comes from the scene camera and the weather; in the main menu there is no weather and the fog
        // swallowed soft particles)
        if (CUIModels::is_active())
        {
            cmd_list.set_c(C, Fvector4{0.f, 0.f, 0.f, 1.f});
            return;
        }

        // Plane
        Fvector4 plane;
        const Fmatrix& M = Device.mFullTransform;
        plane.x = -(M._14 + M._13);
        plane.y = -(M._24 + M._23);
        plane.z = -(M._34 + M._33);
        plane.w = -(M._44 + M._43);
        const float denom = -1.0f / _sqrt(_sqr(plane.x) + _sqr(plane.y) + _sqr(plane.z));
        plane.mul(denom);

        // Near/Far
        const float A = g_pGamePersistent->Environment().CurrentEnv->fog_near;
        const float B = 1 / (g_pGamePersistent->Environment().CurrentEnv->fog_far - A);
        result.set(-plane.x * B, -plane.y * B, -plane.z * B, 1 - (plane.w - A) * B); // view-plane

        cmd_list.set_c(C, result);
    }
} binder_fog_plane;

// fog-params
static class cl_fog_params final : public R_constant_setup
{
    Fvector4 result;

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        // 3D models in UI: no fog (factor 0 at any distance)
        if (CUIModels::is_active())
        {
            cmd_list.set_c(C, Fvector4{0.f, 1e6f, 1e6f, 0.f});
            return;
        }

        // Near/Far
        const float n = g_pGamePersistent->Environment().CurrentEnv->fog_near;
        const float f = g_pGamePersistent->Environment().CurrentEnv->fog_far;
        const float r = 1 / (f - n);
        result.set(-n * r, n, f, r);

        cmd_list.set_c(C, result);
    }
} binder_fog_params;

// fog-color
static class cl_fog_color final : public R_constant_setup
{
    Fvector4 result{};

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CEnvDescriptor& desc = *g_pGamePersistent->Environment().CurrentEnv;
        result.set(desc.fog_color.x, desc.fog_color.y, desc.fog_color.z, 0);

        cmd_list.set_c(C, result);
    }
} binder_fog_color;

static class cl_wind_params : public R_constant_setup
{
    u32 marker{};
    Fvector4 result{};

    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        if (marker != Device.dwFrame)
        {
            const CEnvDescriptor& E = *g_pGamePersistent->Environment().CurrentEnv;
            result.set(E.wind_direction, E.wind_velocity, g_pGamePersistent->Environment().nlc_wind_dir_base, 0.0f); // NLC z: before the turn

            marker = Device.dwFrame;
        }
        cmd_list.set_c(C, result);
    }
} binder_wind_params;

static class cl_wind_params_old : public R_constant_setup
{
    u32 marker{};
    Fvector4 result{};

    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        if (marker != Device.dwFrame)
        {
            const CEnvDescriptor& E = *g_pGamePersistent->Environment().CurrentEnv;
            result.set(E.wind_direction_old, E.wind_velocity_old, g_pGamePersistent->Environment().nlc_wind_dir_base, 0.0f); // NLC z

            marker = Device.dwFrame;
        }
        cmd_list.set_c(C, result);
    }
} binder_wind_params_old;

// times
static class cl_times final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const float t = Device.fTimeGlobal;
        cmd_list.set_c(C, t, t * 10, t / 10, _sin(t));
    }
} binder_times;

// eye-params
static class cl_eye_P final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const Fvector& V = Device.vCameraPosition;
        cmd_list.set_c(C, V.x, V.y, V.z, 1);
    }
} binder_eye_P;

// interpolated eye position (crookr scope parallax)
static class cl_eye_PL final : public R_constant_setup
{
    Fvector tV{};
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const Fvector& V = Device.vCameraPosition;
        if (!tV.similar(V, 1.5f))
            tV = V;
        tV = tV.lerp(tV, V, scope_fake_interp);
        cmd_list.set_c(C, tV.x, tV.y, tV.z, 1);
    }
} binder_eye_PL;

// eye-params
static class cl_eye_D final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const Fvector& V = Device.vCameraDirection;
        cmd_list.set_c(C, V.x, V.y, V.z, 0);
    }
} binder_eye_D;

// interpolated eye direction (crookr scope parallax)
static class cl_eye_DL final : public R_constant_setup
{
    Fvector tV{};

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const Fvector& V = Device.vCameraDirection;
        if (!tV.similar(V, 0.5f))
            tV = V;
        tV = tV.lerp(tV, V, scope_fake_interp);
        cmd_list.set_c(C, tV.x, tV.y, tV.z, 0);
    }
} binder_eye_DL;

// eye-params
static class cl_eye_N final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const Fvector& V = Device.vCameraTop;
        cmd_list.set_c(C, V.x, V.y, V.z, 0);
    }
} binder_eye_N;

// fake scope params (crookr)
static class cl_fakescope final : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C) { cmd_list.set_c(C, scope_fake_power, scope_fake_radius, 0.f, 0.f); }
} binder_fakescope;
static class cl_fakescope_params1 final : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C) { cmd_list.set_c(C, ps_scope1_params.x, ps_scope1_params.y, ps_scope1_params.z, ps_scope1_params.w); }
} binder_fakescope_params1;
static class cl_fakescope_params2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_scope2_params.x, ps_scope2_params.y, ps_scope2_params.z, ps_scope2_params.w); }
} binder_fakescope_params2;
static class cl_fakescope_params3 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_scope3_params.x, ps_scope3_params.y, ps_scope3_params.z, ps_scope3_params.w); }
} binder_fakescope_params3;

// D-Light0
static class cl_sun0_color final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CEnvDescriptor& desc = *g_pGamePersistent->Environment().CurrentEnv;
        result.set(desc.sun_color.x, desc.sun_color.y, desc.sun_color.z, 0);

        cmd_list.set_c(C, result);
    }
} binder_sun0_color;

static class cl_sun0_dir_w final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CEnvDescriptor& desc = *g_pGamePersistent->Environment().CurrentEnv;
        result.set(desc.sun_dir.x, desc.sun_dir.y, desc.sun_dir.z, 0);

        cmd_list.set_c(C, result);
    }
} binder_sun0_dir_w;

static class cl_sun0_dir_e final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector D;
        const CEnvDescriptor& desc = *g_pGamePersistent->Environment().CurrentEnv;
        Device.mView.transform_dir(D, desc.sun_dir);
        D.normalize();
        result.set(D.x, D.y, D.z, 0);

        cmd_list.set_c(C, result);
    }
} binder_sun0_dir_e;

static class cl_amb_color final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CEnvDescriptorMixer& desc = *g_pGamePersistent->Environment().CurrentEnv;
        result.set(desc.ambient.x, desc.ambient.y, desc.ambient.z, desc.weight);

        cmd_list.set_c(C, result);
    }
} binder_amb_color;

static class cl_hemi_color final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CEnvDescriptor& desc = *g_pGamePersistent->Environment().CurrentEnv;
        result.set(desc.hemi_color.x, desc.hemi_color.y, desc.hemi_color.z, desc.hemi_color.w);

        cmd_list.set_c(C, result);
    }
} binder_hemi_color;

static class cl_screen_res final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        const float width = static_cast<float>(target ? target->GetActiveWidth() : Device.dwWidth);
        const float height = static_cast<float>(target ? target->GetActiveHeight() : Device.dwHeight);
        cmd_list.set_c(C, width, height, 1.f / width, 1.f / height);
    }
} binder_screen_res;

static class cl_render_res final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        const float width = static_cast<float>(target ? target->GetRenderWidth() : Device.dwWidth);
        const float height = static_cast<float>(target ? target->GetRenderHeight() : Device.dwHeight);
        cmd_list.set_c(C, width, height, 1.f / width, 1.f / height);
    }
} binder_render_res;

static class cl_display_res final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        const float width = static_cast<float>(target ? target->GetDisplayWidth() : Device.dwWidth);
        const float height = static_cast<float>(target ? target->GetDisplayHeight() : Device.dwHeight);
        cmd_list.set_c(C, width, height, 1.f / width, 1.f / height);
    }
} binder_display_res;

static class cl_render_subrect final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        cmd_list.set_c(C, target ? target->GetRenderSubrectScaleX() : 1.f, target ? target->GetRenderSubrectScaleY() : 1.f, 0.f, 0.f);
    }
} binder_render_subrect;

static class cl_screen_params final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        result.set(Device.fFOV, Device.fASPECT, tan(deg2rad(Device.fFOV) / 2), g_pGamePersistent->Environment().CurrentEnv->far_plane * 0.75f);

        cmd_list.set_c(C, result);
    }
} binder_screen_params;

static class cl_rain_params final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, g_pGamePersistent->Environment().CurrentEnv->rain_density, g_pGamePersistent->Environment().wetness_factor, 0.0f, 0.0f);
    }
} binder_rain_params;

static class cl_cam_inertia_smooth : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, shader_exports.get_cam_inertia_smooth()); }
} binder_cam_inertia_smooth;

static class cl_hud_params final : public R_constant_setup //--#SM+#--
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, shader_exports.get_hud_params()); }
} binder_hud_params;

static class cl_ogsr_game_time final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        u32 hours{0}, mins{0}, secs{0}, milisecs{0};
        if (g_pGameLevel)
            g_pGameLevel->GetGameTimeForShaders(hours, mins, secs, milisecs);
        cmd_list.set_c(C, float(hours), float(mins), float(secs), float(milisecs));
    }
} binder_ogsr_game_time;

static class cl_pda_params final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto& P = shader_exports.get_pda_params();
        cmd_list.set_c(C, P.x, P.y, shader_exports.get_pda_screen_vision(), P.z);
    }
} binder_pda_params;

static class cl_actor_params final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto& P = shader_exports.get_actor_params();
        cmd_list.set_c(C, P.x, P.y, P.z, g_pGamePersistent->Environment().USED_COP_WEATHER ? 1.0f : 0.0f);
    }
} binder_actor_params;

static class cl_actor_params2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto& P = shader_exports.get_actor_params2();
        cmd_list.set_c(C, P.x, P.y, P.z, static_cast<float>(ps_r2_ls_flags_ext.test(R2FLAGEXT_LENS_FLARE) && r_lens_flare_mode == new_shader_flare));
    }
} binder_actor_params2;

static class cl_flare_params final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        extern float ps_lens_flare_sun_blend;
        cmd_list.set_c(C, 1.f, ps_lens_flare_sun_blend, 0.f, 0.f);
    }
} binder_flare_params;

static class cl_laser_params final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto& P = shader_exports.get_laser_params();
        cmd_list.set_c(C, P.x, P.y, 0.f, P.z);
    }
} binder_laser_params;

static class cl_sky_color final : public R_constant_setup
{
    Fvector4 result{};
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto* desc = g_pGamePersistent->Environment().CurrentEnv;
        result.set(desc->sky_color.x, desc->sky_color.y, desc->sky_color.z, desc->sky_rotation);
        cmd_list.set_c(C, result);
    }
} binder_sky_color;

static class cl_inv_v final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, Device.mInvView);
    }
} binder_inv_v;

static class ssfx_wpn_dof_1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto& P = shader_exports.get_dof_params();
        cmd_list.set_c(C, P.x, P.y, P.z, P.w);
    }
} ssfx_wpn_dof_1;

static class ssfx_wpn_dof_2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_wpn_dof_2, 0, 0, 0); }
} ssfx_wpn_dof_2;

extern float ps_pnv_noise;
extern float ps_pnv_scanlines;
extern float ps_pnv_scintillation;
extern float ps_pnv_position;
extern float ps_pnv_radius;

extern float ps_pnv_params_1;
extern float ps_pnv_params_2;
extern float ps_pnv_params_3;
extern float ps_pnv_params_4;

extern float ps_pnv_params_1_2;
extern float ps_pnv_params_2_2;
extern float ps_pnv_params_3_2;
extern float ps_pnv_params_4_2;

static class pnv_param_1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_pnv_position, ps_pnv_radius, static_cast<float>(ps_pnv_mode), 0.f); }
} pnv_param_1;

static class pnv_param_2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_pnv_params_1, ps_pnv_params_2, ps_pnv_params_3, ps_pnv_params_4); }
} pnv_param_2;

static class pnv_param_3 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_pnv_noise, ps_pnv_scanlines, ps_pnv_scintillation, 0.f); }
} pnv_param_3;

static class pnv_param_4 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_pnv_params_1_2, ps_pnv_params_2_2, ps_pnv_params_3_2, ps_pnv_params_4_2); }
} pnv_param_4;

static class ssfx_blood_decals final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_blood_decals); }
} ssfx_blood_decals;

static class ssfx_hud_drops_1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_hud_drops_1); }
} ssfx_hud_drops_1;

static class ssfx_hud_drops_2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_hud_drops_2); }
} ssfx_hud_drops_2;

static class ssfx_lightsetup_1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_lightsetup_1); }
} ssfx_lightsetup_1;

static class ssfx_is_underground final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_is_underground ? 1.f : 0.f, 0.f, 0.f, 0.f); }
} ssfx_is_underground;

static class ssfx_wetsurfaces_1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_wetsurfaces_1); }
} ssfx_wetsurfaces_1;

static class ssfx_wetsurfaces_2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_wetsurfaces_2); }
} ssfx_wetsurfaces_2;

static class pp_image_corrections : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) { cmd_list.set_c(C, ps_r2_img_exposure, ps_r2_img_gamma, ps_r2_img_saturation, 1); }
} pp_image_corrections;

static class pp_color_grading final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_r2_img_cg.x, ps_r2_img_cg.y, ps_r2_img_cg.z, 1); }
} pp_color_grading;

static class ssfx_gloss final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_gloss_minmax.x, ps_ssfx_gloss_minmax.y, ps_ssfx_gloss_factor, 0.f); }
} ssfx_gloss;

static class ssfx_florafixes_1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_florafixes_1); }
} ssfx_florafixes_1;

static class ssfx_florafixes_2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_florafixes_2); }
} ssfx_florafixes_2;

// NLC: flora colour variation ( ssfx_flora_variation.h ), x = grass strength, y = tree strength, z = 1: only tree branches use the foliage material
static class ssfx_flora_variation final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (ps_ssfx_compare) // A/B: no variation, foliage material as upstream
            cmd_list.set_c(C, 0.f, 0.f, 0.f, 0.f);
        else
            cmd_list.set_c(C, ps_ssfx_flora_variation, ps_ssfx_tree_variation, ps_ssfx_foliage_mask ? 1.f : 0.f, 0.f);
    }
} ssfx_flora_variation;

// NLC: SSS 23 water ( ssfx_water*.ps ), x = reflection resolution divider, y = reflection blur, z = reflection strength
static class ssfx_water final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, static_cast<float>(std::clamp(ps_ssfx_water_res, 1, 4)), ps_ssfx_water_blur, ps_ssfx_water_reflection, 0.f);
    }
} ssfx_water;

// NLC: Build C strengths ( ssfx_extra.h ), x: wind gusts, y: HUD bloom, z: sun-coloured fog, w: specular occlusion
static class ssfx_extra final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (ps_ssfx_compare)
            cmd_list.set_c(C, 0.f, 1.f, 0.f, 0.f);
        else
            cmd_list.set_c(C, ps_ssfx_wind_gusts, ps_ssfx_bloom_hud, ps_ssfx_fog_sun, ps_ssfx_spec_occlusion);
    }
} ssfx_extra;

// NLC: cloud shadows ( ssfx_cloud_shadows.h ), x: sky rotation, y: clouds opacity, z: strength, w: 0 while ssfx_compare
static class ssfx_clouds final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CEnvDescriptor& E = *g_pGamePersistent->Environment().CurrentEnv;
        cmd_list.set_c(C, E.sky_rotation, E.clouds_color.w, ps_ssfx_cloud_shadows, ps_ssfx_compare ? 0.f : (ps_ssfx_debug_clouds ? 2.f : 1.f));
    }
} ssfx_clouds;

// NLC: cloud texture offsets ( clouds.vs, ssfx_cloud_shadows.h ), integrated from the wind ( CEnvironment::nlc_clouds_update )
static class nlc_cloud_ofs final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, g_pGamePersistent->Environment().nlc_cloud_ofs); }
} nlc_cloud_ofs;

// NLC K4 ( docs/RAIN_CLOUDS_DESIGN.md 5.4 ): x = sun-break coverage of the current weather blend ( ssfx_cloud_shadows.h )
static class nlc_sun_breaks final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, g_pGamePersistent->Environment().CurrentEnv->nlc_sun_breaks, 0.f, 0.f, 0.f); }
} nlc_sun_breaks;

// NLC: integrated wind drift ( CEnvironment::nlc_clouds_update ): xy = integral ( cos, sin )( wind_direction ) dt,
// zw = the same x wind speed; replaces direction x timers.x in screenspace_wind.h and ssfx_water.ps
static class nlc_wind_int final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, g_pGamePersistent->Environment().nlc_wind_int); }
} nlc_wind_int;
static class nlc_wind_int_old final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, g_pGamePersistent->Environment().nlc_wind_int_old); }
} nlc_wind_int_old;
// NLC ( SSS 24 water wind layer ): x = integral of the wind speed ( 0 ~ 1 ) dt, smooth through direction changes
static class nlc_wind_scroll final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, g_pGamePersistent->Environment().nlc_wind_scroll, 0.f, 0.f, 0.f); }
} nlc_wind_scroll;

// NLC ( SSS 24, docs/SSS24_UPGRADE_DESIGN.md 3.5 / 3.6 ): x = frame time ( s ), y = frame counter ( IGN noise rotation ),
// z = ssfx_docc_v24 ( plane disocclusion test ), w = 1 while the rain ripple simulation runs this frame
static class ssfx_timedelta final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        cmd_list.set_c(C, Device.fTimeDelta, static_cast<float>(Device.dwFrame), ps_ssfx_docc_v24 ? 1.f : 0.f,
                       target && target->ssfx_rain_sim_running() ? 1.f : 0.f);
    }
} ssfx_timedelta;

// NLC ( SSS 24 ): previous view space -> current view space ( ssfx_temporal.h ssfx_docc_plane )
static class ssfx_m_prev_to_curr final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        cmd_list.set_c(C, target ? target->ssfx_m_prev_to_curr : Fidentity);
    }
} ssfx_m_prev_to_curr;

// NLC ( SSS 24, 3.7 ): x 1 = $user$ssfx_terrain_h holds this level's four detail heights ( deffer_terrain_high_flat.ps )
static class ssfx_terrain_atlas final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const CRenderTarget* target = RImplementation.Target;
        cmd_list.set_c(C, target && target->ssfx_terrain_atlas_valid() ? 1.f : 0.f, 0.f, 0.f, 0.f);
    }
} ssfx_terrain_atlas;

// NLC: footstep ripples ( ssfx_step_ripples.h ), 8 x float4: xyz feet position, w: movement 0 ~ 1 ( x strength ).
// Slot 0 is the player ( camera ), the others the nearest moving grass benders ( NPCs, mutants ). Movement is measured
// here once per frame from the positions of the previous frame; it fades over ~1.5 s after stopping, so the rings
// die out instead of vanishing the frame the walker stops.
static class ssfx_steps final : public R_constant_setup
{
    static constexpr u32 count = 8;
    u32 frame{};
    Fvector4 data[count]{};
    Fvector prev_cam{};
    float act_cam{};
    // NLC 3.612: indexed by the IGame_Persistent bender slots ( walkers keep their slot while they own it )
    static constexpr size_t slots = IGame_Persistent::GRASS_BENDERS_MAX;
    float act[slots]{};
    Fvector prev_pos[slots]{};
    u16 prev_id[slots]{};

    void update()
    {
        const float dt = std::max(Device.fTimeDelta, 0.001f);
        const float strength = ps_ssfx_compare ? 0.f : ps_ssfx_step_ripples;
        const float fade = dt / 1.5f;
        const Fvector& cam = Device.vCameraPosition;

        act_cam = std::max(std::clamp(cam.distance_to_xz(prev_cam) / dt / 2.f, 0.f, 1.f), act_cam - fade);
        if (cam.distance_to_xz(prev_cam) > 5.f) // teleport / level change
            act_cam = 0.f;
        data[0].set(cam.x, cam.y - 1.6f, cam.z, act_cam * strength);
        prev_cam = cam;

        struct cand
        {
            float dist;
            Fvector4 v;
        };
        cand list[slots];
        u32 n = 0;
        // NLC 3.612: upstream moved the benders into IGame_Persistent slots ( grass_shader_data is gone ); slot 0 is the actor
        const IGame_Persistent::GrassBender* benders = g_pGamePersistent->NlcGrassBenders();
        for (u32 i = 1; i < slots; ++i)
        {
            const IGame_Persistent::GrassBender& b = benders[i];
            const bool walker = b.used && b.kind == IGame_Persistent::GrassBender::kWalk;
            const Fvector p = b.pos;
            const u16 id = walker ? b.id : u16(0);
            const bool same = id != 0 && prev_id[i] == id;
            const float move = same ? std::clamp(p.distance_to_xz(prev_pos[i]) / dt / 2.f, 0.f, 1.f) : 0.f;
            act[i] = same ? std::max(move, act[i] - fade) : 0.f;
            prev_pos[i] = p;
            prev_id[i] = id;

            if (id == 0 || b.anim != IGame_Persistent::BENDER_ANIM_DEFAULT || act[i] <= 0.f)
                continue;
            list[n++] = {cam.distance_to_sqr(p), Fvector4{p.x, p.y, p.z, act[i] * strength}};
        }
        std::sort(list, list + n, [](const cand& a, const cand& b) { return a.dist < b.dist; });

        for (u32 s = 1; s < count; ++s)
            data[s] = s - 1 < n ? list[s - 1].v : Fvector4{0.f, -1000.f, 0.f, 0.f};
    }

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (frame != Device.dwFrame)
        {
            frame = Device.dwFrame;
            update();
        }
        for (u32 s = 0; s < count; ++s)
            cmd_list.set_ca(C, s, data[s]);
    }
} ssfx_steps;

// NLC .216: impact ripples ( nlc_ripples.h ): the 16 nearest events within 40 m ( .217, was 30 ) that are younger than their
// lifetime. Per kind ( footfall, bullet, object, explosion ): ring front speed m/s, wave number 1/m, lifetime s, strength
namespace nlc_impacts_bind
{
constexpr u32 count = 16;
u32 frame{u32(-1)};
Fvector4 pos_age[count]{}, par[count]{}, info{};
// .218: footfall life 1.2 -> 0.8 s
constexpr float kind_par[4][4]{{0.4f, 63.f, 0.8f, 0.6f}, {0.6f, 105.f, 1.0f, 1.f}, {0.4f, 78.f, 1.5f, 1.f}, {2.0f, 31.f, 2.5f, 1.5f}};

void update()
{
    if (frame == Device.dwFrame)
        return;
    frame = Device.dwFrame;

    const float strength = ps_ssfx_compare ? 0.f : ps_ssfx_impact_ripples;
    SNlcImpact ev[NLC_IMPACT_MAX];
    const u32 n = strength > 0.f ? nlc_impacts_copy(ev, NLC_IMPACT_MAX) : 0;
    const float now = Device.fTimeGlobal;
    const Fvector& cam = Device.vCameraPosition;

    struct cand
    {
        float d;
        u32 i;
    };
    cand c[NLC_IMPACT_MAX];
    u32 m = 0;
    for (u32 i = 0; i < n; ++i)
    {
        const u32 k = std::min(ev[i].kind, 3u);
        const float d = ev[i].pos.distance_to_sqr(cam);
        if (now - ev[i].t0 < kind_par[k][2] && d < _sqr(40.f))
            c[m++] = {d, i};
    }
    std::sort(c, c + m, [](const cand& a, const cand& b) { return a.d < b.d; });
    m = std::min(m, count);
    for (u32 s = 0; s < m; ++s)
    {
        const SNlcImpact& e = ev[c[s].i];
        const u32 k = std::min(e.kind, 3u);
        pos_age[s].set(e.pos.x, e.pos.y, e.pos.z, now - e.t0);
        par[s].set(e.strength * kind_par[k][3], kind_par[k][0], kind_par[k][1], kind_par[k][2]);
    }
    info.set(float(m), strength, 0.f, 0.f);
}
} // namespace nlc_impacts_bind

static class ssfx_impacts final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        nlc_impacts_bind::update();
        for (u32 s = 0; s < nlc_impacts_bind::count; ++s)
            cmd_list.set_ca(C, s, nlc_impacts_bind::pos_age[s]);
    }
} ssfx_impacts;

static class ssfx_impacts_p final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        nlc_impacts_bind::update();
        for (u32 s = 0; s < nlc_impacts_bind::count; ++s)
            cmd_list.set_ca(C, s, nlc_impacts_bind::par[s]);
    }
} ssfx_impacts_p;

static class ssfx_impacts_n final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        nlc_impacts_bind::update();
        cmd_list.set_c(C, nlc_impacts_bind::info);
    }
} ssfx_impacts_n;

// NLC .216: puddle ripple A/B ( ssfx_puddle_ripples, 1 = old behaviour per component )
static class ssfx_puddle_ripples final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_puddle_ripples); }
} ssfx_puddle_ripples;

// NLC: SSS 23 indirect light combine ( combine_1.ps ), x = intensity, y = vibrance, z = local-light bounce ( ssfx_il_local )
static class ssfx_il_combine final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_il_intensity, 1.f, ps_ssfx_il_local, 0.f); }
} ssfx_il_combine;

// NLC .84: ssfx_extra2 ( ssfx_extra.h ), x: AO on direct light, y: ground mist; 0 while ssfx_compare
static class ssfx_extra2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (ps_ssfx_compare)
            cmd_list.set_c(C, 0.f, 0.f, 0.f, 0.f);
        else
            cmd_list.set_c(C, ps_ssfx_ao_direct, ps_ssfx_ground_mist, 0.f, 0.f);
    }
} ssfx_extra2;

// NLC: fog redesign ( ssfx_fog_params.h, docs/FOG_DESIGN.md ). x: mode ( 0 = old fog, also while ssfx_compare ), y: split
// view, z: debug view, w: sky colour strength ( ssfx_fog_sky x weather fog_sky_blend )
static class ssfx_fog_atmo final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto* env = g_pGamePersistent->Environment().CurrentEnv;
        const float sky = ps_ssfx_fog_sky * (env ? env->fog_sky_blend : 1.f);
        cmd_list.set_c(C, ps_ssfx_compare ? 0.f : float(ps_ssfx_fog_mode), float(ps_ssfx_fog_split), float(ps_ssfx_fog_debug), sky);
    }
} ssfx_fog_atmo;

// x: gate strength, y: camera sky openness, z: interior mode, w: interior density
static class ssfx_fog_gate final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, ps_ssfx_fog_gate_mode > 0 ? ps_ssfx_fog_gate : 0.f, g_pGamePersistent->Environment().fog_sky_open, float(ps_ssfx_fog_interior),
                       ps_ssfx_fog_interior_density);
    }
} ssfx_fog_gate;

// .201: rain depth map for the view-ray gate ( ssfx_fog_gate_mode 2 ). x: map valid this frame, y: depth per metre,
// z: map texel size in metres ( .205 )
static class ssfx_fog_map final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_fog_map_params.x, ps_ssfx_fog_map_params.y, ps_ssfx_fog_map_params.z, ps_ssfx_fog_map_params.w); } // .210: w
} ssfx_fog_map;

// NLC .217: upwind offset per metre of cover height ( r3_rain_slant_mode 0 ), w: valid
static class ssfx_rain_slant final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_rain_slant); }
} ssfx_rain_slant;

// world -> rain map ( uv, depth )
static class ssfx_fog_map_xf final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_fog_map_xform); }
} ssfx_fog_map_xf;

// x / y: hemi remap low / high, z: interior colour scale, w: height base ( world Y )
static class ssfx_fog_gate2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, ps_ssfx_fog_hemi_lo, std::max(ps_ssfx_fog_hemi_hi, ps_ssfx_fog_hemi_lo + 0.01f), ps_ssfx_fog_interior_dim, g_pGamePersistent->Environment().fog_base);
    }
} ssfx_fog_gate2;

// Sky as skybox.vs / .ps draws it: rgb = sky_color x 1.7 ( vertex colour, so clamped to 0..1 first ), w = sky0 / sky1 weight
static class ssfx_fog_sky final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto* env = g_pGamePersistent->Environment().CurrentEnv;
        if (!env)
        {
            cmd_list.set_c(C, 0.f, 0.f, 0.f, 0.f);
            return;
        }
        cmd_list.set_c(C, clampr(env->sky_color.x, 0.f, 1.f) * 1.7f, clampr(env->sky_color.y, 0.f, 1.f) * 1.7f, clampr(env->sky_color.z, 0.f, 1.f) * 1.7f,
                       clampr(env->weight, 0.f, 1.f));
    }
} ssfx_fog_sky;

// x: sky rotation, y: underground level ( ssfx_is_underground )
static class ssfx_fog_sky2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto* env = g_pGamePersistent->Environment().CurrentEnv;
        cmd_list.set_c(C, env ? env->sky_rotation : 0.f, ps_ssfx_is_underground ? 1.f : 0.f, 0.f, 0.f);
    }
} ssfx_fog_sky2;

// NLC .85: look presets ( img_corrections.h ), x: preset 0..3, y: contrast; ssfx_color_balance: r, g, b. Neutral while
// ssfx_compare
static class ssfx_look final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, ps_ssfx_compare ? 0.f : static_cast<float>(ps_ssfx_look), ps_ssfx_compare ? 1.f : ps_ssfx_contrast, 0.f, 0.f);
    }
} ssfx_look;

static class ssfx_color_balance final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (ps_ssfx_compare)
            cmd_list.set_c(C, 1.f, 1.f, 1.f, 0.f);
        else
            cmd_list.set_c(C, ps_ssfx_color_r, ps_ssfx_color_g, ps_ssfx_color_b, 0.f);
    }
} ssfx_color_balance;

// NLC: flashlight indirect light ( ssfx_il.ps ), 3 x float4 in view space: [0] torch position, 1 / range^2;
// [1] direction, cos( half cone ); [2] normalised colour, ssfx_il_flashlight ( 0 = off / torch off ).
static class ssfx_torch final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const auto& T = g_pGamePersistent->actor_torch;
        const bool on = !ps_ssfx_compare && T.range > 0.f && T.frame + 1 >= Device.dwFrame && T.frame <= Device.dwFrame;
        Fvector p{}, d{};
        Device.mView.transform_tiny(p, T.pos);
        Device.mView.transform_dir(d, T.dir);
        const float k = on ? ps_ssfx_il_flashlight : 0.f;
        cmd_list.set_ca(C, 0, Fvector4{p.x, p.y, p.z, on ? 1.f / (T.range * T.range) : 0.f});
        cmd_list.set_ca(C, 1, Fvector4{d.x, d.y, d.z, _cos(T.cone * 0.5f)});
        const float cmax = std::max({T.color.x, T.color.y, T.color.z, 0.001f}); // colour only, brightness is the cvar
        cmd_list.set_ca(C, 2, Fvector4{T.color.x / cmax, T.color.y / cmax, T.color.z / cmax, k});
    }
} ssfx_torch;

// NLC .52: particle lighting ( nlc_particle_ps.h, docs/PARTICLE_LIGHTING_DESIGN.md A2 - A5 ). Config from
// particle_light.ltx ( nlc_ptcl_cfg ), session overrides from the ssfx_ptcl_* console variables ( < 0 = config ).
// env: x ambient + hemi x sky cube luminance / ref_ambient, y sun luminance / ref_sun ( 0 underground ), z floor, w strength
// ( 0 = off, also under ssfx_compare ); env2: x rain map valid, y camera sky openness, z fog fix, w debug view;
// env3: x curve, y share of the sky ( hemi ) in env.x; nlc_ptcl_class.y takes it away in rooms; z the sky cube factor ( ssfx_ptcl_info )
void nlc_ptcl_env_values(Fvector4& env, Fvector4& env2, Fvector4& env3)
{
    const SNlcPtclCfg& cfg = nlc_ptcl_cfg();
    const auto* E = g_pGamePersistent->Environment().CurrentEnv;
    if (!E)
    {
        env.set(1.f, 1.f, 1.f, 0.f);
        env2.set(0.f, 1.f, 0.f, 0.f);
        env3.set(1.f, 0.f, 0.f, 0.f);
        return;
    }
    const auto lum = [](const Fvector& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; };
    // the ground gets hemi x sky picture ( ssfx_hmodel.h ): before dawn hemi is already up while the picture is still black
    const float cube = cfg.ref_sky > 0.f && E->nlc_sky_ambient >= 0.f ? std::min(E->nlc_sky_ambient / cfg.ref_sky, 1.f) : 1.f; // < 0: not measured, see the [env] log
    const Fvector sky{E->hemi_color.x * cube, E->hemi_color.y * cube, E->hemi_color.z * cube};
    const Fvector amb{sky.x + E->ambient.x, sky.y + E->ambient.y, sky.z + E->ambient.z};
    const float floor_k = ps_ssfx_ptcl_floor >= 0.f ? ps_ssfx_ptcl_floor : cfg.floor;
    const float strength = ps_ssfx_compare ? 0.f : cfg.strength * ps_ssfx_ptcl_env;
    env.set(lum(amb) / cfg.ref_ambient, ps_ssfx_is_underground ? 0.f : lum(E->sun_color) / cfg.ref_sun, floor_k, strength);
    // the fog fix follows the strength: ssfx_ptcl_env 0 ( menu ) = particles exactly as before
    const bool fog_fix = (ps_ssfx_ptcl_fog_fix >= 0 ? ps_ssfx_ptcl_fog_fix > 0 : cfg.fog_fix) && strength > 0.f;
    env2.set(ps_ssfx_fog_map_params.w > 0.5f ? 1.f : 0.f, ps_ssfx_is_underground ? 0.f : g_pGamePersistent->Environment().fog_sky_open, fog_fix ? 1.f : 0.f,
             float(ps_ssfx_ptcl_debug));
    env3.set(ps_ssfx_ptcl_curve > 0.f ? ps_ssfx_ptcl_curve : cfg.curve, lum(amb) > 0.0001f ? lum(sky) / lum(amb) : 0.f, cube, 0.f);
}

// per-draw emissive class: CParticleEffect::Render overrides it after this binder ran; any other draw with a lit particle
// shader gets 1 ( emissive = the authored look ) instead of the previous effect's value
static class nlc_ptcl_class_default final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, 1.f, 0.f, 0.f, 0.f); }
} nlc_ptcl_class_default;

// NLC Snezhnaya: frost in the grass ( DetailManager_CACHE.cpp, deffer_grass.vs )
extern void nlc_frost_values(Fvector4 (&at)[4], Fvector4 (&state)[4]);
static class nlc_frost_at final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 at[4], state[4];
        nlc_frost_values(at, state);
        for (u32 i = 0; i < 4; ++i)
            cmd_list.set_ca(C, i, at[i]);
    }
} nlc_frost_at;
static class nlc_frost_state final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 at[4], state[4];
        nlc_frost_values(at, state);
        for (u32 i = 0; i < 4; ++i)
            cmd_list.set_ca(C, i, state[i]);
    }
} nlc_frost_state;

// per draw as well ( nlc_film.h, nlc_bubble.ps )
static class nlc_ptcl_at_default final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, 0.f, -10000.f, 0.f, 1.f); }
} nlc_ptcl_at_default;

static class nlc_ptcl_up_default final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, 0.f, 1.f, 0.f, 0.f); }
} nlc_ptcl_up_default;

static class nlc_ptcl_touch_default final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, 0.f, 0.f, 100.f, 0.f); }
} nlc_ptcl_touch_default;

static class nlc_ptcl_out_default final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, 0.f, 0.f, 0.f, 0.f); }
} nlc_ptcl_out_default;

static class nlc_ptcl_env final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 e, e2, e3;
        nlc_ptcl_env_values(e, e2, e3);
        cmd_list.set_c(C, e);
    }
} nlc_ptcl_env;

static class nlc_ptcl_env2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 e, e2, e3;
        nlc_ptcl_env_values(e, e2, e3);
        cmd_list.set_c(C, e2);
    }
} nlc_ptcl_env2;

static class nlc_ptcl_env3 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 e, e2, e3;
        nlc_ptcl_env_values(e, e2, e3);
        cmd_list.set_c(C, e3);
    }
} nlc_ptcl_env3;

// the player's torch in world space ( ssfx_torch is in view space ): [0] position, 1 / range^2 ( 0 = off ); [1] direction,
// brightness; [2] colour normalised x strength x brightness, 1 / tan of the half cone. Read in nlc_torch_beam.h
static void nlc_ptcl_torch_values(Fvector4& t0, Fvector4& t1, Fvector4& t2)
{
    const auto& T = g_pGamePersistent->actor_torch;
    const float k = ps_ssfx_ptcl_torch >= 0.f ? ps_ssfx_ptcl_torch : nlc_ptcl_cfg().torch;
    const bool on = !ps_ssfx_compare && k > 0.f && T.range > 0.f && T.cone_now > 0.01f && T.frame + 1 >= Device.dwFrame && T.frame <= Device.dwFrame;
    const float half = std::clamp((T.cone_now + 0.0610865f) * 0.5f, 0.02f, 1.5f); // the border of light::smap_xform_calc: the picture reaches that far
    const float b = k * T.bright;
    const float cmax = std::max({T.color.x, T.color.y, T.color.z, 0.001f});
    t0.set(T.pos.x, T.pos.y, T.pos.z, on ? 1.f / (T.range * T.range) : 0.f);
    t1.set(T.dir.x, T.dir.y, T.dir.z, T.bright);
    t2.set(T.color.x / cmax * b, T.color.y / cmax * b, T.color.z / cmax * b, 1.f / tanf(half));
}

static class nlc_ptcl_torch0 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 t0, t1, t2;
        nlc_ptcl_torch_values(t0, t1, t2);
        cmd_list.set_c(C, t0);
    }
} nlc_ptcl_torch0;

static class nlc_ptcl_torch1 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 t0, t1, t2;
        nlc_ptcl_torch_values(t0, t1, t2);
        cmd_list.set_c(C, t1);
    }
} nlc_ptcl_torch1;

static class nlc_ptcl_torch2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 t0, t1, t2;
        nlc_ptcl_torch_values(t0, t1, t2);
        cmd_list.set_c(C, t2);
    }
} nlc_ptcl_torch2;

// how a Kisel lights up in it ( nlc_film_dim.ps ): weak, average, strong
static class nlc_kisel_glow final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const Fvector& k = nlc_prints_cfg().torch_film;
        cmd_list.set_c(C, k.x, k.y, k.z, 0.f);
    }
} nlc_kisel_glow;

// NLC: SSS 23 compare toggle, x = 1 when the passes are skipped ( consumers use neutral values ). Also 1 while the true
// PiP scope view records: its AO / IL / screen-space shadows / water reflections do not exist ( docs/SCOPE_TRUE_PIP_DESIGN.md 4.9 )
static class ssfx_compare final : public R_constant_setup
{
    // NLC B2.4: y = the AO bypass alone ( combine_1 ): off in the scope view when its own AO ran this frame
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        const bool pip_ao = ps_r_3dss_pip_pass && ps_r_3dss_pip_ao_live;
        cmd_list.set_c(C, ps_ssfx_compare || ps_r_3dss_pip_pass ? 1.f : 0.f, ps_ssfx_compare || (ps_r_3dss_pip_pass && !pip_ao) ? 1.f : 0.f, 0.f, 0.f);
    }
} ssfx_compare;

// NLC: true PiP lens composite ( 3dss_reticle.ps ): x active, y image half-extent, z display aspect, w 1 / image size
static class s3ds_pip final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_r_3dss_pip_params); }
} s3ds_pip;

// NLC B3: lens look and sun glare of the true PiP lens ( 3dss_reticle.ps )
static class s3ds_look final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_r_3dss_pip_look); }
} s3ds_look;
static class s3ds_look2 final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_r_3dss_pip_look2); }
} s3ds_look2;
static class s3ds_sun final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_r_3dss_pip_sun); }
} s3ds_sun;
static class s3ds_look_k final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_r_3dss_pip_look_scale, 0.f, 0.f, 0.f); }
} s3ds_look_k;

static class ssfx_wind_grass final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_wind_grass); }
} ssfx_wind_grass;

static class ssfx_wind_trees final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_wind_trees); }
} ssfx_wind_trees;

static class ssfx_wind_anim : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        Fvector3 WindAni = g_pGamePersistent->Environment().wind_anim;
        cmd_list.set_c(C, WindAni.x, WindAni.y, WindAni.z, 0);
    }
} ssfx_wind_anim;

static class ssfx_wind_anim_old : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        Fvector3 WindAni = g_pGamePersistent->Environment().wind_anim_old;
        cmd_list.set_c(C, WindAni.x, WindAni.y, WindAni.z, 0);
    }
} ssfx_wind_anim_old;

static class ssfx_lut : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C) { cmd_list.set_c(C, ps_ssfx_lut); }
} ssfx_lut;

static class ssfx_shadow_bias : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C) { cmd_list.set_c(C, ps_ssfx_shadow_bias.x, ps_ssfx_shadow_bias.y, 0, 0); }
} ssfx_shadow_bias;

static class ssfx_bloom_1 : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        Fvector4 BloomSetup{};
        if (ps_ssfx_bloom_use_presets)
        {
            BloomSetup.x = g_pGamePersistent->Environment().CurrentEnv->bloom_threshold;
            BloomSetup.y = g_pGamePersistent->Environment().CurrentEnv->bloom_exposure;
            BloomSetup.w = g_pGamePersistent->Environment().CurrentEnv->bloom_sky_intensity;
        }
        else
        {
            BloomSetup.x = ps_ssfx_bloom_1.x;
            BloomSetup.y = ps_ssfx_bloom_1.y;
            BloomSetup.w = ps_ssfx_bloom_1.w;
        }
        cmd_list.set_c(C, BloomSetup);
    }
} ssfx_bloom_1;

static class ssfx_bloom_2 : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_bloom_2); }
} ssfx_bloom_2;

static class ssfx_pom: public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_pom); }
} ssfx_pom;

static class ssfx_terrain_pom final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_terrain_pom); }
} ssfx_terrain_pom;

static class ssfx_terrain_offset final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, ps_ssfx_terrain_offset); }
} ssfx_terrain_offset;

static class cl_taa_jitter final : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, 
            ps_r_taa_jitter.x, 
            ps_r_taa_jitter.y,
            0.f, 
            ps_r_alphatest_threshold);
    }
} binder_taa_jitter;

extern float r_dtex_paralax_range;
static class cl_parallax : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        const float h = ps_r2_df_parallax_h;
        cmd_list.set_c(C, h, -h / 2.f, 1.f / r_dtex_paralax_range, 1.f / r_dtex_paralax_range);
    }
} binder_parallax;


static class cl_pos_decompress_params : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        const float VertTan = -1.0f * tanf(deg2rad(Device.fFOV / 2.0f));
        const float HorzTan = -VertTan / Device.fASPECT;

        const CRenderTarget* target = RImplementation.Target;
        const float width = static_cast<float>(target ? target->GetActiveWidth() : Device.dwWidth);
        const float height = static_cast<float>(target ? target->GetActiveHeight() : Device.dwHeight);
        cmd_list.set_c(C, HorzTan, VertTan, (2.0f * HorzTan) / width, (2.0f * VertTan) / height);
    }
} binder_pos_decompress_params;

static class cl_pos_decompress_params2 : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        const CRenderTarget* target = RImplementation.Target;
        const float width = static_cast<float>(target ? target->GetActiveWidth() : Device.dwWidth);
        const float height = static_cast<float>(target ? target->GetActiveHeight() : Device.dwHeight);
        cmd_list.set_c(C, width, height, 1.f / width, 1.f / height);
    }
} binder_pos_decompress_params2;

// while CUIModels::render draws a 3D model tile (else zero): particle.ps fades against the tile's ground plane, not the scene's position buffer
static class cl_ui3d_mode final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, CUIModels::is_active() ? CUIModels::shader_mode() : Fvector4{}); }
} binder_ui3d_mode;

static class cl_ui3d_proj final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, CUIModels::is_active() ? CUIModels::shader_proj() : Fvector4{}); }
} binder_ui3d_proj;

static class cl_ui3d_ground final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, CUIModels::is_active() ? CUIModels::shader_ground() : Fvector4{}); }
} binder_ui3d_ground;

// the outline of the 3D model tile the UI draws now (hud_ui3d; CUIModels::set_outline around a static's draw)
static class cl_ui3d_outline final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, CUIModels::shader_outline()); }
} binder_ui3d_outline;

static class cl_ui3d_outline_params final : public R_constant_setup_cap
{
    void setup(CBackend& cmd_list, R_constant* C) override { cmd_list.set_c(C, CUIModels::shader_outline_params()); }
} binder_ui3d_outline_params;

static class cl_mProject : public R_constant_setup
{
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        cmd_list.set_c(C, Device.mProjectSaved._43, Device.mProjectSaved._33, Device.mProject_hud._43, Device.mProject_hud._33);
    }
} binder_mProject;

static class cl_sun_shafts_intensity : public R_constant_setup
{
    virtual void setup(CBackend& cmd_list, R_constant* C)
    {
        const CEnvDescriptor& E = *g_pGamePersistent->Environment().CurrentEnv;
        const float fValue = E.m_fSunShaftsIntensity;
        cmd_list.set_c(C, fValue, fValue, fValue, 0);
    }
} binder_sun_shafts_intensity;

static class cl_artifacts final : public R_constant_setup
{
    u32 marker{};
    Fmatrix result{};

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (marker != Device.dwFrame)
        {
            result._11 = shader_exports.get_artefact_position(start_val).x;
            result._12 = shader_exports.get_artefact_position(start_val).y;
            result._13 = shader_exports.get_artefact_position(start_val + 1).x;
            result._14 = shader_exports.get_artefact_position(start_val + 1).y;
            result._21 = shader_exports.get_artefact_position(start_val + 2).x;
            result._22 = shader_exports.get_artefact_position(start_val + 2).y;
            result._23 = shader_exports.get_artefact_position(start_val + 3).x;
            result._24 = shader_exports.get_artefact_position(start_val + 3).y;
            result._31 = shader_exports.get_artefact_position(start_val + 4).x;
            result._32 = shader_exports.get_artefact_position(start_val + 4).y;
            result._33 = shader_exports.get_artefact_position(start_val + 5).x;
            result._34 = shader_exports.get_artefact_position(start_val + 5).y;
            result._41 = shader_exports.get_artefact_position(start_val + 6).x;
            result._42 = shader_exports.get_artefact_position(start_val + 6).y;
            result._43 = shader_exports.get_artefact_position(start_val + 7).x;
            result._44 = shader_exports.get_artefact_position(start_val + 7).y;

            marker = Device.dwFrame;
        }
        cmd_list.set_c(C, result);
    }

    u32 start_val;

public:
    cl_artifacts() = delete;
    cl_artifacts(u32 v) : start_val(v) {}
} binder_artifacts{0}, binder_artifacts2{8}, binder_artifacts3{16};

static class cl_anomalys final : public R_constant_setup
{
    u32 marker{};
    Fmatrix result{};

    void setup(CBackend& cmd_list, R_constant* C) override
    {
        if (marker != Device.dwFrame)
        {
            result._11 = shader_exports.get_anomaly_position(start_val).x;
            result._12 = shader_exports.get_anomaly_position(start_val).y;
            result._13 = shader_exports.get_anomaly_position(start_val + 1).x;
            result._14 = shader_exports.get_anomaly_position(start_val + 1).y;
            result._21 = shader_exports.get_anomaly_position(start_val + 2).x;
            result._22 = shader_exports.get_anomaly_position(start_val + 2).y;
            result._23 = shader_exports.get_anomaly_position(start_val + 3).x;
            result._24 = shader_exports.get_anomaly_position(start_val + 3).y;
            result._31 = shader_exports.get_anomaly_position(start_val + 4).x;
            result._32 = shader_exports.get_anomaly_position(start_val + 4).y;
            result._33 = shader_exports.get_anomaly_position(start_val + 5).x;
            result._34 = shader_exports.get_anomaly_position(start_val + 5).y;
            result._41 = shader_exports.get_anomaly_position(start_val + 6).x;
            result._42 = shader_exports.get_anomaly_position(start_val + 6).y;
            result._43 = shader_exports.get_anomaly_position(start_val + 7).x;
            result._44 = shader_exports.get_anomaly_position(start_val + 7).y;

            marker = Device.dwFrame;
        }
        cmd_list.set_c(C, result);
    }

    u32 start_val;

public:
    cl_anomalys() = delete;
    cl_anomalys(u32 v) : start_val(v) {}
} binder_anomalys{0}, binder_anomalys2{8}, binder_anomalys3{16};

static class cl_detector final : public R_constant_setup
{
    Fvector4 result;
    void setup(CBackend& cmd_list, R_constant* C) override
    {
        result.set((float)(shader_exports.get_detector_params().x), (float)(shader_exports.get_detector_params().y), 0.f, 0.f);

        cmd_list.set_c(C, result);
    }
} binder_detector;


// Standart constant-binding
void CBlender_Compile::SetMapping() const
{
    // Igor temp solution for the texgen functionality in the shader
    r_Constant("m_texgen", &binder_texgen);
    r_Constant("mVPTexgen", &binder_VPtexgen);

    // fog-params
    r_Constant("fog_plane", &binder_fog_plane);
    r_Constant("fog_params", &binder_fog_params);
    r_Constant("fog_color", &binder_fog_color);

    // Rain
    r_Constant("rain_params", &binder_rain_params);

    // time
    r_Constant("timers", &binder_times);

    // eye-params
    r_Constant("eye_position", &binder_eye_P);
    r_Constant("eye_position_lerp", &binder_eye_PL); // crookr
    r_Constant("eye_direction", &binder_eye_D);
    r_Constant("eye_direction_lerp", &binder_eye_DL); // crookr

    r_Constant("eye_normal", &binder_eye_N);

    // global-lighting (env params)
    r_Constant("L_ambient", &binder_amb_color);
    r_Constant("L_sun_color", &binder_sun0_color);
    r_Constant("L_sun_dir_w", &binder_sun0_dir_w);
    r_Constant("L_sun_dir_e", &binder_sun0_dir_e);
    r_Constant("L_hemi_color", &binder_hemi_color);

    r_Constant("screen_res", &binder_screen_res);
    r_Constant("render_res", &binder_render_res);
    r_Constant("display_res", &binder_display_res);
    r_Constant("render_subrect", &binder_render_subrect);
    r_Constant("ogse_c_screen", &binder_screen_params);

    // misc
    r_Constant("m_hud_params", &binder_hud_params); //--#SM+#--

    r_Constant("ogsr_game_time", &binder_ogsr_game_time);

    r_Constant("m_affects", &binder_pda_params);

    r_Constant("m_actor_params", &binder_actor_params);
    r_Constant("m_actor_position", &binder_actor_params2);

    r_Constant("m_flare_params", &binder_flare_params);

    r_Constant("laser_params", &binder_laser_params);

    r_Constant("fakescope", &binder_fakescope);
    r_Constant("fakescope_params1", &binder_fakescope_params1);
    r_Constant("fakescope_params2", &binder_fakescope_params2);
    r_Constant("fakescope_params3", &binder_fakescope_params3);

    r_Constant("sky_color", &binder_sky_color);

    r_Constant("ssfx_wpn_dof_1", &ssfx_wpn_dof_1);
    r_Constant("ssfx_wpn_dof_2", &ssfx_wpn_dof_2);
    r_Constant("ssfx_blood_decals", &ssfx_blood_decals);
    r_Constant("ssfx_hud_drops_1", &ssfx_hud_drops_1);
    r_Constant("ssfx_hud_drops_2", &ssfx_hud_drops_2);
    r_Constant("ssfx_lightsetup_1", &ssfx_lightsetup_1);
    r_Constant("ssfx_is_underground", &ssfx_is_underground);
    r_Constant("ssfx_wetsurfaces_1", &ssfx_wetsurfaces_1);
    r_Constant("ssfx_wetsurfaces_2", &ssfx_wetsurfaces_2);
    r_Constant("ssfx_gloss", &ssfx_gloss);
    r_Constant("ssfx_florafixes_1", &ssfx_florafixes_1);
    r_Constant("ssfx_florafixes_2", &ssfx_florafixes_2);
    r_Constant("ssfx_flora_variation", &ssfx_flora_variation); // NLC
    r_Constant("ssfx_il_combine", &ssfx_il_combine); // NLC
    r_Constant("ssfx_compare", &ssfx_compare); // NLC
    r_Constant("s3ds_pip", &s3ds_pip); // NLC: true PiP lens composite
    r_Constant("s3ds_look", &s3ds_look); // NLC: true PiP lens look ( B3 )
    r_Constant("s3ds_look2", &s3ds_look2);
    r_Constant("s3ds_sun", &s3ds_sun);
    r_Constant("s3ds_look_k", &s3ds_look_k); // NLC: glass character strength
    r_Constant("ssfx_water", &ssfx_water); // NLC
    r_Constant("ssfx_extra", &ssfx_extra); // NLC
    r_Constant("ssfx_clouds", &ssfx_clouds); // NLC
    r_Constant("nlc_cloud_ofs", &nlc_cloud_ofs); // NLC: rain and clouds
    r_Constant("nlc_sun_breaks", &nlc_sun_breaks); // NLC K4
    r_Constant("nlc_wind_int", &nlc_wind_int);
    r_Constant("nlc_wind_scroll", &nlc_wind_scroll); // NLC ( SSS 24 )
    r_Constant("ssfx_timedelta", &ssfx_timedelta);
    r_Constant("m_prev_to_curr", &ssfx_m_prev_to_curr);
    r_Constant("ssfx_terrain_atlas", &ssfx_terrain_atlas);
    r_Constant("nlc_wind_int_old", &nlc_wind_int_old);
    r_Constant("ssfx_torch", &ssfx_torch); // NLC
    r_Constant("nlc_frost_at", &nlc_frost_at);
    r_Constant("nlc_frost_state", &nlc_frost_state);
    r_Constant("nlc_ptcl_env", &nlc_ptcl_env); // NLC .52: particle lighting
    r_Constant("nlc_ptcl_class", &nlc_ptcl_class_default);
    r_Constant("nlc_ptcl_at", &nlc_ptcl_at_default);
    r_Constant("nlc_ptcl_up", &nlc_ptcl_up_default);
    r_Constant("nlc_ptcl_touch", &nlc_ptcl_touch_default);
    r_Constant("nlc_ptcl_out", &nlc_ptcl_out_default);
    r_Constant("nlc_ptcl_out2", &nlc_ptcl_out_default);
    r_Constant("nlc_ptcl_env2", &nlc_ptcl_env2);
    r_Constant("nlc_ptcl_env3", &nlc_ptcl_env3);
    r_Constant("nlc_ptcl_torch0", &nlc_ptcl_torch0);
    r_Constant("nlc_ptcl_torch1", &nlc_ptcl_torch1);
    r_Constant("nlc_ptcl_torch2", &nlc_ptcl_torch2);
    r_Constant("nlc_kisel_glow", &nlc_kisel_glow);
    r_Constant("ssfx_extra2", &ssfx_extra2); // NLC
    r_Constant("ssfx_fog_atmo", &ssfx_fog_atmo); // NLC: fog redesign
    r_Constant("ssfx_fog_gate", &ssfx_fog_gate);
    r_Constant("ssfx_fog_gate2", &ssfx_fog_gate2);
    r_Constant("ssfx_fog_sky", &ssfx_fog_sky);
    r_Constant("ssfx_fog_sky2", &ssfx_fog_sky2);
    r_Constant("ssfx_fog_map", &ssfx_fog_map); // .201
    r_Constant("ssfx_fog_map_xf", &ssfx_fog_map_xf);
    r_Constant("ssfx_look", &ssfx_look); // NLC
    r_Constant("ssfx_color_balance", &ssfx_color_balance); // NLC
    r_Constant("ssfx_steps", &ssfx_steps); // NLC
    r_Constant("ssfx_impacts", &ssfx_impacts); // NLC .216
    r_Constant("ssfx_rain_slant", &ssfx_rain_slant); // NLC .217
    r_Constant("ssfx_impacts_p", &ssfx_impacts_p);
    r_Constant("ssfx_impacts_n", &ssfx_impacts_n);
    r_Constant("ssfx_puddle_ripples", &ssfx_puddle_ripples);

    r_Constant("wind_params", &binder_wind_params);
    r_Constant("wind_params_old", &binder_wind_params_old);

    r_Constant("ssfx_wind_anim", &ssfx_wind_anim);
    r_Constant("ssfx_wind_anim_old", &ssfx_wind_anim_old);

    r_Constant("ssfx_wsetup_grass", &ssfx_wind_grass);
    r_Constant("ssfx_wsetup_trees", &ssfx_wind_trees);
    r_Constant("ssfx_lut", &ssfx_lut);
    r_Constant("ssfx_shadow_bias", &ssfx_shadow_bias);

    r_Constant("ssfx_bloom_1", &ssfx_bloom_1);
    r_Constant("ssfx_bloom_2", &ssfx_bloom_2);

    r_Constant("ssfx_pom", &ssfx_pom);
    r_Constant("ssfx_terrain_pom", &ssfx_terrain_pom);
    r_Constant("ssfx_terrain_offset", &ssfx_terrain_offset);

    r_Constant("pnv_param_1", &pnv_param_1);
    r_Constant("pnv_param_2", &pnv_param_2);
    r_Constant("pnv_param_3", &pnv_param_3);
    r_Constant("pnv_param_4", &pnv_param_4);

    // Image corrections
    r_Constant("pp_img_corrections", &pp_image_corrections);
    r_Constant("pp_img_cg", &pp_color_grading);

    r_Constant("m_cam_inertia_smooth", &binder_cam_inertia_smooth); // yohji - smooth camera inertia
    r_Constant("m_taa_jitter", &binder_taa_jitter);

    r_Constant("parallax", &binder_parallax);
    r_Constant("sun_shafts_intensity", &binder_sun_shafts_intensity);

    r_Constant("pos_decompression_params", &binder_pos_decompress_params);
    r_Constant("pos_decompression_params2", &binder_pos_decompress_params2);
    r_Constant("ui3d_mode", &binder_ui3d_mode);
    r_Constant("ui3d_proj", &binder_ui3d_proj);
    r_Constant("ui3d_ground", &binder_ui3d_ground);
    r_Constant("ui3d_outline", &binder_ui3d_outline);
    r_Constant("ui3d_outline_params", &binder_ui3d_outline_params);

    r_Constant("dev_mProject", &binder_mProject);

    // system.ltx common
    for (const auto& [name, s] : DEV->v_constant_setup)
        r_Constant(name.c_str(), s);

    // capture constants !!!

    r_Constant("L_hotness", &binder_heatvision_hotness);
    r_Constant("triLOD", &binder_lod);

    // hemi cube
    r_Constant("hemi_cube_pos_faces", &binder_hemi_cube_pos_faces);
    r_Constant("hemi_cube_neg_faces", &binder_hemi_cube_neg_faces);
    r_Constant("L_material", &binder_material);
    r_Constant("dt_params", &binder_scale);

    // matrices
    r_Constant("m_W", &binder_w);
    r_Constant("m_invW", &binder_invw);
    r_Constant("m_V", &binder_v);
    r_Constant("m_inv_V", &binder_inv_v);
    r_Constant("m_P", &binder_p);
    r_Constant("m_WV", &binder_wv);
    r_Constant("m_VP", &binder_vp);
    r_Constant("m_WVP", &binder_wvp);

    r_Constant("m_W_old", &binder_w_old);
    r_Constant("m_V_old", &binder_v_old);
    r_Constant("m_P_old", &binder_p_old);
    r_Constant("m_WV_old", &binder_wv_old);
    r_Constant("m_VP_old", &binder_vp_old);
    r_Constant("m_WVP_old", &binder_wvp_old);

    r_Constant("ogse_c_artefacts", &binder_artifacts);
    r_Constant("ogse_c_artefacts2", &binder_artifacts2);
    r_Constant("ogse_c_artefacts3", &binder_artifacts3);
    r_Constant("ogse_c_anomalys", &binder_anomalys);
    r_Constant("ogse_c_anomalys2", &binder_anomalys2);
    r_Constant("ogse_c_anomalys3", &binder_anomalys3);
    r_Constant("ogse_c_detector", &binder_detector);
}
