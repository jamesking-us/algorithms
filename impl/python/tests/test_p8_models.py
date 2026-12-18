"""The key-value cache, causal multi-head attention, speculative decoding, continuous batching, context packing,
rotary position encoding, mixture-of-experts routing and output watermarking, each checked against an
independent computation."""

import cmath
import heapq
import io
import itertools
import json
import math
from fractions import Fraction
from pathlib import Path

import numpy as np
from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.language_models import context_packing as cp
from topics.language_models import continuous_batching as cb
from topics.language_models import kv_cache as kv
from topics.language_models import mixture_of_experts as moe
from topics.language_models import multi_head_attention as mha
from topics.language_models import output_watermarking as wm
from topics.language_models import rotary_position_encoding as rope
from topics.language_models import speculative_decoding as sd

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "language-models/kv-cache": kv,
    "language-models/multi-head-attention": mha,
    "language-models/speculative-decoding": sd,
    "language-models/continuous-batching": cb,
    "language-models/context-packing": cp,
    "language-models/rotary-position-encoding": rope,
    "language-models/mixture-of-experts": moe,
    "language-models/output-watermarking": wm,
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
    return {(e["r"], e["c"]): e["text"] for e in events if e["op"] == "grid.text" and e["id"] == id}


def table_marks(events: list[dict], id: str) -> dict[tuple[int, int], str]:
    """The state every cell of a table ends in."""
    return {(e["r"], e["c"]): e["state"] for e in events if e["op"] == "grid.mark" and e["id"] == id}


def array_values(events: list[dict], id: str) -> list[int]:
    values: list[int] = []
    for e in events:
        if e["op"] == "array.new" and e["id"] == id:
            values = list(e["values"])
        if e["op"] == "array.set" and e["id"] == id:
            values[e["i"]] = e["value"]
    return values


def plotted(events: list[dict], id: str, series: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plot.add" and e["id"] == id and e["series"] == series]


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


# --- key-value cache ---------------------------------------------------------------------------------------


def reference_step(spec: dict, text: list[str]) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    """The whole forward pass in matrices: every position's key and value, and the score of every next token."""
    embedding = np.array(spec["embedding"], dtype=float)
    states = np.cumsum(embedding[[spec["vocabulary"].index(token) for token in text]], axis=0)
    keys = states @ np.array(spec["key"], dtype=float).T
    values = states @ np.array(spec["value"], dtype=float).T
    scores = keys @ (np.array(spec["query"], dtype=float) @ states[-1])
    weights = np.exp(scores - scores.max())
    mixed = (weights / weights.sum()) @ values
    return keys, values, np.array(spec["unembedding"], dtype=float) @ mixed


def reference_generation(spec: dict, prompt: list[str], count: int, text: list[str]) -> None:
    """Check that `text` is what the model writes after the prompt: every token is a top-scoring one."""
    assert text[: len(prompt)] == prompt and len(text) == len(prompt) + count
    for at in range(len(prompt), len(text)):
        logits = reference_step(spec, text[:at])[2]
        assert logits[spec["vocabulary"].index(text[at])] >= logits.max() - 1e-9


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_the_cache_changes_the_work_and_not_the_text(seed):
    input = generated("language-models/kv-cache", seed)
    spec = input["model"]
    events = run_events(kv, input)
    said = notes(events)
    assert len(said) == len(input["requests"])
    held: list[str] = []  # the tokens whose rows the cache holds
    plain_total = cached_total = 0
    for r, request in enumerate(input["requests"]):
        prompt = request["prompt"].split()
        count = request["generate"]
        model = kv.Model(spec)
        quiet = Tracer.none()
        meter = kv.Meter("x", quiet.plot("p", ["x"]), quiet)
        text = kv.generate_uncached(model, prompt, count, None, meter)
        reference_generation(spec, prompt, count, text)

        kept = 0
        while kept < min(len(prompt), len(held)) and prompt[kept] == held[kept]:
            kept += 1
        plain = sum(len(prompt) + s for s in range(count))
        cached = len(prompt) + count - 1 - kept if count > 0 else 0
        held = text[:-1] if count > 0 else held[:kept]
        plain_total += plain
        cached_total += cached
        assert "the same text" in said[r]
        assert said[r].endswith(f"{cached} rows computed instead of {plain}")
        assert f'"{" ".join(text[len(prompt):])}" after "{" ".join(prompt)}"' in said[r]
    assert (last_var(events, "rows computed without cache") or 0) == plain_total
    assert (last_var(events, "rows computed with cache") or 0) == cached_total
    assert cached_total <= plain_total

    # What the cache table shows at the end is the keys and values of exactly the rows it holds.
    cells = table_values(events, "cache")
    assert {r for r, _ in cells} == set(range(len(held)))
    if len(held) > 0:
        keys, values, _ = reference_step(spec, held)
        for r in range(len(held)):
            assert [cells[(r, c)] for c in (1, 2, 3, 4)] == [keys[r][0], keys[r][1], values[r][0], values[r][1]]


def test_kv_cache_presets_show_what_their_titles_say():
    topic = "language-models/kv-cache"
    events = run_events(kv, preset(topic, "with-and-without"))
    assert [y for _, y in plotted(events, "work per step", "without cache")] == [3, 4, 5, 6]
    assert [y for _, y in plotted(events, "work per step", "with cache")] == [3, 1, 1, 1]
    assert notes(events)[0].startswith('Request 1: "on the mat ." after "the cat sat"')
    # A follow-up that extends the conversation keeps every row; an edit loses the rows from the changed word on.
    assert notes(run_events(kv, preset(topic, "follow-up")))[-1].endswith("4 rows computed instead of 19")
    thrown = {}
    for name in ("follow-up", "early-edit", "late-edit"):
        events = run_events(kv, preset(topic, name))
        thrown[name] = sum(1 for e in events if e["op"] == "grid.mark" and e["state"] == "rejected")
    # Nothing in the follow-up, whose prompt writes over row 7 (a token that never had a key and a value);
    # rows 2 to 7 after the early edit; rows 6 and 7 after the late one.
    assert thrown == {"follow-up": 0, "early-edit": 6, "late-edit": 2}


# --- multi-head attention ----------------------------------------------------------------------------------


def reference_attention(x: np.ndarray, head: dict, causal: bool) -> tuple[np.ndarray, np.ndarray]:
    """Scaled-down textbook attention in matrices: weights = softmax(Q K^T + mask), output = weights V."""
    q = x @ np.array(head["query"], dtype=float).T
    k = x @ np.array(head["key"], dtype=float).T
    v = x @ np.array(head["value"], dtype=float).T
    scores = q @ k.T
    if causal:
        scores = np.where(np.tril(np.ones_like(scores)) == 1, scores, -np.inf)
    weights = np.exp(scores - scores.max(axis=1, keepdims=True))
    weights /= weights.sum(axis=1, keepdims=True)
    return weights, weights @ v


@settings(max_examples=150, deadline=None)
@given(seeds)
def test_every_head_matches_matrix_attention(seed):
    input = generated("language-models/multi-head-attention", seed)
    events = run_events(mha, input)
    x = np.array(input["embeddings"], dtype=float)
    n = len(x)
    output = table_values(events, "output")
    first = 0
    for head in input["heads"]:
        weights, mixed = reference_attention(x, head, input["causal"])
        shown = table_values(events, head["name"])
        marks = table_marks(events, head["name"])
        for i in range(n):
            for j in range(n):
                if input["causal"] and j > i:
                    assert (i, j) not in shown and marks[(i, j)] == "rejected"
                else:
                    assert abs(shown[(i, j)] - weights[i][j] * 100) <= 0.5 + 1e-6
                    assert marks.get((i, j)) != "rejected"
            assert abs(sum(shown[(i, j)] for j in range(n) if (i, j) in shown) - 100) <= n
            for c in range(mixed.shape[1]):
                assert abs(output[(i, first + c)] - mixed[i][c]) <= 0.005 + 1e-6
        first += mixed.shape[1]
    assert len(output) == n * first
    if input["causal"]:
        assert not any(e["op"] == "grid.mark" and e["state"] == "frontier" for e in events)


@settings(max_examples=100, deadline=None)
@given(seeds, st.integers(0, 4))
def test_with_the_mask_a_later_token_cannot_change_an_earlier_row(seed, cut):
    input = generated("language-models/multi-head-attention", seed)
    input["causal"] = True
    n = len(input["tokens"])
    cut = min(cut, n)
    shorter = dict(input, tokens=input["tokens"][:cut], embeddings=input["embeddings"][:cut])
    if cut == 0:
        return
    whole = table_values(run_events(mha, input), "output")
    prefix = table_values(run_events(mha, shorter), "output")
    assert prefix == {cell: value for cell, value in whole.items() if cell[0] < cut}


def test_attention_presets_show_what_their_titles_say():
    topic = "language-models/multi-head-attention"
    events = run_events(mha, preset(topic, "three-heads"))
    tokens = preset(topic, "three-heads")["tokens"]
    previous = table_values(events, "previous token")
    assert all(previous[(i, i - 1)] >= 90 for i in range(1, len(tokens)))  # each token looks one step back
    same = table_values(events, "same word")
    assert same[(3, 0)] >= 40  # the second "the" finds the first
    assert not any(e["op"] == "grid.mark" and e["state"] == "frontier" for e in events)
    unmasked = run_events(mha, preset(topic, "no-mask"))
    assert any(e["op"] == "grid.mark" and e["state"] == "frontier" for e in unmasked)
    assert len([e for e in run_events(mha, preset(topic, "one-head")) if e["op"] == "grid.new"]) == 2


# --- speculative decoding ----------------------------------------------------------------------------------


def reference_next(table: dict[str, str], order: int, context: list[str]) -> str:
    for length in (4, 3, 2, 1):
        if length <= order and length <= len(context) and " ".join(context[-length:]) in table:
            return table[" ".join(context[-length:])]
    return "<end>"


def reference_plain(target: dict[str, str], prompt: list[str], limit: int) -> tuple[list[str], int]:
    """The target on its own, one pass per token. Returns the text and the passes, the one that says stop included."""
    text = list(prompt)
    passes = 0
    for _ in range(limit):
        passes += 1
        token = reference_next(target, 4, text)
        if token == "<end>":
            break
        text.append(token)
    return text[len(prompt):], passes


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_speculative_decoding_writes_what_the_target_would(seed):
    input = generated("language-models/speculative-decoding", seed)
    events = run_events(sd, input)
    prompt = input["prompt"].split()
    plain, plain_passes = reference_plain(input["target"], prompt, input["max_tokens"])
    written = table_texts(events, "output")
    assert [written[(0, i)] for i in range(len(written))] == plain
    assert (last_var(events, "tokens written") or 0) == len(plain)
    assert notes(events)[-1].startswith("The same text as plain decoding")

    target_passes = last_var(events, "target passes")
    draft_passes = last_var(events, "draft passes")
    assert target_passes <= plain_passes
    assert target_passes >= math.ceil(len(plain) / (input["k"] + 1))  # a pass yields at most k + 1 tokens
    assert draft_passes <= target_passes * input["k"]
    assert last_var(events, "cost") == target_passes * input["costs"]["target"] + draft_passes * input["costs"]["draft"]
    assert last_var(events, "cost of plain decoding") == plain_passes * input["costs"]["target"]
    assert f"Target passes: {target_passes} instead of {plain_passes}. Draft passes: {draft_passes}" in notes(events)[-1]

    # Every guess is either kept or thrown away, and the kept ones are in the text.
    marks = table_marks(events, "rounds")
    kept = sum(1 for state in marks.values() if state == "done")
    own = sum(1 for state in table_marks(events, "output").values() if state == "target")
    assert sum(1 for state in marks.values() if state == "rejected") == (last_var(events, "guesses thrown away") or 0)
    assert kept >= len(plain) - own


@settings(max_examples=100, deadline=None)
@given(seeds)
def test_a_draft_that_is_the_target_is_never_corrected(seed):
    input = generated("language-models/speculative-decoding", seed)
    input["target"] = {key: value for key, value in input["target"].items() if " " not in key}
    input["draft"] = dict(input["target"])  # both look one token back and agree everywhere
    events = run_events(sd, input)
    assert not any(e["op"] == "grid.mark" and e["id"] == "rounds" and e["state"] == "rejected" for e in events)
    _, plain_passes = reference_plain(input["target"], input["prompt"].split(), input["max_tokens"])
    assert last_var(events, "target passes") == max(1, math.ceil(plain_passes / (input["k"] + 1)))


def test_speculative_presets_show_what_their_titles_say():
    topic = "language-models/speculative-decoding"
    passes = {}
    for name in presets(topic):
        events = run_events(sd, preset(topic, name))
        passes[name] = (last_var(events, "target passes"), last_var(events, "cost"), last_var(events, "cost of plain decoding"))
        assert notes(events)[-1].startswith("The same text as plain decoding")
    assert passes["good-draft"] == (4, 54, 130)
    assert passes["poor-draft"][1] > passes["poor-draft"][2]  # a draft that is wrong too often costs more than it saves
    assert passes["eight-guesses"][0] < passes["good-draft"][0] < passes["one-guess"][0]


# --- continuous batching -----------------------------------------------------------------------------------


def reference_static(requests: list[list[int]], slots: int) -> list[int]:
    """Batch by batch: a batch starts when the last one has ended and somebody is waiting, takes the first
    `slots` requests that have arrived by then, and ends with its longest member."""
    finished = []
    clock = 0
    while len(finished) < len(requests):
        clock = max(clock, requests[len(finished)][0])
        batch = [r for r in requests[len(finished):] if r[0] <= clock][:slots]
        finished += [clock + tokens for _, tokens in batch]
        clock += max(tokens for _, tokens in batch)
    return finished


def reference_continuous(requests: list[list[int]], slots: int) -> list[int]:
    """A first-come first-served queue with `slots` servers: a request starts when it has arrived, everyone
    before it has started, and a slot is free."""
    free = [0] * slots
    finished = []
    started = 0
    for arrival, tokens in requests:
        started = max(arrival, started, heapq.heappop(free))
        heapq.heappush(free, started + tokens)
        finished.append(started + tokens)
    return finished


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_both_batching_policies_match_their_queueing_models(seed):
    input = generated("language-models/continuous-batching", seed)
    requests, slots = input["requests"], input["slots"]
    events = run_events(cb, input)
    static = reference_static(requests, slots)
    continuous = reference_continuous(requests, slots)
    cells = table_values(events, "requests")
    n = len(requests)
    assert [cells[(2, i)] for i in range(n)] == [static[i] - requests[i][0] for i in range(n)]
    assert [cells[(3, i)] for i in range(n)] == [continuous[i] - requests[i][0] for i in range(n)]
    assert last_var(events, "static: all finished at") == max(static)
    assert last_var(events, "continuous: all finished at") == max(continuous)
    assert last_var(events, "continuous: mean latency") == f"{(sum(cells[(3, i)] for i in range(n)) / n + 1e-9):.1f}"
    assert all(continuous[i] <= static[i] for i in range(n))  # nobody is worse off

    for name in ("static", "continuous"):
        timeline = table_values(events, name)
        # Each request writes exactly its tokens, in consecutive steps of one slot, and never before it arrives.
        for i, (arrival, tokens) in enumerate(requests):
            cells_of = sorted(cell for cell, value in timeline.items() if value == i + 1)
            assert len(cells_of) == tokens and len({slot for slot, _ in cells_of}) == 1
            steps = [step for _, step in cells_of]
            assert steps == list(range(steps[0], steps[0] + tokens)) and steps[0] >= arrival
        assert len(timeline) == sum(tokens for _, tokens in requests)
    # Continuous batching never leaves a slot idle while a request waits.
    assert not any(e["op"] == "grid.mark" and e["id"] == "continuous" and e["state"] == "rejected" for e in events)


def test_batching_presets_show_what_their_titles_say():
    topic = "language-models/continuous-batching"
    mixed = run_events(cb, preset(topic, "mixed-lengths"))
    assert (last_var(mixed, "static: all finished at"), last_var(mixed, "continuous: all finished at")) == (15, 10)
    assert (last_var(mixed, "static: mean latency"), last_var(mixed, "continuous: mean latency")) == ("7.9", "4.5")
    equal = run_events(cb, preset(topic, "equal-lengths"))
    assert last_var(equal, "static: mean latency") == last_var(equal, "continuous: mean latency")
    assert table_values(equal, "static") == table_values(equal, "continuous")
    single = run_events(cb, preset(topic, "one-at-a-time"))
    assert float(last_var(single, "continuous: mean latency")) < float(last_var(single, "static: mean latency"))


def test_tenths_rounds_half_up():
    assert [cb.tenths(a, b) for a, b in [(0, 3), (1, 3), (2, 3), (63, 8), (1, 20), (9, 2)]] == ["0.0", "0.3", "0.7", "7.9", "0.1", "4.5"]


# --- context packing ---------------------------------------------------------------------------------------


def reference_greedy(chunks: list[list], budget: int, key) -> set[int]:
    chosen = set()
    left = budget
    for i in sorted(range(len(chunks)), key=key):  # sorted() is stable: ties stay in input order
        if chunks[i][1] <= left:
            chosen.add(i)
            left -= chunks[i][1]
    return chosen


def brute_force_best(chunks: list[list], budget: int) -> int:
    best = 0
    for size in range(len(chunks) + 1):
        for subset in itertools.combinations(chunks, size):
            if sum(chunk[1] for chunk in subset) <= budget:
                best = max(best, sum(chunk[2] for chunk in subset))
    return best


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_the_three_packings_match_their_definitions(seed):
    input = generated("language-models/context-packing", seed)
    chunks, budget = input["chunks"], input["budget"]
    events = run_events(cp, input)
    texts = table_texts(events, "chunks")
    results = table_values(events, "results")

    def chosen(column: int) -> set[int]:
        assert all(texts[(i, column)] in ("in", "out") for i in range(len(chunks)))
        return {i for i in range(len(chunks)) if texts[(i, column)] == "in"}

    assert chosen(3) == reference_greedy(chunks, budget, lambda i: -chunks[i][2])
    assert chosen(4) == reference_greedy(chunks, budget, lambda i: -Fraction(chunks[i][2], chunks[i][1]))
    best = brute_force_best(chunks, budget)
    for row, column in enumerate((3, 4, 5)):
        used = sum(chunks[i][1] for i in chosen(column))
        score = sum(chunks[i][2] for i in chosen(column))
        assert used <= budget and score <= best
        assert (results[(row, 0)], results[(row, 1)]) == (used, score)
    assert results[(2, 1)] == best
    assert array_values(events, "best score by budget")[-1] == best
    marks = table_marks(events, "results")
    assert [marks[(row, 1)] == "target" for row in range(3)] == [results[(row, 1)] == best for row in range(3)]


def test_packing_presets_show_what_their_titles_say():
    topic = "language-models/context-packing"
    scores = {}
    for name in presets(topic):
        results = table_values(run_events(cp, preset(topic, name)), "results")
        scores[name] = [results[(row, 1)] for row in range(3)]
    assert scores["greedy-is-enough"] == [220, 220, 220]
    assert scores["one-big-chunk"][0] < scores["one-big-chunk"][1] == scores["one-big-chunk"][2]
    assert scores["density-misses"][1] < scores["density-misses"][2]
    assert max(scores["both-miss"][:2]) < scores["both-miss"][2]


# --- rotary position encoding ------------------------------------------------------------------------------


def reference_score(pairs: list[dict], m: int, n: int, mode: str) -> float:
    """With each pair read as a complex number: rotating is multiplying by e^(i position theta), and the
    dot product is the real part of q times the conjugate of k."""
    total = 0.0
    for pair in pairs:
        q = complex(*pair["query"])
        k = complex(*pair["key"])
        if mode == "rotary":
            total += (q * k.conjugate() * cmath.exp(1j * (m - n) * pair["theta"])).real
        else:
            q += cmath.exp(1j * m * pair["theta"])
            k += cmath.exp(1j * n * pair["theta"])
            total += (q * k.conjugate()).real
    return total


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_scores_match_complex_arithmetic(seed):
    input = generated("language-models/rotary-position-encoding", seed)
    events = run_events(rope, input)
    cells = table_values(events, "scores")
    last = 3 + (len(input["pairs"]) if len(input["pairs"]) > 1 else 0)
    for i, (m, n) in enumerate(input["cases"]):
        assert (cells[(i, 0)], cells[(i, 1)], cells[(i, 2)]) == (m, n, n - m)
        assert abs(cells[(i, last)] - reference_score(input["pairs"], m, n, input["mode"])) <= 0.0005 + 1e-6
        if len(input["pairs"]) > 1:
            for p, pair in enumerate(input["pairs"]):
                assert abs(cells[(i, 3 + p)] - reference_score([pair], m, n, input["mode"])) <= 0.0005 + 1e-6
    assert [y for _, y in plotted(events, "score of each case", "score")] == [cells[(i, last)] for i in range(len(input["cases"]))]


@settings(max_examples=200, deadline=None)
@given(seeds, st.integers(0, 50))
def test_the_rotary_score_depends_only_on_the_distance(seed, shift):
    input = generated("language-models/rotary-position-encoding", seed)
    for m, n in input["cases"]:
        here = rope.score(input["pairs"], m, n, "rotary")
        assert abs(rope.score(input["pairs"], m + shift, n + shift, "rotary") - here) <= 1e-9
        # Rotating keeps lengths: a vector scored against itself at the same position gives its squared length.
        for pair in input["pairs"]:
            q = rope.rotary(pair["query"], m + shift, pair["theta"])
            assert abs(q[0] * q[0] + q[1] * q[1] - (pair["query"][0] ** 2 + pair["query"][1] ** 2)) <= 1e-9


def test_rotary_presets_show_what_their_titles_say():
    topic = "language-models/rotary-position-encoding"
    states = {}
    for name in presets(topic):
        marks = table_marks(run_events(rope, preset(topic, name)), "scores")
        states[name] = sorted(set(marks.values()))
    assert states["same-distance"] == ["done"]
    assert states["absolute-positions"] == ["rejected"]
    assert states["two-frequencies"] == ["done"]
    changing = table_values(run_events(rope, preset(topic, "changing-distance")), "scores")
    scores = [changing[cell] for cell in sorted(changing) if cell[1] == 3]
    assert len(set(scores)) > 2


# --- mixture of experts ------------------------------------------------------------------------------------


def reference_routes(values: list[list[float]], capacity: int) -> tuple[list[list[int]], list[int]]:
    counts = [0] * len(values[0])
    routes = []
    for row in values:
        order = np.argsort(-np.array(row), kind="stable")
        chosen = []
        for e in order:
            if len(chosen) < 2 and (capacity == 0 or counts[e] < capacity):
                chosen.append(int(e))
                counts[e] += 1
        routes.append(chosen)
    return routes, counts


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_routing_matches_a_stable_sort_and_a_softmax(seed):
    input = generated("language-models/mixture-of-experts", seed)
    values = input["gate"]["values"]
    experts = len(values[0])
    capacity = input["capacity"]
    events = run_events(moe, input)
    routes, counts = reference_routes(values, capacity)
    weights = table_values(events, "weights in percent")
    for i, chosen in enumerate(routes):
        assert {e for e in range(experts) if (i, e) in weights} == set(chosen)
        if len(chosen) > 0:
            assert sum(weights[(i, e)] for e in chosen) == 100
            raised = np.exp(np.array([values[i][e] for e in chosen]))
            for e, share in zip(chosen, raised / raised.sum()):
                assert abs(weights[(i, e)] - share * 100) <= 1.0 + 1e-6
        if capacity == 0:
            assert len(chosen) == min(2, experts)
    assert array_values(events, "tokens per expert") == counts
    if capacity > 0:
        assert max(counts) <= capacity
    unfilled = sum(2 - len(chosen) for chosen in routes)
    assert (last_var(events, "places left unfilled") or 0) == unfilled
    marks = table_marks(events, "gate scores")
    assert sum(1 for state in marks.values() if state in ("done", "frontier")) == sum(counts)
    assert f"handles {max(counts)} of the {sum(counts)} token-expert pairs" in notes(events)[-1]


def test_routing_presets_show_what_their_titles_say():
    topic = "language-models/mixture-of-experts"
    load = {name: array_values(run_events(moe, preset(topic, name)), "tokens per expert") for name in presets(topic)}
    assert max(load["spread"]) - min(load["spread"]) <= 1
    assert max(load["collapsed"]) == 8  # every token sends one of its two places to the same expert
    assert load["capacity"] == [4, 4, 4, 4]
    assert sum(load["too-little-capacity"]) == 12 and max(load["too-little-capacity"]) == 3
    assert last_var(run_events(moe, preset(topic, "too-little-capacity")), "places left unfilled") == 4


# --- output watermarking -----------------------------------------------------------------------------------


def test_fnv1a_known_values():
    assert wm.fnv1a("") == 0x811C9DC5
    assert wm.fnv1a("a") == 0xE40C292C
    assert wm.fnv1a("foobar") == 0xBF9CF968


@given(st.floats(0.0, 1e6))
def test_square_root_matches_the_library(x):
    assert abs(wm.square_root(x) - math.sqrt(x)) <= 1e-9 * max(1.0, math.sqrt(x))


def reference_greens(text: list[str], key: str, start: str, green_percent: int) -> int:
    greens = 0
    for previous, token in zip([start] + text, text):
        h = 0x811C9DC5
        for byte in f"{key} {previous} {token}".encode("ascii"):
            h = ((h ^ byte) * 0x01000193) % 2**32
        greens += h % 100 < green_percent
    return greens


@settings(max_examples=200, deadline=None)
@given(seeds)
def test_the_detector_counts_green_tokens_and_scores_them(seed):
    input = generated("language-models/output-watermarking", seed)
    events = run_events(wm, input)
    values = np.array(input["scores"]["values"])
    vocabulary = input["scores"]["row_labels"]
    key, start, percent = input["key"], input["start"], input["green_percent"]
    steps = values.shape[1]

    # What was written: read back from the text table before the edits are applied.
    writes = [e for e in events if e["op"] == "grid.text" and e["id"] == "text"]
    text = [e["text"] for e in writes[:steps]]
    assert [e["c"] for e in writes[:steps]] == list(range(steps))
    if input["bias"] == 0:
        assert text == [vocabulary[int(np.argmax(values[:, s]))] for s in range(steps)]
        assert last_var(events, "choices changed by the watermark") is None
    for s in range(steps):
        previous = start if s == 0 else text[s - 1]
        boosted = [values[v][s] + (input["bias"] if reference_greens([vocabulary[v]], key, previous, percent) else 0)
                   for v in range(len(vocabulary))]
        assert text[s] == vocabulary[int(np.argmax(boosted))]

    for at, word in input["edits"]:
        text[at] = word
    greens = reference_greens(text, key, start, percent)
    share = percent / 100
    z = (greens - steps * share) / math.sqrt(steps * share * (1 - share))
    assert last_var(events, "green tokens") == greens
    assert table_values(events, "text")[(1, steps - 1)] == greens
    curve = plotted(events, "detector", "z-score")
    assert len(curve) == steps and abs(curve[-1][1] - z) <= 1e-9
    verdict = notes(events)[-1]
    assert verdict.startswith(f"{greens} of {steps} tokens are green")
    most = math.sqrt(steps * (1 - share) / share)  # the z-score of a text that is green all through
    if z >= input["threshold"] + 1e-9:
        assert verdict.endswith("Watermark detected")
    elif z < input["threshold"] - 1e-9 and most < input["threshold"] - 1e-9:
        assert "Too short to tell" in verdict
    elif z < input["threshold"] - 1e-9 and most > input["threshold"] + 1e-9:
        assert verdict.endswith("No watermark detected")


@settings(max_examples=100, deadline=None)
@given(seeds)
def test_a_large_bias_makes_every_possible_token_green(seed):
    input = generated("language-models/output-watermarking", seed)
    input["bias"] = 100
    input["edits"] = []
    events = run_events(wm, input)
    vocabulary = input["scores"]["row_labels"]
    steps = len(input["scores"]["col_labels"])
    text = [e["text"] for e in events if e["op"] == "grid.text" and e["id"] == "text"]
    possible = 0
    for s in range(steps):
        previous = input["start"] if s == 0 else text[s - 1]
        possible += any(wm.is_green(input["key"], previous, token, input["green_percent"]) for token in vocabulary)
    assert last_var(events, "green tokens") == possible


def test_watermark_presets_show_what_their_titles_say():
    topic = "language-models/output-watermarking"
    found = {}
    for name in presets(topic):
        events = run_events(wm, preset(topic, name))
        found[name] = (last_var(events, "green tokens"), last_var(events, "z-score"), notes(events)[-1])
    assert found["watermarked"][:2] == (19, "4.02") and found["watermarked"][2].endswith("Watermark detected")
    assert found["no-watermark"][:2] == (11, "0.45") and found["no-watermark"][2].endswith("No watermark detected")
    assert found["too-short"][0] == 6 and "Too short to tell" in found["too-short"][2]
    assert found["paraphrased"][0] < found["watermarked"][0] and found["paraphrased"][2].endswith("No watermark detected")
