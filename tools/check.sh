#!/usr/bin/env bash
# The check to run before opening a pull request. It builds the hl2mp client and server (release, in
# the Steam Runtime container through podman), then runs the asset checks, the tests in tools/test/ (test_*)
# and the scenario tests (tools/test/run_scenarios.sh: karts driven on a dedicated server, skipped with a
# note where none is installed). soak_race.sh also needs a dedicated server and is run by hand.
# Prints only errors and a one-line summary.
#
# Usage: tools/check.sh [--no-build] [--only build|assets|tests|scenarios]
set -uo pipefail
cd "$(dirname "$(readlink -f -- "$0")")/.." || exit 1

usage() { echo "Usage: tools/check.sh [--no-build] [--only build|assets|tests|scenarios]"; }

build=1 only=
while [ $# -gt 0 ]; do
  case $1 in
    --no-build) build=0 ;;
    --only)
      only=${2:-}
      case $only in build|assets|tests|scenarios) shift ;; *) usage >&2; exit 2 ;; esac ;;
    -h|--help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
  esac
  shift
done
if [ "$only" = build ] && [ $build = 0 ]; then
  echo "--only build and --no-build leave nothing to run" >&2
  exit 2
fi
wanted() { [ -z "$only" ] || [ "$only" = "$1" ]; }

logs=$(mktemp -d "${TMPDIR:-/tmp}/check.XXXXXX") || exit 1
failed=0 summary=()

# run <name> <command...>: silent on success; on failure prints the error lines, or the end of the log.
run() {
  local name=$1 log start=$SECONDS
  log=$logs/${name//\//_}.log
  shift
  if "$@" > "$log" 2>&1 < /dev/null; then
    summary+=("$name ok ($((SECONDS - start))s)")
  else
    echo "--- $name failed (full log: $log)"
    # Compiler command lines are thousands of characters long, hence the cut.
    { grep -E -A3 '(^|[ :])([Ee]rror|ERROR)[: ]|undefined reference|^FAILED:|^FAIL\b|^Traceback' "$log" |
      head -n 60 | grep . || tail -n 30 "$log"; } | cut -c1-300
    summary+=("$name FAILED")
    failed=1
  fi
}

# The same vpc + ninja steps as src/buildallprojects, restricted to what the hl2mp client and server
# need. sdk_container isn't used: it asks podman for a terminal, which scripts and agents don't have.
build_game() {
  command -v podman > /dev/null || { echo "error: podman is not installed"; return 1; }
  local ccache_dir=${CCACHE_DIR:-$HOME/.ccache}
  mkdir -p "$ccache_dir" || return 1
  podman run --rm --userns=keep-id \
    --mount "type=bind,\"source=$PWD\",target=/my_mod" \
    --mount "type=bind,\"source=$ccache_dir\",target=/ccache" \
    --workdir /my_mod/src \
    registry.gitlab.steamos.cloud/steamrt/sniper/sdk:latest \
    bash -c '
      set -euo pipefail
      if command -v ccache > /dev/null; then
        export PATH="/usr/lib/ccache:$PATH" CCACHE_DIR=/ccache CCACHE_BASEDIR=/my_mod
        # The game projects use precompiled headers; ccache skips them without this.
        export CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime
      fi
      export VPC_NINJA_BUILD_MODE=release
      devtools/bin/vpc /hl2mp /linux64 /ninja /define:SOURCESDK +game /nosrcctl /mksln _vpc_/check_hl2mp
      ninja -C _vpc_/check_hl2mp_release -j"$(nproc)"
      ls -l ../game/mod_hl2mp/bin/linux64/client.so ../game/mod_hl2mp/bin/linux64/server.so
    '
}

# img2vtf.py needs Pillow, which a fresh checkout doesn't have yet.
test_assets() {
  [ -x tools/venv/bin/python ] || tools/setup_venv.sh || return 1
  tools/test_assets.sh
}

if [ $build = 1 ] && wanted build; then
  run build build_game
fi

if wanted assets; then
  [ -f tools/test_assets.sh ] && run test_assets test_assets
  [ -f tools/check_assets.sh ] && run check_assets bash tools/check_assets.sh
  [ -f tools/release/credits_audit.py ] && run credits_audit python3 tools/release/credits_audit.py
fi

if wanted tests; then
  found=0
  for t in tools/test/test_*.sh tools/test/test_*.py; do
    [ -f "$t" ] || continue
    found=1
    case $t in
      *.sh) run "$t" bash "$t" ;;
      *) py=tools/venv/bin/python; [ -x $py ] || py=python3; run "$t" "$py" "$t" ;;
    esac
  done
  [ $found = 1 ] || summary+=("no tests in tools/test/")
fi

# Optional: needs the dedicated server (game/run_server.sh --install); exit status 3 is "nothing to run on".
if wanted scenarios; then
  note=$(tools/test/run_scenarios.sh 2>&1 < /dev/null); status=$?
  case $status in
    0|3) summary+=("${note##*$'\n'}") ;;
    *) echo "--- scenarios failed"; echo "$note" | cut -c1-300; summary+=("scenarios FAILED"); failed=1 ;;
  esac
fi

[ $failed = 1 ] || rm -rf "$logs"
result=PASS; [ $failed = 0 ] || result=FAIL
line=$(printf '%s, ' "${summary[@]}")
echo "check: $result at $(git rev-parse --short HEAD 2> /dev/null || echo '?'): ${line%, }"
exit $failed
