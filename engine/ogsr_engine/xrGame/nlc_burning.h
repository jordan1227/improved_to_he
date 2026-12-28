#pragma once
// NLC: burning ground ( docs/POLTERGEIST_DESIGN.md 11.2 ). One shared part: the surge of a fire poltergeist leaves it, a flamethrower can use the same. Small round
// patches; who stands in one with his feet burns. It feeds nobody, sets nothing off and is not saved. The burn itself goes through nlc_polter::on_frame, together with
// the heat of a poltergeist: only the stronger one of the two counts. Main thread only.

namespace nlc_burning
{
struct SHow
{
    float radius{0.75f}, seconds{3.f}; // m, s
    float power{0.03f}, every{0.5f}; // burn, each so many s
    u32 most{12}; // of one owner, the oldest goes first
    bool lights{}; // fuel of the flamethrower: it sets creatures alight
    u8 tips{}; // nlc_flames::s_tips
    bool bed{}; // the flames in it are drawn by its owner, only the ground itself glows
};
// at: on the ground. who: the object the burn comes from; without it the fire goes out. strip: a new number puts out the strips he has laid before, 0: a single patch, they just add up
// units: of the flamethrower's fuel, they add up in a patch
void light(u16 who, u32 strip, const Fvector& at, const SHow& how, float units = 0.f);
bool under(const Fvector& feet, float& rate, float& every, u16& who); // rate: burn a second, of the worst one there
bool spread(Fvector& middle, float& radius); // of all patches that set alight, false: there are none
float take(const Fvector& feet, float wide, u16 id, float want, u16& who); // fuel for the creature id that stands there. A patch gives each of them no more than was poured into it
u32 count(u16 who); // u16( -1 ): all
void forget(u16 id); // it is gone, its number may come again

void frame(float now); // after nlc_fx() was emptied
void clear();
} // namespace nlc_burning
