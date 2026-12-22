#!/usr/bin/env python3
"""Writes kart_test_slopes.vmf, the slope test map (layout: docs/asset-pipeline.md, "Slope test map").

usage: python3 assets_src/maps/kart_test_slopes.py [out.vmf]   (default: kart_test_slopes.vmf next to this script)

A lap driven counter-clockwise: three hill lanes side by side (10, 20 and 30 degrees), a banked U-turn that gets
steeper than 45 degrees, and a crest with a boost pad on one half of the road. Uses kart_arena.py's brush and VMF
writer. Standard library only.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kart_arena import (BANK, FLOOR, ISLAND_SIDE, ISLAND_TOP, Map, NODRAW, PAD, RAMP, RAMP_SIDE, SINK, SKY,  # noqa: E402
                        START_LINE, WALL, cross, sub, write)

X0, X1, Y = -5760, 3392, 2816   # interior between the sky walls: x from X0 to X1, y from -Y to Y
HEIGHT = 1536
SHELL = 64
WALL_H = 128
TRIGGER_H = 1024

# Hill lanes, driven east: up, a plateau, down. (degrees, middle y), 512 wide; the 20 degree one is on the lap.
LANES = [(10, -960), (20, -1600), (30, -2240)]
LANE_HALF = 256
HILL_X, HILL_RUN, HILL_TOP = -2560, 640, 512
FINISH_X = -3712

# Banked U-turn round (TURN_X, 0): radius and height of the edges of its two rings, 25 and 50 degrees.
TURN_X = 1280
RINGS = [(1344, 0), (1600, 119), (1856, 424)]
LEAD = 768       # the bank grows from flat over this much of the straight, and back
SEGS = 24
RAIL = 96        # height of the rail on the bank's outer edge
LINE_R = 1472    # the racing line, in the middle of the inner ring

# Crest on the way back (driven west): 15 degrees up, straight into 15 degrees down.
CREST_X, CREST_RUN, CREST_DEG = -640, 640, 15


def build():
    m = Map()
    sky = {"top": SKY, "bottom": SKY, "side": SKY}
    floor = {"top": FLOOR, "bottom": NODRAW, "side": NODRAW}
    wall = {"top": WALL, "bottom": NODRAW, "side": WALL}
    ramp = {"top": RAMP, "bottom": NODRAW, "side": RAMP_SIDE}

    # Shell: the floor (the start line's piece is a brush of its own, for its overlay), sky walls and ceiling.
    f0, f1 = FINISH_X - 64, FINISH_X + 64
    ly0, ly1 = -Y + 64, -512     # the lanes' side of the map, wall to divider
    m.box(X0, -Y, -SHELL, f0, Y, 0, floor)
    m.box(f1, -Y, -SHELL, X1, Y, 0, floor)
    m.box(f0, -Y, -SHELL, f1, ly0, 0, floor)
    m.box(f0, ly1, -SHELL, f1, Y, 0, floor)
    line_floor = m.box(f0, ly0, -SHELL, f1, ly1, 0, floor)
    m.box(X0, -Y, HEIGHT, X1, Y, HEIGHT + SHELL, sky)
    m.box(X0 - SHELL, -Y - SHELL, -SHELL, X0, Y + SHELL, HEIGHT + SHELL, sky)
    m.box(X1, -Y - SHELL, -SHELL, X1 + SHELL, Y + SHELL, HEIGHT + SHELL, sky)
    m.box(X0, -Y - SHELL, -SHELL, X1, -Y, HEIGHT + SHELL, sky)
    m.box(X0, Y, -SHELL, X1, Y + SHELL, HEIGHT + SHELL, sky)

    # Perimeter walls and the divider between the two directions.
    m.box(X0, -Y, 0, X0 + 64, Y, WALL_H, wall)
    m.box(X1 - 64, -Y, 0, X1, Y, WALL_H, wall)
    m.box(X0 + 64, -Y, 0, X1 - 64, -Y + 64, WALL_H, wall)
    m.box(X0 + 64, Y - 64, 0, X1 - 64, Y, WALL_H, wall)
    m.box(-3840, -512, 0, TURN_X, 512, WALL_H, {"top": ISLAND_TOP, "bottom": NODRAW, "side": ISLAND_SIDE})

    def along_x(x0, x1, y0, y1, h0, h1):
        m.prism([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], SINK, [h0, h1, h1, h0], ramp)

    # The hills.
    top0, top1 = HILL_X + HILL_RUN, HILL_X + HILL_RUN + HILL_TOP
    for deg, y in LANES:
        h = round(HILL_RUN * math.tan(math.radians(deg)))
        along_x(HILL_X, top0, y - LANE_HALF, y + LANE_HALF, 0, h)
        along_x(top0, top1, y - LANE_HALF, y + LANE_HALF, h, h)
        along_x(top1, top1 + HILL_RUN, y - LANE_HALF, y + LANE_HALF, h, 0)

    # The bank: quads between two cross sections, each two triangular prisms so every top is planar.
    def quad(corners, mats):
        for tri in ((0, 1, 2), (0, 2, 3)):
            pts = [tuple(int(round(c)) for c in corners[i][:2]) for i in tri]
            hts = [corners[i][2] for i in tri]
            if cross(sub(pts[1] + (0,), pts[0] + (0,)), sub(pts[2] + (0,), pts[0] + (0,)))[2] < 0:
                pts, hts = pts[::-1], hts[::-1]
            m.prism(pts, SINK, hts, mats)

    def section(x, deg, scale):
        """The bank's edge points at an angle round (x, 0), then the rail's outer edge, with heights scaled."""
        c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        edges = [(x + r * c, r * s, int(round(h * scale))) for r, h in RINGS]
        r, h = RINGS[-1]
        return edges + [(x + (r + 32) * c, (r + 32) * s, 0)], int(round(h * scale)) + RAIL

    sections = [section(TURN_X - LEAD * (2 - k) / 2, -90, k / 2) for k in range(2)]
    sections += [section(TURN_X, -90 + 180 * k / SEGS, 1) for k in range(SEGS + 1)]
    sections += [section(TURN_X - LEAD * k / 2, 90, 1 - k / 2) for k in (1, 2)]
    bank = {"top": BANK, "bottom": NODRAW, "side": RAMP_SIDE}
    for (a, rail_a), (b, rail_b) in zip(sections, sections[1:]):
        for ring in range(len(RINGS) - 1):
            quad([a[ring], a[ring + 1], b[ring + 1], b[ring]], bank)
        o = len(RINGS) - 1
        quad([a[o][:2] + (rail_a,), a[o + 1][:2] + (rail_a,), b[o + 1][:2] + (rail_b,), b[o][:2] + (rail_b,)], wall)

    # The crest, with a boost pad before it on the half next to the divider: with the pad the kart jumps, on
    # the other half it stays on the road.
    y0, y1 = RINGS[0][0], RINGS[-1][0]
    peak = round(CREST_RUN * math.tan(math.radians(CREST_DEG)))
    top = CREST_X - CREST_RUN
    along_x(top, CREST_X, y0, y1, peak, 0)
    along_x(top - CREST_RUN, top, y0, y1, 0, peak)
    ymid = (y0 + y1) // 2
    m.box(-320, y0, SINK, -64, ymid, 4, {"top": PAD, "bottom": NODRAW, "side": PAD})
    m.trigger("kart_boost_pad", -320, y0, -64, ymid, height=64, boost_duration="1.5", boost_scale="1.4", cooldown="1.0")

    # Race: laps through the 20 degree lane, but every lane counts.
    m.entity("kart_race_manager", (FINISH_X, -1600, 64), targetname="race", laps="3", track_name="Slope Test")
    m.trigger("kart_finish", FINISH_X - 16, ly0, FINISH_X + 16, ly1, height=TRIGGER_H, targetname="finish")
    for index, box in enumerate([
        (-272, ly0, -240, ly1),                              # 1: after the hills
        (TURN_X + 1280, -16, X1 - 64, 16),                   # 2: middle of the banked turn
        (-2320, 512, -2288, Y - 64),                         # 3: after the crest
    ], 1):
        m.trigger("kart_checkpoint", *box, height=TRIGGER_H, targetname="checkpoint%d" % index, index=str(index))
    for g in range(8):
        row, col = divmod(g, 2)
        m.entity("kart_start", (FINISH_X - 96 - row * 96, -1552 - col * 96, 8), angles="0 0 0", grid=str(g))
    for i in range(8):
        m.entity("info_player_deathmatch", (FINISH_X - 640, -2432 + i * 128, 8), angles="0 0 0")

    # Racing line for the bots, 16 above the road: over the 20 degree hill, round the inner ring, over the pad.
    hill = round(HILL_RUN * math.tan(math.radians(20)))
    ring_h = (RINGS[0][1] + RINGS[1][1]) / 2
    pts = [(FINISH_X, -1600, 0), (HILL_X, -1600, 0), (top0, -1600, hill), (top1, -1600, hill),
           (top1 + HILL_RUN, -1600, 0), (0, -1540, 0), (TURN_X - LEAD, -LINE_R, 0)]
    pts += [(TURN_X + LINE_R * math.cos(math.radians(a)), LINE_R * math.sin(math.radians(a)), ring_h)
            for a in range(-90, 91, 15)]
    pts += [(TURN_X - LEAD, LINE_R, 0), (CREST_X, LINE_R, 0), (top, LINE_R, peak), (top - CREST_RUN, LINE_R, 0),
            (-3000, 1540, 0)]
    pts += [(-3840 + 1600 * math.cos(math.radians(a)), 1600 * math.sin(math.radians(a)), 0) for a in range(90, 271, 15)]
    for i, (x, y, z) in enumerate(pts):
        m.entity("kart_path_node", (round(x), round(y), round(z) + 16), targetname="line%02d" % i,
                 next="line%02d" % ((i + 1) % len(pts)), width="192")

    # Start line painted on the floor along the finish trigger.
    w, l, y = 24, (ly1 - ly0) // 2, (ly0 + ly1) // 2
    m.entity("info_overlay", (FINISH_X, y, 0), material=START_LINE.upper(), sides=str(line_floor["top"]),
             BasisOrigin="%d %d 0" % (FINISH_X, y), BasisNormal="0 0 1", BasisU="0 1 0", BasisV="1 0 0",
             StartU="0", EndU=str((2 * l) // 64), StartV="0", EndV="1",
             uv0="%d %d 0" % (-l, -w), uv1="%d %d 0" % (-l, w), uv2="%d %d 0" % (l, w), uv3="%d %d 0" % (l, -w),
             fademindist="-1", fademaxdist="0")

    m.entity("light_environment", (0, 0, 1024), angles="0 225 0", pitch="-50",
             _light="255 238 214 350", _lightHDR="-1 -1 -1 1", _lightscaleHDR="1",
             _ambient="150 170 200 90", _ambientHDR="-1 -1 -1 1", _AmbientScaleHDR="1", SunSpreadAngle="5")
    m.entity("env_cubemap", (FINISH_X, -1600, 64), cubemapsize="0")
    return m


if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "kart_test_slopes.vmf")
    with open(path, "w") as f:
        write(build(), f)
    print("wrote", path)
