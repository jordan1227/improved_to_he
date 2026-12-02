# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.261` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `08E58E68B729D07B8FD0FD1D6CE1D4EACD6BA845B4B03D364993009240390677` |
| PDB | `nlc_tools/builds/20261202_071014_08e58e68` until the GitHub Release `nlc-3.589.261` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
