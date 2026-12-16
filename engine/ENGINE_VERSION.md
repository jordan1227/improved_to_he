# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.46` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `A6D83FE61DA852FE4C470543BF979883EA4A50068AB2335B407E06FD08A0B66F` |
| PDB | `nlc_tools/builds/20261215_130727_a6d83fe6/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
