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
(d / "extra.txt").write_bytes(b"x")
extra = {k: v for k, v in entry("extra", d / "extra.txt").items() if k in ("url", "sha256")}


packs = [
    pack("good", {"a.txt": "a", "sub/b.txt": "b", "skip.md": "c"}, files=["a.txt", "sub/*"]),
    pack("badsum", {"a.txt": "a"}, sha256="0" * 64),
    pack("slip", {"ok.txt": "a", "../escaped.txt": "x"}),
    pack("denied", {"a.txt": "a"}, licence="personal use only"),
    tar("tar", "sub/a.txt"),
    tar("tarslip", "../escaped.txt"),
    tar("tarlink", "link", link="/etc"),
    entry("single", d / "single.wav"),
    entry("also", d / "single.wav", also=[dict(extra, path="textures/x.txt")]),
    entry("alsobad", d / "single.wav", also=[dict(extra, path="x.txt", sha256="0" * 64)]),
    entry("alsoslip", d / "single.wav", also=[dict(extra, path="../escaped.txt")]),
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
fetch also
[ -f "$T/cache/also/files/single.wav" ] && [ -f "$T/cache/also/files/textures/x.txt" ]
fetch --verify also
expect_fail 'checksum mismatch' alsobad
[ ! -e "$T/cache/alsobad/files" ]
expect_fail 'escapes the unpack directory' alsoslip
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

# pbr2source.py with 64 px sets: an ambientCG-named one with OpenGL normals, a Poly Haven-named one with DirectX
# normals and 16-bit roughness. tex <name> <x> <y> prints a pixel of the top mip of materials/test/<name>.vtf.
mkdir "$T/acg" "$T/ph"
solid() { magick -size 64x64 "xc:$1" "${@:3}" "$2"; }
solid 'rgb(200,100,50)' PNG24:"$T/acg/Road001_1K-PNG_Color.png"
solid 'rgb(128,200,255)' PNG24:"$T/acg/Road001_1K-PNG_NormalGL.png"
solid 'gray(64)' "$T/acg/Road001_1K-PNG_Roughness.png" -depth 8
solid 'gray(128)' "$T/acg/Road001_1K-PNG_AmbientOcclusion.png" -depth 8
solid 'gray(10)' "$T/acg/Road001_1K-PNG_Displacement.png" -depth 8
solid 'rgb(40,160,40)' PNG24:"$T/ph/grass_diff_1k.png"
solid 'rgb(128,200,255)' PNG24:"$T/ph/grass_nor_dx_1k.png"
solid 'gray(75%)' "$T/ph/grass_rough_1k.png" -depth 16 -define png:bit-depth=16 -define png:color-type=0
tex() {
  $PY - "$V/$1.vtf" "$2" "$3" <<'PY'
import struct, sys
from PIL import Image
d = open(sys.argv[1], "rb").read()
w, h = struct.unpack_from("<HH", d, 16)
bcn, size = (1, w * h // 2) if struct.unpack_from("<i", d, 52)[0] == 13 else (3, w * h)
print(w, h, *Image.frombytes("RGBA", (w, h), d[-size:], "bcn", bcn).getpixel((int(sys.argv[2]), int(sys.argv[3]))))
PY
}
# near "<got>" <want...>: every number within 8 (DXT colours are 5:6:5).
near() {
  local -a got; read -ra got <<<"$1"; shift
  local i=0 want
  for want; do
    (( got[i] - want <= 8 && want - got[i] <= 8 )) || { echo "expected $*, got ${got[*]}"; exit 1; }
    i=$((i + 1))
  done
}
pbr() { $PY tools/pbr2source.py "$@" --game-dir "$T"; }
pbr "$T/acg" test/pbr/road --surfaceprop concrete
near "$(tex pbr/road 9 9)" 64 64 100 50 25 255          # AO multiplied in
near "$(tex pbr/road_normal 9 9)" 64 64 128 55 255 191  # green flipped, alpha = 255 - roughness
grep -q '^"LightmappedGeneric"' "$V/pbr/road.vmt"
grep -q '"\$bumpmap" "test/pbr/road_normal"' "$V/pbr/road.vmt"
grep -q '"\$surfaceprop" "concrete"' "$V/pbr/road.vmt"
grep -q '"%keywords" "test,pbr"' "$V/pbr/road.vmt"
if grep -q envmap "$V/pbr/road.vmt"; then echo "envmap without --shiny"; exit 1; fi
pbr "$T/acg" test/pbr/mix --blend "$T/ph" --shiny --max-size 32
near "$(tex pbr/mix 9 9)" 32 32 100 50 25 255
near "$(tex pbr/mix_blend 9 9)" 32 32 40 160 40 255
near "$(tex pbr/mix_blend_normal 9 9)" 32 32 128 200 255 64  # DirectX kept, 16-bit roughness scaled
grep -q '^"WorldVertexTransition"' "$V/pbr/mix.vmt"
for key in basetexture2 bumpmap2 envmap normalmapalphaenvmapmask blendmodulatetexture; do
  grep -q "\"\\\$$key\"" "$V/pbr/mix.vmt" || { echo "mix.vmt lacks \$$key"; exit 1; }
done
pbr "$T/acg" test/pbr/small --normal-max-size 16
near "$(tex pbr/small 9 9)" 64 64 100 50 25 255
near "$(tex pbr/small_normal 9 9)" 16 16 128 55 255 191
rm "$T/ph/grass_nor_dx_1k.png"
if pbr "$T/ph" test/pbr/bad 2>/dev/null; then echo "a set without a normal map should fail"; exit 1; fi
[ ! -e "$V/pbr/bad.vtf" ]
# A normal map's colour must survive where its alpha (the specular mask) is zero.
solid 'gray(100%)' "$T/acg/Road001_1K-PNG_Roughness.png" -depth 8
pbr "$T/acg" test/pbr/rough
near "$(tex pbr/rough_normal 9 9)" 64 64 128 55 255 0

echo "self-test passed"
