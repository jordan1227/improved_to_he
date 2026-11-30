# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.248` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `FAB37B74E94F31F5B479BBE88BC5601385385BEEF6B108B823C6BB9DD2261ADB` |
| PDB | `nlc_tools/builds/20261130_011041_fab37b74` until the GitHub Release `nlc-3.589.248` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
