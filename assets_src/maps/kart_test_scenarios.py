#!/usr/bin/env python3
"""Writes kart_test_scenarios.vmf, the flat map the scenario tests drive on (tools/test/scenarios/,
docs/agent-sdk.md).

usage: python3 assets_src/maps/kart_test_scenarios.py [out.vmf]   (default: next to this script)

Two parts, both flat, with a wall between them:

  track      north. A rectangle lap round an island, driven counter-clockwise: finish line and three
             checkpoints, eight grid slots, a racing line, a boost pad in the west lane and a
             kart_respawn_zone in the south-west corner.
  skid pad   south. Open concrete for handling tests, with a strip of grass along its east side and one
             item box.

The numbers the tests use are in SPOTS at the end and are written to kart_test_scenarios.json next to
the VMF. Uses the kartmap brush and VMF writer, with kart_arena.py's materials. Standard library only.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kart_arena import FLOOR, ISLAND_SIDE, ISLAND_TOP, Map, NODRAW, PAD, SKY, START_LINE, WALL  # noqa: E402

GRASS = "nature/grassfloor002a"   # $surfaceprop dirt: off-road

X = 3072            # interior: x from -X to X
Y_TOP = 1536        # the track is y from -Y_TOP to Y_TOP
Y_PAD = -4672       # the skid pad is y from Y_PAD to -Y_TOP - 64 (the wall between them)
HEIGHT = 1024
SHELL = 64
WALL_H = 128
TRIGGER_H = 256
ISLAND_X, ISLAND_Y = 2304, 768   # the island spans +-ISLAND_X, +-ISLAND_Y: the lanes are 768 wide
LANE = 1152         # middle y of the south and north lanes
SIDE = 2688         # middle x of the east and west lanes
FINISH_X = -1536
GRASS_X = 1792      # the skid pad's grass is x from here to the east wall
PAD_TOP = -Y_TOP - 64

SPOTS = {
    # Skid pad: open concrete, its middle, and the grass strip along the east wall.
    "pad": {"mins": [-X + 64, Y_PAD + 64], "maxs": [GRASS_X, PAD_TOP], "center": [-640, -3104, 8]},
    "grass": {"mins": [GRASS_X, Y_PAD + 64], "maxs": [X - 64, PAD_TOP], "center": [2400, -3104, 8]},
    "pad_west_wall_x": -X + 64,   # the face of the wall at the pad's west end
    "item_box": [-640, -2048, 48],
    # Track.
    "boost_pad": {"mins": [-2560, -128], "maxs": [-2368, 128]},
    "respawn_zone": {"mins": [-3008, -1472], "maxs": [-2816, -1280]},
    "finish_x": FINISH_X,
    "lane_y": -LANE,              # the south lane's middle: the start straight, driven east
}


def build():
    m = Map()
    sky = {"top": SKY, "bottom": SKY, "side": SKY}
    floor = {"top": FLOOR, "bottom": NODRAW, "side": NODRAW}
    grass = {"top": GRASS, "bottom": NODRAW, "side": NODRAW}
    wall = {"top": WALL, "bottom": NODRAW, "side": WALL}

    # Floor: the start line's piece is a brush of its own for its overlay, the grass another.
    f0, f1 = FINISH_X - 64, FINISH_X + 64
    m.box(-X, PAD_TOP, -SHELL, f0, Y_TOP, 0, floor)
    m.box(f1, PAD_TOP, -SHELL, X, Y_TOP, 0, floor)
    m.box(f0, -ISLAND_Y, -SHELL, f1, Y_TOP, 0, floor)
    m.box(f0, PAD_TOP, -SHELL, f1, -Y_TOP, 0, floor)
    line_floor = m.box(f0, -Y_TOP, -SHELL, f1, -ISLAND_Y, 0, floor)
    m.box(-X, Y_PAD, -SHELL, GRASS_X, PAD_TOP, 0, floor)
    m.box(GRASS_X, Y_PAD, -SHELL, X, PAD_TOP, 0, grass)

    # Sky box.
    m.box(-X, Y_PAD, HEIGHT, X, Y_TOP, HEIGHT + SHELL, sky)
    m.box(-X - SHELL, Y_PAD - SHELL, -SHELL, -X, Y_TOP + SHELL, HEIGHT + SHELL, sky)
    m.box(X, Y_PAD - SHELL, -SHELL, X + SHELL, Y_TOP + SHELL, HEIGHT + SHELL, sky)
    m.box(-X, Y_PAD - SHELL, -SHELL, X, Y_PAD, HEIGHT + SHELL, sky)
    m.box(-X, Y_TOP, -SHELL, X, Y_TOP + SHELL, HEIGHT + SHELL, sky)

    # Walls: round both parts, between them, and the island.
    m.box(-X, Y_PAD, 0, -X + 64, Y_TOP, WALL_H, wall)
    m.box(X - 64, Y_PAD, 0, X, Y_TOP, WALL_H, wall)
    m.box(-X + 64, Y_PAD, 0, X - 64, Y_PAD + 64, WALL_H, wall)
    m.box(-X + 64, Y_TOP - 64, 0, X - 64, Y_TOP, WALL_H, wall)
    m.box(-X + 64, PAD_TOP, 0, X - 64, -Y_TOP, WALL_H, wall)
    m.box(-ISLAND_X, -ISLAND_Y, 0, ISLAND_X, ISLAND_Y, WALL_H, {"top": ISLAND_TOP, "bottom": NODRAW, "side": ISLAND_SIDE})

    # Race: counter-clockwise, east along the south lane first.
    m.entity("kart_race_manager", (FINISH_X, -LANE, 64), targetname="race", laps="2", track_name="Scenario Test")
    m.trigger("kart_finish", FINISH_X - 16, -Y_TOP + 64, FINISH_X + 16, -ISLAND_Y, height=TRIGGER_H, targetname="finish")
    for index, box in enumerate([
        (1520, -Y_TOP + 64, 1552, -ISLAND_Y),       # 1: south lane, before the first corner
        (1520, ISLAND_Y, 1552, Y_TOP - 64),         # 2: north lane, after the second corner
        (-1552, ISLAND_Y, -1520, Y_TOP - 64),       # 3: north lane, before the third corner
    ], 1):
        m.trigger("kart_checkpoint", *box, height=TRIGGER_H, targetname="checkpoint%d" % index, index=str(index))
    for g in range(8):
        row, col = divmod(g, 2)
        m.entity("kart_start", (FINISH_X - 96 - row * 96, -LANE + 48 - col * 96, 8), angles="0 0 0", grid=str(g))
    for i in range(8):
        m.entity("info_player_deathmatch", (-2048 + i * 128, -2304, 8), angles="0 270 0")

    pad, zone = SPOTS["boost_pad"], SPOTS["respawn_zone"]
    m.box(*pad["mins"], -8, *pad["maxs"], 4, {"top": PAD, "bottom": NODRAW, "side": PAD})
    m.trigger("kart_boost_pad", *pad["mins"], *pad["maxs"], height=64, boost_duration="1.0", boost_scale="1.4", cooldown="1.0")
    m.trigger("kart_respawn_zone", *zone["mins"], *zone["maxs"], height=128)
    m.entity("kart_item_box", tuple(SPOTS["item_box"]), respawn_time="3")

    # Racing line, 16 above the road: the lanes' middles, the corners cut a little.
    pts = [(FINISH_X, -LANE), (0, -LANE), (1536, -LANE), (2240, -LANE), (2560, -1024), (SIDE, -704),
           (SIDE, 0), (SIDE, 704), (2560, 1024), (2240, LANE), (1536, LANE), (0, LANE), (-1536, LANE),
           (-2240, LANE), (-2560, 1024), (-SIDE, 704), (-SIDE, 0), (-SIDE, -704), (-2560, -1024), (-2240, -LANE)]
    for i, (x, y) in enumerate(pts):
        m.entity("kart_path_node", (x, y, 16), targetname="line%02d" % i, next="line%02d" % ((i + 1) % len(pts)),
                 width="192")

    # Start line painted on the floor along the finish trigger.
    w, l, y = 24, (Y_TOP - ISLAND_Y) // 2, -LANE
    m.entity("info_overlay", (FINISH_X, y, 0), material=START_LINE.upper(), sides=str(line_floor["top"]),
             BasisOrigin="%d %d 0" % (FINISH_X, y), BasisNormal="0 0 1", BasisU="0 1 0", BasisV="1 0 0",
             StartU="0", EndU=str((2 * l) // 64), StartV="0", EndV="1",
             uv0="%d %d 0" % (-l, -w), uv1="%d %d 0" % (-l, w), uv2="%d %d 0" % (l, w), uv3="%d %d 0" % (l, -w),
             fademindist="-1", fademaxdist="0")

    m.entity("light_environment", (0, 0, 768), angles="0 225 0", pitch="-50",
             _light="255 238 214 350", _lightHDR="-1 -1 -1 1", _lightscaleHDR="1",
             _ambient="150 170 200 90", _ambientHDR="-1 -1 -1 1", _AmbientScaleHDR="1", SunSpreadAngle="5")
    m.entity("env_cubemap", (FINISH_X, -LANE, 64), cubemapsize="0")
    return m


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "kart_test_scenarios.vmf")
    build().save(path)
    with open(os.path.splitext(path)[0] + ".json", "w") as f:
        json.dump(SPOTS, f, indent=2)
        f.write("\n")
    print("wrote", path)
