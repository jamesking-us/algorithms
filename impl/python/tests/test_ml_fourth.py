"""Gradient boosting, AdaBoost, Gaussian mixtures, hierarchical clustering, mean shift, k-medoids, softmax and
ridge/lasso regression, each checked against an independent computation."""

import io
import json
import math
from itertools import combinations
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.machine_learning import adaboost as ada
from topics.machine_learning import gaussian_mixture_em as gmm
from topics.machine_learning import gradient_boosting as gb
from topics.machine_learning import hierarchical_clustering as hc
from topics.machine_learning import k_medoids as pam
from topics.machine_learning import mean_shift as ms
from topics.machine_learning import ridge_regression as rr
from topics.machine_learning import softmax_regression as smr

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
SQUARE = {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10}
MODULES = {
    "machine-learning/gradient-boosting": gb,
    "machine-learning/adaboost": ada,
    "machine-learning/gaussian-mixture-em": gmm,
    "machine-learning/hierarchical-clustering": hc,
    "machine-learning/mean-shift": ms,
    "machine-learning/k-medoids": pam,
    "machine-learning/softmax-regression": smr,
    "machine-learning/ridge-regression": rr,
}

# Coordinates on a lattice of halves inside the plane: repeated values and ties are common.
halves = st.integers(2, 18).map(lambda v: v / 2)
tenths = st.integers(10, 90).map(lambda v: v / 10)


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


def plotted(events: list[dict], series: str) -> list[float]:
    return [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == series]


def final_groups(events: list[dict]) -> dict[int, int]:
    groups = {}
    for e in events:
        if e["op"] == "plane.group":
            groups[e["point"]] = e["group"]
    return groups


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]
        assert 3 <= len(listed) <= 4
        for entry in listed:
            assert 30 <= len(run_events(module, preset(topic, entry["id"]))) <= 500, (topic, entry["id"])


# -- gradient boosting -------------------------------------------------------------------


def best_split_error(xs, targets) -> float:
    """The smallest squared error of any split of the points by x into two non-empty sides, each fitted by its mean."""
    best = math.inf
    for threshold in sorted(set(xs))[1:]:
        left = [r for x, r in zip(xs, targets) if x < threshold]
        right = [r for x, r in zip(xs, targets) if x >= threshold]
        error = sum((r - np.mean(left)) ** 2 for r in left) + sum((r - np.mean(right)) ** 2 for r in right)
        best = min(best, error)
    return best


@settings(max_examples=200, deadline=None)
@given(points=st.lists(st.tuples(halves, tenths), min_size=1, max_size=12))
def test_stump_has_the_least_squared_error_of_any_split(points):
    xs = [x for x, _ in points]
    targets = [y for _, y in points]
    stump = gb.fit_stump(xs, targets)
    if len(set(xs)) == 1:
        assert stump is None
        return
    error = sum((r - stump.predict(x)) ** 2 for x, r in zip(xs, targets))
    assert error <= best_split_error(xs, targets) + 1e-9


@settings(max_examples=100, deadline=None)
@given(
    points=st.lists(st.tuples(halves, tenths), min_size=2, max_size=12),
    rate=st.sampled_from([0.1, 0.5, 1.0]),
    rounds=st.integers(0, 8),
)
def test_boosting_never_raises_the_training_error_and_the_drawn_model_is_the_sum(points, rate, rounds):
    input = {"plane": SQUARE, "residual_plane": {"x_min": 0, "x_max": 10, "y_min": -10, "y_max": 10},
             "points": [list(p) for p in points], "learning_rate": rate, "rounds": rounds}
    events = run_events(gb, input)
    errors = plotted(events, "error")
    assert all(b <= a + 1e-9 for a, b in zip(errors, errors[1:]))
    assert abs(errors[0] - float(np.var([y for _, y in points]))) < 1e-9

    t = Tracer.none()
    data = t.plane("data", SQUARE)
    residuals = t.plane("residuals", SQUARE)
    chart = t.plot("error", ["error"])
    xs = [x for x, _ in points]
    ys = [y for _, y in points]
    base, stumps = gb.gradient_boosting(data, residuals, chart, t, xs, ys, rate, rounds)
    # The staircase drawn last passes through the model's value at every data point.
    line = [e for e in events if e["op"] == "plane.path" and e["name"] == "model"][-1]["points"]
    for x in xs:
        model = base + sum(rate * s.predict(x) for s in stumps)
        step = [y for (x0, y), (x1, _) in zip(line, line[1:]) if x0 <= x < x1 and x0 < x1]
        assert abs(step[-1] - model) < 1e-9


def test_gradient_boosting_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/gradient-boosting"
    wave = plotted(run_preset(topic, "wave"), "error")
    full = plotted(run_preset(topic, "full-steps"), "error")
    small = plotted(run_preset(topic, "small-steps"), "error")
    assert full[-1] < wave[-1] < small[-1]
    assert len(small) == 11


# -- AdaBoost ----------------------------------------------------------------------------


def all_stumps(xs, ys):
    for axis, values in ((0, xs), (1, ys)):
        distinct = sorted(set(values))
        for low, high in zip(distinct, distinct[1:]):
            for sign in (1, -1):
                yield ada.Stump(axis, (low + high) / 2, sign)


@settings(max_examples=150, deadline=None)
@given(
    labelled=st.lists(st.tuples(halves, halves, st.sampled_from([-1, 1])), min_size=1, max_size=12),
    raw=st.lists(st.integers(1, 20), min_size=12, max_size=12),
)
def test_adaboost_picks_the_stump_with_least_weighted_error(labelled, raw):
    xs = [x for x, _, _ in labelled]
    ys = [y for _, y, _ in labelled]
    labels = [label for _, _, label in labelled]
    weights = [w / sum(raw[: len(labelled)]) for w in raw[: len(labelled)]]
    stump, error = ada.best_stump(xs, ys, labels, weights)
    candidates = list(all_stumps(xs, ys))
    if not candidates:
        assert stump is None
        return
    errors = [sum(w for x, y, label, w in zip(xs, ys, labels, weights) if s.predict(x, y) != label) for s in candidates]
    assert abs(error - min(errors)) < 1e-12


@settings(max_examples=150, deadline=None)
@given(
    labelled=st.lists(st.tuples(halves, halves, st.integers(0, 1)), min_size=2, max_size=12),
    rounds=st.integers(1, 8),
)
def test_adaboost_training_error_is_within_the_exponential_bound(labelled, rounds):
    events = run_events(ada, {"plane": SQUARE, "points": [list(p) for p in labelled], "rounds": rounds})
    errors = values_of(events, "weighted error")
    alphas = values_of(events, "alpha")
    # Every point's weight is a share of one, and the weights after the last round add up to one.
    final = {}
    for e in events:
        if e["op"] == "grid.set":
            final[e["c"]] = e["value"]
    assert abs(sum(final.values()) - 1.0) < 1e-9
    bound = 1.0
    for error in errors[: len(alphas)]:
        bound *= 2.0 * math.sqrt(max(error, 1e-10) * (1.0 - error))
    mistakes = values_of(events, "vote's mistakes")[-1]
    assert mistakes / len(labelled) <= bound + 1e-9


@settings(max_examples=100, deadline=None)
@given(labelled=st.lists(st.tuples(halves, halves, st.sampled_from([-1, 1])), min_size=2, max_size=12))
def test_after_reweighting_the_last_stump_is_no_better_than_a_coin(labelled):
    xs = [x for x, _, _ in labelled]
    ys = [y for _, y, _ in labelled]
    labels = [label for _, _, label in labelled]
    weights = [1.0 / len(labelled)] * len(labelled)
    stump, error = ada.best_stump(xs, ys, labels, weights)
    assume(stump is not None and 0.0 < error < 0.5)
    alpha = 0.5 * math.log((1 - error) / error)
    new = [w * math.exp(-alpha * label * stump.predict(x, y)) for x, y, label, w in zip(xs, ys, labels, weights)]
    new = [w / sum(new) for w in new]
    assert abs(sum(w for x, y, label, w in zip(xs, ys, labels, new) if stump.predict(x, y) != label) - 0.5) < 1e-9


def test_adaboost_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/adaboost"
    assert values_of(run_preset(topic, "diagonal"), "vote's mistakes")[-1] == 0
    assert values_of(run_preset(topic, "centre-box"), "vote's mistakes")[-1] == 0
    assert values_of(run_preset(topic, "mislabelled"), "vote's mistakes")[-1] == 1


# -- Gaussian mixtures -------------------------------------------------------------------


def normal(x, mean, variance):
    return math.exp(-((x - mean) ** 2) / (2 * variance)) / math.sqrt(2 * math.pi * variance)


@settings(max_examples=100, deadline=None)
@given(
    xs=st.lists(tenths, min_size=1, max_size=12),
    means=st.lists(tenths, min_size=1, max_size=3),
    variance=st.sampled_from([0.5, 1.0, 4.0]),
    iterations=st.integers(1, 12),
)
def test_em_never_lowers_the_likelihood_and_its_steps_match_the_formulas(xs, means, variance, iterations):
    input = {"plane": {"x_min": 0, "x_max": 10, "y_min": -0.05, "y_max": 0.5}, "points": xs, "means": means,
             "variance": variance, "min_variance": 0.05, "iterations": iterations, "tolerance": 0.0, "detailed": 1}
    likelihoods = plotted(run_events(gmm, input), "log-likelihood")
    assert all(b >= a - 1e-9 for a, b in zip(likelihoods, likelihoods[1:]))

    # One E step and one M step by hand, from the same start.
    count = len(means)
    mixture = gmm.Mixture(list(map(float, means)), [variance] * count, [1.0 / count] * count)
    t = Tracer.none()
    table = t.table("r", [str(k) for k in range(count)], [str(i) for i in range(len(xs))])
    resp, log_likelihood = gmm.expectation(xs, mixture, table)
    density = [[mixture.weights[k] * normal(x, mixture.means[k], mixture.variances[k]) for k in range(count)] for x in xs]
    expected = sum(math.log(sum(row)) for row in density)
    assert abs(log_likelihood - expected) < 1e-9 * max(1.0, abs(expected))
    for i, row in enumerate(density):
        for k in range(count):
            assert abs(resp[k][i] - row[k] / sum(row)) < 1e-9
    gmm.maximisation(xs, resp, mixture, 0.05)
    r = np.array(resp)
    for k in range(count):
        amount = r[k].sum()
        if amount < 1e-12:
            continue
        mean = float((r[k] * xs).sum() / amount)
        assert abs(mixture.means[k] - mean) < 1e-9
        assert abs(mixture.variances[k] - max(float((r[k] * (np.array(xs) - mean) ** 2).sum() / amount), 0.05)) < 1e-9
        assert abs(mixture.weights[k] - amount / len(xs)) < 1e-12


def test_gaussian_mixture_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/gaussian-mixture-em"
    lone = run_preset(topic, "lone-point")
    variances = [e["value"] for e in lone if e["op"] == "grid.set" and e["id"] == "parameters" and e["r"] == 1]
    assert variances[-1] == 0.05  # the component on the lone point is held at the floor
    three = run_preset(topic, "three-groups")
    groups = final_groups(three)
    assert len({groups[p] for p in range(12)}) == 3


# -- hierarchical clustering -------------------------------------------------------------


def naive_merges(points, linkage, clusters):
    """Recompute every cluster distance from its members at each step; a cluster is named by its first point."""
    groups = [[i] for i in range(len(points))]

    def gap(a, b):
        distances = [(points[p][0] - points[q][0]) ** 2 + (points[p][1] - points[q][1]) ** 2 for p in a for q in b]
        return min(distances) if linkage == "single" else max(distances)

    heights = []
    while len(groups) > clusters:
        best = min(combinations(range(len(groups)), 2), key=lambda pair: gap(groups[pair[0]], groups[pair[1]]))
        a, b = best
        heights.append(gap(groups[a], groups[b]))
        groups[a] = groups[a] + groups[b]
        del groups[b]
    return heights, sorted(sorted(g) for g in groups)


@settings(max_examples=150, deadline=None)
@given(
    points=st.lists(st.tuples(halves, halves), min_size=1, max_size=10),
    linkage=st.sampled_from(["single", "complete"]),
    data=st.data(),
)
def test_agglomeration_matches_recomputing_every_distance(points, linkage, data):
    clusters = data.draw(st.integers(1, len(points)))
    events = run_events(hc, {"plane": SQUARE, "points": [list(p) for p in points], "linkage": linkage,
                             "clusters": clusters})
    heights, groups = naive_merges(points, linkage, clusters)
    assert values_of(events, "merge distance") == heights
    labels = final_groups(events)
    found = {}
    for point, group in labels.items():
        found.setdefault(group, []).append(point)
    assert sorted(sorted(g) for g in found.values()) == groups


def test_single_linkage_heights_are_the_minimum_spanning_tree():
    points = [(1, 3.5), (3, 3.5), (5, 3.5), (2, 6), (8, 8), (9, 1)]
    events = run_events(hc, {"plane": SQUARE, "points": [list(p) for p in points], "linkage": "single", "clusters": 1})
    # Prim's algorithm on the complete graph of squared distances.
    inside = {0}
    weights = []
    while len(inside) < len(points):
        weight, q = min(((points[p][0] - points[q][0]) ** 2 + (points[p][1] - points[q][1]) ** 2, q)
                        for p in inside for q in range(len(points)) if q not in inside)
        weights.append(weight)
        inside.add(q)
    assert values_of(events, "merge distance") == sorted(weights)


def test_hierarchical_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/hierarchical-clustering"
    rows = final_groups(run_preset(topic, "two-rows-single"))
    blocks = final_groups(run_preset(topic, "two-rows-complete"))
    assert [rows[p] for p in range(10)] == [0] * 5 + [1] * 5
    assert [blocks[p] for p in range(10)] == [0, 0, 1, 1, 1, 0, 0, 1, 1, 1]


# -- mean shift --------------------------------------------------------------------------


def climb(points, reach, x, y, steps):
    for _ in range(steps):
        inside = [(px, py) for px, py in points if (px - x) ** 2 + (py - y) ** 2 <= reach * reach]
        nx = sum(p[0] for p in inside) / len(inside)
        ny = sum(p[1] for p in inside) / len(inside)
        if (nx, ny) == (x, y):
            break
        x, y = nx, ny
    return x, y


def epanechnikov(points, reach, x, y):
    return sum(max(0.0, 1 - ((x - px) ** 2 + (y - py) ** 2) / reach**2) for px, py in points)


@settings(max_examples=150, deadline=None)
@given(
    points=st.lists(st.tuples(halves, halves), min_size=1, max_size=10),
    reach=st.sampled_from([0.5, 1.5, 2.5, 4.0, 12.0]),
)
def test_mean_shift_climbs_the_density_to_fixed_points(points, reach):
    events = run_events(ms, {"plane": SQUARE, "points": [list(p) for p in points], "bandwidth": reach,
                             "max_steps": 200, "relief": False})
    groups = final_groups(events)
    # The peaks, where they ended up.
    where = {}
    for e in events:
        if e["op"] in ("plane.add", "plane.move"):
            where[e["point"]] = (e["x"], e["y"])
    peaks = {}
    for point, group in groups.items():
        if point >= len(points):
            peaks[group] = where[point]
    assert sorted(peaks) == list(range(len(peaks)))
    for k, (x, y) in peaks.items():
        assert climb(points, reach, x, y, 1) == (x, y)  # a fixed point of the window mean
        for j in range(k):
            assert (peaks[j][0] - x) ** 2 + (peaks[j][1] - y) ** 2 >= reach * reach / 4
    for i, (x, y) in enumerate(points):
        end = climb(points, reach, x, y, 200)
        peak = peaks[groups[i]]
        assert (end[0] - peak[0]) ** 2 + (end[1] - peak[1]) ** 2 < reach * reach / 4
        # Each step of a flat window raises the Epanechnikov density, so the end is at least as high as the start.
        assert epanechnikov(points, reach, *end) >= epanechnikov(points, reach, x, y) - 1e-9


def test_mean_shift_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/mean-shift"
    assert values_of(run_preset(topic, "three-hills"), "peaks")[-1] == 3
    assert values_of(run_preset(topic, "wide-window"), "peaks")[-1] == 1
    assert values_of(run_preset(topic, "narrow-window"), "peaks")[-1] > 3


# -- k-medoids ---------------------------------------------------------------------------


def manhattan_cost(points, medoids):
    return sum(min(abs(p[0] - points[m][0]) + abs(p[1] - points[m][1]) for m in medoids) for p in points)


@settings(max_examples=100, deadline=None)
@given(
    points=st.lists(st.tuples(halves, halves), min_size=1, max_size=9),
    seed=st.integers(0, 1000),
    data=st.data(),
)
def test_pam_ends_where_no_single_swap_helps(points, seed, data):
    k = data.draw(st.integers(1, len(points)))
    t = Tracer.none()
    plane = t.plane("data", SQUARE)
    ids = [plane.add(x, y) for x, y in points]
    chart = t.plot("cost", ["cost"])
    order = list(range(len(ids)))
    Prng(seed).shuffle(order)
    medoids = [ids[order[c]] for c in range(k)]
    markers = [plane.add(points[m][0], points[m][1]) for m in medoids]
    medoids = pam.k_medoids(plane, chart, t, ids, medoids, markers, 100)
    cost = manhattan_cost(points, medoids)
    assert len(set(medoids)) == k
    for c in range(k):
        for o in range(len(points)):
            if o not in medoids:
                trial = list(medoids)
                trial[c] = o
                assert manhattan_cost(points, trial) >= cost - 1e-9
    # And the exhaustive optimum is never worse.
    assert min(manhattan_cost(points, list(m)) for m in combinations(range(len(points)), k)) <= cost + 1e-9


@settings(max_examples=60, deadline=None)
@given(points=st.lists(st.tuples(halves, halves), min_size=2, max_size=9), seed=st.integers(0, 1000))
def test_pam_cost_falls_with_every_swap(points, seed):
    events = run_events(pam, {"plane": SQUARE, "points": [list(p) for p in points], "k": 2, "seed": seed,
                              "max_swaps": 20})
    costs = plotted(events, "cost")
    assert all(b < a for a, b in zip(costs, costs[1:]))


# -- softmax regression ------------------------------------------------------------------


coordinates = st.integers(-8, 8).map(lambda v: v / 2)


@settings(max_examples=100, deadline=None)
@given(
    labelled=st.lists(st.tuples(coordinates, coordinates, st.integers(0, 2)), min_size=1, max_size=10),
    weights=st.lists(st.lists(st.integers(-20, 20).map(lambda v: v / 10), min_size=3, max_size=3), min_size=3,
                     max_size=3),
)
def test_softmax_loss_and_its_slope_match_numerical_ones(labelled, weights):
    xs = [x for x, _, _ in labelled]
    ys = [y for _, y, _ in labelled]
    labels = [label for _, _, label in labelled]
    z = np.array([[w[0] * x + w[1] * y + w[2] for w in weights] for x, y in zip(xs, ys)])
    p = np.exp(z - z.max(axis=1, keepdims=True))
    p /= p.sum(axis=1, keepdims=True)
    loss = -np.mean(np.log(p[np.arange(len(xs)), labels]))
    assert abs(smr.cross_entropy(weights, xs, ys, labels) - loss) < 1e-9
    for i in range(len(xs)):
        assert np.allclose(smr.probabilities(weights, xs[i], ys[i]), p[i], atol=1e-12)


@settings(max_examples=100, deadline=None)
@given(labelled=st.lists(st.tuples(coordinates, coordinates, st.integers(0, 2)), min_size=1, max_size=10))
def test_one_softmax_epoch_steps_down_the_numerical_slope(labelled):
    xs = [x for x, _, _ in labelled]
    ys = [y for _, y, _ in labelled]
    labels = [label for _, _, label in labelled]
    t = Tracer.none()
    plane = t.plane("data", {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5})
    table = t.table("w", ["1", "2", "3"], ["w_x", "w_y", "b"])
    chart = t.plot("loss", ["loss"])
    after = smr.softmax_regression(plane, table, chart, t, xs, ys, labels, 3, 0.1, 1, 1)
    # Training starts from zero weights, so one epoch moves each weight by -rate times the slope there.
    h = 1e-6
    for k in range(3):
        for m in range(3):
            plus = [[0.0] * 3 for _ in range(3)]
            minus = [[0.0] * 3 for _ in range(3)]
            plus[k][m] = h
            minus[k][m] = -h
            slope = (smr.cross_entropy(plus, xs, ys, labels) - smr.cross_entropy(minus, xs, ys, labels)) / (2 * h)
            assert abs(after[k][m] - (-0.1 * slope)) < 1e-6


@settings(max_examples=100, deadline=None)
@given(
    weights=st.lists(st.lists(st.integers(-20, 20).map(lambda v: v / 10), min_size=3, max_size=3), min_size=2,
                     max_size=3),
)
def test_softmax_regions_hold_exactly_the_places_their_class_wins(weights):
    t = Tracer.none()
    plane = t.plane("data", {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5})
    for k in range(len(weights)):
        polygon = smr.region(plane, weights, k)
        for x, y in polygon:
            z = smr.scores(weights, x, y)
            assert z[k] >= max(z) - 1e-9
        if polygon:
            cx = sum(x for x, _ in polygon) / len(polygon)
            cy = sum(y for _, y in polygon) / len(polygon)
            z = smr.scores(weights, cx, cy)
            assert z[k] >= max(z) - 1e-9
    # Every lattice position lies in the region of the class it is predicted to be.
    for x in range(-5, 6):
        for y in range(-5, 6):
            k = smr.predict(weights, x, y)
            z = sorted(smr.scores(weights, x, y))
            if z[-1] - z[-2] < 1e-9:
                continue  # a tie: the point is on a boundary, where a region may be only a line
            polygon = smr.region(plane, weights, k)
            assert polygon, (x, y)
            sides = [(bx - ax) * (y - ay) - (by - ay) * (x - ax)
                     for (ax, ay), (bx, by) in zip(polygon, polygon[1:] + polygon[:1])]
            assert all(s >= -1e-9 for s in sides) or all(s <= 1e-9 for s in sides)


@settings(max_examples=60, deadline=None)
@given(labelled=st.lists(st.tuples(coordinates, coordinates, st.integers(0, 2)), min_size=1, max_size=10))
def test_softmax_loss_falls_with_a_small_rate(labelled):
    input = {"plane": {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5}, "points": [list(p) for p in labelled],
             "learning_rate": 0.05, "epochs": 15, "every": 5}
    losses = plotted(run_events(smr, input), "loss")
    assert all(b <= a + 1e-12 for a, b in zip(losses, losses[1:]))


# -- ridge and lasso ---------------------------------------------------------------------


@settings(max_examples=150, deadline=None)
@given(
    points=st.lists(st.tuples(st.integers(-10, 10).map(lambda v: v / 10), st.integers(-15, 15).map(lambda v: v / 10)),
                    min_size=1, max_size=10),
    degree=st.integers(0, 5),
    exponent=st.integers(-3, 2),
)
def test_ridge_solves_the_penalised_normal_equations(points, degree, exponent):
    xs = [x for x, _ in points]
    ys = [y for _, y in points]
    rows = [rr.features(x, degree) for x in xs]
    penalty = 10.0**exponent
    w = rr.fit_ridge(rows, ys, penalty)
    x = np.array(rows)
    shrink = np.eye(degree + 1) * penalty
    shrink[0, 0] = 0.0
    expected = np.linalg.lstsq(x.T @ x + shrink, x.T @ np.array(ys), rcond=None)[0]
    scale = max(1.0, float(np.abs(expected).max()))
    assert np.allclose(w, expected, atol=1e-6 * scale)
    assert abs(rr.power_of_ten(exponent) - penalty) < 1e-12 * penalty


@settings(max_examples=150, deadline=None)
@given(
    points=st.lists(st.tuples(st.integers(-10, 10).map(lambda v: v / 10), st.integers(-15, 15).map(lambda v: v / 10)),
                    min_size=1, max_size=10),
    degree=st.integers(0, 2),
    exponent=st.integers(-2, 1),
)
def test_lasso_meets_its_optimality_conditions(points, degree, exponent):
    xs = [x for x, _ in points]
    ys = [y for _, y in points]
    rows = [rr.features(x, degree) for x in xs]
    penalty = rr.power_of_ten(exponent)
    w = rr.fit_lasso(rows, ys, penalty, 200000)
    x = np.array(rows)
    residual = np.array(ys) - x @ np.array(w)
    for j in range(degree + 1):
        column = x[:, j]
        if not column.any():
            continue
        correlation = float(column @ residual)
        if j == 0:
            assert abs(correlation) < 1e-6
        elif w[j] != 0.0:
            assert abs(correlation - penalty * math.copysign(1.0, w[j])) < 1e-6
        else:
            assert abs(correlation) <= penalty + 1e-6


def test_ridge_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/ridge-regression"
    lasso = run_preset(topic, "lasso")
    zeros = [sum(1 for e in lasso if e["op"] == "grid.set" and e["r"] == r and e["value"] == 0.0) for r in range(6)]
    assert zeros == sorted(zeros) and zeros[-1] == 7  # more coefficients are exactly zero as the penalty grows
    ridge = run_preset(topic, "ridge")
    assert not any(e["op"] == "grid.set" and e["c"] > 0 and e["value"] == 0.0 for e in ridge)
    errors = values_of(ridge, "training error")
    assert errors == sorted(errors)
