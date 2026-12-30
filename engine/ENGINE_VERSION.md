# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.137` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `4855BA7D42383EFFC8FD67D2E401B758245634E7AD73351ACCB6C576B223BFFC` |
| PDB | `nlc_tools/builds/20261230_041235_4855ba7d/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
