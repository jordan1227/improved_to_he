# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.136` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `EA0CDE15B7269552057274E0CD18F837D931AFB7511A32A8A2D0F02D037A08D2` |
| PDB | `nlc_tools/builds/20261228_200601_ea0cde15/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
