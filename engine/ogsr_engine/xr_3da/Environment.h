#pragma once

// refs
class ENGINE_API CInifile;
class ENGINE_API CEnvironment;

// refs - effects
class ENGINE_API CLensFlare;
class ENGINE_API CEffect_Rain;
class ENGINE_API CEffect_Thunderbolt;

class ENGINE_API CPerlinNoise1D;

struct SThunderboltDesc;
struct SThunderboltCollection;
class CLensFlareDescriptor;

#define DAY_LENGTH 86400.f

#include "../Include/xrRender/FactoryPtr.h"
#include "../Include/xrRender/EnvironmentRender.h"

// t-defs
class ENGINE_API CEnvModifier
{
public:
    Fvector3 position;
    float radius;
    float power;

    float far_plane;
    Fvector3 fog_color;
    float fog_density;
    Fvector3 ambient;
    Fvector3 sky_color;
    Fvector3 hemi_color;
    Flags16 use_flags;

    u8 shape_type{};
    Fobb obb{};
    Fvector shape_rotate{}, shape_halfsize{};

    bool load(IReader* fs, u32 version);

    bool loadIni(CInifile& ini, LPCSTR section);
    bool saveIni(CInifile& ini, LPCSTR section);

    float sum(CEnvModifier& _another, const Fvector3& view);
};

class ENGINE_API CEnvAmbient
{
public:
    struct SEffect
    {
        shared_str m_load_section;
        u32 life_time;
        ref_sound sound;
        shared_str particles;
        Fvector offset;
        float wind_gust_factor;

        float wind_blast_in_time;
        float wind_blast_out_time;
        float wind_blast_strength;
        Fvector wind_blast_direction;

        ~SEffect() {}
    };

    DEFINE_VECTOR(SEffect*, EffectVec, EffectVecIt);
    struct SSndChannel
    {
        shared_str m_load_section;
        Fvector2 m_sound_dist;
        Ivector4 m_sound_period;

        typedef xr_vector<ref_sound> sounds_type;

        void load(CInifile& config, LPCSTR sect);
        ref_sound& get_rnd_sound() { return sounds()[Random.randI(sounds().size())]; }
        u32 get_rnd_sound_time() { return (m_sound_period.z < m_sound_period.w) ? Random.randI(m_sound_period.z, m_sound_period.w) : 0; }
        u32 get_rnd_sound_first_time() { return (m_sound_period.x < m_sound_period.y) ? Random.randI(m_sound_period.x, m_sound_period.y) : 0; }
        float get_rnd_sound_dist() { return (m_sound_dist.x < m_sound_dist.y) ? Random.randF(m_sound_dist.x, m_sound_dist.y) : 0; }
        ~SSndChannel() {}
        inline sounds_type& sounds() { return m_sounds; }

    protected:
        xr_vector<ref_sound> m_sounds;
    };
    DEFINE_VECTOR(SSndChannel*, SSndChannelVec, SSndChannelVecIt);

protected:
    shared_str m_load_section;

    EffectVec m_effects;
    Ivector2 m_effect_period{};

    SSndChannelVec m_sound_channels;
    shared_str m_ambients_config_filename;

    shared_str section;
    xr_vector<ref_sound> sounds;
    Fvector2 sound_dist{};
    Ivector2 sound_period{};
    Ivector2 effect_period{};

public:
    IC const shared_str& name() { return m_load_section.size() == 0 ? section : m_load_section; }
    IC const shared_str& get_ambients_config_filename() { return m_ambients_config_filename; }

    void load(CInifile& ambients_config, CInifile& sound_channels_config, CInifile& effects_config, const shared_str& section);
    IC SEffect* get_rnd_effect() { return m_effects.empty() ? nullptr : m_effects[Random.randI(m_effects.size())]; }
    IC u32 get_rnd_effect_time() { return Random.randI(m_effect_period.x, m_effect_period.y); }

    SEffect* create_effect(CInifile& config, LPCSTR sect);
    SSndChannel* create_sound_channel(CInifile& config, LPCSTR id);
    ~CEnvAmbient();
    void destroy();
    inline SSndChannelVec& get_snd_channels() { return m_sound_channels; }
    void load_shoc(const shared_str& section);

    IC ref_sound* get_rnd_sound() { return sounds.empty() ? nullptr : &sounds[Random.randI(sounds.size())]; }
    IC u32 get_rnd_sound_time() { return Random.randI(sound_period.x, sound_period.y); }
    IC float get_rnd_sound_dist() { return Random.randF(sound_dist.x, sound_dist.y); }
    IC u32 get_rnd_effect_time_shoc() { return Random.randI(effect_period.x, effect_period.y); }

    inline EffectVec& effects() { return m_effects; }
};

class ENGINE_API CEnvDescriptor
{
public:
    float exec_time;
    float exec_time_loaded;

    shared_str sky_texture_name;
    shared_str sky_texture_env_name;
    shared_str clouds_texture_name;

    /*
    ref_texture			sky_texture		;
    ref_texture			sky_texture_env	;
    ref_texture			clouds_texture	;
    */
    FactoryPtr<IEnvDescriptorRender> m_pDescriptor;

    Fvector4 clouds_color;
    Fvector3 sky_color;
    float sky_rotation;

    float far_plane;

    Fvector3 fog_color;
    float fog_density;
    float fog_distance;

    float rain_density;
    float nlc_rain_raw{}; // NLC .213b: rain_density as in the weather file ( 0 ~ 3; rain_density is clamped to 1 ): rain visuals only
    Fvector3 rain_color;

    float bolt_period;
    float bolt_duration;

    float wind_velocity{}, wind_velocity_old{};
    float wind_direction{}, wind_direction_old{};

    Fvector3 ambient;
    Fvector4 hemi_color; // w = R2 correction
    Fvector4 hemi_color_unmodded;
    Fvector3 sun_color;
    Fvector3 sun_dir;

    float m_fSunShaftsIntensity;

    float bloom_threshold{};
    float bloom_exposure{};
    float bloom_sky_intensity{};

    float fog_sky_blend{1.f}; // NLC: weather key fog_sky_blend, x ssfx_fog_sky ( docs/FOG_DESIGN.md )
    // NLC K4 ( docs/RAIN_CLOUDS_DESIGN.md 5.4 ): sun breaks in overcast. nlc_sun_breaks = share of the ground in cloud
    // shadow ( 0 = none, the normal cloud shadows ); the section's sun shines only through the gaps. nlc_sun_breaks_odds
    // = share of the time the breaks are open ( 1 = always; rain 0.25: rare sun showers ), from the game time
    float nlc_sun_breaks{};
    float nlc_sun_breaks_odds{1.f};
    // NLC ( docs/STEALTH_DESIGN.md 22 ): brightness of the ambient cube sky_texture_env ( 0.5 top + 0.5 sides, rgb mean ),
    // measured by the renderer when the descriptor's textures are prepared; -1 = unknown. The mixer blends it by weight
    float nlc_sky_ambient{-1.f};

    //	int					lens_flare_id;
    //	int					tb_id;
    shared_str lens_flare_id;
    shared_str tb_id;

    CEnvAmbient* env_ambient;
    void setEnvAmbient(LPCSTR sect, CEnvironment* parent);

    CEnvDescriptor(shared_str const& identifier = nullptr);

    void load(CEnvironment& environment, CInifile& config);
    void load_shoc(CEnvironment& environment, LPCSTR exec_tm, LPCSTR S);
    void load_shoc(float exec_tm, LPCSTR S, CEnvironment& environment);

    void copy(const CEnvDescriptor& src)
    {
        float tm0 = exec_time;
        float tm1 = exec_time_loaded;
        *this = src;
        exec_time = tm0;
        exec_time_loaded = tm1;
    }

    void on_device_create();
    void on_device_destroy();

    void on_prepare();
    void on_unload();

    shared_str m_identifier;
};

class ENGINE_API CEnvDescriptorMixer : public CEnvDescriptor
{
public:
    /*
    STextureList		sky_r_textures;
    STextureList		sky_r_textures_env;
    STextureList		clouds_r_textures;
    */
    FactoryPtr<IEnvDescriptorMixerRender> m_pDescriptorMixer;
    float weight;

    float fog_near;
    float fog_far;

public:
    CEnvDescriptorMixer(shared_str const& identifier);
    void lerp(CEnvironment* parent, CEnvDescriptor& A, CEnvDescriptor& B, float f, CEnvModifier& M, float m_power);
    void clear();
    void destroy();
};

class ENGINE_API CEnvironment
{
    friend class dxEnvironmentRender;


public:
    DEFINE_VECTOR(CEnvAmbient*, EnvAmbVec, EnvAmbVecIt);
    DEFINE_VECTOR(CEnvDescriptor*, EnvVec, EnvIt);
    DEFINE_MAP_PRED(shared_str, EnvVec, EnvsMap, EnvsMapIt, pred_shared_str);

private:
    // clouds
    FvectorVec CloudsVerts;
    U16Vec CloudsIndices;

    float NormalizeTime(float tm);
    float TimeDiff(float prev, float cur);
    float TimeWeight(float val, float min_t, float max_t);
    void SelectEnvs(EnvVec* envs, CEnvDescriptor*& e0, CEnvDescriptor*& e1, float tm);
    void SelectEnv(EnvVec* envs, CEnvDescriptor*& e, float tm);

    void calculate_dynamic_sun_dir() const;
    void calculate_config_sun_dir() const;

    
    static bool sort_env_pred(const CEnvDescriptor* x, const CEnvDescriptor* y) { return x->exec_time < y->exec_time; }
    static bool sort_env_etl_pred(const CEnvDescriptor* x, const CEnvDescriptor* y) { return x->exec_time_loaded < y->exec_time_loaded; }

    
    FactoryPtr<IEnvironmentRender> m_pRender;

    CPerlinNoise1D* PerlinNoise1D;

    float fGameTime;

    bool b_wfx;

    CEnvDescriptor* wfx_end_desc[2]{};

    shared_str CurrentName;

    shared_str CurrentWeatherName;
    shared_str PrevWeatherName;

    u32 m_last_weather_shift;

    EnvsMap WeatherFXs;
    xr_vector<CEnvModifier> Modifiers;
    EnvAmbVec Ambients;

public:
    BOOL bNeed_re_create_env;

    float wind_strength_factor;
    float wind_gust_factor;
	float wetness_factor;
    bool wetness_reset_pending{true}; // NLC: set from the current weather on the next update ( level / save load )
    float wetness_reset_window{}; // NLC: Device.fTimeGlobal until which a forced weather set re-arms the reset

    // NLC: fog ( docs/FOG_DESIGN.md )
    float fog_sky_open{1.f}; // smoothed sky openness above the camera, 0 enclosed .. 1 open ( static ray tests )
    float fog_sky_open_raw{1.f}; // last full ray result, unsmoothed
    bool fog_sky_reset{true}; // next update casts every ray and snaps ( level load, teleport )
    float fog_base{}; // active height fog base ( world Y )
    float fog_base_level{}; // base computed or configured for the current level
    int fog_base_src{}; // source of fog_base_level: 0 none, 1 auto ( AI nodes ), 2 config [ssfx_fog_levels]

    // NLC: rain and wind ( docs/RAIN_CLOUDS_DESIGN.md ). Wind direction turns and showers pulse as functions of the
    // absolute game time, so nothing is saved; applied to the blended weather in CEnvDescriptorMixer::lerp
    double nlc_game_time{-1.0}; // absolute game time in seconds, set by the level every frame ( < 0: none, main menu )
    float nlc_wind_offset{}; // direction added to the weather's wind_direction this frame ( radians, slow turn only )
    float nlc_wind_gust_offset{}; // real-time gust swing of the direction: rain drops only ( Rain.cpp Born )
    float nlc_wind_dir_base{}; // the weathers' blended wind_direction before the turn ( puddle wavelets: wind_params.z )
    float nlc_rain_pulse{1.f}; // shower pulse applied to the rain this frame
    float nlc_rain_density_base{}; // rain_density before the pulse ( level.rain_factor() for scripts )
    // integrated wind drift ( shaders that moved patterns by direction x time, which strobes once the direction turns ):
    // xy = integral of ( cos, sin )( wind_direction ) dt, zw = the same x wind speed 0 ~ 1; old = last frame's
    Fvector4 nlc_wind_int{}, nlc_wind_int_old{};
    double nlc_wind_acc[4]{};
    float nlc_wind_scroll{}; // NLC ( SSS 24 water wind layer ): integral of the wind speed ( 0 ~ 1 ) dt, wrapped
    double nlc_wind_scroll_acc{};
    Fvector4 nlc_cloud_ofs{}; // cloud texture offsets ( layer 0 xy, layer 1 zw ), integrated from the wind, wrapped to 0..1
    Fvector nlc_downwind{0.f, 0.f, 1.f}; // horizontal direction the rain drifts to ( world, unit )
    void nlc_weather_dyn(CEnvDescriptorMixer& E); // in CEnvDescriptorMixer::lerp, after the wind and rain blend
    float nlc_sun_breaks_gate(float odds) const; // K4: 0 .. 1, how open the sun breaks are now ( 0 without cloud shadows )
    void nlc_clouds_update(); // once per frame
    bool fog_base_console{}; // fog_base set by the ssfx_fog_base command ( until the next level load )
    void nlc_update_fog_sky_open();

    Fvector3 wind_anim{}, wind_anim_old{};

    // wind blast params
    float wind_blast_strength;
    Fvector wind_blast_direction;
    Fquaternion wind_blast_start_time;
    Fquaternion wind_blast_stop_time;
    float wind_blast_strength_start_value;
    float wind_blast_strength_stop_value;
    Fquaternion wind_blast_current;

    // Environments
    CEnvDescriptorMixer* CurrentEnv{};
    CEnvDescriptor* Current[2];

    float wfx_time;

    EnvVec* CurrentWeather;

    EnvsMap WeatherCycles;

    CEffect_Rain* eff_Rain;
    CLensFlare* eff_LensFlare;
    CEffect_Thunderbolt* eff_Thunderbolt;

    bool USED_COP_WEATHER{};

    float fTimeFactor;

    void SelectEnvs(float gt);

    void UpdateAmbient();
    CEnvAmbient* AppendEnvAmb(const shared_str& sect);

    void Invalidate();

public:
    CEnvironment();

    ~CEnvironment();

    void load();
    void unload();

    void mods_load();
    void mods_unload();

    void OnFrame();

    void RenderSky(CBackend& cmd_list);
    void RenderClouds(CBackend& cmd_list);
    void RenderFlares(CBackend& cmd_list, BOOL bSun, BOOL bFlares, BOOL bGradient);
    void RenderLast(CBackend& cmd_list);
    void RenderLastScope(CBackend& cmd_list); // NLC: true PiP scope view ( draw only )

    bool SetWeatherFX(const shared_str& name);
    bool SetWeatherFXFromTime(const shared_str& name, const float time);
    bool IsWeatherFXPlaying() const { return b_wfx; }
    void StopWeatherFX();

    void SetWeather(const shared_str& name, const bool forced = false);
    const shared_str& GetWeather() const { return CurrentWeatherName; }
    const shared_str& GetPrevWeather() const { return PrevWeatherName; }
    void SetWeatherNext(const shared_str& name);

    // Точное состояние смешивания погоды для сохранений: цикл и ключ текущих дескрипторов Current[0/1].
    // Во время WFX дескрипторы не принадлежат циклам погоды - имя цикла будет пустым.
    shared_str GetCurrentEnvCycle(const u32 idx) const;
    shared_str GetCurrentEnvId(const u32 idx) const;
    bool RestoreWeatherEnvs(const shared_str& target, const shared_str& cycle0, const shared_str& id0, const shared_str& cycle1, const shared_str& id1);
    void ChangeGameTime(float game_time);
    void SetGameTime(float game_time, float time_factor);

    u32 GetWeatherLastShift() const { return m_last_weather_shift; }

    void OnDeviceCreate();
    void OnDeviceDestroy();

    CEnvDescriptor* getCurrentWeather(size_t idx) const { return CurrentWeather->at(idx); };

    CInifile* m_ambients_config{};
    CInifile* m_sound_channels_config{};
    CInifile* m_effects_config{};
    CInifile* m_suns_config{};
    CInifile* m_thunderbolt_collections_config{};
    CInifile* m_thunderbolts_config{};
    CInifile* m_sun_pos_config{};

    Fvector2 sun_hp[24];

    bool m_dynamic_sun_movement{};
    bool m_static_sun_movement{};

    void StartCalculateAsync();

    std::future<void> awaiter;
    bool async_started{};

    void nlc_rain_sync(); // NLC: once per frame, before the first rain draw
    u32 nlc_rain_sync_frame{u32(-1)};

private:
    CEnvDescriptor* create_descriptor(shared_str const& identifier, CInifile* config);
    CEnvDescriptor* create_descriptor_shoc(LPCSTR exec_tm, LPCSTR S);

    void load_weathers();
    void load_sun();
    void load_weather_effects();

    void create_mixer();
    void destroy_mixer();

    void load_level_specific_ambients();

    void lerp(float& current_weight);

public:
    SThunderboltDesc* thunderbolt_description(CInifile& config, shared_str const& section);
    SThunderboltCollection* thunderbolt_collection(CInifile* pIni, CInifile* thunderbolts, LPCSTR section);
    SThunderboltDesc* thunderbolt_description_shoc(CInifile* config, shared_str const& section);
    SThunderboltCollection* thunderbolt_collection_shoc(CInifile* pIni, LPCSTR section);
    SThunderboltCollection* thunderbolt_collection(xr_vector<SThunderboltCollection*>& collection, shared_str const& id);
    CLensFlareDescriptor* add_flare(xr_vector<CLensFlareDescriptor*>& collection, shared_str const& id);

public:
    float p_var_alt;
    float p_var_long;
    float p_min_dist;
    float p_tilt;
    float p_second_prop;
    float p_sky_color;
    float p_sun_color;
    float p_fog_color;
};

ENGINE_API extern Flags32 psEnvFlags;
ENGINE_API extern float psVisDistance;
extern ENGINE_API float ps_r_sunshafts_intensity;
extern ENGINE_API float ps_ssfx_sunshafts;
extern ENGINE_API BOOL ps_ssfx_effects_off; // NLC: Shaders tab master switch

// NLC: rain and wind ( docs/RAIN_CLOUDS_DESIGN.md, console in xr_ioc_cmd.cpp )
extern ENGINE_API float ps_nlc_wind_turn; // slow turn of the wind direction ( 0 = the weather file's direction )
extern ENGINE_API float ps_nlc_wind_gust_dir; // gust swing of the direction, degrees
extern ENGINE_API float ps_nlc_rain_pulse; // shower pulses of the rain strength ( 0 = flat )
extern ENGINE_API float ps_nlc_cloud_drift; // clouds drift with the wind ( 0 = the old fixed directions )
extern ENGINE_API float ps_nlc_cloud_speed; // .240: cloud drift speed multiplier ( 1 = default )
extern ENGINE_API float ps_nlc_wind_var; // R6: the wind strength rises and falls over minutes ( 0 = the weather file's )
extern ENGINE_API bool g_nlc_cloud_shadows_on; // K4: cloud shadows compiled in ( r4.cpp, SSFX_CLOUD_SHADOWS ); sun breaks need them

// NLC anomaly haze ( docs/ANOMALY_HAZE_DESIGN.md ): local volumetric haze around anomaly zones. Zones ( xrGame
// CCustomZone, section key nlc_haze = <profile> ) register here from their update on the main thread; the R4 haze pass
// ( phase_ssfx_haze ) reads the registry during render, which runs after the frame update on the same thread.
// Profiles: config\environment\anomaly_haze.ltx, re-read by ssfx_haze_reload.
struct ENGINE_API SNlcHazeProfile
{
    shared_str name;
    int shape{1}; // 0 sphere, 1 ground ( density thins upwards from the zone centre ), 2 fog that lies on the floor and creeps outwards, 3 cold air off a body ( nlc_haze_shape ), 4 gas over the fruit punch ( nlc_haze_gas )
    float radius_k{1.f}; // x zone CFORM sphere radius
    float radius_max{}; // m, upper limit of the volume's radius ( box zones have a sphere far larger than the room ), 0 = none
    float dist_max{}; // m, own draw distance below ssfx_haze_range ( faint volumes leave the limit to the others ), 0 = none
    float light_smooth{0.15f}; // s, smoothing of the zone light inside the haze ( short = flashes keep their edge )
    float height{1.f}; // m, ground shape: e-folding height
    float density{0.3f}; // extinction per metre at the core
    float falloff{1.5f}; // radial edge exponent
    float gas_reach{2.4f}, gas_top{1.3f}; // shape 4, m: radius of the pool, how high a wisp gets ( height = the layer )
    int gas_wisps{3}; // 0 .. 4
    Fvector albedo{0.6f, 0.6f, 0.6f};
    Fvector emissive{};
    float light_scatter{1.f}; // zone light ( idle + blowout ) scattered by the haze
    float sun_g{0.4f}; // Henyey-Greenstein anisotropy
    float noise_scale{0.7f}; // 1/m
    Fvector noise_drift{0.1f, 0.3f, 0.08f}; // m/s
    float noise_amount{0.7f};
    float fade_time{1.5f}; // s
    float light_range_k{1.6f}; // x the zone light's range inside the haze
    float ambient_k{1.f}, sun_k{1.f}, light_k{1.f}, emissive_k{1.f}; // per-profile light term multipliers ( x ssfx_haze_light )
    float blowout_density{2.f}; // x density at a blowout, decaying
    float blowout_light{3.f}; // x zone light at a blowout, decaying
    float blowout_time{1.5f}; // s, decay time of the blowout pulse
    bool keep_volumetric_light{}; // zone light keeps its volumetric flag while hazed
    xr_vector<shared_str> levels; // empty = every level
};

// One registered zone, as the haze pass sees it
struct ENGINE_API SNlcHazeZone
{
    u16 id{};
    shared_str zone_name;
    shared_str profile_name;
    int profile{-1};
    Fvector centre{};
    float radius{}; // zone CFORM sphere radius ( profile radius_k not applied )
    Fvector floor_p{}, floor_n{0.f, 1.f, 0.f}; // the ground under the zone, a plane: no haze below it
    bool floor{};
    float k{}; // fade 0..1
    float target{}; // fade target 0 / 1
    Fvector light_pos{};
    Fvector light_col{}; // smoothed ( ~0.15 s ), 0 = no light
    float light_range{}; // smoothed
    Fvector light_col_target{}; // as the zone set it this update
    float light_range_target{};
    float pulse{}; // blowout pulse 1 .. 0 ( exponential decay over the profile's blowout_time )
    float sun_vis{1.f}; // smoothed
    float sun_vis_target{1.f};
    float dist{}; // camera distance minus radius, set by nlc_haze_collect
    float vis{-1.f}; // share left by the draw limit, moves over 0.5 s; -1 = not placed yet ( takes its target at once )
    float dist_k{1.f}; // fade over the last 40 % of the draw distance
    // shapes 2 and 3, nlc_haze_shape: radius of the volume in m ( 0 = as the others ), height in m, density per m, m/s its pattern moves outwards, missing share of the sky light
    float shelter{}; // shape 1: 0 under the open sky .. 1 in a closed room, there the wind does not reach it
    float live_radius{}, live_height{0.2f}, live_density{}, live_creep{}, live_shade{};
    float out[8]{}, floor_depth{0.35f}; // shape 4, nlc_haze_reach
    float live_spread{1.f}, live_glow{1.f}; // shape 4: x the reach, light of the pool
    float leave{}; // > 0: what gave it off is gone, it spreads, sinks and thins out within so many s ( nlc_haze_leave )
};

// the volume's radius: zone sphere x radius_k, at most radius_max
IC float nlc_haze_radius(const SNlcHazeZone& z, const SNlcHazeProfile& p)
{
    if (z.live_radius > 0.f)
        return z.live_radius;
    const float R = z.radius * p.radius_k;
    return p.radius_max > 0.f ? std::min(R, p.radius_max) : R;
}

ENGINE_API extern int ps_ssfx_haze; // master switch ( saved ): 0 = pass skipped, zone lights keep their volumetric flag
ENGINE_API extern int ps_ssfx_haze_particles; // session: 0 = idle particles of hazed zones hidden

ENGINE_API int nlc_haze_profile_find(LPCSTR name); // -1 = unknown ( logged once )
ENGINE_API const SNlcHazeProfile* nlc_haze_profile_get(int idx);
ENGINE_API bool nlc_haze_profile_level_ok(int idx, LPCSTR level); // counts filtered zones
ENGINE_API void nlc_haze_reload(); // re-read the profiles file, re-resolve registered zones
// profile is applied only when the zone is not registered yet; afterwards the registry keeps its own ( reload-safe ) index
ENGINE_API void nlc_haze_set(u16 id, LPCSTR zone_name, LPCSTR profile, const Fvector& centre, float radius, bool on); // profile by name
ENGINE_API int nlc_haze_zone_profile(u16 id); // -1 = not registered
ENGINE_API void nlc_haze_light(u16 id, const Fvector& pos, const Fvector& colour, float range);
ENGINE_API void nlc_haze_sun(u16 id, float vis);
ENGINE_API void nlc_haze_floor(u16 id, const Fvector& p, const Fvector& n, bool found);
ENGINE_API void nlc_haze_shelter(u16 id, float shelter);
ENGINE_API void nlc_haze_shape(u16 id, float radius, float height, float density, float creep, float shade); // of this frame, height in m, density per m
ENGINE_API void nlc_haze_gas(u16 id, float density, float spread, float glow, float shade); // shape 4: x the profile's density, x its reach, light of the pool 0 .. 1
// shape 4: how far it may spread in eight directions ( the first along x, then towards z ), 1 / m, 0 = as far as it likes; m under the plane of the floor
ENGINE_API void nlc_haze_reach(u16 id, const float* out, float floor_depth);
ENGINE_API extern int ps_ssfx_haze_bodies; // saved: 1 = the cold air off frozen bodies is haze too, 0 = always particles
ENGINE_API void nlc_haze_pulse(u16 id); // blowout: density and zone light boost, decaying
ENGINE_API void nlc_haze_remove(u16 id);
ENGINE_API void nlc_haze_leave(u16 id, float seconds); // its owner is destroyed: the haze belongs to nobody from now on and drifts apart
ENGINE_API void nlc_haze_clear(); // level change
// Advances fades by dt, drops faded-out zones, returns the zones within max_dist of the camera ( nearest first ). At most
// limit zones are kept, counted in all directions, so turning the camera changes nothing; zones that enter or leave the
// limit fade over 0.5 s ( docs/ANOMALY_HAZE_DESIGN.md 21 )
ENGINE_API const xr_vector<SNlcHazeZone*>& nlc_haze_collect(float dt, float max_dist, u32 limit);
ENGINE_API void nlc_haze_dump(); // ssfx_haze_info

// NLC .216: impact events for puddle / water ripples ( ssfx_impacts binder ) and puddle splashes ( dxRainRender ): bullet
// hits on static geometry, physics contacts ( bolts, grenades, falling bodies ), explosions, footfalls. Any thread
// ( locked ). kind: 0 footfall, 1 bullet, 2 object, 3 explosion. Surfaces steeper than normal_y 0.7 and events further
// than 40 m from the camera are dropped; the same kind within 0.25 m and 0.2 s is merged ( rolling, bursts )
struct SNlcImpact
{
    Fvector pos{};
    float t0{}; // Device.fTimeGlobal
    float strength{}; // 0 = empty slot
    u32 kind{};
};
constexpr u32 NLC_IMPACT_MAX = 32;
ENGINE_API void nlc_impact_add(const Fvector& pos, float normal_y, u32 kind, float strength);
ENGINE_API u32 nlc_impacts_copy(SNlcImpact* out, u32 max); // events younger than 3 s
ENGINE_API void nlc_impact_clear(); // .218: level change

// NLC .52: particle lighting and soft fade ( docs/PARTICLE_LIGHTING_DESIGN.md ), config\environment\particle_light.ltx,
// loaded on first use, live through ssfx_ptcl_reload. Read by the renderer ( classes, weather light, torch ) and by
// the game ( grace after the auto-remove cut, soft release, zone default ).
struct SNlcPtclCfg
{
    float strength{1.f}; // x the console's ssfx_ptcl_env
    float ref_ambient{0.25f}, ref_sun{0.85f}; // clear-noon luminance of ambient + hemi and of the sun
    float ref_sky{0.5f}; // brightness of the ambient sky cube ( nlc_sky_ambient ) at which the hemi light counts in full, 0 = always
    float curve{2.f}, floor{0.03f}; // weather light ^ curve, never below floor
    float torch{1.f}; // player's torch on lit particles
    bool fog_fix{true}; // ADD / MUL modes fogged
    bool object_soft_stop_default{true}; // zones without object_particles_soft_stop
    u32 grace_ms{3000}; // B1: auto-removed effects of [particle_fade_grace]
    u32 release_ms{3000}, idle_release_ms{4000}; // B2: released objects, zone idle particles
    float release_dist{100.f}; // farther: destroyed at once
    u32 release_max{64}; // more released objects alive: destroyed at once
    // .53 end-of-life fade ( PARTICLE_LIGHTING_DESIGN.md 13 ): particles of [particle_fade_end] effects fade out over
    // min( end_fade_frac x kill age, end_fade_ms ) before their PAKillOld age; effects killed younger than
    // end_fade_min_age seconds ( flashes, sparks ) keep the cut
    u32 end_fade_ms{250};
    float end_fade_frac{0.35f};
    float end_fade_min_age{0.3f};
};
ENGINE_API const SNlcPtclCfg& nlc_ptcl_cfg(); // loads the file on first use
ENGINE_API u32 nlc_ptcl_cfg_gen(); // changes on every reload: cached classes resolve again
ENGINE_API void nlc_ptcl_reload(); // ssfx_ptcl_reload
// Emissive share of a particle effect, 0 = lit ( dims at night ) .. 1 = emissive. effect / group name prefix, then exact
// texture ( first of a comma list ), then the first keyword found in the texture name, then the shader's default
ENGINE_API float nlc_ptcl_class(LPCSTR effect, LPCSTR shader, LPCSTR texture);
ENGINE_API u32 nlc_ptcl_grace_ms(LPCSTR effect); // 0 = keep the hard cut at the time limit
ENGINE_API bool nlc_ptcl_fade_end(LPCSTR effect); // .53: effect ( .pe name ) listed in [particle_fade_end], longest prefix wins
ENGINE_API int nlc_ptcl_released_add(int delta); // released particle objects alive now ( returns the new count )
ENGINE_API void nlc_ptcl_dump(); // ssfx_ptcl_info: config, class counts, textures that fell to a shader default
