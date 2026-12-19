"""Singular value decomposition, Knuth-Plass line breaking, seam carving, Canny and Hough, dithering,
collision detection and flow fields, each checked against an independent reference: numpy, brute force
over every choice, or a property that defines the result."""

import io
import itertools
import json
import math
from collections import deque
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p10_images import (
    carving_image,
    crowd_map,
    dither_image,
    edge_image,
    paragraph,
    polygon_pair,
    svd_image,
)
from topics.dynamic_programming import knuth_plass, seam_carving
from topics.geometry import collision_detection, edge_detection, floyd_steinberg_dithering
from topics.graphs import flow_field_pathfinding
from topics.mathematics import svd_compression

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
seeds = st.integers(0, 2**32 - 1)


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


def image_of(data: dict) -> list[list[float]]:
    """The image a generated svd input describes, drawn the way the topic draws it."""
    if "image" in data:
        return [[float(x) for x in row] for row in data["image"]]
    prng = Prng(data["seed"])
    return [[float(prng.next_int(data["levels"])) for _ in range(data["width"])] for _ in range(data["height"])]


# -- Singular value decomposition ---------------------------------------------------------


@given(st.floats(0.0, 1e6))
def test_square_root_is_within_rounding_of_the_true_root(x):
    assert math.isclose(svd_compression.square_root(x), math.sqrt(x), rel_tol=1e-15, abs_tol=1e-300)


@given(seeds)
@settings(deadline=None, max_examples=60)
def test_svd_singular_values_match_numpy(seed):
    data = svd_image(Prng(seed))
    image = image_of(data)
    assume(max(max(row) for row in image) > 0)
    t = Tracer.none()
    m, n = len(image), len(image[0])
    plane = t.plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    table = t.table("layers", [], ["a", "b", "c", "d"])
    sigmas = svd_compression.svd_compression(image, data["ranks"], Prng(data["seed"] + 1), plane, plane, table, t)
    expected = np.linalg.svd(np.array(image), compute_uv=False)
    # Power iteration may stop on a vector that still mixes two directions whose singular values are
    # nearly equal; its sigma is then between them. So each sigma is within the gap to its neighbours.
    for k, sigma in enumerate(sigmas):
        below = expected[k + 1] if k + 1 < len(expected) else 0.0
        assert below - 1e-6 * expected[0] <= sigma <= expected[max(0, k - 1)] + 1e-6 * expected[0]
    # The layers taken together never hold more than the image: sigma_1^2 + ... <= the energy.
    assert sum(s * s for s in sigmas) <= float(np.sum(np.array(image) ** 2)) * (1 + 1e-9)


def test_svd_lesson_inputs_report_eckart_young_errors():
    """The error after k layers is the share of energy in the singular values left over."""
    for name in ("smooth-hill", "house", "plus-sign", "noise"):
        data = json.loads((CATALOG / "mathematics/svd-compression/inputs" / f"{name}.json").read_text())
        image = np.array(image_of(data))
        t, out = recording()
        svd_compression.run(data, t)
        sigma = np.linalg.svd(image, compute_uv=False)
        total = float(np.sum(sigma**2))
        cells = {(e["r"], e["c"]): e["value"] for e in events(out) if e["op"] == "grid.set"}
        for k in range(1, 9):
            if (k - 1, 2) not in cells:
                break
            assert math.isclose(cells[(k - 1, 0)], sigma[k - 1], rel_tol=1e-6)
            left = float(np.sum(sigma[k:] ** 2))
            assert abs(cells[(k - 1, 2)] - 100 * math.sqrt(left / total)) < 1e-4
            assert cells[(k - 1, 3)] == k * (image.shape[0] + image.shape[1] + 1)


# -- Knuth-Plass line breaking -----------------------------------------------------------


def layouts(n: int):
    """Every way to break n words into lines: the index after the last word of each line."""
    for cuts in itertools.product((False, True), repeat=n - 1):
        yield [k + 1 for k in range(n - 1) if cuts[k]] + [n]


def reference_greedy(lengths: list[int], room: int) -> list[int]:
    breaks, used = [], -1
    for k, length in enumerate(lengths):
        if used >= 0 and used + 1 + length > room:
            breaks.append(k)
            used = length
        else:
            used = length if used < 0 else used + 1 + length
    return breaks + [len(lengths)]


@given(seeds)
@settings(deadline=None)
def test_knuth_plass_least_badness_is_the_best_of_every_layout(seed):
    data = paragraph(Prng(seed))
    words = data["text"].split(" ")[:12]
    lengths = [len(w) for w in words]
    room = data["width"]
    t = Tracer.none()
    array = t.labelled_array("words", lengths, words)
    best = t.table("best", ["a", "b"], ["start"] + words)
    chosen = knuth_plass.least_badness(array, best, words, lengths, room)
    fits = [b for b in layouts(len(words))
            if all(knuth_plass.line_width(lengths, s, e) <= room for s, e in zip([0] + b[:-1], b))]
    least = min(knuth_plass.total_badness(lengths, b, room) for b in fits)
    assert knuth_plass.total_badness(lengths, chosen, room) == least
    greedy = knuth_plass.first_fit(t.labelled_array("again", lengths, words), room)
    assert greedy == reference_greedy(lengths, room)
    assert least <= knuth_plass.total_badness(lengths, greedy, room)


# -- Seam carving ---------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_seam_carving_finds_the_cheapest_connected_seam(seed):
    data = carving_image(Prng(seed))
    image = data["image"]
    h, w = len(image), len(image[0])
    energies = [[seam_carving.energy(image, r, c) for c in range(w)] for r in range(h)]
    t = Tracer.none()
    cost = t.table("cost", [str(r) for r in range(h)], [str(c) for c in range(w)])
    seam = seam_carving.find_seam(energies, cost)
    assert all(abs(a - b) <= 1 for a, b in zip(seam, seam[1:]))
    cheapest = min(
        sum(energies[r][c] for r, c in enumerate(path))
        for path in itertools.product(range(w), repeat=h)
        if all(abs(a - b) <= 1 for a, b in zip(path, path[1:]))
    )
    assert sum(energies[r][c] for r, c in enumerate(seam)) == cheapest


@given(seeds)
@settings(deadline=None)
def test_seam_carving_removes_one_pixel_per_row_per_seam(seed):
    data = carving_image(Prng(seed))
    image = [row[:] for row in data["image"]]
    t = Tracer.none()
    w = len(image[0])
    spec = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}
    removed = seam_carving.seam_carving(image, data["seams"], t.plane("a", spec), t.plane("b", spec),
                                        t.table("c", ["0"] * len(image), ["0"] * w), t)
    for r, row in enumerate(image):
        assert len(row) == w - data["seams"]
        assert len(set(removed[r])) == data["seams"]
        assert row == [x for c, x in enumerate(data["image"][r]) if c not in removed[r]]


# -- Edge detection and the Hough transform -----------------------------------------------


@given(seeds)
@settings(deadline=None, max_examples=50)
def test_canny_filters_match_numpy_and_hysteresis_keeps_components_with_a_strong_pixel(seed):
    data = edge_image(Prng(seed))
    image = np.array(data["image"], dtype=float)
    h, w = image.shape
    blurred = np.array(edge_detection.filtered(data["image"], edge_detection.GAUSS, 16.0))
    expected = image.copy()
    kernel = np.array(edge_detection.GAUSS) / 16.0
    for r in range(1, h - 1):
        for c in range(1, w - 1):
            expected[r, c] = float(np.sum(image[r - 1:r + 2, c - 1:c + 2] * kernel))
    assert np.allclose(blurred, expected)
    gx = np.array(edge_detection.filtered(blurred.tolist(), edge_detection.SOBEL_X, 1.0))
    sobel_x = np.zeros_like(image)
    sobel_x[1:-1, 1:-1] = blurred[1:-1, 2:] * 2 - blurred[1:-1, :-2] * 2 + blurred[:-2, 2:] - blurred[:-2, :-2] \
        + blurred[2:, 2:] - blurred[2:, :-2]
    assert np.allclose(gx, sobel_x)

    gy = np.array(edge_detection.filtered(blurred.tolist(), edge_detection.SOBEL_Y, 1.0))
    magnitude = np.sqrt(gx**2 + gy**2)
    thinned = edge_detection.thin(magnitude.tolist(), gx.tolist(), gy.tolist())
    low, high = data["low"], data["high"]
    t = Tracer.none()
    plane = t.plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    kept = set(edge_detection.hysteresis(plane, thinned, low, high, t))
    # Reference: label the 8-connected groups of candidate pixels; keep the groups holding a strong pixel.
    candidates = {(r, c) for r in range(h) for c in range(w) if thinned[r][c] >= low}
    expected_kept: set = set()
    seen: set = set()
    for start in sorted(candidates):
        if start in seen:
            continue
        group, queue = [], deque([start])
        seen.add(start)
        while queue:
            r, c = queue.popleft()
            group.append((r, c))
            for dr in (-1, 0, 1):
                for dc in (-1, 0, 1):
                    q = (r + dr, c + dc)
                    if q in candidates and q not in seen:
                        seen.add(q)
                        queue.append(q)
        if any(thinned[r][c] >= high for r, c in group):
            expected_kept.update(group)
    assert kept == expected_kept


@given(seeds)
@settings(deadline=None, max_examples=50)
def test_hough_votes_count_the_edge_pixels_on_each_line(seed):
    data = edge_image(Prng(seed))
    h, w = len(data["image"]), len(data["image"][0])
    prng = Prng(seed)
    edges = sorted({(prng.next_int(h), prng.next_int(w)) for _ in range(1 + prng.next_int(20))})
    t = Tracer.none()
    acc = edge_detection.hough(t.plane("v", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}), edges, h, w, t)
    for k in range(edge_detection.ANGLES):
        theta = math.radians(k * edge_detection.STEP)
        assert sum(acc[k]) == len(edges)
        for r, c in edges:
            rho = c * math.cos(theta) + (h - 1 - r) * math.sin(theta)
            if abs(rho - math.floor(rho) - 0.5) > 1e-9:  # away from a bin boundary, the bin is certain
                assert acc[k][math.floor(rho + 0.5) + w - 1] >= 1


# -- Dithering -------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_dithering_methods(seed):
    data = dither_image(Prng(seed))
    grey = np.array(data["image"], dtype=float) / data["levels"]
    h, w = grey.shape
    assert floyd_steinberg_dithering.threshold(grey.tolist()) == (grey >= 0.5).astype(float).tolist()
    bayer = np.tile(np.array(floyd_steinberg_dithering.BAYER), (h // 4 + 1, w // 4 + 1))[:h, :w]
    assert floyd_steinberg_dithering.ordered(grey.tolist()) == (grey > (bayer + 0.5) / 16).astype(float).tolist()

    t = Tracer.none()
    buffer = t.grid("buffer", {"values": grey.tolist()})
    shown = [[0.0] * w for _ in range(h)]
    out = np.array(floyd_steinberg_dithering.diffuse(buffer, t, h, w, shown, lambda: None))
    assert set(np.unique(out)) <= {0.0, 1.0}
    # Error diffusion keeps the total grey, except for errors pushed off the image: each pixel's error
    # is at most one half, and only pixels in the last row or the first or last column lose any.
    edge = w + 2 * (h - 1) if h > 1 else w
    assert abs(out.sum() - grey.sum()) <= 0.5 * edge + 1e-9


# -- Collision detection ---------------------------------------------------------------------


def side(o, a, b, slack: float = 0.0) -> int:
    """Which side of the line o -> a the point b is on: 1 left, -1 right, 0 on it (within slack)."""
    v = (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    return (v > slack) - (v < -slack)


def on_segment(p, a, b) -> bool:
    return side(a, b, p) == 0 and min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])


def inside(p, poly, strict: bool, slack: float = 0.0) -> bool:
    """Whether p is inside the counterclockwise convex polygon (strictly, or including the boundary)."""
    sides = [side(poly[i], poly[(i + 1) % len(poly)], p, slack) for i in range(len(poly))]
    return all(s > 0 for s in sides) if strict else all(s >= 0 for s in sides)


def meet(a, b) -> bool:
    """Whether two closed convex polygons share a point: a corner of one in the other, or two edges crossing."""
    if any(inside(p, b, False) for p in a) or any(inside(p, a, False) for p in b):
        return True
    for i in range(len(a)):
        p, q = a[i], a[(i + 1) % len(a)]
        for j in range(len(b)):
            r, s = b[j], b[(j + 1) % len(b)]
            if side(p, q, r) * side(p, q, s) < 0 and side(r, s, p) * side(r, s, q) < 0:
                return True
            if on_segment(r, p, q) or on_segment(s, p, q) or on_segment(p, r, s) or on_segment(q, r, s):
                return True
    return False


@given(seeds)
@settings(deadline=None)
def test_sat_and_gjk_agree_with_an_exact_test(seed):
    data = polygon_pair(Prng(seed))
    a = [tuple(map(float, p)) for p in data["a"]]
    b = [tuple(map(float, p)) for p in data["b"]]
    expected = meet(a, b)
    t = Tracer.none()
    plane = t.plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    push = collision_detection.sat(a, b, plane, t.table("axes", [], ["a", "b", "c", "d", "e"]), 1.0, t)
    assert (push is not None) == expected
    assert collision_detection.gjk(a, b, plane, t) == expected
    if push is not None and push != (0.0, 0.0):
        # After the push the shapes no longer overlap: some axis has no positive overlap.
        moved = [(x + push[0], y + push[1]) for x, y in b]
        assert not any(inside(p, a, True, 1e-9) for p in moved)
        assert not any(inside(p, moved, True, 1e-9) for p in a)
        again = collision_detection.sat(a, moved, plane, t.table("again", [], ["a", "b", "c", "d", "e"]), 1.0, t)
        assert again is None or collision_detection.dot(again, again) < 1e-12


# -- Flow fields and the funnel ----------------------------------------------------------------


def bfs(cells: list[str], start: tuple[int, int]) -> dict:
    rows, cols = len(cells), len(cells[0])
    dist = {start: 0}
    queue = deque([start])
    while queue:
        r, c = queue.popleft()
        for nr, nc in ((r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)):
            if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] != "#" and (nr, nc) not in dist:
                dist[(nr, nc)] = dist[(r, c)] + 1
                queue.append((nr, nc))
    return dist


@given(seeds)
@settings(deadline=None)
def test_flow_field_leads_every_agent_to_the_goal_by_a_shortest_path(seed):
    cells = crowd_map(Prng(seed))["map"]
    rows, cols = len(cells), len(cells[0])
    goal = next((r, c) for r in range(rows) for c in range(cols) if cells[r][c] == "G")
    t = Tracer.none()
    cost = t.grid("cost", {"cells": cells})
    dist = flow_field_pathfinding.distances(cells, goal, cost)
    reference = bfs(cells, goal)
    for r in range(rows):
        for c in range(cols):
            assert dist[r][c] == reference.get((r, c), -1)
    arrow = flow_field_pathfinding.flow(dist, cost)
    for (r, c), d in reference.items():
        steps = 0
        while (r, c) != goal:
            dr, dc = flow_field_pathfinding.STEPS[arrow[r][c]]
            r, c = r + dr, c + dc
            steps += 1
        assert steps == d
        if d > 0:  # A* finds the goal, and has to look at least at every cell on a shortest path
            assert flow_field_pathfinding.a_star(cells, (r, c), goal) >= 1


def in_corridor(x: float, y: float, route: list[tuple[int, int]], rows: int) -> bool:
    return any(abs(x - c) <= 0.5 + 1e-9 and abs(y - (rows - 1 - r)) <= 0.5 + 1e-9 for r, c in route)


@given(seeds)
@settings(deadline=None)
def test_funnel_path_stays_in_the_corridor_and_is_no_longer_than_the_cells(seed):
    cells = crowd_map(Prng(seed))["map"]
    rows, cols = len(cells), len(cells[0])
    goal = next((r, c) for r in range(rows) for c in range(cols) if cells[r][c] == "G")
    start = next((r, c) for r in range(rows) for c in range(cols) if cells[r][c] == "A")
    t = Tracer.none()
    cost = t.grid("cost", {"cells": cells})
    dist = flow_field_pathfinding.distances(cells, goal, cost)
    assume(dist[start[0]][start[1]] > 0)
    arrow = flow_field_pathfinding.flow(dist, cost)
    route = [start]
    while route[-1] != goal:
        r, c = route[-1]
        dr, dc = flow_field_pathfinding.STEPS[arrow[r][c]]
        route.append((r + dr, c + dc))
    plane = t.plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1})
    corners = flow_field_pathfinding.funnel(flow_field_pathfinding.portals(route, rows), plane, t)
    assert corners[0] == (float(start[1]), float(rows - 1 - start[0]))
    assert corners[-1] == (float(goal[1]), float(rows - 1 - goal[0]))
    for (x0, y0), (x1, y1) in zip(corners, corners[1:]):
        for k in range(101):
            f = k / 100
            assert in_corridor(x0 + (x1 - x0) * f, y0 + (y1 - y0) * f, route, rows)
    straight = math.dist(corners[0], corners[-1])
    assert straight - 1e-9 <= flow_field_pathfinding.length(corners) <= len(route) - 1 + 1e-9
