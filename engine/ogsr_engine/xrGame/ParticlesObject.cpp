//----------------------------------------------------
// file: PSObject.cpp
//----------------------------------------------------
#include "stdafx.h"

#include "ParticlesObject.h"
#include "../Include/xrRender/RenderVisual.h"
#include "../Include/xrRender/ParticleCustom.h"
#include "..\xr_3da\render.h"
#include "..\xr_3da\IGame_Persistent.h"
#include "..\xr_3da\Environment.h" // NLC .52: nlc_ptcl_*
#include "..\xr_3da\nlc_fx.h" // NLC

CParticlesObject::CParticlesObject(LPCSTR p_name, BOOL bAutoRemove, bool destroy_on_game_load) : inherited(destroy_on_game_load)
{
    Init(p_name, IRender_Sector::INVALID_SECTOR_ID, bAutoRemove);
}

void CParticlesObject::Init(LPCSTR p_name, IRender_Sector::sector_id_t sector_id, BOOL bAutoRemove)
{
    m_bLooped = false;
    m_bAutoRemove = bAutoRemove;

    // create visual
    renderable.visual = Render->model_CreateParticles(p_name);
    if (!strncmp(p_name, "nlc\\zhar", 8)) // NLC: a Burner is what r_nlc_cost compares with
        nlc_cost = nlcCostBurner;
    VERIFY(renderable.visual);
    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    const float time_limit = V->GetTimeLimit();

    if (time_limit > 0.f)
    {
        m_iLifeTime = iFloor(time_limit * 1000.f);
    }
    else
    {
        if (bAutoRemove)
        {
            R_ASSERT3(!m_bAutoRemove, "Can't set auto-remove flag for looped particle system.", p_name);
        }
        else
        {
            m_iLifeTime = 0;
            m_bLooped = true;
        }
    }

    // spatial
    spatial.type = 0;
    spatial.sector_id = sector_id;

    // sheduled
    shedule.t_min = 20;
    shedule.t_max = 50;
    shedule_register();

    dwLastTime = Device.dwTimeGlobal;
}

//----------------------------------------------------
CParticlesObject::~CParticlesObject()
{
    if (m_nlc_released)
        nlc_ptcl_released_add(-1); // NLC .52
    //	we do not need this since CPS_Instance does it
    //	shedule_unregister(true);
}

void CParticlesObject::UpdateSpatial()
{
    // spatial	(+ workaround occasional bug inside particle-system)
    if (_valid(renderable.visual->getVisData().sphere))
    {
        Fvector P;
        float R;
        renderable.xform.transform_tiny(P, renderable.visual->getVisData().sphere.P);
        R = renderable.visual->getVisData().sphere.R;
        if (0 == spatial.type)
        {
            // First 'valid' update - register
            spatial.type = STYPE_RENDERABLE;
            spatial.sphere.set(P, R);
            spatial_register();
        }
        else
        {
            BOOL bMove = FALSE;
            if (!P.similar(spatial.sphere.P, EPS_L * 10.f))
                bMove = TRUE;
            if (!fsimilar(R, spatial.sphere.R, 0.15f))
                bMove = TRUE;
            if (bMove)
            {
                spatial.sphere.set(P, R);
                spatial_move();
            }
        }
    }
}

const shared_str CParticlesObject::Name()
{
    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    return (V) ? V->Name() : "";
}

//----------------------------------------------------
void CParticlesObject::Play(bool hudMode)
{
    dwLastTime = Device.dwTimeGlobal - 33ul;
    market = Device.dwFrame - 1;

    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    V->SetHudMode(hudMode);
    V->Play();

    DoWork();
}

void CParticlesObject::play_at_pos(const Fvector& pos, BOOL xform)
{
    dwLastTime = Device.dwTimeGlobal - 33ul;
    market = Device.dwFrame - 1;

    Fmatrix m;
    m.translate(pos);

    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    V->UpdateParent(m, {}, xform);
    V->Play();

    DoWork();
}

void CParticlesObject::Stop(BOOL bDefferedStop)
{
    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    V->Stop(bDefferedStop);
}

void CParticlesObject::SoftRelease(CParticlesObject*& p, u32 max_ms)
{
    if (!p)
        return;
    CParticlesObject* o = p;
    p = nullptr;
    if (o->m_bDead)
        return;

    const SNlcPtclCfg& cfg = nlc_ptcl_cfg();
    const bool too_far = o->Position().distance_to_sqr(Device.vCameraPosition) > _sqr(cfg.release_dist); // "far" is a Windows macro
    if (!max_ms || too_far || !o->IsPlaying() || nlc_ptcl_released_add(0) >= int(cfg.release_max))
    {
        o->PSI_destroy();
        return;
    }

    o->Stop(TRUE); // sources silent, the particles live out their age
    o->m_bAutoRemove = FALSE; // the fade timer decides
    o->m_nlc_fade_left = max_ms;
    if (!o->m_nlc_released)
    {
        o->m_nlc_released = true;
        nlc_ptcl_released_add(1);
    }
}

void CParticlesObject::shedule_Update(u32 _dt)
{
    // NLC .52 ( B1 ): an auto-removed effect of [particle_fade_grace] keeps its last particles past its time limit ( the
    // effect / group already stopped its sources there; CPS_Instance would destroy it in this tick ), until they are gone
    // or grace_ms passed
    if (m_bAutoRemove && !m_bDead && !m_nlc_grace_checked && m_iLifeTime <= int(_dt))
    {
        m_nlc_grace_checked = true;
        if (const u32 ms = nlc_ptcl_grace_ms(Name().c_str()); ms && IsPlaying())
        {
            Stop(TRUE);
            m_bAutoRemove = FALSE;
            m_nlc_fade_left = ms;
        }
    }

    inherited::shedule_Update(_dt);

    // NLC .52 ( B1 / B2 ): fading out, destroyed once empty or when the time is up
    if (const u32 left = m_nlc_fade_left; left && !m_bDead)
    {
        if (!IsPlaying() || left <= _dt)
        {
            m_nlc_fade_left = 0;
            PSI_destroy();
            return;
        }
        m_nlc_fade_left = left - _dt;
    }

    if (market < Device.dwFrame - (30 + Random.randI(60))) // если не рендерили на прошлом кадре - ГГ не видит
    {
        DoWork();
    }
}

void CParticlesObject::DoWork()
{
    // Update
    if (m_bDead)
        return;

    if (market != Device.dwFrame)
    {
        market = Device.dwFrame;

        ZoneScoped;

        const u32 dt = Device.dwTimeGlobal - dwLastTime;
        if (dt)
        {
            IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
            VERIFY(V);
            V->OnFrame(dt);

            dwLastTime = Device.dwTimeGlobal;
        }

        UpdateSpatial();
    }
}

void CParticlesObject::PerformFrame()
{
    DoWork();
}

void CParticlesObject::SetXFORM(const Fmatrix& m)
{
    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    V->UpdateParent(m, {}, TRUE);
    renderable.xform.set(m);
    UpdateSpatial();
}

void CParticlesObject::UpdateParent(const Fmatrix& m, const Fvector& vel)
{
    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    V->UpdateParent(m, vel, FALSE);
    UpdateSpatial();
}

void CParticlesObject::nlc_set_color(float r, float g, float b, float a)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_color(r, g, b, a);
}

void CParticlesObject::nlc_set_time_k(float k)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_time_k(k);
}

void CParticlesObject::nlc_set_tilt(bool on)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_tilt(on);
}

void CParticlesObject::nlc_set_shade(float k)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_shade(k);
}

void CParticlesObject::nlc_set_size(float k)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_size(k);
}

void CParticlesObject::nlc_set_tall(float k)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_tall(k);
}

void CParticlesObject::nlc_set_reach(const float* out)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_reach(out);
}

void CParticlesObject::nlc_set_touch(const Fvector& at, float size)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_set_touch(at, size);
}

void CParticlesObject::nlc_swarm(const IParticleCustom::SNlcSwarmState& state)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_swarm(state);
}

void CParticlesObject::nlc_kick(float height, float radius, float spread, bool all)
{
    if (IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual))
        V->nlc_kick(height, radius, spread, all);
}

Fvector& CParticlesObject::Position() { return renderable.visual->getVisData().sphere.P; }

float CParticlesObject::shedule_Scale() { return Device.vCameraPosition.distance_to(Position()) / 200.f; }

void CParticlesObject::renderable_Render(u32 context_id, IRenderable* root)
{
    R_ASSERT(renderable.visual);

    ::Render->add_Visual(context_id, root, renderable.visual, renderable.xform);
}

bool CParticlesObject::IsAutoRemove()
{
    if (m_bAutoRemove)
        return true;
    else
        return false;
}
void CParticlesObject::SetAutoRemove(bool auto_remove)
{
    VERIFY(!IsLooped());
    m_bAutoRemove = auto_remove;
}

//играются ли партиклы, отличается от PSI_Alive, тем что после
//остановки Stop партиклы могут еще доигрывать анимацию IsPlaying = true
bool CParticlesObject::IsPlaying()
{
    IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
    VERIFY(V);
    return !!V->IsPlaying();
}
