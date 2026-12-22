#!/usr/bin/env python3
"""Tests for kartmap/ and the map scripts. Standard library only.

usage: python3 assets_src/maps/test_kartmap.py
"""
import io
import os
import re
import unittest

import kart_arena
import kart_bg
from kartmap import Face, Map, ccw, smoothing_mask

HERE = os.path.dirname(os.path.abspath(__file__))


def text(m):
    f = io.StringIO()
    m.write(f)
    return f.getvalue()


def sides(m):
    """The keyvalues of every brush side in the written map, in order: bottom, top, south, east, north, west."""
    return [dict(re.findall(r'"(\w+)" "([^"]*)"', s)) for s in re.findall(r"\bside\n\t+\{(.*?)\}", text(m), re.S)]


def cube(mats):
    m = Map()
    m.box(0, 0, 0, 64, 64, 64, mats)
    return sides(m)


class CommittedMaps(unittest.TestCase):
    def check(self, module, name):
        with open(os.path.join(HERE, name), newline="") as f:
            self.assertTrue(text(module.build()) == f.read(), "%s is out of date: run its script" % name)

    def test_arena(self):
        self.check(kart_arena, "kart_arena.vmf")

    def test_background(self):
        self.check(kart_bg, "kart_bg.vmf")


class Faces(unittest.TestCase):
    def test_defaults(self):
        top = cube("dev/a")[1]
        self.assertEqual((top["material"], top["uaxis"], top["vaxis"]), ("DEV/A", "[1 0 0 0] 0.25", "[0 -1 0 0] 0.25"))
        self.assertEqual((top["rotation"], top["lightmapscale"], top["smoothing_groups"]), ("0", "16", "0"))

    def test_every_setting(self):
        top = cube({"top": Face("dev/a", scale=(0.5, -1), shift=(16, 32.5), rotation=90, lightmap=4, smoothing=(1, 3)),
                    "bottom": "dev/b", "side": "dev/c"})[1]
        self.assertEqual((top["uaxis"], top["vaxis"]), ("[0 -1 0 16] 0.5", "[-1 0 0 32.5] -1"))
        self.assertEqual((top["rotation"], top["lightmapscale"], top["smoothing_groups"]), ("90", "4", "5"))

    def test_material_per_face(self):
        faces = cube({"top": "t", "bottom": "b", "side": "s", "east": "e"})
        self.assertEqual([f["material"] for f in faces], ["B", "T", "S", "E", "S", "S"])
        faces = cube({"top": "t", "bottom": "b", "side": ["1", "2", "3", Face("4")]})
        self.assertEqual([f["material"] for f in faces], ["B", "T", "1", "2", "3", "4"])

    def test_bad_values(self):
        for bad in ({"scale": 0}, {"scale": (1, 0)}, {"lightmap": 0}, {"lightmap": 2.5}, {"smoothing": (32,)}):
            with self.assertRaises(ValueError, msg=bad):
                Face("dev/a", **bad)
        for bad in ({"top": "t", "bottom": "b", "sides": "s"}, {"top": "t", "bottom": "b", "side": ["s"]},
                    {"top": "t", "bottom": "b", "east": "e"}):
            with self.assertRaises(ValueError, msg=bad):
                cube(bad)

    def test_helpers(self):
        self.assertEqual(smoothing_mask((1, 2, 31)), 3 | 1 << 30)
        self.assertEqual(ccw([(0, 0), (0, 1), (1, 1)]), [(1, 1), (0, 1), (0, 0)])


if __name__ == "__main__":
    unittest.main()
