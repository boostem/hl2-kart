#!/usr/bin/env bash
# Runs HL2 Kart as a headless dedicated server.
#
#   game/run_server.sh [extra srcds arguments]
#
# Needs a Source SDK Base 2013 Dedicated Server install (Steam app 244310):
#   tools/setup_dedicated_server.sh
# The script looks for it in $SRCDS_DIR, then where that script puts it
# ($HL2KART_HOME/srcds, default ~/.local/share/hl2kart), then in the Steam libraries. The
# Source SDK Base 2013 Multiplayer install has srcds_linux64 too, but not the
# server libraries (bin/linux64/dedicated_srv.so) it loads, so it won't do.
#
# Environment overrides: SRCDS_DIR, KART_MAP (kart_arena), KART_MAXPLAYERS (12),
# KART_PORT (27015). Settings live in mod_hl2mp/cfg/server.cfg.
#
# The dedicated server can't run mod_hl2mp as it is, so it runs from a generated
# copy in $HL2KART_HOME/run/<port> that links back to the repository (see below).
# The server's logs, bans and caches are written there. (If that path has capital
# letters, $XDG_RUNTIME_DIR/hl2kart is used, which is emptied at logout.)

set -euo pipefail

GAME_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
MOD_DIR="$GAME_ROOT/mod_hl2mp"
MAP=${KART_MAP:-kart_arena}
MAXPLAYERS=${KART_MAXPLAYERS:-12}
PORT=${KART_PORT:-27015}
KART_HOME=${HL2KART_HOME:-$HOME/.local/share/hl2kart}

is_srcds_dir() {
	[[ -x "$1/srcds_linux64" && -f "$1/bin/linux64/dedicated_srv.so" ]]
}

# Steam library roots: the default ones, steamcmd's, and every library listed
# in libraryfolders.vdf.
steam_libraries() {
	local root vdf
	for root in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.steam/steamcmd" "$HOME/Steam"; do
		[[ -d "$root/steamapps" ]] || continue
		echo "$root"
		vdf="$root/steamapps/libraryfolders.vdf"
		if [[ -f "$vdf" ]]; then
			sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$vdf"
		fi
	done
}

find_srcds() {
	local lib name
	if is_srcds_dir "$KART_HOME/srcds"; then
		echo "$KART_HOME/srcds"
		return 0
	fi
	while read -r lib; do
		for name in "Source SDK Base 2013 Dedicated Server" "Source SDK Base 2013 Multiplayer"; do
			if is_srcds_dir "$lib/steamapps/common/$name"; then
				echo "$lib/steamapps/common/$name"
				return 0
			fi
		done
	done < <(steam_libraries)
	return 1
}

if [[ -n "${SRCDS_DIR:-}" ]]; then
	if ! is_srcds_dir "$SRCDS_DIR"; then
		echo "SRCDS_DIR=$SRCDS_DIR has no srcds_linux64 and bin/linux64/dedicated_srv.so." >&2
		exit 1
	fi
elif ! SRCDS_DIR=$(find_srcds); then
	echo "No Source SDK Base 2013 Dedicated Server found. Install it (app 244310) with" >&2
	echo "  tools/setup_dedicated_server.sh" >&2
	echo "or point SRCDS_DIR at it." >&2
	exit 1
fi

if [[ ! -f "$MOD_DIR/bin/linux64/server.so" ]]; then
	echo "$MOD_DIR/bin/linux64/server.so is missing: build the mod first (cd src && ./buildallprojects)." >&2
	exit 1
fi

SRCDS_DIR=$(cd "$SRCDS_DIR" && pwd)
mkdir -p "$KART_HOME/run/$PORT"
RUN_DIR=$(cd "$KART_HOME/run/$PORT" && pwd)
# The engine can't load maps from a -game path with capital letters in it
# ("map load failed: ... not found or invalid"), e.g. under /home/John.
if [[ "$RUN_DIR" == *[[:upper:]]* ]]; then
	RUN_DIR=${XDG_RUNTIME_DIR:-}/hl2kart/run/$PORT
	if [[ -z "${XDG_RUNTIME_DIR:-}" || "$RUN_DIR" == *[[:upper:]]* ]]; then
		echo "$KART_HOME has capital letters, which the engine can't load maps from." >&2
		echo "Set HL2KART_HOME to a directory with an all lowercase path." >&2
		exit 1
	fi
	mkdir -p "$RUN_DIR"
fi
RUN_MOD="$RUN_DIR/mod_hl2mp" # gameinfo.txt's search paths expect this name

# Rebuilt on every start: drop the old links, keep what the server wrote.
mkdir -p "$RUN_DIR/lib" "$RUN_MOD/bin/linux64" "$RUN_MOD/cfg" "$RUN_MOD/maps"
find "$RUN_DIR" -type l -delete

# Content: whole directories, except cfg and maps, which the server writes into
# (so their files are linked one by one).
for path in "$MOD_DIR"/*/; do
	name=$(basename "$path")
	case $name in
		bin | cfg | maps | download | downloadlists | logs | save | screenshots) ;;
		*) ln -sfn "${path%/}" "$RUN_MOD/$name" ;;
	esac
done
for path in "$MOD_DIR"/cfg/* "$MOD_DIR"/maps/*; do
	case ${path##*/} in
		config.cfg | server_blacklist.txt | banned_*.cfg) continue ;;
	esac
	[[ -f "$path" ]] && ln -sfn "$path" "$RUN_MOD/${path#"$MOD_DIR"/}"
done
for name in motd.txt steam.inf; do
	ln -sfn "$MOD_DIR/$name" "$RUN_MOD/$name"
done

# gameinfo.txt mounts the game's content from Source SDK Base 2013 Multiplayer
# (|appid_243750|), which a dedicated server can't look up ("No SteamApps
# connection"). It ships that content itself, next to srcds.
sed 's/|appid_243750|/|all_source_engine_paths|/g' "$MOD_DIR/gameinfo.txt" > "$RUN_MOD/gameinfo.txt"

# The server's libraries are named *_srv.so: it loads server_srv.so, and the
# mod's server.so links to and loads them without the suffix.
ln -sfn "$MOD_DIR/bin/linux64/server.so" "$RUN_MOD/bin/linux64/server_srv.so"
for path in "$SRCDS_DIR"/bin/linux64/*_srv.so; do
	name=${path##*/}
	ln -sfn "$path" "$RUN_DIR/lib/${name%_srv.so}.so"
done

# Without a Steam client, use steamcmd's steamclient.so to log on to Steam.
if [[ ! -f "$HOME/.steam/sdk64/steamclient.so" ]]; then
	if [[ -f "$KART_HOME/steamcmd/linux64/steamclient.so" ]]; then
		ln -sfn "$(cd "$KART_HOME/steamcmd/linux64" && pwd)/steamclient.so" "$RUN_DIR/lib/steamclient.so"
	else
		echo "Warning: no steamclient.so (~/.steam/sdk64 or $KART_HOME/steamcmd/linux64);" >&2
		echo "         the server can't log on to Steam without it." >&2
	fi
fi

echo "Dedicated server: $SRCDS_DIR"
echo "Mod: $MOD_DIR"
echo "Server files (logs, bans): $RUN_MOD"

cd "$SRCDS_DIR"
export LD_LIBRARY_PATH="$RUN_DIR/lib:$SRCDS_DIR/bin/linux64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec ./srcds_linux64 -game "$RUN_MOD" -console -port "$PORT" +maxplayers "$MAXPLAYERS" +map "$MAP" "$@"
