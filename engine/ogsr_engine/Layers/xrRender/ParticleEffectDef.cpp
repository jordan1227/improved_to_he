#include "stdafx.h"


#include "ParticleEffectDef.h"
#include "ParticleEffect.h"
#include "ParticleEffectActions.h"
#include "../../xr_3da/environment.h" // NLC .52: nlc_ptcl_class

//---------------------------------------------------------------------------
using namespace PAPI;
using namespace PS;

extern float ps_particle_update_coeff, ps_particle_collision_min_dist;

//------------------------------------------------------------------------------
// class CParticleEffectDef
//------------------------------------------------------------------------------
CPEDef::CPEDef()
{
    m_Frame.InitDefault();
    m_uStep = 33;
    m_fStep = float(m_uStep) / 1000.f;
    m_MaxParticles = 0;
    m_CachedShader = nullptr;
    m_fTimeLimit = 0.f;
    // collision
    m_fCollideOneMinusFriction = 1.f;
    m_fCollideResilience = 0.f;
    m_fCollideSqrCutoff = 0.f;
    // velocity scale
    m_VelocityScale.set(0.f, 0.f, 0.f);
    // align to path
    m_APDefaultRotation.set(-PI_DIV_2, 0.f, 0.f);
    // flags
    m_Flags.zero();
}

CPEDef::~CPEDef()
{
    for (auto& it : m_EActionList)
        xr_delete(it);
}

u32 CPEDef::GetUStep() const { return m_uStep * ps_particle_update_coeff; }

float CPEDef::GetFStep() { return m_fStep * ps_particle_update_coeff; }

// NLC .52: emissive share of this effect for the particle lighting, resolved once per config generation ( any render
// thread; nlc_ptcl_class locks its lists, a race only resolves twice )
float CPEDef::nlc_emissive()
{
    const u32 gen = nlc_ptcl_cfg_gen();
    if (m_nlc_class_gen.load(std::memory_order_acquire) != gen)
    {
        m_nlc_emissive.store(nlc_ptcl_class(m_Name.c_str(), m_ShaderName.c_str(), m_TextureName.c_str()), std::memory_order_relaxed);
        m_nlc_class_gen.store(gen, std::memory_order_release);
    }
    return m_nlc_emissive.load(std::memory_order_relaxed);
}

// NLC .53: end-of-life fade of this effect's particles ( any render thread, same caching as nlc_emissive )
int CPEDef::nlc_end_fade(float& window, float& kill_age)
{
    kill_age = m_nlc_kill_age.load(std::memory_order_relaxed);
    if (kill_age <= 0.f)
        return nlcFadeNone; // not compiled yet or no PAKillOld: B2 fades these when their object is let go

    const u32 gen = nlc_ptcl_cfg_gen();
    if (m_nlc_fade_gen.load(std::memory_order_acquire) != gen)
    {
        const SNlcPtclCfg& cfg = nlc_ptcl_cfg();
        int mode = nlcFadeNone;
        float w = 0.f;
        if (kill_age >= cfg.end_fade_min_age && nlc_ptcl_fade_end(m_Name.c_str()))
        {
            xr_string sh = m_ShaderName.c_str() ? m_ShaderName.c_str() : "";
            for (char& ch : sh)
                ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
            if (sh.find("mul") != xr_string::npos)
                mode = nlcFadeNone; // a fade there is a lerp to neutral, not a scale
            else if (sh.find("add") != xr_string::npos)
                mode = nlcFadeColor; // add / xadd ignore alpha; alpha_add shows rgb x alpha, so scaling rgb alone fades linearly
            else
                mode = nlcFadeAlpha;
            w = std::min(cfg.end_fade_frac * kill_age, float(cfg.end_fade_ms) * 0.001f);
            if (w <= 0.f)
                mode = nlcFadeNone;
        }
        m_nlc_fade_window.store(w, std::memory_order_relaxed);
        m_nlc_fade_mode.store(mode, std::memory_order_relaxed);
        m_nlc_fade_gen.store(gen, std::memory_order_release);
    }
    window = m_nlc_fade_window.load(std::memory_order_relaxed);
    return m_nlc_fade_mode.load(std::memory_order_relaxed);
}


void CPEDef::CreateShader()
{
    if (*m_ShaderName && *m_TextureName)
    {
        m_CachedShader.create(*m_ShaderName, *m_TextureName);
    }
    else
        Msg("! ParticleEffect [%s] with empty texture or shader. Cannot create shader for Visual!", m_Name.c_str());
}

void CPEDef::DestroyShader() { m_CachedShader.destroy(); }
void CPEDef::SetName(LPCSTR name) { m_Name = name; }

void CPEDef::ExecuteAnimate(Particle* particles, u32 p_cnt, float dt) const
{
    ZoneScoped;

    const float speedFac = m_Frame.m_fSpeed * dt;
    for (u32 i = 0; i < p_cnt; i++)
    {
        Particle& m = particles[i];
        float f = (float(m.frame) / 255.f + ((m.flags.is(Particle::ANIMATE_CCW)) ? -1.f : 1.f) * speedFac);
        if (f > m_Frame.m_iFrameCount)
            f -= m_Frame.m_iFrameCount;
        if (f < 0.f)
            f += m_Frame.m_iFrameCount;
        m.frame = (u16)iFloor(f * 255.f);
    }
}

void CPEDef::ExecuteCollision(PAPI::Particle* particles, u32 p_cnt, float dt, CParticleEffect* owner) const
{
    ZoneScoped;

    pVector pt{}, n{};
    // Must traverse list in reverse order so Remove will work
    for (int i = p_cnt - 1; i >= 0; i--)
    {
        Particle& m = particles[i];

        if (m_nlc_collide_rest && m.flags.is(Particle::NLC_REST)) // NLC: gravity and the move action have shifted it: back to where it lies
        {
            m.pos = m.posB;
            m.vel.set(0.f, 0.f, 0.f);
            continue;
        }

        bool pick_needed;
        int pick_cnt = 0;
        do
        {
            pick_needed = false;
            Fvector dir;
            dir.sub(m.pos, m.posB);
            const float dist = dir.magnitude();
            if (dist > ps_particle_collision_min_dist)
            {
                dir.div(dist);

                collide::rq_result RQ;
                const collide::rq_target RT = m_Flags.is(dfCollisionDyn) ? collide::rqtBoth : collide::rqtStatic;
                if (g_pGameLevel->ObjectSpace.RayPick(m.posB, dir, dist, RT, RQ, nullptr))
                {
                    pt.mad(m.posB, dir, RQ.range);
                    if (RQ.O)
                    {
                        n.set(0.f, 1.f, 0.f);
                    }
                    else
                    {
                        const CDB::TRI* T = g_pGameLevel->ObjectSpace.GetStaticTris() + RQ.element;
                        const Fvector* verts = g_pGameLevel->ObjectSpace.GetStaticVerts();
                        n.mknormal(verts[T->verts[0]], verts[T->verts[1]], verts[T->verts[2]]);
                    }

                    pick_cnt++;

                    if (m_Flags.is(dfCollisionDel))
                    {
                        ParticleManager()->RemoveParticle(owner->m_HandleEffect, i);
                    }
                    else
                    {
                        // Compute tangential and normal components of velocity
                        const float nmag = m.vel * n;
                        pVector vn(n * nmag); // Normal Vn = (V.N)N
                        pVector vt(m.vel - vn); // Tangent Vt = V - Vn

                        // Compute _new velocity heading out:
                        // Don't apply friction if tangential velocity < cutoff
                        if (vt.length2() <= m_fCollideSqrCutoff)
                        {
                            m.vel = vt - vn * m_fCollideResilience;
                        }
                        else
                        {
                            m.vel = vt * m_fCollideOneMinusFriction - vn * m_fCollideResilience;
                        }
                        m.pos = m.posB + m.vel * dt;
                        pick_needed = true;
                        if (m_nlc_collide_rest && n.y > 0.5f && m.vel.length2() < 0.0625f) // NLC: 0.25 m/s, a hop of 3 mm
                        {
                            m.flags.set(Particle::NLC_REST, TRUE);
                            m.pos = m.posB;
                            m.vel.set(0.f, 0.f, 0.f);
                            pick_needed = false;
                        }
                    }
                }
            }
            else
            {
                m.pos = m.posB;
            }
        } while (pick_needed && (pick_cnt < 2));
    }
}

//------------------------------------------------------------------------------
// I/O part
//------------------------------------------------------------------------------
BOOL CPEDef::Load(IReader& F)
{
    R_ASSERT(F.find_chunk(PED_CHUNK_VERSION));
    const u16 version = F.r_u16();

    if (version != PED_VERSION)
        return FALSE;

    R_ASSERT(F.find_chunk(PED_CHUNK_NAME));
    F.r_stringZ(m_Name);

    R_ASSERT(F.find_chunk(PED_CHUNK_EFFECTDATA));
    m_MaxParticles = F.r_u32();

    {
        const u32 action_list = F.find_chunk(PED_CHUNK_ACTIONLIST);
        R_ASSERT(action_list);
        m_Actions.w(F.pointer(), action_list);
    }

    F.r_chunk(PED_CHUNK_FLAGS, &m_Flags);

    if (m_Flags.is(dfSprite))
    {
        R_ASSERT(F.find_chunk(PED_CHUNK_SPRITE));
        F.r_stringZ(m_ShaderName);
        F.r_stringZ(m_TextureName);
    }

    if (m_Flags.is(dfFramed))
    {
        static_assert(sizeof(SFrame) == 28);
        R_ASSERT(F.find_chunk(PED_CHUNK_FRAME));
        F.r(&m_Frame, sizeof(SFrame));
    }

    if (m_Flags.is(dfTimeLimit))
    {
        R_ASSERT(F.find_chunk(PED_CHUNK_TIMELIMIT));
        m_fTimeLimit = F.r_float();
    }

    if (m_Flags.is(dfCollision))
    {
        R_ASSERT(F.find_chunk(PED_CHUNK_COLLISION));
        m_fCollideOneMinusFriction = F.r_float();
        m_fCollideResilience = F.r_float();
        m_fCollideSqrCutoff = F.r_float();
    }

    if (m_Flags.is(dfVelocityScale))
    {
        R_ASSERT(F.find_chunk(PED_CHUNK_VEL_SCALE));
        F.r_fvector3(m_VelocityScale);
    }

    if (m_Flags.is(dfAlignToPath))
    {
        if (F.find_chunk(PED_CHUNK_ALIGN_TO_PATH))
        {
            F.r_fvector3(m_APDefaultRotation);
        }
    }

    if (F.find_chunk(PED_CHUNK_EDATA))
    {
        m_EActionList.resize(F.r_u32());
        bool valid = false;
        for (auto& it : m_EActionList)
        {
            const PAPI::PActionEnum type = (PAPI::PActionEnum)F.r_u32();
            it = pCreateEAction(type);
            valid = it->Load(F);
            if (!valid)
                break;
        }
        //if (valid)
        //    Compile(m_EActionList);
        //else
        //    m_EActionList.clear();
    }

    return TRUE;
}

void PS::CPEDef::Compile(EPAVec& v)
{
    m_Actions.clear();
    m_Actions.w_u32(v.size());
    int cnt = 0;
    EPAVecIt it = v.begin();
    const EPAVecIt it_e = v.end();

    for (; it != it_e; ++it)
    {
        if ((*it)->flags.is(EParticleAction::flEnabled))
        {
            (*it)->Compile(m_Actions);
            cnt++;
        }
    }

    m_Actions.seek(0);
    m_Actions.w_u32(cnt);
}

BOOL CPEDef::Load2(CInifile& ini)
{
    //.	u16 version		= ini.r_u16("_effect", "version");
    if (ini.line_exist("_effect", "update_step"))
    {
        m_uStep = ini.r_u32("_effect", "update_step");
        m_fStep = float(m_uStep) / 1000.f;
    }
    m_MaxParticles = ini.r_u32("_effect", "max_particles");
    m_Flags.assign(ini.r_u32("_effect", "flags"));

    if (m_Flags.is(dfSprite))
    {
        m_ShaderName = ini.r_string("sprite", "shader");
        m_TextureName = ini.r_string("sprite", "texture");
    }

    if (m_Flags.is(dfFramed))
    {
        m_Frame.m_fTexSize = ini.r_fvector2("frame", "tex_size");
        m_Frame.reserved = ini.r_fvector2("frame", "reserved");
        m_Frame.m_iFrameDimX = ini.r_s32("frame", "dim_x");
        m_Frame.m_iFrameCount = ini.r_s32("frame", "frame_count");
        m_Frame.m_fSpeed = ini.r_float("frame", "speed");
        m_nlc_frame_block = ini.line_exist("frame", "nlc_block") ? std::clamp(int(ini.r_s32("frame", "nlc_block")), 1, std::max(m_Frame.m_iFrameCount, 1)) : 1;
    }

    if (ini.section_exist("nlc_litter")) // NLC
    {
        auto val = [&](LPCSTR key, float def) { return ini.line_exist("nlc_litter", key) ? ini.r_float("nlc_litter", key) : def; };
        SNlcLitter& L = m_nlc_litter;
        L.on = true;
        L.gravity = std::max(val("gravity", L.gravity), 0.1f);
        L.damping = std::clamp(val("damping", L.damping), 0.01f, 20.f);
        L.height = val("height", L.height);
        L.flutter = val("flutter", L.flutter);
        L.bounce = std::clamp(val("bounce", L.bounce), 0.f, 0.9f);
        L.rest = val("rest", L.rest);
        L.rest_frame = int(val("rest_frame", float(L.rest_frame)));
    }

    if (ini.section_exist("nlc_bubbles")) // NLC
    {
        auto val = [&](LPCSTR key, float def) { return ini.line_exist("nlc_bubbles", key) ? ini.r_float("nlc_bubbles", key) : def; };
        SNlcBubbles& B = m_nlc_bubbles;
        B.on = true;
        B.up = std::max(val("up", B.up), 0.05f);
        B.hold = std::max(val("hold", B.hold), 0.f);
        B.down = std::max(val("down", B.down), 0.05f);
        B.burst = std::clamp(val("burst", B.burst), 0.f, 1.f);
        B.heap = std::clamp(val("heap", B.heap), 0.f, 1.f);
        B.snap = std::clamp(val("snap", B.snap), 0.f, 3.f);
    }

    if (ini.section_exist("nlc_needles")) // NLC
    {
        auto val = [&](LPCSTR key, float def) { return ini.line_exist("nlc_needles", key) ? ini.r_float("nlc_needles", key) : def; };
        SNlcNeedles& N = m_nlc_needles;
        N.on = true;
        N.up = std::max(val("up", N.up), 0.02f);
        N.hold = std::max(val("hold", N.hold), 0.f);
        N.down = std::max(val("down", N.down), 0.02f);
        N.snap = std::clamp(val("snap", N.snap), 0.f, 3.f);
    }

    if (ini.line_exist("nlc_fade_out", "time")) // NLC
        m_nlc_fade_out = std::clamp(ini.r_float("nlc_fade_out", "time"), 0.f, 10.f);

    if (ini.section_exist("nlc_fumes")) // NLC
    {
        auto val = [&](LPCSTR key, float def) { return ini.line_exist("nlc_fumes", key) ? ini.r_float("nlc_fumes", key) : def; };
        m_nlc_wind_lean = std::clamp(val("lean", 0.f), 0.f, 3.f);
        m_nlc_wind_carry = std::clamp(val("carry", 0.f), 0.f, 3.f);
        m_nlc_pool = std::clamp(val("pool", 0.f), 0.f, 4.f);
        m_nlc_pool_radius = std::max(val("pool_radius", m_nlc_pool_radius), 0.1f);
    }

    if (ini.section_exist("nlc_swarm")) // NLC
    {
        auto val = [&](LPCSTR key, float def) { return ini.line_exist("nlc_swarm", key) ? ini.r_float("nlc_swarm", key) : def; };
        SNlcSwarm& W = m_nlc_swarm;
        W.on = true;
        W.count = std::clamp(int(val("count", float(W.count))), 0, m_MaxParticles);
        W.radius = std::max(val("radius", W.radius), 0.05f);
        W.force = std::max(val("force", W.force), 0.f);
        W.noise = std::max(val("noise", W.noise), 0.f);
        W.speed = std::max(val("speed", W.speed), 0.1f);
        W.turn = val("turn", W.turn);
        W.tear = val("tear", W.tear);
        W.tear_radius = val("tear_radius", W.tear_radius);
        W.fall = std::max(val("fall", W.fall), 0.f);
        W.lie = std::max(int(val("lie", float(W.lie))), 0);
        W.rise = std::max(val("rise", W.rise), 0.f);
        W.rise_radius = std::max(val("rise_radius", W.rise_radius), 0.f);
        W.burst_min = val("burst_min", W.burst_min);
        W.burst_max = std::max(val("burst_max", W.burst_max), W.burst_min);
        W.gravity = std::max(val("gravity", W.gravity), 0.1f);
        W.damping = std::clamp(val("damping", W.damping), 0.f, 20.f);
        W.flutter = val("flutter", W.flutter);
        W.rest = val("rest", W.rest);
        W.rest_frame = int(val("rest_frame", float(W.rest_frame)));
    }

    if (m_Flags.is(dfTimeLimit))
    {
        m_fTimeLimit = ini.r_float("timelimit", "value");
    }

    if (m_Flags.is(dfCollision))
    {
        m_fCollideOneMinusFriction = ini.r_float("collision", "one_minus_friction");
        m_fCollideResilience = ini.r_float("collision", "collide_resilence");
        m_fCollideSqrCutoff = ini.r_float("collision", "collide_sqr_cutoff");
        m_nlc_collide_rest = ini.line_exist("collision", "nlc_rest") && ini.r_bool("collision", "nlc_rest"); // NLC
    }

    if (m_Flags.is(dfVelocityScale))
    {
        m_VelocityScale = ini.r_fvector3("velocity_scale", "value");
    }

    if (m_Flags.is(dfAlignToPath))
    {
        m_APDefaultRotation = ini.r_fvector3("align_to_path", "default_rotation");
    }

    const u32 count = ini.r_u32("_effect", "action_count");
    m_EActionList.resize(count);
    u32 action_id = 0;
    for (EPAVecIt it = m_EActionList.begin(); it != m_EActionList.end(); ++it, ++action_id)
    {
        string256 sect;
        xr_sprintf(sect, sizeof(sect), "action_%04d", action_id);
        const PAPI::PActionEnum type = (PAPI::PActionEnum)(ini.r_u32(sect, "action_type"));
        (*it) = pCreateEAction(type);
        (*it)->Load2(ini, sect);
    }

    Compile(m_EActionList);

    return TRUE;
}

void CPEDef::Save2(CInifile& ini)
{
    ini.w_u16("_effect", "version", PED_VERSION);
    ini.w_u32("_effect", "max_particles", m_MaxParticles);
    ini.w_u32("_effect", "flags", m_Flags.get());

    if (m_Flags.is(dfSprite))
    {
        ini.w_string("sprite", "shader", m_ShaderName.c_str());
        ini.w_string("sprite", "texture", m_TextureName.c_str());
    }

    if (m_Flags.is(dfFramed))
    {
        ini.w_fvector2("frame", "tex_size", m_Frame.m_fTexSize);
        ini.w_fvector2("frame", "reserved", m_Frame.reserved);
        ini.w_s32("frame", "dim_x", m_Frame.m_iFrameDimX);
        ini.w_s32("frame", "frame_count", m_Frame.m_iFrameCount);
        ini.w_float("frame", "speed", m_Frame.m_fSpeed);
        if (m_nlc_frame_block > 1)
            ini.w_s32("frame", "nlc_block", m_nlc_frame_block);
    }

    if (m_nlc_litter.on) // NLC
    {
        ini.w_float("nlc_litter", "gravity", m_nlc_litter.gravity);
        ini.w_float("nlc_litter", "damping", m_nlc_litter.damping);
        ini.w_float("nlc_litter", "height", m_nlc_litter.height);
        ini.w_float("nlc_litter", "flutter", m_nlc_litter.flutter);
        ini.w_float("nlc_litter", "bounce", m_nlc_litter.bounce);
        ini.w_float("nlc_litter", "rest", m_nlc_litter.rest);
        ini.w_float("nlc_litter", "rest_frame", float(m_nlc_litter.rest_frame));
    }

    if (m_nlc_bubbles.on) // NLC
    {
        ini.w_float("nlc_bubbles", "up", m_nlc_bubbles.up);
        ini.w_float("nlc_bubbles", "hold", m_nlc_bubbles.hold);
        ini.w_float("nlc_bubbles", "down", m_nlc_bubbles.down);
        ini.w_float("nlc_bubbles", "burst", m_nlc_bubbles.burst);
        ini.w_float("nlc_bubbles", "heap", m_nlc_bubbles.heap);
        ini.w_float("nlc_bubbles", "snap", m_nlc_bubbles.snap);
    }

    if (m_nlc_needles.on) // NLC
    {
        ini.w_float("nlc_needles", "up", m_nlc_needles.up);
        ini.w_float("nlc_needles", "hold", m_nlc_needles.hold);
        ini.w_float("nlc_needles", "down", m_nlc_needles.down);
        ini.w_float("nlc_needles", "snap", m_nlc_needles.snap);
    }

    if (m_nlc_fade_out > 0.f) // NLC
        ini.w_float("nlc_fade_out", "time", m_nlc_fade_out);

    if (m_nlc_wind_lean > 0.f || m_nlc_wind_carry > 0.f || m_nlc_pool > 0.f) // NLC
    {
        ini.w_float("nlc_fumes", "lean", m_nlc_wind_lean);
        ini.w_float("nlc_fumes", "carry", m_nlc_wind_carry);
        ini.w_float("nlc_fumes", "pool", m_nlc_pool);
        ini.w_float("nlc_fumes", "pool_radius", m_nlc_pool_radius);
    }

    if (m_nlc_swarm.on) // NLC
    {
        const SNlcSwarm& W = m_nlc_swarm;
        ini.w_float("nlc_swarm", "count", float(W.count));
        ini.w_float("nlc_swarm", "radius", W.radius);
        ini.w_float("nlc_swarm", "force", W.force);
        ini.w_float("nlc_swarm", "noise", W.noise);
        ini.w_float("nlc_swarm", "speed", W.speed);
        ini.w_float("nlc_swarm", "turn", W.turn);
        ini.w_float("nlc_swarm", "tear", W.tear);
        ini.w_float("nlc_swarm", "tear_radius", W.tear_radius);
        ini.w_float("nlc_swarm", "fall", W.fall);
        ini.w_float("nlc_swarm", "lie", float(W.lie));
        ini.w_float("nlc_swarm", "rise", W.rise);
        ini.w_float("nlc_swarm", "rise_radius", W.rise_radius);
        ini.w_float("nlc_swarm", "burst_min", W.burst_min);
        ini.w_float("nlc_swarm", "burst_max", W.burst_max);
        ini.w_float("nlc_swarm", "gravity", W.gravity);
        ini.w_float("nlc_swarm", "damping", W.damping);
        ini.w_float("nlc_swarm", "flutter", W.flutter);
        ini.w_float("nlc_swarm", "rest", W.rest);
        ini.w_float("nlc_swarm", "rest_frame", float(W.rest_frame));
    }

    if (m_Flags.is(dfTimeLimit))
    {
        ini.w_float("timelimit", "value", m_fTimeLimit);
    }

    if (m_Flags.is(dfCollision))
    {
        ini.w_float("collision", "one_minus_friction", m_fCollideOneMinusFriction);
        ini.w_float("collision", "collide_resilence", m_fCollideResilience);
        ini.w_float("collision", "collide_sqr_cutoff", m_fCollideSqrCutoff);
        if (m_nlc_collide_rest) // NLC
            ini.w_bool("collision", "nlc_rest", true);
    }

    if (m_Flags.is(dfVelocityScale))
    {
        ini.w_fvector3("velocity_scale", "value", m_VelocityScale);
    }

    if (m_Flags.is(dfAlignToPath))
    {
        ini.w_fvector3("align_to_path", "default_rotation", m_APDefaultRotation);
    }

    ini.w_u32("_effect", "action_count", m_EActionList.size());
    u32 action_id = 0;
    for (EPAVecIt it = m_EActionList.begin(); it != m_EActionList.end(); ++it, ++action_id)
    {
        string256 sect;
        xr_sprintf(sect, sizeof(sect), "action_%04d", action_id);
        ini.w_u32(sect, "action_type", (*it)->type);
        (*it)->Save2(ini, sect);
    }

}

void CPEDef::Save(IWriter& F)
{
    F.open_chunk(PED_CHUNK_VERSION);
    F.w_u16(PED_VERSION);
    F.close_chunk();

    F.open_chunk(PED_CHUNK_NAME);
    F.w_stringZ(m_Name);
    F.close_chunk();

    F.open_chunk(PED_CHUNK_EFFECTDATA);
    F.w_u32(m_MaxParticles);
    F.close_chunk();

    F.open_chunk(PED_CHUNK_ACTIONLIST);
    F.w(m_Actions.pointer(), m_Actions.size());
    F.close_chunk();

    F.w_chunk(PED_CHUNK_FLAGS, &m_Flags, sizeof(m_Flags));

    if (m_Flags.is(dfSprite))
    {
        F.open_chunk(PED_CHUNK_SPRITE);
        F.w_stringZ(m_ShaderName);
        F.w_stringZ(m_TextureName);
        F.close_chunk();
    }

    if (m_Flags.is(dfFramed))
    {
        F.open_chunk(PED_CHUNK_FRAME);
        F.w(&m_Frame, sizeof(SFrame));
        F.close_chunk();
    }

    if (m_Flags.is(dfTimeLimit))
    {
        F.open_chunk(PED_CHUNK_TIMELIMIT);
        F.w_float(m_fTimeLimit);
        F.close_chunk();
    }

    if (m_Flags.is(dfCollision))
    {
        F.open_chunk(PED_CHUNK_COLLISION);
        F.w_float(m_fCollideOneMinusFriction);
        F.w_float(m_fCollideResilience);
        F.w_float(m_fCollideSqrCutoff);
        F.close_chunk();
    }

    if (m_Flags.is(dfVelocityScale))
    {
        F.open_chunk(PED_CHUNK_VEL_SCALE);
        F.w_fvector3(m_VelocityScale);
        F.close_chunk();
    }

    if (m_Flags.is(dfAlignToPath))
    {
        F.open_chunk(PED_CHUNK_ALIGN_TO_PATH);
        F.w_fvector3(m_APDefaultRotation);
        F.close_chunk();
    }

    F.open_chunk(PED_CHUNK_EDATA);
    F.w_u32(m_EActionList.size());
    for (const auto& it : m_EActionList)
    {
        F.w_u32(it->type);
        it->Save(F);
    }
    F.close_chunk();
}

