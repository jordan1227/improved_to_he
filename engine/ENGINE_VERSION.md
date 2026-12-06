# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.8` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `235231F23455C05EFB01B8157E2FDA0A1D2B42A60D915D9DE5CDA273D7F0CC10` |
| PDB | `nlc_tools/builds/20261206_222716_235231f2` until the GitHub Release `nlc-3.612.8` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
