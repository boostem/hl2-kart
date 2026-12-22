# Playing HL2 Kart

Installing, controls, hosting and joining, and troubleshooting are in the
[README](../README.md#install). This page has the details: installer options and console variables.

## Install

Follow the [README](../README.md#install). `install.sh` finds Steam, checks the SDK is there (and opens Steam's
install window if not), and copies the mod to `steamapps/sourcemods/hl2kart`. It downloads nothing itself (a
`--from-source` build does) and needs no root. It runs from a checkout (`./install.sh`) or from an unzipped release
(`bash hl2kart/install.sh`).

| Option | Does |
| --- | --- |
| `--from-source` | Checkout only: run `src/buildallprojects`, then install the result |
| `--link` | Install a symlink to the mod folder (`game/mod_hl2mp` in a checkout) instead of a copy, so a rebuild needs no reinstall |
| `--uninstall` | Remove HL2 Kart from `sourcemods/`, including your settings in a copied install |
| `--dry-run` | Say what would happen and change nothing |
| `-y`, `--yes` | Don't ask before replacing or removing an install |

Running it again updates the install. It asks first, and keeps your `cfg/config.cfg`, video settings, screenshots,
downloads and `custom/` folder; other changes in the installed folder, such as an edited `cfg/server.cfg`, are
overwritten. If Steam is somewhere the script doesn't look, run it with `STEAM_DIR=<folder holding steamapps/>`.

With **Flatpak Steam**, `--link` also needs the sandbox to see your checkout; the script prints the `flatpak override`
command.

To install by hand instead, unzip the release into Steam's `sourcemods/` folder, so you get
`sourcemods/hl2kart/gameinfo.txt`, and restart Steam:

- Native: `~/.local/share/Steam/steamapps/sourcemods/`
- Flatpak: `~/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/sourcemods/`

## Console variables

Open the console and type the name alone to see its value, or the name and a value to set it. Settings marked
(server) are changed by the host. A game started from the menu uses the defaults below; a
[dedicated server](../README.md#dedicated-server) reads `cfg/server.cfg`, which sets some of them differently.

| Variable | Default | Does |
| --- | --- | --- |
| `kart_laps` | 0 | Laps per race; 0 uses the map's value, 3 on `kart_arena` (server; `server.cfg`: 3) |
| `kart_races_per_map` | 1 | Races before the map changes (server; `server.cfg`: 2) |
| `kart_bot_quota` | 0 | Bots to keep in the game (server; `server.cfg`: 4) |
| `kart_bot_difficulty` | 1 | Bot skill: 0 easy, 1 normal, 2 hard (server) |
| `kart_items_enabled` | 1 | Item boxes on or off (server) |
| `kart_enabled` | 1 | `0; kill` respawns you as a normal HL2DM player (weapon keys: Options, Keyboard, *On foot*; server) |
| `kart_model` | | Kart model; takes effect on respawn (server) |
| `kart_hud` | 1 | Show the kart HUD |
| `kart_cam_dist`, `kart_cam_height`, `kart_cam_fov` | | Chase camera |
| `kart_cam_follow` | 6 | How tightly the camera follows turns; the other `kart_cam_*` values are in `cfg/kart_tuning.cfg` |
| `kart_music_volume` | 0.6 | Race music volume, 0 to 1 (0 is off) |
| `kart_debug` | 0 | Overlay with speed, yaw and inputs (needs `sv_cheats 1`) |

Commands: `kart_respawn` (back on the track), `kart_bot_add`, `kart_bot_kick` (host only), `kart_results`. Tuning values (speed, acceleration, drift) are in
`cfg/kart_tuning.cfg`; reload with `exec kart_tuning`.

## Bugs

Report them to whoever you got the mod from, with your console output (`console.log` in the mod folder; add `-condebug`
to the launch options to get it).
