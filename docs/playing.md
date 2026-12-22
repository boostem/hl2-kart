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

## Quick Race

**QUICK RACE** in the main menu starts a race on your own computer, with room for 8 karts. Click a track or pick it with
the up and down arrows, set the laps, bots and difficulty, then press **START** or Enter (Escape closes the dialog). A
track brings its own number of laps; the track, bots and difficulty are remembered for next time.

It sets `kart_laps`, `kart_bot_quota`, `kart_bot_difficulty` and `kart_min_players` (you and every bot, so the race waits
for all of them). They stay set until you quit the game: if you lower `kart_bot_quota` by hand, or use **Create Server**
afterwards, set `kart_min_players` too, or the race keeps waiting for karts that don't come.

## Kart, color and driver

Pick them in **KART AND COLOR** in the main menu or the pause menu, or press `M` in the game (`M` again closes it).
If you played an older version, `M` isn't bound yet: bind *Kart and color* in *Options > Keyboard*, or press *Use
defaults* there.

The choice is saved, and everyone in the game sees it. Color and driver change right away, a new kart comes with the
next race or respawn. Until you pick a kart you get the server's default (`kart_model`). Bots get a random kart, and
a color nobody else has while there are free ones.

## Gamepad

Open the console and type `exec kart_gamepad` once. The settings are saved, and the keyboard keeps working.

| Control | Does |
| --- | --- |
| Left stick | Steer; the further, the tighter |
| Right / left trigger | Accelerate / brake and reverse; half pressed is half throttle |
| `A` or right bumper | Hop; hold it in a turn to drift, release to get a boost |
| `X` or left bumper | Use the item (hold the left trigger to use it backward) |
| `B` | Use the item backward |
| `Y` | Look back while held |
| D-pad left / right | Steer, full |
| D-pad up | Scoreboard |
| Back | Back on the track (`kart_respawn`) |
| Start | Menu |

It is for Xbox-style controllers and whatever Steam Input shows as one. On a **Steam Deck**, or with any other
controller, pick a *Gamepad* template (with analog triggers) in Steam's controller settings for HL2 Kart, not a
keyboard and mouse one. Connect the controller before starting the game.

To change a button, edit `cfg/kart_gamepad.cfg` or use `bind`. If the kart pulls to one side, raise `joy_sidethreshold`
(try `0.1`). `joystick 0` turns the gamepad off.

## Console variables

Open the console and type the name alone to see its value, or the name and a value to set it. Settings marked
(server) are changed by the host. **Quick Race** sets the laps and bots you pick, other games started from the menu use the defaults below; a
[dedicated server](../README.md#dedicated-server) reads `cfg/server.cfg`, which sets some of them differently.

| Variable | Default | Does |
| --- | --- | --- |
| `kart_laps` | 0 | Laps per race; 0 uses the map's value, 3 on `kart_arena` (server; `server.cfg`: 3) |
| `kart_races_per_map` | 1 | Races before the map changes (server; `server.cfg`: 2) |
| `kart_bot_quota` | 0 | Bots to keep in the game (server; `server.cfg`: 4) |
| `kart_bot_difficulty` | 1 | Bot skill: 0 easy, 1 normal, 2 hard (server) |
| `kart_items_enabled` | 1 | Item boxes on or off (server) |
| `kart_enabled` | 1 | `0; kill` respawns you as a normal HL2DM player (weapon keys: Options, Keyboard, *On foot*; server) |
| `cl_kart_model` | | Your kart: `racer` or `scrap`, from the next race or respawn. Empty or unknown: the server's default |
| `cl_kart_color` | 0 | Your kart's color: 0 red, 1 blue, 2 green, 3 yellow, 4 orange, 5 purple, 6 cyan, 7 pink |
| `kart_model` | `models/kart/kart_racer.mdl` | Model for players who picked no kart; takes effect on respawn (server) |
| `kart_hud` | 1 | Show the kart HUD |
| `cl_kart_minimap` | 1 | Show the minimap on the kart HUD |
| `kart_cam_dist`, `kart_cam_height`, `kart_cam_fov` | | Chase camera |
| `kart_cam_follow` | 6 | How tightly the camera follows turns; the other `kart_cam_*` values are in `cfg/kart_tuning.cfg` |
| `kart_body_roll`, `kart_body_drift_lean`, `kart_body_pitch` | 4, 4, 3 | Degrees kart bodies lean in turns, lean further in drifts, and pitch on throttle and brake; 0 is off |
| `kart_body_squash` | 0.2 | How far kart bodies squash on a hard landing, 0 to 0.5; 0 is off |
| `kart_wheel_spin` | 1 | How fast wheels are drawn rolling; 0 is off |
| `cl_kart_camera_effects` | 1 | 0 turns off all the camera effects below and every view shake in the kart; try it if the game makes you motion sick |
| `kart_cam_speed_fov` | 6 | Degrees the view widens from a standstill to top speed |
| `kart_boost_fov_kick` | 12 | Degrees the view widens during a boost (mini-turbo, nitro, boost pad) |
| `kart_boost_cam_pullback` | 30 | Units the camera pulls back during a boost |
| `kart_boost_shake` | 1.5 | Strength of the short shake when a boost starts, 0 to 10 |
| `kart_cam_land_dip` | 10 | Units the camera dips on a hard landing, 0 to 40 |
| `cl_kart_speed_streaks` | 1 | Strength of the streaks at the screen edges from 90% of top speed, 0 to 2 (0 is off) |
| `kart_music_volume` | 0.6 | Race music volume, 0 to 1 (0 is off) |
| `kart_gamepad_triggers` | 0 | 1: the triggers are an analog throttle and brake; `kart_gamepad.cfg` sets it |
| `kart_input_deadzone` | 0.1 | Part of a stick's or trigger's travel that does nothing (server) |
| `kart_steer_curve` | 1.5 | Analog steering curve: 1 is linear, higher is finer near the centre (server) |
| `kart_debug` | 0 | Overlay with speed, yaw and inputs (needs `sv_cheats 1`) |

Slipstream: stay close behind another kart at speed for a second and a half and your top speed goes up a little, until a
second after you pull out. Wind streaks show it is active. `kart_draft_bonus 0` turns it off (server).

Commands: `kart_respawn` (back on the track), `kart_select` (pick your kart, color and driver), `kart_bot_add`,
`kart_bot_kick` (host only), `kart_results`. Tuning values
(speed, acceleration, steering, drift) are in `cfg/kart_tuning.cfg`, with a comment on each; reload with `exec kart_tuning`.

### Steering feel

Server settings in `cfg/kart_tuning.cfg`. They apply at once, so try values in the console while driving.

| Variable | Default | Does |
| --- | --- | --- |
| `kart_steer_ramp` | 0.12 | Seconds from straight to full steering with a key held. Higher is smoother, lower more direct |
| `kart_steer_return` | 0.08 | Seconds from full steering back to straight after letting go. Steering the other way is faster than either |
| `kart_grip` | 14 | Grip at low speed: how fast the kart's direction of travel follows its nose. Lower slides more |
| `kart_grip_high_speed` | 9 | The same at top speed. Much below 5 the slide gets long, like on ice |
| `kart_turn_scrub` | 0.08 | Part of the top speed lost while steering fully; drifts and boosts lose none. 0 turns it off |

`kart_drift_slip_rate` (90) sets how quickly the kart swings into a drift and straightens out after it.
To turn the ramp, the slide and the scrub off, set `kart_steer_ramp 0; kart_steer_return 0; kart_grip 1000;
kart_grip_high_speed 1000; kart_turn_scrub 0`.

## Bugs

Report them to whoever you got the mod from, with your console output (`console.log` in the mod folder; add `-condebug`
to the launch options to get it).
