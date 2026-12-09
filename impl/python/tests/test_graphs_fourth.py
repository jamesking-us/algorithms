"""A fourth batch of graph topics and Strassen's multiplication, checked against independent references."""

import json
from pathlib import Path

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.graphs_fourth import layered_network, two_sided_graph
from topics.graphs import dinic_max_flow, edmonds_karp_max_flow, hopcroft_karp_matching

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
