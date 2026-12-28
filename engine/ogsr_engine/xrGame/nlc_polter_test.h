#pragma once
// NLC: the poltergeist's stone shell, the flamethrower's stream and an electric arc, only to measure what they cost ( docs/POLTERGEIST_DESIGN.md 8, step 0 ).
// No monster, no damage. Console: nlc_polter_test, with r_nlc_cost

namespace nlc_polter_test
{
void command(LPCSTR args); // console
void help();
void on_frame(); // CLevel::OnFrame
void clear(); // level change and quick load, before the renderer's models go
} // namespace nlc_polter_test
