from functools import cmp_to_key

from algoviz import Prng

from . import generator
from .geometry import distinct_points, square

Point = tuple[int, int]


def cross(o: Point, a: Point, b: Point) -> int:
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def hull_corners(points: list[Point]) -> list[Point]:
    """The corners of the convex hull, counter-clockwise, with no three on one line."""
    order = sorted(set(points))
    if len(order) <= 2:
        return order
    lower: list[Point] = []
    for p in order:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    upper: list[Point] = []
    for p in reversed(order):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def segments_meet(a: Point, b: Point, c: Point, d: Point) -> bool:
    """Do the closed segments ab and cd share a point?"""
    d1 = cross(c, d, a)
    d2 = cross(c, d, b)
    d3 = cross(a, b, c)
    d4 = cross(a, b, d)
    if ((d1 > 0 and d2 < 0) or (d1 < 0 and d2 > 0)) and ((d3 > 0 and d4 < 0) or (d3 < 0 and d4 > 0)):
        return True

    def on(p: Point, q: Point, r: Point) -> bool:
        return cross(p, q, r) == 0 and min(p[0], q[0]) <= r[0] <= max(p[0], q[0]) and min(p[1], q[1]) <= r[1] <= max(p[1], q[1])

    return on(c, d, a) or on(c, d, b) or on(a, b, c) or on(a, b, d)


def is_simple(polygon: list[Point]) -> bool:
    """No two edges meet, except neighbours at their shared corner, and no edge folds back on the last."""
    n = len(polygon)
    if n < 3 or len(set(polygon)) != n:
        return False
    for i in range(n):
        a, b = polygon[i], polygon[(i + 1) % n]
        for j in range(i + 1, n):
            c, d = polygon[j], polygon[(j + 1) % n]
            if j == i + 1 or (i == 0 and j == n - 1):
                # Neighbours share one corner; they must not overlap along a line.
                shared, p, q = (b, a, d) if j == i + 1 else (a, b, c)
                if cross(shared, p, q) == 0 and (p[0] - shared[0]) * (q[0] - shared[0]) + (p[1] - shared[1]) * (q[1] - shared[1]) > 0:
                    return False
            elif segments_meet(a, b, c, d):
                return False
    return True


def star_polygon(prng: Prng, count: int, size: int) -> list[Point]:
    """Up to `count` points joined in order of direction around a centre: often simple, not always."""
    points = [(p[0], p[1]) for p in distinct_points(prng, count, size)]
    # The centre sits half a unit off the grid, so no point is on it. Work in doubled coordinates.
    cx = 2 * prng.next_int(size) + 1
    cy = 2 * prng.next_int(size) + 1

    def half(p: Point) -> int:
        dx, dy = 2 * p[0] - cx, 2 * p[1] - cy
        return 0 if dy > 0 or (dy == 0 and dx > 0) else 1

    def by_direction(p: Point, q: Point) -> int:
        if half(p) != half(q):
            return half(p) - half(q)
        turn = (2 * p[0] - cx) * (2 * q[1] - cy) - (2 * p[1] - cy) * (2 * q[0] - cx)
        return -1 if turn > 0 else 1 if turn < 0 else 0

    return sorted(points, key=cmp_to_key(by_direction))


def simple_polygon(prng: Prng, size: int) -> list[list[int]]:
    """A simple polygon of 3 to 12 corners, either way round, starting at any corner."""
    while True:
        polygon = star_polygon(prng, 3 + prng.next_int(10), size)
        if is_simple(polygon):
            break
    if prng.next_int(2) == 0:
        polygon.reverse()
    start = prng.next_int(len(polygon))
    polygon = polygon[start:] + polygon[:start]
    return [[x, y] for x, y in polygon]


@generator("geometry/quickhull", "geometry/monotone-chain")
def hull_points(prng: Prng) -> dict:
    """1 to 16 distinct points on a small grid, where collinear triples and ties in x are common."""
    size = [3, 6, 12, 20][prng.next_int(4)]
    count = 1 + prng.next_int(min(16, (size + 1) * (size + 1)))
    return {"plane": square(size), "points": distinct_points(prng, count, size)}


@generator("geometry/rotating-calipers")
def convex_polygon(prng: Prng) -> dict:
    """The corners of the hull of up to 20 random points: a convex polygon, starting at any corner."""
    size = [4, 10, 20][prng.next_int(3)]
    points = [(p[0], p[1]) for p in distinct_points(prng, 1 + prng.next_int(20), size)]
    corners = hull_corners(points)
    start = prng.next_int(len(corners))
    corners = corners[start:] + corners[:start]
    return {"plane": square(size), "polygon": [[x, y] for x, y in corners]}


@generator("geometry/shoelace-area")
def any_polygon(prng: Prng) -> dict:
    """3 to 10 corners: simple half the time, otherwise in any order, crossing itself."""
    size = [4, 10, 20][prng.next_int(3)]
    if prng.next_int(2) == 0:
        polygon = simple_polygon(prng, size)
    else:
        polygon = [[prng.next_int(size + 1), prng.next_int(size + 1)] for _ in range(3 + prng.next_int(8))]
    return {"plane": square(size), "polygon": polygon}


@generator("geometry/ear-clipping")
def simple_polygons(prng: Prng) -> dict:
    """A simple polygon, either way round; straight corners and long thin ears turn up."""
    size = [4, 10, 20][prng.next_int(3)]
    return {"plane": square(size), "polygon": simple_polygon(prng, size)}


@generator("geometry/minimum-enclosing-circle")
def circle_points(prng: Prng) -> dict:
    """1 to 16 distinct points and a seed for the shuffle."""
    size = [3, 8, 20][prng.next_int(3)]
    count = 1 + prng.next_int(min(16, (size + 1) * (size + 1)))
    return {"plane": square(size), "points": distinct_points(prng, count, size), "seed": prng.next_int(1000000)}
