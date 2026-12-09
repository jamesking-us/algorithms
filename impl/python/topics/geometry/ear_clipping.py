"""Ear clipping: triangulate a simple polygon by cutting off one ear at a time."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def cross(plane: TracedPlane, o: int, a: int, b: int) -> float:
    """Twice the signed area of the triangle o, a, b.

    Positive when the walk o -> a -> b turns left (counter-clockwise), negative when it turns
    right, zero when the three points lie on one line.
    """
    ax = plane.x(a) - plane.x(o)
    ay = plane.y(a) - plane.y(o)
    bx = plane.x(b) - plane.x(o)
    by = plane.y(b) - plane.y(o)
    return ax * by - ay * bx


def twice_area(plane: TracedPlane, corners: list[int]) -> float:
    """The shoelace formula: positive when the corners run counter-clockwise."""
    total = 0.0
    for i in range(len(corners)):
        a = corners[i]
        b = corners[(i + 1) % len(corners)]
        total += plane.x(a) * plane.y(b) - plane.x(b) * plane.y(a)
    return total


def in_triangle(plane: TracedPlane, a: int, b: int, c: int, p: int) -> bool:
    """Is p inside the counter-clockwise triangle a, b, c, or on its boundary?"""
    return cross(plane, a, b, p) >= 0 and cross(plane, b, c, p) >= 0 and cross(plane, c, a, p) >= 0


def corners(plane: TracedPlane, points: list[int]) -> list[tuple[float, float]]:
    """Where the points are, for drawing a line through them."""
    return [(plane.x(p), plane.y(p)) for p in points]


def is_ear(plane: TracedPlane, t: Tracer, polygon: list[int], k: int) -> bool:
    """Can the corner polygon[k] be cut off, along the diagonal between its two neighbours?"""
    m = len(polygon)
    a = polygon[(k + m - 1) % m]
    b = polygon[k]
    c = polygon[(k + 1) % m]
    plane.path("candidate", corners(plane, [a, b, c]), closed=True, state="active")
    # The polygon must turn left at b, or the triangle lies outside it.
    if cross(plane, a, b, c) <= 0:
        t.set("test", name(b) + " is a reflex corner")
        return False
    # No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
    for i in range(m):
        v = polygon[i]
        if v == a or v == b or v == c:
            continue
        if cross(plane, polygon[(i + m - 1) % m], v, polygon[(i + 1) % m]) > 0:
            continue  # convex
        plane.pair(b, v)
        if in_triangle(plane, a, b, c, v):
            t.set("test", name(v) + " is inside")
            return False
    t.set("test", name(b) + " is an ear")
    return True


def ear_clipping(plane: TracedPlane, t: Tracer, n: int) -> list[tuple[int, int, int]]:
    """Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order."""
    polygon = list(range(n))
    if twice_area(plane, polygon) < 0:
        polygon.reverse()
        t.note("The corners run clockwise: walk them the other way, so that the inside is on the left")
    triangles: list[tuple[int, int, int]] = []
    k = 0
    misses = 0  # corners tested since the last ear; a simple polygon always has an ear
    while len(polygon) > 3 and misses < len(polygon):
        m = len(polygon)
        plane.mark(polygon[k], "active")
        if is_ear(plane, t, polygon, k):
            a = polygon[(k + m - 1) % m]
            b = polygon[k]
            c = polygon[(k + 1) % m]
            triangles.append((a, b, c))
            plane.path("triangle " + name(a) + name(b) + name(c), corners(plane, [a, b, c]), closed=True, state="done")
            plane.mark(b, "done")
            polygon.pop(k)
            plane.path("polygon", corners(plane, polygon), closed=True)
            t.set("triangles", len(triangles))
            k = k % len(polygon)  # go on with the corner after the ear
            misses = 0
        else:
            plane.mark(polygon[k], "idle")
            k = (k + 1) % m
            misses += 1
    plane.path("candidate", [])
    if len(polygon) == 3:
        a, b, c = polygon
        triangles.append((a, b, c))
        plane.path("triangle " + name(a) + name(b) + name(c), corners(plane, polygon), closed=True, state="done")
        t.set("triangles", len(triangles))
    return triangles


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Clipped")
    plane = t.plane("plane", input["plane"])
    for i, (x, y) in enumerate(input["polygon"]):
        plane.add(x, y, name(i))
    n = len(input["polygon"])
    plane.path("polygon", corners(plane, list(range(n))), closed=True)
    ear_clipping(plane, t, n)
    plane.path("polygon", corners(plane, list(range(n))), closed=True)
