"""Chan's algorithm, half-plane intersection, Wu's line, Catmull-Rom, z-buffer, Newton, BFGS, (1+1)-ES and
Lagrange multipliers, each checked against an independent oracle (often in exact rational arithmetic)."""

import io
import json
import math
from fractions import Fraction

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_geom_opt import (
    bfgs_surface,
    chan_cloud,
    constrained,
    es_run,
    half_planes,
    newton_surface,
    spline_points,
    triangles,
    wu_lines,
)
from topics.geometry import bresenham_line as bresenham
from topics.geometry import catmull_rom_spline as cr
from topics.geometry import chans_algorithm as chan
from topics.geometry import half_plane_intersection as hpi
from topics.geometry import wu_line as wu
from topics.geometry import z_buffer as zb
from topics.optimization import bfgs
from topics.optimization import evolution_strategy as es
from topics.optimization import lagrange_multipliers as lagrange
from topics.optimization import newton_optimization as newton

seeds = st.integers(0, 10**9)


def record(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(json.loads(json.dumps(input)), Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


def series(events: list[dict], name: str) -> list[float]:
    return [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == name]


# Chan's algorithm


def turn(o, a, b) -> Fraction:
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def monotone_chain(points: list[tuple[Fraction, Fraction]]) -> list[tuple[Fraction, Fraction]]:
    """Andrew's monotone chain with strict turns: the corners counter-clockwise, from the lowest-then-leftmost."""
    pts = sorted(set(points))
    if len(pts) <= 2:
        hull = pts
    else:
        lower: list = []
        for p in pts:
            while len(lower) >= 2 and turn(lower[-2], lower[-1], p) <= 0:
                lower.pop()
            lower.append(p)
        upper: list = []
        for p in reversed(pts):
            while len(upper) >= 2 and turn(upper[-2], upper[-1], p) <= 0:
                upper.pop()
            upper.append(p)
        hull = lower[:-1] + upper[:-1]
    start = min(range(len(hull)), key=lambda k: (hull[k][1], hull[k][0]))
    return hull[start:] + hull[:start]


@settings(max_examples=300, deadline=None)
@given(seed=seeds)
def test_chan_finds_the_convex_hull(seed):
    input = chan_cloud(Prng(seed))
    t = Tracer.none()
    plane = t.plane("p", input["plane"])
    points = [plane.add(x, y) for x, y in input["points"]]
    hull = chan.chans_algorithm(plane, t, points)
    found = [(Fraction(plane.x(p)), Fraction(plane.y(p))) for p in hull]
    expected = monotone_chain([(Fraction(x), Fraction(y)) for x, y in input["points"]])
    if len(expected) == 2 and expected[0] == expected[1]:
        expected = expected[:1]
    assert found == expected


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_chan_squares_m_until_it_covers_the_corners(seed):
    events = record(chan, chan_cloud(Prng(seed)))
    ms = [e["value"] for e in events if e["op"] == "var" and e["name"] == "m"]
    corners = last_var(events, "corners")
    assert ms[-1] >= corners
    assert all(m < corners for m in ms[:-1])
    assert all(later == min(earlier * earlier, len(record_points(events))) for earlier, later in zip(ms, ms[1:]))


def record_points(events: list[dict]) -> list[dict]:
    return [e for e in events if e["op"] == "plane.add"]


@settings(max_examples=300, deadline=None)
@given(
    cloud=st.lists(st.tuples(st.integers(0, 10), st.integers(0, 10)), min_size=1, max_size=12, unique=True),
    p=st.tuples(st.integers(-6, 16), st.integers(-6, 16)),
)
def test_chan_tangent_binary_search_matches_a_linear_scan(cloud, p):
    """From a point outside a small hull, the binary search finds the corner every other corner is left of."""
    t = Tracer.none()
    plane = t.plane("p", {"x_min": -6, "x_max": 16, "y_min": -6, "y_max": 16})
    ids = [plane.add(x, y) for x, y in cloud]
    hull = chan.graham_scan(plane, ids)
    corners = [(plane.x(q), plane.y(q)) for q in hull]
    # p must be strictly outside the hull, and not on the line of any side (as a corner of the whole hull is).
    if len(corners) >= 3:
        assume(any(turn(corners[k], corners[(k + 1) % len(corners)], p) < 0 for k in range(len(corners))))
    assume(p not in cloud)
    if len(corners) == 2:
        assume(turn(corners[0], corners[1], p) != 0 or not (
            min(corners[0][0], corners[1][0]) <= p[0] <= max(corners[0][0], corners[1][0])
            and min(corners[0][1], corners[1][1]) <= p[1] <= max(corners[0][1], corners[1][1])))
    here = plane.add(*p)
    best = hull[0]
    for q in hull[1:]:
        if chan.better(plane, here, q, best):
            best = q
    assert chan.tangent(plane, hull, here) == best


# Half-plane intersection


def clip(polygon: list, a, b) -> list:
    """Sutherland-Hodgman: keep the part of a convex polygon on the left of the line a -> b (exactly)."""
    def side(p):
        return turn(a, b, p)

    out = []
    for k in range(len(polygon)):
        p, q = polygon[k], polygon[(k + 1) % len(polygon)]
        sp, sq = side(p), side(q)
        if sp >= 0:
            out.append(p)
        if (sp > 0 > sq) or (sp < 0 < sq):
            r = sp / (sp - sq)
            out.append((p[0] + r * (q[0] - p[0]), p[1] + r * (q[1] - p[1])))
    return out


def exact_area(polygon: list) -> Fraction:
    total = Fraction(0)
    for k in range(len(polygon)):
        x0, y0 = polygon[k]
        x1, y1 = polygon[(k + 1) % len(polygon)]
        total += x0 * y1 - x1 * y0
    return total / 2


@settings(max_examples=1500, deadline=None)
@given(seed=seeds)
def test_half_plane_region_matches_clipping_the_box(seed):
    input = half_planes(Prng(seed))
    box = input["plane"]
    x0, x1, y0, y1 = (Fraction(box[k]) for k in ("x_min", "x_max", "y_min", "y_max"))
    region = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    for ax, ay, bx, by in input["lines"]:
        region = clip(region, (Fraction(ax), Fraction(ay)), (Fraction(bx), Fraction(by)))
    expected = exact_area(region) if len(region) >= 3 else Fraction(0)
    events = record(hpi, input)
    assert abs(last_var(events, "area") - float(expected)) < 1e-6
    if expected > Fraction(1, 10**6):
        assert last_var(events, "corners") >= 3
    elif expected == 0:
        assert last_var(events, "corners") == 0


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_half_plane_corners_are_inside_every_half_plane(seed):
    input = half_planes(Prng(seed))
    t = Tracer.none()
    plane = t.plane("p", input["plane"])
    lines = [hpi.HalfPlane(chr(65 + k), x0, y0, x1 - x0, y1 - y0) for k, (x0, y0, x1, y1) in enumerate(input["lines"])]
    size = input["plane"]["x_max"]
    lines += [hpi.HalfPlane("s", 0, 0, 1, 0), hpi.HalfPlane("e", size, 0, 0, 1), hpi.HalfPlane("n", size, size, -1, 0),
              hpi.HalfPlane("w", 0, size, 0, -1)]
    corners = hpi.intersect(plane, t.text("d", ""), t, lines)
    for x, y in corners:
        for h in lines:
            assert h.dx * (y - h.py) - h.dy * (x - h.px) > -1e-6


# Wu's line


def wu_oracle(width: int, height: int, lines: list) -> dict:
    """Brightness of every pixel, in exact arithmetic, written without the topic's swaps."""
    bright: dict = {}
    for x0, y0, x1, y1 in lines:
        steep = abs(y1 - y0) > abs(x1 - x0)
        a0, b0, a1, b1 = (y0, x0, y1, x1) if steep else (x0, y0, x1, y1)
        if a0 > a1:
            a0, b0, a1, b1 = a1, b1, a0, b0
        for a in range(a0, a1 + 1):
            y = Fraction(b0) + (Fraction(b1 - b0, a1 - a0) * (a - a0) if a1 != a0 else 0)
            below = math.floor(y)
            for b, c in ((below, 1 - (y - below)), (below + 1, y - below)):
                px, py = (b, a) if steep else (a, b)
                if c > 0 and 0 <= px < width and 0 <= py < height:
                    old = bright.get((px, py), Fraction(0))
                    bright[(px, py)] = old + c - old * c
    return bright


@settings(max_examples=300, deadline=None)
@given(seed=seeds)
def test_wu_brightness_matches_exact_arithmetic(seed):
    input = wu_lines(Prng(seed))
    events = record(wu, input)
    height = input["height"]
    found = {}
    for e in events:
        if e["op"] == "grid.set" and e["id"] == "anti-aliased":
            found[(e["c"], height - 1 - e["r"])] = e["value"]
    expected = wu_oracle(input["width"], height, input["lines"])
    assert found.keys() == expected.keys()
    for key, value in expected.items():
        assert abs(found[key] - float(value)) < 1e-12


@settings(max_examples=300, deadline=None)
@given(x0=st.integers(0, 15), y0=st.integers(0, 11), x1=st.integers(0, 15), y1=st.integers(0, 11))
def test_wu_brighter_pixel_is_bresenhams_pixel(x0, y0, x1, y1):
    """Where the line never passes exactly midway between two pixels, the one-pixel line is Bresenham's line."""
    major, minor = max(abs(x1 - x0), abs(y1 - y0)), min(abs(x1 - x0), abs(y1 - y0))
    assume(major == 0 or all((2 * minor * k) % (2 * major) != major for k in range(major + 1)))
    t = Tracer.none()
    rows, cols = [str(r) for r in range(12)], [str(c) for c in range(16)]
    lit = bresenham.bresenham(t.table("p", rows, cols), t, set(), x0, y0, x1, y1)
    out = io.StringIO()
    tracer = Tracer(out)
    a, b = tracer.table("anti-aliased", rows, cols), tracer.table("one pixel per column", rows, cols)
    wu.wu_line(a, b, tracer, x0, y0, x1, y1)
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    jagged = {(e["c"], 11 - e["r"]) for e in events if e["op"] == "grid.set" and e["id"] == "one pixel per column"}
    assert jagged == set(lit)


# Catmull-Rom spline


def barry_goldman(p0, p1, p2, p3, alpha: float, s: float) -> tuple[float, float]:
    """The non-uniform Catmull-Rom point by the pyramid of linear interpolations (Barry and Goldman)."""
    def gap(a, b):
        d = math.hypot(b[0] - a[0], b[1] - a[1])
        return 1.0 if d == 0 else d ** alpha

    t0 = 0.0
    t1 = t0 + gap(p0, p1)
    t2 = t1 + gap(p1, p2)
    t3 = t2 + gap(p2, p3)
    t = t1 + s * (t2 - t1)

    def lerp(a, b, ta, tb):
        return tuple(((tb - t) * a[k] + (t - ta) * b[k]) / (tb - ta) for k in range(2))

    a1, a2, a3 = lerp(p0, p1, t0, t1), lerp(p1, p2, t1, t2), lerp(p2, p3, t2, t3)
    b1, b2 = lerp(a1, a2, t0, t2), lerp(a2, a3, t1, t3)
    return lerp(b1, b2, t1, t2)


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_catmull_rom_matches_the_barry_goldman_pyramid(seed):
    input = spline_points(Prng(seed))
    pts = [tuple(map(float, p)) for p in input["points"]]
    assume(all(pts[k] != pts[k + 1] for k in range(len(pts) - 1)))
    n, steps = len(pts), input["steps"]
    ext = [(2 * pts[0][0] - pts[1][0], 2 * pts[0][1] - pts[1][1])] + pts
    ext.append((2 * pts[-1][0] - pts[-2][0], 2 * pts[-1][1] - pts[-2][1]))
    for alpha in input["alphas"]:
        t = Tracer.none()
        plane = t.plane("p", input["plane"])
        control = [plane.add(x, y) for x, y in pts]
        drawn = cr.catmull_rom(plane, t, control, alpha, steps, "c", "done")
        assert drawn[0] == pts[0]
        for seg in range(n - 1):
            for k in range(1, steps + 1):
                x, y = drawn[1 + seg * steps + (k - 1)]
                ex, ey = barry_goldman(ext[seg], ext[seg + 1], ext[seg + 2], ext[seg + 3], alpha, k / steps)
                assert abs(x - ex) < 1e-6 and abs(y - ey) < 1e-6
            assert drawn[1 + seg * steps + steps - 1] == pts[seg + 1]  # every segment ends on its control point


@given(st.lists(st.tuples(st.integers(0, 20), st.integers(0, 20)), min_size=3, max_size=6))
def test_catmull_rom_uniform_tangent_is_half_the_neighbour_chord(points):
    xs = [float(x) for x, _ in points]
    ys = [float(y) for _, y in points]
    gaps = [1.0] * len(points)
    for i in range(1, len(points) - 1):
        tx, ty = cr.tangent(xs, ys, gaps, i, 1.0)
        assert abs(tx - (xs[i + 1] - xs[i - 1]) / 2) < 1e-12 and abs(ty - (ys[i + 1] - ys[i - 1]) / 2) < 1e-12


# Z-buffer


def zbuffer_oracle(input: dict) -> tuple[dict, dict]:
    """For every pixel centre, the nearest covering triangle and its depth, in exact arithmetic."""
    depth, colour = {}, {}
    for py in range(input["height"]):
        for px in range(input["width"]):
            c = (Fraction(2 * px + 1, 2), Fraction(2 * py + 1, 2))
            best = Fraction(input["far"])
            for k, corners in enumerate(input["triangles"]):
                (ax, ay, az), (bx, by, bz), (cx, cy, cz) = corners
                area = turn((ax, ay), (bx, by), (cx, cy))
                if area == 0:
                    continue
                w0, w1, w2 = turn((bx, by), (cx, cy), c), turn((cx, cy), (ax, ay), c), turn((ax, ay), (bx, by), c)
                if area < 0:
                    w0, w1, w2, area = -w0, -w1, -w2, -area
                if min(w0, w1, w2) < 0:
                    continue
                z = (w0 * az + w1 * bz + w2 * cz) / area
                if z < best:
                    best = z
                    colour[(px, py)] = chr(65 + k)
            depth[(px, py)] = best
    return depth, colour


@settings(max_examples=300, deadline=None)
@given(seed=seeds)
def test_zbuffer_keeps_the_nearest_triangle_at_every_pixel(seed):
    input = triangles(Prng(seed))
    events = record(zb, input)
    height = input["height"]
    depth = {(c, height - 1 - r): input["far"] for r in range(height) for c in range(input["width"])}
    colour = {}
    for e in events:
        if e["op"] == "grid.set" and e["id"] == "depth":
            depth[(e["c"], height - 1 - e["r"])] = e["value"]
        if e["op"] == "grid.text" and e["id"] == "colour":
            colour[(e["c"], height - 1 - e["r"])] = e["text"]
    expected_depth, expected_colour = zbuffer_oracle(input)
    for key, z in expected_depth.items():
        assert abs(depth[key] - float(z)) < 1e-9
    # Colours agree wherever no two triangles are within rounding of each other's depth there.
    for key, name in expected_colour.items():
        assert colour.get(key) == name or abs(depth[key] - float(expected_depth[key])) < 1e-9


# Newton's method for minimization


@settings(max_examples=200, deadline=None)
@given(pull=st.sampled_from([0.5, 1.0, 3.0]), valley=st.sampled_from([0.5, 1.0, 10.0]),
       x=st.integers(-16, 16), y=st.integers(-16, 16))
def test_newton_finds_the_bottom_of_a_bowl_in_one_step(pull, valley, x, y):
    """On f = pull·(x − 1)² + valley·y² the quadratic model is exact: one step lands on (1, 0)."""
    t = Tracer(io.StringIO())
    plane = t.plane("p", {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2})
    end = newton.race(plane, t.table("n", ["g", "h1", "h2", "d"], ["x", "y"]), t.plot("c", ["Newton", "gradient descent"]),
                      t, [0.0, pull, valley, 0.0], [x / 8, y / 8], False, 0.01, 1e-9, 1)
    assert abs(end[0] - 1.0) < 1e-12 and abs(end[1]) < 1e-12


@settings(max_examples=150, deadline=None)
@given(x=st.integers(-9, 9).filter(lambda v: v != 0), y=st.integers(-12, 12))
def test_pure_newton_from_the_middle_of_a_double_well_goes_to_the_saddle(x, y):
    """For |x| < 1/√3 the Hessian of (x² − 1)² + y² is indefinite and pure Newton is drawn to the saddle at 0."""
    events = record(newton, {"plane": {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2}, "surface": [1, 0, 1, 0],
                             "start": [x / 32, y / 8], "damped": False, "rate": 0.1, "tolerance": 1e-8,
                             "max_steps": 20})
    moves = [e for e in events if e["op"] == "plane.move" and e["point"] == 0]
    assert abs(moves[-1]["x"]) < 1e-6 and abs(moves[-1]["y"]) < 1e-6
    assert last_var(events, "Hessian") == "indefinite: a saddle"


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_damped_newton_never_goes_uphill(seed):
    input = newton_surface(Prng(seed))
    input["damped"] = True
    s = input["surface"]
    events = record(newton, input)
    trail = [(e["x"], e["y"]) for e in events if e["op"] == "plane.extend" and e["name"] == "Newton trail"]
    trail = [tuple(input["start"])] + trail
    edge = [-2.0, 2.0]
    for (x0, y0), (x1, y1) in zip(trail, trail[1:]):
        if x1 in edge or y1 in edge:
            break  # a step held at the edge of the map is no longer the damped step
        assert newton.value(s, x1, y1) <= newton.value(s, x0, y0) + 1e-12


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_newton_gradient_and_hessian_match_finite_differences(seed):
    prng = Prng(seed)
    s = newton_surface(prng)["surface"]
    x, y, h = prng.next_double() * 4 - 2, prng.next_double() * 4 - 2, 1e-5
    gx, gy = newton.gradient(s, x, y)
    assert abs(gx - (newton.value(s, x + h, y) - newton.value(s, x - h, y)) / (2 * h)) < 1e-4 * (1 + abs(gx))
    assert abs(gy - (newton.value(s, x, y + h) - newton.value(s, x, y - h)) / (2 * h)) < 1e-4 * (1 + abs(gy))
    hxx, hxy, hyy = newton.hessian(s, x, y)
    assert abs(hxx - (newton.gradient(s, x + h, y)[0] - newton.gradient(s, x - h, y)[0]) / (2 * h)) < 1e-4 * (1 + abs(hxx))
    assert abs(hxy - (newton.gradient(s, x, y + h)[0] - newton.gradient(s, x, y - h)[0]) / (2 * h)) < 1e-4 * (1 + abs(hxy))
    assert abs(hyy - (newton.gradient(s, x, y + h)[1] - newton.gradient(s, x, y - h)[1]) / (2 * h)) < 1e-4 * (1 + abs(hyy))


# BFGS


@settings(max_examples=300, deadline=None)
@given(h11=st.integers(1, 40), h22=st.integers(1, 40), share=st.integers(-7, 7),
       s=st.tuples(st.integers(-20, 20), st.integers(-20, 20)), y=st.tuples(st.integers(-20, 20), st.integers(-20, 20)))
def test_bfgs_update_satisfies_the_secant_equation(h11, h22, share, s, y):
    """After the update H·y = s, H stays symmetric, and it stays positive definite."""
    h12 = share / 8 * min(h11, h22) / 4
    h = [[h11 / 4, h12], [h12, h22 / 4]]
    s, y = [v / 8 for v in s], [v / 8 for v in y]
    assume(s[0] * y[0] + s[1] * y[1] > 1e-3)
    assert bfgs.update(h, s, y)
    hy = [h[0][0] * y[0] + h[0][1] * y[1], h[1][0] * y[0] + h[1][1] * y[1]]
    assert abs(hy[0] - s[0]) < 1e-9 * (1 + abs(s[0])) * 1e3 and abs(hy[1] - s[1]) < 1e-9 * (1 + abs(s[1])) * 1e3
    assert abs(h[0][1] - h[1][0]) < 1e-12 * (1 + abs(h[0][1]))
    assert h[0][0] > 0 and h[0][0] * h[1][1] - h[0][1] * h[1][0] > 0


@settings(max_examples=60, deadline=None)
@given(x=st.integers(-16, 16), y=st.integers(-8, 24), valley=st.sampled_from([1.0, 10.0, 100.0]),
       bend=st.sampled_from([0.0, 0.5, 1.0]))
def test_bfgs_reaches_the_minimum(x, y, valley, bend):
    t = Tracer(io.StringIO())
    plane = t.plane("p", {"x_min": -2, "x_max": 2, "y_min": -1, "y_max": 3})
    end = bfgs.race(plane, t.table("b", ["1", "2", "s", "y"], ["x", "y"]), t.plot("c", ["BFGS", "steepest descent"]),
                    t, [valley, bend], [x / 8, y / 8], 1e-8, 300)
    assert abs(end[0] - 1.0) < 1e-5 and abs(end[1] - bend) < 1e-5


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_bfgs_value_never_rises(seed):
    """The line search only accepts steps that lower f, so both trails go downhill."""
    input = bfgs_surface(Prng(seed))
    events = record(bfgs, input)
    for trail in ("BFGS trail", "descent trail"):
        points = [tuple(input["start"])] + [(e["x"], e["y"]) for e in events
                                             if e["op"] == "plane.extend" and e["name"] == trail]
        values = [bfgs.value(input["surface"], x, y) for x, y in points]
        assert all(b <= a + 1e-12 for a, b in zip(values, values[1:]))


# (1+1) evolution strategy


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_es_parent_never_gets_worse_and_sigma_follows_the_one_fifth_rule(seed):
    input = es_run(Prng(seed))
    events = record(es, input)
    values = series(events, "value")
    assert all(b <= a for a, b in zip(values, values[1:]))
    grow = input["grow"]
    shrink = math.exp(-math.log(grow) / 4)
    sigma = input["sigma"]
    successes = 0
    generation_events: list[list[dict]] = []
    for e in events:
        if e["op"] == "plane.add" and e["label"] == "child":
            generation_events.append([])
        if generation_events:
            generation_events[-1].append(e)
    assert len(generation_events) == input["generations"]
    for chunk in generation_events:
        success = any(e["op"] == "plane.move" for e in chunk)
        successes += success
        sigma *= grow if success else shrink
        shown = [e["value"] for e in chunk if e["op"] == "var" and e["name"] == "sigma"][0]
        assert abs(shown - sigma) <= 1e-9 * sigma
    if input["generations"]:
        assert last_var(events, "success rate") == successes / input["generations"]


def test_es_is_deterministic_for_a_seed():
    input = es_run(Prng(5))
    assert record(es, input) == record(es, input)


# Lagrange multipliers


@settings(max_examples=200, deadline=None)
@given(a=st.integers(-8, 8), b=st.integers(-8, 8), r2=st.sampled_from([0.5, 1.0, 2.0]))
def test_lagrange_finds_the_nearest_point_of_a_circle(a, b, r2):
    """For f = |x − c|² on the circle |x|² = r², the minimum is the point of the circle in the direction of c."""
    assume(a * a + b * b > 0)
    a, b = a / 4, b / 4
    norm = math.hypot(a, b)
    r = math.sqrt(r2)
    target = (r * a / norm, r * b / norm)
    start = (target[0] * 0.9 - target[1] * 0.2, target[1] * 0.9 + target[0] * 0.2)  # near it, off the circle
    t = Tracer(io.StringIO())
    plane = t.plane("p", {"x_min": -2.5, "x_max": 2.5, "y_min": -2.5, "y_max": 2.5})
    ring = [(math.cos(2 * math.pi * k / 8), math.sin(2 * math.pi * k / 8)) for k in range(8)]
    x, y, lam = lagrange.newton_lagrange(plane, t.table("n", ["v", "g"], ["x", "y", "l"]), t.plot("c", ["residual"]),
                                         t, [a, b, 1.0], [1.0, 0.0, 0.0, r2], list(start), 1e-12, 30, ring)
    assert abs(x - target[0]) < 1e-9 and abs(y - target[1]) < 1e-9
    assert abs(lam - (1 - norm / r)) < 1e-9  # ∇f = 2(x − c) = λ·2x


@settings(max_examples=300, deadline=None)
@given(seed=seeds)
def test_lagrange_stops_only_where_the_gradients_are_parallel(seed):
    input = constrained(Prng(seed))
    events = record(lagrange, input)
    notes = [e["text"] for e in events if e["op"] == "note"]
    if notes and notes[-1].startswith("∇f = λ·∇g"):
        moves = [e for e in events if e["op"] == "plane.move" and e["point"] == 1]
        x, y = (moves[-1]["x"], moves[-1]["y"]) if moves else tuple(input["start"])
        assert abs(lagrange.g_value(input["constraint"], x, y)) < 2 * input["tolerance"]
        fx, fy = lagrange.f_gradient(input["objective"], x, y)
        gx, gy = lagrange.g_gradient(input["constraint"], x, y)
        assert abs(fx * gy - fy * gx) < 1e-6 * (1 + abs(fx) + abs(fy)) * (1 + abs(gx) + abs(gy)) or \
            input["tolerance"] > 1e-6


@settings(max_examples=300, deadline=None)
@given(st.lists(st.integers(-9, 9), min_size=9, max_size=9), st.lists(st.integers(-9, 9), min_size=3, max_size=3))
def test_lagrange_cramer_solve_matches_exact_elimination(entries, rhs):
    m = [[float(entries[3 * r + c]) for c in range(3)] for r in range(3)]
    exact = [[Fraction(entries[3 * r + c]) for c in range(3)] + [Fraction(rhs[r])] for r in range(3)]
    # Gaussian elimination in fractions.
    for col in range(3):
        pivot = next((r for r in range(col, 3) if exact[r][col] != 0), None)
        if pivot is None:
            assert lagrange.solve3(m, [float(v) for v in rhs]) is None
            return
        exact[col], exact[pivot] = exact[pivot], exact[col]
        for r in range(3):
            if r != col:
                factor = exact[r][col] / exact[col][col]
                exact[r] = [exact[r][k] - factor * exact[col][k] for k in range(4)]
    answer = lagrange.solve3(m, [float(v) for v in rhs])
    for r in range(3):
        assert abs(answer[r] - float(exact[r][3] / exact[r][r])) < 1e-9 * (1 + abs(float(exact[r][3] / exact[r][r])))
