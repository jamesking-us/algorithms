from algoviz import Prng
from algoviz.generate import random_graph

from . import generator


def random_map(prng: Prng, max_rows: int, max_cols: int) -> tuple[list[str], list[int], list[int]]:
    """A map of 2 to max_rows rows and 2 to max_cols columns, about a fifth walls, with a different open start and goal."""
    rows = 2 + prng.next_int(max_rows - 1)
    cols = 2 + prng.next_int(max_cols - 1)
    cells = ["".join("#" if prng.next_int(5) == 0 else "." for _ in range(cols)) for _ in range(rows)]
    start = [prng.next_int(rows), prng.next_int(cols)]
    goal = [prng.next_int(rows), prng.next_int(cols)]
    if goal == start:
        goal = [(start[0] + 1) % rows, start[1]]
    for r, c in (start, goal):
        cells[r] = cells[r][:c] + "." + cells[r][c + 1 :]
    return cells, start, goal


@generator("graphs/nearest-neighbour-tsp")
def cities(prng: Prng) -> dict:
    """2 to 8 cities at whole-number points of a 13 by 13 square, every pair joined by its city-block distance."""
    n = 2 + prng.next_int(7)
    points = [(prng.next_int(13), prng.next_int(13)) for _ in range(n)]
    nodes = [{"label": chr(ord("A") + i), "x": x / 12, "y": y / 12} for i, (x, y) in enumerate(points)]
    edges = []
    for u in range(n):
        for v in range(u + 1, n):
            edges.append([u, v, abs(points[u][0] - points[v][0]) + abs(points[u][1] - points[v][1])])
    return {"start": prng.next_int(n), "graph": {"directed": False, "nodes": nodes, "edges": edges}}


@generator("graphs/d-star-lite")
def changing_map(prng: Prng) -> dict:
    """A map of up to 6 by 8 cells and one or two changes, each turning up to three cells into walls after a few moves."""
    cells, start, goal = random_map(prng, 6, 8)
    changes = []
    for _ in range(1 + prng.next_int(2)):
        walls = [[prng.next_int(len(cells)), prng.next_int(len(cells[0]))] for _ in range(1 + prng.next_int(3))]
        changes.append({"after": 1 + prng.next_int(4), "walls": walls})
    return {"start": start, "goal": goal, "changes": changes, "grid": {"cells": cells}}


@generator("graphs/theta-star")
def open_map(prng: Prng) -> dict:
    """A map of up to 7 by 10 cells, about a fifth walls, with a start and a goal."""
    cells, start, goal = random_map(prng, 7, 10)
    return {"start": start, "goal": goal, "grid": {"cells": cells}}


@generator("graphs/yen-k-shortest-paths")
def weighted_pair(prng: Prng) -> dict:
    """A graph of 2 to 6 nodes, directed half the time, with weights 1 to 9, two different end nodes and k from 1 to 4."""
    graph = random_graph(prng, max_nodes=6, directed=prng.next_int(2) == 0, weighted=True)
    if len(graph["nodes"]) == 1:
        graph["nodes"].append({"label": "1"})
    n = len(graph["nodes"])
    source = prng.next_int(n)
    target = (source + 1 + prng.next_int(n - 1)) % n
    return {"source": source, "target": target, "k": 1 + prng.next_int(4), "graph": graph}


@generator("graphs/betweenness-centrality")
def unweighted_graph(prng: Prng) -> dict:
    """An undirected graph of up to 7 nodes, with the first few sources shown in full."""
    graph = random_graph(prng, max_nodes=7)
    return {"shown": prng.next_int(len(graph["nodes"]) + 1), "graph": graph}


@generator("graphs/label-propagation")
def seeded_graph(prng: Prng) -> dict:
    """An undirected graph of up to 9 nodes and a seed for the random order."""
    return {"seed": prng.next_int(1 << 31), "graph": random_graph(prng, max_nodes=9)}
