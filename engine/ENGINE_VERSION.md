# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.265` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `9163A8FF907C2E2F2D0DBAF0996C9F1CC7AAF3244F4B49CAE2BA9C3A0900B549` |
| PDB | `nlc_tools/builds/20261203_080250_9163a8ff` until the GitHub Release `nlc-3.589.265` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
