"""Byte-pair encoding, the bigram language model, temperature / top-k / top-p sampling, constrained decoding,
weight quantization, knowledge distillation and low-rank adaptation, each checked against an independent computation."""

import collections
import io
import json
import math
import re
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.language_models import byte_pair_encoding as bpe
from topics.language_models import constrained_decoding as cd
from topics.language_models import knowledge_distillation as kd
from topics.language_models import low_rank_adaptation as lora
from topics.language_models import n_gram_language_model as ngram
from topics.language_models import quantization as qz
from topics.language_models import temperature_sampling as ts

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "language-models/byte-pair-encoding": bpe,
    "language-models/n-gram-language-model": ngram,
    "language-models/temperature-sampling": ts,
    "language-models/constrained-decoding": cd,
    "language-models/quantization": qz,
    "language-models/knowledge-distillation": kd,
    "language-models/low-rank-adaptation": lora,
}

seeds = st.integers(0, 2**32)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def presets(topic: str) -> list[str]:
    return [entry["id"] for entry in json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]]


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def generated(topic: str, seed: int) -> dict:
    return GENERATORS[topic](Prng(seed))


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


def notes(events: list[dict]) -> list[str]:
    return [e["text"] for e in events if e["op"] == "note"]


def pushed(events: list[dict], id: str) -> list:
    return [e["value"] for e in events if e["op"] == "seq.push_back" and e["id"] == id]


def table_values(events: list[dict], id: str) -> dict[tuple[int, int], float]:
    """The numbers a table holds at the end of the run."""
    cells = {}
    for e in events:
        if e["op"] == "grid.new" and e["id"] == id and e.get("values"):
            for r, row in enumerate(e["values"]):
                for c, v in enumerate(row):
                    if v is not None:
                        cells[(r, c)] = v
        if e["op"] == "grid.set" and e["id"] == id:
            if e["value"] is None:
                cells.pop((e["r"], e["c"]), None)
            else:
                cells[(e["r"], e["c"])] = e["value"]
    return cells


def table_texts(events: list[dict], id: str) -> dict[tuple[int, int], str]:
    """The texts a table holds at the end of the run."""
    cells = {}
    for e in events:
        if e["op"] == "grid.text" and e["id"] == id:
            cells[(e["r"], e["c"])] = e["text"]
        if e["op"] == "grid.set" and e["id"] == id and e["value"] is None:
            cells.pop((e["r"], e["c"]), None)
    return cells


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = presets(topic)
        assert 3 <= len(listed) <= 4, topic
        for name in listed:
            assert 30 <= len(run_events(module, preset(topic, name))) <= 500, (topic, name)


def test_generators_produce_runnable_inputs():
    for topic, module in MODULES.items():
        for seed in range(30):
            assert len(run_events(module, generated(topic, seed))) > 0


# --- byte-pair encoding ------------------------------------------------------------------------------------


def reference_bpe(corpus: str, limit: int) -> tuple[list[tuple[str, str]], dict[str, str]]:
    """The textbook formulation on strings: each word is its symbols joined by spaces, a merge is a regular
    expression substitution. Returns the merges and every word's final split."""
    vocabulary = collections.Counter(" ".join(word) for word in corpus.split())
    merges = []
    for _ in range(limit):
        pairs = collections.Counter()
        for word, count in vocabulary.items():
            symbols = word.split()
            for a, b in zip(symbols, symbols[1:]):
                pairs[(a, b)] += count
        if not pairs:
            break
        best = max(pairs, key=pairs.get)  # the first of the most frequent, in the order the pairs were met
        pattern = re.compile(r"(?<!\S)" + re.escape(" ".join(best)) + r"(?!\S)")
        vocabulary = collections.Counter({pattern.sub("".join(best), word): count for word, count in vocabulary.items()})
        merges.append(best)
    return merges, {word.replace(" ", ""): word for word in vocabulary}


def reference_encode(word: str, merges: list[tuple[str, str]]) -> list[str]:
    """Greedy by rank: again and again merge the earliest-learned pair that occurs anywhere in the word."""
    rank = {pair: i for i, pair in enumerate(merges)}
    symbols = list(word)
    while True:
        present = [rank[pair] for pair in zip(symbols, symbols[1:]) if pair in rank]
        if not present:
            return symbols
        a, b = merges[min(present)]
        merged, i = [], 0
        while i < len(symbols):
            if i + 1 < len(symbols) and (symbols[i], symbols[i + 1]) == (a, b):
                merged.append(a + b)
                i += 2
            else:
                merged.append(symbols[i])
                i += 1
        symbols = merged


def bpe_outcome(events: list[dict]) -> tuple[list[str], list[tuple[str, str]], list[int]]:
    """The tokens by id, the merges and the encoded ids, read back from the trace."""
    vocabulary = table_texts(events, "vocabulary")
    size = 1 + max(c for (r, c) in vocabulary if r == bpe.TOKEN)
    tokens = [vocabulary[(bpe.TOKEN, k)] for k in range(size)]
    merges = [(vocabulary[(bpe.FROM_LEFT, k)], vocabulary[(bpe.FROM_RIGHT, k)])
              for k in range(size) if (bpe.FROM_LEFT, k) in vocabulary]
    return tokens, merges, pushed(events, "token ids")


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_bpe_training_matches_the_textbook_formulation(seed):
    input = generated("language-models/byte-pair-encoding", seed)
    events = run_events(bpe, input)
    tokens, merges, _ = bpe_outcome(events)
    expected, splits = reference_bpe(input["corpus"], input["merges"])
    assert merges == expected
    assert last_var(events, "merges") == (len(merges) if merges else None)
    assert len(set(tokens)) == len(tokens)
    assert tokens[len(tokens) - len(merges):] == [a + b for a, b in merges]
    # The words table ends as each distinct word's final split.
    shown = table_texts(events, "words")
    distinct = list(dict.fromkeys(input["corpus"].split()))
    for w, word in enumerate(distinct):
        row = [shown[(w, c)] for c in range(len(word)) if (w, c) in shown]
        assert row == splits[word].split()


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_bpe_encoding_matches_greedy_by_rank_and_decodes_back(seed):
    input = generated("language-models/byte-pair-encoding", seed)
    assume(input["encode"] != "")
    events = run_events(bpe, input)
    tokens, merges, ids = bpe_outcome(events)
    expected = []
    for word in input["encode"].split():
        expected += [tokens.index(s) if s in tokens else bpe.UNKNOWN for s in reference_encode(word, merges)]
    assert ids == expected
    if bpe.UNKNOWN not in ids:
        assert "".join(tokens[i] for i in ids) == input["encode"].replace(" ", "")


def test_bpe_training_words_encode_to_their_training_split():
    for name in presets("language-models/byte-pair-encoding"):
        input = preset("language-models/byte-pair-encoding", name)
        merges, splits = reference_bpe(input["corpus"], input["merges"])
        for word, split in splits.items():
            assert reference_encode(word, merges) == split.split()
            assert bpe.merge(list(word), "\0", "\0") == list(word)


def test_bpe_presets_show_what_their_titles_say():
    topic = "language-models/byte-pair-encoding"
    tokens, merges, ids = bpe_outcome(run_events(bpe, preset(topic, "classic")))
    assert [tokens[i] for i in ids] == ["low", "est", "new", "e", "r"]
    events = run_events(bpe, preset(topic, "every-word-a-token"))
    assert "Every word is one token: there is no pair left to merge" in notes(events)
    assert last_var(events, "merges") < preset(topic, "every-word-a-token")["merges"]
    _, _, ids = bpe_outcome(run_events(bpe, preset(topic, "unknown-letter")))
    assert ids.count(bpe.UNKNOWN) == 1


# --- bigram language model ---------------------------------------------------------------------------------


def reference_bigrams(corpus: list[str]) -> dict[str, dict[str, float]]:
    follows = collections.defaultdict(collections.Counter)
    for sentence in corpus:
        tokens = sentence.split() + [ngram.END]
        for a, b in zip(tokens, tokens[1:]):
            follows[a][b] += 1
    return {a: {b: count / sum(row.values()) for b, count in row.items()} for a, row in follows.items()}


def generated_text(events: list[dict]) -> list[str]:
    cells = table_texts(events, "output")
    return [cells[(0, c)] for c in sorted(c for (_, c) in cells)]


def ngram_vocabulary(events: list[dict]) -> list[str]:
    return next(e for e in events if e["op"] == "grid.new" and e["id"] == "probabilities")["col_labels"]


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_bigram_probabilities_are_relative_frequencies(seed):
    input = generated("language-models/n-gram-language-model", seed)
    events = run_events(ngram, input)
    vocabulary = ngram_vocabulary(events)
    expected = reference_bigrams(input["corpus"])
    cells = table_values(events, "probabilities")
    found = collections.defaultdict(dict)
    for (r, c), p in cells.items():
        found[vocabulary[r]][vocabulary[c]] = p
    assert found.keys() == expected.keys()
    for a in expected:
        assert found[a].keys() == expected[a].keys()
        assert math.isclose(sum(found[a].values()), 1.0, abs_tol=1e-12)
        for b in expected[a]:
            assert math.isclose(found[a][b], expected[a][b], abs_tol=1e-12)


@settings(max_examples=200, deadline=None)
@given(seed=seeds)
def test_generation_follows_the_table_and_respects_the_limit(seed):
    input = generated("language-models/n-gram-language-model", seed)
    events = run_events(ngram, input)
    vocabulary = ngram_vocabulary(events)
    model = reference_bigrams(input["corpus"])
    text = generated_text(events)
    prompt = input["prompt"].split()
    assert text[: len(prompt)] == prompt
    written = text[len(prompt):]
    assert len(written) <= input["max_tokens"]
    assert ngram.END not in written[:-1]
    # An independent replay: the same draws, the same order of slices, nothing else shared.
    prng = Prng(input["seed"])
    expected = list(prompt)
    for _ in range(input["max_tokens"]):
        row = model.get(expected[-1])
        if row is None:
            break
        options = [token for token in vocabulary if token in row]
        if input["mode"] == "greedy":
            choice = max(options, key=lambda token: row[token])
        else:
            draw = prng.next_double()
            edges = np.cumsum([row[token] for token in options])
            choice = options[min(int(np.searchsorted(edges, draw, side="right")), len(options) - 1)]
        expected.append(choice)
        if choice == ngram.END:
            break
    assert text == expected
    stopped_early = len(written) < input["max_tokens"]
    if stopped_early:
        assert text[-1] == ngram.END or text[-1] not in model


def test_sampling_frequencies_approach_the_probabilities():
    input = preset("language-models/n-gram-language-model", "sampled")
    events = run_events(ngram, input)
    vocabulary = ngram_vocabulary(events)
    model = reference_bigrams(input["corpus"])
    table = Tracer(io.StringIO()).table("p", vocabulary[:-1], vocabulary)
    for a, row in model.items():
        for b, p in row.items():
            table.set_real(vocabulary.index(a), vocabulary.index(b), p)
    prng = Prng(1)
    row = vocabulary.index("the")
    counts = collections.Counter(vocabulary[ngram.sample(table, row, prng.next_double())] for _ in range(20000))
    for token, p in model["the"].items():
        assert abs(counts[token] / 20000 - p) < 0.02


def test_ngram_presets_show_what_their_titles_say():
    topic = "language-models/n-gram-language-model"
    events = run_events(ngram, preset(topic, "greedy-loop"))
    text = generated_text(events)
    assert ngram.END not in text and len(text) == 1 + preset(topic, "greedy-loop")["max_tokens"]
    assert any("limit of 10 output tokens" in note for note in notes(events))
    first = generated_text(run_events(ngram, preset(topic, "sampled")))
    second = generated_text(run_events(ngram, preset(topic, "sampled-again")))
    assert first != second and first[-1] == ngram.END and second[-1] == ngram.END
    events = run_events(ngram, preset(topic, "unknown-word"))
    assert generated_text(events) == preset(topic, "unknown-word")["prompt"].split()


# --- temperature, top-k, top-p -----------------------------------------------------------------------------

score_lists = st.lists(st.integers(-40, 40).map(lambda v: v / 8), min_size=2, max_size=8)


@settings(max_examples=200, deadline=None)
@given(scores=score_lists, temperature=st.sampled_from([0.05, 0.3, 0.7, 1.0, 1.5, 4.0]))
def test_softmax_with_temperature_matches_numpy(scores, temperature):
    p = ts.softmax(scores, temperature)
    z = np.array(scores) / temperature
    expected = np.exp(z - np.logaddexp.reduce(z))
    assert np.allclose(p, expected, atol=1e-12)
    # A cooler distribution is sharper: its top probability is at least as large.
    assert max(ts.softmax(scores, temperature / 2)) >= max(p) - 1e-12
    assert ts.softmax(scores, 0.0) == [1.0 if i == int(np.argmax(scores)) else 0.0 for i in range(len(scores))]


@settings(max_examples=200, deadline=None)
@given(scores=score_lists, k=st.integers(1, 8), mass=st.sampled_from([0.05, 0.3, 0.5, 0.8, 0.95, 0.999]))
def test_cut_offs_keep_the_right_tokens_and_their_ratios(scores, k, mass):
    p = ts.softmax(scores, 1.0)
    order = sorted(range(len(p)), key=lambda i: (-p[i], i))
    kept = ts.top_k(p, k)
    assert {i for i in range(len(p)) if kept[i] > 0.0} == set(order[:k])
    nucleus = ts.top_p(p, mass)
    survivors = {i for i in range(len(p)) if nucleus[i] > 0.0}
    # The nucleus is the shortest prefix of the ranking that holds `mass`.
    size = next(m for m in range(1, len(p) + 1) if math.fsum(p[i] for i in order[:m]) >= mass - 1e-12)
    assert abs(len(survivors) - size) <= (1 if abs(math.fsum(p[i] for i in order[:size]) - mass) < 1e-9 else 0)
    assert survivors == set(order[: len(survivors)])
    for cut in (kept, nucleus):
        assert math.isclose(sum(cut), 1.0, abs_tol=1e-12)
        alive = [i for i in range(len(p)) if cut[i] > 0.0]
        for i in alive:
            assert math.isclose(cut[i] / cut[alive[0]], p[i] / p[alive[0]], rel_tol=1e-9)


@settings(max_examples=100, deadline=None)
@given(scores=score_lists, seed=seeds)
def test_pick_draws_in_proportion(scores, seed):
    p = ts.softmax(scores, 1.0)
    edges = np.cumsum(p)
    prng = Prng(seed)
    for _ in range(50):
        draw = prng.next_double()
        assert ts.pick(p, draw) == min(int(np.searchsorted(edges, draw, side="right")), len(p) - 1)
    counts = collections.Counter(ts.pick(p, prng.next_double()) for _ in range(4000))
    for i in range(len(p)):
        assert abs(counts[i] / 4000 - p[i]) < 0.05


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_draws_only_land_on_tokens_that_survived(seed):
    input = generated("language-models/temperature-sampling", seed)
    events = run_events(ts, input)
    scores = input["scores"]["values"][0]
    tokens = input["scores"]["col_labels"]
    n = len(scores)
    p = np.exp(np.array(scores) / input["temperature"] - np.logaddexp.reduce(np.array(scores) / input["temperature"])) \
        if input["temperature"] > 0 else np.eye(n)[int(np.argmax(scores))]
    order = sorted(range(n), key=lambda i: (-p[i], i))
    alive = set(i for i in range(n) if p[i] > 0)
    if 0 < input["top_k"] < n:
        alive &= set(order[: input["top_k"]])
    drawn = [e["text"] for e in events if e["op"] == "grid.text" and e["id"] == "outputs"]
    assert len(drawn) == input["draws"]
    assert all(tokens.index(token) in alive for token in drawn)
    if input["temperature"] == 0:
        assert set(drawn) <= {tokens[int(np.argmax(scores))]}
    if input["draws"] > 0:
        rows = next(e for e in events if e["op"] == "grid.new" and e["id"] == "scores")["rows"]
        rows += sum(1 for e in events if e["op"] == "grid.add_row" and e["id"] == "scores")
        tally = {c: v for (r, c), v in table_values(events, "scores").items() if r == rows - 1}
        assert tally == {tokens.index(token): count for token, count in collections.Counter(drawn).items()}


def test_temperature_presets_show_what_their_titles_say():
    topic = "language-models/temperature-sampling"
    different = {}
    for name in presets(topic):
        events = run_events(ts, preset(topic, name))
        different[name] = len({e["text"] for e in events if e["op"] == "grid.text" and e["id"] == "outputs"})
    assert different["near-zero"] == 1
    assert different["near-zero"] < different["temperature-1"] < different["hot"]
    assert different["hot-trimmed"] < different["hot"]


# --- constrained decoding ----------------------------------------------------------------------------------


def accepts(input: dict, text: list[str]) -> bool:
    """An independent acceptor: follow the arrows as a dictionary lookup over (state, token)."""
    tokens = input["scores"]["col_labels"]

    def matches(kind: str, token: str) -> bool:
        if kind == "string":
            return token.startswith('"')
        if kind == "number":
            return re.fullmatch(r"-?[0-9]+", token) is not None
        return kind == token

    delta = {}
    for (u, v), kind in zip(input["machine"]["edges"], input["kinds"]):
        for token in tokens + [cd.END]:
            if matches(kind, token):
                delta.setdefault((u, token), v)
    state = 0
    for token in text + [cd.END]:
        if (state, token) not in delta:
            return False
        state = delta[(state, token)]
    return state == input["accept"]


def cd_outcome(events: list[dict]) -> tuple[list[str], list[str]]:
    return pushed(events, "unconstrained output"), pushed(events, "constrained output")


def without_end(tokens: list[str]) -> list[str]:
    return [token for token in tokens if token != cd.END]


@settings(max_examples=200, deadline=None)
@given(name=st.sampled_from(["wrong-type", "already-valid", "trailing-comma", "cut-short"]),
       noise=st.lists(st.integers(-30, 30), min_size=150, max_size=150), steps=st.integers(1, 14))
def test_constrained_output_always_parses(name, noise, steps):
    """Any scores at all over the preset machines: whatever the constrained decoder finishes, the machine accepts."""
    input = preset("language-models/constrained-decoding", name)
    columns = len(input["scores"]["col_labels"])
    input["scores"]["values"] = [[noise[(r * columns + c) % len(noise)] / 10 for c in range(columns)] for r in range(steps)]
    input["scores"]["row_labels"] = [f"step {r + 1}" for r in range(steps)]
    events = run_events(cd, input)
    free, masked = cd_outcome(events)
    values = np.array(input["scores"]["values"])
    tokens = input["scores"]["col_labels"]
    # Unconstrained decoding is the row-wise argmax, cut at the end token.
    expected = []
    for r in range(steps):
        expected.append(tokens[int(np.argmax(values[r]))])
        if expected[-1] == cd.END:
            break
    assert free == expected
    finished = any(note.startswith("The constrained text") for note in notes(events))
    assert finished == (len(masked) > 0 and masked[-1] == cd.END)
    if finished:
        assert accepts(input, without_end(masked))
    else:
        assert any("ran out" in note or "stuck" in note for note in notes(events))
    # Every prefix the constrained decoder writes can still be completed: no token was taken without an arrow.
    arrows = collections.defaultdict(list)
    for (u, v), kind in zip(input["machine"]["edges"], input["kinds"]):
        arrows[u].append((v, kind))
    state = 0
    for r, token in enumerate(masked):
        allowed = [c for c in range(columns) if any(cd.fits(kind, tokens[c]) for _, kind in arrows[state])]
        assert token == tokens[max(allowed, key=lambda c: (values[r][c], -c))]
        state = next(v for v, kind in arrows[state] if cd.fits(kind, token))
    # When the free choice happens to be valid, the mask changes nothing.
    if free[-1] == cd.END and accepts(input, without_end(free)):
        assert masked == free
        assert any(note.startswith("The unconstrained text") for note in notes(events))
    else:
        assert not any(note.startswith("The unconstrained text") for note in notes(events))


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_constrained_decoding_on_random_machines(seed):
    input = generated("language-models/constrained-decoding", seed)
    events = run_events(cd, input)
    _, masked = cd_outcome(events)
    tokens = input["scores"]["col_labels"]
    arrows = collections.defaultdict(list)
    for (u, v), kind in zip(input["machine"]["edges"], input["kinds"]):
        arrows[u].append((v, kind))
    state = 0
    for token in masked:
        targets = [v for v, kind in arrows[state] if cd.fits(kind, token)]
        assert len(targets) > 0, "the decoder wrote a token no arrow accepts"
        state = targets[0]
    finished = any(note.startswith("The constrained text") for note in notes(events))
    assert finished == (state == input["accept"] and len(masked) > 0)
    rejected = sum(1 for e in events if e["op"] == "grid.mark" and e["state"] == "rejected")
    assert rejected <= len(tokens) * len(input["scores"]["values"])


def test_constrained_presets_show_what_their_titles_say():
    topic = "language-models/constrained-decoding"
    outcome = {}
    for name in presets(topic):
        input = preset(topic, name)
        events = run_events(cd, input)
        free, masked = cd_outcome(events)
        outcome[name] = (free[-1] == cd.END and accepts(input, without_end(free)),
                         masked[-1] == cd.END and accepts(input, without_end(masked)))
    assert outcome["wrong-type"] == (False, True)
    assert outcome["already-valid"] == (True, True)
    assert outcome["trailing-comma"] == (False, True)
    assert outcome["cut-short"] == (False, False)


# --- quantization ------------------------------------------------------------------------------------------

weight_lists = st.lists(st.integers(-400, 400).map(lambda v: v / 100), min_size=1, max_size=10)


@settings(max_examples=300, deadline=None)
@given(weights=weight_lists, bits=st.integers(1, 8))
def test_every_code_is_the_nearest_level(weights, bits):
    scale, zero_point = qz.calibrate(weights, bits)
    levels = 2**bits - 1
    span = max(0.0, max(weights)) - min(0.0, min(weights))
    assert math.isclose(scale, span / levels if span > 0 else 1.0, rel_tol=1e-12)
    assert 0 <= zero_point <= levels
    assert qz.dequantize(qz.quantize(0.0, scale, zero_point, bits), scale, zero_point) == 0.0
    grid = (np.arange(levels + 1) - zero_point) * scale
    for w in weights:
        code = qz.quantize(w, scale, zero_point, bits)
        assert 0 <= code <= levels
        error = abs(qz.dequantize(code, scale, zero_point) - w)
        assert error <= np.min(np.abs(grid - w)) + 1e-12  # no other code is closer
        assert error <= scale / 2 + 1e-12


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_quantized_outputs_match_numpy(seed):
    input = generated("language-models/quantization", seed)
    events = run_events(qz, input)
    weights = np.array(input["weights"]["values"][0])
    n = len(weights)
    cells = table_values(events, "weights")
    outputs = table_values(events, "outputs")
    xs = np.array(input["inputs"]).reshape(len(input["inputs"]), n)
    for j in range(len(xs)):
        assert math.isclose(outputs[(j, 0)], float(xs[j] @ weights), abs_tol=1e-9)
    flipped = {(e["r"], e["c"]) for e in events if e["op"] == "grid.mark" and e["id"] == "outputs"}
    for k, bits in enumerate(input["bits"]):
        levels = 2**bits - 1
        low, high = min(0.0, weights.min()), max(0.0, weights.max())
        scale = (high - low) / levels if high > low else 1.0
        zero_point = int(np.floor(-low / scale + 0.5))
        codes = np.clip(np.floor(weights / scale + 0.5) + zero_point, 0, levels)
        restored = (codes - zero_point) * scale
        assert [cells[(1 + 2 * k, i)] for i in range(n)] == list(codes)
        assert np.allclose([cells[(2 + 2 * k, i)] for i in range(n)], restored, atol=1e-12)
        for j in range(len(xs)):
            assert math.isclose(outputs[(j, k + 1)], float(xs[j] @ restored), abs_tol=1e-9)
            assert ((j, k + 1) in flipped) == ((outputs[(j, k + 1)] >= 0) != (outputs[(j, 0)] >= 0))
    assert last_var(events, "memory (bits)") == input["bits"][-1] * n


def test_quantization_presets_show_what_their_titles_say():
    topic = "language-models/quantization"
    worst = {}
    for name in presets(topic):
        events = run_events(qz, preset(topic, name))
        errors = [e["value"] for e in events if e["op"] == "var" and e["name"] == "largest error"]
        assert errors == sorted(errors), name  # fewer bits, larger worst error
        flips = [e["c"] for e in events if e["op"] == "grid.mark" and e["id"] == "outputs"]
        assert len(flips) > 0 and 1 not in flips, name  # 8 bits never flips a sign here; fewer bits do
        worst[name] = errors
    # One far weight stretches the range: the same number of bits buys less precision for the rest.
    assert worst["outlier"][0] > 2 * worst["spread"][0]


# --- knowledge distillation --------------------------------------------------------------------------------


class Quiet:
    """Stands in for the plane and the plot when only the numbers of the training loop are wanted."""

    def x_min(self): return -5.0
    def x_max(self): return 5.0
    def y_min(self): return -5.0
    def y_max(self): return 5.0
    def path(self, *args, **kwargs): pass
    def add(self, *args, **kwargs): pass


def np_softmax(z: np.ndarray) -> np.ndarray:
    return np.exp(z - np.logaddexp.reduce(z, axis=-1, keepdims=True))


def student_loss(weights: np.ndarray, points: np.ndarray, targets: np.ndarray, temperature: float) -> float:
    """The cross-entropy between the targets and the student's probabilities at the temperature, times T²."""
    z = (points @ weights[:, :2].T + weights[:, 2]) / temperature
    log_p = z - np.logaddexp.reduce(z, axis=1, keepdims=True)
    return float(-(targets * log_p).sum(axis=1).mean()) * temperature * temperature


@settings(max_examples=150, deadline=None)
@given(scores=st.lists(st.integers(-24, 24).map(lambda v: v / 4), min_size=2, max_size=5),
       temperature=st.sampled_from([0.5, 1.0, 2.0, 4.0, 10.0]))
def test_soften_matches_numpy_and_flattens_with_temperature(scores, temperature):
    p = kd.soften(scores, temperature)
    assert np.allclose(p, np_softmax(np.array(scores) / temperature), atol=1e-12)
    hotter = kd.soften(scores, temperature * 2)
    assert max(hotter) <= max(p) + 1e-12
    assert int(np.argmax(p)) == kd.top_class(scores)


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_one_epoch_is_one_step_down_the_numerical_gradient(seed):
    input = generated("language-models/knowledge-distillation", seed)
    points = [(float(x), float(y)) for x, y, _ in input["train"]]
    teacher = [[float(s) for s in scores] for _, _, scores in input["train"]]
    temperature = float(input["temperature"])
    targets = [kd.soften(scores, temperature) for scores in teacher]
    quiet = Quiet()
    task = kd.Task(points=points, teacher=teacher, held_out=points, held_out_teacher=teacher,
                   rate=input["learning_rate"], epochs=1, every=1)
    weights = kd.train("soft targets", targets, temperature, task, quiet, quiet, Tracer(io.StringIO()))
    classes = len(teacher[0])
    zero = np.zeros((classes, 3))
    slope = np.zeros((classes, 3))
    h = 1e-6
    for k in range(classes):
        for m in range(3):
            up, down = zero.copy(), zero.copy()
            up[k, m] += h
            down[k, m] -= h
            slope[k, m] = (student_loss(up, np.array(points), np.array(targets), temperature)
                           - student_loss(down, np.array(points), np.array(targets), temperature)) / (2 * h)
    assert np.allclose(weights, -input["learning_rate"] * slope, atol=1e-6)


@settings(max_examples=80, deadline=None)
@given(seed=seeds)
def test_reported_results_match_numpy(seed):
    input = generated("language-models/knowledge-distillation", seed)
    events = run_events(kd, input)
    points = np.array([[x, y] for x, y, _ in input["train"]], dtype=float)
    teacher = np.array([scores for _, _, scores in input["train"]], dtype=float)
    held = np.array([[x, y] for x, y, _ in input["held_out"]], dtype=float)
    held_teacher = np.array([scores for _, _, scores in input["held_out"]], dtype=float)
    classes = teacher.shape[1]
    results = table_values(events, "results")
    hard = np.eye(classes)[[kd.top_class(list(scores)) for scores in teacher]]
    soft = np_softmax(teacher / input["temperature"])
    for row, (targets, temperature) in enumerate([(hard, 1.0), (soft, float(input["temperature"]))]):
        weights = np.zeros((classes, 3))
        features = np.hstack([points, np.ones((len(points), 1))])
        for _ in range(input["epochs"]):
            p = np_softmax(features @ weights.T / temperature)
            weights -= input["learning_rate"] * temperature * (p - targets).T @ features / len(points)
        z = held @ weights[:, :2].T + weights[:, 2]
        q = np_softmax(held_teacher)
        loss = float(-(q * (z - np.logaddexp.reduce(z, axis=1, keepdims=True))).sum(axis=1).mean())
        assert math.isclose(results[(row, kd.LOSS)], loss, rel_tol=1e-9, abs_tol=1e-9)
        # Gibbs: no student can be closer to the teacher than the teacher's own entropy.
        entropy = float(-(q * np.log(q)).sum(axis=1).mean())
        assert results[(row, kd.LOSS)] >= entropy - 1e-9
        margins = np.sort(z, axis=1)
        if np.all(margins[:, -1] - margins[:, -2] > 1e-9):  # no near-tie in the student's own ranking
            disagreements = int(sum(int(np.argmax(z[i])) != kd.top_class(list(held_teacher[i])) for i in range(len(held))))
            assert results[(row, kd.WRONG)] == disagreements


def test_distillation_presets_show_what_their_titles_say():
    topic = "language-models/knowledge-distillation"
    found = {}
    for name in presets(topic):
        results = table_values(run_events(kd, preset(topic, name)), "results")
        found[name] = (results[(0, kd.WRONG)], results[(1, kd.WRONG)], results[(0, kd.LOSS)], results[(1, kd.LOSS)])
    assert found["soft-teacher"][:2] == (3, 0) and found["soft-teacher"][3] < found["soft-teacher"][2]
    assert found["confident-teacher"][:2] == (3, 3)
    assert found["confident-teacher-softened"][:2] == (3, 0)
    assert found["more-labels"][:2] == (0, 0)


# --- low-rank adaptation -----------------------------------------------------------------------------------


def lora_task(input: dict):
    """The adapter and the examples exactly as run() builds them."""
    frozen = [[float(v) for v in row] for row in input["frozen"]["values"]]
    wanted = [[float(v) for v in row] for row in input["wanted"]["values"]]
    prng = Prng(input["seed"])
    model = lora.Adapter([row[:] for row in frozen], input["rank"], prng)
    goal = np.array(frozen) + np.array(wanted)
    xs = [[prng.next_double() * 2.0 - 1.0 for _ in range(len(frozen[0]))] for _ in range(input["examples"])]
    ys = [list(goal @ np.array(x)) for x in xs]
    return model, frozen, wanted, xs, ys


def np_loss(frozen, b, a, xs, ys) -> float:
    out = np.array(xs) @ (np.array(frozen) + np.array(b) @ np.array(a)).T
    return float(((out - np.array(ys)) ** 2).sum() / (2 * len(xs)))


@settings(max_examples=80, deadline=None)
@given(seed=seeds, warm=st.integers(0, 3))
def test_lora_step_follows_the_numerical_gradient_and_never_touches_w(seed, warm):
    input = generated("language-models/low-rank-adaptation", seed)
    model, frozen, _, xs, ys = lora_task(input)
    for _ in range(warm):  # B starts at zero, where A's slope vanishes: take a few steps first
        model.step(xs, ys, 0.05)
    assert math.isclose(model.loss(xs, ys), np_loss(frozen, model.b, model.a, xs, ys), rel_tol=1e-9, abs_tol=1e-12)
    a0, b0 = np.array(model.a), np.array(model.b)
    h = 1e-6
    slope_a, slope_b = np.zeros_like(a0), np.zeros_like(b0)
    for index in np.ndindex(*a0.shape):
        up, down = a0.copy(), a0.copy()
        up[index] += h
        down[index] -= h
        slope_a[index] = (np_loss(frozen, b0, up, xs, ys) - np_loss(frozen, b0, down, xs, ys)) / (2 * h)
    for index in np.ndindex(*b0.shape):
        up, down = b0.copy(), b0.copy()
        up[index] += h
        down[index] -= h
        slope_b[index] = (np_loss(frozen, up, a0, xs, ys) - np_loss(frozen, down, a0, xs, ys)) / (2 * h)
    rate = 0.03
    model.step(xs, ys, rate)
    assert np.allclose(model.a, a0 - rate * slope_a, atol=1e-6)
    assert np.allclose(model.b, b0 - rate * slope_b, atol=1e-6)
    assert model.frozen == frozen
    assert np.allclose(lora.product(model.b, model.a), np.array(model.b) @ np.array(model.a), atol=1e-12)


@settings(max_examples=80, deadline=None)
@given(seed=seeds)
def test_lora_trace_shows_a_low_rank_update(seed):
    input = generated("language-models/low-rank-adaptation", seed)
    events = run_events(lora, input)
    outputs, inputs = len(input["frozen"]["values"]), len(input["frozen"]["values"][0])

    def matrix(id: str, rows: int, cols: int) -> np.ndarray:
        cells = table_values(events, id)
        return np.array([[cells[(r, c)] for c in range(cols)] for r in range(rows)])

    b = matrix("B", outputs, input["rank"])
    a = matrix("A", input["rank"], inputs)
    update = matrix("B·A", outputs, inputs)
    assert np.allclose(update, b @ a, atol=1e-12)
    assert np.linalg.matrix_rank(update, tol=1e-9) <= min(input["rank"], outputs, inputs)
    assert np.array_equal(matrix("W (frozen)", outputs, inputs), np.array(input["frozen"]["values"], dtype=float))
    assert not any(e["op"] == "grid.set" and e["id"] in ("W (frozen)", "wanted change") for e in events)
    assert last_var(events, "numbers trained") == input["rank"] * (outputs + inputs)
    assert math.isclose(last_var(events, "largest gap"), float(np.abs(update - np.array(input["wanted"]["values"])).max()),
                        abs_tol=1e-12)
    # The same training with numpy, from the same draws.
    model, frozen, _, xs, ys = lora_task(input)
    a_np, b_np = np.array(model.a), np.array(model.b)
    x, y = np.array(xs), np.array(ys)
    for _ in range(input["epochs"]):
        error = x @ (np.array(frozen) + b_np @ a_np).T - y
        step_b = error.T @ (x @ a_np.T) / len(xs)
        step_a = b_np.T @ error.T @ x / len(xs)
        a_np = a_np - input["learning_rate"] * step_a
        b_np = b_np - input["learning_rate"] * step_b
    assert np.allclose(a, a_np, atol=1e-9) and np.allclose(b, b_np, atol=1e-9)


def test_lora_presets_show_what_their_titles_say():
    topic = "language-models/low-rank-adaptation"
    gaps, losses = {}, {}
    for name in presets(topic):
        input = preset(topic, name)
        events = run_events(lora, input)
        gaps[name] = last_var(events, "largest gap")
        losses[name] = last_var(events, "loss")
        curve = [e["y"] for e in events if e["op"] == "plot.add"]
        assert all(later <= earlier + 1e-12 for earlier, later in zip(curve, curve[1:])), name
        assert np.linalg.matrix_rank(np.array(input["wanted"]["values"])) == (1 if name == "rank-one-fits" else 2)
    assert gaps["rank-one-fits"] < 0.05 and gaps["rank-two-fits"] < 0.05
    assert gaps["rank-too-small"] > 0.3 and losses["rank-too-small"] > 10 * losses["rank-two-fits"]
