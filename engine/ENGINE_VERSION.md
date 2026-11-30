# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.252` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `48B5553F3575897D8F8083FCDED6992B4D8C1D5512B11982CEC1309307B9B8DC` |
| PDB | `nlc_tools/builds/20261201_000534_48b5553f` until the GitHub Release `nlc-3.589.252` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
