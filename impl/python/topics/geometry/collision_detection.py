"""Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).

Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
a support point fails to get past it.
"""

from algoviz import TracedGrid, TracedPlane, Tracer

Point = tuple[float, float]
MAX_STEPS = 32  # GJK never needs this many steps on the shapes here; it only guards against looping


def square_root(x: float) -> float:
    """Newton's method from above: each step lands nearer the root, until it stops getting smaller."""
    if x <= 0.0:
        return 0.0
    r = x if x > 1.0 else 1.0
    while True:
        nxt = 0.5 * (r + x / r)
        if nxt >= r:
            return r
        r = nxt


def dot(a: Point, b: Point) -> float:
    return a[0] * b[0] + a[1] * b[1]


def cross(a: Point, b: Point) -> float:
    return a[0] * b[1] - a[1] * b[0]


def decimal(value: float) -> str:
    """The number to two decimal places, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100) + "." + str(hundredths % 100 // 10) + str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def box(poly: list[Point]) -> tuple[float, float, float, float]:
    """The axis-aligned bounding box: least x, least y, greatest x, greatest y."""
    xs = [p[0] for p in poly]
    ys = [p[1] for p in poly]
    return min(xs), min(ys), max(xs), max(ys)


def projection(poly: list[Point], axis: Point) -> tuple[float, float]:
    """The interval the polygon covers along the axis, in units of the axis's length squared."""
    lo = hi = dot(poly[0], axis)
    for p in poly[1:]:
        d = dot(p, axis)
        lo = min(lo, d)
        hi = max(hi, d)
    return lo, hi


def sat(a: list[Point], b: list[Point], shapes: TracedPlane, axes: TracedGrid, reach: float, t: Tracer) -> Point | None:
    """Project both polygons onto every edge normal. Returns None on finding a gap, or else the shortest
    vector that pushes B out of A (zero length when they only touch)."""
    best: Point | None = None
    best_row = -1
    least = 0.0  # the shortest push found so far
    for owner, poly in (("A", a), ("B", b)):
        for i in range(len(poly)):
            p, q = poly[i], poly[(i + 1) % len(poly)]
            axis = (q[1] - p[1], p[0] - q[0])  # the outward normal of edge p -> q of a counterclockwise polygon
            length2 = dot(axis, axis)
            unit = square_root(length2)
            a_lo, a_hi = projection(a, axis)
            b_lo, b_hi = projection(b, axis)
            # Distances along the axis are the projections divided by the axis's length.
            row = axes.add_row(f"{owner}{i + 1}")
            axes.set_real(row, 0, a_lo / unit)
            axes.set_real(row, 1, a_hi / unit)
            axes.set_real(row, 2, b_lo / unit)
            axes.set_real(row, 3, b_hi / unit)
            # The axis through the origin, across the plane, with each projection drawn along it.
            stretch = reach / unit
            shapes.path("axis", [(-axis[0] * stretch, -axis[1] * stretch), (axis[0] * stretch, axis[1] * stretch)])
            shapes.path("A on axis", [(axis[0] * a_lo / length2, axis[1] * a_lo / length2),
                                      (axis[0] * a_hi / length2, axis[1] * a_hi / length2)], state="frontier")
            shapes.path("B on axis", [(axis[0] * b_lo / length2, axis[1] * b_lo / length2),
                                      (axis[0] * b_hi / length2, axis[1] * b_hi / length2)], state="tree")
            # B can leave by moving along the axis either way; the shorter way is the overlap.
            forward, backward = a_hi - b_lo, b_hi - a_lo
            overlap = min(forward, backward)
            if overlap < 0.0:
                axes.set_text(row, 4, "gap")
                axes.mark(row, 4, "rejected")
                t.note(f"Axis {owner}{i + 1} shows a gap: a line along edge {owner}{i + 1} separates the shapes")
                return None
            depth = overlap / unit
            axes.set_real(row, 4, depth)
            if best is None or depth < least:
                if best_row >= 0:
                    axes.mark(best_row, 4, "idle")
                least = depth
                best_row = row
                axes.mark(row, 4, "path")
                sign = 1.0 if forward <= backward else -1.0
                best = (sign * axis[0] * overlap / length2, sign * axis[1] * overlap / length2)
    shapes.path("axis", [])
    shapes.path("A on axis", [])
    shapes.path("B on axis", [])
    return best


def support(poly: list[Point], d: Point) -> Point:
    """The vertex furthest in direction d; ties go to the earlier vertex."""
    best = poly[0]
    for p in poly[1:]:
        if dot(p, d) > dot(best, d):
            best = p
    return best


def gjk(a: list[Point], b: list[Point], diff: TracedPlane, t: Tracer) -> bool | None:
    """Whether the closed polygons meet: does A - B contain the origin? None if it gives up after MAX_STEPS."""
    def minkowski(d: Point) -> Point:
        p, q = support(a, d), support(b, (-d[0], -d[1]))
        return p[0] - q[0], p[1] - q[1]

    d = (1.0, 0.0)
    simplex = [minkowski(d)]
    diff.path("simplex", simplex, state="active")
    if simplex[0] == (0.0, 0.0):
        return True
    d = (-simplex[0][0], -simplex[0][1])
    for step in range(MAX_STEPS):
        diff.path("direction", [simplex[-1], (simplex[-1][0] + d[0] * 0.5, simplex[-1][1] + d[1] * 0.5)],
                  state="frontier")
        p = minkowski(d)
        t.set("support", point_text(p))
        if dot(p, d) < 0.0:
            diff.path("direction", [])
            t.note("The furthest point of A - B in that direction stops short of the origin: the shapes are apart")
            return False
        simplex.append(p)
        diff.path("simplex", simplex, closed=len(simplex) == 3, state="active")
        if len(simplex) == 2:
            q, p = simplex
            edge = (q[0] - p[0], q[1] - p[1])
            to_origin = (-p[0], -p[1])
            turn = cross(edge, to_origin)
            if turn == 0.0:  # the origin is on the line through the two points, and between them
                diff.path("direction", [])
                t.note("The origin lies on the segment between the two points: A - B reaches it, so the shapes meet")
                return True
            d = (-edge[1], edge[0]) if turn > 0.0 else (edge[1], -edge[0])
        else:
            c, q, p = simplex
            to_origin = (-p[0], -p[1])
            ab = (q[0] - p[0], q[1] - p[1])
            ac = (c[0] - p[0], c[1] - p[1])
            ab_out = (-ab[1], ab[0]) if cross(ab, ac) < 0.0 else (ab[1], -ab[0])  # normal of ab, away from c
            ac_out = (-ac[1], ac[0]) if cross(ac, ab) < 0.0 else (ac[1], -ac[0])  # normal of ac, away from q
            if dot(ab_out, to_origin) > 0.0:
                simplex = [q, p]
                d = ab_out
            elif dot(ac_out, to_origin) > 0.0:
                simplex = [c, p]
                d = ac_out
            else:
                diff.path("direction", [])
                t.note("The triangle holds the origin: A - B contains it, so the shapes meet")
                return True
            diff.path("simplex", simplex, state="active")
    return None


def point_text(p: Point) -> str:
    return "(" + whole(p[0]) + ", " + whole(p[1]) + ")"


def whole(x: float) -> str:
    return str(int(x)) if x >= 0.0 else "-" + str(int(-x))


def hull(points: list[Point]) -> list[Point]:
    """The convex hull, counterclockwise (Andrew's monotone chain)."""
    pts = sorted(set(points))
    if len(pts) < 3:
        return pts
    lower: list[Point] = []
    for p in pts:
        while len(lower) >= 2 and cross((lower[-1][0] - lower[-2][0], lower[-1][1] - lower[-2][1]),
                                        (p[0] - lower[-2][0], p[1] - lower[-2][1])) <= 0.0:
            lower.pop()
        lower.append(p)
    upper: list[Point] = []
    for p in reversed(pts):
        while len(upper) >= 2 and cross((upper[-1][0] - upper[-2][0], upper[-1][1] - upper[-2][1]),
                                        (p[0] - upper[-2][0], p[1] - upper[-2][1])) <= 0.0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def bounds(points: list[Point]) -> tuple[float, float]:
    """A square view around the points and the origin, with a margin."""
    lo = hi = 0.0
    for x, y in points:
        lo = min(lo, x, y)
        hi = max(hi, x, y)
    return lo - 2.0, hi + 2.0


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "A")
    t.legend("tree", "B")
    t.legend("active", "Simplex")
    t.legend("path", "Push-out")
    a = [(float(p[0]), float(p[1])) for p in input["a"]]
    b = [(float(p[0]), float(p[1])) for p in input["b"]]
    lo, hi = bounds(a + b)
    shapes = t.plane("shapes", {"x_min": lo, "x_max": hi, "y_min": lo, "y_max": hi})
    shapes.path("A", a, state="frontier", fill=True)
    shapes.path("B", b, state="tree", fill=True)

    # Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
    ax0, ay0, ax1, ay1 = box(a)
    bx0, by0, bx1, by1 = box(b)
    shapes.path("box A", [(ax0, ay0), (ax1, ay0), (ax1, ay1), (ax0, ay1)], closed=True, state="frontier")
    shapes.path("box B", [(bx0, by0), (bx1, by0), (bx1, by1), (bx0, by1)], closed=True, state="tree")
    if ax1 < bx0 or bx1 < ax0 or ay1 < by0 or by1 < ay0:
        t.note("The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed")
        return
    t.note("The bounding boxes overlap, so look closer")

    axes = t.table("axes", [], ["A from", "A to", "B from", "B to", "overlap"])
    push = sat(a, b, shapes, axes, hi - lo, t)
    if push is not None:
        length2 = dot(push, push)
        if length2 == 0.0:
            t.note("Every axis overlaps, the least by nothing: the shapes touch")
        else:
            moved = [(p[0] + push[0], p[1] + push[1]) for p in b]
            shapes.path("push-out", [(0.0, 0.0), push], state="path")
            shapes.path("B pushed out", moved, closed=True, state="path")
            t.note(f"Every axis overlaps: they collide. Pushing B by ({decimal(push[0])}, {decimal(push[1])}), "
                   f"{decimal(square_root(length2))} long, separates them")

    differences = hull([(p[0] - q[0], p[1] - q[1]) for p in a for q in b])
    lo, hi = bounds(differences)
    diff = t.plane("A - B", {"x_min": lo, "x_max": hi, "y_min": lo, "y_max": hi})
    diff.path("A - B", differences, state="visited", fill=True)
    origin = diff.add(0.0, 0.0, "origin", "diamond")
    diff.mark(origin, "target")
    t.note("GJK: does A - B contain the origin?")
    met = gjk(a, b, diff, t)
    t.set("GJK", "meet" if met else ("apart" if met is False else "no answer"))
