from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


@generator("graphs/dinic-max-flow")
def layered_network(prng: Prng) -> dict:
    """A directed graph with two different nodes to be the source and the sink; capacities 1 to 9, or all 1."""
    graph = random_graph(prng, max_nodes=8, directed=True, weighted=True, max_weight=1 if prng.next_int(4) == 0 else 9)
    if len(graph["nodes"]) == 1:
        graph["nodes"].append({"label": "1"})
    n = len(graph["nodes"])
    source = prng.next_int(n)
    sink = (source + 1 + prng.next_int(n - 1)) % n
    return {"source": source, "sink": sink, "graph": graph}


@generator("graphs/hopcroft-karp-matching")
def two_sided_graph(prng: Prng) -> dict:
    """A bipartite graph with 1 to 6 nodes on each side; each possible edge is present with the same chance, 15% to 60%."""
    left, right = 1 + prng.next_int(6), 1 + prng.next_int(6)
    percent = 15 + 15 * prng.next_int(4)
    edges = [[u, left + v] for u in range(left) for v in range(right) if prng.next_int(100) < percent]
    prng.shuffle(edges)
    nodes = [{"label": "abcdef"[u]} for u in range(left)] + [{"label": str(v + 1)} for v in range(right)]
    return {"left": left, "graph": {"directed": False, "nodes": nodes, "edges": edges}}
