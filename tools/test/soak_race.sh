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
#
# The test itself is tools/kartsdk/soak.py, on the same harness as everything else that runs the
# dedicated server (docs/agent-sdk.md).
set -uo pipefail
tools=$(cd "$(dirname "$(readlink -f -- "${BASH_SOURCE[0]}")")/.." && pwd)
command -v python3 > /dev/null || { echo "soak_race: python3 is not installed" >&2; exit 2; }
PYTHONPATH="$tools${PYTHONPATH:+:$PYTHONPATH}" exec python3 -m kartsdk.soak "$@"
