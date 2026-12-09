from algoviz import Prng

from . import generator

UNIT_SQUARE = {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10}
SQUARE = {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5}


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


@generator("machine-learning/autoencoder")
def bit_patterns(prng: Prng) -> dict:
    """One to five patterns of one to six bits: repeats, all-zero patterns, and from no epochs to a few dozen."""
    size = 1 + prng.next_int(6)
    patterns = [[prng.next_int(2) for _ in range(size)] for _ in range(1 + prng.next_int(5))]
    if prng.next_int(4) == 0:
        patterns.append(list(patterns[0]))  # the same pattern twice
    return {
        "patterns": patterns,
        "seed": prng.next_int(1000),
        "epochs": prng.next_int(40),
        "every": 1 + prng.next_int(15),
        "rate": pick(prng, [0.1, 0.5, 2.0]),
    }


@generator("machine-learning/hopfield-network")
def pictures(prng: Prng) -> dict:
    """Small pictures: repeated patterns and negatives (so inputs of exactly 0 and ties are common), a few sweeps."""
    rows = 1 + prng.next_int(4)
    cols = 1 + prng.next_int(4)

    def picture() -> list[str]:
        return ["".join(pick(prng, ["#", "."]) for _ in range(cols)) for _ in range(rows)]

    patterns = [picture() for _ in range(1 + prng.next_int(3))]
    if prng.next_int(3) == 0:
        flipped = ["".join("." if ch == "#" else "#" for ch in row) for row in patterns[0]]
        patterns.append(flipped)
    return {"patterns": patterns, "start": picture(), "max_sweeps": 1 + prng.next_int(5), "seed": prng.next_int(1000)}


@generator("machine-learning/self-organising-map")
def samples_and_chain(prng: Prng) -> dict:
    """Lattice samples (equal distances, so ties for the winner), one to eight units, widths that grow or shrink."""
    coarse = prng.next_int(2) == 0
    count = 1 + prng.next_int(12)
    if coarse:
        samples = [[prng.next_int(11), prng.next_int(11)] for _ in range(count)]
    else:
        samples = [[prng.next_int(101) / 10, prng.next_int(101) / 10] for _ in range(count)]
    widths = [0.1, 0.3, 0.5, 1.0, 2.5, 6.0]
    return {
        "plane": UNIT_SQUARE,
        "samples": samples,
        "units": 1 + prng.next_int(8),
        "steps": prng.next_int(30),
        "rate": [pick(prng, [0.0, 0.3, 0.6, 1.0]), pick(prng, [0.0, 0.05, 0.5])],
        "width": [pick(prng, widths), pick(prng, widths)],
        "seed": prng.next_int(1000),
    }


@generator("machine-learning/lstm")
def cell_and_sequence(prng: Prng) -> dict:
    """Weights in halves from -8 to 8, and sequences of one to eight values in [-1, 1]."""
    weights = [[(prng.next_int(33) - 16) / 2 for _ in range(3)] for _ in range(4)]
    sequence = [(prng.next_int(9) - 4) / 4 for _ in range(1 + prng.next_int(8))]
    return {"weights": weights, "sequence": sequence}


@generator("machine-learning/word2vec")
def corpus(prng: Prng) -> dict:
    """One to four sentences over a vocabulary of up to six words, at least one pair, any number of negatives."""
    words = ["cat", "dog", "milk", "runs", "red", "pear"][: 2 + prng.next_int(5)]
    sentences = []
    for _ in range(1 + prng.next_int(4)):
        sentences.append(" ".join(pick(prng, words) for _ in range(1 + prng.next_int(4))))
    if all(" " not in s for s in sentences):
        sentences[0] = sentences[0] + " " + pick(prng, words)  # at least one pair to train on
    vocabulary = []
    for s in sentences:
        for w in s.split(" "):
            if w not in vocabulary:
                vocabulary.append(w)
    return {
        "plane": SQUARE,
        "sentences": sentences,
        "groups": [prng.next_int(3) for _ in vocabulary],
        "window": 1 + prng.next_int(2),
        "negatives": prng.next_int(4),
        "rate": pick(prng, [0.05, 0.2, 1.0]),
        "epochs": 1 + prng.next_int(6),
        "every": 1 + prng.next_int(3),
        "seed": prng.next_int(1000),
    }


@generator("machine-learning/kalman-filter")
def track_and_readings(prng: Prng) -> dict:
    """One to twelve steps with gaps in the readings, any starting guess, and noise settings from tiny to large."""
    steps = 1 + prng.next_int(12)
    velocity = (prng.next_int(9) - 4) / 2
    truth = [velocity * (k + 1) for k in range(steps)]
    readings = [None if prng.next_int(4) == 0 else truth[k] + (prng.next_int(21) - 10) / 5 for k in range(steps)]
    return {
        "truth": truth,
        "readings": readings,
        "position": (prng.next_int(11) - 5) / 1,
        "velocity": (prng.next_int(5) - 2) / 1,
        "variance": pick(prng, [0.01, 1.0, 10.0, 1000.0]),
        "q_position": pick(prng, [0.0, 0.01, 1.0]),
        "q_velocity": pick(prng, [0.0, 0.01, 1.0]),
        "r": pick(prng, [0.01, 0.5, 2.25, 100.0]),
    }


@generator("machine-learning/particle-filter")
def corridor(prng: Prng) -> dict:
    """One to four doors, one to twelve particles, a robot that stays in the corridor, tiny sensor noise (weights
    that all underflow to 0) and no slip (identical copies after resampling)."""
    start = prng.next_int(21)
    moves = []
    x = start
    for _ in range(prng.next_int(6)):
        move = prng.next_int(5) - 2
        if 0 <= x + move <= 20:
            x += move
            moves.append(move)
    return {
        "plane": {"x_min": 0, "x_max": 20, "y_min": 0, "y_max": 1},
        "start": start,
        "moves": moves,
        "particles": 1 + prng.next_int(12),
        "sensor_noise": pick(prng, [0.05, 0.5, 2.0]),
        "motion_noise": pick(prng, [0.0, 0.3, 1.0]),
        "seed": prng.next_int(1000),
        "doors": [prng.next_int(21) for _ in range(1 + prng.next_int(4))],
        "resample": prng.next_int(3) != 0,
    }


@generator("machine-learning/metropolis-hastings")
def target_and_chain(prng: Prng) -> dict:
    """One to three bumps, starts on and off the chart, step sizes from tiny to huge, any split of shown steps."""
    bumps = [[(prng.next_int(17) - 8) / 2, pick(prng, [0.3, 0.8, 1.5]), pick(prng, [0.2, 0.6, 1.0])]
             for _ in range(1 + prng.next_int(3))]
    steps = 1 + prng.next_int(60)
    shown = 1 + prng.next_int(steps)
    return {
        "plane": {"x_min": -6, "x_max": 6, "y_min": 0, "y_max": 3.5},
        "bumps": bumps,
        "bins": 1 + prng.next_int(12),
        "steps": steps,
        "shown": shown,
        "every": 1 + prng.next_int(20),
        "seed": prng.next_int(1000),
        "start": (prng.next_int(29) - 14) / 2,
        "step_size": pick(prng, [0.1, 1.0, 5.0, 30.0]),
    }


@generator("machine-learning/t-sne")
def points_to_embed(prng: Prng) -> dict:
    """Two to seven points in two to four dimensions on a coarse lattice (coincident points are common), with
    perplexities below and above the number of neighbours."""
    n = 2 + prng.next_int(6)
    dims = 2 + prng.next_int(3)
    data = [[float(prng.next_int(5) - 2) for _ in range(dims)] for _ in range(n)]
    iterations = prng.next_int(30)
    return {
        "data": data,
        "names": ["p" + str(k + 1) for k in range(n)],
        "groups": [prng.next_int(3) for _ in range(n)],
        "perplexity": pick(prng, [1.0, 1.5, 2.0, 3.0, 10.0]),
        "plane": SQUARE,
        "seed": prng.next_int(1000),
        "iterations": iterations,
        "every": 1 + prng.next_int(10),
        "rate": pick(prng, [0.5, 2.0, 10.0]),
        "momentum": pick(prng, [0.0, 0.5, 0.8]),
        "early": prng.next_int(iterations + 1),
        "exaggeration": pick(prng, [1.0, 4.0, 12.0]),
    }
