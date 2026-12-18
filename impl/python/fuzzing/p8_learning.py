from algoviz import Prng

from . import generator


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


def distinct(prng: Prng, count: int, below: int) -> list[int]:
    """`count` different numbers below `below`, in a random order."""
    numbers = list(range(below))
    prng.shuffle(numbers)
    return numbers[:count]


@generator("machine-learning/reverse-mode-autodiff")
def expression_graph(prng: Prng) -> dict:
    """One to three inputs on a half-unit lattice and one to four operations over earlier nodes: sums and
    products of two or three different operands, tanh, and exp of an input only (so nothing overflows).
    Nodes are often used twice, and some are never used, so their gradient is 0."""
    inputs = 1 + prng.next_int(3)
    ops = ["input"] * inputs
    edges = []
    for _ in range(1 + prng.next_int(4)):
        node = len(ops)
        kind = pick(prng, ["add", "mul", "mul", "tanh", "exp"])
        if kind in ("add", "mul") and node >= 2:
            operands = distinct(prng, min(node, 2 + prng.next_int(2)), node)
        elif kind == "exp":
            operands = [prng.next_int(inputs)]
        else:
            kind = "tanh"
            operands = [prng.next_int(node)]
        ops.append(kind)
        edges.extend([u, node] for u in operands)
    nodes = [{"label": f"x{k + 1}" if k < inputs else f"n{k - inputs + 1}"} for k in range(len(ops))]
    return {
        "graph": {"directed": True, "nodes": nodes, "edges": edges},
        "ops": ops,
        "inputs": [(prng.next_int(9) - 4) / 2 for _ in range(inputs)],
    }


@generator("machine-learning/diffusion-model")
def few_points(prng: Prng) -> dict:
    """One to six data points on a coarse lattice (repeats allowed), one to eight noise levels with any
    rising schedule below 1, one to five samples, shown every one to three levels."""
    first = pick(prng, [0.01, 0.05, 0.2])
    return {
        "data": [[(prng.next_int(9) - 4) / 2, (prng.next_int(9) - 4) / 2] for _ in range(1 + prng.next_int(6))],
        "steps": 1 + prng.next_int(8),
        "every": 1 + prng.next_int(3),
        "beta_first": first,
        "beta_last": pick(prng, [first, 0.2, 0.5, 0.9]),
        "seed": prng.next_int(1000),
        "samples": 1 + prng.next_int(5),
        "plane": {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3},
    }


@generator("machine-learning/contrastive-learning")
def few_pairs(prng: Prng) -> dict:
    """One to four items (one item has no other item to push away), any temperature, the push on or off,
    a tight or a scattered start, and zero to twelve epochs."""
    return {
        "items": ["a", "b", "c", "d"][: 1 + prng.next_int(4)],
        "temperature": pick(prng, [0.1, 0.5, 1, 2]),
        "push": prng.next_int(4) != 0,
        "seed": prng.next_int(1000),
        "start_spread": pick(prng, [0.05, 0.3, 1.0]),
        "rate": pick(prng, [0.1, 0.5]),
        "epochs": prng.next_int(13),
        "every": 1 + prng.next_int(4),
        "plane": {"x_min": -1.3, "x_max": 1.3, "y_min": -1.3, "y_max": 1.3},
    }


@generator("machine-learning/graph-neural-network")
def small_graph(prng: Prng) -> dict:
    """One to seven nodes with random edges (isolated nodes and separate pieces are common), features and
    weights on a coarse lattice (zeros and negative weights included), zero to six rounds."""
    n = 1 + prng.next_int(7)
    edges = []
    for u in range(n):
        for v in range(u + 1, n):
            if prng.next_int(3) == 0:
                edges.append([u, v])
    rounds = prng.next_int(7)
    return {
        "graph": {"directed": False, "nodes": [{"label": "abcdefg"[k]} for k in range(n)], "edges": edges},
        "features": [(prng.next_int(5) - 2) / 2 for _ in range(n)],
        "truth": [prng.next_int(2) for _ in range(n)],
        "weights": {
            "self": pick(prng, [-0.5, 0, 0.2, 0.5, 1]),
            "neighbours": pick(prng, [-1, 0, 0.5, 0.8, 1.5]),
            "bias": pick(prng, [-0.3, 0, 0.1]),
        },
        "rounds": rounds,
        "detail": prng.next_int(rounds + 2),
        "margin": pick(prng, [0, 0.01, 0.2]),
    }


@generator("machine-learning/calibration")
def few_predictions(prng: Prng) -> dict:
    """One to sixty predictions (so bins are often empty, and all may be right), either distortion at any
    strength, one to six bins, and a search range that may not contain the best temperature."""
    if prng.next_int(3) == 0:
        rule = {"kind": "twist", "pivot": pick(prng, [0.5, 1.5, 3])}
    else:
        rule = {"kind": "scale", "factor": pick(prng, [0.2, 0.5, 1, 2.5, 5])}
    return {
        "count": 1 + prng.next_int(60),
        "seed": prng.next_int(1000),
        "max_margin": pick(prng, [0.5, 3, 6]),
        "rule": rule,
        "bins": 1 + prng.next_int(6),
        "plane": {"x_min": 0.5, "x_max": 1, "y_min": 0, "y_max": 1},
        "search": {"low": pick(prng, [0.1, 0.25, 0.5]), "high": pick(prng, [2, 4, 8]), "steps": 2 + prng.next_int(7)},
    }


@generator("machine-learning/superposition")
def few_features(prng: Prng) -> dict:
    """One to five features, one to twelve examples, any sparsity from none to all, zero to fifteen epochs
    with or without momentum."""
    n = 1 + prng.next_int(5)
    return {
        "names": [f"f{k + 1}" for k in range(n)],
        "importance": [(1 + prng.next_int(5)) / 5 for _ in range(n)],
        "sparsity": pick(prng, [0.0, 0.3, 0.8, 1.0]),
        "examples": 1 + prng.next_int(12),
        "seed": prng.next_int(1000),
        "start": pick(prng, [0.1, 0.5]),
        "rate": pick(prng, [0.01, 0.1]),
        "momentum": pick(prng, [0, 0.5, 0.9]),
        "epochs": prng.next_int(16),
        "every": 1 + prng.next_int(5),
        "plane": {"x_min": -1.5, "x_max": 1.5, "y_min": -1.5, "y_max": 1.5},
    }


@generator("machine-learning/activation-patching")
def small_network(prng: Prng) -> dict:
    """One to three inputs, zero to four hidden units and an output, each fed by one to three earlier nodes
    with weights of a half or one, either sign. The two inputs are sometimes equal, and up to two pairs of
    units are patched together."""
    inputs = 1 + prng.next_int(3)
    hidden = prng.next_int(5)
    size = inputs + hidden + 1
    edges = []
    for v in range(inputs, size):
        for u in sorted(distinct(prng, min(v, 1 + prng.next_int(3)), v)):
            edges.append([u, v, pick(prng, [-1, -0.5, 0.5, 1])])
    labels = [f"x{k + 1}" for k in range(inputs)] + [f"h{k + 1}" for k in range(hidden)] + ["out"]
    clean = [prng.next_int(4) - 1 for _ in range(inputs)]
    corrupted = list(clean) if prng.next_int(5) == 0 else [prng.next_int(4) - 1 for _ in range(inputs)]
    together = []
    if hidden >= 2:
        for _ in range(prng.next_int(3)):
            together.append(sorted(inputs + k for k in distinct(prng, 2, hidden)))
    return {
        "network": {"directed": True, "nodes": [{"label": label} for label in labels], "edges": edges},
        "clean": clean,
        "corrupted": corrupted,
        "together": together,
    }
