#!/usr/bin/env python3
"""Draw the mock of the race HUD described in docs/hud-style.md.

    tools/setup_venv.sh                 # once, for Pillow
    tools/venv/bin/python tools/hud_mock.py

Writes docs/images/hud-mock-{16x9,21x9,4x3}.png over a drawn flat background (no Valve art), with the fonts the mod
ships. --background FILE draws over an image of your own instead (scaled and cropped to each aspect), and --guides adds
each element's box and the screen margin.

All layout numbers are in the engine's proportional units: 480 units are the screen height at any resolution, as in
scripts/HudLayout.res. Every element is checked: what it draws stays inside its box, and no two boxes overlap. The
script fails otherwise, at any of the three aspects.
"""
import argparse
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parents[1]
RESOURCE = ROOT / "game/mod_hl2mp/resource"
DISPLAY = RESOURCE / "LilitaOne-Regular.ttf"
TEXT = RESOURCE / "PT_Sans-Narrow-Web-Bold.ttf"

# The palette. Nothing on the HUD uses another colour (minimap dots take the karts' own colours).
INK = (16, 20, 28)
WHITE = (255, 255, 255)
AMBER = (255, 176, 0)
BLUE = (70, 180, 255)
MAGENTA = (255, 60, 180)
PANEL_ALPHA = 153  # ink panels: 60%
EMPTY_BAR = tuple(round(i + (w - i) * 0.25) for i, w in zip(INK, WHITE))  # white at 25% over ink

ASPECTS = {"16x9": (16, 9), "21x9": (64, 27), "4x3": (4, 3)}  # "21:9" screens are 2560x1080

MARGIN = 16

# name: (horizontal anchor, x, vertical anchor, y, wide, tall). x and y are read as in HudLayout.res: "l" from the
# left, "r" back from the right, "c" from the centre; "t" from the top, "b" back from the bottom.
LAYOUT = {
    "item": ("l", 16, "t", 16, 96, 82),
    "lap": ("r", 160, "t", 16, 144, 40),
    "timer": ("r", 160, "t", 60, 144, 78),
    "minimap": ("r", 136, "c", -60, 120, 120),
    "position": ("l", 16, "b", 112, 176, 112),
    "speedo": ("r", 184, "b", 120, 168, 104),
    "banner": ("c", -160, "t", 64, 320, 128),
    "wrongway": ("c", -160, "c", -24, 320, 48),
    "incoming": ("c", -110, "b", 52, 220, 36),
}


class Element:
    """One element's box and drawing calls, all in units from the box's top left."""

    def __init__(self, hud, name):
        self.hud = hud
        self.name = name
        hx, x, vy, y, wide, tall = LAYOUT[name]
        screen_wide = hud.image.width / hud.scale
        self.x = {"l": x, "r": screen_wide - x, "c": screen_wide / 2 + x}[hx]
        self.y = {"t": y, "b": 480 - y, "c": 240 + y}[vy]
        self.wide, self.tall = wide, tall
        self.drawn = None  # union of everything drawn, in pixels

    def px(self, x, y):
        return round((self.x + x) * self.hud.scale), round((self.y + y) * self.hud.scale)

    def rect(self, x, y, wide, tall):
        return (*self.px(x, y), *self.px(x + wide, y + tall))

    def note(self, box):
        if box is None:
            return
        if self.drawn is None:
            self.drawn = list(box)
        else:
            d = self.drawn
            self.drawn = [min(d[0], box[0]), min(d[1], box[1]), max(d[2], box[2]), max(d[3], box[3])]

    def layer(self, draw_call):
        """Draws on a transparent layer, so translucent fills blend, and records its extent."""
        layer = Image.new("RGBA", self.hud.image.size, (0, 0, 0, 0))
        draw_call(ImageDraw.Draw(layer))
        self.note(layer.getbbox())
        self.hud.image.alpha_composite(layer)

    # Text. "tall" is the VGUI font tall: the height of the line cell, ascent plus descent.

    def font(self, face, tall):
        ascent, descent = ImageFont.truetype(str(face), 1000).getmetrics()
        return ImageFont.truetype(str(face), round(tall * self.hud.scale * 1000 / (ascent + descent)))

    def outline(self, tall):
        """The outline rule: 0.4% of the screen height on large text, 0.25% on small."""
        return max(1, round(self.hud.image.height * (0.004 if tall >= 32 else 0.0025)))

    def width(self, face, tall, text):
        return self.font(face, tall).getlength(text) / self.hud.scale

    def ascent(self, face, tall):
        return self.font(face, tall).getmetrics()[0] / self.hud.scale

    def text(self, x, y, face, tall, text, colour=WHITE, align="l"):
        """Outlined text with its line cell's top at y. Returns its advance width in units."""
        wide = self.width(face, tall, text)
        x -= {"l": 0, "c": wide / 2, "r": wide}[align]
        font, stroke = self.font(face, tall), self.outline(tall)
        self.layer(lambda d: d.text(self.px(x, y), text, font=font, fill=colour, stroke_width=stroke, stroke_fill=INK))
        return wide

    def on_baseline(self, x, baseline, face, tall, text, colour=WHITE, align="l"):
        return self.text(x, baseline - self.ascent(face, tall), face, tall, text, colour, align)

    def digits(self, right, y, face, tall, text, colour=WHITE):
        """Right-aligned number in cells as wide as the widest digit, so it doesn't jitter as it changes."""
        cell = max(self.width(face, tall, d) for d in "0123456789")
        for i, char in enumerate(reversed(text)):
            self.text(right - cell * (i + 0.5), y, face, tall, char, colour, "c")
        return cell * len(text)

    # Shapes, each with the same ink outline as the text.

    def panel(self, x, y, wide, tall, frame=None):
        box = self.rect(x, y, wide, tall)
        radius = round(4 * self.hud.scale)
        self.layer(lambda d: d.rounded_rectangle(box, radius, fill=(*INK, PANEL_ALPHA)))
        if frame:
            line = max(2, round(2 * self.hud.scale))
            self.layer(lambda d: d.rounded_rectangle(box, radius, outline=frame, width=line))

    def bar(self, x, y, wide, tall, fraction, colour, ticks=()):
        stroke = self.outline(tall)
        x0, y0, x1, y1 = self.rect(x, y, wide, tall)
        self.layer(lambda d: d.rectangle((x0 - stroke, y0 - stroke, x1 + stroke, y1 + stroke), fill=INK))
        self.layer(lambda d: d.rectangle((x0, y0, x1, y1), fill=EMPTY_BAR))
        if fraction > 0:
            self.layer(lambda d: d.rectangle((x0, y0, x0 + round((x1 - x0) * fraction), y1), fill=colour))
        for tick in ticks:
            tx = x0 + round((x1 - x0) * tick)
            self.layer(lambda d: d.rectangle((tx - 1, y0, tx + 1, y1), fill=WHITE))

    def polygon(self, points, colour):
        points = [self.px(*p) for p in points]
        stroke = self.outline(32)
        self.layer(lambda d: d.line(points + points[:2], fill=INK, width=2 * stroke, joint="curve"))
        self.layer(lambda d: d.polygon(points, fill=colour))

    def line(self, points, wide, colour, closed=False):
        points = [self.px(*p) for p in points]
        if closed:
            points += points[:2]
        width = round(wide * self.hud.scale)
        stroke = self.outline(32)
        self.layer(lambda d: d.line(points, fill=INK, width=width + 2 * stroke, joint="curve"))
        self.layer(lambda d: d.line(points, fill=colour, width=width, joint="curve"))

    def dot(self, x, y, radius, colour, ring=None):
        stroke = self.outline(32)
        x0, y0, x1, y1 = self.rect(x - radius, y - radius, 2 * radius, 2 * radius)
        if ring:
            grow = 2 * stroke
            self.layer(lambda d: d.ellipse((x0 - grow, y0 - grow, x1 + grow, y1 + grow), fill=ring))
        self.layer(lambda d: d.ellipse((x0 - stroke, y0 - stroke, x1 + stroke, y1 + stroke), fill=INK))
        self.layer(lambda d: d.ellipse((x0, y0, x1, y1), fill=colour))


# ---------------------------------------------------------------------------------------------------------------------
# The elements, each with sample race state.


def draw_item(e):
    e.panel(0, 0, 64, 64, frame=AMBER)
    # Stand-in icon (the nitro can). The real icons are drawn art in the same palette.
    e.polygon([(22, 18), (42, 18), (42, 54), (22, 54)], BLUE)
    e.polygon([(27, 10), (37, 10), (37, 18), (27, 18)], WHITE)
    e.polygon([(34, 24), (26, 39), (31, 39), (29, 49), (39, 33), (33, 33)], AMBER)
    e.text(61, 40, DISPLAY, 24, "x3", WHITE, "r")
    e.text(0, 66, TEXT, 16, "MOUSE1  USE")


def draw_lap(e):
    baseline = 31
    number = e.on_baseline(e.wide, baseline, DISPLAY, 40, "2/3", WHITE, "r")
    e.on_baseline(e.wide - number - 6, baseline, TEXT, 18, "LAP", AMBER, "r")


def draw_timer(e):
    column = e.width(TEXT, 18, "00:00.000")
    for row, (label, time) in enumerate((("TOTAL", "01:42.318"), ("LAP", "00:38.054"), ("BEST", "00:51.772"))):
        y = row * 18
        e.text(e.wide, y, TEXT, 18, time, WHITE, "r")
        e.text(e.wide - column - 6, y, TEXT, 18, label, AMBER, "r")
    # Split against the best lap, shown for two seconds after crossing the line: ahead blue, behind magenta.
    e.text(e.wide, 54, DISPLAY, 24, "+0.412", MAGENTA, "r")


TRACK = [(20, 94), (14, 60), (24, 26), (48, 12), (68, 28), (62, 50), (78, 62), (100, 40), (108, 66), (100, 100),
         (62, 108), (36, 106)]


def draw_minimap(e):
    e.line(TRACK, 5, WHITE, closed=True)
    e.line([(56, 101), (56, 115)], 3, AMBER)  # finish line
    for x, y, colour in ((22, 40, (230, 60, 50)), (26, 101, (60, 200, 90)), (48, 12, (245, 235, 70)),
                         (65, 44, (150, 90, 220)), (90, 52, (255, 130, 30)), (108, 70, (40, 200, 200)),
                         (100, 99, (240, 240, 240))):
        e.dot(x, y, 3.5, colour)
    e.dot(44, 107, 5, (40, 110, 230), ring=AMBER)  # the local kart


def draw_position(e):
    baseline = e.tall - 16  # the digits' baseline; the box ends at the screen's bottom edge
    number = e.on_baseline(0, baseline, DISPLAY, 112, "3", WHITE)
    cap_top = baseline - 0.7 * e.ascent(DISPLAY, 112)
    e.text(number + 2, cap_top - 0.3 * e.ascent(DISPLAY, 48), DISPLAY, 48, "RD", WHITE)
    e.on_baseline(number + 6, baseline, TEXT, 24, "/ 8", WHITE)


def draw_speedo(e):
    number = e.digits(e.wide, 0, DISPLAY, 48, "118")
    e.on_baseline(e.wide - number - 4, e.ascent(DISPLAY, 48), TEXT, 16, "KM/H", AMBER, "r")
    e.bar(1, 55, e.wide - 2, 8, 0.8, WHITE)
    label = 46
    e.text(0, 68, TEXT, 16, "DRIFT", AMBER)
    e.bar(label, 72, e.wide - label - 1, 8, 0.72, AMBER, ticks=(0.3, 0.63))
    e.text(0, 86, TEXT, 16, "BOOST", BLUE)
    e.bar(label, 90, e.wide - label - 1, 8, 0.45, BLUE)


def draw_banner(e):
    e.text(e.wide / 2, 64 - 24, DISPLAY, 48, "FINAL LAP", AMBER, "c")


def draw_wrongway(e):
    e.text(e.wide / 2, 4, DISPLAY, 40, "WRONG WAY", MAGENTA, "c")
    half = e.width(DISPLAY, 40, "WRONG WAY") / 2
    for x, mirror in ((e.wide / 2 - half - 48, 1), (e.wide / 2 + half + 48, -1)):
        # A U-turn arrow in a 40 unit square: up, over, down to the head.
        e.line([(x + mirror * 8, 40), (x + mirror * 8, 10), (x + mirror * 30, 10), (x + mirror * 30, 26)], 6, MAGENTA)
        e.polygon([(x + mirror * 20, 25), (x + mirror * 40, 25), (x + mirror * 30, 40)], MAGENTA)


def draw_incoming(e):
    text = "SEEKER BEHIND!"
    wide = e.width(DISPLAY, 24, text)
    left = (e.wide - wide - 34) / 2
    e.polygon([(left + 13, 4), (left + 26, 29), (left, 29)], MAGENTA)
    e.text(left + 13, 10, TEXT, 18, "!", WHITE, "c")
    e.text(left + 34, 4, DISPLAY, 24, text, MAGENTA)


ELEMENTS = {
    "item": draw_item,
    "lap": draw_lap,
    "timer": draw_timer,
    "minimap": draw_minimap,
    "position": draw_position,
    "speedo": draw_speedo,
    "banner": draw_banner,
    "wrongway": draw_wrongway,
    "incoming": draw_incoming,
}


# ---------------------------------------------------------------------------------------------------------------------


def flat_background(wide, tall):
    """A deliberately bright scene: white haze at the horizon and pale concrete, the worst case for HUD text."""
    image = Image.new("RGBA", (wide, tall))
    d = ImageDraw.Draw(image)
    horizon = round(tall * 0.46)
    for y in range(horizon):
        t = y / horizon
        d.line([(0, y), (wide, y)], fill=tuple(round(a + (b - a) * t) for a, b in zip((120, 182, 244), (244, 248, 252))))
    d.rectangle((0, horizon, wide, tall), fill=(216, 208, 188))  # pale concrete
    cx = wide / 2
    sun = tall * 0.09
    d.ellipse((wide * 0.82 - sun, tall * 0.1 - sun, wide * 0.82 + sun, tall * 0.1 + sun), fill=(255, 252, 232))
    # Barriers along the horizon.
    block = tall * 0.07
    for i in range(int(wide / block) + 1):
        fill = (232, 232, 232) if i % 2 else (214, 86, 66)
        d.rectangle((i * block, horizon - tall * 0.025, (i + 1) * block, horizon), fill=fill)
    # The road and its kerbs, running into the horizon.
    top, bottom = tall * 0.06, tall * 0.78
    d.polygon([(cx - top, horizon), (cx + top, horizon), (cx + bottom, tall), (cx - bottom, tall)], fill=(130, 132, 138))
    for side in (-1, 1):
        for i in range(10):
            t0, t1 = (i / 10) ** 1.6, ((i + 1) / 10) ** 1.6
            quad = []
            for t, extra in ((t0, 0), (t1, 0), (t1, 0.09), (t0, 0.09)):
                x = cx + side * (top + (bottom - top) * t + tall * extra * t)
                quad.append((x, horizon + (tall - horizon) * t))
            d.polygon(quad, fill=(236, 236, 236) if i % 2 else (210, 70, 56))
    # A plain block of a kart where the player's own would be.
    u = tall / 480
    for dx0, dy0, dx1, dy1, fill in ((-52, 330, -30, 384, (30, 30, 34)), (30, 330, 52, 384, (30, 30, 34)),
                                     (-34, 316, 34, 372, (40, 110, 230)), (-13, 284, 13, 320, (236, 188, 140)),
                                     (-16, 270, 16, 294, (40, 44, 56))):
        d.rounded_rectangle((cx + dx0 * u, dy0 * u, cx + dx1 * u, dy1 * u), 6 * u, fill=fill)
    return image


class Hud:
    def __init__(self, image):
        self.image = image
        self.scale = image.height / 480


def render(aspect, height, background, guides):
    """Returns the mock and the list of layout errors."""
    num, den = ASPECTS[aspect]
    wide = round(height * num / den)
    if background:
        image = ImageOps.fit(Image.open(background).convert("RGBA"), (wide, height))
    else:
        image = flat_background(wide, height)

    hud = Hud(image)
    errors = []
    boxes = {}
    for name, draw in ELEMENTS.items():
        element = Element(hud, name)
        draw(element)
        box = element.rect(0, 0, element.wide, element.tall)
        boxes[name] = box

        slack = element.outline(32) * 2 + 1  # outlines may spill past the box
        x0, y0, x1, y1 = element.drawn
        if x0 < box[0] - slack or y0 < box[1] - slack or x1 > box[2] + slack or y1 > box[3] + slack:
            errors.append(f"{aspect}: {name} draws {tuple(element.drawn)} outside its box {box}")
        if x0 < 0 or y0 < 0 or x1 > wide or y1 > height:
            errors.append(f"{aspect}: {name} draws off screen")

    names = list(boxes)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            p, q = boxes[a], boxes[b]
            if p[0] < q[2] and q[0] < p[2] and p[1] < q[3] and q[1] < p[3]:
                errors.append(f"{aspect}: {a} and {b} overlap")

    if guides:
        d = ImageDraw.Draw(image)
        m = round(MARGIN * hud.scale)
        d.rectangle((m, m, wide - m, height - m), outline=AMBER, width=1)
        for name, box in boxes.items():
            d.rectangle(box, outline=MAGENTA, width=1)
            d.text((box[0] + 2, box[1] + 1), name, fill=MAGENTA)

    return image.convert("RGB"), errors


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--out", type=Path, default=ROOT / "docs/images", help="output directory")
    parser.add_argument("--height", type=int, default=1080, help="screen height in pixels (default 1080)")
    parser.add_argument("--background", type=Path, help="image to draw over instead of the flat scene")
    parser.add_argument("--guides", action="store_true", help="draw element boxes and the margin")
    args = parser.parse_args()

    args.out.mkdir(parents=True, exist_ok=True)
    errors = []
    for aspect in ASPECTS:
        image, found = render(aspect, args.height, args.background, args.guides)
        errors += found
        path = args.out / f"hud-mock-{aspect}.png"
        image.save(path, optimize=True)
        print(f"{path} ({image.width}x{image.height})")

    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
