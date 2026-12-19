"""Asymmetric numeral systems, compressed posting lists, Pratt parsing, a streaming quantile sketch and
heavy hitters, each checked against an independent reference or the guarantee that defines it."""

import heapq
import io
import json
import math
from collections import Counter

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p10_compression import (
    ans_message,
    heavy_stream,
    oracle_value,
    posting_lists,
    pratt_expression,
    quantile_stream,
)
from topics.hashing import heavy_hitters, streaming_quantiles
from topics.searching import compressed_posting_lists as postings
from topics.strings import asymmetric_numeral_systems as ans
from topics.strings import pratt_parsing

seeds = st.integers(0, 2**32 - 1)


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


# -- Asymmetric numeral systems -----------------------------------------------------------


def huffman_cost(freqs: list[int]) -> int:
    """The weighted length of an optimal prefix code, by the usual heap of merged weights."""
    if len(freqs) == 1:
        return freqs[0]
    heap = list(freqs)
    heapq.heapify(heap)
    cost = 0
    while len(heap) > 1:
        a = heapq.heappop(heap)
        b = heapq.heappop(heap)
        cost += a + b
        heapq.heappush(heap, a + b)
    return cost


@given(st.lists(st.integers(1, 40), min_size=2, max_size=8))
def test_huffman_lengths_are_optimal(freqs):
    lengths = ans.huffman_lengths(freqs)
    assert sum(f * length for f, length in zip(freqs, lengths)) == huffman_cost(freqs)
    assert sum(2.0 ** -length for length in lengths) <= 1.0  # a prefix code exists with these lengths


@given(seeds)
@settings(deadline=None)
def test_ans_decodes_the_message_and_returns_to_the_start(seed):
    data = ans_message(Prng(seed))
    t, out = recording()
    ans.run(data, t)
    texts = {}
    for event in events(out):
        if event["op"] == "text.new":
            texts[event["id"]] = event["text"]
        elif event["op"] == "text.append":
            texts[event["id"]] += event["text"]
    assert texts["decoded"] == data["message"]
    total = sum(data["freqs"])
    states = [e["value"] for e in events(out) if e["op"] == "var" and e["name"] == "state"]
    # After every symbol, coded or decoded, the state is back in [lower, 2 * lower).
    assert all(2 * total <= x < 4 * total for x in states)
    assert states[-1] == 2 * total


@given(seeds)
@settings(deadline=None)
def test_ans_spends_about_the_information_content(seed):
    data = ans_message(Prng(seed))
    t, out = recording()
    ans.run(data, t)
    total = sum(data["freqs"])
    shifted = sum(1 for e in events(out) if e["op"] == "text.append" and e["id"] == "bits")
    information = sum(math.log2(total / data["freqs"][data["symbols"].index(ch)]) for ch in data["message"])
    # Coding a symbol multiplies the state by M / f within a factor of 3/2 either way (x // f is at
    # least 2), a shift loses less than a factor 3/2 to rounding down, and the state ends within a
    # factor 2 of where it started: what is shifted out is the rest.
    n = len(data["message"])
    assert shifted <= information + n * math.log2(1.5) + 1e-9
    assert shifted >= information - 1 - 2 * n * math.log2(1.5) - 1e-9


# -- Compressed posting lists -------------------------------------------------------------


@given(st.integers(1, 10**6))
def test_codes_have_the_textbook_sizes(gap):
    assert postings.vbyte_bits(gap) == 8 * ((gap.bit_length() + 6) // 7)
    code = postings.gamma_code(gap)
    assert len(code) == 2 * (gap.bit_length() - 1) + 1
    zeros = len(code) - len(code.lstrip("0"))
    assert int(code[zeros:], 2) == gap and len(code[zeros:]) == zeros + 1


@given(st.lists(st.integers(1, 3000), min_size=1, max_size=30))
def test_gamma_stream_decodes_to_the_gaps(gaps):
    stream = "".join(postings.gamma_code(g) for g in gaps)
    decoded, i = [], 0
    while i < len(stream):
        zeros = 0
        while stream[i] == "0":
            zeros += 1
            i += 1
        decoded.append(int(stream[i : i + zeros + 1], 2))
        i += zeros + 1
    assert decoded == gaps


@given(seeds)
@settings(deadline=None)
def test_intersections_and_containers(seed):
    data = posting_lists(Prng(seed))
    t, out = recording()
    first, second = data["lists"]
    a = postings.posting_table(first["word"], first["ids"], t)
    b = postings.posting_table(second["word"], second["ids"], t)
    expected = sorted(set(first["ids"]) & set(second["ids"]))
    assert postings.merge(a, b, t) == expected
    long, short = (a, b) if a.cols() >= b.cols() else (b, a)
    assert postings.gallop(long, short, t) == expected
    probes = [e["value"] for e in events(out) if e["op"] == "var" and e["name"] == "probes"]
    n = long.cols()
    assert probes[-1] <= short.cols() * (2 * n.bit_length() + 2)

    # Read the containers back: every id, and the smaller of the two sizes for each block.
    postings.containers(first["word"], a, data["block_bits"], t)
    size = 1 << data["block_bits"]
    rows: list[dict] = []
    for e in events(out):
        if e["op"] == "grid.add_row":
            rows.append({"label": e["label"], "cells": {}})
        elif e["op"] in ("grid.set", "grid.text") and e["id"] == f"{first['word']} containers":
            rows[e["r"]]["cells"][e["c"]] = e.get("value", e.get("text"))
    recovered = []
    for row in rows:
        base = int(row["label"].split("-")[0])
        cells = row["cells"]
        if cells[0] == "array":
            recovered += [base + cells[c] for c in sorted(cells) if c >= 2]
        else:
            recovered += [base + c - 2 for c in sorted(cells) if c >= 2]
    assert recovered == first["ids"]
    blocks = Counter(doc // size for doc in first["ids"])
    assert sum(row["cells"][1] for row in rows) == sum(min(count * data["block_bits"], size) for count in blocks.values())


# -- Pratt parsing ------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_pratt_agrees_with_pythons_parser(seed):
    source = pratt_expression(Prng(seed))["expression"]
    t, out = recording()
    pratt_parsing.run({"expression": source}, t)
    result = [e["value"] for e in events(out) if e["op"] == "var" and e["name"] == "result"]
    assert result == [oracle_value(source)]
    # The code of an expression leaves exactly its result on the stack, which is popped at the end.
    pushes = sum(1 for e in events(out) if e["op"] == "seq.push_back")
    pops = sum(1 for e in events(out) if e["op"] == "seq.pop_back")
    assert pushes == pops > 0


@given(st.sampled_from(["1 - 2 - 3", "2 ^ 3 ^ 2", "-2 ^ 2", "2 * -3 ^ 2", "max(1, 2 * 3, 4) - abs(-5)", "-(1 - 4) * 2"]))
def test_pratt_associativity_and_prefix_minus(source):
    t, out = recording()
    pratt_parsing.run({"expression": source}, t)
    result = [e["value"] for e in events(out) if e["op"] == "var" and e["name"] == "result"]
    assert result == [eval(source.replace("^", "**"))]


# -- Streaming quantiles ------------------------------------------------------------------


def build_sketch(data: dict) -> streaming_quantiles.Sketch:
    t = Tracer.none()
    plane = t.plane("sketch", {"x_min": 0, "x_max": 1000, "y_min": -1, "y_max": 8})
    sketch = streaming_quantiles.Sketch(data["k"], plane, Prng(data["seed"]), data["random_offsets"], t)
    for value in data["stream"]:
        sketch.insert(value)
    return sketch


@given(seeds)
@settings(deadline=None)
def test_sketch_ranks_stay_within_the_bound(seed):
    data = quantile_stream(Prng(seed))
    sketch = build_sketch(data)
    stream = data["stream"]
    n = len(stream)
    assert sum(weight for _, weight, _ in sketch.weighted()) == n  # compaction keeps the total weight
    assert all(len(level) < data["k"] for level in sketch.levels)
    assert len(sketch.levels) - 1 <= streaming_quantiles.top_level(data["k"], n)
    for y in sorted(set(stream)) + [-1, 1000]:
        assert abs(sketch.rank(y) - sum(1 for v in stream if v <= y)) <= sketch.bound
    for percent in data["queries"]:
        value, _ = sketch.quantile(percent, n)
        assert value in stream


@given(seeds)
@settings(deadline=None)
def test_quantile_topic_runs(seed):
    data = quantile_stream(Prng(seed))
    t, out = recording()
    streaming_quantiles.run(data, t)
    notes = [e["text"] for e in events(out) if e["op"] == "note"]
    assert notes[-1] == f"{len(data['stream'])} items seen, {build_sketch(data).size()} stored"


# -- Heavy hitters ------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_heavy_hitter_guarantees(seed):
    data = heavy_stream(Prng(seed))
    k = data["counters"]
    stream = data["stream"]
    n = len(stream)
    t = Tracer.none()
    misra_gries = heavy_hitters.MisraGries(k, t)
    space_saving = heavy_hitters.SpaceSaving(k, t)
    for item in stream:
        misra_gries.add(item)
        space_saving.add(item)
    exact = Counter(stream)
    assert misra_gries.rounds * (k + 1) <= n
    for item, count in exact.items():
        estimate = misra_gries.estimate(item)
        assert count - misra_gries.rounds <= estimate <= count
        if count * (k + 1) > n:
            assert estimate > 0  # every heavy hitter keeps its counter
        saved = space_saving.estimate(item)
        if saved >= 0:
            slot = space_saving.items.index(item)
            assert saved - space_saving.over[slot] <= count <= saved
        else:
            assert count <= min(space_saving.counts)
        if count * k > n:
            assert saved >= 0
        assert heavy_hitters.count_min(stream, k, item) >= count
    assert sum(space_saving.counts) == n


@given(seeds)
@settings(deadline=None)
def test_heavy_hitters_topic_runs(seed):
    data = heavy_stream(Prng(seed))
    t, out = recording()
    heavy_hitters.run(data, t)
    exact = [e["value"] for e in events(out) if e["op"] == "grid.set" and e["id"] == "counts" and e["c"] == 0]
    assert sorted(exact) == sorted(Counter(data["stream"]).values())
