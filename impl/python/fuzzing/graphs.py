from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


@generator("graphs/breadth-first-search")
def graph_and_source(prng: Prng) -> dict:
    graph = random_graph(prng)
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}


@generator("graphs/dijkstra")
def weighted_graph_and_source(prng: Prng) -> dict:
    graph = random_graph(prng, directed=prng.next_int(2) == 1, weighted=True)
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}


def random_map(prng: Prng) -> dict:
    """A grid map with about a quarter of its cells walled off."""
    rows, cols = 1 + prng.next_int(8), 1 + prng.next_int(10)
    cells = ["".join("#" if prng.next_int(4) == 0 else "." for _ in range(cols)) for _ in range(rows)]
    return {"cells": cells}


def open_cell(prng: Prng, cells: list[str]) -> list[int]:
    """Pick a cell and clear it, so a start or goal is never inside a wall."""
    r, c = prng.next_int(len(cells)), prng.next_int(len(cells[0]))
    cells[r] = cells[r][:c] + "." + cells[r][c + 1 :]
    return [r, c]


@generator("graphs/a-star")
def map_start_and_goal(prng: Prng) -> dict:
    grid = random_map(prng)
    start = open_cell(prng, grid["cells"])
    goal = open_cell(prng, grid["cells"])
    return {"grid": grid, "start": start, "goal": goal}


def thin(prng: Prng, graph: dict, percent: int) -> None:
    """Keep each edge with the given probability, so the graph falls into more pieces."""
    graph["edges"] = [edge for edge in graph["edges"] if prng.next_int(100) < percent]


def make_acyclic(prng: Prng, graph: dict) -> None:
    """Turn every edge of a directed graph to point forward in one random order of the nodes."""
    rank = list(range(len(graph["nodes"])))
    prng.shuffle(rank)
    seen = set()
    edges = []
    for edge in graph["edges"]:
        u, v = (edge[0], edge[1]) if rank[edge[0]] < rank[edge[1]] else (edge[1], edge[0])
        if (u, v) not in seen:
            seen.add((u, v))
            edges.append([u, v, *edge[2:]])
    graph["edges"] = edges


def varied_directed_graph(
    prng: Prng, weighted: bool = False, max_nodes: int = 10, acyclic_percent: int = 25
) -> dict:
    """A directed graph: sometimes made acyclic, otherwise left dense or thinned to a few short cycles."""
    graph = random_graph(prng, max_nodes=max_nodes, directed=True, weighted=weighted)
    if prng.next_int(100) < acyclic_percent:
        make_acyclic(prng, graph)
    elif prng.next_int(2) == 1:
        thin(prng, graph, 50)
    return graph


@generator("graphs/depth-first-search")
def any_graph_and_source(prng: Prng) -> dict:
    graph = random_graph(prng, directed=prng.next_int(2) == 1)
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}


@generator("graphs/topological-sort")
def directed_graph_often_acyclic(prng: Prng) -> dict:
    return {"graph": varied_directed_graph(prng, acyclic_percent=50)}


@generator("graphs/cycle-detection", "graphs/strongly-connected-components")
def directed_graph_often_cyclic(prng: Prng) -> dict:
    return {"graph": varied_directed_graph(prng, acyclic_percent=0)}


@generator("graphs/connected-components")
def graph_in_pieces(prng: Prng) -> dict:
    graph = random_graph(prng)
    if prng.next_int(2) == 1:
        thin(prng, graph, 50)
    return {"graph": graph}


@generator("graphs/bellman-ford")
def graph_with_negative_weights(prng: Prng, max_nodes: int = 10) -> dict:
    graph = varied_directed_graph(prng, weighted=True, max_nodes=max_nodes)
    percent = 10 + 10 * prng.next_int(4)  # the share of edges that get a negative weight: 10% to 40%
    for edge in graph["edges"]:
        if prng.next_int(100) < percent:
            edge[2] = -(1 + prng.next_int(4))
    return {"graph": graph, "source": prng.next_int(len(graph["nodes"]))}


def weighted_graph_with_ties(prng: Prng, max_nodes: int = 10) -> dict:
    """An undirected weighted graph, sometimes in pieces, with few distinct weights so ties are common."""
    max_weight = 2 + prng.next_int(8)
    graph = random_graph(prng, max_nodes=max_nodes, weighted=True, max_weight=max_weight)
    if prng.next_int(3) == 0:
        thin(prng, graph, 50)
    return graph


@generator("graphs/prim")
def weighted_graph_and_start(prng: Prng) -> dict:
    graph = weighted_graph_with_ties(prng)
    return {"graph": graph, "start": prng.next_int(len(graph["nodes"]))}


@generator("graphs/kruskal")
def weighted_graph(prng: Prng) -> dict:
    return {"graph": weighted_graph_with_ties(prng)}
