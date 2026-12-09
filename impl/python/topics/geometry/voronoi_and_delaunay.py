"""Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.

The tests that decide anything are exact: coordinates are whole numbers and the in-circle
test is an integer determinant. Circumcentres are fractions, and are turned into floating
point only to be drawn.
"""

from algoviz import TracedPlane, Tracer, fmath

# A triangle far larger than the picture that holds every point (0..60): its corners lie
# far outside the plane, so the edges that reach them leave the picture.
SUPER = [(-9973, -10007), (10039, -9967), (31, 10009)]
STEPS = 48  # corners of the polygon drawn for a circle
TURN = 6.283185307179586 / STEPS


def name(i: int) -> str:
    """Point names: A, B, ..., Z, then A1, B1, ..."""
    letter = chr(ord("A") + i % 26)
    return letter if i < 26 else letter + str(i // 26)


def in_circle(ax: int, ay: int, bx: int, by: int, cx: int, cy: int, dx: int, dy: int) -> int:
    """Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.

    The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
    """
    adx = ax - dx
    ady = ay - dy
    bdx = bx - dx
    bdy = by - dy
    cdx = cx - dx
    cdy = cy - dy
    ad = adx * adx + ady * ady
    bd = bdx * bdx + bdy * bdy
    cd = cdx * cdx + cdy * cdy
    return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy)


def circumcentre(ax: int, ay: int, bx: int, by: int, cx: int, cy: int) -> tuple[float, float]:
    """The centre of the circle through a, b and c: two exact fractions, one division each."""
    d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
    a2 = ax * ax + ay * ay
    b2 = bx * bx + by * by
    c2 = cx * cx + cy * cy
    ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by)
    uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax)
    return ux / d, uy / d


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


class Delaunay:
    """Triangles are lists [a, b, c] of vertex numbers in counter-clockwise order. Vertices
    0 .. n-1 are the points; n, n+1 and n+2 are the corners of the super-triangle."""

    def __init__(self, t: Tracer, plane: TracedPlane, xs: list[int], ys: list[int]) -> None:
        self.t = t
        self.plane = plane
        self.n = len(xs)
        self.xs = xs + [corner[0] for corner in SUPER]
        self.ys = ys + [corner[1] for corner in SUPER]
        self.triangles: list[list[int]] = []
        self.drawn: set[tuple[int, int]] = set()  # the edges on screen
        self.fan: list[tuple[int, int]] = []  # the edges made by the last insertion
        self.tests = 0

    def is_super(self, v: int) -> bool:
        return v >= self.n

    # -- drawing edges -------------------------------------------------------------

    def draw_edge(self, u: int, v: int, state: str | None) -> None:
        a, b = min(u, v), max(u, v)
        if self.is_super(a):
            return  # both ends are far outside the picture
        self.drawn.add((a, b))
        self.plane.path(f"edge {a} {b}", [(self.xs[a], self.ys[a]), (self.xs[b], self.ys[b])], state=state)

    def erase_edge(self, u: int, v: int) -> None:
        a, b = min(u, v), max(u, v)
        if (a, b) in self.drawn:
            self.drawn.remove((a, b))
            self.plane.path(f"edge {a} {b}", [])

    # -- Bowyer-Watson -------------------------------------------------------------

    def triangulate(self) -> list[list[int]]:
        n = self.n
        self.triangles.append([n, n + 1, n + 2])
        self.t.note("Start with one huge triangle around every point; its corners are far outside the picture")
        for p in range(n):
            self.insert(p)
        self.remove_super()
        return self.triangles

    def contains(self, triangle: list[int], p: int) -> bool:
        """Is point p strictly inside the circle through the triangle's corners?"""
        a, b, c = triangle
        return in_circle(self.xs[a], self.ys[a], self.xs[b], self.ys[b], self.xs[c], self.ys[c],
                         self.xs[p], self.ys[p]) > 0

    def insert(self, p: int) -> None:
        """Remove every triangle whose circle holds p, then join p to the edge of the hole."""
        for u, v in self.fan:
            self.draw_edge(u, v, None)
        self.fan = []
        self.plane.mark(p, "active")

        bad = []
        kept = []
        for triangle in self.triangles:
            self.tests += 1
            if self.contains(triangle, p):
                bad.append(triangle)
            else:
                kept.append(triangle)
        self.t.set("in-circle tests", self.tests)
        self.t.set("cavity triangles", len(bad))
        circles = 0
        for a, b, c in bad:
            if not (self.is_super(a) or self.is_super(b) or self.is_super(c)):
                centre_x, centre_y = circumcentre(self.xs[a], self.ys[a], self.xs[b], self.ys[b],
                                                  self.xs[c], self.ys[c])
                self.plane.path(f"circle {circles}", circle(centre_x, centre_y, self.xs[a], self.ys[a]),
                                closed=True, state="rejected")
                circles += 1

        # The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
        # edge is inside the hole, and goes.
        boundary = []
        for i, triangle in enumerate(bad):
            for k in range(3):
                u = triangle[k]
                v = triangle[(k + 1) % 3]
                shared = False
                for j, other in enumerate(bad):
                    if j != i and self.has_edge(other, v, u):
                        shared = True
                if not shared:
                    boundary.append((u, v))
                elif u < v:
                    self.erase_edge(u, v)
        self.triangles = kept
        for u, v in boundary:
            self.triangles.append([u, v, p])
            self.draw_edge(p, u, "active")
            self.fan.append((p, u))
        for k in range(circles):
            self.plane.path(f"circle {k}", [])
        self.plane.mark(p, "visited")
        self.t.set("triangles", len(self.triangles))

    def has_edge(self, triangle: list[int], u: int, v: int) -> bool:
        """Does the triangle have the directed edge u -> v?"""
        for k in range(3):
            if triangle[k] == u and triangle[(k + 1) % 3] == v:
                return True
        return False

    def remove_super(self) -> None:
        """Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation."""
        for u, v in self.fan:
            self.draw_edge(u, v, None)
        self.fan = []
        self.t.note("Drop every triangle that uses a corner of the huge triangle")
        kept = []
        for triangle in self.triangles:
            if any(self.is_super(v) for v in triangle):
                for k in range(3):
                    u = triangle[k]
                    v = triangle[(k + 1) % 3]
                    if self.is_super(u) or self.is_super(v):
                        self.erase_edge(u, v)  # an edge between two points stays: it is on the hull
            else:
                kept.append(triangle)
        self.triangles = kept
        self.t.set("triangles", len(self.triangles))
        self.plane.mark_all(list(range(self.n)), "done")

    # -- Voronoi -------------------------------------------------------------------

    def voronoi(self) -> None:
        """Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that
        share an edge; an edge on the hull gets a ray outwards instead."""
        self.t.note("The Voronoi diagram: join the circumcentres of every two triangles that share an edge")
        centres = []
        for a, b, c in self.triangles:
            centre = circumcentre(self.xs[a], self.ys[a], self.xs[b], self.ys[b], self.xs[c], self.ys[c])
            centres.append(centre)
            x, y = centre
            if self.plane.x_min() <= x <= self.plane.x_max() and self.plane.y_min() <= y <= self.plane.y_max():
                self.plane.add(x, y, None, "diamond")
        rays = 0
        for i, triangle in enumerate(self.triangles):
            for k in range(3):
                u = triangle[k]
                v = triangle[(k + 1) % 3]
                neighbour = -1
                for j, other in enumerate(self.triangles):
                    if self.has_edge(other, v, u):
                        neighbour = j
                if neighbour > i:
                    self.plane.path(f"voronoi {i} {neighbour}", [centres[i], centres[neighbour]], state="path")
                elif neighbour < 0:
                    # A hull edge: the cell boundary runs out to the right of u -> v, for ever.
                    out_x = centres[i][0] + 100.0 * (self.ys[v] - self.ys[u])
                    out_y = centres[i][1] - 100.0 * (self.xs[v] - self.xs[u])
                    self.plane.path(f"ray {rays}", [centres[i], (out_x, out_y)], state="path")
                    rays += 1


def run(input: dict, t: Tracer) -> None:
    plane = t.plane("plane", input["plane"])
    xs = [p[0] for p in input["points"]]
    ys = [p[1] for p in input["points"]]
    for i in range(len(xs)):
        plane.add(xs[i], ys[i], name(i))
    delaunay = Delaunay(t, plane, xs, ys)
    delaunay.triangulate()
    delaunay.voronoi()
