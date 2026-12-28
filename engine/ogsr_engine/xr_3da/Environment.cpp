#include "stdafx.h"

#include "render.h"

#include "Environment.h"
#include "nlc_tendrils.h" // NLC
#include "nlc_fx.h" // NLC
#include "nlc_lens.h" // NLC
#include "nlc_prints.h" // NLC
#include "xr_efflensflare.h"
#include "rain.h"
#include "thunderbolt.h"
#include "xrHemisphere.h"
#include "perlin.h"

#include "xr_input.h"

//#include "resourcemanager.h"

#include "IGame_Level.h"

//#include "D3DUtils.h"
#include "../xrcore/xrCore.h"

#include "../Include/xrRender/EnvironmentRender.h"
#include "../Include/xrRender/LensFlareRender.h"
#include "../Include/xrRender/RainRender.h"
#include "../Include/xrRender/ThunderboltRender.h"

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
ENGINE_API float psVisDistance = 1.0f;
static const float MAX_NOISE_FREQ = 0.03f;

//#define WEATHER_LOGGING

// real WEATHER->WFX transition time
#define WFX_TRANS_TIME 5.f

const float MAX_DIST_FACTOR = 0.95f;

//////////////////////////////////////////////////////////////////////////
// environment
CEnvironment::CEnvironment()
{
    USED_COP_WEATHER = FS.path_exist(fsgame::game_weathers);

    m_last_weather_shift = 0;
    bNeed_re_create_env = FALSE;
    b_wfx = false;
    Current[0] = nullptr;
    Current[1] = nullptr;
    CurrentWeather = nullptr;
    CurrentWeatherName = nullptr;
    eff_Rain = nullptr;
    eff_LensFlare = nullptr;
    eff_Thunderbolt = nullptr;
    OnDeviceCreate();

    fGameTime = 0.f;
    fTimeFactor = 12.f;

    wind_strength_factor = 0.f;
    wind_gust_factor = 0.f;
	wetness_factor = 0.f;
    wind_blast_strength = 0.f;
    wind_blast_direction.set(1.f, 0.f, 0.f);

    wind_blast_strength_start_value = 0.f;
    wind_blast_strength_stop_value = 0.f;

    wind_anim = {0.0f, 0.0f};

    // fill clouds hemi verts & faces
    const Fvector* verts;
    CloudsVerts.resize(xrHemisphereVertices(2, verts));
    CopyMemory(&CloudsVerts.front(), verts, CloudsVerts.size() * sizeof(Fvector));
    const u16* indices;
    CloudsIndices.resize(xrHemisphereIndices(2, indices));
    CopyMemory(&CloudsIndices.front(), indices, CloudsIndices.size() * sizeof(u16));

    // perlin noise
    PerlinNoise1D = xr_new<CPerlinNoise1D>(Random.randI(0, 0xFFFF));
    PerlinNoise1D->SetOctaves(2);
    PerlinNoise1D->SetAmplitude(0.66666f);

    if (USED_COP_WEATHER)
    {
        string_path file_name;
        m_ambients_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\ambients.ltx"), TRUE, TRUE, FALSE);
        m_sound_channels_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\sound_channels.ltx"), TRUE, TRUE, FALSE);
        m_effects_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\effects.ltx"), TRUE, TRUE, FALSE);
        m_suns_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\suns.ltx"), TRUE, TRUE, FALSE);
        m_thunderbolt_collections_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\thunderbolt_collections.ltx"), TRUE, TRUE, FALSE);
        m_thunderbolts_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\thunderbolts.ltx"), TRUE, TRUE, FALSE);

        m_static_sun_movement = FS.exist(fsgame::game_configs, "environment\\sun_positions.ltx");
        if (m_static_sun_movement)
            m_sun_pos_config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\sun_positions.ltx"), TRUE, TRUE, FALSE);

        CInifile* config = xr_new<CInifile>(FS.update_path(file_name, fsgame::game_configs, "environment\\environment.ltx"), TRUE, TRUE, FALSE);
        m_dynamic_sun_movement = READ_IF_EXISTS(config, r_bool, "environment", "dynamic_sun_movement", true);

        // params
        p_var_alt = deg2rad(config->r_float("environment", "altitude"));
        p_var_long = deg2rad(config->r_float("environment", "delta_longitude"));
        p_min_dist = _min(.95f, config->r_float("environment", "min_dist_factor"));
        p_tilt = deg2rad(config->r_float("environment", "tilt"));
        p_second_prop = config->r_float("environment", "second_propability");
        clamp(p_second_prop, 0.f, 1.f);
        p_sky_color = config->r_float("environment", "sky_color");
        p_sun_color = config->r_float("environment", "sun_color");
        p_fog_color = config->r_float("environment", "fog_color");

        xr_delete(config);
    }
    else
    {
        // params
        p_var_alt = deg2rad(pSettings->r_float("thunderbolt_common", "altitude"));
        p_var_long = deg2rad(pSettings->r_float("thunderbolt_common", "delta_longitude"));
        p_min_dist = _min(.95f, pSettings->r_float("thunderbolt_common", "min_dist_factor"));
        p_tilt = deg2rad(pSettings->r_float("thunderbolt_common", "tilt"));
        p_second_prop = pSettings->r_float("thunderbolt_common", "second_propability");
        clamp(p_second_prop, 0.f, 1.f);
        p_sky_color = pSettings->r_float("thunderbolt_common", "sky_color");
        p_sun_color = pSettings->r_float("thunderbolt_common", "sun_color");
        p_fog_color = pSettings->r_float("thunderbolt_common", "fog_color");
    }
}

CEnvironment::~CEnvironment()
{
    xr_delete(PerlinNoise1D);

    OnDeviceDestroy();

    if (m_ambients_config)
        CInifile::Destroy(m_ambients_config);

    if (m_sound_channels_config)
        CInifile::Destroy(m_sound_channels_config);

    if (m_effects_config)
        CInifile::Destroy(m_effects_config);

    if (m_suns_config)
        CInifile::Destroy(m_suns_config);

    if (m_thunderbolt_collections_config)
        CInifile::Destroy(m_thunderbolt_collections_config);

    if (m_thunderbolts_config)
        CInifile::Destroy(m_thunderbolts_config);

    if (m_sun_pos_config)
        CInifile::Destroy(m_sun_pos_config);

    destroy_mixer();
}

void CEnvironment::Invalidate()
{
    b_wfx = false;
    Current[0] = nullptr;
    Current[1] = nullptr;
    if (eff_LensFlare)
        eff_LensFlare->Invalidate();
    if (eff_Rain)
        eff_Rain->InvalidateState();
}

float CEnvironment::TimeDiff(float prev, float cur)
{
    if (prev > cur)
        return (DAY_LENGTH - prev) + cur;
    else
        return cur - prev;
}

float CEnvironment::TimeWeight(float val, float min_t, float max_t)
{
    float weight = 0.f;
    float length = TimeDiff(min_t, max_t);
    if (!fis_zero(length, EPS))
    {
        if (min_t > max_t)
        {
            if ((val >= min_t) || (val <= max_t))
                weight = TimeDiff(min_t, val) / length;
        }
        else
        {
            if ((val >= min_t) && (val <= max_t))
                weight = TimeDiff(min_t, val) / length;
        }
        clamp(weight, 0.f, 1.f);
    }
    return weight;
}

void CEnvironment::ChangeGameTime(float game_time) { fGameTime = NormalizeTime(fGameTime + game_time); };

void CEnvironment::SetGameTime(float game_time, float time_factor)
{
    if (b_wfx)
        wfx_time -= TimeDiff(fGameTime, game_time);

    fGameTime = game_time;
    fTimeFactor = time_factor;
}

float CEnvironment::NormalizeTime(float tm)
{
    if (tm < 0.f)
        return tm + DAY_LENGTH;
    else if (tm > DAY_LENGTH)
        return tm - DAY_LENGTH;
    else
        return tm;
}

void CEnvironment::SetWeather(const shared_str& name, const bool forced)
{
    //.	static BOOL bAlready = FALSE;
    //.	if(bAlready)	return;
    if (!name.empty())
    {
        //.		bAlready = TRUE;
        EnvsMapIt it = WeatherCycles.find(name);
        if (it == WeatherCycles.end())
        {
            Msg("! Invalid weather name: %s", name.c_str());
            return;
        }
        R_ASSERT(it != WeatherCycles.end(), "Invalid weather name.", *name);
        CurrentName = it->first;
        if (forced)
        {
            Invalidate();
            if (Device.fTimeGlobal < wetness_reset_window) // NLC: weather restored after a level / save load ( first forced set only )
            {
                wetness_reset_pending = true;
                wetness_reset_window = 0.f;
                Msg("~ [wetness] reset re-armed by the weather restore [%s]", name.c_str());
            }
        }
        if (!b_wfx)
        {
            PrevWeatherName = (forced || CurrentWeatherName.empty()) ? it->first : CurrentWeatherName;
            CurrentWeatherName = it->first;

            CurrentWeather = &it->second;
        }
        if (forced)
        {
            SelectEnvs(fGameTime);
        }
#ifdef WEATHER_LOGGING
        Msg("Starting Cycle: %s [%s] @ [%.6f]", *name, forced ? "forced" : "deferred", fGameTime);
#endif
    }
    else
    {
        FATAL("! Empty weather name");
    }
}

bool CEnvironment::SetWeatherFX(const shared_str& name)
{
    if (b_wfx)
        return false;
    if (!name.empty())
    {
        EnvsMapIt it = WeatherFXs.find(name);
        R_ASSERT(it != WeatherFXs.end(), "Invalid weather effect name.", *name);
        EnvVec* PrevWeather = CurrentWeather;
        VERIFY(PrevWeather);
        CurrentWeather = &it->second;
        CurrentWeatherName = it->first;

        float rewind_tm = WFX_TRANS_TIME * fTimeFactor;
        float start_tm = fGameTime + rewind_tm;
        float current_length;
        if (Current[0]->exec_time > Current[1]->exec_time)
        {
            current_length = (DAY_LENGTH - Current[0]->exec_time) + Current[1]->exec_time;
        }
        else
        {
            current_length = Current[1]->exec_time - Current[0]->exec_time;
        }

        std::sort(CurrentWeather->begin(), CurrentWeather->end(), sort_env_etl_pred);
        CEnvDescriptor* C0 = CurrentWeather->at(0);
        CEnvDescriptor* C1 = CurrentWeather->at(1);
        CEnvDescriptor* CE = CurrentWeather->at(CurrentWeather->size() - 2);
        CEnvDescriptor* CT = CurrentWeather->at(CurrentWeather->size() - 1);
        C0->copy(*Current[0]);
        C0->exec_time = NormalizeTime(fGameTime - ((rewind_tm / TimeDiff(fGameTime, Current[1]->exec_time)) * current_length - rewind_tm));
        C1->copy(*Current[1]);
        C1->exec_time = NormalizeTime(start_tm);
        for (EnvIt t_it = CurrentWeather->begin() + 2; t_it != CurrentWeather->end() - 1; ++t_it)
        {
            (*t_it)->exec_time = NormalizeTime(start_tm + (*t_it)->exec_time_loaded);
        }
        SelectEnvs(PrevWeather, wfx_end_desc[0], wfx_end_desc[1], CE->exec_time);
        CT->copy(*wfx_end_desc[0]);
        CT->exec_time = NormalizeTime(CE->exec_time + rewind_tm);
        wfx_time = TimeDiff(fGameTime, CT->exec_time);
        b_wfx = true;

        // sort wfx envs
        std::sort(CurrentWeather->begin(), CurrentWeather->end(), sort_env_pred);

        Current[0] = C0;
        Current[1] = C1;
#ifdef WEATHER_LOGGING
        Msg("Starting WFX: '%s' - %3.2f sec. GameTime: %3.2f", *name, wfx_time, fGameTime);
        for (EnvIt l_it = CurrentWeather->begin(); l_it != CurrentWeather->end(); l_it++)
            Msg(". Env: '%s' Tm: %3.2f", (*l_it)->m_identifier.c_str(), (*l_it)->exec_time);
#endif
    }
    else
    {
        FATAL("! Empty weather effect name");
    }
    return true;
}

bool CEnvironment::SetWeatherFXFromTime(const shared_str& name, const float time)
{
    float _fGameTime = fGameTime;
    fGameTime = NormalizeTime(fGameTime - time);
    bool res = SetWeatherFX(name);
    fGameTime = _fGameTime;
    if (!res)
        return false;
    wfx_time -= time;
    // Effect is resumed mid-way (after loading a save): pick its keyframes for the real time,
    // otherwise the sky would blend from the pre-effect state to whatever keyframe is current.
    if (time > 0.f)
        SelectEnvs(CurrentWeather, Current[0], Current[1], fGameTime);
#ifdef WEATHER_LOGGING
    Msg("Started WFX from time[%3.2f]: '%s' - %3.2f sec", time, *name, wfx_time);
    for (EnvIt l_it = CurrentWeather->begin(); l_it != CurrentWeather->end(); l_it++)
        Msg(". Env: '%s' Tm: %3.2f", (*l_it)->m_identifier.c_str(), (*l_it)->exec_time);
#endif
    return true;
}

void CEnvironment::StopWeatherFX()
{
    // wfx_end_desc is only valid while an effect is playing: scripts may call this after a forced SetWeather already dropped the effect.
    if (!b_wfx)
        return;

    VERIFY(CurrentCycleName.size());
    b_wfx = false;
    SetWeather(CurrentName, false);
    Current[0] = wfx_end_desc[0];
    Current[1] = wfx_end_desc[1];
#ifdef WEATHER_LOGGING
    Msg("WFX - end. Weather: '%s' Desc: '%s'/'%s' GameTime: %3.2f", CurrentWeatherName.c_str(), Current[0]->m_identifier.c_str(), Current[1]->m_identifier.c_str(), fGameTime);
#endif
}

IC bool lb_env_pred(const CEnvDescriptor* x, float val) { return x->exec_time < val; }

void CEnvironment::SelectEnv(EnvVec* envs, CEnvDescriptor*& e, float gt)
{
    EnvIt env = std::lower_bound(envs->begin(), envs->end(), gt, lb_env_pred);
    if (env == envs->end())
    {
        e = envs->front();
    }
    else
    {
        e = *env;
    }
    e->on_prepare();
}

void CEnvironment::SelectEnvs(EnvVec* envs, CEnvDescriptor*& e0, CEnvDescriptor*& e1, float gt)
{
    EnvIt env = std::lower_bound(envs->begin(), envs->end(), gt, lb_env_pred);
    if (env == envs->end())
    {
        e0 = *(envs->end() - 1);
        e1 = envs->front();
    }
    else
    {
        e1 = *env;
        if (env == envs->begin())
            e0 = *(envs->end() - 1);
        else
            e0 = *(env - 1);
    }

    e0->on_prepare();
    e1->on_prepare();
}

void CEnvironment::SelectEnvs(float gt)
{
    VERIFY(CurrentWeather);
#ifdef WEATHER_LOGGING
    Msg("CEnvironment::SelectEnvs called gt [%.6f]",gt);
#endif
    if ((Current[0] == Current[1]) && (Current[0] == nullptr))
    {
#ifdef WEATHER_LOGGING
        Msg("CEnvironment::SelectEnvs Current[0] == nullptr");
#endif
        VERIFY(!bWFX);
        // first or forced start
        SelectEnvs(CurrentWeather, Current[0], Current[1], gt);
        m_last_weather_shift = Device.dwFrame;
        g_pGameLevel->OnChangeCurrentWeather(Current[0]->m_identifier.c_str());
    }
    else
    {
#ifdef WEATHER_LOGGING
        Msg("CEnvironment::SelectEnvs [0] <%s> [1] <%s> [0]->exec_time [%.6f] [1]->exec_time [%.6f]", Current[0]->m_identifier.c_str(),
            Current[1]->m_identifier.c_str(), Current[0]->exec_time, Current[1]->exec_time);
#endif
        bool bSelect;

        if (Current[0]->exec_time > gt && Current[1]->exec_time > gt)
        {
            SetWeather(CurrentWeatherName, true);
            return;
        }
        else if (Current[0]->exec_time > Current[1]->exec_time)
        {
            // terminator
            bSelect = (gt > Current[1]->exec_time) && (gt < Current[0]->exec_time);
        }
        else
        {
            bSelect = (gt > Current[1]->exec_time);
        }

        if (bSelect)
        {
            if (Current[0])
            {
                Current[0]->on_unload();
            }

            Current[0] = Current[1];
            SelectEnv(CurrentWeather, Current[1], gt);
            m_last_weather_shift = Device.dwFrame;
            g_pGameLevel->OnChangeCurrentWeather(Current[0]->m_identifier.c_str());
#ifdef WEATHER_LOGGING
            Msg("Weather: '%s' Desc: '%s' Time: %3.2f/%3.2f", CurrentWeatherName.c_str(), Current[1]->m_identifier.c_str(), Current[1]->exec_time, fGameTime);
#endif
        }
    }
}

void CEnvironment::lerp(float& current_weight)
{
    if (b_wfx && (wfx_time <= 0.f))
        StopWeatherFX();

    SelectEnvs(fGameTime);
    VERIFY(Current[0] && Current[1]);

    current_weight = TimeWeight(fGameTime, Current[0]->exec_time, Current[1]->exec_time);

    // modifiers
    CEnvModifier EM;
    EM.far_plane = 0;
    EM.fog_color.set(0, 0, 0);
    EM.fog_density = 0;
    EM.ambient.set(0, 0, 0);
    EM.sky_color.set(0, 0, 0);
    EM.hemi_color.set(0, 0, 0);
    EM.use_flags.zero();

    const Fvector& view = Device.vCameraPosition;
    float mpower = 0;
    for (auto& Modifier : Modifiers)
        mpower += EM.sum(Modifier, view);

    extern bool editor_weather_no_mixer;

    if (editor_weather_no_mixer)
        current_weight = 0;

    // final lerp
    CurrentEnv->lerp(this, *Current[0], *Current[1], current_weight, EM, mpower);
}

// NLC: rain and wind ( docs/RAIN_CLOUDS_DESIGN.md 4 ). All weather sections share wind_direction 90, so the wind turns
// here as a function of the absolute game time: a slow turn ( +-180 deg over ~9 game hours ) plus a drift ( +-25 deg
// over ~50 game minutes ) and a real-time gust swing. Showers pulse the same way. Deterministic from the game time:
// nothing to save, and a reload shows the same wind.
ENGINE_API float ps_nlc_wind_turn{1.f};
ENGINE_API float ps_nlc_wind_gust_dir{8.f};
ENGINE_API float ps_nlc_rain_pulse{1.f};
ENGINE_API float ps_nlc_cloud_drift{1.f};
ENGINE_API float ps_nlc_wind_var{1.f}; // batch C R6 ( docs/RAIN_CLOUDS_DESIGN.md 5.3 )
ENGINE_API float ps_nlc_cloud_speed{0.85f}; // .240: cloud drift speed multiplier ( console cloud_speed )
ENGINE_API bool g_nlc_cloud_shadows_on{}; // batch C K4, set by the renderer with its shader options

namespace
{
// hash -> -1 .. 1
float nlc_hash_s(s64 i, u32 seed)
{
    u32 h = u32(i) * 0x9E3779B1u ^ u32(i >> 32) * 0x7FEB352Du ^ seed * 0x85EBCA77u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return float(h & 0xFFFFFF) / float(0xFFFFFF) * 2.f - 1.f;
}

// smooth value noise in -1 .. 1, one knot per unit of t
float nlc_vnoise(double t, u32 seed)
{
    const double fl = std::floor(t);
    const s64 i = s64(fl);
    const float f = float(t - fl);
    const float s = f * f * (3.f - 2.f * f);
    return nlc_hash_s(i, seed) + (nlc_hash_s(i + 1, seed) - nlc_hash_s(i, seed)) * s;
}
} // namespace

void CEnvironment::nlc_weather_dyn(CEnvDescriptorMixer& E)
{
    const bool known = nlc_game_time >= 0.0;
    const double tg = known ? nlc_game_time : 0.0;

    // R6 ( 5.3 ): the strength breathes around the weather's value, lulls and freshening over ~25 and ~4 game minutes
    // ( x 0.65 ~ 1.35 ); a calm hour ( fog ) stays calm. Before every other use of the velocity this frame
    if (known && ps_nlc_wind_var > 0.f && !ps_ssfx_effects_off)
    {
        const float k = 1.f + ps_nlc_wind_var * (0.25f * nlc_vnoise(tg / (25.0 * 60.0), 71u) + 0.1f * nlc_vnoise(tg / (4.0 * 60.0), 73u));
        E.wind_velocity = std::clamp(E.wind_velocity * k, 0.f, 1000.f);
    }
    const float vel = std::clamp(E.wind_velocity * 0.001f, 0.f, 1.f);

    // Wind direction: the slow turn goes into wind_direction ( trees, grass, rain map, clouds ); the fast real-time gust
    // swing only into the rain drops ( Rain.cpp ): shaders that project world positions on the direction ( puddle
    // wavelets ) would sweep with it
    nlc_wind_dir_base = E.wind_direction;
    float offset = 0.f;
    if (known && ps_nlc_wind_turn > 0.f && !ps_ssfx_effects_off)
    {
        offset = PI * nlc_vnoise(tg / (9.0 * 3600.0), 11u) + deg2rad(25.f) * nlc_vnoise(tg / (50.0 * 60.0), 23u);
        offset *= ps_nlc_wind_turn;
    }
    nlc_wind_offset = offset;
    E.wind_direction = angle_normalize(E.wind_direction + offset);

    nlc_wind_gust_offset = 0.f;
    if (ps_nlc_wind_gust_dir > 0.f && !ps_ssfx_effects_off)
    {
        const float t = Device.fTimeGlobal;
        nlc_wind_gust_offset = deg2rad(ps_nlc_wind_gust_dir) * (0.3f + 0.7f * vel) * (0.6f * _sin(t * 0.37f + 1.3f) + 0.4f * _sin(t * 0.91f + 0.2f));
    }

    // Horizontal direction the drops drift to: the rain axis is setHP( -wind_direction, pitch - PI/2 ) ( Rain.cpp ), its
    // horizontal part is sin( pitch ) x setHP( -wind_direction, 0 ); the drops are born upwind ( CEffect_Rain::Prepare )
    nlc_downwind.setHP(-E.wind_direction, 0.f);

    // Shower pulses ( x 0.5 ~ 1.5 around the weather's strength )
    float pulse = 1.f;
    if (known && ps_nlc_rain_pulse > 0.f && E.rain_density > 0.f && !ps_ssfx_effects_off)
        pulse = 1.f + ps_nlc_rain_pulse * (0.35f * nlc_vnoise(tg / (18.0 * 60.0), 37u) + 0.15f * nlc_vnoise(tg / (4.0 * 60.0), 41u));
    nlc_rain_pulse = pulse;
    nlc_rain_density_base = E.rain_density;
    E.nlc_rain_raw = std::clamp(E.nlc_rain_raw * pulse, 0.f, 3.f);
    E.rain_density = std::clamp(E.rain_density * pulse, 0.f, 1.f);
}

// K4 ( 5.4 ): the sun of a sun-break section shines only with the cloud shadows compiled in ( they hide all but the
// gaps; without them that section keeps its sunless overcast ). odds < 1: open only part of the time, a ~1.5 game-hour
// noise below the odds, with soft edges ( rain: rare sun showers )
float CEnvironment::nlc_sun_breaks_gate(const float odds) const
{
    if (!g_nlc_cloud_shadows_on || ps_ssfx_effects_off)
        return 0.f;
    if (odds >= 0.999f)
        return 1.f;
    if (odds <= 0.001f || nlc_game_time < 0.0)
        return 0.f;
    const float u = 0.5f + 0.5f * nlc_vnoise(nlc_game_time / (90.0 * 60.0), 67u);
    const float t = std::clamp((u - (odds - 0.08f)) / 0.16f, 0.f, 1.f);
    return 1.f - t * t * (3.f - 2.f * t);
}

// Cloud texture offsets ( clouds.vs, ssfx_cloud_shadows.h ): integrated per frame, so the drift may turn with the wind
// without the texture jumping. The upstream speeds ( cloudconfig.h CLOUD_SPEED0 / 1 at timers.z = t / 10 ) are kept;
// layer 1 drifts 22.5 deg off layer 0 as before. Headings follow setHP: dir( h ) = ( -sin h, cos h ) in x / z. The dome
// is drawn with rotateY( sky_rotation ), which maps dir( h ) to dir( h - sky_rotation ), so a world heading H is the
// dome heading H + sky_rotation. A texture offset moves the pattern the other way: offset rate = -dir( h ).
void CEnvironment::nlc_clouds_update()
{
    static u32 frame = u32(-1);
    if (frame == Device.dwFrame || !CurrentEnv)
        return;
    frame = Device.dwFrame;

    const float dt = std::min(Device.fTimeDelta, 0.25f) * 0.1f;
    Fvector2 d0, d1;
    if (ps_nlc_cloud_drift > 0.f && !ps_ssfx_effects_off)
    {
        // upper winds veer ( clockwise from above = decreasing h ): 20 deg for the low layer, 42.5 deg for the high one
        const float vel = std::clamp(CurrentEnv->wind_velocity * 0.001f, 0.f, 1.f);
        // weak wind slower, strong faster. .240 ( test: the low clouds raced over a moderate ground wind once batch C gave
        // cloudy middays ~500 ): 0.7 + 0.6 x wind -> 0.35 + 0.5 x wind, about 40 % slower at 500; x cloud_speed
        const float k = (0.35f + 0.5f * vel) * ps_nlc_cloud_speed;
        const float h_dome = std::atan2(-nlc_downwind.x, nlc_downwind.z) + CurrentEnv->sky_rotation;
        const float h0 = h_dome - deg2rad(20.f), h1 = h_dome - deg2rad(42.5f);
        d0.set(std::sin(h0) * k, -std::cos(h0) * k);
        d1.set(std::sin(h1) * k, -std::cos(h1) * k);
    }
    else
    {
        // upstream: wd.setHP( PI/4 ) and setHP( PI/4 + PI/8 ) as x / z
        d0.set(-_sin(PI_DIV_4), _cos(PI_DIV_4));
        d1.set(-_sin(PI_DIV_4 + PI_DIV_8), _cos(PI_DIV_4 + PI_DIV_8));
    }
    // Integrated wind drift ( screenspace_wind.h breeze / grass flow, ssfx_water.ps wind layer ): by the real frame time,
    // as timers.x advances
    {
        const double fdt = Device.fTimeDelta;
        const double wd = CurrentEnv->wind_direction;
        const double wv = std::clamp(CurrentEnv->wind_velocity * 0.001f, 0.f, 1.f);
        nlc_wind_int_old = nlc_wind_int;
        nlc_wind_acc[0] += std::cos(wd) * fdt;
        nlc_wind_acc[1] += std::sin(wd) * fdt;
        nlc_wind_acc[2] += std::cos(wd) * wv * fdt;
        nlc_wind_acc[3] += std::sin(wd) * wv * fdt;
        nlc_wind_scroll_acc = std::fmod(nlc_wind_scroll_acc + wv * fdt, 65536.0); // NLC ( SSS 24 ): along the wind, any direction
        nlc_wind_scroll = float(nlc_wind_scroll_acc);
        // wrapped at 2^16 s: the shaders scale it by <= 4 x 0.032 / m, a jump once in ~18 h of play
        for (double& a : nlc_wind_acc)
            a = std::fmod(a, 65536.0);
        nlc_wind_int.set(float(nlc_wind_acc[0]), float(nlc_wind_acc[1]), float(nlc_wind_acc[2]), float(nlc_wind_acc[3]));
    }

    constexpr float speed0 = 2.f * 0.05f, speed1 = 2.f * 0.025f; // cloudconfig.h
    auto wrap = [](float v) { return v - std::floor(v); };
    nlc_cloud_ofs.x = wrap(nlc_cloud_ofs.x + d0.x * dt * speed0);
    nlc_cloud_ofs.y = wrap(nlc_cloud_ofs.y + d0.y * dt * speed0);
    nlc_cloud_ofs.z = wrap(nlc_cloud_ofs.z + d1.x * dt * speed1);
    nlc_cloud_ofs.w = wrap(nlc_cloud_ofs.w + d1.y * dt * speed1);
}

// NLC: sky openness above the camera for the fog sky-access gate ( docs/FOG_DESIGN.md, render: ssfx_fog_gate.y ).
// Static-geometry ray tests ( 50 m, like the ROS hemi of objects ) from the camera in 21 upper-hemisphere directions,
// weighted by their height ( cosine ), 3 per frame with a ray cache each; all at once after a reset or a camera jump.
namespace
{
constexpr u32 nlc_fog_rays = 21;
Fvector nlc_fog_dirs[nlc_fog_rays];
float nlc_fog_weight[nlc_fog_rays];
bool nlc_fog_open[nlc_fog_rays];
collide::ray_cache nlc_fog_cache[nlc_fog_rays];
u32 nlc_fog_next{};
bool nlc_fog_dirs_ready{};
Fvector nlc_fog_last_cam{};

void nlc_fog_init_dirs()
{
    u32 n = 0;
    nlc_fog_dirs[n++].set(0.f, 1.f, 0.f);
    const float elev[3] = {deg2rad(70.f), deg2rad(45.f), deg2rad(20.f)};
    const u32 count[3] = {4, 8, 8};
    for (u32 r = 0; r < 3; ++r)
    {
        for (u32 a = 0; a < count[r]; ++a)
        {
            const float yaw = PI_MUL_2 * (float(a) + 0.5f * float(r & 1)) / float(count[r]);
            nlc_fog_dirs[n++].set(_cos(elev[r]) * _sin(yaw), _sin(elev[r]), _cos(elev[r]) * _cos(yaw));
        }
    }
    for (u32 i = 0; i < nlc_fog_rays; ++i)
    {
        nlc_fog_dirs[i].normalize();
        nlc_fog_weight[i] = nlc_fog_dirs[i].y;
        nlc_fog_open[i] = true;
    }
    nlc_fog_dirs_ready = true;
}
} // namespace

void CEnvironment::nlc_update_fog_sky_open()
{
    if (!nlc_fog_dirs_ready)
        nlc_fog_init_dirs();

    const Fvector cam = Device.vCameraPosition;
    const bool jump = nlc_fog_last_cam.distance_to_sqr(cam) > 25.f; // 5 m in one frame: teleport, level or save load
    nlc_fog_last_cam = cam;

    const bool all = fog_sky_reset || jump;
    const u32 count = all ? nlc_fog_rays : 3;
    if (fog_sky_reset) // new level: the caches hold triangles of the previous one ( a cache hit never re-tests )
        for (auto& cache : nlc_fog_cache)
            cache = collide::ray_cache{};
    for (u32 k = 0; k < count; ++k)
    {
        u32 i = k;
        if (!all)
        {
            i = nlc_fog_next;
            nlc_fog_next = (nlc_fog_next + 1) % nlc_fog_rays;
        }
        nlc_fog_open[i] = !g_pGameLevel->ObjectSpace.RayTest(cam, nlc_fog_dirs[i], 50.f, collide::rqtStatic, &nlc_fog_cache[i], nullptr);
    }

    float sum = 0.f, wsum = 0.f;
    for (u32 i = 0; i < nlc_fog_rays; ++i)
    {
        sum += nlc_fog_open[i] ? nlc_fog_weight[i] : 0.f;
        wsum += nlc_fog_weight[i];
    }
    fog_sky_open_raw = sum / wsum;

    if (all)
    {
        fog_sky_open = fog_sky_open_raw;
        fog_sky_reset = false;
    }
    else
        fog_sky_open += (fog_sky_open_raw - fog_sky_open) * (1.f - std::exp(-Device.fTimeDelta / 0.35f));
}

void CEnvironment::OnFrame()
{
    if (!g_pGameLevel)
        return;

    ZoneScoped;

    nlc_update_fog_sky_open(); // NLC

    wind_anim_old = wind_anim;

    // Limit min at 200 to avoid slow-mo at extremly low speed.
    float WindVel = std::max(CurrentEnv->wind_velocity, 200.f) * 0.001f;
    float WindDir = -CurrentEnv->wind_direction + PI_DIV_2;
    Fvector2 WDir = {_cos(WindDir), _sin(WindDir)};
    wind_anim.x += WindVel * WDir.x * Device.fTimeDelta;
    wind_anim.y += WindVel * WDir.y * Device.fTimeDelta;
    wind_anim.z += clampr(WindVel * 1.33f, 0.0f, 1.0f) * Device.fTimeDelta;

    float current_weight;
    lerp(current_weight);
    nlc_clouds_update(); // NLC: after the wind of this frame

    const bool dyn_sun = USED_COP_WEATHER ? m_dynamic_sun_movement : Core.Features.test(xrCore::Feature::dynamic_sun_movement);

    if (m_static_sun_movement)
        calculate_config_sun_dir();
    else if (dyn_sun)
        calculate_dynamic_sun_dir();

    PerlinNoise1D->SetFrequency(wind_gust_factor * MAX_NOISE_FREQ);
    wind_strength_factor = clampr(PerlinNoise1D->GetContinious(Device.fTimeGlobal) + 0.5f, 0.f, 1.f);

    shared_str l_id = (current_weight < 0.5f) ? Current[0]->lens_flare_id : Current[1]->lens_flare_id;
    eff_LensFlare->OnFrame(l_id);

    shared_str t_id = (current_weight < 0.5f) ? Current[0]->tb_id : Current[1]->tb_id;
    eff_Thunderbolt->OnFrame(t_id, CurrentEnv->bolt_period, CurrentEnv->bolt_duration);

    eff_Rain->OnFrame();

    m_pRender->OnFrame(*this);
}

extern bool editor_override_sun_position;

void CEnvironment::calculate_config_sun_dir() const
{
    if (editor_override_sun_position)
        return;

    const float current_time = fGameTime / (DAY_LENGTH / 24);
    const int weather_time = iFloor(current_time);
    const float s_weight = current_time - weather_time;

    const float s_alt = sun_hp[weather_time].x;
    const float s_long = sun_hp[weather_time].y;
    float real_sun_alt, real_sun_long;

    if (s_weight > 0)
    {
        int next_hour = weather_time == 23 ? 0 : weather_time + 1;

        float s_alt2 = sun_hp[next_hour].x;
        float s_long2 = sun_hp[next_hour].y;

        real_sun_alt = _lerp(s_alt, s_alt2, s_weight);
        real_sun_long = _lerp(s_long, s_long2, s_weight);
    }
    else
    {
        real_sun_alt = s_alt;
        real_sun_long = s_long;
    }

    R_ASSERT(_valid(real_sun_alt));
    R_ASSERT(_valid(real_sun_long));
    CurrentEnv->sun_dir.setHP(deg2rad(real_sun_alt), deg2rad(real_sun_long));
    R_ASSERT(_valid(CurrentEnv->sun_dir));
}

void CEnvironment::calculate_dynamic_sun_dir() const
{
    float g = (360.0f / 365.25f) * (180.0f + fGameTime / DAY_LENGTH);

    g = deg2rad(g);

    //	Declination
    float D = 0.396372f - 22.91327f * _cos(g) + 4.02543f * _sin(g) - 0.387205f * _cos(2 * g) + 0.051967f * _sin(2 * g) - 0.154527f * _cos(3 * g) + 0.084798f * _sin(3 * g);

    //	Now calculate the time correction for solar angle:
    float TC = 0.004297f + 0.107029f * _cos(g) - 1.837877f * _sin(g) - 0.837378f * _cos(2 * g) - 2.340475f * _sin(2 * g);

    //	IN degrees
    float Longitude = -30.4f;

    float SHA = (fGameTime / (DAY_LENGTH / 24) - 12) * 15 + Longitude + TC;

    //	Need this to correctly determine SHA sign
    if (SHA > 180)
        SHA -= 360;
    if (SHA < -180)
        SHA += 360;

    //	IN degrees
    float const Latitude = 50.27f;
    float const LatitudeR = deg2rad(Latitude);

    //	Now we can calculate the Sun Zenith Angle (SZA):
    float cosSZA = _sin(LatitudeR) * _sin(deg2rad(D)) + _cos(LatitudeR) * _cos(deg2rad(D)) * _cos(deg2rad(SHA));

    clamp(cosSZA, -1.0f, 1.0f);

    float SZA = acosf(cosSZA);
    float SEA = PI / 2 - SZA;

    //	To finish we will calculate the Azimuth Angle (AZ):
    float cosAZ = 0.f;
    float const sin_SZA = _sin(SZA);
    float const cos_Latitude = _cos(LatitudeR);
    float const sin_SZA_X_cos_Latitude = sin_SZA * cos_Latitude;
    if (!fis_zero(sin_SZA_X_cos_Latitude))
        cosAZ = (_sin(deg2rad(D)) - _sin(LatitudeR) * _cos(SZA)) / sin_SZA_X_cos_Latitude;

    clamp(cosAZ, -1.0f, 1.0f);
    float AZ = acosf(cosAZ) + PI; // AVO: sun direction fix

    const Fvector2 minAngle = Fvector2().set(deg2rad(1.0f), deg2rad(3.0f));

    if (SEA < minAngle.x)
        SEA = minAngle.x;

    float fSunBlend = (SEA - minAngle.x) / (minAngle.y - minAngle.x);
    clamp(fSunBlend, 0.0f, 1.0f);

    SEA = -SEA;

    if (SHA < 0)
        AZ = 2 * PI - AZ;

    R_ASSERT(_valid(AZ));
    R_ASSERT(_valid(SEA));
    CurrentEnv->sun_dir.setHP(AZ, SEA);
    R_ASSERT(_valid(CurrentEnv->sun_dir));

    CurrentEnv->sun_color.mul(fSunBlend);
}

void CEnvironment::create_mixer()
{
    VERIFY(!CurrentEnv);
    CurrentEnv = xr_new<CEnvDescriptorMixer>("00:00:00");
}

void CEnvironment::destroy_mixer() { xr_delete(CurrentEnv); }

SThunderboltDesc* CEnvironment::thunderbolt_description(CInifile& config, shared_str const& section)
{
    SThunderboltDesc* result = xr_new<SThunderboltDesc>();
    result->load(config, section);
    return (result);
}

SThunderboltCollection* CEnvironment::thunderbolt_collection(CInifile* pIni, CInifile* thunderbolts, LPCSTR section)
{
    SThunderboltCollection* result = xr_new<SThunderboltCollection>();
    result->load(pIni, thunderbolts, section);
    return (result);
}

SThunderboltDesc* CEnvironment::thunderbolt_description_shoc(CInifile* config, shared_str const& section)
{
    SThunderboltDesc* result = xr_new<SThunderboltDesc>();
    result->load_shoc(config, section);
    return (result);
}

SThunderboltCollection* CEnvironment::thunderbolt_collection_shoc(CInifile* pIni, LPCSTR section)
{
    SThunderboltCollection* result = xr_new<SThunderboltCollection>();
    result->load_shoc(pIni, section);
    return (result);
}

SThunderboltCollection* CEnvironment::thunderbolt_collection(xr_vector<SThunderboltCollection*>& collection, shared_str const& id)
{
    typedef xr_vector<SThunderboltCollection*> Container;
    Container::iterator i = collection.begin();
    Container::iterator e = collection.end();
    for (; i != e; ++i)
        if ((*i)->section == id)
            return (*i);

    NODEFAULT;
#ifdef DEBUG
    return (0);
#endif // #ifdef DEBUG
}

CLensFlareDescriptor* CEnvironment::add_flare(xr_vector<CLensFlareDescriptor*>& collection, shared_str const& id)
{
    for (auto* it : collection)
        if (it->section == id)
            return it;

    CLensFlareDescriptor* result = xr_new<CLensFlareDescriptor>();

    if (USED_COP_WEATHER)
        result->load(m_suns_config, id.c_str());
    else
        result->load(pSettings, id.c_str());

    collection.push_back(result);
    return result;
}

void CEnvironment::SetWeatherNext(const shared_str& name)
{
    ASSERT_FMT(name.size(), "empty weather name");
    EnvsMapIt it = WeatherCycles.find(name);
    if (it == WeatherCycles.end())
    {
        Msg("! [%s]: Invalid weather name: %s", __FUNCTION__, name.c_str());
        return;
    }
    EnvVec* NextWeather = &it->second;
    SelectEnv(NextWeather, Current[1], fGameTime);
}

// NLC anomaly haze ( docs/ANOMALY_HAZE_DESIGN.md ): zone registry and profiles, see Environment.h
ENGINE_API int ps_ssfx_haze{1};
ENGINE_API int ps_ssfx_haze_particles{1};
ENGINE_API int ps_ssfx_haze_bodies{1};

namespace
{
xr_vector<SNlcHazeProfile> s_haze_profiles;
bool s_haze_profiles_loaded{};
xr_vector<shared_str> s_haze_unknown; // profile names already reported
xr_vector<SNlcHazeZone> s_haze_zones;
xr_vector<SNlcHazeZone*> s_haze_collected;
u32 s_haze_filtered{}; // zones of this level skipped by a profile's levels list

Fvector nlc_haze_vec(CInifile& ini, LPCSTR sect, LPCSTR key, const Fvector& def)
{
    if (!ini.line_exist(sect, key))
        return def;
    Fvector v = def;
    LPCSTR s = ini.r_string(sect, key);
    if (s && *s)
        sscanf(s, "%f,%f,%f", &v.x, &v.y, &v.z);
    return v;
}

float nlc_haze_flt(CInifile& ini, LPCSTR sect, LPCSTR key, float def)
{
    if (!ini.line_exist(sect, key))
        return def;
    LPCSTR s = ini.r_string(sect, key);
    return (s && *s) ? float(atof(s)) : def;
}

void nlc_haze_load_profiles()
{
    s_haze_profiles.clear();
    s_haze_profiles_loaded = true;

    string_path fn;
    if (!FS.exist(fn, "$game_config$", "environment\\anomaly_haze.ltx"))
    {
        Msg("! [haze] config\\environment\\anomaly_haze.ltx not found, no haze profiles");
        return;
    }

    CInifile ini(fn);
    for (const auto& [name, sect] : ini.sections())
    {
        LPCSTR S = name.c_str();
        SNlcHazeProfile p;
        p.name = name;
        LPCSTR shape = ini.line_exist(S, "shape") ? ini.r_string(S, "shape") : nullptr;
        p.shape = !shape ? 1 : !xr_strcmp(shape, "sphere") ? 0 : !xr_strcmp(shape, "fog") ? 2 : !xr_strcmp(shape, "body") ? 3 : !xr_strcmp(shape, "gas") ? 4 : 1;
        p.gas_reach = std::clamp(nlc_haze_flt(ini, S, "gas_reach", p.gas_reach), 0.2f, 10.f);
        p.gas_top = std::clamp(nlc_haze_flt(ini, S, "gas_top", p.gas_top), 0.1f, 5.f);
        p.gas_wisps = std::clamp(int(nlc_haze_flt(ini, S, "gas_wisps", float(p.gas_wisps))), 0, 4);
        p.radius_k = nlc_haze_flt(ini, S, "radius_k", p.radius_k);
        p.radius_max = std::max(nlc_haze_flt(ini, S, "radius_max", p.radius_max), 0.f);
        p.dist_max = std::max(nlc_haze_flt(ini, S, "dist_max", p.dist_max), 0.f);
        p.light_smooth = std::max(nlc_haze_flt(ini, S, "light_smooth", p.light_smooth), 0.001f);
        p.height = std::max(nlc_haze_flt(ini, S, "height", p.height), 0.05f);
        p.density = std::max(nlc_haze_flt(ini, S, "density", p.density), 0.f);
        p.falloff = std::max(nlc_haze_flt(ini, S, "falloff", p.falloff), 0.1f);
        p.albedo = nlc_haze_vec(ini, S, "albedo", p.albedo);
        p.emissive = nlc_haze_vec(ini, S, "emissive", p.emissive);
        p.light_scatter = nlc_haze_flt(ini, S, "light_scatter", p.light_scatter);
        p.sun_g = std::clamp(nlc_haze_flt(ini, S, "sun_g", p.sun_g), -0.9f, 0.9f);
        p.noise_scale = nlc_haze_flt(ini, S, "noise_scale", p.noise_scale);
        p.noise_drift = nlc_haze_vec(ini, S, "noise_drift", p.noise_drift);
        p.noise_amount = std::clamp(nlc_haze_flt(ini, S, "noise_amount", p.noise_amount), 0.f, 1.f);
        p.fade_time = std::max(nlc_haze_flt(ini, S, "fade_time", p.fade_time), 0.05f);
        p.light_range_k = std::max(nlc_haze_flt(ini, S, "light_range_k", p.light_range_k), 0.1f);
        p.ambient_k = std::max(nlc_haze_flt(ini, S, "ambient_k", p.ambient_k), 0.f);
        p.sun_k = std::max(nlc_haze_flt(ini, S, "sun_k", p.sun_k), 0.f);
        p.light_k = std::max(nlc_haze_flt(ini, S, "light_k", p.light_k), 0.f);
        p.emissive_k = std::max(nlc_haze_flt(ini, S, "emissive_k", p.emissive_k), 0.f);
        p.blowout_density = std::max(nlc_haze_flt(ini, S, "blowout_density", p.blowout_density), 1.f);
        p.blowout_light = std::max(nlc_haze_flt(ini, S, "blowout_light", p.blowout_light), 1.f);
        p.blowout_time = std::max(nlc_haze_flt(ini, S, "blowout_time", p.blowout_time), 0.05f);
        if (ini.line_exist(S, "keep_volumetric_light"))
            p.keep_volumetric_light = !!ini.r_bool(S, "keep_volumetric_light");
        LPCSTR lv = ini.line_exist(S, "levels") ? ini.r_string(S, "levels") : nullptr;
        if (lv && *lv)
        {
            const int n = _GetItemCount(lv);
            string256 item;
            for (int i = 0; i < n; ++i)
                if (*_GetItem(lv, i, item))
                    p.levels.emplace_back(item);
        }
        s_haze_profiles.push_back(std::move(p));
    }
    Msg("~ [haze] %u profiles from %s", u32(s_haze_profiles.size()), fn);
}

int nlc_haze_index(const shared_str& name)
{
    for (u32 i = 0; i < s_haze_profiles.size(); ++i)
        if (s_haze_profiles[i].name == name)
            return int(i);
    return -1;
}

SNlcHazeZone* nlc_haze_zone(u16 id)
{
    for (SNlcHazeZone& z : s_haze_zones)
        if (z.id == id)
            return &z;
    return nullptr;
}
} // namespace

int nlc_haze_profile_find(LPCSTR name)
{
    if (!name || !*name)
        return -1;
    if (!s_haze_profiles_loaded)
        nlc_haze_load_profiles();
    const shared_str n(name);
    const int idx = nlc_haze_index(n);
    if (idx < 0 && std::find(s_haze_unknown.begin(), s_haze_unknown.end(), n) == s_haze_unknown.end())
    {
        s_haze_unknown.push_back(n);
        Msg("! [haze] unknown profile [%s] ( anomaly_haze.ltx ), zones naming it get no haze", name);
    }
    return idx;
}

const SNlcHazeProfile* nlc_haze_profile_get(int idx) { return (idx >= 0 && idx < int(s_haze_profiles.size())) ? &s_haze_profiles[idx] : nullptr; }

bool nlc_haze_profile_level_ok(int idx, LPCSTR level)
{
    const SNlcHazeProfile* p = nlc_haze_profile_get(idx);
    if (!p)
        return false;
    if (p->levels.empty())
        return true;
    for (const shared_str& l : p->levels)
        if (level && !xr_strcmp(l.c_str(), level))
            return true;
    ++s_haze_filtered;
    return false;
}

void nlc_haze_reload()
{
    nlc_haze_load_profiles();
    s_haze_unknown.clear();
    u32 lost = 0;
    for (SNlcHazeZone& z : s_haze_zones)
    {
        z.profile = nlc_haze_index(z.profile_name);
        lost += z.profile < 0 ? 1 : 0;
    }
    Msg("~ [haze] reloaded: %u zones registered, %u lost their profile ( a changed levels list applies after a level load )", u32(s_haze_zones.size()), lost);
}

void nlc_haze_set(u16 id, LPCSTR zone_name, LPCSTR profile, const Fvector& centre, float radius, bool on)
{
    SNlcHazeZone* z = nlc_haze_zone(id);
    if (!z)
    {
        if (!on)
            return;
        s_haze_collected.clear(); // may point into the vector
        s_haze_zones.emplace_back();
        z = &s_haze_zones.back();
        z->id = id;
        z->zone_name = zone_name;
        // by name, not a spawn-time index: ssfx_haze_reload may reorder the profiles ( hash order of the sections )
        z->profile_name = profile;
        z->profile = nlc_haze_index(z->profile_name);
    }
    z->centre = centre;
    z->radius = radius;
    z->target = on ? 1.f : 0.f;
}

int nlc_haze_zone_profile(u16 id)
{
    const SNlcHazeZone* z = nlc_haze_zone(id);
    return z ? z->profile : -1;
}

void nlc_haze_light(u16 id, const Fvector& pos, const Fvector& colour, float range)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
    {
        z->light_pos = pos;
        z->light_col_target = colour; // smoothed in nlc_haze_collect ( E1: no per-frame jumps )
        z->light_range_target = range;
    }
}

void nlc_haze_floor(u16 id, const Fvector& p, const Fvector& n, bool found)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
    {
        z->floor_p = p;
        z->floor_n = n;
        z->floor = found;
    }
}

void nlc_haze_shelter(u16 id, float shelter)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
        z->shelter = shelter;
}

void nlc_haze_reach(u16 id, const float* out, float floor_depth)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
    {
        std::copy_n(out, 8, z->out);
        z->floor_depth = floor_depth;
    }
}

void nlc_haze_sun(u16 id, float vis)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
        z->sun_vis_target = vis;
}

void nlc_haze_shape(u16 id, float radius, float height, float density, float creep, float shade)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
    {
        z->live_radius = radius;
        z->live_height = height;
        z->live_density = density;
        z->live_creep = creep;
        z->live_shade = shade;
    }
}

void nlc_haze_gas(u16 id, float density, float spread, float glow, float shade)
{
    SNlcHazeZone* z = nlc_haze_zone(id);
    const SNlcHazeProfile* p = z ? nlc_haze_profile_get(z->profile) : nullptr;
    if (!p)
        return;
    z->live_radius = p->gas_reach * 1.55f * std::max(spread, 0.4f) + 0.8f; // its tongues and what the wind carries over the edge
    z->live_density = density;
    z->live_spread = spread;
    z->live_glow = glow;
    z->live_shade = shade;
}

void nlc_haze_pulse(u16 id)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
        z->pulse = 1.f;
}

void nlc_haze_remove(u16 id)
{
    s_haze_collected.clear(); // may point into the vector
    s_haze_zones.erase(std::remove_if(s_haze_zones.begin(), s_haze_zones.end(), [id](const SNlcHazeZone& z) { return z.id == id; }), s_haze_zones.end());
}

void nlc_haze_leave(u16 id, float seconds)
{
    if (SNlcHazeZone* z = nlc_haze_zone(id))
    {
        z->id = u16(-1); // the number may be given to another object while it still fades
        z->target = 0.f;
        z->leave = std::max(seconds, 0.1f);
    }
}

void nlc_haze_clear()
{
    s_haze_collected.clear();
    s_haze_zones.clear();
    s_haze_filtered = 0;
}

// NLC: the Greedy's tendrils ( nlc_tendrils.h )
int ps_nlc_tendrils = 1;
Fvector4 ps_nlc_tendrils_stat{};

xr_vector<SNlcTendrils>& nlc_tendrils_all()
{
    static xr_vector<SNlcTendrils> all;
    return all;
}

SNlcTendrils& nlc_tendrils_of(u16 id)
{
    auto& all = nlc_tendrils_all();
    const auto it = std::find_if(all.begin(), all.end(), [id](const SNlcTendrils& z) { return z.id == id; });
    if (it != all.end())
        return *it;
    all.emplace_back().id = id;
    return all.back();
}

void nlc_tendrils_remove(u16 id)
{
    auto& all = nlc_tendrils_all();
    all.erase(std::remove_if(all.begin(), all.end(), [id](const SNlcTendrils& z) { return z.id == id; }), all.end());
}

void nlc_tendrils_clear() { nlc_tendrils_all().clear(); }

// NLC: ribbons and flames that code moves ( nlc_fx.h )
SNlcFx& nlc_fx()
{
    static SNlcFx fx;
    return fx;
}

// NLC: prints out of a Kisel ( nlc_prints.h )
SNlcPrintsCfg& nlc_prints_cfg()
{
    static SNlcPrintsCfg cfg;
    return cfg;
}

xr_vector<SNlcPrint>& nlc_prints_all()
{
    static xr_vector<SNlcPrint> all;
    return all;
}

void nlc_print_add(const SNlcPrint& print)
{
    auto& all = nlc_prints_all();
    const u32 most = std::min(nlc_prints_cfg().most, 512u);
    if (!most)
    {
        all.clear();
        return;
    }
    if (all.size() >= most) // they are in the order of their age
        all.erase(all.begin(), all.begin() + (all.size() - most + 1));
    all.push_back(print);
}

void nlc_prints_clear() { nlc_prints_all().clear(); }

// NLC: the Flytrap's threads and the Matrix ( nlc_lens.h )
int ps_nlc_lens = 1;
Fvector4 ps_nlc_lens_stat{};

SNlcLensCfg& nlc_lens_cfg()
{
    static SNlcLensCfg cfg;
    return cfg;
}

xr_vector<SNlcLens>& nlc_lens_all()
{
    static xr_vector<SNlcLens> all;
    return all;
}

SNlcLens* nlc_lens_find(u16 id)
{
    auto& all = nlc_lens_all();
    const auto it = std::find_if(all.begin(), all.end(), [id](const SNlcLens& z) { return z.id == id; });
    return it != all.end() ? &*it : nullptr;
}

SNlcLens& nlc_lens_of(u16 id)
{
    if (SNlcLens* z = nlc_lens_find(id))
        return *z;
    auto& all = nlc_lens_all();
    all.emplace_back().id = id;
    return all.back();
}

void nlc_lens_remove(u16 id)
{
    auto& all = nlc_lens_all();
    all.erase(std::remove_if(all.begin(), all.end(), [id](const SNlcLens& z) { return z.id == id; }), all.end());
}

void nlc_lens_clear()
{
    nlc_lens_all().clear();
    nlc_ghosts().clear();
    nlc_tells().clear();
}

xr_vector<SNlcGhost>& nlc_ghosts()
{
    static xr_vector<SNlcGhost> all;
    return all;
}

void nlc_ghost_ask(u16 id, const Fvector& c, float r)
{
    if (!ps_nlc_lens || nlc_lens_cfg().ghost.y <= 0.f)
        return;
    auto& all = nlc_ghosts();
    all.erase(std::remove_if(all.begin(), all.end(), [id](const SNlcGhost& g) { return g.id == id || (g.at < 0.f && Device.fTimeGlobal - g.asked > 1.f); }), all.end());
    SNlcGhost& g = all.emplace_back();
    g.id = id;
    g.c = c;
    g.r = r;
    g.asked = Device.fTimeGlobal;
}

xr_vector<SNlcTell>& nlc_tells()
{
    static xr_vector<SNlcTell> all;
    return all;
}

void nlc_tell_ask(u16 id, float k)
{
    auto& all = nlc_tells();
    all.erase(std::remove_if(all.begin(), all.end(), [id](const SNlcTell& t) { return t.id == id || Device.fTimeGlobal - t.at > NLC_TELL_TIME || Device.fTimeGlobal < t.at; }), all.end());
    if (ps_nlc_lens && k > 0.f) // 0 = it is over
        all.push_back({id, Device.fTimeGlobal, k});
}

bool nlc_ghost_kept(u16 id)
{
    for (const SNlcGhost& g : nlc_ghosts())
        if (g.id == id)
            return g.at >= 0.f || Device.fTimeGlobal - g.asked > 0.15f; // nothing drew it, with thermal vision for one
    return true;
}

const xr_vector<SNlcHazeZone*>& nlc_haze_collect(float dt, float max_dist, u32 limit)
{
    s_haze_collected.clear();

    // fades; a zone faded out after its haze was switched off is dropped
    for (SNlcHazeZone& z : s_haze_zones)
    {
        const SNlcHazeProfile* p = nlc_haze_profile_get(z.profile);
        const float step = dt / (z.leave > 0.f ? z.leave : p ? p->fade_time : 1.f);
        if (z.leave > 0.f) // heavy, cold air
        {
            if (z.live_radius > 0.f)
                z.live_radius += 0.25f * dt;
            z.live_density *= std::exp(-dt * 0.3f);
            z.centre.y -= 0.12f * dt;
        }
        z.k = z.target > z.k ? std::min(z.k + step, z.target) : std::max(z.k - step, z.target);
        z.sun_vis += (z.sun_vis_target - z.sun_vis) * (1.f - std::exp(-dt / 0.5f));
        const float lk = 1.f - std::exp(-dt / (p ? p->light_smooth : 0.15f));
        z.light_col.lerp(z.light_col, z.light_col_target, lk);
        z.light_range += (z.light_range_target - z.light_range) * lk;
        z.pulse *= std::exp(-dt / (p ? p->blowout_time : 1.5f));
    }
    s_haze_zones.erase(std::remove_if(s_haze_zones.begin(), s_haze_zones.end(), [](const SNlcHazeZone& z) { return z.k <= 0.f && z.target <= 0.f; }), s_haze_zones.end());

    const Fvector& cam = Device.vCameraPosition;
    for (SNlcHazeZone& z : s_haze_zones)
    {
        const SNlcHazeProfile* p = nlc_haze_profile_get(z.profile);
        if (!p || z.k <= 0.f)
            continue;
        z.dist = cam.distance_to(z.centre) - nlc_haze_radius(z, *p);
        const float reach = p->dist_max > 0.f ? std::min(p->dist_max, max_dist) : max_dist;
        if (z.dist < reach)
        {
            const float t = std::clamp((z.dist / reach - 0.6f) / 0.4f, 0.f, 1.f); // the last 40 % fade
            z.dist_k = 1.f - t * t * (3.f - 2.f * t);
            s_haze_collected.push_back(&z);
        }
        else
            z.vis = -1.f; // comes back at the far edge, where dist_k is 0
    }
    std::sort(s_haze_collected.begin(), s_haze_collected.end(), [](const SNlcHazeZone* a, const SNlcHazeZone* b) { return a->dist < b->dist; });

    const float step = dt / 0.5f;
    u32 counted = 0;
    for (SNlcHazeZone* it : s_haze_collected)
    {
        SNlcHazeZone& z = *it;
        // a volume that only its own flashes light is dark most of the time: outside the limit, dist_max keeps those few
        const SNlcHazeProfile& p = *nlc_haze_profile_get(z.profile);
        const bool flash_only = p.dist_max > 0.f && p.ambient_k <= 0.f && p.sun_k <= 0.f && p.emissive.magnitude() * p.emissive_k <= 0.0001f;
        const float target = flash_only || counted++ < limit ? 1.f : 0.f;
        if (z.vis < 0.f)
            z.vis = target;
        else
            z.vis = target > z.vis ? std::min(z.vis + step, target) : std::max(z.vis - step, target);
    }
    s_haze_collected.erase(std::remove_if(s_haze_collected.begin(), s_haze_collected.end(), [](const SNlcHazeZone* z) { return z->vis * z->dist_k <= 0.002f; }),
        s_haze_collected.end());
    return s_haze_collected;
}

void nlc_haze_dump()
{
    if (!s_haze_profiles_loaded)
        nlc_haze_load_profiles();
    Msg("~ [haze] %u profiles, %u zones registered, %u zones skipped by a levels list on this level, ssfx_haze %d, particles %d", u32(s_haze_profiles.size()),
        u32(s_haze_zones.size()), s_haze_filtered, ps_ssfx_haze, ps_ssfx_haze_particles);
    const Fvector& cam = Device.vCameraPosition;
    for (const SNlcHazeZone& z : s_haze_zones)
    {
        const SNlcHazeProfile* p = nlc_haze_profile_get(z.profile);
        Msg("~ [haze]   [%s] profile [%s] dist %.1f m, radius %.2f ( x%.2f ), fade %.2f / %.0f, distance %.2f, limit %.2f, sun %.2f, light %.2f,%.2f,%.2f r %.1f", z.zone_name.c_str(),
            z.profile_name.c_str(), cam.distance_to(z.centre), z.radius, p ? p->radius_k : 0.f, z.k, z.target, z.dist_k, z.vis, z.sun_vis, z.light_col.x, z.light_col.y, z.light_col.z,
            z.light_range);
    }
}

shared_str CEnvironment::GetCurrentEnvCycle(const u32 idx) const
{
    const CEnvDescriptor* env = idx < 2 ? Current[idx] : nullptr;
    if (!env)
        return {};

    for (const auto& [name, cycle] : WeatherCycles)
        if (std::find(cycle.begin(), cycle.end(), env) != cycle.end())
            return name;

    return {};
}

shared_str CEnvironment::GetCurrentEnvId(const u32 idx) const
{
    const CEnvDescriptor* env = idx < 2 ? Current[idx] : nullptr;
    return env ? env->m_identifier : shared_str{};
}

bool CEnvironment::RestoreWeatherEnvs(const shared_str& target, const shared_str& cycle0, const shared_str& id0, const shared_str& cycle1, const shared_str& id1)
{
    const auto find_env = [this](const shared_str& cycle_name, const shared_str& id) -> CEnvDescriptor* {
        const auto cycle = WeatherCycles.find(cycle_name);
        if (cycle == WeatherCycles.end())
            return nullptr;
        const auto env = std::find_if(cycle->second.begin(), cycle->second.end(), [&id](const CEnvDescriptor* e) { return e->m_identifier == id; });
        return env != cycle->second.end() ? *env : nullptr;
    };

    const auto target_it = WeatherCycles.find(target);
    CEnvDescriptor* env0 = find_env(cycle0, id0);
    CEnvDescriptor* env1 = find_env(cycle1, id1);
    if (target_it == WeatherCycles.end() || !env0 || !env1)
        return false;

    Invalidate();

    CurrentName = target_it->first;
    PrevWeatherName = cycle0;
    CurrentWeatherName = target_it->first;
    CurrentWeather = &target_it->second;

    Current[0] = env0;
    Current[1] = env1;
    env0->on_prepare();
    env1->on_prepare();

    m_last_weather_shift = Device.dwFrame;
    g_pGameLevel->OnChangeCurrentWeather(Current[0]->m_identifier.c_str());

    return true;
}

// NLC .52: particle lighting and soft fade ( docs/PARTICLE_LIGHTING_DESIGN.md ), declared in Environment.h
namespace
{
struct SNlcPtclKey
{
    xr_string key; // lower case
    float share{};
};

SNlcPtclCfg s_ptcl_cfg;
std::atomic_bool s_ptcl_loaded{};
std::atomic<u32> s_ptcl_gen{1};
std::atomic<int> s_ptcl_released{};
std::mutex s_ptcl_mx; // lists and stats: render threads resolve classes, the console reloads
xr_vector<SNlcPtclKey> s_ptcl_effects, s_ptcl_textures, s_ptcl_keywords, s_ptcl_shaders;
xr_vector<xr_string> s_ptcl_grace, s_ptcl_cut;
xr_vector<SNlcPtclKey> s_ptcl_fade_end; // .53: prefix -> 1 on / 0 off
u32 s_ptcl_stat[5]{}; // resolved by: effect, texture, keyword, shader default, unlisted shader
xr_vector<xr_string> s_ptcl_defaulted; // "texture ( shader )" that fell to a shader default, first 64

xr_string nlc_ptcl_lower(LPCSTR s)
{
    xr_string r = s ? s : "";
    for (char& c : r)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return r;
}

void nlc_ptcl_load() // under s_ptcl_mx
{
    SNlcPtclCfg cfg;
    s_ptcl_effects.clear();
    s_ptcl_textures.clear();
    s_ptcl_keywords.clear();
    s_ptcl_shaders.clear();
    s_ptcl_grace.clear();
    s_ptcl_cut.clear();
    s_ptcl_fade_end.clear();
    s_ptcl_defaulted.clear();
    std::fill(std::begin(s_ptcl_stat), std::end(s_ptcl_stat), 0u);

    string_path fn;
    if (!FS.exist(fn, "$game_config$", "environment\\particle_light.ltx"))
    {
        Msg("! [ptcl] config\\environment\\particle_light.ltx not found: built-in defaults, no class lists ( additive = emissive, blend = lit )");
        s_ptcl_cfg = cfg;
        s_ptcl_loaded = true;
        return;
    }

    CInifile ini(fn);
    constexpr LPCSTR S = "particle_light";
    if (ini.section_exist(S))
    {
        const auto rf = [&](LPCSTR k, float& v, float lo, float hi) {
            if (ini.line_exist(S, k))
                v = std::clamp(ini.r_float(S, k), lo, hi);
        };
        const auto ru = [&](LPCSTR k, u32& v, u32 hi) {
            if (ini.line_exist(S, k))
                v = std::min(ini.r_u32(S, k), hi);
        };
        const auto rb = [&](LPCSTR k, bool& v) {
            if (ini.line_exist(S, k))
                v = !!ini.r_bool(S, k);
        };
        rf("strength", cfg.strength, 0.f, 1.f);
        rf("ref_ambient", cfg.ref_ambient, 0.001f, 10.f);
        rf("ref_sun", cfg.ref_sun, 0.001f, 10.f);
        rf("ref_sky", cfg.ref_sky, 0.f, 1.f);
        rf("curve", cfg.curve, 0.1f, 8.f);
        rf("floor", cfg.floor, 0.f, 1.f);
        rf("torch", cfg.torch, 0.f, 4.f);
        rb("fog_fix", cfg.fog_fix);
        rb("object_soft_stop_default", cfg.object_soft_stop_default);
        ru("grace_ms", cfg.grace_ms, 20000);
        ru("release_ms", cfg.release_ms, 20000);
        ru("idle_release_ms", cfg.idle_release_ms, 20000);
        rf("release_dist", cfg.release_dist, 0.f, 1000.f);
        ru("release_max", cfg.release_max, 1024);
        ru("end_fade_ms", cfg.end_fade_ms, 5000);
        rf("end_fade_frac", cfg.end_fade_frac, 0.f, 1.f);
        rf("end_fade_min_age", cfg.end_fade_min_age, 0.f, 60.f);
    }

    const auto read_classes = [&](LPCSTR sect, xr_vector<SNlcPtclKey>& out) {
        if (!ini.section_exist(sect))
            return;
        for (const auto& [key, val] : ini.r_section(sect).Ordered_Data)
        {
            if (!val.size())
            {
                Msg("! [ptcl] [%s] %s: no class value, skipped", sect, key.c_str());
                continue;
            }
            out.push_back({nlc_ptcl_lower(key.c_str()), std::clamp(static_cast<float>(atof(val.c_str())), 0.f, 1.f)});
        }
    };
    const auto read_names = [&](LPCSTR sect, xr_vector<xr_string>& out) {
        if (!ini.section_exist(sect))
            return;
        for (const auto& [key, val] : ini.r_section(sect).Ordered_Data)
            out.push_back(nlc_ptcl_lower(key.c_str()));
    };
    read_classes("particle_light_effects", s_ptcl_effects);
    read_classes("particle_light_textures", s_ptcl_textures);
    read_classes("particle_light_keywords", s_ptcl_keywords);
    read_classes("particle_light_shaders", s_ptcl_shaders);
    read_names("particle_fade_grace", s_ptcl_grace);
    read_names("particle_fade_cut", s_ptcl_cut);
    if (ini.section_exist("particle_fade_end")) // key-only line = on, "= 0" = off
        for (const auto& [key, val] : ini.r_section("particle_fade_end").Ordered_Data)
            s_ptcl_fade_end.push_back({nlc_ptcl_lower(key.c_str()), val.size() && atof(val.c_str()) <= 0. ? 0.f : 1.f});

    s_ptcl_cfg = cfg;
    s_ptcl_loaded = true;
    Msg("~ [ptcl] %s: %u effects, %u textures, %u keywords, %u shaders, %u grace / %u cut / %u end-fade prefixes", fn, u32(s_ptcl_effects.size()),
        u32(s_ptcl_textures.size()), u32(s_ptcl_keywords.size()), u32(s_ptcl_shaders.size()), u32(s_ptcl_grace.size()), u32(s_ptcl_cut.size()),
        u32(s_ptcl_fade_end.size()));
}

bool nlc_ptcl_has_prefix(const xr_string& name, const xr_vector<xr_string>& prefixes)
{
    for (const xr_string& p : prefixes)
        if (!p.empty() && name.compare(0, p.size(), p) == 0)
            return true;
    return false;
}
} // namespace

const SNlcPtclCfg& nlc_ptcl_cfg()
{
    if (!s_ptcl_loaded)
    {
        std::scoped_lock lock(s_ptcl_mx);
        if (!s_ptcl_loaded)
            nlc_ptcl_load();
    }
    return s_ptcl_cfg;
}

u32 nlc_ptcl_cfg_gen() { return s_ptcl_gen; }

void nlc_ptcl_reload()
{
    {
        std::scoped_lock lock(s_ptcl_mx);
        nlc_ptcl_load();
    }
    ++s_ptcl_gen;
}

float nlc_ptcl_class(LPCSTR effect, LPCSTR shader, LPCSTR texture)
{
    nlc_ptcl_cfg();
    std::scoped_lock lock(s_ptcl_mx);

    // effect / group name prefix, the longest wins
    const xr_string e = nlc_ptcl_lower(effect);
    size_t best = 0;
    float share = -1.f;
    for (const SNlcPtclKey& k : s_ptcl_effects)
        if (k.key.size() > best && e.compare(0, k.key.size(), k.key) == 0)
        {
            best = k.key.size();
            share = k.share;
        }
    if (share >= 0.f)
    {
        ++s_ptcl_stat[0];
        return share;
    }

    // first texture of a comma list
    xr_string t = nlc_ptcl_lower(texture);
    if (const size_t comma = t.find(','); comma != xr_string::npos)
        t.resize(comma);
    while (!t.empty() && t.back() == ' ')
        t.pop_back();

    for (const SNlcPtclKey& k : s_ptcl_textures)
        if (k.key == t)
        {
            ++s_ptcl_stat[1];
            return k.share;
        }

    // first keyword in file order ( lit materials are listed before light sources )
    if (!t.empty())
        for (const SNlcPtclKey& k : s_ptcl_keywords)
            if (!k.key.empty() && t.find(k.key) != xr_string::npos)
            {
                ++s_ptcl_stat[2];
                return k.share;
            }

    const xr_string s = nlc_ptcl_lower(shader);
    share = 1.f; // unlisted shader: emissive ( today's look )
    u32 src = 4;
    for (const SNlcPtclKey& k : s_ptcl_shaders)
        if (k.key == s)
        {
            share = k.share;
            src = 3;
            break;
        }
    ++s_ptcl_stat[src];
    if (s_ptcl_defaulted.size() < 64)
    {
        xr_string item = t + " ( " + s + " )";
        if (std::find(s_ptcl_defaulted.begin(), s_ptcl_defaulted.end(), item) == s_ptcl_defaulted.end())
            s_ptcl_defaulted.push_back(std::move(item));
    }
    return share;
}

u32 nlc_ptcl_grace_ms(LPCSTR effect)
{
    const SNlcPtclCfg& cfg = nlc_ptcl_cfg();
    if (!cfg.grace_ms)
        return 0;
    std::scoped_lock lock(s_ptcl_mx);
    const xr_string e = nlc_ptcl_lower(effect);
    if (nlc_ptcl_has_prefix(e, s_ptcl_cut) || !nlc_ptcl_has_prefix(e, s_ptcl_grace))
        return 0;
    return cfg.grace_ms;
}

bool nlc_ptcl_fade_end(LPCSTR effect)
{
    const SNlcPtclCfg& cfg = nlc_ptcl_cfg();
    if (!cfg.end_fade_ms || cfg.end_fade_frac <= 0.f)
        return false;
    std::scoped_lock lock(s_ptcl_mx);
    const xr_string e = nlc_ptcl_lower(effect);
    size_t best = 0;
    bool on = false;
    for (const SNlcPtclKey& k : s_ptcl_fade_end)
        if (k.key.size() > best && e.compare(0, k.key.size(), k.key) == 0)
        {
            best = k.key.size();
            on = k.share > 0.f;
        }
    return on;
}

int nlc_ptcl_released_add(int delta) { return s_ptcl_released += delta; }

void nlc_ptcl_dump()
{
    const SNlcPtclCfg& c = nlc_ptcl_cfg();
    std::scoped_lock lock(s_ptcl_mx);
    Msg("~ [ptcl] config: strength %.2f, ref ambient %.3f sun %.3f sky %.2f, curve %.2f, floor %.3f, torch %.2f, fog fix %d, grace %u ms, release %u / idle %u ms, "
        "dist %.0f, max %u, zone soft stop default %d, end fade %u ms / %.2f of life / min age %.2f s",
        c.strength, c.ref_ambient, c.ref_sun, c.ref_sky, c.curve, c.floor, c.torch, c.fog_fix ? 1 : 0, c.grace_ms, c.release_ms, c.idle_release_ms, c.release_dist, c.release_max,
        c.object_soft_stop_default ? 1 : 0, c.end_fade_ms, c.end_fade_frac, c.end_fade_min_age);
    Msg("~ [ptcl] classes resolved since the last reload: %u by effect, %u by texture, %u by keyword, %u by shader default, %u unlisted shader; released objects alive %d",
        s_ptcl_stat[0], s_ptcl_stat[1], s_ptcl_stat[2], s_ptcl_stat[3], s_ptcl_stat[4], int(s_ptcl_released));
    for (const xr_string& d : s_ptcl_defaulted)
        Msg("~ [ptcl]   default: %s", d.c_str());
}
