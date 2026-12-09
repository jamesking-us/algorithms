"""Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners."""

from algoviz import TracedPlane, Tracer

REACH = 64  # how many edge lengths a caliper line runs each way: far past the picture


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def cross(plane: TracedPlane, o: int, a: int, b: int) -> float:
    """Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.

    For a fixed o and a it grows with b's distance from that line, so it compares distances
    without a square root.
    """
    ax = plane.x(a) - plane.x(o)
    ay = plane.y(a) - plane.y(o)
    bx = plane.x(b) - plane.x(o)
    by = plane.y(b) - plane.y(o)
    return ax * by - ay * bx


def distance2(plane: TracedPlane, a: int, b: int) -> float:
    """The squared distance between two points: enough to tell which of two is farther."""
    dx = plane.x(b) - plane.x(a)
    dy = plane.y(b) - plane.y(a)
    return dx * dx + dy * dy


class Calipers:
    """Finds the two corners of a convex polygon that are farthest apart."""

    def __init__(self, plane: TracedPlane, t: Tracer) -> None:
        self.plane = plane
        self.t = t
        self.best = -1  # the largest squared distance measured so far
        self.pair = (-1, -1)
        self.measured = 0

    def measure(self, a: int, b: int) -> None:
        """Measure one antipodal pair, and remember it if it is the farthest so far."""
        plane = self.plane
        plane.pair(a, b)
        squared = distance2(plane, a, b)
        self.measured += 1
        self.t.set("pairs measured", self.measured)
        if squared > self.best:
            self.best = squared
            self.pair = (a, b)
            plane.path("farthest pair", [(plane.x(a), plane.y(a)), (plane.x(b), plane.y(b))], state="path")
            self.t.set("best d²", squared)

    def caliper(self, label: str, through: int, i: int, j: int) -> None:
        """Draw a line through point `through`, parallel to the edge from i to j."""
        plane = self.plane
        dx = plane.x(j) - plane.x(i)
        dy = plane.y(j) - plane.y(i)
        x = plane.x(through)
        y = plane.y(through)
        plane.path(label, [(x - REACH * dx, y - REACH * dy), (x + REACH * dx, y + REACH * dy)], state="pivot")

    def diameter(self, n: int) -> tuple[int, int]:
        """The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line."""
        if n == 2:
            self.measure(0, 1)
        if n <= 2:
            return self.pair
        plane = self.plane
        j = 2  # the first corner past the edge from 0 to 1
        plane.mark(j, "active")
        for i in range(n):
            k = (i + 1) % n
            # One caliper lies along the edge i -> k. Turn the other round to the corner farthest
            # from that edge: the next corner is farther exactly when its triangle is larger.
            self.caliper("caliper", i, i, k)
            self.caliper("opposite caliper", j, i, k)
            while cross(plane, i, k, (j + 1) % n) > cross(plane, i, k, j):
                plane.mark(j, "idle")
                j = (j + 1) % n
                plane.mark(j, "active")
                self.caliper("opposite caliper", j, i, k)
            # j is antipodal to both ends of the edge: the two calipers touch them.
            self.measure(i, j)
            self.measure(k, j)
        plane.mark(j, "idle")
        plane.path("caliper", [])
        plane.path("opposite caliper", [])
        return self.pair


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    for i, (x, y) in enumerate(input["polygon"]):
        plane.add(x, y, name(i))
    plane.path("polygon", [(x, y) for x, y in input["polygon"]], closed=True)
    a, b = Calipers(plane, t).diameter(len(input["polygon"]))
    if a >= 0:
        plane.mark_all([a, b], "path")
