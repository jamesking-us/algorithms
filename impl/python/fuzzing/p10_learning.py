from algoviz import Prng

from . import generator

SQUARE = {"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1, "x_label": "x", "y_label": "y"}


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


def some_of(prng: Prng, options: list, count: int) -> list:
    """`count` different options, in their original order."""
    indices = list(range(len(options)))
    prng.shuffle(indices)
    return [options[i] for i in sorted(indices[:count])]


@generator("machine-learning/magnitude-pruning")
def pruned_network(prng: Prng) -> dict:
    """A tiny network (one to four hidden neurons), a handful of points and epochs, and one to four rising pruning
    shares, 100% included: rounds that remove nothing, rounds that remove everything and ties in size all occur."""
    return {
        "rule": pick(prng, ["band", "circle", "corner"]),
        "seed": prng.next_int(1000),
        "train": 2 + prng.next_int(10),
        "test": 1 + prng.next_int(20),
        "hidden": 1 + prng.next_int(4),
        "epochs": prng.next_int(20),
        "retrain": prng.next_int(8),
        "rate": pick(prng, [0.3, 1.0]),
        "rounds": some_of(prng, [0, 10, 30, 50, 60, 90, 100], 1 + prng.next_int(4)),
        "plane": SQUARE,
    }


@generator("machine-learning/model-merging")
def merged_models(prng: Prng) -> dict:
    """Any rules for the general task and the two tasks (the same rule twice included), one to four hidden neurons,
    a few epochs (zero epochs of fine-tuning leaves the task vectors empty), with and without a shared base."""
    rules = ["band", "stripe", "circle", "cross", "corner"]
    return {
        "seed": prng.next_int(1000),
        "hidden": 1 + prng.next_int(4),
        "scale": pick(prng, [0.5, 1.0, 2.0]),
        "train": 2 + prng.next_int(10),
        "test": 1 + prng.next_int(20),
        "pretrain": [pick(prng, rules), pick(prng, rules)],
        "tasks": [pick(prng, rules), pick(prng, rules)],
        "pretrain_epochs": prng.next_int(15),
        "tune_epochs": prng.next_int(15),
        "rate": pick(prng, [0.2, 0.5]),
        "shared_base": prng.next_int(3) > 0,
        "scales": some_of(prng, [0, 0.25, 0.5, 0.75, 1, 1.25, 1.5], 1 + prng.next_int(7)),
        "plane": SQUARE,
    }


@generator("machine-learning/integrated-gradients")
def attributed_model(prng: Prng) -> dict:
    """One to four features, terms of one to three distinct features with weights on a half-unit lattice (zero
    included), either link, inputs equal to the baseline in some features, one or two baselines and one to twelve
    steps."""
    count = 1 + prng.next_int(4)
    terms = []
    for _ in range(1 + prng.next_int(4)):
        size = 1 + prng.next_int(min(3, count))
        terms.append({"weight": pick(prng, [-2, -1, -0.5, 0, 0.5, 1, 2]), "of": some_of(prng, list(range(count)), size)})
    values = [-2, -1, 0, 0.5, 1, 2, 3]
    baselines = [{"name": "zeros", "values": [0] * count}]
    if prng.next_int(2) == 1:
        baselines.append({"name": "other", "values": [pick(prng, values) for _ in range(count)]})
    return {
        "features": [f"f{i + 1}" for i in range(count)],
        "model": {"link": pick(prng, ["identity", "sigmoid"]), "bias": pick(prng, [-3, -1, 0, 1]), "terms": terms},
        "point": [pick(prng, values) for _ in range(count)],
        "baselines": baselines,
        "steps": 1 + prng.next_int(12),
    }


@generator("machine-learning/roc-curves")
def scored_examples(prng: Prng) -> dict:
    """One to six positives and one to twelve negatives, the classes far apart, overlapping or reversed, scores
    rounded coarsely enough that ties are common and sometimes clipped at 0 or 100."""
    return {
        "seed": prng.next_int(1000),
        "positives": 1 + prng.next_int(6),
        "negatives": 1 + prng.next_int(12),
        "positive_mean": pick(prng, [20, 50, 70, 95]),
        "negative_mean": pick(prng, [5, 40, 50, 80]),
        "spread": pick(prng, [0, 5, 15, 40]),
        "step": pick(prng, [1, 5, 10, 25]),
        "plane": {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1},
    }


@generator("machine-learning/cross-validation")
def validated(prng: Prng) -> dict:
    """Either mode with few points: in the degree mode degrees above the number of points a fold leaves (the ridge
    keeps them solvable), any number of folds from two to leave-one-out, and repeated shuffles; in the selection
    mode up to six features and as many selected as there are."""
    if prng.next_int(3) == 0:
        points = 4 + prng.next_int(9)
        features = 1 + prng.next_int(6)
        return {
            "mode": "selection",
            "seed": prng.next_int(1000),
            "points": points,
            "test": 1 + prng.next_int(10),
            "features": features,
            "select": 1 + prng.next_int(features),
            "folds": 2 + prng.next_int(points - 3),
        }
    points = 3 + prng.next_int(8)
    return {
        "mode": "degree",
        "seed": prng.next_int(1000),
        "points": points,
        "test": 1 + prng.next_int(6),
        "noise": pick(prng, [0.0, 0.3, 1.0]),
        "folds": 2 + prng.next_int(points - 1),
        "repeats": 1 + prng.next_int(2),
        "degrees": prng.next_int(5),
        "plane": {"x_min": -1, "x_max": 1, "y_min": -2, "y_max": 2},
    }


@generator("machine-learning/active-learning")
def labelled_pool(prng: Prng) -> dict:
    """Two or three small clusters (the first two of different classes), spreads from tight to overlapping, and
    up to as many queries as there are unlabelled points."""
    clusters = []
    for c in range(2 + prng.next_int(2)):
        clusters.append({
            "x": pick(prng, [-0.8, 0, 0.8]),
            "y": pick(prng, [-0.8, 0, 0.8]),
            "spread": pick(prng, [0.0, 0.2, 0.6]),
            "count": 1 + prng.next_int(6),
            "label": c if c < 2 else prng.next_int(2),
        })
    size = sum(cluster["count"] for cluster in clusters)
    return {
        "seed": prng.next_int(1000),
        "clusters": clusters,
        "queries": prng.next_int(min(6, size - 2) + 1),
        "steps": 1 + prng.next_int(30),
        "rate": pick(prng, [0.5, 1.0]),
        "penalty": pick(prng, [0.0, 0.01]),
        "plane": {"x_min": -1.5, "x_max": 1.5, "y_min": -1.5, "y_max": 1.5},
    }


@generator("machine-learning/hamiltonian-monte-carlo")
def sampled_density(prng: Prng) -> dict:
    """A correlated normal (any correlation from -0.6 to 0.9) or a banana, step sizes inside the leapfrog's stable
    range, one to eight leapfrog steps and a few samples."""
    if prng.next_int(2) == 0:
        target = {"kind": "gaussian", "rho": pick(prng, [-0.6, 0.0, 0.5, 0.9])}
        eps = pick(prng, [0.05, 0.2, 0.5])
    else:
        target = {"kind": "banana", "bend": pick(prng, [0.3, 0.8]), "width": pick(prng, [0.5, 1.0])}
        eps = pick(prng, [0.02, 0.05, 0.1])
    return {
        "seed": prng.next_int(1000),
        "target": target,
        "eps": eps,
        "steps": 1 + prng.next_int(8),
        "walk": pick(prng, [0.1, 0.3, 1.0]),
        "samples": 2 + prng.next_int(10),
        "start": [pick(prng, [-1, 0, 1]), pick(prng, [-1, 0, 1])],
        "plane": {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3},
    }


@generator("game-search/regret-matching")
def repeated_game(prng: Prng) -> dict:
    """Two to four actions, payoffs from -2 to 2 (games with no fully mixed equilibrium included), a learning or a
    fixed opponent, and a few dozen rounds shown at assorted intervals."""
    count = 2 + prng.next_int(3)
    opponent = None
    if prng.next_int(2) == 0:
        opponent = [prng.next_int(4) for _ in range(count)]
        opponent[prng.next_int(count)] += 1
    return {
        "seed": prng.next_int(1000),
        "actions": ["rock", "paper", "scissors", "well"][:count],
        "payoff": [[prng.next_int(5) - 2 for _ in range(count)] for _ in range(count)],
        "opponent": opponent,
        "rounds": 1 + prng.next_int(60),
        "detail": prng.next_int(4),
        "every": 1 + prng.next_int(10),
        "board_every": 5 + prng.next_int(25),
    }
