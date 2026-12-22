# Mapping guide

How to build a kart track in Hammer (Windows).

## 1. Hammer setup

1. Install the Source SDK Base 2013 Multiplayer tools on Windows (Steam, the Windows depot).
2. Copy this repository's `game/mod_hl2mp` folder to Windows (or reach it through a mapped drive). This is the mod's game directory.
3. Copy `game/mod_hl2mp/hl2kart.fgd` into the SDK's `bin` folder next to `hl2mp.fgd` and `halflife2.fgd`. `hl2kart.fgd` does `@include "hl2mp.fgd"`, which only resolves when they are in the same folder.
4. In Hammer open **Tools > Options > Game Configurations**, add a configuration and set:
   - Game Data files: the `hl2kart.fgd` path (remove the stock FGDs, it includes them).
   - Game Executable Directory: the Source SDK Base 2013 Multiplayer folder.
   - Game Directory: the copied `game/mod_hl2mp` folder.
   - Compile tools (`vbsp.exe`, `vvis.exe`, `vrad.exe`): the `bin` folder of the Windows depot.
5. Copy the compiled `.bsp` into `game/mod_hl2mp/maps/`.

## 2. Kart entities

| Entity | Type | Purpose |
| --- | --- | --- |
| `kart_race_manager` | point | One per map. Keyvalues `laps`, `track_name`, `kill_z` (optional: karts below this height respawn, see [Respawning](#respawning)), `music` and `music_final` (see [Music](#music)). Outputs for staging events: see [Race outputs](#race-outputs). |
| `kart_leader_camera` | point | A `point_camera` that chases the race leader, for `func_monitor` screens. See [Leader screen](#leader-screen). |
| `kart_start` | point | A grid slot (`grid`, lowest first). Karts spawn on the lowest free slot; at each race start they line up by the last race's finish order. |
| `kart_checkpoint` | brush trigger | Passed in `index` order (1, 2, 3...). Optional `respawn_target`: where karts that hit it last respawn. |
| `kart_finish` | brush trigger | The start/finish line (checkpoint 0). Optional `respawn_target` too. |
| `kart_respawn_zone` | brush trigger | Kill plane: karts entering it respawn at their last checkpoint. |
| `kart_boost_pad` | brush trigger | Boosts karts driving onto it. Keyvalues `boost_duration` (1 s), `boost_scale` (1.4), `cooldown` (1 s); output `OnBoost` (activator: the kart). See [Boost pads](#boost-pads). |
| `kart_start_lights` | point | The start-light tower prop (`models/kart/props/start_lights.mdl`). On race maps the race drives its lamps, see [The race flow](#5-the-race-flow). `skin` (also an input) lights a lamp: 0 off, 1 red, 2 yellow, 3 green. See [dressing-kit.md](dressing-kit.md). |
| `kart_path_node` | point | A point on the bots' racing line. Keyvalues `next`, `width`, `speed_scale`, `drift`. See [Racing line for bots](#4-racing-line-for-bots). |
| `kart_item_box` | point | A floating item box (`models/kart/items/item_box.mdl`, a 20-unit crate with its origin on its bottom). Keyvalues `respawn_time` (3 s), `scale` (1). Karts without an item take it; it comes back after `respawn_time`. |

## 3. Track rules

- A lap takes 60-90 seconds.
- Exactly one `kart_race_manager` and one `kart_finish`.
- 8 `kart_start` slots in a 2x4 grid, facing the track direction, with `grid` 0-7: 96 units apart across the track
  and 128 apart along it (the kart model is 112 x 70; its collision hull is 64 x 64 x 48).
- The grid sits just behind the `kart_finish`, clear of its trigger: lap 1 starts when a kart crosses the line after GO.
- Checkpoints about every 1500 units, plus one before and one after every shortcut, so a shortcut cannot skip a checkpoint.
- Checkpoint and finish triggers span the whole track width, wall to wall, and are tall, so karts cannot jump over them.
- Item boxes in rows of 3-5 across the track width, centered about 24 units above the road (the entity 14 units up), a few per lap.
- Put a `kart_respawn_zone` below the track and in every pit karts can't drive out of (or set the manager's `kill_z`).

### Respawning

A kart that enters a `kart_respawn_zone`, falls below the manager's `kill_z`, or whose driver types `kart_respawn` in the
console (once every `kart_respawn_cooldown`, 3 s) is put back on the track at the last checkpoint it hit (the
`kart_finish` counts), stopped and frozen for `kart_respawn_freeze` (0.75 s) behind a short fade. It keeps its lap and
checkpoints: a respawn costs only time. It lands at the checkpoint's `respawn_target` (any named point entity, e.g. an
`info_target`, with its facing) when set, else on the ground under the trigger's center, facing the next checkpoint's
center. Set a `respawn_target` where the center is a bad spot: over a gap, in a wall, on a jump. On a map without a
route a respawn uses the spawn points.

### Boost pads

A `kart_boost_pad` gives a kart that drives onto it a boost of `boost_duration` seconds at `boost_scale` times top speed
(a boost taken while boosting adds to what is left). Only entering the pad counts: a kart that stops on it isn't boosted
again until it leaves, and the same pad won't boost it again within `cooldown` seconds.

- Make it a thin brush trigger lying on the road, across the line karts take, 128-256 units long.
- The trigger is invisible, so show drivers where it is: put the boost pad model under it (a `prop_static` of
  `models/kart/props/boost_pad.mdl`, 128 x 96, chevrons along its facing; see [dressing-kit.md](dressing-kit.md)), or
  paint the road with `dev/dev_hazzardstripe01a`, `props/hazardstrip001a`, or `effects/com_shield002a`..`004a`
  (translucent, for a glowing look over the road).
- The boost is predicted: the driver's client knows every pad and starts the boost on the same command as the server,
  whatever the latency. Two things only the server knows, so they still cause one small correction
  (seen with `cl_showerror 1`): a pad with a filter entity, and a pad that was just enabled or disabled by an input.
- A map can have up to 32 pads. The server's console warns about any beyond that; those don't boost.

### Off-road

Karts are slower off the road: on the surfaces below, top speed and acceleration drop to 60% and steering to 85%
(`kart_offroad_speed_scale`, `kart_offroad_accel_scale`, `kart_offroad_grip_scale` in `cfg/kart_tuning.cfg`), and the rear
wheels throw up dust. A boost (mini-turbo, nitro, boost pad) ignores the penalty, so a shortcut across grass is worth an
item. No entity is needed: it follows the ground material's `$surfaceprop`.

| Off-road `$surfaceprop` | Stock materials with it (`nature/`) |
| --- | --- |
| `grass` | None of the ones listed in `valve-content.md`: HL2's grass floors are `dirt` |
| `dirt` | `dirtfloor*`, `grassfloor*`, most `gravelfloor*`, `mudfloor002a`, `mudfloor004a`/`b` |
| `mud` | `mudfloor001a`, `mudfloor005a` |
| `sand`, `antlionsand` | `sandfloor005a`, `sandfloor010a`, `blendsandsand008a`/`b` |
| `gravel` | `gravelfloor001a`, `gravelfloor002a_lowfriction` |

Everything else is road, including `concrete`, `rock`, `snow`, `ice`, `slipperyslime`, `metal`, `wood` and `default` (a
material without a `$surfaceprop`).

- What is under the kart's center counts, so two wheels on the grass cost nothing.
- A road that should be fast can't use a material from the table, however much it looks like a track.
- A blend material on a displacement has a second `$surfaceprop2` for its other texture. Many stock blends set only
  `$surfaceprop`, and then the whole displacement counts as that one, whatever is painted on it.
- Check a surface in the game: `sv_cheats 1; kart_debug 1` shows it in the `surface` row.
- Bots don't look for grass; keep the racing line on the road.

### Slopes, banks and jumps

- **Hills** slow karts down on the way up and speed them up on the way down: top speed (650) is about 605 / 695 on
  10 degrees, 561 / 739 on 20 and 520 / 780 on 30. `kart_slope_gravity` and `kart_slope_top_speed` tune it.
- **Ground up to 45 degrees** can be driven on in any direction. **Banks up to 60 degrees** can be driven along at
  200 or more (`kart_bank_min_speed`), not straight up; a slower kart slides down. Let the bank grow from flat over
  500 units or more, and build curves from triangular prisms so every top is planar.
- **Crests** where the road goes on: karts stay on it up to `kart_crest_speed` (700) and take off above that, so after a
  boost or a downhill run. The road has to bend by at least 5 degrees or so at one edge: a hill rounded off in smaller
  steps never throws a kart.
- **Jumps**: a ramp that ends in a drop throws the kart at any speed, without taking off horizontal speed. Leave a drop
  of 16 units or more behind the lip.
- `kart_test_slopes` has one of each to try ([asset-pipeline.md](asset-pipeline.md), "Slope test map").

### Wrong way

While the race runs, a kart that faces more than ~100° away from the line between its last and next checkpoint centers,
or drives backwards along it, for `kart_wrongway_time` (1 s) is flagged as going the wrong way (the HUD warns); it
clears after half a second facing forward. Keep checkpoints close enough that the straight line between two of them
follows the track roughly, especially around hairpins.

### Music

`kart_race_manager` picks the race music. Each player hears their own copy, at `kart_music_volume`.

| Keyvalue | Default | Plays |
| --- | --- | --- |
| `music` | `music/hl2_song20_submix0.mp3` | From GO until the player finishes. Empty uses the default; `none` plays no music. |
| `music_final` | empty | On the final lap: a 1 s cross-fade from `music`, after the `Kart.FinalLap` jingle. Empty keeps `music` playing. Not used in 1-lap races. |

- Name a track by file (`music/hl2_song14.mp3`) or by entry (`Kart.Music.hl2_song14`). Either way it needs a
  `Kart.Music.<file name>` entry in `game/mod_hl2mp/scripts/game_sounds_kart.txt`; a track without one is ignored, with
  a warning in the server console.
- A spectator hears the track for the lap of the kart they watch.
- `music/hl2_song20_submix4.mp3` is another mix of the default track, so the two make a pair.

## 4. Racing line for bots

Bots drive along a racing line made of `kart_path_node` point entities, chained like `path_track`:

- Give every node a name and set its `next` to the node that follows it in driving direction. The last node's `next` is the first node, so the chain is one closed loop.
- Place the nodes where a good driver goes: through the apex of each corner, using the whole road. Space them about 300-500 units apart on straights and closer (100-200) through corners. Put them at kart height (about 16 units above the road).
- `width` (default 128) is how far a bot may stray from the line on either side, to overtake or avoid other karts. Keep the line plus its width inside the walls.
- `speed_scale` (0.1 to 1, default 1) is the fraction of top speed bots aim for at the node. Use about 0.5 for hairpins and 0.7-0.8 for tight corners.
- `drift` hints that bots should drift through the corner that starts at the node.

On map load the race manager builds a smooth closed spline (Catmull-Rom) through the nodes. The line starts at the node nearest the `kart_finish`. The game warns in the console when the chain breaks (a node without `next`, a `next` that doesn't exist or isn't a `kart_path_node`), when nodes lead into the loop or aren't on it, and when the loop has fewer than 3 nodes.

To check it in game: `sv_cheats 1`, then `kart_debug_server 2` draws the line in green, its width either side and each node's settings. `kart_race_dump` lists the nodes in line order with their distance along the lap.

Then drive it with bots: `kart_bot_add [name]` adds one (`kart_bot_kick [name|all]` removes them, `kart_bot_quota` keeps a number of them in the game). Bots aim at the line about 160-384 units ahead, slow down for low `speed_scale` and for sharp stretches, drift where the line turns more than `kart_bot_drift_angle` (55) degrees within `kart_bot_drift_distance` (512) units (half the angle past a `drift` node), back up when they make no progress for 2 s and are put back on the line after 8 s. `kart_bot_debug 1` draws each bot's aim point (yellow, orange while drifting, red while backing up), the line it plans along in cyan and what it is doing. A map without a racing line leaves bots standing on the grid.

## 5. The race flow

On a map with a `kart_race_manager`, a `kart_finish` and at least one checkpoint, the game runs races instead of deathmatch (no frag limit, no teams); a map without them is free drive.

| State | What happens | Ends |
| --- | --- | --- |
| Waiting | Karts drive freely, laps don't count. | `kart_waiting_time` (3 s) after `kart_min_players` (1) karts are in, or as soon as every kart types `mp_ready_signal` (`ready`) in chat. |
| Countdown | Map entities reset, everyone respawned on the grid and frozen; `kart_countdown` events 3, 2, 1. | After `kart_countdown_time` (3 s): `kart_race_start`, `OnRaceStart`. |
| Racing | Laps count. Karts joining now drive but have no position until the next race. | The first kart finishes. |
| Finishing | The others keep racing. | Everyone finished, or `kart_finish_timeout` (30 s): the rest are placed as they run, as DNF. |
| Results | Karts frozen, finish order in chat. | After `kart_results_time` (10 s): the next map if `mp_timelimit` has run out, else Waiting. |

Every `kart_start_lights` on a race map follows along:

| State | Lamps |
| --- | --- |
| Waiting | Off. |
| Countdown | Red, flashing once with each HUD digit and beep (dark for the last 0.25 s of each second). |
| GO | Green for 3 s, then off until the next countdown. |

Restarting the race (`kart_race_restart`) or resetting it (`kart_race_reset`) turns a green lamp off; a reset during the countdown leaves the countdown running. The race overrides the entity's `skin` keyvalue and input; on a free drive map they stay in charge. The yellow lamp is unused by the race.

### Race outputs

`kart_race_manager` fires these, each once per race (`OnLeaderLap` once per lap), with players or only bots:

| Output | When | Activator |
| --- | --- | --- |
| `OnRaceReset` | Before the next race, once a countdown has begun: normally when the results end and Waiting starts. Not before the map's first race. | manager |
| `OnCountdownStart` | The countdown begins, karts on the grid. | manager |
| `OnRaceStart` | GO. | manager |
| `OnLeaderLap` | The first kart to start a lap crosses the line; the parameter is the lap (1 just after GO, up to `laps`). | that kart |
| `OnFinalLap` | The same moment for the last lap, after its `OnLeaderLap`. In a one-lap race that is the first crossing. | that kart |
| `OnFirstFinish` | The first kart finishes. `OnRaceFinish` is the same output under its older name. | the winner |
| `OnRaceEnd` | Everyone finished or timed out: the results come up. Not when a race is abandoned (restart, or everybody left). | manager |

- The game recreates most map entities before Waiting and again before the countdown, so doors, movers, props and relays
  are back in their placed state by themselves. Use `OnRaceReset` for what is kept: `func_brush`, `func_illusionary`,
  `env_fog_controller`, `env_wind`, `env_sun` and the others in `s_PreserveEnts` (`hl2mp_gamerules.cpp`).
- That cleanup also drops outputs still waiting on a delay. Use no delay on `OnRaceReset` (Waiting ends at once when
  everybody is ready, and bots always are), and delays under `kart_results_time` (10 s) on `OnRaceEnd`.
- To act on one lap, send `OnLeaderLap` to a `logic_case` (`InValue`, no parameter override) with the laps as its cases.
- `kart_race_reset` restarts the running race on the spot, so it fires `OnRaceReset` and `OnRaceStart` again.

### Leader screen

1. Place a `kart_leader_camera`, name it, and aim it at something worth showing while nobody races (the grid): that is
   its view outside the race.
2. Make a thin brush, `tools/toolsnodraw` with `dev/dev_tvmonitornonoise` on the face to watch (`dev/dev_tvmonitor1a` and
   `dev/dev_tvmonitor2a` add TV noise). Fit the texture to the face once (Hammer: Fit; it is 256 x 256) and keep the face
   square, as the picture is. Tie it to a `func_monitor` with the camera's name as its `target`.

The camera follows `chase_distance` (220) behind, `chase_height` (100) above and `chase_side` (0) to the right of the
leader, looking `look_height` (32) above its origin, and stays out of walls. When a kart has led for `hold_time` (1 s) the
camera glides to it in `blend_time` (0.75 s), or cuts when that is more than `cut_distance` (1024) away. Once the winner
is home it goes on to the best kart still racing.

- The view is a second render of the track, but only for players with a `func_monitor` in sight; the camera stands still
  while no player has its screen in their PVS. Hide screens from parts of the track where they don't matter.
- All screens show the same texture (`_rt_Camera`), so only one camera can feed screens visible at the same time. Switch
  between cameras with `SetOnAndTurnOthersOff`.
- It only draws for `func_monitor` screens, not for a model fed through an `info_camera_link`.
- `kart_debug_server 1` logs each time it changes kart, and whether it glides or cuts.

Console: `kart_race_restart` starts over from Waiting, `kart_race_reset` puts every kart back to lap 0 where it stands, `kart_race_dump` prints the state.

## 6. Materials and props

Use the Source materials and models listed in [`valve-content.md`](valve-content.md). Reference them by path; never copy Valve files into the repo.

## 7. Listing a track

The **Quick Race** dialog lists the tracks in `game/mod_hl2mp/scripts/kart_tracks.txt`, in that order. A new track needs a block there and no code change:

```
"track"
{
	"map"		"kart_example"
	"name"		"Example Track"
	"thumbnail"	"kart/tracks/kart_example"
	"laps"		"3"
}
```

| Key | Meaning |
| --- | --- |
| `map` | The map's file name without `.bsp`. If `maps/<map>.bsp` doesn't exist the track is left out, with a warning in the console. |
| `name` | The name in the list. Default: the map name. |
| `thumbnail` | A material under `materials/vgui/`, without extension. Optional: without one, or when it is missing, the dialog says "NO PICTURE". |
| `laps` | The laps the dialog starts at, 1 to 31. Default 3. Use the same number as the `laps` of the map's `kart_race_manager`. |

To make the thumbnail, take a 16:9 screenshot of the track (`cl_drawhud 0; screenshot`, saved in `game/mod_hl2mp/screenshots/`), save it as a 512 x 288 PNG in `assets_src/textures/tracks/` and convert it. The texture is stored at 512 x 256 and the dialog stretches it back:

```sh
tools/venv/bin/python tools/img2vtf.py assets_src/textures/tracks/kart_example.png vgui/kart/tracks/kart_example --type vgui
```

The dialog reads the list each time it opens, so you can edit it while the game runs. To have servers rotate to the track as well, add the map to `cfg/mapcycle.txt`.

## 8. Original design

Tracks must be original designs. Do not recreate tracks, layouts or art from other racing games.

## 9. Keeping the FGD in sync

Every ticket that adds or changes a kart entity (keyvalue, input or output) must update `game/mod_hl2mp/hl2kart.fgd` and this guide in the same pull request.

## 9. Generated maps

A map can also be written by a Python script instead of drawn in Hammer. `kart_arena` and `kart_bg` are: `assets_src/maps/kart_arena.py` and `kart_bg.py` hold the layouts, and the package [`assets_src/maps/kartmap/`](../assets_src/maps/kartmap/) next to them does the rest. It needs Python 3.10 or later and nothing else.

| Module | What is in it |
| --- | --- |
| `vmf.py` | `Map`: `box()`, `prism()`, `entity()`, `trigger()`, and `save()` to write the VMF. |
| `brushes.py` | `Face` (how one face looks), the brush shapes, and the tool materials `NODRAW`, `SKY` and `TRIGGER`. |
| `geom.py` | Vector maths, polygon winding, face planes. |

A script in `assets_src/maps/` looks like this:

```python
from kartmap import NODRAW, Face, Map

m = Map(sky="sky_day01_01")
road = Face("concrete/concretefloor033a", scale=0.5, rotation=90, lightmap=8)
m.box(0, 0, -64, 1024, 512, 0, {"top": road, "bottom": NODRAW, "side": NODRAW})
m.entity("info_player_deathmatch", (512, 256, 8), angles="0 0 0")
m.save("my_track.vmf")
```

Brushes take one material for all faces, or a dict with `top`, `bottom` and `side`. `side` can be a list with one entry per side, and a box also takes `south`, `east`, `north` and `west`. Each entry is a material path or a `Face`:

| `Face` setting | Default | Meaning |
| --- | --- | --- |
| `material` | | Material path, without `materials/` and `.vmt`. |
| `scale` | 0.25 | World units per texel, one number or `(u, v)`. |
| `shift` | `(0, 0)` | Texture offset in texels. |
| `rotation` | 0 | Degrees the texture is turned on the face. |
| `lightmap` | 16 | World units per lightmap texel, a whole number. Smaller gives sharper shadows, a bigger `.bsp` and a slower vrad. |
| `smoothing` | `()` | Smoothing group numbers, e.g. `(1,)`. Faces that share a group from 1 to 24 are lit as one curved surface; sharing one from 25 to 31 keeps the edge hard. |

After editing a script or the package, run the scripts and the tests, and commit the regenerated VMFs. The tests fail if a committed VMF differs from what its script writes, so don't edit those VMFs in Hammer: the next run would overwrite the change.

```sh
python3 assets_src/maps/kart_arena.py
python3 assets_src/maps/kart_bg.py
python3 assets_src/maps/test_kartmap.py
```

Compiling a VMF is described in [asset-pipeline.md](asset-pipeline.md).
