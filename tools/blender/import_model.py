"""Import a third-party model (glTF/GLB, OBJ or FBX) as a Source prop: SMD, collision SMD, QC, PNG, VTF and VMT.

    blender -b -P tools/blender/import_model.py -- <model file> <name> --size 48 --axis z [options]
    tools/wine/studiomdl.sh assets_src/props/<name>/<name>.qc

Writes <name>.smd, <name>_phys.smd, <name>.qc and <name>.png into assets_src/props/<name>/ (the layout of
assets_src/props/kit.py) and the material into game/mod_hl2mp/materials/models/<model dir>/. Needs Blender Source
Tools (tools/blender/install_bst.sh) and tools/venv (tools/setup_venv.sh). 1 unit = 1 inch.

Every material of the source ends up in one texture, <name>.png (--texture):
  keep     one image on the whole model: that image, with the model's own UVs
  palette  only flat colours: a grid of swatches, each face mapped to the middle of its colour
  bake     anything else: new UVs, and the base colours baked into them
"""
import argparse
import math
import os
import re
import subprocess
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
from export_smd import export_smd  # noqa: E402

QC_MARK = "// Written by tools/blender/import_model.py"
PALETTE_SIZE = 256      # pixels; big swatches keep the colours apart in the mip chain
MAX_HULL_VERTS = 64
MIN_THICKNESS = 1.0     # units; a flat collision piece has no volume
BOX_GAP = 0.05          # units between collision boxes: pieces that share vertices would be merged by studiomdl
GRID = 32               # cells along the longest side when looking for collision boxes


def parse():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser(prog="blender -b -P tools/blender/import_model.py --", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("model", help=".gltf, .glb, .obj or .fbx file")
    ap.add_argument("name", help="prop name: lowercase letters, digits and underscores")
    size = ap.add_mutually_exclusive_group(required=True)
    size.add_argument("--size", type=float, help="target size in units along --axis")
    size.add_argument("--scale", type=float, help="units per source unit instead (the same for a whole pack)")
    ap.add_argument("--axis", choices="xyz", default="z", help="axis --size measures, after --yaw (default: z, height)")
    ap.add_argument("--yaw", type=float, default=90,
                    help="degrees to turn the model about Z; the default 90 turns a glTF's front (+Z) to +X")
    ap.add_argument("--origin", choices=["bottom", "center", "keep"], default="bottom",
                    help="bottom centre (default), centre of the bounds, or the source's own origin")
    ap.add_argument("--triangles", type=int, metavar="N", help="decimate to at most N triangles")
    ap.add_argument("--smooth-angle", type=float, default=35,
                    help="edges sharper than this many degrees stay hard (default 35; 0: flat shading)")
    ap.add_argument("--phys-boxes", type=int, metavar="N",
                    help="collision of up to N boxes (1-20) instead of one convex hull")
    ap.add_argument("--texture", choices=["auto", "keep", "palette", "bake"], default="auto",
                    help="how to make the texture, see above (default: the first that fits)")
    ap.add_argument("--texture-size", type=int, default=512, metavar="PX",
                    help="size of a baked texture, largest side of a kept one (default 512)")
    ap.add_argument("--surfaceprop", default="metal", help="$surfaceprop, e.g. wood, rubbertire (default: metal)")
    ap.add_argument("--mass", type=float, default=100, help="mass in kg (default 100)")
    ap.add_argument("--model-dir", default="kart/props", help="folder under models/ (default: kart/props)")
    ap.add_argument("--out", help="output folder (default: assets_src/props/<name>)")
    ap.add_argument("--no-vtf", action="store_true", help="don't write the VTF and VMT")
    ap.add_argument("--game-dir", help=argparse.SUPPRESS)  # passed to img2vtf.py, for the self-test
    a = ap.parse_args(argv)
    if not re.fullmatch(r"[a-z0-9_]+", a.name):
        ap.error("name must be lowercase letters, digits and underscores")
    if not os.path.isfile(a.model):
        ap.error("no such file: " + a.model)
    if (a.size or a.scale) <= 0:
        ap.error("--size and --scale must be above 0")
    if a.phys_boxes is not None and not 1 <= a.phys_boxes <= 20:
        ap.error("--phys-boxes must be 1-20")  # 20 is studiomdl's default $maxconvexpieces
    if a.triangles is not None and a.triangles < 4:
        ap.error("--triangles must be at least 4")
    if not 16 <= a.texture_size <= 1024:
        ap.error("--texture-size must be 16-1024")  # img2vtf.py's limit
    a.model_dir = a.model_dir.strip("/")
    a.out = os.path.abspath(a.out or os.path.join(REPO, "assets_src", "props", a.name))
    qc = os.path.join(a.out, a.name + ".qc")
    if os.path.exists(qc):
        with open(qc) as f:
            if not f.readline().startswith(QC_MARK):
                ap.error(qc + " was not written by this script; pick another name")
    return a


# --- geometry ---

def reset():
    """An empty scene. Not a factory reset when Blender Source Tools is enabled: its handlers fail on one."""
    if not bpy.context.preferences.addons.get("io_scene_valvesource"):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        return
    for data in (bpy.data.objects, bpy.data.meshes, bpy.data.curves, bpy.data.materials, bpy.data.images,
                 bpy.data.collections):
        for block in list(data):
            data.remove(block)


def import_file(path):
    ext = os.path.splitext(path)[1].lower()
    path = os.path.abspath(path)
    if ext in (".gltf", ".glb"):
        bpy.ops.import_scene.gltf(filepath=path)
    elif ext == ".obj":
        bpy.ops.wm.obj_import(filepath=path)
    elif ext == ".fbx":
        if hasattr(bpy.types, "WM_OT_fbx_import"):
            bpy.ops.wm.fbx_import(filepath=path)
        else:
            bpy.ops.import_scene.fbx(filepath=path)
    else:
        sys.exit("unsupported file type: " + (ext or path))


def merge(name, collection):
    """All imported meshes, posed and transformed, as one object in collection. The rest of the scene goes."""
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    pieces = []
    for ob in bpy.context.scene.objects:
        # the glTF importer keeps its bone display shapes in a collection of this name
        if ob.type != "MESH" or any(c.name.startswith("glTF_not_exported") for c in ob.users_collection):
            continue
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(depsgraph), depsgraph=depsgraph)
        me.transform(ob.matrix_world)
        if ob.matrix_world.determinant() < 0:
            me.flip_normals()
        if me.uv_layers:
            me.uv_layers.active.name = "UVMap"  # join() matches layers by name
        else:
            me.uv_layers.new(name="UVMap")
        for layer in [l.name for l in me.uv_layers if l.name != "UVMap"]:
            me.uv_layers.remove(me.uv_layers[layer])
        if not me.materials:
            me.materials.append(bpy.data.materials.get("no_material") or bpy.data.materials.new("no_material"))
        if me.polygons:
            clean(me)
            pieces.append(me)
    if not pieces:
        sys.exit("no meshes in the file")
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob)
    for c in list(bpy.context.scene.collection.children):
        if c != collection:
            bpy.context.scene.collection.children.unlink(c)
    obs = []
    for me in pieces:
        ob = bpy.data.objects.new(name, me)
        collection.objects.link(ob)
        ob.select_set(True)
        obs.append(ob)
    bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1:
        bpy.ops.object.join()
    ob = obs[0]
    ob.name = ob.data.name = name
    return ob


def bounds(me):
    co = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    return Vector(co.min(axis=0).tolist()), Vector(co.max(axis=0).tolist())


def place(me, a):
    me.transform(Matrix.Rotation(math.radians(a.yaw), 4, "Z"))
    lo, hi = bounds(me)
    scale = a.scale
    if a.size:
        length = (hi - lo)["xyz".index(a.axis)]
        if length < 1e-6:
            sys.exit("the model is flat along %s; use another --axis" % a.axis)
        scale = a.size / length
    centre = (lo + hi) / 2
    origin = {"bottom": Vector((centre.x, centre.y, lo.z)), "center": centre, "keep": Vector()}[a.origin]
    me.transform(Matrix.Scale(scale, 4) @ Matrix.Translation(-origin))


def triangle_count(me):
    return sum(len(p.vertices) - 2 for p in me.polygons)


def clean(me):
    """Weld (importers split vertices at hard edges and UV seams) and triangulate. Done per source mesh: welding
    parts that only touch would make edges with four faces, which the decimator can't collapse."""
    lo, hi = bounds(me)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=max(hi - lo) * 1e-5)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    if "custom_normal" in me.attributes:  # they belong to the vertices before the weld; see --smooth-angle
        me.attributes.remove(me.attributes["custom_normal"])


def decimate(ob, budget):
    for _ in range(8):  # collapsing can stop a little above the ratio
        count = triangle_count(ob.data)
        if count <= budget:
            return
        mod = ob.modifiers.new("decimate", "DECIMATE")
        mod.ratio = budget / count
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)
    if triangle_count(ob.data) > budget:
        print("warning: could only decimate to %d triangles" % triangle_count(ob.data))


# --- texture ---

def base_colour(mat):
    """The input socket holding the material's base colour, or None (then the viewport colour is all there is)."""
    if not mat.node_tree:
        return None
    for kind, socket in (("BSDF_PRINCIPLED", "Base Color"), ("BSDF_DIFFUSE", "Color"), ("EMISSION", "Color"),
                         ("BACKGROUND", "Color")):
        for node in mat.node_tree.nodes:
            if node.type == kind:
                return node.inputs[socket]
    return None


def flat_colour(mat):
    """Linear RGB of a material without a texture, else None."""
    socket = base_colour(mat)
    if socket is None:
        return tuple(mat.diffuse_color[:3])
    return None if socket.is_linked else tuple(socket.default_value[:3])


def plain_image(mat):
    """The image wired straight into the base colour (nothing tinting or moving it), else None."""
    socket = base_colour(mat)
    if socket is None or not socket.is_linked:
        return None
    node = socket.links[0].from_node
    if node.type != "TEX_IMAGE" or not node.image or not node.image.has_data and not node.image.size[0]:
        return None
    vector = node.inputs["Vector"]
    if vector.is_linked and vector.links[0].from_node.type not in ("UVMAP", "TEX_COORD"):
        return None
    return node.image


def uses_alpha(mat):
    return any(n.type == "BSDF_PRINCIPLED" and n.inputs["Alpha"].is_linked for n in mat.node_tree.nodes)


def to_srgb(c):
    c = min(1.0, max(0.0, c))
    return c * 12.92 if c <= 0.0031308 else 1.055 * c ** (1 / 2.4) - 0.055


def save_png(pixels, path):
    """pixels: rows x columns x RGBA, sRGB 0..1, bottom row first."""
    h, w = pixels.shape[:2]
    image = bpy.data.images.new("out", w, h, alpha=True)
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set(pixels.astype(np.float32).ravel())
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()


def keep_texture(mats, image, path, limit):
    image = image.copy()
    w, h = image.size
    if max(w, h) > limit:
        f = limit / max(w, h)
        image.scale(max(1, round(w * f)), max(1, round(h * f)))
        w, h = image.size
    px = np.empty(w * h * 4, dtype=np.float32)
    image.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)
    if not any(uses_alpha(m) for m in mats):
        px[..., 3] = 1  # an unused alpha channel would make the VMT translucent
    save_png(px, path)


def palette_texture(me, mats, path):
    colours = sorted({tuple(round(to_srgb(c), 4) for c in flat_colour(m)) for m in mats})
    n = 1
    while n * n < len(colours):
        n *= 2
    if n > PALETTE_SIZE // 8:
        sys.exit("too many colours for a palette (%d); use --texture bake" % len(colours))
    cell = PALETTE_SIZE // n
    px = np.ones((PALETTE_SIZE, PALETTE_SIZE, 4))
    centre = {}
    for i in range(n * n):  # unused cells repeat the last colour
        colour = colours[min(i, len(colours) - 1)]
        x, y = i % n, i // n
        px[y * cell:(y + 1) * cell, x * cell:(x + 1) * cell, :3] = colour
        centre.setdefault(colour, ((x + 0.5) / n, (y + 0.5) / n))
    slot = [centre[tuple(round(to_srgb(c), 4) for c in flat_colour(m))] for m in me.materials]
    uv = me.uv_layers.active.data
    for poly in me.polygons:
        for li in poly.loop_indices:
            uv[li].uv = slot[poly.material_index]
    save_png(px, path)


def bake_texture(ob, path, size):
    """The base colours alone (no light), baked through an emission shader into a new unwrap."""
    me = ob.data
    if any(m.node_tree and uses_alpha(m) for m in me.materials):
        print("warning: transparency is lost in a baked texture")
    image = bpy.data.images.new("bake", size, size, alpha=False)
    source = me.uv_layers.active.name
    for i, mat in enumerate(me.materials):
        mat = me.materials[i] = mat.copy()
        flat = flat_colour(mat)
        if not mat.node_tree:
            mat.use_nodes = True
        nt = mat.node_tree
        for node in nt.nodes:  # textures without a UV map node would follow the new, active layer
            if node.type == "TEX_IMAGE" and not node.inputs["Vector"].is_linked:
                uv = nt.nodes.new("ShaderNodeUVMap")
                uv.uv_map = source
                nt.links.new(uv.outputs[0], node.inputs["Vector"])
            elif node.type == "UVMAP":
                node.uv_map = source
        emit = nt.nodes.new("ShaderNodeEmission")
        if flat:
            emit.inputs["Color"].default_value = (*flat, 1)
        else:
            nt.links.new(base_colour(mat).links[0].from_socket, emit.inputs["Color"])
        for node in [n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"]:
            nt.nodes.remove(node)
        output = nt.nodes.new("ShaderNodeOutputMaterial")
        nt.links.new(emit.outputs[0], output.inputs["Surface"])
        target = nt.nodes.new("ShaderNodeTexImage")
        target.image = image
        nt.nodes.active = target

    atlas = me.uv_layers.new(name="atlas")
    me.uv_layers.active = atlas
    atlas.active_render = True
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.008, correct_aspect=True,
                             scale_to_bounds=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 8
    sc.render.bake.margin = 6
    bpy.ops.object.bake(type="EMIT", use_clear=True)
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    me.uv_layers.remove(me.uv_layers[source])


def make_texture(ob, path, a):
    """Write the texture, point the UVs at it and return the mode used."""
    me = ob.data
    used = {p.material_index for p in me.polygons}
    mats = [m for i, m in enumerate(me.materials) if i in used]
    images = {plain_image(m) for m in mats}
    can = {"keep": len(images) == 1 and None not in images, "palette": all(flat_colour(m) for m in mats), "bake": True}
    mode = a.texture if a.texture != "auto" else next(m for m in ("keep", "palette", "bake") if can[m])
    if not can[mode]:
        sys.exit("--texture %s doesn't fit this model's materials (see --help)" % mode)
    if me.color_attributes and not any(n.type in ("VERTEX_COLOR", "ATTRIBUTE") for m in mats if m.node_tree
                                       for n in m.node_tree.nodes):
        print("warning: the model has vertex colours that its materials don't use; they are ignored")
    if mode == "keep":
        keep_texture(mats, images.pop(), path, a.texture_size)
    elif mode == "palette":
        # slots no face uses may be textured, so they can't be looked up in the palette
        for i, m in enumerate(me.materials):
            if i not in used:
                me.materials[i] = mats[0]
        palette_texture(me, mats, path)
    else:
        bake_texture(ob, path, a.texture_size)
    return mode


# --- collision ---

def triangles(me):
    co = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", co)
    index = np.array([p.vertices[:] for p in me.polygons])
    return co.reshape(-1, 3).astype(float)[index]


def hull_points(me):
    """Corners of the convex hull, thinned out to MAX_HULL_VERTS; None when the model is flat."""
    lo, hi = bounds(me)
    if min(hi - lo) < MIN_THICKNESS:
        return None
    points = [v.co.copy() for v in me.vertices]
    angle = 0.01
    while True:
        bm = bmesh.new()
        for p in points:
            bm.verts.new(p)
        hull = bmesh.ops.convex_hull(bm, input=bm.verts)
        bmesh.ops.delete(bm, geom=list({v for v in hull["geom_interior"] + hull["geom_unused"]
                                        if isinstance(v, bmesh.types.BMVert)}), context="VERTS")
        bmesh.ops.dissolve_limit(bm, angle_limit=angle, verts=bm.verts, edges=bm.edges)
        points = [v.co.copy() for v in bm.verts]
        bm.free()
        if len(points) <= MAX_HULL_VERTS or angle > 1:
            return points
        angle += 0.05


def occupancy(tris, lo, cell, shape):
    """Grid cells the surface passes through, from points sampled closer together than half a cell."""
    grid = np.zeros(shape, dtype=bool)
    for a, b, c in tris:
        n = int(max(np.abs(b - a).max(), np.abs(c - a).max(), np.abs(c - b).max()) / (cell * 0.5)) + 1
        i, j = np.meshgrid(np.arange(n + 1), np.arange(n + 1))
        i, j = i[i + j <= n, None] / n, j[i + j <= n, None] / n
        at = ((a + (b - a) * i + (c - a) * j - lo) / cell).astype(int)
        at = np.clip(at, 0, np.array(shape) - 1)
        grid[at[:, 0], at[:, 1], at[:, 2]] = True
    return grid


def shrink(grid, box):
    """box (lo, hi in cells) tightened to the occupied cells in it, or None if there are none."""
    sub = grid[tuple(slice(l, h) for l, h in zip(*box))]
    lo, hi = [], []
    for axis in range(3):
        filled = np.flatnonzero(sub.any(axis=tuple(k for k in range(3) if k != axis)))
        if not len(filled):
            return None
        lo.append(box[0][axis] + int(filled[0]))
        hi.append(box[0][axis] + int(filled[-1]) + 1)
    return tuple(lo), tuple(hi)


def splits(grid, box, cache):
    """Every way to cut box in two along the grid, as (volume, half, half)."""
    if box not in cache:
        cache[box] = []
        for axis in range(3):
            for at in range(box[0][axis] + 1, box[1][axis]):
                hi, lo = list(box[1]), list(box[0])
                hi[axis] = lo[axis] = at
                halves = [shrink(grid, (box[0], tuple(hi))), shrink(grid, (tuple(lo), box[1]))]
                if None not in halves:
                    cache[box].append((volume(halves[0]) + volume(halves[1]), *halves))
        cache[box].sort(key=lambda s: s[0])
    return cache[box]


def volume(box):
    return math.prod(h - l for l, h in zip(*box))


def clip(tris, lo, hi):
    """Bounds of the surface inside lo..hi."""
    points = []
    for tri in tris:
        poly = list(tri)
        for axis in range(3):
            for sign, limit in ((1, lo[axis]), (-1, hi[axis])):
                out = []
                for p, q in zip(poly, poly[1:] + poly[:1]):
                    dp, dq = sign * (p[axis] - limit), sign * (q[axis] - limit)
                    if dp >= 0:
                        out.append(p)
                    if dp * dq < 0:
                        out.append(p + (q - p) * (dp / (dp - dq)))
                poly = out
                if not poly:
                    break
            if not poly:
                break
        points += poly
    return (np.min(points, axis=0), np.max(points, axis=0)) if points else None


def loose_parts(me):
    """The triangles of me, one array per connected part."""
    root = list(range(len(me.vertices)))

    def find(v):
        while root[v] != v:
            root[v] = v = root[root[v]]
        return v

    for e in me.edges:
        root[find(e.vertices[0])] = find(e.vertices[1])
    owner = np.array([find(p.vertices[0]) for p in me.polygons])
    tris = triangles(me)
    return [tris[owner == r] for r in np.unique(owner)]


def fit_boxes(me, count):
    """Up to count boxes round the surface. Starts with one per loose part, or one for everything if there are more
    parts than boxes, and keeps cutting a box in two where that saves the most volume. A cut that only pays off
    after the next one (a table: first the top, then between the legs) is found by looking one cut ahead."""
    parts = loose_parts(me)
    if len(parts) > count:
        parts = [np.concatenate(parts)]
    boxes = []  # (part, box in cells of that part's grid)
    grids = []
    for tris in parts:
        lo, hi = tris.min(axis=(0, 1)), tris.max(axis=(0, 1))
        cell = max((hi - lo).max(), 1e-3) / GRID
        shape = tuple(int(n) for n in np.maximum(1, np.ceil((hi - lo) / cell - 1e-6)))
        grid = occupancy(tris, lo, cell, shape)
        boxes.append((len(grids), shrink(grid, ((0, 0, 0), shape))))
        grids.append((grid, lo, cell, {}))
    whole = sum(volume(box) * grids[i][2] ** 3 for i, box in boxes)
    while len(boxes) < count:
        best = None
        for i, box in boxes:
            grid, _, cell, cache = grids[i]
            for total, a, b in splits(grid, box, cache):
                ahead = 0
                if len(boxes) + 2 <= count:
                    ahead = max([volume(h) - splits(grid, h, cache)[0][0] for h in (a, b) if splits(grid, h, cache)],
                                default=0)
                gain = (volume(box) - total + max(0, ahead)) * cell ** 3
                if best is None or gain > best[0]:
                    best = (gain, (i, box), (i, a), (i, b))
        if not best or best[0] < 0.01 * whole:
            break
        boxes.remove(best[1])
        boxes += best[2:]
    pieces = []
    for i, (a, b) in boxes:
        _, lo, cell, _ = grids[i]
        found = clip(parts[i], lo + np.array(a) * cell, lo + np.array(b) * cell)
        if found:
            pieces.append(corners(*found))
    return pieces


def corners(lo, hi):
    lo, hi = np.array(lo, dtype=float), np.array(hi, dtype=float)
    pad = np.maximum(0, MIN_THICKNESS + 2 * BOX_GAP - (hi - lo)) / 2
    lo, hi = lo - pad + BOX_GAP / 2, hi + pad - BOX_GAP / 2
    return [Vector((x, y, z)) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])]


def build_phys(name, me, collection, boxes):
    pieces = fit_boxes(me, boxes) if boxes else [hull_points(me) or corners(*bounds(me))]
    bm = bmesh.new()
    for points in pieces:
        piece = bmesh.new()
        for p in points:
            piece.verts.new(p)
        bmesh.ops.convex_hull(piece, input=piece.verts)
        bmesh.ops.triangulate(piece, faces=piece.faces)
        bmesh.ops.recalc_face_normals(piece, faces=piece.faces)
        tmp = bpy.data.meshes.new("piece")
        piece.to_mesh(tmp)
        piece.free()
        bm.from_mesh(tmp)
        bpy.data.meshes.remove(tmp)
    phys = bpy.data.meshes.new(name + "_phys")
    bm.to_mesh(phys)
    bm.free()
    # smooth normals and no UVs keep each piece in one piece for studiomdl
    phys.shade_smooth()
    phys.materials.append(bpy.data.materials[name])
    collection.objects.link(bpy.data.objects.new(name + "_phys", phys))
    return len(pieces)


# --- output ---

def write_qc(a, pieces):
    """The same QC as write_qc in assets_src/props/kit.py."""
    qc = os.path.join(a.out, a.name + ".qc")
    rel = os.path.relpath(qc, REPO)
    lines = [
        "%s; compile with tools/wine/studiomdl.sh %s" % (QC_MARK, qc if rel.startswith("..") else rel),
        "// Source: " + os.path.basename(a.model),
        '$modelname "%s/%s.mdl"' % (a.model_dir, a.name),
        '$cdmaterials "models/%s/"' % a.model_dir,
        '$surfaceprop "%s"' % a.surfaceprop,
        "$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X",
        "$staticprop  // needed by prop_static; prop_dynamic takes it too",
        "",
        '$body body "%s.smd"' % a.name,
        '$sequence idle "%s.smd" fps 1' % a.name,
        "",
        '$collisionmodel "%s_phys.smd"' % a.name,
        "{",
        "\t$mass %g" % a.mass,
    ]
    if pieces > 1:
        lines.append("\t$concave")
    lines += ["}", ""]
    with open(qc, "w") as f:
        f.write("\n".join(lines))


def write_material(a, png):
    python = os.path.join(REPO, "tools", "venv", "bin", "python")
    if not os.path.exists(python):
        sys.exit("tools/venv is missing: run tools/setup_venv.sh, or pass --no-vtf")
    cmd = [python, os.path.join(REPO, "tools", "img2vtf.py"), png, "models/%s/%s" % (a.model_dir, a.name),
           "--surfaceprop", a.surfaceprop]
    if a.game_dir:
        cmd += ["--game-dir", a.game_dir]
    subprocess.run(cmd, check=True)


def main():
    a = parse()
    reset()
    import_file(a.model)
    ref = bpy.data.collections.new(a.name)
    bpy.context.scene.collection.children.link(ref)
    ob = merge(a.name, ref)
    phys = bpy.data.collections.new(a.name + "_phys")
    bpy.context.scene.collection.children.link(phys)
    before = triangle_count(ob.data)
    if a.triangles:
        decimate(ob, a.triangles)
    me = ob.data
    place(me, a)  # last, since decimating moves the bounds

    os.makedirs(a.out, exist_ok=True)
    png = os.path.join(a.out, a.name + ".png")
    mode = make_texture(ob, png, a)

    # one SMD material, named after the prop
    old = bpy.data.materials.get(a.name)
    if old:
        old.name = "source_" + a.name
    me.materials.clear()
    me.materials.append(bpy.data.materials.new(a.name))
    me.polygons.foreach_set("material_index", [0] * len(me.polygons))
    if a.smooth_angle > 0:
        me.shade_smooth()
        me.set_sharp_from_angle(angle=math.radians(a.smooth_angle))
    else:
        me.shade_flat()

    pieces = build_phys(a.name, me, phys, a.phys_boxes)
    lo, hi = bounds(me)
    summary = "imported %s: %d triangles (source %d), %d collision piece(s), %s texture, bounds %s .. %s" % (
        a.name, triangle_count(me), before, pieces, mode,
        tuple(round(x, 1) for x in lo), tuple(round(x, 1) for x in hi))
    export_smd(a.out, [ref, phys])  # invalidates me
    write_qc(a, pieces)
    if not a.no_vtf:
        write_material(a, png)
    print(summary)


if __name__ == "__main__":
    try:
        main()
    except Exception:  # Blender would print it and exit 0
        import traceback
        traceback.print_exc()
        sys.exit(1)
