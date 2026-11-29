# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.245` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `4628E5FF713564107184CDA9039686EDAFD82C86638EB2661B841FFF119F0202` |
| PDB | `nlc_tools/builds/20261129_001818_4628e5ff` until the GitHub Release `nlc-3.589.245` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
