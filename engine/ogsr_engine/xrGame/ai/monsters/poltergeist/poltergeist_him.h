#pragma once
// NLC: what the player does, remembered for a moment ( docs/POLTERGEIST_DESIGN.md 11.4, 11.6 ): how fast he goes, for the lead of a throw, and where he aimed a
// third of a second ago, for the stones that guard its core. One memory for all poltergeists.

class CObject;

namespace nlc_polter
{
void him_frame(float now); // nlc_polter::on_frame, while there is a poltergeist
void him_clear();
Fvector his_speed(); // m/s, level, over the last quarter of a second
bool his_aim(float ago, Fvector& from, Fvector& dir, float over = 0.f); // false: nothing is known of that moment. over: the middle of so many s before it
bool he_has_a_gun(); // in his hands
float his_last_shot(); // s ago
// Where he will be when something that flies this fast arrives. lead: share of the way, m at most. Never into a wall, nor where a wall is before it
Fvector ahead_of_him(const CObject* thing, const Fvector& from, const Fvector& at, float speed, const Fvector2& lead);
} // namespace nlc_polter
