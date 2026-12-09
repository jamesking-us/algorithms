"""Autoencoder, Hopfield network, self-organising map, LSTM, word2vec, Kalman filter, particle filter,
Metropolis-Hastings and t-SNE, each checked against an independent computation."""

import bisect
import io
import json
import math
from fractions import Fraction
from itertools import accumulate
from pathlib import Path

import pytest
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer, fmath
from topics.machine_learning import autoencoder as ae
from topics.machine_learning import hopfield_network as hop
from topics.machine_learning import kalman_filter as kf
from topics.machine_learning import lstm
from topics.machine_learning import metropolis_hastings as mh
from topics.machine_learning import particle_filter as pf
from topics.machine_learning import self_organising_map as som
from topics.machine_learning import t_sne as tsne
from topics.machine_learning import word2vec as w2v

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "machine-learning/autoencoder": ae,
    "machine-learning/hopfield-network": hop,
    "machine-learning/self-organising-map": som,
    "machine-learning/lstm": lstm,
    "machine-learning/word2vec": w2v,
    "machine-learning/kalman-filter": kf,
    "machine-learning/particle-filter": pf,
    "machine-learning/metropolis-hastings": mh,
    "machine-learning/t-sne": tsne,
}

small = st.floats(-3.0, 3.0, allow_nan=False, allow_infinity=False)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def run_preset(topic: str, name: str) -> list[dict]:
    return run_events(MODULES[topic], preset(topic, name))


def values_of(events: list[dict], name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


def final_positions(events: list[dict]) -> dict[int, tuple[float, float]]:
    positions = {}
    for e in events:
        if e["op"] in ("plane.add", "plane.move"):
            positions[e["point"]] = (e["x"], e["y"])
    return positions


def close(a: float, b: float, rel: float = 1e-9, abs_: float = 1e-12) -> bool:
    return abs(a - b) <= max(rel * max(abs(a), abs(b)), abs_)


def test_every_preset_is_short_enough_to_watch():
    for topic in MODULES:
        listed = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]
        assert 3 <= len(listed) <= 4, topic
        for entry in listed:
            assert 30 <= len(run_preset(topic, entry["id"])) <= 500, (topic, entry["id"])


# -- autoencoder ---------------------------------------------------------------------------


def pattern_loss(encoder, encoder_biases, decoder, decoder_biases, pattern) -> float:
    """Cross-entropy summed over the bits, computed from scratch with the standard library."""
    def sigmoid(z):
        return 1.0 / (1.0 + math.exp(-z))

    code = [sigmoid(b + sum(w * x for w, x in zip(row, pattern))) for row, b in zip(encoder, encoder_biases)]
    out = [sigmoid(b + sum(w * c for w, c in zip(row, code))) for row, b in zip(decoder, decoder_biases)]
    return -sum(math.log(o) if x == 1.0 else math.log(1.0 - o) for o, x in zip(out, pattern))


@settings(max_examples=40, deadline=None)
@given(bits=st.lists(st.integers(0, 1), min_size=1, max_size=5), seed=st.integers(0, 10_000))
def test_autoencoder_step_follows_the_gradient_of_the_cross_entropy(bits, seed):
    pattern = [float(b) for b in bits]
    network = ae.Autoencoder(len(pattern), 2, Prng(seed))
    before = [[row[:] for row in network.encoder], network.encoder_biases[:],
              [row[:] for row in network.decoder], network.decoder_biases[:]]
    rate = 1e-3
    network.train(pattern, rate, Tracer.none().net("network", [len(pattern), 2, len(pattern)]))
    after = [network.encoder, network.encoder_biases, network.decoder, network.decoder_biases]

    h = 1e-6

    def numeric(part, index):
        def shifted(delta):
            params = [[row[:] for row in before[0]], before[1][:], [row[:] for row in before[2]], before[3][:]]
            if isinstance(index, tuple):
                params[part][index[0]][index[1]] += delta
            else:
                params[part][index] += delta
            return pattern_loss(*params, pattern)
        return (shifted(h) - shifted(-h)) / (2 * h)

    for part in (0, 2):
        for r in range(len(before[part])):
            for c in range(len(before[part][r])):
                analytic = (before[part][r][c] - after[part][r][c]) / rate
                assert abs(analytic - numeric(part, (r, c))) < 1e-5 * max(1.0, abs(analytic))
    for part in (1, 3):
        for r in range(len(before[part])):
            analytic = (before[part][r] - after[part][r]) / rate
            assert abs(analytic - numeric(part, r)) < 1e-5 * max(1.0, abs(analytic))


def test_autoencoder_presets_reconstruct_every_pattern():
    for name in ("four-one-hot", "two-halves", "eight-one-hot"):
        events = run_preset("machine-learning/autoencoder", name)
        marks = [e["state"] for e in events if e["op"] == "plane.mark"]
        assert marks and all(state == "done" for state in marks), name
        losses = [e["y"] for e in events if e["op"] == "plot.add"]
        assert losses[-1] < losses[0] / 10, name


# -- Hopfield network ------------------------------------------------------------------------

spins = st.sampled_from([-1, 1])


@settings(max_examples=100, deadline=None)
@given(data=st.data(), units=st.integers(1, 12), count=st.integers(1, 4))
def test_hopfield_weights_are_the_hebbian_outer_products(data, units, count):
    patterns = [data.draw(st.lists(spins, min_size=units, max_size=units)) for _ in range(count)]
    weights = hop.store(patterns)
    for i in range(units):
        for j in range(units):
            expected = 0 if i == j else sum(p[i] * p[j] for p in patterns)
            assert weights[i][j] == expected
            assert weights[i][j] == weights[j][i]


def recall(patterns, start, max_sweeps, seed):
    t = Tracer.none()
    cols = len(start)
    picture = t.grid("state", {"cells": ["." * cols]})
    chart = t.plot("energy", ["energy"])
    weights = hop.store(patterns)
    state = start[:]
    sweeps = hop.recall(weights, state, picture, chart, t, max_sweeps, Prng(seed))
    return weights, state, sweeps


def exact_energy(weights, state) -> Fraction:
    n = len(state)
    return -Fraction(1, 2) * sum(weights[i][j] * state[i] * state[j] for i in range(n) for j in range(n))


@settings(max_examples=100, deadline=None)
@given(data=st.data(), units=st.integers(1, 12), count=st.integers(1, 4), seed=st.integers(0, 1000))
def test_hopfield_recall_never_raises_the_energy_and_stops_at_a_stable_state(data, units, count, seed):
    patterns = [data.draw(st.lists(spins, min_size=units, max_size=units)) for _ in range(count)]
    start = data.draw(st.lists(spins, min_size=units, max_size=units))
    weights, state, sweeps = recall(patterns, start, 20, seed)
    assert exact_energy(weights, state) <= exact_energy(weights, start)
    assert hop.energy(weights, state) == exact_energy(weights, state)
    if sweeps < 20:
        for i in range(units):
            h = sum(weights[i][j] * state[j] for j in range(units))
            assert h * state[i] >= 0  # no unit wants to flip


@settings(max_examples=100, deadline=None)
@given(data=st.data(), units=st.integers(2, 15), seed=st.integers(0, 1000))
def test_hopfield_recalls_a_single_pattern_from_any_start_less_than_half_wrong(data, units, seed):
    pattern = data.draw(st.lists(spins, min_size=units, max_size=units))
    wrong = data.draw(st.sets(st.integers(0, units - 1), max_size=(units - 2) // 2))
    start = [-x if i in wrong else x for i, x in enumerate(pattern)]
    _, state, _ = recall([pattern], start, 20, seed)
    assert state == pattern


def test_hopfield_energy_chart_falls_with_every_flip_in_the_presets():
    for name in ("noisy-t", "three-letters", "negative", "similar-letters"):
        events = run_preset("machine-learning/hopfield-network", name)
        energies = [e["y"] for e in events if e["op"] == "plot.add"]
        assert all(b < a for a, b in zip(energies, energies[1:])), name
    overlaps = values_of(run_preset("machine-learning/hopfield-network", "similar-letters"), "overlap 4")
    assert overlaps == [25]  # the E turns into the C


# -- self-organising map ---------------------------------------------------------------------

lattice = st.integers(0, 10).map(float)


@settings(max_examples=150, deadline=None)
@given(units=st.lists(st.tuples(lattice, lattice), min_size=1, max_size=8), sample=st.tuples(lattice, lattice))
def test_som_winner_is_the_nearest_unit_and_the_first_on_ties(units, sample):
    plane = Tracer.none().plane("data", {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10})
    ids = [plane.add(x, y) for x, y in units]
    s = plane.add(*sample)
    distances = [(x - sample[0]) ** 2 + (y - sample[1]) ** 2 for x, y in units]
    assert som.winner(plane, ids, s) == distances.index(min(distances))


def reference_som(input: dict) -> list[tuple[float, float]]:
    """The map trained from scratch, without the tracer: the same draws from the same generator."""
    prng = Prng(input["seed"])
    plane = input["plane"]
    centre_x = (plane["x_min"] + plane["x_max"]) / 2.0
    centre_y = (plane["y_min"] + plane["y_max"]) / 2.0
    spread = (plane["x_max"] - plane["x_min"]) / 10.0
    units = []
    for _ in range(input["units"]):
        x = centre_x + (prng.next_double() - 0.5) * spread
        y = centre_y + (prng.next_double() - 0.5) * spread
        units.append([x, y])
    samples = [(float(x), float(y)) for x, y in input["samples"]]
    steps = input["steps"]
    for step in range(steps):
        progress = step / steps
        rate = input["rate"][0] + (input["rate"][1] - input["rate"][0]) * progress
        sigma = input["width"][0] + (input["width"][1] - input["width"][0]) * progress
        # Largest r with r * r <= 4 sigma^2, compared exactly (no floor of a rounded 2 sigma).
        reach = 0
        while (reach + 1) * (reach + 1) <= 4.0 * sigma * sigma and reach + 1 < len(units):
            reach += 1
        sx, sy = samples[prng.next_int(len(samples))]
        distances = [(x - sx) * (x - sx) + (y - sy) * (y - sy) for x, y in units]
        best = distances.index(min(distances))
        for u in range(len(units)):
            d = u - best
            if abs(d) <= reach:
                pull = rate * fmath.exp(-(d * d) / (2.0 * sigma * sigma))
                units[u][0] += pull * (sx - units[u][0])
                units[u][1] += pull * (sy - units[u][1])
    return [tuple(u) for u in units]


@settings(max_examples=60, deadline=None)
@given(
    samples=st.lists(st.tuples(st.integers(0, 100), st.integers(0, 100)), min_size=1, max_size=10),
    units=st.integers(1, 8),
    steps=st.integers(0, 25),
    width=st.tuples(st.sampled_from([0.3, 0.7, 1.2, 2.6, 4.0]), st.sampled_from([0.3, 0.7, 1.2])),
    seed=st.integers(0, 1000),
)
def test_som_training_matches_a_plain_reimplementation(samples, units, steps, width, seed):
    input = {
        "plane": {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10},
        "samples": [[x / 10, y / 10] for x, y in samples],
        "units": units, "steps": steps, "rate": [0.6, 0.05], "width": list(width), "seed": seed,
    }
    positions = final_positions(run_events(som, input))
    expected = reference_som(input)
    for u, (x, y) in enumerate(expected):
        px, py = positions[len(samples) + u]
        assert close(px, x, 1e-9, 1e-9) and close(py, y, 1e-9, 1e-9)


def test_som_neighbourhood_shrinks_to_one_place_on_the_ring():
    reaches = values_of(run_preset("machine-learning/self-organising-map", "ring"), "neighbourhood")
    assert reaches == [6, 5, 4, 3, 2, 1]
    assert values_of(run_preset("machine-learning/self-organising-map", "no-neighbourhood"), "neighbourhood") == [0]


# -- LSTM --------------------------------------------------------------------------------------


@settings(max_examples=100, deadline=None)
@given(
    weights=st.lists(st.lists(st.integers(-16, 16).map(lambda v: v / 2), min_size=3, max_size=3), min_size=4, max_size=4),
    sequence=st.lists(st.integers(-4, 4).map(lambda v: v / 4), min_size=1, max_size=8),
)
def test_lstm_table_matches_the_cell_equations(weights, sequence):
    events = run_events(lstm, {"weights": weights, "sequence": sequence})
    table = {(e["r"], e["c"]): e["value"] for e in events if e["op"] == "grid.set" and e["id"] == "steps"}

    def sigmoid(z):
        return 1.0 / (1.0 + math.exp(-z))

    c = h = 0.0
    for k, x in enumerate(sequence, start=1):
        pre = [w_x * x + w_h * h + b for w_x, w_h, b in weights]
        f, i, g, o = sigmoid(pre[0]), sigmoid(pre[1]), math.tanh(pre[2]), sigmoid(pre[3])
        c = f * c + i * g
        h = o * math.tanh(c)
        for row, value in zip(range(1, 7), (f, i, g, o, c, h)):
            assert close(table[(row, k)], value, 1e-9, 1e-12), (row, k)


def test_lstm_presets_hold_erase_and_leak_as_the_lesson_says():
    def cells(name):
        events = run_preset("machine-learning/lstm", name)
        return [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "cell c"]

    assert cells("remember-a-pulse")[-1] > 0.96
    assert cells("write-then-erase")[4] < 0.01
    leaky = cells("leaky-memory")
    assert all(close(b, a / 2, 1e-2) for a, b in zip(leaky[1:], leaky[2:]))
    counter = cells("counter")
    assert all(b - a > 0.45 for a, b in zip(counter, counter[1:]))


# -- word2vec ------------------------------------------------------------------------------------


@settings(max_examples=150, deadline=None)
@given(sentences=st.lists(st.lists(st.integers(0, 5), max_size=6), min_size=1, max_size=4), window=st.integers(1, 3))
def test_word2vec_pairs_are_every_neighbour_within_the_window(sentences, window):
    expected = [(s[i], s[j]) for s in sentences for i in range(len(s)) for j in range(len(s))
                if i != j and abs(i - j) <= window]
    assert sorted(w2v.pairs(sentences, window)) == sorted(expected)


@settings(max_examples=150, deadline=None)
@given(v=st.tuples(small, small), u=st.tuples(small, small), label=st.sampled_from([0.0, 1.0]))
def test_word2vec_update_is_a_gradient_step_on_the_logistic_loss(v, u, label):
    model = w2v.Embeddings(2, Prng(1))
    model.vectors[0] = list(v)
    model.contexts[1] = list(u)
    rate = 1e-3
    step = [0.0, 0.0]
    model.update(0, 1, label, rate, step)

    def loss(vx, vy, ux, uy):
        # -log sigmoid(z) and -log(1 - sigmoid(z)), written as softplus so they stay accurate near 0 and 1.
        z = ux * vx + uy * vy
        return math.log1p(math.exp(-z)) if label == 1.0 else math.log1p(math.exp(z))

    h = 1e-6
    args = [v[0], v[1], u[0], u[1]]
    gradient = []
    for k in range(4):
        up, down = args[:], args[:]
        up[k] += h
        down[k] -= h
        gradient.append((loss(*up) - loss(*down)) / (2 * h))
    assert abs(-step[0] / rate - gradient[0]) < 1e-5 and abs(-step[1] / rate - gradient[1]) < 1e-5
    assert abs((u[0] - model.contexts[1][0]) / rate - gradient[2]) < 1e-5
    assert abs((u[1] - model.contexts[1][1]) / rate - gradient[3]) < 1e-5


def test_word2vec_groups_gather_in_the_main_preset():
    topic = "machine-learning/word2vec"
    input = preset(topic, "animals-and-fruits")
    events = run_events(w2v, input)
    positions = final_positions(events)
    groups = input["groups"]
    within = max(math.dist(positions[a], positions[b]) for a in positions for b in positions if groups[a] == groups[b])
    between = min(math.dist(positions[a], positions[b]) for a in positions for b in positions if groups[a] != groups[b])
    assert within < between / 2
    losses = [e["y"] for e in run_preset(topic, "no-negatives") if e["op"] == "plot.add"]
    assert losses[-1] < 0.01


# -- Kalman filter -----------------------------------------------------------------------------


def matmul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(len(b))) for j in range(len(b[0]))] for i in range(len(a))]


def transpose(a):
    return [list(row) for row in zip(*a)]


@settings(max_examples=150, deadline=None)
@given(
    p=small, v=small, variance=st.floats(0.01, 100.0), q=st.tuples(st.floats(0.0, 2.0), st.floats(0.0, 2.0)),
    r=st.floats(0.01, 10.0), readings=st.lists(st.one_of(st.none(), small), min_size=1, max_size=8),
)
def test_kalman_filter_matches_the_matrix_equations(p, v, variance, q, r, readings):
    kalman = kf.Filter(p, v, variance)
    x = [[p], [v]]
    cov = [[variance, 0.0], [0.0, variance]]
    F = [[1.0, 1.0], [0.0, 1.0]]
    H = [[1.0, 0.0]]
    for z in readings:
        kalman.predict(q[0], q[1])
        x = matmul(F, x)
        cov = matmul(matmul(F, cov), transpose(F))
        cov = [[cov[0][0] + q[0], cov[0][1]], [cov[1][0], cov[1][1] + q[1]]]
        if z is not None:
            gain_p = kalman.update(z, r)
            s = matmul(matmul(H, cov), transpose(H))[0][0] + r
            K = [[row[0] / s] for row in matmul(cov, transpose(H))]
            innovation = z - x[0][0]
            x = [[x[0][0] + K[0][0] * innovation], [x[1][0] + K[1][0] * innovation]]
            I_KH = [[1.0 - K[0][0], 0.0], [-K[1][0], 1.0]]
            cov = matmul(I_KH, cov)
            assert close(gain_p, K[0][0], 1e-9, 1e-12)
        assert close(kalman.p, x[0][0], 1e-9, 1e-9) and close(kalman.v, x[1][0], 1e-9, 1e-9)
        assert close(kalman.pp, cov[0][0], 1e-9, 1e-9) and close(kalman.vv, cov[1][1], 1e-9, 1e-9)
        assert close(kalman.pv, cov[0][1], 1e-9, 1e-9) and close(kalman.pv, cov[1][0], 1e-9, 1e-9)
        assert kalman.pp > 0 and kalman.pp * kalman.vv - kalman.pv * kalman.pv >= -1e-9 * kalman.pp * kalman.vv


def test_kalman_variance_settles_and_grows_through_the_gap():
    def variances(name):
        events = run_preset("machine-learning/kalman-filter", name)
        return [e["value"] for e in events if e["op"] == "grid.set" and e["r"] == 6]

    steady = variances("steady")
    assert all(b < a for a, b in zip(steady, steady[1:]))
    gap = variances("gap")
    assert all(b > a for a, b in zip(gap[5:10], gap[6:11]))  # no readings at steps 6 to 10


# -- particle filter ---------------------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(weights=st.lists(st.floats(0.0, 1.0), min_size=1, max_size=20), seed=st.integers(0, 10_000))
def test_systematic_resampling_matches_the_cumulative_sums_and_keeps_proportions(weights, seed):
    assume(sum(weights) > 1e-6)
    chosen = pf.resample(weights, Prng(seed))
    n = len(weights)
    total = sum(weights)
    cumulative = list(accumulate(weights))
    step = total / n
    pointer = Prng(seed).next_double() * step
    expected = []
    for _ in range(n):
        expected.append(min(bisect.bisect_left(cumulative, pointer), n - 1))
        pointer += step
    assert chosen == expected
    for i in range(n):
        share = n * weights[i] / total
        assert share - 1 - 1e-9 <= chosen.count(i) <= share + 1 + 1e-9


def test_particle_filter_finds_the_robot_only_with_uneven_doors_and_resampling():
    def last(name, var):
        return values_of(run_preset("machine-learning/particle-filter", name), var)[-1]

    assert abs(last("three-doors", "estimate") - 8.0) < 0.5
    assert abs(last("evenly-spaced-doors", "estimate") - 8.0) > 2.0
    assert last("no-resampling", "effective particles") < 2.0
    assert abs(last("too-few-particles", "estimate") - 8.0) > 2.0


# -- Metropolis-Hastings -----------------------------------------------------------------------


@settings(max_examples=150, deadline=None)
@given(x=st.floats(-8.0, 8.0), bins=st.integers(1, 30))
def test_mh_bin_of_matches_a_linear_search(x, bins):
    plane = Tracer.none().plane("target", {"x_min": -6, "x_max": 6, "y_min": 0, "y_max": 1})
    edges = [-6 + 12 * k / bins for k in range(bins + 1)]
    b = mh.bin_of(plane, bins, x)
    if x < -6 or x >= 6:
        assert b == -1
    else:
        assert edges[b] - 1e-9 <= x < edges[b + 1] + 1e-9


def histogram_after(events: list[dict], bins: int) -> list[int]:
    counts = [0] * bins
    for e in events:
        if e["op"] == "array.set" and e["id"] == "histogram":
            counts[e["i"]] = e["value"]
    return counts


@settings(max_examples=60, deadline=None)
@given(
    centre=st.integers(-8, 8).map(lambda v: v / 2), start=st.integers(-14, 14).map(lambda v: v / 2),
    step_size=st.sampled_from([0.1, 1.0, 5.0, 30.0]), steps=st.integers(1, 80), shown=st.integers(1, 80),
    every=st.integers(1, 20), bins=st.integers(1, 12), seed=st.integers(0, 1000),
)
def test_mh_histogram_counts_every_visited_point_once(centre, start, step_size, steps, shown, every, bins, seed):
    shown = min(shown, steps)
    bumps = [[centre, 1.0, 1.0]]
    input = {"plane": {"x_min": -6, "x_max": 6, "y_min": 0, "y_max": 1.5}, "bumps": bumps, "bins": bins,
             "steps": steps, "shown": shown, "every": every, "seed": seed, "start": start, "step_size": step_size}
    events = run_events(mh, input)
    # Replay the chain without the tracer and count the points it visits.
    prng = Prng(seed)
    x = start
    p = mh.density(bumps, x)
    counts = [0] * bins
    for _ in range(steps):
        candidate = x + prng.next_gaussian() * step_size
        q = mh.density(bumps, candidate)
        if prng.next_double() * p < q:
            x, p = candidate, q
        if -6 <= x < 6:
            counts[min(int((x + 6) / 12 * bins), bins - 1)] += 1
    assert histogram_after(events, bins) == counts
    assert sum(counts) <= steps


@pytest.mark.parametrize("seed", [1, 2, 3])
def test_mh_samples_have_the_mean_and_variance_of_the_target(seed):
    t = Tracer.none()
    plane = t.plane("target", {"x_min": -6, "x_max": 6, "y_min": 0, "y_max": 1.5})
    histogram = t.array("histogram", [0] * 120)
    chart = t.plot("acceptance", ["acceptance"])
    mh.sample([[1.0, 1.5, 1.0]], plane, histogram, chart, t, 1.0, 2.0, 20000, 1, 20000, Prng(seed))
    counts = [histogram.peek(i) for i in range(120)]
    centres = [-6 + 0.1 * (i + 0.5) for i in range(120)]
    total = sum(counts)
    mean = sum(c * x for c, x in zip(counts, centres)) / total
    variance = sum(c * (x - mean) ** 2 for c, x in zip(counts, centres)) / total
    assert abs(mean - 1.0) < 0.15
    assert abs(variance - 2.25) < 0.4


# -- t-SNE -----------------------------------------------------------------------------------------

point_lists = st.lists(st.lists(st.integers(-3, 3).map(float), min_size=3, max_size=3), min_size=3, max_size=7)


@settings(max_examples=80, deadline=None)
@given(data=point_lists, perplexity=st.sampled_from([1.5, 2.0, 3.0]))
def test_tsne_affinities_are_symmetric_sum_to_one_and_match_the_perplexity(data, perplexity):
    n = len(data)
    assume(perplexity < n - 1)
    assume(len({tuple(p) for p in data}) == n)  # distinct points
    table = Tracer.none().table("affinity", [str(i) for i in range(n)], [str(i) for i in range(n)])
    p = tsne.affinities(data, perplexity, table)
    assert abs(sum(map(sum, p)) - 1.0) < 1e-12
    for i in range(n):
        assert p[i][i] == 0.0
        for j in range(n):
            assert p[i][j] == p[j][i]
    distances = [[sum((a - b) ** 2 for a, b in zip(data[i], data[j])) for j in range(n)] for i in range(n)]
    for i in range(n):
        row = tsne.calibrate(distances[i], i, perplexity)
        assert abs(sum(row) - 1.0) < 1e-12
        nearest = min(distances[i][j] for j in range(n) if j != i)
        ties = [j for j in range(n) if j != i and distances[i][j] == nearest]
        # Even the narrowest bell shares equally between equally near neighbours, so the perplexity cannot fall
        # below their number; above it, the bisection must hit the target.
        achievable = max(perplexity, len(ties))
        entropy = -sum(q * math.log(q) for q in row if q > 0)
        assert abs(math.exp(entropy) - achievable) < 1e-3 * achievable
        if len(ties) > perplexity:
            assert all(abs(row[j] - 1 / len(ties)) < 1e-9 for j in ties)


def kl_divergence(p, ys) -> float:
    n = len(ys)
    kernel = [[0.0 if i == j else 1.0 / (1.0 + (ys[i][0] - ys[j][0]) ** 2 + (ys[i][1] - ys[j][1]) ** 2)
               for j in range(n)] for i in range(n)]
    total = sum(map(sum, kernel))
    return sum(p[i][j] * math.log(p[i][j] / (kernel[i][j] / total))
               for i in range(n) for j in range(n) if i != j and p[i][j] > 0)


@settings(max_examples=60, deadline=None)
@given(data=point_lists, layout=st.lists(st.tuples(small, small), min_size=7, max_size=7))
def test_tsne_step_moves_against_the_gradient_of_the_kl_divergence(data, layout):
    n = len(data)
    table = Tracer.none().table("affinity", [str(i) for i in range(n)], [str(i) for i in range(n)])
    p = tsne.affinities(data, 2.0, table)
    ys = [list(y) for y in layout[:n]]
    plane = Tracer.none().plane("layout", {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5})
    points = [plane.add(x, y) for x, y in ys]
    velocity = [[0.0, 0.0] for _ in range(n)]
    rate = 1e-3
    loss = tsne.step(p, plane, points, velocity, rate, 0.0, 1.0)
    assert close(loss, kl_divergence(p, ys), 1e-9, 1e-12)
    h = 1e-6
    for i in range(n):
        for axis in range(2):
            up = [y[:] for y in ys]
            down = [y[:] for y in ys]
            up[i][axis] += h
            down[i][axis] -= h
            numeric = (kl_divergence(p, up) - kl_divergence(p, down)) / (2 * h)
            moved = plane.x(points[i]) if axis == 0 else plane.y(points[i])
            analytic = (ys[i][axis] - moved) / rate
            assert abs(analytic - numeric) < 1e-5 * max(1.0, abs(numeric))


def test_tsne_presets_separate_the_three_groups():
    for name in ("three-clusters", "low-perplexity", "high-perplexity"):
        input = preset("machine-learning/t-sne", name)
        positions = final_positions(run_events(tsne, input))
        groups = input["groups"]
        within = max(math.dist(positions[a], positions[b]) for a in positions for b in positions if groups[a] == groups[b])
        between = min(math.dist(positions[a], positions[b]) for a in positions for b in positions if groups[a] != groups[b])
        assert within < between, name
