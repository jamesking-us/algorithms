"""Linear discriminant analysis, Apriori, isolation forest, spectral clustering, matrix factorization,
Baum-Welch and the GRU, each checked against an independent computation."""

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
from topics.machine_learning import apriori as ap
from topics.machine_learning import baum_welch as bw
from topics.machine_learning import gru
from topics.machine_learning import isolation_forest as iso
from topics.machine_learning import linear_discriminant_analysis as lda
from topics.machine_learning import matrix_factorization as mf
from topics.machine_learning import spectral_clustering as sc

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
MODULES = {
    "machine-learning/linear-discriminant-analysis": lda,
    "machine-learning/apriori": ap,
    "machine-learning/isolation-forest": iso,
    "machine-learning/spectral-clustering": sc,
    "machine-learning/matrix-factorization": mf,
    "machine-learning/baum-welch": bw,
    "machine-learning/gru": gru,
}

seeds = st.integers(0, 2**32)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def run_events(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def generated(topic: str, seed: int) -> dict:
    return GENERATORS[topic](Prng(seed))


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


def table_values(events: list[dict], id: str) -> dict[tuple[int, int], float]:
    cells = {}
    for e in events:
        if e["op"] == "grid.new" and e["id"] == id and e.get("values"):
            for r, row in enumerate(e["values"]):
                for c, v in enumerate(row):
                    if v is not None:
                        cells[(r, c)] = v
        if e["op"] == "grid.set" and e["id"] == id:
            cells[(e["r"], e["c"])] = e["value"]
    return cells


def test_every_preset_is_short_enough_to_watch():
    for topic, module in MODULES.items():
        listed = json.loads((CATALOG / topic / "topic.json").read_text(encoding="utf-8"))["inputs"]
        assert 3 <= len(listed) <= 4, topic
        for entry in listed:
            assert 30 <= len(run_events(module, preset(topic, entry["id"]))) <= 500, (topic, entry["id"])


def test_generators_produce_runnable_inputs():
    for topic, module in MODULES.items():
        for seed in range(30):
            run_events(module, generated(topic, seed))


# -- linear discriminant analysis ---------------------------------------------------------


def fisher_criterion(classes: list[np.ndarray], w: np.ndarray) -> float:
    """(difference of projected means)^2 / (sum of projected within-class spreads)."""
    projected = [c @ w for c in classes]
    between = (projected[1].mean() - projected[0].mean()) ** 2
    within = sum(((p - p.mean()) ** 2).sum() for p in projected)
    return between / within


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_lda_direction_maximises_fishers_criterion(seed):
    input = generated("machine-learning/linear-discriminant-analysis", seed)
    classes = [np.array(c, dtype=float) for c in input["classes"]]
    scatter = sum((c - c.mean(axis=0)).T @ (c - c.mean(axis=0)) for c in classes)
    assume(np.linalg.det(scatter) > 1e-6)
    diff = classes[1].mean(axis=0) - classes[0].mean(axis=0)
    assume(np.linalg.norm(diff) > 1e-6)
    t = Tracer.none()
    plane = t.plane("data", input["plane"])
    points, labels = [], []
    for k in range(2):
        for x, y in input["classes"][k]:
            points.append(plane.add(float(x), float(y)))
            labels.append(k)
    w = np.array(lda.lda(plane, t.table("s", ["x", "y"], ["x", "y"]), t, points, labels))
    expected = np.linalg.solve(scatter, diff)
    expected /= np.linalg.norm(expected)
    assert abs(abs(w @ expected) - 1.0) < 1e-9
    best = fisher_criterion(classes, w)
    for angle in np.linspace(0, math.pi, 37):
        assert fisher_criterion(classes, np.array([math.cos(angle), math.sin(angle)])) <= best * (1 + 1e-9)


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_lda_reports_the_errors_of_both_directions(seed):
    input = generated("machine-learning/linear-discriminant-analysis", seed)
    events = run_events(lda, input)
    pts = np.array(input["classes"][0] + input["classes"][1], dtype=float)
    labels = np.array([0] * len(input["classes"][0]) + [1] * len(input["classes"][1]))
    means = [pts[labels == k].mean(axis=0) for k in range(2)]

    def errors(v):
        assume(abs((means[1] - means[0]) @ v) > 1e-6)  # the classes must not project onto the same place
        threshold = (means[0] + means[1]) / 2 @ v
        b_high = (means[1] - means[0]) @ v >= 0
        guess = ((pts @ v) > threshold) == b_high
        return int((guess.astype(int) != labels).sum())

    total = pts - pts.mean(axis=0)
    values, vectors = np.linalg.eigh(total.T @ total)
    assume(values[1] - values[0] > 1e-6)  # otherwise every direction is a principal one
    pca = vectors[:, 1]
    assume(np.all(np.abs((pts - (means[0] + means[1]) / 2) @ pca) > 1e-6))  # no point exactly on the threshold
    assert last_var(events, "errors along PCA") == errors(pca)
    lda_paths = [e for e in events if e["op"] == "plane.path" and e["name"] == "LDA direction"]
    (x0, y0), (x1, y1) = lda_paths[-1]["points"]
    w = np.array([x1 - x0, y1 - y0])
    w /= np.linalg.norm(w)
    assume(np.all(np.abs((pts - (means[0] + means[1]) / 2) @ w) > 1e-6))
    assert last_var(events, "errors along LDA") == errors(w)


# -- Apriori ------------------------------------------------------------------------------


@settings(max_examples=80, deadline=None)
@given(seed=seeds)
def test_apriori_finds_exactly_the_frequent_itemsets_and_confident_rules(seed):
    input = generated("machine-learning/apriori", seed)
    items, baskets = input["items"], [set(b) for b in input["transactions"]]
    support = {}
    for size in range(1, len(items) + 1):
        for combo in itertools.combinations(range(len(items)), size):
            count = sum(1 for b in baskets if all(items[i] in b for i in combo))
            if count >= input["min_support"]:
                support[combo] = count
    t = Tracer.none()
    values = [[1 if item in b else None for item in items] for b in input["transactions"]]
    grid = t.grid("transactions", {"values": values})
    longest = max(1, max(len(b) for b in baskets))
    buckets = t.buckets("itemsets", longest + 1)
    found, supports = ap.apriori(grid, buckets, t, items, input["min_support"])
    assert {tuple(f): s for f, s in zip(found, supports)} == support
    rules = ap.rules(found, supports, items, input["min_confidence"], t.buckets("rules", 1))
    expected = set()
    for combo, count in support.items():
        for size in range(1, len(combo)):
            for given_ in itertools.combinations(combo, size):
                confidence = count * 100 // support[given_]
                if confidence >= input["min_confidence"]:
                    expected.add((given_, tuple(i for i in combo if i not in given_), confidence))
    assert {(tuple(g), tuple(h), c) for g, h, c in rules} == expected


def test_apriori_never_counts_a_candidate_with_an_infrequent_subset():
    events = run_events(ap, preset("machine-learning/apriori", "low-bar"))
    uncounted = [e["label"] for e in events if e["op"] == "buckets.put" and e["value"] is None]
    assert sorted(uncounted) == ["BEJ", "MBEJ", "MEJ"]


# -- isolation forest ---------------------------------------------------------------------


def oracle_path_lengths(points, trees, seed, max_depth):
    """The same random cuts, drawn in the same order, but each point's depth found by routing it down."""
    prng = Prng(seed)
    lengths = [[0.0] * trees for _ in points]

    def c(n):
        if n <= 1:
            return 0.0
        return 2.0 * (math.log(n - 1) + 0.5772156649015329) - 2.0 * (n - 1) / n

    def grow(tree, members, depth):
        xs = [points[i][0] for i in members]
        ys = [points[i][1] for i in members]
        if len(members) == 1 or depth == max_depth or (min(xs) == max(xs) and min(ys) == max(ys)):
            for i in members:
                lengths[i][tree] = depth + c(len(members))
            return
        axis = prng.next_int(2)
        values = xs if axis == 0 else ys
        if min(values) == max(values):
            axis = 1 - axis
            values = xs if axis == 0 else ys
        cut = min(values) + prng.next_double() * (max(values) - min(values))
        left = [i for i, v in zip(members, values) if v < cut]
        right = [i for i, v in zip(members, values) if v >= cut]
        for part in (left, right):
            if part:
                grow(tree, part, depth + 1)

    for tree in range(trees):
        grow(tree, list(range(len(points))), 0)
    return lengths, c(len(points))


@settings(max_examples=80, deadline=None)
@given(seed=seeds)
def test_isolation_forest_path_lengths_and_scores(seed):
    input = generated("machine-learning/isolation-forest", seed)
    events = run_events(iso, input)
    table = table_values(events, "path lengths")
    trees = input["trees"]
    expected, norm = oracle_path_lengths(input["points"], trees, input["seed"], input["max_depth"])
    for i in range(len(input["points"])):
        for tree in range(trees):
            assert math.isclose(table[(i, tree)], expected[i][tree], rel_tol=1e-9, abs_tol=1e-9)
        mean = sum(expected[i]) / trees
        score = 2.0 ** (-mean / norm) if norm > 0 else 0.5
        assert math.isclose(table[(i, trees + 1)], score, rel_tol=1e-9)


def test_isolation_forest_flags_the_far_points():
    events = run_events(iso, preset("machine-learning/isolation-forest", "two-outliers"))
    flagged = [p for e in events if e["op"] == "plane.mark" for p in e["points"]]
    assert flagged == [11, 12]


# -- spectral clustering ------------------------------------------------------------------


def laplacian(n, edges):
    lap = np.zeros((n, n))
    for i, j in edges:
        lap[i, j] -= 1
        lap[j, i] -= 1
        lap[i, i] += 1
        lap[j, j] += 1
    return lap


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_nearest_neighbour_graph_matches_its_definition(seed):
    input = generated("machine-learning/spectral-clustering", seed)
    pts = [tuple(map(float, p)) for p in input["points"]]
    k = input["k"]
    n = len(pts)

    def among_nearest(i, j):
        """j is among the k nearest of i when fewer than k points come before it (by distance, then index)."""
        def key(m):
            return ((pts[i][0] - pts[m][0]) ** 2 + (pts[i][1] - pts[m][1]) ** 2, m)
        return sum(1 for m in range(n) if m != i and key(m) < key(j)) < k

    expected = [(i, j) for i in range(n) for j in range(i + 1, n) if among_nearest(i, j) or among_nearest(j, i)]
    assert sc.nearest_neighbour_edges(pts, k) == expected


@settings(max_examples=40, deadline=None)
@given(seed=seeds, k=st.integers(2, 4))
def test_power_iteration_finds_the_fiedler_vector(seed, k):
    prng = Prng(seed)
    n = 6 + prng.next_int(8)
    pts = [(prng.next_int(91) / 10, prng.next_int(91) / 10) for _ in range(n)]
    edges = sc.nearest_neighbour_edges(pts, k)
    values, vectors = np.linalg.eigh(laplacian(n, edges))
    assume(values[1] > 1e-6)  # connected, so the Fiedler vector is unique up to sign
    assume(values[2] - values[1] > 0.05)
    t = Tracer.none()
    nodes = [{"label": str(i)} for i in range(n)]
    graph = t.graph("g", {"directed": False, "nodes": nodes, "edges": [[u, v] for u, v in edges]})
    v = np.array(sc.fiedler_vector(graph, t.plot("p", ["v . L v"]), t, seed, 20000, 0, 1, 1e-12))
    assert abs(v.sum()) < 1e-9 and abs(np.linalg.norm(v) - 1.0) < 1e-9
    assert abs(abs(v @ vectors[:, 1]) - 1.0) < 1e-6
    assert math.isclose(sc.rayleigh(list(v), edges), values[1], rel_tol=1e-6)


def test_two_rings_split_by_ring():
    input = preset("machine-learning/spectral-clustering", "two-rings")
    events = run_events(sc, input)
    sides = {e["node"]: e["state"] for e in events if e["op"] == "graph.node"}
    assert len({sides[i] for i in range(6)}) == 1
    assert len({sides[i] for i in range(6, 18)}) == 1
    assert sides[0] != sides[6]
    assert last_var(events, "edges cut") == 0


# -- matrix factorization -----------------------------------------------------------------


@settings(max_examples=60, deadline=None)
@given(seed=seeds, rating=st.integers(1, 5), rate=st.sampled_from([0.01, 0.1]), penalty=st.sampled_from([0.0, 0.1]))
def test_sgd_step_follows_the_gradient(seed, rating, rate, penalty):
    prng = Prng(seed)
    k = 1 + prng.next_int(3)
    p = [prng.next_double() for _ in range(k)]
    q = [prng.next_double() for _ in range(k)]
    t = Tracer.none()
    users = t.grid("users", {"values": [p]})
    items = t.grid("items", {"values": [q]})
    mf.sgd_step(users, items, 0, 0, float(rating), rate, penalty)

    def loss(pp, qq):
        e = rating - sum(a * b for a, b in zip(pp, qq))
        return 0.5 * e * e + 0.5 * penalty * (sum(a * a for a in pp) + sum(b * b for b in qq))

    h = 1e-6
    for f in range(k):
        up = [x + (h if g == f else 0.0) for g, x in enumerate(p)]
        down = [x - (h if g == f else 0.0) for g, x in enumerate(p)]
        gradient = (loss(up, q) - loss(down, q)) / (2 * h)
        assert math.isclose(users.real_value(0, f), p[f] - rate * gradient, rel_tol=1e-6, abs_tol=1e-8)
        up = [x + (h if g == f else 0.0) for g, x in enumerate(q)]
        down = [x - (h if g == f else 0.0) for g, x in enumerate(q)]
        gradient = (loss(p, up) - loss(p, down)) / (2 * h)
        assert math.isclose(items.real_value(0, f), q[f] - rate * gradient, rel_tol=1e-6, abs_tol=1e-8)


@settings(max_examples=40, deadline=None)
@given(seed=seeds)
def test_predictions_are_dot_products_of_the_final_factors(seed):
    input = generated("machine-learning/matrix-factorization", seed)
    events = run_events(mf, input)
    ratings = table_values(events, "ratings")
    users = table_values(events, "users")
    items = table_values(events, "items")
    k = input["factors"]
    for u, row in enumerate(input["ratings"]):
        for i, known in enumerate(row):
            if known is None:
                predicted = sum(users[(u, f)] * items[(i, f)] for f in range(k))
                assert math.isclose(ratings[(u, i)], predicted, rel_tol=1e-9, abs_tol=1e-12)
            else:
                assert ratings[(u, i)] == known


@settings(max_examples=20, deadline=None)
@given(seed=seeds)
def test_factorization_recovers_a_rank_one_table(seed):
    prng = Prng(seed)
    a = [1 + prng.next_int(3) for _ in range(3)]
    b = [1 + prng.next_int(2) for _ in range(3)]
    input = {
        "users": ["a", "b", "c"], "items": ["x", "y", "z"], "ratings": [[x * y for y in b] for x in a],
        "factors": 1, "seed": seed % 1000, "epochs": 400, "every": 400, "rate": 0.02, "penalty": 0.0,
    }
    events = run_events(mf, input)
    assert last_var(events, "mean squared error") < 1e-3


# -- Baum-Welch ---------------------------------------------------------------------------


def path_probabilities(input):
    """Every hidden path with its joint probability with the observations, by enumeration."""
    obs = input["observations"]
    n = len(input["states"])
    out = []
    for path in itertools.product(range(n), repeat=len(obs)):
        p = input["start"][path[0]] * input["emission"][path[0]][obs[0]]
        for t in range(1, len(obs)):
            p *= input["transition"][path[t - 1]][path[t]] * input["emission"][path[t]][obs[t]]
        out.append((path, p))
    return out


def one_round(input):
    """Expected counts by enumerating every path, then the new model."""
    obs = input["observations"]
    n, m = len(input["states"]), len(input["symbols"])
    paths = path_probabilities(input)
    total = sum(p for _, p in paths)
    start = [0.0] * n
    moves = [[0.0] * n for _ in range(n)]
    shows = [[0.0] * m for _ in range(n)]
    for path, p in paths:
        w = p / total
        start[path[0]] += w
        for t in range(1, len(obs)):
            moves[path[t - 1]][path[t]] += w
        for t, s in enumerate(path):
            shows[s][obs[t]] += w
    new = dict(input)
    new["start"] = [s / sum(start) for s in start]
    new["transition"] = [[c / sum(row) for c in row] if sum(row) > 0 else old
                         for row, old in zip(moves, input["transition"])]
    new["emission"] = [[c / sum(row) for c in row] if sum(row) > 0 else old for row, old in zip(shows, input["emission"])]
    return new, math.log(total)


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_baum_welch_matches_enumeration_and_never_loses_likelihood(seed):
    input = generated("machine-learning/baum-welch", seed)
    events = run_events(bw, input)
    curve = [e["y"] for e in events if e["op"] == "plot.add"]
    model = input
    for round in range(input["rounds"]):
        model, log_likelihood = one_round(model)
        assert math.isclose(curve[round], log_likelihood, rel_tol=1e-9, abs_tol=1e-9)
    final = table_values(events, "model")
    n = len(input["states"])
    for s in range(n):
        row = [model["start"][s]] + model["transition"][s] + model["emission"][s]
        for c, expected in enumerate(row):
            assert math.isclose(final[(s, c)], expected, rel_tol=1e-9, abs_tol=1e-12)
    for a, b in zip(curve, curve[1:]):
        assert b >= a - 1e-9


# -- GRU ----------------------------------------------------------------------------------


def gru_reference(weights, sequence):
    def sigmoid(v):
        return 1.0 / (1.0 + math.exp(-v))

    h = 0.0
    states = []
    for x in sequence:
        r = sigmoid(weights[0][0] * x + weights[0][1] * h + weights[0][2])
        z = sigmoid(weights[1][0] * x + weights[1][1] * h + weights[1][2])
        n = math.tanh(weights[2][0] * x + weights[2][1] * (r * h) + weights[2][2])
        h = (1 - z) * n + z * h
        states.append(h)
    return states


@settings(max_examples=100, deadline=None)
@given(seed=seeds)
def test_gru_matches_the_textbook_equations(seed):
    input = generated("machine-learning/gru", seed)
    events = run_events(gru, input)
    hidden = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "hidden h"]
    expected = gru_reference(input["weights"], input["sequence"])
    assert hidden[0] == 0.0
    for got, want in zip(hidden[1:], expected):
        assert math.isclose(got, want, rel_tol=1e-12, abs_tol=1e-12)
    assert len(hidden) == len(expected) + 1


def test_gru_update_gate_holds_a_pulse():
    events = run_events(gru, preset("machine-learning/gru", "remember-a-pulse"))
    hidden = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "hidden h"]
    assert hidden[1] > 0.99 and hidden[-1] > 0.97
