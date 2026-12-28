#pragma once
// NLC: what a poltergeist does and when ( docs/POLTERGEIST_DESIGN.md 2, 2c ). One brain per poltergeist, one budget of attacks for all that fight the
// player. It belongs to the monster, not to a state: a restart of the state machine changes nothing here. Keys nlc_ai_* in m_poltergeist.ltx.
// The attacks themselves: poltergeist_strike.cpp ( zap ), poltergeist_telekinesis.cpp ( throw ), poltergeist_flame_thrower.cpp.

class CPoltergeist;
class CActor;
struct SHit;

class CPolterBrain
{
public:
    enum EAct : u8
    {
        eZap, // small ones first
        eMine,
        eBall, // of the hidden fire one
        eThrow, // big from here on
        eShield,
        eSurge,
        eDash, // the hidden fire one itself; takes the place of a surge
        eBlow, // the burning body, right before him
        eActs,
        eNone = eActs
    };
    enum EMode : u8
    {
        eCalm,
        eFight,
        eSearch, // it does not feel him any more
        eCover, // shot from outside of its ground
        eHome // the fight is over
    };
    static bool big(EAct a) { return a >= eThrow; }
    static LPCSTR name(EAct a);

    struct SParams
    {
        bool use[eActs]{};
        float cost[eActs]{}, cost_bare{}; // the last one: a surge out of its hands
        float points{}, start{}, refill{}, gap{};
        Fvector2 group{}; // two of them, three or more
        Fvector2 dist{}, stay{}, cover{}, noise{}, ground{}; // m, s, m, s, m outdoors and indoors
        float lose{}; // s without feeling or seeing him in a fight: it knows only where he was. 0: never
        float near_{}, memory{}, peace{}, give_up{}, repeat_k{}, pass{}, hit_rest{}, cover_time{}, calm{};
        float grenade{}, grenade_see{};
        float margin{}, away{}, height_k{}, noise_dist{};
        u8 exposures{};
        float rest{}; // s after it has hidden: nothing but moving
        float weak{}; // below this share of its stones it stays far away ...
        Fvector2 weak_dist{}; // ... m
        float flank{}; // s without a line to him: from another side, at least ...
        float flank_angle{}; // ... rad away. 0 s: never
        Fvector2 flank_dist{}; // m
        bool bare_hunts{}, bare_hides{}; // fire, exposed for good: after him wherever he goes; for a time and he is outside: out of his sight
        float sense{}; // how clearly the player feels that it senses him, 0 = not at all
    };

private:
    enum EPick : u8
    {
        eRing, // near him, with a free line
        eHidden, // out of his sight
        eAway // from a grenade
    };

    CPoltergeist* m_object;
    SParams m_p;
    bool m_fire{};

    EMode m_mode{eCalm};
    float m_felt{}, m_cover_until{}, m_calm_at{}, m_hit_at{};
    Fvector m_him{}; // where he is, or where it felt him last
    bool m_feels{}, m_lost{}; // m_lost: in a fight, but he sneaked away out of its sight
    float m_had_him{}; // when it felt or saw him last
    float m_him_h{1.2f}; // how high his chest was there: behind low cover it must not look over it

    bool m_line{}; // from here to him
    float m_line_at{}, m_next_line{}; // last there, next look
    float m_seen_at{}, m_no_flank{}; // really there last; no place on another side until then

    Fvector m_ground{}; // its territory, if the level gave it no home. No radius: none yet
    float m_ground_r{}, m_out_since{-1.f};

    Fvector m_go{};
    u32 m_go_node{u32(-1)}, m_failed{}; // searches without a place in a row
    bool m_going{}, m_hit_here{};
    bool m_backs{}; // away from him with the shield before it, slowly
    bool m_hides{}; // on its way out of his sight
    float m_go_until{}, m_stay_until{}, m_next_pick{}, m_still_until{}, m_far_since{-1.f};
    Fvector m_bad{}, m_bomb{}; // hit there or found no way; a grenade
    float m_bad_until{};

    EAct m_want{eNone}, m_last{eNone};
    float m_want_until{};
    EAct m_wait{eNone}; // its shield or surge: it could do it now, the others leave it the points and the place
    float m_wait_at{};

    float m_rest_until{};
    float m_forced_until{}; // console: what it was told to do is not taken back
    float m_next_grenade{}, m_flee_until{}, m_next_noise{};
    xr_vector<u16> m_grenades; // it has made up its mind about these

    float m_bare_until{}; // 0: hidden
    u8 m_exposed{}; // how often, only those that count
    bool m_counted{}; // this one does
    float m_bare_since{}, m_fades{}; // m_fades: it is hiding, the body is still there and can be hurt. 0: not
    float m_loaded_bare{};
    EMode m_loaded{eCalm}; // it was fighting when it was saved
    u64 m_loaded_time{}; // of the game, then
    float m_loaded_felt{}, m_peace_until{}; // s since it felt him; no attack until then

    void mode(EMode m, float now, LPCSTR why);
    void end(float now, LPCSTR why);
    void ground_here();
    float outside(const Fvector& p) const; // m beyond its territory, below 0: inside
    Fvector feet() const;
    bool weak() const; // few stones left
    bool pick(EPick what, float now, LPCSTR why, bool flank = false);
    bool hunts() const { return m_fire && m_p.bare_hunts && bare_for_good(); } // no ground holds it any more
    void look(float now);
    void moves(float now);
    void moves_bare(float now);
    void back_off(float now);
    void grenades(float now);
    void noises(float now, float dist);
    void wants(float now);
    void waits(float now);
    static const CPolterBrain* first_waiting();

public:
    explicit CPolterBrain(CPoltergeist* object);
    ~CPolterBrain();

    void load(LPCSTR section, bool fire);
    void reinit();
    void on_spawn();
    void on_destroy(); // and death
    void update(); // shedule_Update, before the states
    void on_hit(const SHit& H);

    void save(NET_Packet& P) const;
    void load(IReader& P);

    const SParams& params() const { return m_p; }
    CPoltergeist* object() const { return m_object; }
    EMode mode() const { return m_mode; }
    bool busy() const { return m_mode != eCalm || bare(); }
    bool fighting() const { return m_mode == eFight || m_mode == eSearch || m_mode == eCover; }
    bool fire() const { return m_fire; }
    float senses() const; // how much it feels him, 1 = noticed
    bool knows() const { return m_mode == eFight && !m_lost; } // where he is, also when he stands still for a while
    bool line() const { return m_line; }
    Fvector aim() const; // the middle of him, or of where it felt him last
    const Fvector& him() const { return m_him; }
    void far_over() { m_far_since = -1.f; } // it dashes: the next wait is a new one
    Fvector core() const; // its middle: where it hovers, on foot 1 m up
    bool he_is_inside() const { return outside(m_him) <= 0.f; }
    bool inside(const Fvector& p) const { return outside(p) <= 0.f; } // of its territory
    bool acting() const; // an attack of its own is on the way
    float calm_for() const; // s since the last fight

    // attacks. may: it has chosen this one, a place is free and the points are there. take pays, done gives the place back
    bool can_attack() const;
    bool rests() const; // it has only just hidden, or was loaded
    bool peace() const;
    bool may(EAct a) const;
    bool can_pay(EAct a) const; // beside what it has chosen: a place is free, the points are there
    bool ready_bare(EAct a) const; // the same for the burning body
    bool allowed(EAct a) const; // not switched off
    void take(EAct a, LPCSTR how);
    void done(EAct a);
    void still(float s); // it stands for that long
    void force(EAct a); // console

    // electric ( poltergeist_shell.cpp )
    void behind_shield(); // it stands: out of his sight, or back
    bool backs_off() const { return m_backs && m_going; }
    bool retreats() const { return m_going && (m_backs || m_hides) && fighting(); }
    float fly_k() const; // x its speed
    bool cornered() const { return bare() && m_failed > 1; } // twice it has found no place out of his sight

    bool move_to(Fvector& p, u32& node) const; // for the state. false: it stays here

    // exposed ( section 2 ). counts: one of its exposures; the last one ends with its death
    void exposed(LPCSTR why, float seconds, bool counts);
    void hidden_again(LPCSTR why); // begins to: the body goes first
    void hide_now();
    void hold(float s); // fire on its body: so much longer in the open
    void dies(float s); // its last seconds: it hides no more
    bool bare() const { return m_bare_until > 0.f; }
    float bare_left() const; // s
    float bare_for() const; // s
    bool fading() const { return m_fades > 0.f; }
    void stop_going() { m_going = false; }
    bool bare_for_good() const { return bare() && m_exposed >= m_p.exposures; }
    u8 exposures() const { return m_exposed; }

    void command(LPCSTR what, int n);
};

namespace nlc_polter
{
// the budget. Times are Device.fTimeGlobal
void budget_frame(); // once a frame
void budget_clear();
const xr_vector<CPolterBrain*>& brains(); // all that live
bool lands_free(float at, float gap); // no other hit within gap of it
void lands(float at);
void lands_not(float at); // it did not come to it

Fvector chest(CActor* A);
// Walls, doors and other big things stop it; leaves, wire, bodies, small things and what it holds itself do not
bool free_line(CPoltergeist* object, const Fvector& from, const Fvector& to);
bool log_on(); // key nlc_ai_log of [m_poltergeist_e]
void ai_command(LPCSTR args); // console: nlc_polter_ai
} // namespace nlc_polter

#define POLTER_LOG(object, format, ...) \
    do \
    { \
        if (nlc_polter::log_on()) \
            Msg("~ [polter] %s: " format, (object)->cName().c_str(), ##__VA_ARGS__); \
    } while (0)
