"""Decision tree, naive Bayes, PCA, convolution and DBSCAN, each checked against an independent computation."""

import io
import json
import math
from collections import Counter
from fractions import Fraction
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Tracer
from topics.machine_learning import convolution as conv
from topics.machine_learning import dbscan as db
from topics.machine_learning import decision_tree as dt
from topics.machine_learning import naive_bayes as nb
from topics.machine_learning import principal_component_analysis as pca

CATALOG = Path(__file__).resolve().parents[3] / "catalog" / "machine-learning"
SQUARE = {"x_min": -3, "x_max": 3, "y_min": -3, "y_max": 3}

# Coordinates on a lattice: repeated values, equal distances and exact ties are common, and nothing is too small to measure.
halves = st.integers(-6, 6).map(lambda v: v / 2)
sixteenths = st.integers(-48, 48).map(lambda v: v / 16)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def run_preset(module, topic: str, name: str) -> list[dict]:
    return run_events(module, preset(topic, name))


def last_value(events: list[dict], name: str):
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name][-1]


def test_every_preset_is_short_enough_to_watch():
    modules = {
        "decision-tree": dt, "naive-bayes": nb, "principal-component-analysis": pca, "convolution": conv, "dbscan": db,
    }
    for topic, module in modules.items():
        listed = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]
        assert 3 <= len(listed) <= 4
        for entry in listed:
            assert 30 <= len(run_preset(module, topic, entry["id"])) <= 500, (topic, entry["id"])


# -- decision tree ---------------------------------------------------------------------


def grow_tree(labelled, max_depth):
    t = Tracer.none()
    plane = t.plane("data", SQUARE)
    points = [plane.add(x, y) for x, y, _ in labelled]
    model = dt.DecisionTree(plane, t.nodes("tree", "tree"), t, points, [label for _, _, label in labelled], max_depth)
    root = model.grow(list(range(len(points))), dt.Box(-3.0, 3.0, -3.0, 3.0), 0, None, "")
    return model, root


def exact_gini(labels) -> Fraction:
    counts = Counter(labels)
    return 1 - sum(Fraction(count, len(labels)) ** 2 for count in counts.values())


def best_impurity(members) -> Fraction | None:
    """The lowest weighted Gini impurity any axis-aligned split of the labelled points can reach, in exact arithmetic."""
    best = None
    for axis in range(2):
        values = sorted({m[axis] for m in members})
        for low, high in zip(values, values[1:]):
            below = [m[2] for m in members if m[axis] < (low + high) / 2]
            above = [m[2] for m in members if m[axis] >= (low + high) / 2]
            impurity = (len(below) * exact_gini(below) + len(above) * exact_gini(above)) / len(members)
            if best is None or impurity < best:
                best = impurity
    return best


def check_subtree(model, node, members, depth, max_depth) -> int:
    """Check every node below `node` against the definition of the algorithm. Returns the number of leaves."""
    rule = model.rules[node.id]
    counts = Counter(m[2] for m in members)
    top = max(counts.values())
    assert rule.prediction == min(label for label, count in counts.items() if count == top)
    should_split = len(counts) > 1 and depth < max_depth and best_impurity(members) is not None
    if not should_split:
        assert rule.axis == -1 and node.left is None and node.right is None
        return 1
    assert rule.axis in (0, 1)
    below = [m for m in members if m[rule.axis] < rule.threshold]
    above = [m for m in members if m[rule.axis] >= rule.threshold]
    assert below and above
    chosen = (len(below) * exact_gini([m[2] for m in below]) + len(above) * exact_gini([m[2] for m in above])) / len(members)
    assert abs(float(chosen) - float(best_impurity(members))) < 1e-12
    return check_subtree(model, node.left, below, depth + 1, max_depth) + check_subtree(model, node.right, above, depth + 1, max_depth)


@settings(max_examples=150, deadline=None)
@given(
    labelled=st.lists(st.tuples(halves, halves, st.integers(0, 2)), min_size=1, max_size=14),
    max_depth=st.integers(0, 6),
)
def test_decision_tree_takes_the_purest_split_at_every_node(labelled, max_depth):
    lowest = min(label for _, _, label in labelled)
    labelled = [(x, y, label - lowest) for x, y, label in labelled]
    model, root = grow_tree(labelled, max_depth)
    leaves = check_subtree(model, root, labelled, 0, max_depth)
    assert len(model.rules) == 2 * leaves - 1  # a binary tree in which every inner node has two children

    # Every training point is predicted as the majority of the leaf it lands in.
    wrong = sum(1 for x, y, label in labelled if model.predict(root, x, y) != label)
    assert wrong == model.training_errors(root)


@settings(max_examples=100, deadline=None)
@given(labelled=st.lists(st.tuples(halves, halves, st.integers(0, 2)), min_size=1, max_size=14))
def test_an_unlimited_tree_only_errs_where_one_position_holds_two_classes(labelled):
    lowest = min(label for _, _, label in labelled)
    labelled = [(x, y, label - lowest) for x, y, label in labelled]
    model, root = grow_tree(labelled, 100)
    by_position: dict[tuple[float, float], Counter] = {}
    for x, y, label in labelled:
        by_position.setdefault((x, y), Counter())[label] += 1
    unavoidable = sum(sum(counts.values()) - max(counts.values()) for counts in by_position.values())
    assert model.training_errors(root) == unavoidable


@given(value=st.integers(-99999, 99999).map(lambda v: v / 100))
def test_decimal_writes_two_places_without_trailing_zeros(value):
    expected = f"{value:.2f}".rstrip("0").rstrip(".")
    assert dt.decimal(value) == ("0" if expected in ("-0", "") else expected)


def test_decision_tree_presets_tell_the_story_in_the_lesson():
    def tree(name):
        events = run_preset(dt, "decision-tree", name)
        tests = [e["label"] for e in events if e["op"] == "nodes.add" and "<" in e["label"]]
        leaves = [e["label"] for e in events if e["op"] == "nodes.add" and "<" not in e["label"]]
        answers = [e["group"] for e in events if e["op"] == "plane.group"][-len(preset("decision-tree", name)["queries"]):]
        return events, tests, leaves, answers

    events, tests, leaves, answers = tree("separable")
    assert tests == ["x < 4", "y < 5"] and leaves == ["1", "3", "2"] and answers == [1]
    assert last_value(events, "training errors") == 0

    # The checkerboard needs one split and then one more on each side: three tests, depth two, no mistakes.
    events, tests, leaves, answers = tree("xor")
    assert tests == ["x < 5", "y < 5.5", "y < 5.5"] and leaves == ["1", "2", "2", "1"] and answers == [0]
    assert last_value(events, "training errors") == 0
    assert max(e["args"]["depth"] for e in events if e["op"] == "call") == 2

    # The same noisy points: one split leaves the two odd points wrong, unlimited depth fences each of them in.
    events, tests, leaves, shallow_answer = tree("noisy-shallow")
    assert tests == ["x < 5"] and last_value(events, "training errors") == 2
    events, tests, leaves, deep_answer = tree("noisy-deep")
    assert len(tests) == 9 and last_value(events, "training errors") == 0
    assert preset("decision-tree", "noisy-shallow")["points"] == preset("decision-tree", "noisy-deep")["points"]
    assert shallow_answer == [0] and deep_answer == [1]  # the query beside the odd point follows it only in the deep tree


# -- naive Bayes -----------------------------------------------------------------------


def exact_scores(examples, labels, choices, classes, smoothing, query) -> list[Fraction]:
    """P(class) times the product of the smoothed P(value | class), for each class, as exact fractions."""
    scores = []
    for c in range(classes):
        mine = [example for example, label in zip(examples, labels) if label == c]
        score = Fraction(len(mine), len(examples)) if examples else Fraction(0)
        for f, value in enumerate(query):
            seen = sum(1 for example in mine if example[f] == value)
            denominator = len(mine) + smoothing * choices[f]
            score *= Fraction(seen + smoothing, denominator) if denominator > 0 else 0
        scores.append(score)
    return scores


@st.composite
def classification_problem(draw):
    choices = draw(st.lists(st.integers(2, 3), min_size=1, max_size=3))
    classes = draw(st.integers(2, 3))
    example = st.tuples(*[st.integers(0, k - 1) for k in choices]).map(list)
    examples = draw(st.lists(example, max_size=10))
    labels = [draw(st.integers(0, classes - 1)) for _ in examples]
    return choices, classes, examples, labels, draw(example), draw(st.integers(0, 2))


@settings(max_examples=200, deadline=None)
@given(problem=classification_problem())
def test_naive_bayes_agrees_with_exact_fractions(problem):
    choices, classes, examples, labels, query, smoothing = problem
    t = Tracer.none()
    layout = nb.Layout([], choices, smoothing)
    row_labels = ["all"]
    for f, k in enumerate(choices):
        layout.first_row.append(len(row_labels))
        row_labels.extend(f"{f}.{v}" for v in range(k))
    names = [f"class {c}" for c in range(classes)]
    counts = t.table("counts", row_labels, names)
    for example, label in zip(examples, labels):
        nb.learn(counts, layout, example, label)

    exact = exact_scores(examples, labels, choices, classes, smoothing, query)
    scores = [nb.log_score(counts, t, layout, query, c, names[c]) for c in range(classes)]
    for c in range(classes):
        if exact[c] == 0:
            assert scores[c] is None
        else:
            assert math.isclose(scores[c], math.log(exact[c]), rel_tol=1e-9, abs_tol=1e-9)

    shares = nb.probabilities(scores)
    answer = nb.classify(counts, t, layout, query, names)
    if sum(exact) == 0:
        assert answer == -1 and shares == [0.0] * classes
        return
    for c in range(classes):
        assert math.isclose(shares[c], float(exact[c] / sum(exact)), rel_tol=1e-9, abs_tol=1e-12)
    # The answer has the highest exact probability; where two are equal in exact arithmetic either may win.
    assert exact[answer] >= max(exact) * (1 - Fraction(1, 10**9))


def test_naive_bayes_presets_tell_the_story_in_the_lesson():
    weather = run_preset(nb, "naive-bayes", "weather")
    assert [e["value"] for e in weather if e["op"] == "var" and e["name"] == "answer"] == ["no", "yes"]
    # The classic numbers, with add-one smoothing: 9 days of play, 5 without, and "dull" never seen with "no".
    table = {}
    for e in weather:
        if e["op"] == "grid.set":
            table[(e["r"], e["c"])] = e["value"]
    assert (table[(0, 0)], table[(0, 1)]) == (9, 5) and table[(2, 1)] == 0

    bare = run_preset(nb, "naive-bayes", "zero-count")
    smoothed = run_preset(nb, "naive-bayes", "smoothed")
    assert preset("naive-bayes", "zero-count")["examples"] == preset("naive-bayes", "smoothed")["examples"]
    assert last_value(bare, "answer") == "spam" and last_value(bare, "log score for ham") == "ruled out by a zero"
    assert last_value(bare, "P(spam)") == 1.0
    assert last_value(smoothed, "answer") == "ham" and 0.5 < last_value(smoothed, "P(ham)") < 0.6

    # Fever is more than twice as likely with flu, yet there are three colds for every flu.
    prior = preset("naive-bayes", "prior-decides")
    events = run_preset(nb, "naive-bayes", "prior-decides")
    assert last_value(events, "answer") == "cold"
    colds = [e for e in prior["examples"] if e[2] == "cold"]
    flus = [e for e in prior["examples"] if e[2] == "flu"]
    assert len(colds) == 3 * len(flus)
    evidence = lambda rows: math.prod((sum(1 for r in rows if r[f] == prior["queries"][0][f]) + 1) / (len(rows) + 2) for f in range(2))
    assert evidence(flus) > 2 * evidence(colds)


# -- principal component analysis ------------------------------------------------------


def exact_covariance(positions):
    n = len(positions)
    mean_x = sum(x for x, _ in positions) / n
    mean_y = sum(y for _, y in positions) / n
    d = max(n - 1, 1)
    xx = sum((x - mean_x) ** 2 for x, _ in positions) / d
    xy = sum((x - mean_x) * (y - mean_y) for x, y in positions) / d
    yy = sum((y - mean_y) ** 2 for _, y in positions) / d
    return xx, xy, yy


def eigenvalues(xx, xy, yy):
    """Both eigenvalues of the symmetric matrix [[xx, xy], [xy, yy]], larger first, by the quadratic formula."""
    middle = (xx + yy) / 2
    spread = math.sqrt(((xx - yy) / 2) ** 2 + xy * xy)
    return middle + spread, middle - spread


def centred_plane(positions):
    t = Tracer.none()
    plane = t.plane("data", SQUARE)
    points = [plane.add(x, y) for x, y in positions]
    pca.centre(plane, points)
    return t, plane, points


@settings(max_examples=150, deadline=None)
@given(
    positions=st.lists(st.tuples(sixteenths, sixteenths), min_size=1, max_size=12),
    start=st.tuples(st.integers(-3, 3), st.integers(-3, 3)).filter(lambda v: v != (0, 0)),
    limit=st.integers(0, 30),
)
def test_power_iteration_never_loses_variance_and_stays_a_unit_vector(positions, start, limit):
    out = io.StringIO()
    t = Tracer(out)
    plane = t.plane("data", SQUARE)
    points = [plane.add(x, y) for x, y in positions]
    pca.centre(plane, points)
    assert abs(sum(plane.x(p) for p in points)) < 1e-9 and abs(sum(plane.y(p) for p in points)) < 1e-9
    xx, xy, yy = pca.covariance(plane, points)
    for mine, theirs in zip((xx, xy, yy), exact_covariance(positions)):
        assert math.isclose(mine, theirs, rel_tol=1e-9, abs_tol=1e-9)

    vx, vy = pca.first_component(plane, t, xx, xy, yy, float(start[0]), float(start[1]), limit, 0.001)
    assert math.isclose(vx * vx + vy * vy, 1.0, rel_tol=1e-12)
    largest, _ = eigenvalues(xx, xy, yy)
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    along = [e["value"] for e in events if e["op"] == "var" and e["name"] == "variance along it"]
    assert all(later >= earlier - 1e-9 * max(1.0, earlier) for earlier, later in zip(along, along[1:]))
    assert along[-1] <= largest + 1e-9 * max(1.0, largest)
    assert math.isclose(along[-1], pca.variance_along(xx, xy, yy, vx, vy), rel_tol=1e-12, abs_tol=1e-12)

    # Projecting leaves every point on the line through the origin, at its foot of the perpendicular.
    before = [(plane.x(p), plane.y(p)) for p in points]
    scores = pca.project(plane, points, vx, vy)
    for (x, y), score, p in zip(before, scores, points):
        assert abs(plane.x(p) * vy - plane.y(p) * vx) < 1e-9
        assert abs((x - plane.x(p)) * vx + (y - plane.y(p)) * vy) < 1e-9
        assert math.isclose(score, x * vx + y * vy, abs_tol=1e-12)
    # The variance of the scores is the variance along the direction.
    spread = sum(score * score for score in scores) / max(len(points) - 1, 1)
    assert math.isclose(spread, along[-1], rel_tol=1e-9, abs_tol=1e-9)


@settings(max_examples=150, deadline=None)
@given(
    positions=st.lists(st.tuples(sixteenths, sixteenths), min_size=3, max_size=12),
    start=st.tuples(st.integers(-3, 3), st.integers(-3, 3)).filter(lambda v: v != (0, 0)),
)
def test_power_iteration_finds_the_largest_eigenvalue_when_there_is_a_clear_one(positions, start):
    t, plane, points = centred_plane(positions)
    xx, xy, yy = pca.covariance(plane, points)
    largest, smaller = eigenvalues(xx, xy, yy)
    assume(largest > 1e-3 and smaller < 0.9 * largest)
    # The true direction, from (C - smaller·I): its columns are multiples of the first eigenvector.
    ux, uy = (xx - smaller, xy) if abs(xx - smaller) >= abs(yy - smaller) else (xy, yy - smaller)
    length = math.hypot(ux, uy)
    ux, uy = ux / length, uy / length
    length = math.hypot(*start)
    assume(abs(start[0] * ux + start[1] * uy) / length > 0.05)  # not started at right angles to the answer

    vx, vy = pca.first_component(plane, t, xx, xy, yy, float(start[0]), float(start[1]), 2000, 1e-12)
    assert math.isclose(pca.variance_along(xx, xy, yy, vx, vy), largest, rel_tol=1e-9)
    assert abs(vx * uy - vy * ux) < 1e-6


def test_power_iteration_started_on_the_minor_axis_never_leaves_it():
    # An exactly axis-aligned cloud and a start along the short axis: the matrix only ever rescales the vector.
    positions = [(-1.0, -2.0), (1.0, -2.0), (-1.0, 2.0), (1.0, 2.0), (0.0, 3.0), (0.0, -3.0)]
    t, plane, points = centred_plane(positions)
    xx, xy, yy = pca.covariance(plane, points)
    assert xy == 0.0 and yy > xx
    assert pca.first_component(plane, t, xx, xy, yy, 1.0, 0.0, 50, 0.001) == (1.0, 0.0)


def test_pca_presets_tell_the_story_in_the_lesson():
    def story(name):
        events = run_preset(pca, "principal-component-analysis", name)
        iterations = last_value(events, "iteration")
        return events, iterations, last_value(events, "share of variance kept")

    events, iterations, share = story("diagonal")
    assert iterations == 4 and share > 0.95
    events, iterations, share = story("round")
    assert iterations == 25 and 0.55 < share < 0.65
    assert iterations < preset("principal-component-analysis", "round")["max_iterations"]
    events, iterations, share = story("upright")
    assert iterations == 6 and share > 0.9
    # It starts along x, where the upright cloud has least variance, and ends within a few degrees of the y axis.
    first, last = [e["points"][1] for e in events if e["op"] == "plane.path"][:: len([e for e in events if e["op"] == "plane.path"]) - 1]
    assert first[1] == 0.0 and abs(last[0]) < 0.1 * abs(last[1])
    for name in ("diagonal", "round", "upright"):
        for e in run_preset(pca, "principal-component-analysis", name):
            if e["op"] in ("plane.add", "plane.move"):
                assert -6 <= e["x"] <= 6 and -6 <= e["y"] <= 6


# -- convolution -----------------------------------------------------------------------


def reference_convolution(image, kernel, stride, padding):
    """Pad the image with zeros for real, then take each window as a slice."""
    size = len(kernel)
    width = len(image[0]) + 2 * padding
    padded = [[0] * width for _ in range(padding)] + [[0] * padding + row + [0] * padding for row in image] + [[0] * width for _ in range(padding)]
    out = []
    for top in range(0, len(padded) - size + 1, stride):
        out.append([
            sum(padded[top + u][left + v] * kernel[u][v] for u in range(size) for v in range(size))
            for left in range(0, width - size + 1, stride)
        ])
    return out


@st.composite
def convolution_problem(draw):
    size = draw(st.integers(1, 3))
    padding = draw(st.integers(0, 2))
    rows = draw(st.integers(max(1, size - 2 * padding), 6))
    cols = draw(st.integers(max(1, size - 2 * padding), 6))
    image = draw(st.lists(st.lists(st.integers(-9, 9), min_size=cols, max_size=cols), min_size=rows, max_size=rows))
    kernel = draw(st.lists(st.lists(st.integers(-3, 3), min_size=size, max_size=size), min_size=size, max_size=size))
    return image, kernel, draw(st.integers(1, 3)), padding, draw(st.integers(0, 4))


def table(values):
    return {"values": values, "row_labels": [str(r) for r in range(len(values))], "col_labels": [str(c) for c in range(len(values[0]))]}


@settings(max_examples=200, deadline=None)
@given(problem=convolution_problem())
def test_convolution_agrees_with_slicing_a_padded_image(problem):
    image, kernel, stride, padding, shown = problem
    events = run_events(conv, {"image": table(image), "kernel": table(kernel), "stride": stride, "padding": padding, "shown": shown})
    expected = reference_convolution(image, kernel, stride, padding)
    made = next(e for e in events if e["op"] == "grid.new" and e["id"] == "output")
    assert (made["rows"], made["cols"]) == (len(expected), len(expected[0]))

    # Replay the trace: when an output cell is written, the marked cells are exactly its window's part of the image.
    active = set()
    written = []
    size = len(kernel)
    for e in events:
        if e["op"] == "grid.mark" and e["id"] == "image":
            assert ((e["r"], e["c"]) in active) == (e["state"] == "idle")  # never a mark that changes nothing
            (active.add if e["state"] == "active" else active.discard)((e["r"], e["c"]))
        if e["op"] == "grid.set" and e["id"] == "output":
            top, left = e["r"] * stride - padding, e["c"] * stride - padding
            window = {(top + u, left + v) for u in range(size) for v in range(size)}
            assert active == {(r, c) for r, c in window if 0 <= r < len(image) and 0 <= c < len(image[0])}
            assert e["value"] == expected[e["r"]][e["c"]]
            written.append((e["r"], e["c"]))
    assert written == [(r, c) for r in range(len(expected)) for c in range(len(expected[0]))]
    assert not active

    # Only the first `shown` windows have their products recorded.
    products = sum(1 for e in events if e["op"] == "grid.get" and e["id"] == "kernel")
    cells = lambda r, c: sum(
        1 for u in range(size) for v in range(size)
        if 0 <= r * stride - padding + u < len(image) and 0 <= c * stride - padding + v < len(image[0])
    )
    assert products == sum(cells(r, c) for r, c in written[:shown])


def test_convolution_presets_tell_the_story_in_the_lesson():
    def output(name):
        rows: dict[int, list[int]] = {}
        for e in run_preset(conv, "convolution", name):
            if e["op"] == "grid.set" and e["id"] == "output":
                rows.setdefault(e["r"], []).append(e["value"])
        return list(rows.values())

    # The detector answers only where its window straddles the edge, and follows the edge's one-column jog.
    assert output("vertical-edge") == [[0, 12, 18, 6], [0, 6, 18, 12], [0, 6, 18, 12], [0, 12, 18, 6]]
    # Every window that covers the bright pixel gets all of it; where both pixels are covered they add.
    assert output("blur") == [[9, 9, 9, 0], [9, 9, 9, 0], [9, 9, 15, 6], [0, 0, 6, 6]]
    assert output("stride-two") == [[0, 0, 0], [0, 18, 24], [24, 6, 0]]
    padded = output("padded")
    assert len(padded) == 5 and all(len(row) == 5 for row in padded)
    assert padded[2][2] == 0 and padded[1][1] == 10 and padded[0][0] == 2


# -- DBSCAN ----------------------------------------------------------------------------


def run_dbscan(positions, eps, min_points):
    t = Tracer.none()
    plane = t.plane("data", SQUARE)
    points = [plane.add(x, y) for x, y in positions]
    search = db.Dbscan(plane, t.queue("to visit"), t, points, eps, min_points)
    return search.cluster(), search.core


def within(a, b, eps) -> bool:
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 <= eps * eps


@settings(max_examples=200, deadline=None)
@given(
    positions=st.lists(st.tuples(halves, halves), min_size=1, max_size=16),
    eps=st.sampled_from([0.5, 1.0, 1.5, 2.5]),
    min_points=st.integers(1, 5),
)
def test_dbscan_matches_the_definition(positions, eps, min_points):
    labels, core = run_dbscan(positions, eps, min_points)
    n = len(positions)
    near = [[q for q in range(n) if within(positions[p], positions[q], eps)] for p in range(n)]
    assert core == [len(near[p]) >= min_points for p in range(n)]

    # Core points within eps of each other are in one cluster: the clusters of core points are
    # the connected components of that relation, found here by merging until nothing changes.
    component = list(range(n))
    changed = True
    while changed:
        changed = False
        for p in range(n):
            for q in near[p]:
                if core[p] and core[q] and component[p] != component[q]:
                    component[p] = component[q] = min(component[p], component[q])
                    changed = True
    cores = [p for p in range(n) if core[p]]
    for p in cores:
        assert labels[p] >= 0
        for q in cores:
            assert (labels[p] == labels[q]) == (component[p] == component[q])
    # Clusters are numbered in the order their first core point appears in the input.
    firsts = []
    for p in cores:
        if labels[p] not in firsts:
            firsts.append(labels[p])
    assert firsts == list(range(len(firsts)))

    for p in range(n):
        if core[p]:
            continue
        reachable = {labels[q] for q in near[p] if core[q]}
        if reachable:
            assert labels[p] in reachable  # a border point: it joins one of the clusters that reach it
        else:
            assert labels[p] == db.NOISE


def test_dbscan_presets_tell_the_story_in_the_lesson():
    def story(name):
        input = preset("dbscan", name)
        events = run_preset(db, "dbscan", name)
        groups: dict[int, int] = {}
        state: dict[int, str] = {}
        for e in events:
            if e["op"] == "plane.group":
                groups[e["point"]] = e["group"]
            if e["op"] == "plane.mark":
                for p in e["points"]:
                    state[p] = e["state"]
        circles = {e["name"] for e in events if e["op"] == "plane.path" and e["points"]} - {
            e["name"] for e in events if e["op"] == "plane.path" and not e["points"]
        }
        return input, events, groups, state, circles

    input, events, groups, state, circles = story("two-blobs")
    assert (last_value(events, "clusters"), last_value(events, "core points")) == (2, 15)
    assert (last_value(events, "border points"), last_value(events, "noise points")) == (4, 3)
    assert len(circles) == 15  # one circle stays around each core point
    assert sorted(p for p, s in state.items() if s == "rejected") == [3, 10, 19]
    # Point 0 is examined first and ruled out, and only later claimed by the cluster that reaches it.
    marks = [e["state"] for e in events if e["op"] == "plane.mark" and e["points"] == [0]]
    assert marks == ["rejected", "idle"] and groups[0] == 0
    assert all(s in ("idle", "rejected") for s in state.values())

    input, events, groups, state, circles = story("ring")
    assert last_value(events, "clusters") == 2 and last_value(events, "noise points") == 0
    centre_distance = lambda p: math.hypot(input["points"][p][0] - 5, input["points"][p][1] - 5)
    inner = {groups[p] for p in groups if centre_distance(p) < 1.5}
    outer = {groups[p] for p in groups if centre_distance(p) > 2.5}
    assert len(inner) == 1 and len(outer) == 1 and inner != outer
    # The two clusters share a centre, so nearest-centroid assignment could not tell them apart.
    for group in (inner.pop(), outer.pop()):
        members = [input["points"][p] for p in groups if groups[p] == group]
        assert math.hypot(sum(x for x, _ in members) / len(members) - 5, sum(y for _, y in members) / len(members) - 5) < 0.3

    input, events, groups, state, circles = story("eps-too-small")
    assert input["points"] == preset("dbscan", "two-blobs")["points"]
    assert not groups and not circles and last_value(events, "noise points") == len(input["points"])
