"""Game of Life, elementary automata, Langton's ant, percolation, random walks and boids, checked against
independent references."""

import collections
import io
import json
import math
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing import GENERATORS
from topics.simulation import boids as bd
from topics.simulation import elementary_cellular_automaton as eca
from topics.simulation import game_of_life as gol
from topics.simulation import langtons_ant as ant
from topics.simulation import percolation as perc
from topics.simulation import random_walk as rw

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
seeds = st.integers(0, 10**6)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def events_of(run, data: dict) -> list[dict]:
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def final_marks(events: list[dict], structure: str) -> dict[tuple[int, int], str]:
    """Replay the grid marks: the state each cell is left in."""
    marks = {}
    for e in events:
        if e["op"] == "grid.mark" and e["id"] == structure:
            if e["state"] == "idle":
                marks.pop((e["r"], e["c"]), None)
            else:
                marks[(e["r"], e["c"])] = e["state"]
    return marks


def variable(events: list[dict], name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


boards = st.integers(1, 7).flatmap(
    lambda rows: st.integers(1, 7).flatmap(
        lambda cols: st.lists(st.lists(st.booleans(), min_size=cols, max_size=cols), min_size=rows, max_size=rows)))


# -- Game of Life ---------------------------------------------------------------------------------------

def life_reference(alive: set, rows: int, cols: int, wrap: bool) -> set:
    """One generation by counting, for every live cell, a vote for each of its neighbours."""
    votes = collections.Counter()
    for r, c in alive:
        for dr in (-1, 0, 1):
            for dc in (-1, 0, 1):
                if dr == dc == 0:
                    continue
                nr, nc = r + dr, c + dc
                if wrap:
                    votes[(nr % rows, nc % cols)] += 1
                elif 0 <= nr < rows and 0 <= nc < cols:
                    votes[(nr, nc)] += 1
    return {cell for cell, n in votes.items() if n == 3 or (n == 2 and cell in alive)}


def as_set(board: list[list[bool]]) -> set:
    return {(r, c) for r, row in enumerate(board) for c, live in enumerate(row) if live}


@given(board=boards, wrap=st.booleans())
def test_life_step_matches_vote_counting(board, wrap):
    rows, cols = len(board), len(board[0])
    t = Tracer.none()
    grid = t.grid("board", {"cells": ["." * cols] * rows})
    after = gol.step(grid, board, wrap)
    assert as_set(after) == life_reference(as_set(board), rows, cols, wrap)


@given(board=boards, wrap=st.booleans(), generations=st.integers(0, 8))
def test_life_trace_ends_showing_the_final_board(board, wrap, generations):
    rows, cols = len(board), len(board[0])
    cells = ["".join("O" if live else "." for live in row) for row in board]
    data = {"board": {"cells": cells}, "wrap": wrap, "generations": generations}
    events = events_of(gol.run, data)
    expected = as_set(board)
    shown = variable(events, "generation")[-1]
    for _ in range(shown):
        expected = life_reference(expected, rows, cols, wrap)
    marks = final_marks(events, "board")
    assert set(marks) == expected and set(marks.values()) <= {"done"}
    assert variable(events, "population")[-1] == len(expected)
    settled = any(e["op"] == "note" for e in events)
    assert shown == generations or settled
    if settled:  # it stopped because one more generation changes nothing
        assert life_reference(expected, rows, cols, wrap) == expected


def test_life_presets():
    glider = preset("simulation/game-of-life", "glider")
    events = events_of(gol.run, glider)
    start = {(r, c) for r, line in enumerate(glider["board"]["cells"]) for c, ch in enumerate(line) if ch == "O"}
    assert set(final_marks(events, "board")) == start  # after 32 generations the glider is home again
    blinkers = preset("simulation/game-of-life", "oscillators")
    events = events_of(gol.run, blinkers)
    assert len(set(variable(events, "population"))) == 1  # oscillators keep their population here
    soup = events_of(gol.run, preset("simulation/game-of-life", "soup"))
    assert any(e["op"] == "note" for e in soup)


# -- elementary cellular automata ------------------------------------------------------------------------

def automaton_reference(first: list[int], rule: int, rows: int, wrap: bool) -> list[list[int]]:
    """Look each neighbourhood up as a string in the rule written out in binary."""
    table = {format(7 - k, "03b"): bit for k, bit in enumerate(format(rule, "08b"))}
    out = [first]
    for _ in range(rows - 1):
        row = out[-1]
        padded = ([row[-1]] if wrap else [0]) + row + ([row[0]] if wrap else [0])
        out.append([int(table["".join(map(str, padded[c:c + 3]))]) for c in range(len(row))])
    return out


@given(rule=st.integers(0, 255), first=st.lists(st.integers(0, 1), min_size=1, max_size=12),
       rows=st.integers(1, 8), wrap=st.booleans(), detailed=st.integers(0, 8))
def test_automaton_matches_string_lookup(rule, first, rows, wrap, detailed):
    cells = ["".join("O" if x else "." for x in first)] + ["." * len(first)] * (rows - 1)
    data = {"rule": rule, "wrap": wrap, "detailed_rows": detailed, "world": {"cells": cells}}
    expected = automaton_reference(first, rule, rows, wrap)
    events = events_of(eca.run, data)
    live = {(r, c) for r, row in enumerate(expected) for c, x in enumerate(row) if x}
    assert set(final_marks(events, "world")) == live
    table = [e["value"] for e in events if e["op"] == "grid.set" and e["id"] == "rule"]
    assert int("".join(map(str, table)), 2) == rule


def test_rule_90_is_pascals_triangle_mod_2():
    data = preset("simulation/elementary-cellular-automaton", "rule-90")
    t = Tracer.none()
    world = t.grid("world", data["world"])
    rows = eca.automaton(world, eca.rule_table(t, 90), t, eca.first_row(data, world.cols()), False, 0)
    centre = world.cols() // 2
    for r, row in enumerate(rows):
        for k in range(r + 1):
            assert row[centre - r + 2 * k] == math.comb(r, k) % 2


# -- Langton's ant ---------------------------------------------------------------------------------------

def ant_reference(black: set, r: int, c: int, heading: int, steps: int, rows: int, cols: int):
    """The ant with complex numbers: position r + ci, heading a unit, multiplying by -i or i to turn."""
    position = complex(r, c)
    facing = [-1, 1j, 1, -1j][heading]
    black = set(black)
    taken = 0
    for _ in range(steps):
        cell = (int(position.real), int(position.imag))
        facing *= 1j if cell in black else -1j  # left on black, right on white (rows grow downwards)
        black ^= {cell}
        position += facing
        taken += 1
        if not (0 <= position.real < rows and 0 <= position.imag < cols):
            break
    return black, (int(position.real), int(position.imag)), taken


@given(data=st.integers(0, 10**6).map(lambda seed: GENERATORS["simulation/langtons-ant"](Prng(seed))))
def test_ant_matches_complex_number_walk(data):
    rows, cols = len(data["board"]["cells"]), len(data["board"]["cells"][0])
    black = {(r, c) for r, line in enumerate(data["board"]["cells"]) for c, ch in enumerate(line) if ch == "B"}
    heading = ant.HEADINGS.index(data["heading"])
    expected, at, taken = ant_reference(black, *data["ant"], heading, data["steps"], rows, cols)
    events = events_of(ant.run, data)
    marks = final_marks(events, "board")
    on_board = 0 <= at[0] < rows and 0 <= at[1] < cols
    assert {cell for cell, state in marks.items() if state == "done"} == expected - {at}
    assert [cell for cell, state in marks.items() if state == "active"] == ([at] if on_board else [])
    if taken:
        assert variable(events, "step")[-1] == taken


def test_ant_presets():
    events = events_of(ant.run, preset("simulation/langtons-ant", "highway"))
    assert "walked off" in [e for e in events if e["op"] == "note"][-1]["text"]


# -- percolation -------------------------------------------------------------------------------------------

def reaches_bottom(open_sites: set, n: int) -> set:
    """The open sites joined to the top row, by breadth-first search."""
    frontier = collections.deque((0, c) for c in range(n) if (0, c) in open_sites)
    seen = set(frontier)
    while frontier:
        r, c = frontier.popleft()
        for nr, nc in ((r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)):
            if (nr, nc) in open_sites and (nr, nc) not in seen:
                seen.add((nr, nc))
                frontier.append((nr, nc))
    return seen


@given(n=st.integers(1, 9), seed=seeds)
def test_percolation_stops_at_the_first_spanning_cluster(n, seed):
    data = {"grid": {"cells": ["=" * n] + ["." * n] * n + ["=" * n]}, "seed": seed}
    order = list(range(n * n))
    Prng(seed).shuffle(order)
    opened = set()
    for k, site in enumerate(order):
        opened.add(divmod(site, n))
        full = reaches_bottom(opened, n)
        if any(r == n - 1 for r, _ in full):
            break
    events = events_of(perc.run, data)
    assert variable(events, "open sites")[-1] == k + 1
    assert variable(events, "fraction open") == [(k + 1) / (n * n)]
    marks = final_marks(events, "sites")
    assert {(r - 1, c) for (r, c), s in marks.items() if s == "visited" and 1 <= r <= n} == full
    assert {(r - 1, c) for (r, c), s in marks.items() if s == "frontier"} == opened - full


def test_union_find_agrees_with_search():
    sets = perc.UnionFind(10)
    for a, b in ((0, 1), (2, 3), (1, 3), (5, 6)):
        sets.union(a, b)
    assert len({sets.find(x) for x in (0, 1, 2, 3)}) == 1
    assert sets.find(4) == 4 and sets.find(5) == sets.find(6) != sets.find(0)


# -- random walks ---------------------------------------------------------------------------------------

def walk_positions(events: list[dict]) -> dict[int, list[tuple[float, float]]]:
    paths = collections.defaultdict(list)
    for e in events:
        if e["op"] in ("plane.add", "plane.move"):
            paths[e["point"]].append((e["x"], e["y"]))
    return paths


@given(walkers=st.integers(1, 4), steps=st.integers(0, 30), seed=seeds)
def test_walks_take_unit_steps_and_chart_the_rms_distance(walkers, steps, seed):
    data = {"plane": {"x_min": -9, "x_max": 9, "y_min": -9, "y_max": 9}, "walkers": walkers, "steps": steps,
            "self_avoiding": False, "seed": seed}
    events = events_of(rw.run, data)
    paths = walk_positions(events)
    assert len(paths) == walkers and all(len(p) == steps + 1 for p in paths.values())
    for p in paths.values():
        assert all(abs(a[0] - b[0]) + abs(a[1] - b[1]) == 1 for a, b in zip(p, p[1:]))
    rms = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "distance"]
    for n in range(1, steps + 1):
        mean_square = sum(p[n][0] ** 2 + p[n][1] ** 2 for p in paths.values()) / walkers
        assert math.isclose(rms[n - 1], math.sqrt(mean_square))


def test_mean_square_distance_grows_like_n():
    t = Tracer.none()
    finish = rw.random_walks(t.plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}), t.plot("c", []),
                             2000, 100, Prng(1))
    mean_square = sum(x * x + y * y for x, y in finish) / len(finish)
    assert 90 < mean_square < 110


@given(steps=st.integers(0, 120), seed=seeds)
def test_self_avoiding_walk_never_revisits_and_stops_only_when_trapped(steps, seed):
    t = Tracer.none()
    sites = rw.self_avoiding_walk(t.plane("p", {"x_min": 0, "x_max": 1, "y_min": 0, "y_max": 1}), t.plot("c", []),
                                  t, steps, Prng(seed))
    assert len(set(sites)) == len(sites)
    assert all(abs(a[0] - b[0]) + abs(a[1] - b[1]) == 1 for a, b in zip(sites, sites[1:]))
    if len(sites) - 1 < steps:  # stopped early: trapped
        x, y = sites[-1]
        assert all(site in set(sites) for site in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))


# -- boids -----------------------------------------------------------------------------------------------

def reference_frame(xs, ys, vxs, vys, box, speed, sight, personal, weights):
    """One frame of the flock with complex numbers, written independently."""
    separation, alignment, cohesion = weights
    width, height = box["x_max"] - box["x_min"], box["y_max"] - box["y_min"]
    pos = [complex(x, y) for x, y in zip(xs, ys)]
    vel = [complex(vx, vy) for vx, vy in zip(vxs, vys)]
    new = []
    for i, p in enumerate(pos):
        offsets = []
        for j, q in enumerate(pos):
            d = q - p
            d = complex((d.real + width / 2) % width - width / 2, (d.imag + height / 2) % height - height / 2)
            if j != i and abs(d) < sight:
                offsets.append((d, vel[j]))
        v = vel[i] - separation * sum((d for d, _ in offsets if abs(d) < personal), 0j)
        if offsets:
            v += alignment * (sum(w for _, w in offsets) / len(offsets) - vel[i])
            v += cohesion * sum(d for d, _ in offsets) / len(offsets)
        new.append(v / abs(v) * speed if v else v)
    moved = [p + v for p, v in zip(pos, new)]
    return [complex((m.real - box["x_min"]) % width + box["x_min"], (m.imag - box["y_min"]) % height + box["y_min"])
            for m in moved]


@settings(max_examples=60)
@given(seed=seeds, count=st.integers(1, 10), weights=st.tuples(*[st.sampled_from([0.0, 0.2, 0.5])] * 3))
def test_boids_first_frame_matches_complex_reference(seed, count, weights):
    box = {"x_min": 0.0, "x_max": 10.0, "y_min": 0.0, "y_max": 8.0}
    t = Tracer.none()
    plane = t.plane("box", box)
    flock = bd.Flock(plane, count, 0.3, Prng(seed))
    expected = reference_frame(flock.x, flock.y, flock.vx, flock.vy, box, 0.3, 3.0, 0.8, list(weights))
    bd.boids(plane, t.plot("c", ["order"]), t, flock, 1, 3.0, 0.8, list(weights), None)
    for k, p in enumerate(expected):
        dx = abs(p.real - flock.x[k])
        dy = abs(p.imag - flock.y[k])
        assert min(dx, box["x_max"] - dx) < 1e-9 and min(dy, box["y_max"] - dy) < 1e-9


@given(data=st.integers(0, 10**6).map(lambda seed: GENERATORS["simulation/boids"](Prng(seed))))
def test_boids_stay_in_the_box_at_cruising_speed(data):
    events = events_of(bd.run, data)
    box = data["plane"]
    for e in events:
        if e["op"] in ("plane.add", "plane.move"):
            assert box["x_min"] <= e["x"] <= box["x_max"] and box["y_min"] <= e["y"] <= box["y_max"]
    order = [e["y"] for e in events if e["op"] == "plot.add"]
    assert all(-1e-12 <= x <= 1 + 1e-12 for x in order)


def test_flocking_aligns_and_rules_alone_do_not():
    flocking = [e["y"] for e in events_of(bd.run, preset("simulation/boids", "flocking")) if e["op"] == "plot.add"]
    alone = [e["y"] for e in events_of(bd.run, preset("simulation/boids", "separation-only")) if e["op"] == "plot.add"]
    assert flocking[0] < 0.3 and flocking[-1] > 0.9
    assert max(alone) < 0.5
