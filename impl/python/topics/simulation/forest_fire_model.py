"""The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.

Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
large fires and grows again.
"""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

EMPTY, TREE, BURNING = 0, 1, 2
STEPS = ((-1, 0), (0, 1), (1, 0), (0, -1))  # above, right, below, left


def burning_neighbour(cells: list[list[int]], r: int, c: int) -> bool:
    """Whether a neighbour of (r, c) above, right, below or left of it is burning."""
    rows, cols = len(cells), len(cells[0])
    return any(0 <= r + dr < rows and 0 <= c + dc < cols and cells[r + dr][c + dc] == BURNING for dr, dc in STEPS)


def next_generation(forest: TracedGrid, cells: list[list[int]], grow: float, lightning: float,
                    prng: Prng) -> list[list[int]]:
    """One generation. `cells` is the old forest and is only read; returns the new one. The random draws are made
    in reading order: one for every tree with no burning neighbour, one for every empty cell."""
    rows, cols = len(cells), len(cells[0])
    after = [row[:] for row in cells]
    for r in range(rows):
        for c in range(cols):
            if cells[r][c] == BURNING:
                after[r][c] = EMPTY
                forest.mark(r, c, "idle")
            elif cells[r][c] == TREE:
                if burning_neighbour(cells, r, c):
                    after[r][c] = BURNING
                    forest.mark(r, c, "path")
                elif prng.next_double() < lightning:
                    after[r][c] = BURNING
                    forest.mark(r, c, "frontier")
            elif prng.next_double() < grow:
                after[r][c] = TREE
                forest.mark(r, c, "done")
    return after


def count(cells: list[list[int]], state: int) -> int:
    return sum(row.count(state) for row in cells)


def forest_fire(forest: TracedGrid, chart: TracedPlot, t: Tracer, cells: list[list[int]], grow: float,
                lightning: float, generations: int, prng: Prng) -> list[list[int]]:
    """Run for `generations` generations, or until nothing burns and nothing can grow or ignite."""
    chart.add("trees", 0, count(cells, TREE))
    chart.add("burning", 0, count(cells, BURNING))
    for generation in range(1, generations + 1):
        cells = next_generation(forest, cells, grow, lightning, prng)
        t.set("generation", generation)
        chart.add("trees", generation, count(cells, TREE))
        chart.add("burning", generation, count(cells, BURNING))
        if count(cells, BURNING) == 0 and grow == 0 and lightning == 0:
            t.note("Nothing is burning and nothing can grow: the fire is out.")
            break
    return cells


def starting_forest(input: dict, prng: Prng) -> list[list[int]]:
    """Trees on `density` percent of the cells, chosen at random, with fires at the cells listed in `fires`."""
    cells = [[TREE if prng.next_int(100) < input["density"] else EMPTY for _ in range(input["cols"])]
             for _ in range(input["rows"])]
    for r, c in input.get("fires", []):
        cells[r][c] = BURNING
    return cells


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Tree")
    t.legend("path", "Burning")
    t.legend("frontier", "Struck by lightning")
    prng = Prng(input["seed"])
    cells = starting_forest(input, prng)
    forest = t.grid("forest", {"cells": ["." * input["cols"]] * input["rows"]})
    for r in range(forest.rows()):
        for c in range(forest.cols()):
            if cells[r][c] == TREE:
                forest.mark(r, c, "done")
            elif cells[r][c] == BURNING:
                forest.mark(r, c, "path")
    chart = t.plot("forest", ["trees", "burning"], "generation", "cells")
    t.set("p (grow)", input["grow"])
    t.set("f (lightning)", input["lightning"])
    forest_fire(forest, chart, t, cells, input["grow"], input["lightning"], input["generations"], prng)
