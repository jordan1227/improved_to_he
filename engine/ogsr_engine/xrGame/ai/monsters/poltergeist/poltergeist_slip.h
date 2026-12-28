#pragma once
// NLC: a hidden electric poltergeist gets out of the way ( docs/POLTERGEIST_DESIGN.md 11.17 c ): a jerk to the side when he keeps his aim on its core and
// shoots, a hop away from him when he comes near. One mover with one pause for both, so one never follows directly on the other. Its stones come late: for a
// moment the core is beside them. Under fire it also jerks while it throws or lifts, never with its stones closed for a zap ( 11.21 ). Keys nlc_juke*, nlc_hop*, nlc_slip_late in m_poltergeist.ltx. Nothing of it is saved: a load ends it.

class CPoltergeist;

class CPolterSlip
{
    struct SParams
    {
        bool juke{}, hop{}, acts{}, hit{}; // acts: also while it throws; hit: a hit on its core is reason enough
        float after_zap{}; // s after a zap at someone who had hidden, 0: not
        float aim{}, fired{}, near_{}, far_{}; // s his aim was on it, s since his last shot, m his line passes the core, m
        float way{}, time{}, twice{}, twice_after{}; // m, s, chance, s
        Fvector2 pause{};
        float hop_from{}, hop_time{}, hop_up{}, hop_chance{}, hop_pause{}, hop_mine{}; // m, s, m, chances, s
        Fvector2 hop_way{};
        float room{}; // m, the core and its nearest stones do not go into a wall
        float late{}, guard{}; // s its stones come later, s they do not watch his aim
    } m_p;

    CPoltergeist* m_object;
    CRandom m_rnd;
    struct SWay // the last two: the stones may still be on the first one
    {
        Fvector from{}, to{}; // on the ground
        float at{-100.f}, len{1.f}, up{};
        bool hop{};
    } m_way[2];
    bool m_on{};
    float m_next{}, m_aimed{}, m_twice_at{};
    float m_side{};
    bool m_said{}; // that there is no room
    bool m_force_juke{}, m_force_hop{};
    float m_force_until{}, m_next_hop{};
    float m_hit_at{-100.f}, m_ask_at{}; // its core was hit; it shall jerk then, whatever the pause says. 0: not

    float share(const SWay& W, float t) const; // of its way, t s after it began
    bool room(const Fvector& dir, float way, Fvector& to) const;
    void start(const Fvector& to, float len, float up, bool hop, float now);
    bool juke(float now, bool again);
    bool hop(float now);

public:
    explicit CPolterSlip(CPoltergeist* object) : m_object(object) {}

    void load(LPCSTR section);
    void reinit();
    void update(float now, bool free, bool light); // shedule_Update. free: nothing else goes on. light: it may jerk, though not hop
    bool acts() const { return m_p.acts; }
    void core_hit(float now) { m_hit_at = now; }
    void ask(float at) { m_ask_at = at; }
    float after_zap() const { return m_p.after_zap; }
    void frame(float now, float dt);

    bool carries(Fvector& at) const; // where it is, on the ground
    bool on() const; // it or its stones are still on the way
    Fvector lag(float now) const; // so much its stones are behind
    float since() const; // s since the last one began
    bool hopped() const { return m_way[0].hop; }
    Fvector was(float ago) const; // of the way it came, on the ground
    bool guard_waits() const { return since() < m_p.guard; }
    void command(LPCSTR what, int n);
};
