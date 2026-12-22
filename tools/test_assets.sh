#!/usr/bin/env bash
# Self-test for assets/fetch.py, img2vtf.py, snd_convert.sh and wav_loop.py; outputs go to a temp dir, not the repo.
# VTF2TGA=path/to/bin/linux64/vtf2tga (Linux SDK) additionally verifies the VTF with Valve's reader.
set -euo pipefail
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
PY=tools/venv/bin/python

# fetch.py against file:// packs: good checksum, bad checksum, zip-slip path, refused licence. Needs only python3.
mkdir "$T/fixture"
python3 -I - "$T/fixture" <<'PY'
import hashlib, io, json, sys, tarfile, zipfile
from pathlib import Path

d = Path(sys.argv[1])


def entry(pid, path, **over):
    return {"id": pid, "url": path.as_uri(), "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
            "licence": "CC0-1.0", "author": "test", "source_page": "https://example.com", **over}


def pack(pid, members, **over):
    path = d / f"{pid}.zip"
    with zipfile.ZipFile(path, "w") as z:
        for name, data in members.items():
            z.writestr(name, data)
    return entry(pid, path, **over)


def tar(pid, name, link=None):
    path = d / f"{pid}.tar.gz"
    with tarfile.open(path, "w:gz") as t:
        info = tarfile.TarInfo(name)
        if link:
            info.type, info.linkname = tarfile.SYMTYPE, link
            t.addfile(info)
        else:
            info.size = 1
            t.addfile(info, io.BytesIO(b"x"))
    return entry(pid, path)


(d / "single.wav").write_bytes(b"RIFF")


packs = [
    pack("good", {"a.txt": "a", "sub/b.txt": "b", "skip.md": "c"}, files=["a.txt", "sub/*"]),
    pack("badsum", {"a.txt": "a"}, sha256="0" * 64),
    pack("slip", {"ok.txt": "a", "../escaped.txt": "x"}),
    pack("denied", {"a.txt": "a"}, licence="personal use only"),
    tar("tar", "sub/a.txt"),
    tar("tarslip", "../escaped.txt"),
    tar("tarlink", "link", link="/etc"),
    entry("single", d / "single.wav"),
]
(d / "manifest.json").write_text(json.dumps({"packs": packs}))
PY
fetch() { KART_ASSET_CACHE="$T/cache" python3 tools/assets/fetch.py --manifest "$T/fixture/manifest.json" "$@"; }
# expect_fail <message> <args...>: fetch must fail and say <message>.
expect_fail() {
  local msg=$1 out; shift
  if out=$(fetch "$@" 2>&1); then echo "fetch.py $* should have failed: $out"; exit 1; fi
  grep -q "$msg" <<<"$out" || { echo "fetch.py $*: expected '$msg', got: $out"; exit 1; }
}
fetch good
[ "$(cat "$T/cache/good/files/a.txt" "$T/cache/good/files/sub/b.txt")" = ab ]
[ ! -e "$T/cache/good/files/skip.md" ]
fetch --verify good
fetch --list | grep -q '^good.*downloaded$'
expect_fail 'checksum mismatch' badsum
[ ! -e "$T/cache/badsum/files" ]
[ -z "$(ls -A "$T/cache/badsum/download")" ]
expect_fail 'escapes the unpack directory' slip
[ ! -e "$T/cache/slip/files" ]
[ -z "$(find "$T" -name escaped.txt -o -name ok.txt)" ]
fetch tar single
[ -f "$T/cache/tar/files/sub/a.txt" ]
[ -f "$T/cache/single/files/single.wav" ]
expect_fail 'escapes the unpack directory' tarslip
expect_fail 'is a link or a device' tarlink
[ -z "$(find "$T" -name escaped.txt)" ]
[ ! -e "$T/cache/tarlink/files" ]
expect_fail 'is not allowed' denied
[ ! -e "$T/cache/denied" ]
expect_fail 'checksum mismatch' --all
echo changed >>"$T/cache/good/download/good.zip"
expect_fail 'checksum mismatch' --verify good
python3 tools/assets/fetch.py --verify   # the committed manifest

magick -size 256x256 gradient:red-blue "$T/in.png"
$PY tools/img2vtf.py "$T/in.png" test/tex --game-dir "$T" --type world --normal "$T/in.png"
V=$T/game/mod_hl2mp/materials/test
[ "$(head -c3 "$V/tex.vtf")" = "VTF" ] && grep -q LightmappedGeneric "$V/tex.vmt" && grep -q '\$bumpmap' "$V/tex.vmt"
if [ -n "${VTF2TGA:-}" ]; then
  LD_LIBRARY_PATH="$(dirname "$VTF2TGA")" "$VTF2TGA" -i "$V/tex.vtf" -o "$T/out.tga"
  test -s "$T/out.tga"
fi

# World textures may be up to 2048 px, model textures 1024 (bytes 16-19 of a VTF: width, height).
magick -size 4096x4096 xc:gray "$T/big.png"
$PY tools/img2vtf.py "$T/big.png" test/big_world --game-dir "$T" --type world
$PY tools/img2vtf.py "$T/big.png" test/big_model --game-dir "$T" --type model
[ "$(od -An -tu2 -j16 -N4 "$V/big_world.vtf" | xargs)" = "2048 2048" ]
[ "$(od -An -tu2 -j16 -N4 "$V/big_model.vtf" | xargs)" = "1024 1024" ]

ffmpeg -v error -f lavfi -i "sine=frequency=440:duration=1" -ac 2 "$T/tone.wav"
tools/snd_convert.sh "$T/tone.wav" "$T/sfx.wav"
tools/snd_convert.sh "$T/tone.wav" "$T/music.mp3"
$PY tools/wav_loop.py "$T/sfx.wav"
probe=$(ffprobe -v error -show_entries stream=sample_rate,channels,sample_fmt -of default=nw=1 "$T/sfx.wav" | sort | tr '\n' ' ')
[ "$probe" = "channels=1 sample_fmt=s16 sample_rate=44100 " ] || { echo "bad wav: $probe"; exit 1; }
grep -q 'cue ' "$T/sfx.wav"
echo "self-test passed"
