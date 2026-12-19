"""Magnitude pruning, model merging, integrated gradients, ROC curves, cross-validation, active learning,
Hamiltonian Monte Carlo and regret matching, each checked against an independent computation."""

import io
import itertools
import json
import math
from pathlib import Path

import numpy as np
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.game_search import regret_matching as rm
from topics.machine_learning import active_learning as al
from topics.machine_learning import cross_validation as cv
from topics.machine_learning import hamiltonian_monte_carlo as hmc
from topics.machine_learning import integrated_gradients as ig
from topics.machine_learning import magnitude_pruning as mp
from topics.machine_learning import model_merging as mm
from topics.machine_learning import roc_curves as roc

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "machine-learning/magnitude-pruning": mp,
    "machine-learning/model-merging": mm,
    "machine-learning/integrated-gradients": ig,
    "machine-learning/roc-curves": roc,
    "machine-learning/cross-validation": cv,
    "machine-learning/active-learning": al,
    "machine-learning/hamiltonian-monte-carlo": hmc,
    "game-search/regret-matching": rm,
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
    """What each cell of a table holds at the end of the run."""
    return {(e["r"], e["c"]): e["value"] for e in events if e["op"] == "grid.set" and e["id"] == id}


def series(events: list[dict], id: str, name: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plot.add" and e["id"] == id and e["series"] == name]


def close(a: float, b: float, tolerance: float = 1e-9) -> bool:
    return abs(a - b) <= tolerance * max(1.0, abs(a), abs(b))


def sigmoid(z):
    return 1.0 / (1.0 + np.exp(-z))


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = presets(topic)
        assert 3 <= len(listed) <= 4, topic
        for name in listed:
            assert 30 <= len(run_events(module, preset(topic, name))) <= 500, (topic, name)


def test_generators_produce_runnable_inputs():
    for topic, module in MODULES.items():
        for seed in range(30):
            events = run_events(module, generated(topic, seed))
            assert 0 < len(events) <= 2000, (topic, seed)


def test_no_library_square_root_or_power():
    for module in MODULES.values():
        source = Path(module.__file__).read_text(encoding="utf-8")
        assert "import math" not in source and "**" not in source and "pow(" not in source, module.__name__


@given(st.floats(0, 1e6))
def test_square_roots_match_the_library(x):
    for module in (mm, cv, hmc):
        assert close(module.square_root(x), math.sqrt(x), 1e-12)


@given(st.integers(0, 10**6))
def test_number_formatting_matches_the_library(n):
    assert mm.two_places(n / 100) == f"{n // 100}.{n % 100:02d}"
    assert ig.three_places(n / 1000) == f"{n // 1000}.{n % 1000:03d}"
    assert hmc.one_place(n / 10) == f"{n // 10}.{n % 10}"


# --- magnitude pruning --------------------------------------------------------------------------------------

PRUNING = "machine-learning/magnitude-pruning"


def pruning_loss(flat: np.ndarray, hidden: int, hidden_biases: np.ndarray, output_bias: float,
                 points: np.ndarray) -> float:
    """Mean cross-entropy of the network whose weight k is flat[k], in the topic's numbering."""
    w = flat.reshape(hidden, 3)
    z = np.tanh(points[:, :2] @ w[:, :2].T + hidden_biases) @ w[:, 2] + output_bias
    p = sigmoid(z)
    t = points[:, 2]
    return float(np.mean(-(t * np.log(p) + (1 - t) * np.log(1 - p))))


def flat_weights(network: mp.Network) -> np.ndarray:
    return np.array([network.weight(k) for k in range(network.size())])


@settings(max_examples=40, deadline=None)
@given(seeds, st.integers(1, 5), st.integers(1, 12), st.sampled_from(["band", "circle", "corner"]))
def test_one_epoch_of_training_follows_the_numerical_gradient(seed, hidden, count, rule):
    prng = Prng(seed)
    points = mp.make_points(prng, count, rule)
    network = mp.random_network(hidden, prng)
    alive = [prng.next_int(3) > 0 for _ in range(network.size())]
    network = mp.masked(network, alive)
    before = flat_weights(network)
    biases = np.array(network.hidden_biases)
    data = np.array(points)
    mp.train(network, alive, points, 1, 0.5)
    after = flat_weights(network)
    for k in range(network.size()):
        if not alive[k]:
            assert after[k] == 0.0
            continue
        h = 1e-6
        up = before.copy()
        up[k] += h
        down = before.copy()
        down[k] -= h
        slope = (pruning_loss(up, hidden, biases, 0.0, data) - pruning_loss(down, hidden, biases, 0.0, data)) / (2 * h)
        assert abs(after[k] - (before[k] - 0.5 * slope)) < 1e-6


@given(st.lists(st.sampled_from([-0.5, -0.25, 0.0, 0.25, 0.5, 0.75, 1.0]), min_size=3, max_size=15)
       .filter(lambda ws: len(ws) % 3 == 0), st.data())
def test_pruning_keeps_the_largest_weights(weights, data):
    hidden = len(weights) // 3
    network = mp.Network([[weights[3 * j], weights[3 * j + 1]] for j in range(hidden)], [0.0] * hidden,
                         [weights[3 * j + 2] for j in range(hidden)], 0.0)
    alive = data.draw(st.lists(st.booleans(), min_size=len(weights), max_size=len(weights)))
    survivors = [k for k in range(len(weights)) if alive[k]]
    keep = data.draw(st.integers(0, len(survivors)))
    before = list(alive)
    removed = mp.prune(network, alive, keep)
    kept = [k for k in range(len(weights)) if alive[k]]
    gone = [k for k in survivors if not alive[k]]
    assert len(kept) == keep and removed == len(survivors) - keep
    assert all(before[k] for k in kept)
    for k in gone:
        assert network.weight(k) == 0.0
        for j in kept:
            # Every removed weight is smaller than every kept one, or as small and numbered lower.
            assert (abs(weights[k]), k) < (abs(weights[j]), j)


@given(seeds, st.integers(1, 4), st.integers(1, 30))
def test_pruning_accuracy_matches_numpy(seed, hidden, count):
    prng = Prng(seed)
    points = mp.make_points(prng, count, "circle")
    network = mp.random_network(hidden, prng)
    data = np.array(points)
    w = flat_weights(network).reshape(hidden, 3)
    p = sigmoid(np.tanh(data[:, :2] @ w[:, :2].T) @ w[:, 2])
    right = int(np.sum((p >= 0.5) == (data[:, 2] == 1.0)))
    assert mp.accuracy(network, points) == 100 * right // count


def test_the_numbers_the_pruning_lesson_quotes():
    ticket = table_values(run_events(mp, preset(PRUNING, "ticket")), "rounds")
    assert ticket[(3, 0)] == 4 and ticket[(3, 1)] == 76 and ticket[(3, 2)] == 98
    assert ticket[(3, 3)] == 98 and ticket[(3, 4)] == 43
    corner = table_values(run_events(mp, preset(PRUNING, "mask-is-enough")), "rounds")
    assert [corner[(r, 3)] for r in (1, 2, 3)] == [corner[(r, 4)] for r in (1, 2, 3)] == [97, 95, 98]
    circle = table_values(run_events(mp, preset(PRUNING, "too-sparse")), "rounds")
    assert circle[(2, 3)] == 92 and circle[(2, 4)] == 67
    assert all(circle[(3, c)] == 67 for c in (1, 2, 3, 4))


# --- model merging ------------------------------------------------------------------------------------------

MERGING = "machine-learning/model-merging"
RULES = ["band", "stripe", "circle", "cross", "corner"]


def merging_loss(weights: np.ndarray, hidden: int, points: np.ndarray, rules: list[str], heads: list[int]) -> float:
    """The summed mean cross-entropy of the listed heads."""
    w = weights
    h = np.tanh(points @ w[: 2 * hidden].reshape(hidden, 2).T + w[2 * hidden: 3 * hidden])
    total = 0.0
    for head in heads:
        z = h @ w[3 * hidden + head * hidden: 4 * hidden + head * hidden] + w[5 * hidden + head]
        p = sigmoid(z)
        t = np.array([mm.label(rules[head], x, y) for x, y in points])
        total += float(np.mean(-(t * np.log(p) + (1 - t) * np.log(1 - p))))
    return total


@settings(max_examples=40, deadline=None)
@given(seeds, st.integers(1, 4), st.integers(1, 10), st.sampled_from([[0], [1], [0, 1]]),
       st.lists(st.sampled_from(RULES), min_size=2, max_size=2))
def test_one_epoch_of_fine_tuning_follows_the_numerical_gradient(seed, hidden, count, heads, rules):
    prng = Prng(seed)
    points = mm.make_points(prng, count)
    model = mm.random_model(hidden, 1.5, prng)
    tuned = mm.trained(model, points, rules, heads, 1, 0.5)
    before = np.array(model.weights)
    data = np.array(points)
    for k in range(len(before)):
        h = 1e-6
        up = before.copy()
        up[k] += h
        down = before.copy()
        down[k] -= h
        slope = (merging_loss(up, hidden, data, rules, heads) - merging_loss(down, hidden, data, rules, heads)) / (2 * h)
        assert abs(tuned.weights[k] - (before[k] - 0.5 * slope)) < 1e-6


@given(seeds, st.integers(1, 5), st.floats(-2, 2))
def test_merging_is_arithmetic_on_task_vectors(seed, hidden, scale):
    prng = Prng(seed)
    base, a, b = (mm.random_model(hidden, 1.0, prng) for _ in range(3))
    half = mm.combined(base, a, b, 0.5)
    mean = mm.averaged(a, b)
    nothing = mm.combined(base, a, b, 0.0)
    scaled = mm.combined(base, a, b, scale)
    vectors = (np.array(a.weights) - base.weights) + (np.array(b.weights) - base.weights)
    for k in range(len(base.weights)):
        assert close(half.weights[k], mean.weights[k])
        assert nothing.weights[k] == base.weights[k]
        assert close(scaled.weights[k], base.weights[k] + scale * vectors[k])


@given(seeds, st.integers(1, 5))
def test_cosine_of_task_vectors_matches_numpy(seed, hidden):
    prng = Prng(seed)
    base, a, b = (mm.random_model(hidden, 1.0, prng) for _ in range(3))
    da = np.array(a.weights) - base.weights
    db = np.array(b.weights) - base.weights
    expected = float(da @ db / (np.linalg.norm(da) * np.linalg.norm(db)))
    assert close(mm.cosine(base, a, b), expected, 1e-9)
    assert mm.cosine(base, base, a) == 0.0


def test_the_numbers_the_merging_lesson_quotes():
    events = run_events(mm, preset(MERGING, "shared-base"))
    cells = table_values(events, "models")
    assert (cells[(0, 0)], cells[(0, 1)]) == (53, 60)
    assert (cells[(1, 0)], cells[(2, 1)]) == (87, 92)
    assert (cells[(3, 0)], cells[(3, 1)], cells[(4, 0)], cells[(4, 1)]) == (67, 87, 82, 92)
    assert variables(events)["chosen scale"] == 1
    interference = table_values(run_events(mm, preset(MERGING, "interference")), "models")
    assert (interference[(1, 0)], interference[(2, 1)], interference[(4, 0)], interference[(4, 1)]) == (81, 98, 66, 90)
    unshared = table_values(run_events(mm, preset(MERGING, "no-shared-base")), "models")
    assert (unshared[(2, 0)], unshared[(3, 1)], unshared[(4, 0)], unshared[(4, 1)]) == (87, 93, 54, 75)


# --- integrated gradients -----------------------------------------------------------------------------------

ATTRIBUTION = "machine-learning/integrated-gradients"


@st.composite
def small_models(draw, link: str | None = None, most: int = 2):
    """A model of three features whose terms multiply at most `most` of them, with inputs and a baseline."""
    terms = draw(st.lists(st.fixed_dictionaries({
        "weight": st.floats(-1, 1),
        "of": st.lists(st.integers(0, 2), min_size=1, max_size=most, unique=True),
    }), min_size=1, max_size=4))
    spec = {"bias": draw(st.floats(-1, 1)), "terms": terms,
            "link": link or draw(st.sampled_from(["identity", "sigmoid"]))}
    point = draw(st.lists(st.floats(-1, 1), min_size=3, max_size=3))
    baseline = draw(st.lists(st.floats(-1, 1), min_size=3, max_size=3))
    return ig.Model(spec), point, baseline


class Quiet:
    """A plot that records nothing, for calling integrated_gradients outside a run."""

    def add(self, *args) -> None:
        pass


def attributions(model, point, baseline, steps):
    return ig.integrated_gradients(model, point, baseline, steps, ["a", "b", "c"], Quiet(), "", Quiet())


@given(small_models())
def test_the_gradient_matches_finite_differences(case):
    model, point, _ = case
    slopes = model.gradient(point)
    for i in range(3):
        h = 1e-6
        up = list(point)
        up[i] += h
        down = list(point)
        down[i] -= h
        assert abs(slopes[i] - (model.output(up) - model.output(down)) / (2 * h)) < 1e-6


@given(small_models(link="identity"), st.integers(1, 20))
def test_completeness_is_exact_for_products_of_two_with_any_number_of_steps(case, steps):
    # Along the straight path a product of two features is quadratic in alpha, so the gradient along it is
    # linear, and the midpoint rule integrates a linear function exactly.
    model, point, baseline = case
    total = sum(attributions(model, point, baseline, steps))
    assert abs(total - (model.output(point) - model.output(baseline))) < 1e-9


@settings(deadline=None, max_examples=30)
@given(small_models(link="sigmoid", most=3))
def test_completeness_holds_for_a_sigmoid_with_many_steps(case):
    model, point, baseline = case
    total = sum(attributions(model, point, baseline, 1000))
    assert abs(total - (model.output(point) - model.output(baseline))) < 1e-5


@given(st.lists(st.floats(-2, 2), min_size=3, max_size=3), st.lists(st.floats(-2, 2), min_size=3, max_size=3),
       st.lists(st.floats(-2, 2), min_size=3, max_size=3), st.integers(1, 10))
def test_a_linear_model_gets_weight_times_distance_from_both_methods(weights, point, baseline, steps):
    model = ig.Model({"bias": 0.5, "link": "identity",
                      "terms": [{"weight": weights[i], "of": [i]} for i in range(3)]})
    credits = attributions(model, point, baseline, steps)
    values = ig.shapley(model, point, baseline)
    for i in range(3):
        expected = weights[i] * (point[i] - baseline[i])
        assert abs(credits[i] - expected) < 1e-9 and abs(values[i] - expected) < 1e-9


@given(small_models(most=3))
def test_shapley_values_match_the_average_over_every_ordering(case):
    model, point, baseline = case
    totals = [0.0, 0.0, 0.0]
    orders = list(itertools.permutations(range(3)))
    for order in orders:
        current = list(baseline)
        for i in order:
            before = model.output(current)
            current[i] = point[i]
            totals[i] += model.output(current) - before
    values = ig.shapley(model, point, baseline)
    for i in range(3):
        assert abs(values[i] - totals[i] / len(orders)) < 1e-9


def test_the_numbers_the_attribution_lesson_quotes():
    cells = table_values(run_events(ig, preset(ATTRIBUTION, "product-term")), "features")
    assert [cells[(i, 2)] for i in range(3)] == [20.0, -3.0, 8.0]
    assert [round(cells[(i, 4)], 9) for i in range(3)] == [16.0, -3.0, 4.0]
    assert [round(cells[(i, 5)], 9) for i in range(3)] == [16.0, -3.0, 4.0]
    few = variables(run_events(ig, preset(ATTRIBUTION, "few-steps")))
    assert round(few["sum of IG from zeros"], 3) == 1.040 and round(few["f(input) - f(zeros)"], 3) == 0.953
    choice = table_values(run_events(ig, preset(ATTRIBUTION, "baseline-choice")), "features")
    assert round(choice[(1, 4)], 2) == -0.17 and choice[(1, 7)] == 0.0


# --- ROC curves ---------------------------------------------------------------------------------------------

ROC = "machine-learning/roc-curves"


@given(seeds, st.integers(1, 30), st.integers(1, 30), st.floats(0, 100), st.floats(0, 100), st.floats(0, 40),
       st.sampled_from([1, 5, 10, 25]))
def test_both_areas_equal_the_share_of_ordered_pairs(seed, positives, negatives, high, low, spread, step):
    input = {"seed": seed, "positives": positives, "negatives": negatives, "positive_mean": high,
             "negative_mean": low, "spread": spread, "step": step,
             "plane": {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}}
    events = run_events(roc, input)
    prng = Prng(seed)
    scores = roc.make_scores(prng, positives, high, spread, step)
    scores += roc.make_scores(prng, negatives, low, spread, step)
    p = np.array(scores[:positives])[:, None]
    n = np.array(scores[positives:])[None, :]
    expected = (np.sum(p > n) + 0.5 * np.sum(p == n)) / (positives * negatives)
    found = variables(events)
    assert abs(found["AUC by trapezoids"] - expected) < 1e-12
    assert abs(found["AUC by pairs"] - expected) < 1e-12
    path = [(e["x"], e["y"]) for e in events if e["op"] == "plane.extend"]
    assert path[-1] == (1.0, 1.0)
    assert all(a[0] <= b[0] and a[1] <= b[1] for a, b in zip(path, path[1:]))


@given(seeds, st.integers(0, 40), st.floats(-50, 150), st.floats(0, 60), st.sampled_from([1, 3, 10, 50]))
def test_scores_are_whole_multiples_of_the_step_within_range(seed, count, mean, spread, step):
    scores = roc.make_scores(Prng(seed), count, mean, spread, step)
    assert len(scores) == count
    assert all(score % step == 0 and 0 <= score <= 100 + step for score in scores)


@given(st.lists(st.tuples(st.integers(0, 10), st.booleans()), min_size=1, max_size=30))
def test_ranking_puts_higher_scores_first_and_positives_first_on_a_tie(examples):
    scores = [s for s, _ in examples]
    positive = [p for _, p in examples]
    order = roc.ranked(scores, positive)
    assert sorted(order) == list(range(len(examples)))
    for a, b in zip(order, order[1:]):
        assert scores[a] >= scores[b]
        if scores[a] == scores[b]:
            assert (not positive[a], a) < (not positive[b], b)


def test_the_numbers_the_roc_lesson_quotes():
    areas = {name: variables(run_events(roc, preset(ROC, name)))["AUC by pairs"] for name in presets(ROC)}
    assert areas == {"separated": 0.875, "coarse-scores": 0.86, "no-skill": 0.4, "imbalanced": 0.9625}
    precision = series(run_events(roc, preset(ROC, "imbalanced")), "precision-recall", "precision")
    assert round(precision[-1][1], 2) == 0.09 and round(max(y for x, y in precision if x == 1.0), 2) == 0.57


# --- cross-validation ---------------------------------------------------------------------------------------

FOLDS = "machine-learning/cross-validation"


@given(seeds, st.integers(1, 6))
def test_solve_matches_numpy(seed, size):
    prng = Prng(seed)
    matrix = [[prng.next_double() * 2 - 1 for _ in range(size)] for _ in range(size)]
    for i in range(size):
        matrix[i][i] += size  # diagonally dominant, so well conditioned
    right = [prng.next_double() for _ in range(size)]
    assert np.allclose(cv.solve(matrix, right), np.linalg.solve(np.array(matrix), np.array(right)), atol=1e-10)


@given(seeds, st.integers(0, 4), st.integers(0, 10))
def test_least_squares_matches_numpy(seed, degree, extra):
    prng = Prng(seed)
    count = degree + 1 + extra
    xs = [prng.next_double() * 2 - 1 for _ in range(count)]
    assume(min(abs(a - b) for a, b in itertools.combinations(xs, 2)) > 0.05 if count > 1 else True)
    ys = [prng.next_gaussian() for _ in range(count)]
    found = cv.fit(xs, ys, list(range(count)), degree)
    rows = np.array([[x**d for d in range(degree + 1)] for x in xs])
    # The normal equations with the topic's small ridge, solved by numpy.
    expected = np.linalg.solve(rows.T @ rows + cv.RIDGE * np.eye(degree + 1), rows.T @ np.array(ys))
    assert np.allclose(found, expected, atol=1e-6, rtol=1e-6)
    if extra > degree:
        # The ridge moves the fit only a little: going from plain least squares to a ridge of lambda
        # changes the fitted values by at most lambda * |c| / s_min, where c is the plain solution and
        # s_min the smallest singular value of the rows. (A fixed tolerance on the coefficients is not
        # true: when the powers of x are nearly dependent the tiny ridge can move them a lot.)
        plain = np.linalg.lstsq(rows, np.array(ys), rcond=None)[0]
        s_min = np.linalg.svd(rows, compute_uv=False)[-1]
        bound = cv.RIDGE * np.linalg.norm(plain) / s_min
        assert np.linalg.norm(rows @ np.array(found) - rows @ plain) <= bound * 1.01 + 1e-9


@given(st.lists(st.floats(-3, 3), min_size=1, max_size=8), st.floats(-2, 2))
def test_horner_matches_numpy(coefficients, x):
    assert close(cv.evaluate(coefficients, x), float(np.polyval(coefficients[::-1], x)), 1e-9)


@given(seeds, st.integers(1, 40), st.integers(1, 12))
def test_dealing_makes_folds_of_nearly_equal_size(seed, count, folds):
    fold = cv.deal(Prng(seed), count, folds)
    sizes = [fold.count(f) for f in range(folds)]
    assert all(0 <= f < folds for f in fold)
    assert sum(sizes) == count and max(sizes) - min(sizes) <= 1


@given(seeds, st.integers(3, 30))
def test_correlation_matches_numpy(seed, count):
    prng = Prng(seed)
    xs = [prng.next_gaussian() for _ in range(count)]
    ys = [xs[k] * 0.5 + prng.next_gaussian() for k in range(count)]
    assert close(cv.correlation(xs, ys, list(range(count))), float(np.corrcoef(xs, ys)[0, 1]), 1e-9)


class Sink:
    """A table that records nothing, for calling strongest outside a run."""

    def set_real(self, *args) -> None:
        pass

    def mark(self, *args) -> None:
        pass


@given(seeds, st.integers(1, 8), st.integers(4, 20), st.data())
def test_the_strongest_features_have_the_largest_squared_correlation(seed, width, count, data):
    prng = Prng(seed)
    columns = [[prng.next_gaussian() for _ in range(count)] for _ in range(width)]
    ys = [prng.next_gaussian() for _ in range(count)]
    select = data.draw(st.integers(1, width))
    chosen = cv.strongest(columns, ys, list(range(count)), select, Sink(), 0)
    squares = [float(np.corrcoef(column, ys)[0, 1]) ** 2 for column in columns]
    assert chosen == sorted(set(chosen)) and len(chosen) == select
    left = [squares[j] for j in range(width) if j not in chosen]
    if left:
        assert min(squares[j] for j in chosen) >= max(left) - 1e-12


def test_the_numbers_the_cross_validation_lesson_quotes():
    for name in ("four-folds", "two-folds", "leave-one-out"):
        assert variables(run_events(cv, preset(FOLDS, name)))["chosen degree"] == 3
    estimates = table_values(run_events(cv, preset(FOLDS, "leakage")), "estimates")
    assert [round(estimates[(r, 0)], 2) for r in range(4)] == [0.59, 1.19, 1.28, 1.15]


# --- active learning ----------------------------------------------------------------------------------------

POOL = "machine-learning/active-learning"


def pool(seed: int, count: int) -> tuple[list[float], list[float], list[int]]:
    clusters = [{"x": -0.5, "y": 0.0, "spread": 0.6, "count": count, "label": 0},
                {"x": 0.5, "y": 0.2, "spread": 0.6, "count": count, "label": 1}]
    return al.make_pool(Prng(seed), clusters)


@given(seeds, st.integers(1, 10), st.integers(0, 30), st.floats(0, 0.1))
def test_logistic_regression_matches_numpy_gradient_descent(seed, count, steps, penalty):
    xs, ys, labels = pool(seed, count)
    chosen = list(range(0, 2 * count, 2))
    found = al.fit(xs, ys, labels, chosen, steps, 1.0, penalty)
    data = np.array([[1.0, xs[k], ys[k]] for k in chosen])
    target = np.array([labels[k] for k in chosen])
    w = np.zeros(3)
    for _ in range(steps):
        slope = data.T @ (sigmoid(data @ w) - target) / len(chosen)
        slope[1:] += penalty * w[1:]
        w = w - slope
    assert np.allclose(found, w, atol=1e-9)


@given(seeds, st.integers(1, 10), st.lists(st.floats(-2, 2), min_size=3, max_size=3), st.data())
def test_the_most_uncertain_point_is_the_nearest_unlabelled_to_the_boundary(seed, count, w, data):
    xs, ys, labels = pool(seed, count)
    labelled = data.draw(st.lists(st.booleans(), min_size=2 * count, max_size=2 * count))
    assume(not all(labelled))
    margins = np.abs(w[0] + w[1] * np.array(xs) + w[2] * np.array(ys))
    margins[np.array(labelled)] = np.inf
    assert al.most_uncertain(w, xs, ys, labelled) == int(np.argmin(margins))


class Square:
    def x_min(self): return -1.5
    def x_max(self): return 1.5
    def y_min(self): return -1.5
    def y_max(self): return 1.5


@given(st.lists(st.floats(-3, 3), min_size=3, max_size=3))
def test_the_boundary_ends_lie_on_the_line_and_on_the_edge(w):
    ends = al.boundary(w, Square())
    assert len(ends) <= 2
    for x, y in ends:
        assert abs(w[0] + w[1] * x + w[2] * y) < 1e-9 * (1 + abs(w[0]) + abs(w[1]) + abs(w[2])) * 10
        assert -1.5 <= x <= 1.5 and -1.5 <= y <= 1.5
        assert min(abs(x - 1.5), abs(x + 1.5), abs(y - 1.5), abs(y + 1.5)) < 1e-9


@given(seeds, st.integers(1, 10), st.lists(st.floats(-2, 2), min_size=3, max_size=3))
def test_pool_accuracy_matches_numpy(seed, count, w):
    xs, ys, labels = pool(seed, count)
    guess = (w[0] + w[1] * np.array(xs) + w[2] * np.array(ys)) >= 0.0
    assert al.accuracy(w, xs, ys, labels) == 100 * int(np.sum(guess == (np.array(labels) == 1))) // len(xs)


def test_the_numbers_the_active_learning_lesson_quotes():
    events = run_events(al, preset(POOL, "two-blobs"))
    assert notes(events)[-1].endswith("uncertainty sampling after 3 labels, random sampling after 13")
    missed = run_events(al, preset(POOL, "missed-cluster"))
    assert {y for x, y in series(missed, "accuracy on the pool", "uncertainty")} == {78, 80}
    overlap = run_events(al, preset(POOL, "overlap"))
    assert [y for x, y in series(overlap, "accuracy on the pool", "uncertainty")][:7] == [36, 30, 34, 32, 36, 36, 36]


# --- Hamiltonian Monte Carlo --------------------------------------------------------------------------------

SAMPLER = "machine-learning/hamiltonian-monte-carlo"
targets = st.one_of(
    st.builds(lambda rho: {"kind": "gaussian", "rho": rho}, st.floats(-0.95, 0.95)),
    st.builds(lambda bend, width: {"kind": "banana", "bend": bend, "width": width},
              st.floats(-1.5, 1.5), st.floats(0.3, 2.0)),
)
positions = st.floats(-2, 2)


@given(targets, positions, positions)
def test_the_energy_gradient_matches_finite_differences(spec, x, y):
    target = hmc.Target(spec)
    slope = target.gradient(x, y)
    h = 1e-6
    dx = (target.energy(x + h, y) - target.energy(x - h, y)) / (2 * h)
    dy = (target.energy(x, y + h) - target.energy(x, y - h)) / (2 * h)
    assert abs(slope[0] - dx) < 1e-4 * (1 + abs(dx)) and abs(slope[1] - dy) < 1e-4 * (1 + abs(dy))


@given(targets, positions, positions, positions, positions, st.floats(0.01, 0.2), st.integers(1, 20))
def test_the_leapfrog_retraces_its_path_with_the_momentum_flipped(spec, x, y, px, py, eps, steps):
    target = hmc.Target(spec)
    path, end_px, end_py = hmc.leapfrog(target, x, y, px, py, eps, steps)
    end_x, end_y = path[-1]
    assume(abs(end_x) < 50 and abs(end_y) < 50 and abs(end_px) < 1e3 and abs(end_py) < 1e3)
    back, back_px, back_py = hmc.leapfrog(target, end_x, end_y, -end_px, -end_py, eps, steps)
    assert abs(back[-1][0] - x) < 1e-6 and abs(back[-1][1] - y) < 1e-6
    assert abs(-back_px - px) < 1e-6 and abs(-back_py - py) < 1e-6
    assert len(path) == steps + 1


@given(st.lists(st.floats(-5, 5), min_size=2, max_size=30), st.lists(st.floats(-5, 5), min_size=30, max_size=30))
def test_chain_summaries_match_numpy(xs, others):
    ys = others[: len(xs)]
    a = np.array(xs)
    jumps = np.sqrt(np.diff(a) ** 2 + np.diff(np.array(ys)) ** 2)
    assert abs(hmc.mean_jump(xs, ys) - float(np.mean(jumps))) < 1e-9
    centred = a - a.mean()
    bottom = float(centred @ centred)
    expected = float(centred[1:] @ centred[:-1]) / bottom if bottom > 0 else 1.0
    assert abs(hmc.lag_one(xs) - expected) < 1e-6 or bottom < 1e-12


def test_the_numbers_the_sampler_lesson_quotes():
    chains = {name: table_values(run_events(hmc, preset(SAMPLER, name)), "chains") for name in presets(SAMPLER)}
    assert chains["well-tuned"][(0, 0)] == 96 and chains["step-too-large"][(0, 0)] == 30
    assert chains["too-few-steps"][(0, 0)] == 100 and round(chains["too-few-steps"][(0, 2)], 2) == 0.80
    assert round(chains["well-tuned"][(0, 1)] / chains["well-tuned"][(1, 1)], 1) == 9.4


# --- regret matching ----------------------------------------------------------------------------------------

GAME = "game-search/regret-matching"


@given(st.lists(st.integers(-20, 20), min_size=2, max_size=5))
def test_the_strategy_is_proportional_to_positive_regret(regrets):
    learner = rm.Learner(len(regrets))
    learner.regrets = list(regrets)
    mix = learner.strategy()
    positive = [max(r, 0) for r in regrets]
    assert abs(sum(mix) - 1.0) < 1e-12
    if sum(positive) == 0:
        assert all(abs(p - 1 / len(regrets)) < 1e-12 for p in mix)
    else:
        assert all(abs(mix[a] - positive[a] / sum(positive)) < 1e-12 for a in range(len(regrets)))


@given(st.lists(st.integers(-20, 20), min_size=2, max_size=5), seeds)
def test_a_choice_never_falls_on_an_action_without_positive_regret(regrets, seed):
    learner = rm.Learner(len(regrets))
    learner.regrets = list(regrets)
    action = learner.choose(Prng(seed))
    assert 0 <= action < len(regrets)
    if any(r > 0 for r in regrets):
        assert regrets[action] > 0


@given(st.lists(st.integers(-3, 3), min_size=9, max_size=9))
def test_an_equilibrium_found_leaves_the_other_player_indifferent(entries):
    payoff = [entries[0:3], entries[3:6], entries[6:9]]
    x = rm.equilibrium(payoff)
    if x:
        values = np.array(x) @ np.array(payoff)
        assert abs(sum(x) - 1.0) < 1e-9 and min(x) >= -1e-9
        assert np.max(values) - np.min(values) < 1e-9


@given(st.integers(-5, 5), st.integers(-5, 5), st.integers(-5, 5))
def test_a_symmetric_zero_sum_game_has_value_zero(a, b, c):
    # A skew-symmetric payoff: what one wins the other loses, whoever plays which action.
    payoff = [[0, a, b], [-a, 0, c], [-b, -c, 0]]
    x = rm.equilibrium(payoff)
    if x:
        assert np.max(np.abs(np.array(x) @ np.array(payoff))) < 1e-9


def test_the_numbers_the_regret_lesson_quotes():
    assert notes(run_events(rm, preset(GAME, "rock-paper-scissors")))[-1].startswith(
        "After 1000 rounds player 1's average strategy is rock 35%, paper 34%, scissors 31%")
    assert rm.equilibrium([[0, -1, 2], [1, 0, -1], [-2, 1, 0]]) == [0.25, 0.5, 0.25]
    assert "plays it 97% of the time" in notes(run_events(rm, preset(GAME, "fixed-opponent")))[-1]
