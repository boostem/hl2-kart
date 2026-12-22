"""Bake the maps the kart and item materials need besides the colour texture, from the same bmesh scene.

    <name>_normal.png    tangent-space normal map (rounded edges and panel lines), green pointing down as Source
                         wants it; alpha: the specular mask, which $phong and $envmap share
    <name>_exponent.png  red: phong exponent (0..1 for 1..150), alpha: rim light mask

Called by the Blender build scripts after their colour bake, with the mesh smoothed as it will be exported (the
normal map is relative to those vertex normals). tools/phong_materials.py turns the PNGs into VTFs and VMTs.
"""
import math

import bpy
import numpy as np

# finish: (specular mask 0..1, phong exponent 1..150, rim mask 0..1)
SURFACES = {
    # karts
    "paint": (0.45, 45, 1.0),
    "trim": (0.2, 18, 0.5),
    "chrome": (1.0, 90, 0.8),
    "rim": (0.9, 70, 0.8),
    "steel": (0.45, 30, 0.6),
    "rubber": (0.07, 6, 0.25),
    "seat": (0.1, 10, 0.3),
    "engine": (0.3, 20, 0.4),
    "rust": (0.08, 6, 0.2),
    # items
    "crate": (0.35, 30, 0.8),
    "crate_frame": (0.3, 20, 0.5),
    "nitro": (0.55, 50, 1.0),
    "nitro_band": (0.55, 50, 1.0),
    "brass": (0.8, 60, 0.7),
    "combine": (0.5, 35, 1.0),
    "dark": (0.2, 16, 0.5),
}
DEFAULT = (0.2, 15, 0.5)

# Panel lines: finish -> [(axis, position)], grooves where the surface crosses these planes. Model units.
GROOVE_WIDTH = 0.45
GROOVE_DEPTH = 0.3

# Surfaces with a fine grain in the normal map: finish -> (noise scale, height).
GRAIN = {"rubber": (1.6, 0.08), "seat": (1.2, 0.1), "engine": (0.9, 0.18), "steel": (1.4, 0.04),
         "rust": (1.2, 0.12),
         "dark": (1.2, 0.04), "crate_frame": (0.8, 0.08), "combine": (1.0, 0.03)}


def _math(nt, operation, a, b=None):
    node = nt.nodes.new("ShaderNodeMath")
    node.operation = operation
    for socket, value in zip(node.inputs, (a, b)):
        if value is None:
            continue
        if isinstance(value, (int, float)):
            socket.default_value = value
        else:
            nt.links.new(value, socket)
    return node.outputs[0]


def _new_material(name, image):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    tex = nt.nodes.new("ShaderNodeTexImage")   # the bake target
    tex.image = image
    nt.nodes.active = tex
    return mat, nt


def _normal_material(finish, image, lines, scale, radius):
    """A diffuse surface whose normal is the bevelled edge normal, bumped by the panel lines and grain."""
    mat, nt = _new_material("normal_" + finish, image)
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    bevel = nt.nodes.new("ShaderNodeBevel")
    bevel.samples = 16
    bevel.inputs["Radius"].default_value = radius * scale

    height = None
    if lines:
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(geo.outputs["Position"], sep.inputs["Vector"])
        for axis, at in lines:
            dist = _math(nt, "ABSOLUTE", _math(nt, "SUBTRACT", sep.outputs[axis.upper()], at * scale))
            groove = _math(nt, "SUBTRACT", 1.0, _math(nt, "DIVIDE", dist, GROOVE_WIDTH * scale))
            groove = _math(nt, "MAXIMUM", groove, 0.0)
            depth = _math(nt, "MULTIPLY", groove, -GROOVE_DEPTH * scale)
            height = depth if height is None else _math(nt, "MINIMUM", height, depth)
    if finish in GRAIN:
        noise_scale, amount = GRAIN[finish]
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = noise_scale / scale
        nt.links.new(geo.outputs["Position"], noise.inputs["Vector"])
        grain = _math(nt, "MULTIPLY", noise.outputs["Fac"], amount * scale)
        height = grain if height is None else _math(nt, "ADD", height, grain)

    normal = bevel.outputs["Normal"]
    if height is not None:
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Distance"].default_value = 1.0
        nt.links.new(height, bump.inputs["Height"])
        nt.links.new(normal, bump.inputs["Normal"])
        normal = bump.outputs["Normal"]
    bsdf = nt.nodes.new("ShaderNodeBsdfDiffuse")
    nt.links.new(normal, bsdf.inputs["Normal"])
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def _surface_material(finish, image, surfaces):
    """Emits the finish's (mask, exponent, rim) as a colour."""
    mat, nt = _new_material("surface_" + finish, image)
    mask, exponent, rim = surfaces.get(finish, DEFAULT)
    emit = nt.nodes.new("ShaderNodeEmission")
    emit.inputs["Color"].default_value = (mask, (exponent - 1) / 149, rim, 1.0)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    return mat


def _data_image(name, size, fill):
    image = bpy.data.images.new(name, size, size, alpha=True, float_buffer=False, is_data=True)
    image.generated_color = fill
    return image


def _pixels(image):
    a = np.empty(len(image.pixels), dtype=np.float32)
    image.pixels.foreach_get(a)
    return a.reshape(-1, 4)


def _save(name, size, rgba, path):
    image = bpy.data.images.new(name, size, size, alpha=True, is_data=True)
    image.alpha_mode = "CHANNEL_PACKED"   # the alpha is a mask: don't premultiply the colour by it
    image.pixels.foreach_set(rgba.astype(np.float32).ravel())
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()


def bake_maps(ob, finishes, path_base, size, lines=None, scale=1.0, radius=0.7, surfaces=None,
              rust=None):
    """Bake <path_base>_normal.png and <path_base>_exponent.png for ob.

    finishes is the finish name of each material slot, None for slots that don't use the baked texture (tiled
    faces). scale is how much ob is currently scaled up, lines are in unscaled model units. surfaces overrides
    entries of SURFACES. rust, if given, is the baked colour texture: its rust-coloured patches get a dull mask.
    The object's materials are put back afterwards."""
    lines = lines or {}
    surfaces = {**SURFACES, **(surfaces or {})}
    me = ob.data
    original = list(me.materials)
    scratch = bpy.data.images.new("maps_scratch", 8, 8)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.render.bake.margin = 6
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob

    def run(make, image, bake_type, samples):
        for i, finish in enumerate(finishes):
            me.materials[i] = make(finish) if finish else _new_material("maps_skip", scratch)[0]
        sc.cycles.samples = samples
        bpy.ops.object.bake(type=bake_type, use_clear=False)
        return _pixels(image)

    normal_image = _data_image("normal_bake", size, (0.5, 0.5, 1.0, 1.0))
    sc.render.bake.normal_space = "TANGENT"
    normal = run(lambda f: _normal_material(f, normal_image, lines.get(f), scale, radius), normal_image,
                 "NORMAL", 16)
    surface_image = _data_image("surface_bake", size, (0.0, 0.0, 0.0, 1.0))
    surface = run(lambda f: _surface_material(f, surface_image, surfaces), surface_image, "EMIT", 1)
    for i, mat in enumerate(original):
        me.materials[i] = mat

    mask, exponent, rim = surface[:, 0], surface[:, 1], surface[:, 2]
    if rust is not None:   # redder than blue by more than the paint is: rust
        colour = _pixels(rust)
        mask = mask * (1.0 - np.clip((colour[:, 0] - colour[:, 2] - 0.08) * 6.0, 0.0, 0.85))
    _save("normal_out", size, np.stack([normal[:, 0], 1.0 - normal[:, 1], normal[:, 2], mask], axis=1),
          path_base + "_normal.png")
    zero = np.zeros_like(mask)
    _save("exponent_out", size, np.stack([exponent, zero, zero, rim], axis=1), path_base + "_exponent.png")
    print("baked %s_normal.png and _exponent.png" % path_base)
