#!/usr/bin/env bash
# Takes real in-game screenshots of a map from given cameras: starts the client, moves a hidden
# player to each camera, writes PNGs, quits.
#
#   tools/mapedit/ingame_shot.sh kart_arena --camera -1500,-1700,200,10,45
#
# It starts the game, so run it by hand (or as an agent, for a map you are working on). Never call
# it from a build, a test or any other script. All options: --help. Guide: docs/map-editor.md.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
python="$here/../venv/bin/python"
[ -x "$python" ] || { echo "tools/venv is missing: run tools/setup_venv.sh first" >&2; exit 1; }
exec "$python" "$here/ingame_shot.py" "$@"
