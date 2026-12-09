"""Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning."""

from functools import cmp_to_key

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


def distance2(plane: TracedPlane, a: int, b: int) -> float:
    """The squared distance between two points: enough to tell which of two is nearer."""
    dx = plane.x(b) - plane.x(a)
    dy = plane.y(b) - plane.y(a)
    return dx * dx + dy * dy


def lowest(plane: TracedPlane, points: list[int]) -> int:
    """The lowest point, and the leftmost of those if several are equally low. It is always a corner."""
    best = points[0]
    for p in points[1:]:
        if plane.y(p) < plane.y(best) or (plane.y(p) == plane.y(best) and plane.x(p) < plane.x(best)):
            best = p
    return best


def by_angle(plane: TracedPlane, pivot: int, a: int, b: int) -> int:
    """Order two points by the direction in which the pivot sees them, counter-clockwise.

    No angle is computed: a comes first exactly when pivot -> a -> b turns left.
    """
    turn = cross(plane, pivot, a, b)
    if turn != 0:
        return -1 if turn > 0 else 1
    # The same direction: the nearer one first, so that the scan meets the farther one later.
    near = distance2(plane, pivot, a)
    far = distance2(plane, pivot, b)
    if near != far:
        return -1 if near < far else 1
    return a - b


def turns_left(plane: TracedPlane, t: Tracer, a: int, b: int, c: int) -> bool:
    """The turn test: does the walk a -> b -> c turn left at b?"""
    plane.pair(b, c)
    turn = cross(plane, a, b, c)
    t.set("turn", "left" if turn > 0 else "right" if turn < 0 else "straight")
    return turn > 0


def corners(plane: TracedPlane, points: list[int]) -> list[tuple[float, float]]:
    """Where the points are, for drawing a line through them."""
    return [(plane.x(p), plane.y(p)) for p in points]


def graham_scan(plane: TracedPlane, t: Tracer, points: list[int]) -> list[int]:
    """Return the corners of the convex hull, counter-clockwise from the lowest point."""
    pivot = lowest(plane, points)
    plane.mark(pivot, "pivot")
    others = [p for p in points if p != pivot]
    order = [pivot] + sorted(others, key=cmp_to_key(lambda a, b: by_angle(plane, pivot, a, b)))
    plane.path("sorted order", corners(plane, order), closed=True)

    hull = [pivot]  # a stack: the last element is the top
    plane.path("hull", corners(plane, hull), state="active")
    for p in order[1:]:
        # While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
        while len(hull) >= 2 and not turns_left(plane, t, hull[-2], hull[-1], p):
            plane.mark(hull[-1], "rejected")
            hull.pop()
            plane.path("hull", corners(plane, hull), state="active")
        hull.append(p)
        plane.extend("hull", plane.x(p), plane.y(p))

    plane.path("sorted order", [])
    plane.path("hull", corners(plane, hull), closed=True, state="done")
    t.set("corners", len(hull))
    return hull


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    points = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(input["points"])]
    graham_scan(plane, t, points)
