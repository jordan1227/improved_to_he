#pragma once

#include "Shader.h"

namespace PAPI
{
struct Particle;
struct ParticleEffect;
struct PAHeader;
struct ParticleAction;
} // namespace PAPI

struct EParticleAction;

namespace PS
{
class CParticleEffect;

typedef void (*DestroyCallback)(CParticleEffect* E, PAPI::Particle& P);

class PFunction;
struct SFrame
{
    Fvector2 m_fTexSize{};
    Fvector2 reserved{};
    int m_iFrameDimX{};
    int m_iFrameCount{};
    float m_fSpeed{};

    void InitDefault()
    {
        m_fTexSize.set(32.f / 256.f, 64.f / 128.f);
        m_iFrameDimX = 8;
        m_iFrameCount = 16;
        m_fSpeed = 24.f;
    }
    IC void CalculateTC(int frame, Fvector2& lt, Fvector2& rb) const
    {
        lt.x = (frame % m_iFrameDimX) * m_fTexSize.x;
        lt.y = (frame / m_iFrameDimX) * m_fTexSize.y;
        rb.x = lt.x + m_fTexSize.x;
        rb.y = lt.y + m_fTexSize.y;
    }
};

class ECORE_API CPEDef
{
public:
    enum
    {
        dfSprite = (1 << 0),
        //			dfObject		= (1<<1),

        dfFramed = (1 << 10),
        dfAnimated = (1 << 11),
        dfRandomFrame = (1 << 12),
        dfRandomPlayback = (1 << 13),

        dfTimeLimit = (1 << 14),

        dfAlignToPath = (1 << 15),
        dfCollision = (1 << 16),
        dfCollisionDel = (1 << 17),
        dfVelocityScale = (1 << 18),
        dfCollisionDyn = (1 << 19),
        dfWorldAlign = (1 << 20),
        dfFaceAlign = (1 << 21),
        dfCulling = (1 << 22),
        dfCullCCW = (1 << 23),
    };
    shared_str m_Name;
    Flags32 m_Flags{};
    // texture
    shared_str m_ShaderName;
    shared_str m_TextureName;
    ref_shader m_CachedShader;
    SFrame m_Frame{};
    // compiled actions
    CMemoryWriter m_Actions;
    // def
    u32 m_uStep{}; // update rate of this effect in ms
    float m_fStep{}; // update rate of this effect in s
    float m_fTimeLimit{}; // time limit
    int m_MaxParticles{}; // max particle count
    Fvector m_VelocityScale{}; // velocity scale
    Fvector m_APDefaultRotation{}; // align to path
    // collision
    float m_fCollideOneMinusFriction{};
    float m_fCollideResilience{};
    float m_fCollideSqrCutoff{};
    bool m_nlc_collide_rest{}; // NLC: key nlc_rest of [collision] in a text .pe: what has come to rest on the ground stays there and is not tested any more

    bool m_copFormat{};

    // NLC ([frame] nlc_block of a text .pe): the sheet holds several animations of this many frames, a random start
    // frame ( dfRandomFrame ) is the first frame of one of them. Not in SFrame: that struct is read and written as raw bytes
    int m_nlc_frame_block{1};

    // NLC ([nlc_litter] of a text .pe, docs/ANOMALY_VISUALS_DESIGN.md 5.3d): pieces that lie on the ground until nlc_kick throws them, come
    // down again and are never used up. CParticleEffect::nlc_litter_step moves them; the action list holds the source only
    struct SNlcLitter
    {
        bool on{};
        float gravity{9.8f}, damping{0.25f}; // m/s2; share of the speed lost per second
        float height{1.f}; // share of the kick's height
        float flutter{}; // m/s aside while it sinks ( leaves )
        float bounce{}; // share of the speed left after a hard landing
        float rest{0.03f}; // m of its middle above the ground
        int rest_frame{-1}; // frame within its animation while it lies, -1 = the frame stays as it is
    } m_nlc_litter;

    // NLC ([nlc_swarm] of a text .pe, docs/ANOMALY_VISUALS_DESIGN.md 5.5f): pieces that tumble about two wandering middles above the ground until the
    // zone draws them into a knot and bursts it ( nlc_swarm ). CParticleEffect::nlc_swarm_step moves them; the action list holds the source only
    struct SNlcSwarm
    {
        bool on{};
        int count{16}; // pieces in the swarm; max_particles leaves room for those that rise, fall and lie
        float radius{1.f}; // m from the centre to the two middles
        float force{2.f}, noise{.3f}, speed{2.f}; // pull of the middles; restlessness; m/s at most
        float turn{.3f}; // rad/s of the two middles round the centre
        float tear{1.5f}, tear_radius{.8f}; // m/s and size of a bunch that is torn loose
        float fall{}; // s between two pieces that drop out at rest, 0 = none
        int lie{}; // pieces that always lie on the ground below at rest; the swarm takes its new ones from them
        float rise{}, rise_radius{3.6f}; // pieces per second that leave the ground while the zone draws in; m
        float burst_min{3.f}, burst_max{8.f}; // m/s
        float gravity{9.8f}, damping{.25f}, flutter{}; // on the way down
        float rest{.03f}; // m of its middle above the ground when it lies
        int rest_frame{-1}; // frame within its animation when it lies, -1 = the frame stays as it is
    } m_nlc_swarm;

    // NLC ([nlc_bubbles] of a text .pe, docs/ANOMALY_VISUALS_DESIGN.md 5.11): domes that swell out of a film on the ground, stay a moment and
    // sink back or burst. Drawn by nlc_bubble.ps, the particle's alpha tells it how far one has grown. CParticleEffect::nlc_bubble_step runs
    // them; the action list holds the source only
    struct SNlcBubbles
    {
        bool on{};
        float up{1.7f}, hold{.95f}, down{1.1f}; // s, each bubble +- 40 %
        float burst{}; // share of them that bursts
        float heap{}; // share of them born next to the last one
        float snap{.7f}; // m above and below the zone's plane where the ground is looked for, 0 = on the plane
    } m_nlc_bubbles;

    // NLC ([nlc_needles] of a text .pe, docs/ANOMALY_VISUALS_DESIGN.md 5.12b): upright cards that shoot out of the ground, stand and drop back
    struct SNlcNeedles
    {
        bool on{};
        float up{.09f}, hold{.6f}, down{.16f}; // s; hold +- 35 % from card to card
        float snap{.7f}; // as above
    } m_nlc_needles;

    // NLC ([nlc_fade_out] time of a text .pe): s in which all of it fades once it is stopped, for particles that never die of themselves. 0 = off
    float m_nlc_fade_out{};

    // NLC ([nlc_fumes] of a text .pe, docs/ANOMALY_VISUALS_DESIGN.md 5.11c): fumes over a pool. They lean with the wind, m in a full wind: lean per m of height above
    // the ground, carry per s of age; none in a closed room ( nlc_set_shade ). pool: strength of the light from below ( nlc_gas.ps ), pool_radius: m
    float m_nlc_wind_lean{}, m_nlc_wind_carry{}, m_nlc_pool{}, m_nlc_pool_radius{2.2f};

    // NLC .52: emissive class for the particle lighting ( nlc_ptcl_class, docs/PARTICLE_LIGHTING_DESIGN.md A3 ), resolved
    // at the first draw and again after ssfx_ptcl_reload ( generation 0 = not resolved yet )
    std::atomic<float> m_nlc_emissive{1.f};
    std::atomic<u32> m_nlc_class_gen{0};
    float nlc_emissive();

    // NLC .53: end-of-life fade ( PARTICLE_LIGHTING_DESIGN.md 13 ). Kill age from the action list ( CParticleEffect::Compile,
    // -2 = not read yet, -1 = no PAKillOld ); window and mode resolved once per config generation
    enum : int
    {
        nlcFadeNone = -1,
        nlcFadeAlpha = 0, // blend: alpha
        nlcFadeColor = 1, // add: rgb ( the blend ignores alpha )
        nlcFadeBoth = 2, // rgb and alpha ( unused: alpha_add shows rgb x alpha, rgb alone fades it linearly )
    };
    std::atomic<float> m_nlc_kill_age{-2.f};
    std::atomic<float> m_nlc_fade_window{0.f};
    std::atomic<int> m_nlc_fade_mode{nlcFadeNone};
    std::atomic<u32> m_nlc_fade_gen{0};
    void nlc_set_kill_age(float age) { m_nlc_kill_age.store(age, std::memory_order_relaxed); }
    // nlcFadeNone or the mode; window ( seconds before the kill age ) and kill age through the arguments
    int nlc_end_fade(float& window, float& kill_age);

    DEFINE_VECTOR(EParticleAction*, EPAVec, EPAVecIt);
    EPAVec m_EActionList;

    // execute
    void ExecuteAnimate(PAPI::Particle* particles, u32 p_cnt, float dt) const;
    void ExecuteCollision(PAPI::Particle* particles, u32 p_cnt, float dt, CParticleEffect* owner) const;

    CPEDef();
    ~CPEDef();

    u32 GetUStep() const;
    float GetFStep();

    void SetName(LPCSTR name);
    IC LPCSTR Name() const { return *m_Name; }
    void CreateShader();
    void DestroyShader();

    void Save(IWriter& F);
    BOOL Load(IReader& F);

    void Save2(CInifile& ini);
    BOOL Load2(CInifile& ini);


    void Compile(EPAVec& v);
};

}; // namespace PS
#define PED_VERSION 0x0001
#define PED_CHUNK_VERSION 0x0001
#define PED_CHUNK_NAME 0x0002
#define PED_CHUNK_EFFECTDATA 0x0003
#define PED_CHUNK_ACTIONLIST 0x0004
#define PED_CHUNK_FLAGS 0x0005
#define PED_CHUNK_FRAME 0x0006
#define PED_CHUNK_SPRITE 0x0007
#define PED_CHUNK_TIMELIMIT 0x0008
#define PED_CHUNK_TIMELIMIT2 0x0009
#define PED_CHUNK_SOURCETEXT_ 0x0020 // obsolete
#define PED_CHUNK_COLLISION 0x0021
#define PED_CHUNK_VEL_SCALE 0x0022
#define PED_CHUNK_EDATA 0x0024
#define PED_CHUNK_ALIGN_TO_PATH 0x0025
