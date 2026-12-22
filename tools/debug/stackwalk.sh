#!/usr/bin/env bash
# Prints what a crash dump (.dmp) says: which process it came from, when, the
# stack with function names and lines, and the end of the console log.
#
#   tools/debug/stackwalk.sh [--all-threads] <dump.dmp>
#
# Names and lines need the client.so and server.so the game crashed with, and the
# .dbg files the build puts beside them: the script compares build IDs and says so when the local build is another one.
# "When the game crashes" in docs/contributing.md has the rest.
#
# Uses minidump_stackwalk, minidump_dump and dump_syms from Google Breakpad.
# When they aren't in PATH, the first run builds them into tools/debug/breakpad
# (gitignored; needs git, make and g++). Symbols are cached in
# tools/debug/symbols (gitignored too).
#
# Environment overrides: MOD_DIR (game/mod_hl2mp), LOG_LINES (40).

set -euo pipefail

BREAKPAD_COMMIT=676e50e8a63a224e94df938c5c6823798ff41a49
LSS_COMMIT=01f58c4b1e77c60273e42d13237fae00734b24f6

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
MOD_DIR=${MOD_DIR:-$(cd "$HERE/../.." && pwd)/game/mod_hl2mp}
LOG_LINES=${LOG_LINES:-40}
SYMBOLS="$HERE/symbols"

usage() {
	echo "Usage: $0 [--all-threads] <dump.dmp>" >&2
	exit 1
}

ALL_THREADS=0
DUMP=
for arg in "$@"; do
	case "$arg" in
		--all-threads) ALL_THREADS=1 ;;
		-*) usage ;;
		*) [[ -z "$DUMP" ]] || usage; DUMP=$arg ;;
	esac
done
[[ -n "$DUMP" ]] || usage
if [[ ! -r "$DUMP" || "$(head -c 4 -- "$DUMP")" != MDMP ]]; then
	echo "$DUMP is not a readable minidump." >&2
	exit 1
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# --- Breakpad -------------------------------------------------------------

fetch_commit() {	# url commit directory
	git init -q "$3"
	git -C "$3" fetch -q --depth 1 "$1" "$2"
	git -C "$3" checkout -q FETCH_HEAD
}

build_breakpad() {
	local dir="$HERE/breakpad" log="$HERE/breakpad/build.log"
	echo "Building Breakpad's tools into $dir (first run only)..." >&2
	rm -rf "$dir"
	mkdir -p "$dir/build"
	fetch_commit https://chromium.googlesource.com/breakpad/breakpad "$BREAKPAD_COMMIT" "$dir/src"
	fetch_commit https://chromium.googlesource.com/linux-syscall-support "$LSS_COMMIT" "$dir/src/src/third_party/lss"
	# -fno-devirtualize: GCC's speculative devirtualisation breaks the link.
	if ! ( cd "$dir/build" && ../src/configure CXXFLAGS='-O2 -w -fno-devirtualize' &&
		make -j"$(nproc)" src/processor/minidump_stackwalk src/processor/minidump_dump \
			src/tools/linux/dump_syms/dump_syms ) > "$log" 2>&1; then
		tail -n 30 "$log" >&2
		echo "Building Breakpad failed, see $log." >&2
		exit 1
	fi
	mkdir -p "$dir/bin"
	cp "$dir"/build/src/processor/minidump_{stackwalk,dump} "$dir/build/src/tools/linux/dump_syms/dump_syms" "$dir/bin/"
}

if [[ $(command -v minidump_stackwalk minidump_dump dump_syms | wc -l) -ne 3 ]]; then
	[[ -x "$HERE/breakpad/bin/dump_syms" ]] || build_breakpad
	PATH="$HERE/breakpad/bin:$PATH"
fi

# --- Which process, and when ----------------------------------------------

# Machine-readable: Module|file|version|debug file|debug id|start|end|main
minidump_stackwalk -m "$DUMP" > "$WORK/raw" 2> /dev/null || true
if ! grep -q '^Module|' "$WORK/raw"; then
	echo "Breakpad can't read $DUMP (truncated?)." >&2
	exit 1
fi
minidump_dump "$DUMP" > "$WORK/dump" 2> /dev/null || true
# The modules' full paths, which -m leaves out.
sed -n 's/^  (code_file) *= "\(.*\)"$/\1/p' "$WORK/dump" | sort -u > "$WORK/paths"

# The command line's first word: Breakpad's "main module" isn't always the program.
PROCESS=$(sed -n '/^Stream MD_LINUX_CMD_LINE:$/ { n; s/\\0$//; s|.*/||; p; q }' "$WORK/dump")
REASON=$(awk -F'|' '$1 == "Crash" { print $2; exit }' "$WORK/raw")
# MINIDUMP_HEADER.time_date_stamp, a 32-bit Unix time.
TIME=$(od -An -tu4 -j20 -N4 -- "$DUMP" | tr -d ' ')

echo "Dump:     $DUMP"
echo "Process:  ${PROCESS:-unknown}"
echo "Time:     $(date -d "@$TIME" '+%Y-%m-%d %H:%M:%S %Z')"
echo "Reason:   ${REASON:-unknown}"
if [[ "$REASON" == DUMP_REQUESTED ]]; then
	echo "          The process asked for this dump itself, for a failed assert for example. It did not"
	echo "          crash here, whatever the thread below is called."
fi

# Every Steam process on the machine dumps into /tmp/dumps, not just the game.
IS_GAME=0
if [[ "$PROCESS" =~ ^(hl2|srcds)_linux ]] || grep -qE '/mod_hl2mp/bin/linux64/(client|server)\.so$' "$WORK/paths"; then
	IS_GAME=1
else
	echo
	echo "This is NOT a dump of the game: $PROCESS made it, and neither the engine nor the mod is in it."
	# Only the assert's text: the rest of Steam's comment holds the whole environment.
	strings -n 8 -- "$DUMP" | grep -m1 -oE 'Assert(\(|ion Failed:).{0,200}' || true
fi

# --- Symbols --------------------------------------------------------------

# Puts a library's symbols where minidump_stackwalk looks for them, if the file
# is the one in the dump. Fails when it isn't.
add_symbols() {	# file, debug file name, debug id
	local store="$SYMBOLS/$2/$3" header
	[[ -s "$store/$2.sym" ]] && return 0
	[[ -r "$1" ]] || return 1
	# "MODULE Linux x86_64 <id> <name>"
	header=$(dump_syms -i "$1" 2> /dev/null | head -n 1) || true
	[[ "$(awk '{ print $4 }' <<< "$header")" == "$3" ]] || return 1
	echo "Reading symbols from $1..." >&2
	mkdir -p "$store"
	# The build puts the lines and names in <file>.dbg beside the library, which
	# dump_syms finds given the directory. Valve's libraries have no such file.
	dump_syms "$1" "$(dirname -- "$1")" > "$WORK/sym" 2> /dev/null ||
		dump_syms "$1" > "$WORK/sym" 2> /dev/null || return 1
	# The name in the file has to be the one in the dump.
	{ echo "MODULE Linux x86_64 $3 $2"; tail -n +2 "$WORK/sym"; } > "$store/$2.sym"
}

if [[ $IS_GAME -eq 1 ]]; then
	while IFS='|' read -r _ name _ debug id _; do
		[[ -n "$debug" && -n "$id" ]] || continue
		path=$(grep -m1 -E "(^|/)$(sed 's/[][\.*^$+?(){}|]/\\&/g' <<< "$name")\$" "$WORK/paths" || true)
		case "$name" in
			client.so | server.so)
				# The dump may come from another checkout or a release: try this one's too.
				if ! add_symbols "$MOD_DIR/bin/linux64/$name" "$debug" "$id" && ! add_symbols "$path" "$debug" "$id"; then
					echo
					echo "WARNING: $MOD_DIR/bin/linux64/$name is not the $name in the dump (build ID $id)."
					echo "         Its frames have no names. Check out and build the commit the game was built from."
				fi
				;;
			*)
				# Valve's and the system's: no lines, but the exported names and
				# the unwind data that gets the walk through them.
				[[ -z "$path" ]] || add_symbols "$path" "$debug" "$id" || true
				;;
		esac
	done < <(grep '^Module|' "$WORK/raw")
fi

# --- Stack ----------------------------------------------------------------

THREADS=(-c)
[[ $ALL_THREADS -eq 0 ]] || THREADS=()
minidump_stackwalk "${THREADS[@]}" "$DUMP" "$SYMBOLS" > "$WORK/stack" 2> /dev/null || true
echo
# Without the registers.
awk '/^Loaded modules/ { exit } /^Thread / { on = 1 } on && !/^ +r?[a-z0-9]+ = 0x/' "$WORK/stack"
echo
echo "Frames \"Found by: stack scanning\" are guesses; the others are real calls."

# --- Console log ----------------------------------------------------------

[[ $IS_GAME -eq 1 ]] || exit 0
LOG="$MOD_DIR/console.log"
echo
if [[ ! -f "$LOG" ]]; then
	echo "No $LOG: start the game with -condebug to get one."
	exit 0
fi

# The engine has no times in the log, but it writes every line at once: the log
# of a game that crashed was last written just before the dump.
LOG_TIME=$(stat -c %Y -- "$LOG")
LOG_DATE=$(date -d "@$LOG_TIME" '+%Y-%m-%d %H:%M:%S')
if (( LOG_TIME < TIME - 300 )); then
	echo "$LOG is older than the dump (last written $LOG_DATE):"
	echo "it is from an earlier game, or the last thing logged was minutes before the crash."
elif (( LOG_TIME > TIME + 60 )); then
	echo "$LOG was written to after the dump ($LOG_DATE): the game has run"
	echo "since, and the crash is further up in it, if it is there at all."
fi
echo "Last $LOG_LINES lines of $LOG (last written $LOG_DATE):"
echo
tail -n "$LOG_LINES" -- "$LOG"
