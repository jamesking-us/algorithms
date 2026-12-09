"""Geometry topics checked against brute force written a different way."""

import io
import json
from itertools import combinations

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.geometry import point_cloud, polygon_and_queries, segment_pairs
from topics.geometry import graham_scan, jarvis_march, point_in_polygon, segment_intersection_test

PLANE = {"x_min": 0, "x_max": 40, "y_min": 0, "y_max": 40}

Point = tuple[int, int]
grid_point = st.tuples(st.integers(0, 12), st.integers(0, 12))
distinct_points = st.lists(grid_point, min_size=1, max_size=14, unique=True)


def cross(o: Point, a: Point, b: Point) -> int:
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def dot(o: Point, a: Point, b: Point) -> int:
    return (a[0] - o[0]) * (b[0] - o[0]) + (a[1] - o[1]) * (b[1] - o[1])


def traced(run, input: dict) -> list[dict]:
    out = io.StringIO()
    run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- convex hulls ----------------------------------------------------------------------


def reference_corners(points: list[Point]) -> set[Point]:
    """Corners by definition: p is one if some q makes p -> q an edge with every other point on its left.

    A point on the line through p and q is allowed only between them. Cubic time, no sorting, no stack.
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
    # Counter-clockwise, and every corner is a real corner: each consecutive triple turns left.
    if len(hull) >= 3:
        for k in range(len(hull)):
            assert cross(hull[k], hull[(k + 1) % len(hull)], hull[(k + 2) % len(hull)]) > 0


def run_hull(algorithm, points: list[Point]) -> list[Point]:
    plane = Tracer.none().plane("plane", PLANE)
    numbers = [plane.add(x, y) for x, y in points]
    return [points[p] for p in algorithm(plane, Tracer.none(), numbers)]


@given(points=distinct_points)
def test_graham_scan_finds_exactly_the_corners(points):
    hull = run_hull(graham_scan.graham_scan, points)
    check_hull(points, hull, min(points, key=lambda p: (p[1], p[0])))


@given(points=distinct_points)
def test_jarvis_march_finds_exactly_the_corners(points):
    hull = run_hull(jarvis_march.jarvis_march, points)
    check_hull(points, hull, min(points))


@given(points=distinct_points)
def test_the_two_hull_algorithms_agree(points):
    graham = run_hull(graham_scan.graham_scan, points)
    jarvis = run_hull(jarvis_march.jarvis_march, points)
    start = jarvis.index(graham[0])
    assert jarvis[start:] + jarvis[:start] == graham


@given(seed=st.integers(0, 2**32))
def test_graham_scan_never_brings_back_a_popped_point(seed):
    input = point_cloud(Prng(seed))
    events = traced(graham_scan.run, input)
    rejected = [e["points"][0] for e in events if e["op"] == "plane.mark" and e["state"] == "rejected"]
    final = [e for e in events if e["op"] == "plane.path" and e["name"] == "hull"][-1]
    assert len(set(rejected)) == len(rejected)
    assert final["state"] == "done"
    assert not {tuple(input["points"][p]) for p in rejected} & {tuple(xy) for xy in final["points"]}
    corners = [e["value"] for e in events if e["op"] == "var" and e["name"] == "corners"]
    assert corners == [len(final["points"])]


@given(seed=st.integers(0, 2**32))
def test_jarvis_march_does_n_minus_2_tests_for_every_corner(seed):
    """The O(n h) bound, exactly: one pass over the other points for each corner of the hull."""
    input = point_cloud(Prng(seed))
    events = traced(jarvis_march.run, input)
    n = len(input["points"])
    corners = [e["value"] for e in events if e["op"] == "var" and e["name"] == "corners"][-1]
    tests = [e["value"] for e in events if e["op"] == "var" and e["name"] == "turn tests"]
    assert sum(1 for e in events if e["op"] == "plane.pair") == (tests[-1] if tests else 0)
    if n >= 2:
        assert tests[-1] == corners * (n - 2)


def test_hulls_of_the_catalog_shapes():
    border = [(0, 0), (2, 0), (4, 0), (4, 2), (4, 4), (2, 4), (0, 4), (0, 2)]
    square_with_runs = [*border, (2, 2), (1, 1), (3, 3)]
    expected = [(0, 0), (4, 0), (4, 4), (0, 4)]
    assert run_hull(graham_scan.graham_scan, square_with_runs) == expected
    assert run_hull(jarvis_march.jarvis_march, square_with_runs) == expected
    line = [(3, 3), (1, 1), (0, 0), (2, 2)]
    assert run_hull(graham_scan.graham_scan, line) == [(0, 0), (3, 3)]
    assert run_hull(jarvis_march.jarvis_march, line) == [(0, 0), (3, 3)]


def test_three_points_not_on_a_line_are_their_own_hull():
    for a, b, c in combinations([(0, 0), (5, 1), (2, 6), (3, 2)], 3):
        assert cross(a, b, c) != 0
        assert set(run_hull(graham_scan.graham_scan, [a, b, c])) == {a, b, c}
        assert set(run_hull(jarvis_march.jarvis_march, [c, a, b])) == {a, b, c}


# -- segment intersection ----------------------------------------------------------------


def on_segment(a: Point, b: Point, c: Point) -> bool:
    """Is c on the closed segment ab? Collinear, and not beyond either end."""
    return cross(a, b, c) == 0 and dot(c, a, b) <= 0


def reference_intersect(p: Point, q: Point, r: Point, s: Point) -> bool:
    """Solve p + t (q - p) = r + u (s - r) for t and u, and ask whether both are in 0..1.

    Parallel and zero-length segments have no unique solution and are handled by projection.
    """
    if p == q:
        return on_segment(r, s, p)
    if r == s:
        return on_segment(p, q, r)
    pq = (q[0] - p[0], q[1] - p[1])
    rs = (s[0] - r[0], s[1] - r[1])
    pr = (r[0] - p[0], r[1] - p[1])
    denominator = pq[0] * rs[1] - pq[1] * rs[0]
    if denominator != 0:
        t = pr[0] * rs[1] - pr[1] * rs[0]  # t and u times the denominator
        u = pr[0] * pq[1] - pr[1] * pq[0]
        if denominator < 0:
            denominator, t, u = -denominator, -t, -u
        return 0 <= t <= denominator and 0 <= u <= denominator
    if pr[0] * pq[1] - pr[1] * pq[0] != 0:
        return False  # parallel, on different lines
    # On one line: compare the stretch each covers along the direction of pq.
    along_r = pr[0] * pq[0] + pr[1] * pq[1]
    along_s = (s[0] - p[0]) * pq[0] + (s[1] - p[1]) * pq[1]
    length = pq[0] * pq[0] + pq[1] * pq[1]
    return max(min(along_r, along_s), 0) <= min(max(along_r, along_s), length)


def run_segments(p: Point, q: Point, r: Point, s: Point) -> bool:
    plane = Tracer.none().plane("plane", PLANE)
    numbers = [plane.add(x, y) for x, y in (p, q, r, s)]
    return segment_intersection_test.segments_intersect(plane, Tracer.none(), *numbers)


small_point = st.tuples(st.integers(0, 6), st.integers(0, 6))


@settings(max_examples=400)
@given(p=small_point, q=small_point, r=small_point, s=small_point)
def test_segments_intersect_like_the_parametric_solution(p, q, r, s):
    expected = reference_intersect(p, q, r, s)
    assert run_segments(p, q, r, s) == expected
    # The answer cannot depend on which segment is named first, or on which end of a segment is.
    assert run_segments(r, s, p, q) == expected
    assert run_segments(q, p, r, s) == expected
    assert run_segments(p, q, s, r) == expected


def test_the_six_cases():
    assert run_segments((0, 0), (4, 4), (0, 4), (4, 0))  # crossing
    assert not run_segments((0, 0), (2, 2), (3, 0), (5, 1))  # apart
    assert run_segments((0, 0), (2, 3), (2, 3), (5, 1))  # a shared end
    assert run_segments((0, 0), (6, 0), (3, 0), (3, 4))  # T-junction
    assert run_segments((0, 0), (4, 4), (2, 2), (6, 6))  # collinear, overlapping
    assert not run_segments((0, 0), (2, 2), (3, 3), (6, 6))  # collinear, apart
    assert not run_segments((0, 0), (2, 2), (3, 3), (3, 6))  # an end on the line, past the end of the segment


def test_each_end_touching_the_other_segment_is_its_own_special_case():
    """Only a clean crossing is the general case; each end that touches has a rule of its own."""
    bar = ((0, 0), (6, 0))
    stem = ((3, 0), (3, 4))  # its first end rests on the middle of the bar
    cases = {
        "the segments cross": [(0, 0), (4, 4), (0, 4), (4, 0)],
        "R is on the line PQ and between P and Q": [*bar, *stem],
        "S is on the line PQ and between P and Q": [*bar, *reversed(stem)],
        "P is on the line RS and between R and S": [*stem, *bar],
        "Q is on the line RS and between R and S": [*reversed(stem), *bar],
        "the segments do not intersect": [*bar, (3, 1), (3, 4)],
    }
    for reason, points in cases.items():
        input = {"plane": PLANE, "pairs": [{"case": "one", "points": [list(point) for point in points]}]}
        notes = [e["text"] for e in traced(segment_intersection_test.run, input) if e["op"] == "note"]
        assert len(notes) == 1 and reason in notes[0], (reason, notes)


@given(seed=st.integers(0, 2**32))
def test_segment_trace_colours_each_pair_by_its_verdict(seed):
    input = segment_pairs(Prng(seed))
    events = traced(segment_intersection_test.run, input)
    for number, pair in enumerate(input["pairs"], start=1):
        expected = reference_intersect(*(tuple(point) for point in pair["points"]))
        paths = [e for e in events if e["op"] == "plane.path" and e["name"].endswith(f"pair {number}")]
        states = [e["state"] for e in paths]
        assert states == [None, None] + ["done" if expected else "rejected"] * 2


# -- point in polygon ----------------------------------------------------------------------


def on_boundary(polygon: list[Point], point: Point) -> bool:
    return any(on_segment(polygon[k], polygon[(k + 1) % len(polygon)], point) for k in range(len(polygon)))


def reference_inside(polygon: list[Point], point: Point) -> bool:
    """Count crossings of a ray in a direction no corner can lie in, with whole-number orientation tests.

    With every coordinate a whole number below 1000, only the point itself is a grid point on the
    segment from the point to (x + 1, y + 1009) times any length. So no corner is on the ray, every
    crossing is a clean one, and two orientation tests per edge decide it.
    """
    far = (point[0] + 100, point[1] + 100 * 1009)
    crossings = 0
    for k in range(len(polygon)):
        a, b = polygon[k], polygon[(k + 1) % len(polygon)]
        splits_ray = (cross(a, b, point) > 0) != (cross(a, b, far) > 0)
        splits_edge = (cross(point, far, a) > 0) != (cross(point, far, b) > 0)
        if splits_ray and splits_edge:
            crossings += 1
    return crossings % 2 == 1


def run_inside(polygon: list[Point], point: Point) -> bool:
    plane = Tracer.none().plane("plane", PLANE)
    return point_in_polygon.inside(plane, Tracer.none(), polygon, plane.add(*point))


even_point = st.tuples(st.integers(0, 6), st.integers(0, 6)).map(lambda p: (2 * p[0], 2 * p[1]))


@settings(max_examples=400)
@given(polygon=st.lists(even_point, min_size=3, max_size=8), point=grid_point)
def test_point_in_polygon_matches_a_ray_in_another_direction(polygon, point):
    """Any closed chain of edges, even one that crosses itself: the parity cannot depend on the ray."""
    if not on_boundary(polygon, point):
        assert run_inside(polygon, point) == reference_inside(polygon, point)


def test_rays_through_corners_use_the_half_open_rule():
    crown = [(3, 3), (17, 3), (19, 9), (15, 15), (10, 9), (5, 15), (1, 9)]
    assert run_inside(crown, (4, 9))  # through the tip of the notch, then a corner of the outline
    assert not run_inside(crown, (0, 9))
    assert not run_inside(crown, (1, 15))  # level with both peaks
    assert not run_inside(crown, (10, 15))
    assert not run_inside(crown, (1, 3))  # along the bottom edge
    assert run_inside(crown, (10, 6))


@given(seed=st.integers(0, 2**32))
def test_point_in_polygon_trace_shows_every_crossing(seed):
    input = polygon_and_queries(Prng(seed))
    events = traced(point_in_polygon.run, input)
    polygon = [tuple(corner) for corner in input["polygon"]]
    verdicts = [e["state"] for e in events if e["op"] == "plane.mark"]
    assert len(verdicts) == len(input["queries"])
    for query, verdict in zip(input["queries"], verdicts):
        if not on_boundary(polygon, tuple(query)):
            assert verdict == ("done" if reference_inside(polygon, tuple(query)) else "rejected")
    # Every diamond is on its ray, to the right of the query, and is taken away again.
    diamonds = [e for e in events if e["op"] == "plane.add" and e["shape"] == "diamond"]
    removed = [p for e in events if e["op"] == "plane.remove" for p in e["points"]]
    assert sorted(removed) == [e["point"] for e in diamonds]
    counts = [e["value"] for e in events if e["op"] == "var" and e["name"] == "crossings" and e["value"] > 0]
    assert len(counts) == len(diamonds)
