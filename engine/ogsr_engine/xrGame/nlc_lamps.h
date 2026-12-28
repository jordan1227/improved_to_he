#pragma once
// NLC: what disturbs the lamps of a level ( docs/POLTERGEIST_DESIGN.md 11.11a ): an emission all of them, an electric poltergeist those round the player, never
// those round itself. Each lamp makes its own beat of it ( HangingLamp.cpp ). Fires ( main_color_animator = koster* ) take no part. Keys: [nlc_lamps]
namespace nlc_lamps
{
void emission(bool on); // told once a second by bind_stalker.script, over by itself after 3 s
void round_him(float k); // 0 .. 1, every frame
void test(float k, float seconds); // console
float disturbed(const Fvector& lamp); // 0 .. 1
} // namespace nlc_lamps
