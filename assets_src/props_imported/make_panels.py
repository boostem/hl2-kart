#!/usr/bin/env python3
"""Draw the boards and flags of the imported props into panels/: three made-up sponsors, the pit board and the flags.

    tools/venv/bin/python assets_src/props_imported/make_panels.py

All original; the sponsors don't exist. The letters are Lilita One, which the mod ships (see CREDITS.md).
"""
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
FONT = HERE.parent.parent / "game/mod_hl2mp/resource/LilitaOne-Regular.ttf"
SCALE = 2  # drawn at twice the size, then scaled down

CREAM, INK = (226, 216, 190), (28, 27, 25)
RED, YELLOW, BLUE, GREEN = (150, 34, 24), (214, 160, 34), (32, 74, 98), (52, 84, 52)


def text(d, xy, body, size, fill, width=None, shadow=None):
    """Centred on xy, made smaller until it is at most width wide."""
    font = ImageFont.truetype(str(FONT), size)
    while width and d.textlength(body, font=font) > width:
        size -= 2
        font = ImageFont.truetype(str(FONT), size)
    if shadow:
        d.text((xy[0] + size // 16, xy[1] + size // 16), body, font=font, fill=shadow, anchor="mm")
    d.text(xy, body, font=font, fill=fill, anchor="mm")


def rustline(w, h):
    img = Image.new("RGB", (w, h), YELLOW)
    d = ImageDraw.Draw(img)
    d.rectangle((0, h * 0.72, w, h), fill=INK)
    x, y, r = w * 0.15, h * 0.42, h * 0.17  # an oil drop
    d.ellipse((x - r, y - r, x + r, y + r), fill=RED)
    d.polygon([(x - r * 0.93, y - r * 0.36), (x, y - r * 2), (x + r * 0.93, y - r * 0.36)], fill=RED)
    d.ellipse((x - r * 0.55, y - r * 0.1, x - r * 0.15, y + r * 0.5), fill=CREAM)
    text(d, (w * 0.61, h * 0.36), "RUSTLINE", int(h * 0.42), INK, w * 0.68)
    text(d, (w * 0.5, h * 0.86), "MOTOR OIL  -  KEEPS IT TURNING", int(h * 0.15), YELLOW, w * 0.9)
    return img


def lumpys(w, h):
    img = Image.new("RGB", (w, h), RED)
    d = ImageDraw.Draw(img)
    x, y, r = w * 0.2, h * 0.5, h * 0.38  # a tyre with a bump
    d.ellipse((x + r * 0.4, y - r * 1.1, x + r * 1.15, y - r * 0.35), fill=INK)
    d.ellipse((x - r, y - r, x + r, y + r), fill=INK)
    d.ellipse((x - r * 0.52, y - r * 0.52, x + r * 0.52, y + r * 0.52), fill=CREAM)
    d.ellipse((x - r * 0.16, y - r * 0.16, x + r * 0.16, y + r * 0.16), fill=INK)
    text(d, (w * 0.68, h * 0.3), "LUMPY'S", int(h * 0.36), CREAM, w * 0.56, INK)
    text(d, (w * 0.68, h * 0.62), "TYRES", int(h * 0.3), YELLOW, w * 0.56, INK)
    text(d, (w * 0.68, h * 0.86), "ROUND ON MOST SIDES", int(h * 0.12), CREAM, w * 0.56)
    return img


def spillway(w, h):
    img = Image.new("RGB", (w, h), BLUE)
    d = ImageDraw.Draw(img)
    for i in range(3):  # water running down the board
        y = h * (0.66 + 0.11 * i)
        points = [(w * k / 24, y + h * 0.035 * (1 if (k + i) % 2 else -1)) for k in range(25)]
        d.line(points, fill=[(92, 142, 150), (120, 168, 170), CREAM][i], width=int(h * 0.05), joint="curve")
    d.rounded_rectangle((w * 0.07, h * 0.12, w * 0.2, h * 0.58), radius=int(h * 0.05), fill=CREAM)  # a can
    d.rectangle((w * 0.07, h * 0.26, w * 0.2, h * 0.44), fill=RED)
    text(d, (w * 0.6, h * 0.24), "SPILLWAY", int(h * 0.34), CREAM, w * 0.7, INK)
    text(d, (w * 0.6, h * 0.51), "SODA - NOW WITH LESS SILT", int(h * 0.14), YELLOW, w * 0.7)
    return img


def pit(w, h):
    img = Image.new("RGB", (w, h), INK)
    d = ImageDraw.Draw(img)
    text(d, (w * 0.5, h * 0.5), "SCRAPYARD GP  -  PITS", int(h * 0.8), CREAM, w * 0.66)
    for x0 in (0, w * 0.88):
        for i in range(3):
            for j in range(3):
                if (i + j) % 2 == 0:
                    d.rectangle((x0 + i * w * 0.04, j * h / 3, x0 + (i + 1) * w * 0.04, (j + 1) * h / 3), fill=CREAM)
    return img


def chequered(w, h):
    img = Image.new("RGB", (w, h), CREAM)
    d = ImageDraw.Draw(img)
    for i in range(6):
        for j in range(4):
            if (i + j) % 2:
                d.rectangle((i * w / 6, j * h / 4, (i + 1) * w / 6, (j + 1) * h / 4), fill=INK)
    return img


def team(w, h):
    img = Image.new("RGB", (w, h), RED)
    d = ImageDraw.Draw(img)
    d.rectangle((0, h * 0.72, w, h), fill=CREAM)
    text(d, (w * 0.5, h * 0.37), "SCRAPYARD GP", int(h * 0.4), CREAM, w * 0.88, INK)
    return img


def marshal(w, h):
    img = Image.new("RGB", (w, h), YELLOW)
    ImageDraw.Draw(img).rectangle((0, h * 0.42, w, h * 0.58), fill=GREEN)
    return img


def noise(size, cell, sigma):
    """Smooth grey noise with features of about `cell` pixels, seeded (Image.effect_noise is not)."""
    w, h = max(2, size[0] // cell + 1), max(2, size[1] // cell + 1)
    img = Image.new("L", (w, h))
    img.putdata([max(0, min(255, round(random.gauss(128, sigma)))) for _ in range(w * h)])
    return img.resize(size, Image.BICUBIC)


def wear(img, board):
    """Fade, dirt and, on a board, chipped paint with rust under it."""
    size = img.size
    dirt = ImageChops.multiply(noise(size, 40, 50), noise(size, 6, 40))
    img = Image.composite(img, Image.new("RGB", size, (74, 62, 48)), dirt.point(lambda v: min(255, 150 + v)))
    if board:
        chips = ImageChops.add(noise(size, 14, 55), noise(size, 3, 45), 2)
        mask = chips.point(lambda v: 255 if v > 192 else 0).filter(ImageFilter.GaussianBlur(0.6))
        img = Image.composite(Image.new("RGB", size, (96, 56, 34)), img, mask)
    return img


PANELS = {  # name: (draw, width, height, board)
    "sponsor_rustline": (rustline, 512, 256, True),
    "sponsor_lumpys": (lumpys, 512, 256, True),
    "sponsor_spillway": (spillway, 512, 256, True),
    "pit_board": (pit, 512, 64, True),
    "flag_chequered": (chequered, 256, 128, False),
    "flag_team": (team, 256, 128, False),
    "flag_marshal": (marshal, 256, 128, False),
}


def main():
    out = HERE / "panels"
    out.mkdir(exist_ok=True)
    for name, (draw, w, h, board) in PANELS.items():
        random.seed(name)
        img = draw(w * SCALE, h * SCALE).resize((w, h), Image.LANCZOS)
        wear(img, board).save(out / (name + ".png"))
        print("wrote", name)


if __name__ == "__main__":
    main()
