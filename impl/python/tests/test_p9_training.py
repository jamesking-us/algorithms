"""Sparse autoencoder, linear probe, double descent, residual connections, learning-rate schedules, adversarial
examples, Shapley values and conformal prediction, each checked against an independent computation."""

import io
import itertools
import json
import math
from fractions import Fraction
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.machine_learning import adversarial_examples as adv
from topics.machine_learning import conformal_prediction as cp
from topics.machine_learning import double_descent as dd
from topics.machine_learning import linear_probe as lp
from topics.machine_learning import residual_connections as rc
from topics.machine_learning import shapley_values as sv
from topics.machine_learning import sparse_autoencoder as sae
from topics.optimization import learning_rate_schedule as lrs

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "machine-learning/sparse-autoencoder": sae,
    "machine-learning/linear-probe": lp,
    "machine-learning/double-descent": dd,
    "machine-learning/residual-connections": rc,
    "optimization/learning-rate-schedule": lrs,
    "machine-learning/adversarial-examples": adv,
    "machine-learning/shapley-values": sv,
    "machine-learning/conformal-prediction": cp,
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


def variables(events: list[dict]) -> dict:
    """Every variable's last value."""
    return {e["name"]: e["value"] for e in events if e["op"] == "var"}


def notes(events: list[dict]) -> list[str]:
    return [e["text"] for e in events if e["op"] == "note"]


def table_values(events: list[dict], id: str) -> dict:
    """What each cell of a table holds at the end of the run: a number, or a piece of text."""
    cells = {}
    for e in events:
        if e["op"] == "grid.set" and e["id"] == id:
            cells[(e["r"], e["c"])] = e["value"]
        if e["op"] == "grid.text" and e["id"] == id:
            cells[(e["r"], e["c"])] = e["text"]
    return cells


def table_rows(events: list[dict], id: str) -> list[str]:
    """The labels of a table's rows, the ones added during the run included."""
    labels = []
    for e in events:
        if e["op"] == "grid.new" and e["id"] == id:
            labels = list(e["row_labels"])
        if e["op"] == "grid.add_row" and e["id"] == id:
            labels.append(e["label"])
    return labels


def series(events: list[dict], id: str, name: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plot.add" and e["id"] == id and e["series"] == name]


def point_positions(events: list[dict], id: str) -> dict[int, tuple[float, float]]:
    """Where each point of a plane is at the end of the run."""
    return {e["point"]: (e["x"], e["y"]) for e in events if e["op"] in ("plane.add", "plane.move") and e["id"] == id}


def close(a: float, b: float, tolerance: float = 1e-9) -> bool:
    return abs(a - b) <= tolerance * max(1.0, abs(a), abs(b))


def half_up(x: float) -> int:
    """The nearest whole number, halves away from zero."""
    return int(math.floor(abs(x) + 0.5)) * (1 if x >= 0 else -1)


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


def test_no_library_square_root_or_power():
    for module in MODULES.values():
        source = Path(module.__file__).read_text(encoding="utf-8")
        assert "import math" not in source and "**" not in source and "pow(" not in source, module.__name__


@given(st.floats(0, 1e6))
def test_square_root_matches_the_library(x):
    for module in (sae, lp, rc):
        assert close(module.square_root(x), math.sqrt(x), 1e-12)


# --- sparse autoencoder -------------------------------------------------------------------------------------

SAE = "machine-learning/sparse-autoencoder"
coordinates = st.floats(-1.5, 1.5)


def autoencoder_loss(encoder: np.ndarray, bias: np.ndarray, decoder: np.ndarray, points: np.ndarray, penalty: float) -> float:
    """The mean over the points of |D·ReLU(E·x + b) - x|² + penalty · (the sum of the code)."""
    code = np.maximum(points @ encoder.T + bias, 0.0)
    rebuilt = code @ decoder
    return float((((rebuilt - points) ** 2).sum(axis=1) + penalty * code.sum(axis=1)).mean())


def numeric_slope(f, array: np.ndarray, h: float = 1e-6) -> np.ndarray:
    """The slope of f for every entry of the array, by central differences. The array is restored."""
    slope = np.zeros_like(array)
    for index in np.ndindex(array.shape):
        kept = array[index]
        array[index] = kept + h
        above = f()
        array[index] = kept - h
        below = f()
        array[index] = kept
        slope[index] = (above - below) / (2 * h)
    return slope


@given(st.integers(1, 4), st.lists(st.tuples(coordinates, coordinates), min_size=1, max_size=5), seeds,
       st.sampled_from([0.0, 0.5, 3.0]), st.sampled_from([0.05, 0.5]))
@settings(max_examples=150, deadline=None)
def test_autoencoder_step_follows_the_slope_of_the_loss(units, points, seed, penalty, rate):
    model = sae.Autoencoder(units, Prng(seed))
    rng = np.random.default_rng(seed)
    encoder = rng.normal(size=(units, 2))
    bias = rng.uniform(-0.5, 0.5, size=units)
    decoder = np.array(model.decoder)
    xs = np.array(points)
    assume(np.abs(xs @ encoder.T + bias).min() > 1e-3)  # no unit sits on the corner of its ReLU
    model.encoder = encoder.tolist()
    model.bias = bias.tolist()

    def loss():
        return autoencoder_loss(encoder, bias, decoder, xs, penalty)

    encoder_slope = numeric_slope(loss, encoder)
    bias_slope = numeric_slope(loss, bias)
    decoder_slope = numeric_slope(loss, decoder)
    model.step([list(p) for p in points], penalty, rate)
    assert np.allclose(model.encoder, encoder - rate * encoder_slope, atol=1e-6)
    assert np.allclose(model.bias, bias - rate * bias_slope, atol=1e-6)
    # The decoder takes the same kind of step, and each of its directions is then brought back to length 1.
    stepped = decoder - rate * decoder_slope
    assume(np.linalg.norm(stepped, axis=1).min() > 1e-6)
    assert np.allclose(model.decoder, stepped / np.linalg.norm(stepped, axis=1, keepdims=True), atol=1e-6)
    assert np.allclose(np.linalg.norm(np.array(model.decoder), axis=1), 1.0, atol=1e-12)


@given(st.lists(st.integers(0, 359), min_size=1, max_size=6))
def test_feature_directions_are_unit_vectors_at_the_given_angles(angles):
    for angle, (x, y) in zip(angles, sae.feature_directions(angles)):
        assert close(x, math.cos(math.radians(angle)), 1e-12) and close(y, math.sin(math.radians(angle)), 1e-12)


@given(seeds, st.integers(1, 30), st.sampled_from([0.0, 0.5, 0.8, 1.0]))
def test_activations_are_sums_of_features_that_are_switched_on(seed, count, sparsity):
    directions = sae.feature_directions([90, 162, 234, 306, 18])
    points = sae.make_activations(Prng(seed), count, directions, sparsity)
    prng = Prng(seed)
    for point in points:
        expected = np.zeros(2)
        for direction in directions:
            value = prng.next_double()
            if prng.next_double() >= sparsity:
                expected += value * np.array(direction)
        assert np.allclose(point, expected, atol=1e-12)
    if sparsity == 1.0:
        assert all(point == [0.0, 0.0] for point in points)


@given(st.integers(1, 400), st.sampled_from([1, 3, 10]))
def test_the_last_epoch_is_always_shown_and_few_others(epochs, every):
    shown = [epoch for epoch in range(1, epochs + 1) if sae.is_shown(epoch, every, epochs)]
    assert shown[-1] == epochs
    assert len(shown) <= 10 + epochs // (10 * every) + 1


def trained_autoencoder(input: dict):
    """The points and the model at the end of a run, without a trace."""
    prng = Prng(input["seed"])
    features = sae.feature_directions(input["angles"])
    points = sae.make_activations(prng, input["examples"], features, input["sparsity"])
    model = sae.Autoencoder(input["units"], prng)
    for _ in range(input["epochs"]):
        model.step(points, input["penalty"], input["rate"])
    return np.array(features), np.array(points), model


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_autoencoder_trace_reports_what_numpy_measures(seed):
    input = generated(SAE, seed)
    events = run_events(sae, input)
    features, points, model = trained_autoencoder(input)
    encoder = np.array(model.encoder)
    decoder = np.array(model.decoder)
    # The same additions in the same order as the topic, so that a unit exactly at zero is at zero here too.
    before = np.array(model.bias) + encoder[:, 0] * points[:, 0:1] + encoder[:, 1] * points[:, 1:2]
    code = np.maximum(before, 0.0)
    rebuilt = code @ decoder
    error = ((rebuilt - points) ** 2).sum(axis=1).mean()
    assert close(series(events, "error", "error")[-1][1], error)
    assert close(series(events, "active", "active")[-1][1], (code > 0).sum() / len(points))
    fired = (code > 0).sum(axis=0)
    values = variables(events)
    assert values["dead units"] == int((fired == 0).sum())
    cosines = decoder[:, 0:1] * features[:, 0] + decoder[:, 1:2] * features[:, 1]
    found = {int(np.argmax(cosines[j])) for j in range(input["units"]) if fired[j] > 0 and cosines[j].max() >= sae.MATCH}
    assert values["features found"] == len(found)
    assert values["features found"] <= input["units"] - values["dead units"]
    if values["dead units"] == input["units"]:
        # Nothing fires, so every point is rebuilt as the origin and the error is the points' mean squared length.
        assert close(error, (points**2).sum(axis=1).mean())
    table = table_values(events, "units")
    for j in range(input["units"]):
        assert table[(j, 1)] == half_up(100 * cosines[j].max())
        assert table[(j, 2)] == half_up(100 * fired[j] / len(points))


def test_autoencoder_presets_show_what_they_claim():
    recovered = variables(run_events(sae, preset(SAE, "recovered")))
    assert recovered["features found"] == 5

    events = run_events(sae, preset(SAE, "no-penalty"))
    assert series(events, "error", "error")[-1][1] < 1e-3  # rebuilt almost exactly
    assert series(events, "active", "active")[-1][1] > 2.5  # but by several units at once
    assert variables(events)["features found"] < 5
    # The sparse code uses far fewer units per point, and pays for it in reconstruction error.
    sparse = run_events(sae, preset(SAE, "recovered"))
    assert series(sparse, "active", "active")[-1][1] < 1.0
    assert series(sparse, "error", "error")[-1][1] > series(events, "error", "error")[-1][1]

    events = run_events(sae, preset(SAE, "penalty-too-high"))
    assert variables(events)["dead units"] == 8 and variables(events)["features found"] == 0
    assert series(events, "active", "active")[-1][1] == 0.0

    few = variables(run_events(sae, preset(SAE, "too-few-units")))
    assert few["features found"] < 3 and few["dead units"] == 0


def test_recovery_depends_on_the_seed_as_the_lesson_says():
    found = []
    for seed in range(1, 11):
        input = dict(preset(SAE, "recovered"), seed=seed)
        found.append(variables(run_events(sae, input))["features found"])
    assert sorted(found) == [1, 4] + [5] * 8


# --- linear probe -------------------------------------------------------------------------------------------

PROBE = "machine-learning/linear-probe"
# The coordinates a generated point can have: 2·u - 1 for a 53-bit fraction u.
inside = st.integers(0, 2**53 - 1).map(lambda k: 2.0 * (k / 2**53) - 1.0)


def numpy_layers(layers: list[dict], point) -> list[np.ndarray]:
    values = np.array(point, dtype=float)
    result = []
    for k, layer in enumerate(layers):
        values = np.array(layer["weights"], dtype=float) @ values + np.array(layer["biases"], dtype=float)
        if k < len(layers) - 1:
            values = np.maximum(values, 0.0)
        result.append(values)
    return result


@given(seeds, inside, inside)
def test_network_activations_match_numpy(seed, x, y):
    layers = generated(PROBE, seed)["layers"]
    ours = lp.Network(layers).activations([x, y])
    theirs = numpy_layers(layers, [x, y])
    assert len(ours) == len(theirs)
    for a, b in zip(ours, theirs):
        assert np.allclose(a, b, atol=1e-12)


@given(inside, inside)
def test_properties_are_what_their_names_say(x, y):
    assert lp.has_property("same sign", [x, y]) == (np.sign(x) * np.sign(y) > 0)
    assert lp.has_property("right half", [x, y]) == (x > 0)
    assert lp.has_property("upper right", [x, y]) == (x + y > 0)
    # Squares half a unit wide: the square a point is in is found by flooring, here with exact fractions.
    column = math.floor((Fraction(x) + 1) * 2)
    row = math.floor((Fraction(y) + 1) * 2)
    if (x + 1.0) * 2.0 == (Fraction(x) + 1) * 2 and (y + 1.0) * 2.0 == (Fraction(y) + 1) * 2:
        assert lp.has_property("checkerboard", [x, y]) == ((column + row) % 2 == 0)


probe_data = st.integers(1, 4).flatmap(lambda width: st.tuples(
    st.lists(st.tuples(st.lists(st.floats(-2, 2), min_size=width, max_size=width), st.booleans()), min_size=1, max_size=8),
    st.lists(st.floats(-2, 2), min_size=width, max_size=width),
    st.floats(-2, 2)))


@given(probe_data, st.sampled_from([0.1, 0.5, 1.0]))
def test_probe_loss_and_step_match_numpy(data, rate):
    examples, weights, bias = data
    xs = np.array([e[0] for e in examples])
    ys = np.array([1.0 if e[1] else 0.0 for e in examples])
    probe = lp.Probe(len(weights))
    probe.weights = list(weights)
    probe.bias = bias
    scores = xs @ np.array(weights) + bias
    # The sign of a score within rounding of zero depends on the order of the additions, so the
    # accuracy is only compared where every score is clearly positive or negative.
    assume(np.abs(scores).min() > 1e-9)
    labels = [e[1] for e in examples]
    assert close(probe.loss(xs.tolist(), labels), float(np.logaddexp(0.0, -scores * (2 * ys - 1)).mean()))
    assert close(probe.accuracy(xs.tolist(), labels), float(((scores > 0) == (ys == 1)).mean()))
    error = 1.0 / (1.0 + np.exp(-scores)) - ys
    probe.step(xs.tolist(), labels, rate)
    assert np.allclose(probe.weights, np.array(weights) - rate * xs.T @ error / len(ys), atol=1e-12)
    assert close(probe.bias, bias - rate * error.mean(), 1e-12)


@given(probe_data)
def test_a_small_enough_probe_step_never_raises_the_loss(data):
    examples, weights, bias = data
    xs = [e[0] for e in examples]
    labels = [e[1] for e in examples]
    probe = lp.Probe(len(weights))
    probe.weights = list(weights)
    probe.bias = bias
    # The loss curves at most a quarter of the largest eigenvalue of the data's second-moment matrix.
    with_bias = np.hstack([np.array(xs), np.ones((len(xs), 1))])
    curvature = np.linalg.eigvalsh(with_bias.T @ with_bias / len(xs)).max() / 4
    before = probe.loss(xs, labels)
    probe.step(xs, labels, 1.0 / curvature)
    assert probe.loss(xs, labels) <= before + 1e-12


@given(st.lists(st.booleans(), min_size=1, max_size=20), seeds)
def test_shuffled_labels_are_the_same_labels_in_another_order(labels, seed):
    kept = list(labels)
    mixed = lp.shuffled(labels, Prng(seed))
    assert labels == kept
    assert sorted(mixed) == sorted(labels)


@given(st.lists(st.tuples(st.floats(-3, 3), st.floats(-3, 3)), min_size=1, max_size=5))
def test_probe_cosine_matches_numpy(pairs):
    a = np.array([p[0] for p in pairs])
    b = np.array([p[1] for p in pairs])
    lengths = np.linalg.norm(a) * np.linalg.norm(b)
    assume(lengths == 0 or lengths > 1e-6)
    assert close(lp.cosine(a.tolist(), b.tolist()), 0.0 if lengths == 0 else float(a @ b / lengths), 1e-9)


def numpy_probe(xs: np.ndarray, ys: np.ndarray, rate: float, epochs: int) -> tuple[np.ndarray, float]:
    """Logistic regression by gradient descent from zero, written with whole-array operations."""
    weights = np.zeros(xs.shape[1])
    bias = 0.0
    for _ in range(epochs):
        error = 1.0 / (1.0 + np.exp(-(xs @ weights + bias))) - ys
        weights = weights - rate * xs.T @ error / len(ys)
        bias = bias - rate * error.mean()
    return weights, bias


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_probe_trace_matches_a_probe_trained_with_numpy(seed):
    input = generated(PROBE, seed)
    events = run_events(lp, input)
    prng = Prng(input["seed"])
    train = [[2.0 * prng.next_double() - 1.0, 2.0 * prng.next_double() - 1.0] for _ in range(input["train"])]
    test = [[2.0 * prng.next_double() - 1.0, 2.0 * prng.next_double() - 1.0] for _ in range(input["held_out"])]
    train_labels = [lp.has_property(input["property"], p) for p in train]
    test_labels = [lp.has_property(input["property"], p) for p in test]
    control_train = list(train_labels)
    prng.shuffle(control_train)
    control_test = list(test_labels)
    prng.shuffle(control_test)
    table = table_values(events, "accuracy")
    assert all(0 <= value <= 100 for value in table.values())
    for row, layer in enumerate(input["probed"]):
        train_xs = np.array([numpy_layers(input["layers"], p)[layer - 1] for p in train])
        test_xs = np.array([numpy_layers(input["layers"], p)[layer - 1] for p in test])
        for name, column, fit_labels, check_labels in ((f"layer {layer}", 0, train_labels, test_labels),
                                                       (f"layer {layer} shuffled", 2, control_train, control_test)):
            ys = np.array([1.0 if label else 0.0 for label in fit_labels])
            weights, bias = numpy_probe(train_xs, ys, input["rate"], input["epochs"])
            curve = series(events, "probe loss", name)
            assert close(curve[0][1], math.log(2.0))  # a probe of all zeros gives every label a half
            assert curve[-1][0] == input["epochs"]
            scores = train_xs @ weights + bias
            assert close(curve[-1][1], float(np.logaddexp(0.0, -scores * (2 * ys - 1)).mean()), 1e-7)
            held_out = test_xs @ weights + bias
            if np.abs(scores).min() > 1e-9:
                assert table[(row, column)] == half_up(100 * float(((scores > 0) == (ys == 1)).mean()))
            if np.abs(held_out).min() > 1e-9:
                right = (held_out > 0) == np.array(check_labels)
                assert table[(row, column + 1)] == half_up(100 * float(right.mean()))


def test_probe_presets_show_what_they_claim():
    events = run_events(lp, preset(PROBE, "second-layer-only"))
    table = table_values(events, "accuracy")
    assert table[(0, 1)] < 70 and table[(1, 1)] >= 90
    assert variables(events)["probe along output weights %"] >= 90
    assert table[(0, 2)] < 80 and table[(1, 2)] < 80  # the control: shuffled labels are not fitted

    events = run_events(lp, preset(PROBE, "both-layers"))
    table = table_values(events, "accuracy")
    assert table[(0, 1)] >= 90 and table[(1, 1)] >= 90
    assert abs(variables(events)["probe along output weights %"]) < 50  # readable, but not what the output reads

    events = run_events(lp, preset(PROBE, "control-task"))
    table = table_values(events, "accuracy")
    assert table[(0, 0)] == 100 and table[(0, 2)] == 100 and table[(1, 2)] == 100
    assert table[(0, 3)] < 70 and table[(1, 3)] < 70  # and nothing carries over to new points
    assert "proves nothing" in notes(events)[-1]

    events = run_events(lp, preset(PROBE, "not-linear"))
    table = table_values(events, "accuracy")
    assert table[(0, 1)] < 70 and table[(1, 1)] < 70
    assert "No probe here reads" in notes(events)[-1]


def test_what_the_probe_lesson_says_about_other_seeds():
    layer_two = []
    shuffled_fits = []
    for seed in range(1, 9):
        table = table_values(run_events(lp, dict(preset(PROBE, "second-layer-only"), seed=seed)), "accuracy")
        layer_two.append(table[(1, 1)])
        shuffled_fits += [table[(0, 2)], table[(1, 2)]]
    assert min(layer_two) == 87 and max(layer_two) == 98
    assert max(shuffled_fits) == 73  # sixty training points: shuffled labels are never fitted well
    few = []
    for seed in range(1, 9):
        table = table_values(run_events(lp, dict(preset(PROBE, "control-task"), seed=seed)), "accuracy")
        few += [table[(0, 2)], table[(1, 2)]]
    assert min(few) == 70 and max(few) == 100  # ten training points: they often are


@given(inside, inside)
def test_both_layers_of_the_preset_network_hold_the_whole_input(x, y):
    """The lesson's point about the checkerboard: x and y can be recovered exactly from either layer, so the
    property is determined by the activations even though no straight cut reads it."""
    first, second, output = lp.Network(preset(PROBE, "not-linear")["layers"]).activations([x, y])
    assert close(first[0] - first[1], x, 1e-12) and close(first[2] - first[3], y, 1e-12)
    assert close((second[0] - second[1] + second[2] - second[3]) / 2, x, 1e-12)
    assert close((second[0] - second[1] - second[2] + second[3]) / 2, y, 1e-12)
    # The output is positive exactly when x and y have the same sign: |x + y| - |x - y|.
    assert close(output[0], abs(x + y) - abs(x - y), 1e-12)


# --- double descent -----------------------------------------------------------------------------------------

DESCENT = "machine-learning/double-descent"


@given(st.floats(-1, 1), st.integers(1, 40))
def test_legendre_matches_numpy(x, count):
    ours = dd.legendre(x, count)
    assert len(ours) == count
    assert np.allclose(ours, np.polynomial.legendre.legvander([x], count - 1)[0], atol=1e-9)


@given(st.integers(1, 7), seeds)
def test_solve_matches_numpy(n, seed):
    rng = np.random.default_rng(seed)
    a = rng.normal(size=(n, n))
    b = rng.normal(size=n)
    assume(np.linalg.cond(a) < 1e6)
    assert np.allclose(dd.solve(a.tolist(), b.tolist()), np.linalg.solve(a, b), rtol=1e-7, atol=1e-7)


def training_set(count: int, noise: float, seed: int) -> tuple[list[float], list[float]]:
    prng = Prng(seed)
    xs = [-0.95 + 1.9 * k / (count - 1) for k in range(count)]
    return xs, [math.sin(3.0 * x) + noise * prng.next_gaussian() for x in xs]


@given(st.integers(2, 8), st.integers(1, 18), st.sampled_from([1e-4, 0.01, 1.0]), seeds)
def test_fit_minimises_the_ridge_objective(count, p, ridge, seed):
    xs, ys = training_set(count, 0.5, seed)
    features = np.polynomial.legendre.legvander(xs, p - 1)
    weights = dd.fit([dd.legendre(x, p) for x in xs], ys, ridge)
    expected = np.linalg.solve(features.T @ features + ridge * np.eye(p), features.T @ np.array(ys))
    assert np.allclose(weights, expected, rtol=1e-6, atol=1e-6)


@given(st.integers(2, 8), st.integers(0, 10), seeds)
def test_with_a_negligible_ridge_the_fit_is_the_least_squares_fit_of_smallest_norm(count, extra, seed):
    xs, ys = training_set(count, 0.5, seed)
    for p in (max(1, count - extra), count + extra):
        features = np.polynomial.legendre.legvander(xs, p - 1)
        weights = np.array(dd.fit([dd.legendre(x, p) for x in xs], ys, 1e-8))
        expected = np.linalg.lstsq(features, np.array(ys), rcond=None)[0]
        assert np.allclose(features @ weights, features @ expected, atol=1e-4)  # the same fit at the points
        assert np.allclose(weights, expected, atol=1e-3)  # and the same weights
        if p >= count:
            assert np.allclose(features @ weights, ys, atol=1e-4)  # which passes through every point


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_descent_trace_matches_numpy(seed):
    input = generated(DESCENT, seed)
    events = run_events(dd, input)
    count = input["points"]
    xs, ys = training_set(count, input["noise"], input["seed"])
    grid = np.linspace(-1.0, 1.0, input["grid"])
    test = series(events, "error", "test")
    train = series(events, "error", "train")
    assert [x for x, _ in test] == input["sizes"] == [x for x, _ in train]
    if input["ridge"] >= 1e-4:
        for (p, test_error), (_, train_error) in zip(test, train):
            features = np.polynomial.legendre.legvander(xs, p - 1)
            weights = np.linalg.solve(features.T @ features + input["ridge"] * np.eye(p), features.T @ np.array(ys))
            assert close(train_error, float(((features @ weights - ys) ** 2).mean()), 1e-6)
            predicted = np.polynomial.legendre.legvander(grid, p - 1) @ weights
            assert close(test_error, float(((predicted - np.sin(3.0 * grid)) ** 2).mean()), 1e-6)
    errors = [y for _, y in test]
    values = variables(events)
    assert values["worst test error at features"] == input["sizes"][errors.index(max(errors))]
    assert values["worst test error x 1000"] == half_up(1000 * max(errors))
    assert values["last test error x 1000"] == half_up(1000 * errors[-1])
    assert all(error >= 0 for error in errors)


def test_descent_presets_show_what_they_claim():
    events = run_events(dd, preset(DESCENT, "noisy"))
    test = dict(series(events, "error", "test"))
    train = dict(series(events, "error", "train"))
    assert variables(events)["worst test error at features"] == 12
    assert test[12] > 2.0  # the peak, where features = points
    first_dip = min(test[p] for p in range(1, 12))
    assert first_dip < 0.05 and test[12] > 50 * first_dip
    assert test[40] < 0.05 and test[12] > 50 * test[40]  # the second descent
    assert all(train[p] < 1e-6 for p in train if p >= 12)  # every fit from there on passes through the points
    assert all(train[p] > 1e-4 for p in train if p < 12)  # and none before could
    # What the lesson admits: here the second descent does not get below the first dip.
    assert test[40] > first_dip
    assert "peaks at 12 features" in notes(events)[-1]

    events = run_events(dd, preset(DESCENT, "no-noise"))
    test = dict(series(events, "error", "test"))
    assert max(test[p] for p in test if p >= 6) < 0.05
    assert "No peak" in notes(events)[-1]

    events = run_events(dd, preset(DESCENT, "ridge"))
    test = dict(series(events, "error", "test"))
    assert test[12] < 0.1 and test[13] < 0.1  # where the peak was
    assert max(test[p] for p in test if p >= 6) < 0.2
    assert "No peak" in notes(events)[-1]

    events = run_events(dd, preset(DESCENT, "ten-points"))
    assert variables(events)["worst test error at features"] == 10
    assert "peaks at 10 features" in notes(events)[-1]


@given(st.integers(2, 12), st.integers(2, 20))
def test_even_and_odd_features_do_not_mix_on_symmetric_points(count, p):
    """Why the errors in the sweep change in pairs: on points placed symmetrically about 0, every even
    polynomial is at right angles to every odd one, so the two halves of the fit are found separately."""
    xs = [-0.95 + 1.9 * k / (count - 1) for k in range(count)]
    features = np.array([dd.legendre(x, p) for x in xs])
    mixed = features[:, 0::2].T @ features[:, 1::2]
    assert np.allclose(mixed, 0.0, atol=1e-9)


def test_what_the_descent_lesson_says_about_other_seeds_and_sizes():
    def worst(points: int, seed: int) -> tuple[int, float]:
        values = variables(run_events(dd, dict(preset(DESCENT, "noisy"), points=points, seed=seed)))
        return values["worst test error at features"], values["worst test error x 1000"] / 1000

    twelve = [worst(12, seed) for seed in range(1, 7)]
    assert all(place == 12 for place, _ in twelve)  # the peak is always at the interpolation threshold
    heights = [height for _, height in twelve]
    assert heights.index(min(heights)) == 1 and 2.5 < min(heights) < 2.6 and 67 < max(heights) < 68
    assert all(worst(8, seed)[0] == 1 for seed in range(1, 7))  # eight points: no peak above the 1-feature fit
    sixteen = [worst(16, seed) for seed in range(1, 7)]
    assert all(place == 16 and 1000 < height < 100000 for place, height in sixteen)


# --- residual connections -----------------------------------------------------------------------------------

RESIDUAL = "machine-learning/residual-connections"
wirings = st.sampled_from(["plain", "residual", "residual+norm"])


def random_network(depth: int, width: int, wiring: str, seed: int) -> rc.DeepNetwork:
    """A network whose every parameter, biases included, is away from zero."""
    net = rc.DeepNetwork(depth, width, wiring, Prng(seed), 0.5)
    rng = np.random.default_rng(seed)
    net.w_in = rng.normal(size=width).tolist()
    net.b_in = rng.uniform(-0.5, 0.5, size=width).tolist()
    net.weights = (0.6 * rng.normal(size=(depth, width, width))).tolist()
    net.biases = rng.uniform(-0.3, 0.3, size=(depth, width)).tolist()
    net.w_out = rng.normal(size=width).tolist()
    net.b_out = float(rng.uniform(-0.5, 0.5))
    return net


def numpy_forward(net: rc.DeepNetwork, x: float) -> tuple[float, float]:
    """The network's output, and how close any unit came to the corner of its ReLU."""
    h = np.array(net.w_in) * x + np.array(net.b_in)
    margin = math.inf
    for layer in range(net.depth):
        read = h / np.sqrt((h * h).mean() + 1e-6) if net.wiring == "residual+norm" else h
        before = np.array(net.weights[layer]) @ read + np.array(net.biases[layer])
        margin = min(margin, float(np.abs(before).min()))
        branch = np.maximum(before, 0.0)
        h = branch if net.wiring == "plain" else h + branch
    return float(np.array(net.w_out) @ h + net.b_out), margin


def numpy_loss(net: rc.DeepNetwork, xs: list[float], ys: list[float]) -> float:
    return float(np.mean([(numpy_forward(net, x)[0] - y) ** 2 for x, y in zip(xs, ys)]))


def parameters(net: rc.DeepNetwork, slopes: rc.Slopes):
    """Every parameter as (the list holding it, its index there, the slope backpropagation gave it)."""
    for i in range(net.width):
        yield net.w_in, i, slopes.w_in[i]
        yield net.b_in, i, slopes.b_in[i]
        yield net.w_out, i, slopes.w_out[i]
    for layer in range(net.depth):
        for j in range(net.width):
            yield net.biases[layer], j, slopes.biases[layer][j]
            for i in range(net.width):
                yield net.weights[layer][j], i, slopes.weights[layer][j][i]


examples = st.lists(st.tuples(st.floats(-1, 1), st.floats(-1, 1)), min_size=1, max_size=4)


@given(st.integers(1, 4), st.integers(1, 3), wirings, seeds, examples)
@settings(max_examples=150, deadline=None)
def test_forward_pass_matches_numpy(depth, width, wiring, seed, data):
    net = random_network(depth, width, wiring, seed)
    for x, _ in data:
        assert close(net.predict(x), numpy_forward(net, x)[0])
        run = net.forward(x)
        assert len(run.streams) == depth + 1 and len(run.branches) == depth
        if wiring == "residual+norm":
            # What a normalising layer reads has root-mean-square size 1 (just under, because of the 1e-6).
            for read in run.reads:
                assert np.mean(np.square(read)) <= 1.0 + 1e-12


@given(st.integers(1, 4), st.integers(1, 3), wirings, seeds, examples)
@settings(max_examples=150, deadline=None)
def test_backpropagation_matches_finite_differences(depth, width, wiring, seed, data):
    net = random_network(depth, width, wiring, seed)
    xs = [x for x, _ in data]
    ys = [y for _, y in data]
    assume(min(numpy_forward(net, x)[1] for x in xs) > 1e-3)
    slopes = rc.backward(net, xs, ys)
    assert close(slopes.loss, numpy_loss(net, xs, ys))
    h = 1e-6
    for holder, index, slope in parameters(net, slopes):
        kept = holder[index]
        holder[index] = kept + h
        above = numpy_loss(net, xs, ys)
        holder[index] = kept - h
        below = numpy_loss(net, xs, ys)
        holder[index] = kept
        assert close(slope, (above - below) / (2 * h), 1e-4), (slope, (above - below) / (2 * h))
    kept = net.b_out
    net.b_out = kept + h
    above = numpy_loss(net, xs, ys)
    net.b_out = kept - h
    below = numpy_loss(net, xs, ys)
    net.b_out = kept
    assert close(slopes.b_out, (above - below) / (2 * h), 1e-4)
    assert all(value >= 0.0 for value in slopes.signal)


@given(st.integers(1, 6), st.integers(1, 4), seeds, st.floats(-1, 1))
def test_with_empty_layers_a_skip_connection_carries_the_input_through_and_a_plain_network_loses_it(depth, width, seed, x):
    for wiring in ("plain", "residual", "residual+norm"):
        net = random_network(depth, width, wiring, seed)
        net.weights = np.zeros((depth, width, width)).tolist()
        net.biases = np.zeros((depth, width)).tolist()
        first = np.array(net.w_in) * x + np.array(net.b_in)
        expected = net.b_out if wiring == "plain" else float(np.array(net.w_out) @ first + net.b_out)
        assert close(net.predict(x), expected)


@given(st.integers(1, 3), st.integers(1, 3), wirings, seeds, examples, st.sampled_from([0.0, 0.9]), st.sampled_from([0.001, 0.05]))
def test_update_is_gradient_descent_with_momentum(depth, width, wiring, seed, data, momentum, rate):
    net = random_network(depth, width, wiring, seed)
    xs = [x for x, _ in data]
    ys = [y for _, y in data]
    start = np.array(net.weights)
    first = rc.backward(net, xs, ys)
    rc.update(net, first, rate, momentum)
    assert np.allclose(net.weights, start - rate * np.array(first.weights), atol=1e-12)
    second = rc.backward(net, xs, ys)
    b_out = net.b_out
    rc.update(net, second, rate, momentum)
    # The second step repeats `momentum` of the first and adds its own.
    velocity = -momentum * rate * np.array(first.weights) - rate * np.array(second.weights)
    assert np.allclose(net.weights, start - rate * np.array(first.weights) + velocity, atol=1e-12)
    assert close(net.b_out, b_out - momentum * rate * first.b_out - rate * second.b_out, 1e-12)


@given(seeds)
@settings(max_examples=60, deadline=None)
def test_residual_trace_is_consistent(seed):
    input = generated(RESIDUAL, seed)
    events = run_events(rc, input)
    values = variables(events)
    losses = series(events, "loss", "loss")
    bars = {}
    for e in events:
        if e["op"] == "array.new" and e["id"] == "error signal per layer":
            bars = dict(enumerate(e["values"]))
        if e["op"] == "array.set" and e["id"] == "error signal per layer":
            bars[e["i"]] = e["value"]
    assert len(bars) == input["depth"]
    assert all(0 <= value <= 100 for value in bars.values())
    assert all(0.0 <= loss <= rc.LIMIT for _, loss in losses)
    # The level the closing note measures the loss against is drawn across the whole chart.
    assert series(events, "loss", "fitted below this") == [(0, rc.FITTED), (input["epochs"], rc.FITTED)]
    count = input["points"]
    xs = [-1.0 + 2.0 * k / (count - 1) for k in range(count)]
    ys = [math.sin(math.pi * x) for x in xs]
    net = rc.DeepNetwork(input["depth"], input["width"], input["wiring"], Prng(input["seed"]), input["start"])
    if len(losses) > 0:
        assert losses[0][0] == 0 and close(losses[0][1], numpy_loss(net, xs, ys), 1e-7)
    if "passed" in notes(events)[-1]:
        assert values["epoch"] <= input["epochs"]
        assert len(losses) == 0 or losses[-1][0] < values["epoch"]
    else:
        assert losses[-1][0] == input["epochs"] == values["epoch"]
        assert values["loss x 1000"] == half_up(1000 * losses[-1][1])
        # The tallest bar is the scale the others are measured against.
        assert max(bars.values()) in (0, 100)


def test_residual_presets_show_what_they_claim():
    events = run_events(rc, preset(RESIDUAL, "plain-deep"))
    losses = series(events, "loss", "loss")
    assert losses[-1][1] > 0.95 * losses[0][1]  # 400 epochs later the loss is where it started
    assert "almost no error signal reaches the early layers" in notes(events)[-1]
    assert variables(events)["signal after the last layer, % of the first"] <= 2

    for name in ("residual", "residual-norm"):
        events = run_events(rc, preset(RESIDUAL, name))
        assert series(events, "loss", "loss")[-1][1] < rc.FITTED, name
        assert "The curve is fitted" in notes(events)[-1]
        assert "skip connection carries the signal past them" in notes(events)[-1]

    events = run_events(rc, preset(RESIDUAL, "plain-shallow"))
    assert series(events, "loss", "loss")[-1][1] < rc.FITTED
    assert notes(events)[-1] == "The curve is fitted"

    # The three deep inputs are the same network: same depth, width, seed and starting scale.
    deep = [preset(RESIDUAL, name) for name in ("plain-deep", "residual", "residual-norm")]
    for key in ("depth", "width", "seed", "start", "points", "momentum", "epochs"):
        assert len({input[key] for input in deep}) == 1, key


def test_without_normalisation_the_residual_network_needs_the_smaller_rate():
    """Why the `residual` input uses a rate ten times smaller than the other three, as its lesson says."""
    slow = preset(RESIDUAL, "residual")
    fast = preset(RESIDUAL, "residual-norm")
    assert slow["rate"] == 0.001 and fast["rate"] == 0.01
    events = run_events(rc, dict(slow, rate=fast["rate"]))
    assert "The loss has passed 10000 at epoch 5" in notes(events)[-1]


def test_what_the_residual_lesson_says_about_other_seeds():
    def outcomes(**changes) -> list[str]:
        kinds = []
        for seed in range(1, 7):
            last = notes(run_events(rc, dict(preset(RESIDUAL, "plain-deep"), seed=seed, **changes)))[-1]
            kinds.append("fitted" if last.startswith("The curve is fitted") else "blown up" if "passed" in last
                         else "stalled" if "hardly moved" in last else "falling")
        return kinds

    assert outcomes() == ["stalled"] * 6
    assert sorted(outcomes(start=0.71)) == ["falling"] * 3 + ["fitted"] + ["stalled"] * 2
    assert outcomes(wiring="residual+norm") == ["fitted"] * 6
    slow = outcomes(wiring="residual", rate=0.001)
    assert slow[3] == "fitted"  # seed 4, the one the input uses
    assert sorted(slow) == ["blown up"] + ["falling"] * 4 + ["fitted"]


# --- warm-up and learning-rate schedules --------------------------------------------------------------------

SCHEDULE = "optimization/learning-rate-schedule"
surfaces = st.tuples(st.floats(-1, 1), st.floats(-1, 1), st.floats(0.1, 2), st.floats(0.1, 2), st.floats(0, 1))


@given(surfaces, st.floats(-2, 2), st.floats(-2, 2))
def test_schedule_gradient_matches_finite_differences(surface, x, y):
    surface = list(surface)
    h = 1e-5
    gx, gy = lrs.gradient(surface, x, y)
    assert close(gx, (lrs.value(surface, x + h, y) - lrs.value(surface, x - h, y)) / (2 * h), 1e-6)
    assert close(gy, (lrs.value(surface, x, y + h) - lrs.value(surface, x, y - h)) / (2 * h), 1e-6)
    assert lrs.value(surface, x, y) >= 0.0
    assert lrs.value(surface, surface[0], surface[1]) == 0.0


@given(st.integers(1, 200), st.integers(0, 250), st.floats(0.001, 2))
def test_schedules_have_the_shapes_their_names_promise(steps, warmup, peak):
    for step in range(1, steps + 1):
        assert lrs.rate_at("constant", step, steps, peak, warmup) == peak
        # Step decay: the full rate for the first third, 30% for the second, 9% for the last.
        cut = 1.0 if Fraction(step, steps) <= Fraction(1, 3) else 0.3 if Fraction(step, steps) <= Fraction(2, 3) else 0.09
        assert close(lrs.rate_at("step decay", step, steps, peak, warmup), peak * cut, 1e-12)
        climbing = lrs.rate_at("warm-up", step, steps, peak, warmup)
        falling = lrs.rate_at("warm-up + cosine", step, steps, peak, warmup)
        if step <= warmup:
            assert close(climbing, peak * step / warmup, 1e-12) and falling == climbing
        else:
            assert climbing == peak
            progress = (step - warmup) / (steps - warmup)
            assert close(falling, peak * 0.5 * (1.0 + math.cos(math.pi * progress)), 1e-9)
        assert 0.0 <= falling <= peak * (1 + 1e-12) and 0.0 < climbing <= peak * (1 + 1e-12)
    if steps > warmup:
        assert abs(lrs.rate_at("warm-up + cosine", steps, steps, peak, warmup)) < 1e-9  # it ends at zero
        after = [lrs.rate_at("warm-up + cosine", step, steps, peak, warmup) for step in range(max(warmup, 1), steps + 1)]
        assert all(a >= b for a, b in zip(after, after[1:]))


def schedule_values(events: list[dict], name: str) -> dict[int, float]:
    return dict(series(events, "value", name))


@given(seeds)
@settings(max_examples=80, deadline=None)
def test_schedule_trace_is_consistent(seed):
    input = generated(SCHEDULE, seed)
    events = run_events(lrs, input)
    values = variables(events)
    names = input["schedules"]
    steps = input["steps"]
    warmup = input["warmup"]
    for name in names:
        assert all(0.0 <= rate <= input["peak"] * (1 + 1e-12) for _, rate in series(events, "rate", name))
        heights = schedule_values(events, name)
        assert all(height >= 0.0 for height in heights.values())
        assert max(heights) == steps
        later = [half_up(1000 * height) for step, height in heights.items() if step > 0]
        assert values[name + ": highest value x 1000"] >= max(later)
    for x, y in point_positions(events, "valley").values():
        assert -2 <= x <= 2 and -2 <= y <= 2
    # Runs that have had the same rates so far are in the same place: they share the start and the noise.
    if "warm-up" in names and "warm-up + cosine" in names:
        plain = schedule_values(events, "warm-up")
        cosine = schedule_values(events, "warm-up + cosine")
        assert all(plain[step] == cosine[step] for step in plain if step <= warmup)
    if "constant" in names and "step decay" in names:
        constant = schedule_values(events, "constant")
        decayed = schedule_values(events, "step decay")
        assert all(constant[step] == decayed[step] for step in constant if 3 * step <= steps)
    if "constant" in names and "warm-up" in names and warmup == 0:
        assert schedule_values(events, "constant") == schedule_values(events, "warm-up")


@given(seeds)
@settings(max_examples=80, deadline=None)
def test_rate_chart_draws_the_true_shape_of_each_schedule(seed):
    """The rate chart leaves some steps out. Joining the drawn points with straight lines must not misstate the
    rate at a step that was left out: it lies between its two drawn neighbours, so a flat stretch is drawn flat
    and a cut is drawn as a cut."""
    input = generated(SCHEDULE, seed)
    events = run_events(lrs, input)
    steps, peak, warmup = input["steps"], input["peak"], input["warmup"]
    for name in input["schedules"]:
        drawn = series(events, "rate", name)
        assert [x for x, _ in drawn] == sorted({x for x, _ in drawn})
        assert drawn[0][0] == 1 and drawn[-1][0] == steps
        assert all(y == lrs.rate_at(name, x, steps, peak, warmup) for x, y in drawn)
        for (x1, y1), (x2, y2) in zip(drawn, drawn[1:]):
            for step in range(x1 + 1, x2):
                assert min(y1, y2) <= lrs.rate_at(name, step, steps, peak, warmup) <= max(y1, y2)


@given(seeds)
@settings(max_examples=80, deadline=None)
def test_without_momentum_noise_or_walls_the_walk_is_a_product_of_shrink_factors(seed):
    """On a plain quadratic each step multiplies the distance from the minimum by (1 - 2·curvature·rate)."""
    input = generated(SCHEDULE, seed)
    input["momentum"] = 0.0
    input["noise"] = 0.0
    input["surface"][4] = 0.0
    cx, cy, a, b, _ = input["surface"]
    events = run_events(lrs, input)
    index = 0
    for name in input["schedules"]:
        x, y = input["start"]
        inside_all_the_way = True
        for step in range(1, input["steps"] + 1):
            rate = lrs.rate_at(name, step, input["steps"], input["peak"], input["warmup"])
            x = cx + (x - cx) * (1.0 - 2.0 * a * rate)
            y = cy + (y - cy) * (1.0 - 2.0 * b * rate)
            inside_all_the_way = inside_all_the_way and abs(x) <= 2 and abs(y) <= 2
        if inside_all_the_way:
            ended = point_positions(events, "valley")[index]
            assert close(ended[0], x, 1e-7) and close(ended[1], y, 1e-7)
        index += 1


def test_schedule_presets_show_what_they_claim():
    values = variables(run_events(lrs, preset(SCHEDULE, "warm-up")))
    start = 1000 * lrs.value(preset(SCHEDULE, "warm-up")["surface"], -1.6, 1.4)
    assert values["constant: highest value x 1000"] > 2 * start > values["warm-up: highest value x 1000"]
    assert values["constant: mean value at the end x 1000"] > 100 * values["warm-up: mean value at the end x 1000"]

    values = variables(run_events(lrs, preset(SCHEDULE, "cosine-decay")))
    assert values["warm-up + cosine: mean value at the end x 1000"] * 4 < values["warm-up: mean value at the end x 1000"]
    assert values["warm-up + cosine: highest value x 1000"] == values["warm-up: highest value x 1000"]

    events = run_events(lrs, preset(SCHEDULE, "step-decay"))
    values = variables(events)
    assert values["step decay: highest value x 1000"] > 2 * start > values["warm-up + cosine: highest value x 1000"]
    assert values["step decay: mean value at the end x 1000"] < 20
    assert "(step decay)" in notes(events)[0] and "(warm-up + cosine)" in notes(events)[0]

    events = run_events(lrs, preset(SCHEDULE, "low-rate"))
    values = variables(events)
    assert notes(events)[0] == "No run is thrown above twice its starting value"
    # With so low a rate the walk needs every step it can get: the two schedules that cut the rate end higher.
    held = max(values["constant: mean value at the end x 1000"], values["warm-up: mean value at the end x 1000"])
    cut = min(values["warm-up + cosine: mean value at the end x 1000"], values["step decay: mean value at the end x 1000"])
    assert held < cut


def test_what_the_schedule_lesson_says_about_curvature_and_other_seeds():
    input = preset(SCHEDULE, "warm-up")
    surface = input["surface"]
    h = 1e-4

    def curvature(x: float, y: float) -> float:
        return (lrs.gradient(surface, x, y + h)[1] - lrs.gradient(surface, x, y - h)[1]) / (2 * h)

    # Across the valley the surface curves about twenty times more sharply at the start than at the bottom.
    at_start = curvature(*input["start"])
    at_bottom = curvature(surface[0], surface[1])
    assert round(at_start, 1) == 12.4 and round(at_bottom, 1) == 0.6
    # Gradient descent with momentum m is stable on curvature c only while rate · c < 2 · (1 + m).
    limit = 2 * (1 + input["momentum"])
    assert round(limit / at_start, 2) == 0.29 and round(limit / at_bottom, 1) == 6.0
    assert limit / at_start < input["peak"] < limit / at_bottom
    start = 1000 * lrs.value(surface, *input["start"])
    for seed in range(1, 7):
        values = variables(run_events(lrs, dict(input, seed=seed)))
        assert values["constant: highest value x 1000"] > 2 * start > values["warm-up: highest value x 1000"]
        values = variables(run_events(lrs, dict(preset(SCHEDULE, "cosine-decay"), seed=seed)))
        assert values["warm-up + cosine: mean value at the end x 1000"] < values["warm-up: mean value at the end x 1000"]


# --- adversarial examples -----------------------------------------------------------------------------------

ATTACK = "machine-learning/adversarial-examples"
small = st.floats(-2, 2)


def true_class_loss(model, x: list[float], label: int) -> float:
    score = model.score(x)
    return float(np.logaddexp(0.0, -score if label == 1 else score))


def random_model(kind: str, dim: int, seed: int):
    rng = np.random.default_rng(seed)
    if kind == "logistic":
        model = adv.Logistic(dim)
        model.weights = rng.normal(size=dim).tolist()
        model.bias = float(rng.normal())
        return model
    model = adv.Network(dim, 3, Prng(seed))
    model.c = rng.normal(size=3).tolist()
    model.bias = float(rng.normal())
    return model


@given(st.sampled_from(["logistic", "network"]), st.integers(1, 6), seeds, st.data(), st.integers(0, 1))
def test_input_slope_matches_finite_differences(kind, dim, seed, data, label):
    model = random_model(kind, dim, seed)
    x = data.draw(st.lists(small, min_size=dim, max_size=dim))
    slope = model.input_slope(x, label)
    h = 1e-6
    for i in range(dim):
        above = list(x)
        above[i] += h
        below = list(x)
        below[i] -= h
        numeric = (true_class_loss(model, above, label) - true_class_loss(model, below, label)) / (2 * h)
        assert close(slope[i], numeric, 1e-6)


@given(st.integers(1, 6), seeds, st.data(), st.integers(0, 1), st.floats(0.01, 1.0))
def test_no_step_of_the_same_size_hurts_a_linear_model_more_than_the_sign_step(dim, seed, data, label, size):
    model = random_model("logistic", dim, seed)
    x = data.draw(st.lists(small, min_size=dim, max_size=dim))
    slope = model.input_slope(x, label)
    assume(all(abs(g) > 1e-12 for g in slope))
    there = adv.moved(x, [adv.sign(g) for g in slope], size)
    # Every coordinate's change pushes the score the same way, so the changes add up to size · Σ|w|.
    toward_wrong = -1.0 if label == 1 else 1.0
    assert close(model.score(there) - model.score(x), toward_wrong * size * float(np.abs(model.weights).sum()))
    worst = max(true_class_loss(model, adv.moved(x, list(signs), size), label)
                for signs in itertools.product([-1.0, 1.0], repeat=dim))
    assert close(true_class_loss(model, there, label), worst)


@given(st.sampled_from(["logistic", "network"]), st.integers(1, 3), seeds,
       st.lists(st.tuples(small, small, st.integers(0, 1)), min_size=1, max_size=6), st.sampled_from([0.1, 1.0]))
def test_training_step_follows_the_slope_of_the_mean_loss(kind, dim, seed, data, rate):
    model = random_model(kind, 2, seed)
    points = [[a, b] for a, b, _ in data]
    labels = [label for _, _, label in data]

    def loss():
        return float(np.mean([true_class_loss(model, p, label) for p, label in zip(points, labels)]))

    assert close(adv.mean_loss(model, points, labels), loss())
    holders = [model.weights] if kind == "logistic" else [model.v, model.c] + model.w
    h = 1e-6
    expected = []
    for holder in holders:
        for i in range(len(holder)):
            kept = holder[i]
            holder[i] = kept + h
            above = loss()
            holder[i] = kept - h
            below = loss()
            holder[i] = kept
            expected.append(kept - rate * (above - below) / (2 * h))
    model.step(points, labels, rate)
    after = [value for holder in ([model.weights] if kind == "logistic" else [model.v, model.c] + model.w) for value in holder]
    assert np.allclose(after, expected, atol=1e-6)


@given(seeds, st.lists(st.tuples(small, small, st.integers(0, 1)), min_size=1, max_size=10))
def test_pick_point_ranks_the_correct_points_by_distance_from_the_boundary(seed, data):
    model = random_model("logistic", 2, seed)
    points = [[a, b] for a, b, _ in data]
    labels = [label for _, _, label in data]
    correct = [k for k in range(len(points)) if (model.score(points[k]) > 0) == (labels[k] == 1)]
    ranked = sorted(correct, key=lambda k: abs(model.score(points[k])))  # a stable sort: ties stay in order
    if len(ranked) == 0:
        assert adv.pick_point(model, points, labels, "nearest") == -1
    else:
        assert adv.pick_point(model, points, labels, "nearest") == ranked[0]
        assert adv.pick_point(model, points, labels, "surest") == ranked[-1]
        assert adv.pick_point(model, points, labels, "middle") == ranked[len(ranked) // 2]


@given(seeds, st.integers(2, 30), st.sampled_from([0.5, 0.7]))
def test_ring_data_are_labelled_by_the_circle(seed, count, radius):
    points, labels = adv.make_data(Prng(seed), {"kind": "ring", "count": count, "radius": radius}, 2)
    for (x, y), label in zip(points, labels):
        assert -1 <= x < 1 and -1 <= y < 1
        assert label == (1 if x * x + y * y < radius * radius else 0)
    blobs, classes = adv.make_data(Prng(seed), {"kind": "blobs", "count": count, "shift": 0.5, "spread": 0.0}, 3)
    assert classes == [k % 2 for k in range(count)]
    assert all(point == ([0.5] * 3 if label == 1 else [-0.5] * 3) for point, label in zip(blobs, classes))


@given(st.floats(-50, 50))
def test_hundredths_rounds_half_away_from_zero(x):
    assert adv.hundredths(x) == half_up(x * 100.0)


@given(seeds)
@settings(max_examples=80, deadline=None)
def test_attack_trace_is_consistent(seed):
    input = generated(ATTACK, seed)
    events = run_events(adv, input)
    values = variables(events)
    assert 0 <= values["training accuracy %"] <= 100
    rows = table_rows(events, "attack")
    table = table_values(events, "attack")
    sign_rows = [r for r, label in enumerate(rows) if label == "sign step"]
    assert len(sign_rows) <= len(input["sizes"])
    for r in sign_rows:
        assert close(table[(r, 0)], input["sizes"][r] / 100.0)
        assert 0 <= table[(r, 1)] <= 100
    if "smallest step that flips" not in values:
        assert all(table[(r, 2)] == "no" for r in sign_rows)
        assert "random steps tried" not in values
        return
    # Step sizes are tried in order and the first that flips the answer ends the search.
    assert [table[(r, 2)] for r in sign_rows] == ["no"] * (len(sign_rows) - 1) + ["yes"]
    assert close(values["smallest step that flips"], input["sizes"][len(sign_rows) - 1] / 100.0)
    assert table[(sign_rows[-1], 1)] <= 50  # flipped: the true class now has at most an even chance
    assert values["true class % before"] >= 50
    if input["random"] > 0:
        assert values["random steps tried"] == input["random"]
        assert 0 <= values["random steps that flipped"] <= input["random"]
    if input["dim"] == 2:
        random_rows = [r for r, label in enumerate(rows) if label.startswith("random")]
        assert len(random_rows) == input["random"]
        if input["random"] > 0:
            assert sum(1 for r in random_rows if table[(r, 2)] == "yes") == values["random steps that flipped"]
    else:
        walk = [y for _, y in series(events, "score", "sign step")]
        assert len(walk) == input["dim"] + 1
        assert (walk[0] > 0) != (walk[-1] > 0)  # the score ends on the other side of zero
        if input["model"] == "logistic":
            # One input at a time, every change moves the score the same way.
            assert all(a >= b for a, b in zip(walk, walk[1:])) or all(a <= b for a, b in zip(walk, walk[1:]))


def test_attack_presets_show_what_they_claim():
    near = variables(run_events(adv, preset(ATTACK, "near-boundary")))
    far = variables(run_events(adv, preset(ATTACK, "far-point")))
    assert near["smallest step that flips"] == 0.05 and far["smallest step that flips"] == 0.5
    assert near["true class % before"] < 60 and far["true class % before"] >= 99

    middle = variables(run_events(adv, preset(ATTACK, "random-steps")))
    assert middle["random steps tried"] == 8 and 0 < middle["random steps that flipped"] < 4

    many = variables(run_events(adv, preset(ATTACK, "twenty-inputs")))
    assert many["smallest step that flips"] == 0.3
    assert many["random steps tried"] == 200 and many["random steps that flipped"] == 0
    assert many["true class % before"] >= 99


def test_the_numbers_the_lesson_quotes_for_twenty_inputs():
    """Among all 2^20 ways to move every input 0.3 up or down, count the ones that flip the answer."""
    input = preset(ATTACK, "twenty-inputs")
    prng = Prng(input["seed"])
    points, labels = adv.make_data(prng, input["data"], input["dim"])
    model = adv.Logistic(input["dim"])
    for _ in range(input["epochs"]):
        model.step(points, labels, input["rate"])
    target = adv.pick_point(model, points, labels, input["pick"])
    weights = np.array(model.weights)
    score = model.score(points[target])
    assert labels[target] == 0 and round(score, 2) == -4.42
    assert round(float(np.abs(weights).sum()), 1) == 17.9  # so 0.25 per input would be just enough
    assert 0.2 * np.abs(weights).sum() < -score < 0.3 * np.abs(weights).sum()
    assert round(0.3 * float(np.linalg.norm(weights)), 2) == 1.42  # the spread of a random step's effect
    codes = np.arange(1 << 20, dtype=np.uint32)
    scores = np.full(1 << 20, score)
    for i in range(20):
        scores += 0.3 * weights[i] * np.where((codes >> i) & 1, 1.0, -1.0)
    assert int((scores > 0).sum()) == 409


# --- Shapley values -----------------------------------------------------------------------------------------

SHAPLEY = "machine-learning/shapley-values"
games = st.integers(1, 5).flatmap(lambda n: st.tuples(st.just(n), st.lists(st.integers(-20, 20), min_size=1 << n, max_size=1 << n)))


def shapley_by_subsets(outputs: list, count: int) -> list[Fraction]:
    """The other textbook formula: a weighted sum over the coalitions that do not hold the feature."""
    values = []
    for i in range(count):
        total = Fraction(0)
        for coalition in range(1 << count):
            if (coalition >> i) & 1 == 0:
                size = bin(coalition).count("1")
                weight = Fraction(math.factorial(size) * math.factorial(count - size - 1), math.factorial(count))
                total += weight * (Fraction(outputs[coalition | (1 << i)]) - Fraction(outputs[coalition]))
        values.append(total)
    return values


def exact_outputs(input: dict) -> list[Fraction]:
    """The model's output for every coalition, in exact arithmetic."""
    count = len(input["features"])
    outputs = []
    for coalition in range(1 << count):
        x = [Fraction(input["point"][i]) if (coalition >> i) & 1 else Fraction(input["baseline"][i]) for i in range(count)]
        total = Fraction(input["model"]["bias"])
        for term in input["model"]["terms"]:
            product = Fraction(term["weight"])
            for i in term["of"]:
                product *= x[i]
            total += product
        outputs.append(total)
    return outputs


@given(games)
def test_averaging_over_orderings_matches_the_subset_formula(game):
    count, outputs = game
    ours = sv.exact_values([float(v) for v in outputs], count)
    theirs = shapley_by_subsets(outputs, count)
    assert all(close(a, float(b)) for a, b in zip(ours, theirs))
    assert close(sum(ours), outputs[-1] - outputs[0])  # nothing left over


@given(games, seeds)
def test_every_single_ordering_adds_up_to_the_gap(game, seed):
    count, outputs = game
    order = list(range(count))
    Prng(seed).shuffle(order)
    gains = sv.contributions([float(v) for v in outputs], order)
    assert close(sum(gains), outputs[-1] - outputs[0])
    # The first feature to join is credited with what it does alone.
    assert gains[order[0]] == outputs[1 << order[0]] - outputs[0]


@given(st.integers(1, 5))
def test_next_ordering_walks_every_permutation_in_dictionary_order(count):
    order = list(range(count))
    seen = [tuple(order)]
    while sv.next_ordering(order):
        seen.append(tuple(order))
    assert seen == list(itertools.permutations(range(count)))


@given(games, games)
def test_shapley_values_of_a_sum_are_the_sums_of_the_values(first, second):
    count = min(first[0], second[0])
    a = [float(v) for v in first[1][: 1 << count]]
    b = [float(v) for v in second[1][: 1 << count]]
    both = sv.exact_values([x + y for x, y in zip(a, b)], count)
    assert all(close(v, x + y) for v, x, y in zip(both, sv.exact_values(a, count), sv.exact_values(b, count)))


@given(games)
def test_a_feature_that_changes_nothing_gets_nothing_and_twins_get_the_same(game):
    count, outputs = game
    assume(count >= 2)
    # Make the last feature a dummy: with or without it the output is the same.
    half = 1 << (count - 1)
    dummy = [float(outputs[c % half]) for c in range(1 << count)]
    assert close(sv.exact_values(dummy, count)[count - 1], 0.0)
    # Make features 0 and 1 twins: the output depends only on how many of the two are present.
    twin = [float(outputs[(c & ~3) | (1 if c & 3 in (1, 2) else c & 3)]) for c in range(1 << count)]
    values = sv.exact_values(twin, count)
    assert sv.interchangeable(twin, count, 0, 1)
    assert close(values[0], values[1])
    for a, b in itertools.combinations(range(count), 2):
        same = all(abs(outputs[c | 1 << a] - outputs[c | 1 << b]) <= sv.SAME
                   for c in range(1 << count) if not (c >> a) & 1 and not (c >> b) & 1)
        assert sv.interchangeable([float(v) for v in outputs], count, a, b) == same


@given(seeds)
@settings(max_examples=100, deadline=None)
def test_shapley_trace_matches_exact_arithmetic(seed):
    input = generated(SHAPLEY, seed)
    events = run_events(sv, input)
    count = len(input["features"])
    outputs = exact_outputs(input)
    exact = shapley_by_subsets(outputs, count)
    values = variables(events)
    gap = outputs[-1] - outputs[0]
    coalitions = table_values(events, "coalitions")
    assert all(close(coalitions[(c, 0)], float(outputs[c])) for c in range(1 << count))
    assert table_rows(events, "coalitions")[0] == "none"
    assert close(values["prediction - baseline output"], float(gap))
    assert close(values["sum of values"], float(gap))  # true of the sampled estimate too
    features = table_values(events, "features")
    exact_column = 3 if input["samples"] > 0 else 2
    assert all(close(features[(i, exact_column)], float(exact[i])) for i in range(count))
    for i in range(count):
        if input["point"][i] == input["baseline"][i]:
            assert features[(i, 2)] == 0.0  # a feature at its baseline value changes nothing, in any ordering
    if input["samples"] > 0:
        assert values["orderings"] == input["samples"]
        assert close(values["largest error"], max(abs(features[(i, 2)] - float(exact[i])) for i in range(count)))
    else:
        assert values["orderings"] == math.factorial(count)
        rows = table_rows(events, "orderings")
        assert len(set(rows)) == len(rows) == math.factorial(count)
    # The running average after the last ordering is the value reported.
    for i, name in enumerate(input["features"]):
        assert close(series(events, "running average", name)[-1][1], features[(i, 2)])


def test_shapley_presets_give_the_values_worked_by_hand():
    def reported(name: str) -> list[float]:
        table = table_values(run_events(sv, preset(SHAPLEY, name)), "features")
        return [table[(i, 2)] for i in range(len(preset(SHAPLEY, name)["features"]))]

    assert reported("additive") == [6.0, 2.0, 4.0]  # 3·(4 - 2), -0.5·(6 - 10), 4·(1 - 0)
    assert reported("interaction") == [8.0, 2.0, 6.0]
    assert reported("twins") == [3.0, 3.0, 4.0]
    events = run_events(sv, preset(SHAPLEY, "sampled"))
    table = table_values(events, "features")
    assert [table[(i, 3)] for i in range(4)] == [4.0, 4.0, 2.0, 3.0]
    assert [table[(i, 2)] for i in range(4)] != [4.0, 4.0, 2.0, 3.0]
    assert variables(events)["sum of values"] == 13.0


def test_a_model_that_reads_only_one_twin_credits_only_that_one():
    """The lesson's pitfall: the values describe the model, not the data."""
    input = preset(SHAPLEY, "twins")
    input["model"] = {"bias": 10, "terms": [{"weight": 6, "of": [0]}, {"weight": 4, "of": [2]}]}
    table = table_values(run_events(sv, input), "features")
    assert [table[(i, 2)] for i in range(3)] == [6.0, 0.0, 4.0]


# --- conformal prediction -----------------------------------------------------------------------------------

CONFORMAL = "machine-learning/conformal-prediction"


@given(st.lists(st.floats(-5, 5), min_size=1, max_size=6))
def test_softmax_matches_numpy(logits):
    expected = np.exp(logits) / np.exp(logits).sum()
    assert np.allclose(cp.softmax(logits), expected, atol=1e-12)


@given(st.lists(st.floats(0, 1), min_size=0, max_size=30))
def test_in_order_sorts(scores):
    kept = list(scores)
    assert cp.in_order(scores) == sorted(scores)
    assert scores == kept


@given(st.integers(1, 500), st.integers(1, 99))
def test_rank_needed_is_the_ceiling_the_theory_asks_for(count, target):
    rank = cp.rank_needed(count, target)
    assert rank == math.ceil(Fraction((count + 1) * target, 100))
    # The smallest rank whose share of the count + 1 places reaches the target.
    assert Fraction(rank, count + 1) >= Fraction(target, 100) > Fraction(rank - 1, count + 1)


@given(st.lists(st.floats(0, 1), min_size=1, max_size=30, unique=True), st.integers(1, 99))
def test_enough_calibration_scores_fall_at_or_below_the_threshold(scores, target):
    ordered = cp.in_order(scores)
    rank = cp.rank_needed(len(scores), target)
    threshold = cp.threshold_from(ordered, rank)
    if rank > len(scores):
        assert threshold == cp.EVERYTHING and threshold > 1.0
    else:
        assert sum(1 for s in scores if s <= threshold) == rank
        assert threshold == np.sort(scores)[rank - 1]
    # Asking for more coverage never lowers the threshold, so the sets only grow.
    if target < 99:
        assert cp.threshold_from(ordered, cp.rank_needed(len(scores), target + 1)) >= threshold


def numpy_example(prng: Prng, classes: int, strength: float) -> tuple[int, np.ndarray]:
    label = prng.next_int(classes)
    logits = np.array([(strength if k == label else 0.0) + prng.next_gaussian() for k in range(classes)])
    return label, np.exp(logits) / np.exp(logits).sum()


@given(seeds)
@settings(max_examples=80, deadline=None)
def test_conformal_trace_matches_numpy(seed):
    input = generated(CONFORMAL, seed)
    events = run_events(cp, input)
    values = variables(events)
    classes = len(input["classes"])
    count = input["calibration"]
    prng = Prng(input["seed"])
    covered_overall = 0
    for attempt in range(input["runs"]):
        scores = []
        for _ in range(count):
            label, probabilities = numpy_example(prng, classes, input["strength"])
            scores.append(1.0 - probabilities[label])
        rank = math.ceil(Fraction((count + 1) * input["target"], 100))
        threshold = float(np.sort(scores)[rank - 1]) if rank <= count else math.inf
        covered = 0
        size_total = 0
        for _ in range(input["test"]):
            label, probabilities = numpy_example(prng, classes, input["test_strength"])
            members = (1.0 - probabilities) <= threshold
            size_total += int(members.sum())
            covered += int(members[label])
        covered_overall += covered
        if attempt == 0:
            assert values["rank needed"] == rank
            assert close(values["coverage %"], 100.0 * covered / input["test"])
            assert close(values["average set size"], size_total / input["test"])
            if rank <= count:
                assert close(values["threshold"], threshold)
            else:
                # Too few calibration points for this target: every class goes into every set.
                assert "threshold" not in values
                assert values["coverage %"] == 100.0 and values["average set size"] == classes
    total = input["test"] * input["runs"]
    assert f"{covered_overall} of the {total} test sets hold the true class" in notes(events)[-1]
    # The closing note says the target was met exactly when it was.
    assert ("was asked for" in notes(events)[-1]) == (100 * covered_overall >= input["target"] * total)
    if input["runs"] > 1:
        assert close(values["coverage over all runs %"], 100.0 * covered_overall / (input["test"] * input["runs"]))
        assert len(table_rows(events, "runs")) == input["runs"]
    assert len(table_rows(events, "test points")) == min(input["shown"], input["test"])
    table = table_values(events, "test points")
    for row in range(min(input["shown"], input["test"])):
        assert 99 <= sum(table[(row, k)] for k in range(classes)) <= 101  # probabilities, in whole percent
        assert 0 <= table[(row, classes)] <= classes


def test_coverage_averages_to_the_rank_over_the_count_plus_one():
    """The theorem: over fresh calibration sets and test points, the true class is in the set with probability
    rank / (n + 1), which is at least the target and at most 1 / (n + 1) above it."""
    for count, target, strength in ((9, 90, 3.0), (19, 90, 1.0), (19, 80, 3.0), (4, 50, 0.0)):
        prng = Prng(count * 1000 + target)
        rank = cp.rank_needed(count, target)
        trials = 4000
        covered = 0
        for _ in range(trials):
            scores = []
            for _ in range(count):
                example = cp.Example(prng, 4, strength)
                scores.append(example.score(example.label))
            threshold = cp.threshold_from(cp.in_order(scores), rank)
            example = cp.Example(prng, 4, strength)
            if example.score(example.label) <= threshold:
                covered += 1
        expected = rank / (count + 1)
        assert expected >= target / 100
        assert abs(covered / trials - expected) < 0.025, (count, target, covered / trials)


def test_one_calibration_set_of_39_leaves_coverage_uncertain_as_the_lesson_says():
    coverages = [variables(run_events(cp, dict(preset(CONFORMAL, "good-classifier"), seed=seed)))["coverage %"]
                 for seed in range(1, 9)]
    assert min(coverages) == 82.0 and max(coverages) == 96.0
    assert abs(sum(coverages) / len(coverages) - 90) < 2
    # For a fixed calibration set the coverage follows a Beta(rank, n + 1 - rank) distribution.
    n, rank = 39, cp.rank_needed(39, 90)
    spread = math.sqrt(rank * (n + 1 - rank) / ((n + 1) ** 2 * (n + 2)))
    assert rank == 36 and 0.045 < spread < 0.05
    assert all(cp.rank_needed(n, 90) > n for n in range(1, 9)) and cp.rank_needed(9, 90) == 9


def test_conformal_presets_show_what_they_claim():
    good = variables(run_events(cp, preset(CONFORMAL, "good-classifier")))
    poor = variables(run_events(cp, preset(CONFORMAL, "poor-classifier")))
    assert good["coverage %"] >= 90 and poor["coverage %"] >= 90
    assert good["average set size"] < 1.2 and poor["average set size"] > 2.5
    assert poor["threshold"] > good["threshold"]

    events = run_events(cp, preset(CONFORMAL, "tiny-calibration"))
    runs = table_values(events, "runs")
    coverages = [runs[(r, 1)] for r in range(6)]
    assert min(coverages) < 90 < max(coverages) and max(coverages) - min(coverages) > 15
    assert variables(events)["coverage over all runs %"] >= 90

    events = run_events(cp, preset(CONFORMAL, "shifted"))
    assert variables(events)["coverage %"] < 60
    assert variables(events)["threshold"] == good["threshold"]  # calibrated exactly as the good classifier was
    assert "no longer applies" in notes(events)[-1]
