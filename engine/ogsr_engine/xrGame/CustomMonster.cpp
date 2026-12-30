// CustomMonster.cpp: implementation of the CCustomMonster class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ai_debug.h"
#include "CustomMonster.h"
#include "hudmanager.h"
#include "ai_space.h"
#include "ai/monsters/BaseMonster/base_monster.h"
#include "xrserver_objects_alife_monsters.h"
#include "xrserver.h"
#include "seniority_hierarchy_holder.h"
#include "team_hierarchy_holder.h"
#include "squad_hierarchy_holder.h"
#include "group_hierarchy_holder.h"
#include "customzone.h"
#include "clsid_game.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "detail_path_manager.h"
#include "memory_manager.h"
#include "visual_memory_manager.h"
#include "sound_memory_manager.h"
#include "enemy_manager.h"
#include "item_manager.h"
#include "danger_manager.h"
#include "ai_object_location.h"
#include "level_graph.h"
#include "game_graph.h"
#include "movement_manager.h"
#include "entitycondition.h"
#include "sound_player.h"
#include "level.h"
#include "level_debug.h"
#include "material_manager.h"
#include "sound_user_data_visitor.h"
#include "mt_config.h"
#include "PHMovementControl.h"

#include "date_time.h"
#include "characterphysicssupport.h"
#include "ai/monsters/snork/snork.h"
#include "ai/monsters/burer/burer.h"
#include "GamePersistent.h"
#include "actor.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "client_spawn_manager.h"
#include "nlc_stealth.h" // NLC: stealth ray_resample
#include "ai/stalker/ai_stalker.h" // NLC: phantom flag
#include "agent_manager.h" // NLC: nlc_reveal_enemy (squad mask)
#include "agent_member_manager.h"
#include "memory_space_impl.h" // NLC: nlc_reveal_enemy refills a visible-object record
#include "ai/monsters/controller/controller.h" // NLC: controller thrall script access
#include "script_game_object.h"
#include "ai/monsters/basemonster/nlc_eaten_body.h"
#include "nlc_aflame.h"
#include "nlc_burning.h"

#ifdef DEBUG
#include "debug_renderer.h"
#endif

extern int g_AI_inactive_time;

#ifndef MASTER_GOLD
Flags32 psAI_Flags = {0};
#endif // MASTER_GOLD

void CCustomMonster::SAnimState::Create(IKinematicsAnimated* K, LPCSTR base)
{
    char buf[128];
    fwd = K->ID_Cycle_Safe(strconcat(sizeof(buf), buf, base, "_fwd"));
    back = K->ID_Cycle_Safe(strconcat(sizeof(buf), buf, base, "_back"));
    ls = K->ID_Cycle_Safe(strconcat(sizeof(buf), buf, base, "_ls"));
    rs = K->ID_Cycle_Safe(strconcat(sizeof(buf), buf, base, "_rs"));
}

// void __stdcall CCustomMonster::TorsoSpinCallback(CBoneInstance* B)
//{
//	CCustomMonster*		M = static_cast<CCustomMonster*> (B->callback_param());
//
//	Fmatrix					spin;
//	spin.setXYZ				(0, M->NET_Last.o_torso.pitch, 0);
//	B->mTransform.mulB_43	(spin);
// }

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CCustomMonster::CCustomMonster()
{
    m_sound_user_data_visitor = 0;
    m_memory_manager = 0;
    m_movement_manager = 0;
    m_sound_player = 0;
    m_already_dead = false;
    m_invulnerable = false;
    m_visible_for_zones = true;
    m_anomaly_detector = xr_new<CAnomalyDetector>(this);
}

CCustomMonster::~CCustomMonster()
{
    xr_delete(m_anomaly_detector);
    xr_delete(m_sound_user_data_visitor);
    xr_delete(m_memory_manager);
    xr_delete(m_movement_manager);
    xr_delete(m_sound_player);

    // Lain: added (asking GameLevel to forget about self)
    if (g_pGameLevel)
        g_pGameLevel->SoundEvent_OnDestDestroy(this);

#ifdef DEBUG
    Msg("dumping client spawn manager stuff for object with id %d", ID());
    Level().client_spawn_manager().dump(ID());
#endif // DEBUG
	if ( g_pGameLevel )
	  Level().client_spawn_manager().clear(ID());
}

void CCustomMonster::Load(LPCSTR section)
{
    inherited::Load(section);
    material().Load(section);
    memory().Load(section);
    movement().Load(section);
    //////////////////////////////////////////////////////////////////////////

    ///////////
    // m_PhysicMovementControl: General

    character_physics_support()->movement()->Load(section);
    // Fbox	bb;

    //// m_PhysicMovementControl: BOX
    // Fvector	vBOX0_center= pSettings->r_fvector3	(section,"ph_box0_center"	);
    // Fvector	vBOX0_size	= pSettings->r_fvector3	(section,"ph_box0_size"		);
    // bb.set	(vBOX0_center,vBOX0_center); bb.grow(vBOX0_size);
    // m_PhysicMovementControl->SetBox		(0,bb);

    //// m_PhysicMovementControl: BOX
    // Fvector	vBOX1_center= pSettings->r_fvector3	(section,"ph_box1_center"	);
    // Fvector	vBOX1_size	= pSettings->r_fvector3	(section,"ph_box1_size"		);
    // bb.set	(vBOX1_center,vBOX1_center); bb.grow(vBOX1_size);
    // m_PhysicMovementControl->SetBox		(1,bb);

    //// m_PhysicMovementControl: Foots
    // Fvector	vFOOT_center= pSettings->r_fvector3	(section,"ph_foot_center"	);
    // Fvector	vFOOT_size	= pSettings->r_fvector3	(section,"ph_foot_size"		);
    // bb.set	(vFOOT_center,vFOOT_center); bb.grow(vFOOT_size);
    // m_PhysicMovementControl->SetFoots	(vFOOT_center,vFOOT_size);

    //// m_PhysicMovementControl: Crash speed and mass
    // float	cs_min		= pSettings->r_float	(section,"ph_crash_speed_min"	);
    // float	cs_max		= pSettings->r_float	(section,"ph_crash_speed_max"	);
    // float	mass		= pSettings->r_float	(section,"ph_mass"				);
    // m_PhysicMovementControl->SetCrashSpeeds	(cs_min,cs_max);
    // m_PhysicMovementControl->SetMass		(mass);

    // m_PhysicMovementControl: Frictions
    /*
    float af, gf, wf;
    af					= pSettings->r_float	(section,"ph_friction_air"	);
    gf					= pSettings->r_float	(section,"ph_friction_ground");
    wf					= pSettings->r_float	(section,"ph_friction_wall"	);
    m_PhysicMovementControl->SetFriction	(af,wf,gf);

    // BOX activate
    m_PhysicMovementControl->ActivateBox	(0);
    */
    ////////

    Position().y += EPS_L;

    //	m_current			= 0;

    eye_fov = pSettings->r_float(section, "eye_fov");
    eye_range = pSettings->r_float(section, "eye_range");

    // Health & Armor
    //	fArmor					= 0;

    // Msg				("! cmonster size: %d",sizeof(*this));

    m_anomaly_detector->load(section);
}

void CCustomMonster::reinit()
{
    CScriptEntity::reinit();
    CEntityAlive::reinit();
    material().reinit();
    movement().reinit();
    sound().reinit();

    m_client_update_delta = 0;
    m_last_client_update_time = Device.dwTimeGlobal;

    eye_pp_stage = 0;
    m_dwLastUpdateTime = 0xffffffff;
    m_tEyeShift.set(0, 0, 0);
    m_fEyeShiftYaw = 0.f;
    NET_WasExtrapolating = FALSE;

    //////////////////////////////////////////////////////////////////////////
    // Critical Wounds
    //////////////////////////////////////////////////////////////////////////

    m_critical_wound_type = u32(-1);
    m_last_hit_time = 0;
    m_critical_wound_accumulator = 0.f;
    m_critical_wound_threshold = pSettings->r_float(cNameSect(), "critical_wound_threshold");
    m_critical_wound_decrease_quant = pSettings->r_float(cNameSect(), "critical_wound_decrease_quant");
    m_critical_wound_raw_part = READ_IF_EXISTS(pSettings, r_float, cNameSect(), "critical_wound_raw_part", 0.f); // NLC
    m_critical_wound_keep_charge = READ_IF_EXISTS(pSettings, r_bool, cNameSect(), "critical_wound_keep_charge", false); // NLC

    if (m_critical_wound_threshold >= 0)
        load_critical_wound_bones();
    //////////////////////////////////////////////////////////////////////////
    m_update_rotation_on_frame = true;
    m_movement_enabled_before_animation_controller = true;

    m_anomaly_detector->reinit();
    m_nlc_cold = {}; // NLC
}

void CCustomMonster::reload(LPCSTR section)
{
    sound().reload(section);
    CEntityAlive::reload(section);
    material().reload(section);
    movement().reload(section);
    load_killer_clsids(section);

    m_far_plane_factor = READ_IF_EXISTS(pSettings, r_float, section, "far_plane_factor", 1.f);
    m_fog_density_factor = READ_IF_EXISTS(pSettings, r_float, section, "fog_density_factor", .05f);

    m_panic_threshold = pSettings->r_float(section, "panic_threshold");
}

void CCustomMonster::mk_orientation(Fvector& dir, Fmatrix& mR)
{
    // orient only in XZ plane
    dir.y = 0;
    float len = dir.magnitude();
    if (len > EPS_S)
    {
        // normalize
        dir.x /= len;
        dir.z /= len;
        Fvector up;
        up.set(0, 1, 0);
        mR.rotation(dir, up);
    }
}

void CCustomMonster::net_Export(CSE_Abstract* E)
{
    R_ASSERT(Local());

    // export last known packet
    R_ASSERT(!NET.empty());
    net_update& N = NET.back();

    CSE_ALifeCreatureAbstract* creature = smart_cast<CSE_ALifeCreatureAbstract*>(E);
    creature->fHealth = GetfHealth();
    creature->timestamp = N.dwTimeStamp;
    creature->flags = 0;
    creature->o_Position = N.p_pos;
    creature->o_model = N.o_model;
    creature->o_torso.yaw = N.o_torso.yaw;
    creature->o_torso.pitch = N.o_torso.pitch;
    creature->o_torso.roll = N.o_torso.roll;
    creature->s_team = u8(g_Team());
    creature->s_squad = u8(g_Squad());
    creature->s_group = u8(g_Group());
}

// NLC (2026-11-29): a corpse does not need the 100-250 ms schedule of the living (no AI runs for it; the script binder
// does corpse decay at 1 Hz). 1000/2000 gives 1-1.5 s steps (the scheduler caps the top at (1000 + t_max) / 2).
// Fast for 10 s after death and whenever the ragdoll is awake (dragged, flung, falling): net_Export sends the position
// of the last scheduler step, so a moving body must keep fresh positions for saves and switches.
void CCustomMonster::nlc_dead_schedule()
{
    const bool moving = PPhysicsShell() && PPhysicsShell()->isEnabled();
    if (g_Alive() || (m_nlc_dead_sched && moving))
    {
        if (m_nlc_dead_sched)
        {
            m_nlc_dead_sched = false;
            shedule.t_min = m_nlc_sched_min;
            shedule.t_max = m_nlc_sched_max;
        }
        return;
    }
    // KillEntity (death time) runs later in the tick health drops: no death time yet = keep the fast rate
    if (m_nlc_dead_sched || moving || !AlreadyDie() || Device.dwTimeGlobal < GetLevelDeathTime() + 10000)
        return;
    m_nlc_dead_sched = true;
    m_nlc_sched_min = shedule.t_min;
    m_nlc_sched_max = shedule.t_max;
    shedule.t_min = 1000;
    shedule.t_max = 2000;
}

void CCustomMonster::shedule_Update(u32 DT)
{
    nlc_dead_schedule();
    nlc_cold_update(); // NLC: a corpse that lies still gets no UpdateCL
    VERIFY(!g_Alive() || processing_enabled());
    // Queue shrink
    VERIFY(_valid(Position()));
    u32 dwTimeCL = Level().timeServer() - NET_Latency;
    VERIFY(!NET.empty());
    while ((NET.size() > 2) && (NET[1].dwTimeStamp < dwTimeCL))
        NET.pop_front();

    float dt = float(DT) / 1000.f;
    // *** general stuff
    if (g_Alive())
    {
        if (g_mt_config.test(mtAiVision))
#ifndef DEBUG
            Device.add_to_seq_parallel(fastdelegate::MakeDelegate(this, &CCustomMonster::Exec_Visibility));
#else // DEBUG
        {
            if (!psAI_Flags.test(aiStalker) || !!smart_cast<CActor*>(Level().CurrentEntity()))
                Device.add_to_seq_parallel(fastdelegate::MakeDelegate(this, &CCustomMonster::Exec_Visibility));
            else
                Exec_Visibility();
        }
#endif // DEBUG
        else
            Exec_Visibility();
        memory().update(dt);
        anomaly_detector().update_schedule();
    }
    inherited::shedule_Update(DT);

    // Queue setup
    if (dt > 3)
        return;

    m_dwCurrentTime = Device.dwTimeGlobal;

    VERIFY(_valid(Position()));
    if (Remote())
    {}
    else
    {
        // here is monster AI call
        m_fTimeUpdateDelta = dt;
        Device.Statistic->AI_Think.Begin();
        if (GetScriptControl())
            ProcessScripts();
        else
        {
            if (Device.dwFrame > spawn_time() + g_AI_inactive_time)
                Think();
        }
        m_dwLastUpdateTime = Device.dwTimeGlobal;
        Device.Statistic->AI_Think.End();

        // Look and action streams
        float temp = conditions().health();
        if (temp > 0)
        {
            Exec_Action(dt);
            VERIFY(_valid(Position()));
            // Exec_Visibility		();
            VERIFY(_valid(Position()));
            //////////////////////////////////////
            // Fvector C; float R;
            //////////////////////////////////////
            // С Олеся - ПИВО!!!! (Диме :-))))
            // m_PhysicMovementControl->GetBoundingSphere	(C,R);
            //////////////////////////////////////
            // Center(C);
            // R = Radius();
            //////////////////////////////////////
            /// #pragma todo("Oles to all AI guys: perf/logical problem: Only few objects needs 'feel_touch' why to call update for everybody?")
            ///			feel_touch_update		(C,R);

            net_update uNext;
            uNext.dwTimeStamp = Level().timeServer();
            uNext.o_model = movement().m_body.current.yaw;
            uNext.o_torso = movement().m_body.current;
            uNext.p_pos = Position();
            uNext.fHealth = GetfHealth();
            NET.push_back(uNext);
        }
        else
        {
            net_update uNext;
            uNext.dwTimeStamp = Level().timeServer();
            uNext.o_model = movement().m_body.current.yaw;
            uNext.o_torso = movement().m_body.current;
            uNext.p_pos = Position();
            uNext.fHealth = GetfHealth();
            NET.push_back(uNext);
        }
    }
}

void CCustomMonster::net_update::lerp(CCustomMonster::net_update& A, CCustomMonster::net_update& B, float f)
{
    //
    o_model = angle_lerp(A.o_model, B.o_model, f);
    o_torso.yaw = angle_lerp(A.o_torso.yaw, B.o_torso.yaw, f);
    o_torso.pitch = angle_lerp(A.o_torso.pitch, B.o_torso.pitch, f);
    p_pos.lerp(A.p_pos, B.p_pos, f);
    fHealth = A.fHealth * (1.f - f) + B.fHealth * f;
}

void CCustomMonster::update_sound_player() { sound().update(client_update_fdelta()); }

void CCustomMonster::UpdateCL()
{
    START_PROFILE("CustomMonster/client_update")
    m_client_update_delta = Device.dwTimeGlobal - m_last_client_update_time;
    m_last_client_update_time = Device.dwTimeGlobal;
    nlc_cold_update(); // NLC

    START_PROFILE("CustomMonster/client_update/inherited")
    inherited::UpdateCL();
    STOP_PROFILE

    CScriptEntity::process_sound_callbacks();

    /*	//. hack just to skip 'CalculateBones'
    if (sound().need_bone_data()) {
        // we do this because we know here would be virtual function call
        IKinematics					*kinematics = smart_cast<IKinematics*>(Visual());
        VERIFY						(kinematics);
        kinematics->CalculateBones	();
    }
    */

    if (g_mt_config.test(mtSoundPlayer))
        Device.add_to_seq_parallel(fastdelegate::MakeDelegate(this, &CCustomMonster::update_sound_player));
    else
    {
        START_PROFILE("CustomMonster/client_update/sound_player")
        update_sound_player();
        STOP_PROFILE
    }

    START_PROFILE("CustomMonster/client_update/network extrapolation")
    if (NET.empty())
    {
        update_animation_movement_controller();
        return;
    }

    m_dwCurrentTime = Device.dwTimeGlobal;

    // distinguish interpolation/extrapolation
    u32 dwTime = Level().timeServer() - NET_Latency;
    net_update& N = NET.back();
    if ((dwTime > N.dwTimeStamp) || (NET.size() < 2))
    {
        // BAD.	extrapolation
        NET_Last = N;
    }
    else
    {
        // OK.	interpolation
        NET_WasExtrapolating = FALSE;
        // Search 2 keyframes for interpolation
        int select = -1;
        for (u32 id = 0; id < NET.size() - 1; ++id)
        {
            if ((NET[id].dwTimeStamp <= dwTime) && (dwTime <= NET[id + 1].dwTimeStamp))
                select = id;
        }
        if (select >= 0)
        {
            // Interpolate state
            net_update& A = NET[select + 0];
            net_update& B = NET[select + 1];
            u32 d1 = dwTime - A.dwTimeStamp;
            u32 d2 = B.dwTimeStamp - A.dwTimeStamp;
            //			VERIFY					(d2);
            float factor = d2 ? (float(d1) / float(d2)) : 1.f;
            Fvector l_tOldPosition = Position();
            NET_Last.lerp(A, B, factor);
            if (Local())
            {
                NET_Last.p_pos = l_tOldPosition;
            }
            else
            {
                if (!bfScriptAnimation())
                    SelectAnimation(XFORM().k, movement().detail().direction(), movement().speed());
            }
        }
    }
    STOP_PROFILE

    if (Local() && g_Alive())
    {
#pragma todo("Dima to All : this is FAKE, network is not supported here!")

        UpdatePositionAnimation();
    }

    // Use interpolated/last state
    if (g_Alive())
    {
        if (!animation_movement_controlled() && m_update_rotation_on_frame)
            XFORM().rotateY(NET_Last.o_model);

        XFORM().translate_over(NET_Last.p_pos);

        if (!animation_movement_controlled() && m_update_rotation_on_frame)
        {
            Fmatrix M;
            M.setHPB(0.0f, -NET_Last.o_torso.pitch, 0.0f);
            XFORM().mulB_43(M);
        }
    }

#ifdef DEBUG
    if (IsMyCamera())
        UpdateCamera();
#endif // DEBUG

    update_animation_movement_controller();

    STOP_PROFILE
}

void CCustomMonster::UpdatePositionAnimation()
{
    START_PROFILE("CustomMonster/client_update/movement")
    movement().on_frame(character_physics_support()->movement(), NET_Last.p_pos);
    STOP_PROFILE

    START_PROFILE("CustomMonster/client_update/animation")
    if (!bfScriptAnimation())
        SelectAnimation(XFORM().k, movement().detail().direction(), movement().speed());
    STOP_PROFILE
}

BOOL CCustomMonster::feel_visible_isRelevant(CObject* O)
{
    CEntityAlive* E = smart_cast<CEntityAlive*>(O);
    if (0 == E)
        return FALSE;
    if (E->g_Team() == g_Team())
        return FALSE;
    return TRUE;
}

void CCustomMonster::eye_pp_s0()
{
    // Eye matrix
    IKinematics* V = smart_cast<IKinematics*>(Visual());
    V->CalculateBones();
    Fmatrix& mEye = V->LL_GetTransform(u16(eye_bone));
    Fmatrix X;
    X.mul_43(XFORM(), mEye);
    VERIFY(_valid(mEye));

    const MonsterSpace::SBoneRotation& rotation = head_orientation();

    eye_matrix.setHPB(-rotation.current.yaw + m_fEyeShiftYaw, -rotation.current.pitch, 0);
    eye_matrix.c.add(X.c, m_tEyeShift);
    m_nlc_eye_offset.sub(eye_matrix.c, Position()); // NLC
    m_nlc_eye_time = Device.dwTimeGlobal;
}

void CCustomMonster::update_range_fov(float& new_range, float& new_fov, float start_range, float start_fov)
{
    const float standard_far_plane = eye_range;

    float current_fog_density = GamePersistent().Environment().CurrentEnv->fog_density;
    // 0=no_fog, 1=full_fog, >1 = super-fog
    float current_far_plane = GamePersistent().Environment().CurrentEnv->fog_far;
    // 300=standart, 50=super-fog

    new_fov = start_fov;
    new_range = start_range * (_min(m_far_plane_factor * current_far_plane, standard_far_plane) / standard_far_plane) * (1.f / (1.f + m_fog_density_factor * current_fog_density));
    clamp(new_range, 0.f, current_far_plane);
}

void CCustomMonster::eye_pp_s1()
{
    float new_range = eye_range, new_fov = eye_fov;
    if (g_Alive())
    {
        update_range_fov(new_range, new_fov, memory().visual().current_state().m_max_view_distance * eye_range, eye_fov);
    }
    // Standart visibility
    Device.Statistic->AI_Vis_Query.Begin();
    Fmatrix mProject, mFull, mView;
    mView.build_camera_dir(eye_matrix.c, eye_matrix.k, eye_matrix.j);
    VERIFY(_valid(eye_matrix));
    mProject.build_projection(deg2rad(new_fov), 1, 0.1f, new_range);
    mFull.mul(mProject, mView);
    feel_vision_query(mFull, eye_matrix.c);
    Device.Statistic->AI_Vis_Query.End();
}

void CCustomMonster::eye_pp_s2()
{
    // Tracing
    Device.Statistic->AI_Vis_RayTests.Begin();
    u32 dwTime = Level().timeServer();
    u32 dwDT = dwTime - eye_pp_timestamp;
    eye_pp_timestamp = dwTime;
    Device.add_to_awaiters(TTAPI->submit([=]() { feel_vision_update(this, eye_matrix.c, float(dwDT) / 1000.f, memory().visual().transparency_threshold()); }));
    Device.Statistic->AI_Vis_RayTests.End();
}

void CCustomMonster::Exec_Visibility()
{
    // if (0==Sector())				return;
    if (!g_Alive())
        return;

    Device.Statistic->AI_Vis.Begin();
    switch (eye_pp_stage % 2)
    {
    case 0:
        eye_pp_s0();
        eye_pp_s1();
        break;
    case 1: eye_pp_s2(); break;
    }
    ++eye_pp_stage;
    Device.Statistic->AI_Vis.End();
}

#ifdef DEBUG
void CCustomMonster::UpdateCamera()
{
    float new_range = eye_range, new_fov = eye_fov;
    if (g_Alive())
        update_range_fov(new_range, new_fov, memory().visual().current_state().m_max_view_distance * eye_range, eye_fov);
    g_pGameLevel->Cameras().Update(eye_matrix.c, eye_matrix.k, eye_matrix.j, new_fov, .75f, new_range, 0);
}
#endif

void CCustomMonster::HitSignal(float /**perc/**/, Fvector& /**vLocalDir/**/, CObject* /**who/**/) {}

void CCustomMonster::Die(CObject* who)
{
    inherited::Die(who);
    // Level().RemoveMapLocationByID(this->ID());
    Actor()->SetActorVisibility(ID(), 0.f);
}

BOOL CCustomMonster::net_Spawn(CSE_Abstract* DC)
{
    memory().reload(*cNameSect());
    memory().reinit();

    if (!movement().net_Spawn(DC) || !inherited::net_Spawn(DC) || !CScriptEntity::net_Spawn(DC))
        return (FALSE);

    ISpatial* self = smart_cast<ISpatial*>(this);
    if (self)
    {
        self->spatial.type |= STYPE_VISIBLEFORAI;
        // enable react to sound only if alive
        if (g_Alive())
            self->spatial.type |= STYPE_REACTTOSOUND;
    }

    CSE_Abstract* e = (CSE_Abstract*)(DC);
    CSE_ALifeMonsterAbstract* E = smart_cast<CSE_ALifeMonsterAbstract*>(e);

    eye_matrix.identity();
    movement().m_body.current.yaw = movement().m_body.target.yaw = -E->o_torso.yaw;
    movement().m_body.current.pitch = movement().m_body.target.pitch = 0;
    SetfHealth(E->fHealth);
    m_nlc_came_dead = !g_Alive(); // NLC
    m_nlc_came_at = Position();
    if (!g_Alive())
    {
        set_death_time();
        //		Msg						("%6d : Object [%d][%s][%s] is spawned DEAD",Device.dwTimeGlobal,ID(),*cName(),*cNameSect());
    }

    if (ai().get_level_graph() && UsedAI_Locations() && (e->ID_Parent == 0xffff))
    {
        if (ai().game_graph().valid_vertex_id(E->m_tGraphID))
            ai_location().game_vertex(E->m_tGraphID);

        if (ai().game_graph().valid_vertex_id(E->m_tNextGraphID) && (ai().game_graph().vertex(E->m_tNextGraphID)->level_id() == ai().level_graph().level_id()) &&
            movement().restrictions().accessible(ai().game_graph().vertex(E->m_tNextGraphID)->level_vertex_id()))
            movement().set_game_dest_vertex(E->m_tNextGraphID);

        if (movement().restrictions().accessible(ai_location().level_vertex_id()))
            movement().set_level_dest_vertex(ai_location().level_vertex_id());
        else
        {
            Fvector dest_position;
            u32 level_vertex_id;
            level_vertex_id = movement().restrictions().accessible_nearest(ai().level_graph().vertex_position(ai_location().level_vertex_id()), dest_position);
            movement().set_level_dest_vertex(level_vertex_id);
            movement().detail().set_dest_position(dest_position);
        }
    }

    // Eyes
    eye_bone = smart_cast<IKinematics*>(Visual())->LL_BoneID(pSettings->r_string(cNameSect(), "bone_head"));

    // weapons
    if (Local())
    {
        net_update N;
        N.dwTimeStamp = Level().timeServer() - NET_Latency;
        N.o_model = -E->o_torso.yaw;
        N.o_torso.yaw = -E->o_torso.yaw;
        N.o_torso.pitch = 0;
        N.p_pos.set(Position());
        NET.push_back(N);

        N.dwTimeStamp += NET_Latency;
        NET.push_back(N);

        setVisible(TRUE);
        setEnabled(TRUE);
    }

    // Sheduler
    shedule.t_min = 100;
    shedule.t_max = 250; // This equaltiy is broken by Dima :-( // 30 * NET_Latency / 4;

    return TRUE;
}

void CCustomMonster::Exec_Action(float /**dt/**/) {}

// void CCustomMonster::Hit(float P, Fvector &dir,CObject* who, s16 element,Fvector position_in_object_space, float impulse, ALife::EHitType hit_type)
void CCustomMonster::Hit(SHit* pHDS)
{
    if (invulnerable())
        return;
    const float had = GetfHealth() + conditions().nlc_pending_health();
    const SHit H = *pHDS;
    inherited::Hit(pHDS);
    if (H.hit_type == ALife::eHitTypeBurn && had > 0.f) // NLC: whoever dies of it is charred
        nlc_aflame::burnt(this, H, had - GetfHealth() - conditions().nlc_pending_health());
}

void CCustomMonster::OnEvent(NET_Packet& P, u16 type) { inherited::OnEvent(P, type); }

void CCustomMonster::net_Destroy()
{
    nlc_cold_clear(); // NLC: the model goes back to the pool
    nlc_wet_clear();
    nlc_burnt_clear();
    nlc_aflame::forget(ID());
    nlc_burning::forget(ID());
    inherited::net_Destroy();
    CScriptEntity::net_Destroy();
    sound().unload();
    movement().net_Destroy();

    Actor()->SetActorVisibility(ID(), 0.f);

    Device.remove_from_seq_parallel(fastdelegate::MakeDelegate(this, &CCustomMonster::update_sound_player));
    Device.remove_from_seq_parallel(fastdelegate::MakeDelegate(this, &CCustomMonster::Exec_Visibility));

#ifdef DEBUG
    DBG().on_destroy_object(this);
#endif
}

BOOL CCustomMonster::UsedAI_Locations() { return (TRUE); }

void CCustomMonster::PitchCorrection()
{
    CLevelGraph::SContour contour;
    ai().level_graph().contour(contour, ai_location().level_vertex_id());

    Fplane P;
    P.build(contour.v1, contour.v2, contour.v3);

    Fvector position_on_plane;
    P.project(position_on_plane, Position());

    // находим проекцию точки, лежащей на векторе текущего направления
    Fvector dir_point, proj_point;
    dir_point.mad(position_on_plane, Direction(), 1.f);
    P.project(proj_point, dir_point);

    // получаем искомый вектор направления
    Fvector target_dir;
    target_dir.sub(proj_point, position_on_plane);

    float yaw, pitch;
    target_dir.getHP(yaw, pitch);

    movement().m_body.target.pitch = -pitch;
}

BOOL CCustomMonster::feel_touch_on_contact(CObject* O)
{
    CCustomZone* custom_zone = smart_cast<CCustomZone*>(O);
    if (!custom_zone)
        return (TRUE);

    Fsphere sphere;
    sphere.P = Position();
    sphere.R = EPS_L;
    if (custom_zone->inside(sphere))
        return (TRUE);

    return (FALSE);
}

BOOL CCustomMonster::feel_touch_contact(CObject* O)
{
    CCustomZone* custom_zone = smart_cast<CCustomZone*>(O);
    if (!custom_zone)
        return (TRUE);

    Fsphere sphere;
    sphere.P = Position();
    sphere.R = EPS_L;
    if (custom_zone->inside(sphere))
        return (TRUE);

    return (FALSE);
}

void CCustomMonster::load_killer_clsids(LPCSTR section)
{
    m_killer_clsids.clear();
    LPCSTR killers = pSettings->r_string(section, "killer_clsids");
    string16 temp;
    for (u32 i = 0, n = _GetItemCount(killers); i < n; ++i)
        m_killer_clsids.push_back(TEXT2CLSID(_GetItem(killers, i, temp)));
}

bool CCustomMonster::is_special_killer(CObject* obj) { return (obj && (std::find(m_killer_clsids.begin(), m_killer_clsids.end(), obj->CLS_ID) != m_killer_clsids.end())); }

float CCustomMonster::feel_vision_mtl_transp(CObject* O, u32 element) { return (memory().visual().feel_vision_mtl_transp(O, element)); }

// NLC: stalkers re-trace the actor every update with a new sample point (nlc_stealth ray_resample, off by default)
bool CCustomMonster::feel_vision_resample(const CObject* O)
{
    if (!O || !g_actor || O != g_actor)
        return false;
    return human_being() ? nlc_stealth::g_ray_resample > 0.f : nlc_stealth::g_monster_ray_resample > 0.f;
}

// NLC: the foliage terms apply to stalkers looking at the actor; NPC targets and monsters stay vanilla
float CCustomMonster::feel_vision_mtl_transp_for(CObject* O, u32 element, const CObject* target)
{
    return memory().visual().feel_vision_mtl_transp(O, element, target);
}

float CCustomMonster::feel_vision_threshold(const CObject* target, float distance, float base)
{
    if (!target || !g_actor || target != g_actor || !human_being())
        return base;
    return nlc_stealth::actor_ray_threshold(distance, base);
}

void CCustomMonster::feel_sound_new(CObject* who, int type, CSound_UserDataPtr user_data, const Fvector& position, float power)
{
    if (getDestroy())
        return;
    memory().sound().feel_sound_new(who, type, user_data, position, power);
}

bool CCustomMonster::useful(const CItemManager* manager, const CGameObject* object) const { return (memory().item().useful(object)); }

float CCustomMonster::evaluate(const CItemManager* manager, const CGameObject* object) const { return (memory().item().evaluate(object)); }

bool CCustomMonster::useful(const CEnemyManager* manager, const CEntityAlive* object) const { return (memory().enemy().useful(object)); }

float CCustomMonster::evaluate(const CEnemyManager* manager, const CEntityAlive* object) const { return (memory().enemy().evaluate(object)); }

bool CCustomMonster::useful(const CDangerManager* manager, const CDangerObject& object) const { return (memory().danger().useful(object)); }

float CCustomMonster::evaluate(const CDangerManager* manager, const CDangerObject& object) const { return (memory().danger().evaluate(object)); }

CMovementManager* CCustomMonster::create_movement_manager() { return (xr_new<CMovementManager>(this)); }

CSound_UserDataVisitor* CCustomMonster::create_sound_visitor() { return (m_sound_user_data_visitor = xr_new<CSound_UserDataVisitor>()); }

CMemoryManager* CCustomMonster::create_memory_manager() { return (xr_new<CMemoryManager>(this, create_sound_visitor())); }

const SRotation CCustomMonster::Orientation() const { return (movement().m_body.current); };

const MonsterSpace::SBoneRotation& CCustomMonster::head_orientation() const { return (movement().m_body); }

DLL_Pure* CCustomMonster::_construct()
{
    m_memory_manager = create_memory_manager();
    m_movement_manager = create_movement_manager();
    m_sound_player = xr_new<CSoundPlayer>(this);

    inherited::_construct();
    CScriptEntity::_construct();

    return (this);
}

void CCustomMonster::net_Relcase(CObject* object)
{
    inherited::net_Relcase(object);
    memory().remove_links(object);
}

void CCustomMonster::set_fov(float new_fov)
{
    VERIFY(new_fov > 0.f);
    eye_fov = new_fov;
}

void CCustomMonster::set_range(float new_range)
{
    VERIFY(new_range > 1.f);
    eye_range = new_range;
}

void CCustomMonster::on_restrictions_change()
{
    memory().on_restrictions_change();
    movement().on_restrictions_change();
}

LPCSTR CCustomMonster::visual_name(CSE_Abstract* server_entity)
{
    m_already_dead = false;

    CSE_ALifeCreatureAbstract* creature = smart_cast<CSE_ALifeCreatureAbstract*>(server_entity);
    VERIFY(creature);

    if (creature->g_Alive())
        return (inherited::visual_name(server_entity));

    if (creature->m_story_id != INVALID_STORY_ID)
        return (inherited::visual_name(server_entity));

    if (!creature->m_game_death_time)
        return (inherited::visual_name(server_entity));

    ALife::_TIME_ID game_death_time = creature->m_game_death_time;
    ALife::_TIME_ID time_interval = generate_time(1, 1, 1, pSettings->r_u32("monsters_common", "corpse_remove_game_time_interval"), 0, 0);
    ALife::_TIME_ID game_time = Level().GetGameTime();

    if ((game_death_time + time_interval) >= game_time)
        return (inherited::visual_name(server_entity));

    m_already_dead = true;

    return (pSettings->r_string(cNameSect(), "corpse_visual"));
}

void CCustomMonster::on_enemy_change(const CEntityAlive* enemy) {}

CVisualMemoryManager* CCustomMonster::visual_memory() const { return (&memory().visual()); }

void CCustomMonster::save(NET_Packet& packet)
{
    inherited::save(packet);
    if (g_Alive())
        memory().save(packet);
}

void CCustomMonster::load(IReader& packet)
{
    inherited::load(packet);
    if (g_Alive())
        memory().load(packet);
}

bool CCustomMonster::update_critical_wounded(const u16& bone_id, const float& power, const float raw_power)
{
    // object should not be critical wounded
    VERIFY(m_critical_wound_type == u32(-1));
    // check 'multiple updates during last hit' situation
    VERIFY(Device.dwTimeGlobal >= m_last_hit_time);

    if (m_critical_wound_threshold < 0)
        return (false);

    float time_delta = m_last_hit_time ? float(Device.dwTimeGlobal - m_last_hit_time) / 1000.f : 0.f;
    // NLC: raw_power (pre-armour bullet power) adds impact so armoured targets still stagger now and then
    m_critical_wound_accumulator += power + m_critical_wound_raw_part * raw_power - m_critical_wound_decrease_quant * time_delta;
    clamp(m_critical_wound_accumulator, 0.f, m_critical_wound_threshold);

#if 0 // def DEBUG
	Msg								(
		"%6d [%s] update_critical_wounded: %f[%f] (%f,%f) [%f]",
		Device.dwTimeGlobal,
		*cName(),
		m_critical_wound_accumulator,
		power,
		m_critical_wound_threshold,
		m_critical_wound_decrease_quant,
		time_delta
	);
#endif // DEBUG

    m_last_hit_time = Device.dwTimeGlobal;
    if (m_critical_wound_accumulator < m_critical_wound_threshold)
        return (false);

    if (!critical_wound_external_conditions_suitable())
    {
        // NLC: original behaviour drops the full charge; keep_charge retries on the next hit
        if (!m_critical_wound_keep_charge)
        {
            m_last_hit_time = 0;
            m_critical_wound_accumulator = 0.f;
        }
        return (false);
    }

    m_last_hit_time = 0;
    m_critical_wound_accumulator = 0.f;

    BODY_PART::const_iterator I = m_bones_body_parts.find(bone_id);
    if (I == m_bones_body_parts.end())
        return (false);

    m_critical_wound_type = (*I).second;

    critical_wounded_state_start();

    return (true);
}

bool CCustomMonster::force_critical_wound(CriticalWoundType type)
{
    if (!g_Alive() || critically_wounded())
        return (false);

    if (!critical_wound_external_conditions_suitable())
        return (false);

    m_last_hit_time = 0;
    m_critical_wound_accumulator = 0.f;
    m_critical_wound_type = type;

    critical_wounded_state_start();

    return (true);
}

#ifdef DEBUG

extern void dbg_draw_frustum(float FOV, float _FAR, float A, Fvector& P, Fvector& D, Fvector& U);
void draw_visiblity_rays(CCustomMonster* self, const CObject* object, collide::rq_results& rq_storage);

void CCustomMonster::OnRender()
{
    RCache.OnFrameEnd();

    for (int i = 0; i < 1; ++i)
    {
        const xr_vector<CDetailPathManager::STravelPoint>& keys = !i ? movement().detail().m_key_points : movement().detail().m_key_points;
        const xr_vector<DetailPathManager::STravelPathPoint>& path = !i ? movement().detail().path() : movement().detail().path();
        u32 color0 = !i ? D3DCOLOR_XRGB(0, 255, 0) : D3DCOLOR_XRGB(0, 0, 255);
        u32 color1 = !i ? D3DCOLOR_XRGB(255, 0, 0) : D3DCOLOR_XRGB(255, 255, 0);
        u32 color2 = !i ? D3DCOLOR_XRGB(0, 0, 255) : D3DCOLOR_XRGB(0, 255, 255);
        u32 color3 = !i ? D3DCOLOR_XRGB(255, 255, 255) : D3DCOLOR_XRGB(255, 0, 255);
        float radius0 = !i ? .1f : .15f;
        float radius1 = !i ? .2f : .3f;
        {
            for (u32 I = 1; I < path.size(); ++I)
            {
                const DetailPathManager::STravelPathPoint& N1 = path[I - 1];
                Fvector P1;
                P1.set(N1.position);
                P1.y += 0.1f;
                const DetailPathManager::STravelPathPoint& N2 = path[I];
                Fvector P2;
                P2.set(N2.position);
                P2.y += 0.1f;
                if (!fis_zero(P1.distance_to_sqr(P2), EPS_L))
                    Level().debug_renderer().draw_line(Fidentity, P1, P2, color0);
                if ((path.size() - 1) == I) // песледний box?
                    Level().debug_renderer().draw_aabb(P1, radius0, radius0, radius0, color1);
                else
                    Level().debug_renderer().draw_aabb(P1, radius0, radius0, radius0, color2);
            }

            for (u32 I = 1; I < keys.size(); ++I)
            {
                CDetailPathManager::STravelPoint temp;
                temp = keys[I - 1];
                Fvector P1;
                P1.set(temp.position.x, ai().level_graph().vertex_plane_y(temp.vertex_id), temp.position.y);
                P1.y += 0.1f;

                temp = keys[I];
                Fvector P2;
                P2.set(temp.position.x, ai().level_graph().vertex_plane_y(temp.vertex_id), temp.position.y);
                P2.y += 0.1f;

                if (!fis_zero(P1.distance_to_sqr(P2), EPS_L))
                    Level().debug_renderer().draw_line(Fidentity, P1, P2, color1);
                Level().debug_renderer().draw_aabb(P1, radius1, radius1, radius1, color3);
            }
        }
    }
    {
        u32 node = movement().level_dest_vertex_id();
        if (node == u32(-1))
            node = 0;

        Fvector P1 = ai().level_graph().vertex_position(node);
        P1.y += 1.f;
        Level().debug_renderer().draw_aabb(P1, .5f, 1.f, .5f, D3DCOLOR_XRGB(255, 0, 0));
    }
    if (g_Alive())
    {
        if (memory().enemy().selected())
        {
            Fvector P1 = memory().memory(memory().enemy().selected()).m_object_params.m_position;
            P1.y += 1.f;
            Level().debug_renderer().draw_aabb(P1, 1.f, 1.f, 1.f, D3DCOLOR_XRGB(0, 0, 0));
        }

        if (memory().danger().selected())
        {
            Fvector P1 = memory().danger().selected()->position();
            P1.y += 1.f;
            Level().debug_renderer().draw_aabb(P1, 1.f, 1.f, 1.f, D3DCOLOR_XRGB(0, 0, 0));
        }
    }

    if (psAI_Flags.test(aiFrustum))
    {
        float new_range = eye_range, new_fov = eye_fov;

        if (g_Alive())
            update_range_fov(new_range, new_fov, memory().visual().current_state().m_max_view_distance * eye_range, eye_fov);

        dbg_draw_frustum(new_fov, new_range, 1, eye_matrix.c, eye_matrix.k, eye_matrix.j);
    }

    if (psAI_Flags.test(aiMotion))
        character_physics_support()->movement()->dbg_Draw();

    if (bDebug)
        smart_cast<IKinematics*>(Visual())->DebugRender(XFORM());
}
#endif // DEBUG

void CCustomMonster::create_anim_mov_ctrl(CBlend* b)
{
    inherited::create_anim_mov_ctrl(b);

    m_movement_enabled_before_animation_controller = movement().enabled();
    movement().enable_movement(false);
}

void CCustomMonster::destroy_anim_mov_ctrl()
{
    inherited::destroy_anim_mov_ctrl();

    movement().enable_movement(m_movement_enabled_before_animation_controller);

    float roll;
    XFORM().getHPB(movement().m_body.current.yaw, movement().m_body.current.pitch, roll);

    movement().m_body.current.yaw *= -1.f;
    movement().m_body.current.pitch *= -1.f;

    movement().m_body.target.yaw = movement().m_body.current.yaw;
    movement().m_body.target.pitch = movement().m_body.current.pitch;

    NET_Last.o_model = movement().m_body.current.yaw;
    NET_Last.o_torso.pitch = movement().m_body.current.pitch;
}

void CCustomMonster::ForceTransform(const Fmatrix& m)
{
    if (!g_Alive())
        return;
    XFORM().set(m);

    if (character_physics_support()->movement()->CharacterExist())
        character_physics_support()->movement()->EnableCharacter();

    character_physics_support()->set_movement_position(m.c);
    character_physics_support()->movement()->SetVelocity(0, 0, 0);
}

//////////////////////////////////////////////////////////////////////////
// NLC: script hooks (phantoms, controller thralls)
//////////////////////////////////////////////////////////////////////////

void CCustomMonster::nlc_set_phantom(bool value)
{
    m_nlc_phantom = value;
    if (value)
        spatial.type &= ~STYPE_VISIBLEFORAI;
    else
        spatial.type |= STYPE_VISIBLEFORAI;

    if (CAI_Stalker* stalker = smart_cast<CAI_Stalker*>(this))
        stalker->can_throw_grenades(!value);
}

void CCustomMonster::nlc_add_enemy(CScriptGameObject* enemy)
{
    CEntityAlive* e = enemy ? smart_cast<CEntityAlive*>(&enemy->object()) : nullptr;
    CBaseMonster* self = smart_cast<CBaseMonster*>(this);
    if (!e || !self || !e->g_Alive() || !g_Alive())
        return;
    self->EnemyMemory.add_enemy(e);
}

// Same as CMemoryManager::make_object_visible_somewhen (squad enemy sharing), with its preconditions checked instead of
// VERIFYed: the stalker must be registered in its agent manager (squad mask), and the record may be refused
// (destroyed object, ai_ignore_actor), so it is looked up again rather than dereferenced blindly. The enemy goes into
// visual memory at its current position, "seen somewhen": the visible-now flag keeps its old value.
// Unlike make_object_visible_somewhen, an existing record is refilled (position, level vertex, time): a fictitious
// add_visible_object only ORs the masks of an existing record, so repeated calls would keep the first position.
void CCustomMonster::nlc_reveal_enemy(CScriptGameObject* enemy)
{
    CEntityAlive* e = enemy ? smart_cast<CEntityAlive*>(&enemy->object()) : nullptr;
    CAI_Stalker* self = smart_cast<CAI_Stalker*>(this);
    if (!e || !self || e == this || !e->g_Alive() || !g_Alive() || e->getDestroy() || getDestroy())
        return;

    CAgentMemberManager& members = self->agent_manager().member();
    if (!members.get_member(self->ID()))
    {
        // scripts call this every 0.5 s per phantom: one line per 10 s at most
        static u32 last_warn_time = 0;
        if (!last_warn_time || Device.dwTimeGlobal - last_warn_time >= 10000)
        {
            last_warn_time = Device.dwTimeGlobal;
            Msg("! [nlc_reveal_enemy] stalker [%s] is not registered in its agent manager, enemy [%s] not revealed", cName().c_str(),
                e->cName().c_str());
        }
        return;
    }
    const MemorySpace::squad_mask_type mask = members.mask(self);

    CVisualMemoryManager& visual = memory().visual();
    const MemorySpace::CVisibleObject* before = visual.visible_object(e);
    const bool prev = before ? before->visible(mask) : false;
    visual.add_visible_object(e, .001f, true);
    if (MemorySpace::CVisibleObject* after = visual.visible_object(e))
    {
        // visibility mask 0: fill sets no visible bit; the old visible-now state is restored right after
        after->fill(e, this, after->m_squad_mask.get() | mask, 0);
        after->visible(mask, prev);
    }
}

bool CCustomMonster::nlc_reveal_enemy_at(CScriptGameObject* enemy, const Fvector& position, u32 level_vertex_id)
{
    nlc_reveal_enemy(enemy);
    CEntityAlive* e = enemy ? smart_cast<CEntityAlive*>(&enemy->object()) : nullptr;
    if (!e || !smart_cast<CAI_Stalker*>(this))
        return false;
    MemorySpace::CVisibleObject* rec = memory().visual().visible_object(e);
    if (!rec || rec->m_level_time != Device.dwTimeGlobal)
        return false; // not revealed (dead, not in the agent manager, refused)
    if (!_valid(position) || !ai().get_level_graph())
        return true;
    const CLevelGraph& graph = ai().level_graph();
    u32 vid = level_vertex_id;
    if (!graph.valid_vertex_id(vid))
        vid = graph.vertex_id(position); // no full-graph nearest search: off the mesh keeps the true position
    if (!graph.valid_vertex_id(vid))
        return true;
    rec->m_object_params.m_level_vertex_id = vid;
    rec->m_object_params.m_position = graph.vertex_position(vid); // the vertex height (the same floor as the vertex)
    return true;
}

LPCSTR CCustomMonster::nlc_controller_thralls()
{
    xr_string ids;
    if (CController* controller = smart_cast<CController*>(this))
        controller->nlc_thrall_ids(ids);
    m_nlc_thralls_buf = ids.c_str();
    return m_nlc_thralls_buf.size() ? m_nlc_thralls_buf.c_str() : "";
}

bool CCustomMonster::nlc_controller_take(CScriptGameObject* thrall)
{
    CController* controller = smart_cast<CController*>(this);
    CEntityAlive* entity = thrall ? smart_cast<CEntityAlive*>(&thrall->object()) : nullptr;
    return controller && entity && controller->nlc_script_take(entity);
}

LPCSTR CCustomMonster::nlc_controller_phase()
{
    CController* controller = smart_cast<CController*>(this);
    return controller ? controller->nlc_script_phase() : "";
}

u32 CCustomMonster::nlc_controller_herd_call(u32 duration_ms)
{
    CController* controller = smart_cast<CController*>(this);
    return controller ? controller->nlc_herd_call(duration_ms) : 0;
}

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.15, 5.21 ): dissolved by Kisel or the fruit punch
void CCustomMonster::renderable_Render(u32 context_id, IRenderable* root)
{
    if (!m_nlc_eaten)
    {
        inherited::renderable_Render(context_id, root);
        return;
    }
    MakeMeCrow();
    m_nlc_eaten->render(context_id, root);
}

u32 CCustomMonster::nlc_coat() const
{
    if (m_nlc_frosted && m_nlc_frosted == Visual())
        return IRenderVisual::nlcFrosted;
    if (m_nlc_burnt_on && m_nlc_burnt_on == Visual())
        return IRenderVisual::nlcBurnt;
    return m_nlc_wet_on && m_nlc_wet_on == Visual() ? IRenderVisual::nlcWet : IRenderVisual::nlcWhole;
}

void CCustomMonster::nlc_eaten(float& share, float& ground)
{
    if (m_nlc_eaten)
        m_nlc_eaten->share(share, ground);
    else if (m_nlc_frosted && m_nlc_frosted == Visual()) // nlc_frosted.h: whole centimetres = its height, fraction = the cold, below 0 = it thaws
    {
        if (nlc_visible_body(this))
        {
            const float rime = Actor() ? Actor()->nlc_rime() : 0.f;
            share = (floorf(std::clamp(Visual()->getVisData().box.y2, 0.25f, 2.5f) * 100.f) + _abs(rime) * 0.99f) * (rime < 0.f ? -1.f : 1.f);
            ground = Position().y;
            return;
        }
        // the first point of cold shows already: by its share alone a boar in a weak zone would have 3 % of its skin white ( 5.12i A )
        const float cold = std::clamp(nlc_cold_share(), 0.f, 1.f), shown = cold + 0.3f * (1.f - cold) * std::min(cold * 8.f, 1.f);
        share = floorf(std::clamp(Visual()->getVisData().box.y2, 0.25f, 2.5f) * 100.f) + shown * 0.99f;
        if (nlc_cold_leaves())
            share = -share;
        ground = Position().y;
    }
    else if (m_nlc_burnt_on && m_nlc_burnt_on == Visual()) // nlc_burnt.h
    {
        share = floorf(m_nlc_burnt * 100.f) + m_nlc_burnt_heat * 0.99f;
        ground = cast_stalker() ? 31400.f : 31000.f;
    }
    else if (m_nlc_wet_on && m_nlc_wet_on == Visual()) // nlc_wet_deffer.h
    {
        share = floorf(std::clamp(Visual()->getVisData().box.y2, 0.25f, 2.5f) * 100.f) + std::clamp(m_nlc_wet.at, 0.f, 1.f) * 0.99f;
        ground = Position().y;
    }
    else if (m_nlc_cut) // nlc_cut_deffer.h: which kind of a wound, then how dry it is; a night dries it
    {
        share = m_nlc_cut_meat ? 2.f : 1.f;
        const ALife::_TIME_ID now = Level().GetGameTime(), died = m_nlc_died ? m_nlc_died : GetGameDeathTime();
        ground = now > died ? std::min(float(now - died) / (12.f * 3600.f * 1000.f), 1.f) : 0.f;
    }
}

void CCustomMonster::nlc_skin_whole()
{
    Visual()->nlc_set_eaten(IRenderVisual::nlcWhole);
    if (m_nlc_cut)
        Visual()->nlc_set_eaten(IRenderVisual::nlcCut);
}

void CCustomMonster::nlc_cut_from_save(ALife::_TIME_ID died)
{
    m_nlc_cut = m_nlc_cut_meat = false;
    m_nlc_died = died;
    nlc_cut_update();
}

static xr_vector<shared_str> nlc_cut_list(LPCSTR key)
{
    xr_vector<shared_str> names;
    LPCSTR list = READ_IF_EXISTS(pSettings, r_string, "nlc_cut_parts", key, "");
    string128 name;
    for (int i = 0, n = _GetItemCount(list); i < n; ++i)
        names.emplace_back(_GetItem(list, i, name));
    return names;
}

void CCustomMonster::nlc_cut_update()
{
    static const xr_vector<shared_str> parts[2] = {nlc_cut_list("bony"), nlc_cut_list("meaty")};
    IKinematics* K = Visual() ? Visual()->dcast_PKinematics() : nullptr;
    if (!K || getDestroy())
        return;
    bool cut[2]{};
    if (!g_Alive())
        for (u32 k = 0; k < 2; ++k)
            for (const shared_str& name : parts[k])
            {
                const u16 id = K->LL_BoneID(name);
                cut[k] |= id != BI_NONE && !K->LL_GetBoneVisible(id);
            }
    const bool was = m_nlc_cut;
    m_nlc_cut = cut[0] || cut[1];
    m_nlc_cut_meat = cut[1];
    K->nlc_set_stumps(m_nlc_cut);
    if (was != m_nlc_cut && !m_nlc_eaten && nlc_coat() == IRenderVisual::nlcWhole)
        nlc_skin_whole();
}

void CCustomMonster::nlc_burnt_look(float share, float heat)
{
    m_nlc_burnt = std::clamp(share, 0.f, 0.99f);
    m_nlc_burnt_heat = std::clamp(heat, 0.f, 1.f);
}

void CCustomMonster::nlc_burnt_update()
{
    if (m_nlc_burnt < 0.01f || m_nlc_eaten || m_nlc_frosted || !Visual() || getDestroy() || m_nlc_burnt_on == Visual())
        return;
    m_nlc_burnt_on = Visual();
    m_nlc_wet_on = nullptr;
    Visual()->nlc_set_eaten(IRenderVisual::nlcWhole); // out of a film
    Visual()->nlc_set_eaten(IRenderVisual::nlcBurnt);
}

void CCustomMonster::nlc_burnt_clear()
{
    if (m_nlc_burnt_on && m_nlc_burnt_on == Visual() && !m_nlc_eaten)
        nlc_skin_whole();
    m_nlc_burnt_on = nullptr;
    m_nlc_burnt = m_nlc_burnt_heat = 0.f;
}

void CCustomMonster::nlc_wet_in(float look, float dry, float film)
{
    m_nlc_wet.film = film;
    m_nlc_wet.want = look;
    m_nlc_wet.dry = std::max(dry, 1.f);
    m_nlc_wet.seen = Device.dwTimeGlobal;
}

float CCustomMonster::nlc_wet_out() const
{
    const SNlcWet& w = m_nlc_wet;
    if (!w.seen || Device.dwTimeGlobal - w.seen < 250 || w.want <= 0.f)
        return 0.f;
    return std::clamp(w.film * w.at / w.want, 0.f, 1.f);
}

void CCustomMonster::nlc_wet_update()
{
    SNlcWet& w = m_nlc_wet;
    if (!w.seen)
        return;
    const u32 now = Device.dwTimeGlobal;
    const float dt = w.step ? std::min(float(now - w.step) * 0.001f, 0.5f) : 0.f;
    w.step = now;
    if (now - w.seen < 700)
        w.at = w.want > w.at ? std::min(w.at + dt * 1.2f, w.want) : std::max(w.at - dt / w.dry, w.want);
    else
        w.at -= dt * w.top / w.dry;
    w.top = now - w.seen < 700 ? w.at : w.top;
    if (w.at <= 0.f && now - w.seen >= 700)
    {
        nlc_wet_clear();
        return;
    }
    if (m_nlc_eaten || m_nlc_frosted || m_nlc_burnt >= 0.01f || !Visual() || getDestroy() || m_nlc_wet_on == Visual())
        return;
    m_nlc_wet_on = Visual();
    Visual()->nlc_set_eaten(IRenderVisual::nlcWet);
}

void CCustomMonster::nlc_wet_clear()
{
    if (m_nlc_wet_on && m_nlc_wet_on == Visual() && !m_nlc_eaten)
        nlc_skin_whole();
    m_nlc_wet_on = nullptr;
    m_nlc_wet = {};
}

constexpr u32 NLC_COLD_CORPSE = 90000; // ms a frozen body stays frozen

static float nlc_cold_smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void CCustomMonster::nlc_cold_add(float points, float limit, u32 slow_ms, bool kills)
{
    const float from = nlc_cold_share(), now = nlc_cold_points() + points;
    m_nlc_cold.from = from;
    m_nlc_cold.limit = std::max(limit, 1.f);
    m_nlc_cold.points = kills ? m_nlc_cold.limit : std::min(now, m_nlc_cold.limit - 0.5f);
    m_nlc_cold.at = std::max(Device.dwTimeGlobal, 1u);
    m_nlc_cold.slow_ms = slow_ms;
    m_nlc_cold.hold = kills ? NLC_COLD_CORPSE : 30000;
    m_nlc_cold.fade = kills ? 20000 : 5000;
    m_nlc_cold.rise = 500;
}

void CCustomMonster::nlc_cold_stiffen(u32 ms, u16 killer, bool statue)
{
    if (nlc_cold_stiff())
        return;
    const float from = std::max(nlc_cold_time_k(), 0.2f);
    m_nlc_stiff.at = std::max(Device.dwTimeGlobal, 1u);
    m_nlc_stiff.to = m_nlc_stiff.at + std::max(ms, 1u);
    m_nlc_stiff.from = from;
    m_nlc_stiff.killer = killer;
    m_nlc_stiff.statue = statue;
    m_nlc_stiff.done = false;
    m_nlc_cold.rise = std::max(ms, 1u);
    nlc_on_stiffen();
}

// How much slower the cold makes it: from + by x its share for slow_ms, then a third of it for as long as it is cold
float CCustomMonster::nlc_cold_drag(float from, float by) const
{
    if (!m_nlc_cold.at)
        return 0.f;
    const float share = nlc_cold_share();
    if (share < 0.01f)
        return 0.f;
    const float left = (float(m_nlc_cold.slow_ms) - float(Device.dwTimeGlobal - m_nlc_cold.at)) / 1500.f;
    return (from + by * share) * std::min(share * 8.f, 1.f) * (0.35f + 0.65f * std::clamp(left, 0.f, 1.f));
}

// Of all clips, attacks and turning too. Never quite 0: the clips are divided by it in places
float CCustomMonster::nlc_cold_time_k() const
{
    const u32 now = Device.dwTimeGlobal;
    if (m_nlc_stiff.to)
    {
        const float left = now < m_nlc_stiff.to ? float(m_nlc_stiff.to - now) / float(m_nlc_stiff.to - m_nlc_stiff.at) : 0.f;
        return std::max(m_nlc_stiff.from * left * left, 0.02f);
    }
    const float chilled = 1.f - nlc_cold_drag(0.10f, 0.20f); // always less than its steps lose, so the feet do not slide
    if (m_nlc_grip_deadly && now < m_nlc_grip_until)
        return std::clamp(1.f - m_nlc_grip * std::min(float(m_nlc_grip_until - now) / 300.f, 1.f), 0.02f, chilled);
    return chilled;
}

float CCustomMonster::nlc_cold_points() const
{
    if (!m_nlc_cold.at)
        return 0.f;
    const u32 t = Device.dwTimeGlobal - m_nlc_cold.at;
    return t <= m_nlc_cold.hold ? m_nlc_cold.points : m_nlc_cold.points * (1.f - std::min(float(t - m_nlc_cold.hold) / float(m_nlc_cold.fade), 1.f));
}

float CCustomMonster::nlc_cold_share() const
{
    if (!m_nlc_cold.at)
        return 0.f;
    const float k = nlc_cold_smooth(0.f, float(m_nlc_cold.rise), float(Device.dwTimeGlobal - m_nlc_cold.at));
    return m_nlc_cold.from + (nlc_cold_points() / m_nlc_cold.limit - m_nlc_cold.from) * k;
}

// By its cold; in full at three quarters of what its kind can take, more is hardly ever seen alive. Anomalies and its own falls do not count
float CCustomMonster::nlc_cold_brittle(const SHit& H)
{
    if (!m_nlc_cold.at || !g_Alive() || H.power <= 0.f)
        return 1.f;
    static const float shots = std::clamp(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "frost_shots", 0.f), 0.f, 3.f),
                       blows = std::clamp(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "frost_blows", 0.f), 0.f, 3.f);
    float more = 0.f;
    switch (H.hit_type)
    {
    case ALife::eHitTypeFireWound:
    case ALife::eHitTypeWound: more = shots; break;
    case ALife::eHitTypeStrike:
    case ALife::eHitTypePhysicStrike:
        if (!H.who) // it ran into something
            return 1.f;
        [[fallthrough]];
    case ALife::eHitTypeExplosion: more = blows; break;
    }
    if (more <= 0.f || H.who == this || smart_cast<const CCustomZone*>(H.who) || smart_cast<const CCustomZone*>(Level().Objects.net_Find(H.weaponID)))
        return 1.f;
    const float k = 1.f + more * std::clamp(nlc_cold_share() / 0.75f, 0.f, 1.f);
    if (k > 1.02f && Device.dwTimeGlobal > m_nlc_brittle_log)
    {
        m_nlc_brittle_log = Device.dwTimeGlobal + 1000;
        nlc_zone_msg("~ [ice] [%s] is frosted: hit x%.2f", cName().c_str(), k);
    }
    return k;
}

bool CCustomMonster::nlc_cold_leaves() const { return m_nlc_cold.at && Device.dwTimeGlobal - m_nlc_cold.at > m_nlc_cold.hold; }

bool CCustomMonster::nlc_cold_through() const { return m_nlc_cold.at && !nlc_cold_leaves() && m_nlc_cold.points > m_nlc_cold.limit - 0.01f; }

bool CCustomMonster::nlc_cold_leave_now()
{
    if (!m_nlc_cold.at)
        return false;
    m_nlc_cold.hold = std::min(m_nlc_cold.hold, Device.dwTimeGlobal - m_nlc_cold.at);
    return true;
}

void CCustomMonster::nlc_cold_keep()
{
    if (m_nlc_cold.at)
        m_nlc_cold.hold = Device.dwTimeGlobal - m_nlc_cold.at + NLC_COLD_CORPSE;
}

// Its steps: 25 .. 60 % slower; what holds it while the ice cracks counts if it is stronger
float CCustomMonster::nlc_cold_speed_k() const
{
    float held = nlc_cold_time_k();
    if (m_nlc_stiff.to)
        return held;
    if (!m_nlc_grip_deadly && Device.dwTimeGlobal < m_nlc_grip_until)
        held = std::min(held, 1.f - m_nlc_grip * std::min(float(m_nlc_grip_until - Device.dwTimeGlobal) / 300.f, 1.f));
    return std::min(held, 1.f - nlc_cold_drag(0.25f, 0.35f));
}

void CCustomMonster::nlc_body_rime()
{
    const bool on = Actor() && Actor()->nlc_rime() != 0.f;
    IRenderVisual* const want = on && !getDestroy() ? Visual() : nullptr;
    if (m_nlc_frosted == want)
        return;
    if (Visual())
        Visual()->nlc_set_eaten(want ? IRenderVisual::nlcFrosted : IRenderVisual::nlcWhole);
    m_nlc_frosted = want;
    m_nlc_wet_on = nullptr; // rime wins, afterwards nlc_wet_update puts the film on again
}

void CCustomMonster::nlc_cold_update()
{
    if (nlc_visible_body(this)) // zones leave it alone ( CCustomZone::feel_touch_contact )
    {
        nlc_body_rime();
        if (const float film = Actor() ? Actor()->nlc_film_look() : 0.f; film > 0.01f) // Kisel's film on his own legs
            nlc_wet_in(film, 1.f);
        nlc_wet_update();
        return;
    }
    nlc_burnt_update();
    nlc_wet_update();
    if (!m_nlc_cold.at)
        return;
    CCharacterPhysicsSupport* support = character_physics_support();
    if (support)
        support->nlc_statue_wake();
    if (nlc_cold_stiff() && !m_nlc_stiff.done)
    {
        if (support && m_nlc_stiff.statue)
            support->nlc_statue_want(); // whatever kills it from now on
        if (Device.dwTimeGlobal >= m_nlc_stiff.to)
        {
            m_nlc_stiff.done = true;
            KillEntity(Level().Objects.net_Find(m_nlc_stiff.killer) ? m_nlc_stiff.killer : ID());
        }
    }
    if (nlc_cold_leaves())
    {
        if (support && !support->nlc_statue_thaw())
            m_nlc_cold.hold = Device.dwTimeGlobal - m_nlc_cold.at + 1000; // somebody drags the frozen body: it waits until he lets go
        else if (nlc_cold_points() <= 0.f)
        {
            nlc_cold_clear();
            return;
        }
    }
    nlc_vapour_update();
    if (m_nlc_eaten || !Visual() || m_nlc_frosted == Visual() || getDestroy())
        return;
    m_nlc_frosted = Visual();
    m_nlc_wet_on = nullptr; // rime wins
    m_nlc_burnt_on = nullptr;
    Visual()->nlc_set_eaten(IRenderVisual::nlcFrosted);
}

void CCustomMonster::nlc_vapour_stop(bool at_once)
{
    if (m_nlc_vapour)
    {
        if (at_once)
            CParticlesObject::Destroy(m_nlc_vapour);
        else if (m_nlc_vapour->IsPlaying())
            m_nlc_vapour->Stop(); // its last puffs still fade
    }
    if (m_nlc_vapour_haze)
    {
        if (at_once)
            nlc_haze_remove(ID());
        else
        {
            Fvector C = Position();
            if (Visual())
                XFORM().transform_tiny(C, Visual()->getVisData().sphere.P);
            nlc_haze_set(ID(), cName().c_str(), "haze_ice_body", C, 1.f, false);
        }
    }
    m_nlc_vapour_haze = false;
}

void CCustomMonster::nlc_vapour_leave()
{
    if (m_nlc_vapour_haze)
        nlc_haze_leave(ID(), 4.f);
    m_nlc_vapour_haze = false;
    CParticlesObject::SoftRelease(m_nlc_vapour, 2500); // its last puffs live 1.9 s
}

// Thin while it is only chilled, thick once it is frozen, gone with the cold ( docs/ANOMALY_VISUALS_DESIGN.md 5.12d )
void CCustomMonster::nlc_vapour_update()
{
    const float share = nlc_cold_share();
    const CCharacterPhysicsSupport* support = character_physics_support();
    if (share < 0.05f || (support && support->nlc_statue_gone()) || !Visual() || m_nlc_eaten || getDestroy() || H_Parent() || Device.vCameraPosition.distance_to_sqr(Position()) > _sqr(45.f))
    {
        nlc_vapour_stop(false);
        return;
    }
    const Fsphere& s = Visual()->getVisData().sphere;
    Fvector C;
    XFORM().transform_tiny(C, s.P);
    if (ps_ssfx_haze && ps_ssfx_haze_bodies)
    {
        if (m_nlc_vapour && m_nlc_vapour->IsPlaying())
            m_nlc_vapour->Stop();
        const float R = std::clamp(s.R * 1.05f, 0.45f, 2.2f);
        nlc_haze_set(ID(), cName().c_str(), "haze_ice_body", C, R, true);
        nlc_haze_shape(ID(), R, 0.f, 1.1f * (0.3f + 0.7f * std::max(0.f, share * 2.f - 1.f)) * std::min(share * 3.f, 1.f) / std::max(R, 0.8f), 0.f, 0.f);
        m_nlc_vapour_haze = true;
        if (Device.dwTimeGlobal >= m_nlc_vapour_sun) // is it in the sun? as CCustomZone::nlc_haze_update
        {
            m_nlc_vapour_sun = Device.dwTimeGlobal + 700 + (ID() % 7) * 20;
            Fvector dir = g_pGamePersistent->Environment().CurrentEnv->sun_dir;
            dir.invert();
            float vis = 0.f;
            if (dir.y > 0.02f)
            {
                dir.normalize();
                vis = Level().ObjectSpace.RayTest(C, dir, 100.f, collide::rqtStatic, nullptr, this) ? 0.f : 1.f;
            }
            nlc_haze_sun(ID(), vis);
        }
        return;
    }
    if (m_nlc_vapour_haze)
        nlc_vapour_stop(false);
    const bool thick = share > 0.65f;
    if (m_nlc_vapour && thick != m_nlc_vapour_thick)
        CParticlesObject::Destroy(m_nlc_vapour);
    if (!m_nlc_vapour)
        m_nlc_vapour = CParticlesObject::Create(thick ? "nlc\\ice_vapour" : "nlc\\ice_vapour_thin", FALSE);
    m_nlc_vapour_thick = thick;
    Fmatrix M;
    M.identity();
    M.c = C;
    if (!m_nlc_vapour->IsPlaying())
    {
        m_nlc_vapour->UpdateParent(M, {});
        m_nlc_vapour->Play(false);
    }
    else
        m_nlc_vapour->UpdateParent(M, {});
}

void CCustomMonster::nlc_cold_clear()
{
    nlc_vapour_stop(true);
    m_nlc_cold = {};
    m_nlc_stiff = {};
    m_nlc_grip_deadly = false;
    if (m_nlc_frosted && m_nlc_frosted == Visual() && !m_nlc_eaten)
        nlc_skin_whole();
    m_nlc_frosted = nullptr;
}

bool CCustomMonster::nlc_eat_start(float seconds, Fvector& ground, bool dry)
{
    if (m_nlc_eaten || g_Alive() || H_Parent() || !Visual() || getDestroy())
        return false;
    if (CCharacterPhysicsSupport* support = character_physics_support(); support && !support->nlc_statue_thaw())
        return false;
    nlc_cold_clear();
    nlc_wet_clear();
    nlc_burnt_clear();
    LPCSTR bones = READ_IF_EXISTS(pSettings, r_string, cNameSect(), "nlc_eaten_skeleton", "");
    m_nlc_eaten = xr_new<CNlcEatenBody>(*this, bones, seconds, !!READ_IF_EXISTS(pSettings, r_bool, cNameSect(), "nlc_eaten_pose", false), dry);
    ground = m_nlc_eaten->ground();
    m_nlc_eaten_usable = nonscript_usable();
    if (!cast_stalker()) // no search window on a body that will be gone; the scripts' harvest does not need it. A stalker's: CActor::UpdateCL and OpenInvBox
        set_nonscript_usable(false);
    return true;
}

bool CCustomMonster::nlc_eat_step(float dt) { return m_nlc_eaten && m_nlc_eaten->step(dt); }

void CCustomMonster::nlc_eat_stop()
{
    if (m_nlc_eaten && m_nlc_eaten_usable)
        set_nonscript_usable(true);
    xr_delete(m_nlc_eaten);
    if (m_nlc_cut && Visual() && !getDestroy())
        nlc_skin_whole();
}

float CCustomMonster::nlc_eat_at() const { return m_nlc_eaten ? m_nlc_eaten->at() : -1.f; }

float CCustomMonster::nlc_flesh_gone() const { return m_nlc_eaten ? m_nlc_eaten->flesh_gone() : 0.f; }

bool CCustomMonster::nlc_eat_bones(CPhysicsShellHolder& bones, SNlcCrumble& c) { return m_nlc_eaten && m_nlc_eaten->take(bones, c); }
