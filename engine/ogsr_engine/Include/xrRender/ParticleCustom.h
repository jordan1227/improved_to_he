#pragma once

class IParticleCustom
{
public:
    virtual ~IParticleCustom() { ; }

    virtual void OnDeviceCreate() = 0;
    virtual void OnDeviceDestroy() = 0;

    virtual void UpdateParent(const Fmatrix& m, const Fvector& velocity, BOOL bXFORM) = 0;
    virtual void OnFrame(u32 dt) = 0;

    virtual void Play() = 0;
    virtual void Stop(BOOL bDefferedStop = TRUE) = 0;
    virtual BOOL IsPlaying() = 0;
    virtual BOOL IsDeferredStopped() = 0;

    virtual u32 ParticlesCount() = 0;

    // box (in the effect's own space, before the parent transform) of the particles that are visible: colour x alpha at least
    // min_visibility, grown by half their size; false when none are. 3D models in UI frame particle effects by it
    virtual bool GetVisibleBox(Fbox& box, float min_visibility) { return false; }

    // particles bounce off the level's static geometry (effects with collision): on by default. 3D models in UI turn it off: their effect
    // lives at the origin of its own small world, the level there is unrelated (and in the main menu there is none). A group passes it to its
    // effects, an effect to the child effects it starts
    virtual void SetWorldCollision(bool on) {}

    // NLC: multiplies every particle's colour and alpha while it plays (default 1, 1, 1, 1; render only). A group passes it to
    // its effects and their children. Effects with their own shader may read it as parameters (particles\nlc_shield)
    virtual void nlc_set_color(float r, float g, float b, float a) {}

    // NLC: speed of the group's effects ( 0 = they stand still, 1 = normal ); what a dying particle starts ( on_death_child ) keeps
    // real time. Only groups ( docs/ANOMALY_VISUALS_DESIGN.md 5.4b )
    virtual void nlc_set_time_k(float k) {}

    // NLC: from the next UpdateParent on the whole effect turns with the matrix, also what its author left upright. Only groups; the
    // children of particles keep their own way
    virtual void nlc_set_tilt(bool on) {}

    // NLC: throws the resting pieces of the group's litter effects ( [nlc_litter] of a .pe ) about height m up. The kick runs outwards from
    // the middle; each piece comes down at a place of its own within radius. all = those in the air too. spread = m/s aside
    virtual void nlc_kick(float height, float radius, float spread, bool all) {}

    // NLC: how much of the sky's light is missing where the lit effects are ( 0 = none, as outdoors .. 1 = a closed room ). Only groups; the
    // children of particles take it from their parent
    virtual void nlc_set_shade(float k) {}

    // NLC: draws the effect so many times larger, from the place it was put at ( UpdateParent ): positions and sizes, not its time ( docs/ANOMALY_VISUALS_DESIGN.md
    // 5.12e A ). A group passes it to its effects; the children of particles keep their size
    virtual void nlc_set_size(float k) {}

    // NLC: draws the effect so much flatter on the ground it was put on, 0 = everything lies there ( a sleeping Vortex, 5.29 ). Only groups
    virtual void nlc_set_tall(float k) {}

    // NLC: how far the gas may spread in eight directions ( the first along x, then towards z ), 1 / m, 0 = as far as it likes ( nlc_gas.ps ). Only groups
    virtual void nlc_set_reach(const float* out) {}

    // NLC: where something has touched the film ( nlc_film_wave.ps, docs/ANOMALY_VISUALS_DESIGN.md 5.20 C ); size: 1 = a thing falls in, less =
    // somebody wades. Only groups
    virtual void nlc_set_touch(const Fvector& at, float size) {}

    // NLC: what the zone tells the swarm effects ( [nlc_swarm] of a .pe, docs/ANOMALY_VISUALS_DESIGN.md 5.5f ) of the group, every update
    struct SNlcSwarmState
    {
        float time{}; // s, the swarm's own time: where its two middles are
        float pace{1.f}; // speed of the pieces in it
        float height{5.f}; // m of its middle above the ground
        float ceiling{1000.f}; // m above the ground
        float flat{1.f}; // 1 = round, less = pressed flat under a ceiling
        float tight{}; // 0 .. 1 = pulled together to a knot
        float fill{1.f}; // share of the pieces that may be in it
        float draw{}; // 0 .. 1 = leaves rise from the ground ( the zone draws in )
        float wide{}; // m, > 0: leaves come in over the ground from as far as that
        float surge{}; // 0 .. 1 = how hard it draws right now
        bool asleep{}; // the zone sleeps or wakes ( 5.29 ): what is not in the swarm lies on the ground
        bool rest{true}; // nothing is going on: pieces drop out now and then
        u32 tears{}; // + 1: a bunch is torn loose
        u32 bursts{}; // + 1: everything flies apart
    };
    virtual void nlc_swarm(const SNlcSwarmState& state) {}

    virtual float GetTimeLimit() = 0;
    virtual BOOL IsLooped() { return GetTimeLimit() < 0.f; }

    virtual const shared_str Name() = 0;
    virtual void SetHudMode(BOOL b) = 0;
    virtual BOOL GetHudMode() = 0;
};
