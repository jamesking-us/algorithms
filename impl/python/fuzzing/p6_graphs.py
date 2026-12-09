from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


def random_dag(prng: Prng, max_nodes: int, low: int, high: int) -> dict:
    """A directed graph without cycles: edges run forward in a hidden random order of the nodes, weights low to high."""
    n = 1 + prng.next_int(max_nodes)
    rank = list(range(n))
    prng.shuffle(rank)
    edges = []
    for a in range(n):
        for b in range(a + 1, n):
            if prng.next_int(100) < 35:
                edges.append([rank[a], rank[b], low + prng.next_int(high - low + 1)])
    prng.shuffle(edges)
    return {"directed": True, "nodes": [{"label": chr(ord("A") + i)} for i in range(n)], "edges": edges}


@generator("graphs/dag-shortest-paths")
def weighted_dag(prng: Prng) -> dict:
    """A DAG of up to 8 nodes with weights from -5 to 9, a source, and shortest or longest routes."""
    graph = random_dag(prng, 8, -5, 9)
    return {"source": prng.next_int(len(graph["nodes"])), "longest": prng.next_int(2) == 0, "graph": graph}


@generator("graphs/critical-path-method")
def project(prng: Prng) -> dict:
    """Up to 9 tasks of 1 to 9 days with dependencies that form no cycle."""
    graph = random_dag(prng, 9, 1, 1)
    for edge in graph["edges"]:
        del edge[2]
    return {"durations": [1 + prng.next_int(9) for _ in graph["nodes"]], "graph": graph}


@generator("graphs/tree-diameter")
def random_tree(prng: Prng) -> dict:
    """A tree of up to 11 nodes, weighted from 1 to 9 half the time, and a start node."""
    n = 1 + prng.next_int(11)
    weighted = prng.next_int(2) == 0
    edges = []
    for v in range(1, n):
        u = prng.next_int(v)
        edges.append([u, v, 1 + prng.next_int(9)] if weighted else [v, u])
    prng.shuffle(edges)
    nodes = [{"label": chr(ord("A") + i)} for i in range(n)]
    return {"start": prng.next_int(n), "graph": {"directed": False, "nodes": nodes, "edges": edges}}


@generator("graphs/dials-algorithm")
def small_weights(prng: Prng) -> dict:
    """A graph of up to 8 nodes, directed half the time, with whole-number weights from 0 to at most 6."""
    graph = random_graph(prng, max_nodes=8, directed=prng.next_int(2) == 0, weighted=True,
                         max_weight=1 + prng.next_int(6))
    for edge in graph["edges"]:
        if prng.next_int(8) == 0:
            edge[2] = 0
    return {"source": prng.next_int(len(graph["nodes"])), "graph": graph}


@generator("graphs/k-core-decomposition", "graphs/girvan-newman")
def plain_graph(prng: Prng) -> dict:
    """An undirected, unweighted graph of up to 9 nodes."""
    return {"graph": random_graph(prng, max_nodes=9)}


@generator("graphs/bron-kerbosch")
def dense_graph(prng: Prng) -> dict:
    """An undirected graph of up to 8 nodes, each pair joined with a chance between 20 and 80 percent."""
    n = 1 + prng.next_int(8)
    chance = 20 + prng.next_int(61)
    edges = [[u, v] for u in range(n) for v in range(u + 1, n) if prng.next_int(100) < chance]
    prng.shuffle(edges)
    return {"graph": {"directed": False, "nodes": [{"label": chr(ord("A") + i)} for i in range(n)], "edges": edges}}


@generator("graphs/edmonds-blossom")
def graph_and_matching(prng: Prng) -> dict:
    """An undirected graph of up to 10 nodes and some of its edges, no two sharing a node, as a starting matching."""
    graph = random_graph(prng, max_nodes=10)
    used = [False] * len(graph["nodes"])
    matching = []
    for u, v in graph["edges"]:
        if not used[u] and not used[v] and prng.next_int(2) == 0:
            used[u] = used[v] = True
            matching.append([u, v])
    return {"matching": matching, "graph": graph}
