#pragma once
// NLC: what an electric poltergeist leaves on the ground ( docs/POLTERGEIST_DESIGN.md 11.7, 11.8 ): its rubble, which it takes back when it grows, and its mines,
// rings of pebbles that turn over the ground. Both belong to nobody's frame but nlc_polter::on_frame, nothing of it is saved. Keys nlc_shell_rubble*, nlc_mine_*.

class CPoltergeist;

namespace nlc_polter
{
bool soft_ground(const Fvector& p); // grass, earth, sand under it: clods instead of concrete
Fcolor dust_color(bool soft); // a: 1
bool ground_under(const Fvector& from, float range, float& at); // the floor. Leaves, nets and all else one walks through are none

struct SRubble
{
    float life{25.f}, reach{6.f}; // s, m from the core
    u32 own{60}, all{100}; // pieces at most
};
void rubble_add(u16 owner, bool soft, u16 bone, const Fvector& p, const Fquaternion& q, float scale, const SRubble& how);
bool rubble_take(u16 owner, bool soft, u16 bone, const Fvector& core, float reach, Fvector& p, Fquaternion& q, float& scale); // the nearest one of that shape
u32 rubble_count(u16 owner);

struct SMine
{
    float arm{0.9f}, stay{8.f}, power{0.08f}; // s, s, shock
    float near_{0.9f}, reach{1.3f}; // m: he sets it off, it hurts
    bool tell{true}; // pebbles jump out, a flash, a ring closes until it is armed
    float hit{}; // that moment, s of the game
    bool shot{true}; // a bullet lets it fall apart, as a bolt does
    bool camp{}; // under one who hides: beside the count of the others
    bool under{}; // laid under him: he feels it ( poltergeist_tingle.h )
    bool booked{}; // the moment it arms is his next hit already ( lands )
};
bool mine_lay(CPoltergeist* owner, const Fvector& at, const SMine& how); // at: on the ground
u32 mine_count(u16 owner); // u16( -1 ): of all. Without those for one who hides
bool mine_near(const Fvector& p, float r); // one that waits, of whomever
constexpr u16 mine_part = u16(-5); // CBulletManager::SNlcHeld
void mine_shot(u16 id); // CBulletManager::CommitEvents
struct SUnder
{
    u16 id;
    float age, arm; // s
    Fvector at;
    bool soft;
};
bool mine_under_him(float now, SUnder& U); // he stands where it will go off, the first to do so
void mines_drop(u16 owner, LPCSTR why); // the stones just fall

void ground_frame(float now, float dt);
void ground_clear();
} // namespace nlc_polter
