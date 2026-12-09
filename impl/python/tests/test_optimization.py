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


# -- hill climbing, gradient descent, simulated annealing, particle swarm --------------------------------

import math
from pathlib import Path

from topics.optimization import gradient_descent as gd
from topics.optimization import hill_climbing as hc
from topics.optimization import particle_swarm as pso
from topics.optimization import simulated_annealing as sa

CATALOG = Path(__file__).resolve().parents[3] / "catalog" / "optimization"
BOWL_PLANE = {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2}

unit = st.floats(0, 1)
hills_strategy = st.lists(hill, min_size=1, max_size=4)
seeds = st.integers(0, 10**6)


def preset(topic: str, name: str) -> dict:
    """One of the inputs the site shows, so that what a lesson says about it is checked."""
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def traced(run):
    """Call `run(tracer)` and return its result together with the events it recorded."""
    out = io.StringIO()
    result = run(Tracer(out))
    return result, [json.loads(line) for line in out.getvalue().splitlines()]


def inside(events, plane=UNIT_SQUARE) -> bool:
    """Is every position a point or a trail was given inside the plane?"""
    return all(
        plane["x_min"] <= e["x"] <= plane["x_max"] and plane["y_min"] <= e["y"] <= plane["y_max"]
        for e in events if e["op"] in ("plane.add", "plane.move", "plane.extend")
    )


def series(events, name: str) -> list[float]:
    return [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == name]


def variable(events, name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


def never_falls(values) -> bool:
    return all(later >= earlier for earlier, later in zip(values, values[1:]))


# -- hill climbing ---------------------------------------------------------------------------------------


def run_hc(hills, start, step, directions, restarts, seed):
    def run(t):
        plane = t.plane("landscape", UNIT_SQUARE)
        return hc.hill_climbing(plane, t, hills, start, step, directions, restarts, Prng(seed))

    return traced(run)


def climbs(events) -> list[list[tuple[float, float]]]:
    """The positions each climber stood on, one list per climb, read back from the trails."""
    trails = {}
    for e in events:
        if e["op"] == "plane.path":
            trails[e["name"]] = [tuple(p) for p in e["points"]]
        elif e["op"] == "plane.extend":
            trails[e["name"]].append((e["x"], e["y"]))
    return list(trails.values())


def higher_neighbours(hills, x, y, step, directions) -> list[float]:
    """An independent look around a position: the heights of the neighbours on the map that are higher."""
    offsets = [(dx, dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1) if (dx, dy) != (0, 0)]
    if directions == 4:
        offsets = [(dx, dy) for dx, dy in offsets if dx == 0 or dy == 0]
    here = hc.height(hills, x, y)
    around = [(x + dx * step, y + dy * step) for dx, dy in offsets]
    heights = [hc.height(hills, nx, ny) for nx, ny in around if 0 <= nx <= 1 and 0 <= ny <= 1]
    return [h for h in heights if h > here]


@settings(max_examples=60, deadline=None)
@given(
    hills=hills_strategy, start=st.tuples(unit, unit), step=st.sampled_from([0.05, 0.11, 0.3]),
    directions=st.sampled_from([4, 8]), restarts=st.integers(0, 3), seed=seeds,
)
def test_hill_climbing_properties(hills, start, step, directions, restarts, seed):
    (x, y), events = run_hc(hills, start, step, directions, restarts, seed)
    assert inside(events)

    walks = climbs(events)
    assert len(walks) == restarts + 1
    assert walks[0][0] == start
    summits = []
    for walk in walks:
        heights = [hc.height(hills, px, py) for px, py in walk]
        for (px, py), reached in zip(walk, heights[1:]):
            # Every step goes uphill, and to the highest neighbour there is.
            assert reached == max(higher_neighbours(hills, px, py, step, directions))
        # The climb ends only where no neighbour is higher: a local maximum.
        assert higher_neighbours(hills, *walk[-1], step, directions) == []
        summits.append(heights[-1])

    # The answer is the highest summit any of the climbs reached, and the one climber left stands on it.
    assert hc.height(hills, x, y) == max(summits) == variable(events, "best height")[-1]
    climbers = [e["point"] for e in events if e["op"] == "plane.add" and e["label"] == "climber"]
    removed = {p for e in events if e["op"] == "plane.remove" for p in e["points"]}
    assert len(climbers) == restarts + 1 and len(set(climbers) - removed) == 1

    # Looking around costs one evaluation per neighbour, so at most `directions` for each step taken.
    looks = sum(len(walk) for walk in walks)
    probes = sum(1 for e in events if e["op"] == "plane.probe")
    assert probes <= (restarts + 1) + looks * directions


def test_hill_climbing_presets_do_what_the_lesson_says():
    def summits(name):
        _, events = traced(lambda t: hc.run(preset("hill-climbing", name), t))
        return variable(events, "best height")

    # The higher hill is 1.0 high and the lower one 0.6. A climb stops within a step of a summit.
    assert summits("two-hills")[-1] > 0.97
    assert 0.58 < summits("stuck")[-1] < 0.6
    with_restarts = summits("restarts")
    assert with_restarts[0] == summits("stuck")[-1] and with_restarts[-1] > 0.97
    # On the ridge four directions stall low down; eight directions walk it to the top.
    assert summits("ridge")[-1] < 0.55
    assert summits("ridge-eight")[-1] > 0.9


# -- gradient descent ------------------------------------------------------------------------------------

coordinate = st.floats(-2, 2)
centre = st.floats(-1.5, 1.5)
steepness = st.floats(0.2, 3)


def run_gd(bowl, start, rate, tolerance, max_steps):
    def run(t):
        plane = t.plane("landscape", BOWL_PLANE)
        chart = t.plot("value", ["value"])
        return gd.gradient_descent(plane, chart, t, bowl, start, rate, tolerance, max_steps)

    return traced(run)


@given(cx=centre, cy=centre, a=steepness, b=steepness, x=coordinate, y=coordinate)
def test_gradient_agrees_with_finite_differences(cx, cy, a, b, x, y):
    bowl = [cx, cy, a, b]
    h = 1e-5
    gx, gy = gd.gradient(bowl, x, y)
    assert math.isclose(gx, (gd.value(bowl, x + h, y) - gd.value(bowl, x - h, y)) / (2 * h), abs_tol=1e-6)
    assert math.isclose(gy, (gd.value(bowl, x, y + h) - gd.value(bowl, x, y - h)) / (2 * h), abs_tol=1e-6)


@settings(max_examples=80, deadline=None)
@given(
    cx=centre, cy=centre, a=steepness, b=steepness, start=st.tuples(coordinate, coordinate),
    fraction=st.floats(0.02, 0.98), max_steps=st.integers(0, 40),
)
def test_gradient_descent_below_the_rate_limit_never_goes_uphill(cx, cy, a, b, start, fraction, max_steps):
    bowl = [cx, cy, a, b]
    rate = fraction / max(a, b)  # the limit is 1 / (the larger steepness)
    (x, y), events = run_gd(bowl, start, rate, 0.01, max_steps)
    assert inside(events, BOWL_PLANE)

    values = series(events, "value")
    assert values[0] == gd.value(bowl, *start)
    assert all(later <= earlier + 1e-12 for earlier, later in zip(values, values[1:]))

    # It stops as soon as the slope is below the tolerance, and not before.
    slopes = variable(events, "slope")
    stopped = any(e["op"] == "plane.mark" for e in events)
    assert stopped == (bool(slopes) and slopes[-1] < 0.01)
    assert all(slope >= 0.01 for slope in slopes[:-1])
    moves = [(e["x"], e["y"]) for e in events if e["op"] == "plane.move"]
    assert len(moves) <= max_steps
    assert (x, y) == (moves[-1] if moves else start)


@settings(max_examples=40, deadline=None)
@given(
    cx=centre, cy=centre, a=steepness, b=steepness, start=st.tuples(coordinate, coordinate),
    fraction=st.floats(0.1, 0.9),
)
def test_gradient_descent_reaches_the_bottom_given_enough_steps(cx, cy, a, b, start, fraction):
    bowl = [cx, cy, a, b]
    t = Tracer.none()
    plane = t.plane("landscape", BOWL_PLANE)
    chart = t.plot("value", ["value"])
    x, y = gd.gradient_descent(plane, chart, t, bowl, start, fraction / max(a, b), 0.01, 5000)
    # A slope below 0.01 pins each coordinate to within 0.005 / steepness of the centre.
    assert abs(x - cx) <= 0.005 / a and abs(y - cy) <= 0.005 / b


def test_gradient_descent_presets_do_what_the_lesson_says():
    def run(name):
        _, events = traced(lambda t: gd.run(preset("gradient-descent", name), t))
        return events, series(events, "value"), [(e["x"], e["y"]) for e in events if e["op"] == "plane.move"]

    events, values, moves = run("good-rate")
    assert events[-1]["op"] == "plane.mark" and len(moves) < 20 and values[-1] < 1e-4

    events, values, moves = run("too-small")
    assert events[-1]["op"] == "note" and len(moves) == 30 and values[-1] > 0.25 * values[0]

    # Too large: the value rises on every step for as long as the guess is free of the edges.
    events, values, moves = run("too-large")
    free = next(k for k, (x, y) in enumerate(moves) if abs(x) == 2 or abs(y) == 2)
    assert free >= 8 and all(later > earlier for earlier, later in zip(values[:free], values[1 : free + 1]))
    assert inside(events, BOWL_PLANE) and events[-1]["op"] == "note"

    # The valley floor is y = 0. Early steps land on alternate sides of it while x creeps one way.
    events, values, moves = run("valley")
    assert all(a[1] * b[1] < 0 for a, b in zip(moves[:10], moves[1:11]))
    assert all(b[0] > a[0] for a, b in zip(moves, moves[1:]))
    assert never_falls([-v for v in values]) and events[-1]["op"] == "plane.mark"


# -- simulated annealing ---------------------------------------------------------------------------------


def run_sa(hills, start, spread, temperature, cooling, steps, seed):
    def run(t):
        plane = t.plane("landscape", UNIT_SQUARE)
        chart = t.plot("progress", ["height", "heat"])
        schedule = (temperature, cooling, steps)
        return sa.simulated_annealing(plane, chart, t, hills, start, spread, *schedule, Prng(seed))

    return traced(run)


@settings(max_examples=80, deadline=None)
@given(
    hills=hills_strategy, start=st.tuples(unit, unit), spread=st.sampled_from([0.05, 0.3, 0.9]),
    temperature=st.sampled_from([0.02, 0.3, 2.0]), cooling=st.sampled_from([0.5, 0.9, 1.0]),
    steps=st.integers(0, 40), seed=seeds,
)
def test_simulated_annealing_properties(hills, start, spread, temperature, cooling, steps, seed):
    (x, y), events = run_sa(hills, start, spread, temperature, cooling, steps, seed)
    assert inside(events)

    heights = series(events, "height")
    heat = series(events, "heat")
    assert len(heights) == len(heat) == steps + 1
    # The temperature is multiplied by the cooling factor after every step.
    assert heat[0] == temperature
    assert all(later == earlier * cooling for earlier, later in zip(heat, heat[1:]))

    # The best height so far only ever rises, and the answer is the highest place the walker stood.
    best = variable(events, "best height")
    assert all(later > earlier for earlier, later in zip(best, best[1:]))
    assert sa.height(hills, x, y) == best[-1] == max(heights)

    # The walker's height falls exactly as often as a drop was accepted.
    falls = sum(later < earlier for earlier, later in zip(heights, heights[1:]))
    drops = variable(events, "drops accepted")
    assert falls == (drops[-1] if drops else 0)

    # One proposal is evaluated per step and taken away again; the walker finishes on the answer.
    proposals = [e["point"] for e in events if e["op"] == "plane.add" and e["label"] == "proposal"]
    assert len(proposals) == steps
    assert [p for e in events if e["op"] == "plane.remove" for p in e["points"]] == proposals
    walker = [(e["x"], e["y"]) for e in events if e["op"] in ("plane.add", "plane.move") and e["point"] == 0]
    # It may stand somewhere else of exactly the same height: a level step is accepted but is not a new best.
    assert sa.height(hills, *walker[-1]) == sa.height(hills, x, y)


@settings(max_examples=40, deadline=None)
@given(hills=hills_strategy, start=st.tuples(unit, unit), seed=seeds)
def test_a_frozen_walk_never_steps_down(hills, start, seed):
    """With the temperature at practically zero, annealing is hill climbing with random steps."""
    _, events = run_sa(hills, start, 0.1, 1e-300, 1.0, 40, seed)
    assert never_falls(series(events, "height"))
    assert variable(events, "drops accepted") == []


def anneal_untraced(settings: dict, seed: int) -> float:
    """The height of the answer for one of the presets, run with another seed."""
    t = Tracer.none()
    x, y = sa.simulated_annealing(
        t.plane("landscape", settings["plane"]), t.plot("progress", ["height", "heat"]), t, settings["hills"],
        tuple(settings["start"]), settings["spread"], settings["temperature"], settings["cooling"],
        settings["steps"], Prng(seed),
    )
    return sa.height(settings["hills"], x, y)


def test_slow_cooling_finds_the_higher_hill_far_more_often_than_fast_cooling():
    """What the lesson says of the two presets holds over 200 seeds, not only for the seed shown."""
    slow = preset("simulated-annealing", "escape")
    fast = preset("simulated-annealing", "too-fast")
    assert slow["hills"] == fast["hills"] and slow["start"] == fast["start"]
    slow_wins = sum(anneal_untraced(slow, seed) > 0.9 for seed in range(200))
    fast_wins = sum(anneal_untraced(fast, seed) > 0.9 for seed in range(200))
    assert slow_wins >= 130  # "about seven times in ten"
    assert fast_wins <= 40  # "about one time in eight"


def test_simulated_annealing_presets_do_what_the_lesson_says():
    def run(name):
        _, events = traced(lambda t: sa.run(preset("simulated-annealing", name), t))
        return series(events, "height"), variable(events, "best height")[-1]

    # The lower hill is 0.6 high and the walk starts on its top; the higher hill is 1.0.
    heights, best = run("escape")
    assert heights[0] < 0.62 and heights[-1] > 0.95 and best > 0.95
    assert min(heights) < 0.45  # it went down through the valley to get there

    heights, best = run("too-fast")
    assert best < 0.62 and never_falls(heights[10:])

    # Never cooled: it reaches the higher hill and then wanders off it again.
    heights, best = run("no-cooling")
    assert best > 0.9 and heights[-1] < best - 0.2


# -- particle swarm --------------------------------------------------------------------------------------


def run_pso(hills, size, iterations, inertia, cognitive, social, seed):
    def run(t):
        plane = t.plane("landscape", UNIT_SQUARE)
        chart = t.plot("height", ["best", "mean"])
        prng = Prng(seed)
        return pso.particle_swarm(plane, chart, t, hills, size, iterations, inertia, cognitive, social, prng)

    return traced(run)


@settings(max_examples=80, deadline=None)
@given(
    hills=hills_strategy, size=st.integers(1, 8), iterations=st.integers(0, 8),
    inertia=st.sampled_from([0.0, 0.7, 1.1]), cognitive=st.sampled_from([0.0, 1.5, 2.5]),
    social=st.sampled_from([0.0, 1.5, 2.5]), seed=seeds,
)
def test_particle_swarm_properties(hills, size, iterations, inertia, cognitive, social, seed):
    (x, y), events = run_pso(hills, size, iterations, inertia, cognitive, social, seed)
    assert inside(events)

    # The swarm's best never gets worse, and no particle is ever above it.
    best = series(events, "best")
    mean = series(events, "mean")
    assert len(best) == len(mean) == iterations + 1
    assert never_falls(best)
    assert all(m <= b + 1e-12 for m, b in zip(mean, best))

    # The answer is the highest place any particle was evaluated, and the marker ends on it.
    position = {}
    probed = []
    for e in events:
        if e["op"] in ("plane.add", "plane.move"):
            position[e["point"]] = (e["x"], e["y"])
        elif e["op"] == "plane.probe":
            probed.append(pso.height(hills, *position[e["point"]]))
    assert len(probed) == size * (iterations + 1)
    assert pso.height(hills, x, y) == max(probed) == best[-1]
    marker = next(e["point"] for e in events if e["op"] == "plane.add" and e["label"] == "best")
    assert position[marker] == (x, y)

    # Exactly one particle is the leader at any time.
    leaders = set()
    for e in events:
        if e["op"] == "plane.mark" and e["state"] == "active":
            leaders |= set(e["points"])
            assert len(leaders) == 1
        elif e["op"] == "plane.mark" and e["state"] == "idle":
            leaders -= set(e["points"])


@given(hills=hills_strategy, size=st.integers(1, 8), seed=seeds)
def test_a_swarm_with_no_pull_stays_where_it_started(hills, size, seed):
    """Particles start at rest, so with both pulls switched off nothing can set them moving."""
    _, events = run_pso(hills, size, 3, 0.7, 0.0, 0.0, seed)
    starts = {e["point"]: (e["x"], e["y"]) for e in events if e["op"] == "plane.add"}
    assert all((e["x"], e["y"]) == starts[e["point"]] for e in events if e["op"] == "plane.move")


def test_particle_swarm_presets_do_what_the_lesson_says():
    def run(name):
        _, events = traced(lambda t: pso.run(preset("particle-swarm", name), t))
        return series(events, "best"), series(events, "mean")

    # Two hills, 1.0 and 0.6 high. No particle starts near a summit; the swarm ends on the higher one.
    best, mean = run("two-hills")
    assert best[0] < 0.5 and best[7] > 0.99 and mean[-1] > 0.85
    # Another seed: no particle ever lands on the higher hill, and the swarm settles for the lower.
    best, mean = run("lower-hill")
    assert 0.58 < best[-1] < 0.61 and mean[-1] > 0.45
    # With inertia 1 the best is found but the particles keep flying past it.
    best, mean = run("too-much-inertia")
    assert best[-1] > 0.9 and mean[-1] < 0.3
    # Five hills, the highest 1.0.
    best, mean = run("many-hills")
    assert best[0] < 0.9 and best[9] < 0.99 < best[10]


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
