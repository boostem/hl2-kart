#!/usr/bin/env bash
# Self-test for img2vtf.py, snd_convert.sh and wav_loop.py; outputs go to a temp dir, not the repo.
# VTF2TGA=path/to/bin/linux64/vtf2tga (Linux SDK) additionally verifies the VTF with Valve's reader.
set -euo pipefail
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
PY=tools/venv/bin/python

magick -size 256x256 gradient:red-blue "$T/in.png"
$PY tools/img2vtf.py "$T/in.png" test/tex --game-dir "$T" --type world --normal "$T/in.png"
V=$T/game/mod_hl2mp/materials/test
[ "$(head -c3 "$V/tex.vtf")" = "VTF" ] && grep -q LightmappedGeneric "$V/tex.vmt" && grep -q '\$bumpmap' "$V/tex.vmt"
if [ -n "${VTF2TGA:-}" ]; then
  LD_LIBRARY_PATH="$(dirname "$VTF2TGA")" "$VTF2TGA" -i "$V/tex.vtf" -o "$T/out.tga"
  test -s "$T/out.tga"
fi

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
rm "$T/ph/grass_nor_dx_1k.png"
if pbr "$T/ph" test/pbr/bad 2>/dev/null; then echo "a set without a normal map should fail"; exit 1; fi
[ ! -e "$V/pbr/bad.vtf" ]
# A normal map's colour must survive where its alpha (the specular mask) is zero.
solid 'gray(100%)' "$T/acg/Road001_1K-PNG_Roughness.png" -depth 8
pbr "$T/acg" test/pbr/rough
near "$(tex pbr/rough_normal 9 9)" 64 64 128 55 255 0

echo "self-test passed"
