"""Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.

Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise
it walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the
cluster catch walkers before they can reach the fjords between the branches, so the tips grow fastest.
"""

from algoviz import Prng, TracedGrid, Tracer

STEPS = ((-1, 0), (0, 1), (1, 0), (0, -1))


def border(rows: int, cols: int) -> list[tuple[int, int]]:
    """The cells on the edge of the grid, clockwise from the top left corner."""
    cells = [(0, c) for c in range(cols)] + [(r, cols - 1) for r in range(1, rows)]
    if rows > 1:
        cells += [(rows - 1, c) for c in range(cols - 2, -1, -1)]
    if cols > 1:
        cells += [(r, 0) for r in range(rows - 2, 0, -1)]
    return cells


def touches(stuck: list[list[bool]], r: int, c: int) -> bool:
    """Whether a cell next to (r, c) belongs to the cluster."""
    for dr, dc in STEPS:
        rr, cc = r + dr, c + dc
        if 0 <= rr < len(stuck) and 0 <= cc < len(stuck[0]) and stuck[rr][cc]:
            return True
    return False


def walk(grid: TracedGrid, stuck: list[list[bool]], start: tuple[int, int], stickiness: float,
         prng: Prng) -> tuple[int, int, int] | None:
    """Follow one walker from `start`. Returns where it stuck and the steps it took, or None if it was lost."""
    r, c = start
    steps = 0
    grid.mark(r, c, "active")
    while True:
        if touches(stuck, r, c) and (stickiness >= 1.0 or prng.next_double() < stickiness):
            return r, c, steps
        dr, dc = STEPS[prng.next_int(4)]
        steps += 1
        if 0 <= r + dr < grid.rows() and 0 <= c + dc < grid.cols() and stuck[r + dr][c + dc]:
            continue  # the cluster is solid: the walker stays where it is
        grid.mark(r, c, "idle")
        r, c = r + dr, c + dc
        if not (0 <= r < grid.rows() and 0 <= c < grid.cols()):
            return None
        grid.mark(r, c, "active")


def aggregate(grid: TracedGrid, t: Tracer, seeds: list[tuple[int, int]], release: list[tuple[int, int]],
              particles: int, stickiness: float, detailed: int, prng: Prng) -> list[list[bool]]:
    """Grow the cluster from the seeds, releasing walkers from random cells of `release`, until `particles`
    walkers have stuck or one sticks on a release cell. Only the first `detailed` walkers are followed step by
    step; after that only where each one sticks is shown."""
    stuck = [[False] * grid.cols() for _ in range(grid.rows())]
    for r, c in seeds:
        stuck[r][c] = True
        grid.mark(r, c, "pivot")
    released = 0
    count = 0
    while count < particles:
        if released == detailed:
            t.note("From here on only where each walker sticks is shown; the walks themselves are skipped.")
        if released >= detailed:
            t.pause()
        released += 1
        end = walk(grid, stuck, release[prng.next_int(len(release))], stickiness, prng)
        if end is None:  # lost off the edge
            t.set("walkers released", released)  # not shown while paused
            t.resume()
            continue
        t.resume()
        t.set("walkers released", released)
        r, c, steps = end
        stuck[r][c] = True
        count += 1
        grid.set(r, c, count)
        grid.mark(r, c, "done")
        t.set("stuck", count)
        t.set("steps", steps)
        if (r, c) in release:
            t.note("The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.")
            break
    return stuck


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Seed")
    t.legend("done", "Stuck: part of the cluster")
    t.legend("active", "Walker")
    rows, cols = input["rows"], input["cols"]
    grid = t.grid("world", {"cells": ["." * cols] * rows})
    if input["seed"] == "centre":  # walkers start anywhere on the edge
        seeds = [(rows // 2, cols // 2)]
        release = border(rows, cols)
    else:  # the bottom row, like frost growing on a window ledge; walkers start on the top row
        seeds = [(rows - 1, c) for c in range(cols)]
        release = [(0, c) for c in range(cols)]
    aggregate(grid, t, seeds, release, input["particles"], input["stickiness"], input["detailed"],
              Prng(input["random"]))
