"""Bot race soak test: runs a short series of bot races on the dedicated server and checks its log.
Agents can't play the game, so this is what shows that the race flow still works. Run it by hand
before a gameplay pull request; tools/check.sh doesn't, as it needs the dedicated server (Steam app
244310, tools/setup_dedicated_server.sh) and a build of the mod.

Usage: tools/test/soak_race.sh [options] [map]        (map: kart_arena)
  --races N          races to run (2)
  --laps N           laps per race (2)
  --bots N           bots (8)
  --difficulty N     kart_bot_difficulty: 0 easy, 1 normal, 2 hard (1)
  --timescale N      host_timescale (4): the races run this many times faster
  --time-limit S     real seconds until the run is stopped and fails (280)
  --lap-min S, --lap-max S   sane lap times, in game seconds (20, 60)
  --max-respawns N   respawns allowed per bot and race (5)
  --log FILE         only check this log of an earlier run (give it the same options)

Exit status: 0 passed, 1 a check failed, 2 the test couldn't run.
"""
import os
import re
import shutil
import sys
import tempfile
import time

from .errors import KartError
from .race import RESULTS, parse_log
from .server import KartServer

# Lines that fail the run wherever they are.
BAD = re.compile(r'Host_Error|Host_EndGame|Sys_Error|SCRIPT ERROR|AN ERROR HAS OCCURR?ED|Assert(ion)?\b.*fail|'
                 r'\bAssert\s*\(|Segmentation fault|core dumped|map load failed', re.I)
NUMBERS = {"--races": "races", "--laps": "laps", "--bots": "bots", "--difficulty": "difficulty",
           "--timescale": "timescale", "--time-limit": "limit", "--lap-min": "lap_min", "--lap-max": "lap_max",
           "--max-respawns": "max_respawns"}


def die(message):
    print(f"soak_race: {message}", file=sys.stderr)
    sys.exit(2)


def check(text, note, races_wanted, laps, bots, lap_min, lap_max, max_respawns):
    """Prints the races of a log and what is wrong with them. Returns the exit status."""
    races = parse_log(text)
    bad = [line.strip() for line in text.splitlines() if BAD.search(line)]
    problems = []
    if note:
        problems.append(note)
    done = sum(r['done'] for r in races)
    if done < races_wanted and not note:
        problems.append(f'{done} of {races_wanted} races done')

    for number, race in enumerate(races, 1):
        # The server may have started one more before it was stopped.
        if number > races_wanted:
            break
        karts = race['karts']
        where = f'race {number}'
        print(f"\nRace {number}{'' if race['done'] else ' (not over)'}")
        print(f"{'bot':<20} {'pos':>4} {'total':>8} {'best lap':>9} {'respawns':>9}")
        for name, k in sorted(karts.items(), key=lambda i: i[1]['end'][1] if i[1]['end'] else 99):
            kind, pos, total, best = k['end'] or ('-', '-', 0, 0)
            reasons = ', '.join(f"{k['respawns'].count(r)} {r}" for r in sorted(set(k['respawns'])))
            print(f"{name:<20} {pos:>4} {f'{total:.2f}' if kind == 'finish' else kind.upper():>8} "
                  f"{f'{best:.2f}' if best else '-':>9} {len(k['respawns']):>9}{f'  ({reasons})' if reasons else ''}")

            if kind != 'finish':
                problems.append(f"{where}: {name} did not finish ({len(k['laps'])} of {laps} laps)")
            elif len(k['laps']) != laps:
                problems.append(f"{where}: {name} finished with {len(k['laps'])} laps instead of {laps}")
            for lap, seconds in enumerate(k['laps'], 1):
                if not lap_min <= seconds <= lap_max:
                    problems.append(f'{where}: {name} lap {lap} took {seconds:.2f}s, not {lap_min}-{lap_max}s')
            if len(k['respawns']) > max_respawns:
                problems.append(f"{where}: {name} respawned {len(k['respawns'])} times, more than {max_respawns}")
        if race['laps'] != laps:
            problems.append(f"{where}: ran over {race['laps']} laps instead of {laps}")
        if race['grid'] != bots:
            problems.append(f"{where}: started with {race['grid']} karts instead of {bots}")
        if len(karts) < bots:
            problems.append(f'{where}: {bots - len(karts)} of {bots} bots completed no lap and never finished')
        positions = sorted(k['end'][1] for k in karts.values() if k['end'])
        if race['done'] and positions != list(range(1, len(positions) + 1)):
            problems.append(f'{where}: finish positions are {positions}')

    for line in dict.fromkeys(bad):
        problems.append(f'log: {line[:200]}')

    print()
    for problem in problems:
        print(f'  {problem}')
    print(f"soak_race: {'FAIL' if problems else 'PASS'}, {done} of {races_wanted} races"
          + (f', {len(problems)} problem(s)' if problems else ''))
    return 1 if problems else 0


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    o = dict(races=2, laps=2, bots=8, difficulty=1, timescale=4, limit=280, lap_min=20, lap_max=60, max_respawns=5)
    map_name, log = "kart_arena", None
    while argv:
        arg = argv.pop(0)
        if arg in ("-h", "--help"):
            print(__doc__.strip())
            return 0
        if arg in NUMBERS:
            if not argv or not re.fullmatch(r"[0-9]+", argv[0]):
                die(f"{arg} needs a whole number")
            o[NUMBERS[arg]] = int(argv.pop(0))
        elif arg == "--log":
            log = argv.pop(0) if argv else ""
            if not os.path.isfile(log):
                die(f"--log: no such file: {log}")
        elif arg.startswith("-"):
            die(f"unknown option {arg} (see --help)")
        else:
            map_name = arg
    if min(o["races"], o["laps"], o["bots"], o["timescale"]) < 1:
        die("--races, --laps, --bots and --timescale must be at least 1")

    note = ""
    if log is None:
        # A plain server, as people run it: no -kartagent, the races start by themselves.
        server = KartServer(map=map_name, bots=o["bots"], bot_difficulty=o["difficulty"], laps=o["laps"],
                            timescale=o["timescale"], agent=False, maxplayers=o["bots"] + 1,
                            convars={"con_timestamp": 1, "kart_waiting_time": 2, "kart_results_time": 4,
                                     "kart_finish_timeout": 60})
        start = time.monotonic()
        try:
            with server:
                print(f"soak_race: {o['races']} races of {o['laps']} laps with {o['bots']} bots on {map_name} "
                      f"(port {server.port}, {o['timescale']}x speed)", flush=True)
                while True:
                    done = server.log.count(RESULTS)
                    if done >= o["races"]:
                        time.sleep(1)  # the results follow that line
                        break
                    if server._proc.poll() is not None:
                        note = f"the server exited by itself after {done} of {o['races']} races"
                        break
                    if time.monotonic() - start >= o["limit"]:
                        note = f"time limit: {done} of {o['races']} races done after {o['limit']}s"
                        break
                    time.sleep(0.5)
                handle, log = tempfile.mkstemp(prefix="soak_race.", suffix=".log")
                os.close(handle)
                time.sleep(0.1)
                shutil.copyfile(server.log_path, log)
        except KartError as error:
            die(str(error))
        print(f"soak_race: ran {int(time.monotonic() - start)}s, log: {log}")

    with open(log, errors="replace") as f:
        text = f.read().replace("\r\n", "\n")
    return check(text, note, o["races"], o["laps"], o["bots"], o["lap_min"], o["lap_max"], o["max_respawns"])


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
