# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.19` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `CB77E97A9CC4E33D6029082194EA34D037F0A2EED22EDAEB65F0ECE35ABF8172` |
| PDB | `nlc_tools/builds/20261208_191200_cb77e97a/xrEngine.pdb` for the RPC rebuild |

Update this file whenever a new engine exe is committed to `bin_x64/`.
