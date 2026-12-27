#pragma once
#include "..\xr_3da\feel_touch.h"
#include "../../customzone.h"

class CCustomMonster;

class CAnomalyDetector : public Feel::Touch
{
    CCustomMonster* m_object;

public:
    float m_radius;
    u32 m_time_to_rememeber;
    float m_detect_probability;
    float m_nlc_attention{1.f}; // NLC: key nlc_anomaly_attention, 0 .. 1: how much of a hard to notice zone ( monster_detect_attention ) it notices

    float m_nlc_memory{1.f}; // key nlc_memory_k: so much longer it remembers a Springboard
    bool m_nlc_never_learns{}; // key nlc_never_learns_springs: neither notices nor remembers one

    bool m_active;
    bool m_forced;

private:
    xr_vector<CLASS_ID> m_ignore_clsids;
    struct SAnomalyInfo
    {
        u16 id;
        bool ignored;
        u32 time_registered;
        bool held{}; // NLC: noticed, but its restriction is lifted (a committed lunge) until the monster is outside it
        bool follow{}; // NLC flytrap: held because the enemy is inside it (zone key monster_follow_enemy)
        // NLC ( docs/ANOMALY_VISUALS_DESIGN.md 5.10b ): ms it remembers this one, however near it stays in a fight; 0 = m_time_to_rememeber
        // after the last contact. Only for zones with monster_detect_attention ( the Springboard ), there never 0
        u32 life{};
        bool fresh{}; // held since it was caught: the time counts from the moment it is out
        bool seen{}; // it noticed ( or overlooked ) this one by itself, nobody taught it
        bool statue{}; // 5.12k: it avoids this one only because of the statues in it
        u32 statues{}; // so many of them it has looked at
        bool acid{}; // 5.11c: Kisel. As with a Springboard its time runs out, but nobody leaps over it for that
        bool spring() const { return life && !acid; }
        bool leaving{}; // the last statue is gone: its time runs out although the zone is near, in peace too
    };
    static constexpr u32 NLC_WHOLE_FIGHT = u32(-1); // SAnomalyInfo::life

    bool nlc_expired(const SAnomalyInfo& info) const;
    u32 nlc_left(const SAnomalyInfo& info) const; // ms

    using ANOMALY_INFO_VEC = xr_vector<SAnomalyInfo>;
    using ANOMALY_INFO_VEC_IT = ANOMALY_INFO_VEC::iterator;
    ANOMALY_INFO_VEC m_storage;

    bool patrol_survives(CCustomZone* zone) const;
    bool nlc_statue_look(SAnomalyInfo& it, CCustomZone* zone); // true = the statues decide about this one

public:
    CAnomalyDetector(CCustomMonster* monster);
    virtual ~CAnomalyDetector();

    void load(LPCSTR section);
    void reinit();

    void update_schedule();
    void on_contact(CObject*);
    virtual BOOL feel_touch_contact(CObject*);

    void activate(bool = false);
    void deactivate(bool = false);
    void remove_all_restrictions();
    void remove_restriction(u16);

    // NLC polish pass 9: a committed lunge / pounce ignores the noticed anomalies; each restriction comes back once
    // the monster is outside that anomaly (it could not path out of a restriction it stands in)
    void nlc_suspend(bool springs_only = false);
    void nlc_resume() { m_nlc_suspended = false; }
    bool nlc_suspended() const { return m_nlc_suspended; }
    u32 nlc_avoided() const;
    // no avoided anomaly volume within radius of the segment; lifted_too: nor one whose restriction is lifted (a committed leap, or it
    // still stands within 1 m of that anomaly)
    bool nlc_segment_clear(const Fvector& from, const Fvector& to, bool lifted_too = false, float radius = 0.4f) const;
    bool nlc_closed_by_anomalies_only(const Fvector& position, bool springs = false) const; // a closed position no other restrictor closes; springs: only Springboards
    // it risks a leap at somebody who stands in or behind a Springboard ( docs/ANOMALY_VISUALS_DESIGN.md 5.21 H ): a yes holds for 3 s, a no for 10 s
    bool nlc_spring_risk(const Fvector& target);
    bool nlc_takes_risks() const { return m_nlc_risk > 0.f; }
    // NLC flytrap: the zone becomes known and avoided, whatever the detection roll said; false = it cannot. mate = it only saw it happen
    bool nlc_learn(CCustomZone* zone, bool mate = false);
    void nlc_lift(); // it is thrown onto closed ground: each avoided one is let go of until it stands outside it, as after a lunge
    u32 nlc_forget_springs(); // for tests; returns how many it knew

private:
    bool m_nlc_suspended{};
    bool m_nlc_springs_only{}; // of m_nlc_suspended: everything else is avoided as ever
    bool m_nlc_rolled{}; // zones noticed during a roll or a charge wait to be handled
    float m_nlc_risk{}; // key nlc_spring_risk: 0 .. 1, half of it while it remembers being caught there
    u32 m_nlc_risk_until{};
    bool m_nlc_risk_yes{};

    struct SNlcCaught
    {
        u16 zone;
        u32 times;
        u32 at;
    };
    xr_vector<SNlcCaught> m_nlc_caught; // by which Springboard, how often in this fight
    xr_vector<SNlcCaught> m_nlc_pack; // the same for its pack: how often it was seen to catch one of them ( the same one twice counts twice ), itself too
    bool m_nlc_fight{}; // an enemy within the last 30 s
    u32 m_nlc_fight_at{};
    bool m_nlc_fight_new{}; // it has just begun
    void nlc_fight_forget();
    float nlc_fight_chance(const CCustomZone* zone) const; // to notice it in a fight; below 0 = as in peace
    float m_nlc_fight_attention{1.f}; // key nlc_fight_attention: its nlc_anomaly_attention while it fights ( without the key the same )
    float m_nlc_fight_notice{-1.f}; // key nlc_fight_notice: that chance for every kind that has no key of its own, below 0 = the zone says it
    void nlc_fight_update(bool enemy);
    u32 nlc_memory(const CCustomZone* zone, u32 caught, bool mate) const; // ms
};
