from algoviz import Prng

from . import generator

BOWL_PLANE = {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2}
UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}
SLICE = {"x_min": 0, "x_max": 1.05, "y_min": -1.2, "y_max": 1.2}


def lattice(prng: Prng, low: float, high: float) -> float:
    """A number on a lattice of sixteenths, so that sums and differences stay ordinary numbers."""
    steps = int((high - low) * 16)
    return low + prng.next_int(steps + 1) / 16


def surface(prng: Prng) -> list[float]:
    """[cx, cy, a, b, c, bend]: a tilted bowl (4ab > c²), sometimes with its floor bent into a curved valley."""
    a = 0.25 + lattice(prng, 0, 2.75)
    b = 0.25 + lattice(prng, 0, 2.75)
    # c = share · 2·sqrt(ab) with |share| < 1, written without a square root: c² = share² · 4ab.
    share = (prng.next_int(15) - 7) / 8
    c = share * 2.0 * min(a, b)  # |c| < 2·min(a, b) ≤ 2·sqrt(ab)
    bend = [0.0, 0.0, 1.0, 5.0, 20.0][prng.next_int(5)]
    return [lattice(prng, -1.5, 1.5), lattice(prng, -1.5, 1.5), a, b, c, bend]


@generator("optimization/nelder-mead")
def triangle_on_surface(prng: Prng) -> dict:
    """Bowls and curved valleys; small, large and flat starting triangles; tolerances that stop early or late."""
    start = [[lattice(prng, -2, 2), lattice(prng, -1, 3)] for _ in range(3)]
    if prng.next_int(5) == 0:
        start[2] = list(start[0])  # a flat triangle: two corners in one place
    return {
        "plane": {"x_min": -2, "x_max": 2, "y_min": -1, "y_max": 3},
        "surface": surface(prng),
        "start": start,
        "tolerance": [1e-6, 0.001, 0.1, 10.0][prng.next_int(4)],
        "max_iterations": prng.next_int(31),
    }


@generator("optimization/tabu-search")
def graph_and_tenure(prng: Prng) -> dict:
    """Two to seven nodes, sparse to complete, tenures from none to longer than the graph is big."""
    n = 2 + prng.next_int(6)
    density = prng.next_int(4)  # out of 3
    edges = []
    for u in range(n):
        for v in range(u + 1, n):
            if prng.next_int(3) < density:
                edges.append([u, v, 1 + prng.next_int(9)])
    prng.shuffle(edges)
    nodes = [{"label": "ABCDEFG"[k], "x": lattice(prng, 0, 1), "y": lattice(prng, 0, 1)} for k in range(n)]
    return {
        "graph": {"directed": False, "nodes": nodes, "edges": edges},
        "start": [prng.next_int(2) for _ in range(n)],
        "tenure": prng.next_int(8),
        "iterations": prng.next_int(16),
    }


@generator("optimization/branch-and-bound")
def knapsack(prng: Prng) -> dict:
    """One to six items with equal ratios, items heavier than the knapsack, and capacities from 0 up."""
    count = 1 + prng.next_int(6)
    items = [{"label": "ABCDEF"[k], "weight": 1 + prng.next_int(9), "value": 1 + prng.next_int(30)} for k in range(count)]
    if prng.next_int(4) == 0:
        for item in items:
            item["value"] = 3 * item["weight"]  # every ratio the same
    return {"items": items, "capacity": prng.next_int(31)}


@generator("optimization/golden-section-search")
def polynomial_and_bracket(prng: Prng) -> dict:
    """Polynomials of degree 0 to 4, unimodal or not, brackets wide and narrow, tolerances that stop at once."""
    degree = prng.next_int(5)
    coefficients = [lattice(prng, -3, 3) for _ in range(degree + 1)]
    low = lattice(prng, -3, 1)
    high = low + 1 / 16 + lattice(prng, 0, 4)
    return {
        "plane": {"x_min": low, "x_max": high, "y_min": -10, "y_max": 10},
        "coefficients": coefficients,
        "bracket": [low, high],
        "tolerance": [1e-6, 0.01, 0.5, 100.0][prng.next_int(4)],
        "max_steps": prng.next_int(26),
    }


@generator("optimization/coordinate-descent")
def bowl_and_rate(prng: Prng) -> dict:
    """Aligned and tilted bowls, some centred off the map, with gradient rates from crawling to diverging."""
    shape = surface(prng)
    return {
        "plane": BOWL_PLANE,
        "bowl": [lattice(prng, -2.5, 2.5), lattice(prng, -2.5, 2.5), shape[2], shape[3], shape[4]],
        "start": [lattice(prng, -2, 2), lattice(prng, -2, 2)],
        "rate": [0.05, 0.2, 0.4, 0.8][prng.next_int(4)],
        "tolerance": [0.001, 0.01, 0.5][prng.next_int(3)],
        "max_steps": prng.next_int(31),
    }


@generator("optimization/stochastic-gradient-descent")
def points_and_batches(prng: Prng) -> dict:
    """Two to twelve points, batches from one to all of them (and more), steady and falling rates."""
    n = 2 + prng.next_int(11)
    points = [[lattice(prng, 0, 1), lattice(prng, -0.5, 3.5)] for _ in range(n)]
    return {
        "plane": {"x_min": 0, "x_max": 1, "y_min": -0.5, "y_max": 3.5},
        "points": points,
        "rate": [0.05, 0.3, 0.6][prng.next_int(3)],
        "decay": [0.0, 0.5, 2.0][prng.next_int(3)],
        "batch_size": 1 + prng.next_int(n + 1),
        "epochs": prng.next_int(7),
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/conjugate-gradient")
def system(prng: Prng) -> dict:
    """Round, stretched and tilted symmetric positive definite matrices, starts on and off the axes."""
    a11 = 0.5 + lattice(prng, 0, 3.5)
    a22 = 0.5 + lattice(prng, 0, 3.5)
    a12 = (prng.next_int(15) - 7) / 8 * min(a11, a22)  # a12² < a11·a22 keeps the matrix positive definite
    return {
        "plane": BOWL_PLANE,
        "matrix": [[a11, a12], [a12, a22]],
        "rhs": [lattice(prng, -2, 2), lattice(prng, -2, 2)],
        "start": [lattice(prng, -2, 2), lattice(prng, -2, 2)],
        "tolerance": [0.001, 0.01, 0.5][prng.next_int(3)],
        "max_steps": prng.next_int(31),
    }


@generator("optimization/backtracking-line-search")
def surface_and_condition(prng: Prng) -> dict:
    """Bowls and curved valleys, first steps from tiny to far too long, lenient and strict conditions."""
    return {
        "plane": {"x_min": -2, "x_max": 2, "y_min": -1, "y_max": 3},
        "slice": SLICE,
        "surface": surface(prng),
        "start": [lattice(prng, -2, 2), lattice(prng, -1, 3)],
        "first_step": [0.05, 0.5, 1.0, 4.0][prng.next_int(4)],
        "sufficient": [0.0001, 0.3, 0.9][prng.next_int(3)],
        "tolerance": [0.01, 0.1, 5.0][prng.next_int(3)],
        "max_steps": prng.next_int(9),
    }


@generator("optimization/cross-entropy-method")
def population_and_elite(prng: Prng) -> dict:
    """One to three hills, populations from two samples, elites from one to all, spreads tiny to wide."""
    hills = [[lattice(prng, 0, 1), lattice(prng, 0, 1), 0.2 + lattice(prng, 0, 1), 0.05 + lattice(prng, 0, 0.25)]
             for _ in range(1 + prng.next_int(3))]
    samples = 2 + prng.next_int(11)
    return {
        "plane": UNIT_SQUARE,
        "hills": hills,
        "mean": [lattice(prng, 0, 1), lattice(prng, 0, 1)],
        "spread": [[0.01, 0.1, 0.3][prng.next_int(3)], [0.01, 0.1, 0.3][prng.next_int(3)]],
        "samples": samples,
        "elite": 1 + prng.next_int(samples),
        "smoothing": [0.3, 0.7, 1.0][prng.next_int(3)],
        "generations": prng.next_int(6),
        "seed": prng.next_int(1_000_000),
    }
