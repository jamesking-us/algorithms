from algoviz import Prng

from . import generator


def lattice(prng: Prng, low: float, high: float, steps_per_unit: int = 16) -> float:
    """A number on a lattice of 1/steps_per_unit, so that sums and differences stay exact."""
    steps = int((high - low) * steps_per_unit)
    return low + prng.next_int(steps + 1) / steps_per_unit


def square(size: int) -> dict:
    return {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}


def distinct_points(prng: Prng, count: int, size: int) -> list[list[int]]:
    """Distinct points with whole-number coordinates in 0..size."""
    points: list[list[int]] = []
    while len(points) < count:
        point = [prng.next_int(size + 1), prng.next_int(size + 1)]
        if point not in points:
            points.append(point)
    return points


@generator("geometry/chans-algorithm")
def chan_cloud(prng: Prng) -> dict:
    """1 to 30 distinct points on a small grid, so that collinear points and ties are common; sometimes halved."""
    size = [2, 4, 7, 12][prng.next_int(4)]
    count = 1 + prng.next_int(min(30, (size + 1) * (size + 1)))
    points = distinct_points(prng, count, size)
    if prng.next_int(6) == 0:  # everything on one line
        xs: list[int] = []
        for x, _ in points:
            if x not in xs:
                xs.append(x)
        slope = prng.next_int(3)
        points = [[x, slope * x] for x in xs]
    if prng.next_int(4) == 0:
        points = [[x / 2, y / 2] for x, y in points]
    return {"plane": square(2 * size), "points": points}


@generator("geometry/half-plane-intersection")
def half_planes(prng: Prng) -> dict:
    """0 to 7 directed lines through grid points: parallel, facing, redundant and empty cases all occur."""
    size = [4, 8, 20][prng.next_int(3)]
    lines = []
    for _ in range(prng.next_int(8)):
        x0, y0 = prng.next_int(size + 1), prng.next_int(size + 1)
        x1, y1 = x0, y0
        while (x1, y1) == (x0, y0):
            x1, y1 = prng.next_int(size + 1), prng.next_int(size + 1)
        lines.append([x0, y0, x1, y1])
    return {"plane": square(size), "lines": lines}


@generator("geometry/wu-line")
def wu_lines(prng: Prng) -> dict:
    """Small canvases with one to three lines of every slope, including single points and lines that cross."""
    width, height = 1 + prng.next_int(14), 1 + prng.next_int(10)
    lines = [[prng.next_int(width), prng.next_int(height), prng.next_int(width), prng.next_int(height)]
             for _ in range(1 + prng.next_int(3))]
    return {"width": width, "height": height, "lines": lines}


@generator("geometry/catmull-rom-spline")
def spline_points(prng: Prng) -> dict:
    """Two to six control points on a lattice of halves, sometimes repeated, with one to three choices of alpha."""
    points = [[prng.next_int(41) / 2, prng.next_int(41) / 2] for _ in range(2 + prng.next_int(5))]
    if prng.next_int(5) == 0:
        k = prng.next_int(len(points) - 1)
        points[k + 1] = list(points[k])
    alphas = []
    for alpha in (0.0, 0.5, 1.0):
        if prng.next_int(2) == 0:
            alphas.append(alpha)
    if not alphas:
        alphas = [[0.0, 0.5, 1.0][prng.next_int(3)]]
    return {"plane": square(20), "points": points, "alphas": alphas, "steps": 1 + prng.next_int(6)}


@generator("geometry/z-buffer")
def triangles(prng: Prng) -> dict:
    """One to three triangles with corners on the pixel grid, either orientation, some flat or edge-on, some tied in depth."""
    width, height = 1 + prng.next_int(10), 1 + prng.next_int(8)
    shapes = []
    for _ in range(1 + prng.next_int(3)):
        shapes.append([[prng.next_int(width + 1), prng.next_int(height + 1), prng.next_int(12)] for _ in range(3)])
    return {"width": width, "height": height, "far": 10, "triangles": shapes}


@generator("optimization/newton-optimization")
def newton_surface(prng: Prng) -> dict:
    """Double wells, curved valleys and bowls, pure and damped, from anywhere on the map, with few steps."""
    surface = [[0.0, 1.0][prng.next_int(2)], [0.0, 1.0][prng.next_int(2)], [0.5, 1.0, 10.0][prng.next_int(3)],
               [0.0, 0.5, 1.0][prng.next_int(3)]]
    if surface[0] == 0.0 and surface[1] == 0.0:
        surface[1] = 1.0  # without either term f is flat along the valley floor
    return {
        "plane": {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2},
        "surface": surface,
        "start": [lattice(prng, -2, 2), lattice(prng, -2, 2)],
        "damped": prng.next_int(2) == 0,
        "rate": [0.01, 0.05, 0.2][prng.next_int(3)],
        "tolerance": [1e-6, 1e-2, 1.0][prng.next_int(3)],
        "max_steps": prng.next_int(16),
    }


@generator("optimization/bfgs")
def bfgs_surface(prng: Prng) -> dict:
    """Bananas and bowls of several steepnesses, starts anywhere on the map, few steps."""
    return {
        "plane": {"x_min": -2, "x_max": 2, "y_min": -1, "y_max": 3},
        "surface": [[0.0, 1.0, 10.0, 100.0][prng.next_int(4)], [0.0, 0.5, 1.0][prng.next_int(3)]],
        "start": [lattice(prng, -2, 2), lattice(prng, -1, 3)],
        "tolerance": [1e-5, 1e-2, 1.0][prng.next_int(3)],
        "max_steps": prng.next_int(21),
    }


@generator("optimization/evolution-strategy")
def es_run(prng: Prng) -> dict:
    """Bowls and valleys, tiny to huge first steps, with and without adaptation, short runs."""
    return {
        "plane": {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3},
        "surface": [lattice(prng, -2, 2), lattice(prng, -2, 2), [1.0, 4.0, 8.0][prng.next_int(3)],
                    [0.0, 0.0, 1.0][prng.next_int(3)]],
        "start": [lattice(prng, -3, 3), lattice(prng, -3, 3)],
        "sigma": [0.01, 0.3, 3.0][prng.next_int(3)],
        "grow": [1.0, 1.5, 2.0][prng.next_int(3)],
        "generations": prng.next_int(21),
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/lagrange-multipliers")
def constrained(prng: Prng) -> dict:
    """Round and stretched objectives on circles and lines, starts near and far, a few Newton steps."""
    if prng.next_int(2) == 0:
        constraint = [1.0, lattice(prng, -1, 1, 4), lattice(prng, -1, 1, 4), [0.5, 1.0, 2.0][prng.next_int(3)]]
    else:
        u, v = 0, 0
        while u == 0 and v == 0:
            u, v = prng.next_int(5) - 2, prng.next_int(5) - 2
        constraint = [0.0, float(u), float(v), lattice(prng, -1, 1, 4)]
    return {
        "plane": {"x_min": -2.5, "x_max": 2.5, "y_min": -2.5, "y_max": 2.5},
        "objective": [lattice(prng, -2, 2, 4), lattice(prng, -2, 2, 4), [0.5, 1.0, 2.0, 4.0][prng.next_int(4)]],
        "constraint": constraint,
        "start": [lattice(prng, -2, 2, 4), lattice(prng, -2, 2, 4)],
        "tolerance": [1e-9, 1e-3][prng.next_int(2)],
        "max_steps": prng.next_int(9),
    }
