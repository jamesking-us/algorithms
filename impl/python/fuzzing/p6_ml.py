from algoviz import Prng

from . import generator

SQUARE = {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5}
UNIT_SQUARE = {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10}


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


@generator("machine-learning/linear-discriminant-analysis")
def two_classes(prng: Prng) -> dict:
    """One to eight points per class on a coarse lattice (repeats, collinear classes and equal means are common)."""
    coarse = prng.next_int(3) == 0
    classes = []
    for _ in range(2):
        points = []
        for _ in range(1 + prng.next_int(8)):
            if coarse:
                points.append([prng.next_int(5) - 2, prng.next_int(5) - 2])
            else:
                points.append([(prng.next_int(81) - 40) / 10, (prng.next_int(81) - 40) / 10])
        classes.append(points)
    return {"plane": SQUARE, "classes": classes}


@generator("machine-learning/apriori")
def baskets(prng: Prng) -> dict:
    """Two to six items, one to nine baskets (some empty, some with everything), any support and confidence."""
    items = ["M", "B", "E", "J", "T", "R"][: 2 + prng.next_int(5)]
    transactions = []
    for _ in range(1 + prng.next_int(9)):
        transactions.append([item for item in items if prng.next_int(3) != 0])
    return {
        "items": items,
        "transactions": transactions,
        "min_support": 1 + prng.next_int(4),
        "min_confidence": pick(prng, [0, 50, 70, 100]),
    }


@generator("machine-learning/isolation-forest")
def points_to_isolate(prng: Prng) -> dict:
    """One to fourteen points, often repeated or sharing a coordinate, one to four trees, shallow or deep."""
    coarse = prng.next_int(2) == 0
    points = []
    for _ in range(1 + prng.next_int(14)):
        if coarse:
            points.append([prng.next_int(4), prng.next_int(4)])
        else:
            points.append([prng.next_int(101) / 10, prng.next_int(101) / 10])
    return {
        "plane": UNIT_SQUARE,
        "points": points,
        "trees": 1 + prng.next_int(4),
        "seed": prng.next_int(1000),
        "max_depth": 1 + prng.next_int(8),
        "threshold": pick(prng, [0.5, 0.6, 0.7]),
    }


@generator("machine-learning/spectral-clustering")
def neighbour_graph(prng: Prng) -> dict:
    """Two to fourteen points (repeats give zero distances and ties), one to four neighbours each."""
    coarse = prng.next_int(2) == 0
    points = []
    for _ in range(2 + prng.next_int(13)):
        if coarse:
            points.append([prng.next_int(5) - 2, prng.next_int(5) - 2])
        else:
            points.append([(prng.next_int(91) - 45) / 10, (prng.next_int(91) - 45) / 10])
    return {
        "plane": SQUARE,
        "points": points,
        "k": 1 + prng.next_int(4),
        "seed": prng.next_int(1000),
        "max_iterations": prng.next_int(60),
        "shown": prng.next_int(4),
        "every": 1 + prng.next_int(10),
        "tolerance": pick(prng, [0.0, 0.001, 0.05]),
    }


@generator("machine-learning/matrix-factorization")
def ratings_table(prng: Prng) -> dict:
    """Up to four users and items with at least one rating, one to three factors, a few epochs."""
    users = ["Ann", "Bob", "Cat", "Dan"][: 1 + prng.next_int(4)]
    items = ["Alien", "Heat", "Emma", "Up"][: 1 + prng.next_int(4)]
    ratings = [[1 + prng.next_int(5) if prng.next_int(3) != 0 else None for _ in items] for _ in users]
    if all(r is None for row in ratings for r in row):
        ratings[0][0] = 3
    return {
        "users": users,
        "items": items,
        "ratings": ratings,
        "factors": 1 + prng.next_int(3),
        "seed": prng.next_int(1000),
        "epochs": 1 + prng.next_int(12),
        "every": 1 + prng.next_int(5),
        "rate": pick(prng, [0.01, 0.05, 0.1]),
        "penalty": pick(prng, [0.0, 0.02, 0.5]),
    }


@generator("machine-learning/baum-welch")
def hidden_markov_model(prng: Prng) -> dict:
    """Two or three states and symbols, probabilities that are never 0, one to eight observations, a few rounds."""
    n = 2 + prng.next_int(2)
    m = 2 + prng.next_int(2)

    def row(size: int) -> list[float]:
        weights = [1 + prng.next_int(9) for _ in range(size)]
        total = sum(weights)
        return [w / total for w in weights]

    return {
        "states": ["Hot", "Cold", "Mild"][:n],
        "symbols": ["1", "2", "3"][:m],
        "start": row(n),
        "transition": [row(n) for _ in range(n)],
        "emission": [row(m) for _ in range(n)],
        "observations": [prng.next_int(m) for _ in range(1 + prng.next_int(8))],
        "rounds": 1 + prng.next_int(6),
        "shown": prng.next_int(3),
    }


@generator("machine-learning/gru")
def gru_cell_and_sequence(prng: Prng) -> dict:
    """Weights in halves from -8 to 8, and sequences of one to eight values in [-1, 1]."""
    weights = [[(prng.next_int(33) - 16) / 2 for _ in range(3)] for _ in range(3)]
    sequence = [(prng.next_int(9) - 4) / 4 for _ in range(1 + prng.next_int(8))]
    return {"weights": weights, "sequence": sequence}
