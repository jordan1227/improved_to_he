#include "stdafx.h"
#include "anomaly_detector.h"
#include "../../CustomMonster.h"
#include "../../restricted_object.h"
#include "../../level.h"
#include "../../space_restriction_manager.h"
#include "../../movement_manager.h"
#include "../../patrol_path_manager.h"
#include "patrol_path.h"
#include "ai_monster_utils.h"
#include "basemonster/base_monster.h"

namespace
{
// NLC: names the change for CBaseMonster::on_restrictions_change (called from inside), docs/BURER_REDESIGN.md 8.30
struct SNlcRestrWhy
{
    SNlcRestrWhy(LPCSTR why, const xr_vector<u16>& zones)
    {
        CBaseMonster::s_nlc_restr_why = why;
        CBaseMonster::s_nlc_restr_zone = zones.empty() ? u16(-1) : zones.front();
    }
    ~SNlcRestrWhy()
    {
        CBaseMonster::s_nlc_restr_why = nullptr;
        CBaseMonster::s_nlc_restr_zone = u16(-1);
    }
};
} // namespace

CAnomalyDetector::CAnomalyDetector(CCustomMonster* monster) : m_object(monster) {}

CAnomalyDetector::~CAnomalyDetector() {}

void CAnomalyDetector::load(LPCSTR section)
{
    m_radius = READ_IF_EXISTS(pSettings, r_float, section, "Anomaly_Detect_Radius", 15.f);
    m_time_to_rememeber = READ_IF_EXISTS(pSettings, r_u32, section, "Anomaly_Detect_Time_Remember", 30000);
    m_detect_probability = READ_IF_EXISTS(pSettings, r_float, section, "Anomaly_Detect_Probability", 1.f);
    m_nlc_attention = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_anomaly_attention", 1.f), 0.f, 1.f);
    m_nlc_fight_attention = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_fight_attention", m_nlc_attention), 0.f, 1.f);
    m_nlc_memory = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_memory_k", 1.f), 0.1f, 10.f);
    m_nlc_risk = std::clamp(READ_IF_EXISTS(pSettings, r_float, section, "nlc_spring_risk", 0.f), 0.f, 1.f);
    m_nlc_fight_notice = READ_IF_EXISTS(pSettings, r_float, section, "nlc_fight_notice", -1.f);
    m_nlc_never_learns = READ_IF_EXISTS(pSettings, r_bool, section, "nlc_never_learns_springs", false);

    m_ignore_clsids.clear();
    if (pSettings->line_exist(section, "Anomaly_Detect_Ignore"))
    {
        LPCSTR ignore = pSettings->r_string(section, "Anomaly_Detect_Ignore");
        string64 temp;
        for (u32 i = 0, n = _GetItemCount(ignore); i < n; ++i)
            m_ignore_clsids.push_back(TEXT2CLSID(_GetItem(ignore, i, temp)));
    }
}

void CAnomalyDetector::reinit()
{
    m_storage.clear();

    m_active = false;
    m_forced = false;
    m_nlc_suspended = false;
    m_nlc_risk_until = 0;
    m_nlc_caught.clear();
    m_nlc_pack.clear();
    m_nlc_fight = m_nlc_fight_new = false;
}

bool CAnomalyDetector::nlc_expired(const SAnomalyInfo& info) const
{
    const u32 life = info.life ? info.life : m_time_to_rememeber;
    return life != NLC_WHOLE_FIGHT && info.time_registered + life < time();
}

u32 CAnomalyDetector::nlc_left(const SAnomalyInfo& info) const
{
    const u32 life = info.life ? info.life : m_time_to_rememeber;
    if (life == NLC_WHOLE_FIGHT || !info.time_registered)
        return life;
    const u32 gone = time() - info.time_registered;
    return gone < life ? life - gone : 0;
}

// NLC: how long a Springboard is remembered: a little longer by strong ones, a strong Springboard longer than a weak one
u32 CAnomalyDetector::nlc_memory(const CCustomZone* zone, u32 caught, bool mate) const
{
    const float ms = 1000.f * zone->nlc_memory_k();
    if (mate)
        return u32(12.f * float(1u << (std::clamp(caught, 1u, 3u) - 1)) * ms * m_nlc_memory); // 12, 24, 48 s: the more of the pack it has had in this fight
    if (caught > 2)
        return m_nlc_memory < 1.f || !m_nlc_fight ? u32(60.f * ms) : NLC_WHOLE_FIGHT; // only the end of a fight ends the latter
    return u32((caught == 2 ? 48.f : ::Random.randF(16.f, 24.f)) * ms * m_nlc_memory);
}

void CAnomalyDetector::nlc_fight_update(bool enemy)
{
    if (enemy)
    {
        m_nlc_fight_new |= !m_nlc_fight;
        m_nlc_fight = true;
        m_nlc_fight_at = time();
        return;
    }
    if (!m_nlc_fight || time() - m_nlc_fight_at < 30000)
        return;
    m_nlc_fight = false;
    m_nlc_caught.clear();
    m_nlc_pack.clear();
    for (SAnomalyInfo& it : m_storage)
        if (it.life == NLC_WHOLE_FIGHT)
            it.life = u32(24000.f * m_nlc_memory);
    // a Kisel it overlooked in the fight: its time does not run out while it stays near, and calm it notices every one ( 5.11c )
    m_storage.erase(std::remove_if(m_storage.begin(), m_storage.end(), [](const SAnomalyInfo& info) { return info.acid && info.ignored && info.seen; }), m_storage.end());
}

// Its own word comes first: nlc_fight_notice_<kind of the zone>, then nlc_fight_notice, both 0 .. 1; then the zone's keys and its nlc_fight_attention
float CAnomalyDetector::nlc_fight_chance(const CCustomZone* zone) const
{
    float own = m_nlc_fight_notice;
    if (zone->nlc_notice_kind().size())
    {
        string128 key;
        xr_sprintf(key, "nlc_fight_notice_%s", zone->nlc_notice_kind().c_str());
        own = READ_IF_EXISTS(pSettings, r_float, m_object->cNameSect(), key, own);
    }
    if (own >= 0.f)
        return std::min(own, 1.f);
    // how well it is seen ( monster_fight_notice_k ) x the attention of the creature, and on top what danger alone tells it ( monster_fight_danger ).
    // A creature without any attention never notices ( docs/ANOMALY_VISUALS_DESIGN.md 5.32 )
    const float k = zone->nlc_fight_notice_k(), a = m_detect_probability * m_nlc_fight_attention;
    if (k < 0.f)
        return -1.f;
    const float d = zone->nlc_fight_danger();
    return a <= 0.f ? 0.f : std::min(d + (1.f - d) * std::min(a * k, 1.f), 0.95f);
}

// Zones with monster_fight_notice_k: what it noticed while it was calm does not count any more, it looks anew in the heat of the fight
void CAnomalyDetector::nlc_fight_forget()
{
    m_nlc_fight_new = false;
    xr_vector<u16> temp_out_restrictors;
    xr_vector<u16> temp_in_restrictors;
    auto drop = [this](const SAnomalyInfo& info) {
        const CCustomZone* zone = info.seen ? smart_cast<CCustomZone*>(Level().Objects.net_Find(info.id)) : nullptr;
        if (!zone)
            return false;
        const float chance = nlc_fight_chance(zone);
        return chance >= 0.f && (chance < 1.f || info.ignored); // one it is sure to notice again stays avoided
    };
    for (const SAnomalyInfo& it : m_storage)
        if (it.time_registered && !it.held && !it.ignored && drop(it))
            temp_in_restrictors.push_back(it.id);
    if (!temp_in_restrictors.empty())
    {
        SNlcRestrWhy why("does not mind an anomaly in a fight", temp_in_restrictors);
        m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, temp_in_restrictors);
    }
    m_storage.erase(std::remove_if(m_storage.begin(), m_storage.end(), drop), m_storage.end());
}

void CAnomalyDetector::update_schedule()
{
    // NLC flytrap: the enemy (monsters only) for the zones entered while it is inside them
    CBaseMonster* nlc_monster = smart_cast<CBaseMonster*>(m_object);
    const CEntityAlive* nlc_enemy = nlc_monster ? nlc_monster->EnemyMan.get_enemy() : nullptr;
    const bool nlc_thrown = nlc_monster && nlc_monster->nlc_thrown(); // in the air above the Springboard it has just learned
    if (nlc_monster)
        nlc_fight_update(!!nlc_enemy);

    if (m_active)
        feel_touch_update(m_object->Position(), m_radius);

    if (m_storage.empty())
        return;

    // docs/ANOMALY_VISUALS_DESIGN.md 5.20 B: closing or opening a zone takes the path away it rolls on; that waits until it stands ( under 1 s )
    if (nlc_monster && nlc_monster->nlc_rolling())
    {
        m_nlc_rolled = true;
        return;
    }
    const bool nlc_rolled = std::exchange(m_nlc_rolled, false);
    if (m_nlc_fight_new)
        nlc_fight_forget();

    xr_vector<u16> temp_out_restrictors;
    xr_vector<u16> temp_in_restrictors;

    temp_in_restrictors.reserve(m_storage.size());

    // add new restrictions
    for (ANOMALY_INFO_VEC_IT it = m_storage.begin(); it != m_storage.end(); it++)
    {
        // NLC flytrap: a zone with monster_follow_enemy is not avoided while the enemy stands in it
        bool enemy_inside = false;
        if (nlc_enemy && !it->ignored)
        {
            CCustomZone* zone = smart_cast<CCustomZone*>(Level().Objects.net_Find(it->id));
            if (zone && !zone->getDestroy() && zone->nlc_follow_enemy())
            {
                Fsphere sphere;
                sphere.set(nlc_enemy->Position(), 0.5f);
                enemy_inside = !!zone->inside(sphere);
            }
        }
        if (enemy_inside && !it->held)
        {
            if (it->time_registered != 0)
            {
                xr_vector<u16> lifted{it->id};
                SNlcRestrWhy why("goes into an anomaly after the enemy", lifted);
                m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, lifted);
            }
            it->held = true;
            it->follow = true;
            it->time_registered = time();
            if (CBaseMonster::nlc_evade_debug())
                Msg("~ [evade] [%s]: anomaly [%u] entered after the enemy", m_object->cName().c_str(), it->id);
            continue;
        }
        if (enemy_inside && it->held)
            it->follow = true; // learned or suspended meanwhile: it stays lifted for the enemy's sake
        if (it->follow)
        {
            if (enemy_inside)
            {
                it->time_registered = time();
                continue;
            }
            it->follow = false; // back to the ordinary held entry: avoided again once the monster is outside it
        }

        if (it->time_registered == 0)
        {
            it->time_registered = time();
            bool in_it = false; // it rolled or charged into it: closed on top of it, it could not walk out
            if (nlc_rolled)
            {
                CCustomZone* zone = smart_cast<CCustomZone*>(Level().Objects.net_Find(it->id));
                Fsphere sphere;
                sphere.set(m_object->Position(), 1.f);
                in_it = zone && !zone->getDestroy() && zone->inside(sphere);
            }
            if (in_it || nlc_thrown || (m_nlc_suspended && (it->spring() || !m_nlc_springs_only)))
                it->held = true; // NLC: noticed during a committed lunge or a throw: avoided from its end on
            else
                temp_in_restrictors.push_back(it->id);
        }
        else if (it->held && !m_nlc_suspended)
        {
            // NLC: the lunge is over: avoided again once the monster is outside it
            CCustomZone* zone = smart_cast<CCustomZone*>(Level().Objects.net_Find(it->id));
            Fsphere sphere;
            sphere.set(m_object->Position(), 1.f);
            const bool renew = !it->life || it->fresh; // a lunge does not make it remember a Springboard longer
            if (zone && !zone->getDestroy() && (nlc_thrown || zone->inside(sphere)))
            {
                if (renew)
                    it->time_registered = time(); // still in it: stays remembered
                continue;
            }
            it->held = false;
            it->fresh = false;
            if (renew)
                it->time_registered = time();
            if (nlc_expired(*it))
                it->ignored = true; // forgotten meanwhile, nothing to remove
            else if (zone && !zone->getDestroy())
            {
                temp_in_restrictors.push_back(it->id);
                if (CBaseMonster::nlc_evade_debug())
                    Msg("~ [evade] [%s]: anomaly [%s] avoided again", m_object->cName().c_str(), zone->cName().c_str());
            }
            else
                it->ignored = true; // gone: forgotten by the timer, nothing to remove
        }
    }
    {
        SNlcRestrWhy why("avoids an anomaly now", temp_in_restrictors);
        m_object->movement().restrictions().add_restrictions(temp_out_restrictors, temp_in_restrictors);
    }

    // remove old restrictions
    temp_in_restrictors.clear();
    for (ANOMALY_INFO_VEC_IT it = m_storage.begin(); it != m_storage.end(); it++)
    {
        if (nlc_expired(*it) && !it->ignored && !it->held)
        {
            temp_in_restrictors.push_back(it->id);
            if (it->life && m_nlc_fight)
            {
                const CObject* zone = Level().Objects.net_Find(it->id);
                nlc_zone_msg("~ [springboard] [%s] forgets %s", m_object->cName().c_str(), zone ? zone->cName().c_str() : "a zone that is gone");
            }
        }
    }
    {
        SNlcRestrWhy why("forgets an anomaly", temp_in_restrictors);
        m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, temp_in_restrictors);
    }

    // remove from storage
    m_storage.erase(std::remove_if(m_storage.begin(), m_storage.end(), [this](const SAnomalyInfo& info) { return !info.held && nlc_expired(info); }), m_storage.end());
}

BOOL CAnomalyDetector::feel_touch_contact(CObject* obj)
{
    auto custom_zone = smart_cast<CCustomZone*>(obj);
    if (!custom_zone)
        return FALSE;

    // if its NOT A restrictor - skip
    if (custom_zone->restrictor_type() == RestrictionSpace::eRestrictorTypeNone)
        return FALSE;

    if (!custom_zone->IsEnabled())
        return FALSE;

    if (std::find(m_ignore_clsids.begin(), m_ignore_clsids.end(), obj->CLS_ID) != m_ignore_clsids.end())
        return FALSE;

    on_contact(obj);

    return FALSE;
}

void CAnomalyDetector::on_contact(CObject* obj)
{
    if (obj->getDestroy())
        return;

    auto custom_zone = smart_cast<CCustomZone*>(obj);

    ASSERT_FMT(custom_zone, "[%s]: %s not a CCUstomZone", __FUNCTION__, obj->cName().c_str());

    if (custom_zone->ZoneState() == CCustomZone::eZoneStateDisabled)
        return;

    const bool nlc_spring = custom_zone->nlc_detect_attention() && smart_cast<CBaseMonster*>(m_object);
    if (nlc_spring && m_nlc_never_learns && (m_nlc_fight ? nlc_fight_chance(custom_zone) <= 0.f : !custom_zone->nlc_is_acid() && !custom_zone->nlc_flytrap())) // calm, even a zombie walks round a Kisel
        return;

    auto it = std::find_if(m_storage.begin(), m_storage.end(), [custom_zone](const auto& it) { return it.id == custom_zone->ID(); });
    if (it != m_storage.end())
    {
        if (nlc_spring && nlc_statue_look(*it, custom_zone))
            return;
        // NLC: 0 = learned ( nlc_learn ) and not closed for it yet: with a time set here update_schedule would never close it.
        // In a fight a Springboard is forgotten although it is near
        if (it->time_registered && !(it->life && (m_nlc_fight || it->leaving)))
            it->time_registered = time();
        return;
    }

    if (Level().space_restriction_manager().restriction_presented(m_object->movement().restrictions().in_restrictions(), custom_zone->cName()))
        return;

    SAnomalyInfo info;
    info.id = obj->ID();
    // NLC flytrap: a zone can be harder for monsters to notice (zone key monster_detect_k); stalkers always see it
    float probability = m_detect_probability;
    if (smart_cast<CBaseMonster*>(m_object))
    {
        float k = custom_zone->nlc_detect_k();
        if (custom_zone->nlc_detect_attention()) // the careless species miss it, the watchful ones never do
            k += (1.f - k) * m_nlc_attention * custom_zone->nlc_calm_attention();
        probability *= k;
        if (nlc_spring)
        {
            probability = std::min(probability * custom_zone->nlc_notice_k(), 1.f);
            info.life = nlc_memory(custom_zone, 0, false); // then it notices or overlooks it anew
            info.seen = true;
            info.acid = custom_zone->nlc_is_acid() || custom_zone->nlc_flytrap();
        }
    }
    const float hot = nlc_spring && m_nlc_fight ? nlc_fight_chance(custom_zone) : -1.f;
    const bool heat = hot >= 0.f;
    if (heat)
        probability = hot;
    if (!fsimilar(probability, 1.f) && Random.randF() >= probability)
    {
        info.ignored = true;
        info.time_registered = time();
        if (heat)
            info.life = std::max(info.life, 30000u); // asked every few seconds it would notice it in every longer fight
    }
    else if (!patrol_survives(custom_zone))
    {
        // NLC: avoiding this zone would leave the active patrol path without an accessible vertex - remember it as ignored
        info.ignored = true;
        info.time_registered = time();
        if (CBaseMonster::nlc_evade_debug())
            Msg("~ [evade] [%s]: anomaly [%s] noticed, ignored (blocks every vertex of patrol path [%s])", m_object->cName().c_str(), obj->cName().c_str(),
                m_object->movement().patrol().path_name().c_str());
    }
    else
    {
        info.ignored = false;
        info.time_registered = 0;
        if (CBaseMonster::nlc_evade_debug())
            Msg("~ [evade] [%s]: anomaly [%s] noticed, avoided", m_object->cName().c_str(), obj->cName().c_str());
    }
    m_storage.emplace_back(std::move(info));
}

// NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.12k ): a frozen body standing in the ice is seen by those who overlooked the zone, the careless kinds too. Each new
// one gives them another look. Broken or thawed, they go in there again after a moment. What being caught taught them stays
bool CAnomalyDetector::nlc_statue_look(SAnomalyInfo& it, CCustomZone* zone)
{
    const u32 all = zone->nlc_statues();
    if (it.statue)
    {
        if (all)
        {
            it.statues = std::min(it.statues, all);
            if (it.time_registered && !it.held)
                it.time_registered = time(); // as long as it stands there
            return true;
        }
        it.statue = false;
        it.leaving = true;
        it.statues = 0;
        it.life = u32(::Random.randI(2000, 3000));
        if (it.time_registered)
            it.time_registered = time();
        nlc_zone_msg("~ [ice] [%s] sees no statue in %s any more", m_object->cName().c_str(), zone->cName().c_str());
        return true;
    }
    it.statues = std::min(it.statues, all);
    if (!it.ignored || all <= it.statues)
        return false;

    Fsphere sphere;
    sphere.set(m_object->Position(), 1.f);
    if (zone->inside(sphere)) // too late, it cannot be closed for it now
        return false;
    Fvector eyes;
    m_object->Center(eyes);
    const u32 seen = zone->nlc_statues(&eyes);
    if (seen <= it.statues)
        return false;
    it.statues = seen;
    const bool minds = ::Random.randF() < zone->nlc_statue_chance(seen);
    if (!minds || !patrol_survives(zone))
    {
        nlc_zone_msg("~ [ice] [%s] sees %u statue(s) in %s and %s", m_object->cName().c_str(), seen, zone->cName().c_str(), minds ? "cannot avoid it, its patrol path is in there" : "does not mind");
        return false;
    }
    it.ignored = false;
    it.held = false;
    it.time_registered = 0; // closed for it in this update
    it.life = std::max(nlc_memory(zone, 0, false), 1u);
    it.seen = true;
    it.statue = true;
    it.leaving = false;
    nlc_zone_msg("~ [ice] [%s] sees %u statue(s) in %s and avoids it", m_object->cName().c_str(), seen, zone->cName().c_str());
    return true;
}

// NLC: true unless the object has a patrol path assigned and every vertex is already inaccessible or inside the zone.
// The path type is not checked: monsters keep the scheme's path while attacking and return to it afterwards.
// A fully blocked patrol path used to be fatal in CPatrolPathManager::select_point (X-18 snork, x18_snork_walk_1).
bool CAnomalyDetector::patrol_survives(CCustomZone* zone) const
{
    CMovementManager& movement = m_object->movement();
    const CPatrolPath* path = movement.patrol().get_path();
    if (!path || path->vertices().empty())
        return true;

    for (const auto& it : path->vertices())
    {
        const Fvector& position = it.second->data().position();
        if (!movement.restrictions().accessible(position))
            continue;

        Fsphere sphere;
        sphere.set(position, EPS_L);
        if (!zone->inside(sphere))
            return true;
    }
    return false;
}

void CAnomalyDetector::activate(bool force)
{
    if (m_forced && !force)
        return;
    m_forced = force;
    m_active = true;
}

void CAnomalyDetector::deactivate(bool force)
{
    if (m_forced && !force)
        return;
    m_forced = force;
    m_active = false;
}

void CAnomalyDetector::remove_all_restrictions()
{
    xr_vector<u16> temp_out_restrictors;
    xr_vector<u16> temp_in_restrictors;

    temp_in_restrictors.reserve(m_storage.size());
    for (ANOMALY_INFO_VEC_IT it = m_storage.begin(); it != m_storage.end(); it++)
        if (!it->held) // NLC: a held one has no restriction now
            temp_in_restrictors.push_back(it->id);
    m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, temp_in_restrictors);
    m_storage.clear();
    m_nlc_caught.clear();
    m_nlc_pack.clear();
}

void CAnomalyDetector::remove_restriction(u16 id)
{
    auto it = std::find_if(m_storage.begin(), m_storage.end(), [id](const auto& it) { return it.id == id; });

    if (it != m_storage.end())
    {
        xr_vector<u16> temp_out_restrictors;
        xr_vector<u16> temp_in_restrictors;
        if (!it->held) // NLC
            temp_in_restrictors.push_back(it->id);
        m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, temp_in_restrictors);
        m_storage.erase(it);
    }
}

// NLC polish pass 9: restrictions in force now (noticed, not ignored, not held)
u32 CAnomalyDetector::nlc_avoided() const
{
    u32 n = 0;
    for (const SAnomalyInfo& it : m_storage)
        if (it.time_registered != 0 && !it.ignored && !it.held)
            ++n;
    return n;
}

// NLC flytrap: a monster trapped in a zone it did not notice (and its mates around) now know it. One standing in it gets
// a held entry: the restriction comes when it is outside.
bool CAnomalyDetector::nlc_learn(CCustomZone* zone, bool mate)
{
    if (!zone || zone->getDestroy() || zone->restrictor_type() == RestrictionSpace::eRestrictorTypeNone || !zone->IsEnabled())
        return false;
    const bool spring = zone->nlc_detect_attention() && smart_cast<CBaseMonster*>(m_object);
    if (spring && m_nlc_never_learns && !zone->nlc_flytrap())
        return false;
    if (!patrol_survives(zone))
        return false;

    Fsphere sphere;
    sphere.set(m_object->Position(), 1.f);
    const bool in_it = !!zone->inside(sphere);

    const u16 id = zone->ID();
    u32 life = 0;
    if (spring)
    {
        const auto count = [&](xr_vector<SNlcCaught>& all, u32 once) { // within so many ms it is the same lesson
            auto c = std::find_if(all.begin(), all.end(), [id](const SNlcCaught& it) { return it.zone == id; });
            if (c == all.end())
                c = all.insert(all.end(), SNlcCaught{id, 0, time()});
            else if (!m_nlc_fight && time() - c->at > 60000)
                c->times = 0;
            else if (c->times && time() - c->at < once)
                return c->times;
            c->at = time();
            return ++c->times;
        };
        const u32 victims = count(m_nlc_pack, 1000); // of its pack, itself too; those caught together are one lesson
        const u32 times = mate ? 0 : count(m_nlc_caught, 0);
        life = nlc_memory(zone, mate ? victims : times, mate);
        if (!mate && zone->nlc_learns_pack() && life != NLC_WHOLE_FIGHT) // who was caught is no less careful than those who watched
            life = std::max(life, nlc_memory(zone, victims, true));
        if (!mate)
        {
            string32 how_long;
            if (life == NLC_WHOLE_FIGHT)
                xr_strcpy(how_long, "this fight");
            else
                xr_sprintf(how_long, "%.0f s", float(life) * 0.001f);
            nlc_zone_msg(zone->nlc_flytrap() ? "~ [flytrap] [%s] caught %u times by %s, remembers it for %s" :
                    zone->nlc_is_ice()      ? "~ [ice] [%s] caught %u times by %s, remembers it for %s" :
                    zone->nlc_greedy()      ? "~ [greedy] [%s] caught %u times by %s, remembers it for %s" :
                    zone->nlc_is_acid()     ? "~ [acid] [%s] caught %u times by %s, remembers it for %s" :
                                              "~ [springboard] [%s] caught %u times by %s, remembers it for %s",
                         m_object->cName().c_str(), times, zone->cName().c_str(), how_long); // nlc_zone_msg takes the tag from the format
        }
    }

    auto it = std::find_if(m_storage.begin(), m_storage.end(), [id](const SAnomalyInfo& info) { return info.id == id; });
    if (it == m_storage.end())
    {
        if (Level().space_restriction_manager().restriction_presented(m_object->movement().restrictions().in_restrictions(), zone->cName()))
            return true;
        SAnomalyInfo info;
        info.id = id;
        info.ignored = false;
        info.held = in_it;
        info.time_registered = in_it ? time() : 0;
        info.life = life;
        info.acid = zone->nlc_is_acid() || zone->nlc_flytrap(); // nobody leaps over one
        info.fresh = in_it;
        m_storage.emplace_back(std::move(info));
        return true;
    }
    it->seen = false;
    if (!it->ignored) // known already
    {
        if (life) // taught now, that lasts longer than the statue; the time left stays the longer one
            it->statue = false;
        if (life && (!mate || nlc_left(*it) < life)) // what a mate shows it never shortens what it knows
        {
            it->life = life;
            it->leaving = false;
            it->fresh = it->held;
            if (it->time_registered)
                it->time_registered = time();
        }
        return true;
    }
    it->ignored = false;
    it->statue = it->leaving = false;
    it->held = in_it;
    it->time_registered = in_it ? time() : 0;
    it->life = life;
    it->fresh = in_it;
    return true;
}

void CAnomalyDetector::nlc_lift()
{
    const bool was = m_nlc_suspended, springs_only = m_nlc_springs_only;
    nlc_suspend();
    m_nlc_suspended = was;
    m_nlc_springs_only = springs_only;
}

u32 CAnomalyDetector::nlc_forget_springs()
{
    xr_vector<u16> temp_out_restrictors;
    xr_vector<u16> temp_in_restrictors;
    u32 known = 0;
    for (const SAnomalyInfo& it : m_storage)
        if (it.life)
        {
            known += !it.ignored;
            if (!it.held && !it.ignored)
                temp_in_restrictors.push_back(it.id);
        }
    if (!temp_in_restrictors.empty())
    {
        SNlcRestrWhy why("forgets the Springboards ( test command )", temp_in_restrictors);
        m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, temp_in_restrictors);
    }
    m_storage.erase(std::remove_if(m_storage.begin(), m_storage.end(), [](const SAnomalyInfo& info) { return info.life != 0; }), m_storage.end());
    m_nlc_caught.clear();
    m_nlc_pack.clear();
    return known;
}

void CAnomalyDetector::nlc_suspend(bool springs_only)
{
    m_nlc_suspended = true;
    m_nlc_springs_only = springs_only;
    xr_vector<u16> temp_out_restrictors;
    xr_vector<u16> temp_in_restrictors;
    for (SAnomalyInfo& it : m_storage)
        if (it.time_registered != 0 && !it.ignored && !it.held && (it.spring() || !springs_only))
        {
            it.held = true;
            temp_in_restrictors.push_back(it.id);
        }
    SNlcRestrWhy why("ignores the anomalies for a lunge", temp_in_restrictors);
    if (!temp_in_restrictors.empty())
        m_object->movement().restrictions().remove_restrictions(temp_out_restrictors, temp_in_restrictors);
}

// NLC polish pass 10: is the straight way from..to clear of the volumes of the anomalies avoided now? The volume itself,
// not the restriction around it: a target standing at the edge of an anomaly is inside the restriction margin, and the
// path test refused the line to it (no committed lunge, often no lunge line at all).
bool CAnomalyDetector::nlc_segment_clear(const Fvector& from, const Fvector& to, bool lifted_too, float radius) const
{
    const float len = from.distance_to(to);
    const u32 steps = u32(len / 0.5f) + 1;
    for (const SAnomalyInfo& it : m_storage)
    {
        if (it.time_registered == 0 || it.ignored || (it.held && (!lifted_too || it.follow)))
            continue;
        CCustomZone* zone = smart_cast<CCustomZone*>(Level().Objects.net_Find(it.id));
        if (!zone || zone->getDestroy())
            continue;
        // at the very edge of a lifted one the start itself touches it: a way that leads off from its middle is a way out
        Fvector centre;
        zone->Center(centre);
        bool leaving = it.held && len > EPS_L && (to.x - from.x) * (from.x - centre.x) + (to.z - from.z) * (from.z - centre.z) > 0.f;
        for (u32 i = 0; i <= steps; ++i)
        {
            Fsphere sphere;
            sphere.P.lerp(from, to, float(i) / float(steps));
            sphere.P.y += 0.5f;
            sphere.R = radius;
            if (!zone->inside(sphere))
                leaving = false;
            else if (!leaving || len * float(i) / float(steps) > 1.f)
                return false;
        }
    }
    return true;
}

bool CAnomalyDetector::nlc_closed_by_anomalies_only(const Fvector& position, bool springs) const
{
    xr_string names;
    for (const SAnomalyInfo& it : m_storage)
    {
        if (it.time_registered == 0 || it.ignored || it.held || (springs && !it.spring()))
            continue;
        const CObject* zone = Level().Objects.net_Find(it.id);
        if (!zone)
            continue;
        if (!names.empty())
            names += ",";
        names += zone->cName().c_str();
    }
    if (names.empty() || names.size() >= sizeof(string4096))
        return false;
    Fsphere sphere;
    sphere.set(position, EPS_L);
    return Level().space_restriction_manager().nlc_accessible_without(m_object->ID(), sphere, names.c_str());
}

bool CAnomalyDetector::nlc_spring_risk(const Fvector& target)
{
    if (m_nlc_risk <= 0.f || m_nlc_suspended || !nlc_closed_by_anomalies_only(target, true))
        return false;
    if (time() < m_nlc_risk_until && !m_nlc_risk_yes)
        return false;

    const Fvector from = m_object->Position();
    bool caught = false;
    for (const SAnomalyInfo& it : m_storage)
    {
        if (it.time_registered == 0 || it.ignored || it.held)
            continue;
        CCustomZone* zone = smart_cast<CCustomZone*>(Level().Objects.net_Find(it.id));
        if (!zone || zone->getDestroy())
            continue;
        if (it.spring())
        {
            Fvector centre;
            zone->Center(centre);
            caught |= centre.distance_to_xz(target) < zone->Radius() + 2.f &&
                std::any_of(m_nlc_caught.begin(), m_nlc_caught.end(), [&it](const SNlcCaught& c) { return c.zone == it.id && c.times > 0; });
            continue;
        }
        // no leap through anything worse
        const u32 steps = u32(from.distance_to(target) / 0.5f) + 1;
        for (u32 i = 0; i <= steps; ++i)
        {
            Fsphere sphere;
            sphere.P.lerp(from, target, float(i) / float(steps));
            sphere.R = 0.6f;
            if (zone->inside(sphere))
                return false;
        }
    }
    if (time() < m_nlc_risk_until)
        return m_nlc_risk_yes;
    const float chance = m_nlc_risk * (caught ? 0.5f : 1.f);
    m_nlc_risk_yes = ::Random.randF() < chance;
    m_nlc_risk_until = time() + (m_nlc_risk_yes ? 3000 : 10000);
    nlc_zone_msg("~ [springboard] [%s] %s a leap past a Springboard ( %.0f %% )", m_object->cName().c_str(), m_nlc_risk_yes ? "risks" : "does not risk", chance * 100.f);
    return m_nlc_risk_yes;
}
