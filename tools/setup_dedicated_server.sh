#!/usr/bin/env bash
# Installs, or updates in place, steamcmd and the Source SDK Base 2013
# Dedicated Server (Steam app 244310, a few GB) for game/run_server.sh.
# No sudo, no system packages, anonymous Steam login, safe to re-run.
#
#   tools/setup_dedicated_server.sh
#
# Everything goes under $HL2KART_HOME (default ~/.local/share/hl2kart):
#   steamcmd/  Valve's steamcmd
#   srcds/     the dedicated server
#   home/      steamcmd's HOME, so it leaves your own ~/.steam alone

set -euo pipefail

BASE=${HL2KART_HOME:-$HOME/.local/share/hl2kart}
mkdir -p "$BASE/steamcmd" "$BASE/home"
BASE=$(cd "$BASE" && pwd)
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
if [[ "$BASE/" == "$REPO/"* ]]; then
	echo "HL2KART_HOME=$BASE is inside the repository; Valve's files must stay out of it." >&2
	exit 1
fi

STEAMCMD_DIR="$BASE/steamcmd"
SRCDS_DIR="$BASE/srcds"
URL=https://steamcdn-a.akamaihd.net/client/installer/steamcmd_linux.tar.gz

# steamcmd updates itself, so it is only downloaded once.
if [[ ! -x "$STEAMCMD_DIR/steamcmd.sh" || ! -x "$STEAMCMD_DIR/linux32/steamcmd" ]]; then
	echo "Downloading steamcmd into $STEAMCMD_DIR"
	archive="$STEAMCMD_DIR/steamcmd_linux.tar.gz"
	curl -fL --retry 3 -o "$archive" "$URL"
	tar -xzf "$archive" -C "$STEAMCMD_DIR"
	rm "$archive"
fi

# steamcmd is a 32-bit program.
if [[ ! -e /lib/ld-linux.so.2 ]]; then
	echo "steamcmd needs the 32-bit glibc and libstdc++ (Arch and CachyOS: pacman -S lib32-glibc lib32-gcc-libs)." >&2
	exit 1
fi

# A fresh steamcmd often fails its first app_update ("Missing configuration"), so try again.
ok=
for attempt in 1 2 3; do
	if HOME="$BASE/home" "$STEAMCMD_DIR/steamcmd.sh" \
		+force_install_dir "$SRCDS_DIR" +login anonymous +app_update 244310 validate +quit; then
		ok=1
		break
	fi
	echo "steamcmd failed (attempt $attempt of 3)." >&2
done

if [[ -z "$ok" || ! -x "$SRCDS_DIR/srcds_linux64" || ! -f "$SRCDS_DIR/bin/linux64/dedicated_srv.so" ]]; then
	echo "The dedicated server install in $SRCDS_DIR is incomplete; run this script again." >&2
	exit 1
fi

echo
echo "Dedicated server ready. game/run_server.sh finds it by itself in the default location; otherwise:"
echo "  export SRCDS_DIR=$(printf '%q' "$SRCDS_DIR")"
