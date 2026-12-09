from algoviz import Prng

from . import generator

UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}
BOWL_PLANE = {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2}


def lattice(prng: Prng, low: float, high: float) -> float:
    """A coordinate on a lattice of sixteenths, so that sums and differences stay ordinary numbers."""
    steps = int((high - low) * 16)
    return low + prng.next_int(steps + 1) / 16


@generator("optimization/momentum-and-adam")
def surface_and_rates(prng: Prng) -> dict:
    """Bowls and saddles, some centred off the map, with rates from crawling to diverging and few steps."""
    if prng.next_int(3) == 0:
        # A saddle: the ridge runs along x, with a trough on either side.
        surface = [
            lattice(prng, -1, 1), lattice(prng, -1, 1), 0.1 + prng.next_double(), -0.2 - prng.next_double(), 0.25,
        ]
    else:
        surface = [lattice(prng, -2.5, 2.5), lattice(prng, -2.5, 2.5), 0.1 + 2.9 * prng.next_double(),
                   0.1 + 2.9 * prng.next_double(), 0.0]
    return {
        "plane": BOWL_PLANE,
        "surface": surface,
        "start": [lattice(prng, -2, 2), lattice(prng, -2, 2)],
        "rate": [0.01, 0.1, 0.3, 0.6, 1.2][prng.next_int(5)],
        "momentum": [0.0, 0.5, 0.9, 0.95][prng.next_int(4)],
        "adam_rate": [0.01, 0.1, 0.5][prng.next_int(3)],
        "beta1": [0.0, 0.5, 0.9][prng.next_int(3)],
        "beta2": [0.9, 0.999][prng.next_int(2)],
        "epsilon": 1e-8,
        "tolerance": [0.01, 0.5][prng.next_int(2)],
        "max_steps": prng.next_int(21),
    }


@generator("optimization/ant-colony")
def cities_and_colony(prng: Prng) -> dict:
    """Three to seven cities in different places, small colonies, and exponents from 0 (ignored) to 3."""
    places: list[list[float]] = []
    count = 3 + prng.next_int(5)
    while len(places) < count:
        place = [lattice(prng, 0, 1), lattice(prng, 0, 1)]
        if place not in places:
            places.append(place)
    return {
        "plane": UNIT_SQUARE,
        "cities": [{"label": "ABCDEFG"[k], "x": x, "y": y} for k, (x, y) in enumerate(places)],
        "ants": 1 + prng.next_int(4),
        "iterations": 1 + prng.next_int(4),
        "alpha": prng.next_int(4),
        "beta": prng.next_int(4),
        "evaporation": [0.1, 0.5, 0.9, 1.0][prng.next_int(4)],
        "deposit": [0.5, 1.0, 4.0][prng.next_int(3)],
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/differential-evolution")
def population_and_settings(prng: Prng) -> dict:
    """Populations from the smallest allowed, weights that throw trials off the map, every kind of crossover."""
    return {
        "plane": BOWL_PLANE,
        "surface": [
            lattice(prng, -2.5, 2.5), lattice(prng, -2.5, 2.5), 0.1 + prng.next_double(), 0.1 + prng.next_double(),
            [0.0, 0.5, 1.5][prng.next_int(3)], [3.0, 6.0][prng.next_int(2)],
        ],
        "population": 4 + prng.next_int(5),
        "generations": prng.next_int(6),
        "weight": [0.3, 0.7, 1.5][prng.next_int(3)],
        "crossover": [0.0, 0.5, 0.9, 1.0][prng.next_int(4)],
        "detailed_generations": [0, 1, 2, 10][prng.next_int(4)],
        "seed": prng.next_int(1_000_000),
    }


@generator("dynamic-programming/held-karp-tsp")
def complete_graph(prng: Prng) -> dict:
    """Two to six cities with a road between every pair; half the time the two directions differ."""
    count = 2 + prng.next_int(5)
    directed = prng.next_int(2) == 0
    edges = []
    for u in range(count):
        for v in range(count) if directed else range(u + 1, count):
            if u != v:
                edges.append([u, v, 1 + prng.next_int(20)])
    prng.shuffle(edges)
    nodes = [{"label": "ABCDEF"[k]} for k in range(count)]
    return {"graph": {"directed": directed, "nodes": nodes, "edges": edges}}
