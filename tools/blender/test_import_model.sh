#!/usr/bin/env bash
# Self-test for import_model.py: imports the glTF and OBJ in assets_src/test/import_model/ and a GLB and an FBX made
# on the fly; outputs go to a temp dir, not the repo.
# usage: tools/blender/test_import_model.sh [--keep <dir>]   (--keep: use <dir> and leave the outputs there)
set -euo pipefail
cd "$(dirname "$0")/../.."
if [ "${1:-}" = --keep ]; then mkdir -p "$2"; T=$(realpath "$2"); else T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; fi
SRC=assets_src/test/import_model

# run <expected text in the summary line> <file> <name> [options]
run() {
	local want=$1 file=$2 name=$3 log="$T/$3.log" f; shift 3
	blender -b -P tools/blender/import_model.py -- "$file" "$name" --out "$T/$name" --model-dir test --game-dir "$T" "$@" \
		>"$log" 2>&1 || { tail -30 "$log"; echo "FAILED: $name" >&2; exit 1; }
	grep "^imported $name" "$log"
	grep "^imported $name" "$log" | grep -qF -- "$want" || { echo "FAILED: $name: expected '$want'" >&2; exit 1; }
	for f in "$T/$name/$name".{smd,qc,png} "$T/$name/${name}_phys.smd" "$T/game/mod_hl2mp/materials/models/test/$name".{vtf,vmt}; do
		[ -s "$f" ] || { echo "FAILED: $name: no $f" >&2; exit 1; }
	done
}

blender -b -P $SRC/make_test_models.py -- --extra "$T" >"$T/make.log" 2>&1 || { tail -30 "$T/make.log"; exit 1; }
blender -b -P tools/blender/import_model.py -- --help >"$T/help.log"
grep -q -- --phys-boxes "$T/help.log"
cp $SRC/wood.png "$T/skin_a.png"; cp $SRC/wood.png "$T/skin_b.png"
# The cases are independent, so they run side by side; each writes only its own files.
pids=()
run "6 collision piece(s), bake texture" $SRC/workbench.gltf import_workbench --size 36 --phys-boxes 6 --surfaceprop wood & pids+=($!)
run "4 collision piece(s)" $SRC/workbench.gltf import_workbench_4 --size 36 --phys-boxes 4 & pids+=($!)
run "1 collision piece(s), palette texture" $SRC/cone.obj import_cone --size 28 --surfaceprop rubber & pids+=($!)
run " 60 triangles" $SRC/cone.obj import_cone_low --size 28 --triangles 60 & pids+=($!)
run "keep texture, bounds (-16.0, -16.0, 0.0) .. (16.0, 16.0, 48.0)" "$T/palette.glb" import_palette --size 48 & pids+=($!)
run "palette texture" "$T/cone.fbx" import_fbx --size 28 & pids+=($!)
# 12 triangles of the pole and 2 for each side of the sheet
run " 16 triangles (source 16), 2 collision piece(s), bake texture" "$T/sign.glb" import_sign --size 72 --weather rust \
	--panel "face=$T/skin_a.png,$T/skin_b.png" & pids+=($!)
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
[ $failed = 0 ] || exit 1
grep -q '{ "skin_b" }' "$T/import_sign/import_sign.qc" || { echo "FAILED: no skins in import_sign.qc" >&2; exit 1; }
[ "$(grep -c '^skin_a' "$T/import_sign/import_sign.smd")" = 4 ] || { echo "FAILED: panel faces" >&2; exit 1; }
[ -s "$T/game/mod_hl2mp/materials/models/test/skin_b.vtf" ] || { echo "FAILED: no skin_b.vtf" >&2; exit 1; }
echo "self-test passed"
