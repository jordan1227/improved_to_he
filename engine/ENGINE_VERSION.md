# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.257` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `A02C2A38C29DF25E6F69AB3C1EB92727A60E28232A92B40C6760EDC7B6C14867` |
| PDB | `nlc_tools/builds/20261201_161055_a02c2a38` until the GitHub Release `nlc-3.589.257` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
