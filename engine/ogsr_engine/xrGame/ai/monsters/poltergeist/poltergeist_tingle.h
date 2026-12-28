#pragma once
// NLC: a mine is right under him ( docs/POLTERGEIST_DESIGN.md 11.23 A ): sparks creep over his gloves, his watch and what he holds, faster and faster until it is
// armed, grit rises past his eyes. All of it stops when he leaves the spot. And the burst out of the ground when he does not. Looks and sounds only.

namespace nlc_polter
{
void tingle_frame(float now, float dt); // after ground_frame
void tingle_bang(const Fvector& at, bool soft, float now);
void tingle_clear();
void tingle_command(int n); // console

// places on his gloves and sleeves, for whoever else draws on them ( poltergeist_alight.cpp ). From the camera, along the axes of the world
bool hand_parts(); // once a frame first: is anything of him in the picture
bool hand_some(CRandom& rnd, u8& part, u16& spot); // one that is seen, on a sleeve if there is one
u16 hand_near(CRandom& rnd, u8 part, u16 spot, float r); // another one so near ( m ), or the same
bool hand_at(u8 part, u16 spot, Fvector& p, Fvector& n); // false: not in the picture or turned away
} // namespace nlc_polter
