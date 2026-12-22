#!/usr/bin/env bash
# Runs the scenario tests in tools/test/scenarios/ (docs/agent-sdk.md, "Scenario tests"): each starts its
# own dedicated server on the flat test map with -kartagent, puts an agent kart into one situation, steps
# the game and checks what the kart did against the shipped tuning. They run side by side, a minute or so.
# Prints only the tests that failed and a one-line summary.
#
# Usage: tools/test/run_scenarios.sh [-v] [-j JOBS] [NAME...]
#   -v        print every test's line, not only the failures
#   -j JOBS   tests run at once (default: 6)
#   NAME      only these tests (file names without .py)
# KART_SCENARIO_SET="convar=value,..." sets console variables on every test server, to see tests fail:
#   KART_SCENARIO_SET=kart_max_speed=500 tools/test/run_scenarios.sh
#
# Exit status: 0 all passed, 1 a test failed, 2 bad usage, 3 skipped: no build or no dedicated server
# (game/run_server.sh --install).
set -uo pipefail
cd "$(dirname "$(readlink -f -- "$0")")/../.." || exit 1

verbose=0 jobs=6
while getopts "vj:h" opt; do
  case $opt in
    v) verbose=1 ;;
    j) jobs=$OPTARG ;;
    h) sed -n '2,15p' "$0" | sed 's/^# \?//'; exit 0 ;;
    *) echo "Usage: tools/test/run_scenarios.sh [-v] [-j JOBS] [NAME...]" >&2; exit 2 ;;
  esac
done
shift $((OPTIND - 1))
case $jobs in ''|*[!0-9]*|0) echo "-j needs a number above 0" >&2; exit 2 ;; esac

dir=tools/test/scenarios
tests=()
if [ $# -gt 0 ]; then
  for name in "$@"; do
    [ -f "$dir/${name%.py}.py" ] || { echo "no scenario test $dir/${name%.py}.py" >&2; exit 2; }
    tests+=("${name%.py}")
  done
else
  for f in "$dir"/[!_]*.py; do tests+=("$(basename "$f" .py)"); done
fi

# Without a build or a dedicated server there is nothing to run them on: say so and skip.
if ! why=$(PYTHONPATH=tools python3 -c '
import sys
from kartsdk import server
try:
    if not (server.game_dir() / "mod_hl2mp/bin/linux64/server.so").is_file():
        raise server.BuildMissing("the mod is not built (tools/check.sh --only build)")
    server.find_srcds()
except Exception as error:
    print(error); sys.exit(1)' 2>&1); then
  echo "scenarios: SKIPPED: ${why%%$'\n'*}"
  exit 3
fi

out=$(mktemp -d "${TMPDIR:-/tmp}/scenarios.XXXXXX") || exit 1
trap 'rm -rf "$out"' EXIT
start=$SECONDS
printf '%s\n' "${tests[@]}" | xargs -P "$jobs" -I{} sh -c 'python3 "$1/$2.py" > "$3/$2.out" 2>&1; echo $? > "$3/$2.status"' sh "$dir" {} "$out"

failed=0
for name in "${tests[@]}"; do
  status=$(cat "$out/$name.status" 2> /dev/null || echo 99)
  if [ "$status" != 0 ]; then
    failed=$((failed + 1))
    # A test that died prints a traceback, not a FAIL line: show its end.
    grep -q "^FAIL " "$out/$name.out" 2> /dev/null && grep "^FAIL " "$out/$name.out" | cut -c1-400 ||
      { echo "FAIL $name: exit status $status"; tail -n 12 "$out/$name.out" 2> /dev/null | cut -c1-300; }
  elif [ $verbose = 1 ]; then
    grep "^PASS " "$out/$name.out" | cut -c1-400
  fi
done
result=PASS; [ $failed = 0 ] || result=FAIL
echo "scenarios: $result: $((${#tests[@]} - failed)) of ${#tests[@]} passed in $((SECONDS - start))s"
[ $failed = 0 ]
