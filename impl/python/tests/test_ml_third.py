"""Support vector machine, random forest, recurrent network, self-attention and the simplex method, each checked against an independent computation."""

import io
import json
import math
from collections import Counter
from fractions import Fraction
from itertools import combinations, pairwise
from pathlib import Path

from hypothesis import assume, given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.machine_learning import random_forest as rf
from topics.machine_learning import recurrent_network as rnn
from topics.machine_learning import self_attention as att
from topics.machine_learning import support_vector_machine as svm
from topics.optimization import simplex_method as lp

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
SQUARE = {"x_min": -5, "x_max": 5, "y_min": -5, "y_max": 5}

# Coordinates on a lattice of halves: repeated values, ties between splits and coincident points are common.
halves = st.integers(-8, 8).map(lambda v: v / 2)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def run_preset(module, topic: str, name: str) -> list[dict]:
    return run_events(module, preset(topic, name))


def values_of(events: list[dict], name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


def notes(events: list[dict]) -> list[str]:
    return [e["text"] for e in events if e["op"] == "note"]


def test_every_preset_is_short_enough_to_watch():
    modules = {
        "machine-learning/support-vector-machine": svm,
        "machine-learning/random-forest": rf,
        "machine-learning/recurrent-network": rnn,
        "machine-learning/self-attention": att,
        "optimization/simplex-method": lp,
    }
    for topic, module in modules.items():
        listed = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]
        assert 3 <= len(listed) <= 4
        for entry in listed:
            assert 30 <= len(run_preset(module, topic, entry["id"])) <= 500, (topic, entry["id"])


# -- support vector machine --------------------------------------------------------------


def train_machine(labelled, c, max_steps):
    t = Tracer.none()
    plane = t.plane("data", SQUARE)
    points = [plane.add(x, y) for x, y, _ in labelled]
    alphas = t.table("alpha", ["alpha"], [str(k) for k in range(len(points))])
    machine = svm.Machine(plane, alphas, t, points, [1 if label == 1 else -1 for _, _, label in labelled], c)
    return machine, machine.train(max_steps)


@settings(max_examples=150, deadline=None)
@given(
    labelled=st.lists(st.tuples(halves, halves, st.integers(0, 1)), min_size=2, max_size=12),
    c=st.sampled_from([0.1, 0.5, 1.0, 10.0, 100.0]),
)
def test_svm_stays_feasible_and_its_duality_gap_is_bounded_by_the_tolerance(labelled, c):
    assume(len({label for _, _, label in labelled}) == 2)
    machine, converged = train_machine(labelled, c, 2000)
    assume(converged)
    signs = [1 if label == 1 else -1 for _, _, label in labelled]
    alpha = machine.alpha

    # The dual constraints: every multiplier in [0, C], and the multipliers balance between the classes.
    assert all(0.0 <= a <= c for a in alpha)
    assert abs(sum(a * y for a, y in zip(alpha, signs))) < 1e-9 * max(1.0, c)

    # w is the weighted sum of the points.
    w1 = sum(a * y * x for a, y, (x, _, _) in zip(alpha, signs, labelled))
    w2 = sum(a * y * p for a, y, (_, p, _) in zip(alpha, signs, labelled))
    assert abs(machine.w1 - w1) < 1e-9 * max(1.0, c) and abs(machine.w2 - w2) < 1e-9 * max(1.0, c)

    # With no pair breaking the conditions by more than TOLERANCE, each point's term of the
    # gap between primal and dual is at most (C + alpha_k)·TOLERANCE/2.
    square = w1 * w1 + w2 * w2
    margins = [y * (w1 * x + w2 * p + machine.b) for y, (x, p, _) in zip(signs, labelled)]
    primal = 0.5 * square + c * sum(max(0.0, 1.0 - m) for m in margins)
    dual = sum(alpha) - 0.5 * square
    assert primal - dual >= -1e-7 * max(1.0, c)
    assert primal - dual <= (len(labelled) * c + sum(alpha)) * svm.TOLERANCE / 2 + 1e-7 * max(1.0, c)


@settings(max_examples=60, deadline=None)
@given(labelled=st.lists(st.tuples(halves, halves, st.integers(0, 1)), min_size=2, max_size=10))
def test_svm_with_large_c_separates_separable_points_with_a_margin_of_one(labelled):
    # Make the classes separable by the line x = y: class 1 above it, class 0 at least one below.
    labelled = [(x, y + 1.0, 1) if label == 1 and y + 1.0 > x else (x, x - 1.0, 0) for x, y, label in labelled]
    assume(len({label for _, _, label in labelled}) == 2)
    machine, converged = train_machine(labelled, 1000.0, 2000)
    assume(converged)
    for x, y, label in labelled:
        sign = 1 if label == 1 else -1
        assert sign * (machine.w1 * x + machine.w2 * y + machine.b) >= 1.0 - svm.TOLERANCE


def test_svm_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/support-vector-machine"

    def boundary(name):
        events = run_preset(svm, topic, name)
        return events, [e["points"] for e in events if e["op"] == "plane.path" and e["name"] == "boundary"][-1]

    separable, line_separable = boundary("separable")
    soft, line_soft = boundary("outlier-soft")
    hard, line_hard = boundary("outlier-hard")
    # A small C gives up on the outlier and keeps the line it had without it; a large C bends round it.
    assert all(abs(p - q) < 0.01 for a, b in zip(line_separable, line_soft) for p, q in zip(a, b))  # equal up to the tolerance
    assert any(abs(p - q) > 0.5 for a, b in zip(line_separable, line_hard) for p, q in zip(a, b))
    assert values_of(soft, "training errors")[-1] == 1
    assert values_of(hard, "training errors")[-1] == 0
    assert values_of(separable, "training errors")[-1] == 0
    overlapping = run_preset(svm, topic, "overlapping")
    assert values_of(overlapping, "training errors")[-1] > 0


# -- random forest -----------------------------------------------------------------------


def exact_gini(labels) -> Fraction:
    counts = Counter(labels)
    return 1 - sum(Fraction(count, len(labels)) ** 2 for count in counts.values())


def split_impurity(members, axis, threshold) -> Fraction:
    below = [m[2] for m in members if m[axis] < threshold]
    above = [m[2] for m in members if m[axis] >= threshold]
    return (len(below) * exact_gini(below) + len(above) * exact_gini(above)) / len(members)


def check_tree(forest, node, members, depth, max_depth, prng) -> None:
    """Check a tree node by node against the definition, replaying the forest's random draws in the same order."""
    rule = forest.rules[node.id]
    counts = Counter(m[2] for m in members)
    top = max(counts.values())
    assert rule.prediction == min(label for label, count in counts.items() if count == top)
    if len(counts) == 1 or depth >= max_depth:
        assert rule.axis == -1
        return
    axis = prng.next_int(2)
    values = sorted({m[axis] for m in members})
    if len(values) == 1:
        assert rule.axis == -1  # the drawn feature cannot separate these points
        return
    assert rule.axis == axis
    best = min(split_impurity(members, axis, (low + high) / 2) for low, high in pairwise(values))
    assert abs(float(split_impurity(members, axis, rule.threshold)) - float(best)) < 1e-12
    check_tree(forest, node.left, [m for m in members if m[axis] < rule.threshold], depth + 1, max_depth, prng)
    check_tree(forest, node.right, [m for m in members if m[axis] >= rule.threshold], depth + 1, max_depth, prng)


def predict(forest, node, x, y) -> int:
    while forest.rules[node.id].axis >= 0:
        rule = forest.rules[node.id]
        node = node.left if (x if rule.axis == 0 else y) < rule.threshold else node.right
    return forest.rules[node.id].prediction


def plurality(labels) -> int:
    counts = Counter(labels)
    top = max(counts.values())
    return min(label for label, count in counts.items() if count == top)


@settings(max_examples=150, deadline=None)
@given(
    labelled=st.lists(st.tuples(halves, halves, st.integers(0, 2)), min_size=1, max_size=12),
    trees=st.integers(1, 5),
    max_depth=st.integers(0, 3),
    seed=st.integers(0, 10000),
    queries=st.lists(st.tuples(halves, halves), min_size=1, max_size=3),
)
def test_random_forest_grows_bootstrap_trees_and_takes_the_majority_vote(labelled, trees, max_depth, seed, queries):
    lowest = min(label for _, _, label in labelled)
    labelled = [(x, y, label - lowest) for x, y, label in labelled]
    input = {"plane": SQUARE, "points": [list(p) for p in labelled], "trees": trees, "max_depth": max_depth, "seed": seed,
             "queries": [list(q) for q in queries]}

    # Grow the same forest untraced, keeping hold of it.
    t = Tracer.none()
    plane = t.plane("data", SQUARE)
    points = [plane.add(x, y) for x, y, _ in labelled]
    nodes = t.nodes("forest", "tree")
    forest = rf.Forest(plane, nodes, t, points, [label for _, _, label in labelled], max_depth, Prng(seed))
    vote = nodes.create(trees, "vote")
    forest.rules.append(rf.Rule(-1, 0.0, 0))
    whole = rf.Box(-5.0, 5.0, -5.0, 5.0)
    drawn = [forest.plant(vote, whole) for _ in range(trees)]

    # Replay the draws: n bootstrap indices for each tree, then one feature per node that may split.
    prng = Prng(seed)
    for k in range(trees):
        sample = [prng.next_int(len(labelled)) for _ in range(len(labelled))]
        assert drawn[k] == [i in sample for i in range(len(labelled))]
        check_tree(forest, forest.roots[k], [labelled[i] for i in sample], 0, max_depth, prng)

    events = run_events(rf, input)
    # Each query is answered by the plurality of the trees' votes.
    answers = [e["group"] for e in events if e["op"] == "plane.group"][-len(queries):]
    for (x, y), answer in zip(queries, answers):
        assert answer == plurality([predict(forest, root, x, y) for root in forest.roots])
    # Out-of-bag error: each point judged only by the trees that did not see it.
    wrong = judged = 0
    for i, (x, y, label) in enumerate(labelled):
        ballot = [predict(forest, forest.roots[k], x, y) for k in range(trees) if not drawn[k][i]]
        if ballot:
            judged += 1
            wrong += plurality(ballot) != label
    assert values_of(events, "out-of-bag errors")[-1] == f"{wrong} of {judged}"


def test_random_forest_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/random-forest"
    noisy = run_preset(rf, topic, "noisy")
    votes = [e["value"] for e in noisy if e["op"] == "grid.set" and e["id"] == "votes"]
    trees = preset(topic, "noisy")["trees"]
    # The trees disagree, and the forest goes with the majority.
    assert len(set(votes[:trees])) == 2
    assert votes[trees] == Counter(votes[:trees]).most_common(1)[0][0]
    one = run_preset(rf, topic, "one-tree")
    assert sum(1 for e in one if e["op"] == "nodes.add" and "<" in e["label"]) >= 1
    assert values_of(one, "tree") == [1]


# -- recurrent network -------------------------------------------------------------------


def parameters(network) -> list[float]:
    values = list(network.input_weights) + [w for row in network.recurrent_weights for w in row]
    return values + list(network.hidden_biases) + list(network.output_weights) + [network.output_bias]


def set_parameters(network, values) -> None:
    hidden = len(network.hidden_biases)
    values = list(values)
    network.input_weights = values[:hidden]
    network.recurrent_weights = [values[hidden + j * hidden: hidden + (j + 1) * hidden] for j in range(hidden)]
    rest = values[hidden + hidden * hidden:]
    network.hidden_biases = rest[:hidden]
    network.output_weights = rest[hidden: 2 * hidden]
    network.output_bias = rest[2 * hidden]


def truncated_loss(network, xs, targets, chunk, starts) -> float:
    """The loss as truncated backpropagation sees it: each chunk starts from the state `starts` holds, as a constant."""
    total = 0.0
    for begin in range(0, len(xs), chunk):
        state = starts[begin]
        for t in range(begin, min(begin + chunk, len(xs))):
            state = network.step(xs[t], state)
            difference = network.output(state) - targets[t]
            total += 0.5 * difference * difference
    return total / len(xs)


@settings(max_examples=80, deadline=None)
@given(
    xs=st.lists(st.sampled_from([-1.0, 1.0]), min_size=1, max_size=6),
    data=st.data(),
    hidden=st.integers(1, 3),
    seed=st.integers(0, 10000),
)
def test_rnn_update_follows_the_gradient_measured_by_finite_differences(xs, data, hidden, seed):
    targets = data.draw(st.lists(st.integers(-10, 10).map(lambda v: v / 10), min_size=len(xs), max_size=len(xs)))
    chunk = data.draw(st.integers(1, len(xs) + 1))
    rate = 0.5
    t = Tracer.none()
    spec = {"values": [xs, targets, [None] * len(xs), [None] * len(xs)], "row_labels": ["input", "target", "output", "error"],
            "col_labels": [str(k + 1) for k in range(len(xs))]}
    sequence = t.grid("sequence", spec)
    states = t.table("hidden state", [str(j) for j in range(hidden)], [str(k) for k in range(len(xs) + 1)])
    view = t.net("network", [1 + hidden, hidden, 1])
    network = rnn.Network(hidden, Prng(seed))
    trainer = rnn.Trainer(network, view, sequence, states)

    before = parameters(network)
    # The states each chunk starts from, with the weights before the update.
    starts = [[0.0] * hidden]
    for x in xs:
        starts.append(network.step(x, starts[-1]))
    history, outputs = trainer.forward()
    assert all(abs(a - b) < 1e-12 for row, expected in zip(history, starts) for a, b in zip(row, expected))
    assert abs(sum(0.5 * (o - y) ** 2 for o, y in zip(outputs, targets)) / len(xs) - rnn.loss(network, xs, targets)) < 1e-12

    trainer.backward(history, outputs, targets, rate, chunk)
    after = parameters(network)

    probe = rnn.Network(hidden, Prng(seed))
    h = 1e-6
    for k in range(len(before)):
        shifted = list(before)
        shifted[k] = before[k] + h
        set_parameters(probe, shifted)
        up = truncated_loss(probe, xs, targets, chunk, starts)
        shifted[k] = before[k] - h
        set_parameters(probe, shifted)
        down = truncated_loss(probe, xs, targets, chunk, starts)
        slope = (up - down) / (2 * h)
        assert abs((before[k] - after[k]) / rate - slope) < 1e-6, k


def test_rnn_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/recurrent-network"

    def final_loss(name):
        events = run_preset(rnn, topic, name)
        return [e["y"] for e in events if e["op"] == "plot.add"][-1]

    assert final_loss("echo") < 0.01
    assert final_loss("two-back") < 0.01
    # Cutting the blame off too early leaves the network unable to learn the delay.
    assert final_loss("two-back-truncated") > 0.1
    assert final_loss("no-memory") > 0.1


# -- self-attention ----------------------------------------------------------------------


vector = st.lists(st.integers(-6, 6).map(lambda v: v / 2), min_size=4, max_size=4)


@settings(max_examples=150, deadline=None)
@given(data=st.data(), count=st.integers(1, 6), causal=st.booleans())
def test_attention_matches_the_softmax_formula(data, count, causal):
    rows = [data.draw(st.lists(vector, min_size=count, max_size=count)) for _ in range(3)]
    tokens = ["t" + str(k) for k in range(count)]

    def spec(values):
        return {"values": values, "row_labels": tokens, "col_labels": ["1", "2", "3", "4"]}

    input = {"queries": spec(rows[0]), "keys": spec(rows[1]), "values": spec(rows[2]), "causal": causal}
    events = run_events(att, input)
    written = {}
    for e in events:
        if e["op"] == "grid.set":
            written[(e["id"], e["r"], e["c"])] = e["value"]

    q, k, v = rows
    for i in range(count):
        seen = i + 1 if causal else count
        scores = [sum(a * b for a, b in zip(q[i], k[j])) / math.sqrt(4) for j in range(seen)]
        raised = [math.exp(s - max(scores)) for s in scores]
        weights = [r / sum(raised) for r in raised]
        assert abs(sum(written[("weights", i, j)] for j in range(seen)) - 1.0) < 1e-12
        for j in range(count):
            if j < seen:
                assert abs(written[("scores", i, j)] - scores[j]) < 1e-12
                assert abs(written[("weights", i, j)] - weights[j]) < 1e-12
            else:
                assert ("weights", i, j) not in written and ("scores", i, j) not in written  # masked: never filled
        for c in range(4):
            expected = sum(weights[j] * v[j][c] for j in range(seen))
            assert abs(written[("output", i, c)] - expected) < 1e-12


def test_attention_presets_tell_the_story_in_the_lesson():
    topic = "machine-learning/self-attention"

    def largest_weights(name):
        events = run_preset(att, topic, name)
        weights = {}
        for e in events:
            if e["op"] == "grid.set" and e["id"] == "weights":
                weights[(e["r"], e["c"])] = e["value"]
        rows = 1 + max(r for r, _ in weights)
        return [max(value for (r, _), value in weights.items() if r == row) for row in range(rows)], weights

    sharp, _ = largest_weights("sharp")
    diffuse, _ = largest_weights("diffuse")
    assert min(sharp) > 0.5 and max(diffuse) < 0.5
    _, repeated = largest_weights("repeated-word")
    assert all(abs(repeated[(0, c)] - repeated[(3, c)]) < 1e-12 for c in range(5))  # the same word attends the same way


# -- simplex method ----------------------------------------------------------------------


def solve_by_vertices(objective, constraints):
    """The best value over every corner of the feasible region, in exact arithmetic, or None if it is unbounded."""
    rows = [(Fraction(a), Fraction(b), Fraction(r)) for a, b, r in constraints] + [(Fraction(-1), Fraction(0), Fraction(0)),
                                                                                    (Fraction(0), Fraction(-1), Fraction(0))]
    c1, c2 = Fraction(objective[0]), Fraction(objective[1])
    # Unbounded when some direction d keeps every constraint (A·d <= 0, d >= 0) and improves the objective.
    # The directions that keep them form a cone whose edges are among these.
    directions = [(Fraction(1), Fraction(0)), (Fraction(0), Fraction(1))]
    for a, b, _ in rows:
        directions += [(b, -a), (-b, a)]
    for dx, dy in directions:
        if all(a * dx + b * dy <= 0 for a, b, _ in rows) and c1 * dx + c2 * dy > 0:
            return None
    best = None
    for (a1, b1, r1), (a2, b2, r2) in combinations(rows, 2):
        det = a1 * b2 - a2 * b1
        if det == 0:
            continue
        x = (r1 * b2 - r2 * b1) / det
        y = (a1 * r2 - a2 * r1) / det
        if all(a * x + b * y <= r for a, b, r in rows):
            value = c1 * x + c2 * y
            best = value if best is None else max(best, value)
    return best


coefficient = st.integers(-3, 3)


@settings(max_examples=200, deadline=None)
@given(
    constraints=st.lists(st.tuples(coefficient, coefficient, st.integers(0, 9)).filter(lambda r: r[:2] != (0, 0)), min_size=1, max_size=4),
    objective=st.tuples(coefficient, coefficient).filter(lambda c: c != (0, 0)),
)
def test_simplex_reaches_the_best_corner_or_finds_the_problem_unbounded(constraints, objective):
    input = {"plane": {"x_min": -0.5, "x_max": 8, "y_min": -0.5, "y_max": 8}, "objective": list(objective),
             "constraints": [list(r) for r in constraints], "max_pivots": 30}
    events = run_events(lp, input)
    said = notes(events)
    assume(not any(text.startswith("Stopped") for text in said))  # Dantzig's rule can cycle on degenerate corners
    best = solve_by_vertices(objective, constraints)
    edges = [e for e in events if e["op"] == "plane.path" and e["name"] == "unbounded edge"]
    if best is None:
        assert len(edges) == 1 and "without bound" in said[-1]
    else:
        assert not edges and "optimal" in said[-1]
        assert abs(values_of(events, "z")[-1] - float(best)) < 1e-9

    # Every corner the walk visits is a corner of the feasible region, and no step makes the objective worse.
    corners = [(0.0, 0.0)] + [(e["x"], e["y"]) for e in events if e["op"] == "plane.move"]
    for x, y in corners:
        assert x >= -1e-9 and y >= -1e-9
        assert all(a * x + b * y <= r + 1e-9 for a, b, r in constraints)
    values = [objective[0] * x + objective[1] * y for x, y in corners]
    assert all(later >= earlier - 1e-9 for earlier, later in pairwise(values))
    shown = values_of(events, "z")
    assert len(shown) == len(values) and all(abs(z - value) < 1e-9 for z, value in zip(shown, values))


@given(a=st.integers(-9, 9), b=st.integers(-9, 9), rhs=st.integers(0, 99))
def test_describe_writes_a_constraint_the_way_a_person_would(a, b, rhs):
    assume((a, b) != (0, 0))
    text = lp.describe(float(a), float(b), float(rhs))
    left, right = text.split(" <= ")
    assert right == str(rhs)
    # Reading it back gives the coefficients.
    terms = left.replace(" - ", " + -").split(" + ")
    read = {"x": 0, "y": 0}
    for term in terms:
        name = term[-1]
        number = term[:-1]
        read[name] = int(number) if number not in ("", "-") else (-1 if number == "-" else 1)
    assert (read["x"], read["y"]) == (a, b)


def test_simplex_presets_tell_the_story_in_the_lesson():
    topic = "optimization/simplex-method"

    def walk(name):
        events = run_preset(lp, topic, name)
        return events, [(e["x"], e["y"]) for e in events if e["op"] == "plane.move"]

    optimum, route = walk("optimum")
    assert route == [(3.0, 0.0), (3.0, 1.0)] and values_of(optimum, "z")[-1] == 11.0
    long_way, route = walk("long-way-round")
    assert len(route) == 3 and values_of(long_way, "z")[-1] == 24.0
    degenerate, route = walk("degenerate")
    assert route[0] == (0.0, 0.0) and values_of(degenerate, "z")[-1] == 6.0  # the first pivot goes nowhere
    unbounded, route = walk("unbounded")
    assert route == [(2.0, 0.0)] and any(e["op"] == "plane.path" and e["name"] == "unbounded edge" for e in unbounded)
