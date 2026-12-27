#include "stdafx.h"
#include "physicsskeletonobject.h"
#include "PhysicsShell.h"
#include "phsynchronize.h"
#include "xrserver_objects_alife.h"
#include "../Include/xrRender/Kinematics.h"
#include "../xr_3da/xr_collide_form.h"
#include "IColisiondamageInfo.h"
#include "level.h"
#include "CustomMonster.h"
#include "Actor.h"
#include "../Include/xrRender/RenderVisual.h"

CPhysicsSkeletonObject::CPhysicsSkeletonObject() {}

CPhysicsSkeletonObject::~CPhysicsSkeletonObject() { xr_delete(m_collision_hit_callback); }

void CPhysicsSkeletonObject::set_collision_hit_callback(ICollisionHitCallback* cc)
{
    xr_delete(m_collision_hit_callback);
    m_collision_hit_callback = cc;
}

BOOL CPhysicsSkeletonObject::net_Spawn(CSE_Abstract* DC)
{
    CSE_Abstract* e = (CSE_Abstract*)(DC);

    m_nlc_crumble = {};
    inherited::net_Spawn(DC);
    xr_delete(collidable.model);
    collidable.model = xr_new<CCF_Skeleton>(this);
    CPHSkeleton::Spawn(e);
    setVisible(TRUE);
    setEnabled(TRUE);
    if (u32 id; sscanf_s(cName().c_str(), "nlc_eaten_%u", &id) == 1) // NLC: the bones of a body that is dissolved just now ( nlc_eaten_body.h )
    {
        CObject* body = Level().Objects.net_Find(u16(id));
        CCustomMonster* mob = smart_cast<CCustomMonster*>(body);
        CActor* actor = mob ? nullptr : smart_cast<CActor*>(body);
        SNlcCrumble c;
        if (mob ? mob->nlc_eat_bones(*this, c) : actor && actor->nlc_eat_bones(*this, c))
            nlc_crumble(c);
        else // too late
        {
            setVisible(FALSE);
            nlc_remove_in(50);
        }
    }
    if (!PPhysicsShell()->isBreakable() && !IsRemoving()) // NLC: shedule_Update removes it when its time is up
        SheduleUnregister();
    return TRUE;
}

void CPhysicsSkeletonObject::SpawnInitPhysics(CSE_Abstract* D)
{
    CreatePhysicsShell(D);
    IKinematics* K = smart_cast<IKinematics*>(Visual());
    if (K)
    {
        K->CalculateBones_Invalidate();
        K->CalculateBones();
    }
}

void CPhysicsSkeletonObject::net_Destroy()
{
    xr_delete(m_collision_hit_callback);
    inherited::net_Destroy();
    CPHSkeleton::RespawnInit();
}

void CPhysicsSkeletonObject::nlc_crumble(const SNlcCrumble& c)
{
    m_nlc_crumble = c;
    if (Visual())
        Visual()->nlc_set_eaten(IRenderVisual::nlcEatenBones);
    nlc_remove_in(c.gone_to - std::min(Device.dwTimeGlobal, c.gone_to));
}

void CPhysicsSkeletonObject::nlc_eaten(float& share, float& ground)
{
    if (!m_nlc_crumble.on())
        return;
    share = floorf(m_nlc_crumble.gone(Device.dwTimeGlobal) * 100.f + 0.5f); // nlc_eaten.h takes it apart
    ground = m_nlc_crumble.ground;
}

void CPhysicsSkeletonObject::nlc_piece_off(CPHSkeleton* piece)
{
    if (!m_nlc_crumble.on())
        return;
    if (CPhysicsSkeletonObject* P = smart_cast<CPhysicsSkeletonObject*>(piece))
        P->nlc_crumble(m_nlc_crumble);
    nlc_crumble(m_nlc_crumble); // the break has given this one the usual long time too
}

void CPhysicsSkeletonObject::Load(LPCSTR section)
{
    inherited::Load(section);
    CPHSkeleton::Load(section);
}

void CPhysicsSkeletonObject::CreatePhysicsShell(CSE_Abstract* e)
{
    CSE_PHSkeleton* po = smart_cast<CSE_PHSkeleton*>(e);
    if (m_pPhysicsShell)
        return;
    if (!Visual())
        return;
    m_pPhysicsShell = P_build_Shell(this, !po->_flags.test(CSE_PHSkeleton::flActive));
}

void CPhysicsSkeletonObject::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);

    CPHSkeleton::Update(dt);
}

void CPhysicsSkeletonObject::net_Save(NET_Packet& P)
{
    inherited::net_Save(P);
    CPHSkeleton::SaveNetState(P);
}

BOOL CPhysicsSkeletonObject::net_SaveRelevant()
{
    return TRUE; //! m_flags.test(CSE_ALifeObjectPhysic::flSpawnCopy);
}

BOOL CPhysicsSkeletonObject::UsedAI_Locations() { return (FALSE); }

void CPhysicsSkeletonObject::UpdateCL()
{
    inherited::UpdateCL();
    PHObjectPositionUpdate();
}

void CPhysicsSkeletonObject::PHObjectPositionUpdate()
{
    if (m_pPhysicsShell)
    {
        m_pPhysicsShell->InterpolateGlobalTransform(&XFORM());
    }
}