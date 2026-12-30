#include "stdafx.h"
#include "alife_space.h"
#include "hit.h"
#include "PHDestroyable.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"
#include "CustomMonster.h"
#include "PhysicsShell.h"
#include "..\Include/xrRender/KinematicsAnimated.h"
#include "Actor.h"
#include "CustomZone.h"
#include "Extendedgeom.h"
#include "Physics.h"
#include "level.h"
#include "PHActivationShape.h"
#include "IKLimbsController.h"
#include "PHCapture.h"
#include "PHCollideValidator.h"
#include "ai/stalker/ai_stalker.h"
#include "interactive_motion.h"
#include "animation_movement_controller.h"

// const float default_hinge_friction = 5.f;//gray_wolf comment
#ifdef DEBUG
#include "PHDebug.h"
#endif // DEBUG

#include "../xr_3da/device.h"
#include "ParticlesObject.h" // NLC: a frozen body
#include "PHDynamicData.h"
#include "script_engine.h"
#include "script_game_object.h"
#include "ai_space.h"
#include "HUDManager.h"
#include "UIGameSP.h"
#include "ui/UICarBodyWnd.h"

extern float nlc_sky_share(const Fvector& at); // Layers/xrRender/LightTrack.cpp

//#define USE_SMART_HITS
#define USE_IK
constexpr float IK_CALC_DIST = 100.f;
constexpr float IK_ALWAYS_CALC_DIST = 20.f;

void NodynamicsCollide(bool& do_colide, bool bo1, dContact& c, SGameMtl* /*material_1*/, SGameMtl* /*material_2*/)
{
    dBodyID body1 = dGeomGetBody(c.geom.g1);
    dBodyID body2 = dGeomGetBody(c.geom.g2);
    if (!body1 || !body2 || (dGeomUserDataHasCallback(c.geom.g1, NodynamicsCollide) && dGeomUserDataHasCallback(c.geom.g2, NodynamicsCollide)))
        return;
    do_colide = false;
}

void OnCharacterContactInDeath(bool& do_colide, bool bo1, dContact& c, SGameMtl* /*material_1*/, SGameMtl* /*material_2*/)
{
    dSurfaceParameters& surface = c.surface;
    CCharacterPhysicsSupport* l_character_physic_support = 0;
    if (bo1)
    {
        l_character_physic_support = (CCharacterPhysicsSupport*)retrieveGeomUserData(c.geom.g1)->callback_data;
    }
    else
    {
        l_character_physic_support = (CCharacterPhysicsSupport*)retrieveGeomUserData(c.geom.g2)->callback_data;
    }

    surface.mu = l_character_physic_support->m_curr_skin_friction_in_death;

    if (l_character_physic_support->nlc_statue()) // NLC: whoever runs into a frozen body knocks it over
    {
        const dGeomID g = bo1 ? c.geom.g2 : c.geom.g1;
        const dxGeomUserData* data = retrieveGeomUserData(g);
        if (data && data->ph_ref_object && l_character_physic_support->nlc_statue_touched(g, smart_cast<CEntityAlive*>(data->ph_ref_object)))
            return;
    }

    // NLC: corpses_collision_actor_only, living NPCs and mutants pass through corpses, the player and other bodies do not
    if (Core.Features.test(xrCore::Feature::corpses_collision_actor_only))
    {
        const dxGeomUserData* other = retrieveGeomUserData(bo1 ? c.geom.g2 : c.geom.g1);
        if (other && other->ph_ref_object && !smart_cast<CActor*>(other->ph_ref_object))
        {
            const CEntityAlive* entity = smart_cast<CEntityAlive*>(other->ph_ref_object);
            if (entity && entity->g_Alive())
                do_colide = false;
        }
    }
}

IC bool is_imotion(interactive_motion* im) { return im && im->is_enabled(); }

CCharacterPhysicsSupport::~CCharacterPhysicsSupport()
{
    set_collision_hit_callback(nullptr);
    if (m_flags.test(fl_skeleton_in_shell))
    {
        if (m_physics_skeleton)
            m_physics_skeleton->Deactivate();
        xr_delete(m_physics_skeleton); //! b_skeleton_in_shell
    }
    xr_delete(m_PhysicMovementControl);
    VERIFY(!m_interactive_motion);
}

CCharacterPhysicsSupport::CCharacterPhysicsSupport(EType atype, CEntityAlive* aentity)
    : m_pPhysicsShell(aentity->PPhysicsShell()), m_EntityAlife(*aentity), mXFORM(aentity->XFORM()), m_ph_sound_player(aentity), m_interactive_motion(0)
{
    m_PhysicMovementControl = xr_new<CPHMovementControl>(aentity);
    m_flags.assign(0);
    m_eType = atype;
    m_eState = esAlive;
    // b_death_anim_on					= false;
    m_flags.set(fl_death_anim_on, FALSE);
    m_pPhysicsShell = NULL;
    // m_saved_impulse					= 0.f;
    m_physics_skeleton = NULL;
    // b_skeleton_in_shell				= false;
    m_flags.set(fl_skeleton_in_shell, FALSE);
    m_shot_up_factor = 0.f;
    m_after_death_velocity_factor = 1.f;
    m_ik_controller = NULL;
    m_BonceDamageFactor = 1.f;
    m_collision_hit_callback = NULL;
    m_Pred_Time = 0.0;
    m_was_wounded = false;
    switch (atype)
    {
    case etActor:
        m_PhysicMovementControl->AllocateCharacterObject(CPHMovementControl::actor);
        m_PhysicMovementControl->SetRestrictionType(CPHCharacter::rtActor);
        break;
    case etStalker:
        m_PhysicMovementControl->AllocateCharacterObject(CPHMovementControl::ai);
        m_PhysicMovementControl->SetRestrictionType(CPHCharacter::rtStalker);
        m_PhysicMovementControl->SetActorMovable(false);
        break;
    case etBitting: m_PhysicMovementControl->AllocateCharacterObject(CPHMovementControl::ai);
    }
};

void CCharacterPhysicsSupport::SetRemoved()
{
    m_nlc_statue = {}; // NLC
    m_ph_sound_player.m_nlc_volume = 1.f;
    m_eState = esRemoved;
    if (m_flags.test(fl_skeleton_in_shell)) // b_skeleton_in_shell
    {
        if (m_pPhysicsShell->isEnabled())
        {
            m_EntityAlife.processing_deactivate();
        }
        m_pPhysicsShell->Deactivate();
        xr_delete(m_pPhysicsShell);
    }
    else
    {
        if (m_physics_skeleton)
            m_physics_skeleton->Deactivate();
        xr_delete(m_physics_skeleton);
        m_EntityAlife.processing_deactivate();
    }
}

void CCharacterPhysicsSupport::in_Load(LPCSTR section)
{
    skel_airr_ang_factor = pSettings->r_float(section, "ph_skeleton_airr_ang_factor");
    skel_airr_lin_factor = pSettings->r_float(section, "ph_skeleton_airr_lin_factor");
    hinge_force_factor1 = pSettings->r_float(section, "ph_skeleton_hinger_factor1");
    skel_ddelay = pSettings->r_float(section, "ph_skeleton_ddelay");
    skel_remain_time = skel_ddelay;
    skel_fatal_impulse_factor = pSettings->r_float(section, "ph_skel_fatal_impulse_factor");
    // gray_wolf>Читаем из ltx параметры для поддержки изменяющегося трения у персонажей во время смерти
    skeleton_skin_ddelay = pSettings->r_float(section, "ph_skeleton_skin_ddelay");
    skeleton_skin_remain_time = skeleton_skin_ddelay;
    skeleton_skin_friction_start = pSettings->r_float(section, "ph_skeleton_skin_friction_start");
    skeleton_skin_friction_end = pSettings->r_float(section, "ph_skeleton_skin_friction_end");
    character_have_wounded_state = pSettings->r_bool(section, "ph_character_have_wounded_state");
    skeleton_skin_ddelay_after_wound = pSettings->r_float(section, "ph_skeleton_skin_ddelay_after_wound");
    skeleton_skin_remain_time_after_wound = skeleton_skin_ddelay_after_wound;
    pelvis_factor_low_pose_detect = pSettings->r_float(section, "ph_pelvis_factor_low_pose_detect");

    // gray_wolf<
    if (pSettings->line_exist(section, "ph_skel_shot_up_factor"))
        m_shot_up_factor = pSettings->r_float(section, "ph_skel_shot_up_factor");
    if (pSettings->line_exist(section, "ph_after_death_velocity_factor"))
        m_after_death_velocity_factor = pSettings->r_float(section, "ph_after_death_velocity_factor");
    m_flags.set(fl_specific_bonce_demager, TRUE);
    if (pSettings->line_exist(section, "bonce_damage_factor"))
    {
        m_BonceDamageFactor = pSettings->r_float(section, "bonce_damage_factor_for_objects");
    }
    else
    {
        m_BonceDamageFactor = pSettings->r_float("collision_damage", "bonce_damage_factor_for_objects");
    }
    CPHDestroyable::Load(section);
}

void CCharacterPhysicsSupport::in_NetSpawn(CSE_Abstract* e)
{
    if (m_EntityAlife.use_simplified_visual())
    {
        m_flags.set(fl_death_anim_on, TRUE);
        IKinematics* ka = smart_cast<IKinematics*>(m_EntityAlife.Visual());
        VERIFY(ka);
        ka->CalculateBones_Invalidate();
        ka->CalculateBones();
        CollisionCorrectObjPos(m_EntityAlife.Position());
        m_pPhysicsShell = P_build_Shell(&m_EntityAlife, false);
        ka->CalculateBones_Invalidate();
        ka->CalculateBones();
        return;
    }

    CPHDestroyable::Init(); // this zerows colbacks !!;
    IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(m_EntityAlife.Visual());
    m_death_anims.setup(ka, m_EntityAlife.cNameSect().c_str(), pSettings);
    if (!m_EntityAlife.g_Alive())
    {
        if (m_eType == etStalker)
            ka->PlayCycle("waunded_1_idle_0");
        else
            ka->PlayCycle("death_init");
    }
    else if (!m_EntityAlife.animation_movement_controlled())
    {
        ka->PlayCycle("death_init"); ///непонятно зачем это вообще надо запускать
                                     ///этот хак нужен, потому что некоторым монстрам
                                     ///анимация после спона, может быть вообще не назначена
    }
    ka->dcast_PKinematics()->CalculateBones_Invalidate();
    ka->dcast_PKinematics()->CalculateBones();

    CPHSkeleton::Spawn(e);
    movement()->EnableCharacter();
    movement()->SetPosition(m_EntityAlife.Position());
    movement()->SetVelocity(0, 0, 0);
    if (m_eType != etActor)
    {
        m_flags.set(fl_specific_bonce_demager, TRUE);
        m_BonceDamageFactor = 1.f;
    }
    if (Type() == etStalker)
    {
        m_hit_animations.SetupHitMotions(*smart_cast<IKinematicsAnimated*>(m_EntityAlife.Visual()));
    }
    anim_mov_state.init();

    anim_mov_state.active = m_EntityAlife.animation_movement_controlled();
}

void CCharacterPhysicsSupport::CreateCharacter()
{
    // if( m_eType == etBitting )
    // return;
    if (m_PhysicMovementControl->CharacterExist())
        return;
    CollisionCorrectObjPos(m_EntityAlife.Position(), true);
    m_PhysicMovementControl->CreateCharacter();
    m_PhysicMovementControl->SetPhysicsRefObject(&m_EntityAlife);
    m_PhysicMovementControl->SetPosition(m_EntityAlife.Position());
}
void CCharacterPhysicsSupport::SpawnInitPhysics(CSE_Abstract* e)
{
    // if(!m_physics_skeleton)CreateSkeleton(m_physics_skeleton);

    if (m_EntityAlife.g_Alive())
    {
#ifdef DEBUG
        if (ph_dbg_draw_mask1.test(ph_m1_DbgTrackObject) && _stricmp(PH_DBG_ObjectTrack(), *m_EntityAlife.cName()) == 0)
        {
            Msg("CCharacterPhysicsSupport::SpawnInitPhysics obj %s before collision correction %f,%f,%f", PH_DBG_ObjectTrack(), m_EntityAlife.Position().x,
                m_EntityAlife.Position().y, m_EntityAlife.Position().z);
        }
#endif
#ifdef USE_IK
        if (etStalker == m_eType || etActor == m_eType ||
            (m_EntityAlife.Visual()->dcast_PKinematics()->LL_UserData() && m_EntityAlife.Visual()->dcast_PKinematics()->LL_UserData()->section_exist("ik")))
            CreateIKController();
#endif
        if (!m_EntityAlife.animation_movement_controlled())
            CreateCharacter();
#ifdef DEBUG
        if (ph_dbg_draw_mask1.test(ph_m1_DbgTrackObject) && _stricmp(PH_DBG_ObjectTrack(), *m_EntityAlife.cName()) == 0)
        {
            Msg("CCharacterPhysicsSupport::SpawnInitPhysics obj %s after collision correction %f,%f,%f", PH_DBG_ObjectTrack(), m_EntityAlife.Position().x,
                m_EntityAlife.Position().y, m_EntityAlife.Position().z);
        }
#endif
        // m_PhysicMovementControl.SetMaterial( )
    }
    else
    {
        ActivateShell(NULL);
    }
}
void CCharacterPhysicsSupport::in_NetDestroy()
{
    m_PhysicMovementControl->DestroyCharacter();

    if (m_physics_skeleton)
    {
        m_physics_skeleton->Deactivate();
        xr_delete(m_physics_skeleton);
    }
    if (m_pPhysicsShell)
    {
        m_pPhysicsShell->Deactivate();
        xr_delete(m_pPhysicsShell);
    }

    m_flags.set(fl_skeleton_in_shell, FALSE);
    m_nlc_statue = {}; // NLC
    m_ph_sound_player.m_nlc_volume = 1.f;
    CPHSkeleton::RespawnInit();
    CPHDestroyable::RespawnInit();
    m_eState = esAlive;
    xr_delete(m_interactive_motion);
    destroy_animation_collision();
    DestroyIKController();
}

void CCharacterPhysicsSupport::in_NetSave(NET_Packet& P) { CPHSkeleton::SaveNetState(P); }

void CCharacterPhysicsSupport::in_Init()
{
    // b_death_anim_on					= false;
    // m_pPhysicsShell					= NULL;
    // m_saved_impulse					= 0.f;
}

void CCharacterPhysicsSupport::in_shedule_Update(u32 DT)
{
    // CPHSkeleton::Update(DT);
    if (!m_EntityAlife.use_simplified_visual())
        CPHDestroyable::SheduleUpdate(DT);
    else if (m_pPhysicsShell && m_pPhysicsShell->isFullActive() && !m_pPhysicsShell->isEnabled())
    {
        m_EntityAlife.deactivate_physics_shell();
    }
    movement()->in_shedule_Update(DT);

#if 0
	if( anim_mov_state.active )
	{
		DBG_OpenCashedDraw( );
		DBG_DrawMatrix( mXFORM, 0.5f );
		DBG_ClosedCashedDraw( 5000 );
	}
#endif
}

#ifdef DEBUG
string64 sdbg_stalker_death_anim = "none";
LPSTR dbg_stalker_death_anim = sdbg_stalker_death_anim;
BOOL b_death_anim_velocity = TRUE;
#endif

BOOL g_bCopDeathAnim = TRUE;

const float cmp_angle = M_PI / 10.f;
const float cmp_ldisp = 0.1f;
IC bool cmp(const Fmatrix& f0, const Fmatrix& f1)
{
    Fmatrix if0;
    if0.invert(f0);
    Fmatrix cm;
    cm.mul_43(if0, f1);

    Fvector ax;
    float ang;
    Fquaternion q;
    q.set(cm);
    q.get_axis_angle(ax, ang);

    return ang < cmp_angle && cm.c.square_magnitude() < cmp_ldisp * cmp_ldisp;
}

bool is_similar(const Fmatrix& m0, const Fmatrix& m1, float param)
{
    Fmatrix tmp1;
    tmp1.invert(m0);
    Fmatrix tmp2;
    tmp2.mul(tmp1, m1);
    Fvector ax;
    float ang;
    Fquaternion q;
    q.set(tmp2);
    q.get_axis_angle(ax, ang);
    return _abs(ang) < M_PI / 2.f;
    /*
    return  fsimilar(tmp2._11,1.f,param)&&
            fsimilar(tmp2._22,1.f,param)&&
            fsimilar(tmp2._33,1.f,param)&&
            fsimilar(tmp2._41,0.f,param)&&
            fsimilar(tmp2._42,0.f,param)&&
            fsimilar(tmp2._43,0.f,param);
            */
    /*
            fsimilar(tmp2._12,0.f,param)&&
            fsimilar(tmp2._13,0.f,param)&&
            fsimilar(tmp2._21,0.f,param)&&
            fsimilar(tmp2._23,0.f,param)&&
            fsimilar(tmp2._31,0.f,param)&&
            fsimilar(tmp2._32,0.f,param)&&
            fsimilar(tmp2._41,0.f,param)&&
            fsimilar(tmp2._42,0.f,param)&&
            fsimilar(tmp2._43,0.f,param);
            */
}

#include "stalker_movement_manager.h"

void CCharacterPhysicsSupport::KillHit(SHit& H)
{
    TestForWounded();
    Fmatrix prev_pose;
    prev_pose.set(mXFORM);
    ActivateShell(H.who);

#ifdef DEBUG
    if (Type() == etStalker && xr_strcmp(dbg_stalker_death_anim, "none") != 0)
    {
        if (cmp(prev_pose, mXFORM))
        {
            xr_delete(m_interactive_motion);
            if (b_death_anim_velocity)
                m_interactive_motion = xr_new<imotion_velocity>();
            else
                m_interactive_motion = xr_new<imotion_position>();
            m_interactive_motion->setup(dbg_stalker_death_anim, m_pPhysicsShell);
        }
    }
#endif

    // NLC: some killers (pseudogiant stomp) throw the body instead of playing a death animation
    CGameObject* killer = smart_cast<CGameObject*>(H.who);
    const CCustomMonster* killer_monster = killer ? killer->cast_custom_monster() : nullptr;
    // NLC: the actor's kick (the only user of eHitTypePhysicStrike) throws the body too: a death animation would take
    // 90 % of its impulse and the body would collapse on the spot
    const bool kick_kill = H.type() == ALife::eHitTypePhysicStrike;
    const bool ragdoll_kill = kick_kill || ((H.type() == ALife::eHitTypeStrike || H.type() == ALife::eHitTypeExplosion) && killer_monster && killer_monster->nlc_kill_hit_ragdoll());

    if (g_bCopDeathAnim && !ragdoll_kill)
    {
        float hit_angle = 0;
        MotionID m = m_death_anims.motion(m_EntityAlife, H, hit_angle);

        CAI_Stalker* const holder = m_EntityAlife.cast_stalker();
        if (holder && (holder->wounded())) //  || holder->movement().current_params().cover()
            m = MotionID();

        if (m.valid())
        {
            xr_delete(m_interactive_motion);
            m_interactive_motion = xr_new<imotion_position>();
            m_interactive_motion->setup(m, m_pPhysicsShell);

            H.impulse *= 0.1f;
        }
    }

    if (!m_was_wounded)
    {
        H.impulse *= (H.type() == ALife::eHitTypeExplosion ? 1.f : skel_fatal_impulse_factor);
    }

    if (is_imotion(m_interactive_motion))
        m_interactive_motion->play(m_pPhysicsShell);

    if (!is_imotion(m_interactive_motion))
        m_flags.set(fl_block_hit, TRUE);
}

void CCharacterPhysicsSupport::in_Hit(SHit& H, bool is_killing)
{
    if (m_EntityAlife.use_simplified_visual())
        return;
    if (m_nlc_statue.on)
    {
        nlc_statue_hit(H);
        return;
    }
    if (m_flags.test(fl_block_hit))
    {
        VERIFY(!m_EntityAlife.g_Alive());
        if (Device.dwTimeGlobal - m_EntityAlife.GetLevelDeathTime() >= 2000)
            m_flags.set(fl_block_hit, FALSE);
        else
            return;
    }

    is_killing = is_killing || (m_eState == esAlive && !m_EntityAlife.g_Alive());
    if (m_EntityAlife.g_Alive() && is_killing && H.type() == ALife::eHitTypeExplosion && H.power > 70.f)
        CPHDestroyable::Destroy();

    if ((!m_EntityAlife.g_Alive() || is_killing) && !fis_zero(m_shot_up_factor) && H.type() != ALife::eHitTypeExplosion)
    {
        H.dir.y += m_shot_up_factor;
        H.dir.normalize();
    }

    if (!m_pPhysicsShell && is_killing)
    {
        if (nlc_statue_make()) // NLC
            return;
        KillHit(H);
    }

    if (!(m_pPhysicsShell && m_pPhysicsShell->isActive()))
    {
        if (!is_killing && m_EntityAlife.g_Alive())
            m_PhysicMovementControl->ApplyHit(H.dir, H.impulse, H.type());

#ifdef USE_SMART_HITS
        if (Type() == etStalker)
        {
            m_hit_animations.PlayHitMotion(dir, p_in_object_space, element, m_EntityAlife);
        }
#endif // USE_SMART_HITS
    }
    else
        m_pPhysicsShell->applyHit(H.p_in_bone_space, H.dir, H.impulse * m_EntityAlife.m_nlc_ph_hit_k, H.boneID, H.type()); // NLC flytrap: slowed time
}

IC void CCharacterPhysicsSupport::UpdateDeathAnims()
{
    VERIFY(m_pPhysicsShell->isFullActive());

    if (!m_flags.test(fl_death_anim_on) && !is_imotion(m_interactive_motion)) //! m_flags.test(fl_use_death_motion)//!b_death_anim_on&&m_pPhysicsShell->isFullActive()
    {
        smart_cast<IKinematicsAnimated*>(m_EntityAlife.Visual())->PlayCycle("death_init");
        m_flags.set(fl_death_anim_on, TRUE);
    }
}

void CCharacterPhysicsSupport::in_UpdateCL()
{
    if (m_eState == esRemoved)
    {
        return;
    }
    update_animation_collision();
    CalculateTimeDelta();
    if (m_pPhysicsShell && m_nlc_statue.on)
        nlc_statue_update(); // NLC
    else if (m_pPhysicsShell)
    {
        VERIFY(m_pPhysicsShell->isFullActive());
        m_pPhysicsShell->SetRagDoll(); //Теперь шела относиться к классу объектов cbClassRagDoll

        if (!is_imotion(m_interactive_motion)) //! m_flags.test(fl_use_death_motion)
            m_pPhysicsShell->InterpolateGlobalTransform(&mXFORM);
        else
            m_interactive_motion->update(m_pPhysicsShell);

        UpdateDeathAnims();
        UpdateFrictionAndJointResistanse();
    }
    else if (!m_EntityAlife.g_Alive() && !m_EntityAlife.use_simplified_visual())
    {
        if (!nlc_statue_make()) // NLC
        {
            ActivateShell(NULL);
            m_PhysicMovementControl->DestroyCharacter();
        }
    }
    else if (ik_controller())
    {
        CFrustum& view_frust = ::Render->ViewBase;
        vis_data& vis = m_EntityAlife.Visual()->getVisData();
        Fvector p;

        m_EntityAlife.XFORM().transform_tiny(p, vis.sphere.P);

        float dist = Device.vCameraPosition.distance_to(p);

        if (dist < IK_CALC_DIST)
        {
            if (view_frust.testSphere_dirty(p, vis.sphere.R) || dist < IK_ALWAYS_CALC_DIST)
            {
                ik_controller()->Update();
            }
        }
    }

#ifdef DEBUG
    if (Type() == etStalker && ph_dbg_draw_mask1.test(phDbgHitAnims))
    {
        Fmatrix m;
        m_hit_animations.GetBaseMatrix(m, m_EntityAlife);
        DBG_DrawMatrix(m, 1.5f);
        /*
                IKinematicsAnimated	*K = smart_cast<IKinematicsAnimated*>(m_EntityAlife.Visual());
                u16 hb = K->LL_BoneID("bip01_head");
                u16 pb = K->LL_GetBoneRoot();
                u16 nb = K->LL_BoneID("bip01_neck");
                u16 eb = K->LL_BoneID("eye_right");
                Fmatrix &mh  = K->LL_GetTransform(hb);
                Fmatrix &mp  = K->LL_GetTransform(pb);
                Fmatrix &me	 = K->LL_GetTransform(eb);
                Fmatrix &mn	 = K->LL_GetTransform(nb);
                float d = DET(mh);
                if(Fvector().sub(mh.c,mp.c).magnitude() < 0.3f||d<0.7 )//|| Fvector().sub(me.c,mn.c) < 0.5
                {

                    K->CalculateBones_Invalidate();
                    K->CalculateBones();
                    ;
                }
        */
    }
#endif
}

void CCharacterPhysicsSupport::CreateSkeleton(CPhysicsShell*& pShell)
{
    R_ASSERT2(!pShell, "pShell already initialized!!");
    if (!m_EntityAlife.Visual())
        return;
#ifdef DEBUG
    CTimer t;
    t.Start();
#endif
    pShell = P_create_Shell();
    pShell->preBuild_FromKinematics(smart_cast<IKinematics*>(m_EntityAlife.Visual()));
    pShell->mXFORM.set(mXFORM);
    pShell->SetAirResistance(skel_airr_lin_factor, skel_airr_ang_factor);
    pShell->SmoothElementsInertia(0.3f);
    pShell->set_PhysicsRefObject(&m_EntityAlife);
    SAllDDOParams disable_params;
    disable_params.Load(smart_cast<IKinematics*>(m_EntityAlife.Visual())->LL_UserData());
    pShell->set_DisableParams(disable_params);

    pShell->Build();
#ifdef DEBUG
    Msg("shell for %s[%d] created in %f ms", *m_EntityAlife.cName(), m_EntityAlife.ID(), t.GetElapsed_sec() * 1000.f);
#endif
}
void CCharacterPhysicsSupport::CreateSkeleton()
{
    if (m_pPhysicsShell)
        return;
    Fvector velocity;
    m_PhysicMovementControl->GetCharacterVelocity(velocity);
    m_PhysicMovementControl->GetDeathPosition(m_EntityAlife.Position());
    m_PhysicMovementControl->DestroyCharacter();
    if (!m_EntityAlife.Visual())
        return;
    m_pPhysicsShell = P_create_Shell();
    m_pPhysicsShell->build_FromKinematics(smart_cast<IKinematics*>(m_EntityAlife.Visual()));
    m_pPhysicsShell->mXFORM.set(mXFORM);
    m_pPhysicsShell->SetAirResistance(skel_airr_lin_factor, skel_airr_ang_factor);
    m_pPhysicsShell->set_PhysicsRefObject(&m_EntityAlife);
    SAllDDOParams disable_params;
    disable_params.Load(smart_cast<IKinematics*>(m_EntityAlife.Visual())->LL_UserData());
    m_pPhysicsShell->set_DisableParams(disable_params);
    m_pPhysicsShell->set_JointResistance(0.f);
    m_pPhysicsShell->Activate(true);
    velocity.mul(1.25f * m_after_death_velocity_factor);
    m_pPhysicsShell->set_LinearVel(velocity);
    smart_cast<IKinematics*>(m_EntityAlife.Visual())->CalculateBones();
    // b_death_anim_on=false;
    m_flags.set(fl_death_anim_on, FALSE);
    m_eState = esDead;
}
bool CCharacterPhysicsSupport::DoCharacterShellCollide()
{
    if (m_eType == etStalker)
    {
        CAI_Stalker* OBJ = smart_cast<CAI_Stalker*>(&m_EntityAlife);
        VERIFY(OBJ);
        return !OBJ->wounded();
    }
    return true;
}
void CCharacterPhysicsSupport::CollisionCorrectObjPos(const Fvector& start_from, bool character_create /*=false*/)
{
    Fvector shift;
    shift.sub(start_from, m_EntityAlife.Position());

    Fbox box;
    if (character_create)
        box.set(movement()->Box());
    else
        box.set(m_EntityAlife.BoundingBox());
    Fvector vbox;
    Fvector activation_pos;
    box.get_CD(activation_pos, vbox);
    shift.add(activation_pos);
    vbox.mul(2.f);
    activation_pos.add(shift, m_EntityAlife.Position());
    CPHActivationShape activation_shape;
    activation_shape.Create(activation_pos, vbox, &m_EntityAlife);
    if (!DoCharacterShellCollide() && !character_create)
    {
        CPHCollideValidator::SetCharacterClassNotCollide(activation_shape);
    }
    activation_shape.Activate(vbox, 1, 1.f, M_PI / 8.f);
    m_EntityAlife.Position().sub(activation_shape.Position(), shift);
    activation_shape.Destroy();
}

void CCharacterPhysicsSupport::set_movement_position(const Fvector& pos)
{
    VERIFY(movement());

    CollisionCorrectObjPos(pos, true);

    movement()->SetPosition(m_EntityAlife.Position());
}

void CCharacterPhysicsSupport::ActivateShell(CObject* who)
{

    DestroyIKController();

    destroy_animation_collision();

    IKinematics* K = smart_cast<IKinematics*>(m_EntityAlife.Visual());

    // animation movement controller issues
    bool anim_mov_ctrl = m_EntityAlife.animation_movement_controlled();
    CBoneInstance& BR = K->LL_GetBoneInstance(K->LL_GetBoneRoot());
    Fmatrix start_xform;
    start_xform.identity();
    CBlend* anim_mov_blend = 0;
    // float	blend_time = 0;
    if (anim_mov_ctrl)
    {
        m_EntityAlife.animation_movement()->ObjStartXform(start_xform);
        anim_mov_blend = m_EntityAlife.animation_movement()->ControlBlend();
        /*
        VERIFY( anim_mov_blend->blend_state() != CBlend::eFREE_SLOT );
        anim_mov_blend->timeCurrent -= 2 * Device.fTimeDelta * anim_mov_blend->speed;
        blend_time = anim_mov_blend->timeCurrent;
        anim_mov_blend->playing = true;

        K->CalculateBones_Invalidate( );
        K->CalculateBones	();
        anim_mov_blend->playing = false;
        */
        m_EntityAlife.destroy_anim_mov_ctrl();
        BR.set_callback_overwrite(TRUE);
    }
    //

    if (!m_physics_skeleton)
        CreateSkeleton(m_physics_skeleton);

    if (m_eType == etActor)
    {
        CActor* A = smart_cast<CActor*>(&m_EntityAlife);
        R_ASSERT2(A, "not an actor has actor type");
        if (A->Holder())
            return;
        if (m_eState == esRemoved)
            return;
    }

//////////////////////this needs to evaluate object box//////////////////////////////////////////////////////
    for (u16 I = K->LL_BoneCount(); I > 0;)
        K->LL_GetBoneInstance(--I).reset_callback();

    if (anim_mov_ctrl) // we do not whant to move by long animation in root
        BR.set_callback_overwrite(TRUE);

    K->CalculateBones_Invalidate();
    K->CalculateBones();
    ////////////////////////////////////////////////////////////////////////////
    if (m_pPhysicsShell)
        return;
    Fvector velocity;
    m_PhysicMovementControl->GetCharacterVelocity(velocity);
    velocity.mul(1.3f);
    Fvector dp, start;
    start.set(m_EntityAlife.Position());
    if (!m_PhysicMovementControl->CharacterExist())
        dp.set(m_EntityAlife.Position());
    else
        m_PhysicMovementControl->GetDeathPosition(dp);
    m_PhysicMovementControl->DestroyCharacter();

    CollisionCorrectObjPos(dp);

    // shell create
    R_ASSERT2(m_physics_skeleton, "No skeleton created!!");
    m_pPhysicsShell = m_physics_skeleton;
    m_physics_skeleton = NULL;
    m_pPhysicsShell->set_Kinematics(K);
    m_pPhysicsShell->RunSimulation();
    m_pPhysicsShell->mXFORM.set(mXFORM);
    m_pPhysicsShell->SetCallbacks(m_pPhysicsShell->GetBonesCallback());
    //

    if (anim_mov_ctrl) // we do not whant to move by long animation in root
        BR.set_callback_overwrite(TRUE);

    // set shell params
    if (!smart_cast<CCustomZone*>(who))
    {
        velocity.mul(1.25f * m_after_death_velocity_factor);
    }
    if (!DoCharacterShellCollide())
    {
        m_pPhysicsShell->DisableCharacterCollision();
    }
    m_pPhysicsShell->set_LinearVel(velocity);
    K->CalculateBones_Invalidate();
    K->CalculateBones();
    m_flags.set(fl_death_anim_on, FALSE);
    m_eState = esDead;
    m_flags.set(fl_skeleton_in_shell, TRUE);

    if (!Core.Features.test(xrCore::Feature::corpses_collision))
    {
        m_pPhysicsShell->SetIgnoreDynamic();
        // m_pPhysicsShell->SetPrefereExactIntegration();
        // m_pPhysicsShell->SetRemoveCharacterCollLADisable();
    }

    m_pPhysicsShell->SetIgnoreSmall();
    // end seting params

    // fly back after correction
    FlyTo(Fvector().sub(start, m_EntityAlife.Position()));
    //

    // actualize
    m_pPhysicsShell->GetGlobalTransformDynamic(&mXFORM);
    //

    m_pPhysicsShell->add_ObjectContactCallback(OnCharacterContactInDeath);
    m_pPhysicsShell->set_CallbackData((void*)this);
    //

    if (anim_mov_ctrl && anim_mov_blend && anim_mov_blend->blend_state() != CBlend::eFREE_SLOT &&
        anim_mov_blend->timeCurrent + Device.fTimeDelta * anim_mov_blend->speed < anim_mov_blend->timeTotal - SAMPLE_SPF - EPS) //.
    {
        const Fmatrix sv_xform = mXFORM;
        mXFORM.set(start_xform);
        // anim_mov_blend->blendPower = 1;
        anim_mov_blend->timeCurrent += Device.fTimeDelta * anim_mov_blend->speed;
        m_pPhysicsShell->AnimToVelocityState(Device.fTimeDelta, 2 * default_l_limit, 10.f * default_w_limit);
        mXFORM.set(sv_xform);
    }
}
static LPCSTR nlc_ice_size_name(float litres);
// NLC: a frozen body. All speeds in m/s, so nothing here depends on the weight of a species
constexpr float NLC_STATUE_HOLD = 0.6f; // what it takes to break it off the ground
constexpr float NLC_STATUE_FALL = 1.f; // it goes over at least this fast, faster if its feet stand far apart ( nlc_statue_topple )
constexpr float NLC_STATUE_MU = 0.8f; // it must tip over its feet, not slide on them

void CCharacterPhysicsSupport::nlc_statue_want() { m_nlc_statue.want = std::max(Device.dwTimeGlobal, 1u); }
bool CCharacterPhysicsSupport::nlc_statue_wanted() const { return m_nlc_statue.want && Device.dwTimeGlobal <= m_nlc_statue.want + 1500; }

bool CCharacterPhysicsSupport::nlc_stands() const
{
    collide::rq_result rq;
    return Level().ObjectSpace.RayPick(Fvector{mXFORM.c.x, mXFORM.c.y + 0.4f, mXFORM.c.z}, Fvector{0.f, -1.f, 0.f}, 0.75f, collide::rqtStatic, rq, &m_EntityAlife);
}

bool CCharacterPhysicsSupport::nlc_statue_make()
{
    const u32 want = m_nlc_statue.want;
    m_nlc_statue.want = 0;
    if (!want || Device.dwTimeGlobal > want + 1500 || m_pPhysicsShell || m_eState == esRemoved)
        return false;
    if (m_eType == etActor) // every burst asks for it that catches him, but only the hit of the ice makes a statue of him
    {
        CActor* A = smart_cast<CActor*>(&m_EntityAlife);
        if (!A || A->Holder() || !A->nlc_killed_by_ice())
            return false;
    }
    IKinematics* K = smart_cast<IKinematics*>(m_EntityAlife.Visual());
    if (!K)
        return false;

    K->CalculateBones_Invalidate();
    K->CalculateBones(TRUE);
    xr_vector<Fmatrix> pose(K->LL_BoneCount());
    for (u16 i = 0; i < u16(pose.size()); ++i)
    {
        pose[i].set(K->LL_GetTransform(i));
        if (!_valid(pose[i]))
            return false;
    }
    CPhysicsShell* shell = P_create_Shell();
    if (!shell->nlc_build_statue(K, pose))
    {
        xr_delete(shell);
        return false;
    }

    // from here on it is ActivateShell without everything that would move the body or its limbs
    const Fmatrix place = mXFORM;
    Fvector velocity;
    m_PhysicMovementControl->GetCharacterVelocity(velocity);
    DestroyIKController();
    destroy_animation_collision();
    if (m_EntityAlife.animation_movement_controlled())
        m_EntityAlife.destroy_anim_mov_ctrl();
    m_PhysicMovementControl->DestroyCharacter();
    mXFORM.set(place);

    shell->mXFORM.set(mXFORM);
    shell->SetAirResistance(skel_airr_lin_factor, std::max(skel_airr_ang_factor, 2.f));
    shell->set_PhysicsRefObject(&m_EntityAlife);
    SAllDDOParams disable_params;
    disable_params.Load(K->LL_UserData());
    shell->set_DisableParams(disable_params);
    shell->Build();
    m_pPhysicsShell = shell;
    m_pPhysicsShell->set_Kinematics(K);
    m_pPhysicsShell->RunSimulation();
    m_pPhysicsShell->mXFORM.set(mXFORM);
    m_pPhysicsShell->nlc_statue_callbacks();
    K->CalculateBones_Invalidate();
    K->CalculateBones(TRUE); // puts the element where the body is

    m_flags.set(fl_death_anim_on, TRUE); // none for it
    m_eState = esDead;
    m_flags.set(fl_skeleton_in_shell, TRUE);
    if (!Core.Features.test(xrCore::Feature::corpses_collision))
        m_pPhysicsShell->SetIgnoreDynamic();
    m_pPhysicsShell->SetIgnoreSmall();
    m_pPhysicsShell->GetGlobalTransformDynamic(&mXFORM);
    m_curr_skin_friction_in_death = NLC_STATUE_MU;
    m_pPhysicsShell->add_ObjectContactCallback(OnCharacterContactInDeath);
    m_pPhysicsShell->set_CallbackData((void*)this);

    m_nlc_statue = {};
    m_nlc_statue.on = true;
    m_nlc_statue.pose = std::move(pose);
    m_nlc_statue.run = std::max(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "push_speed", 2.5f), 0.5f);
    m_nlc_statue.shots = std::max(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "shots", 12.f), 1.f);
    m_nlc_statue.made_at = Device.dwTimeGlobal;
    m_nlc_statue.rest_at = Device.dwTimeGlobal + 300;
    if (LPCSTR name = READ_IF_EXISTS(pSettings, r_string, "nlc_ice_statue", "impact_sound", nullptr); name && *name && !m_nlc_statue_snd._handle())
        m_nlc_statue_snd.create(name, st_Effect, sg_SourceType);
    m_ph_sound_player.m_nlc_volume = 0.5f;
    {
        xr_vector<SNlcPart> parts;
        nlc_statue_parts(parts);
        for (const SNlcPart& part : parts)
            m_nlc_statue.litres += part.litres;
        m_nlc_statue.size = std::clamp(powf(m_nlc_statue.litres / 100.f, 0.35f), 0.4f, 2.2f);
        m_nlc_statue.fall = std::max(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "break_speed", 7.f), 2.f);
        if (LPCSTR name = READ_IF_EXISTS(pSettings, r_string, "nlc_ice_statue", "break_sound", nullptr); name && *name && !m_nlc_break_snd._handle())
        {
            string_path full;
            xr_strconcat(full, name, nlc_ice_size_name(m_nlc_statue.litres));
            m_nlc_break_snd.create(full, st_Effect, sg_SourceType);
        }
    }
    const bool stands = nlc_stands();
    if (stands)
        m_pPhysicsShell->get_ElementByStoreOrder(0)->Fix();
    else
        m_pPhysicsShell->set_LinearVel(velocity); // caught in a jump
    nlc_zone_msg("~ [ice] %s is a statue, %.0f kg, %.0f litres, %s", m_EntityAlife.cName().c_str(), m_pPhysicsShell->getMass(), m_nlc_statue.litres, stands ? "frozen to the ground" : "in the air");
    return true;
}

void CCharacterPhysicsSupport::nlc_statue_update()
{
    if (m_nlc_statue.gone)
        return;
    const u32 now = Device.dwTimeGlobal;
    m_pPhysicsShell->SetRagDoll();
    m_pPhysicsShell->InterpolateGlobalTransform(&mXFORM);
    if (m_nlc_statue.harm >= 1.f && nlc_statue_break())
        return;
    if (m_nlc_statue.knock > 0.f)
    {
        nlc_statue_topple(m_nlc_statue.knock_dir, m_nlc_statue.knock);
        m_nlc_statue.knock = 0.f;
    }
    if (m_pPhysicsShell->get_ElementByStoreOrder(0)->isFixed())
    {
        if (m_pPhysicsShell->isEnabled() && now > m_nlc_statue.rest_at && m_nlc_statue.harm < 1.f) // a fixed body never goes to sleep by itself
        {
            m_nlc_statue.rest_at = now + 500;
            m_pPhysicsShell->Disable();
        }
        return;
    }
    Fvector v;
    m_pPhysicsShell->get_LinearVel(v);
    const float speed = v.magnitude();
    if (m_nlc_statue.speed - speed > 1.2f && now > m_nlc_statue.dust_at) // it landed: the rime comes off it
    {
        m_nlc_statue.dust_at = now + 1200;
        Fvector at;
        m_pPhysicsShell->GetGlobalPositionDynamic(&at);
        CParticlesObject::Create("nlc\\ice_caught", TRUE)->play_at_pos(at);
        float volume = std::clamp((m_nlc_statue.speed - speed) / 4.f, 0.35f, 1.f);
        if (m_nlc_statue_snd._handle())
        {
            float pitch = ::Random.randF(0.88f, 1.1f);
            m_nlc_statue_snd.play_no_feedback(nullptr, 0, 0, &at, &volume, &pitch);
        }
    }
    if (m_nlc_statue.speed - speed > m_nlc_statue.fall)
        nlc_statue_harm(1.f, v);
    m_nlc_statue.speed = speed;
}

// ---- 5.12j: frozen through, it breaks to pieces. How many and how big comes from the bodies of its bones: a tushkano is a handful, a boar a heap
static LPCSTR nlc_ice_size_name(float litres) { return litres < 40.f ? "_small" : litres < 300.f ? "_mid" : "_big"; }

// their boxes in the model are no measure ( a cat's are bigger than a dog's ), the shapes made for the physics are
void CCharacterPhysicsSupport::nlc_statue_parts(xr_vector<SNlcPart>& parts) const
{
    IKinematics* K = smart_cast<IKinematics*>(m_EntityAlife.Visual());
    if (!K)
        return;
    for (u16 i = 0, n = std::min(K->LL_BoneCount(), u16(m_nlc_statue.pose.size())); i < n; ++i)
    {
        const SBoneShape& s = K->LL_GetData(i).shape;
        if (!K->LL_GetBoneVisible(i) || s.flags.test(SBoneShape::sfNoPhysics))
            continue;
        SNlcPart part{i};
        switch (s.type)
        {
        case SBoneShape::stBox:
            part.center = s.box.m_translate;
            part.litres = 8000.f * s.box.m_halfsize.x * s.box.m_halfsize.y * s.box.m_halfsize.z;
            break;
        case SBoneShape::stSphere:
            part.center = s.sphere.P;
            part.litres = 4188.8f * s.sphere.R * s.sphere.R * s.sphere.R;
            break;
        case SBoneShape::stCylinder:
            part.center = s.cylinder.m_center;
            part.litres = 3141.6f * _sqr(s.cylinder.m_radius) * s.cylinder.m_height;
            break;
        default: continue;
        }
        if (part.litres < 0.01f)
            continue;
        m_nlc_statue.pose[i].transform_tiny(part.center);
        parts.push_back(part);
    }
    std::sort(parts.begin(), parts.end(), [](const SNlcPart& a, const SNlcPart& b) { return a.litres > b.litres; });
}

void CCharacterPhysicsSupport::nlc_statue_pieces(const Fvector& push)
{
    m_nlc_statue.gone = true;
    if (CCustomMonster* M = smart_cast<CCustomMonster*>(&m_EntityAlife))
        M->nlc_vapour_leave();
    xr_vector<SNlcPart> parts;
    nlc_statue_parts(parts);
    if (parts.empty())
        return;
    float litres = 0.f, shares = 0.f;
    Fvector middle{};
    for (const SNlcPart& part : parts)
    {
        litres += part.litres;
        shares += powf(part.litres, 0.6f);
        middle.mad(part.center, part.litres);
    }
    mXFORM.transform_tiny(middle.div(litres));

    static const float many = std::clamp(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "pieces", 1.f), 0.1f, 2.f);
    const float shade = 1.f - _sqrt(nlc_sky_share(Fvector{middle.x, middle.y + 0.3f, middle.z})), total = 2.4f * powf(litres, 0.63f) * many;
    int objects = 0, count = 0;
    const auto play = [&](LPCSTR name, const Fvector& at, const Fvector& v) {
        Fmatrix M;
        M.rotateY(::Random.randF(0.f, PI_MUL_2));
        M.c.set(at);
        CParticlesObject* p = CParticlesObject::Create(name, TRUE);
        p->nlc_set_shade(shade);
        p->UpdateParent(M, v);
        p->Play(false);
        ++objects;
    };
    string64 name;
    float left = 0.f; // what the small bones have too little of for a piece of their own goes to the next one
    for (const SNlcPart& part : parts)
    {
        left += total * powf(part.litres, 0.6f) / shares;
        const float r = 0.0620f * powf(part.litres, 1.f / 3.f); // m, as a ball
        const char size = r < 0.07f ? 'a' : r < 0.12f ? 'b' : r < 0.2f ? 'c' : 'd';
        Fvector at, v;
        mXFORM.transform_tiny(at, part.center);
        v.sub(at, middle).normalize_safe();
        v.mul(1.1f).add(push);
        v.y += 0.5f;
        while (left >= 2.f && objects < 20)
        {
            const int n = left >= 9.f ? 11 : left >= 4.5f ? 6 : 3;
            xr_sprintf(name, "nlc\\ice_pieces_%c%d", size, n);
            play(name, at, v);
            left -= float(n);
            count += n;
        }
    }
    xr_strconcat(name, "nlc\\ice_break", nlc_ice_size_name(litres));
    play(name, middle, Fvector{push.x * 0.4f, 0.f, push.z * 0.4f});
    if (m_nlc_break_snd._handle())
    {
        float pitch = ::Random.randF(0.94f, 1.07f);
        m_nlc_break_snd.play_no_feedback(nullptr, 0, 0, &middle, nullptr, &pitch);
    }
    nlc_zone_msg("~ [ice] %s breaks: %.0f litres in %d parts, %d pieces, %d effects", m_EntityAlife.cName().c_str(), litres, int(parts.size()), count, objects);
}

bool CCharacterPhysicsSupport::nlc_dragged() const
{
    for (u32 i = 0, n = Level().Objects.o_count(); i < n; ++i)
        if (CEntityAlive* E = smart_cast<CEntityAlive*>(Level().Objects.o_get_by_iterator(i)); E && E->character_physics_support())
            if (const CPHCapture* held = E->character_physics_support()->movement()->PHCapture(); held && held->taget_object() == &m_EntityAlife)
                return true;
    return false;
}

// Never at once: whoever hits it still works with it. It breaks in its next update
void CCharacterPhysicsSupport::nlc_statue_harm(float harm, const Fvector& push)
{
    if (m_eType == etActor || m_nlc_statue.whole || m_nlc_statue.gone)
        return;
    m_nlc_statue.harm += harm;
    m_nlc_statue.push = push;
    if (m_nlc_statue.harm >= 1.f && m_pPhysicsShell)
        m_pPhysicsShell->Enable(); // asleep it would not be updated
}

bool CCharacterPhysicsSupport::nlc_statue_break()
{
    const u32 now = Device.dwTimeGlobal;
    if (now < m_nlc_statue.break_at)
        return false;
    m_nlc_statue.break_at = now + 300;
    if (m_EntityAlife.getDestroy() || !m_EntityAlife.Local() || Level().is_removing_objects() || nlc_dragged())
        return false;
    if (const CUIGameSP* ui = smart_cast<CUIGameSP*>(HUD().GetUI() ? HUD().GetUI()->UIGame() : nullptr); ui && ui->UICarBodyMenu && ui->UICarBodyMenu->IsShown())
        return false; // he may be searching this very body, the window would keep a dead pointer

    luabind::functor<LPCSTR> ask;
    luabind::functor<void> before;
    if (!ai().script_engine().functor("sivol_anom_effects.why_not_shattered", ask) || !ai().script_engine().functor("sivol_anom_effects.before_shatter", before))
    {
        Msg("! [ice] sivol_anom_effects.why_not_shattered or before_shatter is missing: nothing breaks");
        m_nlc_statue.whole = true;
        m_nlc_statue.harm = 0.f;
        return false;
    }
    if (LPCSTR no = ask(m_EntityAlife.lua_game_object()); no && *no)
    {
        if (!xr_strcmp(no, "later")) // the player cuts something off it
            return false;
        nlc_zone_msg("~ [ice] %s does not break: %s", m_EntityAlife.cName().c_str(), no);
        m_nlc_statue.harm = 0.f;
        m_nlc_statue.break_at = now + 3000; // most reasons end some time, so it asks again after the next blows
        return false;
    }
    before(m_EntityAlife.lua_game_object());
    nlc_statue_pieces(m_nlc_statue.push);
    m_pPhysicsShell->Disable();
    m_pPhysicsShell->DisableCollision();
    m_EntityAlife.setVisible(FALSE);
    m_EntityAlife.setEnabled(FALSE);
    m_EntityAlife.DestroyObject();
    return true;
}

void CCharacterPhysicsSupport::nlc_statue_loosen()
{
    if (!m_nlc_statue.on || !m_pPhysicsShell || !m_pPhysicsShell->get_ElementByStoreOrder(0)->isFixed())
        return;
    m_pPhysicsShell->get_ElementByStoreOrder(0)->ReleaseFixed();
    m_pPhysicsShell->Enable();
}

// Over its feet: the body turns about them instead of sliding away
void CCharacterPhysicsSupport::nlc_statue_topple(const Fvector& dir, float speed)
{
    nlc_statue_loosen();
    m_pPhysicsShell->Enable();
    CPhysicsElement* E = m_pPhysicsShell->get_ElementByStoreOrder(0);
    Fvector side{dir.x, 0.f, dir.z};
    if (side.square_magnitude() < 0.01f) // from above or below: onto its flank
        side.set(mXFORM.i.x, 0.f, mXFORM.i.z);
    side.normalize_safe();
    Fvector center;
    E->GetGlobalPositionDynamic(&center);
    // Its feet: the lowest bones. What it takes to lift its center over the outermost one, else it rocks back ( calculated for the boar: 2 m/s to the side, 3.5 lengthwise )
    float low = flt_max, reach = 0.1f;
    Fvector at;
    for (const Fmatrix& bone : m_nlc_statue.pose)
    {
        mXFORM.transform_tiny(at, bone.c);
        low = std::min(low, at.y);
    }
    for (const Fmatrix& bone : m_nlc_statue.pose)
    {
        mXFORM.transform_tiny(at, bone.c);
        if (at.y < low + 0.2f)
            reach = std::max(reach, (at.x - center.x) * side.x + (at.z - center.z) * side.z + 0.05f);
    }
    const float height = std::clamp(center.y - low, 0.25f, 1.5f), arm = height * height + reach * reach;
    if (mXFORM.j.y > 0.8f)
        speed = std::max(speed, std::min(1.35f * height * _sqrt(2.f * ph_world->Gravity() * (_sqrt(arm) - height) * 1.3f * arm) / (height * height + 0.3f * arm), 5.f));
    E->set_LinearVel(Fvector{side.x * speed, 0.f, side.z * speed});
    E->set_AngularVel(Fvector{side.z * speed / height, 0.f, -side.x * speed / height});
    m_nlc_statue.knock_at = Device.dwTimeGlobal;
    m_nlc_statue.load = m_nlc_statue.speed = 0.f;
    nlc_zone_msg("~ [ice] %s goes over, %.1f m/s", m_EntityAlife.cName().c_str(), speed);
}

void CCharacterPhysicsSupport::nlc_statue_hit(const SHit& H)
{
    if (!m_pPhysicsShell || !m_pPhysicsShell->isFullActive())
        return;
    const bool blast = H.type() == ALife::eHitTypeExplosion;
    // the burst of fire that was meant for the living one does nothing to it before anybody has seen it stand
    if (!blast && Device.dwTimeGlobal - m_nlc_statue.made_at < 400)
        return;
    const float mass = std::max(m_pPhysicsShell->getMass(), 1.f);
    const float speed = std::max(H.impulse, 0.f) * m_EntityAlife.m_nlc_ph_hit_k / mass;
    const float top = blast ? 6.f : 3.f;
    {
        static const float shots = std::max(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "break_shots", 0.75f), 0.1f),
                           blows = std::max(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "break_blows", 1.7f), 0.1f),
                           power = std::max(READ_IF_EXISTS(pSettings, r_float, "nlc_ice_statue", "break_blast", 0.8f), 0.01f);
        float harm = 0.f;
        switch (H.type())
        {
        case ALife::eHitTypeFireWound: harm = 1.f / shots; break;
        case ALife::eHitTypePhysicStrike:
        case ALife::eHitTypeStrike:
        case ALife::eHitTypeWound: // the ticks of an anomaly are no blows, what it throws breaks where it lands
            harm = smart_cast<const CCustomZone*>(Level().Objects.net_Find(H.weaponID)) ? 0.f : 1.f / blows;
            break;
        case ALife::eHitTypeExplosion: harm = H.damage() / power; break; // all or little: it is weaker further away
        }
        if (harm > 0.f)
            nlc_statue_harm(harm / m_nlc_statue.size, Fvector(H.dir).mul(std::min(blast ? 2.f + H.damage() : 0.8f + speed * 0.5f, 5.f)));
    }
    if (!m_pPhysicsShell->get_ElementByStoreOrder(0)->isFixed() && mXFORM.j.y < 0.8f) // it lies
    {
        m_pPhysicsShell->applyHit(H.p_in_bone_space, H.dir, std::min(speed, top) * mass, H.boneID, H.type());
        return;
    }
    m_nlc_statue.load += speed + (H.type() == ALife::eHitTypeFireWound ? NLC_STATUE_HOLD / m_nlc_statue.shots : 0.f); // a bullet has next to no impulse here
    if (m_nlc_statue.load >= NLC_STATUE_HOLD)
        nlc_statue_topple(H.dir, std::clamp(speed, NLC_STATUE_FALL, top));
}

// Called while the world is stepped ( another thread ), or by an AI character that tries its next place ( main thread ): only notes it
bool CCharacterPhysicsSupport::nlc_statue_touched(const dGeomID other, const CEntityAlive* alive)
{
    const dBodyID body = dGeomGetBody(other);
    if (!body || !m_pPhysicsShell || m_nlc_statue.knock > 0.f || Device.dwTimeGlobal < m_nlc_statue.knock_at + 700 || (alive && !alive->g_Alive()))
        return false;
    CPhysicsElement* E = m_pPhysicsShell->get_ElementByStoreOrder(0);
    if (!E->isFixed() && (!alive || mXFORM.j.y < 0.8f)) // loose, a crate moves it by itself; one that lies is stepped over
        return false;

    const dReal *v = dBodyGetLinearVel(body), *p = dBodyGetPosition(body);
    Fvector to;
    E->GetGlobalPositionDynamic(&to);
    to.set(to.x - p[0], 0.f, to.z - p[2]);
    to.normalize_safe();
    float toward = v[0] * to.x + v[2] * to.z;
    // CPHAICharacter::TryPosition moves it by the way of a whole frame in one step: such a velocity is far higher than the real one
    if (const CCustomMonster* M = ph_world->Processing() ? nullptr : smart_cast<const CCustomMonster*>(alive))
    {
        const float s = _sqrt(v[0] * v[0] + v[2] * v[2]);
        toward = s > EPS_L ? toward / s * std::min(s, M->movement().speed()) : 0.f;
    }
    float speed = 0.f;
    if (alive)
        speed = toward < m_nlc_statue.run ? 0.f : std::clamp(toward * 0.5f, NLC_STATUE_FALL, 3.f);
    else
    {
        dMass m;
        dBodyGetMass(body, &m);
        const float got = m.mass * toward / std::max(m_pPhysicsShell->getMass(), 1.f);
        speed = got < NLC_STATUE_HOLD ? 0.f : std::clamp(got, NLC_STATUE_FALL, 4.f);
    }
    if (speed <= 0.f)
        return false;
    m_nlc_statue.knock_dir = to;
    m_nlc_statue.knock = speed;
    return true;
}

void CCharacterPhysicsSupport::nlc_statue_wake()
{
    if (m_nlc_statue.on && !m_nlc_statue.gone && (m_nlc_statue.knock > 0.f || (m_nlc_statue.harm >= 1.f && !m_nlc_statue.whole)) && m_pPhysicsShell && !m_pPhysicsShell->isEnabled())
        m_pPhysicsShell->Enable();
}

// The body of a mutant that a part was cut off still has all its physics: a load builds them all as well ( docs/HARVEST_PARTS_DESIGN.md 2.5 )
struct SNlcAllBones
{
    IKinematics* const K;
    const VisMask was;
    bool hidden{};
    explicit SNlcAllBones(IKinematics* k) : K(k), was(k->LL_GetBonesVisible())
    {
        for (u16 i = 0, n = K->LL_BoneCount(); i < n; ++i)
            hidden |= !K->LL_GetBoneVisible(i);
        if (!hidden)
            return;
        VisMask all;
        all.set_all();
        K->LL_SetBonesVisible(all);
        K->CalculateBones_Invalidate();
        K->CalculateBones(TRUE);
    }
    ~SNlcAllBones()
    {
        if (hidden)
            K->LL_SetBonesVisible(was);
    }
};

bool CCharacterPhysicsSupport::nlc_statue_thaw()
{
    if (!m_nlc_statue.on)
        return true;
    if (m_nlc_statue.gone || nlc_dragged()) // whoever drags it holds on to its only element
        return false;

    const xr_vector<Fmatrix> pose = std::move(m_nlc_statue.pose);
    m_nlc_statue = {};
    m_ph_sound_player.m_nlc_volume = 1.f;
    if (!m_pPhysicsShell)
        return true;
    Fmatrix place;
    Fvector velocity;
    m_pPhysicsShell->GetGlobalTransformDynamic(&place);
    m_pPhysicsShell->get_LinearVel(velocity);
    m_pPhysicsShell->Deactivate();
    xr_delete(m_pPhysicsShell);
    m_flags.set(fl_skeleton_in_shell, FALSE);
    mXFORM.set(place);
    if (IKinematics* K = smart_cast<IKinematics*>(m_EntityAlife.Visual()))
    {
        const SNlcAllBones all(K);
        ActivateShell(nullptr);
    }
    if (!m_pPhysicsShell)
        return true;
    for (u16 i = 0, n = u16(m_pPhysicsShell->Elements().size()); i < n; ++i) // as after a load: each part where it was, whatever pose the animation has
    {
        CPhysicsElement* E = m_pPhysicsShell->get_ElementByStoreOrder(i);
        Fmatrix to, from;
        to.mul_43(place, pose[E->m_SelfID]);
        E->GetGlobalTransformDynamic(&from);
        from.invert();
        to.mulB_43(from);
        E->TransformPosition(to);
    }
    m_pPhysicsShell->set_LinearVel(velocity);
    m_pPhysicsShell->set_AngularVel(Fvector{0.f, 0.f, 0.f});
    m_pPhysicsShell->GetGlobalTransformDynamic(&mXFORM);
    m_pPhysicsShell->mXFORM.set(mXFORM);
    if (IKinematics* K = smart_cast<IKinematics*>(m_EntityAlife.Visual())) // else this frame shows the pose of the animation
    {
        K->CalculateBones_Invalidate();
        K->CalculateBones(TRUE);
    }
    nlc_zone_msg("~ [ice] %s thaws", m_EntityAlife.cName().c_str());
    return true;
}

bool CCharacterPhysicsSupport::nlc_saved_states(xr_vector<SPHNetState>& states)
{
    IKinematics* K = smart_cast<IKinematics*>(m_EntityAlife.Visual());
    if (!m_nlc_statue.on || !m_pPhysicsShell || !K)
        return false;
    Fmatrix place;
    m_pPhysicsShell->GetGlobalTransformDynamic(&place);
    CPhysicsShell* usual = P_create_Shell(); // only for its parts and their centers of mass, never built
    {
        const SNlcAllBones all(K); // a load builds them all and hides them afterwards
        usual->preBuild_FromKinematics(K);
    }
    for (u16 i = 0, n = u16(usual->Elements().size()); i < n; ++i)
    {
        CPhysicsElement* E = usual->get_ElementByStoreOrder(i);
        Fmatrix at;
        at.mul_43(place, m_nlc_statue.pose[E->m_SelfID]);
        dMatrix3 R;
        dQuaternion q;
        PHDynamicData::FMXtoDMX(at, R);
        dQfromR(q, R);
        SPHNetState s;
        s.linear_vel.set(0.f, 0.f, 0.f);
        s.angular_vel = s.force = s.torque = s.linear_vel;
        at.transform_tiny(s.position, E->local_mass_Center());
        s.previous_position = s.position;
        s.quaternion.set(-q[0], q[1], q[2], q[3]); // as CPHElement::getQuaternion
        s.previous_quaternion = s.quaternion;
        s.enabled = true;
        states.push_back(s);
    }
    xr_delete(usual);
    return !states.empty();
}

void CCharacterPhysicsSupport::in_ChangeVisual()
{
    const u32 want = m_nlc_statue.on ? 0 : m_nlc_statue.want; // a bloodsucker shows itself when it dies: that is a change of its model too
    m_nlc_statue = {}; // NLC: the new model gets a usual body below
    m_nlc_statue.want = want;
    m_ph_sound_player.m_nlc_volume = 1.f;
    if (m_ik_controller)
    {
        DestroyIKController();
        CreateIKController();
    }

    destroy_animation_collision();
    destroy_motion(m_interactive_motion);

    if (!m_physics_skeleton && !m_pPhysicsShell)
        return;

    if (m_pPhysicsShell)
    {
        VERIFY(m_eType != etStalker);
        if (m_physics_skeleton)
        {
            m_EntityAlife.processing_deactivate();
            m_physics_skeleton->Deactivate();
            xr_delete(m_physics_skeleton);
        }
        CreateSkeleton(m_physics_skeleton);
        if (m_pPhysicsShell)
            m_pPhysicsShell->Deactivate();
        xr_delete(m_pPhysicsShell);
        ActivateShell(NULL);
    }

    IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(m_EntityAlife.Visual());
    if (ka)
    {
        m_death_anims.setup(ka, m_EntityAlife.cNameSect().c_str(), pSettings);
    }
}

void CCharacterPhysicsSupport::destroy_imotion() { destroy_motion(m_interactive_motion); }

bool CCharacterPhysicsSupport::CanRemoveObject()
{
    if (m_eType == etActor)
    {
        return false;
    }
    else
    {
        return !m_EntityAlife.IsPlaying();
    }
}

void CCharacterPhysicsSupport::PHGetLinearVell(Fvector& velocity)
{
    if (m_pPhysicsShell && m_pPhysicsShell->isActive())
    {
        m_pPhysicsShell->get_LinearVel(velocity);
    }
    else
        movement()->GetCharacterVelocity(velocity);
}

void CCharacterPhysicsSupport::CreateIKController()
{
    VERIFY(!m_ik_controller);
    m_ik_controller = xr_new<CIKLimbsController>();
    m_ik_controller->Create(&m_EntityAlife);
}
void CCharacterPhysicsSupport::DestroyIKController()
{
    if (!m_ik_controller)
        return;
    m_ik_controller->Destroy(&m_EntityAlife);
    xr_delete(m_ik_controller);
}

void CCharacterPhysicsSupport::in_NetRelcase(CObject* O)
{
    CPHCapture* c = m_PhysicMovementControl->PHCapture();
    if (c)
    {
        c->net_Relcase(O);
    }
}

void CCharacterPhysicsSupport::set_collision_hit_callback(ICollisionHitCallback* cc)
{
    xr_delete(m_collision_hit_callback);
    m_collision_hit_callback = cc;
}
ICollisionHitCallback* CCharacterPhysicsSupport::get_collision_hit_callback() { return m_collision_hit_callback; }

void StaticEnvironmentCB(bool& do_colide, bool bo1, dContact& c, SGameMtl* material_1, SGameMtl* material_2)
{
    dJointID contact_joint = dJointCreateContact(0, ContactGroup, &c);

    if (bo1)
    {
        ((CPHIsland*)(retrieveGeomUserData(c.geom.g1)->callback_data))->DActiveIsland()->ConnectJoint(contact_joint);
        dJointAttach(contact_joint, dGeomGetBody(c.geom.g1), 0);
    }
    else
    {
        ((CPHIsland*)(retrieveGeomUserData(c.geom.g2)->callback_data))->DActiveIsland()->ConnectJoint(contact_joint);
        dJointAttach(contact_joint, 0, dGeomGetBody(c.geom.g2));
    }
    do_colide = false;
}

void CCharacterPhysicsSupport::FlyTo(const Fvector& disp)
{
    VERIFY(m_pPhysicsShell);
    float ammount = disp.magnitude();
    if (fis_zero(ammount, EPS_L))
        return;
    ph_world->Freeze();
    bool g = m_pPhysicsShell->get_ApplyByGravity();
    m_pPhysicsShell->set_ApplyByGravity(false);
    m_pPhysicsShell->add_ObjectContactCallback(StaticEnvironmentCB);
    void* cd = m_pPhysicsShell->get_CallbackData();
    m_pPhysicsShell->set_CallbackData(m_pPhysicsShell->PIsland());
    m_pPhysicsShell->UnFreeze();
    Fvector vel;
    vel.set(disp);
    const u16 steps_num = 10;
    const float fsteps_num = steps_num;
    vel.mul(1.f / fsteps_num / fixed_step);

    for (u16 i = 0; steps_num > i; ++i)
    {
        m_pPhysicsShell->set_LinearVel(vel);
        ph_world->Step();
    }
    // u16 step_num=disp.magnitude()/fixed_step;
    m_pPhysicsShell->set_ApplyByGravity(g);
    m_pPhysicsShell->set_CallbackData(cd);
    m_pPhysicsShell->remove_ObjectContactCallback(StaticEnvironmentCB);
    ph_world->UnFreeze();
}

void CCharacterPhysicsSupport::TestForWounded()
{
    m_was_wounded = false;
    if (!character_have_wounded_state)
    {
        return;
    }

    IKinematics* CKA = smart_cast<IKinematics*>(m_EntityAlife.Visual());
    CKA->CalculateBones();
    CBoneInstance CBI = CKA->LL_GetBoneInstance(0);
    Fmatrix position_matrix;
    position_matrix.mul(mXFORM, CBI.mTransform);

    xrXRC xrc;
    xrc.ray_query(0, Level().ObjectSpace.GetStaticModel(), position_matrix.c, Fvector().set(0.0f, -1.0f, 0.0f), pelvis_factor_low_pose_detect);

    if (xrc.r_count())
    {
        m_was_wounded = true;
    }
};

void CCharacterPhysicsSupport::UpdateFrictionAndJointResistanse()
{
    //Преобразование skel_ddelay из кадров в секунды и линейное нарастание сопротивления в джоинтах со временем от момента смерти

    if (skel_remain_time != 0)
    {
        skel_remain_time -= m_time_delta;
    };
    if (skel_remain_time < 0)
    {
        skel_remain_time = 0;
    };

    float curr_joint_resistance = hinge_force_factor1 - (skel_remain_time * hinge_force_factor1) / skel_ddelay;
    m_pPhysicsShell->set_JointResistance(curr_joint_resistance);

    if (skeleton_skin_remain_time != 0)
    {
        skeleton_skin_remain_time -= m_time_delta;
    }
    if (skeleton_skin_remain_time < 0)
    {
        skeleton_skin_remain_time = 0;
    }

    if (skeleton_skin_remain_time_after_wound != 0)
    {
        skeleton_skin_remain_time_after_wound -= m_time_delta;
    };
    if (skeleton_skin_remain_time_after_wound < 0)
    {
        skeleton_skin_remain_time_after_wound = 0;
    };

    float ddelay, remain;
    if (m_was_wounded)
    {
        ddelay = skeleton_skin_ddelay_after_wound;
        remain = skeleton_skin_remain_time_after_wound;
    }
    else
    {
        ddelay = skeleton_skin_ddelay;
        remain = skeleton_skin_remain_time;
    }

    m_curr_skin_friction_in_death = skeleton_skin_friction_end + (remain / ddelay) * (skeleton_skin_friction_start - skeleton_skin_friction_end);
};

void CCharacterPhysicsSupport::CalculateTimeDelta()
{
    if (m_Pred_Time == 0.0)
    {
        m_time_delta = 0;
    }
    else
    {
        m_time_delta = Device.fTimeGlobal - m_Pred_Time;
    }
    m_Pred_Time = Device.fTimeGlobal;
};

void CCharacterPhysicsSupport::on_create_anim_mov_ctrl()
{
    VERIFY(!anim_mov_state.active);
    anim_mov_state.character_exist = m_PhysicMovementControl->CharacterExist();
    if (anim_mov_state.character_exist)
        m_PhysicMovementControl->DestroyCharacter();
    anim_mov_state.active = true;
}

void CCharacterPhysicsSupport::on_destroy_anim_mov_ctrl()
{
    VERIFY(anim_mov_state.active);
    if (anim_mov_state.character_exist)
        CreateCharacter();
    anim_mov_state.active = false;
}

void CCharacterPhysicsSupport::SyncNetState() { CPHSkeleton::SyncNetState(); }

constexpr u32 physics_shell_animated_destroy_delay = 3000;

void CCharacterPhysicsSupport::destroy_animation_collision()
{
    xr_delete(m_physics_shell_animated);
    m_physics_shell_animated_time_destroy = u32(-1);
}

void CCharacterPhysicsSupport::create_animation_collision()
{
    m_physics_shell_animated_time_destroy = Device.dwTimeGlobal + physics_shell_animated_destroy_delay;
    if (m_physics_shell_animated)
        return;
    m_physics_shell_animated = xr_new<physics_shell_animated>(&m_EntityAlife, true);
}

void CCharacterPhysicsSupport::update_animation_collision()
{
    if (animation_collision())
    {
        animation_collision()->update(mXFORM);
        // animation_collision( )->shell()->set_LinearVel( movement()->GetVelocity() );
        if (Device.dwTimeGlobal > m_physics_shell_animated_time_destroy)
            destroy_animation_collision();
    }
}