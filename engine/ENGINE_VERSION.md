# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.5` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `14C1E4B0344A3A7FE02226E94B61CD8AE4C4AFEB5FDA69E4E911F11BBD84415E` |
| PDB | `nlc_tools/builds/20261204_094336_14c1e4b0` until the GitHub Release `nlc-3.612.5` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
