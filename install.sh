#!/usr/bin/env bash
# Installs HL2 Kart into Steam's sourcemods folder (Linux only). See docs/playing.md.
#
# Runs from an unzipped release (next to gameinfo.txt) or from a checkout.
# Downloads nothing and needs no root. STEAM_DIR points it at a Steam install
# it doesn't find by itself.

set -euo pipefail

NAME=hl2kart
APP_ID=243750
SDK_NAME="Source SDK Base 2013 Multiplayer"
FLATPAK_ID=com.valvesoftware.Steam
FLATPAK_HOME="$HOME/.var/app/$FLATPAK_ID"
# The player's own files, carried over when an install is replaced.
KEEP=(cfg/config.cfg videoconfig_linux.cfg voice_ban.dt custom download screenshots)

usage() {
	cat <<TXT
Usage: install.sh [options]

  (no options)    install HL2 Kart into Steam's sourcemods/$NAME
  --from-source   checkout only: build with src/buildallprojects first, then install
  --link          install a symlink to this folder instead of a copy (for development)
  --uninstall     remove HL2 Kart from sourcemods
  --dry-run       say what would happen and change nothing
  -y, --yes       don't ask before replacing or removing an install
  -h, --help      this text

STEAM_DIR=<dir> uses the Steam install in <dir> (the folder holding steamapps/).
TXT
}

die() { echo "install: $*" >&2; exit 1; }

FROM_SOURCE=0 LINK=0 UNINSTALL=0 DRY_RUN=0 YES=0
while [[ $# -gt 0 ]]; do
	case $1 in
	--from-source) FROM_SOURCE=1 ;;
	--link) LINK=1 ;;
	--uninstall) UNINSTALL=1 ;;
	--dry-run) DRY_RUN=1 ;;
	-y | --yes) YES=1 ;;
	-h | --help) usage; exit 0 ;;
	*) usage >&2; exit 2 ;;
	esac
	shift
done
[[ $UNINSTALL == 1 && ($FROM_SOURCE == 1 || $LINK == 1) ]] && die "--uninstall doesn't go with --from-source or --link"

confirm() {
	local answer
	[[ $YES == 1 ]] && return 0
	printf '%s [y/N] ' "$1"
	read -r answer || { echo; return 1; }
	[[ $answer == [yY] || $answer == [yY][eE][sS] ]]
}

# Every Steam install (a folder holding steamapps/), symlinks resolved, once each.
steam_roots() {
	local dir real seen=$'\n'
	local candidates=(
		"$HOME/.steam/steam"
		"$HOME/.local/share/Steam"
		"$FLATPAK_HOME/.local/share/Steam"
		"$FLATPAK_HOME/.steam/steam"
		"$FLATPAK_HOME/data/Steam"
	)
	[[ -n ${STEAM_DIR:-} ]] && candidates=("$STEAM_DIR")
	for dir in "${candidates[@]}"; do
		[[ -d $dir/steamapps ]] || continue
		real=$(readlink -f -- "$dir")
		[[ $seen == *$'\n'"$real"$'\n'* ]] && continue
		seen+="$real"$'\n'
		echo "$real"
	done
}

is_flatpak() { [[ $1/ == "$(readlink -m -- "$FLATPAK_HOME")"/* ]]; }

# The libraries of the Steam install $1, from libraryfolders.vdf.
steam_libraries() {
	local root=$1 path vdf="$1/steamapps/libraryfolders.vdf"
	echo "$root"
	[[ -f $vdf ]] || return 0
	while IFS= read -r path; do
		# Flatpak Steam may write paths as its sandbox sees them.
		if [[ ! -d $path/steamapps && $path == "$HOME"/* ]] && is_flatpak "$root"; then
			path="$FLATPAK_HOME/${path#"$HOME"/}"
		fi
		echo "$path"
	done < <(sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$vdf" | sed 's/\\\\/\\/g')
}

# The SDK Base folder of the Steam install $1; fails if it isn't installed.
find_sdk() {
	local lib manifest dir
	while IFS= read -r lib; do
		manifest="$lib/steamapps/appmanifest_$APP_ID.acf"
		[[ -f $manifest ]] || continue
		dir=$(sed -n 's/^[[:space:]]*"installdir"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$manifest")
		dir="$lib/steamapps/common/${dir:-$SDK_NAME}"
		if [[ -d $dir ]]; then
			echo "$dir"
			return 0
		fi
	done < <(steam_libraries "$1")
	return 1
}

steam_running() { command -v pgrep > /dev/null && pgrep -x steam > /dev/null 2>&1; }

# Asks Steam to install the SDK. $1 is the Steam install.
open_sdk_install() {
	local url="steam://install/$APP_ID" cmd=(xdg-open)
	is_flatpak "$1" && cmd=(flatpak run "$FLATPAK_ID")
	if command -v "${cmd[0]}" > /dev/null; then
		nohup "${cmd[@]}" "$url" > /dev/null 2>&1 &
		echo "Opening $url in Steam."
	else
		echo "Open $url to install it."
	fi
}

describe_install() {
	if [[ -L $1 ]]; then
		echo "a link to $(readlink -- "$1")"
	elif [[ -f $1/version.txt ]]; then
		head -n 1 "$1/version.txt"
	else
		echo "a copy"
	fi
}

mapfile -t ROOTS < <(steam_roots)
if [[ ${#ROOTS[@]} == 0 ]]; then
	if [[ -n ${STEAM_DIR:-} ]]; then
		die "Steam not found: STEAM_DIR=$STEAM_DIR has no steamapps folder."
	fi
	die "Steam not found. Looked in ~/.steam/steam, ~/.local/share/Steam and ~/.var/app/$FLATPAK_ID (Flatpak).
Install Steam and start it once, or set STEAM_DIR to the folder that holds steamapps/."
fi

if [[ $UNINSTALL == 1 ]]; then
	found=0
	for root in "${ROOTS[@]}"; do
		dest="$root/steamapps/sourcemods/$NAME"
		[[ -e $dest || -L $dest ]] || continue
		found=1
		echo "HL2 Kart is installed at $dest ($(describe_install "$dest"))."
		if [[ -L $dest ]]; then
			what="Remove the link? The folder it points to stays."
		else
			what="Remove it, including your config and screenshots in it?"
		fi
		if [[ $DRY_RUN == 1 ]]; then
			echo "Would remove $dest."
			continue
		fi
		confirm "$what" || die "left $dest in place."
		# No trailing slash: a link is removed, never followed.
		rm -rf -- "$dest"
		echo "Removed $dest."
	done
	if [[ $found == 0 ]]; then
		echo "HL2 Kart is not installed; nothing to remove."
	elif [[ $DRY_RUN == 1 ]]; then
		echo "Dry run: nothing changed."
	else
		steam_running && echo "Steam is running: restart it to drop HL2 Kart from your library."
	fi
	exit 0
fi

HERE=$(dirname "$(readlink -f -- "${BASH_SOURCE[0]}")")
if [[ -f $HERE/gameinfo.txt ]]; then
	CHECKOUT=0 SOURCE=$HERE
elif [[ -f $HERE/game/mod_hl2mp/gameinfo.txt ]]; then
	CHECKOUT=1 SOURCE=$HERE/game/mod_hl2mp
else
	die "no mod files next to this script. Run it from a checkout or from the unzipped release."
fi
[[ $FROM_SOURCE == 1 && $CHECKOUT == 0 ]] && die "--from-source needs a checkout; this is a release package."

# The Steam install that has the SDK, or else the first one.
STEAM=${ROOTS[0]} SDK=
for root in "${ROOTS[@]}"; do
	if dir=$(find_sdk "$root"); then
		STEAM=$root SDK=$dir
		break
	fi
done
echo "Steam: $STEAM$(is_flatpak "$STEAM" && echo ' (Flatpak)')"
if steam_running; then
	echo "Steam is running: it only sees the new install after a restart (Steam > Exit, then start it again)."
fi

if [[ -z $SDK ]]; then
	echo
	echo "$SDK_NAME (app $APP_ID) is not installed. HL2 Kart runs on it; it is free."
	if [[ $DRY_RUN == 1 ]]; then
		echo "Would open steam://install/$APP_ID."
	else
		open_sdk_install "$STEAM"
	fi
	die "install it (Library, show Tools, '$SDK_NAME'), wait for the download to finish, then run this again.
If it is on another drive, add that library to Steam first (Settings > Storage)."
fi
echo "SDK Base: $SDK"
if [[ ! -d $SDK/bin/linux64 ]]; then
	die "$SDK_NAME is installed but not its Linux version (no bin/linux64).
In Steam, open its Properties > Compatibility, turn off forcing a compatibility tool (Proton), and let it update."
fi

MODS="$STEAM/steamapps/sourcemods"
DEST="$MODS/$NAME"

if [[ ! -L $DEST && -d $DEST && $(readlink -f -- "$DEST") == "$SOURCE" ]]; then
	echo "This is the installed copy ($DEST); there is nothing to copy."
	echo "Restart Steam; HL2 Kart is in your library"
	exit 0
fi

EXISTS=0
[[ -e $DEST || -L $DEST ]] && EXISTS=1
if [[ $LINK == 1 && -L $DEST && $(readlink -f -- "$DEST") == "$SOURCE" ]]; then
	echo "HL2 Kart is already linked: $DEST -> $SOURCE"
elif [[ $EXISTS == 1 ]]; then
	echo "HL2 Kart is already installed at $DEST ($(describe_install "$DEST"))."
	if [[ $DRY_RUN == 1 ]]; then
		echo "Would ask before replacing it."
	else
		confirm "Replace it? Your cfg/config.cfg is kept." || die "left the existing install unchanged."
	fi
fi

if [[ $FROM_SOURCE == 1 ]]; then
	if [[ $DRY_RUN == 1 ]]; then
		echo "Would build with $HERE/src/buildallprojects."
	else
		# buildallprojects mounts this into its container and fails if it is missing.
		mkdir -p "${CCACHE_DIR:-$HOME/.ccache}"
		"$HERE/src/buildallprojects" || die "the build failed (see above); nothing was installed."
	fi
fi

if [[ $CHECKOUT == 1 && ! ($DRY_RUN == 1 && $FROM_SOURCE == 1) ]]; then
	for lib in client.so server.so; do
		[[ -f $SOURCE/bin/linux64/$lib ]] || die "game/mod_hl2mp/bin/linux64/$lib is missing: run ./install.sh --from-source."
	done
fi

if [[ $DRY_RUN == 1 ]]; then
	if [[ $LINK == 1 ]]; then
		echo "Would link $DEST -> $SOURCE."
	elif [[ $CHECKOUT == 1 ]]; then
		echo "Would package this checkout (tools/release/build_release.sh) and copy it to $DEST."
	else
		echo "Would copy $SOURCE to $DEST."
	fi
	echo "Dry run: nothing changed."
	exit 0
fi

STAGE= NEW=
cleanup() {
	[[ -n $STAGE ]] && rm -rf -- "$STAGE"
	[[ -n $NEW ]] && rm -rf -- "$NEW"
	return 0
}
trap cleanup EXIT

mkdir -p "$MODS"
if [[ $LINK == 1 ]]; then
	if [[ -L $DEST ]]; then
		# Replacing a link to another checkout: bring the config along.
		if [[ -f $DEST/cfg/config.cfg && ! -e $SOURCE/cfg/config.cfg ]]; then
			cp -- "$DEST/cfg/config.cfg" "$SOURCE/cfg/config.cfg"
		fi
		rm -- "$DEST"
	elif [[ -e $DEST ]]; then
		if [[ -f $DEST/cfg/config.cfg && ! -e $SOURCE/cfg/config.cfg ]]; then
			cp -- "$DEST/cfg/config.cfg" "$SOURCE/cfg/config.cfg"
		fi
		# Kept aside, outside sourcemods so Steam doesn't list it.
		aside="$STEAM/steamapps/$NAME-replaced-$(date +%Y%m%d-%H%M%S)"
		mv -- "$DEST" "$aside"
		echo "Moved the old install to $aside (delete it if you don't need it)."
	fi
	ln -s -- "$SOURCE" "$DEST"
	# Localisation files are looked up by the mod folder's name.
	for file in "$SOURCE"/resource/mod_hl2mp_*.txt; do
		[[ -e $file ]] || continue
		ln -sfn -- "${file##*/}" "$SOURCE/resource/${NAME}_${file##*/mod_hl2mp_}"
	done
	echo "Linked $DEST -> $SOURCE"
	if is_flatpak "$STEAM"; then
		echo "Flatpak Steam can't see that folder until you allow it:"
		echo "  flatpak override --user --filesystem='$SOURCE' $FLATPAK_ID"
	fi
else
	if [[ $CHECKOUT == 1 ]]; then
		STAGE=$(mktemp -d "${TMPDIR:-/var/tmp}/$NAME-install.XXXXXX")
		RELEASE_OUT=$STAGE RELEASE_NO_ZIP=1 RELEASE_NAME=$NAME SDK_DIR=$SDK \
			"$HERE/tools/release/build_release.sh" || die "packaging failed (see above); nothing was installed."
		SOURCE="$STAGE/build/$NAME"
	fi
	# Copy next to the old install first, so a failed copy leaves it alone.
	NEW=$(mktemp -d "$MODS/.$NAME-new.XXXXXX")
	cp -R -- "$SOURCE/." "$NEW/"
	chmod 755 "$NEW"
	if [[ $EXISTS == 1 ]]; then
		for item in "${KEEP[@]}"; do
			[[ -e $DEST/$item ]] || continue
			rm -rf -- "${NEW:?}/$item"
			mkdir -p "$(dirname "$NEW/$item")"
			cp -R -- "$DEST/$item" "$NEW/$item"
		done
		old=$(mktemp -d "$MODS/.$NAME-old.XXXXXX")
		mv -- "$DEST" "$old/$NAME"
		mv -- "$NEW" "$DEST"
		rm -rf -- "$old"
	else
		mv -- "$NEW" "$DEST"
	fi
	NEW=
	echo "Installed HL2 Kart to $DEST"
fi

echo
echo "Steam launch options: none needed."
echo "Restart Steam; HL2 Kart is in your library"
