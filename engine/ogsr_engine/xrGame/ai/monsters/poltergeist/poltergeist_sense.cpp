#include "stdafx.h"
#include "poltergeist.h"
#include "poltergeist_brain.h"
#include "poltergeist_sense.h"
#include "poltergeist_dust.h"
#include "../../../nlc_lamps.h"
#include "../../../Actor.h"
#include "../../../Actor_Flags.h"
#include "../../../../xr_3da/nlc_fx.h"
#include "../../../nlc_sounds.h"

int nlc_polter::g_sense = 1;

namespace
{
struct SCfg
{
    bool ready{};
    float from{}, known{}, stays{}, beat{}, silence{}, width{};
    Fvector2 lamps{}; // how much an electric one disturbs those round him: at its strongest, when it notices him
    float volume[2]{}, crack[2]{}; // electric, fire
    Fvector2 pitch[2]{};
    ref_sound hum[2], notice[2];
} s_cfg;

struct SState
{
    float reach{}, bright{1.f}, beat{}, fire{}, strength{};
    float steps{}, moving{};
    float quiet_until{}, volume{}, dark_until{};
    bool noticed{}, was{};
    int kind{-1}; // of the loop that plays
    u16 who{u16(-1)};
    Fvector at{};
} s;

float s_test_level{}, s_test_until{};
bool s_test_fire{};

const SCfg& cfg()
{
    if (s_cfg.ready)
        return s_cfg;
    s_cfg.ready = true;
    constexpr LPCSTR sect = "m_poltergeist_e";
    s_cfg.from = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_from", 0.3f);
    s_cfg.known = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_known", 0.25f);
    s_cfg.stays = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_stays", 0.55f);
    s_cfg.beat = std::max(READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_beat", 0.35f), 0.05f);
    s_cfg.silence = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_silence", 0.5f);
    s_cfg.width = READ_IF_EXISTS(pSettings, r_float, sect, "nlc_sense_width", 1.5f);
    s_cfg.width = std::max(s_cfg.width, 0.25f);
    s_cfg.lamps = READ_IF_EXISTS(pSettings, r_fvector2, sect, "nlc_sense_lamps", (Fvector2{0.3f, 0.9f}));
    const Fvector2 volume = READ_IF_EXISTS(pSettings, r_fvector2, sect, "nlc_sense_volume", (Fvector2{0.3f, 0.5f}));
    const Fvector2 crack = READ_IF_EXISTS(pSettings, r_fvector2, sect, "nlc_sense_volume_notice", (Fvector2{0.6f, 0.5f}));
    s_cfg.volume[0] = volume.x;
    s_cfg.volume[1] = volume.y;
    s_cfg.crack[0] = crack.x;
    s_cfg.crack[1] = crack.y;
    s_cfg.pitch[0] = READ_IF_EXISTS(pSettings, r_fvector2, sect, "nlc_sense_pitch", (Fvector2{0.8f, 1.5f}));
    s_cfg.pitch[1] = READ_IF_EXISTS(pSettings, r_fvector2, sect, "nlc_sense_pitch_fire", (Fvector2{0.6f, 0.8f}));
    // no type for the AI: only the player hears it
    nlc_snd::create(s_cfg.hum[0], sect, "nlc_sense_sound", "ambient\\special\\device_hum_1", sg_Undefined);
    nlc_snd::create(s_cfg.hum[1], sect, "nlc_sense_sound_fire", "ambient\\hangar_wind1", sg_Undefined);
    nlc_snd::create(s_cfg.notice[0], sect, "nlc_sense_sound_notice", "anomaly\\nlc_electra\\arc_big", sg_Undefined);
    nlc_snd::create(s_cfg.notice[1], sect, "nlc_sense_sound_notice_fire", "monsters\\poltergeist\\polter_flame2", sg_Undefined);
    return s_cfg;
}

float toward(float a, float b, float step) { return a < b ? std::min(a + step, b) : std::max(a - step, b); }

void loop_off()
{
    if (s.kind >= 0 && s_cfg.hum[s.kind]._feedback())
        s_cfg.hum[s.kind].stop();
    s.kind = -1;
    s.volume = 0.f;
}

void crack(int kind, float strength)
{
    Fvector p{};
    float vol = std::min(s_cfg.crack[kind] * strength, 1.f);
    s_cfg.notice[kind].play_no_feedback(nullptr, sm_2D, 0.f, &p, &vol);
}

// in his head: no place, so that it does not tell where it hides. The other kind fades out before this one begins
void loop(int kind, float want, float pitch, float dt, bool quick)
{
    const bool other = s.kind >= 0 && s.kind != kind;
    if (other)
        want = 0.f;
    s.volume = toward(s.volume, want, dt * (other || quick ? 4.f : 0.6f));
    if (want < 0.004f && s.volume < 0.004f)
    {
        loop_off();
        return;
    }
    if (s.kind < 0)
        s.kind = kind;
    ref_sound& S = s_cfg.hum[s.kind];
    if (!S._feedback())
        S.play_at_pos(nullptr, Fvector{}, sm_Looped | sm_2D);
    if (!S._feedback())
        return;
    const Fvector2& P = s_cfg.pitch[s.kind];
    S.set_volume(s.volume);
    S.set_frequency(P.x + (P.y - P.x) * pitch);
}
} // namespace

void nlc_polter::sense_test(float level, bool fire)
{
    sense_clear(); // from nothing: what the last test or a live one has left would stay "noticed" and show no dust
    s_test_level = level / 10.f;
    s_test_until = Device.fTimeGlobal + 10.f;
    s_test_fire = fire;
}

void nlc_polter::sense_frame(float now, float dt)
{
    CActor* A = Actor();
    if (!A || !g_sense)
    {
        if (s.was)
            sense_clear();
        return;
    }

    // who senses him most: 1 = noticed
    float best = 0.f, mine = 0.f, strength = 0.f;
    bool fire = false, knows = false, still_knows = false;
    u16 who = u16(-1);
    auto take = [&](u16 id, float level, bool known, bool is_fire, float k) {
        if (k <= 0.f)
            return;
        knows |= known;
        if (known)
            level = std::max(level, cfg().from + cfg().known * (1.f - cfg().from));
        if (id == s.who)
            level *= 1.15f; // two of the same strength do not take turns
        if (level <= best)
            return;
        best = level;
        mine = id == s.who ? level / 1.15f : level;
        who = id;
        fire = is_fire;
        strength = k;
    };
    const bool testing = now < s_test_until && s_test_until - now <= 10.f; // the live ones wait meanwhile
    if (A->g_Alive() && !GodMode() && !testing)
        for (const CPolterBrain* B : brains())
        {
            CPoltergeist* O = B->object();
            if (!O->g_Alive() || O->get_actor_ignore())
                continue;
            // an exposed one is seen, not felt; but it has not lost him
            if (B->params().sense > 0.f)
                still_knows |= B->knows() || (B->bare() && B->senses() >= cfg().from);
            if (O->is_hidden() && !B->bare())
                take(O->ID(), B->senses(), B->knows(), B->fire(), B->params().sense);
        }
    if (testing)
        take(u16(-2), s_test_level, false, s_test_fire, 1.f);
    if (who == u16(-1) && !s.was)
    {
        s.noticed = s.noticed && still_knows;
        return;
    }

    const SCfg& C = cfg();
    if (!s.was)
    {
        s.was = true;
        s.at = A->Position();
        s.fire = fire ? 1.f : 0.f;
        s.strength = strength;
    }
    if (who != u16(-1))
    {
        s.fire = toward(s.fire, fire ? 1.f : 0.f, dt * 3.f);
        s.strength = toward(s.strength, strength, dt * 3.f);
    }
    s.who = who;

    // once, until all of them have lost him again
    if (!s.noticed && (mine >= 1.f || knows))
    {
        s.noticed = true;
        s.beat = 1.f;
        s.reach = std::max(s.reach, 0.85f); // also when it notices him out of nothing
        s.quiet_until = now + C.silence;
        if (fire)
            crack(1, strength);
        else
        {
            dust_notice(now); // the crack comes with its discharge
            s.dark_until = now + 0.6f;
        }
        if (log_on())
            Msg("~ [polter] sense: %s, level %.1f", who == u16(-2) ? "test" : fire ? "a fire one has noticed him" : "an electric one has noticed him", mine * 10.f);
    }
    else if (s.noticed && !still_knows && mine < C.from)
        s.noticed = false;

    // his own steps make them jump
    if (dt > 0.f)
    {
        const float way = s.at.distance_to_xz(A->Position());
        s.at = A->Position();
        if (way < 3.f) // else he was moved
        {
            s.steps = fmodf(s.steps + way / 0.75f, 2048.f);
            s.moving += (std::min(way / dt / 5.f, 1.f) - s.moving) * std::min(dt * 8.f, 1.f);
        }
    }
    const float reach = std::clamp((mine - C.from) / std::max(1.f - C.from, 0.01f), 0.f, 1.f);
    s.reach = toward(s.reach, reach, dt * (reach > s.reach ? 3.f : 1.f));
    s.bright = toward(s.bright, s.noticed ? C.stays : 1.f, dt * 1.5f);
    s.beat = std::max(s.beat - dt / C.beat, 0.f);
    // the electric one: dust, loose things and the lamps round him ( 11.11 ). The picture itself is left to the fire one
    const float electric = 1.f - s.fire;
    nlc_lamps::round_him(electric * s.strength * (now < s.dark_until ? C.lamps.y : s.noticed ? 0.f : C.lamps.x * std::clamp((s.reach - 0.4f) / 0.5f, 0.f, 1.f)));
    if (dust_frame(now, dt, s.noticed ? 0.f : electric * std::min(s.strength, 1.f) * s.reach))
        crack(0, s.strength);
    if (who == u16(-1) && s.reach <= 0.f && s.beat <= 0.f && !dust_seen() && now >= s.dark_until)
    {
        const bool noticed = s.noticed;
        sense_clear();
        s.noticed = noticed; // it is only exposed for a while
        return;
    }

    SNlcSense& F = nlc_fx().sense;
    F.reach = s.reach * s.fire;
    F.bright = std::min(s.bright * s.strength, 2.f);
    F.beat = s.beat * s.beat * s.fire;
    F.fire = s.fire;
    F.steps = s.steps;
    F.moving = s.moving;
    F.time = fmodf(now, 512.f);
    F.width = C.width;

    // the hum rises with it and holds its breath when it has him
    const int kind = s.fire > 0.5f ? 1 : 0;
    const float want = now < s.quiet_until ? 0.f : C.volume[kind] * s.strength * s.reach * (0.4f + 0.6f * s.reach) * (s.noticed ? 0.6f : 1.f);
    loop(kind, std::min(want, 1.f), s.reach, dt, now < s.quiet_until);
}

void nlc_polter::sense_clear()
{
    loop_off();
    dust_clear();
    nlc_lamps::round_him(0.f);
    s = SState{};
    nlc_fx().sense = SNlcSense{};
}

void nlc_polter::sense_free()
{
    sense_clear();
    for (u32 i = 0; i < 2; ++i)
    {
        s_cfg.hum[i].destroy();
        s_cfg.notice[i].destroy();
    }
    s_cfg.ready = false;
    s_test_until = 0.f;
}
