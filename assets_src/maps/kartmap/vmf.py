"""The VMF writer: a Map collects brushes and entities, then writes them as the text file Hammer and vbsp read."""
from . import brushes
from .geom import plane

BRUSH_COLOR = "0 180 220"       # editor colours: world brushes, and entities with their brushes
ENTITY_COLOR = "220 30 220"


def fmt(v):
    """A point as VMF plane text, "(x y z)"."""
    return "(%s)" % " ".join("%g" % c for c in v)


class Map:
    """A map being built. Ids are handed out in call order, so the same calls always write the same file."""

    def __init__(self, sky="sky_day01_01"):
        self.sky = sky
        self.next_id = 1        # the world itself has id 1
        self.solids = []        # world brushes: (id, [(side id, Side), ...], centre)
        self.entities = []      # (id, classname, origin or None, keyvalues, solids)

    def id(self):
        """A new unique id."""
        self.next_id += 1
        return self.next_id

    def add(self, brush, solids=None):
        """Adds a brushes.Brush to the world, or to an entity's list `solids`.

        Returns its side ids as {"bottom": id, "top": id, "side": [id, ...]}, e.g. for an info_overlay's `sides`."""
        sid = self.id()
        sides = [(self.id(), side) for side in brush.sides]
        (self.solids if solids is None else solids).append((sid, sides, brush.centre))
        ids = [i for i, _ in sides]
        return {"bottom": ids[0], "top": ids[1], "side": ids[2:]}

    def prism(self, base, z0, top, mats):
        """Adds a world brush with a polygon base and a planar, possibly sloped top: see brushes.prism()."""
        return self.add(brushes.prism(base, z0, top, mats))

    def box(self, x0, y0, z0, x1, y1, z1, mats):
        """Adds an axis-aligned world brush: see brushes.box()."""
        return self.add(brushes.box(x0, y0, z0, x1, y1, z1, mats))

    def entity(self, classname, origin, **kv):
        """Adds a point entity with keyvalues `kv`."""
        self.entities.append((self.id(), classname, origin, kv, []))

    def trigger(self, classname, x0, y0, x1, y1, height=512, **kv):
        """Adds a brush entity of one tools/toolstrigger box from the floor (z 0) up to `height`."""
        eid = self.id()
        solids = []
        self.add(brushes.box(x0, y0, 0, x1, y1, height, brushes.TRIGGER), solids)
        self.entities.append((eid, classname, None, dict(kv, spawnflags="1", StartDisabled="0"), solids))

    def save(self, path):
        """Writes the map to the file `path`."""
        with open(path, "w", newline="\n") as f:
            self.write(f)

    def write(self, f):
        """Writes the map as VMF text to the open file `f`."""
        w = f.write
        w('versioninfo\n{\n\t"editorversion" "400"\n\t"editorbuild" "8864"\n\t"mapversion" "1"\n'
          '\t"formatversion" "100"\n\t"prefab" "0"\n}\n')
        w('visgroups\n{\n}\n')
        w('viewsettings\n{\n\t"bSnapToGrid" "1"\n\t"bShowGrid" "1"\n\t"bShowLogicalGrid" "0"\n'
          '\t"nGridSpacing" "64"\n\t"bShow3DGrid" "0"\n}\n')
        w('world\n{\n\t"id" "1"\n\t"mapversion" "1"\n\t"classname" "worldspawn"\n\t"skyname" "%s"\n'
          '\t"maxpropscreenwidth" "-1"\n\t"detailvbsp" "detail.vbsp"\n\t"detailmaterial" "detail/detailsprites"\n'
          % self.sky)
        for solid in self.solids:
            write_solid(w, *solid, BRUSH_COLOR)
        w('}\n')
        for eid, classname, origin, kv, solids in self.entities:
            w('entity\n{\n\t"id" "%d"\n\t"classname" "%s"\n' % (eid, classname))
            for k, v in kv.items():
                w('\t"%s" "%s"\n' % (k, v))
            if origin is not None:
                w('\t"origin" "%s"\n' % " ".join("%g" % c for c in origin))
            for solid in solids:
                write_solid(w, *solid, ENTITY_COLOR)
            w('\teditor\n\t{\n\t\t"color" "%s"\n\t\t"visgroupshown" "1"\n\t\t"visgroupautoshown" "1"\n'
              '\t\t"logicalpos" "[0 0]"\n\t}\n}\n' % ENTITY_COLOR)
        w('cameras\n{\n\t"activecamera" "-1"\n}\n')
        w('cordon\n{\n\t"mins" "(-1024 -1024 -1024)"\n\t"maxs" "(1024 1024 1024)"\n\t"active" "0"\n}\n')


def write_solid(w, sid, sides, centre, color):
    """Writes one brush through the write function `w`."""
    w('\tsolid\n\t{\n\t\t"id" "%d"\n' % sid)
    for side_id, side in sides:
        points, normal = plane(side.loop, centre)
        face = side.face
        u, v = face.axes(normal)
        w('\t\tside\n\t\t{\n\t\t\t"id" "%d"\n\t\t\t"plane" "%s"\n\t\t\t"material" "%s"\n'
          '\t\t\t"uaxis" "%s"\n\t\t\t"vaxis" "%s"\n\t\t\t"rotation" "%g"\n\t\t\t"lightmapscale" "%d"\n'
          '\t\t\t"smoothing_groups" "%d"\n\t\t}\n'
          % (side_id, " ".join(fmt(p) for p in points), face.material.upper(), u, v, face.rotation, face.lightmap,
             brushes.smoothing_mask(face.smoothing)))
    w('\t\teditor\n\t\t{\n\t\t\t"color" "%s"\n\t\t\t"visgroupshown" "1"\n\t\t\t"visgroupautoshown" "1"\n\t\t}\n\t}\n'
      % color)
