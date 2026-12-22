# Contributing

The overview is in the [README](../README.md). This is the longer version.

## Build

Requirements: Source SDK Base 2013 Multiplayer from Steam, and podman (the build runs in the Steam Runtime container).

```sh
cd src && ./buildallprojects
```

If a change adds or removes source files in a `.vpc`, delete `src/_vpc_/sdk_everything_release/` first. Never
commit build output. On Windows use `src/createallprojects.bat` and Visual Studio.

Run the mod with `cd game && ./mod_hl2mp_linux64 -condebug -windowed -novid +sv_cheats 1 +map kart_arena`, or a dedicated
server with `game/run_server.sh` (install it once with `tools/setup_dedicated_server.sh`; see the README's
[dedicated server](../README.md#dedicated-server) section, also for a bot race without the game). Keep `-condebug`: it writes the console to
`game/mod_hl2mp/console.log` (the dedicated server: `~/.local/share/hl2kart/run/<port>/mod_hl2mp/console.log`), which is
half of any crash report.

## When the game crashes

**Before you start the game again**, copy the log (the next run adds to the same file) and find the dump:

```sh
cp game/mod_hl2mp/console.log ~/crash-console.log
ls -lt /tmp/dumps/                      # Steam's crash handler writes crash_<date>_<n>.dmp here
```

Every Steam process on the machine dumps into `/tmp/dumps`, not just the game: the Steam client's own browser
(`steamwebhelper`) leaves `assert_*.dmp` files there without anything having crashed. The folder is usually emptied at
reboot. If there is no dump from the time of the crash, look for a core with `coredumpctl list` and open it with
`coredumpctl gdb <pid>`.

**Read the dump** with:

```sh
tools/debug/stackwalk.sh /tmp/dumps/crash_20261222120000_1.dmp     # --all-threads for more than the crashing one
```

It prints which process the dump is from (and says so when that isn't the game), when, the stack with functions and
lines, and the end of `console.log`. The first run builds Google Breakpad's tools into `tools/debug/breakpad`
(gitignored; needs `git`, `make` and `g++`).

- Function names and lines need the very build that crashed (`client.so`, `server.so` and the `.dbg` files beside them in
  `game/mod_hl2mp/bin/linux64/`): rebuilding replaces it. The script compares build IDs and
  warns when they differ. Read the dump before you rebuild, or check out the commit the game was built from and build that.
- Valve's libraries (`engine.so`, `vphysics.so`, ...) have no symbols, so their frames show the nearest exported name or
  only an offset. The first `client.so` or `server.so` frame below them is where to look.
- Frames marked `stack scanning` are guesses.

**Run the client under gdb** when it crashes repeatedly or leaves no dump:

```sh
cd game && GAME_DEBUGGER=gdb ./mod_hl2mp_linux64 -allowdebug -condebug -windowed -w 1600 -h 900 -novid +sv_cheats 1 +map kart_arena
```

The SDK's `hl2.sh` starts gdb and stops at `main`: type `continue`. After the crash, `bt` prints the stack and
`thread apply all bt` every thread's. `-allowdebug` lets the engine load debug builds (`./buildallprojects debug`, slower
but with every variable readable) and does no harm with a release build. Keep `-windowed`: a full-screen game that stops
in the debugger covers it.

Put the script's output (or the `bt`), what you were doing and the commit in the ticket. Don't attach the `.dmp` itself:
Steam puts your environment variables in it.

## Tools

`tools/setup_venv.sh` makes a local Python environment (`tools/venv`, gitignored). Other tools:

| Path | Does |
| --- | --- |
| `tools/assets/fetch.py` | Downloads the third-party asset packs ([`asset-pipeline.md`](asset-pipeline.md#third-party-packs)) |
| `tools/setup_dedicated_server.sh` | Installs `steamcmd` and the dedicated server for `game/run_server.sh` |
| `tools/img2vtf.py` | PNG to VTF |
| `tools/blender/` | Blender + Blender Source Tools for model export |
| `tools/wine/` | Wine setup for the Windows-only Source compilers (`studiomdl`, `vbsp`, `vvis`, `vrad`) |
| `tools/mapedit/ingame_shot.sh` | In-game screenshots of a map from given cameras; starts the game ([`map-editor.md`](map-editor.md)) |
| `tools/snd_convert.sh`, `tools/wav_loop.py` | Sound conversion |
| `tools/check.sh` | The check to run before a pull request: build, asset checks, tests ([Before you open a PR](#before-you-open-a-pr)) |
| `tools/test/soak_race.sh` | Bot races on the dedicated server, checked from its log ([Bot race soak test](#bot-race-soak-test)) |
| `tools/kart.py`, `tools/kartsdk/` | Agent SDK: play the game headless from Python or the command line ([`agent-sdk.md`](agent-sdk.md)) |
| `tools/test/run_scenarios.sh` | Scenario tests: karts driven through set situations on a dedicated server ([`agent-sdk.md`](agent-sdk.md#scenario-tests)) |
| `install.sh` (repository root) | Installs the mod into Steam's `sourcemods/` ([`playing.md`](playing.md#install)); tested by `tools/test/test_install.sh` |
| `tools/test_assets.sh` | Self-test of the texture and sound tools |
| `tools/debug/stackwalk.sh` | Reads a crash dump: process, time, stack, log ([When the game crashes](#when-the-game-crashes)) |
| `tools/release/build_release.sh` | Builds the release zip ([`release.md`](release.md)) |
| `tools/release/credits_audit.py` | Checks `CREDITS.md` covers every non-Valve file |

Pipelines: [`asset-pipeline.md`](asset-pipeline.md), [`modeling-guide.md`](modeling-guide.md),
[`mapping-guide.md`](mapping-guide.md), [`dressing-kit.md`](dressing-kit.md).

## Asset policy

The licence rule is in [`asset-pipeline.md`](asset-pipeline.md#asset-policy): anything that is legal to ship in a
free, non-commercial mod, with its author and licence recorded.

- Existing Source content can be referenced by path ([`valve-content.md`](valve-content.md) lists paths). Never copy Valve files into the repo.
- Agent-built models are made with Blender scripts under `assets_src/`; compiled outputs go under `game/mod_hl2mp/`.
- Downloaded packs go through `tools/assets/fetch.py` ([Third-party packs](asset-pipeline.md#third-party-packs)) and are never committed raw.
- **Every non-Valve file under `game/mod_hl2mp/` needs a row in `CREDITS.md`** (path or glob, asset, author, source, license).
  Check with:

  ```sh
  tools/release/credits_audit.py
  ```

  It fails for a file with no row, for a row that matches no file and for a row whose licence is not allowed. Files that come from Valve's SDK are listed in the
  script and need no row; add a path there only for a genuinely Valve-derived file.

## Before you open a PR

Before you open a PR, run `tools/check.sh` and paste its summary.

```sh
tools/check.sh
```

It builds the hl2mp client and server (release, in the Steam Runtime container through podman, with ccache), then runs
`tools/test_assets.sh`, the credits audit and, when present, `tools/check_assets.sh` and the tests in `tools/test/` (`test_*`),
then the [scenario tests](agent-sdk.md#scenario-tests) when the dedicated server is installed (`scenarios: SKIPPED` in the
summary when it isn't). It prints only errors and a one-line summary. `--no-build` skips the build; `--only build`,
`--only assets`, `--only tests` or `--only scenarios` runs one part. It needs `podman`, `python3`, ImageMagick (`magick`) and `ffmpeg`, and creates
`tools/venv` on the first run.

### Bot race soak test

Before a pull request that changes gameplay (movement, items, bots, checkpoints, the race flow or a map), also run:

```sh
tools/test/soak_race.sh                          # kart_arena, about a minute
tools/test/soak_race.sh --races 1 <map>          # another map; --help lists the options
```

It needs a build of the mod and the dedicated server, Steam app 244310: install it once with
`tools/setup_dedicated_server.sh` (see the README's [dedicated server](../README.md#dedicated-server) section). There is
no GitHub Action for it and `tools/check.sh` doesn't run it: people and agents run it by hand.

It starts `game/run_server.sh` with 8 bots, runs 2 races of 2 laps at 4 times the speed and prints a table for each: bot,
finish position, total time, best lap and respawns. It exits with 1 and lists the problems when a bot didn't finish, a lap
took less than 20 or more than 60 seconds (`--lap-min`, `--lap-max`: set them for other maps), a bot was put back on the
track more than 5 times in a race, the server stopped or ran out of time, or the log has a script error, a failed assert
(debug builds only) or a `Host_Error`. Paste the table into the pull request.

It is built on the [agent SDK](agent-sdk.md) (`tools/kartsdk/soak.py`). To test a change by driving a kart yourself from a
script (a spot, a speed, an item, exact steps of game time), use the SDK directly.

Bots don't drive the same race twice. If a run fails, run it a few times on `master` too before you blame your change.
`--log <file>` checks the log of an earlier run again.

The lines it reads come from the server convar `kart_log_race 1`, which works on any server:

```
[kart_log] start 2 laps 8 karts
[kart_log] lap "Alyx" 1/2 34.29                              (seconds)
[kart_log] respawn "Eli" stuck lap 1 next 3 from 10 20 30    (zone, kill_z, command or stuck; next checkpoint; position)
[kart_log] finish "Alyx" 1 68.86 34.29                       (position, total, best lap; dnf instead of finish)
```

## Pull requests

Branch from `master`, keep one concern per pull request, and say how you verified it. Contributions to the SDK code are
under Valve's terms (see `CONTRIBUTING`).

A merge from Valve's upstream brings `.github/pull_request_template.md` back (it is Valve's template, about contributing
to their SDK). Delete it again in the merge: `git rm -r .github`.
