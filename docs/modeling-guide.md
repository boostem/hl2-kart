# Modeling guide

Models are built by Blender Python scripts in background mode, exported to SMD with Blender Source Tools (BST),
and compiled with `tools/wine/studiomdl.sh`. See [asset-pipeline.md](asset-pipeline.md) for the rest of the pipeline.

## Setup

```sh
tools/blender/install_bst.sh    # user add-on dir, no sudo, enables the add-on
```

## Scale and style

- 1 Blender unit = 1 Source unit = 1 inch. The player ("citizen") is 72 units tall; the buggy is about 120 long,
  70 wide and 50 tall.
- HL2-era low-poly props: hard-surface shapes, modest polycount (a few hundred to a few thousand triangles), baked
  AO optional.
- Texture size: model textures 512px at most, world textures (brush surfaces: ground, walls, signs) 2048px at most.
- The object origin is the model origin (BST exports relative to it). Put it on the floor, centred, facing +X.
- studiomdl turns every model 90 degrees about Z unless the QC says `$origin 0 0 0 -90`, so put that in the QC
  of a model that must face +X in game (karts, like the player). Check the result: the compiled `.mdl`'s hull
  (six floats at byte 104) should be longest along X.
- Asset tiers, Source-first: use Valve's own assets where they fit, then freely licensed ones recorded in
  `CREDITS.md`, and only then models built here.

## Required pieces

- A reference mesh and a collision mesh (`$collisionmodel`, convex pieces, simple). studiomdl finds the convex
  pieces by shared vertices, so shade the collision mesh smooth and give it no UVs; otherwise every triangle is its
  own piece and it warns "Model has 2-dimensional geometry". Several pieces need `$concave` in the block.
- `$surfaceprop` (e.g. `metal`, `wood`) and `$cdmaterials "models/<name>/"`; material names in Blender become the
  SMD material names looked up under `$cdmaterials`.
- Naming: lowercase, underscores. Folder `assets_src/<model>/` holds `build_<model>.py`, `<model>.smd`,
  `<model>_phys.smd` and `<model>.qc`. The Blender collection `<model>` is the reference mesh and `<model>_phys` the
  collision mesh.

## Building

```sh
blender -b -P assets_src/<m>/build_<m>.py          # builds the scene, exports SMDs, writes the QC
tools/wine/studiomdl.sh assets_src/<m>/<m>.qc      # compiles into game/mod_hl2mp/models/
```

`tools/blender/export_smd.py` has `export_smd(out_dir)` for build scripts (see
`assets_src/test/bst_cube/build_bst_cube.py` for a minimal example), and also runs on a `.blend`:
`blender -b m.blend -P tools/blender/export_smd.py -- --out assets_src/<m>/`.

## Importing third-party models

`tools/blender/import_model.py` turns a glTF/GLB, OBJ or FBX file into a prop laid out like the dressing kit's:
`<name>.smd`, `<name>_phys.smd`, `<name>.qc` and `<name>.png` in `assets_src/props/<name>/`, plus the VTF and VMT under
`game/mod_hl2mp/materials/models/kart/props/`. It needs Blender Source Tools (above) and `tools/venv`
(`tools/setup_venv.sh`).

```sh
blender -b -P tools/blender/import_model.py -- --help
blender -b -P tools/blender/import_model.py -- ~/packs/cone.glb traffic_cone --size 28 --surfaceprop rubber
tools/wine/studiomdl.sh assets_src/props/traffic_cone/traffic_cone.qc   # -> models/kart/props/traffic_cone.mdl
blender -b -P tools/blender/render_model.py -- --smd assets_src/props/traffic_cone/traffic_cone.smd \
  --texture assets_src/props/traffic_cone/traffic_cone.png --out /tmp/traffic_cone-renders
```

- **Licence first.** Only import what we may redistribute (CC0 preferred) and add a `CREDITS.md` row with the source
  URL. Keep the downloaded pack outside the repository; commit only the outputs above and the compiled model.
- **Size:** `--size 28 --axis z` makes the model 28 units along Z (the default axis). For a whole pack that should keep
  its proportions use `--scale` instead: 39.37 for a model in metres.
- **Facing and origin:** a glTF's front (+Z) ends up facing +X. If the `front` render shows another side, change
  `--yaw` (default 90). The origin is the bottom centre; `--origin center` or `keep` for others.
- **Triangles:** `--triangles 2000` decimates to that budget. Hard edges are set again from `--smooth-angle`
  (default 35), as the source's own normals are dropped.
- **Collision:** one convex hull by default. For something karts drive under or into, `--phys-boxes N` fits up to N
  axis-aligned boxes: one per loose part if there are at most N, otherwise by cutting up the bounds. Render
  `<name>_phys.smd` to check it. studiomdl's log should say `Model has N convex sub-parts`.
- **Texture:** always one per model. A model that uses one image keeps it and its UVs, flat colours become a palette
  of swatches, and anything else is baked to a new 512px atlas. Force one with `--texture keep|palette|bake`. Only
  the base colour is used: normal, roughness and emission maps are ignored, as are vertex colours that the material
  doesn't use, and baking loses transparency.
- **Weathering:** `--weather rust` or `dirt` bakes stains, rain streaks, dirt at the foot and ambient occlusion over the
  base colours, so that a flat-coloured model fits HL2's style. `--texture-size 1024` for a building-sized prop.
- **Boards and skins:** `--panel MATERIAL=a.png,b.png` shows an image on the faces of one source material, with the
  model's own UVs, and makes a skin per image. The materials are named after the images, so props can share them.
- **Hand-made collision:** meshes named `UCX_*` in the source file aren't drawn; each becomes one convex piece.
- The script overwrites its own earlier output, but not a prop whose QC something else wrote. Edits to the QC or VMT
  are lost on a new import.
- A GLB with meshopt compression fails to import when Blender was built without that decoder (`Meshopt decoder
  library not found`); use the pack's uncompressed glTF, FBX or OBJ.

`assets_src/props_imported/` is the worked example: `prepare.py` assembles props from a pack and `build_all.py` holds
the import options of each (see [dressing-kit.md](dressing-kit.md#trackside-props)).

`tools/blender/test_import_model.sh` is the self-test (nothing is written to the repository). Its models are in
`assets_src/test/import_model/`, built by `make_test_models.py`.

## Renders for model PRs

Every model PR attaches four renders: `front`, `side`, `3q` and `scale` (the model beside a 72-unit "citizen" box,
and with `--buggy` the buggy's bounding box).

```sh
blender -b -P tools/blender/render_model.py -- --smd assets_src/<m>/<m>.smd --out /tmp/<m>-renders --buggy
blender -b m.blend -P tools/blender/render_model.py -- --out /tmp/<m>-renders
```

`--texture assets_src/<m>/<m>.png` shows the base texture on the model instead of flat material colours.

`--shaded` renders front, side and 3q lit instead, as a rough preview of the phong materials (`--tint R,G,B` for the
kart colour, `--envmap N` for the `$envmaptint`): use it for material changes, which the flat render doesn't show.

Attach the PNGs to the ticket; don't commit them.

## Phong materials

The karts, item box, hubcap, nitro can and seeker are `VertexLitGeneric` with `$bumpmap`, `$phong`, `$rimlight` and a
masked `$envmap env_cubemap`. Their build scripts bake `<name>_normal.png` (rounded edges, panel lines; alpha is the
specular and reflection mask) and `<name>_exponent.png` (red: phong exponent, alpha: rim mask) with
`tools/blender/bake_maps.py`; the per-part values and panel lines are tables there and in the build scripts.
`tools/phong_materials.py` writes the VMTs: don't edit those by hand. The kart colour is the entity's render colour,
which tints the diffuse only. Reflections need a map with built cubemaps (`buildcubemaps`).

## Models

- `assets_src/kart_racer/`: the racer kart (`models/kart/kart_racer.mdl`), the default `kart_model`: a cartoon racer
  go-kart with a rounded tub, wide bumpers, fat tyres, a rear engine with twin pipes and a wing. About 123 x 71 x 43,
  ~5100 triangles, near-white paint so `cl_kart_color` tints it. Same attachments, texture bake and build steps as
  the scrap kart below, with `kart_racer` for `kart_scrap`. Attachments `grip_l` and `grip_r` on the steering wheel
  rim are where the driver's hands go.
- Kart bones: both karts are rigged by `tools/blender/kart_rig.py`, and the client poses the bones for every kart on
  screen (`C_HL2MP_Player::BuildTransformations`), so there are no pose parameters. Each turns about its local Z.

  | Bone | Parent | Moves | Tuning (0 is off) |
  | --- | --- | --- | --- |
  | `body` | `root` | Rolls out of turns, more in a drift; pitches with acceleration; squashes on landing. Carries the driver, `exhaust` and `item_hold`. | `kart_body_roll`, `kart_body_drift_lean`, `kart_body_pitch`, `kart_body_squash` |
  | `steering_wheel` | `body` | Follows the front wheels | `cl_kart_steer_ratio` |
  | `steer_fl`, `steer_fr` | `root` | Steer with Ackermann angles, counter-steer in a drift | `cl_kart_steer_angle`, `cl_kart_steer_speed`, `cl_kart_steer_drift_counter` |
  | `spin_fl`, `spin_fr` | `steer_fl`, `steer_fr` | Roll with the speed; the radius is the bone's height | `kart_wheel_spin` |
  | `spin_rl`, `spin_rr` | `root` | The same | `kart_wheel_spin` |

  The wheels stay on the ground while the body leans. A model without these bones stays rigid.
- `assets_src/items/`: the item models in `models/kart/items/`, all built by `build_items.py` with the dressing kit's
  shapes and baked finishes (`assets_src/props/kit.py`); `make_materials.py` draws the other textures and writes the
  materials. The item table in `kart_items.cpp` holds every path (the `none` row: the item box).

  | Model | Size (x y z) | Origin | Used by |
  | --- | --- | --- | --- |
  | `item_box.mdl` | 21 x 21 x 21 | bottom | `kart_item_box`: an orange steel-banded crate, a glowing (`$selfillum`, pulsing) amber hazard diamond with a bolt on each side and the top. Scale 1 by default. |
  | `hubcap.mdl` | 18 x 18 x 3 | centre, lying flat | `kart_proj_hubcap`, spun by its yaw. Chrome (`$envmap`). |
  | `nitro_can.mdl` | 8 x 8 x 17 | bottom | The spent can tossed off the back of the kart when a Nitro Can is used (a client gib, `te->BreakModel`). Dented blue bottle, brass valve, gauge. |
  | `oil_slick.mdl` | 69 x 67 x 0 | on the ground | `kart_hazard_oil`: a flat puddle, translucent with a normal map and phong sheen. The client scales it (a blob in the air, spreading as it lands) and fades it out. |
  | `seeker.mdl` | 18 x 16 x 12 | centre | `kart_proj_seeker`: a small blue-grey drone with a glowing eye at the front, swept fins and a thruster. |
  | `buffer.mdl` | 146 x 102 x 12 | centre | The Buffer shield (`C_KartBuffer`, client only), a band round the kart at the hull's centre: additive, a scrolling hexagon shimmer. |

  Rebuild all (or name some):

  ```sh
  assets_src/items/build_all.sh [item ...]
  ```
- `assets_src/kart_driver/`: the kart driver's seated animations (`models/kart/driver_anims.mdl`), an
  animation-only model for the ValveBiped skeleton. `kart_drive_idle` sits the driver in the racer kart (pelvis on
  `cl_kart_driver_seat`, feet on `cl_kart_driver_feet`, palms on `grip_l`/`grip_r` at ten to two) and blends over
  the `lean` pose parameter (-1 left .. 1 right); its `kart_head_yaw` autolayer turns the head over `head_yaw`
  (-60 .. 60 degrees, positive left). The pose is built from code on the skeleton the script reads from the SDK's
  `models/player/male_anims.mdl` at build time; its SMDs and QC go to the gitignored `generated/`. The client
  (`C_KartDriver`) copies the bone rotations onto the driver's own player model by name, so it serves every
  citizen and combine model, then IKs the feet to the pedals and the palms to the grips, turning with the
  steering wheel. Rebuild (`--preview DIR` renders the pose as a stick figure in the kart):

  ```sh
  blender -b -P assets_src/kart_driver/build_kart_driver.py
  tools/wine/studiomdl.sh assets_src/kart_driver/generated/kart_driver.qc
  ```
- `assets_src/kart_scrap/`: the scrap kart (`models/kart/kart_scrap.mdl`), the earlier default, still available as
  `kart_model models/kart/kart_scrap.mdl`. About 112 x 70 x 50, ~3300 triangles, one 512 texture baked from procedural materials and AO in Cycles. Attachments `wheel_fl`,
  `wheel_fr`, `wheel_rl`, `wheel_rr` (tyre contact patches on the floor), `exhaust` (pointing out of the pipe),
  `vehicle_driver_eyes` and `item_hold` (behind the kart). `kart_debug_server 1` draws them in game. Rebuild:

  ```sh
  blender -b -P assets_src/kart_scrap/build_kart_scrap.py
  tools/venv/bin/python tools/phong_materials.py   # both karts' VTFs and VMTs
  tools/wine/studiomdl.sh assets_src/kart_scrap/kart_scrap.qc
  ```
