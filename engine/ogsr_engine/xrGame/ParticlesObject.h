#pragma once

#include "..\xr_3da\PS_instance.h"

class CParticlesObject : public CPS_Instance
{
    typedef CPS_Instance inherited;

    std::atomic<u32> dwLastTime{};
    std::atomic<u32> market{};
    std::atomic_bool m_bLooped{}; // флаг, что система зациклена

    // NLC .52 ( docs/PARTICLE_LIGHTING_DESIGN.md B1 / B2 ): ms left before the scheduler destroys an object that is
    // fading out ( released by its owner, or in its grace after the time limit ); 0 = not fading
    std::atomic<u32> m_nlc_fade_left{};
    bool m_nlc_released{}; // counted in nlc_ptcl_released_add
    bool m_nlc_grace_checked{};

    void Init(LPCSTR p_name, IRender_Sector::sector_id_t sector_id, BOOL bAutoRemove);
    void UpdateSpatial();

public:
    CParticlesObject(LPCSTR p_name, BOOL bAutoRemove, bool destroy_on_game_load);
    virtual ~CParticlesObject();

    virtual bool shedule_Needed() { return true; };
    virtual float shedule_Scale();
    virtual void shedule_Update(u32 dt);
    virtual void renderable_Render(u32 context_id, IRenderable* root) override;
    void DoWork();
    virtual void PerformFrame() override;

    Fvector& Position();
    void SetXFORM(const Fmatrix& m);
    IC Fmatrix& XFORM() { return renderable.xform; }
    void UpdateParent(const Fmatrix& m, const Fvector& vel);
    void nlc_set_color(float r, float g, float b, float a); // NLC: IParticleCustom::nlc_set_color

    void play_at_pos(const Fvector& pos, BOOL xform = FALSE);
    void Play(bool hudMode) override;
    void Stop(BOOL bDefferedStop = TRUE);

    bool IsLooped() { return m_bLooped; }
    bool IsAutoRemove();
    bool IsPlaying();
    void SetAutoRemove(bool auto_remove);
    int LifeTime() const { return m_iLifeTime; }

    const shared_str Name();

public:
    static CParticlesObject* Create(LPCSTR p_name, BOOL bAutoRemove = TRUE, bool remove_on_game_load = true)
    {
        return xr_new<CParticlesObject>(p_name, bAutoRemove, remove_on_game_load);
    }
    static void Destroy(CParticlesObject*& p)
    {
        if (p)
        {
            p->PSI_destroy();
            p = 0;
        }
    }
    // NLC .52 ( B2 ): stop softly and hand the object to the scheduler, which destroys it once its particles are gone or
    // after max_ms; clears the owner's pointer. Not playing, farther than release_dist or more than release_max
    // released objects alive ( particle_light.ltx ): destroyed at once, as Destroy
    static void SoftRelease(CParticlesObject*& p, u32 max_ms);
};
