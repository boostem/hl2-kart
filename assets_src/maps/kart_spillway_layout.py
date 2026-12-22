#!/usr/bin/env python3
"""The layout of kart_spillway as data, with its checks and plots (design: docs/tracks/kart_spillway.md).

usage: python3 assets_src/maps/kart_spillway_layout.py           run the checks, print the report
       python3 assets_src/maps/kart_spillway_layout.py --write   also redraw the images and the doc's tables

The map script (kart_spillway.py) should import CONTROL, SHORTCUT, the feature lists and sample() from here instead of
copying numbers out of the doc. Only --write needs matplotlib. Exit code 1 when a check fails.
"""
import argparse
import bisect
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
DOC = os.path.join(ROOT, "docs", "tracks", "kart_spillway.md")
IMAGES = os.path.join(ROOT, "docs", "images")

# The road's centre line in driving order (clockwise from above), a closed loop. x, y, z in units (z = road surface),
# width wall to wall, bank in degrees (positive: the right-hand side is lower, for right-hand corners), sector.
# C00 is the finish line.
CONTROL = [
    (-3900,  4371,  1280, 768,     0, "crest"),  # C00
    (-3406,  4476,  1280, 768,     0, "crest"),  # C01
    (-2911,  4581,  1280, 768,     0, "crest"),  # C02
    (-2087,  4731,  1280, 768,     0, "crest"),  # C03
    (-1255,  4831,  1280, 768,     0, "crest"),  # C04
    ( -419,  4881,  1280, 768,     0, "crest"),  # C05
    (  419,  4881,  1280, 768,     0, "crest"),  # C06
    ( 1255,  4831,  1280, 768,     0, "crest"),  # C07
    ( 2087,  4731,  1280, 768,     0, "crest"),  # C08
    ( 2911,  4581,  1280, 768,     0, "crest"),  # C09
    ( 3856,  4380,  1280, 704,     6, "abutment"),  # C10
    ( 4340,  4100,  1280, 672,    12, "abutment"),  # C11
    ( 4565,  3588,  1280, 640,     6, "abutment"),  # C12
    ( 4652,  2701,  1296, 640,     0, "cliff"),  # C13
    ( 4677,  2452,  1304, 640,     0, "cliff"),  # C14
    ( 4740,  1815,  1144, 608,     0, "cliff"),  # C15
    ( 4827,   928,   944, 608,     3, "cliff"),  # C16
    ( 4912,   480,   888, 608,     3, "cliff"),  # C17
    ( 5203,  -555,   752, 576,     5, "cliff"),  # C18
    ( 5265,  -903,   720, 608,    10, "cliff"),  # C19
    ( 5258, -1255,   680, 640,     5, "cliff"),  # C20
    ( 5139, -2250,   528, 704,  12.5, "bowl"),  # C21
    ( 4995, -2632,   496, 704,    25, "bowl"),  # C22
    ( 4691, -2902,   472, 704,    25, "bowl"),  # C23
    ( 4295, -3000,   440, 704,    25, "bowl"),  # C24
    ( 3743, -2871,   400, 704,    25, "bowl"),  # C25
    ( 3429, -2523,   360, 704,    25, "bowl"),  # C26
    ( 3348, -2062,   328, 704,  12.5, "bowl"),  # C27
    ( 3400, -1565,   280, 608,     0, "shore"),  # C28
    ( 3471,  -876,   184, 576,  -2.5, "shore"),  # C29
    ( 3478,  -324,   104, 576,  -2.5, "shore"),  # C30
    ( 3438,   175,    32, 576,     0, "shore"),  # C31
    ( 3353,  1220,  -120, 576,     0, "shore"),  # C32
    ( 3313,  1718,  -192, 576,    -4, "hall"),  # C33
    ( 3178,  2114,  -248, 576,    -8, "hall"),  # C34
    ( 2871,  2397,  -312, 576,    -8, "hall"),  # C35
    ( 2466,  2500,  -368, 640,    -4, "hall"),  # C36
    ( 1574,  2500,  -464, 640,     0, "hall"),  # C37
    (  682,  2500,  -496, 640,     0, "hall"),  # C38
    ( -209,  2500,  -512, 640,     0, "hall"),  # C39
    (-1101,  2500,  -512, 640,    -4, "hall"),  # C40
    (-1419,  2423,  -512, 608,    -8, "waterside"),  # C41
    (-1668,  2211,  -512, 608,    -8, "waterside"),  # C42
    (-1792,  1908,  -512, 576,    -4, "waterside"),  # C43
    (-1900,  1219,  -512, 576,     0, "waterside"),  # C44
    (-1933,   899,  -512, 576,     0, "waterside"),  # C45
    (-1918,   370,  -512, 576,     0, "spillway"),  # C46
    (-1852,    80,  -512, 576,     0, "spillway"),  # C47
    (-1694,  -173,  -512, 576,     0, "spillway"),  # C48
    (-1276,  -645,  -480, 544,     0, "spillway"),  # C49
    (-1108,  -922,  -464, 512,     0, "spillway"),  # C50
    (-1050, -1241,  -448, 512,     0, "spillway"),  # C51
    (-1050, -1741,  -448, 512,     0, "spillway"),  # C52
    (-1050, -2400,  -480, 576,     4, "spillway"),  # C53
    (-1171, -2850,  -496, 640,     8, "spillway"),  # C54
    (-1500, -3179,  -504, 640,     8, "spillway"),  # C55
    (-1950, -3300,  -512, 640,     4, "spillway"),  # C56
    (-2822, -3300,  -440, 576,     0, "switchbacks"),  # C57
    (-3695, -3300,  -312, 608,     0, "switchbacks"),  # C58
    (-4568, -3300,  -192, 608,     0, "switchbacks"),  # C59
    (-5440, -3300,   -64, 640,     6, "switchbacks"),  # C60
    (-5770, -3212,   -36, 640,    12, "switchbacks"),  # C61
    (-6012, -2970,    -4, 640,    12, "switchbacks"),  # C62
    (-6100, -2640,    32, 640,    12, "switchbacks"),  # C63
    (-6012, -2310,    64, 640,    12, "switchbacks"),  # C64
    (-5770, -2068,   100, 640,    12, "switchbacks"),  # C65
    (-5440, -1980,   136, 640,     6, "switchbacks"),  # C66
    (-4610, -1980,   256, 640,    -6, "switchbacks"),  # C67
    (-4275, -1890,   284, 640,   -12, "switchbacks"),  # C68
    (-4030, -1645,   316, 640,   -12, "switchbacks"),  # C69
    (-3940, -1310,   352, 640,   -12, "switchbacks"),  # C70
    (-4030,  -975,   384, 640,   -12, "switchbacks"),  # C71
    (-4275,  -730,   416, 640,   -12, "switchbacks"),  # C72
    (-4610,  -640,   448, 640,    -6, "switchbacks"),  # C73
    (-5540,  -640,   608, 576,     5, "ramp"),  # C74
    (-5920,  -538,   664, 576,    10, "ramp"),  # C75
    (-6198,  -260,   712, 576,    10, "ramp"),  # C76
    (-6300,   120,   776, 576,     5, "ramp"),  # C77
    (-6300,  1084,   952, 576,     0, "ramp"),  # C78
    (-6300,  2128,  1120, 576,     0, "ramp"),  # C79
    (-6300,  3173,  1240, 640,     6, "tunnel"),  # C80
    (-6214,  3545,  1256, 672,    12, "tunnel"),  # C81
    (-5973,  3842,  1264, 672,    12, "tunnel"),  # C82
    (-5627,  4004,  1280, 704,     6, "tunnel"),  # C83
]
LIP = 14   # the crest at this point is a hard edge in the road, not rounded off: karts take off here

SECTORS = {   # name: (title, plot colour)
    "crest": ("1 Dam crest", "#d9822b"),
    "abutment": ("2 East abutment tunnel", "#7a5c3e"),
    "cliff": ("3 The Plunge (cliff road)", "#c0392b"),
    "bowl": ("4 Quarry Bowl (banked hairpin)", "#8e44ad"),
    "shore": ("5 East shore", "#2e86c1"),
    "hall": ("6 Turbine hall", "#138d75"),
    "waterside": ("7 Waterside", "#1f618d"),
    "spillway": ("8 Spillway bridge", "#d4ac0d"),
    "switchbacks": ("9 Switchbacks", "#6e8b3d"),
    "ramp": ("10 West wall climb", "#a04000"),
    "tunnel": ("11 West abutment tunnel", "#566573"),
}

# The final-lap shortcut's centre line: leaves the main road after C46, joins it again at C57. Same columns.
SHORTCUT = [
    (-1918, 370, -512, 576, 0),
    (-1900, 0, -512, 448, 0),
    (-1900, -640, -512, 384, 0),
    (-1900, -1244, -512, 384, 0),    # foot of the jump ramp
    (-1900, -1500, -448, 384, 0),    # lip
    (-1900, -2140, -496, 512, 0),    # far edge of the channel
    (-1900, -2560, -496, 512, 0),
    (-2090, -3060, -500, 512, 0),
    (-2560, -3290, -470, 576, 0),
    (-2822, -3300, -440, 576, 0),
]
SHORTCUT_LIP = 4        # SHORTCUT[4] to [5] is the gap
GATE_Y = -900           # the bulkhead gate across the shortcut, in the gatehouse (y -760 to -1180)

# Features, as distances along the lap: (control point, offset).
ITEM_ROWS = [(4, 0, 5), (27, 300, 4), (44, 200, 4), (73, 300, 4)]   # + boxes in the row
BOOST_PADS = [(13, -200), (37, -300), (56, 100), (78, -300)]
SHORTCUT_PAD_Y = -1130
# Checkpoints 1, 2, 3... (the finish is 0). Those in SHARED also span the shortcut, at this y or as a diagonal.
CHECKPOINTS = [(2, 440), (4, 210), (5, 820), (7, 590), (9, 360), (11, 280), (14, 20), (15, 810), (17, 880),
               (20, 530), (23, 140), (26, 120), (28, 600), (31, 280), (33, 160), (36, 340), (37, 890), (39, 550),
               (43, 120), (46, -150), (49, 230), (53, 0), (55, 230), (57, 430), (59, 70), (61, 250), (65, 260),
               (68, 130), (72, 140), (74, 190), (77, 490), (78, 830), (80, 120), (83, 370)]
SHARED = {21: 0.33, 22: 0.65, 23: 0.80}   # checkpoint: how far along the shortcut (0 to 1) its line crosses it
GRID_BACK = 160         # first grid row's distance behind the finish line
WATER = {"reservoir": 1088, "afterbay": -640}

# Ranges with a roof, (from, to) as (control point, offset): interiors and rock tunnels, all sealed to the sky.
TUNNELS = {"east abutment": ((9, 0), (14, 250)), "turbine hall": ((33, 0), (41, 0)),
           "west cut": ((57, 150), (58, 150)), "west abutment": ((80, -400), (83, 300))}
HALL_HALF = 608         # the hall's inside half width, from C36 to C40; the tunnels hug the road

# Bounds of the playable room (the sky shell's inside).
BOUNDS = (-7600, -4800, -1024, 7040, 8576, 3072)
SKYROOM = (9216, -2048, -1024, 13312, 2048, 1024)    # the 3D skybox's room at 1/16

# Kart numbers (game/mod_hl2mp/cfg/kart_tuning.cfg and the slopes pull request, #77).
TOP, ACCEL, DECAY, TURN_LOW, TURN_HIGH, SCRUB = 650.0, 300.0, 400.0, 120.0, 70.0, 0.08
SLOPE_TOP, PAD_SCALE, PAD_TIME, GRAVITY, CREST_SPEED = 0.4, 1.4, 1.0, 600.0, 700.0
STEP = 16.0
MAX_COORD = 16384


# --- The curve --------------------------------------------------------------------------------------------------------

def tangent(h0, h1, d0, d1, monotone):
    """Slope at a point between two spans of length h0, h1 with secants d0, d1."""
    if not monotone:            # Catmull-Rom with chord-length parameters
        return (h1 * d0 + h0 * d1) / (h0 + h1)
    if d0 * d1 <= 0:            # monotone cubic: flats stay flat, no overshoot between points
        return 0.0
    w0, w1 = 2 * h1 + h0, h1 + 2 * h0
    return (w0 + w1) / (w0 / d0 + w1 / d1)


def curve(points, closed, kinks=()):
    """Cubic Hermite through points; x, y smooth, the other columns monotone between points.

    Returns samples (s, x, y, z, width, bank), every STEP units or a little less, and each point's distance s."""
    n = len(points)
    spans = n if closed else n - 1
    h = [math.dist(points[i][:2], points[(i + 1) % n][:2]) for i in range(spans)]
    cols = []
    for c in range(5):
        v = [float(p[c]) for p in points]
        d = [(v[(i + 1) % n] - v[i]) / h[i] for i in range(spans)]
        left, right = [], []
        for i in range(n):
            if not closed and i in (0, n - 1):
                t = d[0] if i == 0 else d[-1]
                left.append(t)
                right.append(t)
            elif c == 2 and i in kinks:
                left.append(d[i - 1])
                right.append(d[i % spans])
            else:
                t = tangent(h[i - 1], h[i], d[i - 1], d[i], c >= 2)
                left.append(t)
                right.append(t)
        cols.append((v, left, right))
    fine, at = [], []
    for i in range(spans):
        j, steps = (i + 1) % n, max(8, math.ceil(h[i] / 4))
        at.append(len(fine))
        for k in range(steps):
            u = k / steps
            a, b = 2 * u**3 - 3 * u**2 + 1, u**3 - 2 * u**2 + u
            c, d = 3 * u**2 - 2 * u**3, u**3 - u**2
            fine.append([a * v[i] + b * h[i] * r[i] + c * v[j] + d * h[i] * l[j] for v, l, r in cols])
    fine.append(list(map(float, points[0 if closed else -1][:5])))
    at.append(len(fine) - 1)
    dist = [0.0]
    for p, q in zip(fine, fine[1:]):
        dist.append(dist[-1] + math.dist(p[:3], q[:3]))
    total, out, k = dist[-1], [], 0
    count = math.ceil(total / STEP)
    for m in range(count + (0 if closed else 1)):
        s = min(total, m * total / count)
        while k < len(dist) - 2 and dist[k + 1] < s:
            k += 1
        u = (s - dist[k]) / (dist[k + 1] - dist[k])
        out.append((s, *(a + (b - a) * u for a, b in zip(fine[k], fine[k + 1]))))
    return out, [dist[i] for i in at[:n]], total


class Track:
    """The sampled road: position, heading, slope and corner radius at a distance along it."""

    def __init__(self, points, closed=True, kinks=()):
        self.samples, self.at, self.length = curve(points, closed, kinks)
        self.closed = closed
        n = len(self.samples)
        self.yaw, self.slope, self.radius = [], [], []
        for i in range(n):
            a, b = self._pair(i, 1)
            self.yaw.append(math.atan2(b[2] - a[2], b[1] - a[1]))
            self.slope.append(math.degrees(math.atan2(b[3] - a[3], math.dist(a[1:3], b[1:3]))))
        for i in range(n):                              # radius over 160 units, signed: positive turns left
            j, k = self._index(i - 5), self._index(i + 5)
            turn = math.remainder(self.yaw[k] - self.yaw[j], math.tau)
            self.radius.append(math.inf if abs(turn) < 1e-4 else 10 * STEP / turn)

    def _index(self, i):
        n = len(self.samples)
        return i % n if self.closed else max(0, min(n - 1, i))

    def _pair(self, i, r):
        return self.samples[self._index(i - r)], self.samples[self._index(i + r)]

    def index(self, s):
        if self.closed:
            s %= self.length
        return self._index(round(s / self.length * (len(self.samples) if self.closed else len(self.samples) - 1)))

    def side(self, i, offset):
        """The plan position `offset` units to the right of sample i."""
        _, x, y = self.samples[i][:3]
        return x + math.sin(self.yaw[i]) * offset, y - math.cos(self.yaw[i]) * offset


MAIN = Track(CONTROL, kinks=(LIP,))
CUT = Track(SHORTCUT, closed=False, kinks=(3, 4, 5))


def sample():
    """The road every STEP units: a list of (s, x, y, z, width, bank)."""
    return MAIN.samples


def where(ref):
    """Distance along the lap of a (control point, offset) reference."""
    return (MAIN.at[ref[0]] + ref[1]) % MAIN.length


def sector_at(s):
    return CONTROL[bisect.bisect_right(MAIN.at, s) - 1][5]


def checkpoint_spans():
    """Checkpoint lines in plan, [(end, end, s)] with the finish first; ends are at the walls (64 units past the road)."""
    spans = []
    for n, ref in enumerate([(0, 0)] + CHECKPOINTS):
        i = MAIN.index(where(ref))
        half = MAIN.samples[i][4] / 2 + 64
        left, right = MAIN.side(i, -half), MAIN.side(i, half)
        if n in SHARED:
            j = CUT.index(SHARED[n] * CUT.length)
            right = CUT.side(j, CUT.samples[j][4] / 2 + 64)
        spans.append((left, right, where(ref)))
    return spans


# --- Lap time ---------------------------------------------------------------------------------------------------------

def simulate(track, pads, speed, start=0.0, length=None):
    """Drive the centre line flat out: slopes, steering scrub, the tyres' turn rate and boost pads. No drift boosts.

    From `start` for `length` units (default: all of it). Returns the time and (time, speed) at each sample."""
    n, out, t, boost = len(track.samples), [], 0.0, 0.0
    ds = track.length / n
    pads = {track.index(s) for s in pads}
    first = track.index(start)
    for i in range(first, first + (n if length is None else round(length / ds))):
        i = track._index(i)
        if i in pads:
            boost = PAD_TIME
        r = abs(track.radius[i])
        top = TOP * (1 - SLOPE_TOP * math.sin(math.radians(track.slope[i])))
        # Turning takes speed off in proportion to the steering used, and below 70 deg/s at 650 no speed is lost to grip.
        rate = math.degrees(top / r)
        top *= 1 - SCRUB * min(1.0, rate / TURN_HIGH)
        per = (TURN_LOW - TURN_HIGH) / TOP
        top = min(top, TURN_LOW / (math.degrees(1 / r) + per)) if r < math.inf else top
        if boost > 0:
            speed = max(speed, TOP * PAD_SCALE)
        elif speed > top:
            speed = max(top, speed - DECAY * ds / speed)
        else:
            speed = min(top, speed + ACCEL * ds / max(speed, 60))
        dt = ds / max(speed, 60)
        boost -= dt
        t += dt
        out.append((t, speed))
    return t, out


def lap():
    pads = [where(p) for p in BOOST_PADS]
    _, out = simulate(MAIN, pads, 600.0)
    return simulate(MAIN, pads, out[-1][1])


def flight(speed, rise, run, drop):
    """How far a kart flies off a ramp of rise/run before it is `drop` units under the lip."""
    vz = speed * rise / run
    return speed * (vz + math.sqrt(vz * vz + 2 * GRAVITY * drop)) / GRAVITY


# --- Views ------------------------------------------------------------------------------------------------------------

def vis_walls():
    """Plan segments that block sight from the ground to the sky: [(a, b, hall only)]."""
    segs = []

    def line(pts, hall=False):
        segs.extend((a, b, hall) for a, b in zip(pts, pts[1:]))

    def edge(s0, s1, offset):
        i, pts = s0, []
        while i < s1:
            k = MAIN.index(i)
            pts.append(MAIN.side(k, offset(i, MAIN.samples[k][4]) if callable(offset) else offset))
            i += 96
        k = MAIN.index(s1)
        pts.append(MAIN.side(k, offset(s1, MAIN.samples[k][4]) if callable(offset) else offset))
        return pts

    x0, y0, _, x1, y1, _ = BOUNDS
    line([(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)])
    span = {k: (where(a), where(b)) for k, (a, b) in TUNNELS.items()}
    sides = {}
    for name, (a, b) in span.items():
        b += MAIN.length if b < a else 0
        if name == "turbine hall":
            c, d = MAIN.at[36], MAIN.at[40]
            for sign in (-1, 1):
                pts = edge(a, c, lambda s, w: sign * (w / 2 + 32)) + edge(c, d, sign * HALL_HALF)
                line(pts + edge(d, b, lambda s, w: sign * (w / 2 + 32)), hall=True)
            continue
        sides[name] = [edge(a, b, lambda s, w: sign * (w / 2 + 32)) for sign in (-1, 1)]   # left, right
        for pts in sides[name]:
            line(pts)
    east, west, cut = sides["east abutment"], sides["west abutment"], sides["west cut"]
    L = MAIN.length
    # The sky wall on the dam's downstream parapet, behind the two grandstands.
    stand = lambda s, w: 1024 if s < 500 or 1500 < s < 2700 else 448
    dam = edge(-900, span["east abutment"][0] - 96, stand)
    line([west[1][-1]] + dam + [east[1][0]])
    line([east[0][0], (x1, 5600)])                   # abutment rock, reservoir side
    line([east[0][-1], (x1, 3300)])                  # and valley side
    line([east[1][-1], dam[-4]])
    ridge = [dam[7], (-3424, 3000), (-3424, -2900)]  # between the spillway and the switchbacks
    mid = len(cut[0]) // 2
    line(ridge + [cut[1][mid]])
    line([(4250, 1300), (4320, -1700)])              # rock spine between the cliff road and the east shore
    line([(2912, -1650), (2880, -3300), (2880, y0)])  # quarry rim, west of the banked hairpin
    line([cut[0][mid], (-3424, y0)])
    line([(-3424, 2688), west[1][0]])                # north end of the climb
    line([west[0][0], (x0, west[0][0][1])])
    line([west[0][-1], (west[0][-1][0], y1)])        # west end of the crest
    return segs


def cast(x, y, yaw, segs):
    dx, dy, best = math.cos(yaw), math.sin(yaw), 1e9
    for (ax, ay), (bx, by) in segs:
        ex, ey = bx - ax, by - ay
        det = ex * dy - ey * dx
        if abs(det) < 1e-9:
            continue
        t = (ex * (ay - y) - ey * (ax - x)) / det
        u = (dx * (ay - y) - dy * (ax - x)) / det
        if 0 <= u <= 1 and 0 < t < best:
            best = t
    return best


def views():
    """Per sector: (longest view, how much of the lap's road is in sight at worst, in units)."""
    segs = vis_walls()
    a, b = where(TUNNELS["turbine hall"][0]), where(TUNNELS["turbine hall"][1])
    out = {}
    road = range(0, len(MAIN.samples), 16)
    for i in range(0, len(MAIN.samples), 24):
        s, x, y = MAIN.samples[i][:3]
        indoors = a < s < b
        mine = [seg[:2] for seg in segs if indoors or not seg[2]]
        far = max(cast(x, y, math.radians(d), mine) for d in range(0, 360, 3))
        seen = 0
        for k in road:
            sk, px, py = MAIN.samples[k][:3]
            if not indoors and a + 300 < sk < b - 300:
                continue
            gap = math.dist((x, y), (px, py))
            seen += gap < 1 or cast(x, y, math.atan2(py - y, px - x), mine) >= gap
        name = sector_at(s)
        old = out.get(name, (0, 0))
        out[name] = (max(old[0], far), max(old[1], seen * 16 * MAIN.length / len(MAIN.samples)))
    return out


# --- Checks -----------------------------------------------------------------------------------------------------------

def segments():
    """Road pieces a generator needs: chords at most 2 units off the curve, 64 to 512 long."""
    count, s = 0, 0.0
    while s < MAIN.length:
        r = min(abs(MAIN.radius[MAIN.index(s + d)]) for d in (0, 128, 256))
        s += max(64.0, min(512.0, 4 * math.sqrt(r)))
        count += 1
    return count


def nodes():
    """Bot line nodes: every 400 units, every 160 where the radius is under 1500."""
    count, s = 0, 0.0
    while s < MAIN.length:
        s += 160 if abs(MAIN.radius[MAIN.index(s)]) < 1500 else 400
        count += 1
    return count


def crossings():
    """The tightest places between two parts of the lap: (gap between road edges in plan, height difference, s, s)."""
    worst = []
    pts = MAIN.samples[::8]
    for i, p in enumerate(pts):
        for q in pts[i + 1:]:
            apart = min(q[0] - p[0], MAIN.length - q[0] + p[0])
            if apart < 1800:
                continue
            gap = math.dist(p[1:3], q[1:3]) - (p[4] + q[4]) / 2
            if gap < 1000:
                worst.append((gap, abs(p[3] - q[3]), p[0], q[0]))
    return sorted(worst)


def wrong_way(track, spans, lo=0, hi=None):
    """The largest angle between a kart's heading and the line between its last and next checkpoint centres."""
    worst = (0.0, 0)
    mids = [((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, s) for a, b, s in spans]
    for n, (x, y, s) in enumerate(mids):
        x2, y2, s2 = mids[(n + 1) % len(mids)]
        s2 += MAIN.length if s2 <= s else 0
        want, k = math.atan2(y2 - y, x2 - x), s
        while k < s2:
            off = abs(math.degrees(math.remainder(track.yaw[track.index(k)] - want, math.tau)))
            worst = max(worst, (off, n))
            k += 64
    return worst


def wall_gap(track):
    """The smallest space between the road's edge and a sight-blocking wall, in plan."""
    best = (math.inf, 0.0)
    segs = [(a, b) for a, b, _ in vis_walls()]
    for s, x, y, _, w, _ in track.samples[::4]:
        for (ax, ay), (bx, by) in segs:
            ex, ey = bx - ax, by - ay
            u = max(0.0, min(1.0, ((x - ax) * ex + (y - ay) * ey) / ((ex * ex + ey * ey) or 1)))
            best = min(best, (math.dist((x, y), (ax + ex * u, ay + ey * u)) - w / 2, s))
    return best


def water_areas():
    """Plan outlines of the reservoir and the afterbay."""
    x1, y0, y1 = BOUNDS[3], BOUNDS[1], BOUNDS[4]
    dam = [MAIN.side(MAIN.index(s), -400) for s in range(-1500, 8200, 200)]
    return {"reservoir": dam + [(x1, 5600), (x1, y1), (dam[0][0], y1)],
            "afterbay": [(-1300, 1850), (2950, 1850), (3050, 0), (2950, -2000), (2880, -3300), (2880, y0), (-500, y0),
                         (-650, -3000), (-700, -2140), (-700, -1500), (-900, -700), (-1500, 200)]}


def inside(x, y, outline):
    odd = False
    for (ax, ay), (bx, by) in zip(outline, outline[1:] + outline[:1]):
        if (ay > y) != (by > y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
            odd = not odd
    return odd


def both_waters():
    """Distances along the lap of places that see a point of both water surfaces (plan only, points 600 apart)."""
    segs = [seg[:2] for seg in vis_walls()]
    grid = [[(x, y) for x in range(-7300, 7040, 600) for y in range(-4600, 8576, 600) if inside(x, y, area)]
            for area in water_areas().values()]
    sees = lambda p, points: any(cast(p[1], p[2], math.atan2(y - p[2], x - p[1]), segs) >= math.dist(p[1:3], (x, y))
                                 for x, y in points)
    return [p[0] for p in MAIN.samples[::12] if all(sees(p, points) for points in grid)]


def checks():
    """[(what, value, rule, ok)]"""
    out = []
    add = lambda what, value, rule, ok: out.append((what, value, rule, bool(ok)))
    S, L = MAIN.samples, MAIN.length
    time, run = lap()
    add("Lap length", f"{L:,.0f} units", "", True)
    add("Flying lap, centre line, no drift boosts or items", f"{time:.1f} s", "60-90 s", 60 <= time <= 90)
    widths = [p[4] for p in S]
    add("Road width", f"{min(widths):.0f}-{max(widths):.0f}", "512-768", min(widths) >= 511.5 and max(widths) <= 768.5)
    r, i = min((abs(r), i) for i, r in enumerate(MAIN.radius))
    add("Tightest corner (centre line radius)", f"{r:.0f} at s {S[i][0]:,.0f}", "500 or more: a kart at 650 turns in 532, and racing lines are wider",
        r >= 500)
    up, down = max(MAIN.slope), min(MAIN.slope)
    add("Steepest climb / descent", f"{up:.1f} / {-down:.1f} degrees", "under 20 (no speed trap uphill)", up < 12 and down > -20)
    bank = max(abs(p[5]) for p in S)
    grow = max(abs(S[(i + 31) % len(S)][5] - S[i][5]) for i in range(len(S)))
    add("Steepest bank", f"{bank:.0f} degrees, at most {grow:.0f} more within 500 units", "45 or less, grows from flat over 500",
        bank <= 45 and grow <= 26)
    k = MAIN.index(MAIN.at[LIP])
    bend = MAIN.slope[k - 3] - MAIN.slope[k + 3]
    speed = run[k][1]
    add("Plunge lip", f"bends {bend:.0f} degrees, {speed:.0f} units/s off the pad", f"5 or more, above {CREST_SPEED:.0f}",
        bend >= 5 and speed > CREST_SPEED)
    before, after = (math.tan(math.radians(abs(MAIN.slope[k + d]))) for d in (-4, 4))
    fly = 2 * speed * speed * (before + after) / GRAVITY
    ahead = 0
    while abs(MAIN.radius[MAIN.index(MAIN.at[LIP] + ahead)]) > 3000:
        ahead += 16
    add("Plunge flight off the pad", f"{fly:.0f} units, no bend tighter than 3000 for {ahead}", "lands 400 or more before the next bend",
        ahead - fly >= 400)
    lip, land = SHORTCUT[SHORTCUT_LIP], SHORTCUT[SHORTCUT_LIP + 1]
    gap, drop = lip[1] - land[1], lip[2] - land[2]
    foot = SHORTCUT[SHORTCUT_LIP - 1]
    rise, base = lip[2] - foot[2], foot[1] - lip[1]
    slow, fast = (flight(v, rise, base, drop) for v in (TOP, TOP * PAD_SCALE))
    add(f"Spillway jump, {gap}-unit gap", f"{slow:.0f} without the pad, {fast:.0f} with it",
        "pad clears by 20%, 650 falls short", fast > gap * 1.2 and slow < gap - 64)
    spans = checkpoint_spans()
    s = [p[2] for p in spans]
    steps = [(b - a) % L for a, b in zip(s, s[1:] + s[:1])]
    add(f"{len(CHECKPOINTS)} checkpoints", f"{min(steps):.0f}-{max(steps):.0f} apart", "about 1500", max(steps) <= 1650)
    angle, n = wrong_way(MAIN, spans)
    add("Heading against the checkpoint line", f"{angle:.0f} degrees at most (after checkpoint {n})", "under 100: no false wrong way",
        angle < 95)
    a, b = CUT.samples[0][1:3], CUT.samples[-1][1:3]
    fork, join = (min(range(len(S)), key=lambda i: math.dist(S[i][1:3], p)) for p in (a, b))
    passed = [n for n, v in enumerate(s) if S[fork][0] < v < S[join][0]]
    add("Checkpoints the shortcut passes", ", ".join(map(str, passed)), "all of them span both roads", set(passed) == set(SHARED))
    cut, main = CUT.length, S[join][0] - S[fork][0]
    pad_s = min(CUT.samples, key=lambda p: abs(p[2] - SHORTCUT_PAD_Y) + abs(p[1] + 1900))[0]
    t_cut, cut_run = simulate(CUT, [pad_s], run[fork][1])
    # Compared 3000 units after the merge: the main road also gets a boost pad just before it.
    t_cut += simulate(MAIN, [], cut_run[-1][1], S[join][0], 3000)[0]
    t_main = run[MAIN.index(S[join][0] + 3000)][0] - run[fork][0]
    add("Shortcut", f"{cut:,.0f} units against {main:,.0f}, saves {t_main - t_cut:.1f} s", "1-3 s", 1 <= t_main - t_cut <= 3)
    near = [c for c in crossings() if c[0] < 64 and c[1] < 384]
    g, dz, s1, s2 = crossings()[0]
    add("Closest two parts of the lap", f"{g:.0f} between edges, {dz:.0f} in height (s {s1:,.0f} and {s2:,.0f})",
        "never overlap", not near and g > 64)
    rows = [where(r[:2]) for r in ITEM_ROWS]
    add("Item rows", f"{len(rows)}, {', '.join(str(r[2]) for r in ITEM_ROWS)} boxes", "3-5 boxes, a few per lap",
        all(3 <= r[2] <= 5 for r in ITEM_ROWS))
    back = GRID_BACK + 3 * 128 + 64
    flat = [MAIN.index(-d) for d in range(0, back, 16)]
    add("Grid", f"{back} units deep behind the line", "straight, level, outside the tunnel",
        all(abs(MAIN.radius[i]) > 4000 and abs(MAIN.slope[i]) < 0.5 for i in flat)
        and L - where(TUNNELS["west abutment"][1]) > back)
    lows = min(p[3] - abs(math.sin(math.radians(p[5]))) * p[4] / 2 for p in S)
    add("Lowest road edge above the afterbay", f"{lows - WATER['afterbay']:.0f} units", "64 or more", lows - WATER["afterbay"] >= 64)
    x0, y0, z0, x1, y1, z1 = BOUNDS
    margin = min(min(p[1] - p[4] / 2 - x0, x1 - p[1] - p[4] / 2, p[2] - p[4] / 2 - y0, y1 - p[2] - p[4] / 2) for p in S)
    add("Road inside the room", f"{margin:.0f} units to the nearest shell wall", "512 or more", margin >= 512)
    g, s1 = min(wall_gap(MAIN), wall_gap(CUT))
    add("Road clear of the sight-blocking walls", f"{g:.0f} units at the closest, s {s1:,.0f}", "16 or more", g >= 16)
    both = both_waters()
    add("Places that see both water levels", f"{len(both)}", "none", not both)
    reach = max(abs(v) for v in BOUNDS + SKYROOM) + 64
    add("Map extents, shell and 3D skybox room", f"+-{reach:,}", f"+-{MAX_COORD:,}", reach <= MAX_COORD)
    diag = math.dist(BOUNDS[:3], BOUNDS[3:])
    add("Room diagonal", f"{diag:,.0f}", "28,377: the engine's default far plane", diag < MAX_COORD * math.sqrt(3))
    return out


# --- Output -----------------------------------------------------------------------------------------------------------

def table(head, rows):
    return "\n".join(["| " + " | ".join(head) + " |", "|" + " --- |" * len(head)] +
                     ["| " + " | ".join(str(c) for c in r) + " |" for r in rows])


def blocks(results, seen):
    time, run = lap()
    out = {}
    out["control"] = table(["Point", "s", "x", "y", "z", "Width", "Bank", "Sector"],
                           [(f"C{i:02d}", f"{MAIN.at[i]:.0f}", *p[:3], p[3], f"{p[4]:g}", SECTORS[p[5]][0].split(" (")[0])
                            for i, p in enumerate(CONTROL)])
    out["shortcut"] = table(["Point", "x", "y", "z", "Width"], [(f"X{i}", *p[:4]) for i, p in enumerate(SHORTCUT)])
    rows = []
    for name, (title, _) in SECTORS.items():
        ids = [i for i, p in enumerate(CONTROL) if p[5] == name]
        a = MAIN.at[ids[0]]
        b = MAIN.at[ids[-1] + 1] if ids[-1] + 1 < len(CONTROL) else MAIN.length
        ka, kb = MAIN.index(a), MAIN.index(b) if b < MAIN.length else len(run) - 1
        speeds = [v for _, v in run[ka:kb]]
        rows.append((title, f"{a:,.0f}-{b:,.0f}", f"{CONTROL[ids[0]][2]} to {CONTROL[(ids[-1] + 1) % len(CONTROL)][2]}",
                     f"{min(speeds):.0f}-{max(speeds):.0f}", f"{run[kb][0] - run[ka][0]:.1f}",
                     f"{seen[name][0]:,.0f}", f"{seen[name][1]:,.0f}"))
    out["sectors"] = table(["Sector", "s", "z", "Speed", "Seconds", "Longest view", "Road in view"], rows)
    pos = lambda s: "{:.0f}, {:.0f}, {:.0f}".format(*MAIN.samples[MAIN.index(s)][1:4])
    feats = [(f"Item row {i + 1}, {r[2]} boxes", f"C{r[0]:02d} {r[1]:+d}", f"{where(r[:2]):.0f}", pos(where(r[:2])))
             for i, r in enumerate(ITEM_ROWS)]
    feats += [(f"Boost pad {i + 1}", f"C{r[0]:02d} {r[1]:+d}", f"{where(r):.0f}", pos(where(r)))
              for i, r in enumerate(BOOST_PADS)]
    feats += [("Shortcut boost pad", "shortcut", "", f"-1900, {SHORTCUT_PAD_Y}, -512"),
              ("Shortcut gate", "shortcut", "", f"-1900, {GATE_Y}, -512")]
    for name, (a, b) in TUNNELS.items():
        feats.append((f"Roofed: {name}", f"C{a[0]:02d} {a[1]:+d} to C{b[0]:02d} {b[1]:+d}", f"{where(a):.0f}-{where(b):.0f}",
                      f"{pos(where(a))} to {pos(where(b))}"))
    out["features"] = table(["Feature", "Placed at", "s", "x, y, z"], feats)
    out["checkpoints"] = table(["Checkpoint", "Placed at", "s", "Centre x, y"], [
        (f"{n}" + (" (both roads)" if n in SHARED else ""), f"C{CHECKPOINTS[n - 1][0]:02d} {CHECKPOINTS[n - 1][1]:+d}",
         f"{s:.0f}", f"{(a[0] + b[0]) / 2:.0f}, {(a[1] + b[1]) / 2:.0f}")
        for n, (a, b, s) in enumerate(checkpoint_spans()) if n])
    out["checks"] = table(["Check", "Value", "Rule", "Result"],
                          [(w, v, r or "-", "ok" if ok else "**FAILS**") for w, v, r, ok in results])
    return out


def write_doc(parts):
    with open(DOC, encoding="utf-8") as f:
        text = f.read()
    for name, body in parts.items():
        text, n = re.subn(rf"(<!-- layout:{name} -->\n).*?(<!-- /layout -->)", lambda m: m[1] + "\n" + body + "\n\n" + m[2],
                          text, flags=re.S)
        if n != 1:
            sys.exit(f"{DOC}: expected one '<!-- layout:{name} -->' block, found {n}")
    with open(DOC, "w", encoding="utf-8") as f:
        f.write(text)


def plot():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Polygon, Rectangle

    S = MAIN.samples
    fig, ax = plt.subplots(figsize=(15, 13.6))
    ax.set_facecolor("#e9e4d6")
    x0, y0, _, x1, y1, _ = BOUNDS
    waters = water_areas()
    ax.add_patch(Polygon(waters["reservoir"], color="#8fb9d0", zorder=0))
    ax.text(300, 6900, "Reservoir, water at z 1088", ha="center", fontsize=13, color="#1b4f72")
    ax.add_patch(Polygon(waters["afterbay"], color="#a9cce3", zorder=0))
    ax.text(900, -300, "Afterbay, water at z -640\n(reflective)", ha="center", fontsize=13, color="#1b4f72")
    ax.add_patch(Polygon([(-3220, 4100), (-2580, 4250), (-2560, -200), (-2400, -1200), (-1950, -1500), (-700, -1500),
                          (-700, -2140), (-2150, -2140), (-2900, -1500), (-3220, -400)], color="#c5d9e2", zorder=0.5))
    ax.text(-2890, 2300, "Spillway channel", rotation=90, ha="center", va="center", fontsize=11, color="#1b4f72")
    ax.add_patch(Rectangle((-1101, 2500 - HALL_HALF), 2466 + 1101, 2 * HALL_HALF, color="#b8c4bd", zorder=0.6))
    ax.text(700, 3180, "Turbine hall", ha="center", fontsize=11)
    for i, (a, b, hall) in enumerate(vis_walls()):
        ax.plot(*zip(a, b), color="#4d3b2a", lw=2.2, zorder=4, label="Blocks sight up to the sky" if i == 0 else None)

    def ribbon(track, colour, a=0, b=None):
        idx = list(range(a, len(track.samples) if b is None else b, 4))
        for i, j in zip(idx, idx[1:] + ([0] if track.closed else [])):
            wi, wj = track.samples[i][4] / 2, track.samples[j][4] / 2
            c = colour if isinstance(colour, str) else colour(track.samples[i][0])
            ax.add_patch(Polygon([track.side(i, -wi), track.side(j, -wj), track.side(j, wj), track.side(i, wi)],
                                 facecolor=c, edgecolor=c, lw=0.6, zorder=2))

    lip, land = CUT.at[SHORTCUT_LIP], CUT.at[SHORTCUT_LIP + 1]
    ribbon(CUT, "#e74c3c", 0, CUT.index(lip) + 1)
    ribbon(CUT, "#e74c3c", CUT.index(land))
    ribbon(MAIN, lambda s: SECTORS[sector_at(s)][1])
    for n, (a, b, s) in enumerate(checkpoint_spans()):
        ax.plot(*zip(a, b), color="white" if n == 0 else "#f7f7f7", lw=5 if n == 0 else 1.4, zorder=5,
                ls="-" if n == 0 else "--")
        if n:
            ax.text(*b, str(n), fontsize=8, color="#333", zorder=7, ha="center", va="center",
                    bbox=dict(boxstyle="circle,pad=0.15", fc="white", ec="#999", lw=0.5))
    for k, r in enumerate(ITEM_ROWS):
        i = MAIN.index(where(r[:2]))
        w = S[i][4] / 2 - 96
        xy = [MAIN.side(i, -w + 2 * w * b / (r[2] - 1)) for b in range(r[2])]
        ax.scatter(*zip(*xy), marker="s", s=34, color="#f1c40f", edgecolor="black", lw=0.7, zorder=6,
                   label="Item boxes" if k == 0 else None)
    pads = [(S[i][1], S[i][2], MAIN.yaw[i]) for i in (MAIN.index(where(p)) for p in BOOST_PADS)]
    for k, (x, y, yaw) in enumerate(pads + [(-1900, SHORTCUT_PAD_Y, -math.pi / 2)]):
        ax.scatter([x], [y], marker=(3, 0, math.degrees(yaw) - 90), s=190, color="#2ecc71", edgecolor="black", zorder=6,
                   label="Boost pad" if k == 0 else None)
    ax.plot([-2092, -1708], [GATE_Y] * 2, color="black", lw=4, zorder=6, label="Gate, opens on the final lap")
    for i, p in enumerate(CONTROL):
        ax.plot(*p[:2], ".", color="black", ms=4, zorder=6)
        if i % 5 == 0:
            ax.annotate(f"C{i:02d}", p[:2], xytext=(5, 5), textcoords="offset points", fontsize=8, zorder=7)
    for name, (dx, dy) in {"crest": (0, 560), "abutment": (850, 250), "cliff": (850, 0), "bowl": (0, -900), "shore": (-950, 0),
                           "waterside": (900, 0), "spillway": (950, -500), "switchbacks": (0, -650), "ramp": (-800, 0),
                           "tunnel": (-900, 400)}.items():
        ids = [i for i, p in enumerate(CONTROL) if p[5] == name]
        p = CONTROL[ids[len(ids) // 2]]
        ax.text(p[0] + dx, p[1] + dy, SECTORS[name][0].split(" (")[0].replace(" ", "\n", 1) if name != "crest" else SECTORS[name][0],
                fontsize=10.5, ha="center", va="center", weight="bold", color=SECTORS[name][1], zorder=8,
                bbox=dict(fc="white", ec="none", alpha=0.75, pad=1.5))
    i = MAIN.index(700)
    ax.annotate("", MAIN.side(MAIN.index(1300), -620), MAIN.side(i, -620), arrowprops=dict(arrowstyle="-|>", lw=2.5), zorder=8)
    ax.text(*MAIN.side(MAIN.index(-250), -640), "Start / finish", fontsize=10.5, ha="center")
    ax.set_aspect("equal")
    ax.set_xlim(x0 - 150, x1 + 150)
    ax.set_ylim(y0 - 150, y1 + 150)
    ax.grid(color="white", lw=0.6, zorder=0)
    ax.set_title("kart_spillway from above (units, north up)")
    ax.legend(loc="lower right", fontsize=10)
    fig.tight_layout()
    fig.savefig(os.path.join(IMAGES, "kart_spillway_plan.png"), dpi=88)

    _, run = lap()
    fig, (ax, bx) = plt.subplots(2, 1, figsize=(15, 7.4), sharex=True, gridspec_kw=dict(height_ratios=(2.2, 1)))
    s = [p[0] for p in S]
    ax.plot(s, [p[3] for p in S], color="black", lw=2)
    starts = [(MAIN.at[i], p[5]) for i, p in enumerate(CONTROL) if i == 0 or CONTROL[i - 1][5] != p[5]]
    for (a, name), (b, _) in zip(starts, starts[1:] + [(MAIN.length, "")]):
        for axis in (ax, bx):
            axis.axvspan(a, b, color=SECTORS[name][1], alpha=0.22, lw=0)
        ax.text((a + b) / 2, 1500, SECTORS[name][0].split(" (")[0].replace(" ", "\n"), ha="center", va="center", fontsize=8.5)
    ax.axhline(WATER["afterbay"], color="#2e86c1", ls="--", lw=1)
    ax.text(200, WATER["afterbay"] + 25, "afterbay water", color="#1b4f72", fontsize=9)
    ax.axhline(WATER["reservoir"], color="#2e86c1", ls="--", lw=1)
    ax.text(13000, WATER["reservoir"] + 25, "reservoir water", color="#1b4f72", fontsize=9)
    for k, r in enumerate(ITEM_ROWS):
        i = MAIN.index(where(r[:2]))
        ax.plot(S[i][0], S[i][3] + 50, "s", color="#f1c40f", mec="black", label="Item row" if k == 0 else None)
    for k, r in enumerate(BOOST_PADS):
        i = MAIN.index(where(r))
        ax.plot(S[i][0], S[i][3] + 50, "^", color="#2ecc71", mec="black", ms=9, label="Boost pad" if k == 0 else None)
    ax.set_ylim(-780, 1720)
    ax.set_ylabel("Road height z")
    ax.set_title("kart_spillway along one lap: height, and speed from the lap simulation (flat out, no drift boosts)")
    ax.legend(loc="lower left", bbox_to_anchor=(0.09, 0.1))
    ax.grid(alpha=0.4)
    bx.plot(s, [v for _, v in run], color="#c0392b")
    bx.set_ylabel("Speed, units/s")
    bx.set_xlabel("Distance from the finish line s, units")
    bx.set_xlim(0, MAIN.length)
    bx.grid(alpha=0.4)
    fig.tight_layout()
    fig.savefig(os.path.join(IMAGES, "kart_spillway_profile.png"), dpi=88)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--write", action="store_true", help="redraw docs/images/kart_spillway_*.png and the tables in the doc")
    args = ap.parse_args()
    results, seen = checks(), views()
    for what, value, rule, ok in results:
        print(f"{'ok  ' if ok else 'FAIL'} {what}: {value}" + (f"  [{rule}]" if rule else ""))
    for name, (far, road) in seen.items():
        print(f"     view from {name}: {far:,.0f} units at most, {road:,.0f} units of road in sight")
    print(f"     road pieces: {segments()}, bot nodes: {nodes()}")
    if args.write:
        plot()
        write_doc(blocks(results, seen))
    return 0 if all(r[3] for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
