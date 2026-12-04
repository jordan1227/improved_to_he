# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.6` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `39C3B98837ABAB63C345343FC58BEA77B4A35247D952C7D0F3B539EE6F328AEC` |
| PDB | `nlc_tools/builds/20261204_190707_39c3b988` until the GitHub Release `nlc-3.612.6` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
