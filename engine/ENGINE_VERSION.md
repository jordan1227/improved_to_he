# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.612.54` |
| Upstream base | OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`) |
| exe SHA-256 | `6F7BCDDED12D4CED712D2BB91D03F6A2BBF07C3E9AF37DC011E4EAA31AA06CF6` |
| PDB | `nlc_tools/builds/20261219_232103_6f7bcdde/xrEngine.pdb` |

Update this file whenever a new engine exe is committed to `bin_x64/`.
