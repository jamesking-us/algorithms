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


# -- 2-opt -------------------------------------------------------------------------------

import math
from itertools import combinations, pairwise

from fuzzing.optimization import cities_in_given_order
from topics.optimization import two_opt

city = st.tuples(st.integers(0, 100), st.integers(0, 100)).map(lambda p: (p[0] / 10, p[1] / 10))


def run_two_opt(cities):
    """Return the improved tour and the trace."""
    out = io.StringIO()
    t = Tracer(out)
    plane = t.plane("plane", {"x_min": 0, "x_max": 10, "y_min": 0, "y_max": 10})
    tour = [plane.add(x, y) for x, y in cities]
    chart = t.plot("tour length", ["length"])
    two_opt.two_opt(plane, chart, t, tour, two_opt.distances(plane, len(tour)))
    return tour, [json.loads(line) for line in out.getvalue().splitlines()]


def ring_of_cities(n: int) -> list[tuple[float, float]]:
    """n cities evenly spaced on a circle of radius 4, in order round it."""
    angles = [2 * math.pi * k / n for k in range(n)]
    return [(5 + 4 * math.cos(angle), 5 + 4 * math.sin(angle)) for angle in angles]


def library_length(cities, tour) -> float:
    """The tour's length with the library's own square root."""
    return sum(math.dist(cities[tour[k]], cities[tour[(k + 1) % len(tour)]]) for k in range(len(tour)))


@settings(max_examples=80, deadline=None)
@given(cities=st.lists(city, min_size=1, max_size=9))
def test_two_opt_stops_at_a_tour_no_exchange_can_shorten(cities):
    tour, events = run_two_opt(cities)
    n = len(cities)
    assert sorted(tour) == list(range(n))  # still a tour: every city once

    # Every exchange made the tour shorter, and the last length charted is the length of the result.
    lengths = [e["y"] for e in events if e["op"] == "plot.add"]
    assert all(later < earlier for earlier, later in pairwise(lengths))
    assert math.isclose(lengths[-1], library_length(cities, tour), rel_tol=1e-9, abs_tol=1e-9)
    assert [e["x"] for e in events if e["op"] == "plot.add"] == list(range(len(lengths)))

    # 2-optimal, checked the slow way: no two edges can be replaced by a shorter two.
    for i, j in combinations(range(n), 2):
        a, b = cities[tour[i]], cities[tour[(i + 1) % n]]
        c, d = cities[tour[j]], cities[tour[(j + 1) % n]]
        assert math.dist(a, c) + math.dist(b, d) >= math.dist(a, b) + math.dist(c, d) - 1e-7


@settings(max_examples=60, deadline=None)
@given(n=st.integers(3, 10), seed=st.integers(0, 10**6))
def test_two_opt_untangles_cities_on_a_circle_completely(n, seed):
    """On a circle the only tour that never crosses itself goes round it, and that tour is the shortest."""
    cities = ring_of_cities(n)
    Prng(seed).shuffle(cities)
    tour, _ = run_two_opt(cities)
    assert math.isclose(library_length(cities, tour), n * 8 * math.sin(math.pi / n), rel_tol=1e-9)


def test_two_opt_leaves_an_optimal_ring_alone():
    cities = ring_of_cities(8)
    tour, events = run_two_opt(cities)
    assert tour == list(range(8))
    assert sum(1 for e in events if e["op"] == "plot.add") == 1
    assert [e["value"] for e in events if e["op"] == "var" and e["name"] == "sweep"] == [1]


@given(seed=st.integers(0, 2**32))
def test_two_opt_trace_ends_with_the_finished_tour(seed):
    input = cities_in_given_order(Prng(seed))
    out = io.StringIO()
    two_opt.run(input, Tracer(out))
    events = [json.loads(line) for line in out.getvalue().splitlines()]
    paths = [e for e in events if e["op"] == "plane.path"]
    assert paths[-1]["name"] == "tour" and paths[-1]["state"] == "done" and paths[-1]["closed"]
    assert sorted(map(tuple, paths[-1]["points"])) == sorted(map(tuple, input["cities"]))
    assert [e["points"] for e in paths[-3:-1]] == [[], []]  # the two highlighted edges are gone


@given(value=st.floats(1e-12, 1e12))
def test_newton_square_root_agrees_with_the_library(value):
    assert math.isclose(two_opt.square_root(value), math.sqrt(value), rel_tol=1e-14)
    assert two_opt.square_root(0.0) == 0.0
