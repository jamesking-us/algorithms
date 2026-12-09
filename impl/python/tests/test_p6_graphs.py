"""The sixth-phase graph topics, checked against brute force and independent references."""

import heapq
import itertools
import json
from collections import deque
from fractions import Fraction
from functools import lru_cache
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_graphs import (
    dense_graph,
    graph_and_matching,
    plain_graph,
    project,
    random_tree,
    small_weights,
    weighted_dag,
)
from topics.graphs import (
    bron_kerbosch,
    critical_path_method,
    dag_shortest_paths,
    dials_algorithm,
    edmonds_blossom,
    girvan_newman,
    k_core_decomposition,
    tree_diameter,
)

CATALOG = Path(__file__).resolve().parents[3] / "catalog"
INFINITY = float("inf")
seeds = st.integers(0, 2**32)


def preset(topic: str, name: str) -> dict:
    return json.loads((CATALOG / topic / "inputs" / f"{name}.json").read_text(encoding="utf-8"))


def weight(edge: list) -> int:
    return edge[2] if len(edge) > 2 else 1


def undirected(graph: dict) -> list[list[tuple[int, int]]]:
    """Neighbours and weights of every node of an undirected graph."""
    adj = [[] for _ in graph["nodes"]]
    for edge in graph["edges"]:
        adj[edge[0]].append((edge[1], weight(edge)))
        adj[edge[1]].append((edge[0], weight(edge)))
    return adj


# -- Shortest paths in a DAG ---------------------------------------------------------------------


def bellman_ford(graph: dict, source: int, longest: bool) -> list[float]:
    """V - 1 rounds over every edge: correct for any graph without a (positive, if longest) cycle."""
    n = len(graph["nodes"])
    dist = [-INFINITY if longest else INFINITY] * n
    dist[source] = 0
    for _ in range(n - 1):
        for u, v, w in graph["edges"]:
            if abs(dist[u]) != INFINITY:
                candidate = dist[u] + w
                if (candidate > dist[v]) if longest else (candidate < dist[v]):
                    dist[v] = candidate
    return dist


@given(seed=seeds)
def test_dag_shortest_paths_match_bellman_ford(seed):
    inp = weighted_dag(Prng(seed))
    result = dag_shortest_paths.dag_shortest_paths(
        Tracer.none().graph("g", inp["graph"]), Tracer.none(), inp["source"], inp["longest"])
    assert result == bellman_ford(inp["graph"], inp["source"], inp["longest"])


def test_dag_shortest_paths_presets():
    def solve(name):
        inp = preset("graphs/dag-shortest-paths", name)
        return dag_shortest_paths.dag_shortest_paths(
            Tracer.none().graph("g", inp["graph"]), Tracer.none(), inp["source"], inp["longest"])

    assert solve("negative-weights") == [INFINITY, 0, 2, 6, 5, 3]
    assert solve("network-8") == [0, 3, 2, 8, 10, 12, 13, 13]
    assert solve("longest") == [0, 4, 2, 10, 12, 16, 20, 21]


# -- Critical path method ------------------------------------------------------------------------


def cpm_by_paths(graph: dict, duration: list[int]) -> tuple[int, list[int]]:
    """Slack from longest chains: the project length minus the longest chain of tasks through each task."""
    n = len(duration)
    after = [[] for _ in range(n)]
    before = [[] for _ in range(n)]
    for u, v in graph["edges"]:
        after[u].append(v)
        before[v].append(u)

    @lru_cache(maxsize=None)
    def up_to(v: int) -> int:  # the longest chain ending with v, v included
        return duration[v] + max((up_to(u) for u in before[v]), default=0)

    @lru_cache(maxsize=None)
    def from_(v: int) -> int:  # the longest chain starting with v, v included
        return duration[v] + max((from_(w) for w in after[v]), default=0)

    length = max(up_to(v) for v in range(n))
    return length, [length - (up_to(v) + from_(v) - duration[v]) for v in range(n)]


def run_cpm(inp: dict) -> tuple[int, list[int]]:
    t = Tracer.none()
    g = t.graph("g", inp["graph"])
    schedule = t.table("schedule", ["d", "es", "ef", "ls", "lf", "s"], [g.label(v) for v in range(g.size())])
    return critical_path_method.critical_path(g, schedule, t, inp["durations"])


@given(seed=seeds)
def test_critical_path_matches_longest_chains(seed):
    inp = project(Prng(seed))
    assert run_cpm(inp) == cpm_by_paths(inp["graph"], inp["durations"])


def test_critical_path_presets():
    assert run_cpm(preset("graphs/critical-path-method", "house")) == (25, [0, 0, 6, 0, 0, 0, 4, 1, 0, 0, 0])
    assert run_cpm(preset("graphs/critical-path-method", "two-critical")) == (8, [0, 0, 0, 0, 4, 0])
    assert run_cpm(preset("graphs/critical-path-method", "parallel")) == (7, [1, 1, 4, 4, 4, 0, 2, 2])


# -- Tree diameter --------------------------------------------------------------------------------


def all_distances(graph: dict) -> list[list[int]]:
    adj = undirected(graph)
    n = len(adj)
    table = []
    for s in range(n):
        dist = [-1] * n
        dist[s] = 0
        queue = deque([s])
        while queue:
            u = queue.popleft()
            for v, w in adj[u]:
                if dist[v] < 0:
                    dist[v] = dist[u] + w
                    queue.append(v)
        table.append(dist)
    return table


def check_diameter(inp: dict) -> int:
    length, path = tree_diameter.tree_diameter(Tracer.none().graph("g", inp["graph"]), Tracer.none(), inp["start"])
    table = all_distances(inp["graph"])
    assert length == max(max(row) for row in table)
    weights = {}
    for edge in inp["graph"]["edges"]:
        weights[(edge[0], edge[1])] = weights[(edge[1], edge[0])] = weight(edge)
    assert sum(weights[(path[i], path[i + 1])] for i in range(len(path) - 1)) == length
    assert len(set(path)) == len(path)
    return length


@given(seed=seeds)
def test_tree_diameter_is_the_longest_distance(seed):
    check_diameter(random_tree(Prng(seed)))


def test_tree_diameter_presets():
    assert check_diameter(preset("graphs/tree-diameter", "branching-12")) == 8
    assert check_diameter(preset("graphs/tree-diameter", "weighted")) == 18
    assert check_diameter(preset("graphs/tree-diameter", "spider")) == 5


# -- Dial's algorithm ----------------------------------------------------------------------------


def heap_dijkstra(graph: dict, source: int) -> list[float]:
    n = len(graph["nodes"])
    adj = [[] for _ in range(n)]
    for u, v, w in graph["edges"]:
        adj[u].append((v, w))
        if not graph["directed"]:
            adj[v].append((u, w))
    dist = [INFINITY] * n
    dist[source] = 0
    heap = [(0, source)]
    while heap:
        d, u = heapq.heappop(heap)
        if d > dist[u]:
            continue
        for v, w in adj[u]:
            if d + w < dist[v]:
                dist[v] = d + w
                heapq.heappush(heap, (dist[v], v))
    return dist


@given(seed=seeds)
def test_dial_matches_dijkstra_with_a_heap(seed):
    inp = small_weights(Prng(seed))
    result = dials_algorithm.dial(Tracer.none().graph("g", inp["graph"]), Tracer.none(), inp["source"])
    assert result == heap_dijkstra(inp["graph"], inp["source"])


def test_dial_presets():
    for name in ("network-8", "unit-weights", "heavy-edges"):
        inp = preset("graphs/dials-algorithm", name)
        result = dials_algorithm.dial(Tracer.none().graph("g", inp["graph"]), Tracer.none(), inp["source"])
        assert result == heap_dijkstra(inp["graph"], inp["source"])


# -- k-core decomposition ------------------------------------------------------------------------


def core_by_definition(graph: dict) -> list[int]:
    """For each k, strip nodes of degree below k until none is left; a node's core number is the last k it survives."""
    adj = [set(v for v, _ in row) for row in undirected(graph)]
    n = len(adj)
    core = [0] * n
    k = 1
    while True:
        alive = set(range(n))
        changed = True
        while changed:
            changed = False
            for v in sorted(alive):
                if len(adj[v] & alive) < k:
                    alive.discard(v)
                    changed = True
        if not alive:
            return core
        for v in alive:
            core[v] = k
        k += 1


def run_cores(inp: dict) -> list[int]:
    t = Tracer.none()
    g = t.graph("g", inp["graph"])
    return k_core_decomposition.core_numbers(g, t.table("cores", ["core"], [g.label(v) for v in range(g.size())]), t)


@given(seed=seeds)
def test_core_numbers_match_the_definition(seed):
    inp = plain_graph(Prng(seed))
    assert run_cores(inp) == core_by_definition(inp["graph"])


def test_core_number_presets():
    assert run_cores(preset("graphs/k-core-decomposition", "nested-cores")) == [3, 3, 3, 3, 2, 2, 2, 1, 1, 1, 0]
    assert run_cores(preset("graphs/k-core-decomposition", "cascade")) == [3, 3, 3, 3, 2, 1, 1, 1]
    assert run_cores(preset("graphs/k-core-decomposition", "hub")) == [1, 1, 1, 1, 1, 1, 1, 2, 2, 2]


# -- Bron-Kerbosch ---------------------------------------------------------------------------------


def maximal_cliques_by_subsets(graph: dict) -> set[tuple[int, ...]]:
    n = len(graph["nodes"])
    adj = [set(v for v, _ in row) for row in undirected(graph)]
    cliques = [set(c) for size in range(1, n + 1) for c in itertools.combinations(range(n), size)
               if all(b in adj[a] for a, b in itertools.combinations(c, 2))]
    return {tuple(sorted(c)) for c in cliques if not any(c < other for other in cliques)}


@given(seed=seeds)
def test_bron_kerbosch_finds_every_maximal_clique_once(seed):
    inp = dense_graph(Prng(seed))
    found = bron_kerbosch.maximal_cliques(Tracer.none().graph("g", inp["graph"]), Tracer.none())
    assert len(found) == len(set(map(tuple, found)))
    assert set(map(tuple, found)) == maximal_cliques_by_subsets(inp["graph"])


def test_bron_kerbosch_presets():
    def solve(name):
        inp = preset("graphs/bron-kerbosch", name)
        return bron_kerbosch.maximal_cliques(Tracer.none().graph("g", inp["graph"]), Tracer.none())

    assert solve("six-nodes") == [[0, 1, 4], [1, 2], [2, 3], [3, 4], [3, 5]]
    assert solve("overlapping") == [[0, 1, 2, 3], [2, 3, 4, 5], [4, 5, 6]]
    assert solve("pivot-prunes") == [[0, 1, 2, 3, 4], [0, 5]]


# -- Edmonds blossom ---------------------------------------------------------------------------


def largest_matching_size(graph: dict) -> int:
    """Match the lowest free node with each neighbour in turn, or leave it out: every matching is tried."""
    adj = [set(v for v, _ in row) for row in undirected(graph)]

    @lru_cache(maxsize=None)
    def best(free: int) -> int:
        if free == 0:
            return 0
        v = (free & -free).bit_length() - 1
        rest = free & ~(1 << v)
        result = best(rest)
        for w in adj[v]:
            if rest >> w & 1:
                result = max(result, 1 + best(rest & ~(1 << w)))
        return result

    return best((1 << len(adj)) - 1)


def check_matching(inp: dict) -> int:
    mate = edmonds_blossom.maximum_matching(Tracer.none().graph("g", inp["graph"]), Tracer.none(), inp["matching"])
    adj = [set(v for v, _ in row) for row in undirected(inp["graph"])]
    for v, w in enumerate(mate):
        if w != -1:
            assert mate[w] == v and w in adj[v]
    size = sum(1 for w in mate if w != -1) // 2
    assert size == largest_matching_size(inp["graph"])
    return size


@given(seed=seeds)
def test_blossom_matching_is_largest(seed):
    check_matching(graph_and_matching(Prng(seed)))


def test_blossom_presets():
    assert check_matching(preset("graphs/edmonds-blossom", "flower")) == 4
    assert check_matching(preset("graphs/edmonds-blossom", "nested")) == 4
    assert check_matching(preset("graphs/edmonds-blossom", "no-perfect")) == 2


# -- Girvan-Newman --------------------------------------------------------------------------------


def exact_edge_betweenness(n: int, ends: list[tuple[int, int]], present: list[bool]) -> list[Fraction]:
    """For each pair s < t, the share of shortest s-t paths using each edge, from two breadth-first searches."""
    adj = [[] for _ in range(n)]
    for k, (u, v) in enumerate(ends):
        if present[k]:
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
    score = [Fraction(0)] * len(ends)
    for s, t in itertools.combinations(range(n), 2):
        ds, cs = tables[s]
        dt, ct = tables[t]
        if ds[t] < 0:
            continue
        for k, (u, v) in enumerate(ends):
            if not present[k]:
                continue
            for a, b in ((u, v), (v, u)):
                if ds[a] >= 0 and dt[b] >= 0 and ds[a] + 1 + dt[b] == ds[t]:
                    score[k] += Fraction(cs[a] * ct[b], cs[t])
    return score


def reference_girvan_newman(graph: dict) -> tuple[list[frozenset], Fraction]:
    """The same procedure in exact arithmetic, with communities as sets of nodes."""
    n = len(graph["nodes"])
    ends = [(e[0], e[1]) for e in graph["edges"]]
    m = len(ends)
    degree = [0] * n
    for u, v in ends:
        degree[u] += 1
        degree[v] += 1

    def parts(present):
        adj = [[] for _ in range(n)]
        for k, (u, v) in enumerate(ends):
            if present[k]:
                adj[u].append(v)
                adj[v].append(u)
        seen, result = set(), []
        for s in range(n):
            if s not in seen:
                stack, part = [s], {s}
                while stack:
                    for w in adj[stack.pop()]:
                        if w not in part:
                            part.add(w)
                            stack.append(w)
                seen |= part
                result.append(frozenset(part))
        return result

    def q(split):
        if m == 0:
            return Fraction(0)
        total = Fraction(0)
        for part in split:
            inside = sum(1 for u, v in ends if u in part and v in part)
            d = sum(degree[v] for v in part)
            total += Fraction(inside, m) - Fraction(d, 2 * m) ** 2
        return total

    present = [True] * m
    best_split = parts(present)
    best = q(best_split)
    for _ in range(m):
        score = exact_edge_betweenness(n, ends, present)
        cut = max((k for k in range(m) if present[k]), key=lambda k: (score[k], -k))
        present[cut] = False
        split = parts(present)
        if q(split) > best:
            best, best_split = q(split), split
    return best_split, best


def run_girvan_newman(inp: dict) -> tuple[list[int], float]:
    t = Tracer.none()
    g = t.graph("g", inp["graph"])
    return girvan_newman.girvan_newman(g, t.plot("modularity", ["modularity"]), t)


@given(seed=seeds)
def test_girvan_newman_matches_exact_arithmetic(seed):
    inp = plain_graph(Prng(seed))
    group, best = run_girvan_newman(inp)
    split, exact = reference_girvan_newman(inp["graph"])
    assert abs(best - float(exact)) < 1e-9
    assert {frozenset(v for v in range(len(group)) if group[v] == c) for c in set(group)} == set(split)


@given(seed=seeds)
def test_edge_betweenness_matches_counting_every_pair(seed):
    graph = plain_graph(Prng(seed))["graph"]
    ends = [(e[0], e[1]) for e in graph["edges"]]
    prng = Prng(seed + 1)
    present = [prng.next_int(4) != 0 for _ in ends]
    score = girvan_newman.edge_betweenness(len(graph["nodes"]), ends, present)
    exact = exact_edge_betweenness(len(graph["nodes"]), ends, present)
    assert all(abs(a - float(b)) < 1e-9 for a, b in zip(score, exact))


def test_girvan_newman_presets():
    group, best = run_girvan_newman(preset("graphs/girvan-newman", "two-clusters"))
    assert group == [0, 0, 0, 0, 1, 1, 1, 1] and abs(best - 9 / 22) < 1e-12
    group, best = run_girvan_newman(preset("graphs/girvan-newman", "three-groups"))
    assert group == [0, 0, 0, 1, 1, 1, 2, 2, 2] and abs(best - 5 / 12) < 1e-12
    group, best = run_girvan_newman(preset("graphs/girvan-newman", "chain"))
    assert group == [0, 0, 0, 1, 1, 1] and abs(best - 0.3) < 1e-12
