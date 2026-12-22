#!/usr/bin/env bash
# Tests install.sh against fake Steam trees (native and Flatpak) in a temp directory.
# The SDK's vpk, Steam, the build and the browser opener are stubs; nothing outside
# the temp directory is touched.

set -uo pipefail

REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
TMP=$(mktemp -d "${TMPDIR:-/tmp}/test_install.XXXXXX") || exit 1
TMP=$(readlink -f -- "$TMP")
trap 'rm -rf -- "$TMP"' EXIT
unset STEAM_DIR SDK_DIR CCACHE_DIR RELEASE_NAME RELEASE_OUT RELEASE_NO_ZIP FAKE_STEAM_RUNNING
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
export OPENED="$TMP/opened"

fails=0 checks=0 case_name=
check() { # check <what> <command...>
	local what=$1
	shift
	checks=$((checks + 1))
	"$@" && return
	echo "FAIL $case_name: $what"
	fails=$((fails + 1))
}
has() { [[ $OUT == *"$1"* ]] || { printf '  output lacks "%s":\n%s\n' "$1" "$OUT"; return 1; }; }
status() { [[ $STATUS == "$1" ]] || { printf '  exit status %s, wanted %s:\n%s\n' "$STATUS" "$1" "$OUT"; return 1; }; }
opened() { # the stubs run in the background
	for _ in $(seq 50); do
		grep -qF -- "$1" "$OPENED" 2> /dev/null && return 0
		sleep 0.1
	done
	return 1
}
run() { # run <script> <args...>, with stdin from $IN
	OUT=$(printf '%s' "${IN:-}" | bash "$@" 2>&1)
	STATUS=$?
	IN=
}

# Stubs.
mkdir -p "$TMP/bin"
stub() { printf '#!/usr/bin/env bash\n%s\n' "$2" > "$1" && chmod +x "$1"; }
stub "$TMP/bin/pgrep" '[[ -n ${FAKE_STEAM_RUNNING:-} ]]'
stub "$TMP/bin/xdg-open" 'echo "xdg-open $*" >> "$OPENED"'
stub "$TMP/bin/flatpak" 'echo "flatpak $*" >> "$OPENED"'
stub "$TMP/bin/strip" 'exit 0'
export PATH="$TMP/bin:$PATH"

new_home() {
	export HOME="$TMP/home-$1"
	case_name=$1
	mkdir -p "$HOME"
	rm -f "$OPENED"
}

# add_sdk <library>: a fake SDK Base install with a vpk tool that lists file names.
add_sdk() {
	local sdk="$1/steamapps/common/Source SDK Base 2013 Multiplayer"
	mkdir -p "$sdk/bin/linux64" "$sdk/hl2"
	echo materials/valve.vmt > "$sdk/hl2/hl2_misc_dir.vpk"
	stub "$sdk/bin/linux64/vpk" 'if [[ $1 == l ]]; then cat "$2"; else (cd "$1" && find . -type f | sed "s#^\./##") > "$1.vpk"; fi'
	printf '"AppState"\n{\n\t"appid"\t\t"243750"\n\t"installdir"\t\t"Source SDK Base 2013 Multiplayer"\n}\n' \
		> "$1/steamapps/appmanifest_243750.acf"
}

# add_libraries <steam> <path...>: libraryfolders.vdf listing these.
add_libraries() {
	local steam=$1 i=0 path
	shift
	{
		echo '"libraryfolders"'
		echo '{'
		for path in "$@"; do
			printf '\t"%d"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n' $((i++)) "$path"
		done
		echo '}'
	} > "$steam/steamapps/libraryfolders.vdf"
}

# A fake checkout: the real installer, release script and gameinfo.txt, a tiny mod and a stub build.
CHECKOUT="$TMP/checkout"
MOD="$CHECKOUT/game/mod_hl2mp"
mkdir -p "$CHECKOUT/tools/release" "$CHECKOUT/src" "$MOD/resource" "$MOD/materials" "$MOD/cfg"
cp "$REPO/install.sh" "$CHECKOUT/"
cp "$REPO/tools/release/build_release.sh" "$CHECKOUT/tools/release/"
cp "$REPO/game/mod_hl2mp/gameinfo.txt" "$MOD/"
echo 9.9.9 > "$CHECKOUT/VERSION"
echo english > "$MOD/resource/mod_hl2mp_english.txt"
echo kart > "$MOD/materials/kart.vmt"
echo 'hostname "kart"' > "$MOD/cfg/server.cfg"
stub "$CHECKOUT/src/buildallprojects" 'cd "$(dirname "$0")/../game/mod_hl2mp" && mkdir -p bin/linux64 && touch bin/linux64/client.so bin/linux64/server.so && touch ../../built'
git -C "$CHECKOUT" init -q
git -C "$CHECKOUT" add -A
git -C "$CHECKOUT" -c user.name=t -c user.email=t@example.invalid commit -qm fake

# --- Steam and SDK checks --------------------------------------------------
new_home no-steam
run "$CHECKOUT/install.sh"
check "fails" status 1
check "says Steam not found" has "Steam not found"

new_home no-sdk
STEAM="$HOME/.local/share/Steam"
mkdir -p "$STEAM/steamapps"
run "$CHECKOUT/install.sh" --dry-run
check "dry run fails" status 1
check "dry run opens nothing" test ! -e "$OPENED"
run "$CHECKOUT/install.sh" --from-source
check "fails" status 1
check "says the SDK is missing" has "(app 243750) is not installed"
check "opens the install page" opened "xdg-open steam://install/243750"
check "doesn't build" test ! -e "$CHECKOUT/built"
check "installs nothing" test ! -e "$STEAM/steamapps/sourcemods/hl2kart"

new_home proton-sdk
STEAM="$HOME/.local/share/Steam"
mkdir -p "$STEAM/steamapps"
add_sdk "$STEAM"
rm -r "$STEAM/steamapps/common/Source SDK Base 2013 Multiplayer/bin/linux64"
run "$CHECKOUT/install.sh"
check "fails" status 1
check "says it is the Windows version" has "not its Linux version"

# --- checkout install, native Steam, SDK in a second library ---------------
new_home native
STEAM="$HOME/.local/share/Steam"
LIB="$TMP/Games Drive/SteamLibrary"
mkdir -p "$STEAM/steamapps" "$HOME/.steam"
ln -s "$STEAM" "$HOME/.steam/steam"
add_sdk "$LIB"
add_libraries "$STEAM" "$STEAM" "$LIB"
DEST="$STEAM/steamapps/sourcemods/hl2kart"

run "$CHECKOUT/install.sh"
check "without binaries fails" status 1
check "suggests --from-source" has "--from-source"

run "$CHECKOUT/install.sh" --from-source --dry-run
check "dry run succeeds" status 0
check "dry run says it would build" has "Would build"
check "dry run doesn't build" test ! -e "$CHECKOUT/built"
check "dry run installs nothing" test ! -e "$DEST"

run "$CHECKOUT/install.sh" --from-source
check "installs" status 0
check "builds" test -e "$CHECKOUT/built"
check "ends with the restart line" test "$(tail -n 1 <<< "$OUT")" = "Restart Steam; HL2 Kart is in your library"
check "prints launch options" has "launch options: none"
check "has gameinfo" grep -q hl2kart_pak.vpk "$DEST/gameinfo.txt"
check "has the VPK" grep -qx materials/kart.vmt "$DEST/hl2kart_pak.vpk"
check "has binaries" test -f "$DEST/bin/linux64/client.so"
check "has renamed localisation" test -f "$DEST/resource/hl2kart_english.txt"
check "has the installer" test -f "$DEST/install.sh"
check "leaves release/ alone" test ! -e "$CHECKOUT/release"
check "leaves no temp folders" test "$(ls -A "$STEAM/steamapps/sourcemods")" = hl2kart

echo 'sensitivity "2"' > "$DEST/cfg/config.cfg"
mkdir "$DEST/screenshots"
touch "$DEST/screenshots/a.jpg" "$DEST/stale"
IN=$'n\n' run "$CHECKOUT/install.sh"
check "declined replace fails" status 1
check "says already installed" has "already installed"
check "declined replace keeps the install" test -e "$DEST/stale"
run "$CHECKOUT/install.sh"
check "no answer means no" status 1
check "no answer keeps the install" test -e "$DEST/stale"

IN=$'y\n' FAKE_STEAM_RUNNING=1 run "$CHECKOUT/install.sh"
export -n FAKE_STEAM_RUNNING
unset FAKE_STEAM_RUNNING
check "replaces" status 0
check "says Steam is running" has "Steam is running"
check "drops old files" test ! -e "$DEST/stale"
check "keeps config.cfg" grep -q sensitivity "$DEST/cfg/config.cfg"
check "keeps screenshots" test -e "$DEST/screenshots/a.jpg"
check "leaves no temp folders" test "$(ls -A "$STEAM/steamapps/sourcemods")" = hl2kart

# --- --link ----------------------------------------------------------------
run "$CHECKOUT/install.sh" --link --yes
check "links over a copy" status 0
check "is a link to the checkout" test "$(readlink "$DEST")" = "$MOD"
check "carries config.cfg" grep -q sensitivity "$MOD/cfg/config.cfg"
check "keeps the old install aside" bash -c 'compgen -G "$1/steamapps/hl2kart-replaced-*/screenshots/a.jpg" > /dev/null' _ "$STEAM"
check "links the localisation" test "$(cat "$MOD/resource/hl2kart_english.txt")" = english

run "$CHECKOUT/install.sh" --link
check "linking again is fine" status 0
check "says already linked" has "already linked"

run "$CHECKOUT/install.sh" --uninstall --dry-run
check "uninstall dry run keeps it" test -L "$DEST"
run "$CHECKOUT/install.sh" --uninstall --yes
check "uninstalls a link" status 0
check "link is gone" test ! -L "$DEST"
check "checkout survives" test -f "$MOD/cfg/config.cfg"

run "$CHECKOUT/install.sh" --uninstall
check "nothing to uninstall is fine" status 0
check "says not installed" has "not installed"

# --- the release package ----------------------------------------------------
new_home package
STEAM="$HOME/.local/share/Steam"
mkdir -p "$STEAM/steamapps"
add_sdk "$STEAM"
DEST="$STEAM/steamapps/sourcemods/hl2kart"
# The checkout's own config.cfg and links are untracked, so they stay out of the zip.
OUT=$(bash "$CHECKOUT/tools/release/build_release.sh" 2>&1)
STATUS=$?
check "release builds" status 0
python3 -m zipfile -e "$CHECKOUT/release/hl2kart-9.9.9.zip" "$TMP/unzipped"
PACKAGE="$TMP/unzipped/hl2kart"
check "zip has the installer" test -f "$PACKAGE/install.sh"

run "$PACKAGE/install.sh" --from-source
check "--from-source is refused" status 1
run "$PACKAGE/install.sh"
check "installs" status 0
check "has gameinfo" test -f "$DEST/gameinfo.txt"
run "$DEST/install.sh"
check "installed copy has nothing to do" status 0
check "says so" has "This is the installed copy"
IN=$'y\n' run "$DEST/install.sh" --uninstall
check "installed copy uninstalls itself" status 0
check "is gone" test ! -e "$DEST"

# --- Flatpak Steam -----------------------------------------------------------
new_home flatpak
FLATPAK_HOME="$HOME/.var/app/com.valvesoftware.Steam"
STEAM="$FLATPAK_HOME/.local/share/Steam"
mkdir -p "$STEAM/steamapps"
DEST="$STEAM/steamapps/sourcemods/hl2kart"
run "$CHECKOUT/install.sh"
check "without the SDK fails" status 1
check "says Flatpak" has "(Flatpak)"
check "opens the install page in the Flatpak" opened "flatpak run com.valvesoftware.Steam steam://install/243750"

# A second library, written as the sandbox sees it.
add_sdk "$FLATPAK_HOME/games"
add_libraries "$STEAM" "$HOME/games"
run "$CHECKOUT/install.sh"
check "installs" status 0
check "into the Flatpak's sourcemods" test -f "$DEST/gameinfo.txt"

run "$CHECKOUT/install.sh" --link --yes
check "links" status 0
check "prints the override" has "flatpak override --user --filesystem='$MOD'"

# The SDK decides between two Steam installs.
mkdir -p "$HOME/.local/share/Steam/steamapps"
run "$CHECKOUT/install.sh" --dry-run --link
check "picks the Steam with the SDK" has "Steam: $STEAM (Flatpak)"

if [[ $fails != 0 ]]; then
	echo "FAIL: $fails of $checks install.sh checks"
	exit 1
fi
echo "OK: $checks install.sh checks"
