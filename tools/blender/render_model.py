"""Render the four reference PNGs every model PR attaches: front, side, 3q and scale.

    blender -b model.blend -P tools/blender/render_model.py -- --out renders/
    blender -b -P tools/blender/render_model.py -- --smd assets_src/<m>/<m>.smd --out renders/ [--buggy] [--texture t.png]
                [--texture-dir dir ...] [--shaded] [--tint R,G,B] [--envmap N]

Uses the model in the open .blend, or imports --smd with Blender Source Tools. 1 unit = 1 inch.
--texture shows that image on every material of the model (its UVs), instead of the materials' flat colours.
--texture-dir (repeatable) shows <dir>/<material>.png on each material that has one, for models with several.
--shaded renders front, side and 3q lit, in Cycles, instead of flat: an approximation of the game's phong materials
(not Source's shader, and no rim light) from the textures and the <texture>_normal.png and _exponent.png beside them
(tools/blender/bake_maps.py). Without those the surface is matte. --tint multiplies the colour as cl_kart_color
does; --envmap is the material's $envmaptint, the strength of the reflections.
`scale` shows the model beside a 72-unit "citizen" box (and with --buggy a 120 x 70 x 50 buggy box).
Writes <out>/front.png, side.png, 3q.png, scale.png.
"""
import math
import os
import sys

import bpy
from mathutils import Vector

CITIZEN = (24, 24, 72)
BUGGY = (120, 70, 50)


def parse():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    opts = {"out": None, "smd": None, "buggy": False, "texture": None, "texture_dirs": [], "shaded": False,
            "tint": (255, 255, 255), "envmap": 0.0}
    it = iter(argv)
    for a in it:
        if a == "--out":
            opts["out"] = next(it)
        elif a == "--smd":
            opts["smd"] = next(it)
        elif a == "--buggy":
            opts["buggy"] = True
        elif a == "--texture":
            opts["texture"] = next(it)
        elif a == "--texture-dir":
            opts["texture_dirs"].append(next(it))
        elif a == "--shaded":
            opts["shaded"] = True
        elif a == "--tint":
            opts["tint"] = tuple(int(v) for v in next(it).split(","))
        elif a == "--envmap":
            opts["envmap"] = float(next(it))
        else:
            sys.exit("unknown option " + a)
    if not opts["out"]:
        sys.exit("usage: blender -b [model.blend] -P render_model.py -- --out <dir> [--smd f.smd] [--buggy]"
                 " [--texture t.png] [--texture-dir dir ...]")
    return opts


def bounds(objs):
    pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    lo = Vector((min(p[i] for p in pts) for i in range(3)))
    hi = Vector((max(p[i] for p in pts) for i in range(3)))
    return lo, hi


def ref_box(name, size, x, color, label):
    """A translucent box sitting on the floor with its centre at x, plus a text label on top."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, 0, size[2] / 2))
    box = bpy.context.object
    box.name = "ref_" + name
    box.scale = size
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    box.data.materials.append(mat)
    box.display_type = "SOLID"
    bpy.ops.object.text_add(location=(x, -size[1] / 2 - 0.5, size[2] / 2), rotation=(math.pi / 2, 0, 0))
    txt = bpy.context.object
    txt.data.body = label
    txt.data.align_x = "CENTER"
    txt.data.size = max(4, size[2] / 6)
    txt.name = "ref_" + name + "_label"
    tmat = bpy.data.materials.new(name + "_label")
    tmat.diffuse_color = (0.05, 0.05, 0.05, 1)
    txt.data.materials.append(tmat)
    txt.location.y -= 1
    return [box, txt]


def apply_texture(objs, path, dirs=()):
    """Put the image on every material of objs as the active image node, which workbench's TEXTURE colour shows.
    A <dir>/<material>.png in one of dirs wins over path for that material."""
    image = bpy.data.images.load(os.path.abspath(path)) if path else None
    for o in objs:
        if not o.data.materials:
            o.data.materials.append(bpy.data.materials.new("texture"))
        for mat in o.data.materials:
            found = [os.path.join(d, mat.name + ".png") for d in dirs if os.path.isfile(os.path.join(d, mat.name + ".png"))]
            img = bpy.data.images.load(os.path.abspath(found[0])) if found else image
            if not img:
                continue
            mat.use_nodes = True
            node = mat.node_tree.nodes.new("ShaderNodeTexImage")
            node.image = img
            mat.node_tree.nodes.active = node


def shade(objs, path, dirs, tint, envmap):
    """Give every textured material of objs a lit approximation of its phong material."""
    def linear(c):
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

    for mat in {m for o in objs for m in o.data.materials}:
        found = [f for f in (os.path.join(d, mat.name + ".png") for d in dirs) if os.path.isfile(f)]
        colour = found[0] if found else path
        if not colour:
            continue
        base = os.path.splitext(os.path.abspath(colour))[0]
        mat.use_nodes = True
        nt = mat.node_tree
        nt.nodes.clear()

        def texture(file, data):
            node = nt.nodes.new("ShaderNodeTexImage")
            node.image = bpy.data.images.load(file, check_existing=True)
            if data:
                node.image.colorspace_settings.name = "Non-Color"
                node.image.alpha_mode = "CHANNEL_PACKED"
            return node

        def math_node(operation, a, b):
            node = nt.nodes.new("ShaderNodeMath")
            node.operation = operation
            for socket, value in zip(node.inputs, (a, b)):
                if isinstance(value, (int, float)):
                    socket.default_value = value
                else:
                    nt.links.new(value, socket)
            return node.outputs[0]

        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
        mul = nt.nodes.new("ShaderNodeVectorMath")
        mul.operation = "MULTIPLY"
        nt.links.new(texture(os.path.abspath(colour), False).outputs["Color"], mul.inputs[0])
        mul.inputs[1].default_value = [linear(c / 255) for c in tint]
        nt.links.new(mul.outputs["Vector"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 1.0
        bsdf.inputs["Specular IOR Level"].default_value = 0.0
        bsdf.inputs["Coat Roughness"].default_value = 0.05
        bsdf.inputs["Coat Weight"].default_value = envmap
        if not (os.path.isfile(base + "_normal.png") and os.path.isfile(base + "_exponent.png")):
            continue
        normal = texture(base + "_normal.png", True)
        split = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(normal.outputs["Color"], split.inputs["Color"])
        join = nt.nodes.new("ShaderNodeCombineColor")   # green back to pointing up, as Blender wants it
        nt.links.new(split.outputs["Red"], join.inputs["Red"])
        nt.links.new(math_node("SUBTRACT", 1.0, split.outputs["Green"]), join.inputs["Green"])
        nt.links.new(split.outputs["Blue"], join.inputs["Blue"])
        bump = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(join.outputs["Color"], bump.inputs["Color"])
        for socket in ("Normal", "Coat Normal"):
            nt.links.new(bump.outputs["Normal"], bsdf.inputs[socket])
        exponent = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(texture(base + "_exponent.png", True).outputs["Color"], exponent.inputs["Color"])
        power = math_node("ADD", math_node("MULTIPLY", exponent.outputs["Red"], 149.0), 3.0)
        nt.links.new(math_node("POWER", math_node("DIVIDE", 2.0, power), 0.5), bsdf.inputs["Roughness"])
        mask = normal.outputs["Alpha"]
        nt.links.new(math_node("MULTIPLY", mask, 1.0), bsdf.inputs["Specular IOR Level"])
        nt.links.new(math_node("MULTIPLY", mask, envmap), bsdf.inputs["Coat Weight"])


def studio(scene):
    """Cycles with a sun and a sky over a darker ground, for the reflections to show."""
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 48
    scene.view_settings.view_transform = "Standard"
    world = scene.world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    coord = nt.nodes.new("ShaderNodeTexCoord")
    split = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(coord.outputs["Generated"], split.inputs["Vector"])
    remap = nt.nodes.new("ShaderNodeMapRange")
    remap.inputs["From Min"].default_value = -1.0
    nt.links.new(split.outputs["Z"], remap.inputs["Value"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    stops = ramp.color_ramp.elements
    stops[0].position, stops[0].color = 0.3, (0.08, 0.07, 0.06, 1)
    stops[1].position, stops[1].color = 0.52, (0.75, 0.78, 0.8, 1)
    stops.new(1.0).color = (0.2, 0.3, 0.5, 1)
    nt.links.new(remap.outputs["Result"], ramp.inputs["Fac"])
    background = nt.nodes.new("ShaderNodeBackground")
    nt.links.new(ramp.outputs["Color"], background.inputs["Color"])
    out = nt.nodes.new("ShaderNodeOutputWorld")
    nt.links.new(background.outputs["Background"], out.inputs["Surface"])
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.0
    sun.data.angle = math.radians(5)
    sun.rotation_euler = (math.radians(40), math.radians(35), 0)
    scene.collection.objects.link(sun)


def camera(target, direction, dist, ortho_scale=None):
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.scene.collection.objects.link(cam)
    d = Vector(direction).normalized()
    cam.location = target + d * dist
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    cam.data.clip_end = dist * 10
    if ortho_scale:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = ortho_scale
    bpy.context.scene.camera = cam
    return cam


def render(path, target, direction, extent):
    cam = camera(target, direction, extent * 3, ortho_scale=extent * 1.25)
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)


def main():
    opts = parse()
    if opts["smd"]:
        bpy.ops.preferences.addon_enable(module="io_scene_valvesource")
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.preferences.addon_enable(module="io_scene_valvesource")
        bpy.ops.import_scene.smd(files=[{"name": os.path.basename(opts["smd"])}],
                                 directory=os.path.dirname(os.path.abspath(opts["smd"])), doAnim=False)
    model = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    if not model:
        sys.exit("no mesh objects to render")
    if opts["texture"] or opts["texture_dirs"]:
        apply_texture(model, opts["texture"], opts["texture_dirs"])
    lo, hi = bounds(model)
    size, centre = hi - lo, (hi + lo) / 2

    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.render.resolution_x = sc.render.resolution_y = 768
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "TEXTURE" if opts["texture"] or opts["texture_dirs"] else "MATERIAL"
    sc.display.shading.show_cavity = True
    sc.world = bpy.data.worlds.new("w")
    sc.world.color = (0.55, 0.57, 0.6)
    os.makedirs(opts["out"], exist_ok=True)
    out = lambda n: os.path.join(os.path.abspath(opts["out"]), n + ".png")

    extent = max(size) * 1.1
    if opts["shaded"]:
        shade(model, opts["texture"], opts["texture_dirs"], opts["tint"], opts["envmap"])
        studio(sc)
    render(out("front"), centre, (1, 0, 0), extent)  # models face +X
    render(out("side"), centre, (0, -1, 0), extent)
    render(out("3q"), centre, (1, -1, 0.7), extent * 1.5)  # the diagonal is longer

    if opts["shaded"]:
        print("rendered to", opts["out"])
        return

    # scale: the citizen to the left of the model, the buggy (if asked) to the right
    refs = ref_box("citizen", CITIZEN, lo.x - CITIZEN[0], (0.9, 0.5, 0.1, 1), "citizen")
    xs = [lo.x - CITIZEN[0] * 1.5, hi.x]
    if opts["buggy"]:
        refs += ref_box("buggy", BUGGY, hi.x + BUGGY[0] / 2 + 12, (0.2, 0.5, 0.9, 1), "buggy 120x70x50")
        xs.append(hi.x + BUGGY[0] + 12)
    width = max(xs) - min(xs)
    height = max(CITIZEN[2], hi.z)
    mid = Vector(((max(xs) + min(xs)) / 2, 0, height / 2))
    render(out("scale"), mid, (0, -1, 0), max(width, height) * 1.1)
    print("rendered to", opts["out"])


main()
