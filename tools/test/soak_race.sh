#!/usr/bin/env bash
# Bot race soak test: runs a short series of bot races on the dedicated server and checks its log.
# Agents can't play the game, so this is what shows that the race flow still works. Run it by hand
# before a gameplay pull request; tools/check.sh doesn't, as it needs the dedicated server (Steam app
# 244310, tools/setup_dedicated_server.sh) and a build of the mod.
#
# Usage: tools/test/soak_race.sh [options] [map]        (map: kart_arena)
#   --races N          races to run (2)
#   --laps N           laps per race (2)
#   --bots N           bots (8)
#   --difficulty N     kart_bot_difficulty: 0 easy, 1 normal, 2 hard (1)
#   --timescale N      host_timescale (4): the races run this many times faster
#   --time-limit S     real seconds until the run is stopped and fails (280)
#   --lap-min S, --lap-max S   sane lap times, in game seconds (20, 60)
#   --max-respawns N   respawns allowed per bot and race (5)
#   --log FILE         only check this log of an earlier run (give it the same options)
#
# Exit status: 0 passed, 1 a check failed, 2 the test couldn't run.
set -uo pipefail

REPO=$(cd "$(dirname "$(readlink -f -- "${BASH_SOURCE[0]}")")/../.." && pwd)
die() { echo "soak_race: $*" >&2; exit 2; }
usage() { sed -n '2,/^[^#]/s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"; }

races=2 laps=2 bots=8 difficulty=1 timescale=4 limit=280 lap_min=20 lap_max=60 max_respawns=5
map=kart_arena log=
while [ $# -gt 0 ]; do
  case $1 in
    -h|--help) usage; exit 0 ;;
    --races|--laps|--bots|--difficulty|--timescale|--time-limit|--lap-min|--lap-max|--max-respawns)
      [[ ${2:-} =~ ^[0-9]+$ ]] || die "$1 needs a whole number"
      case $1 in
        --races) races=$2 ;; --laps) laps=$2 ;; --bots) bots=$2 ;; --difficulty) difficulty=$2 ;;
        --timescale) timescale=$2 ;; --time-limit) limit=$2 ;; --lap-min) lap_min=$2 ;;
        --lap-max) lap_max=$2 ;; --max-respawns) max_respawns=$2 ;;
      esac
      shift ;;
    --log) log=${2:-}; [ -f "$log" ] || die "--log: no such file: $log"; shift ;;
    -*) die "unknown option $1 (see --help)" ;;
    *) map=$1 ;;
  esac
  shift
done
[ "$races" -ge 1 ] && [ "$laps" -ge 1 ] && [ "$bots" -ge 1 ] && [ "$timescale" -ge 1 ] ||
  die "--races, --laps, --bots and --timescale must be at least 1"
command -v python3 > /dev/null || die "python3 is not installed"

note=
if [ -z "$log" ]; then
  [ -f "$REPO/game/mod_hl2mp/maps/$map.bsp" ] || die "no map game/mod_hl2mp/maps/$map.bsp"
  command -v script > /dev/null || die "script (util-linux) is not installed"

  # A port of its own, held with a lock, so soak tests of several checkouts can run side by side.
  locks=${HL2KART_HOME:-$HOME/.local/share/hl2kart}/run
  mkdir -p "$locks" || die "can't create $locks"
  port=
  for p in $(seq 27100 27119); do
    exec 9> "$locks/soak-$p.lock"
    flock -n 9 && { port=$p; break; }
  done
  [ -n "$port" ] || die "ports 27100-27119 are all taken by other soak tests"

  log=$(mktemp "${TMPDIR:-/tmp}/soak_race.XXXXXX.log") || exit 2
  # The engine runs servercfgfile on every map start, after these arguments. server.cfg would override
  # the settings below; kart_tuning.cfg, which it execs, has the movement values and none of them.
  server=(env "KART_MAP=$map" "KART_PORT=$port" "KART_MAXPLAYERS=$((bots + 1))"
    "$REPO/game/run_server.sh" -insecure +sv_lan 1 +con_timestamp 1 +servercfgfile kart_tuning.cfg
    +kart_log_race 1 +kart_laps "$laps" +kart_races_per_map 1000 +mp_timelimit 0
    +kart_bot_difficulty "$difficulty" +kart_bot_quota "$bots" +kart_min_players "$bots"
    +kart_waiting_time 2 +kart_results_time 4 +kart_finish_timeout 60
    +sv_cheats 1 +host_timescale "$timescale")

  echo "soak_race: $races races of $laps laps with $bots bots on $map (port $port, ${timescale}x speed)"
  start=$SECONDS
  # Without a terminal the server buffers its output, so script gives it one. In its own session, to
  # stop the whole group.
  setsid script -qfec "$(printf '%q ' "${server[@]}")" "$log" > /dev/null 2>&1 < /dev/null 9>&- &
  pid=$!
  stop() {
    kill -TERM -- "-$pid" 2> /dev/null
    pkill -KILL -f -- "srcds_linux64 .*-port $port " 2> /dev/null
    wait "$pid" 2> /dev/null
  }
  trap stop EXIT
  trap 'exit 130' INT TERM

  while :; do
    done_races=$(grep -c '\[kart\] Race results:' "$log")
    [ "$done_races" -ge "$races" ] && { sleep 1; break; }  # the results follow that line
    if ! kill -0 "$pid" 2> /dev/null; then
      note="the server exited by itself after $done_races of $races races"
      break
    fi
    if [ $((SECONDS - start)) -ge "$limit" ]; then
      note="time limit: $done_races of $races races done after ${limit}s"
      break
    fi
    sleep 0.5
  done
  stop
  trap - EXIT
  echo "soak_race: ran $((SECONDS - start))s, log: $log"
fi

python3 -I - "$log" "$note" "$races" "$laps" "$bots" "$lap_min" "$lap_max" "$max_respawns" << 'PY'
import re
import sys

path, note = sys.argv[1:3]
races_wanted, laps, bots, lap_min, lap_max, max_respawns = map(int, sys.argv[3:])

# Lines that fail the run wherever they are.
BAD = re.compile(r'Host_Error|Host_EndGame|Sys_Error|SCRIPT ERROR|AN ERROR HAS OCCURR?ED|Assert(ion)?\b.*fail|'
                 r'\bAssert\s*\(|Segmentation fault|core dumped|map load failed', re.I)
EVENT = re.compile(r'\[kart_log\] (\w+) (.*)')
NAMED = re.compile(r'"(.*)" (.*)')

races, bad, problems = [], [], []


def kart(name):
    return races[-1]['karts'].setdefault(name, {'laps': [], 'respawns': [], 'end': None})


with open(path, errors='replace') as f:
    for line in f:
        line = line.strip()
        if BAD.search(line):
            bad.append(line)
        if '[kart] Race results:' in line and races:
            races[-1]['done'] = True
        m = EVENT.search(line)
        if not m:
            continue
        kind, rest = m.groups()
        if kind == 'start':
            races.append({'karts': {}, 'grid': int(rest.split()[2]), 'laps': int(rest.split()[0]), 'done': False})
            continue
        # Karts drive freely before a race: only what happens in one counts.
        if not races or races[-1]['done']:
            continue
        name, rest = NAMED.match(rest).groups()
        values = rest.split()
        if kind == 'lap':
            kart(name)['laps'].append(float(values[1]))
        elif kind == 'respawn':
            kart(name)['respawns'].append(values[0])
        elif kind in ('finish', 'dnf'):
            kart(name)['end'] = (kind, int(values[0]), float(values[1]), float(values[2]))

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
sys.exit(1 if problems else 0)
PY
