from algoviz import Prng
from algoviz.generate import random_graph

from . import generator
from .graphs import thin


@generator("graphs/graph-representations")
def graph_with_questions(prng: Prng) -> dict:
    """Any small graph, a few pairs to test for an edge and a few nodes to list the neighbours of."""
    graph = random_graph(prng, max_nodes=7, directed=prng.next_int(2) == 1)
    n = len(graph["nodes"])
    edge_queries = [[prng.next_int(n), prng.next_int(n)] for _ in range(prng.next_int(4))]
    neighbour_queries = [prng.next_int(n) for _ in range(prng.next_int(3))]
    return {"graph": graph, "edge_queries": edge_queries, "neighbour_queries": neighbour_queries}


@generator("graphs/bidirectional-search")
def graph_and_two_ends(prng: Prng) -> dict:
    """An undirected graph, thinned half the time so that the two ends are often not connected."""
    graph = random_graph(prng, max_nodes=12)
    if prng.next_int(2) == 1:
        thin(prng, graph, 40)
    n = len(graph["nodes"])
    return {"graph": graph, "source": prng.next_int(n), "target": prng.next_int(n)}


@generator("graphs/maze-generation")
def blank_grid_and_seed(prng: Prng) -> dict:
    """Solid rock with room for 1 to 5 rows and 1 to 6 columns of rooms, a seed and one of the two algorithms."""
    rows, cols = 2 * (1 + prng.next_int(5)) + 1, 2 * (1 + prng.next_int(6)) + 1
    algorithm = "prim" if prng.next_int(2) == 1 else "backtracker"
    return {"algorithm": algorithm, "seed": prng.next_int(1_000_000), "grid": {"cells": ["." * cols] * rows}}


@generator("graphs/bridges-and-articulation-points")
def graph_with_weak_points(prng: Prng) -> dict:
    """An undirected graph, usually thinned so that it has bridges, cut vertices and several pieces."""
    graph = random_graph(prng, max_nodes=10)
    if prng.next_int(3) != 0:
        thin(prng, graph, 35 + 10 * prng.next_int(4))
    return {"graph": graph}


@generator("graphs/edmonds-karp-max-flow")
def network_and_two_ends(prng: Prng) -> dict:
    """A directed graph with capacities 1 to 9 and two different nodes to be the source and the sink."""
    graph = random_graph(prng, max_nodes=7, directed=True, weighted=True)
    if len(graph["nodes"]) == 1:
        graph["nodes"].append({"label": "1"})
    n = len(graph["nodes"])
    source = prng.next_int(n)
    sink = (source + 1 + prng.next_int(n - 1)) % n
    return {"source": source, "sink": sink, "graph": graph}
