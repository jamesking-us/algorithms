"""Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line."""

from algoviz import TracedPlane, Tracer


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def cross(plane: TracedPlane, o: int, a: int, b: int) -> float:
    """Twice the signed area of the triangle o, a, b.

    Positive when b lies to the left of the line from o through a, negative when it lies to the
    right, zero when the three points lie on one line.
    """
    ax = plane.x(a) - plane.x(o)
    ay = plane.y(a) - plane.y(o)
    bx = plane.x(b) - plane.x(o)
    by = plane.y(b) - plane.y(o)
    return ax * by - ay * bx


def along(plane: TracedPlane, p: int, q: int, r: int) -> float:
    """How far r lies in the direction from p to q, times the length of pq: a dot product."""
    return (plane.x(r) - plane.x(p)) * (plane.x(q) - plane.x(p)) + (plane.y(r) - plane.y(p)) * (plane.y(q) - plane.y(p))


def right_of(plane: TracedPlane, p: int, q: int, points: list[int]) -> list[int]:
    """The points strictly to the right of the line from p to q."""
    return [r for r in points if cross(plane, p, q, r) < 0]


def corners(plane: TracedPlane, points: list[int]) -> list[tuple[float, float]]:
    """Where the points are, for drawing a line through them."""
    return [(plane.x(p), plane.y(p)) for p in points]


class Quickhull:
    """Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs."""

    def __init__(self, plane: TracedPlane, t: Tracer) -> None:
        self.plane = plane
        self.t = t
        self.hull: list[int] = []
        self.discarded = 0

    def find(self, p: int, q: int, outside: list[int]) -> None:
        """Find the corners between p and q. `outside` holds the points right of p -> q, beyond the hull so far."""
        if not outside:
            return  # p -> q is an edge of the hull
        plane = self.plane
        self.t.enter("find", p=name(p), q=name(q))
        plane.path("dividing line", corners(plane, [p, q]), state="pivot")
        # The point farthest from the line. The cross product is its distance times |pq|, so no
        # square root is needed. On a tie, the one nearer p: a corner, not a point between two.
        far = outside[0]
        for r in outside[1:]:
            plane.pair(far, r)
            gain = cross(plane, q, p, r) - cross(plane, q, p, far)
            if gain > 0 or (gain == 0 and along(plane, p, q, r) < along(plane, p, q, far)):
                far = r
        plane.mark(far, "done")
        self.hull.insert(self.hull.index(p) + 1, far)
        plane.path("hull", corners(plane, self.hull), closed=True, state="active")

        # Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
        # of its two outer sides, and is searched from that side.
        plane.path("triangle", corners(plane, [p, far, q]), closed=True, state="frontier")
        first = right_of(plane, p, far, outside)
        second = right_of(plane, far, q, outside)
        inside = [r for r in outside if r != far and r not in first and r not in second]
        if inside:
            plane.mark_all(inside, "rejected")
            self.discarded += len(inside)
            self.t.set("discarded", self.discarded)
        plane.path("triangle", [])
        self.find(p, far, first)
        self.find(far, q, second)
        self.t.exit()


def quickhull(plane: TracedPlane, t: Tracer, points: list[int]) -> list[int]:
    """Return the corners of the convex hull, counter-clockwise from the leftmost point.

    The points must be distinct.
    """
    # The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
    a = min(points, key=lambda p: (plane.x(p), plane.y(p)))
    b = max(points, key=lambda p: (plane.x(p), plane.y(p)))
    search = Quickhull(plane, t)
    search.hull = [a]
    plane.mark(a, "done")
    if b != a:
        search.hull.append(b)
        plane.mark(b, "done")
        plane.path("hull", corners(plane, search.hull), closed=True, state="active")
        # The line from a to b splits the rest: below it, then above it on the way back.
        below = right_of(plane, a, b, points)
        above = right_of(plane, b, a, points)
        between = [r for r in points if r != a and r != b and r not in below and r not in above]
        if between:
            plane.mark_all(between, "rejected")  # on the line itself, between two corners
            search.discarded = len(between)
            t.set("discarded", search.discarded)
        search.find(a, b, below)
        search.find(b, a, above)
        plane.path("dividing line", [])
    plane.path("hull", corners(plane, search.hull), closed=True, state="done")
    t.set("corners", len(search.hull))
    return search.hull


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    points = [plane.add(x, y, name(i)) for i, (x, y) in enumerate(input["points"])]
    quickhull(plane, t, points)
