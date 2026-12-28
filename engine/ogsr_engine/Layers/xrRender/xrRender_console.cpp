#include "stdafx.h"

#include "xrRender_console.h"
#include "../../xr_3da/nlc_tendrils.h" // NLC
#include "Debug/nlcCost.h" // NLC
#include "../../xr_3da/nlc_lens.h" // NLC
#include "dxRenderDeviceRender.h"
#include <..\NVIDIA_DLSS\DLSS\include\nvsdk_ngx.h>

u32 r2_SmapCascade0Size{2048}, /*r2_SmapCascade1Size{1536},*/ r2_SmapCascade2Size{1024};
constexpr xr_token CascadesSmapSizeToken[]{// {"512x512", 512},
                                      {"1024x1024", 1024},
                                      {"1536x1536", 1536},
                                      {"2048x2048", 2048},
                                      {"2560x2560", 2560},
                                      {"3072x3072", 3072},
                                      {"4096x4096", 4096},
                                      //{"6144x6144", 6144},
                                      //{"8192x8192", 8192},
                                      {}};

u32 r2_SmapLightsSize = 2560;
constexpr xr_token LightsSmapSizeToken[]{//{"1536x1536", 1536},
                                        {"2048x2048", 2048},
                                        {"2560x2560", 2560},
                                        {"3072x3072", 3072},
                                        //{"4096x4096", 4096},
                                        //{"6144x6144", 6144},
                                        //{"8192x8192", 8192},
                                        {}};

u32 r2_SmapRainSize = 1024;
constexpr xr_token RainSmapSizeToken[]{{"512x512", 512},
                                      {"1024x1024", 1024},
                                      {"1536x1536", 1536},
                                      {"2048x2048", 2048},
                                      {}};

u32 ps_r_pp_aa_mode = DLSS;
constexpr xr_token pp_aa_mode_token[] = {
    {"st_opt_off", NO_AA},
    {"st_opt_dlss", DLSS},
    {"st_opt_fsr3", FSR3},
    {"st_opt_taa", TAA},
    {"st_opt_smaa", SMAA},

    {nullptr, 0},
};

u32 ps_r_dlss_preset = NVSDK_NGX_DLSS_Hint_Render_Preset_Default;
u32 ps_r_3dss_dlss_preset = NVSDK_NGX_DLSS_Hint_Render_Preset_K; // NLC: DLSS model for the 3D scope lens crop
constexpr xr_token dlss_mode_token[]{
    {"st_opt_dlss_default", NVSDK_NGX_DLSS_Hint_Render_Preset_Default}, // default behavior, may or may not change after OTA
    {"st_opt_dlss_f", NVSDK_NGX_DLSS_Hint_Render_Preset_F}, // CNN
    {"st_opt_dlss_j", NVSDK_NGX_DLSS_Hint_Render_Preset_J}, // Transformer
    {"st_opt_dlss_k", NVSDK_NGX_DLSS_Hint_Render_Preset_K}, // Transformer
    {"st_opt_dlss_l", NVSDK_NGX_DLSS_Hint_Render_Preset_L}, // Transformer
    {"st_opt_dlss_m", NVSDK_NGX_DLSS_Hint_Render_Preset_M}, // Transformer
    {},
};

u32 ps_r_dlss_quality = DLSS_QUALITY_DLAA;
constexpr xr_token dlss_quality_token[]{
    {"st_opt_dlaa", DLSS_QUALITY_DLAA},
    {"st_opt_dlss_quality", DLSS_QUALITY_QUALITY},
    {"st_opt_dlss_balanced", DLSS_QUALITY_BALANCED},
    {"st_opt_dlss_performance", DLSS_QUALITY_PERFORMANCE},
    {"st_opt_dlss_ultra_performance", DLSS_QUALITY_ULTRA_PERFORMANCE},
    {},
};

u32 ps_r_fsr3_quality = FSR3_QUALITY_NATIVE_AA;
constexpr xr_token fsr3_quality_token[]{
    {"st_opt_fsr3_native_aa", FSR3_QUALITY_NATIVE_AA},
    {"st_opt_fsr3_quality", FSR3_QUALITY_QUALITY},
    {"st_opt_fsr3_balanced", FSR3_QUALITY_BALANCED},
    {"st_opt_fsr3_performance", FSR3_QUALITY_PERFORMANCE},
    {"st_opt_fsr3_ultra_performance", FSR3_QUALITY_ULTRA_PERFORMANCE},
    {},
};

float ps_r_dlss_3dss_scale_factor{1.0f};
float ps_r_3dss_sharpen{0.3f}; // NLC: CAS sharpening of the 3D scope lens image
int ps_r_3dss_crop_debug{}; // NLC: 1 = log the scope crop per ADS, 2 = also force no crop

// NLC: true PiP scope view ( docs/SCOPE_TRUE_PIP_DESIGN.md, r4_scope_pip.cpp )
u32 ps_r_3dss_pip{1}; // 0 = lens magnifies the frame ( SCOPE_PIP_DESIGN ), 1 = second view rendered for the lens ( default since B2.9 )
constexpr xr_token pip_mode_token[]{{"st_opt_3dss_pip_frame", 0}, {"st_opt_3dss_pip_view", 1}, {}};
float ps_r_3dss_pip_res{1.f}; // share of the lens size on screen
float ps_r_3dss_pip_ss{1.f}; // supersample of the scope image ( .224 test: 1.0 default; 1.5 cost 15 FPS more for small gain )
float ps_r_3dss_pip_margin{1.2f}; // image extent around the lens disc ( sway and recoil move the lens over it )
float ps_r_3dss_pip_lod{1.f}; // 1 = LOD and small-object cull at the scope's own FOV, 0 = as the main view
int ps_r_3dss_pip_debug{}; // 1 = log size / lens changes, 2 = also per-second timings
bool ps_r_3dss_pip_pass{}; // set while a scope-view pass records ( not a console variable )
Fvector4 ps_r_3dss_pip_params{}; // s3ds_pip binder: x active, y image half-extent E, z display aspect W/H, w 1 / image size
int ps_r_3dss_pip_ao{1}; // B2.4: ambient occlusion in the scope view ( needs the SSS AO pass )
int ps_r_3dss_pip_volumetric{}; // B2.5: volumetric sun / lamp beams in the scope view ( decision 12.4: off )
BOOL ps_r_3dss_pip_ssr{TRUE}; // wet-surface reflections ( SSS SSR pass ) in the scope view ( menu check box )
bool ps_r_3dss_pip_ao_live{}; // the scope AO of this frame exists ( ssfx_compare.y; not a console variable )
// B3 lens look ( 3dss_reticle.ps, s3ds_look ): x edge softness, y distortion ( > 0 pincushion, < 0 barrel ), z glass
// transmission, w sun glare
Fvector4 ps_r_3dss_pip_look{0.5f, 0.2f, 0.93f, 1.f}; // .222 test: 0.2 pincushion accepted as default
// B3 ( s3ds_look2 ): x eye-box tunnelling, y glass tint, z chromatic aberration, w warp at the rim
Fvector4 ps_r_3dss_pip_look2{1.f, 1.f, 1.f, 0.f}; // rim warp off by default ( .222 test: not visible at 0.5 then; stronger since )
float ps_r_3dss_pip_look_scale{1.f}; // menu "Glass character": 0 clean glass, 1 the optic's profile, 2 exaggerated
Fvector4 ps_r_3dss_pip_sun{}; // s3ds_sun binder: xy sun in the scope image ( tc ), z glare amount, w -

u32 ps_r_sunshafts_mode = SS_SS_OGSE;
constexpr xr_token sunshafts_mode_token[]{{"st_opt_off", SS_OFF},
                                          {"volumetric", SS_VOLUMETRIC},
                                          {"ss_ogse", SS_SS_OGSE},
                                          {"ss_manowar", SS_SS_MANOWAR},
                                          {"combined_ogse", SS_COMBINED_OGSE},
                                          {"combined_manowar", SS_COMBINED_MANOWAR},
                                          {}};

// Sunshafts
u32 ps_r_sun_shafts = 3;

float ps_r_ss_sunshafts_length = 0.9f; // 1.0f;
float ps_r_ss_sunshafts_radius = 2.f; // 1.0f;
float ps_r_prop_ss_radius = 2.0f;
float ps_r_prop_ss_blend = 0.01f;
float ps_r_prop_ss_sample_step_phase0 = 0.09f;
float ps_r_prop_ss_sample_step_phase1 = 0.07f;

float ps_r_alphatest_threshold{200.f / 255.f};

u32 ps_preset = 2;
constexpr xr_token qpreset_token[] = {{"Minimum", 0}, {"Low", 1}, {"Default", 2}, {"High", 3}, {"Extreme", 4}, {nullptr, 0}};

u32 ps_r_ao_mode = AO_MODE_SSDO;
constexpr xr_token ao_mode_token[] = {{"st_gtao", AO_MODE_GTAO}, {"st_ssdo", AO_MODE_SSDO}, {"st_ssfx_ao", AO_MODE_SSFX}, {nullptr, 0}};

// NLC: SSS 23 temporal passes
float ps_ssfx_flora_variation{1.0f};
int ps_ssfx_ao_res{1};
float ps_ssfx_ao_intensity{1.0f};
float ps_ssfx_ao_radius{2.5f};
int ps_ssfx_il_res{6};
int ps_ssfx_il_quality{3};
float ps_ssfx_il_intensity{1.0f};
float ps_ssfx_il_flashlight{1.0f}; // NLC: indirect light multiplier of the player's torch only
float ps_ssfx_il_local{1.0f}; // NLC: additive bounce of point / spot lights and emissive surfaces ( anomalies, lamps, fires )
float ps_ssfx_il_distance{150.f}; // NLC: IL fade-out distance, m
float ps_ssfx_il_lights{1.0f}; // NLC .207: analytic bounce of known lights ( off-screen sources ), 0 = off
int ps_ssfx_il_lights_debug{}; // NLC .207, session: 1 = analytic only, 2 = screen-space only
int ps_ssfx_il_lights_info{}; // NLC .207: set by ssfx_il_lights_info, the light pick logs once and clears it
float ps_ssfx_il_lights_reach{1.f}; // NLC .208, session: x the known-light fill reach
float ps_ssfx_il_lights_thick{0.6f}; // NLC .208, session: occluder thickness, x the ray length ( 0.75 - 3 m )
float ps_ssfx_il_lights_floor{0.25f}; // NLC .208, session: fill kept on up-facing surfaces
int ps_ssfx_sss_quality{2};
int ps_ssfx_sss_lights{1};
float ps_ssfx_sss_length{1.0f};
int ps_ssfx_compare{};

// NLC: SSS 23 Build B ( water, fog scattering, volumetric resolution, foliage, glass, SSR )
BOOL ps_ssfx_water_enable{TRUE};
BOOL ps_ssfx_rain_beams{TRUE}; // NLC .85: rain refracts the current HDR scene + volumetric light ( game restart )
int ps_ssfx_water_res{2};
int ps_ssfx_water_quality{2};
int ps_ssfx_water_parallax{2};
float ps_ssfx_water_blur{0.8f};
float ps_ssfx_water_reflection{1.0f};
float ps_ssfx_fog_scattering{0.5f};
int ps_ssfx_volumetric_res{2};
float ps_ssfx_tree_variation{1.0f};
BOOL ps_ssfx_foliage_mask{FALSE};
BOOL ps_ssfx_glass_enable{TRUE};
BOOL ps_ssfx_ssr_enable{TRUE};
float ps_ssfx_ssr_dry{0.0f};
float ps_ssfx_ssr_blur{0.5f};
// NLC .209
float ps_ssfx_ssr_forward{1.0f};
int ps_ssfx_ssr_terrain{1};
int ps_ssfx_ssr_quality{2};
int ps_ssfx_ao_radius_fix{2}; // NLC ( SSS 24 ): 2 = SSS 24 occlusion term on the .209 placement
float ps_ssfx_ao_flora{1.0f};
// NLC ( SSS 24, docs/SSS24_UPGRADE_DESIGN.md 8.1 ): every change behind a switch for the A/B test round
int ps_ssfx_sss_v24{1}; // contact-shadow ray: 1 = SSS 24 per-material ray, 0 = the SSS 22 ray, live
int ps_ssfx_sss_lights_all{0}; // lamp contact shadows on every lit surface ( High+ ), live
int ps_ssfx_docc_v24{1}; // SSS 24 plane disocclusion test in AO / SSS / light SSS, live
int ps_ssfx_rain_ripples_sim{1}; // SSS 24 rain ripple simulation ( 0 = ring atlas ), live
Fvector ps_ssfx_cascades_delay{1.f, 1.f, 1.f}; // sun cascades near / mid / far: render every n frames ( 1 = every frame ), live
int ps_r__trees_branches_cull_none{0}; // tree branches drawn two-sided ( SSS 24 ), shader restart
float ps_r__detail_lod_distance{0.f}; // grass beyond this distance ( m ) uses the LOD vertex shader, 0 = off, live
float ps_r__detail_lod_layers{0.f}; // grass thinning: blade layers kept along the view ray beyond 15 m, 0 = off, live ( slot refresh )
int ps_r__detail_mt_decompress{1}; // NLC (Quark port): a grass backlog over 32 slots is decompressed on all cores at once ( DetailManager_CACHE.cpp )
int ps_r2_terrain_z_prepass{0}; // NLC (Quark port): terrain depth-only pre-pass, colour pass ZFUNC EQUAL right after it ( Blender_BmmD.cpp ), shader compile. Off by default: +0.45 ms in A/B ( docs/QUARK_PERF_PORT_DESIGN.md 5.5 )

// NLC: SSS 23 Build C
float ps_ssfx_wind_gusts{0.5f};
float ps_ssfx_bloom_hud{0.5f};
float ps_ssfx_fog_sun{0.5f};
float ps_ssfx_spec_occlusion{1.0f};
int ps_ssfx_ssr_res{1};
float ps_ssfx_cloud_shadows{0.7f}; // NLC .237: 1 -> 0.7 ( closer to the thin clouds clear weathers show )
int ps_ssfx_debug_clouds{}; // NLC: cloud shadow debug view ( live )
float ps_ssfx_rain_far{1.f}; // NLC D1: distant rain streak layers ( 0 = off, live )
float ps_ssfx_rain_veil{1.f}; // NLC D2: rain veil over the distance ( 0 = off, live )
float ps_ssfx_rain_ground{1.f}; // NLC G3: drop hits on the ground beyond the drops ( 0 = off, live )
float ps_ssfx_ao_direct{0.3f}; // NLC .84: AO on the direct light
u32 ps_ssfx_look{1}; // NLC .85: look preset ( img_corrections.h ), default NLC
int ps_ssfx_settings_version{}; // NLC .89: one-time migration of changed defaults ( CRender::create )
float ps_ssfx_contrast{1.f}, ps_ssfx_color_r{1.f}, ps_ssfx_color_g{1.f}, ps_ssfx_color_b{1.f};
constexpr xr_token ssfx_look_token[] = {{"st_ssfx_look_neutral", 0}, {"st_ssfx_look_nlc", 1}, {"st_ssfx_look_cold", 2}, {"st_ssfx_look_classic", 3}, {nullptr, 0}};
float ps_ssfx_ground_mist{0.5f}; // NLC .84: ground mist ( from 0: game restart )
float ps_ssfx_step_ripples{1.0f};
float ps_ssfx_impact_ripples{1.f}; // NLC .216: rings from impacts in puddles / water ( 0 = off )
float ps_ssfx_impact_splash{1.f}; // NLC .216: splashes on impacts in puddles ( 0 = off )
Fvector4 ps_ssfx_puddle_ripples{}; // NLC .216 A/B ( 1 = old ): x level-wide ripple UVs, y rain ring density, z rain pass rings on terrain, w no wind streaks
BOOL ps_ssfx_spec_aa{TRUE};
BOOL ps_ssfx_mblur_objects{FALSE};

// NLC: fog redesign ( docs/FOG_DESIGN.md ), live uniforms; the new fog needs ssfx_height_fog ( SSFX_FOG )
int ps_ssfx_fog_mode{1}; // 0 = the fog before the redesign
int ps_ssfx_fog_split{}; // session: left half old fog, right half new fog
int ps_ssfx_fog_debug{}; // session: 1 amount, 2 sky access, 3 height bands, 4 fog colour, 5 sky lookup
float ps_ssfx_fog_sky{0.6f}; // fog colour towards the sky near the horizon ( x weather fog_sky_blend )
float ps_ssfx_fog_gate{1.f}; // sky-access gate strength
int ps_ssfx_fog_interior{1}; // 0 no fog indoors, 1 dark residual fog
float ps_ssfx_fog_interior_density{0.8f}; // .205: 0.5 -> 0.8 ( user test 2026-11-14 )
float ps_ssfx_fog_interior_dim{0.4f}; // .205: 0.2 -> 0.4
float ps_ssfx_fog_hemi_lo{0.10f}, ps_ssfx_fog_hemi_hi{0.35f};
int ps_ssfx_fog_gate_mode{2}; // 0 off, 1 camera rays + surface hemi, 2 view ray through the rain depth map
// NLC: anomaly haze ( docs/ANOMALY_HAZE_DESIGN.md ); ssfx_haze / ssfx_haze_particles live in xr_3da ( Environment.h )
// NLC .52: particle lighting ( docs/PARTICLE_LIGHTING_DESIGN.md A5 )
float ps_ssfx_ptcl_env{1.f}; // saved: strength x the config's, 0 = particles as authored
float ps_ssfx_ptcl_floor{-1.f}; // session: night floor, < 0 = config
float ps_ssfx_ptcl_curve{-1.f}; // session: exponent on the weather light, <= 0 = config
float ps_ssfx_ptcl_torch{-1.f}; // session: torch on lit particles, < 0 = config
int ps_ssfx_ptcl_fog_fix{-1}; // session: fog for ADD / MUL, -1 = config
int ps_ssfx_ptcl_debug{}; // session: 1 class colours, 2 light factor
float ps_ssfx_haze_density{1.f}; // global density multiplier
float ps_r3_rain_wind_slant{1.f}; // NLC .212: the rain's lean for the cover tests ( 0 = straight down, 1 = as the drops, capped 30 deg ): .217 mode 0 the upwind test, mode 1 the map
int ps_r3_rain_map_trees{}; // NLC .215: tree trunks in the rain depth map ( 0 = left out: no rain shadow of trees )
float ps_r3_rain_map_radius{100.f}; // NLC .211: rain depth map radius in metres ( 0 = the old frustum fit, ~1 m texels )
// NLC .70: new names for ssfx_haze_dist ( 60 ) and ssfx_haze_max ( 12 ): user.ltx had the old values stored
float ps_ssfx_haze_range{110.f}; // m from the volume edge, faded over the last 40 %
int ps_ssfx_haze_limit{24}; // volumes kept, the nearest in all directions
int ps_ssfx_haze_samples{8}; // samples per volume ray ( fewer for volumes that are small on the screen )
int ps_ssfx_haze_split{}; // session: no haze on the left half ( ssfx_fog_split also )
int ps_ssfx_haze_order{1}; // session: 0 before forward rendering, 1 after
int ps_ssfx_haze_debug{}; // session: 1 scissor rects, 2 optical depth, 3 flat shapes, 4 zone light term only
Fvector4 ps_ssfx_haze_light{1.f, 1.f, 1.f, 1.f}; // x ambient, y sun, z zone light, w emissive
u32 ps_ssfx_haze_stat_drawn{}; // last frame
float ps_ssfx_haze_stat_cover{}; // last frame, share of the screen covered by scissor rects ( sum )
Fmatrix ps_ssfx_fog_map_xform{Fidentity}; // world -> rain map ( uv, depth ), render_rain::nlc_fog_map_export
Fvector4 ps_ssfx_fog_map_params{}; // x: map valid this frame, y: depth per metre
Fvector4 ps_ssfx_rain_slant{}; // NLC .217: xz upwind offset per metre of cover height ( tan of the rain's lean ), w: valid
int ps_r3_rain_slant_mode{}; // NLC .217: 0 = straight-down map + upwind test ( slant only adds wetness ), 1 = slanted map ( .212 )

u32 ps_r_ao_quality = 0;
constexpr xr_token qssao_token[] = {{"st_opt_off", 0},
                                    {"st_opt_low", 1},
                                    {"st_opt_medium", 2},
                                    {"st_opt_high", 3},
                                    {nullptr, 0}};

u32 ps_r_sun_quality = 0;
constexpr xr_token qsun_quality_token[] = {{"st_opt_low", 0},
                                           {"st_opt_medium", 1},
                                           {"st_opt_high", 2},
                                           {"st_opt_ultra", 3},
                                           {"st_opt_extreme", 4},
                                           {nullptr, 0}};

int ps_r_benders_map_debug{};

// Common
extern int psSkeletonUpdate;
extern float r__dtex_range;

Fvector3 ps_r_taa_jitter{};
Fvector2 ps_r_taa_jitter_full{};
float ps_r_cas{0.5};

int ps_r__LightSleepFrames = 100;

float ps_r__WallmarkTTL = 60.f;
float ps_r__WallmarkSHIFT = 0.0001f;
float ps_r__WallmarkSHIFT_V = 0.0001f;

float ps_r__GLOD_ssa_start = 256.f;
float ps_r__GLOD_ssa_end = 64.f;

float ps_r__LOD = 1.0f;
float ps_r__LOD_k = 1.f;

float ps_r__ssaDISCARD = 3.5f; // RO

int ps_r__tf_Anisotropic{16}, ps_r__tf_Anisotropic_SMAP{1};
float ps_r__tf_Mipbias{-0.5f}, ps_r__tf_Mipbias_SMAP{};

// R2
float ps_r2_ssaLOD_A = 64.f;
float ps_r2_ssaLOD_B = 48.f;

// crookr
int scope_fake_enabled = 0;

float scope_fake_power = 0.66f;
float scope_fake_radius = 0;
float scope_fake_interp = 0.15f;

Fvector4 ps_scope1_params = Fvector4().set(0.2f, 1.f, 1.f, 0.0f); // inner blur, outer blur, brightness, ___
Fvector4 ps_scope2_params = Fvector4().set(0.0066f, 0.66f, 0.25f, 0.25f); // chroma abber, fog attack(aim), fog attack(move), fog max travel
Fvector4 ps_scope3_params = Fvector4().set(1.25f, 4.f, 0.0f, 0.0f); // relative fog radius, fog sharpness, ___, ___

// R2-specific
Flags64 ps_r2_ls_flags = {
    R2FLAG_SUN |
    R3FLAG_DYN_WET_SURF |
    R3FLAG_VOLUMETRIC_SMOKE |
    R2FLAG_DETAIL_BUMP | 
    R2FLAG_SSFX_HEIGHT_FOG |
    R2FLAG_SSFX_BLOOM |
    R2FLAG_STEEP_PARALLAX | 
    R2FLAG_TONEMAP | 
//    R2FLAG_VOLUMETRIC_LIGHTS |
//    R2FLAG_VOLUMETRIC_LIGHTS_BLUR |
    R2FLAG_EXP_MT_RAIN |
    R2FLAG_EXP_MT_RAIN_DRAW |
    R2FLAG_EXP_MT_SUN |
    R2FLAG_EXP_MT_SUN_DRAW |
    R2FLAG_EXP_MT_PARTICLES |
    R2FLAG_EXP_MT_LIGHTS |
    R2FLAG_EXP_MT_BONES
    // | R2FLAG_LIGHT_NO_DIST_SHADOWS //SIMP: по дефолту пусть будет выключено, чтоб волюметрики не вырубались с расстоянием
    | //R2FLAGEXT_ENABLE_TESSELLATION | 
//    R2FLAGEXT_RAIN_DROPS | 
//    R2FLAGEXT_RAIN_DROPS_CONTROL | 
//    R2FLAGEXT_MASK | 
//    R2FLAGEXT_MASK_CONTROL | 
    R2FLAGEXT_MT_TEXLOAD  |
    R2FLAGEXT_SSLR |
    R2FLAGEXT_SHADER_CACHE |
    R2FLAGEXT_SSFX_INTER_GRASS |
    R2FLAGEXT_SSFX_INTER_BRANCHES |
    R2FLAGEXT_FONT_SHADOWS
//    | R2FLAGEXT_SSFX_SHADOWS
//    | R2FLAGEXT_SSFX_SSS
//    | R2FLAGEXT_SMAP_LOW_LOD
    | R2FLAGEXT_DISABLE_SMAPVIS
    | R2FLAG_SMAP_2SIDE
    | R2FLAGEXT_USE_ACES
    | R2FLAGEXT_LENS_FLARE
    | R2FLAG_EXP_MT_LODS
};

BOOL ps_no_scale_on_fade = 0; // Alundaio

float ps_r2_df_parallax_h = 0.02f;
float ps_r2_df_parallax_range = 60.f;
float ps_r2_tonemap_middlegray = 1.f; // r2-only
float ps_r2_tonemap_adaptation = 1.f; // r2-only
float ps_r2_tonemap_low_lum = 0.0001f; // r2-only
float ps_r2_tonemap_amount = 0.7f; // r2-only
float ps_r2_ls_bloom_speed = 100.f; // r2-only
float ps_r2_ls_bloom_threshold = .00001f; // r2-only
float ps_r2_mblur = .0f; // .5f
float ps_r2_ls_depth_scale = 1.00001f; // 1.00001f
float ps_r2_ls_depth_bias = -0.00005f; // SSS19 Edited //-0.0003f; // -0.0001f
float ps_r2_ls_slope_bias = 2.f; // local light shadow maps: SlopeScaledDepthBias of the caster pass, 0 = off
float ps_r2_ls_slope_bias_clamp = 0.001f; // local light shadow maps: DepthBiasClamp (post-projection depth), 0 = no clamp
float ps_r2_ls_squality = 1.0f; // 1.00f
float ps_r2_sun_tsm_bias = -0.01f; //

float ps_r2_sun_depth_far_scale = 1.00000f; // 1.00001f
float ps_r2_sun_depth_near_scale = 1.0000f; // 1.00001f
float ps_r2_sun_lumscale = 1.0f; // 1.0f
float ps_r2_sun_lumscale_hemi = 1.0f; // 1.0f
float ps_r2_sun_lumscale_amb = 1.0f;
float min_lumscale_amb = 0.001f;

float ps_r2_dhemi_sky_scale = 0.08f; // 1.5f
float ps_r2_dhemi_light_scale = 0.2f;
float ps_r2_dhemi_light_flow = 0.1f;

int ps_r2_dhemi_count = 5; // 5

float ps_lens_flare_sun_blend{};

// 3D models in UI (r4_ui_models.cpp): supersampling and the light rig. Directions are in the tile camera's view space (x right, y up, z into the
// screen) and point where the light travels; colours are linear, the result goes through exposure and a filmic curve
int ps_r_ui3d_ssaa = 2;
int ps_r_ui3d_ssaa_small = 4; // tiles up to 256 px
Fvector3 ps_r_ui3d_key_dir{0.45f, -0.55f, 0.70f};
Fvector3 ps_r_ui3d_key_color{2.6f, 2.5f, 2.4f};
Fvector3 ps_r_ui3d_fill_dir{-0.75f, 0.10f, 0.65f};
Fvector3 ps_r_ui3d_fill_color{0.55f, 0.6f, 0.7f};
Fvector3 ps_r_ui3d_ambient{0.45f, 0.45f, 0.48f};
float ps_r_ui3d_exposure = 1.f;
float ps_r_ui3d_mipbias = -0.5f; // texture mip LOD bias in the tiles

float ps_r2_lt_smooth = 1.f;
float ps_r2_slight_fade = 1.0f;

Fvector4 ps_ssfx_lut{}; // x - интенсивность, y - номер эффекта

int r_lights_smap_min{256}; // NLC: upstream 128 (its "high" preset) // Minimum shadow map resolution. When lights are away from the player the resolution of shadows drop to improve performance ( at the cost of image quality )
int r_lights_smap_max{1536}; // NLC: upstream 1280 (its "high" preset) // Maximum shadow map resolution. When lights are closer, the resolution increases to improve the image quality of shadows ( at the cost of performance )

Fvector3 ps_ssfx_shadow_bias{0.4f, 0.03f, 0.0f};

int ps_ssfx_bloom_use_presets = 0;
Fvector4 ps_ssfx_bloom_1 = {4.f, 4.f, 0.f, 0.5f}; // Threshold, Exposure, -, Sky
Fvector4 ps_ssfx_bloom_2 = {1.7f, 0.7f, 0.5f, 0.5f}; // Blur Radius, Vibrance, Lens, Dirt

BOOL ps_ssfx_pom_refine{FALSE}, ps_ssfx_terrain_pom_refine{FALSE};
Fvector4 ps_ssfx_pom = {16, 12, 0.035f, 0.4f}; // Samples , Range, Height, AO
Fvector4 ps_ssfx_terrain_pom{12, 20, 0.04f, 1.0f}; // Samples, Range, Height, Water Limit
Fvector4 ps_ssfx_terrain_offset{};
Fvector4 ps_ssfx_ssr_1{1.f, 0.f, 0.f, 0.f}, ps_ssfx_ssr_2{1.f, 1.f, 0.2f, 0.015f};

// Screen Space Shaders Stuff
Fvector4 ps_ssfx_wind_grass{9.5f, 1.4f, 1.5f, 0.4f}; // Anim Speed, Turbulence, Push, Wave
Fvector4 ps_ssfx_wind_trees{11.0f, 0.15f, 0.5f, 0.1f}; // Branches Speed, Trunk Speed, Bending, Min Wind Speed

Fvector4 ps_ssfx_florafixes_1{0.1f, 0.2f, 0.2f, 0.3f}; // Specular value when the grass is dry, Specular value when the grass is wet, Specular when trees and bushes are dry, Specular when trees and bushes are wet
Fvector4 ps_ssfx_florafixes_2{2.0f, 1.0f, 0.0f, 0.0f}; // x = foliage translucency strength ( NLC common_brdf.h SSS(): x 0.1 = peak glow in albedo ), y = unused since NLC 2026-12-16 ( was the sun tint )

int ps_ssfx_is_underground{};

int ps_ssfx_gloss_method{1};
Fvector3 ps_ssfx_gloss_minmax{0.6f, 0.9f, 0.0f}; // Minimum value of gloss, Maximum value of gloss, Extra gloss to the weapons HUD elements when raining
Fvector4 ps_ssfx_lightsetup_1{0.35f, 0.5f, 1.0f, 1.0f}; // intensity of specular lighting, Porcentage of the specular color. ( 0 = 0% | 1 = 100% ), Automatic adjustment of gloss based on wetness (0 or 1), Value to control the maximum value of gloss when full wetness is reached. ( 0 = 0% | 1 = 100% )
float ps_ssfx_gloss_factor{}; //Управляется из IGame_Persistent::UpdateRainGloss()

Fvector4 ps_ssfx_wetsurfaces_1_cfg{1.5f, 1.4f, 0.7f, 1.25f}; //ripples_size, ripples_speed, ripples_min_speed, ripples_intensity
// waterfall_size, waterfall_speed, waterfall_min_speed, waterfall_intensity. NLC .210: intensity 0.7 -> 1.0 ( running water
// was hardly visible head-on )
Fvector4 ps_ssfx_wetsurfaces_2_cfg{1.2f, 1.5f, 0.2f, 1.0f};
Fvector4 ps_ssfx_wetsurfaces_1{}, ps_ssfx_wetsurfaces_2{}; // Управляется из IGame_Persistent::UpdateRainGloss()

Fvector4 ps_ssfx_hud_drops_1_cfg{3.0f, 1.f, 1.f, 50.f}; // Quantity of drops, Refrelction intensity, Refraction intensity, Speed of the drops animation
Fvector4 ps_ssfx_hud_drops_2_cfg{50.f, 50.f, 0.75f, 2.f}; // Drops build up speed, Drying speed, Size of the drops, Raindrops gloss intensity
Fvector4 ps_ssfx_hud_drops_1{}, ps_ssfx_hud_drops_2{}; // Значениями этих векторов управляет IGame_Persistent::UpdateHudRaindrops()

Fvector4 ps_ssfx_blood_decals{0.6f, 0.6f, 0.f, 0.f};

Fvector4 ps_ssfx_rain_1{6.0f, 0.05f, 0.6f, 2.f}; // Len, Width, Speed, Quality ( NLC .213b: width 0.025 -> 0.05 )
Fvector4 ps_ssfx_rain_2{0.8f, 0.2f, 1.0f, 0.5f}; // Alpha, Brigthness, Refraction, Reflection ( NLC .213b: 0.7, 0.1 -> 0.8, 0.2 )
Fvector4 ps_ssfx_rain_3{0.35f, 1.f, 0.0f, 0.0f}; // Alpha, Refraction ( Splashes ) ( NLC .213b: 0.15 -> 0.35 )

Fvector3 ps_ssfx_shadow_cascades{25.f, 60.f, 160.f};
Fvector4 ps_ssfx_grass_shadows = {0.0f, 0.0f, 50.0f, 0.0f}; // X - каскады на которых будут рендериться тени (0 - на первом, 1 - на первом и втором, 2 - на всех трёх), Y - устарело и более не используется, Z - дальность на которой будут рендериться тени от источников света (НЕ СОЛНЦА)
// X - включено ли для актора (0/1), Y - максимальное кол-во обрабатываемых объектов (максимально 64), Z - дальность действия (в distance_to_sqr), W - сила эффекта взрывов (0..1? не понятно зачем но ок)
Fvector4 ps_ssfx_grass_interactive{1.f, static_cast<float>(GRASS_SHADER_DATA_COUNT), 2000.f, 1.0f};
Fvector4 ps_ssfx_int_grass_params_1{1.2f, 1.0f, 1.0f, 25.f}; // NLC: player bend radius 2 -> 1.2 m ( footprint-sized NPC benders )
Fvector4 ps_ssfx_int_grass_params_2{1.0f, 5.0f, 1.0f, 1.0f};

// HOM occlusion test: an object is hidden only if occluders cover the samples all around its screen rect, not just the ones nearest to its edges
int ps_r__hom_conservative{0};

BOOL ps_ssfx_terrain_grass_align{TRUE}; // Grass align
float ps_ssfx_terrain_grass_slope{0.5f}; // Grass slope limit ( NLC .85: 1 -> 0.5, no grass on steep slopes )

float ps_ssfx_wpn_dof_2 = 0.5f;

float ps_r3_dyn_wet_surf_near = 5.f; // 10.0f
float ps_r3_dyn_wet_surf_far = 200.0f; //при 100 при резкой смене погоды видна граница намокшей земли и сухой когда вертишь камеру, но если выставить в районе 300 - намокание может вообще пропасть.

float ps_r2_rain_drops_intensity = 0.00003f;
float ps_r2_rain_drops_speed = 1.25f;

float ps_r2_visor_refl_intensity = 0.39f;
float ps_r2_visor_refl_radius = 0.4f;

int ps_r__detail_radius = 100;

u32 dm_size = 24;
u32 dm_cache1_line = 12; // dm_size*2/dm_cache1_count
u32 dm_cache_line = 49; // dm_size+1+dm_size
u32 dm_cache_size = 2401; // dm_cache_line*dm_cache_line
float dm_fade = 47.5; // float(2*dm_size)-.5f;
u32 dm_current_size = 24;
u32 dm_current_cache1_line = 12; // dm_current_size*2/dm_cache1_count
u32 dm_current_cache_line = 49; // dm_current_size+1+dm_current_size
u32 dm_current_cache_size = 2401; // dm_current_cache_line*dm_current_cache_line
float dm_current_fade = 47.5; // float(2*dm_current_size)-.5f;

float ps_current_detail_density = 0.6;
float ps_current_detail_scale = 1.f;

float ps_r2_gloss_factor = 4.0f;

int ps_pnv_mode = 0;

float ps_pnv_noise = 0.15;
float ps_pnv_scanlines = 0.175;
float ps_pnv_scintillation = 0.999;
float ps_pnv_position = 100.0;
float ps_pnv_radius = 0.5;

float ps_pnv_params_1 = 0; // unused
float ps_pnv_params_2 = 1;
float ps_pnv_params_3 = 0.1f;
float ps_pnv_params_4 = 1;

float ps_pnv_params_1_2 = 2;
float ps_pnv_params_2_2 = 0;
float ps_pnv_params_3_2 = 0;
float ps_pnv_params_4_2 = 1;

float ps_r2_img_exposure = 1.0f; // r2-only
float ps_r2_img_gamma = 1.0f; // r2-only
float ps_r2_img_saturation = 1.0f; // r2-only

Fvector ps_r2_img_cg{0.5f, 0.5f, 0.5f};

float ps_r__opt_dist = 750.f;

#include "../../xr_3da/xr_ioconsole.h"
#include "../../xr_3da/xr_ioc_cmd.h"

float ps_particle_update_coeff{0.3f}, ps_particle_collision_min_dist{EPS_L};

// Geometry optimization from Anomaly
int opt_static_geom = 0;
int opt_shadow_geom = 0;

int r_back_buffer_count{2};

extern int delay_invisible_min, delay_invisible_max;

constexpr xr_token r_lens_flare_mode_token[]{{"old_style_flare", old_style_flare}, {"new_shader_flare", new_shader_flare}, {}};
u32 r_lens_flare_mode{new_shader_flare};

//-----------------------------------------------------------------------
class CCC_detail_radius : public CCC_Integer
{
public:
    void apply()
    {
        dm_current_size = iFloor((float)ps_r__detail_radius / 4) * 2;
        dm_current_cache1_line = dm_current_size * 2 / 4; // assuming cache1_count = 4
        dm_current_cache_line = dm_current_size + 1 + dm_current_size;
        dm_current_cache_size = dm_current_cache_line * dm_current_cache_line;
        dm_current_fade = float(2 * dm_current_size) - .5f;
    }

    CCC_detail_radius(LPCSTR N, int* V, int _min = 0, int _max = 999) : CCC_Integer(N, V, _min, _max){};
    virtual void Execute(LPCSTR args)
    {
        CCC_Integer::Execute(args);
        apply();
    }
    virtual void Status(TStatus& S) { CCC_Integer::Status(S); }
};

class CCC_detail_reset : public CCC_Float
{
public:
    void apply()
    {
        if (RImplementation.Details)
            RImplementation.Details->need_init = true;
    }

    CCC_detail_reset(LPCSTR N, float* V, float _min = 0, float _max = 1) : CCC_Float(N, V, _min, _max){}
    virtual void Execute(LPCSTR args)
    {
        CCC_Float::Execute(args);
        apply();
    }
    virtual void Status(TStatus& S) { CCC_Float::Status(S); }
};

class CCC_ModelPoolStat : public IConsole_Command
{
public:
    CCC_ModelPoolStat(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };
    virtual void Execute(LPCSTR args) { RImplementation.Models->dump(); }
};

class CCC_DlssDllVersion : public IConsole_Command
{
public:
    CCC_DlssDllVersion(LPCSTR N) : IConsole_Command(N)
    {
        bEmptyArgsHandled = TRUE;
        bCanSave = FALSE;
    }

    void Execute(LPCSTR) override {}

    void Status(TStatus& S) override { xr_strcpy(S, ps_r_dlss_dll_version); }
};

class CCC_DlssQuality : public CCC_Token
{
public:
    CCC_DlssQuality(LPCSTR N, u32* V, const xr_token* T) : CCC_Token(N, V, T) {}

    void Execute(LPCSTR args) override
    {
        CCC_Token::Execute(args);
        R_dlss_refresh_available_presets();
    }
};

class CCC_DlssRenderPreset : public CCC_Token
{
public:
    CCC_DlssRenderPreset(LPCSTR N, u32* V, const xr_token* T) : CCC_Token(N, V, T) {}

    bool TokenEnabled(int id) override
    {
        R_dlss_refresh_available_presets();
        return R_dlss_is_preset_available(static_cast<u32>(id));
    }

    void Execute(LPCSTR args) override
    {
        CCC_Token::Execute(args);
        R_dlss_refresh_available_presets();
        if (!R_dlss_is_preset_available(*value))
        {
            Msg("! DLSS preset is not available, falling back to Default");
            *value = NVSDK_NGX_DLSS_Hint_Render_Preset_Default;
        }
    }
};

class CCC_Preset : public CCC_Token
{
public:
    CCC_Preset(LPCSTR N, u32* V, const xr_token* T) : CCC_Token(N, V, T){};

    virtual void Execute(LPCSTR args)
    {
        CCC_Token::Execute(args);
        string_path _cfg;
        string_path cmd;

        switch (*value)
        {
        case 0: xr_strcpy(_cfg, "rspec_minimum.ltx"); break;
        case 1: xr_strcpy(_cfg, "rspec_low.ltx"); break;
        case 2: xr_strcpy(_cfg, "rspec_default.ltx"); break;
        case 3: xr_strcpy(_cfg, "rspec_high.ltx"); break;
        case 4: xr_strcpy(_cfg, "rspec_extreme.ltx"); break;
        }
        FS.update_path(_cfg, fsgame::game_configs, _cfg);
        strconcat(sizeof(cmd), cmd, "cfg_load", " ", _cfg);
        Console->Execute(cmd);
    }
};

class CCC_VideoMemoryStats : public IConsole_Command
{
protected:
public:
    CCC_VideoMemoryStats(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

    virtual void Execute(LPCSTR args)
    {
        Msg("memory usage  mb \t \t video    \t managed      \t system");

        const float vb_video = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_vertex][D3DPOOL_DEFAULT] / 1024 / 1024;
        const float vb_managed = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_vertex][D3DPOOL_MANAGED] / 1024 / 1024;
        const float vb_system = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_vertex][D3DPOOL_SYSTEMMEM] / 1024 / 1024;
        Msg("vertex buffer\t \t %f \t %f \t %f ", vb_video, vb_managed, vb_system);

        const float ib_video = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_index][D3DPOOL_DEFAULT] / 1024 / 1024;
        const float ib_managed = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_index][D3DPOOL_MANAGED] / 1024 / 1024;
        const float ib_system = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_index][D3DPOOL_SYSTEMMEM] / 1024 / 1024;
        Msg("index buffer\t \t %f \t %f \t %f ", ib_video, ib_managed, ib_system);

        const float rt_video = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_rtarget][D3DPOOL_DEFAULT] / 1024 / 1024;
        const float rt_managed = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_rtarget][D3DPOOL_MANAGED] / 1024 / 1024;
        const float rt_system = (float)HW.stats_manager.memory_usage_summary[enum_stats_buffer_type_rtarget][D3DPOOL_SYSTEMMEM] / 1024 / 1024;
        Msg("rtarget\t \t %f \t %f \t %f ", rt_video, rt_managed, rt_system);

        Msg("total\t \t %f \t %f \t %f \n", vb_video + ib_video + rt_video, vb_managed + ib_managed + rt_managed, vb_system + ib_system + rt_system);

        u32 m_base = 0;
        u32 c_base = 0;
        u32 m_lmaps = 0;
        u32 c_lmaps = 0;

        dxRenderDeviceRender::Instance().ResourcesGetMemoryUsage(m_base, c_base, m_lmaps, c_lmaps);
        Msg("textures loaded size %f MB (%f bytes)", (float)(m_base + m_lmaps) / 1024 / 1024, (float)(m_base + m_lmaps));

        HW.DumpVideoMemoryUsage();
    }
};

class CCC_DumpResources : public IConsole_Command
{
public:
    CCC_DumpResources(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };
    virtual void Execute(LPCSTR args)
    {
        RImplementation.Models->dump();
        dxRenderDeviceRender::Instance().Resources->Dump(false);
    }
};

class CCC_SunshaftsIntensity : public CCC_Float
{
public:
    CCC_SunshaftsIntensity(LPCSTR N, float* V, float _min, float _max) : CCC_Float(N, V, _min, _max)
    {
        SetCanSave(false);
    }
};

//	Allow real-time fog config reload
#ifdef DEBUG

#include "../xrRenderDX10/3DFluid/dx103DFluidManager.h"

class CCC_Fog_Reload : public IConsole_Command
{
public:
    CCC_Fog_Reload(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };
    virtual void Execute(LPCSTR args) { FluidManager.UpdateProfiles(); }
};
#endif //	DEBUG

class CCC_Details_Reload : public IConsole_Command
{
public:
    CCC_Details_Reload(const char* N) : IConsole_Command(N) { bEmptyArgsHandled = true; }
    void Execute(const char* args) override
    {
        RImplementation.Details->Unload();
        xr_delete(RImplementation.Details);

        RImplementation.Details = xr_new<CDetailManager>();
        RImplementation.Details->Load();
    }
};

class CCC_PART_Export : public IConsole_Command
{
public:
    CCC_PART_Export(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };

    virtual void Execute(LPCSTR args)
    {
        if (g_pGameLevel)
        {
            Log("Error: Unload level first!");
            return;
        }

        Msg("Exporting particles...");
        RImplementation.PSLibrary.Reload();
        RImplementation.PSLibrary.Save2(0 == xr_strcmp(args, "1"));
        Msg("Exporting particles Done!");
    }
};

class CCC_PART_Import : public IConsole_Command
{
public:
    CCC_PART_Import(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };

    virtual void Execute(LPCSTR args)
    {
        if (g_pGameLevel)
        {
            Log("Error: Unload level first!");
            return;
        }

        Msg("Importing particles...");
        RImplementation.PSLibrary.OnDestroy();
        RImplementation.PSLibrary.Load2();
        RImplementation.PSLibrary.ExportAllAsNew();
        RImplementation.PSLibrary.OnCreate();
        Msg("Importing particles Done!");
    }
};


class CCC_PART_DumpTextures : public IConsole_Command
{
public:
    CCC_PART_DumpTextures(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };

    virtual void Execute(LPCSTR args)
    {
        Msg("Dump particle effects textures...");
        RImplementation.PSLibrary.DumpTextures();
        Msg("Dump particle effects textures Done!");
    }
};

class CCC_Dbg_DumpStaticVisual : public IConsole_Command
{
public:
    CCC_Dbg_DumpStaticVisual(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; };

    virtual void Execute(LPCSTR args)
    {
        if (!g_pGameLevel)
        {
            Log("Error: Load level first!");
            return;
        }

        const float dist = 10;

        const Fvector& pos = Device.vCameraPosition;
        const Fvector& dir = Device.vCameraDirection;

        xr_vector<std::pair<dxRender_Visual*, float>> list;

        for (u32 i = 0; i < RImplementation.getVisualCount();i++)
        {
            IRenderVisual* vis = RImplementation.getVisual(i);
            if (vis)
            {
                if (vis->getType() == MT_NORMAL)
                {
                    Fsphere& sphere = vis->getVisData().sphere;

                    Fvector C = sphere.P;
                    const float distSQ = Device.vCameraPosition.distance_to_sqr(C) + EPS;

                    if (distSQ <= dist * dist) // 10 meters
                    {
                        float dist2 = dist;
                        const Fsphere::ERP_Result result = sphere.intersect(pos, dir, dist2); // вот эта проверка часто косячит для большиъ объектов. надо как то сторону взгаляда по другому отсекать
                        if (result != Fsphere::rpNone)
                        {
                            /*if (b_nearest)
                            {
                                switch (result)
                                {
                                case Fsphere::rpOriginInside: range = dist < range ? dist : range; break;
                                case Fsphere::rpOriginOutside: range = dist; break;
                                }
                                range2 = range * range;
                            }*/

                            dxRender_Visual* dx_vis = smart_cast<dxRender_Visual*>(vis);

                            list.emplace_back(dx_vis, _sqrt(distSQ));

                            //break;
                        }
                    }
                }
            }
        }

        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.second < b.second; });

        for (const auto& pair : list)
        {
            const dxRender_Visual* dx_vis = pair.first;
            const float vis_distance = pair.second;

            Msg("! static visual dist=[%f] [%s]", vis_distance, dx_vis->getDebugInfo().c_str());
        }
    }
};

class CCC_OCC_Enable : public CCC_Bool
{
private:
    BOOL v{TRUE};

public:
    CCC_OCC_Enable(LPCSTR N) : CCC_Bool(N, &v) { };

    virtual void Execute(LPCSTR args)
    {
        CCC_Bool::Execute(args);

        RImplementation.occq_enable(v);
    }
};

// NLC: ssfx_compare is a session-only A/B switch: it is never written to user.ltx, so a forgotten
// comparison cannot hide the SSS 23 passes in later sessions.
// .89: an on / off command ( was CCC_Integer: the Shaders tab checkbox could not switch it )
class CCC_SsfxCompare final : public CCC_Bool
{
public:
    CCC_SsfxCompare(LPCSTR N, BOOL* V) : CCC_Bool(N, V) { SetCanSave(false); }
};

// NLC: master switch for every Shaders tab effect, saved in user.ltx. On: ssfx_compare is set at once ( passes skipped,
// uniforms neutral, no restart ); from the next game start ssfx_features() also compiles every pass out ( no cost ).
// The individual settings are kept, so switching it off restores the player's own values.
class CCC_SsfxEffectsOff final : public CCC_Bool
{
public:
    CCC_SsfxEffectsOff(LPCSTR N, BOOL* V) : CCC_Bool(N, V) {}

    void Execute(LPCSTR args) override
    {
        CCC_Bool::Execute(args);
        ps_ssfx_compare = *value;
    }
};

// NLC: fog redesign ( docs/FOG_DESIGN.md ). Compare and debug switches are session only.
class CCC_SsfxSessionInt final : public CCC_Integer
{
public:
    CCC_SsfxSessionInt(LPCSTR N, int* V, int _min, int _max) : CCC_Integer(N, V, _min, _max) { SetCanSave(false); }
};

// NLC .208: session-only float ( live tuning values that must not stick in user.ltx )
class CCC_SsfxSessionFloat final : public CCC_Float
{
public:
    CCC_SsfxSessionFloat(LPCSTR N, float* V, float _min, float _max) : CCC_Float(N, V, _min, _max) { SetCanSave(false); }
};

#include "../../xr_3da/igame_persistent.h"
#include "../../xr_3da/environment.h"
#include "../../xr_3da/IGame_Level.h"

namespace
{
const char* nlc_fog_base_src_name(const CEnvironment& E)
{
    if (E.fog_base_console)
        return "console";
    return E.fog_base_src == 2 ? "config" : (E.fog_base_src == 1 ? "auto" : "none");
}
} // namespace

// Height fog base ( world Y ) for this level until the next level load; ssfx_fog_base_auto restores the level value
class CCC_SsfxFogBase final : public IConsole_Command
{
public:
    CCC_SsfxFogBase(LPCSTR N) : IConsole_Command(N) { SetCanSave(false); }

    void Execute(LPCSTR args) override
    {
        if (!g_pGamePersistent)
            return;
        float v{};
        if (1 != sscanf(args, "%f", &v))
        {
            InvalidSyntax();
            return;
        }
        CEnvironment& E = g_pGamePersistent->Environment();
        E.fog_base = v;
        E.fog_base_console = true;
        Msg("~ [SSFX fog] height base %.2f ( console; level value %.2f, %s )", v, E.fog_base_level,
            E.fog_base_src == 2 ? "config" : (E.fog_base_src == 1 ? "auto" : "none"));
    }
    void Status(TStatus& S) override { xr_sprintf(S, "%.2f", g_pGamePersistent ? g_pGamePersistent->Environment().fog_base : 0.f); }
    void Info(TInfo& I) override { xr_strcpy(I, "world Y of the height fog layer, this level only"); }
};

class CCC_SsfxFogBaseAuto final : public IConsole_Command
{
public:
    CCC_SsfxFogBaseAuto(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }

    void Execute(LPCSTR) override
    {
        if (!g_pGamePersistent)
            return;
        CEnvironment& E = g_pGamePersistent->Environment();
        E.fog_base = E.fog_base_level;
        E.fog_base_console = false;
        Msg("~ [SSFX fog] height base %.2f ( %s )", E.fog_base, nlc_fog_base_src_name(E));
    }
};

class CCC_SsfxFogInfo final : public IConsole_Command
{
public:
    CCC_SsfxFogInfo(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }

    void Execute(LPCSTR) override
    {
        if (!g_pGamePersistent)
            return;
        const CEnvironment& E = g_pGamePersistent->Environment();
        const float sky_blend = E.CurrentEnv ? E.CurrentEnv->fog_sky_blend : 1.f;
        Msg("~ [SSFX fog] level [%s], weather [%s], height fog %s ( restart applies ), underground %d, compare %d", g_pGameLevel ? g_pGameLevel->name().c_str() : "-",
            E.GetWeather().c_str(), ps_r2_ls_flags.test(R2FLAG_SSFX_HEIGHT_FOG) ? "on" : "off", ps_ssfx_is_underground, ps_ssfx_compare);
        Msg("~ [SSFX fog] base %.2f ( %s ), level value %.2f ( %s ), camera Y %.2f ( %.2f above the base )", E.fog_base, nlc_fog_base_src_name(E), E.fog_base_level,
            E.fog_base_src == 2 ? "config" : (E.fog_base_src == 1 ? "auto" : "none"), Device.vCameraPosition.y, Device.vCameraPosition.y - E.fog_base);
        Msg("~ [SSFX fog] camera sky openness %.2f ( raw %.2f ), mode %d, split %d, debug %d", E.fog_sky_open, E.fog_sky_open_raw, ps_ssfx_fog_mode, ps_ssfx_fog_split,
            ps_ssfx_fog_debug);
        Msg("~ [SSFX fog] gate mode %d, rain depth map %s ( %.6f depth per metre )", ps_ssfx_fog_gate_mode, ps_ssfx_fog_map_params.x > 0.5f ? "valid" : "not rendered",
            ps_ssfx_fog_map_params.y);
        Msg("~ [SSFX fog] sky %.2f x weather fog_sky_blend %.2f, gate %.2f, interior %d ( density %.2f, dim %.2f ), hemi %.2f .. %.2f", ps_ssfx_fog_sky, sky_blend,
            ps_ssfx_fog_gate, ps_ssfx_fog_interior, ps_ssfx_fog_interior_density, ps_ssfx_fog_interior_dim, ps_ssfx_fog_hemi_lo, ps_ssfx_fog_hemi_hi);
    }
};

// NLC: anomaly haze ( docs/ANOMALY_HAZE_DESIGN.md )
class CCC_SsfxHazeInfo final : public IConsole_Command
{
public:
    CCC_SsfxHazeInfo(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override
    {
        nlc_haze_dump();
        Msg("~ [haze] last frame: %u volumes drawn, scissor cover %.0f %% of the screen; range %.0f, limit %d, samples %d, density %.2f, order %d, debug %d, light %.2f,%.2f,%.2f,%.2f",
            ps_ssfx_haze_stat_drawn, ps_ssfx_haze_stat_cover * 100.f, ps_ssfx_haze_range, ps_ssfx_haze_limit, ps_ssfx_haze_samples, ps_ssfx_haze_density, ps_ssfx_haze_order,
            ps_ssfx_haze_debug, ps_ssfx_haze_light.x, ps_ssfx_haze_light.y, ps_ssfx_haze_light.z, ps_ssfx_haze_light.w);
    }
};

// NLC .207: log the known lights of the IL fill on the next frame ( r4_rendertarget_phase_ssfx.cpp )
class CCC_SsfxIlLightsInfo final : public IConsole_Command
{
public:
    CCC_SsfxIlLightsInfo(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override { ps_ssfx_il_lights_info = 1; }
};

class CCC_NlcCost final : public IConsole_Command
{
public:
    CCC_NlcCost(LPCSTR N) : IConsole_Command(N)
    {
        bEmptyArgsHandled = TRUE;
        SetCanSave(false);
    }
    void Execute(LPCSTR args) override
    {
        const int s = args && args[0] ? atoi(args) : 10;
        nlc_cost::start(u32(std::clamp(s, 1, 60)));
    }
};

class CCC_NlcTendrilsInfo final : public IConsole_Command
{
public:
    CCC_NlcTendrilsInfo(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override
    {
        Msg("~ [tendrils] %s; drawn last frame: %.0f Greedies, %.0f vertices, %.3f ms of the processor for their shapes", ps_nlc_tendrils ? "on" : "off", ps_nlc_tendrils_stat.x,
            ps_nlc_tendrils_stat.y, ps_nlc_tendrils_stat.z);
        for (const SNlcTendrils& Z : nlc_tendrils_all())
        {
            const float d = Z.c.distance_to(Device.vCameraPosition);
            Msg("~ [tendrils] %u: %.1f m away, seen %.0f %% ( wholly at %.0f m, gone at %.0f m ), %u strands, moving it %.3f ms", Z.id, d, Z.seen(d) * 100.f, Z.full, Z.gone, Z.count, Z.sim_ms);
        }
    }
};

class CCC_NlcLensInfo final : public IConsole_Command
{
public:
    CCC_NlcLensInfo(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override
    {
        Msg("~ [lens] %s; last frame: %.0f zones drawn, %.0f %% of the screen; %.0f older pictures kept since the start", ps_nlc_lens ? "on" : "off", ps_nlc_lens_stat.x,
            ps_nlc_lens_stat.y * 100.f, ps_nlc_lens_stat.z);
        for (const SNlcLens& Z : nlc_lens_all())
            Msg("~ [lens] %u: %s, strength %d, radius %.1f m, %.1f m away, there %.0f %%", Z.id, Z.kind == eNlcLensFlytrap ? "Flytrap" : "Matrix", Z.tier + 1, Z.r,
                Z.c.distance_to(Device.vCameraPosition), Z.k * 100.f);
    }
};

class CCC_SsfxHazeReload final : public IConsole_Command
{
public:
    CCC_SsfxHazeReload(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override { nlc_haze_reload(); }
};

// NLC .52: particle lighting ( docs/PARTICLE_LIGHTING_DESIGN.md A5 )
class CCC_SsfxPtclReload final : public IConsole_Command
{
public:
    CCC_SsfxPtclReload(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override { nlc_ptcl_reload(); }
};

class CCC_SsfxPtclInfo final : public IConsole_Command
{
public:
    CCC_SsfxPtclInfo(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = TRUE; }
    void Execute(LPCSTR) override
    {
        nlc_ptcl_dump();
        Fvector4 e, e2, e3;
        nlc_ptcl_env_values(e, e2, e3);
        const float raw = std::clamp(e.x + e.y * e2.y, 0.f, 1.f);
        Msg("~ [ptcl] now: ambient ratio %.3f ( sky picture x%.2f ), sun ratio %.3f, camera sky %.2f -> light %.3f in the open at the camera ( ^%.2f, floor %.3f ), strength %.2f; "
            "rain map %s, fog fix %d, debug %d, underground %d",
            e.x, e3.z, e.y, e2.y, std::max(std::pow(raw, e3.x), e.z), e3.x, e.z, e.w, e2.x > 0.5f ? "valid ( per-particle sky test )" : "not drawn ( camera openness )",
            e2.z > 0.5f ? 1 : 0, int(e2.w), ps_ssfx_is_underground);
    }
};

void xrRender_initconsole()
{
    if (!FS.path_exist(fsgame::game_weathers))
    {
        ps_r2_ls_bloom_threshold = 1.0f;
        ps_r2_gloss_factor = 1.0f;
    }

    CMD3(CCC_Preset, "_preset", &ps_preset, qpreset_token);

    CMD4(CCC_Integer, "rs_skeleton_update", &psSkeletonUpdate, 2, 128);

#ifdef DEBUG
    CMD1(CCC_DumpResources, "dump_resources");
#endif //	 DEBUG

    //CMD4(CCC_Float, "r__dtex_range", &r__dtex_range, 5, 175);

    //CMD4(CCC_Integer, "r_smapvis_sleep_frames", &ps_r__LightSleepFrames, 15, 1000);

#ifdef DEBUG
    CMD4(CCC_Float, "r__wallmark_shift_pp", &ps_r__WallmarkSHIFT, 0.0f, 1.f);
    CMD4(CCC_Float, "r__wallmark_shift_v", &ps_r__WallmarkSHIFT_V, 0.0f, 1.f);
#endif // DEBUG

    CMD1(CCC_ModelPoolStat, "stat_models");

    CMD4(CCC_Float, "r__wallmark_ttl", &ps_r__WallmarkTTL, 1.0f, 10.f * 60.f);

    CMD4(CCC_Float, "r__geometry_lod", &ps_r__LOD, 0.5f, 3.f);
    CMD4(CCC_Float, "r__lod_k", &ps_r__LOD_k, 0.1f, 10.f);

    CMD4(CCC_detail_radius, "r__detail_radius", &ps_r__detail_radius, 70, 300);
    CMD4(CCC_detail_reset, "r__detail_density", &ps_current_detail_density, 0.2f, 0.9f);
    CMD4(CCC_detail_reset, "r__detail_scale", &ps_current_detail_scale, 0.7f, 2.0f);


    CMD4(CCC_Integer, "r__tf_aniso", &ps_r__tf_Anisotropic, 1, 16);
    CMD4(CCC_Integer, "r__tf_aniso_smap", &ps_r__tf_Anisotropic_SMAP, 1, 16);
    CMD4(CCC_Float, "r__tf_mipbias", &ps_r__tf_Mipbias, -3.f, +3.f);
    CMD4(CCC_Float, "r__tf_mipbias_smap", &ps_r__tf_Mipbias_SMAP, -3.f, +3.f);

    CMD4(CCC_Float, "r2_ssa_lod_a", &ps_r2_ssaLOD_A, 16, 192);
    CMD4(CCC_Float, "r2_ssa_lod_b", &ps_r2_ssaLOD_B, 32, 128);

    CMD4(CCC_Float, "r__ssa_glod_start", &ps_r__GLOD_ssa_start, 128, 1024);
    CMD4(CCC_Float, "r__ssa_glod_end", &ps_r__GLOD_ssa_end, 16, 256);

    CMD4(CCC_Float, "r2_ssa_discard", &ps_r__ssaDISCARD, 0.5f, 10);

    CMD3(CCC_Mask64, "r2_tonemap", &ps_r2_ls_flags, R2FLAG_TONEMAP);
    CMD4(CCC_Float, "r2_tonemap_middlegray", &ps_r2_tonemap_middlegray, 0.0f, 2.0f);
    CMD4(CCC_Float, "r2_tonemap_adaptation", &ps_r2_tonemap_adaptation, 0.01f, 10.0f);
    CMD4(CCC_Float, "r2_tonemap_lowlum", &ps_r2_tonemap_low_lum, 0.0001f, 1.0f);
    CMD4(CCC_Float, "r2_tonemap_amount", &ps_r2_tonemap_amount, 0.0000f, 1.0f);

    CMD4(CCC_Float, "r2_ls_bloom_threshold", &ps_r2_ls_bloom_threshold, 0.f, 1.f);
    CMD4(CCC_Float, "r2_ls_bloom_speed", &ps_r2_ls_bloom_speed, 0.f, 100.f);

    CMD4(CCC_Float, "r2_ls_squality", &ps_r2_ls_squality, .5f, 3.f);

    //- Mad Max
    CMD4(CCC_Float, "r2_gloss_factor", &ps_r2_gloss_factor, .0f, 10.f);
    CMD4(CCC_Float, "r2_gloss_min", &ps_r2_gloss_min, .001f, 1.0f);
    //- Mad Max

    // CMD3(CCC_Mask, "r_taa_jitter_enable", &ps_r2_ls_flags, R2FLAG_DBG_TAA_JITTER_ENABLE);

    CMD3(CCC_Mask64, "r2_disable_hom", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_HOM);
    CMD3(CCC_Mask64, "r2_disable_particles", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_PARTICLES);
    CMD3(CCC_Mask64, "r2_disable_particles_collision", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_PARTICLES_COLLISION);
    CMD3(CCC_Mask64, "r2_disable_dynamic", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_DYNAMIC);
    CMD3(CCC_Mask64, "r2_disable_light", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_LIGHT);
    //CMD3(CCC_Mask64, "r2_disable_smapvis", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_SMAPVIS);
    CMD3(CCC_Mask64, "r2_disable_sectors", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_SECTORS);

    CMD3(CCC_Mask64, "r2_disable_static_normal", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_STATIC_NORMAL);
    CMD3(CCC_Mask64, "r2_disable_static_lod", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_STATIC_LOD);
    CMD3(CCC_Mask64, "r2_disable_static_lod_textures", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_STATIC_LOD_TEXTURES);
    CMD3(CCC_Mask64, "r2_disable_static_progressive", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_STATIC_PROGRESSIVE);
    CMD3(CCC_Mask64, "r2_disable_static_tree", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_STATIC_TREE);
    CMD3(CCC_Mask64, "r2_disable_static_tree_progressive", &ps_r2_ls_flags_ext, R2FLAGEXT_DISABLE_STATIC_TREE_PROGRESSIVE);

    CMD4(CCC_Integer, "r__hom_conservative", &ps_r__hom_conservative, 0, 1);

    // CMD3(CCC_Mask64, "r2_render_on_prefetch", &ps_r2_ls_flags_ext, R2FLAGEXT_RENDER_ON_PREFETCH);

    CMD3(CCC_Mask64, "r2_smap_low_lod", &ps_r2_ls_flags_ext, R2FLAGEXT_SMAP_LOW_LOD);

    CMD3(CCC_Mask64, "r2_rain_drops", &ps_r2_ls_flags_ext, R2FLAGEXT_RAIN_DROPS);
    CMD3(CCC_Mask64, "r2_rain_drops_control", &ps_r2_ls_flags_ext, R2FLAGEXT_RAIN_DROPS_CONTROL);
    CMD4(CCC_Float, "r2_rain_drops_intensity", &ps_r2_rain_drops_intensity, 0.f, 0.0001f);
    CMD4(CCC_Float, "r2_rain_drops_speed", &ps_r2_rain_drops_speed, 0.8f, 5.f);

    CMD3(CCC_Mask64, "r2_mask", &ps_r2_ls_flags_ext, R2FLAGEXT_MASK);
    CMD3(CCC_Mask64, "r2_mask_control", &ps_r2_ls_flags_ext, R2FLAGEXT_MASK_CONTROL);

    CMD3(CCC_Mask64, "r_sslr_enable", &ps_r2_ls_flags_ext, R2FLAGEXT_SSLR);
    CMD3(CCC_Mask64, "r_shader_cache", &ps_r2_ls_flags_ext, R2FLAGEXT_SHADER_CACHE)

    CMD3(CCC_Mask64, "r_terrain_parallax_enable", &ps_r2_ls_flags_ext, R2FLAGEXT_TERRAIN_PARALLAX);

    CMD3(CCC_Mask64, "r_mt_texload", &ps_r2_ls_flags_ext, R2FLAGEXT_MT_TEXLOAD);

    // Солнце на этом рендере отключать нельзя, могут появиться куча различных графических багов.
    //CMD3(CCC_Mask64, "r2_sun", &ps_r2_ls_flags, R2FLAG_SUN);
    CMD3(CCC_Mask64, "r2_sun_details", &ps_r2_ls_flags, R2FLAG_SUN_DETAILS);

    CMD3(CCC_Mask64, "r2_light_details", &ps_r2_ls_flags, R2FLAG_LIGHT_DETAILS);

    CMD3(CCC_Mask64, "r2_exp_far_no_shadows", &ps_r2_ls_flags, R2FLAG_LIGHT_NO_DIST_SHADOWS);

    CMD4(CCC_Float, "r2_sun_tsm_bias", &ps_r2_sun_tsm_bias, -0.5, +0.5);

    CMD3(CCC_Token, "r__smap_cascade0_size", &r2_SmapCascade0Size, CascadesSmapSizeToken);
    // CMD3(CCC_Token, "r__smap_cascade1_size", &r2_SmapCascade1Size, CascadesSmapSizeToken);
    CMD3(CCC_Token, "r__smap_cascade2_size", &r2_SmapCascade2Size, CascadesSmapSizeToken);
    // Размер полотна smap лампочек, на котором размещаются много шедоумап разных размеров
    CMD3(CCC_Token, "r__smap_lights_size", &r2_SmapLightsSize, LightsSmapSizeToken);
    CMD3(CCC_Token, "r__smap_rain_size", &r2_SmapRainSize, RainSmapSizeToken);

    // минимальный размер smap лампочки, когда она далеко от актора
    CMD4(CCC_Integer, "r__smap_lights_min", &r_lights_smap_min, 128, 512);
    // максимальный размер smap лампочки, когда она близко к актору
    CMD4(CCC_Integer, "r__smap_lights_max", &r_lights_smap_max, 512, 2048);

    CMD3(CCC_Mask64, "r_smap_2side", &ps_r2_ls_flags, R2FLAG_SMAP_2SIDE);
    CMD3(CCC_Mask64, "r_smap_lights_2side", &ps_r2_ls_flags, R2FLAG_SMAP_LIGHTS_2SIDE);

    CMD4(CCC_Float, "r2_sun_depth_far_scale", &ps_r2_sun_depth_far_scale, 0.5, 1.5);
    CMD4(CCC_Float, "r2_sun_depth_near_scale", &ps_r2_sun_depth_near_scale, 0.5, 1.5);
    CMD4(CCC_Float, "r2_sun_lumscale", &ps_r2_sun_lumscale, -1.0, +3.0);
    CMD4(CCC_Float, "r2_sun_lumscale_hemi", &ps_r2_sun_lumscale_hemi, 0.0, +3.0);
    CMD4(CCC_Float, "r2_sun_lumscale_amb", &ps_r2_sun_lumscale_amb, 0.0, +3.0);

    CMD4(CCC_Float, "r2_mblur", &ps_r2_mblur, 0.0f, 1.0f);
    CMD3(CCC_Mask64, "r2_mblur_enable", &ps_r2_ls_flags_ext, R2FLAGEXT_MOTION_BLUR);

    // Shader param stuff
    constexpr Fvector4 tw2_min{-100.f, -100.f, -100.f, -100.f};
    constexpr Fvector4 tw2_max{100.f, 100.f, 100.f, 100.f};

    // CMD4(CCC_Integer, "r2_dhemi_count", &ps_r2_dhemi_count, 4, 25);
    // CMD4(CCC_Float, "r2_dhemi_sky_scale", &ps_r2_dhemi_sky_scale, 0.0f, 100.f);
    // CMD4(CCC_Float, "r2_dhemi_light_scale", &ps_r2_dhemi_light_scale, 0, 100.f);
    // CMD4(CCC_Float, "r2_dhemi_light_flow", &ps_r2_dhemi_light_flow, 0, 1.f);
    // CMD4(CCC_Float, "r2_dhemi_smooth", &ps_r2_lt_smooth, 0.f, 10.f);
    // CMD3(CCC_Mask, "rs_hom_depth_draw", &ps_r2_ls_flags_ext, R2FLAGEXT_HOM_DEPTH_DRAW);

    CMD3(CCC_Mask64, "r2_shadow_cascede_zcul", &ps_r2_ls_flags_ext, R2FLAGEXT_SUN_ZCULLING);

    CMD4(CCC_Float, "r2_ls_depth_scale", &ps_r2_ls_depth_scale, 0.5, 1.5);
    CMD4(CCC_Float, "r2_ls_depth_bias", &ps_r2_ls_depth_bias, -0.5, +0.5);
    CMD4(CCC_Float, "r2_ls_slope_bias", &ps_r2_ls_slope_bias, 0.f, 10.f);
    CMD4(CCC_Float, "r2_ls_slope_bias_clamp", &ps_r2_ls_slope_bias_clamp, 0.f, 0.1f);

    CMD4(CCC_Float, "r2_parallax_h", &ps_r2_df_parallax_h, .0f, .5f);
    CMD4(CCC_Float, "r2_parallax_range", &ps_r2_df_parallax_range, 5.0f, 175.0f);

    CMD4(CCC_Float, "r2_slight_fade", &ps_r2_slight_fade, .2f, 2.f);

    CMD3(CCC_Mask64, "r_mt_sun", &ps_r2_ls_flags, R2FLAG_EXP_MT_SUN);
    CMD3(CCC_Mask64, "r_mt_sun_draw", &ps_r2_ls_flags, R2FLAG_EXP_MT_SUN_DRAW);
    CMD3(CCC_Mask64, "r_mt_rain", &ps_r2_ls_flags, R2FLAG_EXP_MT_RAIN);
    CMD3(CCC_Mask64, "r_mt_rain_draw", &ps_r2_ls_flags, R2FLAG_EXP_MT_RAIN_DRAW);
    CMD3(CCC_Mask64, "r_mt_particles", &ps_r2_ls_flags, R2FLAG_EXP_MT_PARTICLES);
    CMD3(CCC_Mask64, "r_mt_lights", &ps_r2_ls_flags, R2FLAG_EXP_MT_LIGHTS);
    CMD3(CCC_Mask64, "r_mt_bones", &ps_r2_ls_flags, R2FLAG_EXP_MT_BONES);
    CMD3(CCC_Mask64, "r_mt_lods", &ps_r2_ls_flags, R2FLAG_EXP_MT_LODS);

    CMD3(CCC_Mask64, "r2_volumetric_lights", &ps_r2_ls_flags, R2FLAG_VOLUMETRIC_LIGHTS);

    // Sunshafts
    CMD3(CCC_Token, "r_sunshafts_mode", &ps_r_sunshafts_mode, sunshafts_mode_token);
    CMD4(CCC_SunshaftsIntensity, "r_sunshafts_intensity", &ps_r_sunshafts_intensity, 0.0f, 5.0f); // Dbg

    CMD4(CCC_Float, "r_ss_sunshafts_length", &ps_r_ss_sunshafts_length, 0.2f, 1.5f);
    CMD4(CCC_Float, "r_ss_sunshafts_radius", &ps_r_ss_sunshafts_radius, 0.5f, 2.f);

    // CMD4(CCC_Float, "r_SunShafts_SampleStep_Phase1", &ps_r_prop_ss_sample_step_phase0, 0.01f, 0.2f);
    // CMD4(CCC_Float, "r_SunShafts_SampleStep_Phase2", &ps_r_prop_ss_sample_step_phase1, 0.01f, 0.2f);
    CMD4(CCC_Float, "r_SunShafts_Radius", &ps_r_prop_ss_radius, 0.5f, 5.0f);
    CMD4(CCC_Float, "r_SunShafts_Blend", &ps_r_prop_ss_blend, 0.01f, 1.0f);

    CMD3(CCC_Token, "r_ao_mode", &ps_r_ao_mode, ao_mode_token);
    CMD3(CCC_Token, "r2_ssao", &ps_r_ao_quality, qssao_token);

    CMD3(CCC_Mask64, "r4_enable_tessellation", &ps_r2_ls_flags_ext, R2FLAGEXT_ENABLE_TESSELLATION); // Need restart

    CMD3(CCC_Mask64, "r4_wireframe", &ps_r2_ls_flags_ext, R2FLAGEXT_WIREFRAME); // Need restart
    CMD3(CCC_Mask64, "r2_steep_parallax", &ps_r2_ls_flags, R2FLAG_STEEP_PARALLAX);
    CMD3(CCC_Mask64, "r2_detail_bump", &ps_r2_ls_flags, R2FLAG_DETAIL_BUMP);

    CMD3(CCC_Token, "r2_sun_quality", &ps_r_sun_quality, qsun_quality_token);
    CMD4(CCC_Integer, "r_benders_map_debug", &ps_r_benders_map_debug, 0, 2); // bend map in the top left corner: 1 push / down, 2 height

    CMD3(CCC_Mask64, "r2_visor_refl", &ps_r2_ls_flags_ext, R2FLAGEXT_VISOR_REFL);
    CMD3(CCC_Mask64, "r2_visor_refl_control", &ps_r2_ls_flags_ext, R2FLAGEXT_VISOR_REFL_CONTROL);
    CMD4(CCC_Float, "r2_visor_refl_intensity", &ps_r2_visor_refl_intensity, 0.f, 1.f);
    CMD4(CCC_Float, "r2_visor_refl_radius", &ps_r2_visor_refl_radius, 0.3f, 0.6f);

    CMD3(CCC_Token, "r_aa_mode", &ps_r_pp_aa_mode, pp_aa_mode_token);
    CMD3(CCC_DlssQuality, "r_aa_dlss_quality", &ps_r_dlss_quality, dlss_quality_token);
    CMD3(CCC_Token, "r_aa_fsr3_quality", &ps_r_fsr3_quality, fsr3_quality_token);
    CMD3(CCC_DlssRenderPreset, "r_aa_dlss_preset", &ps_r_dlss_preset, dlss_mode_token);
    CMD3(CCC_DlssRenderPreset, "r_3dss_dlss_preset", &ps_r_3dss_dlss_preset, dlss_mode_token); // NLC: scope lens DLSS model
    CMD1(CCC_DlssDllVersion, "r_aa_dlss_version");

    CMD4(CCC_Float, "r_3dss_sharpen", &ps_r_3dss_sharpen, 0.f, 1.f); // NLC
    CMD4(CCC_Integer, "r_3dss_crop_debug", &ps_r_3dss_crop_debug, 0, 2); // NLC
    CMD4(CCC_Float, "r_3dss_scale_factor", &ps_r_dlss_3dss_scale_factor, 1.f, 2.f); // NLC: 2.5 -> 2.0 (memory and DLSS ratio)

    // NLC: true PiP scope view ( docs/SCOPE_TRUE_PIP_DESIGN.md )
    CMD3(CCC_Token, "r_3dss_pip", &ps_r_3dss_pip, pip_mode_token);
    CMD4(CCC_Float, "r_3dss_pip_res", &ps_r_3dss_pip_res, 0.5f, 1.f);
    CMD4(CCC_Float, "r_3dss_pip_ss", &ps_r_3dss_pip_ss, 1.f, 2.f);
    CMD4(CCC_Float, "r_3dss_pip_margin", &ps_r_3dss_pip_margin, 1.f, 1.5f);
    CMD4(CCC_Float, "r_3dss_pip_lod", &ps_r_3dss_pip_lod, 0.f, 1.f);
    CMD4(CCC_Integer, "r_3dss_pip_debug", &ps_r_3dss_pip_debug, 0, 2);
    CMD4(CCC_Integer, "r_3dss_pip_ao", &ps_r_3dss_pip_ao, 0, 1);
    CMD4(CCC_Integer, "r_3dss_pip_volumetric", &ps_r_3dss_pip_volumetric, 0, 1);
    CMD2(CCC_Bool, "r_3dss_pip_ssr", &ps_r_3dss_pip_ssr);
    CMD4(CCC_Float, "r_3dss_pip_look_scale", &ps_r_3dss_pip_look_scale, 0.f, 2.f);
    CMD4(CCC_Vector4, "r_3dss_pip_look", &ps_r_3dss_pip_look, (Fvector4{0.f, -0.2f, 0.5f, 0.f}), (Fvector4{1.f, 0.2f, 1.f, 2.f}));
    CMD4(CCC_Vector4, "r_3dss_pip_look2", &ps_r_3dss_pip_look2, (Fvector4{0.f, 0.f, 0.f, 0.f}), (Fvector4{2.f, 2.f, 2.f, 1.f}));

    CMD4(CCC_Integer, "r__no_scale_on_fade", &ps_no_scale_on_fade, 0, 1); // Alundaio

    //	Allow real-time fog config reload
#ifdef DEBUG
    CMD1(CCC_Fog_Reload, "r3_fog_reload");
#endif //	DEBUG

    CMD1(CCC_Details_Reload, "r_reload_details");

    CMD3(CCC_Mask64, "r3_dynamic_wet_surfaces", &ps_r2_ls_flags, R3FLAG_DYN_WET_SURF);
    CMD4(CCC_Float, "r3_dynamic_wet_surfaces_near", &ps_r3_dyn_wet_surf_near, 5, 70);
    CMD4(CCC_Float, "r3_dynamic_wet_surfaces_far", &ps_r3_dyn_wet_surf_far, 30, 279);
    CMD4(CCC_Float, "r3_rain_map_radius", &ps_r3_rain_map_radius, 0.f, 1000.f); // NLC .211
    CMD4(CCC_Float, "r3_rain_wind_slant", &ps_r3_rain_wind_slant, 0.f, 1.f); // NLC .212
    CMD4(CCC_Integer, "r3_rain_map_trees", &ps_r3_rain_map_trees, 0, 1); // NLC .215
    CMD4(CCC_Integer, "r3_rain_slant_mode", &ps_r3_rain_slant_mode, 0, 1); // NLC .217

    CMD3(CCC_Mask64, "r3_volumetric_smoke", &ps_r2_ls_flags, R3FLAG_VOLUMETRIC_SMOKE);

    CMD1(CCC_VideoMemoryStats, "video_memory_stats");

    CMD4(CCC_Integer, "r_pnv_mode", &ps_pnv_mode, 0, 3);

    CMD4(CCC_Float, "r_pnv_noise", &ps_pnv_noise, 0.f, 1.f);
    CMD4(CCC_Float, "r_pnv_scanlines", &ps_pnv_scanlines, 0.f, 5.f);
    CMD4(CCC_Float, "r_pnv_scintillation", &ps_pnv_scintillation, 0.f, 1.f);

    CMD4(CCC_Float, "r_pnv_position", &ps_pnv_position, 0.f, 100.f);
    CMD4(CCC_Float, "r_pnv_radius", &ps_pnv_radius, 0.f, 1.f);

    // A - теперь не надо, параметры можно менять отдельно
    //CMD4(CCC_Float, "r_pnv_generation", &ps_pnv_params_1, 0.f, 100.f);
    // A - яркость lua_param_nvg_gain_current - по сути сила ПНВ
    CMD4(CCC_Float, "r_pnv_gain_current", &ps_pnv_params_2, 0.1f, 3.f);
    // A - размер виньетки
    CMD4(CCC_Float, "r_pnv_size_vignet", &ps_pnv_params_3, 0.f, 1.f);
    // A - lua_param_nvg_gain_offset
    CMD4(CCC_Float, "r_pnv_gain_offset", &ps_pnv_params_4, 0.5f, 3.f);

    // B - режим виньетки (чисто трубок) 
    CMD4(CCC_Float, "r_pnv_num_tubes", &ps_pnv_params_1_2, 1.f, 4.f); //  1, 1.1, 1.2, 2, 4
    // B - Порог для размывания источника света
    CMD4(CCC_Float, "r_pnv_washout_thresh", &ps_pnv_params_2_2, 0.1f, 0.9f);
    // B - тряска картинки
    CMD4(CCC_Float, "r_pnv_glitch", &ps_pnv_params_3_2, 0.f, 0.9f);
    // B - прозрачность краев виньетки  0, 1, 2, 3
    CMD4(CCC_Float, "r_pnv_alfa_vignete", &ps_pnv_params_4_2, 0.f, 3.f); // 0 - blur, 1 - black, 2 - image overlay

/*
    //CMD4(CCC_Integer, "r__fakescope", &scope_fake_enabled, 0, 1); // crookr for fake scope
    CMD4(CCC_Float, "fake_scope_radius", &scope_fake_radius, 0, 1); // crookr for fake scope
    CMD4(CCC_Float, "fake_scope_power", &scope_fake_power, 0, 1); // crookr for fake scope
    CMD4(CCC_Float, "fake_scope_interp", &scope_fake_interp, 0, 1); // crookr for fake scope

    constexpr Fvector4 tw_min{};
    constexpr Fvector4 tw_max{10.f, 10.f, 10.f, 10.f};

    CMD4(CCC_Vector4, "fake_scope_params_1", &ps_scope1_params, tw_min, tw_max); // crookr for fake scope
    CMD4(CCC_Vector4, "fake_scope_params_2", &ps_scope2_params, tw_min, tw_max); // crookr for fake scope
    CMD4(CCC_Vector4, "fake_scope_params_3", &ps_scope3_params, tw_min, tw_max); // crookr for fake scope
*/

    // Screen Space Shaders
    CMD4(CCC_Vector3, "ssfx_shadow_bias", &ps_ssfx_shadow_bias, Fvector3().set(0, 0, 0), Fvector3().set(1.0, 1.0, 1.0));
    CMD4(CCC_Vector4, "ssfx_lut", &ps_ssfx_lut, Fvector4().set(0.0, 0.0, 0.0, 0.0), tw2_max);

    CMD4(CCC_Vector4, "ssfx_wind_grass", &ps_ssfx_wind_grass, (Fvector4{}), (Fvector4{20.0f, 5.0f, 5.0f, 5.0f}));
    CMD4(CCC_Vector4, "ssfx_wind_trees", &ps_ssfx_wind_trees, (Fvector4{}), (Fvector4{20.0f, 5.0f, 5.0f, 1.0f}));
    CMD3(CCC_Mask64, "ssfx_wind_by_height", &ps_r2_ls_flags, R2FLAGEXT_WIND_BY_HEIGHT);

    CMD4(CCC_Vector4, "ssfx_florafixes_1", &ps_ssfx_florafixes_1, (Fvector4{}), (Fvector4{1.0f, 1.0f, 1.0f, 1.0f}));
    CMD4(CCC_Vector4, "ssfx_florafixes_2", &ps_ssfx_florafixes_2, (Fvector4{}), (Fvector4{10.0f, 1.0f, 1.0f, 1.0f}));
    
    CMD4(CCC_Vector4, "ssfx_wetsurfaces_1", &ps_ssfx_wetsurfaces_1_cfg, (Fvector4{0.01f, 0.01f, 0.01f, 0.01f}), (Fvector4{2.0f, 2.0f, 2.0f, 2.0f}));
    CMD4(CCC_Vector4, "ssfx_wetsurfaces_2", &ps_ssfx_wetsurfaces_2_cfg, (Fvector4{0.01f, 0.01f, 0.01f, 0.01f}), (Fvector4{2.0f, 2.0f, 2.0f, 2.0f}));
    
    CMD4(CCC_Integer, "ssfx_is_underground", &ps_ssfx_is_underground, 0, 1);

    CMD4(CCC_Integer, "ssfx_gloss_method", &ps_ssfx_gloss_method, 0, 1);
    CMD4(CCC_Vector3, "ssfx_gloss_minmax", &ps_ssfx_gloss_minmax, (Fvector3{}), (Fvector3{1.0, 1.0, 1.0}));

    CMD4(CCC_Vector4, "ssfx_lightsetup_1", &ps_ssfx_lightsetup_1, (Fvector4{}), (Fvector4{1.0f, 1.0f, 1.0f, 1.0f}));

    CMD4(CCC_Vector4, "ssfx_hud_drops_1", &ps_ssfx_hud_drops_1_cfg, (Fvector4{}), (Fvector4{100.f, 100.f, 100.f, 100.f}));
    CMD4(CCC_Vector4, "ssfx_hud_drops_2", &ps_ssfx_hud_drops_2_cfg, (Fvector4{}), (Fvector4{100.f, 100.f, 100.f, 100.f}));

    CMD4(CCC_Vector4, "ssfx_blood_decals", &ps_ssfx_blood_decals, (Fvector4{}), (Fvector4{5.f, 5.f, 0.f, 0.f}));

    CMD4(CCC_Vector4, "ssfx_rain_1", &ps_ssfx_rain_1, (Fvector4{}), (Fvector4{10.f, 5.f, 5.f, 2.f}));
    CMD4(CCC_Vector4, "ssfx_rain_2", &ps_ssfx_rain_2, (Fvector4{}), (Fvector4{1.f, 10.f, 10.f, 10.f}));
    CMD4(CCC_Vector4, "ssfx_rain_3", &ps_ssfx_rain_3, (Fvector4{}), (Fvector4{1.f, 10.f, 10.f, 10.f}));

    CMD4(CCC_Vector4, "ssfx_grass_shadows", &ps_ssfx_grass_shadows, (Fvector4{}), (Fvector4{2.f, 0.f, 100.f, 0.f}));
    CMD4(CCC_Vector3, "ssfx_shadow_cascades", &ps_ssfx_shadow_cascades, (Fvector3{1.0f, 1.0f, 1.0f}), (Fvector3{300.f, 300.f, 300.f}));
    CMD4(CCC_Float, "ssfx_wpn_dof_2", &ps_ssfx_wpn_dof_2, 0, 1);
    CMD4(CCC_Vector4, "ssfx_grass_interactive", &ps_ssfx_grass_interactive, (Fvector4{}), (Fvector4{1.f, static_cast<float>(GRASS_SHADER_DATA_COUNT), 5000.f, 1.f}));
    CMD4(CCC_Vector4, "ssfx_int_grass_params_1", &ps_ssfx_int_grass_params_1, (Fvector4{}), (Fvector4{5.f, 5.f, 5.f, 60.f}));
    CMD4(CCC_Vector4, "ssfx_int_grass_params_2", &ps_ssfx_int_grass_params_2, (Fvector4{}), (Fvector4{5.f, 20.f, 1.f, 5.f}));

    CMD4(CCC_Integer, "ssfx_terrain_grass_align", &ps_ssfx_terrain_grass_align, FALSE, TRUE);
    CMD4(CCC_Float, "ssfx_terrain_grass_slope", &ps_ssfx_terrain_grass_slope, 0.f, 1.f);

    CMD4(CCC_Vector3, "ssfx_color_grading", &ps_r2_img_cg, (Fvector3{}), (Fvector3{1.f, 1.f, 1.f}));

    CMD3(CCC_Mask64, "ssfx_height_fog", &ps_r2_ls_flags, R2FLAG_SSFX_HEIGHT_FOG);
    CMD3(CCC_Mask64, "ssfx_sky_debanding", &ps_r2_ls_flags, R2FLAG_SSFX_SKY_DEBANDING);
    CMD3(CCC_Mask64, "ssfx_indirect_light", &ps_r2_ls_flags, R2FLAG_SSFX_INDIRECT_LIGHT);
 //   CMD3(CCC_Mask64, "ssfx_bloom", &ps_r2_ls_flags, R2FLAG_SSFX_BLOOM);
    CMD3(CCC_Mask64, "ssfx_use_aces", &ps_r2_ls_flags, R2FLAGEXT_USE_ACES);
    CMD3(CCC_Mask64, "ssfx_shadows_enable", &ps_r2_ls_flags, R2FLAGEXT_SSFX_SHADOWS);
    CMD3(CCC_Mask64, "ssfx_sss_enable", &ps_r2_ls_flags, R2FLAGEXT_SSFX_SSS);

    CMD3(CCC_Mask64, "ssfx_inter_grass", &ps_r2_ls_flags_ext, R2FLAGEXT_SSFX_INTER_GRASS);
    CMD3(CCC_Mask64, "ssfx_inter_branches", &ps_r2_ls_flags_ext, R2FLAGEXT_SSFX_INTER_BRANCHES);
    CMD3(CCC_Mask64, "r_font_shadows", &ps_r2_ls_flags_ext, R2FLAGEXT_FONT_SHADOWS);

    // NLC: SSS 23 temporal passes. Resolution and quality values are compile-time ( vid_restart ).
    CMD4(CCC_Float, "ssfx_flora_variation", &ps_ssfx_flora_variation, 0.f, 2.f);
    CMD4(CCC_Integer, "ssfx_ao_resolution", &ps_ssfx_ao_res, 1, 4);
    CMD4(CCC_Float, "ssfx_ao_intensity", &ps_ssfx_ao_intensity, 0.f, 2.f);
    CMD4(CCC_Float, "ssfx_ao_radius", &ps_ssfx_ao_radius, 0.5f, 5.f);
    CMD4(CCC_Integer, "ssfx_il_resolution", &ps_ssfx_il_res, 2, 8);
    CMD4(CCC_Integer, "ssfx_il_quality", &ps_ssfx_il_quality, 1, 3);
    CMD4(CCC_Float, "ssfx_il_intensity", &ps_ssfx_il_intensity, 0.f, 2.f);
    CMD4(CCC_Float, "ssfx_il_flashlight", &ps_ssfx_il_flashlight, 0.f, 2.f); // NLC: flashlight bounce strength, 0 = none
    CMD4(CCC_Float, "ssfx_il_local", &ps_ssfx_il_local, 0.f, 2.f); // NLC: local-light / emissive bounce strength, 0 = none ( live )
    CMD4(CCC_Float, "ssfx_il_distance", &ps_ssfx_il_distance, 50.f, 300.f); // NLC: IL fade-out distance ( live )
    CMD4(CCC_Float, "ssfx_il_lights", &ps_ssfx_il_lights, 0.f, 2.f); // NLC .207: known-light fill strength ( live ), 0 = off
    CMD4(CCC_SsfxSessionInt, "ssfx_il_lights_debug", &ps_ssfx_il_lights_debug, 0, 2); // 1 = analytic only, 2 = screen-space only
    CMD1(CCC_SsfxIlLightsInfo, "ssfx_il_lights_info");
    CMD4(CCC_SsfxSessionFloat, "ssfx_il_lights_reach", &ps_ssfx_il_lights_reach, 0.5f, 2.f); // NLC .208 tuning, live
    CMD4(CCC_SsfxSessionFloat, "ssfx_il_lights_thick", &ps_ssfx_il_lights_thick, 0.2f, 1.5f);
    CMD4(CCC_SsfxSessionFloat, "ssfx_il_lights_floor", &ps_ssfx_il_lights_floor, 0.f, 1.f);
    CMD4(CCC_Integer, "ssfx_sss_quality", &ps_ssfx_sss_quality, 1, 3);
    CMD4(CCC_Integer, "ssfx_sss_lights", &ps_ssfx_sss_lights, 0, 1);
    CMD4(CCC_Float, "ssfx_sss_length", &ps_ssfx_sss_length, 0.f, 2.f); // 0 = no contact shadows
    CMD2(CCC_SsfxCompare, "ssfx_compare", &ps_ssfx_compare); // session only, never saved
    CMD2(CCC_SsfxEffectsOff, "ssfx_effects_off", &ps_ssfx_effects_off); // NLC: master switch, saved

    // NLC: SSS 23 Build B. Switches and quality are a per-session snapshot ( game restart ), resolutions need vid_restart.
    CMD2(CCC_Bool, "ssfx_water_enable", &ps_ssfx_water_enable);
    CMD2(CCC_Bool, "ssfx_rain_beams", &ps_ssfx_rain_beams);
    CMD4(CCC_Integer, "ssfx_water_resolution", &ps_ssfx_water_res, 1, 4);
    CMD4(CCC_Integer, "ssfx_water_quality", &ps_ssfx_water_quality, 1, 3);
    CMD4(CCC_Integer, "ssfx_water_parallax", &ps_ssfx_water_parallax, 0, 3);
    CMD4(CCC_Float, "ssfx_water_blur", &ps_ssfx_water_blur, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_water_reflection", &ps_ssfx_water_reflection, 0.f, 2.f);
    CMD4(CCC_Float, "ssfx_fog_scattering", &ps_ssfx_fog_scattering, 0.f, 1.f); // 0 = pass off
    CMD4(CCC_Integer, "ssfx_volumetric_resolution", &ps_ssfx_volumetric_res, 1, 4); // 1 = full ( old path )
    CMD4(CCC_Float, "ssfx_tree_variation", &ps_ssfx_tree_variation, 0.f, 2.f);
    CMD2(CCC_Bool, "ssfx_foliage_mask", &ps_ssfx_foliage_mask);
    CMD2(CCC_Bool, "ssfx_glass_enable", &ps_ssfx_glass_enable);
    CMD2(CCC_Bool, "ssfx_ssr_enable", &ps_ssfx_ssr_enable);
    CMD4(CCC_Float, "ssfx_ssr_dry", &ps_ssfx_ssr_dry, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_ssr_blur", &ps_ssfx_ssr_blur, 0.f, 1.f);
    // NLC .209: reflections / AO review ( docs/REFLECTIONS_AO_DESIGN.md )
    CMD4(CCC_Float, "ssfx_ssr_forward", &ps_ssfx_ssr_forward, 0.f, 1.f); // live
    CMD4(CCC_Integer, "ssfx_ssr_terrain", &ps_ssfx_ssr_terrain, 0, 1); // live
    CMD4(CCC_Integer, "ssfx_ssr_quality", &ps_ssfx_ssr_quality, 1, 3); // game restart
    CMD4(CCC_Integer, "ssfx_ao_radius_fix", &ps_ssfx_ao_radius_fix, 0, 2); // live; 2 = SSS 24 term
    // NLC ( SSS 24, docs/SSS24_UPGRADE_DESIGN.md 8.1 )
    CMD4(CCC_Integer, "ssfx_sss_v24", &ps_ssfx_sss_v24, 0, 1); // live
    CMD4(CCC_Integer, "ssfx_sss_lights_all", &ps_ssfx_sss_lights_all, 0, 1); // live ( needs ssfx_sss_lights 1 )
    CMD4(CCC_Integer, "ssfx_docc_v24", &ps_ssfx_docc_v24, 0, 1); // live
    CMD4(CCC_Integer, "ssfx_rain_ripples_sim", &ps_ssfx_rain_ripples_sim, 0, 1); // live
    CMD4(CCC_Vector3, "ssfx_cascades_delay", &ps_ssfx_cascades_delay, (Fvector{1.f, 1.f, 1.f}), (Fvector{4.f, 4.f, 8.f})); // live
    CMD4(CCC_Integer, "r__trees_branches_cull_none", &ps_r__trees_branches_cull_none, 0, 1); // shader restart
    CMD4(CCC_Float, "r__detail_lod_distance", &ps_r__detail_lod_distance, 0.f, 150.f); // live, 0 = off
    CMD4(CCC_Float, "r__detail_lod_layers", &ps_r__detail_lod_layers, 0.f, 64.f); // live, 0 = off
    CMD4(CCC_Integer, "r__detail_mt_decompress", &ps_r__detail_mt_decompress, 0, 1); // live
    CMD4(CCC_Integer, "r__detail_occlusion", &ps_r__detail_occlusion, 0, 1); // NLC (Quark port): grass tile occlusion predication, live
    CMD4(CCC_Integer, "r2_terrain_z_prepass", &ps_r2_terrain_z_prepass, 0, 1); // shader compile: needs a game restart ( a same-level reload keeps the shaders )
    CMD4(CCC_Integer, "r__load_hitch_log", &ps_r__load_hitch_log, 0, 1); // NLC (Quark port): log play-time model/texture loads over 4 ms
    CMD4(CCC_Integer, "r__light_shadow_cache", &ps_r__light_shadow_cache, 0, 1); // NLC (Quark port): static-lamp shadow cache, live, default off
    CMD4(CCC_Float, "ssfx_ao_flora", &ps_ssfx_ao_flora, 0.f, 1.f); // live

    // NLC: SSS 23 Build C. Gusts and sun fog: turning them on from 0 needs a game restart ( shader macros ).
    CMD4(CCC_Float, "ssfx_wind_gusts", &ps_ssfx_wind_gusts, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_bloom_hud", &ps_ssfx_bloom_hud, 0.f, 1.f); // 1 = HUD blooms like the world
    CMD4(CCC_Float, "ssfx_fog_sun", &ps_ssfx_fog_sun, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_spec_occlusion", &ps_ssfx_spec_occlusion, 0.f, 1.f);
    CMD4(CCC_Integer, "ssfx_ssr_resolution", &ps_ssfx_ssr_res, 1, 2);
    CMD4(CCC_Float, "ssfx_cloud_shadows", &ps_ssfx_cloud_shadows, 0.f, 1.f); // 0 = off ( from 0: game restart )
    CMD4(CCC_Float, "ssfx_ao_direct", &ps_ssfx_ao_direct, 0.f, 1.f);
    CMD3(CCC_Token, "ssfx_look", &ps_ssfx_look, ssfx_look_token);
    CMD4(CCC_Integer, "ssfx_settings_version", &ps_ssfx_settings_version, 0, 100);
    CMD4(CCC_Float, "ssfx_contrast", &ps_ssfx_contrast, 0.8f, 1.2f);
    CMD4(CCC_Float, "ssfx_color_r", &ps_ssfx_color_r, 0.8f, 1.2f);
    CMD4(CCC_Float, "ssfx_color_g", &ps_ssfx_color_g, 0.8f, 1.2f);
    CMD4(CCC_Float, "ssfx_color_b", &ps_ssfx_color_b, 0.8f, 1.2f);
    CMD4(CCC_Float, "ssfx_sunshafts", &ps_ssfx_sunshafts, 0.f, 2.f); // NLC .85: automatic shafts at low sun
    CMD4(CCC_Float, "ssfx_ground_mist", &ps_ssfx_ground_mist, 0.f, 1.f);
    CMD4(CCC_Integer, "ssfx_debug_clouds", &ps_ssfx_debug_clouds, 0, 1); // r = shadow amount, g = sun up, b = relative cloud density / 4
    CMD4(CCC_Float, "ssfx_rain_far", &ps_ssfx_rain_far, 0.f, 2.f); // NLC: distant rain ( docs/RAIN_CLOUDS_DESIGN.md )
    CMD4(CCC_Float, "ssfx_rain_veil", &ps_ssfx_rain_veil, 0.f, 2.f);
    CMD4(CCC_Float, "ssfx_rain_ground", &ps_ssfx_rain_ground, 0.f, 2.f);
    CMD4(CCC_Float, "ssfx_step_ripples", &ps_ssfx_step_ripples, 0.f, 2.f); // 0 = off ( from 0: game restart )
    CMD4(CCC_Float, "ssfx_impact_ripples", &ps_ssfx_impact_ripples, 0.f, 2.f); // NLC .216
    CMD4(CCC_Float, "ssfx_impact_splash", &ps_ssfx_impact_splash, 0.f, 2.f); // NLC .216
    CMD4(CCC_Vector4, "ssfx_puddle_ripples", &ps_ssfx_puddle_ripples, (Fvector4{0.f, 0.f, 0.f, 0.f}), (Fvector4{1.f, 1.f, 1.f, 1.f})); // NLC .216
    CMD2(CCC_Bool, "ssfx_spec_aa", &ps_ssfx_spec_aa); // game restart
    CMD2(CCC_Bool, "ssfx_mblur_objects", &ps_ssfx_mblur_objects); // with r2_mblur_enable, game restart

    // NLC: fog redesign ( docs/FOG_DESIGN.md ), all live; the new fog needs ssfx_height_fog ( game restart )
    CMD4(CCC_Integer, "ssfx_fog_mode", &ps_ssfx_fog_mode, 0, 1); // 0 = the fog before the redesign
    CMD4(CCC_SsfxSessionInt, "ssfx_fog_split", &ps_ssfx_fog_split, 0, 1); // left half old, right half new
    CMD4(CCC_SsfxSessionInt, "ssfx_fog_debug", &ps_ssfx_fog_debug, 0, 5);
    CMD4(CCC_Float, "ssfx_fog_sky", &ps_ssfx_fog_sky, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_fog_gate", &ps_ssfx_fog_gate, 0.f, 1.f);
    CMD4(CCC_Integer, "ssfx_fog_gate_mode", &ps_ssfx_fog_gate_mode, 0, 2); // 2 = rain depth map ( .201 )
    CMD4(CCC_Integer, "ssfx_fog_interior", &ps_ssfx_fog_interior, 0, 1);
    CMD4(CCC_Float, "ssfx_fog_interior_density", &ps_ssfx_fog_interior_density, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_fog_interior_dim", &ps_ssfx_fog_interior_dim, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_fog_hemi_lo", &ps_ssfx_fog_hemi_lo, 0.f, 1.f);
    CMD4(CCC_Float, "ssfx_fog_hemi_hi", &ps_ssfx_fog_hemi_hi, 0.f, 1.f);
    CMD1(CCC_SsfxFogBase, "ssfx_fog_base");
    CMD1(CCC_SsfxFogBaseAuto, "ssfx_fog_base_auto");
    CMD1(CCC_SsfxFogInfo, "ssfx_fog_info");

    // NLC: anomaly haze ( docs/ANOMALY_HAZE_DESIGN.md ), all live
    CMD4(CCC_Integer, "ssfx_haze", &ps_ssfx_haze, 0, 1);
    CMD4(CCC_Integer, "nlc_tendrils", &ps_nlc_tendrils, 0, 1); // NLC: the Greedy's tendrils and hole
    CMD1(CCC_NlcTendrilsInfo, "nlc_tendrils_info");
    CMD1(CCC_NlcCost, "r_nlc_cost"); // NLC: what the tagged effects cost, into the log
    CMD4(CCC_Integer, "nlc_lens", &ps_nlc_lens, 0, 1); // NLC: the Flytrap's threads and the Matrix
    CMD1(CCC_NlcLensInfo, "nlc_lens_info");
    CMD4(CCC_SsfxSessionInt, "ssfx_haze_particles", &ps_ssfx_haze_particles, 0, 1); // 0 = idle particles of hazed zones hidden
    CMD4(CCC_Integer, "ssfx_haze_bodies", &ps_ssfx_haze_bodies, 0, 1); // cold air off frozen bodies: 1 = haze ( with ssfx_haze ), 0 = particles
    CMD4(CCC_Float, "ssfx_haze_density", &ps_ssfx_haze_density, 0.f, 4.f);
    CMD4(CCC_Float, "ssfx_haze_range", &ps_ssfx_haze_range, 20.f, 150.f);
    CMD4(CCC_Integer, "ssfx_haze_limit", &ps_ssfx_haze_limit, 1, 32);
    CMD4(CCC_Integer, "ssfx_haze_samples", &ps_ssfx_haze_samples, 4, 16);
    CMD4(CCC_SsfxSessionInt, "ssfx_haze_split", &ps_ssfx_haze_split, 0, 1);
    CMD4(CCC_SsfxSessionInt, "ssfx_haze_order", &ps_ssfx_haze_order, 0, 1);
    CMD4(CCC_SsfxSessionInt, "ssfx_haze_debug", &ps_ssfx_haze_debug, 0, 4);
    CMD4(CCC_Vector4, "ssfx_haze_light", &ps_ssfx_haze_light, (Fvector4{0, 0, 0, 0}), (Fvector4{4, 4, 4, 4}));
    CMD1(CCC_SsfxHazeReload, "ssfx_haze_reload");
    CMD1(CCC_SsfxHazeInfo, "ssfx_haze_info");

    // NLC .52: particle lighting ( docs/PARTICLE_LIGHTING_DESIGN.md A5 ), all live; tuning in particle_light.ltx
    CMD4(CCC_Float, "ssfx_ptcl_env", &ps_ssfx_ptcl_env, 0.f, 1.f);
    CMD4(CCC_SsfxSessionFloat, "ssfx_ptcl_floor", &ps_ssfx_ptcl_floor, -1.f, 1.f);
    CMD4(CCC_SsfxSessionFloat, "ssfx_ptcl_curve", &ps_ssfx_ptcl_curve, -1.f, 8.f);
    CMD4(CCC_SsfxSessionFloat, "ssfx_ptcl_torch", &ps_ssfx_ptcl_torch, -1.f, 4.f);
    CMD4(CCC_SsfxSessionInt, "ssfx_ptcl_fog_fix", &ps_ssfx_ptcl_fog_fix, -1, 1);
    CMD4(CCC_SsfxSessionInt, "ssfx_ptcl_debug", &ps_ssfx_ptcl_debug, 0, 2);
    CMD1(CCC_SsfxPtclReload, "ssfx_ptcl_reload");
    CMD1(CCC_SsfxPtclInfo, "ssfx_ptcl_info");

    CMD4(CCC_Integer, "ssfx_bloom_use_presets", &ps_ssfx_bloom_use_presets, 0, 1);
    CMD4(CCC_Vector4, "ssfx_bloom_1", &ps_ssfx_bloom_1, (Fvector4{1, 1, 0, 0}), (Fvector4{10, 100, 100, 10}));
    CMD4(CCC_Vector4, "ssfx_bloom_2", &ps_ssfx_bloom_2, (Fvector4{1, 0, 0, 0}), (Fvector4{5, 10, 10, 10}));

    CMD2(CCC_Bool, "ssfx_pom_refine", &ps_ssfx_pom_refine);
    CMD2(CCC_Bool, "ssfx_terrain_pom_refine", &ps_ssfx_terrain_pom_refine);
    CMD4(CCC_Vector4, "ssfx_pom", &ps_ssfx_pom, Fvector4().set(0, 0, 0, 0), Fvector4().set(36, 60, 1, 1));
    CMD4(CCC_Vector4, "ssfx_terrain_pom", &ps_ssfx_terrain_pom, (Fvector4{}), (Fvector4{36, 60, 1, 2}));
    CMD4(CCC_Vector4, "ssfx_terrain_offset", &ps_ssfx_terrain_offset, (Fvector4{-1.f, -1.f, -1.f, -1.f}), (Fvector4{1.f, 1.f, 1.f, 1.f}));
    CMD4(CCC_Vector4, "ssfx_ssr_1", &ps_ssfx_ssr_1, (Fvector4{1.f, 0.f, 0.f, 0.f}), (Fvector4{2.f, 1.f, 1.f, 1.f}));
    CMD4(CCC_Vector4, "ssfx_ssr_2", &ps_ssfx_ssr_2, (Fvector4{}), (Fvector4{2.f, 2.f, 2.f, 2.f}));

    CMD4(CCC_Float, "ssfx_exposure", &ps_r2_img_exposure, 0.5f, 1.5f);
    CMD4(CCC_Float, "ssfx_gamma", &ps_r2_img_gamma, 0.5f, 1.5f);
    CMD4(CCC_Float, "ssfx_saturation", &ps_r2_img_saturation, 0.5f, 1.5f);

    CMD1(CCC_PART_Export, "particles_export");
    CMD1(CCC_PART_Import, "particles_import");

    CMD1(CCC_PART_DumpTextures, "particles_dump_textures");

    CMD4(CCC_Float, "particle_update_mod", &ps_particle_update_coeff, 0.04f, 10.f);
    CMD4(CCC_Float, "particle_collision_min_dist", &ps_particle_collision_min_dist, EPS, 1.0f);

    CMD3(CCC_Mask64, "r_lens_flare", &ps_r2_ls_flags_ext, R2FLAGEXT_LENS_FLARE);
    CMD3(CCC_Token, "r_lens_flare_mode", &r_lens_flare_mode, r_lens_flare_mode_token);

    CMD1(CCC_Dbg_DumpStaticVisual, "dbg_dump_static_at_look");

    CMD4(CCC_Float, "r__dyn_opt_dist", &ps_r__opt_dist, 100.0f, 1000.0f);

    CMD4(CCC_Float, "r_aa_cas", &ps_r_cas, 0.0f, 1.0f);

    CMD4(CCC_Float, "r_alphatest_threshold", &ps_r_alphatest_threshold, 0.0f, 1.0f);

    CMD4(CCC_Integer, "exp_optimize_static_geom", &opt_static_geom, 0, 4);
    CMD4(CCC_Integer, "exp_optimize_shadow_geom", &opt_shadow_geom, 0, 1);

    CMD4(CCC_Integer, "r_back_buffer_count", &r_back_buffer_count, 2, 5);

    extern BOOL bShadersXrExport;
    CMD4(CCC_Integer, "shaders_xr_export", &bShadersXrExport, FALSE, TRUE);

    CMD1(CCC_OCC_Enable, "r_occ_enable");
    CMD4(CCC_Integer, "r_occ_delay_invisible_min", &delay_invisible_min, 1, 10);
    CMD4(CCC_Integer, "r_occ_delay_invisible_max", &delay_invisible_max, 1, 10);

    // 3D models in UI (r4_ui_models.cpp): a change re-renders the cached tiles
    CMD4(CCC_Integer, "r_ui3d_ssaa", &ps_r_ui3d_ssaa, 1, 4);
    CMD4(CCC_Integer, "r_ui3d_ssaa_small", &ps_r_ui3d_ssaa_small, 1, 4);
    CMD4(CCC_Vector3, "r_ui3d_key_dir", &ps_r_ui3d_key_dir, (Fvector3{-1.f, -1.f, -1.f}), (Fvector3{1.f, 1.f, 1.f}));
    CMD4(CCC_Vector3, "r_ui3d_key_color", &ps_r_ui3d_key_color, (Fvector3{0.f, 0.f, 0.f}), (Fvector3{10.f, 10.f, 10.f}));
    CMD4(CCC_Vector3, "r_ui3d_fill_dir", &ps_r_ui3d_fill_dir, (Fvector3{-1.f, -1.f, -1.f}), (Fvector3{1.f, 1.f, 1.f}));
    CMD4(CCC_Vector3, "r_ui3d_fill_color", &ps_r_ui3d_fill_color, (Fvector3{0.f, 0.f, 0.f}), (Fvector3{10.f, 10.f, 10.f}));
    CMD4(CCC_Vector3, "r_ui3d_ambient", &ps_r_ui3d_ambient, (Fvector3{0.f, 0.f, 0.f}), (Fvector3{4.f, 4.f, 4.f}));
    CMD4(CCC_Float, "r_ui3d_exposure", &ps_r_ui3d_exposure, 0.1f, 8.f);
    CMD4(CCC_Float, "r_ui3d_mipbias", &ps_r_ui3d_mipbias, -3.f, 3.f);

#ifdef TRACY_ENABLE
    CMD2(CCC_Bool, "r_old_gpu_profiler_enable", &old_gpu_profiler_enable);

    CMD4(CCC_Integer, "r_tracy_gpu_zones", &gpu_zones::enabled, 0, 1); // GPU_ZONE / GPU_ZONE_STR zones (Debug/dxGpuZones.h)
#endif
}
