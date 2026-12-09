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


@generator("optimization/two-opt")
def cities_in_given_order(prng: Prng) -> dict:
    """1 to 9 cities on a grid, toured in the order generated. Coarse grids give ties and shared places."""
    size = [2, 5, 10][prng.next_int(3)]
    step = [1, 1, 10][prng.next_int(3)]  # one time in three the coordinates are tenths
    cities = []
    for _ in range(1 + prng.next_int(9)):
        cities.append([prng.next_int(size * step + 1) / step, prng.next_int(size * step + 1) / step])
    return {"plane": {"x_min": 0, "x_max": size, "y_min": 0, "y_max": size}, "cities": cities}
