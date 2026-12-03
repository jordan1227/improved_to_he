# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.263` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `83E6A267268EDE0B5CA26487EE7456399771D0FDADA25A7EDE4067EB7E9096AC` |
| PDB | `nlc_tools/builds/20261203_022713_83e6a267` until the GitHub Release `nlc-3.589.263` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
