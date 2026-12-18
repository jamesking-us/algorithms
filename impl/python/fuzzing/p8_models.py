from algoviz import Prng

from . import generator


def pick(prng: Prng, options: list):
    return options[prng.next_int(len(options))]


def matrix(prng: Prng, rows: int, cols: int, span: int) -> list[list[int]]:
    """Whole numbers from -span to span."""
    return [[prng.next_int(2 * span + 1) - span for _ in range(cols)] for _ in range(rows)]


@generator("language-models/kv-cache")
def tiny_head(prng: Prng) -> dict:
    """A random one-head model over two to six tokens with small whole-number weights (ties are common),
    and one to three requests: a later prompt is often an earlier one cut short, extended or edited."""
    vocabulary = ["a", "b", "c", "d", "e", "f"][: 2 + prng.next_int(5)]
    width = 2 + prng.next_int(2)
    requests = []
    prompt: list[str] = []
    for _ in range(1 + prng.next_int(3)):
        if len(prompt) > 0 and prng.next_int(4) != 0:
            prompt = prompt[: 1 + prng.next_int(len(prompt))]  # keep a prefix of the last prompt
            if prng.next_int(3) == 0:
                prompt[prng.next_int(len(prompt))] = pick(prng, vocabulary)
            prompt = prompt + [pick(prng, vocabulary) for _ in range(prng.next_int(3))]
        else:
            prompt = [pick(prng, vocabulary) for _ in range(1 + prng.next_int(4))]
        requests.append({"prompt": " ".join(prompt), "generate": prng.next_int(5)})
    return {
        "model": {
            "vocabulary": vocabulary,
            "embedding": matrix(prng, len(vocabulary), width, 2),
            "query": matrix(prng, 2, width, 2),
            "key": matrix(prng, 2, width, 2),
            "value": matrix(prng, 2, width, 2),
            "unembedding": matrix(prng, len(vocabulary), 2, 3),
        },
        "show_uncached": prng.next_int(2) == 0,
        "requests": requests,
    }


@generator("language-models/multi-head-attention")
def random_heads(prng: Prng) -> dict:
    """One to five tokens (repeats allowed), embeddings and projections on a quarter lattice so that equal
    scores are common, one to three heads of different widths, with or without the causal mask."""
    n = 1 + prng.next_int(5)
    width = 1 + prng.next_int(4)

    def lattice(rows: int, cols: int) -> list[list[float]]:
        return [[(prng.next_int(17) - 8) / 4 for _ in range(cols)] for _ in range(rows)]

    heads = []
    for h in range(1 + prng.next_int(3)):
        inner = 1 + prng.next_int(3)
        heads.append({
            "name": f"head {h + 1}",
            "query": lattice(inner, width),
            "key": lattice(inner, width),
            "value": lattice(1 + prng.next_int(2), width),
        })
    return {
        "causal": prng.next_int(3) != 0,
        "tokens": [pick(prng, ["a", "b", "c", "d"]) for _ in range(n)],
        "features": [f"f{c + 1}" for c in range(width)],
        "embeddings": lattice(n, width),
        "heads": heads,
    }


@generator("language-models/speculative-decoding")
def scripted_pair(prng: Prng) -> dict:
    """Two random lookup tables over a few tokens: the target keyed by one to four tokens, the draft by one.
    They agree by chance some of the time; either may end the text, loop, or have no entry at all."""
    words = ["a", "b", "c", "d", "e"][: 2 + prng.next_int(4)]
    target: dict[str, str] = {}
    for _ in range(prng.next_int(13)):
        key = " ".join(pick(prng, words) for _ in range(1 + prng.next_int(4)))
        target[key] = pick(prng, words + ["<end>"])
    draft: dict[str, str] = {}
    for word in words:
        roll = prng.next_int(6)
        if roll == 0:
            continue  # the draft has nothing to say after this token
        if roll <= 3 and word in target:
            draft[word] = target[word]  # agree with the target's one-token entry
        else:
            draft[word] = pick(prng, words + ["<end>"])
    return {
        "prompt": " ".join(pick(prng, words) for _ in range(1 + prng.next_int(3))),
        "k": 1 + prng.next_int(6),
        "max_tokens": 1 + prng.next_int(12),
        "costs": {"target": 1 + prng.next_int(20), "draft": prng.next_int(4)},
        "target": target,
        "draft": draft,
    }


@generator("language-models/continuous-batching")
def arrivals(prng: Prng) -> dict:
    """One to four slots and one to eight requests of one to six tokens, arriving in order: often several
    in the same step, sometimes after the server has gone idle."""
    step = 0
    requests = []
    for _ in range(1 + prng.next_int(8)):
        step += pick(prng, [0, 0, 0, 1, 1, 2, 5])
        requests.append([step, 1 + prng.next_int(6)])
    return {"slots": 1 + prng.next_int(4), "requests": requests}


@generator("language-models/context-packing")
def chunk_pool(prng: Prng) -> dict:
    """One to seven chunks whose costs are multiples of 50 tokens (so the table stays small), scores with
    many ties, and a budget from 50 to 1000 that may be smaller than a single chunk or larger than all."""
    chunks = []
    for i in range(1 + prng.next_int(7)):
        chunks.append([f"c{i + 1}", 50 * (1 + prng.next_int(10)), 1 + prng.next_int(pick(prng, [5, 40, 100]))])
    return {"budget": 50 * (1 + prng.next_int(20)), "chunks": chunks}


@generator("language-models/rotary-position-encoding")
def positions(prng: Prng) -> dict:
    """One to three pairs on a half lattice (zero vectors included), either encoding, and one to seven
    cases over positions 0 to 9, among them repeats of the same distance."""
    def vector() -> list[float]:
        return [(prng.next_int(9) - 4) / 2, (prng.next_int(9) - 4) / 2]

    pairs = []
    for _ in range(1 + prng.next_int(3)):
        pairs.append({"query": vector(), "key": vector(), "theta": pick(prng, [0.0, 0.1, 0.2, 0.7854, 1.0, 1.5708, 3.0])})
    cases = []
    for _ in range(1 + prng.next_int(7)):
        if len(cases) > 0 and prng.next_int(2) == 0:
            m, n = pick(prng, cases)
            shift = prng.next_int(4)
            cases.append([m + shift, n + shift])  # the same distance somewhere else
        else:
            cases.append([prng.next_int(7), prng.next_int(7)])
    return {
        "mode": pick(prng, ["rotary", "rotary", "additive"]),
        "plane": {"x_min": -3.5, "x_max": 3.5, "y_min": -3.5, "y_max": 3.5, "x_label": "x", "y_label": "y"},
        "pairs": pairs,
        "cases": cases,
    }


@generator("language-models/mixture-of-experts")
def gate_scores(prng: Prng) -> dict:
    """One to eight tokens and one to five experts, scores on a quarter lattice (ties are common), sometimes
    one expert favoured by every token, and a capacity from none to more than anyone needs."""
    tokens = 1 + prng.next_int(8)
    experts = 1 + prng.next_int(5)
    favourite = prng.next_int(experts) if prng.next_int(3) == 0 else -1
    values = []
    for _ in range(tokens):
        row = [(prng.next_int(13) - 4) / 4 for _ in range(experts)]
        if favourite >= 0:
            row[favourite] += 2.0
        values.append(row)
    return {
        "capacity": prng.next_int(tokens + 2),
        "gate": {
            "values": values,
            "row_labels": [f"t{i + 1}" for i in range(tokens)],
            "col_labels": [f"expert {e + 1}" for e in range(experts)],
        },
    }


@generator("language-models/output-watermarking")
def score_columns(prng: Prng) -> dict:
    """Two to eight tokens, one to fourteen steps of small whole-number scores (ties are common), any bias
    from none to more than the scores differ by, a green list of a quarter, half or three quarters, and up
    to four edits, some to a word outside the vocabulary."""
    vocabulary = ["a", "b", "c", "d", "e", "f", "g", "h"][: 2 + prng.next_int(7)]
    steps = 1 + prng.next_int(14)
    edits = []
    for _ in range(prng.next_int(5)):
        edits.append([prng.next_int(steps), pick(prng, vocabulary + ["zz"])])
    return {
        "key": pick(prng, ["k", "key-1", "another key"]),
        "start": "<s>",
        "bias": pick(prng, [0, 0, 1, 2, 3, 8]),
        "green_percent": pick(prng, [25, 50, 75]),
        "threshold": pick(prng, [1, 2, 2.5, 4]),
        "edits": edits,
        "scores": {
            "values": [[prng.next_int(7) for _ in range(steps)] for _ in vocabulary],
            "row_labels": vocabulary,
            "col_labels": [str(s + 1) for s in range(steps)],
        },
    }
