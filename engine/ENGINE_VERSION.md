# Engine version

`engine/` in this repository is the **source of truth** for the NLC engine. Engine
source is edited and committed here, together with the scripts and
`bin_x64/xrEngine.exe` built from it. Workflow: `engine/.github/README.md`.
Build history: `engine/CHANGELOG_NLC.md`.

| | |
|---|---|
| Engine build in `bin_x64/xrEngine.exe` | `nlc-3.589.246` |
| Upstream base | OGSR `main` `2021123` (2026-09-27) |
| exe SHA-256 | `0B314F531B09D8DDF42E0E3B6EEBFB303A62949684E5AA118BF18BD0269532B3` |
| PDB | `nlc_tools/builds/20261129_203132_0b314f53` until the GitHub Release `nlc-3.589.246` exists (never in git) |

Update this file whenever a new engine exe is committed to `bin_x64/`.
