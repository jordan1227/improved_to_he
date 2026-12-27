#pragma once
// NLC: what Kisel and the fruit punch do to whoever is in them ( docs/ANOMALY_VISUALS_DESIGN.md 5.11b ).
// Every value is a line of config\misc\nlc_acids.ltx and explained there; a zone names its section in the key nlc_acid

class CInifile;

struct SNlcAcid
{
    Fvector speed{1.f, 1.f, 1.f}; // share of the speed left: at the edge, in the middle, with a full film ( also outside )
    float fill{}; // s to a full film, 0 = at once
    float stick{}; // s a full one stays outside, 0 = gone at once
    float burn{}; // share of the health per s, before the suit
    float wound{}; // the same for wounds
    float wound_from{}; // no wounds below this film
    float suit{}; // power per s that wears the suit, x its own chemical_burn_immunity
    Fvector2 outside{}; // share of the burn and the wear, share of the wounds
    float sprint{2.f}; // no sprint above this film
    float splash{}; // s of a full burn a landing costs
    bool mobs{true}; // mutants carry the slowness out
    float look{}; // how much film shows on whoever comes out of it: creatures, his own legs
    float mobs_bite{1.f}; // a mutant gets this share of a normal bite
    // an explosion in it
    float blast_reach{}; // m, 0 = it does not splash
    float blast_burn{}, blast_wound{}; // the player, before the suit
    float blast_mobs{}; // share of the health a mutant loses
    float blast_people{}; // stalkers: so many normal bites
    float blast_empty{}; // s the bath is harmless afterwards

    void load(CInifile& ini, LPCSTR section);
};

const SNlcAcid* nlc_acid(LPCSTR section); // stays valid; null = there is no such section
int nlc_acids_reload(); // from the file; how many, all zones on the level follow at once
void nlc_acid_blast(const Fvector& at, CObject* who); // something of his exploded there
class CEntityAlive;
void nlc_print_step(CEntityAlive* who, const Fvector& foot, bool left_foot, float film); // it sets a foot down with so much film on it ( 5.36 )
bool nlc_acid_blast_test(); // as if it had in the middle of the nearest bath
