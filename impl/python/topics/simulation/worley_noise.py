"""Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.

Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
exact-everywhere `fmath`, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
"""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer, fmath


def distance(metric: str, dx: float, dy: float) -> float:
    """How far apart two points are that differ by (dx, dy)."""
    if metric == "manhattan":
        return abs(dx) + abs(dy)
    squared = dx * dx + dy * dy
    if squared == 0.0:
        return 0.0
    return fmath.exp(0.5 * fmath.log(squared))  # the square root, the same in every language


def two_nearest(features: list[tuple[float, float]], metric: str, x: float, y: float) -> tuple[int, int, float, float]:
    """The nearest and second-nearest features to (x, y) and their distances F1 and F2. Ties go to the feature
    listed first. With a single feature there is no second: it is -1 and F2 is F1."""
    first, second = -1, -1
    f1 = f2 = 0.0
    for k, (fx, fy) in enumerate(features):
        d = distance(metric, x - fx, y - fy)
        if first < 0 or d < f1:
            second, f2 = first, f1
            first, f1 = k, d
        elif second < 0 or d < f2:
            second, f2 = k, d
    if second < 0:
        f2 = f1
    return first, second, f1, f2


def noise(features: list[tuple[float, float]], metric: str, pattern: str, x: float, y: float) -> float:
    """F1 or F2 - F1 at (x, y)."""
    _, _, f1, f2 = two_nearest(features, metric, x, y)
    return f1 if pattern == "F1" else f2 - f1


def worley(plane: TracedPlane, table: TracedGrid, features: list[tuple[float, float]], metric: str, pattern: str,
           size: int) -> None:
    """Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining
    it to the features it measures from, then colour the whole plane with the noise."""
    probe = plane.add(0.5, 0.5, "sample", "diamond")
    for r in range(size):
        y = size - r - 0.5  # the table's top row is the top of the plane
        for c in range(size):
            x = c + 0.5
            plane.move(probe, x, y)
            first, second, f1, f2 = two_nearest(features, metric, x, y)
            plane.pair(probe, first)
            if pattern == "F1":
                table.set_real(r, c, f1)
            else:
                if second >= 0:
                    plane.pair(probe, second)
                table.set_real(r, c, f2 - f1)
    plane.remove(probe)
    plane.set_field(4 * size + 1, 4 * size + 1, lambda x, y: noise(features, metric, pattern, x, y))


def run(input: dict, t: Tracer) -> None:
    size = input["size"]
    prng = Prng(input["seed"])
    plane = t.plane("noise", {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size})
    features = []
    for k in range(input["features"]):
        x = size * prng.next_double()
        y = size * prng.next_double()
        features.append((x, y))
        plane.add(x, y, f"f{k}")
    table = t.table("samples", [f"{size - 1 - r}.5" for r in range(size)], [f"{c}.5" for c in range(size)])
    t.set("pattern", input["pattern"])
    t.set("metric", input["metric"])
    worley(plane, table, features, input["metric"], input["pattern"], size)
