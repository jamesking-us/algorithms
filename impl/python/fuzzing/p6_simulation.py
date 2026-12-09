from algoviz import Prng

from . import generator


@generator("simulation/forest-fire-model")
def forest(prng: Prng) -> dict:
    """Forests from 1 by 1 up, any density, sometimes with fires lit, with or without growth and lightning (both
    off lets the fire run out and the run stop early)."""
    rows, cols = 1 + prng.next_int(8), 1 + prng.next_int(8)
    fires = [[prng.next_int(rows), prng.next_int(cols)] for _ in range(prng.next_int(3))]
    grow, lightning = [(0.0, 0.0), (0.05, 0.0), (0.1, 0.01), (0.0, 0.05), (0.3, 0.2)][prng.next_int(5)]
    return {"rows": rows, "cols": cols, "density": prng.next_int(101), "fires": fires, "grow": grow,
            "lightning": lightning, "generations": prng.next_int(25), "seed": prng.next_int(1_000_000)}


@generator("simulation/schelling-segregation")
def town(prng: Prng) -> dict:
    """Towns from 1 by 1 up, always with at least one empty cell, groups of any size (one may be empty), and any
    preference from 0% (everyone content) to 100%."""
    n = 1 + prng.next_int(7)
    blue = prng.next_int(n * n)
    orange = prng.next_int(n * n - blue)
    return {"size": n, "blue": blue, "orange": orange, "similar": [0, 25, 30, 50, 67, 80, 100][prng.next_int(7)],
            "rounds": prng.next_int(6), "seed": prng.next_int(1_000_000)}


@generator("simulation/sir-epidemic")
def outbreak(prng: Prng) -> dict:
    """Grids from 1 by 1 up, random or neighbour contacts, R0 from below 1 to 6, any share vaccinated, one to
    three cases (possibly the same person twice)."""
    n = 1 + prng.next_int(7)
    infected = [[prng.next_int(n), prng.next_int(n)] for _ in range(1 + prng.next_int(3))]
    return {"size": n, "mixing": ["random", "neighbours"][prng.next_int(2)],
            "r0": [0.5, 0.8, 1.5, 3.0, 6.0][prng.next_int(5)], "gamma": [0.1, 0.2, 0.5, 1.0][prng.next_int(4)],
            "vaccinated": prng.next_int(101), "infected": infected, "days": prng.next_int(25),
            "seed": prng.next_int(1_000_000)}


@generator("simulation/predator-prey")
def populations(prng: Prng) -> dict:
    """Rates between 0.25 and 1.5 (and 0.025 to 0.1 for the meetings), positive starts and steps small enough that
    the numbers stay finite, Euler sometimes beside RK4 (it may dip below zero, where V is not shown)."""
    return {"alpha": 0.25 * (1 + prng.next_int(6)), "beta": 0.025 * (1 + prng.next_int(4)),
            "gamma": 0.25 * (1 + prng.next_int(6)), "delta": 0.025 * (1 + prng.next_int(4)),
            "prey": 1.0 + prng.next_int(30), "predators": 1.0 + prng.next_int(15),
            "step": [0.05, 0.1][prng.next_int(2)], "steps": prng.next_int(40), "euler": prng.next_int(2) == 0,
            "plane": {"x_min": 0, "x_max": 80, "y_min": 0, "y_max": 50}}


@generator("simulation/marching-squares")
def sampled_field(prng: Prng) -> dict:
    """Corner grids from 2 by 2 (one cell) to 8 by 8, not necessarily square, values 0 to 9 and a level halfway
    between two whole numbers, so that saddle cells of both kinds turn up."""
    rows, cols = 2 + prng.next_int(7), 2 + prng.next_int(7)
    values = [[prng.next_int(10) for _ in range(cols)] for _ in range(rows)]
    return {"values": values, "level": prng.next_int(10) + 0.5}


@generator("simulation/diamond-square")
def heightmap(prng: Prng) -> dict:
    """Grids of 2, 3, 5, 9 and 17 points a side (2 has no pass at all), any corners, roughness from 0 to 1."""
    return {"size": [2, 3, 5, 9, 17][prng.next_int(5)], "corners": [prng.next_int(11) - 5 for _ in range(4)],
            "amplitude": [0.0, 1.0, 4.0][prng.next_int(3)], "roughness": [0.0, 0.3, 0.5, 1.0][prng.next_int(4)],
            "seed": prng.next_int(1_000_000)}


@generator("simulation/worley-noise")
def features(prng: Prng) -> dict:
    """Planes from 1 to 6 units a side with 1 to 10 features, either metric and either pattern (F2 - F1 with a
    single feature is 0 everywhere)."""
    return {"size": 1 + prng.next_int(6), "features": 1 + prng.next_int(10),
            "metric": ["euclidean", "manhattan"][prng.next_int(2)], "pattern": ["F1", "F2-F1"][prng.next_int(2)],
            "seed": prng.next_int(1_000_000)}


@generator("simulation/gray-scott")
def reaction(prng: Prng) -> dict:
    """Grids from 2 by 2 (where the cells on either side of a cell are the same one) to 10 by 10, the rates of the
    presets, up to three drops, and up to 120 steps shown every 1 to 40."""
    feed, kill = [(0.0367, 0.0649), (0.058, 0.065), (0.04, 0.06), (0.03, 0.068)][prng.next_int(4)]
    steps = prng.next_int(121)
    return {"size": 2 + prng.next_int(9), "feed": feed, "kill": kill, "du": 0.4, "dv": 0.2,
            "drops": prng.next_int(4), "steps": steps, "show_every": 1 + prng.next_int(40),
            "seed": prng.next_int(1_000_000)}
