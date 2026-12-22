"""The karts' skeleton: body, steering and wheel bones that the client moves (C_HL2MP_Player::BuildTransformations).

    root                       on the ground, never moves; holds the axles and the wheel_* attachments
      body                     everything but the wheels: leans, pitches and squashes over the tyres
        steering_wheel         local Z along the steering column
      steer_fl, steer_fr       front wheels, local Z up through the wheel's centre
        spin_fl, spin_fr       local Z along the axle, to the kart's left
      spin_rl, spin_rr         the same for the rear wheels

Every bone turns about its local Z. A wheel's radius is its spin bone's height above the floor.
Imported by assets_src/kart_*/build_kart_*.py.
"""
import bmesh
import bpy
from mathutils import Vector


def rig(ob, collection, front, rear, steering_wheel, steering_wheel_reach):
    """Skin the joined kart mesh `ob` to a new skeleton. Each part is a separate mesh island, so an island goes to
    the bone whose part its centre lies in.

    front, rear: (x, half track, radius, width) of the wheels. steering_wheel: matrix of its centre and column.
    steering_wheel_reach: islands centred closer than this to it belong to the steering wheel.
    Returns the number of vertices per bone."""
    column = tuple(steering_wheel.to_3x3() @ Vector((0, 0, 1)))
    left = (0, 1, 0)
    bones = {"body": ("root", (0, 0, 0), (0, 0, 1)),
             "steering_wheel": ("body", tuple(steering_wheel.translation), column)}
    for side, s in (("l", 1), ("r", -1)):
        pivot = (front[0], s * front[1], front[2])
        bones["steer_f" + side] = ("root", pivot, (0, 0, 1))
        bones["spin_f" + side] = ("steer_f" + side, pivot, left)
        bones["spin_r" + side] = ("root", (rear[0], s * rear[1], rear[2]), left)

    arm = bpy.data.armatures.new(ob.name + "_skeleton")
    skel = bpy.data.objects.new(ob.name + "_skeleton", arm)
    collection.objects.link(skel)
    bpy.context.view_layer.objects.active = skel
    bpy.ops.object.mode_set(mode="EDIT")
    root = arm.edit_bones.new("root")
    root.head, root.tail = (0, 0, 0), (0, 4, 0)
    for name, (parent, pivot, axis) in bones.items():
        b = arm.edit_bones.new(name)
        axis = Vector(axis)
        # the bone points along a direction square to its axis; align_roll then turns its local Z onto the axis
        b.head = pivot
        b.tail = Vector(pivot) + 4 * axis.cross(Vector((1, 0, 0))).normalized()
        b.align_roll(axis)
        b.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")

    def bone_for(c):
        for end, (x, y, radius, width) in (("f", front), ("r", rear)):
            hub = Vector((x, 0, radius))
            if (c - hub).length < 0.5:
                return "root"  # the axle
            hub.y = y if c.y > 0 else -y
            if abs(c.y - hub.y) < width / 2 and Vector((c.x - hub.x, c.z - hub.z)).length < radius:
                return "spin_" + end + ("l" if c.y > 0 else "r")
        if (c - steering_wheel.translation).length < steering_wheel_reach:
            return "steering_wheel"
        return "body"

    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.verts.ensure_lookup_table()
    groups = {}
    seen = set()
    for v in bm.verts:
        if v.index in seen:
            continue
        island, stack = [], [v]
        seen.add(v.index)
        while stack:
            u = stack.pop()
            island.append(u.index)
            for e in u.link_edges:
                w = e.other_vert(u)
                if w.index not in seen:
                    seen.add(w.index)
                    stack.append(w)
        c = sum((bm.verts[i].co for i in island), Vector()) / len(island)
        groups.setdefault(bone_for(c), []).extend(island)
    bm.free()
    for name in ["root"] + list(bones):
        ob.vertex_groups.new(name=name).add(groups.get(name, []), 1.0, "REPLACE")
    counts = {name: len(v) for name, v in groups.items()}
    wheels = {counts.get("spin_" + w, 0) for w in ("fl", "fr", "rl", "rr")}
    if len(wheels) != 1 or wheels == {0}:
        raise RuntimeError("the four wheels are built alike but got different vertex counts: %s" % counts)
    ob.parent = skel
    ob.modifiers.new("skeleton", "ARMATURE").object = skel
    return counts


def attachment_bone(name):
    """The bone an attachment hangs on: tyre contact patches stay on the ground, the rest moves with the body."""
    return "root" if name.startswith("wheel_") else "body"
