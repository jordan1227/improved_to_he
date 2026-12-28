#pragma once
// NLC: an electric poltergeist senses the player ( docs/POLTERGEIST_DESIGN.md 11.11 ): dust, grit and pebbles rise round him, loose things near him tremble.
// When it has noticed him all of it hangs still, one thin discharge runs through it from grain to grain, never into him, and it drops. Round the player, never
// round the poltergeist: it does not tell where that is. Keys nlc_sense_dust*, driven by poltergeist_sense.cpp.
class CObject;

namespace nlc_polter
{
void dust_notice(float now);
bool dust_frame(float now, float dt, float level); // 0 .. 1; true: the discharge begins now
bool dust_seen(); // something of it is in the air
void dust_clear();
bool loose(CObject* O); // a thing that it may move: light, not fixed, no item, no creature, no explosive
} // namespace nlc_polter
