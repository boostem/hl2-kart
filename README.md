# HL2 Kart

HL2 Kart is a Mario Kart style racing mod for Half-Life 2: Deathmatch, built on Valve's Source SDK 2013.
Race laps, drift for boost, grab items from item boxes and hit your friends (or bots) with them.

![Renders of the track props: tyre walls, ramps, finish gantry, start lights, signs and boost pad](docs/images/dressing-kit.jpg)

*Renders of some of the track props (not in-game screenshots).*

**HL2 Kart is Linux-only for now** (CachyOS, Arch, Steam Deck and the like); there is no Windows version.

[Releases](https://github.com/boostem/hl2-kart/releases) · [Player guide](docs/playing.md) · [Credits](CREDITS.md) · [Licence](LICENSE)

## Install

You need the **native Linux Steam** client (or its Flatpak), signed in. On a Steam Deck, use Desktop Mode.

No release is published yet, so build it from source. The first build downloads the Steam Runtime container
image (several GB) and takes a while.

1. Install **Source SDK Base 2013 Multiplayer** (free): open [`steam://install/243750`](steam://install/243750)
   (paste it into a browser if the link isn't clickable), or find it in your Steam library with the *Tools* filter
   on. Wait for the download to finish. Don't force a compatibility tool (Proton) on it.
2. Install `git` and `podman` if you don't have them. On Arch and CachyOS: `sudo pacman -S git podman`.
3. Build and install, in a terminal:

   ```sh
   git clone https://github.com/boostem/hl2-kart.git
   cd hl2-kart
   ./install.sh --from-source
   ```

4. Restart Steam (*Steam > Exit*, then start it again) and launch **HL2 Kart** from your library. No launch options
   are needed.

To update later: `git pull`, then `./install.sh --from-source` again. To remove it: `./install.sh --uninstall`.

### From a release zip (once a release exists)

1. Install Source SDK Base 2013 Multiplayer, as in step 1 above.
2. Download the latest `hl2kart-<version>.zip` from the [releases page](https://github.com/boostem/hl2-kart/releases).
3. Unzip it and run `bash hl2kart/install.sh`. Or unzip it into Steam's `steamapps/sourcemods/` yourself, so that
   you get `steamapps/sourcemods/hl2kart/gameinfo.txt`
   (usually under `~/.local/share/Steam/`, for Flatpak Steam under
   `~/.var/app/com.valvesoftware.Steam/.local/share/Steam/`).
4. Restart Steam and launch **HL2 Kart**.

More installer options: [player guide](docs/playing.md#install).

## Play

Pick **QUICK RACE** in the main menu, choose the track, laps, bots and their difficulty, and press **START**. The race
begins once all the bots are on the grid. To change the number of bots later, enable the console (*Options > Keyboard >
Advanced*), press `` ` `` and type for example `kart_bot_quota 4`.

Drive through the checkpoints in order to finish laps and drive through item boxes to get items.

| Key | Does |
| --- | --- |
| `W` / `S` | Accelerate / brake and reverse |
| `A` / `D` | Steer |
| `Space` | Hop; hold it in a turn to drift, release to get a boost |
| Left mouse | Use the item (hold `S` to use it backward) |
| Right mouse | Use the item backward |
| `C` | Look back while held |
| `R` | Back to your last checkpoint |
| `M` | Pick your kart, color and driver (also **KART AND COLOR** in the menu) |
| `Y` | Chat |
| `K` | Voice chat (hold) |
| `Tab` | Standings: position, lap, best lap, total time |
| `` ` `` | Console (once enabled) |

All keys are rebindable in *Options > Keyboard*; if you played an older version, press *Use defaults* there once.

**Gamepad or Steam Deck:** type `exec kart_gamepad` in the console once. The left stick steers, the triggers are
throttle and brake. The [player guide](docs/playing.md#gamepad) has the buttons. Not yet tested with a real controller.

## Host a game or join a friend

Both of you need HL2 Kart installed, built from the same version.

- **Host:** pick **QUICK RACE** (up to 8 players) or **Create Server** in the main menu.
- **Join:** in the console, type `connect <host's IP address>`. On your own network use the host's local address.
  Over the internet, the host has to open or forward UDP port 27015 and give you their public address.
- Race settings the host can change are listed in the [player guide](docs/playing.md#console-variables).
- For an always-on server, see [Dedicated server](#dedicated-server).

## Troubleshooting

| Problem | Try |
| --- | --- |
| HL2 Kart isn't in the Steam library | Restart Steam completely. Check that `steamapps/sourcemods/hl2kart/gameinfo.txt` exists, directly in that folder. |
| `install.sh` can't find Steam | Run `STEAM_DIR=<folder holding steamapps/> ./install.sh --from-source`. |
| `install.sh` says the SDK is missing or not the Linux version | Finish installing Source SDK Base 2013 Multiplayer; turn off forcing a compatibility tool in its *Properties > Compatibility*. |
| Purple and black checkerboard textures, missing models or sounds | The SDK Base content is incomplete: in its *Properties > Installed Files*, verify the integrity of the files. |
| The game doesn't start | Add `-condebug` to the launch options of HL2 Kart and read `console.log` in `steamapps/sourcemods/hl2kart/`. |

---

# Developing HL2 Kart

Read [`docs/contributing.md`](docs/contributing.md) first. All docs: [`docs/README.md`](docs/README.md).

## Build (Linux)

Needs Source SDK Base 2013 Multiplayer, `git` and `podman`.

```sh
cd src && ./buildallprojects
```

`./install.sh --from-source --link` builds and links `game/mod_hl2mp` into Steam, so later rebuilds need no
reinstall.

## Run

Steam must be running and signed in. From the repository root, after a build:

```sh
cd game && ./mod_hl2mp_linux64 -condebug
```

Playtest launch line:

```sh
cd game && ./mod_hl2mp_linux64 -condebug -windowed -w 1600 -h 900 -novid +sv_cheats 1 +map kart_arena
```

## Playtesting

Launch with the playtest line above, then in the console:

```
kart_debug 1          // client overlay: kart mode, speed, yaw, grounded, origin, inputs
kart_debug_server 1   // server draws each kart's heading line, hull box and wall probes (red: touching)
cl_showerror 1        // log prediction errors
cl_showpos 1
net_graph 1
exec kart_tuning      // reload tuning from cfg/kart_tuning.cfg
```

Report findings in a comment on the ticket, with numbers (the overlay rows) and screenshots.
If karts misbehave, `kart_enabled 0; kill` respawns you as a normal HL2DM player.

## Dedicated server

The server runs headless from the Source SDK Base 2013 Dedicated Server (Steam app 244310). The Multiplayer
install has a `srcds_linux64` too, but not the server libraries it loads. Install it, or update it, with:

```sh
tools/setup_dedicated_server.sh
```

It puts Valve's `steamcmd` and the server (about 700 MB installed) under `~/.local/share/hl2kart` (change with
`HL2KART_HOME`), without sudo or a Steam account. `steamcmd` is 32-bit: on Arch and CachyOS it needs
`lib32-glibc` and `lib32-gcc-libs` from the `multilib` repository. The 64-bit server needs no extra packages.

Build the mod, then:

```sh
game/run_server.sh                     # kart_arena, 12 players, port 27015
KART_MAP=kart_arena KART_MAXPLAYERS=8 game/run_server.sh +rcon_password secret
```

`run_server.sh` uses `SRCDS_DIR`, the script's install or one in the Steam libraries, and passes extra
arguments on to `srcds_linux64`. The dedicated server can't run `game/mod_hl2mp` directly, so `-game` points at
a generated copy in `~/.local/share/hl2kart/run/<port>/mod_hl2mp` that links back to the repository: **server
logs, bans and `console.log` are there**, not in `game/`. Run one server per `KART_PORT`.

A bot race that quits by itself, to check that server code loads and runs:

```sh
game/run_server.sh -condebug +sv_lan 1 +wait 1000 +status +quit   # the log ends with the map and its bots
```

(`+quit` without `+wait` runs before the map has loaded.) Clients connect with `connect <host>` (`connect localhost` on
the same machine).

Settings are in `game/mod_hl2mp/cfg/`: `server.cfg` (hostname, `kart_laps`, `kart_races_per_map`,
`kart_bot_quota`, `sv_pure`, rates), `mapcycle.txt` and `kart_tuning.cfg`. The welcome text is
`game/mod_hl2mp/motd.txt`. `kart_bot_add` and `kart_bot_kick` work from the server console or over rcon.

## Checks before a pull request

There is no hosted build: run the checks on your machine and paste the summary into the pull request
([details](docs/contributing.md#before-you-open-a-pr)).

```sh
tools/check.sh
tools/test/soak_race.sh    # gameplay changes: bot races on the dedicated server, about a minute
```

## Maps

Tracks are made in Hammer with the entities in `game/mod_hl2mp/hl2kart.fgd`; setup and track rules are in
[`docs/mapping-guide.md`](docs/mapping-guide.md).

## Asset policy

Take what makes the mod better from wherever it is, as long as it is legal to ship in a free, non-commercial mod.

- Allowed: CC0, CC BY, CC BY-SA, CC BY-NC, OGA-BY, MIT/BSD-style, and royalty-free "use in your game" licences
  (Sonniss GDC, Pixabay, Mixkit, Kenney).
- Not allowed: content ripped from commercial games (nothing from Nintendo or any kart game), "personal use only",
  or no licence stated.
- Record the author and licence, whatever it is, in `CREDITS.md`, and for a downloaded pack also in
  `assets_src/third_party/manifest.json` (see [Third-party packs](docs/asset-pipeline.md#third-party-packs)).
- Existing Source content can still be referenced by path. Never copy Valve files into the repo, and never commit raw
  downloaded packs.

Every non-Valve file under `game/mod_hl2mp/` needs a `CREDITS.md` row; `tools/release/credits_audit.py` checks it.

See `assets_src/README.md`, `CREDITS.md` and `docs/README.md`.

## Licence

The code is based on the Source SDK 2013 and is under the [Source 1 SDK License](LICENSE) (non-commercial); see also
[`ThirdPartyLegalNotices.txt`](ThirdPartyLegalNotices.txt). Asset authors and licences are listed in
[`CREDITS.md`](CREDITS.md).

---

# Source SDK 2013

Source code for Source SDK 2013.

Contains the game code for Half-Life 2, HL2: DM and TF2.

**Now including Team Fortress 2! ✨**

## Build instructions

Clone the repository using the following command:

`git clone https://github.com/ValveSoftware/source-sdk-2013`

### Windows

Requirements:
 - Source SDK 2013 Multiplayer installed via Steam
 - Visual Studio 2022 with the following workload and components:
   - Desktop development with C++:
     - MSVC v143 - VS 2022 C++ x64/x86 build tools (Latest)
     - Windows 11 SDK (10.0.22621.0) or Windows 10 SDK (10.0.19041.1)
 - Python 3.13 or later

Inside the cloned directory, navigate to `src`, run:
```bat
createallprojects.bat
```
This will generate the Visual Studio project `everything.sln` which will be used to build your mod.

Then, on the menu bar, go to `Build > Build Solution`, and wait for everything to build.

You can then select the `Client (Mod Name)` project you wish to run, right click and select `Set as Startup Project` and hit the big green `> Local Windows Debugger` button on the tool bar in order to launch your mod.

The default launch options should be already filled in for the `Release` configuration.

### Linux

Requirements:
 - Source SDK 2013 Multiplayer installed via Steam
 - podman

Inside the cloned directory, navigate to `src`, run:
```bash
./buildallprojects
```

This will build all the projects related to the SDK and your mods automatically against the Steam Runtime.

You can then, in the root of the cloned directory, you can navigate to `game` and run your mod by launching the build launcher for your mod project, eg:
```bash
./mod_tf
```

*Mods that are distributed on Steam MUST be built against the Steam Runtime, which the above steps will automatically do for you.*

## Distributing your Mod

There is guidance on distributing your mod both on and off Steam available at the following link:

https://partner.steamgames.com/doc/sdk/uploading/distributing_source_engine

## Additional Resources

- [Valve Developer Wiki](https://developer.valvesoftware.com/wiki/Source_SDK_2013)

## License

The SDK is licensed to users on a non-commercial basis under the [SOURCE 1 SDK LICENSE](LICENSE), which is contained in the [LICENSE](LICENSE) file in the root of the repository.

For more information, see [Distributing your Mod](#markdown-header-distributing-your-mod).
