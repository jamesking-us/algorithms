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
