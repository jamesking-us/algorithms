"""Optimisation topics checked for the properties their lessons claim."""

import io
import json

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.optimization import genetic_algorithm as ga

UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}

hill = st.tuples(st.floats(0, 1), st.floats(0, 1), st.floats(0.2, 1), st.floats(0.05, 0.3)).map(list)


def run_ga(hills, size, generations, rate, spread, seed):
    out = io.StringIO()
    t = Tracer(out)
    plane = t.plane("landscape", UNIT_SQUARE)
    chart = t.plot("fitness", ["best", "mean"])
    best = ga.genetic_algorithm(plane, chart, t, hills, size, generations, rate, spread, Prng(seed))
    return best, [json.loads(line) for line in out.getvalue().splitlines()]


@settings(max_examples=60, deadline=None)
@given(
    hills=st.lists(hill, min_size=1, max_size=4), size=st.integers(2, 9), generations=st.integers(0, 6),
    rate=st.sampled_from([0.0, 0.3, 1.0]), spread=st.sampled_from([0.05, 0.6]), seed=st.integers(0, 10**6),
)
def test_genetic_algorithm_properties(hills, size, generations, rate, spread, seed):
    (x, y), events = run_ga(hills, size, generations, rate, spread, seed)

    # Every position ever tried is inside the plane, even when mutation is violent.
    for e in events:
        if e["op"] in ("plane.add", "plane.move"):
            assert 0 <= e["x"] <= 1 and 0 <= e["y"] <= 1

    # Elitism: the best fitness never gets worse from one generation to the next.
    best = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "best"]
    mean = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "mean"]
    assert len(best) == len(mean) == generations + 1
    assert all(later >= earlier for earlier, later in zip(best, best[1:]))
    assert all(m <= b + 1e-12 for m, b in zip(mean, best))

    # The answer is the fittest individual of the last generation, and that is what the chart ends on.
    assert ga.height(hills, x, y) == best[-1]

    # The population stays the same size: each generation removes as many as it added.
    alive = 0
    for e in events:
        if e["op"] == "plane.add":
            alive += 1
        elif e["op"] == "plane.remove":
            alive -= len(e["points"])
    assert alive == size


def test_without_mutation_no_new_gene_values_appear():
    """Crossover only recombines: with no mutation, every x and every y was in the first generation."""
    hills = [[0.3, 0.3, 0.6, 0.16], [0.7, 0.7, 1.0, 0.13]]
    _, events = run_ga(hills, 10, 6, 0.0, 0.1, 11)
    adds = [e for e in events if e["op"] == "plane.add"]
    xs = {e["x"] for e in adds[:10]}
    ys = {e["y"] for e in adds[:10]}
    assert all(e["x"] in xs and e["y"] in ys for e in adds)
    assert not any(e["op"] == "plane.move" for e in events)


def test_finds_the_higher_hill():
    hills = [[0.28, 0.3, 0.6, 0.16], [0.72, 0.68, 1.0, 0.13]]
    (x, y), _ = run_ga(hills, 10, 6, 0.3, 0.06, 11)
    assert ga.height(hills, x, y) > 0.95
    assert abs(x - 0.72) < 0.1 and abs(y - 0.68) < 0.1
