"""Raster and clipping topics checked against references written a different way: exact rationals,
nearest-pixel rounding, parametric clipping, Bernstein polynomials and point sampling."""

import io
import json
import math
from fractions import Fraction
from itertools import pairwise
from math import comb

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphics import (
    control_points,
    polygon_and_window,
    raster_circles,
    raster_lines,
    raster_polygon,
    segments_and_window,
)
from topics.geometry import (
    bresenham_line,
    cohen_sutherland_clipping,
    de_casteljau,
    midpoint_circle,
    scanline_fill,
    sutherland_hodgman_clipping,
)

PLANE = {"x_min": 0, "x_max": 20, "y_min": 0, "y_max": 20}
seeds = st.integers(0, 2**32)


def traced(run, input: dict) -> list[dict]:
    out = io.StringIO()
    run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def final_marks(events: list[dict], grid: str) -> dict[tuple[int, int], str]:
    """The state of every marked cell of a grid at the end of a trace."""
    marks: dict[tuple[int, int], str] = {}
    for e in events:
        if e["op"] == "grid.mark" and e["id"] == grid:
            if e["state"] == "idle":
                marks.pop((e["r"], e["c"]), None)
            else:
                marks[(e["r"], e["c"])] = e["state"]
    return marks


# -- Bresenham's line --------------------------------------------------------------------------


def nearest_pixels(x0: int, y0: int, x1: int, y1: int) -> list[tuple[int, int]]:
    """One pixel per step along the longer axis, at the nearest whole position along the shorter one.

    A tie, the line passing exactly halfway between two pixels, goes to the one nearer the start.
    """
    dx, dy = x1 - x0, y1 - y0
    steps = max(abs(dx), abs(dy))
    if steps == 0:
        return [(x0, y0)]
    pixels = []
    for i in range(steps + 1):
        exact_x = x0 + Fraction(i * dx, steps)
        exact_y = y0 + Fraction(i * dy, steps)

        def nearest(value: Fraction, start: int) -> int:
            low = math.floor(value)
            if value - low != Fraction(1, 2):
                return round(value)
            return low if low >= start else low + 1  # the tie goes toward the start

        pixels.append((nearest(exact_x, x0), nearest(exact_y, y0)))
    return pixels


line_ends = st.tuples(st.integers(0, 20), st.integers(0, 20), st.integers(0, 20), st.integers(0, 20))


def draw_line(x0: int, y0: int, x1: int, y1: int) -> list[tuple[int, int]]:
    pixels = Tracer.none().table("pixels", [str(y) for y in range(21)], [str(x) for x in range(21)])
    return bresenham_line.bresenham(pixels, Tracer.none(), set(), x0, y0, x1, y1)


@given(ends=line_ends)
def test_bresenham_lights_the_nearest_pixel_at_every_step(ends):
    assert draw_line(*ends) == nearest_pixels(*ends)


@given(ends=line_ends)
def test_bresenham_lines_are_unbroken_and_end_where_they_should(ends):
    x0, y0, x1, y1 = ends
    line = draw_line(*ends)
    assert line[0] == (x0, y0) and line[-1] == (x1, y1)
    assert len(line) == max(abs(x1 - x0), abs(y1 - y0)) + 1
    for (ax, ay), (bx, by) in pairwise(line):
        assert max(abs(bx - ax), abs(by - ay)) == 1


def test_a_line_drawn_back_can_differ_only_at_ties():
    forward = draw_line(1, 1, 9, 3)
    backward = draw_line(9, 3, 1, 1)
    assert set(forward) ^ set(backward) == {(3, 1), (3, 2), (7, 2), (7, 3)}
    assert draw_line(1, 1, 8, 4) == draw_line(8, 4, 1, 1)[::-1]  # an odd run never ties: the same pixels


@given(seed=seeds)
def test_bresenham_trace_lights_exactly_the_pixels_of_its_lines(seed):
    input = raster_lines(Prng(seed))
    events = traced(bresenham_line.run, input)
    height = input["height"]
    expected = {(height - 1 - y, x) for line in input["lines"] for x, y in nearest_pixels(*line)}
    marks = final_marks(events, "pixels")
    assert {cell for cell, state in marks.items() if state in ("done", "path")} == expected
    errors = [e["value"] for e in events if e["op"] == "var" and e["name"] == "error"]
    assert len(errors) == sum(max(abs(x1 - x0), abs(y1 - y0)) + 1 for x0, y0, x1, y1 in input["lines"])


# -- midpoint circle -----------------------------------------------------------------------------


def nearest_eighth(radius: int) -> list[tuple[int, int]]:
    """For each row from the bottom up to 45 degrees, the column nearest to where the circle crosses it.

    The circle crosses row y at sqrt(r^2 - y^2); its nearest whole number is (floor(2 sqrt) + 1) // 2.
    """
    eighth = []
    y = 0
    while y <= radius:
        x = (math.isqrt(4 * (radius * radius - y * y)) + 1) // 2
        if x < y:
            return eighth
        eighth.append((x, y))
        y += 1
    return eighth


def draw_circle(radius: int) -> list[tuple[int, int]]:
    pixels = Tracer.none().table("pixels", ["0"], ["0"])
    return midpoint_circle.midpoint_circle(pixels, Tracer.none(), 0, 0, radius)


@given(radius=st.integers(0, 300))
def test_midpoint_circle_picks_the_nearest_pixel_in_every_row(radius):
    assert draw_circle(radius) == nearest_eighth(radius)


@given(seed=seeds)
def test_midpoint_circle_lights_the_eight_images_that_are_on_screen(seed):
    input = raster_circles(Prng(seed))
    size = input["size"]
    expected = set()
    for cx, cy, radius in input["circles"]:
        for x, y in nearest_eighth(radius):
            for px, py in ((x, y), (y, x), (-y, x), (-x, y), (-x, -y), (-y, -x), (y, -x), (x, -y)):
                if 0 <= cx + px < size and 0 <= cy + py < size:
                    expected.add((size - 1 - (cy + py), cx + px))
    marks = final_marks(traced(midpoint_circle.run, input), "pixels")
    assert set(marks) == expected


def test_small_circles():
    assert draw_circle(0) == [(0, 0)]
    assert draw_circle(1) == [(1, 0)]
    assert draw_circle(5) == [(5, 0), (5, 1), (5, 2), (4, 3)]


# -- Cohen-Sutherland ----------------------------------------------------------------------------


def liang_barsky(window, x0, y0, x1, y1):
    """The part of the segment inside the window, by narrowing the parameter range [0, 1] exactly."""
    x_min, y_min, x_max, y_max = (Fraction(v) for v in window)
    x0, y0, x1, y1 = (Fraction(v) for v in (x0, y0, x1, y1))
    low, high = Fraction(0), Fraction(1)
    for p, q in ((x0 - x1, x0 - x_min), (x1 - x0, x_max - x0), (y0 - y1, y0 - y_min), (y1 - y0, y_max - y0)):
        if p == 0:
            if q < 0:
                return None
            continue
        r = q / p
        if p < 0:
            low = max(low, r)
        else:
            high = min(high, r)
        if low > high:
            return None
    return (x0 + low * (x1 - x0), y0 + low * (y1 - y0), x0 + high * (x1 - x0), y0 + high * (y1 - y0))


def clip_segment(window, segment):
    plane = Tracer.none().plane("plane", PLANE)
    codes = Tracer.none().table("outcodes", ["P", "Q"], ["top", "bottom", "right", "left"])
    p = plane.add(float(segment[0]), float(segment[1]))
    q = plane.add(float(segment[2]), float(segment[3]))
    return cohen_sutherland_clipping.clip(plane, codes, Tracer.none(), [float(v) for v in window], p, q, 1)


coordinate = st.integers(0, 20)


@given(
    x=st.tuples(coordinate, coordinate),
    y=st.tuples(coordinate, coordinate),
    segment=st.tuples(coordinate, coordinate, coordinate, coordinate),
)
def test_cohen_sutherland_keeps_the_same_part_as_liang_barsky(x, y, segment):
    window = [min(x), min(y), max(x) + 1, max(y) + 1]
    expected = liang_barsky(window, *segment)
    got = clip_segment(window, segment)
    if expected is None:
        assert got is None
    else:
        assert got is not None
        for a, b in zip(got, expected):
            assert abs(a - float(b)) < 1e-9


def test_a_segment_through_two_corner_regions_can_still_miss():
    window = [5, 4, 15, 13]
    assert clip_segment(window, [1, 10, 9, 19]) is None
    assert clip_segment(window, [3, 8, 9, 15]) is not None


@given(seed=seeds)
def test_cohen_sutherland_trace_shows_each_segment_kept_or_dropped(seed):
    input = segments_and_window(Prng(seed))
    events = traced(cohen_sutherland_clipping.run, input)
    verdicts = [e for e in events if e["op"] == "note"]
    assert len(verdicts) == len(input["segments"])
    for k, segment in enumerate(input["segments"], start=1):
        last = [e for e in events if e["op"] == "plane.path" and e["name"] == f"segment {k}"][-1]
        expected = liang_barsky(input["window"], *segment)
        assert last["state"] == ("rejected" if expected is None else "done")


# -- Sutherland-Hodgman --------------------------------------------------------------------------


def winding(polygon: list[tuple[Fraction, Fraction]], x: Fraction, y: Fraction) -> int:
    """How many times the polygon winds round (x, y), counting crossings of the ray to the right."""
    total = 0
    for (ax, ay), (bx, by) in zip(polygon, polygon[1:] + polygon[:1]):
        if ay <= y < by and (bx - ax) * (y - ay) - (by - ay) * (x - ax) > 0:
            total += 1
        elif by <= y < ay and (bx - ax) * (y - ay) - (by - ay) * (x - ax) < 0:
            total -= 1
    return total


def distance_to_lines(polygon, x, y) -> float:
    """How far (x, y) is from the nearest line through an edge, to keep samples clear of rounding."""
    nearest = math.inf
    for (ax, ay), (bx, by) in zip(polygon, polygon[1:] + polygon[:1]):
        length = math.hypot(bx - ax, by - ay)
        if length > 0:
            nearest = min(nearest, abs((bx - ax) * (y - ay) - (by - ay) * (x - ax)) / length)
    return nearest


def clip_polygon(window, polygon):
    plane = Tracer.none().plane("plane", PLANE)
    labels = [str(i) for i in range(len(polygon))]
    points = [plane.add(float(x), float(y)) for x, y in polygon]
    result = sutherland_hodgman_clipping.sutherland_hodgman(
        plane, Tracer.none(), labels, points, [(float(x), float(y)) for x, y in window]
    )
    return [(plane.x(p), plane.y(p)) for p in result]


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_sutherland_hodgman_output_covers_what_is_in_both(seed):
    """Sampled points: inside the output exactly when inside the polygon and inside the window.

    "Inside" counts winding, so a polygon that crosses itself or a bridge along a window edge is fine.
    """
    input = polygon_and_window(Prng(seed))
    window, polygon = input["window"], input["polygon"]
    output = clip_polygon(window, polygon)
    exact_output = [(Fraction(x), Fraction(y)) for x, y in output]
    exact_polygon = [(Fraction(x), Fraction(y)) for x, y in polygon]
    exact_window = [(Fraction(x), Fraction(y)) for x, y in window]
    size = input["plane"]["x_max"]
    for i in range(1, 4 * size):
        for j in range(1, 4 * size):
            x, y = Fraction(i, 4) + Fraction(1, 97), Fraction(j, 4) + Fraction(1, 89)
            if (
                min(
                    distance_to_lines(polygon, float(x), float(y)),
                    distance_to_lines(window, float(x), float(y)),
                )
                < 1e-6
            ):
                continue
            inside_both = winding(exact_polygon, x, y) != 0 and winding(exact_window, x, y) != 0
            assert (winding(exact_output, x, y) != 0 if output else False) == inside_both


def test_a_polygon_already_inside_comes_out_unchanged():
    window = [(3, 3), (17, 3), (17, 17), (3, 17)]
    polygon = [(6, 5), (14, 7), (12, 14), (8, 11), (5, 13)]
    assert clip_polygon(window, polygon) == [(float(x), float(y)) for x, y in polygon]


def test_disjoint_polygons_leave_nothing():
    assert clip_polygon([(0, 0), (4, 0), (4, 4), (0, 4)], [(6, 6), (9, 6), (8, 9)]) == []


def test_a_u_cut_in_two_comes_out_as_one_polygon_with_a_bridge():
    """The two arms are joined along the window's bottom edge: (6, 4) to (14, 4), and back from (11, 4) to (9, 4)."""
    window = [(4, 4), (16, 4), (16, 12), (4, 12)]
    u = [(6, 1), (14, 1), (14, 10), (11, 10), (11, 2), (9, 2), (9, 10), (6, 10)]
    output = clip_polygon(window, u)
    start = output.index((6.0, 4.0))
    assert output[start:] + output[:start] == [
        (6.0, 4.0),
        (14.0, 4.0),
        (14.0, 10.0),
        (11.0, 10.0),
        (11.0, 4.0),
        (9.0, 4.0),
        (9.0, 10.0),
        (6.0, 10.0),
    ]


# -- scanline fill -------------------------------------------------------------------------------


def inside_pixels(polygon: list[list[int]]) -> set[tuple[int, int]]:
    """Every pixel centre with an odd number of edge crossings at or to its left, edges taken bottom-inclusive."""
    pixels = set()
    n = len(polygon)
    xs = [x for x, _ in polygon]
    ys = [y for _, y in polygon]
    for y in range(min(ys), max(ys) + 1):
        for x in range(min(xs), max(xs) + 1):
            crossings = 0
            for i in range(n):
                (xa, ya), (xb, yb) = polygon[i], polygon[(i + 1) % n]
                if min(ya, yb) <= y < max(ya, yb):
                    crossing = xa + Fraction((y - ya) * (xb - xa), yb - ya)
                    if crossing <= x:
                        crossings += 1
            if crossings % 2 == 1:
                pixels.add((x, y))
    return pixels


@given(seed=seeds)
def test_scanline_fill_paints_the_pixels_whose_centres_are_inside(seed):
    input = raster_polygon(Prng(seed))
    events = traced(scanline_fill.run, input)
    height = input["height"]
    filled = {
        (height - 1 - r, c) for (r, c), state in final_marks(events, "pixels").items() if state == "done"
    }
    filled = {(c, y) for y, c in filled}
    assert filled == inside_pixels(input["polygon"])
    assert [e["value"] for e in events if e["op"] == "var" and e["name"] == "filled"] == [len(filled)]


def test_scanline_fill_of_a_rectangle_takes_the_left_and_bottom_edges_only():
    events = traced(scanline_fill.run, {"width": 6, "height": 5, "polygon": [[1, 1], [4, 1], [4, 3], [1, 3]]})
    filled = {cell for cell, state in final_marks(events, "pixels").items() if state == "done"}
    assert filled == {(r, c) for r in (2, 3) for c in (1, 2, 3)}


def test_the_star_has_a_hole_in_the_middle():
    star = [[6, 11], [9, 1], [1, 7], [11, 7], [3, 1]]
    filled = inside_pixels(star)
    assert (6, 5) not in filled and (6, 9) in filled


# -- de Casteljau --------------------------------------------------------------------------------


def bernstein(points: list[list[float]], t: Fraction) -> tuple[Fraction, Fraction]:
    """The Bezier curve at t from its definition: the sum of the control points weighted by C(n, i) t^i (1 - t)^(n - i)."""
    n = len(points) - 1
    x = sum(comb(n, i) * t**i * (1 - t) ** (n - i) * Fraction(px) for i, (px, _) in enumerate(points))
    y = sum(comb(n, i) * t**i * (1 - t) ** (n - i) * Fraction(py) for i, (_, py) in enumerate(points))
    return x, y


@given(seed=seeds)
def test_de_casteljau_agrees_with_the_bernstein_form(seed):
    input = control_points(Prng(seed))
    plane = Tracer.none().plane("plane", input["plane"])
    control = [plane.add(float(x), float(y)) for x, y in input["points"]]
    curve = de_casteljau.trace_curve(plane, Tracer.none(), control, input["steps"])
    assert len(curve) == input["steps"] + 1
    for k, (x, y) in enumerate(curve):
        ex, ey = bernstein(input["points"], Fraction(k, input["steps"]))
        assert abs(x - float(ex)) < 1e-9 and abs(y - float(ey)) < 1e-9


@given(seed=seeds)
def test_de_casteljau_trace_clears_each_construction_away(seed):
    input = control_points(Prng(seed))
    events = traced(de_casteljau.run, input)
    alive = set()
    for e in events:
        if e["op"] == "plane.add":
            alive.add(e["point"])
        elif e["op"] == "plane.remove":
            alive -= set(e["points"])
    assert alive == set(range(len(input["points"])))
    curve = [e for e in events if e["op"] in ("plane.path", "plane.extend") and e["name"] == "curve"]
    assert len(curve) == input["steps"] + 1
    first, last = input["points"][0], input["points"][-1]
    assert curve[0]["points"] == [[first[0], first[1]]]
    assert [curve[-1]["x"], curve[-1]["y"]] == last
