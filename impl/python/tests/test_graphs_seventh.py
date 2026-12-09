"""A seventh batch of graph topics, checked against brute force and independent references."""

import itertools
import json
import math
from collections import deque
from fractions import Fraction
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs_seventh import changing_map, cities, open_map, seeded_graph, unweighted_graph, weighted_pair
from topics.graphs import (
    betweenness_centrality,
    d_star_lite,
    label_propagation,
    nearest_neighbour_tsp,
    theta_star,
    yen_k_shortest_paths,
)

CATALOG = Path(__file__).resolve().parents[3] / "catalog"


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


class Watching(Tracer):
    """A tracer that records nothing but remembers every variable and note it was given."""

    def __init__(self) -> None:
        super().__init__(None)
        self.vars: dict[str, object] = {}
        self.notes: list[str] = []

    def set(self, name: str, value: object) -> None:
        self.vars[name] = value

    def note(self, text: str) -> None:
        self.notes.append(text)


# -- Nearest-neighbour tour ------------------------------------------------------------------


def weights(graph: dict) -> list[list[int]]:
    n = len(graph["nodes"])
    w = [[0] * n for _ in range(n)]
    for u, v, x in graph["edges"]:
        w[u][v] = w[v][u] = x
    return w


def length(w: list[list[int]], tour: list[int]) -> int:
    return sum(w[tour[i]][tour[(i + 1) % len(tour)]] for i in range(len(tour)))


@given(seed=st.integers(0, 2**32))
def test_nearest_neighbour_takes_the_closest_city_each_time(seed):
    inp = cities(Prng(seed))
    w = weights(inp["graph"])
    n = len(w)
    t = Tracer.none()
    tour = nearest_neighbour_tsp.nearest_neighbour(t.graph("map", inp["graph"]), t, inp["start"])
    expected = [inp["start"]]
    while len(expected) < n:
        here = expected[-1]
        expected.append(min((v for v in range(n) if v not in expected), key=lambda v: (w[here][v], v)))
    assert tour == expected


@given(seed=st.integers(0, 2**32))
def test_two_opt_leaves_no_improving_exchange(seed):
    inp = cities(Prng(seed))
    w = weights(inp["graph"])
    n = len(w)
    t = Watching()
    g = t.graph("map", inp["graph"])
    tour = nearest_neighbour_tsp.plan_tour(g, t, inp["start"])
    assert sorted(tour) == list(range(n)) and tour[0] == inp["start"]
    assert length(w, tour) <= t.vars["nearest-neighbour length"]
    assert t.vars["tour length"] == length(w, tour)
    for i in range(n - 2):
        for j in range(i + 2, n):
            a, b, c, d = tour[i], tour[i + 1], tour[j], tour[(j + 1) % n]
            assert w[a][c] + w[b][d] >= w[a][b] + w[c][d]
    if n <= 7:
        best = min(length(w, [0, *p]) for p in itertools.permutations(range(1, n)))
        assert length(w, tour) >= best


def test_nearest_neighbour_presets():
    expected = {"long-way-home": (74, 50), "start-elsewhere": (52, 50), "stops-short": (50, 44), "ring": (48, 48)}
    for name, (greedy, final) in expected.items():
        inp = preset("graphs/nearest-neighbour-tsp", name)
        t = Watching()
        tour = nearest_neighbour_tsp.plan_tour(t.graph("map", inp["graph"]), t, inp["start"])
        assert (t.vars["nearest-neighbour length"], length(weights(inp["graph"]), tour)) == (greedy, final)


# -- D* Lite ---------------------------------------------------------------------------------


def grid_distance(cells: list[str], blocked: set[tuple[int, int]], start: tuple[int, int], goal: tuple[int, int]) -> int | None:
    """Breadth-first search over open cells: the number of steps, or None."""
    rows, cols = len(cells), len(cells[0])
    seen = {start: 0}
    queue = deque([start])
    while queue:
        r, c = queue.popleft()
        if (r, c) == goal:
            return seen[(r, c)]
        for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
            if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] != "#" and (nr, nc) not in blocked and (nr, nc) not in seen:
                seen[(nr, nc)] = seen[(r, c)] + 1
                queue.append((nr, nc))
    return None


@settings(max_examples=60, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_d_star_lite_repairs_agree_with_a_new_search(seed):
    inp = changing_map(Prng(seed))
    cells = inp["grid"]["cells"]
    t = Tracer.none()
    grid = t.grid("g", inp["grid"])
    planner = d_star_lite.DStarLite(grid, t.grid("rhs", inp["grid"]), t, grid.cell(*inp["start"]), grid.cell(*inp["goal"]), [False] * grid.size())
    planner.compute_shortest_path()
    blocked: set[tuple[int, int]] = set()
    goal = tuple(inp["goal"])
    prng = Prng(seed)
    last = planner.start
    for _ in range(3):
        here = (grid.row(planner.start), grid.col(planner.start))
        expected = grid_distance(cells, blocked, here, goal)
        assert planner.rhs[planner.start] == (d_star_lite.INFINITY if expected is None else expected)
        if expected is None or here == goal:
            break
        planner.start = planner.next_step(planner.start)  # one step along the plan
        cell = (prng.next_int(len(cells)), prng.next_int(len(cells[0])))
        if cells[cell[0]][cell[1]] == "#" or cell == goal or cell == (grid.row(planner.start), grid.col(planner.start)) or cell in blocked:
            continue
        blocked.add(cell)
        planner.km += planner.h(last, planner.start)
        last = planner.start
        planner.add_wall(grid.cell(*cell))
        planner.compute_shortest_path()


@settings(max_examples=60, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_d_star_lite_robot_walks_a_legal_route(seed):
    inp = changing_map(Prng(seed))
    cells = inp["grid"]["cells"]
    t = Tracer.none()
    grid = t.grid("g", inp["grid"])
    changes = [(change["after"], [grid.cell(r, c) for r, c in change["walls"]]) for change in inp["changes"]]
    walked = d_star_lite.d_star_lite(grid, t.grid("rhs", inp["grid"]), t, grid.cell(*inp["start"]), grid.cell(*inp["goal"]), changes)
    for a, b in zip(walked, walked[1:]):
        assert abs(grid.row(a) - grid.row(b)) + abs(grid.col(a) - grid.col(b)) == 1
        assert cells[grid.row(b)][grid.col(b)] != "#"
    if grid_distance(cells, set(), tuple(inp["start"]), tuple(inp["goal"])) is None:
        assert len(walked) == 1
    if walked[-1] != grid.cell(*inp["goal"]):
        # The robot stopped: from where it stands, the walls it has seen leave no way through.
        blocked = {(r, c) for change in inp["changes"] if change["after"] < len(walked) for r, c in change["walls"]}
        here = (grid.row(walked[-1]), grid.col(walked[-1]))
        assert grid_distance(cells, blocked - {here, tuple(inp["goal"])}, here, tuple(inp["goal"])) is None


def test_d_star_lite_presets():
    expected = {"wall-ahead": (1, 20), "corridor-blocked": (3, 12), "near-the-goal": (15, 11)}
    for name, counts in expected.items():
        inp = preset("graphs/d-star-lite", name)
        t = Watching()
        grid = t.grid("g", inp["grid"])
        changes = [(change["after"], [grid.cell(r, c) for r, c in change["walls"]]) for change in inp["changes"]]
        walked = d_star_lite.d_star_lite(grid, t.grid("rhs", inp["grid"]), t, grid.cell(*inp["start"]), grid.cell(*inp["goal"]), changes)
        assert walked[-1] == grid.cell(*inp["goal"])
        assert t.notes[-1] == f"Cells expanded to repair the plan: {counts[0]}. A new search from scratch would expand {counts[1]}"
    inp = preset("graphs/d-star-lite", "no-route")
    t = Watching()
    grid = t.grid("g", inp["grid"])
    changes = [(change["after"], [grid.cell(r, c) for r, c in change["walls"]]) for change in inp["changes"]]
    walked = d_star_lite.d_star_lite(grid, t.grid("rhs", inp["grid"]), t, grid.cell(*inp["start"]), grid.cell(*inp["goal"]), changes)
    assert len(walked) == 2 and "no route" in t.notes[-1]


# -- Theta* ----------------------------------------------------------------------------------


def segment_hits_square(p: tuple[Fraction, Fraction], q: tuple[Fraction, Fraction], r: int, c: int) -> bool:
    """Whether the segment p-q meets the closed unit square of cell (r, c), by clipping (Liang-Barsky)."""
    lo, hi = Fraction(0), Fraction(1)
    for start, delta, low, high in ((p[0], q[0] - p[0], r, r + 1), (p[1], q[1] - p[1], c, c + 1)):
        if delta == 0:
            if not low <= start <= high:
                return False
            continue
        t1, t2 = (low - start) / delta, (high - start) / delta
        lo, hi = max(lo, min(t1, t2)), min(hi, max(t1, t2))
    return lo <= hi


def sight(cells: list[str], a: tuple[int, int], b: tuple[int, int]) -> bool:
    half = Fraction(1, 2)
    p, q = (a[0] + half, a[1] + half), (b[0] + half, b[1] + half)
    return not any(
        cells[r][c] == "#" and segment_hits_square(p, q, r, c) for r in range(len(cells)) for c in range(len(cells[0]))
    )


def eight_way(cells: list[str], start: tuple[int, int], goal: tuple[int, int]) -> float | None:
    """Dijkstra with steps of 1 and √2 and no corner cutting: the length of the best grid path, or None."""
    import heapq

    rows, cols = len(cells), len(cells[0])
    best = {start: 0.0}
    heap = [(0.0, start)]
    while heap:
        d, (r, c) = heapq.heappop(heap)
        if (r, c) == goal:
            return d
        if d > best[(r, c)]:
            continue
        for dr, dc in theta_star.STEPS:
            nr, nc = r + dr, c + dc
            ok = all(0 <= x < rows and 0 <= y < cols and cells[x][y] != "#" for x, y in ((nr, nc), (nr, c), (r, nc)))
            if ok:
                nd = d + math.sqrt(dr * dr + dc * dc)
                if nd < best.get((nr, nc), math.inf) - 1e-12:
                    best[(nr, nc)] = nd
                    heapq.heappush(heap, (nd, (nr, nc)))
    return None


@settings(max_examples=40, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_line_of_sight_matches_exact_geometry(seed):
    inp = open_map(Prng(seed))
    cells = inp["grid"]["cells"]
    t = Tracer.none()
    grid = t.grid("map", inp["grid"])
    for a in range(grid.size()):
        for b in range(grid.size()):
            if not grid.is_wall(grid.row(a), grid.col(a)) and not grid.is_wall(grid.row(b), grid.col(b)):
                expected = sight(cells, (grid.row(a), grid.col(a)), (grid.row(b), grid.col(b)))
                assert theta_star.line_of_sight(grid, a, b) == expected


@settings(max_examples=60, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_theta_star_paths_are_unblocked_and_no_longer_than_a_star(seed):
    inp = open_map(Prng(seed))
    cells = inp["grid"]["cells"]
    t = Watching()
    grid = t.grid("map", inp["grid"])
    start, goal = grid.cell(*inp["start"]), grid.cell(*inp["goal"])
    points = theta_star.theta_star(grid, t, start, goal)
    best = eight_way(cells, tuple(inp["start"]), tuple(inp["goal"]))
    if best is None:
        assert points == []
        return
    assert points[0] == start and points[-1] == goal
    total = 0.0
    for a, b in zip(points, points[1:]):
        assert sight(cells, (grid.row(a), grid.col(a)), (grid.row(b), grid.col(b)))
        total += math.dist((grid.row(a), grid.col(a)), (grid.row(b), grid.col(b)))
    assert abs(total - t.vars["Theta* length"]) < 1e-9
    assert total <= best + 1e-9
    _, a_star_length, _ = theta_star.a_star(grid, t, start, goal)
    assert abs(a_star_length - best) < 1e-9


def test_square_root():
    for value in [0.0, 1.0, 2.0, 5.0, 81.0, 113.0]:
        assert abs(theta_star.square_root(value) - math.sqrt(value)) < 1e-12


# -- Yen's k shortest paths ------------------------------------------------------------------


def simple_paths(graph: dict, source: int, target: int) -> list[tuple[int, list[int]]]:
    n = len(graph["nodes"])
    w: dict[tuple[int, int], int] = {}
    for u, v, x in graph["edges"]:
        w[(u, v)] = x
        if not graph["directed"]:
            w[(v, u)] = x
    found = []

    def extend(path: list[int], cost: int) -> None:
        if path[-1] == target:
            found.append((cost, list(path)))
            return
        for v in range(n):
            if v not in path and (path[-1], v) in w:
                path.append(v)
                extend(path, cost + w[(path[-2], v)])
                path.pop()

    extend([source], 0)
    return found


@given(seed=st.integers(0, 2**32))
def test_yen_finds_the_k_cheapest_loopless_paths(seed):
    inp = weighted_pair(Prng(seed))
    t = Tracer.none()
    g = t.graph("g", inp["graph"])
    paths = yen_k_shortest_paths.yen(g, t, inp["source"], inp["target"], inp["k"])
    every = simple_paths(inp["graph"], inp["source"], inp["target"])
    costs = sorted(cost for cost, _ in every)[: inp["k"]]
    assert [yen_k_shortest_paths.path_cost(g, p) for p in paths] == costs
    assert len({tuple(p) for p in paths}) == len(paths)
    assert all(p in [q for _, q in every] for p in paths)


def test_yen_presets():
    expected = {
        "six-towns": [[0, 2, 3, 5], [0, 2, 4, 5], [0, 1, 3, 5]],
        "road-grid": [[0, 1, 5, 6, 7], [0, 1, 2, 3, 7], [0, 4, 5, 6, 7]],
        "only-two-paths": [[0, 1, 3, 4], [0, 2, 3, 4]],
    }
    for name, paths in expected.items():
        inp = preset("graphs/yen-k-shortest-paths", name)
        t = Tracer.none()
        assert yen_k_shortest_paths.yen(t.graph("g", inp["graph"]), t, inp["source"], inp["target"], inp["k"]) == paths


# -- Betweenness centrality -----------------------------------------------------------------


def brute_betweenness(graph: dict) -> list[float]:
    """For every pair s < t, the share of shortest s-t paths through each other node, counted from both distance tables."""
    n = len(graph["nodes"])
    adj = [[] for _ in range(n)]
    for u, v, *_ in graph["edges"]:
        adj[u].append(v)
        adj[v].append(u)

    def bfs(s: int) -> tuple[list[int], list[int]]:
        dist, count = [-1] * n, [0] * n
        dist[s], count[s] = 0, 1
        queue = deque([s])
        while queue:
            v = queue.popleft()
            for w in adj[v]:
                if dist[w] < 0:
                    dist[w] = dist[v] + 1
                    queue.append(w)
                if dist[w] == dist[v] + 1:
                    count[w] += count[v]
        return dist, count

    tables = [bfs(s) for s in range(n)]
    result = [Fraction(0)] * n
    for s, t in itertools.combinations(range(n), 2):
        ds, cs = tables[s]
        dt, ct = tables[t]
        if ds[t] < 0:
            continue
        for v in range(n):
            if v not in (s, t) and ds[v] >= 0 and ds[v] + dt[v] == ds[t]:
                result[v] += Fraction(cs[v] * ct[v], cs[t])
    return [float(x) for x in result]


@given(seed=st.integers(0, 2**32))
def test_brandes_matches_counting_every_pair(seed):
    inp = unweighted_graph(Prng(seed))
    t = Tracer.none()
    g = t.graph("g", inp["graph"])
    labels = [g.label(v) for v in range(g.size())]
    result = betweenness_centrality.betweenness(g, t.table("counts", ["distance", "paths", "dependency"], labels), t, inp["shown"])
    expected = brute_betweenness(inp["graph"])
    assert all(abs(a - b) < 1e-9 for a, b in zip(result, expected))


def test_brandes_presets():
    expected = {"bridge": [0, 0, 8, 9, 8, 0, 0], "two-routes": [0.5, 1, 1, 3.5, 0], "ring": [2, 2, 2, 2, 2, 2]}
    for name, values in expected.items():
        inp = preset("graphs/betweenness-centrality", name)
        t = Tracer.none()
        g = t.graph("g", inp["graph"])
        labels = [g.label(v) for v in range(g.size())]
        result = betweenness_centrality.betweenness(g, t.table("counts", ["distance", "paths", "dependency"], labels), t, inp["shown"])
        assert all(abs(a - b) < 1e-9 for a, b in zip(result, values))


# -- Label propagation ------------------------------------------------------------------------


def reference_propagation(graph: dict, seed: int) -> list[int]:
    """The same rules, written independently: shuffle, take the most common neighbour label, settle ties at random."""
    n = len(graph["nodes"])
    adj = [[] for _ in range(n)]
    for u, v, *_ in graph["edges"]:
        adj[u].append(v)
        adj[v].append(u)
    prng = Prng(seed)
    label = list(range(n))
    order = list(range(n))

    def tops(u: int) -> list[int]:
        counts: dict[int, int] = {}
        for v in adj[u]:
            counts[label[v]] = counts.get(label[v], 0) + 1
        if not counts:
            return []
        most = max(counts.values())
        return sorted(l for l, k in counts.items() if k == most)

    for _ in range(label_propagation.MAX_ROUNDS):
        prng.shuffle(order)
        for u in order:
            best = tops(u)
            if len(best) == 1:
                label[u] = best[0]
            elif best:
                label[u] = best[prng.next_int(len(best))]
        if all(not tops(u) or label[u] in tops(u) for u in range(n)):
            break
    return label


@given(seed=st.integers(0, 2**32))
def test_label_propagation_matches_reference_and_stays_in_components(seed):
    inp = seeded_graph(Prng(seed))
    t = Tracer.none()
    labels = label_propagation.label_propagation(t.graph("g", inp["graph"]), t, Prng(inp["seed"]))
    assert labels == reference_propagation(inp["graph"], inp["seed"])
    # A label starts at its own node and only ever passes along an edge, so it never leaves that node's component.
    n = len(inp["graph"]["nodes"])
    component = list(range(n))
    for _ in range(n):
        for u, v, *_ in inp["graph"]["edges"]:
            component[u] = component[v] = min(component[u], component[v])
    assert all(component[v] == component[labels[v]] for v in range(n))


def test_label_propagation_presets():
    expected = {"two-cliques": 2, "three-groups": 3, "chain": 3, "chain-another-order": 1}
    for name, communities in expected.items():
        inp = preset("graphs/label-propagation", name)
        t = Watching()
        labels = label_propagation.label_propagation(t.graph("g", inp["graph"]), t, Prng(inp["seed"]))
        assert len(set(labels)) == communities == t.vars["communities"]
    t = Tracer.none()
    inp = preset("graphs/label-propagation", "two-cliques")
    labels = label_propagation.label_propagation(t.graph("g", inp["graph"]), t, Prng(inp["seed"]))
    assert len(set(labels[:4])) == 1 and len(set(labels[4:])) == 1
