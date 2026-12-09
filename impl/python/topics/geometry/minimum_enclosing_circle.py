"""Welzl's algorithm: the smallest circle around a set of points, in expected linear time.

The points are shuffled, then added one at a time. A point outside the circle so far must lie on
the new circle, which is found by the same method with that point held on the boundary. Every
decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
integer determinant. The centre and radius are fractions, turned into floating point only to be
drawn.
"""

from algoviz import Prng, TracedPlane, Tracer, fmath

STEPS = 48  # corners of the polygon drawn for a circle
TURN = 6.283185307179586 / STEPS


def circle(cx: float, cy: float, px: float, py: float) -> list[tuple[float, float]]:
    """A circle around (cx, cy) through (px, py), as a polygon: no square root is needed."""
    dx = px - cx
    dy = py - cy
    corners = []
    for k in range(STEPS):
        c = fmath.cos(k * TURN)
        s = fmath.sin(k * TURN)
        corners.append((cx + (dx * c - dy * s), cy + (dx * s + dy * c)))
    return corners


class Welzl:
    """The circle is kept as the one, two or three points that lie on it.

    One point: a circle of radius zero. Two: the circle with them at the ends of a diameter.
    Three: the circle through all of them.
    """

    def __init__(self, plane: TracedPlane, t: Tracer, xs: list[int], ys: list[int]) -> None:
        self.plane = plane
        self.t = t
        self.xs = xs
        self.ys = ys
        self.boundary: list[int] = []
        self.shown = False  # is a circle on screen?

    def distance2(self, a: int, b: int) -> int:
        """The squared distance between two points."""
        dx = self.xs[b] - self.xs[a]
        dy = self.ys[b] - self.ys[a]
        return dx * dx + dy * dy

    def orientation(self, a: int, b: int, c: int) -> int:
        """Positive when a, b, c run counter-clockwise, negative when clockwise."""
        xs, ys = self.xs, self.ys
        return (xs[b] - xs[a]) * (ys[c] - ys[a]) - (ys[b] - ys[a]) * (xs[c] - xs[a])

    def in_circle(self, a: int, b: int, c: int, d: int) -> int:
        """Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.

        The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
        """
        xs, ys = self.xs, self.ys
        adx = xs[a] - xs[d]
        ady = ys[a] - ys[d]
        bdx = xs[b] - xs[d]
        bdy = ys[b] - ys[d]
        cdx = xs[c] - xs[d]
        cdy = ys[c] - ys[d]
        ad = adx * adx + ady * ady
        bd = bdx * bdx + bdy * bdy
        cd = cdx * cdx + cdy * cdy
        return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy)

    def contains(self, p: int) -> bool:
        """Is p inside the circle, or on it?"""
        xs, ys = self.xs, self.ys
        if len(self.boundary) == 1:
            a = self.boundary[0]
            return xs[p] == xs[a] and ys[p] == ys[a]
        if len(self.boundary) == 2:
            # Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
            a, b = self.boundary
            return (xs[p] - xs[a]) * (xs[p] - xs[b]) + (ys[p] - ys[a]) * (ys[p] - ys[b]) <= 0
        a, b, c = self.boundary
        side = self.in_circle(a, b, c, p)
        return side >= 0 if self.orientation(a, b, c) > 0 else side <= 0

    def test(self, p: int) -> bool:
        """Test one point, and show the answer."""
        self.plane.probe(p)
        inside = self.contains(p)
        self.t.set("test", str(p + 1) + (" is inside" if inside else " is outside"))
        return inside

    def draw(self, state: str = "active") -> None:
        """Show the circle through the boundary points, and its squared radius."""
        xs, ys = self.xs, self.ys
        a = self.boundary[0]
        if len(self.boundary) == 1:
            if self.shown:
                self.plane.path("circle", [])  # it shrinks to the single point
                self.shown = False
            self.t.set("radius²", 0)
            return
        if len(self.boundary) == 2:
            b = self.boundary[1]
            cx = (xs[a] + xs[b]) / 2
            cy = (ys[a] + ys[b]) / 2
            radius2 = self.distance2(a, b) / 4
        else:
            b, c = self.boundary[1], self.boundary[2]
            # The circumcentre: two exact fractions, one division each.
            d = 2 * (xs[a] * (ys[b] - ys[c]) + xs[b] * (ys[c] - ys[a]) + xs[c] * (ys[a] - ys[b]))
            a2 = xs[a] * xs[a] + ys[a] * ys[a]
            b2 = xs[b] * xs[b] + ys[b] * ys[b]
            c2 = xs[c] * xs[c] + ys[c] * ys[c]
            ux = a2 * (ys[b] - ys[c]) + b2 * (ys[c] - ys[a]) + c2 * (ys[a] - ys[b])
            uy = a2 * (xs[c] - xs[b]) + b2 * (xs[a] - xs[c]) + c2 * (xs[b] - xs[a])
            cx = ux / d
            cy = uy / d
            # The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
            radius2 = self.distance2(a, b) * self.distance2(b, c) * self.distance2(c, a) / (d * d)
        self.plane.path("circle", circle(cx, cy, xs[a], ys[a]), closed=True, state=state)
        self.shown = True
        self.t.set("radius²", radius2)

    def solve(self, n: int) -> list[int]:
        """Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle."""
        plane = self.plane
        self.boundary = [0]
        self.draw()
        plane.mark(0, "visited")
        for i in range(1, n):
            if not self.test(i):
                # i is outside the smallest circle of the points before it, so it lies on the
                # smallest circle of them all. Start again with i held on the boundary.
                plane.mark(i, "pivot")
                self.boundary = [i]
                self.draw()
                for j in range(i):
                    if not self.test(j):
                        # Now i and j are both on the boundary.
                        plane.mark(j, "pivot")
                        self.boundary = [i, j]
                        self.draw()
                        for k in range(j):
                            if not self.test(k):
                                # Three points fix the circle.
                                self.boundary = [i, j, k]
                                self.draw()
                        plane.mark(j, "visited")
            plane.mark(i, "visited")
        self.draw("done")
        return self.boundary


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Held on the circle")
    t.legend("visited", "Added")
    # Shuffle first, then number the points in the order they will be added.
    order = list(range(len(input["points"])))
    Prng(input["seed"]).shuffle(order)
    plane = t.plane("plane", input["plane"])
    xs = []
    ys = []
    for k, i in enumerate(order):
        x, y = input["points"][i]
        xs.append(x)
        ys.append(y)
        plane.add(x, y, str(k + 1))
    t.note("The points are shuffled, and numbered in the order they are added")
    search = Welzl(plane, t, xs, ys)
    boundary = search.solve(len(xs))
    plane.mark_all(boundary, "path")
