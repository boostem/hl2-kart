# Asset sources

Where the mod can get better models, textures, sounds and music. **This is a survey.** P2 and
some Poly Haven models have since been imported ([dressing-kit.md](dressing-kit.md#trackside-props)); the rest has not
been downloaded. Licences, sizes and links were checked on 2026-12-22. Open the page again before you add anything,
because uploaders can edit their pages.

Picks were made from page text, metadata and preview images. **No sound or music was listened to, and no model was
opened in Blender**, so audition and inspect each one before using it.

- [Before you add anything](#before-you-add-anything)
- [What to use for each need](#what-to-use-for-each-need)
- Tables: [karts](#kart-and-vehicle-models), [drivers](#drivers), [trackside props](#trackside-props),
  [world textures](#world-textures), [skies](#skies-and-hdris), [SFX](#sfx), [music](#music)
- [Rejected](#rejected)
- [Licence pages](#licence-pages)

## Before you add anything

1. **This repository is public**, so a committed file is also published on its own, outside the game. Several
   "use it in your game" licences forbid that: [Sonniss](https://sonniss.com/gdc-bundle-license/) (may not supply the
   sounds as sounds, even edited), [Pixabay](https://pixabay.com/service/terms/) (no standalone distribution) and
   [Mixkit sound effects](https://mixkit.co/license/) (not "with source files"). Prefer CC0 and CC BY. Ask the owner
   before committing a file from one of those three.
2. **Mixkit music is not allowed in video games** (its Stock Music Free License lists "Video Games" under "Not
   Allowed"). Only Mixkit's sound effects are usable.
3. **A CC label on Sketchfab does not prove the uploader owns the model.** Many "CC Attribution" uploads are ripped
   from commercial games. Check the description, tags and textures, and remove real brand logos.
4. **`contributing.md` is stricter than the rule this survey used.** The survey allows CC0, CC BY, CC BY-SA, CC BY-NC,
   OGA-BY, MIT/BSD and royalty-free game licences; [contributing.md](contributing.md#asset-policy) says to ask before
   using NC or SA. No pick below is NC or SA.
5. **Record every file in [`CREDITS.md`](../CREDITS.md)** with its author, source URL and licence, CC0 included.
6. **Source limits.** Scanned and Sketchfab models are far heavier than the mod's (the racer kart is about 5100
   triangles): decimate them, bake to 512 or 1024 textures and add a collision mesh
   ([modeling-guide.md](modeling-guide.md)). Convert audio with `tools/snd_convert.sh`
   ([asset-pipeline.md](asset-pipeline.md#sounds)). **The repository has no HDRI-to-skybox tool yet.**

Valve content referenced by path is still the first choice where it fits ([valve-content.md](valve-content.md)).

### How to read the direct download column

- **Sketchfab:** `GET https://api.sketchfab.com/v3/models/<uid>/download` with a free account's API token (it answers
  401 without one). The site's "Download 3D Model" button does the same after login.
- **Freesound:** the `.../download/` link needs a free account.
- **Kenney:** zip links are signed and expire. Use the page's Download button, or
  `GET https://kenney.nl/download-link/<id>`, which returns JSON with the current `url`. A plain `curl` may be refused;
  send a browser-like User-Agent and a `kenney.nl` Referer.
- **Poly Haven:** the link to a model is its `.gltf`; the `.bin` and texture files it needs are listed at
  `https://api.polyhaven.com/files/<asset>`. Model sizes are the 1k glTF with all of those.

## What to use for each need

IDs refer to the tables below.

| Need | First choice | Fallback |
| --- | --- | --- |
| Kart body | K1 Modular Go-kart | K2 Modular karts |
| Wheels | the wheels of K1 | the wheels in K5 (`wheel-racing`) |
| Driver | HL2 player models (as now) + D1 helmet | D2 race driver suit |
| Grandstand | P1 viewing stand | P2 Racing Kit `grandStand` |
| Barriers | P3 weathered barriers | P4 Poly Haven road barrier |
| Flags | P6 checkered flag | P2 Racing Kit `flagCheckers` |
| Tents | P7 Tents Model Free | P2 Racing Kit `tent` |
| Billboards | P8 billboard | P2 Racing Kit `billboard` |
| Lamp posts | P9 Poly Haven street lamp | P10 Soviet streetlights |
| Trees | P11 forest tree pack | P12 Norway spruce |
| Rocks | P13 Poly Haven boulders | P14 rock pack |
| Dam pieces | P16 factory facade + T3 concrete on brushes | P17 overhead crane |
| Industrial pieces | P15 pipes | P18 chemical tank |
| Asphalt | T1 `asphalt_track` | T2 `Asphalt033` |
| Kerb | T3 worn concrete, red and white stripes painted by script | T4 `Concrete034`, same |
| Concrete | T3 `concrete_floor_worn_001` | T4 `Concrete034` |
| Grass | T5 `sparse_grass` | T6 `Grass004` |
| Rock | T7 `rock_face_03` | T8 `Rock058` |
| Metal | T9 `green_metal_rust` | T10 `CorrugatedSteel009` |
| Sunset sky | H1 `belfast_sunset_puresky` | H2 `qwantani_sunset_puresky` |
| Engine loop | S1 racing engine loops | S2 T4 engine loop |
| Skid | S3 tires squeaking | S4 tire squeal loop |
| Impacts | S5 Kenney Impact Sounds | S6 fast collision |
| Boost | S7 nitro activation | S8 rocket whoosh |
| Item pickup | S9 pickup chime | S10 Kenney Digital Audio |
| Item use | S11 Kenney Sci-Fi Sounds | S10 Kenney Digital Audio |
| Item hit | S12 car crash | S5 Kenney Impact Sounds |
| Countdown | S13 race countdown | S14 Mixkit race countdown |
| Lap | S15 Kenney Music Jingles | S16 Kenney Voiceover (`final_round`) |
| Finish | S17 crowd cheer + S15 jingle | S18 Mixkit crowd cheering |
| Menu clicks | S19 Kenney Interface Sounds | S20 Kenney UI Audio |
| Menu music | M1 Racing Game Menu | M5 Racing Menu |
| Race music | M2 Pure Raceway / M3 Fever Stadium | M6 Exhilarate |
| Final-lap music | the "climax" file of the same M2 / M3 track | M7 Techno DRIVE!!! |

## Kart and vehicle models

Replaces `models/kart/kart_racer.mdl` (the default) or `kart_scrap.mdl`, or adds kart choices. A replacement needs the
`steer_fl` / `steer_fr` bones and the driver attachments described in [modeling-guide.md](modeling-guide.md#models).

| ID | Pack, page | Direct download | Licence | Author | Formats | Size | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| K1 | [Modular Go-kart](https://sketchfab.com/3d-models/35ed6acb8016410d9b2a32d41ef2ca54) | [API](https://api.sketchfab.com/v3/models/35ed6acb8016410d9b2a32d41ef2ca54/download) | CC BY | Jungle Jim | glTF + source | 5.4 MB glTF, 24 MB source | Replaces the racer kart. About 98k faces: decimate |
| K2 | [Modular karts](https://opengameart.org/content/modular-karts) (50+ karts and parts) | [zip](https://opengameart.org/sites/default/files/modularkartspackv1.zip) | CC BY 4.0; credit must link `https://www.patreon.com/Zsky` | Zsky | FBX, OBJ, Blend | 25.2 MB | Adds kart variants and parts |
| K3 | [Vintage Kart (CycleKart)](https://sketchfab.com/3d-models/962316b91e914fc1808f6fb574b46ba5) | [API](https://api.sketchfab.com/v3/models/962316b91e914fc1808f6fb574b46ba5/download) | CC BY | Mike_hbrt | glTF + source | 27 MB | Adds a 1920s racer that suits the scrapyard look (13.6k faces) |
| K4 | [Coupe '33 Hot Rod #2](https://sketchfab.com/3d-models/c880d700b7ec445ea9718e1b73f97e3e) | [API](https://api.sketchfab.com/v3/models/c880d700b7ec445ea9718e1b73f97e3e/download) | CC BY | Daniel Zhabotinsky | glTF + source | 10 MB glTF | Adds a hot-rod choice (18k faces) |
| K5 | [Kenney Car Kit](https://kenney.nl/assets/car-kit) (has five `kart-*` models and loose wheels) | [link](https://kenney.nl/download-link/6173736574732f6361722d6b6974) | CC0 | Kenney | GLB, FBX, OBJ | 4.8 MB | Wheel fallback, placeholder karts. Flat toy style |
| K6 | [Kenney Toy Car Kit](https://kenney.nl/assets/toy-car-kit) | [link](https://kenney.nl/download-link/6173736574732f746f792d6361722d6b6974) | CC0 | Kenney | GLB, FBX, OBJ | 5.2 MB | Item box, finish gate and coin shapes. Flat toy style |
| K7 | [Quaternius Cars](https://quaternius.com/packs/cars.html) (8 cars) | [Drive folder](https://drive.google.com/drive/folders/1fKlbDry77iY8KlEoxzUxIAZQL_XhzWlA) | CC0 | Quaternius | FBX, OBJ, Blend | not shown | Low-poly parked cars for scenery |

## Drivers

The driver is an HL2 player model posed by `models/kart/driver_anims.mdl` (ValveBiped skeleton). A helmet bonemerged or
attached to the head keeps that. A new character has to be re-rigged to ValveBiped.

| ID | Pack, page | Direct download | Licence | Author | Formats | Size | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | [Racing helmet](https://sketchfab.com/3d-models/b92c1426837e47778db2487f2c2d7121) | [API](https://api.sketchfab.com/v3/models/b92c1426837e47778db2487f2c2d7121/download) | CC BY | MizuCorp | glTF + source | 0.6 MB glTF | Adds a helmet to the drivers (38k faces: decimate) |
| D2 | [race driver](https://sketchfab.com/3d-models/e4e97df9865d466c8359fbb23e757308) | [API](https://api.sketchfab.com/v3/models/e4e97df9865d466c8359fbb23e757308/download) | CC BY | BELAZ | glTF + source (FBX) | 2.4 MB glTF | Adds a suited racer (18k faces; needs re-rigging) |
| D3 | [Universal Base Characters](https://quaternius.com/packs/universalbasecharacters.html) | [itch.io page](https://quaternius.itch.io/universal-base-characters) | CC0 | Quaternius | FBX, glTF | 122 MB standard | Base bodies for original racers (needs re-rigging) |

## Trackside props

Adds to the [dressing kit](dressing-kit.md). P2, the Kenney Racing Kit, is the only single pack that covers
grandstand, barriers, flags, tents and billboards, but its flat style stands out next to HL2 textures.

| ID | Pack, page | Direct download | Licence | Author | Formats | Size | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| P1 | [Race Track Viewing Stand](https://sketchfab.com/3d-models/f47b51bcda6e449495795c66eb7089a9) | [API](https://api.sketchfab.com/v3/models/f47b51bcda6e449495795c66eb7089a9/download) | CC BY | William Prosser | glTF + source | 11 MB glTF | Grandstand (14k faces) |
| P2 | [Kenney Racing Kit](https://kenney.nl/assets/racing-kit) | [link](https://kenney.nl/download-link/6173736574732f726163696e672d6b6974) | CC0 | Kenney | GLB, FBX, OBJ, DAE, STL | 6.1 MB | Grandstands, barriers, flags, tents, billboards, light posts, pit garage |
| P3 | [Weathered Concrete Barriers](https://sketchfab.com/3d-models/58b198cf6f054a68882852924c6a2a2c) | [API](https://api.sketchfab.com/v3/models/58b198cf6f054a68882852924c6a2a2c/download) | CC BY | Guy in a Poncho | glTF + source | 53 MB glTF | Lane barriers (2.8k faces). The free sample of a paid set |
| P4 | [Concrete road barrier 02](https://polyhaven.com/a/concrete_road_barrier_02) | [glTF](https://dl.polyhaven.org/file/ph-assets/Models/gltf/1k/concrete_road_barrier_02/concrete_road_barrier_02_1k.gltf) | CC0 | Amal Kumar | glTF, Blend, FBX, USD | 2.9 MB | Lane barriers (43k faces: decimate) |
| P5 | [Old stacked tires](https://sketchfab.com/3d-models/f9d64bd1fdde49fe8571f83f59114663) | [API](https://api.sketchfab.com/v3/models/f9d64bd1fdde49fe8571f83f59114663/download) | CC BY | ZiemniaQ | glTF + source | 7.6 MB glTF | Scanned tyre stack (2.5k faces) beside our tyre walls |
| P6 | [WhammyCo Checkered Flag](https://sketchfab.com/3d-models/793606a5e44741a9a9635901e1f4b406) | [API](https://api.sketchfab.com/v3/models/793606a5e44741a9a9635901e1f4b406/download) | CC BY; also credit keithg, whose [flag](https://sketchfab.com/models/2991161e19e1426a927e787e0a2c6dd4) (CC BY) it modifies | blackmaas | glTF + source | 2.4 MB glTF | Animated finish flag |
| P7 | [Tents Model Free](https://sketchfab.com/3d-models/af039b90cb0a4a28ab60bc42662e5946) | [API](https://api.sketchfab.com/v3/models/af039b90cb0a4a28ab60bc42662e5946/download) | CC BY | Nicholas-3D | glTF + source | 2.4 MB glTF | Spectator tents (5.9k faces) |
| P8 | [Billboard with PSD layers](https://sketchfab.com/3d-models/20d1a51fbfa94373900e29de74a0f9ee) | [API](https://api.sketchfab.com/v3/models/20d1a51fbfa94373900e29de74a0f9ee/download) | CC BY | TampaJoey | glTF + source | 1.8 MB glTF | Billboard (11k faces). Replace the adverts with our own |
| P9 | [Street lamp 02](https://polyhaven.com/a/street_lamp_02) | [glTF](https://dl.polyhaven.org/file/ph-assets/Models/gltf/1k/street_lamp_02/street_lamp_02_1k.gltf) | CC0 | Josh Dean | glTF, Blend, FBX, USD | 1.9 MB | Lamp posts (20k faces) |
| P10 | [Soviet Streetlight Pack](https://sketchfab.com/3d-models/209fb45b77434af4b6830ff4da7d58b2) | [API](https://api.sketchfab.com/v3/models/209fb45b77434af4b6830ff4da7d58b2/download) | CC BY | Unka II | glTF + source | 1 MB glTF | Three rusty lamp posts (1.5k faces in all) |
| P11 | [Low Poly Forest Tree Pack](https://sketchfab.com/3d-models/5ff5a51e74324845a4e4905f182dfb2b) | [API](https://api.sketchfab.com/v3/models/5ff5a51e74324845a4e4905f182dfb2b/download) | CC BY | 99.Miles | glTF + source | 13 MB glTF | Conifers, autumn trees and bushes (3.8k faces in all) |
| P12 | [Realistic HD Norway spruce](https://sketchfab.com/3d-models/74b108c677bc4f3ea1dbe071a4ec40de) | [API](https://api.sketchfab.com/v3/models/74b108c677bc4f3ea1dbe071a4ec40de/download) | CC BY | PlantCatalog | glTF + source | 36 MB glTF | Hero spruce (11k faces) |
| P13 | [Boulder 01](https://polyhaven.com/a/boulder_01), [Namaqualand boulder 02](https://polyhaven.com/a/namaqualand_boulder_02) | [glTF](https://dl.polyhaven.org/file/ph-assets/Models/gltf/1k/boulder_01/boulder_01_1k.gltf) (boulder 01) | CC0 | Rico Cilliers; Greg Zaal | glTF, Blend, FBX, USD | 5.8 MB (boulder 01) | Rocks (120k to 180k faces: decimate) |
| P14 | [Desert Rocks Stones Pack](https://sketchfab.com/3d-models/c2208f5ccc004f1681d27de67fe75799) | [API](https://api.sketchfab.com/v3/models/c2208f5ccc004f1681d27de67fe75799/download) | CC BY | YadroGames | glTF + source | 25 MB glTF | Stylized orange rocks, game ready (retexture) |
| P15 | [Modular industrial pipes](https://polyhaven.com/a/modular_industrial_pipes_01) | [glTF](https://dl.polyhaven.org/file/ph-assets/Models/gltf/1k/modular_industrial_pipes_01/modular_industrial_pipes_01_1k.gltf) | CC0 | Jorge Camacho | glTF, Blend, FBX, USD | 4.8 MB | Pipe runs (12k faces) |
| P16 | [Modular factory facade](https://polyhaven.com/a/modular_factory_facade) | [glTF](https://dl.polyhaven.org/file/ph-assets/Models/gltf/1k/modular_factory_facade/modular_factory_facade_1k.gltf) | CC0 | James Ray Cock | glTF, Blend, FBX, USD | 17.6 MB | Dam powerhouse and industrial walls (split into modules) |
| P17 | [Overhead crane](https://polyhaven.com/a/overhead_crane) | [glTF](https://dl.polyhaven.org/file/ph-assets/Models/gltf/1k/overhead_crane/overhead_crane_1k.gltf) | CC0 | Timothy3D | glTF, Blend, FBX, USD | 7.3 MB | Dam and yard set piece (90k faces: decimate) |
| P18 | [Chemical tank](https://sketchfab.com/3d-models/63c001e74ff5402fbcf1338479c9c0c5) | [API](https://api.sketchfab.com/v3/models/63c001e74ff5402fbcf1338479c9c0c5/download) | CC BY | Mkc | glTF + source | 8 MB glTF | Industrial tank pair (8.7k faces) |

No usable dam model was found on Sketchfab (see [Rejected](#rejected)): build the dam from brushes with T3 concrete and add P15 to
P17.

## World textures

Replaces the HL2 `concrete/*` materials of the kart maps and adds road, kerb and ground materials. Convert with
`tools/img2vtf.py --type world --normal <normal map>`. Sizes are for the 1K set: ambientCG's zip holds every map; Poly
Haven's figure is the diffuse JPG plus the OpenGL normal JPG (Source expects DirectX normals: flip the green channel).

| ID | Pack, page | Direct download | Licence | Author | Formats | Size | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| T1 | [asphalt_track](https://polyhaven.com/a/asphalt_track) | [diffuse](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/asphalt_track/asphalt_track_diff_1k.jpg) | CC0 | Dimitrios Savva | JPG, PNG, EXR | 1.5 MB | Race surface |
| T2 | [Asphalt033](https://ambientcg.com/a/Asphalt033) | [zip](https://ambientcg.com/get?file=Asphalt033_1K-JPG.zip) | CC0 | ambientCG | JPG, PNG | 9.2 MB | Race surface |
| T3 | [concrete_floor_worn_001](https://polyhaven.com/a/concrete_floor_worn_001) | [diffuse](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/concrete_floor_worn_001/concrete_floor_worn_001_diff_1k.jpg) | CC0 | Dimitrios Savva, Rico Cilliers | JPG, PNG, EXR | 0.2 MB | Concrete, kerb base |
| T4 | [Concrete034](https://ambientcg.com/a/Concrete034) | [zip](https://ambientcg.com/get?file=Concrete034_1K-JPG.zip) | CC0 | ambientCG | JPG, PNG | 3.4 MB | Concrete, kerb base |
| T5 | [sparse_grass](https://polyhaven.com/a/sparse_grass) | [diffuse](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/sparse_grass/sparse_grass_diff_1k.jpg) | CC0 | Amal Kumar | JPG, PNG, EXR | 2.2 MB | Verges |
| T6 | [Grass004](https://ambientcg.com/a/Grass004) | [zip](https://ambientcg.com/get?file=Grass004_1K-JPG.zip) | CC0 | ambientCG | JPG, PNG | 10.4 MB | Verges |
| T7 | [rock_face_03](https://polyhaven.com/a/rock_face_03) | [diffuse](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/rock_face_03/rock_face_03_diff_1k.jpg) | CC0 | Dario Barresi, Rico Cilliers | JPG, PNG, EXR | 1.8 MB | Cliffs and cuttings |
| T8 | [Rock058](https://ambientcg.com/a/Rock058) | [zip](https://ambientcg.com/get?file=Rock058_1K-JPG.zip) | CC0 | ambientCG | JPG, PNG | 7.7 MB | Cliffs and cuttings |
| T9 | [green_metal_rust](https://polyhaven.com/a/green_metal_rust) | [diffuse](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/green_metal_rust/green_metal_rust_diff_1k.jpg) | CC0 | Rob Tuytel | JPG, PNG, EXR | 0.3 MB | Painted, rusted steel |
| T10 | [CorrugatedSteel009](https://ambientcg.com/a/CorrugatedSteel009) | [zip](https://ambientcg.com/get?file=CorrugatedSteel009_1K-JPG.zip) | CC0 | ambientCG | JPG, PNG | 3.7 MB | Sheds, barriers |

## Skies and HDRIs

Replaces `sky_day01_01` (`kart_arena`) and `sky_wasteland02` (`kart_bg`). "Pure sky" HDRIs have no ground objects, so
they make clean skyboxes. They must be rendered to six cube faces, and the map's `light_environment` angle and colour
matched to the sun.

| ID | Pack, page | Direct download | Licence | Author | Formats | Size (4k) | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| H1 | [belfast_sunset_puresky](https://polyhaven.com/a/belfast_sunset_puresky) | [HDR](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/4k/belfast_sunset_puresky_4k.hdr) | CC0 | Dimitrios Savva, Greg Zaal, Jarod Guest | HDR, EXR | 16 MB | Sunset sky |
| H2 | [qwantani_sunset_puresky](https://polyhaven.com/a/qwantani_sunset_puresky) | [HDR](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/4k/qwantani_sunset_puresky_4k.hdr) | CC0 | Greg Zaal, Jarod Guest | HDR, EXR | 16 MB | Sunset sky |
| H3 | [industrial_sunset_puresky](https://polyhaven.com/a/industrial_sunset_puresky) | [HDR](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/4k/industrial_sunset_puresky_4k.hdr) | CC0 | Jarod Guest, Sergej Majboroda | HDR, EXR | 15 MB | Hazy sky for an industrial track |

## SFX

Replaces the `Kart.*` entries in `game/mod_hl2mp/scripts/game_sounds_kart.txt`, which play HL2 sounds today (see
[asset-pipeline.md](asset-pipeline.md#kart-soundscript-entries)). Loops need `tools/wav_loop.py`.

| ID | Pack, page | Direct download | Licence | Author | Formats | Size | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| S1 | [Racing car engine sound loops](https://opengameart.org/content/racing-car-engine-sound-loops) (6 loops) | [loop_0](https://opengameart.org/sites/default/files/loop_0.wav), [1](https://opengameart.org/sites/default/files/loop_1_0.wav), [2](https://opengameart.org/sites/default/files/loop_2_0.wav), [3](https://opengameart.org/sites/default/files/loop_3_0.wav), [4](https://opengameart.org/sites/default/files/loop_4_0.wav), [5](https://opengameart.org/sites/default/files/loop_5_0.wav) | CC0 | domasx2 | WAV | 55 to 80 KB each | `Kart.EngineIdle`, `Kart.EngineRev` |
| S2 | [T4 engine loop](https://freesound.org/s/679693/) | [download](https://freesound.org/people/grauxonen/sounds/679693/download/) | CC0 | grauxonen | WAV | 217 KB | Engine idle |
| S3 | [Tires squeaking](https://freesound.org/s/104026/) | [download](https://freesound.org/people/RutgerMuller/sounds/104026/download/) | CC0 | RutgerMuller | AIFF | 563 KB | `Kart.Skid` (cut a loop) |
| S4 | [Car tire squeal skid loop](https://opengameart.org/content/car-tire-squeal-skid-loop) | [wav](https://opengameart.org/sites/default/files/tires_squal_loop.wav) | CC BY 3.0 | qubodup | WAV | 864 KB | `Kart.Skid` |
| S5 | [Kenney Impact Sounds](https://kenney.nl/assets/impact-sounds) | [link](https://kenney.nl/download-link/6173736574732f696d706163742d736f756e6473) | CC0 | Kenney | OGG | 0.8 MB | `Kart.Impact`, `Kart.HitImpact`, `Kart.HubcapBounce`, `Kart.Respawn` |
| S6 | [Fast Collision](https://freesound.org/s/332056/) | [download](https://freesound.org/people/qubodup/sounds/332056/download/) | CC0 | qubodup | FLAC | 34 KB | `Kart.Impact` |
| S7 | [Nitro Activation](https://freesound.org/s/404333/) | [download](https://freesound.org/people/strexet/sounds/404333/download/) | CC0 | strexet | MP3 | 31 KB | `Kart.Nitro`, `Kart.BoostPad` |
| S8 | [Mixkit Fast rocket whoosh](https://mixkit.co/free-sound-effects/whoosh/) | [wav](https://assets.mixkit.co/active_storage/sfx/1714/1714.wav) | Mixkit SFX Free (see note 1) | Mixkit | WAV, MP3 | 1.3 MB | `Kart.BoostPad` |
| S9 | [Item Pickup Chime](https://freesound.org/s/735168/) | [download](https://freesound.org/people/Irolan/sounds/735168/download/) | CC0 | Irolan | WAV | 184 KB | `Kart.ItemPickup` |
| S10 | [Kenney Digital Audio](https://kenney.nl/assets/digital-audio) | [link](https://kenney.nl/download-link/6173736574732f6469676974616c2d617564696f) | CC0 | Kenney | OGG | 1 MB | Pickup, roulette, seeker and buffer blips |
| S11 | [Kenney Sci-Fi Sounds](https://kenney.nl/assets/sci-fi-sounds) | [link](https://kenney.nl/download-link/6173736574732f7363692d66692d736f756e6473) | CC0 | Kenney | OGG | 5.9 MB | Item launch, loop and shield sounds |
| S12 | [Car Crash (with Glass)](https://freesound.org/s/592388/) | [download](https://freesound.org/people/magnuswaker/sounds/592388/download/) | CC0 | magnuswaker | WAV | 1.4 MB | `Kart.HitSpinout`, `Kart.SeekerHit` |
| S13 | [Race Countdown](https://freesound.org/s/881249/) | [download](https://freesound.org/people/ElevatorFan2020/sounds/881249/download/) | CC0 | ElevatorFan2020 | MP3 | 158 KB | `Kart.CountdownBeep`, `Kart.CountdownGo` (split it) |
| S14 | [Mixkit Race countdown](https://mixkit.co/free-sound-effects/countdown/) | [wav](https://assets.mixkit.co/active_storage/sfx/1953/1953.wav) | Mixkit SFX Free (see note 1) | Mixkit | WAV, MP3 | 868 KB | Countdown |
| S15 | [Kenney Music Jingles](https://kenney.nl/assets/music-jingles) | [link](https://kenney.nl/download-link/6173736574732f6d757369632d6a696e676c6573) | CC0 | Kenney | OGG | 1.2 MB | `Kart.LapComplete`, `Kart.FinalLap`, `Kart.Finish` |
| S16 | [Kenney Voiceover Pack](https://kenney.nl/assets/voiceover-pack) (`ready`, `set`, `go`, `final_round`, `you_win`) | [link](https://kenney.nl/download-link/6173736574732f766f6963656f7665722d7061636b) | CC0 | Kenney | OGG | 1.9 MB | Announcer lines (new) |
| S17 | [Crowd cheer 2](https://freesound.org/s/346689/) | [download](https://freesound.org/people/deleted_user_2104797/sounds/346689/download/) | CC0 | deleted_user_2104797 | WAV | 7 MB | Finish cheer, grandstand ambience (new) |
| S18 | [Mixkit Huge crowd cheering victory](https://mixkit.co/free-sound-effects/crowd/) | [wav](https://assets.mixkit.co/active_storage/sfx/462/462.wav) | Mixkit SFX Free (see note 1) | Mixkit | WAV, MP3 | 2.7 MB | Finish cheer |
| S19 | [Kenney Interface Sounds](https://kenney.nl/assets/interface-sounds) | [link](https://kenney.nl/download-link/6173736574732f696e746572666163652d736f756e6473) | CC0 | Kenney | OGG | 0.8 MB | Menu clicks |
| S20 | [Kenney UI Audio](https://kenney.nl/assets/ui-audio) | [link](https://kenney.nl/download-link/6173736574732f75692d617564696f) | CC0 | Kenney | OGG | 0.4 MB | Menu clicks |
| S21 | [Sonniss GDC 2026 bundle](https://gdc.sonniss.com/) | parts [1](https://downloads.sonniss.com/Sonniss.com-GDC2026-GameAudioBundle1of5.zip), [2](https://downloads.sonniss.com/Sonniss.com-GDC2026-GameAudioBundle2of5.zip), [3](https://downloads.sonniss.com/Sonniss.com-GDC2026-GameAudioBundle3of5.zip), [4](https://downloads.sonniss.com/Sonniss.com-GDC2026-GameAudioBundle4of5.zip), [5](https://downloads.sonniss.com/Sonniss.com-GDC2026-GameAudioBundle5of5.zip) | Sonniss GDC v2.0 (see note 1) | various vendors | not listed | 7.47 GB+ | Professional recordings; contents not checked |
| S22 | [Sonniss GDC archive](https://sonniss.com/gameaudiogdc/), 2015 to 2024 | per-year parts on the page, e.g. [2024 part 1](https://downloads.sonniss.com/Sonniss.com-GDC2024-GameAudioBundle1of9.zip) | Sonniss GDC v2.0 (see note 1) | various vendors | not listed | 9 to 48 GB per year | The best place to look for better engine, skid and crash recordings |

Note 1: may ship in the finished mod, but do not commit the files to this public repository without the owner's OK (see
[Before you add anything](#before-you-add-anything)).

Also usable, but its catalogue was not searched: [Pixabay](https://pixabay.com/sound-effects/) sound effects and music
(the [licence](https://pixabay.com/service/license-summary/) needs no credit; note 1 applies). The site refuses
scripted requests and its terms forbid scraping, so browse it by hand.

## Music

Replaces the `Kart.Music.*` entries (HL2 score). [music-candidates.md](music-candidates.md) lists more race tracks. To
add one, follow its "How to pick" steps.

| ID | Pack, page | Direct download | Licence | Author | Formats | Size | Replaces or adds |
| --- | --- | --- | --- | --- | --- | --- | --- |
| M1 | [Racing Game Menu](https://opengameart.org/content/racing-game-menu) | [mp3](https://opengameart.org/sites/default/files/racing_game_menu_bpm165.mp3) | CC0 | MintoDog | MP3, OGG | 4.7 MB | Menu music (new) |
| M2 | [Pure Raceway](https://opengameart.org/content/pure-raceway) | [mp3](https://opengameart.org/sites/default/files/pure_raceway_bpm160.mp3), [climax](https://opengameart.org/sites/default/files/pure_raceway_climax_bpm175.mp3) | CC0 | MintoDog | MP3, OGG | 3.8 + 3.5 MB | Race and final-lap music |
| M3 | [Fever Stadium](https://opengameart.org/content/fever-stadium) | [mp3](https://opengameart.org/sites/default/files/fever_stadium_bpm165.mp3), [climax](https://opengameart.org/sites/default/files/fever_stadium_climax_bpm180.mp3) | CC0 | MintoDog | MP3, OGG | 3.4 + 3.1 MB | Race and final-lap music |
| M4 | [Cool Highway [Remake]](https://opengameart.org/content/cool-highway-remake) | [mp3](https://opengameart.org/sites/default/files/cool_highway_remake_bpm140.mp3), [climax](https://opengameart.org/sites/default/files/cool_highway_climax_remake_bpm155.mp3) | CC0 | MintoDog | MP3, OGG | 3.6 + 3.2 MB | Race music for a second track |
| M5 | [Racing Menu](https://opengameart.org/content/racing-menu-looping) | [ogg](https://opengameart.org/sites/default/files/racing_menu_0.ogg) | CC BY 3.0; credit must be inside the game | Eric Matyas ([soundimage.org](https://soundimage.org/attribution-info/)) | OGG | 775 KB | Short menu loop |
| M6 | [Exhilarate](https://incompetech.com/music/royalty-free/index.html?isrc=USUAN1300028) | [mp3](https://incompetech.com/music/royalty-free/mp3-royaltyfree/Exhilarate.mp3) | CC BY 4.0 | Kevin MacLeod | MP3 | 5.8 MB | Race music |
| M7 | [Techno DRIVE!!!](https://opengameart.org/content/techno-drive) | [ogg](https://opengameart.org/sites/default/files/racing%20tecno_v2.5.ogg) | CC BY 4.0 | Centurion_of_war | OGG | 2.9 MB | Final-lap or race music |
| M8 | [Music Loop Bundle](https://tallbeard.itch.io/music-loop-bundle) | on the itch.io page | CC0 | Abstraction / Tallbeard Studios | see page | 71 MB | Many loops for menus and results screens |
| M9 | [Scott Buckley's library](https://www.scottbuckley.com.au/library/) | per track on the page | CC BY 4.0 | Scott Buckley | MP3 | per track | Orchestral results or title music |

## Rejected

| Source | Reason |
| --- | --- |
| Mixkit **music** | Licence: not allowed in video games |
| Sketchfab uploads ripped from games (Mario Kart, Crash Team Racing, KartRider, Angry Birds, Five Nights at Freddy's karts; the `amogusstrikesback2` account) | Ripped content, whatever the label says |
| [Cartoonish Go-Kart](https://sketchfab.com/3d-models/cb5b6546a26d48cd8c80320c11d24737) | The author says it is modelled on the Mario Kart 8 kart |
| [Hot Rod](https://sketchfab.com/3d-models/16d4373a090444688d87768e2b59f7e2) "based on Mad Max: Fury Road" | A film's vehicle design |
| [Hoover dam](https://sketchfab.com/3d-models/e253f88e7d82451a8c93554b67faba99) | "Imported from Google Maps": not the uploader's to license |
| [Dam Megastructure](https://sketchfab.com/3d-models/fd1ac7390a8c49f198f2f8a3d82ec01c) | Style: a Roblox block-out |
| [Seating / Bleacher](https://sketchfab.com/3d-models/6e0e88fa79c84ae082ef06908ca77650) | Licence: the description forbids uploading it online, which a public repository does |
| Sketchfab "NoDerivs" models (e.g. GRIP420's Go Kart) | Licence: ND, and porting to Source modifies the model |
| GameBanana Source props checked ([3706](https://gamebanana.com/models/3706), [1762](https://gamebanana.com/models/1762), [1303](https://gamebanana.com/models/1303), [4654](https://gamebanana.com/models/4654), [4742](https://gamebanana.com/models/4742)) | Licence: CC BY-NC-ND, and the author must be asked to modify or redistribute. [2491](https://gamebanana.com/models/2491) only says "free for non commercial" and also asks |
| [textures.com](https://www.textures.com/support/faq-license) | Licence: no release under open-source projects, no redistribution |
| [Zapsplat](https://www.zapsplat.com/license-type/standard-license/) | Licence: no redistribution outside the project |
| [Fab Standard License](https://www.fab.com/eula) assets | Licence: no free standalone redistribution (public repository) |
| [SuperTuxKart sounds](https://opengameart.org/content/supertuxkart-sound-effects) | The survey rule excludes anything from a kart game. It is openly licensed, so the owner may allow it |
| [KayKit](https://kaylousberg.itch.io/) (CC0) | Style: cartoon blocks, no racing pieces |
| Poly Haven `pine_tree_01`, `fir_tree_01` | Format: 460 to 910 MB of geometry, far beyond Source |

## Licence pages

| Licence or site | Page | What it means here |
| --- | --- | --- |
| CC0 1.0 | [deed](https://creativecommons.org/publicdomain/zero/1.0/) | Free to use; credit not required |
| CC BY 4.0 | [deed](https://creativecommons.org/licenses/by/4.0/) | Credit the author, link the licence, say if changed |
| CC BY-SA 4.0 | [deed](https://creativecommons.org/licenses/by-sa/4.0/) | As BY; changed versions keep the same licence |
| CC BY-NC 4.0 | [deed](https://creativecommons.org/licenses/by-nc/4.0/) | As BY; non-commercial only |
| OGA-BY 3.0 | [FAQ](https://opengameart.org/content/oga-by-30-faq) | CC BY without the ban on technical protection measures |
| Kenney | [support](https://kenney.nl/support) | All asset pages are CC0 |
| Poly Haven | [licence](https://polyhaven.com/license) | All assets CC0 |
| ambientCG | [licence](https://docs.ambientcg.com/license/) | All assets CC0; raw files may be included in a game |
| Quaternius | [FAQ](https://quaternius.com/faq.html) | Per kit: CC0, or QAL (no reselling). The kits above are CC0 |
| Freesound | [FAQ](https://freesound.org/help/faq/) | Per sound: CC0, CC BY or CC BY-NC |
| Mixkit | [licences](https://mixkit.co/license/), [terms](https://mixkit.co/terms/) | SFX allowed in games; music not; no bulk scripted download |
| Pixabay | [summary](https://pixabay.com/service/license-summary/), [terms](https://pixabay.com/service/terms/) | No credit needed; no standalone distribution |
| Sonniss | [GDC bundle licence](https://sonniss.com/gdc-bundle-license/) | Version 2.0: use in projects, never pass on as sounds; no AI training |
| incompetech | [FAQ](https://incompetech.com/music/royalty-free/faq.html) | CC BY 4.0, credit on a credits screen |

Sketchfab and OpenGameArt licences are set per item: the licence in each row is the one that item's own page data gives.
