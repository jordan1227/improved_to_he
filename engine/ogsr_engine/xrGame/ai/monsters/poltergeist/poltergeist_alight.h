#pragma once
// NLC: a burn of a fire poltergeist sets his sleeves on fire for a moment ( docs/POLTERGEIST_DESIGN.md 11.26 ): small flames, a flickering light, smoke and embers,
// soot with a glowing edge on his gloves and sleeves ( nlc_burnt.h ), which stays until he puts away what he holds. And a little burn a second.

namespace nlc_polter
{
void alight(u16 who); // again: the time starts anew, it does not add up. who: the burn comes from it, u16( -1 ): only the looks
float alight_rate(u16& who); // raw burn a second now
void alight_frame(float now, float dt); // after nlc_fx() was emptied
void alight_clear();
} // namespace nlc_polter
