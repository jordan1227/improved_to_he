#pragma once
// NLC: how a Whirligig draws in ( docs/ANOMALY_VISUALS_DESIGN.md 5.16, 5.18 ): in surges, and from beyond its edge.
// Every value is a line of config\misc\nlc_whirl.ltx and explained there; a zone names its section in the key nlc_whirl

class CInifile;

struct SNlcWhirl
{
    float core{}; // m/s in the middle
    float edge{0.4f}; // share of it at the edge
    float grow{1.f}; // inside the edge the pull is so many times as strong when it bursts, most of that late
    float reach{1.f}; // x radius, 1 = nothing beyond the edge
    float out{}; // share of core right outside the edge, 0 at the reach
    float out_player{}; // share of that for the player
    Fvector2 surge{1.f, 0.f}; // s of full pull, s of slack; no slack = it draws evenly
    float slack{1.f}; // share of the pull left in the slack
    float ease{0.15f}; // s from one to the other
    float stamina{1.f}; // x the price of every step during a surge
    float air{}; // how much of it the player feels in a jump
    float heavy{1.f}, giant{1.f}; // share chimera and boar, pseudogiant feel
    Fvector mutants{}; // core, edge, grow for them
    // it lifts the player and mutants and carries them round ( 5.26 - 5.28 )
    float lift{}; // m, 0 = never
    float lift_from{3.f}, lift_in{0.6f}, lift_time{0.8f}; // s after it was set off; within so many radii; s until he is up there
    float lift_from_mutants{3.f}; // s; who is lifted and who not: key nlc_whirl_lift of the creature
    float turn{2.f}; // s for one round
    float hold{0.2f}; // radii from the middle, where he hangs when he does nothing
    // his struggle fills a bar, 0 .. 1. How far from the middle he circles shows it: hold .. 1 radius
    float need{3.f}, sag{}; // s with all his might for the whole bar; of it lost per s without
    float keys{0.5f}, mouse{600.f}; // share of his might the movement keys give; degrees/s the mouse turns the view for the rest
    float tugs{4.f}, holds{0.25f}; // so many times a second another key than the last one for all of that share; share of it for merely holding one
    float breath{}; // stamina per s of it
    float enough{0.2f}; // of the bar: with less the burst has him for good
    bool deadly{}; // then he dies, whatever he wears
    bool breaks{}; // the whole bar: it lets go of him before the burst
    Fvector burst{1.f, 1.f, 1.f}; // damage, x the power of the burst: with less than enough; just enough .. the whole bar
    float burst_mutants{1.f}; // share of its health a mutant loses that is still alive up there, 1 = it dies
    float loose{}; // damage when he breaks loose, x the power
    float look{1.f}; // the mouse turns the view so many times slower at the burst, little by little from 1
    float lean{}, drag{}; // degrees; share of the turning the view follows
    Fvector2 shake{}; // degrees the view trembles by, just lifted .. at the burst
    float hurl{}; // m/s along the circle at the burst
    float land{}, land_free{}; // damage of the landing, x the power of the burst: hurled off, broken free
    float rest{14.f}; // degrees the grass leans by at most while it is at rest
    float ruby{1.f}; // share left with a Springboard artifact on the belt that wards it off

    void load(CInifile& ini, LPCSTR section);
    float surge_at(float t) const; // t s after it was set off: 0 slack .. 1 full
    float pull(float x, float s, float fuse, bool player) const; // m/s, x radii from the middle; fuse: 0 just set off .. 1 it bursts
    float look_at(float fuse) const { return 1.f + (look - 1.f) * fuse * _sqrt(fuse); }
    float held() const; // radii: within them a sprint does not beat a surge, 0 = nowhere
};

const SNlcWhirl* nlc_whirl(LPCSTR section); // stays valid; null = there is no such section
int nlc_whirls_reload(); // from the file; how many, all zones on the level follow at once
