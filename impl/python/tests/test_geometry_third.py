"""Quickhull, monotone chain, rotating calipers, shoelace, ear clipping and Welzl, against brute force."""

import io
import json
from fractions import Fraction
from itertools import combinations

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.geometry_third import (
    any_polygon, circle_points, convex_polygon, hull_corners, hull_points, is_simple, simple_polygons, star_polygon,
)
from topics.geometry import (
    ear_clipping, minimum_enclosing_circle, monotone_chain, quickhull, rotating_calipers, shoelace_area,
)

PLANE = {"x_min": 0, "x_max": 40, "y_min": 0, "y_max": 40}

Point = tuple[int, int]
grid_point = st.tuples(st.integers(0, 12), st.integers(0, 12))
distinct_points = st.lists(grid_point, min_size=1, max_size=16, unique=True)


def cross(o: Point, a: Point, b: Point) -> int:
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def dot(o: Point, a: Point, b: Point) -> int:
    return (a[0] - o[0]) * (b[0] - o[0]) + (a[1] - o[1]) * (b[1] - o[1])


def traced(run, input: dict) -> list[dict]:
    out = io.StringIO()
    run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def new_plane(points: list[Point]):
    plane = Tracer.none().plane("plane", PLANE)
    numbers = [plane.add(x, y) for x, y in points]
    return plane, numbers


# -- convex hulls ----------------------------------------------------------------------


def reference_corners(points: list[Point]) -> set[Point]:
    """Corners by definition: p is one if some q makes p -> q an edge with every other point on its left.

    A point on the line through p and q is allowed only between them. Cubic time, no sorting, no recursion.
    """
    if len(points) == 1:
        return set(points)
    corners = set()
    for p in points:
        for q in points:
            if q == p:
                continue
            others = [r for r in points if r != p and r != q]
            if all(cross(p, q, r) > 0 or (cross(p, q, r) == 0 and dot(r, p, q) < 0) for r in others):
                corners.add(p)
    return corners


def check_hull(points: list[Point], hull: list[Point], first: Point) -> None:
    assert hull[0] == first
    assert len(set(hull)) == len(hull)
    assert set(hull) == reference_corners(points)
    if len(hull) >= 3:
        for k in range(len(hull)):
            assert cross(hull[k], hull[(k + 1) % len(hull)], hull[(k + 2) % len(hull)]) > 0


def run_hull(algorithm, points: list[Point]) -> list[Point]:
    plane, numbers = new_plane(points)
    return [points[p] for p in algorithm(plane, Tracer.none(), numbers)]


@given(points=distinct_points)
def test_quickhull_finds_exactly_the_corners(points):
    check_hull(points, run_hull(quickhull.quickhull, points), min(points))


@given(points=distinct_points)
def test_monotone_chain_finds_exactly_the_corners(points):
    check_hull(points, run_hull(monotone_chain.monotone_chain, points), min(points))


@given(seed=st.integers(0, 2**32))
def test_quickhull_discards_each_point_once_and_never_a_corner(seed):
    input = hull_points(Prng(seed))
    events = traced(quickhull.run, input)
    rejected = [p for e in events if e["op"] == "plane.mark" and e["state"] == "rejected" for p in e["points"]]
    corners = [p for e in events if e["op"] == "plane.mark" and e["state"] == "done" for p in e["points"]]
    assert len(set(rejected)) == len(rejected)
    assert len(set(corners)) == len(corners)
    # Every point is either a corner or discarded, and the counter agrees.
    assert sorted(rejected + corners) == list(range(len(input["points"])))
    discarded = [e["value"] for e in events if e["op"] == "var" and e["name"] == "discarded"]
    assert (discarded[-1] if discarded else 0) == len(rejected)
    calls = sum(1 for e in events if e["op"] == "call")
    assert calls == sum(1 for e in events if e["op"] == "return")
    assert calls == max(len(corners) - 2, 0)  # one search for every corner after the first two


@given(seed=st.integers(0, 2**32))
def test_monotone_chain_ends_with_every_non_corner_ruled_out(seed):
    input = hull_points(Prng(seed))
    events = traced(monotone_chain.run, input)
    state: dict[int, str] = {}
    for e in events:
        if e["op"] == "plane.mark":
            for p in e["points"]:
                state[p] = e["state"]
    points = [tuple(p) for p in input["points"]]
    corners = reference_corners(points)
    for i, p in enumerate(points):
        if len(points) > 1:
            assert state[i] == ("done" if p in corners else "rejected")


def test_hulls_of_awkward_shapes():
    border = [(0, 0), (2, 0), (4, 0), (4, 2), (4, 4), (2, 4), (0, 4), (0, 2)]
    square_with_runs = [*border, (2, 2), (1, 1), (3, 3)]
    expected = [(0, 0), (4, 0), (4, 4), (0, 4)]
    assert run_hull(quickhull.quickhull, square_with_runs) == expected
    assert run_hull(monotone_chain.monotone_chain, square_with_runs) == expected
    line = [(3, 3), (1, 1), (0, 0), (2, 2)]
    assert run_hull(quickhull.quickhull, line) == [(0, 0), (3, 3)]
    assert run_hull(monotone_chain.monotone_chain, line) == [(0, 0), (3, 3)]
    column = [(2, 5), (2, 1), (2, 3)]
    assert run_hull(quickhull.quickhull, column) == [(2, 1), (2, 5)]
    assert run_hull(monotone_chain.monotone_chain, column) == [(2, 1), (2, 5)]
    # Three points tie for farthest from the first line: only the outer two are corners.
    tie = [(0, 0), (8, 0), (2, -4), (4, -4), (6, -4)]
    assert run_hull(quickhull.quickhull, tie) == [(0, 0), (2, -4), (6, -4), (8, 0)]


# -- rotating calipers -------------------------------------------------------------------


def run_diameter(corners: list[Point]) -> tuple[int, int]:
    plane, _ = new_plane(corners)
    return rotating_calipers.Calipers(plane, Tracer.none()).diameter(len(corners))


def distance2(a: Point, b: Point) -> int:
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2


@settings(max_examples=300)
@given(points=st.lists(grid_point, min_size=1, max_size=20, unique=True), turn=st.integers(0, 40))
def test_calipers_find_the_farthest_pair(points, turn):
    corners = hull_corners(points)
    start = turn % len(corners)
    corners = corners[start:] + corners[:start]
    a, b = run_diameter(corners)
    best = max((distance2(p, q) for p, q in combinations(corners, 2)), default=None)
    if best is None:
        assert (a, b) == (-1, -1)
    else:
        assert a != b
        assert distance2(corners[a], corners[b]) == best


@given(seed=st.integers(0, 2**32))
def test_calipers_measure_two_pairs_per_edge(seed):
    input = convex_polygon(Prng(seed))
    events = traced(rotating_calipers.run, input)
    n = len(input["polygon"])
    pairs = sum(1 for e in events if e["op"] == "plane.pair")
    assert pairs == (2 * n if n >= 3 else n - 1)


def test_calipers_on_a_rectangle_with_parallel_sides():
    rectangle = [(0, 0), (10, 0), (10, 1), (0, 1)]
    a, b = run_diameter(rectangle)
    assert distance2(rectangle[a], rectangle[b]) == 101


# -- shoelace ----------------------------------------------------------------------------


def trapezoids(polygon: list[Point]) -> int:
    """Twice the signed area, a different way: the trapezoids between each edge and the x axis."""
    total = 0
    for (x1, y1), (x2, y2) in zip(polygon, polygon[1:] + polygon[:1]):
        total -= (x2 - x1) * (y1 + y2)
    return total


def run_shoelace(polygon: list[Point]) -> int:
    t = Tracer.none()
    plane, _ = new_plane(polygon)
    table = t.table("terms", [str(i) for i in range(len(polygon))], ["x", "y", "a", "b", "term", "sum"])
    return shoelace_area.shoelace(plane, t, table, [x for x, _ in polygon], [y for _, y in polygon])


@given(polygon=st.lists(grid_point, min_size=3, max_size=12))
def test_shoelace_matches_the_trapezoid_formula(polygon):
    assert run_shoelace(polygon) == trapezoids(polygon)
    assert run_shoelace(polygon[::-1]) == -trapezoids(polygon)
    assert run_shoelace(polygon[1:] + polygon[:1]) == trapezoids(polygon)


def test_shoelace_on_known_shapes():
    assert run_shoelace([(0, 0), (4, 0), (4, 3), (0, 3)]) == 24  # a 4 by 3 rectangle, counter-clockwise
    assert run_shoelace([(0, 0), (0, 3), (4, 3), (4, 0)]) == -24
    assert run_shoelace([(0, 0), (4, 4), (4, 0), (0, 4)]) == 0  # a bow tie: the lobes cancel


@given(seed=st.integers(0, 2**32))
def test_shoelace_trace_reports_half_the_sum(seed):
    input = any_polygon(Prng(seed))
    events = traced(shoelace_area.run, input)
    total = trapezoids([tuple(p) for p in input["polygon"]])
    area = [e["value"] for e in events if e["op"] == "var" and e["name"] == "area"]
    assert area == [abs(total) / 2]


# -- ear clipping ------------------------------------------------------------------------


def inside_polygon(polygon: list[Point], x: Fraction, y: Fraction) -> bool:
    """Ray casting with exact fractions, for a point known not to be on the boundary."""
    odd = False
    for (ax, ay), (bx, by) in zip(polygon, polygon[1:] + polygon[:1]):
        if (ay > y) != (by > y):
            if ax + (y - ay) * Fraction(bx - ax, by - ay) > x:
                odd = not odd
    return odd


def run_ears(polygon: list[Point]) -> list[tuple[int, int, int]]:
    plane, _ = new_plane(polygon)
    return ear_clipping.ear_clipping(plane, Tracer.none(), len(polygon))


def check_triangulation(polygon: list[Point]) -> None:
    triangles = run_ears(polygon)
    n = len(polygon)
    assert len(triangles) == n - 2
    area = abs(trapezoids(polygon))
    total = 0
    for a, b, c in triangles:
        assert len({a, b, c}) == 3
        twice = cross(polygon[a], polygon[b], polygon[c])
        assert twice > 0  # counter-clockwise and not flat
        total += twice
        # The middle of every triangle is inside the polygon...
        mx = Fraction(polygon[a][0] + polygon[b][0] + polygon[c][0], 3)
        my = Fraction(polygon[a][1] + polygon[b][1] + polygon[c][1], 3)
        assert inside_polygon(polygon, mx, my)
    # ...and together they cover exactly its area, so they cannot overlap.
    assert total == area


simple = st.builds(lambda seed: simple_polygons(Prng(seed))["polygon"], st.integers(0, 2**32))


@settings(max_examples=300)
@given(polygon=simple)
def test_ear_clipping_covers_the_polygon_with_n_minus_2_triangles(polygon):
    check_triangulation([tuple(p) for p in polygon])


@given(seed=st.integers(0, 2**32), count=st.integers(3, 14))
def test_ear_clipping_on_star_shapes(seed, count):
    polygon = star_polygon(Prng(seed), count, 12)
    assume(is_simple(polygon))
    check_triangulation(polygon)


def test_ear_clipping_on_awkward_shapes():
    comb = [(0, 0), (10, 0), (10, 6), (8, 6), (8, 2), (6, 2), (6, 6), (4, 6), (4, 2), (2, 2), (2, 6), (0, 6)]
    check_triangulation(comb)
    check_triangulation(comb[::-1])
    straight = [(0, 0), (2, 0), (4, 0), (4, 4), (2, 4), (0, 4)]  # two straight corners
    check_triangulation(straight)
    hook = [(0, 0), (8, 0), (8, 8), (2, 8), (2, 4), (5, 4), (5, 6), (6, 6), (6, 2), (0, 2)]
    assert is_simple(hook)
    check_triangulation(hook)


def test_the_simplicity_check():
    assert is_simple([(0, 0), (4, 0), (0, 4)])
    assert not is_simple([(0, 0), (4, 4), (4, 0), (0, 4)])  # a bow tie
    assert not is_simple([(0, 0), (2, 0), (4, 0)])  # flat
    assert not is_simple([(0, 0), (4, 0), (4, 4), (2, 0)])  # a corner on another edge


# -- minimum enclosing circle ------------------------------------------------------------


def circle_through(boundary: list[Point]) -> tuple[Fraction, Fraction, Fraction] | None:
    """Centre and squared radius of the smallest circle with all these points on it, exactly."""
    if len(boundary) == 1:
        (x, y), = boundary
        return Fraction(x), Fraction(y), Fraction(0)
    if len(boundary) == 2:
        (ax, ay), (bx, by) = boundary
        cx, cy = Fraction(ax + bx, 2), Fraction(ay + by, 2)
        return cx, cy, (ax - cx) ** 2 + (ay - cy) ** 2
    (ax, ay), (bx, by), (cx, cy) = boundary
    d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
    if d == 0:
        return None
    ux = Fraction((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by), d)
    uy = Fraction((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax), d)
    return ux, uy, (ax - ux) ** 2 + (ay - uy) ** 2


def smallest_radius2(points: list[Point]) -> Fraction:
    """Try every circle through one, two or three of the points; keep the smallest that holds them all."""
    best = None
    for size in (1, 2, 3):
        for boundary in combinations(points, size):
            circle = circle_through(list(boundary))
            if circle is None:
                continue
            cx, cy, r2 = circle
            if all((x - cx) ** 2 + (y - cy) ** 2 <= r2 for x, y in points) and (best is None or r2 < best):
                best = r2
    return best


def run_welzl(points: list[Point]) -> list[int]:
    plane, _ = new_plane(points)
    search = minimum_enclosing_circle.Welzl(plane, Tracer.none(), [x for x, _ in points], [y for _, y in points])
    return search.solve(len(points))


@settings(max_examples=200)
@given(points=st.lists(grid_point, min_size=1, max_size=10, unique=True))
def test_welzl_finds_the_smallest_circle(points):
    boundary = [points[p] for p in run_welzl(points)]
    cx, cy, r2 = circle_through(boundary)
    assert all((x - cx) ** 2 + (y - cy) ** 2 <= r2 for x, y in points)
    assert r2 == smallest_radius2(points)


@given(seed=st.integers(0, 2**32))
def test_welzl_trace_ends_with_the_circle_and_its_boundary(seed):
    input = circle_points(Prng(seed))
    events = traced(minimum_enclosing_circle.run, input)
    marks = [e for e in events if e["op"] == "plane.mark" and e["state"] == "path"]
    assert len(marks) == 1 and 1 <= len(marks[0]["points"]) <= 3
    radius2 = [e["value"] for e in events if e["op"] == "var" and e["name"] == "radius²"]
    order = list(range(len(input["points"])))
    Prng(input["seed"]).shuffle(order)
    shuffled = [tuple(input["points"][i]) for i in order]
    expected = smallest_radius2(shuffled) if len(shuffled) <= 8 else None
    if expected is not None:
        assert abs(radius2[-1] - float(expected)) < 1e-9
