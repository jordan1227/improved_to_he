//---------------------------------------------------------------------------
#pragma once

#include "ParticleEffectDef.h"

#include "../xrRender/FBasicVisual.h"
#include "../xrRender/dxParticleCustom.h"


namespace PS
{
class ECORE_API CParticleEffect : public dxParticleCustom
{
    friend class CPEDef;

protected:
    float m_fElapsedLimit;

    int m_HandleEffect;
    int m_HandleActionList;

    u32 m_MemDT;

    Fvector m_InitialPosition;

public:
    CPEDef* m_Def;

    Fmatrix m_XFORM;
    Fcolor m_nlc_color; // NLC: runtime colour scale (nlc_set_color)
    bool m_nlc_tilt{}; // NLC: nlc_set_tilt
    float m_nlc_shade{}; // NLC: nlc_set_shade
    float m_nlc_size{1.f}; // NLC: nlc_set_size
    float m_nlc_tall{1.f}; // NLC: nlc_set_tall
    Fvector nlc_drawn_at(const PAPI::Particle& m) const // where a particle is drawn, before m_XFORM
    {
        Fvector p = m.pos;
        if (m_nlc_size != 1.f)
        {
            const Fvector from = m_RT_Flags.is(flRT_XFORM) ? Fvector{} : m_InitialPosition;
            p.sub(from).mul(m_nlc_size).add(from);
        }
        if (m_nlc_tall < 1.f && !m_RT_Flags.is(flRT_XFORM))
        {
            const float h = (p.x - m_nlc_ground.c.x) * m_nlc_ground.j.x + (p.y - m_nlc_ground.c.y) * m_nlc_ground.j.y + (p.z - m_nlc_ground.c.z) * m_nlc_ground.j.z;
            p.mad(m_nlc_ground.j, (0.02f - h) * (1.f - m_nlc_tall));
        }
        if (m_Def->m_nlc_collide_rest) // 5.12k: its middle lies on the ground, half of the picture would be under it
            p.y += m.size.y * 0.3f * m_nlc_size;
        return p;
    }
    Fvector m_nlc_touch{}; // NLC: nlc_set_touch
    float m_nlc_touch_size{};
    float m_nlc_out[8]{}; // NLC: nlc_set_reach
    float nlc_ground_y() const { return m_nlc_ground.c.y; }

protected:
    // NLC litter ( CPEDef::SNlcLitter ): asked for by nlc_kick ( game thread ), taken over by the next step ( may be a render task )
    Fmatrix m_nlc_ground; // the ground: c a point on it, j its normal
    struct SNlcKick
    {
        float height{}, radius{}, spread{};
        bool all{};
    } m_nlc_kick_next, m_nlc_kick;
    std::atomic<u32> m_nlc_kick_asked{0};
    u32 m_nlc_kick_taken{0};
    float m_nlc_kick_r{-1.f}; // m the running kick has got from the middle, -1 = none
    void nlc_litter_step(PAPI::Particle* particles, u32 cnt, float dt);
    void nlc_bubble_step(PAPI::Particle* particles, u32 cnt, float dt);
    void nlc_needle_step(PAPI::Particle* particles, u32 cnt, float dt);

public:
    float m_nlc_fading{}; // NLC: s since it was stopped ( CPEDef::m_nlc_fade_out )

protected:

    // NLC swarm ( CPEDef::SNlcSwarm ): the state comes from the game thread ( nlc_swarm ), each step works on a copy
    SpinLock m_nlc_swarm_lock;
    SNlcSwarmState m_nlc_swarm_next, m_nlc_swarm_now;
    u32 m_nlc_swarm_tears{0}, m_nlc_swarm_bursts{0}; // done already
    bool m_nlc_swarm_busy{true}; // something is going on that must not lag behind the zone while nobody looks
    bool m_nlc_swarm_known{}; // the zone has told its state
    float m_nlc_swarm_fall{0.f}; // s to the next piece that drops out
    float m_nlc_swarm_rise{0.f}; // pieces due to rise
    float m_nlc_swarm_fade{0.f}; // s until the next one too many may vanish
    int m_nlc_swarm_new{}; // pieces that may still appear up in the swarm: only when the effect starts at rest, everything later comes from the ground
    void nlc_swarm_step(PAPI::Particle* particles, u32 cnt, float dt);

public:
    enum
    {
        flRT_Playing = (1 << 0),
        flRT_DefferedStop = (1 << 1),
        flRT_XFORM = (1 << 2),
        flRT_HUDmode = (1 << 3),
        flRT_NoWorldCollision = (1 << 4), // SetWorldCollision(false): 3D models in UI
    };
    Flags8 m_RT_Flags;

protected:

    void RefreshShader();

public:
    CParticleEffect();
    virtual ~CParticleEffect();

    void OnFrame(u32 dt);

    virtual void Render(CBackend& cmd_list, float lod, bool use_fast_geo) override;
    virtual void Copy(dxRender_Visual* pFrom);

    virtual void OnDeviceCreate();
    virtual void OnDeviceDestroy();

    virtual void UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM);

    BOOL Compile(CPEDef* def);

    IC CPEDef* GetDefinition() const { return m_Def; }

    IC int GetHandleEffect() { return m_HandleEffect; }
    IC int GetHandleActionList() { return m_HandleActionList; }

    virtual void Play();
    virtual void Stop(BOOL bDefferedStop = TRUE);
    virtual BOOL IsPlaying() { return m_RT_Flags.is(flRT_Playing); }
    virtual BOOL IsDeferredStopped() { return m_RT_Flags.is(flRT_DefferedStop); }

    virtual void SetHudMode(BOOL b) { m_RT_Flags.set(flRT_HUDmode, b); }
    virtual BOOL GetHudMode() { return m_RT_Flags.is(flRT_HUDmode); }

    void SetWorldCollision(bool on) override { m_RT_Flags.set(flRT_NoWorldCollision, !on); }
    void nlc_set_color(float r, float g, float b, float a) override { m_nlc_color.set(r, g, b, a); }
    void nlc_set_tilt(bool on) override { m_nlc_tilt = on; }
    void nlc_set_shade(float k) override { m_nlc_shade = k; }
    void nlc_set_size(float k) override { m_nlc_size = k; }
    void nlc_set_tall(float k) override { m_nlc_tall = k; }
    void nlc_set_reach(const float* out) override { std::copy_n(out, 8, m_nlc_out); }
    void nlc_set_touch(const Fvector& at, float size) override { m_nlc_touch.set(at), m_nlc_touch_size = size; }
    void nlc_kick(float height, float radius, float spread, bool all) override;
    void nlc_swarm(const SNlcSwarmState& state) override;
    bool GetWorldCollision() const { return !m_RT_Flags.is(flRT_NoWorldCollision); }

    virtual float GetTimeLimit()
    {
        VERIFY(m_Def);
        return m_Def->m_Flags.is(CPEDef::dfTimeLimit) ? m_Def->m_fTimeLimit : -1.f;
    }

    virtual const shared_str Name()
    {
        VERIFY(m_Def);
        return m_Def->m_Name;
    }

    void SetBirthDeadCB(PAPI::OnBirthParticleCB bc, PAPI::OnDeadParticleCB dc, void* owner, u32 p) const;

    virtual u32 ParticlesCount();
    bool GetVisibleBox(Fbox& box, float min_visibility) override;

    virtual void Depart();
};

void OnEffectParticleBirth(void* owner, u32 param, PAPI::Particle& m, u32 idx);
void OnEffectParticleDead(void* owner, u32 param, PAPI::Particle& m, u32 idx);

} // namespace PS
