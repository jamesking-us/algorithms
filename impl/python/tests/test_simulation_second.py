"""Sandpiles, L-systems, Perlin noise, Poisson-disc sampling, wave function collapse, diffusion-limited aggregation,
the Ising model, Verlet integration and Barnes-Hut, checked against independent references."""

import cmath
import io
import itertools
import json
import math
from fractions import Fraction
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer, fmath
from fuzzing import GENERATORS
from topics.simulation import abelian_sandpile as sand
from topics.simulation import barnes_hut as bh
from topics.simulation import diffusion_limited_aggregation as dla
from topics.simulation import ising_model as ising
from topics.simulation import l_system as lsys
from topics.simulation import perlin_noise as perlin
from topics.simulation import poisson_disc_sampling as poisson
from topics.simulation import verlet_integration as verlet
from topics.simulation import wave_function_collapse as wfc

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
seeds = st.integers(0, 10**6)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def events_of(run, data: dict) -> list[dict]:
    out = io.StringIO()
    run(data, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def variable(events: list[dict], name: str) -> list:
    return [e["value"] for e in events if e["op"] == "var" and e["name"] == name]


def generated(topic: str):
    return seeds.map(lambda seed: GENERATORS[topic](Prng(seed)))


# -- abelian sandpile ------------------------------------------------------------------------------------

def sandpile_reference(data: dict) -> tuple[list[list[int]], int, list[int]]:
    """Every unstable cell topples at once, as many times as it can, until none is left; the abelian property says
    this gives the same pile and the same number of topplings. Returns the pile, the grains lost and the topplings per grain."""
    n = data["size"]
    prng = Prng(data["seed"])
    pile = [[prng.next_int(4) for _ in range(n)] for _ in range(n)] if data.get("start") == "random" else [[0] * n for _ in range(n)]
    lost = 0
    sizes = []
    for _ in range(data["grains"]):
        r, c = (prng.next_int(n), prng.next_int(n)) if data["drop"] == "random" else (n // 2, n // 2)
        pile[r][c] += 1
        size = 0
        while any(h >= 4 for row in pile for h in row):
            spill = [[h // 4 for h in row] for row in pile]
            for r in range(n):
                for c in range(n):
                    k = spill[r][c]
                    size += k
                    pile[r][c] -= 4 * k
                    for nr, nc in ((r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)):
                        if 0 <= nr < n and 0 <= nc < n:
                            pile[nr][nc] += k
                        else:
                            lost += k
        sizes.append(size)
    return pile, lost, sizes


@given(data=generated("simulation/abelian-sandpile"))
def test_sandpile_matches_parallel_toppling(data):
    pile, lost, sizes = sandpile_reference(data)
    events = events_of(sand.run, data)
    n = data["size"]
    shown = [[0] * n for _ in range(n)]
    for e in events:
        if e["op"] == "grid.new":
            shown = [row[:] for row in e["values"]]
        if e["op"] == "grid.set":
            shown[e["r"]][e["c"]] = e["value"]
    assert shown == pile
    if data["grains"]:
        assert variable(events, "grains lost")[-1] == lost
        assert variable(events, "grains dropped")[-1] == data["grains"]
    charted = [(e["x"], e["y"]) for e in events if e["op"] == "plot.add"]
    assert charted == [(k + 1, size) for k, size in enumerate(sizes) if size > 0]
    marks = {}
    for e in events:
        if e["op"] == "grid.mark":
            marks[(e["r"], e["c"])] = e["state"]
    assert all(marks.get((r, c), "idle") == sand.shade(pile[r][c]) for r in range(n) for c in range(n))


def test_grains_are_conserved_until_they_fall_off():
    data = preset("simulation/abelian-sandpile", "centre-pile")
    t = Tracer.none()
    pile = t.grid("pile", {"values": [[0] * data["size"] for _ in range(data["size"])]})
    lost = sand.sandpile(pile, t.queue("q"), t.plot("c", ["topplings"]), t, data["grains"], None, 0, 1)
    on_pile = sum(pile.value(r, c) for r in range(pile.rows()) for c in range(pile.cols()))
    assert on_pile + lost == data["grains"] and lost == 0
    centre = [[pile.value(r, c) for c in range(11)] for r in range(11)]
    assert centre == [row[::-1] for row in centre] == centre[::-1]  # four-fold symmetry


# -- L-systems -------------------------------------------------------------------------------------------

def turtle_reference(word: str, angle: float, heading: float) -> list[list[complex]]:
    """The strokes a turtle draws, with complex numbers: the heading is a unit, turning multiplies by a rotation."""
    turn = cmath.exp(1j * math.radians(angle))
    position, facing = 0j, cmath.exp(1j * math.radians(heading))
    strokes, saved = [[position]], []
    for symbol in word:
        if symbol in "FG":
            position += facing
            strokes[-1].append(position)
        elif symbol in "+-":
            facing *= turn if symbol == "+" else 1 / turn
        elif symbol == "[":
            saved.append((position, facing))
        elif symbol == "]":
            position, facing = saved.pop()
            strokes.append([position])
    return strokes


@given(data=generated("simulation/l-system"))
def test_l_system_rewrites_like_translate_and_draws_like_complex_turtle(data):
    table = {ord(symbol): replacement for symbol, replacement in data["rules"]}
    word = data["axiom"]
    for _ in range(data["generations"]):
        word = word.translate(table)
    events = events_of(lsys.run, data)
    if data["generations"]:
        assert variable(events, "symbols")[-1] == len(word)
    texts = {}
    for e in events:
        if e["op"] == "text.new":
            texts[e["id"]] = e["text"]
        elif e["op"] == "text.append":
            texts[e["id"]] += e["text"]
    shown = [texts[f"generation {g}"] for g in range(len(texts))]
    expected = data["axiom"]
    for text in shown[1:]:
        expected = expected.translate(table)
        assert text == expected and len(text) <= lsys.LONGEST_SHOWN
    strokes = {}
    for e in events:
        if e["op"] == "plane.extend":
            strokes.setdefault(e["name"], []).append(complex(e["x"], e["y"]))
    reference = turtle_reference(word, data["angle"], data["heading"])
    assert len(strokes) == len(reference)
    for k, stroke in enumerate(reference):
        assert all(abs(a - b) < 1e-6 for a, b in zip(strokes[f"stroke {k}"], stroke, strict=True))
    assert variable(events, "steps drawn") == [sum(len(s) - 1 for s in reference)]


def test_dragon_curve_never_retraces_an_edge():
    data = preset("simulation/l-system", "dragon-curve")
    events = events_of(lsys.run, data)
    points = [(round(e["x"]), round(e["y"])) for e in events if e["op"] == "plane.extend"]
    edges = {frozenset(pair) for pair in itertools.pairwise(points)}
    assert len(edges) == len(points) - 1 == 2 ** data["generations"]


# -- Perlin noise ----------------------------------------------------------------------------------------

def smoothstep5(u: float) -> float:
    return 10 * u**3 - 15 * u**4 + 6 * u**5


def noise_1d_reference(gradients: list[float], x: float, smooth: bool) -> float:
    """Sum over the two lattice points of gradient * offset, each weighted by how near the point is."""
    i = min(math.floor(x), len(gradients) - 2)
    total = 0.0
    for corner in (i, i + 1):
        u = 1 - abs(x - corner)
        weight = smoothstep5(u) if smooth else u
        total += weight * gradients[corner] * (x - corner)
    return total


def noise_2d_reference(gradients, x: float, y: float) -> float:
    cells = len(gradients) - 1
    i, j = min(math.floor(x), cells - 1), min(math.floor(y), cells - 1)
    total = 0.0
    for ci in (i, i + 1):
        for cj in (j, j + 1):
            gx, gy = gradients[cj][ci]
            total += smoothstep5(1 - abs(x - ci)) * smoothstep5(1 - abs(y - cj)) * (gx * (x - ci) + gy * (y - cj))
    return total


@given(data=generated("simulation/perlin-noise"))
def test_perlin_matches_weighted_corner_sums(data):
    events = events_of(perlin.run, data)
    prng = Prng(data["seed"])
    cells, samples = data["cells"], data["samples"]
    if data["dimensions"] == 1:
        octaves = [[2.0 * prng.next_double() - 1.0 for _ in range(cells * 2**k + 1)] for k in range(data["octaves"])]
        curve = [(e["x"], e["y"]) for e in events if e["op"] == "plane.extend"]
        assert len(curve) == cells * samples + 1
        for x, y in curve:
            expected = sum(noise_1d_reference(g, x * 2**k, data["smooth"]) / 2**k for k, g in enumerate(octaves))
            assert math.isclose(y, expected, abs_tol=1e-12)
            if x == int(x):
                assert abs(y) < 1e-12  # zero at every lattice point
    else:
        gradients = []
        for _ in range(cells + 1):
            gradients.append([cmath.exp(2j * math.pi * prng.next_double()) for _ in range(cells + 1)])
        gradients = [[(g.real, g.imag) for g in row] for row in gradients]
        n = cells * samples
        written = {(e["r"], e["c"]): e["value"] for e in events if e["op"] == "grid.set"}
        assert len(written) == n * n
        for (r, c), value in written.items():
            x, y = (c + 0.5) / samples, (n - 1 - r + 0.5) / samples
            assert math.isclose(value, noise_2d_reference(gradients, x, y), abs_tol=1e-12)
        field = next(e for e in events if e["op"] == "plane.field")
        side = 4 * cells + 1
        for k, value in enumerate(field["values"]):
            x, y = cells * (k % side) / (side - 1), cells * (k // side) / (side - 1)
            assert math.isclose(value, noise_2d_reference(gradients, x, y), abs_tol=1e-12)


def test_fade_joins_cells_smoothly_and_linear_weights_do_not():
    gradients = [0.9, -0.7, 0.4]
    h = 1e-6

    def slope(x, smooth):
        return (perlin.noise_1d(gradients, x + h, smooth) - perlin.noise_1d(gradients, x - h, smooth)) / (2 * h)

    assert math.isclose(slope(1.0, True), -0.7, abs_tol=1e-6)  # the slope at a lattice point is its gradient
    assert abs(slope(1.0 - 2 * h, False) - slope(1.0 + 2 * h, False)) > 0.4  # a kink without the fade curve


# -- Poisson-disc sampling -------------------------------------------------------------------------------

def bridson_reference(data: dict) -> tuple[list[tuple[float, float]], list[tuple[float, float]]]:
    """Bridson's algorithm without the background grid: every candidate is checked against every point.
    Returns the points kept and the candidates rejected for being too close, in order."""
    box = data["plane"]
    radius, prng = data["radius"], Prng(data["seed"])
    x = box["x_min"] + prng.next_double() * (box["x_max"] - box["x_min"])
    y = box["y_min"] + prng.next_double() * (box["y_max"] - box["y_min"])
    points, active, rejected = [(x, y)], [(x, y)], []
    while active:
        k = prng.next_int(len(active))
        px, py = active[k]
        for _ in range(data["tries"]):
            angle = 2 * math.pi * prng.next_double()
            distance = radius * (1.0 + prng.next_double())
            x, y = px + distance * fmath.cos(angle), py + distance * fmath.sin(angle)
            if not (box["x_min"] <= x < box["x_max"] and box["y_min"] <= y < box["y_max"]):
                continue
            if all((qx - x) ** 2 + (qy - y) ** 2 >= radius * radius for qx, qy in points):
                points.append((x, y))
                active.append((x, y))
                break
            rejected.append((x, y))
        else:
            active[k] = active[-1]
            active.pop()
    return points, rejected


@given(data=generated("simulation/poisson-disc-sampling"))
def test_poisson_disc_matches_brute_force_bridson(data):
    events = events_of(poisson.run, data)
    added = {e["point"]: (e["x"], e["y"]) for e in events if e["op"] == "plane.add"}
    removed = [p for e in events if e["op"] == "plane.remove" for p in e["points"]]
    kept = [xy for p, xy in added.items() if p not in removed]
    points, rejected = bridson_reference(data)
    assert len(kept) == len(points) and len(removed) == len(rejected)
    for (x, y), (rx, ry) in zip(kept + [added[p] for p in removed], points + rejected, strict=True):
        assert math.isclose(x, rx, abs_tol=1e-9) and math.isclose(y, ry, abs_tol=1e-9)
    radius = data["radius"]
    for (ax, ay), (bx, by) in itertools.combinations(kept, 2):
        assert (ax - bx) ** 2 + (ay - by) ** 2 >= radius * radius
    for e in events:
        if e["op"] == "plane.pair":  # a rejected candidate is drawn to a point that is really too close
            (ax, ay), (bx, by) = added[e["a"]], added[e["b"]]
            assert (ax - bx) ** 2 + (ay - by) ** 2 < radius * radius
    assert variable(events, "points")[-1:] in ([], [len(kept)]) and variable(events, "active")[-1] == 0
    owners = [e["value"] for e in events if e["op"] == "grid.set"]
    assert sorted(owners) == [p for p in added if p not in removed]  # one background cell per point, none shared


def test_more_tries_pack_more_points():
    counts = []
    for tries in (1, 3, 30):
        data = preset("simulation/poisson-disc-sampling", "bridson") | {"tries": tries}
        counts.append(len(bridson_reference(data)[0]))
    assert counts[0] < counts[1] < counts[2]


# -- wave function collapse ------------------------------------------------------------------------------

def collapse_reference(data: dict) -> tuple[list[list[str]], int]:
    """Wave function collapse with sets of tile names, propagated to the fixed point before looking for an empty
    cell (the fixed point does not depend on the order of propagation). Returns the tiles and the attempts."""
    tiles, rows, cols = data["tiles"], data["rows"], data["cols"]
    fits = {(a, b) for a, b in data["neighbours"]} | {(b, a) for a, b in data["neighbours"]}
    prng, attempts = Prng(data["seed"]), 1
    cells = [(r, c) for r in range(rows) for c in range(cols)]
    options = {cell: set(tiles) for cell in cells}
    while True:
        open_cells = [cell for cell in cells if len(options[cell]) > 1]
        if not open_cells:
            return [[next(iter(options[r, c])) for c in range(cols)] for r in range(rows)], attempts
        fewest = min(len(options[cell]) for cell in open_cells)
        ties = [cell for cell in open_cells if len(options[cell]) == fewest]
        cell = ties[prng.next_int(len(ties))]
        weighted = [name for name, w in zip(tiles, data["weights"], strict=True) if name in options[cell] for _ in range(w)]
        options[cell] = {weighted[prng.next_int(len(weighted))]}
        changed = True
        while changed:
            changed = False
            for r, c in cells:
                for rr, cc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
                    if (rr, cc) in options:
                        kept = {b for b in options[rr, cc] if any((a, b) in fits for a in options[r, c])}
                        if kept != options[rr, cc]:
                            options[rr, cc], changed = kept, True
        if any(not options[cell] for cell in cells):
            options = {cell: set(tiles) for cell in cells}
            attempts += 1


def final_tiles(events: list[dict], tiles: list[str], rows: int, cols: int) -> list[list[str]]:
    colour = {}
    for e in events:
        if e["op"] == "grid.mark" and e["id"] == "world":
            colour[e["r"], e["c"]] = e["state"]
    if len(tiles) == 1:  # every cell is decided from the start and never coloured
        assert not colour
        return [[tiles[0]] * cols for _ in range(rows)]
    return [[tiles[wfc.TILE_STATES.index(colour[r, c])] for c in range(cols)] for r in range(rows)]


@given(data=generated("simulation/wave-function-collapse"))
def test_collapse_matches_fixed_point_reference(data):
    events = events_of(wfc.run, data)
    tiles, attempts = collapse_reference(data)
    assert final_tiles(events, data["tiles"], data["rows"], data["cols"]) == tiles
    assert variable(events, "attempt")[-1] == attempts
    assert sum(e["op"] == "note" for e in events) == attempts - 1
    fits = {tuple(pair) for pair in data["neighbours"]} | {tuple(reversed(pair)) for pair in data["neighbours"]}
    for r, row in enumerate(tiles):
        for c, tile in enumerate(row):
            assert c + 1 == len(row) or (tile, row[c + 1]) in fits
            assert r + 1 == len(tiles) or (tile, tiles[r + 1][c]) in fits


def test_coast_always_separates_sea_from_land():
    data = preset("simulation/wave-function-collapse", "coastline")
    tiles = final_tiles(events_of(wfc.run, data), data["tiles"], data["rows"], data["cols"])
    assert {tile for row in tiles for tile in row} == {"sea", "coast", "land"}
    for a, b in [*itertools.chain.from_iterable(itertools.pairwise(row) for row in tiles),
                 *itertools.chain.from_iterable(itertools.pairwise(col) for col in zip(*tiles, strict=True))]:
        assert {a, b} != {"sea", "land"}


# -- diffusion-limited aggregation -----------------------------------------------------------------------

def aggregation_reference(data: dict) -> list[tuple[int, int]]:
    """The cells walkers stick to, in order, from a plain simulation with a set for the cluster."""
    rows, cols, p = data["rows"], data["cols"], data["stickiness"]
    if data["seed"] == "centre":
        cluster = {(rows // 2, cols // 2)}
        ring = [(r, c) for r in range(rows) for c in range(cols) if r in (0, rows - 1) or c in (0, cols - 1)]
        # the same cells in the order the topic lists them: clockwise from the top left corner
        ring.sort(key=lambda rc: (0, rc[1]) if rc[0] == 0 else (1, rc[0]) if rc[1] == cols - 1 else
                  (2, -rc[1]) if rc[0] == rows - 1 else (3, -rc[0]))
    else:
        cluster = {(rows - 1, c) for c in range(cols)}
        ring = [(0, c) for c in range(cols)]
    prng, order = Prng(data["random"]), []
    while len(order) < data["particles"]:
        r, c = ring[prng.next_int(len(ring))]
        while 0 <= r < rows and 0 <= c < cols:
            near = any((r + dr, c + dc) in cluster for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1)))
            if near and (p >= 1.0 or prng.next_double() < p):
                cluster.add((r, c))
                order.append((r, c))
                break
            dr, dc = ((-1, 0), (0, 1), (1, 0), (0, -1))[prng.next_int(4)]
            if (r + dr, c + dc) not in cluster:
                r, c = r + dr, c + dc
        if order and order[-1] in ring:
            break
    return order


@given(data=generated("simulation/diffusion-limited-aggregation"))
def test_aggregation_matches_plain_simulation(data):
    events = events_of(dla.run, data)
    order = [(e["r"], e["c"]) for e in events if e["op"] == "grid.set"]
    assert [e["value"] for e in events if e["op"] == "grid.set"] == list(range(1, len(order) + 1))
    assert order == aggregation_reference(data)
    assert len(set(order)) == len(order) <= data["particles"]
    seeds = {(e["r"], e["c"]) for e in events if e["op"] == "grid.mark" and e["state"] == "pivot"}
    grown = set(seeds)
    for r, c in order:  # every particle sticks next to the cluster as it was then
        assert (r, c) not in grown
        assert any((r + dr, c + dc) in grown for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1)))
        grown.add((r, c))


def test_less_sticky_walkers_pack_more_particles_before_reaching_the_edge():
    sticky = preset("simulation/diffusion-limited-aggregation", "cluster")
    loose = preset("simulation/diffusion-limited-aggregation", "less-sticky")
    assert len(aggregation_reference(loose)) > len(aggregation_reference(sticky))


# -- Ising model ----------------------------------------------------------------------------------------

def total_energy(spins: dict[tuple[int, int], int], n: int) -> int:
    """-(sum over every spin of its products with all four neighbours) / 2: each pair is seen from both ends."""
    return -sum(s * spins[(r + dr) % n, (c + dc) % n] for (r, c), s in spins.items()
                for dr, dc in ((-1, 0), (0, 1), (1, 0), (0, -1))) // 2


def metropolis_reference(data: dict) -> list[tuple[int, int]]:
    """Energy and magnetisation after every sweep, from flipping a spin and recomputing the whole energy."""
    n, temperature, prng = data["size"], data["temperature"], Prng(data["seed"])
    spins = {(r, c): (1 - 2 * prng.next_int(2) if data["start"] == "random" else 1) for r in range(n) for c in range(n)}
    history = [(total_energy(spins, n), sum(spins.values()))]
    for _ in range(data["sweeps"]):
        for _ in range(n * n):
            r = prng.next_int(n)
            c = prng.next_int(n)
            before = total_energy(spins, n)
            spins[r, c] *= -1
            change = total_energy(spins, n) - before
            if change > 0 and not prng.next_double() < math.exp(-change / temperature):
                spins[r, c] *= -1
        history.append((total_energy(spins, n), sum(spins.values())))
    return history


@given(data=generated("simulation/ising-model"))
def test_ising_matches_whole_lattice_energies(data):
    events = events_of(ising.run, data)
    n = data["size"]
    chart = {name: [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == name]
             for name in ("energy", "magnetisation")}
    history = metropolis_reference(data)
    assert chart["energy"] == [e / (n * n) for e, _ in history]
    assert chart["magnetisation"] == [m / (n * n) for _, m in history]
    lattice = {}
    for e in events:  # the lattice as drawn at the end must be the final state
        if e["op"] == "grid.mark" and e["state"] != "active":
            lattice[e["r"], e["c"]] = 1 if e["state"] == "frontier" else -1
    assert (total_energy(lattice, n), sum(lattice.values())) == history[-1]


def test_cold_lattice_orders_and_hot_lattice_melts():
    cold = metropolis_reference(preset("simulation/ising-model", "cold"))
    hot = metropolis_reference(preset("simulation/ising-model", "hot"))
    assert abs(cold[-1][1]) > 90 and abs(hot[-1][1]) < 50


# -- Verlet integration ---------------------------------------------------------------------------------

def last_path(events: list[dict], name: str) -> list[complex]:
    paths = [e for e in events if e["op"] == "plane.path" and e["name"] == name]
    return [complex(x, y) for x, y in paths[-1]["points"]]


def verlet_reference(data: dict) -> list[complex]:
    """The final positions, with complex numbers for points and the update written per system."""
    dt, steps, g = data["dt"], data["steps"], data.get("gravity", 0.0)
    if data["system"] == "oscillator":  # z'' = -z: Verlet is z_next = (2 - dt^2) z - z_prev
        z = complex(data["x"], data["y"])
        prev = z - complex(data["vx"], data["vy"]) * dt - 0.5 * z * dt * dt
        for _ in range(steps):
            z, prev = (2 - dt * dt) * z - prev, z
        return [z]
    n = data["particles"]
    if data["system"] == "chain":
        k = data["stiffness"]
        z = [complex(i * data["spacing"], 0) for i in range(n)]

        def accel(z: list[complex]) -> list[complex]:
            return [k * ((z[i - 1] - z[i]) + (z[i + 1] - z[i])) - 1j * g if 0 < i < n - 1 else 0j for i in range(n)]

        prev = [p - 0.5 * a * dt * dt for p, a in zip(z, accel(z), strict=True)]
        for _ in range(steps):
            z, prev = [2 * p - q + a * dt * dt for p, q, a in zip(z, prev, accel(z), strict=True)], z
        return z
    length = data["length"]
    z = [complex(i * length, 0) for i in range(n)]
    prev = z[:]
    for _ in range(steps):
        z, prev = [z[0]] + [2 * p - q - 1j * g * dt * dt for p, q in zip(z[1:], prev[1:], strict=True)], z
        for _ in range(data["iterations"]):
            for i in range(n - 1):
                d = z[i + 1] - z[i]
                f = length * length / (abs(d) ** 2 + length * length) - 0.5
                if i == 0:
                    z[1] += 2 * f * d
                else:
                    z[i] -= f * d
                    z[i + 1] += f * d
    return z


@given(data=generated("simulation/verlet-integration"))
def test_verlet_matches_complex_number_reference(data):
    events = events_of(verlet.run, data)
    expected = verlet_reference(data)
    if data["system"] == "oscillator":
        moves = [e for e in events if e["op"] == "plane.move" and e["point"] == 2]
        got = [complex(moves[-1]["x"], moves[-1]["y"])] if moves else [complex(data["x"], data["y"])]
    else:
        got = last_path(events, data["system"])
    assert len(got) == len(expected)
    for a, b in zip(got, expected, strict=True):
        assert abs(a - b) <= 1e-9 * (1 + abs(b))


@given(data=generated("simulation/verlet-integration"))
def test_forward_euler_gains_energy_by_one_plus_dt_squared_each_step(data):
    if data["system"] != "oscillator":
        return
    energies = [e["y"] for e in events_of(verlet.run, data) if e["op"] == "plot.add" and e["series"] == "Euler"]
    for before, after in itertools.pairwise(energies):
        assert math.isclose(after, before * (1 + data["dt"] ** 2), rel_tol=1e-9, abs_tol=1e-12)


def test_verlet_keeps_the_energy_where_euler_gains_it():
    events = events_of(verlet.run, preset("simulation/verlet-integration", "euler-vs-verlet"))
    verlet_energy = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "Verlet"]
    euler_energy = [e["y"] for e in events if e["op"] == "plot.add" and e["series"] == "Euler"]
    assert max(abs(e - verlet_energy[0]) for e in verlet_energy) < 0.02 * verlet_energy[0]
    assert euler_energy[-1] > 5 * euler_energy[0]
    chain = events_of(verlet.run, preset("simulation/verlet-integration", "chain"))
    total = [e["y"] for e in chain if e["op"] == "plot.add" and e["series"] == "total"]
    assert max(total) - min(total) < 0.01 * abs(total[0])


# -- Barnes-Hut ------------------------------------------------------------------------------------------

def barnes_hut_reference(data: dict) -> tuple[complex, int]:
    """The tree built top-down by sorting the bodies into quadrants (exact centres of mass as fractions), walked
    with the same opening rule written with a distance: a square is one body when side / distance < theta."""
    bodies = [(complex(x, y), m) for x, y, m in data["bodies"]]
    me = bodies[data["target"]][0]
    total = 0j
    count = 0

    def walk(x: int, y: int, size: int, inside: list[int]) -> None:
        nonlocal total, count
        others = [i for i in inside if i != data["target"]]
        if not others:
            return
        holds_target = data["target"] in inside
        mass = sum(bodies[i][1] for i in inside)
        centre = complex(Fraction(sum(bodies[i][1] * int(bodies[i][0].real) for i in inside), mass),
                         Fraction(sum(bodies[i][1] * int(bodies[i][0].imag) for i in inside), mass))
        if len(inside) == 1 or (not holds_target and size < data["theta"] * abs(centre - me)):
            d = centre - me
            total += mass * d / abs(d) ** 2
            count += 1
            return
        half = size // 2
        for k in range(4):
            cx, cy = x + half * (k % 2), y + half * (k // 2)
            walk(cx, cy, half, [i for i in inside if cx <= bodies[i][0].real < cx + half
                                and cy <= bodies[i][0].imag < cy + half])

    walk(0, 0, data["size"], list(range(len(bodies))))
    return total, count


def final(events: list[dict], name: str):
    return variable(events, name)[-1]


@given(data=generated("simulation/barnes-hut"))
def test_barnes_hut_matches_top_down_tree(data):
    events = events_of(bh.run, data)
    expected, count = barnes_hut_reference(data)
    got = complex(final(events, "force x"), final(events, "force y"))
    assert abs(got - expected) <= 1e-9 * (1 + abs(expected))
    assert final(events, "interactions") == count
    # every other body pulls exactly once, directly or as part of a group
    marked = [p for e in events if e["op"] == "plane.mark" and e["state"] in ("visited", "tree") for p in e["points"]]
    assert sorted(marked) == [i for i in range(len(data["bodies"])) if i != data["target"]]


@given(data=generated("simulation/barnes-hut"))
def test_theta_zero_is_the_exact_sum_and_larger_theta_never_costs_more(data):
    counts = []
    for theta in [0.0, 0.5, 1.0, 1.5]:
        events = events_of(bh.run, data | {"theta": theta})
        counts.append(final(events, "interactions"))
        if theta == 0.0:
            assert counts[0] == len(data["bodies"]) - 1
            got = complex(final(events, "force x"), final(events, "force y"))
            exact = complex(final(events, "exact x"), final(events, "exact y"))
            assert abs(got - exact) <= 1e-9 * (1 + abs(exact))
    assert counts == sorted(counts, reverse=True)


def test_many_bodies_need_few_interactions_for_a_close_force():
    events = events_of(bh.run, preset("simulation/barnes-hut", "many"))
    got = complex(final(events, "force x"), final(events, "force y"))
    exact = complex(final(events, "exact x"), final(events, "exact y"))
    assert final(events, "interactions") == 12
    assert abs(got - exact) < 0.01 * abs(exact)
