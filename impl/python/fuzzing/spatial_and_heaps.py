"""Generators for the k-d tree, quadtree, binomial and Fibonacci heaps, sweep-line intersections and Delaunay."""

from fractions import Fraction
from itertools import combinations

from algoviz import Prng

from . import generator


@generator("trees/kd-tree")
def kd_points_and_query(prng: Prng) -> dict:
    """1 to 16 points on a small or a larger grid, so equal coordinates are common, then a nearest or range query."""
    size = [6, 12, 40][prng.next_int(3)]
    points = [[prng.next_int(size + 1), prng.next_int(size + 1)] for _ in range(1 + prng.next_int(16))]
    input: dict = {"plane": {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}, "points": points}
    kind = prng.next_int(3)
    if kind == 1:
        input["nearest"] = [prng.next_int(size + 1), prng.next_int(size + 1)]
    elif kind == 2:
        x1 = prng.next_int(size + 1)
        x2 = prng.next_int(size + 1)
        y1 = prng.next_int(size + 1)
        y2 = prng.next_int(size + 1)
        input["range"] = [min(x1, x2), min(y1, y2), max(x1, x2), max(y1, y2)]
    return input


@generator("trees/quadtree")
def quadtree_points(prng: Prng) -> dict:
    """Up to 16 distinct points in a square of side 8, 16 or 64, capacity 1 to 3, sometimes a range query."""
    size = [8, 16, 64][prng.next_int(3)]
    count = prng.next_int(17)
    points: list[list[int]] = []
    while len(points) < count:
        point = [prng.next_int(size), prng.next_int(size)]
        if point not in points:
            points.append(point)
    input: dict = {"size": size, "capacity": 1 + prng.next_int(3), "points": points}
    if prng.next_int(2) == 0:
        x1 = prng.next_int(size)
        x2 = prng.next_int(size)
        y1 = prng.next_int(size)
        y2 = prng.next_int(size)
        input["range"] = [min(x1, x2), min(y1, y2), max(x1, x2), max(y1, y2)]
    return input


def distinct_keys(prng: Prng, low: int, high: int) -> list[int]:
    """The keys low..high in a random order."""
    keys = list(range(low, high + 1))
    prng.shuffle(keys)
    return keys


@generator("trees/binomial-heap")
def binomial_operations(prng: Prng) -> dict:
    """Two heaps of 0 to 9 distinct keys, then inserts and extractions with at most one union among them."""
    keys = distinct_keys(prng, 1, 99)
    first = [keys.pop() for _ in range(prng.next_int(10))]
    input: dict = {"first": first}
    if prng.next_int(2) == 0:
        input["second"] = [keys.pop() for _ in range(prng.next_int(10))]
    operations: list[list] = []
    union_at = prng.next_int(6) if "second" in input else -1
    for k in range(prng.next_int(8)):
        if k == union_at:
            operations.append(["union"])
        elif prng.next_int(2) == 0:
            operations.append(["insert", keys.pop()])
        else:
            operations.append(["extract_min"])
    input["operations"] = operations
    return input


@generator("trees/fibonacci-heap")
def fibonacci_operations(prng: Prng) -> dict:
    """Inserts of distinct keys, extractions, and decreases to a smaller key that is not in use."""
    unused = distinct_keys(prng, 10, 99)
    present: list[int] = []
    operations: list[list] = []
    for _ in range(prng.next_int(30)):
        choice = prng.next_int(6)
        if choice <= 2 or not present:
            key = unused.pop()
            present.append(key)
            operations.append(["insert", key])
        elif choice == 3:
            present.remove(min(present))
            operations.append(["extract_min"])
        else:
            key = present[prng.next_int(len(present))]
            smaller = 1 + prng.next_int(key - 1) if key > 1 else 0
            if smaller >= 1 and smaller not in present:
                if smaller in unused:
                    unused.remove(smaller)  # never inserted again, so keys stay distinct
                present.remove(key)
                present.append(smaller)
                operations.append(["decrease", key, smaller])
    return {"operations": operations}


# -- sweep-line intersections ------------------------------------------------------------


def orient(a: tuple[int, int], b: tuple[int, int], c: tuple[int, int]) -> int:
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def crossing_x(s: list[int], u: list[int]) -> Fraction | None:
    """Where two segments cross properly, or None."""
    a, b, c, d = (s[0], s[1]), (s[2], s[3]), (u[0], u[1]), (u[2], u[3])
    if (orient(a, b, c) > 0) == (orient(a, b, d) > 0) or (orient(c, d, a) > 0) == (orient(c, d, b) > 0):
        return None
    den = (b[0] - a[0]) * (d[1] - c[1]) - (b[1] - a[1]) * (d[0] - c[0])
    t = Fraction((c[0] - a[0]) * (d[1] - c[1]) - (c[1] - a[1]) * (d[0] - c[0]), den)
    return a[0] + t * (b[0] - a[0])


def segments_in_general_position(segments: list[list[int]]) -> bool:
    """No vertical segment, every event at its own x, no endpoint on the line of another segment."""
    xs = [Fraction(v) for s in segments for v in (s[0], s[2])]
    for s, u in combinations(segments, 2):
        for end in ((u[0], u[1]), (u[2], u[3])):
            if orient((s[0], s[1]), (s[2], s[3]), end) == 0:
                return False
        for end in ((s[0], s[1]), (s[2], s[3])):
            if orient((u[0], u[1]), (u[2], u[3]), end) == 0:
                return False
        x = crossing_x(s, u)
        if x is not None:
            xs.append(x)
    return len(set(xs)) == len(xs)


@generator("geometry/sweep-line-intersections")
def segments(prng: Prng) -> dict:
    """1 to 9 segments with whole-number ends in 0..40, in general position.

    Each new segment is redrawn until the set stays in general position. One time in four
    the segments are short and nearly flat, so few of them cross.
    """
    count = 1 + prng.next_int(9)
    flat = prng.next_int(4) == 0
    chosen: list[list[int]] = []
    attempts = 0
    while len(chosen) < count and attempts < 500:
        attempts += 1
        x1 = prng.next_int(41)
        y1 = prng.next_int(41)
        if flat:
            x2 = min(40, x1 + 3 + prng.next_int(10))
            y2 = max(0, min(40, y1 - 2 + prng.next_int(5)))
        else:
            x2 = prng.next_int(41)
            y2 = prng.next_int(41)
        if x1 == x2:
            continue
        segment = [x1, y1, x2, y2] if x1 < x2 else [x2, y2, x1, y1]
        if segments_in_general_position(chosen + [segment]):
            chosen.append(segment)
    return {"plane": {"x_min": 0, "x_max": 40, "y_min": 0, "y_max": 40}, "segments": chosen}


# -- Delaunay ----------------------------------------------------------------------------

SUPER = [(-9973, -10007), (10039, -9967), (31, 10009)]


def in_circle(a: tuple[int, int], b: tuple[int, int], c: tuple[int, int], d: tuple[int, int]) -> int:
    """Positive when d is inside the circle through a, b, c (counter-clockwise)."""
    rows = [(p[0] - d[0], p[1] - d[1]) for p in (a, b, c)]
    (ax, ay), (bx, by), (cx, cy) = rows
    a2, b2, c2 = ax * ax + ay * ay, bx * bx + by * by, cx * cx + cy * cy
    return ax * (by * c2 - cy * b2) - ay * (bx * c2 - cx * b2) + a2 * (bx * cy - cx * by)


def ccw(a, b, c):
    return (a, b, c) if orient(a, b, c) > 0 else (a, c, b)


def delaunay_triangles(points: list[tuple[int, int]]) -> list[tuple]:
    """Every triangle whose circle has no other point inside: the Delaunay triangulation in general position."""
    found = []
    for a, b, c in combinations(points, 3):
        if orient(a, b, c) == 0:
            continue
        a, b, c = ccw(a, b, c)
        if all(in_circle(a, b, c, d) < 0 for d in points if d not in (a, b, c)):
            found.append((a, b, c))
    return found


def points_in_general_position(points: list[tuple[int, int]]) -> bool:
    """No three on a line and no four on a circle, the super-triangle's corners included, and
    no corner of the super-triangle inside the circle of a Delaunay triangle of the points
    (so that dropping the super-triangle leaves exactly the Delaunay triangulation)."""
    every = list(points) + SUPER
    for a, b, c in combinations(every, 3):
        if orient(a, b, c) == 0:
            return False
    for a, b, c in combinations(every, 3):
        a, b, c = ccw(a, b, c)
        for d in every:
            if d not in (a, b, c) and in_circle(a, b, c, d) == 0:
                return False
    for triangle in delaunay_triangles(points):
        if any(in_circle(*triangle, corner) > 0 for corner in SUPER):
            return False
    return True


@generator("geometry/voronoi-and-delaunay")
def delaunay_points(prng: Prng) -> dict:
    """3 to 10 points with whole-number coordinates in 0..60 in general position.

    Each new point is redrawn until the set stays in general position; if the last check
    (about the super-triangle) fails, the newest point is dropped and drawn again.
    """
    count = 3 + prng.next_int(8)
    points: list[tuple[int, int]] = []
    attempts = 0
    while len(points) < count and attempts < 500:
        attempts += 1
        point = (prng.next_int(61), prng.next_int(61))
        if point not in points and points_in_general_position(points + [point]):
            points.append(point)
    return {"plane": {"x_min": -5, "x_max": 65, "y_min": -5, "y_max": 65}, "points": [list(p) for p in points]}
