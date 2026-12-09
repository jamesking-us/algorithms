from algoviz import Prng

from . import generator

UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}


@generator("machine-learning/multilayer-perceptron")
def examples_and_settings(prng: Prng) -> dict:
    """A few labelled points and a short training run, with rates from gentle to violent."""
    examples = [
        [prng.next_int(11) / 10, prng.next_int(11) / 10, prng.next_int(2)] for _ in range(1 + prng.next_int(6))
    ]
    return {
        "plane": UNIT_SQUARE,
        "examples": examples,
        "hidden": 1 + prng.next_int(4),
        "epochs": prng.next_int(12),
        "rate": [0.05, 0.5, 5.0][prng.next_int(3)],
        "every": 1 + prng.next_int(4),
        "seed": prng.next_int(1_000_000),
    }

SQUARE = {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3}


def coordinate(prng: Prng, coarse: bool) -> float:
    """A value in [-3, 3]: a whole number when `coarse`, so that equal distances and repeated points turn up."""
    if coarse:
        return float(prng.next_int(7) - 3)
    return (prng.next_int(61) - 30) / 10


def random_points(prng: Prng, count: int) -> list[list[float]]:
    coarse = prng.next_int(2) == 0
    return [[coordinate(prng, coarse), coordinate(prng, coarse)] for _ in range(count)]


def labelled_points(prng: Prng, count: int, classes: int) -> list[list[float]]:
    return [[x, y, prng.next_int(classes)] for x, y in random_points(prng, count)]


@generator("machine-learning/k-means")
def points_and_k(prng: Prng) -> dict:
    """Few points, often on top of each other: ties, centroids that get no points, and runs cut off by the limit."""
    points = random_points(prng, 1 + prng.next_int(10))
    return {
        "plane": SQUARE,
        "points": points,
        "k": 1 + prng.next_int(min(len(points), 4)),
        "seed": prng.next_int(1_000_000),
        "max_rounds": [1, 2, 20][prng.next_int(3)],
    }


@generator("machine-learning/linear-regression")
def points_and_rate(prng: Prng) -> dict:
    """From one point (no slope to measure) to eight, with rates that converge, crawl and diverge."""
    points = random_points(prng, 1 + prng.next_int(8))
    if prng.next_int(4) == 0:
        points = [[points[0][0], y] for _, y in points]  # every x the same
    return {
        "plane": SQUARE,
        "points": points,
        "learning_rate": [0.01, 0.1, 0.5][prng.next_int(3)],
        "steps": prng.next_int(13),
        "compare": prng.next_int(2) == 0,
    }


@generator("machine-learning/perceptron")
def two_classes(prng: Prng) -> dict:
    """Random labels: some inputs are separable and converge, most hit the epoch limit."""
    return {
        "plane": SQUARE,
        "points": labelled_points(prng, 1 + prng.next_int(10), 2),
        "max_epochs": 1 + prng.next_int(6),
    }


@generator("machine-learning/k-nearest-neighbours")
def points_and_query(prng: Prng) -> dict:
    """Up to three classes and any k from 1 to all the points: equal distances and tied votes are common."""
    points = labelled_points(prng, 1 + prng.next_int(10), 1 + prng.next_int(3))
    coarse = prng.next_int(2) == 0
    return {
        "plane": SQUARE,
        "points": points,
        "query": [coordinate(prng, coarse), coordinate(prng, coarse)],
        "k": 1 + prng.next_int(len(points)),
    }


@generator("machine-learning/logistic-regression")
def two_classes_and_rate(prng: Prng) -> dict:
    """Random labels and rates from gentle to far too large, where the sigmoid saturates."""
    return {
        "plane": SQUARE,
        "points": labelled_points(prng, 1 + prng.next_int(10), 2),
        "learning_rate": [0.1, 1.0, 10.0][prng.next_int(3)],
        "epochs": prng.next_int(9),
    }
