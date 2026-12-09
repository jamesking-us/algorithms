"""A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go."""

from algoviz import TracedGrid, Tracer


def manhattan(grid: TracedGrid, a: int, b: int) -> int:
    """The number of steps from a to b if there were no walls: never an overestimate."""
    return abs(grid.row(a) - grid.row(b)) + abs(grid.col(a) - grid.col(b))


def a_star(grid: TracedGrid, t: Tracer, start: int, goal: int) -> list[int]:
    """Return the cells of a shortest path from start to goal, or [] if there is none."""
    unreached = grid.size()
    cost = [unreached] * grid.size()
    parent = [-1] * grid.size()
    done = [False] * grid.size()
    open_set = t.priority_queue("open", of="grid")

    grid.mark_cell(goal, "target")
    cost[start] = 0
    grid.set_cell(start, 0)
    grid.mark_cell(start, "frontier")
    open_set.push(start, manhattan(grid, start, goal))

    while not open_set.empty():
        u = open_set.pop()
        if done[u]:
            continue  # a stale entry: u was expanded earlier at a lower cost
        done[u] = True
        grid.mark_cell(u, "active")
        if u == goal:
            break
        for v in grid.neighbors(u):
            candidate = cost[u] + 1
            if candidate < cost[v]:
                cost[v] = candidate
                parent[v] = u
                grid.set_cell(v, candidate)
                grid.mark_cell(v, "frontier")
                open_set.push(v, candidate + manhattan(grid, v, goal))
        grid.mark_cell(u, "visited")

    path = []
    if done[goal]:
        cell = goal
        while cell != -1:
            path.append(cell)
            grid.mark_cell(cell, "path")
            cell = parent[cell]
        path.reverse()
    else:
        t.note("The open set is empty: there is no route to the goal")
    return path


def run(input: dict, t: Tracer) -> None:
    grid = t.grid("grid", input["grid"])
    a_star(grid, t, grid.cell(*input["start"]), grid.cell(*input["goal"]))
