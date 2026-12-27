//////////////////////////////////////////////////////////////////////
// ExplosiveItem.cpp:	класс для вещи которая взрывается под
//						действием различных хитов (канистры,
//						балоны с газом и т.д.)
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"

#include "ExplosiveItem.h"

CExplosiveItem::CExplosiveItem(void) {}
CExplosiveItem::~CExplosiveItem(void) {}

void CExplosiveItem::Load(LPCSTR section)
{
    inherited::Load(section);
    CExplosive::Load(section);
    m_flags.set(FUsingCondition, TRUE);
    CDelayedActionFuse::Initialize(pSettings->r_float(section, "time_to_explode"), pSettings->r_float(section, "condition_to_explode"));
    VERIFY(pSettings->line_exist(section, "set_timer_particles"));
}

void CExplosiveItem::net_Destroy()
{
    inherited::net_Destroy();
    CExplosive::net_Destroy();
}

// void CExplosiveItem::Hit(float P, Fvector &dir,	CObject* who, s16 element,
//						Fvector position_in_object_space, float impulse,
//						ALife::EHitType hit_type)
void CExplosiveItem::Hit(SHit* pHDS)
{
    //	inherited::Hit(P,dir,who,element,position_in_object_space,impulse,hit_type);
    if (CDelayedActionFuse::isActive())
        pHDS->power = 0.f;
    inherited::Hit(pHDS);
    // NLC: stock tested Initiator() == u16(-1), which never holds (it falls back to the item's own ID): a shot canister
    // blamed nobody, so friendly NPCs could be killed with it unpunished. The owner of a hitting explosive passes on.
    if (!CDelayedActionFuse::isActive() && CDelayedActionFuse::CheckCondition(GetCondition()) && CExplosive::CurrentParentID() == u16(-1) && pHDS->who)
    {
        //запомнить того, кто взорвал вещь
        SetInitiator(CExplosive::nlc_blame(pHDS->who));
    }
}
bool CExplosiveItem::nlc_detonate(u16 who)
{
    if (H_Parent() || getDestroy() || CDelayedActionFuse::isActive() || !CDelayedActionFuse::isInitialized() || IsExploded())
        return false;
    SetInitiator(who);
    return CDelayedActionFuse::CheckCondition(0.f); // as if it had been shot: it burns for time_to_explode, then it goes off
}

void CExplosiveItem::StartTimerEffects() { CParticlesPlayer::StartParticles(pSettings->r_string(*cNameSect(), "set_timer_particles"), Fvector().set(0, 1, 0), ID()); }
void CExplosiveItem::OnEvent(NET_Packet& P, u16 type)
{
    CExplosive::OnEvent(P, type);
    inherited::OnEvent(P, type);
}
void CExplosiveItem::UpdateCL()
{
    CExplosive::UpdateCL();
    inherited::UpdateCL();
}
void CExplosiveItem::shedule_Update(u32 dt)
{
    inherited::shedule_Update(dt);
    if (CDelayedActionFuse::isActive() && CDelayedActionFuse::Update(GetCondition()))
    {
        Fvector normal;
        FindNormal(normal);
        CExplosive::GenExplodeEvent(Position(), normal);
        CParticlesPlayer::StopParticles(ID(), BI_NONE, true);
    }
}

bool CExplosiveItem::shedule_Needed()
{
    //.	return true;

    return (inherited::shedule_Needed() || CDelayedActionFuse::isActive());
}

void CExplosiveItem::renderable_Render(u32 context_id, IRenderable* root) { inherited::renderable_Render(context_id, root); }

void CExplosiveItem::net_Relcase(CObject* O)
{
    CExplosive::net_Relcase(O);
    inherited::net_Relcase(O);
}
void CExplosiveItem::ActivateExplosionBox(const Fvector& size, Fvector& in_out_pos)
{
    // PKinematics(Visual())->CalculateBones();
}
void CExplosiveItem::GetRayExplosionSourcePos(Fvector& pos) { random_point_in_object_box(pos, this); }