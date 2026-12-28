#pragma once
// NLC: small things in the air that live for a moment and need nobody ( docs/POLTERGEIST_DESIGN.md 11.7 - 11.10 ): sparks, puffs, white flashes, short lines.
// One list for all poltergeists, drawn through nlc_fx.h. Looks only.
#include "../../../../xr_3da/nlc_fx.h"

namespace nlc_polter
{
void sparks(const Fvector& p, u32 n, float speed, float up, const Fcolor& color, float life, float width = 0.02f); // they fly, fall and fade
void drop(const Fvector& p, const Fvector& v, float life, const Fcolor& color, float width); // one, where it is sent
void grit(const Fvector& p, u32 n, float speed, float up, const Fcolor& color, float life, float size); // the same, lit by what is there: earth and stone
void puff(const Fvector& p, const Fvector& v, float from, float to, float life, const Fcolor& color); // color.a: its thickest
void flash(const Fvector& p, float size, float life, const Fcolor& color); // starts bright, additive
void needles(const Fvector& p, u32 n, float from, float to, const Fcolor& color, float life); // short straight lines away from it
void ring(const Fvector& p, float k, float speed, float life, float from = 0.4f); // of bent air, runs outwards
void wave(const Fvector& p, float k, const Fcolor& dust); // a big blast: a ring in the air, dust along the ground
void fx_frame(float now, float dt);
void fx_clear();
} // namespace nlc_polter
