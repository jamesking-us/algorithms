"""Greedy best-first search on a grid: always expand the cell that looks closest to the goal."""

from algoviz import TracedGrid, Tracer


def manhattan(grid: TracedGrid, a: int, b: int) -> int:
    """The number of steps from a to b if there were no walls."""
    return abs(grid.row(a) - grid.row(b)) + abs(grid.col(a) - grid.col(b))


def greedy_best_first_search(grid: TracedGrid, t: Tracer, start: int, goal: int) -> list[int]:
    """Return the cells of a path from start to goal, not always a shortest one, or [] if there is none."""
    parent = [-1] * grid.size()
    discovered = [False] * grid.size()
    open_set = t.priority_queue("open", of="grid")

    grid.mark_cell(goal, "target")
    discovered[start] = True
    grid.set_cell(start, manhattan(grid, start, goal))
    grid.mark_cell(start, "frontier")
    open_set.push(start, manhattan(grid, start, goal))

    reached = False
    while not open_set.empty():
        u = open_set.pop()
        grid.mark_cell(u, "active")
        if u == goal:
            reached = True
            break
        for v in grid.neighbors(u):
            if not discovered[v]:
                discovered[v] = True
                parent[v] = u  # the first way in is kept, however long it was
                estimate = manhattan(grid, v, goal)
                grid.set_cell(v, estimate)
                grid.mark_cell(v, "frontier")
                open_set.push(v, estimate)
        grid.mark_cell(u, "visited")

    path = []
    if reached:
        cell = goal
        while cell != -1:
            path.append(cell)
            grid.mark_cell(cell, "path")
            cell = parent[cell]
        path.reverse()
        t.set("steps", len(path) - 1)
    else:
        t.note("The open set is empty: there is no route to the goal")
    return path


def run(input: dict, t: Tracer) -> None:
    grid = t.grid("grid", input["grid"])
    greedy_best_first_search(grid, t, grid.cell(*input["start"]), grid.cell(*input["goal"]))
