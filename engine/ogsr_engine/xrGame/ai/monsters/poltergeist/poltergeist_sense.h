#pragma once
// NLC: the player feels THAT a hidden poltergeist senses him, never from where ( docs/POLTERGEIST_DESIGN.md 2b ). One effect for all of them, the strongest
// decides. Keys nlc_sense_* in [m_poltergeist_e], the strength nlc_sense in each section. The picture: nlc_sense.ps

namespace nlc_polter
{
void sense_frame(float now, float dt); // after nlc_fx() is emptied
void sense_clear();
void sense_free(); // the level goes: its sounds too
void sense_test(float level, bool fire); // console: as if one of them sensed him that much, for 10 s
extern int g_sense; // console nlc_polter_sense
} // namespace nlc_polter
