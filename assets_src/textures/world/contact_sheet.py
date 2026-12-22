#!/usr/bin/env python3
"""Draw docs/images/track-materials.jpg: every material of materials/kart/world/ tiled 2x2.

usage: contact_sheet.py [out.jpg]

Run with tools/venv/bin/python. It reads the VMTs and the VTFs as committed, so it shows what ships. Blends
fade from the first texture to the second, $color is applied, and overlays lie on the clean asphalt. It does
not light anything: normal maps and reflections are not shown.
"""
import re
import struct
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[3]
MATERIALS = ROOT / "game/mod_hl2mp/materials"
TILE, LABEL, GAP, COLUMNS = 384, 26, 8, 4


def read_vtf(path):
    """The largest mip of a DXT1 or DXT5 VTF (the last data in the file), and its size."""
    data = path.read_bytes()
    w, h = struct.unpack_from("<HH", data, 16)
    fmt = struct.unpack_from("<i", data, 52)[0]
    block, bcn = (8, 1) if fmt == 13 else (16, 3)
    length = (w + 3) // 4 * ((h + 3) // 4) * block
    return Image.frombytes("RGBA", (w, h), data[-length:], "bcn", bcn)


def read_vmt(path):
    return {k.lower(): v for k, v in re.findall(r'"([$%]\w+)"\s+"([^"]*)"', path.read_text())}


def preview(vmt):
    keys = read_vmt(vmt)
    img = read_vtf(MATERIALS / (keys["$basetexture"] + ".vtf"))
    if "$basetexture2" in keys:
        second = read_vtf(MATERIALS / (keys["$basetexture2"] + ".vtf")).resize(img.size)
        ramp = Image.linear_gradient("L").rotate(90).resize(img.size)
        # The fade spans the two tiles, so blend after tiling.
        img, second = tile(img), tile(second)
        return Image.composite(second, img, ramp.resize(img.size)).convert("RGB")
    if "$color" in keys:
        tint = [float(v) for v in keys["$color"].strip("[] ").split()]
        img = Image.merge("RGBA", [c.point(lambda v, t=t: int(v * t)) for c, t in zip(img.split(), [*tint, 1])])
    img = tile(img)
    if "$translucent" in keys or "$alphatest" in keys:
        if "$alphatest" in keys:
            img.putalpha(img.getchannel("A").point(lambda v: 255 if v >= 90 else 0))
            back = Image.new("RGBA", img.size, (116, 138, 160, 255))
        else:
            road = tile(read_vtf(MATERIALS / "kart/world/asphalt_clean.vtf"))
            back = road.resize(img.size)
        back.alpha_composite(img)
        img = back
    return img.convert("RGB")


def tile(img):
    out = Image.new("RGBA", (img.width * 2, img.height * 2))
    for x in range(2):
        for y in range(2):
            out.paste(img, (x * img.width, y * img.height))
    return out


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "docs/images/track-materials.jpg"
    vmts = sorted((MATERIALS / "kart/world").glob("*.vmt"))
    rows = (len(vmts) + COLUMNS - 1) // COLUMNS
    sheet = Image.new("RGB", (COLUMNS * (TILE + GAP) + GAP, rows * (TILE + LABEL + GAP) + GAP), (32, 32, 34))
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.load_default(18)
    for i, vmt in enumerate(vmts):
        x = GAP + (i % COLUMNS) * (TILE + GAP)
        y = GAP + (i // COLUMNS) * (TILE + LABEL + GAP)
        img = preview(vmt)
        img.thumbnail((TILE, TILE), Image.LANCZOS)
        draw.text((x + 2, y + 2), vmt.stem, fill=(235, 235, 235), font=font)
        sheet.paste(img, (x, y + LABEL + (TILE - img.height) // 2))
    sheet.save(out, quality=88)
    print(f"wrote {out} ({sheet.width}x{sheet.height}, {len(vmts)} materials)")


if __name__ == "__main__":
    sys.exit(main())
