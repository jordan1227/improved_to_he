#include "stdafx.h"
#include "poltergeist.h"
#include "../../../PhysicsShellHolder.h"
#include "../../../level.h"
#include "../../../actor.h"
#include "../../../IColisiondamageInfo.h"
#include "../../../Artifact.h"
#include "../../../HangingLamp.h" // NLC
#include "../../../InventoryBox.h" // NLC
#include "poltergeist_brain.h" // NLC
#include "poltergeist_him.h" // NLC
#include "poltergeist_strike.h" // NLC
#include "poltergeist_shell.h" // NLC
#include "poltergeist_tele_fx.h" // NLC
namespace
{
constexpr LPCSTR size_names[]{"small", "medium", "large"};

struct SFlying // how fast they were in the last frame: when a contact is told, the thing has been stopped by it already
{
    u16 id;
    float speed, until;
};
xr_vector<SFlying> s_flying;

// NLC: a thing it threw. Counts by its class, not by its weight: a light one would never pass the character's crash speed. Harmless once it has come down
struct SThrownHit : public ICollisionHitCallback
{
    u16 m_id; // the thing
    float m_damage;
    float m_until;
    Fvector m_push; // y: up
    bool m_done{};

    SThrownHit(u16 id, float damage, float until, const Fvector& push) : m_id(id), m_damage(damage), m_until(until), m_push(push) {}
    void call(CPhysicsShellHolder*, float min_cs, float, float& cs, float& hl, ICollisionDamageInfo* di) override
    {
        if (m_done)
            return;
        if (Device.fTimeGlobal > m_until)
        {
            m_done = true;
            return;
        }
        if (cs < min_cs * 0.08f) // it only touches him
            return;
        // cs counts his own speed too: into one that lies there already he may run
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(m_id));
        Fvector v{};
        if (O && O->PPhysicsShell())
            O->PHGetLinearVell(v);
        float fast = v.magnitude();
        for (const SFlying& F : s_flying)
            if (F.id == m_id)
                fast = std::max(fast, F.speed);
        if (fast < 4.f)
            return;
        hl = m_damage;
        di->SetInitiated();
        m_done = true;
        const float along = _sqrt(m_push.x * m_push.x + m_push.z * m_push.z);
        if (along > 0.1f)
            nlc_polter::push_him(Fvector{m_push.x / along, 0.f, m_push.z / along}, along, m_push.y);
    }
};

void numbers(LPCSTR section, LPCSTR key, LPCSTR normally, float* to, u32 count)
{
    const LPCSTR line = READ_IF_EXISTS(pSettings, r_string, section, key, normally);
    string64 one;
    for (u32 i = 0; i < count; ++i)
        to[i] = float(atof(_GetItem(_GetItemCount(line) == int(count) ? line : normally, int(i), one)));
}
} // namespace

CPolterTele::CPolterTele(CPoltergeist* polter) : inherited(polter), m_pmt_object_collision_damage(0.5f), m_nlc_fx(xr_new<CPolterTeleFx>(polter)) {}

CPolterTele::~CPolterTele() { xr_delete(m_nlc_fx); }

void CPolterTele::nlc_fx_frame(float now, float dt) { m_nlc_fx->frame(*this, now, dt, m_nlc_thrown, m_nlc_throw_at, m_nlc_tell); }

void nlc_polter::thrown_frame(float now)
{
    for (size_t i = s_flying.size(); i--;)
    {
        SFlying& F = s_flying[i];
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(F.id));
        const bool over = now > F.until + 0.1f || now < F.until - 30.f;
        if (O && !O->getDestroy() && O->PPhysicsShell() && !over)
        {
            Fvector v{};
            O->PHGetLinearVell(v);
            F.speed = v.magnitude();
            continue;
        }
        if (O && over)
            O->set_collision_hit_callback(nullptr); // an ordinary thing again
        s_flying.erase(s_flying.begin() + i);
    }
}
void nlc_polter::thrown_clear() { s_flying.clear(); }

void CPolterTele::load(LPCSTR section)
{
    inherited::load(section);

    m_pmt_radius = READ_IF_EXISTS(pSettings, r_float, section, "Tele_Find_Radius", 10.f);
    m_pmt_object_min_mass = READ_IF_EXISTS(pSettings, r_float, section, "Tele_Object_Min_Mass", 40.f);
    m_pmt_object_count = READ_IF_EXISTS(pSettings, r_u32, section, "Tele_Object_Count", 3);
    m_nlc_fx->load(section);
    float speed[3], damage[3], tell[3], line[3];
    numbers(section, "nlc_throw_speed", "34,28,20", speed, 3);
    numbers(section, "nlc_throw_damage", "0.6,1.0,1.5", damage, 3);
    numbers(section, "nlc_throw_tell", "0.35,0.4,0.7", tell, 3);
    numbers(section, "nlc_throw_line", "1.15,0.75,0.3", line, 3);
    numbers(section, "nlc_throw_size", "0.012,0.11,0.35,2.0", m_nlc_from, 4);
    constexpr LPCSTR lists[]{"nlc_throw_small", "nlc_throw_medium", "nlc_throw_large"};
    for (u32 i = 0; i < 3; ++i)
    {
        m_nlc_size[i] = {std::max(speed[i], 5.f), damage[i], std::max(tell[i], 0.05f)};
        const LPCSTR names = READ_IF_EXISTS(pSettings, r_string, section, lists[i], "");
        m_nlc_as[i].clear();
        string128 one;
        for (int n = 0; n < _GetItemCount(names); ++n)
            if (_GetItem(names, n, one); one[0])
                m_nlc_as[i].push_back(one);
    }
    m_nlc_tell = m_nlc_size[1].tell;
    m_nlc_line_k = std::max(line[0], 0.2f);
    m_nlc_blind_k = std::max(line[1], 0.2f);
    m_nlc_blind_tell = line[2];
    m_nlc_lead = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_throw_lead", (Fvector2{0.7f, 2.5f}));
    m_nlc_push = READ_IF_EXISTS(pSettings, r_fvector2, section, "nlc_throw_push", (Fvector2{4.5f, 2.f}));
    m_nlc_tell_own = std::max(READ_IF_EXISTS(pSettings, r_float, section, "nlc_throw_tell_own", 1.f), 0.1f);
    m_pmt_distance = READ_IF_EXISTS(pSettings, r_float, section, "Tele_Distance", 50.f);
    m_pmt_object_height = READ_IF_EXISTS(pSettings, r_float, section, "Tele_Object_Height", 10.f);
    m_pmt_time_object_keep = READ_IF_EXISTS(pSettings, r_u32, section, "Tele_Time_Object_Keep", 10000);
    m_pmt_raise_speed = READ_IF_EXISTS(pSettings, r_float, section, "Tele_Raise_Speed", 3.f);
    m_pmt_raise_time_to_wait_in_objects = READ_IF_EXISTS(pSettings, r_u32, section, "Tele_Delay_Between_Objects_Raise_Time", 500);
    m_pmt_object_collision_damage = READ_IF_EXISTS(pSettings, r_float, section, "Tele_Collision_Damage", 0.5f);
    ::Sound->create(m_sound_tele_hold, pSettings->r_string(section, "sound_tele_hold"), st_Effect, SOUND_TYPE_WORLD);
    ::Sound->create(m_sound_tele_throw, pSettings->r_string(section, "sound_tele_throw"), st_Effect, SOUND_TYPE_WORLD);
}

void CPolterTele::update_frame() { inherited::update_frame(); }

// NLC: it lifts what lies about as soon as it fights and keeps up to three things in the air; the brain says when one of them flies
void CPolterTele::update_schedule()
{
    inherited::update_schedule();

    CPolterBrain& B = m_object->nlc_brain();
    const float now = Device.fTimeGlobal;
    if (m_nlc_lands > 0.f && now >= m_nlc_lands)
    {
        m_nlc_lands = 0.f;
        B.done(CPolterBrain::eThrow);
    }
    if (!B.can_attack())
    {
        nlc_drop();
        return;
    }
    if (m_nlc_throw_at > 0.f)
    {
        if (now >= m_nlc_throw_at)
            nlc_throw();
        return;
    }

    if (now >= m_nlc_next_look)
    {
        m_nlc_next_look = now + 0.4f;
        nlc_look();
    }
    if (m_nlc_ready != u16(-1) && B.may(CPolterBrain::eThrow))
    {
        CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(m_nlc_ready));
        const float speed = O ? nlc_speed(O, true) : 1.f, flight = O ? O->Position().distance_to(B.him()) / speed : 0.f;
        const bool line = O && nlc_line(O);
        const float tell = O ? m_nlc_size[nlc_size(O)].tell + (line ? 0.f : m_nlc_blind_tell) : 0.f;
        if (O && nlc_polter::lands_free(now + tell + flight, B.params().gap))
        {
            string256 how;
            xr_sprintf(how, "%s ( %s ) from %.1f m at %.0f m/s after %.2f s, %s, %s", O->cNameSect().c_str(), size_names[nlc_size(O)], O->Position().distance_to(B.him()), speed, tell,
                B.line() ? "free line to him" : "he hides", line ? "and to the thing" : "it does not see the thing");
            B.take(CPolterBrain::eThrow, how);
            m_nlc_tell = tell;
            B.still(m_nlc_tell + 0.3f);
            m_nlc_thrown = m_nlc_ready;
            m_nlc_ready = u16(-1);
            m_nlc_throw_at = now + m_nlc_tell;
            if (CPolterShell* S = m_object->nlc_shell())
                S->open(m_nlc_tell + 0.2f, false);
            nlc_polter::lands(m_nlc_throw_at + flight); // so that a zap keeps off it
            return;
        }
    }

    // nothing lies about here: a piece of the ground, or a stone of its own shell
    if (m_nlc_own && m_nlc_nothing && !m_object->CTelekinesis::get_objects_total_count() && m_nlc_ready == u16(-1) && B.may(CPolterBrain::eThrow) && B.knows() && B.line())
    {
        CPolterShell* S = m_object->nlc_shell();
        const Fvector at = nlc_polter::chest(Actor());
        const float flight = m_object->Position().distance_to(at) / S->throw_speed();
        const bool waits = S->clod_ready() && !nlc_polter::lands_free(now + S->clod_tell() + flight, B.params().gap), clod = !waits && S->clod_starts(now, at); // its moment is taken: not its own armour for that
        const float tell = clod ? S->clod_tell() : m_nlc_tell_own;
        if (clod || (!waits && S->can_throw() && nlc_polter::lands_free(now + tell + flight, B.params().gap) && S->throw_tell(now, tell, at)))
        {
            m_nlc_own_clod = clod;
            B.take(CPolterBrain::eThrow, clod ? "a piece of the ground" : "a stone of its own");
            B.still(tell + 0.3f);
            m_nlc_own = false;
            m_nlc_own_flies = true;
            m_nlc_throw_at = now + tell;
            nlc_polter::lands(m_nlc_throw_at + flight);
            return;
        }
    }

    if (now >= m_nlc_next_raise && m_object->CTelekinesis::get_objects_count() < m_pmt_object_count && Actor()->Position().distance_to(m_object->Position()) < m_pmt_distance)
    {
        m_nlc_nothing = !tele_raise_objects();
        m_nlc_next_raise = now + (m_nlc_nothing ? 1.5f : m_pmt_raise_time_to_wait_in_objects * 0.001f * Random.randF(0.5f, 1.f));
    }
}

// what it holds and could hit him with, the farthest from the ground first come first served
void CPolterTele::nlc_look()
{
    m_nlc_ready = u16(-1);
    m_nlc_own = false;
    if (!m_object->nlc_brain().he_is_inside()) // it does not throw out of its ground
        return;
    for (u32 i = 0; i < m_object->CTelekinesis::get_objects_total_count(); ++i)
    {
        CTelekineticObject* T = m_object->CTelekinesis::objects[i];
        CPhysicsShellHolder* O = T->get_object();
        Fvector at;
        if (!O || (T->get_state() != TS_Keep && !(T->get_state() == TS_Raise && T->time_raise_started + 600 < Device.dwTimeGlobal)) || !nlc_target(O, at))
            continue;
        m_nlc_ready = O->ID();
        return;
    }
    const CPolterBrain& B = m_object->nlc_brain();
    m_nlc_own = m_nlc_nothing && !m_object->CTelekinesis::get_objects_total_count() && B.knows() && B.line() && (m_object->nlc_shell()->clod_ready() || m_object->nlc_shell()->can_throw());
}

// NLC
u32 CPolterTele::nlc_size(const CPhysicsShellHolder* O) const
{
    const shared_str& model = O->cNameVisual();
    for (u32 i = 0; i < 3; ++i)
        for (const shared_str& S : m_nlc_as[i])
            if (S == model)
                return i;
    Fvector s;
    O->BoundingBox().getsize(s);
    const float v = s.x * s.y * s.z;
    return v < m_nlc_from[1] ? 0 : v < m_nlc_from[2] ? 1 : 2;
}

// a small one can weigh next to nothing: what the old least weight kept out by chance stays out by name
bool CPolterTele::nlc_may_lift(const CPhysicsShellHolder* O) const
{
    if (!O->Visual())
        return false;
    const float mass = O->m_pPhysicsShell->getMass();
    const bool light = mass < m_pmt_object_min_mass;
    if (light && (O->story_id() != ALife::_STORY_ID(-1) || smart_cast<const CInventoryItem*>(O) || smart_cast<const CHangingLamp*>(O) || smart_cast<const IInventoryBox*>(O)))
        return false;
    for (const xr_vector<shared_str>& L : m_nlc_as)
        for (const shared_str& S : L)
            if (S == O->cNameVisual())
                return true;
    Fvector s;
    O->BoundingBox().getsize(s);
    const float v = s.x * s.y * s.z;
    return v >= m_nlc_from[0] && v <= m_nlc_from[3];
}

bool CPolterTele::nlc_line(const CPhysicsShellHolder* O, bool look)
{
    const float now = Device.fTimeGlobal;
    SNlcLine* L = nullptr;
    for (SNlcLine& H : m_nlc_lines)
        if (H.id == O->ID())
            L = &H;
    if (L && !look && _abs(now - L->at) < 0.25f)
        return L->free;
    if (!L)
    {
        m_nlc_lines.erase(std::remove_if(m_nlc_lines.begin(), m_nlc_lines.end(), [&](const SNlcLine& H) { return _abs(now - H.at) > 5.f; }), m_nlc_lines.end());
        L = &m_nlc_lines.emplace_back(SNlcLine{O->ID(), false, now});
    }
    const Fvector from = m_object->nlc_brain().core();
    Fvector c, d;
    O->Center(c);
    d.sub(c, from);
    const float len = d.magnitude();
    collide::rq_result R;
    L->free = len < 0.3f || !Level().ObjectSpace.RayPick(from, d.div(len), len, collide::rqtStatic, R, m_object);
    L->at = now;
    return L->free;
}

float CPolterTele::nlc_speed(CPhysicsShellHolder* O, bool look) { return m_nlc_size[nlc_size(O)].speed * (nlc_line(O, look) ? m_nlc_line_k : m_nlc_blind_k); }

void CPolterTele::nlc_info() const
{
    for (const CTelekineticObject* T : m_object->CTelekinesis::objects)
        if (const CPhysicsShellHolder* O = const_cast<CTelekineticObject*>(T)->get_object())
        {
            Fvector s;
            O->BoundingBox().getsize(s);
            Msg("~ [polter] holds %s, model %s, %.3f m3: %s, %.0f kg", O->cNameSect().c_str(), O->cNameVisual().c_str(), s.x * s.y * s.z, size_names[nlc_size(O)],
                O->m_pPhysicsShell ? O->m_pPhysicsShell->getMass() : 0.f);
        }
}

bool CPolterTele::nlc_target(CPhysicsShellHolder* O, Fvector& at, bool* seen)
{
    if (seen)
        *seen = true;
    CPolterBrain& B = m_object->nlc_brain();
    if (B.knows())
    {
        at = get_head_position(Actor());
        if (trace_object(O, at))
            return true;
        Actor()->Center(at);
        if (trace_object(O, at))
            return true;
    }
    if (seen)
        *seen = false;
    // behind something: what stands between them gets it, if that is close to him
    Fvector from, dir, to = B.him();
    to.y += 1.f;
    O->Center(from);
    dir.sub(to, from);
    const float range = dir.magnitude();
    if (range < 1.f)
        return false;
    dir.div(range);
    collide::rq_result R;
    at = to;
    if (Level().ObjectSpace.RayPick(from, dir, range, collide::rqtStatic, R, O))
        at.mad(from, dir, R.range);
    return at.distance_to(to) < 3.f && at.distance_to(from) > 1.f;
}

void CPolterTele::nlc_throw()
{
    CPolterBrain& B = m_object->nlc_brain();
    const float now = Device.fTimeGlobal;
    CPhysicsShellHolder* O = smart_cast<CPhysicsShellHolder*>(Level().Objects.net_Find(m_nlc_thrown));
    m_nlc_throw_at = 0.f;
    m_nlc_thrown = u16(-1);
    if (std::exchange(m_nlc_own_flies, false))
    {
        CPolterShell* S = m_object->nlc_shell();
        const Fvector him = B.knows() ? nlc_polter::chest(Actor()) : B.aim(), to = B.knows() ? nlc_polter::ahead_of_him(m_object, S->aims_from(), him, S->throw_speed(), m_nlc_lead) : him;
        POLTER_LOG(m_object, "throws %s at %.0f m/s, %.1f m ahead of him", m_nlc_own_clod ? "a piece of the ground" : "a stone of its own", S->throw_speed(), to.distance_to(him));
        const float flight = S->throw_now(to);
        if (flight <= 0.f)
        {
            POLTER_LOG(m_object, "throw given up, its stone is gone");
            B.done(CPolterBrain::eThrow);
            return;
        }
        S->throw_sound();
        m_nlc_lands = now + flight + 0.1f;
        nlc_polter::lands(now + flight);
        return;
    }
    Fvector at;
    bool seen = false;
    if (!O || O->getDestroy() || !O->PPhysicsShell() || !m_object->CTelekinesis::is_active_object(O) || !nlc_target(O, at, &seen))
    {
        POLTER_LOG(m_object, "throw given up, %s", O ? "nothing to aim at any more" : "the thing is gone");
        B.done(CPolterBrain::eThrow);
        return;
    }
    const u32 size = nlc_size(O);
    float speed = nlc_speed(O, true);
    const Fvector from = O->Position(), him = at;
    if (seen)
        at = nlc_polter::ahead_of_him(O, from, at, speed, m_nlc_lead);
    // a slow one goes up high: under a low ceiling it has to go faster
    const auto arc_free = [&](float time) {
        Fvector v = Fvector().sub(at, from), a = from;
        TransferenceToThrowVel(v, time, O->EffectiveGravity());
        for (u32 i = 1; i < 6; ++i) // the last piece ends at him or before what hides him
        {
            const float t = time * float(i) / 6.f;
            Fvector b, d;
            b.mad(from, v, t);
            b.y -= 0.5f * O->EffectiveGravity() * t * t;
            d.sub(b, a);
            const float len = d.magnitude();
            collide::rq_result R;
            if (len > EPS_L && Level().ObjectSpace.RayPick(a, d.div(len), len, collide::rqtStatic, R, O))
                return false;
            a = b;
        }
        return true;
    };
    float way = std::max(from.distance_to(at), 0.5f);
    const float first = speed;
    for (u32 n = 0; n < 2 && !arc_free(way / speed); ++n)
        speed *= 1.35f;
    if (seen && speed > first) // sooner there: less ahead of him
    {
        at = nlc_polter::ahead_of_him(O, from, him, speed, m_nlc_lead);
        way = std::max(from.distance_to(at), 0.5f);
    }
    const float flight = way / speed;
    Fvector push{};
    if (size == 2 && m_nlc_push.x > 0.f)
    {
        push.sub(at, from);
        push.y = 0.f;
        push.normalize_safe().mul(m_nlc_push.x);
        push.y = m_nlc_push.y;
    }
    s_flying.erase(std::remove_if(s_flying.begin(), s_flying.end(), [O](const SFlying& F) { return F.id == O->ID(); }), s_flying.end());
    s_flying.push_back({O->ID(), 0.f, now + flight + 0.6f});
    O->set_collision_hit_callback(xr_new<SThrownHit>(O->ID(), m_pmt_object_collision_damage * m_nlc_size[size].damage, now + flight + 0.6f, push));
    m_object->CTelekinesis::fire_t(O, at, flight);
    POLTER_LOG(m_object, "throws %s ( %s ) at %.0f m/s, %.1f m, %.1f m ahead of him", O->cNameSect().c_str(), size_names[size], speed, way, at.distance_to(him));
    m_nlc_fx->flies(O->ID());
    m_nlc_lands = now + flight + 0.1f;
    nlc_polter::lands(now + flight);
}

// no fight any more, or on foot: what it holds falls, what flies goes on
void CPolterTele::nlc_drop()
{
    m_nlc_ready = m_nlc_thrown = u16(-1);
    m_nlc_own = m_nlc_nothing = false;
    if (std::exchange(m_nlc_own_flies, false))
        m_object->nlc_shell()->throw_cancel();
    if (m_nlc_throw_at > 0.f)
    {
        m_nlc_throw_at = 0.f;
        m_object->nlc_brain().done(CPolterBrain::eThrow);
    }
    for (u32 i = m_object->CTelekinesis::get_objects_total_count(); i-- > 0;)
    {
        CTelekineticObject* T = m_object->CTelekinesis::objects[i];
        if ((T->get_state() == TS_Raise || T->get_state() == TS_Keep) && T->get_object())
            m_object->CTelekinesis::deactivate(T->get_object());
    }
}

//////////////////////////////////////////////////////////////////////////
// Выбор подходящих объектов для телекинеза
//////////////////////////////////////////////////////////////////////////
class best_object_predicate
{
    Fvector enemy_pos;
    Fvector monster_pos;

public:
    best_object_predicate(const Fvector& m_pos, const Fvector& pos)
    {
        monster_pos = m_pos;
        enemy_pos = pos;
    }

    bool operator()(const CGameObject* tpObject1, const CGameObject* tpObject2) const
    {
        float dist1 = monster_pos.distance_to(tpObject1->Position());
        float dist2 = enemy_pos.distance_to(tpObject2->Position());
        float dist3 = enemy_pos.distance_to(monster_pos);

        return ((dist1 < dist3) && (dist2 > dist3));
    };
};

class best_object_predicate2
{
    Fvector enemy_pos;
    Fvector monster_pos;

public:
    typedef CObject* CObject_ptr;

    best_object_predicate2(const Fvector& m_pos, const Fvector& pos)
    {
        monster_pos = m_pos;
        enemy_pos = pos;
    }

    bool operator()(const CObject_ptr& tpObject1, const CObject_ptr& tpObject2) const
    {
        float dist1 = enemy_pos.distance_to(tpObject1->Position());
        float dist2 = enemy_pos.distance_to(tpObject2->Position());

        return (dist1 < dist2);
    };
};

//////////////////////////////////////////////////////////////////////////

bool CPolterTele::trace_object(CObject* obj, const Fvector& target)
{
    Fvector trace_from;
    obj->Center(trace_from);

    Fvector dir;
    float range;
    dir.sub(target, trace_from);

    range = dir.magnitude();
    if (range < 0.0001f)
        return false;

    dir.normalize();

    collide::rq_result l_rq;
    if (Level().ObjectSpace.RayPick(trace_from, dir, range, collide::rqtBoth, l_rq, obj))
    {
        if (l_rq.O == Actor())
            return true;
    }

    return false;
}

void CPolterTele::tele_find_objects(xr_vector<CObject*>& objects, const Fvector& pos)
{
    m_nearest.clear();
    Level().ObjectSpace.GetNearest(m_nearest, pos, m_pmt_radius, NULL);

    for (u32 i = 0; i < m_nearest.size(); i++)
    {
        CPhysicsShellHolder* obj = smart_cast<CPhysicsShellHolder*>(m_nearest[i]);
        CCustomMonster* custom_monster = smart_cast<CCustomMonster*>(m_nearest[i]);
        if (!obj || !obj->PPhysicsShell() || !obj->PPhysicsShell()->isActive() || custom_monster || (obj->spawn_ini() && obj->spawn_ini()->section_exist("ph_heavy")) ||
            (obj == m_object) || !nlc_may_lift(obj) || // NLC: by size
            m_object->CTelekinesis::is_active_object(obj) || smart_cast<CArtefact*>(obj) || // NLC: artefacts stay where they are
            (pSettings->line_exist(obj->cNameSect().c_str(), "ph_heavy") && pSettings->r_bool(obj->cNameSect().c_str(), "ph_heavy")) ||
            (pSettings->line_exist(obj->cNameSect().c_str(), "quest_item") && pSettings->r_bool(obj->cNameSect().c_str(), "quest_item")) || obj->hasFixedBones() ||
            !obj->m_pPhysicsShell->get_ApplyByGravity())
            continue;

        Fvector center;
        Actor()->Center(center);

        if (trace_object(obj, center) || trace_object(obj, get_head_position(Actor())))
            objects.push_back(obj);
    }
}

bool CPolterTele::tele_raise_objects()
{
    // find objects near actor
    xr_vector<CObject*> tele_objects;
    tele_objects.reserve(20);

    // получить список объектов вокруг врага
    tele_find_objects(tele_objects, Actor()->Position());

    // получить список объектов вокруг монстра
    tele_find_objects(tele_objects, m_object->Position());

    // получить список объектов между монстром и врагом
    float dist = Actor()->Position().distance_to(m_object->Position());
    Fvector dir;
    dir.sub(Actor()->Position(), m_object->Position());
    dir.normalize();

    Fvector pos;
    pos.mad(m_object->Position(), dir, dist / 2.f);
    tele_find_objects(tele_objects, pos);

    // сортировать и оставить только необходимое количество объектов
    std::sort(tele_objects.begin(), tele_objects.end(), best_object_predicate2(m_object->Position(), Actor()->Position()));

    // оставить уникальные объекты
    tele_objects.erase(std::unique(tele_objects.begin(), tele_objects.end()), tele_objects.end());

    // оставить необходимое количество объектов
    // if (tele_objects.size() > m_pmt_tele_object_count) tele_objects.resize	(m_pmt_tele_object_count);

    //// активировать
    // for (u32 i=0; i<tele_objects.size(); i++) {
    //	CPhysicsShellHolder *obj = smart_cast<CPhysicsShellHolder *>(tele_objects[i]);

    //	// применить телекинез на объект
    //	bool	rotate = false;

    //	CTelekinesis::activate		(obj, m_pmt_tele_raise_speed, m_pmt_tele_object_height, m_pmt_tele_time_object_keep, rotate);
    //}

    if (!tele_objects.empty())
    {
        CPhysicsShellHolder* obj = smart_cast<CPhysicsShellHolder*>(tele_objects[0]);

        // применить телекинез на объект
        bool rotate = false;

        CTelekineticObject* tele_obj = m_object->CTelekinesis::activate(obj, m_pmt_raise_speed, m_pmt_object_height, m_pmt_time_object_keep, rotate);
        if (!tele_obj)
            return false;
        tele_obj->set_sound(m_sound_tele_hold, m_sound_tele_throw);
        POLTER_LOG(m_object, "lifts %s ( %s ), %.1f m from him, %s", obj->cNameSect().c_str(), size_names[nlc_size(obj)], obj->Position().distance_to(Actor()->Position()),
            nlc_line(obj, true) ? "it sees it" : "it does not see it"); // NLC

        return true;
    }

    return false;
}

void CPolterTele::on_destroy()
{
    inherited::on_destroy();
    deactivate();
    m_nlc_fx->clear();
}

void CPolterTele::on_die()
{
    inherited::on_die();
    deactivate();
    m_nlc_fx->clear();
}

void CPolterTele::deactivate()
{
    m_object->CTelekinesis::deactivate();
    m_nlc_ready = m_nlc_thrown = u16(-1);
    m_nlc_own = m_nlc_own_flies = m_nlc_nothing = false;
    m_nlc_throw_at = m_nlc_lands = 0.f;
    m_nlc_lines.clear();
}
