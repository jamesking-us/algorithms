from algoviz import Prng

from . import generator


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


def some_of(prng: Prng, options: list, count: int) -> list:
    """`count` different options, in their original order."""
    indices = list(range(len(options)))
    prng.shuffle(indices)
    return [options[i] for i in sorted(indices[:count])]


@generator("machine-learning/sparse-autoencoder")
def hidden_directions(prng: Prng) -> dict:
    """Two to five features at angles on a 15-degree lattice (two may coincide), a handful of points (with
    high sparsity most are the origin), one to six units and a few epochs: units that never fire, a penalty
    of zero and a penalty far too high all turn up."""
    features = 2 + prng.next_int(4)
    return {
        "names": [f"f{i + 1}" for i in range(features)],
        "angles": [15 * prng.next_int(24) for _ in range(features)],
        "sparsity": pick(prng, [0.0, 0.5, 0.8, 0.95]),
        "examples": 3 + prng.next_int(20),
        "seed": prng.next_int(1000),
        "units": 1 + prng.next_int(6),
        "penalty": pick(prng, [0.0, 0.1, 0.5, 3.0]),
        "rate": pick(prng, [0.05, 0.2, 0.5]),
        "epochs": 1 + prng.next_int(30),
        "every": pick(prng, [1, 3, 10]),
        "plane": {"x_min": -1.3, "x_max": 1.3, "y_min": -1.3, "y_max": 1.3},
    }


@generator("machine-learning/linear-probe")
def probed_network(prng: Prng) -> dict:
    """A random network of two or three layers with weights on a half-unit lattice (dead units and repeated
    units are common), any property, and probes at any non-empty set of layers, the output layer included.
    Few points and few epochs, so probes that have not converged and one-class label sets both occur."""
    depth = 2 + prng.next_int(2)
    widths = [2] + [1 + prng.next_int(4) for _ in range(depth - 1)] + [1]
    layers = []
    for k in range(depth):
        layers.append({
            "weights": [[pick(prng, [-1, -0.5, 0, 0.5, 1]) for _ in range(widths[k])] for _ in range(widths[k + 1])],
            "biases": [pick(prng, [-0.5, 0, 0, 0.5]) for _ in range(widths[k + 1])],
        })
    return {
        "layers": layers,
        "outputs": ["out"],
        "probed": some_of(prng, list(range(1, depth + 1)), 1 + prng.next_int(depth)),
        "property": pick(prng, ["same sign", "right half", "checkerboard", "upper right"]),
        "seed": prng.next_int(1000),
        "train": 2 + prng.next_int(16),
        "held_out": 2 + prng.next_int(16),
        "rate": pick(prng, [0.5, 1.0]),
        "epochs": 1 + prng.next_int(25),
        "every": pick(prng, [1, 5, 10]),
        "plane": {"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1, "x_label": "x", "y_label": "y"},
    }


@generator("machine-learning/double-descent")
def feature_sweep(prng: Prng) -> dict:
    """Two to eight training points and a rising list of feature counts that runs from fewer features than
    points to more, so both ways of solving are used and the count equal to the points is often in the list.
    Noise may be zero; the ridge runs from negligible to heavy."""
    points = 2 + prng.next_int(7)
    return {
        "points": points,
        "noise": pick(prng, [0.0, 0.1, 0.5]),
        "ridge": pick(prng, [1e-8, 1e-4, 0.01, 1.0]),
        "seed": prng.next_int(1000),
        "sizes": some_of(prng, list(range(1, 2 * points + 3)), 2 + prng.next_int(6)),
        "grid": 5 + prng.next_int(17),
        "plane": {"x_min": -1, "x_max": 1, "y_min": -2, "y_max": 2, "x_label": "x", "y_label": "y"},
    }


@generator("machine-learning/residual-connections")
def deep_narrow_network(prng: Prng) -> dict:
    """One to six layers of one to four units in any of the three wirings, from small to large starting
    weights and from tiny to reckless rates: runs that stall, runs that fit and runs whose loss passes the
    limit all occur, as do zero epochs."""
    return {
        "depth": 1 + prng.next_int(6),
        "width": 1 + prng.next_int(4),
        "wiring": pick(prng, ["plain", "residual", "residual+norm"]),
        "seed": prng.next_int(1000),
        "start": pick(prng, [0.2, 0.35, 0.6, 1.0]),
        "points": 2 + prng.next_int(7),
        "rate": pick(prng, [0.001, 0.01, 0.05, 0.3]),
        "momentum": pick(prng, [0.0, 0.9]),
        "epochs": prng.next_int(25),
        "every": pick(prng, [1, 5]),
        "plane": {"x_min": -1, "x_max": 1, "y_min": -1.5, "y_max": 1.5, "x_label": "x", "y_label": "y"},
    }


@generator("optimization/learning-rate-schedule")
def scheduled_walk(prng: Prng) -> dict:
    """One to four different schedules, a valley with or without steep walls, and a warm-up that may be
    absent, one step long, or longer than the whole run. The start is anywhere on a half-unit lattice."""
    return {
        "plane": {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2, "x_label": "x", "y_label": "y"},
        "surface": [pick(prng, [0.0, 0.5, 1.2]), pick(prng, [0.0, -0.5]), pick(prng, [0.2, 1.0]),
                    pick(prng, [0.3, 1.0]), pick(prng, [0.0, 0.5])],
        "start": [(prng.next_int(9) - 4) / 2, (prng.next_int(9) - 4) / 2],
        "schedules": some_of(prng, ["constant", "warm-up", "warm-up + cosine", "step decay"], 1 + prng.next_int(4)),
        "peak": pick(prng, [0.02, 0.2, 0.6]),
        "warmup": pick(prng, [0, 1, 5, 10, 50]),
        "steps": 1 + prng.next_int(40),
        "momentum": pick(prng, [0.0, 0.8]),
        "noise": pick(prng, [0.0, 0.15]),
        "seed": prng.next_int(1000),
        "every": pick(prng, [1, 3, 5]),
    }


@generator("machine-learning/adversarial-examples")
def attacked_classifier(prng: Prng) -> dict:
    """Either model on two, three or six inputs, on overlapping or well separated classes (or, in two
    dimensions, a ring), trained briefly. The list of step sizes may stop before any step flips the answer,
    and random steps may or may not be tried."""
    dim = pick(prng, [2, 2, 3, 6])
    if dim == 2 and prng.next_int(3) == 0:
        data = {"kind": "ring", "count": 10 + prng.next_int(20), "radius": pick(prng, [0.5, 0.7])}
    else:
        data = {"kind": "blobs", "count": 6 + prng.next_int(15), "shift": pick(prng, [0.2, 0.5, 1.0]),
                "spread": pick(prng, [0.2, 0.5, 1.0])}
    input = {
        "dim": dim,
        "model": pick(prng, ["logistic", "network"]),
        "hidden": 2 + prng.next_int(3),
        "data": data,
        "seed": prng.next_int(1000),
        "rate": pick(prng, [0.5, 1.0]),
        "epochs": 5 + prng.next_int(50),
        "every": pick(prng, [5, 20]),
        "pick": pick(prng, ["nearest", "surest", "middle"]),
        "sizes": [2, 5, 10, 20, 40, 80, 160][: 1 + prng.next_int(7)],
        "random": pick(prng, [0, 3, 8]),
    }
    if dim == 2:
        input["plane"] = {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2, "x_label": "x", "y_label": "y"}
    return input


@generator("machine-learning/shapley-values")
def credited_features(prng: Prng) -> dict:
    """Two to four features and a model of one to five product terms with small whole weights (zero
    included, and terms may repeat a set of features). The point and the baseline may agree on a feature,
    which then gets no credit. Either every ordering or a few sampled ones."""
    count = 2 + prng.next_int(3)
    terms = []
    for _ in range(1 + prng.next_int(5)):
        terms.append({
            "weight": prng.next_int(8) - 3,
            "of": some_of(prng, list(range(count)), 1 + prng.next_int(min(count, 3))),
        })
    return {
        "features": ["a", "b", "c", "d"][:count],
        "model": {"bias": prng.next_int(5) - 2, "terms": terms},
        "point": [pick(prng, [-1, 0, 1, 2, 0.5]) for _ in range(count)],
        "baseline": [pick(prng, [0, 0, 1, -1]) for _ in range(count)],
        "samples": pick(prng, [0, 0, 3, 6]),
        "seed": prng.next_int(1000),
    }


@generator("machine-learning/conformal-prediction")
def scored_examples(prng: Prng) -> dict:
    """Two to four classes, a classifier from useless to strong, and a calibration set that may be a single
    example (so that the rank needed is past the end). The test examples may come from a weaker or a
    stronger classifier than the calibration ones, and there may be several runs."""
    strength = pick(prng, [0.0, 1.0, 3.0])
    return {
        "classes": ["cat", "dog", "fox", "owl"][: 2 + prng.next_int(3)],
        "strength": strength,
        "test_strength": pick(prng, [strength, strength, 0.0, 3.0]),
        "calibration": 1 + prng.next_int(30),
        "test": 5 + prng.next_int(50),
        "shown": prng.next_int(7),
        "every": pick(prng, [1, 5, 10]),
        "target": pick(prng, [50, 80, 90, 95]),
        "runs": pick(prng, [1, 1, 3]),
        "seed": prng.next_int(1000),
    }
