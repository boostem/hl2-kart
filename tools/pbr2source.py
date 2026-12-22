#!/usr/bin/env python3
"""Turn a PBR texture set (ambientCG or Poly Haven naming) into a Source world material.

usage: pbr2source.py <set dir> <material path> [--blend <second set>] [--shiny] [--surfaceprop NAME]
                     [--max-size N] [--normal-max-size N] [--game-dir DIR]

<material path> is relative to materials/, without extension (e.g. kart/world/asphalt01).
Run with tools/venv/bin/python (see tools/setup_venv.sh).

The maps in <set dir> are recognised by the end of their file name (a resolution like _2k may follow):

  colour (required)    Color, diff, diffuse, col, albedo
  normal (required)    NormalDX or nor_dx; NormalGL or nor_gl (green is flipped)
  roughness            Roughness, rough
  ambient occlusion    AmbientOcclusion, ao

Other files (Displacement, previews, ...) are ignored. It writes <path>.vtf (colour with AO multiplied
in) and <path>_normal.vtf (DirectX normal map, specular mask = inverted roughness in alpha) and <path>.vmt.
--blend adds <path>_blend.vtf and <path>_blend_normal.vtf from a second set and makes the material a
WorldVertexTransition for displacements.
"""
import argparse
import re
import sys
from pathlib import Path

from PIL import Image, ImageChops

import img2vtf

MAX_SIZE_LIMIT = 2048
EXTENSIONS = {".png", ".jpg", ".jpeg", ".tga", ".tif", ".tiff", ".bmp"}
ROLES = {
    "color": "color|diff|diffuse|col|albedo",
    "normal_dx": "normaldx|nor_dx|normal_dx",
    "normal_gl": "normalgl|nor_gl|normal_gl",
    "roughness": "roughness|rough",
    "ao": "ambientocclusion|ao",
}


def find_maps(folder):
    """{role: file} for the texture set in folder. Exits when a required map is missing or ambiguous."""
    folder = Path(folder)
    if not folder.is_dir():
        sys.exit(f"{folder}: not a directory")
    maps = {}
    for f in sorted(folder.iterdir()):
        if f.suffix.lower() not in EXTENSIONS:
            continue
        stem = re.sub(r"[_-]\d+k$", "", f.stem.lower())
        for role, names in ROLES.items():
            if re.search(rf"(^|[_-])({names})$", stem):
                if role in maps:
                    sys.exit(f"{folder}: two {role} maps, {maps[role].name} and {f.name}; keep one")
                maps[role] = f
    if "color" not in maps:
        sys.exit(f"{folder}: no colour map (a file ending in Color or diff)")
    if "normal_dx" not in maps and "normal_gl" not in maps:
        sys.exit(f"{folder}: no normal map (a file ending in NormalDX, NormalGL, nor_dx or nor_gl)")
    return maps


def open_map(path, mode, size=None):
    img = Image.open(path)
    if img.mode.startswith("I"):  # 16-bit greyscale: convert() would clip it to white, so scale it down
        img = img.convert("I").point(lambda v: v * (1 / 256)).convert("L")
    img = img.convert(mode)
    if size and img.size != size:
        img = img.resize(size, Image.LANCZOS)
    return img


def target_size(size, max_size):
    """Power-of-two size no larger than max_size, halving both sides together to keep the shape."""
    w, h = (max(4, img2vtf.pow2_round(d)) for d in size)
    while max(w, h) > max_size:
        w, h = max(4, w // 2), max(4, h // 2)
    return w, h


def convert_set(folder, max_size, normal_max_size):
    """(base, normal, has_roughness) images of one texture set."""
    maps = find_maps(folder)
    color = Image.open(maps["color"])
    size = target_size(color.size, max_size)
    normal_size = target_size(color.size, min(max_size, normal_max_size))

    transparent = color.mode in ("RGBA", "LA", "PA") or "transparency" in color.info
    base = open_map(maps["color"], "RGBA" if transparent else "RGB", size)
    if "ao" in maps:
        ao = open_map(maps["ao"], "L", size)
        shaded = ImageChops.multiply(base.convert("RGB"), ao.convert("RGB"))
        if transparent:
            shaded.putalpha(base.getchannel("A"))
        base = shaded
    else:
        print(f"note: {folder}: no ambient occlusion map")

    # Source wants DirectX normals (green down), so OpenGL ones need green flipped.
    source = "normal_dx" if "normal_dx" in maps else "normal_gl"
    r, g, b = open_map(maps[source], "RGB", normal_size).split()
    if source == "normal_gl":
        g = ImageChops.invert(g)
        print(f"{maps[source].name}: OpenGL normals, green flipped")

    if "roughness" in maps:
        mask = ImageChops.invert(open_map(maps["roughness"], "L", normal_size))
    else:
        mask = Image.new("L", normal_size, 0)
        print(f"note: {folder}: no roughness map, so no reflections from its specular mask")
    return base.convert("RGBA"), Image.merge("RGBA", (r, g, b, mask)), "roughness" in maps


def write_texture(rel, img, flags=0):
    out = img2vtf.REPO / "game/mod_hl2mp/materials" / (rel + ".vtf")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(img2vtf.encode_vtf(img, flags))
    print(f"wrote {out.relative_to(img2vtf.REPO)} ({img.width}x{img.height})")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("set_dir")
    ap.add_argument("path", help="material path relative to materials/, no extension")
    ap.add_argument("--blend", metavar="SECOND_SET", help="second texture set: WorldVertexTransition material")
    ap.add_argument("--shiny", action="store_true", help="reflect env_cubemap, masked by the inverted roughness")
    ap.add_argument("--surfaceprop", default="default")
    ap.add_argument("--max-size", type=int, default=img2vtf.MAX_SIZE,
                    help=f"largest texture side, a power of two up to {MAX_SIZE_LIMIT} (default %(default)s)")
    ap.add_argument("--normal-max-size", type=int, default=MAX_SIZE_LIMIT,
                    help="largest side of the normal map, if it should be smaller than the colour map")
    ap.add_argument("--game-dir", help=argparse.SUPPRESS)
    a = ap.parse_args()
    for option, n in (("--max-size", a.max_size), ("--normal-max-size", a.normal_max_size)):
        if not 4 <= n <= MAX_SIZE_LIMIT or img2vtf.pow2_floor(n) != n:
            ap.error(f"{option} must be a power of two from 4 to {MAX_SIZE_LIMIT}")
    if a.game_dir:
        img2vtf.REPO = Path(a.game_dir)
    path = a.path.strip("/").removesuffix(".vtf").removesuffix(".vmt")

    # Convert both sets before writing anything, so a bad second set leaves no half material behind.
    sets = [("", convert_set(a.set_dir, a.max_size, a.normal_max_size))]
    if a.blend:
        sets.append(("_blend", convert_set(a.blend, a.max_size, a.normal_max_size)))
    if a.shiny and not any(has_roughness for _, (_, _, has_roughness) in sets):
        sys.exit("--shiny needs a roughness map")

    textures = []
    for i, (suffix, (base, normal, _)) in enumerate(sets):
        number = "2" if i else ""
        write_texture(path + suffix, base)
        write_texture(path + suffix + "_normal", normal, img2vtf.FLAG_NORMAL)
        textures += [f'\t"$basetexture{number}" "{path}{suffix}"', f'\t"$bumpmap{number}" "{path}{suffix}_normal"']

    shader = "WorldVertexTransition" if a.blend else "LightmappedGeneric"
    lines = [f'"{shader}"', "{", *textures]
    if a.shiny:
        lines += ['\t"$envmap" "env_cubemap"', '\t"$normalmapalphaenvmapmask" "1"']
        if a.blend:
            # The shader only blends the two specular masks (the normal alphas) when there is a blend
            # modulate texture; without one the first set's mask covers both. Half/half is a plain blend.
            write_texture(path + "_blendmod", Image.new("RGBA", (4, 4), (128, 128, 0, 255)))
            lines.append(f'\t"$blendmodulatetexture" "{path}_blendmod"')
    keywords = ",".join(path.split("/")[:-1]) or path
    lines += [f'\t"$surfaceprop" "{a.surfaceprop}"', f'\t"%keywords" "{keywords}"', "}"]
    img2vtf.write_vmt(path, lines)


if __name__ == "__main__":
    sys.exit(main())
