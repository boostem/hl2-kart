# Track dressing kit

Props and [materials](#track-materials) for dressing kart tracks that Source's own content lacks: tyre walls, ramps, a finish gantry, start lights, sign
boards and a boost pad. HL2 wasteland style (rusted steel, weathered wood, worn tyres, faded paint), all original and
built here in Blender (asset tier 3, see [modeling-guide.md](modeling-guide.md)).

![The dressing kit](images/dressing-kit.jpg)

Every prop faces +X (its front is the entity's facing in Hammer), has its origin on the floor, a `$surfaceprop`, a
simple convex collision mesh and one 512 texture. They are compiled with `$staticprop`, so they work as `prop_static`
(best for scenery: lit by the map's lighting, cheap) and as `prop_dynamic` (needed to change a skin while the map runs).
`prop_physics` is not supported (they have no prop data).

| Model (`models/kart/props/`) | Size (x y z) | Surface | Notes |
| --- | --- | --- | --- |
| `tire_wall_straight.mdl` | 128 x 26 x 32 | `rubbertire` | 5 stacks of 4 tyres, top layer painted red and white. Runs along X, centred: chain them every 128 units. |
| `tire_wall_corner.mdl` | 141 x 141 x 32 | `rubbertire` | A quarter circle of radius 128 around its origin, from (0, -128) to (128, 0). See [Tyre walls](#tyre-walls). |
| `ramp_small.mdl` | 64 x 96 x 16 | `metalpanel` | Steel deck on a welded frame, rising towards +X (14 degrees), open back. |
| `ramp_medium.mdl` | 128 x 128 x 32 | `metalpanel` | Same, 14 degrees. |
| `ramp_large.mdl` | 192 x 160 x 64 | `metalpanel` | Same, 18 degrees, X-braced back. |
| `finish_gantry.mdl` | 48 x 536 x 220 | `metal` | Two lattice towers and a truss across the track, 464 units clear between the towers and 144 under the chequered band. "SCRAPYARD GP" logo board on both faces. |
| `start_lights.mdl` | 28 x 28 x 161 | `metal` | Pole with a three-lamp head (red, yellow, green, top to bottom) facing +X. Skins: 0 all off, 1 red lit, 2 yellow lit, 3 green lit. |
| `sign_arrow_left.mdl` | 25 x 74 x 50 | `wood_panel` | Black board with yellow chevrons pointing left as seen from its front, on two posts. |
| `sign_arrow_right.mdl` | 25 x 74 x 50 | `wood_panel` | The same, pointing right. |
| `sign_hazard.mdl` | 25 x 74 x 50 | `wood_panel` | Yellow and black hazard stripes. |
| `boost_pad.mdl` | 128 x 96 x 2 | `metal` | A low steel plate with a glowing panel of chevrons that scroll towards +X, the way karts go. |

For scale: the kart is about 123 x 71 x 43 and the player 72 tall.

## Placing them

### Tyre walls

Straights run along X with their ends at x = -64 and 64, so put them 128 apart. The corner's origin is the centre of the
curve: with the corner at the origin and no rotation, a straight centred at (-64, -128) meets one end and a straight
turned 90 degrees centred at (128, 64) meets the other. Rotate all three together for other corners. Place them on
the 64 grid so the pieces line up.

### Ramps

A kart driving along the ramp's facing goes up the deck and leaves over the top edge (painted with hazard stripes).
Put them on flat road; the low edge is flush with the floor. Their collision is one wedge matching the deck.

### Finish gantry

Centre it on the finish line, facing along the track. It spans 464 units of road between its towers; for a narrower
road, sink the towers into the walls. The `kart_finish` trigger still marks the line: the gantry is only scenery.

### Start lights

Use the `kart_start_lights` entity (in `hl2kart.fgd`; Hammer shows the model): a solid `prop_dynamic` with this model by
default. Its `skin` keyvalue and input light a lamp (0 off, 1 red, 2 yellow, 3 green); on a race map the race switches
the lamps itself (see [mapping-guide.md](mapping-guide.md#5-the-race-flow)). Place it beside or above the grid, facing the karts. A `prop_static` of the model
works as fixed decoration, with its `skin` set in Hammer.

### Sign boards

Put arrow signs on the outside of corners, facing the karts coming in, with the arrow pointing the way the track turns.
The board is 14 to 46 units up; behind a 32-unit tyre wall, raise the sign 16-24 units so the arrows show over it.

### Boost pad

Lay a `prop_static` of `boost_pad.mdl` on the road under each `kart_boost_pad` trigger, facing the way karts drive (see
[mapping-guide.md](mapping-guide.md#boost-pads)). The trigger does the boosting; the model only shows where it is. Its
edges are bevelled and only 1.5 units high, so karts drive straight over it.

## Track materials

Road, ground, wall and metal materials in `game/mod_hl2mp/materials/kart/world/`. In Hammer, filter the texture browser
by the keyword `kart`. All are `%keywords kart,world`.

![Every track material tiled 2x2](images/track-materials.jpg)

Sizes are one repeat at Hammer's default texture scale of 0.25. Off-road surfaces slow karts down
([mapping-guide.md](mapping-guide.md#off-road)).

| Material (`kart/world/`) | Intended use | `$surfaceprop` | Size |
| --- | --- | --- | --- |
| `asphalt_clean` | The race surface | `concrete` | 256 x 256 |
| `asphalt_worn` | Cracked road: older stretches, pit lane, shortcuts that stay fast | `concrete` | 256 x 256 |
| `asphalt_wet` | Wet road with reflecting puddles: tunnels, halls, bridge approaches | `concrete` | 256 x 256 |
| `kerb_red_white` | Kerbs on the inside and outside of corners (brush faces) | `concrete` | 256 x 64, blocks of 64 |
| `line_white` | Overlay: road edge line, 12 wide | `concrete` | 128 x 16 |
| `line_yellow` | Overlay: centre line, pit lane edge | `concrete` | 128 x 16 |
| `line_dashed` | Overlay: lane line, dash and gap of 64 | `concrete` | 128 x 16 |
| `grid_slot` | Overlay: one starting box on the grid, one per slot | `concrete` | 128 x 128 |
| `finish_chequer` | Overlay: the finish line, squares of 32 | `concrete` | 256 x 64 |
| `concrete_wall` | Track walls, dam faces | `concrete` | 256 x 128 |
| `concrete_slab` | Jointed floor slabs: paddock, pit floor, hall floor | `concrete` | 256 x 256 |
| `concrete_stained` | Old walls and floors: retaining walls, underpasses | `concrete` | 256 x 256 |
| `grass` | Verges and infield (off-road) | `grass` | 256 x 256 |
| `dirt` | Bare ground (off-road) | `dirt` | 256 x 256 |
| `gravel` | Run-off beds (off-road) | `gravel` | 256 x 256 |
| `cliff_rock` | Cliffs and cuttings | `rock` | 256 x 256 |
| `blend_grass_dirt` | Displacements: `grass`, painted to `dirt` with vertex alpha | `grass`, `dirt` | 256 x 256 |
| `blend_rock_grass` | Displacements: `cliff_rock`, painted to `grass` with vertex alpha | `rock`, `grass` | 256 x 256 |
| `metal_painted` | Gates, bridge steel, machinery: green paint with rust | `metal` | 256 x 256 |
| `metal_rusty` | Old plate, pipes, scrap walls | `metal` | 256 x 256 |
| `chainlink` | Fences (alpha tested, seen from both sides) | `chainlink` | 128 x 128 |

- **Overlays** (`line_*`, `grid_slot`, `finish_chequer`): place with Hammer's overlay tool on the road faces. Lines run
  along U (the texture's width); set the overlay's U range to its length / 128 to repeat them. The front bar of
  `grid_slot` is at the top of the texture: turn it so the bar is ahead of the kart.
- **`asphalt_wet` and `metal_painted`** reflect `env_cubemap`: place cubemaps and run `buildcubemaps`.
- **`chainlink`**: put it on the two big faces of a thin brush with `tools/toolsnodraw` elsewhere, and tie it to
  `func_detail`. From far away the wires thin out.

Rebuild them from the CC0 sets (the packs are downloaded to a cache outside the repository):

```sh
tools/setup_venv.sh
tools/assets/fetch.py --all
tools/venv/bin/python assets_src/textures/world/build_world.py
tools/venv/bin/python assets_src/textures/world/contact_sheet.py
```

## Sources and rebuilding

Sources are under `assets_src/props/`:

- `build_props.py`: builds every prop's mesh, collision mesh, texture and QC (`blender -b -P assets_src/props/build_props.py [-- <prop> ...]`).
- `kit.py`: the shared helpers (shapes, procedural finishes baked with AO in Cycles, SMD export, QC).
- `make_materials.py`: draws the tiled textures (lamp lenses, chequer, boost glow) into `materials/`, and writes every VTF and VMT.
- `<prop>/`: each prop's baked `<prop>.png`, `<prop>.smd`, `<prop>_phys.smd` and `<prop>.qc`.
- `build_all.sh`: all three steps and studiomdl (`assets_src/props/build_all.sh [prop ...]`).

Materials are in `game/mod_hl2mp/materials/models/kart/props/`: one per prop (`VertexLitGeneric`), plus `checker`,
`lamp_red`, `lamp_yellow`, `lamp_green` (unlit glass) and their `_on` versions and `boost_pad_glow` (`UnlitGeneric`, so
they glow in the dark; the glow scrolls with a `TextureScroll` proxy).

Renders: `tools/blender/render_model.py` with `--texture-dir assets_src/props/<prop> --texture-dir assets_src/props/materials`.
