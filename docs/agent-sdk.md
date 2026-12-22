# Agent SDK

`tools/kartsdk` is a Python package that plays the game without a screen: it starts a dedicated server, adds karts it
drives itself, reads the whole race as data, moves time forward tick by tick and takes screenshots from the real client.
`tools/kart.py` is the same from the command line. Coding agents and people use it to test a change by driving, not by
reading code; the [scenario tests](#scenario-tests), the [bot race soak test](contributing.md#bot-race-soak-test) and
[`ingame_shot.sh`](map-editor.md) are built on it.

Players never see any of it: the game side is there only when the server was started with `-kartagent`, which the SDK
does and `game/run_server.sh` alone doesn't.

- [Install](#install)
- [Example](#example)
- [Command line](#command-line)
- [Python API](#python-api): [KartServer](#kartserver), [agent karts](#agent-karts), [state](#state),
  [time](#time-pause-and-exact-steps), [autopilot](#autopilot), [recording and plots](#recording-and-plots),
  [KartClient](#kartclient), [errors](#errors)
- [Console commands](#console-commands)
- [How it talks to the server](#how-it-talks-to-the-server)
- [Scenario tests](#scenario-tests)
- [MCP server](#mcp-server)
- [Recipes](#recipes)
- [Known limits](#known-limits)

## Install

Nothing to install for the SDK itself: system `python3`, standard library only. It needs:

- a build of the mod: `tools/check.sh --only build` (or `tools/kart.py build`)
- the dedicated server, Steam app 244310: `tools/setup_dedicated_server.sh` once (see the README's
  [dedicated server](../README.md#dedicated-server) section)
- only for `KartClient` and `kart.py shot`: Steam running and `gamescope`; `libX11` and `libXtst` for key presses
- only to write a plot as PNG instead of SVG: `rsvg-convert` or ImageMagick

Scripts outside `tools/` put it on the path first:

```python
import sys; sys.path.insert(0, "tools")
```

## Example

```python
import sys; sys.path.insert(0, "tools")
from kartsdk import KartServer

with KartServer(map="kart_arena", bots=3, laps=1, timescale=4) as s:
    me = s.add_agent("agent")
    s.start_race()
    while not me.state.finished:
        me.drive(*s.autopilot(me))
        s.step(ticks=4)
    print(me.state.position, me.state.finish_time)
```

This prints the agent's finish position and race time (for example `1 31.935`) after about 15 seconds, and leaves no
process, port or scratch directory behind.

## Command line

`tools/kart.py <command> --help` lists every option. `--map`, `--bots`, `--difficulty`, `--laps`, `--timescale`,
`--set CONVAR=VALUE` (repeatable) and `--build DIR` (another checkout) are shared by the commands that start a server.

| Command | What it does |
| --- | --- |
| `kart.py serve --map kart_arena --bots 4` | Runs a server until Ctrl-C. `cmd` and `state` talk to it (over RCON on the loopback) |
| `kart.py cmd "kart_agent_add me" "kart_agent_ready all"` | Sends console commands to the `serve` server and prints the answers |
| `kart.py state [--watch] [--full] [--json]` | Prints the race on the `serve` server: a table, or the JSON |
| `kart.py race --bots 8 --laps 2 --runs 3` | Runs bot races and prints results as JSON: winner, each bot's time, best lap, respawns |
| `kart.py drive --drive-laps 3 --record lap.jsonl` | Drives laps with the autopilot, alone or among bots, and prints the lap times as JSON |
| `kart.py shot --map kart_arena --out hud.png --cmd "kart_agent_give 1 seeker"` | Screenshot from the real client; `--cmd` also takes `wait:SECONDS` and `key:NAME[,SECONDS]` |
| `kart.py plot lap.jsonl other.jsonl --out lap.svg` | Speed over time and the driven line of one or more recordings, overlaid |
| `kart.py build` | Builds the mod (`tools/check.sh --only build`) |
| `kart.py compare origin/master --scenario drive --runs 3` | Builds a git ref in a worktree, runs the same races or laps on it and on this checkout, prints both and the difference |

## Python API

Everything is importable from `kartsdk`: `KartServer`, `KartClient`, `Autopilot`, `Race`, `Kart`, `Track`, the errors.
The docstrings in `tools/kartsdk/*.py` have the details; this is the overview.

### KartServer

```python
KartServer(map="kart_arena", bots=0, bot_difficulty=1, agents=0, laps=None, timescale=1, convars=None, build=None,
           port=None, public=False, agent=True, args=(), maxplayers=None, start_timeout=60, keep=False, transport="pty", hold=True)
```

A context manager: `with KartServer(...) as s:` starts srcds through `game/run_server.sh` in a scratch directory and
stops it on exit, on an exception, on Ctrl-C and on SIGTERM. Several can run at once: each takes its own free port
(27200 to 27399) and binds 127.0.0.1 unless `public=True`.

| Argument | Meaning |
| --- | --- |
| `map` | Map name |
| `bots`, `bot_difficulty` | Kart bots and how good they are (0 easy, 1 normal, 2 hard) |
| `agents` | Agent karts added at the start, in `s.agents` |
| `laps` | Laps per race; `None` keeps the map's |
| `timescale` | `host_timescale`: game seconds per real second while the game runs freely |
| `convars` | Dict of console variables, set at every map start |
| `build` | Another checkout (or its `game/` directory) to run, for old and new comparisons |
| `agent` | `False` starts without `-kartagent`: a plain server (`cmd`, `log` and bots only) |
| `hold` | `True` keeps a race from starting until `start_race()`; `False` lets the game start it as it does for people |
| `transport` | `"pty"` or `"rcon"`: see [How it talks to the server](#how-it-talks-to-the-server) |
| `keep` | Keep the scratch directory (with `console.log`) after the server stops |

| Method | What it does |
| --- | --- |
| `s.cmd(text)` | Runs a console command, returns what it printed |
| `s.set(name=value, ...)`, `s.get(name)` | Console variables |
| `s.state(full=False)` | The race as a [`Race`](#state); `full` adds item boxes and loose items |
| `s.track` | The map's [`Track`](#state): checkpoints, grid, racing line |
| `s.add_agent(name=None)` | Adds an agent kart, returns it |
| `s.kart(who)` | The agent kart handle for an entity index or name (bots too, to teleport or hit them) |
| `s.start_race(restart=False)` | Makes every agent ready and waits for GO; `restart` restarts a running race first |
| `s.wait_for(predicate, timeout=30, full=False)` | Waits until `predicate(race)` is true, returns that state; steps the game while it is frozen |
| `s.step(ticks=N)` or `s.step(seconds=S)` | Runs exactly that long, returns the state, leaves the game frozen |
| `s.pause()`, `s.resume()`, `s.paused` | Freezes the game, lets it run freely again |
| `s.autopilot(kart, **options)` | The racing-line driver's input for `kart` now, for `kart.drive(*...)` |
| `s.record(path, every=1)` | Records the state to a file until closed: see [Recording and plots](#recording-and-plots) |
| `s.log`, `s.log_tail(lines)` | The server console so far |
| `s.stop()` | Stops the server and removes its scratch directory |

### Agent karts

An agent kart is a player without a connection, like a bot, that does what the script says and nothing else. It races,
is ranked, picks up items and can be hit like anyone.

| Method | What it does |
| --- | --- |
| `kart.drive(throttle, steer, drift=False, item=False, ticks=None, lookback=False, respawn=False)` | Holds this input for `ticks` (default 33, half a second; then the kart coasts). `throttle` -1 to 1, `steer` -1 left to 1 right. `item` and `respawn` are one press. `lookback` with `item` uses the item backward |
| `kart.stop()` | No input |
| `kart.state` | The kart's [`Kart`](#state) now |
| `kart.teleport(x, y, z, yaw=0, speed=0)` | Puts it there, facing `yaw`, driving at `speed` |
| `kart.give(item, uses=1)` | `nitro_can`, `hubcap`, `seeker`, `oil_slick`, `buffer` or `none` |
| `kart.hit("spin")`, `kart.hit("stun")` | Hits it, as an item would |
| `kart.checkpoint(lap, checkpoint)` | Sets its lap and the checkpoint it passed last (`checkpoints - 1`: only the line is left) |
| `kart.ready(True)` | Ready signal; with `hold=False` a kart that isn't ready holds the grid |
| `kart.kick()` | Removes it |

### State

`Race`: `tick`, `time`, `tick_interval`, `paused`, `map`, `state` (`waiting`, `countdown`, `racing`, `finishing`,
`results`), `state_left`, `laps`, `checkpoints`, `line_length`, `karts`, `items` (with `full`), and the helpers
`kart(index_or_name)`, `racers` (by position), `boxes`, `loose_items`.

`Kart`: `index`, `userid`, `name`, `kind` (`agent`, `bot`, `human`), `alive`, `spectating`, `frozen`, `ready`, `origin`,
`angles`, `yaw`, `velocity`, `speed`, `kart_speed` (along the heading, negative in reverse), `on_ground`, `lap`,
`checkpoint` (the next one), `progress` (laps with fraction), `position`, `racing`, `late_join`, `finished`, `dnf`,
`finish_time`, `best_lap`, `lap_time`, `wrong_way`, `item`, `item_count`, `roulette`, `buffer`, `drift` (-1 left, 1 right),
`drift_time`, `drift_charge`, `drift_tier`, `hop`, `boost`, `boost_scale`, `draft`, `hit` (`spinout`, `stun`, `none`),
`hit_left`, `line_distance`, `line_offset` (where it is along and beside the racing line), `input_ticks`.

`Item`: `cls` (`kart_item_box`, `kart_proj_hubcap`, `kart_proj_seeker`, `kart_hazard_oil`), `entindex`, `origin`,
`velocity`, `available` (boxes), `owner`.

`Track`: `checkpoints` (index, origin, bounds), `grid` (slot, origin, yaw), `line` (points with distance, width, speed
scale, drift mark), `line_length`, and `point_at(distance)`, `heading_at(distance)`, `turn_ahead(distance, ahead)`.

### Time: pause and exact steps

By default the game runs in real time (times `timescale`), and `state()` is whatever the race is at that moment. For
tests that have to give the same result every time, freeze it:

```python
s.pause()                 # or just call step(): it freezes the game by itself
me.drive(1.0, 0.0)
race = s.step(ticks=4)    # exactly 4 ticks (0.06 s of game time), as fast as the server can
```

Between steps no game time passes, however long the script thinks. A step of 4 ticks with a `drive` takes about 7 ms;
long steps run at several thousand ticks a second. `s.resume()` lets the game run freely again.

The engine can't be paused from a dedicated server's console (`pause` and `setpause` do nothing there). The SDK
freezes it with the engine's own `host_framerate`: a tiny value makes every server frame too short for a game tick, and
`ticks * tick_interval` makes the next frame run exactly that many. `Race.step_overshoot` counts ticks that ever ran
beyond a step; it stays 0.

### Autopilot

`s.autopilot(kart)` returns `(throttle, steer, drift, item)` from a pure-pursuit driver on the bots' racing line
(`kartsdk.autopilot.Autopilot`), good for a clean lap near the hard bots' times. Options: `lookahead`, `steer_gain`,
`offset` (units right of the line), `speed_scale`, `drift`, `use_items`, `stuck_time`.

`kartsdk.autopilot.drive_laps(server, kart=None, laps=1, **options)` drives whole laps stepped, and returns the lap
times, top speed and respawns. With `use_items=False` two runs of the same build give the same times to the
millisecond.

### Recording and plots

```python
with s.record("lap.jsonl", every=4):
    drive_laps(s, me, laps=1)
```

writes one JSON line of race state every 4 ticks. `kart.py plot lap.jsonl --out lap.svg` (or
`kartsdk.record.plot_svg`) draws speed over time and the driven line, several recordings overlaid, optionally over the
map's overview image. `kartsdk.record.load(path)` gives the states back as `Race` objects.

### KartClient

```python
from kartsdk import KartClient
with KartClient(map="kart_arena", bots=3) as game:      # the real client, headless in gamescope
    game.wait_for_map()
    game.cmd("kart_agent_give 1 seeker")                 # kart_agent_* work on its listen server
    game.key("w", hold=1.0)                              # a real key press
    game.screenshot("hud.png")
```

It needs Steam running and takes about 15 seconds to reach the map. `cmd`, `key`, `screenshot`, `aim` and `shoot`
(camera shots, what `ingame_shot.sh` uses), `log`, `quit`. The client runs its own listen server with the same
`-kartagent` commands, so a race state can be set up for a HUD screenshot.

### Errors

All are `kartsdk.KartError`: `BuildMissing` (no `server.so`: build first), `ServerNotInstalled`, `SteamNotRunning`,
`PortInUse`, `ServerCrashed` (its `tail` and message carry the end of the server log), `KartTimeout` (a `wait_for`,
command or start that took too long; the message says what the race was doing) and `CommandError` (the game answered
`error ...`).

## Console commands

With `-kartagent` on the command line the server has these; without it they don't exist. They can be run from the
server console and RCON, and on a listen server by its host. Each answers one line starting `[kart_agent] ok` or
`[kart_agent] error`.

| Command | What it does |
| --- | --- |
| `kart_agent_state [full]` | Prints the race state as one JSON line; `full` adds item boxes and loose items |
| `kart_agent_track` | Prints checkpoints, grid slots and the racing line as JSON |
| `kart_agent_add [name]` | Adds an agent kart |
| `kart_agent_kick [player\|all]` | Removes agent karts |
| `kart_agent_input <player> <throttle> <steer> <buttons> [ticks]` | Input for an agent kart, held for `ticks` (default 33). Buttons: a number (1 drift, 2 item, 4 look back, 8 respawn) or names joined with `+` |
| `kart_agent_ready [player\|all] [0\|1]` | Ready signal; `all` also lets a held grid go |
| `kart_agent_teleport <player> <x> <y> <z> <yaw> [speed]` | Moves any kart |
| `kart_agent_give <player> <item\|none> [uses]` | Gives an item |
| `kart_agent_hit <player> spin\|stun` | Hits a kart |
| `kart_agent_checkpoint <player> <lap> <checkpoint>` | Sets lap and last checkpoint |
| `kart_agent_step <ticks> [full]` | Runs exactly that many ticks, then prints `[kart_agent] stepped` and the state |
| `kart_agent_pause <0\|1>` | Freezes the game, or lets it run |
| `kart_agent_hold <0\|1>` (variable) | 1: no race starts until `kart_agent_ready all` |

`<player>` is an entity index or a name.

## How it talks to the server

The SDK starts srcds on a pseudo-terminal and types on its console, and reads the answers from the console output.
That is the default (`transport="pty"`) because the server reads its console every frame, also while the game is
frozen, so commands work between steps and take about two frames.

RCON also works (`transport="rcon"`, and `kart.py cmd` and `state` use it to reach a `kart.py serve` in another
process): TCP on the game port, loopback only, with a password made up for each run. But the engine answers RCON only on
game ticks, so it is slower and silent while the game is frozen: stepping needs the console.

## Scenario tests

`tools/test/scenarios/` has one script per situation: top speed, drift boost, hop, off-road, wall, boost pad, item box,
each item, seeker, laps and checkpoints, respawn, race flow, an autopilot lap. Each starts its own server on the flat test
map `kart_test_scenarios` (built by `assets_src/maps/kart_test_scenarios.py`: a rectangle of track and an open skid pad
with a grass strip), puts an agent kart into the situation, steps the game and checks what happened against the shipped
`kart_tuning.cfg`. A script exits with 0 and a `PASS` line or 1 and a `FAIL` line that says what was expected.

```sh
tools/test/run_scenarios.sh            # all of them side by side, about 20 seconds; prints only failures
tools/test/run_scenarios.sh -v laps    # one, with its PASS line
tools/test/scenarios/top_speed.py      # or run a script directly
KART_SCENARIO_SET=kart_max_speed=500 tools/test/run_scenarios.sh    # see them fail
```

`tools/check.sh` runs them after the other tests when the dedicated server is installed, and says
`scenarios: SKIPPED` where it isn't. Run them before a pull request that changes gameplay.

To add one, copy a short script such as `offroad.py`: `run(name, body)` from `_common.py` starts the server and calls
`body(server, kart)`; `place`, `hold`, `expect` and `near` do the rest. Take expected numbers from `TUNING`, not from what
the game does today. Spots on the map are in `SPOTS` (`assets_src/maps/kart_test_scenarios.json`).

## MCP server

`tools/kartsdk/mcp.py` offers the SDK to MCP clients over stdin and stdout, with the tools `start`, `cmd`, `state`,
`drive`, `screenshot` and `stop`. Register it with Claude Code from the repository root:

```sh
claude mcp add kart -e PYTHONPATH=tools -- python3 -m kartsdk.mcp
```

The game is frozen between calls: `drive` sets an input (or the autopilot), runs the game for the given seconds and
returns the state. `screenshot` starts the real client on a map (needs Steam) and returns a PNG.

## Recipes

**Measure a tuning change.** Laps with the autopilot, before and after:

```sh
tools/kart.py drive --drive-laps 3 --runs 2
tools/kart.py drive --drive-laps 3 --runs 2 --set kart_grip=18
```

**Reproduce a bug at a spot.** Put a kart there with the speed and state it had, and step:

```python
with KartServer(map="kart_arena", agents=1) as s:
    me = s.agents[0]
    s.start_race()
    me.teleport(1200, -340, 8, yaw=90, speed=650)
    me.give("hubcap")
    for _ in range(40):
        me.drive(1.0, -1.0, drift=True)
        k = s.step(ticks=2).kart(me.index)
        print(k.origin, k.speed, k.drift_tier)
```

**Screenshot the HUD in a race state.**

```sh
tools/kart.py shot --map kart_arena --bots 3 --out hud.png --cmd "kart_agent_give 1 seeker" --cmd wait:1
```

**Compare with master.** The same bot races or autopilot laps on a build of another ref:

```sh
tools/kart.py compare origin/master --scenario drive --drive-laps 2 --runs 2
```

It builds the ref in a temporary git worktree (a couple of minutes the first time, ccache helps), and removes it.

## Known limits

- `KartClient.connect()` to a `KartServer` doesn't work yet: the client only prints "Retrying". Use the client's own
  listen server (`KartClient(map=...)`) for screenshots. Two clients can't run at once.
- The engine ignores all player input for the first 3 game seconds of a map. `KartServer` steps past them at the start,
  so scripts don't notice; after a `changelevel` by hand, wait 3 seconds before driving.
- Items from boxes are random, so races with items differ from run to run. Stepped runs without items repeat exactly.
- Freezing a running game takes a frame or two, so `pause()` lands a tick or two after the call. Steps from a frozen
  game are exact.
- RCON is answered only on game ticks: use the default transport for anything stepped.
- srcds needs a lowercase path. The SDK's scratch directories are under `$XDG_RUNTIME_DIR`, which is.
- A script killed with SIGKILL can't clean up: the server is still killed (it is tied to its parent), but its scratch
  directory `kartsdk-*` in `$XDG_RUNTIME_DIR` stays.
- The scenario tests found that a kart drives through an item box without a pickup while the box is in the upper half
  of its bob. `scenarios/item_box.py` waits for the lower half until that is fixed.
