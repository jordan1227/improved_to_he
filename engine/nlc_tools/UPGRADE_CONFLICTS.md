# Upgrade conflict report: `nlc` + upstream OGSR `main` 3.612_SoC

Merge: workbench branch `nlc-upgrade` (from `nlc` = improved_to_he `92888f8c`,
engine `nlc-3.589.267`) + upstream `main` `68fbac8a` (2026-11-30, tag
`3.612_SoC`), 50 linear commits after the previous base `2021123`. Merged in
three slices (render/core, gameplay/UI, 3D icons) on an LF-normalized tree,
then copied back to `engine/` with the target files' line endings.
Result: `nlc-3.612.1`.

Overlap: 113 files changed on both sides; 34 had textual conflicts (48
blocks), 79 auto-merged. Mechanical checks after the merge: no duplicated
blocks, unique feature/actor flag bits, no NLC console command or Lua export
lost (upstream removed `ssfx_shadows`, `r2_no_details_radius`,
`r2_no_rain_radius`; none is used by NLC gamedata). Three review passes
(render, UI/inventory, gameplay/A-life/physics) on the merged source before
the build.

User decisions (2026-12-04): 3D icons off (no `[ui3d_cell_icons]` in NLC
`external.ltx`), UI fade off by default (`AF_UI_FADE` not in the default
flags), engine quicksave count 1 (NLC rotates its own campfire saves).

## Slice A: upstream 2021123..00081053 (22 commits: Tracy, LODs, HOM, lights/smap, grass benders, Present, fps lock)

| File | Upstream | NLC | Resolution |
|---|---|---|---|
| `.github/README.md` | README update | NLC fork README | Keep NLC |
| `xrRender/SH_Texture.h` | `e02006a5`: VS textures 4 -> 8 (bend maps) | .241: PS textures 16 -> 32 | Both: PS 32, VS 8 |
| `xrRenderDX10/StateManager/dx10ShaderResourceStateCache.cpp` | resets `m_CSViews` | same fix (.241) | One line, NLC comment |
| `xr_3da/IGame_Persistent.h` | `e02006a5`: `GrassBender` slots, new API, private storage | `SActorTorch` | Both |
| `xrRender/SkeletonX.h/.cpp`, `SkeletonCustom.cpp` | `visible` flag; bone upload inlined (prefix cbuffer), `fill_array` removed | `nlc_set_offset` (watch fit) | Both; `fill_array` dropped; RM_SINGLE offset path kept |
| `xrRender/light.cpp` | `omniparent` for OMNIPART | `ssfx_parent` (SSS slot) | Both fields set (same meaning; unify later) |
| `R4/r4_rendertarget_draw_rain.cpp` | `d_Z` local const | .210 far-plane clamp | `const float d_Z = std::min(center_pt.z, 0.99999f)` |
| `R4/r2_types.h` | `c_sbase` removed | SSS 23 RT names | NLC defines, no `c_sbase` |
| `R4/r4_R_render.cpp` | scope/DOF depth snapshots only when used (`copy_scene_depth`); `HOM.dbg_render()` | `ssfx_copy_pos_world` before HUD; `pip_end_frame`, `ssfx_end_frame` | Upstream structure + NLC calls |
| `R4/r4_rendertarget.h` | `class BendersMapResources;` | `light_Package`, `ssfx_sss_slot` | Both |
| `xrRender/xrRender_console.cpp/.h` | comments, `ps_r_benders_map_debug` | player bend radius 1.2, SSS 23 externs | Both, NLC value 1.2 kept |
| Not a text conflict: `Blender_Recorder_StandartBinding.cpp` | `grass_shader_data` removed | footstep ripples read it | Reads `IGame_Persistent::NlcGrassBenders()` (new NLC accessor), kWalk slots |

## Slice B: upstream 00081053..42c6c25b (16 commits: zoom osc, anomaly walker, container spawn, car, math.random, angular drag, rain/grass in cars, UI buttons/msgbox/fade, snork, cleanup, quicksaves + music volume)

| File | Upstream | NLC | Resolution |
|---|---|---|---|
| `R4/r4_rendertarget.h` | `6370185f` blank line | true PiP members | Keep NLC |
| `xrGame/CustomZone.cpp` | `#include "TorridZone.h"` | flytrap/physics includes | Both |
| `xrGame/HudItem.cpp` | `6370185f`: `hud_recalc_koef` removed | `allow_drum_anims`, `use_alt_aim_zoom` | NLC reads, no `hud_recalc_koef` (member gone, unused) |
| `xrGame/alife_trader_abstract.cpp` | `ba13bfff`: children of a child go online/offline | own fix: container contents online (`add_online_children`) | NLC online recursion (tested); upstream offline line dropped after review (see Review fixes) |
| `xrGame/ui/UIPdaWnd.cpp` | UI fade (`SetFadeDurationDefault`, `FinishFade` for 3D PDA) | Notes tab host, `NotifyTabChanged` | Both |
| `xrGame/xr_level_controller.h` | `kLASTACTION` removed | `kFWD_TOGGLE` .. `kPDA_CLOCK` | NLC actions, no `kLASTACTION` (unused) |
| `xr_3da/defines.cpp` | `rsPHEF_ANGULAR_DRAG` default on | `ps_wm_wash_seconds`, `ps_wm_rotfix` | Both |
| Auto-merged `xrGame/space_restriction_holder.cpp` | `c4f6ef00` border check moved up | same fix (.175) | Duplicate block removed (would not compile) |
| `xrGame/Actor_Flags.h` (decision) | `quick_save_count` default 5 | NLC rotates campfire saves itself | Default 1 (user, 2026-12-04) |
| Checked, no action: `EffectorZoomInertion.cpp` | `3728e9c0`: `CalcNextPoint` returns when `external_zoom_osc` | NLC skips `CalcNextPoint` for script sway | Compatible |

## Slice C: upstream 42c6c25b..68fbac8a (12 commits: 3D icons, UI fade menu flag, allow_break_dialog, weather exports, IsPlaceableInSlot, slot pickup, PDA map centering, physics sleep at spawn, intro)

| File | Upstream | NLC | Resolution |
|---|---|---|---|
| `xrCore/xrCore.h` | features `outfit_slot_style_3d` 44, `pda_map_center_on_actor` 45 | `use_all_available_slots_on_take` 44, `corpses_collision_actor_only` 45 | Upstream ones moved to 46/47 (read by name in `x_ray.cpp`) |
| `xrGame/Actor_Flags.h` | `AF_THROW_DEBUG` 23, `AF_WEAPON_BOBBING` 24, `AF_UI_FADE` 25 | bits 23-28 | NLC bits, `AF_UI_FADE` = 29 |
| `xrGame/Actor.cpp` | `AF_UI_FADE` in default flags | NLC defaults | NLC defaults, UI fade off (user, 2026-12-04) |
| `xrGame/InventoryOwner.h` | `bAllowBreakDialog` | `AllowItemToTrade(item, bool check_listed)` | Both |
| `xrGame/Inventory.cpp` | `7163b045`: free slot from the slot list (actor, `CanPutInSlot`) | same idea, feature `use_all_available_slots_on_take` (on in NLC) | Keep NLC (tested); upstream's block dropped |
| `xrGame/ui/uiinventorywnd2.cpp` | `IsPlaceable` -> `IsPlaceableInSlot` | `AllowPutInSlot` check | Both |
| `xrGame/console_commands.cpp` | `ui_outfit_anim` | `g_loadstring` | Both |
| `xrGame/ui/UIMapWnd.cpp` | `143f84a8`: centre on the actor on first open / every open (feature) | no centring while the player's marker is hidden (base PDA) | Upstream structure, centring only when the marker is shown |
| `xr_3da/Environment.cpp` | `3ff70e2f`: `GetCurrentEnvCycle/Id`, `RestoreWeatherEnvs` | anomaly haze registry | Both |
| `xrGame/ui/UICellItem.cpp` | 3D icons, icon cells, `EnableHeading(IsVertical() && !GetModel())`, null-guarded `m_cell_item` | `UIInventoryLayout.h`, `m_rotated` | Both; heading `(IsVertical() \|\| m_rotated) && !GetModel()` |
| `xrGame/ui/UICellCustomItems.h/.cpp` | cell binding (`bind`, `m_bound`, `g_icon_cells`, `ForgetItem`), `UpdateAddon`, section cells, 3D drag | silencer vertical offsets, `m_rotated`, drag addon list, `DragAmountTotal` | Both; `UpdateAddon` uses `SilencerOffset` for the silencer; `vertical \|\| m_rotated` |
| `xrGame/inventory_item.h`, `script_game_object.*`, `script_game_object_script3.cpp` | `m_cell_item`, `GetCellItem` returns `CUICellItem*`, `get_cell_item` | NLC had removed `m_cell_item` and `get_cell_item` (reason unknown, before engine/ import) | Restored for upstream's cell code; NLC hardening: `g_bound_cells`, `ForgetItem` unbinds list cells of a destroyed item so the cell destructor never reads it |
| Feature-gated, no action | `UIPdaWnd.cpp` centres on every open only with `pda_map_center_on_actor` (off) | | Note: enabling it would bypass the hidden-marker rule |

## Review fixes

| File | Finding | Fix |
|---|---|---|
| `xrGame/PhysicObject.cpp` | Upstream `286805c8` applies the spawn impulse only with `flActive`; `alife():create`/script spawns never set it (`_flags.zero()`), so they would hang asleep where placed | Impulse also for a fresh runtime spawn: `m_tSpawnID == -1` and no `flSavedData` |
| `xrGame/alife_trader_abstract.cpp` | Upstream `ba13bfff` offline line `remove_online(child)` is dead (`Perform_destroy` already emptied the subtree) and would clobber `m_saved_chidren` if it ran | Dropped |
| `ui/UICellItem.cpp`, `UICellCustomItems.*`, `script_game_object.cpp` | `PopChild` swaps `m_pData` between two cells but not the items' `m_cell_item`: both point at the wrong cell and dangle once it is freed (`ColorizeItems` writes through it) | `SwapBinding` moves `m_bound` and the item link with the data; `ForgetItem` nulls `m_cell_item`; `BoundCell` checks the link against `g_bound_cells` before use (logs and clears a stale one) |
| `xr_3da/xrSheduler.cpp` | Upstream `00081053` lowers `psShedulerMax` 10 -> 5 | NLC keeps 10 (every existing `user.ltx` holds `rs_sheduler_max 10.`) |
| `xrRender/light.cpp` | Upstream destructor `for (auto* it : Lights_LastFrame) it = nullptr` clears a copy, the entry dangles (latent: smapvis is off by default) | NLC's `auto&` + `break` restored |
| `nlc_tools/fetch_deps.ps1` | 3.612 moved Tracy out of the tree (moving `master` clone) | Pinned `xrSimpAI/tracy` `b657d87b` (master 2026-10-06) |

Deferred (pre-existing, not from the merge): nested container contents may spill to the graph when a box/NPC holding a container goes offline (`game_sv_Single::OnDetach` detaches them during `Perform_destroy`). Runtime test row in the 3.612 test matrix.
Behaviour changes kept from upstream, runtime check: item info icon and pick-up icon are icon cells (scaled to fit, weapon addons shown); disabled buttons no longer play the hover sound.

## Gamedata port

Shaders (`gamedata/shaders`, CRLF like the other loose shaders): 12 new and 25
unedited upstream files taken from `68fbac8a` (23 were only in
`gamedata.sq_base`, `shared/common.h` and `water.vs` were loose copies of the
old base); 3-way merges kept the NLC edits in `deffer_grass.vs`,
`deffer_tree_branch_bump-hq.vs` (flora variation includes next to
`screenspace_benders.h`), `screenspace_wind.h` (gusts, breeze, tree fade next
to upstream `hash12`/`WIND_BY_HEIGHT`) and `deffer_terrain_high_flat.ps`
(clean merge, but upstream `dec7c071` set dry terrain gloss to `G = 0.001`;
NLC keeps the splat gloss its wet/SSR look is tuned on). No NLC shader uses the removed `shader_params`/`m_AlphaRef` cbuffer
or the old single `sbones` cbuffer.

Config: nothing required. New features default to the old behaviour when
their keys are missing (`outfit_slot_style_3d`, `pda_map_center_on_actor`,
`scalable_static_wpn_icon`, `[ui3d_cell_icons]`); the main menu FPS lock
`r_mm_fps_lock` defaults to 60 as before. Light shadow map sizes moved from
`ssfx_shadows (1024, 1536)` to the screen-space sizing with
`r__smap_lights_min/max` (engine defaults 128/1280, NLC presets set neither);
an old `ssfx_shadows` line in `user.ltx` is now an unknown command. Not
ported: upstream `_g.script` `math.random = xoshiro128` (NLC keeps its RNG),
options menu rows for UI fade and the menu FPS lock.

**The 3.612 exe needs these shaders:** it creates `benders_map.cs` and
`benders_map_debug` at render target init (a missing file is fatal), and the
grass/tree vertex shaders read the bend map instead of the removed
`benders_pos`/`benders_setup` constants. Deploy exe and shaders together.

## Runtime checks (from the reviews)

- Local-light shadows: upstream adds a slope-scaled caster bias
  (`r2_ls_slope_bias`, default 2) on top of the NLC bias/PCSS; compare 0 and 2
  for peter-panning at contact (lamps near walls, torch on near objects).
- Light shadow resolution: screen-space sizing, `r__smap_lights_min/max`
  128/1280 (was 1024/1536); scopes (PiP) reuse the main view's shadow maps.
- `AccessDirect` now asserts on a constant buffer overflow (a skinned mesh
  with a bone id >= 128 would be fatal instead of rendering wrong).
- Unchanged but noted: `rt_tempzb_dof` is snapshotted only with `dof_params`
  set, the NLC focus DOF does not read depth today; `light::ssfx_parent` and
  `omniparent` are the same pointer (unify later).
