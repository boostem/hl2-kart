"""Assemble the imported props from the downloaded packs, as GLB files for tools/blender/import_model.py.

    blender -b -P assets_src/props_imported/prepare.py -- <asset cache> <output folder> <prop>...

Run by build_all.py. The pack's models are single pieces in flat pastel colours, so this resizes and combines them,
gives them the dressing kit's colours, and adds the collision: every UCX_ mesh becomes one convex piece. Everything
here is in the finished prop's frame: units, front towards +X, origin on the floor.
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

CACHE, OUT, *NAMES = sys.argv[sys.argv.index("--") + 1:]
KENNEY = os.path.join(CACHE, "kenney-racing-kit", "files", "Models", "GLTF format")
TYRE = os.path.join(CACHE, "polyhaven-old-tyre", "files", "old_tyre_1k.gltf")
GAP = 0.05  # between collision pieces: studiomdl merges pieces that share vertices

# the kit's material -> sRGB colour
COLOURS = {
    "grey": (0.60, 0.59, 0.55),
    "_defaultMat": (0.70, 0.68, 0.62),
    "red": (0.52, 0.12, 0.08),
    "road": (0.13, 0.13, 0.13),
    "glass": (0.10, 0.13, 0.15),
    "pylon": (0.78, 0.30, 0.06),
    "bark": (0.36, 0.26, 0.17),
    "yellow": (0.80, 0.58, 0.12),
    "lamp": (0.92, 0.90, 0.78),
}


def material(name):
    mat = bpy.data.materials.get("kart_" + name)
    if not mat:
        mat = bpy.data.materials.new("kart_" + name)
        mat.use_nodes = True
        rgb = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in COLOURS.get(name, (1, 1, 1))]
        mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*rgb, 1)
    return mat


def add(name, me):
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def load(path):
    """The model's parts, by object name, as meshes in the source's own coordinates."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    bpy.context.view_layer.update()
    out = {}
    new = [o for o in bpy.data.objects if o not in before]
    for ob in new:
        if ob.type == "MESH":
            me = ob.data.copy()
            me.transform(ob.matrix_world)
            out[ob.name.split("(")[0]] = me
    for ob in new:
        bpy.data.objects.remove(ob)
    return out


def kenney(model, scale, recolour=None, floor=-0.01, turn=90):
    """A model of the Racing Kit, centred on the origin, its front (-Y) turned to +X, `floor` at height 0. Materials
    become ours; recolour maps the kit's names to other ones."""
    parts = load(os.path.join(KENNEY, model + ".glb"))
    points = [v.co for me in parts.values() for v in me.vertices]
    centre = [(min(p[i] for p in points) + max(p[i] for p in points)) / 2 for i in (0, 1)]
    m = (Matrix.Rotation(math.radians(turn), 4, "Z") @ Matrix.Scale(scale, 4)
         @ Matrix.Translation((-centre[0], -centre[1], -floor)))
    for me in parts.values():
        me.transform(m)
        for i, mat in enumerate(me.materials):
            name = mat.name.split(".")[0]
            me.materials[i] = material((recolour or {}).get(name, name))
    return parts if len(parts) > 1 else next(iter(parts.values()))


def edit(me, fn):
    bm = bmesh.new()
    bm.from_mesh(me)
    fn(bm)
    bm.to_mesh(me)
    bm.free()
    return me


def no_underside(me):
    """Drop the faces nobody sees, so that they take no room in the texture."""
    lo = min(v.co.z for v in me.vertices)
    return edit(me, lambda bm: bmesh.ops.delete(bm, geom=[
        f for f in bm.faces if f.normal.z < -0.99 and all(v.co.z < lo + 0.01 for v in f.verts)], context="FACES"))


def moved(me, *offset):
    me = me.copy()
    me.transform(Matrix.Translation(offset))
    return me


def box(name, colour, lo, hi):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bm.to_mesh(me)
    bm.free()
    lo, hi = Vector(lo), Vector(hi)
    me.transform(Matrix.Translation((lo + hi) / 2) @ Matrix.Diagonal((hi - lo).to_4d()))
    me.materials.append(material(colour))
    return add(name, me)


def mesh(name, colour, verts, faces):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.materials.append(material(colour))
    return add(name, me)


def quad_uvs(me, slot_name, corner, right, up):
    """Planar UVs for the faces of one material: 0..1 from corner along right and up. Seen from behind, u runs the
    other way, so that letters read right from both sides."""
    corner, right, up = Vector(corner), Vector(right), Vector(up)
    front = right.cross(up)
    uv = (me.uv_layers.active or me.uv_layers.new(name="UVMap")).data
    for poly in me.polygons:
        if me.materials[poly.material_index].name != "kart_" + slot_name:
            continue
        for li in poly.loop_indices:
            p = me.vertices[me.loops[li].vertex_index].co - corner
            u, v = p.dot(right) / right.length_squared, p.dot(up) / up.length_squared
            uv[li].uv = (u if poly.normal.dot(front) > 0 else 1 - u, v)


def bounds(me):
    return [Vector(f(v.co[i] for v in me.vertices) for i in range(3)) for f in (min, max)]


def hull(points):
    me = bpy.data.meshes.new("UCX")
    bm = bmesh.new()
    for p in points:
        bm.verts.new(p)
    bmesh.ops.convex_hull(bm, input=bm.verts)
    bm.to_mesh(me)
    bm.free()
    add("UCX_%d" % len([o for o in bpy.data.objects if o.name.startswith("UCX_")]), me)


def hull_box(lo, hi):
    g = GAP / 2
    hull([(x, y, z) for x in (lo[0] + g, hi[0] - g) for y in (lo[1] + g, hi[1] - g) for z in (lo[2] + g, hi[2] - g)])


def hull_profile(profile, y0, y1):
    """A convex (x, z) outline, extruded along Y."""
    hull([(x, y, z) for x, z in profile for y in (y0 + GAP / 2, y1 - GAP / 2)])


# --- the props ---

def grandstand_small():
    s = 256
    add("stand", no_underside(kenney("grandStand", s)))
    hull_profile([(128, 0), (128, 0.21 * s), (-0.096 * s, 0.746 * s), (-0.096 * s, 0)], -128, 128)
    hull_box((-128, -128, 0), (-0.096 * s, 128, 0.896 * s))


def grandstand_large():
    s = 256
    me = no_underside(kenney("grandStandCovered", s))
    for y in (-s, 0, s):
        add("stand", moved(me, 0, y, 0))
    x0, x1 = -0.51 * s, 0.51 * s
    hull_profile([(0.49 * s, 0), (0.49 * s, 0.21 * s), (-0.106 * s, 0.746 * s), (-0.106 * s, 0)], -1.5 * s, 1.5 * s)
    hull_box((x0, -1.5 * s, 0), (-0.106 * s, 1.5 * s, 1.03 * s))
    hull_box((x0, -1.5 * s, 1.03 * s), (x1, 1.5 * s, 1.18 * s))


def pit_garage():
    s = 320
    me = no_underside(kenney("pitsGarage", s, {"tankco": "panel"}, floor=0.009))  # the floor is flush with the road
    lo, hi = bounds(me)
    quad_uvs(me, "panel", (hi.x, -s / 2, (0.534 - 0.009) * s), (0, s, 0), (0, 0, 0.156 * s))
    add("garage", me)
    front, back, top = hi.x, lo.x, hi.z
    beam = (0.385 - 0.009) * s
    wall = 0.085 * s
    hull_box((back, -s / 2, 0), (front - 0.09 * s, -s / 2 + wall, beam))
    hull_box((back, s / 2 - wall, 0), (front - 0.09 * s, s / 2, beam))
    hull_box((back, -s / 2 + wall, 0), (back + wall, s / 2 - wall, beam))
    hull_box((front - 0.175 * s, -0.042 * s, 0), (front - 0.09 * s, 0.042 * s, beam))
    hull_box((back, -s / 2, beam), (front, s / 2, top))


def tent():
    s = 192
    me = kenney("tent", s)
    add("tent", me)
    h, leg, eave = s / 2, 0.02 * s, 0.43 * s
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sorted((sx * h, sx * (h - leg))), sorted((sy * h, sy * (h - leg)))
            hull_box((x[0], y[0], 0), (x[1], y[1], eave))
    hull([(x, y, z) for x in (-h, h) for y in (-h, h) for z in (eave + GAP, 0.52 * s)] + [(0, 0, 0.7 * s)])


def rail_mesh():
    """Along X, front towards +Y."""
    return kenney("railDouble", 128, {"grey": "_defaultMat"}, turn=180)


def guard_rail_straight():
    me = rail_mesh()
    add("rail", me)
    hull_box(*bounds(me))


def guard_rail_curve(radius=256, sections=3, steps=4):
    """A quarter circle round the origin from (0, -radius) to (radius, 0), like tire_wall_corner; front inwards."""
    lo, hi = bounds(rail_mesh())
    length = hi.x - lo.x
    arc = math.pi / 2 / sections

    def bend(p, section):
        a = -math.pi / 2 + arc * (section + (p[0] - lo.x) / length)
        r = radius - p[1]
        return Vector((r * math.cos(a), r * math.sin(a), p[2]))

    for section in range(sections):
        me = rail_mesh()

        def cut(bm):
            for i in range(1, steps):
                bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=0.001,
                                       plane_co=(lo.x + length * i / steps, 0, 0), plane_no=(1, 0, 0))
        edit(me, cut)
        for v in me.vertices:
            v.co = bend(v.co, section)
        add("rail", me)
        for i in range(steps):
            x = [lo.x + length * i / steps + GAP, lo.x + length * (i + 1) / steps - GAP]
            hull([bend((px, py, pz), section) for px in x for py in (lo.y, hi.y) for pz in (lo.z, hi.z)])


def tire_stack(count=5, triangles=500):
    """Loose old tyres, each a bit out of line. Keeps the scan's texture."""
    source = next(iter(load(TYRE).values()))
    image = next(n.image for n in source.materials[0].node_tree.nodes
                 if n.type == "TEX_IMAGE" and "diff" in n.image.name)
    mat = material("tyre")
    node = mat.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    mat.node_tree.links.new(node.outputs[0], mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    source.materials[0] = mat
    edit(source, lambda bm: bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5))
    ob = add("tyre", source)
    mod = ob.modifiers.new("decimate", "DECIMATE")
    mod.ratio = triangles / sum(len(p.vertices) - 2 for p in source.polygons)
    low = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(ob)
    low.transform(Matrix.Scale(26 / 0.6, 4) @ Matrix.Rotation(math.pi / 2, 4, "X"))  # lying flat, 26 across
    lo, hi = bounds(low)
    step = (hi.z - lo.z) * 0.97
    for i in range(count):
        me = low.copy()
        a = i * 2.4
        me.transform(Matrix.Translation((0.9 * math.cos(a * 1.7), 0.9 * math.sin(a * 1.7), step * i - lo.z))
                     @ Matrix.Rotation(a, 4, "Z"))
        add("tyre", me)
    top = step * count
    hull([(13.5 * math.cos(math.pi * k / 4 + math.pi / 8), 13.5 * math.sin(math.pi * k / 4 + math.pi / 8), z)
          for k in range(8) for z in (0, top)])


def pole(scale, y=0):
    """The kit's flag pole without its flag, centred on (0, y); returns its height."""
    parts = kenney("flagCheckers", scale)
    me = parts["Group"]
    lo, hi = bounds(me)
    add("pole", moved(me, -(lo.x + hi.x) / 2, y - (lo.y + hi.y) / 2, 0))
    hull_box((-3, y - 3, 0), (3, y + 3, hi.z))
    return hi.z, parts["flagCheckers"]


def flag_pole():
    top, flag = pole(160)
    lo, hi = bounds(flag)
    w, h = 76, 46
    flag.transform(Matrix.Translation((0, 2, top - h - 6))
                   @ Matrix.Diagonal((1.8, w / (hi.y - lo.y), h / (hi.z - lo.z), 1))
                   @ Matrix.Translation((-(lo.x + hi.x) / 2, -lo.y, -lo.z)))
    flag.materials[0].name = "kart_panel"
    lo, hi = bounds(flag)
    quad_uvs(flag, "panel", (0, lo.y, lo.z), (0, w, 0), (0, 0, h))
    add("flag", flag)


def banner_line(span=256, sag=18, pennants=14):
    """Bunting between two of the flag poles. The pennants are ours: the kit has none."""
    for y in (-span / 2, span / 2):
        top, _ = pole(140, y)

    def rope(t):
        return Vector((0, (t - 0.5) * span, top - 6 - sag * 4 * t * (1 - t)))

    n = pennants * 2
    verts, faces = [], []
    for i in range(n + 1):
        c = rope(i / n)
        verts += [c + Vector((0.6 * math.cos(a), 0, 0.6 * math.sin(a))) for a in (0.5, 2.6, 4.7)]
    for i in range(n):
        for k in range(3):
            a, b = i * 3 + k, i * 3 + (k + 1) % 3
            faces.append((a, a + 3, b + 3, b))
    mesh("rope", "road", verts, faces)
    for i in range(pennants):
        a, b = rope((i + 0.08) / pennants), rope((i + 0.92) / pennants)
        tip = (a + b) / 2 + Vector((3 if i % 2 else -3, 0, -18))
        front = Vector((0.1, 0, 0))
        mesh("pennant", ("red", "_defaultMat", "yellow")[i % 3],
             [a + front, b + front, tip + front, a - front, b - front, tip - front], [(0, 2, 1), (3, 4, 5)])


def billboard():
    s = 256
    me = kenney("billboard", s, {"tankco": "panel"})
    lo, hi = bounds(me)
    quad_uvs(me, "panel", (hi.x, -s / 2, 0.5 * s), (0, s, 0), (0, 0, 0.5 * s))
    add("billboard", me)
    hull_box((hi.x - 0.04 * s, -s / 2, 0.5 * s), (hi.x, s / 2, s))
    front = hi.x - 0.04 * s
    legs = [v.co.y for v in me.vertices if v.co.z < 1]
    for y0, y1 in ((min(legs), min(legs) + 0.032 * s), (max(legs) - 0.032 * s, max(legs))):
        hull_profile([(front, 0), (lo.x, 0), (lo.x, 0.032 * s), (front - 0.032 * s, 0.5 * s - GAP),
                      (front, 0.5 * s - GAP)], y0, y1)


def floodlight_tower():
    me = kenney("lightPostLarge", 480, {"_defaultMat": "lamp", "pylon": "yellow"})
    base = [v.co for v in me.vertices if v.co.z < 1]
    x, y = [sum(f(p[i] for p in base) for f in (min, max)) / 2 for i in (0, 1)]
    me = moved(me, -x, -y, 0)  # the origin under the post, not under the middle of the lamps
    add("tower", me)
    lo, hi = bounds(me)
    r = max(abs(v.co.y) for v in me.vertices if v.co.z < 1)
    hull_box((-r, -r, 0), (r, r, 0.7 * hi.z))


def gantry_wide(clear=784):
    s = 400
    me = no_underside(kenney("overhead", s, {"grey": "_defaultMat"}))
    push = (clear - 1.0 * s) / 2  # the kit's is 400 clear: move the halves apart, which keeps the legs' width
    for v in me.vertices:
        v.co.y += math.copysign(push, v.co.y)
    add("gantry", me)
    lo, hi = bounds(me)
    beam = 0.538 * s
    leg = 0.13 * s
    hull_box((lo.x, lo.y, 0), (hi.x, lo.y + leg, beam))
    hull_box((lo.x, hi.y - leg, 0), (hi.x, hi.y, beam))
    face = hi.x - 0.06 * s  # the beam's front is set back from the legs' feet
    w, h, z, gap = 224, 112, 188, 16
    for i in range(3):
        y = (i - 1) * (w + gap) - w / 2
        box("board", "road", (lo.x - 3, y - 3, z - 3), (face + 3, y + w + 3, z + h + 3))
        for x, side in ((face + 3.2, 1), (lo.x - 3.2, -1)):
            ys = (y, y + w) if side > 0 else (y + w, y)
            name = "panel_%d" % i
            ob = mesh("sign", name, [(x, ys[0], z), (x, ys[1], z), (x, ys[1], z + h), (x, ys[0], z + h)],
                      [(0, 1, 2, 3)])
            quad_uvs(ob.data, name, (x, y, z), (0, w, 0), (0, 0, h))
    hull_box((lo.x, lo.y, z), (face + 3, hi.y, z + h))


def camera_tower():
    s = 200
    me = kenney("bannerTowerRed", s)
    add("tower", me)
    lo, hi = bounds(me)
    box("deck", "bark", (lo.x - 3, lo.y - 3, hi.z), (hi.x + 3, hi.y + 3, hi.z + 3))
    add("camera", moved(kenney("camera_exclusive", 150, {"_defaultMat": "road"}), 0, 0, hi.z + 3))
    hull_box((lo.x, lo.y, 0), (hi.x, hi.y, hi.z + 3))


def traffic_cone():
    s = 200
    me = kenney("pylon", s)
    me.transform(Matrix.Scale(1.2, 4, (0, 0, 1)))
    top = bounds(me)[1].z
    me.materials.append(material("_defaultMat"))

    def band(bm):
        for z in (0.45 * top, 0.7 * top):
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, z),
                                   plane_no=(0, 0, 1), dist=0.001)
        for f in bm.faces:
            if 0.45 * top < f.calc_center_median().z < 0.7 * top:
                f.material_index = len(me.materials) - 1
    add("cone", edit(me, band))
    foot = [v.co for v in me.vertices if v.co.z < 0.2 * top]
    r = max(abs(p.x) for p in foot)
    hull([(x, y, z) for x in (-r, r) for y in (-r, r) for z in (0, 0.08 * top)]
         + [(0.3 * r * x, 0.3 * r * y, top) for x in (-1, 1) for y in (-1, 1)])


def main():
    os.makedirs(OUT, exist_ok=True)
    for name in NAMES:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        globals()[name]()
        bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format="GLB", export_yup=True)
        print("prepared", name)


if __name__ == "__main__":
    try:
        main()
    except Exception:  # Blender would print it and exit 0
        import traceback
        traceback.print_exc()
        sys.exit(1)
