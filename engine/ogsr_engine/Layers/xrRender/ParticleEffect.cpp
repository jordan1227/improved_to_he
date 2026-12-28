#include "stdafx.h"

#include "ParticleEffect.h"
#include <xmmintrin.h>

#include "HUDInitializer.h"
#include "Debug/nlcCost.h" // NLC

using namespace PAPI;
using namespace PS;

static void ApplyTexgen(CBackend& cmd_list, const Fmatrix& mVP)
{
    Fmatrix mTexgen;

    constexpr Fmatrix mTexelAdjust = {0.5f, 0.0f, 0.0f, 0.0f, 0.0f, -0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 0.5f, 0.0f, 1.0f};

    mTexgen.mul(mTexelAdjust, mVP);
    cmd_list.set_c("mVPTexgen", mTexgen);
}

void PS::OnEffectParticleBirth(void* owner, u32, PAPI::Particle& m, u32)
{
    const CParticleEffect* PE = static_cast<CParticleEffect*>(owner);
    VERIFY(PE);
    const CPEDef* PED = PE->GetDefinition();
    if (PED)
    {
        if (PED->m_Flags.is(CPEDef::dfRandomFrame))
        {
            const int block = PED->m_nlc_frame_block; // NLC: whole animations of a shared sheet
            m.frame = (u16)iFloor(Random.randI(PED->m_Frame.m_iFrameCount / block) * block * 255.f);
        }
        if (PED->m_Flags.is(CPEDef::dfAnimated) && PED->m_Flags.is(CPEDef::dfRandomPlayback) && Random.randI(2))
            m.flags.set(Particle::ANIMATE_CCW, TRUE);
    }
}

void PS::OnEffectParticleDead(void*, u32, PAPI::Particle&, u32)
{
    //	CPEDef* PE = static_cast<CPEDef*>(owner);
}

//------------------------------------------------------------------------------
// class CParticleEffect
//------------------------------------------------------------------------------
CParticleEffect::CParticleEffect()
{
    m_HandleEffect = ParticleManager()->CreateEffect(1);
    VERIFY(m_HandleEffect >= 0);
    m_HandleActionList = ParticleManager()->CreateActionList();
    VERIFY(m_HandleActionList >= 0);

    m_Def = nullptr;

    m_RT_Flags.zero();
    m_fElapsedLimit = 0.f;
    m_MemDT = 0;
    m_InitialPosition.set(0, 0, 0);
    m_XFORM.identity();
    m_nlc_color.set(1.f, 1.f, 1.f, 1.f);
    m_nlc_ground.identity();
}

CParticleEffect::~CParticleEffect()
{
    OnDeviceDestroy();

    ParticleManager()->DestroyEffect(m_HandleEffect);
    ParticleManager()->DestroyActionList(m_HandleActionList);
}

void CParticleEffect::Play()
{
    if (m_Def->m_Flags.is(CPEDef::dfTimeLimit))
        m_fElapsedLimit = m_Def->m_fTimeLimit;

    m_RT_Flags.set(flRT_DefferedStop, FALSE);
    m_RT_Flags.set(flRT_Playing, TRUE);
    m_nlc_fading = 0.f; // NLC

    ParticleManager()->PlayEffect(m_HandleEffect, m_HandleActionList);
}

void CParticleEffect::Stop(BOOL bDefferedStop)
{
    ParticleManager()->StopEffect(m_HandleEffect, m_HandleActionList, bDefferedStop);

    if (bDefferedStop)
    {
        m_RT_Flags.set(flRT_DefferedStop, TRUE);
    }
    else
    {
        m_RT_Flags.set(flRT_Playing, FALSE);
    }
}

void CParticleEffect::RefreshShader()
{
    OnDeviceDestroy();
    OnDeviceCreate();
}

void CParticleEffect::UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM)
{
    m_RT_Flags.set(flRT_XFORM, bXFORM);

    if (bXFORM)
    {
        m_XFORM.set(m);
    }
    else
    {
        m_InitialPosition = m.c;
        m_nlc_ground.set(m);
        ParticleManager()->Transform(m_HandleActionList, m, velocity, m_nlc_tilt);
    }
}

// NLC litter ( docs/ANOMALY_VISUALS_DESIGN.md 5.3d )
void CParticleEffect::nlc_kick(float height, float radius, float spread, bool all)
{
    if (!m_Def || !m_Def->m_nlc_litter.on)
        return;
    m_nlc_kick_next = {height, std::max(radius, 0.1f), spread, all};
    m_nlc_kick_asked.fetch_add(1, std::memory_order_release);
}

// the speed upwards that reaches the height h against gravity g and the linear damping d
static float nlc_speed_for_height(float h, float g, float d)
{
    float v = _sqrt(2.f * g * h) + d * h;
    for (int i = 0; i < 4; ++i) // h( v ) = v / d - g / d2 ln( 1 + v d / g ), dh / dv = v / ( g + v d )
        v = std::max(v - (v / d - g / (d * d) * logf(1.f + v * d / g) - h) * (g + v * d) / v, 0.1f);
    return v;
}

// The pieces have no move action: posB is free and holds their spin ( x, rad/s ) and the phase of the flutter ( y )
void CParticleEffect::nlc_litter_step(Particle* particles, u32 cnt, float dt)
{
    const CPEDef::SNlcLitter& L = m_Def->m_nlc_litter;
    const Fmatrix& G = m_nlc_ground;
    const bool leaving = m_RT_Flags.is(flRT_DefferedStop);
    const int block = m_Def->m_nlc_frame_block;

    if (const u32 asked = m_nlc_kick_asked.load(std::memory_order_acquire); asked != m_nlc_kick_taken)
    {
        m_nlc_kick_taken = asked;
        m_nlc_kick = m_nlc_kick_next;
        m_nlc_kick_r = 0.f;
    }
    const float r0 = m_nlc_kick_r, r1 = r0 + 20.f * dt; // the kick runs outwards with 20 m/s
    if (r0 >= 0.f)
        m_nlc_kick_r = r1 > m_nlc_kick.radius * 2.f + 2.f ? -1.f : r1;

    for (u32 i = cnt; i-- > 0;)
    {
        Particle& m = particles[i];
        if (m.age <= 0.f)
        {
            m.posB.set(0.f, m.size.x * 100.f, 0.f);
            m.vel.set(0.f, 0.f, 0.f);
            if (L.rest_frame >= 0 && block > 1)
                m.frame = u16((int(m.frame) / 255 / block * block + L.rest_frame % block) * 255);
        }
        m.age += dt;
        if (leaving)
        {
            m.colorA -= dt / 0.7f;
            if (m.colorA <= 0.f)
            {
                ParticleManager()->RemoveParticle(m_HandleEffect, i); // the last one takes its place, it is done already
                continue;
            }
        }
        else
            m.colorA = std::min(m.age * 2.f, 1.f);

        Fvector d;
        d.sub(m.pos, G.c);
        const float h = d.dotproduct(G.j), x = d.dotproduct(G.i), z = d.dotproduct(G.k), r = _sqrt(x * x + z * z);

        if (r0 >= 0.f && r >= r0 && r < r1 && (m_nlc_kick.all || h < L.rest + 0.1f))
        {
            // its own place on the ground, always the same one: from the bits of its size
            u32 seed;
            CopyMemory(&seed, &m.size.x, sizeof(seed));
            seed *= 2654435761u;
            seed ^= seed >> 15;
            seed *= 2246822519u;
            seed ^= seed >> 13;
            const float ang = PI_MUL_2 * float(seed & 0xffff) / 65536.f, dist = m_nlc_kick.radius * _sqrt(float(seed >> 16) / 65536.f);

            const float up = std::max(m_nlc_kick.height * L.height * (1.f - 0.45f * std::min(r / m_nlc_kick.radius, 1.f)) * ::Random.randF(0.45f, 1.05f), 0.02f);
            const float air = 0.5f + 0.75f * up; // about the time until it is down again, s
            const float sx = std::clamp((dist * _cos(ang) - x) * 0.9f / air, -3.f, 3.f) + ::Random.randFs(m_nlc_kick.spread);
            const float sz = std::clamp((dist * _sin(ang) - z) * 0.9f / air, -3.f, 3.f) + ::Random.randFs(m_nlc_kick.spread);
            m.vel.set(G.i.x * sx + G.k.x * sz, G.i.y * sx + G.k.y * sz + nlc_speed_for_height(up, L.gravity, L.damping), G.i.z * sx + G.k.z * sz);
            m.posB.x = ::Random.randFs(7.3f);
        }
        else if (h <= L.rest + 0.001f && m.vel.square_magnitude() < EPS)
        {
            if (h < L.rest - 0.001f || h > L.rest + 0.0001f) // born, or the ground moved
                m.pos.mad(m.pos, G.j, L.rest - h);
            continue; // it lies
        }

        m.vel.y -= L.gravity * dt;
        const float k = std::max(1.f - L.damping * dt, 0.f), ks = std::max(1.f - 0.6f * L.damping * dt, 0.f);
        m.vel.x *= ks, m.vel.y *= k, m.vel.z *= ks;
        m.pos.mad(m.pos, m.vel, dt);
        if (L.flutter > 0.f && m.vel.y < 0.f)
        {
            m.posB.y += 5.f * dt;
            m.pos.x += _sin(m.posB.y) * L.flutter * dt;
            m.pos.z += _cos(m.posB.y * 0.7f) * L.flutter * 0.7f * dt;
            m.posB.x = 2.8f * _sin(m.posB.y);
        }
        m.rot.x += m.posB.x * dt;

        d.sub(m.pos, G.c);
        const bool down = d.dotproduct(G.j) <= L.rest;
        if (down)
        {
            m.pos.mad(m.pos, G.j, L.rest - d.dotproduct(G.j));
            if (L.bounce > 0.f && m.vel.y < -1.2f)
                m.vel.set(m.vel.x * 0.3f, -m.vel.y * L.bounce, m.vel.z * 0.3f);
            else
                m.vel.set(0.f, 0.f, 0.f);
            m.posB.x *= 0.3f;
        }
        if (L.rest_frame >= 0 && block > 1) // tumbles in the air, lies flat on the ground
        {
            const int kind = int(m.frame) / 255 / block * block;
            m.frame = u16((kind + (down ? L.rest_frame : iFloor(_abs(m.rot.x) * 4.f)) % block) * 255);
        }
    }
}

// The bubbles have no move action, posB is free: x = their full size. alpha 0 .. 0.75 = grown so far, 0.75 .. 1 = bursting ( nlc_bubble.ps )
void CParticleEffect::nlc_bubble_step(Particle* particles, u32 cnt, float dt)
{
    const CPEDef::SNlcBubbles& B = m_Def->m_nlc_bubbles;
    const Fmatrix& G = m_nlc_ground;
    const bool leaving = m_RT_Flags.is(flRT_DefferedStop);
    auto smooth = [](float x) { return x * x * (3.f - 2.f * x); };

    for (u32 i = cnt; i-- > 0;)
    {
        Particle& m = particles[i];
        if (m.age <= 0.f)
        {
            m.posB.set(m.size.x, 0.f, 0.f);
            if (cnt > 1 && ::Random.randF() < B.heap) // now and then a small heap
            {
                const Particle& other = particles[i ? i - 1 : 1];
                if (other.age > 0.f)
                {
                    const float a = ::Random.randF(0.f, PI_MUL_2), r = other.posB.x * ::Random.randF(0.4f, 0.8f);
                    m.posB.x *= 0.6f;
                    m.pos.mad(m.pos.set(other.pos), G.i, _cos(a) * r).mad(m.pos, G.k, _sin(a) * r);
                }
            }
            if (B.snap > 0.f && g_pGameLevel)
            {
                collide::rq_result rq;
                const Fvector from{m.pos.x, m.pos.y + B.snap, m.pos.z};
                if (g_pGameLevel->ObjectSpace.RayPick(from, Fvector{0.f, -1.f, 0.f}, B.snap * 2.f, collide::rqtStatic, rq, nullptr))
                    m.pos.y = from.y - rq.range;
            }
        }
        m.age += dt;

        // what differs from bubble to bubble comes from the bits of its size
        u32 bits;
        CopyMemory(&bits, &m.posB.x, sizeof(bits));
        bits *= 2654435761u;
        bits ^= bits >> 15;
        bits *= 2246822519u;
        bits ^= bits >> 13;
        auto part = [&bits](int n) { return float((bits >> (8 * n)) & 0xff) / 255.f; };
        const float up = B.up * (0.6f + 0.8f * part(0)), hold = B.hold * (0.4f + 1.2f * part(1)), down = B.down * (0.6f + 0.8f * part(2));
        const bool burst = part(3) < B.burst;

        float grown = 1.f, broken = 0.f, wide = 1.f;
        bool over = false;
        if (m.age < up)
            grown = smooth(m.age / up);
        else if (m.age > up + hold)
        {
            const float t = (m.age - up - hold) / (burst ? 0.16f : down);
            over = t >= 1.f;
            if (burst)
                broken = std::min(t, 1.f), wide = 1.f + 0.15f * broken;
            else
                grown = 1.f - smooth(std::min(t, 1.f));
        }
        if (leaving && !broken)
        {
            m.posB.y += dt; // the film goes: they sink together
            grown *= std::max(1.f - m.posB.y / 0.9f, 0.f);
            over = over || m.posB.y >= 0.9f;
        }
        if (over)
        {
            ParticleManager()->RemoveParticle(m_HandleEffect, i); // the last one takes its place, it is done already
            continue;
        }
        const float s = m.posB.x * wide * (0.72f + 0.28f * grown);
        m.size.set(s, s, s);
        m.rot.x = 0.f; // the shader needs the card upright
        m.colorA = 0.75f * grown + 0.25f * broken;
    }
}

// The needles have no move action either, posB.y = height of the ground. The ground hides what has not come out yet
void CParticleEffect::nlc_needle_step(Particle* particles, u32 cnt, float dt)
{
    const CPEDef::SNlcNeedles& N = m_Def->m_nlc_needles;
    for (u32 i = cnt; i-- > 0;)
    {
        Particle& m = particles[i];
        if (m.age <= 0.f)
        {
            m.posB.set(0.f, m.pos.y, 0.f);
            if (N.snap > 0.f && g_pGameLevel)
            {
                collide::rq_result rq;
                const Fvector from{m.pos.x, m.pos.y + N.snap, m.pos.z};
                if (g_pGameLevel->ObjectSpace.RayPick(from, Fvector{0.f, -1.f, 0.f}, N.snap * 2.f, collide::rqtStatic, rq, nullptr))
                    m.posB.y = from.y - rq.range;
            }
        }
        m.age += dt;

        u32 bits;
        CopyMemory(&bits, &m.size.x, sizeof(bits));
        bits = (bits ^ bits >> 13) * 2654435761u;
        const float hold = N.hold * (0.65f + 0.7f * float(bits >> 24) / 255.f);
        float out;
        if (m.age < N.up)
            out = 1.f - _sqr(1.f - m.age / N.up);
        else
            out = 1.f - _sqr(std::max(m.age - N.up - hold, 0.f) / N.down);
        if (out <= 0.f)
        {
            ParticleManager()->RemoveParticle(m_HandleEffect, i);
            continue;
        }
        m.pos.y = m.posB.y + m.size.y * (out - 0.52f);
    }
}

// NLC swarm ( docs/ANOMALY_VISUALS_DESIGN.md 5.5f )
void CParticleEffect::nlc_swarm(const SNlcSwarmState& state)
{
    if (!m_Def || !m_Def->m_nlc_swarm.on)
        return;
    std::scoped_lock lock(m_nlc_swarm_lock);
    if (!m_nlc_swarm_known) // a new effect: what has happened before is not for it
    {
        m_nlc_swarm_known = true;
        m_nlc_swarm_tears = state.tears;
        m_nlc_swarm_bursts = state.bursts;
        m_nlc_swarm_new = state.asleep ? int(float(m_Def->m_nlc_swarm.count) * state.fill) : state.rest ? m_Def->m_nlc_swarm.count : 0;
    }
    m_nlc_swarm_next = state;
}

// The pieces have no move action, posB is free: x = phase of the tumbling, y = what the piece does ( below ), z = s it has been doing it.
// What differs from piece to piece for good comes from the bits of its size
void CParticleEffect::nlc_swarm_step(Particle* particles, u32 cnt, float dt)
{
    enum
    {
        eSwarm,
        eRise, // from the ground up into the swarm
        eFall, // dropped out, or thrown by the burst
        eLie,
    };
    const CPEDef::SNlcSwarm& W = m_Def->m_nlc_swarm;
    {
        std::scoped_lock lock(m_nlc_swarm_lock);
        if (!m_nlc_swarm_known) // the zone has not said anything yet; the source gives birth to invisible pieces
            return;
        m_nlc_swarm_now = m_nlc_swarm_next;
    }
    const SNlcSwarmState& S = m_nlc_swarm_now;
    const Fmatrix& G = m_nlc_ground;
    const bool leaving = m_RT_Flags.is(flRT_DefferedStop);
    const int block = m_Def->m_nlc_frame_block;

    const bool burst = m_nlc_swarm_bursts != S.bursts && !S.rest, tear = m_nlc_swarm_tears != S.tears;
    m_nlc_swarm_bursts = S.bursts;
    m_nlc_swarm_tears = S.tears;

    const float d = dt * S.pace, u = S.time, tight = std::clamp(S.tight, 0.f, 1.f), flat = std::clamp(S.flat, 0.1f, 1.f), wide = 1.f + 0.4f * (1.f - flat);
    const Fvector K = {G.c.x, G.c.y + S.height, G.c.z}; // the centre
    Fvector mid[2]; // the two middles
    {
        const float b = u * W.turn + 0.8f * _sin(u * 0.37f), r = W.radius * wide * (1.f - 0.92f * tight), loose = 1.f - tight;
        const Fvector o = {_cos(b) * r, 0.55f * _sin(u * 0.53f) * r * flat, _sin(b) * r};
        const Fvector c = {K.x + 0.35f * _sin(u * 0.31f) * loose, K.y + 0.22f * _sin(u * 0.47f + 1.f) * flat * loose, K.z + 0.35f * _cos(u * 0.27f) * loose};
        mid[0].add(c, o);
        mid[1].mad(c, o, -0.85f);
    }

    u32 in_swarm = 0, rising = 0;
    int lying = 0, spare = -m_Def->m_nlc_swarm.lie; // spare: lie there for nothing at rest; those that vanish already are not counted
    for (u32 i = 0; i < cnt; ++i)
        if (particles[i].age > 0.f)
        {
            const float is = particles[i].posB.y;
            in_swarm += is == float(eSwarm);
            rising += is == float(eRise);
            lying += is == float(eLie);
            spare += (is == float(eLie) && (particles[i].posB.z < 2.5f || particles[i].colorA > 0.95f)) || (S.rest && is == float(eFall));
        }

    if (S.asleep) // it is all there, only not up in the air
        spare -= std::max(int(W.count) - int(in_swarm + rising), 0);

    // one of the pieces in the swarm by chance
    auto any = [&]() -> Particle* {
        u32 n = in_swarm ? u32(::Random.randI(int(in_swarm))) : 0;
        for (u32 i = 0; in_swarm && i < cnt; ++i)
            if (particles[i].age > 0.f && particles[i].posB.y == float(eSwarm) && n-- == 0)
                return &particles[i];
        return nullptr;
    };

    if (tear && !burst)
        if (const Particle* one = any()) // a bunch swings out and is snatched back
        {
            const Fvector at = {one->pos.x, one->pos.y, one->pos.z};
            Fvector out = {at.x - K.x, (at.y - K.y) * 0.5f * flat, at.z - K.z};
            out.normalize_safe();
            for (u32 i = 0; i < cnt; ++i)
            {
                Particle& m = particles[i];
                if (m.age <= 0.f || m.posB.y != float(eSwarm) || at.distance_to_sqr(Fvector{m.pos.x, m.pos.y, m.pos.z}) > _sqr(W.tear_radius))
                    continue;
                const float v = W.tear * ::Random.randF(0.7f, 1.2f);
                m.vel.set(m.vel.x * 0.4f + out.x * v, m.vel.y * 0.4f + out.y * v, m.vel.z * 0.4f + out.z * v);
            }
        }

    if (W.fall > 0.f && S.rest && !leaving)
    {
        m_nlc_swarm_fall -= dt;
        if (m_nlc_swarm_fall <= 0.f)
        {
            m_nlc_swarm_fall = W.fall * ::Random.randF(0.6f, 1.4f);
            if (Particle* one = in_swarm >= u32(W.count) ? any() : nullptr) // the source gives the swarm a new one
            {
                one->posB.y = float(eFall);
                one->posB.z = 0.f;
                one->vel.set(one->vel.x * 0.5f, one->vel.y * 0.5f, one->vel.z * 0.5f);
                --in_swarm;
            }
        }
    }

    const u32 want = u32(float(W.count) * std::clamp(S.fill, 0.f, 1.f) + 0.5f);
    m_nlc_swarm_busy = !S.rest || (S.asleep ? in_swarm != want : in_swarm < u32(W.count));
    if (S.asleep && !leaving && in_swarm > want && ::Random.randF() < dt * 8.f) // it falls asleep: they come down one after the other
        if (Particle* one = any())
        {
            one->posB.y = float(eFall);
            one->posB.z = 0.f;
            one->vel.set(one->vel.x * 0.5f, one->vel.y * 0.5f, one->vel.z * 0.5f);
            --in_swarm;
        }
    if (leaving || in_swarm + rising >= want)
        m_nlc_swarm_new = 0;
    if (leaving)
        m_nlc_swarm_rise = 0.f;
    else if (S.draw > 0.f)
        m_nlc_swarm_rise = std::min(m_nlc_swarm_rise + W.rise * S.draw * dt, 3.f);
    else if (m_nlc_swarm_new > 0 || in_swarm + rising >= want)
        m_nlc_swarm_rise = 0.f;
    else // what is missing goes up one after the other
        m_nlc_swarm_rise = std::min(m_nlc_swarm_rise + (S.asleep ? 4.f : S.rest ? 1.5f : std::max(float(W.count) * 0.7f, 4.f)) * dt, std::min(float(want - in_swarm - rising), 3.f));

    // the leaves that lie there go up again, those still on their way down too when they have been falling for a while; the near ones sooner
    while (m_nlc_swarm_rise >= 1.f)
    {
        Particle* best = nullptr;
        float least = flt_max;
        for (u32 i = 0; i < cnt; ++i)
        {
            Particle& m = particles[i];
            const bool lies = m.posB.y == float(eLie) && m.posB.z > 0.8f, falls = !S.rest && m.posB.y == float(eFall) && m.posB.z > 1.4f && m.pos.y > G.c.y + 1.7f;
            if (m.age <= 0.f || m.colorA < 0.5f || (!lies && !falls))
                continue;
            const float far_away = (_sqr(m.pos.x - G.c.x) + _sqr(m.pos.z - G.c.z) + (falls ? 9.f : 1.f)) * ::Random.randF(0.2f, 1.f);
            if (far_away < least)
                least = far_away, best = &m;
        }
        if (!best)
            break; // the source gives birth to one on the ground
        lying -= best->posB.y == float(eLie);
        spare -= best->posB.y == float(eLie) && (best->posB.z < 2.5f || best->colorA > 0.95f);
        best->posB.y = float(eRise);
        best->posB.z = 0.f;
        ++rising;
        m_nlc_swarm_rise -= 1.f;
    }
    if (!S.rest)
        spare = 0;
    const int missing = S.rest && !S.asleep ? std::min(int(in_swarm + rising) - int(want), 0) : 0; // the swarm will take those up, they do not lie there for nothing
    m_nlc_swarm_fade = std::max(m_nlc_swarm_fade - dt, 0.f);

    for (u32 i = cnt; i-- > 0;)
    {
        Particle& m = particles[i];

        if (m.age <= 0.f) // born
        {
            m.posB.set(::Random.randF(0.f, 16.f), float(eSwarm), 0.f);
            m.colorA = 0.f;
            const bool lies = !leaving && S.rest && spare < 0;
            const u32 rising_was = rising;
            if (m_nlc_swarm_new <= 0 && (m_nlc_swarm_rise >= 1.f || lies))
            {
                if (m_nlc_swarm_rise >= 1.f)
                    m_nlc_swarm_rise -= 1.f, ++rising;
                else
                    ++lying, ++spare;
                const float a = ::Random.randF(0.f, PI_MUL_2);
                const float r = S.wide > W.rise_radius && ::Random.randF() < 0.45f ? ::Random.randF(W.rise_radius, S.wide) : W.rise_radius * _sqrt(::Random.randF(0.02f, 1.f));
                const float x = _cos(a) * r, z = _sin(a) * r;
                m.pos.set(G.c.x + G.i.x * x + G.k.x * z + G.j.x * W.rest, G.c.y + G.i.y * x + G.k.y * z + G.j.y * W.rest, G.c.z + G.i.z * x + G.k.z * z + G.j.z * W.rest);
                m.vel.set(0.f, 0.f, 0.f);
                m.posB.y = float(lies && rising_was == rising ? eLie : eRise);
            }
            else if (m_nlc_swarm_new > 0)
            {
                --m_nlc_swarm_new;
                ++in_swarm;
                Fvector o;
                o.random_dir();
                const float r = W.radius * wide * ::Random.randF(0.7f, 1.7f), l = std::max(_sqrt(o.x * o.x + o.z * o.z), 0.1f), v = W.speed * 0.37f * ::Random.randF(0.6f, 1.2f);
                m.pos.set(K.x + o.x * r, K.y + o.y * r * 0.62f * flat, K.z + o.z * r);
                m.vel.set(-o.z / l * v + ::Random.randFs(0.4f) * v, ::Random.randFs(0.4f) * v, o.x / l * v + ::Random.randFs(0.4f) * v);
            }
            else
            {
                ParticleManager()->RemoveParticle(m_HandleEffect, i); // not needed; the last one takes its place, it is done already
                continue;
            }
        }

        u32 bits;
        CopyMemory(&bits, &m.size.x, sizeof(bits));
        bits *= 2654435761u;
        bits ^= bits >> 15;
        const float own1 = float(bits & 0xffff) / 65536.f, own2 = float(bits >> 16) / 65536.f; // 0 .. 1

        m.age += dt;
        m.posB.z += dt;
        int state = int(m.posB.y);

        if (leaving)
        {
            m.colorA -= dt / 0.7f;
            if (m.colorA <= 0.f)
            {
                ParticleManager()->RemoveParticle(m_HandleEffect, i);
                continue;
            }
        }
        else if (state == eLie)
        {
            // after a burst they stay until the swarm has taken what it needs; then the ones too many vanish one after the other
            const bool goes = m.posB.z > 2.5f && m.colorA < 0.95f, begins = !goes && m.posB.z > 2.5f + 6.f * own1 && spare + missing > 0 && m_nlc_swarm_fade <= 0.f;
            if (begins)
            {
                --spare;
                m_nlc_swarm_fade = 0.2f + 0.4f * own1;
                m.colorA = std::min(m.colorA, 0.94f);
            }
            if (goes || begins)
            {
                m.colorA -= dt / 1.5f;
                if (m.colorA <= 0.f)
                {
                    ParticleManager()->RemoveParticle(m_HandleEffect, i);
                    continue;
                }
            }
            else
                m.colorA = std::min(m.colorA + dt / 0.7f, 1.f);
        }
        else
            m.colorA = std::min(m.colorA + dt / (state == eRise ? 0.35f : 0.7f), 1.f);

        if (burst && (state == eSwarm || state == eRise))
        {
            if (state == eSwarm) // flat, and still turning
            {
                Fvector o = {m.pos.x - K.x, 0.f, m.pos.z - K.z};
                if (o.square_magnitude() < 0.0025f)
                {
                    const float a = ::Random.randF(0.f, PI_MUL_2);
                    o.set(_cos(a), 0.f, _sin(a));
                }
                else
                    o.normalize();
                const float v = ::Random.randF(W.burst_min, W.burst_max);
                m.vel.set((o.x - 0.45f * o.z) * v, ::Random.randF(-0.9f, 1.5f) * flat, (o.z + 0.45f * o.x) * v);
            }
            state = eFall;
            m.posB.y = float(eFall);
            m.posB.z = 0.f;
        }

        const float spin = (own2 - 0.5f) * 3.8f; // rad/s
        if (state == eLie && W.lie > 0 && S.rest)
        {
            // now and then one creeps a little way round under the swarm
            if (const float g = _sin(S.time * 0.8f + own2 * 60.f) - 0.8f; g > 0.f)
            {
                const float ox = m.pos.x - G.c.x, oz = m.pos.z - G.c.z, v = 2.2f * g * dt / std::max(_sqrt(ox * ox + oz * oz), 0.5f);
                m.pos.x -= oz * v;
                m.pos.z += ox * v;
                m.pos.y = G.c.y - ((m.pos.x - G.c.x) * G.j.x + (m.pos.z - G.c.z) * G.j.z) / std::max(G.j.y, 0.3f) + W.rest;
                m.rot.x += spin * 0.4f * dt;
            }
        }
        if (state == eRise)
        {
            const float up = m.pos.y - G.c.y, ox = G.c.x - m.pos.x, oz = G.c.z - m.pos.z, l = _sqrt(ox * ox + oz * oz) + 0.01f;
            if (l > 2.4f && up < 1.5f) // far out: over the ground towards the middle, in little hops, faster with every surge
            {
                const float a = std::min(m.posB.z / 0.35f, 1.f), v = (S.wide > 0.f ? 0.8f + 3.4f * S.surge : 2.6f) * (0.7f + 0.6f * own1) * a, w = 0.3f * v;
                m.vel.set((ox * v + oz * w) / l, 0.f, (oz * v - ox * w) / l);
                m.posB.x += (2.f + 2.f * v) * dt;
                m.pos.mad(m.pos, m.vel, dt);
                const float ground = G.c.y - ((m.pos.x - G.c.x) * G.j.x + (m.pos.z - G.c.z) * G.j.z) / std::max(G.j.y, 0.3f);
                m.pos.y = ground + W.rest + (0.05f + 0.22f * _abs(_sin(m.posB.x * 0.45f))) * a;
                m.rot.x += spin * dt;
                m.posB.z = std::min(m.posB.z, 0.35f); // it starts to rise from here
                if (block > 1)
                    m.frame = u16((int(m.frame) / 255 / block * block + iFloor(_abs(m.posB.x)) % block) * 255);
                continue;
            }
            const float a = std::min(m.posB.z / 0.7f, 1.f), in = 0.55f * std::min(l, 1.5f) / l, round = (0.5f + 0.25f * std::max(up, 0.f)) / l;
            m.vel.set((ox * in + oz * round) * a, (1.2f + 0.8f * own1 + 1.1f * m.posB.z) * a, (oz * in - ox * round) * a);
            m.pos.mad(m.pos, m.vel, d);
            m.posB.x += (5.f + 5.f * own1) * d;
            m.rot.x += spin * 0.6f * d;
            if (up > S.height - 0.5f * flat - 0.35f)
            {
                m.posB.set(m.posB.x, float(eSwarm), 1.f);
                m.vel.y *= 0.35f;
                ++in_swarm;
            }
        }
        else if (state == eSwarm)
        {
            const float pull = W.force * (0.55f + 0.95f * own1) * (1.f + 7.f * tight) * d;
            for (const Fvector& c : mid)
            {
                const Fvector o = {c.x - m.pos.x, (c.y - m.pos.y) / flat, c.z - m.pos.z};
                const float k = pull / (o.square_magnitude() + 0.8f);
                m.vel.x += o.x * k, m.vel.y += o.y * k, m.vel.z += o.z * k;
            }
            const float n = W.noise * 1.73f * _sqrt(d), slow = std::max(1.f - (0.10f + 2.6f * tight) * d, 0.f); // 1.73: as wide as a normal spread
            m.vel.set((m.vel.x + ::Random.randFs(n)) * slow, (m.vel.y + ::Random.randFs(n) * flat) * slow, (m.vel.z + ::Random.randFs(n)) * slow);
            const float v = _sqrt(m.vel.x * m.vel.x + m.vel.y * m.vel.y + m.vel.z * m.vel.z), top = W.speed * (1.f + 0.4f * tight);
            if (v > top)
                m.vel.set(m.vel.x * top / v, m.vel.y * top / v, m.vel.z * top / v);
            m.pos.set(m.pos.x + m.vel.x * d, m.pos.y + m.vel.y * d * _sqrt(flat), m.pos.z + m.vel.z * d);

            if (tight > 0.f) // the knot keeps its size and turns fast
            {
                Fvector o = {m.pos.x - K.x, m.pos.y - K.y, m.pos.z - K.z};
                const float l = o.magnitude() + 0.001f, R = 0.28f + 0.34f * (0.55f + 0.95f * own1);
                if (l < R)
                    o.mul(1.f + (R / l - 1.f) * tight * 0.5f);
                const float w = 5.5f * tight * dt, c = _cos(w), s = _sin(w);
                m.pos.set(K.x + o.x * c - o.z * s, K.y + o.y * (1.f - 0.4f * dt * tight), K.z + o.x * s + o.z * c);
            }
            if (const float top_y = G.c.y + S.ceiling - 0.08f; m.pos.y > top_y)
            {
                m.pos.y = top_y;
                m.vel.y *= -0.5f;
            }
            m.posB.x += (5.f + 5.f * own1) * d;
            m.rot.x += spin * 0.6f * d;
        }
        else if (state == eFall)
        {
            m.vel.y -= W.gravity * dt;
            const float k = std::max(1.f - W.damping * dt, 0.f), ks = std::max(1.f - 0.6f * W.damping * dt, 0.f);
            m.vel.x *= ks, m.vel.y *= k, m.vel.z *= ks;
            m.pos.mad(m.pos, m.vel, dt);
            if (const float top_y = G.c.y + S.ceiling - 0.08f; m.pos.y > top_y)
                m.pos.y = top_y;
            if (W.flutter > 0.f && m.vel.y < 0.f)
            {
                m.posB.x += 9.f * dt;
                m.pos.x += _sin(m.posB.x * 0.5f) * W.flutter * dt;
                m.pos.z += _cos(m.posB.x * 0.4f) * W.flutter * 0.7f * dt;
            }
            m.rot.x += spin * (m.vel.x * m.vel.x + m.vel.z * m.vel.z > 4.f ? 3.5f : 1.f) * dt;

            const Fvector o = {m.pos.x - G.c.x, m.pos.y - G.c.y, m.pos.z - G.c.z};
            if (const float h = o.dotproduct(G.j); h <= W.rest)
            {
                m.pos.mad(m.pos, G.j, W.rest - h);
                m.vel.set(0.f, 0.f, 0.f);
                m.posB.y = float(eLie);
                m.posB.z = 0.f;
                state = eLie;
            }
        }

        if (block > 1) // an animated piece tumbles in the air and lies flat on the ground
        {
            const int kind = int(m.frame) / 255 / block * block;
            m.frame = u16((kind + (state == eLie && W.rest_frame >= 0 ? W.rest_frame : iFloor(_abs(m.posB.x))) % block) * 255);
        }
    }
}

void CParticleEffect::OnFrame(u32 frame_dt)
{
    ZoneScoped;

    if (m_Def && m_RT_Flags.is(flRT_Playing))
    {
        m_MemDT += frame_dt;

        int StepCount = 0;
        const u32 uDT_STEP = m_Def->GetUStep();
        const float fDT_STEP = m_Def->GetFStep();
        if (m_MemDT >= uDT_STEP)
        {
            // allow maximum of three steps (99ms) to avoid slowdown after loading
            // it will really skip updates at less than 10fps, which is unplayable
            StepCount = m_MemDT / uDT_STEP;
            m_MemDT = m_MemDT % uDT_STEP;
            // NLC: unseen effects are stepped once in 30 .. 90 frames. Pieces that come to rest keep real time: they land and fade unseen too, at rest a step is cheap
            clamp(StepCount, 0, m_Def->m_nlc_collide_rest ? 300 : m_Def->m_nlc_swarm.on && m_nlc_swarm_busy ? 45 : 3);
        }

        for (; StepCount; StepCount--)
        {
            if (m_Def->m_Flags.is(CPEDef::dfTimeLimit))
            {
                if (!m_RT_Flags.is(flRT_DefferedStop))
                {
                    m_fElapsedLimit -= fDT_STEP;
                    if (m_fElapsedLimit < 0.f)
                    {
                        m_fElapsedLimit = m_Def->m_fTimeLimit;
                        Stop(true);
                        break;
                    }
                }
            }
            ParticleManager()->Update(m_HandleEffect, m_HandleActionList, fDT_STEP);

            Particle* particles;
            u32 p_cnt;
            ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);

            if (m_Def->m_nlc_litter.on) // NLC
            {
                nlc_litter_step(particles, p_cnt, fDT_STEP);
                ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
            }
            else if (m_Def->m_nlc_bubbles.on)
            {
                nlc_bubble_step(particles, p_cnt, fDT_STEP);
                ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
            }
            else if (m_Def->m_nlc_needles.on)
            {
                nlc_needle_step(particles, p_cnt, fDT_STEP);
                ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
            }
            else if (m_Def->m_nlc_swarm.on)
            {
                nlc_swarm_step(particles, p_cnt, fDT_STEP);
                ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
            }

            if (m_Def->m_nlc_fade_out > 0.f && m_RT_Flags.is(flRT_DefferedStop)) // NLC
            {
                m_nlc_fading += fDT_STEP;
                if (m_nlc_fading >= m_Def->m_nlc_fade_out)
                {
                    while (p_cnt)
                        ParticleManager()->RemoveParticle(m_HandleEffect, --p_cnt);
                    ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);
                }
            }

            // our actions
            if (m_Def->m_Flags.is(CPEDef::dfFramed | CPEDef::dfAnimated))
                m_Def->ExecuteAnimate(particles, p_cnt, fDT_STEP);
            // no level (an effect in a UI model in the main menu) or turned off (3D models in UI): nothing to bounce off
            if (m_Def->m_Flags.is(CPEDef::dfCollision) && !ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_PARTICLES_COLLISION) && g_pGameLevel && GetWorldCollision())
                m_Def->ExecuteCollision(particles, p_cnt, fDT_STEP, this);

            //-move action
            if (p_cnt)
            {
                vis.box.invalidate();
                float p_size = 0.f, oldest = 0.f;
                for (u32 i = 0; i < p_cnt; i++)
                {
                    Particle& m = particles[i];
                    vis.box.modify(nlc_drawn_at(m));
                    oldest = std::max(oldest, m.age);
                    if (m.size.x > p_size)
                        p_size = m.size.x;
                    if (m.size.y > p_size)
                        p_size = m.size.y;
                    if (m.size.z > p_size)
                        p_size = m.size.z;
                }
                vis.box.grow(p_size * m_nlc_size);
                if (m_Def->m_nlc_wind_lean > 0.f || m_Def->m_nlc_wind_carry > 0.f) // NLC: as far as a storm moves them in ParticleRenderStream
                {
                    const float h = std::max(vis.box.y2 - nlc_ground_y(), 0.f), w = m_Def->m_nlc_wind_lean * h * (0.4f + h) + m_Def->m_nlc_wind_carry * oldest;
                    vis.box.x1 -= w;
                    vis.box.x2 += w;
                    vis.box.z1 -= w;
                    vis.box.z2 += w;
                }
                vis.box.getsphere(vis.sphere.P, vis.sphere.R);
            }
            if (m_RT_Flags.is(flRT_DefferedStop) && (0 == p_cnt))
            {
                m_RT_Flags.set(flRT_Playing | flRT_DefferedStop, FALSE);
                break;
            }
        }
    }
    else
    {
        vis.box.set(m_InitialPosition, m_InitialPosition);
        vis.box.grow(EPS_L);
        vis.box.getsphere(vis.sphere.P, vis.sphere.R);
    }
}

BOOL CParticleEffect::Compile(CPEDef* def)
{
    m_Def = def;

    if (m_Def)
    {
        // refresh shader
        RefreshShader();

        // append actions
        IReader F(m_Def->m_Actions.pointer(), m_Def->m_Actions.size());

        ParticleManager()->LoadActions(m_HandleActionList, F, m_Def->m_copFormat);
        m_Def->nlc_set_kill_age(ParticleManager()->GetKillAge(m_HandleActionList)); // NLC .53: end-of-life fade
        ParticleManager()->SetMaxParticles(m_HandleEffect, m_Def->m_MaxParticles);
        ParticleManager()->SetCallback(m_HandleEffect, OnEffectParticleBirth, OnEffectParticleDead, this, 0);

        // time limit
        if (m_Def->m_Flags.is(CPEDef::dfTimeLimit))
            m_fElapsedLimit = m_Def->m_fTimeLimit;
    }

    return TRUE;
}

void CParticleEffect::SetBirthDeadCB(PAPI::OnBirthParticleCB bc, PAPI::OnDeadParticleCB dc, void* owner, u32 p) const
{
    ParticleManager()->SetCallback(m_HandleEffect, bc, dc, owner, p);
}

u32 CParticleEffect::ParticlesCount() { return ParticleManager()->GetParticlesCount(m_HandleEffect); }

bool CParticleEffect::GetVisibleBox(Fbox& box, const float min_visibility)
{
    Particle* particles;
    u32 p_cnt;
    ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);

    bool any = false;
    for (u32 i = 0; i < p_cnt; ++i)
    {
        const Particle& m = particles[i];
        // additive sprites show by their colour, blended ones by their alpha: both scale with colour x alpha
        if (m.colorA * std::max({m.colorR, m.colorG, m.colorB}) < min_visibility)
            continue;

        const float r = std::max(m.size.x, m.size.y) * 0.5f * m_nlc_size;
        const Fvector pos = nlc_drawn_at(m);
        Fbox p;
        p.set(pos.x - r, pos.y - r, pos.z - r, pos.x + r, pos.y + r, pos.z + r);
        if (any)
            box.merge(p);
        else
            box.set(p);
        any = true;
    }
    return any;
}

void CParticleEffect::Depart()
{
    dxParticleCustom::Depart();

    ParticleManager()->StopEffect(m_HandleEffect, m_HandleActionList, FALSE);

    m_RT_Flags.zero();
    m_fElapsedLimit = 0.f;
    m_MemDT = 0;
    m_InitialPosition.set(0, 0, 0);
    m_XFORM.identity();
    m_nlc_color.set(1.f, 1.f, 1.f, 1.f); // NLC
    m_nlc_tilt = false;
    m_nlc_shade = 0.f;
    m_nlc_size = 1.f;
    m_nlc_tall = 1.f;
    m_nlc_touch.set(0.f, 0.f, 0.f);
    m_nlc_touch_size = 0.f;
    std::fill_n(m_nlc_out, 8, 0.f);
    m_nlc_fading = 0.f;
    m_nlc_ground.identity();
    m_nlc_kick_taken = m_nlc_kick_asked.load(std::memory_order_relaxed);
    m_nlc_kick_r = -1.f;
    m_nlc_swarm_next = {};
    m_nlc_swarm_tears = m_nlc_swarm_bursts = 0;
    m_nlc_swarm_known = false;
    m_nlc_swarm_busy = true;
    m_nlc_swarm_fall = m_nlc_swarm_rise = 0.f;
    m_nlc_swarm_new = 0;
    m_nlc_swarm_fade = 0.f;
    vis.clear();
}

//------------------------------------------------------------------------------
// Render
//------------------------------------------------------------------------------
void CParticleEffect::Copy(dxRender_Visual*) { FATAL("Can't duplicate particle system - NOT IMPLEMENTED"); }

void CParticleEffect::OnDeviceCreate()
{
    if (m_Def)
    {
        if (m_Def->m_Flags.is(CPEDef::dfSprite))
        {
            geom.create(FVF::F_LIT, RImplementation.Vertex.Buffer(), RImplementation.QuadIB);
            shader = m_Def->m_CachedShader;
        }
    }
}

void CParticleEffect::OnDeviceDestroy()
{
    if (m_Def)
    {
        if (m_Def->m_Flags.is(CPEDef::dfSprite))
        {
            geom.destroy();
            shader.destroy();
        }
    }
}

IC void FillSprite(FVF::LIT*& pv, const Fvector& T, const Fvector& R, const Fvector& pos, const Fvector2& lt, const Fvector2& rb, float r1, float r2, u32 clr, float sina, float cosa)
{
    ZoneScoped;

    __m128 Vr, Vt, _T, _R, _pos, _zz, _sa, _ca, a, b, c, d;

    _sa = _mm_set1_ps(sina);
    _ca = _mm_set1_ps(cosa);

    _T = _mm_load_ss((float*)&T.x);
    _T = _mm_loadh_pi(_T, (__m64*)&T.y);

    _R = _mm_load_ss((float*)&R.x);
    _R = _mm_loadh_pi(_R, (__m64*)&R.y);

    _pos = _mm_load_ss((float*)&pos.x);
    _pos = _mm_loadh_pi(_pos, (__m64*)&pos.y);

    _zz = _mm_setzero_ps();

    Vr = _mm_mul_ps(_mm_set1_ps(r1), _mm_add_ps(_mm_mul_ps(_T, _sa), _mm_mul_ps(_R, _ca)));
    Vt = _mm_mul_ps(_mm_set1_ps(r2), _mm_sub_ps(_mm_mul_ps(_T, _ca), _mm_mul_ps(_R, _sa)));

    a = _mm_sub_ps(Vt, Vr);
    b = _mm_add_ps(Vt, Vr);
    c = _mm_sub_ps(_zz, a);
    d = _mm_sub_ps(_zz, b);

    a = _mm_add_ps(a, _pos);
    d = _mm_add_ps(d, _pos);
    b = _mm_add_ps(b, _pos);
    c = _mm_add_ps(c, _pos);

    _mm_store_ss((float*)&pv->p.x, d);
    _mm_storeh_pi((__m64*)&pv->p.y, d);
    pv->color = clr;
    pv->t.set(lt.x, rb.y);
    pv++;

    _mm_store_ss((float*)&pv->p.x, a);
    _mm_storeh_pi((__m64*)&pv->p.y, a);
    pv->color = clr;
    pv->t.set(lt.x, lt.y);
    pv++;

    _mm_store_ss((float*)&pv->p.x, c);
    _mm_storeh_pi((__m64*)&pv->p.y, c);
    pv->color = clr;
    pv->t.set(rb.x, rb.y);
    pv++;

    _mm_store_ss((float*)&pv->p.x, b);
    _mm_storeh_pi((__m64*)&pv->p.y, b);
    pv->color = clr;
    pv->t.set(rb.x, lt.y);
    pv++;
}

IC void FillSprite(FVF::LIT*& pv, const Fvector& pos, const Fvector& dir, const Fvector2& lt, const Fvector2& rb, float r1, float r2, u32 clr, float sina, float cosa)
{
    ZoneScoped;

    const Fvector& T = dir;
    Fvector R;

    // R.crossproduct(T,Device.vCameraDirection).normalize_safe();

    __m128 _t, _t1, _t2, _r, _r1, _r2;

    // crossproduct

    _t = _mm_load_ss((float*)&T.x);
    _t = _mm_loadh_pi(_t, (__m64*)&T.y);

    _r = _mm_load_ss((float*)&Device.vCameraDirection.x);
    _r = _mm_loadh_pi(_r, (__m64*)&Device.vCameraDirection.y);

    _t1 = _mm_shuffle_ps(_t, _t, _MM_SHUFFLE(0, 3, 1, 2));
    _t2 = _mm_shuffle_ps(_t, _t, _MM_SHUFFLE(2, 0, 1, 3));

    _r1 = _mm_shuffle_ps(_r, _r, _MM_SHUFFLE(2, 0, 1, 3));
    _r2 = _mm_shuffle_ps(_r, _r, _MM_SHUFFLE(0, 3, 1, 2));

    _t1 = _mm_mul_ps(_t1, _r1);
    _t2 = _mm_mul_ps(_t2, _r2);

    _t1 = _mm_sub_ps(_t1, _t2); // z | y | 0 | x

    // normalize_safe

    _t2 = _mm_mul_ps(_t1, _t1); // zz | yy | 00 | xx
    _r1 = _mm_movehl_ps(_t2, _t2); // zz | yy | zz | yy
    _t2 = _mm_add_ss(_t2, _r1); // zz | yy | 00 | xx + yy
    _r1 = _mm_shuffle_ps(_r1, _r1, _MM_SHUFFLE(1, 1, 1, 1)); // zz | zz | zz | zz
    _t2 = _mm_add_ss(_t2, _r1); // zz | yy | 00 | xx + yy + zz

    _r1 = _mm_set_ss(std::numeric_limits<float>::min());

    if (_mm_comigt_ss(_t2, _r1))
    {
        _t2 = _mm_rsqrt_ss(_t2);
        _t2 = _mm_shuffle_ps(_t2, _t2, _MM_SHUFFLE(0, 0, 0, 0));
        _t1 = _mm_mul_ps(_t1, _t2);
    }

    _mm_store_ss((float*)&R.x, _t1);
    _mm_storeh_pi((__m64*)&R.y, _t1);

    FillSprite(pv, T, R, pos, lt, rb, r1, r2, clr, sina, cosa);
}

extern ENGINE_API float psHUD_FOV;

__forceinline void magnitude_sse(Fvector& vec, float& res)
{
    __m128 tv, tu;

    tv = _mm_load_ss((float*)&vec.x); // tv = 0 | 0 | 0 | x
    tv = _mm_loadh_pi(tv, (__m64*)&vec.y); // tv = z | y | 0 | x
    tv = _mm_mul_ps(tv, tv); // tv = zz | yy | 0 | xx
    tu = _mm_movehl_ps(tv, tv); // tu = zz | yy | zz | yy
    tv = _mm_add_ss(tv, tu); // tv = zz | yy | 0 | xx + yy
    tu = _mm_shuffle_ps(tu, tu, _MM_SHUFFLE(1, 1, 1, 1)); // tu = zz | zz | zz | zz
    tv = _mm_add_ss(tv, tu); // tv = zz | yy | 0 | xx + yy + zz
    tv = _mm_sqrt_ss(tv); // tv = zz | yy | 0 | sqrt( xx + yy + zz )

    _mm_store_ss((float*)&res, tv);
}

void ParticleRenderStream(CParticleEffect& pPE, PAPI::Particle* particles, FVF::LIT* pv, u32 p_from, u32 p_to)
{
    float sina = 0.0f, cosa = 0.0f;
    // Xottab_DUTY: changed angle to be float instead of DWORD
    // But it must be 0xFFFFFFFF or otherwise some particles won't play
    float angle = float(0xFFFFFFFF); // XXX: check if we can replace with flt_max

    // NLC .53: end-of-life fade of listed effects ( CPEDef::nlc_end_fade, PARTICLE_LIGHTING_DESIGN.md 13 ): the last
    // part of each particle's life before its PAKillOld age, render only ( the simulation is unchanged )
    float fade_window{}, fade_kill{};
    const int fade_mode = pPE.m_Def->nlc_end_fade(fade_window, fade_kill);
    const float stopped = pPE.m_Def->m_nlc_fade_out > 0.f ? std::clamp(1.f - pPE.m_nlc_fading / pPE.m_Def->m_nlc_fade_out, 0.f, 1.f) : 1.f; // NLC

    Fvector wind{}; // NLC: [nlc_fumes], the wind here
    const bool windy = (pPE.m_Def->m_nlc_wind_lean > 0.f || pPE.m_Def->m_nlc_wind_carry > 0.f) && !pPE.m_RT_Flags.is(CParticleEffect::flRT_XFORM) && !ps_ssfx_is_underground;
    if (windy)
    {
        const CEnvironment& env = g_pGamePersistent->Environment();
        const float open = 1.f - std::clamp((pPE.m_nlc_shade - 0.2f) / 0.4f, 0.f, 1.f); // as CCustomZone::nlc_haze_update
        wind.mul(env.nlc_downwind, std::clamp(env.CurrentEnv->wind_velocity * 0.001f, 0.f, 1.f) * open);
    }

    for (u32 i = p_from; i < p_to; i++)
    {
        Particle& m = particles[i];

        float fade_rgb = 1.f, fade_a = 1.f;
        if (fade_mode != CPEDef::nlcFadeNone)
        {
            const float left = fade_kill - m.age;
            if (left < fade_window)
            {
                const float f = std::clamp(left / fade_window, 0.f, 1.f);
                if (fade_mode != CPEDef::nlcFadeAlpha)
                    fade_rgb = f;
                if (fade_mode != CPEDef::nlcFadeColor)
                    fade_a = f;
            }
        }
        const Fcolor& k = pPE.m_nlc_color; // NLC: runtime colour scale
        const u32 clr = color_rgba_f(m.colorR * fade_rgb * k.r, m.colorG * fade_rgb * k.g, m.colorB * fade_rgb * k.b, m.colorA * fade_a * k.a * stopped);

        Fvector2 lt, rb;
        lt.set(0.f, 0.f);
        rb.set(1.f, 1.f);

        _mm_prefetch((char*)&particles[i + 1], _MM_HINT_NTA);

        if (angle != m.rot.x)
        {
            angle = m.rot.x;
            sina = std::sinf(angle);
            cosa = std::cosf(angle);
        }

        _mm_prefetch(64 + (char*)&particles[i + 1], _MM_HINT_NTA);

        if (pPE.m_Def->m_Flags.is(CPEDef::dfFramed))
            pPE.m_Def->m_Frame.CalculateTC(iFloor(float(m.frame) / 255.f), lt, rb);

        Fvector pos = pPE.nlc_drawn_at(m); // NLC: nlc_set_size
        if (windy)
        {
            const float h = std::max(pos.y - pPE.nlc_ground_y(), 0.f);
            pos.mad(wind, pPE.m_Def->m_nlc_wind_lean * h * (0.4f + h) + pPE.m_Def->m_nlc_wind_carry * m.age);
        }
        float r_x = m.size.x * 0.5f;
        float r_y = m.size.y * 0.5f;
        float speed = 0.0f;

        BOOL speed_calculated = FALSE;

        if (pPE.m_Def->m_Flags.is(CPEDef::dfVelocityScale))
        {
            magnitude_sse(m.vel, speed);
            speed_calculated = TRUE;
            r_x += speed * pPE.m_Def->m_VelocityScale.x;
            r_y += speed * pPE.m_Def->m_VelocityScale.y;
        }
        r_x *= pPE.m_nlc_size;
        r_y *= pPE.m_nlc_size;

        if (pPE.m_Def->m_Flags.is(CPEDef::dfAlignToPath))
        {
            if (!speed_calculated)
                magnitude_sse(m.vel, speed);

            if ((speed < EPS_S) && pPE.m_Def->m_Flags.is(CPEDef::dfWorldAlign))
            {
                Fmatrix M;
                M.setXYZ(pPE.m_Def->m_APDefaultRotation);
                if (pPE.m_RT_Flags.is(CParticleEffect::flRT_XFORM))
                {
                    Fvector p;
                    pPE.m_XFORM.transform_tiny(p, pos);
                    M.mulA_43(pPE.m_XFORM);
                    FillSprite(pv, M.k, M.i, p, lt, rb, r_x, r_y, clr, sina, cosa);
                }
                else
                {
                    FillSprite(pv, M.k, M.i, pos, lt, rb, r_x, r_y, clr, sina, cosa);
                }
            }
            else if ((speed >= EPS_S) && pPE.m_Def->m_Flags.is(CPEDef::dfFaceAlign))
            {
                Fmatrix M;
                M.identity();
                M.k.div(m.vel, speed);
                M.j.set(0, 1, 0);
                if (_abs(M.j.dotproduct(M.k)) > .99f)
                    M.j.set(0, 0, 1);
                M.i.crossproduct(M.j, M.k);
                M.i.normalize();
                M.j.crossproduct(M.k, M.i);
                M.j.normalize();

                if (pPE.m_RT_Flags.is(CParticleEffect::flRT_XFORM))
                {
                    Fvector p;
                    pPE.m_XFORM.transform_tiny(p, pos);
                    M.mulA_43(pPE.m_XFORM);
                    FillSprite(pv, M.j, M.i, p, lt, rb, r_x, r_y, clr, sina, cosa);
                }
                else
                {
                    FillSprite(pv, M.j, M.i, pos, lt, rb, r_x, r_y, clr, sina, cosa);
                }
            }
            else
            {
                Fvector dir;
                if (speed >= EPS_S)
                    dir.div(m.vel, speed);
                else
                    dir.setHP(-pPE.m_Def->m_APDefaultRotation.y, -pPE.m_Def->m_APDefaultRotation.x);

                if (pPE.m_RT_Flags.is(CParticleEffect::flRT_XFORM))
                {
                    Fvector p, d;
                    pPE.m_XFORM.transform_tiny(p, pos);
                    pPE.m_XFORM.transform_dir(d, dir);
                    FillSprite(pv, p, d, lt, rb, r_x, r_y, clr, sina, cosa);
                }
                else
                {
                    FillSprite(pv, pos, dir, lt, rb, r_x, r_y, clr, sina, cosa);
                }
            }
        }
        else
        {
            if (pPE.m_RT_Flags.is(CParticleEffect::flRT_XFORM))
            {
                Fvector p;
                pPE.m_XFORM.transform_tiny(p, pos);
                FillSprite(pv, Device.vCameraTop, Device.vCameraRight, p, lt, rb, r_x, r_y, clr, sina, cosa);
            }
            else
            {
                FillSprite(pv, Device.vCameraTop, Device.vCameraRight, pos, lt, rb, r_x, r_y, clr, sina, cosa);
            }
        }
    }
}

void CParticleEffect::Render(CBackend& cmd_list, float, bool)
{
    if (ps_r2_ls_flags_ext.test(R2FLAGEXT_DISABLE_PARTICLES))
        return;

    // Get a pointer to the particles in gp memory
    PAPI::Particle* particles;
    u32 p_cnt;
    ParticleManager()->GetParticles(m_HandleEffect, particles, p_cnt);

    if (p_cnt > 0)
    {
        if (m_Def && m_Def->m_Flags.is(CPEDef::dfSprite))
        {
            u32 dwOffset, dwCount{p_cnt * 4};

            FVF::LIT* pv_start = (FVF::LIT*)RImplementation.Vertex.Lock(dwCount, geom->vb_stride, dwOffset);

            ParticleRenderStream(*this, particles, pv_start, 0, p_cnt);

            RImplementation.Vertex.Unlock(dwCount, geom->vb_stride);

            if (nlc_cost::on && nlc_cost::current) // NLC: r_nlc_cost, the area of a tagged effect
            {
                const float px = Device.mProject._22 * 0.5f, aspect = float(Device.dwHeight) / float(Device.dwWidth);
                float screens = 0.f, m2 = 0.f;
                for (u32 i = 0; i < p_cnt; ++i)
                {
                    Fvector at = nlc_drawn_at(particles[i]);
                    if (m_RT_Flags.is(flRT_XFORM))
                        m_XFORM.transform_tiny(at);
                    const float area = _abs(particles[i].size.x * particles[i].size.y) * m_nlc_size * m_nlc_size, d = std::max(at.distance_to(Device.vCameraPosition), 0.2f);
                    m2 += area;
                    screens += std::min(area * px * px / (d * d) * aspect, 1.f);
                }
                nlc_cost::sprites(nlc_cost::current, p_cnt, screens, m2);
            }

            {
                const CHUDTransformHelper initializer(cmd_list, false);

                if (GetHudMode())
                {
                    initializer.SetHUDMode();

                    RImplementation.rmNear(cmd_list);
                    ApplyTexgen(cmd_list, Device.mFullTransform);
                }

                cmd_list.set_xform_world(Fidentity);
                cmd_list.set_Geometry(geom);

                // NLC .52: emissive class of this effect for the lit particle shaders ( nlc_particle_ps.h ); other shaders
                // drawing a particle effect do not declare it
                static const shared_str s_nlc_ptcl_class{"nlc_ptcl_class"};
                if (const ref_constant C = cmd_list.get_c(s_nlc_ptcl_class))
                    cmd_list.set_c(C._get(), m_Def->nlc_emissive(), m_nlc_shade, m_Def->m_nlc_pool, m_Def->m_nlc_pool_radius * m_nlc_size); // zw: nlc_gas.ps

                // NLC: a film on the ground ( nlc_film.h ) finds its place by the G-buffer: middle, half the card's size; the ground's normal
                static const shared_str s_nlc_ptcl_at{"nlc_ptcl_at"}, s_nlc_ptcl_up{"nlc_ptcl_up"};
                if (const ref_constant C = cmd_list.get_c(s_nlc_ptcl_at))
                    cmd_list.set_c(C._get(), m_nlc_ground.c.x, m_nlc_ground.c.y, m_nlc_ground.c.z, std::max(particles[0].size.x * m_nlc_size * 0.5f, 0.01f));
                if (const ref_constant C = cmd_list.get_c(s_nlc_ptcl_up))
                    cmd_list.set_c(C._get(), m_nlc_ground.j.x, m_nlc_ground.j.y, m_nlc_ground.j.z, m_nlc_size);
                static const shared_str s_nlc_ptcl_out{"nlc_ptcl_out"}, s_nlc_ptcl_out2{"nlc_ptcl_out2"}; // how far the gas may spread, 1 / m
                if (const ref_constant C = cmd_list.get_c(s_nlc_ptcl_out))
                    cmd_list.set_c(C._get(), m_nlc_out[0], m_nlc_out[1], m_nlc_out[2], m_nlc_out[3]);
                if (const ref_constant C = cmd_list.get_c(s_nlc_ptcl_out2))
                    cmd_list.set_c(C._get(), m_nlc_out[4], m_nlc_out[5], m_nlc_out[6], m_nlc_out[7]);
                static const shared_str s_nlc_ptcl_touch{"nlc_ptcl_touch"}; // the wave in it: m from the middle, its age, its size
                if (const ref_constant C = cmd_list.get_c(s_nlc_ptcl_touch))
                    cmd_list.set_c(C._get(), m_nlc_touch.x - m_nlc_ground.c.x, m_nlc_touch.z - m_nlc_ground.c.z, particles[0].age, m_nlc_touch_size);

                cmd_list.set_CullMode(m_Def->m_Flags.is(CPEDef::dfCulling) ? (m_Def->m_Flags.is(CPEDef::dfCullCCW) ? CULL_CCW : CULL_CW) : CULL_NONE);
                cmd_list.Render(D3DPT_TRIANGLELIST, dwOffset, 0, dwCount, 0, dwCount / 2);
                cmd_list.set_CullMode(CULL_CCW);

                if (GetHudMode())
                {
                    initializer.SetDefaultMode();

                    RImplementation.rmNormal(cmd_list);
                    ApplyTexgen(cmd_list, Device.mFullTransform);
                }
            }
        }
    }
}
