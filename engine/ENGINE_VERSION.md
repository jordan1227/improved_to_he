# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.3` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `D5554283DFBC1D515E91A786EBD864DF4D55D8CDDA3D4E146964776813471BEB` |
| PDB | `nlc_tools/builds/20261204_044418_d5554283` until the GitHub Release `nlc-3.612.3` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
