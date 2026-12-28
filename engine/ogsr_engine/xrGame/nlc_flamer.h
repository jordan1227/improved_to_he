#pragma once
// NLC: the stream of the flamethrower ( docs/POLTERGEIST_DESIGN.md 6 ): drops of burning fuel that fly in an arc, a ribbon and flames that ride them, burning ground where
// they land. A weapon with nlc_stream = true throws it instead of bullets while the player holds it. What it does to creatures: nlc_aflame.h, to poltergeists:
// CPoltergeist::nlc_fuel. Numbers: section nlc_flamer in w_flame.ltx. Main thread only.

class CWeapon;

namespace nlc_flamer
{
void shot(CWeapon* W); // one unit of fuel leaves it
void frame(float now, float dt); // after nlc_fx() was emptied, before nlc_burning::frame
void clear();
} // namespace nlc_flamer
