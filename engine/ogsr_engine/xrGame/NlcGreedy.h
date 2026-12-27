#pragma once
// NLC: how the Greedy grabs, drags and eats ( docs/ANOMALY_VISUALS_DESIGN.md 5.22, build 2 ). The arms themselves are CNlcTendrils; what a meal is worth,
// the sleep and the debt are binders\bind_greedy.script

class CCustomZone;
class CActor;
class CNlcTendrils;

enum ENlcGreedySound : int
{
    eGreedyRest, eGreedyHold, eGreedySuck, // loops
    eGreedyNotice, eGreedyGrab, eGreedyHeave, eGreedyCut, eGreedyGulp, eGreedySpit, eGreedyFull, eGreedySnatch,
    eGreedySounds
};

class CNlcGreedy
{
public:
    CNlcGreedy(CCustomZone& zone, CNlcTendrils& tendrils);
    ~CNlcGreedy();
    void update(float dt, bool awake); // before CNlcTendrils::update

    int grip() const { return m_middle > 0.f ? 3 : m_held ? 2 : m_seen > 0.f ? 1 : 0; } // 0 nobody, 1 has noticed him, 2 holds him, 3 he is in the middle
    float middle() const { return m_middle; } // s in the middle
    bool offer(u16 id, bool whole, bool keep); // a thing lies there; whole: all arms go for it; keep: it is not swallowed. false = not now
    u16 eaten(); // the next thing that has arrived, u16(-1) = none
    float meal(); // the next body it has eaten: share of a full meal, 0 = none
    bool strike(const Fvector& pos, const Fvector& dir, const xr_vector<Fvector>& way, float range, float power);
    bool has(u16 id) const; // it has this mutant or body
    bool say(LPCSTR what); // a sound of [greedy_sounds] at the hole, false = there is none of that name

private:
    struct SHold
    {
        int chain;
        int leg; // 0 left, 1 right
        bool on;
    };
    struct SFood
    {
        u16 id;
        bool whole, keep;
        float t, sink; // s since it was offered; s since it went down, < 0 = not yet
        int chains[3];
        float wait; // s until it sends another strand for a cut one
        float near_{flt_max}, stuck{}; // the nearest it has been; s since it last came nearer
        bool passes{}, passed{}; // it goes through the living meanwhile; it did so before
        float slide{-1.f}; // s since it goes through everything, < 0 = not: it could not get on
    };
    struct SLimbs // strands that hold a creature by its legs
    {
        int chains[3]{-1, -1, -1}, limbs[3]{-1, -1, -1};
        float wait{};
    };
    struct SMob // a living mutant
    {
        u16 id;
        SLimbs by;
        float t{}, held{}, hold{}, beat{}, loose{};
        bool on{}, lost{}; // lost: it will not get away
        float health{}, near_{flt_max}, stuck{}; // when it was caught; the nearest it has been, s since it last came nearer
    };
    struct SBolt // snatched out of the air
    {
        u16 id;
        int chain, stage; // 0 the strand reaches for it, 1 has it, 2 it lies in the mouth
        float t;
    };
    struct SBody // a dead one
    {
        u16 id{u16(-1)};
        SLimbs by;
        bool small_{}, spilled{};
        float size{1.f}, t{}, near_{flt_max}, stuck{}, sink{-1.f}, eats{-1.f}, still{}, lost{};
    };
    struct SSpared
    {
        u16 id;
        u32 until;
        LPCSTR why;
        bool lived;
    };
    int hold_limbs(SLimbs& L, CObject* O, int want, float t); // how many strands lie round it
    void free_limbs(SLimbs& L);
    void bulge_limbs(const SLimbs& L);
    bool in_reach(const CObject* O, float slack) const;
    bool spared(const CObject* O) const;
    void spare(CObject* O, LPCSTR why, u32 ms);
    void mobs(float dt, bool awake);
    void mobs_look();
    void tear_loose(SMob& B, class CBaseMonster* M);
    void catch_it(SMob& B, class CBaseMonster* M); // for how long, and whether it gets away
    void nip(class CBaseMonster* M);
    void bolts(float dt, bool awake);
    bool takes_food() const;
    void body(float dt, bool awake);
    void body_look();
    void body_end(LPCSTR why); // it leaves it, or what is left of it goes
    void body_done(class CCustomMonster* O);
    void let_go(LPCSTR why);
    void drop_food(SFood& F, bool leaves); // leaves: it stays in the world
    void player(float dt, bool awake);
    void food(float dt, bool awake);
    void say(ENlcGreedySound s, const Fvector& at, float loud = 1.f); // one of its files, never the same twice in a row
    void loop(ENlcGreedySound s, const Fvector& at, float want, float dt, float in, float out); // want: how loud, it gets there in so many s
    void sounds(float dt, bool awake);
    void sounds_load();
    void notice_sound(bool him);

    CCustomZone& m_zone;
    CNlcTendrils& m_t;
    u32 m_made{};
    bool m_held{};
    float m_seen{}, m_middle{}, m_next{}, m_beat{}, m_look{}, m_dragged{};
    bool m_clear{};
    int m_squeezed{}, m_cuts{};
    float m_near{}, m_stuck{}; // the nearest he has been to the middle; s since he last came nearer
    float m_missing{}; // s until all cut strands are there again
    float m_rest{}; // s until it reaches for him again: he has just cut the last strand that held him or was on its way
    xr_vector<SHold> m_arms;
    xr_vector<SFood> m_food;
    xr_vector<u16> m_eaten;
    float m_pause{}; // s without a squeeze after it has swallowed something
    xr_vector<SMob> m_mobs;
    SBody m_body;
    u16 m_prey{u16(-1)}; // it died in its grip
    float m_prey_left{}; // s it waits for that body
    xr_vector<SBolt> m_bolts;
    float m_bolt_look{};
    xr_vector<SSpared> m_spared;
    xr_vector<float> m_meals;
    float m_mob_look{}, m_body_look{};
    xr_vector<ref_sound> m_snd[eGreedySounds];
    int m_snd_last[eGreedySounds]{};
    float m_loop[3]{}; // how loud the loops are now
    float m_near_k{}; // how near to the middle it has him, 0 .. 1
    float m_noticed[2]{}; // s until its rustle may be heard again: for a mutant, for the player
    Fvector m_suck_at{};
    u32 m_snd_made{};
};

void nlc_greedy_sounds_reload(CInifile& ini); // [greedy_sounds] again, live

// the player's knife: way = where the blade goes through, power: what it cuts of a strand's cfg.tough. true = it has met one
bool nlc_greedy_strike(const Fvector& pos, const Fvector& dir, const xr_vector<Fvector>& way, float range, float power);
extern bool g_nlc_greedy_calm; // testing: they grab nobody
