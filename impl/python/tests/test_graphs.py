"""Graph topics checked against independent reference implementations."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from algoviz.generate import random_graph
from topics.graphs import breadth_first_search as bfs


def reference_distances(spec: dict, source: int) -> list[int]:
    """Shortest edge counts by repeated relaxation (Bellman-Ford style), not a queue."""
    n = len(spec["nodes"])
    dist = [-1] * n
    dist[source] = 0
    pairs = [(e[0], e[1]) for e in spec["edges"]]
    if not spec["directed"]:
        pairs += [(v, u) for u, v in pairs]
    for _ in range(n):
        for u, v in pairs:
            if dist[u] != -1 and (dist[v] == -1 or dist[u] + 1 < dist[v]):
                dist[v] = dist[u] + 1
    return dist


@given(seed=st.integers(0, 2**32), directed=st.booleans())
def test_bfs_distances(seed, directed):
    prng = Prng(seed)
    spec = random_graph(prng, directed=directed)
    source = prng.next_int(len(spec["nodes"]))
    t = Tracer.none()
    assert bfs.breadth_first_search(t.graph("g", spec), t, source) == reference_distances(spec, source)


def reference_costs(spec: dict, source: int) -> list[float]:
    """Cheapest route costs by repeated relaxation of every edge (Bellman-Ford)."""
    n = len(spec["nodes"])
    cost = [float("inf")] * n
    cost[source] = 0
    triples = [(e[0], e[1], e[2]) for e in spec["edges"]]
    if not spec["directed"]:
        triples += [(v, u, w) for u, v, w in triples]
    for _ in range(n):
        for u, v, w in triples:
            cost[v] = min(cost[v], cost[u] + w)
    return cost


@given(seed=st.integers(0, 2**32), directed=st.booleans())
def test_dijkstra_costs(seed, directed):
    from topics.graphs import dijkstra

    prng = Prng(seed)
    spec = random_graph(prng, directed=directed, weighted=True)
    source = prng.next_int(len(spec["nodes"]))
    t = Tracer.none()
    assert dijkstra.dijkstra(t.graph("g", spec), t, source) == reference_costs(spec, source)


def reference_grid_distance(cells: list[str], start: list[int], goal: list[int]) -> int:
    """Steps from start to goal by repeatedly relaxing every pair of adjacent open cells."""
    rows, cols = len(cells), len(cells[0])
    far = rows * cols
    dist = [[far] * cols for _ in range(rows)]
    dist[start[0]][start[1]] = 0
    for _ in range(rows * cols):
        for r in range(rows):
            for c in range(cols):
                if cells[r][c] == "#":
                    continue
                for nr, nc in ((r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1)):
                    if 0 <= nr < rows and 0 <= nc < cols and cells[nr][nc] != "#":
                        dist[r][c] = min(dist[r][c], dist[nr][nc] + 1)
    return dist[goal[0]][goal[1]] if dist[goal[0]][goal[1]] < far else -1


@given(seed=st.integers(0, 2**32))
def test_a_star_finds_a_shortest_path(seed):
    from fuzzing.graphs import map_start_and_goal
    from topics.graphs import a_star

    input = map_start_and_goal(Prng(seed))
    cells = input["grid"]["cells"]
    t = Tracer.none()
    grid = t.grid("grid", input["grid"])
    start, goal = grid.cell(*input["start"]), grid.cell(*input["goal"])
    path = a_star.a_star(grid, t, start, goal)
    expected = reference_grid_distance(cells, input["start"], input["goal"])
    if expected == -1:
        assert path == []
        return
    assert len(path) - 1 == expected
    assert path[0] == start and path[-1] == goal
    for u, v in zip(path, path[1:]):
        assert abs(grid.row(u) - grid.row(v)) + abs(grid.col(u) - grid.col(v)) == 1
        assert not grid.is_wall(grid.row(v), grid.col(v))


# -- helpers for the tests below -------------------------------------------------------


def arcs(spec: dict) -> list[tuple[int, int, float]]:
    """Every edge as a one-way (u, v, weight). An undirected edge appears once in each direction."""
    triples = [(e[0], e[1], e[2] if len(e) > 2 else 1) for e in spec["edges"]]
    if not spec["directed"]:
        triples += [(v, u, w) for u, v, w in triples]
    return triples


def can_reach(spec: dict) -> list[list[bool]]:
    """can_reach(spec)[u][v]: does a route of one or more edges lead from u to v? (Warshall's closure.)"""
    n = len(spec["nodes"])
    reach = [[False] * n for _ in range(n)]
    for u, v, _ in arcs(spec):
        reach[u][v] = True
    for k in range(n):
        for u in range(n):
            for v in range(n):
                reach[u][v] = reach[u][v] or (reach[u][k] and reach[k][v])
    return reach


def pieces(n: int, edges: list) -> int:
    """How many connected pieces the edges leave n nodes in, found by merging labels edge by edge."""
    label = list(range(n))
    for u, v, *_ in edges:
        old, new = label[u], label[v]
        label = [new if x == old else x for x in label]
    return len(set(label))


# -- depth-first search ----------------------------------------------------------------


def reference_preorder(spec: dict, source: int) -> list[int]:
    """Depth-first discovery order with an explicit stack instead of recursion."""
    neighbours = [[] for _ in spec["nodes"]]
    for edge in spec["edges"]:
        neighbours[edge[0]].append(edge[1])
        if not spec["directed"]:
            neighbours[edge[1]].append(edge[0])
    order, stack = [], [source]
    while stack:
        u = stack.pop()
        if u not in order:
            order.append(u)
            stack.extend(reversed(neighbours[u]))
    return order


@given(seed=st.integers(0, 2**32), directed=st.booleans())
def test_dfs_order(seed, directed):
    from topics.graphs import depth_first_search as dfs

    prng = Prng(seed)
    spec = random_graph(prng, directed=directed)
    source = prng.next_int(len(spec["nodes"]))
    t = Tracer.none()
    order = dfs.depth_first_search(t.graph("g", spec), t, source)
    reach = can_reach(spec)
    assert sorted(order) == [v for v in range(len(spec["nodes"])) if v == source or reach[source][v]]
    assert order == reference_preorder(spec, source)


# -- topological sort ------------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_topological_order(seed):
    from fuzzing.graphs import directed_graph_often_acyclic
    from topics.graphs import topological_sort as topo

    spec = directed_graph_often_acyclic(Prng(seed))["graph"]
    n = len(spec["nodes"])
    t = Tracer.none()
    order = topo.topological_sort(t.graph("g", spec), t)
    reach = can_reach(spec)
    # A node can be placed unless it lies on a cycle or somewhere downstream of one.
    on_cycle = [c for c in range(n) if reach[c][c]]
    placeable = [v for v in range(n) if not any(c == v or reach[c][v] for c in on_cycle)]
    assert sorted(order) == placeable
    position = {node: k for k, node in enumerate(order)}
    for u, v, _ in arcs(spec):
        if v in position:
            assert u in position and position[u] < position[v]  # every edge points forward


# -- connected components --------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_connected_components(seed):
    from fuzzing.graphs import graph_in_pieces
    from topics.graphs import connected_components as cc

    spec = graph_in_pieces(Prng(seed))["graph"]
    n = len(spec["nodes"])
    t = Tracer.none()
    component = cc.connected_components(t.graph("g", spec), t)
    reach = can_reach(spec)
    for u in range(n):
        for v in range(u + 1, n):
            assert (component[u] == component[v]) == reach[u][v]
    # Components are numbered 1, 2, 3... in the order of their first node.
    first_seen = [component[u] for u in range(n) if component[u] not in component[:u]]
    assert first_seen == list(range(1, len(first_seen) + 1))


# -- cycle detection -------------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_find_cycle(seed):
    from fuzzing.graphs import directed_graph_often_cyclic
    from topics.graphs import cycle_detection

    spec = directed_graph_often_cyclic(Prng(seed))["graph"]
    t = Tracer.none()
    cycle = cycle_detection.find_cycle(t.graph("g", spec), t)
    reach = can_reach(spec)
    if any(reach[v][v] for v in range(len(spec["nodes"]))):
        edges = {(u, v) for u, v, _ in arcs(spec)}
        assert len(cycle) > 0 and len(set(cycle)) == len(cycle)
        assert all((cycle[k - 1], cycle[k]) in edges for k in range(len(cycle)))  # k = 0 closes the loop
    else:
        assert cycle == []


# -- Bellman-Ford ----------------------------------------------------------------------


def cheapest_by_trying_every_path(spec: dict, source: int) -> list[float] | None:
    """Walk every simple path from source. Return the cheapest cost found for each node, or None
    if one of the paths can close a cycle whose total weight is negative."""
    n = len(spec["nodes"])
    out = [[] for _ in range(n)]
    for u, v, w in arcs(spec):
        out[u].append((v, w))
    best = [float("inf")] * n
    cost_at = {}  # the cost of reaching each node on the path being walked
    negative_cycle = False

    def walk(u: int, cost: float) -> None:
        nonlocal negative_cycle
        cost_at[u] = cost
        best[u] = min(best[u], cost)
        for v, w in out[u]:
            if v in cost_at:
                negative_cycle = negative_cycle or cost + w - cost_at[v] < 0
            else:
                walk(v, cost + w)
        del cost_at[u]

    walk(source, 0)
    return None if negative_cycle else best


@given(seed=st.integers(0, 2**32))
def test_bellman_ford_costs(seed):
    from fuzzing.graphs import graph_with_negative_weights
    from topics.graphs import bellman_ford as bf

    input = graph_with_negative_weights(Prng(seed), max_nodes=7)
    spec, source = input["graph"], input["source"]
    t = Tracer.none()
    assert bf.bellman_ford(t.graph("g", spec), t, source) == cheapest_by_trying_every_path(spec, source)


@given(seed=st.integers(0, 2**32))
def test_bellman_ford_marks_a_negative_cycle(seed):
    import io
    import json

    from fuzzing.graphs import graph_with_negative_weights
    from topics.graphs import bellman_ford as bf

    input = graph_with_negative_weights(Prng(seed))
    spec, source = input["graph"], input["source"]
    out = io.StringIO()
    t = Tracer(out)
    if bf.bellman_ford(t.graph("g", spec), t, source) is None:
        events = [json.loads(line) for line in out.getvalue().splitlines()]
        marked = [(e["u"], e["v"]) for e in events if e["op"] == "graph.edge" and e["state"] == "path"]
        weight = {(u, v): w for u, v, w in arcs(spec)}
        assert len(set(marked)) == len(marked) > 0
        # The cycle is marked backwards: each edge ends where the one marked before it starts.
        assert all(marked[k][1] == marked[k - 1][0] for k in range(len(marked)))
        assert sum(weight[edge] for edge in marked) < 0


# -- minimum spanning trees: Prim and Kruskal ------------------------------------------


def lightest_spanning_forest(n: int, edges: list) -> float:
    """Brute force: the smallest total weight of any set of edges that joins everything `edges` joins."""
    from itertools import combinations

    target = pieces(n, edges)
    candidates = (subset for subset in combinations(edges, n - target) if pieces(n, subset) == target)
    return min(sum(weight for _, _, weight in subset) for subset in candidates)


@given(seed=st.integers(0, 2**32))
def test_minimum_spanning_trees(seed):
    from fuzzing.graphs import weighted_graph_with_ties
    from topics.graphs import kruskal, prim

    prng = Prng(seed)
    spec = weighted_graph_with_ties(prng, max_nodes=6)
    n = len(spec["nodes"])
    start = prng.next_int(n)
    t = Tracer.none()

    # Kruskal: a spanning forest of the whole graph with the smallest possible total weight.
    chosen = kruskal.kruskal(t.graph("g", spec), t)
    assert all(list(edge) in spec["edges"] for edge in chosen)
    assert len(chosen) == n - pieces(n, spec["edges"])
    assert pieces(n, chosen) == pieces(n, spec["edges"])
    assert sum(weight for _, _, weight in chosen) == lightest_spanning_forest(n, spec["edges"])

    # Prim: a spanning tree of the start node's component with the smallest possible total weight.
    parent = prim.prim(t.graph("g", spec), t, start)
    reach = can_reach(spec)
    weight = {(u, v): w for u, v, w in arcs(spec)}
    tree = [(parent[v], v, weight[(parent[v], v)]) for v in range(n) if parent[v] != -1]
    component_edges = [e for e in spec["edges"] if e[0] == start or reach[start][e[0]]]
    assert [v for _, v, _ in tree] == [v for v in range(n) if v != start and reach[start][v]]
    assert pieces(n, tree) == pieces(n, component_edges)
    assert sum(w for _, _, w in tree) == lightest_spanning_forest(n, component_edges)


@given(seed=st.integers(0, 2**32))
def test_prim_and_kruskal_agree(seed):
    from fuzzing.graphs import weighted_graph_with_ties
    from topics.graphs import kruskal, prim

    spec = weighted_graph_with_ties(Prng(seed))
    n = len(spec["nodes"])
    t = Tracer.none()
    kruskal_total = sum(weight for _, _, weight in kruskal.kruskal(t.graph("g", spec), t))

    # Prim covers one component at a time, so run it once from the first node of each.
    weight = {(u, v): w for u, v, w in arcs(spec)}
    covered = [False] * n
    prim_total = 0
    for start in range(n):
        if not covered[start]:
            covered[start] = True
            parent = prim.prim(t.graph("g", spec), t, start)
            for v in range(n):
                if parent[v] != -1:
                    covered[v] = True
                    prim_total += weight[(parent[v], v)]
    assert prim_total == kruskal_total


# -- strongly connected components -----------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_strongly_connected_components(seed):
    from fuzzing.graphs import directed_graph_often_cyclic
    from topics.graphs import strongly_connected_components as scc

    spec = directed_graph_often_cyclic(Prng(seed))["graph"]
    n = len(spec["nodes"])
    t = Tracer.none()
    component = scc.strongly_connected_components(t.graph("g", spec), t)
    reach = can_reach(spec)
    for u in range(n):
        for v in range(n):
            assert (component[u] == component[v]) == (u == v or (reach[u][v] and reach[v][u]))
    assert sorted(set(component)) == list(range(1, max(component) + 1))
    # Kosaraju's order: no edge leads from a component back to one that was found earlier.
    assert all(component[u] <= component[v] for u, v, _ in arcs(spec))
