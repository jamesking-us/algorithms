"""Machine learning topics checked for the properties their lessons claim, against independent computations."""

import io
import json
import math
import statistics
from collections import Counter
from pathlib import Path

import pytest
from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.machine_learning import k_means as km
from topics.machine_learning import k_nearest_neighbours as knn
from topics.machine_learning import linear_regression as linreg
from topics.machine_learning import logistic_regression as logreg
from topics.machine_learning import perceptron as pc

CATALOG = Path(__file__).resolve().parents[3] / "catalog" / "machine-learning"
SQUARE = {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3}

# Coordinates on a coarse lattice, so that equal distances and repeated points are common.
lattice = st.integers(-6, 6).map(lambda v: v / 2)
position = st.tuples(lattice, lattice)


def coordinate(low: int, high: int) -> st.SearchStrategy[float]:
    """Coordinates on a fine lattice. Floats too small to measure would make a boundary line run off to infinity."""
    return st.integers(low * 1024, high * 1024).map(lambda i: i / 1024)


class Recording:
    """A tracer that keeps its events, with the plane and chart every topic here draws on."""

    def __init__(self, series: str = "error") -> None:
        self._out = io.StringIO()
        self.t = Tracer(self._out)
        self.plane = self.t.plane("data", SQUARE)
        self.chart = self.t.plot(series, [series])

    def events(self, op: str | None = None) -> list[dict]:
        events = [json.loads(line) for line in self._out.getvalue().splitlines()]
        return [e for e in events if op is None or e["op"] == op]

    def charted(self) -> list[float]:
        return [e["y"] for e in self.events("plot.add")]


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def run_preset(module, topic: str, name: str) -> list[dict]:
    out = io.StringIO()
    module.run(preset(topic, name), Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def never_rises(values: list[float]) -> bool:
    return all(later <= earlier + 1e-9 * max(1.0, abs(earlier)) for earlier, later in zip(values, values[1:]))


def distance2(a, b) -> float:
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2


# -- k-means ---------------------------------------------------------------------------


@settings(max_examples=120, deadline=None)
@given(positions=st.lists(position, min_size=1, max_size=12), k=st.integers(1, 5), seed=st.integers(0, 10**6))
def test_k_means_only_ever_improves_and_stops_at_a_fixed_point(positions, k, seed):
    k = min(k, len(positions))
    rec = Recording()
    points = [rec.plane.add(x, y) for x, y in positions]
    centroids = km.choose_centroids(rec.plane, points, k, Prng(seed))

    # Every centroid starts on a data point, and no two start on the same one.
    starts = [e for e in rec.events("plane.add") if e["shape"] == "diamond"]
    assert len(starts) == k
    assert all((e["x"], e["y"]) in positions for e in starts)

    assignment = km.k_means(rec.plane, rec.chart, rec.t, points, centroids, 100)
    centres = [(rec.plane.x(c), rec.plane.y(c)) for c in centroids]

    # The total squared distance never increases from one round to the next.
    errors = rec.charted()
    assert never_rises(errors)

    # It stopped because nothing changed, not because it ran out of rounds.
    assert [e["text"] for e in rec.events("note")] == ["No point changed group, so no centroid will move: finished"]

    # A fixed point: every point is with its nearest centroid (the earliest of equals) ...
    for position_, group in zip(positions, assignment):
        assert group == min(range(k), key=lambda c: (distance2(position_, centres[c]), c))
    # ... and every centroid that has points is at their mean.
    for c in range(k):
        members = [p for p, group in zip(positions, assignment) if group == c]
        if members:
            assert centres[c][0] == pytest.approx(statistics.fmean(x for x, _ in members), abs=1e-9)
            assert centres[c][1] == pytest.approx(statistics.fmean(y for _, y in members), abs=1e-9)

    # The last number on the chart is the error of the answer, and the colours on screen are the answer.
    assert errors[-1] == pytest.approx(sum(distance2(p, centres[g]) for p, g in zip(positions, assignment)), abs=1e-9)
    shown = {}
    for e in rec.events("plane.group"):
        shown[e["point"]] = e["group"]
    assert [shown[p] for p in points] == assignment


def k_means_groups(name: str) -> tuple[list[list[int]], float]:
    """The preset's final groups (as sorted lists of point numbers) and its final error."""
    events = run_preset(km, "k-means", name)
    count = len(preset("k-means", name)["points"])
    group = {}
    for e in events:
        if e["op"] == "plane.group" and e["point"] < count:
            group[e["point"]] = e["group"]
    groups = sorted(sorted(p for p in group if group[p] == g) for g in set(group.values()))
    return groups, [e["y"] for e in events if e["op"] == "plot.add"][-1]


def test_k_means_presets_tell_the_story_in_the_lesson():
    # The data is three blobs of seven, dealt out in turn: point i is in blob i mod 3.
    blobs = [[i for i in range(21) if i % 3 == b] for b in range(3)]

    good, good_error = k_means_groups("three-blobs")
    assert good == blobs

    # The bad start ends in a different, worse answer: one blob cut in two and two blobs sharing a centroid.
    bad, bad_error = k_means_groups("bad-start")
    assert len(bad) == 3 and bad != blobs
    assert bad_error > 3 * good_error
    assert sorted(blobs[1] + blobs[2]) in bad

    # Too few centroids cannot do better than three; more centroids always can.
    assert k_means_groups("too-few")[1] > good_error
    assert k_means_groups("too-many")[1] < good_error


def test_k_means_leaves_an_empty_centroid_where_it_is():
    # Every point is in the same place and both centroids start there: the second is never anyone's nearest.
    rec = Recording()
    points = [rec.plane.add(x, y) for x, y in [(1.0, 1.0), (1.0, 1.0), (1.0, 1.0)]]
    first = rec.plane.add(1.0, 1.0, "centre 1", "diamond")
    second = rec.plane.add(1.0, 1.0, "centre 2", "diamond")
    assignment = km.k_means(rec.plane, rec.chart, rec.t, points, [first, second], 100)
    assert assignment == [0, 0, 0]
    assert (rec.plane.x(second), rec.plane.y(second)) == (1.0, 1.0)
    assert not any(e["point"] == second for e in rec.events("plane.move"))


# -- linear regression -----------------------------------------------------------------


@settings(max_examples=60, deadline=None)
@given(data=st.lists(st.tuples(coordinate(-2, 2), coordinate(-3, 3)), min_size=3, max_size=12))
def test_linear_regression_approaches_the_least_squares_line(data):
    xs = [x for x, _ in data]
    ys = [y for _, y in data]
    assume(statistics.pvariance(xs) >= 0.5)  # well conditioned: the points are spread out along x

    # A rate that is safely below the limit for this data, so every step goes downhill.
    rate = 1.0 / (2.0 * statistics.fmean(x * x for x in xs) + 2.0)
    rec = Recording()
    w, b = linreg.linear_regression(rec.plane, rec.chart, rec.t, xs, ys, rate, 60)
    assert never_rises(rec.charted())
    assert rec.charted()[-1] == pytest.approx(linreg.mean_squared_error(xs, ys, w, b))

    # Run long enough (untraced) and it arrives at the answer the standard library computes directly.
    quiet = Tracer.none()
    w, b = linreg.linear_regression(quiet.plane("data", SQUARE), quiet.plot("error", ["error"]), quiet, xs, ys, rate, 3000)
    expected = statistics.linear_regression(xs, ys)
    assert w == pytest.approx(expected.slope, abs=1e-6)
    assert b == pytest.approx(expected.intercept, abs=1e-6)

    # The closed form is that same answer, and no other line has a smaller error.
    exact_w, exact_b = linreg.closed_form(xs, ys)
    assert exact_w == pytest.approx(expected.slope, abs=1e-9)
    assert exact_b == pytest.approx(expected.intercept, abs=1e-9)
    slope_w, slope_b = linreg.gradient(xs, ys, exact_w, exact_b)
    assert slope_w == pytest.approx(0.0, abs=1e-9) and slope_b == pytest.approx(0.0, abs=1e-9)
    assert linreg.mean_squared_error(xs, ys, exact_w, exact_b) <= linreg.mean_squared_error(xs, ys, w + 0.01, b) + 1e-12


@settings(max_examples=60, deadline=None)
@given(x=coordinate(-3, 3), ys=st.lists(coordinate(-3, 3), min_size=1, max_size=6))
def test_closed_form_with_no_spread_in_x_is_the_flat_line_through_the_mean(x, ys):
    w, b = linreg.closed_form([x] * len(ys), ys)
    assert w == 0.0
    assert b == pytest.approx(statistics.fmean(ys))


def linear_preset(name: str) -> tuple[list[float], dict[str, float]]:
    events = run_preset(linreg, "linear-regression", name)
    variables = {e["name"]: e["value"] for e in events if e["op"] == "var"}
    return [e["y"] for e in events if e["op"] == "plot.add"], variables


def test_linear_regression_presets_tell_the_story_in_the_lesson():
    clean, _ = linear_preset("clean-trend")
    assert never_rises(clean) and clean[-1] < 0.05

    # Noise sets a floor under the error: it settles, but well above the clean data's.
    noisy, _ = linear_preset("noisy")
    assert never_rises(noisy) and noisy[-1] > 10 * clean[-1]
    assert noisy[-1] == pytest.approx(noisy[-5], rel=1e-3)

    # Too large a rate: the slope swings from side to side and the error grows every step.
    wild, _ = linear_preset("rate-too-large")
    assert all(later > earlier for earlier, later in zip(wild, wild[1:]))

    # Gradient descent ends within a hair of the closed form.
    _, variables = linear_preset("closed-form")
    assert variables["w"] == pytest.approx(variables["exact w"], abs=2e-3)
    assert variables["b"] == pytest.approx(variables["exact b"], abs=2e-3)


def test_the_too_large_rate_is_just_past_the_limit():
    data = preset("linear-regression", "rate-too-large")
    xs = [x for x, _ in data["points"]]
    # The error's curvature along its steepest direction is at most 2·(mean of x² + 1); steps longer than
    # 2 / curvature overshoot by more than they correct. The preset's rate is past that, the clean one's is not.
    mean_x = statistics.fmean(xs)
    mean_xx = statistics.fmean(x * x for x in xs)
    steepest = (mean_xx + 1.0) + math.sqrt((mean_xx - 1.0) ** 2 + 4.0 * mean_x * mean_x)
    assert data["learning_rate"] > 2.0 / steepest > preset("linear-regression", "clean-trend")["learning_rate"]


# -- perceptron ------------------------------------------------------------------------


def separable(draw, margin: float):
    """Points labelled by which side of a random line they are on, none closer to it than `margin`."""
    angle = draw(st.floats(0, 2 * math.pi))
    offset = draw(st.floats(-1.5, 1.5))
    a, b = math.cos(angle), math.sin(angle)
    positions = draw(st.lists(st.tuples(coordinate(-3, 3), coordinate(-3, 3)), min_size=1, max_size=12))
    kept = [(x, y) for x, y in positions if abs(a * x + b * y - offset) >= margin]
    assume(kept)
    return kept, [1 if a * x + b * y - offset > 0 else 0 for x, y in kept], (a, b, -offset)


@settings(max_examples=100, deadline=None)
@given(data=st.data())
def test_perceptron_converges_on_separable_data_within_the_classic_bound(data):
    positions, labels, line = separable(data.draw, 0.25)
    rec = Recording("mistakes")
    points = [rec.plane.add(x, y) for x, y in positions]
    w1, w2, b, converged = pc.perceptron(rec.plane, rec.chart, rec.t, points, labels, 10_000)

    # It stops, and the line it stops on puts every point on its own side.
    assert converged
    assert not rec.events("note")
    for (x, y), label in zip(positions, labels):
        assert (w1 * x + w2 * y + b > 0) == (label == 1)

    # Novikoff's bound on the number of corrections: (R / γ)², with the bias treated as a third weight.
    mistakes = rec.charted()
    assert mistakes[-1] == 0 and all(m > 0 for m in mistakes[:-1])
    norm = math.sqrt(sum(v * v for v in line))
    gamma = min(abs(line[0] * x + line[1] * y + line[2]) / norm for x, y in positions)
    radius2 = max(x * x + y * y + 1.0 for x, y in positions)
    assert sum(mistakes) <= radius2 / (gamma * gamma) + 1e-9

    # Each correction is shown: the point is marked, the boundary redrawn, the mark cleared.
    marks = [e for e in rec.events("plane.mark") if e["state"] == "active"]
    assert len(marks) == sum(mistakes)


@settings(max_examples=40, deadline=None)
@given(limit=st.integers(1, 40))
def test_perceptron_never_settles_on_xor(limit):
    rec = Recording("mistakes")
    corners = [(-1.0, -1.0, 0), (1.0, 1.0, 0), (-1.0, 1.0, 1), (1.0, -1.0, 1)]
    points = [rec.plane.add(x, y) for x, y, _ in corners]
    *_, converged = pc.perceptron(rec.plane, rec.chart, rec.t, points, [label for *_, label in corners], limit)
    assert not converged
    assert len(rec.charted()) == limit and all(m > 0 for m in rec.charted())
    assert [e["text"] for e in rec.events("note")] == [f"Stopped at the limit of {limit} epochs: the last one still made mistakes"]


def perceptron_preset(name: str) -> tuple[list[float], bool]:
    events = run_preset(pc, "perceptron", name)
    return [e["y"] for e in events if e["op"] == "plot.add"], any(e["op"] == "note" for e in events)


def test_perceptron_presets_tell_the_story_in_the_lesson():
    clear, clear_stopped = perceptron_preset("separable")
    narrow, narrow_stopped = perceptron_preset("narrow-gap")
    assert clear[-1] == 0 and narrow[-1] == 0 and not clear_stopped and not narrow_stopped
    assert sum(narrow) > 2 * sum(clear) and len(narrow) > len(clear)

    for name in ("nearly-separable", "xor"):
        mistakes, stopped = perceptron_preset(name)
        assert stopped and min(mistakes) > 0
        assert len(mistakes) == preset("perceptron", name)["max_epochs"]


# -- k-nearest neighbours --------------------------------------------------------------


@settings(max_examples=200, deadline=None)
@given(
    labelled=st.lists(st.tuples(lattice, lattice, st.integers(0, 2)), min_size=1, max_size=12),
    query=position, k=st.integers(1, 12),
)
def test_k_nearest_neighbours_agrees_with_sorting_every_distance(labelled, query, k):
    k = min(k, len(labelled))
    labels = [label for *_, label in labelled]
    rec = Recording()
    points = [rec.plane.add(x, y) for x, y, _ in labelled]
    q = rec.plane.add(query[0], query[1], "query", "diamond")
    winner = knn.classify(rec.plane, rec.t, q, points, labels, k)

    # Brute force: sort all the points by distance, earlier points first among equals.
    order = sorted(range(len(labelled)), key=lambda i: (distance2(labelled[i], query), i))[:k]
    assert [e["point"] for e in rec.events("plane.probe")] == order

    # The vote: most common class; among the tied, the one whose first member is nearest.
    votes = Counter(labels[i] for i in order)
    most = max(votes.values())
    expected = next(labels[i] for i in order if votes[labels[i]] == most)
    assert winner == expected
    assert rec.events("plane.group")[-1] == {"op": "plane.group", "id": "data", "point": q, "group": winner,
                                             "line": rec.events("plane.group")[-1]["line"]}

    # The counters on screen end at the true counts.
    shown = {e["name"]: e["value"] for e in rec.events("var")}
    assert shown == {f"votes for group {label + 1}": count for label, count in votes.items()}

    # While scanning, the k nearest so far are marked: a newcomer is marked, then the one it displaces
    # is cleared. Afterwards nothing is.
    marked = set()
    for e in rec.events("plane.mark"):
        if e["state"] == "frontier":
            marked |= set(e["points"])
            assert len(marked) <= k + 1
        else:
            marked -= set(e["points"])
            assert len(marked) <= k
    assert not marked

    # The circle is centred on the query and passes through the farthest of the k.
    (circle,) = rec.events("plane.path")
    reach = math.sqrt(distance2(labelled[order[-1]], query))
    assert all(math.hypot(x - query[0], y - query[1]) == pytest.approx(reach, abs=1e-9) for x, y in circle["points"])


def test_k_nearest_neighbours_presets_tell_the_story_in_the_lesson():
    def answer(name: str) -> tuple[int, dict[str, int]]:
        events = run_preset(knn, "k-nearest-neighbours", name)
        votes = {e["name"]: e["value"] for e in events if e["op"] == "var" and e["name"] != "k"}
        return [e["group"] for e in events if e["op"] == "plane.group"][-1], votes

    # Same data, same query: k = 1 follows the stray point, k = 5 outvotes it.
    assert preset("k-nearest-neighbours", "k-1")["query"] == preset("k-nearest-neighbours", "k-5")["query"]
    assert preset("k-nearest-neighbours", "k-1")["points"] == preset("k-nearest-neighbours", "k-5")["points"]
    assert answer("k-1") == (0, {"votes for group 1": 1})
    assert answer("k-5") == (1, {"votes for group 1": 1, "votes for group 2": 4})

    # Two votes each: the class of the single nearest point wins.
    winner, votes = answer("tie")
    assert votes == {"votes for group 1": 2, "votes for group 2": 2} and winner == 1

    # With k equal to the number of points only the class sizes matter, wherever the query is.
    data = preset("k-nearest-neighbours", "k-all")
    sizes = Counter(label for *_, label in data["points"])
    assert data["k"] == len(data["points"]) and sizes[0] > sizes[1]
    assert answer("k-all")[0] == 0
    nearest = min(data["points"], key=lambda p: distance2(p, data["query"]))
    assert nearest[2] == 1


# -- logistic regression ---------------------------------------------------------------


@settings(max_examples=60, deadline=None)
@given(labelled=st.lists(st.tuples(coordinate(-3, 3), coordinate(-3, 3), st.integers(0, 1)), min_size=1, max_size=10))
def test_logistic_regression_goes_downhill_when_the_rate_is_small_enough(labelled):
    xs = [x for x, _, _ in labelled]
    ys = [y for _, y, _ in labelled]
    labels = [label for *_, label in labelled]
    # The loss curves no more sharply than a quarter of the largest squared length of (x, y, 1).
    rate = 4.0 / max(x * x + y * y + 1.0 for x, y in zip(xs, ys))
    rec = Recording("loss")
    w1, w2, b = logreg.logistic_regression(rec.plane, rec.chart, rec.t, xs, ys, labels, rate, 40)

    losses = rec.charted()
    assert len(losses) == 41
    assert losses[0] == pytest.approx(math.log(2.0), abs=1e-12)  # no line yet: every probability is one half
    assert never_rises(losses)

    # The loss and the count on screen are what the standard library computes from the final weights.
    def chance(x, y):
        return 1.0 / (1.0 + math.exp(-(w1 * x + w2 * y + b)))

    expected = -statistics.fmean(
        math.log(chance(x, y)) if label == 1 else math.log(1.0 - chance(x, y)) for x, y, label in labelled
    )
    assert losses[-1] == pytest.approx(expected, rel=1e-9, abs=1e-12)
    wrong = sum((chance(x, y) > 0.5) != (label == 1) for x, y, label in labelled)
    assert rec.events("var")[-1]["value"] == wrong == logreg.mistakes(xs, ys, labels, w1, w2, b)


@settings(max_examples=25, deadline=None)
@given(data=st.data())
def test_logistic_regression_separates_separable_data(data):
    positions, labels, _ = separable(data.draw, 1.0)
    xs = [x for x, _ in positions]
    ys = [y for _, y in positions]
    rate = 4.0 / max(x * x + y * y + 1.0 for x, y in positions)
    quiet = Tracer.none()
    w1, w2, b = logreg.logistic_regression(quiet.plane("data", SQUARE), quiet.plot("loss", ["loss"]), quiet, xs, ys, labels, rate, 1500)
    assert logreg.mistakes(xs, ys, labels, w1, w2, b) == 0
    assert logreg.log_loss(xs, ys, labels, w1, w2, b) < math.log(2.0) / len(xs)


def test_log_loss_survives_a_confident_wrong_answer():
    # The model is certain of class 1 and the point is class 0: the naive formula would take log(0).
    assert logreg.log_loss([1.0], [0.0], [0], 1000.0, 0.0, 0.0) == pytest.approx(709.0, rel=1e-6)
    assert logreg.log_loss([1.0], [0.0], [1], 1000.0, 0.0, 0.0) == 0.0


def test_logistic_regression_presets_tell_the_story_in_the_lesson():
    def story(name: str) -> tuple[list[float], list[int], list[float]]:
        """The loss per epoch, each count of mistakes shown, and the losses charted after the last count."""
        events = run_preset(logreg, "logistic-regression", name)
        last_count = max(n for n, e in enumerate(events) if e["op"] == "var")
        return (
            [e["y"] for e in events if e["op"] == "plot.add"],
            [e["value"] for e in events if e["op"] == "var"],
            [e["y"] for e in events[last_count:] if e["op"] == "plot.add"],
        )

    # A gap: the mistakes reach zero, and the loss keeps falling for many epochs afterwards.
    loss, wrong, afterwards = story("separable")
    assert never_rises(loss) and wrong[-1] == 0
    assert len(afterwards) >= 10 and afterwards[-1] < 0.8 * afterwards[0]

    # Overlap: the loss settles above zero with some points still on the wrong side.
    loss, wrong, _ = story("overlapping")
    assert never_rises(loss) and wrong[-1] > 0 and loss[-1] > 0.2
    settled = loss[-1]

    # The same data with a rate far too large: the loss jumps up again and again and ends no better.
    loss, wrong, _ = story("rate-too-large")
    rises = sum(later > earlier for earlier, later in zip(loss, loss[1:]))
    assert rises >= 5 and max(loss) > math.log(2.0) and loss[-1] > settled
    assert preset("logistic-regression", "rate-too-large")["points"] == preset("logistic-regression", "overlapping")["points"]
