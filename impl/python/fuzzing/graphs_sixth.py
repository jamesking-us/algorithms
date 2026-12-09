from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


@generator("graphs/hungarian-algorithm")
def cost_table(prng: Prng) -> dict:
    """A square table of 1 to 5 rows of costs, from 0 to 20 or, for many ties, from 0 to 3."""
    n = 1 + prng.next_int(5)
    top = 3 if prng.next_int(3) == 0 else 20
    values = [[prng.next_int(top + 1) for _ in range(n)] for _ in range(n)]
    return {"costs": {"values": values, "row_labels": [f"w{r + 1}" for r in range(n)], "col_labels": [f"j{c + 1}" for c in range(n)]}}


@generator("graphs/push-relabel-max-flow")
def flow_network(prng: Prng) -> dict:
    """A directed graph of 2 to 7 nodes with capacities 1 to 9 and two different nodes to be the source and the sink."""
    graph = random_graph(prng, max_nodes=7, directed=True, weighted=True)
    if len(graph["nodes"]) == 1:
        graph["nodes"].append({"label": "1"})
    n = len(graph["nodes"])
    source = prng.next_int(n)
    sink = (source + 1 + prng.next_int(n - 1)) % n
    return {"source": source, "sink": sink, "graph": graph}


@generator("graphs/min-cost-max-flow")
def priced_network(prng: Prng) -> dict:
    """A directed graph of 2 to 6 nodes with costs 1 to 9 as weights, capacities 1 to 5, and a source and a sink."""
    graph = random_graph(prng, max_nodes=6, directed=True, weighted=True)
    if len(graph["nodes"]) == 1:
        graph["nodes"].append({"label": "1"})
    n = len(graph["nodes"])
    source = prng.next_int(n)
    sink = (source + 1 + prng.next_int(n - 1)) % n
    capacity = [1 + prng.next_int(5) for _ in graph["edges"]]
    return {"source": source, "sink": sink, "capacity": capacity, "graph": graph}


@generator("graphs/stoer-wagner-min-cut")
def weighted_undirected(prng: Prng) -> dict:
    """An undirected graph of 2 to 8 nodes with weights 1 to 9, not necessarily connected."""
    graph = random_graph(prng, max_nodes=8, weighted=True)
    if len(graph["nodes"]) == 1:
        graph["nodes"].append({"label": "1"})
    return {"graph": graph}


@generator("graphs/chu-liu-edmonds")
def rooted_digraph(prng: Prng) -> dict:
    """A directed graph of up to 6 nodes with weights 1 to 9 and a root; usually every node can be reached from it."""
    graph = random_graph(prng, max_nodes=6, directed=True, weighted=True)
    n = len(graph["nodes"])
    root = prng.next_int(n)
    if prng.next_int(4) != 0:
        # Join each node to an earlier one in a random order, so that the root reaches everything.
        order = list(range(n))
        prng.shuffle(order)
        order.remove(root)
        order.insert(0, root)
        for i in range(1, n):
            u, v = order[prng.next_int(i)], order[i]
            if not any(e[0] == u and e[1] == v for e in graph["edges"]):
                graph["edges"].append([u, v, 1 + prng.next_int(9)])
    return {"root": root, "graph": graph}


@generator("graphs/hamiltonian-path")
def small_graph(prng: Prng) -> dict:
    """A graph of up to 7 nodes, undirected three times in four, asking for a path or for a cycle."""
    graph = random_graph(prng, max_nodes=7, directed=prng.next_int(4) == 0)
    return {"cycle": prng.next_int(2) == 0, "graph": graph}
