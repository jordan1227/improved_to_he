#pragma once
// NLC: a mutant or a stalker on fire ( docs/POLTERGEIST_DESIGN.md 6.5, 6.6 ): fuel of the flamethrower sets it alight, it burns by itself, soot spreads over its
// skin, dead it lies there charred. Whoever dies of another burn ( a Burner ) is charred too. Numbers: sections nlc_flamer, nlc_flamer_kinds in w_flame.ltx.
// The poltergeists have rules of their own. Nothing of it is saved. Main thread only.

class CCustomMonster;
struct SHit;

namespace nlc_aflame
{
// So many units of burning fuel have hit it. strength: 0 .. 1 how much the stream itself hurts, 0: it only sets alight
// at: where, small flames stay there
void fuel(CCustomMonster* M, float units, float strength, u16 who, const Fvector& at);
void ground(CCustomMonster* M, float dt, float wide); // does it stand in burning fuel
void burnt(CCustomMonster* M, const SHit& H, float lost); // a burn by anything else, share of its health
void show(CCustomMonster* M, float s); // only flames on its body, so long. Again: longer
void smoke(CCustomMonster* M, float s); // only smoke
bool burns(u16 id); // alive and on fire
bool panics(u16 id); // a small one on fire
bool own_hit(); // the hit that is being dealt only tells it that it burns: no wound, no blood

void forget(u16 id);
void frame(float now, float dt); // after nlc_fx() was emptied
void clear();
void command(LPCSTR what); // console nlc_flamer
} // namespace nlc_aflame
