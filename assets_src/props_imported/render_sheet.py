#!/usr/bin/env python3
"""Render every imported prop (3q view) into one sheet, docs/images/trackside-props.jpg. Needs ImageMagick.

    assets_src/props_imported/render_sheet.py [--phys] [--view front|side|3q|scale] [--out sheet.jpg] [prop ...]

--phys shows the collision meshes instead. A prop with skins is shown with skin 0.
"""
import argparse
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("props", nargs="*", metavar="prop")
    ap.add_argument("--phys", action="store_true")
    ap.add_argument("--view", default="3q", choices=["front", "side", "3q", "scale"])
    ap.add_argument("--out", default=str(REPO / "docs/images/trackside-props.jpg"))
    a = ap.parse_args()
    props = a.props or sorted(p.stem for p in HERE.glob("*/*.qc"))
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(4) as pool:
        def render(p):
            smd = HERE / p / (p + ("_phys.smd" if a.phys else ".smd"))
            subprocess.run(["blender", "-b", "-P", str(REPO / "tools/blender/render_model.py"), "--", "--smd", str(smd),
                            "--out", "%s/%s" % (tmp, p), *([] if a.phys else [
                                "--texture-dir", str(HERE / p), "--texture-dir", str(HERE / "panels")])],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        list(pool.map(render, props))
        tiles = []
        for p in props:  # cut the empty surroundings off
            png = "%s/%s/%s.png" % (tmp, p, a.view)
            subprocess.run(["magick", png, "-fuzz", "8%", "-trim", "+repage", "-resize", "360x360", png], check=True)
            tiles += ["-label", p, png]
        subprocess.run(["magick", "montage", *tiles, "-geometry", "380x380+4+4", "-tile", "5x",
                        "-background", "#aeb0b2", "-quality", "88", a.out], check=True)


if __name__ == "__main__":
    main()
