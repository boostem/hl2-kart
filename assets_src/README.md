# assets_src

Sources for assets before compilation.

- `assets_src/test/test_cube/`: hand-written test model for the wine toolchain (see `docs/asset-pipeline.md`).
- `assets_src/test/import_model/`: test models for `tools/blender/import_model.py` (see `docs/modeling-guide.md`).
- `assets_src/kart_scrap/`: the scrap kart, the default kart model (see `docs/modeling-guide.md`). `kart_scrap.png` is
  its baked base texture.
- `assets_src/props/`: the track dressing kit, all props built by `build_props.py` (see `docs/dressing-kit.md`).
- `assets_src/items/`: the item models (item box, hubcap, nitro can, oil slick, seeker, buffer), all built by
  `build_items.py` (see `docs/modeling-guide.md`).
- `assets_src/<model_name>/build_<model_name>.py`: Blender script that builds the model; exported SMD/DMX and the QC file sit next to it.
- `assets_src/maps/*.vmf`: map sources. `kart_arena.vmf` and `kart_bg.vmf` (the main menu background) are written by
  `kart_arena.py` and `kart_bg.py` (see `docs/asset-pipeline.md`) with the shared package `kartmap/` (see
  `docs/mapping-guide.md`, "Generated maps").
- `assets_src/maps/kart_spillway_layout.py`: the layout of the `kart_spillway` track as data, with its checks and plots
  (see `docs/tracks/kart_spillway.md`).
- `assets_src/textures/`: texture originals, e.g. `logo.png` (main menu logo, drawn by `make_logo.py`) and `kart_bg.png`
  (the menu background still).
- `assets_src/textures/world/`: `build_world.py` builds the track materials in `materials/kart/world/` and
  `contact_sheet.py` previews them (see `docs/dressing-kit.md`, "Track materials").
- `assets_src/sounds/`: sound originals before conversion.
- `assets_src/third_party/manifest.json`: downloaded asset packs, fetched by `tools/assets/fetch.py` into a cache
  outside the repository (see `docs/asset-pipeline.md`). Raw packs are never committed.

Compiled outputs go under `game/mod_hl2mp/{models,materials,sound,maps}`.
