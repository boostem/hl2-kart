#!/usr/bin/env python3
"""Build the track materials in game/mod_hl2mp/materials/kart/world/ (see docs/dressing-kit.md).

usage: build_world.py [--game-dir DIR]

Run with tools/venv/bin/python, after `tools/assets/fetch.py --all` has put the CC0 sets of
assets_src/third_party/manifest.json in the asset cache. The photo materials go through tools/pbr2source.py;
the kerb and the painted overlays are drawn here; the wet asphalt, the blends and the fence have their VMTs
written here. The output only depends on the downloaded sets and this file.
"""
import argparse
import random
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/assets"))
import fetch  # noqa: E402
import img2vtf  # noqa: E402
import pbr2source  # noqa: E402

DIR = "kart/world"
FLAG_CLAMP = img2vtf.FLAG_CLAMPS | img2vtf.FLAG_CLAMPT

# material: (ambientCG set, $surfaceprop, normal map size, $envmaptint or None for no reflections)
PHOTO = {
    "asphalt_clean": ("asphalt025c", "concrete", 1024, None),
    "asphalt_worn": ("asphalt026c", "concrete", 1024, None),
    "concrete_wall": ("concrete034", "concrete", 512, None),
    "concrete_slab": ("concrete031", "concrete", 512, None),
    "concrete_stained": ("concrete036", "concrete", 512, None),
    "grass": ("grass004", "grass", 512, None),
    "dirt": ("ground048", "dirt", 512, None),
    "gravel": ("gravel022", "gravel", 512, None),
    "cliff_rock": ("rock030", "rock", 512, None),
    "metal_painted": ("paintedmetal006", "metal", 512, "[ .12 .12 .12 ]"),
    "metal_rusty": ("rust004", "metal", 512, None),
}


# Brightness of the colour map where the scan's own reads wrong under Source's lighting.
GAIN = {"asphalt_clean": 1.5, "asphalt_worn": 1.45, "concrete_wall": 0.85}


def staged(folder, gain, tmp):
    """The set in folder, or a copy of it with the colour map brightened by gain."""
    if gain == 1:
        return folder
    out = Path(tmp) / "set"
    shutil.rmtree(out, ignore_errors=True)
    shutil.copytree(folder, out)
    colour = pbr2source.find_maps(out)["color"]
    img = Image.open(colour).convert("RGB").point(lambda v: min(255, round(v * gain)))
    colour.unlink()
    img.save(colour.with_suffix(".png"))
    return out


def set_dir(name):
    folder = fetch.cache_root() / f"ambientcg-{name}" / "files"
    if not folder.is_dir():
        sys.exit(f"{folder} is missing: run tools/assets/fetch.py ambientcg-{name}")
    return folder


def vmt(game_dir, name, shader, pairs):
    path = game_dir / "game/mod_hl2mp/materials" / DIR / f"{name}.vmt"
    path.parent.mkdir(parents=True, exist_ok=True)
    pairs = [*pairs, ("%keywords", "kart,world")]
    path.write_text("\n".join([f'"{shader}"', "{", *(f'\t"{k}" "{v}"' for k, v in pairs), "}"]) + "\n")


def noise(size, cells, seed):
    """A greyscale image of smooth noise that tiles, with cells = (across, down) random values."""
    rng = random.Random(seed)
    w, h = cells
    grid = Image.frombytes("L", cells, bytes(rng.randrange(256) for _ in range(w * h)))
    tiled = Image.new("L", (w * 3, h * 3))
    for x in range(3):
        for y in range(3):
            tiled.paste(grid, (x * w, y * h))
    big = tiled.resize((size[0] * 3, size[1] * 3), Image.BICUBIC)
    return big.crop((size[0], size[1], size[0] * 2, size[1] * 2))


def mix(size, seed, *octaves):
    """Noise of several octaves, each (cell size in pixels, weight)."""
    out = Image.new("L", size, 0)
    total = 0
    for i, (cell, weight) in enumerate(octaves):
        total += weight
        layer = noise(size, (max(1, size[0] // cell), max(1, size[1] // cell)), seed + i)
        out = Image.blend(out, layer, weight / total)
    return out


def threshold(img, level, softness=12):
    """White where img is above level, with a soft edge."""
    return img.point(lambda v: max(0, min(255, (v - level) * 255 // softness + 128)))


def shade(img, grain, strength):
    """Darken and lighten img by a grain image around its middle grey."""
    lut = grain.point(lambda v: int(128 + (v - 128) * strength))
    return ImageChops.add(img, Image.merge("RGB", (lut, lut, lut)), 1.0, -128)


def normal_map(height, strength):
    """DirectX normal map (green down) of a tiling height image."""
    def slope(dx, dy):
        return ImageChops.subtract(ImageChops.offset(height, dx, dy), ImageChops.offset(height, -dx, -dy),
                                   1.0 / strength, 128)
    return Image.merge("RGB", (slope(1, 0), slope(0, 1), Image.new("L", height.size, 255)))


def kerb():
    """Four 256 px blocks, red and white in turn: one block is 64 units at Hammer's 0.25 scale."""
    size = (1024, 256)
    img = Image.new("RGB", size, (206, 201, 190))
    draw = ImageDraw.Draw(img)
    for x in (0, 512):
        draw.rectangle((x, 0, x + 255, size[1]), fill=(166, 40, 34))
    grain = mix(size, 100, (32, 1), (8, 1), (2, 1))
    # Paint worn through to the concrete, and rubber left along the kerb.
    worn = threshold(mix(size, 110, (64, 2), (16, 1), (4, 1)), 162)
    img = Image.composite(Image.new("RGB", size, (128, 122, 112)), img, worn)
    rubber = noise(size, (6, 24), 120).point(lambda v: max(0, v - 150))
    img = Image.composite(Image.new("RGB", size, (34, 32, 30)), img, rubber)
    img = shade(img, grain, 0.5)

    height = Image.blend(mix(size, 130, (8, 1), (2, 1)), worn.point(lambda v: 255 - v), 0.25)
    joints = ImageDraw.Draw(height)
    for x in range(0, size[0] + 1, 256):
        joints.rectangle((x - 3, 0, x + 2, size[1]), fill=0)
    seams = ImageDraw.Draw(img)
    for x in range(0, size[0] + 1, 256):
        seams.rectangle((x - 2, 0, x + 1, size[1]), fill=(70, 64, 58))
    return img, normal_map(height, 1.0)


def paint(mask, colour, seed, wear=178):
    """Road paint in the shape of mask: ragged edges, chips and dirt, as RGBA."""
    size = mask.size
    ragged = ImageChops.add(mask, mix(size, seed, (8, 1), (4, 1)), 1.0, -128)
    alpha = threshold(ImageChops.multiply(ragged, mask.point(lambda v: 255 if v else 0)), 90, 24)
    chips = threshold(mix(size, seed + 10, (64, 1), (16, 1), (4, 1)), wear, 16)
    alpha = ImageChops.subtract(alpha, chips)
    alpha = ImageChops.multiply(alpha, mix(size, seed + 20, (16, 1), (2, 1)).point(lambda v: 200 + v * 55 // 255))
    # The colour fills the transparent pixels too, so the mip maps don't darken the edges.
    rgb = shade(Image.new("RGB", size, colour), mix(size, seed + 30, (128, 1), (32, 1), (4, 1)), 0.3)
    rgb.putalpha(alpha)
    return rgb


def line(colour, seed, dashed=False):
    """A line along U, the paint 48 px of the 64 (12 units wide at 0.25 scale)."""
    mask = Image.new("L", (512, 64), 0)
    ImageDraw.Draw(mask).rectangle((128 if dashed else 0, 8, 383 if dashed else 511, 55), fill=255)
    return paint(mask, colour, seed)


def grid_slot():
    """A starting box open to the back: the front bar at the top of the image, and two sides."""
    mask = Image.new("L", (512, 512), 0)
    draw = ImageDraw.Draw(mask)
    draw.rectangle((40, 40, 471, 87), fill=255)
    draw.rectangle((40, 40, 87, 255), fill=255)
    draw.rectangle((424, 40, 471, 255), fill=255)
    return paint(mask, (222, 218, 206), 300)


def chequer():
    """Two rows of 8 squares, each 128 px (32 units at 0.25 scale), worn like the other paint."""
    size = (1024, 256)
    squares = Image.new("RGB", size, (30, 29, 28))
    draw = ImageDraw.Draw(squares)
    for x in range(8):
        for y in range(2):
            if (x + y) % 2 == 0:
                draw.rectangle((x * 128, y * 128, x * 128 + 127, y * 128 + 127), fill=(222, 218, 206))
    out = shade(squares, mix(size, 400, (64, 1), (8, 1), (2, 1)), 0.35)
    chips = threshold(mix(size, 410, (64, 1), (16, 1), (4, 1)), 172, 16)
    out.putalpha(ImageChops.subtract(Image.new("L", size, 245), chips))
    return out


def wet_normal():
    """The clean asphalt's normals, flat where water stands; alpha is how much each pixel reflects."""
    maps = pbr2source.find_maps(set_dir("asphalt025c"))
    size = (512, 512)
    r, g, b = pbr2source.open_map(maps["normal_dx"], "RGB", size).split()
    water = threshold(mix(size, 500, (192, 2), (64, 1), (16, 0.3)), 128, 48)
    flat = Image.new("RGB", size, (128, 128, 255))
    rgb = Image.composite(flat, Image.merge("RGB", (r, g, b)), water)
    rgb.putalpha(water.point(lambda v: 50 + v * 190 // 255))
    return rgb


def fence():
    """The chain link's colour with its opacity map as alpha."""
    files = {f.stem.rsplit("_", 1)[-1]: f for f in set_dir("fence006").iterdir()}
    img = pbr2source.open_map(files["Color"], "RGB", (512, 512))
    alpha = pbr2source.open_map(files["Opacity"], "L", (512, 512))
    # Thicken the wires a little, or the alpha test drops them in the smaller mip maps.
    img.putalpha(alpha.point(lambda v: min(255, v * 3 // 2)))
    return img


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game-dir", type=Path, default=ROOT, help=argparse.SUPPRESS)
    a = ap.parse_args()
    img2vtf.REPO = a.game_dir

    for name, (source, surface, normal_size, tint) in PHOTO.items():
        with tempfile.TemporaryDirectory() as tmp:
            folder = staged(set_dir(source), GAIN.get(name, 1), tmp)
            cmd = [sys.executable, str(ROOT / "tools/pbr2source.py"), str(folder), f"{DIR}/{name}",
                   "--surfaceprop", surface, "--normal-max-size", str(normal_size), "--game-dir", str(a.game_dir)]
            if tint:
                cmd.append("--shiny")
            subprocess.run(cmd, check=True)
        if tint:
            path = a.game_dir / "game/mod_hl2mp/materials" / DIR / f"{name}.vmt"
            path.write_text(path.read_text().replace('\t"$surfaceprop"', f'\t"$envmaptint" "{tint}"\n\t"$surfaceprop"'))

    def texture(name, img, flags=0):
        pbr2source.write_texture(f"{DIR}/{name}", img.convert("RGBA"), flags)

    colour, normal = kerb()
    texture("kerb_red_white", colour)
    texture("kerb_red_white_normal", normal, img2vtf.FLAG_NORMAL)
    vmt(a.game_dir, "kerb_red_white", "LightmappedGeneric", [
        ("$basetexture", f"{DIR}/kerb_red_white"), ("$bumpmap", f"{DIR}/kerb_red_white_normal"),
        ("$surfaceprop", "concrete")])

    overlays = {
        "line_white": (line((222, 218, 206), 200), 0),
        "line_yellow": (line((214, 164, 36), 220), 0),
        "line_dashed": (line((222, 218, 206), 240, dashed=True), 0),
        "grid_slot": (grid_slot(), FLAG_CLAMP),
        "finish_chequer": (chequer(), 0),
    }
    for name, (img, flags) in overlays.items():
        texture(name, img, flags)
        vmt(a.game_dir, name, "LightmappedGeneric", [
            ("$basetexture", f"{DIR}/{name}"), ("$translucent", "1"), ("$decal", "1"), ("$vertexalpha", "1"),
            ("$surfaceprop", "concrete")])

    texture("asphalt_wet_normal", wet_normal(), img2vtf.FLAG_NORMAL)
    vmt(a.game_dir, "asphalt_wet", "LightmappedGeneric", [
        ("$basetexture", f"{DIR}/asphalt_clean"), ("$bumpmap", f"{DIR}/asphalt_wet_normal"),
        ("$color", "[ .5 .52 .56 ]"), ("$envmap", "env_cubemap"), ("$normalmapalphaenvmapmask", "1"),
        ("$envmaptint", "[ .5 .52 .55 ]"), ("$fresnelreflection", "0.3"), ("$surfaceprop", "concrete")])

    # Displacement blends: the first texture at vertex alpha 0, the second at 255. No textures of their own.
    for name, first, second in (("blend_grass_dirt", "grass", "dirt"), ("blend_rock_grass", "cliff_rock", "grass")):
        vmt(a.game_dir, name, "WorldVertexTransition", [
            ("$basetexture", f"{DIR}/{first}"), ("$bumpmap", f"{DIR}/{first}_normal"),
            ("$basetexture2", f"{DIR}/{second}"), ("$bumpmap2", f"{DIR}/{second}_normal"),
            ("$surfaceprop", PHOTO[first][1]), ("$surfaceprop2", PHOTO[second][1])])

    texture("chainlink", fence())
    vmt(a.game_dir, "chainlink", "LightmappedGeneric", [
        ("$basetexture", f"{DIR}/chainlink"), ("$alphatest", "1"), ("$alphatestreference", "0.35"),
        ("$allowalphatocoverage", "1"), ("$nocull", "1"), ("%compilepassbullets", "1"),
        ("$surfaceprop", "chainlink")])


if __name__ == "__main__":
    sys.exit(main())
