#include "stdafx.h"
#include "..\xr_3da\XR_IOConsole.h"
#include "customzone.h"
#include "hit.h"
#include "PHDestroyable.h"
#include "actor.h"
#include "hudmanager.h"
#include "ParticlesObject.h"
#include "xrserver_objects_alife_monsters.h"
#include "../xr_3da/LightAnimLibrary.h"
#include "level.h"
#include "game_cl_base.h"
#include "..\xr_3da\IGame_Persistent.h"
#include "artifact.h"
#include "ai_object_location.h"
#include "../Include/xrRender/Kinematics.h"
#include "zone_effector.h"
#include "breakableobject.h"
#include "script_callback_ex.h"
#include "game_object_space.h"
#include "script_game_object.h"
#include "Level_Bullet_Manager.h" // NLC flytrap
#include "PhysicsShell.h"
#include "PhysicsShellHolder.h"
#include "Missile.h"
#include "entity_alive.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "ai/monsters/anomaly_detector.h"
#include "ai/stalker/ai_stalker.h"
#include "PHMovementControl.h"
#include "NlcTendrils.h" // NLC
#include "NlcGreedy.h" // NLC
#include "../xr_3da/nlc_lens.h" // NLC
#include "CharacterPhysicsSupport.h"
#include "player_hud.h" // g_nlc_actor_field_speed_k
#include "PHCapture.h" // NLC flytrap
#include "PHWorld.h"

void nlc_lens_start(); // NLC: misc\nlc_lens.ltx, once
#include "TorridZone.h"
#include "Bolt.h" // NLC
#include "ai_space.h"
#include "level_graph.h"
#include "../xr_3da/gamemtllib.h"
#include "PhysicsCommon.h"
#include "PhysicObject.h"
#include "../xr_3da/nlc_fx.h" // NLC

//////////////////////////////////////////////////////////////////////////
#define PREFETCHED_ARTEFACTS_NUM 1 //количество предварительно проспавненых артефактов
#define WIND_RADIUS (4 * Radius()) //расстояние до актера, когда появляется ветер
#define FASTMODE_DISTANCE (50.f) // distance to camera from sphere, when zone switches to fast update sequence
#define NLC_FASTMODE_BUSY (150.f) // NLC: the same while the zone is at work

bool nlc_zone_ambient(const CObject* O) { return READ_IF_EXISTS(pSettings, r_bool, O->cNameSect(), "nlc_zone_ambient", false); }
// the player's visible body ( sivol_visible_body.ltx ) is a creature of its own that stands where he stands: zones deal with him alone
bool nlc_visible_body(const CObject* O)
{
    static const CLASS_ID legs = TEXT2CLSID("SWM_LEGS");
    return O->CLS_ID == legs;
}

int g_nlc_zone_tilt = 1; // console nlc_zone_tilt: zones with the key nlc_ground_tilt ( the fruit punch ) lie on slopes

bool nlc_zone_spares(CObject* O)
{
    if (!O || !nlc_zone_ambient(O))
        return false;
    const CEntityAlive* E = smart_cast<CEntityAlive*>(O);
    return E && E->g_Alive();
}

extern Fvector4 ps_ssfx_int_grass_params_1;
extern float nlc_sky_share(const Fvector& at); // Layers/xrRender/LightTrack.cpp
extern bool nlc_particles_exist(LPCSTR name); // Layers/xrRenderPC_R4/r4.cpp

CCustomZone::CCustomZone(void)
{
    m_fMaxPower = 100.f;
    m_fAttenuation = 1.f;
    m_dwPeriod = 1100;
    m_fEffectiveRadius = 0.75f;
    m_bZoneActive = false;
    m_eHitTypeBlowout = ALife::eHitTypeWound;
    m_pLocalActor = NULL;
    m_pIdleParticles = NULL;
    m_pLight = NULL;
    m_pIdleLight = NULL;
    m_pIdleLAnim = NULL;

    m_StateTime.resize(eZoneStateMax);
    for (int i = 0; i < eZoneStateMax; i++)
        m_StateTime[i] = 0;

    m_dwAffectFrameNum = 0;
    m_fArtefactSpawnProbability = 0.f;
    m_fThrowOutPower = 0.f;
    m_fArtefactSpawnHeight = 0.f;
    m_fBlowoutWindPowerMax = m_fStoreWindPower = 0.f;
    m_fDistanceToCurEntity = flt_max;
    m_ef_weapon_type = u32(-1);
    m_owner_id = u32(-1);

    m_effector = NULL;
    m_bIdleObjectParticlesDontStop = FALSE;
    m_b_always_fastmode = false;

    m_bBornOnBlowoutFlag = false;
    m_keep_update = false;
}

CCustomZone::~CCustomZone(void)
{
    GrassBenderRelease();

    m_idle_sound.destroy();
    m_accum_sound.destroy();
    m_awaking_sound.destroy();
    m_blowout_sound.destroy();
    m_nlc_burst_sound.destroy();
    m_hit_sound.destroy();
    m_entrance_sound.destroy();
    m_ArtefactBornSound.destroy();
    for (ref_sound& snd : m_nlc_beat_sounds) // NLC
        snd.destroy();
    for (ref_sound& snd : m_nlc_touch_snds)
        snd.destroy();

    xr_delete(m_effector);
}

void CCustomZone::Load(LPCSTR section)
{
    inherited::Load(section);

    m_iDisableHitTime = pSettings->r_s32(section, "disable_time");
    m_iDisableHitTimeSmall = pSettings->r_s32(section, "disable_time_small");
    m_iDisableIdleTime = pSettings->r_s32(section, "disable_idle_time");
    m_fHitImpulseScale = pSettings->r_float(section, "hit_impulse_scale");
    m_fEffectiveRadius = pSettings->r_float(section, "effective_radius");
    m_eHitTypeBlowout = ALife::g_tfString2HitType(pSettings->r_string(section, "hit_type"));

    IgnoreAny = READ_IF_EXISTS(pSettings, r_bool, section, "ignore_any", false);
    IgnoreAnomalyDetector = READ_IF_EXISTS(pSettings, r_bool, section, "ignore_anomaly_detector", false);
    IgnoreNonAlive = pSettings->r_bool(section, "ignore_nonalive");
    IgnoreSmall = pSettings->r_bool(section, "ignore_small");
    IgnoreArtefact = pSettings->r_bool(section, "ignore_artefacts");
    VisibleDetector = pSettings->r_bool(section, "visible_by_detector");

    // NLC flytrap (docs/ANOMALY_DESIGN.md 3)
    m_nlc_detect_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "monster_detect_k", 1.f), 0.f, 1.f);
    m_nlc_detect_attention = READ_IF_EXISTS(pSettings, r_bool, section, "monster_detect_attention", false);
    m_nlc_notice_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "monster_notice_k", 1.f), 0.f, 3.f);
    m_nlc_memory_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "monster_memory_k", 1.f), 0.1f, 10.f);
    m_nlc_fight_notice_k = READ_IF_EXISTS(pSettings, r_float, section, "monster_fight_notice_k", -1.f);
    m_nlc_fight_danger = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "monster_fight_danger", 0.f), 0.f, 1.f);
    m_nlc_calm_attention = READ_IF_EXISTS(pSettings, r_bool, section, "monster_calm_attention", true);
    m_nlc_notice_kind = READ_IF_EXISTS(pSettings, r_string, section, "monster_notice_kind", "");
    m_nlc_learn = READ_IF_EXISTS(pSettings, r_bool, section, "monster_learn", true);
    m_nlc_learn_mates = READ_IF_EXISTS(pSettings, r_bool, section, "monster_learn_pack", true);
    m_nlc_ft_learn_radius = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_learn_radius", 25.f), 0.f);
    m_nlc_follow_enemy = READ_IF_EXISTS(pSettings, r_bool, section, "monster_follow_enemy", false);
    // NLC .52: zones without the key take object_soft_stop_default from particle_light.ltx ( docs/PARTICLE_LIGHTING_DESIGN.md B2.1 )
    m_nlc_soft_object_particles = READ_IF_EXISTS(pSettings, r_bool, section, "object_particles_soft_stop", nlc_ptcl_cfg().object_soft_stop_default);
    m_nlc_particles_log = READ_IF_EXISTS(pSettings, r_bool, section, "object_particles_log", false);
    if (const LPCSTR lens = READ_IF_EXISTS(pSettings, r_string, section, "nlc_lens", nullptr); lens && *lens)
    {
        m_nlc_lens = !xr_strcmp(lens, "flytrap") ? eNlcLensFlytrap : !xr_strcmp(lens, "matrix") ? eNlcLensMatrix : -1;
        if (m_nlc_lens < 0)
            Msg("! [lens] [%s] nlc_lens = %s is unknown ( flytrap, matrix )", section, lens);
        nlc_lens_start();
        m_nlc_lens_tier = std::clamp(READ_IF_EXISTS(pSettings, r_s32, section, "nlc_lens_tier", 1), 0, 2);
    }
    m_nlc_flytrap = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_flytrap", false);
    if (m_nlc_flytrap)
    {
        m_nlc_ft_bullet_cap = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_bullet_speed", 8.f), 1.f);
        m_nlc_ft_bullet_ramp = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_bullet_ramp", 1.5f), 0.f);
        m_nlc_ft_slow_rim = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_slow_rim", 0.3f), 0.f, 0.9f);
        m_nlc_ft_slow_core = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_slow_core", 0.7f), 0.f, 0.9f);
        m_nlc_ft_ramp_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_ramp_k", 0.6f), 0.05f, 1.f);
        // objects: by default the same time factor as the monsters' clips (1 - slow)
        m_nlc_ft_obj_time_rim = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_time_rim", 1.f - m_nlc_ft_slow_rim), 0.01f, 1.f);
        m_nlc_ft_obj_time_core = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_time_core", 1.f - m_nlc_ft_slow_core), 0.01f, 1.f);
        m_nlc_ft_obj_hit_exp = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_hit_k_exp", 1.f), 0.f, 1.f);
        m_nlc_ft_obj_ramp = READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_ramp", 1.f); // m; 0 = the monsters' ramp
        m_nlc_ft_obj_gravity_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_gravity_k", 1.f), 0.f, 4.f);
        m_nlc_ft_obj_exit_speed = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_exit_speed", 20.f), 1.f);
        m_nlc_ft_ragdoll_exit_speed = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_ragdoll_exit_speed", 8.f), 0.5f);
        m_nlc_ft_obj_exit_spin = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_object_exit_spin", 20.f), 1.f);
        m_nlc_ft_monster_cap_rim = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_monster_speed_rim", 4.5f), 0.3f);
        m_nlc_ft_monster_cap_core = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_monster_speed_core", 1.8f), 0.3f);
        m_nlc_ft_actor_air = std::max(READ_IF_EXISTS(pSettings, r_float, section, "flytrap_actor_air_speed", 5.f), 0.5f);
        m_nlc_ft_learn_ms = READ_IF_EXISTS(pSettings, r_u32, section, "flytrap_learn_ms", 700);
        m_nlc_ft_log = READ_IF_EXISTS(pSettings, r_bool, section, "flytrap_log", false);
    }
    // NLC anomaly haze (docs/ANOMALY_HAZE_DESIGN.md); an empty value ( nlc_haze = ) switches it off for a child section
    {
        LPCSTR haze = pSettings->line_exist(section, "nlc_haze") ? pSettings->r_string(section, "nlc_haze") : nullptr;
        m_nlc_haze_name = (haze && *haze) ? haze : "";
        m_nlc_haze_list = m_nlc_haze_name; // NLC .218
        LPCSTR ptcl = pSettings->line_exist(section, "nlc_haze_idle_particles") ? pSettings->r_string(section, "nlc_haze_idle_particles") : nullptr;
        m_nlc_haze_blast = READ_IF_EXISTS(pSettings, r_string, section, "nlc_haze_blowout_particles", "");
        m_nlc_haze_ptcl = (ptcl && *ptcl) ? ptcl : ""; // must name an existing group, as idle_particles ( R_ASSERT in CreateParticles )
    }
    // NLC silence (docs/ANOMALY_DESIGN.md 16)
    m_nlc_silence = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_silence", false);
    if (m_nlc_silence)
    {
        m_nlc_silence_rim = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "silence_ai_rim", 0.7f), 0.f, 1.f);
        m_nlc_silence_core = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "silence_ai_core", 1.f), 0.f, 1.f);
        m_nlc_silence_ramp_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "silence_ramp_k", 0.5f), 0.05f, 1.f);
        m_nlc_silence_log = READ_IF_EXISTS(pSettings, r_bool, section, "silence_log", false);
    }

    // bak
    BirthOnNonAlive = READ_IF_EXISTS(pSettings, r_bool, section, "birth_on_nonalive", false);
    BirthOnAlive = READ_IF_EXISTS(pSettings, r_bool, section, "birth_on_alive", false);
    BirthOnDead = READ_IF_EXISTS(pSettings, r_bool, section, "birth_on_dead", false);

    //загрузить времена для зоны
    m_StateTime[eZoneStateIdle] = -1;
    m_StateTime[eZoneStateAwaking] = pSettings->r_s32(section, "awaking_time");
    m_StateTime[eZoneStateBlowout] = pSettings->r_s32(section, "blowout_time");
    m_StateTime[eZoneStateAccumulate] = pSettings->r_s32(section, "accamulate_time");

    //////////////////////////////////////////////////////////////////////////
    ISpatial* self = smart_cast<ISpatial*>(this);
    if (self)
        self->spatial.type |= (STYPE_COLLIDEABLE | STYPE_SHAPE);
    //////////////////////////////////////////////////////////////////////////

    // -- Interactive Grass - IDLE
    m_BendGrass_idle_anim = READ_IF_EXISTS(pSettings, r_s8, section, "bend_grass_idle_anim", -1);

    m_BendGrass_idle_str = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_idle_str", 1.f);

    m_BendGrass_idle_radius = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_idle_radius", 1.f);

    m_BendGrass_idle_speed = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_idle_speed", 1.f);

    // -- Interactive Grass - ACTIVE
    m_BendGrass_whenactive_anim = READ_IF_EXISTS(pSettings, r_s8, section, "bend_grass_whenactive_anim", -1);

    m_BendGrass_whenactive_speed = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_whenactive_speed", -1.f);

    m_BendGrass_whenactive_str = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_whenactive_str", -1.f);

    // -- Interactive Grass - BLOWOUT
    m_BendGrass_Blowout_time = READ_IF_EXISTS(pSettings, r_u32, section, "bend_grass_blowout_duration", -1);

    m_BendGrass_Blowout = READ_IF_EXISTS(pSettings, r_bool, section, "bend_grass_blowout", false);

    m_BendGrass_Blowout_speed = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_blowout_speed", 0.f);

    m_BendGrass_Blowout_radius = READ_IF_EXISTS(pSettings, r_float, section, "bend_grass_blowout_radius", 0.f);
    // --

    LPCSTR sound_str = NULL;

    if (pSettings->line_exist(section, "idle_sound"))
    {
        sound_str = pSettings->r_string(section, "idle_sound");
        m_idle_sound.create(sound_str, st_Effect, sg_SourceType);
    }

    if (pSettings->line_exist(section, "accum_sound"))
    {
        sound_str = pSettings->r_string(section, "accum_sound");
        m_accum_sound.create(sound_str, st_Effect, sg_SourceType);
    }
    if (pSettings->line_exist(section, "awake_sound"))
    {
        sound_str = pSettings->r_string(section, "awake_sound");
        m_awaking_sound.create(sound_str, st_Effect, sg_SourceType);
    }

    if (pSettings->line_exist(section, "blowout_sound"))
    {
        sound_str = pSettings->r_string(section, "blowout_sound");
        m_blowout_sound.create(sound_str, st_Effect, sg_SourceType);
    }
    if (LPCSTR burst = READ_IF_EXISTS(pSettings, r_string, section, "nlc_burst_sound", nullptr); burst && *burst)
        m_nlc_burst_sound.create(burst, st_Effect, sg_SourceType);

    if (pSettings->line_exist(section, "hit_sound"))
    {
        sound_str = pSettings->r_string(section, "hit_sound");
        m_hit_sound.create(sound_str, st_Effect, sg_SourceType);
    }

    if (pSettings->line_exist(section, "entrance_sound"))
    {
        sound_str = pSettings->r_string(section, "entrance_sound");
        m_entrance_sound.create(sound_str, st_Effect, sg_SourceType);
    }

    m_nlc_fx_radius = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fx_radius", 0.f), 0.f);
    if (pSettings->line_exist(section, "idle_particles"))
        m_sIdleParticles = pSettings->r_string(section, "idle_particles");
    if (pSettings->line_exist(section, "blowout_particles"))
        m_sBlowoutParticles = pSettings->r_string(section, "blowout_particles");

    if (pSettings->line_exist(section, "accum_particles"))
        m_sAccumParticles = pSettings->r_string(section, "accum_particles");

    if (pSettings->line_exist(section, "awake_particles"))
        m_sAwakingParticles = pSettings->r_string(section, "awake_particles");

    if (pSettings->line_exist(section, "entrance_small_particles"))
        m_sEntranceParticlesSmall = pSettings->r_string(section, "entrance_small_particles");
    if (pSettings->line_exist(section, "entrance_big_particles"))
        m_sEntranceParticlesBig = pSettings->r_string(section, "entrance_big_particles");

    if (pSettings->line_exist(section, "hit_small_particles"))
        m_sHitParticlesSmall = pSettings->r_string(section, "hit_small_particles");
    if (pSettings->line_exist(section, "hit_big_particles"))
        m_sHitParticlesBig = pSettings->r_string(section, "hit_big_particles");

    if (pSettings->line_exist(section, "idle_small_particles"))
        m_sIdleObjectParticlesBig = pSettings->r_string(section, "idle_big_particles");
    if (pSettings->line_exist(section, "idle_big_particles"))
        m_sIdleObjectParticlesSmall = pSettings->r_string(section, "idle_small_particles");
    if (pSettings->line_exist(section, "idle_particles_dont_stop"))
        m_bIdleObjectParticlesDontStop = pSettings->r_bool(section, "idle_particles_dont_stop");

    if (pSettings->line_exist(section, "postprocess"))
    {
        m_effector = xr_new<CZoneEffector>();
        m_effector->Load(pSettings->r_string(section, "postprocess"));
    }

    if (pSettings->line_exist(section, "blowout_particles_time"))
    {
        m_dwBlowoutParticlesTime = pSettings->r_u32(section, "blowout_particles_time");
        if (s32(m_dwBlowoutParticlesTime) > m_StateTime[eZoneStateBlowout])
        {
            m_dwBlowoutParticlesTime = m_StateTime[eZoneStateBlowout];
            Msg("! ERROR: invalid 'blowout_particles_time' in '%s'", section);
        }
    }
    else
        m_dwBlowoutParticlesTime = 0;

    if (pSettings->line_exist(section, "blowout_light_time"))
    {
        m_dwBlowoutLightTime = pSettings->r_u32(section, "blowout_light_time");
        if (s32(m_dwBlowoutLightTime) > m_StateTime[eZoneStateBlowout])
        {
            m_dwBlowoutLightTime = m_StateTime[eZoneStateBlowout];
            Msg("! ERROR: invalid 'blowout_light_time' in '%s'", section);
        }
    }
    else
        m_dwBlowoutLightTime = 0;

    if (pSettings->line_exist(section, "blowout_sound_time"))
    {
        m_dwBlowoutSoundTime = pSettings->r_u32(section, "blowout_sound_time");
        if (s32(m_dwBlowoutSoundTime) > m_StateTime[eZoneStateBlowout])
        {
            m_dwBlowoutSoundTime = m_StateTime[eZoneStateBlowout];
            Msg("! ERROR: invalid 'blowout_sound_time' in '%s'", section);
        }
    }
    else
        m_dwBlowoutSoundTime = 0;

    if (pSettings->line_exist(section, "blowout_explosion_time"))
    {
        m_dwBlowoutExplosionTime = pSettings->r_u32(section, "blowout_explosion_time");
        if (s32(m_dwBlowoutExplosionTime) > m_StateTime[eZoneStateBlowout])
        {
            m_dwBlowoutExplosionTime = m_StateTime[eZoneStateBlowout];
            Msg("! ERROR: invalid 'blowout_explosion_time' in '%s'", section);
        }
    }
    else
        m_dwBlowoutExplosionTime = 0;

    BlowoutWind = pSettings->r_bool(section, "blowout_wind");
    if (BlowoutWind)
    {
        m_dwBlowoutWindTimeStart = pSettings->r_u32(section, "blowout_wind_time_start");
        m_dwBlowoutWindTimePeak = pSettings->r_u32(section, "blowout_wind_time_peak");
        m_dwBlowoutWindTimeEnd = pSettings->r_u32(section, "blowout_wind_time_end");
        R_ASSERT(m_dwBlowoutWindTimeStart < m_dwBlowoutWindTimePeak);
        R_ASSERT(m_dwBlowoutWindTimePeak < m_dwBlowoutWindTimeEnd);

        if ((s32)m_dwBlowoutWindTimeEnd < m_StateTime[eZoneStateBlowout])
        {
            m_dwBlowoutWindTimeEnd = u32(m_StateTime[eZoneStateBlowout] - 1);
            Msg("! ERROR: invalid 'blowout_wind_time_end' in '%s'", section);
        }

        m_fBlowoutWindPowerMax = pSettings->r_float(section, "blowout_wind_power");
    }

    //загрузить параметры световой вспышки от взрыва
    BlowoutLight = pSettings->r_bool(section, "blowout_light");
    BlowoutLightShadow = READ_IF_EXISTS(pSettings, r_bool, section, "blowout_light_shadow", true);

    if (BlowoutLight)
    {
        sscanf(pSettings->r_string(section, "light_color"), "%f,%f,%f", &m_LightColor.r, &m_LightColor.g, &m_LightColor.b);
        m_fLightRange = pSettings->r_float(section, "light_range");
        m_fLightTime = pSettings->r_float(section, "light_time");
        m_fLightTimeLeft = 0;

        m_fLightHeight = pSettings->r_float(section, "light_height");

        BlowLightVolumetric = READ_IF_EXISTS(pSettings, r_bool, section, "light_volumetric_enable", false);
        if (BlowLightVolumetric)
        {
            BlowLightVolumetricIntensity = READ_IF_EXISTS(pSettings, r_float, section, "light_volumetric_intensity", 0.25f);
            BlowLightVolumetricIntensity = std::clamp(BlowLightVolumetricIntensity, 0.f, 1.f);

            BlowLightVolumetricDistance = READ_IF_EXISTS(pSettings, r_float, section, "light_volumetric_distance", 1.f);
            BlowLightVolumetricDistance = std::clamp(BlowLightVolumetricDistance, 0.f, 1.f);
        }
    }

    //загрузить параметры idle подсветки
    IdleLight = pSettings->r_bool(section, "idle_light");
    if (IdleLight)
    {
        m_fIdleLightRange = pSettings->r_float(section, "idle_light_range");
        m_fIdleLightRangeDelta = pSettings->r_float(section, "idle_light_range_delta");
        LPCSTR light_anim = pSettings->r_string(section, "idle_light_anim");
        m_pIdleLAnim = LALib.FindItem(light_anim);
        m_fIdleLightHeight = pSettings->r_float(section, "idle_light_height");

        IdleLightVolumetric = READ_IF_EXISTS(pSettings, r_bool, section, "idle_light_volumetric_enable", false);
        if (IdleLightVolumetric)
        {
            IdleLightVolumetricIntensity = READ_IF_EXISTS(pSettings, r_float, section, "idle_light_volumetric_intensity", 0.25f);
            IdleLightVolumetricIntensity = std::clamp(IdleLightVolumetricIntensity, 0.f, 1.f);

            IdleLightVolumetricDistance = READ_IF_EXISTS(pSettings, r_float, section, "idle_light_volumetric_distance", 1.0f);
            IdleLightVolumetricDistance = std::clamp(IdleLightVolumetricDistance, 0.f, 1.f);
        }

        IdleLightShadow = READ_IF_EXISTS(pSettings, r_bool, section, "idle_light_shadow", true);
    }

    //загрузить параметры для разбрасывания артефактов
    SpawnBlowoutArtefacts = pSettings->r_bool(section, "spawn_blowout_artefacts");
    if (SpawnBlowoutArtefacts)
    {
        m_fArtefactSpawnProbability = pSettings->r_float(section, "artefact_spawn_probability");
        m_fArtefactSpawnOnDeathProbability = READ_IF_EXISTS(pSettings, r_float, section, "birth_on_death_probability", 0.0f);
        if (pSettings->line_exist(section, "artefact_spawn_particles"))
            m_sArtefactSpawnParticles = pSettings->r_string(section, "artefact_spawn_particles");
        else
            m_sArtefactSpawnParticles = NULL;

        if (pSettings->line_exist(section, "artefact_born_sound"))
        {
            sound_str = pSettings->r_string(section, "artefact_born_sound");
            m_ArtefactBornSound.create(sound_str, st_Effect, sg_SourceType);
        }

        m_fThrowOutPower = pSettings->r_float(section, "throw_out_power");
        m_fArtefactSpawnHeight = pSettings->r_float(section, "artefact_spawn_height");

        LPCSTR l_caParameters = pSettings->r_string(section, "artefacts");

        u16 m_wItemCount = (u16)_GetItemCount(l_caParameters);
        R_ASSERT2(!(m_wItemCount & 1), "Invalid number of parameters in string 'artefacts' in the 'system.ltx'!");
        m_wItemCount >>= 1;

        m_ArtefactSpawn.clear();
        string512 l_caBuffer;

        float total_probability = 0.f;

        m_ArtefactSpawn.resize(m_wItemCount);
        for (u16 i = 0; i < m_wItemCount; ++i)
        {
            ARTEFACT_SPAWN& artefact_spawn = m_ArtefactSpawn[i];
            artefact_spawn.section = _GetItem(l_caParameters, i << 1, l_caBuffer);
            artefact_spawn.probability = (float)atof(_GetItem(l_caParameters, (i << 1) | 1, l_caBuffer));
            total_probability += artefact_spawn.probability;
        }

        R_ASSERT3(!fis_zero(total_probability), "The probability of artefact spawn is zero!", *cName());
        //нормализировать вероятности
        for (u32 i = 0; i < m_ArtefactSpawn.size(); ++i)
        {
            m_ArtefactSpawn[i].probability = m_ArtefactSpawn[i].probability / total_probability;
        }
    }

    m_ef_anomaly_type = pSettings->r_u32(section, "ef_anomaly_type");
    m_ef_weapon_type = pSettings->r_u32(section, "ef_weapon_type");

    DestroyAfterBlowout = READ_IF_EXISTS(pSettings, r_bool, section, "DestroyAfterBlowout", false);

    m_b_always_fastmode = READ_IF_EXISTS(pSettings, r_bool, section, "always_fast_mode", false);

    nlc_beat_load(section);
    m_nlc_snd_fade = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_sound_fade", 0.4f), 0.f, 1.f);
    m_nlc_snd_reach = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_sound_reach", 1.4f), 1.f, 4.f);
    for (ref_sound* snd : {&m_idle_sound, &m_accum_sound, &m_awaking_sound, &m_blowout_sound, &m_nlc_burst_sound, &m_hit_sound, &m_entrance_sound})
        nlc_sound_shape(*snd);
    for (ref_sound& snd : m_nlc_beat_sounds)
        nlc_sound_shape(snd);
    if (LPCSTR list = READ_IF_EXISTS(pSettings, r_string, section, "nlc_touch_sounds", nullptr); list && *list)
    {
        for (int i = 0, n = _GetItemCount(list); i < n; ++i)
        {
            string_path one;
            _GetItem(list, i, one);
            m_nlc_touch_snds.emplace_back().create(one, st_Effect, sg_SourceType);
            nlc_sound_shape(m_nlc_touch_snds.back());
        }
        m_nlc_touch_gap = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_touch_sound_gap", m_nlc_touch_gap);
        m_nlc_touch_gap.x = std::clamp(m_nlc_touch_gap.x, 0.1f, 60.f);
        m_nlc_touch_gap.y = std::clamp(m_nlc_touch_gap.y, m_nlc_touch_gap.x, 60.f);
    }
    m_nlc_spent = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_spent", false);
    m_nlc_spent_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_spent_particles", "");
    m_nlc_spent_warn = std::max(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_spent_warn", 500), 1u);
    m_nlc_ground_fit = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_ground_fit", false);
    m_nlc_ground_fx = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_ground_fx", false);
    m_nlc_room_light = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_fx_room_light", false);
    m_nlc_ground_tilt = m_nlc_ground_fit && READ_IF_EXISTS(pSettings, r_bool, section, "nlc_ground_tilt", false);
    m_nlc_hop = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_hop_height", 0.f), 0.f, 10.f);
    m_nlc_hop_punch = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_hop_punch", m_nlc_hop), 0.f, 20.f);
    m_nlc_hop_field = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_hop_field", 0.7f), 0.1f, 2.f);
    m_nlc_hop_press = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_hop_press", 180);
    m_nlc_throw = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_throw_height", 0.f), 0.f, 10.f);
    m_nlc_throw_bolt = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_throw_bolt", 0.f), 0.f, 10.f);
    m_nlc_mob_damage = READ_IF_EXISTS(pSettings, r_float, section, "nlc_mob_damage", -1.f);
    m_nlc_blast_upright = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_blowout_upright", false);
    m_nlc_blast_height = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_blowout_height", 0.f), 0.f);
    m_nlc_blast_low = READ_IF_EXISTS(pSettings, r_string, section, "nlc_blowout_low_particles", "");
    m_nlc_trace_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_trace_particles", "");
    m_nlc_trace_grass = READ_IF_EXISTS(pSettings, r_string, section, "nlc_trace_grass_particles", "");
    m_nlc_sleep_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_sleep_particles", "");
    m_nlc_sleep_gap = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_sleep_gap", m_nlc_sleep_gap);
    m_nlc_rain_ptcl = READ_IF_EXISTS(pSettings, r_string, section, "nlc_rain_particles", "");
    m_nlc_rain_beat = READ_IF_EXISTS(pSettings, r_string, section, "nlc_rain_beat_particles", "");
    m_nlc_eaten = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_grass_eaten", 0.f), 0.f, 1.f);
    m_nlc_eaten_r = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_grass_eaten_radius", 0.f), 0.f, 8.f);
}

BOOL CCustomZone::net_Spawn(CSE_Abstract* DC)
{
    if (!inherited::net_Spawn(DC))
        return (FALSE);

    CSE_Abstract* e = (CSE_Abstract*)(DC);
    CSE_ALifeCustomZone* Z = smart_cast<CSE_ALifeCustomZone*>(e);
    VERIFY(Z);

    m_fMaxPower = pSettings->r_float(cNameSect(), "max_start_power");
    m_fAttenuation = pSettings->r_float(cNameSect(), "attenuation");
    m_dwPeriod = pSettings->r_u32(cNameSect(), "period");
    m_owner_id = Z->m_owner_id;
    if (m_owner_id != u32(-1))
        m_ttl = Device.dwTimeGlobal + 40000; // 40 sec
    else
        m_ttl = u32(-1);

    m_TimeToDisable = Z->m_disabled_time * 1000;
    m_TimeToEnable = Z->m_enabled_time * 1000;
    m_TimeShift = Z->m_start_time_shift * 1000;
    m_StartTime = Device.dwTimeGlobal;
    UseOnOffTime = (m_TimeToDisable != 0) && (m_TimeToEnable != 0);

    //добавить источники света
    if (IdleLight)
    {
        m_pIdleLight = ::Render->light_create();
        m_pIdleLight->set_shadow(IdleLightShadow);

        if (IdleLightVolumetric)
        {
            m_pIdleLight->set_volumetric(true);
            m_pIdleLight->set_volumetric_intensity(IdleLightVolumetricIntensity);
            m_pIdleLight->set_volumetric_distance(IdleLightVolumetricDistance);
        }
        m_pIdleLight->set_moveable(smart_cast<CTorridZone*>(this));
    }
    else
        m_pIdleLight = NULL;

    if (BlowoutLight)
    {
        m_pLight = ::Render->light_create();
        m_pLight->set_shadow(BlowoutLightShadow);

        if (BlowLightVolumetric)
        {
            m_pLight->set_volumetric(true);
            m_pLight->set_volumetric_intensity(BlowLightVolumetricIntensity);
            m_pLight->set_volumetric_distance(BlowLightVolumetricDistance);
        }
        m_pLight->set_moveable(smart_cast<CTorridZone*>(this));
    }
    else
        m_pLight = NULL;

    if (!m_nlc_beats.empty())
    {
        if (m_nlc_beat_light_range > 0.f)
        {
            m_nlc_beat_light = ::Render->light_create();
            m_nlc_beat_light->set_shadow(false);
        }
        // neighbours do not beat together
        m_nlc_beat_index = ID() % m_nlc_beats.size();
        m_nlc_beat_wait = s32((u32(ID()) * 377u) % std::max(m_nlc_beat_period, 1u));
        m_nlc_beat_strike = -1;
        m_nlc_beat_left = m_nlc_beat_shine = 0.f;
    }
    if (m_sIdleParticles.size() && !strncmp(m_sIdleParticles.c_str(), "nlc\\zhar", 8)) // NLC: a Burner is what r_nlc_cost compares with
        for (ref_light* L : {&m_pIdleLight, &m_pLight, &m_nlc_beat_light})
            if (*L)
                (*L)->nlc_cost = nlcCostBurnerLight;
    m_nlc_is_spent = m_nlc_pulling = m_nlc_ground_done = m_nlc_room_done = m_nlc_gas_done = false;
    m_nlc_ground_tilted = m_nlc_ground_tilt && g_nlc_zone_tilt;
    m_nlc_sleep = -1.f;
    m_nlc_wet = 0.f;
    m_nlc_wet_next = 0;
    m_nlc_hop_t = -1;
    m_nlc_thrown.clear();
    m_nlc_no_drag.clear();
    m_nlc_flight = {};
    m_nlc_tug = 0.f;
    m_nlc_hum = 1.f;
    m_nlc_react_next = 0;

    setEnabled(TRUE);

    // NLC anomaly haze: profile and its levels list, before the idle particles: gas asks how far it may spread
    m_nlc_haze = -1;
    m_nlc_haze_gas = false;
    m_nlc_haze_on = m_nlc_haze_vol_off = m_nlc_haze_ptcl_hidden = m_nlc_haze_ptcl_swapped = false;
    m_nlc_haze_ptcl_orig = m_sIdleParticles;
    m_nlc_haze_sun_next = 0;
    if (m_nlc_haze_list.size())
    {
        // NLC .216: a comma list, the first profile whose levels list allows this level ( e.g. haze_buzz underground,
        // haze_buzz_weak elsewhere ); the registry is keyed by the chosen name
        const xr_string list = m_nlc_haze_list.c_str();
        const int cnt = _GetItemCount(list.c_str());
        string256 one;
        for (int i = 0; i < cnt && m_nlc_haze < 0; ++i)
        {
            _GetItem(list.c_str(), i, one);
            const int idx = one[0] ? nlc_haze_profile_find(one) : -1;
            if (idx >= 0 && nlc_haze_profile_level_ok(idx, Level().name().c_str()))
            {
                m_nlc_haze = idx;
                m_nlc_haze_name = one;
                m_nlc_haze_gas = nlc_haze_profile_get(idx)->shape == 4;
            }
        }
    }

    PlayIdleParticles();
    nlc_grass_eaten(true); // NLC

    m_eZoneState = eZoneStateIdle;
    m_iPreviousStateTime = m_iStateTime = 0;

    if (m_effector)
        m_effector->SetRadius(CFORM()->getSphere().R);

    m_dwLastTimeMoved = Device.dwTimeGlobal;
    m_vPrevPos.set(Position());

    m_fDistanceToCurEntity = flt_max;
    m_bBlowoutWindActive = false;

    o_fastmode = true; // start initially with fast-mode enabled
    if (spawn_ini() && spawn_ini()->line_exist("fast_mode", "always_fast"))
    {
        m_b_always_fastmode = spawn_ini()->r_bool("fast_mode", "always_fast");
    }

    return (TRUE);
}

void CCustomZone::net_Destroy()
{
    m_nlc_sleep = -1.f; // NLC: before StopIdleParticles
    nlc_flytrap_stasis(false); // NLC
    nlc_silence_register(false); // NLC
    nlc_drag_back(true);
    if (m_nlc_haze_on || m_nlc_haze >= 0)
        nlc_haze_remove(ID()); // NLC anomaly haze
    m_nlc_haze_on = false;
    if (m_nlc_lens >= 0)
    {
        nlc_lens_remove(ID()); // NLC
        nlc_echo_set(0.f);
    }
    nlc_grass_eaten(false); // NLC
    xr_delete(m_nlc_greedy);
    xr_delete(m_nlc_tendrils);

    StopIdleParticles();

    inherited::net_Destroy();

    StopWind();

    m_pLight.destroy();
    m_pIdleLight.destroy();
    m_nlc_beat_light.destroy(); // NLC
    for (ref_sound& snd : m_nlc_beat_sounds)
        snd.stop();

    CParticlesObject::Destroy(m_pIdleParticles);
    CParticlesObject::Destroy(m_nlc_spent_obj); // NLC
    CParticlesObject::Destroy(m_nlc_rain_obj);
    CParticlesObject::Destroy(m_nlc_trace_obj);

    if (m_effector)
        m_effector->Stop();
    //---------------------------------------------
    OBJECT_INFO_VEC_IT i = m_ObjectInfoMap.begin(), e = m_ObjectInfoMap.end();
    for (; e != i; ++i)
        exit_Zone(*i);
    m_ObjectInfoMap.clear();
}

void CCustomZone::net_Export(CSE_Abstract* E) { inherited::net_Export(E); }

bool CCustomZone::IdleState()
{
    UpdateOnOffState();

    return false;
}

bool CCustomZone::AwakingState()
{
    if (m_iStateTime >= m_StateTime[eZoneStateAwaking])
    {
        SwitchZoneState(eZoneStateBlowout);
        return true;
    }
    return false;
}

bool CCustomZone::BlowoutState()
{
    if (m_iStateTime >= m_StateTime[eZoneStateBlowout])
    {
        SwitchZoneState(eZoneStateAccumulate);
        return true;
    }
    return false;
}
bool CCustomZone::AccumulateState()
{
    if (m_iStateTime >= m_StateTime[eZoneStateAccumulate])
    {
        if (m_bZoneActive && !nlc_rearms_idle())
            SwitchZoneState(eZoneStateBlowout);
        else
            SwitchZoneState(eZoneStateIdle);

        return true;
    }
    return false;
}

void CCustomZone::UpdateWorkload(u32 dt)
{
    m_iPreviousStateTime = m_iStateTime;
    m_iStateTime += (int)dt;

    if (m_nlc_flytrap)
        nlc_flytrap_update(dt); // NLC
    if (m_nlc_silence)
        nlc_silence_register(IsEnabled()); // NLC: every update (the registry is cleared with the level)
    if (!m_nlc_beats.empty())
        nlc_beat_update(dt); // NLC: before the haze, which takes the light of the flash
    if (m_nlc_haze >= 0)
        nlc_haze_update(); // NLC anomaly haze
    if (m_nlc_lens >= 0)
    {
        nlc_lens_update(); // NLC
        nlc_drain_update(dt);
    }
    if (m_nlc_rain_ptcl.size())
        nlc_rain_update(); // NLC
    if (!m_nlc_no_drag.empty())
        nlc_drag_back(false);
    nlc_trace_update(); // NLC
    if (m_nlc_tendrils_name.size())
        nlc_tendrils_update(dt); // NLC

    if (!IsEnabled())
    {
        if (nlc_asleep())
            nlc_sleep_update(dt); // NLC
        if (m_effector)
            m_effector->Stop();
        // KRodin: чуть переделал фикс неотключения света после отключения аномалии. Это более оптимальный вариант, на мой взгляд.
        if (m_pIdleLight && m_pIdleLight->get_active())
            StopIdleLight();
        if (m_pLight && m_pLight->get_active())
            StopBlowoutLight();
        return;
    }

    UpdateIdleLight();

    switch (m_eZoneState)
    {
    case eZoneStateIdle: IdleState(); break;
    case eZoneStateAwaking: AwakingState(); break;
    case eZoneStateBlowout: BlowoutState(); break;
    case eZoneStateAccumulate: AccumulateState(); break;
    case eZoneStateDisabled: break;
    default: NODEFAULT;
    }

    // NLC: after the state, which may just have changed
    if (m_nlc_spent)
        nlc_spent_update();
    if (m_nlc_beat_tug > 0.f || m_nlc_pull_clock > 0.f)
        nlc_clock_update(dt);
    if (m_nlc_hop > 0.f)
        nlc_hop_update(dt);
    if (m_nlc_grass_tug > 0.f)
        nlc_grass_update(dt);
    if (m_nlc_ground_tilt && m_nlc_ground_tilted != !!g_nlc_zone_tilt)
    {
        m_nlc_ground_tilted = !!g_nlc_zone_tilt;
        if (m_pIdleParticles)
            nlc_fx_place(m_pIdleParticles);
    }

    //вычислить время срабатывания зоны
    if (m_bZoneActive)
        m_dwDeltaTime += dt;
    else
        m_dwDeltaTime = 0;

    if (m_dwDeltaTime > m_dwPeriod)
    {
        m_dwDeltaTime = m_dwPeriod;
    }

    if (Level().CurrentEntity())
    {
        m_fDistanceToCurEntity = Level().CurrentEntity()->Position().distance_to(Position());

        if (m_effector)
            m_effector->Update(m_fDistanceToCurEntity);
    }

    if (m_pLight && m_pLight->get_active())
        UpdateBlowoutLight();
}

// called only in "fast-mode"
void CCustomZone::UpdateCL()
{
    inherited::UpdateCL();
    if (o_fastmode)
        UpdateWorkload(Device.dwTimeDelta);
}

// called as usual
void CCustomZone::shedule_Update(u32 dt)
{
    m_bZoneActive = false;

    if (IsEnabled())
    {
        const Fsphere& s = CFORM()->getSphere();
        Fvector P;
        XFORM().transform_tiny(P, s.P);

        // update
        feel_touch_update(P, s.R);

        //пройтись по всем объектам в зоне
        //и проверить их состояние
        for (OBJECT_INFO_VEC_IT it = m_ObjectInfoMap.begin(); m_ObjectInfoMap.end() != it; ++it)
        {
            CObject* pObject = (*it).object;
            if (!pObject)
                continue;
            CEntityAlive* pEntityAlive = smart_cast<CEntityAlive*>(pObject);
            SZoneObjectInfo& info = (*it);

            info.time_in_zone += dt;

            if (pEntityAlive && !pEntityAlive->g_Alive() && info.death_in_zone != true)
            {
                info.death_in_zone = true;
                if (nlc_zone_ambient(pObject)) // NLC: a dead rat counts like any other thing
                    info.zone_ignore = IgnoreAny || IgnoreNonAlive || (info.small_object && IgnoreSmall);
                m_bBornOnBlowoutFlag = true;
            }
            if ((!info.small_object && m_iDisableHitTime != -1 && (int)info.time_in_zone > m_iDisableHitTime) ||
                (info.small_object && m_iDisableHitTimeSmall != -1 && (int)info.time_in_zone > m_iDisableHitTimeSmall))
            {
                if (!pEntityAlive || !pEntityAlive->g_Alive())
                    info.zone_ignore = true;
            }
            if (m_iDisableIdleTime != -1 && (int)info.time_in_zone > m_iDisableIdleTime)
            {
                CPhysicsShellHolder* holder = smart_cast<CPhysicsShellHolder*>(pObject);
                if ((!pEntityAlive || !pEntityAlive->g_Alive()) && holder)
                    StopObjectIdleParticles(holder);
            }

            if (!pObject->getDestroy())
                nlc_look_at(info); // NLC

            //если есть хотя бы один не дисабленый объект, то
            //зона считается активной
            if (info.zone_ignore == false && nlc_sets_off(info))
                m_bZoneActive = true;
        }

        if (nlc_quiet())
            m_bZoneActive = false; // NLC
        if (eZoneStateIdle == m_eZoneState)
            CheckForAwaking();

        inherited::shedule_Update(dt);

        // check "fast-mode" border
        float cam_distance = Device.vCameraPosition.distance_to(P) - s.R;
        // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.1d ): a zone at work is updated every frame as far as objects are online, few are
        // at a time; one at rest within the old distance, or as far as its beats are shown
        const bool nlc_busy = m_eZoneState == eZoneStateAwaking || m_eZoneState == eZoneStateBlowout || m_eZoneState == eZoneStateAccumulate;
        const float nlc_fast_dist = nlc_busy ? NLC_FASTMODE_BUSY : std::max(FASTMODE_DISTANCE, m_nlc_beats.empty() ? 0.f : m_nlc_beat_dist);
        if (cam_distance > nlc_fast_dist && !m_b_always_fastmode)
            o_switch_2_slow();
        else
            o_switch_2_fast();

        if (!o_fastmode)
            UpdateWorkload(dt);

        if (cam_distance < ps_ssfx_int_grass_params_1.w)
            GrassZoneUpdate();
        else
        {
            // Out of range, fadeOut if a grassbender_id is assigned
            if (grassbender_id && m_nlc_grass_tug > 0.f) // NLC: nlc_grass_update lets it rise first
            {
                m_nlc_grass_out = true;
                if (_abs(m_nlc_grass) < 0.02f)
                    GrassBenderRelease();
            }
            else if (grassbender_id)
            {
                // If the ID doesn't match... Just remove the grassbender_id.
                if (auto* b = g_pGamePersistent->GrassBenderFind(grassbender_id, ID()))
                {
                    b->str_target += IGame_Persistent::GrassBenderToValue(b->str_target, 0.0f, 4.0f, false);

                    // Remove ( Don't worry, GrassBenderToValue() it's going to get the == 0 )
                    if (b->str_target <= 0.f)
                        g_pGamePersistent->GrassBendersRemoveByIndex(grassbender_id);
                }
                else
                {
                    grassbender_id = 0;
                }
            }
        }
    }
    else if (m_keep_update)
        inherited::shedule_Update(dt);

    if (nlc_asleep() || (nlc_tendrils_on() && !IsEnabled())) // NLC: its traces and its waking go on; a fed Greedy closes and opens
    {
        if (Device.vCameraPosition.distance_to(Position()) > std::max(FASTMODE_DISTANCE, m_nlc_beats.empty() ? 0.f : m_nlc_beat_dist) && !m_b_always_fastmode)
            o_switch_2_slow();
        else
            o_switch_2_fast();
        if (!o_fastmode)
            UpdateWorkload(dt);
    }

    UpdateOnOffState();

    if (LastBlowoutTime && (Device.dwTimeGlobal - LastBlowoutTime) > 300)
        DestroyObject();
}

void CCustomZone::CheckForAwaking()
{
    if (m_bZoneActive && eZoneStateIdle == m_eZoneState)
        SwitchZoneState(eZoneStateAwaking);
}

void CCustomZone::feel_touch_new(CObject* O)
{
    if (smart_cast<CActor*>(O) && O == Level().CurrentEntity())
        m_pLocalActor = smart_cast<CActor*>(O);

    CGameObject* pGameObject = smart_cast<CGameObject*>(O);
    CEntityAlive* pEntityAlive = smart_cast<CEntityAlive*>(pGameObject);
    CArtefact* pArtefact = smart_cast<CArtefact*>(pGameObject);

    SZoneObjectInfo object_info;
    object_info.object = pGameObject;

    if (pEntityAlive)
    {
        if (pEntityAlive->g_Alive())
            object_info.nonalive_object = false;
        else
        {
            object_info.nonalive_object = true;
            object_info.death_in_zone = true;
        }
    }
    else
        object_info.nonalive_object = true;

    if (pGameObject->Radius() < SMALL_OBJECT_RADIUS)
        object_info.small_object = true;
    else
        object_info.small_object = false;

    const bool nlc_ambient = nlc_zone_spares(O);
    if (IgnoreAny || (object_info.small_object && IgnoreSmall) || (object_info.nonalive_object && IgnoreNonAlive) || (pArtefact && IgnoreArtefact) || nlc_ambient)
        object_info.zone_ignore = true;
    else
        object_info.zone_ignore = false;

    const bool nlc_fell_back = object_info.nonalive_object && nlc_was_thrown(pGameObject->ID()); // NLC: thrown up by this zone before
    if (nlc_fell_back)
        object_info.zone_ignore = true;

    enter_Zone(object_info);
    m_ObjectInfoMap.push_back(object_info);

    if (IsEnabled())
    {
        // NLC: the small reaction to an object the zone ignores: the entrance effect, and a tug if the zone has them. Not for
        // every rat of a pack
        const bool react = Device.dwTimeGlobal >= m_nlc_react_next && !nlc_fell_back;
        if (object_info.zone_ignore && react && !IgnoreAny)
        {
            m_nlc_react_next = Device.dwTimeGlobal + 300;
            if ((m_nlc_beat_tug > 0.f || m_nlc_hop > 0.f) && m_eZoneState == eZoneStateIdle)
                m_nlc_beat_wait = 0;
        }
        if (!nlc_ambient)
        {
            if (!nlc_fell_back)
                PlayEntranceParticles(pGameObject);
            PlayObjectIdleParticles(pGameObject);
        }
        else if (react && !IgnoreAny)
            PlayEntranceParticles(pGameObject);
    }
};

void CCustomZone::feel_touch_delete(CObject* O)
{
#ifdef DEBUG
    if (bDebug)
        Msg("%s %s", *O->cName(), "leaving a zone.");
#endif

    if (smart_cast<CActor*>(O))
        m_pLocalActor = NULL;
    CGameObject* pGameObject = smart_cast<CGameObject*>(O);
    if (!pGameObject->getDestroy())
    {
        StopObjectIdleParticles(pGameObject);
    }

    OBJECT_INFO_VEC_IT it = std::find(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), pGameObject);
    if (it != m_ObjectInfoMap.end())
    {
        exit_Zone(*it);
        m_ObjectInfoMap.erase(it);
    }
}

// NLC: a campfire or a candle is a physic_object with the visual of a rucksack; ogse_campfire.is_koster_custom_data names the same marks
static bool nlc_is_campfire(CGameObject* O)
{
    const CInifile* ini = smart_cast<CPhysicObject*>(O) ? O->spawn_ini() : nullptr;
    if (!ini)
        return false;
    if (ini->section_exist("koster_logic") || ini->section_exist("candle_logic"))
        return true;
    LPCSTR cfg = ini->section_exist("logic") && ini->line_exist("logic", "cfg") ? ini->r_string("logic", "cfg") : nullptr;
    return cfg && (strstr(cfg, "koster") || strstr(cfg, "candle"));
}

BOOL CCustomZone::feel_touch_contact(CObject* O)
{
    if (smart_cast<CCustomZone*>(O))
        return FALSE;
    if (smart_cast<CBreakableObject*>(O))
        return FALSE;
    if (0 == smart_cast<IKinematics*>(O->Visual()))
        return FALSE;

    if (O->ID() == ID() || nlc_visible_body(O))
        return (FALSE);

    CGameObject* object = smart_cast<CGameObject*>(O);
    if (!object || !object->IsVisibleForZones())
        return (FALSE);

    if (!((CCF_Shape*)CFORM())->Contact(O))
        return (FALSE);

    if (nlc_is_campfire(object))
        return FALSE;

    return (object->feel_touch_on_contact(this));
}

float CCustomZone::RelativePower(float dist)
{
    float radius = effective_radius();
    float power = radius < dist ? 0 : (1.f - m_fAttenuation * (dist / radius) * (dist / radius));
    return power < 0 ? 0 : power;
}
float CCustomZone::effective_radius() { return Radius() * m_fEffectiveRadius; }

float CCustomZone::distance_to_center(CObject* O)
{
    Fvector P;
    XFORM().transform_tiny(P, CFORM()->getSphere().P);
    return P.distance_to(O->Position());
}
float CCustomZone::Power(float dist) { return m_fMaxPower * RelativePower(dist); }

void CCustomZone::PlayIdleParticles()
{
    const bool wakes = nlc_asleep(); // NLC: it hums already, and its litter goes on lying there
    if (!wakes || !m_idle_sound._feedback())
        m_idle_sound.play_at_pos(0, Position(), true);
    else
        m_idle_sound.set_volume(1.f);

    if (wakes && m_pIdleParticles)
    {
        m_pIdleParticles->nlc_set_color(1.f, 1.f, 1.f, 1.f);
        m_pIdleParticles->nlc_set_tall(1.f);
    }
    if (*m_sIdleParticles && !(wakes && m_pIdleParticles && m_pIdleParticles->IsPlaying()))
    {
        if (!m_pIdleParticles)
        {
            string256 buf;
            m_pIdleParticles = CParticlesObject::Create(nlc_ground_ptcl(m_sIdleParticles, buf), FALSE);
        }
        nlc_fx_place(m_pIdleParticles);
        m_pIdleParticles->Play(false);
    }

    StartIdleLight();
}

void CCustomZone::StopIdleParticles()
{
    const bool lies = nlc_asleep() && !m_nlc_pulling; // NLC: it only falls asleep: nlc_sleep_update goes on with them ( while pulling no new pieces come any more )
    if (!nlc_asleep())
        m_idle_sound.stop();
    m_nlc_is_spent = m_nlc_pulling = false; // NLC
    m_nlc_hum = 1.f;
    if (m_nlc_spent_obj)
        CParticlesObject::SoftRelease(m_nlc_spent_obj, 500);

    // NLC .52 ( docs/PARTICLE_LIGHTING_DESIGN.md B2.2 ): the zone is switched off or removed: its idle particles wind down
    // on their own; PlayIdleParticles creates a new object
    if (m_pIdleParticles && !lies)
    {
        if (m_nlc_beat_tug > 0.f)
            m_pIdleParticles->nlc_set_time_k(1.f); // not frozen between two tugs
        CParticlesObject::SoftRelease(m_pIdleParticles, nlc_ptcl_cfg().idle_release_ms);
    }

    StopIdleLight();
}

void CCustomZone::StartIdleLight()
{
    if (m_pIdleLight)
    {
        m_pIdleLight->set_range(m_fIdleLightRange);
        Fvector pos = Position();
        pos.y += m_fIdleLightHeight;
        m_pIdleLight->set_position(pos);
        m_pIdleLight->set_active(true);
    }
}
void CCustomZone::StopIdleLight()
{
    if (m_pIdleLight)
        m_pIdleLight->set_active(false);
}
void CCustomZone::UpdateIdleLight()
{
    if (!m_pIdleLight || !m_pIdleLight->get_active())
        return;

    VERIFY(m_pIdleLAnim);

    int frame = 0;
    u32 clr = m_pIdleLAnim->CalculateBGR(Device.fTimeGlobal, frame); // возвращает в формате BGR
    Fcolor fclr;
    fclr.set((float)color_get_B(clr) / 255.f, (float)color_get_G(clr) / 255.f, (float)color_get_R(clr) / 255.f, 1.f);

    float range = m_fIdleLightRange + m_fIdleLightRangeDelta * ::Random.randF(-1.f, 1.f);
    m_pIdleLight->set_range(range);
    m_pIdleLight->set_color(fclr);
    m_nlc_haze_idle_col.set(fclr.r, fclr.g, fclr.b); // NLC anomaly haze ( the base range: the random flicker made the haze blink )
    m_nlc_haze_idle_range = m_fIdleLightRange;

    Fvector pos = Position();
    pos.y += m_fIdleLightHeight;
    m_pIdleLight->set_position(pos);
}

void CCustomZone::PlayBlowoutParticles()
{
    if (!m_sBlowoutParticles)
        return;

    CParticlesObject* pParticles;
    string256 buf;
    const shared_str& blast = m_nlc_haze_ptcl_swapped && m_nlc_haze_blast.size() ? m_nlc_haze_blast : m_sBlowoutParticles; // NLC
    pParticles = CParticlesObject::Create(
        nlc_ground_ptcl(m_nlc_blast_low.size() && nlc_room_above(m_nlc_blast_height) < m_nlc_blast_height ? m_nlc_blast_low : blast, buf), TRUE);
    nlc_fx_place(pParticles, m_nlc_blast_upright);
    pParticles->Play(false);

    m_fBlowoutTimeLeft = Device.dwTimeGlobal + m_BendGrass_Blowout_time;

    if (DestroyAfterBlowout)
        LastBlowoutTime = Device.dwTimeGlobal;
}

// Whoever stands in it is heard now and then, whoever comes in at once
void CCustomZone::nlc_touch_sound(const Fvector& at, bool entered)
{
    const u32 now = Device.dwTimeGlobal;
    const int n = int(m_nlc_touch_snds.size());
    if (!n || (entered ? now < m_nlc_touch_snd_at + 350 : now < m_nlc_touch_snd_next))
        return;
    m_nlc_touch_snd_at = now;
    m_nlc_touch_snd_next = now + u32(::Random.randF(m_nlc_touch_gap.x, m_nlc_touch_gap.y) * 1000.f);
    int i = ::Random.randI(n);
    if (i == m_nlc_touch_snd_last)
        i = (i + 1) % n;
    m_nlc_touch_snd_last = i;
    m_nlc_touch_snds[i].play_at_pos(nullptr, at);
}

void CCustomZone::nlc_entrance_sound(const Fvector& at)
{
    if (m_nlc_touch_snds.empty())
        m_entrance_sound.play_at_pos(0, at);
    else
        nlc_touch_sound(at, true);
}

void CCustomZone::PlayHitParticles(CGameObject* pObject)
{
    if (nlc_sounds_later(pObject))
        ;
    else if (m_nlc_touch_snds.empty())
        m_hit_sound.play_at_pos(0, pObject->Position());
    else
        nlc_touch_sound(pObject->Position(), false);

    shared_str particle_str = NULL;

    if (pObject->Radius() < SMALL_OBJECT_RADIUS)
    {
        if (!m_sHitParticlesSmall)
            return;
        particle_str = m_sHitParticlesSmall;
    }
    else
    {
        if (!m_sHitParticlesBig)
            return;
        particle_str = m_sHitParticlesBig;
    }

    if (particle_str.size())
    {
        CParticlesPlayer* PP = smart_cast<CParticlesPlayer*>(pObject);
        if (PP)
        {
            u16 play_bone = PP->GetRandomBone();
            if (play_bone != BI_NONE)
                PP->StartParticles(particle_str, play_bone, Fvector().set(0, 1, 0), ID());
        }
    }
}

void CCustomZone::PlayEntranceParticles(CGameObject* pObject)
{
    if (!IsEnabled() || nlc_quiet())
        return;

    if (!nlc_sounds_later(pObject))
        nlc_entrance_sound(pObject->Position());

    shared_str particle_str = NULL;

    if (pObject->Radius() < SMALL_OBJECT_RADIUS)
    {
        if (!m_sEntranceParticlesSmall)
            return;
        particle_str = m_sEntranceParticlesSmall;
    }
    else
    {
        if (!m_sEntranceParticlesBig)
            return;
        particle_str = m_sEntranceParticlesBig;
    }

    Fvector vel;
    CPhysicsShellHolder* shell_holder = smart_cast<CPhysicsShellHolder*>(pObject);
    if (shell_holder)
        shell_holder->PHGetLinearVell(vel);
    else
        vel.set(0, 0, 0);

    //выбрать случайную косточку на объекте
    CParticlesPlayer* PP = smart_cast<CParticlesPlayer*>(pObject);
    if (PP)
    {
        u16 play_bone = PP->GetRandomBone();
        if (play_bone != BI_NONE)
        {
            CParticlesObject* pParticles = CParticlesObject::Create(*particle_str, TRUE);
            Fmatrix xform;

            Fvector dir;
            if (fis_zero(vel.magnitude()))
                dir.set(0, 1, 0);
            else
            {
                dir.set(vel);
                dir.normalize();
            }

            PP->MakeXFORM(pObject, play_bone, dir, Fvector().set(0, 0, 0), xform);
            pParticles->UpdateParent(xform, vel);
            {
                pParticles->Play(false);
                //. <-->
                //. PP->StartParticles (particle_str, play_bone, dir, ID());
            }
        }
    }
}

void CCustomZone::PlayBulletParticles(Fvector& pos)
{
    if (m_nlc_touch_snds.empty())
        m_entrance_sound.play_at_pos(0, pos);
    else
        nlc_touch_sound(pos, true);

    if (!m_sEntranceParticlesSmall)
        return;

    CParticlesObject* pParticles;
    pParticles = CParticlesObject::Create(*m_sEntranceParticlesSmall, TRUE);

    Fmatrix M;
    M = XFORM();
    M.c.set(pos);

    pParticles->UpdateParent(M, {});
    pParticles->Play(false);
}

void CCustomZone::PlayObjectIdleParticles(CGameObject* pObject)
{
    if (nlc_quiet())
        return; // NLC
    CParticlesPlayer* PP = smart_cast<CParticlesPlayer*>(pObject);
    if (!PP)
        return;

    shared_str particle_str = NULL;

    //разные партиклы для объектов разного размера
    if (pObject->Radius() < SMALL_OBJECT_RADIUS)
    {
        if (!m_sIdleObjectParticlesSmall)
            return;
        particle_str = m_sIdleObjectParticlesSmall;
    }
    else
    {
        if (!m_sIdleObjectParticlesBig)
            return;
        particle_str = m_sIdleObjectParticlesBig;
    }

    //запустить партиклы на объекте
    //. new
    PP->StopParticles(particle_str, BI_NONE, true);

    PP->StartParticles(particle_str, Fvector().set(0, 1, 0), ID());
    if (!IsEnabled())
        PP->StopParticles(particle_str, BI_NONE, true);
}

void CCustomZone::StopObjectIdleParticles(CGameObject* pObject)
{
    //. new
    if (m_bIdleObjectParticlesDontStop && !pObject->cast_actor())
        return;

    CParticlesPlayer* PP = smart_cast<CParticlesPlayer*>(pObject);
    if (!PP)
        return;

    OBJECT_INFO_VEC_IT it = std::find(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), pObject);
    if (m_ObjectInfoMap.end() == it)
        return;

    shared_str particle_str = NULL;
    //разные партиклы для объектов разного размера
    if (pObject->Radius() < SMALL_OBJECT_RADIUS)
    {
        if (!m_sIdleObjectParticlesSmall)
            return;
        particle_str = m_sIdleObjectParticlesSmall;
    }
    else
    {
        if (!m_sIdleObjectParticlesBig)
            return;
        particle_str = m_sIdleObjectParticlesBig;
    }

    // NLC: object_particles_soft_stop lets the emitted particles live out instead of vanishing with the emitter
    PP->StopParticles(particle_str, BI_NONE, !m_nlc_soft_object_particles);
    if (m_nlc_particles_log)
        Msg("~ [zone_particles] [%s]: idle [%s] stopped on [%s] (soft %d)", cName().c_str(), particle_str.c_str(), pObject->cName().c_str(), m_nlc_soft_object_particles);
}

void CCustomZone::Hit(SHit* pHDS)
{
    Fmatrix M;
    M.identity();
    M.translate_over(pHDS->p_in_bone_space);
    M.mulA_43(XFORM());
    PlayBulletParticles(M.c);
}

void CCustomZone::StartBlowoutLight()
{
    if (!m_pLight || m_fLightTime <= 0.f)
        return;

    m_fLightTimeLeft = m_fLightTime;

    m_pLight->set_color(m_LightColor.r, m_LightColor.g, m_LightColor.b);
    m_pLight->set_range(m_fLightRange);

    Fvector pos = Position();
    pos.y += m_fLightHeight;
    m_pLight->set_position(pos);
    m_pLight->set_active(true);
}

void CCustomZone::StopBlowoutLight()
{
    m_fLightTimeLeft = 0.f;
    m_pLight->set_active(false);
}

void CCustomZone::UpdateBlowoutLight()
{
    if (m_fLightTimeLeft > 0)
    {
        m_fLightTimeLeft -= Device.fTimeDelta;
        clamp(m_fLightTimeLeft, 0.0f, m_fLightTime);

        float scale = m_fLightTimeLeft / m_fLightTime;
        scale = powf(scale + EPS_L, 0.15f);
        float r = m_fLightRange * scale;
        VERIFY(_valid(r));
        m_pLight->set_color(m_LightColor.r * scale, m_LightColor.g * scale, m_LightColor.b * scale);
        m_pLight->set_range(r);

        Fvector pos = Position();
        pos.y += m_fLightHeight;
        m_pLight->set_position(pos);
    }
    else
        StopBlowoutLight();
}

void CCustomZone::AffectObjects()
{
    if (m_dwAffectFrameNum == Device.dwFrame)
        return;
    m_dwAffectFrameNum = Device.dwFrame;

    if (Device.dwPrecacheFrame)
        return;

    OBJECT_INFO_VEC_IT it;
    for (it = m_ObjectInfoMap.begin(); m_ObjectInfoMap.end() != it; ++it)
    {
        if (!(*it).object->getDestroy())
            Affect(&(*it));
    }

    m_dwDeltaTime = 0;
}

void CCustomZone::UpdateBlowout()
{
    if (m_dwBlowoutParticlesTime >= (u32)m_iPreviousStateTime && m_dwBlowoutParticlesTime < (u32)m_iStateTime)
        PlayBlowoutParticles();

    if (m_dwBlowoutLightTime >= (u32)m_iPreviousStateTime && m_dwBlowoutLightTime < (u32)m_iStateTime)
        StartBlowoutLight();

    if (m_dwBlowoutSoundTime >= (u32)m_iPreviousStateTime && m_dwBlowoutSoundTime < (u32)m_iStateTime)
        m_blowout_sound.play_at_pos(0, Position());

    if (BlowoutWind && m_dwBlowoutWindTimeStart >= (u32)m_iPreviousStateTime && m_dwBlowoutWindTimeStart < (u32)m_iStateTime)
        StartWind();

    UpdateWind();

    if (m_dwBlowoutExplosionTime >= (u32)m_iPreviousStateTime && m_dwBlowoutExplosionTime < (u32)m_iStateTime)
    {
        if (m_nlc_burst_sound._handle())
            m_nlc_burst_sound.play_at_pos(0, Position());
        AffectObjects();
        if (!m_nlc_by_bolt) // NLC
            BornArtefact(false);
        if (m_nlc_hop > 0.f)
            nlc_hop_kick(true); // NLC

        if (m_BendGrass_Blowout)
            g_pGamePersistent->GrassBendersAddExplosion(ID(), Position(), {0, -99, 0}, 1.33f, m_BendGrass_Blowout_speed, 1.0f, m_BendGrass_Blowout_radius);
    }
}

void CCustomZone::OnMove()
{
    if (m_dwLastTimeMoved == 0)
    {
        m_dwLastTimeMoved = Device.dwTimeGlobal;
        m_vPrevPos.set(Position());
    }
    else
    {
        float time_delta = float(Device.dwTimeGlobal - m_dwLastTimeMoved) / 1000.f;
        m_dwLastTimeMoved = Device.dwTimeGlobal;

        Fvector vel;

        if (fis_zero(time_delta))
            vel = {};
        else
        {
            vel.sub(Position(), m_vPrevPos);
            vel.div(time_delta);
        }

        if (m_pIdleParticles)
            m_pIdleParticles->UpdateParent(XFORM(), vel);

        if (m_pLight && m_pLight->get_active())
            m_pLight->set_position(Position());

        if (m_pIdleLight && m_pIdleLight->get_active())
            m_pIdleLight->set_position(Position());

        if (grassbender_id)
        {
            // Check ID, just in case...
            if (auto* b = g_pGamePersistent->GrassBenderFind(grassbender_id, ID()))
                b->pos = Position();
        }
    }
}

void CCustomZone::OnEvent(NET_Packet& P, u16 type)
{
    switch (type)
    {
    case GE_OWNERSHIP_TAKE: {
        u16 id;
        P.r_u16(id);
        OnOwnershipTake(id);
        break;
    }
    case GE_OWNERSHIP_REJECT: {
        u16 id;
        P.r_u16(id);
        CArtefact* artefact = smart_cast<CArtefact*>(Level().Objects.net_Find(id));
        if (artefact)
        {
            bool just_before_destroy = !P.r_eof() && P.r_u8();
            artefact->H_SetParent(NULL, just_before_destroy);
            if (!just_before_destroy)
                ThrowOutArtefact(artefact);
        }
        break;
    }
    }
    inherited::OnEvent(P, type);
};
void CCustomZone::OnOwnershipTake(u16 id)
{
    CGameObject* GO = smart_cast<CGameObject*>(Level().Objects.net_Find(id));
    VERIFY(GO);
    if (!smart_cast<CArtefact*>(GO))
    {
        Msg("[%s] zone_name[%s] object_name[%s]", __FUNCTION__, cName().c_str(), GO->cName().c_str());
    }
    CArtefact* artefact = smart_cast<CArtefact*>(Level().Objects.net_Find(id));
    VERIFY(artefact);
    artefact->H_SetParent(this);

    artefact->setVisible(FALSE);
    artefact->setEnabled(FALSE);

    if (Local())
    {
        NET_Packet P;
        u_EventGen(P, GE_OWNERSHIP_REJECT, ID());
        P.w_u16(id);
        u_EventSend(P);
    }
}

void CCustomZone::OnStateSwitch(EZoneState new_state)
{
    if (eZoneStateDisabled == new_state)
        Disable();
    else
        Enable();

    if (new_state == eZoneStateAccumulate)
        PlayAccumParticles();

    if (new_state == eZoneStateAwaking)
        PlayAwakingParticles();

    if (new_state == eZoneStateBlowout && m_nlc_haze_on)
        nlc_haze_pulse(ID()); // NLC anomaly haze: density and light boost, decaying ( profile blowout_* )

    if (!m_nlc_beats.empty())
    {
        if (new_state != eZoneStateIdle)
            m_nlc_hop_t = -1; // NLC: the punch takes over
        if (new_state == eZoneStateBlowout)
            nlc_beat_dark(); // NLC: a beat still due does not flash into the blowout
        else if (new_state == eZoneStateIdle && m_eZoneState == eZoneStateAccumulate) // the first tug says "armed", an arc takes its time
            m_nlc_beat_wait = m_nlc_beat_tug > 0.f || m_nlc_hop > 0.f ? 0 : s32(m_nlc_beat_period / m_nlc_beats.size() / 2);
    }

    m_eZoneState = new_state;
    m_iPreviousStateTime = m_iStateTime = 0;
    if (new_state == eZoneStateIdle)
        m_nlc_by_bolt = false; // NLC
    if (new_state != eZoneStateDisabled)
        m_nlc_sleep = -1.f; // NLC: awake
    nlc_trace_update();

    // NLC anomaly haze: a zone switched off in slow mode gets no further UpdateWorkload, so switch the haze, the
    // volumetric flag and the particle swap / hide state now ( after m_eZoneState: nlc_haze_update reads IsEnabled )
    if (m_nlc_haze >= 0)
        nlc_haze_update();
};

void CCustomZone::SwitchZoneState(EZoneState new_state)
{
    OnStateSwitch(new_state);

    m_iPreviousStateTime = m_iStateTime = 0;
}

bool CCustomZone::Enable()
{
    if (IsEnabled())
        return false;

    for (OBJECT_INFO_VEC_IT it = m_ObjectInfoMap.begin(); m_ObjectInfoMap.end() != it; ++it)
    {
        CGameObject* pObject = (*it).object;
        if (!pObject)
            continue;
        PlayEntranceParticles(pObject);
        PlayObjectIdleParticles(pObject);
    }

    PlayIdleParticles();
    return true;
};

bool CCustomZone::Disable()
{
    nlc_silence_register(false); // NLC: a disabled zone may get no further update (slow mode)
    if (m_nlc_lens >= 0)
        if (SNlcLens* z = nlc_lens_find(ID()))
            z->on = false; // the renderer fades it out
    if (m_nlc_flytrap)
    {
        // NLC flytrap: the same, and a disabled zone never sees its objects leave: give them their time back now
        nlc_flytrap_stasis(false);
        nlc_flytrap_release_all();
    }

    if (!IsEnabled())
        return false;

    for (OBJECT_INFO_VEC_IT it = m_ObjectInfoMap.begin(); m_ObjectInfoMap.end() != it; ++it)
    {
        CGameObject* pObject = (*it).object;
        if (!pObject)
            continue;
        StopObjectIdleParticles(pObject);
    }

    StopIdleParticles();
    nlc_beat_dark(); // NLC: a disabled zone may get no further update ( slow mode )
    if (m_nlc_rain_obj)
        CParticlesObject::SoftRelease(m_nlc_rain_obj, 1500);
    m_nlc_wet = 0.f;
    nlc_disabled();
    if (m_nlc_grass_tug > 0.f) // the same: the grass would stay bent
    {
        GrassBenderRelease();
        m_nlc_grass = m_nlc_grass_v = 0.f;
    }
    else if (auto* b = g_pGamePersistent->GrassBenderFind(grassbender_id, ID())) // the same: Electra's would go on trembling
    {
        b->anim = IGame_Persistent::BENDER_ANIM_DEFAULT;
        b->str_target = 0.f;
    }
    return false;
};

void CCustomZone::ZoneEnable() { SwitchZoneState(eZoneStateIdle); };

void CCustomZone::ZoneDisable(bool keep_update)
{
    m_keep_update = keep_update;
    if (nlc_asleep()) // NLC: off for good, Disable has nothing to do any more
    {
        m_nlc_sleep = -1.f;
        StopIdleParticles();
        nlc_beat_dark();
        nlc_disabled();
    }
    SwitchZoneState(eZoneStateDisabled);
};

void CCustomZone::nlc_sleep(float wake)
{
    if (getDestroy())
        return;
    m_nlc_sleep_to = std::clamp(wake, 0.f, 1.f);
    if (nlc_asleep())
        return;
    const bool spent = m_nlc_is_spent || m_eZoneState == eZoneStateAccumulate || (m_eZoneState == eZoneStateBlowout && m_iStateTime >= s32(m_dwBlowoutExplosionTime));
    m_nlc_sleep = !IsEnabled() ? m_nlc_sleep_to : spent ? 0.f : 1.f; // it falls asleep slowly
    m_nlc_sleep_next = s32(1000.f * ::Random.randF(0.f, m_nlc_sleep_gap.x));
    m_nlc_hop_t = -1;
    m_nlc_gathered = m_pIdleParticles ? m_nlc_gathered : 0.f;
    if (IsEnabled())
    {
        m_keep_update = false;
        SwitchZoneState(eZoneStateDisabled); // Disable leaves the litter where it is
    }
    nlc_trace_update();
}

// What is always there: Electra's scorched ground
void CCustomZone::nlc_trace_update()
{
    const bool on = m_nlc_trace_ptcl.size() && !getDestroy() && (IsEnabled() || nlc_asleep());
    if (on == !!m_nlc_trace_obj)
        return;
    if (!on)
    {
        CParticlesObject::SoftRelease(m_nlc_trace_obj, 1500);
        return;
    }
    nlc_ground_measure();
    m_nlc_trace_obj = CParticlesObject::Create(*(m_nlc_ground_kind == eNlcGroundSoft && m_nlc_trace_grass.size() ? m_nlc_trace_grass : m_nlc_trace_ptcl), FALSE);
    nlc_fx_place(m_nlc_trace_obj);
    m_nlc_trace_obj->Play(false);
}

// The trace stays, the life is gone: litter lies still and glows are out; waking, all of it comes back bit by bit, with the hum and the beats ( nlc_beat_update )
void CCustomZone::nlc_sleep_update(u32 dt)
{
    const float s = std::min(float(dt) * 0.001f, 1.f);
    m_nlc_sleep = std::clamp(m_nlc_sleep + std::clamp(m_nlc_sleep_to - m_nlc_sleep, -s * 0.25f, s * 0.25f), 0.f, 1.f);
    const float w = m_nlc_sleep;

    m_nlc_hum = w * w;
    if (w > 0.05f)
    {
        if (!m_idle_sound._feedback())
            m_idle_sound.play_at_pos(0, Position(), true);
        m_idle_sound.set_volume(m_nlc_hum);
    }
    else if (m_idle_sound._feedback())
        m_idle_sound.stop();

    m_nlc_tug = std::max(m_nlc_tug - float(dt) / 550.f, 0.f);
    if (nlc_litter())
    {
        if (!m_pIdleParticles)
        {
            m_nlc_gathered = 0.f;
            nlc_haze_play_idle_particles();
        }
        if (m_pIdleParticles && m_nlc_beat_tug > 0.f)
        {
            const float k = m_nlc_gathered < 5000.f ? 2.2f : (0.03f + m_nlc_beat_tug * powf(m_nlc_tug, 1.5f)) * w; // a new one first fills its ground
            m_nlc_gathered = std::min(m_nlc_gathered + float(dt) * k, 5000.f);
            m_pIdleParticles->nlc_set_time_k(k);
            m_pIdleParticles->nlc_set_tall(w);
        }
        if (m_nlc_hop > 0.f)
            nlc_hop_update(dt);
    }
    else
    {
        const float there = std::clamp((w - 0.2f) / 0.8f, 0.f, 1.f);
        if (there > 0.f)
        {
            if (!m_pIdleParticles)
                nlc_haze_play_idle_particles();
            if (m_pIdleParticles)
                m_pIdleParticles->nlc_set_color(there, there, there, there);
        }
        else if (m_pIdleParticles)
            CParticlesObject::SoftRelease(m_pIdleParticles, 1500);
    }

    if (!m_nlc_sleep_ptcl.size() || (!m_nlc_beats.empty() && w > 0.45f))
        return;
    m_nlc_sleep_next -= s32(dt);
    if (m_nlc_sleep_next > 0)
        return;
    m_nlc_sleep_next = s32(1000.f * ::Random.randF(m_nlc_sleep_gap.x, m_nlc_sleep_gap.y) * (1.f - 0.7f * w));
    if (o_fastmode && Device.vCameraPosition.distance_to(Position()) < std::max(m_nlc_beat_dist, 40.f))
    {
        CParticlesObject* p = CParticlesObject::Create(*m_nlc_sleep_ptcl, TRUE);
        nlc_fx_place(p);
        p->Play(false);
    }
}

void CCustomZone::SpawnArtefact()
{
    //вычислить согласно распределению вероятностей
    //какой артефакт из списка ставить
    float rnd = ::Random.randF(.0f, 1.f - EPS_L);
    float prob_threshold = 0.f;

    std::size_t i = 0;
    for (; i < m_ArtefactSpawn.size(); i++)
    {
        prob_threshold += m_ArtefactSpawn[i].probability;
        if (rnd < prob_threshold)
            break;
    }
    R_ASSERT(i < m_ArtefactSpawn.size());
#ifdef DEBUG
    Msg("--[%s] anom: [%s], art: [%s]", __FUNCTION__, cName().c_str(), *m_ArtefactSpawn[i].section);
#endif
    Fvector pos;
    Center(pos);
    pos.y = pos.y + 1;

    pos.x = pos.x + ::Random.randF(-0.5, 0.5);
    pos.z = pos.z + ::Random.randF(-0.5, 0.5);
    Level().spawn_item(*m_ArtefactSpawn[i].section, pos, ai_location().level_vertex_id(), ID());
}

void CCustomZone::BornArtefact(bool forced)
{
#ifdef DEBUG
    Msg("BornArtefact[%s] prob %f cnt2 %f forced %d", cName().c_str(), m_fArtefactSpawnProbability, (float)m_ArtefactSpawn.size(), forced);
#endif
    if (!SpawnBlowoutArtefacts || m_ArtefactSpawn.empty())
        return;
    if (Device.dwPrecacheFrame)
        return;

    bool can_birth = false;
    if (forced == true)
        can_birth = true;
    else if (m_bBornOnBlowoutFlag == true && ::Random.randF(0.f, 1.f) < m_fArtefactSpawnOnDeathProbability)
        can_birth = true;

    if (can_birth != true)
    {
        if (::Random.randF(0.f, 1.f) > m_fArtefactSpawnProbability)
            return;
        OBJECT_INFO_VEC_IT it;
        for (it = m_ObjectInfoMap.begin(); m_ObjectInfoMap.end() != it; ++it)
        {
            SZoneObjectInfo& info = (*it);
            if (!info.zone_ignore && !info.object->getDestroy())
            {
                if (info.nonalive_object == true)
                {
                    if (BirthOnNonAlive)
                    {
                        can_birth = true;
                        break;
                    }
                }
                else
                {
                    if (smart_cast<CActor*>(info.object))
                    { // KRodin: актора тут учитывать не надо.
                        can_birth = false;
                        break;
                    }
                    CEntityAlive* pEntityAlive = smart_cast<CEntityAlive*>(info.object);
                    if (pEntityAlive && pEntityAlive->g_Alive())
                    {
                        if (BirthOnAlive)
                        {
                            can_birth = true;
                            break;
                        }
                    }
                    else if (BirthOnDead)
                    {
                        can_birth = true;
                        break;
                    }
                }
            }
        }
    }
    if (can_birth != true)
        return;

    m_bBornOnBlowoutFlag = false;

    SpawnArtefact();
}

void CCustomZone::ThrowOutArtefact(CArtefact* pArtefact)
{
    Fvector pos;
    pos.set(Position());
    pos.y += m_fArtefactSpawnHeight;
    pArtefact->XFORM().c.set(pos);

    if (*m_sArtefactSpawnParticles)
    {
        CParticlesObject* pParticles;
        pParticles = CParticlesObject::Create(*m_sArtefactSpawnParticles, TRUE);
        pParticles->UpdateParent(pArtefact->XFORM(), {});
        pParticles->Play(false);
    }

    m_ArtefactBornSound.play_at_pos(0, pos);

    NET_Packet PP;
    CGameObject::u_EventGen(PP, GE_CHANGE_POS, pArtefact->ID());
    PP.w_vec3(pos);
    CGameObject::u_EventSend(PP);

    Fvector dir;
    dir.random_dir();
    dir.normalize();
    pArtefact->m_pPhysicsShell->applyImpulse(dir, m_fThrowOutPower);
}

// void CCustomZone::PrefetchArtefacts()
//{
//	if (FALSE==m_zone_flags.test(eSpawnBlowoutArtefacts) || m_ArtefactSpawn.empty()) return;
//
//	for(u32 i = m_SpawnedArtefacts.size(); i < PREFETCHED_ARTEFACTS_NUM; ++i)
//		SpawnArtefact();
// }

void CCustomZone::StartWind()
{
    if (m_fDistanceToCurEntity > WIND_RADIUS)
        return;

    m_bBlowoutWindActive = true;
    m_fStoreWindPower = g_pGamePersistent->Environment().wind_strength_factor;
    clamp(g_pGamePersistent->Environment().wind_strength_factor, 0.f, 1.f);
}

void CCustomZone::StopWind()
{
    if (!m_bBlowoutWindActive)
        return;
    m_bBlowoutWindActive = false;
    g_pGamePersistent->Environment().wind_strength_factor = m_fStoreWindPower;
}

void CCustomZone::UpdateWind()
{
    if (!m_bBlowoutWindActive)
        return;

    if (m_fDistanceToCurEntity > WIND_RADIUS || m_dwBlowoutWindTimeEnd < (u32)m_iStateTime)
    {
        StopWind();
        return;
    }

    if (m_dwBlowoutWindTimePeak > (u32)m_iStateTime)
    {
        g_pGamePersistent->Environment().wind_strength_factor = m_fBlowoutWindPowerMax +
            (m_fStoreWindPower - m_fBlowoutWindPowerMax) * float(m_dwBlowoutWindTimePeak - (u32)m_iStateTime) / float(m_dwBlowoutWindTimePeak - m_dwBlowoutWindTimeStart);
        clamp(g_pGamePersistent->Environment().wind_strength_factor, 0.f, 1.f);
    }
    else
    {
        g_pGamePersistent->Environment().wind_strength_factor = m_fBlowoutWindPowerMax +
            (m_fStoreWindPower - m_fBlowoutWindPowerMax) * float((u32)m_iStateTime - m_dwBlowoutWindTimePeak) / float(m_dwBlowoutWindTimeEnd - m_dwBlowoutWindTimePeak);
        clamp(g_pGamePersistent->Environment().wind_strength_factor, 0.f, 1.f);
    }
}

u32 CCustomZone::ef_anomaly_type() const { return (m_ef_anomaly_type); }

u32 CCustomZone::ef_weapon_type() const
{
    VERIFY(m_ef_weapon_type != u32(-1));
    return (m_ef_weapon_type);
}

void CCustomZone::CreateHit(u16 id_to, u16 id_from, const Fvector& hit_dir, float hit_power, s16 bone_id, const Fvector& pos_in_bone, float hit_impulse, ALife::EHitType hit_type)
{
    {
        if (m_owner_id != u32(-1))
            id_from = (u16)m_owner_id;

        NET_Packet l_P;
        Fvector hdir = hit_dir;
        SHit Hit = SHit(hit_power, hdir, this, bone_id, pos_in_bone, hit_impulse, hit_type);
        Hit.GenHeader(GE_HIT, id_to);
        Hit.whoID = id_from;
        Hit.weaponID = this->ID();
        Hit.Write_Packet(l_P);

        u_EventSend(l_P);
    };
}

void CCustomZone::net_Relcase(CObject* O)
{
    CGameObject* GO = smart_cast<CGameObject*>(O);
    OBJECT_INFO_VEC_IT it = std::find(m_ObjectInfoMap.begin(), m_ObjectInfoMap.end(), GO);
    if (it != m_ObjectInfoMap.end())
    {
        exit_Zone(*it);
        m_ObjectInfoMap.erase(it);
    }
    if (GO->ID() == m_owner_id)
        m_owner_id = u32(-1);

    if (m_effector && m_effector->m_pActor && m_effector->m_pActor->ID() == GO->ID())
        m_effector->Stop();

    inherited::net_Relcase(O);
}

void CCustomZone::enter_Zone(SZoneObjectInfo& io) { callback(GameObject::eZoneEnter)(lua_game_object(), io.object->lua_game_object()); }

// NLC flytrap (docs/ANOMALY_DESIGN.md 18): loose physics objects (items, bolts, grenades, corpses) live in slowed time.
// Every element's velocity and spin are kept at k x their own, gravity is g x k^2 (so friction and falls stay
// consistent), hit impulses are x k (CPhysicsShellHolder::PHHit, CCharacterPhysicsSupport::in_Hit) and a fuse runs at k.
// The own velocity comes back on release. One zone owns a body at a time (overlapping Flytraps do not stack).
static bool nlc_flytrap_held_by_actor(CPhysicsShellHolder* sh)
{
    CActor* actor = Actor();
    if (!actor || !actor->character_physics_support())
        return false;
    CPHMovementControl* mc = actor->character_physics_support()->movement();
    CPHCapture* capture = mc ? mc->PHCapture() : nullptr;
    return capture && capture->taget_object() == sh;
}

void CCustomZone::nlc_flytrap_release(CGameObject* obj)
{
    CPhysicsShellHolder* sh = smart_cast<CPhysicsShellHolder*>(obj);
    if (!sh || sh->m_nlc_ph_time_zone != ID())
        return;
    const float k = sh->m_nlc_ph_time_k;
    sh->m_nlc_ph_time_k = 1.f;
    sh->m_nlc_ph_hit_k = 1.f;
    sh->m_nlc_ph_time_zone = u16(-1);
    if (sh->getDestroy() || sh->H_Parent())
        return;
    CPhysicsShell* shell = sh->PPhysicsShell();
    if (!shell || !shell->isActive())
        return;

    float out = 0.f;
    bool clamped = false;
    const float ratio = k > 0.f ? 1.f / k : 1.f;
    const u16 n = shell->get_ElementsNumber();
    // a ragdoll's joints correct their errors in real time: that jitter is multiplied by 1 / k here, so lower limits
    const float speed_max = n > 1 ? std::min(m_nlc_ft_obj_exit_speed, m_nlc_ft_ragdoll_exit_speed) : m_nlc_ft_obj_exit_speed;
    for (u16 i = 0; i < n; ++i)
    {
        CPhysicsElement* e = shell->get_ElementByStoreOrder(i);
        if (e->isFixed())
            continue;
        Fvector v, w;
        e->get_LinearVel(v);
        e->get_AngularVel(w);
        v.mul(ratio);
        w.mul(ratio);
        const float speed = v.magnitude();
        if (speed > speed_max)
        {
            // something set this body's velocity from outside the slowed time (a telekinetic throw, a drag), or jitter
            v.mul(speed_max / speed);
            clamped = true;
        }
        const float spin = w.magnitude();
        if (spin > m_nlc_ft_obj_exit_spin)
        {
            w.mul(m_nlc_ft_obj_exit_spin / spin);
            clamped = true;
        }
        out = std::max(out, v.magnitude());
        e->set_LinearVel(v);
        e->set_AngularVel(w);
    }
    shell->set_ApplyByGravity(true);
    shell->Enable(); // a body that fell asleep weightless would hang in the air
    if (m_nlc_ft_log)
        Msg("~ [flytrap] [%s]: released [%s], k %.2f -> own speed %.1f m/s%s", cName().c_str(), sh->cName().c_str(), k, out, clamped ? " (clamped)" : "");
}

void CCustomZone::nlc_flytrap_release_all()
{
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
        nlc_flytrap_release(io.object);
}

void CCustomZone::nlc_flytrap_object(CPhysicsShellHolder* sh, const Fvector& P, float R, float ramp, u32 dt)
{
    CPhysicsShell* shell = sh->PPhysicsShell();
    // no shell yet (a creature that just died, before its ragdoll exists) or one the zone must not move
    if (!shell || !shell->isActive() || sh->H_Parent() || sh->hasFixedBones() || nlc_flytrap_held_by_actor(sh))
    {
        nlc_flytrap_release(sh);
        return;
    }
    if (sh->m_nlc_ph_time_zone != u16(-1) && sh->m_nlc_ph_time_zone != ID())
        return; // another Flytrap has it

    const float depth = R - P.distance_to(sh->Position());
    if (depth < -0.5f)
    {
        nlc_flytrap_release(sh); // outside (the object list is not updated while the zone is off)
        return;
    }
    // objects have their own short ramp (a thrown grenade must hang where it enters the dome, not fall through a 3 m
    // edge), and the factor falls geometrically: each part of the ramp divides time by the same amount
    const float obj_ramp = m_nlc_ft_obj_ramp > 0.f ? m_nlc_ft_obj_ramp : ramp;
    const float depth_k = std::clamp(depth / obj_ramp, 0.f, 1.f);
    const float k = m_nlc_ft_obj_time_rim * powf(m_nlc_ft_obj_time_core / m_nlc_ft_obj_time_rim, depth_k);
    const bool first = sh->m_nlc_ph_time_zone != ID();
    const float ratio = k / sh->m_nlc_ph_time_k;
    if (first && m_nlc_lens >= 0)
        if (SNlcLens* z = nlc_lens_find(ID())) // the threads round it tremble
        {
            m_nlc_lens_touch = sh->ID();
            z->touch = sh->Position();
            z->touched = Device.fTimeGlobal;
        }
    sh->m_nlc_ph_time_zone = ID();
    sh->m_nlc_ph_time_k = k;
    // a hit is k^exp: 1 = fully slowed, lower = a blast shows inside (the rest of the own speed comes out on exit, limited)
    sh->m_nlc_ph_hit_k = powf(k, m_nlc_ft_obj_hit_exp);

    shell->set_ApplyByGravity(false);
    const float dt_sec = std::min(float(dt) / 1000.f, 0.5f); // the zone's update interval (see nlc_flytrap_update)
    const float fall = ph_world ? ph_world->Gravity() * k * k * m_nlc_ft_obj_gravity_k * dt_sec : 0.f;
    const bool rescale = !fsimilar(ratio, 1.f, EPS_L);
    float speed = 0.f;
    for (u16 i = 0, n = shell->get_ElementsNumber(); i < n; ++i)
    {
        CPhysicsElement* e = shell->get_ElementByStoreOrder(i);
        if (e->isFixed() || !e->isEnabled())
            continue; // a sleeping body keeps no velocity to scale and must not store a fall
        Fvector v;
        e->get_LinearVel(v);
        if (rescale)
        {
            Fvector w;
            e->get_AngularVel(w);
            v.mul(ratio);
            w.mul(ratio);
            e->set_AngularVel(w);
        }
        v.y -= fall;
        e->set_LinearVel(v);
        speed = std::max(speed, v.magnitude());
    }

    if (CMissile* missile = smart_cast<CMissile*>(sh))
        missile->nlc_fuse_delay(u32(float(dt) * (1.f - k)));

    if (first && m_nlc_ft_log)
        Msg("~ [flytrap] [%s]: caught [%s], k %.2f, speed %.1f m/s (own %.1f)", cName().c_str(), sh->cName().c_str(), k, speed, speed / k);
}

void CCustomZone::nlc_flytrap_stasis(bool on)
{
    if (!m_nlc_flytrap)
        return;
    if (on)
    {
        Fvector P;
        XFORM().transform_tiny(P, CFORM()->getSphere().P);
        // every update: the registry is cleared with the level
        CBulletManager::nlc_stasis_set(ID(), P, CFORM()->getSphere().R, m_nlc_ft_bullet_cap, m_nlc_ft_bullet_ramp);
        m_nlc_stasis_on = true;
    }
    else if (m_nlc_stasis_on)
    {
        CBulletManager::nlc_stasis_remove(ID());
        m_nlc_stasis_on = false;
    }
}

// NLC flytrap (docs/ANOMALY_DESIGN.md 3): called from UpdateWorkload (every frame near the camera, else per schedule)
void CCustomZone::nlc_flytrap_update(u32 dt)
{
    if (!IsEnabled())
    {
        nlc_flytrap_stasis(false);
        return;
    }
    nlc_flytrap_stasis(true);

    Fvector P;
    XFORM().transform_tiny(P, CFORM()->getSphere().P);
    const float R = CFORM()->getSphere().R;
    const float ramp = std::max(R * m_nlc_ft_ramp_k, 0.1f);
    const float dt_sec = float(dt) / 1000.f;
    // gravity undone per update covers the whole interval: a zone away from the camera updates on its schedule (a few
    // hundred ms), and the old 0.1 s clamp left most of g there (bodies fell fast); the clamp only stops a load hitch
    const float g_dt = std::min(dt_sec, 0.5f);

    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CGameObject* obj = io.object;
        if (!obj || obj->getDestroy())
            continue;

        CEntityAlive* ea = smart_cast<CEntityAlive*>(obj);
        if (ea && ea->g_Alive())
        {
            CBaseMonster* monster = smart_cast<CBaseMonster*>(obj);
            if (!monster)
            {
                // the actor's side is scripted (sivol_flytrap.script) except the air. Stalkers are kept out, not slowed.
                // In the air (docs/ANOMALY_DESIGN.md 19): slowed time with the movement factor f. The jump speed is
                // already x f (Actor_Movement.cpp), gravity becomes f^2 g, so a jump keeps its height and lasts 1 / f
                // longer. The horizontal speed and a fall from above are still limited (a jump does not carry him out).
                static u32 s_nlc_actor_air_frame = u32(-1); // overlapping Flytraps: once per frame
                if (obj == Actor() && s_nlc_actor_air_frame != Device.dwFrame)
                {
                    CPHMovementControl* mc = ea->character_physics_support()->movement();
                    if (mc && mc->Environment() != CPHMovementControl::peOnGround)
                    {
                        s_nlc_actor_air_frame = Device.dwFrame;
                        const float f = g_nlc_actor_field_speed_k;
                        const float cap = m_nlc_ft_actor_air * f;
                        Fvector v = mc->GetVelocity();
                        bool changed = false;
                        const float horiz = _sqrt(v.x * v.x + v.z * v.z);
                        if (horiz > cap)
                        {
                            const float m = std::max(cap / horiz, expf(-dt_sec / 0.15f));
                            v.x *= m;
                            v.z *= m;
                            changed = true;
                        }
                        if (v.y < -cap)
                        {
                            v.y *= std::max(cap / -v.y, expf(-dt_sec / 0.15f));
                            changed = true;
                        }
                        if (f < 0.999f && ph_world)
                        {
                            v.y += ph_world->Gravity() * (1.f - f * f) * g_dt; // the rest of g is undone
                            changed = true;
                        }
                        if (changed)
                            mc->SetVelocity(v);
                    }
                }
                continue;
            }

            const float depth_k = std::clamp((R - P.distance_to(monster->Position())) / ramp, 0.f, 1.f);
            const float slow = m_nlc_ft_slow_rim + (m_nlc_ft_slow_core - m_nlc_ft_slow_rim) * depth_k;
            monster->nlc_apply_move_slow(slow, 500, 0.4f);
            monster->nlc_set_time_k(1.f - slow, 300, m_nlc_ft_log); // every clip (CControlAnimation::play); log: [flytrap_anim]

            // the physical limit: whatever drives the body (a jump, a charge, a fall) cannot go faster than this.
            // The path movement sets its own limit every step and a jump adds to it once, so it is only ever lowered.
            if (CPHMovementControl* mc = monster->character_physics_support()->movement())
            {
                const float cap = m_nlc_ft_monster_cap_rim + (m_nlc_ft_monster_cap_core - m_nlc_ft_monster_cap_rim) * depth_k;
                if (mc->VelocityLimit() > cap)
                    mc->SetVelocityLimit(cap);
                // a jump or a fall: the character has no control then and its limit is not used
                Fvector v = mc->GetVelocity();
                const float jk = monster->m_nlc_jump_k;
                if (jk < 0.999f && mc->Environment() != CPHMovementControl::peOnGround)
                {
                    // a slow-motion jump (CControlJump::nlc_launch): launched at k x speed, gravity k^2 g, not braked.
                    // Once per frame (overlapping Flytraps would undo gravity twice)
                    if (ph_world && monster->m_nlc_jump_air_frame != Device.dwFrame)
                    {
                        monster->m_nlc_jump_air_frame = Device.dwFrame;
                        v.y += ph_world->Gravity() * (1.f - jk * jk) * g_dt;
                        mc->SetVelocity(v);
                    }
                }
                else
                {
                    const float speed = v.magnitude();
                    if (speed > cap * 1.15f)
                    {
                        v.mul(std::max(cap / speed, expf(-dt_sec / 0.15f)));
                        mc->SetVelocity(v);
                    }
                }
            }

            // it understands where it is after a moment, and so do the mates of its kind around
            if (!io.hit_num && io.time_in_zone >= m_nlc_ft_learn_ms)
            {
                io.hit_num = 1;
                if (nlc_zone_ambient(monster)) // rats only slow down ( docs/ANOMALY_DESIGN.md 36 )
                    continue;
                const u32 mates = nlc_learn_pack(monster);
                if (m_nlc_ft_log)
                    Msg("~ [flytrap] [%s]: [%s] trapped, %u mates learned the zone", cName().c_str(), monster->cName().c_str(), mates);
            }
            continue;
        }

        // loose physics objects and corpses: slowed time
        if (obj == Actor())
            continue;
        if (CPhysicsShellHolder* sh = smart_cast<CPhysicsShellHolder*>(obj))
            nlc_flytrap_object(sh, P, R, ramp, dt);
    }
}

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.32 ): the renderer draws it from this. One far away is not kept there: a level may have more than a hundred
void CCustomZone::nlc_lens_update()
{
    Fvector P;
    XFORM().transform_tiny(P, CFORM()->getSphere().P);
    const float R = CFORM()->getSphere().R;
    if (Device.vCameraPosition.distance_to(P) > R + nlc_lens_cfg().gone[m_nlc_lens] + 10.f)
    {
        nlc_lens_remove(ID());
        return;
    }
    const bool on = IsEnabled() && !getDestroy() && !nlc_quiet() && !nlc_asleep();
    if (!on && !nlc_lens_find(ID()))
        return;
    nlc_ground_measure();
    SNlcLens& z = nlc_lens_of(ID());
    z.kind = ENlcLens(m_nlc_lens);
    z.tier = m_nlc_lens_tier;
    z.c = P;
    z.r = R;
    z.on = on;
    z.ground = m_nlc_ground_found ? m_nlc_ground_xform.c : Position();
    z.up = m_nlc_ground_found ? m_nlc_ground_xform.j : Fvector{0.f, 1.f, 0.f};
    if (m_nlc_lens_touch != u16(-1))
    {
        const CObject* O = Level().Objects.net_Find(m_nlc_lens_touch);
        if (O && !O->getDestroy() && O->Position().distance_to(P) < R + 1.f)
            z.touch = O->Position();
        else
            m_nlc_lens_touch = u16(-1);
    }
}

bool CCustomZone::nlc_drains() const { return m_nlc_lens == eNlcLensMatrix && nlc_lens_cfg().drain[m_nlc_lens_tier] > 0.f; }

// several of them: the strongest is heard
void CCustomZone::nlc_echo_set(float k)
{
    static xr_map<u16, float> all;
    if (k <= 0.f && m_nlc_echo <= 0.f)
        return;
    m_nlc_echo = k;
    if (k > 0.f)
        all[ID()] = k;
    else
        all.erase(ID());
    float most = 0.f;
    for (const auto& [id, echo] : all)
        most = std::max(most, echo);
    psSoundMatrixEcho = most;
}

void CCustomZone::nlc_drain_update(u32 dt)
{
    if (m_nlc_lens != eNlcLensMatrix)
        return;
    const SNlcLensCfg& cfg = nlc_lens_cfg();
    CActor* A = Actor();
    float out = flt_max; // m from the middle
    const float R = std::max(CFORM()->getSphere().R, 0.1f);
    if (A && A->g_Alive() && !Device.dwPrecacheFrame && IsEnabled() && !getDestroy() && !nlc_quiet() && !nlc_asleep())
    {
        Fvector P, C;
        XFORM().transform_tiny(P, CFORM()->getSphere().P);
        A->Center(C);
        out = P.distance_to(C);
    }
    const float s = std::min(float(dt) * 0.001f, 0.2f);
    if (out < R)
    {
        m_nlc_drain = std::min(m_nlc_drain + s, 1.f); // a second until it has him
        m_nlc_drain_share = cfg.drain_edge + (1.f - cfg.drain_edge) * (1.f - out / R);
    }
    else if (out < R + 25.f)
        m_nlc_drain = cfg.letgo > 0.f ? std::max(m_nlc_drain - s / cfg.letgo, 0.f) : 0.f; // it lets go slowly
    else
        m_nlc_drain = 0.f; // dead, asleep, or somewhere else altogether
    nlc_echo_set(m_nlc_drain * cfg.echo);
    if (m_nlc_drain > 0.f && nlc_drains())
        A->nlc_psy_drain(this, cfg.drain[m_nlc_lens_tier] * m_nlc_drain_share * m_nlc_drain * s);
}

// misc\nlc_lens.ltx again, or as it was included at the start
static void nlc_lens_load(CInifile& ini)
{
    const auto has = [&ini](LPCSTR key) { return ini.line_exist("nlc_lens", key) && ini.r_string("nlc_lens", key); }; // a line may be left empty
    static constexpr LPCSTR S = "nlc_lens", KIND[eNlcLensKinds] = {"flytrap", "matrix"}, OTHER[eNlcLensKinds] = {"curves", "doubled"}, LOOK[eNlcLensKinds] = {"threads", "pieces"};
    SNlcLensCfg cfg;
    for (int i = 0; i < eNlcLensKinds; ++i)
    {
        string64 key;
        xr_strconcat(key, KIND[i], "_look");
        const LPCSTR look = has(key) ? ini.r_string(S, key) : LOOK[i];
        if (xr_strcmp(look, OTHER[i]) && xr_strcmp(look, LOOK[i]))
            Msg("! [lens] misc\\nlc_lens.ltx: %s = %s is unknown ( %s, %s )", key, look, LOOK[i], OTHER[i]);
        cfg.look[i] = xr_strcmp(look, OTHER[i]) ? 1 : 0;
        xr_strconcat(key, KIND[i], "_strength");
        if (has(key))
        {
            const Fvector3 s = ini.r_fvector3(S, key);
            for (int k = 0; k < 3; ++k)
                cfg.strength[i][k] = std::clamp((&s.x)[k], 0.f, 2.f);
        }
        xr_strconcat(key, KIND[i], "_far");
        if (has(key))
            cfg.gone[i] = std::clamp(ini.r_float(S, key), 2.f, 150.f);
    }
    if (has("matrix_figure_time"))
        cfg.figure_time = std::clamp(ini.r_float(S, "matrix_figure_time"), 0.3f, 6.f);
    static constexpr LPCSTR FIGURE[3] = {"matrix_figure_weak", "matrix_figure_average", "matrix_figure_strong"};
    for (int k = 0; k < 3; ++k)
    {
        if (has(FIGURE[k]))
            cfg.figure[k] = ini.r_fvector2(S, FIGURE[k]);
        if (cfg.figure[k].y > 0.f)
        {
            cfg.figure[k].x = std::max(cfg.figure[k].x, 1.f);
            cfg.figure[k].y = std::max(cfg.figure[k].y, cfg.figure[k].x);
        }
    }
    if (has("matrix_drain"))
    {
        const Fvector3 d = ini.r_fvector3(S, "matrix_drain");
        for (int k = 0; k < 3; ++k)
            cfg.drain[k] = std::clamp((&d.x)[k], 0.f, 2.f);
    }
    if (has("matrix_drain_edge"))
        cfg.drain_edge = std::clamp(ini.r_float(S, "matrix_drain_edge"), 0.f, 1.f);
    if (has("afterimage"))
    {
        const LPCSTR v = ini.r_string(S, "afterimage"); // from, to; or one number
        cfg.ghost.x = std::clamp(float(atof(v)), 0.f, 6.f);
        cfg.ghost.y = strchr(v, ',') ? std::clamp(float(atof(strchr(v, ',') + 1)), cfg.ghost.x, 6.f) : cfg.ghost.x;
    }
    if (has("phantom_tell"))
        cfg.tell = std::clamp(ini.r_float(S, "phantom_tell"), 0.f, 2.f);
    if (has("matrix_letgo"))
        cfg.letgo = std::clamp(ini.r_float(S, "matrix_letgo"), 0.f, 10.f);
    if (has("matrix_echo"))
        cfg.echo = std::clamp(ini.r_float(S, "matrix_echo"), 0.f, 1.f);
    nlc_lens_cfg() = cfg;
}

void nlc_lens_start()
{
    static bool done = false;
    if (!done)
        nlc_lens_load(*pSettings);
    done = true;
}

bool nlc_lens_reload()
{
    string_path name;
    FS.update_path(name, "$game_config$", "misc\\nlc_lens.ltx");
    if (!FS.exist(name))
    {
        Msg("! [lens] %s is missing", name);
        return false;
    }
    CInifile ini(name, TRUE, TRUE, FALSE);
    nlc_lens_load(ini);
    return true;
}

u32 CCustomZone::nlc_learn_pack(CBaseMonster* monster, bool itself)
{
    const LPCSTR species = READ_IF_EXISTS(pSettings, r_string, monster->cNameSect(), "species", "");
    if (itself && m_nlc_learn && !monster->anomaly_detector().nlc_learn(this))
        Msg("~ [zone] %s cannot learn to avoid %s", monster->cName().c_str(), cName().c_str());
    u32 mates = 0;
    if (m_nlc_ft_learn_radius <= 0.f || !m_nlc_learn_mates)
        return mates;
    Fvector P;
    XFORM().transform_tiny(P, CFORM()->getSphere().P);
    xr_vector<CObject*> nearest;
    Level().ObjectSpace.GetNearest(nearest, P, m_nlc_ft_learn_radius, nullptr);
    for (CObject* it : nearest)
    {
        CBaseMonster* mate = smart_cast<CBaseMonster*>(it);
        if (!mate || mate == monster || !mate->g_Alive() || mate->CLS_ID != monster->CLS_ID || nlc_zone_ambient(mate) ||
            xr_strcmp(species, READ_IF_EXISTS(pSettings, r_string, mate->cNameSect(), "species", "")))
            continue;
        if (mate->anomaly_detector().nlc_learn(this, true))
            ++mates;
    }
    return mates;
}

// NLC silence (docs/ANOMALY_DESIGN.md 16): the zone's sphere in the AI hearing registry (xr_3da/xr_area.cpp)
void CCustomZone::nlc_silence_register(bool on)
{
    if (!m_nlc_silence)
        return;
    if (on && !getDestroy())
    {
        Fvector P;
        XFORM().transform_tiny(P, CFORM()->getSphere().P);
        nlc_silence_set(ID(), P, CFORM()->getSphere().R, m_nlc_silence_rim, m_nlc_silence_core, m_nlc_silence_ramp_k);
        if (!m_nlc_silence_on && m_nlc_silence_log)
            Msg("~ [silence] [%s]: on, r=%.1f at %.1f,%.1f,%.1f (ai rim %.2f core %.2f)", cName().c_str(), CFORM()->getSphere().R, P.x, P.y, P.z, m_nlc_silence_rim,
                m_nlc_silence_core);
        m_nlc_silence_on = true;
    }
    else if (m_nlc_silence_on)
    {
        nlc_silence_remove(ID());
        m_nlc_silence_on = false;
        if (m_nlc_silence_log)
            Msg("~ [silence] [%s]: off (%u sound deliveries weakened on this level so far)", cName().c_str(), nlc_silence_muted());
    }
}

void CCustomZone::nlc_sound_shape(ref_sound& snd) const
{
    if (!snd._p)
        return;
    snd._p->nlc_fade = m_nlc_snd_fade;
    snd._p->nlc_reach = m_nlc_snd_reach;
}

// NLC beats ( docs/ANOMALY_VISUALS_DESIGN.md 6.1 )
void CCustomZone::nlc_beat_load(LPCSTR section)
{
    LPCSTR list = pSettings->line_exist(section, "nlc_beat_particles") ? pSettings->r_string(section, "nlc_beat_particles") : nullptr;
    m_nlc_pull_clock = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_pull_clock", 0.f), 0.f, 8.f);
    // before the return: the Greedy has these and no beats
    m_nlc_grass_tug = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_grass_tug", 0.f), 0.f, 1.5f);
    m_nlc_grass_rest = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_grass_rest", 0.12f), 0.f, 1.5f);
    m_nlc_tendrils_name = READ_IF_EXISTS(pSettings, r_string, section, "nlc_tendrils", "");
    if (!list || !*list)
        return;
    LPCSTR powers = pSettings->line_exist(section, "nlc_beat_power") ? pSettings->r_string(section, "nlc_beat_power") : nullptr;
    const int cnt = _GetItemCount(list);
    const int cnt_p = powers && *powers ? _GetItemCount(powers) : 0;
    if (cnt_p && cnt_p != cnt)
        Msg("! [nlc_beat] section [%s]: nlc_beat_power has %d values for %d particle groups, the missing ones are 1", section, cnt_p, cnt);
    string256 one;
    for (int i = 0; i < cnt; ++i)
    {
        _GetItem(list, i, one);
        if (!one[0])
            continue;
        SNlcBeat& b = m_nlc_beats.emplace_back();
        b.particles = one;
        b.power = 1.f;
        if (i < cnt_p)
        {
            _GetItem(powers, i, one);
            b.power = std::clamp(float(atof(one)), 0.f, 2.f);
        }
    }

    m_nlc_beat_dist = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_beat_dist", 50.f), 5.f, NLC_FASTMODE_BUSY);
    m_nlc_beat_tug = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_beat_tug", 0.f), 0.f, 8.f);
    m_nlc_bolt_pull = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_bolt_pull", 0.f), 0.f, 1.f);
    m_nlc_bolt_hop = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_bolt_hop", 0.22f), 0.02f, 3.f);
    m_nlc_beat_period = std::max(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_beat_period", 3000), 200u);
    m_nlc_beat_jitter = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_beat_jitter", 0.35f), 0.f, 0.9f);
    m_nlc_beat_delay = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_beat_delay", 0);
    m_nlc_beat_light_range = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_beat_light_range", 0.f), 0.f);
    m_nlc_beat_light_time = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_beat_light_time", 0.25f), 0.02f);
    m_nlc_beat_light_height = READ_IF_EXISTS(pSettings, r_float, section, "nlc_beat_light_height", 0.5f);
    if (pSettings->line_exist(section, "nlc_beat_light_color"))
        m_nlc_beat_light_color = pSettings->r_fvector3(section, "nlc_beat_light_color");
    if (pSettings->line_exist(section, "nlc_beat_sound"))
    {
        LPCSTR snd = pSettings->r_string(section, "nlc_beat_sound");
        const int cnt_s = snd && *snd ? _GetItemCount(snd) : 0;
        for (int i = 0; i < cnt_s; ++i)
        {
            _GetItem(snd, i, one);
            if (one[0])
                m_nlc_beat_sounds.emplace_back().create(one, st_Effect, sg_Undefined); // no AI type: monsters do not react to it
        }
    }
}

void CCustomZone::nlc_beat_dark()
{
    m_nlc_beat_strike = -1;
    m_nlc_beat_left = m_nlc_beat_shine = 0.f;
    if (m_nlc_beat_light && m_nlc_beat_light->get_active())
        m_nlc_beat_light->set_active(false);
}

// Every frame near the camera; farther away ( slow mode ) there are no beats: a flash needs a frame rate
void CCustomZone::nlc_beat_update(u32 dt)
{
    const bool wakes = !IsEnabled() && m_nlc_sleep > 0.25f; // its first beats are weak and far apart
    if (!(IsEnabled() || wakes) || !o_fastmode)
    {
        nlc_beat_dark();
        return;
    }

    // the next beat; only at rest: from the blowout to the end of the accumulate state the zone is spent
    m_nlc_beat_wait -= s32(dt);
    if (m_nlc_beat_wait <= 0)
    {
        const float step = float(m_nlc_beat_period) / float(m_nlc_beats.size());
        m_nlc_beat_wait = s32(step * (1.f + ::Random.randF(-m_nlc_beat_jitter, m_nlc_beat_jitter)) * (wakes ? 2.2f - 1.2f * m_nlc_sleep : 1.f));
        if ((m_eZoneState == eZoneStateIdle || wakes) && Device.vCameraPosition.distance_to(Position()) < m_nlc_beat_dist)
        {
            const SNlcBeat& b = m_nlc_beats[m_nlc_beat_index % m_nlc_beats.size()];
            m_nlc_beat_index = (m_nlc_beat_index + 1) % m_nlc_beats.size();
            if (!wakes || m_nlc_sleep > 0.45f)
            {
                string256 buf;
                CParticlesObject* p = CParticlesObject::Create(nlc_ground_ptcl(b.particles, buf), TRUE);
                nlc_fx_place(p);
                if (wakes)
                    p->nlc_set_color(m_nlc_sleep, m_nlc_sleep, m_nlc_sleep, m_nlc_sleep);
                p->Play(false);
            }
            if (m_nlc_wet > 0.05f && m_nlc_rain_beat.size())
            {
                CParticlesObject* steam = CParticlesObject::Create(*m_nlc_rain_beat, TRUE);
                nlc_fx_place(steam, true);
                steam->nlc_set_color(1.f, 1.f, 1.f, m_nlc_wet);
                steam->Play(false);
            }
            m_nlc_tug = 1.f;
            if (m_nlc_hop > 0.f)
                m_nlc_hop_t = 0;
            if (m_nlc_bolt_pull > 0.f && !wakes)
                nlc_tug_bolts();
            m_nlc_beat_power = wakes ? b.power * m_nlc_sleep : b.power;
            m_nlc_beat_strike = b.power > 0.f ? s32(m_nlc_beat_delay) : -1;
        }
    }

    if (m_nlc_beat_strike >= 0)
    {
        m_nlc_beat_strike -= s32(dt);
        if (m_nlc_beat_strike <= 0)
        {
            m_nlc_beat_strike = -1;
            m_nlc_beat_left = m_nlc_beat_light_time;
            if (!m_nlc_beat_sounds.empty())
            {
                ref_sound& snd = m_nlc_beat_sounds[::Random.randI(m_nlc_beat_sounds.size())];
                snd.play_at_pos(0, Position());
                snd.set_volume(std::min(m_nlc_beat_power, 1.f));
                snd.set_frequency(::Random.randF(0.93f, 1.07f));
            }
        }
    }

    if (m_nlc_beat_left <= 0.f)
    {
        if (m_nlc_beat_shine > 0.f)
            nlc_beat_dark();
        return;
    }
    // bright at once, trembling, gone with the arc
    const float k = m_nlc_beat_left / m_nlc_beat_light_time;
    m_nlc_beat_shine = m_nlc_beat_power * powf(k, 0.6f) * ::Random.randF(0.75f, 1.f);
    m_nlc_beat_left -= float(dt) * 0.001f;
    if (m_nlc_beat_light)
    {
        const Fvector& c = m_nlc_beat_light_color;
        m_nlc_beat_light->set_color(c.x * m_nlc_beat_shine, c.y * m_nlc_beat_shine, c.z * m_nlc_beat_shine);
        m_nlc_beat_light->set_range(m_nlc_beat_light_range);
        Fvector pos = Position();
        pos.y += m_nlc_beat_light_height;
        m_nlc_beat_light->set_position(pos);
        m_nlc_beat_light->set_active(true);
    }
}

// The clock of the idle particles: still between two tugs, everything jumps together at one; faster and faster towards the
// explosion ( docs/ANOMALY_VISUALS_DESIGN.md 5.4b )
void CCustomZone::nlc_clock_update(u32 dt)
{
    const s32 blast = s32(m_dwBlowoutExplosionTime);
    const bool pulling = m_nlc_pull_clock > 0.f && m_eZoneState == eZoneStateBlowout && blast > 0; // none born till the blowout is over
    if (pulling != m_nlc_pulling)
    {
        m_nlc_pulling = pulling;
        if (pulling)
        {
            if (m_pIdleParticles)
                m_pIdleParticles->Stop(TRUE); // no new ones, those there are drawn in
        }
        else if (!m_nlc_haze_ptcl_hidden)
            nlc_haze_play_idle_particles(); // a spent zone waits: nlc_spent_update
    }
    m_nlc_tug = std::max(m_nlc_tug - float(dt) / 550.f, 0.f);
    if (!m_pIdleParticles)
    {
        m_nlc_gathered = 0.f;
        return;
    }

    float k = 1.f;
    if (pulling)
        k = 1.f + (m_nlc_pull_clock - 1.f) * powf(std::min(float(m_iStateTime) / float(blast), 1.f), 1.5f);
    else if (m_nlc_beat_tug > 0.f)
    {
        if (m_nlc_gathered < 5000.f)
            k = 2.2f; // the ground fills from the edge: a new zone, or after a burst
        else if (m_eZoneState == eZoneStateIdle)
            k = o_fastmode && Device.vCameraPosition.distance_to(Position()) < m_nlc_beat_dist ? 0.03f + m_nlc_beat_tug * powf(m_nlc_tug, 1.5f) : 0.35f;
    }
    m_nlc_gathered = std::min(m_nlc_gathered + float(dt) * k, 5000.f);
    m_pIdleParticles->nlc_set_time_k(k);
}

void CCustomZone::nlc_spent_update()
{
    float charge = 1.f;
    if (m_eZoneState == eZoneStateBlowout)
        charge = m_iStateTime > s32(m_dwBlowoutExplosionTime) && nlc_fire_state() < 1.f ? 0.f : 1.f; // a Burner once it has burnt out
    else if (m_eZoneState == eZoneStateAccumulate)
        charge = std::clamp(1.f - float(m_StateTime[eZoneStateAccumulate] - m_iStateTime) / float(m_nlc_spent_warn), 0.f, 1.f);

    const bool spent = charge <= 0.f;
    if (spent != m_nlc_is_spent)
    {
        m_nlc_is_spent = spent;
        if (m_nlc_hop > 0.f || m_nlc_swarm)
        {
            // the pieces that fly up now are the ones that lie there afterwards
        }
        else if (spent)
        {
            if (m_pIdleParticles)
                CParticlesObject::SoftRelease(m_pIdleParticles, nlc_fire_state() < 0.f ? 300 : 1500); // under the blast; a Burner is out by now
            if (m_nlc_spent_ptcl.size() && !m_nlc_haze_ptcl_hidden)
            {
                if (!m_nlc_spent_obj)
                    m_nlc_spent_obj = CParticlesObject::Create(*m_nlc_spent_ptcl, FALSE);
                nlc_fx_place(m_nlc_spent_obj);
                m_nlc_spent_obj->Play(false);
            }
        }
        else
        {
            if (m_nlc_spent_obj)
                CParticlesObject::SoftRelease(m_nlc_spent_obj, 500);
            if (!m_nlc_haze_ptcl_hidden)
                nlc_haze_play_idle_particles();
        }
    }

    const float hum = 0.08f + 0.92f * charge;
    if (!fsimilar(hum, m_nlc_hum, 0.01f))
    {
        m_nlc_hum = hum;
        if (m_idle_sound._feedback())
            m_idle_sound.set_volume(hum);
    }
}

// The ground under the zone as a plane, from nine rays; looks only
const Fmatrix& CCustomZone::nlc_fx_xform()
{
    if (!m_nlc_ground_fit || (m_nlc_ground_tilt && !m_nlc_ground_tilted))
        return XFORM();
    nlc_ground_measure();
    return m_nlc_ground_xform;
}

void CCustomZone::nlc_fx_place(CParticlesObject* p, bool upright)
{
    if (m_nlc_ground_tilt)
        p->nlc_set_tilt(m_nlc_ground_tilted);
    if (m_nlc_room_light)
    {
        nlc_room_measure();
        p->nlc_set_shade(m_nlc_shade);
    }
    if (m_nlc_haze_gas)
    {
        nlc_gas_measure();
        p->nlc_set_reach(m_nlc_gas_out.data());
    }
    if (m_nlc_fx_radius > 0.f)
        p->nlc_set_size(std::clamp(CFORM()->getSphere().R / m_nlc_fx_radius, 0.3f, 2.5f));
    if (upright)
    {
        Fmatrix M;
        M.identity();
        M.c.set(nlc_fx_xform().c);
        p->UpdateParent(M, {});
        return;
    }
    p->UpdateParent(nlc_fx_xform(), {});
}

// m from the ground under the zone to the ceiling, as far as reach
float CCustomZone::nlc_room_above(float reach)
{
    const Fvector from = Fvector{0.f, 0.3f, 0.f}.add(nlc_fx_xform().c);
    float done = 0.f;
    for (int i = 0; i < 8 && done < reach; ++i)
    {
        collide::rq_result rq;
        if (!Level().ObjectSpace.RayPick(Fvector{from.x, from.y + done, from.z}, Fvector{0.f, 1.f, 0.f}, reach - done, collide::rqtStatic, rq, nullptr))
            break;
        const SGameMtl* mtl = GMLib.GetMaterialByIdx((Level().ObjectSpace.GetStaticTris() + rq.element)->material);
        if (!mtl || !mtl->Flags.test(SGameMtl::flPassable)) // leaves are no ceiling
            return 0.3f + done + rq.range;
        done += rq.range + 0.03f;
    }
    return reach + 0.3f;
}

float CCustomZone::nlc_rain_here()
{
    const float rain = g_pGamePersistent->Environment().nlc_rain_density_base;
    if (rain <= 0.02f)
        return 0.f;
    nlc_room_measure();
    return std::min(rain * 1.6f, 1.f) * _sqr(1.f - m_nlc_shade);
}

// Hot ground in the rain: steam, and the seams glow less. On Snezhnaya the drops freeze ( 5.11d ). As much as rain falls on the zone itself, not on the player
void CCustomZone::nlc_rain_update()
{
    if (Device.dwTimeGlobal < m_nlc_wet_next)
        return;
    m_nlc_wet_next = Device.dwTimeGlobal + 500;

    float wet = 0.f;
    if (IsEnabled() && !getDestroy() && !(nlc_is_ice() && m_nlc_is_spent)) // on thawed ground no drop freezes
        wet = nlc_rain_here();
    m_nlc_wet += std::clamp(wet - m_nlc_wet, -0.15f, 0.15f); // it builds up and dries within a few seconds

    if (m_nlc_wet > 0.05f)
    {
        if (!m_nlc_rain_obj)
        {
            m_nlc_rain_obj = CParticlesObject::Create(*m_nlc_rain_ptcl, FALSE);
            nlc_fx_place(m_nlc_rain_obj, !nlc_is_ice()); // steam rises, frozen drops lie on the slope
            m_nlc_rain_obj->Play(false);
        }
        m_nlc_rain_obj->nlc_set_color(1.f, 1.f, 1.f, m_nlc_wet);
    }
    else if (m_nlc_rain_obj)
        CParticlesObject::SoftRelease(m_nlc_rain_obj, 1500);
}

// Share of a mutant's health this zone takes in its middle ( nlc_mob_damage ) x what the kind stands ( nlc_zone_vulnerable of its section ),
// as a hit power: the species' immunities were tuned for other things and are taken out again
float CCustomZone::nlc_mob_power(CBaseMonster* M, float rel) const
{
    float k = std::max(READ_IF_EXISTS(pSettings, r_float, M->cNameSect(), "nlc_zone_vulnerable", 1.f), 0.f);
    if (pSettings->line_exist(M->cNameSect(), "nlc_zone_vulnerable_tiers")) // of its own for a weak, an average and a strong one
    {
        const Fvector tiers = pSettings->r_fvector3(M->cNameSect(), "nlc_zone_vulnerable_tiers");
        k = std::max(m_nlc_mob_damage < 0.2f ? tiers.x : m_nlc_mob_damage < 0.45f ? tiers.y : tiers.z, 0.f);
    }
    const float taken = M->conditions().GetHitImmunity(m_eHitTypeBlowout) * M->conditions().nlc_health_hit_part(m_eHitTypeBlowout);
    return taken > 0.0001f ? std::max(m_nlc_mob_damage, 0.f) * rel * k * M->conditions().GetMaxHealth() / taken : 0.f;
}

float CCustomZone::nlc_share_power(CEntityAlive* E, float share) const
{
    float bone = 1.f, wound = 1.f;
    if (m_eHitTypeBlowout == ALife::eHitTypeBurn) // the only one of the zones' types that counts the bone ( CEntityCondition::ConditionHit )
        E->HitScale(0, bone, wound);
    const CAI_Stalker* stalker = smart_cast<CAI_Stalker*>(E);
    const float taken = E->conditions().GetHitImmunity(m_eHitTypeBlowout) * E->conditions().nlc_health_hit_part(m_eHitTypeBlowout) * bone * (stalker ? stalker->nlc_rank_immunity() : 1.f);
    return taken > 0.0001f ? share * E->conditions().GetMaxHealth() / taken : 0.f;
}

// NLC: lines about the anomalies can be switched off without a new engine: config\misc\nlc_log.ltx, one line per [tag]
bool nlc_zone_says(const xr_string& tag)
{
    static xr_map<xr_string, bool> on;
    auto it = on.find(tag);
    if (it == on.end())
        it = on.emplace(tag, !pSettings->line_exist("nlc_log", tag.c_str()) || !!pSettings->r_bool("nlc_log", tag.c_str())).first;
    return it->second;
}

void nlc_zone_msg(LPCSTR format, ...)
{
    const LPCSTR a = strchr(format, '['), b = a ? strchr(a, ']') : nullptr;
    if (b && !nlc_zone_says(xr_string(a + 1, b)))
        return;
    string2048 line;
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    Msg("%s", line);
}

// NLC: up, on with carry of the speed it came with, and outwards just far enough to land outside. No luck in it: the same place and
// speed give the same flight. No good ground that way: half the speed, then only outwards, then straight up; false = no room above
bool CCustomZone::nlc_flight_plan(const Fvector& from, const Fvector& came, const Fvector& look, float want, float body, bool mutant, float slow_fall, float carry, SNlcFlight& F, float hangs)
{
    if (!ph_world)
        return false;
    auto room = [](const Fvector& at, const Fvector& dir, float range) { // m free; leaves and grass are no wall
        float done = 0.f;
        for (int i = 0; i < 8 && done < range; ++i)
        {
            collide::rq_result rq;
            if (!Level().ObjectSpace.RayPick(Fvector().mad(at, dir, done), dir, range - done, collide::rqtStatic, rq, nullptr))
                return range;
            const CDB::TRI* tri = Level().ObjectSpace.GetStaticTris() + rq.element;
            const SGameMtl* mtl = GMLib.GetMaterialByIdx(tri->material);
            if (!mtl || !mtl->Flags.test(SGameMtl::flPassable))
                return done + rq.range;
            done += rq.range + 0.03f;
        }
        return std::min(done, range);
    };
    constexpr Fvector up{0.f, 1.f, 0.f}, down{0.f, -1.f, 0.f};
    const float chest = std::min(1.f, body * 0.6f);
    const float height = std::min(want, room(Fvector{from.x, from.y + chest, from.z}, up, want + body) + chest - body);

    Fvector C;
    XFORM().transform_tiny(C, CFORM()->getSphere().P);
    const Fvector start{from.x - C.x, 0.f, from.z - C.z}; // from the middle
    F.off = start.magnitude();
    F.came = _sqrt(came.x * came.x + came.z * came.z);
    if (height < 0.25f)
        return false;

    const float g = ph_world->Gravity();
    const float above = std::clamp(room(Fvector{from.x, from.y + 0.5f, from.z}, down, 4.f + hangs) - 0.5f, 0.f, 2.9f + hangs); // m over the ground: caught in a jump
    const float vy = _sqrt(2.f * g * height), rise = vy / g;
    float time = rise + _sqrt(2.f * (height + above) / g);
    // with a slow fall ( CPHSimpleCharacter::PhDataUpdate ) it is in the air for longer: height over the start every 0.02 s after the top
    constexpr float tick = 0.02f;
    float drop[256];
    u32 drops = 0;
    if (slow_fall > 0.f)
    {
        float y = height, v = 0.f;
        while (drops < std::size(drop) && y > -above)
        {
            v += tick * (height - y > NLC_SLOW_FALL_FREE ? nlc_slow_fall_accel(v, slow_fall, g) : g);
            y -= tick * v;
            drop[drops++] = y;
        }
        time = rise + tick * float(drops);
    }
    auto climbed = [&](float t) { // m over the start after t s
        if (!drops || t <= rise)
            return vy * t - 0.5f * g * t * t;
        return drop[std::min(u32((t - rise) / tick), drops - 1)];
    };
    // a mutant lands well clear of the edge: only when it stands 1 m away does it avoid the zone it has just learned ( CAnomalyDetector )
    const float reach = CFORM()->getSphere().R + (mutant ? 1.3f : 0.6f);
    const CLevelGraph& graph = ai().level_graph();

    // sideways, m: as far as this speed ( m/s ) takes it, but out of the zone; never faster than it came ( or 4 m/s )
    auto side = [&](float k) {
        Fvector land{start.x + came.x * k * time, 0.f, start.z + came.z * k * time};
        if (const float r = land.magnitude(); r < reach)
        {
            if (r < 0.3f)
                land.set(F.came >= 0.5f ? came.x : look.x, 0.f, F.came >= 0.5f ? came.z : look.z);
            if (land.magnitude() < 0.01f)
                return Fvector{0.f, 0.f, 0.f};
            land.normalize().mul(reach);
        }
        Fvector D{land.x - start.x, 0.f, land.z - start.z};
        const float far_ = D.magnitude(), most = std::max(4.f, F.came) * time;
        if (far_ > most)
            D.mul(most / far_);
        return D;
    };
    // null = it can fly there
    auto refused = [&](const Fvector& D, bool carried) -> LPCSTR {
        const float aside = D.magnitude();
        if (aside < 0.01f)
            return nullptr;
        const Fvector out{D.x / aside, 0.f, D.z / aside};
        if (!carried)
        {
            for (const float y : {0.4f, body * 0.6f, body - 0.2f, height + 0.4f, height + body - 0.3f})
                if (room(Fvector{from.x, from.y + y, from.z}, out, aside + 0.5f) < aside + 0.5f)
                    return "straight up: a wall in the way";
        }
        else // farther: along the arc, the ground need not be flat
        {
            constexpr int steps = 8;
            for (const float y : {0.3f, body - 0.2f})
            {
                Fvector a{from.x, from.y + y, from.z};
                for (int i = 1; i <= steps; ++i)
                {
                    const float t = time * 0.85f * float(i) / float(steps);
                    const Fvector b{from.x + D.x * t / time, from.y + y + climbed(t), from.z + D.z * t / time};
                    Fvector d;
                    d.sub(b, a);
                    const float len = d.magnitude();
                    if (len > 0.01f && room(a, d.div(len), len) < len - 0.01f)
                        return "straight up: a wall in the way";
                    a = b;
                }
                if (y > 0.3f && room(a, out, aside * 0.15f + 0.5f) < aside * 0.15f + 0.5f)
                    return "straight up: a wall in the way";
            }
            // not over a fence into a closed yard
            if (!mutant && room(Fvector{from.x, from.y - above + 1.2f, from.z}, out, aside + 0.5f) < aside + 0.5f)
                return "straight up: a wall in the way";
        }
        const Fvector to{from.x + D.x, from.y, from.z + D.z};
        const float deep = room(Fvector{to.x, to.y + 1.f, to.z}, down, 4.f + hangs) - 1.f; // m below
        const Fvector ground{to.x, to.y - deep, to.z};
        if (deep > 2.9f + hangs)
            return "straight up: no ground to land on";
        if (!mutant) // a mutant may land anywhere: off the AI map the engine brings it back
        {
            const u32 node = graph.vertex_id(Fvector{ground.x, ground.y + 0.5f, ground.z}); // from above: a node a little higher than the floor counts too
            if ((carried && _abs(deep - above) > 1.5f) || !graph.valid_vertex_id(node) || graph.vertex_position(node).distance_to_xz(ground) > 1.2f ||
                _abs(graph.vertex_plane_y(node, ground.x, ground.z) - ground.y) > 1.5f)
                return "straight up: no safe ground to land on";
        }
        return room(Fvector{ground.x, ground.y + 0.3f, ground.z}, up, body) < body - 0.4f ? "straight up: no room at the landing place" : nullptr;
    };

    Fvector go{0.f, 0.f, 0.f};
    F.why = nullptr;
    carry = std::min(carry, 8.f / std::max(F.came * time, 0.01f)); // 8 m at most
    for (const float k : {carry, carry * 0.5f, 0.f})
    {
        const bool carried = k > 0.f && F.came >= 0.5f;
        if (k > 0.f && !carried)
            continue;
        const Fvector D = side(k);
        F.why = refused(D, carried);
        if (F.why)
            continue;
        go = D;
        F.why = !carried ? "outwards" : k < carry ? "carried on, half as far" : "carried on";
        break;
    }
    F.height = height;
    F.aside = go.magnitude();
    F.time = time;
    F.v.set(go.x / time, vy, go.z / time);
    return true;
}

// NLC: the player in the air, thrown by this zone: the rest of the damage when he comes down
void CCustomZone::nlc_flight_update()
{
    CActor* A = Actor();
    CCharacterPhysicsSupport* cps = A ? A->character_physics_support() : nullptr;
    if (!A || !A->g_Alive() || !cps || !cps->movement())
    {
        if (m_nlc_flight.report && nlc_zone_says(m_nlc_flight.tag))
            Msg("~ [%s] %s: the player died of it", m_nlc_flight.tag, cName().c_str());
        m_nlc_flight = {};
        return;
    }
    const u32 now = Device.dwTimeGlobal;
    if (m_nlc_flight.report && now >= m_nlc_flight.report)
    {
        if (nlc_zone_says(m_nlc_flight.tag))
            Msg("~ [%s] %s: health %.2f -> %.2f after the %s", m_nlc_flight.tag, cName().c_str(), m_nlc_flight.health, A->GetfHealth(), m_nlc_flight.at ? "punch" : "landing");
        m_nlc_flight.health = A->GetfHealth();
        m_nlc_flight.report = 0;
    }
    if (!m_nlc_flight.at)
        return;

    m_nlc_flight.top = std::max(m_nlc_flight.top, A->Position().y);
    const u32 ms = now - m_nlc_flight.at;
    if (ms > 6000)
    {
        m_nlc_flight.at = 0;
        return;
    }
    if (ms < 250 || cps->movement()->nlc_launched() || cps->movement()->Environment() == CPHMovementControl::peInAir)
        return;

    if (nlc_zone_says(m_nlc_flight.tag))
        Msg("~ [%s] %s: landed after %u ms, was %.2f m up", m_nlc_flight.tag, cName().c_str(), ms, m_nlc_flight.top - m_nlc_flight.y);
    m_nlc_flight.at = 0;
    if (m_nlc_flight.power > 0.01f)
    {
        // a hit on a leg bone: the body health takes the profile nlc_hit_profile_land for it ( CActorBodyHealth::BeginZoneHit )
        IKinematics* K = smart_cast<IKinematics*>(A->Visual());
        const u16 leg = K ? K->LL_BoneID("bip01_l_calf") : BI_NONE;
        m_nlc_flight.health = A->GetfHealth();
        CreateHit(A->ID(), ID(), Fvector{0.f, 1.f, 0.f}, m_nlc_flight.power, leg == BI_NONE ? 0 : s16(leg), Fvector{0.f, 0.f, 0.f}, 0.f, m_eHitTypeBlowout);
        m_nlc_flight.report = now + 400;
    }
}

void CCustomZone::nlc_room_measure()
{
    const Fvector C = Position();
    if (m_nlc_room_done && m_nlc_room_at.distance_to_sqr(C) < 0.0025f)
        return;
    m_nlc_room_done = true;
    m_nlc_room_at = C;
    nlc_ground_measure();
    Fvector at = m_nlc_ground_found ? m_nlc_ground_xform.c : C;
    at.y += 0.7f;
    const float share = nlc_sky_share(at);
    m_nlc_shade = 1.f - _sqrt(share); // the shader squares it ( curve = 2 in particle_light.ltx )
    if (share < 0.95f)
        nlc_zone_msg("~ [zone_light] %s: %.0f %% of the sky light reaches it", cName().c_str(), share * 100.f);
}

// NLC: litter that fits the ground ( docs/ANOMALY_VISUALS_DESIGN.md 5.8 )
ENlcGround nlc_ground_kind_of(LPCSTR mtl)
{
    auto has = [&](std::initializer_list<LPCSTR> words) { return std::any_of(words.begin(), words.end(), [&](LPCSTR w) { return !!strstr(mtl, w); }); };
    if (has({"asphalt"}))
        return eNlcGroundAsphalt;
    if (has({"grass", "earth", "dirt", "sand", "bush"}))
        return eNlcGroundSoft;
    if (has({"concrete", "tile", "brick", "stucco", "gravel", "shifer", "metal", "tin"}))
        return eNlcGroundHard;
    return eNlcGroundOther;
}

LPCSTR CCustomZone::nlc_ground_ptcl(const shared_str& name, string256& buf)
{
    if (!m_nlc_ground_fx || !name.size())
        return *name;
    nlc_ground_measure();
    if (m_nlc_ground_kind != eNlcGroundHard && m_nlc_ground_kind != eNlcGroundAsphalt)
        return *name;
    xr_strconcat(buf, *name, m_nlc_ground_kind == eNlcGroundAsphalt ? "_asph" : "_hard");
    if (nlc_particles_exist(buf))
        return buf;
    static xr_set<shared_str> told;
    if (told.emplace(buf).second)
        Msg("! [ground] %s: no particles [%s], the normal ones are shown", cNameSect().c_str(), buf);
    return *name;
}

void CCustomZone::nlc_tendrils_update(u32 dt)
{
    if (getDestroy() || m_nlc_tendrils_hidden)
        return;
    if (!m_nlc_tendrils)
    {
        const SNlcTendrilCfg* cfg = nlc_tendril_cfg(m_nlc_tendrils_name.c_str());
        if (!cfg)
        {
            m_nlc_tendrils_name = ""; // told once
            return;
        }
        m_nlc_tendrils = xr_new<CNlcTendrils>(ID(), *cfg);
        m_nlc_greedy = xr_new<CNlcGreedy>(*this, *m_nlc_tendrils);
        nlc_zone_msg("~ [tendrils] %s: [%s]", cName().c_str(), m_nlc_tendrils_name.c_str());
    }
    nlc_ground_measure();
    if (!m_nlc_ground_found)
        return;
    m_nlc_greedy->update(float(dt) * 0.001f, !!IsEnabled());
    m_nlc_tendrils->update(float(dt) * 0.001f, m_nlc_ground_xform, !!IsEnabled());
}

// a Greedy of the waiting set: nothing of it is seen, and the grass stands
void CCustomZone::nlc_tendrils_hide(bool hide)
{
    if (hide == m_nlc_tendrils_hidden)
        return;
    m_nlc_tendrils_hidden = hide;
    if (hide)
    {
        xr_delete(m_nlc_greedy);
        xr_delete(m_nlc_tendrils);
    }
    nlc_grass_eaten(!hide);
}

extern void nlc_grass_eat(u32 id, const Fvector& at, float radius, float strength); // DetailManager_CACHE.cpp

void CCustomZone::nlc_grass_eaten(bool on)
{
    if (on == m_nlc_eaten_on || (on && m_nlc_eaten <= 0.f))
        return;
    m_nlc_eaten_on = on;
    const float r = m_nlc_eaten_r > 0.f ? m_nlc_eaten_r : std::min(CFORM()->getSphere().R, 8.f);
    nlc_grass_eat(ID(), nlc_fx_xform().c, r, on ? m_nlc_eaten : 0.f);
}

void CCustomZone::nlc_ground_measure()
{
    const Fvector C = Position();
    if (m_nlc_ground_done && m_nlc_ground_at.distance_to_sqr(C) < 0.0025f)
        return;
    m_nlc_ground_done = true;
    m_nlc_ground_at = C;
    m_nlc_ground_kind = eNlcGroundOther;

    const float r = std::clamp(CFORM()->getSphere().R * 0.6f, 0.8f, 2.2f);
    float top = 1.2f; // the rays start this high above the zone, but under a ceiling ( below stairs )
    {
        collide::rq_result rq;
        if (Level().ObjectSpace.RayPick(Fvector{C.x, C.y + 0.3f, C.z}, Fvector{0.f, 1.f, 0.f}, 1.f, collide::rqtStatic, rq, nullptr))
            top = 0.3f + rq.range * 0.8f;
    }
    auto height = [&](float x, float z, float& h) {
        collide::rq_result rq;
        const Fvector from = {C.x + x, C.y + top, C.z + z};
        if (!Level().ObjectSpace.RayPick(from, Fvector{0.f, -1.f, 0.f}, top + 3.3f, collide::rqtStatic, rq, nullptr))
            return false;
        h = top - rq.range; // relative to the zone
        return true;
    };

    float base = 0.f, a = 0.f, b = 0.f; // height = base + a x + b z
    bool found = height(0.f, 0.f, base);
    if (!found && top < 1.2f) // the zone lies under the ground: what looked like a ceiling was the ground
    {
        top = 1.2f;
        found = height(0.f, 0.f, base);
    }
    m_nlc_ground_found = found;
    if (found)
    {
        collide::rq_result rq; // the middle once more, for its material
        if (Level().ObjectSpace.RayPick(Fvector{C.x, C.y + top, C.z}, Fvector{0.f, -1.f, 0.f}, top + 3.3f, collide::rqtStatic, rq, nullptr) && !rq.O && rq.element >= 0)
            if (const u16 id = u16((Level().ObjectSpace.GetStaticTris() + rq.element)->material); id < GMLib.CountMaterial())
                if (const SGameMtl* mtl = GMLib.GetMaterialByIdx(id))
                {
                    m_nlc_ground_kind = nlc_ground_kind_of(mtl->m_Name.c_str());
                    if (m_nlc_ground_fx)
                        nlc_zone_msg("~ [ground] %s: %s, litter for %s", cName().c_str(), mtl->m_Name.c_str(),
                            m_nlc_ground_kind == eNlcGroundAsphalt ? "asphalt" : m_nlc_ground_kind == eNlcGroundHard ? "hard ground" : "soft ground ( as normal )");
                }
        // least squares through the centre: the middle always sits on the ground
        float xx = 0.f, zz = 0.f, xz = 0.f, xh = 0.f, zh = 0.f;
        u32 cnt = 0;
        float around[8];
        u32 level = 0;
        for (u32 i = 0; i < 8; ++i)
        {
            const float ang = PI_DIV_4 * float(i);
            float h;
            around[i] = height(r * _cos(ang), r * _sin(ang), h) ? h - base : flt_max;
            level += _abs(around[i]) < 0.1f;
        }
        // a floor that is level on three sides or more is level: stairs or an edge beside it do not tilt it
        const float most = level >= 3 && m_nlc_ground_kind != eNlcGroundSoft ? 0.35f : r * 1.1f;
        for (u32 i = 0; i < 8; ++i)
        {
            const float ang = PI_DIV_4 * float(i), x = r * _cos(ang), z = r * _sin(ang), h = around[i];
            if (_abs(h) > most) // a pit, a wall, a crate
                continue;
            xx += x * x, zz += z * z, xz += x * z, xh += x * h, zh += z * h;
            ++cnt;
        }
        const float det = xx * zz - xz * xz;
        if (cnt >= 5 && det > 0.01f)
        {
            a = (xh * zz - zh * xz) / det;
            b = (zh * xx - xh * xz) / det;
            if (const float steep = _sqrt(a * a + b * b); steep > 1.f) // 45 degrees at most
                a /= steep, b /= steep;
        }
    }
    else
        base = 0.f;

    Fmatrix& M = m_nlc_ground_xform;
    M.identity();
    M.j.set(-a, 1.f, -b).normalize();
    M.i.set(1.f, a, 0.f).normalize();
    M.k.crossproduct(M.i, M.j);
    M.c.set(C.x, C.y + base, C.z);
}

// m to the next thing of the level that is no foliage, reach = none
static float nlc_solid_at(Fvector from, const Fvector& dir, float reach)
{
    float done = 0.f;
    for (u32 i = 0; i < 6 && done < reach; ++i)
    {
        collide::rq_result rq;
        if (!Level().ObjectSpace.RayPick(from, dir, reach - done, collide::rqtStatic, rq, nullptr))
            break;
        if (rq.O || rq.element < 0)
            return done + rq.range;
        const SGameMtl* mtl = GMLib.GetMaterialByIdx((Level().ObjectSpace.GetStaticTris() + rq.element)->material);
        if (!mtl || !mtl->Flags.test(SGameMtl::flPassable))
            return done + rq.range;
        done += rq.range + 0.03f;
        from.mad(dir, rq.range + 0.03f);
    }
    return reach;
}

void CCustomZone::nlc_gas_measure()
{
    const Fvector C = Position();
    if (m_nlc_gas_done && m_nlc_gas_at.distance_to_sqr(C) < 0.0025f)
        return;
    m_nlc_gas_done = true;
    m_nlc_gas_at = C;
    m_nlc_gas_out.fill(0.f);
    m_nlc_gas_floor = 0.35f;
    nlc_ground_measure();
    if (!m_nlc_ground_found)
        return;

    // open ground is uneven and has nothing below it; a floor is even, but may be the ceiling of the next one
    const bool soft = m_nlc_ground_kind == eNlcGroundSoft;
    m_nlc_gas_floor = soft ? 0.35f : 0.12f;
    constexpr float far_ = 4.5f, step = 0.3f; // m
    const Fvector &G = m_nlc_ground_xform.c, &N = m_nlc_ground_xform.j;
    // m above the plane; the plane itself may lie on something these rays go through ( foliage, water )
    const auto height = [&](float x, float y, float z) { return 0.6f - nlc_solid_at(Fvector{G.x + x, G.y + y + 0.6f, G.z + z}, Fvector{0.f, -1.f, 0.f}, 2.1f); };
    if (_abs(height(0.f, 0.f, 0.f)) > 0.3f)
        return;
    u32 walls = 0, edges = 0;
    for (u32 i = 0; i < 8; ++i)
    {
        const float x = _cos(PI_DIV_4 * float(i)), z = _sin(PI_DIV_4 * float(i)), slope = -(N.x * x + N.z * z) / std::max(N.y, 0.1f), len = _sqrt(1.f + slope * slope);
        const Fvector dir = Fvector{x, slope, z}.normalize();
        float reach = nlc_solid_at(Fvector{G.x, G.y + (soft ? 0.5f : 0.25f), G.z}, dir, far_ * len) / len;
        const bool wall = reach < far_ - 0.01f;
        bool edge = false;
        float before = 0.f;
        for (float d = step; d < reach; d += step)
        {
            const float h = height(x * d, slope * d, z * d);
            if (_abs(h - before) > 0.3f || _abs(h) > (soft ? 0.6f : 0.35f))
            {
                reach = d - step * 0.5f;
                edge = true;
                break;
            }
            before = h;
        }
        if (edge || wall)
            m_nlc_gas_out[i] = 1.f / (reach + 0.15f);
        walls += wall && !edge;
        edges += edge;
    }
    if (walls || edges)
        nlc_zone_msg("~ [gas] %s: ends at %u walls and %u steps or edges", cName().c_str(), walls, edges);
}

// NLC: the grass around follows the tugs ( docs/ANOMALY_VISUALS_DESIGN.md 5.4d ): it leans towards the middle ( a negative strength ),
// springs back past upright, leans in more and more while the zone draws in and is free after the explosion
void CCustomZone::nlc_grass_update(u32 dt)
{
    auto* b = g_pGamePersistent->GrassBenderFind(grassbender_id, ID());
    if (!b)
    {
        m_nlc_grass = m_nlc_grass_v = 0.f;
        return;
    }
    float to = m_nlc_grass_rest; // at rest it leans in a little
    if (m_nlc_hop > 0.f) // pressed outwards before a kick, free with it
    {
        if (m_nlc_grass_out)
            to = 0.f;
        else if (m_eZoneState == eZoneStateAwaking || m_eZoneState == eZoneStateBlowout)
            to = m_iStateTime < s32(m_dwBlowoutExplosionTime) || m_eZoneState == eZoneStateAwaking ? 1.6f : 0.f;
        else
            to = m_nlc_hop_t >= 0 && m_nlc_hop_t < s32(m_nlc_hop_press) ? 1.2f : 0.f;
    }
    else if (m_nlc_grass_out)
        to = 0.f;
    else if (m_nlc_pulling)
        to = m_iStateTime < s32(m_dwBlowoutExplosionTime) ? 0.4f + 0.9f * float(m_iStateTime) / float(m_dwBlowoutExplosionTime) : 0.f;
    else if (m_eZoneState == eZoneStateAccumulate)
        to = 0.f;
    else
        to += (1.f - m_nlc_grass_rest) * m_nlc_tug;

    const float t = std::min(float(dt) * 0.001f, 0.05f);
    m_nlc_grass_v += (196.f * (to - m_nlc_grass) - 9.f * m_nlc_grass_v) * t; // 14 rad/s, a third of critical damping
    m_nlc_grass += m_nlc_grass_v * t;
    clamp(m_nlc_grass, -0.6f, 1.5f);
    b->anim = IGame_Persistent::BENDER_ANIM_DEFAULT;
    b->str = b->str_target = (m_nlc_hop > 0.f ? m_nlc_grass : -m_nlc_grass) * m_nlc_grass_tug;
}

// NLC: a tug moves the bolts inside a share of the way to the middle, by a fixed rule: a hop for one on the ground, a bend in the
// path for one in flight. Bolts only: loot must not wander to the middle, nor bodies stay awake for ever.
// While the zone draws in, CBaseGraviZone::Affect moves everything anyway
void CCustomZone::nlc_tug_bolts()
{
    const float g = ph_world ? ph_world->Gravity() : 19.62f;
    const float T = _sqrt(8.f * m_nlc_bolt_hop / g); // s in the air
    for (const SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        if (!io.object || io.object->getDestroy())
            continue;
        CBolt* bolt = smart_cast<CBolt*>(io.object);
        if (!bolt || bolt->H_Parent())
            continue;
        CPhysicsShell* shell = bolt->PPhysicsShell();
        if (!shell || !shell->isActive())
            continue;
        Fvector to;
        to.sub(Position(), bolt->Position()).mul(m_nlc_bolt_pull / T);
        to.y += g * T * 0.5f;
        if (const float v = to.magnitude(); v > 9.f)
            to.mul(9.f / v);
        Fvector own;
        shell->get_LinearVel(own);
        const float k = own.magnitude() > 3.f ? 0.25f + 0.75f * m_nlc_bolt_pull : 1.f;
        own.lerp(own, to, k);
        shell->Enable();
        for (u16 i = 0, n = shell->get_ElementsNumber(); i < n; ++i)
            shell->get_ElementByStoreOrder(i)->set_LinearVel(own);
    }
}

// NLC hops ( docs/ANOMALY_VISUALS_DESIGN.md 5.3d )
void CCustomZone::nlc_hop_update(u32 dt)
{
    if (m_nlc_hop_t < 0)
        return;
    const s32 was = m_nlc_hop_t, press = s32(m_nlc_hop_press);
    m_nlc_hop_t += s32(dt);
    if (was < press && m_nlc_hop_t >= press)
    {
        nlc_hop_kick(false);
        if (IsEnabled()) // not one that only wakes up
            nlc_hop_bolts();
    }
    if (m_nlc_hop_t > press + 600)
        m_nlc_hop_t = -1;
}

void CCustomZone::nlc_hop_kick(bool punch)
{
    if (m_pIdleParticles)
        m_pIdleParticles->nlc_kick(punch ? m_nlc_hop_punch : m_nlc_hop * (nlc_asleep() ? 0.12f + 0.88f * m_nlc_sleep : 1.f), std::clamp(effective_radius() * m_nlc_hop_field, 1.6f, 3.f), punch ? 0.9f : 0.25f, punch);
}

// The first hop is the zone's answer to a bolt and throws it as high as the punch would; later ones lift it with the leaves. Always the same
// height, straight up. Bolts only: loot stays where it is
void CCustomZone::nlc_hop_bolts()
{
    for (SZoneObjectInfo& io : m_ObjectInfoMap)
    {
        CBolt* bolt = io.object && !io.object->getDestroy() ? smart_cast<CBolt*>(io.object) : nullptr;
        if (!bolt || bolt->H_Parent())
            continue;
        const bool again = nlc_was_thrown(bolt->ID());
        if (again)
        {
            if (nlc_in_flight(bolt->ID())) // at the top it is slow as well
                continue;
            Fvector v;
            bolt->PHGetLinearVell(v);
            if (v.square_magnitude() > 2.f) // still in the air
                continue;
        }
        if (nlc_throw_shell(bolt, again ? m_nlc_hop : m_nlc_throw_bolt))
            io.zone_ignore = true;
    }
}

bool CCustomZone::nlc_was_thrown(u16 id) const
{
    for (const SNlcThrown& t : m_nlc_thrown)
        if (t.id == id)
            return Device.dwTimeGlobal - t.time < 600000; // the ids are used again
    return false;
}

bool CCustomZone::nlc_in_flight(u16 id) const
{
    for (const SNlcThrown& t : m_nlc_thrown)
        if (t.id == id)
            return Device.dwTimeGlobal < t.down;
    return false;
}

void CCustomZone::nlc_mark_thrown(u16 id, u32 flight)
{
    for (SNlcThrown& t : m_nlc_thrown)
        if (t.id == id)
        {
            t.time = Device.dwTimeGlobal;
            t.down = t.time + flight;
            return;
        }
    if (m_nlc_thrown.size() >= 32)
        m_nlc_thrown.erase(m_nlc_thrown.begin());
    m_nlc_thrown.push_back({id, Device.dwTimeGlobal, Device.dwTimeGlobal + flight});
}

bool CCustomZone::nlc_throw_shell(CPhysicsShellHolder* obj, float height, bool body, const Fvector& side)
{
    if (height < 0.05f || !obj || obj->getDestroy() || obj->H_Parent())
        return false;
    CPhysicsShell* shell = obj->PPhysicsShell();
    if (!shell || !shell->isActive())
        return false;
    const u16 n = shell->get_ElementsNumber();
    for (u16 i = 0; i < n; ++i)
        if (shell->get_ElementByStoreOrder(i)->isFixed())
            return false;
    const float g = ph_world ? ph_world->Gravity() : 19.62f;
    shell->Enable();
    for (u16 i = 0; i < n; ++i)
        shell->get_ElementByStoreOrder(i)->set_LinearVel(Fvector{side.x, _sqrt(2.f * g * height), side.z});
    const u32 flight = u32(2000.f * _sqrt(2.f * height / g));
    nlc_mark_thrown(obj->ID(), flight);
    if (body)
    {
        const auto it = std::find_if(m_nlc_no_drag.begin(), m_nlc_no_drag.end(), [id = obj->ID()](const SNlcNoDrag& d) { return d.id == id; });
        if (it != m_nlc_no_drag.end()) // thrown again before it came down
            it->until = Device.dwTimeGlobal + flight;
        else if (m_nlc_no_drag.size() < 32)
        {
            float linear, angular; // 0 already: a Whirligig or telekinesis had this body, or another zone throws it; only the scale is left then
            shell->GetAirResistance(linear, angular);
            m_nlc_no_drag.push_back({obj->ID(), Device.dwTimeGlobal + flight, linear, angular});
            shell->SetAirResistance(0.f, angular);
            shell->set_DynamicScales(1.f);
        }
    }
    return true;
}

void CCustomZone::nlc_drag_back(bool all)
{
    for (u32 i = m_nlc_no_drag.size(); i-- > 0;)
    {
        const SNlcNoDrag& d = m_nlc_no_drag[i];
        if (!all && Device.dwTimeGlobal < d.until)
            continue;
        CPhysicsShellHolder* obj = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(d.id));
        if (CPhysicsShell* shell = obj && !obj->getDestroy() ? obj->PPhysicsShell() : nullptr)
        {
            float linear, angular;
            shell->GetAirResistance(linear, angular);
            if (linear <= 0.f)
            {
                shell->SetAirResistance(d.linear, d.angular);
                shell->set_DynamicScales();
            }
        }
        m_nlc_no_drag.erase(m_nlc_no_drag.begin() + i);
    }
}

float CCustomZone::nlc_tug_state() const
{
    if (m_nlc_hop > 0.f) // 2 = pressed down before the punch
    {
        if (m_eZoneState == eZoneStateAwaking || (m_eZoneState == eZoneStateBlowout && m_iStateTime < s32(m_dwBlowoutExplosionTime)))
            return 2.f;
        return m_eZoneState == eZoneStateIdle && m_nlc_hop_t >= 0 ? std::max(1.f - float(m_nlc_hop_t) / 550.f, 0.f) : 0.f;
    }
    if (m_nlc_beat_tug <= 0.f)
        return -1.f;
    if (m_eZoneState == eZoneStateDisabled)
        return 0.f;
    if (m_nlc_pulling)
        return m_iStateTime < s32(m_dwBlowoutExplosionTime) ? 1.f + float(m_iStateTime) / float(m_dwBlowoutExplosionTime) : 0.f;
    return m_eZoneState == eZoneStateIdle ? std::min(m_nlc_tug, 1.f) : 0.f;
}

// NLC anomaly haze (docs/ANOMALY_HAZE_DESIGN.md 3.3, 3.5, 13): registry entry, zone light, sun visibility, volumetric
// flag of the zone lights, ssfx_haze_particles. Called from UpdateWorkload ( every frame in fast mode, else per schedule ).
void CCustomZone::nlc_haze_volumetric(bool off)
{
    if (off == m_nlc_haze_vol_off)
        return;
    m_nlc_haze_vol_off = off;
    if (m_pIdleLight && IdleLightVolumetric)
        m_pIdleLight->set_volumetric(!off);
    if (m_pLight && BlowLightVolumetric)
        m_pLight->set_volumetric(!off);
}

void CCustomZone::nlc_haze_play_idle_particles()
{
    if (!*m_sIdleParticles || m_nlc_is_spent) // spent: nlc_spent_update brings them back
        return;
    if (!m_pIdleParticles)
    {
        string256 buf;
        m_pIdleParticles = CParticlesObject::Create(nlc_ground_ptcl(m_sIdleParticles, buf), FALSE);
    }
    nlc_fx_place(m_pIdleParticles);
    m_pIdleParticles->Play(false);
}

// Swaps idle_particles for nlc_haze_idle_particles while hazed ( the big glow puffs are dropped: the haze replaces them )
void CCustomZone::nlc_haze_swap_particles(bool haze)
{
    if (!m_nlc_haze_ptcl.size() || haze == m_nlc_haze_ptcl_swapped)
        return;
    m_nlc_haze_ptcl_swapped = haze;
    m_sIdleParticles = haze ? m_nlc_haze_ptcl : m_nlc_haze_ptcl_orig;
    const bool playing = m_pIdleParticles && m_pIdleParticles->IsPlaying();
    if (m_pIdleParticles)
    {
        m_pIdleParticles->Stop(FALSE);
        CParticlesObject::Destroy(m_pIdleParticles);
    }
    if (playing)
        nlc_haze_play_idle_particles();
}

void CCustomZone::nlc_haze_update()
{
    // spent: the air clears once the flash of the discharge is gone
    // ( not over ice: its fog is thickest then, CMosquitoBald::nlc_ice_fog )
    // gas over the fruit punch: an explosion throws it apart, it creeps back before the bath is ready again
    const bool gas = m_nlc_haze_gas;
    float spread = 1.f, glow = 1.f;
    const float air = gas ? nlc_gas_state(spread, glow) : 1.f;
    const bool on = IsEnabled() && !getDestroy() && (nlc_is_ice() || (gas ? air > 0.f : !nlc_quiet() && !(m_nlc_is_spent && !(m_pLight && m_pLight->get_active()))));
    const Fsphere& s = CFORM()->getSphere();
    Fvector P;
    XFORM().transform_tiny(P, s.P);
    if (nlc_is_ice() || gas)
        P = nlc_fx_xform().c;
    if (on || m_nlc_haze_on)
    {
        nlc_haze_set(ID(), cName().c_str(), m_nlc_haze_name.c_str(), P, s.R, on); // off: the registry fades it out and drops it
        nlc_ground_measure();
        // no haze under the floor; a shape far from the zone's own place has other ground below it
        const Fvector O = Position();
        const bool same_place = (P.x - O.x) * (P.x - O.x) + (P.z - O.z) * (P.z - O.z) < 0.25f;
        nlc_haze_floor(ID(), m_nlc_ground_xform.c, m_nlc_ground_xform.j, m_nlc_ground_found && same_place);
    }
    m_nlc_haze_on = on;

    const SNlcHazeProfile* p = nlc_haze_profile_get(nlc_haze_zone_profile(ID()));
    const bool active = on && p && ps_ssfx_haze;
    if (active && (p->shape == 1 || p->shape == 4)) // measured once per place
    {
        nlc_room_measure();
        if (p->shape == 4)
        {
            nlc_gas_measure();
            nlc_haze_gas(ID(), air, spread, glow, m_nlc_shade);
            nlc_haze_reach(ID(), m_nlc_gas_out.data(), m_nlc_gas_floor);
        }
        nlc_haze_shelter(ID(), std::clamp((m_nlc_shade - 0.2f) / 0.4f, 0.f, 1.f));
    }

    nlc_haze_volumetric(active && !p->keep_volumetric_light);

    // phase 2: the trimmed idle particle set while the haze is drawn, the section's set otherwise
    if (on || !nlc_quiet()) // a bath that rests keeps its choice, so its film does not start twice when it is back
        nlc_haze_swap_particles(active);

    // idle particles hidden for the haze-only comparison; Disable / Enable stop and start them on their own
    if (!on)
        m_nlc_haze_ptcl_hidden = false;
    else
    {
        const bool hide = active && !ps_ssfx_haze_particles;
        if (hide && !m_nlc_haze_ptcl_hidden && m_pIdleParticles)
            m_pIdleParticles->Stop(FALSE);
        else if (!hide && m_nlc_haze_ptcl_hidden && !(gas && nlc_quiet()))
            nlc_haze_play_idle_particles();
        m_nlc_haze_ptcl_hidden = hide;
    }

    if (!active)
    {
        if (!on)
            nlc_haze_light(ID(), Position(), Fvector{}, 0.f); // switched off during a flash: the fading haze goes dark
        return;
    }

    // zone lights: the idle light ( animated colour from UpdateIdleLight ) plus the blowout flash while it fades
    Fvector col{}, pos = Position();
    float range = 0.f;
    if (m_pIdleLight && m_pIdleLight->get_active())
    {
        col = m_nlc_haze_idle_col;
        range = m_nlc_haze_idle_range;
        pos.y += m_fIdleLightHeight;
    }
    if (m_pLight && m_pLight->get_active() && m_fLightTime > 0.f)
    {
        const float scale = powf(std::clamp(m_fLightTimeLeft / m_fLightTime, 0.f, 1.f) + EPS_L, 0.15f);
        col.add(Fvector().set(m_LightColor.r * scale, m_LightColor.g * scale, m_LightColor.b * scale));
        range = std::max(range, m_fLightRange * scale);
        pos = Position();
        pos.y += m_fLightHeight;
    }
    else if (m_nlc_beat_shine > 0.f && m_nlc_beat_light_range > 0.f) // the flash of a beat
    {
        col.mad(m_nlc_beat_light_color, m_nlc_beat_shine);
        range = std::max(range, m_nlc_beat_light_range);
        pos = Position();
        pos.y += m_nlc_beat_light_height;
    }
    nlc_haze_light(ID(), pos, col, range);

    // sun visibility: one static ray from inside the haze towards the sun every 0.5 s, only near the camera
    if (Device.dwTimeGlobal >= m_nlc_haze_sun_next && Device.vCameraPosition.distance_to(P) < 150.f)
    {
        m_nlc_haze_sun_next = Device.dwTimeGlobal + 500 + (ID() % 7) * 20;
        Fvector dir = g_pGamePersistent->Environment().CurrentEnv->sun_dir;
        dir.invert();
        float vis = 0.f;
        if (dir.y > 0.02f)
        {
            dir.normalize();
            Fvector start = P;
            start.y += std::min(p->height, s.R * p->radius_k) * 0.5f + 0.2f;
            vis = Level().ObjectSpace.RayTest(start, dir, 100.f, collide::rqtStatic, nullptr, this) ? 0.f : 1.f;
        }
        nlc_haze_sun(ID(), vis);
    }
}

void CCustomZone::exit_Zone(SZoneObjectInfo& io)
{
    if (m_nlc_flytrap)
        nlc_flytrap_release(io.object); // NLC

    StopObjectIdleParticles(io.object);
    if (!getDestroy())
        callback(GameObject::eZoneExit)(lua_game_object(), io.object->lua_game_object());
}

void CCustomZone::PlayAccumParticles()
{
    if (m_sAccumParticles.size())
    {
        CParticlesObject* pParticles;
        pParticles = CParticlesObject::Create(*m_sAccumParticles, TRUE);
        pParticles->UpdateParent(XFORM(), {});
        pParticles->Play(false);
    }

    if (m_accum_sound._handle())
        m_accum_sound.play_at_pos(0, Position());
}

void CCustomZone::PlayAwakingParticles()
{
    if (m_sAwakingParticles.size())
    {
        CParticlesObject* pParticles;
        pParticles = CParticlesObject::Create(*m_sAwakingParticles, TRUE);
        pParticles->UpdateParent(XFORM(), {});
        pParticles->Play(false);
    }

    if (m_awaking_sound._handle())
        m_awaking_sound.play_at_pos(0, Position());
}

void CCustomZone::UpdateOnOffState()
{
    if (!UseOnOffTime)
        return;

    bool dest_state;
    u32 t = (Device.dwTimeGlobal - m_StartTime + m_TimeShift) % (m_TimeToEnable + m_TimeToDisable);
    if (t < m_TimeToEnable)
        dest_state = true;
    else if (t >= (m_TimeToEnable + m_TimeToDisable))
        dest_state = true;
    else
    {
        dest_state = false;
        VERIFY(t < (m_TimeToEnable + m_TimeToDisable));
    }

    if ((eZoneStateDisabled == m_eZoneState) && dest_state)
    {
        GoEnabledState();
    }
    else if ((eZoneStateIdle == m_eZoneState) && !dest_state)
    {
        GoDisabledState();
    }
}

void CCustomZone::GoDisabledState()
{
    // switch to disable
    OnStateSwitch(eZoneStateDisabled);

    OBJECT_INFO_VEC_IT it = m_ObjectInfoMap.begin();
    OBJECT_INFO_VEC_IT it_e = m_ObjectInfoMap.end();

    for (; it != it_e; ++it)
        exit_Zone(*it);

    m_ObjectInfoMap.clear();
    feel_touch.clear();
}

void CCustomZone::GoEnabledState()
{
    // switch to idle
    OnStateSwitch(eZoneStateIdle);
}

BOOL CCustomZone::feel_touch_on_contact(CObject* O)
{
    if ((spatial.type | STYPE_VISIBLEFORAI) != spatial.type)
        return (FALSE);

    return (inherited::feel_touch_on_contact(O));
}

BOOL CCustomZone::AlwaysTheCrow()
{
    // NLC: also in fast mode. Beyond CROW_RADIUS ( 30 m ) the engine drops the object otherwise, and its clock got one frame per
    // scheduled update: anomalies 30 - 50 m away ran about 14 times too slowly
    if ((m_b_always_fastmode || o_fastmode) && (IsEnabled() || nlc_asleep() || nlc_tendrils_on()))
        return TRUE;
    else
        return inherited::AlwaysTheCrow();
}

void CCustomZone::GrassBenderRelease()
{
    if (g_pGamePersistent->GrassBenderFind(grassbender_id, ID()))
        g_pGamePersistent->GrassBendersRemoveByIndex(grassbender_id);
    grassbender_id = 0;
}

void CCustomZone::GrassZoneUpdate()
{
    if (m_BendGrass_idle_anim <= -1 && m_BendGrass_whenactive_anim <= -1)
        return;
    if (nlc_grass_held()) // NLC
    {
        if (grassbender_id)
            GrassBenderRelease();
        return;
    }

    bool IsActive{};
    s8 targetAnim = -1;

    // If m_BendGrass_Blowout_time is not set, use m_eZoneState to detect activation
    if (m_BendGrass_Blowout_time <= -1)
        IsActive = m_eZoneState != eZoneStateIdle;
    else
        IsActive = m_fBlowoutTimeLeft > Device.dwTimeGlobal;
    if (const float fire = nlc_fire_state(); fire >= 0.f)
        IsActive = fire > 0.f; // NLC: only while it burns

    // Target animation depending if Zone is active
    targetAnim = IsActive && m_BendGrass_whenactive_anim > -1 ? m_BendGrass_whenactive_anim : m_BendGrass_idle_anim;

    // Update grass bender if the animation is > -1
    const auto* owned = g_pGamePersistent->GrassBenderFind(grassbender_id, ID());
    if (targetAnim > -1 || (owned && owned->anim > -1))
        g_pGamePersistent->GrassBendersUpdate(ID(), grassbender_id, grassbender_frame, Position(), m_BendGrass_idle_radius, 0.0f);
    else
        GrassBenderRelease();

    // Return if grassbender_id doesn't exist
    auto* b = g_pGamePersistent->GrassBenderFind(grassbender_id, ID());
    if (!b)
        return;

    if (m_nlc_grass_tug > 0.f) // NLC: nlc_grass_update moves it
    {
        m_nlc_grass_out = false;
        return;
    }

    // Animation transition, diminish intensity to 0 and change.
    if (b->anim != targetAnim)
    {
        b->str_target += IGame_Persistent::GrassBenderToValue(b->str_target, 0.0f, 7.5f, false);

        if (b->str_target <= 0.05f)
            b->anim = targetAnim;

        return;
    }

    // Apply settings when needed
    if (IsActive)
    {
        if (m_BendGrass_whenactive_speed >= 0)
            b->speed += IGame_Persistent::GrassBenderToValue(b->speed, m_BendGrass_whenactive_speed, 10.0f, true);

        if (m_BendGrass_whenactive_str >= 0)
            b->str_target += IGame_Persistent::GrassBenderToValue(b->str_target, m_BendGrass_whenactive_str, 10.0f, true);
    }
    else
    {
        b->speed += IGame_Persistent::GrassBenderToValue(b->speed, m_BendGrass_idle_speed, 10.0f, true);
        b->str_target += IGame_Persistent::GrassBenderToValue(b->str_target, m_BendGrass_idle_str, 10.0f, true);
    }
}
