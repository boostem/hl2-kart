"""Brush shapes and their faces: what each side of a brush looks like and where it lies.

Wherever a brush takes materials (`mats`) it accepts one value for every face, or a dict by face name:

- "top" and "bottom"
- "side": every side, or a list with one value per side, in the order of the base's edges
  (edge i runs from base vertex i to vertex i + 1)
- boxes only: "south", "east", "north" and "west", which win over "side"

A value is a material path, or a `Face` for control over the texture and lightmap too.
"""
import math
from dataclasses import dataclass

from .geom import centroid

# Tool materials.
NODRAW = "tools/toolsnodraw"
SKY = "tools/toolsskybox"
TRIGGER = "tools/toolstrigger"

SINK = -16         # start brushes that sit on the floor (z 0) this far into it, so no face is degenerate

COMPASS = ("south", "east", "north", "west")   # a box's sides, in the order of its base's edges


def smoothing_mask(groups):
    """The VMF bit mask for smoothing group numbers as Hammer shows them, e.g. (1, 3) -> 5.

    vrad smooths the light across an edge if its two faces share a group from 1 to 24. Sharing one from 25 to 31
    forces a hard edge. Group 32 is refused: vbsp reads the mask as a signed number, which it would overflow."""
    mask = 0
    for group in groups:
        if not 1 <= group <= 31:
            raise ValueError("smoothing group %r is not between 1 and 31" % (group,))
        mask |= 1 << (group - 1)
    return mask


def pair(value):
    """(value, value) for a number, or the (u, v) pair itself."""
    return (value, value) if isinstance(value, (int, float)) else tuple(value)


@dataclass(frozen=True)
class Face:
    """How one face looks. The defaults are Hammer's.

    material: material path without "materials/" and ".vmt".
    scale: world units per texel; a number, or (u, v). Smaller is a finer texture, negative mirrors it.
    shift: texture offset in texels, (u, v).
    rotation: degrees the texture axes turn, from the u axis towards the v axis.
    lightmap: world units per lightmap texel, a whole number from 1. Smaller is sharper shadows and a bigger map.
    smoothing: smoothing group numbers, e.g. (1,); see smoothing_mask()."""
    material: str
    scale: float | tuple = 0.25
    shift: tuple = (0, 0)
    rotation: float = 0
    lightmap: int = 16
    smoothing: tuple = ()

    def __post_init__(self):
        if 0 in pair(self.scale):
            raise ValueError("texture scale can't be 0")
        if self.lightmap != int(self.lightmap) or self.lightmap < 1:
            raise ValueError("lightmap scale %r is not a whole number from 1" % (self.lightmap,))
        smoothing_mask(self.smoothing)

    def axes(self, normal):
        """The VMF "uaxis" and "vaxis" values for this face, given its outward normal."""
        u, v = world_axes(normal)
        if self.rotation:
            c, s = math.cos(math.radians(self.rotation)), math.sin(math.radians(self.rotation))
            u, v = (tuple(c * p + s * q for p, q in zip(u, v)), tuple(c * q - s * p for p, q in zip(u, v)))
        return tuple("[%s %s] %s" % (" ".join(num(c) for c in axis), num(shift), num(scale))
                     for axis, shift, scale in zip((u, v), pair(self.shift), pair(self.scale)))


def num(value):
    """A number as VMF text, with rounding noise and negative zero removed."""
    return "%g" % (round(value, 6) + 0)


def world_axes(normal):
    """Hammer's world-aligned texture axes (u, v) for a face normal: from above, or from the nearest side."""
    ax, ay, az = (abs(c) for c in normal)
    if az >= ax and az >= ay:
        return (1, 0, 0), (0, -1, 0)
    if ax >= ay:
        return (0, 1, 0), (0, 0, -1)
    return (1, 0, 0), (0, 0, -1)


def face(value):
    """A Face from a Face or a bare material path."""
    return value if isinstance(value, Face) else Face(value)


@dataclass
class Side:
    """One side of a brush: its Face and its corners in order."""
    face: Face
    loop: list


@dataclass
class Brush:
    """A convex brush. `sides` are bottom, top, then one per edge of the base; `centre` is a point inside."""
    sides: list
    centre: tuple


def side_faces(mats, count, names=()):
    """The faces of a brush with `count` sides, as (bottom, top, [side, ...]). `mats`: see the module's docs."""
    if not isinstance(mats, dict):
        mats = {"top": mats, "bottom": mats, "side": mats}
    unknown = set(mats) - {"top", "bottom", "side", *names}
    if unknown:
        raise ValueError("unknown face names: %s" % ", ".join(sorted(unknown)))
    sides = mats.get("side")
    if not isinstance(sides, (list, tuple)):
        sides = [sides] * count
    if len(sides) != count:
        raise ValueError("%d side materials for a brush with %d sides" % (len(sides), count))
    sides = [mats.get(name, side) for name, side in zip(names, sides)] if names else sides
    if None in sides:
        raise ValueError("a side has no material")
    return face(mats["bottom"]), face(mats["top"]), [face(s) for s in sides]


def prism(base, z0, top, mats, names=()):
    """A Brush from a convex polygon `base` of (x, y), counter-clockwise from above, from z0 up to a planar top.

    `top` is one height per base vertex; they must lie on a plane. `names` optionally names the sides for
    `mats`, one per base edge."""
    n = len(base)
    if len(top) != n:
        raise ValueError("%d top heights for a base with %d vertices" % (len(top), n))
    low = [(x, y, z0) for x, y in base]
    high = [(x, y, z) for (x, y), z in zip(base, top)]
    bottom_face, top_face, faces = side_faces(mats, n, names)
    sides = [Side(bottom_face, low[::-1]), Side(top_face, high)]
    for i in range(n):
        j = (i + 1) % n
        sides.append(Side(faces[i], [low[i], low[j], high[j], high[i]]))
    return Brush(sides, centroid(low + high))


def box(x0, y0, z0, x1, y1, z1, mats):
    """An axis-aligned Brush from (x0, y0, z0) to (x1, y1, z1), low corner first."""
    return prism([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], z0, [z1] * 4, mats, COMPASS)
