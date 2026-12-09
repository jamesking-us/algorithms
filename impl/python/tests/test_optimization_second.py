"""Momentum and Adam, ant colony, differential evolution and Held-Karp, checked against independent references."""

import io
import itertools
import json
import math
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from topics.dynamic_programming import held_karp_tsp as hk
from topics.optimization import ant_colony as aco
from topics.optimization import differential_evolution as de
from topics.optimization import momentum_and_adam as ma

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
UNIT_SQUARE = {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}
BOWL_PLANE = {"x_min": -2, "x_max": 2, "y_min": -2, "y_max": 2}

seeds = st.integers(0, 10**6)
# Coordinates come from a lattice, so that no test input is a denormal or within a rounding error of an edge.
sixteenth = st.integers(-32, 32).map(lambda k: k / 16)
steepness = st.integers(2, 48).map(lambda k: k / 16)


def preset(topic: str, name: str) -> dict:
    """One of the inputs the site shows, so that what a lesson says about it is checked."""
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def traced(run):
    """Call `run(tracer)` and return its result together with the events it recorded."""
    out = io.StringIO()
    result = run(Tracer(out))
    return result, [json.loads(line) for line in out.getvalue().splitlines()]


def series(events, name: str) -> list[float]:
    return [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == name]


def variable(events, name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


def inside(events, plane) -> bool:
    """Is every position a point was given inside the plane?"""
    return all(
        plane["x_min"] <= e["x"] <= plane["x_max"] and plane["y_min"] <= e["y"] <= plane["y_max"]
        for e in events if e["op"] in ("plane.add", "plane.move")
    )


# -- momentum and Adam -----------------------------------------------------------------------------------

surfaces = st.one_of(
    st.tuples(sixteenth, sixteenth, steepness, steepness, st.just(0.0)).map(list),  # a bowl
    st.tuples(sixteenth, sixteenth, steepness, steepness.map(lambda b: -b), st.just(0.25)).map(list),  # a saddle
)
NAMES = ["plain", "momentum", "Adam"]


def run_race(surface, start, methods, tolerance, max_steps):
    def run(t):
        plane = t.plane("landscape", BOWL_PLANE)
        chart = t.plot("value", NAMES[: len(methods)])
        return ma.race(plane, chart, t, surface, start, NAMES[: len(methods)], methods, tolerance, max_steps)

    return traced(run)


def trail(events, name: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plane.extend" and e["name"] == f"{name} trail"]


@given(surface=surfaces, x=sixteenth, y=sixteenth)
def test_gradient_agrees_with_finite_differences(surface, x, y):
    h = 1e-5
    gx, gy = ma.gradient(surface, x, y)
    assert math.isclose(gx, (ma.value(surface, x + h, y) - ma.value(surface, x - h, y)) / (2 * h), abs_tol=1e-5)
    assert math.isclose(gy, (ma.value(surface, x, y + h) - ma.value(surface, x, y - h)) / (2 * h), abs_tol=1e-5)


def textbook_adam(gradients, rate, beta1, beta2, epsilon):
    """Adam for one coordinate as the paper states it, with explicit powers. Return the steps taken."""
    m = v = 0.0
    steps = []
    for t, g in enumerate(gradients, start=1):
        m = beta1 * m + (1 - beta1) * g
        v = beta2 * v + (1 - beta2) * g**2
        steps.append(-rate * (m / (1 - beta1**t)) / (math.sqrt(v / (1 - beta2**t)) + epsilon))
    return steps


@given(
    gradients=st.lists(st.tuples(sixteenth, sixteenth), min_size=1, max_size=30),
    rate=st.sampled_from([0.001, 0.1, 0.5]), beta1=st.sampled_from([0.0, 0.5, 0.9]),
    beta2=st.sampled_from([0.9, 0.999]),
)
def test_adam_steps_match_the_textbook_formula(gradients, rate, beta1, beta2):
    adam = ma.Adam(rate, beta1, beta2, 1e-8)
    steps = [adam.step(gx, gy) for gx, gy in gradients]
    for k in (0, 1):
        expected = textbook_adam([g[k] for g in gradients], rate, beta1, beta2, 1e-8)
        for step, wanted in zip(steps, expected):
            assert math.isclose(step[k], wanted, rel_tol=1e-9, abs_tol=1e-12)
    # No step is much longer than the rate when beta1 is at most the square root of beta2... and never
    # longer than rate / (1 - beta1), whatever the gradients were.
    assert all(abs(s) <= rate / (1 - beta1) * (1 + 1e-9) / math.sqrt(1 - beta2) for step in steps for s in step)


@given(
    gradients=st.lists(st.tuples(sixteenth, sixteenth), min_size=1, max_size=30),
    keep=st.sampled_from([0.0, 0.5, 0.9]),
)
def test_momentum_step_is_a_decaying_sum_of_gradient_steps(gradients, keep):
    """Unrolled, the velocity is the sum over earlier gradients of -rate * keep^(age) * gradient."""
    rate = 0.1
    momentum = ma.Momentum(rate, keep)
    for count, (gx, gy) in enumerate(gradients, start=1):
        vx, vy = momentum.step(gx, gy)
        wanted_x = sum(-rate * keep ** (count - 1 - k) * g[0] for k, g in enumerate(gradients[:count]))
        wanted_y = sum(-rate * keep ** (count - 1 - k) * g[1] for k, g in enumerate(gradients[:count]))
        assert math.isclose(vx, wanted_x, rel_tol=1e-9, abs_tol=1e-12)
        assert math.isclose(vy, wanted_y, rel_tol=1e-9, abs_tol=1e-12)


@settings(max_examples=60, deadline=None)
@given(
    surface=surfaces, start=st.tuples(sixteenth, sixteenth), rate=st.sampled_from([0.01, 0.1, 0.6, 1.2]),
    keep=st.sampled_from([0.0, 0.5, 0.9]), adam_rate=st.sampled_from([0.01, 0.1, 0.5]),
    tolerance=st.sampled_from([0.01, 0.5]), max_steps=st.integers(0, 25),
)
def test_race_properties(surface, start, rate, keep, adam_rate, tolerance, max_steps):
    methods = [ma.Plain(rate), ma.Momentum(rate, keep), ma.Adam(adam_rate, 0.9, 0.999, 1e-8)]
    ends, events = run_race(surface, start, methods, tolerance, max_steps)
    assert inside(events, BOWL_PLANE)

    for name, end in zip(NAMES, ends):
        walk = [start] + trail(events, name)
        values = series(events, name)
        assert end == walk[-1] and len(walk) == len(values) <= max_steps + 1
        assert values == [ma.value(surface, x, y) for x, y in walk]
        # A method stops early only where the slope is below the tolerance, and never walks on from such a place.
        slopes = [math.hypot(*ma.gradient(surface, x, y)) for x, y in walk]
        assert all(slope >= tolerance * (1 - 1e-12) for slope in slopes[:-1])
        settled = variable(events, f"{name} settled after")
        if len(walk) < max_steps + 1:
            assert slopes[-1] < tolerance * (1 + 1e-12) and settled == [len(walk) - 1]
        else:
            assert settled in ([], [max_steps])

    # Plain descent is the textbook update, held at the edges of the map.
    x, y = start
    for position in trail(events, "plain"):
        gx, gy = ma.gradient(surface, x, y)
        x = min(max(x - rate * gx, -2), 2)
        y = min(max(y - rate * gy, -2), 2)
        assert position == (x, y)
    # With nothing kept from earlier steps, momentum is plain descent.
    if keep == 0.0:
        assert trail(events, "momentum") == trail(events, "plain")


@given(surface=surfaces, start=st.tuples(sixteenth, sixteenth), scale=st.sampled_from([0.25, 4.0, 64.0]))
def test_adam_takes_the_same_path_whatever_the_scale_of_the_function(surface, start, scale):
    """Scaling the function scales every slope, and Adam divides that scale out again (up to epsilon)."""
    scaled = surface[:2] + [scale * c for c in surface[2:]]
    one, _ = run_race(surface, start, [ma.Adam(0.1, 0.9, 0.999, 1e-12)], 0.0, 12)
    other, _ = run_race(scaled, start, [ma.Adam(0.1, 0.9, 0.999, 1e-12)], 0.0, 12)
    assert math.isclose(one[0][0], other[0][0], abs_tol=1e-6) and math.isclose(one[0][1], other[0][1], abs_tol=1e-6)


def test_momentum_and_adam_presets_do_what_the_lesson_says():
    def run(name):
        _, events = traced(lambda t: ma.run(preset("optimization/momentum-and-adam", name), t))
        return events, {n: series(events, n) for n in NAMES}, {n: trail(events, n) for n in NAMES}

    # The valley floor is y = 0 and its lowest point is at x = 1.3.
    events, values, trails = run("valley")
    plain = trails["plain"]
    assert all(a[1] * b[1] < 0 for a, b in zip(plain[:12], plain[1:13]))  # zig-zag across the floor
    assert len(plain) == 40 and plain[-1][0] < 1.0  # out of steps, still short of the bottom
    assert variable(events, "momentum settled after") == [31] and abs(trails["momentum"][-1][0] - 1.3) < 0.1
    # Adam's first step is its rate along x and along y, whatever the slopes: it sets off diagonally.
    adam = [(-1.8, 0.6)] + trails["Adam"]
    assert math.isclose(adam[1][0], -1.6, abs_tol=1e-6) and math.isclose(adam[1][1], 0.4, abs_tol=1e-6)
    assert max(x for x, _ in adam) > 1.5  # and it overshoots the bottom before coming back
    assert values["plain"][10] > 4 * values["momentum"][10]

    # The saddle point is (0, 0) with value 0; the troughs are at y = 1 and y = -1 with value -0.25.
    events, values, trails = run("saddle")
    assert abs(trails["plain"][-1][1]) < 0.2 and values["plain"][-1] > -0.02
    assert values["momentum"][-1] < -0.249 and values["Adam"][-1] < -0.23
    assert trails["Adam"][9][1] > 0.9 and trails["momentum"][9][1] < 0.05 and trails["plain"][9][1] < 0.02

    # An easy bowl: plain descent settles first, and the other two are still moving when the steps run out.
    events, values, trails = run("easy-bowl")
    assert variable(events, "plain settled after") == [20]
    assert not variable(events, "momentum settled after") and not variable(events, "Adam settled after")
    assert max(x for x, _ in trails["momentum"]) > 1.5 and max(x for x, _ in trails["Adam"]) > 0.9  # past x = 0.4

    # Three times steeper: the other two are thrown from edge to edge, and Adam's path does not change.
    _, _, flat = run("valley")
    events, values, trails = run("steeper")
    assert all(abs(y) == 2 for _, y in trails["plain"]) and all(abs(y) == 2 for _, y in trails["momentum"])
    assert all(math.isclose(a[0], b[0], abs_tol=1e-6) and math.isclose(a[1], b[1], abs_tol=1e-6)
               for a, b in zip(trails["Adam"], flat["Adam"]))


# -- ant colony ------------------------------------------------------------------------------------------

places = st.lists(
    st.tuples(st.integers(0, 16), st.integers(0, 16)), min_size=3, max_size=7, unique=True,
).map(lambda cells: [(x / 16, y / 16) for x, y in cells])


def run_colony(points, ants, iterations, alpha, beta, evaporation, deposit, seed):
    def run(t):
        plane = t.plane("map", UNIT_SQUARE)
        cities = [plane.add(x, y, label=str(k)) for k, (x, y) in enumerate(points)]
        chart = t.plot("length", ["best", "mean"])
        return aco.ant_colony(plane, chart, t, cities, ants, iterations, alpha, beta, evaporation, deposit, Prng(seed))

    return traced(run)


def round_trip(points, tour) -> float:
    return sum(math.dist(points[a], points[b]) for a, b in zip(tour, tour[1:] + tour[:1]))


def shortest_round_trip(points) -> float:
    """Every tour, tried in turn."""
    rest = range(1, len(points))
    return min(round_trip(points, [0, *order]) for order in itertools.permutations(rest))


@settings(max_examples=60, deadline=None)
@given(
    points=places, ants=st.integers(1, 4), iterations=st.integers(1, 5), alpha=st.integers(0, 3),
    beta=st.integers(0, 3), evaporation=st.sampled_from([0.1, 0.5, 1.0]), deposit=st.sampled_from([0.5, 4.0]),
    seed=seeds,
)
def test_ant_colony_properties(points, ants, iterations, alpha, beta, evaporation, deposit, seed):
    (best_tour, best_length), events = run_colony(points, ants, iterations, alpha, beta, evaporation, deposit, seed)
    n = len(points)

    # Every ant's tour visits every city exactly once.
    tours = [e["points"] for e in events if e["op"] == "plane.path" and e["name"] == "ant tour" and e["closed"]]
    assert len(tours) == ants * iterations
    assert all(sorted(map(tuple, tour)) == sorted(points) for tour in tours)

    # The answer is the shortest of them, measured independently, and no shorter than the true optimum.
    lengths = [sum(math.dist(a, b) for a, b in zip(tour, tour[1:] + tour[:1])) for tour in tours]
    assert sorted(best_tour) == list(range(n))
    assert math.isclose(best_length, round_trip(points, best_tour), rel_tol=1e-12)
    assert math.isclose(best_length, min(lengths), rel_tol=1e-12)
    assert best_length >= shortest_round_trip(points) * (1 - 1e-12)

    # The chart: the best so far never rises, and the mean of an iteration is never below it.
    best = series(events, "best")
    mean = series(events, "mean")
    assert len(best) == len(mean) == iterations and best[-1] == best_length
    assert all(later <= earlier for earlier, later in zip(best, best[1:]))
    assert all(m >= b * (1 - 1e-12) for m, b in zip(mean, best))
    for k in range(iterations):
        assert math.isclose(mean[k], sum(lengths[k * ants : (k + 1) * ants]) / ants, rel_tol=1e-12)

    # The best tour drawn at the end is the answer.
    drawn = [e["points"] for e in events if e["op"] == "plane.path" and e["name"] == "best tour"]
    assert [tuple(p) for p in drawn[-1]] == [points[city] for city in best_tour]


@given(points=places, alpha=st.integers(0, 3), beta=st.integers(0, 3), seed=seeds)
def test_a_tour_is_a_permutation_and_uses_one_draw_per_choice(points, alpha, beta, seed):
    t = Tracer.none()
    plane = t.plane("map", UNIT_SQUARE)
    cities = [plane.add(x, y) for x, y in points]
    n = len(points)
    lengths = aco.road_lengths([x for x, _ in points], [y for _, y in points])
    trails = [[1.0 + ((i * 7 + j * 3) % 5) for j in range(n)] for i in range(n)]
    prng = Prng(seed)
    tour = aco.build_tour(plane, cities, lengths, trails, alpha, beta, prng)
    assert sorted(tour) == list(range(n))
    # One draw for the start and one for each later city: the next number is the same as after n plain draws.
    fresh = Prng(seed)
    for _ in range(n):
        fresh.next_u64()
    assert prng.next_u64() == fresh.next_u64()


def test_ants_prefer_strong_trails_and_near_cities():
    """From city 0, with everything else equal, the stronger trail and the nearer city are chosen more often."""
    t = Tracer.none()
    plane = t.plane("map", UNIT_SQUARE)
    points = [(0.5, 0.5), (0.5, 0.75), (0.5, 0.0), (0.75, 0.5)]  # city 1 and city 3 are near, city 2 is far
    cities = [plane.add(x, y) for x, y in points]
    lengths = aco.road_lengths([x for x, _ in points], [y for _, y in points])
    trails = [[1.0] * 4 for _ in range(4)]
    trails[0][3] = trails[3][0] = 3.0  # and the road to city 3 has the strong trail
    prng = Prng(5)
    first = {1: 0, 2: 0, 3: 0}
    for _ in range(4000):
        tour = aco.build_tour(plane, cities, lengths, trails, 1, 1, prng)
        if tour[0] == 0:
            first[tour[1]] += 1
    # Appeals are 1 * 4, 1 * 2 and 3 * 4, so the chances are 4 : 2 : 12.
    total = sum(first.values())
    assert abs(first[1] / total - 4 / 18) < 0.05
    assert abs(first[2] / total - 2 / 18) < 0.05
    assert abs(first[3] / total - 12 / 18) < 0.05


def test_the_trail_picture_is_strongest_on_the_road_and_empty_away_from_it():
    xs, ys = [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]
    trails = [[0.0, 2.0, 0.5], [2.0, 0.0, 1.0], [0.5, 1.0, 0.0]]
    assert aco.trail_near(xs, ys, trails, 0.5, 0.0) == 2.0  # on the road between cities 0 and 1
    assert aco.trail_near(xs, ys, trails, 0.0, 0.5) == 0.5
    assert aco.trail_near(xs, ys, trails, 0.5, 0.5) == 1.0  # on the diagonal road
    assert aco.trail_near(xs, ys, trails, 0.25, 0.25) == 0.0  # between roads
    assert 0.0 < aco.trail_near(xs, ys, trails, 0.5, 0.02) < 2.0  # fading beside the road
    assert aco.power(1.5, 0) == 1.0 and aco.power(1.5, 3) == 1.5 * 1.5 * 1.5


def test_ant_colony_presets_do_what_the_lesson_says():
    settings_ = preset("optimization/ant-colony", "eight-cities")
    points = [(c["x"], c["y"]) for c in settings_["cities"]]
    optimum = shortest_round_trip(points)

    def run(name):
        _, events = traced(lambda t: aco.run(preset("optimization/ant-colony", name), t))
        return series(events, "best"), series(events, "mean"), events

    # The colony finds the shortest tour by the fourth iteration, and in the last three every ant walks it.
    best, mean, events = run("eight-cities")
    assert best[0] > 3.2 and math.isclose(best[3], optimum) and best[2] > optimum + 0.1
    assert all(math.isclose(m, optimum) for m in mean[-3:])
    # Nearest neighbour does not find it from any start.
    for start in range(8):
        tour = [start]
        while len(tour) < 8:
            here = points[tour[-1]]
            tour.append(min((c for c in range(8) if c not in tour), key=lambda c: math.dist(here, points[c])))
        assert round_trip(points, tour) > optimum + 0.15

    # Trails ignored: the first iteration is the same. One ant stumbles on the shortest tour in iteration 11,
    # but the mean never comes down: no ant is any likelier to walk it afterwards.
    ignored_best, ignored_mean, _ = run("no-trail")
    assert ignored_best[0] == best[0] and ignored_mean[0] == mean[0]
    assert ignored_best[9] > optimum + 0.3 and math.isclose(ignored_best[10], optimum)
    assert min(ignored_mean) > 3.1 and sum(ignored_mean[-4:]) / 4 > 3.3

    # Distance ignored: the tours are long and the best found is well short of the optimum.
    blind_best, blind_mean, _ = run("trail-only")
    assert blind_best[-1] > optimum + 0.4 and min(blind_mean) > 3.7

    # Lock-in: from the seventh iteration every ant walks one tour, which is longer than the best seen.
    stuck_best, stuck_mean, events = run("lock-in")
    fourth = variable(events, "tour length")[15:20]
    # In the fourth iteration one ant finds the best tour of the run, and two walk the tour that wins.
    assert sum(math.isclose(v, stuck_best[-1]) for v in fourth) == 1
    assert sum(math.isclose(v, stuck_mean[-1]) for v in fourth) == 2 and stuck_best[2] > stuck_best[3]
    assert len(set(stuck_mean[6:])) == 1 and stuck_mean[5] != stuck_mean[6] and stuck_mean[-1] > stuck_best[-1] + 0.4
    assert stuck_best[-1] > optimum + 0.4


# -- differential evolution ------------------------------------------------------------------------------

de_surfaces = st.tuples(
    sixteenth, sixteenth, steepness, steepness, st.sampled_from([0.0, 0.5, 1.5]), st.sampled_from([3.0, 6.0]),
).map(list)


def run_de(surface, size, generations, weight, crossover, detailed, seed):
    def run(t):
        plane = t.plane("landscape", BOWL_PLANE)
        chart = t.plot("value", ["best", "mean"])
        return de.differential_evolution(
            plane, chart, t, surface, size, generations, weight, crossover, detailed, Prng(seed)
        )

    return traced(run)


@given(size=st.integers(4, 9), seed=seeds)
def test_donors_are_three_different_members_and_never_the_target(size, seed):
    prng = Prng(seed)
    for target in range(size):
        donors = de.pick_donors(prng, size, target)
        assert len(set(donors)) == 3 and target not in donors and all(0 <= d < size for d in donors)


@given(surface=de_surfaces, x=sixteenth, y=sixteenth)
def test_the_surface_is_lowest_at_its_centre(surface, x, y):
    reference = (
        surface[2] * (x - surface[0]) ** 2 + surface[3] * (y - surface[1]) ** 2
        + surface[4] * (2 - math.cos(surface[5] * (x - surface[0])) - math.cos(surface[5] * (y - surface[1])))
    )
    assert math.isclose(de.value(surface, x, y), reference, rel_tol=1e-9, abs_tol=1e-9)
    assert de.value(surface, x, y) >= de.value(surface, surface[0], surface[1]) == 0.0


@settings(max_examples=60, deadline=None)
@given(
    surface=de_surfaces, size=st.integers(4, 8), generations=st.integers(0, 6),
    weight=st.sampled_from([0.3, 0.7, 1.5]), crossover=st.sampled_from([0.0, 0.5, 1.0]),
    detailed=st.sampled_from([0, 1, 10]), seed=seeds,
)
def test_differential_evolution_properties(surface, size, generations, weight, crossover, detailed, seed):
    (x, y), events = run_de(surface, size, generations, weight, crossover, detailed, seed)
    assert inside(events, BOWL_PLANE)

    # Selection never lets a member get worse, so neither the best nor the mean can rise.
    best = series(events, "best")
    mean = series(events, "mean")
    assert len(best) == len(mean) == generations + 1
    assert all(later <= earlier for earlier, later in zip(best, best[1:]))
    assert all(later <= earlier + 1e-12 for earlier, later in zip(mean, mean[1:]))

    # Replay the members from the trace: the chart and the answer are what their positions say.
    where = {}
    final = None
    for e in events:
        if e["op"] == "plane.add" and e["label"] is None or e["op"] == "plane.move":
            assert e["op"] == "plane.add" or e["point"] in where  # only members ever move
            where[e["point"]] = (e["x"], e["y"])
        elif e["op"] == "plane.mark" and e["state"] == "path":
            final = e["points"][0]
    values = [de.value(surface, *position) for position in where.values()]
    assert len(where) == size and best[-1] == min(values) == de.value(surface, x, y)
    assert where[final] == (x, y)

    # Every trial is shown and then taken away again, in the generations traced in full.
    trials = [e["point"] for e in events if e["op"] == "plane.add" and e["label"] == "trial"]
    assert len(trials) == size * min(detailed, generations)
    assert [p for e in events if e["op"] == "plane.remove" for p in e["points"]] == trials

    # A trial shares at least one coordinate with its mutant (held at the edge), and all of them when
    # crossover is certain; any other coordinate is its target's.
    events_by_trial = iter(events)
    position = {}
    for e in events_by_trial:
        if e["op"] in ("plane.add", "plane.move"):
            if e["op"] == "plane.add" and e["label"] == "trial":
                mutant = tuple(min(max(c, -2), 2) for c in mutation[1])
                from_mutant = [e["x"] == mutant[0], e["y"] == mutant[1]]
                from_target = [e["x"] == position[target][0], e["y"] == position[target][1]]
                assert any(from_mutant) and all(m or f for m, f in zip(from_mutant, from_target))
                if crossover == 1.0:
                    assert all(from_mutant)
            else:
                position[e["point"]] = (e["x"], e["y"])
        elif e["op"] == "plane.mark" and e["state"] == "active":
            target = e["points"][0]
        elif e["op"] == "plane.path" and e["name"] == "difference" and e["points"]:
            difference = [tuple(p) for p in e["points"]]
            assert all(p in position.values() for p in difference)
        elif e["op"] == "plane.path" and e["name"] == "mutation" and e["points"]:
            mutation = [tuple(p) for p in e["points"]]
            # The mutant is its base donor plus the weighted difference of the other two.
            assert mutation[0] in position.values()
            for k in (0, 1):
                wanted = mutation[0][k] + weight * (difference[1][k] - difference[0][k])
                assert math.isclose(mutation[1][k], wanted, abs_tol=1e-12)


@settings(max_examples=30, deadline=None)
@given(surface=de_surfaces, size=st.integers(4, 8), weight=st.sampled_from([0.3, 0.7]), seed=seeds)
def test_tracing_in_full_or_in_brief_gives_the_same_answer(surface, size, weight, seed):
    full, _ = run_de(surface, size, 6, weight, 0.9, 6, seed)
    brief, events = run_de(surface, size, 6, weight, 0.9, 0, seed)
    assert full == brief
    # In brief, the only evaluations shown are the first ones, and no donor, mutant or trial is drawn.
    assert sum(e["op"] == "plane.probe" for e in events) == size
    assert not any(e["op"] in ("plane.path", "plane.remove") for e in events)


def test_differential_evolution_presets_do_what_the_lesson_says():
    def run(name):
        _, events = traced(lambda t: de.run(preset("optimization/differential-evolution", name), t))
        members = {}
        for e in events:
            if e["op"] == "plane.add" and e["label"] is None or e["op"] == "plane.move":
                members[e["point"]] = (e["x"], e["y"])
        answer = next(e["points"][0] for e in events if e["op"] == "plane.mark" and e["state"] == "path")
        moves = sum(e["op"] == "plane.move" for e in events)
        return members[answer], series(events, "best"), series(events, "mean"), list(members.values()), moves

    # One bowl, lowest at (0.5, -0.4): six members close in on it.
    (x, y), best, mean, members, moves = run("bowl")
    assert best[0] > 1.3 and best[-1] < 1e-4 and all(math.dist(m, (0.5, -0.4)) < 0.05 for m in members)

    # Many dips: eight members reach the deepest one, at the centre.
    (x, y), best, mean, members, moves = run("many-dips")
    assert best[-1] < 1e-6 and mean[-1] < 1e-5 and all(math.dist(m, (0.5, -0.4)) < 0.001 for m in members)
    assert moves == 94  # of 240 trials

    # Four members, everything else the same: one trial is accepted in generation 2, and none after it.
    (x, y), best, mean, members, moves = run("four-members")
    assert mean[0] == mean[1] > mean[2] and len(set(best[2:])) == 1 and len(set(mean[2:])) == 1 and best[-1] > 0.3
    assert moves == 1 and math.dist((x, y), (0.5, -0.4)) > 0.9
    assert min(math.dist(a, b) for a, b in itertools.combinations(members, 2)) > 0.7  # and they are far apart
    # Every trial the population could still make: 6 orders of donors and 3 ways to cross for each target.
    # Only six would be an improvement, and none of those takes both coordinates from the mutant.
    surface = preset("optimization/differential-evolution", "four-members")["surface"]
    improving = []
    for target in range(4):
        tx, ty = members[target]
        for base, first, second in itertools.permutations([k for k in range(4) if k != target]):
            mx = members[base][0] + 0.7 * (members[first][0] - members[second][0])
            my = members[base][1] + 0.7 * (members[first][1] - members[second][1])
            for kind, trial in (("both", (mx, my)), ("x", (mx, ty)), ("y", (tx, my))):
                trial = tuple(min(max(c, -2), 2) for c in trial)
                if de.value(surface, *trial) < de.value(surface, tx, ty) - 1e-9:
                    improving.append(kind)
    assert len(improving) == 6 and "both" not in improving

    # A small weight: all four members end on one spot, which is not the bottom of any dip.
    (x, y), best, mean, members, moves = run("small-weight")
    assert max(math.dist(a, b) for a in members for b in members) < 1e-3
    assert math.isclose(best[-1], mean[-1], abs_tol=1e-4) and 0.5 < best[-1] < 0.56
    surface = preset("optimization/differential-evolution", "small-weight")["surface"]
    assert best[-1] > de.value(surface, 0.5, -0.4 + 2 * math.pi / 6) + 0.2  # the bottom of the dip it sits in


# -- Held-Karp -------------------------------------------------------------------------------------------


@st.composite
def complete_graphs(draw, max_cities=7):
    n = draw(st.integers(2, max_cities))
    directed = draw(st.booleans())
    weight = st.integers(1, 30)
    edges = [[u, v, draw(weight)] for u in range(n) for v in (range(n) if directed else range(u + 1, n)) if u != v]
    edges = draw(st.permutations(edges))
    return {"directed": directed, "nodes": [{"label": "ABCDEFG"[k]} for k in range(n)], "edges": edges}


def distances(graph) -> list[list[int]]:
    n = len(graph["nodes"])
    d = [[0] * n for _ in range(n)]
    for u, v, w in graph["edges"]:
        d[u][v] = w
        if not graph["directed"]:
            d[v][u] = w
    return d


def tour_length(d, tour) -> int:
    return sum(d[a][b] for a, b in zip(tour, tour[1:]))


def run_held_karp(graph):
    return traced(lambda t: hk.held_karp(t.graph("cities", graph), t))


@settings(max_examples=120, deadline=None)
@given(graph=complete_graphs())
def test_held_karp_matches_trying_every_tour(graph):
    (length, tour), events = run_held_karp(graph)
    d = distances(graph)
    n = len(d)
    assert length == min(tour_length(d, [0, *order, 0]) for order in itertools.permutations(range(1, n)))
    # The tour starts and ends at city 0, visits every other city once, and has the length claimed.
    assert tour[0] == tour[-1] == 0 and sorted(tour[1:-1]) == list(range(1, n))
    assert tour_length(d, tour) == length
    # The picture agrees: the roads marked are the tour's, and the list shows the tour.
    marked = [(e["u"], e["v"]) for e in events if e["op"] == "graph.edge"]
    assert sorted(marked) == sorted(zip(tour, tour[1:]))
    assert [e["value"] for e in events if e["op"] == "seq.push_back"] == tour
    assert variable(events, "tour length") == [length]


@settings(max_examples=60, deadline=None)
@given(graph=complete_graphs(max_cities=6))
def test_every_cell_is_the_shortest_path_through_exactly_its_set(graph):
    _, events = run_held_karp(graph)
    d = distances(graph)
    n = len(d)
    table = next(e for e in events if e["op"] == "grid.new")
    assert table["rows"] == n - 1 and table["cols"] == 2 ** (n - 1) - 1
    cells = {(e["r"], e["c"]): e["value"] for e in events if e["op"] == "grid.set"}
    column = 0
    for size in range(1, n):
        for cities in sorted(itertools.combinations(range(1, n), size), key=lambda c: sum(1 << k for k in c)):
            for last in cities:
                others = [c for c in cities if c != last]
                shortest = min(tour_length(d, [0, *order, last]) for order in itertools.permutations(others))
                assert cells.pop((last - 1, column)) == shortest
            column += 1
    assert not cells  # and nothing else was written: a city outside the set cannot be its last


def test_set_labels():
    t = Tracer.none()
    g = t.graph("cities", preset("dynamic-programming/held-karp-tsp", "six-cities")["graph"])
    assert hk.set_label(g, 0b000010) == "B" and hk.set_label(g, 0b101010) == "BDF"
    assert hk.set_label(g, 0b011110) == "-F" and hk.set_label(g, 0b111110) == "all"
    assert [hk.count_cities(s) for s in (0, 1, 0b1010, 0b111110)] == [0, 1, 2, 5]


def test_held_karp_presets_do_what_the_lesson_says():
    def run(name):
        graph = preset("dynamic-programming/held-karp-tsp", name)["graph"]
        (length, tour), events = run_held_karp(graph)
        return length, tour, events, distances(graph)

    length, tour, events, d = run("four-cities")
    every_tour = sorted(tour_length(d, [0, *p, 0]) for p in itertools.permutations([1, 2, 3]))
    assert length == 14 and every_tour == [14, 14, 18, 18, 22, 22]

    # Nearest neighbour from A: always the closest city not yet visited. It ends up four longer,
    # because it has to come home by the longest road on the map.
    length, tour, events, d = run("five-cities")
    greedy = [0]
    while len(greedy) < 5:
        greedy.append(min((c for c in range(5) if c not in greedy), key=lambda c: d[greedy[-1]][c]))
    assert length == 26 and tour == [0, 2, 4, 3, 1, 0] and greedy == [0, 2, 4, 1, 3]
    assert tour_length(d, greedy + [0]) == 30 and d[3][0] == max(max(row) for row in d)
    # No step of the greedy walk was a toss-up between two cities equally near.
    for k in range(1, 4):
        nearest = sorted(d[greedy[k - 1]][c] for c in range(5) if c not in greedy[:k])
        assert nearest[0] < nearest[1]
    assert sum(e["op"] == "grid.set" for e in events) == 32 and sum(e["op"] == "grid.get" for e in events) == 52

    # One-way streets: the best tour costs 15, and the same loop driven the other way costs 24.
    length, tour, events, d = run("one-way")
    assert length == 15 and tour == [0, 3, 1, 2, 0] and tour_length(d, tour[::-1]) == 24

    # Six cities: 31 sets and 80 cells, of which only the 20 for sets of two show their candidates.
    length, tour, events, d = run("six-cities")
    assert length == min(tour_length(d, [0, *p, 0]) for p in itertools.permutations(range(1, 6)))
    assert sum(e["op"] == "grid.set" for e in events) == 80
    assert sum(e["op"] == "grid.get" for e in events) == 20 + 5
    assert sum(e["op"] == "note" for e in events) == 1
