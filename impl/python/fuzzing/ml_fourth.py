from algoviz import Prng

from . import generator

SQUARE = {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10}


def coordinate(prng: Prng, coarse: bool) -> float:
    """A value in [1, 9]: a whole number when `coarse`, so that repeated values and ties turn up."""
    if coarse:
        return float(1 + prng.next_int(9))
    return (10 + prng.next_int(81)) / 10


def points(prng: Prng, count: int) -> list[list[float]]:
    coarse = prng.next_int(2) == 0
    return [[coordinate(prng, coarse), coordinate(prng, coarse)] for _ in range(count)]


def labelled(prng: Prng, count: int, classes: int) -> list[list[float]]:
    return [p + [prng.next_int(classes)] for p in points(prng, count)]


@generator("machine-learning/gradient-boosting")
def regression_points(prng: Prng) -> dict:
    """One to twelve points on a line, repeated x values, every learning rate from tiny to one."""
    return {
        "plane": SQUARE,
        "residual_plane": {"x_min": 0, "x_max": 10, "y_min": -5, "y_max": 5},
        "points": points(prng, 1 + prng.next_int(12)),
        "learning_rate": [0.1, 0.3, 0.5, 1.0][prng.next_int(4)],
        "rounds": prng.next_int(9),
    }


@generator("machine-learning/adaboost")
def two_classes(prng: Prng) -> dict:
    """Up to fourteen points of one or two classes, coincident points of different classes, any number of rounds."""
    data = labelled(prng, 1 + prng.next_int(14), 2)
    if prng.next_int(4) == 0:
        data.append([data[0][0], data[0][1], 1 - data[0][2]])  # the same place, the other class
    return {"plane": SQUARE, "points": data, "rounds": prng.next_int(10)}


@generator("machine-learning/gaussian-mixture-em")
def mixture_points(prng: Prng) -> dict:
    """One to twelve values and one to three components, sometimes started on top of each other."""
    count = 1 + prng.next_int(3)
    coarse = prng.next_int(2) == 0
    means = [coordinate(prng, coarse) for _ in range(count)]
    if prng.next_int(4) == 0:
        means = [means[0]] * count  # identical starting components
    return {
        "plane": {"x_min": 0, "x_max": 10, "y_min": -0.05, "y_max": 0.5},
        "points": [coordinate(prng, coarse) for _ in range(1 + prng.next_int(12))],
        "means": means,
        "variance": [0.5, 1, 4][prng.next_int(3)],
        "min_variance": 0.05,
        "iterations": prng.next_int(12),
        "tolerance": 0.001,
        "detailed": prng.next_int(4),
    }


@generator("machine-learning/hierarchical-clustering")
def cluster_points(prng: Prng) -> dict:
    """One to eleven points, equal distances on the lattice, either linkage, stopping anywhere."""
    data = points(prng, 1 + prng.next_int(11))
    return {
        "plane": SQUARE,
        "points": data,
        "linkage": ["single", "complete"][prng.next_int(2)],
        "clusters": 1 + prng.next_int(len(data)),
    }


@generator("machine-learning/mean-shift")
def density_points(prng: Prng) -> dict:
    """One to twelve points, windows from tiny to wider than the plane."""
    return {
        "plane": SQUARE,
        "points": points(prng, 1 + prng.next_int(12)),
        "bandwidth": [0.5, 1.5, 2.5, 4, 12][prng.next_int(5)],
        "max_steps": prng.next_int(12),
        "relief": prng.next_int(2) == 0,
    }


@generator("machine-learning/k-medoids")
def medoid_points(prng: Prng) -> dict:
    """k from one to every point, duplicate points and equal distances on the lattice."""
    data = points(prng, 1 + prng.next_int(10))
    return {
        "plane": SQUARE,
        "points": data,
        "k": 1 + prng.next_int(len(data)),
        "seed": prng.next_int(1000),
        "max_swaps": prng.next_int(6),
    }


@generator("machine-learning/softmax-regression")
def three_classes(prng: Prng) -> dict:
    """One to three classes, large and small rates, any display interval."""
    classes = 1 + prng.next_int(3)
    return {
        "plane": {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5},
        "points": [[x - 5, y - 5, label] for x, y, label in labelled(prng, 1 + prng.next_int(12), classes)],
        "learning_rate": [0.05, 0.2, 1.0, 5.0][prng.next_int(4)],
        "epochs": prng.next_int(20),
        "every": 1 + prng.next_int(6),
    }


@generator("machine-learning/ridge-regression")
def polynomial_points(prng: Prng) -> dict:
    """Fewer or more points than coefficients, ridge or lasso, penalties from tiny to huge."""
    count = 1 + prng.next_int(10)
    xs = [(prng.next_int(21) - 10) / 10 for _ in range(count)]
    start = prng.next_int(7) - 5
    return {
        "plane": {"x_min": -1, "x_max": 1, "y_min": -2, "y_max": 2},
        "points": [[x, (prng.next_int(31) - 15) / 10] for x in xs],
        "degree": prng.next_int(6),
        "kind": ["ridge", "lasso"][prng.next_int(2)],
        "exponents": [start + k for k in range(1 + prng.next_int(4))],
        "sweeps": 2000,
    }
