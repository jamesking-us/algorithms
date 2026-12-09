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
