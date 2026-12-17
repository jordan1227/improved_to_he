# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.51` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `0E21EF44B9AA9DD156F1B03CAC6948BD70BDD6DB5F655155108BEE619FA0E2DA` |
| PDB | `nlc_tools/builds/20261217_220046_0e21ef44/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
