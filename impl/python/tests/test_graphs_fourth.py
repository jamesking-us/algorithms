"""A fourth batch of graph topics and Strassen's multiplication, checked against independent references."""

import heapq
import json
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs_fourth import (
    graph_with_negative_edges,
    layered_network,
    map_with_scattered_walls,
    two_sided_graph,
    two_square_matrices,
)
from topics.graphs import (
    dinic_max_flow,
    edmonds_karp_max_flow,
    hopcroft_karp_matching,
    johnson_all_pairs,
    jump_point_search,
)
from topics.recursion import strassen_multiplication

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


# -- Dinic -----------------------------------------------------------------------------


def ford_fulkerson(spec: dict, source: int, sink: int) -> int:
    """Maximum flow by the plainest method: a matrix of spare capacity and any path a depth-first search finds."""
    n = len(spec["nodes"])
    spare = [[0] * n for _ in range(n)]
    for u, v, capacity in spec["edges"]:
        spare[u][v] += capacity

    def push(u: int, limit: int, seen: set[int]) -> int:
        if u == sink:
            return limit
        seen.add(u)
        for v in range(n):
            if spare[u][v] > 0 and v not in seen:
                sent = push(v, min(limit, spare[u][v]), seen)
                if sent > 0:
                    spare[u][v] -= sent
                    spare[v][u] += sent
                    return sent
        return 0

    total = 0
    while True:
        sent = push(source, 10**9, set())
        if sent == 0:
            return total
        total += sent


@given(seed=st.integers(0, 2**32))
def test_dinic_is_a_legal_flow_equal_to_ford_fulkerson_and_to_its_cut(seed):
    input = layered_network(Prng(seed))
    spec, source, sink = input["graph"], input["source"], input["sink"]
    t = Watching()
    total, flow, source_side, phases = dinic_max_flow.max_flow(t.graph("g", spec), t, source, sink)

    balance = [0] * len(spec["nodes"])  # what flows in minus what flows out
    for (u, v, capacity), f in zip(spec["edges"], flow):
        assert 0 <= f <= capacity
        balance[u] -= f
        balance[v] += f
    assert balance[sink] == total and balance[source] == -total
    assert all(b == 0 for u, b in enumerate(balance) if u not in (source, sink))

    assert total == ford_fulkerson(spec, source, sink)
    # Max-flow min-cut: the flow fills a cut exactly, so neither can be improved.
    assert source_side[source] and not source_side[sink]
    assert sum(c for u, v, c in spec["edges"] if source_side[u] and not source_side[v]) == total
    assert t.vars["total flow"] == t.vars["cut capacity"] == total
    # Each phase makes the sink strictly farther from the source, and it is never n or more edges away.
    assert phases <= max(0, len(spec["nodes"]) - 1)
    assert t.vars.get("phase", 0) == phases


def test_dinic_presets_and_edmonds_karp_agree():
    expected = {"textbook": (23, 2), "one-phase": (7, 1), "dead-end": (7, 2), "bipartite": (3, 2)}
    for name, (value, phases) in expected.items():
        input = preset("graphs/dinic-max-flow", name)
        t = Watching()
        total, _, _, took = dinic_max_flow.max_flow(t.graph("g", input["graph"]), t, input["source"], input["sink"])
        assert (total, took) == (value, phases)
        assert any("backwards" in note for note in t.notes) == (name == "bipartite")
        quiet = Tracer.none()
        other, _, _ = edmonds_karp_max_flow.max_flow(quiet.graph("g", input["graph"]), quiet, input["source"], input["sink"])
        assert other == total


def test_dinic_textbook_is_the_edmonds_karp_network():
    assert preset("graphs/dinic-max-flow", "textbook") == preset("graphs/edmonds-karp-max-flow", "textbook")


# -- Hopcroft-Karp ---------------------------------------------------------------------


def simple_matching(spec: dict, left: int) -> int:
    """The size of a largest matching, one augmenting path at a time (Kuhn's algorithm)."""
    n = len(spec["nodes"])
    beside = [[v for u, v in spec["edges"] if u == a] for a in range(left)]
    owner = [-1] * n

    def place(u: int, seen: set[int]) -> bool:
        for v in beside[u]:
            if v not in seen:
                seen.add(v)
                if owner[v] == -1 or place(owner[v], seen):
                    owner[v] = u
                    return True
        return False

    return sum(1 for u in range(left) if place(u, set()))


@given(seed=st.integers(0, 2**32))
def test_hopcroft_karp_is_a_matching_as_large_as_the_simple_method_finds(seed):
    input = two_sided_graph(Prng(seed))
    spec, left = input["graph"], input["left"]
    n = len(spec["nodes"])
    t = Watching()
    mate, phases, crowd = hopcroft_karp_matching.maximum_matching(t.graph("g", spec), t, left)

    edges = {(u, v) for u, v in spec["edges"]}
    matched = [u for u in range(left) if mate[u] != -1]
    for u in matched:
        assert (u, mate[u]) in edges and mate[mate[u]] == u  # a real edge, and both ends agree
    assert all(mate[mate[v]] == v for v in range(left, n) if mate[v] != -1)
    assert len({mate[u] for u in matched}) == len(matched)  # no right node is used twice
    assert len(matched) == simple_matching(spec, left)
    assert t.vars["matched"] == len(matched)

    # Hall's theorem: if a left node is free, the set named has fewer neighbours than members.
    if len(matched) < left:
        neighbours = {v for u, v in edges if u in crowd}
        assert len(neighbours) < len(crowd)
        assert len(crowd) - len(neighbours) == left - len(matched)
    else:
        assert crowd == []
    # Shortest augmenting paths get longer every phase: 1, 3, 5 ... edges, and never more than 2·left − 1.
    assert phases <= left


def test_hopcroft_karp_presets():
    expected = {"two-phases": (4, 2, ""), "undo": (3, 2, ""), "no-perfect": (3, 1, "b, c and d"), "six-by-six": (6, 3, "")}
    for name, (size, phases, crowd) in expected.items():
        input = preset("graphs/hopcroft-karp-matching", name)
        t = Watching()
        mate, took, _ = hopcroft_karp_matching.maximum_matching(t.graph("g", input["graph"]), t, input["left"])
        assert (sum(1 for u in range(input["left"]) if mate[u] != -1), took) == (size, phases)
        if crowd:
            assert f"On the left, {crowd} can be matched only with 2 and 3: 3 into 2 does not go" in t.notes[-1]
        else:
            assert t.notes == ["Every node is matched: the matching is perfect"]


# -- Johnson ---------------------------------------------------------------------------


def floyd_warshall(spec: dict) -> list[list[int | None]] | None:
    """Shortest distances between all pairs by the triple loop, or None if some cycle is negative."""
    n = len(spec["nodes"])
    far = float("inf")
    d = [[0 if i == j else far for j in range(n)] for i in range(n)]
    for u, v, weight in spec["edges"]:
        d[u][v] = min(d[u][v], weight)
    for k in range(n):
        for i in range(n):
            for j in range(n):
                d[i][j] = min(d[i][j], d[i][k] + d[k][j])
    if any(d[i][i] < 0 for i in range(n)):
        return None
    return [[None if x == far else x for x in row] for row in d]


@given(seed=st.integers(0, 2**32))
def test_johnson_agrees_with_floyd_warshall(seed):
    input = graph_with_negative_edges(Prng(seed))
    t = Watching()
    result = johnson_all_pairs.johnson(input["graph"], input["new_node"], t)
    assert result == floyd_warshall(input["graph"])
    assert (result is None) == any(note.startswith("Negative cycle") for note in t.notes)
    negative = any(weight < 0 for _, _, weight in input["graph"]["edges"])
    if result is not None:
        assert any("reweighting changes nothing" in note for note in t.notes) == (not negative)


def test_johnson_generator_covers_every_kind_of_graph():
    kinds = set()
    for seed in range(300):
        spec = graph_with_negative_edges(Prng(seed))["graph"]
        negative = any(weight < 0 for _, _, weight in spec["edges"])
        kinds.add("cycle" if floyd_warshall(spec) is None else "negative" if negative else "plain")
    assert kinds == {"cycle", "negative", "plain"}


def test_johnson_presets():
    two = preset("graphs/johnson-all-pairs", "two-negative")
    assert johnson_all_pairs.johnson(two["graph"], two["new_node"], Tracer.none()) == [
        [0, 1, -3, 2, -4], [3, 0, -4, 1, -1], [7, 4, 0, 5, 3], [2, -1, -5, 0, -2], [8, 5, 1, 6, 0]]
    detour = preset("graphs/johnson-all-pairs", "detour")
    result = johnson_all_pairs.johnson(detour["graph"], detour["new_node"], Tracer.none())
    assert result[0][2] == 1 and [0, 2, 2] in detour["graph"]["edges"]  # the direct edge costs 2
    assert result[1][0] is None  # nothing leads back to A
    for name, cycle in (("no-negative", False), ("negative-cycle", True)):
        input = preset("graphs/johnson-all-pairs", name)
        result = johnson_all_pairs.johnson(input["graph"], input["new_node"], Tracer.none())
        assert (result is None) == cycle and result == floyd_warshall(input["graph"])


# -- Jump point search -----------------------------------------------------------------

STEPS = [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)]


def legal_step(cells: list[str], r: int, c: int, dr: int, dc: int) -> bool:
    """A step to one of the eight neighbours; a diagonal one needs both cells it passes between to be open."""

    def open_at(row: int, col: int) -> bool:
        return 0 <= row < len(cells) and 0 <= col < len(cells[0]) and cells[row][col] != "#"

    return open_at(r + dr, c + dc) and open_at(r + dr, c) and open_at(r, c + dc)


def cheapest_by_dijkstra(cells: list[str], start: tuple[int, int], goal: tuple[int, int]) -> int | None:
    """The cost of a cheapest path with straight steps at 10 and diagonal steps at 14, or None if there is none."""
    best = {start: 0}
    heap = [(0, start)]
    while heap:
        cost, (r, c) = heapq.heappop(heap)
        if (r, c) == goal:
            return cost
        if cost > best[(r, c)]:
            continue
        for dr, dc in STEPS:
            if legal_step(cells, r, c, dr, dc):
                step = 10 if dr == 0 or dc == 0 else 14
                if cost + step < best.get((r + dr, c + dc), 10**9):
                    best[(r + dr, c + dc)] = cost + step
                    heapq.heappush(heap, (cost + step, (r + dr, c + dc)))
    return None


def check_jump_point_search(input: dict) -> Watching:
    cells = input["grid"]["cells"]
    t = Watching()
    grid = t.grid("grid", input["grid"])
    start, goal = tuple(input["start"]), tuple(input["goal"])
    path = jump_point_search.jump_point_search(grid, t, grid.cell(*start), grid.cell(*goal))
    expected = cheapest_by_dijkstra(cells, start, goal)
    if expected is None:
        assert path == [] and any("no route" in note for note in t.notes)
    else:
        # The path is a real walk from start to goal, one legal step at a time, and no walk is cheaper.
        assert path[0] == grid.cell(*start) and path[-1] == grid.cell(*goal)
        cost = 0
        for a, b in zip(path, path[1:]):
            dr, dc = grid.row(b) - grid.row(a), grid.col(b) - grid.col(a)
            assert (dr, dc) in STEPS and legal_step(cells, grid.row(a), grid.col(a), dr, dc)
            cost += 10 if dr == 0 or dc == 0 else 14
        assert cost == expected == t.vars["path cost"]
    return t


@given(seed=st.integers(0, 2**32))
def test_jump_point_search_finds_a_cheapest_path(seed):
    check_jump_point_search(map_with_scattered_walls(Prng(seed)))


@given(
    rows=st.integers(1, 7), cols=st.integers(1, 7), walls=st.sets(st.integers(0, 48)),
    start=st.integers(0, 48), goal=st.integers(0, 48),
)
def test_jump_point_search_on_small_maps_of_every_shape(rows, cols, walls, start, goal):
    start, goal = start % (rows * cols), goal % (rows * cols)
    cells = [
        "".join("#" if r * cols + c in walls and r * cols + c not in (start, goal) else "." for c in range(cols))
        for r in range(rows)
    ]
    check_jump_point_search({"grid": {"cells": cells}, "start": divmod(start, cols), "goal": divmod(goal, cols)})


def test_jump_point_search_presets():
    # For each map: the cost of the path, then how many cells jump point search and A* take off their queues.
    expected = {"open-field": (120, 3, 11), "wall-with-gap": (134, 5, 41), "rooms": (170, 14, 66), "no-route": (None, 5, 72)}
    for name, (cost, took, plain) in expected.items():
        t = check_jump_point_search(preset("graphs/jump-point-search", name))
        counts = [int(word) for word in t.notes[-1].replace(".", " ").split() if word.isdigit()]
        assert (counts[0], counts[2]) == (took, plain) and t.vars["expanded"] == took
        assert t.vars.get("path cost") == cost


# -- Strassen --------------------------------------------------------------------------


def triple_loop(a: list[list[int]], b: list[list[int]]) -> list[list[int]]:
    """The product by the definition: row i of a times column j of b."""
    n = len(a)
    return [[sum(a[i][k] * b[k][j] for k in range(n)) for j in range(n)] for i in range(n)]


def as_table(values: list[list[int]]) -> dict:
    labels = [str(k + 1) for k in range(len(values))]
    return {"row_labels": labels, "col_labels": labels, "values": values}


def check_strassen(input: dict) -> Watching:
    a, b = input["a"]["values"], input["b"]["values"]
    n = len(a)
    t = Watching()
    assert strassen_multiplication.strassen(input["a"], input["b"], t) == triple_loop(a, b)
    assert t.vars["schoolbook multiplications"] == n**3
    assert t.vars["multiplications"] == 7 ** (n.bit_length() - 1)  # seven for every halving, whatever the numbers
    return t


@given(seed=st.integers(0, 2**32))
def test_strassen_agrees_with_the_triple_loop(seed):
    check_strassen(two_square_matrices(Prng(seed)))


@given(data=st.data(), power=st.integers(0, 3))
def test_strassen_with_larger_and_negative_entries(data, power):
    n = 1 << power
    matrix = st.lists(st.lists(st.integers(-1000, 1000), min_size=n, max_size=n), min_size=n, max_size=n)
    check_strassen({"a": as_table(data.draw(matrix)), "b": as_table(data.draw(matrix))})


def test_strassen_generator_makes_every_size():
    sizes = {len(two_square_matrices(Prng(seed))["a"]["values"]) for seed in range(100)}
    assert sizes == {1, 2, 4, 8}


def test_strassen_presets():
    expected = {"two-by-two": 7, "four-by-four": 49, "identity": 49, "eight-by-eight": 343}
    for name, count in expected.items():
        t = check_strassen(preset("recursion/strassen-multiplication", name))
        assert t.vars["multiplications"] == count
        assert len(t.notes) == (0 if name == "two-by-two" else 1)  # the note about products drawn as one node
    two = preset("recursion/strassen-multiplication", "two-by-two")
    assert triple_loop(two["a"]["values"], two["b"]["values"]) == [[19, 22], [43, 50]]
    identity = preset("recursion/strassen-multiplication", "identity")
    assert triple_loop(identity["a"]["values"], identity["b"]["values"]) == identity["a"]["values"]
