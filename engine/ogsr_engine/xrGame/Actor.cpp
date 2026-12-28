#include "stdafx.h"
#include "fl_hook.h"
#include "nlc_gunplay.h"
#include "Actor_Flags.h"
#include "hudmanager.h"
#ifdef DEBUG
#include "ode_include.h"
#include "PHDebug.h"
#endif // DEBUG
#include "alife_space.h"
#include "hit.h"
#include "PHDestroyable.h"
#include "Car.h"
#include "xrserver_objects_alife_monsters.h"
#include "CameraLook.h"
#include "CameraFirstEye.h"
#include "player_hud.h"
#include "effectorfall.h"
#include "EffectorBobbing.h"
#include "nlc_gait.h" // NLC: gait clock
#include "clsid_game.h"
#include "ActorEffector.h"
#include "EffectorZoomInertion.h"
#include "SleepEffector.h"
#include "character_info.h"
#include "CustomOutfit.h"
#include "actorcondition.h"
#include "UIGameCustom.h"

// breakpoints
#include "../xr_3da/xr_input.h"

//
#include "Actor.h"
#include "ai/monsters/basemonster/base_monster.h" // NLC
#include "ai/monsters/basemonster/nlc_eaten_body.h" // NLC
#include "ai/monsters/poltergeist/poltergeist.h" // NLC
#include "MosquitoBald.h" // NLC
#include "mincer.h" // NLC
#include "nlc_acid.h" // NLC
#include "wound.h" // NLC
#include "ParticlesObject.h" // NLC
#include "CustomZone.h"
#include "actor_anim_defs.h"
#include "HudItem.h"
#include "ai_sounds.h"
#include "ai_space.h"
#include "trade.h"
#include "inventory.h"
#include "Physics.h"
#include "level.h"
#include "GamePersistent.h"
#include "game_cl_base.h"
#include "game_cl_single.h"
#include "xrmessages.h"
#include "string_table.h"
#include "usablescriptobject.h"
#include "nlc_body_health.h" // NLC: green health from artifact regeneration
#include "ExtendedGeom.h"
#include "alife_registry_wrappers.h"
#include "../Include/xrRender/Kinematics.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "artifact.h"
#include "CharacterPhysicsSupport.h"
#include "material_manager.h"
#include "IColisiondamageInfo.h"
#include "ui/UIMainIngameWnd.h"
#include "ui/UIArtefactPanel.h"
#include "map_manager.h"
#include "GameTaskManager.h"
#include "actor_memory.h"
#include "Script_Game_Object.h"
#include "Game_Object_Space.h"
#include "script_callback_ex.h"
#include "InventoryBox.h"
#include "location_manager.h"
#include "PHCapture.h"
#include "CustomDetector.h"
#include "UIStaticItem.h"

// Tip for action for object we're looking at
constexpr const char* m_sCarCharacterUseAction = "car_character_use";
constexpr const char* m_sCharacterUseAction = "character_use";
constexpr const char* m_sDeadCharacterUseAction = "dead_character_use";
constexpr const char* m_sDeadCharacterUseOrDragAction = "dead_character_use_or_drag";
constexpr const char* m_sInventoryItemUseAction = "inventory_item_use";
constexpr const char* m_sInventoryItemUseOrDragAction = "inventory_item_use_or_drag";
constexpr const char* m_sGameObjectDragAction = "game_object_drag";

static float IReceived = 0;
static float ICoincidenced = 0;

Flags32 psActorFlags{AF_KEYPRESS_ON_START | AF_CAM_COLLISION | AF_CAM_COLLISION_COP | /*AF_AI_VOLUMETRIC_LIGHTS | AF_DOF_ZOOM | AF_DOF_RELOAD |*/ AF_3D_PDA | AF_ALWAYSRUN |
                     AF_FIRST_PERSON_DEATH | AF_MUSIC_TRACKS | AF_WEAPON_BOBBING | AF_WEAPON_BOBBING_ADS_ONLY |
                     AF_3D_SCOPES | AF_SHOW_DYN_DESC_WND | AF_UI_FADE}; // NLC: 3D scopes, the inventory info popup and the UI fade on by default

static bool updated;

CActor::CActor() : CEntityAlive(), current_ik_cam_shift(0)
{
    encyclopedia_registry = xr_new<CEncyclopediaRegistryWrapper>();
    game_news_registry = xr_new<CGameNewsRegistryWrapper>();
    // Cameras
    cameras[eacFirstEye] = xr_new<CCameraFirstEye>(this);
    cameras[eacFirstEye]->Load("actor_firsteye_cam");

    if constexpr (true /*strstr(Core.Params,"-psp")*/)
        psActorFlags.set(AF_PSP, TRUE);
    else
        psActorFlags.set(AF_PSP, FALSE);

    if (psActorFlags.test(AF_PSP))
    {
        cameras[eacLookAt] = xr_new<CCameraLook2>(this);
        cameras[eacLookAt]->Load("actor_look_cam_psp");
    }
    else
    {
        cameras[eacLookAt] = xr_new<CCameraLook>(this);
        cameras[eacLookAt]->Load("actor_look_cam");
    }
    cameras[eacFreeLook] = xr_new<CCameraLook>(this);
    cameras[eacFreeLook]->Load("actor_free_cam");

    cam_active = eacFirstEye;
    fPrevCamPos = 0.0f;
    vPrevCamDir.set(0.f, 0.f, 1.f);
    fCurAVelocity = 0.0f;
    // эффекторы
    pCamBobbing = 0;
    m_pSleepEffector = NULL;
    m_pSleepEffectorPP = NULL;

    r_torso.yaw = 0;
    r_torso.pitch = 0;
    r_torso.roll = 0;
    r_torso_tgt_roll = 0;
    r_model_yaw = 0;
    r_model_yaw_delta = 0;
    r_model_yaw_dest = 0;

    b_DropActivated = 0;
    f_DropPower = 0.f;

    m_fRunFactor = 2.f;
    m_fCrouchFactor = 0.2f;
    m_fClimbFactor = 1.f;
    m_fCamHeightFactor = 0.87f;

    m_fFallTime = s_fFallTime;
    m_bAnimTorsoPlayed = false;

    m_pPhysicsShell = NULL;

    m_holder = NULL;
    m_holderID = u16(-1);

#ifdef DEBUG
    Device.seqRender.Add(this, REG_PRIORITY_LOW);
#endif

    //разрешить использование пояса в inventory
    inventory().SetBeltUseful(true);

    m_pPersonWeLookingAt = NULL;
    m_pVehicleWeLookingAt = NULL;
    m_pObjectWeLookingAt = NULL;
    m_bPickupMode = false;

    m_pActorEffector = NULL;

    m_bZoomAimingMode = false;

    m_sDefaultObjAction = nullptr;

    m_fSprintFactor = 4.f;

    m_pUsableObject = NULL;

    m_anims = xr_new<SActorMotions>();
    m_vehicle_anims = xr_new<SActorVehicleAnims>();
    m_entity_condition = NULL;
    m_iLastHitterID = u16(-1);
    m_iLastHittingWeaponID = u16(-1);
    m_game_task_manager = NULL;
    m_statistic_manager = NULL;
    //-----------------------------------------------------------------------------------
    m_memory = xr_new<CActorMemory>(this);
    m_bOutBorder = false;
    hit_probability = 1.f;
    m_feel_touch_characters = 0;
    //-----------------------------------------------------------------------------------

    m_location_manager = xr_new<CLocationManager>(this);

    m_fDrugPsyProtectionCoeff = 1.f;
    m_fDrugRadProtectionCoeff = 1.f;

    m_loaded_ph_box_id = 0;
    updated = false;

    // Alex ADD: for smooth crouch fix
    CurrentHeight = 0.f;

    hit_slowmo = 0.f;
}

CActor::~CActor()
{
    xr_delete(m_location_manager);

    xr_delete(m_memory);

    xr_delete(encyclopedia_registry);
    xr_delete(game_news_registry);
#ifdef DEBUG
    Device.seqRender.Remove(this);
#endif
    // xr_delete(Weapons);
    for (int i = 0; i < eacMaxCam; ++i)
        xr_delete(cameras[i]);

    m_HeavyBreathSnd.destroy();
    m_BloodSnd.destroy();

    xr_delete(m_pActorEffector);

    xr_delete(m_pSleepEffector);

    xr_delete(m_pPickupDot);

    xr_delete(m_pPhysics_support);

    xr_delete(m_anims);
    xr_delete(m_vehicle_anims);
}

void CActor::reinit()
{
    character_physics_support()->movement()->CreateCharacter();
    character_physics_support()->movement()->SetPhysicsRefObject(this);
    CEntityAlive::reinit();
    CInventoryOwner::reinit();

    character_physics_support()->in_Init();
    material().reinit();

    m_pUsableObject = NULL;
    memory().reinit();

    set_input_external_handler(0);
    m_time_lock_accel = 0;
}

void CActor::reload(LPCSTR section)
{
    CEntityAlive::reload(section);
    CInventoryOwner::reload(section);
    material().reload(section);
    CStepManager::reload(section);
    memory().reload(section);
    m_location_manager->reload(section);
}

void CActor::Load(LPCSTR section)
{
    // Msg						("Loading actor: %s",section);
    inherited::Load(section);
    material().Load(section);
    CInventoryOwner::Load(section);
    m_location_manager->Load(section);

    OnDifficultyChanged();
    //////////////////////////////////////////////////////////////////////////
    ISpatial* self = smart_cast<ISpatial*>(this);
    if (self)
    {
        self->spatial.type |= STYPE_VISIBLEFORAI;
        self->spatial.type &= ~STYPE_REACTTOSOUND;
    }
    //////////////////////////////////////////////////////////////////////////

    // m_PhysicMovementControl: General
    // m_PhysicMovementControl->SetParent		(this);
    Fbox bb;
    Fvector vBOX_center, vBOX_size;
    // m_PhysicMovementControl: BOX
    vBOX_center = pSettings->r_fvector3(section, "ph_box2_center");
    vBOX_size = pSettings->r_fvector3(section, "ph_box2_size");
    bb.set(vBOX_center, vBOX_center);
    bb.grow(vBOX_size);
    character_physics_support()->movement()->SetBox(2, bb);

    if (pSettings->line_exist(section, "ph_box4_center") && pSettings->line_exist(section, "ph_box4_size"))
    {
        vBOX_center = pSettings->r_fvector3(section, "ph_box4_center");
        vBOX_size = pSettings->r_fvector3(section, "ph_box4_size");
        bb.set(vBOX_center, vBOX_center);
        bb.grow(vBOX_size);
        character_physics_support()->movement()->SetBox(4, bb);
    }
    else
        character_physics_support()->movement()->SetBox(4, bb);

    // m_PhysicMovementControl: BOX
    vBOX_center = pSettings->r_fvector3(section, "ph_box1_center");
    vBOX_size = pSettings->r_fvector3(section, "ph_box1_size");
    bb.set(vBOX_center, vBOX_center);
    bb.grow(vBOX_size);
    character_physics_support()->movement()->SetBox(1, bb);

    if (pSettings->line_exist(section, "ph_box3_center") && pSettings->line_exist(section, "ph_box3_size"))
    {
        vBOX_center = pSettings->r_fvector3(section, "ph_box3_center");
        vBOX_size = pSettings->r_fvector3(section, "ph_box3_size");
        bb.set(vBOX_center, vBOX_center);
        bb.grow(vBOX_size);
        character_physics_support()->movement()->SetBox(3, bb);
    }
    else
        character_physics_support()->movement()->SetBox(3, bb);

    // m_PhysicMovementControl: BOX
    vBOX_center = pSettings->r_fvector3(section, "ph_box0_center");
    vBOX_size = pSettings->r_fvector3(section, "ph_box0_size");
    bb.set(vBOX_center, vBOX_center);
    bb.grow(vBOX_size);
    character_physics_support()->movement()->SetBox(0, bb);

    //// m_PhysicMovementControl: Foots
    // Fvector	vFOOT_center= pSettings->r_fvector3	(section,"ph_foot_center"	);
    // Fvector	vFOOT_size	= pSettings->r_fvector3	(section,"ph_foot_size"		);
    // bb.set	(vFOOT_center,vFOOT_center); bb.grow(vFOOT_size);
    ////m_PhysicMovementControl->SetFoots	(vFOOT_center,vFOOT_size);

    // m_PhysicMovementControl: Crash speed and mass
    float cs_min = pSettings->r_float(section, "ph_crash_speed_min");
    float cs_max = pSettings->r_float(section, "ph_crash_speed_max");
    float mass = pSettings->r_float(section, "ph_mass");
    character_physics_support()->movement()->SetCrashSpeeds(cs_min, cs_max);
    character_physics_support()->movement()->SetMass(mass);
    if (pSettings->line_exist(section, "stalker_restrictor_radius"))
        character_physics_support()->movement()->SetActorRestrictorRadius(CPHCharacter::rtStalker, pSettings->r_float(section, "stalker_restrictor_radius"));
    if (pSettings->line_exist(section, "stalker_small_restrictor_radius"))
        character_physics_support()->movement()->SetActorRestrictorRadius(CPHCharacter::rtStalkerSmall, pSettings->r_float(section, "stalker_small_restrictor_radius"));
    if (pSettings->line_exist(section, "medium_monster_restrictor_radius"))
        character_physics_support()->movement()->SetActorRestrictorRadius(CPHCharacter::rtMonsterMedium, pSettings->r_float(section, "medium_monster_restrictor_radius"));
    character_physics_support()->movement()->Load(section);

    m_fWalkAccel = pSettings->r_float(section, "walk_accel");
    m_fJumpSpeed = pSettings->r_float(section, "jump_speed");
    m_fRunFactor = pSettings->r_float(section, "run_coef");
    m_fRunBackFactor = pSettings->r_float(section, "run_back_coef");
    m_fWalkBackFactor = pSettings->r_float(section, "walk_back_coef");
    m_fCrouchFactor = pSettings->r_float(section, "crouch_coef");
    m_fClimbFactor = pSettings->r_float(section, "climb_coef");
    m_fSprintFactor = pSettings->r_float(section, "sprint_koef");
    m_nlc_speed_mult_once = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_speed_mult_once", false); // NLC

    m_fWalk_StrafeFactor = READ_IF_EXISTS(pSettings, r_float, section, "walk_strafe_coef", 1.0f);
    m_fRun_StrafeFactor = READ_IF_EXISTS(pSettings, r_float, section, "run_strafe_coef", 1.0f);

    m_hit_slowmo_jump = READ_IF_EXISTS(pSettings, r_bool, section, "hit_slowmo_jump", false);

    m_fMovementSpeedMultiplier = 1.0f;

    m_fCamHeightFactor = pSettings->r_float(section, "camera_height_factor");
    character_physics_support()->movement()->SetJumpUpVelocity(m_fJumpSpeed);
    float AirControlParam = pSettings->r_float(section, "air_control_param");
    character_physics_support()->movement()->SetAirControlParam(AirControlParam);

    m_fPickupInfoRadius = pSettings->r_float(section, "pickup_info_radius");

    // NLC: pickup assist and item marks (docs/LOOT_INTERACTION_DESIGN.md 2, 5.3). Defaults keep the stock behaviour.
    m_bPickupAssist = READ_IF_EXISTS(pSettings, r_bool, section, "pickup_assist_enabled", true);
    m_bUseRayFromCamera = READ_IF_EXISTS(pSettings, r_bool, section, "use_ray_from_camera", false);
    m_fPickupInfoNameRadius = READ_IF_EXISTS(pSettings, r_float, section, "pickup_info_name_radius", m_fPickupInfoRadius);
    m_bPickupInfoNameTargetOnly = READ_IF_EXISTS(pSettings, r_bool, section, "pickup_info_name_target_only", false);
    m_fPickupAssistActorRadius = READ_IF_EXISTS(pSettings, r_float, section, "pickup_assist_actor_radius", 2.f);
    m_fPickupAssistRayRadius = READ_IF_EXISTS(pSettings, r_float, section, "pickup_assist_ray_radius", 1.f);
    m_fPickupAssistConeDeg = READ_IF_EXISTS(pSettings, r_float, section, "pickup_assist_cone_deg", 0.f);
    m_fPickupAssistMinRadius = READ_IF_EXISTS(pSettings, r_float, section, "pickup_assist_min_radius", 0.f);
    {
        LPCSTR mode = READ_IF_EXISTS(pSettings, r_string, section, "pickup_info_mode", "name");
        if (!xr_strcmp(mode, "dot"))
            m_PickupInfoMode = 1;
        else if (!xr_strcmp(mode, "both"))
            m_PickupInfoMode = 3;
        else
        {
            if (xr_strcmp(mode, "name"))
                Msg("! [%s] unknown pickup_info_mode [%s], using [name]", __FUNCTION__, mode);
            m_PickupInfoMode = 2;
        }
    }
    m_PickupInfoDotTexture = READ_IF_EXISTS(pSettings, r_string, section, "pickup_info_dot_texture", "ui\\ui_loot_dot");
    m_fPickupInfoDotSize = READ_IF_EXISTS(pSettings, r_float, section, "pickup_info_dot_size", 8.f);
    m_fPickupInfoDotSizeFar = READ_IF_EXISTS(pSettings, r_float, section, "pickup_info_dot_size_far", m_fPickupInfoDotSize);
    m_PickupInfoColor = READ_IF_EXISTS(pSettings, r_color, section, "pickup_info_color", color_rgba(221, 221, 221, 255));
    m_PickupInfoTargetColor = READ_IF_EXISTS(pSettings, r_color, section, "pickup_info_target_color", color_rgba(255, 200, 60, 255));
    m_bPickupInfoHighlightTarget = READ_IF_EXISTS(pSettings, r_bool, section, "pickup_info_highlight_target", false);
    m_fPickupInfoFadeMin = READ_IF_EXISTS(pSettings, r_float, section, "pickup_info_fade_min", 1.f);
    m_PickupInfoHoldMs = READ_IF_EXISTS(pSettings, r_u32, section, "pickup_info_hold_ms", 0);

    character_physics_support()->in_Load(section);

    //загрузить параметры эффектора
    //	LoadShootingEffector	("shooting_effector");
    LoadSleepEffector("sleep_effector");

    //загрузить параметры смещения firepoint
    m_vMissileOffset = pSettings->r_fvector3(section, "missile_throw_offset");

    // Weapons				= xr_new<CWeaponList> (this);

    LPCSTR hit_snd_sect = pSettings->r_string(section, "hit_sounds");
    for (int hit_type = 0; hit_type < (int)ALife::eHitTypeMax; ++hit_type)
    {
        LPCSTR hit_name = ALife::g_cafHitType2String((ALife::EHitType)hit_type);
        LPCSTR hit_snds = READ_IF_EXISTS(pSettings, r_string, hit_snd_sect, hit_name, "");
        int cnt = _GetItemCount(hit_snds);
        string128 tmp;
        VERIFY(cnt != 0);
        for (int i = 0; i < cnt; ++i)
        {
            sndHit[hit_type].emplace_back().create(_GetItem(hit_snds, i, tmp), st_Effect, sg_SourceType);
        }
        char buf[256];

        ::Sound->create(sndDie[0], strconcat(sizeof(buf), buf, *cName(), "\\die0"), st_Effect, SOUND_TYPE_MONSTER_DYING);
        ::Sound->create(sndDie[1], strconcat(sizeof(buf), buf, *cName(), "\\die1"), st_Effect, SOUND_TYPE_MONSTER_DYING);
        ::Sound->create(sndDie[2], strconcat(sizeof(buf), buf, *cName(), "\\die2"), st_Effect, SOUND_TYPE_MONSTER_DYING);
        ::Sound->create(sndDie[3], strconcat(sizeof(buf), buf, *cName(), "\\die3"), st_Effect, SOUND_TYPE_MONSTER_DYING);

        m_HeavyBreathSnd.create(pSettings->r_string(section, "heavy_breath_snd"), st_Effect, SOUND_TYPE_MONSTER_INJURING);
        m_BloodSnd.create(pSettings->r_string(section, "heavy_blood_snd"), st_Effect, SOUND_TYPE_MONSTER_INJURING);
    }

    // KRodin: это, мне кажется, лишнее.
    // if( psActorFlags.test(AF_PSP) )
    //	cam_Set(eacLookAt);
    // else
    cam_Set(eacFirstEye);

    // sheduler
    shedule.t_min = READ_IF_EXISTS(pSettings, r_u32, "actor_schedule", "t_min", 1);
    shedule.t_max = READ_IF_EXISTS(pSettings, r_u32, "actor_schedule", "t_max", 1);

    // настройки дисперсии стрельбы
    m_fDispBase = pSettings->r_float(section, "disp_base");
    m_fDispBase = deg2rad(m_fDispBase);

    m_fDispAim = pSettings->r_float(section, "disp_aim");
    m_fDispAim = deg2rad(m_fDispAim);

    m_fDispVelFactor = pSettings->r_float(section, "disp_vel_factor");
    m_fDispAccelFactor = pSettings->r_float(section, "disp_accel_factor");
    m_fDispCrouchFactor = pSettings->r_float(section, "disp_crouch_factor");
    m_fDispCrouchNoAccelFactor = pSettings->r_float(section, "disp_crouch_no_acc_factor");

    LPCSTR default_outfit = READ_IF_EXISTS(pSettings, r_string, section, "default_outfit", 0);
    SetDefaultVisualOutfit(default_outfit);

    //-----------------------------------------
    if (pSettings->line_exist(section, "lookout_angle"))
    {
        m_fLookoutAngle = pSettings->r_float(section, "lookout_angle");
        m_fLookoutAngle = deg2rad(m_fLookoutAngle);
    }
    else
        m_fLookoutAngle = ACTOR_LOOKOUT_ANGLE;

    // Alex ADD: for smooth crouch fix
    CurrentHeight = CameraHeight();

    m_news_to_show = READ_IF_EXISTS(pSettings, r_u32, section, "news_to_show", NEWS_TO_SHOW);
}

void CActor::PHHit(SHit& H) { m_pPhysics_support->in_Hit(H, !g_Alive()); }

struct playing_pred
{
    IC bool operator()(ref_sound& s) { return (NULL != s._feedback()); }
};

void CActor::Hit(SHit* pHDS)
{
    pHDS->aim_bullet = false;

    SHit HDS = *pHDS;
    if (HDS.hit_type < ALife::eHitTypeBurn || HDS.hit_type >= ALife::eHitTypeMax)
    {
        string256 err;
        sprintf_s(err, "Unknown/unregistered hit type [%d]", HDS.hit_type);
        R_ASSERT2(0, err);
    }
#ifdef DEBUG
    if (ph_dbg_draw_mask.test(phDbgCharacterControl))
    {
        DBG_OpenCashedDraw();
        Fvector to;
        to.add(Position(), Fvector().mul(HDS.dir, HDS.phys_impulse()));
        DBG_DrawLine(Position(), to, D3DCOLOR_XRGB(124, 124, 0));
        DBG_ClosedCashedDraw(500);
    }
#endif // DEBUG

    callback(GameObject::entity_alive_before_hit)(&HDS);
    if (HDS.ignore_flag)
        return;

    bool bPlaySound = true;
    if (!g_Alive())
        bPlaySound = false;

    if (HDS.hit_type == ALife::eHitTypeRadiation)
        HDS.power *= m_fDrugRadProtectionCoeff;

    if (HDS.hit_type == ALife::eHitTypeTelepatic)
        HDS.power *= m_fDrugPsyProtectionCoeff;

    if (!sndHit[HDS.hit_type].empty() && (ALife::eHitTypeTelepatic != HDS.hit_type))
    {
        ref_sound& S = sndHit[HDS.hit_type][Random.randI(sndHit[HDS.hit_type].size())];
        bool b_snd_hit_playing = sndHit[HDS.hit_type].end() != std::find_if(sndHit[HDS.hit_type].begin(), sndHit[HDS.hit_type].end(), playing_pred());

        if (ALife::eHitTypeExplosion == HDS.hit_type)
        {
            if (this == Level().CurrentControlEntity())
            {
                S.set_volume(10.0f);
                if (!m_sndShockEffector)
                {
                    m_sndShockEffector = xr_new<SndShockEffector>();
                    m_sndShockEffector->Start(this, float(S.get_length_sec() * 1000.0f), HDS.damage());
                }
            }
            else
                bPlaySound = false;
        }
        if (bPlaySound && !b_snd_hit_playing)
        {
            Fvector point = Position();
            point.y += CameraHeight();
            S.play_at_pos(this, point);
        };
    }

    // slow actor, only when he gets hit
    hit_slowmo = conditions().HitSlowmo(pHDS);

    //---------------------------------------------------------------
    if (Level().CurrentViewEntity() == this && HDS.hit_type == ALife::eHitTypeFireWound)
    {
        CObject* pLastHitter = Level().Objects.net_Find(m_iLastHitterID);
        CObject* pLastHittingWeapon = Level().Objects.net_Find(m_iLastHittingWeaponID);
        HitSector(pLastHitter, pLastHittingWeapon);
    };

    if ((mstate_real & mcSprint) && Level().CurrentControlEntity() == this && conditions().DisableSprint(pHDS))
    {
        bool const is_special_burn_hit_2_self = (pHDS->who == this) && (pHDS->boneID == BI_NONE) && (pHDS->hit_type == ALife::eHitTypeBurn);
        // NLC: a zap without a bone met an insulated suit ( poltergeist_strike.cpp )
        const bool insulated = pHDS->hit_type == ALife::eHitTypeShock && pHDS->boneID == BI_NONE && smart_cast<CPoltergeist*>(pHDS->who);
        if (!is_special_burn_hit_2_self && !insulated)
            mstate_wishful &= ~mcSprint;
    }

    HitMark(HDS.damage(), HDS.dir, HDS.who, HDS.bone(), HDS.p_in_bone_space, HDS.impulse, HDS.hit_type);

    float hit_power = HitArtefactsOnBelt(HDS.damage(), HDS.hit_type);

    if (GodMode())
    {
        // NLC: god mode still records what the hit would have done (docs/damage_model/DESIGN_actor_damage_model.md 16)
        {
            SHit dry = HDS;
            dry.power = hit_power;
            if (dry.hit_type == ALife::eHitTypeWound_2)
                dry.hit_type = ALife::eHitTypeWound;
            float hs = 1.f, ws = 1.f;
            CDamageManager::HitScale(dry.boneID, hs, ws, dry.aim_bullet);
            conditions().nlc_dry_hit(&dry, hs);
        }
        HDS.power = 0.0f;
        //				inherited::Hit(0.f,dir,who,element,position_in_bone_space,impulse, hit_type);
        inherited::Hit(&HDS);
        return;
    }
    else
    {
        // inherited::Hit		(hit_power,dir,who,element,position_in_bone_space, impulse, hit_type);
        HDS.power = hit_power;
        // NLC: the Burner's fire after the first touch hurts, but does not stop him with every tick: he must be able to run out
        if (HDS.hit_type == ALife::eHitTypeBurn && fis_zero(HDS.impulse))
            if (const CCustomZone* zone = smart_cast<CCustomZone*>(Level().Objects.net_Find(HDS.weaponID)))
                m_nlc_fire_tick = zone->nlc_fire_state() >= 0.f;
        inherited::Hit(&HDS);
        m_nlc_fire_tick = false;
    }
}

void CActor::HitMark(float P, Fvector dir, CObject* who, s16 element, Fvector position_in_bone_space, float impulse, ALife::EHitType hit_type)
{
    // hit marker
    if ((hit_type == ALife::eHitTypeFireWound || hit_type == ALife::eHitTypeWound_2) && g_Alive() && Local() && /*(this!=who) && */ (Level().CurrentEntity() == this))
    {
        HUD().Hit(0, P, dir);

        {
            CEffectorCam* ce = Cameras().GetCamEffector((ECamEffectorType)effFireHit);
            if (!ce)
            {
                int id = -1;
                Fvector cam_pos, cam_dir, cam_norm;
                cam_Active()->Get(cam_pos, cam_dir, cam_norm);
                cam_dir.normalize_safe();
                dir.normalize_safe();

                float ang_diff = angle_difference(cam_dir.getH(), dir.getH());
                Fvector cp;
                cp.crossproduct(cam_dir, dir);
                bool bUp = (cp.y > 0.0f);

                Fvector cross;
                cross.crossproduct(cam_dir, dir);
                VERIFY(ang_diff >= 0.0f && ang_diff <= PI);

                float _s1 = PI_DIV_8;
                float _s2 = _s1 + PI_DIV_4;
                float _s3 = _s2 + PI_DIV_4;
                float _s4 = _s3 + PI_DIV_4;

                if (ang_diff <= _s1)
                {
                    id = 2;
                }
                else if (ang_diff > _s1 && ang_diff <= _s2)
                {
                    id = (bUp) ? 5 : 7;
                }
                else if (ang_diff > _s2 && ang_diff <= _s3)
                {
                    id = (bUp) ? 3 : 1;
                }
                else if (ang_diff > _s3 && ang_diff <= _s4)
                {
                    id = (bUp) ? 4 : 6;
                }
                else if (ang_diff > _s4)
                {
                    id = 0;
                }
                else
                {
                    VERIFY(0);
                }

                string64 sect_name;
                sprintf_s(sect_name, "effector_fire_hit_%d", id);
                AddEffector(this, effFireHit, sect_name, P / 100.0f);
            }
        }
    }
}

void CActor::HitSignal(float perc, Fvector& vLocalDir, CObject* who, s16 element)
{
    if (m_nlc_fire_tick) // NLC
        return;
    if (g_Alive())
    {
        // stop-motion. NLC: not while something throws him, the hit that threw him would stop him
        const bool squeeze = nlc_is_squeezed() && smart_cast<CCustomZone*>(who); // the drag of a Greedy goes on
        if (!squeeze && !character_physics_support()->movement()->nlc_launched() &&
            (character_physics_support()->movement()->Environment() == CPHMovementControl::peOnGround ||
             character_physics_support()->movement()->Environment() == CPHMovementControl::peAtWall))
        {
            Fvector zeroV;
            zeroV.set(0, 0, 0);
            character_physics_support()->movement()->SetVelocity(zeroV);
        }

        // check damage bone
        Fvector D;
        XFORM().transform_dir(D, vLocalDir);

        float yaw, pitch;
        D.getHP(yaw, pitch);
        IRenderVisual* pV = Visual();
        IKinematicsAnimated* tpKinematics = smart_cast<IKinematicsAnimated*>(pV);
        IKinematics* pK = smart_cast<IKinematics*>(pV);
        VERIFY(tpKinematics);
#pragma todo("Dima to Dima : forward-back bone impulse direction has been determined incorrectly!")
        MotionID motion_ID =
            m_anims->m_normal.m_damage[iFloor(pK->LL_GetBoneInstance(element).get_param(1) + (angle_difference(r_model_yaw + r_model_yaw_delta, yaw) <= PI_DIV_2 ? 0 : 1))];
        float power_factor = perc / 100.f;
        clamp(power_factor, 0.f, 1.f);
        VERIFY(motion_ID.valid());
        tpKinematics->PlayFX(motion_ID, power_factor);
        callback(GameObject::eHit)(lua_game_object(), perc, vLocalDir, smart_cast<const CGameObject*>(who)->lua_game_object(), element);
    }
}
void start_tutorial(LPCSTR name);

constexpr u32 NLC_DEATH_ICE = 600, NLC_DEATH_FILM = 1200; // ms: the ice closes over his eyes; he falls before the film takes him

bool CActor::nlc_killed_by_ice() const
{
    const CCustomZone* Z = smart_cast<const CCustomZone*>(Level().Objects.net_Find(const_cast<CActor*>(this)->conditions().GetWhoHitLastTimeID()));
    return Z && Z->nlc_is_ice();
}

void CActor::nlc_death_start(CObject* who)
{
    m_nlc_death = {};
    if (const CMincer* W = smart_cast<CMincer*>(who); W && !m_holder && W->nlc_will_tear(ID()))
    {
        m_nlc_death.kind = SNlcDeath::eTorn;
        m_nlc_death.at = Device.dwTimeGlobal;
        m_nlc_death.zone = W->ID();
        nlc_zone_msg("~ [whirl] %s has killed %s", W->cName().c_str(), cName().c_str());
        return;
    }
    CMosquitoBald* Z = smart_cast<CMosquitoBald*>(who);
    if (m_holder || !Z)
        return;
    if (Z->nlc_is_ice() && (m_pPhysics_support->nlc_statue() || (!m_pPhysicsShell && m_pPhysics_support->nlc_statue_wanted())))
        m_nlc_death.kind = SNlcDeath::eIce;
    else if (Z->nlc_eats_here(Position()))
        m_nlc_death.kind = SNlcDeath::eFilm;
    else
        return;
    m_nlc_death.at = Device.dwTimeGlobal;
    m_nlc_death.zone = Z->ID();
    if (m_nlc_death.kind == SNlcDeath::eIce)
    {
        luabind::functor<void> died;
        if (ai().script_engine().functor("sivol_chill.died", died))
            died(float(NLC_DEATH_ICE) * 0.001f);
    }
    nlc_zone_msg("~ [%s] %s has killed %s", m_nlc_death.kind == SNlcDeath::eIce ? "ice" : "feed", Z->cName().c_str(), cName().c_str());
}

// His object stays whatever happens to his body: the whole game holds on to it
void CActor::nlc_death_update()
{
    if (m_nlc_death.kind == SNlcDeath::eUsual || m_nlc_death.kind == SNlcDeath::eTorn)
        return;
    const u32 t = Device.dwTimeGlobal - m_nlc_death.at;
    if (m_nlc_death.kind == SNlcDeath::eIce)
    {
        m_pPhysics_support->nlc_statue_wake();
        if (t < NLC_DEATH_ICE || !Visual())
            return;
        if (!m_nlc_death.begun)
        {
            m_nlc_death.begun = true;
            if (!psActorFlags.test(AF_FIRST_PERSON_DEATH))
                cam_Set(eacFreeLook);
            Visual()->nlc_set_eaten(IRenderVisual::nlcFrosted);
            m_nlc_vapour = CParticlesObject::Create("nlc\\ice_vapour", FALSE);
        }
        Fmatrix M;
        M.identity();
        XFORM().transform_tiny(M.c, Visual()->getVisData().sphere.P);
        m_nlc_vapour->UpdateParent(M, {});
        if (!m_nlc_vapour->IsPlaying())
            m_nlc_vapour->Play(false);
        return;
    }
    if (!m_nlc_death.begun && t >= NLC_DEATH_FILM && Visual() && m_pPhysicsShell)
    {
        m_nlc_death.begun = true;
        CMosquitoBald* Z = smart_cast<CMosquitoBald*>(Level().Objects.net_Find(m_nlc_death.zone));
        m_nlc_eaten = xr_new<CNlcEatenBody>(*this, READ_IF_EXISTS(pSettings, r_string, cNameSect(), "nlc_eaten_skeleton", ""), Z ? Z->nlc_eats_player() : 7.f,
                                            !!READ_IF_EXISTS(pSettings, r_bool, cNameSect(), "nlc_eaten_pose", false));
        if (Z)
            Z->nlc_feed_show(m_nlc_eaten->ground());
    }
    if (m_nlc_eaten && m_nlc_eaten->at() < 1.f)
        m_nlc_eaten->step(Device.fTimeDelta);
}

void CActor::nlc_death_clear()
{
    xr_delete(m_nlc_eaten);
    CParticlesObject::Destroy(m_nlc_vapour);
    if (m_nlc_death.kind == SNlcDeath::eIce && m_nlc_death.begun && Visual())
        Visual()->nlc_set_eaten(IRenderVisual::nlcWhole);
    m_nlc_death = {};
}

void CActor::nlc_eaten(float& share, float& ground)
{
    if (m_nlc_eaten)
        m_nlc_eaten->share(share, ground);
    else if (m_nlc_death.kind == SNlcDeath::eIce && m_nlc_death.begun && Visual()) // as CCustomMonster::nlc_eaten: frozen through
    {
        share = floorf(std::clamp(Visual()->getVisData().box.y2, 0.25f, 2.5f) * 100.f) + 0.99f;
        ground = Position().y;
    }
    else if (m_nlc_rime != 0.f) // his hands: they have no feet to start from ( nlc_frosted_deffer.h )
    {
        share = (100.f + _abs(m_nlc_rime) * 0.99f) * (m_nlc_rime < 0.f ? -1.f : 1.f);
        ground = 10000.f;
    }
    else if (m_nlc_soot > 0.f) // only his hands have the shaders for it ( player_hud::nlc_rime_update )
    {
        share = floorf(m_nlc_soot * 100.f) + m_nlc_soot_heat * 0.99f;
        ground = 20000.f;
    }
}

bool CActor::nlc_eat_bones(CPhysicsShellHolder& bones, SNlcCrumble& c) { return m_nlc_eaten && m_nlc_eaten->take(bones, c); }

void CActor::Die(CObject* who)
{
    inherited::Die(who);
    nlc_death_start(who); // NLC

    {
        xr_vector<CInventorySlot>::iterator I = inventory().m_slots.begin();
        xr_vector<CInventorySlot>::iterator E = inventory().m_slots.end();

        for (u32 slot_idx = 0; I != E; ++I, ++slot_idx)
        {
            if (slot_idx == inventory().GetActiveSlot())
            {
                if ((*I).m_pIItem)
                {
                    (*I).m_pIItem->SetDropManual(TRUE);
                }
                continue;
            }
            else
            {
                CCustomOutfit* pOutfit = smart_cast<CCustomOutfit*>((*I).m_pIItem);
                if (pOutfit)
                    continue;
            };
            if ((*I).m_pIItem)
                inventory().Ruck((*I).m_pIItem);
        };

        ///!!! чистка пояса
        TIItemContainer& l_blist = inventory().m_belt;
        while (!l_blist.empty())
            inventory().Ruck(l_blist.front());
    }

    if (!psActorFlags.test(AF_FIRST_PERSON_DEATH) && m_nlc_death.kind != SNlcDeath::eIce) // NLC: the ice closes over his eyes first
    {
        cam_Set(eacFreeLook);
    }
    mstate_wishful &= ~mcAnyMove;
    mstate_real &= ~mcAnyMove;

    if (m_nlc_death.kind != SNlcDeath::eIce) // NLC: frozen through, not a sound
        ::Sound->play_at_pos(sndDie[Random.randI(SND_DIE_COUNT)], this, Position());

    m_HeavyBreathSnd.stop();
    m_BloodSnd.stop();

    start_tutorial(m_nlc_death.kind == SNlcDeath::eUsual ? "game_over" : m_nlc_death.kind == SNlcDeath::eFilm ? "game_over_film" : "game_over_slow"); // NLC: the window waits until there was something to see
    xr_delete(m_sndShockEffector);
}

void CActor::SwitchOutBorder(bool new_border_state)
{
    if (new_border_state)
    {
        callback(GameObject::eExitLevelBorder)(lua_game_object());
    }
    else
    {
        //.		Msg("enter level border");
        callback(GameObject::eEnterLevelBorder)(lua_game_object());
    }
    m_bOutBorder = new_border_state;
}

void CActor::g_Physics(Fvector& _accel, float jump, float dt)
{
    // Correct accel
    Fvector accel;
    accel.set(_accel);
    hit_slowmo -= dt;
    if (hit_slowmo < 0)
        hit_slowmo = 0.f;

    accel.mul(1.f - hit_slowmo);

    if (g_Alive())
    {
        if (mstate_real & mcClimb && !cameras[eacFirstEye]->bClampYaw)
            accel.set(0.f, 0.f, 0.f);
        character_physics_support()->movement()->Calculate(accel, cameras[cam_active]->vDirection, 0, jump, dt, false);
        bool new_border_state = character_physics_support()->movement()->isOutBorder();
        if (m_bOutBorder != new_border_state && Level().CurrentControlEntity() == this)
        {
            SwitchOutBorder(new_border_state);
        }
        character_physics_support()->movement()->GetPosition(Position());
        character_physics_support()->movement()->bSleep = false;
    }

    if (Local() && g_Alive())
    {
        if (character_physics_support()->movement()->gcontact_Was)
            Cameras().AddCamEffector(xr_new<CEffectorFall>(character_physics_support()->movement()->gcontact_Power));
        if (!fis_zero(character_physics_support()->movement()->gcontact_HealthLost))
        {
            ICollisionDamageInfo* di = character_physics_support()->movement()->CollisionDamageInfo();
            bool b_hit_initiated = di->GetAndResetInitiated();
            Fvector hdir;
            di->HitDir(hdir);
            SetHitInfo(this, NULL, 0, Fvector().set(0, 0, 0), hdir);
            //				Hit
            //(m_PhysicMovementControl->gcontact_HealthLost,hdir,di->DamageInitiator(),m_PhysicMovementControl->ContactBone(),di->HitPos(),0.f,ALife::eHitTypeStrike);//s16(6 +
            //2*::Random.randI(0,2))
            if (Level().CurrentControlEntity() == this)
            {
                SHit HDS = SHit(character_physics_support()->movement()->gcontact_HealthLost, hdir, di->DamageInitiator(), character_physics_support()->movement()->ContactBone(),
                                di->HitPos(), 0.f, di->HitType(), 0.0f, b_hit_initiated);
                //				Hit(&HDS);

                NET_Packet l_P;
                HDS.GenHeader(GE_HIT, ID());
                HDS.whoID = di->DamageInitiator()->ID();
                HDS.weaponID = di->DamageInitiator()->ID();
                HDS.Write_Packet(l_P);
                if (HDS.hit_type == ALife::eHitTypeStrike)
                    m_nlc_fall_hit_ms = Device.dwTimeGlobal; // NLC: this strike makes no wound (ActorCondition.cpp)

                u_EventSend(l_P);
            }
        }
    }
}
float g_fov = 67.5f; // 75.0f - SWM

float CActor::currentFOV()
{
    const auto pWeapon = smart_cast<CWeapon*>(inventory().ActiveItem());

    if (eacFirstEye == cam_active && pWeapon && pWeapon->IsZoomed() && (!pWeapon->UseScopeTexture() || (!pWeapon->IsRotatingToZoom() && pWeapon->UseScopeTexture())))
        if (Core.Features.test(xrCore::Feature::ogse_wpn_zoom_system))
            return atanf(tanf(g_fov * (0.5f * PI / 180.f)) / pWeapon->GetZoomFactor()) / (0.5f * PI / 180.f);
        else
            return pWeapon->GetZoomFactor() * 0.75f;
    else
        return g_fov;
}

bool Is3dssZoomed{};
static bool s_was_3dss_zoomed{}; // NLC: lens open edge
static bool s_lens_exit{}; // NLC: lens image held over the ADS lowering (close blink played)
static bool s_lens_ppe_pending{}; // NLC: entry blink waits for the end of the fade-in

void CActor::UpdateCL()
{
    nlc_slot_hold_update(); // NLC (LOOT_INTERACTION_DESIGN 21)
    nlc_slow_fall_update(); // NLC
    nlc_film_update();
    if (Device.dwTimeGlobal < m_nlc_numb_end)
        nlc_film_slow(0.75f);
    nlc_film_slow_update();
    if (m_feel_touch_characters > 0)
    {
        for (xr_vector<CObject*>::iterator it = feel_touch.begin(); it != feel_touch.end(); it++)
        {
            CPhysicsShellHolder* sh = smart_cast<CPhysicsShellHolder*>(*it);
            if (sh && sh->character_physics_support())
            {
                sh->character_physics_support()->movement()->UpdateObjectBox(character_physics_support()->movement()->PHCharacter());
            }
        }
    }

    m_snd_noise -= 0.3f * Device.fTimeDelta;

    VERIFY2(_valid(renderable.xform), *cName());
    inherited::UpdateCL();
    VERIFY2(_valid(renderable.xform), *cName());
    m_pPhysics_support->in_UpdateCL();
    VERIFY2(_valid(renderable.xform), *cName());

    Visual()->dcast_PKinematics()->CalculateBones(TRUE);

    if (g_Alive())
        PickupModeUpdate();

    PickupModeUpdate_COD();

    if (Level().CurrentEntity() && this->ID() == Level().CurrentEntity()->ID())
    {
        psHUD_Flags.set(HUD_CROSSHAIR_RT2, true);
        psHUD_Flags.set(HUD_DRAW_RT, true);
    }

    s_was_3dss_zoomed = Is3dssZoomed;
    Is3dssZoomed = false;
    m_bZoomAimingMode = false;

    if (CWeapon* pWeapon = smart_cast<CWeapon*>(inventory().ActiveItem()))
    {
        if (pWeapon->IsZoomed())
        {
            float full_fire_disp = pWeapon->GetFireDispersion(true);

            CEffectorZoomInertion* S = smart_cast<CEffectorZoomInertion*>(Cameras().GetCamEffector(eCEZoom));
            if (S)
                S->SetParams(full_fire_disp);

            m_bZoomAimingMode = true;

            // NLC: the lens image takes over from the glass halfway through the raise (g_3dss_lens_open); the lens
            // shader already fades the image, reticle and exit pupil in with the raise, so there is no pop at the end.
            extern float g_3dss_lens_open;
            Is3dssZoomed = pWeapon->GetZRotatingFactor() >= g_3dss_lens_open && pWeapon->Is3dssEnabled();
            if (Is3dssZoomed && !s_was_3dss_zoomed)
                s_lens_ppe_pending = true; // NLC: lens-only PPE (deimos-style blink) once the lens image is up
            s_lens_exit = false;
        }
        else if (s_was_3dss_zoomed)
        {
            // NLC (pass 4/5): on ADS release keep the lens image while the lowering raise is above g_3dss_lens_close;
            // it unzooms (g_3dss_lens_exit_unzoom) and/or darkens (g_3dss_lens_exit_dark) on the way, optional blink.
            extern float g_3dss_lens_close;
            Is3dssZoomed = pWeapon->GetZRotatingFactor() >= g_3dss_lens_close && pWeapon->Is3dssEnabled();
            if (Is3dssZoomed && !s_lens_exit)
                nlc_gunplay::on_lens_close();
            s_lens_exit = Is3dssZoomed;
            s_lens_ppe_pending = false;
        }

        if (Level().CurrentEntity() && this->ID() == Level().CurrentEntity()->ID())
        {
            float fire_disp_full = pWeapon->GetFireDispersion(true);

            HUD().SetCrosshairDisp(fire_disp_full, 0.02f);

            HUD().ShowCrosshair(!psHUD_Flags.test(HUD_CROSSHAIR_BUILD) && pWeapon->use_crosshair());

            psHUD_Flags.set(HUD_CROSSHAIR_RT2, pWeapon->show_crosshair());
            psHUD_Flags.set(HUD_DRAW_RT, pWeapon->show_indicators());

            // Обновляем информацию об оружии в шейдерах
#pragma todo("Simp: подумать над тем что передавать в y и w")
            shader_exports.set_hud_params(Fvector4{pWeapon->GetZRotatingFactor(), pWeapon->CurrentZoomFactor(), pWeapon->GetLastHudFov(), pWeapon->CurrentZoomFactor()});

            // NLC: lens magnification for 3dss_reticle.ps and the render LOD bias (docs/SCOPE_PIP_DESIGN.md):
            // x lens magnification, y zoom part, z 1 while the lens mode is active, w LOD distance factor.
            extern float g_3dss_lens_lod;
            static const shared_str lens_key{"s3ds_param_5"};
            pWeapon->UpdateLensSmoothing(Device.fTimeDelta);
            {
                // NLC (pass 5, docs/SCOPE_PIP_DESIGN.md 17): entry = lens brightness black -> image over g_3dss_lens_fade_in
                // of the raise after the switch, then the blink; exit = from the release down to g_3dss_lens_close the
                // held magnification eases to 1x (g_3dss_lens_exit_unzoom) and the image darkens (g_3dss_lens_exit_dark).
                extern float g_3dss_lens_open, g_3dss_lens_close, g_3dss_lens_fade_in, g_3dss_lens_exit_unzoom, g_3dss_lens_exit_dark;
                const float rf = pWeapon->GetZRotatingFactor();
                float fade = 1.f, exit_k = 1.f; // exit_k: 1 at the release .. 0 at the hand-back to the glass
                if (s_lens_exit)
                {
                    exit_k = 1.f - g_3dss_lens_close < EPS ? 0.f : clampr((rf - g_3dss_lens_close) / (1.f - g_3dss_lens_close), 0.f, 1.f);
                    exit_k = exit_k * exit_k * (3.f - 2.f * exit_k);
                    fade = 1.f - g_3dss_lens_exit_dark * (1.f - exit_k);
                }
                else if (Is3dssZoomed && g_3dss_lens_fade_in > EPS && g_3dss_lens_open < 1.f - EPS)
                {
                    // pass 6: fade_in is the share of the raise left after the switch, so the ramp always completes
                    fade = clampr((rf - g_3dss_lens_open) / (g_3dss_lens_fade_in * (1.f - g_3dss_lens_open)), 0.f, 1.f);
                    fade = fade * fade * (3.f - 2.f * fade);
                }
                if (s_lens_ppe_pending && fade > 0.999f)
                {
                    s_lens_ppe_pending = false;
                    nlc_gunplay::on_lens_open();
                }

                // Over the exit the lens keeps its last magnification (the weapon drops it at the release, which was
                // the exit pop). While it unzooms, the crop drops to 1 once (one DLSS history reset) so the shrinking
                // magnification never needs more of the frame than the scope target holds.
                static float s_exit_crop{1.f};
                static Fvector4 s_exit_lens{1.f, 0.f, 0.f, 1.f};
                const bool lens_in_hands = pWeapon->LensModeActive();
                float crop = pWeapon->IsZoomed() && lens_in_hands ? pWeapon->LensCropMag() : 1.f;
                if (s_lens_exit)
                    crop = g_3dss_lens_exit_unzoom > EPS ? 1.f : s_exit_crop;
                else
                    s_exit_crop = crop;
                shader_exports.set_custom_params("s3ds_param_6", Fvector4{crop, fade, lens_in_hands ? 1.f : 0.f, 0.f});
                nlc_gunplay::lens_ppe_update();

                Fvector4 lens_now{1.f, 0.f, 0.f, 1.f}; // NLC: the s3ds_param_5 pushed this frame ( true PiP request below )
                if (s_lens_exit)
                {
                    Fvector4 l = s_exit_lens;
                    const float keep = 1.f - g_3dss_lens_exit_unzoom * (1.f - exit_k);
                    l.x = 1.f + (s_exit_lens.x - 1.f) * keep;
                    l.w = 1.f + (s_exit_lens.w - 1.f) * keep;
                    shader_exports.set_custom_params(lens_key.c_str(), l);
                    lens_now = l;
                }
                else if (pWeapon->IsZoomed() && lens_in_hands)
                {
                    const float lod_k = Is3dssZoomed ? powf(_max(pWeapon->LensMag(), 1.f), g_3dss_lens_lod) : 1.f;
                    s_exit_lens.set(pWeapon->LensMag(), pWeapon->LensZoomPart(), 1.f, lod_k);
                    shader_exports.set_custom_params(lens_key.c_str(), s_exit_lens);
                    lens_now = s_exit_lens;
                }
                else
                {
                    s_exit_lens.set(1.f, 0.f, 0.f, 1.f);
                    shader_exports.set_custom_params(lens_key.c_str(), s_exit_lens);
                }

                // NLC: true PiP ( docs/SCOPE_TRUE_PIP_DESIGN.md ): the renderer draws the scope view while the lens image is up,
                // at the magnification 3dss_reticle.ps shows ( lerp(1, s3ds_param_5.x, raise) ).
                auto& pip = Device.m_ScopePip;
                pip.frame = Device.dwFrame;
                pip.active = Is3dssZoomed && lens_now.z > 0.5f;
                pip.mag = 1.f + (_max(lens_now.x, 1.f) - 1.f) * clampr(rf, 0.f, 1.f);
                pip.raise = rf;
            }
        }
    }
    else
    {
        if (Level().CurrentEntity() && this->ID() == Level().CurrentEntity()->ID())
        {
            HUD().SetCrosshairDisp(0.f);
            HUD().ShowCrosshair(false);

            // Очищаем информацию об оружии в шейдерах
            shader_exports.set_hud_params({});
            shader_exports.set_custom_params("s3ds_param_5", Fvector4{1.f, 0.f, 0.f, 1.f}); // NLC: lens mode off
            shader_exports.set_custom_params("s3ds_param_6", Fvector4{1.f, 1.f, 0.f, 0.f});
            Device.m_ScopePip.frame = Device.dwFrame; // NLC: no true PiP view
            Device.m_ScopePip.active = false;
        }
    }

    UpdateDefferedMessages();
    nlc_death_update(); // NLC

    // NLC gait clock (docs/GAIT_CLOCK_DESIGN.md): before the step manager, which yields its steps to the clock
    if (g_Alive())
        nlc_gait_update(this, Device.fTimeDelta);
    else
        nlc_gait_reset();

    if (g_Alive())
        CStepManager::update();

    spatial.type |= STYPE_REACTTOSOUND;

    if (m_sndShockEffector)
    {
        if (this == Level().CurrentViewEntity())
        {
            m_sndShockEffector->Update();

            if (!m_sndShockEffector->InWork() || !g_Alive())
                xr_delete(m_sndShockEffector);
        }
        else
            xr_delete(m_sndShockEffector);
    }

    Fmatrix trans;
    if (cam_Active() == cam_FirstEye())
    {
        Cameras().hud_camera_Matrix(trans);
    }
    else
    {
        Cameras().camera_Matrix(trans);
    }

    if (IsFocused())
    {
        trans.c.sub(Device.vCameraPosition);
        g_player_hud->update(trans);
    }

    {
        float outfit_cond{-1.f}, wpn_cond{-1.f};
        if (auto outfit = inventory().ItemFromSlot(OUTFIT_SLOT))
            outfit_cond = m_sh_mask_condition < 0.f ? outfit->GetCondition() : m_sh_mask_condition;
        if (auto wpn = inventory().ActiveItem())
            wpn_cond = wpn->GetCondition();
        // NLC: display health (the head / torso when lower than the total)
        shader_exports.set_actor_params(Fvector{conditions().body().DisplayHealth(conditions().GetHealth()), outfit_cond, wpn_cond});
    }

    // Обновление позиции актора для коллизии с травой/кустами
    // Не знаю что лучше использовать - позицию камеры или актора. Вроде для травы с позицией актора получше выглядит. Для кустов - не понятно, что лучше.
    g_pGamePersistent->GrassBendersSetActor(ps_ssfx_grass_interactive.x > 0.f ? &Position() : nullptr);

    if (m_pending_car)
    {
        if (m_pending_car_frames-- < 0)
        {
            attach_Vehicle(m_pending_car);
            m_pending_car = {};
        }
    }
}

constexpr u32 TASKS_UPDATE_TIME = 1u;

float NET_Jump = 0;

void CActor::shedule_Update(u32 DT)
{
    setSVU(TRUE);

    BOOL bHudView = HUDview();
    if (bHudView)
    {
        CInventoryItem* pInvItem = inventory().ActiveItem();
        if (pInvItem)
        {
            CHudItem* pHudItem = smart_cast<CHudItem*>(pInvItem);
            if (pHudItem)
            {
                if (pHudItem->IsHidden())
                {
                    g_player_hud->detach_item(pHudItem);
                }
                else
                {
                    g_player_hud->attach_item(pHudItem);
                }
            }
        }
        else
        {
            g_player_hud->detach_item_idx(0);
            // Msg("---No active item in inventory(), item 0 detached.");
        }
    }
    else
    {
        g_player_hud->detach_all_items();
        // Msg("---No hud view found, all items detached.");
    }

    //обновление инвентаря
    if (!updated)
        inventory().RestoreBeltOrder();
    UpdateInventoryOwner(DT);

    static u32 tasks_update_time = 0;
    if (tasks_update_time > TASKS_UPDATE_TIME)
    {
        tasks_update_time = 0;
        GameTaskManager().UpdateTasks();
    }
    else
    {
        tasks_update_time += DT;
    }

    if (/* m_holder || */ !getEnabled() || !Ready())
    {
        m_sDefaultObjAction = nullptr;
        inherited::shedule_Update(DT);

        /*		if (OnServer())
                {
                    Check_Weapon_ShowHideState();
                };
        */
        return;
    }

    if (m_holder)
        m_holder->UpdateEx(currentFOV());

    Device.Statistic->cam_Update.Begin();
    cam_Update(float(Device.dwTimeDelta) / 1000.0f, currentFOV());
    Device.Statistic->cam_Update.End();

    Device.OnCameraUpdated(true);

    //
    clamp(DT, 0u, 100u);
    float dt = float(DT) / 1000.f;

    // Check controls, create accel, prelimitary setup "mstate_real"

    //----------- for E3 -----------------------------
    //	if (Local() && (OnClient() || Level().CurrentEntity()==this))
    if (Level().CurrentControlEntity() == this && !m_holder)
    //------------------------------------------------
    {
        CCF_Skeleton* skeleton = smart_cast<CCF_Skeleton*>(CFORM());
        skeleton->Calculate();

        g_cl_CheckControls(mstate_wishful, NET_SavedAccel, NET_Jump, dt);

        g_cl_Orientate(mstate_real, dt);
        g_Orientate(mstate_real, dt);

        g_Physics(NET_SavedAccel, NET_Jump, dt);

        g_cl_ValidateMState(dt, mstate_wishful);
        g_SetAnimation(mstate_real);

        // Check for game-contacts
        Fvector C;
        float R;
        // m_PhysicMovementControl->GetBoundingSphere	(C,R);

        Center(C);
        R = Radius();
        feel_touch_update(C, R);

        // Dropping
        if (b_DropActivated)
        {
            f_DropPower += dt * 0.1f;
            clamp(f_DropPower, 0.f, 1.f);
        }
        else
        {
            f_DropPower = 0.f;
        }

        {
            //-----------------------------------------------------
            extern int g_iCrouchState;
            extern bool g_bAutoClearFWD;
            if (g_iCrouchState < 2)
                mstate_wishful &= ~mcAccel;
            mstate_wishful &= ~mcLStrafe;
            mstate_wishful &= ~mcRStrafe;
            mstate_wishful &= ~mcLLookout;
            mstate_wishful &= ~mcRLookout;
            if (g_bAutoClearFWD)
                mstate_wishful &= ~mcFwd;
            mstate_wishful &= ~mcBack;
            if (!g_iCrouchState)
                mstate_wishful &= ~mcCrouch;
            //-----------------------------------------------------
        }
    }
    else if (!m_holder)
    {
        //Этот код не должен быть взван
        R_ASSERT(0);
    }

    if (this == Level().CurrentViewEntity() && !m_holder)
    {
        UpdateMotionIcon(mstate_real);
    };

    NET_Jump = 0;

    inherited::shedule_Update(DT);

    //эффектор включаемый при ходьбе
    if (!m_holder)
    {
        if (!pCamBobbing)
        {
            pCamBobbing = xr_new<CEffectorBobbing>();
            Cameras().AddCamEffector(pCamBobbing);
        }
        pCamBobbing->SetState(mstate_real, conditions().IsLimping(), IsZoomAimingMode());
    }

    //звук тяжелого дыхания при уталости и хромании
    if (this == Level().CurrentControlEntity())
    {
        if (conditions().IsLimping() && g_Alive())
        {
            if (!m_HeavyBreathSnd._feedback())
            {
                m_HeavyBreathSnd.play_at_pos(this, Fvector().set(0, ACTOR_HEIGHT, 0), sm_Looped | sm_2D);
            }
            else
            {
                m_HeavyBreathSnd.set_position(Fvector().set(0, ACTOR_HEIGHT, 0));
            }
        }
        else if (m_HeavyBreathSnd._feedback())
        {
            m_HeavyBreathSnd.stop();
        }

        float bs = conditions().BleedingSpeed();
        if (bs > 0.6f)
        {
            Fvector snd_pos;
            snd_pos.set(0, ACTOR_HEIGHT, 0);
            if (!m_BloodSnd._feedback())
                m_BloodSnd.play_at_pos(this, snd_pos, sm_Looped | sm_2D);
            else
                m_BloodSnd.set_position(snd_pos);

            float v = bs + 0.25f;

            m_BloodSnd.set_volume(v);
        }
        else
        {
            if (m_BloodSnd._feedback())
                m_BloodSnd.stop();
        }

        if (!g_Alive() && m_BloodSnd._feedback())
            m_BloodSnd.stop();
    }

    //если в режиме HUD, то сама модель актера не рисуется
    const bool hud_view = m_holder ? m_holder->HUDView() : cam_active == eacFirstEye;
    setVisible(!character_physics_support()->IsRemoved() && !hud_view);

    //что актер видит перед собой
    collide::rq_result& RQ = HUD().GetUseRayQuery(); // NLC: camera ray, see CHUDTarget::CursorOnFrame
    auto active_hud = smart_cast<CHudItem*>(inventory().ActiveItem());
    const bool can_use = !active_hud || active_hud->GetState() == CHudItem::eIdle || !Core.Features.test(xrCore::Feature::busy_actor_restrictions);

    const auto eaten = RQ.O ? smart_cast<CCustomMonster*>(RQ.O) : nullptr; // NLC: hardly anything left to search, a stalker's things come out by themselves
    if (can_use && !input_external_handler_installed() && !m_holder && RQ.O && RQ.O->getVisible() && RQ.range < inventory().GetTakeDist() &&
        !(eaten && (eaten->nlc_flesh_gone() > 0.35f || (eaten->nlc_eat_at() >= 0.f && eaten->cast_stalker()))))
    {
        CGameObject* look_obj = smart_cast<CGameObject*>(RQ.O);
        if (m_pObjectWeLookingAt != look_obj)
            callback(GameObject::eSawObject)(look_obj->lua_game_object(), lua_game_object());
        m_pObjectWeLookingAt = look_obj;
        m_pUsableObject = smart_cast<CUsableScriptObject*>(RQ.O);
        m_pInvBoxWeLookingAt = smart_cast<IInventoryBox*>(RQ.O);
        inventory().m_pTarget = smart_cast<PIItem>(RQ.O);
        m_pPersonWeLookingAt = smart_cast<CInventoryOwner*>(RQ.O);
        m_pVehicleWeLookingAt = smart_cast<CHolderCustom*>(RQ.O);
        auto pEntityAlive = smart_cast<CEntityAlive*>(RQ.O);
        auto ph_shell_holder = smart_cast<CPhysicsShellHolder*>(RQ.O);

        bool b_allow_drag = ph_shell_holder && ph_shell_holder->ActorCanCapture();

        if (HUD().GetUI()->MainInputReceiver() || m_holder || character_physics_support()->movement()->PHCapture())
        {
            m_sDefaultObjAction = nullptr;
        }
        else if (m_pUsableObject && m_pUsableObject->tip_text())
        {
            m_sDefaultObjAction = CStringTable().translate(m_pUsableObject->tip_text()).c_str();
        }
        else if (pEntityAlive)
        {
            if (m_pPersonWeLookingAt && pEntityAlive->g_Alive())
            {
                m_sDefaultObjAction = m_sCharacterUseAction;
            }
            else if (!pEntityAlive->g_Alive())
            {
                if (b_allow_drag)
                    m_sDefaultObjAction = m_sDeadCharacterUseOrDragAction;
                else
                    m_sDefaultObjAction = m_sDeadCharacterUseAction;
            }
        }
        else if (m_pVehicleWeLookingAt)
        {
            m_sDefaultObjAction = m_sCarCharacterUseAction;
        }
        else if (inventory().m_pTarget && inventory().m_pTarget->CanTake())
        {
            if (b_allow_drag)
                m_sDefaultObjAction = m_sInventoryItemUseOrDragAction;
            else
                m_sDefaultObjAction = m_sInventoryItemUseAction;
        }
        else if (b_allow_drag)
        {
            m_sDefaultObjAction = m_sGameObjectDragAction;
        }
        else
        {
            m_sDefaultObjAction = nullptr;
        }
    }
    else
    {
        inventory().m_pTarget = NULL;
        m_pPersonWeLookingAt = NULL;
        m_sDefaultObjAction = nullptr;
        m_pUsableObject = NULL;
        m_pObjectWeLookingAt = NULL;
        m_pVehicleWeLookingAt = NULL;
        m_pInvBoxWeLookingAt = NULL;
    }

    //	UpdateSleep									();

    //для свойст артефактов, находящихся на поясе
    UpdateArtefactsOnBelt();
    if (!m_holder)
        m_pPhysics_support->in_shedule_Update(DT);

    updated = true;
};

//#include "debug_renderer.h"
void CActor::renderable_Render(u32 context_id, IRenderable* root)
{
    // NLC (LOOT_INTERACTION_DESIGN 18): in first person this model is drawn only for its shadow; bpui_body 1 restores the skip
    if (fl_hook::bp_ui && fl_hook::bp_ui_hide_body && cam_active == eacFirstEye)
    {
        ++fl_hook::skip_body_n;
        return;
    }
    if (m_nlc_eaten) // NLC: the film has him
    {
        m_nlc_eaten->render(context_id, root);
        return;
    }

//    if (!psAI_Flags.test(aiStalker))
    {
        inherited::renderable_Render(context_id, root);

        if (!m_holder && !character_physics_support()->IsRemoved())
        {
            CInventoryOwner::renderable_Render(context_id, root);
        }
    }
}

BOOL CActor::renderable_ShadowReceive()
{
    if (m_holder || character_physics_support()->IsRemoved())
        return FALSE;

    return TRUE;
}

void CActor::g_PerformDrop()
{
    b_DropActivated = FALSE;

    PIItem pItem = inventory().ActiveItem();
    if (!pItem || pItem->IsQuestItem())
        return;

    u32 s = inventory().GetActiveSlot();
    if (inventory().m_slots[s].m_bPersistent)
        return;

    pItem->SetDropManual(TRUE);
}

#ifdef DEBUG
extern BOOL g_ShowAnimationInfo;
#endif // DEBUG
// HUD
void CActor::OnHUDDraw(CCustomHUD* hud, u32 context_id, IRenderable* root)
{
    fl_hook::hudrc_apply();
    if (fl_hook::bp_ui && fl_hook::bp_ui_hide_hands) // NLC (18): hands stay drawn with the backpack by default (bpui_hands)
    {
        ++fl_hook::skip_hands_n;
        g_player_hud->render_script_item_only(context_id, root);
    }
    else
        g_player_hud->render_hud(context_id, root);
    fl_hook::hudrc_restore();

#if 0 // ndef NDEBUG
	if (Level().CurrentControlEntity() == this && g_ShowAnimationInfo)
	{
		string128 buf;
		HUD().Font().pFontStat->SetColor	(0xffffffff);
		HUD().Font().pFontStat->OutSet		(170,530);
		HUD().Font().pFontStat->OutNext	("Position:      [%3.2f, %3.2f, %3.2f]",VPUSH(Position()));
		HUD().Font().pFontStat->OutNext	("Velocity:      [%3.2f, %3.2f, %3.2f]",VPUSH(m_PhysicMovementControl->GetVelocity()));
		HUD().Font().pFontStat->OutNext	("Vel Magnitude: [%3.2f]",m_PhysicMovementControl->GetVelocityMagnitude());
		HUD().Font().pFontStat->OutNext	("Vel Actual:    [%3.2f]",m_PhysicMovementControl->GetVelocityActual());
		switch (m_PhysicMovementControl->Environment())
		{
		case CPHMovementControl::peOnGround:	strcpy(buf,"ground");			break;
		case CPHMovementControl::peInAir:		strcpy(buf,"air");				break;
		case CPHMovementControl::peAtWall:		strcpy(buf,"wall");				break;
		}
		HUD().Font().pFontStat->OutNext	(buf);

		if (IReceived != 0)
		{
			float Size = 0;
			Size = HUD().Font().pFontStat->GetSize();
			HUD().Font().pFontStat->SetSize(Size*2);
			HUD().Font().pFontStat->SetColor	(0xffff0000);
			HUD().Font().pFontStat->OutNext ("Input :		[%3.2f]", ICoincidenced/IReceived * 100.0f);
			HUD().Font().pFontStat->SetSize(Size);
		};
	};
#endif
}

void CActor::SetPhPosition(const Fmatrix& transform)
{
    if (!m_pPhysicsShell)
    {
        character_physics_support()->movement()->SetPosition(transform.c);
    }
    // else m_phSkeleton->S
}

void CActor::ForceTransform(const Fmatrix& m)
{
    if (!g_Alive())
        return;
    XFORM().set(m);

    if (character_physics_support()->movement()->CharacterExist())
        character_physics_support()->movement()->EnableCharacter();

    character_physics_support()->set_movement_position(m.c);
    character_physics_support()->movement()->SetVelocity(0, 0, 0);
}

void CActor::ForceTransformAndDirection(const Fmatrix& m)
{
    Fvector xyz;
    m.getHPB(xyz);

    ForceTransform(m);
    cam_Active()->Set(-xyz.x, -xyz.y, -xyz.z);
}

float CActor::Radius() const
{
    float R = inherited::Radius();
    CWeapon* W = smart_cast<CWeapon*>(inventory().ActiveItem());
    if (W)
        R += W->Radius();
    return R;
}

bool CActor::use_bolts() const { return CInventoryOwner::use_bolts(); };

void CActor::OnItemTake(CInventoryItem* inventory_item)
{
    CInventoryOwner::OnItemTake(inventory_item);
}

void CActor::OnItemDrop(CInventoryItem* inventory_item)
{
    CInventoryOwner::OnItemDrop(inventory_item);

    if (inventory_item->m_eItemPlace == eItemPlaceBelt)
        UpdateArtefactPanel();
}

void CActor::OnItemDropUpdate()
{
    CInventoryOwner::OnItemDropUpdate();

    TIItemContainer::iterator I = inventory().m_all.begin();
    TIItemContainer::iterator E = inventory().m_all.end();

    for (; I != E; ++I)
        if (!(*I)->IsInvalid() && !attached(*I))
            attach(*I);
}

void CActor::OnItemRuck(CInventoryItem* inventory_item, EItemPlace previous_place)
{
    CInventoryOwner::OnItemRuck(inventory_item, previous_place);

    if (previous_place == eItemPlaceBelt)
        UpdateArtefactPanel();
}
void CActor::OnItemBelt(CInventoryItem* inventory_item, EItemPlace previous_place)
{
    CInventoryOwner::OnItemBelt(inventory_item, previous_place);

    UpdateArtefactPanel();
}

void CActor::OnItemSlot(CInventoryItem* inventory_item, EItemPlace previous_place)
{
    CInventoryOwner::OnItemSlot(inventory_item, previous_place);

    if (previous_place == eItemPlaceBelt)
        UpdateArtefactPanel();
}

void CActor::UpdateArtefactPanel()
{
    if (auto* art_pan = HUD().GetUI()->UIMainIngameWnd->m_artefactPanel)
        art_pan->InitIcons(inventory().m_belt);
}

void CActor::ApplyArtefactEffects(ActorRestoreParams& r, CArtefact* artefact)
{
    float k = (Core.Features.test(xrCore::Feature::af_zero_condition) && fis_zero(artefact->GetCondition())) ? 0.f : 1.f;
    const float rad_k = k;
    if (!inventory().AllowAfEffects)
        k = 0.f;

    r.BleedingRestoreSpeed += artefact->m_fBleedingRestoreSpeed * k;
    r.HealthRestoreSpeed += artefact->m_fHealthRestoreSpeed * k;
    r.PowerRestoreSpeed += artefact->m_fPowerRestoreSpeed * k;

    if (Core.Features.test(xrCore::Feature::af_satiety))
        r.SatietyRestoreSpeed += artefact->m_fSatietyRestoreSpeed * k;

    if (Core.Features.test(xrCore::Feature::actor_thirst))
        r.ThirstRestoreSpeed += artefact->m_fThirstRestoreSpeed * k;

    if (Core.Features.test(xrCore::Feature::af_psy_health))
    {
        if (Core.Features.test(xrCore::Feature::objects_radioactive))
        {
            if (artefact->PsyHealthRestoreSpeed() > 0)
                r.PsyHealthRestoreSpeed += artefact->PsyHealthRestoreSpeed() * k;
        }
        else
        {
            r.PsyHealthRestoreSpeed += artefact->PsyHealthRestoreSpeed() * k;
        }
    }
    if (Core.Features.test(xrCore::Feature::objects_radioactive))
    {
        if (artefact->RadiationRestoreSpeed() < 0)
            r.RadiationRestoreSpeed += artefact->RadiationRestoreSpeed() * rad_k;
    }
    else
    {
        if (artefact->RadiationRestoreSpeed() > 0 && Core.Features.test(xrCore::Feature::af_radiation_immunity_mod))
        {
            float new_rs = HitArtefactsOnBelt(artefact->RadiationRestoreSpeed(), ALife::eHitTypeRadiation, true);
            if (new_rs > artefact->RadiationRestoreSpeed())
                r.RadiationRestoreSpeed += new_rs * rad_k;
            else
                r.RadiationRestoreSpeed += artefact->RadiationRestoreSpeed() * rad_k;
        }
        else
            r.RadiationRestoreSpeed += artefact->RadiationRestoreSpeed() * rad_k;
    }
}

ActorRestoreParams CActor::ActiveArtefactsOnBelt()
{
    ActorRestoreParams r;

    Memory.mem_fill(&r, 0, sizeof(r));

    for (TIItemContainer::iterator it = inventory().m_belt.begin(); inventory().m_belt.end() != it; ++it)
    {
        CArtefact* artefact = smart_cast<CArtefact*>(*it);
        if (artefact)
        {
            ApplyArtefactEffects(r, artefact);
        }
    }

    if (r.RadiationRestoreSpeed < 0.f && !inventory().AllowAfEffects)
        r.RadiationRestoreSpeed = 0.f;

    if (Core.Features.test(xrCore::Feature::objects_radioactive))
    {
        auto& map_all = inventory().m_all;
        for (TIItemContainer::iterator it = map_all.begin(); map_all.end() != it; ++it)
        {
            CInventoryItem* obj = smart_cast<CInventoryItem*>(*it);

            float k = (Core.Features.test(xrCore::Feature::af_zero_condition) && fis_zero(obj->GetCondition())) ? 0.f : 1.f;

            if (Core.Features.test(xrCore::Feature::af_psy_health))
            {
                // только уменьшение пси здоровоья
                if (obj->PsyHealthRestoreSpeed() < 0)
                {
                    r.PsyHealthRestoreSpeed += obj->PsyHealthRestoreSpeed() * k;
                }
            }
            // только увеличение радиации
            if (obj->RadiationRestoreSpeed() > 0)
            {
                if (Core.Features.test(xrCore::Feature::af_radiation_immunity_mod))
                {
                    float new_rs = HitArtefactsOnBelt(obj->RadiationRestoreSpeed(), ALife::eHitTypeRadiation, true);
                    if (new_rs > obj->RadiationRestoreSpeed())
                        r.RadiationRestoreSpeed += new_rs * k;
                    else
                        r.RadiationRestoreSpeed += obj->RadiationRestoreSpeed() * k;
                }
                else
                    r.RadiationRestoreSpeed += obj->RadiationRestoreSpeed() * k;
            }
        }
    }

    if (Core.Features.test(xrCore::Feature::outfit_af))
    {
        PIItem helm = inventory().m_slots[HELMET_SLOT].m_pIItem;
        if (helm)
        {
            CArtefact* helmet = smart_cast<CArtefact*>(helm);
            if (helmet)
            {
                ApplyArtefactEffects(r, helmet);
            }
        }

        PIItem outfit_item = inventory().m_slots[OUTFIT_SLOT].m_pIItem;
        if (outfit_item)
        {
            CCustomOutfit* outfit = smart_cast<CCustomOutfit*>(outfit_item);
            if (outfit)
            {
                float k = (Core.Features.test(xrCore::Feature::af_zero_condition) && fis_zero(outfit->GetCondition())) ? 0.f : 1.f;

                r.BleedingRestoreSpeed += outfit->m_fBleedingRestoreSpeed * k;
                r.HealthRestoreSpeed += outfit->m_fHealthRestoreSpeed * k;
                r.PowerRestoreSpeed += outfit->m_fPowerRestoreSpeed * k;

                if (Core.Features.test(xrCore::Feature::af_satiety))
                    r.SatietyRestoreSpeed += outfit->m_fSatietyRestoreSpeed * k;

                if (Core.Features.test(xrCore::Feature::actor_thirst))
                    r.ThirstRestoreSpeed += outfit->m_fThirstRestoreSpeed * k;

                if (Core.Features.test(xrCore::Feature::af_psy_health))
                {
                    if (Core.Features.test(xrCore::Feature::objects_radioactive))
                    {
                        if (outfit->PsyHealthRestoreSpeed() > 0)
                            r.PsyHealthRestoreSpeed += outfit->PsyHealthRestoreSpeed() * k;
                    }
                    else
                    {
                        r.PsyHealthRestoreSpeed += outfit->PsyHealthRestoreSpeed() * k;
                    }
                }

                if (Core.Features.test(xrCore::Feature::objects_radioactive))
                {
                    if (outfit->RadiationRestoreSpeed() < 0)
                        r.RadiationRestoreSpeed += outfit->RadiationRestoreSpeed() * k;
                }
                else
                {
                    r.RadiationRestoreSpeed += outfit->RadiationRestoreSpeed() * k;
                }
            }
        }
    }

    return r;
}

#define ARTEFACTS_UPDATE_TIME 0.100f

void CActor::UpdateArtefactsOnBelt()
{
    // NLC (docs/FPS_TIMING_DESIGN.md 1): add this frame's game time before the check. The old order dropped the delta
    // of every applying frame, so belt and outfit effects ran at n/(n+1) of their config (50% at 30 FPS, 67% at 60,
    // 75% at 144); the configs were scaled by 2/3 together with this fix to keep the 60 FPS feel.
    m_belt_update_time += conditions().fdelta_time();
    if (m_belt_update_time < ARTEFACTS_UPDATE_TIME)
        return;

    const float f_update_time = m_belt_update_time;
    m_belt_update_time = 0.0f;

    auto effects = ActiveArtefactsOnBelt();

    if (!fis_zero(effects.BleedingRestoreSpeed))
        conditions().ChangeBleeding(effects.BleedingRestoreSpeed * f_update_time);

    // NLC: with body health on, artifact / outfit regeneration is green health
    // (docs/damage_model/DESIGN_recovery_and_body_status.md 14.2 E2); harmful (negative) regen stays direct
    CActorBodyHealth& body = conditions().body();
    const bool green = body.Enabled() && effects.HealthRestoreSpeed > 0.f;
    body.SetGreenRate(green ? effects.HealthRestoreSpeed : 0.f);
    if (green)
        body.AddGreen(effects.HealthRestoreSpeed * f_update_time);
    else if (!fis_zero(effects.HealthRestoreSpeed))
        conditions().ChangeHealth(effects.HealthRestoreSpeed * f_update_time);

    if (!fis_zero(effects.PowerRestoreSpeed))
        conditions().ChangePower(effects.PowerRestoreSpeed * f_update_time);

    if (!fis_zero(effects.SatietyRestoreSpeed))
        conditions().ChangeSatiety(effects.SatietyRestoreSpeed * f_update_time);

    if (!fis_zero(effects.ThirstRestoreSpeed))
        conditions().ChangeThirst(effects.ThirstRestoreSpeed * f_update_time);

    if (!fis_zero(effects.PsyHealthRestoreSpeed))
        conditions().ChangePsyHealth(effects.PsyHealthRestoreSpeed * f_update_time);

    if (!fis_zero(effects.RadiationRestoreSpeed))
        conditions().ChangeRadiation(effects.RadiationRestoreSpeed * f_update_time);

    callback(GameObject::eUpdateArtefactsOnBelt)(f_update_time);
}

float CActor::HitArtefactsOnBelt(float hit_power, ALife::EHitType hit_type, bool belt_only)
{
    float res_hit_power_k = 1.0f;
    float diminish = 0.5f;
    for (TIItemContainer::iterator it = inventory().m_belt.begin(); inventory().m_belt.end() != it; ++it)
    {
        CArtefact* artefact = smart_cast<CArtefact*>(*it);
        if (!artefact)
            continue;
        if (Core.Features.test(xrCore::Feature::af_zero_condition) && fis_zero(artefact->GetCondition()))
            continue;
        if (!inventory().AllowAfEffects)
            continue;

        float k = artefact->m_ArtefactHitImmunities.AffectHit(1.0f, hit_type);
        k = k >= 0.5f ? std::min(k, 2.f) : 0.5f;

        const float delta = k - 1.f;
        if (_abs(delta) < EPS_L)
            continue;

        if (k >= 1.f)
        {
            if (k > 1.f)
                res_hit_power_k += delta;
        }
        else
        {
            const float dec = 1.f - k;
            if (res_hit_power_k - dec >= 0.5f)
                res_hit_power_k -= dec;
            else
            {
                res_hit_power_k -= dec * diminish;
                diminish *= diminish;
            }
        }
    }

    return res_hit_power_k * hit_power;
}

// NLC (docs/POLTERGEIST_DESIGN.md 2a). A suit counts twice today: its live value in CEntityCondition::HitOutfitEffect and its config value in
// params.actor_immunities_add. When the suit fix (docs/SUIT_PROTECTION_SINGLE_COUNT_DESIGN.md) is built, the second factor has to go.
float CActor::nlc_shock_protection()
{
    float pass = HitArtefactsOnBelt(1.f, ALife::eHitTypeShock);
    if (CCustomOutfit* suit = smart_cast<CCustomOutfit*>(inventory().m_slots[OUTFIT_SLOT].m_pIItem))
        pass *= suit->GetDefHitTypeProtection(ALife::eHitTypeShock) *
            (1.f - READ_IF_EXISTS(pSettings, r_float, suit->cNameSect(), "shock_protection", 0.f) * suit->GetCondition());
    return 1.f - pass;
}

bool CActor::nlc_insulated()
{
    constexpr float least_condition = 0.4f, least_protection = 0.55f;
    const CCustomOutfit* suit = smart_cast<CCustomOutfit*>(inventory().m_slots[OUTFIT_SLOT].m_pIItem);
    if (suit && suit->m_nlc_insulated && suit->GetCondition() >= least_condition)
        return true;
    return nlc_shock_protection() >= least_protection;
}

// NLC: a worn out one does nothing, so none is ever used up by it
static CArtefact* nlc_working_artefact(const CInventory& inventory, float (*rate)(const CArtefact*))
{
    if (!inventory.AllowAfEffects)
        return nullptr;
    CArtefact* best = nullptr;
    float most = 0.f;
    for (PIItem item : inventory.m_belt)
    {
        CArtefact* art = smart_cast<CArtefact*>(item);
        if (!art || art->GetCondition() < 0.1f)
            continue;
        if (const float r = rate(art); r > most)
        {
            most = r;
            best = art;
        }
    }
    return best;
}

CArtefact* CActor::nlc_spring_artefact() const
{
    return nlc_working_artefact(inventory(), [](const CArtefact* A) { return A->m_nlc_spring_proof ? A->m_nlc_spring_lift : 0.f; });
}

CArtefact* CActor::nlc_slow_fall_artefact() const
{
    return nlc_working_artefact(inventory(), [](const CArtefact* A) { return A->m_nlc_slow_fall > 0.f ? 1.f / A->m_nlc_slow_fall : 0.f; });
}

void CActor::nlc_film_slow(float k)
{
    if (k <= m_nlc_film_want || Device.dwTimeGlobal > m_nlc_film_set + 200)
    {
        m_nlc_film_want = k;
        m_nlc_film_set = Device.dwTimeGlobal;
    }
    m_nlc_film_end = Device.dwTimeGlobal + 200; // a zone far away is updated less often, not one he stands in
}

// A leg that bleeds already, else either: one bandage dresses one part of the body
u16 CActor::nlc_film_leg()
{
    for (const SNlcFilm& F : m_nlc_film)
        if (F.acid && F.bone != u16(-1))
            return F.bone;
    IKinematics* K = smart_cast<IKinematics*>(Visual());
    if (!K)
        return 0;
    const u16 legs[] = {K->LL_BoneID("bip01_l_calf"), K->LL_BoneID("bip01_r_calf")};
    const u32 first = ::Random.randI(2);
    for (CWound* w : conditions().wounds())
        if (w->GetBoneNum() != BI_NONE && w->TotalSize() > 0.f)
        {
            const u8 part = conditions().body().PartByBone(w->GetBoneNum());
            const u32 i = part == body_part::left_leg ? 0 : part == body_part::right_leg ? 1 : 2;
            if (i < 2 && legs[i] != BI_NONE)
                return legs[i];
        }
    return legs[first] != BI_NONE ? legs[first] : 0;
}

float CActor::nlc_film_look() const { return m_nlc_film[0].acid ? m_nlc_film[0].acid->look * m_nlc_film[0].at : 0.f; }

float CActor::nlc_film_out() const { return m_nlc_film[0].acid && Device.dwTimeGlobal >= m_nlc_film[0].in ? m_nlc_film[0].at : 0.f; }

void CActor::nlc_film_in(const SNlcAcid& acid, const CGameObject& zone, float place)
{
    SNlcFilm& F = m_nlc_film[acid.fill > 0.f || acid.stick > 0.f ? 0 : 1];
    const u32 now = Device.dwTimeGlobal;
    if (F.acid && F.zone != zone.ID())
    {
        if (now < F.in && (F.acid == &acid ? F.place >= place : F.acid->burn > acid.burn)) // he stands in two, the worse place counts
            return;
        nlc_film_dose(F, true);
        if (F.acid != &acid)
        {
            const float at = F.at; // a film stays a film, whichever Kisel it is from
            const u16 bone = F.bone;
            nlc_film_end(F);
            F.at = at;
            F.bone = bone;
        }
    }
    if (F.bone == u16(-1))
        F.bone = nlc_film_leg();
    F.acid = &acid;
    F.zone = zone.ID();
    F.name = zone.cName();
    F.place = std::clamp(place, 0.f, 1.f);
    F.in = now + std::max(60u, Device.dwTimeDelta * 2); // the zone he stands in is updated every frame
}

void CActor::nlc_psy_drain(CObject* zone, float dose)
{
    if (g_Alive() && !GodMode())
        conditions().nlc_psy_dose(zone, HitArtefactsOnBelt(dose, ALife::eHitTypeTelepatic) * m_fDrugPsyProtectionCoeff * m_nlc_psy_mask);
}

float CActor::nlc_acid_hit(CObject* zone, float burn, float wound, float suit)
{
    float hurt = 0.f;
    return nlc_acid_hit(zone, burn, wound, suit, nlc_film_leg(), hurt);
}

float CActor::nlc_acid_hit(CObject* zone, float burn, float wound, float suit, u16 bone, float& hurt)
{
    if (!g_Alive() || GodMode())
        return 0.f;
    float hit = 1.f, bleed = 1.f;
    CDamageManager::HitScale(bone, hit, bleed);
    const float raw = std::max(suit, 0.0001f);
    return conditions().nlc_acid_dose(zone ? zone : this, burn, wound * bleed, raw, HitArtefactsOnBelt(1.f, ALife::eHitTypeChemicalBurn), bone, hurt);
}

void CActor::nlc_film_dose(SNlcFilm& F, bool wound)
{
    if (F.burn <= 0.f && F.suit <= 0.f && (!wound || F.wound <= 0.f))
        return;
    CObject* zone = Level().Objects.net_Find(F.zone);
    const float lost = nlc_acid_hit(zone, F.burn, wound ? F.wound : 0.f, F.suit, F.bone, F.hurt);
    F.lost += lost;
    F.burn = F.suit = 0.f;
    if (!wound)
        return;
    F.wound = 0.f;
    if (lost > 0.0005f && Device.dwTimeGlobal < F.in) // he groans while he stands in it
        if (auto& cries = sndHit[ALife::eHitTypeChemicalBurn]; !cries.empty() && std::none_of(cries.begin(), cries.end(), [](ref_sound& s) { return !!s._feedback(); }))
            cries[::Random.randI(cries.size())].play_at_pos(this, Fvector{0.f, CameraHeight(), 0.f}.add(Position()));
}

void CActor::nlc_film_end(SNlcFilm& F)
{
    if (F.acid && F.inside > 0.05f)
        nlc_zone_msg("~ [acid] %s: %.1f s inside, film up to %.2f, burnt %.1f %% of the health, wounds %.3f%s", F.name.c_str(), F.inside, F.top, F.lost * 100.f, F.hurt,
            GodMode() ? " ( god mode: harmless )" : "");
    F = {};
}

void CActor::nlc_film_update()
{
    for (SNlcFilm& F : m_nlc_film)
        nlc_film_update(F);
}

void CActor::nlc_film_update(SNlcFilm& F)
{
    if (!F.acid)
        return;
    if (!g_Alive())
    {
        nlc_film_end(F);
        return;
    }
    const SNlcAcid& A = *F.acid;
    const float dt = std::min(Device.fTimeDelta, 0.2f);
    const bool in = Device.dwTimeGlobal < F.in && !Holder();
    if (in)
        F.at = A.fill > 0.f ? std::min(F.at + dt / A.fill, 1.f) : 1.f;
    else
        F.at = A.stick > 0.f ? std::max(F.at - dt / A.stick, 0.f) : 0.f;

    F.burn += A.burn * F.at * (in ? 1.f : A.outside.x) * dt;
    F.suit += A.suit * F.at * (in ? 1.f : A.outside.x) * dt;
    if (F.at >= A.wound_from)
        F.wound += A.wound * F.at * (in ? 1.f : A.outside.y) * dt;
    if (in)
        F.inside += dt;
    F.top = std::max(F.top, F.at);

    float k = 1.f - (1.f - A.speed.z) * F.at;
    if (in)
        k = std::min(k, A.speed.x + (A.speed.y - A.speed.x) * F.place);
    if (k < 1.f)
        nlc_film_slow(k);

    F.tick += dt;
    F.second += dt;
    const bool over = !in && F.at <= 0.f;
    if (F.tick >= 0.25f || over)
    {
        const bool wound = F.second >= 1.f || !in;
        F.tick = 0.f;
        if (wound)
            F.second = 0.f;
        nlc_film_dose(F, wound);
    }
    if (over)
        nlc_film_end(F);
}

void CActor::nlc_film_splash()
{
    if (Device.dwTimeGlobal < m_nlc_film_splashed + 300) // two baths, one landing
        return;
    m_nlc_film_splashed = Device.dwTimeGlobal;
    for (SNlcFilm& F : m_nlc_film)
    {
        if (!F.acid || F.acid->splash <= 0.f || Device.dwTimeGlobal >= F.in)
            continue;
        F.burn += F.acid->burn * F.acid->splash;
        F.wound += F.acid->wound * F.acid->splash;
        F.suit += F.acid->suit * F.acid->splash;
        F.tick = F.second = 0.f;
        nlc_film_dose(F, true);
    }
}

void CActor::nlc_film_clean(float share)
{
    SNlcFilm& F = m_nlc_film[0];
    if (!F.acid || F.at <= 0.f || share <= 0.f)
        return;
    nlc_zone_msg("~ [acid] %s: %.0f %% of the film %.2f taken off%s", F.name.c_str(), std::min(share, 1.f) * 100.f, F.at, Device.dwTimeGlobal < F.in ? ", he still stands in it" : "");
    F.at *= 1.f - std::min(share, 1.f);
    F.burn = F.wound = F.suit = 0.f;
}

bool CActor::nlc_film_no_sprint() const { return Device.dwTimeGlobal < m_nlc_numb_end || std::any_of(std::begin(m_nlc_film), std::end(m_nlc_film), [](const SNlcFilm& F) { return F.acid && F.at > F.acid->sprint; }); }

void CActor::nlc_film_slow_update()
{
    const float want = Device.dwTimeGlobal < m_nlc_film_end && g_Alive() && !Holder() ? std::clamp(m_nlc_film_want, 0.2f, 1.f) : 1.f;
    m_nlc_film_k += (want - m_nlc_film_k) * std::min(Device.fTimeDelta * 6.f, 1.f);
    if (_abs(want - m_nlc_film_k) < 0.005f)
        m_nlc_film_k = want;
    if (Device.dwTimeGlobal >= m_nlc_film_end)
        m_nlc_film_want = 1.f;
}

void CActor::nlc_slow_fall_update()
{
    CPHMovementControl* mc = character_physics_support() ? character_physics_support()->movement() : nullptr;
    if (!mc)
        return;
    CArtefact* art = g_Alive() && !Holder() ? nlc_slow_fall_artefact() : nullptr;
    mc->nlc_set_slow_fall(art ? art->m_nlc_slow_fall : 0.f);
    const float fallen = mc->nlc_fallen();
    if (fallen > 5.f) // from here on it would have hurt
        m_nlc_fell = true;
    else if (fallen < 0.5f && m_nlc_fell)
    {
        m_nlc_fell = false;
        if (!art || Device.dwTimeGlobal < m_nlc_fall_paid)
            return;
        art->ChangeCondition(-art->m_nlc_slow_fall_wear);
        Msg("~ [slow_fall] [%s] carried the player down, condition %.4f", art->cNameSect().c_str(), art->GetCondition());
    }
}

Fvector CActor::GetMissileOffset() const { return m_vMissileOffset; }

void CActor::SetMissileOffset(const Fvector& vNewOffset) { m_vMissileOffset.set(vNewOffset); }

void CActor::spawn_supplies()
{
    inherited::spawn_supplies();
    CInventoryOwner::spawn_supplies();
}

void CActor::AnimTorsoPlayCallBack(CBlend* B)
{
    CActor* actor = (CActor*)B->CallbackParam;
    actor->m_bAnimTorsoPlayed = FALSE;
}

void CActor::SetActorVisibility(u16 who, float value)
{
    CUIMotionIcon& motion_icon = HUD().GetUI()->UIMainIngameWnd->MotionIcon();
    motion_icon.SetActorVisibility(who, value);
}

void CActor::UpdateMotionIcon(u32 mstate_rl)
{
    CUIMotionIcon& motion_icon = HUD().GetUI()->UIMainIngameWnd->MotionIcon();
    if (mstate_rl & mcClimb)
    {
        motion_icon.ShowState(CUIMotionIcon::stClimb);
    }
    else
    {
        if (mstate_rl & mcCrouch)
        {
            if (!isActorAccelerated(mstate_rl, IsZoomAimingMode()))
                motion_icon.ShowState(CUIMotionIcon::stCreep);
            else
                motion_icon.ShowState(CUIMotionIcon::stCrouch);
        }
        else if (mstate_rl & mcSprint)
            motion_icon.ShowState(CUIMotionIcon::stSprint);
        else if (mstate_rl & mcAnyMove && isActorAccelerated(mstate_rl, IsZoomAimingMode()))
            motion_icon.ShowState(CUIMotionIcon::stRun);
        else
            motion_icon.ShowState(CUIMotionIcon::stNormal);
    }

    /*
                            stNormal, --
                            stCrouch, --
                            stCreep,  --
                            stClimb,  --
                            stRun,    --
                            stSprint, --
    */
}

CPHDestroyable* CActor::ph_destroyable() { return smart_cast<CPHDestroyable*>(character_physics_support()); }

CEntityConditionSimple* CActor::create_entity_condition(CEntityConditionSimple* ec)
{
    if (!ec)
        m_entity_condition = xr_new<CActorCondition>(this);
    else
        m_entity_condition = smart_cast<CActorCondition*>(ec);

    return (inherited::create_entity_condition(m_entity_condition));
}

DLL_Pure* CActor::_construct()
{
    m_pPhysics_support = xr_new<CCharacterPhysicsSupport>(CCharacterPhysicsSupport::etActor, this);
    CEntityAlive::_construct();
    CInventoryOwner::_construct();
    CStepManager::_construct();

    return (this);
}

bool CActor::use_center_to_aim() const { return (!(mstate_real & mcCrouch)); }

bool CActor::can_attach(const CInventoryItem* inventory_item) const
{
    const CAttachableItem* item = smart_cast<const CAttachableItem*>(inventory_item);
    if (!item || /*!item->enabled() ||*/ !item->can_be_attached())
        return (false);

    //можно ли присоединять объекты такого типа
    if (m_attach_item_sections.end() == std::find(m_attach_item_sections.begin(), m_attach_item_sections.end(), inventory_item->object().cNameSect()))
        return false;

    //если уже есть присоединненый объет такого типа
    if (attached(inventory_item->object().cNameSect()))
        return false;

    return true;
}

void CActor::OnDifficultyChanged()
{
    // immunities
    VERIFY(g_SingleGameDifficulty >= egdNovice && g_SingleGameDifficulty <= egdMaster);
    LPCSTR diff_name = get_token_name(difficulty_type_token, g_SingleGameDifficulty);
    string128 tmp;
    strconcat(sizeof(tmp), tmp, "actor_immunities_", diff_name);
    conditions().LoadImmunities(tmp, pSettings);
    // hit probability
    strconcat(sizeof(tmp), tmp, "hit_probability_", diff_name);
    hit_probability = pSettings->r_float(*cNameSect(), tmp);
}

CVisualMemoryManager* CActor::visual_memory() const { return (&memory().visual()); }

float CActor::GetCarryWeight() const
{
    float add = 0;
    CPHCapture* capture = character_physics_support()->movement()->PHCapture();
    if (capture && capture->taget_object())
    {
        CPhysicsShellHolder* obj = capture->taget_object();
        CInventoryOwner* io = smart_cast<CInventoryOwner*>(obj);
        if (io)
            add += io->GetCarryWeight();

        add += READ_IF_EXISTS(pSettings, r_float, *obj->cNameSect(), "ph_mass", 0) * 0.1f;
    }

    return CInventoryOwner::GetCarryWeight() + add;
}

float CActor::GetMass() { return g_Alive() ? character_physics_support()->movement()->GetMass() : m_pPhysicsShell ? m_pPhysicsShell->getMass() : 0; }

bool CActor::is_on_ground() { return (character_physics_support()->movement()->Environment() != CPHMovementControl::peInAir); }

CCustomOutfit* CActor::GetOutfit() const
{
    PIItem _of = inventory().m_slots[OUTFIT_SLOT].m_pIItem;
    return _of ? smart_cast<CCustomOutfit*>(_of) : NULL;
}

bool CActor::is_actor_normal() { return mstate_real & (mcAnyAction | mcLookout | mcCrouch | mcClimb | mcSprint) ? false : true; }

bool CActor::is_actor_crouch() { return mstate_real & (mcAnyAction | mcAccel | mcClimb | mcSprint) ? false : mstate_real & mcCrouch ? true : false; }

bool CActor::is_actor_creep() { return mstate_real & (mcAnyAction | mcClimb | mcSprint) ? false : (mstate_real & mcCrouch && mstate_real & mcAccel) ? true : false; }

bool CActor::is_actor_climb() { return mstate_real & (mcAnyAction | mcCrouch | mcSprint) ? false : mstate_real & mcClimb ? true : false; }

bool CActor::is_actor_walking()
{
    bool run = false;
    if (mstate_real & mcAccel)
        run = psActorFlags.test(AF_ALWAYSRUN) ? false : true;
    else
        run = psActorFlags.test(AF_ALWAYSRUN) ? true : false;
    return ((mstate_real & (mcJump | mcFall | mcLanding | mcLanding2 | mcCrouch | mcClimb | mcSprint)) || run) ? false : mstate_real & mcAnyMove ? true : false;
}

bool CActor::is_actor_running()
{
    bool run = false;
    if (mstate_real & mcAccel)
        run = psActorFlags.test(AF_ALWAYSRUN) ? false : true;
    else
        run = psActorFlags.test(AF_ALWAYSRUN) ? true : false;
    return mstate_real & (mcJump | mcFall | mcLanding | mcLanding2 | mcLookout | mcCrouch | mcClimb | mcSprint) ? false : (mstate_real & mcAnyMove && run) ? true : false;
}

bool CActor::is_actor_sprinting()
{
    return mstate_real & (mcJump | mcFall | mcLanding | mcLanding2 | mcLookout | mcCrouch | mcAccel | mcClimb) ? false :
        (mstate_real & (mcFwd | mcLStrafe | mcRStrafe) && mstate_real & mcSprint)                              ? true :
                                                                                                                 false;
}

bool CActor::is_actor_crouching()
{
    return mstate_real & (mcJump | mcFall | mcLanding | mcLanding2 | mcAccel | mcClimb) ? false : (mstate_real & mcAnyMove && mstate_real & mcCrouch) ? true : false;
}

bool CActor::is_actor_creeping()
{
    return mstate_real & (mcJump | mcFall | mcLanding | mcLanding2 | mcClimb) ? false : (mstate_real & mcAnyMove && mstate_real & mcCrouch && mstate_real & mcAccel) ? true : false;
}

bool CActor::is_actor_climbing() { return mstate_real & (mcJump | mcFall | mcLanding | mcLanding2) ? false : (mstate_real & mcAnyMove && mstate_real & mcClimb) ? true : false; }

bool CActor::is_actor_moving() { return mstate_real & mcAnyAction ? true : false; }

void CActor::RepackAmmo()
{
    xr_vector<CWeaponAmmo*> _ammo;
    // заполняем массив неполными пачками
    for (PIItem& _pIItem : inventory().m_ruck)
    {
        CWeaponAmmo* pAmmo = smart_cast<CWeaponAmmo*>(_pIItem);
        if (pAmmo && pAmmo->m_boxCurr < pAmmo->m_boxSize)
            _ammo.push_back(pAmmo);
    }
    while (!_ammo.empty())
    {
        shared_str asect = _ammo[0]->cNameSect(); // текущая секция
        u16 box_size = _ammo[0]->m_boxSize; // размер пачки
        u32 cnt = 0;
        u16 cart_cnt = 0;
        // считаем кол=во патронов текущей секции
        for (CWeaponAmmo* ammo : _ammo)
        {
            if (asect == ammo->cNameSect())
            {
                cnt = cnt + ammo->m_boxCurr;
                cart_cnt++;
            }
        }
        // если больше одной неполной пачки, то перепаковываем
        if (cart_cnt > 1)
        {
            for (CWeaponAmmo* ammo : _ammo)
            {
                if (asect == ammo->cNameSect())
                {
                    if (cnt > 0)
                    {
                        if (cnt > box_size)
                        {
                            ammo->m_boxCurr = box_size;
                            cnt = cnt - box_size;
                        }
                        else
                        {
                            ammo->m_boxCurr = (u16)cnt;
                            cnt = 0;
                        }
                    }
                    else
                    {
                        ammo->DestroyObject();
                    }
                }
            }
        }
        //чистим массив от обработанных пачек
        _ammo.erase(std::remove_if(_ammo.begin(), _ammo.end(), [asect](CWeaponAmmo* a) { return a->cNameSect() == asect; }), _ammo.end());
    }
}

bool CActor::unlimited_ammo() { return !!psActorFlags.test(AF_UNLIMITEDAMMO); }

bool CActor::IsDetectorActive() const
{
    if (auto det = smart_cast<CCustomDetector*>(inventory().ItemFromSlot(DETECTOR_SLOT)))
        return det->IsWorking();

    return false;
}
