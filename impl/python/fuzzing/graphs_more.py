from algoviz import Prng
from algoviz.generate import random_graph

from . import generator
from .graphs import map_start_and_goal

generator("graphs/greedy-best-first-search")(map_start_and_goal)


@generator("graphs/floyd-warshall")
def weighted_graph(prng: Prng) -> dict:
    """A small weighted graph. Some directed ones get negative edges, but never a negative cycle."""
    directed = prng.next_int(3) != 0
    graph = random_graph(prng, max_nodes=6, directed=directed, weighted=True)
    if directed and prng.next_int(2) == 0:
        # Shifting each weight by a difference of node potentials leaves every cycle's total unchanged.
        potential = [prng.next_int(6) for _ in graph["nodes"]]
        for edge in graph["edges"]:
            edge[2] += potential[edge[0]] - potential[edge[1]]
    return {"graph": graph}


@generator("graphs/bipartite-check")
def maybe_bipartite_graph(prng: Prng) -> dict:
    """An undirected graph. Half the time its edges only join two random sides, so it is bipartite."""
    n = 1 + prng.next_int(9)
    two_sided = prng.next_int(2) == 0
    side = [prng.next_int(2) for _ in range(n)]
    edges = []
    for u in range(n):
        for v in range(u + 1, n):
            if prng.next_int(100) < 45 and (not two_sided or side[u] != side[v]):
                edges.append([u, v])
    prng.shuffle(edges)
    return {"graph": {"directed": False, "nodes": [{"label": str(u)} for u in range(n)], "edges": edges}}
