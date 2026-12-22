#!/usr/bin/env python3
"""Rebuild the imported trackside props (all, or the ones named) from the downloaded packs.

    tools/assets/fetch.py --all      # once: the packs, see docs/asset-pipeline.md
    assets_src/props_imported/build_all.py [--no-compile] [prop ...]

Draws the boards and flags (make_panels.py), assembles the models (prepare.py), imports them with
tools/blender/import_model.py into <prop>/ here and materials/models/kart/props/, and compiles them with studiomdl
into models/kart/props/. Needs blender with Blender Source Tools, tools/venv and the wine tools.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent
CACHE = Path(os.environ.get("KART_ASSET_CACHE") or "~/.cache/hl2kart-assets").expanduser().resolve()

SPONSORS = ["sponsor_rustline", "sponsor_lumpys", "sponsor_spillway"]


def panel(material, *images):
    return ["--panel", material + "=" + ",".join(str(HERE / "panels" / (i + ".png")) for i in images)]


RUST, DIRT = ["--weather", "rust"], ["--weather", "dirt"]
BIG = ["--texture-size", "1024"]

# assembled by prepare.py: import_model.py options
ASSEMBLED = {
    "grandstand_small": [*DIRT, *BIG, "--surfaceprop", "concrete", "--mass", "5000"],
    "grandstand_large": [*DIRT, *BIG, "--surfaceprop", "concrete", "--mass", "9000"],
    "pit_garage": [*DIRT, *BIG, "--surfaceprop", "metal", "--mass", "5000", *panel("kart_panel", "pit_board")],
    "tent": [*DIRT, "--surfaceprop", "metal"],
    "guard_rail_straight": [*RUST, "--surfaceprop", "metal", "--mass", "200"],
    "guard_rail_curve": [*RUST, "--surfaceprop", "metal", "--mass", "600"],
    "tire_stack": ["--texture", "keep", "--surfaceprop", "rubbertire"],
    "flag_pole": [*RUST, "--texture-size", "256", "--surfaceprop", "metal",
                  *panel("kart_panel", "flag_chequered", "flag_team", "flag_marshal")],
    "banner_line": [*DIRT, "--surfaceprop", "metal"],
    "billboard": [*RUST, "--surfaceprop", "metal", "--mass", "800", *panel("kart_panel", *SPONSORS)],
    "floodlight_tower": [*RUST, "--surfaceprop", "metal", "--mass", "800"],
    "gantry_wide": [*RUST, *BIG, "--surfaceprop", "metal", "--mass", "3000",
                    *(o for i, s in enumerate(SPONSORS) for o in panel("kart_panel_%d" % i, s))],
    "camera_tower": [*RUST, "--surfaceprop", "metal", "--mass", "800"],
    "traffic_cone": [*DIRT, "--texture-size", "256", "--surfaceprop", "rubber", "--mass", "5"],
}

# imported as they are: file in the asset cache, import_model.py options
DIRECT = {
    "jersey_barrier": ("polyhaven-concrete-road-barrier/files/concrete_road_barrier_1k.gltf",
                       ["--size", "64", "--axis", "x", "--yaw", "0", "--triangles", "900", "--surfaceprop", "concrete",
                        "--mass", "2000"]),
    "boulder_large": ("polyhaven-boulder-01/files/boulder_01_1k.gltf",
                      ["--size", "96", "--triangles", "1800", "--surfaceprop", "rock", "--mass", "8000"]),
    "boulder_small": ("polyhaven-namaqualand-boulder-03/files/namaqualand_boulder_03_1k.gltf",
                      ["--size", "48", "--triangles", "1000", "--surfaceprop", "rock", "--mass", "2000"]),
}


def run(cmd, show):
    """Run cmd quietly; print the lines with `show` in them, or the end of the log when it fails."""
    p = subprocess.run([str(c) for c in cmd], cwd=REPO, text=True, errors="replace", stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT)
    lines = p.stdout.splitlines()
    if p.returncode:
        raise RuntimeError("%s failed:\n%s" % (cmd[0], "\n".join(lines[-25:])))
    for line in lines:
        if any(s in line for s in show):
            print(line.strip(), flush=True)


def build(name, assembled):
    if name in ASSEMBLED:
        run(["blender", "-b", "-P", HERE / "prepare.py", "--", CACHE, assembled, name], [])
        source, options = assembled / (name + ".glb"), ["--scale", "1", "--yaw", "0", "--origin", "keep",
                                                        *ASSEMBLED[name]]
    else:
        source, options = CACHE / DIRECT[name][0], DIRECT[name][1]
    run(["blender", "-b", "-P", REPO / "tools/blender/import_model.py", "--", source, name, "--out", HERE / name,
         *options], ["imported ", "warning: "])


def compile_model(name):
    run([REPO / "tools/wine/studiomdl.sh", HERE / name / (name + ".qc")], ["WARNING", "ERROR", "convex sub-parts"])
    print("compiled models/kart/props/%s.mdl" % name, flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("props", nargs="*", metavar="prop")
    ap.add_argument("--no-compile", action="store_true", help="stop before studiomdl")
    a = ap.parse_args()
    known = [*ASSEMBLED, *DIRECT]
    unknown = [p for p in a.props if p not in known]
    if unknown:
        ap.error("unknown prop %s; there are %s" % (", ".join(unknown), ", ".join(known)))
    props = a.props or known
    try:
        run([REPO / "tools/venv/bin/python", HERE / "make_panels.py"], [])
        with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(4) as pool:
            for job in [pool.submit(build, p, Path(tmp)) for p in props]:
                job.result()
        with ThreadPoolExecutor(4) as pool:
            for job in [pool.submit(compile_model, p) for p in props if not a.no_compile]:
                job.result()
    except RuntimeError as e:
        sys.exit(str(e))


if __name__ == "__main__":
    main()
