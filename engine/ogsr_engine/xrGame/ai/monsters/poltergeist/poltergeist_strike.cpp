#include "stdafx.h"
#include "../../../nlc_arcs.h"
#include "poltergeist.h"
#include "poltergeist_strike.h"
#include "poltergeist_tingle.h"
#include "poltergeist_alight.h"
#include "poltergeist_math.h"
#include "../../../nlc_burning.h"
#include "../../../nlc_flamer.h"
#include "../../../nlc_aflame.h"
#include "poltergeist_brain.h"
#include "poltergeist_ground.h"
#include "poltergeist_fx.h"
#include "poltergeist_shell.h"
#include "poltergeist_fire.h"
#include "poltergeist_sense.h"
#include "poltergeist_him.h"
#include "../../../CharacterPhysicsSupport.h"
#include "../../../Level.h"
#include "../../../Actor.h"
#include "../../../ActorCondition.h"
#include "../../../nlc_body_health.h"
#include "../../../hit.h"
#include "xrmessages.h"
#include "../../../Grenade.h"
#include "../../../ExplosiveRocket.h"

using nlc_polter::chest;

namespace
{
constexpr float flash_time = 0.28f, shape_time = 0.04f; // s
constexpr u16 nobody = u16(-1);
const Fcolor blue{0.45f, 0.65f, 1.f, 1.f};

xr_vector<CPolterStrike*> s_all;
float s_heat_sum{}, s_heat_time{}; // the strongest heat only, never added up
float s_heat_soft{}; // the part of it from his own burning sleeves
u16 s_heat_who{nobody};
CRandom s_rnd;
float s_charge{}; // for the devices, this frame
struct SPush
{
    bool on{};
    u32 frame{};
    Fvector v{};
} s_push;
nlc_snd::SSet s_snd_burnt; // fire has hit him
ref_light s_light; // one is enough: the budget lets only one of them zap at a time

// where an arc ends for the eye: just below the view, or the chest if it comes from behind
Fvector seen_end(CActor* A, const Fvector& from)
{
    Fvector d;
    d.sub(from, Device.vCameraPosition);
    if (A->active_cam() != eacFirstEye || d.dotproduct(Device.vCameraDirection) <= 0.f)
        return chest(A);
    Fvector p;
    return p.mad(Device.vCameraPosition, Device.vCameraDirection, 0.5f).mad(Device.vCameraTop, -0.3f);
}

void send_hit(CActor* A, u16 who, const Fvector& from, const Fvector& to, float power, ALife::EHitType type, u16 bone)
{
    Fvector dir;
    dir.sub(to, from);
    if (dir.square_magnitude() < EPS_L)
        dir.set(0.f, 0.f, 1.f);
    SHit H;
    H.GenHeader(GE_HIT, A->ID());
    H.whoID = who;
    H.weaponID = who;
    H.dir = dir.normalize();
    H.power = power;
    H.boneID = bone;
    H.p_in_bone_space.set(0.f, 0.f, 0.f);
    H.impulse = 0.f;
    H.hit_type = type;
    NET_Packet P;
    H.Write_Packet(P);
    CGameObject::u_EventSend(P);
}

bool frail(const CActor* A) // little is missing until he dies
{
    const CActorBodyHealth& B = A->conditions().body();
    return A->GetfHealth() < 0.15f || (B.Enabled() && std::min(B.PartHealth(body_part::head), B.PartHealth(body_part::torso)) < 0.25f); // the head dies at 0.1
}

void light(const Fcolor& c, const Fvector& p, float range, float k)
{
    nlc_polter::set_light(s_light, p, range, Fvector{c.r * k, c.g * k, c.b * k}, p.distance_to(Device.vCameraPosition));
}

void zap_light_off()
{
    nlc_polter::light_off(s_light);
}
} // namespace

u32 nlc_polter::g_quality = 1;

void nlc_polter::set_light(ref_light& L, const Fvector& p, float range, const Fvector& color, float eye, bool shadows)
{
    if (!L)
    {
        L = ::Render->light_create();
        L->nlc_cost = nlcCostLight;
        L->set_type(IRender_Light::POINT);
        L->set_moveable(true);
    }
    const float k = g_quality ? 1.f : 0.6f;
    const bool shadow = shadows && g_quality > 1 && eye < 25.f;
    if (L->get_shadow() != shadow || !L->get_active())
        L->set_shadow(shadow);
    L->set_position(p);
    L->set_range(range * k);
    L->set_color(color.x * k, color.y * k, color.z * k);
    if (!L->get_active())
        L->set_active(true);
}

void nlc_polter::light_off(ref_light& L)
{
    if (L && L->get_active())
        L->set_active(false);
}

bool nlc_polter::zap_lit() { return s_light && s_light->get_active(); }

CPolterStrike::CPolterStrike(CPoltergeist* object) : m_object(object) {}
CPolterStrike::~CPolterStrike() { on_destroy(); }

u16 CPolterStrike::id() const { return m_object->ID(); }

void CPolterStrike::load(LPCSTR section, bool fire)
{
    if (fire)
    {
        m_heat.power = READ_IF_EXISTS(pSettings, r_float, section, "nlc_heat_power", 0.f);
        m_heat.reach = READ_IF_EXISTS(pSettings, r_float, section, "nlc_heat_reach", 5.f);
        m_heat.full = READ_IF_EXISTS(pSettings, r_float, section, "nlc_heat_full", 1.5f);
        m_heat.near_ = READ_IF_EXISTS(pSettings, r_float, section, "nlc_heat_near", 1.5f);
        m_heat.build = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_heat_build", 1.5f), 0.05f);
        if (m_heat.power > 0.f)
        {
            LPCSTR name = READ_IF_EXISTS(pSettings, r_string, section, "nlc_heat_sound", "monsters\\poltergeist\\polter_flame");
            for (u32 i = 0; i < 3; ++i)
            {
                string_path file;
                xr_sprintf(file, "%s%u", name, i + 1);
                m_burn[i].create(file, st_Effect, SOUND_TYPE_WORLD);
            }
        }
        return;
    }
    m_zap.power = READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_power", 0.f);
    m_zap.reach = READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_reach", 15.f);
    m_zap.full = READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_full", 3.f);
    m_zap.far_k = READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_far_k", 0.3f);
    m_zap.charge = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_zap_charge", (Fvector2{1.f, 1.8f}));
    m_zap.pause = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_zap_pause", (Fvector2{3.f, 4.f}));
    m_zap.grenade = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_zap_grenade", true);
    m_zap.grenade_radius = READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_grenade_radius", 1.f);
    m_zap.grenade_from = READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_grenade_from", 0.f);
    m_zap.hold = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_zap_hold", (Fvector2{3.5f, 0.12f}));
    m_zap.spot = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_zap_spot", (Fvector2{0.4f, 1.2f}));
    m_zap.open = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_zap_open", true);
    m_zap.breaks = u32(std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_break", 2.f), 0.f));
    m_zap.falls = u32(std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_zap_break_stones", 4.f), 0.f));
    if (m_zap.power > 0.f)
    {
        nlc_snd::create(m_snd_charge, section, "nlc_zap_sound_charge", "anomaly\\nlc_electra\\arc_big");
        nlc_snd::create(m_snd_hold, section, "nlc_zap_sound_hold", "");
        m_snd_zap.load(section, "nlc_zap_sound", "anomaly\\nlc_electra\\arc_big");
    }
}

void CPolterStrike::on_spawn()
{
    m_state = eIdle;
    m_warm = 0.f;
    m_next = m_next_look = m_next_burn = 0.f;
    if ((m_zap.power > 0.f || m_heat.power > 0.f) && std::find(s_all.begin(), s_all.end(), this) == s_all.end())
        s_all.push_back(this);
}

void CPolterStrike::on_destroy()
{
    const auto it = std::find(s_all.begin(), s_all.end(), this);
    if (it == s_all.end())
        return;
    s_all.erase(it);
    if (m_state != eIdle)
        zap_end();
    if (s_heat_who == id())
        s_heat_who = nobody;
}

bool CPolterStrike::able() const
{
    const CActor* A = Actor();
    return A && A->g_Alive() && m_object->g_Alive() && m_object->is_ability_enabled() && !m_object->get_actor_ignore();
}

bool CPolterStrike::zap_ready(float dist) const { return m_zap.power > 0.f && m_state == eIdle && Device.fTimeGlobal >= m_next && dist <= m_zap.reach; }

void CPolterStrike::zap_start(float now, float dist)
{
    m_state = eCharge;
    m_held = m_seen_at = 0.f;
    m_waited = m_feels = m_at_spot = false;
    m_spot = m_edge = chest(Actor());
    m_next_spot = now;
    m_hits = 0;
    m_hit_at = 0.f;
    m_since = now;
    m_next_shape = now;
    const float k = std::clamp((dist - m_zap.full) / std::max(m_zap.reach - m_zap.full, 0.1f), 0.f, 1.f);
    m_length = std::max(m_zap.charge.x + (m_zap.charge.y - m_zap.charge.x) * k, 0.1f);
    m_object->nlc_brain().still(m_length + flash_time);
    nlc_snd::starts(m_snd_charge, m_object, m_object->Position(), 1.f, nlc_snd::pitch_for(m_snd_charge, m_length), Fvector2{6.f, 60.f});
}

void CPolterStrike::zap_fire(float now, float dist, const Fvector& to)
{
    quiet();
    m_state = eFlash;
    m_since = m_next_shape = now;
    m_next = now + s_rnd.randF(m_zap.pause.x, m_zap.pause.y);
    const Fvector from = m_object->Position();
    m_hit = dist <= m_zap.reach && nlc_polter::free_line(m_object, from, to);
    if (!m_hit)
    {
        m_to.mad(from, nlc_arcs::some_dir(s_rnd), 1.3f);
        m_snd_zap.play(m_object, from, 0.6f, 1.15f, Fvector2{6.f, 90.f});
        Msg("~ [polter] %s: zap missed, %.1f m", m_object->cName().c_str(), dist);
        return;
    }
    nlc_polter::lands(now);
    m_snd_zap.play(m_object, from, 1.f, 1.f, Fvector2{8.f, 90.f});

    CActor* A = Actor();
    const float k = 1.f - (1.f - m_zap.far_k) * std::clamp((dist - m_zap.full) / std::max(m_zap.reach - m_zap.full, 0.1f), 0.f, 1.f);
    const bool insulated = A->nlc_insulated();
    nlc_polter::shock(m_object, from, m_zap.power * k);
    Msg("~ [polter] %s: zap, %.1f m, x%.2f, electric protection %.0f%%%s", m_object->cName().c_str(), dist, k, A->nlc_shock_protection() * 100.f, insulated ? ", insulated" : "");
}

// The corner he went behind, or the ground where he stood
void CPolterStrike::find_edge(const Fvector& him)
{
    Fvector d;
    d.sub(him, m_spot);
    const float far_ = d.magnitude();
    float at;
    m_edge = m_spot;
    if (far_ > 0.1f && nlc_polter::ray(m_spot, d.div(far_), std::min(far_, m_zap.spot.y), at))
        m_edge.mad(d, std::max(at - 0.04f, 0.f));
    else if (nlc_polter::ray(m_spot, Fvector{0.f, -1.f, 0.f}, 2.2f, at))
        m_edge.y -= at - 0.04f;
}

// He stayed behind his cover: the place where it saw him last gets it. Deep in cover it does nothing ( docs/POLTERGEIST_DESIGN.md 11.23 C )
void CPolterStrike::spot_fire(float now)
{
    quiet();
    CActor* A = Actor();
    const Fvector from = m_object->Position(), to = chest(A);
    const float way = from.distance_to(m_spot), off = m_spot.distance_to(to);
    m_state = eFlash;
    m_since = m_next_shape = now;
    m_next = now + s_rnd.randF(m_zap.pause.x, m_zap.pause.y);
    m_hit = m_feels = false;
    m_at_spot = true;
    m_to = m_edge;
    m_snd_zap.play(m_object, m_edge, 1.f, 1.f, Fvector2{6.f, 90.f});
    nlc_polter::sparks(m_edge, 26, 4.5f, 1.2f, Fcolor{0.8f, 0.9f, 1.f, 1.f}, 0.7f);
    nlc_polter::grit(m_edge, 14, 3.f, 1.f, Fcolor{0.5f, 0.46f, 0.4f, 1.f}, 0.9f, 0.012f);
    nlc_polter::flash(m_edge, 0.9f, 0.16f, Fcolor{0.7f, 0.85f, 1.f, 1.f});
    nlc_polter::puff(m_edge, Fvector{0.f, 0.35f, 0.f}, 0.35f, 1.1f, 1.6f, Fcolor{0.35f, 0.35f, 0.36f, 0.34f});
    const bool near_ = off < m_zap.spot.y && nlc_polter::free_line(m_object, m_spot, to);
    if (near_)
    {
        nlc_polter::lands(now);
        const float k = 1.f - (1.f - m_zap.far_k) * std::clamp((way - m_zap.full) / std::max(m_zap.reach - m_zap.full, 0.1f), 0.f, 1.f);
        nlc_polter::shock(m_object, m_spot, m_zap.power * k * m_zap.spot.x);
    }
    POLTER_LOG(m_object, "zaps where it last saw him, he is %.1f m from there%s", off, near_ ? ", some of it reaches him" : "");
}

void CPolterStrike::quiet()
{
    m_snd_charge.stop();
    m_snd_hold.stop();
}

void CPolterStrike::zap_end()
{
    quiet();
    m_state = eIdle;
    m_feels = false;
    m_arcs.clear();
    zap_light_off();
    m_object->nlc_brain().done(CPolterBrain::eZap);
}

void CPolterStrike::zap_drop(LPCSTR why)
{
    if (m_state != eCharge)
        return;
    const float now = Device.fTimeGlobal;
    POLTER_LOG(m_object, "its zap ends after %.1f s: %s", now - m_since, why);
    m_next = now + s_rnd.randF(m_zap.pause.x, m_zap.pause.y);
    zap_end();
}

void CPolterStrike::hold_command(int n)
{
    static const float normally = READ_IF_EXISTS(pSettings, r_fvector2, "m_poltergeist_e", "nlc_zap_hold", (Fvector2{3.5f, 0.12f})).x;
    m_zap.hold.x = (n >= 0 ? !!n : m_zap.hold.x <= 0.f) ? (normally > 0.f ? normally : 3.5f) : 0.f;
    Msg("~ [polter] it keeps a full zap for %.1f s when you hide", m_zap.hold.x);
}

void CPolterStrike::spot_command(int n)
{
    static const float normally = READ_IF_EXISTS(pSettings, r_fvector2, "m_poltergeist_e", "nlc_zap_spot", (Fvector2{0.4f, 1.2f})).x;
    m_zap.spot.x = (n >= 0 ? !!n : m_zap.spot.x <= 0.f) ? (normally > 0.f ? normally : 0.4f) : 0.f;
    Msg("~ [polter] when you do not come out its zap %s", m_zap.spot.x > 0.f ? "strikes where it last saw you" : "is lost");
}

void CPolterStrike::do_zap() { m_next = m_next_look = 0.f; }

// He shoots into the open shell: enough of that and the charge is gone. The pellets of one shot count once
void CPolterStrike::core_hit(float now)
{
    if (m_state != eCharge || !m_zap.open || !m_zap.breaks || now - m_hit_at < 0.05f)
        return;
    m_hit_at = now;
    if (++m_hits < m_zap.breaks)
        return;
    POLTER_LOG(m_object, "its zap breaks off after %.1f s: %u hits on the open core", now - m_since, m_hits);
    m_next = now + s_rnd.randF(m_zap.pause.x, m_zap.pause.y);
    zap_end();
    if (CPolterShell* S = m_object->nlc_shell())
        S->zap_broken(m_zap.falls, now);
}

// The current finds a live grenade beside the core: it bursts there and the zap is lost ( docs/POLTERGEIST_DESIGN.md 5 )
bool CPolterStrike::zap_grenade(float now)
{
    if (!m_zap.grenade || (now - m_since) / m_length < m_zap.grenade_from)
        return false;
    static xr_vector<CObject*> near_ones;
    const Fvector core = m_object->Position();
    Level().ObjectSpace.GetNearest(near_ones, core, m_zap.grenade_radius, m_object);
    for (CObject* O : near_ones)
    {
        const float d = O->Position().distance_to(core); // the search takes the whole sphere of an object
        if (d > m_zap.grenade_radius)
            continue;
        CGrenade* G = smart_cast<CGrenade*>(O);
        CExplosiveRocket* R = G ? nullptr : smart_cast<CExplosiveRocket*>(O);
        if (!(G && G->nlc_set_off("a charging zap")) && !(R && R->nlc_set_off("a charging zap")))
            continue;
        POLTER_LOG(m_object, "its charge sets off %s, %.1f m from the core, the zap is lost", O->cNameSect().c_str(), d);
        m_next = now + s_rnd.randF(m_zap.pause.x, m_zap.pause.y);
        zap_end();
        return true;
    }
    return false;
}

void CPolterStrike::shape(float now)
{
    if (now < m_next_shape)
        return;
    m_next_shape = now + shape_time;
    m_arcs.clear();
    CActor* A = Actor();
    const Fvector core = m_object->Position();
    Fvector toward;
    toward.sub(chest(A), core).normalize_safe();
    const float k = m_state == eCharge ? std::clamp((now - m_since) / m_length, 0.f, 1.f) : 1.f - std::clamp((now - m_since) / flash_time, 0.f, 1.f);
    if (m_feels) // along the edge where he was, clear also by day
    {
        const float left = std::clamp(1.f - (now - m_feel_at) / 0.6f, 0.f, 1.f), k2 = 0.6f + 0.4f * (1.f - left), eye2 = m_edge.distance_to(Device.vCameraPosition);
        for (u32 i = 0; i < 3; ++i)
        {
            Fvector a = m_edge, b;
            a.add(Fvector{s_rnd.randF(-0.08f, 0.08f), s_rnd.randF(-0.55f, 0.55f), s_rnd.randF(-0.08f, 0.08f)});
            nlc_arcs::arc(m_arcs, s_rnd, blue, core, a, 0.07f, std::max(0.03f, eye2 * 0.005f), 0.55f * k2, 5, 0);
            b.set(a.x + s_rnd.randF(-0.15f, 0.15f), a.y + s_rnd.randF(-0.4f, 0.4f), a.z + s_rnd.randF(-0.15f, 0.15f));
            nlc_arcs::arc(m_arcs, s_rnd, blue, a, b, 0.3f, std::max(0.045f, eye2 * 0.007f), k2, 4, 1);
        }
    }
    if (m_state == eCharge && m_zap.open) // it is the core that shows it; only at the end a few small ones
    {
        if (k > 0.86f)
            for (u32 i = 0; i < 3; ++i)
                nlc_arcs::arc(m_arcs, s_rnd, blue, core, Fvector().mad(core, nlc_arcs::some_dir(s_rnd), 0.22f), 0.3f, 0.03f, 1.f, 4, 0);
        return;
    }
    if (m_state == eFlash)
    {
        if (m_hit)
            nlc_arcs::arc(m_arcs, s_rnd, blue, core, seen_end(A, core), 0.14f, 0.09f * (0.4f + 0.6f * k), 0.3f + 0.7f * k, 5, 6);
        else if (m_at_spot)
            nlc_arcs::arc(m_arcs, s_rnd, blue, core, m_to, 0.14f, 0.09f * (0.4f + 0.6f * k), 0.3f + 0.7f * k, 5, 6);
        else
            nlc_arcs::arc(m_arcs, s_rnd, blue, core, m_to, 0.3f, 0.05f, 0.3f + 0.5f * k, 4, 3);
    }
    // they gather: more, brighter, closer, and lean to him. Never thinner than a few pixels, or nobody sees them from 8 m
    const float eye = core.distance_to(Device.vCameraPosition);
    const u32 count = m_state == eCharge ? 6 + u32(9.f * k) : 4;
    for (u32 i = 0; i < count; ++i)
    {
        Fvector a, b, d = nlc_arcs::some_dir(s_rnd);
        a.mad(core, nlc_arcs::some_dir(s_rnd), 0.1f);
        d.mad(toward, 0.8f * k).normalize_safe();
        b.mad(core, d, s_rnd.randF(0.6f, 1.5f) * (1.1f - 0.35f * k));
        nlc_arcs::arc(m_arcs, s_rnd, blue, a, b, 0.4f, std::max(0.035f, eye * 0.007f) * (1.f + 0.5f * k), (0.55f + 0.45f * k) * s_rnd.randF(0.7f, 1.f), 4, 1);
    }
    // and feel their way to him, further and further: the last warning
    if (m_state == eCharge && k > 0.3f)
    {
        const float out = (k - 0.3f) / 0.7f;
        const u32 feelers = 1 + u32(2.f * out);
        for (u32 i = 0; i < feelers; ++i)
        {
            Fvector b, d = toward;
            d.mad(nlc_arcs::some_dir(s_rnd), 0.22f).normalize_safe();
            b.mad(core, d, core.distance_to(chest(A)) * (0.12f + 0.55f * out) * s_rnd.randF(0.75f, 1.f));
            nlc_arcs::arc(m_arcs, s_rnd, blue, core, b, 0.2f, std::max(0.04f, eye * 0.006f), 0.5f + 0.5f * out, 5, 2);
        }
    }
}

// bright, larger and larger, it beats faster; motes fall into it
void CPolterStrike::core_look(const Fvector& core, float now, float k) const
{
    SNlcFx& fx = nlc_fx();
    const float beat = 1.f + 0.12f * _sin((now - m_since) * (20.f + 50.f * k)), eye = core.distance_to(Device.vCameraPosition);
    const auto glow = [&](float size, float r, float g, float b, float a) {
        a = std::min(a, 1.f);
        fx.sprites.push_back({core, size, size, 0.f, color_rgba_f(r * a, g * a, b * a, 1.f), SNlcFxSprite::spark, 0, false});
    };
    const bool tight = m_object->nlc_shell() && m_object->nlc_shell()->tight(); // it shines through a small hole and the cracks
    const float s = (tight ? 0.26f + 0.36f * k : 0.30f + 0.55f * k) * beat;
    glow(s, 0.80f, 0.90f, 1.f, 1.f);
    glow(s, 0.80f, 0.90f, 1.f, 0.6f + 0.4f * k);
    if (k > 0.3f) // laid over one another they are white
        glow(s * 1.25f, 0.80f, 0.90f, 1.f, (k - 0.3f) * 1.4f);
    glow(0.9f + 1.3f * k, 0.42f, 0.62f, 1.f, 0.30f + 0.55f * k * k);
    fx.bends.push_back({core, 0.95f, 0.02f + 0.03f * k, 1.f, 0.3f, false});
    if (k > 0.12f && eye < 25.f)
        for (u32 m = 0; m < 18; ++m)
        {
            CRandom one(m * 7919u + 5u);
            (void)one.randF();
            const float x = now * 1.9f * (0.8f + 0.4f * one.randF()) + one.randF(), u = x - std::floor(x);
            const Fvector d = nlc_arcs::some_dir(one);
            const float size = std::max(0.03f, eye * 0.005f), a = std::min(1.4f * u * k, 1.f);
            fx.sprites.push_back({Fvector().mad(core, d, 0.62f * (1.f - u)), size, size, 0.f, color_rgba_f(0.6f * a, 0.78f * a, a, 1.f), SNlcFxSprite::spark, 0, false});
        }
}

void CPolterStrike::zap_update(float now)
{
    if (m_zap.power <= 0.f)
        return;
    if (!able() || !m_object->is_hidden())
    {
        if (m_state != eIdle)
            zap_end();
        return;
    }
    CActor* A = Actor();
    const Fvector core = m_object->Position(), to = chest(A);
    const float dist = core.distance_to(to);

    if (m_state == eIdle)
    {
        CPolterBrain& B = m_object->nlc_brain();
        if (!B.may(CPolterBrain::eZap) || !zap_ready(dist) || now < m_next_look)
            return;
        m_next_look = now + 0.1f;
        if (!nlc_polter::free_line(m_object, core, to))
            return;
        B.take(CPolterBrain::eZap, "free line");
        zap_start(now, dist);
    }
    if (m_state == eCharge)
    {
        if (zap_grenade(now))
            return;
        const float k = std::min((now - m_since) / m_length, 1.f);
        if (k >= 1.f && m_held <= 0.f)
            m_held = now;
        if (m_held > 0.f)
            m_object->nlc_brain().still(0.3f); // it does not fly with its stones open
        if (now >= m_next_spot)
        {
            m_next_spot = now + 0.1f;
            if (dist <= m_zap.reach && nlc_polter::free_line(m_object, core, to))
                m_spot = to;
        }
        // full, and he hides: it keeps the charge for a while and waits for him to look out
        bool seen = true, ready = true;
        if (m_held > 0.f && m_zap.hold.x > 0.f)
        {
            seen = dist <= m_zap.reach && nlc_polter::free_line(m_object, core, to);
            if (!seen)
            {
                if (!std::exchange(m_waited, true))
                    POLTER_LOG(m_object, "holds its full zap, %.1f s at most: he hides", m_zap.hold.x);
                m_seen_at = 0.f;
            }
            else if (m_seen_at <= 0.f)
                m_seen_at = now;
            ready = seen && (!m_waited || now - m_seen_at >= m_zap.hold.y);
        }
        // full: it waits a moment if something else is just hitting him
        if (k >= 1.f && ready && nlc_polter::lands_free(now, m_object->nlc_brain().params().gap))
        {
            zap_fire(now, dist, to);
            if (CPolterShell* S = m_object->nlc_shell(); S && m_waited) // he may shoot back now
                S->zap_waited(now);
        }
        else if (!seen && m_feels && now - m_feel_at >= 0.6f && now - m_held > m_zap.hold.x && nlc_polter::lands_free(now, m_object->nlc_brain().params().gap))
        {
            spot_fire(now);
            if (CPolterShell* S = m_object->nlc_shell())
                S->zap_waited(now);
        }
        else if (!seen && m_zap.spot.x <= 0.f && now - m_held > m_zap.hold.x)
        {
            zap_drop("he does not come out");
            return;
        }
        else if (k >= 1.f && now - m_held > 1.5f + (m_waited ? m_zap.hold.x : 0.f)) // the others leave no moment for it
        {
            POLTER_LOG(m_object, "gives its zap up: something else hits him all the time");
            zap_end();
            return;
        }
        else
        {
            nlc_snd::moves(m_snd_charge, core);
            if (m_held > 0.f && now - m_held > 0.08f) // it could, but waits for him
                nlc_snd::loops(m_snd_hold, m_object, core, 0.8f, 1.f, Fvector2{5.f, 50.f});
        }
    }
    if (m_state == eFlash && now - m_since >= flash_time)
    {
        zap_end();
        return;
    }

    const bool feels = m_state == eCharge && m_zap.spot.x > 0.f && m_held > 0.f && m_waited && m_seen_at <= 0.f && now - m_held > m_zap.hold.x - 0.6f;
    if (feels && !m_feels) // always the whole warning
    {
        find_edge(to);
        m_feel_at = now;
    }
    m_feels = feels;
    shape(now);
    SNlcFx& fx = nlc_fx();
    const nlc_polter::SElecLook& L = m_object->nlc_elec();
    nlc_polter::arcs_out(m_arcs, L);
    if (m_feels)
        fx.sprites.push_back({m_edge, 0.7f, 0.7f, 0.f, color_rgba_f(0.4f, 0.6f, 0.95f, 1.f), SNlcFxSprite::spark, 0, false});
    const float flicker = 0.75f + 0.25f * _sin(now * 44.f) + 0.18f * _sin(now * 111.f + 1.f);
    if (m_state == eCharge)
    {
        const float k = std::clamp((now - m_since) / m_length, 0.f, 1.f);
        if (m_zap.open)
        {
            core_look(core, now, k);
            light(L.light, core, 10.f, (0.6f + 6.5f * k * k) * (1.f + 0.12f * _sin((now - m_since) * (20.f + 50.f * k))));
        }
        else
            light(L.light, core, 7.f + 4.f * k, flicker * (0.7f + 2.3f * k));
        s_charge = std::max(s_charge, k * (1.f - 0.5f * std::clamp(dist / std::max(m_zap.reach, 0.1f), 0.f, 1.f)));
    }
    else
    {
        const float k = 1.f - (now - m_since) / flash_time;
        light(L.light, m_hit ? Fvector().lerp(core, to, 0.5f) : m_at_spot ? Fvector().lerp(core, m_edge, 0.85f) : core, 9.f, (m_hit || m_at_spot ? 3.f : 1.2f) * flicker * k);
    }
}

float CPolterStrike::heat_update(float now, float dt)
{
    if (m_heat.power <= 0.f)
        return 0.f;
    float dist = 0.f;
    const CPolterFlame* F = m_object->nlc_fire();
    const float lit = F ? F->heat_k() : 1.f; // calm it hurts nobody
    bool on = able() && lit > 0.02f;
    if (on)
    {
        const Fvector to = chest(Actor());
        dist = m_object->Position().distance_to(to);
        // here standing still does help: only what it senses now
        on = dist < m_heat.reach && (dist < m_heat.near_ || m_object->get_current_detection_level() >= m_object->m_detection_success_level);
        if (on && now >= m_next_look)
        {
            m_next_look = now + 0.2f;
            m_warm_free = nlc_polter::free_line(m_object, m_object->nlc_brain().core(), to);
        }
        on = on && m_warm_free;
    }
    if (on && m_warm <= 0.f)
        Msg("~ [polter] %s: heat, %.1f m", m_object->cName().c_str(), dist);
    m_warm = std::clamp(m_warm + (on ? dt / m_heat.build : -dt / 0.5f), 0.f, 1.f);
    if (!on)
        return 0.f; // a wall or a step out of it helps at once, the build-up fades by itself
    if (now >= m_next_burn && m_warm > 0.3f)
    {
        m_next_burn = now + 1.85f;
        m_burn[s_rnd.randI(3)].play_at_pos(m_object, m_object->Position());
    }
    return m_heat.power * lit * m_warm * std::clamp((m_heat.reach - dist) / std::max(m_heat.reach - m_heat.full, 0.1f), 0.f, 1.f);
}

void nlc_polter::on_frame()
{
    nlc_fx().empty();
    nlc_fx().soft_fine = g_quality;
    s_charge = 0.f;
    budget_frame();
    const float now = Device.fTimeGlobal, dt = Device.Paused() ? 0.f : std::min(Device.fTimeDelta, 0.1f);
    if (brains().empty())
        him_clear();
    else
        him_frame(now);
    if (s_push.on && Device.dwFrame > s_push.frame)
    {
        s_push.on = false;
        CActor* A = Actor();
        CCharacterPhysicsSupport* C = A && A->g_Alive() && !A->Holder() ? A->character_physics_support() : nullptr;
        if (C && C->movement() && C->movement()->Environment() != CPHMovementControl::peAtWall)
            C->movement()->nlc_launch(s_push.v, 150);
    }
    sense_frame(now, dt);
    for (const CPolterBrain* B : brains())
        B->object()->nlc_tele_fx(now, dt);
    thrown_frame(now);
    shells_frame(now, dt); // they go on after a death: the stones fall
    fires_frame(now, dt);
    CPoltergeist::nlc_dead_frame(now);
    ground_frame(now, dt);
    tingle_frame(now, dt);
    alight_frame(now, dt);
    nlc_flamer::frame(now, dt);
    nlc_aflame::frame(now, dt);
    nlc_burning::frame(now);
    fx_frame(now, dt);
    CActor* A = Actor();
    if (!A)
        return;

    float hottest = 0.f;
    for (CPolterStrike* S : s_all)
    {
        S->zap_update(now);
        const float heat = S->heat_update(now, dt);
        if (heat > hottest)
        {
            hottest = heat;
            s_heat_who = S->id();
        }
    }

    // his feet in a burning patch: the greater of the two, never both
    float ground, every = 1.f;
    u16 who = nobody;
    if (A->g_Alive() && !A->Holder() && nlc_burning::under(A->Position(), ground, every, who) && ground > hottest)
    {
        hottest = ground;
        s_heat_who = who;
    }
    else
        every = 1.f;
    // his own sleeves: again only the strongest of them
    if (float own = 0.f; A->g_Alive() && !A->Holder() && (own = alight_rate(who)) > hottest)
    {
        hottest = own;
        s_heat_who = who;
        every = 1.f;
        s_heat_soft += own * dt;
    }

    // one tick a second, in burning patches as often as they say
    s_heat_sum += hottest * dt;
    if (s_heat_sum <= 0.f)
        return;
    s_heat_time += dt;
    if (s_heat_time < every)
        return;
    if (s_heat_soft > 0.f && frail(A)) // that alone never kills
        s_heat_sum -= s_heat_soft;
    s_heat_soft = 0.f;
    if (s_heat_sum <= 0.0001f)
    {
        s_heat_sum = s_heat_time = 0.f;
        return;
    }
    if (const CObject* who = s_heat_who == nobody ? nullptr : Level().Objects.net_Find(s_heat_who); who && A->g_Alive())
        send_hit(A, s_heat_who, who->Position(), chest(A), s_heat_sum, ALife::eHitTypeBurn, BI_NONE);
    s_heat_sum = s_heat_time = 0.f;
}

float nlc_polter::charge() { return s_charge; }

bool nlc_polter::SBurnt::takes(CPoltergeist* object, SHit& H, float now)
{
    const float k = object->conditions().GetHitImmunity(H.hit_type) * object->conditions().nlc_health_hit_part(H.hit_type);
    if (k < EPS)
        return false;
    left = std::min(left + std::max(now - at, 0.f) * rate, 0.25f * rate);
    at = now;
    float bone = 1.f, wound = 1.f;
    object->HitScale(H.boneID, bone, wound);
    const float whole = std::max(k * bone, EPS), lost = std::min(H.power * whole, left);
    H.power = lost / whole;
    if (H.power < 0.0001f) // too little: it stays for the next one
        return true;
    left -= lost;
    return false;
}

void nlc_polter::open_hurts(CPoltergeist* object, float share)
{
    const float had = object->GetfHealth() + object->conditions().nlc_pending_health(), hurt = std::min(share, had - 0.05f);
    if (hurt <= 0.f)
        return;
    object->conditions().ChangeHealth(-hurt);
    POLTER_LOG(object, "laid open by fire, health %.2f to %.2f", had, had - hurt);
}

void nlc_polter::shock(CPoltergeist* object, const Fvector& from, float power)
{
    CActor* A = Actor();
    if (!A || !A->g_Alive() || power <= 0.f)
        return;
    // a hit without a bone neither stops him ( CEntity::Hit ) nor breaks his sprint ( CActor::Hit ): that is what insulated means
    u16 bone = BI_NONE;
    if (!A->nlc_insulated())
        if (IKinematics* K = smart_cast<IKinematics*>(A->Visual()))
            bone = K->LL_BoneID("bip01_spine");
    send_hit(A, object->ID(), from, chest(A), power, ALife::eHitTypeShock, bone);
}

void nlc_polter::burn(CPoltergeist* object, const Fvector& from, float power)
{
    CActor* A = Actor();
    if (!A || !A->g_Alive() || power <= 0.f)
        return;
    // With the body parts off all of it goes to one pool. And whatever he wears and the difficulty does, a whole man survives one of them:
    // 0.6 of the torso, or of the one pool
    const bool parts = A->conditions().body().Enabled();
    if (!parts)
        power *= 0.4f;
    power = std::min(power, (parts ? 2.4f : 0.6f) / std::max(A->conditions().GetHitImmunity(ALife::eHitTypeBurn) * A->conditions().nlc_health_hit_part(ALife::eHitTypeBurn), 0.1f));
    u16 bone = 0; // never none: that would be the steady heat, which costs all parts
    if (IKinematics* K = smart_cast<IKinematics*>(A->Visual()))
        bone = K->LL_BoneID("bip01_spine");
    send_hit(A, object->ID(), from, chest(A), power, ALife::eHitTypeBurn, bone == BI_NONE ? 0 : bone);
    alight(object->ID());
    if (!s_snd_burnt.n)
        s_snd_burnt.load("m_poltergeist_e", "nlc_fire_hit_sound", "", sg_Undefined); // only he hears it
    s_snd_burnt.play(nullptr, Fvector{}, 0.9f, 1.f, Fvector2{2.f, 30.f}, sm_2D);
}

void nlc_polter::push_him(const Fvector& dir, float speed, float up)
{
    s_push = {true, Device.dwFrame, Fvector().mul(dir, speed)};
    s_push.v.y = up;
}

void nlc_polter::clear()
{
    s_push.on = false;
    s_snd_burnt.free();
    him_clear();
    s_charge = 0.f;
    zap_light_off();
    s_light = nullptr;
    s_heat_who = nobody;
    s_heat_sum = s_heat_time = s_heat_soft = 0.f;
    alight_clear();
    budget_clear();
    shells_clear();
    ground_clear();
    tingle_clear();
    nlc_burning::clear();
    nlc_flamer::clear();
    nlc_aflame::clear();
    fx_clear();
    thrown_clear();
    fires_clear();
    CPoltergeist::nlc_dead_clear();
    sense_free();
    nlc_fx().empty();
}
