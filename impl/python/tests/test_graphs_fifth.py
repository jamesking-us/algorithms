"""A fifth batch of graph topics, checked against brute force and independent references."""

import io
import itertools
import json
from pathlib import Path

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs_fifth import (
    clauses_of_two_literals,
    directed_graph_with_negative_weights,
    preferences_on_both_sides,
    small_graph_and_two_ends,
    weighted_graph_maybe_in_pieces,
    weighted_graph_with_estimate,
)
from topics.graphs import boruvka, ida_star, iterative_deepening_dfs, spfa, stable_matching, two_sat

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


def recorded(run, input: dict) -> list[dict]:
    """The events a topic's run() emits for an input."""
    out = io.StringIO()
    run(input, Tracer(out))
    return [json.loads(line) for line in out.getvalue().splitlines()]


def arcs(spec: dict) -> list[tuple[int, int, int]]:
    """Every edge as (from, to, weight), both ways if the graph is undirected."""
    result = [(e[0], e[1], e[2] if len(e) > 2 else 1) for e in spec["edges"]]
    if not spec["directed"]:
        result += [(v, u, w) for u, v, w in result]
    return result


def is_route(spec: dict, path: list[int], source: int, target: int) -> bool:
    pairs = {(u, v) for u, v, _ in arcs(spec)}
    return (
        path[0] == source and path[-1] == target and all((a, b) in pairs for a, b in itertools.pairwise(path))
    )


# -- Iterative deepening DFS -------------------------------------------------------------


def edge_counts(spec: dict, source: int) -> list[int]:
    """Fewest edges from source to each node by repeated relaxation, -1 if unreachable."""
    n = len(spec["nodes"])
    dist = [-1] * n
    dist[source] = 0
    for _ in range(n):
        for u, v, _ in arcs(spec):
            if dist[u] != -1 and (dist[v] == -1 or dist[u] + 1 < dist[v]):
                dist[v] = dist[u] + 1
    return dist


@settings(max_examples=150, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_iterative_deepening_finds_a_fewest_edges_route(seed):
    input = small_graph_and_two_ends(Prng(seed))
    spec, source, target = input["graph"], input["source"], input["target"]
    t = Watching()
    path, visited = iterative_deepening_dfs.iterative_deepening(t.graph("g", spec), t, source, target)
    distance = edge_counts(spec, source)[target]
    if distance == -1:
        assert path == []
        assert t.notes
    else:
        assert len(path) == distance + 1 and is_route(spec, path, source, target)
        assert t.vars["limit"] == distance  # one round for each limit from 0 to the distance
    assert t.vars["visited in all"] == visited


def test_iterative_deepening_presets():
    expected = {
        "binary-tree": (3, 26),
        "shallow-target": (2, 11),
        "network-10": (4, 36),
        "no-route": (None, 27),
    }
    for name, (distance, visits) in expected.items():
        input = preset("graphs/iterative-deepening-dfs", name)
        t = Tracer.none()
        path, visited = iterative_deepening_dfs.iterative_deepening(
            t.graph("g", input["graph"]), t, input["source"], input["target"]
        )
        assert (len(path) - 1 if path else None, visited) == (distance, visits)
    # On the tree each round visits every node down to the limit: 1, 3, 7 and then all 15.
    tree = preset("graphs/iterative-deepening-dfs", "binary-tree")
    rounds = [
        e["value"]
        for e in recorded(iterative_deepening_dfs.run, tree)
        if e.get("name") == "visited this round"
    ]
    assert rounds == [1, 3, 7, 15]


# -- IDA* ------------------------------------------------------------------------------


def cheapest(spec: dict, source: int) -> list[float]:
    n = len(spec["nodes"])
    cost = [float("inf")] * n
    cost[source] = 0
    for _ in range(n):
        for u, v, w in arcs(spec):
            cost[v] = min(cost[v], cost[u] + w)
    return cost


def run_ida(input: dict, t: Tracer):
    g = t.graph("g", input["graph"])
    estimate = t.grid("estimate", input["estimate"])
    return ida_star.ida_star(g, t, estimate, input["source"], input["goal"])


def never_too_high(input: dict) -> bool:
    spec, goal = input["graph"], input["goal"]
    reversed_spec = {
        "directed": spec["directed"],
        "nodes": spec["nodes"],
        "edges": [[v, u, w] for u, v, w in spec["edges"]],
    }
    to_goal = cheapest(reversed_spec, goal)
    return all(h <= c for h, c in zip(input["estimate"]["values"][0], to_goal))


@settings(max_examples=150, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_ida_star_finds_a_cheapest_route_when_the_estimate_is_never_too_high(seed):
    input = weighted_graph_with_estimate(Prng(seed))
    spec, source, goal = input["graph"], input["source"], input["goal"]
    t = Watching()
    path, rounds, _ = run_ida(input, t)
    best = cheapest(spec, source)[goal]
    if best == float("inf"):
        assert path == [] and t.notes
        return
    assert is_route(spec, path, source, goal)  # a route is found even when the estimate is too high
    cost = sum(
        w for a, b in itertools.pairwise(path) for u, v, w in [next(x for x in arcs(spec) if x[:2] == (a, b))]
    )
    assert t.vars["route cost"] == cost >= best
    if never_too_high(input):
        assert cost == best
    assert t.vars["round"] == rounds


def test_ida_star_presets():
    expected = {
        "rough-estimate": (7, 4),
        "exact-estimate": (7, 1),
        "no-estimate": (7, 5),
        "estimate-too-high": (12, 2),
    }
    for name, (cost, rounds) in expected.items():
        input = preset("graphs/ida-star", name)
        t = Watching()
        _, took, _ = run_ida(input, t)
        assert (t.vars["route cost"], took) == (cost, rounds)
        assert never_too_high(input) == (name != "estimate-too-high")


# -- Borůvka ---------------------------------------------------------------------------


def kruskal_weight(spec: dict) -> tuple[int, int]:
    """Total weight and edge count of a minimum spanning forest, by sorting and a plain set-merging union."""
    group = list(range(len(spec["nodes"])))
    total = count = 0
    for u, v, w in sorted(spec["edges"], key=lambda e: e[2]):
        if group[u] != group[v]:
            old, new = group[v], group[u]
            group = [new if g == old else g for g in group]
            total += w
            count += 1
    return total, count


@settings(max_examples=200, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_boruvka_builds_a_minimum_spanning_forest(seed):
    spec = weighted_graph_maybe_in_pieces(Prng(seed))["graph"]
    t = Tracer.none()
    chosen, rounds = boruvka.boruvka(t.graph("g", spec), t)
    assert (sum(w for _, _, w in chosen), len(chosen)) == kruskal_weight(spec)
    # Every round at least halves the number of components that still have an edge out.
    n = len(spec["nodes"])
    assert rounds <= max(1, n).bit_length()


def test_boruvka_presets_match_kruskal():
    expected = {"network-10": (26, 3), "equal-weights": (10, 2), "two-islands": (15, 3), "ring-8": (29, 3)}
    for name, (weight, rounds) in expected.items():
        spec = preset("graphs/boruvka", name)["graph"]
        assert name == "ring-8" or spec == preset("graphs/kruskal", name)["graph"]
        t = Tracer.none()
        chosen, took = boruvka.boruvka(t.graph("g", spec), t)
        assert (sum(w for _, _, w in chosen), took) == (weight, rounds)


# -- SPFA ------------------------------------------------------------------------------


def bellman_ford(spec: dict, source: int) -> list[float] | None:
    """Plain Bellman-Ford: n - 1 passes, then one more to look for a reachable negative cycle."""
    n = len(spec["nodes"])
    cost = [float("inf")] * n
    cost[source] = 0
    for _ in range(n - 1):
        for u, v, w in spec["edges"]:
            cost[v] = min(cost[v], cost[u] + w)
    if any(cost[u] + w < cost[v] for u, v, w in spec["edges"]):
        return None
    return cost


@settings(max_examples=300, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_spfa_agrees_with_bellman_ford_and_marks_a_negative_cycle(seed):
    input = directed_graph_with_negative_weights(Prng(seed))
    spec, source = input["graph"], input["source"]
    t = Tracer.none()
    result = spfa.spfa(t.graph("g", spec), t, source)
    assert result == bellman_ford(spec, source)
    if result is None:
        weight = {(u, v): w for u, v, w in spec["edges"]}
        cycle = [
            (e["u"], e["v"])
            for e in recorded(spfa.run, input)
            if e["op"] == "graph.edge" and e["state"] == "path"
        ]
        # The marked edges go round one loop, and it costs less than nothing.
        assert sorted(u for u, _ in cycle) == sorted(v for _, v in cycle)
        assert len({u for u, _ in cycle}) == len(cycle)
        assert sum(weight[edge] for edge in cycle) < 0


def test_spfa_presets_examine_fewer_edges_than_bellman_ford():
    for name in ("negative-edge", "negative-cycle", "worst-order"):
        input = preset("graphs/spfa", name)
        assert input == preset("graphs/bellman-ford", name)
        events = recorded(spfa.run, input)
        golden = (CATALOG / "graphs/bellman-ford/golden" / f"{name}.jsonl").read_text(encoding="utf-8")
        assert sum(e["op"] == "graph.inspect" for e in events) < golden.count('"graph.inspect"')
    input = preset("graphs/spfa", "repeated-improvements")
    t = Watching()
    spfa.spfa(t.graph("g", input["graph"]), t, 0)
    assert t.vars["relaxations"] == 18  # three times the six that a good order would need


# -- 2-SAT -----------------------------------------------------------------------------


def satisfied(clauses: list[list[int]], values: list[bool]) -> bool:
    def holds(literal: int) -> bool:
        return values[abs(literal) - 1] == (literal > 0)

    return all(holds(a) or holds(b) for a, b in clauses)


def solve(input: dict, t: Tracer):
    g = t.graph(
        "g", {"directed": True, "nodes": input["literals"], "edges": two_sat.implications(input["clauses"])}
    )
    return two_sat.satisfy(g, t)


@settings(max_examples=300, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_two_sat_agrees_with_trying_every_assignment(seed):
    input = clauses_of_two_literals(Prng(seed))
    k, clauses = len(input["literals"]) // 2, input["clauses"]
    possible = any(satisfied(clauses, list(values)) for values in itertools.product([False, True], repeat=k))
    t = Watching()
    values = solve(input, t)
    assert (values is not None) == possible
    if values is not None:
        assert satisfied(clauses, values)
    else:
        assert t.notes


def test_two_sat_presets():
    expected = {
        "satisfiable": [True, False, True, False],
        "contradiction": None,
        "forced-values": [False, True, True, True],
    }
    for name, values in expected.items():
        assert solve(preset("graphs/two-sat", name), Tracer.none()) == values


# -- Stable matching -------------------------------------------------------------------


def run_matching(input: dict, t: Tracer):
    g = t.graph("g", input["graph"])
    proposer_ranks = t.grid("proposer ranks", input["proposer_ranks"])
    receiver_ranks = t.grid("receiver ranks", input["receiver_ranks"])
    return stable_matching.stable_matching(g, t, proposer_ranks, receiver_ranks)


def stable_matchings(
    proposer_ranks: list[list[int]], receiver_ranks: list[list[int]]
) -> list[tuple[int, ...]]:
    """Every perfect matching (proposer p gets receiver m[p]) that no proposer and receiver would both leave."""
    n = len(proposer_ranks)
    found = []
    for m in itertools.permutations(range(n)):
        holder = {r: p for p, r in enumerate(m)}
        blocked = any(
            proposer_ranks[p][r] < proposer_ranks[p][m[p]]
            and receiver_ranks[r][p] < receiver_ranks[r][holder[r]]
            for p in range(n)
            for r in range(n)
        )
        if not blocked:
            found.append(m)
    return found


@settings(max_examples=200, deadline=None)
@given(seed=st.integers(0, 2**32))
def test_gale_shapley_gives_every_proposer_their_best_stable_partner(seed):
    input = preferences_on_both_sides(Prng(seed))
    pr, rr = input["proposer_ranks"]["values"], input["receiver_ranks"]["values"]
    t = Tracer.none()
    matched, proposals = run_matching(input, t)
    everything = stable_matchings(pr, rr)
    assert tuple(matched) in everything
    for p, r in enumerate(matched):
        assert pr[p][r] == min(pr[p][m[p]] for m in everything)
    n = len(pr)
    assert proposals <= n * n - n + 1


def test_stable_matching_presets_favour_whoever_proposes():
    forward, _ = run_matching(preset("graphs/stable-matching", "proposers-ask"), Tracer.none())
    backward, _ = run_matching(preset("graphs/stable-matching", "receivers-ask"), Tracer.none())
    assert forward == [1, 3, 0, 2]  # A-X, B-Z, C-W, D-Y
    assert backward == [2, 3, 0, 1]  # W-C, X-D, Y-A, Z-B: A and D do worse, X and Y better
    first, proposals = run_matching(preset("graphs/stable-matching", "first-choices"), Tracer.none())
    assert (first, proposals) == ([0, 1, 2, 3], 4)
