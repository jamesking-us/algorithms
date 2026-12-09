"""Forest fires, Schelling segregation, SIR epidemics, Lotka-Volterra, marching squares, diamond-square, Worley noise
and Gray-Scott reaction-diffusion, checked against independent references."""

import collections
import io
import json
import math

import numpy as np
from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.simulation import diamond_square as ds
from topics.simulation import forest_fire_model as ff
from topics.simulation import gray_scott as gs
from topics.simulation import marching_squares as ms
from topics.simulation import predator_prey as pp
from topics.simulation import schelling_segregation as sch
from topics.simulation import sir_epidemic as sir
from topics.simulation import worley_noise as wn

seeds = st.integers(0, 10**6)


def events_of(run, data: dict) -> list[dict]:
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def generated(topic: str):
    return seeds.map(lambda seed: GENERATORS[topic](Prng(seed)))


def variable(events: list[dict], name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


def series(events: list[dict], name: str) -> list[tuple[float, float]]:
    return [(e["x"], e["y"]) for e in events if e["op"] == "plot.add" and e["series"] == name]


def final_marks(events: list[dict]) -> dict[tuple[int, int], str]:
    marks = {}
    for e in events:
        if e["op"] == "grid.mark":
            marks[(e["r"], e["c"])] = e["state"]
    return marks


# -- forest fire -----------------------------------------------------------------------------------------

def forest_reference(data: dict) -> list[list[str]]:
    """The model on a dictionary of cells, written as rules on sets: the state each cell ends in, as a letter."""
    prng = Prng(data["seed"])
    rows, cols = data["rows"], data["cols"]
    state = {}
    for r in range(rows):
        for c in range(cols):
            state[r, c] = "T" if prng.next_int(100) < data["density"] else "."
    for r, c in data.get("fires", []):
        state[r, c] = "*"
    for _ in range(data["generations"]):
        burning = {cell for cell, s in state.items() if s == "*"}
        new = {}
        for r in range(rows):
            for c in range(cols):
                s = state[r, c]
                if s == "*":
                    new[r, c] = "."
                elif s == "T":
                    near = {(r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)} & burning
                    new[r, c] = "*" if near or prng.next_double() < data["lightning"] else "T"
                else:
                    new[r, c] = "T" if prng.next_double() < data["grow"] else "."
        state = new
        if "*" not in state.values() and data["grow"] == 0 and data["lightning"] == 0:
            break
    return [[state[r, c] for c in range(cols)] for r in range(rows)]


@given(data=generated("simulation/forest-fire-model"))
def test_forest_fire_matches_set_based_reference(data):
    expected = forest_reference(data)
    events = events_of(ff.run, data)
    marks = final_marks(events)
    letter = {"done": "T", "path": "*", "frontier": "*", "idle": "."}
    shown = [[letter[marks.get((r, c), "idle")] for c in range(data["cols"])] for r in range(data["rows"])]
    assert shown == expected
    assert series(events, "trees")[-1][1] == sum(row.count("T") for row in expected)
    assert series(events, "burning")[-1][1] == sum(row.count("*") for row in expected)


@given(data=generated("simulation/forest-fire-model"))
def test_fire_without_growth_burns_exactly_the_trees_joined_to_it(data):
    data = data | {"grow": 0.0, "lightning": 0.0, "generations": data["rows"] * data["cols"] + 1}
    prng = Prng(data["seed"])
    start = ff.starting_forest(data, prng)
    reached = {(r, c) for r, c in data["fires"]}
    frontier = collections.deque(reached)
    while frontier:
        r, c = frontier.popleft()
        for nr, nc in ((r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)):
            if (0 <= nr < data["rows"] and 0 <= nc < data["cols"] and (nr, nc) not in reached
                    and start[nr][nc] == ff.TREE):
                reached.add((nr, nc))
                frontier.append((nr, nc))
    t = Tracer.none()
    forest = t.grid("forest", {"cells": ["." * data["cols"]] * data["rows"]})
    end = ff.forest_fire(forest, t.plot("p", ["trees", "burning"]), t, [row[:] for row in start], 0.0, 0.0,
                         data["generations"], prng)
    for r in range(data["rows"]):
        for c in range(data["cols"]):
            assert end[r][c] == (ff.EMPTY if (r, c) in reached else start[r][c])


# -- Schelling segregation -------------------------------------------------------------------------------

def like_neighbours(town: list[list[int]], r: int, c: int) -> tuple[int, int]:
    """Same-group and occupied neighbours, from the 3 by 3 block around the cell, minus the cell itself."""
    block = [town[i][j] for i in range(max(0, r - 1), min(len(town), r + 2))
             for j in range(max(0, c - 1), min(len(town), c + 2))]
    occupied = sum(1 for x in block if x != sch.EMPTY) - 1
    same = block.count(town[r][c]) - 1
    return same, occupied


@given(data=generated("simulation/schelling-segregation"))
def test_schelling_moves_agents_into_empty_cells_and_stops_only_when_all_are_content(data):
    events = events_of(sch.run, data)
    n = data["size"]
    group_of = {"visited": 1, "active": 2}
    town = [[sch.EMPTY] * n for _ in range(n)]
    moving = None
    for e in events:
        if e["op"] != "grid.mark":
            continue
        r, c, state = e["r"], e["c"], e["state"]
        if state == "target":
            assert town[r][c] != sch.EMPTY
            moving = town[r][c]
        elif state == "idle":
            town[r][c] = sch.EMPTY
        else:
            if moving is not None:
                assert town[r][c] == sch.EMPTY and group_of[state] == moving  # the mover lands on an empty cell
                moving = None
            town[r][c] = group_of[state]
    assert sum(row.count(1) for row in town) == data["blue"]
    assert sum(row.count(2) for row in town) == data["orange"]
    agents = [(r, c) for r in range(n) for c in range(n) if town[r][c] != sch.EMPTY]
    totals = [like_neighbours(town, r, c) for r, c in agents]
    occupied = sum(o for _, o in totals)
    expected = 100.0 * sum(s for s, _ in totals) / occupied if occupied else 100.0
    assert math.isclose(series(events, "similar neighbours")[-1][1], expected)
    if any(e["op"] == "note" for e in events):
        assert all(same * 100 >= data["similar"] * occupied for same, occupied in totals)


# -- SIR epidemic ----------------------------------------------------------------------------------------

def sir_reference(r0: float, gamma: float, start: tuple[float, float, float], days: int) -> list[list[float]]:
    """The equations integrated with 64 RK4 steps a day, written with vectors: S, I and R at the end of each day."""
    b = r0 * gamma

    def f(y):
        s, i, _ = y
        return np.array([-b * s * i, b * s * i - gamma * i, gamma * i])

    y = np.array(start, dtype=float)
    h = 1 / 64
    out = [list(y)]
    for _ in range(days):
        for _ in range(64):
            k1 = f(y)
            k2 = f(y + h / 2 * k1)
            k3 = f(y + h / 2 * k2)
            k4 = f(y + h * k3)
            y = y + h / 6 * (k1 + 2 * k2 + 2 * k3 + k4)
        out.append(list(y))
    return out


@given(data=generated("simulation/sir-epidemic"))
def test_sir_equations_match_a_finer_integration_and_conserve_people(data):
    events = events_of(sir.run, data)
    model = list(zip(series(events, "S model"), series(events, "I model"), series(events, "R model")))
    start = tuple(point[1] for point in model[0])
    reference = sir_reference(data["r0"], data["gamma"], start, len(model) - 1)
    for day, ((_, s), (_, i), (_, r)) in enumerate(model):
        assert math.isclose(s + i + r, 1.0, abs_tol=1e-12)
        assert np.allclose([s, i, r], reference[day], atol=5e-3)  # RK4 with four steps a day, b up to 6


@given(data=generated("simulation/sir-epidemic"))
def test_sir_grid_only_moves_forward_and_infects_by_contact(data):
    events = events_of(sir.run, data)
    n = data["size"]
    state = {}
    before = None  # the states at the end of the day before, once the days have begun
    day_infected = set()
    for e in events:
        if e["op"] == "plot.add" and e["series"] == "S grid":  # the chart closes each day, from day 0
            before = dict(state)
            day_infected = set()
        if e["op"] != "grid.mark" or before is None:
            if e["op"] == "grid.mark":
                state[e["r"], e["c"]] = e["state"]
            continue
        cell, new = (e["r"], e["c"]), e["state"]
        old = state.get(cell, "idle")
        if new == "path":
            assert old == "idle" and cell not in day_infected  # only the susceptible catch it, once a day
            day_infected.add(cell)
            if data["mixing"] == "neighbours":
                r, c = cell
                assert any(before.get(near) == "path" for near in ((r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)))
        if new == "done":
            assert old == "path" and before.get(cell) == "path"  # recovery only after a full day infected
        state[cell] = new
    counts = collections.Counter(state.get((r, c), "idle") for r in range(n) for c in range(n))
    last = {name: series(events, name)[-1][1] for name in ("S grid", "I grid", "R grid")}
    assert math.isclose(last["S grid"] * n * n, counts["idle"], abs_tol=1e-9)
    assert math.isclose(last["I grid"] * n * n, counts["path"], abs_tol=1e-9)
    assert math.isclose(last["R grid"] * n * n, counts["done"] + counts["visited"], abs_tol=1e-9)


# -- predator-prey ---------------------------------------------------------------------------------------

@settings(deadline=None)
@given(alpha=st.sampled_from([0.5, 1.0, 1.5]), beta=st.sampled_from([0.05, 0.1]),
       gamma=st.sampled_from([0.5, 1.0, 1.5]), delta=st.sampled_from([0.05, 0.075]),
       prey=st.integers(2, 30), predators=st.integers(2, 15), euler=st.booleans())
def test_rk4_orbit_matches_a_finer_solution_and_keeps_v(alpha, beta, gamma, delta, prey, predators, euler):
    data = {"alpha": alpha, "beta": beta, "gamma": gamma, "delta": delta, "prey": float(prey),
            "predators": float(predators), "step": 0.05, "steps": 60, "euler": euler,
            "plane": {"x_min": 0, "x_max": 80, "y_min": 0, "y_max": 50}}
    events = events_of(pp.run, data)
    prey_curve = series(events, "prey")
    predator_curve = series(events, "predators")

    def slope(x, y):
        return complex(alpha * x - beta * x * y, delta * x * y - gamma * y)

    z = complex(prey, predators)  # x + iy, so the four stages are one line each
    h = 0.05 / 16
    for step in range(1, 61):
        for _ in range(16):
            k1 = slope(z.real, z.imag)
            k2 = slope((z + h / 2 * k1).real, (z + h / 2 * k1).imag)
            k3 = slope((z + h / 2 * k2).real, (z + h / 2 * k2).imag)
            k4 = slope((z + h * k3).real, (z + h * k3).imag)
            z += h / 6 * (k1 + 2 * k2 + 2 * k3 + k4)
        assert math.isclose(prey_curve[step][1], z.real, rel_tol=1e-3)
        assert math.isclose(predator_curve[step][1], z.imag, rel_tol=1e-3)
    v = variable(events, "V (RK4)")
    exact = delta * prey - gamma * math.log(prey) + beta * predators - alpha * math.log(predators)
    assert all(math.isclose(value, exact, rel_tol=1e-3, abs_tol=1e-3) for value in v)
    if euler:
        drift = variable(events, "V (Euler)")
        assert drift[-1] >= exact  # Euler gains V (unless it starts at the equilibrium): it spirals outwards


# -- marching squares ------------------------------------------------------------------------------------

def corner_value(values: list[list[int]], rows: int, x: float, y: float) -> tuple[tuple, float]:
    """The grid edge a point on a grid line lies on, and the field there by linear interpolation along it."""
    if abs(x - round(x)) < 1e-12:
        j = round(x)
        i_top = min(rows - 1, int(rows - y))  # the corner row above the point
        t = (rows - y) - i_top
        return ("v", i_top, j), values[i_top][j] + t * (values[i_top + 1][j] - values[i_top][j])
    i = round(rows - y)
    j = min(len(values[0]) - 2, int(x))
    t = x - j
    return ("h", i, j), values[i][j] + t * (values[i][j + 1] - values[i][j])


@given(data=generated("simulation/marching-squares"))
def test_marching_squares_crosses_every_sign_change_once_from_each_side(data):
    values, level = data["values"], data["level"]
    rows, cols = len(values) - 1, len(values[0]) - 1
    events = events_of(ms.run, data)
    used = collections.Counter()
    for e in events:
        if e["op"] == "plane.path" and e["name"].startswith("piece"):
            ends = []
            for x, y in e["points"]:
                edge, value = corner_value(values, rows, x, y)
                assert math.isclose(value, level, abs_tol=1e-9)
                used[edge] += 1
                ends.append(edge)
            assert ends[0] != ends[1]
    for i in range(rows + 1):
        for j in range(cols + 1):
            inside = values[i][j] >= level
            if j < cols:
                crosses = inside != (values[i][j + 1] >= level)
                assert used[("h", i, j)] == (0 if not crosses else 1 if i in (0, rows) else 2)
            if i < rows:
                crosses = inside != (values[i + 1][j] >= level)
                assert used[("v", i, j)] == (0 if not crosses else 1 if j in (0, cols) else 2)
    cases = {(e["r"], e["c"]): e["value"] for e in events if e["op"] == "grid.set"}
    for r in range(rows):
        for c in range(cols):
            bits = [values[r][c], values[r][c + 1], values[r + 1][c + 1], values[r + 1][c]]
            assert cases[r, c] == int("".join("1" if v >= level else "0" for v in bits), 2)


@given(data=generated("simulation/marching-squares"))
def test_saddle_cells_follow_the_average_of_their_corners(data):
    values, level = data["values"], data["level"]
    rows, cols = len(values) - 1, len(values[0]) - 1
    for r in range(rows):
        for c in range(cols):
            case = ms.case_number(values, r, c, level)
            if case not in (5, 10):
                continue
            middle_inside = sum(values[i][j] for i in (r, r + 1) for j in (c, c + 1)) / 4 >= level
            # A piece cuts off the corner where its two edges meet; that corner is outside when the middle is in.
            corner_of = {frozenset((ms.LEFT, ms.TOP)): (r, c), frozenset((ms.TOP, ms.RIGHT)): (r, c + 1),
                         frozenset((ms.RIGHT, ms.BOTTOM)): (r + 1, c + 1), frozenset((ms.BOTTOM, ms.LEFT)): (r + 1, c)}
            for pair in ms.segments(values, r, c, case, level):
                i, j = corner_of[frozenset(pair)]
                assert (values[i][j] >= level) != middle_inside


# -- diamond-square --------------------------------------------------------------------------------------

@given(data=generated("simulation/diamond-square"))
def test_every_height_is_set_once_within_its_offset_of_the_neighbour_average(data):
    events = events_of(ds.run, data)
    n = data["size"]
    h = {}
    step = amplitude = None
    for e in events:
        if e["op"] == "var" and e["name"] == "step":
            step = e["value"]
        elif e["op"] == "var" and e["name"] == "offsets up to":
            amplitude = e["value"]
        elif e["op"] == "grid.set":
            r, c = e["r"], e["c"]
            assert (r, c) not in h
            if step is None:
                h[r, c] = e["value"]
                continue
            half = step // 2
            if r % step == half and c % step == half:
                around = [(r - half, c - half), (r - half, c + half), (r + half, c - half), (r + half, c + half)]
            else:
                around = [(r + dr, c + dc) for dr, dc in ((-half, 0), (half, 0), (0, -half), (0, half))
                          if 0 <= r + dr < n and 0 <= c + dc < n]
            average = sum(h[cell] for cell in around) / len(around)
            assert abs(e["value"] - average) <= amplitude * (1 + 1e-12) + 1e-12
            h[r, c] = e["value"]
    assert len(h) == n * n
    assert [h[0, 0], h[0, n - 1], h[n - 1, n - 1], h[n - 1, 0]] == data["corners"]
    last = [e for e in events if e["op"] == "plane.field"][-1]
    assert last["values"] == [h[n - 1 - r, c] for r in range(n) for c in range(n)]


@given(seed=seeds, height=st.integers(-5, 5), size=st.sampled_from([3, 5, 9, 17]))
def test_flat_corners_and_no_offsets_stay_flat(seed, height, size):
    data = {"size": size, "corners": [height] * 4, "amplitude": 0.0, "roughness": 0.5, "seed": seed}
    events = events_of(ds.run, data)
    assert all(e["value"] == height for e in events if e["op"] == "grid.set")


# -- Worley noise ----------------------------------------------------------------------------------------

@given(data=generated("simulation/worley-noise"))
def test_worley_samples_match_sorted_distances(data):
    events = events_of(wn.run, data)
    size = data["size"]
    features = [(e["x"], e["y"]) for e in events if e["op"] == "plane.add" and e["label"] != "sample"]
    assert len(features) == data["features"]

    def expected(x, y):
        if data["metric"] == "manhattan":
            d = sorted(abs(x - fx) + abs(y - fy) for fx, fy in features)
        else:
            d = sorted(math.hypot(x - fx, y - fy) for fx, fy in features)
        return d[0] if data["pattern"] == "F1" else (d[1] - d[0] if len(d) > 1 else 0.0)

    for e in events:
        if e["op"] == "grid.set":
            assert math.isclose(e["value"], expected(e["c"] + 0.5, size - e["r"] - 0.5), rel_tol=1e-12, abs_tol=1e-12)
    field = next(e for e in events if e["op"] == "plane.field")
    cols = field["cols"]
    for k, value in enumerate(field["values"]):
        x, y = size * (k % cols) / (cols - 1), size * (k // cols) / (cols - 1)
        assert math.isclose(value, expected(x, y), rel_tol=1e-12, abs_tol=1e-12)


@given(dx=st.floats(-50, 50), dy=st.floats(-50, 50))
def test_euclidean_distance_through_fmath_is_the_square_root(dx, dy):
    assert math.isclose(wn.distance("euclidean", dx, dy), math.hypot(dx, dy), rel_tol=1e-13, abs_tol=1e-150)


# -- Gray-Scott ------------------------------------------------------------------------------------------

def gray_scott_reference(data: dict) -> list[np.ndarray]:
    """The same model with whole-array operations, v at every step that the topic shows, up to the first one
    where v is below 0.01 everywhere."""
    n = data["size"]
    prng = Prng(data["seed"])
    u = np.ones((n, n))
    v = np.zeros((n, n))
    for _ in range(data["drops"]):
        top, left = prng.next_int(n), prng.next_int(n)
        rows = [(top + k) % n for k in range(3)]
        cols = [(left + k) % n for k in range(3)]
        u[np.ix_(rows, cols)] = 0.5
        v[np.ix_(rows, cols)] = 0.5

    def laplacian(a):
        side = np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)
        corner = sum(np.roll(np.roll(a, dr, 0), dc, 1) for dr in (1, -1) for dc in (1, -1))
        return 0.2 * side + 0.05 * corner - a

    shown = [v.copy()]
    for step in range(1, data["steps"] + 1):
        reaction = u * v * v
        u, v = (u + data["du"] * laplacian(u) - reaction + data["feed"] * (1 - u),
                v + data["dv"] * laplacian(v) + reaction - (data["feed"] + data["kill"]) * v)
        if step % data["show_every"] == 0 or step == data["steps"]:
            shown.append(v.copy())
            if v.max() < 0.01:
                break
    return shown


@settings(deadline=None, max_examples=40)
@given(data=generated("simulation/gray-scott"))
def test_gray_scott_matches_whole_array_reference(data):
    events = events_of(gs.run, data)
    fields = [e for e in events if e["op"] == "plane.field"]
    expected = gray_scott_reference(data)
    assert len(fields) == len(expected)
    n = data["size"]
    for field, v in zip(fields, expected):
        shown = np.array(field["values"]).reshape(n, n)[::-1]  # the plane's bottom row is the grid's last row
        assert np.allclose(shown, v, rtol=1e-9, atol=1e-12)


def test_without_drops_nothing_happens():
    data = {"size": 6, "feed": 0.04, "kill": 0.06, "du": 0.4, "dv": 0.2, "drops": 0, "steps": 50, "show_every": 10,
            "seed": 1}
    events = events_of(gs.run, data)
    assert all(value == 0.0 for e in events if e["op"] == "plane.field" for value in e["values"])
    assert [e["value"] for e in events if e["op"] == "var" and e["name"] == "step"] == [0, 10]
    assert sum(1 for e in events if e["op"] == "note") == 1
