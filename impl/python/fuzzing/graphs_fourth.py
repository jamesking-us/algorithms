from algoviz import Prng
from algoviz.generate import random_graph

from . import generator
from .graphs import open_cell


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


@generator("graphs/johnson-all-pairs")
def graph_with_negative_edges(prng: Prng) -> dict:
    """A directed graph of up to 6 nodes. Usually some edges are negative and no cycle is; now and then one is."""
    graph = random_graph(prng, max_nodes=6, directed=True, weighted=True)
    n = len(graph["nodes"])
    kind = prng.next_int(5)
    if kind != 0:
        # Shift each edge by the difference of two random heights: cycles keep their totals, single edges do not.
        height = [prng.next_int(7) for _ in range(n)]
        for edge in graph["edges"]:
            edge[2] += height[edge[1]] - height[edge[0]]
    if kind == 1 and graph["edges"]:
        graph["edges"][prng.next_int(len(graph["edges"]))][2] = -(1 + prng.next_int(9))  # may close a negative cycle
    return {"new_node": {"label": "q"}, "graph": graph}


@generator("graphs/jump-point-search")
def map_with_scattered_walls(prng: Prng) -> dict:
    """A map of up to 9 by 12 cells with a tenth to a third of them walled, and an open start and goal."""
    rows, cols = 1 + prng.next_int(9), 1 + prng.next_int(12)
    one_in = 3 + prng.next_int(8)
    cells = ["".join("#" if prng.next_int(one_in) == 0 else "." for _ in range(cols)) for _ in range(rows)]
    start = open_cell(prng, cells)
    goal = open_cell(prng, cells)
    return {"grid": {"cells": cells}, "start": start, "goal": goal}


@generator("recursion/strassen-multiplication")
def two_square_matrices(prng: Prng) -> dict:
    """Two matrices of the same size, which is 1, 2, 4 or 8, with entries from -9 to 9."""
    n = 1 << prng.next_int(4)
    labels = [str(k + 1) for k in range(n)]
    tables = []
    for _ in range(2):
        values = [[prng.next_int(19) - 9 for _ in range(n)] for _ in range(n)]
        tables.append({"row_labels": labels, "col_labels": labels, "values": values})
    return {"a": tables[0], "b": tables[1]}
