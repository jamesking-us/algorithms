"""A third batch of graph topics, checked against brute force and independent references."""

import json
from fractions import Fraction
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs_third import (
    blank_grid_and_seed,
    graph_and_colouring_order,
    graph_and_two_ends,
    graph_drawn_in_one_stroke,
    graph_with_questions,
    graph_with_weak_points,
    network_and_two_ends,
    small_web,
)
from topics.graphs import (
    bidirectional_search,
    bridges_and_articulation_points,
    edmonds_karp_max_flow,
    eulerian_path,
    graph_colouring,
    graph_representations,
    maze_generation,
    pagerank,
)

CATALOG = Path(__file__).resolve().parents[3] / "catalog" / "graphs"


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


def arcs_of(spec: dict) -> set[tuple[int, int]]:
    """Every ordered pair (u, v) joined by an edge from u to v."""
    arcs = {(e[0], e[1]) for e in spec["edges"]}
    if not spec["directed"]:
        arcs |= {(v, u) for u, v in arcs}
    return arcs


def reference_distances(spec: dict, source: int) -> list[int]:
    """Fewest edges from the source to each node by relaxing every arc n times (-1 if unreachable)."""
    n = len(spec["nodes"])
    dist = [-1] * n
    dist[source] = 0
    for _ in range(n):
        for u, v in arcs_of(spec):
            if dist[u] != -1 and (dist[v] == -1 or dist[u] + 1 < dist[v]):
                dist[v] = dist[u] + 1
    return dist


# -- graph representations -------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_matrix_and_lists_hold_exactly_the_edges(seed):
    input = graph_with_questions(Prng(seed))
    spec = input["graph"]
    n = len(spec["nodes"])
    arcs = arcs_of(spec)
    t = Tracer.none()
    g = t.graph("g", spec)
    matrix = graph_representations.build_matrix(g, t)
    lists = graph_representations.build_lists(g, t)
    for u, v, _ in g.edges():
        graph_representations.add_edge(matrix, lists, u, v, g.directed)

    for u in range(n):
        for v in range(n):
            assert graph_representations.matrix_has_edge(matrix, u, v) == ((u, v) in arcs)
            assert (graph_representations.list_position(lists, u, v) != -1) == ((u, v) in arcs)
        expected = [v for v in range(n) if (u, v) in arcs]
        assert graph_representations.matrix_neighbours(matrix, u) == expected
        assert sorted(graph_representations.list_neighbours(lists, u)) == expected
    assert sum(lists.size(u) for u in range(n)) == len(arcs)  # the lists store nothing but edges


@given(seed=st.integers(0, 2**32))
def test_questions_are_answered_and_costed(seed):
    input = graph_with_questions(Prng(seed))
    spec = input["graph"]
    n = len(spec["nodes"])
    arcs = arcs_of(spec)
    t = Watching()
    g = t.graph("g", spec)
    matrix = graph_representations.build_matrix(g, t)
    lists = graph_representations.build_lists(g, t)
    for u, v, _ in g.edges():
        graph_representations.add_edge(matrix, lists, u, v, g.directed)

    for u, v in input["edge_queries"]:
        degree = sum(1 for a, _ in arcs if a == u)
        assert graph_representations.ask_edge(g, matrix, lists, t, u, v) == ((u, v) in arcs)
        assert t.vars["matrix cells read"] == 1
        assert 1 <= t.vars["list entries read"] <= degree if (u, v) in arcs else t.vars["list entries read"] == degree
    for u in input["neighbour_queries"]:
        expected = [v for v in range(n) if (u, v) in arcs]
        assert graph_representations.ask_neighbours(g, matrix, lists, t, u) == expected
        assert t.vars["matrix cells read"] == n
        assert t.vars["list entries read"] == len(expected)


# -- bidirectional search --------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_bidirectional_search_finds_a_shortest_path(seed):
    input = graph_and_two_ends(Prng(seed))
    spec, source, target = input["graph"], input["source"], input["target"]
    arcs = arcs_of(spec)
    shortest = reference_distances(spec, source)
    t = Tracer.none()
    path = bidirectional_search.bidirectional_search(t.graph("g", spec), t, source, target)
    if shortest[target] == -1:
        assert path == []
        return
    assert path[0] == source and path[-1] == target
    assert len(path) - 1 == shortest[target]
    assert all((u, v) in arcs for u, v in zip(path, path[1:]))


@given(seed=st.integers(0, 2**32))
def test_plain_search_count_is_what_breadth_first_search_does(seed):
    input = graph_and_two_ends(Prng(seed))
    spec, source, target = input["graph"], input["source"], input["target"]
    dist = reference_distances(spec, source)
    t = Tracer.none()
    processed = bidirectional_search.nodes_processed_by_plain_search(t.graph("g", spec), source, target)
    if dist[target] == -1:
        assert processed == sum(1 for d in dist if d != -1)  # the source's whole component
    else:
        # Every node nearer than the target's last-but-one layer is processed, and none at the target's distance.
        assert sum(1 for d in dist if 0 <= d < dist[target] - 1) < processed or dist[target] == 0
        assert processed <= sum(1 for d in dist if 0 <= d < dist[target])


def test_bidirectional_presets_process_fewer_nodes_than_plain_search():
    expected = {"two-districts": (6, 10, 4), "street-grid": (7, 14, 4), "island": (6, 11, -1)}
    for name, (both, plain, length) in expected.items():
        input = preset("bidirectional-search", name)
        t = Watching()
        g = t.graph("g", input["graph"])
        path = bidirectional_search.bidirectional_search(g, t, input["source"], input["target"])
        assert len(path) - 1 == length
        assert t.vars["nodes processed"] == both
        assert bidirectional_search.nodes_processed_by_plain_search(g, input["source"], input["target"]) == plain


# -- maze generation -------------------------------------------------------------------


def carve(input: dict) -> tuple[list[str], list[bool]]:
    t = Tracer.none()
    maze = t.grid("maze", input["grid"])
    prng = Prng(input["seed"])
    if input["algorithm"] == "prim":
        return input["grid"]["cells"], maze_generation.carve_by_prim(maze, prng)
    return input["grid"]["cells"], maze_generation.carve_by_backtracking(maze, t, prng)


@given(seed=st.integers(0, 2**32))
def test_maze_is_a_spanning_tree_of_the_rooms(seed):
    input = blank_grid_and_seed(Prng(seed))
    cells, open_cell = carve(input)
    rows, cols = len(cells), len(cells[0])
    is_open = lambda r, c: open_cell[r * cols + c]  # noqa: E731
    rooms = [(r, c) for r in range(1, rows, 2) for c in range(1, cols, 2)]

    assert all(is_open(r, c) for r, c in rooms)
    for r in range(rows):
        for c in range(cols):
            if r % 2 == 0 and c % 2 == 0 or r in (0, rows - 1) or c in (0, cols - 1):
                assert not is_open(r, c)  # pillars and the border are never carved
    assert sum(open_cell) - len(rooms) == len(rooms) - 1  # a tree has one edge fewer than it has nodes

    reached = {(1, 1)}
    frontier = [(1, 1)]
    while frontier:
        r, c = frontier.pop()
        for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
            if is_open(nr, nc) and (nr, nc) not in reached:
                reached.add((nr, nc))
                frontier.append((nr, nc))
    assert all(room in reached for room in rooms)  # connected, so with rooms - 1 openings it is a tree


@given(seed=st.integers(0, 2**32))
def test_maze_dead_ends_and_determinism(seed):
    input = blank_grid_and_seed(Prng(seed))
    cells, open_cell = carve(input)
    assert carve(input)[1] == open_cell  # the same seed carves the same maze
    rows, cols = len(cells), len(cells[0])
    dead_ends = 0
    for r in range(1, rows, 2):
        for c in range(1, cols, 2):
            ways_out = sum(open_cell[nr * cols + nc] for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)))
            dead_ends += ways_out == 1
    t = Tracer.none()
    assert maze_generation.count_dead_ends(t.grid("maze", input["grid"]), open_cell) == dead_ends


def test_prim_makes_more_dead_ends_than_the_backtracker_on_the_presets():
    counts = {}
    for name in ("backtracker", "prim"):
        input = preset("maze-generation", name)
        cells, open_cell = carve(input)
        t = Tracer.none()
        counts[name] = maze_generation.count_dead_ends(t.grid("maze", input["grid"]), open_cell)
    assert counts == {"backtracker": 6, "prim": 17}


# -- bridges and articulation points ---------------------------------------------------


def count_pieces(n: int, edges: list[tuple[int, int]], without: int = -1) -> int:
    """The number of connected pieces, by merging labels until nothing changes. `without` leaves a node out."""
    piece = list(range(n))
    changed = True
    while changed:
        changed = False
        for u, v in edges:
            if without not in (u, v) and piece[u] != piece[v]:
                piece[u] = piece[v] = min(piece[u], piece[v])
                changed = True
    return len({piece[u] for u in range(n) if u != without})


@given(seed=st.integers(0, 2**32))
def test_bridges_and_cut_vertices_match_removing_each_one(seed):
    spec = graph_with_weak_points(Prng(seed))["graph"]
    n = len(spec["nodes"])
    edges = [(e[0], e[1]) for e in spec["edges"]]
    whole = count_pieces(n, edges)
    expected_bridges = {frozenset(e) for e in edges if count_pieces(n, [f for f in edges if f != e]) > whole}
    # Taking out a node that has edges leaves at least as many pieces; more means it was holding some together.
    expected_cuts = [u for u in range(n) if any(u in e for e in edges) and count_pieces(n, edges, without=u) > whole]

    t = Tracer.none()
    bridges, cuts = bridges_and_articulation_points.bridges_and_articulation_points(t.graph("g", spec), t)
    assert {frozenset(b) for b in bridges} == expected_bridges
    assert len(bridges) == len(expected_bridges)
    assert cuts == expected_cuts


def test_bridge_presets():
    expected = {"two-cycles": (1, ["C", "D"]), "tree": (6, ["A", "B", "C"]), "bow-tie": (0, ["C"]), "two-connected": (0, [])}
    for name, (bridge_count, cut_labels) in expected.items():
        spec = preset("bridges-and-articulation-points", name)["graph"]
        t = Tracer.none()
        g = t.graph("g", spec)
        bridges, cuts = bridges_and_articulation_points.bridges_and_articulation_points(g, t)
        assert len(bridges) == bridge_count
        assert [g.label(u) for u in cuts] == cut_labels


# -- Edmonds-Karp maximum flow ---------------------------------------------------------


def smallest_cut(spec: dict, source: int, sink: int) -> int:
    """The cheapest way to split the nodes with the source on one side and the sink on the other, by trying all."""
    n = len(spec["nodes"])
    best = -1
    for chosen in range(1 << n):
        if chosen >> source & 1 and not chosen >> sink & 1:
            cost = sum(c for u, v, c in spec["edges"] if chosen >> u & 1 and not chosen >> v & 1)
            best = cost if best == -1 else min(best, cost)
    return best


@given(seed=st.integers(0, 2**32))
def test_max_flow_is_a_legal_flow_as_large_as_the_smallest_cut(seed):
    input = network_and_two_ends(Prng(seed))
    spec, source, sink = input["graph"], input["source"], input["sink"]
    t = Watching()
    total, flow, source_side = edmonds_karp_max_flow.max_flow(t.graph("g", spec), t, source, sink)

    balance = [0] * len(spec["nodes"])  # what flows in minus what flows out
    for (u, v, capacity), f in zip(spec["edges"], flow):
        assert 0 <= f <= capacity
        balance[u] -= f
        balance[v] += f
    assert balance[sink] == total and balance[source] == -total
    assert all(b == 0 for u, b in enumerate(balance) if u not in (source, sink))

    # No flow can exceed any cut, so a flow that equals one is a maximum and that cut is a minimum.
    assert total == smallest_cut(spec, source, sink)
    assert source_side[source] and not source_side[sink]
    assert sum(c for u, v, c in spec["edges"] if source_side[u] and not source_side[v]) == total
    assert t.vars["total flow"] == t.vars["cut capacity"] == total


def test_flow_presets():
    expected = {"textbook": 23, "undo": 7, "bottleneck": 3}
    for name, value in expected.items():
        input = preset("edmonds-karp-max-flow", name)
        t = Watching()
        total, _, _ = edmonds_karp_max_flow.max_flow(t.graph("g", input["graph"]), t, input["source"], input["sink"])
        assert total == value
        assert any("backwards" in note for note in t.notes) == (name == "undo")


# -- Eulerian path ---------------------------------------------------------------------


def some_walk_uses_every_edge(n: int, edges: list[tuple[int, int]]) -> bool:
    """Try every walk: from each start, go on along any unused edge at the current node."""
    full = (1 << len(edges)) - 1
    hopeless = set()

    def extend(at: int, used: int) -> bool:
        if used == full:
            return True
        if (at, used) in hopeless:
            return False
        for k, (u, v) in enumerate(edges):
            if not used >> k & 1 and at in (u, v) and extend(u + v - at, used | 1 << k):
                return True
        hopeless.add((at, used))
        return False

    return any(extend(start, 0) for start in range(n))


@given(seed=st.integers(0, 2**32))
def test_eulerian_trail_uses_every_edge_once_exactly_when_some_walk_can(seed):
    spec = graph_drawn_in_one_stroke(Prng(seed))["graph"]
    edges = [(e[0], e[1]) for e in spec["edges"]]
    t = Tracer.none()
    trail = eulerian_path.eulerian_trail(t.graph("g", spec), t)
    if not some_walk_uses_every_edge(len(spec["nodes"]), edges):
        assert trail == []
        return
    assert len(trail) == len(edges) + 1
    assert sorted(sorted(step) for step in zip(trail, trail[1:])) == sorted(sorted(e) for e in edges)


def test_eulerian_presets():
    labels = {}
    odd = {}
    for name in ("circuit", "house", "konigsberg"):
        t = Watching()
        g = t.graph("g", preset("eulerian-path", name)["graph"])
        labels[name] = "".join(g.label(u) for u in eulerian_path.eulerian_trail(g, t))
        odd[name] = t.vars["odd nodes"]
    assert labels == {"circuit": "ACEDCBGFBA", "house": "BDECADCBA", "konigsberg": ""}
    assert odd == {"circuit": 0, "house": 2, "konigsberg": 4}


# -- graph colouring -------------------------------------------------------------------


def fewest_colours(n: int, arcs: set[tuple[int, int]]) -> int:
    """The chromatic number, by trying every assignment of 1, 2, 3, ... colours in turn."""
    colour = [0] * n

    def place(u: int, limit: int) -> bool:
        if u == n:
            return True
        for c in range(1, limit + 1):
            if all(colour[v] != c for v in range(u) if (u, v) in arcs):
                colour[u] = c
                if place(u + 1, limit):
                    return True
        return False

    return next(limit for limit in range(1, n + 1) if place(0, limit))


@given(seed=st.integers(0, 2**32))
def test_greedy_colouring_is_proper_and_never_skips_a_free_colour(seed):
    input = graph_and_colouring_order(Prng(seed))
    spec = input["graph"]
    n = len(spec["nodes"])
    arcs = arcs_of(spec)
    best = fewest_colours(n, arcs)
    t = Tracer.none()
    g = t.graph("g", spec)
    by_degree = graph_colouring.largest_degree_first(g)
    degree = [sum(1 for a, _ in arcs if a == u) for u in range(n)]
    assert sorted(by_degree) == list(range(n))
    assert all((-degree[a], a) < (-degree[b], b) for a, b in zip(by_degree, by_degree[1:]))

    for k, order in enumerate((input["order"], by_degree)):
        colour = graph_colouring.greedy_colouring(g, t, order, f"order {k}")
        assert all(colour[u] != colour[v] for u, v in arcs)
        assert best <= max(colour) <= max(degree) + 1
        placed = set()
        for u in order:
            earlier = {colour[v] for v in placed if (u, v) in arcs}
            assert colour[u] == min(c for c in range(1, n + 1) if c not in earlier)
            placed.add(u)


def test_colouring_presets_show_that_the_order_matters():
    expected = {"hubs": (3, 2, 2), "crown": (4, 2, 2), "beaten": (3, 4, 3)}
    for name, (given_order, degree_order, best) in expected.items():
        input = preset("graph-colouring", name)
        t = Watching()
        graph_colouring.run(input, t)
        assert t.vars["colours, given order"] == given_order
        assert t.vars["colours, degree order"] == degree_order
        assert fewest_colours(len(input["graph"]["nodes"]), arcs_of(input["graph"])) == best


# -- PageRank --------------------------------------------------------------------------


def exact_ranks(spec: dict, damping: Fraction) -> list[Fraction]:
    """The ranks that power iteration converges to, by solving the equations exactly with fractions."""
    n = len(spec["nodes"])
    links = [[e[1] for e in spec["edges"] if e[0] == u] for u in range(n)]
    # rank[v] = (1 - d)/n + d * sum over u of rank[u] * (share of u's rank that goes to v)
    rows = [[Fraction(int(u == v)) for u in range(n)] + [(1 - damping) / n] for v in range(n)]
    for u in range(n):
        targets = links[u] or list(range(n))  # a page with no links gives to every page
        for v in targets:
            rows[v][u] -= damping / len(targets)
    for k in range(n):  # Gauss-Jordan elimination
        pivot = next(r for r in range(k, n) if rows[r][k] != 0)
        rows[k], rows[pivot] = rows[pivot], rows[k]
        rows[k] = [x / rows[k][k] for x in rows[k]]
        for r in range(n):
            if r != k:
                rows[r] = [x - rows[r][k] * y for x, y in zip(rows[r], rows[k])]
    return [rows[v][n] for v in range(n)]


@given(seed=st.integers(0, 2**32))
def test_pagerank_settles_on_the_exact_solution(seed):
    spec = small_web(Prng(seed))["graph"]
    t = Watching()
    rank = pagerank.pagerank(t.graph("g", spec), t)
    exact = exact_ranks(spec, Fraction(85, 100))
    assert all(r > 0 for r in rank)
    assert abs(sum(rank) - 1) < 1e-9
    assert t.vars["round"] < pagerank.MAX_ROUNDS
    # A round shrinks the distance to the answer by the damping factor, so the last change bounds what is left.
    bound = pagerank.TOLERANCE * pagerank.DAMPING / (1 - pagerank.DAMPING)
    assert sum(abs(r - float(e)) for r, e in zip(rank, exact)) <= bound


def test_pagerank_presets():
    ranks = {}
    rounds = {}
    for name in ("hub", "cycle", "dangling", "link-farm"):
        t = Watching()
        g = t.graph("g", preset("pagerank", name)["graph"])
        rank = pagerank.pagerank(g, t)
        ranks[name] = {g.label(u): rank[u] for u in range(g.size())}
        rounds[name] = t.vars["round"]
    assert rounds == {"hub": 16, "cycle": 1, "dangling": 8, "link-farm": 12}
    assert set(ranks["cycle"].values()) == {0.2}
    hub = ranks["hub"]
    assert hub["H"] > hub["A"] > hub["B"] > hub["C"] == hub["D"] == hub["E"]
    assert sorted(ranks["dangling"], key=ranks["dangling"].get, reverse=True) == ["A", "C", "B", "D"]
    farm = ranks["link-farm"]
    assert max(farm, key=farm.get) == "S" and min(farm[p] for p in "pqrs") > farm["B"]
