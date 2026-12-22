# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.69` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `AEDC8F34A0ED9283F96EC783B5C1CC8989F185DEC9CBFE7A45855CFBD3C7AB79` |
| PDB | `nlc_tools/builds/20261222_114636_aedc8f34/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
