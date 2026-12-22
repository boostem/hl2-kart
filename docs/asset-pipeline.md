# Asset pipeline

One-time setup (no sudo; creates `tools/venv`, which is gitignored):

```sh
tools/setup_venv.sh
```

Needs `python3`, `ffmpeg` and `lame` on the PATH. `tools/test_assets.sh` is a self-test of the tools below; it also
needs ImageMagick (`magick`). Set `VTF2TGA` to the Linux SDK's `bin/linux64/vtf2tga` to check the VTF with Valve's
reader too.

## Asset policy

Take what makes the mod better from wherever it is, as long as it is legal to ship in a free, non-commercial mod.

| Allowed | Not allowed |
| --- | --- |
| CC0, CC BY, CC BY-SA, CC BY-NC, OGA-BY, MIT/BSD-style, royalty-free "use in your game" licences (Sonniss GDC, Pixabay, Mixkit, Kenney) | Content ripped from commercial games (nothing from Nintendo or any kart game), "personal use only", no licence stated |

- Record the author and licence, whatever it is, in [`CREDITS.md`](../CREDITS.md), and for a downloaded pack also in
  the [manifest](#third-party-packs).
- The licence conditions still apply: name the author where asked, keep converted share-alike files under their
  licence, and keep the mod free while it holds anything non-commercial.
- The Sonniss, Pixabay and Mixkit sound effect licences allow use in a game but not passing the files on by
  themselves, and this repository is public. Prefer CC0 or CC BY where there is a choice. Mixkit's *music* licence
  excludes video games, so it isn't a "use in your game" licence.
- Never copy Valve files into the repo, and never commit raw downloaded packs: only converted outputs and their
  `CREDITS.md` rows.

`tools/release/credits_audit.py` fails for a `CREDITS.md` row whose licence is missing, `unknown`, `proprietary` or
`personal use only`. No tool can tell that a file was ripped from a game: check where it came from.

## Third-party packs

`assets_src/third_party/manifest.json` lists the downloaded packs, and `tools/assets/fetch.py` (standard library only)
fetches them:

```sh
tools/assets/fetch.py <id>...          # download, check the sha256, unpack
tools/assets/fetch.py --all            # every pack
tools/assets/fetch.py --list           # id, licence, author and whether it is downloaded
tools/assets/fetch.py --verify [<id>]  # check the manifest and the cached downloads, without downloading
```

A pack goes to `$KART_ASSET_CACHE/<id>` (default `~/.cache/hl2kart-assets/<id>`; a cache inside the repository is
refused): `download/` is the pack as downloaded, `files/` what was unpacked from it. `files/` is replaced on every run
and only exists when the run succeeded. Zips and tars are unpacked; anything else (a `.wav`, a `.glb`) is copied as it
is; 7z and rar are not supported. An archive with a path that leaves the unpack directory, or a tar with links, is
refused.

The manifest is `{"packs": [<entry>, ...]}`:

| Field | Required | Meaning |
| --- | --- | --- |
| `id` | yes | Lowercase letters, digits, `.`, `_`, `-`; unique. Names the cache directory |
| `url` | yes | Direct link to the file (`https`, `http` or `file`) |
| `sha256` | yes | Checksum of the downloaded file |
| `licence` | yes | SPDX id (`CC0-1.0`, `CC-BY-4.0`, `MIT`), or a short name (`Pixabay`) for royalty-free licences without one |
| `licence_url` | with a short name | The licence's text |
| `author` | yes | Who to credit |
| `source_page` | yes | The page the pack and its licence were found on |
| `files` | no | What to unpack: paths inside the archive, `*` matches anything (also across `/`). Default: everything |
| `also` | no | More files of the same pack, for a model that isn't one archive (a Poly Haven glTF with its `.bin` and textures): a list of `{"url", "sha256", "path"}`, `path` being where it goes under `files/` |

```json
{
  "packs": [
    {
      "id": "example-pack",
      "url": "https://example.com/example-pack.zip",
      "sha256": "0000000000000000000000000000000000000000000000000000000000000000",
      "licence": "CC-BY-4.0",
      "author": "Example Author",
      "source_page": "https://example.com/example-pack",
      "files": ["models/*.glb"]
    }
  ]
}
```

The tool refuses a missing, `unknown`, `proprietary` or `personal-use-only` licence, and prints a note for one that
needs a credit or is share-alike, non-commercial, no-derivatives or not to be passed on by itself. A missing `author`
or `source_page` is also only a note, but fill them in.

To add a pack: write the entry with a `sha256` of 64 zeros, run `fetch.py <id>` and copy the checksum from the
mismatch error, after checking the download really is the pack (its licence file, its size). Some sites (Kenney among
them) refuse downloads from scripts: the error says where to save the file you download in a browser, and the next run
checks and unpacks it.

## Textures

```sh
tools/venv/bin/python tools/img2vtf.py <image> <material path> [--type model|world|vgui] [--normal <image>] [--surfaceprop NAME] [--metal]
# e.g.
tools/venv/bin/python tools/img2vtf.py crate.png props/crate01 --type model --normal crate_n.png
```

- `<material path>` is relative to `game/mod_hl2mp/materials/`, without extension.
- Writes `<path>.vtf` and `<path>.vmt` there. Images are resized to a power of two (max 2048 for `--type world`,
  1024 otherwise).
- VTF 7.2, full mip chain, DXT1 when the image has no alpha, DXT5 when it does.
- VMT shader: `VertexLitGeneric` for `--type model` (default), `LightmappedGeneric` for `--type world`, with
  `$basetexture` and `$surfaceprop`. `--normal` writes `<path>_normal.vtf` and sets `$bumpmap`; `--metal` adds
  `$envmap env_cubemap` and `$envmaptint`. Colour choices are up to the artist; edit the VMT as needed.
- Check a result: `vtf2tga -i <file>.vtf -o out.tga` (Linux SDK, `bin/linux64`).

### PBR texture sets

`tools/pbr2source.py` turns a PBR texture set, as downloaded from ambientCG or Poly Haven, into a world material:

```sh
tools/venv/bin/python tools/pbr2source.py <set dir> <material path> [--blend <second set>] [--shiny] [--surfaceprop NAME] [--max-size N] [--normal-max-size N]
# e.g.
tools/venv/bin/python tools/pbr2source.py ~/Downloads/Asphalt012_1K-JPG kart/world/asphalt01 --shiny --surfaceprop concrete
tools/venv/bin/python tools/pbr2source.py sets/grass kart/world/grass_dirt --blend sets/dirt --surfaceprop grass
```

`<set dir>` holds one set's images (not searched recursively; PNG, JPEG, TGA, TIFF or BMP, not EXR). Maps are told
apart by the end of the file name, ignoring case and a trailing resolution such as `_2k`:

| Map | File name ends in | Needed |
| --- | --- | --- |
| Colour | `Color`, `diff`, `diffuse`, `col`, `albedo` | yes |
| Normal, DirectX | `NormalDX`, `nor_dx` | one of the two |
| Normal, OpenGL | `NormalGL`, `nor_gl` | one of the two |
| Roughness | `Roughness`, `rough` | no (without it the surface reflects nothing) |
| Ambient occlusion | `AmbientOcclusion`, `ao` | no |

Everything else (Displacement, Opacity, previews, ...) is ignored. It writes:

- `<path>.vtf`: the colour map, multiplied by the ambient occlusion. A colour map's own alpha is kept.
- `<path>_normal.vtf`: the normal map in Source's DirectX convention (green down). The DirectX one is taken when a
  set has both; an OpenGL one gets its green channel flipped (decided by the file name, not the pixels). The alpha is
  the specular mask: inverted roughness.
- `<path>.vmt`: `LightmappedGeneric` with `$basetexture`, `$bumpmap`, `$surfaceprop` and `%keywords` (the folders of
  `<material path>`, for Hammer's texture browser filter).
- `--shiny` adds `$envmap env_cubemap` with `$normalmapalphaenvmapmask`. The map needs `env_cubemap` entities and
  `buildcubemaps`.
- `--blend <second set>` adds `<path>_blend.vtf` and `<path>_blend_normal.vtf` and makes it a `WorldVertexTransition`
  for displacements: the first set where the vertex alpha is 0, the second where it is 255. On an ordinary brush face
  vbsp uses only the first set. `--surfaceprop` covers both (add `$surfaceprop2` by hand if they differ). With
  `--shiny` it also writes `<path>_blendmod.vtf`, a flat `$blendmodulatetexture`: without one the shader applies the
  first set's specular mask to both.
- `--max-size` caps the longer side: a power of two, default 1024, at most 2048 (for large world surfaces; models
  stay at 512, see [modeling-guide.md](modeling-guide.md)). Sides are rounded to the nearest power of two.
- `--normal-max-size` caps the normal map alone, to save space where only the colour map needs the detail.

Commit only the converted `.vtf` and `.vmt` files, with a `CREDITS.md` row, never the downloaded pack.

## Sounds

```sh
tools/snd_convert.sh <in> <out.wav>   # SFX: 44.1 kHz, 16-bit PCM, mono
tools/snd_convert.sh <in> <out.mp3>   # music: ~160 kbps, 44.1 kHz stereo
```

Verify with `ffprobe`. Source loops a WAV from its `cue` chunk, and ffmpeg drops those, so for a looping sound run
afterwards:

```sh
tools/venv/bin/python tools/wav_loop.py <out.wav>   # adds a cue point at sample 0
```

### Kart soundscript entries

Every `Kart.*` entry in `game/mod_hl2mp/scripts/game_sounds_kart.txt` plays Source content by path (tier 1: no files
are added to the repository, see `docs/valve-content.md`), so none needs a `CREDITS.md` row. Volumes run 0.5-1.0 and
sound levels 70-85 dB for in-world sounds (`SNDLVL_NONE` for HUD sounds), in line with similar sounds. The
`Kart.Music.*` entries play `#music/*.mp3` from the HL2 content.

| Entry | Source file(s) |
| --- | --- |
| `Kart.EngineIdle` | `vehicles/v8/v8_idle_loop1.wav` |
| `Kart.EngineRev` | `vehicles/v8/v8_firstgear_rev_loop1.wav` |
| `Kart.Skid` | `vehicles/v8/skid_normalfriction.wav` |
| `Kart.Impact` | `vehicles/v8/vehicle_impact_medium1.wav`, `vehicles/v8/vehicle_impact_medium2.wav`, `vehicles/v8/vehicle_impact_medium3.wav`, `vehicles/v8/vehicle_impact_medium4.wav` |
| `Kart.ItemPickup` | `items/ammocrate_open.wav` |
| `Kart.ItemRespawn` | `items/suitchargeok1.wav` |
| `Kart.RouletteTick` | `buttons/lightswitch2.wav` |
| `Kart.Checkpoint` | `buttons/blip1.wav` |
| `Kart.LapComplete` | `buttons/button3.wav` |
| `Kart.Respawn` | `physics/metal/metal_box_impact_hard1.wav`, `physics/metal/metal_box_impact_hard2.wav`, `physics/metal/metal_box_impact_hard3.wav` |
| `Kart.HitImpact` | `physics/metal/metal_box_impact_hard1.wav`, `physics/metal/metal_box_impact_hard2.wav`, `physics/metal/metal_box_impact_hard3.wav` |
| `Kart.HitSpinout` | `vehicles/v8/vehicle_rollover1.wav`, `vehicles/v8/vehicle_rollover2.wav` |
| `Kart.BoostPad` | `ambient/machines/thumper_hit.wav` |
| `Kart.WrongWay` | `buttons/button10.wav` |
| `Kart.FinalLap` | `buttons/button17.wav` |
| `Kart.Finish` | `buttons/button14.wav` |
| `Kart.CountdownBeep` | `buttons/button17.wav` |
| `Kart.CountdownGo` | `plats/elevbell1.wav` |
| `Kart.Nitro` | `vehicles/v8/v8_turbo_on_loop1.wav` |
| `Kart.OilThrow` | `vehicles/airboat/pontoon_splash1.wav` |
| `Kart.OilLand` | `vehicles/airboat/pontoon_splash2.wav` |
| `Kart.HubcapThrow` | `weapons/slam/throw.wav` |
| `Kart.HubcapBounce` | `physics/metal/metal_sheet_impact_hard2.wav`, `physics/metal/metal_sheet_impact_hard6.wav`, `physics/metal/metal_sheet_impact_hard7.wav`, `physics/metal/metal_sheet_impact_hard8.wav` |
| `Kart.HubcapBreak` | `physics/metal/metal_sheet_impact_hard2.wav`, `physics/metal/metal_sheet_impact_hard6.wav`, `physics/metal/metal_sheet_impact_hard7.wav`, `physics/metal/metal_sheet_impact_hard8.wav` |
| `Kart.SeekerLaunch` | `npc/roller/mine/combine_mine_deploy1.wav` |
| `Kart.SeekerLoop` | `npc/roller/mine/rmine_movefast_loop1.wav` |
| `Kart.SeekerLock` | `npc/roller/mine/rmine_blip1.wav` |
| `Kart.SeekerHit` | `npc/roller/mine/rmine_shockvehicle1.wav`, `npc/roller/mine/rmine_shockvehicle2.wav` |
| `Kart.SeekerExpire` | `npc/roller/mine/combine_mine_deactivate1.wav` |
| `Kart.BufferUp` | `buttons/button1.wav` |
| `Kart.BufferPop` | `physics/glass/glass_sheet_break1.wav` |

## Compiling models and textures on Linux

The model and texture compilers only exist as Windows executables, so `tools/wine/` runs them under wine from the
Windows depot of app 243750. Needs `wine` and a prefix; paths live in `tools/wine/env.sh` and can be overridden
from the environment:

| Variable        | Default                                                                   |
| --------------- | ------------------------------------------------------------------------- |
| `SDK2013_WIN`   | `$HOME/sdk2013mp_win` (Windows depot; tools in `bin/`)                    |
| `WINEPREFIX`    | `$HOME/.wine-sdk2013`                                                     |
| `SDK2013_LINUX` | `$HOME/.local/share/Steam/steamapps/common/Source SDK Base 2013 Multiplayer` |

`env.sh` also sets `WINEDEBUG=-all` and provides `winpath` (Linux path to `Z:\...`). The scripts need no other
environment and run headless, e.g. from a clean shell: `env -i HOME=$HOME bash tools/wine/studiomdl.sh ...`.

```sh
tools/wine/studiomdl.sh assets_src/test/test_cube/test_cube.qc   # -> game/mod_hl2mp/models/<$modelname>
tools/wine/vtex.sh assets_src/test/test_cube/test_cube.tga       # -> game/mod_hl2mp/materials/models/test/test_cube.vtf
tools/wine/vtex.sh <image.tga|psd> <material dir>                # material dir relative to materials/
```

- `studiomdl.sh <file.qc> [options]` runs `studiomdl.exe -game <tools gamedir> -nop4 -verbose <qc>`. The model
  lands where the QC's `$modelname` says, under `game/mod_hl2mp/models/`. Commit the `.mdl`, `.vvd`, `.dx90.vtx`
  and `.phy`; the `.sw.vtx` and `.dx80.vtx` it also writes are gitignored (SDK 2013 MP doesn't load them).
- `vtex.sh <image> [material dir]` runs `vtex.exe -nopause -game <tools gamedir> -outdir <dir> <image>`. Without
  a material dir it reads `$basetexture` from a sibling `<image>.vmt` and copies that VMT next to the VTF. vtex
  options (`nomip 1`, `clamps 1`, `normal 1`, ...) go in a sibling `<image>.txt`, which vtex picks up itself.
  vtex skips a texture whose source hasn't changed ("is up-to-date").
- Both exit non-zero when the tool fails.
- Check the results: `head -c4 file.mdl` prints `IDST` (`file` just says "data"); for the VTF run
  `LD_LIBRARY_PATH=$SDK2013_LINUX/bin/linux64 $SDK2013_LINUX/bin/linux64/vtf2tga -i file.vtf -o out.tga`.

### The tools game dir

Without Steam running in the prefix, the `|appid_243750|` search paths in `game/mod_hl2mp/gameinfo.txt` can't
resolve. So the tools get their own game dir, `tools/wine/gamedir/`, which is **only for the compilers** (the game
never reads it). Its `gameinfo.txt` mounts the mod and the Linux SDK's `hl2mp`, `hl2_complete`, `hl2` and
`platform` folders and VPKs by absolute `Z:\` path. studiomdl writes to `<gamedir>/models/`, so the game dir's
`models` and `materials` are symlinks into `game/mod_hl2mp/`. When `SDK2013_LINUX` isn't the default path,
`env.sh` writes a copy of the game dir with your path to `~/.cache/hl2kart-tools-gamedir/` and uses that instead.

### Test model

`assets_src/test/test_cube/` is a hand-written 48-unit cube (one bone, `test_cube.smd`, `test_cube_phys.smd`,
`test_cube.qc`) with a 64x64 texture made with ImageMagick:

```sh
magick -size 64x64 xc:'#6f7a6a' -fill none -stroke '#3f463c' -strokewidth 4 -draw 'rectangle 3,3 60,60' \
  -strokewidth 2 -draw 'line 8,8 55,55' -alpha off -depth 8 -type TrueColor -compress none test_cube.tga
```

In game: `sv_cheats 1; prop_physics_create test/test_cube.mdl`.

### Windows-only (or untested under wine)

- `hammer.exe`, `hlmv.exe`, `hlfaceposer.exe`: GUI tools. Not tried here, since these scripts run headless with no
  display. They may run under wine on a desktop session, but nothing in the pipeline depends on them.
- The 64-bit builds in `bin/x64/` aren't used; the 32-bit tools in `bin/` work in the 64-bit (WoW64) prefix.
- Wine itself can print `MESA-EGL: warning: ...` lines when `DISPLAY` is set; they are harmless and don't show in
  a clean shell.

## Compiling maps on Linux

The map compilers run under wine the same way, with the same settings (`tools/wine/env.sh`) and tools game dir:

```sh
tools/wine/compile_map.sh assets_src/maps/kart_arena.vmf           # fast: vvis -fast, vrad -fast
tools/wine/compile_map.sh assets_src/maps/kart_arena.vmf --final   # full vvis, vrad -both -final (HDR too)
```

- `compile_map.sh <map.vmf> [--final]` copies the VMF to a build dir outside the repo (`$KART_MAP_BUILD`, default
  `~/.cache/hl2kart-maps/<map>/`, where the `.prt`, `.lin`, `.log` and each tool's output `vbsp.out`, `vvis.out`,
  `vrad.out` stay), runs vbsp, vvis and vrad, and copies the `.bsp` to `game/mod_hl2mp/maps/`.
- It stops with an error when vbsp reports a leak (the pointfile is the `.lin` in the build dir) or any tool fails.
  vbsp still prints `Could not locate 'GameData' key` (that is Hammer's FGD setting) and vrad
  `Couldn't open texlight file ... lights.rad` (no texture lights); both are harmless.
- The fast compile has LDR lighting only, which the game falls back to with HDR on. Use `--final` before a release.
  The kart arena takes seconds either way.
- The single tools take their options before the map, e.g. `tools/wine/vvis.sh -fast <map>.bsp` or
  `tools/wine/vrad.sh -both -final <map>.bsp`; each adds `-game <tools gamedir>` and writes next to the map.
- Commit a compiled `.bsp` only if it is under 10 MB.

### Kart test arena (`kart_arena`)

`assets_src/maps/kart_arena.vmf` is plain text, written by `assets_src/maps/kart_arena.py` (standard library only:
`python3 assets_src/maps/kart_arena.py`) so the banked curve's and ramps' planes needn't be typed by hand. Edit the
layout in the script, regenerate the VMF, compile, and commit all three. The VMF opens in Hammer too. The brush and VMF
code is the package `assets_src/maps/kartmap/` (see [mapping-guide.md](mapping-guide.md#9-generated-maps)).

- A 6144 x 6144 x 1024 box sealed by `tools/toolsskybox` brushes, skybox `sky_day01_01`, one `light_environment`.
  Floor `concrete/concretefloor011a`, 128-high perimeter walls `concrete/concretewall004a`.
- A 3584 x 3584 central island, 128 high, makes a 1216-wide lane round it, driven counter-clockwise seen from above.
- **Race**: a `kart_race_manager` (3 laps, track name "Kart Arena"). The loop is driven counter-clockwise: south
  straight east, banked curve, east lane north, north lane west, west lane south, back to the line.
- **Start/finish**: `kart_finish` across the south lane at x -1536, wall to island and 512 tall, with a
  `dev/dev_hazzardstripe01a` overlay painted along it (on a floor brush of its own: vbsp allows an overlay 64 faces)
  and a cone at each end. 8 `kart_start` (grid 0-7) in a 2x4 grid, 96 apart, behind it facing east, pole on the
  island side. 8 `info_player_deathmatch` further back across the lane, for players beyond the grid.
- **Start lights**: two `kart_start_lights`, at the island and the wall edge of the south lane 640 past the line,
  facing the grid.
- **Checkpoints**: 5 `kart_checkpoint` (tools/toolstrigger, full lane width, 512 tall), with a cone at each end:
  1 mid south straight (x 0), 2 east lane after the ramp (y 1280), 3 north lane before the jump (x 1536), 4 north
  lane after the landing (x -1280), 5 mid west lane (y 0). Check them with `kart_race_dump`.
- **Racing line**: 30 `kart_path_node` (`line00`, at the finish, to `line29`), counter-clockwise like the race,
  16 above the floor. The straights run down the lanes (the south one at y -2160, clear of its cones), each corner is
  an arc of radius 600 round the island's corner at `speed_scale` 0.85, and the node before each corner is a `drift`
  hint.
- No respawn zone: there is no `kart_respawn_zone` entity yet, and the arena is walled with nothing to fall off.
- **Boost pads**: two `kart_boost_pad` (1.0 s, scale 1.4, 1 s cooldown) on the south straight across the racing line,
  at x 192-448 and x 704-960, each 64 tall over a 4-high `dev/dev_hazzardstripe01a` slab.
- **Item boxes**: two rows of 5 `kart_item_box`, 160 apart and 48 above the floor: one across the east lane at
  y 400 (just after the first corner), one across the north lane at x -300 (back straight).
- **Leader screen**: a 384 x 384 `func_monitor` (`dev/dev_tvmonitornonoise`) on two posts on the island's south edge at
  x -256, facing west to the grid and the straight. It shows a `kart_leader_camera`, placed over the straight looking
  back at the grid.
- **Hairpin** (west lane): two staggered 80-thick concrete barriers at y 600 (from the outer wall) and y -600 (from the
  island), each reaching 800 across the lane, for drift practice; the bots' line weaves through (drift hint at line23).
- **South straight**: about 3300 units from the line to the curve, with traffic cones (physics props) down its
  middle.
- **Banked curve** (south-east corner): a quarter circle round the island's corner. The outer 416 units are banked,
  rising to 128 at the outer wall (~17 degrees); the inner 800 are flat. It is made of 12 segments, with 640-unit
  tapered pieces at each end so the bank grows from and back to flat floor.
- **Gentle ramp** (east lane, driven north): up 96 over 544 units (~10 degrees), a 384-unit plateau, down again.
- **Jump** (north lane, driven west): a kicker rising 112 over 240 (~25 degrees) that ends in a drop, a 592-unit
  gap, then a landing ramp from 64 down to the floor over 768 units, with concrete barriers along both sides.
- Concrete barriers along the outer walls every 512 units (not in the corners or on the banked curve) and at the
  island's other three corners, `lamppost03a_off` lampposts in the arena's corners and
  the middle of each island side, and two `env_cubemap` (start straight, jump). Run `buildcubemaps` in game for
  proper reflections.

```
   N                         north lane, driven west  <--
   +-------------------------------------------------------------+
   | L  b    b    b    b    b    b    b    b    b    b    b     L |
   |     c      ===barriers===                     c            |
   |    4|      [ landing   ]  gap   [K]   <-- jump |3          |
   |     c      ===barriers===          (env_cubemap) c          |
   |b       B                    L                    B         b|
   |          +---------------------------------------+          |
   |b         |                                       |   c-2-c b|
 w |          |                                       |   [up  ] | e
 e |b         |                                       |   [ 10 ] | a
 s |c-5-c   L |            central island             | L [deg ] |bs
 t |b         |              128 high                 |   [ramp] | t
   |          |                                       |          |
 | |b         |                                       |       ^ b|
 v |          |                                       |    ,/  | |
   |b       B +---------------------------------------+  ,/bank| |
   |       c                     c                     ,/curve | |
   | D     #|                    |                   ,/ 17 deg   |
   | D   GG#F >  c   c   c   c   1   c   c  (straight) (banked)  |
   | D   GG#|                    |              __/              |
   | L     c                     c       ______/               L |
   |  b    b    b    b    b    b    b                            |
   +-------------------------------------------------------------+
   F kart_finish (# hazard-stripe line)   G kart_start 2x4 grid   D deathmatch spawns
   1-5 kart_checkpoint (c cone at each end)   c cones   b, B barriers   L lampposts
```

### Slope test map (`kart_test_slopes`)

`assets_src/maps/kart_test_slopes.vmf` is written by `assets_src/maps/kart_test_slopes.py` (standard library only, reusing
`kart_arena.py`'s brush and VMF writer) and compiled with `tools/wine/compile_map.sh assets_src/maps/kart_test_slopes.vmf`.
It is for trying the slope handling (`kart_slope_*`, `kart_crest_speed`, `kart_bank_*`) and is not in the map cycle.
A lap, driven counter-clockwise, 3 laps, 8 grid slots and a racing line for bots (about 33 s a lap):

- **Hills** (south side, driven east): three lanes, from the left 10, 20 and 30 degrees, each 640 up, a 512 plateau and
  640 down. The grid faces the 20 degree lane.
- **Banked U-turn** (east end): an inner ring at 25 degrees (radius 1344 to 1600) and an outer one at 50 (1600 to 1856),
  with a rail on the outer edge. The bank grows from flat over 768 units of the straight on either side.
- **Crest** (north side, driven west): 15 degrees up, straight into 15 down, 640 each. A boost pad before it covers the
  left half of the road: over the pad karts jump the crest, past it they stay on the road.

Speeds to expect in the `speed` row of `kart_debug 1`, holding W, with the default tuning:

| Where | Speed |
| --- | --- |
| Flat | 650 |
| 10 / 20 / 30 degree hill, near the top going up | 605 / 561 / 520 |
| Same, near the bottom going down | 695 / 739 / 780 |
| Banked U-turn, either ring | about 620 to 670 |
| Crest beside the pad: up / down | 583 / 717, `grounded` stays `yes` |
| Crest over the pad | 910, airborne from the top for about 1.2 s |

### Scenario test map (`kart_test_scenarios`)

`assets_src/maps/kart_test_scenarios.vmf` is written by `assets_src/maps/kart_test_scenarios.py` (same writer) and compiled
with `tools/wine/compile_map.sh assets_src/maps/kart_test_scenarios.vmf`. It is the flat map the
[scenario tests](agent-sdk.md#scenario-tests) drive on, not in the map cycle: a rectangle of track (2 laps, three
checkpoints, 8 grid slots, a racing line, a boost pad and a `kart_respawn_zone`) and an open skid pad south of it with one
item box and a grass strip along its east wall. The script also writes `kart_test_scenarios.json`, the spots the tests
use: change the map there and both follow.

### Main menu background (`kart_bg`)

`assets_src/maps/kart_bg.vmf` is written by `assets_src/maps/kart_bg.py` (standard library only, on the
same `kartmap` package as the arena): a 3072 x 3072 dirt yard under `sky_wasteland02`, with low dirt banks along
its edges, one corner of track (a quarter circle of radius 512 to 1024 with straight run-offs), tyre walls round the
outside, barriers and cones on the inside, a lamppost with a `light_spot`, a low warm `light_environment`, and the
racer kart (`models/kart/kart_racer.mdl`) on a non-solid `prop_dynamic` mid corner.

- The `info_player_deathmatch` is the camera. On a background map the player doesn't get a kart: it becomes a fixed
  spectator at the spawn point's origin and angles, with the HUD and the message of the day hidden
  (`CHL2MP_Player::Spawn`, `FinishClientPutInServer`). Move the camera there, not with a `point_viewcontrol`.
- `scripts/ChapterBackgrounds.txt` names it, and `cfg/valve.rc` runs `startupmenu`, which loads it when the game
  starts without `+map` (HL2MP's own `valve.rc` doesn't).
- While it loads, the menu shows `materials/console/kart_bg_widescreen` (and `console/kart_bg` on 4:3 screens): a
  still of the scene. After changing the map, take a new one and convert it:

  ```sh
  cd game && ./mod_hl2mp_linux64 -condebug -windowed -w 1600 -h 900 -novid +map_background kart_bg +wait 3000 \
      +sv_cheats 1 +r_drawvgui 0 +wait 60 +screenshot +wait 60 +quit
  # mod_hl2mp/screenshots/kart_bg0000.tga -> assets_src/textures/kart_bg.png (1024 x 576), then
  # a 1024 x 512 resize -> img2vtf.py ... console/kart_bg_widescreen --type vgui
  # a centred 4:3 crop at 1024 x 1024 -> img2vtf.py ... console/kart_bg --type vgui
  ```

  and drop `$translucent` from the two VMTs (the stills are opaque).

### Main menu logo and entries

- `assets_src/textures/make_logo.py` draws `assets_src/textures/logo.png` (1024 x 256, transparent; the letters are
  polygons, so no font is needed). Convert with
  `tools/venv/bin/python tools/img2vtf.py assets_src/textures/logo.png console/logo --type vgui`.
- `gameinfo.txt` has `gamelogo 1` and an empty `title`, so the menu shows `resource/GameLogo.res` (an `ImagePanel`
  with `../console/logo`, 480 x 120) above its entries instead of the title text.
- `resource/GameMenu.res` lists the entries: HL2MP's, plus **Quick race** (`kart_quick_race`), which
  opens the dialog in `resource/ui/KartQuickRace.res`. It starts a local 8-player server on a track from
  `scripts/kart_tracks.txt` ([Listing a track](mapping-guide.md#7-listing-a-track)).
