"""Third batch of optimisation topics, checked against independent oracles and the claims their lessons make."""

import io
import itertools
import json
import math
from fractions import Fraction

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.optimization_third import (
    bowl_and_rate,
    graph_and_tenure,
    knapsack,
    points_and_batches,
    population_and_elite,
    surface_and_condition,
    triangle_on_surface,
)
from topics.optimization import backtracking_line_search as bls
from topics.optimization import branch_and_bound as bnb
from topics.optimization import conjugate_gradient as cg
from topics.optimization import coordinate_descent as cd
from topics.optimization import cross_entropy_method as cem
from topics.optimization import golden_section_search as gss
from topics.optimization import nelder_mead as nm
from topics.optimization import stochastic_gradient_descent as sgd
from topics.optimization import tabu_search as tabu

CATALOG = __file__.rsplit("/impl/", 1)[0] + "/catalog/optimization"
WIDE = {"x_min": -50, "x_max": 50, "y_min": -50, "y_max": 50}
seeds = st.integers(0, 10**9)


def record(module, input: dict) -> list[dict]:
    out = io.StringIO()
    module.run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def series(events: list[dict], name: str) -> list[float]:
    return [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == name]


def last_var(events: list[dict], name: str):
    values = [e["value"] for e in events if e["op"] == "var" and e["name"] == name]
    return values[-1] if values else None


# Nelder-Mead


@settings(max_examples=80, deadline=None)
@given(seed=seeds)
def test_nelder_mead_best_value_never_rises(seed):
    """Every move replaces the worst corner by a better point or shrinks towards the best: the best never gets worse."""
    best = series(record(nm, triangle_on_surface(Prng(seed))), "best value")
    assert all(later <= earlier for earlier, later in zip(best, best[1:]))


@settings(max_examples=60, deadline=None)
@given(
    cx=st.integers(-12, 12), cy=st.integers(-12, 12), a=st.integers(1, 12), b=st.integers(1, 12),
    share=st.integers(-7, 7),
)
def test_nelder_mead_finds_the_bottom_of_a_bowl(cx, cy, a, b, share):
    """Run without the value test (tolerance 0): corners on one contour line agree in value without being at the bottom."""
    cx, cy, a, b = cx / 8, cy / 8 + 1, a / 4, b / 4
    surface = [cx, cy, a, b, share / 8 * 2 * min(a, b), 0.0]  # 4ab > c²: a bowl with a single bottom
    t = Tracer(io.StringIO())
    x, y = nm.nelder_mead(t.plane("p", WIDE), t.plot("c", ["best value"]), t, surface,
                          [[0.0, 0.0], [1.0, 0.0], [0.0, 1.0]], 0.0, 300)
    assert abs(x - cx) < 1e-3 and abs(y - cy) < 1e-3


@given(st.lists(st.floats(-100, 100), min_size=3, max_size=3))
def test_nelder_mead_ranking_is_a_stable_sort(values):
    assert nm.ranking(values) == sorted(range(3), key=lambda k: (values[k], k))


# Tabu search


def brute_force_max_cut(n: int, edges: list[list[int]]) -> int:
    return max(sum(w for u, v, w in edges if sides[u] != sides[v]) for sides in itertools.product((0, 1), repeat=n))


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_tabu_search_reports_a_real_cut_and_true_gains(seed):
    input = graph_and_tenure(Prng(seed))
    events = record(tabu, input)
    n = len(input["graph"]["nodes"])
    edges = input["graph"]["edges"]
    side = [input["start"][v] for v in range(n)]
    gains = [None] * n
    current = None  # the sides the search ended on, before returning to the best cut
    for e in events:
        if e["op"] == "note" and e["text"] == "Return to the best cut seen":
            current = list(side)
        if e["op"] == "graph.node" and e["state"] in tabu.SIDES:
            side[e["node"]] = tabu.SIDES.index(e["state"])
        if e["op"] == "grid.set" and e["c"] == tabu.GAIN:
            gains[e["r"]] = e["value"]
    current = current or side

    # The table's gains are what flipping each node would really change, recomputed from scratch.
    for v in range(n):
        before = sum(w for a, b, w in edges if current[a] != current[b])
        flipped = list(current)
        flipped[v] = 1 - flipped[v]
        after = sum(w for a, b, w in edges if flipped[a] != flipped[b])
        assert gains[v] == after - before

    # The answer is the cut the graph ends on, it is never better than the true maximum,
    # and never worse than the cut it started from.
    final = sum(w for u, v, w in edges if side[u] != side[v])
    start = sum(w for u, v, w in edges if input["start"][u] != input["start"][v])
    assert last_var(events, "cut") == final
    assert start <= final <= brute_force_max_cut(n, edges)
    cuts = series(events, "cut")
    assert series(events, "best")[-1] == max(cuts) == final


def test_tabu_search_presets_show_what_their_titles_claim():
    def run_preset(name):
        with open(f"{CATALOG}/tabu-search/inputs/{name}.json") as f:
            input = json.load(f)
        return input, record(tabu, input)

    input, events = run_preset("escape")
    assert last_var(events, "cut") == brute_force_max_cut(6, input["graph"]["edges"]) == 37
    _, events = run_preset("no-memory")
    assert last_var(events, "cut") < 37  # without memory it falls back into the cut it just left
    _, events = run_preset("aspiration")
    assert any("aspiration allows it" in e.get("text", "") for e in events)


# Branch and bound


def brute_force_knapsack(weights: list[int], values: list[int], capacity: int) -> int:
    best = 0
    for chosen in itertools.product((False, True), repeat=len(weights)):
        if sum(w for w, c in zip(weights, chosen) if c) <= capacity:
            best = max(best, sum(v for v, c in zip(values, chosen) if c))
    return best


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_branch_and_bound_finds_the_optimum(seed):
    input = knapsack(Prng(seed))
    events = record(bnb, input)
    weights = [item["weight"] for item in input["items"]]
    values = [item["value"] for item in input["items"]]
    optimum = brute_force_knapsack(weights, values, input["capacity"])
    assert events[-1]["text"] == f"Best packing: value {optimum}"


@settings(max_examples=150, deadline=None)
@given(seed=seeds, level=st.integers(0, 6), weight=st.integers(0, 30), value=st.integers(0, 60))
def test_branch_and_bound_bound_never_underestimates(seed, level, weight, value):
    """No packing below a node is worth more than the node's bound, or the pruning would be wrong."""
    input = knapsack(Prng(seed))
    order = bnb.by_value_per_weight([i["weight"] for i in input["items"]], [i["value"] for i in input["items"]])
    weights = [input["items"][k]["weight"] for k in order]
    values = [input["items"][k]["value"] for k in order]
    level = min(level, len(weights))
    weight = min(weight, input["capacity"])
    search = bnb.Knapsack(None, None, None, [], weights, values, input["capacity"])
    rest = brute_force_knapsack(weights[level:], values[level:], input["capacity"] - weight)
    assert search.bound(level, weight, value) >= value + rest


@given(st.lists(st.tuples(st.integers(1, 9), st.integers(1, 30)), min_size=1, max_size=8))
def test_branch_and_bound_ratio_order(items):
    weights = [w for w, _ in items]
    values = [v for _, v in items]
    expected = sorted(range(len(items)), key=lambda k: (-Fraction(values[k], weights[k]), k))
    assert bnb.by_value_per_weight(weights, values) == expected


# Golden-section search


def golden(coefficients, a, b, tolerance, max_steps):
    out = io.StringIO()
    t = Tracer(out)
    plane = t.plane("function", {"x_min": a, "x_max": b, "y_min": -100, "y_max": 100})
    middle = gss.golden_section_search(plane, t.plot("bracket", ["width"]), t, coefficients, a, b, tolerance, max_steps)
    return middle, [json.loads(line) for line in out.getvalue().splitlines()]


@settings(max_examples=100, deadline=None)
@given(
    vertex=st.integers(-40, 40), curvature=st.integers(1, 40), height=st.integers(-20, 20),
    low=st.integers(-48, 0), width=st.integers(1, 64), tolerance=st.sampled_from([1e-3, 1e-6]),
)
def test_golden_section_search_brackets_a_parabolas_minimum(vertex, curvature, height, low, width, tolerance):
    v, k, a = vertex / 16, curvature / 8, low / 16
    b = a + width / 16
    coefficients = [k * v * v + height, -2 * k * v, k]  # k·(x − v)² + height
    middle, events = golden(coefficients, a, b, tolerance, 100)
    target = min(max(v, a), b)  # on a parabola the minimum over [a, b] is the vertex, or the nearer end
    assert abs(middle - target) <= tolerance

    # Each step keeps the golden share of the bracket and costs exactly one new evaluation.
    widths = series(events, "width")
    for earlier, later in zip(widths, widths[1:]):
        assert abs(later - gss.INV_PHI * earlier) <= 1e-9 * (b - a)
    assert last_var(events, "evaluations") == len(widths) + 1


@given(st.lists(st.integers(-20, 20), min_size=1, max_size=5), st.integers(-30, 30))
def test_golden_section_horner_matches_the_polynomial(coefficients, x):
    x = Fraction(x, 8)
    exact = sum(Fraction(c) * x**k for k, c in enumerate(coefficients))
    assert gss.value([float(c) for c in coefficients], float(x)) == float(exact)


# Coordinate descent


def tilted_bowl(cx, cy, a, b, share):
    return [cx / 8, cy / 8, a / 4, b / 4, share / 8 * 2 * min(a, b) / 4]


bowls = st.builds(tilted_bowl, st.integers(-12, 12), st.integers(-12, 12), st.integers(1, 12), st.integers(1, 12),
                  st.integers(-7, 7))


@given(bowl=bowls, other=st.integers(-16, 16))
def test_coordinate_descent_line_minima_are_flat_along_their_axis(bowl, other):
    x = cd.best_x(bowl, other / 8)
    y = cd.best_y(bowl, other / 8)
    assert abs(cd.gradient(bowl, x, other / 8)[0]) < 1e-9
    assert abs(cd.gradient(bowl, other / 8, y)[1]) < 1e-9


@settings(max_examples=100, deadline=None)
@given(seed=seeds)
def test_coordinate_descent_never_goes_uphill(seed):
    values = series(record(cd, bowl_and_rate(Prng(seed))), "coordinate")
    assert all(later <= earlier + 1e-12 for earlier, later in zip(values, values[1:]))


@given(bowl=bowls, sx=st.integers(-16, 16), sy=st.integers(-16, 16))
def test_coordinate_descent_on_an_aligned_bowl_takes_two_steps(bowl, sx, sy):
    bowl = bowl[:4] + [0.0]  # no cross term: the axes are the bowl's own axes
    t = Tracer(io.StringIO())
    (x, y), _ = cd.race(t.plane("p", WIDE), t.plot("c", ["coordinate", "gradient"]), t, bowl, (sx / 8, sy / 8),
                        0.05, 0.0, 2)
    assert abs(x - bowl[0]) < 1e-12 and abs(y - bowl[1]) < 1e-12


# Stochastic gradient descent


@given(
    points=st.lists(st.tuples(st.integers(0, 16), st.integers(-8, 56)), min_size=1, max_size=10),
    w=st.integers(-32, 32), b=st.integers(-32, 32), data=st.data(),
)
def test_sgd_gradient_is_the_slope_of_the_batch_error(points, w, b, data):
    """The batch gradient, against exact difference quotients of the batch error (which is quadratic in w and b)."""
    xs = [Fraction(x, 16) for x, _ in points]
    ys = [Fraction(y, 16) for _, y in points]
    batch = data.draw(st.lists(st.integers(0, len(points) - 1), min_size=1, unique=True))
    w, b = Fraction(w, 8), Fraction(b, 8)

    def error(w, b):
        return sum((w * xs[i] + b - ys[i]) ** 2 for i in batch) / len(batch)

    h = Fraction(1, 2**20)
    slope_w = (error(w + h, b) - error(w - h, b)) / (2 * h)  # central differences are exact on a quadratic
    slope_b = (error(w, b + h) - error(w, b - h)) / (2 * h)
    got = sgd.gradient([float(x) for x in xs], [float(y) for y in ys], batch, float(w), float(b))
    assert abs(got[0] - float(slope_w)) < 1e-9 and abs(got[1] - float(slope_b)) < 1e-9


@settings(max_examples=100, deadline=None)
@given(seed=seeds)
def test_sgd_batches_partition_the_points_each_epoch(seed):
    input = points_and_batches(Prng(seed))
    events = record(sgd, input)
    n = len(input["points"])
    epochs = []
    for e in events:
        if e["op"] == "var" and e["name"] == "epoch":
            epochs.append([])
        elif e["op"] == "plane.mark" and e["state"] == "frontier":
            epochs[-1].append(e["points"])
    assert len(epochs) == input["epochs"]
    for batches in epochs:
        assert sorted(p for batch in batches for p in batch) == list(range(n))
        assert all(len(batch) == min(input["batch_size"], n) for batch in batches[:-1])
        assert len(batches) == -(-n // input["batch_size"])


@settings(max_examples=60, deadline=None)
@given(seed=seeds)
def test_sgd_with_one_batch_is_full_batch_descent(seed):
    input = points_and_batches(Prng(seed))
    xs = [float(x) for x, _ in input["points"]]
    ys = [float(y) for _, y in input["points"]]
    t = Tracer(io.StringIO())
    w, b, full_w, full_b = sgd.train(t.plane("data", WIDE), t.plot("error", ["minibatch", "full batch"]), t, xs, ys,
                                     input["rate"], input["decay"], len(xs), input["epochs"], Prng(input["seed"]))
    scale = 1 + abs(full_w) + abs(full_b)
    assert abs(w - full_w) < 1e-9 * scale and abs(b - full_b) < 1e-9 * scale


# Conjugate gradient


def spd(a11, a22, share):
    a11, a22 = 0.5 + a11 / 16, 0.5 + a22 / 16
    a12 = share / 8 * min(a11, a22)
    return [[a11, a12], [a12, a22]]


matrices = st.builds(spd, st.integers(0, 56), st.integers(0, 56), st.integers(-7, 7))
vectors = st.tuples(st.integers(-32, 32), st.integers(-32, 32)).map(lambda v: [v[0] / 16, v[1] / 16])


def exact_solution(a, b):
    a = [[Fraction(v) for v in row] for row in a]
    b = [Fraction(v) for v in b]
    det = a[0][0] * a[1][1] - a[0][1] * a[1][0]
    return [float((b[0] * a[1][1] - a[0][1] * b[1]) / det), float((a[0][0] * b[1] - b[0] * a[1][0]) / det)]


def solve(a, b, start, max_steps):
    t = Tracer(io.StringIO())
    return cg.race(t.plane("p", WIDE), t.table("v", ["x", "r", "p"], ["1", "2"]),
                   t.plot("c", ["conjugate gradient", "steepest descent"]), t, a, b, start, 1e-150, max_steps)


@settings(max_examples=150, deadline=None)
@given(a=matrices, b=vectors, start=vectors)
def test_conjugate_gradient_solves_a_two_by_two_system_in_two_steps(a, b, start):
    x, _ = solve(a, b, start, 2)
    exact = exact_solution(a, b)
    assert abs(x[0] - exact[0]) < 1e-8 and abs(x[1] - exact[1]) < 1e-8


@settings(max_examples=100, deadline=None)
@given(a11=st.integers(0, 56), a22=st.integers(0, 56), b=vectors, offset=st.integers(-32, 32), axis=st.integers(0, 1))
def test_steepest_descent_needs_one_step_along_an_axis_of_the_bowl(a11, a22, b, offset, axis):
    """On a diagonal matrix the axes are eigenvectors: a start off the answer along one axis is one exact step away."""
    a = spd(a11, a22, 0)
    start = exact_solution(a, b)
    start[axis] += offset / 16
    _, sd_x = solve(a, b, start, 1)
    exact = exact_solution(a, b)
    assert abs(sd_x[0] - exact[0]) < 1e-9 and abs(sd_x[1] - exact[1]) < 1e-9


# Backtracking line search


@given(cx=st.integers(-8, 8), cy=st.integers(-8, 8), a=st.integers(1, 12), b=st.integers(1, 12),
       share=st.integers(-7, 7), bend=st.sampled_from([0, 1, 5, 20]), x=st.integers(-16, 16), y=st.integers(-8, 24))
def test_backtracking_gradient_matches_difference_quotients(cx, cy, a, b, share, bend, x, y):
    surface = [Fraction(cx, 8), Fraction(cy, 8), Fraction(a, 4), Fraction(b, 4), Fraction(share * 2 * min(a, b), 32),
               Fraction(bend)]
    x, y = Fraction(x, 8), Fraction(y, 8)

    def f(x, y):
        cx, cy, a, b, c, bend = surface
        ridge = y - x * x
        return a * (x - cx) ** 2 + b * (y - cy) ** 2 + c * (x - cx) * (y - cy) + bend * ridge * ridge

    h = Fraction(1, 2**30)
    gx = float((f(x + h, y) - f(x - h, y)) / (2 * h))
    gy = float((f(x, y + h) - f(x, y - h)) / (2 * h))
    got = bls.gradient([float(v) for v in surface], float(x), float(y))
    assert abs(got[0] - gx) < 1e-6 * (1 + abs(gx)) and abs(got[1] - gy) < 1e-6 * (1 + abs(gy))


@settings(max_examples=150, deadline=None)
@given(seed=seeds)
def test_backtracking_accepts_exactly_the_first_trial_below_the_armijo_line(seed):
    """On the slice the Armijo line is y = −sufficient·x: each accepted trial lies on or below it, and the trial
    before it, twice as long, did not."""
    input = surface_and_condition(Prng(seed))
    events = record(bls, input)
    c = input["sufficient"]
    trials = {}
    steps = []  # per step, the trials in order with their verdicts
    for e in events:
        if e["op"] == "var" and e["name"] == "step":
            steps.append([])
        elif e["op"] == "plane.add" and e["id"] == "slice":
            trials[e["point"]] = (e["x"], e["y"])
        elif e["op"] == "plane.mark" and e["id"] == "slice":
            steps[-1].append((trials[e["points"][0]], e["state"]))
    for step in steps:
        assert step and step[0][0][0] == 1.0  # every step first tries the full first step
        for k, ((x, y), state) in enumerate(step):
            if k > 0:
                assert x == step[k - 1][0][0] / 2
            if state == "done":
                assert y <= -c * x + 1e-12 and k == len(step) - 1
            else:
                assert y > -c * x - 1e-12


# Cross-entropy method


@given(st.floats(0, 100) | st.floats(1e-12, 1e-6))
def test_cross_entropy_square_root_matches_the_library(value):
    assert abs(cem.square_root(value) - math.sqrt(value)) <= 1e-15 * (1 + math.sqrt(value))


def test_box_muller_gives_standard_normals():
    prng = Prng(2024)
    draws = [z for _ in range(20000) for z in cem.gaussian_pair(prng)]
    mean = sum(draws) / len(draws)
    variance = sum((z - mean) ** 2 for z in draws) / len(draws)
    within_one = sum(1 for z in draws if abs(z) < 1) / len(draws)
    assert abs(mean) < 0.02 and abs(variance - 1) < 0.03
    assert abs(within_one - 0.6827) < 0.01


@given(st.lists(st.integers(-5, 5), min_size=1, max_size=12))
def test_cross_entropy_best_first_is_a_stable_descending_sort(values):
    values = [v / 4 for v in values]
    assert cem.best_first(values) == sorted(range(len(values)), key=lambda k: (-values[k], k))


@settings(max_examples=100, deadline=None)
@given(seed=seeds)
def test_cross_entropy_refits_to_the_elite(seed):
    """With full smoothing the new mean is the mean of the elite samples, and they really are the best ones."""
    input = population_and_elite(Prng(seed))
    input["smoothing"] = 1.0
    events = record(cem, input)
    where = {}
    elite = []
    rest = []
    for at, e in enumerate(events):
        if e["op"] == "plane.add":
            where[e["point"]] = (e["x"], e["y"])
        elif e["op"] == "plane.mark" and e["state"] == "done" and len(e["points"]) == input["elite"]:
            elite = [where[p] for p in e["points"]]
        elif e["op"] == "plane.mark" and e["state"] == "rejected":
            rest = [where[p] for p in e["points"]]
        elif e["op"] == "plane.move":
            heights = [cem.height(input["hills"], x, y) for x, y in elite]
            assert all(h >= cem.height(input["hills"], x, y) for h in heights for x, y in rest)
            assert abs(e["x"] - sum(x for x, _ in elite) / len(elite)) < 1e-12
            assert abs(e["y"] - sum(y for _, y in elite) / len(elite)) < 1e-12
            if input["elite"] == 1:
                assert last_var(events[: at + 4], "spread x") == 0.0

