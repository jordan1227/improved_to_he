# NLC engine changelog

One entry per shipped build (tag `nlc-<ogsr>.<n>` in `jordan1227/improved_to_he`).
Newest first. The engine source lives in this repository under `engine/`, next to the
game data of the same build. The exe and its PDB are attached to the GitHub Release
of the tag in this repository.

## nlc-3.612.137 (2026-12-30)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `4855BA7D42383EFFC8FD67D2E401B758245634E7AD73351ACCB6C576B223BFFC` (archived with its PDB in `nlc_tools/builds/20261230_041235_4855ba7d`).
- **Status:** runtime pending (`docs/HARVEST_PARTS_DESIGN.md`).
- **Cut mutant parts:** a dead mutant with a hidden bone listed in `[nlc_cut_parts]` keeps a closed stump at the joint after a load and when dragged, with raw flesh on it (`bony` or `meaty`) that dries over 12 game hours. Also on wet, burnt and frosted bodies. A frozen body keeps its pose after a cut.
- **View lock:** `nlc_view_lock_look_at_part` skips hidden bones.
- **Item pickup:** `yield_to_item` in a script HUD section: an item drawn by the hand that plays the clip ends it, so the arm no longer freezes during the draw.
- **Required game data of this build:** `creatures/monsters.ltx`, `misc/items/anim_items/anm_other.ltx`; `shaders/r3/skin.h`, `deffer_model_*.vs`, `nlc_cut*.h`, `nlc_wet_deffer.h`, `nlc_frosted_deffer.h`, `nlc_burnt_deffer.h`, `deffer_base*_nlc_cut.ps`.

## nlc-3.612.136 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `EA0CDE15B7269552057274E0CD18F837D931AFB7511A32A8A2D0F02D037A08D2` (archived with its PDB in `nlc_tools/builds/20261228_200601_ea0cde15`).
- **Status:** runtime pending (`docs/POLTERGEIST_DESIGN.md` 6.14).
- **Fire poltergeist:** a hand grenade that its own dash set off lays it open for `nlc_dash_grenade_open` seconds at least, however weak the blast, also when the blast wave arrives late in a room full of objects.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`, `sounds/monsters/poltergeist/nlc/`.

## nlc-3.612.135 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `D475F1ABF4AC3A2DD1A780F1EE869582E5B2080DC33CC87E9F797A0F56B4942F` (archived with its PDB in `nlc_tools/builds/20261228_193053_d475f1ab`).
- **Status:** runtime pending. Looks of the kinds and all sounds (`docs/POLTERGEIST_DESIGN.md` 6.13).
- **Fire poltergeists:** `nlc_flame_tips` colours the tips of their flames, surges and burning ground: 1 bluish (strong), 2 crimson (dark).
- **Electric poltergeists:** `nlc_look_white`, `nlc_look_strokes`: hot white lightning, arcs from stone to stone and into the ground (`m_poltergeist_tele_outdoor`).
- **Sounds:** every attack, warning and state of the poltergeists, fire that hits the player, burning sleeves, creatures and ground, and the stream have a key of their own (`nlc_sounds.h`). Several names in a key: one by chance.
- **Flamethrower:** the player hears the stream, all others still hear the shots of the weapon.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`, `weapons/w_flame.ltx`; `shaders/r3/nlc_fire_day.ps`, `nlc_eye.ps`; `sounds/monsters/poltergeist/nlc/`, `sounds/nlc_fire/`.

## nlc-3.612.134 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `B7A5626D1844F2615808A49303B2559FBF99EB106DBBB9717B24FBEAC4E75C73` (archived with its PDB in `nlc_tools/builds/20261228_185016_b7a5626d`).
- **Status:** runtime pending (`docs/POLTERGEIST_DESIGN.md` 6.10).
- **Flamethrower:** a drop flies until it hits something, 3.2 s at most, instead of going out in the air after about a second. From far away it still lights, but hardly hurts by itself.
- **Stalkers on fire** run about in panic (`sivol_rout.on_fire`), not zombied, story or protected ones.
- **Required game data of this build:** `weapons/w_flame.ltx`, `sivol_rout.script`.

## nlc-3.612.133 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `F9FA917194DCC35C5B0F688ABC8A94CC5BDEE0C3A24662BEE0A516617A97E153` (archived with its PDB in `nlc_tools/builds/20261228_182728_f9fa9171`).
- **Status:** runtime pending. Fixes after the first test of the flamethrower (`docs/POLTERGEIST_DESIGN.md` 6.9).
- **Fixed:** the light of the stream stayed on where it was last used.
- **Electric poltergeist:** its fire goes out when it has taken what it can (`nlc_alight_least`), with some smoke.
- **Burning ground:** a patch gives each creature no more fuel than was poured into it.
- **Direct hits:** fuel counts for `stick_time` seconds, small flames where it hit.
- **Required game data of this build:** `weapons/w_flame.ltx`.

## nlc-3.612.132 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `E377DA25AB4F3C099835AF22952CE0297EFD39A75424BAA24EAE2AFAB377146D` (archived with its PDB in `nlc_tools/builds/20261228_175811_e377da25`).
- **Status:** runtime pending. New flamethrower, burning creatures, charred bodies (`docs/POLTERGEIST_DESIGN.md` 6.8).
- **Flamethrower:** a weapon with `nlc_stream = true` throws burning fuel in the player's hands instead of bullets: arc, ribbon, flames, burning ground (`nlc_flamer.cpp`).
- **Creatures on fire:** set alight by units of fuel, burn by share of their health, flames on their bones, small ones panic (`nlc_aflame.cpp`, `[nlc_flamer]`, `[nlc_flamer_kinds]`, `nlc_flamer_kind`).
- **Charred bodies:** whoever dies of a burn, a Burner's too: soot, embers, smoke (`nlcBurnt` on `CCustomMonster`).
- **Poltergeists:** own numbers for the flamethrower (`nlc_fuel_*`, `nlc_alight_*`, `nlc_feed_units`, `nlc_feed_hold`, `nlc_feed_half_*`); they fall from where they hovered.
- **Console:** `nlc_flamer`.
- **Required game data of this build:** `weapons/w_flame.ltx`, `creatures/m_poltergeist.ltx`, `m_bloodsucker.ltx`, `m_pseudodog.ltx`; `shaders/r3/` `nlc_burnt*`, `nlc_stream.ps`.

## nlc-3.612.131 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6BFB82F363199D61D8AF48291BCFACF2BA5797DDFDB47651F56467D18A6F57F4` (archived with its PDB in `nlc_tools/builds/20261228_162938_6bfb82f3`).
- **Status:** runtime pending. Longer dash of the fire poltergeist (`docs/POLTERGEIST_DESIGN.md` 11.28).
- **Dash:** from farther away, other values for normal, strong and dark (`nlc_dash_from`, `nlc_dash_chance_far`, `nlc_dash_tell_far`); blocked, it goes as far as its crack came.
- **Surge:** starts only within `nlc_surge_from`.
- **Leaves** no longer stop dash and surge.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`.

## nlc-3.612.130 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `D3DA18801C96F28A23402F67ED3978351F26C8CEF3220EE8B07EC57B6CB19350` (archived with its PDB in `nlc_tools/builds/20261228_160043_d3da1880`).
- **Status:** runtime pending. Second balance batch of the poltergeists (`docs/POLTERGEIST_DESIGN.md` 11.26, as built: 11.27).
- **Noticing:** before a fight it takes seconds, by his speed (`nlc_notice*`).
- **Sneaking away:** in a fight, without feeling or seeing him, it knows only where he was (`nlc_ai_lose`).
- **Dash:** the straight one leads him too; a live hand grenade beside its way goes off and ends it (`nlc_dash_grenade*`).
- **He burns** after a burn of a fire one: flames, smoke and embers on his sleeves, a flickering light, a little burn a second, soot until he puts away what he holds (`nlc_alight*`, `poltergeist_alight.cpp`, `SNlcFx::hud_sprites`, `IRenderVisual::nlcBurnt`).
- **Console:** `nlc_polter_ai alight`.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`, `ogse_critical_hit.script`; `shaders/r3/` `*nlc_burnt*`, `nlc_fire_day.ps`, `nlc_fire_hud.ps`, `nlc_smoke_hud.*`, `particle_nlc.vs`, `particles_nlc_fire_hud.s`, `particles_nlc_smoke_hud.s`.

## nlc-3.612.129 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0FC96697EE2CE7BA6169E9739107141FE776A5AA50309A92EF752760C3D92DDE` (archived with its PDB in `nlc_tools/builds/20261228_150656_0fc96697`).
- **Status:** runtime pending. First balance pass of the poltergeists (`docs/POLTERGEIST_DESIGN.md` 11.25).
- **Crash fixed:** loading after death with the inventory open. A network message is off the queue while it is handled (`INetQueue::Retreive`, `Release(P)`), so `CLevel::ClientReceive` can run inside itself.
- **Laid open by fire:** costs a poltergeist a quarter of its health, never the last of it (`nlc_fire_open_hurt`); an electric one by the share of its stones that fire took.
- **Dash:** its own lead (`nlc_dash_lead`), it fell short of runners.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`.

## nlc-3.612.128 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1274F9FF541F666C736E166928C0E15D32C86F707DBAF12423D9A362AC38169F` (archived with its PDB in `nlc_tools/builds/20261228_141614_1274f9ff`).
- **Status:** runtime pending. Round 6 of the poltergeist rework (`docs/POLTERGEIST_DESIGN.md` 11.23, as built: 11.24).
- **Mine under him:** sparks over gloves, watch and weapon until he is off it, rising grit, a burst out of the ground (`nlc_mine_sparks*`, `nlc_mine_grit_k`, `poltergeist_tingle.cpp`; `SNlcFx::hud`, drawn with the camera of the hands). The camper's mine is armed after 2 s.
- **Mines in mid-air:** they are laid on ground one can stand on, not on leaves or nets.
- **Dash:** along a curve that grows after him, faster (`nlc_dash_curve*`, `nlc_dash_still`, `nlc_dash_speed`).
- **Held zap:** 3.5 s, then it strikes where it last saw him (`nlc_zap_spot`).
- **Explosion in rain:** no dust, less smoke (`nlc_boom_wet`).
- **Saves:** a poltergeist that was fighting goes on after a load (brain block version 5; `nlc_ai_load_peace`). An older exe does not read the new part of such a save.
- **Console:** `nlc_polter_ai sparks`, `spot`, `curve`.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`; `shaders/r3/nlc_beam.ps`, `nlc_beam_hud.ps`, `particles_nlc_beam_hud.s`.

## nlc-3.612.127 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `635DCA7AF7300609772E56247D3FF322936BDDF463FB59C8B314D899382F86E6` (archived with its PDB in `nlc_tools/builds/20261228_130906_635dca7a`).
- **Status:** runtime pending. Round 5 of the poltergeist rework (`docs/POLTERGEIST_DESIGN.md` 11.21, as built: 11.22).
- **Electric, against cover:** a mine under him when he hides in one place (`nlc_camp*`), a full zap is held while he hides (`nlc_zap_hold`), it comes from another side (`nlc_ai_flank*`), with nothing to lift it tears a clod out of the ground (`nlc_clod*`).
- **Electric, defence:** jerks also after a hit on the core, while it throws and after a zap (`nlc_juke_hit`, `nlc_juke_acts`, `nlc_juke_after_zap`); a core hit costs 2 to 3 stones; the stones close up round a small hole during the zap, two hits break it off (`nlc_zap_tight`, `nlc_zap_hole`, `nlc_zap_break`).
- **Mines:** bullets set them off (`nlc_mine_shoot`).
- **Surge:** its line turns at a limited speed (`nlc_surge_turn`), the low flames stay lit and become the burning ground (`nlc_surge_one_fire`, `nlc_burning::SHow::bed`).
- **Explosion of the fire one:** torn flames, dust and small pieces of bent air instead of a ring; in rain drops and spray.
- **Calm aura:** livelier, own clock (`nlc_eye_calm`, `SNlcFxSoft`).
- **Exposed fire one:** exposed for good it hunts him beyond its ground, exposed for a time it leaves his sight (`nlc_ai_bare_hunts`, `nlc_ai_bare_hides`).
- **Fault fixed:** the glow of a dead body froze when the body came to rest.
- **Console:** `nlc_polter_ai do_camp`, `camp`, `clod`, `tight`, `hold`, `flank`.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`; `shaders/r3/nlc_eye.ps`.

## nlc-3.612.126 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `4E469739371627BF944A8BE73ECBC24984317B6A26D82802E4065F7ACB9E81F8` (archived with its PDB in `nlc_tools/builds/20261228_115521_4e469739`).
- **Status:** runtime pending. Round 4 of the poltergeist rework (`docs/POLTERGEIST_DESIGN.md` 11.19, as built: 11.20).
- **Hidden fire one, "hot eye":** a dark turning mist with a hole, a lens of bent air, the edge burns once it feels him; calm it does not hurt. `poltergeist_eye.cpp`, `SNlcFxSoft` in `nlc_fx.h`, keys `nlc_fire_eye`, `nlc_eye_*`, `nlc_heat_calm`. Bullets leave a ripple (`CBulletManager` reports those that pass).
- **Fireballs:** hover above it, thrown between surge and dash; the stream of a flamethrower burns away those in flight. Keys `nlc_ball*`, `nlc_ai_ball`, `nlc_ai_cost_ball`. Saved (brain save version 4, older saves load).
- **Surge:** leads him, low flames follow until 0.4 s before, wider, cleared by a jump of 0.5 m, two or three in a row, the ground burns 0.5 s later. The glowing crack now shows the dash. Keys `nlc_surge_lead`, `nlc_surge_again_k`, `nlc_surge_ground_late`.
- **Blow:** reaches 2.6 m with half a step (`nlc_blow_reach`, `nlc_blow_lunge`).
- **Electric:** rest of 1 s after hiding (`nlc_ai_rest`), no attack while its shell grows, stones fly home when a shield ends (`nlc_shield_home`), stays away with few stones (`nlc_ai_weak*`), jerk of 1.6 m.
- **Glow after death:** `nlc_dead_glow`. More constants are keys: `nlc_slip_room`, `nlc_zap_open_angle`, `nlc_boom_wave_late`, `nlc_boom_push_reach`.
- **Console:** `nlc_polter_ai do_ball`, `ball 0/1`. `r_nlc_cost` has a row "aura and fireballs".
- **Required game data of this build:** `creatures/m_poltergeist.ltx`; `shaders/r3`: `nlc_eye.ps`, `particles_nlc_eye.s`, `nlc_fx_bend.ps`; `scripts/sivol`: `sivol_actor_crit.script`, `sivol_polter_zap.script`.

## nlc-3.612.125 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `39FFA3C51BB8F86926F338D1899D4DC6AD04C147AFD7F75B943FF9962B0743D2` (archived with its PDB in `nlc_tools/builds/20261228_085951_39ffa3c5`).
- **Status:** runtime pending. Round 3 of the poltergeist rework (`docs/POLTERGEIST_DESIGN.md` 11.17, as built: 11.18).
- **Evasion, electric:** a jerk to the side when he keeps his aim on the core and shoots, a hop away from him within 6 m; its stones come 0.35 s late. `poltergeist_slip.*`, keys `nlc_juke*`, `nlc_hop*`, `nlc_slip_*`.
- **Guard far away:** the angle of his aim counts (`nlc_guard_angle`), averaged beyond 8 m.
- **Dash:** 16, 19 and 22 m/s by kind, ends up to 3.5 m behind him, keys `nlc_dash_*`.
- **Tells:** surge (it sinks, flares, a glowing crack runs along the lane, `nlc_surge_tell*`), zap (the shell opens and stands still, three hits on the core break it off, `nlc_zap_open`, `nlc_zap_break*`), mine (`nlc_mine_tell`).
- **Exposed bodies:** burnt with glowing cracks, or shining edges, for the whole exposure (`nlc_body_look`). The kind travels in `L_hotness.z` with the fading; a skin with `nlcGone` is also drawn in the emissive pass (`CBlender_deffer_model` element 4).
- **Explosion of the fire one:** suction, ball of fire, a wave that reaches him later with jolt and push, `nlc_boom_look`, `nlc_boom_wave`, `nlc_boom_push`, `nlc_boom_loose`. Damage unchanged.
- **Hidden fire one and dust:** `nlc_fire_compact`, `nlc_sense_dust_big`, `nlc_sense_dust_glow`, `nlc_sense_dust_haze`.
- **Console:** `nlc_polter_ai` has `do_juke`, `do_hop`, `juke`, `hop`, `do_zap`, `do_boom`; `sense N` starts from nothing. `r_nlc_cost` has rows for the dust and the bent air.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`; in `shaders/r3`: `nlc_gone_deffer.h`, `nlc_skin.h`, `nlc_skin_glow.vs`, `nlc_skin_glow.ps`.

## nlc-3.612.124 (2026-12-28)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `2CA67D4BA20B2F09FDB4DA35EA8C2A272A52E4AF657233C68F2FE63D235AF6D9` (archived with its PDB in `nlc_tools/builds/20261228_043751_2ca67d4b`).
- **Status:** runtime pending. Round 2 of the poltergeist rework (`docs/POLTERGEIST_DESIGN.md` 11, as built: 11.16).
- **Electric, throws:** aimed with a lead at where he is going, speed and pace by the size of the thing, only on a free line; keys `nlc_throw_*`.
- **Electric, guard and shield:** stones move between his aim and the core (`guard`), the shield closes without gaps, quicker, with small things of the room in it; keys `nlc_guard_*`, `nlc_shield_*`.
- **Stones by ground:** concrete or clods and field stones by the material under it; broken ones lie as rubble and are taken up again. `poltergeist_ground.*`, `poltergeist_model.h`.
- **Mines** replace the small discharges on the ground: under his feet while he runs, a pair across his way on a retreat; a bolt sets them off. Keys `nlc_mine_*`; `nlc_trap_*` are gone.
- **Fire, attacks:** surges in a row that leave burning ground, a dash of the hidden one through a free lane, surge and blow of the burning body. Surges no longer expose it. Blasts expose it for a time by their share of its health.
- **Burning ground:** `nlc_burning.*`, shared, for the flamethrower later.
- **Visible and hidden:** its body fades in 0.8 s (`IRenderVisual::nlcGone`, shaders `*_nlc_gone`), can be hurt meanwhile, throws no shadow while it lives, turns to him when it appears. The last discharge also comes on a killing blow from near (`CEntity::KillEntity` asks `CPoltergeist::nlc_not_yet`). Fire keeps the electric one in the open.
- **Picture:** flames that cover by day, bent air and rings of a blast (`nlc_fx().bends`, `nlc_fx_distort`), also in the picture of a true scope.
- **It senses you, electric:** dust, grit and pebbles rise round him, loose things tremble, one discharge in the dust when it has noticed him; `poltergeist_dust.*`, keys `nlc_sense_dust*`, `nlc_sense_things*`, `nlc_sense_lamps`. The edges of the picture are left to the fire one.
- **Lamps:** `nlc_lamps.h`, `CHangingLamp`: a beat of its own for every lamp in an emission and round the player when an electric poltergeist senses him; fires left out; section `[nlc_lamps]`, `level.nlc_lamps_emission(bool)`. A lamp no longer reads the PDA.
- **Console:** `nlc_polter_ai` has `do_mine`, `do_mines`, `do_dash`, `do_blow`, `do_last`, `guard`, `mine`, `dash`, `blow`, `lamps`.
- **Radiation around the player** (`docs/PLAYER_FEEDBACK_DESIGN.md` 5): `nlc_rad` in `RadioactiveZone.*`, the sum of the radioactive zones near him, inside and up to 20 m outside. Lua `level.nlc_rad_field`, `nlc_rad_expose`, `nlc_rad_carry`, `nlc_rad_reset`. The dose he takes is unchanged.
- **Geiger counter:** `CCustomDetectorSHOC::nlc_geiger_update`: single clicks at random moments, the rate follows that field and no longer distance or dose; one counter ticks, none without charge; two beeps when the dose passes a mark. Mutants and NPCs do not hear it. Needs `misc/nlc_geiger.ltx`, `sounds/detectors/nlc_click_*.ogg`.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`, `bind_stalker.script` (needs this exe), `meshes/monsters/nlc_polter_clods.ogf`, `textures/fx/nlc_polter_clods.dds`; in `shaders/r3`: `nlc_gone_deffer.h`, four `deffer_base*_nlc_gone.ps`, `nlc_fire_day.ps`, `nlc_fx_bend.ps`, `nlc_grit.ps` and their `particles_nlc_*.s`; and everything of nlc-3.612.123.

## nlc-3.612.123 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `B98EEE85665DC606994BF1DB37947D75C2BA339A99C06B8713DA4ADF4DD154A9` (archived with its PDB in `nlc_tools/builds/20261227_161348_b98eee85`).
- **Status:** runtime pending. The poltergeist rework (`docs/POLTERGEIST_DESIGN.md` 8c) and the flight of mutants (`docs/MUTANT_FLEE_DESIGN.md`).
- **Poltergeist AI:** `ai/monsters/poltergeist/poltergeist_brain.*`; keys `nlc_ai_*`. A shared budget of attacks, distance with a free line, memory, search, cover, territory, reaction to hits and grenades, noises before a fight. Its state only moves where the brain says; `CEnergyHolder` no longer hides or shows it.
- **Exposure:** on the ground on foot, `visible_immunities_sect`, second one for good, saved (old saves load). Hidden ones ignore anomalies.
- **Zap:** damage divided over the body (`nlc_zap_hit_profile`, `CActorBodyHealth::BeginZoneHit`); a lit grenade or a launcher round near the core goes off in the charge (`CGrenade::nlc_set_off`, `CExplosiveRocket::nlc_set_off`).
- **It senses you:** `poltergeist_sense.*`, pass `phase_nlc_sense`, values in `nlc_fx().sense`; keys `nlc_sense*`, console `nlc_polter_sense`.
- **Electric telekinesis:** `poltergeist_tele_fx.*`; key `nlc_tele_fx`, console `nlc_polter_tele_fx`. `r_nlc_cost` has a row for the sense pass.
- **Electric one, stones:** `poltergeist_shell.*`; keys `nlc_shell_*`, `nlc_shield_*`, `nlc_trap_*`, `nlc_last_*`. A shell with a core that can be hit through its gaps, a solid shield, its own stones as missiles, small discharges, a last one. Saved, `save_version` 2; old saves load. Everything shot at a hidden one hits stones or core, its unseen body no longer stops bullets.
- **Fire one:** `poltergeist_flame_thrower.cpp` rewritten, `poltergeist_fire.h`, `nlc_flames.h`; keys `nlc_surge*`, `nlc_low_*`, `nlc_feed*`, `nlc_fire_*`. A surge along the ground, seen for a moment after two of them, overfed by flames it explodes and burns in the open. The jets and their keys `flame_*` are gone. `save_version` 3; old saves load. While hidden only burn bullets find it, others fly through.
- **Its burns:** surge and explosion are divided over the body (`nlc_fire_hit_profile`, `CActorBodyHealth::BeginZoneHit`), the steady heat still costs all parts. `flamethrower.script` no longer kills a poltergeist.
- **Shared code for it:** `CBulletManager::SNlcHeld::part` / `axis`, `CPHStaticGeomShell::nlc_move`, `nlc_polter::blast` in `CExplosive::Explode`, launcher rounds burst on its stones.
- **Budget:** one that could do its shield or surge for 2 s gets the next points and the place (`CPolterBrain::waits`).
- **Option:** `nlc_polter_quality` st_opt_low / st_opt_medium / st_opt_high, Video, Advanced: only the lights of poltergeists, on high with shadows.
- **New:** console `nlc_polter_ai`; `CMonsterHome::nlc_outside`; `CBaseMonster::nlc_restr_fighting` is virtual; `squad_notify` takes no attack goal without an enemy.
- **Mutants, panic** (`docs/MUTANT_FLEE_DESIGN.md`): only enemies near and seen lately count, besides the target (`nlc_panic_enemy_ms`, `nlc_panic_enemy_dist`); a panic lasts at least `nlc_panic_hold_ms`.
- **Mutants, flight:** goes on when an anomaly is noticed or forgotten (`nlc_restr_keep_panic`); the best of 8 straight ways away from the enemy (`nlc_flee_*`); no run to random home points because the enemy is inaccessible; stuck three times with the enemy near, it attacks for 4 s. Log `~ [flee]`, key `flee_debug_log`.
- **Required game data of this build:** `shaders/r3/nlc_sense.ps`, `nlc_sense.s`, `meshes/monsters/nlc_polter_shell.ogf`, `flamethrower.script`, `bind_monster.script`, `creatures/m_poltergeist.ltx`, `misc/zone_hit_profiles.ltx`, `game_relations.ltx`, `m_boar.ltx`, `m_pseudodog.ltx` (all three in `creatures/`), `ui/ui_mm_opt.xml`, `ui_mm_opt_video_adv.script`, `ui_mm_opt_main.script`, `ui_st_mm.xml` (eng, rus), and everything of nlc-3.612.122. Scripts and config of the same work that do not need this exe: `sivol_polter_ring.script`, `ogse_signals_addons_list.script`, `gulag_labx18.script`, `se_respawn.script`, eight files in `config/scripts/amk/`.

## nlc-3.612.122 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `8D5EB7ABB9CF89F3C35A39E9CF295CD73C38FE8C8FDB57128C536B79534CC378` (archived with its PDB in `nlc_tools/builds/20261227_131141_8d5eb7ab`).
- **Status:** runtime pending (`docs/POLTERGEIST_DESIGN.md` 8, step 1).
- **Tell of the zap:** arcs keep a least width on the screen, feelers reach for the player, stronger light, ticks carry 5-35 m.
- **New:** `level.nlc_polter_charge()`, 0..1, for the watch. A log line when the heat of a fire one starts.
- **Required game data of this build:** `he_watch_status.script` (needs this exe), `sivol_polter_zap.script`, and everything of nlc-3.612.121.

## nlc-3.612.121 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `8363768D0B7986FA0100AEFA41934B49EDF844FCAC3756639821B8CEBD3933CA` (archived with its PDB in `nlc_tools/builds/20261227_124639_8363768d`).
- **Status:** runtime pending (`docs/POLTERGEIST_DESIGN.md` 8, step 1).
- **Poltergeist, zap and heat:** `ai/monsters/poltergeist/poltergeist_strike.*`; keys `nlc_zap_*`, `nlc_heat_*` in `[m_poltergeist_e]`. A zap charges 1-1.8 s, reaches 15 m, needs a free line; heat within 5 m. No engine aura any more (config).
- **Insulation:** `CActor::nlc_insulated`, `nlc_shock_protection`, suit key `nlc_insulated`. An insulated player gets the zap without a bone: no stop, no broken sprint. Body health puts every zap on the torso.
- **`nlc_fx()`** is emptied once a frame by `nlc_polter::on_frame`; arcs shared in `nlc_arcs.h`.
- **Test shell:** its stones no longer snap round.
- **Required game data of this build:** `creatures/m_poltergeist.ltx`, `misc/all_outfits_nlc.ltx`, `sivol_polter_zap.script`, `sivol_hit_shock.script`, `sivol_critical_malfunction.script`, `sivol_emp_config.script`, `sivol_actor_crit.script`, `bind_monster.script`, and everything of nlc-3.612.120.

## nlc-3.612.120 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `A18A63F1ED26FB117F035F708EBC99455BA151CF84D9A8E2FAA617886109B687` (archived with its PDB in `nlc_tools/builds/20261227_114414_a18a63f1`).
- **Status:** runtime pending (`docs/POLTERGEIST_DESIGN.md` 8, step 0).
- **Cost log:** console `r_nlc_cost <seconds>` (`Layers/xrRender/Debug/nlcCost.*`): frame times and the graphics card and processor time of tagged effects, one block in the log. Tags: `IRenderable::nlc_cost`, `IRender_Light::nlc_cost`; Burner particles and lights have one. Off: nothing is measured.
- **Ribbons and flames that code moves:** `xr_3da/nlc_fx.h`, `phase_nlc_fx` after the particles.
- **Test effects:** console `nlc_polter_test` (stone shell, flame stream, arc). No monster, no damage; not in a save.
- **Also:** `IRenderable::nlc_no_shadow`; `CROS_impl::update` no longer needs a renderable to be a `CObject`.
- **Required game data of this build:** `shaders/r3/nlc_stream.ps`, `nlc_beam.ps`, `particles_nlc_stream.s`, `particles_nlc_beam.s` (loaded at every start), `meshes/monsters/nlc_polter_shell.ogf` (only the test), and everything of nlc-3.612.119.

## nlc-3.612.119 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `E43A78EF6D5B9103603D890BCE6E81194EA9236E48B2BB9A3447DC2C7D5D5F6F` (archived with its PDB in `nlc_tools/builds/20261227_085605_e43a78ef`).
- **Status:** runtime pending (`docs/ANOMALY_VISUALS_DESIGN.md` 5.36).
- **Torch beam:** `nlc_ptcl_torch1.w` = brightness now, `nlc_ptcl_torch2.w` = 1 / tan of the half cone the scripts have set (`CTorch::SetAngle`); before, a fixed 90 degree cone. The indirect light keeps the model's cone.
- **Required game data of this build:** `shaders/r3/nlc_torch_beam.h`, `nlc_kisel_torch.h`, `nlc_particle_ps.h`, `nlc_ice_gloss.ps`, `nlc_tendril.ps`, `ssfx_haze.h`, `effects_rain.ps`, `nlc_bubble*.ps`, `particles_nlc_bubble_kisel_*.s`, `particles/nlc/kisel_*.pe`, `particle_light.ltx`, and everything of nlc-3.612.118.

## nlc-3.612.118 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `96364180004FF3680402A8EC9DBBFFE2FDCE121A7C63128C5A594595B18DE17A` (archived with its PDB in `nlc_tools/builds/20261227_082014_96364180`).
- **Status:** runtime pending (`docs/ANOMALY_VISUALS_DESIGN.md` 5.36).
- **Prints out of a Kisel:** `xr_3da/nlc_prints.h`, `phase_nlc_prints`, left by `CStepManager::fire_step` while the film sticks; `[nlc_prints]` in `misc/nlc_acids.ltx`.
- **Kisel in the player's torch:** shader constant `nlc_kisel_glow` (`torch_film`).
- **Controller's decoy:** fades like a psy phantom instead of the old particles.
- **Required game data of this build:** `shaders/r3/nlc_print.s`, `nlc_print.ps`, `nlc_kisel_torch.h`, `nlc_film_dim.ps`, `misc/nlc_acids.ltx`, `sivol_controller_psy.script`.

## nlc-3.612.117 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `B79338B7D530FD79383E61471E52FC8D992745BFE9ED390647722EF6218B460E` (archived with its PDB in `nlc_tools/builds/20261227_065314_b79338b7`).
- **Status:** runtime pending (`docs/ANOMALY_VISUALS_DESIGN.md` 5.35).
- **Figure in a Matrix:** stays `matrix_figure_time` s, comes and fades softly instead of a blink.
- **Required game data of this build:** `shaders/r3/nlc_lens.ps`, `misc/nlc_lens.ltx`, and everything of nlc-3.612.116.

## nlc-3.612.116 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `98617DB3194B4D037C31089751742D9AB6E32759A3ADE0DF6DDBF58BF4828404` (archived with its PDB in `nlc_tools/builds/20261227_063602_98617db3`).
- **Status:** runtime pending (`docs/ANOMALY_VISUALS_DESIGN.md` 5.35).
- **Afterimage of a phantom:** what the weapon covers is made up from the world's colours before the HUD; random duration (`afterimage = from,to`); four kept pictures.
- **New:** `level.nlc_phantom_tell(obj, k)`, a phantom slips apart for a moment (`phantom_tell`).
- **Matrix:** `level.nlc_matrix_mask(k)`, drains harder, `matrix_letgo`, `matrix_echo` (EFX echo slot, `psSoundMatrixEcho`).
- **Required game data of this build:** `shaders/r3/nlc_ghost.s`, `nlc_ghost.ps`, `nlc_ghost_keep.ps`, `nlc_ghost_tell.ps`, `nlc_ghost_world.h`, `nlc_lens.s`, `misc/nlc_lens.ltx`, `sivol_psy_phantoms.script`, `sivol_controller_psy.script`, `sivol_anom_effects.script`.

## nlc-3.612.115 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5728846F0F191CD85F4B830C366C7CD1DA94920520C7826661E0D5C3970A8C3A` (archived with its PDB in `nlc_tools/builds/20261227_055124_5728846f`).
- **Status:** runtime pending (`docs/ANOMALY_VISUALS_DESIGN.md` 5.34).
- **Matrix:** drains the actor's psy health all the time instead of hitting him; `misc\nlc_lens.ltx` `matrix_drain`, `matrix_drain_edge` (0,0,0 = hits). Others are hit as before.
- **Renderer:** the afterimage of a phantom fades like a memory; three kept pictures; one log line `[phantom]` per vanishing.
- **Required game data of this build:** `shaders/r3/nlc_lens.s`, `nlc_ghost.ps`, `misc/nlc_lens.ltx`, `misc/zone_telepatic.ltx`, `sivol_psy_phantoms.script`.

## nlc-3.612.114 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `7F93566DA948578B2409D8D3547A355BAE42DC9F606DF94A9AD81010A61EDF8E` (archived with its PDB in `nlc_tools/builds/20261227_051629_7f93566d`).
- **Status:** runtime pending. Matrix outline, afterimage of psy phantoms, wheel of the raised watch (`docs/ANOMALY_VISUALS_DESIGN.md` 5.33).
- **Renderer:** `nlc_ghost.ps` (elements 2 and 3 of `nlc_lens.s`): the shape of a phantom that is gone, cut out of a kept picture by its depth. Matrix: uneven outline per zone, one clock for the figure. `misc\nlc_lens.ltx`: new `matrix_figure_weak / _average / _strong`, `afterimage`; `matrix_figure` and `matrix_figure_pause` are gone.
- **Script API:** `level.consume_wheel()`, `level.nlc_afterimage(obj)`, `level.nlc_afterimage_kept(id)`.
- **Phantoms** (`nlc_set_phantom`): their death or a hit on them changes no relations, is reported to no mates and leaves no corpse alarm.
- **Monsters:** catches of one zone within 1 s count once for the pack.
- **Required game data of this build:** `shaders/r3/nlc_lens.ps`, `nlc_lens.s`, `nlc_ghost.ps`, `misc/nlc_lens.ltx`, `sivol_psy_phantoms.script`, `he_watch_display.script`, `bind_monster.script`, `xr_motivator.script`, `sounds/monsters/nlc_phantom_gone_1..3.ogg`.

## nlc-3.612.113 (2026-12-27)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `BB94B4A544322AE500EB966C4BB52C4789B531ECDB410A3343254EF03BC045C9` (archived with its PDB in `nlc_tools/builds/20261227_042757_bb94b4a5`).
- **Status:** runtime pending. New looks of Flytrap and Matrix, attention of mutants in a fight, pack memory (`docs/ANOMALY_VISUALS_DESIGN.md` 5.32).
- **Renderer:** `phase_nlc_lens` (`nlc_lens.s`, `nlc_lens.ps`, `nlc_lens_keep.ps`): zones that only bend the finished picture, after the anti-aliasing. Zone keys `nlc_lens = flytrap | matrix`, `nlc_lens_tier`; numbers in `misc\nlc_lens.ltx`. Console `nlc_lens` 0 / 1, `nlc_lens_info`.
- **Monsters:** chance to notice an anomaly in a fight = danger + (1 - danger) x attention x how well it is seen: new keys `nlc_fight_attention` (creature), `monster_fight_danger`, `monster_calm_attention` (zone). The mates of a caught mutant avoid the zone longer with every catch (12, 24, 48 s x `monster_memory_k`).
- **Zones:** the Greedy has a sound of its own for a caught bolt (`snatch` in `[greedy_sounds]`).
- **Script API:** `level.nlc_lens_reload()`.
- **Required game data:** the three shader files, `misc\nlc_lens.ltx`, `misc\zones.ltx`, `misc\zone_*.ltx`, `creatures\m_*.ltx`, `sounds\anomaly\nlc_greedy`.

## nlc-3.612.112 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `621BF153A4A7E29C8C21965C818F7DC4B5522820DFFA5FABEAE76086E4723ACD` (archived with its PDB in `nlc_tools/builds/20261226_095058_621bf153`).
- **Status:** runtime pending. Sounds of the Greedy (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22, batch 6).
- **Zones:** `CNlcGreedy` plays its own sounds, section `[greedy_sounds]` of `misc\nlc_greedy.ltx` (files and volumes, read again by `level.nlc_tendrils_reload`): breath at rest, notice, grab, heaves, roar while it holds, cut, gulp, body sucked dry, spit, full.
- **Script API:** `level.nlc_greedy_sound(id, name)`.
- **Required game data:** `sounds\anomaly\nlc_greedy`, `misc\nlc_greedy.ltx`, `misc\zone_greedy.ltx`, `binders\bind_greedy.script`.

## nlc-3.612.111 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `2CE3B8226F705F61AB48F5196CAE878BDBFAB427F5CDC9B4C8D69D5ADB5E16F6` (archived with its PDB in `nlc_tools/builds/20261226_090335_2ce3b822`).
- **Status:** runtime pending. Balance of the Greedy (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22, batch 5).
- **Creatures:** new keys `nlc_fight_notice` and `nlc_fight_notice_<kind>`: the chance to notice an anomaly in a fight; the kind is the zone's new `monster_notice_kind`. `nlc_greedy_hold` takes one number or three (weak, average, strong); new `nlc_greedy_bite`.
- **Zones:** `misc\nlc_greedy.ltx`: new `pause` (after the player has cut all strands) and `meal` (x a body's share).

## nlc-3.612.110 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `D9AE0D37FCDE70DD2D3C922264455478F23E7A840BCC0CB616D8EE9D77BA76D3` (archived with its PDB in `nlc_tools/builds/20261226_080600_d9ae0d37`).
- **Status:** runtime pending. The Greedy after the test of .109 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22, batch 4).
- **Zones:** a thing that does not get on slides through everything into the hole; the nearest Greedy takes it; a strand snatches a flying bolt; cut pieces of strands stay. `misc\nlc_greedy.ltx`: `bite` is now health per second; new `odds`, `lose`, `bolts`, `pieces`.
- **Creatures:** held mutants may not get away (`nlc_greedy_lost`) and are eaten; species without `stand_drag_0` struggle with their back to the hole (`nlc_grip_clip`, `nlc_grip_rate`).
- **Required game data:** as nlc-3.612.109, and `creatures\m_bloodsucker.ltx`, `m_chimera.ltx`, `m_controller.ltx`.

## nlc-3.612.109 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `35946F69591B2F9441ED9C34AAAC57660C14356ABFC0C6213647B9E9AA075C58` (archived with its PDB in `nlc_tools/builds/20261226_071643_35946f69`).
- **Status:** runtime pending. The Greedy takes mutants and bodies, new look (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22, build 3).
- **Zones:** living mutants are held and tear loose (`CBaseMonster::nlc_grip*`), small bodies are swallowed, large ones and stalkers sucked dry. A pulled thing passes through characters (`CPhysicsShell::nlc_pass_characters`). `misc\nlc_greedy.ltx`: `still` takes `hybrid`; new `color_dark`, `color_light`, `gloss`, `glow`, `glow_color`, `tough`, `mobs`, `bite`, `bodies`, `body_time`; `choose` is read by the engine too.
- **Creatures:** new keys `nlc_greedy_hold`, `nlc_greedy_meal`, `nlc_drag_pace`. A mutant's body that Kisel or a Greedy leaves whole can be searched again.
- **Player:** the knife meets strands along the way of the blade; slash 1, stab 2 against `tough`.
- **Renderer:** strands matt, their cracks glow while they hold something (one more vertex attribute); a dry kind of dissolving body (`L_hotness.z` + 1000).
- **Script:** `level.nlc_greedy_meal(id)`.
- **Required game data:** `misc\nlc_greedy.ltx`, `misc\zone_greedy.ltx`, `creatures\m_*.ltx` (12 files), `shaders\r3\nlc_tendril.{h,ps,vs}`, `nlc_eaten.h`, `nlc_eaten_deffer.h`, `bind_greedy.script`, `amk_anoms.script`, `sivol_anom_effects.script`, `string_table_enc_zone.xml` (eng, rus). Engine, shaders and scripts belong together.

## nlc-3.612.108 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `173BA551039341ED65ED0183C8ECFC6B93424F97C8C03D70761BF9CC47F5ABD5` (archived with its PDB in `nlc_tools/builds/20261226_055427_173ba551`).
- **Status:** runtime pending. The Greedy grabs, drags and eats (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22, build 2); only the player and things.
- **Zones:** `CNlcGreedy` (`xrGame/NlcGreedy.*`): strands wind round his legs, heaves drag him to the middle, things that lie there are pulled into the hole. New keys in `misc\nlc_greedy.ltx`: `still` (tendrils at rest do not move), `arms`, `reach`, `notice`, `drag`, `weight`, `squeeze`, `mouse`, `regrow`, `numb`.
- **Player:** a stroke of the knife cuts a strand; numb legs (no sprint, slower) after it lets go; a squeeze opens no wound and does not stop him.
- **Script:** `level.nlc_greedy_grip(id)`, `nlc_greedy_middle(id)`, `nlc_greedy_offer(id, thing, whole, keep)`, `nlc_greedy_eaten(id)`, `nlc_greedy_calm(bool)`.
- **Required game data:** `misc\nlc_greedy.ltx`, `scripts\binders\bind_greedy.script`, `scripts\amk\amk_anoms.script`, `scripts\sivol\sivol_psy_vision.script`, `string_table_enc_zone.xml` (eng, rus). The scripts need this engine.

## nlc-3.612.107 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1BF2EE2F6AD6C487693A77B2FA4E33A6407F99E64103CA355C4FE2397EFDB980` (archived with its PDB in `nlc_tools/builds/20261226_045002_1bf2ee2f`).
- **Status:** runtime pending. The Greedy of .106 was invisible (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22).
- **Zones:** `nlc_tendrils`, `nlc_grass_tug` and `nlc_grass_rest` are read also for a zone without `nlc_beat_particles`; before, the Greedy never got its tendrils. Log line `~ [tendrils] <zone>: [section]`.
- **Required game data:** as nlc-3.612.106.

## nlc-3.612.106 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `A293EECE43DC3CD0655B1DCAD395987BD3602FC68BC747D4582C7154DCFA377B` (archived with its PDB in `nlc_tools/builds/20261226_043623_a293eece`).
- **Status:** runtime pending. The Greedy at rest: tendrils, hole and dead ground (`docs/ANOMALY_VISUALS_DESIGN.md` 5.22, build 1).
- **Zones:** keys `nlc_tendrils` (a section of `misc\nlc_greedy.ltx`) and `nlc_grass_rest`; `CNlcTendrils` measures ground, walls and steps by rays and moves the tendrils (`xrGame/NlcTendrils.*`). A zone with tendrils is updated within 50 m also while it is switched off.
- **Renderer:** two new passes, `phase_nlc_tendrils_ground` (before the lighting) and `phase_nlc_tendrils` (before the forward pass), also in the scope picture (`r4_rendertarget_phase_nlc_tendrils.cpp`).
- **Script:** `level.nlc_tendrils_reload()`, `level.nlc_tendrils_hide(id, bool)`. **Console:** `nlc_tendrils` 0/1, `nlc_tendrils_info`.
- **Required game data:** `shaders\r3\nlc_tendril*`, `misc\nlc_greedy.ltx`, `misc\zones.ltx`, `misc\zone_greedy.ltx`, `scripts\binders\bind_greedy.script`, `scripts\sivol\sivol.script`. The scripts need this engine.

## nlc-3.612.105 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `61559203226EABB4C621B051F9359D36316ABCBCC6C5B2D1A53045D0C80AF3B7` (archived with its PDB in `nlc_tools/builds/20261226_025423_61559203`).
- **Status:** runtime pending. Sleeping anomalies, clearer resting grass of the Whirligig, a Springboard throws a charging mutant (`docs/ANOMALY_VISUALS_DESIGN.md` 5.29, 5.30).
- **Zones:** new state "asleep" (`CCustomZone::nlc_sleep`, script `obj:nlc_anomaly_sleep(0 .. 1)`): switched off like by `disable_anomaly`, but the traces stay and come back to life with the value; `enable_anomaly` arms it, `disable_anomaly` takes the traces away. Keys `nlc_trace_particles`, `nlc_trace_grass_particles` (always there), `nlc_sleep_particles`, `nlc_sleep_gap`. A zone that is switched off lets its bent grass get up.
- **Particles:** `IParticleCustom::nlc_set_tall`; `SNlcSwarmState::asleep`.
- **Grass:** `benders_map.cs`: shape of the swirl at rest, `floor( dir.z ) / 32`.
- **Required game data:** `shaders\r3\benders_map.cs`, `scripts\sivol\sivol_tide.script`, `misc\nlc_whirl.ltx`, `misc\zone_witchesgalantine.ltx`, `misc\zone_breathe.ltx`, `particles\nlc\electra_*_scorch*`, `electra_*_sleep*`, `sleep_dust.pg`. The script needs this engine.

## nlc-3.612.104 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `A65D64F0154B7AD6956C6872791A7E9CD0EB6FAB42A95FDFB91408220E83C11A` (archived with its PDB in `nlc_tools/builds/20261226_022817_a65d64f0`).
- **Status:** runtime pending. Resting grass of the Whirligig, charge past a target at the edge of an anomaly, boars in the strong Whirligig (`docs/ANOMALY_VISUALS_DESIGN.md` 5.29).
- **Zones:** `CMincer` with `nlc_whirl` moves its grass itself all the time (`nlc_whirl_grass_rest`, key `rest`); the standard bender of the zone is no longer used there. A mutant in its running attack can be lifted, the attack is cut (`CBaseMonster::nlc_throw`, `cuts_charge`).
- **Charge (`CControlRunAttack`):** the way must be clear of anomalies only up to 1 m before the target; no line ends more than 1 m short of the target, else there is no charge and the next try waits 4 s; a shortened charge ends when its way is over (not before 65 % of the clip, after the hits).
- **Required game data:** `misc\nlc_whirl.ltx` (`rest`; `heavy = 0.75` in the strong one).

## nlc-3.612.103 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0F5F211A4ED984B20718595606185EB2F3BD65803764AF7CE9DCB1DE5DBE79F7` (archived with its PDB in `nlc_tools/builds/20261226_014109_0f5f211a`).
- **Status:** runtime pending. The Whirligig's swarm by ground: grit, chips and a few leaves on concrete and asphalt (`docs/ANOMALY_VISUALS_DESIGN.md` 5.28).
- **Zones:** `CMincer::nlc_swarm_show` takes the variant for the ground (`nlc_ground_fx`), as the idle and blowout particles do.
- **Required game data:** `misc\zone_mincer.ltx`, `particles\nlc\whirl_*_hard.*`, `whirl_*_asph.*` (52 files).

## nlc-3.612.102 (2026-12-26)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `CA7BC53A693FE5C52123A3C524C0ABAFB2D65C1E250A72CE418A3AF3FB1ECB1D` (archived with its PDB in `nlc_tools/builds/20261226_013000_ca7bc53a`).
- **Status:** runtime pending. Whirligig: mutants of any size go limp in the air, harder pull on them, stalkers left out of the pull, struggle by changing keys, swirling grass (`docs/ANOMALY_VISUALS_DESIGN.md` 5.28).
- **Zones:** `CMincer`: a mutant raised by 1 m dies and its ragdoll is led round the middle (`CTeleWhirlwindObject::nlc_lead`); jumps through the inner part are caught; one log line for every mutant in reach. `misc\nlc_whirl.ltx`: new `lift_from_mutants`, `lift_mass` is gone, keys and mouse count half each. `nlc_carry_*` (bolts) of `zone_mincer.ltx` are back, without sound.
- **Creatures:** section key `nlc_whirl_lift` (default true): false = held on the ground, never lifted.
- **Bodies:** the burst throws a whole body by its own mass, so light ones with a heavy ragdoll fly too.
- **Player:** `CActor::m_nlc_key_changes`, `m_nlc_keys_held`.
- **Shaders:** `benders_map.cs`: a zone can lay the grass in an uneven swirl (`dir.y` between -60 and -10).
- **Required game data:** `misc\nlc_whirl.ltx`, `misc\zone_mincer.ltx`, `creatures\m_chimera.ltx`, `creatures\m_pseudodogfrend.ltx`, `shaders\r3\benders_map.cs`.

## nlc-3.612.101 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `86C7FF3D2DAFF1544F3373883B5C638DA6717BF1A1A6C3599BA49CECAE263160` (archived with its PDB in `nlc_tools/builds/20261225_223300_86c7ff3d`).
- **Status:** runtime pending. Whirligig: the struggle fills a bar, light mutants are lifted too, whoever it kills is torn at once, leaves only come from the ground (`docs/ANOMALY_VISUALS_DESIGN.md` 5.27).
- **Zones:** `misc\nlc_whirl.ltx`: new `lift_time`, `lift_mass`, `struggle_time`, `struggle_sag`, `enough`, `deadly`, `breaks_loose`, `burst`, `burst_mutants`, `loose`, `shake`; `struggle_mouse` is degrees/s now; `struggle`, `slip`, `burst_far` are gone. The keys `nlc_carry_*` (bolts) of `zone_mincer.ltx` are gone. `CCustomZone::nlc_hit_guarded`: a zone without the one-shot guard can let it count for a hit.
- **Mutants:** `CBaseMonster::nlc_throw_on`: a carried one flies on by itself.
- **Player:** `CActor::m_nlc_mouse_turn` (degrees the mouse has turned the view), trembling in `nlc_air_view`, death kind `eTorn`.
- **Particles:** `[nlc_swarm] lie`: pieces that always lie below; the swarm takes its new ones from the ground.
- **Script:** the engine asks `params.speed_line()` for the log.
- **Required game data:** `misc\nlc_whirl.ltx`, `misc\zone_mincer.ltx`, `scripts\params\params.script`, `particles\nlc\whirl_*_leaf.pe`, `whirl_average_wood.pe`, `whirl_strong_wood.pe`, `whirl_strong_stone.pe`.

## nlc-3.612.100 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `BFB9BD28D6F83E9268241EB39E2925287EC152DA0A51902B03A90014D7C9C16A` (archived with its PDB in `nlc_tools/builds/20261225_212755_bfb9bd28`).
- **Status:** runtime pending. The Whirligig lifts the player and carries him round (`docs/ANOMALY_VISUALS_DESIGN.md` 5.26).
- **Zones:** `CMincer::nlc_air_*`: lift, struggle with movement keys and mouse, burst in the air; keys `mutants`, `lift*`, `turn`, `hold`, `struggle*`, `slip`, `look`, `lean`, `drag`, `burst_far`, `hurl`, `land`, `land_free` in `misc\nlc_whirl.ltx`; `throw`, `throw_land` are gone.
- **Player:** `CActor::nlc_air_view` (slower look, leaning view), `m_nlc_mouse` (counts of the mouse).
- **Script:** the engine calls `sivol_anom_effects.whirl_burst(id, distance, radius)` and asks `sivol_anom_effects.whirl_view()`.
- **Required game data:** `misc\nlc_whirl.ltx`, `misc\zone_mincer.ltx`, `misc\zone_hit_profiles.ltx`, `scripts\sivol\sivol_anom_effects.script`, `anims\camera_effects\nlc_whirl_slam.anm`.

## nlc-3.612.99 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9060B96C1604AE14AB7BBAAD8B5814C1D027E1270C76E769F09057C8E78ADC44` (archived with its PDB in `nlc_tools/builds/20261225_203256_9060b96c`).
- **Status:** runtime pending. Whirligig: the burst throws the player, the pull grows, running log (`docs/ANOMALY_VISUALS_DESIGN.md` 5.25).
- **Zones:** the Springboard's flight planning moved to `CCustomZone`; the Whirligig uses it for the player (`throw`, `throw_land`, `grow` in `misc\nlc_whirl.ltx`).
- **Log:** `[whirl_live]`: pull, real speed and commanded speed while a Whirligig draws the player.
- **Required game data:** `misc\nlc_whirl.ltx`, `misc\zone_mincer.ltx`, `misc\nlc_log.ltx`.

## nlc-3.612.98 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `65A1FA902D52764B2413472961562498B3D63AE3595EFA770FBBEE6855B9CA90` (archived with its PDB in `nlc_tools/builds/20261225_200145_65a1fa90`).
- **Status:** runtime pending. Whirligig: sprinting against it works, burst in two sounds (`docs/ANOMALY_VISUALS_DESIGN.md` 5.24).
- **Player movement:** while a Whirligig draws the player (`nlc_pulled`), the inertia stage does not limit the commanded speed by the real one.
- **Zones:** new key `nlc_burst_sound`: a second sound at `blowout_explosion_time`.
- **Required game data:** `misc\nlc_whirl.ltx`, `zone_mincer.ltx`, `sounds\anomaly\nlc_whirligig\blast_*`, `wave_*` (new).

## nlc-3.612.97 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `772553604CD8759F6E9FA40CCC6C376F84DC4AE2927E11995C34AF102D3F7214` (archived with its PDB in `nlc_tools/builds/20261225_052301_77255360`).
- **Status:** runtime pending. The Whirligig draws in in surges and from beyond its edge (`docs/ANOMALY_VISUALS_DESIGN.md` 5.23).
- **Whirligig:** key `nlc_whirl` names a section of `misc\nlc_whirl.ltx` (`SNlcWhirl`); without it a zone of this class pulls as before. Lua: `level.nlc_whirls_reload()`.
- **Movement:** `CPHMovementControl::nlc_pull`: a steady pull that also moves creatures on their path. `CActor::nlc_strain`: walking costs more stamina for a moment.
- **Swarm particles:** `SNlcSwarmState::wide`, `surge`: leaves come in over the ground from farther out.
- **Required game data:** `misc\nlc_whirl.ltx` (new), `zones.ltx`, `zone_mincer.ltx`, `nlc_log.ltx`, `sivol.script`.

## nlc-3.612.96 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `C73F19922EAEB4BE9C0A8B9490716BA58AC14F11EE0621D0D42B120E91C1E6F0` (archived with its PDB in `nlc_tools/builds/20261225_044226_c73f1992`).
- **Status:** runtime pending. Glass of the watch, Snezhnaya in the rain, wind on its fog (`docs/ANOMALY_VISUALS_DESIGN.md` 5.11g).
- **HUD:** the glass of the watch (`model_hud_glass`) is drawn after all pieces of its display. Its case takes the rime of the player's hands, the display and the glass do not (`dxRender_Visual::nlc_set_eaten`).
- **Snezhnaya:** rain leaves clear ice on it (`CMosquitoBald::nlc_ice_glaze_update`, to the shader through `nlc_set_touch`); its fog is up to 1.3 x thicker in rain.
- **Required game data:** `nlc_watch_glass.h`, `nlc_watch_glass.vs`, `nlc_bead.ps`, `particles_nlc_bead.s` (new), `ssfx_hud_glass.ps`, `model_hud_glass.s`, `he_watch_common.h`, `models_watch_ui.*`, `model_clock.ps`, `model_blood_icon.ps`, `nlc_ice.h`, `ssfx_haze.h`, `system.ltx`, `ogsr_shaders_control.script`, `sivol_chill.script`, `particles\nlc\ice_*`.

## nlc-3.612.95 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5752BA227483AC1ABC0D6497E8C9882A76149024C1B66AB213846D86957EEE4C` (archived with its PDB in `nlc_tools/builds/20261225_035107_5752ba22`).
- **Status:** runtime pending. Fruit punch gas, bolts in acid, Snezhnaya in the rain (`docs/ANOMALY_VISUALS_DESIGN.md` 5.11f).
- **Gas:** its reach is measured once per place in 8 directions (`CCustomZone::nlc_gas_measure`): it ends softly at walls, steps and edges, haze (`haze_p12`, `haze_p13`) and sprites (`nlc_ptcl_out`, `nlc_ptcl_out2`, `IParticleCustom::nlc_set_reach`) alike. Log line `~ [gas]`.
- **Ground plane of zones (`nlc_ground_measure`):** a hard floor that is level around the middle stays level beside stairs or an edge.
- **Bolts in acid:** key `nlc_bolt_melt_time` (seconds from the touch) replaces `nlc_bolt_melt` (number of discharges). A bolt in flight is never dissolved. What is not alive is heard when it touches the pool, not when it enters the zone.
- **Snezhnaya in the rain:** `nlc_ice_rain` (damage and chill), `nlc_ice_rain_cold` (points of cold for creatures); none under a roof.
- **Required game data:** `nlc_gas_reach.h` (new), `ssfx_haze.h`, `nlc_gas.ps`, `nlc_particle_ps.h`, `anomaly_haze.ltx`, `zone_buzz.ltx`, `zone_sakbuzz.ltx`, `zone_ice.ltx`, `sivol_rain.script`, `sivol_chill.script`, `sivol_anom_effects.script`, `particles\nlc\punch_gas_*`.

## nlc-3.612.94 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `3B15DEEE2B97F4280169161C7A00430406B06825EFA829646D746F65D9F641CD` (archived with its PDB in `nlc_tools/builds/20261225_023621_3b15deee`).
- **Status:** runtime pending. Camera, anomalies, boar charge (`docs/ANOMALY_VISUALS_DESIGN.md` 5.11d).
- **Camera:** looking straight down no longer flips to the sky when an effect or the recoil pushes the view past its lower limit. The pitch was turned by a whole circle first and then clamped at the wrong end (`nlc_unwind_pitch` in `CameraBase.h`; first person, actor cameras, `EffectorShotX`).
- **Charge (`CControlRunAttack`):** noticing or forgetting a zone no longer takes the way away in mid-charge (`nlc_rolling`); a lost line is built anew once; a shortened line is run slower instead of finishing long before the clip. Log lines `~ [charge]`.
- **Fruit punch:** haze shape `gas` (4): a torn low layer with wisps, lit from the pool, thrown apart by an explosion. Without haze: effects with the section `[nlc_fumes]` (wind, light from the pool).
- **Kisel's film** on mutants and the player's visible body: body shader kind `nlcWet`, `CCustomMonster::nlc_wet_*`, key `look` in `nlc_acids.ltx`. Rime wins over it.
- **Rime on what the player holds** (`attachable_hud_item`), as on the hands.
- **Zones:** `nlc_touch_sounds`, `nlc_touch_sound_gap`: varied contact sounds with a pause. Rain on Snezhnaya (`nlc_rain_particles`): drops freeze, a clear coat on the crust.
- **Required game data:** `ssfx_haze.h`, `nlc_gas.ps`, `particles_nlc_gas.s`, `nlc_particle_ps.h`, `nlc_ice_gloss.ps`, `*_nlc_wet.*`, `anomaly_haze.ltx`, `particle_light.ltx`, `nlc_acids.ltx`, `nlc_log.ltx`, `zone_buzz.ltx`, `zone_sakbuzz.ltx`, `zone_ice.ltx`, `particles\nlc\punch_gas_*`, `particles\nlc\punch_*_gas*`, `particles\nlc\ice_*_rain*`, `sounds\anomaly\nlc_kisel\*`.

## nlc-3.612.93 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `262C2FCB947218A0236C4843E0512C1580598091F474E942CC48620D07CAED8B` (archived with its PDB in `nlc_tools/builds/20261225_014344_262c2fcb`).
- **Status:** runtime pending. Anomalies, acids and Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.11c).
- **Health bar:** `DisplayHealth` counts head and torso from their death thresholds: 0 on the bar is death. Display only. Lua `body_health.display()`.
- **Fruit punch:** its aura takes health without opening wounds (`level.nlc_acid_breath(share, wear)`); its gas drifts and leans with the wind (`haze_p11`, haze shape 1).
- **Rime on the player:** `level.nlc_actor_rime(share, melts)`, `CActor::nlc_rime`, `player_hud::nlc_rime_update`, `CCustomMonster::nlc_body_rime`: hands, sleeves and the visible body. The watch stays clear.
- **Mutants and Kisel:** in a fight they may overlook it (`nlc_is_acid`, `SAnomalyInfo::acid`), the first bite of a visit teaches the mutant and its pack; calm ones notice every one. `mobs_bite` in `nlc_acids.ltx`.
- **Particles:** a group whose effects all start later (Time0) has a place from its first frame; before, it counted as out of view and started up to 1.5 s late.
- **Required game data:** `ssfx_haze.h`, `deffer_grass.vs`, `nlc_frosted_deffer.h`, `models_selflight_det_3_nlc_frosted.s`, `nlc_acids.ltx`, `zone_sakbuzz.ltx`, `sivol_anom_effects.script`, `sivol_chill.script`, `sivol_hand_status.script`, `sivol_body_text.script`, `particles\nlc\punch_*_crown*`, `sounds\anomaly\nlc_kisel\*`, `sounds\anomaly\nlc_buzz\splash.ogg`.

## nlc-3.612.92 (2026-12-25)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0A63836AEBA56C701EB39546C9A7D4BA721663A134C5D02F039C8C8DCDA47C1A` (archived with its PDB in `nlc_tools/builds/20261225_000721_0a63836a`).
- **Status:** runtime pending. Anomalies, Kisel and fruit punch (`docs/ANOMALY_VISUALS_DESIGN.md` 5.11b).
- **Acid on the player:** zones with the key `nlc_acid` no longer bite the player. `CActor::nlc_film_*` keeps a film (fills inside, dries outside) and gives small doses through `CActorCondition::nlc_acid_dose`: health from the whole body, wounds on one leg, wear of the suit; slowness by place and film, no sprint above `no_sprint`. Replaces `nlc_film_speed`, `nlc_film_grace`, `nlc_film_wear`.
- **Mutants** carry the slowness of a Kisel out.
- **Explosions in a fruit punch:** `nlc_acid_blast` from `CExplosive::Explode`: a crown of acid, then the pool is empty for `blast_empty` s. `CEntityCondition::nlc_blame`: harm without a hit is credited to somebody.
- **Numbers** in `misc\nlc_acids.ltx` (`nlc_acid.h`), read again while the game runs.
- **Lua:** `level.nlc_acids_reload()`, `level.nlc_acid_blast_test()`, `level.nlc_film()`, `level.nlc_film_clean(share)`.
- **Required game data:** `nlc_acids.ltx`, `zones.ltx`, `zone_sakbuzz.ltx`, `zone_buzz.ltx`, `items.ltx`, `allcore_hide.script`, `sivol.script`, `particles\nlc\punch_*_crown*`, `textures\fx\nlc_acid_splash.dds`, `sounds\anomaly\nlc_buzz\splash.ogg`.

## nlc-3.612.91 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `CE36E3984C242B3036123ACDB88212607F3B7D56C39BF82BD83C58A82CDE45E8` (archived with its PDB in `nlc_tools/builds/20261224_215214_ce36e398`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12k).
- **Broken frozen bodies:** their cold air stays behind and drifts apart: `nlc_haze_leave` ( a haze entry without an owner that spreads, sinks and thins out ), `CCustomMonster::nlc_vapour_leave`; the particles go through `SoftRelease`.
- **Log:** a mutant that sees a statue in an ice zone and does not mind it is logged too (`~ [ice]`).
- **Required game data:** `particles\nlc\ice_break_*_dust.pe`.

## nlc-3.612.90 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `C895F785BF0A9FCC47E74FDEF4B1EA3880A9CB4833626CE9C92F3EA7FC92A8E8` (archived with its PDB in `nlc_tools/builds/20261224_211954_c895f785`).
- **Status:** accepted 12-24. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12k).
- **Particles:** key `nlc_rest` of `[collision]` in a text `.pe`: a particle that has come to rest on the ground stays there without collision tests, is drawn a little higher and keeps real time while nobody looks.
- **Broken frozen bodies:** the pieces are played as `nlc\ice_pieces_*` (they vanished at once: the group had the name of its effect) and lie about 30 s. `break_shots` 0.75: one bullet for most, two for a boar; nothing but an explosion moves or breaks a statue in its first 0.4 s.
- **Statue as a warning:** `CCustomZone::nlc_statues`, `nlc_statue_chance`, `CAnomalyDetector::nlc_statue_look`, zone key `nlc_ice_statue_warns`: mutants that overlooked an ice zone notice it while they see a statue in it, and forget it 2-3 s after the last one is gone.
- **Frosted creatures** take more damage: `CCustomMonster::nlc_cold_brittle`, keys `frost_shots`, `frost_blows` in `[nlc_ice_statue]`.
- **Ice zones:** only movement makes noise, standing up costs half of it; the outer ring of the burst leaves out the player's visible body.
- **Required game data:** `zone_ice.ltx`, `particles\nlc\ice_break_*`, `ice_pieces_*`.

## nlc-3.612.89 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `EB6B8A9B895930447AD56BB6E35654AFE2EFDA3366139F389F4A7C5E57E58E19` (archived with its PDB in `nlc_tools/builds/20261224_202002_eb6b8a9b`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12i, 5.12j).
- **Frozen bodies break:** `CCharacterPhysicsSupport::nlc_statue_harm`, `nlc_statue_break`, `nlc_statue_pieces`: bullets, blows, explosions and hard impacts add up; pieces per bone from the volume of its collision shape. Keys in `[nlc_ice_statue]`: `break_shots`, `break_blows`, `break_blast`, `break_speed`, `break_sound`, `pieces`. Vortex and Whirligig pull statues off the ground and break them without blood.
- **Ice zones:** the burst reaches further than the trigger (`nlc_ice_reach`); the player can steal through crouched (`nlc_ice_sneak`, `nlc_ice_creep`, `nlc_ice_step_sound`, hook `CCustomZone::nlc_sets_off`).
- **Chilled creatures:** all clips and leaps are slowed, not only walking; the rime shows earlier. The Flytrap slows clips with a speed of their own too. A clip played after a flight ends when it is over, also when slowed.
- **Player:** zone key `actor_hit_no_guard` (no one-shot guard for its hits), `nlc_eat_player` (s his body takes to dissolve), tutorial `game_over_film`.
- **Script:** `game_object:nlc_ice_shatter()`, for tests.
- **Required game data:** `zone_ice.ltx`, `zone_hit_profiles.ltx`, `zone_buzz.ltx`, `zone_sakbuzz.ltx`, `game_tutorials.xml`, `shaders\r3\nlc_frosted_deffer.h`, `particles\nlc\ice_break_*`, `ice_*_front`, `textures\fx\nlc_ice_chunk.dds`, `sounds\anomaly\nlc_ice`, `sivol_chill.script`, `sivol_anom_effects.script`, `monster_parts.script`.

## nlc-3.612.88 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `4C022280CB01BEE8E95DADC2DA0B42E0475FC3E7011A37A3ECBDA6CF24A4F3D4` (archived with its PDB in `nlc_tools/builds/20261224_184213_4c022280`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12g, 5.12h).
- **Freezing to death:** the creature's time runs down to zero first: `CCustomMonster::nlc_cold_stiffen`, `nlc_cold_time_k`, hook `nlc_on_stiffen`; also for stalkers.
- **Statues:** all species; models without a physics body at the root bone work. Impact sound `[nlc_ice_statue] impact_sound`, contact sounds at half volume.
- **Player:** `CActor::nlc_death_*`: killed by an ice zone he becomes a statue, killed by a film zone his body dissolves (`nlc_eaten_skeleton`, `nlc_eaten_pose` in `[actor]`); tutorial `game_over_slow` for both.
- **Use key:** with Shift a dead body in reach is dragged before its own use runs.
- **Ice zones:** keys `nlc_ice_ground_soft_particles`, `nlc_ice_crack_sound`, `nlc_ice_crack_mob_sound`, `nlc_ice_grow_sound`; the regrowth sends the state at rest.
- **Script:** `game_object:nlc_frozen()`.
- **Required game data:** `zone_ice.ltx`, `actor.ltx`, `game_tutorials.xml`, `shaders\r3` (`nlc_ice.h`, `nlc_ice_soft.ps`, `particles_nlc_ice_soft.s`, `nlc_frost.ps`, `deffer_grass.vs`), `particles\nlc\ice_*_ground_soft`, `sounds\anomaly\nlc_ice`, `sivol_chill.script`, `sivol_anom_effects.script`, `sivol_psy_vision.script`, `nlc_corpse_clock.script`, `monster_parts.script`.

## nlc-3.612.87 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `955ACF37FA38C292A73ADAECC7BA51B3E105D4B1E76ABF78FD33D94FF2492CB4` (archived with its PDB in `nlc_tools/builds/20261224_104722_955acf37`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12f).
- **Frozen statue:** a species in `[nlc_ice_statue]` that an ice zone freezes to death becomes one rigid body in its pose: `CPHShell::nlc_build_statue`, `CCharacterPhysicsSupport::nlc_statue_*`. It is fixed to the ground until it is knocked over and becomes the usual ragdoll when it thaws.
- **Saves:** `CPHSkeleton::nlc_saved_states`: a statue is saved as the ragdoll it will be. Save format unchanged.
- **Script:** `game_object:nlc_ice_statue(freeze)`, for tests.
- **Burer:** does not take a statue as a barricade.
- **Required game data:** `zone_ice.ltx`, `sivol_anim_test.script`.

## nlc-3.612.86 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `AC022AE93E4828416A5A935D80571D5FF502F915F6F7CC68641643B573AD89BA` (archived with its PDB in `nlc_tools/builds/20261224_094742_ac022ae9`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12e).
- **Ice zones:** keys `nlc_ice_fuse_mob`, `nlc_ice_grip`, `nlc_ice_catch_time`, `nlc_ice_tear`: a shorter fuse for creatures, which holds them, a catch window after the burst, the crust torn off from the middle.
- **Bodies in ice zones:** ignored once frozen through, no thawing inside; others set the zone off until they are. Hook `CCustomZone::nlc_look_at`; `CCustomMonster::nlc_cold_through`, `nlc_cold_keep`, `nlc_cold_grip`, `nlc_lay_here`.
- **Particles:** `IParticleCustom::nlc_set_size`, zone key `nlc_fx_radius`; shader constant `nlc_ptcl_up.w` = scale of the effect.
- **Renderer:** the four `*_nlc_frosted` pixel shaders are created with the level.
- **Log:** ice zones write `[ice]` where mutants learn; no such line for one that froze to death.
- **Required game data:** `shaders\r3` (`nlc_ice.h`, `nlc_film.h`, `deffer_grass.vs`), `zone_ice.ltx`, `sivol_anom_effects.script`, `sivol_chill.script`, `sivol.script`, `amk_anoms.script`.

## nlc-3.612.85 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9AD1F515E7551B91585F4333997886B6DF96AF080F7E70B7E8D3E20191D97CC0` (archived with its PDB in `nlc_tools/builds/20261224_085049_9ad1f515`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12d).
- **Cold level:** `CCustomMonster::nlc_cold_*` for mutants and stalkers: points per burst (zone key `nlc_ice_cold`), limits in section `nlc_ice_limits`, death at the limit. Asks `sivol_anom_effects.why_not_frozen`. Replaces `CBaseMonster::nlc_freeze` and the keys `nlc_ice_heavy`, `nlc_ice_stiff`, `nlc_ice_again_mob`.
- **Damage:** `nlc_mob_damage` works for stalkers in ice zones too. Burn from an ice zone makes no fire, no wound, no blood.
- **Haze:** shapes `fog` and `body`, `nlc_haze_shape`; zone keys `nlc_ice_fog`, `nlc_ice_fog_time`, `nlc_haze_blowout_particles`; console `ssfx_haze_bodies` (saved).
- **Frosted bodies:** body kind `nlcFrosted`, model shaders `*_nlc_frosted`.
- **Monsters and zones:** keys `monster_fight_notice_k`, `monster_learn`, `monster_learn_pack`.
- **Mask:** the frost stays while aiming, without the lens (`nlc_find_lens`, shader constant `nlc_lens`).
- **Hands:** the field factor `chill` no longer changes rate of fire, shots and detectors. Lua `level.nlc_set_look_factor_by( name, k )`, the lowest counts.
- **Log:** `nlc_zone_msg`, lines switched per tag in section `nlc_log`; a body that waits at a resting pool is reported.
- **Required game data:** `shaders\r3` (`ssfx_haze.h`, `nlc_frost.*`, `nlc_ice*`, `3dss_reticle.ps`, `*_nlc_frosted*`, `nlc_cold.ps`, `particles_nlc_cold.s`, `deffer_grass.vs`), `textures\fx\nlc_ice_*`, `particles\nlc\ice_*`, `zone_ice.ltx`, `nlc_log.ltx`, `zones.ltx`, `anomaly_haze.ltx`, `particle_light.ltx`, `sivol_chill.script`, `sivol_anom_effects.script`, `vergas_masks.script`, `ogse_critical_hit.script`, options menu files.

## nlc-3.612.84 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `01A82772BBC03C302B053A22A92B053AC8704F41B68B7912A01FC6847E4CC220` (archived with its PDB in `nlc_tools/builds/20261224_045718_01a82772`).
- **Status:** runtime pending. Anomalies, Snezhnaya (`docs/ANOMALY_VISUALS_DESIGN.md` 5.12b).
- **Ice zones:** zone keys `nlc_ice`, `nlc_ice_*` (`CMosquitoBald`): fuse, burst, rest, growing back. Calls `sivol_chill.caught`; Lua `level.nlc_actor_chill( k )`. A burst set off by a bolt gives no artefact.
- **Monsters:** `CBaseMonster::nlc_freeze` (stiff, then slow; x1.5 from strikes and explosions while stiff), key `nlc_ice_heavy`.
- **Grass:** `nlc_grass_frost`, a negative strength in `nlc_grass_eat` means frost; shader constants `nlc_frost_at`, `nlc_frost_state`.
- **Mask:** pass `phase_nlc_frost` (shader `nlc_frost`, parameters `m_nlc_frost`, `m_nlc_frost_2`); the rain drops also show while it melts, with the option off.
- **Particles:** `.pe` section `[nlc_needles]`.
- **Zones** ignore campfires. **Skeleton** of a dissolving body in the pose of the body (key `nlc_eaten_pose`).
- **Player:** Kisel, chill and Flytrap no longer multiply, the lowest speed counts.
- **Required game data:** `shaders\r3\nlc_frost.s` and `.ps` (the engine does not start without them), `nlc_ice*`, `particles_nlc_ice*.s`, `deffer_grass.vs` and `.ps`, `textures\fx\nlc_ice_*`, `particles\nlc\ice_*`, `zone_ice.ltx`, `system.ltx`, `sivol_chill.script`.

## nlc-3.612.83 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9C86A9F059DCC50EC5B5D4CFAB6C78C7D29BB3BA9D6C6E96C43DF3F52958ACA9` (archived with its PDB in `nlc_tools/builds/20261224_033834_9c86a9f0`).
- **Status:** runtime pending. Anomalies, Kisel and fruit punch (`docs/ANOMALY_VISUALS_DESIGN.md` 5.21).
- **Dissolving bodies** moved from `CBaseMonster` to `CCustomMonster`: dead stalkers too. Calls `sivol_anom_effects.why_not_eaten` (replaces `may_be_eaten`) and `spill_body`. No loot window on a body that dissolves (`CActor`, `OpenInvBox`).
- **Skeleton:** a real `ph_skeleton_object` slumps out of the body and crumbles (`nlc_crumble.h`, `CPhysicsSkeletonObject::nlc_crumble`, `CPHSkeleton::nlc_remove_in`); not saved.
- **Bones and skeleton pieces** in the liquid crumble: `[nlc_dissolve] bones`.
- **Launcher grenades** in the liquid go off: `[nlc_dissolve_rounds]`, `CExplosiveRocket` named `nlc_lit_<zone id>`.
- **Monsters:** key `nlc_spring_risk` (a leap at a target closed only by Springboards, by chance), key `nlc_zone_vulnerable_tiers` (Springboard damage for a weak, an average and a strong one).
- **Required game data:** `zone_sakbuzz.ltx`, `m_snork.ltx`, `m_stalker.ltx`, `m_bloodsucker.ltx`, `m_zombie.ltx`, `m_controller.ltx`, `m_burer.ltx`, `particles\nlc\kisel_*`, `punch_*`, `shaders\r3` (`nlc_film*`, `particles_nlc_film*.s`), `sivol_anom_effects.script`.

## nlc-3.612.82 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `7F94DF40C0D043B25C8C9E3E6CD66F8AEA8221AF272CCB67DB6CB15A290615BF` (archived with its PDB in `nlc_tools/builds/20261224_022249_7f94df40`).
- **Status:** runtime pending. Anomalies, Kisel and fruit punch (`docs/ANOMALY_VISUALS_DESIGN.md` 5.20).
- **Touch wave:** zone keys `nlc_touch_wave_particles`, `nlc_touch_particles`, `nlc_touch_light_color`, `nlc_touch_light_range`; shader constant `nlc_ptcl_touch`; shader `particles\nlc_film_wave`.
- **Gloss:** shader `particles\nlc_film_gloss`, a reflection in the film on hard ground.
- **Loose items:** zone key `nlc_dissolve_items`. Calls `sivol_anom_effects.dissolve_time`. Explosives go off (`CExplosive::nlc_detonate`). Mutant parts are no food any more; `nlc_feed_part` is gone.
- **Detectors** beep at a quarter of the rate at a zone that eats or is sated.
- **Snork:** no avoidance of anomalies closes its way during the landing roll; if the way is lost all the same it lands on its feet.
- **Fix:** a loose item without a physics shell wrote a save that could not be read back; a stalker's alarm at a grenade without a living thrower.
- **Required game data:** `zone_sakbuzz.ltx`, `zone_buzz.ltx`, `particles\nlc\kisel_*`, `punch_*`, `shaders\r3` (`nlc_film*`, `particles_nlc_film*.s`, `particles_nlc_bubble.s`), `sivol_anom_effects.script`, `sivol.script`.

## nlc-3.612.81 (2026-12-24)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `63FCA1BB655B97660A31A77F887D8814C3113B11E3688D119AB8F5C89A94580A` (archived with its PDB in `nlc_tools/builds/20261224_002651_63fca1bb`).
- **Status:** runtime pending. Anomalies, Kisel and fruit punch (`docs/ANOMALY_VISUALS_DESIGN.md` 5.19).
- **Grass:** `nlc_grass_eat( id, at, radius, strength )`; zone keys `nlc_grass_eaten`, `nlc_grass_eaten_radius`: blades over a zone are missing, shorter and browner.
- **Particles:** shaders `particles\nlc_film` (a decal on the ground, into albedo and gloss), `particles\nlc_film_glow`, `particles\nlc_bubble`; `.pe` sections `[nlc_bubbles]`, `[nlc_fade_out]` (fades once it is stopped); shader constants `nlc_ptcl_at`, `nlc_ptcl_up`.
- **Dissolving bodies:** `IRenderVisual::nlc_set_eaten`, `IRenderable::nlc_eaten`, model shaders `*_nlc_eaten`, `*_nlc_eaten2`; creature keys `nlc_eaten_skeleton`, `nlc_eaten_size`.
- **Zones of the class of Springboard and Burner:** `nlc_film_speed`, `nlc_film_grace`, `nlc_film_wear`, `nlc_feed_time`, `nlc_feed_sated`, `nlc_feed_part`, `nlc_feed_particles`. A zone that eats or is sated is silent and harmless. Calls `sivol_anom_effects.may_be_eaten`. Lua: `level.nlc_zone_quiet( id )`.
- **Player:** `CActor::nlc_film_slow( k )`, a slowness that ends by itself.
- **Snork:** the roll after a throw and after its own leap carries the body on; no room: the short landing.
- **Required game data:** `zone_sakbuzz.ltx`, `zone_buzz.ltx`, `particle_light.ltx`, `creatures\m_*.ltx` (10 files), `particles\nlc\kisel_*`, `punch_*`, `shaders\r3` (`nlc_eaten*`, `nlc_film*`, `nlc_bubble.ps`, `*_nlc_eaten*`, `particles_nlc_film*.s`, `particles_nlc_bubble.s`, `deffer_grass.*`), `textures\fx\nlc_film_noise.dds`, `nlc_skelet_hoof_*.ogf`, `sivol_anom_effects.script`.

## nlc-3.612.80 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `82006CF050FD3051AE61DE2E451619CD691708F725B180A37EF4CF428257724D` (archived with its PDB in `nlc_tools/builds/20261223_224909_82006cf0`).
- **Status:** runtime pending. Anomalies, the Springboard batch (`docs/ANOMALY_VISUALS_DESIGN.md` 5.10b).
- **Springboard, player:** a punch that does not throw him says why in the log. Artifacts on the belt with the key `nlc_spring_proof` take the whole damage of a punch, its landing and the fall for some condition (zone key `nlc_launch_art_wear`); `nlc_spring_lift` throws higher.
- **Slow fall:** artifact keys `nlc_slow_fall` (m/s, after the first 1.5 m of any fall) and `nlc_slow_fall_wear` (condition a fall of more than 5 m costs).
- **Springboard, mutants:** they land on any floor, also off the AI map or where an anomaly they avoid closes the ground (it is let go of until they stand outside), and can be thrown again 0.5 s after the landing.
- **Mutants' memory of zones with `monster_detect_attention`:** in a fight it runs out although the zone is near, by how often they were caught (16-24 s, 48 s, the whole fight; mates 12 s), and the roll to notice it is repeated. Keys `nlc_memory_k`, `nlc_never_learns_springs` (creature), `monster_memory_k`, `monster_notice_k` (zone).
- **Fix:** a mutant that learned of a zone from a mate within its detection radius (Springboard, Flytrap) did not avoid it.
- **Whirligig:** `nlc_pull_min` (m/s2) and `nlc_pull_drag` (1/s) for lifted bodies: they no longer hang in the air beside the middle.
- **Lua:** `level.nlc_forget_springs()`, for tests.
- **Required game data:** `zone_mosquitobald.ltx`, `zone_mincer.ltx`, `zone_breathe.ltx`, `artefacts.ltx`, `artefacts_unique.ltx`, `creatures\m_*.ltx` (13 files), `sivol.script`.

## nlc-3.612.79 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1E84FCDFBB8BBF85E70C5F0E02A199C435DF300BAA46CF7E92FF16A425365A00` (archived with its PDB in `nlc_tools/builds/20261223_205642_1e84fcdf`).
- **Status:** runtime pending. Anomaly visuals after the test of .78 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.9).
- **Particle light:** the sky part of the weather light is multiplied by the brightness of the weather's ambient sky picture (`nlc_sky_ambient`), as the ground already is; key `ref_sky` in `particle_light.ltx` (0 = as before). Lit particles no longer glow before dawn and at dusk. `ssfx_ptcl_info` shows the factor.
- **Springboard, living:** the player and mutants keep a share of the sideways speed they came with (key `nlc_launch_carry`); a wall or no safe ground that way: half of it, then only outwards, then straight up. The flight time counts the height at which a jump was caught. A mutant that avoids the zone is thrown past the margin it keeps to it instead of straight up. The log names the speed it came with.
- **Springboard, bodies and loose things:** lean outwards towards the edge (key `nlc_throw_lean`) and keep the sideways speed they have. Bolts still go straight up.
- **Required game data:** `particle_light.ltx`, `zone_mosquitobald.ltx`.

## nlc-3.612.78 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `60C8E4B9A6B9655F992B67AAB306BB14092A2C7D90587B864092410AB8323B0E` (archived with its PDB in `nlc_tools/builds/20261223_194542_60c8e4b9`).
- **Status:** runtime pending. Anomaly visuals, debris that fits the ground (`docs/ANOMALY_VISUALS_DESIGN.md` 5.8).
- **Zones:** key `nlc_ground_fx`: idle, beat and blowout particles get the variant `<name>_hard` (concrete, tiles, brick, plaster, gravel, slate, metal) or `<name>_asph` (asphalt) by the material under the zone. A missing variant falls back to the normal particles with a `! [ground]` line. `~ [ground]` names the material per zone.
- **Burner:** `nlc_fire_ground_grass_particles` is used on `earth`, `dirt`, `sand` and `bush` too, not only on `grass`.
- **Required game data:** `zone_gravi.ltx`, `zone_mosquitobald.ltx`, `particles\nlc\vortex_*`, `spring_*_hard*`, `spring_*_asph*`, `textures\fx\nlc_ground_chip`, `nlc_ground_grit`.

## nlc-3.612.77 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `F2E55B6ECF6F13ACF4E4012A419C6832D55528784D34BBF93CC9415193BFF4A1` (archived with its PDB in `nlc_tools/builds/20261223_075206_f2e55b6e`).
- **Status:** runtime pending. Anomaly visuals, batch 5 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.2e, 5.3i, 5.5g), and a crash fix.
- **Crash fix, psy phantoms:** `enable_memory_object` on a dead monster (visual, sound and hit memory) does nothing instead of crashing: a dead monster has no squad memory any more.
- **Springboard, mutants:** species keys `nlc_thrown_land_k` (speed of the landing clip) and `nlc_thrown_blend` (blend rate of the clips of a throw, which then start at their first frame). A mutant in a jump or winding up for one is thrown too; the jump is ended first.
- **Springboard, dead bodies:** `nlc_throw_height_body`; no air drag during the flight, restored at the landing.
- **Burner:** `nlc_fire_breath` (s): the ground glow swells and sinks on one smooth curve; `nlc_fire_light_range`, `nlc_fire_light_color`: its own light follows that glow; `nlc_fire_ground_grass_particles`: another ground effect where the ground material is grass.
- **Whirligig, Vortex:** `nlc_tear_particles` (small, middle, big body) and `nlc_tear_pool` (m): blood where a body is torn, a pool on the ground below. `~ [tear]` log lines.
- **Zone sounds:** they fade out smoothly over the last `nlc_sound_fade` (0.4) of their range, and the range is `nlc_sound_reach` (1.4) times longer. All other sounds are unchanged.
- **Required game data:** `zone_zharka_static.ltx`, `zone_mosquitobald.ltx`, `zone_gravi.ltx`, `zone_mincer.ltx`, `creatures\m_{boar,cat,dog,flesh,snork,tushkano}.ltx`, `particle_light.ltx`, `sivol.script`, `particles\nlc\tear_*`, `zhar_*`, `textures\fx\nlc_tear_burst`, `nlc_zhar_ash`, `nlc_zhar_coal`, `sounds\anomaly\nlc_whirligig`, `anims\camera_effects\nlc_whirl_*`.

## nlc-3.612.76 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `C42E723180BE77CA880EBAF0E4E3FE6765B73EB4FBF5EB7BA905877FF7DFEF68` (archived with its PDB in `nlc_tools/builds/20261223_061746_c42e7231`).
- **Status:** runtime pending. Anomaly visuals, the Whirligig (`docs/ANOMALY_VISUALS_DESIGN.md` 5.5f).
- **Particles:** `[nlc_swarm]` in a `.pe`: pieces hang overhead round two wandering middles, rise from the ground, gather in a knot, burst flat, fall and lie, all in one effect. Driven by the zone through `IParticleCustom::nlc_swarm`.
- **Whirligig** (`CMincer`, `nlc_swarm_*` keys): height of the swarm, of lifted bodies and of born artifacts is one number, lowered under a ceiling; the pull is scaled for the shorter way. The idle sound goes round. `nlc_carry_*`: at rest a bolt is lifted and carried round, always the same for a strength. Without the keys (the Vortex) nothing changes.
- **Lua:** `level.nlc_zone_tug(id)` also answers for zones with a swarm.
- **Required game data:** `zone_mincer.ltx`, `sivol_anom_effects.script`, `particles\nlc\whirl_*`, `sounds\anomaly\nlc_whirligig`, `anims\camera_effects\nlc_whirl_*`.

## nlc-3.612.75 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0FFC99BCB13BCDADE08B6278829A21F5EC3447A047C77BF471B6C7B3FA0C9BBC` (archived with its PDB in `nlc_tools/builds/20261223_041057_0ffc99bc`).
- **Status:** runtime pending. Anomaly visuals, batch 3 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.2d, 5.3h, 6.6c).
- **Burner** (`CMosquitoBald`, `nlc_fire_*` keys): a fire that stands for `nlc_fire_time` ms and charges `nlc_fire_first` of the damage at the first touch, the rest over the burn, only while inside. `nlc_fire_bolt`: a bolt sets it off or only gets a small flame. A lasting ground effect whose glow is the heat. `~ [burner]` log lines.
- **Zones:** `nlc_blowout_upright`, `nlc_blowout_height`, `nlc_blowout_low_particles` (low variant under a ceiling); `nlc_rain_particles`, `nlc_rain_beat_particles` (steam in rain). The player's visible body no longer counts as caught.
- **Springboard, mutants:** `nlc_mob_damage`: a share of full health instead of strike, x the species key `nlc_zone_vulnerable`. `nlc_throw_k` scales the height of a thrown mutant. The 4 s between two throws count per zone.
- **Torn bodies** (`CMincer`): `nlc_tear`, `nlc_skeleton_time` (skeletons are not saved and vanish out of sight), species key `nlc_torn_no_skeleton`; `sivol_anom_effects.before_tear` is called first so that quest things fall out.
- **Lua:** `level.nlc_zone_fire(id)` (-1 no Burner, 0..1 burning).
- **Required game data:** `zone_zharka_static.ltx`, `zone_mosquitobald.ltx`, `zone_gravi.ltx`, `zone_mincer.ltx`, `creatures\m_*.ltx` (17 files), `sivol_anom_effects.script`, `particles\nlc\zhar_*`, `textures\fx\nlc_zhar_*`, `sounds\anomaly\nlc_zhar`, `shaders\r3\nlc_fire.ps`, `particles_nlc_fire.s`, `meshes\physics\dead_body\nlc_skelet_*`.

## nlc-3.612.74 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `43DAFC1AF721F9A5EC7BBACC0973C2DBB7DBB949DB54321B23DC7FBC56324DA5` (archived with its PDB in `nlc_tools/builds/20261223_014812_43dafc1a`).
- **Status:** runtime pending. Anomaly visuals, batches 2.1 and 2.2 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.3f, `docs/PARTICLE_LIGHTING_DESIGN.md` 16).
- **Springboard, living mutants:** `nlc_launch_height_mob` throws them (heavy ones lower, `nlc_throw_k = 0` never). `CBaseMonster::nlc_throw`; species keys `nlc_thrown_anim`, `nlc_thrown_land_anim`. Player and mutants share one check for room and landing place.
- **Mutants and zones:** `monster_detect_attention` with the species key `nlc_anomaly_attention` lets careless species overlook a zone; the one caught and its mates nearby learn it (`nlc_learn_pack`, shared with the Flytrap).
- **Particles:** `nlc_fx_room_light`: the lit particles of a zone get the share of sky light and static lamps at its place, measured once (`nlc_sky_share`, `IParticleCustom::nlc_set_shade`, `nlc_ptcl_class.y`, `nlc_ptcl_env3.y`).
- **Hit profiles:** `wound_legs`: the wound and the injury of a split hit sit on a leg.
- **Required game data:** `zone_mosquitobald.ltx`, `zone_gravi.ltx`, `zone_hit_profiles.ltx`, `creatures\m_*.ltx` (12 files), `shaders\r3\particle_nlc.vs`, `nlc_particle.h`, `nlc_particle_ps.h`.

## nlc-3.612.73 (2026-12-23)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `7AB3A3F0FA3AADEB6735A609D2C4D78F024D117281C6E8C050828BF5E0D5FE69` (archived with its PDB in `nlc_tools/builds/20261223_003606_7ab3a3f0`).
- **Status:** runtime pending. Anomaly visuals, batch 2 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.3d, 5.4f).
- **Particles:** a `[nlc_litter]` block in a text `.pe` makes pieces that lie on the ground and are thrown by `IParticleCustom::nlc_kick`. `nlc_set_tilt`: the whole effect turns with its matrix, whatever its actions say.
- **Zones, hops** (`nlc_hop_height`, `nlc_hop_punch`, `nlc_hop_field`, `nlc_hop_press`): each beat presses the air down and throws the pieces up, the blowout throws them higher. A zone remembers what it threw; it is not set off by it again.
- **Zones, ground:** `nlc_ground_tilt` tilts a whole idle effect with the slope, console `nlc_zone_tilt` 0/1. `nlc_bolt_hop`: how high a tug lifts a bolt; tugs move bolts as long as they exist.
- **Springboard** (`CMosquitoBald`): `nlc_throw_height`, `nlc_throw_bolt`: the blowout throws bodies, loose things and bolts straight up (never artefacts, other items only after 1 s inside). `nlc_launch_height`, `nlc_launch_land`, `nlc_launch_again`, `nlc_hit_profile_land`: it throws the player up and outwards, part of the damage comes at the landing on the legs; `~ [springboard]` log lines.
- **Acid:** `nlc_bolt_melt`, `nlc_bolt_melt_particles`, `nlc_bolt_melt_sound`: the n-th splash dissolves a bolt.
- **Required game data:** `zone_mosquitobald.ltx`, `zone_gravi.ltx`, `zone_witchesgalantine.ltx`, `zone_buzz.ltx`, `zone_sakbuzz.ltx`, `zone_hit_profiles.ltx`, `w_bolt.ltx`, `sivol_anom_effects.script`, `sivol_tide.script`, `particles\nlc\spring_*`, `bolt_melt*`, `electra_*`, `sounds\anomaly\nlc_springboard`, `nlc_buzz`, `anims\camera_effects\nlc_spring_*`, `nlc_vortex_*`.

## nlc-3.612.72 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `27209F31331286C4370F1C40F2300200A46859DB8D0D683F5CA11A8A8A43393C` (archived with its PDB in `nlc_tools/builds/20261222_225345_27209f31`).
- **Status:** runtime accepted (2026-12-22). Anomaly visuals, batch 1.2 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.4e; `docs/ANOMALY_HAZE_DESIGN.md` 22).
- **Zones, tugs:** `nlc_bolt_pull`: a tug moves the bolts inside a fixed share of the way to the middle, first 6 s only; such zones no longer lift bolts by their idle telekinesis. `nlc_grass_tug`: the grass leans in with the tugs and the pull, and is released when the zone is switched off or out of range.
- **Anomaly haze:** no haze more than 35 cm below the floor under a zone (`haze_p10`). The ground under a zone is looked for from below a ceiling.
- **Lua:** `level.nlc_zone_tug(id)` (-1 no tugs, 0..1 tug, 1..2 drawing in), `level.nlc_add_cam_effector(file, id, strength)`.
- **Required game data:** `zone_gravi.ltx`, `zone_witchesgalantine.ltx`, `shaders\r3\ssfx_haze.h`, `sivol_anom_effects.script`, `anims\camera_effects\nlc_vortex_*`, `sounds\anomaly\nlc_vortex`, `sounds\anomaly\nlc_electra\blast_*`.

## nlc-3.612.71 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `8A5240E0EDA9DD3377C8CE0C6B45DDD94A4EEB4EB278595F3FD06A098B033AAF` (archived with its PDB in `nlc_tools/builds/20261222_212604_8a5240e0`).
- **Status:** runtime pending. Anomaly visuals, batch 1.1 and the Vortex (`docs/ANOMALY_VISUALS_DESIGN.md` 5.1e, 5.4c).
- **Zones, update distance:** a zone in fast mode is now updated every frame at any distance. Between 30 and 50 m its clock ran about 14 times too slowly. A zone at work is in fast mode up to 150 m, a resting one up to 50 m or `nlc_beat_dist`.
- **Zones, spent state** (`nlc_spent`, `nlc_spent_particles`, `nlc_spent_warn`): from the explosion to the end of the accumulate state the idle particles, hum, haze and beats show that the zone is empty. Replaces `nlc_idle_pause`. Beats only at rest. `nlc_beat_sound` takes a list, pitch varies.
- **Zones, idle clock** (`nlc_beat_tug`, `nlc_pull_clock`): the idle particles stand still, jump at each beat and run faster towards the explosion. An ignored object entering gives one more beat. `nlc_ground_fit`: idle, beat and blowout particles follow the slope under the zone.
- **Ambient creatures** (`nlc_zone_ambient`, rats): alive they do not set off zones, are not hurt or pulled, and the Flytrap does not teach them. Flytrap mates are also compared by `species`. The entrance effect of ignored objects plays at most once in 0.3 s per zone.
- **Particles:** `IParticleCustom::nlc_set_time_k`, the speed of a group's effects.
- **Required game data:** `zone_gravi.ltx`, `zone_witchesgalantine.ltx`, `m_rat.ltx`, `particle_light.ltx`, `particles\nlc\vortex_*`, `electra_*_spent*`, `textures\fx\nlc_vortex_*`, `sounds\anomaly\nlc_vortex`, `sounds\anomaly\nlc_electra\blast_*`, `shaders\r3\nlc_litter.ps`, `particles_nlc_litter.s`.

## nlc-3.612.70 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `8422743ED99F9C3812B97D58691D8D30CB0E5928A24CA914306DB3AB9B063728` (archived with its PDB in `nlc_tools/builds/20261222_123758_8422743e`).
- **Status:** runtime pending. Anomaly visuals, batch 1 (`docs/ANOMALY_VISUALS_DESIGN.md` 5.1c, 6.6; `docs/ANOMALY_HAZE_DESIGN.md` 21).
- **Whirligig, Vortex:** no pull after the explosion of a blowout (`nlc_pull_ends_at_blast`). The Whirligig's lift no longer depends on the height of the map above zero.
- **Anomaly haze:** fades out over the last 40 % of its range, volumes entering or leaving the draw limit fade over 0.5 s, small ones take fewer samples. `ssfx_haze_range` (110) and `ssfx_haze_limit` (24) replace `ssfx_haze_dist` and `ssfx_haze_max`. Profile keys `radius_max`, `dist_max`, `light_smooth`.
- **Zones, beats:** small events while an anomaly rests, one particle group, light flash and sound in time with each other (`nlc_beat_*`). `nlc_idle_pause`: the idle particles leave with the blowout and come back later (not used yet).
- **Particles:** several animations in one sheet (`[frame] nlc_block`).
- **Required game data:** `zone_witchesgalantine.ltx`, `zone_mincer.ltx`, `zone_gravi.ltx`, `zone_zharka_static.ltx`, `anomaly_haze.ltx`, `particles\nlc\electra_*`, `textures\fx\nlc_electra_*`, `sounds\anomaly\nlc_electra`, `shaders\r3\nlc_arc.ps`, `particles_nlc_arc.s`, the settings menu files.

## nlc-3.612.69 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `AEDC8F34A0ED9283F96EC783B5C1CC8989F185DEC9CBFE7A45855CFBD3C7AB79` (archived with its PDB in `nlc_tools/builds/20261222_114636_aedc8f34`).
- **Status:** runtime pending. Burer pass 19 (`docs/BURER_REDESIGN.md` 8.47).
- **Burer, near miss of the blast:** a wave that goes by within 3.5 m jolts the camera (the aim comes back), slows the mouse and dulls the world for a moment, by distance (`nlc_near_miss_*`). No damage, no push.
- **Lua:** `level.nlc_burer_fx("near", metres to the right)` plays it.
- **Required game data:** `creatures\m_burer.ltx`, `sounds\monsters\nlc_burer\blast_pass.ogg`, `sivol_mask_audio.script` (without the new keys the old behaviour stays).

## nlc-3.612.68 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5E2D2B253EC12FF28EFF0FF0A461CA5F4764B995A3779D2A6D49FFE52D53E653` (archived with its PDB in `nlc_tools/builds/20261222_112626_5e2d2b25`).
- **Status:** runtime pending. Burer pass 18 (`docs/BURER_REDESIGN.md` 8.45).
- **Burer, the thing held as cover:** only things near its own height that it can reach are picked (`nlc_barricade_dy_max`). One that stops it on its way goes over its head or aside, else it is let go (`nlc_barricade_unblock_ms`).
- **Burer, places that see an enemy** are judged from its real head height to his real head (`nlc_spot_eye_height`).
- **Required game data:** `creatures\m_burer.ltx` (without the new keys the old behaviour stays).

## nlc-3.612.67 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0EEF9DC2B92E606A05B39FA3B5529CDF57DD5646FDAB8D84516035B4F1BF4E5F` (archived with its PDB in `nlc_tools/builds/20261222_110158_0eef9dc2`).
- **Status:** runtime pending. Burer pass 17 (`docs/BURER_REDESIGN.md` 8.43).
- **Burer, an enemy it has lost:** it turns to him when it reaches a place and does not see him, and when the line between them is clear but its back is to him (`nlc_turn_ms`). Out of sight for `nlc_seek_ms` with nowhere to peek from, it goes along the way to him until it sees him. The log says why a floor search was skipped.
- **Required game data:** `creatures\m_burer.ltx` (without the new keys the old behaviour stays).

## nlc-3.612.66 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1D2EBE6BBF6B92A441539FA2A0C1D35F578D188782A59A42BE3525F382FDF1D9` (archived with its PDB in `nlc_tools/builds/20261222_103727_1d2ebe6b`).
- **Status:** runtime pending. Burer pass 16 (`docs/BURER_REDESIGN.md` 8.41).
- **Bullets:** a bullet hits a body part of the actor once. A ricochet starts on the surface it left and could hit the same bone again every 33 ms step (chains of up to 19 in the logs). `nlc_one_hit_per_part` in `[bullet_manager]`: 0 off, 1 the actor, 2 everybody.
- **Burer, an enemy on another floor and out of sight:** ways up to `nlc_floor_way_max` (130 m), places up to `nlc_floor_spot_radius` (22 m) around him, then back to where it last saw him from; it stays at a place while it sees him from there. The log names why no way was found.
- **Required game data:** `weapons\weapons.ltx`, `creatures\m_burer.ltx`; `particles\nlc\burer_none.pe`.

## nlc-3.612.65 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6B6D3F741ACCEAFF0566186104DAAF38C2C37ADE2AA9DCCA52C24E1122A89402` (archived with its PDB in `nlc_tools/builds/20261222_095716_6b6d3f74`).
- **Status:** runtime pending. Burer pass 15 (`docs/BURER_REDESIGN.md` 8.38, 8.39).
- **All mutants:** a target closed only by avoided anomalies gives the nearest open point, not a random one within 30 m; the monster paces near it (`nlc_closed_nearest` in `[monster_evasion]`, override per section). Positioning hops also count an anomaly the monster stands right beside.
- **Chimera:** within about 1 m of an anomaly it steps clear first, no run or leap through it.
- **Burer, room for the player:** no camera wrench, tug or stamina attack while a blast is charged or in the air; gaps between a blast and the strike or the held gun; a broken shield costs it the blast for 2 s and no longer turns the camera; the held gun aims at the chest from close by; a gun torn from the actor's hands flies towards the burer.
- **Burer, moves and telekinesis:** covers and peeks are judged by the real way; an enemy on another floor and out of sight is looked for from a place that sees him; telekinesis ends out of sight, takes the nearest things in order and throws each once.
- **Burer shield:** light runs over the field from the point of a hit (`nlc_fx_hit_light`). Console: `level.nlc_burer_fx("light", 4)`.
- **Required game data:** `creatures\m_burer.ltx`, `creatures\game_relations.ltx`; `particles\nlc\burer_hit_light.pe`; `shaders\r3\nlc_hit_light.*`, `particles_nlc_hit_light.s`; `scripts\sivol\sivol_mask_audio.script`.

## nlc-3.612.64 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0D50362BF081EA0265A80E7FF5B5F917C844102EAC6D3028648582022B051C53` (archived with its PDB in `nlc_tools/builds/20261222_083804_0d50362b`).
- **Status:** runtime pending. Burer pass 14 (`docs/BURER_REDESIGN.md` 8.35, 8.36), chimera and anomalies (`docs/CHIMERA_SNORK_REDESIGN.md`, last section).
- **Burer stamina drains have a floor:** `nlc_drain_floor_hit` (single hits) and `nlc_drain_floor_view` (squeeze, gaze). The actor is no longer held at zero, where he can neither run nor walk. Guns go from the hands below the hit floor + 0.1 at least.
- **All mutants:** a stop order reaches the path builder also while the last target is closed by a restriction (`CControlPathBuilder::update_schedule`): a body turning on the spot was turned back to its old path every frame. A stale closed level target no longer blocks walks along the game graph.
- **Chimera:** attack leaps at an enemy beside or in an anomaly (`nlc_chimera_leap_edge`), landing at least 1.2 m clear of every anomaly it knows, no run-out into one; run points only where it can go, for a closed one the nearest open point instead of a random one within 30 m. Log: `attack leap refused (...)` with the reason, once a second.
- **Required game data:** `creatures\m_burer.ltx`, `creatures\m_chimera.ltx`.

## nlc-3.612.63 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9A574D766631BCED37FB2A414085DC281ED3385A90D3ACFCCC7EEFFD54D45241` (archived with its PDB in `nlc_tools/builds/20261222_075403_9a574d76`).
- **Status:** runtime pending. Burer pass 13 (`docs/BURER_REDESIGN.md` 8.33, 8.34).
- **All mutants go on with what they do when an anomaly changes their restrictions in a fight** (`nlc_restr_keep` in `[monster_evasion]`, override per section; off for poltergeists and psy phantoms). Only in the attack states and only for changes by the anomaly detector. A monster that then stands at a closed point for 0.4 s starts over (`[restr]` log). `IStateManagerBase::nlc_top_state`.
- **Burer:** the thing it holds as cover swings out of the blast's line (left, right or up) and back (`nlc_barricade_swing*`); without room it is let go. A blast with cover is charged for at least 0.27 s.
- **Burer effects:** fainter, shimmering shield and fields round held things, rings of bent air from hits (`nlc_fx_held`, `nlc_fx_ripple`). Console: `level.nlc_burer_fx("ripple", 3)`.
- **Required game data:** `creatures\m_burer.ltx`, `game_relations.ltx`, `m_poltergeist.ltx`, `m_boar.ltx`; `particles\nlc\burer_held.pe`, `burer_ripple.pe`; `shaders\r3\nlc_shield.h`, `nlc_held*`, `nlc_ripple*`, `particles_nlc_held.s`, `particles_nlc_ripple.s`.

## nlc-3.612.62 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6ACBFB64F0FF595EF4ECF17F8939414AE19B56CA4598C5FFAB054A993E064C1E` (archived with its PDB in `nlc_tools/builds/20261222_064918_6acbfb64`).
- **Status:** runtime pending. Burer pass 12 (`docs/BURER_REDESIGN.md` 8.30, 8.31).
- **A burer goes on with what it does when an anomaly changes its restrictions in a fight** (`nlc_restr_keep`): only the path is built anew, unless the point it walks to is closed now. All other mutants start their behaviour over as before.
- **New log** `~ [restr]` (`restr_debug_log` in `[monster_evasion]`): every mutant whose behaviour starts over in a fight because of a restriction, with the cause and the anomaly.
- **Burer floor pull:** anomalies at the landing do not matter by default (`nlc_floor_pull_zone_dist`, 0 = off), more landing points, may break off the telekinesis (`nlc_pull_breaks_tele`), a pull that did not fire is tried again after `nlc_pull_retry_ms` instead of the cooldown.
- **Telekinesis:** burers and poltergeists leave artefacts alone; a burer starts it only within `nlc_tele_seen_ms` of seeing the enemy, and throws at a partly covered one too.
- **Required game data:** `creatures\m_burer.ltx`, `creatures\game_relations.ltx`.

## nlc-3.612.61 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `DD24CFC511EF632386852B9E27DC78C921BA77DE2EE5E0BBB4AEA7D2E79B2585` (archived with its PDB in `nlc_tools/builds/20261222_061921_dd24cfc5`).
- **Status:** runtime pending. Burer pass 11 (`docs/BURER_REDESIGN.md` 8.28, 8.29).
- **Burer pushes and floor pull always move the actor** (`nlc_push_launch`): `CPHCharacter::nlc_launch` throws the character like a jump, for some physics steps free of the walk speed limit, the walking force and friction. `CActor::HitSignal` does not stop him meanwhile, the close-range push comes one frame after its hit, a push that did not get going is launched again (twice at most), and only something solid in front of him counts as a wall.
- **Changing the height of the character** (`ActivateBoxDynamic`) no longer uses up a throw or `BlockDamageSet` with its own physics steps.
- **Launcher rounds** (`CExplosiveRocket`, VOG and RPG) go off by a bullet or a strong blast, like grenades: 0.12 m around it in flight, 0.25 m while a burer holds it. Not within 5 m of the launch, not by the bullets of its owner. Keys as for grenades: `nlc_detonate_by_bullet`, `nlc_detonation_explosion_hit`, `nlc_bullet_detonate_radius`, `nlc_bullet_detonate_radius_held`.
- **Required game data:** `creatures\m_burer.ltx`.

## nlc-3.612.60 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `BCEA05DBBED4E040E51015B804D72EF087A95E7EEE0B1A7F740BD32AD681287C` (archived with its PDB in `nlc_tools/builds/20261222_053809_bcea05db`).
- **Status:** runtime pending. Burer pass 10 (`docs/BURER_REDESIGN.md` 8.26, 8.27).
- **Burer pulls** start only from the ground (`nlc_pull_ground_ms`); a jump during the cast delays the pull until the landing (`nlc_pull_wait_ms`).
- **Held things are hit anywhere in their veil:** a bullet ends at it and counts as a hit (`nlc_held_hit_cap`, `CBulletManager::nlc_held_set`). Hits also knock a lifted prop out of the hold (`nlc_tele_hits`). Explosive and breakable props keep their own shape.
- **No wear** of a held gun from bullets and blasts, nor for `nlc_held_safe_ms` after the release.
- **Burer-held grenades** have their own detonation radius (`nlc_bullet_detonate_radius_held`).
- **Knocked actor:** the dull hearing follows the slow mouse (`nlc_knock_dull_gain`, `nlc_knock_dull_hf`, replace `nlc_knock_dull_ms`); the blow itself stays clear.
- **Telekinesis attack** ends as soon as nothing is held; a peek goes on when the actor moved but its point still sees them; the charge sound ends with the release at any range.
- **Required game data:** `creatures\m_burer.ltx`, `weapons\w_grenades.ltx`, `sounds\monsters\nlc_burer`, `bind_monster.script`, `sivol_mask_audio.script`.

## nlc-3.612.59 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `999469475CC9261C13136B78D407939AA934A4D0B54A7AFCD378D8DC7922B3F7` (archived with its PDB in `nlc_tools/builds/20261222_044625_99946947`).
- **Status:** runtime pending. Burer pass 9 (`docs/BURER_REDESIGN.md` 8.23-8.25).
- **Burer wave as one shape** from the charge to the landing: a torn front with a wake (`nlc_fx_front`, new shader `particles\nlc_front`; empty = the old ball). The close-range blast's ring reaches its radius in 150 ms, and the blast fires on time (`UpdateCL` instead of the state's think).
- **Burer sounds:** charge, release, hit, close-range blast, shield up, deflection, volley (`nlc_snd_*`); the wave's sound ends with the wave.
- **Knocked actor:** the mouse slows down and eases back (`nlc_look_knock` in `ActorInput.cpp`, `nlc_gravi_look_*`, `nlc_repulse_look_*`), the world goes dull for a moment (`nlc_knock_dull_ms`).
- **Puppet gun:** a hit on it or a wound of the burer stops its fire for `nlc_puppet_gun_stun_ms`; it and the wave take turns (`nlc_gravi_gun_gap_ms`); no first shot from close by (`nlc_puppet_first_dist`, `nlc_puppet_first_ms`).
- **Peeks** that would lead away from the enemy are dropped (`nlc_peek_away_max`, `nlc_peek_moved_max`).
- **Required game data:** `creatures\m_burer.ltx`, `shaders\r3\nlc_front*`, `nlc_pulse.h`, `particles_nlc_front.s`, `particles\nlc\burer_*`, `sounds\monsters\nlc_burer`, `bind_monster.script`, `sivol_mask_audio.script`.

## nlc-3.612.58 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `DB9DA0C5752403EDEACAFBA03DE6755DF83690407A80DA08A1BAD529E2AAD03C` (archived with its PDB in `nlc_tools/builds/20261222_033252_db9da0c5`).
- **Status:** runtime pending. Burer pass 8 (`docs/BURER_REDESIGN.md` 8.21, 8.22).
- **Puppet gun can be shot out of the hold.** Hits on the held gun spoil its aim and pause its fire; enough of them, enough hits stopped by the burer's shield, or a broken shield make it drop the gun (`nlc_puppet_gun_hits`, `nlc_puppet_gun_stun_ms`, `nlc_puppet_shield_hits`).
- **Passive deflection while casting** at a share of its chance (`nlc_deflect_busy_k`), with a configurable arc (`nlc_deflect_front`) and a log line that says why bullets were not deflected.
- **Burer effects in the shield's style** (`nlc_fx*`, false = the old particles): a veil round held objects, the charge in its hands that becomes the flying wave, a ring where it lands and for the close-range blast, a lit patch for a deflection. New shaders `particles\nlc_field` and `particles\nlc_pulse`.
- **Script:** `level.nlc_burer_fx(name, distance)` shows an effect in front of the camera (`deflect`, `tele`, `blast`, `aoe`).
- **Required game data:** `creatures\m_burer.ltx`, `shaders\r3\nlc_shield.h`, `nlc_field*`, `nlc_pulse*`, `particles_nlc_field.s`, `particles_nlc_pulse.s`, `particles\nlc\burer_*`.

## nlc-3.612.57 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6E09BE40AFF1C9394652D9CC57785E3D6E250B854FF3063119C63A99064C9D4B` (archived with its PDB in `nlc_tools/builds/20261222_024847_6e09be40`).
- **Status:** runtime pending. Fix of .56 (`docs/BURER_REDESIGN.md` 8.19, 8.20).
- **Crash fix.** Shooting a dead burer crashed .56 (`CBurer::nlc_unseen_hit` read the visual memory of a monster that had left its group). `nlc_sees_enemy`, `nlc_unseen_hit` and `nlc_catch_bullet` now return for a dead burer; `nlc_puppet_release` had the same read when it died with an empty gun.
- **Required game data:** as .56, with the newer `shaders\r3\nlc_shield.h` (softer shield) and `creatures\m_burer.ltx`.

## nlc-3.612.56 (2026-12-22)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `BD77E80916C6730B189606E10EFD1D2569B0AFBFFE83783897EBCC7DF7BF6A25` (archived with its PDB in `nlc_tools/builds/20261222_021124_bd77e809`).
- **Status:** runtime pending. Burer pass 7 (`docs/BURER_REDESIGN.md` 8.16-8.18).
- **Burer push without wall damage.** No collision damage while the push holds the actor's speed (`CPHMovementControl::BlockDamageSet`); something in the way ends it with one small strike; the leftover speed is capped under the crash speed. Objects thrown at the actor still hurt meanwhile (`nlc_push_*`).
- **Grazing wave.** The committed gravi wave gives its full hit only to a target visible from its cast point; a hidden one within the radius loses a little stamina and the wave flies on (`nlc_gravi_graze*`).
- **Aim memory.** Cover search, peeking and the bullet return use the part the burer last saw; the first-person camera counts as a second point of the head (`nlc_cover_aim_memory_ms`, `nlc_expose_eye`).
- **Shield effect.** A looping field drawn by the new shader `particles\nlc_shield` (a sphere met along the view ray, distortion pass), wearing thin with the strain, a pulse per blocked hit, a break; ground dust, a point light, a hum rising with the strain (`nlc_shield_fx*`, `nlc_shield_hum*`). The passive deflection has its own spark.
- **Caught bullets.** Held ones are drawn as glowing streaks that swing to the target and heat up (`CBulletManager::nlc_streaks_set`); returned ones fly at `nlc_catch_return_speed` with their full damage and are always drawn (`SBullet::flags.nlc_returned`).
- **Particles: runtime colour scale.** `IParticleCustom::nlc_set_color` / `CParticlesObject::nlc_set_color`, default 1.
- **God mode keeps stamina full** and drops condition changes queued meanwhile. Burer stamina drains are not applied in god mode; with `nlc_burer_debug` they are logged against a simulated bar.
- **Burer log:** hits taken while it does not see the player, a line every 2 s while unseen, pause marks.
- **Required game data:** `creatures\m_burer.ltx`, `shaders\r3\nlc_shield.*`, `nlc_shield_distort.ps`, `particles_nlc_shield.s`, `particles\nlc\burer_*`, `textures\fx\nlc_shield_*.dds`.

## nlc-3.612.55 (2026-12-21)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `7A675AAAE1317A7AC8B7F112721EC5292D025E9786326C1276B1260C7F0DF242` (archived with its PDB in `nlc_tools/builds/20261221_003718_7a675aaa`).
- **Status:** runtime pending. Burer pass 6 (`docs/BURER_REDESIGN.md` 8, 8.15).
- **Burer exposure probe.** `burer_nlc6.cpp`: every 150 ms, rays from the burer's head to 11 actor bones (see-through faces by their transparency, dynamic objects solid except its own held props); a weighted exposure share, a vital flag (head, neck, chest) and an aim bone. `nlc_sees_enemy` (stock sight or a fresh probe) now gates the gravi start, stare, pull, puppet, tug and gaze; anti-aim asks the new virtual `CBaseMonster::nlc_anti_aim_sees_actor`. Logged as `[burer] expose`.
- **Squeeze and exposure strike.** A stamina drain while a vital part stays in view (`nlc_squeeze_*`, scaled by psy protection, off with the glass-beads ward); a new cast `eStateBurerAttack_Strike` hits the exposed bone (`nlc_strike_*`, bone re-checked at the hit moment, so a duck dodges it).
- **Committed gravi wave.** The aim is locked at the charge on a part the burer sees (chest, pelvis, head, legs), cast from chest height (`nlc_gravi_cast_height`), flies past the point by `nlc_gravi_overshoot` and hits only within `nlc_gravi_hit_radius` of its path; a finished wave counts a miss, `nlc_gravi_miss_relocate` misses move the burer. It now stops at the first opaque wall with a burst (`nlc_gravi_wall_stop`). On a hit: stamina loss and a recovering camera inertia.
- **Cover / peek loop.** `nlc_cover_pick` picks a cover hidden from the enemy at least `nlc_cover_shift_deg` round from the last cast spot, paired with a peek point that has a cast line; the burer holds cover until the blast is nearly ready, peeks, casts and relocates (`nlc_peek_*`).
- **Floor pull.** A target 2.2-7.5 m above or below whose vital part is in view is pulled along a ballistic arc (`ph_world->Gravity()`), swept for slabs, railings and walls, landing checked for anomalies; the actor's flight is steered per frame and ends on landing, a hit or a blocker (`nlc_floor_pull_*`, one per 10 s over all burers). The roof pull's flight is swept the same way when the floor pull is on.
- **Camera inertia hold and recovery.** The repulse and the wave call `bind_monster.burer_cam_inert(source, value, hold_ms, recover_ms)`.
- **Required game data:** `creatures\m_burer.ltx`, `scripts\binders\bind_monster.script`, `scripts\params\params.script` (the exe calls `burer_cam_inert`).

## nlc-3.612.54 (2026-12-19)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6F7BCDDED12D4CED712D2BB91D03F6A2BBF07C3E9AF37DC011E4EAA31AA06CF6` (archived with its PDB in `nlc_tools/builds/20261219_232103_6f7bcdde`).
- **Status:** accepted 2026-12-19. PDA tab row fitting (`docs/PDA_TAB_LAYOUT_DESIGN.md`).
- **PDA tabs no longer run into the battery label.** `RearrangeTabButtons` packs the row against `fit_right` from `pda.xml` and keeps room for `reserve_text` (`pda_tab_reserve`): `//` separators first, then `/`, then its own font instance `font_pda_tabs` scaled down until the row and the reserve fit (down to 0.5). The row is laid out again on every PDA open, so the font size option and resolution changes apply. A marker window `pda_tab_status_slot` after the row carries the position and font for the battery label (`ui_pda_addons.script`). Logged as `[PDA tabs] layout pass N (font k=..)`.
- **PDA clock fits its box.** When `fit_text` (`00:00 00/00/0000`) is wider than the clock title, the clock switches to `font_pda_clock` scaled to fit (`timer_frame_line fit_font/fit_text`).
- **News and task lists rewrap after a font size change.** Their items are wrapped once when added; the PDA now rebuilds the news list and reloads the task list on the first open after `g_font_scale_x/y` changed.
- **Required game data:** `fonts.ltx`, `ui\pda.xml`, `ui\ui_pda_add.xml`, `text\rus|eng\st_pda_he.xml`, `scripts\ui\ui_pda_addons.script`.

## nlc-3.612.53 (2026-12-19)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5FFCA82888B8703AD76743A5CDA05D58663A987EBB6755B02271309FDFEBEDF4` (archived with its PDB in `nlc_tools/builds/20261219_001915_5ffca828`).
- **Status:** runtime pending. Particle end-of-life fade and hybrid lighting (`docs/PARTICLE_LIGHTING_DESIGN.md` 13-15), stealth sky-cube weighting (`docs/STEALTH_DESIGN.md` 22).
- **Particles of listed effects fade out before their own kill age.** `IParticleManager::GetKillAge` reads the effect's `PAKillOld` age; `ParticleRenderStream` fades each particle over the last `min(end_fade_frac x kill age, end_fade_ms)` (alpha for blend, colour for add / xadd / alpha_add, none for mul). Opt-in list `[particle_fade_end]` in `particle_light.ltx` (`hit_fx\group_items\`, `amik\hit_fx\`); effects killed younger than `end_fade_min_age` keep the cut. Fixes debris chunks of bullet hits vanishing whole.
- **Particle weather light per corner.** `particle_nlc.vs` works out the weather light and sky access (rain map read in the vertex stage) for each corner; the pixel shaders add only the player's torch. Lit pixel shaders drop from 151-157 to 124-130 static instruction slots. Shaders only.
- **Stealth: sky light weighted by the weather's ambient cube.** The engine measures each sky texture's `#small` cube (DirectXTex, logged as `[env] sky ambient`), blends it with the weather keys (`nlc_sky_ambient`) and weights the sky term of NPC vision with it (`sky_cube_ref` / `_min` / `_max`, `sivol_stealth_cfg.script`); `nlc_stealth_actor_light` / `nlc_stealth_env_light` return the factor as a 5th value for the NVD scripts. The bloodsucker's night check keeps the raw value.

## nlc-3.612.52 (2026-12-18)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `B89F6AD1B04E9A8A11A289B5F2447B0F894E93E65A869A1ED945C62B75AFA265` (archived with its PDB in `nlc_tools/builds/20261218_184602_b89f6ad1`).
- **Status:** runtime pending. Particle lighting and soft fade (`docs/PARTICLE_LIGHTING_DESIGN.md` 12).
- **Particles dim in the dark.** Forward particles get one pixel shader per blend mode (`particle_blend/_add/_aadd/_mul/_mul2x.ps`, `particle_nlc.vs`): lit particles (smoke, dust, splashes, debris, leaves) scale with the weather light (ambient + sun x sky access from the rain map), the player's torch lights them, emissive ones (fire, sparks, glows, flashes) keep their look. The class per effect comes from `config\environment\particle_light.ltx` (effect name, texture, keyword, shader default), live through `ssfx_ptcl_reload`. Additive and multiply particles now fade in fog. Console: `ssfx_ptcl_env` (menu slider), `ssfx_ptcl_floor`, `_curve`, `_torch`, `_fog_fix`, `_debug`, `_info`.
- **Particles fade instead of vanishing.** Effects of the `hit_fx` / `anomaly2` grace list keep their last particles past their time limit (up to 3 s); particles let go by their owner (anomaly soft stop, now the default for every zone; an object removed or picked up; an anomaly switched off) fade out through `CParticlesObject::SoftRelease`.

## nlc-3.612.51 (2026-12-17)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0E21EF44B9AA9DD156F1B03CAC6948BD70BDD6DB5F655155108BEE619FA0E2DA` (archived with its PDB in `nlc_tools/builds/20261217_220046_0e21ef44`).
- **Status:** runtime pending. Release build for testers after the Quark A/B (`docs/QUARK_PERF_PORT_DESIGN.md` 5.4-5.5).
- **Terrain pre-pass and grass tile occlusion off by default.** In the A/B both cost 0.3-0.45 ms per frame instead of saving time, also with maximum grass. The switches stay (`r2_terrain_z_prepass`, needs a game restart; `r__detail_occlusion`, live).

## nlc-3.612.50 (2026-12-17)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `F62DB3F0EE1DDC568387FB4E9077568D32C7A6147D7C827A8F0B882D73F20B95` (archived with its PDB in `nlc_tools/builds/20261217_141442_f62db3f0`); Tracy build `734E7233FA8661BB9DFD7A5BFC5DD334E9786F437F07CE443ED18BBB46085303` (`nlc_tools/builds/20261217_142303_tracy_734e7233`).
- **Status:** experimental, runtime pending. Follow-up to the 3.612.49 A/B (`docs/QUARK_PERF_PORT_DESIGN.md` 5.2-5.3).
- **Terrain colour pass moved before the grass.** With the terrain depth pre-pass on, the terrain colour pass now draws right after the terrain depth pass, before the other static geometry and the grass (where terrain was drawn before the pre-pass). Drawn after the grass it cost 0.2-1.15 ms per frame depending on the view (`r4_R_render.cpp`).

## nlc-3.612.49 (2026-12-16)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `12E142BD87190FFFB08463FB2DD240255919494C2F17380566114689F755E484` (archived with its PDB in `nlc_tools/builds/20261216_195556_12e142bd`); Tracy build `E9511E3FA4FFAEE63BB7CA300A71D02419CEC19600977D8E58574AA586D6D637` (`nlc_tools/builds/20261216_200000_tracy_e9511e3f`).
- **Status:** experimental, runtime pending. Quark performance batch 1 (`docs/QUARK_PERF_PORT_DESIGN.md` 5.1); every item has its own switch for A/B.
- Terrain Z-prepass (`r2_terrain_z_prepass`, default 1, applies at level load / `vid_restart`): HQ terrain gets a depth-only pass with its own vertex shader before the scene and its colour pass (ZFUNC EQUAL) after grass, so the terrain pixel shader runs only on visible terrain. Fixes an upstream double colour pass of parallax terrain (the terrain pixel shader ran twice per pixel, also with the prepass off).
- Grass tile occlusion predication (`r__detail_occlusion`, default 1, live): 16 m grass tiles behind terrain / buildings are skipped by the GPU through occlusion predicates (no CPU wait); Tracy plots `grass tiles*`.
- Grass backlog over two cache rows (load, teleport) decompressed on all cores (`r__detail_mt_decompress`, default 1).
- Light occlusion queries are given back without spinning on the GPU when a light dies or the renderer resets.
- Static-lamp shadow cache (`r__light_shadow_cache`, default 0, live; 32 MB page while on): static casters of still lamp faces drawn once into a cache cell, copied each frame, dynamic casters and trees on top; Tracy plots `smap cache*`. Lamp shadow visibility tests now count static casters only (dynamic casters drawn right after, same shadow map).
- Play-time load timing: `! [LOAD HITCH] model|texture <name> <ms>` for single loads over 4 ms during play (`r__load_hitch_log`, default 1); Tracy zones on model create (file read / build) and texture load.

## nlc-3.612.48 (2026-12-16)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `CC88EF28C2DB6E6D895FA2C532A2AB8476B83E4EFE53BB6CBC84D6E9560D7096` (archived with its PDB in `nlc_tools/builds/20261216_155145_cc88ef28`).
- **Status:** experimental, runtime pending. SSS 24 pass 2 (`docs/SSS24_UPGRADE_DESIGN.md` 9.12-9.14).
- Constant buffers: a constant is written with its declared size (`float` / `float2` / `float3` no longer overwrite the next packed constant, from xray-monolith PR #736); writes past the buffer are dropped and logged once in release.
- Sun cascade delay: the skip decision runs before the fit, each cascade tests its own limits (before, the near cascade forced every cascade every frame), a skipped cascade hands its stored exit rays on, a chained cascade is redrawn with a redrawn nearer one when the view moved (no lit seam); skip ratio logged while a delay is set.
- Grass thinning by view angle (`r__detail_lod_layers`, 0 = off, from Quark 1.5.2-1.5.3): beyond 15 m only the share of blades needed for that many layers along the view ray is kept, chosen by a fixed per-blade rank; dropped blades fade out; small far blades fade before the discard cut.
- Required game data: `ssfx_sss.h` / `ssfx_sss.ps` / `ssfx_sss_lights.ps` (rays on the 24-bit depth), `mblur.h`, `screenspace_dof.h`, presets and the Shaders menu row (lamp shadows on all surfaces off).

## nlc-3.612.47 (2026-12-16)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6E54D7E2E29BC1EC83D0D4E1E9D2AD1B7942E553A6F13349DA84F16E2D81EFC5` (archived with its PDB in `nlc_tools/builds/20261216_135109_6e54d7e2`).
- **Status:** experimental, runtime pending. Screen Space Shaders 24 update (`docs/SSS24_UPGRADE_DESIGN.md` 8-9).
- SSFX: rain ripple GPU simulation and terrain height atlas before the G-buffer (`phase_ssfx_pre_gbuffer`); SSS 24 water waves (height + caustics, normals with mips); colour targets with mips get `GENERATE_MIPS`; new shader constants `ssfx_timedelta`, `m_prev_to_curr`, `ssfx_terrain_atlas`, `nlc_wind_scroll`.
- New switches: `ssfx_ao_radius_fix` 0-2 (2 = SSS 24 AO term, default), `ssfx_sss_v24`, `ssfx_sss_lights_all` (Shaders menu row), `ssfx_docc_v24`, `ssfx_rain_ripples_sim`, `ssfx_cascades_delay` (per-cascade sun shadow refresh, 1,1,1 = off), `r__detail_lod_distance` (far-grass LOD vertex shader, 0 = off; Lua `normal_lod` element), `r__trees_branches_cull_none` (two-sided branches, restart).
- Required game data: the SSS 24 shader set in `gamedata/shaders/r3` (new `ssfx_rain_sim.s`, `ssfx_rain_ripples*.ps`, `ssfx_terrain_build.ps`, `ssfx_water_waves_build.ps`, `ssfx_timedelta.h`, `common_brdf.h`, `sload.h`, `deffer_grass_lod.vs`, `shadow_direct_terrain.vs` and the edited water / terrain / SSS / AO files), three `ssfx_water_*` textures, the Shaders menu row and presets.

## nlc-3.612.46 (2026-12-15)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1FB89638B830D2F24959CA42588D6728F2FFAF0AA52B1C267BC5944D36B9272F` (archived with its PDB in `nlc_tools/builds/20261215_183619_1fb89638`).
- **Status:** experimental, runtime pending. Gait clock pass 4 follow-up (`docs/GAIT_CLOCK_DESIGN.md` 13.8).
- HUD: weapons of the grenade-launcher class (`CWeaponMagazinedWGrenade`, own `PlayAnimIdle`) get the same gait gates as `CHudItem::TryPlayAnimIdle`: sprint keys against a wall end the sprint clip, and the moving clips switch to idle while blocked (pass 3 / 4 fixes now cover these rifles).
- Required game data: none new (`config/misc/nlc_gait.ltx` walk / crouch nominal speeds remeasured, config only).

## nlc-3.612.45 (2026-12-15)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `34E6A7B5721A1F2182A00CA2AFF72C79AAFBCCB9E1CA64B55FA273104E89DC98` (archived with its PDB in `nlc_tools/builds/20261215_182024_34e6a7b5`).
- **Status:** experimental, runtime pending. Gait clock pass 4 (`docs/GAIT_CLOCK_DESIGN.md` 13).
- Gait clock: the right-contact share of a stride is clamped to `r_min` / `r_max` (0.42-0.58) before the limp shift, so an uneven step row can not make a double step / double dip; the camera and weapon bob blend their split and gait / crouch amplitude over `bob_r_smooth` / `bob_amp_smooth` (no snap on run / walk / sprint / crouch / direction changes); a stop finishes the stride at `settle_rate` (2 strides/s) at least and both bobs fade from the key release; camera landing dip from the actor landing event (`land_*` keys, x `cam_bob_k`; the weapon keeps its own landing kick).
- HUD: sprint keys held against a wall end the weapon's sprint clip (sprint end clip, then idle) and restart it when the body moves again.
- Locomotion: built-in defaults match the accepted revision 10 values; the debug mode label shows `hold` at a steady speed.
- Required game data: `config/misc/nlc_gait.ltx` (pass 4 keys), `config/creatures/m_stalker.ltx` (six actor step rows evened out).

## nlc-3.612.44 (2026-12-15)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `A6D83FE61DA852FE4C470543BF979883EA4A50068AB2335B407E06FD08A0B66F` (archived with its PDB in `nlc_tools/builds/20261215_130727_a6d83fe6`).
- **Status:** experimental, runtime pending. Gait clock pass 3 (`docs/GAIT_CLOCK_DESIGN.md` 12) and the locomotion pass (`docs/LOCOMOTION_DESIGN.md` 9).
- Gait clock pass 3: the weapon bob runs on the gait clock (dips with each footfall in step with the camera, follows the real speed, fades when blocked by a wall); the HUD moving / sprint loops, an empty-hands scripted loop listed in its section's `hud_follow_gait`, and the `[hud_movement_layers]` layers play at the gait cadence (0.6-1.4) and switch to idle while blocked; exhaustion (stamina below 35%) strengthens the camera and weapon bob and, standing, gives the camera a share of the hands' breathing clip; `snd_steps_k` (0-2, saved): the player's own step volume as an audible gain only (`ref_sound_data::nlc_hear_k` on the emitter base volume), NPC hearing unchanged; the clock coasts through the locomotion brake and uses the diagonal strafe weight.
- Locomotion: player acceleration / braking / turning inertia by moving mass, stamina and exo assist (`nlc_locomotion.*`, `g_nlc_loco`, `g_nlc_loco_debug` 0-3, `g_nlc_loco_reload`, `level.nlc_set_actor_loco_assist` / `nlc_set_actor_loco_mod`, outfit keys `nlc_loco_mass` / `nlc_loco_turn_k`); diagonal movement speed fix (`diag_exp`).
- Required game data: `config/misc/nlc_gait.ltx`, `config/misc/nlc_locomotion.ltx`, `config/system.ltx`, `config/misc/all_outfits_nlc.ltx`, `config/misc/items/anim_items/anm_other.ltx`, options menu (`ui_mm_opt.xml`, `ui_mm_opt_sound.script`, `ui_mm_opt_main.script`, `ui_st_mm.xml` rus / eng), scripts `sivol_sprint_hands`, `sivol_exo`, `sivol_weapon_inertia`, `params`, `sivol`.

## nlc-3.612.43 (2026-12-11)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `3DD22DB62E9DCA1B0FB05B5872F5B2B57C67B4C7A04FA73A40488A8CB8F6137B` (archived with its PDB in `nlc_tools/builds/20261211_155248_3dd22db6`).
- **Status:** experimental, runtime pending. Gait clock round 2 (`docs/GAIT_CLOCK_DESIGN.md` 11.2).
- Loop seam: `motions_value::load` marks a motion whose last key is not a copy of the first (`CMotionDef::nlc_open_loop`; rotation over 32 quantization steps, about 0.1 deg, or translation keys differ). Looping blends of such motions wrap at the full `timeTotal` (`CBlend::nlc_open_loop`, `CBlend::loop_length`), so the last key interpolates into the first instead of being skipped. Closed loops and stop-at-end blends are unchanged. `CStepManager::get_blend_time` uses the loop length.
- Gait lock: speed, target and wrap use `CBlend::loop_length` (the lock fought the engine's early wrap every cycle and snapped the leg back to the start). `g_nlc_gait_debug 2` logs each locked clip start (from / to fraction, open or closed loop, scale).
- Required game data: `config/creatures/m_stalker.ltx` (actor back and strafe contact rows, provisional), `config/misc/nlc_gait.ltx` (`blend_scale_min` 0.4).

## nlc-3.612.42 (2026-12-11)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `A3FD3B5B79B9584A09A73D22FD28CBA1E67B44399BC3AC9EEB16CC428F983F78` (archived with its PDB in `nlc_tools/builds/20261211_145757_a3fd3b5b`).
- **Status:** experimental, runtime pending. Gait clock (`docs/GAIT_CLOCK_DESIGN.md`).
- New `nlc_gait.cpp/.h`: one stride phase for the player from the real horizontal speed and the movement state (rate = nominal rate x (speed / nominal speed)^k, clamped; still filter against walls; settles on the last contact at a stop; holds in the air and on ladders). Config `gamedata/config/misc/nlc_gait.ltx`.
- Steps: `CStepManager::fire_step` (the old per-foot body: sound with AI range, ripple, particles, `on_footstep`, camera fx) and `nlc_step_params`; the actor's step manager yields to the clock (`nlc_gait_owns_steps`) while it walks on the ground and keeps its timer for landings, ladders and the clock switched off. Power still comes from the current legs clip's step-table row. With the visible body shown, ripples and particles come from the puppet's feet.
- The hidden actor legs blend and the puppet's moving blend play at the clock rate and are pulled onto its phase (clamped time scale, `blend_scale_min/max`, `puppet_blend_scale_max`). `[nlc_gait_actor_legs]` overrides actor legs cycles at visual load (slow walk forward on `norm_walk_fwd_1`).
- Headbob (`CEffectorBobbing`): dip on each contact, sway toward the planted foot, amplitude per gait x speed ratio x `cam_bob_k`; limp (leg injury level, side from the weaker leg; exhaustion without side) deepens the hurt-side dip and lean x `cam_bob_limp_k`, slows the steps and makes the rhythm uneven. Legacy bob kept for `g_nlc_gait_clock 0`, scaled by `cam_bob_k`.
- Console: `cam_bob_k`, `cam_bob_limp_k` (0..2, saved), `g_nlc_gait_clock` (saved), `g_nlc_gait_debug` 0..2 (not saved; 2 logs each step and the clip fraction of each foot's lowest point per cycle), `g_nlc_gait_reload`. Script: `level.nlc_gait_class()`, `level.nlc_gait_moving()`.
- Also in this build: `CInventoryItem::net_Destroy` clears the HUD pick-up item and the inventory target when they point at the destroyed item (placement tool crash).
- Required game data: `config/misc/nlc_gait.ltx`, `config/system.ltx` (include), `scripts/sivol/sivol_visible_body.script`, menu rows (`config/ui/ui_mm_opt.xml`, `scripts/ui/ui_mm_opt_gameplay.script`, `scripts/ui/ui_mm_opt_main.script`, `config/text/rus/ui_st_mm.xml`, `config/text/eng/ui_st_mm.xml`).

## nlc-3.612.41 (2026-12-11)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `7433C7DF402A4DEE5D4895D6A661DB7818F6FC14A4879CBF5B7DC539BE07155E` (archived with its PDB in `nlc_tools/builds/20261211_064402_7433c7df`).
- **Status:** experimental, runtime pending. Placement tool (`docs/PLACEMENT_TOOL_DESIGN.md`).
- `game_object:nlc_set_pose(pos, angle, fix_mode)`: puts an unparented, non-living object at a pose (angle in the `o_Angle` XYZ convention) through `CPhysicsShell::SetGlTransformDynamic`, zeroes its velocities, fixes (1), releases (2) or keeps (0) every element, wakes the shell; objects without a shell get XFORM + spatial only. Refusals are logged as `! [nlc_set_pose]`.
- `game_object:nlc_visual_bbox()`: local-space `Fbox` of the visual. `level.nlc_ray_static_normal(start, dir, range)`: unit normal of the static triangle a ray hits, facing the ray origin.
- Required game data: `sivol_placer.script`, `sivol_placements.script`, `ogse_signals_addons_list.script`, `ui_main_menu.script` (F5), `sak_off_corpses.script`, `config/ui/ui_sivol_placer.xml`, `ui_custom_msgs.xml`, `ui_custom_msgs_16.xml`, `config/misc/sivol_placements.ltx`.

## nlc-3.612.40 (2026-12-11)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9C82D0119E37375477EE21675C284482481E54E2EAE3702196C00C9A422E8D14` (archived with its PDB in `nlc_tools/builds/20261211_053129_9c82d011`).
- **Status:** experimental, runtime pending. Artifact tier icons (`docs/ART_TIER_ICONS_DESIGN.md`).
- New option `g_art_tier_icons` (bit `ILF_ART_TIER_ICONS` of `psInvLayoutFlags`, default on): an item section's `icon_section_alt` names the section its icon is read from (`CIconParams::Load`). `CIconParams::Refresh` reloads an item's params once the switch changed; `CInventoryItem::m_icon_params` is read through `IconParams()`, which refreshes it.
- Required game data: `gamedata/config/misc/artefacts_tier_icons.ltx`, `artefacts.ltx`, `artefacts_dynamic.ltx`, `gamedata/textures/ui/ui_icon_equipment_17.dds`; the Interface option row (`ui_mm_opt.xml`, `ui_mm_opt_gameplay.script`, `ui_mm_opt_main.script`, `ui_st_mm.xml`) and the script icon readers (`dsh`, `windows`, `sak`, `kotovod`, `spawner`, `ui_barter`).

## nlc-3.612.39 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `2FD4C0EE56D87F17FE8A9B94CB8769A42B22F6366D364907079379613E765804` (archived with its PDB in `nlc_tools/builds/20261209_135539_2fd4c0ee`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 32).
- The `nlc_aom_prefer` pounce gate moved from the attack-on-move state to `CBaseMonster::check_start_conditions` (`m_nlc_aom_prefer_until`, refreshed while the preferring approach runs, 4 s after it): it now also holds through a standing-melee interlude, where the pounce used to start.
- `nlc_aom_runup_dist`: an approach that prefers the running bite rolls at the start of its run-off, runs to at least this far from the enemy (at most 3 s; the run-off point moves out past it), then closes at run speed.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`; `nlc_jump_debug_log` turned on for dog, pseudodog, cat and bloodsucker (`m_dog.ltx`, `m_pseudodog.ltx`, `m_cat.ltx`, `m_bloodsucker.ltx`) for the 32.4 measuring pass.

## nlc-3.612.38 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `4348559C80655472AF5CC0D1B5F698F05BAA19CF2936AAF6B2F87E39EC9747F3` (archived with its PDB in `nlc_tools/builds/20261209_133003_4348559c`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 31).
- The standing melee of attack-on-move monsters does not start while the attack-on-move bite plays (`CBaseMonster::m_nlc_aom_biting`); it cut slow running bites under 1.9 m.
- The `nlc_aom_prefer` roll survives a short (3 s) interlude in another attack substate, such as the standing melee; it re-rolled on the return and a 2 m pounce followed.
- No game data changes.

## nlc-3.612.37 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `C3FBF6156AA8AA8C486085EE25DC7ADC4AA28687D8887798D47EEE0F16701C30` (archived with its PDB in `nlc_tools/builds/20261209_131055_c3fbf615`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 30).
- `nlc_aom_prefer = chance, dist`: each attack-on-move approach rolls once; when it wins, no jump starts inside `dist` during the go_close phase (the running bite gets its window). Snork.
- `[jump_hit]` names the chimera's own jumps (`chimera attack`, `chimera prepare (crouched)`); the crouched prepare jump was logged as "attack".
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`, `gamedata/scripts/sivol/sivol_chimera_roar.script`, `sivol_psy_vision.script`.

## nlc-3.612.36 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `B1EAE528E0C4F84EE1CAF8144334B066D6C77E5B34DCDB95A01B0D91A506A697` (archived with its PDB in `nlc_tools/builds/20261209_124559_b1eae528`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 28, batch B).
- `nlc_aom_commit`: no jump starts while the attack-on-move bite runs (the pounce cut it). Snork.
- Chimera: `nlc_chimera_attack_max_dist` (no attack leap from farther; a prepare leap closes in), `nlc_chimera_aimed_delay_ms` (the attack leap waits longer while the enemy aims at it).
- Script export `game_object:nlc_monster_frenzy(ms)`: no positioning leaps or jukes and no prepare phase for this long; the chimera roar starts it.
- The first aggressive sound after a positioning jump no longer snarls (once per juke).
- `nlc_land_turn_on = all | miss | hit` replaces `nlc_land_turn_miss_only` and `nlc_land_turn_skip_miss`; an `in_place` token in `nlc_jump_land_line_steps` replaces `nlc_jump_land_in_place`.
- The `[jump_phys]` physics diagnostic is removed.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`, `gamedata/scripts/sivol/sivol_chimera_roar.script`, `sivol_psy_vision.script`.

## nlc-3.612.35 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `41B32A6C7BD0B438386E29CD6FC0C1DC4F21ED7BE5C74437042F61E1D9FE75DA` (archived with its PDB in `nlc_tools/builds/20261209_120512_41b32a6c`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 27.4).
- `nlc_jump_hit_min_ms`: no jump hit (the in-jump test and the glide clip's attack params) before the launch or within this many ms after it; landing clips keep their hits. Snork only (its hit landed on the takeoff frames).
- Chimera prepare leaps: `nlc_chimera_prepare_aim_deg` (launch within this of the target; attack leaps keep 20 deg), `nlc_chimera_prepare_crouch` (no crouch clip before a prepare leap), `nlc_chimera_run_leap_heading` (the running prepare leap's heading gate, was 45 deg), `nlc_pos_prepare_land_speed` (the prepare leap's landing clip speed, crouched and running).
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`.

## nlc-3.612.34 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `879CDD63F1C0DE81E95A1ACEFA3FF1EAF92AD0E60C38CC74432995C86ABAA36B` (archived with its PDB in `nlc_tools/builds/20261209_094512_879cdd63`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 25).
- `nlc_jump_land_line_steps`: shorter landing run-out lines tried after the first fails, every failure logged with its reason; `nlc_jump_land_in_place`: an attack jump with no run-out plays its landing clip in place (it ended at the touch-down: a missed leap had no landing and left no opening).
- `nlc_land_turn_skip_miss`: no landing turn boost after a missed attack jump.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`; script `gamedata/scripts/sivol/sivol_chimera_roar.script` (roar shaky hands).

## nlc-3.612.33 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5461D9BF4F3EF9DC2615569BADB40E184BA3CFDCB96E1A52141EFE4FF6413DD0` (archived with its PDB in `nlc_tools/builds/20261209_092439_5461d9bf`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 24).
- `nlc_pos_juke_after_attack_ms`: no juke (the hit-react juke included) until this long after an attack jump ends; a snork juked in the frame its attack jump landed.
- `nlc_chimera_rotate_max_ms`: the chimera attack state's turn in place before a jump gives up after this, releases the path and the movement, restarts the jump timeouts and picks again; logged with the angle, target distance and height (a crouch-turn looped 9.6 s with the player on a truck).
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`.

## nlc-3.612.32 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1E6489BD53E1F43CCC260E2202FD63B69A7884B73F5A6F2173FD6A65AD6EE609` (archived with its PDB in `nlc_tools/builds/20261209_090912_1e6489bd`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 23).
- A juke with its own landing clip (the snork roll) plays the clip in place when the landing run-out path cannot be built; it used to end at the touch-down. The path and the movement are stopped first (a failed build could leave a stale path enabled). A `[jump_hit]` line logs every failed run-out path.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx` (`nlc_jump_phys_grace_steps` back to 4: the ground-control loss on the second physics step is a real, rare second cause).

## nlc-3.612.31 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5DF5849F77B2CD9957D88656C734D01E895DF0E83747F0FC3D33541E754C903C` (archived with its PDB in `nlc_tools/builds/20261209_084952_5df5849f`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 22).
- Launch brake fix: `nlc_jump_hold_path` species take no path movement while in jump flight (`CMovementManager::move_along_path`, `CCustomMonster::nlc_jump_in_flight`). The old path ran on for a frame after the launch and moved the body kinematically (`SetPosition` + `DisableCharacter`), which cancelled the jump.
- `nlc_jump_min_vy_all`: the minimum takeoff speed up (`nlc_jump_min_vy`) applies to every jump of the species, not only forced ones (a flat or downward jump slid out on the ground).
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx` (hold path, min vy 2 for every jump, `nlc_jump_phys_grace_steps` back to 0).

## nlc-3.612.30 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `E16D9B9400EBF56FE53988A51FD769BED25E49C93EDCDD0E8A1E09F476A79EFC` (archived with its PDB in `nlc_tools/builds/20261209_082925_e16d9b94`).
- **Status:** diagnostic build, runtime pending (`docs/CHIMERA_SNORK_REDESIGN.md` 20-21).
- `[jump_phys]` log for the 8 physics steps after a monster jump launch (species with `nlc_jump_debug_log`): `Jump()`, each `PhTune` (velocity and the control / contact flags at the start, after the jump block, after `ApplyAcceleration`), each step's velocity before and after `SafeAndLimitVelocity`, and every `SetVelocity`, `SetPosition`, `SetAcceleration`, `Disable` on that character in the window.
- Review notes from .29: the jump grace and the diagnostic reset in `CPHSimpleCharacter::Destroy`; a null guard in the relaunch log line.

## nlc-3.612.29 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0CF4FAFD4E9A4ACA805CC6483A054DCD23313F07F064BB07E6B8AA03965E0C9B` (archived with its PDB in `nlc_tools/builds/20261209_080409_0cf4fafd`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 19).
- `nlc_jump_phys_grace_steps`: for this many physics steps after a monster jump launch a ground contact does not give the control back (`CPHSimpleCharacter::PhTune`); a launch from a run lost its whole velocity to the ground control. Off unless set.
- A relaunch re-times the running glide clip to the new flight (the landing clip played in the air and was skipped).
- `nlc_jump_pass_bushes`: the jump trajectory test ignores physics-passable materials (`CObjectSpace::BoxQuery` `skip_passable`). Chimera only.
- The relaunch log line prints the body velocity.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`.

## nlc-3.612.28 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1AF3337A12A15935E6EABCC141265B260B48D18D128E502AED748C7AF50F80DA` (archived with its PDB in `nlc_tools/builds/20261209_074243_1af3337a`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 17).
- Stuck jump test from 50 ms (rise under 0.04 m before 120 ms): a braked positioning launch relaunches after about 50 ms; the launch probe logs the body velocity at 60 ms.
- `nlc_pos_juke_land` takes a clip name (the juke's own landing clip) and `nlc_pos_juke_land_speed` its speed.
- Siege: `elev_direct_h` (a jumper attacks an enemy up to this high with its own jumps, `elev_direct_ms` without a jump hands over to the siege), `elev_shot_policy = strike` (shot or suppressed: strikes on, no retreat); the chimera's attack state holds the siege through a 1.5 s want flicker.
- Required game data: `gamedata/config/creatures/m_snork.ltx` (faster bound, somersault landing, direct 2 m, no watcher), `m_chimera.ltx` (direct 6 m, strike, no watcher, quicker jump-up tries).

## nlc-3.612.27 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `5C86FB9BC5B90F7A8DAA6FEBF907BFEEA501C1E2DBB957885DAD5D5293B12576` (archived with its PDB in `nlc_tools/builds/20261209_071130_5c86fb9b`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 16).
- Chimera siege: `ChimeraAttackState` hosts the siege substate (the chimera was excluded for its own attack state); the handover waits for a jump in flight; the siege jump-up passes the state's jump gate. `elev_jump_min_dist` / `elev_jump_max_dist` override the perch-strike band.
- `nlc_pos_juke_factor`, `nlc_pos_juke_end`: a juke's own arc and landing distance (the snork's juke becomes a forward bound).
- Jump logs (`nlc_jump_debug_log`): a launch line (planned velocity, apex, angle to the heading, run speed) and a +120 ms probe (physics state at 0 / 60 / 120 ms, moved, rise); a stuck jump that may not relaunch logs once; a hit window that ends without a juke roll logs why.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx` (`jump_max_height` 9, elev keys). Same deploy: `sivol_chimera_roar.script` (ceiling drain).

## nlc-3.612.26 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `176CAAAE65F8B40B071EEEFE078CAEC4C6F9F5ACD5E46EBB9D75825F40308E3E` (archived with its PDB in `nlc_tools/builds/20261209_063900_176caaae`).
- **Status:** experimental, runtime pending. Chimera and snork pass (`docs/CHIMERA_SNORK_REDESIGN.md` 15).
- Hit reaction: a hit by the current enemy opens a 700 ms window (one per 1.5 s). `nlc_pos_hit_juke` rolls the juke at once (no aim needed) with that much added chance; `nlc_snake_hit_roll` turns a "snake no" approach on.
- `nlc_pos_hp_min`: no jukes, positioning legs or weave below this health (the damaged threshold still gates as before).
- `nlc_jump_relaunch_min_flight`: no stuck relaunch for shorter planned flights; a relaunch logs its numbers under `nlc_jump_debug_log`.
- Required game data: `gamedata/config/creatures/m_snork.ltx` (weave band 6-30 m / strong 7-30 m, lobes 6 m, run +10 %, hit and health keys), `m_chimera.ltx` (juke chance 0.45, hit and health keys).

## nlc-3.612.25 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `20DEFEB7C59C0926DBB091B393BDA4F2A090D24FFEE9B04A4EFE0AD689A51FAE` (archived with its PDB in `nlc_tools/builds/20261209_052759_20defeb7`).
- **Status:** experimental, runtime pending. Fixes from the .24 test (`docs/CHIMERA_SNORK_REDESIGN.md` 14).
- Stuck-jump relaunch: slow progress and no 0.12 m rise (the .24 `peInAir` latch was set by the run itself and stopped every relaunch: chimeras hung in the air over their take-off point). `[jump_hit]` marks a touch-down under 30 % of the plan `STUCK`.
- `nlc_jump_ground_speed` now applies (the ground state test read the wrong field).
- `nlc_chimera_crouch_speed`: `jump_attack_0` before a crouched jump plays faster and the prepare time shortens with it.
- Required game data: `gamedata/config/creatures/m_chimera.ltx` (`Velocity_Rotate` 8.0, `attack_jump_timeout` 500, turn clip 1.7, crouch 1.3).

## nlc-3.612.24 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `BB5ED98D07A4552FF34114BE4D553751D5E01EE07A1A47C4A67BA0BDFEF5EE69` (archived with its PDB in `nlc_tools/builds/20261209_044805_bb5ed98d`).
- **Status:** experimental, runtime pending. Chimera and snork animation pass (`docs/CHIMERA_SNORK_REDESIGN.md` 13).
- `nlc_blend_fix` (clip, rate pairs): listed clips blend in, and the previous clip out, at a fixed rate. The chimera glide `jump_attack_1` has accrue 0 in its motion def, which the loader turns into a one-frame pose switch.
- Chimera rotate step: the turn clip plays at `nlc_chimera_turn_clip_speed` x the land turn; the 20 deg aim test uses `angle_difference` (stock bug at the +-180 seam); `[posjump] rotate step done in N ms`.
- Jumps relaunch only while the body never left the ground (the progress test relaunched every short snork juke in the air).
- `nlc_pos_juke_land = none` (a juke lands straight into the run), `nlc_land_turn_juke` (turn boost after a juke), `nlc_jump_ground_speed` (the stock landing clip after a miss), `nlc_pos_land_line` (a positioning leg's landing run-out).
- Snork threaten: `nlc_snork_threaten_chance`, `_speed`, `_min_dist` (stock: 50 %, x1, any distance).
- The chimera's "flank pick: none passed" line lists the rejections.
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `m_chimera.ltx`. Same deploy: `shaders/r3/nlc_psy_vision.h`, `sivol_psy_vision.script` (roar vignette retune).

## nlc-3.612.23 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `D506366392BF285CB6132D03896482A7CCC11F2E8F16BB6D40BEBF7500FA08E6` (archived with its PDB in `nlc_tools/builds/20261209_034844_d5063663`).
- **Status:** experimental, runtime pending. Fixes from the first .22 test (`docs/CHIMERA_SNORK_REDESIGN.md` 12).
- Weave lobes: `nlc_snake_lobes` counts half waves (`nlc_snake_lobe_len`), so a short run is one C-swerve instead of a cramped S. Off by default (the tushkano keeps whole loops).
- Chimera: `nlc_flank_max_off` (deg) keeps a running flank leg from going backwards (a retreat leg landed facing away and the leap after it was refused as unseen).
- `[jump_hit]` prints the touch-down distance and time (first ground hit after the planned flight) next to the distance at the end of the landing clip.
- Required game data: `gamedata/config/creatures/m_snork.ltx` (juke factor 1.15-1.35, glide `stand_attack_2_0` from 0.55, weave lobes, amp 3.0), `gamedata/config/creatures/m_chimera.ltx` (`nlc_pos_seen_ms` 2500, `nlc_flank_max_off` 100). Same deploy: `shaders/r3/nlc_psy_vision.h` (fear vignette), `sivol_psy_vision.script`, `sivol_chimera_roar.script`.

## nlc-3.612.22 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9C1FF348362CD151ACF52CFAB532189493DE66EF4DFBF13373266856FC48446C` (archived with its PDB in `nlc_tools/builds/20261209_032146_9c1ff348`).
- **Status:** experimental, runtime pending. Chimera and snork redesign (`docs/CHIMERA_SNORK_REDESIGN.md` 11).
- The tushkano snake (weave) approach moved into `CBaseMonster` (`base_monster_snake.cpp`) so any monster can use it through the `nlc_snake_*` keys; the tushkano's behaviour is unchanged and its log tag is now `[snake]`. New keys: `nlc_snake_amp_rand` (each weave rolls its amplitude share), `nlc_snake_pack_sides` (a pack alternates the first bend's side).
- `nlc_pos_seen_ms`: positioning jumps and leaps accept an enemy seen within that many ms (visual memory). The chimera's running leap was refused every time because it lands facing away.
- `nlc_land_turn` (+ `nlc_land_turn_miss_only`): a turn-rate boost after a jump lands (the bloodsucker melee-dodge hook).
- `nlc_pos_juke_attack_gap_ms`: the attack gap after a juke, so a juke can lead straight into the pounce.
- `[melee_gate]` names `jumping` when a jump keeps the standing bite shut.
- Required game data: `gamedata/config/creatures/m_snork.ltx` (weave, jukes, land turn), `gamedata/config/creatures/m_chimera.ltx` (seen 1500 ms, land turn, `Velocity_Rotate` comma). Scripts in the same deploy: `sivol_chimera_roar.script` (new), `sivol_psy_vision.script`, `bind_monster.script`, `ogse_signals_addons_list.script`.

## nlc-3.612.21 (2026-12-09)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `C8A4D03FE3CDDF5A4F763761455DD984729FBD694DA2890D6CE5E3CB1F369067` (archived with its PDB in `nlc_tools/builds/20261209_021825_c8a4d03f`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.20` after its first test (`docs/CHIMERA_SNORK_HOP_DESIGN.md` 10.6-10.7).
- One hit per jump from whichever source lands first: a clip attack-param hit in a jump is allowed until the jump has hit, and a clip hit ends the in-jump hit test. The chimera's jumps deal damage again (its clip hit was blocked in `.20`). A clip miss in mid-jump no longer counts as a melee attempt.
- The standing bite of attack-on-move monsters (`aom_close_melee_dist`) does not start or continue while the monster is jumping (it opened in the snork's pounce landing and never bit).
- Snork: `nlc_snork_juke_any_time` lets a juke start while the pounce is ready.
- Chimera: the running leap logs why it was refused (`running leap refused: ...`, with `nlc_pos_debug_log`).
- Required game data: `gamedata/config/creatures/m_snork.ltx` (approach and pursuit chains off, `nlc_snork_juke_any_time`), `gamedata/config/creatures/m_chimera.ltx` (`prepare_jump_timeout` 1400, `attack_jump_timeout` 700). Both carry the chimera/snork debug switches on for testing.

## nlc-3.612.20 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `06B35EB6A3B2097FE4426DFAE3157288088B0E74D2F798EFF8908BC1D3095309` (archived with its PDB in `nlc_tools/builds/20261208_183406_06b35eb6`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.19` with its RPC name change (`fetch_deps.ps1` applies `discord_rpc_name.patch`).
- Chimera and snork positioning jumps (`docs/CHIMERA_SNORK_HOP_DESIGN.md` 3, 10): a shared hop-chain system in `base_monster_posjump.cpp` (approach, pursuit and juke chains), driven by `nlc_pos_*` keys per species. Positioning jumps can hit. They keep the stock jump data and cooldown intact (`CControlJump::nlc_pos_arm` / `nlc_pos_disarm`, flag `eNlcPosJump`).
- Snork: short hop chains with jukes away from the crosshair, glide clip `stand_run_0`, landing `stand_attack_2_2`; one hit per pounce (clip hits blocked while jumping); quick landing clip after a pounce hit; reach of `stand_attack_0` cut to 2.5 m; standing bite distance 1.9 m.
- Chimera: long running leaps that flank by score (behind the player first, else away from the crosshair; `hidden` weight 0), rolled attack and prepare jump counts, a tapering speed carry after chains and leaps.
- Corpse sniffing: snorks and chimeras sniff a corpse before eating it; a snork that notices a dead pack mate walks over and sniffs it.
- Logs behind their own switches: `nlc_pos_debug_log`, `nlc_jump_debug_log`, `nlc_corpse_debug_log` (off by default).
- Required game data: `gamedata/config/creatures/m_snork.ltx`, `gamedata/config/creatures/m_chimera.ltx`.

## nlc-3.612.19 (2026-12-08)

- RPC rebuild: Discord Rich Presence sends `HE OGSR` as the application name. Exe SHA-256 `CB77E97A9CC4E33D6029082194EA34D037F0A2EED22EDAEB65F0ECE35ABF8172`. Archived with its PDB in `nlc_tools/builds/20261208_191200_cb77e97a`.
- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `66093C4FFBD86A0C4446C9027D6D20DE3EFCE6F629478B766D4FABD82D7C49B6` (archived with its PDB in `nlc_tools/builds/20261208_154024_66093c4f`).
- **Status:** experimental. Built on `nlc-3.612.18` (tushkano weave accepted in game).
- Tushkano: the `[tushkano_snake]` log lines are gated by their own switch, `nlc_snake_debug_log` (off by default), separate from `[monster_melee] debug_log`.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (`nlc_snake_debug_log = false`).

## nlc-3.612.18 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `16198217911141B49CC61502B204F8B6E87E4EA0FA3D651E029380E87B9019A6` (archived with its PDB in `nlc_tools/builds/20261208_152321_16198217`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.17` (the weave still snapped at its start; the speed-up felt like a sprint).
- Tushkano snake (`docs/TUSHKANO_REDESIGN_DESIGN.md` 19): the weave shape is a sine under a half-sine window over the whole weave, tangent to the line at both ends. The old end fade started each weave about 45 deg off the line. The fit checks the sharpest bend numerically against the turn margin.
- The speed factor follows the local slope, sqrt(1 + y'^2) times `nlc_snake_speed_match` (at most x1.4), so progress matches a straight run. Before, a uniform factor from the unfaded length arrived about 12 % early.
- The slow-weave log uses measured ground speed and prints the speed the movement was given.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (`nlc_snake_turn_margin` 1.4).

## nlc-3.612.17 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `341236371031B5C3CEB027E63EACC1653D0B874878B1AF85B25AA86730154E7A` (archived with its PDB in `nlc_tools/builds/20261208_150853_34123637`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.16` (weaves snapped side to side).
- Tushkano snake (`docs/TUSHKANO_REDESIGN_DESIGN.md` 18): `CTushkano::SetTurnAnimation` keeps the run clip on a weave bend with up to 90 deg of yaw lag. The stock code switched to the standing turn above 30 deg, which stops the body dead and pivots it. Logs report kept turns and the yaw lag.
- No stride hop during an active weave.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (`nlc_snake_wavelength` 8, `nlc_snake_min_len` 5.5).

## nlc-3.612.16 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `57E92F6C665784C0B2EC5864D48DD2C8B149899B3336E09E29E05FF046BB0B37` (archived with its PDB in `nlc_tools/builds/20261208_144349_57e92f6c`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.15` (its slow-weave log found the cause).
- Tushkano snake (`docs/TUSHKANO_REDESIGN_DESIGN.md` 17): the weave starts only once the tushkano faces within 45 deg of the enemy. Started during the attack-on-move turnaround, its first point was a U-turn tighter than the run can turn, and the path dropped to a walk. Until then the stock target turns it at a run; the pass's snake roll stays. `[tushkano_snake] weave waits for the turn` logs it.
- The slow-weave log counts only after the weave reached 90 % of its speed once, and prints the speed the path asks for and the path left.
- Required game data: none new.

## nlc-3.612.15 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `081B46B8FE8D8A97B519DDF7CDDDAE6EB7B3C0D4E180A5A2F05096E27DC17AB8` (archived with its PDB in `nlc_tools/builds/20261208_142725_081b46b8`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.14` (standing melee accepted; strong weaves still slowed in tight loops).
- Tushkano snake (`docs/TUSHKANO_REDESIGN_DESIGN.md` 16): the end fade spans the last full wave instead of half (the half-wave fade tightened the sharpest bend by about 21 % and dropped the run to a walk); the first swing goes to the side the body already faces (random only when it faces within 10 deg of the line); `[tushkano_snake] slow weave` logs once per weave when the speed stays under 70 % of the expected for 200 ms.
- Required game data: none new (`m_tushkano.ltx` from `nlc-3.612.14`).

## nlc-3.612.14 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `861B61B336BBC550A1D1607A87CD02F16D1F1417073A1EF1CB823DB0C03EDADE` (archived with its PDB in `nlc_tools/builds/20261208_140722_861b61b3`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.13` (its logs found the walk-in cause).
- Standing melee of attack-on-move monsters (tushkano, dog; `docs/TUSHKANO_REDESIGN_DESIGN.md` 15): `TranslateActionToPathParams` now disables the path for `ACT_ATTACK` when `aom_close_melee_dist` is set. The stock code kept these monsters walking at run speed during the standing melee, so they pushed into the enemy and the bite never played. `[melee_gate]` end lines print each melee's duration and bite count.
- Attack-on-move: `CBaseMonster::nlc_approach_reset` on each pass back in; the species approach (tushkano snake) also steers during go_close, not only beyond 2 x `aom_far_radius`.
- Tushkano snake: a new snake roll per AOM pass; the last half wave fades out (the running bite needs under 30 deg); speed parity: `nlc_snake_speed_match` of the weave's arc-length ratio (at most x1.4) through `nlc_set_dodge`, which scales turning too.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (snake chance 0.6 / 1.0, amp 1.1 / 1.3, `nlc_snake_speed_match` 1).

## nlc-3.612.13 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `FB1B84AAD3DD1CB44F6FA510C21825F9FED7AA6E4EB7FAAC2E69577CE0B6FB1A` (archived with its PDB in `nlc_tools/builds/20261208_134700_fb1b84aa`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.12` (the weave circled; the standing bite stayed unreliable).
- Attack-on-move close-in band (all species with `aom_close_melee_dist`: tushkano, dogs; `docs/TUSHKANO_REDESIGN_DESIGN.md` 14): between the standing-melee start and the AOM inner bite edge, the monster drives at the enemy for up to 1.5 s instead of running off. The "too close" run-off waits for that (stock 3 s since the phase start outside the band), and the "enemy behind", "close time out" and "on the enemy vertex" run-offs wait too.
- Logs with `[monster_melee] debug_log`: `[melee_gate]` (standing melee start/end, and once a second why it did not start near the enemy) and `[aom]` (phase changes with reasons, close-in start/time-out/end, running bites with window, angle and speed).
- Tushkano snake: the fit keeps the sharpest bend at least `nlc_snake_turn_margin` x the run turn radius (Velocity_RunFwdNormal linear / angular); fewer, longer loops first, then a lower amplitude, none below `nlc_snake_min_amp`. Look-ahead at least 1.5 x the turn radius.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (run turn 6.0 rad/s, strong 6.5).

## nlc-3.612.12 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `9DD413B0D8DEF9E2A8F042CFF7EB02B5583D1BA0D7313B3E288F5AB32D39DFCA` (archived with its PDB in `nlc_tools/builds/20261208_132130_9dd413b0`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.11` (stride blend accepted).
- Tushkano round 4 (`docs/TUSHKANO_REDESIGN_DESIGN.md` 13):
  - `CBaseMonster::nlc_jump_factor`: `CControlJump::calculate_jump_time` asks the species for the time divisor of an unforced jump. The tushkano rolls `nlc_jump_factor_rand` per lunge try (the geometry check and the launch use the same roll); the siege perch jump-up keeps `jump_factor`. The hop end log prints the factor.
  - Fitted snake: each weave is fitted at its start to whole waves over the run left to the end distance (`nlc_snake_min_len`), ends at its own end point, refits when the enemy moves off the line; look-ahead capped at 0.3 of the wave.
  - Lunge hold: no lunge while an active weave is more than `nlc_snake_hold` off its line (1.5 s at most per weave).
  - A lunge accepted but never airborne drops its hop kind after 1.5 s.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (`nlc_jump_factor_rand` 0.8-0.92, `nlc_snake_min_len` 3, `nlc_snake_hold` 0.3, strong and electro `nlc_snake_dist` 3, 30; also `as_min_dist` 1.2 and the snake wave 4.5 m).

## nlc-3.612.11 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `B7DBD637D743749F56BDC3B9DAA3664B6693F4E10A9F03EEC5A29F09FF317854` (archived with its PDB in `nlc_tools/builds/20261208_104951_b7dbd637`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.10` (round 2 accepted except the stride landing).
- Tushkano stride hop (`docs/TUSHKANO_REDESIGN_DESIGN.md` 12):
  - `CBaseMonster::nlc_next_blend_k`: `CControlAnimation::play_part` may start the next global clip with its motion-def accrue and falloff multiplied (one clip only).
  - The stride ends at `nlc_stride_hop_cut` of its clip, and the run that follows blends in `nlc_stride_blend_k` times faster. The motion-def blend rates of the stride and run clips are logged once (`[tushkano_anim] ... accrue`).
  - `CTushkano::shedule_Update` drops an overdue stride when UpdateCL no longer runs (a far tushkano kept it about 6 s).
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (`nlc_stride_hop_cut` 0.88, `nlc_stride_blend_k` 3; also the round-3 close bite reach 1.3 and stride speed 1.15).

## nlc-3.612.10 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `0681D56084D8CF5B3351293EB786A7BE1E312E3971B2803C396165A0FC879C8A` (archived with its PDB in `nlc_tools/builds/20261208_101734_0681d560`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.9` (first runtime pass mostly accepted).
- Tushkano round 2 (`docs/TUSHKANO_REDESIGN_DESIGN.md` 11):
  - Jump hit angles per species: `CBaseMonster::nlc_jump_hit_yaw/pitch` (stock 30 deg); the tushkano reads `nlc_jump_hit_yaw` / `nlc_jump_hit_pitch`. A missed hop logs the last hit test (distance, yaw, pitch).
  - Stride hop clip from `nlc_stride_hop_clip` (default `stand_ran_dmg_`).
  - `CControlAnimationBase::check_hit` returns before the attack sound when `nlc_anim_hit_blocked`; the tushkano also blocks it during the stride.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (AOM bite reach 1.7, hit angles 50 / 60, stride on `stand_run_attack_` at 1.4), `gamedata/scripts/sivol/sivol_anim_test.script` (skips the visible-body legs).

## nlc-3.612.9 (2026-12-08)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `829CC861E5619DB1F914FD392F6CA22FC80BE7E10F6CE00F94B021D3356EBA5A` (archived with its PDB in `nlc_tools/builds/20261208_094814_829cc861`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.8`.
- Tushkano overhaul (`docs/TUSHKANO_REDESIGN_DESIGN.md`, E1-E13). Every feature is off unless its key is set, so rats (`m_rat_e`, also `CTushkano`) are unchanged.
  - Hop: the jump hits only in the last 30 % of the flight (`nlc_jump_hit_min_rel`, new `CControlJump` window; a bounce into the target after 25 % of the flight still tests once). No attack-param hit while jumping (`nlc_anim_hit_blocked`). Lunge range `nlc_hop_max_dist`, a random extra cooldown per tushkano (`nlc_hop_extra_delay`), 600 ms spacing per target, no lunge within `nlc_hop_after_bite_ms` of an AOM bite or during a siege. The siege perch jump-up passes the jump gate (`nlc_siege_jump_call`). Threaten sound at take-off.
  - Wounded hop: a damaged tushkano uses the aggressive jump with a third of the cooldown and `nlc_jump_wounded_k` damage.
  - Attack on run (AOM), the damaged clip set with its own speed, hit flinch fx, eat and look-around clips, a rotation jump with the jump-turn clips (data added in `reinit`; in AOM only for an enemy within `nlc_rot_jump_max_dist`, 2.5 s after a bite or hop).
  - Snake approach (`nlc_approach_target`, actor only by default): a sine path, rolled per approach, used by the attack-run and AOM states. Logs `[tushkano_snake]`.
  - Stride hop: now and then the healthy run plays `stand_ran_dmg_0` faster (`nlc_override_anim_speed_k`), against any enemy. Logs `[tushkano_stride]`.
- Debug: `CBaseMonster::nlc_anim_test(clip, loops, speed)` (Lua `get_custom_monster():nlc_anim_test`) plays a clip and logs the pelvis height (`[anim_test]`).
- Required game data: `gamedata/config/creatures/m_tushkano.ltx`, `gamedata/config/balance_default.ltx` and `balance_light.ltx` (aura 1.0 / 0.9 m), `gamedata/scripts/binders/bind_monster.script` (aura range and log), `gamedata/scripts/sivol/sivol_anim_test.script` (debug commands).

## nlc-3.612.8 (2026-12-06)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `235231F23455C05EFB01B8157E2FDA0A1D2B42A60D915D9DE5CDA273D7F0CC10` (archived with its PDB in `nlc_tools/builds/20261206_222716_235231f2`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.7`.
- Blind dog packs: `CStateManagerDog::execute` no longer turns panic into attack in a squad of 3 or more when the panic was forced by a script (`panic_threshold() >= 0.999`, set by `bind_monster` for the Puzyrok artifact `af_dummy_fire` within `dog_dist_panic`). Every config threshold is at most 0.2, so only that script reaches it; stock behaviour is unchanged otherwise.
- Required game data: `gamedata/scripts/binders/bind_monster.script` (forced panic, Puzyrok dulls the dog chorus and aura), `gamedata/scripts/sivol/sivol_dram_pass.script` and `gamedata/config/gameplay/info_sak_way.xml` (timed Kordon hunter pass, unrelated to the exe).

## nlc-3.612.7 (2026-12-04)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `1B8EE29EA23C3A51D69122613EC08C2CBBC4C496C1615ADEBFC9EAC261BEED57` (archived with its PDB in `nlc_tools/builds/20261204_234847_1b8ee29e`).
- **Status:** experimental, runtime pending. Built on `nlc-3.612.6`.
- Tushkano hop (`docs/TUSHKANO_JUMP_DESIGN.md`): an attacking tushkano hops at an enemy 1.2-3.5 m away with `CControlJump` (`jump_*` keys copied from Prosector's Project, 8.6 s cooldown). Glide clip `stand_run_attack_0` (no prepare or landing clip). One hit on contact (landing window from `.9`), power and impulse from `nlc_jump_hit_power` / `nlc_jump_impulse` (weak 0.08 / 30, strong 0.12 / 40). The jump is gated so only the hop's own call can start it. Logs `[tushkano_hop]`.
- Required game data: `gamedata/config/creatures/m_tushkano.ltx` (jump keys and hit keys in `[m_tushkano_e]`, strong override in `[tushkano_strong]`).

## nlc-3.612.6 (2026-12-04)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `39C3B98837ABAB63C345343FC58BEA77B4A35247D952C7D0F3B539EE6F328AEC` (archived with its PDB in `nlc_tools/builds/20261204_190707_39c3b988`).
- **Status:** runtime pending. Built on `nlc-3.612.5`.
- Crash fix: opening a corpse or box could crash in `CUIAmmoCellItem::UpdateItemText` (`InitCarBody` -> `UpdateLists` -> `ClearAll` -> `PopChild`, tester log 04.12.26 21:48, fade on at 0.1 s). `CDialogHolder::OnFrame` updates a closed window during its fade-out, and `CUICarBodyWnd::Update` rebuilt the lists that `Hide()` had just cleared; those cells outlived the close and pointed at items destroyed later (spent or merged ammo, a released corpse). `CUICarBodyWnd`, `CUIInventoryWnd` and `CUITradeWnd` now only update the fade while `!IsShown()`; the trade window also no longer turns the camera toward the partner after closing.

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `14C1E4B0344A3A7FE02226E94B61CD8AE4C4AFEB5FDA69E4E911F11BBD84415E` (archived with its PDB in `nlc_tools/builds/20261204_094336_14c1e4b0`).
- **Status:** runtime pending. Built on `nlc-3.612.4` (its talk-window fix accepted 2026-12-04).
- Dialog lines and answer options (`CUITalkDialogWnd` question, answer, iconed and item answer items) appear at once instead of fading in one by one; only the talk window itself follows `ui_fade_enabled` / `ui_fade_time`.

## nlc-3.612.4 (2026-12-04)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6CDF74B456B2287585E417688B59DF8C8D45192F189F62731E24B919C3D89FF4` (archived with its PDB in `nlc_tools/builds/20261204_091718_6cdf74b4`).
- **Status:** accepted 2026-12-04 (guide teleport in the Swamp, no dialog loop). Built on `nlc-3.612.3`.
- Talk and corpse windows no longer reopen themselves while fading out. `CDialogHolder::OnFrame` still updates a closed window during its fade-out, and `CUITalkWnd::Update` / `CUICarBodyWnd::Update` then ran their distance close, whose `StartStopMenu` reopened the window. A dialog action that teleports the actor (the Swamp guide, `sak.marsh_teleport_*`) left the talk window blinking open and shut, and "До встречи" led straight back into it. Both now skip their own close logic while `!IsShown()`; the corpse window also no longer calls a null `GetHolder()` in that state.

## nlc-3.612.3 (2026-12-04)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `D5554283DFBC1D515E91A786EBD864DF4D55D8CDDA3D4E146964776813471BEB` (archived with its PDB in `nlc_tools/builds/20261204_044418_d5554283`).
- **Status:** accepted 2026-12-04 (script window fade-in, pouch and bags open and close with no crash, also at fade time 1.0). Built on `nlc-3.612.2`.
- Script windows (`CUIDialogWndEx`) skip the fade-out: `CDialogHolder::RemoveDialogToRender` finishes their fade at once, because Lua may collect a closed script window while it is still in the render list (crash in `CWrapperBase<CUIDialogWndEx>::Update` on `.2` when the Tab menu faded out). Their fade-in stays.
- `ui_fade_time` default back to 0.1 s (upstream).
- Game data: the Tab menu (`ui_cheat_inv_buttons.rummaged`) opts into the fade again; option hints and the gameplay reset use 0.1.

## nlc-3.612.2 (2026-12-04)

- **Upstream base:** OGSR `main` `68fbac8a` (tag `3.612_SoC`), unchanged.
- **exe SHA-256:** `6564EDD7C20B28176024DC58464FECD3F823A4D83AE9B11B5CA88BFE97D130EA` (archived with its PDB in `nlc_tools/builds/20261204_042255_6564edd7`).
- **Status:** runtime pending. Built on `nlc-3.612.1` (its test pass mostly accepted 2026-12-04).
- Defaults only: UI fade on (`AF_UI_FADE` in the default actor flags) with `ui_fade_time` 0.15 s (upstream 0.1; back to 0.1 in `.3`); light shadow maps `r__smap_lights_min` 256 / `r__smap_lights_max` 1536 (upstream 128 / 1280, its "high" preset). Saved `user.ltx` values still win.
- Game data: "Window fade" and "Fade time" rows on the Interface page of the options (`ui_mm_opt.xml`, `ui_mm_opt_gameplay.script`, `ui_mm_opt_main.script` hints and gameplay reset, `ui_st_mm.xml` eng/rus); `fpslock165` menu string.

## nlc-3.612.1 (2026-12-04)

- **Upstream base:** OGSR `main` `68fbac8a` (2026-11-30, tag `3.612_SoC`), 50 commits after `2021123`. Merge record: `nlc_tools/UPGRADE_CONFLICTS.md`.
- **exe SHA-256:** `FBCF9591E57C7F9D287DC319863A8303BC1C5575C59AD7C5ED59E91425EECF5D` (archived with its PDB in `nlc_tools/builds/20261204_025321_fbcf9591`).
- **Status:** runtime pending. Built on `nlc-3.589.267`.
- From upstream: grass and bush bending through a compute-shader bend map (128 benders), wind by plant height, light shadow maps sized from the light's screen size (`r__smap_lights_min/max` replace `ssfx_shadows`), local-light slope bias (`r2_ls_slope_bias`), HOM and LOD work (parallel LOD prepare), skinning uploads only the used bones, soft particles header, decal shift fix, Present/FPS lock work (`r_mm_fps_lock`, default 60 as before), angular air drag only slows rotation, rain and grass off inside cars, car entry fix, snork threat animation fix, UI button fixes, message box background, weather Lua exports, `allow_break_dialog`, `is_placeable_in_slot`, intro starts on the key press, Tracy GPU zones.
- Off by default in NLC (user decisions): 3D inventory icons (no `[ui3d_cell_icons]`), 3D outfit slot, UI fade (`AF_UI_FADE` bit 29, not in the default flags), PDA map centring on every open. Engine quicksave count stays 1 (`quick_save_count`); NLC's own campfire saves are unchanged.
- Kept NLC over upstream: `rs_sheduler_max` default 10 (upstream 5), slot pickup (`use_all_available_slots_on_take`, upstream `7163b045` dropped), the container online recursion, the hidden player marker on the PDA map, NLC feature bits 44/45 (upstream's moved to 46/47) and actor flag bits 23-28.
- Fixed in the merge: script-spawned physic objects fall again (upstream wakes only `flActive` objects at spawn), the item-to-cell link follows the data when a stack is split (it dangled after `PopChild`), `Lights_LastFrame` cleared by reference in the light destructor, upstream's dead nested `remove_online` dropped.
- Required game data: the 3.612 shaders in `gamedata/shaders` (the exe FATALs without `benders_map.cs`): 37 upstream files plus NLC merges of `deffer_grass.vs`, `deffer_tree_branch_bump-hq.vs`, `screenspace_wind.h`, `deffer_terrain_high_flat.ps` (NLC keeps the splat gloss on dry terrain).
- Dependencies: Tracy moved out of the tree, pinned to `xrSimpAI/tracy` `b657d87b` in `nlc_tools/fetch_deps.ps1`; C++20 for all projects (upstream `OgsrBuildProps.props`).

## nlc-3.589.267 (2026-12-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `07CD5C9CE5BD59ED9CA4A8EAEF518481D34D0CCA50050048EA9B3DD2026C8D77` (archived with its PDB in `nlc_tools/builds/20261204_012845_07cd5c9c`).
- **Status:** accepted 2026-12-04 on the test save: carried weight matches the inventory window, 18.5 kg base, thirst ramp at 0.15 kg over (x1.01); heavy-overload thirst and the PDA articles runtime pending. Built on `nlc-3.589.266`. Design: `docs/OVERWEIGHT_STAMINA_DESIGN.md` 8.6-8.8.
- The cached carried weight no longer misses items scripts move into a carried bag: `CInventoryContainer::OnEvent` rebuilds the holder's total after every take / reject (the move rebuilt it before the item reached the bag). Fixes the 0.4 kg gap noted under `.266`.
- Shipped with it, game data only: the player's base carry weight is 18.5 kg (`actor.ltx` `[actor] inv_max_weight`, read by `params.script`; NPCs keep 20), and the PDA Training articles on stamina and overload are rewritten.

## nlc-3.589.266 (2026-12-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E1AE37EA5117C4E4F9156F058ED993E569360580A7388FCC54C27C5503035BE9` (archived with its PDB in `nlc_tools/builds/20261203_091327_e1ae37ea`).
- **Status:** accepted 2026-12-04 near the limit (logged at 0.17 kg over: jump, slow-walk regen, uphill, live switch) and past the ramps (9.3 kg over: jump, run, sprint, slow walk match the full penalty), with the weightless gear (carried weight -1.65 kg); the thirst ramp is runtime pending. Built on `nlc-3.589.265`. Design: `docs/OVERWEIGHT_STAMINA_DESIGN.md`.
- Known, older than this build, not fixed: the actor's stored carried weight misses the last item scripts move into the hidden `shadow_inventory` bag (0.4 kg in the test), until another inventory move or a weight window rebuilds it.
- Overweight no longer sets in all at once: the walking stamina regen (`walk_regen_k`) fades out over `walk_regen_fade_kg` over the carry limit, and `overweight_jump_k` (jump and uphill cost, `IsCantJump`) ramps in over `overweight_jump_ramp_kg`. Both keys are in `actor_condition`, Lua read/write; 0 or missing keeps the old step.
- The version text in the exe was still `nlc-3.589.263` in builds `.264` and `.265`.
- Required game data: `creatures/actor.ltx` (both keys, 5 kg). Shipped with it, script only: `thirst.script` ramps the moving-overweight thirst gain up to 2x instead of a flat 2x. Config only: the gear the game never lists in the inventory (`razgruzka`, `razgruzka_new`, `podsumok`, `bag_on_belt`, `bag_on_belt_n`, `detector_simple_fake`) weighs 0; contents keep their weight.

## nlc-3.589.265 (2026-12-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `9163A8FF907C2E2F2D0DBAF0996C9F1CC7AAF3244F4B49CAE2BA9C3A0900B549` (archived with its PDB in `nlc_tools/builds/20261203_080250_9163a8ff`).
- **Status:** runtime accepted for the watch fit (2026-12-03, user: live tuning and pods link work). Built on `nlc-3.589.264`. Design: `docs/WATCH_DISPLAY_DESIGN.md` 7.24-7.25.
- Shipped defaults (`misc/watch_fit.ltx`): roll 8 for every hand model, and the forearm status pods follow the watch (`link = 1`, script only).
- Live watch fit: `level.nlc_hud_mesh_offset` offsets one rigid (single-bone) mesh of the HUD hands in model space (`IKinematics::NlcSetChildOffset`, applied before the bone, also for motion vectors; cleared on pool reuse). Used by `sivol/sivol_watch_fit.script` with `misc/watch_fit.ltx`.

## nlc-3.589.264 (2026-12-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `2AA042C3ACC80825091A7DD937C9B2E696549E6896C926FA2C28F24A2884223E` (archived with its PDB in `nlc_tools/builds/20261203_031553_2aa042c3`).
- **Status:** runtime pending. Built on `nlc-3.589.263`. Design: `docs/FPS_TIMING_DESIGN.md`.
- Belt and outfit restore effects no longer depend on frame rate: `CActor::UpdateArtefactsOnBelt` adds the frame's game time before the 0.1 s check (it dropped one frame per cycle: 50% of config at 30 FPS, 67% at 60, 75% at 144). The timer is a member (`m_belt_update_time`, reset in `net_Spawn`). Configs were scaled by 2/3 with it to keep the 60 FPS feel.
- Body pain: wound and fracture pain rise per game second (capped at an awake rate, `pain_rise_max_tf`, and at their caps), movement pain per metre walked; they were fixed steps per frame. `actor.ltx` keys rescaled.
- `m_bIsBleeding` is only rewritten on a real condition step, not on the hit path's dt 0.
- `advance_game_time` rebases on the current game time instead of dropping the time since the last rebase.
- `CPHSkeleton::Spawn`: a split body piece whose source is gone spawns as a normal body with a log line instead of a FATAL "no source" on load.

## nlc-3.589.263 (2026-12-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `83E6A267268EDE0B5CA26487EE7456399771D0FDADA25A7EDE4067EB7E9096AC` (archived with its PDB in `nlc_tools/builds/20261203_022713_83e6a267`).
- **Status:** runtime pending. Built on `nlc-3.589.262`.
- `CScriptGameObject::bone_position`: a bone missing from the model returns the object position and logs `! [bone_position] [<name>] visual [<visual>] has no bone [<bone>]` once per object id, instead of the FATAL in `LL_GetBoneInstance`. Stalker corpses that come online over 2 game hours after death wear the backpack `corpse_visual` with no humanoid bones (`docs/ANIM_VIEW_LOCK_DESIGN.md` 14.1).
- Healing never raises the actor's bleeding (`CNlcBleedHeal`, wound_model 1): items, artifacts and body-part healing; if closing small wounds raised the average, all open wounds are scaled back. Natural closing is unchanged.
- Body parts: a bandage's strength not needed by the dressed part goes to other bleeding parts (`body_spill_share`, heaviest first). Design: `docs/BLEED_TOOLTIP_SETTINGS_DESIGN.md`.

## nlc-3.589.262 (2026-12-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1F610C6F099A0C8181B923E3819557B06DF2787D991D02EA52349CFE4F96CF05` (archived with its PDB in `nlc_tools/builds/20261202_210544_1f610c6f`).
- **Status:** runtime pending. Built on `nlc-3.589.261`. Design: `docs/ANIM_VIEW_LOCK_DESIGN.md` 4, 7, 11.
- Animation view lock (`nlc_view_lock.{h,cpp}`): a scripted lock lets the mouse look around inside soft per-profile limits (`gamedata/config/misc/view_lock.ltx`) while the hands stay on the anchor (FOV-corrected HUD counter-rotation in `CActorCameraManager::UpdateCamEffectors`); eased look-at onto a point, a bone, or a keyword-matched bone (`level.nlc_view_lock_*`); the view is kept on release; the lock ends itself with a log line on death, actor change, non-first-eye camera, holder, external input handler, climbing and `net_Destroy`.
- `level.nlc_set_hud_fov_k(k, ms)`: transient HUD FOV multiplier on `psHUD_FOV`, never saved.
- `phase_dof` also runs while `m_nlc_focus_dof.w > 0` (animation focus DOF in `ogsr_dof.ps`).

## nlc-3.589.261 (2026-12-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `08E58E68B729D07B8FD0FD1D6CE1D4EACD6BA845B4B03D364993009240390677` (archived with its PDB in `nlc_tools/builds/20261202_071014_08e58e68`).
- **Status:** runtime pending. Built on `nlc-3.589.260`. Design: `docs/HAND_STATUS_DESIGN.md` 3.7.
- `psHUD_Flags` default without `HUD_SHOW_STATUS_ICONS`: the classic status icons start off on a fresh install (no `user.ltx`); the hand display replaces them.

## nlc-3.589.260 (2026-12-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C17A0B6566EE0CD320A4A0F68BAD693A6F8564E9036AED7844D3A5473B7CDB6E` (archived with its PDB in `nlc_tools/builds/20261202_064155_c17a0b65`).
- **Status:** runtime pending. Built on `nlc-3.589.259`. Design: `docs/WATCH_DISPLAY_DESIGN.md` 7.19.
- Empty hands: every drawn arm of a script clip (the watch raise plays on both) gets the inertia copy and the authored HUD clips (crouch, flinch); `player_hud` feeds `nlc_gunplay::on_stance` while the hands are empty (`prime_stance` on the first empty frame, so no late clip); psy hand shake for empty hands (`player_hud::nlc_empty_psy_shake`, `wpn_bobbing_effector` values).
- Weapon held, left-hand clip: the arm also keeps its share of the weapon's HUD clip transform (`CHudItem::NlcClipXform`).

## nlc-3.589.259 (2026-12-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6F2EF3560E0143D7370059286A340CBCAE70D2CAAA9879E6B1C2B0FE6CD39D1F` (archived with its PDB in `nlc_tools/builds/20261202_062315_6f2ef356`).
- **Status:** runtime pending. Built on `nlc-3.589.258`. Design: `docs/WATCH_DISPLAY_DESIGN.md` 7.15-7.18.
- Left-hand HUD inertia: `CHudItem::NlcInertDelta()` records the origin shift `UpdateInertion` gives the HUD transform; while a left-hand script clip blends that arm toward the camera, `player_hud::update` adds the blend's share of it back (from the item that produced `trans_2`), so the arm keeps the weapon's sway. With empty hands a left-hand clip gets its own copy of `UpdateInertion` (default `inertion_*`, power factor 0.5, `player_hud::nlc_empty_inertion`).

## nlc-3.589.258 (2026-12-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `95ABD506F85BDC770650F98FB0FADF20AC75998062C4A3E31F55D39F55EE4956` (archived with its PDB in `nlc_tools/builds/20261202_023514_95abd506`).
- **Status:** runtime pending. Built on `nlc-3.589.257`. Design: `docs/HAND_STATUS_DESIGN.md` 3.4, 7.
- HUD anchors (`xrGame/nlc_hud_anchors.h/.cpp`): named UI roots locked to arm bones of the hands models (`[nlc_hud_anchors]`, `[nlc_hud_anchor_<name>]` in `config/misc/hand_status.ltx`, per hands section `anchor_<name>_pos/rot`), drawn in the 3D HUD UI stage after the attached items. Each attached item now draws its 3D UI only when its own query is true.
- Lua: `level.nlc_hud_anchor(name)` (engine-owned `CUIWindow`), `nlc_hud_anchor_epoch()`, `nlc_hud_anchor_enable(name, on)`, `nlc_hud_anchor_drawn(name)`, `nlc_hud_anchor_offset(name, x, y, z, h, p, b)`, `nlc_hud_anchor_scale(name, x, y, z)`, `nlc_view_luminocity()`.
- Required game data: `config/misc/hand_status.ltx` (+ include in `system.ltx`), shaders `hud_hand_status.*`, `config/ui/ui_hand_status.xml`, `textures/ui/ui_hand_status.dds`, `scripts/sivol/sivol_hand_status.script`.

## nlc-3.589.257 (2026-12-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A02C2A38C29DF25E6F69AB3C1EB92727A60E28232A92B40C6760EDC7B6C14867` (archived with its PDB in `nlc_tools/builds/20261201_161055_a02c2a38`).
- **Status:** runtime pending. Built on `nlc-3.589.256`.
- Mouse wheel: neither the fire-mode switch (`g_mouse_wheel_switch_slot 0`) nor the slot switch reacts while the movement-only input block is on (watch raised in hold or toggle mode, alarm editor, other HUD gestures) or the watch key is held; the watch's own wheel paging no longer also changes fire mode. Scope zoom on the wheel is unchanged.

## nlc-3.589.256 (2026-12-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AF7EF0AD4E82CAF6A20B75AA8FE53D52CD6C811A313F4866A223B195A2534114` (archived with its PDB in `nlc_tools/builds/20261201_061213_af7ef0ad`).
- **Status:** runtime pending. Built on `nlc-3.589.255`. Design: `docs/STEALTH_DESIGN.md` 21.18-21.19.
- Diagnostics (nlc_stealth `log_events`): combat registration changes (`combat_reg`, via engine or script), the actor taken as enemy from sound or hit memory (`enemy_src`), `reg=` in the `enemy` line.

## nlc-3.589.255 (2026-12-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CD437CD2C36B3C0BD8EE2A2DE24CEA6AC2B7E5EE357AD6AF5FBA29247F40F1D9` (archived with its PDB in `nlc_tools/builds/20261201_053050_cd437cd2`).
- **Status:** runtime pending. Built on `nlc-3.589.254`. Design: `docs/STEALTH_DESIGN.md` 21.15-21.17.
- Shot, impact and explosion sounds send only the first `psSoundAiImpulsePulses` AI pulses (nlc_stealth `shot_pulses`); the echo tail no longer re-announces the shot.
- `CCustomMonster::nlc_reveal_enemy_at(enemy, pos, level_vertex_id)` (Lua): reveal the enemy to a stalker at a guessed point; returns false when nothing was revealed.

## nlc-3.589.254 (2026-12-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `60CFB123B804C7B45A567BA8B4DC3F4857F3EA5606FD459342563C81B6A7B562` (archived with its PDB in `nlc_tools/builds/20261201_044556_60cfb123`).
- **Status:** runtime pending. Built on `nlc-3.589.253`. Design: `docs/STEALTH_DESIGN.md` 21.11-21.14.
- 2D AI sounds with an owner are registered and delivered at the owner (were at the camera: free camera / demo_record moved the actor's sounds).
- The visible-body puppet plays no step sounds (AI heard them as a monster at full step power).
- `nlc_stealth` `surface_range`: the `[nlc_step_surface]` factor also scales the actor's step AI range.
- Bullet impact sounds play as `SOUND_TYPE_WEAPON_BULLET_HIT` (own clone; impact files tagged as shots were heard as gunshots with a fake hit at the shooter).
- Missile `snd_throw` is `SOUND_TYPE_ITEM_USING` (was WEAPON_SHOOTING).
- `aisnd` log line for every AI sound event of the current entity while `log_sound` / `log_events` is on (`nlc_aisnd_log_set`, xr_area.cpp).

## nlc-3.589.253 (2026-12-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4A02AAD92A3F7A4A1970417431BF03429E3BE3AA3FBDFAD12D66DA8B04DF622D` (archived with its PDB in `nlc_tools/builds/20261201_032155_4a02aad9`).
- **Status:** runtime pending. Built on `nlc-3.589.252`. Design: `docs/STEALTH_DESIGN.md` section 21 (hearing pass).
- **Sound:** `ref_sound_data::nlc_ai_dist` / `nlc_ai_noclip`: per-play AI range and no `ai_dist x volume` clip of the listener query, copied by `play_no_feedback`.
- **Stealth:** actor footstep AI range by gait (`step_ai_crouch/walk/run/sprint/land`, `step_ai_noclip`), carried-weight step factor (`weight_noise*`), per-stalker step exposure (`step_exp_tau_ms`, Lua `nlc_stealth_step_exposure`), Lua `nlc_stealth_heard` and `nlc_stealth_monster_notice` (throttled like the engine's faint-shot notice). All new parameters default to identity.
- **Required game data:** `sivol_stealth_cfg.script`, `sivol_stealth_suspicion.script`, `olr_protected.script`, `dsh_monster_attack.script`, `ogg_comments_overrides.ltx`, `m_dog/m_boar/m_rat/m_tushkano.ltx` (2026-12-01). Older exes ignore the new parameters (logged as unknown) and the scripts skip the missing exports.

## nlc-3.589.252 (2026-12-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `48B5553F3575897D8F8083FCDED6992B4D8C1D5512B11982CEC1309307B9B8DC` (archived with its PDB in `nlc_tools/builds/20261201_000534_48b5553f`).
- **Status:** runtime pending. Built on `nlc-3.589.251`. Design: `docs/DESIGN_monster_siege_pass2.md` section 22 (siege pass 4).
- **Sound:** `sound_object:nlc_echo(k)` (Lua): per-sound echo strength on the outdoor echo slot (`ref_sound_data::nlc_echo_k`, used in `SoundRender_TargetA.cpp`; stock loud sounds keep k = 1). Does not mark the sound as loud for occlusion.
- **Required game data:** `bind_monster.script` (2026-12-01: chorus power by difficulty and distance, chorus/pulse/flush weapon drops with cooldowns, pseudodog pulse on difficulty 0, echo on the chorus and pseudodog psy sounds). Older exes run the script without the echo.

## nlc-3.589.251 (2026-11-30)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `BFFA69E2F9B5AF63EF18033BFB908367C3833A924DBE212E96C34C3923379E86` (archived with its PDB in `nlc_tools/builds/20261130_224717_bffa69e2`).
- **Status:** runtime pending. Built on `nlc-3.589.250`. Design: `docs/DESIGN_monster_siege_pass2.md` sections 20-21 (siege pass 3).
- **Pack losses per enemy:** kept across siege restarts (`elev_loss_window`), counted by squad mates and the same class within `elev_loss_radius`, killer attribution, phantoms excluded; flee threshold `max(elev_flee_losses, round(elev_flee_share x pack))`; panic sound at the break.
- **Edge peek:** local sampler within `elev_peek_reach` (off the enemy's view first), stops at the first visible position, ends on a sighting, at `elev_peek_time`, or 0.3-0.6 s after being aimed at; runs back to its locked spot with its posture.
- **Cover tiers:** solid vs foliage-only rays (`elev_vis_soft`); foliage spots only when no solid or lying spot exists on the phase ring, held once; a monster in foliage is seen through the leaves by the threat test.
- **Low perch / jump-up:** "up with the enemy" needs the monster itself up or in the air; "reengage close" needs 0.5 s not elevated and names its cause; ends after a perch strike or a jump do not count as bait.
- **Other:** hidden spots are reached exactly; retreat/flee cover points no farther than the ring and on the monster's side; a zombie's fake death no longer ends the siege.
- **Required game data:** `game_relations.ltx`, `m_dog/m_boar/m_flesh.ltx`, `bind_monster.script` (2026-11-30, chorus howls and dog aura grace).

## nlc-3.589.250 (2026-11-30)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C211AC1C5B793B6141D77E384E15C4ECA2DCB1447F9D035C6E1B141C881D55C3` (archived with its PDB in `nlc_tools/builds/20261130_173222_c211ac1c`).
- **Status:** runtime pending. Built on `nlc-3.589.249`. Design: `docs/DESIGN_monster_siege_pass2.md` (section 19 = what shipped).
- **Siege fixes** (`base_monster_siege.cpp`): flee ladder (flee ring, retreat ring, straight away, then one stock run-away with the siege off and not owning the elevation); a fled monster reacts to hits and to exposure; low-perch latch (2 s) and per-perch block; burned areas (5 m, 30 s) instead of nodes; third-party suspension only re-weights the target (the siege goes on), proximity rule skips monsters; join distance for a first start (`elev_join_dist`); rejection counts in "no point" lines.
- **Hidden test v2:** five rays to a body measured from the bones (80th percentile), seen through materials by `fVisTransparencyFactor` (`elev_vis_min`); lying spots for `elev_lie_hide` species.
- **New siege styles:** `elev_style = crowd` (zombies gather under the perch, moan with `elev_growl_idle`); jump-up for `elev_jump` species from a perch-strike spot with their own `jump_*` keys (snorks now besiege); a monster that lands next to the player leaves the siege for the stock melee.
- **Suppression and statue check** (`base_monster_evade.cpp`): meter from hits, near misses, aim and pack deaths (`supp_*`, species `supp_policy` cover / panic / ignore); `[statue]` log for a monster still 1.5 s after a hit, with the policy's reaction.
- **Blind dogs** (`group_state_attack_inline.h`, `dog_state_manager.cpp`, `ai_monster_squad.h`): free-roaming packs probe a quiet player one dog at a time (squad token); hit, suppression, crosshair lock or a reload within 20 m commit the pack.
- **Lua:** `nlc_siege_state()`, `nlc_siege_enemy()`, `nlc_monster_sound(type)` on game objects.
- **Required game data:** `game_relations.ltx`, `m_dog/m_pseudodog/m_boar/m_flesh/m_zombie/m_cat/m_snork/m_tushkano/m_rat.ltx`, `bind_monster.script` (2026-11-30). The script checks for the new exports; the configs need this exe for the new keys.

## nlc-3.589.249 (2026-11-30)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `DF91A8CBD9B3FBF54F00C12673436E78B4C3FF016B199C9B8F73A08BFB37A7DC` (archived with its PDB in `nlc_tools/builds/20261130_134429_df91a8cb`).
- **Status:** runtime pending. Built on `nlc-3.589.248`. Design: `docs/COMBAT_FIXES_BATCH_DESIGN.md` A-D.
- **Stalled stagger crash** (`stalker_animation_global.cpp`, `ai_stalker.h`, `ai_stalker_fire.cpp`): `global_critical_hit()` dereferenced a null weapon when a stagger outlived its clip (script animation, panic run) and the stalker held no firearm (access violation, 30.11.26 log). It now ends the stagger through the new public `CAI_Stalker::nlc_end_stalled_critical_hit(reason)` (wraps `remove_critical_hit`, logs `~ [nlc_stagger] <name>: stalled stagger ended (<reason>)`) and returns no clip; the same for a weapon whose slot has no critical-hit animation.
- **Limp in combat** (`stalker_animation_legs.cpp`): `legs_state()` keeps the normal legs set in the danger and panic mental states (the `dmg_norm_` legs clips turned the pelvis and spine, so the gun pointed off the head line the bullets use). `nlc_limp_speed_k()` follows the wound (standing, legs bit, `nlc_limp()`), not the clip, so the slower pace stays in combat. Default `[nlc_limp] speed_run` 0.6 (was 0.7), `speed_walk` 0.75 (was 0.85).
- **Static wallmark queue race** (`WallmarksEngine.h/.cpp`): `AddStaticWallmark` (main thread, physics) pushes under a new `queue_lock`; `add_static_wallmarks_async` (second thread) swaps the queue into `static_items_building` under it before building. A mark added during the build is no longer lost or written into a vector being read.
- **Blood pool first-stamp hitch** (`fl_hook.cpp/.h`, `Level_load.cpp`): `fl_hook::bp_prewarm()` builds the 24-texture pool arrays at the end of `CLevel::Load_GameSpecific_After()` (once per process, logs `~ [bpm] pool arrays built at level load in N ms`) instead of inside the first `bpm` Lua tick (30-70 ms).
- **Required game data:** none (`sivol_tactics.script` only has a comment change).

## nlc-3.589.248 (2026-11-30)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `FAB37B74E94F31F5B479BBE88BC5601385385BEEF6B108B823C6BB9DD2261ADB` (archived with its PDB in `nlc_tools/builds/20261130_011041_fab37b74`).
- **Status:** runtime pending. Built on `nlc-3.589.247`.
- **Broken skeleton keep time** (`BreakableObject.cpp/.h`): optional per-section `nlc_broken_keep_time` (s) and `nlc_broken_keep_far` (m). A broken breakable stays that long, or until the current entity is farther than the distance; without the keys the shared `remove_time` (10 s) applies, so level glass is unchanged. Used by `[nlc_corpse_skeleton_brkbl]` in system.ltx (300 s, 150 m), spawned by `nlc_corpse_decay`.

## nlc-3.589.247 (2026-11-29)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B3767912F4D8B55B01C6DF7DDF94F95C1FE5CBE51CCBAA3F25A78B5E34FE54FC` (archived with its PDB in `nlc_tools/builds/20261129_234617_b3767912`).
- **Status:** runtime pending. Built on `nlc-3.589.246`.
- Corpses run on a slow scheduler: new `CCustomMonster::nlc_dead_schedule()`, called at the top of `CCustomMonster::shedule_Update` and `CAI_Stalker::shedule_Update` (which skips the former). A dead stalker or monster switches to `t_min/t_max` 1000/2000 (1-1.5 s steps instead of 0.1-0.6 s) once it has a death time, 10 s have passed since death and its physics shell is asleep; it goes back to the saved fast values while the ragdoll is awake (dragged, flung) and on a revival. Dead creatures stay online at any distance on the player's level, so this cuts the script binder and `Think` cost of every body there.
- **Required game data:** none (pairs with the 2026-11-29 `xr_motivator.script` dead fast path, which works without this exe).

## nlc-3.589.246 (2026-11-29)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0B314F531B09D8DDF42E0E3B6EEBFB303A62949684E5AA118BF18BD0269532B3` (archived with its PDB in `nlc_tools/builds/20261129_203132_0b314f53`).
- **Status:** runtime pending. Built on `nlc-3.589.245`.
- Item marks (Use held) are drawn through destroyed-box debris, dimmed, while the take stays blocked: new `CPhysicsShellHolder::PickupSeeThrough()` (visual or a parent directory listed in `[ph_pickup_see_through]`, cached per visual); `CActor::CanPickItem` takes an optional `behind_debris` out-flag that only the mark check (`PickupModeUpdate`) passes, so `info_trace_callback` skips see-through objects there; the pickup and assist checks pass nothing and debris still blocks them. Marks behind debris get `SPickupMark::blocked` (alpha x0.4, no target highlight).
- **Required game data:** `gamedata/config/system.ltx` (2026-11-29 or later): `[ph_pickup_see_through]` and `dynamicsox\part` in `[ph_capture_visuals]` (debris carry works without this exe). Older exes ignore the new section.

## nlc-3.589.245 (2026-11-29)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4628E5FF713564107184CDA9039686EDAFD82C86638EB2661B841FFF119F0202` (archived with its PDB in `nlc_tools/builds/20261129_001818_4628e5ff`).
- **Status:** runtime pending. Built on `nlc-3.589.244`.
- Actor falls and collisions hurt but no longer bleed: `CActor::g_Physics` stamps `m_nlc_fall_hit_ms` when it sends a strike hit; `CActorCondition::ConditionHit` takes the stamp once for a self-initiated strike within 1 s and sets `CEntityCondition::m_nlc_no_wound`, so `ConditionHit` skips `AddWound`. Health, pain and part damage are unchanged. Monster strikes (pseudogiant stomp), anomaly zones and scripted strikes that name the actor as draftsman (no stamp) still bleed (`docs/BLEED_FX_DESIGN.md` 12.8, 13.3).
- **Required game data:** none.

## nlc-3.589.244 (2026-11-29)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B205D4E3C97FE98FEB2B33C6D97F27EF3EA73E22C10F337420CAECE65A0F21A5` (archived with its PDB in `nlc_tools/builds/20261129_000242_b205d4e3`).
- **Status:** runtime pending. Built on `nlc-3.589.243`.
- New Lua method `CCustomMonster:nlc_reveal_enemy(enemy)`: a stalker learns `enemy` and its current position at once, without line of sight (psy phantom awareness, `sivol_psy_phantoms.script`). Same as `CMemoryManager::make_object_visible_somewhen` (squad enemy sharing): the enemy goes into visual memory as seen somewhen, the visible-now flag keeps its old value. Its preconditions are checked instead of VERIFYed: an unregistered agent-manager member logs and returns, and the record is looked up again after `add_visible_object` (which can refuse a destroyed object or `ai_ignore_actor`). Does nothing for monsters (`nlc_add_enemy` covers them).
- **Required game data:** `gamedata/scripts/sivol/sivol_psy_phantoms.script` (2026-11-28 or later) calls it inside `pcall`; older exes keep line-of-sight awareness.

## nlc-3.589.243 (2026-11-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E18A647247B24D3B2B113A3097264620AE105C3A933D64064A16F067FC36CBA3` (archived with its PDB in `nlc_tools/builds/20261127_200812_e18a6472`).
- **Status:** runtime pending. Built on `nlc-3.589.242`.
- `CHudItem::nlc_draw_k()` clamps `draw_speed_k * hud_draw_mass_k` to 0.3..3: both are writable from Lua, and the product divides show / hide motion and sound times ( a 0 would divide by zero ).

## nlc-3.589.242 (2026-11-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AF1A37A2ED200CE33651CC75D0FA2AA7E3B1ED0EC84BCFB6CAA8797EB43DD49E` (archived with its PDB in `nlc_tools/builds/20261127_183738_af1a37a2`).
- **Status:** runtime pending. Built on `nlc-3.589.241`.
- Suppressor `bullet_hit_power_k` / `bullet_speed_k` no longer clamped to 1.0 ( stock OGSR dropped the suppressors' +3..5 % damage, `CWeaponMagazined::ApplySilencerKoeffs` ).
- Tri-state reloaders ( tube shotguns, also the Mosin ): an empty reload takes magazine + 1 in one cycle when the HUD has the port-load clip `anm_add_cartridge_empty` ( player only, not jammed; `CWeaponShotgun::TriStateReload` ).
- Per-item draw speed: `draw_speed_k` ( hud section, falls back to the weapon section ) times the script field `hud_draw_mass_k` scales every show / hide motion of the actor's weapon ( `nlc_actor_motion_speed_k` ) and its sound timing; the sound pitch follows within 0.8..1.2 ( `HUD_SOUND::nlc_item_pitch_k` ). Global draw factors ( injury, Flytrap ) keep their full pitch. Lua: `CWeapon.hud_draw_speed_k`, `CWeapon.hud_draw_mass_k`.
- **Required game data:** `sivol_weapon_aim_speed.script` writes `hud_draw_mass_k` ( mass-based draw speed ); without it draw speed is the authored one.

## nlc-3.589.241 (2026-11-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B42F268F80FE3F4DC41024294E578E06BC60688E513C692ED90D0DF20E7799EC` (archived with its PDB in `nlc_tools/builds/20261127_012916_b42f268f`).
- **Status:** runtime pending. Built on `nlc-3.589.240`.
- `cloud_speed` default 1 -> 0.85 ( user test ).
- Pixel shader texture limit 16 -> 32 ( `CTexture::mtMaxPixelShaderTextures`, `SH_Texture.h` ); samplers stay at 16 ( `docs/TEXTURE_SLOT_LIMIT_DESIGN.md` ). Unblocks the fog sky copy on water.
- Over-limit FATAL in `CBackend::set_Textures` names the slot and texture.
- `dx10ShaderResourceStateCache::ResetDeviceState` resets the compute-shader views, range and update flag ( never reset before; the flag started indeterminate ).
- **Required game data:** `ssfx_water.ps` ( `SSFX_FOG_BG` ) and the 4 `effects_water*.s` ( `s_fog_bg` ): the water fog colour from the drawn sky; they need this exe ( 17 water slots ).

## nlc-3.589.240 (2026-11-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F50085F27947EA56EF499F5FF84B59A4D40668F87D4F9C868A952402D8F81746` (archived with its PDB in `nlc_tools/builds/20261127_010152_f50085f2`).
- **Status:** runtime pending. Built on `nlc-3.589.239`.
- Cloud drift slower: rate 0.7 + 0.6 x wind -> 0.35 + 0.5 x wind ( ~40 % slower at a moderate wind ); console `cloud_speed` ( 0-3, default 1 ) multiplies it.
- **Required game data:** none new.

## nlc-3.589.239 (2026-11-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `843E88B6EED0F2878B07AAABF4F6D5D762B6D3E182EE6B7A18ED903C9BF1DC76` (archived with its PDB in `nlc_tools/builds/20261127_002655_843e88b6`).
- **Status:** runtime pending. Built on `nlc-3.589.238` after a two-agent review (`docs/RAIN_CLOUDS_DESIGN.md` 5.7).
- Sun breaks: own volumetric shaft intensity, no screen-space shafts, no sun sprite / flares / scope glare; gameplay light ( stealth, `LightTrack` ) uses the sun x ( 1 - coverage ).
- Glass binds `$user$nlc_sky_bg` ( fog colour from the drawn sky ).
- **Required game data:** `nlc_sun_breaks.h` ( new ), `ssfx_cloud_shadows.h`, `ssfx_fog_atmo.h`, `ssfx_fog_sun.h`, `ssfx_water.ps`, `water_puddles.ps`, `ssfx_glass.ps`, `effects_rain_splash.ps`, `nlc_rain_far.ps`, `effects_water*.s` ( 4 ), `effects_water_puddles.s`; `default_np_rain.ltx` ( odds 0.32 ).

## nlc-3.589.238 (2026-11-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `FA7103CCE2165D0F2D07BA5B3A39DA6225D91DDA1E8F1F995E70ED640D54E9AA` (archived with its PDB in `nlc_tools/builds/20261127_000805_fa7103cc`).
- **Status:** runtime pending. Built on `nlc-3.589.237` (`docs/RAIN_CLOUDS_DESIGN.md` 5); includes the committed HUD animation change (`player_hud.cpp/.h`).
- Wind strength breathes x 0.65 ~ 1.35 over ~25 / ~4 game minutes ( `wind_var`, 0 = the weather file's value ).
- Sun breaks in overcast: weather keys `nlc_sun_breaks` ( share of the ground in cloud shadow ) and `nlc_sun_breaks_odds` ( share of the time open ); constant `nlc_sun_breaks`; the section's sun only with cloud shadows compiled in ( `g_nlc_cloud_shadows_on` ), no sun-shaft floor for it.
- **Required game data:** `ssfx_cloud_shadows.h`; weather files `config/environment/weathers/*.ltx` ( wind curves, sun breaks ).

## nlc-3.589.237 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D271812DC8C2A31638CD2C5E0FE6A754779B80EF2DEEC81324E085AC236BD464` (archived with its PDB in `nlc_tools/builds/20261126_224505_d271812d`).
- **Status:** runtime pending. Built on `nlc-3.589.236` (`docs/RAIN_CLOUDS_DESIGN.md` 4.5).
- Fog colour from the drawn sky: `phase_nlc_sky_bg` copies the sky + clouds ( `rt_Generic_0` after `RenderClouds`, before `draw_combine_1` ) into `$user$nlc_sky_bg` ( 80 x 45 ), main view and scope view; `ssfx_fog_atmo.h` `SSFX_FOG_BG` fades far geometry into it instead of the cloudless sky cube ( pale trees / buildings under an overcast, worst at low `rs_vis_distance` ).
- Rain splashes half the size ( peak 0.6 of the mesh ), life 0.22 -> 0.13 s, faded out earlier.
- `ssfx_cloud_shadows` default 1 -> 0.7.
- **Required game data:** shaders `nlc_sky_bg.ps/.s`, `ssfx_fog_atmo.h`, `combine_1.ps`, `combine.s`, `nlc_rain_far.ps/.s`, `effects_rain_splash.ps/.s`; menu `ui_mm_opt_shaders.script`.

## nlc-3.589.236 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `397F239989F10BF808E582FB5D98AE3B7D8C93A9E696161C7300FDD0730D6AEF` (archived with its PDB in `nlc_tools/builds/20261126_175054_397f2399`).
- **Status:** runtime pending. Built on `nlc-3.589.235` (`docs/RAIN_CLOUDS_DESIGN.md` 4).
- Includes the pending chamber source changes from `.235` ( +1 player-only, an ammo-type change empties the gun ).
- Wind turns with the game time ( slow turn + drift, `wind_turn` ); real-time gust swing only for the rain drops ( `wind_gust_dir` ); wind direction blended along the shorter arc. Showers pulse x 0.5 ~ 1.5 ( `rain_pulse` ); `level.rain_factor()` stays unpulsed.
- Rain drops: small spread ( `rain_spread` ), fall speed independent of the wind, per-drop lean by speed, gust sheets travelling downwind ( `rain_sheets` ); splash chance 0.45 ~ 1, splash grows and fades ( 0.22 s ); rain loudness by rain strength.
- Clouds and cloud shadows drift with the wind ( `cloud_drift` ); constants `nlc_cloud_ofs`, `nlc_wind_int` / `_old` ( integrated wind drift ), `wind_params.z` ( base direction ).
- Distant rain pass ( `phase_nlc_rain_far`, shader `nlc_rain_far` ) after the forward pass and in the scope view: veil, streak layers, ground hits; `ssfx_rain_far`, `ssfx_rain_veil`, `ssfx_rain_ground`.
- **Required game data:** shaders `nlc_rain_far.ps/.s`, `clouds.vs`, `effects_rain_splash.ps`, `ssfx_cloud_shadows.h`, `accum_volumetric_sun.ps/.s`, `screenspace_wind.h`, `ssfx_water.ps`, `deffer_terrain_high_flat.ps`; menu `ui_mm_opt_shaders.script`, `ui_mm_opt_main.script`, `ui_mm_opt.xml`, `ui_st_mm.xml` ( eng / rus ).

## nlc-3.589.235 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `24DDD848989EB7B255EB034CC4AEFEAB746CE3B2AD5293C6B5FE994848B7C9D1` (archived with its PDB in `nlc_tools/builds/20261126_170128_24ddd848`).
- **Status:** runtime pending. Built on `nlc-3.589.234`.
- One in the chamber ( `CartridgeInTheChamberEnabled` per weapon section, already in OGSR, now finished ): a reload started with a round left in the gun loads magazine + 1.
- The reload key tops up a gun at exactly the magazine size ( 30 / 30 after a shot from 31 ); grenade mode and misfires unchanged.
- An ammo-type change keeps the chambered round of the old type on top; the magazine takes the new type ( partial reload animation ). The kept round's type is not saved: after a save / load it counts as the new type.
- Tube shotguns ( `tri_state_reload` ) take one more shell when reloaded with a shell left; a same-type refill queued by script keeps the +1.
- NPC planner: a weapon at magazine size or more counts as full ( the old `==` would keep a stalker in its reload action at magazine + 1 ).
- **Source after this build (ships with the next one):** the +1 applies only to the player's gun; NPC weapons keep the plain magazine. An ammo-type change empties the gun, chamber included, and loads a plain magazine of the new type ( the kept mixed round is dropped: its type is not saved, so a save / load converted it ); the reload plays the full animation again.
- **Required game data:** `CartridgeInTheChamberEnabled` in 37 root weapon sections + `false` on `wpn_eagle_m1`; `kotovod.script`, `kotovod/dsh_reload.script`, `ui/ui_inv_descr.script`.

## nlc-3.589.234 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E2D712C07A7A4BC9F058E955A522C5AAF95DB734DB93F9EE85D972115A153C8A` (archived with its PDB in `nlc_tools/builds/20261126_132442_e2d712c0`).
- **Status:** runtime pending. Built on `nlc-3.589.233` (`docs/LOOT_INTERACTION_DESIGN.md` 21).
- Lua: `actor:nlc_hold_slot_switch(ms)` ( 0 ends it ). While held, slot keys 1-6, next / prev slot ( mouse wheel included ) and the detector key are remembered instead of acted on; the last one replays once the hold ends or lapses.
- **Required game data:** `sivol_loot_anim.script`, `sivol_belt_gesture.script`.

## nlc-3.589.233 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F749C5F8FE4988409848ABBC233C1C616476273A3DA6A205753B6AA3D8B3A917` (archived with its PDB in `nlc_tools/builds/20261126_130917_f749c5f8`).
- **Status:** runtime pending. Built on `nlc-3.589.232` (`docs/LOOT_INTERACTION_DESIGN.md` 20, review fixes).
- Lua: `game.hud_motion_hand_slot(hand)` returns 0 (no clip), 1 (main slot) or 2 (free-hand slot).
- `game.stop_hud_motion()` and `stop_hud_motion_hand(2)` end both slots ( they promoted the free clip before ); the timed clip end still promotes.
- Empty hands: an arm that was not drawn starts a main-slot clip without mixing, even while the other arm runs a clip.
- Attaching an item ends the free-hand slot; no promotion onto a hand that holds an item.
- **Required game data:** `sivol_loot_anim.script` ( slot resync ).

## nlc-3.589.232 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F2024EE1802EBCB355EE60E42AF9E8AFEF9365B8EC87F6279032CAEA8596D050` (archived with its PDB in `nlc_tools/builds/20261126_031816_f2024ee1`).
- **Status:** runtime pending. Built on `nlc-3.589.231` (`docs/LOOT_INTERACTION_DESIGN.md` 18).
- Empty hands: an arm model is drawn only while a script clip animates that arm ( the other arm showed its stale pose beside a one-hand clip: initial pose after a load, frozen sprint pose ).
- Empty hands: each arm takes the offset of the clip it runs ( the free-hand slot reads its own section ); an arm already drawn eases to a new offset ( 80 ms ) instead of jumping.
- The free-hand slot mixes from the arm's pose when that arm was drawn on the last frame ( sprint pose handover ).
- The arms are posed in `update()` while any script clip runs; a clip from hidden hands settles the track clocks first ( no 66 ms skip ).
- `bpui` no longer hides the hands or the first-person body shadow by default; consoles `bpui_hands 1` / `bpui_body 1` restore the old skips.
- **Required game data:** `sivol_loot_anim.script` ( sprint lowering of the other arm ).

## nlc-3.589.231 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0C3DDA9F205511C4DF5C4918CFCDBF479C2416D10611E603AFEA4DC980A27E81` (archived with its PDB in `nlc_tools/builds/20261126_025343_0c3dda9f`).
- **Status:** runtime pending. Built on `nlc-3.589.230` (`docs/LOOT_INTERACTION_DESIGN.md` 17).
- A script clip that starts while the hands are hidden ( no clip, nothing held ) starts without mixing and the hands are drawn from its 3rd frame ( first empty-hand clip after a load showed the bind pose at the camera; after sprinting the clip blended from the stale sprint pose ). The free-hand slot starts the same way.
- The 2-frame item-model hide only applies when no clip with an item model was running ( chained clips such as the backpack open / idle / close no longer blink ).
- **Required game data:** none.

## nlc-3.589.230 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CADC2A1C7730ECD7358411CD32017331B5E41BD9B76E50C95EA1CF6440BF111A` (archived with its PDB in `nlc_tools/builds/20261126_023641_cadc2a1c`).
- **Status:** runtime pending. Built on `nlc-3.589.229` (`docs/LOOT_INTERACTION_DESIGN.md` 14, 16).
- Lua: `game.play_hud_motion_free_hand(hand, section, key, mix, speed)` plays a one-hand clip on the free hand while a one-hand clip runs on the other ( empty hands only; the free clip becomes the main one when the main clip ends first ); `game.stop_hud_motion_hand(hand)`.
- Review fixes: eased blends are matched by model / part / motion before use and dropped when the hands model is rebuilt; the ease follows `start_k` / `stop_k` and skips reverse clips; either key bound to Use keeps the item marks on; no marks after death; `pickup_item` refuses live or fake projectiles.
- **Required game data:** none new ( `sivol_loot_anim.script` uses the free-hand calls ).

## nlc-3.589.229 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `45878F13DD6197FD627E745CBF8F2C033920D526F281BF2FCFC8D932375BDCCD` (archived with its PDB in `nlc_tools/builds/20261126_013742_45878f13`).
- **Status:** runtime pending. Built on `nlc-3.589.228` (`docs/LOOT_INTERACTION_DESIGN.md` 13).
- Script HUD clips: `ease_in` / `ease_out` ( share of the clip ) and `ease_speed` ( speed at the ends ) in the HUD section slow the start and end of a clip; the returned length includes the ease. Hands and item model blends are steered together; looping clips are not eased; the Flytrap rescale keeps working.
- **Required game data:** `misc/items/anim_items/anm_other.ltx` ( ease keys ).

## nlc-3.589.228 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8AA8BF80DE2056555F25C97117865C2B7946D4055418B08A5A85EF14BAF76EBE` (archived with its PDB in `nlc_tools/builds/20261126_010050_8aa8bf80`).
- **Status:** runtime pending. Built on `nlc-3.589.227` (`docs/LOOT_INTERACTION_DESIGN.md` 10, 12).
- `use_ray_from_camera` ( `actor.ltx [actor]` ): the use / pickup target comes from a short camera-centred ray when an item in hand moves the crosshair ray to the barrel; the crosshair and `level.get_target_obj` keep the barrel ray.
- Item marks: `pickup_info_name_radius` and `pickup_info_name_target_only`; names sit above the item centre.
- Script HUD clips: `blend_in` / `blend_out` ( s ) in the HUD section set the crossfade into the clip and back to the weapon ( one-hand clips ).
- The scripted `item_visual` model is not drawn on a clip's first 2 frames ( a gas-mask flash at the wrong place ).
- Lua: `get_actor_obj().use_ray_from_camera`, `pickup_info_name_radius`, `pickup_info_name_target_only`.
- **Required game data:** `creatures/actor.ltx`, `misc/items/anim_items/anm_other.ltx` ( blend keys ).

## nlc-3.589.227 (2026-11-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C4B31C0E8A60C68EA0B38E3D2263112FC1ACCE39CA0D28B395FDDDC89CD1C038` (archived with its PDB in `nlc_tools/builds/20261126_001432_c4b31c0e`).
- **Status:** runtime pending. Built on `nlc-3.589.226` (`docs/LOOT_INTERACTION_DESIGN.md` pass 1, E1-E4').
- Pickup assist from `actor.ltx [actor]`: `pickup_assist_enabled` ( false = crosshair-only pickup ), `pickup_assist_actor_radius`, `pickup_assist_ray_radius`, `pickup_assist_cone_deg`, `pickup_assist_min_radius`. Defaults equal the stock 2 m / 1 m cylinder; items behind the camera are skipped.
- Item marks while Use is held ( `PickupInfoDraw` ): `pickup_info_mode` name / dot / both, dot texture, size near / far, colour, target colour + `pickup_info_highlight_target`, distance fade, `pickup_info_hold_ms`. Marks follow the key, not the one-shot pickup mode, and skip items the pickup would refuse ( no CanTake, RPG / fake grenade, just dropped ).
- Lua: `get_actor_obj():pickup_item(obj)` takes an item through `SendPickUpEvent` without the before-pickup hook ( refusals logged as `! [pickup_item]` ); `get_actor_obj().pickup_assist_*` / `pickup_info_*` fields for live tuning; `open_inventory_box` also opens a dead stalker's loot window.
- **Required game data:** `creatures/actor.ltx` ( new keys ), `textures/ui/ui_loot_dot.dds`.

## nlc-3.589.226 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `61BA01F646842ED45D2346BB4A8CCAA0696F72C5BC08881CABB5A508B288CD19` (archived with its PDB in `nlc_tools/builds/20261125_224628_61ba01f6`).
- **Status:** runtime pending. Built on `nlc-3.589.225` (`docs/BELT_GESTURE_DESIGN.md`).
- Left and right Alt now reach the script key release and hold callbacks (`Level_input.cpp`; the press always did). Tap/hold actions in `bind_stalker.script` (accumulator key, inventory, gas mask and others) work when bound to Alt. F4 stays excluded.
- **Required game data:** none.

## nlc-3.589.225 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A78D00283CA1C655B7AC2236C3C926995217381785D831AA3267AA5666733A02` (archived with its PDB in `nlc_tools/builds/20261125_195744_a78d0028`).
- **Status:** runtime pending. Built on `nlc-3.589.224` (`docs/SCOPE_TRUE_PIP_DESIGN.md` 21).
- `r_3dss_pip_ss` default 1.0 ( was 1.5 ).
- **Required game data:** `text/eng|rus/ui_st_mm.xml` ( defaults and FPS costs in % ), `3dss_reticle.ps` and the scope profiles of .224 with the PU / TOZ tweak.

## nlc-3.589.224 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `BD39B7E5FDCA71AC8BD1C7C4E47B48F507EB44A1C0B8EBF68B15CB3B48C8784F` (archived with its PDB in `nlc_tools/builds/20261125_193326_bd39b7e5`).
- **Status:** runtime pending. Built on `nlc-3.589.223` (`docs/SCOPE_TRUE_PIP_DESIGN.md` 19-20).
- True PiP: per-optic lens look ( `s3ds_pip_o1/o2` custom params from `3d_pip_look` / `3d_pip_look2` keys ), strength `r_3dss_pip_look_scale` ( menu "Glass character" ); scope AO and SSR at half size or less; no scope-DLSS warm-up while the second view is selected ( created on first need in the fallback ).
- **Required game data:** `3dss_reticle.ps`, `ogsr_shaders_control.script`, menu files, `add_scopes.ltx`, `w_sv98.ltx`, `w_awm.ltx`, `w_toz34_hunter.ltx`, `w_g36.ltx`.

## nlc-3.589.223 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `87009B9151178278DBDC3D1F0F8E35D0D41459ED09BA9F9BF10B9DDE08339ACA` (archived with its PDB in `nlc_tools/builds/20261125_191436_87009b91`).
- **Status:** runtime pending. Built on `nlc-3.589.222` (`docs/SCOPE_TRUE_PIP_DESIGN.md` 18).
- `r_3dss_pip_ssr` is an on/off command ( menu check box "Reflections in the 3D scope" ); lens look defaults from the .222 test ( `r_3dss_pip_look` y 0.2, `r_3dss_pip_look2` w 0 ).
- **Required game data:** `3dss_reticle.ps`, `ui_mm_opt.xml`, `ui_mm_opt_video_adv.script`, `ui_mm_opt_main.script`, `text/eng|rus/ui_st_mm.xml`.

## nlc-3.589.222 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `28F2147684ED64E9F5922543EC9B03395AA883C31C9B60BA7A2642FB31C312C8` (archived with its PDB in `nlc_tools/builds/20261125_060724_28f21476`).
- **Status:** runtime pending. Built on `nlc-3.589.221` (`docs/SCOPE_TRUE_PIP_DESIGN.md` 17).
- True PiP scope view: wet-surface reflections ( own SSR history, `r_3dss_pip_ssr` 1 ), rain puddles, motion vectors of the scope G-buffer ( AO / SSR reprojection ); scope history reset after a skipped scope frame or a camera cut.
- Lens look: signed distortion ( pincushion by default ), rim warp ( `r_3dss_pip_look2.w` ), chromatic aberration over the lens ( `r_3dss_pip_look2.z` ); image tc clamped.
- **Required game data:** `3dss_reticle.ps`, `ssfx_ao.ps`, `ssfx_ssr_combine.ps` ( plus the `.221` set ).

## nlc-3.589.221 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6E5AFA11E48B5AA885AFA3C475FE94728C118EF98D7B257B30E6B0F396C094C1` (archived with its PDB in `nlc_tools/builds/20261125_023202_6e5afa11`).
- **Status:** runtime pending. Built on `nlc-3.589.220`; true PiP batches 2 and 3 (`docs/SCOPE_TRUE_PIP_DESIGN.md` 16).
- True PiP scope view: bullet holes, blood and level decals; heat haze ( distortion ); rain streaks, splashes and thunderbolts ( drawn only, the rain step is shared once per frame ); ambient occlusion with its own history ( `r_3dss_pip_ao` 1; `ssfx_compare.y` = AO bypass ); fog scattering; volumetric sun and lamp beams ( `r_3dss_pip_volumetric`, off ); lights outside the scope cone skipped.
- Lens look of the scope image ( `r_3dss_pip_look`, `r_3dss_pip_look2` ): edge softness, mild barrel distortion about the aim point, glass transmission and tint, eye-box tunnelling with magnification, rim colour fringe, sun glare ( engine: sun position in the scope image and its visibility, `s3ds_sun` ).
- Defaults: `r_3dss_pip` Second view, `g_3dss_lens_mode` Lens ( fresh settings only ).
- Sun visibility of the lens flare is 0 when there is no flare or the sun is behind the camera ( was the last value ).
- Anomaly haze draw-order memory is kept by the main view only ( the scope pass overwrote it ).
- **Required game data:** `3dss_reticle.ps`, `ssfx_ao.ps`, `combine_1.ps`, `text/eng|rus/ui_st_mm.xml`.

## nlc-3.589.220 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AC94602B72657B38D69246BB7D632593990F71B9B3D56691A60FADB5DE0B80C8` (archived with its PDB in `nlc_tools/builds/20261125_014659_ac94602b`).
- **Status:** runtime pending. Built on `nlc-3.589.219` (`docs/SCOPE_TRUE_PIP_DESIGN.md` 14).
- True PiP: the scope G-buffer ( deferred list ) and the scope LOD imposters set the scope-size viewport. Without it the scope image used the main viewport: stretched in width, zoom anchored at the bottom-right, and sun shadows reconstructed from the wrong positions.

## nlc-3.589.219 (2026-11-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `9404228D40213D2CD9B7EEA1F0AD0B527E1601FDCC55427584170D77023E8982` (archived with its PDB in `nlc_tools/builds/20261125_012606_9404228d`).
- **Status:** runtime pending. Built on `nlc-3.589.218`; true PiP scope view, batch 1 (`docs/SCOPE_TRUE_PIP_DESIGN.md` 13).
- True PiP for 3D scopes ( `r_3dss_pip` 1, lens / hybrid mode ): while the lens is up the world is drawn a second time from the main eye with a narrow square projection into a square target set sized to the lens on screen ( `r_3dss_pip_ss`, `_res`, `_margin` ), and the lens samples it instead of magnifying the frame. Own traversal in a dsgraph context ( LOD / SSA at the scope FOV, `r_3dss_pip_lod` ); the scope set is swapped in for the main targets ( `CTexture::swap_views` ) inside main-thread windows after the sun accumulation, per light batch and before the combine; sun from this frame's cascades, shadowed lights per batch; AO / IL / screen-space shadows / water reflections neutral in the scope; exposure from last frame. Not in the scope yet: volumetrics, fog scattering, wallmarks, rain drops, distortion. `r_3dss_pip_debug` 1 / 2 logs `[3DSS-PIP]`. Idea credit: smoke-0n-the-water ( stalker-dlss-fg-bodycam-pip ) and TheLostInPlace ( xray-monolith-pip ).
- Shadowed lights allocate only the free render contexts ( was always up to 9; FATAL when another pass held one ).
- Cloud-shadow drift advances once per frame even when the sun cascades are accumulated twice.
- **Required game data:** `3dss_reticle.ps`, `ui_mm_opt.xml`, `ui_mm_opt_video_adv.script`, `ui_mm_opt_main.script`, `text/eng|rus/ui_st_mm.xml`.

## nlc-3.589.218 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `62B3004566D03F710816EB91B19127C866016E5CF465A823D6D7622344E8E38A` (archived with its PDB in `nlc_tools/builds/20261118_232231_62b30045`).
- **Status:** runtime pending. Built on `nlc-3.589.217`; final review fixes (`docs/REFLECTIONS_AO_DESIGN.md` 4.31 / 4.32).
- Rain: surplus drops ( after the rain eased ) are removed once expired; they were drawn flying on through roofs and fired stale splashes every frame ( `dxRainRender::Calculate` ).
- Impacts: physics contacts gated by the speed into the surface ( > 2 m/s ) instead of the particle gate ( bolts thrown far gave no rings ); buffer cleared on level change ( `nlc_impact_clear` ); footfall ring life 0.8 s.
- Anomaly haze: the profile list is kept apart from the chosen profile ( `m_nlc_haze_list` ).
- **Required game data:** `ssfx_ssr.ps` ( debug views removed, puddle Fresnel blend fixed at 0.5, cover gate independent of `ssfx_ssr_terrain` ), `rain_patch_normal.ps`, `ssfx_haze.ps`.

## nlc-3.589.217 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B038568F918718D17C76ABECC26D7B7DF24BE758EBEAE1BA4BF35A6B3AAF9732` (archived with its PDB in `nlc_tools/builds/20261118_225018_b038568f`).
- **Status:** runtime pending. Built on `nlc-3.589.216` (`docs/REFLECTIONS_AO_DESIGN.md` 4.30).
- Rain map straight down again by default ( `r3_rain_slant_mode` 0; 1 = the .212 slanted map ). The lean is exported as `ssfx_rain_slant` ( xz upwind offset per metre of cover height ): shaders test a covered point once more upwind, so slanted rain only adds wetness ( no dry rain shadow beside trucks and walls ).
- Footfall impacts: not the actor's own while the visible-body puppet is active ( `nlc_visible_body_active`, HUDManager.cpp ). Impact ripples range 30 -> 40 m.
- **Required game data:** `ssfx_ssr.ps`, `rain_patch_normal.ps`, `nlc_ripples.h`, `deffer_terrain_high_flat.ps`, `ssfx_water.ps`, `config/environment/terrain_wet.ltx`, `config/misc/zone_buzz.ltx`.

## nlc-3.589.216 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0FBEAD3DEA2A99397031E7B15AC6596559B836E0BFA6C90EBD8F3BBB1EFE22B6` (archived with its PDB in `nlc_tools/builds/20261118_221723_0fbead3d`).
- **Status:** runtime pending. Built on `nlc-3.589.215` (`docs/REFLECTIONS_AO_DESIGN.md` 4.28).
- Rain drops wrap by their landing column ( P along D to eye height ), not their position: slanted drops born upwind were wrapped at once to the downwind side ( `dxRainRender::Calculate` ).
- Impact events ( `nlc_impact_add` / `nlc_impacts_copy`, xr_3da, locked ring of 32 ): static bullet hits ( `FireShotmark` ), physics contacts ( `TContactShotMark`, bolts / grenades / bodies ), explosions ( `CExplosive::Explode` ), footfalls ( `CStepManager::update` ). Binders `ssfx_impacts`, `ssfx_impacts_p`, `ssfx_impacts_n` ( 16 nearest within 30 m ) and `ssfx_puddle_ripples`. Puddle splash per fresh impact ( `dxRainRender::render_impacts`, shader `effects
lc_impact_splash`, gated in the pixel shader by the G-buffer at the impact point ).
- Console: `ssfx_impact_ripples` ( 0 ~ 2, default 1 ), `ssfx_impact_splash` ( 0 ~ 2, default 1 ), `ssfx_puddle_ripples` ( A/B vector, 0 = new ).
- Anomaly haze: `nlc_haze` may list profiles ( `haze_buzz,haze_buzz_weak` ), the first allowed on the level is used.
- **Required game data:** `nlc_ripples.h` ( new ), `nlc_impact_splash.ps` ( new ), `effects_nlc_impact_splash.s` ( new ), `deffer_terrain_high_flat.ps`, `ssfx_water.ps`, `ssfx_ssr.ps`, `rain_patch_normal.ps`, `rain.s`, `config/environment/anomaly_haze.ltx`, `config/misc/zone_buzz.ltx`.

## nlc-3.589.215 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `5780F5E1980A5EDC4882B49E11BA936B3B628EE17B2CA47A1FC69C7D108473FD` (archived with its PDB in `nlc_tools/builds/20261118_210617_5780f5e1`).
- **Status:** runtime pending. Built on `nlc-3.589.214` (`docs/REFLECTIONS_AO_DESIGN.md` 4.25).
- Rain depth map without tree trunks: `CBlender_Tree` flags its non-blended shadow element `bTreeTrunk` ( not object LODs ), `render_rain::render` skips it as it skipped `bTreeBranch`. No rain shadow / fog shaft of trees with the wind-slanted map; roofs, cars, rocks and other MU models stay in. Console `r3_rain_map_trees` ( 0 default, 1 = old ). `ShaderElement::equal` compares both tree flags.
- Rain drop gusts: console `rain_gust` ( 0 ~ 2, default 0.3, old 2 ) and `rain_gust_speed` ( 0.01 ~ 1, default 0.15, old 0.3 ) in `CEffect_Rain::Prepare`.
- **Required game data:** `deffer_terrain_high_flat.ps` ( earth puddles: amount and soft shaping before the ripples, no x 0.6 cap, sharp edges ).

## nlc-3.589.214 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `525C9FFBB18D6F80EABB42BC18D993C4CEF74B939A2A50251349FDCBAF78748E` (archived with its PDB in `nlc_tools/builds/20261118_193505_525c9ffb`).
- **Status:** runtime pending. Built on `nlc-3.589.213` (`docs/REFLECTIONS_AO_DESIGN.md` 4.22).
- SSR hit thickness from the ray's step ( + 0.25 m + 2 % ), also in the binary step; no miss fallback after passing behind an occluder ( trunks / foliage as dark bands in puddles ).
- Terrain wet table: second value per texture = puddle amount ( `ssfx_terrain_puddle`, + 1 per splat channel ); log line shows `softness,puddles`.
- Rain: `nlc_rain_raw` keeps the weather file density ( 0 ~ 3; `rain_density` stays clamped to 1 for every other consumer ). Streak alpha 0.3 ~ 1.5 ( vertex colour alpha / 2 ), length up to x1.3, heavy rain up to ~60 % more drops ( capped at 3800, quad index buffer 4096 ), splash chance 0.3 x density. Defaults `ssfx_rain_1` width 0.05, `ssfx_rain_2` alpha 0.8 / brightness 0.2, `ssfx_rain_3` splash alpha 0.35.
- **Required game data:** `effects_rain.vs` ( new ), `effects_rain.ps`, `deffer_terrain_high_flat.ps`, `ssfx_ssr.ps`, `config/environment/terrain_wet.ltx` ( `softness, puddles` ). Tree crowns were already out of the rain map ( `r_dsgraph_render_graph( 0, true )` skips tree branches ).

## nlc-3.589.213 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D65E889993C0A5EB7BA15422821003847694E35B08F5EF2C43D9FD23D726CD6F` (archived with its PDB in `nlc_tools/builds/20261118_183648_d65e8899`).
- **Status:** runtime pending. Built on `nlc-3.589.212` (`docs/REFLECTIONS_AO_DESIGN.md` 4.20).
- Terrain wet softness per detail texture: `CBlender_BmmD` ( parallax terrain ) reads `config\environment	errain_wet.ltx` ( exact names, else the longest matching keyword ) and gives each terrain shader `ssfx_terrain_soft` ( softness + 1 per splat channel, 0 = unknown ). Logged per terrain material as `[nlc_terrain_wet]`.
- **Required game data:** `config/environment/terrain_wet.ltx` ( new ), `deffer_terrain_high_flat.ps`, `rain_patch_normal.ps`.

## nlc-3.589.212 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0D5080707B4D072766A3C0F519E263FB94F466936CA2A14064B56D94C97BBB31` (archived with its PDB in `nlc_tools/builds/20261118_170535_0d508070`).
- **Status:** runtime pending. Built on `nlc-3.589.211` (`docs/REFLECTIONS_AO_DESIGN.md` 4.15 - 4.17).
- Wind-slanted rain map: in rain `RainLight.direction` follows the rain's lean ( `wind_direction`, `wind_velocity`, as `CEffect_Rain::Prepare` without the gust ), pitch capped 30 degrees, smoothed and stepped; new `r3_rain_wind_slant` ( 0 ~ 1, default 1, live ). The fog-only map stays vertical.
- Removed: `ssfx_haze_reflect` and the haze scissor extension ( `.211`; the shader side was taken out in `.211c` ).
- **Required game data:** none new ( `ssfx_haze.ps` `.211c` ).

## nlc-3.589.211 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E308213662D73B6E4325ED654B7B62BD60A7107212F5FF8A51B4E05BFFE8D9FD` (archived with its PDB in `nlc_tools/builds/20261118_163419_e3082136`).
- **Status:** runtime pending. Built on `nlc-3.589.210` (`docs/REFLECTIONS_AO_DESIGN.md` 4.13 / 4.14).
- Rain depth map: `r3_rain_map_radius` ( 0 ~ 1000 m, default 100, live; 0 = the old frustum fit ) caps the map square, centred half a radius ahead. The fit was ~500 m and more ( ~1 m texels at 1024 ): blocky, shimmering cover edges in the wet surfaces, SSR cover tests and the fog gate.
- Anomaly haze in puddles: `haze_p9.w` = `ssfx_haze_reflect` ( 0 ~ 2, default 1, live ) while the ground is wet; the scissor box reaches 2 R further down for the mirror image.
- **Required game data:** `ssfx_haze.ps`, `ssfx_haze.s`, `rain_patch_normal.ps`.

## nlc-3.589.210 (2026-11-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4567AF15E7E165786863E92A1F6AB369ECF1D316FF557636F8A5C508159BFD01` (archived with its PDB in `nlc_tools/builds/20261118_155758_4567af15`).
- **Status:** runtime pending. Built on `nlc-3.589.209`. Reflections / AO / wet surfaces follow-up (`docs/REFLECTIONS_AO_DESIGN.md` 4.12) and the IL visibility maps (`docs/IL_DESIGN.md` 4.6).
- World AO without the weapon: `ssfx_copy_pos_world` copies the position buffer right before the HUD is drawn to `$user$ssfx_pos_world` ( AO pass on ); the AO gets `ssfx_ao_params3.x` = copy valid. The same copy has the normals before `draw_rain`.
- `draw_rain`: full-screen triangle kept inside the far plane ( `d_Z <= 0.99999` ); in rain weathers with `r3_dynamic_wet_surfaces_far` beyond the far plane the whole wet-surface pass never drew.
- Rain map for the SSR cover tests: exported whenever it is rendered ( rain or fog gate mode 2 ); `ssfx_fog_map.w` = map valid, `.x` stays the fog gate flag.
- SSR: `ssfx_ssr_setup.w` = `ssfx_ssr_dry` ( reflection strength under cover while it rains ); scene copy for reflections only on frames with an SSR or water pass.
- `ssfx_wetsurfaces_2` default intensity 0.7 -> 1.0.
- IL ( from `docs/IL_DESIGN.md` 4.6, another session ): beam-hit spot fill ( `ssfx_il_light_fill_traced` ) and per-light visibility maps ( `ssfx_il_vis`, `ssfx_il_vis_update` ), `ssfx_il_params.x` negative as the signal.
- **Required game data:** `ssfx_ao.ps`, `ssfx_ao.s`, `ssfx_ssr.ps`, `ssfx_ssr.s`, `ssfx_fog_atmo.h`, `rain.s`, `nlc_rain_notransform_2uv.vs`, `rain_patch_normal.ps`, `rain_apply_gloss.ps`, `deffer_terrain_high_flat.ps`, `ssfx_il.ps`.

## nlc-3.589.209 (2026-11-16)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `EAF344C44BB3D373DDB97E76769DCCD75329121633ABC62F1961905835FC69A3` (archived with its PDB in `nlc_tools/builds/20261116_022439_eaf344c4`).
- **Status:** runtime pending. Built on `nlc-3.589.208`. Reflections and AO review (`docs/REFLECTIONS_AO_DESIGN.md` 3).
- Reflection source: `phase_ssfx_scene_prev` copies the finished scene ( after forward pass, haze, volumetrics, distortion; before fog scattering and bloom ) to `$user$ssfx_scene_prev`; SSR and the water prepass get `ssfx_scene_prev_k` ( strength, 0 without a valid previous frame ).
- `SSFX_SSR_QUALITY` is now defined for the SSS 23 SSR ( was never set: always 24 steps ); `ssfx_ssr_setup.z` = terrain fix; AO `ssfx_ao_params2` .y flora strength, .w radius fix.
- New console: `ssfx_ssr_forward` ( 0 ~ 1, default 1, live ), `ssfx_ssr_terrain` ( 0 / 1, default 1, live ), `ssfx_ssr_quality` ( 1 ~ 3, default 2, game restart ), `ssfx_ao_radius_fix` ( 0 / 1, default 0, live ), `ssfx_ao_flora` ( 0 ~ 1, default 1, live ).
- **Required game data:** `ssfx_scene_prev.h` ( new ), `ssfx_ssr.ps`, `ssfx_ssr.s`, `ssfx_ssr_combine.ps`, `ssfx_water_ssr.ps`, `ssfx_water_pass.s`, `ssfx_ao.ps`, `ssfx_ao_blur.ps`, `combine_1.ps`, `deffer_terrain_high_flat.ps`; `rspec_*.ltx`, `ui_mm_opt_shaders.script` ( defaults ).

## nlc-3.589.208 (2026-11-16)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `85B761492793461F6540392C1836A96BA63D9EE8D747A9B731B4F73903920AFF` (archived with its PDB in `nlc_tools/builds/20261116_013030_85b76149`).
- **Status:** runtime pending. Built on `nlc-3.589.207`. IL code-review batch (`docs/IL_DESIGN.md` 4.4).
- Known lights: also lights within 16 m in sectors reached by this frame's portal traversal ( source behind the player ); fill reach in the engine ( `ssfx_il_light_fill`, spot centre at most 1.5 m along the axis ); slots whose fill misses the frustum skipped; 16 slots; lights within 0.3 m ( was 1.5 m ) and the torch omni ( `actor_torch.omni_pos`, `Torch.cpp` ) skipped; slots cleared on history reset; `ssfx_il_lights_info` answers when the pass is off.
- New session console: `ssfx_il_lights_reach` ( 0.5 ~ 2 ), `ssfx_il_lights_thick` ( 0.2 ~ 1.5 ), `ssfx_il_lights_floor` ( 0 ~ 1 ).
- **Required game data:** `ssfx_il.ps` ( `.208` ), Shaders tab row "Light fill out of view" ( `ui_mm_opt.xml`, `ui_mm_opt_shaders.script`, `ui_mm_opt_main.script`, eng / rus `ui_st_mm.xml` ).

## nlc-3.589.207 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `2DF448138428AF4E9A292609238E03FA03C1E0278E720E48CC329CD4D8463E61` (archived with its PDB in `nlc_tools/builds/20261114_224415_2df44813`).
- **Status:** runtime pending. Built on `nlc-3.589.206`. IL analytic fill of known lights (`docs/IL_DESIGN.md` 4.3).
- `CRenderTarget::ssfx_il_collect_lights`: best 8 point / spot lights of `LP_normal` ( OMNIPART pieces by `ssfx_parent`, player torch and HUD lights skipped, shadowed lights x `get_LOD` ), 0.25 s fade per light, hysteresis; uploaded as `ssfx_il_lights[24]`.
- New console: `ssfx_il_lights` ( 0 ~ 2, default 1, live ), `ssfx_il_lights_debug` ( session, 1 analytic only, 2 screen-space only ), `ssfx_il_lights_info` ( logs the slots ).
- **Required game data:** `ssfx_il.ps` ( `.207` known-light fill ).

## nlc-3.589.206 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `65514DB7F3347B2D644122DA9ADE1FCE1CB5AC8F2D97920E97FBE27E9B60408C` (archived with its PDB in `nlc_tools/builds/20261114_212833_65514db7`).
- **Status:** runtime pending. Built on `nlc-3.589.205`. Indirect light rework (`docs/IL_DESIGN.md` 2).
- IL: accumulator snapshot before `render_lights` ( `$user$ssfx_accum_pre` ); second IL output ( `$user$ssfx_il_local*` ) for the additive bounce of point / spot lights and emissive surfaces; MRT draw `RenderScreenTriangle2`.
- New console: `ssfx_il_local` ( 0 ~ 2, default 1 ), `ssfx_il_distance` ( 50 ~ 300, default 150 ). `ssfx_il_combine.z` = `ssfx_il_local`.
- Master switch: `SSFX_INDIRECT_LIGHT` is not defined under `ssfx_effects_off` ( the old 14.5 IL no longer runs ).
- **Required game data:** `ssfx_il.ps`, `ssfx_il_blur.ps`, `ssfx_il.s`, `combine_1.ps`, `combine.s`, `ssfx_upsample.h`; Shaders tab row ( `ui_mm_opt.xml`, `ui_mm_opt_shaders.script`, `ui_mm_opt_main.script`, eng / rus `ui_st_mm.xml` ). Without the new `ssfx_il.s` / `ssfx_il.ps` the IL pass draws into a target the shader does not write.

## nlc-3.589.205 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `49C54E9601AC363C3F69C8E72F888EC5BC5411E2BBC00F515EA6F14BBC326BB5` (archived with its PDB in `nlc_tools/builds/20261114_202756_49c54e96`).
- **Status:** runtime pending. Built on `nlc-3.589.204`. Fog review fixes (`docs/FOG_DESIGN.md` 14) and anomaly haze review fixes 1, 2, 4 (`docs/ANOMALY_HAZE_DESIGN.md` 18).
- Fog: empty `[ssfx_fog_levels]` value no longer crashes ( `r_string` check ); camera ray caches reset on level load; rain map export without the D3D9 half-texel offset, texel size in metres in `ssfx_fog_map.z`; defaults `ssfx_fog_interior_density 0.8`, `ssfx_fog_interior_dim 0.4`.
- Haze: `CCustomZone::OnStateSwitch` updates the haze ( a zone switched off far away loses its haze ); haze profile resolved by name after `ssfx_haze_reload`.
- **Required game data:** `ssfx_fog_atmo.h`, `ssfx_water.ps`, `rspec_default/high/extreme/maximum.ltx`, Shaders tab fog rows ( `ui_mm_opt.xml`, `ui_mm_opt_shaders.script`, `ui_mm_opt_main.script`, eng / rus `ui_st_mm.xml` ).
## nlc-3.589.204 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0F6ACE7DAA32AF861643FC519914EFE1B77F6844FCEF57F4F6E9D71B84923A69` (archived with its PDB in `nlc_tools/builds/20261114_163753_0f6ace7d`).
- **Status:** runtime pending. Built on `nlc-3.589.203`. Anomaly haze phase 2a (`docs/ANOMALY_HAZE_DESIGN.md` 16).
- Zone key `nlc_haze_idle_particles`: while the haze is drawn the zone plays that idle set instead of `idle_particles` (swapped back when the haze is off).
- **Required game data:** `particles/anomaly2/studen_idle_bottom_haze.pg`, `config/misc/zone_buzz.ltx`.

## nlc-3.589.203 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `BCBA92FC19C8AE5CA3743EC4E7AF7881CFE5B18E394C941AD44BE8CAA8E39D6C` (archived with its PDB in `nlc_tools/builds/20261114_161813_bcba92fc`).
- **Status:** runtime pending. Built on `nlc-3.589.202`. Anomaly haze after the first test (`docs/ANOMALY_HAZE_DESIGN.md` 15.1).
- Haze blinking: the zone passes its base idle light range instead of the per-update random one, and the registry smooths light colour and range (~0.15 s).
- Stable draw order (distance to the centre, neighbours within 0.5 m keep last frame's order).
- Profile keys `light_range_k`, `ambient_k`, `sun_k`, `light_k`, `emissive_k`, `blowout_density`, `blowout_light`, `blowout_time`; blowout pulse from `CCustomZone::OnStateSwitch` (`nlc_haze_pulse`).
- **Required game data:** `ssfx_haze.h`, `config/environment/anomaly_haze.ltx`.

## nlc-3.589.202 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1E57A7FAF4BE9D7C16A5814B062F110F102F9A1E361ADAA55012F96F2A9CC35B` (archived with its PDB in `nlc_tools/builds/20261114_154242_1e57a7fa`).
- **Status:** runtime pending. Built on `nlc-3.589.201`. Anomaly haze (`docs/ANOMALY_HAZE_DESIGN.md` 13-14) plus the two queued fixes below.
- **Anomaly haze:** zone registry and profiles in `xr_3da/Environment` (`config/environment/anomaly_haze.ltx`), zone key `nlc_haze` (`CCustomZone`: enabled state, idle / blowout light colour, sun ray, volumetric flag off while hazed), R4 pass `phase_ssfx_haze` (one scissored screen triangle per volume, far to near, after the forward pass by default). Console `ssfx_haze`, `ssfx_haze_density`, `_dist`, `_max`, `_samples`, `_light`, session `_split`, `_order`, `_debug`, `_particles`, commands `ssfx_haze_reload`, `ssfx_haze_info`. `ssfx_fog_split` also splits the haze.
- **Actor shadow with a torch / weapon flashlight:** `CHUDManager::Render_Actor_Shadow` skipped the actor model in every shadow pass while either light was on, so the sun shadow vanished. It now skips the actor only in the shadow map of that light (`R_dsgraph_structure::smap_light`, set around `build_subspace` in `render_lights_shadowed_one`; `CCustomHUD::Render_SMAP(context_id, smap_light)`; `CWeapon::nlc_flashlight_light`).
- **Visible-body puppet collision:** `nlc_set_npc_transform` marks the puppet's character (`nlc_stealth::is_visible_body`) as not colliding with characters, dynamic objects and ragdolls (`CPHCollideValidator`), re-set each call since `CPHSimpleCharacter::Create` resets the class. Its capsule stopped or stuttered the actor's fall when the view turned, and blocked bolts, grenades and corpses.
- **Required game data:** `ssfx_haze.h`, `ssfx_haze.ps`, `ssfx_haze.s`, `config/environment/anomaly_haze.ltx`, `config/misc/zone_buzz.ltx`, `rspec_low.ltx`, `rspec_minimum.ltx` (the queued fixes need none).

## nlc-3.589.201 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F335CBBCD5FF1CF317900872F06C06F9857F3209B4183E82D29AFE5F8B23DCB2` (archived with its PDB in `nlc_tools/builds/20261114_143029_f335cbbc`).
- **Status:** runtime pending. Built on `nlc-3.589.200`. Fog gate mode 2 (`docs/FOG_DESIGN.md` 13).
- `render_rain` also renders the top-down depth map for the fog ( `nlc_fog` ): far 100 m and no `draw_rain` when it is not raining; `nlc_fog_map_export()` -> binders `ssfx_fog_map_xf`, `ssfx_fog_map`.
- Console `ssfx_fog_gate_mode` 0 / 1 / 2 ( default 2 ); `ssfx_fog_info` prints the mode and the map state.
- Glass binds `s_fog_map` ( `$user$smap_rain` ).
- **Required game data:** `ssfx_fog_atmo.h`, `ssfx_water.ps`, `combine.s`, `ssfx_fog_scattering.s`, `effects_water_puddles.s`.
## nlc-3.589.200 (2026-11-14)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `32721620B32725B7DE9F98C9DFDD771D8EA7833B6F484A55E528D88067ACAB67` (archived with its PDB in `nlc_tools/builds/20261114_133855_32721620`).
- **Status:** runtime pending. Built on `nlc-3.589.199`. Fog redesign (`docs/FOG_DESIGN.md` 12).
- `CEnvironment` camera sky openness: 21 static ray tests above the camera ( 3 per frame, all after a level load or a 5 m jump, 0.35 s smoothing ) -> shader `ssfx_fog_gate.y`.
- Per-level height fog base at level load: `[ssfx_fog_levels]` in `config/environment/ssfx_fog_levels.ltx`, else the median AI-node height; log `~ [SSFX fog] level [..] height base ..`.
- Weather key `fog_sky_blend` (default 1, lerped).
- Console: `ssfx_fog_mode`, `ssfx_fog_sky`, `ssfx_fog_gate`, `ssfx_fog_interior`, `ssfx_fog_interior_density`, `ssfx_fog_interior_dim`, `ssfx_fog_hemi_lo/hi` (saved); `ssfx_fog_split`, `ssfx_fog_debug`, `ssfx_fog_base` (session); `ssfx_fog_base_auto`, `ssfx_fog_info`.
- Binders `ssfx_fog_atmo`, `ssfx_fog_gate`, `ssfx_fog_gate2`, `ssfx_fog_sky`, `ssfx_fog_sky2`; glass binds `s_fog_sky0/1`.
- **Required game data:** the fog shaders in `gamedata/shaders/r3` (`ssfx_fog_atmo.h`, `ssfx_fog_params.h`, `screenspace_fog.h`, combine, scattering, water, glass, puddles), `config/environment/ssfx_fog_levels.ltx`, `rspec_low/minimum.ltx`.
## nlc-3.589.199 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D8A6EF317B496F3AEA8808B5AA3BF77027AA5B294AF3C9E4566F7381DE405C2C` (archived with its PDB in `nlc_tools/builds/20261113_124145_d8a6ef31`).
- **Status:** runtime pending. Built on `nlc-3.589.198`. Flytrap review fixes (`docs/ANOMALY_DESIGN.md` 25).
- Hands field-factor rescale once per frame in `player_hud::nlc_follow_field_factor` (also the scripted motion's end time and item model); `CHudItem` rescales only its own item model, end time, marks, sound.
- `CControlJump`: `on_release` resets `m_nlc_jump_k`; `is_on_the_ground` lets a descending slow-motion jump land after its planned time.
- Monster airborne anti-gravity once per frame; zone gravity dt clamp 0.5 s (was 0.1 s).
- `CControlAnimation::freeze` saves the global speed without the time factor (`m_nlc_applied_tk`); capturer lookup only while slowed or logging.
- Haste / dodge above 1 kept inside a Flytrap (`CBaseMonster::nlc_move_speed_k_unslowed`).
- `CWeaponMagazinedWGrenade` fire loop follows `nlc_actor_fire_interval_k`; detector sounds pitch with the actor's item sounds (`H_Root` test).
- **Required game data:** none new for the engine; the same batch deploys `amk_anoms.script` (spawn shares) and the Aver time scripts (`sak`, `sleep_manager`, `sak_dialog`, `sivol_exo`, `kotovod`, `bind_bubble`).
## nlc-3.589.198 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `80C6A6CE60DB229A6F2471698E89226163936E9A38A7AF3F361685A51FA19A60` (archived with its PDB in `nlc_tools/builds/20261113_104151_80c6a6ce`).
- **Status:** runtime pending. Built on `nlc-3.589.197`. Flytrap batch 23 (`docs/ANOMALY_DESIGN.md` 23).
- HUD motion marks run on clip time (real time x the motion's speed factor), so a slowed reload refills the magazine when the clip gets there (also the injury reload factor).
- Field factor follow also rescales the separated hands model (`Model2`).
- The actor's fire rate follows the field factor (`nlc_actor_fire_interval_k`: `CWeaponMagazined`, `CWeaponShotgun`).
- The actor's item sounds without a handling kind (shots, clicks) pitch by sqrt(field factor).
- **Required game data:** `misc/zone_flytrap.ltx` (actor tuning), `sivol_flytrap.script`, `allcore_hide.script`, `vergas_masks.script`, `vergas_flask.script`.
## nlc-3.589.197 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4E221FDFCB5CACC52F2192FCAA9505581F63464F6C6940854E7008738D5FE202` (archived with its PDB in `nlc_tools/builds/20261113_101700_4e221fdf`).
- **Status:** runtime pending. Built on `nlc-3.589.196`. Flytrap batch 22 (`docs/ANOMALY_DESIGN.md` 22).
- Flytrap hits: zone key `flytrap_object_hit_k_exp`; hits on objects inside are x k^exp (`CPhysicsShellHolder::m_nlc_ph_hit_k`).
- Monster jump in a Flytrap: `CControlJump::nlc_launch` launches at k x the velocity and stretches the jump time by 1 / k; the zone applies gravity k^2 g to that monster in the air (`CBaseMonster::m_nlc_jump_k`) instead of braking it. Log `~ [flytrap_jump]`.
- Actor item motions follow a field factor change mid-motion (`CHudItem::nlc_follow_field_factor`: blends, end time, sound pitch).
- `player_hud::script_anim_play` multiplies the scripted hands motion speed by the field factor.
- Mouse look factor `g_nlc_actor_look_k`, Lua `level.nlc_set_look_factor(k)`.
- **Required game data:** `misc/zone_flytrap.ltx` (`flytrap_object_hit_k_exp`, `flytrap_actor_look`, `flytrap_actor_snd_*`), `sivol_flytrap.script`.
## nlc-3.589.196 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F3B443C7F859E72BE8A6773B0CB3EDF5063D6733DA7703624FCCE479C4D875AE` (archived with its PDB in `nlc_tools/builds/20261113_094833_f3b443c7`).
- **Status:** runtime pending. Built on `nlc-3.589.195`. Flytrap batch 21 (`docs/ANOMALY_DESIGN.md` 21).
- Monster clips in a Flytrap: the own speed used to pick and time a movement clip is at most the path speed; `CControlMovement::real_velocity()` falls back to the path speed x `nlc_move_speed_k` (it returned the unslowed path speed when the character body was not enabled, so slowed dogs ran their clips at natural speed).
- Jump glide clip: timed from the motion def's own speed instead of the current blend speed (already slowed by `play()`, which cancelled the time factor).
- Grenades: `nlc_bullet_detonate_radius` default 0.12 m; a burer-held grenade is listed for bullet proximity detonation too.
- Explosions: explosive keys `nlc_blast_body_speed` (m/s at 1 m, 0 = stock), `nlc_blast_body_falloff`, `nlc_blast_body_speed_max` set the push on corpses as a speed (impulse = speed x shell mass / parts^0.75, shielding from one ray); `nlc_blast_live_impulse_k` scales the stock push on living creatures; `nlc_blast_log` writes `~ [blast]` lines.
- **Required game data:** `weapons/w_grenades.ltx` (F1, RGD-5 keys), `misc/zone_flytrap.ltx` (`flytrap_ragdoll_exit_speed` 12).
## nlc-3.589.195 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E8D7E90DA728D03820B6A736ED7BFF3F5592D3C006A65EB14E5A15E2BD9CFD02` (archived with its PDB in `nlc_tools/builds/20261113_092101_e8d7e90d`).
- **Status:** runtime pending. Built on `nlc-3.589.194`. Flytrap batch 20 (`docs/ANOMALY_DESIGN.md` 20).
- Monster clips in a Flytrap: the time factor is applied once, in `CControlAnimation::play` (explicit speeds from the base animation control, and speed -1 clips); `set_animation_speed` takes the Flytrap's share out of the movement factor and loses its separate time-factor branch; `SelectVelocities` no longer multiplies. Log `~ [flytrap_anim]` under the zone's `flytrap_log` (`CBaseMonster::nlc_set_time_k(k, ms, log)`).
- Flytrap objects: own ramp `flytrap_object_ramp` (m, default 1.0; 0 = the monsters' ramp) with geometric interpolation between `flytrap_object_time_rim` and `_core`.
- Grenades: an armed thrown grenade registers a sphere (`nlc_bullet_detonate_radius`, default 0.25 m) with `CBulletManager`; a fire-wound bullet step through it detonates the grenade from `CommitEvents` (`CGrenade::nlc_bullet_detonate`).
- **Required game data:** `misc/zone_flytrap.ltx` (`flytrap_object_ramp`).
## nlc-3.589.194 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8B4B9E2533CFE067EF05678A83F5D32E1724A62D72C990C9AF9880616B218323` (archived with its PDB in `nlc_tools/builds/20261113_084405_8b4b9e25`).
- **Status:** runtime pending. Built on `nlc-3.589.193`. Flytrap batch 19 (`docs/ANOMALY_DESIGN.md` 19).
- Monster movement clips in a Flytrap: clips chosen by velocity (accel chains) are picked by the real speed / `nlc_time_k` and played at `nlc_time_k` after the 0.5 floor (`control_animation_base_update.cpp`). A slowed run stayed a normal-speed walk before.
- Actor in the air inside a Flytrap: gravity becomes f^2 g (the zone adds g x (1 - f^2) upward per frame, once per frame), f = the actor field factor; the jump speed was already x f, so the jump keeps its height and lasts 1 / f longer. `flytrap_actor_air_speed` x f limits the horizontal speed and falling only.
- Object release: `flytrap_ragdoll_exit_speed` (8 m/s) for bodies of several elements, `flytrap_object_exit_spin` (20 rad/s). `flytrap_object_time_rim` / `_core` floor lowered to 0.01.
- **Required game data:** `misc/zone_flytrap.ltx` (object factors per tier).
## nlc-3.589.193 (2026-11-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `3AF703E6E671DD7C36711CB04736DACB966918602613E8C1549B0F6C6E780F4F` (archived with its PDB in `nlc_tools/builds/20261113_081206_3af703e6`).
- **Status:** runtime pending. Built on `nlc-3.589.192`. Flytrap crash fix and slowed time for objects (`docs/ANOMALY_DESIGN.md` 18).
- Crash: `CCustomZone::nlc_flytrap_update` called `CPhysicsShellHolder::hasFixedBones()` on an object without a physics shell (FATAL c0000005, e.g. a creature that died inside before its ragdoll existed); the exit path had the same pattern. The shell is checked first.
- Flytrap objects (items, bolts, grenades, corpses): slowed time instead of the 1.2 m/s cap with no gravity. Factor k by depth (`flytrap_object_time_rim` / `_core`, default 1 - `flytrap_slow_rim` / `_core`); every element's velocity and spin are kept at k x their own, gravity is g x k^2 x `flytrap_object_gravity_k`, a grenade fuse runs at k, hit impulses are x k (`CPhysicsShellHolder::PHHit`, `CCharacterPhysicsSupport::in_Hit`, new `CPhysicsShellHolder::m_nlc_ph_time_k` / `m_nlc_ph_time_zone`). On exit, zone `Disable()` or `net_Destroy` the own velocity comes back (limit `flytrap_object_exit_speed`), gravity is restored and the body is woken. One Flytrap owns a body at a time. Bodies dragged by the actor are left alone. Log lines `caught` / `released` under `flytrap_log`.
- `Disable()` of a Flytrap also removes its bullet stasis entry.
- Removed keys: `flytrap_object_speed`, `flytrap_fuse_k`.
- **Required game data:** `misc/zone_flytrap.ltx`.
## nlc-3.589.192 (2026-11-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E484312F734180C080605E41A3FEC3038D8D8FA78E6B9509E70A18797D6BC23F` (archived with its PDB in `nlc_tools/builds/20261112_223337_e484312f`).
- **Status:** runtime pending. Built on `nlc-3.589.191`. Skeleton / injury batch (`docs/damage_model/DESIGN_recovery_and_body_status.md` 37, `docs/ANOMALY_DESIGN.md` 16.5).
- Bandages: item key `body_wounds_heal_perc` is the wound closing with the skeleton on (falls back to `wounds_heal_perc`, which stays the skeleton-off value). Item key `wounds_heal_all = true` applies the closing to every wound of the body, undivided (medkits). `CActorBodyHealth::UseItem`.
- Auto-target (`CActorBodyHealth::PartDamage`): an item that heals health or fractures ranks the parts by those, bleeding only breaks ties; a bleeding-only item ranks by the real bleeding (it was capped at 1).
- `CActorBodyHealth::AddGreen`: artifact regeneration fills by level (white + green), the lowest parts first, each up to its own max. It ranked by room, so a fractured limb (lower max) was served last.
- `CActorBodyHealth::Damage`: damage a limb at its floor cannot take goes to the torso (`[actor_body_health] limb_overflow_k`, default 1.0), with the torso's one-shot guard. It was lost, so a hit on a dead limb cost nothing.
- `CActorBodyHealth::HealSpread`: a rise of the total health that names no part (food, sleep, satiety regeneration, script `actor.health = +x`) goes to the parts with room first, so the total gains the full value. Every part got the value before and full parts lost it (up to 6 times weaker with one damaged part).
- Anomaly hit profiles: zone key `actor_hit_profile` names a section with part weights (`head`, `body`, `left_arm`, `right_arm`, `left_leg`, `right_leg`) and `mode = split | roll`. `CActorBodyHealth::BeginZoneHit` (called from `CActorCondition::ConditionHit`; the zone is found by the hit's `weaponID`) divides the health loss over the parts and moves the hit bone, and so the wound, to a bone of the main part (calf, forearm, spine1, head). With the skeleton off only the bone moves. Hits made by scripts carry no zone `weaponID` and are not affected.
- Lua: `actor:nlc_last_hit_zone()` returns the profile section of the last hit, "" when it had none.
- **Required game data:** `misc/zone_hit_profiles.ltx` (new), `misc/zones.ltx` (include), `zone_gravi.ltx`, `zone_mincer.ltx`, `zone_mosquitobald.ltx`, `zone_buzz.ltx`, `zone_sakbuzz.ltx`, `zone_zharka_static.ltx`, `zone_witchesgalantine.ltx`, `misc/items.ltx`, `creatures/actor.ltx`, `sivol_actor_crit.script`.

## nlc-3.589.191 (2026-11-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `678E09CCC4EAAA251854DEC66D50C6202AEA4BDD1FAF9CE6F2B47C0ED2D8FED2` (archived with its PDB in `nlc_tools/builds/20261112_134857_678e09cc`).
- **Status:** runtime pending. Built on `nlc-3.589.190`. Anomaly batch 2 (`docs/ANOMALY_DESIGN.md` 16) and the two source fixes pending from the `.190` test (section 14).
- Silence anomaly: zone key `nlc_silence` (`silence_ai_rim`, `silence_ai_core`, `silence_ramp_k`, `silence_log`). An enabled zone registers its sphere every update (`CCustomZone::nlc_silence_register`; removed in `Disable()` and `net_Destroy()`). `IGame_Level::SoundEvent_Register` (xr_3da) multiplies the power of each AI sound event by the share kept at the source and at the listener (per zone the smaller one), after occlusion, so sounds made inside or heard from inside reach stalkers, mutants and the actor's noise meter weaker or not at all. Registry in `xr_area.cpp`, locked, cleared in `IGame_Level::~IGame_Level`. Lua: `level.nlc_silence_zones()`, `level.nlc_silence_muted()`, `level.nlc_silence_pair_k(a, b)`.
- Reload / draw sound: the `HudSound` pitch factor includes `NLC_SPEED_FIELD`, so the sound follows a clip slowed by a Flytrap.
- Jump glide: `CControlJump` multiplies the glide clip's explicit speed by `nlc_time_k`.
- **Required game data:** `zone_silence.ltx` (new), `zones.ltx`, `sivol_silence.script` (new), `sivol_mask_audio.script` (`set_contribution`), `amk_anoms.script`, `ogse_signals_addons_list.script`. Tide fields (`sivol_tide.script`, new) are script only.

## nlc-3.589.190 (2026-11-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `76E89094684D7F1A938DA033AD1BD3308EE7B9EC78E898E6BF67E942A0868B70` (archived with its PDB in `nlc_tools/builds/20261112_131517_76e89094`).
- **Status:** runtime pending. Built on `nlc-3.589.189`. Anomaly batch 1d (`docs/ANOMALY_DESIGN.md` 13), after the `.189` test (boar charge and melee accepted; jumps, the player's jump and the knife / throw clips were not slowed).
- Flytrap, bodies in the air: `CPHSimpleCharacter` uses its own velocity limit only while the character has control, so a jump or a fall ignored the lowered limit. The zone now eases the body velocity itself toward the limit (`CPHMovementControl::SetVelocity`) for a live monster above 1.15 x its limit, and for the actor off the ground above `flytrap_actor_air_speed` x the actor field factor.
- Actor jump: the jump-up velocity is multiplied by the actor field factor (`level.nlc_set_actor_field_speed`).
- HUD motions: `NLC_SPEED_FIELD`, Lua `level.nlc_set_field_speed_factor(name, k)`: every motion of the item in the actor's hands (knife, grenades, bolt, binoculars as well as weapons), on top of the reload / draw factor (`nlc_actor_motion_speed_k`).
- **Required game data:** `zone_flytrap.ltx` (`flytrap_actor_air_speed`), `sivol_flytrap.script` (uses the field factor instead of the reload and draw factors).

## nlc-3.589.189 (2026-11-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F4C9B5AD0BA9F55E0F49BB06C93D5063EC3949C89B10838E262337AC0266EE08` (archived with its PDB in `nlc_tools/builds/20261112_125709_f4c9b5ad`).
- **Status:** runtime pending. Built on `nlc-3.589.188`. Anomaly batch 1c (`docs/ANOMALY_DESIGN.md` 12), after the `.188` test: jumps, the boar charge and the bloodsucker attack on the move were not slowed in a Flytrap.
- Flytrap: a live monster's physical speed limit is lowered every zone update to `flytrap_monster_speed_rim` .. `_core` by depth (`CPHMovementControl::SetVelocityLimit`, only ever lowered: the path movement sets its own limit each step, a jump adds to it once). `CControlAnimation::play` multiplies the natural speed of the global clip by `nlc_time_k`, so the clips of the jump, run attack and attack-on-the-move controls slow down as well.
- ADS speed factor: `NLC_SPEED_ADS`, Lua `level.nlc_set_ads_speed_factor(name, k)`; scales the aim transition and its spring in `CHudItem` (named factors, product clamped 0.3..2 like reload and draw).
- `object_particles_soft_stop` also covers the telekinesis particles of gravity zones (`CBaseGraviZone::StopTeleParticles`). Zone key `object_particles_log`: `~ [zone_particles]` lines for the idle stop and the tele start / stop.
- **Required game data:** `zone_flytrap.ltx` (speed keys), `sivol_flytrap.script` (ADS factor), `zone_breathe.ltx`.

## nlc-3.589.188 (2026-11-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `2F47A272A99A88797B3B68DC02335F6CCE787FA9F612836DDD6E17C71CF9DEBD` (archived with its PDB in `nlc_tools/builds/20261112_123715_2f47a272`).
- **Status:** runtime pending. Built on `nlc-3.589.187`. Anomaly batch 1b (`docs/ANOMALY_DESIGN.md` 11).
- Flytrap: monsters inside play their natural-speed clips that are not the moving ones (attacks, idles, turns) slowed as well: `CBaseMonster::nlc_set_time_k` (renewed by the zone), applied in `CControlAnimationBase::set_animation_speed`. Clips with an explicit speed and clips owned by other controls (jumps, run attack) are not touched.
- Zone key `object_particles_soft_stop`: `StopObjectIdleParticles` stops the particles on an object without destroying them, so the emitted ones live out (`zone_breathe.ltx`).
- **Required game data:** `zone_breathe.ltx`; for the Flytrap screen effect `shaders/r3/nlc_flytrap.h`, `combine_2_naa.ps`, `system.ltx` (`m_nlc_flytrap` in `[shader_params_export]`), `zone_flytrap.ltx`, `sivol_flytrap.script`.

## nlc-3.589.187 (2026-11-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `711E329E652127B797412DBBA68E1E15274320210911044F5CBC2394CED4E55C` (archived with its PDB in `nlc_tools/builds/20261112_114857_711e329e`).
- **Status:** runtime pending. Built on `nlc-3.589.186`. Anomaly batch 1 (`docs/ANOMALY_DESIGN.md`): the Flytrap stasis anomaly and the impact slow envelope.
- Flytrap zone mode (`CCustomZone`, section key `nlc_flytrap`, any zone class; `zone_flytrap.ltx` uses `ZS_MBALD` with `ignore_any`): monsters inside are slowed by depth (`flytrap_slow_rim` / `_core` / `flytrap_ramp_k`, through `nlc_apply_move_slow`); loose physics objects (items, bolts, grenades, ragdolls) lose gravity and ease down to `flytrap_object_speed`; a grenade fuse runs `flytrap_fuse_k` times longer (`CMissile::nlc_fuse_delay`). Live creatures keep their gravity. Log `~ [flytrap]` with `flytrap_log`.
- Bullets (`CBulletManager`): the zones register stasis spheres (`nlc_stasis_set` / `_remove`, re-sent every zone update, cleared with the level; a mutex guards the list because bullets may update in parallel). A bullet inside advances at `flytrap_bullet_speed`, eased over `flytrap_bullet_ramp` metres from the surface on the way in and out; a step from outside stops just inside the surface. `SBullet::speed` is untouched, so hit power, pierce and impulse are the same; no drag and no drop inside. Every bullet inside draws a 0.45 m tracer whatever its cartridge.
- Anomaly detector: zone key `monster_detect_k` multiplies a monster's `Anomaly_Detect_Probability` for that zone (stalkers are not affected); `nlc_learn` makes a zone known and avoided for a monster trapped in it for `flytrap_learn_ms` and for the monsters of its class within `flytrap_learn_radius`; zone key `monster_follow_enemy` lifts the restriction while the monster's enemy stands in the zone (`SAnomalyInfo::follow`).
- Monster slow envelope: `nlc_apply_move_slow(k, ms, hold)`; `hold` is the share of the time at full strength, the rest recovers linearly (default 0.75 as before). `[monster_evasion] impact_slow_hold`; `impact_slow_ms` upper limit 5000.
- Lua `level.nlc_set_actor_field_speed(k)` (0.1..1): actor movement factor, applied after the legs factor (`sivol_flytrap.script`).
- **Required game data:** `zone_flytrap.ltx`, `zones.ltx`, `postprocess.ltx`, `particles/nlc/flytrap_*`, `sivol_flytrap.script`, `ogse_signals_addons_list.script`, `amk_anoms.script`, `game_relations.ltx` (`impact_slow_*`).

## nlc-3.589.186 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `95EED2A5998C44CBC68AFB6DAC56DCC40B1E13BC6FC311080651E74F11CDB6CD` (archived with its PDB in `nlc_tools/builds/20261111_103710_95eed2a5`).
- **Status:** runtime pending. Built on `nlc-3.589.185`. Mutant polish pass, round 10.
- Committed lunge: the "way to the target is clear" test is `CAnomalyDetector::nlc_segment_clear` (the segment sampled every 0.5 m against the volumes of the avoided anomalies) instead of a path line with the restrictions on. A target at the edge of an anomaly is inside its restriction margin: the line to it was refused, so no commit and often no lunge line at all (7 static lunges in the `.185` log, all `shortest: target not accessible (restriction)`).
- **Required game data:** none.

## nlc-3.589.185 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `389E51ADFD26DFDACD88E07A984BD655391CBCE67A4CF3F48B9443713D9B99C0` (archived with its PDB in `nlc_tools/builds/20261111_101908_389e51ad`).
- **Status:** runtime pending. Built on `nlc-3.589.184`. Mutant polish pass, round 9: committed lunges.
- `CAnomalyDetector::nlc_suspend` / `nlc_resume` / `nlc_avoided`, `SAnomalyInfo::held`: the restrictions of the noticed anomalies are lifted and each comes back (in `update_schedule`) once the monster is outside that anomaly (1 m sphere); anomalies noticed meanwhile are held the same way; held entries do not expire and are skipped by `remove_all_restrictions` / `remove_restriction`.
- `CControlRunAttack` (all species): with noticed anomalies in force, the line to the target clear of them and a roll of `lunge_anomaly_commit` (`[monster_evasion]`, per monster section too), the lunge suspends them for its line past the target and resumes on release. Log `committed lunge: N noticed anomalies ignored past the target (the full line was ...)`, `anomaly [x] avoided again`.
- Bloodsucker pounce: the same roll suspends them for the jump (the jump itself only tests its target point); resumed after landing.
- `.184` result: 125 of 126 boar lunges took the full line (the slope fix).
- **Required game data:** `game_relations.ltx` (`lunge_anomaly_commit = 1.0`), `m_bloodsucker.ltx` (0.5).

## nlc-3.589.184 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8BA63472BC6E209B0559EB58014DE77A129CCB9F28514A3607EE4187741FDCCF` (archived with its PDB in `nlc_tools/builds/20261111_095809_8ba63472`).
- **Status:** runtime pending. Built on `nlc-3.589.183`. Mutant polish pass, round 8.
- Lunge line (`CControlRunAttack`, all species): the line is flat and its end height follows the slope to the enemy (along the 3D direction the end lay 2-3 m under or over the ground on a slope: a hypothesis for the `restriction` / `no straight line` refusals); a refused line is shortened in 1.5 m steps down to the enemy's distance + 1 m, then to the enemy, then half (it jumped from 12 m straight to 3-5 m: the run was much shorter than the clip). Log: `lunge line X m (full)`, `lunge line X m of Y m (try N) ...`, `every lunge line refused ...`.
- `.183` result: `detail path not built` was down to one retry line in the session (the dropped background build works).
- **Required game data:** none.

## nlc-3.589.183 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `9281B662A8E30FEC251375F362BB43755925E920DD60652AD6822640D148178D` (archived with its PDB in `nlc_tools/builds/20261111_094442_9281b662`).
- **Status:** runtime pending. Built on `nlc-3.589.182`. Mutant polish pass, round 7 (after the `.182` test log).
- `CControlPathBuilder::build_special` (lunge line, all species; also every other caller of `build_path_line`): a pending background path build (`wait_for_distributed_computation`) is dropped before the line is built at once. `update_path()` returned without building while one was pending: the `.182` log named `detail path not built` for 6 of 8 refused lunge lines, on flat ground, for boars and bloodsuckers (the lunge clip then played in place). Hypothesis until tested.
- Bloodsucker: a charge dodge step starts only while the attack run state has asked for the override point within 200 ms (stalled steps logged a valid path ending 7-39 m from the step point: another movement owned the path).
- **Required game data:** none.

## nlc-3.589.182 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `829EB2BFEEF06FA1490F026698C7C719E496230217F638DD8BFE14DDF26A1D45` (archived with its PDB in `nlc_tools/builds/20261111_092403_829eb2bf`).
- **Status:** runtime pending. Built on `nlc-3.589.181`. Mutant polish pass, round 6 (after the `.181` test log).
- All monsters: `[monster_evasion]` `monster_wound_floor`: a wound hit from another monster counts at this share at least (the hit power is scaled by floor / wound_immunity before the immunity applies). Player and stalker hits are untouched.
- Lunge diagnostics (all species): `CControlPathBuilder::m_nlc_special_fail` names why `build_special` refused a line (restriction, no straight line on the ai-map, end node not accessible, detail path not built); logged with the heading error, speed and height difference.
- Bloodsucker: the stall check of `.181` only for charge steps and not before 300 ms (it cut every melee step); a stalled step logs its path state; a standing player gets the lunge without the 300 ms tell (`lunge_still_speed`); orbit: no "opening" exit in the first second, 3 m of slack on the ring's outer edge.
- **Required game data:** `game_relations.ltx` (`monster_wound_floor = 0.3`).

## nlc-3.589.181 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D080FD4CF6185F94D20768AC710BDD399B571BA4BD663373C772C3B76017B4CE` (archived with its PDB in `nlc_tools/builds/20261111_084801_d080fd4c`).
- **Status:** runtime pending. Built on `nlc-3.589.180`. Mutant polish pass, round 5 (after the `.180` test log).
- Attack run state (all species): `CBaseMonster::nlc_run_override_exact` (virtual): an override point that is a short manoeuvre is pathed to exactly (no cover point in its place, rebuild 100 ms, 0.3 m to the end). Only the bloodsucker returns true (dodge step, oblique leg).
- Bloodsucker dodge: a charge step that stands or runs straight on by half its time is cut and its charge refunded (`dodge end (stalled: ...)`); `melee_dodge_charge_range`: charge steps against the player start farther out; `lunge_still_speed`: a standing player inside the lunge band with the lunge ready gets no charge step (the lunge follows).
- Bloodsucker watched approach (player only): `watched_oblique_angle` / `_close_k` / `_leg_ms`: oblique legs instead of straight in; `watched_orbit_ms` / `_dist` / `_cd`: circles cloaked at 12-16 m until a reload or a slow gun's cycle. The flank sweep freeze no longer reacts to a stalker beyond its cloak sight limit.
- **Required game data:** `m_bloodsucker.ltx` (also `pounce_perch_max_h` 2.8, normal `tac_feint_chance` 0.35).

## nlc-3.589.180 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1FAEBAAFA57C71625FC2FA817B5BBC2FD5EDA36EA534FDCFBF7267A56C5192BA` (archived with its PDB in `nlc_tools/builds/20261111_051401_1faebaaf`).
- **Status:** runtime pending. Built on `nlc-3.589.179`. Mutant polish pass, round 4 (after the `.179` test log).
- Bloodsucker against a stalker: `CBaseMonster::nlc_watch_limit` (virtual): a stalker beyond its sight limit for the cloak (`npc_see_cloaked` / `npc_see_xray`) no longer counts as watching it (its body direction ended every flank arc); `npc_flank_min_dist` / `npc_flank_angle`: the arc goes on to 4 m and to 160 degrees off its view; `npc_strike_cloaked`: no strike tell, no close-range or x-ray reveal, the lunge or the first swing reveals it; 5 m of hysteresis on the outer flank bound.
- Lunge (`CControlRunAttack`, all species): a refused path line is retried up to the enemy, then at half of that; every failure branch is logged (`[run_attack]`, with `evade_debug_log`).
- **Required game data:** `m_bloodsucker.ltx`, `game_relations.ltx` (`cloak_track_speed = 0`); script of the same pass: `sivol_controller_psy.script`.

## nlc-3.589.179 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8EFA3FA21B2FA24084003E523F382F26A3E0B04D6181F758A4E963A7A541BA83` (archived with its PDB in `nlc_tools/builds/20261111_043659_8efa3fa2`).
- **Status:** runtime pending. Built on `nlc-3.589.178`. Mutant polish pass, round 3 (after the `.178` test log).
- Bloodsucker fixes: a retreat goes on when the target changes (it ended every 1-4 s in a group); one scar per retreat (re-entries scarred again); the retreat threshold follows the ceiling and `scar_floor` stops retreats and group breaks; grudge (`npc_grudge_ms`: a stalker that hit it stays pinned in memory outside the tactics and the siege).
- Siege, all species: `elev_other_dist`: a remembered enemy on the ground within it suspends the siege like a third-party hit, and the unreachable enemy keeps the lower target weight meanwhile.
- Stalkers: `[nlc_npc_mutant_aim]` `blind_burst_ms` / `blind_pause_ms`: at a cloaked bloodsucker they cannot make out they fire short bursts with pauses (`can_fire_to_enemy` gate code -5).
- **Required game data:** `m_bloodsucker.ltx`, `game_relations.ltx`; scripts of the same pass: `sivol_controller_psy.script`, `xr_conditions.script`, `sivol_rout.script`.

## nlc-3.589.178 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1B1037A5814E3FD7D9B0C2A684B3321E8EEC757CDF0A14762C77448BF1DD6A5C` (archived with its PDB in `nlc_tools/builds/20261111_035024_1b1037a5`).
- **Status:** runtime pending. Built on `nlc-3.589.177`. Mutant polish pass, round 2 (after the `.177` test logs).
- Burer: the puppet gun also fires while the burer saw the target within `nlc_puppet_seen_ms` (it held a loaded gun 8 s without a shot from its peek moves; the gate is logged now); a player shot that hits it or its shield adds `nlc_threat_shot` to the threat meter.
- Bloodsucker: stalkers do not see it cloaked beyond `npc_see_cloaked` / in x-ray beyond `npc_see_xray` (`CVisualMemoryManager::visible`; the cloak never hid it from them); group latch `grp_latch_ms`; scars (`scar_heal_k`: a retreat heals back only that share of the loss, cumulative; regeneration stops at the ceiling, the retreat ends relative to it, and no retreat once the ceiling is at the threshold); damage taken while cloaked / in x-ray by shooter (`cloak_damage_k_actor`, `xray_damage_k_actor`, `cloak_damage_k_npc`, `xray_damage_k_npc`; stock 0.5); the "cornered fights" rule (no retreat inside `tac_recover_min_dist`) only against the solo player.
- All monsters: `nlc_npc_aim_cone` (degrees of extra stalker dispersion inside `nlc_npc_threat_dist`; set for controllers).
- **Required game data:** `m_burer.ltx`, `m_bloodsucker.ltx`, `m_controller.ltx`, `scripts/binders/bind_monster.script` (bloodsucker aura per variant: `aura_range`, `aura_chance`, `aura_interval`).

## nlc-3.589.177 (2026-11-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `3F16D13B0F3A272161ABAD07521AE0906FBE7E8B8ADDA3FADCA63D2555D3ABCD` (archived with its PDB in `nlc_tools/builds/20261111_020627_3f16d13b`).
- **Status:** runtime pending. Built on `nlc-3.589.176`. Mutant polish pass (burer, bloodsucker, siege; the controller part is script only).
- Burer: tug (`nlc_tug*`): threat meter full while neither the shield nor the wrench is available: a small aim jerk, a stamina hit, and the gun drops by the weight rule (`CBurer::nlc_drop_actor_weapon`, shared with the stamina attack). `nlc_gaze_drain_start` replaces the fixed 0.5 start of the gaze stamina drain.
- Bloodsucker (new `bloodsucker_polish.cpp`): dodge charges (`melee_dodge_budget`), step side from the crosshair, shot-timed bursts, pass behind, double-back, dodge against aiming stalkers; back-off lunge (`backoff_lunge_*`, `CControlRunAttack::nlc_force`); flank charge glance tolerance, sweep freeze and tracked reversal (`charge_flank_glance_ms`, `_sweep_s`, `_tracked_n`); noise masking (`noise_mask_*`); group tactics (`grp_*`: target weights, shield approach, timed break); flank charge, zigzag and a back-hit bonus against stalkers (`npc_flank`, `npc_backhit_k`).
- All monsters: `CBaseMonster::nlc_enemy_danger_k` (per-enemy factor in `CMonsterEnemyMemory::update`); siege third party (`elev_third_ms`): hit by someone other than the besieged enemy, the siege is suspended and the shooter is preferred. Zigzag gate 3 accepts an NPC aim cone (only with `zz_vs_npc`).
- Stalkers: `[nlc_npc_mutant_aim]` `cloak_blind_dist` / `cloak_track_speed`: a cloaked bloodsucker beyond that distance is aimed at where it was last made out.
- **Required game data:** `m_burer.ltx`, `m_bloodsucker.ltx`, `game_relations.ltx`, `m_controller.ltx`, `scripts/binders/bind_monster.script` (every key defaults to the old behaviour without them).

## nlc-3.589.175 (2026-11-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4BB2D7232535C1D12BD389A362B1234807BF9CD04C002FF8D26DA388DB059FB7` (archived with its PDB in `nlc_tools/builds/20261102_235737_4bb2d723`).
- **Status:** runtime pending. Built on `nlc-3.589.174`.
- Dead default restriction fix: `CSpaceRestrictionHolder::register_restrictor` joined a default restrictor's name to the level's default list before finding its border empty, then deleted the restriction and left the name there. That name never initialized, so no list holding it did: `accessible()` returned true and `add_border` did nothing for those NPCs, turning off their anomaly avoidance (seen on the Marsh via `mar_ecolog_apparat_restr_02`). The border is now checked first.
- **Required game data:** none.

## nlc-3.589.174 (2026-11-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E563BE2EAE5109F001143B835F94F1C353A33CBE9F23AE218ED823EB334CC4E8` (archived with its PDB in `nlc_tools/builds/20261102_232903_e563be2e`).
- **Status:** runtime pending. Built on `nlc-3.589.173`.
- Anomaly keep-out margin: a space restriction on a `CCustomZone` closes level vertices this much past the zone's shape, and its sphere check widens by the same amount, so NPCs routed along the edge are not caught and pulled in. Section key `restrict_margin`, default 1.5 m. Other restrictors are unchanged.
- **Required game data:** none.

## nlc-3.589.173 (2026-11-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1C4F98BD975640100F61679971B501259645B3E5902F77E9657A3B62119D0F13` (archived with its PDB in `nlc_tools/builds/20261102_015405_1c4f98bd`).
- **Status:** runtime pending. Built on `nlc-3.589.172`.
- Player dialogue options now use `script_text` (`UITalkWnd::UpdateQuestions` calls `GetPhraseText`); no other dialogue in the game had `script_text`.
- New feature `corpses_collision_actor_only` (`external.ltx`, needs `corpses_collision = true`): a contact between a corpse and a living non-actor entity is dropped in `OnCharacterContactInDeath`. The player and other bodies still collide.
- **Required game data:** `config/external.ltx`, `config/gameplay/dialogs_part_claim.xml`, `scripts/sivol/sivol_part_claim.script`, `config/text/*/string_table_he_part_claim.xml`.

## nlc-3.589.172 (2026-11-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `474B3EEFAAAAAF86A6CCC38C09BB27FD1ED6B4ECDFC49A3E951DEBBF42B06E9B` (archived with its PDB in `nlc_tools/builds/20261101_193146_474b3eef`).
- **Status:** runtime pending. Built on `nlc-3.589.171`.
- Limp exit: the limp starts below `[nlc_limp] health` (default 0.4) and now ends at or above `[nlc_limp] exit` (default 0.55; it was health + 0.05). Lua `level.nlc_limp_health(enter, exit)` changes both at run time.
- **Required game data:** `scripts/ai_additions/rx_bandage.script`, `config/misc/rx_bandage.ltx` (NPC bandage heal and regen), `scripts/sivol/sivol_tactics.script` (`set_limp_health`, `give_bandage`); the scripts call `level.nlc_limp_health` through `pcall`.

## nlc-3.589.171 (2026-11-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CADBEEFBB2C37C4D11282433390478D0AC4D016BC00E50A07119B2B14E0E8E33` (archived with its PDB in `nlc_tools/builds/20261101_191102_cadbeefb`).
- **Status:** runtime pending. Built on `nlc-3.589.170`.
- Limp pace: a stalker whose legs use the damaged clip set (`legs_state() == 2`) moves and steps slower. In `play_legs()` the movement speed and the playback speed of the legs clip (`CBlend::speed`) are scaled together, so the feet do not slide and the step sounds follow (`CStepManager::get_blend_time` divides by the blend speed). Share of the normal pace: `[nlc_limp] speed_run` (default 0.7) and `speed_walk` (default 0.85), Lua `level.nlc_limp_speed(run, walk)` at run time.
- **Required game data:** `scripts/sivol/sivol_tactics.script` (`set_limp_speed`, `limp_speed`); it calls `level.nlc_limp_speed` through `pcall`.

## nlc-3.589.170 (2026-11-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `DB30C0DA9787EBE4445CC266B353C9E6E5D3CEC6FA3E7B8FD3C86E4CE8DD0F0E` (archived with its PDB in `nlc_tools/builds/20261101_184312_db30c0da`).
- **Status:** runtime pending. Built on `nlc-3.589.169`.
- Wounded stalkers' upper body: the idle, walk and run torso poses take the damaged torso clips (`dmg_norm_torso_<slot>_*`, torso bone part) while the stalker limps, so the legs keep walking (a script animation would freeze them). Calm (free mental state or weapon strapped): `idle_1`, `walk_1`, `run_1`. Alert (weapon up, not firing): `aim_0` idle, `aim_2` walk, `aim_3` run (none in the damaged set, so the normal one stays), and in the panic run `run_0` as the substitute. Aim, fire, reload, draw, holster and strap clips are never replaced. Every access is bounds- and validity-checked and falls back to the normal clip.
- Mask Lua `level.nlc_limp_mode(mask)` / `level.nlc_limp_mode_get()`: 1 legs, 2 torso calm, 4 torso alert, 8 torso panic run; defaults from `[nlc_limp]` keys `legs`, `torso_calm`, `torso_alert`, `torso_panic` (all on when absent). `[nlc_limp] health` as before. The limp flag with its hysteresis is now one function (`CStalkerAnimationManager::nlc_limp`) shared by legs and torso.
- **Required game data:** `scripts/sivol/sivol_tactics.script` (`set_limp`, sidearm), `sivol_melee.script`, `xrs/xrs_battle_ai.script`, `config/misc/he_faction_character.ltx`. The scripts call `level.nlc_limp_mode` through `pcall`, so they also run on the previous exe.

## nlc-3.589.169 (2026-11-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0094F71FDFF7B85FB3D57474AD56F02C7051A8C057F7130CF1A527B5FF441F2D` (archived with its PDB in `nlc_tools/builds/20261101_162358_0094f71f`).
- **Status:** runtime pending. Built on `nlc-3.589.168`.
- Stalker footstep volume factor: Lua `npc:nlc_step_k()` / `npc:nlc_step_k(k)` (`CAI_Stalker::step_volume_k`, clamped 0..2, not saved). A sneaking NPC sets it low so other NPCs do not hear it.
- Per-object monster ability factors: Lua `npc:nlc_ability_k(name, k)` (sets the ability to its first-seen config value times k, so calls never compound) and `npc:nlc_ability_get(name)`. Burer `tele_cooldown`, `repulse_cooldown`, `grenade_held`, `shield_time`; controller `tube_damage`, `tube_delay`; poltergeist `detect_far`, `detect_speed`; bloodsucker `vampire_delay`, `vampire_wound`, `vis_full`, `vis_partial`. An unknown name is logged and returns false (-1 for the getter).
- Wounded gait: below `[nlc_limp] health` (default 0.4, 0 = off, hysteresis 0.05) a standing stalker's legs use the damaged clip set (`dmg_norm_`); the torso keeps the normal set; a visual without the damaged set keeps the normal one.
- `Entity.cpp` includes `ActorCondition.h` (the uncommitted god-mode change there did not compile without it).
- **Required game data:** `scripts/sivol/sivol_melee.script`, `sivol_tactics.script`, `sivol_rout.script`, `xrs/xrs_battle_ai.script` (they call `nlc_step_k` through `pcall`, so they also run on the previous exe).

## nlc-3.589.168 (2026-10-31)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `858A484A80569954093B39A52382E082EC0A90C3E0AB3A9650459A78A42CBB2B` (archived with its PDB in `nlc_tools/builds/20261031_144745_858a484a`).
- **Status:** runtime pending. Built on `nlc-3.589.167`.
- Trade window: Ctrl+wheel during an ammo drag picks the amount, by ten with Shift. Whole boxes move, one box splits into a new box of the same owner (`CUITradeWnd::MoveAmount`).
- Trade list contents now survive a list rebuild, by item id. Before, any inventory change during a deal returned them to the bags.
- Ammo in a deal is priced from `CWeaponAmmo::ExactCost` and summed before rounding: selling rounds down, buying up (`CTrade::GetItemPriceExact`, used by `GetItemPrice` too). A full box costs about 1 base unit less than before.
- **Required game data:** `config/external.ltx`, `scripts/engine_callbacks.script`, `scripts/sivol/sivol_trade_ammo.script` (`can_split`: a generic seller's lot ammo can't be split).

## nlc-3.589.167 (2026-10-31)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1599D035E2813A9B43416863B043A7EAFC5223F5ABA4552CEEA188561D847F5B` (archived with its PDB in `nlc_tools/builds/20261031_143413_1599d035`).
- **Status:** runtime pending. Built on `nlc-3.589.166`.
- Turned bag items rotate the other way (clockwise), addons included. Vertical slot lists are unchanged.
- Review fixes: `g_inv_rotate 0` keeps saved rotation; a list wider than the stored column count keeps the layout (4:3); a respawned weapon's cell also goes to its section's home, because pending transfers aren't saved; out-of-range cells in a stored layout are ignored.
- **Required game data:** `scripts/alpet/nlc_container.script` (no-backpack drop marks expire after 2 s).

## nlc-3.589.166 (2026-10-31)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AA49798AB10946909E465C37D0331191840055E0FF86BBD2038BCE60E02AB79D` (archived with its PDB in `nlc_tools/builds/20261031_140108_aa49798a`).
- **Status:** runtime pending. Built on `nlc-3.589.165`, whose tests passed except row 20, which is with the testers.
- The Sort buttons in the corpse and box window keep the other list's scroll.
- Optional `<icon>` child of `<sort_button>` and `<sort_button_other>`: a child window of the button, so it hides with it. Coordinates are relative to the button.
- **Required game data:** `inventory_new*.xml`, `carbody_new*.xml`, `trade*.xml`.

## nlc-3.589.165 (2026-10-31)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `38BF59C39509C3B8384EA34CD26AF68A91A6B9583862797C1D8CD899FEC4A422` (archived with its PDB in `nlc_tools/builds/20261031_132645_38bf59c3`).
- **Status:** runtime pending. Built on `nlc-3.589.164`, whose tests passed except the scope bug below.
- Scope swap lost the old scope when the weapon was in a slot: the old scope spawned first and took the slot reservation `ScopeRespawn` makes for the weapon, ending up in neither the slot nor the ruck list. The weapon now spawns first, as in `Detach`.
- Inventory boxes keep their own arrangement and rotation: one `inventory_layout_<box id>` string per arranged box, cvar `g_inv_manual_box`, `<sort_button_other>` node. A box nobody arranged is not stored and stays sorted. Corpses stay sorted.
- **Required game data:** `carbody_new*.xml`, `inventory_new_16.xml`, `trade_16.xml`, `ui_mm_opt.xml`, `ui_st_mm.xml` (rus, eng), `ui_mm_opt_gameplay.script`, `ui_mm_opt_main.script`.

## nlc-3.589.164 (2026-10-31)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `27AB0F3C5EA417340B5D6139695025B23CD96823FABEEC762DD61BB45952C598` (archived with its PDB in `nlc_tools/builds/20261031_125625_27ab0f3c`).
- **Status:** runtime pending. `docs/INVENTORY_LAYOUT_DESIGN.md` is the record.
- Manual bag arrangement (`ui/UIInventoryLayout`): one shared layout saved as the `inventory_layout` string in `g_ScriptVars`, no save format change. Cvars `g_inv_manual_inventory`, `g_inv_manual_trade`, `g_inv_manual_carbody`. Optional `<sort_button>` XML node in the three windows.
- Dragging in a manual bag: footprint preview, swap with one item, refuse several (Shift pushes), wheel scrolls during a drag.
- Per-item rotation with RMB during a drag, `g_inv_rotate`.
- Section buttons report through `level.set_inventory_view(mode)`; they show a compact read-only list. `level.inventory_layout_dump()` logs the layout.
- Scope swap in one respawn: `CWeaponMagazined::CanSwapScope` / `SwapScope`, weapon menu rows, scope menu row, drag onto a weapon in a slot.
- Item menu order, separators and icons from `[inventory_item_menu]`.
- Corpses and boxes open without a backpack (`ActorInput.cpp`); Take All is hidden then. Trade still needs a backpack.
- `CUIDragDropListEx::Compact` no longer loses every item.
- **Required game data:** `textures/ui/ui_inv_layout.dds`, `config/misc/inventory_layout.ltx`, `config/system.ltx`, the `sort_button` nodes in `inventory_new*.xml`, `carbody_new*.xml`, `trade*.xml`, options menu rows and strings, `scripts/vergas/inv_buttons_use.script`, `vergas_lib.script`, `alpet/nlc_container.script`, `kotovod/on_body_item_drop.script`.

## nlc-3.589.163 (2026-10-30)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `88E5DC7088EF37DABAB2F50C5C1FAE75788DCD5020BE5750CCD7C1C0E75EBFB8` (archived with its PDB in `nlc_tools/builds/20261030_162011_88e5dc70`).
- **Status:** runtime pending. Built on top of `nlc-3.589.162`; `docs/PDA_UPGRADE_DESIGN.md` 12.8 is the record.
- `CUIMapWnd::Update` re-applies the "centre on me" toolbar button from `nlc_map_spot_type_hidden("actor_location")` while the map is open (it was set only in `Show`).
- **Required game data:** `scripts/he_pda_3d.script`, `he_pda_model.script`, `he_pda_layers.script`, `he_pda_cracker.script`, `he_camp_map.script`, `scripts/ui/ui_pda_notes.script`.
- Same caveat as `nlc-3.589.162`: the exe still contains the other session's uncommitted psy hand-shake edits if they remain in the working tree.

## nlc-3.589.162 (2026-10-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0E331415885F53CDF1862198ECEE15BD1DD2056B63BC20F0B363F1DE1299F33B` (archived with its PDB in `nlc_tools/builds/20261027_205223_0e331415`).
- **Status:** runtime pending. Built on top of `nlc-3.589.161`; `docs/PDA_UPGRADE_DESIGN.md` is the design record.
- **Also in this exe:** the uncommitted low-psy hand-shake tremor edits that another session had in the working tree at build time (`Actor.h`, `HudItem.h/.cpp`, `player_hud.cpp`; `CWeaponBobbing::NlcPsyShake`, `level.nlc_set_psy_hand_shake_speed`). They are not part of this entry and were not reviewed here.
- **Required game data:** `scripts/he_pda_layers.script`, `he_pda_signal.script`, `he_camp_map.script`, `he_pda_cracker.script`, `he_pda_reminders.script`, `he_pda_stash_log.script`, `scripts/ui/ui_pda_addons.script` (`on_tab`), `scripts/ui/ui_pda_notes.script`, `config/ui/map_spots.xml`, `config/ui/ui_pda_layers.xml`, `config/ui/ui_pda_notes.xml`, `scripts/ogse/ogse_signals_addons_list.script`. Scripts call the new functions only when they exist, so an older engine only loses the position-marker gating.
- PDA map spot types can be hidden at runtime: `level.nlc_map_hide_spot_type(type, hidden)` and `level.nlc_map_spot_type_hidden(type)` (`CMapLocation::UpdateLevelMap` / `UpdateMiniMap` skip hidden types; the pseudo type `"@user"` hides every player-made marker whatever its icon type). The set is runtime only and is cleared when the map manager is created.
- While `actor_location` is hidden the PDA map no longer reveals the player: the first open centres on the current level map instead of the player and the toolbar "centre on me" button is hidden and ignored (`CUIMapWnd::Show`, `OnToolActorClicked`).
- The PDA window reports the active tab to `ui_pda_addons.on_tab(tab)` (`EPdaTabs` index, `-1` when the PDA closes): `CUIPdaWnd::NotifyTabChanged` from `Show`, `Hide` and `SetActiveSubdialog`.

## nlc-3.589.161 (2026-10-27)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C9E9637917C74D308B80D07D76F55F78A8E7E697B5C33C15A3542935E7A5A0E6` (archived with its PDB in `nlc_tools/builds/20261027_191810_c9e96379`).
- **Status:** runtime pending. Built on top of `nlc-3.589.160` (commit `5a5d5134`, player_hud script animation crash fix).
- **Required game data:** `scripts/sivol/sivol_psy_vision.script` (calls the new functions only when they exist, so older engines stay safe).
- Psy hearing: `level.nlc_set_listener_psy(gain, hf, wet, warble, warble_hz, fade_sec)` and `level.nlc_set_listener_psy_exempt(parts)`. A second listener stage after the gas-mask filter, with its own exempt list: gain and kept highs on the direct, room and echo paths, a send into a new chorus slot on a third auxiliary send (the context now asks for 3 sends; without a third the chorus is skipped and logged), and a pitch warble on every non-exempt source. Reset on level unload; `snd_audio_report` prints it. The exempt-list parser is shared with the listener filter.
- Psy hand shake: `level.nlc_set_psy_hand_shake(k)` (`CActor::NlcPsyHandShake`, 0..2). The controller aura's HUD hand shake (`CWeaponBobbing`, `PsyAuraAffect`) now also runs for a script-set share; with both, the larger one wins.

## nlc-3.589.160 (2026-10-26)

- player_hud: no script animation part (`script_anim_part == u8(-1)`) returns early (crash fix, commit `5a5d5134`). The exe of this build is not archived in `nlc_tools/builds`.

## nlc-3.589.159 (2026-10-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E49E4B49918CE98E565743980F53A06CCA6172D9C07E9EBCE8E70496E5A67399` (archived with its PDB in `nlc_tools/builds/20261026_135318_e49e4b49`).
- **Status:** runtime pending. `docs/NVD_DESIGN.md` 17.4-17.5.
- **Required game data:** `scripts/params/nvd_params.script` (reads the 4th value; older scripts ignore it).
- Lua `nlc_stealth_actor_light()` returns a 4th value: the brightest unblocked hanging lamp at the actor (`nlc_stealth::actor_lamp_light()`, max colour x (1 - d / range)^2, spot cone, static ray test, cached `lamp_period_ms`). The engine luminosity (`CROS_impl`) only collects the baked `build.lights` hemi lights, never dynamic lamps. The stealth lamp part now calls the same function (behaviour unchanged).
- X-18 snork patrol crash: `CAnomalyDetector` ignores an anomaly whose avoidance would leave every vertex of the monster's patrol path inaccessible (`patrol_survives`); `CPatrolPathManager::select_point` falls back to the nearest accessible vertex when the next one became inaccessible, and a path with no accessible vertex now logs a `[patrol]` diagnostic and suspends the patrol instead of the fatal `R_ASSERT2` (`x18_snork_walk_1`). `space_restriction_shape.cpp` adjusted alongside.

## nlc-3.589.158 (2026-10-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7EE84CC90C4E5CAB86933AA2661C0051BB921D48B91B82998A0830EFCB2FAEFD` (archived with its PDB in `nlc_tools/builds/20261026_015239_7ee84cc9`).
- **Status:** runtime pending. `docs/NVD_DESIGN.md` 13.
- **Required game data:** `scripts/params/nvd_params.script`, `scripts/kotovod/nlc_torch.script`, `scripts/binders/bind_stalker.script`, `scripts/sak/sak.script`, `scripts/sivol/sivol_actor_crit.script`, `config/misc/items.ltx` (NVD presets), `config/text/eng|rus/string_table_enc_equipment.xml`.
- Head devices from sprint: weapons, knives and missiles accept kTORCH / kTORCH_MODE / kNIGHT_VISION in `eSprintStart` / `eSprintEnd` as well as `eIdle` (`CHudItem::NlcDeviceSwitchReady`).
- Night vision on held items: kNIGHT_VISION looks for the device in `NIGHT_VISION_SLOT` (slot 11, falls back to the torch slot), and the device motion's contact point fires `on_before_switch_nv` directly when no torch is in `TORCH_SLOT` (`nlc_night_vision_item`, `nlc_night_vision_contact` in `Torch.cpp`). The script still gates each press with `can_switch_nv`.
- Lua `nlc_stealth_actor_light()`: ROS luminocity at the actor, sky term, sky visibility (NVD automatic brightness).

## nlc-3.589.157 (2026-10-26)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7B4278DA52E677D5F7160C9998EE07CE1C5C50B59F91F91083EEFCB9E6EF167F` (archived with its PDB in `nlc_tools/builds/20261025_211930_7b4278da`).
- **Status:** runtime pending. `docs/YURIK_QUEST_DESIGN.md` 8a.
- **Required game data:** `scripts/sivol/sivol_gar_hostage.script` (registered in `scripts/ogse/ogse_signals_addons_list.script`), `config/gameplay/info_portions_nlc30.xml` (`gar_dm_bandits_hostile`).
- Quest relation exemption: `CAI_Stalker::m_nlc_relation_exempt` (not saved), script `npc:nlc_relation_exempt()` / `npc:nlc_relation_exempt(bool)`. In `RELATION_REGISTRY::Action` an actor ATTACK on an exempt stalker changes no reputation or goodwill, and a KILL zeroes reputation, squad and community goodwill (rank points kept).
## nlc-3.589.156 (2026-10-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F0E04E4C5E6EF25BAC468A44CA71EFE4E0FE9FF92AAA57C6378F8F207B188AD1` (archived with its PDB in `nlc_tools/builds/20261025_173751_f0e04e4c`).
- **Status:** runtime pending. `docs/damage_model/DESIGN_npc_accuracy_and_leg_hits.md` 10i.
- **Required game data:** `config/creatures/damages.ltx` (`[nlc_actor_bullet_bones]`).
- Actor bullet hits by bone: `[nlc_actor_bullet_bones]` `bone = pool_scale, wound_scale`. `pool_scale` replaces the arm / leg part scale with body-part health off (also in the god-mode dry hit); `wound_scale` sets the bullet wound's bleeding in every mode. Mutant hits keep `[actor_damage]`.

## nlc-3.589.155 (2026-10-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `2A9FEF8CA1490C5913D547887C3ACF73C2E84618107FBF294F96D878D560E5D1` (archived with its PDB in `nlc_tools/builds/20261025_163921_2a9fef8c`).
- **Status:** runtime pending. `docs/damage_model/DESIGN_npc_accuracy_and_leg_hits.md` 10g.
- **Required game data:** `config/creatures/damages.ltx` (`bullet_arm_pool_scale`, `bullet_leg_pool_scale`), `config/creatures/m_stalker_zombied.ltx` (`nlc_aim_chest`), `scripts/sivol/sivol_actor_crit.script`, `scripts/sivol/sivol_hit_log.script`, `scripts/xrs/xrs_battle_ai.script`.
- Single health pool (body-part health off): bullet hits on arm / leg bones (clavicles excluded) cost `bullet_arm_pool_scale` / `bullet_leg_pool_scale` of the health loss, also in the god-mode dry hit and sim. `nlc_last_hit_injury` keeps the unscaled loss for the injury system. Body-part health on, mutant hits and bleeding unchanged.
- Stalker key `nlc_aim_chest`: in the engine combat sight, aim at a living actor's / stalker's `bip01_spine1` from the eye instead of centre-to-centre (which fired ~0.7 m high, onto the head).

## nlc-3.589.154 (2026-10-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `056FEFA02580CE379B0D5CD49477ABB91302B05980B0F7C77B4190B5A17D1C3F` (archived with its PDB in `nlc_tools/builds/20261025_153051_056fefa0`).
- **Status:** runtime pending. NPC accuracy and leg hits (`docs/damage_model/DESIGN_npc_accuracy_and_leg_hits.md` 10c-10d).
- **Required game data:** `scripts/xrs/xrs_battle_ai.script`, `scripts/sivol/sivol_hit_log.script` (new `nlc_sim_*` exports), `config/creatures/m_stalker.ltx`, `m_stalker_zombied.ltx`, `m_stalker_sniper.ltx`, `m_stalker_antisniper.ltx`.
- Removed the visible-body legs-from-body shadow mode: it collapsed the actor's thigh bones, and the hit collision reads the same matrices, so NPC rounds landed on the calves. Commands `g_actor_shadow_legs_from_body`, `g_actor_shadow_legs_cut/_dy/_fwd`, `g_actor_shadow_debug` are gone (old `user.ltx` lines log `Unknown command`). `SMAP_Skip` for the puppet stays.
- Body health: root-bone strikes keep the leg-weighted roll only for falls/collisions (no initiator or the actor itself); other root-bone strikes hit the torso. `CActorBodyHealth::DeathCause()`.
- God mode: dry hits feed a sim copy of the body health (time-to-kill estimate). Lua: `nlc_sim_part`, `nlc_sim_start`, `nlc_sim_hits`, `nlc_sim_dead_ms`, `nlc_sim_dead_hits`, `nlc_sim_dead_part`, `nlc_sim_reset`.

## nlc-3.589.153 (2026-10-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `DA16A6D5A3747407678A1B8F255237DAC752FB69B6B214A32FC06357B3D98049` (archived with its PDB in `nlc_tools/builds/20261025_114622_da16a6d5`).
- **Status:** runtime pending.
- Text input with single-byte (CP1251) fonts reads the key as Unicode and converts it to CP1251 (`nlc_dik_to_cp1251`); `ToAscii` used the system code page, so Cyrillic became `?` on non-Russian Windows locales. Applies to `CUICustomEdit` and `CUIMultiLineEdit`.
- While a text field in the active UI owns the keyboard, keys go to the UI before game binds (e.g. Backspace bound to pause); Esc keeps its meaning.
- `CUIWindow::GetKeyboardCapturer()`, `CUICustomEdit::IsInputFocused()`.

## nlc-3.589.152 (2026-10-25)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `765B2B54DD624DA6573D6895D5463B6BFDD9871FBE0B3A623EAA93E5EB66F504` (archived with its PDB in `nlc_tools/builds/20261025_103301_765b2b54`).
- **Status:** runtime pending. PDA notes tab, marker icons, hidden Contacts tab (`docs/PDA_BARTER_NOTES_DESIGN.md`).
- **Required game data:** `ui/pda.xml` (Notes button, `script_tab_area`), `ui/pda_spot.xml` (icons, time button, counter), `ui/ui_pda_notes.xml`, `scripts/ui/ui_pda_notes.script`, `external.ltx` (`[user_spots] max_count`), `text/*/st_pda_he.xml` + `system.ltx`.
- PDA: the unused Contacts tab is hidden (no gap or icon); new tab `eptNotes` (7) hosts a script-built window `pda_tab_notes`; `ui_pda_notes.is_available/on_show/on_hide` are called by the engine.
- New script control `CUIMultiLineEdit` (line breaks, word wrap, arrows/Home/End, Ctrl+V, Ctrl+Enter/Esc to finish).
- Map marker dialog: icon choice (spot types from `pda_spot.xml`), optional game date/time in the hint, marker counter and cap; editing a marker keeps its type; right-click "Note" calls `ui_pda_notes.open_for_spot`.
- Lua: `level.map_iterate_user_spots`, `level.nlc_pda_set_tab`, `level.nlc_pda_show_on_map`.
- `CUIWindow::DoDetachChild` clears the keyboard capturer when the focused child is detached.

## nlc-3.589.151 (2026-10-24)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `ADB3A1A33506E3C8A1473EF5154E0EFFC36D8272294C93EE860C1B48854539B2` (archived with its PDB in `nlc_tools/builds/20261024_183710_adb3a1a3`).
- **Status:** runtime pending. Audio defaults; .150 audio fixes (casings, whine) accepted in game.
- **Required game data:** `ui_mm_opt.xml`, `ui_mm_opt_main.script`, `ui_mm_opt_sound.script`, `text/*/ui_st_mm.xml`, `rspec_default.ltx` (menu checkbox, defaults button).
- Defaults: `snd_efx` on (was off), `snd_hrtf` off (was auto). Existing `user.ltx` values are kept.
- `snd_mask_filter` (default on): off makes the gas-mask listener filter fade to neutral and ignore the script target. Sound menu checkbox "Gas mask muffling".

## nlc-3.589.150 (2026-10-24)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6223D9A9B5DA199049E33D25FD122771CA399AB381A9204CAD3AD2AB36C78332` (archived with its PDB in `nlc_tools/builds/20261024_003319_6223d9a9`).
- **Status:** runtime pending. SSS 23 quality batch after a 3-agent review (ghosting, reprojection, upsampling).
- **Required game data:** `shaders/r3/ssfx_glass.ps` (reads `s_position`) and `shaders/r3/ssfx_sss_lights.ps` (decodes the new lamp flag); the rest of the batch is shader-only (`ssfx_sss*`, `ssfx_il*`, `ssfx_ssr*`, `ssfx_water_ssr.ps`, `ssfx_ao*`, `ssfx_volumetric_combine.ps`, `ssfx_fog_scattering_blur.ps`, `ssfx_upsample.h`, `combine_1.ps`).
- Lamp contact shadows: `ssfx_lights_data.w` gets +4 when the slot's light moves faster than ~0.3 m/s (frame-rate independent), so carried torches keep little shadow history.
- SSS 23 glass binds `$user$position`: refraction no longer pulls in objects standing in front of the glass.
- The OGSR SSR targets (`rt_ssr1/2`, two full-size RGBA8) are created only without the SSS 23 SSR; the OGSR fallback pass is skipped when they do not exist ("Hide new effects" in rain shows no SSR).
- **Rebuild 2026-10-24 (same version string), exe SHA-256** `C1A568F89A92C8236CD17E59A93851D9B4ABDEA8703A1A330AF747F54ED1BFF0` (PDB `nlc_tools/builds/20261024_145627_c1a568f8`): .150 plus audio fixes:
- Stereo files listed in `snd_occlusion.ltx` `spatial_stereo` (default `bullet_shells\`) stay 3D via `AL_SOURCE_SPATIALIZE_SOFT` instead of forced 2D (NPC casings played at the listener).
- Near-miss whine: own sound copy per bullet (the shared templates let one playing whine block all others), `snd_bullet_whine_vol` 1.5, `snd_bullet_whine_dist` 6, `[snd_whine]` lines with `snd_occ_log whine`.

## nlc-3.589.149 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A240D7660DB9893B0ED2F04FFD089327A239D9E1E1CED799240A69CB6149FE40` (archived with its PDB in `nlc_tools/builds/20261023_211634_a240d766`).
- **Status:** runtime pending. Audio batch 3 (`docs/AUDIO_DESIGN.md` 15-16).
- **Required game data:** `scripts/sivol/sivol_mask_audio.script` + its entry in `ogse_signals_addons_list.script`; `misc/snd_occlusion.ltx` (`hrtf_2d_gain`).
- With HRTF on, 2D sounds bypass it as direct stereo (`AL_DIRECT_CHANNELS_SOFT`, mono duplicated, level `hrtf_2d_gain`); `snd_hrtf_2d on` keeps them in HRTF.
- `snd_hrtf_set N`: HRTF data set by index (`ALC_HRTF_ID_SOFT`; one device reset at start for a non-default set); sets and the one in use are logged.
- Listener filter for scripts: `level.nlc_set_listener_filter(gain, hf, fade_sec)`, `level.nlc_set_listener_filter_exempt(parts)`; direct, room and echo paths of non-exempt sounds; reset on level unload. Used by `sivol_mask_audio` for gas masks and helmets.

## nlc-3.589.148 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F47BAF0F3E217B4E9F9E242256635563A8495AD27266A5AE6D23120AF9A78B4E` (archived with its PDB in `nlc_tools/builds/20261023_205354_f47baf0f`; first test build `109F259E` replaced, same version).
- **Status:** runtime pending. Audio batch 2 after a 4-agent review (`docs/AUDIO_DESIGN.md` 13-14).
- **Required game data:** `misc/snd_occlusion.ltx` (new keys), `ogg_comments_overrides.ltx`, `weapons/w_grenades.ltx`, `weapons/weapons.ltx` (explosion layers), `scripts/sivol/sivol_shell_sounds.script` (`on_npc_shot`).
- Occlusion moved from the voice gain to the direct-path filter gain: shots behind buildings keep their reverb/echo share and are no longer culled at the cap. Loud sounds soft-capped (18/0.25/24 dB), terrain-only paths 22 dB, general cap 30 dB; capped dB become HF loss.
- Ray budget per 60 fps frame scaled by frame time (`snd_occ_rays` 160); due sounds served by priority; loud starts always get leak rays; no refresh below the cull level; raw occlusion and source-enclosure caches.
- World-ambient sounds are occluded in mode 1 (exceptions: `no_occlude`); level statics no longer occluded twice.
- Reverb: tunnels keep their long axis, first reflections from the nearest walls, darker big rooms, near-dry outdoor preset, echo depth 0.5, unchanged commits skipped, probe at most 30 Hz.
- No room send for 2D sounds without an object (rain, music, UI); rain keeps a floor indoors and is dulled.
- `snd_hrtf on` requests stereo-HRTF output (surround endpoints); surround modes named in the log.
- `CExplosive`: optional `snd_explode_distant` / `snd_explode_far` layers by listener distance.
- Near-miss whine for non-actor bullets passing within `snd_bullet_whine_dist` (4.5 m).
- NPC shell casings: `CWeaponMagazined::OnShot` calls `sivol_shell_sounds.on_npc_shot` (NPCs within 30 m, ground point + material).
- After the first test: `snd_stats` crash fixed (`statistic()` under the sound lock); reverb decay from a room size (geometric mean of the trimmed and cube-mean probe distances; a tunnel read 3 m and decayed in 0.6 s); the Sound menu HRTF list triggers `snd_restart`.
- Fixes: 2D flag set at emitter start (no distance delay on 2D sounds), geometry setters under the sound lock (unload race), timer-jump resets, EFX ids cleared on release, coplanar face pairing, no AI pulses while a delayed sound is paused, `snd_occ_log` case-insensitive, ltx empty-value guard.

## nlc-3.589.147 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C8CEF90B5AB3D8A457E9661C192F9AD2724129D0A27D9218FEF1136DC5C84A2A` (archived with its PDB in `nlc_tools/builds/20261023_194625_c8cef90b`; first test build `717C8933` replaced, same version).
- **Status:** runtime pending. Audio redesign phases 1, 2, 3a, 4, 5 (`docs/AUDIO_DESIGN.md`).
- **Required game data:** `gamedata/config/misc/snd_occlusion.ltx` (built-in defaults and a log warning without it).
- **Occlusion** (`snd_occ_mode 1`, default): per-material, thickness-based dB loss along the listener-sound ray (all CFORM hits, entry/exit faces paired), up to 5 leak paths around the occluder (least lossy wins), per-voice EFX low-pass for muffling, 4-15 Hz refresh within a ray budget (`snd_occ_rays` 96), attack/release smoothing. `snd_occ_strength`, `snd_occ_log <name part>`, `snd_occ_reload`; `snd_stats_info_name` shows `[-dB hf]`. `snd_occ_mode 0` = old single ray.
- Static level sounds were occluded twice (`level_sounds.cpp`); fixed in mode 1.
- **Reverb** (`snd_reverb_mode 1`, needs `snd_efx on`): listener room probe (24 rays + sky, 3 per update) drives an EAX reverb (enclosure, mean distance, material absorption), blended with authored `snd_env` zones (`snd_reverb_zone_weight` 0.5); outdoor echo slot on send 1 for shots and explosions in the open (`snd_outdoor_echo`); room send reduced when listener and source enclosure differ. Commit throttled to 20 Hz; `snd_efx off` now detaches the effects. `snd_reverb_gain`, `snd_reverb_log`.
- **Air absorption:** `snd_air_absorption` dB per 100 m (3) on the direct low-pass.
- **Speed-of-sound delay** for 3D one-shot sounds beyond `snd_delay_min_dist` (35 m) at `snd_speed` (343); AI events stay on time (`snd_delay`).
- **Weather ambience** (`sm_EnvAmbient`, `CGamePersistent`) ducked and dulled by the listener's enclosure (`snd_amb_indoor_gain` 0.3) instead of ray occlusion.
- **OpenAL context:** 2 aux sends, HRTF from `snd_hrtf` (0 off, 1 on, 2 auto; applies on `snd_restart`), logged at start.
- `snd_dist_model 1`: engine distance curve with a fade to zero over the last 20% of `max_dist` (default 0 = OpenAL inverse clamped).
- Fix after the first test: the room probe and occlusion smoothing clamp the timer delta (a bad first delta after a load made every reverb value NaN, so no reverb at all); NaN-safe EFX clamps and a reset with a log line.
- Diagnostics: `snd_audio_report` (device, HRTF, reverb, probe, every rendering voice), `[snd_delay]` lines and `snd_occ_log *` for all sounds; HRTF status, output mode and available HRTF sets logged at start.
- `snd_occ_mode` is on/off and `snd_hrtf` takes `off / on / auto` (Sound menu controls).

## nlc-3.589.146 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `261943263873E129BE06A8888ADB2D9B33519AC50D67F6FA1D8002296DC98DF8` (archived with its PDB in `nlc_tools/builds/20261023_183809_26194326`).
- **Status:** runtime pending.
- DLSS preset lists no longer initialise NGX (opening Options cost ~2 s under TAA); availability comes from the DLL file version.

## nlc-3.589.145 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A47C74E99BC5A6118D057924227B0EBC539633AFBE3B0C1789463775775C027D` (archived with its PDB in `nlc_tools/builds/20261023_130146_a47c74e9`).
- **Status:** runtime pending. Scope pass 8 (`docs/SCOPE_PIP_DESIGN.md` 20); .144 and the data-only `3d_reticle_lock` accepted.
- Scope DLSS warm-up on any frame while lens/hybrid mode is on (first NGX load ~2 s with TAA, once per launch).
- `g_3dss_lens_fade_in` default 0.5 (user's value). New ltx key `3d_reticle_lock` (SV-98 = 0).

## nlc-3.589.144 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4AED5A9F5C879C8F2C3E2CA47A2229756DDC93467DDC61227433D6D3F075E726` (archived with its PDB in `nlc_tools/builds/20261023_122356_4aed5a9f`).
- **Status:** runtime pending. Scope pass 7 (`docs/SCOPE_PIP_DESIGN.md` 19).
- Shader: RGBA reticles in lens mode drop the exit-pupil circle (one edge circle) and keep the dark ring opaque (no halo).
- Lens CAS sharpening, `r_3dss_sharpen` (0.3, 0..1) via `s3ds_param_7.y`.

## nlc-3.589.143 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `71751D830BB3FDF28AC773D44134FD5527CDBF91C20E60952FB9539DDFECF5A9` (archived with its PDB in `nlc_tools/builds/20261023_121148_71751d83`).
- **Status:** runtime pending. Scope pass 6 (`docs/SCOPE_PIP_DESIGN.md` 18).
- `g_3dss_lens_fade_in` is now the share of the raise left after the switch (the ramp always completes; the dark lens).
- Scope DLSS warm-up runs every frame from the combine phase (it never ran in .142).
- Defaults from the user's tuning: lens_open 0.95, fade_in 0, ppe 0.5, ppe_speed 4 (range up to 8), close_ppe 0.1.
- Shader: lens mode keeps the exit pupil fully raised (no transition disc) and caps its eye offset.

## nlc-3.589.142 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A3599F66CDFC6D79C986345B89DE4EB18329CE71562D8AD9814AEA0ED2196B30` (archived with its PDB in `nlc_tools/builds/20261023_114707_a3599f66`).
- **Status:** runtime pending. Scope pass 5 (`docs/SCOPE_PIP_DESIGN.md` 17).
- Lens entry/exit cvars: `g_3dss_lens_open` (0.9), `g_3dss_lens_close` (0.1), `g_3dss_lens_fade_in`, `g_3dss_lens_exit_unzoom`, `g_3dss_lens_exit_dark`, `g_3dss_lens_close_ppe`; `g_3dss_lens_ppe` up to 2; entry blink after the fade-in.
- Exit unzooms the held magnification to 1x (crop dropped to 1 once).
- Scope DLSS features created when a lens scope is in hands (timing logged); failed-config check uses the scope preset.
- Shader: RGBA reticles split by scale (ring/vignette/dirt disc lens-attached, fine marks locked inside the ring).

## nlc-3.589.141 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `25CA8B6028D0B202045910457CDAD7B622565D61C32923CF825F76654D3444F2` (archived with its PDB in `nlc_tools/builds/20261023_112447_25ca8b60`).
- **Status:** runtime pending. Scope pass 4b (`docs/SCOPE_PIP_DESIGN.md` 16).
- Lens exit keeps its last magnification and crop while darkening from the release (the exit pop).
- Shader: RGBA reticles split into a lens-attached vignette (coarse mip) and locked fine marks (no doubled marks).

## nlc-3.589.140 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B2B630B31B54ABD3E04A45F209445318CFECDCDA8E151BC0182BE4440D4F9A92` (archived with its PDB in `nlc_tools/builds/20261023_110715_b2b630b3`).
- **Status:** runtime pending. Scope pass 4 (`docs/SCOPE_PIP_DESIGN.md` 16).
- Scope DLSS: display-size output on TAA/DLSS, two features (Performance dynamic crop up to 2x, Ultra Performance fixed 3x), lens model default K; `r_3dss_scale_factor` is FSR3-only; new `r_3dss_crop_debug`.
- Lens PPE on its own clock: `g_3dss_lens_ppe_speed` (1.5), `g_3dss_lens_ppe_delay`; close blink at 2x on ADS exit.
- Lens entry/exit: no glass underlay, brightness ramp black -> image and back; reticle texture edge fade.

## nlc-3.589.139 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `045CA8B8281D216FECCD66D3AA2C07E1FEF74F974670DD070A3CB69EA81FC677` (archived with its PDB in `nlc_tools/builds/20261023_102929_045ca8b8`).
- **Status:** runtime pending. Scope pass 3 (`docs/SCOPE_PIP_DESIGN.md` 15).
- Crop upscaling: the scope DLSS feature (Ultra Performance range, dynamic sub-rectangle) upscales only the centre `1 / crop` of the frame that the lens shows (`CWeapon::LensCropMag`, widest zoom of the scope); output = display x `r_3dss_scale_factor` (works from 1). `s3ds_param_6/7` carry the request and the crop used.
- `r_3dss_dlss_preset` (default F): DLSS model of the scope feature, independent of `r_aa_dlss_preset`.
- Lens fade-in: glass and image drawn together while the image fades in over 0.3 of the raise.
- Lens-only post-process: `nlc_gunplay.lens_ppe(name)`; on lens open plays `[nlc_scope] lens_open_ppe` (default `deimos_short.ppe`) with strength `g_3dss_lens_ppe`; colour/gray/blur reach `3dss_reticle.ps` via `s3ds_param_8/9`.
- Main DLSS feature created only when DLSS is the AA mode; DLSS DLL version read from the file next to the exe, preset list logged only on change.
- Required game data: `shaders/r3/3dss_reticle.ps`, menu row `r_3dss_dlss_preset` (`ui/ui_mm_opt.xml`, `ui_mm_opt_video_adv.script`, `ui_mm_opt_main.script`, `text/*/ui_st_mm.xml`).

## nlc-3.589.138 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7680A89F2F74C834186EA26766FC8785A650B51E0741FF220365D66857869AF2` (archived with its PDB in `nlc_tools/builds/20261023_094411_7680a89f`).
- **Status:** runtime pending. Scope pass fixes after the first test of `.137` (`docs/SCOPE_PIP_DESIGN.md` 14).
- Hybrid camera/lens share continuous (log scale, 2x all lens -> 8x all camera); lens magnification and camera zoom eased over ~0.1 s (`CWeapon::UpdateLensSmoothing`).
- Lens image replaces the glass from mid-raise (`g_3dss_lens_open`, default 0.5; was the end of the raise).
- Scope source upscaling only while the lens magnifies (no cost in full-screen zoom); DLSS scope feature also with TAA.
- Required game data: `shaders/r3/3dss_reticle.ps` (lens flip fix, reticle edge clamp), menu rows moved to Advanced graphics (`ui/ui_mm_opt*.script`, `ui/ui_mm_opt.xml`, `text/*/ui_st_mm.xml`), `scripts/ogsr_shaders_control.script` (radius helper).

## nlc-3.589.137 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AFF8F60E357AFB40E5A02A93F8DF310AA827274B49551E4CBDCF0D3747348730` (archived with its PDB in `nlc_tools/builds/20261023_091228_aff8f60e`).
- **Status:** runtime pending. 3D scope lens mode and scope upscaling (`docs/SCOPE_PIP_DESIGN.md` 13).
- `g_3dss_lens_mode` (full screen / lens / hybrid, default full screen): `CWeapon` splits the scope's zoom into a camera zoom and a lens magnification (`ComputeLensSplit`); wheel zoom steps the scope's zoom in lens modes; `3d_lens_camera_share` per weapon/scope. `s3ds_param_5` (lens magnification, zoom part, active, LOD factor) pushed by `CActor` for `3dss_reticle.ps`.
- `g_3dss_lens_sens` (0..1, default 1): mouse slowed by the lens magnification. `g_3dss_lens_lod` (default 0.5): render LOD/culling distance bias while looking through the lens.
- Scope source upscaling: second DLSS feature when DLSS is the AA mode (FSR3 fallback); `r_3dss_scale_factor` capped at 2.0.
- crookr fakescope pass re-enabled for 2D texture scopes (`fake_scope_radius` > 0, set by `ogsr_shaders_control.script`).
- Shot-punch FOV scaled by camera FOV / `g_fov`.
- Required game data: `shaders/r3/3dss_reticle.ps`, `scripts/ogsr_shaders_control.script`, `ui/ui_mm_opt.xml`, `ui/ui_mm_opt_gameplay.script`, `ui/ui_mm_opt_main.script`, `text/*/ui_st_mm.xml`.

## nlc-3.589.136 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `78F1869EBA8E8380436E4D51A4CAD127A670CE671332467D41BA06CD7D54E1E5` (archived with its PDB in `nlc_tools/builds/20261023_083103_78f1869e`).
- **Status:** runtime pending. Knife strike volume and attack buffering.
- `CWeaponKnife`: the actor's strike is resolved before its bullet: the exact crosshair ray wins on a living creature; otherwise sample rays walk the HUD key's blade line (`strike_<hud key> = travel_deg, along_deg, across_deg [, offset]`, `-1` = stab ellipse) from its entry end, the first living creature wins at its sample nearest the line, graze samples skip `knife_exact_only_bones` and scale the hit (`knife_graze_min`, `knife_graze_full_band`). The bullet follows the chosen ray and stops 5 cm past the contact (one target per strike). Downward strikes reach further (`knife_low_reach_start/_max`). Optional `snd_hit`. `[knife_strike]` log.
- `CWeaponKnife`: attack presses in the last `knife_buffer_ms` of a swing are buffered and start the next attack at the clip end (`knife_buffer_ttl_ms`); `[knife_buffer]` log. The strong-attack key no longer switches state while the knife is busy.
- `fl_hook` M1 combo: with `wpn_knife_m1_hud/knife_combo_window_ms` the window counts from the previous clip end.
- Lua `level.nlc_knife_strike_kind(weapon_id)` (0/1 slash/2 stab) and `level.nlc_knife_strike_k(weapon_id)`: last strike of a knife within 1.5 s.
- Required game data: `weapons/w_knife.ltx`, `sivol/sivol_backstab.script` (+ `ogse_signals_addons_list.script`).

## nlc-3.589.135 (2026-10-23)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `FFC92F56B1EF58A8CCA1FB677C009F72AE580969ADF9942D6BE6D23504024E04` (archived with its PDB in `nlc_tools/builds/20261023_064526_ffc92f56`).
- **Status:** runtime accepted 2026-10-23 (tests 1-9). Walking stamina regen.
- `CActorCondition::ConditionWalk`: a plain walk (not accelerated, not climbing/airborne/landing, not overweight) keeps `walk_regen_k` of the `stand_power` regen, bypassing outfit power loss like `ConditionStand`. `walk_regen_k` (`actor_condition`, default 0) is Lua read/write on the actor condition.
- Required game data: `creatures/actor.ltx` (`walk_regen_k = 0.5`), `sivol/sivol_weapon.script` (ADS drain scaled by game time).

## nlc-3.589.134 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0105414CD7C1E03B64C9D535104DB48631F691C4E82EB6A6D37F40EA2345913E` (archived with its PDB in `nlc_tools/builds/20261022_201715_0105414c`).
- **Status:** runtime pending. Fixes for .133 (`docs/GUNPLAY_FEEL_DESIGN.md` 7d).
- `nlc_gunplay` clip player: a clip slot frees at the end of its clip (one-shot `CObjectAnimator` keeps `bPlay` set), a full pool reuses the clip nearest its end, and the pool resets on `CLevel` construction too. Fixes crouch clips stopping after a few uses.
- ADS pose spring `2.6 / ADS time` (was 4). Lua `nlc_gunplay.set_param(name, value)` for `ads_omega_k`, `pda_share`, `pda_turn_share`, `pda_use_share`, `missile_share`, `fx_omega`, `fx_zeta`, `fx_aim_k`.
- Required game data: `sivol/sivol_weapon_inertia.script` (sets the params; optional).

## nlc-3.589.133 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C4ACE6444B92300707F1CCA7A4ABDE5D314D46B20C6AD3CCBF4B3BF7BF365550` (archived with its PDB in `nlc_tools/builds/20261022_195706_c4ace644`).
- **Status:** runtime pending. Gunplay batch 3 (`docs/GUNPLAY_FEEL_DESIGN.md` 7c).
- `nlc_gunplay`: HUD clip player (8 stacking additive `.anm` clips, mirror, ADS share), engine-played crouch clips on stance changes, shared HUD impulse spring, live motion modifiers. Lua `hud_clip`, `hud_impulse`, `set_motion_mod`, `set_crouch_clips`; cleared in `CLevel::~CLevel`.
- `CHudItem`: rotational lag pivots near the stock (`hud_rot_inertia_pivot_z`, `hud_rot_inertia_shift`); PDA (fades while the 3D PDA is zoomed) and grenades get the motion layers; ADS pose (`hud_ads_damping`) and near-wall pose on springs; clip speed per item (`hud_clip_speed_k`). The batch-2 spring crouch kick is removed (`crouch_kick_hud_offset_*` unused).
- Required game data: `sivol/sivol_weapon_inertia.script`, `sivol/sivol_weapon_aim_speed.script`, `sivol/sivol_fuzz_recoil*.script`, `params/wpn_params.script`.

## nlc-3.589.132 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F9791723ACA4E3B6290DEAD410B8A24FB920357739E4CD245744E79E39AAAC28` (archived with its PDB in `nlc_tools/builds/20261022_192530_f9791723`).
- **Status:** runtime pending. Gunplay batch 2 (`docs/GUNPLAY_FEEL_DESIGN.md` 7b).
- `CHudItem`: strafe, lookout, stance and walk offsets use springs (`NlcBlend`, stiffness from the authored transition time, scaled by `hud_motion_freq`); crouch kick on stance changes (`crouch_kick_hud_offset_pos/rot`, `hud_crouch_kick_k`) and look-up dip (`lookup_hud_offset_pos/rot`, `hud_lookup_k`), both writable from Lua. Default `hud_motion_freq` 9.35 (was 11).
- `CEffectorZoomInertion`: a script-owned sway (`switch_zoom_osc(true)`) stays applied on frames with a large camera move.
- Required game data: `sivol/sivol_weapon_inertia.script` (crouch/lean/look-up .anm removed), `sivol/sivol_weapon_aim_speed.script`, `sivol/sivol_fuzz_recoil.script`.

## nlc-3.589.131 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `121D6903C37681D5B2FF294024EA26397F0EAB641E59FD7FBFB3106BA643DBBB` (archived with its PDB in `nlc_tools/builds/20261022_183734_121d6903`).
- **Status:** runtime pending. Gunplay feel pass (`docs/GUNPLAY_FEEL_DESIGN.md`).
- `xrGame/nlc_gunplay.cpp`: damped springs for HUD motion, actor landing events (every ground contact after a fall, with contact speed), mouse-look rate, and an aim-neutral shot punch effector (camera roll + FOV, `eCENlcShotPunch`). Lua `nlc_gunplay.shot_punch(roll_deg, fov_deg)`, `count, speed, time_ms = nlc_gunplay.land()`.
- `CHudItem`: jump/fall/landing offsets driven by a spring (`hud_motion_freq`, `hud_motion_damping`, `hud_landing_k`, `landing_spring[_aim]_hud_offset_pos/rot`) with a landing kick scaled by contact speed; `hud_motion_freq = 0` restores the old lerps. New rotational inertia (`hud_rot_inertia_k/freq/aim_k/roll`, from mouse turns only) and movement inertia (`hud_move_inertia_k/freq/aim_k`, from velocity changes). All readable from the item section and writable from Lua on `CWeapon`, plus `hud_inertion_tendto_speed[_aim]` / `hud_inertion_origin_offset[_aim]` for the native translation inertia.
- `g_weapon_look_factor` (default off, Gameplay menu): the per-weapon mouse slowdown (`control_inertion_factor` / `scope_inertion_factor`) applies only when on; off = one true mouse sensitivity.
- Required game data: `sivol/sivol_fuzz_recoil*.script`, `sivol/sivol_weapon*.script`, `params/wpn_params.script`, `ui/ui_inv_descr.script`, `ui/ui_mm_opt_*.script`, `ui/ui_mm_opt.xml`, `text/*/ui_st_mm.xml`, `text/*/ui_st_inventory.xml` (scripts check for `nlc_gunplay` and the new fields before use).

## nlc-3.589.130 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `BC368BD93C9D42A7022EFD0C0E9F5F7ED15F8239BDD1CC7B44F19679B9E832FB` (archived with its PDB in `nlc_tools/builds/20261022_130757_bc368bd9`).
- **Status:** runtime pending. Exo rebalance pass 2 (`docs/damage_model/DESIGN_exo_rebalance.md` 7).
- `[actor] nlc_speed_mult_once` (actor.ltx sets it true): `m_fMovementSpeedMultiplier` applied once per movement in `CActor::g_cl_CheckControls` instead of per run/sprint/crouch/climb/strafe factor (sprint had it squared, sprint-strafe cubed, plain walk not at all). Off = original behaviour.
- Item panel (`CUIItemInfo`): two optional bars from the xml nodes `nlc_bar1/2_static`, `nlc_bar1/2_progress`, `nlc_bars desc_cut/desc_shift`; values per item `CInventoryItem::m_nlc_ui_bar` set by Lua `obj:set_nlc_item_bars(a, b)` (< 0 hides, not saved; `sivol_exo.desc_lines` pushes exo servos / charge).
- Required game data: `creatures/actor.ltx`, `ui/inventory_item*.xml`, `ui/trade_item*.xml`, `ui/carbody_item*.xml`, `sivol/sivol_exo.script` (checks `set_nlc_item_bars` before use).

## nlc-3.589.129 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `3FE52DDB1E306BF896AD81EA68387E1131D9C30C3FD5B3F6A88488D0B14C66B0` (archived with its PDB in `nlc_tools/builds/20261022_104158_3fe52ddb`).
- **Status:** runtime pending. Recovery pass 36 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 36).
- `LegsSpeedK`: no slowdown above `legs_full`, linear to `legs_zero`, applied once (walk/run `legs_walk_k`, sprint `legs_sprint_k`); stamina cap max(`legs_min_power`, legs + `legs_power_add`).
- `AddGreen`: regeneration a topped-off part cannot take turns its green white (overflow); passive conversion keys set to 0.
- Inventory part bars only while the cursor is over the body window or the figure, an item is dragged or a use row hovered; Lua `body_health.set_part_bars_always(bool)`.

## nlc-3.589.128 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AFAF56BDEEDFC496EC5A271261176650FC9F9F692124E1E6FC9D49ACE74F9BC2` (archived with its PDB in `nlc_tools/builds/20261022_100103_afaf56bd`).
- **Status:** runtime pending.

### NLC

- `nlc_flash_light`: light cap 8 -> 16 for overlapping Pulse strikes (Tesla near/far channels and clusters). Required game data: none.

## nlc-3.589.127 (2026-10-22)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CE0424C46CF515D1AA86458AC5BB5C4417857674454A517DBAB3B1759CBBC634` (archived with its PDB in `nlc_tools/builds/20261022_074354_ce0424c4`).
- **Status:** runtime pending.

### NLC

- `xrGame/nlc_flash_light.cpp`: Lua `flash_light.spawn(x, y, z, range, r, g, b, attack_ms, hold_ms, fade_ms [, flicker, shadow, volumetric])` / `stop(id)` / `count()`. Short-lived point lights owned by the engine (max 8), envelope updated in `CLevel::OnFrame`, all cleared in `CLevel::~CLevel`, not saved. Used by the Pulse anomaly (`sivol_pulse_anomaly.script`, `docs/PULSE_ANOMALY_DESIGN.md`).
- Also first built here: the Shaders tab master switch `ssfx_effects_off` (pending source from another session: `xrRender_console.cpp`, `ssfx_features.h`, `DetailManager_Decompress.cpp`, `xr_3da/Environment.h`, `Environment_misc.cpp`). Its menu row is in `gamedata/scripts/ui/ui_mm_opt_shaders.script`.
- Required game data: none (scripts check for `flash_light` before use).

## nlc-3.589.126 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `436E05E1BE5C921A5A9FE1F6E7550A31C27E48D337042B6F06945BE67E6D3A02` (archived with its PDB in `nlc_tools/builds/20261021_143919_436e05e1`).
- **Status:** runtime pending. Includes commit 8b47d725 (`stalker_animation_torso.cpp`), first built here.
- `CActorCondition::nlc_bullet_absorb` + Lua `body_health.part_armor(part [, power, ap])`: share of a reference bullet (AK 5.45 FMJ) the outfit absorbs on a part, for the inventory hover (`docs/damage_model/DESIGN_recovery_and_body_status.md` 35).

## nlc-3.589.125 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0EA672BFE7D1CEF4C10938449A9B5C162B9133CB0373D2BDCAE0C834AD8EE7F7` (archived with its PDB in `nlc_tools/builds/20261021_120600_0ea672bf`).
- **Status:** runtime accepted for the shadow legs (tuned in game): `g_actor_shadow_legs_cut` 0.2, `g_actor_shadow_legs_dy` 0.1. Required game data as `.123`.

### NLC

- Defaults baked in: `g_actor_shadow_legs_cut` 0.2, `g_actor_shadow_legs_dy` 0.1 (`g_actor_shadow_legs_fwd` 0). `g_actor_shadow_legs_from_body` 1 is the default, 0 (the actor model's own legs) stays as the fallback.
- Removed the `.124` in-air pelvis alignment (`g_actor_shadow_legs_air`): no visible difference in game.

## nlc-3.589.124 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `72E2076E768D6604983D144576954404591912AF8E855165C3AD2113252E35F7` (archived with its PDB in `nlc_tools/builds/20261021_115144_72e2076e`).
- **Status:** runtime pending (visible body shadow). Required game data as `.123`.

### NLC

- **Shadow legs in jumps:** the puppet's jump clips tuck the hips about 0.4 m (pelvis 1.0 -> 0.62 m in `lancew_legs_jump_idle`) while the actor model's torso stays high, which opened a gap in the shadow.
  While the actor is in the air (`CPHMovementControl::Environment() == peInAir`, smoothed at 12/s) the puppet is raised so its pelvis meets the actor model's pelvis (up to 0.6 m, never lowered).
  `g_actor_shadow_legs_air` (0..1, default 1) scales or disables it.

## nlc-3.589.123 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `81A8E7B371BB67A62F822CA90B6EBDAC7410E40C28EC64F1D545164C9452FB5F` (archived with its PDB in `nlc_tools/builds/20261021_114142_81a8e7b3`).
- **Status:** runtime pending (visible body shadow).
- **Required game data:** `gamedata/shaders/r3/models_selflight_det_3.s`, `shadow_direct_model_legs.vs`, `shadow_legs.ps`, `gamedata/config/system.ltx` (`[shader_params_export]` `m_nlc_vb_shadow`), `gamedata/scripts/sivol/sivol_visible_body.script`.

### NLC

- **Visible-body shadow = actor torso + puppet legs:** the puppet is a full-body mesh (torso, head, backpack) that only the camera hides. In the shadow pass its pixels above its own
  pelvis are clipped (`shadow_legs.ps`, height from `shadow_direct_model_legs.vs`, clip height `m_nlc_vb_shadow.x` = puppet pelvis height + `g_actor_shadow_legs_cut`).
  The puppet is placed with its pelvis under the actor model's pelvis (x/z) instead of origin-to-origin.
- **Console:** `g_actor_shadow_legs_cut` (default 0.03), `g_actor_shadow_legs_dy`, `g_actor_shadow_legs_fwd` (live tuning); `g_actor_shadow_legs_from_body` is 0/1 now
  (modes 2 and 3 removed); `g_actor_shadow_debug` logs pelvis/feet heights.

## nlc-3.589.122 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D8F6F3CDBEDBAC3E2F09513EDF6D2FE54494064DD9363FF1817F2C3063405358` (archived with its PDB in `nlc_tools/builds/20261021_112427_d8f6f3cd`).
- **Status:** runtime pending (visible body shadow).
- **Required game data:** `gamedata/shaders/r3/models_selflight_det_3.s`, `gamedata/scripts/sivol/sivol_visible_body.script`.

### NLC

- **Why the puppet never reached the shadow maps:** its mesh shader `models\selflight_det_3` (all `sm\actor_legs\*.ogf`) is a script shader with the old
  `normal`/`l_special` workflow, which compiles no shadow elements (`E[2]`, `E[3]` stay null), so `rimp_select_sh_dynamic` returned null in every shadow phase.
  The shader now declares `element_0..4` explicitly, with `element_2`/`element_3` as the standard model shadow pass.
- **`CCustomHUD::SMAP_Skip`:** `build_subspace` skips the puppet in the shadow-phase scene traversal; `CHUDManager::Render_Actor_Shadow` adds it itself (`g_actor_shadow_legs_from_body` 1 / 2),
  so modes 0 and 3 do not get a second pair of legs.

## nlc-3.589.121 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `69CC97CE245822E26C1021C6821856A7F7BFED598F61BD5A72D77C84F1FAC62F` (archived with its PDB in `nlc_tools/builds/20261021_110855_69cc97ce`).
- **Status:** runtime pending (visible body shadow).

### NLC

- **Actor IK off in first person:** `CIKLimbsController::IKVisualCallback` runs after the bone callbacks and rebuilds the thigh/calf/foot bones with its
  own callbacks, which overwrote the visible-body shadow leg bones (`.72`, `.119`, `.120` modes) and readjusted one foot at a time (jittering shadow legs).
  The callback now returns for the actor while `active_cam() == eacFirstEye`; `g_actor_fpv_ik 1` restores it. Third person is unchanged.
  Logs from `.120` (`g_actor_shadow_debug`) showed the puppet itself grounded (toe -0.01 m) in every mode, so the geometry was not the cause.

## nlc-3.589.120 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E843AA4C6DACE205EE445A50AC1C22491A2FFD6D18E5BAFF724441237F80396B` (archived with its PDB in `nlc_tools/builds/20261021_105748_e843aa4c`).
- **Status:** runtime pending (visible body shadow). `.119` looked worse in game (legs in midair, large hip motion); this build is diagnostic.

### NLC

- **`g_actor_shadow_legs_from_body` 0..3:** 0 actor legs, 1 thighs collapsed + puppet added at the actor's x/z (`.119`), 2 the same with the puppet at its own
  position, 3 the `.72` rotation copy onto the actor's leg bones. Switchable live to compare.
- **`g_actor_shadow_debug 1`:** logs `[nlc_shadow]` once a second (mode, leg callbacks skipped because the bone already had a callback, puppet vs actor height,
  foot/toe/pelvis heights above the actor's feet).

## nlc-3.589.119 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AD7AF35DB1B57102F8D7BAE15016CBD103AC49DB4F9FBA7067C6B542776BF69D` (archived with its PDB in `nlc_tools/builds/20261021_104251_ad7af35d`).
- **Status:** runtime pending (visible body shadow).
- **Required game data:** `gamedata/scripts/sivol/sivol_visible_body.script` (unchanged API; script placement/turn-lag tuning shipped separately).

### NLC

- **Visible-body shadow, puppet legs:** the `.72` leg-bone rotation copy is replaced. While the puppet is shown, the actor model's
  thighs are collapsed into the hip joints (`bip01_l_thigh`/`bip01_r_thigh` callbacks, children are built from them) and
  `CHUDManager::Render_Actor_Shadow` adds the puppet itself to the same shadow pass (`nlc_render_puppet_shadow`), with its own
  yaw and pose, moved to the actor's x/z. Bones are calculated explicitly (the shadow phase does not). The actor's own pelvis,
  bob and strafe yaw no longer mix into the legs. `g_actor_shadow_legs_from_body 0` restores the actor model's own legs.

## nlc-3.589.118 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `93A96D97721DBE01CD5EB9F290C53BF901A08DCB2E803BE11B882EE550F96977` (archived with its PDB in `nlc_tools/builds/20261021_100321_93a96d97`).
- **Status:** runtime pending. Recovery pass 34 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 34).
- `CActorBodyHealth::AddGreen`: artifact regeneration fills the most damaged part first (level-filling), same total gain.

## nlc-3.589.117 (2026-10-21)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CA5AF5E0F3D2F9EB197D6FAB6693672E41E7309FA73D6DCC360BB85148175282` (archived with its PDB in `nlc_tools/builds/20261021_092932_ca5af5e0`).
- **Status:** runtime pending. Recovery pass 32 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 32).
- Inventory body window: optional `part_bars` (per-part bars: permanent, temporary, preview gain, number); the preview follows a hovered use row (`CUIPropertiesBox::GetHoveredItem`, `CUIInventoryWnd::UpdateBodyPreview`) or a body item dragged over a part.
- `CActorBodyHealth::Predict` (side-effect-free item prediction; `HealPart` and it share `spread_heal`).
- `body_health.set_injury` accepts level 3 (splinted), tinted blue in the window.

## nlc-3.589.116 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `46E0D3FBB9B7FE856EB8B3FCF9E7809C6216D5D93D30B8DC75A137D139A22C69` (archived with its PDB in `nlc_tools/builds/20261020_145047_46e0d3fb`).
- **Status:** runtime pending. Recovery pass 31 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 31).
- `CActorBodyHealth::DisplayHealth`: with body health on, the HUD bar, the watch (`m_actor_params.x`) and the inventory health bar show min(total, head, torso) (white + temporary). Display only.
- "Use on part" rows: "Use on the torso: 42% -> 76%" (part white + temporary now and after the treatment total), bleeding / fracture as words (`st_use_bleeding`, `st_use_fracture`) instead of `{..}` / `[..]`.

## nlc-3.589.115 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `687D8780CCE1384843E66E511D10334C174AA38FB2634ABEE8A508CDF92FB7F3` (archived with its PDB in `nlc_tools/builds/20261020_141921_687d8780`).
- **Status:** runtime pending. Recovery pass 30 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 30).
- Item key `eat_green` (`CActorBodyHealth::AddGreenPart`): temporary health on the used part (no part and no bleeding: the most damaged one).
- Inventory body window: optional `pain_bar` / `pain_icon` children (pain / pain_max); `hint_text_inset` narrows only the hint text (default 10).
- "Use on part" rows show the treatment total (`vergas_medical_elastic.get_total_heal`).

## nlc-3.589.114 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7D863196A34E930EA90427D117FAE9A57D61C714776B59515B69E884DEDF37D0` (archived with its PDB in `nlc_tools/builds/20261020_134403_7d863196`).
- **Status:** runtime pending. Recovery pass test 4 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 29).
- Inventory body window: hovering the armoured figure (`figure_rect`, default 712,176,90,320) asks `sivol_body_text.part_text(0)`; the green layer is tinted bright green (alpha 0.35 + 0.65 x share); `CUIMapHint::SetBottomPadding` (10) so coloured multi-line hints do not clip.

## nlc-3.589.113 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4554F477434A98E3116D9F39AE5E6DF7E466126D6B296C16370C535C08973851` (archived with its PDB in `nlc_tools/builds/20261020_132426_4554f477`).
- **Status:** runtime pending. Recovery pass test 3 (`docs/damage_model/DESIGN_recovery_and_body_status.md` 28).
- `CActorBodyHealth::HealPart` (Lua `body_health.heal_part`): a heal worth a share of total health aimed at a part; the part takes up to 6x, the rest spreads, so the total gains the full value (medkits with body health used to raise it by 1/6).
- `CUIMapHint::SetHintWidth`; the inventory body hint is 270 wide (`hint_width` on `body_health`).

## nlc-3.589.112 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A5C66509CC23317319F95DE44DCBC2548D2D45597B9551CA0BFFF27244C55CCA` (archived with its PDB in `nlc_tools/builds/20261020_114854_a5c66509`).
- **Status:** runtime pending. Recovery pass (`docs/damage_model/DESIGN_recovery_and_body_status.md` 14).
- Body health green HP: `CActorBodyHealth` keeps green health per part; artifact / outfit regeneration (`CActor::UpdateArtefactsOnBelt`) adds green instead of health when body health is on; green counts for total health and death, hits and other losses take it first, it turns white at `green_convert_base` + `green_convert_factor` x regen per game hour (`[actor_body_health]`), and item key `green_convert` turns a share of every part's green white at once. `PartHealth` stays white, so leg speed, stamina cap and limb checks read white. Save version 2 (old saves: green 0).
- Lua `body_health.green`, `total`, `convert_green`, `set_injury`, `set_injury_system`.
- Inventory body window: shown with body health or the sivol injury system; green layer, injury tint on the fracture layer (light amber, severe red), multi-line hover text from `sivol_body_text.part_text` drawn above the inventory; the item use menu shows white + green.

## nlc-3.589.111 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4E2EADA8A9D3E170E29B384937EE9C9692521249E45EDE01697450CBACD44867` (archived with its PDB in `nlc_tools/builds/20261020_075443_4e2eada8`).
- **Status:** runtime pending. Staggers for every weapon type (`docs/damage_model/DESIGN_npc_damage_model.md` 21.2).
- `nlc_crit_anim_slot`: weapon animation types without critical-hit animations use the automatic set (2), pump shotguns (9) the rifle set (3); stock and NLC staggers both. `* [nlc_stagger]` prints the weapon and its type.

## nlc-3.589.110 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `870FE64FF81DCF80ECC4BC157C067A3BFB092183B502B040072C803FCA724150` (archived with its PDB in `nlc_tools/builds/20261020_073925_870fe64f`).
- **Status:** runtime pending. Stagger fixes after test 1 of the blunt pass (`docs/damage_model/DESIGN_npc_damage_model.md` 21.1).
- Forced staggers (impact and helmet concussion) go through `nlc_request_stagger`: `[nlc_npc_damage] stagger_log` prints `* [nlc_stagger]` with the block reason; transient blocks retry from `UpdateCL` for `nlc_stagger_retry` ms; an impact stagger that cannot animate keeps its aim penalty and cooldown.
- Ammo `nlc_blunt_head_k` (default `nlc_blunt_k`) for the blunt minimum on head bones, NPCs and player.
- `nlc_no_crouch` (stalker section): `CStalkerMovementManager::set_body_state` turns crouch into stand.

## nlc-3.589.109 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `01C8BDB7AB7E014615614E725E6A09D962090E636C9909DC5E1D2DCCFEFDCC73` (archived with its PDB in `nlc_tools/builds/20261020_071217_01c8bdb7`).
- **Status:** runtime pending. Blunt-impact minimum and impact stagger (`docs/damage_model/DESIGN_npc_damage_model.md` 21).
- `SBoneProtections`: optional third column `blunt` per bone line (`getBoneBlunt`, default 0).
- NPC (`CAI_Stalker::Hit`) and player (`CActorCondition::nlc_bullet_outfit`): `power = max(power, raw * blunt * nlc_blunt_k)`; ammo `nlc_blunt_k` read from the shooter weapon's current ammo type (`nlc_hit_blunt_k`); player head uses `[nlc_actor_damage] blunt_head` x mask coverage.
- Impact stagger: `nlc_impact_power` / `_window` / `_aim_time` / `_cooldown` in the stalker section; summed torso/pelvis hits stagger an armoured stalker, aim penalty and cooldown start when the stagger ends.

## nlc-3.589.108 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `2B60E06ACE97CDF366DB1DD75302DE03230F515E5471ABEAC854B694AE5B6B4F` (archived with its PDB in `nlc_tools/builds/20261020_060505_2b60e06a`).
- **Status:** runtime pending. Rebuild after merging the co-developer's `4c7ac302`: the `bin_x64/xrEngine.exe` committed with it lacked .99-.107, the installed .107 lacked its fix.
- Body health (`4c7ac302`, co-developer): healing first pays off the radiation health deficit (`CActorBodyHealth::ChangePartHealth`, `m_rad_deficit`).
- Otherwise identical to nlc-3.589.107.

## nlc-3.589.107 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `24244CE14DC708B4E06B2E770CE6B76810DC5D0FA708C86DFB30AE8532DA6C8D` (archived with its PDB in `nlc_tools/builds/20261020_041514_24244ce1`).
- **Status:** runtime pending. Arm-injury handling penalties (`docs/damage_model/DESIGN_actor_damage_model.md` 18.6).
- Actor weapon handling speed per kind (`player_hud.cpp` `nlc_set_hud_speed_factor`, `NLC_SPEED_RELOAD` / `NLC_SPEED_DRAW`): new `level.nlc_set_draw_speed_factor(name, k)`, `nlc_get_draw_speed_factor(name)`, `nlc_get_draw_speed_k()` for show / hide motions (`*show*`, `*hide*`, `*draw*`, `*holster*`, pistol `anim_close`) and the weapon's `snd_draw` / `snd_holster` (`HUD_SOUND::m_nlc_speed_kind`). Reload API unchanged.
- Fix (.106): the pistol's empty holster motion `anim_close` was scaled as a reload.

## nlc-3.589.106 (2026-10-20)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4479038DE44043499998F23A9F53A3CF4485D22BE8E5D3B6EC22DC32A5C0BA38` (archived with its PDB in `nlc_tools/builds/20261020_033948_4479038d`).
- **Status:** runtime pending. Combined build: NPC damage model follow-ups, aim review fixes, reload speed factors.
- NPC damage (`docs/damage_model/DESIGN_npc_damage_model.md`): `[nlc_npc_damage] legacy_communities` (comma list, `zombied`) keeps the stock armour formula (no AP, no bone koeff) for those communities; the concussion stagger fires only on bullet hits the stalker survives (after `inherited::Hit`, alive, not wounded, health left); no death line when the stalker dies within 1 s of a head hit (`m_nlc_last_hit_head`).
- Aim vs mutants (`docs/damage_model/DESIGN_npc_aim_vs_mutants.md` 6h): `nlc_mut_fire_target` kind 1 requires the sight point within 2 m of the mutant (no scope leak onto actor/stalker shots); the eye branch of `SetFirePointLookAngles` aims from `Position() + m_nlc_eye_offset` for mutant fire targets; the ready-gate cap no longer applies to `anim_sleep`.
- Actor reload speed (`docs/damage_model/DESIGN_actor_damage_model.md` 18.6): named factors `level.nlc_set_reload_speed_factor(name, k)` / `nlc_get_reload_speed_factor(name)` / `nlc_get_reload_speed_k()` (product clamped 0.3-2; `nlc_set_reload_speed_k(k)` = the `"injury"` factor). Covers reload and shotgun tube-loading motions (`*reload*`, `*_open*`, `*add_cartridge*`, `*_close*`) of the actor's weapon, third-person state timing (`CHudItem::PlayHUDMotion_noCB`), and the actor's reload sounds (frequency x k, delay / k; `HUD_SOUND::m_nlc_reload`).

## nlc-3.589.105 (2026-10-19)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E9775051036CC137C2A7374F6D460BB8D207A0596CD5DB52FB19F472409A9020` (archived with its PDB in `nlc_tools/builds/20261019_035649_e9775051`).
- **Status:** runtime pending. Melee flinch after mutant-aim test 3 (`docs/damage_model/DESIGN_npc_aim_vs_mutants.md` 6g).
- `[nlc_npc_mutant_aim] flinch_*`: a mutant hit from within `flinch_dist` (`CAI_Stalker::HitSignal`) adds `flinch_cone_deg` x rank factor to the dispersion against mutants for `flinch_ms`; `nlc_mut_get("flinch_until")`.

## nlc-3.589.104 (2026-10-19)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `801C96BD795BB6D296B70DEF7847356AE2C68EB35CA49EA185BDC980D08D36D1` (archived with its PDB in `nlc_tools/builds/20261019_032851_801c96bd`).
- **Status:** runtime pending. Mutant-aim tuning after test 2 (`docs/damage_model/DESIGN_npc_aim_vs_mutants.md` 6e-6f).
- Psy cone: `[nlc_npc_mutant_aim] psy_cone_deg` / `psy_cone_full`: psy pressure adds dispersion against mutants (the old `nlc_psy_dispersion_k` only scaled the ~0.01 deg stance spread).
- Diagnostics: a hit on another mutant while the fight target is alive counts as a stray (`nlc_mut_get("strays")`) instead of opening a new engagement.

## nlc-3.589.103 (2026-10-19)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F884368890781B8E7A690C95467A2456FF24969EBE5D3924FF4CA3D611EE9299` (archived with its PDB in `nlc_tools/builds/20261019_030511_f8843688`).
- **Status:** runtime pending. Fixes after the first mutant-aim test (`docs/damage_model/DESIGN_npc_aim_vs_mutants.md` 6c-6d).
- `SetFirePointLookAngles`: mutant targets are aimed from the eye, not from the stalker centre (`use_center_to_aim` targets: bloodsucker, controller, zombie had every shot ~0.7 m high).
- `nlc_mut_fire_target`: A1/A3/A4/A5 also while xrs looks at a mutant through a torso position sight (not seen); `rounds_nosight` / `nosight_type` count shots at a selected mutant with any other sight.
- Diagnostics: hits counted once per shot, every pellet in `nlc_mut_pellets(band)` (new export).

## nlc-3.589.102 (2026-10-19)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CC3D293BACF2DBF5A648E2E7D6B26AA0606E680E5A4AEF19059F0938AD5B91B2` (archived with its PDB in `nlc_tools/builds/20261019_023820_cc3d293b`).
- **Status:** runtime pending. Stalker aim and engagement against mutants (`docs/damage_model/DESIGN_npc_aim_vs_mutants.md` 6, 6b); `[nlc_npc_mutant_aim]` in `game_relations.ltx`, `xrGame/nlc_mutant_aim.h`. Only while the sight target is a `CBaseMonster`; aim at the actor and at stalkers is unchanged.
- A1: `g_fireParams` shoots along the current head angles and position (`eye_matrix` is refreshed only every second scheduler tick, 250-725 ms by camera distance). A2: `CSightAction::execute_object` aims where the mutant was a rank-dependent lag ago (`lag_ms`, jitter per burst). A3: the bloodsucker cloak factor also scales the lag, plus `cloak_cone_deg` / `xray_cone_deg`; the cloak factor follows the mutant aimed at. A4: `head_speed` within `snap_dist`. A5: `spread_deg`.
- B1/B2: `CEnemyManager::useful` keeps mutants beyond `max_ignore_distance` inside their `nlc_npc_threat_dist` (new monster key) or within `approach_dist` when they attack the stalker, a friendly stalker, or the actor while the stalker is his friend / neutral (`help_dist_friend` / `help_dist_neutral`).
- Diagnostics (collected always, printed by `sivol_mut_aim_log.script`): Lua `npc:nlc_mut_get(key)`, `nlc_mut_rounds(band)`, `nlc_mut_hits(band)`, `nlc_mut_far_section()`, `nlc_mut_reset()`; `level.nlc_mut_aim_param(name, value)`, `level.nlc_mut_aim_get(name)`. Bullet hits on monsters by stalkers counted in `CBaseMonster::Hit`; fire-check reason codes from `can_fire_to_enemy`; far hits in `CAI_Stalker::HitSignal`.

## nlc-3.589.101 (2026-10-19)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `5EA5C680C98B108479CA30E0CC0062C064C717D77057C1D937464DA545F2C88D` (archived with its PDB in `nlc_tools/builds/20261019_013604_5ea5c680`).
- **Status:** runtime pending. God mode (`g_god`) still fills the actor last-hit record (`CActorCondition::nlc_dry_hit`: bullet model, hit scale, immunity, would-be guard, no outfit wear, nothing applied), so the hit log works while testing in god mode.

## nlc-3.589.100 (2026-10-19)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C48329836629870EAF68584813EFEAB4D77938CD1F0F3BC9900AAC5C20B66FAD` (archived with its PDB in `nlc_tools/builds/20261019_010809_c4832983`).
- **Status:** runtime pending. Actor bullet damage model (`docs/damage_model/DESIGN_actor_damage_model.md` 3-4, 11-15).
- `[nlc_actor_damage]` (`xrGame/nlc_npc_damage.h`): with `enabled`, a suit with `bullet_protection_sect` takes bullets through `pen = max(p - A*cf*(1-k_ap), p*hit_fraction)`, `K = 1 - cov*(1 - (1 - F*cf)^fw_protection_exp)` lifted by `k_ap*ap_koeff_bypass`; `F` is the live `fire_wound_protection`, `cf = min(1, condition/cond_full)`. Head-part bones take coverage and armour from `nlc_set_head_cover` (the worn mask) and `bullet_head_scale` instead of the damage-table hit scale. Other hit types and suits without the key keep the original outfit path. `CEntityCondition::HitOutfitEffect` is virtual (overridden by `CActorCondition`).
- One-shot guard (`nlc_body_health.cpp`, `[actor_body_health] guard_*`): a head or body part above `guard_above` when a hit window opens (`guard_window_ms`, the pellets of one shot) cannot drop below its floor in that window, for the hit types in `guard_hit_types`; with the body-health option off it guards the single health pool. Missing keys = off.
- Lua (actor): `nlc_last_hit_raw/post/dealt/k/armour/bone/type/time/guarded/bullet_model()`, `nlc_set_head_cover(cov, armour)`, `nlc_head_cover()`; `bone_armour`/`bone_koeff`/`bone_hit_fraction`/`bone_protection_section` return the suit's bullet table when it has one.
- Stalker concussion: a concussion still running when the critical-wound stagger ends restarts its full window from there.

## nlc-3.589.99 (2026-10-18)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `69AB60E0B2B70DE1E936F31302F3AFDD55B16F7C19700090E046D1BA2D281FDF` (archived with its PDB in `nlc_tools/builds/20261018_063819_69ab60e0`).
- **Status:** runtime pending. NPC bullet damage model, phase 2 (`docs/damage_model/DESIGN_npc_damage_model.md` 14-15).
- `[nlc_npc_damage]` (`xrGame/nlc_npc_damage.h`): `apply_ap` (ammo `k_ap` reduces NPC bone armour, replaces the `APPLY_ARMOR_PIERCING_TO_NPC` define), `use_bone_koeff` (the bone-protection koeff column absorbs a share of the post-armour bullet power, `ap_koeff_bypass` lifts it by `k_ap`), `apply_ap_actor` (actor outfit armour and `k_ap`). Missing keys keep the old behaviour.
- Critical wound (stagger): `critical_wound_raw_part` (share of the pre-armour bullet power that also charges it), `critical_wound_keep_charge` (a full charge waits for suitable conditions instead of being dropped).
- Stalker head-hit concussion: a surviving head hit where armour stopped at least `nlc_concussion_min_absorb` of the bullet multiplies weapon dispersion by `nlc_concussion_disp_k` for `nlc_concussion_time` ms; `nlc_concussion_force_anim` plays the head critical-hit animation on a new concussion.
- Lua: `bone_armour(bone)`, `bone_koeff(bone)`, `bone_hit_fraction()`, `bone_protection_section()` (stalker profile, actor outfit).

## nlc-3.589.98 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `45E01248889FFACD1C28053505A8F45C0AE696D2FA68F4EAC9EB08AE3DF12B68` (archived with its PDB in `nlc_tools/builds/20261013_233846_45e01248`).
- **Status:** runtime pending. `.97` accepted overall (`xray_hawkl_13-10-26_23-22-37.log`: retreats 16-42 m, perch pounces follow "not seen" within 0.4 s); melee dodges still stalled (13 of 18).
- Cause: `CControlAnimationBase::select_animation` keeps an attack animation until it ends, so a dodge started mid-swing timed out before the run animation could start. A melee dodge decided mid-swing now starts its clock, start point and boost when the swing ends (`melee_dodge_swing_wait_ms`, 700; dropped as `dodge end (swing)` past that); log `dodge waited N ms for the swing`.

## nlc-3.589.97 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C371233E5D68C88BCF1C5E86E81FDE880C7088C99BADC62FB1436151FC93F4A1` (archived with its PDB in `nlc_tools/builds/20261013_231645_c371233e`).
- **Status:** runtime pending. From `xray_hawkl_13-10-26_22-55-20.log`: melee dodges still stalled in `.96` (41 steps, 0.33 m average) - the target lay 120-150 degrees off its heading while it faced the player; two perch strikes waited on "enemy not seen" with the player in plain view; pack retreats started at 6-20% health to cover points 1-3 m away.
- Melee dodge steps circle the player at its own distance (forward diagonal); a step needing more than `melee_dodge_max_turn` (100 degrees) or covering under `melee_dodge_min_clear` (60%) of its length is skipped.
- Perch spot: unseen for `pounce_perch_blind_ms` (400) but seen within `pounce_perch_blind_mem_ms` (5 s): pounces anyway; logs `perch pounce: enemy not seen (N deg up, ...)` and `perch pounce blind`.
- Dodge growl on its own sound channel (`eDodgeGrowl`).
- Retreat threshold floor `tac_recover_pack_min` (0.3); retreat points closer than `tac_recover_min_move` (6 m) are skipped (`recover: <src> point only N m away, looking farther`).

## nlc-3.589.96 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6542F557BFD0C1213E5996BFFD5299F59B3D674C2341BC3CC849F07DC5A1D474` (archived with its PDB in `nlc_tools/builds/20261013_225359_6542f557`).
- **Status:** runtime pending. `.95` dodges accepted overall (`xray_hawkl_13-10-26_22-40-24.log`); melee steps that switched sides stalled (28 of 48 under 0.3 m: a 180 degree turn eats the step).
- Melee dodge bursts keep one side (`melee_dodge_alternate = false`); a step that still switches side soon after the last one (blocked side, strafe) also backs off `melee_dodge_reverse_back` (1 m) so the turn is about 90 degrees; log `, reversal, backs off`.

## nlc-3.589.95 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F1DA679E1AAEF815325F46D3BB932B52861A665C8A84C8C8C326C0BC13A43640` (archived with its PDB in `nlc_tools/builds/20261013_223951_f1da679e`).
- **Status:** runtime pending. Bloodsucker dodge rework (`xray_hawkl_13-10-26_22-25-54.log`: small steps).

### NLC

- **Dodge:** step time from its length at run speed (+150 ms, `melee_dodge_max_ms` cap; a fixed 400 ms ran out after
  about 1 m from standstill), a start boost (`melee_dodge_start_k`); closing steps into swing range from the gap
  between swing and lunge range (`melee_dodge_close_range`), also while the player reloads; a counter-strike chance
  after a burst (`melee_dodge_counter`); a burst ends when the player stops aiming; the side goes against the player's
  strafe; a blocked side (wall) takes the other one; a growl on the first step (`melee_dodge_sound`); a `dodge end`
  log line with distance, angle around the player and duration.

## nlc-3.589.94 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D9291A54668CD45D2BC89D60D1BC3A45EB04D57CD07B7DCE6E33829948B4EE70` (archived with its PDB in `nlc_tools/builds/20261013_222506_d9291a54`).
- **Status:** runtime pending. After the `.93` test (`xray_hawkl_13-10-26_22-09-09.log`).

### NLC

- **Bloodsucker dodge:** a fixed step length (`melee_dodge_step` 2.2-2.8 m, the angle follows; an angle alone moved it
  1.6 m close in), at least `melee_dodge_min_ms`; no lunge for `melee_dodge_lunge_ms` after a step.
- **Hit and run:** shot with no other hiding point: a speed burst and an early zigzag switch (`tac_recover_shot_boost_*`).
- **Config:** the retreat zigzag, the blocked-retreat time, the pack radius and the dodge gap are keys now.

## nlc-3.589.93 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7D845120EC6984B6EC9C962ABC927F6DA0527EF46663AD1C364859F3285B4707` (archived with its PDB in `nlc_tools/builds/20261013_220456_7d845120`).
- **Status:** runtime pending. After the `.92` test (`xray_hawkl_13-10-26_21-47-32.log`).

### NLC

- **Bloodsucker perch:** 0.8 m or more above its ground point counts as a perch without the off-map reason (a 1.1 m
  rock was "accessible" by the 1.2 m rule; a weak one stood below biting).
- **Config:** invisible speed -20% (7.2 / 7.56 / 7.92); the run attack's second hit at 40% of the clip and +-0.7 rad
  (at 60% it landed after the run past the player); cats zigzag from 5 m with `zz_min_leg_k` 1.0.

## nlc-3.589.92 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0642698D602237C6554AD57BC3404F866889F9CF66F875DCD904F06ED3765C4E` (archived with its PDB in `nlc_tools/builds/20261013_214706_0642698d`).
- **Status:** runtime pending. After the `.91` test (`xray_hawkl_13-10-26_21-33-53.log`, crash).

### NLC

- **Crash fix:** a bloodsucker retreat closed its wounds with `ClearWounds()`, which deleted wounds that
  `CEntityAlive::m_BloodWounds` still pointed to (FATAL in `LL_GetBoneInstance` from `UpdateBloodDrops`, bone 1478).
  It uses the stock healing path `ChangeBleeding(1)` now.
- **Bloodsucker dodge:** also while charging in (attack run, `melee_dodge_range` 6 m; the run target override takes
  the step), also when the player's shots hit it; steps around the player at `melee_dodge_dist` (a step capped at
  the current distance went to 1 m of the player); faster and more often (cooldown 1.5 s, strong 3 steps).
- **Zigzag:** from 4 m (`zz_dist`, was 8: it stopped zigzagging 8-10 m out); cats from 6 m (attack jump).

## nlc-3.589.91 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `460876987FFEF6572C3EDC654A9EEFA3038126E23939AC7331669854B523CB15` (archived with its PDB in `nlc_tools/builds/20261013_211208_46087698`).
- **Status:** runtime pending. Bloodsucker toughness and tactics pass after tester feedback ("too easy").

### NLC

- **Mutants and anomalies:** the anomaly detector ran only at rest, so fights and retreats went through anomalies
  (Red Forest bloodsuckers died in them); `anomaly_detect_combat` keeps it on while there is an enemy, with a log line.
- **Zigzag variety (all species):** random leg angle (`zz_angle_rand`), fake legs (`zz_fake_chance`), speed bursts
  (`zz_boost_chance`), short pauses (`zz_pause_chance`) and an early switch when the crosshair is on it
  (`zz_aim_switch`); the fixed angle and rhythm were easy to lead.
- **Impact slow (all species, experiment):** health lost within `impact_slow_window_ms` above `impact_slow_damage`
  slows the monster briefly (`impact_slow_k`, `_k2`); 0 switches it off.
- **Bloodsucker hit and run:** earlier (45/55/65%), more often, back at 90%; a retreat finds its point through the
  ring, the cover finder, an ai-map walk (tunnels) or a straight line, and logs which; extra regeneration rolled per
  retreat, wounds closed; a retreat that makes no way ends in a fight; bolder with mates near; relentless when hurt
  and the retreat is on cooldown; a bait charges when the player reloads.
- **Bloodsucker perch pounce:** always at a reachable perch; a perch latch against flickers; it turns to face the
  player; the spot is re-picked after 1 s.
- **Bloodsucker melee dodge:** diagonal steps around the player while aimed at in melee range, sped up, with a turn
  boost (`melee_dodge_*`); the melee substate hands movement over (`nlc_melee_override`).
- **Bloodsucker grab:** camera turn 2-6 rad/s; the struggle counts at half while the camera still turns.
- **Bloodsucker breathing tell** while cloaked within 6 m (`cloak_breath_dist`, `Sound_Cloak_Breath`).
- **NPCs against a cloaked bloodsucker:** weapon dispersion x3 while invisible, x1.8 in x-ray (`npc_disp_k_*`, in
  `CAI_Stalker::GetWeaponAccuracy` next to the psy factor).
- **Config:** normal +5% and strong +10% speed; weak and normal `health_fire_wound_hit_part` 0.4 (was 0.5).
- **Scripts:** buckshot pellets reach the bloodsucker temple bonus (`sivol_bloodsucker_head.on_pellet`, per shot).

## nlc-3.589.90 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `685E3AD474AF5A79367A7B094F31498E2D543855A2FAEBE91F9FBA572266D7DB` (archived with its PDB in `nlc_tools/builds/20261013_191025_685e3ad4`).
- **Status:** runtime pending ( review fixes ).
- **Required game data:** `rain_patch_normal.ps`, `rain_apply_gloss.ps`, `ssfx_il.ps`.

### NLC

- Review: rain porosity / gloss packing safe in FP16; no NaN in the flashlight IL term; fog scattering not skipped
  while ground mist is on; HUD prefetch flag only for file names ending in `_hud`.

## nlc-3.589.89 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D97B4E39B3111E724DD57736F9B762F62B6094C41E3D19A8CEEAFC4A2C96FC85` (archived with its PDB in `nlc_tools/builds/20261013_185528_d97b4e39`).
- **Status:** runtime pending.
- **Required game data:** `ui_mm_opt_shaders.script`.

### NLC

- `ssfx_compare` is an on / off command ( the Shaders tab checkbox could not switch the integer command ).
- `ssfx_settings_version`: one-time migration of changed defaults for players who update ( grass slope 0.5, player
  grass bend radius 1.2 ), in `CRender::create`.

## nlc-3.589.88 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F981FB64611B1CB9A86BBD89655911D3B505939729B1719E5D97C719C886FB45` (archived with its PDB in `nlc_tools/builds/20261013_184136_f981fb64`).
- **Status:** runtime pending.

### NLC

- **HUD visuals in `prefetch_visuals_*`** ( NLC `prefetch_globals.ltx`, ~375 weapon `*_hud` models ) are prefetched as
  HUD visuals ( `CModelPool::Prefetch` ); they were loaded with world shaders and reused for the HUD, so many weapons
  had no HUD rain drops. `.87` `[hudvis]` diagnostic removed.

## nlc-3.589.87 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `55BB943798F4249CFAC0CA67341B57B58AD214F326960BDB246F4B8F921CB282` (archived with its PDB in `nlc_tools/builds/20261013_183047_55bb9437`).
- **Status:** diagnostic build.

### NLC

- `~ [hudvis]` log line per HUD model part ( shader, texture, compiled pixel shader ): HUD rain drops missing on some
  weapons.

## nlc-3.589.86 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `74C3A1464BB8CC81BBE7F558D680E3BC548E3087A9D4233A3183C56566372160` (archived with its PDB in `nlc_tools/builds/20261013_173701_74c3a146`).
- **Status:** runtime pending.
- **Required game data:** `ssfx_rain.ps`, `effects_rain.ps`, menu files.

### NLC

- `ssfx_look` default NLC; automatic sun shafts also for a higher sun ( weaker ), floor 0.06.
- Rain lit by the player's torch and by volumetric beams ( shader side, `ssfx_torch` constants ).

## nlc-3.589.85 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `006CC5819BDD6BB80CB641A2532C71E094C1DA258EFDF307EB6F8F737F41FC4A` (archived with its PDB in `nlc_tools/builds/20261013_170720_006cc581`).
- **Status:** runtime pending.
- **Required game data:** `ssfx_rain.s/.ps`, `effects_rain.s/.ps`, `img_corrections.h`, presets, menu files.

### NLC

- **Rain refraction buffer** ( `ssfx_rain_beams`, `SSFX_RAIN_PASS`, SSS 22 ): 1/8 HDR scene + volumetric light before
  the forward pass; rain no longer refracts the previous tone-mapped frame.
- **Look presets** ( `ssfx_look` Neutral / NLC / Cold / Classic ), `ssfx_contrast`, `ssfx_color_r/g/b` ( LDR grading in
  `img_corrections.h`, constants `ssfx_look`, `ssfx_color_balance` ).
- **Automatic sun shafts** ( `ssfx_sunshafts` ): floor for a low bright sun in `CEnvDescriptorMixer::lerp`.
- `ssfx_terrain_grass_slope` default 1 -> 0.5; light SSS slots keyed by `light::ssfx_uid`.

## nlc-3.589.84 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CFCBC75C214F4170DB5D81F07ABC204141635A8838ED87322A8ECFEE2D2748DC` (archived with its PDB in `nlc_tools/builds/20261013_054500_cfcbc75c`).
- **Status:** runtime pending (tuning + performance batch).
- **Required game data:** shaders ( `shadow.h`, `combine_1.ps`, `ssfx_il.ps`, `ssfx_mist.h`, `ssfx_extra.h`, `ssfx_fog_sun.h`,
  `ssfx_fog_scattering.ps`, `ssfx_water.ps`, `ssfx_ssr.s`, `ssfx_ssr_combine.ps`, `ssfx_volumetric.s`,
  `ssfx_volumetric_combine.ps`, `ssfx_sss_lights.ps`, `rain_patch_normal.ps`, `rain_apply_gloss.ps`,
  `settings_screenspace_FLORA.h`, HUD rain drops / watch files ), presets, menu files.

### NLC

- **Performance:** grass / tree colour variation behind `SSFX_FLORA_VARIATION` ( off on Minimum / Low ); light SSS
  passes skipped when their 4 slots are empty; SSR combined by blending into `rt_Generic_0` ( no scratch copy ); glass
  copy only after an SSR pass; fog scattering skipped without visible fog; sun SSS skipped at night; sun and spot
  volumetrics share one reduced target; volumetric spot fade only at reduced resolution, from the light's range edge.
- **New:** `ssfx_ao_direct` ( AO on direct light, default 0.3 ), `ssfx_ground_mist` ( `SSFX_GROUND_MIST`, default 0.5 ),
  constant `ssfx_extra2`. Defaults: `ssfx_cloud_shadows` 1, `ssfx_il_flashlight` 1 ( range 0 ~ 2 ).

## nlc-3.589.83 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A14ECCFD6DEBFD9869BDBD40506DD48BD320C496FD77D0F3ABDBAF02B8417267` (archived with its PDB in `nlc_tools/builds/20261013_041832_a14eccfd`).
- **Status:** runtime pending.
- **Required game data:** `combine_1.ps`.

### NLC

- **Wetness reset on same-level save loads** ( they skip `Load_GameSpecific_After` ): armed in
  `CALifeStorageManager::load` too.
- **Flashlight bounce:** normalised torch colour ( brightness = `ssfx_il_flashlight` ), shader multiplies by albedo.

## nlc-3.589.82 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A0A783CC9AFE0548E4A883FFC2A2C3363B29A7A94E1FF9EDAC493558D0A5D06F` (archived with its PDB in `nlc_tools/builds/20261013_035126_a0a783cc`).
- **Status:** runtime pending (`.81` test fixes).
- **Required game data:** `ssfx_il.ps`, `ssfx_il_blur.ps`, `combine_1.ps`, `screenspace_wind.h`,
  `deffer_terrain_high_flat.ps`, menu files.

### NLC

- **Flashlight indirect light** is gathered in the IL alpha and added as light in the torch colour ( was a multiplier
  of the ambient: nothing underground, sky-blue indoors ); `ssfx_il_flashlight` is now the strength ( default 1.1 ).
- **Cloud shadows** default 0.85.
- **Wetness reset log lines** ( `~ [wetness] ...` ) at level load, weather restore and reset.

## nlc-3.589.81 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E6F4E7B5C84F67C3324920232805F31F06C288FFDFCEA2F893F52949145CF5D1` (archived with its PDB in `nlc_tools/builds/20261013_031355_e6f4e7b5`).
- **Status:** runtime pending (`.80` test fixes, review fixes).
- **Required game data:** `ssfx_cloud_shadows.h`, `accum_sun_cascade0/2.ps`, `screenspace_wind.h`, `ssfx_il.ps`,
  `water_puddles.ps`, `effects_water_puddles.s`, `deffer_terrain_high_flat.ps`, `ssfx_ssr.ps`, `ssfx_water_ssr.ps`,
  `ssfx_ao.ps`, menu files.

### NLC

- **Wetness after a save load:** the weather script restores the saved weather with a forced `set_weather` some seconds
  after the level load; the first forced set inside a 120 s window re-arms the wetness reset ( `.79` / `.80` reset from
  the previous save's weather ).
- **Cloud shadows:** the cloud texture redirection no longer releases a reference it never took ( `surface_get` does
  not AddRef ); `ssfx_debug_clouds 1` debug view.
- **Flashlight indirect light** ( `ssfx_il_flashlight`, default 2 ): `CTorch` publishes the player's torch
  ( `IGame_Persistent::actor_torch` ), binder `ssfx_torch` ( view space ).
- **Review fixes:** SSS / water / SSR histories cleared when their pass resumes after skipped frames; SSFX histories
  reset on camera cuts ( with `ResetTemporalHistory` ).

## nlc-3.589.80 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `61D2F63FDA2DB90AE1BF00E442DDBA4A413F5CA3AC3D0F9760DB9686C324DC64` (archived with its PDB in `nlc_tools/builds/20261013_023139_61d2f63f`).
- **Status:** runtime pending (`.79` test fixes).
- **Required game data:** `accum_sun_cascade0.s`, `accum_sun_cascade2.s`, `screenspace_wind.h`, `water_puddles.ps`,
  `deffer_terrain_high_flat.ps`.

### NLC

- **Grass benders sized by the ground footprint** ( visual box xz half-extent, radius 0.25 ~ 1.5 m ); the bounding
  radius ( height included ) made boars push grass like an aura. Player bend radius default 2 -> 1.2 m
  ( `ssfx_int_grass_params_1.x` ).
- **Footstep ripples fade** over ~1.5 s after the walker stops ( was cut the same frame ).

## nlc-3.589.79 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6B00994FC890321F120C7BDCE24BC5D7BA54EA02DE35431261279958381004BC` (archived with its PDB in `nlc_tools/builds/20261013_015421_6b00994f`).
- **Status:** runtime pending (wetness fix, Build C extras).

### NLC

- **Wetness:** `wetness_factor` changes per second ( was per frame: soak / dry time depended on the FPS; defaults keep the
  100 FPS timing ) and restarts from the current weather after every level / save load ( a rainy save no longer leaves the
  next one wet ).
- **Grass benders sized by the creature** ( `CMovementManager::on_frame`: radius and strength from the bounding radius ).
- **Cloud shadows** ( `ssfx_cloud_shadows`, `SSFX_CLOUD_SHADOWS` ): the current weather's cloud textures, bound as
  `$user$ssfx_clouds0/1` every frame, projected along the sun in the sun cascades.
- **Footstep ripples** ( `ssfx_step_ripples`, `SSFX_STEP_RIPPLES`, `ssfx_steps` binder: player + nearest moving benders ).
- **Volumetric distance fade** ( spot lights, 20 -> 120 m, skipped beyond ).
- **Specular AA** ( `ssfx_spec_aa`, `SSFX_SPEC_AA` ) and **object motion blur** ( `ssfx_mblur_objects`, `SSFX_MBLUR_OBJECTS` ).
- SSS 23 temporal history reset on level load.

## nlc-3.589.78 (2026-10-13)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A21DE08CD950A3DEF650DB9CDA5B1596798EAD57C3DECAEE27556BD663EAC5E3` (archived with its PDB in `nlc_tools/builds/20261013_004518_a21de08c`).
- **Status:** runtime pending (SSS 23 Build C).
- **Required game data:** `screenspace_wind.h`, `combine_1.ps`, `ssfx_hmodel.h`, `ssfx_fog_sun.h`, `ssfx_extra.h`,
  `ogsr_bloom.ps/.s`, `ssfx_water.ps`, `ssfx_ssr.ps/.s`, `ssfx_ssr_combine.ps`, menu files, presets, anomaly configs.

### NLC

- **Water prepass:** camera matrices are set before the element ( binders such as `m_texgen` run at `set_Element` );
  `.77` traced the water reflections from the last drawn object's matrix ( shader workaround already deployed ).
- **`ssfx_extra` constant** ( x wind gusts, y HUD bloom, z sun-coloured fog, w specular occlusion; neutral with
  `ssfx_compare` ) and cvars `ssfx_wind_gusts`, `ssfx_bloom_hud`, `ssfx_fog_sun`, `ssfx_spec_occlusion`;
  macros `SSFX_WIND_GUSTS`, `SSFX_FOG_SUN` when the value is > 0 at game start.
- **`ssfx_ssr_resolution` 1 / 2:** SSS 23 SSR targets at full or half size ( `vid_restart` ).

## nlc-3.589.77 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AF1F470576390FE8F748A4C265B235C04216D52B5599F90EA5F23D8B286F552F` (archived with its PDB in `nlc_tools/builds/20261012_205227_af1f4705`).
- **Status:** runtime pending (SSS 23 Build B, `docs/SSS_UPGRADE_DESIGN.md`).
- **Required game data:** Build B shaders ( `ssfx_water*`, `ssfx_fog_scattering*`, `ssfx_volumetric*`, `ssfx_ssr*`,
  `ssfx_glass*`, `ssfx_tree_branch.h`, `deffer_tree_branch_aref_*`, overrides of `effects_water*.s`,
  `accum_volumetric_sun.ps`, `deffer_tree_branch_bump-hq.vs`, `deffer_base_aref_bump-hq.ps` ), textures
  `fx\ssfx_water_*`, `water\ssfx_water_perlin`, `fx\ssfx_glass_normal`, menu files.

### NLC

- **SSS 23 water:** water surfaces ( `effects_water*`, not puddles ) are flagged at shader creation
  ( `ShaderElement::flags.isWater` ) and collected per frame ( `R_dsgraph_structure::waterNodes` ). A reflection prepass
  draws them into reduced-size targets ( `ssfx_water_resolution` ), accumulates over frames and blurs; a 512x512 wave
  height target feeds the parallax waves. The surfaces still render in the normal graph with their own `.s`; their
  pixel shaders fall back to the OGSR `water.ps` when the feature is off. `ssfx_water_enable`, `ssfx_water_quality`,
  `ssfx_water_parallax` ( game restart ), `ssfx_water_blur`, `ssfx_water_reflection`.
- **Fog scattering:** `ssfx_fog_scattering` ( 0 = off ), HDR pass before bloom with its own 1/4 and 1/2 targets.
- **Volumetric lights at reduced resolution:** `ssfx_volumetric_resolution` 1-4 ( 1 = old full-resolution path ).
  Spot and sun volumetrics render into reduced targets without a depth buffer ( both shaders have no depth test ),
  combined with a depth-aware 4x4 filter ( `ssfx_volumetric_combine.ps` ).
- **SSR:** `ssfx_ssr_enable` ( game restart, needs `r_sslr_enable` ) replaces the OGSR SSR pass: reflected-point
  reprojection, disocclusion and HUD rejection, 16-bit history, gloss-based blur ( `ssfx_ssr_blur` ); `ssfx_ssr_dry`
  > 0 also reflects on dry glossy surfaces.
- **Glass:** `ssfx_glass_enable` ( game restart ) gives transparent `Model_EbB` glass ( not HUD ) refraction, chromatic
  aberration and fresnel ( `ssfx_glass` ).
- **Foliage:** with `ssfx_tree_variation` > 0 or `ssfx_foliage_mask` at game start, tree branches use their own pixel
  shaders ( `deffer_tree_branch_aref_*` ): always foliage, per-tree colour variation. `ssfx_foliage_mask 1` gives other
  alpha-tested surfaces ( fences, nets ) their own material instead of the foliage material.
- `ssfx_compare 1` also shows the old water, glass, SSR and full-resolution volumetrics, skips fog scattering and
  removes grass / tree colour variation and the foliage mask.

## nlc-3.589.76 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C33500C66E62B7185665EB840F9829D175FCB6DD9D1706CF74A460B4A0394783` (archived with its PDB in `nlc_tools/builds/20261012_195119_c33500c6`).
- **Status:** runtime pending (SSS 23 Build A menu fixes after the `.75` test).
- **Required game data:** as `.75` ( menu files changed: `ui_mm_opt.xml`, `ui_mm_opt_main.script`,
  `ui_mm_opt_shaders.script`, `ui_mm_opt_video_adv.script`, `ui_st_mm.xml` eng/rus ).

### NLC

- **`ssfx_compare` is session-only** ( `CCC_SsfxCompare`, never written to `user.ltx` ), so a forgotten comparison cannot
  hide the SSS 23 passes in later sessions.
- Menu ( game data ): the effect switches ( AO type/quality, indirect light, contact shadows ) moved into the Shaders
  panel and its Defaults button turns the effects on; option group renamed `mm_opt_video_shaders` because OGSR clears
  the `vid_restart` flag only for `mm_opt_video*` groups ( `.75` restarted the renderer on every Accept ).

## nlc-3.589.75 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `5112ACABCD1AC64AFFA3974C53BD314645EBD43C33D0AC4DE96A27F45558031B` (archived with its PDB in `nlc_tools/builds/20261012_193448_5112acab`).
- **Status:** runtime pending (SSS 23 Build A fixes after the first `.74` test).
- **Required game data:** as `.74`, plus `ui_mm_opt_video.script`, `ui_mm_opt_video_adv.script`.

### NLC

- **SSS 23 passes, session snapshot:** `.74` read the pass switches at every `vid_restart`, but a renderer restart does
  not recompile shaders, so passes enabled in the menu never reached the compiled `combine_1` / cascade shaders ( and a
  pass disabled in-session would have left the shaders sampling a released target ). The switches, quality levels and
  lamp shadows are now a snapshot taken once per game session ( `ssfx_features.h`, logged as `* [SSFX] session state` );
  they apply after a game restart. Resolution dividers still apply on `vid_restart`.
- **`ssfx_compare` ( 0/1 ):** skips all SSS 23 passes and makes their consumers neutral, without a restart, for
  screenshot and FPS comparison; history restarts when it is switched off.
- **`ssfx_sss_length` 0** turns screen-space shadows off ( range 0-2 ).

## nlc-3.589.74 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A85D465F88815A3D7E6A2FB7B7AF26D6ED6EAF40049A761A51A5D6E18195C5E5` (archived with its PDB in `nlc_tools/builds/20261012_184726_a85d465f`).
- **Status:** runtime pending (SSS 23 Build A, `docs/SSS_UPGRADE_DESIGN.md`).
- **Required game data:** `gamedata/shaders/r3/ssfx_*.{ps,s,h}`, `accum_base.ps`, `accum_sun_cascade0/2.{ps,s}`,
  `accum_spot.s`, `accum_omni.s`, `combine.s`, `combine_1.ps`, `combine_2_naa.ps`, `settings_screenspace_SSS.h`,
  `deffer_grass.{vs,ps}`, `settings_screenspace_FLORA.h`; options menu: `ui_mm_opt.xml`, `ui_mm_opt_shaders.script`,
  `ui_mm_opt_main.script`, `ui_st_mm.xml` ( eng/rus ); presets `rspec_*.ltx`.

### NLC

- **SSS 23 temporal passes ( `r4_rendertarget_phase_ssfx.cpp`, `ssfx_features.h` ):** ports of the Screen Space Shaders
  23 AO, indirect light and screen-space shadows as separate passes that reproject their previous result with the OGSR
  velocity buffer and reject it with a copy of the previous position buffer.
  - Sun screen-space shadows before sun accumulation ( `ssfx_sss_enable` ), read by the cascade shaders.
  - Light screen-space shadows for up to 8 shadowed spot/omni lights ( `ssfx_sss_lights` ), slot per light in
    `light::ssfx_sss_id`, read by `accum_base.ps` through the `ssfx_sss_id` constant.
  - AO as a new `r_ao_mode` token `st_ssfx_ao` at `ssfx_ao_resolution` ( 1-4 divider ), quality from `r2_ssao`.
  - Indirect light at `ssfx_il_resolution` ( 2-8 divider ) when `ssfx_indirect_light` is on; replaces the inline
    Update 14.5 IL.
  - HUD mask from the depth copy ( HUD drawn in `[0, 0.02]` depth ) instead of an extra HUD render pass.
  - Targets exist only for enabled passes; toggles and resolution/quality changes take effect on `vid_restart`
    ( `UIOptionsItem.cpp` list ). New commands: `ssfx_ao_resolution`, `ssfx_ao_intensity`, `ssfx_ao_radius`,
    `ssfx_il_resolution`, `ssfx_il_quality`, `ssfx_il_intensity`, `ssfx_sss_quality`, `ssfx_sss_lights`,
    `ssfx_sss_length`, `ssfx_flora_variation`.
- **Grass colour variation constant:** `ssfx_flora_variation` ( 0 = off ) bound for `deffer_grass.ps`; changes apply
  immediately.
- **Deterministic grass placement:** `CDetailManager::cache_Decompress` seeds a local `CRandom` per detail slot
  ( new `CRandom(u32 seed)` ). Placement no longer depends on decompression order or thread, so the same spot gets the
  same grass on every load.

## nlc-3.589.73 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B8C594361C9CC1A3CAE922C1A8CC20972CDD46E74AE04DCB3CD07C7C0CF0831F` (archived with its PDB in `nlc_tools/builds/20261012_014144_b8c59436`).
- **Status:** runtime pending.

### NLC

- **Actor shadow legs, rotation only:** the `.72` leg-bone callbacks copied the puppet's model-space bone matrices, so the
  actor mesh was pulled between joints of another rig and the boot soles stretched in the shadow. The callbacks now take
  the puppet bone's rotation relative to its parent and keep the actor bone's own local offset
  (`new = actor_parent x [puppet_local_rotation | actor_local_translation]`).

## nlc-3.589.72 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `495BB151F05F319CD56AF28D19C03F07DF695662DE080F970A860AFAEB3A2FD1` (archived with its PDB in `nlc_tools/builds/20261012_012649_495bb151`).
- **Status:** runtime pending (visible body / kick pass).
- **Required game data:** `gamedata/scripts/sivol/sivol_visible_body.script`, `sivol_kick.script`, `sivol_kick_configs.script`.

### NLC

- **Kick kills are ragdoll kills:** `CCharacterPhysicsSupport::KillHit` treats `eHitTypePhysicStrike` (used only by the
  actor's kick) like the pseudogiant stomp: no death animation. A death animation took 90 % of the impulse
  (`H.impulse *= 0.1`) and the body collapsed on the spot (tushkanos: about 1 m/s from a 250 impulse).
- **Actor shadow follows the visible body:** the visible-body puppet never reaches the shadow maps and the actor model's
  shadow (`g_actor_shadow`) had another animation set, so it desynced from the legs the player sees. While the script
  reports the puppet (`level.nlc_visible_body_active(active, id)`), bone callbacks on the actor model's eight leg bones
  copy the puppet's current model-space leg pose; the shadow is the actor's torso/arms/weapon on the visible legs. The
  callbacks are installed on demand, never replace another callback, and are removed when the puppet goes away.
  `g_actor_shadow_legs_from_body 0` disables it. The explicit puppet render and `g_actor_shadow_with_body` of `.70`/`.71`
  are gone.

## nlc-3.589.71 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1FCEEAAA622FA8879BC2310F54376AD04CEBF12A5FAD6542A536FDC0A4E326AA` (archived with its PDB in `nlc_tools/builds/20261012_010810_1fceeaaa`).
- **Status:** runtime pending (visible body / kick pass).
- **Required game data:** `gamedata/scripts/sivol/sivol_visible_body.script` (calls `level.nlc_visible_body_active(active, id)`).

### NLC

- **Visible-body shadow:** `level.nlc_visible_body_active` takes the puppet's object id. With `g_actor_shadow` on and the
  puppet shown, `CHUDManager::Render_Actor_Shadow` renders the puppet into the shadow maps in place of the actor model
  (the puppet did not reach them through the normal traversal, and the actor model's shadow desynced from the legs).
  `g_actor_shadow_with_body 1` keeps the actor model's shadow.

## nlc-3.589.70 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7D9ABC443163B8F69FDD7A3CC2FEEE891720DF318A45E82499823FE98A5177C1` (archived with its PDB in `nlc_tools/builds/20261012_005213_7d9abc44`).
- **Status:** runtime pending (visible body / kick pass).
- **Required game data:** `gamedata/scripts/sivol/sivol_visible_body.script` (calls `level.nlc_visible_body_active`).

### NLC

- **Actor shadow vs visible body:** `g_actor_shadow` renders the actor model, which has another animation set and sits
  behind the visible-body puppet, so its shadow doubled and desynced the puppet's own. The script reports the puppet through
  `level.nlc_visible_body_active(bool)`; while it is shown the actor model's shadow is skipped
  (`g_actor_shadow_with_body 1` restores both).
- **Stealth/burer ignore all body variants:** `nlc_stealth::is_visible_body` compared the section with `actor_legs`
  exactly, so the outfit variants (`actor_legs_<mesh>`) were treated as ordinary monsters; it matches the prefix now.

## nlc-3.589.69 (2026-10-12)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4111D70FF47050B490C4EC56BC92C7903266F626C6A3C55D405ABCA5A428A3AE` (archived with its PDB in `nlc_tools/builds/20261012_003546_4111d70f`).
- **Status:** runtime pending (visible body / kick pass).
- **Required game data:** `gamedata/scripts/sivol/sivol_visible_body.script`, `sivol_kick.script`, `sivol_kick_configs.script`
  (all three feature-detect the new bindings and keep a fallback on older exes).

### NLC

- **`game_object:nlc_set_npc_transform(pos, dir)`:** position and heading of a script-driven monster in one call
  (`script_game_object2.cpp`). `set_npc_position` keeps the rotation and the heading otherwise comes from the look action,
  which the AI processes only in its 100-250 ms schedule tick, so the visible-body puppet slid to its position first and
  turned later. The heading is written into XFORM, `movement().m_body` and the monster direction controls
  (`CControlDirection::nlc_force_heading`) so `update_frame()` does not lerp it back.
- **`game_object:nlc_push(dir, speed, up)`:** sets the velocity of a living character directly (the burer's
  `CBurer::nlc_push`, without the actor hold). ApplyImpulse on a character is cancelled by the ground controller within a
  few steps. Used by the kick for tushkanos (`push_speed`/`push_up` in `sivol_kick_configs.script`).
- **`game_object:nlc_set_cycle_speed(scale)`:** playback speed of the running (non-FX) cycles as a multiple of their
  authored motion-def speed; the visible body scales walk/run/sprint clips by the measured speed.

## nlc-3.589.68 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0F0A5396657BC6195622CBCC4E809753EABC69B899841BD16F071419F5A6F64C` (archived with its PDB in `nlc_tools/builds/20261011_212245_0f0a5396`).
- **Status:** runtime pending (`docs/BLOOD_POOLS.md`).
- **Required game data:** `gamedata/shaders/r3/effects_wallmark_blood_soft.{s,ps}` (without the `.s` the blood marks
  cannot be created), `gamedata/config/misc/blood_pool_surfaces.ltx`, `gamedata/scripts/sivol/sivol_blood_pools.script`,
  `gamedata/scripts/se/se_monster.script` (extra saved string per monster).

### NLC

- **Soft-ground blood:** blood wallmarks (`wm_blood_*`, pools, splats, drops) use a second shader on earth/grass/sand:
  the blood is multiplied into the ground colour (texture shows through, no gloss). The class comes from the hit
  material name (`CGameMtlLibrary::NLCSoftSurface`, `misclood_pool_surfaces.ltx`); `bpm mtl` lists the materials.
- **Rain wash-off:** open-air pools (upward ray at stamp time) fade gradually while it rains
  (`ps_wm_wash_seconds`, default 240 s of full rain; `bpm wash <s>`). A washed pool leaves an empty marker so the
  script's refresh cannot bring it back; it returns after a reload.
- **Faint old stains:** `bpm` argument `faint` takes a share of the opacity away for good; owner ids go up to 16777215
  (one per pool of a corpse).

## nlc-3.589.67 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `BD24EE72D01CF83ABE54457726B58B1C7135C874CCBA1A7E3E4D7EE4E3D2A1FA` (archived with its PDB in `nlc_tools/builds/20261011_192548_bd24ee72`).
- **Status:** runtime pending (`docs/BLOOD_POOLS.md` section 6). Build `.66` (giant buff, high-jump AI fix) has no entry here.
- **Required game data:** `gamedata/scripts/sivol/sivol_blood_pools.script`, `gamedata/shaders/r3/effects_wallmark_blood.ps`
  (loose override: texture-window mask, drying tint), `gamedata/textures/wm/wm_blood_pool_*.dds` (mip chains).

### NLC

- **Static wallmark parameters (`wm_static_params`, `IRender_interface::add_StaticWallmark` overload):** per-mark life
  (overrides `r__wallmark_ttl`; the mark stays solid and fades over the last quarter), spread time, drying tint, age,
  explicit rotation and an owner id. A mark with an owner replaces that owner's earlier mark in any slot and keeps its age;
  owned marks never merge by the 2 cm position test. Vanilla callers are unchanged.
- **`bpm x y z dist size [tex [life [grow [rot_deg [owner [dry [age]]]]]]]`:** drives the above. Spreading no longer
  rebuilds the geometry: it is built once at full size and `static_wm_render` shrinks the texture window per frame.
  Inputs are clamped; bad arguments are counted (`last_reason=9`).
- **`ps_wm_rotfix` now defaults to 0:** blood pools pass an explicit rotation, so bullet holes and splats get their vanilla
  random rotation back (`bpm rot 1` still forces the fixed one).
- **`CWallmarksEngine::Render`:** slots without marks no longer lock the vertex buffer (twice per slot per frame).
- **Blood pools script:** corpse-driven (restored after load, refreshed while the player is near, moved with the body,
  amount from the hits taken, no pool for fire/shock/radiation/psy deaths); see `docs/BLOOD_POOLS.md`.

## nlc-3.589.65 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `61A1737E3239F6C95BDE6D54017CBF3EA0BC3D34C98315AFF4BA5CEC8B0D7EAC` (archived with its PDB in `nlc_tools/builds/20261011_184422_61a1737e`).
- **Status:** runtime pending.

### NLC

- **Explosion blame (stock bug):** `CExplosiveItem::Hit` tested `Initiator() == u16(-1)`, which never holds, so a shot
  canister / gas cylinder (`amk_kanistra`, `amk_ballon`, explosive barrels) credited nobody and friendly NPCs could be
  killed unpunished. It now records whoever set it off; `CExplosive::nlc_blame` passes the owner of a hitting
  explosive on, so chains (shot canister -> grenade) blame the first shooter (also in `CGrenade::Hit`).

## nlc-3.589.64 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `36CFB24A2FE97AFD6F992DD52CE6E471635D1DB7EDC21539B08014968F0A7A8E` (archived with its PDB in `nlc_tools/builds/20261011_174621_36cfb24a`).
- **Status:** runtime pending (`docs/BURER_REDESIGN.md` 5.21).

### NLC

- **Burer grudge hunt:** with no peek point nearby it walks toward the enemy's last known position, stopping 8 m short
  (`move search`); it stood still behind a large rock before.

## nlc-3.589.63 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8D3C5E6CE0CFA03A8F8D8C40D4B51DE9E09A35A15A674F4E2E026CAA4CC0250E` (archived with its PDB in `nlc_tools/builds/20261011_173347_8d3c5e6c`).
- **Status:** runtime pending. After the `.62` tests (`docs/BURER_REDESIGN.md` 5.20).

### NLC

- **Burer puppet gun:** a gun is thrown only when empty, at the actor, in sight (a loaded gun or one landing at a
  stalker re-armed the enemy); put down after `nlc_puppet_blind_ms` without a shot or line of fire.
- **Burer tele:** at the end, held objects are thrown only at an enemy in sight; guns thrown faster
  (`nlc_tele_weapon_speed_k`); every telekinetic throw flies without air drag (`CTelekineticObject::fire_t`).
- **Barricade:** spring gain and acceleration per object (`CTelekineticObject::m_nlc_gain`, `nlc_barricade_gain` /
  `_accel`); faster broad-side turn.
- **Grudge:** `grudge: hunting` diagnostic.

## nlc-3.589.62 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E7B4CF256436F00295C809FD8B6E1982E558F31A7FB7A14A38A44D4B159D773D` (archived with its PDB in `nlc_tools/builds/20261011_152135_e7b4cf25`).
- **Status:** runtime pending. Spare pistol for disarmed stalkers (`docs/BURER_REDESIGN.md` 5.19).

### NLC

- **Burer NPC disarm:** a stalker without another gun it can fire gets a worn spare pistol and a box at the disarm
  (`nlc_npc_disarm_spare*`, `CBurer::nlc_npc_give_spare`); with a spare configured every main-gun stalker can be disarmed.

## nlc-3.589.61 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `133A6B8E226A7160372421DA4420D5A5F2A5032F507F5DEBA1292C17D3F91B15` (archived with its PDB in `nlc_tools/builds/20261011_150322_133a6b8e`).
- **Status:** runtime pending. Fixes from the review of the burer redesign (`docs/BURER_REDESIGN.md` 5.17-5.18).

### NLC

- **Crash fix:** `CExplosiveRocket::net_Relcase` clears a raw owner that is being destroyed (caught / puppet rounds).
- **Burer:** an interrupted tactical move ends its bookkeeping (`critical_finalize`); objects held by any burer are
  skipped by every search (`CBurer::nlc_held_by_any`); gaze effect switched off on `net_Destroy`; launchers are not
  disarmed; `m_nlc_busy` reset outside the attack state.
- **Performance:** failed tactical picks retried after 750 ms; round scan every 150 ms; barricade extents every 100 ms.
- `Grenade.h` default of `m_nlc_detonation_explosion_hit` matches `Load` (5).

## nlc-3.589.60 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D0C73EE29F65878F77619710BE5F9A980CC579A03A4555302613B540AD828D19` (archived with its PDB in `nlc_tools/builds/20261011_050830_d0c73ee2`).
- **Status:** runtime pending. Sidearms, grudge, tells, hospital guns (`docs/BURER_REDESIGN.md` 5.16).

### NLC

- **Burer NPC disarm:** only stalkers left with another usable gun (`nlc_npc_disarm_need_sidearm`).
- **Burer grudge** (`nlc_grudge_ms`): the enemy that hurt it stays pinned in memory; it peeks for a line of sight.
- **Burer overwatch:** settle time after arriving, no points under 3 m.
- **Burer shield catch tell:** flare at every caught bullet before the volley, faster glow pulse near the shield's end.

## nlc-3.589.59 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `53DF1355A180445C4E566BB688817744883F6B4D6CF74143CD9D88DC93D21CB8` (archived with its PDB in `nlc_tools/builds/20261011_041056_53df1355`).
- **Status:** runtime pending. Burers vs stalkers (`docs/BURER_REDESIGN.md` 5.15).

### NLC

- **Burer tele:** no guns lifted or thrown while fighting a stalker (`CBurer::nlc_tele_skip`); cooldown also on
  `critical_finalize` (a tele cut short by damage restarted every few frames); empty object searches throttled.
- **Burer NPC disarm:** timing (magazine share, not reloading), gun flung toward the burer and locked for pickup, short
  seize delay for it, weapons-left log; stalkers aiming at the burer fill the threat meter.
- **Burer shield catch:** the shield's bullet glow replayed at each caught bullet (`nlc_catch_glow`).
- **Burer:** overwatch ring from the enemy's position; a grenade held 4 s is thrown at a target from 5 m.

## nlc-3.589.58 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C3450A98850DF81A16CEAA65ED149D038D06CDC28415BFC973AD272CB75FEF0D` (archived with its PDB in `nlc_tools/builds/20261011_025201_c3450a98`).
- **Status:** runtime pending. After the `.57` test (`docs/BURER_REDESIGN.md` 5.14).

### NLC

- **Crash fix (stock):** `CUISequencer` forwarded input to the receiver stored at its start; a tutorial started during
  `demo_record` crashed in `IR_OnKeyboardHold` once the demo recorder was gone. It now forwards only while that
  receiver is still on the input stack (`CInput::nlc_has_receiver`).
- **Burer push:** the character is woken before the velocity is set (a standing actor's sleeping body ignored it);
  logs read the real body velocity.
- **Burer barricade:** height from the physics shell's extents (a corpse's bind-pose box lifted it above the burer);
  `barricade hold` log of bottom / top height.
- **Burer:** no stare window during a tactical move; god mode logged when it skips the stamina attack.

## nlc-3.589.57 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7F94708B6E4FCFBD680E6A306EE5271916269386C7917ADFF068EED4725404B7` (archived with its PDB in `nlc_tools/builds/20261011_023939_7f94708b`).
- **Status:** runtime pending. Burer pass 5 (`docs/BURER_REDESIGN.md` 5.13).

### NLC

- **Burer barricade fit:** box centre at chest height over the ground under the post, lowest point >= 0.2 m, broad side
  to the enemy (`CTelekineticObject::m_nlc_axis` / `m_nlc_axis_twoway` / turn rate), effort tremor; experimental
  one-bone grip for corpses (`m_nlc_grip`, `nlc_barricade_grip`).
- **Gravi push** the frame after the hit, away from the burer; push velocity logs.
- **NPC disarm** state (stalkers aiming a main weapon at the burer), lead for any moving target, puppet-gun taker log.
- **Grenade snatch** (`CGrenade::nlc_snatch_arm`): the actor's grenade is dropped, armed and held by the burer.
- **Shield bullet catch:** blocked bullets held and returned through the bullet manager, dropped on a break.
- **Pull** state against an elevated enemy; **elevation** tracking with a memory pin and overwatch / siege-hide moves.
- **Gaze meter** with a stare-window state, forcing the stock anti-aim stamina attack; script effects
  (`bind_monster.burer_gaze`); the script stare is removed.

## nlc-3.589.56 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1BEFB583DD0EFD3F0402CAC5AC4A90EE629A938D90DBBE1F877767B6D9171B1C` (archived with its PDB in `nlc_tools/builds/20261011_005924_1befb583`).
- **Status:** runtime pending. After the `.55` test (`docs/BURER_REDESIGN.md` 5.11).

### NLC

- **Burer barricade:** dropped only after 2 s beyond `nlc_barricade_leash` from its post (a corpse pulled in from 6-10 m
  was dropped at once), held object speed `nlc_barricade_speed` 9 m/s (5 could not keep up with a running burer).
- **Puppet gun:** keep-away moves at most once a second; seize log shows launcher rounds and the attached round object.

## nlc-3.589.55 (2026-10-11)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `ABAFDDB2ACDFEAD8536B1B1554326005838D9CC546DCC11C7F992188DDDBACFE` (archived with its PDB in `nlc_tools/builds/20261011_003936_abafddb2`).
- **Status:** runtime pending. After the `.54` test (`docs/BURER_REDESIGN.md` 5.10).

### NLC

- **Telekinetic spring steering** (`CTelekineticObject::nlc_steer`, `m_nlc_max_accel`): eased moves and turns.
- **Burer puppet gun:** one flow for both gun modes (launcher mode switched to the rifle at the seize); launched round's
  owner = the gun (it exploded on its own launcher); capped jams with sounds and a 3 s unjam
  (`CWeaponMagazined::nlc_puppet_shot(..., jam_cap)`, `nlc_puppet_sound`); hover points kept 2.5 s, moved after 0.6 s
  without a line of fire, rising first.
- **Burer barricade** as a free action in its own container (`nlc_barricade_mode` 1 / 2); own gravi / repulse skip
  objects it holds.
- **Knockback:** gravi hit pushes (`nlc_gravi_push_*`), repulse falloff / hold keys, shared `CBurer::nlc_push` with a
  displacement log.

## nlc-3.589.54 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F52C7AF20ABB6D40BA7BCAC3BAA8574FD0AD15C516B80C09054305A1ADDB9852` (archived with its PDB in `nlc_tools/builds/20261010_230618_f52c7af2`).
- **Status:** runtime pending. After the `.53` test and crash (`docs/BURER_REDESIGN.md` 5.9).

### NLC

- **Crash fix:** `CPHSimpleCharacter::HitCallback` looks the touched object's callback up again by id instead of
  returning the pointer cached at contact time (a telekinetic re-throw, a release or the object's destruction freed
  it before `CPHMovementControl::Calculate` called it: access violation in `Calculate`, line 168).
- **Burer puppet UBGL:** works in launcher mode (round first, then `PerformSwitchGL` to the rifle) and in rifle mode;
  retried until the target is `nlc_puppet_ubgl_min_dist` away (was spent silently when closer).
- **Puppet gun:** stronger two-wave bob, vertical bounce per shot.

## nlc-3.589.53 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `0F41710BC4CA6416E4EA202D3076BB258B4D02566B8290F7C3EA94A9751660E4` (archived with its PDB in `nlc_tools/builds/20261010_225057_0f41710b`).
- **Status:** runtime pending. Burer round after the `.52` test (`docs/BURER_REDESIGN.md` 5.8).

### NLC

- **Burer puppet gun:** UBGL rifles qualify (only RPG-7 / RG-6 excluded); wobble, tumble, overshoot, sag, pre-burst
  lean; one underbarrel round after 6-8 s (`CWeaponMagazinedWGrenade::nlc_puppet_launch`).
- **Burer shield:** strain in health (`nlc_shield_strain_hp`), graded leak, break reaction (psi pulse, cover, wrench);
  passive deflection (`nlc_deflect_chance`). `CEntityCondition::nlc_health_hit_part`.
- **Burer round counter:** VOG / RPG rounds caught, held and returned (`CCustomRocket::nlc_fuse_pause / nlc_set_owner`,
  `CExplosiveRocket::nlc_clear_safe_dist`).
- **Burer brain:** move arrival handled on completion (holds now stick), cover retry, peek only when ready, straight
  advance after a failed cover advance. Eased camera wrench with pitch, overshoot and shake.

## nlc-3.589.52 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1CB7ACD29959D4830B5259FEB85AD3CB17F73C574926F1EE113E92CA51D20E90` (archived with its PDB in `nlc_tools/builds/20261010_220324_1cb7acd2`).
- **Status:** runtime pending. Burer passes 2-4 combined (`docs/BURER_REDESIGN.md` 5.7).

### NLC

- **Burer puppet gun:** loaded guns lying around are raised, steered, aimed and fired at the enemy
  (`CWeaponMagazined::nlc_puppet_shot`, shots credited to the burer via `CWeapon::m_nlc_shot_owner`); thrown when
  empty or jammed. Held items cannot be taken (`CInventoryItem::m_nlc_tele_held`, lock after release).
- **Telekinetic steering:** `CTelekineticObject::nlc_steer` (target point + barrel axis), `CTelekinesis::find_object`.
- **Burer defenses:** threat meter (crosshair on the burer) raises the shield without a state change; shield strain;
  camera wrench for strong / hos; a size-checked barricade object (or an allowed corpse) held in front while it
  channels tele.
- **Burer brain:** health phases, `eStateBurerAttack_Tactical` cover / advance / peek moves, gravi only along a clear
  line, tele vs NPC enemies.
- New file `xrGame/ai/monsters/burer/burer_nlc.cpp` (project updated).

## nlc-3.589.51 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `ACBA64D93D183AC430AC2AE12EF2D9E39506B1B23F868549C860DF5691D9E64A` (archived with its PDB in `nlc_tools/builds/20261010_212836_acba64d9`).
- **Status:** runtime pending. Burer pass 1 round 5 (`xray_hawkl_10-10-26_21-11-16.log`, `docs/BURER_REDESIGN.md` 5.6).

### NLC

- **Eaten grenades fixed:** a throw interrupted after release left `CGrenade::m_thrown` set and `Throw` skipped every
  later throw; any state change after release now runs the `eThrowEnd` cleanup (`nlc_finish_thrown`).
- **Thrown inventory items hurt:** `CPhysicsShellHolder` stores a collision-hit callback by default (was a no-op).
- **Burer repulse** sets the target's velocity (`nlc_repulse_push_*`) instead of `ApplyImpulse`, which the character
  controller turns downward or cancels; **burer tele** pauses `nlc_tele_cooldown` between tele states.

## nlc-3.589.50 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `3EEE07B9BA8EDB5C4197018974B80922CC3CA10BDD10827D5B0B14A9C1164D13` (archived with its PDB in `nlc_tools/builds/20261010_211021_3eee07b9`).
- **Status:** runtime pending. Burer pass 1 round 4 after the `.49` test (`xray_hawkl_10-10-26_20-51-18.log`, `docs/BURER_REDESIGN.md` 5.5).

### NLC

- **Burer gravi:** inventory items (a just-disarmed gun) get `nlc_gravi_item_impulse` x mass instead of
  `Gravi_Impulse_To_Objects`; no wave within `nlc_gravi_after_disarm_ms` of any burer disarm
  (`bind_monster.burer_disarm_age`).
- **Grenades:** explosion detonation threshold default 0.5 -> 5 (`nlc_detonation_explosion_hit`); the burer's own
  thrown-back grenade set off the next held one from about 12 m.
- **Diagnostics:** `top state` lines from `CStateManagerBurer`; `~ [grenade]` lines for the actor's grenade
  states, throw and release (same `nlc_burer_debug` switch).

## nlc-3.589.49 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6418EF03812E6E837CC3B703AD56C1C1823208C5FED6926A4DB44D8A0975A041` (archived with its PDB in `nlc_tools/builds/20261010_204831_6418ef03`).
- **Status:** runtime pending. Burer pass 1 round 3 after the `.48` test (`xray_hawkl_10-10-26_20-32-40.log`, `docs/BURER_REDESIGN.md` 5.4).

### NLC

- **Grenades detonate on hits:** any parentless grenade that is not exploding yet explodes when a bullet hits it
  (`nlc_detonate_by_bullet`, default true) or an explosion hits it with at least `nlc_detonation_explosion_hit` (0.5);
  the shooter / blast source is the initiator. Stock tested `CExplosive::Initiator() == u16(-1)`, which never holds.
- **Burer gravi wave** no longer shoves grenades (500 x mass launched thrown grenades out of sight: the "vanishing"
  grenades near an aggroed burer).
- **Tele damage on bone pieces:** `CPhysicsSkeletonObject` (`ph_skeleton_object`) owns a collision-hit callback slot;
  `nlc_tele_set_hit_callback` attaches to any object that keeps it (read back, freed otherwise).
- **Burer repulse** skips the visible-body helper (`actor_legs`); stronger push in `m_burer.ltx`.
- `tele end` logged once per tele state.

## nlc-3.589.48 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `10E577E3CE618F82B83B711351A22EDD302DB72733D056604B60BC7357E1B953` (archived with its PDB in `nlc_tools/builds/20261010_203122_10e577e3`).
- **Status:** runtime pending. Burer pass 1 round 2 after the user's `.47` test (`docs/BURER_REDESIGN.md` 5.3).

### NLC

- **Burer grenades:** `nlc_grenade_fuse_extra_ms` (airburst fuse = flight + 100 ms + extra; 1500 in `m_burer.ltx`);
  hold time from `nlc_grenade_min_hold_ms` (2000 in the config).
- **Burer repulse push:** `nlc_repulse_impulse` is now x the target's movement mass (the first version passed a raw 300
  to `ApplyImpulse`, about 1/140 of the stock controller pull), plus `nlc_repulse_lift`.
- **Burer diagnostics:** `nlc_burer_debug` enables `~ [burer]` lines (attack states, tele, gravi, shield, anti-aim,
  grenades, repulse, scan).

## nlc-3.589.47 (2026-10-10)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `627C82A9C148F15A11C9B3508C145D26D3457555C0A9935F6C73363E87E4AD17` (archived with its PDB in `nlc_tools/builds/20261010_193131_627c82a9`).
- **Status:** runtime pending. Burer pass 1 (`docs/BURER_REDESIGN.md` 5.2).

### NLC

- **Burer tele throws hurt:** the poltergeist's collision-damage callback (`SCollisionHitCallback`) moved to the shared
  `ai/monsters/telekinesis_hit_callback.h` (poltergeist unchanged); burer throws attach it with a mass-scaled hit
  (`nlc_tele_damage_min/max`, `nlc_tele_damage_mass_min/max`, props only, expires 3 s after the throw), lead a moving
  actor (`nlc_tele_lead`), and a kept object is only thrown along a clear path to the head. Slower throws via
  `tele_fly_velocity` in `m_burer.ltx`.
- **Burer grenade catch:** own telekinesis container in `CBurer`, active in every state (`HandleGrenades` removed
  from the tele state). Catches live grenades (`nlc_grenade_*`), pauses the fuse (`CMissile::nlc_fuse_pause/resume`),
  stops them dead, holds them (`CGrenade::m_nlc_tele_held`: not takeable), throws them back at the thrower or the
  enemy when visible and at least `nlc_grenade_safe_dist` away, fuse set to the flight time (`nlc_grenade_airburst`),
  initiator = the burer. A held grenade explodes when shot (initiator = the shooter). Death/destroy drops held
  grenades with their stored fuse.
- **Burer repulse:** new attack substate `eStateBurerAttack_Repulse` (before gravi): springboard blast within
  `nlc_repulse_radius` when the enemy is close (`nlc_repulse_*`): strike hit + push (movement-control impulse) on
  entities, radial impulse on props and bodies, `bind_monster.burer_repulse_actor` raises the camera inertia floor.
- **Burer scan feedback:** the old `scan_sound` + `scan_effector_section` play when the M2 psy sense level crosses
  `nlc_sense_notice` (`nlc_scan_fx`, `nlc_scan_fx_cooldown`; one burer at a time).
- **Burer disarm grace:** `CBurer::StaminaHit` asks `bind_monster.burer_disarm_allowed` before a weapon drop and
  reports it with `bind_monster.burer_on_disarm` (`nlc_disarm_grace`), shared with the script stare.

### Required game data

- `gamedata/config/creatures/m_burer.ltx` (new keys, head 1.5 / neck 1.2),
  `gamedata/scripts/binders/bind_monster.script` (stare keys, shared disarm grace, repulse camera hook, unload roll
  removed). The script functions are optional for the exe (missing functors are skipped).

## nlc-3.589.46 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D17BB1BDB6E088D51144D8465CE8B2F0E6E90533A190646297A3D306850B2639` (archived with its PDB in `nlc_tools/builds/20261008_184236_d17bb1bd`).
- **Status:** runtime pending. Design after the `.45` test (`xray_hawkl_08-10-26_18-25-29.log`, open ground).

### NLC

- **Perch:** a perch counts after the enemy stood 0.4 m or more above its ground point for `pounce_perch_hold_ms`, not
  jumping, and off the ai-map as the siege sees it (weak ones "perch" pounced on flat ground at a jumping player).
- **Pair:** `tac_pair_rank` (strong 2, normal 1): the highest rank baits, so a normal + weak pair forms too. The
  flanker moves cloaked on an arc (`tac_flank_arc_dist`) until `tac_flank_arc_angle` off the player's view, then
  strikes when the player watches the bait or after `tac_flank_wait_ms` (`tac_flank_arc_max_ms` cap). The bait makes
  mock charges (`tac_bait_mock`), roars when the flanker strikes and charges for real once the flanker is within
  `tac_bait_sync_dist` (3 s cap). Both charged at once from the front before (the flanker struck 0.2 s into its stalk).
- **Open ground:** `cloak_counts_hidden`: cloaked beyond the x-ray radius and outside the view cone counts as hidden
  (siege, stalk, feint, hit and run found no cover in a field); hit and run runs zigzag legs while watched
  (`tac_recover_zz`); a feint aimed at vanishes sideways (`tac_feint_lateral`).

## nlc-3.589.45 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `879DD54560C94C78B5BFBF0E7EDC6A0A20E6B93FA9B0B1B482575BB69745EAE8` (archived with its PDB in `nlc_tools/builds/20261008_182500_879dd545`).
- **Status:** runtime pending. After the `.44` test (`xray_hawkl_08-10-26_18-12-38.log`); the relaunch fixed the
  standing pounces (Runtime accepted).

### NLC

- **Bait:** starts only beyond `tac_bait_dist` (it entered at 2-3 m in melee and stopped for 0.2 s, again and again);
  in place it walks slowly at the player (`tac_bait_advance`) instead of standing until its time ran out.

## nlc-3.589.44 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `2B56763F9A336785A4990E8696766B02C2129BEC51E0B7E026FFB2D11A29DBF8` (archived with its PDB in `nlc_tools/builds/20261008_165525_2b56763f`).
- **Status:** runtime pending. After the `.43` test (`xray_hawkl_08-10-26_16-44-30.log`).

### NLC

- **Pounce relaunch:** "on the ground" is less than half the expected flight progress, checked from 120 ms through the
  first half of the jump; the jump measures from the relaunch point (a jump started at a run kept the run's momentum,
  passed the fixed 0.5 m test and still died, moved 0.5 m).
- **Config:** `jump_max_height` 4.0 (a perch seen from a dip is 3.2-3.4 m to the target centre: "jump not possible"),
  `pounce_perch_block_ms` 8 s (a blocked perch strike left it holding a visible fallback beside the rock).

## nlc-3.589.43 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `49741AC1102173306FC4E7CA3493EA3769F2245FC212144D3DD4D3ECCF9F2679` (archived with its PDB in `nlc_tools/builds/20261008_164043_49741ac1`).
- **Status:** runtime pending. After the `.42` test (`xray_hawkl_08-10-26_16-28-12.log`).

### NLC

- **Pounce:** "baby jumps" also at the stock factor (moved 0.2-0.6 m, flat and perch, at random): the character kept its
  ground contact over the launch step, took ground control back and the speed limit ate the jump velocity.
  `CControlJump::update_frame` launches a jump that is still on the ground 120 ms after its start again, at most twice
  (species with an NLC jump only).
- **Perch strike:** the spot is chosen out of 12 directions around the enemy, preferring its back and sides (away
  from its view) over a long way around.

## nlc-3.589.42 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `D7E1D3CA141E85A1D18E6404D889F41EBF2158C27B4C05E7D6205D40C4FA3531` (archived with its PDB in `nlc_tools/builds/20261008_162742_d7e1d3ca`).
- **Status:** runtime pending. After the `.41` test (`xray_hawkl_08-10-26_16-17-02.log`).

### NLC

- **Flat pounce:** still died in place at `pounce_flat_factor` 1.9 although the takeoff passed 6 m/s upward (the target
  is the enemy's centre, ~1 m up); 3 of 4 failed, every flat pounce at the stock factor flew. Config: factor 0
  (= `jump_factor`); the engine jump cannot launch that flat and fast.
- **Pounce:** the sight gate also accepts the visual memory's "visible now" (it waited 2 m from a visible player:
  "visible right now" flickers between vision updates).

## nlc-3.589.41 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `890DD254CA9B59C6E1BEB65F695AA55A28D8F5BA96F3F6915646FB0554400DC3` (archived with its PDB in `nlc_tools/builds/20261008_161632_890dd254`).
- **Status:** runtime pending. After the `.40` test.

### NLC

- **Flat pounce:** with `pounce_flat_factor` 1.9 the takeoff was too flat: the character stayed in ground contact,
  regained ground control and the pounce died in place (the running-attack clip played standing, "moved 0.3 m").
  `CControlJump::calculate_jump_time` lowers a forced factor until the takeoff is at least `nlc_jump_min_vy()` upward
  (bloodsucker `pounce_min_vy` 6 m/s; world gravity 19.62).

## nlc-3.589.40 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `093B74820D81AB2C18FF77659C72220B0143533CD6E23E43ED2E6EF166F61743` (archived with its PDB in `nlc_tools/builds/20261008_160140_093b7482`).
- **Status:** runtime pending. After the `.39` test (`xray_hawkl_08-10-26_15-46-50.log`).

### NLC

- **Flat pounce:** `pounce_flat_factor` never applied (`CControlManagerCustom::jump` resets `force_factor`); it is set
  after the start and reset when the pounce ends.
- **Perch pounce:** the facing tolerance follows `jump_max_angle` (0.6 rad; it waited 24-28 deg off, the siege turns
  only beyond 30); the perch spot tries other sides around the enemy when the straight one is off the ai-map.
- **Tactics:** a re-entry of the tactic state no longer drops the running tactic (a recover ended after 1 s, idle).
- **Logs:** every bloodsucker pounce logs how it ended, after how long and how far it moved.

## nlc-3.589.39 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CFF14B93350028F169121244F092CC8D65C2C6F55F6FC790340847C534A698EA` (archived with its PDB in `nlc_tools/builds/20261008_154404_cff14b93`).
- **Status:** runtime pending. After the `.38` test (`xray_hawkl_08-10-26_15-11-26.log`).

### NLC

- **Perch strike:** the spot is placed around the enemy itself, at the xz distance that puts the 3D jump range mid band
  (it stood 7-9 m away, out of range, when the enemy's ai vertex lay off on the rock); out of range at the spot, it
  picks a new one.
- **Pounce:** separate ranges for a perch (`pounce_perch_dist`) and flat ground (`pounce_flat_dist`); flat ground is
  lower, faster and longer (`pounce_flat_factor`); the glide clip is configurable (`pounce_anim`, now the running
  attack); an own hit test, centre to centre (`pounce_hit_dist`), as the stock one missed perched players; one hit per pounce.
- **Cloak:** never fully invisible within `cloak_xray_radius` of the enemy (weak 3, normal 2.5, strong 2 m).
- **Tactics:** hit and run for all variants (35/45/55% health, `tac_recover_cooldown_rand`); weak bloodsuckers stalk
  (closer, shorter); normal ones feint (rarer); a pair forms when one member has `tac_pair_lead` (strong), who baits.

## nlc-3.589.38 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `69190B60364EC350DA37B4FEA85A8FC8E59D8C1B74F7CC9CCAA3B24896C37F93` (archived with its PDB in `nlc_tools/builds/20261008_133415_69190b60`).
- **Status:** runtime pending. Fixes after the `.37` tests (`xray_hawkl_08-10-26_13-10-00.log`, `13-20-54`).

### NLC

- **Pounce:** 3 of 5 pounces ended one frame after takeoff (a velocity bounce at the start); `CControlJump` ignores
  bounces for `nlc_jump_bounce_grace()` ms (bloodsucker `pounce_bounce_grace_ms` 150, other species 0 = stock). The
  upward-jump log names why and after how long a jump ended; a ready perch pounce that does not start logs why.
- **Perch strike:** shot at the perch-strike spot, the bloodsucker leaves it for `pounce_perch_block_ms` (it re-picked the
  same spot after every shot when no retreat point existed).
- **Bait and flank:** a bait no longer restarts while a flanker's strike is still fresh (every later bait ended after
  0.2 s).

## nlc-3.589.37 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `34CB9B7F2F65E5C42B9D2133BA458CE8ED05AF261854BD88C917BE2F6A1B3766` (archived with its PDB in `nlc_tools/builds/20261008_130858_34cb9b7f`).
- **Status:** runtime pending. Fixes after the `.36` test (`xray_hawkl_08-10-26_12-47-40.log`) and a code review.

### NLC

- **Back-hit grab:** it broke 220 ms after its start (the stock start distance, `MinAttackDist`, was also the break
  distance); the ambush grab now breaks only beyond `vampire_break_dist` (3.5 m) and logs why and when it ends. A grab
  that breaks early lets the held-back rest of the hit land; the rest keeps its world direction. The back hit is rolled
  only when a grab can start from there, and the actor is checked again (jumping, climbing, facing it) before the grab.
- **Cloak:** fully visible while its grab holds the actor (a strike's x-ray window could swap the model mid-grab).
- **Pounce:** range measured as `CControlJump::can_jump` does (3D, feet to the enemy's centre).
- **Zigzag:** the `zz_react_ms` reaction time restarts after the enemy left sight or range.
- **Stalk:** the flank preference restarts with each stalk and each new enemy; `pounce_perch_block_ms` at least 2 s.

## nlc-3.589.36 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `86154D49B50015A6CC36D172A65C60CECCDFFDE846F6D69E00933A75CF9D07CB` (archived with its PDB in `nlc_tools/builds/20261008_124644_86154d49`).
- **Status:** runtime pending. Round 6 after the `.35` test (`xray_hawkl_08-10-26_12-09-38.log`), design doc 21.

### NLC

- **Perch strike:** no lunge during a siege or at a perched enemy; the perch-strike spot stays cloaked until the pounce
  is ready; a refused perch roll or no pounce within `pounce_perch_wait_ms` gives the spot up for
  `pounce_perch_block_ms` (it hides instead of standing there).
- **Pounce:** all variants at a perched enemy (`pounce_perch_chance`, `pounce_perch_max_h`); flat ground only with
  `pounce_flat` (strong). The rolls happen per cycle before the reveal; a failed jump is logged.
- **Cloak:** a strike reveal without a strike ends after `strike_reveal_max_ms`, then no strike reveal for
  `strike_reveal_block_ms`.
- **Back-hit grab:** a hit from behind may turn into the grab (`vampire_backhit_chance`); `vampire_backhit_damage_k` of
  it lands at once, the rest only when no grab starts within `vampire_backhit_window_ms`.
- **Flanks:** stalk points on the player's flank first (`tac_stalk_flank`); an unwatched charge curves toward the flank
  or back (`charge_flank`, bloodsucker `nlc_run_target_override`).
- **Zigzag trigger:** `zz_need_gun 3` (aiming down sights at it or the crosshair on it) and `zz_react_ms`.

## nlc-3.589.35 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `56DA4D67D582E71170C8A2D7E11B1C24FB4B4D197AFCA0AA8BFF38F83F1EE649` (archived with its PDB in `nlc_tools/builds/20261008_014521_56da4d67`).
- **Status:** runtime pending. After the `.34` test (`xray_hawkl_08-10-26_01-17-40.log`).

### NLC

- **Bloodsucker cloak:** the strike reveal applies only while charging (attack run, facing within 45 degrees, enemy
  seen) or at a siege perch-strike spot (margin now 2 m); every other siege hold or move stays cloaked; a feint ends with
  a cloak window (`tac_feint_cloak_ms`).
- **Perch strike:** a strong bloodsucker besieging a player on a perch it can jump to goes to pounce distance and
  pounces (`nlc_siege_perch_strike`, `CBaseMonster` hook).
- **Feint:** shows itself while charging (no stop); with no hidden point it charges on cloaked.
- **Stalk:** points on its own side of the player (the route across ended the stalk at once).
- **Hit and run:** `tac_recover_break_health` breaks away even at point blank; with no hidden point it takes a point
  out of the enemy's view, else runs straight away.
- **Turning back after a pass:** the rotation jump also starts above the normal run speed (a cloaked bloodsucker
  never turned quickly); `Run_Attack_Overshoot` ends the lunge line shortly past the enemy. The rotation jump
  releases only the controls it owns.
- **Cats:** the stock attack jump was never wired (`nlc_jump_attack`), and the `run_turn_180_r` running turnaround
  (`nlc_turn180`); both on in `m_cat.ltx`.
- **Logs:** every lunge (`lunge at`).
- **Config:** bloodsucker `jump_factor 0.9` (strong), `tac_feint_show_ms 700`, break health 0.2 / 0.3; cats
  `zz_max_angle 14`; dogs `zz_min_leg_k 2`.

## nlc-3.589.34 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `3B287996E5A2FF6C811E2BFD6D91EC51EF270A7B9A568C5A9D530FCEBF4DBAB1` (archived with its PDB in `nlc_tools/builds/20261008_011344_3b287996`).
- **Status:** runtime pending. After the `.33` test (`xray_hawkl_08-10-26_00-49-32.log`).

### NLC

- **Bloodsucker strike tell:** `strike_reveal_margin` (3 m): fully visible within the start distance of a ready lunge or
  pounce plus the margin, else within `cloak_cooldown_radius` (5 m); a strike needs `strike_reveal_ms` (300) fully
  visible first. The pounce only opens the after-strike window (no model swap under a running jump).
  `Run_Attack_Cooldown` (stock 2200 ms) and `pounce_chance` (strong 0.5: else the lunge) are config keys.
- **Perch:** a besieging bloodsucker may pounce at a perched enemy it can reach (`jump_max_height`); bloodsuckers hold
  the low-perch bite window 0.8 s (`elev_reach_timeout`); a side-guard species tries the retreat ring before holding a
  visible spot, and holds one standing and facing the enemy. The attack-run state faces the enemy when it stands in
  place (all species; it kept its arrival heading, side-on).
- **Zigzag turning:** the heading speed follows the dodge factor (the turn radius the path was planned with holds);
  leg angle capped by the run turn rate (`zz_turn_share`), legs shorter than `zz_min_leg_k` x the turn radius run
  straight (no walk-speed curves), no new leg while heading more than `zz_heading_gate` off the enemy (cats circled).
- **Config:** cats `zz_max_angle 20`, legs 700-1000 ms, `zz_seen_grace 1500`; bloodsucker `lunge_reveal 2`,
  `vampire_struggle_need 2500`, `Melee_Rotation_Factor 3.0`.

## nlc-3.589.33 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8D411AAFC272EBF79D586492A2FFE77DA7FFAE00118CDECCF0088D21D218BB29` (archived with its PDB in `nlc_tools/builds/20261008_004826_8d411aaf`).
- **Status:** runtime pending. Fixes after the `.32` test (`xray_hawkl_08-10-26_00-39-43.log`).

### NLC

- **Crash fix (control capture steal):** a lunge started during a pounce (NLC had dropped the run attack's stock
  "nothing else captured" check for the boar ram); `capture_pure` took the jump's controls, the jump ended and
  `CControlJump::on_release` read the direction data it no longer owned. The run attack now refuses while a jump runs or
  a non-base control holds the animation (jump, vampire grab, stagger); the jump and the run attack release and unlock
  only the elements they still own (`CControl_Manager::release_pure_owned`, `unlock_owned`).
- **Grab from behind:** never starts while a lunge or jump plays or in the x-ray window after a strike (a grab started
  0.35 s into a lunge was carried past the player and ended at once: a camera twitch, no hold).

## nlc-3.589.32 (2026-10-08)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `782D95F57F65A2A7C7ECE0E21DE4A0BC598F097C38DEABEA11B28D33AB7C705B` (archived with its PDB in `nlc_tools/builds/20261008_003651_782d95f5`).
- **Status:** runtime pending. Fixes after the first `.31` test (`xray_hawkl_08-10-26_00-13-52.log`).

### NLC

- **Crash fix (bloodsucker pounce):** `CControlJump::on_event` ended in a null dereference on the first glide frame;
  the pounce decloaked to full visibility in the same tick, which swaps the model and restarts its animations. The
  jump now ends (logged) instead of crashing when its animation capture, direction capture or blend is missing; the
  pounce reveals only to x-ray (same predator visual); the bloodsucker's visibility is frozen while a jump or lunge
  plays; the lunge reveals right before the control activates, not during it.
- **Strike reveal:** `lunge_reveal` (1 x-ray, 2 full) and `lunge_reveal_ms`: after a lunge or pounce the bloodsucker
  stays in that state until the first melee swing (which decloaks at once).
- **Grab from behind reachable:** `vampire_intent_dist`: when a grab from behind is planned (cloaked, unseen, behind
  the player, chance rolled), the lunge and pounce stand down and the cloak holds until grab range. The grab start
  decloaks at once. The pounce also never fires in a siege.
- **Stalking:** the enemy is pinned in memory during stalk, hit-and-run and feint (memory 40 s vs. stalks up to 60 s);
  hiding and stalk points are picked around the last known position, not the true one.
- **Tuning keys:** `tac_recover_min_time`, `tac_feint_vis`, `tac_bait_vis` (1 x-ray, 2 full).
- **Zigzag:** `zz_seen_grace` (the monster's own sight flickers between vision updates and stopped legs), per-variant
  frequency `zz_chance`, `zz_burst`, `zz_rest`; dog, pseudodog and cat variants tuned (weak dogs least, pseudodogs
  and cats most).
- **Game data:** `game_relations.ltx` (new zigzag keys; `evade_debug_log` / `elev_debug_log` true for the test
  round), `m_bloodsucker.ltx`, `m_dog.ltx`, `m_pseudodog.ltx`, `m_cat.ltx`.

## nlc-3.589.31 (2026-10-07)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `764E22AE64F1EA523025F0D1F277D4FC1B19DEE90A0B7A557428FD55B9C56E3E` (engine/bin_x64; archived with its PDB in `nlc_tools/builds/20261007_235838_764e22ae`).
- **Status:** runtime pending. Design: `docs/DESIGN_monster_movement_under_fire.md`; handoff:
  `docs/HANDOFF_monster_movement_under_fire.md`. Rides on top of the uncommitted siege pass (`nlc-3.589.30`).

### NLC

- **Evasion pass (`base_monster_evade.cpp`, `[monster_evasion]` in `game_relations.ltx`):** every feature has its own
  key and defaults to off; `evade_enabled = false` (shared or per section) turns all of it off for a species;
  `evade_debug_log` writes `~ [evade]` lines.
  - **Threat test:** `nlc_threat()` (cached 200 ms): watched (view cone `evade_watch_cone` + one static ray), armed
    (a gun, no knife or binoculars), aimed (`evade_aim_angle`), locked (crosshair ray, actor only).
  - **Zigzag approach:** `zz_*` keys. Charging species leave the straight line in legs of `acos(1/zz_speed_k)` degrees
    (capped by `zz_max_angle`) with a dodge speed factor (`nlc_set_dodge`, separate from the giant's haste), from
    `zz_dist.y` to `zz_dist.x`, when watched (`zz_need_gun`: 0 watched, 1 armed, 2 aimed); shot sounds, near misses
    and hits switch the side. Hooks in `CStateMonsterAttackRun::execute` and the far branch of the attack-on-move state.
    On in: dog, pseudodog, cat, bloodsucker.
  - **Side guard (`side_guard`, bloodsucker):** a watched guarded monster ignores the squad encircle orientation; siege
    goto / retreat / flee picks skip points that would cross the line of sight (`side_guard_angle`,
    `side_guard_short`); with none left, a radial escape straight away from the enemy; lateral-run diagnostics.
  - **Run attack:** the 2.2 s cooldown is armed when the lunge really starts (it was armed before the species gate could
    refuse it); `run_attack_haste_k` speeds up the lunge. **Found:** `CAI_Bloodsucker` and `CAI_Boar` add the run attack
    after `control().load()`, so `Run_Attack_Dist` / `Run_Attack_Delay` were never read (code floors: 2.5-5.5 m, no
    delay). New bloodsucker key `run_attack_cfg` loads them (off by default; the boar is unchanged).
  - **Siege placement:** `elev_pick_near_anchor` ranks ambush points by their distance to the enemy's ground point.
  - **Dog sneak:** `anim_steal` (dog, `stand_steal_`); upward-jump diagnostics in `CControlJump`.
- **Bloodsucker behaviour set (`bloodsucker_tactics.cpp`, `eStateAttack_NlcTactic`):** cloak hold at the siege ambush
  (`amb_cloak_hold`), full visibility only inside `cloak_lunge_radius` while the lunge is ready, lunge from cloak with
  decloak (`run_attack_decloak`), melee reveal, faint steps while cloaked (`CStepManager::step_volume_k`), edge sneak
  (`sneak_near_dist`), hit and run (`tac_recover_*`), stalk for openings (`tac_stalk_*`, `tac_open_*`), feint
  (`tac_feint_*`), bait and flank pair (`tac_pair_enabled`), night boldness (`tac_night_*`), vampire grab as a true
  ambush from behind with a chance per variant and a mouse-shake struggle (`vampire_*`, `CActorInputHandler::on_mouse_move`),
  experimental pounce (`amb_pounce`, strong). Variants in `m_bloodsucker.ltx`; the phantom is excluded.
- **Game data:** `game_relations.ltx` (`[monster_evasion]`), `m_bloodsucker.ltx`, `m_dog.ltx`, `m_pseudodog.ltx`,
  `m_cat.ltx`. Vampire numbers and the variant table are untuned starting values.

## nlc-3.589.30 (2026-10-07)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `9FCCF18989CAC0DD9038095D4E1FE06D8A5487CA330E74FB638AD1A4EC4DCFE4`
- **Status:** runtime pending. Design: `docs/DESIGN_monster_elevation_siege.md`.

### NLC

- **Siege of an elevated enemy:** an enemy out of reach because of height (roof, ledge, vehicle) is besieged
  instead of the stock home-point shuffle (`eStateAttack_Siege`, `base_monster_siege.cpp`): monsters wait at points
  the enemy cannot see near its ground point (ambush ring, then a looser watch ring with one peeking watcher per
  squad), move when exposed or near-missed, retreat out of sight when shot, rest per species. Config
  `[monster_elevation]` in `game_relations.ltx` (`elev_enabled` master switch, `elev_vs_npc`), per-section overrides.
- **Anti-bait:** an enemy coming down within `elev_reengage_close` is attacked at once; farther away the re-engage
  delay grows with each bait (3 / 6 / 10 s), and the break-off grace drops to 1 s after the first.
- **Hostility kept (lock):** noise or sight pins the enemy in monster memory (`CMonsterEnemyMemory::pin`) for the
  species patience, then the stock 20 s memory; faint (suppressed outer-tier) shots renew up to
  `elev_faint_patience`; losing the enemy this way starts the stealth "lost the trail" alert.
- **Exits:** a squad that loses `elev_flee_losses` (default `hunt_flee_losses`) members during a siege abandons it;
  a bolt far from the enemy pulls one distractible besieger (boar, flesh) away; a low perch (up to
  `elev_reach_height`) is attacked until no bite was tried for `elev_reach_timeout`.
- **Moved helpers:** `nlc_point_on_map` / `nlc_los_to` from `CController` to `CBaseMonster` (controller unchanged).
- **After the first test rounds:** hidden = three static rays from the enemy's eyes (head, both body ends) all
  blocked; an outer ring before a visible fallback (lies down there); a still-hidden spot is kept; the sneak gait
  only from out of sight; the low-perch attack never inside a siege, dropped when shot without biting, 15 s block;
  dogs stay in the attack state during a siege (`dog_state_manager`: the 6 m / mid-home / 8 s danger gate let them
  idle); at most 4 point searches per frame over all monsters.
  The lock survives an interrupted siege (hit reaction, sound states) and a restart keeps the patience running;
  a peeking watcher gets the vision factor `elev_peek_detect_k` (dogs 2, peek 4 s).
- **Opt-outs:** controller, poltergeist, snork, burer, chimera.
- **Game data:** `game_relations.ltx` (`[monster_elevation]`), species keys in `m_dog`, `m_pseudodog`,
  `m_bloodsucker`, `m_boar`, `m_flesh`, `m_giant`, `m_zombie`; `dsh_battle_radius.script` releases the gunfire
  pursuit 25 m out when the actor is elevated.

## nlc-3.589.29 (2026-10-07)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `9D6F0A194F42DC54A3D09A19AD43360BA7616F1D82B0423BCDA8244274E6A948`
- **Status:** runtime pending. Fixes from the multi-agent review of the controller work.

### NLC

- **Crash fix:** `CController::net_Relcase` clears a destroyed enemy from its thralls' task object (thralls hold
  the controller's enemy; an offline switch or release of that enemy left a dangling pointer).
- **Controller vs non-actor enemies:** the cover / peek loop only runs against the actor (the tube targets only
  the actor); stalkers and monsters get the stock fight instead of an endless peek without attacking.
- **Thrall eyes:** the strike no longer silences the hum of a real tube that started during the wind-up; a
  wind-up dies with the controller.
- **Staggers:** a pending thrall stagger that cannot start within 1.5 s is dropped (no late, random staggers);
  thralls restored after a load do not stagger.
- **Recruit channel:** stops only the sequencer it started. **Herd call:** reports 0 when thralls do not attack.
- **Stalker aim:** psy health 0 (never regenerates for NPCs) no longer means permanent x4 spread.
- **Input scramble:** a key scrambled onto a blocked action is blocked too, and a recorded fire / zoom release
  is never blocked; a consumed fire press never swallows a click meant for an open UI window.

## nlc-3.589.28 (2026-10-07)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8D8B793A437871A0DC1ACD8CAFDDD4D94D22D6B46828DF288516DB8F0E7A6229`
- **Status:** runtime pending.

### NLC

- **Controller input scramble without binds:** `level.nlc_scramble_input(group, ms)` (0 movement, 1 fire/zoom)
  remaps the game actions in `CLevel` input dispatch for a while (random derangement); a key keeps the action it
  was pressed as until release, so fire/zoom cannot stick. The binds in `user.ltx` are never touched, so a load,
  quit or crash cannot leave them scrambled. `level.nlc_clear_input_scramble()` ends it.
- **Thrall eyes as a quick tube:** the thrall's head flares with the tube particles and the tube hums for
  `nlc_ctrl_thrall_eyes_windup` ms, then the tube hit sounds and the psy jolt land (cancelled if the thrall loses
  sight of the actor).
- **Script access:** `nlc_controller_phase()` (ranged phase name) and `nlc_controller_herd_call(ms)` (every thrall
  attacks the controller's enemy, posts and flanks dropped) on `CCustomMonster`.

## nlc-3.589.27 (2026-10-06)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `43EB91F4A9394AC1510A5F7957977A9A12865381A8F1EA8DF14BFC2201074C61`
- **Status:** runtime pending.

### NLC

- **Controller thralls attack:** monsters taken under control now hunt the controller's enemy
  (`nlc_ctrl_thrall_attack`, `nlc_ctrl_thrall_memory`) instead of only following it and sitting down
  (stock code never called `set_controlled_task`).
- **Controller reposition:** when its enemy is inaccessible (roof, crate, vehicle, outside home, restrictor)
  the controller walks to cover (tube recharging or recently hit) or to a tube-range point
  (`nlc_ctrl_reposition`, `nlc_ctrl_cover_dist`, `nlc_ctrl_range_dist`, `nlc_ctrl_hold_time`,
  `nlc_ctrl_move_timeout`) instead of standing in the open.
- **Controller ignores its thralls:** `game_relations.ltx` keeps the species hostile, so the controller
  forgets a thrall as enemy and attacker on capture and `is_relation_enemy` is false for its thralls.
- **Controller cover loop:** hides in cover while the tube recharges, peeks to a point with line of sight when
  it is ready, stock melee when close, stock hunt when the enemy is lost (`nlc_ctrl_cover_loop`, `nlc_ctrl_close_dist`,
  `nlc_ctrl_lost_time`, `nlc_ctrl_peek_radius`, `nlc_ctrl_aim_time`); real run to cover with `nlc_ctrl_run_anim`
  when the visual has the clip.
- **Controller thralls:** species roles and weights (`nlc_ctrl_thrall_table`): hunt, flank, guard (new
  `eTaskMove` / `CStateMonsterControlledMove` for every controllable species); weight budget, leash, release
  stagger and slow; active recruitment channel (`nlc_ctrl_recruit_*`) that any hit breaks.
- **Thrall release:** repeated, slowed stagger (`nlc_ctrl_release_stagger = count, speed`; new
  `CBaseMonster::nlc_stagger_repeat`, critical-wound playback speed); thralls ignore their home while controlled
  (`CMonsterHome::nlc_suspend/nlc_resume`).
- **Controller tube:** while aiming from a peek point with a clear ray to the actor seen within 3 s, the tube
  does not wait for the vision build-up (`CController::nlc_psy_sense`).
- **Controller Mirage decoy:** on reaching cover a controller may spawn a decoy controller (`nlc_ctrl_decoy_section`,
  `_chance`, `_cooldown`) and stays hidden while it lives; a decoy (`nlc_ctrl_decoy`) has no tube, thralls or
  recruits and is destroyed on any hit or after `nlc_ctrl_decoy_life` (no corpse, loot or kill).
- **Controller guards:** posts resolved without misusing `accessible_nearest` (it requires an inaccessible
  point), closer fallbacks, one guard plus flank/hunt overflow, guard promotion, 3 s thrall status log.
- **Stalker psy aim:** `nlc_psy_dispersion_k` scales weapon dispersion with lost psy health (`CAI_Stalker`).
- **Controller flushed reaction** (`nlc_ctrl_flush_*`): an enemy close to its cover gets a psy jolt, then the
  controller repositions nearby. **Thrall eyes** (`nlc_ctrl_thrall_eyes*`): a weak psy jab through a thrall that
  sees the actor while the controller does not.
- **Script hooks on `CCustomMonster`:** `nlc_set_phantom` (invisible to AI, no grenades), `nlc_add_enemy`,
  `nlc_controller_thralls`, `nlc_controller_take` (thrall persistence across save/load).
- **Stalker smart-terrain evaluator:** no crash when a script released the server object this frame.
- **Script:** `level.consume_key_press()` skips native handling of the current key press (controller fire reaction).
- **Diagnostics:** `CBaseMonster::nlc_inaccessible_reason()`; `nlc_ctrl_debug` logs `~ [controller]` lines.

### Required game data

- `m_controller.ltx` `nlc_ctrl_*` keys, `[nlc_controller_thralls]`, `[m_controller_shepherd]` (all keys optional;
  missing keys keep stock behavior); `sivol_weapon.script` (consume the fire press), `rx_gl.script` (no launcher for phantoms), `sivol_controller_psy.script` (stalker domination and guards, Mirage swap and tells, thrall persistence),
  `m_stalker.ltx` `nlc_psy_dispersion_k`.

## nlc-3.589.26 (2026-10-06)

- Co-dev build: body-part health / skeleton system from A.R.E.A (`nlc_body_health`, `UIBodyHealthWnd`),
  console command history; see commit `7090f09b` and `19db1c3c`. Changelog entry not written by the co-dev.

## nlc-3.589.25 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `6DA80D5FFF05401EC30D2A30BAF4EB01B9C4E9DD61549C148C667D004C0B9DDC`
- **Status:** runtime pending.

### NLC

- **Pseudogiant charge rework:** the rush paths to a point locked `Charge_Overshoot` m past the target's spot
  (`CBaseMonster::nlc_run_target_override`, used by the attack run substate), so sidestepping escapes; reaching
  that point without contact counts as dodged. Wind-up plays `Charge_Windup_Anim` in place at
  `Charge_Windup_Anim_Speed` through the animation sequencer; the charge requires facing the target
  (`Charge_Face_Yaw`). The stumble is a forced damaged walk (limp clip and `Velocity_WalkFwdDamaged`) for
  `Charge_Stumble_Time` instead of a speed multiplier. `Charge_Max_Turn` is no longer used.
- **Animation sequencer:** optional playback speed (`seq_run(motion, speed_k)`) and early stop (`seq_stop`).
- **Forced damaged walk:** `CBaseMonster::nlc_force_damaged` on top of the `DamagedThreshold` health rule.

### Required game data

- `m_giant.ltx` `Charge_Windup_Anim*`, `Charge_Face_Yaw`, `Charge_Overshoot`, `Charge_Stumble_Time 2500`.

## nlc-3.589.24 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `B2DD779B6A2A2B8D843993A808D3EDEFC1B3D38DAD395B4E6DB23FDEF288A7F9`
- **Status:** runtime pending.

### NLC

- **Species speed:** `move_speed_k` in a monster section scales movement and walk clip speed together
  (pseudogiant 0.83); rage and charge stack on it.
- **Pseudogiant charge:** wind-up telegraph (`Charge_Windup`: attack sound, near stop while aiming), locked rush
  line (`Charge_Max_Turn`: a target that sidesteps out of it makes the rush abort with a stumble), ram hit on touch
  (`Charge_Contact_*`) instead of waiting for an attack animation.

### Required game data

- `m_giant.ltx` `move_speed_k`, `Charge_Contact_*`, `Charge_Windup`, `Charge_Max_Turn`.

## nlc-3.589.23 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A5B2E5121060BDBEA0E7D446920B7A7CCB9E53E86A84E7D346BB29A062D45378`
- **Status:** runtime pending.

### NLC

- **Melee phase 2:** `[monster_melee] trace_ignore_objects` (the actor line-of-hit trace is blocked only by
  level geometry, not pack mates or loose objects); `close_yaw_dist` / `close_yaw_half` (wider bite yaw window
  at body contact).
- **Monster speed multipliers:** persistent bonus and temporary haste next to the stomp slow; movement clips
  without an accel chain now scale their speed with the multiplier (no foot sliding).
- **Pseudogiant moves** (each with its own switch in `m_giant.ltx`): rage below a health fraction (faster,
  wider, more frequent stomps, entry stomp), recovery stomp on burst damage, charge (rush on a clear line,
  empowered first strike, stumble on a miss).

### Required game data

- `game_relations.ltx` `[monster_melee]` keys; `m_giant.ltx` `HugeKick_Rage_*`, `HugeKick_Recover_*`,
  `Charge_*`, `stand_attack_1` impulse 400.

## nlc-3.589.22 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `813BE01F917A2F0B2F6507A8E18071D98A5FFFA43064C8E086DB8F086407E056`
- **Status:** runtime pending.

### NLC

- **Surface-aware melee distance (opt-in):** `melee_surface_distance` / `melee_surface_offset` in a monster
  section make `CMeleeChecker::distance_to_enemy` and the bite range check in `check_hit` measure to the
  target's collision surface (+ offset) instead of centre to centre (the original ray test queried the
  attacker's own collision form). Large targets such as the pseudogiant now count as close.
- **Melee diagnostics:** `[monster_melee] debug_log` logs group-attack decisions (enemy within 4 m) and every
  bite attempt (distance, yaw/pitch window, hit/miss).
- **Rotation jump guard:** animation sets whose names are missing in the model are dropped with a log line
  (pseudogiant placeholders `"1".."4"`); no rotation jump starts without a valid set.

### Required game data

- `game_relations.ltx` `[monster_melee]`; `m_dog.ltx`, `m_pseudodog.ltx` (`melee_surface_*`).

## nlc-3.589.21 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `C371FCC9D14F42DC8BF5F4918AD696E368B74E749BE27450A02C05A52ECD3023`
- **Status:** runtime accepted (quick tests): target switching, damage threat, back-stab aggro, crowd stomp,
  splash damage, stagger, mutant slow, ragdoll kills, jump dodge, grenade-deflection stomp. Includes the
  unreleased `nlc-3.589.20`.

### NLC

- **Monster target selection:** `[monster_target_selection]` in `game_relations.ltx` (per-section overrides):
  player bias, current-target stickiness, recent-hit bonus, damage-weighted threat (per-attacker health lost,
  fading over `damage_memory_time`), back-stab provocation (`back_hit_threat`), `debug_log` for target switches.
  Missing keys keep the original danger formula.
- **Pseudogiant stomp:** crowd trigger, splash on enemies (optionally neutrals) with falloff, height gate,
  configurable hit type/bone per victim kind, knockback, stagger (stalker leg-hit / mutant critical-hit anims),
  mutant movement slow, actor hit inside the splash, precise jump dodge (feet clearance at impact),
  grenade-deflection stomp at a faster animation speed. All `HugeKick_*` keys optional.
- **Stomp kills** skip the CoP death animation, so the body is thrown as a ragdoll.
- **Run attack guard:** monsters whose model lacks `stand_attack_run_0` (pseudogiant) no longer start the run
  attack (null blend crash in `CControlRunAttack::on_event`).

### Required game data

- `game_relations.ltx` `[monster_target_selection]`, `m_giant.ltx` (`HugeKick_*`, damage table, `health_hit_part`),
  `m_flesh.ltx` (`target_stickiness`).

## nlc-3.589.19 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F3B6C843EA4ED42781E9614C71920A18526335D7CBFDE8992A9AB6D0837AB60D`
- **Status:** runtime pending.

### NLC

- **wpn_knife_m1 walking return:** optional `knife_return_moving_speed` in `wpn_knife_m1_hud` scales the
  `anm_hitN2idle` return clip when it replaces a moving idle (default 1.0; tuning experiment).

### Required game data

- `w_knife.ltx` key `knife_return_moving_speed` (optional).

## nlc-3.589.18 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1DB407E47AD7ED1343CE05F9DE60FE3EB5F3BAEFA363A41FDA76CF70A634D361`
- **Status:** runtime pending.

### NLC

- **wpn_knife_m1 walking return:** the swing-to-idle return clip (`anm_hitN2idle`) is now also used when the
  next idle request is a moving idle (`anm_idle_moving*`), so the return no longer cuts straight into the walk cycle.

### Required game data

- None (the torch rework and `liz_knife_flash` ship as script/config/asset changes).

## nlc-3.589.17 (2026-10-04)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `8B3254F5CDC441C9E70F29A527B2D41B5008103375EB52043C0A158E5991D823`
- **Status:** runtime pending. Foliage and muzzle flash (docs STEALTH_DESIGN 20.15); first test accepted.

### NLC

- **Close-range foliage:** for stalkers looking at the actor the ray cutoff fades from the vision
  section `transparency_threshold` to `foliage_near_threshold` inside `foliage_near_range` (0 = off).
  New `Feel::Vision` virtuals `feel_vision_threshold` and `feel_vision_mtl_transp_for` (vanilla defaults);
  NPC targets and mutants unchanged.
- **Foliage table:** optional `[nlc_vis_transparency]` (material name substring = see-through, first match
  wins) and `foliage_k` (vis^k) for stalker rays towards the actor; every partly see-through material is
  logged once ("vis mtl").
- **Muzzle-flash reveal:** an unsuppressed actor shot gives stalkers in range that already have the actor
  in view a one-time sum bump of `flash_reveal` x darkness x threshold (`flash_reveal_range`,
  `flash_reveal_gap_ms`; 0 = off).
- **Lua:** `nlc_stealth_ray(id)`: see-through of the stalker's ray to the actor, cutoff, distance, last
  see-through material (debug overlay).
- **Follow-ups after the first test:** `nolos` log lines show the effective (near-faded) cutoff;
  no flash reveal for a stalker already fighting the actor. Game data: `bush_sux = 0.5` in
  `[nlc_vis_transparency]` (one thin-bush face no longer blocks sight at any range).

## nlc-3.589.16 (2026-10-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `64321D0632C68F12C95F556FA554C7825E18F81E9698D77E45FA98016DFACB49`
- **Status:** runtime pending. Fixes from a code review of the stealth base (nlc-3.589.4 to .10).

### NLC

- **NPC-vs-NPC sight restored:** vision sections get `nlc_actor_rate_k` (actor-only rate factor);
  `stalker_vision_danger` is back to vanilla `time_quant` 0.001 with `nlc_actor_rate_k` 0.35 (same actor
  detection as tested). Before, the slower danger vision applied to every target (NPCs re-acquired
  NPC enemies about 2.9x slower).
- **Monster gates actor-only:** pack enemy sharing, the impact range gate and the near-hit gate apply
  only to the actor; NPC enemies and shooters as vanilla.
- **Near misses** use the segment the bullet really flew (clipped at its hit, capped at 60 m), not the
  whole step (NPCs behind a wall got near misses).
- **Pack far notices** are queued and handled on the main thread.
- **Squad share skip** (`squad_dying_share`) only for a dying member whose enemy is the actor.
- **Wall muffle cost:** listeners within 60 m only, 500 ms staggered cache, 3 m position tolerance.
- **Surface table** read in file order (`Ordered_Data`; first match wins as documented).
- **Psy/smell senses:** actor speed clamped (10 m/s); a jump over 5 m (teleport) is not movement.
- Outfit key caches keyed by id and section; species `pack_share_delay_min` and `nlc_rain_k` clamped.

## nlc-3.589.15 (2026-10-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `30B28B98AF2C159417A643BF11C34D06B6C7AA222F5EAC64D7BA52E2BCE81D98`
- **Status:** runtime pending. Fixes from a code review of the stealth pass 5 engine changes.

### NLC

- **Wall muffle:** passable hits (bushes) are stepped over instead of ending the check, and the ray runs
  both ways (the static pick culls back faces, so single-sided walls blocked in one direction only).
- **Psy auras:** `actor_psy_k` defaults to -1 = the actor's telepathic immunity (vanilla) until the
  script pushes the gear factor; before, psy gear stopped helping when the script had not run.
- **Queues:** an atomic flag replaces the unlocked `empty()` checks; queued bolt contacts and near-miss
  segments carry their level and are dropped after a level change (ids are reused).
- **Bolt contact** position from the contact geometry (the hook runs on the physics thread).
- **Monster hunts:** search and flank points are never swallowed by the "no retarget within 8 m" rule;
  hunt, alert, concern and wall-cache state reset on reinit; species hunt keys clamped.
- **Planner dump** relies on `CPlanner::update`'s own `__except` (a C++ try is not allowed there).

## nlc-3.589.14 (2026-10-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `F6AAE6CE16302CC05DFDEA8B7A915E4F4602DB11DCB6AC2D14D0D2F1B60B2154`
- **Status:** runtime pending.

### NLC

- **Squad enemy share** (`agent_enemy_manager.cpp`, `squad_dying_share`): the squad agent shares the
  enemies of its combat members with the squad (`make_object_visible_somewhen`, memory masks). A
  member killed by a hit stays alive for a frame or two with the attacker as his enemy, so a silent
  one-shot kill told the whole squad (all Agroprom military) where the actor was. With
  `squad_dying_share` 0 a member at 0 health contributes no enemies; living members share as before.

## nlc-3.589.13 (2026-10-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `CBBCEF9E8FB60240EB8503CF250537DB3EE4501CF2024FD265BEEC48E2AD499D`
- **Status:** runtime pending. Diagnostics only on top of `nlc-3.589.12`.

### NLC

- **Planner freeze diagnostics** (`action_planner_inline.h`): when an action planner finds no
  solution (the NPC freezes, `[CPlanner::update]: <name> has solution().empty()`), the engine also
  logs, once per freeze, every evaluator's value (`world:`), the goal (`goal:`) and each action's
  unmet preconditions (`unmet:`). Freezes of Agroprom soldiers and others predate the stealth work
  (logs of 30.09 and 02.10 before the suspicion scheme); this finds the blocking property.

## nlc-3.589.12 (2026-10-03)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7131F07152D3DE0DB4290B47F6D6956660D0055F10ADB446D91417E055135FB9`
- **Status:** runtime pending (stealth pass 5, `docs/STEALTH_DESIGN.md` 20). Replaces the
  unshipped test build `nlc-3.589.11` (`C30A6943`), which crashed on the second bolt hit: the
  queued bolt contacts were handled in `CPHWorld::OnFrame`, which runs on the second thread
  (`seqFrameMT`), and called Lua from there. Now handled in `CLevel::OnFrame` (main thread).
  Actor bullet near misses (M3, from the bullet manager's parallel update) are queued and handled
  there too, so AI memory is no longer written from the parallel thread.

### NLC: stealth pass 5 (`xrGame/nlc_stealth.cpp/.h`)

New parameters are identity by default; `sivol_stealth_cfg.script` switches them on.

- **Monster hunt** (`hunt`; species `hunt_time`, `hunt_error_k`, `hunt_detect_k`, `hunt_alert_ms`,
  `hunt_flankers`, `hunt_flee_losses`): a bold monster whose third concern finds the actor out of
  `concern_enemy_range` commits to a hunt of the guessed shooter point (half the error), searches
  around it, sends pack flankers to points beside it, and afterwards stays alert ("lost the
  trail"); vision and aura senses run faster (`m_nlc_rate_k`, now applied to monsters too).
  A pack that lost `hunt_flee_losses` members flees instead.
- **Investigate impulses:** every repeated concern halves the point error; the gait is chosen
  once per episode and only upgrades; no retarget to a point within 8 m of the current target;
  the creature a bullet passes through gets no near miss.
- **Psy auras** use the live `actor_psy_k` (pushed by script from suit and belt) instead of the
  actor's telepathic immunity, which scales with difficulty.
- **Wall muffle** (`wall_mute`): actor sounds (not bullet impacts) heard through solid static
  geometry are scaled by `1 - wall_mute`; one static ray per listener, cached 250 ms; passable
  materials (bushes) do not count.
- **Bolts** (`bolt_range`): the first hard contact of a bolt thrown by the actor
  (`CMissile::ExitContactCallback`, physics thread, queued; handled in `CLevel::OnFrame`) is a faint noise
  (stalkers: heard kind 4; monsters: investigate) within `bolt_range` x the
  `[nlc_step_surface]` factor; a direct hit on a stalker calls `sivol_stealth_bolt.on_hit`.

## nlc-3.589.10 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `AF014A0519F11A3313951C11BE4F07F00245465ACD3271A4ACDE4DBA96809EA3`
- **Status:** runtime pending (stealth P4 build, `docs/STEALTH_DESIGN.md` 18.1 and 19).

### NLC

- **Monster investigate retarget** (`monster_state_hear_int_sound`): every accepted investigate
  impulse bumps a serial and the hear-interesting-sound state restarts toward the new point
  (`check_force_state`); a corpse check does not override a more urgent impulse (near miss,
  faint shot, sight) still in progress. Before, a monster walking to a corpse ignored later near
  misses.

## nlc-3.589.9 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `5A326042C868CFD609666D557ED97A7EE2A975511BC2C81D06E31B50F26CE19E`
- **Status:** runtime pending (stealth M4, `docs/STEALTH_DESIGN.md` section 18).

### NLC: stealth M4 (`xrGame/nlc_stealth.cpp/.h`)

New globals are identity by default; the script values switch them on.

- **Concern escalation** (`concern_escalate`, `concern_window_ms`; species `concern_bold`,
  `concern_enemy_range`): repeated near misses or faint shots make a monster hurry on the second
  event, then attack within range (bold) or flee (timid, an ownerless dangerous sound).
- **No relay chains** (`firsthand_ms`): pack mates pass the actor on only if they sensed him
  themselves recently (`CMonsterEnemyMemory::add_enemy` marks own-sense acquisitions).
- **Two-tier footsteps** (`step_alert_pow`; `sound_memory_manager.cpp`): actor footsteps weaker than
  the threshold are a heard suspicion (kind 3) for stalkers, not an enemy sound.
- **Impacts near stalkers:** an actor bullet hit sound within `near_miss_range` of a stalker counts
  like a near miss (any relation; scripts give non-hostiles a short worried reaction).
- **Footstep noise:** outfit key `stealth_noise_k` (`outfit_noise`), ground material table
  `[nlc_step_surface]` (`surface_noise`), rain masking of quiet sounds (`rain_mask`); applied to the
  actor's sounds for stalkers and monsters.
- **Dynamic lamps** (`lamp_k`, `lamp_period_ms`; `CHangingLamp::nlc_light`, lamp registry): lamps and
  spot lamps light the actor for AI (range falloff, spot cone, static-geometry ray), computed once per
  period for all observers; `vis` lines show `+lamp`.
- **Lua:** `nlc_stealth_actor_surface()` (ground material, its factor, outfit noise factor).

### Required game data

- Scripts: `sivol_stealth_suspicion.script` (worried reaction, corpse investigation, torch hook),
  `sivol_stealth_cfg.script`, `sivol_stealth_test.script`; hooks in `xr/xr_danger.script` (corpses),
  `xrs/xrs_battle_ai.script` (knife and any suppressed weapon count as a silent kill),
  `sr/sr_light.script` (torch on while investigating).
- Config: `creatures/m_stalker.ltx` (`[nlc_step_surface]`), species keys in `m_dog`, `m_pseudodog`,
  `m_boar`, `m_bloodsucker`, `m_snork`, `m_chimera`, `m_flesh`, `m_tushkano`, `m_rat`;
  `misc/all_outfits_nlc.ltx` (`stealth_noise_k`).

## nlc-3.589.8 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `1668F9477BB2EFF7B5BE8F62C33252825C787D523F3F08B7969EBFB23051F69C`
- **Status:** runtime pending (stealth M3, `docs/STEALTH_DESIGN.md` section 17).

### NLC: shots, near misses, corpses (`xrGame/nlc_stealth.cpp/.h`)

New globals are identity by default; the script values switch them on.

- **Two-tier shot hearing:** a heard actor shot weaker than `shot_alert_pow` (stalkers, weighted
  power; `sound_memory_manager.cpp`) or `monster_shot_alert_pow` / species `shot_alert_pow`
  (monsters; `base_monster_feel.cpp`) is concern only: stalkers get a heard suspicion value at a
  blurred point (suspicion stages run, no `attack_sound` danger), monsters investigate a blurred
  point. Louder shots work as before.
- **Near misses** (`Level_bullet_manager.cpp` `CalcBullet`): an actor bullet segment passing within
  `near_miss_range` of a creature gives concern toward a shooter guessed back along the bullet
  (distance error): monsters investigate, stalkers get a heard suspicion (kind "near miss") that the
  script turns into ducking or taking cover by temperament. Per-creature cooldown 1.5 s.
- **Corpse checks** (`CBaseMonster::Die`, `corpse_check`): the nearest calm squad mates within the
  species `corpse_check_radius` (up to `corpse_check_count`) investigate the corpse, the rest watch it.
- **Investigate styles** (`monster_state_hear_int_sound_inline.h`): monsters sent to investigate by
  the stealth layer walk, sneak (`ACT_STEAL`), hold and watch, or run, by a stable roll with the
  species `investigate_style_weights`; `mnotice` lines show `why` and `style`.
- **Lua:** `nlc_stealth_suspicion` returns the heard kind (0 sight, 1 faint shot, 2 near miss).
- **Diagnostics:** `macq src=hit_neutral` for the neutral-attacker hit path.

### Required game data

- `config/ogg_comments_overrides.ltx`: suppressed `ai_dist` raised to the outer radii (PB 8,
  pistols 13, 9x39 13, 5.45/5.56 20, 7.62x39 25, full power 28, 12 gauge 32).
- `config/creatures/m_dog.ltx`, `m_pseudodog.ltx`, `m_boar.ltx`, `m_flesh.ltx`, `m_snork.ltx`,
  `m_bloodsucker.ltx`: corpse check and investigate style keys.
- `gamedata/scripts/sivol/sivol_stealth_cfg.script` (new values),
  `sivol_stealth_suspicion.script` (shot-at reaction by temperament and rank).

## nlc-3.589.7 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `4C48BA7921655C02A6EA1760D937913BFD33CA290BD40D3FCA449E091C7D0B83`
- **Status:** runtime pending (stealth M2, mutant senses, `docs/STEALTH_DESIGN.md` section 16).

### NLC: mutant senses (`xrGame/nlc_stealth.cpp/.h`)

New globals are identity by default; species keys in `config/creatures/m_*.ltx` are absent
(vanilla) unless set.

- **Light model:** species `nlc_light_k` (share of the AI sky and near-range light terms for
  monster observers) and `nlc_dark_floor` (night vision); `visual_memory_manager.cpp`.
- **Partial cover and decay for monsters:** `monster_ray_resample`, `monster_mem_hold_ms`,
  `monster_mem_decay_s`.
- **Monster suspicion:** past `monster_notice_v` of its detection threshold a monster gets an
  "interesting" actor sound at the actor's position, so its own investigate states run
  (`monster_notice_ms` between impulses).
- **Aura sense** (generalised from `CPoltergeist::update_detection`; `CBaseMonster::shedule_Update`):
  species `nlc_sense_*` keys (range, near/far factors, actor-speed exponent and minimum, rate,
  loss, notice and success levels, psy scaling by the actor's telepathic immunity, rain, through
  walls); notice sends the monster to investigate, success makes the actor its enemy (sources
  `psy` / `smell`). Global `sense_mult`.
- **Pack sharing gate** (`CBaseMonster::feel_vision_isRelevant`): with `pack_gate`, a monster copies
  a pack mate's enemy only within the species `pack_share_range` and after a random delay
  (`pack_share_delay_min/max`); beyond the range it only investigates. Monsters already hunting
  the enemy refresh freely. The visible-body helper (`actor_legs`) never gives or receives (always).
- **Impact and near-miss gates:** species `feel_enemy_who_made_impact_max_distance`
  (`CMonsterEnemyMemory::update`, bullet impact and whine sounds) and
  `near_hit_shooter_max_distance` (`CBaseMonster::feel_sound_new`, the 2 m near-miss hit).
- **Rain:** species `nlc_rain_k` scales monster detection.
- **Lua:** `nlc_stealth_env_light()` (environment light: total, ambient, sky, sun) for the NPC
  night-vision darkness switch.
- **Diagnostics:** `mnotice` and `msense` lines; `macq` sources `psy`, `smell`.

### Required game data

- `config/creatures/m_dog.ltx`, `m_pseudodog.ltx`, `m_snork.ltx`, `m_bloodsucker.ltx`,
  `m_controller.ltx`, `m_burer.ltx`, `m_poltergeist.ltx`, `m_boar.ltx`, `m_flesh.ltx`: species
  keys and calm vision sections.
- `gamedata/scripts/sivol/sivol_stealth_cfg.script` (monster globals),
  `sivol_stealth_nvd.script` (darkness mode), `sivol_stealth_test.script` (monster `hold()`,
  environment light in `ctx()`).

## nlc-3.589.6 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `60BE35C44604D1C2A8C2EC1F95FAA224089774B28248B87FF83B219AC9A9163C`
- **Status:** runtime pending (stealth pass 3, `docs/STEALTH_DESIGN.md` section 15).

### NLC: stealth and perception (`xrGame/nlc_stealth.cpp/.h`)

New parameters are identity by default, so the exe alone behaves like nlc-3.589.5.

- **Partial cover** (`ray_resample`; `xr_3da/Feel_Vision.cpp` virtual
  `feel_vision_resample`, `CCustomMonster` override): stalkers re-trace the actor every
  update with a new sample point on the body, so detection scales with the visible part
  of the body. Before, one clear point was kept while nobody moved.
- **Suspicion exports** (`CVisualMemoryManager`): the actor's position at the last
  evaluation that added to the sum, a per-NPC rate factor; Lua `nlc_stealth_suspicion`,
  `nlc_stealth_set_rate_k`, `nlc_stealth_force_suspicion` (harness).
- **Night-vision devices:** per-NPC flag (`nlc_stealth_set_nvd`) and light floor
  `nvd_floor`; eye glow particle placed in front of the eyes every frame
  (`nlc_stealth_eye_glow`; `CAI_Stalker::UpdateCL`, stopped on death and net_Destroy).
- **Outfit and rain** (`outfit_vis`, `rain_k`): the actor outfit's hidden
  `stealth_visibility_k` and the rain density scale the detection rate for stalker
  observers.
- **NPC targets** (`npc_light_k`, `npc_sky_vis`, `npc_sun_k`): optional light model for
  stalkers seeing stalkers (environment light cached per frame, target torch flag cached
  for 0.5 s, muzzle flash after unsuppressed NPC shots, near term, night-vision floor),
  blended from the vanilla "always lit"; 0 keeps vanilla.
- **Diagnostics:** shot sounds are labelled with the weapon that fired (the actor's
  `wpn_pkp` logged `wpn=-` before); `vis` lines add `out`, `rain`, `nvd`, `ek`.

### Required game data

- `gamedata/scripts/sivol/sivol_stealth_suspicion.script` (new scheme; hooks in
  `modules.script`, `xr/xr_logic.script`, `xr/xr_motivator.script`),
  `sivol_stealth_nvd.script` (new; hook in `sr/sr_light.script`), both registered in
  `ogse/ogse_signals_addons_list.script`; `sivol_stealth_cfg.script` values.
- `config/misc/all_outfits_nlc.ltx`: `stealth_visibility_k` keys.
- `particles/stealth_nvg/nvg_dot.pe` (from the Anomaly addon "Stealth" 2.31, with
  permission).

## nlc-3.589.5 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `A241D7FC2E7EEBA27A51440D1E6587953FA164A78F383FA764DF30EE84ED33A9`
- **Status:** runtime pending (stealth batch 2, `docs/STEALTH_DESIGN.md` section 14).

### NLC: stealth and perception (`xrGame/nlc_stealth.cpp/.h`)

New parameters are identity by default, so the exe alone behaves like nlc-3.589.4.

- **Suspicion decay** (`mem_hold_ms`, `mem_decay_s`; `visual_memory_manager.cpp`
  `update`): a stalker that stops evaluating the actor (out of its view cone, ray
  blocked) keeps its partial detection sum for `mem_hold_ms`, then drains it over
  `mem_decay_s` from the full threshold, instead of resetting it at once. Monsters and
  other targets keep the instant reset. `nolos` lines show `sum` and `left`.
- **Heard-shot hit record gate** (`fakehit_min_pow`; `sound_memory_manager.cpp`): a
  heard actor shot adds the actor to the listener's hit memory (an amount-0 record that
  turns into an enemy candidate once the squad is in combat) only at this weighted power
  or more. `snd` lines show `gated=1`.

### Required game data

- `config/creatures/m_stalker.ltx`: new `[stalker_vision_tower_sniper]`.
- `gamedata/scripts/sivol/sivol_stealth_cfg.script`: the new parameters and
  `vision_profiles` (applies the tower section to the Agroprom tower snipers on spawn).

## nlc-3.589.4 (2026-10-02)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `7C6BA53A0470FAB27DC01BF96CE15B113010BFEC3151178EA41CC3C21017589A`
- **Status:** runtime tested in the test install (2026-10-02, stealth checks 1 to 5 of
  `docs/STEALTH_DESIGN.md` 13.1); design and measurements in `docs/STEALTH_DESIGN.md`.

### NLC: stealth and perception (`xrGame/nlc_stealth.cpp/.h`)

All terms are parameters set from Lua (`sivol_stealth_cfg.script`); every engine default
is identity, so the exe alone behaves like nlc-3.589.3. The shipped script values are
listed under game data.

- **Vision terms for the actor as target** (`visual_memory_manager.cpp`):
  - AI sky light (`sky_k`, `sky_pow`, `sky_scale`): env hemisphere brightness x sky
    visibility added to the actor's luminosity for stalker observers. The renderer scales
    its sky term by `ps_r2_dhemi_sky_scale` (0.08), so before this, shade at noon read like
    night and only direct sun or static lamps mattered.
  - Near-range contrast (`near_k`, `near_range`), observer flashlight cone (`torch_k`,
    `torch_cone`; NPC torches are found in the torch slot or among attached items),
    muzzle flash after an unsuppressed actor shot (`flash_k`, `flash_ms`; hook in
    `CWeaponMagazined::OnShot`).
  - Rate factors: observer rank (`rank_k_novice/experienced/veteran/master`, thresholds
    from `[game_relations] rating`) and actor stance (`crouch_k`, `creep_k`); never inside
    `always_visible_distance`.
  - Actor speed from physics movement (`vel_physics`) instead of the position history,
    which alternated between real and doubled values.
  - Live overrides of the existing formula: `free_rate_mult`, `danger_rate_mult`,
    `monster_rate_mult`, `lum_factor_override`, `transparency_factor_override`.
- **Per-NPC vision sections:** `nlc_stealth_set_vision(id, free, danger)` reloads an
  observer's `CVisionParameters` (`CVisualMemoryManager::nlc_set_vision_sections`); lasts
  until the NPC reloads its sections.
- **Diagnostics** (off by default): per-observer `~ [stealth]` lines for vision factors
  (`vis`, `nolos`, `seen`), actor sounds heard by stalkers (`snd`, with the actor's weapon
  and suppressor state) and monsters (`msnd`), stalker enemy selection context (`enemy`),
  monster enemy acquisition source (`macq`); once per episode for `enemy` / `macq`; the
  visible-body helper (`actor_legs`) is skipped. Hooks in `sound_memory_manager.cpp`,
  `base_monster_feel.cpp`, `enemy_manager.cpp`, `monster_enemy_memory.cpp`,
  `script_game_object2/3.cpp` (script-induced awareness timestamps).
- **Lua globals:** `nlc_stealth_set/get/dump/watch/unwatch/unwatch_all/reset/last_seen/
  set_vision` (registered in `COMMON_AI/script_engine_export.cpp`). Debug parameter
  `force_profile` forces free or danger vision on watched observers.

### NLC: sound loader (`xrSound/SoundRender_Source_loader.cpp`)

- A `[path.with.dots]` section in the system ini now overrides only the keys it sets on
  top of the `.ogg` comment. Before, any such section skipped the comment, so unset keys
  (range, volume, sound type) fell back to engine defaults. The false "Missing
  ogg-comment" warning for overridden sounds is gone.

### Required game data

- `gamedata/scripts/sivol/sivol_stealth_cfg.script` (tuning values, registered in
  `ogse_signals_addons_list.script`), `sivol_stealth_test.script` (measurement harness).
- `config/creatures/m_stalker.ltx`: stalker vision sections (`always_visible_distance`
  2 when calm, `luminocity_factor` 0.8, danger `time_quant` 0.00286, `transparency_factor`
  1) and the new `[actor_step_manager]` with landing rows; `config/creatures/actor.ltx`
  points `step_params` at it.
- `config/ogg_comments_overrides.ltx`: `ai_dist` for every suppressed shot sound.

## nlc-3.589.3 (2026-10-01)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), unchanged.
- **exe SHA-256:** `E145FBA5C3671C8C4E8FCE113547E63B951C43D78B288ABA4D42453DA5877F5A`

### NLC

- Monster target selection (`monster_enemy_memory.cpp`, `monster_hit_memory.cpp`):
  `[monster_target_selection]` in `game_relations.ltx` sets `actor_bias`,
  `target_stickiness`, `hit_bonus` and `hit_bonus_time`, with optional per-monster
  overrides. Missing keys keep the original danger formula. `debug_log = true`
  logs every target switch.
- Duplet (`WeaponShotgun.cpp`): `duplet_on_alt_aim = true` fires both barrels from
  the alt-aim key on weapons without alt-aim zoom. Both shots raise the actor
  weapon-fire callback, so script recoil sees two cartridges. Optional
  `anm_shots_both` / `anm_shots_both_aim` HUD motions.
- Wound model (`EntityCondition.cpp`, `Wound.cpp`): `wound_model = 2` in a
  creature's condition section sums wound sizes and heals wounds in proportion to
  their size, so total bleeding is a fixed share of the damage dealt. Default 1
  keeps the original behaviour (actor and stalkers unchanged).
- Attack-on-move monsters (`base_monster`, attack states): `aom_close_melee_dist`
  switches to the standing melee state when the enemy is that close, until it
  moves past `MaxAttackDist`. Default 0 (off).
- Version text `nlc-3.589.3, OGSR main 2021123`.

### Required game data (same repository)

- `game_relations.ltx`: `[monster_target_selection]`; actor relation `-2` -> `-1`
  for flesh, dog, cat, chimera, giant, zombie, snork, fracture and zombi.
- Weapon configs: `duplet_on_alt_aim` and duplet HUD motions on the TOZ-66, the
  sawn-off TOZ-66, the TOZ-34 and the Ruzhye Orekha.
- Creature configs: `wound_model = 2` on dogs, cats, pseudodogs, boars and flesh;
  `aom_close_melee_dist = 1.6` on dogs.

## nlc-3.589.2 (2026-09-30)

- Server object destruction (`xrServer_process_event_destroy.cpp`): destroy
  events are flushed into a new event pack before the pack would exceed
  `NET_PacketSizeLimit` (fixed lost items when many objects were destroyed at
  once, e.g. Sidorovich's stock).
- **exe SHA-256:** `01026234925690EF58BE213DE2DE29558455F24F0C182FB99A8E74C5F11C1C0F`

## nlc-3.589.1 (2026-09-30)

- **Upstream base:** OGSR `main` `2021123` (2026-09-27), newer than release
  "3.589" (tag `3.548`). Previous NLC build: "3.526" (OGSR tag `3.525` + NLC,
  codev build of 2026-09-28).
- **exe SHA-256:** `5A3F8D71BA5DA732BA597C7C6697A0607F27D9E907594AA814BFCAAAE07C0CF3`

### From upstream OGSR

- DLSS quality presets (`r_aa_dlss_quality`: DLAA, Quality, Balanced,
  Performance, Ultra Performance) and DLSS model presets (`r_aa_dlss_preset`).
- FSR3 replaces FSR2 (`r_aa_mode st_opt_fsr3`, `r_aa_fsr3_quality`); FSR3 is
  linked into the exe, the `ffx_fsr2_*.dll` files are no longer used. DLSS SDK
  v310.7.0 (`nvngx_dlss.dll`).
- `g_weapon_bobbing`, `r_lens_flare_mode`, simulated fullscreen (`rs_fullscreen`),
  `input_exclusive_mode` setting, sun-shadow and water fixes, weather fixes,
  ImGui update, and more (103 upstream commits after `3.525`).

### NLC

- All NLC engine changes of the previous build carried over: `fl_hook` features
  (console commands, Lua API, knife combo), `.sq` archive support, gameplay, UI
  and script changes, `script_random`.
- Settings file stays `appdata/user.ltx` (upstream renamed it to `user_ogsr.ltx`).
- Active task is not switched by priority when `dont_switch_active_task_by_prio`
  is set in `external.ltx` (NLC sets it to `true`).
- Scripted aim sway: `CEffectorZoomInertion` honours `switch_zoom_osc(true)`
  instead of replacing the script's target with a random point (fixed a fast
  ADS camera shake).
- Weapon bobbing: `g_weapon_bobbing_ads_only` (bob only while aiming, regular
  walk animations otherwise) and `g_weapon_bobbing_mode` (off/always/aim) for
  the menu; fade-in restarts after a pause; walk animation is re-selected when
  leaving ADS while moving. Default: while aiming.
- Fresh-start defaults (no settings file): crosshair, dynamic crosshair and NPC
  info off; hard crosshair, status icons, 3D scopes and the dynamic item
  description window on.
- Version text `nlc-3.589.1, OGSR main 2021123` in the log and main menu.

### Required game data (same repository)

- Upstream 3.589 shaders as loose overrides in `gamedata/shaders/r3` (the engine
  crashes at startup without `temporal_resolve`), merged
  `models_selflight_det_3*.s`.
- Menu rows and strings for DLSS/FSR3 quality, DLSS model, sun flare style,
  fullscreen, weapon bobbing mode; `external.ltx`
  `dont_switch_active_task_by_prio = true`.

### Build

- Dependencies re-pinned in `nlc_tools/fetch_deps.ps1` to upstream's
  2026-09-27 set (mimalloc v3.5.1, DLSS v310.7.0, FidelityFX-SDK for FSR3).
- `nlc_tools/build_release.ps1` archives every exe with its PDB in
  `nlc_tools/builds/`.
