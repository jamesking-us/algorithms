"""A sixth batch of graph topics, checked against brute force and independent references."""

import itertools
import json
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs_sixth import (
    cost_table,
    flow_network,
    priced_network,
    rooted_digraph,
    small_graph,
    weighted_undirected,
)
from topics.graphs import (
    chu_liu_edmonds,
    edmonds_karp_max_flow,
    hamiltonian_path,
    hungarian_algorithm,
    min_cost_max_flow,
    push_relabel_max_flow,
    stoer_wagner_min_cut,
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
        self.history: list[tuple[str, object]] = []

    def set(self, name: str, value: object) -> None:
        self.vars[name] = value
        self.history.append((name, value))

    def note(self, text: str) -> None:
        self.notes.append(text)


# -- Hungarian ---------------------------------------------------------------------------


def hungarian(values: list[list[int]]) -> tuple[list[int], int, Watching]:
    t = Watching()
    spec = {"values": values}
    col_of, total = hungarian_algorithm.assign(t.grid("costs", spec), t.grid("reduced", spec), t)
    return col_of, total, t


@given(seed=st.integers(0, 2**32))
def test_hungarian_finds_a_cheapest_assignment(seed):
    values = cost_table(Prng(seed))["costs"]["values"]
    n = len(values)
    col_of, total, t = hungarian(values)
    assert sorted(col_of) == list(range(n))  # every job goes to exactly one worker
    assert total == sum(values[r][col_of[r]] for r in range(n)) == t.vars["total cost"]
    assert total == min(sum(values[r][p[r]] for r in range(n)) for p in itertools.permutations(range(n)))


def test_hungarian_presets():
    expected = {"four-workers": (140, 1), "reductions-suffice": (13, 0), "two-adjustments": (67, 2)}
    for name, (cost, rounds) in expected.items():
        values = preset("graphs/hungarian-algorithm", name)["costs"]["values"]
        _, total, t = hungarian(values)
        assert total == cost
        assert sum(1 for key, _ in t.history if key == "smallest uncovered") == rounds


# -- Flow helpers ------------------------------------------------------------------------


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


def check_flow(edges: list[tuple[int, int, int]], flow: list[int], source: int, sink: int, n: int, total: int) -> None:
    """Every edge within its capacity, and everything conserved except at the source and the sink."""
    balance = [0] * n  # what flows in minus what flows out
    for (u, v, capacity), f in zip(edges, flow):
        assert 0 <= f <= capacity
        balance[u] -= f
        balance[v] += f
    assert balance[sink] == total and balance[source] == -total
    assert all(b == 0 for u, b in enumerate(balance) if u not in (source, sink))


# -- Push-relabel ------------------------------------------------------------------------


@given(seed=st.integers(0, 2**32))
def test_push_relabel_is_a_legal_flow_equal_to_ford_fulkerson_and_to_its_cut(seed):
    input = flow_network(Prng(seed))
    spec, source, sink = input["graph"], input["source"], input["sink"]
    t = Watching()
    total, flow, source_side = push_relabel_max_flow.max_flow(t.graph("g", spec), t, source, sink)
    check_flow([tuple(e) for e in spec["edges"]], flow, source, sink, len(spec["nodes"]), total)
    assert total == ford_fulkerson(spec, source, sink)
    assert source_side[source] and not source_side[sink]
    assert sum(c for u, v, c in spec["edges"] if source_side[u] and not source_side[v]) == total
    assert t.vars["total flow"] == t.vars["cut capacity"] == total


def test_push_relabel_presets_agree_with_edmonds_karp():
    expected = {"textbook": (23, True), "bottleneck": (3, True), "nothing-returns": (7, False)}
    for name, (value, returns) in expected.items():
        input = preset("graphs/push-relabel-max-flow", name)
        t = Watching()
        total, _, _ = push_relabel_max_flow.max_flow(t.graph("g", input["graph"]), t, input["source"], input["sink"])
        assert total == value
        assert any("goes back" in note for note in t.notes) == returns
        quiet = Tracer.none()
        other, _, _ = edmonds_karp_max_flow.max_flow(quiet.graph("g", input["graph"]), quiet, input["source"], input["sink"])
        assert other == total


# -- Min-cost max flow -------------------------------------------------------------------


def cycle_cancelling(spec: dict, capacity: list[int], source: int, sink: int) -> tuple[int, int]:
    """Any maximum flow, then cancel negative-cost cycles in the residual network until none is left."""
    n = len(spec["nodes"])
    edges = spec["edges"]
    flow = [0] * len(edges)

    def arcs():
        """Residual arcs as (from, to, cost, edge, direction)."""
        for k, (u, v, cost) in enumerate(edges):
            if flow[k] < capacity[k]:
                yield u, v, cost, k, 1
            if flow[k] > 0:
                yield v, u, -cost, k, -1

    def augmenting_path() -> list[tuple[int, int]] | None:
        back = {source: None}
        queue = [source]
        for u in queue:
            for a, b, _, k, d in arcs():
                if a == u and b not in back:
                    back[b] = (a, k, d)
                    queue.append(b)
        if sink not in back:
            return None
        path, v = [], sink
        while back[v] is not None:
            a, k, d = back[v]
            path.append((k, d))
            v = a
        return path

    def room(k: int, d: int) -> int:
        return capacity[k] - flow[k] if d == 1 else flow[k]

    total = 0
    while (path := augmenting_path()) is not None:
        amount = min(room(k, d) for k, d in path)
        for k, d in path:
            flow[k] += d * amount
        total += amount

    while True:
        # Bellman-Ford from a virtual node joined to every node at cost 0 finds any negative cycle.
        dist = [0] * n
        pred: list[tuple[int, int, int] | None] = [None] * n
        last = -1
        for _ in range(n):
            last = -1
            for a, b, cost, k, d in arcs():
                if dist[a] + cost < dist[b]:
                    dist[b] = dist[a] + cost
                    pred[b] = (a, k, d)
                    last = b
        if last == -1:
            break
        for _ in range(n):
            last = pred[last][0]
        cycle, v = [], last
        while True:
            a, k, d = pred[v]
            cycle.append((k, d))
            v = a
            if v == last:
                break
        amount = min(room(k, d) for k, d in cycle)
        for k, d in cycle:
            flow[k] += d * amount
    return total, sum(f * cost for f, (_, _, cost) in zip(flow, edges))


@given(seed=st.integers(0, 2**32))
def test_min_cost_flow_is_a_maximum_flow_as_cheap_as_cycle_cancelling_finds(seed):
    input = priced_network(Prng(seed))
    spec, capacity, source, sink = input["graph"], input["capacity"], input["source"], input["sink"]
    t = Watching()
    total, cost, flow = min_cost_max_flow.min_cost_max_flow(t.graph("g", spec), t, capacity, source, sink)
    edges = [(u, v, c) for (u, v, _), c in zip(spec["edges"], capacity)]
    check_flow(edges, flow, source, sink, len(spec["nodes"]), total)
    assert cost == sum(f * w for f, (_, _, w) in zip(flow, spec["edges"]))
    assert (total, cost) == cycle_cancelling(spec, capacity, source, sink)
    assert t.vars["total flow"] == total and t.vars["total cost"] == cost
    # Successive shortest paths never get cheaper.
    prices = [value for key, value in t.history if key == "path cost"]
    assert prices == sorted(prices)


def test_min_cost_flow_presets():
    expected = {"textbook": (23, 188, True), "undo": (4, 22, True), "detour": (6, 39, False)}
    for name, (value, price, backwards) in expected.items():
        input = preset("graphs/min-cost-max-flow", name)
        t = Watching()
        total, cost, _ = min_cost_max_flow.min_cost_max_flow(
            t.graph("g", input["graph"]), t, input["capacity"], input["source"], input["sink"]
        )
        assert (total, cost) == (value, price)
        assert any("backwards" in note for note in t.notes) == backwards


def test_min_cost_textbook_is_the_edmonds_karp_network():
    priced = preset("graphs/min-cost-max-flow", "textbook")
    plain = preset("graphs/edmonds-karp-max-flow", "textbook")
    assert [[u, v, c] for (u, v, _), c in zip(priced["graph"]["edges"], priced["capacity"])] == plain["graph"]["edges"]


# -- Stoer-Wagner ------------------------------------------------------------------------


def lightest_cut(spec: dict) -> int:
    """Try every way to split the nodes in two."""
    n = len(spec["nodes"])
    best = None
    for mask in range(1, 2 ** (n - 1)):  # node n-1 always on the second side
        weight = sum(w for u, v, w in spec["edges"] if ((mask >> u) & 1) != ((mask >> v) & 1))
        best = weight if best is None else min(best, weight)
    return best


@given(seed=st.integers(0, 2**32))
def test_stoer_wagner_matches_every_split(seed):
    spec = weighted_undirected(Prng(seed))["graph"]
    t = Watching()
    weight, side = stoer_wagner_min_cut.min_cut(t.graph("g", spec), t)
    assert weight == lightest_cut(spec) == t.vars["best cut"]
    assert any(side) and not all(side)
    assert sum(w for u, v, w in spec["edges"] if side[u] != side[v]) == weight
    assert t.vars["phase"] == len(spec["nodes"]) - 1


def test_stoer_wagner_presets():
    expected = {"paper": (4, [2, 3, 6, 7]), "two-clusters": (3, [3, 4, 5]), "one-node": (8, [4])}
    for name, (weight, members) in expected.items():
        spec = preset("graphs/stoer-wagner-min-cut", name)["graph"]
        t = Watching()
        found, side = stoer_wagner_min_cut.min_cut(t.graph("g", spec), t)
        assert found == weight
        assert [u for u in range(len(side)) if side[u]] == members


def test_stoer_wagner_restores_the_original_weights():
    spec = preset("graphs/stoer-wagner-min-cut", "paper")["graph"]
    t = Watching()
    g = t.graph("g", spec)
    stoer_wagner_min_cut.min_cut(g, t)
    assert [list(e) for e in g.edges()] == spec["edges"]


# -- Chu-Liu/Edmonds ---------------------------------------------------------------------


def cheapest_by_brute_force(spec: dict, root: int) -> int | None:
    """Try every choice of one incoming edge for each node but the root; keep those that reach the root."""
    n = len(spec["nodes"])
    others = [v for v in range(n) if v != root]
    incoming = [[k for k, e in enumerate(spec["edges"]) if e[1] == v and e[0] != v] for v in others]
    best = None
    for choice in itertools.product(*incoming):
        parent = {v: spec["edges"][k][0] for v, k in zip(others, choice)}
        ok = True
        for v in others:
            steps, u = 0, v
            while u != root and steps <= n:
                u = parent[u]
                steps += 1
            ok = ok and u == root
        if ok:
            weight = sum(spec["edges"][k][2] for k in choice)
            best = weight if best is None else min(best, weight)
    return best


@settings(deadline=None)
@given(seed=st.integers(0, 2**32))
def test_chu_liu_edmonds_matches_brute_force(seed):
    input = rooted_digraph(Prng(seed))
    spec, root = input["graph"], input["root"]
    n = len(spec["nodes"])
    t = Watching()
    g = t.graph("g", spec)
    chosen, _ = chu_liu_edmonds.min_arborescence(g, t, root)
    best = cheapest_by_brute_force(spec, root)
    if best is None:
        assert chosen is None
        return
    assert chosen is not None
    heads = sorted(spec["edges"][k][1] for k in chosen)
    assert heads == [v for v in range(n) if v != root]  # one edge into every node but the root
    parent = {spec["edges"][k][1]: spec["edges"][k][0] for k in chosen}
    for v in heads:
        steps, u = 0, v
        while u != root and steps <= n:
            u = parent[u]
            steps += 1
        assert u == root
    assert sum(spec["edges"][k][2] for k in chosen) == best == t.vars["total weight"]
    assert [list(e) for e in g.edges()] == spec["edges"]  # the weights are put back


def test_chu_liu_edmonds_presets():
    expected = {"one-cycle": (14, 1), "nested": (24, 2), "two-cycles": (16, 3), "unreachable": (None, 2)}
    for name, (weight, contractions) in expected.items():
        input = preset("graphs/chu-liu-edmonds", name)
        t = Watching()
        chosen, took = chu_liu_edmonds.min_arborescence(t.graph("g", input["graph"]), t, input["root"])
        assert took == contractions
        assert (None if chosen is None else t.vars["total weight"]) == weight


# -- Hamiltonian path --------------------------------------------------------------------


def hamiltonian_by_brute_force(spec: dict, cycle: bool) -> bool:
    n = len(spec["nodes"])
    directed = spec["directed"]
    edges = {(u, v) for u, v in spec["edges"]} | (set() if directed else {(v, u) for u, v in spec["edges"]})
    for order in itertools.permutations(range(n)):
        steps = list(zip(order, order[1:])) + ([(order[-1], order[0])] if cycle else [])
        if all(step in edges for step in steps):
            return True
    return False


@given(seed=st.integers(0, 2**32))
def test_hamiltonian_search_agrees_with_trying_every_order(seed):
    input = small_graph(Prng(seed))
    spec, cycle = input["graph"], input["cycle"]
    n = len(spec["nodes"])
    path = hamiltonian_path.hamiltonian_path(Tracer.none().graph("g", spec), Tracer.none(), cycle)
    assert (path != []) == hamiltonian_by_brute_force(spec, cycle)
    if path:
        directed = spec["directed"]
        edges = {(u, v) for u, v in spec["edges"]} | (set() if directed else {(v, u) for u, v in spec["edges"]})
        assert sorted(path) == list(range(n))
        assert all(step in edges for step in zip(path, path[1:]))
        assert not cycle or (path[-1], path[0]) in edges
        assert not cycle or path[0] == 0


def test_hamiltonian_presets():
    expected = {"path": [0, 1, 6, 2, 3, 4, 5], "cycle": [0, 5, 4, 3, 2, 1, 6], "path-but-no-cycle": [], "no-path": []}
    for name, answer in expected.items():
        input = preset("graphs/hamiltonian-path", name)
        quiet = Tracer.none()
        assert hamiltonian_path.hamiltonian_path(quiet.graph("g", input["graph"]), quiet, input["cycle"]) == answer
