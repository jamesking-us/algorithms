from algoviz import Prng

from . import generator

UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}


def random_hills(prng: Prng) -> list[list[float]]:
    """One to four hills at random places, with heights and widths that keep them distinct."""
    return [
        [prng.next_double(), prng.next_double(), 0.3 + 0.7 * prng.next_double(), 0.06 + 0.14 * prng.next_double()]
        for _ in range(1 + prng.next_int(4))
    ]


@generator("optimization/genetic-algorithm")
def landscape_and_settings(prng: Prng) -> dict:
    """Small populations and few generations: enough for selection, crossover, mutation and clamping at the edges."""
    return {
        "plane": UNIT_SQUARE,
        "hills": random_hills(prng),
        "population": 2 + prng.next_int(7),
        "generations": prng.next_int(5),
        "mutation_rate": [0.0, 0.3, 1.0][prng.next_int(3)],
        "mutation_spread": [0.05, 0.5][prng.next_int(2)],
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/hill-climbing")
def climb_and_restarts(prng: Prng) -> dict:
    """Starts anywhere, sometimes on an edge, with steps coarse enough that neighbours fall off the map."""
    return {
        "plane": UNIT_SQUARE,
        "hills": random_hills(prng),
        "start": [
            [0.0, 1.0, prng.next_double(), prng.next_double()][prng.next_int(4)],
            [0.0, 1.0, prng.next_double(), prng.next_double()][prng.next_int(4)],
        ],
        "step": [0.05, 0.11, 0.3][prng.next_int(3)],
        "directions": [4, 8][prng.next_int(2)],
        "restarts": prng.next_int(3),
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/gradient-descent")
def bowl_and_rate(prng: Prng) -> dict:
    """Round and long bowls, some centred off the map, with rates from crawling to diverging and few steps."""
    return {
        "plane": {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2},
        "bowl": [
            5.0 * prng.next_double() - 2.5, 5.0 * prng.next_double() - 2.5,
            0.1 + 2.9 * prng.next_double(), 0.1 + 2.9 * prng.next_double(),
        ],
        "start": [4.0 * prng.next_double() - 2.0, 4.0 * prng.next_double() - 2.0],
        "rate": [0.01, 0.1, 0.3, 0.6, 1.2][prng.next_int(5)],
        "tolerance": [0.01, 0.5][prng.next_int(2)],
        "max_steps": prng.next_int(26),
    }


@generator("optimization/simulated-annealing")
def walk_and_schedule(prng: Prng) -> dict:
    """Short walks, cold, warm and hot, with strides long enough that some proposals are held at the edge."""
    return {
        "plane": UNIT_SQUARE,
        "hills": random_hills(prng),
        "start": [prng.next_double(), prng.next_double()],
        "spread": [0.05, 0.2, 0.8][prng.next_int(3)],
        "temperature": [0.01, 0.3, 2.0][prng.next_int(3)],
        "cooling": [0.5, 0.9, 1.0][prng.next_int(3)],
        "steps": prng.next_int(31),
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/particle-swarm")
def swarm_and_pulls(prng: Prng) -> dict:
    """Small swarms, down to a single particle, with pulls from none to violent so particles hit the edges."""
    return {
        "plane": UNIT_SQUARE,
        "hills": random_hills(prng),
        "particles": 1 + prng.next_int(8),
        "iterations": prng.next_int(9),
        "inertia": [0.0, 0.7, 1.1][prng.next_int(3)],
        "cognitive": [0.0, 1.5, 2.5][prng.next_int(3)],
        "social": [0.0, 1.5, 2.5][prng.next_int(3)],
        "seed": prng.next_int(1_000_000),
    }


@generator("optimization/two-opt")
def cities_in_given_order(prng: Prng) -> dict:
    """1 to 9 cities on a grid, toured in the order generated. Coarse grids give ties and shared places."""
    size = [2, 5, 10][prng.next_int(3)]
    step = [1, 1, 10][prng.next_int(3)]  # one time in three the coordinates are tenths
    cities = []
    for _ in range(1 + prng.next_int(9)):
        cities.append([prng.next_int(size * step + 1) / step, prng.next_int(size * step + 1) / step])
    return {"plane": {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}, "cities": cities}
