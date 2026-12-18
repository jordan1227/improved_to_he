# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.53` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `5FFCA82888B8703AD76743A5CDA05D58663A987EBB6755B02271309FDFEBEDF4` |
| PDB | `nlc_tools/builds/20261219_001915_5ffca828/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
