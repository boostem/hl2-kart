"""Vector maths for brushes. Points and vectors are plain (x, y, z) tuples in Source units, z up."""


def sub(a, b):
    """a - b."""
    return tuple(p - q for p, q in zip(a, b))


def cross(a, b):
    """The cross product a x b."""
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    """The dot product of a and b."""
    return sum(p * q for p, q in zip(a, b))


def centroid(points):
    """The average of some points, which is always inside a convex brush or face."""
    return tuple(sum(p[k] for p in points) / len(points) for k in range(3))


def clockwise(points):
    """True if a convex polygon of (x, y) points runs clockwise seen from above."""
    a, b, c = points[:3]
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) < 0


def ccw(points):
    """The convex polygon of (x, y) points, reversed if needed to run counter-clockwise from above."""
    return points[::-1] if clockwise(points) else points


def plane(loop, centre):
    """The plane of a face, as three points in VMF order and its outward normal (not unit length).

    `loop` is the face's corners in order, `centre` any point inside the brush. In VMF order
    (p3 - p1) x (p2 - p1) points out of the brush."""
    p1, p2, p3 = loop[0], loop[1], loop[2]
    normal = cross(sub(p3, p1), sub(p2, p1))
    if dot(normal, sub(centroid(loop), centre)) < 0:
        p2, p3 = p3, p2
        normal = tuple(-c for c in normal)
    return (p1, p2, p3), normal
