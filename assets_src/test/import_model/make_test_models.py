"""Build the test models for tools/blender/import_model.py (original, made for this mod).

    blender -b -P assets_src/test/import_model/make_test_models.py [-- --extra <dir>]

workbench.gltf  four legs, a top and a vise in a node hierarchy; textured wood and flat colours, so it is baked
cone.obj/.mtl   a traffic cone in three flat colours, so it gets a palette texture
--extra writes palette.glb (one image shared by the whole model), cone.fbx and sign.glb (a pole, a two-sided sheet
with a material of its own and two UCX_ collision meshes) to <dir> instead, for the self-test.
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix

HERE = os.path.dirname(os.path.abspath(__file__))


def material(name, colour=None, image=None):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    if colour:
        bsdf.inputs["Base Color"].default_value = (*colour, 1)
    if image:
        tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = image
        mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    return mat


def draw(name, size, pixel):
    image = bpy.data.images.new(name, size, size)
    image.pixels = [c for y in range(size) for x in range(size) for c in (*pixel(x, y), 1)]
    image.pack()
    return image


def add(name, bm, mat, parent=None, location=(0, 0, 0)):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    ob.parent, ob.location = parent, location
    bpy.context.scene.collection.objects.link(ob)
    return ob


def box(x, y, z):
    bm = bmesh.new()
    bm.loops.layers.uv.new("UVMap")
    bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Diagonal((x, y, z, 1)), calc_uvs=True)
    return bm


def cone(r1, r2, z0, z1, segments=16):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segments, radius1=r1, radius2=r2, depth=z1 - z0,
                          matrix=Matrix.Translation((0, 0, (z0 + z1) / 2)))
    return bm


def workbench():
    """1.6 x 0.7 x 0.9 metres, the front (with the red vise) towards -Y, which is +Z in the glTF."""
    def wood(x, y):
        plank = 0.75 if x % 16 == 0 else 1.0
        grain = plank * (0.85 + 0.15 * math.sin(x * 1.7 + math.sin(y * 0.2)))
        return 0.62 * grain, 0.42 * grain, 0.24 * grain

    top, steel, red = material("wood", image=draw("wood", 64, wood)), material("steel", (0.10, 0.11, 0.12)), \
        material("vise", (0.55, 0.03, 0.02))
    root = bpy.data.objects.new("workbench", None)
    bpy.context.scene.collection.objects.link(root)
    add("top", box(1.6, 0.7, 0.08), top, root, (0, 0, 0.86))
    for x in (-0.72, 0.72):
        for y in (-0.27, 0.27):
            add("leg", box(0.1, 0.1, 0.82), steel, root, (x, y, 0.41))
    add("vise", box(0.24, 0.14, 0.14), red, root, (0.45, -0.34, 0.97))


def traffic_cone():
    """0.75 metres tall."""
    orange, white = material("orange", (0.8, 0.13, 0.01)), material("white", (0.8, 0.8, 0.75))
    add("base", box(0.4, 0.4, 0.04), material("rubber", (0.02, 0.02, 0.02)), None, (0, 0, 0.02))
    add("lower", cone(0.15, 0.10, 0.04, 0.32), orange)
    add("band", cone(0.10, 0.065, 0.32, 0.52), white)
    add("upper", cone(0.065, 0.025, 0.52, 0.75), orange)


def palette():
    """A red box on a blue one, coloured by UVs into one 2-swatch image."""
    mat = material("palette", image=draw("palette", 64, lambda x, y: (0.8, 0.1, 0.1) if x < 32 else (0.1, 0.2, 0.8)))
    for name, u, z, size in (("low", 0.75, 0.5, 1), ("high", 0.25, 1.25, 0.5)):
        bm = box(size, size, size)
        layer = bm.loops.layers.uv.active
        for f in bm.faces:
            for loop in f.loops:
                loop[layer].uv = (u, 0.5)
        add(name, bm, mat, None, (0, 0, z))


def sign():
    """A pole with a flat sign that has a front and a back in the same place; 2 metres tall."""
    steel, face = material("steel", (0.3, 0.3, 0.3)), material("face", (1, 1, 1))
    add("pole", box(0.1, 0.1, 2), steel, None, (0, 0, 1))
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    corners = [(-0.5, -0.06, 1), (0.5, -0.06, 1), (0.5, -0.06, 2), (-0.5, -0.06, 2)]
    for order in ((0, 1, 2, 3), (3, 2, 1, 0)):
        quad = bm.faces.new([bm.verts.new(corners[i]) for i in order])
        for loop, i in zip(quad.loops, order):
            loop[uv].uv = ((0, 0), (1, 0), (1, 1), (0, 1))[i]
    add("face", bm, face)
    add("UCX_pole", box(0.1, 0.1, 0.9), steel, None, (0, 0, 0.45))
    add("UCX_face", box(1, 0.1, 1), steel, None, (0, 0, 1.5))


def main():
    extra = sys.argv[sys.argv.index("--extra") + 1] if "--extra" in sys.argv else None
    clear = lambda: bpy.ops.wm.read_factory_settings(use_empty=True)
    clear()
    if extra:
        palette()
        bpy.ops.export_scene.gltf(filepath=os.path.join(extra, "palette.glb"), export_format="GLB")
        clear()
        traffic_cone()
        bpy.ops.export_scene.fbx(filepath=os.path.join(extra, "cone.fbx"))
        clear()
        sign()
        bpy.ops.export_scene.gltf(filepath=os.path.join(extra, "sign.glb"), export_format="GLB")
        return
    workbench()
    bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, "workbench.gltf"), export_format="GLTF_SEPARATE")
    clear()
    traffic_cone()
    bpy.ops.wm.obj_export(filepath=os.path.join(HERE, "cone.obj"))


main()
