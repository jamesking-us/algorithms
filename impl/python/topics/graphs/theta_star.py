"""Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it."""

from algoviz import TracedGrid, Tracer

STEPS = [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)]  # the four straight steps, then the diagonals


def square_root(value: float) -> float:
    """The square root by Newton's iteration.

    Lengths along a line at any angle need real square roots. Newton's iteration is written out, with
    a fixed number of steps, so that all four languages of this site compute exactly the same
    numbers. In your own code, call the library's sqrt.
    """
    if value <= 0.0:
        return 0.0
    root = (value + 1.0) / 2.0  # never below the true root
    for _ in range(40):
        root = (root + value / root) / 2.0
    return root


def distance(grid: TracedGrid, a: int, b: int) -> float:
    """The straight-line distance between the centres of two cells."""
    dr = grid.row(a) - grid.row(b)
    dc = grid.col(a) - grid.col(b)
    return square_root(dr * dr + dc * dc)


def is_open(grid: TracedGrid, r: int, c: int) -> bool:
    return 0 <= r < grid.rows() and 0 <= c < grid.cols() and not grid.is_wall(r, c)


def can_step(grid: TracedGrid, r: int, c: int, dr: int, dc: int) -> bool:
    """A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open."""
    return is_open(grid, r + dr, c + dc) and is_open(grid, r + dr, c) and is_open(grid, r, c + dc)


def line_cells(grid: TracedGrid, a: int, b: int, corners: bool) -> list[int]:
    """The cells that the straight segment from the centre of a to the centre of b passes through, after a.

    Only whole numbers are used. `error` says which grid line the segment crosses next: a line
    between columns if it is positive, a line between rows if it is negative, and a corner of four
    cells if it is zero. At a corner the segment also touches the two cells beside it; with
    `corners` they are included.
    """
    r, c = grid.row(a), grid.col(a)
    r_end, c_end = grid.row(b), grid.col(b)
    rows, cols = abs(r_end - r), abs(c_end - c)
    step_r = 1 if r_end > r else -1
    step_c = 1 if c_end > c else -1
    error = cols - rows
    cells = []
    while r != r_end or c != c_end:
        if error > 0:
            c += step_c
            error -= 2 * rows
        elif error < 0:
            r += step_r
            error += 2 * cols
        else:
            if corners:
                cells.append(grid.cell(r, c + step_c))
                cells.append(grid.cell(r + step_r, c))
            r += step_r
            c += step_c
            error += 2 * cols - 2 * rows
        cells.append(grid.cell(r, c))
    return cells


def line_of_sight(grid: TracedGrid, a: int, b: int) -> bool:
    """Whether the segment between the centres of a and b touches no wall."""
    for cell in line_cells(grid, a, b, True):
        if grid.is_wall(grid.row(cell), grid.col(cell)):
            return False
    return True


def theta_star(grid: TracedGrid, t: Tracer, start: int, goal: int) -> list[int]:
    """Return the turning points of a short any-angle path from start to goal, or [] if there is none."""
    cost = [0.0] * grid.size()
    parent = [-1] * grid.size()
    done = [False] * grid.size()
    open_set = t.priority_queue("open", of="grid")
    explained = False
    expanded = 0

    grid.mark_cell(goal, "target")
    parent[start] = start
    grid.set_real(grid.row(start), grid.col(start), 0.0)
    grid.mark_cell(start, "frontier")
    open_set.push(start, distance(grid, start, goal))

    while not open_set.empty():
        u = open_set.pop()
        if done[u]:
            continue  # a stale entry: u was expanded earlier at a lower cost
        done[u] = True
        expanded += 1
        t.set("expanded", expanded)
        grid.mark_cell(u, "active")
        if u == goal:
            break
        r, c = grid.row(u), grid.col(u)
        for dr, dc in STEPS:
            if not can_step(grid, r, c, dr, dc):
                continue
            v = grid.cell(r + dr, c + dc)
            if done[v]:
                continue
            p = parent[u]
            if line_of_sight(grid, p, v):
                via = p  # straight from u's parent, skipping u
                candidate = cost[p] + distance(grid, p, v)
            else:
                via = u  # one step from u, as in A*
                candidate = cost[u] + distance(grid, u, v)
            if parent[v] == -1 or candidate < cost[v]:
                cost[v] = candidate
                parent[v] = via
                grid.set_real(r + dr, c + dc, candidate)
                grid.mark_cell(v, "frontier")
                open_set.push(v, candidate + distance(grid, v, goal))
                if via != u and not explained:
                    explained = True
                    t.note(
                        f"({r + dr}, {c + dc}) can see ({grid.row(via)}, {grid.col(via)}), the parent of ({r}, {c}): "
                        f"its cost is measured along the straight line from there"
                    )
        grid.mark_cell(u, "visited")

    if not done[goal]:
        t.note("The open set is empty: there is no route to the goal")
        return []
    points = [goal]
    while points[-1] != start:
        points.append(parent[points[-1]])
    points.reverse()
    for k in range(1, len(points)):
        for cell in line_cells(grid, points[k - 1], points[k], False):
            grid.mark_cell(cell, "path")
    for point in points:
        grid.mark_cell(point, "pivot")
    t.set("Theta* length", cost[goal])
    return points


def a_star(grid: TracedGrid, t: Tracer, start: int, goal: int) -> tuple[list[int], float, int]:
    """Plain A* with the same eight steps and the same estimate: its path, its length and how many cells it expanded."""
    cost = [0.0] * grid.size()
    parent = [-1] * grid.size()
    done = [False] * grid.size()
    queue = t.priority_queue("a-star queue")
    parent[start] = start
    queue.push(start, distance(grid, start, goal))
    expanded = 0
    while not queue.empty():
        u = queue.pop()
        if done[u]:
            continue
        done[u] = True
        expanded += 1
        if u == goal:
            break
        r, c = grid.row(u), grid.col(u)
        for dr, dc in STEPS:
            if can_step(grid, r, c, dr, dc):
                v = grid.cell(r + dr, c + dc)
                candidate = cost[u] + distance(grid, u, v)
                if parent[v] == -1 or candidate < cost[v]:
                    cost[v] = candidate
                    parent[v] = u
                    queue.push(v, candidate + distance(grid, v, goal))
    if not done[goal]:
        return [], 0.0, expanded
    path = [goal]
    while path[-1] != start:
        path.append(parent[path[-1]])
    path.reverse()
    return path, cost[goal], expanded


def compare(grid: TracedGrid, a_star_grid: TracedGrid, t: Tracer, start: int, goal: int) -> None:
    """Run A* without recording it, and draw its path on a second copy of the map."""
    t.pause()
    path, length, expanded = a_star(grid, t, start, goal)
    t.resume()
    a_star_grid.mark_cell(goal, "target")
    for cell in path:
        a_star_grid.mark_cell(cell, "path")
    t.set("A* length", length)
    t.note(f"A* with the same eight steps can only turn at 45 or 90 degrees. It expanded {expanded} cells")


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Turning point")
    grid = t.grid("map", input["grid"])
    start, goal = grid.cell(*input["start"]), grid.cell(*input["goal"])
    if theta_star(grid, t, start, goal):
        compare(grid, t.grid("a-star", input["grid"]), t, start, goal)
