#!/usr/bin/env python3
"""The agent SDK from the command line. A thin wrapper around tools/kartsdk; see docs/agent-sdk.md.

  tools/kart.py serve [--map M] [--bots N] ...     run a server until Ctrl-C
  tools/kart.py cmd "console command"              send a command to it, print the answer
  tools/kart.py state [--watch] [--full] [--json]  the race on it
  tools/kart.py race --bots N --laps N             run one bot race, print the results as JSON
  tools/kart.py drive [--laps N] [--record FILE]   drive laps with the autopilot, print the lap times
  tools/kart.py shot --out FILE [--cmd C]...       a client screenshot of a scene set up with commands
  tools/kart.py plot FILE... -o OUT.svg|png        speed and driven line of recordings
  tools/kart.py build                              build the mod (podman, ninja; no terminal needed)
  tools/kart.py compare REF                        build REF in a worktree, run the same scenario on both
"""
import argparse
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from kartsdk import KartError, KartServer  # noqa: E402
from kartsdk.server import REPO  # noqa: E402

SESSIONS = Path(os.environ.get("XDG_RUNTIME_DIR") or tempfile.gettempdir()) / "kartsdk-serve"


def server_options(parser, bots=0, laps=None, timescale=1):
    parser.add_argument("--map", default="kart_arena")
    parser.add_argument("--bots", type=int, default=bots, help=f"kart bots ({bots})")
    parser.add_argument("--difficulty", type=int, default=1, choices=(0, 1, 2), help="bot skill: 0 easy, 1 normal, 2 hard")
    parser.add_argument("--laps", type=int, default=laps, help="laps per race (the map's)")
    parser.add_argument("--timescale", type=float, default=timescale, help=f"host_timescale ({timescale})")
    parser.add_argument("--set", action="append", default=[], metavar="CONVAR=VALUE",
                        help="a console variable, set at every map start; repeatable")
    parser.add_argument("--build", metavar="DIR", help="another checkout to run instead of this one")


def convars(options):
    out = {}
    for item in options.set:
        name, sep, value = item.partition("=")
        if not sep:
            sys.exit(f"kart: --set {item}: expected CONVAR=VALUE")
        out[name.strip()] = value.strip()
    return out


def make_server(options, **more):
    settings = dict(map=options.map, bots=options.bots, bot_difficulty=options.difficulty, laps=options.laps,
                    timescale=options.timescale, convars=convars(options), build=options.build)
    settings.update(more)
    return KartServer(**settings)


# -- serve, cmd, state ---------------------------------------------------------------------------------

def cmd_serve(options):
    """Runs free (not frozen), so other processes can talk to it over rcon with `cmd` and `state`."""
    with make_server(options, port=options.port, public=options.public, agents=options.agents,
                     hold=options.hold) as server:
        SESSIONS.mkdir(parents=True, exist_ok=True)
        session = SESSIONS / f"{server.port}.json"
        session.write_text(json.dumps({"port": server.port, "password": server._password, "pid": os.getpid(),
                                       "map": server.map}))
        os.chmod(session, 0o600)
        try:
            print(f"kart: {server.map} on port {server.port}, {server.bots} bots"
                  + (", the race waits for: tools/kart.py cmd 'kart_agent_ready all'" if options.hold else "")
                  + f"\nkart: console log {server.log_path}; Ctrl-C stops the server", flush=True)
            shown = 0
            while True:
                server._check_alive()
                if options.log:
                    log = server.log
                    sys.stdout.write(log[shown:])
                    sys.stdout.flush()
                    shown = len(log)
                time.sleep(0.2)
        finally:
            session.unlink(missing_ok=True)


def find_session(port):
    sessions = []
    for path in sorted(SESSIONS.glob("*.json")) if SESSIONS.is_dir() else []:
        try:
            data = json.loads(path.read_text())
            os.kill(data["pid"], 0)
        except (OSError, ValueError, KeyError):
            path.unlink(missing_ok=True)  # its server is gone
            continue
        sessions.append(data)
    if port:
        sessions = [s for s in sessions if s["port"] == port]
    if not sessions:
        sys.exit("kart: no server is running" + (f" on port {port}" if port else "") + ": start one with tools/kart.py serve")
    if len(sessions) > 1:
        sys.exit("kart: several servers are running, pick one with --port: " + ", ".join(str(s["port"]) for s in sessions))
    return sessions[0]


def session_rcon(options):
    from kartsdk.rcon import Rcon
    session = find_session(options.port)
    return Rcon("127.0.0.1", session["port"], session["password"])


def cmd_cmd(options):
    rcon = session_rcon(options)
    for command in options.command:
        sys.stdout.write(rcon.command(command))


def read_state(rcon, full):
    from kartsdk.server import PREFIX
    from kartsdk.state import Race
    out = rcon.command("kart_agent_state full" if full else "kart_agent_state")
    start = out.find(PREFIX + "state ")
    if start < 0:
        sys.exit("kart: the server has no kart_agent_state: " + out.strip()[:200])
    line = out[start + len(PREFIX) + 6:].split("\n", 1)[0]
    return line, Race.from_json(json.loads(line))


def print_state(race):
    print(f"{race.map}  {race.state}" + (f" ({race.state_left:.1f}s left)" if race.state_left else "")
          + f"  tick {race.tick}  time {race.time:.2f}" + ("  frozen" if race.paused else ""))
    print(f"{'#':>2} {'name':<20} {'kind':<5} {'pos':>3} {'lap':>3} {'cp':>2} {'speed':>6} {'item':<10} flags")
    for kart in sorted(race.karts, key=lambda k: (k.position or 99, k.index)):
        flags = [name for name, on in (("finished", kart.finished), ("dnf", kart.dnf), ("drift", kart.drifting),
                                       ("boost", kart.boosting), (kart.hit, kart.hit != "none"),
                                       ("wrong way", kart.wrong_way), ("air", not kart.on_ground),
                                       ("frozen", kart.frozen), ("spectating", kart.spectating)) if on]
        print(f"{kart.index:>2} {kart.name[:20]:<20} {kart.kind:<5} {kart.position:>3} {kart.lap:>3} {kart.checkpoint:>2} "
              f"{kart.speed:>6.0f} {kart.item:<10} {', '.join(flags)}")
    for item in race.items:
        print(f"   {item.cls:<18} at {item.origin[0]:.0f} {item.origin[1]:.0f} {item.origin[2]:.0f}"
              + ("" if item.available is None else "" if item.available else "  (taken)"))


def cmd_state(options):
    rcon = session_rcon(options)
    while True:
        line, race = read_state(rcon, options.full)
        if options.json:
            print(line, flush=True)
        else:
            if options.watch:
                sys.stdout.write("\033[2J\033[H")
            print_state(race)
            sys.stdout.flush()
        if not options.watch:
            return
        time.sleep(options.interval)


# -- race, drive ---------------------------------------------------------------------------------------

def one_race(options, build=None):
    from kartsdk.race import run_race
    with make_server(options, **({"build": build} if build else {})) as server:
        # Frozen and stepped: as fast as the server can go, whatever the timescale.
        if server.supports_agent:
            server.pause()
        return run_race(server, timeout=options.timeout)


def cmd_race(options):
    results = [one_race(options) for _ in range(options.runs)]
    print(json.dumps(results[0] if options.runs == 1 else results, indent=2))


def one_drive(options, build=None, record=None):
    from kartsdk.autopilot import drive_laps
    with make_server(options, **({"build": build} if build else {})) as server:
        pilot = {"drift": not options.no_drift, "use_items": options.items, "offset": options.offset,
                 "speed_scale": options.speed_scale}
        recorder = server.record(record, every=options.every) if record else None
        result = drive_laps(server, laps=options.drive_laps, timeout=options.timeout, **pilot)
        if recorder:
            recorder.close()
        return {"map": server.map, "laps": result.times, "total": result.total, "best": result.best,
                "top_speed": round(result.top_speed, 1), "respawns": result.respawns, "position": result.position,
                "finished": result.finished}


def cmd_drive(options):
    if options.laps is None:
        options.laps = options.drive_laps
    results = [one_drive(options, record=options.record if run == 0 else None) for run in range(options.runs)]
    print(json.dumps(results[0] if options.runs == 1 else results, indent=2))


# -- shot ----------------------------------------------------------------------------------------------

def cmd_shot(options):
    from kartsdk import KartClient
    with KartClient(map=options.map, bots=options.bots, kart=not options.on_foot, timeout=options.timeout,
                    window=options.window) as game:
        game.wait_for_map()
        game.hide_panel()
        game.sleep(options.wait)
        for step in options.cmd:
            kind, _, value = step.partition(":")
            if kind == "wait":
                game.sleep(float(value))
            elif kind == "key":
                name, _, hold = value.partition(",")
                game.key(name, float(hold or 0.05))
            else:
                out = game.cmd(step).strip()
                if out:
                    print(out)
        game.sleep(options.settle)
        game.screenshot(options.out)
        print(f"wrote {options.out}")
        game.quit()


# -- plot ----------------------------------------------------------------------------------------------

def cmd_plot(options):
    from kartsdk import record
    recordings = []
    for path in options.files:
        header, states = record.load(path)
        if not states:
            sys.exit(f"kart: {path} has no recorded states")
        recordings.append((Path(path).stem, header, states))
    overview = None
    if options.overview:
        try:
            image, x, y, scale = options.overview.split(",")
            overview = (image, float(x), float(y), float(scale))
        except ValueError:
            sys.exit("kart: --overview takes IMAGE,X,Y,SCALE (pos_x, pos_y and scale of the map's resource/overviews/<map>.txt)")
    svg = record.plot_svg(recordings, karts=options.kart or None, overview=overview, title=options.title)
    record.write_plot(svg, options.out)
    print(f"wrote {options.out}")


# -- build, compare ------------------------------------------------------------------------------------

def build(checkout):
    """The build tools/check.sh does: vpc and ninja in the Steam Runtime container, no terminal needed."""
    script = Path(checkout) / "tools" / "check.sh"
    if not script.is_file():
        # A ref from before tools/check.sh: this checkout's script, on that tree.
        script = REPO / "tools" / "check.sh"
        if not (Path(checkout) / "src" / "devtools").is_dir():
            raise KartError(f"{checkout} is not a checkout of this mod")
        temp = Path(checkout) / "tools" / "check.sh"
        temp.parent.mkdir(exist_ok=True)
        shutil.copy2(script, temp)
        script = temp
    done = subprocess.run([str(script), "--only", "build"], cwd=checkout)
    if done.returncode:
        raise KartError(f"the build of {checkout} failed (see above)")


def cmd_build(options):
    build(options.build or REPO)


def summarize(scenario, runs):
    """The numbers to compare: one row per run, and their mean."""
    rows = []
    for result in runs:
        if scenario == "drive":
            rows.append({"best_lap": result["best"], "total": result["total"], "respawns": result["respawns"],
                         "top_speed": result["top_speed"]})
        else:
            done = [k for k in result["karts"] if k["finished"]]
            laps = [lap for k in result["karts"] for lap in k["laps"]]
            rows.append({"winner_total": done[0]["total"] if done else None,
                         "mean_lap": round(sum(laps) / len(laps), 3) if laps else None,
                         "best_lap": min(laps) if laps else None, "finished": len(done),
                         "respawns": sum(k["respawns"] for k in result["karts"])})
    mean = {}
    for key in rows[0] if rows else []:
        values = [row[key] for row in rows if row[key] is not None]
        mean[key] = round(sum(values) / len(values), 3) if values else None
    return {"runs": rows, "mean": mean}


def cmd_compare(options):
    if options.laps is None:
        options.laps = options.drive_laps
    base = Path(tempfile.mkdtemp(prefix="kart-compare-"))
    tree = base / "ref"
    one = one_drive if options.scenario == "drive" else one_race
    try:
        done = subprocess.run(["git", "-C", str(REPO), "worktree", "add", "--detach", str(tree), options.ref],
                              capture_output=True, text=True)
        if done.returncode:
            sys.exit(f"kart: can't check out {options.ref}: {done.stderr.strip()}")
        print(f"kart: building {options.ref} in {tree} (minutes the first time, ccache helps)", file=sys.stderr, flush=True)
        build(tree)
        out = {"scenario": options.scenario, "map": options.map, "runs_each": options.runs}
        for label, checkout in ((options.ref, tree), ("this", None)):
            print(f"kart: {options.runs} runs on {label}", file=sys.stderr, flush=True)
            out[label] = summarize(options.scenario, [one(options, build=checkout) for _ in range(options.runs)])
        print(json.dumps(out, indent=2))
    finally:
        subprocess.run(["git", "-C", str(REPO), "worktree", "remove", "--force", str(tree)], capture_output=True)
        shutil.rmtree(base, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(prog="tools/kart.py", description=__doc__.split("\n")[0],
                                     epilog="Guide: docs/agent-sdk.md")
    sub = parser.add_subparsers(dest="command", required=True, metavar="command")

    p = sub.add_parser("serve", help="run a server until Ctrl-C; cmd and state talk to it")
    server_options(p)
    p.add_argument("--port", type=int, help="a fixed port (a free one)")
    p.add_argument("--public", action="store_true", help="let other machines join (default: 127.0.0.1 only)")
    p.add_argument("--agents", type=int, default=0, help="agent karts to add")
    p.add_argument("--hold", action="store_true", help="don't start a race until 'kart_agent_ready all'")
    p.add_argument("--log", action="store_true", help="print the server's console output")
    p.set_defaults(run=cmd_serve)

    p = sub.add_parser("cmd", help="send console commands to the running server and print the answers")
    p.add_argument("command", nargs="+", help="each argument is one command line")
    p.add_argument("--port", type=int, help="which server, when several run")
    p.set_defaults(run=cmd_cmd)

    p = sub.add_parser("state", help="print the race on the running server")
    p.add_argument("--watch", action="store_true", help="keep printing")
    p.add_argument("--interval", type=float, default=0.5, help="seconds between prints with --watch (0.5)")
    p.add_argument("--full", action="store_true", help="item boxes and loose items too")
    p.add_argument("--json", action="store_true", help="the raw JSON line")
    p.add_argument("--port", type=int, help="which server, when several run")
    p.set_defaults(run=cmd_state)

    p = sub.add_parser("race", help="run one bot race and print the results as JSON")
    server_options(p, bots=8, laps=2)
    p.add_argument("--runs", type=int, default=1, help="races to run, each on a fresh server (1)")
    p.add_argument("--timeout", type=float, default=600, help="real seconds per race (600)")
    p.set_defaults(run=cmd_race)

    def drive_options(p):
        p.add_argument("--drive-laps", "-n", type=int, default=2, dest="drive_laps", help="laps to drive (2)")
        p.add_argument("--no-drift", action="store_true", help="never drift")
        p.add_argument("--items", action="store_true", help="pick up and use items (random: laps then differ run to run)")
        p.add_argument("--offset", type=float, default=0.0, help="drive this far right of the racing line, units")
        p.add_argument("--speed-scale", type=float, default=1.0, help="multiplies the line's speed hints")
        p.add_argument("--every", type=int, default=2, help="with --record: ticks between samples (2)")
        p.add_argument("--timeout", type=float, default=600, help="game seconds for drive, real seconds for race (600)")

    p = sub.add_parser("drive", help="drive laps with the autopilot and print the lap times as JSON")
    server_options(p)
    drive_options(p)
    p.add_argument("--runs", type=int, default=1, help="runs, each on a fresh server (1)")
    p.add_argument("--record", metavar="FILE", help="write the telemetry of the first run (JSON lines, for plot)")
    p.set_defaults(run=cmd_drive)

    p = sub.add_parser("shot", help="screenshot from the real client (needs Steam running)")
    p.add_argument("--map", default="kart_arena")
    p.add_argument("--bots", type=int, default=0)
    p.add_argument("--out", "-o", required=True, help="the PNG to write")
    p.add_argument("--cmd", action="append", default=[], metavar="COMMAND",
                   help="a console command to set the scene, in order; also wait:SECONDS and key:NAME[,SECONDS]. "
                        "The kart_agent_* commands work: the player is entity 1 unless bots joined first")
    p.add_argument("--wait", type=float, default=1.0, help="seconds after the map is up before the commands (1)")
    p.add_argument("--settle", type=float, default=1.0, help="seconds after the commands before the shot (1)")
    p.add_argument("--on-foot", action="store_true", help="kart_enabled 0 with a free camera, HUD hidden")
    p.add_argument("--window", action="store_true", help="a normal window instead of hidden in gamescope")
    p.add_argument("--timeout", type=float, default=180)
    p.set_defaults(run=cmd_shot)

    p = sub.add_parser("plot", help="draw speed over time and the driven line of recordings")
    p.add_argument("files", nargs="+", help="recordings (server.record(), drive --record); several are overlaid")
    p.add_argument("--out", "-o", required=True, help=".svg, or .png (needs rsvg-convert or ImageMagick)")
    p.add_argument("--kart", action="append", help="kart name to draw (the agents); repeatable")
    p.add_argument("--overview", metavar="IMAGE,X,Y,SCALE", help="a top-down picture of the map to draw under the line")
    p.add_argument("--title")
    p.set_defaults(run=cmd_plot)

    p = sub.add_parser("build", help="build the mod (what tools/check.sh --only build does)")
    p.add_argument("--build", metavar="DIR", help="another checkout to build")
    p.set_defaults(run=cmd_build)

    p = sub.add_parser("compare", help="build a git ref in a worktree and run the same scenario on it and on this checkout")
    p.add_argument("ref", help="branch, tag or commit to compare with, for example origin/master")
    p.add_argument("--scenario", choices=("race", "drive"), default="race",
                   help="race: a bot race (works with any ref). drive: autopilot laps (the ref needs the agent SDK)")
    server_options(p, bots=6, laps=2)
    drive_options(p)
    p.add_argument("--runs", type=int, default=3, help="runs on each side (3)")
    p.set_defaults(run=cmd_compare, build=None)

    options = parser.parse_args()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))  # so servers are stopped and cleaned up
    try:
        options.run(options)
    except KartError as error:
        sys.exit(f"kart: {error}")
    except KeyboardInterrupt:
        sys.exit(130)
    except BrokenPipeError:
        sys.exit(1)


if __name__ == "__main__":
    main()
