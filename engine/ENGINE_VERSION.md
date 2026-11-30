# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.249` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `DF91A8CBD9B3FBF54F00C12673436E78B4C3FF016B199C9B8F73A08BFB37A7DC` |
| PDB | `nlc_tools/builds/20261130_134429_df91a8cb` until the GitHub Release `nlc-3.589.249` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
