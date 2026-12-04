# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.267` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `07CD5C9CE5BD59ED9CA4A8EAEF518481D34D0CCA50050048EA9B3DD2026C8D77` |
| PDB | `nlc_tools/builds/20261204_012845_07cd5c9c` until the GitHub Release `nlc-3.589.267` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
