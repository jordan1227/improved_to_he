# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.264` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `2AA042C3ACC80825091A7DD937C9B2E696549E6896C926FA2C28F24A2884223E` |
| PDB | `nlc_tools/builds/20261203_031553_2aa042c3` until the GitHub Release `nlc-3.589.264` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
