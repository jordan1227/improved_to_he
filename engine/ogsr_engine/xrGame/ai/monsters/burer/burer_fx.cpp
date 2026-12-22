// NLC: short burer effects (burer_fx.h)
#include "stdafx.h"
#include "burer_fx.h"
#include "../../../level.h"
#include "../../../ParticlesObject.h"
#include "../../../player_hud.h"
#include "../../../actor.h"
#include "../../../nlc_view_lock.h"
#include "script_engine.h"
#include "ai_sounds.h"
#include "../../../ai_space.h"
#include "../../../../xr_3da/CameraBase.h"
#include "../../../../xr_3da/IGame_Persistent.h"
#include "../../../../xr_3da/Environment.h"
#include "../../../../Include/xrRender/ParticleCustom.h"

namespace nlc_burer_fx
{
namespace
{
struct SActive
{
    SPlay p;
    CParticlesObject* ps{};
    u32 start{};
};
xr_vector<SActive> s_active; // main thread only
constexpr size_t max_active = 24;

struct SJolt
{
    bool on{};
    u32 start{}, ms{};
    float k{};
    float yaw{}, pitch{}, shake{}; // rad
    float phase{};
    float yaw_now{}, pitch_now{}; // what the camera carries now
    float yaw_from{}, pitch_from{}; // left over from the one before, fades out
    CCameraBase* camera{}; // compared only
} s_jolt;
SNearMiss s_near_demo; // console, its sound is let go in clear()

float jolt_smooth(float u)
{
    u = std::clamp(u, 0.f, 1.f);
    return u * u * (3.f - 2.f * u);
}

// thrown to one side at once, then back to where it was: the aim is not turned for good
void jolt_update()
{
    SJolt& j = s_jolt;
    if (!j.on)
        return;
    CActor* actor = Actor();
    CCameraBase* camera = actor && actor->g_Alive() ? actor->cam_Active() : nullptr;
    if (!camera || camera != j.camera || nlc_view_lock::active()) // the lock writes the angles itself
    {
        j = SJolt();
        return;
    }
    const float u = float(Device.dwTimeGlobal - j.start) / float(j.ms);
    float yaw = 0.f, pitch = 0.f;
    if (u < 1.f)
    {
        constexpr float out = 0.13f; // share of the time on the way out
        const float f = u < out ? jolt_smooth(u / out) : 1.f - jolt_smooth((u - out) / (1.f - out));
        const float t = float(Device.dwTimeGlobal - j.start) * 0.001f, s = j.shake * _min(u / out, 1.f) * (1.f - u) * (1.f - u);
        const float left = 1.f - jolt_smooth(u / out);
        yaw = j.yaw * f + j.yaw_from * left + s * _sin(PI_MUL_2 * 9.f * t + j.phase);
        pitch = j.pitch * f + j.pitch_from * left + s * 0.7f * _sin(PI_MUL_2 * 11.7f * t + j.phase * 1.7f);
    }
    camera->yaw += yaw - j.yaw_now;
    j.yaw_now = yaw;
    // not past the limit: the next mouse move would turn it over to the other one. Only what was really added is taken back
    const float before = camera->pitch;
    float after = before + pitch - j.pitch_now;
    if (camera->bClampPitch && before >= camera->lim_pitch[0] && before <= camera->lim_pitch[1])
        clamp(after, camera->lim_pitch[0], camera->lim_pitch[1]);
    camera->pitch = after;
    j.pitch_now += after - before;
    if (u >= 1.f)
        j = SJolt();
}
} // namespace

void SNearMiss::load(LPCSTR section)
{
    radius = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_radius", 0.f);
    full = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_full", 1.f);
    jolt = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_jolt", 7.f);
    shake = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_shake", 4.f);
    ms = _max(READ_IF_EXISTS(pSettings, r_u32, section, "nlc_near_miss_ms", 700), 100u);
    look = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_look_k", 0.7f);
    hold = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_near_miss_look_hold_ms", 300);
    recover = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_near_miss_look_recover_ms", 1200);
    dull = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_dull", 0.5f);
    dull_gain = READ_IF_EXISTS(pSettings, r_float, section, "nlc_knock_dull_gain", 1.f);
    dull_hf = READ_IF_EXISTS(pSettings, r_float, section, "nlc_knock_dull_hf", 1.f);
    wall_k = READ_IF_EXISTS(pSettings, r_float, section, "nlc_near_miss_wall_k", 0.5f);
    LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, "nlc_snd_near_miss", "");
    if (radius > 0.f && name && name[0])
        ::Sound->create(snd, name, st_Effect, SOUND_TYPE_WORLD);
}

float SNearMiss::strength(float dist) const
{
    if (dist >= radius)
        return 0.f;
    return dist <= full ? 1.f : powf((radius - dist) / (radius - full), 1.3f);
}

void near_miss(const SNearMiss& cfg, float k, const Fvector& at, bool passed)
{
    CActor* actor = Actor();
    if (!actor || !actor->g_Alive() || !(k > 0.f))
        return;
    k = _min(k, 1.f);

    // away from the side it went by on; over his head: down
    const Fvector off = Fvector().sub(at, Device.vCameraPosition);
    float side = off.dotproduct(Device.vCameraRight), up = off.dotproduct(Device.vCameraTop);
    const float len = _sqrt(side * side + up * up);
    if (len > 0.05f)
    {
        side /= len;
        up /= len;
    }
    else
    {
        side = ::Random.randI(2) ? 1.f : -1.f;
        up = 0.f;
    }
    CCameraBase* camera = actor->cam_Active();
    if (camera && !nlc_view_lock::active() && (!s_jolt.on || s_jolt.k * (1.f - float(Device.dwTimeGlobal - s_jolt.start) / float(s_jolt.ms)) < k))
    {
        // through a scope the same angle is a much bigger jump
        const float zoom = std::clamp(camera->f_fov / g_fov, 0.3f, 1.f), amount = deg2rad(cfg.jolt) * k * zoom;
        SJolt j;
        j.on = true;
        j.start = Device.dwTimeGlobal;
        j.ms = cfg.ms;
        j.k = k;
        j.yaw = -side * amount; // yaw grows to the right, pitch down
        j.pitch = up * amount * 0.6f;
        j.shake = deg2rad(cfg.shake) * k * zoom;
        j.phase = ::Random.randF(0.f, PI_MUL_2);
        j.camera = camera;
        if (s_jolt.on && s_jolt.camera == camera)
        {
            j.yaw_now = j.yaw_from = s_jolt.yaw_now;
            j.pitch_now = j.pitch_from = s_jolt.pitch_now;
        }
        s_jolt = j;
    }
    if (cfg.look < 1.f)
        nlc_look_knock(1.f - (1.f - cfg.look) * k, cfg.hold, cfg.recover);
    luabind::functor<void> func;
    if (cfg.dull > 0.f && (cfg.dull_gain < 1.f || cfg.dull_hf < 1.f) && ai().script_engine().functor("bind_monster.burer_dull", func))
        func(cfg.dull_gain, cfg.dull_hf, cfg.hold, cfg.recover, _min(k * cfg.dull, 1.f));
    if (passed && cfg.snd._handle())
    {
        ref_sound snd = cfg.snd;
        Fvector pos = at;
        float volume = 0.35f + 0.65f * k, pitch = ::Random.randF(0.95f, 1.05f);
        ::Sound->play_no_feedback(snd, nullptr, 0, 0.f, &pos, &volume, &pitch);
    }
}

float daylight()
{
    if (!g_pGamePersistent || !g_pGamePersistent->Environment().CurrentEnv)
        return 1.f;
    const CEnvDescriptorMixer& env = *g_pGamePersistent->Environment().CurrentEnv;
    const float lum = (env.ambient.x + env.ambient.y + env.ambient.z + env.hemi_color.x + env.hemi_color.y + env.hemi_color.z) / 3.f;
    return std::clamp(lum / nlc_ptcl_cfg().ref_ambient, 0.f, 1.f);
}

CParticlesObject* create(LPCSTR particle, const Fvector& pos)
{
    if (!particle || !particle[0])
        return nullptr;
    CParticlesObject* ps = CParticlesObject::Create(particle, FALSE);
    Fmatrix m;
    m.translate(pos);
    ps->SetXFORM(m);
    ps->nlc_set_color(0.f, 0.f, 0.f, 0.f);
    ps->Play(false);
    return ps;
}

void destroy(CParticlesObject*& ps)
{
    if (!ps)
        return;
    ps->Stop(FALSE);
    CParticlesObject::Destroy(ps);
    ps = nullptr;
}

void field(CParticlesObject* ps, const Fvector& pos, float radius, float squash, float heat, float bright)
{
    if (!ps)
        return;
    Fmatrix m;
    m.translate(pos);
    ps->SetXFORM(m);
    ps->nlc_set_color(std::clamp(bright, 0.f, 1.f), std::clamp(radius / field_radius_max, 0.f, 1.f), std::clamp(squash, 0.2f, 1.f), std::clamp(heat, 0.f, 1.f));
}

float front_size(float life)
{
    const float q = std::clamp(life * 2.f, 0.f, 1.f), f = std::clamp(life * 2.f - 1.f, 0.f, 1.f);
    const float s0 = 0.42f * (0.75f + 0.25f * q);
    return s0 + (1.f - s0) * f * f * (3.f - 2.f * f);
}

float front_life(float life_at_release, float flown)
{
    const float left = _max(0.5f - life_at_release, 0.f); // what the charge did not get to: made up over the first metres
    const float catch_up = left * 3.f;
    if (flown < catch_up)
        return life_at_release + left * flown / catch_up;
    return 0.5f + 0.5f * _min((flown - catch_up) / front_grow, 1.f);
}

// octahedral: a direction as two numbers, 0 - 1
static Fvector2 pack_dir(const Fvector& dir)
{
    const float sum = _max(_abs(dir.x) + _abs(dir.y) + _abs(dir.z), 0.001f);
    float x = dir.x / sum, y = dir.y / sum;
    if (dir.z < 0.f)
    {
        const float fx = (1.f - _abs(y)) * (x >= 0.f ? 1.f : -1.f);
        y = (1.f - _abs(x)) * (y >= 0.f ? 1.f : -1.f);
        x = fx;
    }
    return Fvector2().set(std::clamp(x * 0.5f + 0.5f, 0.f, 1.f), std::clamp(y * 0.5f + 0.5f, 0.f, 1.f));
}

void front(CParticlesObject* ps, const Fvector& pos, const Fvector& dir, float life, float bright)
{
    if (!ps)
        return;
    const Fvector2 d = pack_dir(dir);
    Fmatrix m;
    m.translate(pos);
    ps->SetXFORM(m);
    ps->nlc_set_color(std::clamp(bright, 0.f, 1.f), std::clamp(life, 0.f, 1.f), d.x, d.y);
}

void hit_light(CParticlesObject* ps, const Fvector& centre, const Fvector& dir, float age, float strain, float bright)
{
    if (!ps)
        return;
    // five values in four channels: the direction needs 5 bits each, the wear gets the 3 + 3 bits left
    const Fvector2 d = pack_dir(dir);
    const u32 wear = u32(std::clamp(strain, 0.f, 1.f) * 63.f + 0.5f);
    const u32 b = (u32(d.x * 31.f + 0.5f) << 3) | (wear >> 3), a = (u32(d.y * 31.f + 0.5f) << 3) | (wear & 7);
    Fmatrix m;
    m.translate(centre);
    ps->SetXFORM(m);
    ps->nlc_set_color(std::clamp(bright, 0.f, 1.f), std::clamp(age, 0.f, 1.f), (float(b) + 0.25f) / 255.f, (float(a) + 0.25f) / 255.f);
}

void play(const SPlay& p)
{
    if (!g_pGameLevel || !p.particle || !p.particle[0] || !p.ms || s_active.size() >= max_active)
        return;
    SActive a;
    a.p = p;
    a.start = Device.dwTimeGlobal + p.delay;
    Fvector pos = p.pos;
    if (p.follow != u16(-1))
        if (const CObject* O = Level().Objects.net_Find(p.follow))
            pos.add(O->Position());
    a.ps = create(p.particle, pos);
    if (a.ps)
        s_active.push_back(a);
}

void on_frame()
{
    jolt_update();
    const u32 now = Device.dwTimeGlobal;
    xr_vector<SPlay> next; // not played from inside the loop: it would move s_active
    for (size_t i = 0; i < s_active.size();)
    {
        SActive& a = s_active[i];
        if (now < a.start && a.start - now <= a.p.delay)
        {
            ++i;
            continue;
        }
        const CObject* followed = a.p.follow != u16(-1) ? Level().Objects.net_Find(a.p.follow) : nullptr;
        const float q = float(now - a.start) / float(a.p.ms);
        if (q >= 1.f || (a.p.follow != u16(-1) && !followed))
        {
            if (a.p.front)
            {
                SPlay ring;
                ring.pulse = true;
                ring.particle = "nlc\\burer_pulse";
                ring.pos.mad(a.p.pos, a.p.vel, float(a.p.ms - _min(a.p.charge, a.p.ms)) * 0.001f);
                ring.r0 = 0.95f;
                ring.r1 = 2.4f;
                ring.heat0 = 0.85f;
                ring.heat1 = 0.1f;
                ring.ms = 900;
                next.push_back(ring);
            }
            destroy(a.ps);
            s_active.erase(s_active.begin() + i);
            continue;
        }
        if (a.p.front)
        {
            const float age = float(now - a.start), flying = _max(age - float(a.p.charge), 0.f) * 0.001f;
            Fvector at;
            at.mad(a.p.pos, a.p.vel, flying);
            const float life = flying > 0.f ? front_life(0.5f, a.p.vel.magnitude() * flying) : 0.5f * _min(age / _max(float(a.p.charge), 1.f), 1.f);
            front(a.ps, at, a.p.dir, life, a.p.bright * (0.55f + 0.45f * daylight()));
            ++i;
            continue;
        }
        Fvector pos = a.p.pos;
        if (followed)
            pos.add(followed->Position());
        pos.mad(a.p.vel, float(now - a.start) * 0.001f);

        if (a.p.shield || a.p.light)
        {
            const float day = 0.6f + 0.4f * daylight();
            if (a.p.light)
                hit_light(a.ps, pos, a.p.dir, q, a.p.heat0, a.p.bright * day * _min((1.f - q) * 3.6f, 1.f));
            else
            {
                Fmatrix m;
                m.translate(pos);
                a.ps->SetXFORM(m);
                a.ps->nlc_set_color(day * std::clamp(_min(q, 1.f - q) * 10.f, 0.f, 1.f), std::clamp(a.p.r1 * 0.5f, 0.f, 1.f), 0.f, a.p.heat0);
            }
            ++i;
            continue;
        }

        if (a.p.ripple)
        {
            Fmatrix m;
            m.translate(pos);
            a.ps->SetXFORM(m);
            a.ps->nlc_set_color(std::clamp(a.p.bright * (0.55f + 0.45f * daylight()), 0.f, 1.f), std::clamp(q, 0.f, 1.f), std::clamp(a.p.r1 * 0.5f, 0.f, 1.f), 0.f);
            ++i;
            continue;
        }

        // fast at first, then it runs out of breath
        const float out = a.p.hold ? q : (a.p.blast ? (1.f - expf(-3.127f * q)) / (1.f - expf(-3.127f)) : powf(q, 0.55f));
        const float radius = a.p.r0 + (a.p.r1 - a.p.r0) * out;
        const float heat = a.p.heat0 + (a.p.heat1 - a.p.heat0) * q;
        const float fade = a.p.hold ? std::clamp(_min(q, 1.f - q) * 8.f, 0.f, 1.f) : powf(1.f - q, 1.4f);
        const float bright = a.p.bright * fade * (0.55f + 0.45f * daylight());
        if (a.p.pulse)
        {
            Fmatrix m;
            m.translate(pos);
            a.ps->SetXFORM(m);
            a.ps->nlc_set_color(std::clamp(bright, 0.f, 1.f), std::clamp(radius / pulse_radius_max, 0.f, 1.f), std::clamp(q, 0.f, 1.f), std::clamp(heat, 0.f, 1.f));
        }
        else
            field(a.ps, pos, radius, a.p.squash, heat, bright);
        ++i;
    }
    for (const SPlay& p : next)
        play(p);
}

void clear()
{
    for (SActive& a : s_active)
        destroy(a.ps);
    s_active.clear();
    nlc_look_knock(1.f, 0, 0); // a loaded save starts with a free mouse
    s_jolt = SJolt();
    s_near_demo.snd.destroy();
}

void demo(LPCSTR what, float dist)
{
    if (!g_pGameLevel || !what)
        return;
    if (!xr_strcmp(what, "near")) // the wave went by, dist m to the right (below 0: to the left)
    {
        s_near_demo.load("m_burer_e");
        const float k = s_near_demo.strength(_abs(dist));
        Msg("~ [burer] near miss at %.1f m: strength %.2f", _abs(dist), k);
        near_miss(s_near_demo, k, Fvector().mad(Device.vCameraPosition, Device.vCameraRight, dist), true);
        return;
    }
    dist = std::clamp(dist, 1.f, 50.f);
    Fvector dir = Device.vCameraDirection, at;
    at.mad(Device.vCameraPosition, dir, dist);

    const auto once = [](LPCSTR particle, const Fvector& pos) {
        CParticlesObject* ps = CParticlesObject::Create(particle, TRUE);
        Fmatrix m;
        m.translate(pos);
        ps->UpdateParent(m, Fvector().set(0.f, 0.f, 0.f));
        ps->Play(false);
    };

    SPlay p;
    p.pos = at;
    p.particle = "nlc\\burer_field";
    if (!xr_strcmp(what, "deflect"))
    {
        p.r0 = 0.16f;
        p.r1 = 0.5f;
        p.ms = 450;
        play(p);
        once("nlc\\burer_deflect_fx", at);
    }
    else if (!xr_strcmp(what, "ripple"))
    {
        p.particle = "nlc\\burer_ripple";
        p.ripple = true;
        p.r1 = 0.7f;
        p.ms = 550;
        play(p);
    }
    else if (!xr_strcmp(what, "light")) // the shield, one hit after a second, then a burst
    {
        p.particle = "nlc\\burer_shield";
        p.shield = true;
        p.r1 = 1.25f;
        p.ms = 6000;
        play(p);
        p.shield = false;
        const Fvector right = Device.vCameraRight, up = Device.vCameraTop;
        for (u32 i = 0; i < 6; ++i)
        {
            Fvector n;
            n.mul(dir, -1.f);
            n.mad(right, i ? 0.35f * _sin(float(i) * 2.4f) : 0.3f);
            n.mad(up, i ? 0.35f * _cos(float(i) * 1.7f) : 0.2f);
            n.normalize();
            p.delay = i ? 2700 + i * 220 : 1000;
            p.particle = "nlc\\burer_hit_light";
            p.light = true;
            p.ripple = false;
            p.pos = at;
            p.dir = n;
            p.bright = i ? 0.42f : 0.6f;
            p.ms = hit_light_ms;
            play(p);
            p.particle = "nlc\\burer_ripple";
            p.light = false;
            p.ripple = true;
            p.pos.mad(at, n, 1.15f);
            p.r1 = 0.7f;
            p.bright = 1.f;
            p.ms = 550;
            play(p);
        }
    }
    else if (!xr_strcmp(what, "tele"))
    {
        p.particle = "nlc\\burer_held";
        p.r0 = p.r1 = 0.6f;
        p.squash = 0.5f;
        p.heat1 = 1.f;
        p.ms = 6000;
        p.hold = true;
        play(p);
    }
    else if (!xr_strcmp(what, "blast"))
    {
        // across the view, five times slower than the real wave
        Fvector side = Device.vCameraRight;
        p.particle = "nlc\\burer_front";
        p.front = true;
        p.pos.mad(at, side, -5.f);
        p.dir = side;
        p.vel.mul(side, 13.f);
        p.charge = 1200;
        p.ms = p.charge + 770;
        play(p);
    }
    else if (!xr_strcmp(what, "aoe"))
    {
        p.pulse = true;
        p.particle = "nlc\\burer_pulse";
        p.r0 = 0.7f;
        p.r1 = 8.5f;
        p.heat0 = 0.9f;
        p.blast = true;
        p.ms = 450;
        play(p);
        once("nlc\\burer_repulse_dust", at);
    }
    else
        Msg("! [burer] nlc_burer_fx: deflect, tele, ripple, light, blast, aoe or near, not %s", what);
}
} // namespace nlc_burer_fx
