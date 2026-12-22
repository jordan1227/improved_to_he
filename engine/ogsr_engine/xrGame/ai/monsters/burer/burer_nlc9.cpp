// NLC burer pass 9 (docs/BURER_REDESIGN.md 8.23 - 8.25): its own sounds, the knocked actor's slow mouse and dull hearing, a
// disturbed puppet gun stops firing, the blast and the gun take turns, no peek that leads away. The wave's shape is in
// burer_nlc8.cpp / burer_fx.h.
#include "stdafx.h"
#include "burer.h"
#include "../../../actor.h"
#include "../../../level.h"
#include "../../../player_hud.h"
#include "../../../WeaponMagazined.h"

void CBurer::nlc_load_pass9(LPCSTR section)
{
    const auto sound = [section](ref_sound& snd, LPCSTR key) {
        LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, key, "");
        if (name && name[0])
            ::Sound->create(snd, name, st_Effect, SOUND_TYPE_WORLD);
    };
    sound(m_nlc_snd.charge, "nlc_snd_blast_charge");
    sound(m_nlc_snd.release, "nlc_snd_blast_release");
    sound(m_nlc_snd.hit, "nlc_snd_blast_hit");
    sound(m_nlc_snd.aoe, "nlc_snd_aoe");
    sound(m_nlc_snd.shield_up, "nlc_snd_shield_up");
    sound(m_nlc_snd.deflect, "nlc_snd_deflect");
    sound(m_nlc_snd.volley, "nlc_snd_volley");

    m_nlc_knock_look[0] = READ_IF_EXISTS(pSettings, r_float, section, "nlc_gravi_look_k", 1.f);
    m_nlc_knock_hold[0] = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_gravi_look_hold_ms", 400);
    m_nlc_knock_recover[0] = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_gravi_look_recover_ms", 1500);
    m_nlc_knock_look[1] = READ_IF_EXISTS(pSettings, r_float, section, "nlc_repulse_look_k", 1.f);
    m_nlc_knock_hold[1] = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_repulse_look_hold_ms", 800);
    m_nlc_knock_recover[1] = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_repulse_look_recover_ms", 2500);
    m_nlc_knock_dull_gain = READ_IF_EXISTS(pSettings, r_float, section, "nlc_knock_dull_gain", 1.f);
    m_nlc_knock_dull_hf = READ_IF_EXISTS(pSettings, r_float, section, "nlc_knock_dull_hf", 1.f);

    m_nlc_gravi_gun_gap_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_gravi_gun_gap_ms", 0);
    m_nlc_puppet_first_dist = READ_IF_EXISTS(pSettings, r_float, section, "nlc_puppet_first_dist", 0.f);
    m_nlc_puppet_first_ms = READ_IF_EXISTS(pSettings, r_u32, section, "nlc_puppet_first_ms", 3000);

    m_nlc_peek_away_max = READ_IF_EXISTS(pSettings, r_float, section, "nlc_peek_away_max", 0.f);
    m_nlc_peek_moved_max = READ_IF_EXISTS(pSettings, r_float, section, "nlc_peek_moved_max", 8.f);
}

void CBurer::nlc_reinit_pass9()
{
    m_nlc_gravi_wants = 0;
    m_nlc_gravi_locked_at = 0;
    m_nlc_space_log_next = 0;
    m_nlc_snd.charging = m_nlc_snd.aoe_pending = m_nlc_snd.wave_on = false;
    m_nlc_snd.deflect_next = 0;
}

//////////////////////////////////////////////////////////////////////////
// Sounds

// a one-shot with a little random pitch
void CBurer::nlc_snd_at(ref_sound& sound, const Fvector& pos, float pitch_spread)
{
    if (!sound._handle())
        return;
    Fvector at = pos;
    float volume = 1.f, pitch = ::Random.randF(1.f - pitch_spread, 1.f + pitch_spread);
    ::Sound->play_no_feedback(sound, nullptr, 0, 0.f, &at, &volume, &pitch);
}

// the sound ends with the release: a cast from close by gets only its end
void CBurer::nlc_snd_charge(u32 hold_ms)
{
    if (!m_nlc_snd.charge._handle() || hold_ms < 80)
        return;
    ::Sound->play_at_pos(m_nlc_snd.charge, nullptr, nlc_cast_origin());
    const float skip = m_nlc_snd.charge.get_length_sec() - float(hold_ms) * 0.001f;
    if (skip > 0.02f && m_nlc_snd.charge._feedback())
        m_nlc_snd.charge._feedback()->set_time(skip);
    m_nlc_snd.charging = true;
}

void CBurer::nlc_snd_release()
{
    m_nlc_snd.charging = false; // it runs out into the release by itself
    nlc_snd_at(m_nlc_snd.release, nlc_cast_origin(), 0.05f);
}

// the file breathes in for 0.45 s before the boom: started so that the boom falls on the blast
bool CBurer::nlc_snd_aoe(u32 blast_in_ms)
{
    if (!m_nlc_snd.aoe._handle())
        return false;
    m_nlc_snd.aoe_blast = Device.dwTimeGlobal + blast_in_ms;
    m_nlc_snd.aoe_pending = true;
    constexpr u32 breath = 450;
    const float delay = blast_in_ms > breath ? float(blast_in_ms - breath) * 0.001f : 0.f;
    ::Sound->play_at_pos(m_nlc_snd.aoe, nullptr, Fvector().set(Position().x, Position().y + 1.f, Position().z), 0, delay);
    if (blast_in_ms < breath && m_nlc_snd.aoe._feedback())
        m_nlc_snd.aoe._feedback()->set_time(_min(float(breath - blast_in_ms) * 0.001f, m_nlc_snd.aoe.get_length_sec() * 0.5f));
    return true;
}

void CBurer::nlc_snd_aoe_cancel()
{
    if (m_nlc_snd.aoe_pending && m_nlc_snd.aoe._feedback())
        m_nlc_snd.aoe.stop(); // cut short: no boom without a blast
    m_nlc_snd.aoe_pending = false;
}

void CBurer::nlc_sounds_update()
{
    NlcSounds& s = m_nlc_snd;
    if (s.charging && (!g_Alive() || m_nlc_cast_fx.state == NlcCastFx::eFade || m_nlc_cast_fx.state == NlcCastFx::eNone))
    {
        // the charge was cut short
        if (s.charge._feedback())
            s.charge.stop_deffered();
        s.charging = false;
    }
    if (s.aoe_pending && (!g_Alive() || Device.dwTimeGlobal > s.aoe_blast + 500))
        nlc_snd_aoe_cancel();
    // the wave's sound used to play on for seconds after the wave was gone
    if (m_gravi_object.active)
        s.wave_on = true;
    else if (s.wave_on)
    {
        s.wave_on = false;
        if (sound_gravi_wave._feedback())
            sound_gravi_wave.stop_deffered();
    }
}

//////////////////////////////////////////////////////////////////////////
// The knocked actor

void CBurer::nlc_actor_knock(bool repulse, float k)
{
    const u32 i = repulse ? 1 : 0;
    const float look = 1.f - (1.f - m_nlc_knock_look[i]) * std::clamp(k, 0.f, 1.f);
    if (look < 0.99f)
        nlc_look_knock(look, m_nlc_knock_hold[i], m_nlc_knock_recover[i]);
    luabind::functor<void> func;
    if ((m_nlc_knock_dull_gain < 1.f || m_nlc_knock_dull_hf < 1.f) && ai().script_engine().functor("bind_monster.burer_dull", func))
        func(m_nlc_knock_dull_gain, m_nlc_knock_dull_hf, m_nlc_knock_hold[i], m_nlc_knock_recover[i], std::clamp(k, 0.f, 1.f));
    nlc_log("knock %s: look x%.2f held %u ms, eased back over %u ms", repulse ? "repulse" : "blast", look, m_nlc_knock_hold[i], m_nlc_knock_recover[i]);
}

//////////////////////////////////////////////////////////////////////////
// Puppet gun

// a hit on the gun or a wound of the burer: no shots for nlc_puppet_gun_stun_ms, the hold stays. A hit during the pause does not
// prolong it (it still counts toward the drop)
void CBurer::nlc_puppet_stun(LPCSTR why)
{
    NlcPuppet& p = m_nlc_puppet;
    const u32 now = Device.dwTimeGlobal;
    if (!p.gun || !m_nlc_puppet_gun_stun_ms || now < p.stun_until)
        return;
    p.stun_until = now + m_nlc_puppet_gun_stun_ms;
    p.burst_left = u32(::Random.randI(int(m_nlc_puppet_burst_min), int(m_nlc_puppet_burst_max) + 1));
    p.burst_start = true;
    nlc_log("puppet gun disturbed (%s): no shots for %u ms", why, m_nlc_puppet_gun_stun_ms);
}

void CBurer::nlc_puppet_body_hit(const SHit* hit)
{
    if (!m_nlc_puppet.gun || !g_Alive() || hit->who == this || hit->damage() <= 0.f)
        return;
    if (hit->hit_type == ALife::eHitTypeFireWound || hit->hit_type == ALife::eHitTypeExplosion || hit->hit_type == ALife::eHitTypeWound)
        nlc_puppet_stun("the burer was hit");
}

//////////////////////////////////////////////////////////////////////////
// Spacing

// asked last in the blast's start conditions: everything else is ready
bool CBurer::nlc_gravi_waits_for_gun()
{
    if (!m_nlc_gravi_gun_gap_ms || !m_nlc_gun_shot_time) // pass 15: also when it has just let the gun go
        return false;
    const u32 now = Device.dwTimeGlobal;
    if (now >= m_nlc_gun_shot_time + m_nlc_gravi_gun_gap_ms)
        return false;
    m_nlc_gravi_wants = now;
    return true;
}

bool CBurer::nlc_gravi_has_turn() const { return m_nlc_gravi_wants && Device.dwTimeGlobal < m_nlc_gravi_wants + 50; }

bool CBurer::nlc_puppet_waits(const CEntityAlive* enemy)
{
    const NlcPuppet& p = m_nlc_puppet;
    const u32 now = Device.dwTimeGlobal;
    LPCSTR why = nullptr;
    if (m_nlc_gravi_gun_gap_ms)
    {
        if (m_gravi_object.active || (m_nlc_gravi_aim_locked && now < m_nlc_gravi_locked_at + 1000))
            why = "a blast is charged or in the air";
        else if (p.burst_start && m_nlc_gravi_wants && now < m_nlc_gravi_wants + 300) // a running burst is finished first
            why = "the blast is next";
    }
    if (!why && m_nlc_last_gravi_cast && now < m_nlc_last_gravi_cast + m_nlc_puppet_gravi_gap_ms) // pass 15
        why = "a blast has just left";
    if (!why && m_nlc_puppet_first_dist > 0.f && !p.shots && now < p.seized + m_nlc_puppet_first_ms &&
        p.gun->Position().distance_to(enemy->Position()) < m_nlc_puppet_first_dist)
        why = "too close for a first shot";
    if (!why)
        return false;
    if (now >= m_nlc_space_log_next)
    {
        m_nlc_space_log_next = now + 1500;
        nlc_log("puppet gun waits: %s", why);
    }
    return true;
}

//////////////////////////////////////////////////////////////////////////
// Peeks

bool CBurer::nlc_peek_leads_away(const Fvector& point, const CEntityAlive* enemy) const
{
    return m_nlc_peek_away_max > 0.f && point.distance_to(enemy->Position()) > Position().distance_to(enemy->Position()) + m_nlc_peek_away_max;
}

bool CBurer::nlc_peek_astray()
{
    if (m_nlc_peek_away_max <= 0.f || !m_nlc_move_active || xr_strcmp(m_nlc_move_kind, "peek"))
        return false;
    const CEntityAlive* enemy = EnemyMan.get_enemy();
    if (!enemy)
        return false;
    // its own way, measured to where he was at the start: his retreat is not its detour. The way may lead round something: a
    // little more room than the point itself gets
    const float dist = Position().distance_to(m_nlc_move_start_enemy), moved = enemy->Position().distance_to(m_nlc_move_start_enemy);
    // pass 10: he moved, but the point still sees him and is no detour: measured from here on
    if (moved > m_nlc_peek_moved_max && !nlc_peek_leads_away(m_nlc_move_target, enemy))
    {
        const Fvector eye = Fvector().set(m_nlc_move_target.x, m_nlc_move_target.y + get_head_position(this).y - Position().y, m_nlc_move_target.z);
        if (nlc_ray_vis(eye, get_head_position(const_cast<CEntityAlive*>(enemy)), enemy, nullptr) >= m_nlc_expose_vis_min)
        {
            m_nlc_move_start_enemy = enemy->Position();
            m_nlc_move_start_dist = Position().distance_to(enemy->Position());
            nlc_log("peek goes on: he moved %.1f m, the point still sees him", moved);
            return false;
        }
    }
    if (dist <= m_nlc_move_start_dist + m_nlc_peek_away_max + 2.f && moved <= m_nlc_peek_moved_max)
        return false;
    nlc_log("peek given up: %.1f m from where he was, it started at %.1f; he moved %.1f m", dist, m_nlc_move_start_dist, moved);
    return true;
}
