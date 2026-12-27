#pragma once
// NLC: the tendrils of the Greedy ( docs/ANOMALY_VISUALS_DESIGN.md 5.22 ): each is a chain with weight and lag that creeps over the ground, up walls and
// over steps. The key nlc_tendrils of a zone names a section of misc\nlc_greedy.ltx

struct SNlcTendrilCfg
{
    int count{10}; // tendrils
    float length{1.35f}; // of one at rest, m
    float hole{0.125f}; // radius of the hole, m
    float thick{0.015f}; // radius at the root, m
    float dead{0.8f}; // dead ground, m
    float full{8.f}, gone{14.f}; // seen wholly within, not at all beyond, m
    float glass{1.f}; // 1 = glassy as made, 0 = solid all along
    float speed{1.f}; // of its creeping
    float restless{1.f}; // how far they wind
    int rest{2}; // key still: 0 = false, they creep about; 1 = true, at rest each keeps the one shape that cuts through nothing; 2 = hybrid, each
                 // moves as far as it can without cutting through anything
    Fvector dark{0.006f, 0.005f, 0.005f}, light{0.054f, 0.045f, 0.041f}; // of the fibres
    float gloss{}; // 0 matt .. 1 wet
    float glow{0.22f}; // of a strand that holds something, in its cracks; 0 = none
    Fvector glow_color{1.f, 0.26f, 0.04f};
    // the grab ( NlcGreedy.cpp )
    int arms{}; // most strands on the player, 0 = it grabs nobody
    float reach{4.f}; // m from the middle
    float notice{0.5f}; // s from noticing him to the first arm
    float drag{1.f}; // m/s, the middle of a heave and the slack after it, with all strands
    float weight{40.f}; // kg carried it is meant for; more pulls harder
    float squeeze{0.025f}; // strike damage of a heave with all strands, before the suit
    float mouse{2.f}; // the view turns so many times slower with all strands
    float regrow{4.f}; // s a cut strand is missing; one after the other
    float pause{1.f}; // s from cutting its last strand until it has him again, about
    float numb{5.f}; // s without sprint after it let go
    float choose{6.f}; // s in the middle until it takes by itself ( bind_greedy.script ) and squeezes again
    float tough{1.f}; // a slash cuts 1 of it, a stab 2
    int mobs{1}; // so many mutants at once are held, 0 = none
    float bite{0.05f}; // share of its health a held mutant loses a second, never the last of it
    int odds{1}; // 1 weak, 2 average, 3 strong: which number of a creature's nlc_greedy_lost counts
    float lose{1.f}; // x that chance not to get away, 0 = all get away
    bool bolts{true}; // it snatches at bolts
    float pieces{180.f}; // s a piece that was cut off lies there
    bool bodies{true}; // it takes the dead
    float body_time{14.f}; // s one is used up in that is too large to be swallowed
    float meal{1.f}; // x the share of a full meal a body is ( nlc_greedy_meal of its section )
    u32 version{}; // changes when it is read again

    void load(CInifile& ini, LPCSTR section);
};
const SNlcTendrilCfg* nlc_tendril_cfg(LPCSTR section); // nullptr and one line in the log = there is no such section
int nlc_tendrils_reload(); // misc\nlc_greedy.ltx again, live: how many sections

class CNlcTendrils
{
public:
    CNlcTendrils(u16 id, const SNlcTendrilCfg& cfg) : m_id(id), m_cfg(cfg) {}
    ~CNlcTendrils();
    void update(float dt, const Fmatrix& ground, bool awake); // ground: j its normal, c the middle

    // arms: a tendril that leaves the ground and winds round something
    const SNlcTendrilCfg& cfg() const { return m_cfg; }
    bool moving() const { return m_moving; }
    float open() const { return m_open; }
    u32 made() const { return m_made; } // another number: they grew anew, no arm is left
    const Fvector& middle() const { return m_ground.c; }
    int pick(const Fvector& at) const; // the free one nearest to that side, -1 = none
    void alert(int i) { m_chains[i].alert = true; } // it turns solid: the warning
    void arm(int i, const Fvector& lo, const Fvector& hi, float coil, float quick = 1.f); // quick: so many times as fast
    // renewed every frame: winds from lo up to hi
    bool holds(int i) const { return m_chains[i].arm && m_chains[i].hold > 0.f; }
    void free(int i);
    void cut(int i, int node);
    void bulge(int i) { m_chains[i].bulge = 0.85f; } // a lump that runs to the hole
    void ring(float k) { m_ring_to = k; } // share of their length the others keep; renewed every frame
    void mouth(float k) { m_mouth_to = k; } // the hole so many times as wide; renewed every frame
    struct SHit
    {
        int i, node;
        float off;
    };
    // which arms a blade meets, the best first: what it is aimed at, and the way of the blade
    void strike(const Fvector& pos, const Fvector& dir, const xr_vector<Fvector>& sweep, float range, xr_vector<SHit>& hits) const;
    float wound(int i) const { return m_chains[i].wound; }
    void notch(int i, int node, float power); // cut into, not through
    void flinch() { m_flinch = 1.f; } // it has noticed someone: also those that lie still
    bool clear(const Fvector& to) const; // nothing of the level between the hole and there

private:
    static constexpr int DIRS = 64, STEPS = 24, NODES = 18, PATH = 36, GRASP = 9, TRIES = 8; // GRASP: from this node on an arm lies round its prey
    static constexpr float STEP = 0.14f;

    struct SPoint
    {
        Fvector p, n;
    };
    struct SDir // the way over the ground in one direction
    {
        SPoint at[STEPS];
        float reach; // m: it ends there ( an edge, a ceiling )
    };
    struct SChain
    {
        float th, var, q[6];
        Fvector p[NODES], v[NODES];
        SPoint on[NODES]; // the ground or wall that belongs to the node
        float x[NODES]{}, z[NODES]{}; // the same place on the ground laid out flat, see fold()
        float turn[PATH]{}; // how far it goes round something here, kept from frame to frame
        float air[NODES]; // 1: over the ground, 0: in the hole
        float L{}; // its length now, m

        bool arm{}, alert{};
        Fvector lo{}, hi{}; // what the arm winds round
        float coil{}; // radius there
        float quick{1.f};
        float far_{}; // m it has grown out
        float hold{}; // 0 reaching .. 1 lies round it
        float solid{}, fat{1.f}, bulge{-1.f}, shoots{1.f};
        float size{1.f}; // share of its length after a cut, grows again
        float hurry{}; // 1 .. 0: on its way back to its place

        struct SRest // cfg.rest: the one shape it has
        {
            Fvector p;
            SPoint on;
            float x, z, air;
        } rest[NODES];
        float phase[4]{}; // cfg.rest: where its waves are
        float sway{}; // FREE, or how far they go to and fro, rad; 0 = still
        float clock{};
        int level{}, sample{}; // loosen(): what is tried now
        float hot{}, wound{}; // it holds something; how far it is cut
        int cut_at{};
        int bad{};
        bool lies{}; // in that shape
        float twig[2]{1.f, 1.f}; // share of their length its side shoots have there
    };
    struct SShoot
    {
        static constexpr int PTS = 13;
        Fvector p[PTS];
        SPoint on[PTS];
        float r[PTS];
        int count;
    };
    static int shoots_of(int i) { return i % 2 ? 2 : 1; }
    void shoot(int i, int k, SShoot& B) const;
    struct SLoose // a piece that was cut off
    {
        static constexpr int N = 9;
        Fvector p[N], v[N];
        float r[N], seg, age, seed, hot;
        bool rests;
    };

    void begin(const Fmatrix& ground);
    void measure(int dir);
    SPoint fold(float x, float z) const; // m from the middle, as if the ground were flat
    void aim(SChain& C, float L, float R, Fvector* to);
    float radius(const SChain& C, float L, float u) const;
    void aim_arm(SChain& C, float R, Fvector* to);
    void aim_rest(SChain& C, float share, Fvector* to);
    bool settle(); // cfg.rest: looks for their shapes, one try a frame; true = done
    static constexpr float FREE = 9.f;
    void loosen(); // cfg.rest 2: how far each can move without cutting through anything, one sample a frame
    int mend(const SChain& C, Fvector* to) const; // lifts it over what it cuts through; how many places are left
    void step(SChain& C, const Fvector* to, float L, float dt);
    void fall(float dt);
    void show();

    const u16 m_id;
    const SNlcTendrilCfg& m_cfg;
    u32 m_version{};
    Fmatrix m_ground;
    int m_measured{-1}; // directions done, -1 = not begun
    bool m_moving{}; // the chains hold a shape
    float m_open{-1.f}; // 0 a scar .. 1 awake, -1 = not known yet
    float m_time{};
    float m_dt{};
    float m_ms{};
    u32 m_made{};
    u32 m_settled{}, m_try{};
    int m_loosened{};
    float m_flinch{};
    float m_ring{1.f}, m_ring_to{1.f}, m_mouth{1.f}, m_mouth_to{1.f};
    xr_vector<SLoose> m_loose;
    xr_vector<SDir> m_dirs;
    xr_vector<SChain> m_chains;
};
