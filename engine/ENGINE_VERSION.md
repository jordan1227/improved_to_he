# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.117` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `BB94B4A544322AE500EB966C4BB52C4789B531ECDB410A3343254EF03BC045C9` |
| PDB | `nlc_tools/builds/20261226_095058_621bf153/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
