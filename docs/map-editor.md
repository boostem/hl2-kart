# Map editor tools

Tools for building and reviewing maps without Hammer, in `tools/mapedit/`.

## In-game screenshots (`ingame_shot.sh`)

Shows a compiled map as the engine draws it: lightmaps, HDR and bloom, water, cubemaps, real shaders. It starts the
game, moves a hidden player to each camera, writes a PNG per camera and quits. Three shots of `kart_arena` take about
20 seconds.

```sh
tools/mapedit/ingame_shot.sh kart_arena --camera grid=-2100,-2350,260,14,35 -300,-1900,160,8,20 -o /tmp/shots
# /tmp/shots/kart_arena_grid.png, /tmp/shots/kart_arena_02.png (1920x1080)
```

It needs:

- a local build of the mod ([`README.md`](../README.md)) and the compiled map in `game/mod_hl2mp/maps/`;
- Steam running and signed in, with Source SDK Base 2013 Multiplayer installed;
- `tools/venv` (`tools/setup_venv.sh`);
- `gamescope`, to run without a window. Without it the game opens in a normal window.

**It is opt-in.** Run it when you want to look at a map. Don't call it from a build, a test or another script: it starts
a real game on someone's desktop and uses the GPU. It refuses to start while the game (any Source SDK 2013 client) or
another `ingame_shot.sh` is running.

### Cameras

A camera is `[name=]x,y,z,pitch,yaw`: the position of the eye in map units and the angles in degrees. Positive pitch
looks down; yaw 0 is east (+x), 90 is north (+y). Without a name the file gets the camera's number.

To find one by hand, fly there in the game with `sv_cheats 1; noclip` and type `getpos`: it prints
`setpos x y z;setang pitch yaw roll`, which are the same numbers.

`--scene-cameras` takes the cameras from `assets_src/maps/<map>.scene.json`: every object with `"kind": "camera"`, an
`id` (the file name), `origin` `[x, y, z]` and `angles` `[pitch, yaw, roll]`. No map has a scene file yet.

### Options

| Option | |
|---|---|
| `-o DIR` | Where the PNGs go; default `~/.cache/hl2kart-shots/<map>`. Files with the same name are replaced |
| `--hdr 0`, `--hdr 2` | Draw in LDR or full HDR. Default: the game's own setting (HDR if the map has it) |
| `--buildcubemaps` | First builds the map's cubemaps for LDR and HDR. **This changes the `.bsp`** in `game/mod_hl2mp/maps/`; commit it with the map, or `git checkout` it. If the build fails the old file is put back. Works without a camera too |
| `--settle SECONDS` | Wait at each camera before the shot, so HDR exposure and effects settle; default 3 |
| `--timeout SECONDS` | Kills the game when the whole run takes longer; default 180. Raise it for many cameras |
| `--window` | A normal window instead of headless gamescope |

### When it fails

The exit code is not 0 and the last line says why. When the game crashed, hung or could not load the map, the last 40
lines of its console log are printed too. For the stack of a crash see
["When the game crashes"](contributing.md#when-the-game-crashes).

`note: the game crashed while quitting` is harmless: the screenshots were already written.

The game runs silently through SDL's dummy audio driver, not `-nosound`: with that flag the engine crashes every time it
quits. `+mat_hdr_level` on the command line breaks map loading, so `--hdr` sets it in `videoconfig_linux.cfg`.

The game's `config.cfg` and `videoconfig_linux.cfg` are put back after every run, so your own settings stay.

### Limits

- Linux only, and one run at a time.
- No karts, racers, bots or HUD: the map loads with `kart_enabled 0`, so there is no race either. Item boxes and other
  map entities are there. Use the playtest line in the README to see a race.
- Moving things (physics props, particles, clouds) differ a little between two runs, so don't compare images pixel by
  pixel.
- The camera has the game's default field of view, no roll, and can be put inside a wall or outside the map: the
  picture is then wrong, not an error.
- It shows the compiled `.bsp`. Recompile after changing the VMF.
