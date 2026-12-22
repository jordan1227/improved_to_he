// NLC burer pass 8 (docs/BURER_REDESIGN.md 8.21, 8.22): hits on the held gun and on the shield disrupt the puppet gun; one
// style for the blast, the close-range blast, telekinesis and the lucky deflection (burer_fx.h has the short effects).
#include "stdafx.h"
#include "burer.h"
#include "burer_fx.h"
#include "../../../level.h"
#include "../../../weapon.h"
#include "../../../WeaponMagazined.h"
#include "../../../ParticlesObject.h"
#include "../../../inventory_item.h"

namespace
{
// a one-shot particle that removes itself
void nlc8_once(const shared_str& particle, const Fvector& pos, const Fvector* dir)
{
    if (!particle.size())
        return;
    CParticlesObject* ps = CParticlesObject::Create(particle.c_str(), TRUE);
    Fmatrix m;
    m.identity();
    if (dir)
    {
        m.k.set(*dir);
        Fvector::generate_orthonormal_basis_normalized(m.k, m.j, m.i);
    }
    m.translate_over(pos);
    ps->UpdateParent(m, Fvector().set(0.f, 0.f, 0.f));
    ps->Play(false);
}

float nlc8_lerp(float a, float b, float t) { return a + (b - a) * t; }

constexpr float hands_ahead = 0.55f; // m from the cast point to the front it charges
} // namespace

void CBurer::nlc_load_pass8(LPCSTR section)
{
    // puppet gun
    m_nlc_puppet_gun_hits = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_puppet_gun_hits", 0);
    m_nlc_puppet_gun_stun_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_puppet_gun_stun_ms", 700);
    m_nlc_puppet_shield_hits = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_puppet_shield_hits", 0);

    // passive field
    m_nlc_deflect_busy_k = READ_IF_EXISTS(pSettings, r_float, section, "nlc_deflect_busy_k", 0.f);
    m_nlc_deflect_front = READ_IF_EXISTS(pSettings, r_float, section, "nlc_deflect_front", 0.2f);

    // effects
    NlcFxCfg& f = m_nlc_fx;
    f.on = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_fx", false);
    f.field = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_field", "");
    f.pulse = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_pulse", "");
    f.wake = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_wake", "");
    f.burst = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_burst", "");
    f.ground = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_ground", "");
    f.bright_day = READ_IF_EXISTS(pSettings, r_float, section, "nlc_fx_bright_day", 0.9f);
    f.bright_night = READ_IF_EXISTS(pSettings, r_float, section, "nlc_fx_bright_night", 0.5f);
    f.deflect = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_deflect", "");
    f.front = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_front", "");
    f.held = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_held", ""); // pass 13
    f.ripple = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_ripple", "");
    f.hit_light = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_hit_light", ""); // pass 15
    f.hit_light_k = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fx_hit_light_k", 0.6f), 0.f, 1.f);
    f.wave_dust = READ_IF_EXISTS(pSettings, r_string, section, "nlc_fx_wave_dust", "");
    f.light_range = READ_IF_EXISTS(pSettings, r_float, section, "nlc_fx_light_range", 0.f);
    f.light.set(0.42f, 0.19f, 0.09f);
    if (pSettings->line_exist(section, "nlc_fx_light_color"))
    {
        LPCSTR text = pSettings->r_string(section, "nlc_fx_light_color");
        if (sscanf(text, "%f,%f,%f", &f.light.x, &f.light.y, &f.light.z) != 3)
            Msg("! [burer] %s: nlc_fx_light_color = %s is not three numbers", section, text);
    }
}

void CBurer::nlc_reinit_pass8()
{
    ZeroMemory(m_nlc_deflect_stat, sizeof(m_nlc_deflect_stat));
    m_nlc_deflect_stat_next = 0;
    nlc_fx_kill();
}

void CBurer::nlc_pass8_update() { nlc_deflect_status(); }

//////////////////////////////////////////////////////////////////////////
// Puppet gun: what breaks the hold besides the health lost. Only counted here, nlc_puppet_update lets go

void CBurer::nlc_puppet_gun_hit(CWeapon* gun, const SHit* hit)
{
    for (CBurer* burer : s_nlc_burers)
    {
        NlcPuppet& p = burer->m_nlc_puppet;
        if (!p.gun || static_cast<CWeapon*>(p.gun) != gun)
            continue;
        // shots and blasts only (an anomaly it hovers over is no shot); buckshot is one hit; its own bullets do not count
        if (hit->hit_type != ALife::eHitTypeFireWound && hit->hit_type != ALife::eHitTypeExplosion)
            return;
        if (!burer->m_nlc_puppet_gun_hits || hit->who == burer || hit->damage() <= 0.f)
            return;
        Fvector centre;
        gun->Center(centre);
        burer->nlc_puppet_struck(hit->who, centre);
        return;
    }
}

void CBurer::nlc_puppet_shield_hit(const SHit* hit)
{
    NlcPuppet& p = m_nlc_puppet;
    if (!p.gun || !m_nlc_puppet_shield_hits || hit->hit_type != ALife::eHitTypeFireWound || hit->who == this || p.shield_hit_frame == Device.dwFrame)
        return;
    p.shield_hit_frame = Device.dwFrame;
    ++p.shield_hits;
    p.kick_yaw += ::Random.randF(0.05f, 0.10f) * (::Random.randI(2) ? 1.f : -1.f);
    p.kick_pitch += ::Random.randF(-0.03f, 0.05f);
    if (p.shield_hits >= m_nlc_puppet_shield_hits)
        p.broken_by = "shield hits";
    nlc_log("puppet: shield hit %u/%u", p.shield_hits, m_nlc_puppet_shield_hits);
}

float CBurer::nlc_puppet_slip() const
{
    const NlcPuppet& p = m_nlc_puppet;
    if (!p.gun)
        return 0.f;
    float k = (p.hp_at_start - const_cast<CBurer*>(this)->conditions().GetHealth()) / _max(m_nlc_puppet_break_damage, 0.01f);
    if (m_nlc_puppet_gun_hits)
        k = _max(k, float(p.gun_hits) / float(m_nlc_puppet_gun_hits));
    if (m_nlc_puppet_shield_hits)
        k = _max(k, float(p.shield_hits) / float(m_nlc_puppet_shield_hits));
    return std::clamp(k, 0.f, 1.f);
}

// why bullets were or were not turned away: one line per 5 s of being shot at
void CBurer::nlc_deflect_status()
{
    const u32 now = Device.dwTimeGlobal;
    if (!m_nlc_debug || now < m_nlc_deflect_stat_next)
        return;
    u32 sum = 0;
    for (const u32 v : m_nlc_deflect_stat)
        sum += v;
    if (!sum)
        return;
    m_nlc_deflect_stat_next = now + 5000;
    const u32* s = m_nlc_deflect_stat;
    nlc_log("bullets that reached it: %u, deflected %u, no luck %u (casting %u), from behind %u, holding a gun %u, stopped by the shield %u", sum, s[eDeflDone],
        s[eDeflMissed] + s[eDeflMissedBusy], s[eDeflMissedBusy], s[eDeflBehind], s[eDeflPuppet], s[eDeflShield]);
    ZeroMemory(m_nlc_deflect_stat, sizeof(m_nlc_deflect_stat));
}

//////////////////////////////////////////////////////////////////////////
// Effects

float CBurer::nlc_fx_bright() const { return nlc8_lerp(m_nlc_fx.bright_night, m_nlc_fx.bright_day, nlc_burer_fx::daylight()); }

// telekinesis: a thin veil round everything it holds
void CBurer::nlc_held_fx_start(CGameObject* obj)
{
    if (!obj || !m_nlc_fx.field.size())
        return;
    for (NlcHeldFx& h : m_nlc_held_fx)
        if (h.id == obj->ID())
        {
            h.let_go = 0;
            h.hits = 0;
            h.drop = false;
            return;
        }
    NlcHeldFx h;
    h.id = obj->ID();
    h.start = Device.dwTimeGlobal;
    h.radius = std::clamp(obj->Radius() * 1.1f, 0.3f, 1.4f);
    h.squash = smart_cast<CWeapon*>(obj) ? 0.5f : 0.85f;
    Fvector centre;
    obj->Center(centre);
    h.ps = nlc_burer_fx::create(m_nlc_fx.held.size() ? m_nlc_fx.held.c_str() : m_nlc_fx.field.c_str(), centre);
    if (h.ps)
        m_nlc_held_fx.push_back(h);
}

void CBurer::nlc_held_fx_stop(CGameObject* obj)
{
    if (!obj)
        return;
    for (NlcHeldFx& h : m_nlc_held_fx)
        if (h.id == obj->ID() && !h.let_go)
            h.let_go = _max(Device.dwTimeGlobal, u32(1));
}

void CBurer::nlc_held_fx_update(float dt)
{
    const u32 now = Device.dwTimeGlobal;
    const float bright = nlc_fx_bright() * 0.85f;
    for (size_t i = 0; i < m_nlc_held_fx.size();)
    {
        NlcHeldFx& h = m_nlc_held_fx[i];
        CObject* O = Level().Objects.net_Find(h.id); // by id: the object may be gone
        CPhysicsShellHolder* obj = smart_cast<CPhysicsShellHolder*>(O);
        const bool gone = !obj || obj->getDestroy() || obj->H_Parent();
        // a container can drop an object by itself (time, distance): the veil goes with it
        if (!gone && !h.let_go && now > h.start + 200 && !nlc_own_held(obj))
            h.let_go = _max(now, u32(1));
        const float fade = h.let_go ? 1.f - float(now - h.let_go) / 450.f : 1.f;
        if (gone || fade <= 0.f)
        {
            nlc_burer_fx::destroy(h.ps);
            m_nlc_held_fx.erase(m_nlc_held_fx.begin() + i);
            continue;
        }
        const float raise = _min(float(now - h.start) / 500.f, 1.f);
        // orange while the hold slips, and on a thrown or dropped thing until the veil is gone
        float goal = h.let_go ? 1.f : 0.f;
        if (!h.let_go && static_cast<CGameObject*>(m_nlc_puppet.gun) == obj)
        {
            goal = nlc_puppet_slip();
            if (now < m_nlc_puppet.stun_until) // pass 9: it flickers while the gun hangs disturbed
                goal = _max(goal, 0.6f + 0.35f * _sin(float(now % 100000) * 0.023f));
        }
        else if (!h.let_go && h.hits && m_nlc_tele_hits)
            goal = _min(float(h.hits) / float(m_nlc_tele_hits), 1.f);
        h.heat += (goal - h.heat) * (1.f - expf(-dt / 0.12f));
        Fvector centre;
        obj->Center(centre);
        nlc_burer_fx::field(h.ps, centre, h.radius * (0.6f + 0.4f * raise) * (1.f + 0.15f * (1.f - fade)), h.squash, h.heat, bright * raise * fade);
        ++i;
    }
}

// the charge in its hands (blast) or round its body (close-range blast)
void CBurer::nlc_fx_cast_begin(bool repulse, u32 ms)
{
    if (!m_nlc_fx.on || !m_nlc_fx.field.size())
        return;
    NlcCastFx& c = m_nlc_cast_fx;
    c.state = repulse ? NlcCastFx::eRepulse : NlcCastFx::eCharge;
    c.start = Device.dwTimeGlobal;
    c.ms = _max(ms, u32(60));
    // pass 9: the wave is one shape with its own particle; what is left of the last one goes
    const bool front = !repulse && m_nlc_fx.front.size();
    if (c.ps && (front || c.front))
        nlc_burer_fx::destroy(c.ps);
    c.front = front;
    nlc_fx_cast_place(0.f);
    if (!c.ps)
        c.ps = nlc_burer_fx::create(front ? m_nlc_fx.front.c_str() : m_nlc_fx.field.c_str(), c.pos);
}

void CBurer::nlc_fx_cast_place(float q)
{
    NlcCastFx& c = m_nlc_cast_fx;
    if (c.state == NlcCastFx::eRepulse)
    {
        c.pos = Position();
        c.pos.y += 0.95f;
        c.radius = nlc8_lerp(1.9f, 1.f, q * q);
    }
    else if (c.front)
    {
        // faces the point it is committed to; hands_ahead in front of the cast point, on the line the wave will fly
        const Fvector from = nlc_cast_origin();
        c.dir = Direction();
        if (m_nlc_gravi_aim_locked)
            c.dir.sub(m_nlc_gravi_aim, from);
        c.dir.normalize_safe();
        c.pos.mad(from, c.dir, hands_ahead);
        c.life = 0.5f * q;
    }
    else
    {
        c.pos.mad(nlc_cast_origin(), Direction(), 0.45f);
        c.radius = nlc8_lerp(0.95f, 0.52f, q);
    }
    c.heat = q * 0.85f;
    c.amp = c.front ? 1.f : 0.35f + 0.65f * q; // the front fades in by its life
}

void CBurer::nlc_fx_cast_end()
{
    NlcCastFx& c = m_nlc_cast_fx;
    if (c.state == NlcCastFx::eCharge || c.state == NlcCastFx::eRepulse)
    {
        c.state = NlcCastFx::eFade;
        c.start = Device.dwTimeGlobal;
        c.prev = c.cur = c.pos;
        c.glide_ms = 0;
    }
}

// the wave's end: it met a wall or a body
void CBurer::nlc_fx_burst(const Fvector& pos, const Fvector& dir)
{
    nlc_burer_fx::SPlay p;
    p.pulse = true;
    p.particle = m_nlc_fx.pulse.c_str();
    p.pos = pos;
    p.r0 = 0.3f;
    p.r1 = 2.4f;
    p.heat0 = 0.85f;
    p.heat1 = 0.1f;
    p.ms = 480;
    NlcCastFx& c = m_nlc_cast_fx;
    if (m_nlc_fx.on && m_gravi_object.active && c.state != NlcCastFx::eWave)
        nlc_fx_wave_begin(); // it landed before nlc_fx_update saw it (low fps, close target)
    if (c.front && c.state == NlcCastFx::eWave)
    {
        // the ring takes over from the front: its size, its place, when the picture gets there
        c.end = pos;
        c.ended = true;
        p.r0 = 0.95f * nlc_burer_fx::front_size(c.life);
        p.delay = nlc_fx_step_ms();
    }
    nlc_burer_fx::play(p);
    nlc8_once(m_nlc_fx.burst, pos, &dir);
    nlc_snd_at(m_nlc_snd.hit, pos, 0.06f); // pass 9
    nlc_fx_cast_end(); // a wave that ended before nlc_fx_update saw it: the charge does not stay in its hands
}

u32 CBurer::nlc_fx_step_ms() const { return u32(_max(m_gravi.step / _max(m_gravi.speed, 1.f) * 1000.f, 1.f)); }

void CBurer::nlc_fx_wake(const Fvector& pos, const Fvector& dir)
{
    nlc8_once(m_nlc_fx.wake, pos, &dir);
    // pass 9: dust off the ground it passes over
    collide::rq_result rq;
    if (m_nlc_fx.wave_dust.size() && Level().ObjectSpace.RayPick(pos, Fvector().set(0.f, -1.f, 0.f), 2.2f, collide::rqtStatic, rq, nullptr))
        nlc8_once(m_nlc_fx.wave_dust, Fvector().set(pos.x, pos.y - rq.range + 0.12f, pos.z), &dir);
}

void CBurer::nlc_fx_repulse(const Fvector& pos, float radius)
{
    nlc_burer_fx::SPlay p;
    p.pulse = true;
    p.particle = m_nlc_fx.pulse.c_str();
    p.pos = pos;
    p.pos.y += 0.5f; // low: the ring runs out over the ground
    // pass 9: a shock wave: at the blast's radius after 150 ms ( it took 700, the thrown actor was always ahead of it ), then it
    // coasts out and fades
    p.r0 = 0.7f;
    p.r1 = 0.7f + (radius - 0.7f) * 1.472f;
    p.heat0 = 0.9f;
    p.blast = true;
    p.ms = 450;
    nlc_burer_fx::play(p);
    nlc8_once(m_nlc_fx.ground, pos, nullptr);
    nlc_fx_cast_end();
}

// a lucky deflection: a patch of the field lights up where the bullet glanced off
void CBurer::nlc_fx_deflect(const Fvector& pos)
{
    nlc_burer_fx::SPlay p;
    p.particle = m_nlc_fx.field.c_str();
    if (Device.dwTimeGlobal >= m_nlc_snd.deflect_next) // pass 9; a shotgun blast is one sound
    {
        m_nlc_snd.deflect_next = Device.dwTimeGlobal + 60;
        nlc_snd_at(m_nlc_snd.deflect, pos, 0.1f);
    }
    p.follow = ID();
    p.pos.sub(pos, Position());
    p.r0 = 0.16f;
    p.r1 = 0.5f;
    p.ms = 450;
    nlc_burer_fx::play(p);
}

// let go: the charge itself flies off
void CBurer::nlc_fx_wave_begin()
{
    NlcCastFx& c = m_nlc_cast_fx;
    c.state = NlcCastFx::eWave;
    c.prev = c.ps && !c.front ? c.pos : m_gravi_object.from_pos;
    c.cur = m_gravi_object.cur_pos;
    c.start = Device.dwTimeGlobal;
    c.ended = false;
    if (!c.ps && m_nlc_fx.field.size())
    {
        c.front = !!m_nlc_fx.front.size();
        c.life = 0.2f;
        c.pos = c.prev;
        c.ps = nlc_burer_fx::create(c.front ? m_nlc_fx.front.c_str() : m_nlc_fx.field.c_str(), c.prev);
    }
    c.release_life = c.life;
    c.dir.sub(m_gravi_object.target_pos, m_gravi_object.from_pos);
    c.dir.normalize_safe();
}

void CBurer::nlc_fx_update()
{
    if (!m_nlc_fx.on)
        return;
    const u32 now = Device.dwTimeGlobal;
    const float dt = _min(float(now - m_nlc_fx_updated) * 0.001f, 0.1f);
    m_nlc_fx_updated = now;

    if (!m_nlc_held_fx.empty())
        nlc_held_fx_update(dt);
    nlc_held_shapes_update(); // pass 10

    NlcCastFx& c = m_nlc_cast_fx;
    if (m_gravi_object.active && c.state != NlcCastFx::eWave)
    {
        nlc_fx_wave_begin();
    }

    switch (c.state)
    {
    case NlcCastFx::eNone: return;
    case NlcCastFx::eCharge:
    case NlcCastFx::eRepulse: {
        const float q = float(now - c.start) / float(c.ms);
        // the state was cut short without an end call
        if (!g_Alive() || now > c.start + c.ms + 600)
        {
            nlc_fx_cast_end();
            break;
        }
        nlc_fx_cast_place(std::clamp(q, 0.f, 1.f));
        break;
    }
    case NlcCastFx::eWave: {
        if (!m_gravi_object.active)
        {
            // the picture is one step behind: it still flies to where the wave ended
            c.state = NlcCastFx::eFade;
            c.start = now;
            c.prev = c.pos;
            c.cur = c.front ? (c.ended ? c.end : m_gravi_object.cur_pos) : c.pos;
            c.glide_ms = c.front ? nlc_fx_step_ms() : 0;
            break;
        }
        // the wave moves in steps of Gravi_Step; the picture glides between the last two, so it never shows behind a wall
        if (!c.cur.similar(m_gravi_object.cur_pos))
        {
            c.prev = c.cur;
            c.cur = m_gravi_object.cur_pos;
            c.start = now;
        }
        const float step_ms = float(nlc_fx_step_ms());
        c.pos.lerp(c.prev, c.cur, std::clamp(float(now - c.start) / step_ms, 0.f, 1.f));
        if (c.front)
        {
            // it leaves from the hands, not from the cast point behind them; one continuous life from the charge on
            const float flown = _max(c.pos.distance_to(m_gravi_object.from_pos), hands_ahead);
            c.pos.mad(m_gravi_object.from_pos, c.dir, flown);
            c.life = nlc_burer_fx::front_life(c.release_life, flown - hands_ahead);
        }
        c.radius = 0.62f;
        c.heat = c.front ? 0.85f : 0.9f;
        c.amp = 1.f;
        break;
    }
    case NlcCastFx::eFade: {
        const u32 age = now - c.start;
        if (c.glide_ms)
            c.pos.lerp(c.prev, c.cur, _min(float(age) / float(c.glide_ms), 1.f));
        const float q = age > c.glide_ms ? float(age - c.glide_ms) / (c.glide_ms ? 110.f : 160.f) : 0.f;
        if (q >= 1.f)
        {
            nlc_fx_cast_kill();
            return;
        }
        c.amp = _min(c.amp, 1.f - q);
        break;
    }
    }

    const float bright = nlc_fx_bright();
    if (c.front)
        nlc_burer_fx::front(c.ps, c.pos, c.dir, c.life, bright * c.amp);
    else
        nlc_burer_fx::field(c.ps, c.pos, c.radius, 1.f, c.heat, bright * c.amp);
    if (m_nlc_fx.light_range > 0.f)
    {
        if (!c.light)
        {
            c.light = ::Render->light_create();
            c.light->set_type(IRender_Light::POINT);
            c.light->set_shadow(false);
            c.light->set_moveable(true);
        }
        const float k = c.amp * c.heat;
        c.light->set_position(c.pos);
        c.light->set_range(m_nlc_fx.light_range);
        c.light->set_color(m_nlc_fx.light.x * k, m_nlc_fx.light.y * k, m_nlc_fx.light.z * k);
        c.light->set_active(true);
    }
}

void CBurer::nlc_fx_cast_kill()
{
    NlcCastFx& c = m_nlc_cast_fx;
    nlc_burer_fx::destroy(c.ps);
    if (c.light)
    {
        c.light->set_active(false);
        c.light.destroy();
    }
    c.state = NlcCastFx::eNone;
    c.front = c.ended = false;
    c.amp = c.heat = c.life = 0.f;
}

void CBurer::nlc_fx_kill()
{
    nlc_fx_cast_kill();
    nlc_held_shapes_clear();
    for (NlcHeldFx& h : m_nlc_held_fx)
        nlc_burer_fx::destroy(h.ps);
    m_nlc_held_fx.clear();
}

// a burer without UpdateCL (far, switched off): nothing may hang in the air (shedule_Update)
void CBurer::nlc_fx_watch()
{
    if ((m_nlc_cast_fx.state != NlcCastFx::eNone || !m_nlc_held_fx.empty()) && Device.dwTimeGlobal > m_nlc_fx_updated + 700)
        nlc_fx_kill();
}
