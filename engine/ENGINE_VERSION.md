# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.119` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `E43A78EF6D5B9103603D890BCE6E81194EA9236E48B2BB9A3447DC2C7D5D5F6F` |
| PDB | `nlc_tools/builds/20261227_085605_e43a78ef/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
