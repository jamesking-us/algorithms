from algoviz import Prng

from . import generator

SQUARE = {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5}


def coordinate(prng: Prng, coarse: bool) -> float:
    """A value in [-4, 4]: a whole number when `coarse`, so that repeated points and ties turn up."""
    if coarse:
        return float(prng.next_int(9) - 4)
    return (prng.next_int(81) - 40) / 10


def labelled_points(prng: Prng, count: int, classes: int) -> list[list[float]]:
    coarse = prng.next_int(2) == 0
    return [[coordinate(prng, coarse), coordinate(prng, coarse), prng.next_int(classes)] for _ in range(count)]


@generator("machine-learning/support-vector-machine")
def two_classes(prng: Prng) -> dict:
    """Separable or not, sometimes one class only or coincident points of both classes, from a tiny C to a large one."""
    points = labelled_points(prng, 2 + prng.next_int(11), 2)
    if prng.next_int(4) == 0:
        points.append([points[0][0], points[0][1], 1 - points[0][2]])  # the same position in the other class
    return {
        "plane": SQUARE,
        "points": points,
        "c": [0.1, 0.5, 1, 10, 100][prng.next_int(5)],
        "max_steps": prng.next_int(40),
    }


@generator("machine-learning/random-forest")
def forest_points(prng: Prng) -> dict:
    """Lattice points of two or three classes, one to five trees, depth limits from 0 to 3."""
    classes = 1 + prng.next_int(3)
    coarse = prng.next_int(2) == 0
    return {
        "plane": SQUARE,
        "points": labelled_points(prng, 1 + prng.next_int(12), classes),
        "trees": 1 + prng.next_int(5),
        "max_depth": prng.next_int(4),
        "seed": prng.next_int(1000),
        "queries": [[coordinate(prng, coarse), coordinate(prng, coarse)] for _ in range(1 + prng.next_int(2))],
    }


@generator("machine-learning/recurrent-network")
def sequence_and_network(prng: Prng) -> dict:
    """Short sequences of ±1 with echoed or random targets, any chunk length, and few epochs."""
    length = 1 + prng.next_int(6)
    xs = [float(2 * prng.next_int(2) - 1) for _ in range(length)]
    delay = prng.next_int(3)
    if prng.next_int(2) == 0:
        targets = [xs[k - delay] if k >= delay else 0.0 for k in range(length)]
    else:
        targets = [(prng.next_int(21) - 10) / 10 for _ in range(length)]
    epochs = prng.next_int(8)
    return {
        "sequence": {
            "values": [xs, targets, [None] * length, [None] * length],
            "row_labels": ["input", "target", "output", "error"],
            "col_labels": [str(k + 1) for k in range(length)],
        },
        "hidden": 1 + prng.next_int(3),
        "chunk": 1 + prng.next_int(length + 1),
        "seed": prng.next_int(1000),
        "epochs": epochs,
        "every": 1 + prng.next_int(3),
        "rate": [0.1, 0.5, 1.0][prng.next_int(3)],
    }


@generator("machine-learning/self-attention")
def queries_keys_values(prng: Prng) -> dict:
    """One to six tokens with small vectors: equal scores (ties for the largest), large scores, and the causal mask."""
    count = 1 + prng.next_int(6)
    tokens = ["t" + str(k + 1) for k in range(count)]
    spread = [1, 2, 4][prng.next_int(3)]

    def grid() -> dict:
        values = [[(prng.next_int(2 * spread + 1) - spread) / 2 for _ in range(4)] for _ in range(count)]
        return {"values": values, "row_labels": tokens, "col_labels": ["1", "2", "3", "4"]}

    return {"queries": grid(), "keys": grid(), "values": grid(), "causal": prng.next_int(2) == 0}


@generator("optimization/simplex-method")
def linear_program(prng: Prng) -> dict:
    """Small whole-number problems: degenerate corners (right-hand sides of 0), redundant rows, unbounded directions."""
    constraints = []
    for _ in range(1 + prng.next_int(4)):
        a = prng.next_int(7) - 3
        b = prng.next_int(7) - 3
        if a == 0 and b == 0:
            a = 1
        constraints.append([a, b, prng.next_int(4) * prng.next_int(4)])
    objective = [prng.next_int(7) - 3, prng.next_int(7) - 3]
    if objective == [0, 0]:
        objective = [0, 1]
    return {
        "plane": {"x_min": -0.5, "x_max": 8, "y_min": -0.5, "y_max": 8},
        "objective": objective,
        "constraints": constraints,
        "max_pivots": prng.next_int(8),
    }
