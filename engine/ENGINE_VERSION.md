# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.19` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `66093C4FFBD86A0C4446C9027D6D20DE3EFCE6F629478B766D4FABD82D7C49B6` |
| PDB | `nlc_tools/builds/20261208_154024_66093c4f` until the GitHub Release `nlc-3.612.19` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
