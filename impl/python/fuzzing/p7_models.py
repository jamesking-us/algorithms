from algoviz import Prng

from . import generator


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


@generator("language-models/byte-pair-encoding")
def tiny_corpus(prng: Prng) -> dict:
    """One to eight words over a few letters (repeats and one-letter words are common), up to eight merges,
    and up to three words to encode, some with a letter the corpus never had."""
    letters = "abcd"[: 1 + prng.next_int(4)]

    def word(alphabet: str) -> str:
        return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(1 + prng.next_int(6)))

    corpus = [word(letters) for _ in range(1 + prng.next_int(8))]
    encode = [word(letters + "z" if prng.next_int(4) == 0 else letters) for _ in range(prng.next_int(4))]
    return {"corpus": " ".join(corpus), "merges": prng.next_int(9), "encode": " ".join(encode)}


@generator("language-models/n-gram-language-model")
def tiny_sentences(prng: Prng) -> dict:
    """One to four short sentences over a few words, a prompt of one or two tokens (sometimes unknown),
    greedy or sampled, with a limit from 0 to 10 tokens."""
    words = ["a", "b", "c", "d", "e"][: 1 + prng.next_int(5)]
    corpus = []
    for _ in range(1 + prng.next_int(4)):
        corpus.append(" ".join(pick(prng, words) for _ in range(1 + prng.next_int(6))))
    prompt = [pick(prng, words + ["zz"]) for _ in range(1 + prng.next_int(2))]
    return {
        "corpus": corpus,
        "prompt": " ".join(prompt),
        "max_tokens": prng.next_int(11),
        "mode": pick(prng, ["greedy", "sample"]),
        "seed": prng.next_int(1000),
    }


@generator("language-models/temperature-sampling")
def score_table(prng: Prng) -> dict:
    """Two to seven tokens with scores on a coarse lattice (ties are common), any temperature from 0 up,
    any top-k (including none and more than there are tokens), any top-p, zero to eight draws."""
    n = 2 + prng.next_int(6)
    tokens = ["a", "b", "c", "d", "e", "f", "g"][:n]
    scores = [(prng.next_int(29) - 8) / 4 for _ in range(n)]
    temperatures = [0, 0.1, 0.5, 1, 2, 5]
    return {
        "prompt": "x",
        "scores": {"values": [scores], "row_labels": ["score"], "col_labels": tokens},
        "plane": {"x_min": 0, "x_max": n, "y_min": 0, "y_max": 1, "x_label": "token", "y_label": "probability"},
        "compare": [pick(prng, temperatures) for _ in range(prng.next_int(5))],
        "temperature": pick(prng, temperatures),
        "top_k": prng.next_int(n + 2),
        "top_p": pick(prng, [0.1, 0.5, 0.8, 0.95, 1.0]),
        "draws": prng.next_int(9),
        "seed": prng.next_int(1000),
    }


@generator("language-models/constrained-decoding")
def random_machine(prng: Prng) -> dict:
    """A chain of two to seven states with a few extra arrows (loops, jumps back and forward), a vocabulary
    that may lack tokens the machine needs, and one to ten steps of scores with ties."""
    pool = ["{", "}", "[", "]", ":", ",", '"k"', '"v"', '"w"', "1", "-2", "30", "true", "<end>"]
    tokens = [token for token in pool if prng.next_int(4) != 0]
    if len(tokens) == 0:
        tokens = ["{"]
    kinds_pool = ["{", "}", "[", "]", ":", ",", '"k"', "string", "number", "true", "<end>"]
    states = 2 + prng.next_int(6)
    edges = [[s, s + 1] for s in range(states - 1)]
    for _ in range(prng.next_int(4)):
        edge = [prng.next_int(states), prng.next_int(states)]
        if edge not in edges:
            edges.append(edge)
    kinds = [pick(prng, kinds_pool) for _ in edges]
    nodes = [{"label": str(s), "x": round(0.08 + 0.84 * s / (states - 1), 3), "y": 0.3 + 0.4 * (s % 2)}
             for s in range(states)]
    steps = 1 + prng.next_int(10)
    values = [[(prng.next_int(21) - 10) / 10 for _ in tokens] for _ in range(steps)]
    return {
        "scores": {"values": values, "row_labels": [f"step {s + 1}" for s in range(steps)], "col_labels": tokens},
        "machine": {"directed": True, "nodes": nodes, "edges": edges},
        "kinds": kinds,
        "accept": states - 1,
    }


@generator("language-models/quantization")
def small_weights(prng: Prng) -> dict:
    """One to eight weights on a lattice (all zero, all of one sign and repeats all happen), up to four test
    inputs, and one to three different widths from 1 to 8 bits."""
    n = 1 + prng.next_int(8)
    style = prng.next_int(4)
    weights = []
    for _ in range(n):
        if style == 0:
            weights.append(0.0)
        elif style == 1:
            weights.append(prng.next_int(41) / 20)
        else:
            weights.append((prng.next_int(81) - 40) / 20)
    widths = [1, 2, 3, 4, 8]
    prng.shuffle(widths)
    return {
        "weights": {"values": [weights], "row_labels": ["weight"], "col_labels": [f"w{i + 1}" for i in range(n)]},
        "inputs": [[(prng.next_int(5) - 2) / 2 for _ in range(n)] for _ in range(prng.next_int(5))],
        "bits": widths[: 1 + prng.next_int(3)],
    }


@generator("language-models/knowledge-distillation")
def teacher_table(prng: Prng) -> dict:
    """Two or three classes, one to eight training points and one to six held-out points with teacher scores on
    a lattice (ties and repeated points happen), a few epochs at any of four temperatures."""
    classes = 2 + prng.next_int(2)

    def points(count: int) -> list:
        return [[(prng.next_int(19) - 9) / 2, (prng.next_int(19) - 9) / 2,
                 [(prng.next_int(17) - 8) / 2 for _ in range(classes)]] for _ in range(count)]

    return {
        "plane": {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5, "x_label": "x", "y_label": "y"},
        "train": points(1 + prng.next_int(8)),
        "held_out": points(1 + prng.next_int(6)),
        "temperature": pick(prng, [0.5, 1, 2, 4]),
        "learning_rate": pick(prng, [0.05, 0.1, 0.3]),
        "epochs": 1 + prng.next_int(12),
        "every": 1 + prng.next_int(5),
    }


@generator("language-models/low-rank-adaptation")
def small_layer(prng: Prng) -> dict:
    """A layer of up to four outputs and five inputs, a wanted change of any rank, an adapter of rank one to
    three (sometimes more than the layer has rows or columns), a few examples and epochs."""
    outputs = 1 + prng.next_int(4)
    inputs = 1 + prng.next_int(5)

    def matrix() -> dict:
        return {
            "values": [[(prng.next_int(5) - 2) / 2 for _ in range(inputs)] for _ in range(outputs)],
            "row_labels": [str(r + 1) for r in range(outputs)],
            "col_labels": [str(c + 1) for c in range(inputs)],
        }

    return {
        "frozen": matrix(),
        "wanted": matrix(),
        "rank": 1 + prng.next_int(3),
        "examples": 1 + prng.next_int(6),
        "seed": prng.next_int(1000),
        "learning_rate": pick(prng, [0.01, 0.05, 0.1]),
        "epochs": 1 + prng.next_int(12),
        "every": 1 + prng.next_int(5),
        "plot_every": 1 + prng.next_int(4),
    }
