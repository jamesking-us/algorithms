from algoviz import Prng
from algoviz.generate import random_graph

from . import generator
from .graphs import graph_with_negative_weights, thin, weighted_graph_with_ties


@generator("graphs/iterative-deepening-dfs")
def small_graph_and_two_ends(prng: Prng) -> dict:
    """A graph of up to 8 nodes, directed or not, often thinned so it has few routes; any source and target."""
    graph = random_graph(prng, max_nodes=8, directed=prng.next_int(2) == 1)
    if prng.next_int(2) == 1:
        thin(prng, graph, 60)
    n = len(graph["nodes"])
    return {"graph": graph, "source": prng.next_int(n), "target": prng.next_int(n)}


@generator("graphs/ida-star")
def weighted_graph_with_estimate(prng: Prng) -> dict:
    """A weighted graph of up to 7 nodes and an estimate of the cost to the goal: usually never too high, sometimes too high."""
    graph = random_graph(prng, max_nodes=7, directed=prng.next_int(2) == 1, weighted=True)
    n = len(graph["nodes"])
    source, goal = prng.next_int(n), prng.next_int(n)
    cost = [10**6] * n  # the true cost to the goal, by Bellman-Ford over the reversed edges
    cost[goal] = 0
    for _ in range(n):
        for u, v, w in graph["edges"]:
            cost[u] = min(cost[u], cost[v] + w)
            if not graph["directed"]:
                cost[v] = min(cost[v], cost[u] + w)
    kind = prng.next_int(4)
    estimate = []
    for u in range(n):
        if kind == 3:
            estimate.append(prng.next_int(12))  # anything at all, often too high
        elif cost[u] >= 10**6:
            estimate.append(prng.next_int(12))  # no route from u: no estimate is too high
        else:
            estimate.append(cost[u] * prng.next_int(4) // 3)  # 0, 1/3, 2/3 or all of the true cost
    estimate[goal] = 0
    labels = [node["label"] for node in graph["nodes"]]
    return {
        "source": source,
        "goal": goal,
        "graph": graph,
        "estimate": {"row_labels": ["h"], "col_labels": labels, "values": [estimate]},
    }


@generator("graphs/boruvka")
def weighted_graph_maybe_in_pieces(prng: Prng) -> dict:
    return {"graph": weighted_graph_with_ties(prng)}


@generator("graphs/spfa")
def directed_graph_with_negative_weights(prng: Prng) -> dict:
    return graph_with_negative_weights(prng, max_nodes=8)


@generator("graphs/two-sat")
def clauses_of_two_literals(prng: Prng) -> dict:
    """1 to 5 variables and 1 to 9 clauses of two random literals, a variable and itself included."""
    k = 1 + prng.next_int(5)
    literals = []
    for i in range(k):
        literals.append({"label": f"x{i + 1}"})
        literals.append({"label": f"¬x{i + 1}"})
    clauses = []
    for _ in range(1 + prng.next_int(9)):
        clause = []
        for _ in range(2):
            variable = 1 + prng.next_int(k)
            clause.append(variable if prng.next_int(2) == 0 else -variable)
        clauses.append(clause)
    return {"literals": literals, "clauses": clauses}


@generator("graphs/stable-matching")
def preferences_on_both_sides(prng: Prng) -> dict:
    """1 to 5 proposers and as many receivers, each ranking the other side in a random order."""
    n = 1 + prng.next_int(5)
    left = [chr(ord("A") + k) for k in range(n)]
    right = [chr(ord("V") + k) for k in range(n)]
    tables = []
    for _ in range(2):
        values = []
        for _ in range(n):
            ranks = [k + 1 for k in range(n)]
            prng.shuffle(ranks)
            values.append(ranks)
        tables.append(values)
    nodes = [{"label": label} for label in left + right]
    edges = [[p, n + r] for p in range(n) for r in range(n)]
    return {
        "graph": {"directed": False, "nodes": nodes, "edges": edges},
        "proposer_ranks": {"row_labels": left, "col_labels": right, "values": tables[0]},
        "receiver_ranks": {"row_labels": right, "col_labels": left, "values": tables[1]},
    }
