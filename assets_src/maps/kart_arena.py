#!/usr/bin/env python3
"""Writes kart_arena.vmf, the kart test arena (layout: docs/asset-pipeline.md, "Kart test arena").

usage: python3 assets_src/maps/kart_arena.py [out.vmf]   (default: kart_arena.vmf next to this script)

The VMF is plain text and committed; this script only saves typing the banked curve's and the ramps' planes by
hand. Edit the layout here and regenerate, or open the VMF in Hammer. The brush and VMF code is the package
kartmap/ next to this script. Standard library only.
"""
import math
import os
import sys

from kartmap import NODRAW, SINK, SKY, Face, Map, brushes, clockwise

# Materials (Source content by path; see docs/valve-content.md).
FLOOR = "concrete/concretefloor011a"
WALL = "concrete/concretewall004a"
ISLAND_TOP = "concrete/concretefloor020a"
ISLAND_SIDE = "concrete/concretewall008a"
RAMP = "concrete/concretefloor033a"
RAMP_SIDE = "concrete/concretewall004a"
BANK = "concrete/concretefloor020a"
SCREEN = "dev/dev_tvmonitornonoise"   # shows the camera a func_monitor is linked to (256 x 256)
START_LINE = "dev/dev_hazzardstripe01a"
PAD = "dev/dev_hazzardstripe01a"   # bright paint for the boost pads

HALF = 3072        # interior is 6144 x 6144 between the sky walls
HEIGHT = 1024      # floor (z 0) to sky ceiling
SHELL = 64         # thickness of the sealing brushes
WALL_H = 128       # perimeter walls
INNER = HALF - SHELL   # drivable area is +-INNER
ISLAND = 1792      # central island spans +-ISLAND
LANE_MID = (INNER + ISLAND) // 2   # 2400, middle of each lane
FINISH_X = -1536   # start/finish line across the south lane, near its west end
TRIGGER_H = 512    # race triggers reach this high, well above the jump's arc


def monitor(m, x, y0, y1, z0, z1, thick=8, **kv):
    """Adds a func_monitor facing west (-x) at `x`, its picture filling the face once."""
    eid = m.id()
    solids = []
    # Seen from the west, right is south (-y) and down is -z: u runs 0-256 from y1 to y0, v from z1 to z0.
    su, sv = (y1 - y0) / 256, (z1 - z0) / 256
    screen = Face(SCREEN, scale=(-su, sv), shift=(y1 / su, z1 / sv))
    m.add(brushes.box(x, y0, z0, x + thick, y1, z1, {"top": NODRAW, "bottom": NODRAW, "side": NODRAW, "west": screen}),
          solids)
    m.entities.append((eid, "func_monitor", (x + thick / 2, (y0 + y1) / 2, (z0 + z1) / 2), kv, solids))


def build():
    m = Map()
    sky = {"top": SKY, "bottom": SKY, "side": SKY}

    # Shell: floor (seals the bottom), four sky walls and a sky ceiling. The floor under the start line is a
    # brush of its own, so the line's overlay touches few faces (vbsp allows an overlay 64).
    fl = {"top": FLOOR, "bottom": NODRAW, "side": NODRAW}
    fx0, fx1 = FINISH_X - 64, FINISH_X + 64
    m.box(-HALF, -HALF, -SHELL, fx0, HALF, 0, fl)
    m.box(fx1, -HALF, -SHELL, HALF, HALF, 0, fl)
    m.box(fx0, -HALF, -SHELL, fx1, -INNER, 0, fl)
    m.box(fx0, -ISLAND, -SHELL, fx1, HALF, 0, fl)
    line_floor = m.box(fx0, -INNER, -SHELL, fx1, -ISLAND, 0, fl)
    m.box(-HALF, -HALF, HEIGHT, HALF, HALF, HEIGHT + SHELL, sky)
    out = HALF + SHELL
    m.box(-out, -out, -SHELL, -HALF, out, HEIGHT + SHELL, sky)
    m.box(HALF, -out, -SHELL, out, out, HEIGHT + SHELL, sky)
    m.box(-HALF, -out, -SHELL, HALF, -HALF, HEIGHT + SHELL, sky)
    m.box(-HALF, HALF, -SHELL, HALF, out, HEIGHT + SHELL, sky)

    # Perimeter walls, 128 high, inside the sky walls.
    wall = {"top": WALL, "bottom": NODRAW, "side": WALL}
    m.box(-HALF, -HALF, 0, -INNER, HALF, WALL_H, wall)
    m.box(INNER, -HALF, 0, HALF, HALF, WALL_H, wall)
    m.box(-INNER, -HALF, 0, INNER, -INNER, WALL_H, wall)
    m.box(-INNER, INNER, 0, INNER, HALF, WALL_H, wall)

    # Central island: the track is the 1216-wide lane around it, driven counter-clockwise seen from above.
    m.box(-ISLAND, -ISLAND, 0, ISLAND, ISLAND, WALL_H, {"top": ISLAND_TOP, "bottom": NODRAW, "side": ISLAND_SIDE})

    # Banked curve in the south-east corner, from the south straight into the east lane, around the island's
    # corner. The outer 416 units of the turn are banked, rising to 128 at the outer wall (~17 degrees);
    # the inner 800 stay flat. Each piece is two triangular prisms, so every top face is planar.
    bank = {"top": BANK, "bottom": NODRAW, "side": RAMP_SIDE}
    cx, cy, r_in, r_out, rise = ISLAND, -ISLAND, 800, INNER - ISLAND, 128

    def bank_piece(i0, o0, h0, i1, o1, h1):
        # i*/o*: inner/outer edge points (x, y); h*: outer edge height; inner edge is on the floor (z 0).
        for tri, hts in (((i0, o0, o1), (0, h0, h1)), ((i0, o1, i1), (0, h1, 0))):
            pts = [tuple(int(round(c)) for c in p) for p in tri]
            if clockwise(pts):
                pts, hts = pts[::-1], hts[::-1]
            m.prism(pts, SINK, list(hts), bank)

    # Lead-in along the south straight: the bank grows from flat to full over 640 units.
    lead = 640
    ys = (cy - r_in, cy - r_out)
    xs = [cx - lead, cx - lead // 2, cx]
    hs = [0, rise // 2, rise]
    for k in range(2):
        bank_piece((xs[k], ys[0]), (xs[k], ys[1]), hs[k], (xs[k + 1], ys[0]), (xs[k + 1], ys[1]), hs[k + 1])
    # The curve: 12 segments from due south (-90 degrees) to due east (0).
    segs = 12
    for k in range(segs):
        a0 = math.radians(-90 + 90 * k / segs)
        a1 = math.radians(-90 + 90 * (k + 1) / segs)
        bank_piece((cx + r_in * math.cos(a0), cy + r_in * math.sin(a0)), (cx + r_out * math.cos(a0), cy + r_out * math.sin(a0)), rise,
                   (cx + r_in * math.cos(a1), cy + r_in * math.sin(a1)), (cx + r_out * math.cos(a1), cy + r_out * math.sin(a1)), rise)
    # Lead-out up the east lane, back down to flat.
    xs = (cx + r_in, cx + r_out)
    ys = [cy, cy + lead // 2, cy + lead]
    hs = [rise, rise // 2, 0]
    for k in range(2):
        bank_piece((xs[0], ys[k]), (xs[1], ys[k]), hs[k], (xs[0], ys[k + 1]), (xs[1], ys[k + 1]), hs[k + 1])

    # Gentle ramp in the east lane, driven north: up 96 over 544 (~10 degrees), a 384 plateau, down again.
    ramp = {"top": RAMP, "bottom": NODRAW, "side": RAMP_SIDE}
    rx0, rx1 = LANE_MID - 384, LANE_MID + 384
    y0, run, flat, h = -768, 544, 384, 96
    m.prism([(rx0, y0), (rx1, y0), (rx1, y0 + run), (rx0, y0 + run)], SINK, [0, 0, h, h], ramp)
    m.box(rx0, y0 + run, SINK, rx1, y0 + run + flat, h, ramp)
    y2 = y0 + run + flat
    m.prism([(rx0, y2), (rx1, y2), (rx1, y2 + run), (rx0, y2 + run)], SINK, [h, h, 0, 0], ramp)

    # Jump in the north lane, driven west: a kicker rising 112 over 240 (~25 degrees) that ends in a drop, a
    # 592 gap, then a landing ramp from 64 down to the floor over 768 (~4.8 degrees).
    jy0, jy1 = LANE_MID - 320, LANE_MID + 320
    kx0, kx1 = 656, 896
    m.prism([(kx0, jy0), (kx1, jy0), (kx1, jy1), (kx0, jy1)], SINK, [112, 0, 0, 112], ramp)
    lx0, lx1 = -704, 64
    m.prism([(lx0, jy0), (lx1, jy0), (lx1, jy1), (lx0, jy1)], SINK, [0, 64, 64, 0], ramp)

    # Boost pads on the south straight, across the racing line (y -2160): a bright 4-high slab for paint, with a
    # 64-high kart_boost_pad trigger over it. The first sits between the cones at x 0 and 512, the second
    # between the cones at x 512 and 1024. Cones are at y -2400, clear of the pads.
    pad_paint = {"top": PAD, "bottom": NODRAW, "side": PAD}
    for px in (192, 704):
        m.box(px, -2320, SINK, px + 256, -2000, 4, pad_paint)
        m.trigger("kart_boost_pad", px, -2320, px + 256, -2000, height=64, boost_duration="1.0", boost_scale="1.4",
                  cooldown="1.0")

    # Item boxes: two rows of 5 across a lane, 160 apart and 48 above the floor. One row sits in the east lane just
    # after the first (banked) corner, the other on the north back straight between the jump's landing and the
    # west corner.
    for i in range(5):
        off = (i - 2) * 160
        m.entity("kart_item_box", (LANE_MID + off, 400, 48), respawn_time="3")
        m.entity("kart_item_box", (-300, LANE_MID + off, 48), respawn_time="3")

    # Drift practice hairpin in the west lane (driven south): two staggered concrete barriers, each reaching 800
    # across the 1216-wide lane from one side, so the line weaves left, back right and out again.
    barrier_brush = {"top": WALL, "bottom": NODRAW, "side": WALL}
    m.box(-INNER, 560, 0, -INNER + 800, 640, WALL_H, barrier_brush)     # from the outer wall, gap on the island side
    m.box(-ISLAND - 800, -640, 0, -ISLAND, -560, WALL_H, barrier_brush)  # from the island, gap on the outer side

    # Race: 3 laps counter-clockwise. The start/finish line crosses the south lane at FINISH_X, and 5 checkpoints
    # follow round the loop, each full lane width (outer wall to island) and TRIGGER_H tall.
    m.entity("kart_race_manager", (FINISH_X, -LANE_MID, 64), targetname="race", laps="3", track_name="Kart Arena",
             music="music/hl2_song20_submix0.mp3")
    m.trigger("kart_finish", FINISH_X - 16, -INNER, FINISH_X + 16, -ISLAND, height=TRIGGER_H, targetname="finish")
    checkpoints = [
        ("x", 0),            # 1: middle of the south straight
        ("y", 1280),         # 2: east lane, after the gentle ramp
        ("x", 1536),         # 3: north lane, before the jump
        ("x", -1280),        # 4: north lane, after the landing
        ("y", 0),            # 5: middle of the west lane
    ]
    cone_spots = []
    for index, (axis, at) in enumerate(checkpoints, 1):
        if axis == "x":   # across the south or north lane
            y0, y1 = (-INNER, -ISLAND) if index == 1 else (ISLAND, INNER)
            m.trigger("kart_checkpoint", at - 16, y0, at + 16, y1, height=TRIGGER_H,
                      targetname="checkpoint%d" % index, index=str(index))
            cone_spots += [(at, y0 + 96), (at, y1 - 96)]
        else:             # across the east or west lane
            x0, x1 = (ISLAND, INNER) if at > 0 else (-INNER, -ISLAND)
            m.trigger("kart_checkpoint", x0, at - 16, x1, at + 16, height=TRIGGER_H,
                      targetname="checkpoint%d" % index, index=str(index))
            cone_spots += [(x0 + 96, at), (x1 - 96, at)]

    # Starting grid: 8 kart_start in a 2x4 grid, 96 apart, behind the line and facing east. Pole (grid 0) is on
    # the inside row, nearest the island.
    for g in range(8):
        row, col = divmod(g, 2)
        m.entity("kart_start", (FINISH_X - 96 - row * 96, -LANE_MID + 48 - col * 96, 8), angles="0 0 0", grid=str(g))
    # Start lights at both edges of the lane, far enough past the line to be in view from the grid, facing it.
    for y in (-ISLAND - 48, -INNER + 48):
        m.entity("kart_start_lights", (FINISH_X + 640, y, 0), angles="0 180 0")
    # Deathmatch spawns behind the grid, for players beyond the 8 grid slots: a row across the lane, facing east.
    sx = -ISLAND - 640
    for i in range(8):
        m.entity("info_player_deathmatch", (sx, -INNER + 160 + i * 128, 8), angles="0 0 0")

    # Racing line for the bots: a closed loop of kart_path_node, counter-clockwise like the race, 16 above the floor.
    # The straights run down the lanes (the south one nearer the island, clear of its cones); each corner is an arc
    # of radius 600 round the island's corner, driven a little slower, with a drift hint on the node before it.
    def corner(cx, cy, a0):
        return [(cx + 600 * math.cos(math.radians(a)), cy + 600 * math.sin(math.radians(a))) for a in (a0, a0 + 45, a0 + 90)]

    straight, arc = {"width": "256"}, {"width": "192", "speed_scale": "0.85"}
    hint = dict(straight, drift="1")
    nodes = [((FINISH_X, -2300), straight), ((-1100, -2170), straight), ((-500, -2160), straight),
             ((100, -2160), straight), ((700, -2170), straight), ((1250, -2330), hint)]
    nodes += [(p, arc) for p in corner(ISLAND, -ISLAND, -90)]
    nodes += [((2400, -1100), straight), ((2400, -300), straight), ((2400, 500), straight), ((2392, 1200), hint)]
    nodes += [(p, arc) for p in corner(ISLAND, ISLAND, 0)]
    nodes += [((1200, 2400), straight), ((400, 2400), straight), ((-300, 2400), straight), ((-1150, 2400), hint)]
    nodes += [(p, arc) for p in corner(-ISLAND, ISLAND, 90)]
    nodes += [((-2400, 1100), hint), ((-2000, 600), arc), ((-2800, -600), arc), ((-2392, -1200), straight)]
    nodes += [(p, arc) for p in corner(-ISLAND, -ISLAND, 180)]
    # Round the line off: a closed Catmull-Rom spline through the nodes above, 4 points per segment, so the path
    # flows round the map instead of running in straight chords. Drift hints stay on the original nodes only.
    def spline(n, t):
        (p0, p1, p2, p3) = n
        return tuple(0.5 * (2 * p1[k] + (p2[k] - p0[k]) * t + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t
                            + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in (0, 1))

    smooth, count = [], len(nodes)
    for i, (pt, kv) in enumerate(nodes):
        ctrl = [nodes[(i + d) % count][0] for d in (-1, 0, 1, 2)]
        smooth.append((pt, kv))
        for step in (1, 2, 3):
            smooth.append((spline(ctrl, step / 4), {k: v for k, v in kv.items() if k != "drift"}))
    nodes = smooth
    for i, ((x, y), kv) in enumerate(nodes):
        m.entity("kart_path_node", (int(round(x)), int(round(y)), 16), targetname="line%02d" % i,
                 next="line%02d" % ((i + 1) % len(nodes)), **kv)

    # Start line painted on the floor along the finish trigger: a 48-wide hazard stripe overlay, wall to island.
    w, l = 24, (INNER - ISLAND) // 2
    m.entity("info_overlay", (FINISH_X, -LANE_MID, 0), material=START_LINE.upper(), sides=str(line_floor["top"]),
             BasisOrigin="%d %d 0" % (FINISH_X, -LANE_MID), BasisNormal="0 0 1", BasisU="0 1 0", BasisV="1 0 0",
             StartU="0", EndU=str((2 * l) // 64), StartV="0", EndV="1",
             uv0="%d %d 0" % (-l, -w), uv1="%d %d 0" % (-l, w), uv2="%d %d 0" % (l, w), uv3="%d %d 0" % (l, -w),
             fademindist="-1", fademaxdist="0")

    # Leader screen: a 384 x 384 func_monitor on the island's south edge, facing the grid and the south straight, on
    # two posts and in a concrete frame. The camera chases the race leader; placed, it looks back over the grid.
    frame = {"top": WALL, "bottom": WALL, "side": WALL}
    sx0, sy0, sy1, sz0, sz1 = -256, -1760, -1376, 192, 576
    m.box(sx0 + 8, sy0 - 16, sz0 - 16, sx0 + 32, sy1 + 16, sz1 + 16, frame)          # back panel, 16 wider all round
    for y in (sy0 + 32, sy1 - 64):
        m.box(sx0 + 8, y, WALL_H, sx0 + 32, y + 32, sz0 - 16, frame)
    monitor(m, sx0, sy0, sy1, sz0, sz1, targetname="leader_screen", target="leader_camera")
    m.entity("kart_leader_camera", (-1000, -LANE_MID, 256), targetname="leader_camera", angles="15 180 0", FOV="75",
             chase_distance="220", chase_height="100", look_height="32")

    def prop(model, origin, yaw=0):
        m.entity("prop_static", origin, model=model, angles="0 %d 0" % yaw, solid="6", skin="0",
                 fademindist="-1", fadescale="1", disableshadows="0")

    def physics_prop(model, origin, yaw=0):
        # Models with physics-only collision (the cone) can't be prop_static; karts can knock these over.
        # The cone's origin is at its middle, so lift it to stand on the floor.
        origin = (origin[0], origin[1], origin[2] + 16)
        m.entity("prop_physics_multiplayer", origin, model=model, angles="0 %d 0" % yaw, skin="0",
                 physicsmode="1", fademindist="-1", fadescale="1")

    cone = "models/props_junk/trafficcone001a.mdl"
    barrier = "models/props_c17/concrete_barrier001a.mdl"
    lamp = "models/props_c17/lamppost03a_off.mdl"
    # A cone at each end of the start line and of every checkpoint.
    for x, y in [(FINISH_X, -INNER + 96), (FINISH_X, -ISLAND - 96)] + cone_spots:
        physics_prop(cone, (x, y, 0))
    # Cones down the middle of the straight, after the line.
    for x in range(FINISH_X + 512, ISLAND - 640, 512):
        physics_prop(cone, (x, -LANE_MID, 0))
    # Barriers at the island's three square corners, at 45 degrees.
    for (x, y), yaw in (((-ISLAND - 96, -ISLAND - 96), 45), ((-ISLAND - 96, ISLAND + 96), -45), ((ISLAND + 96, ISLAND + 96), 45)):
        prop(barrier, (x, y, 0), yaw)
    # Barriers beside the jump's landing zone.
    for x in (lx0 + 128, lx0 + 384, lx0 + 640):
        prop(barrier, (x, jy0 - 64, 0), 0)
        prop(barrier, (x, jy1 + 64, 0), 0)
    # Barriers along the loop's outer edge, against the perimeter walls (the model is long along its y axis),
    # except in the lamppost corners and on the banked south-east curve.
    edge = INNER - 32
    for t in range(-2560, 2561, 512):
        if t < ISLAND - 640:
            prop(barrier, (t, -edge, 0), 90)       # south
        if t > -ISLAND + 640:
            prop(barrier, (edge, t, 0), 0)         # east
        prop(barrier, (t, edge, 0), 90)            # north
        if abs(t) != 512:
            prop(barrier, (-edge, t, 0), 0)        # west, except where the hairpin's barriers meet the wall
    # Lampposts in the arena's corners and the middle of each island side.
    c = INNER - 96
    for x, y in ((-c, -c), (c, -c), (c, c), (-c, c)):
        prop(lamp, (x, y, 0), int(math.degrees(math.atan2(-y, -x))))
    for x, y, yaw in ((0, -ISLAND - 32, -90), (ISLAND + 32, 0, 0), (0, ISLAND + 32, 90), (-ISLAND - 32, 0, 180)):
        prop(lamp, (x, y, 0), yaw)

    m.entity("light_environment", (0, 0, 768), angles="0 225 0", pitch="-50",
             _light="255 238 214 350", _lightHDR="-1 -1 -1 1", _lightscaleHDR="1",
             _ambient="150 170 200 90", _ambientHDR="-1 -1 -1 1", _AmbientScaleHDR="1", SunSpreadAngle="5")
    m.entity("env_cubemap", (-ISLAND - 256, -LANE_MID, 64), cubemapsize="0")
    m.entity("env_cubemap", (0, LANE_MID, 64), cubemapsize="0")
    return m


if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "kart_arena.vmf")
    build().save(path)
    print("wrote", path)
