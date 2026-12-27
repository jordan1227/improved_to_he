#pragma once

#include "../xrRender/dxParticleCustom.h"

namespace PS
{
class CParticleEffect;

class ECORE_API CPGDef
{
public:
    shared_str m_Name;
    Flags32 m_Flags{};
    float m_fTimeLimit{};
    struct SEffect
    {
        enum
        {
            flDefferedStop = (1 << 0),
            flOnPlayChild = (1 << 1),
            flEnabled = (1 << 2),
            flOnPlayChildRewind = (1 << 4),
            flOnBirthChild = (1 << 5),
            flOnDeadChild = (1 << 6),
        };
        Flags32 m_Flags{};
        shared_str m_EffectName;
        shared_str m_OnPlayChildName;
        shared_str m_OnBirthChildName;
        shared_str m_OnDeadChildName;
        float m_Time0{};
        float m_Time1{};
        //SEffect() { m_Flags.zero(); /*set(flEnabled)*/ }

    };
    DEFINE_VECTOR(SEffect*, EffectVec, EffectIt);
    EffectVec m_Effects;

public:
    CPGDef();
    ~CPGDef();

    void SetName(LPCSTR name);
    IC LPCSTR Name() const { return *m_Name; }

    void Save(IWriter& F);
    BOOL Load(IReader& F);

    void Save2(CInifile& ini);
    BOOL Load2(CInifile& ini);

};

class ECORE_API CParticleGroup : public dxParticleCustom
{
    const CPGDef* m_Def{};
    float m_CurrentTime{};
    float m_nlc_time_k{1.f}; // NLC: nlc_set_time_k
    float m_nlc_time_rest{}; // ms not yet given to the effects
    Fvector m_InitialPosition{};
    bool m_nlc_local{}; // placed with SetXFORM: its boxes are local

public:
    DEFINE_VECTOR(dxRender_Visual*, VisualVec, VisualVecIt);
    struct SItem
    {
        dxRender_Visual* _effect;
        VisualVec _children_related;
        VisualVec _children_free;

    public:
        void Set(dxRender_Visual* e);
        void Clear();

        IC u32 GetVisuals(xr_vector<dxRender_Visual*>& visuals)
        {
            visuals.reserve(_children_related.size() + _children_free.size() + 1);
            if (_effect)
                visuals.push_back(_effect);
            visuals.insert(visuals.end(), _children_related.begin(), _children_related.end());
            visuals.insert(visuals.end(), _children_free.begin(), _children_free.end());
            return visuals.size();
        }

        void OnDeviceCreate();
        void OnDeviceDestroy();

        void StartRelatedChild(CParticleEffect* emitter, LPCSTR eff_name, PAPI::Particle& m);
        void StopRelatedChild(u32 idx);
        void StartFreeChild(CParticleEffect* emitter, LPCSTR eff_name, PAPI::Particle& m);

        void UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM);
        void OnFrame(u32 u_dt, u32 nlc_dt, const CPGDef::SEffect& def, Fbox& box, bool& bPlaying);

        u32 ParticlesCount();
        BOOL IsPlaying();
        void Play() const;
        void Stop(BOOL def_stop);
    };
    DEFINE_VECTOR(SItem, SItemVec, SItemVecIt)
    SItemVec items;

public:
    enum
    {
        flRT_Playing = (1 << 0),
        flRT_DefferedStop = (1 << 1),
    };
    Flags8 m_RT_Flags;

public:
    CParticleGroup();
    virtual ~CParticleGroup();

    virtual void OnFrame(u32 dt);

    virtual void Copy(dxRender_Visual* pFrom) { FATAL("Can't duplicate particle system - NOT IMPLEMENTED"); }

    virtual void OnDeviceCreate();
    virtual void OnDeviceDestroy();

    virtual void UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM);

    BOOL Compile(CPGDef* def);

    const CPGDef* GetDefinition() const { return m_Def; }

    virtual void Play();
    virtual void Stop(BOOL bDefferedStop = TRUE);
    virtual BOOL IsPlaying() { return m_RT_Flags.is(flRT_Playing); }
    virtual BOOL IsDeferredStopped() { return m_RT_Flags.is(flRT_DefferedStop); }

    virtual void SetHudMode(BOOL b);
    virtual BOOL GetHudMode();

    void SetWorldCollision(bool on) override;
    void nlc_set_color(float r, float g, float b, float a) override; // NLC
    void nlc_set_time_k(float k) override { m_nlc_time_k = k; }
    void nlc_set_tilt(bool on) override;
    void nlc_set_shade(float k) override;
    void nlc_set_size(float k) override;
    void nlc_set_tall(float k) override;
    void nlc_set_reach(const float* out) override;
    void nlc_set_touch(const Fvector& at, float size) override;
    void nlc_kick(float height, float radius, float spread, bool all) override;
    void nlc_swarm(const SNlcSwarmState& state) override;

    virtual float GetTimeLimit()
    {
        VERIFY(m_Def);
        return m_Def->m_fTimeLimit;
    }

    virtual const shared_str Name()
    {
        VERIFY(m_Def);
        return m_Def->m_Name;
    }

    virtual u32 ParticlesCount();
    bool GetVisibleBox(Fbox& box, float min_visibility) override;

    virtual void Depart();
};

} // namespace PS

#define PGD_VERSION 0x0003
#define PGD_CHUNK_VERSION 0x0001
#define PGD_CHUNK_NAME 0x0002
#define PGD_CHUNK_FLAGS 0x0003
#define PGD_CHUNK_EFFECTS 0x0004 // obsolete
#define PGD_CHUNK_TIME_LIMIT 0x0005
#define PGD_CHUNK_EFFECTS2 0x0007
